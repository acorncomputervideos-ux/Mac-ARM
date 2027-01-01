/* The helpers' part of the Fleapit: see hands.h. Original code. */
#include "ninefold.h"
#include "apps/fleapit/hands.h"
#include "apps/fleapit/h264.h"
#include "apps/fleapit/aac.h"
#define MP3_NO_STRING
#include "media/mp3.h"

static struct hands *H;
static struct hv *hv;
static struct aac *aac;
static struct mp3_decoder mp3;
static int sound_lock, feed_lock, pick_lock, setup_lock;
static bool try(int *l) { return !__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE); }
static void leave(int *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }

static void *grab(size_t n)
{
    n = (n + 63) & ~(size_t)63;
    if (H->arena_used + n > H->arena_n) {
        size_t want = n > (16u << 20) ? n : 16u << 20;
        H->got = NULL;
        __atomic_store_n(&H->need, want, __ATOMIC_RELEASE);
        while (__atomic_load_n(&H->need, __ATOMIC_ACQUIRE))
            __asm__ volatile("yield");
        if (!H->got)
            return NULL;
        H->arena = H->got, H->arena_n = want, H->arena_used = 0;
    }
    void *p = H->arena + H->arena_used;
    H->arena_used += n;
    return p;
}

/* ======================================================================
 * Sound: at frame n of pcm it is from + n / rate
 * ====================================================================== */
static uint32_t owed;                   /* frames of silence */
static bool sound_step(void)
{
    struct reel *r = H->reel;
    if (!H->rate || H->sound_over)
        return false;
    uint32_t made = H->made, held = made - __atomic_load_n(&H->heard, __ATOMIC_ACQUIRE);
    if (held + PCM_KEEP + 4096 > PCM_CAP)
        return false;
    if (owed) {
        uint32_t n = MIN(owed, 2048u);
        for (uint32_t i = 0; i < n; i++)
            H->pcm[(made + i) % PCM_CAP * 2] = H->pcm[(made + i) % PCM_CAP * 2 + 1] = 0;
        owed -= n;
        __atomic_store_n(&H->made, made + n, __ATOMIC_RELEASE);
        return true;
    }
    struct packet *p = reel_packet(r, REEL_A);
    if (!p) {
        if (r->over[REEL_A] && !reel_packet(r, REEL_A))
            H->sound_over = true;
        return false;
    }
    int64_t at = H->from + (int64_t)made * 1000000 / H->rate, off = p->pts - at;
    static int16_t t[2048 * 2];
    int n = 0, skip = 0;
    const uint8_t *d = reel_bytes(r, REEL_A, p);
    if (off > 60000) {      /* a gap: as much silence */
        owed = (uint32_t)MIN(off, 20000000) * (uint64_t)H->rate / 1000000;
        return true;
    }
    if (off < -400000) {                /* long before it: not even to be listened to */
        reel_used(r, REEL_A);
        return true;
    }
    if (aac) {
        n = aac_decode(aac, d, (int)p->size, t);
        if (!n)
            n = 1024, memset(t, 0, 1024 * 4);
    } else {
        struct mp3_header mh;
        if (p->size >= 4 && mp3_header(d, &mh) && mh.bytes <= (int)p->size) {
            n = mp3_decode(&mp3, d, (int)p->size, t, &mh);      /* (never inside MAX, which would decode it twice) */
            n = MAX(n, 0);
        }
    }
    if (off < -60000 || (made == 0 && off < 0))         /* what comes before the place */
        skip = (int)MIN(-off * H->rate / 1000000, n);
    reel_used(r, REEL_A);
    for (int i = skip; i < n; i++, made++)
        H->pcm[made % PCM_CAP * 2] = t[i * 2], H->pcm[made % PCM_CAP * 2 + 1] = t[i * 2 + 1];
    __atomic_store_n(&H->made, made, __ATOMIC_RELEASE);
    return true;
}

/* ======================================================================
 * Painting
 * ====================================================================== */
enum { BAND = 16 };
static struct {
    struct hv_pic *pic;
    struct easel *to;
    int sw, sh, stride, x, y, turn, rw, rh;     /* rw, rh: as it stands when it is turned */
    int yo, yk, rv, gu, gv, bu;
    int bands;
} job;
struct spot { uint16_t at, mix; };
static struct spot across[2][WIDEST];           /* for each dot across: where in the row, of the light and of the colours */
static int across_for[3] = { -1, -1, -1 };
static void spot(struct spot *s, int i, int from, int to)
{
    int f = (int)((2 * (int64_t)i + 1) * from * 128 / to) - 128;
    f = MAX(f, 0);
    int a = f >> 8, m = f & 255;
    if (a >= from - 1)
        a = MAX(from - 2, 0), m = from > 1 ? 256 : 0;
    s->at = (uint16_t)a, s->mix = (uint16_t)m;
}
static const uint8_t *row_of(const uint8_t *p, int st, int w, int h, int turn, int r, uint8_t *out)
{
    switch (turn) {
    case 0: return p + r * st;
    case 1: for (int c = 0; c < h; c++) out[c] = p[(h - 1 - c) * st + r]; return out;
    case 2: for (int c = 0; c < w; c++) out[c] = p[(h - 1 - r) * st + w - 1 - c]; return out;
    default: for (int c = 0; c < h; c++) out[c] = p[c * st + w - 1 - r]; return out;
    }
}
static const uint8_t *row_for(const uint8_t *p, int st, int w, int h, int y, const struct spot *sp, uint8_t *b0, uint8_t *b1, uint8_t *bm, uint8_t *out)
{
    int rw = job.turn & 1 ? h : w, rh = job.turn & 1 ? w : h;
    struct spot s;
    spot(&s, y, rh, H->oh);
    const uint8_t *a = row_of(p, st, w, h, job.turn, s.mix == 256 ? s.at + 1 : s.at, b0);
    if (s.mix && s.mix != 256) {
        const uint8_t *b = row_of(p, st, w, h, job.turn, s.at + 1, b1);
        unsigned m = s.mix, k = 256 - m;
        for (int i = 0; i < rw; i++)
            bm[i] = (uint8_t)((a[i] * k + b[i] * m + 128) >> 8);
        a = bm;
    }
    int ow = H->ow;
    if (rw == ow)
        return a;
    if (rw * 2 == ow) {                 /* the colours of a picture shown as it is */
        out[0] = a[0], out[ow - 1] = a[rw - 1];
        for (int i = 0; i < rw - 1; i++)
            out[i * 2 + 1] = (uint8_t)((a[i] * 3 + a[i + 1] + 2) >> 2), out[i * 2 + 2] = (uint8_t)((a[i] + a[i + 1] * 3 + 2) >> 2);
        return out;
    }
    for (int i = 0; i < ow; i++) {
        int k = sp[i].at, m = sp[i].mix;
        out[i] = (uint8_t)((a[k] * (256 - m) + a[k + (rw > 1)] * m + 128) >> 8);
    }
    return out;
}
static inline int byte(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void paint_band(int n)
{
    uint8_t b0[WIDEST], b1[WIDEST], bm[WIDEST], ly[WIDEST], lu[WIDEST], lv[WIDEST];
    const struct hv_pic *p = job.pic;
    int st = job.stride, cw = job.sw / 2, ch = job.sh / 2, c0 = (job.y / 2) * (st / 2) + job.x / 2;
    for (int y = n * BAND; y < MIN((n + 1) * BAND, H->oh); y++) {
        const uint8_t *Y = row_for(p->y + job.y * st + job.x, st, job.sw, job.sh, y, across[0], b0, b1, bm, ly);
        if (Y == b0 || Y == bm)
            Y = memcpy(ly, Y, (size_t)H->ow);
        const uint8_t *U = row_for(p->u + c0, st / 2, cw, ch, y, across[1], b0, b1, bm, lu);
        if (U == b0 || U == bm)
            U = memcpy(lu, U, (size_t)H->ow);
        const uint8_t *V = row_for(p->v + c0, st / 2, cw, ch, y, across[1], b0, b1, bm, lv);
        uint32_t *restrict o = job.to->px + y * H->ow;
        int yo = job.yo, yk = job.yk, rv = job.rv, gu = job.gu, gv = job.gv, bu = job.bu;
        for (int i = 0; i < H->ow; i++) {
            int l = (Y[i] - yo) * yk + 128, u = U[i] - 128, v = V[i] - 128;
            int r = byte((l + rv * v) >> 8), g = byte((l - gu * u - gv * v) >> 8), b = byte((l + bu * u) >> 8);
            o[i] = (uint32_t)r << 8 | (uint32_t)g << 16 | (uint32_t)b << 24;
        }
    }
}
static bool nearer(int64_t than, int64_t to)    /* is one still to come between these? */
{
    for (int i = 0; i < HV_PICS; i++) {
        struct hv_pic *p = hv_any(hv, i);
        if (__atomic_load_n(&p->users, __ATOMIC_ACQUIRE) && !p->shown && p->pts > than && p->pts <= to)
            return true;
    }
    struct pqueue *q = &H->reel->q[REEL_V];
    uint32_t end = __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE), i = q->head;
    for (int n = 0; n < 32 && i != end; n++, i++)
        if (q->ent[i % REEL_ENT].pts > than && q->ent[i % REEL_ENT].pts <= to)
            return true;
    return false;
}
/* Is a picture due? Then it is put on an easel for everybody to paint at. */
static bool pick(void)
{
    struct easel *e = NULL;
    for (int i = 0; i < 2; i++) {
        int s = __atomic_load_n(&H->easel[i].state, __ATOMIC_ACQUIRE);
        if (s == E_PAINTING || s == E_DONE)
            return false;
        if (s == E_FREE)
            e = &H->easel[i];
    }
    if (!e || !H->ow)
        return false;
    int64_t now = H->now + 12000;       /* it will be a moment */
    struct hv_pic *best = NULL, *next = NULL;
    int waiting = 0;
    bool over = H->reel->over[REEL_V] && !reel_packet(H->reel, REEL_V) && !hv_busy(hv);
    for (int i = 0; i < HV_PICS; i++) {
        struct hv_pic *p = hv_any(hv, i);
        if (!__atomic_load_n(&p->users, __ATOMIC_ACQUIRE) || p->shown || !hv_ready(p))
            continue;
        if (p->left_out) {
            hv_shown(hv, p);
            continue;
        }
        waiting++;
        if (p->pts <= now) {
            if (!best || p->pts > best->pts)
                best = p;
        } else if (!next || p->pts < next->pts) {
            next = p;
        }
    }
    if (over && !waiting)
        H->pictures_over = true;
    if (!H->first) {
        if (!best && next && (waiting > 3 || over))
            best = next;                /* (the film begins a little after nought) */
    }
    /* on the way to the place nothing is to be seen but the last before it */
    bool seen = best && (H->first || best == next || !nearer(best->pts, now));
    for (int i = 0; best && i < HV_PICS; i++) {
        struct hv_pic *p = hv_any(hv, i);
        if (__atomic_load_n(&p->users, __ATOMIC_ACQUIRE) && !p->shown && hv_ready(p) && (p->pts < best->pts || (p == best && !seen)))
            hv_shown(hv, p);
    }
    if (!best)
        return false;
    if (H->first)
        H->late_ms = (int)((H->now - best->pts) / 1000);
    if (!seen)
        return true;
    int aw, ah, matrix, w, h;
    bool full;
    hv_size(hv, &w, &h, &job.stride, &job.x, &job.y, &aw, &ah, &matrix, &full);
    job.sw = w, job.sh = h;
    job.turn = H->reel->turn & 3;
    job.rw = job.turn & 1 ? h : w;
    if (across_for[0] != job.rw || across_for[1] != H->ow) {
        for (int i = 0; i < H->ow; i++)
            spot(&across[0][i], i, job.rw, H->ow), spot(&across[1][i], i, job.rw / 2, H->ow);
        across_for[0] = job.rw, across_for[1] = H->ow;
    }
    bool hd = matrix == 1 || (matrix != 5 && matrix != 6 && h >= 720);
    job.yo = full ? 0 : 16, job.yk = full ? 256 : 298;
    if (hd)
        job.rv = full ? 403 : 459, job.gu = full ? 48 : 55, job.gv = full ? 120 : 136, job.bu = full ? 475 : 541;
    else
        job.rv = full ? 359 : 409, job.gu = full ? 88 : 100, job.gv = full ? 183 : 208, job.bu = full ? 454 : 516;
    job.pic = best, job.to = e;
    e->pts = best->pts;
    e->state = E_PAINTING;
    __atomic_store_n(&H->bands_done, 0, __ATOMIC_RELAXED);
    H->bands_of = (H->oh + BAND - 1) / BAND;
    __atomic_store_n(&H->next_band, 0, __ATOMIC_RELEASE);
    return true;
}
static bool paint(void)
{
    if (__atomic_load_n(&H->next_band, __ATOMIC_ACQUIRE) >= H->bands_of)
        return false;
    int n = __atomic_fetch_add(&H->next_band, 1, __ATOMIC_ACQ_REL);
    if (n >= H->bands_of)
        return false;
    paint_band(n);
    if (__atomic_add_fetch(&H->bands_done, 1, __ATOMIC_ACQ_REL) == H->bands_of) {
        hv_shown(hv, job.pic);
        H->first = true;
        __atomic_store_n(&job.to->state, E_DONE, __ATOMIC_RELEASE);
    }
    return true;
}

/* ======================================================================
 * Everything in turn
 * ====================================================================== */
static bool feed(void)
{
    struct reel *r = H->reel;
    struct packet *p = reel_packet(r, REEL_V);
    if (!p)
        return false;
    bool late = H->first && p->pts < H->now - 60000;
    if (H->first && p->pts < H->now - 700000) {         /* far behind: on to the next whole picture there has been time for */
        struct pqueue *q = &r->q[REEL_V];
        uint32_t to = 0, n = 0;
        for (uint32_t i = q->head; i != __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE); i++, n++)
            if (n && (q->ent[i % REEL_ENT].flags & REEL_KEY) && q->ent[i % REEL_ENT].pts <= H->now + 300000)
                to = n;
        for (; to; to--)
            reel_used(r, REEL_V);
        p = reel_packet(r, REEL_V);
    }
    hv_hurry(hv, late || p->pts < H->from - 50000);
    int got = hv_feed(hv, reel_bytes(r, REEL_V, p), (int)p->size, p->pts);
    if (got == HV_FULL)
        return false;
    if (got == HV_NOT && !H->closing)
        H->why = hv_why(hv);
    reel_used(r, REEL_V);
    return true;
}
static void set_up(void)
{
    struct reel *r = H->reel;
    hv = NULL, aac = NULL, across_for[0] = -1;
    H->next_band = H->bands_of = 0;
    H->rate = 0;
    if (!(hv = hv_new(grab))) {
        H->why = "There isn't enough memory to show this film. Quit some other programs, and try again.";
        return;
    }
    int got = hv_setup(hv, r->v_extra, r->v_len), st, x, y, matrix;
    bool full;
    if (got == HV_NOT || got == HV_BAD) {
        H->why = hv_why(hv);
        return;
    }
    hv_size(hv, &H->w, &H->h, &st, &x, &y, &H->aw, &H->ah, &matrix, &full);
    if (H->w < 16 || H->h < 16 || H->w > WIDEST || H->h > WIDEST) {
        H->why = "This film's pictures have a size that the Fleapit can't show.";
        return;
    }
    int rate = 0;
    if (r->sound == SOUND_AAC && (aac = aac_new(grab)) != NULL && aac_setup(aac, r->a_extra, r->a_len, &rate))
        H->rate = rate;
    else
        aac = NULL;
    if (r->sound == SOUND_MP3)
        H->rate = r->a_rate;
    if (H->rate < 4000 || H->rate > 96000)
        H->rate = 0;
}
static void start_over(void)
{
    for (int i = 0; i < 2; i++)
        if (H->easel[i].state != E_ON_SHOW)
            H->easel[i].state = E_FREE;
    H->next_band = H->bands_of = 0;
    hv_restart(hv);
    if (aac)
        aac_restart(aac);
    mp3_init(&mp3);
    owed = 0;
    H->made = H->heard = 0;
    H->sound_over = H->pictures_over = H->first = false;
    H->late_ms = 0;
}
static bool work(void)
{
    if (H->why || H->closing)
        return false;
    if (!H->ready || H->begin) {
        if (!try(&setup_lock))
            return false;
        if (!H->ready) {
            set_up();
            if (!H->why)
                __atomic_store_n(&H->ready, true, __ATOMIC_RELEASE);
        } else if (H->begin) {
            start_over();
            __atomic_store_n(&H->begin, 0, __ATOMIC_RELEASE);
        }
        leave(&setup_lock);
        return true;
    }
    bool did = false;
    if (try(&sound_lock)) {
        did = sound_step();
        leave(&sound_lock);
    }
    if (paint())
        return true;
    if (try(&pick_lock)) {
        did |= pick();
        leave(&pick_lock);
    }
    if (try(&feed_lock)) {
        did |= feed();
        leave(&feed_lock);
    }
    return hv_work(hv) || did;
}
bool hands_step(void *about, int16_t which)
{
    (void)which;
    H = about;
    __atomic_add_fetch(&H->inside, 1, __ATOMIC_SEQ_CST);
    bool did = !__atomic_load_n(&H->hold, __ATOMIC_SEQ_CST) && work();
    __atomic_add_fetch(&H->inside, -1, __ATOMIC_SEQ_CST);
    return did;
}
