/* A film's file: see reel.h. Original code. */
#include "reel.h"
#include "kprintf.h"

enum { V_RING = 32 << 20, A_RING = 4 << 20 };
#define CC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) << 32 | r32(p + 4); }
static int r16(const uint8_t *p) { return p[0] << 8 | p[1]; }

/* ---- the queues ---- */
static bool q_room(const struct pqueue *q, uint32_t n)          /* for n bytes, in pieces */
{
    uint32_t t = q->tail, h = __atomic_load_n(&q->head, __ATOMIC_ACQUIRE);
    if (t - h >= REEL_ENT - 600)
        return false;
    if (t == h)
        return n < q->cap / 2;
    uint32_t first = q->ent[h % REEL_ENT].at, used = q->w >= first ? q->w - first : q->cap - first + q->w;
    return q->cap - used > n * 2 + 4096;        /* (and what the end of the ring may waste) */
}
static uint8_t *q_put(struct pqueue *q, uint32_t n, int64_t pts, uint32_t flags)
{
    uint32_t t = q->tail;
    if (n + 64 > q->cap / 2 || t - __atomic_load_n(&q->head, __ATOMIC_ACQUIRE) >= REEL_ENT - 1)
        return NULL;
    if (q->w + n + 16 > q->cap)
        q->w = 0;
    struct packet *p = &q->ent[t % REEL_ENT];
    *p = (struct packet){ q->w, n, pts, flags };
    q->w += n;
    return q->ring + p->at;
}
static void q_done(struct pqueue *q) { __atomic_store_n(&q->tail, q->tail + 1, __ATOMIC_RELEASE); }
struct packet *reel_packet(struct reel *r, int which)
{
    struct pqueue *q = &r->q[which];
    return q->head == __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE) ? NULL : &q->ent[q->head % REEL_ENT];
}
void reel_used(struct reel *r, int which) { __atomic_store_n(&r->q[which].head, r->q[which].head + 1, __ATOMIC_RELEASE); }

/* ---- MP4 and MOV ---- */
struct box { const uint8_t *d; int64_t n; uint32_t type; };
static bool next_box(const uint8_t **p, const uint8_t *end, struct box *b)
{
    if (end - *p < 8)
        return false;
    uint64_t n = r32(*p);
    int head = 8;
    b->type = r32(*p + 4);
    if (n == 1) {
        if (end - *p < 16)
            return false;
        n = r64(*p + 8), head = 16;
    } else if (!n) {
        n = (uint64_t)(end - *p);
    }
    if (n < (uint64_t)head || n > (uint64_t)(end - *p))
        return false;
    b->d = *p + head, b->n = (int64_t)n - head;
    *p += n;
    return true;
}
static bool child(const struct box *in, uint32_t type, struct box *b)
{
    const uint8_t *p = in->d;
    while (next_box(&p, in->d + in->n, b))
        if (b->type == type)
            return true;
    return false;
}
static bool deep(const struct box *in, const uint32_t *path, struct box *b)
{
    struct box x = *in;
    for (; *path; path++) {
        if (!child(&x, *path, b))
            return false;
        x = *b;
    }
    return true;
}
static int64_t to_us(int64_t v, uint32_t scale) { return v / scale * 1000000 + v % scale * 1000000 / scale; }

static void desc_sound(struct reel *r, const uint8_t *d, int64_t n)     /* an esds: its descriptors, one in another */
{
    const uint8_t *end = d + n;
    d += 4;
    while (end - d >= 2) {
        int tag = *d++, len = 0;
        for (int i = 0; i < 4 && d < end; i++) {
            len = len << 7 | (*d & 127);
            if (!(*d++ & 128))
                break;
        }
        if (len > end - d)
            len = (int)(end - d);
        if (tag == 3 && len >= 3) {
            int f = d[2];
            d += 3;
            d += (f & 128 ? 2 : 0) + (f & 32 ? 2 : 0);
            if (f & 64 && d < end)
                d += 1 + *d;
        } else if (tag == 4 && len >= 13) {
            int type = d[0];
            r->sound = type == 0x40 || (type >= 0x66 && type <= 0x68) ? SOUND_AAC : type == 0x69 || type == 0x6b ? SOUND_MP3 : SOUND_OTHER;
            d += 13;
        } else if (tag == 5) {
            r->a_len = MIN(len, (int)sizeof r->a_extra);
            memcpy(r->a_extra, d, (size_t)r->a_len);
            d += len;
        } else {
            d += len;
        }
    }
}
static void name_of(struct reel *r, uint32_t t)
{
    const char *s = t == CC('a', 'c', '-', '3') || t == CC('e', 'c', '-', '3') ? "Dolby" : t == CC('O', 'p', 'u', 's') ? "Opus" : t == CC('f', 'L', 'a', 'C') ? "FLAC" : "another kind";
    memcpy(r->a_name, s, strlen(s) + 1);
}
static bool table(struct reel *r, const struct box *stbl, int which, uint32_t scale, int64_t shift)
{
    struct box stsz, stts, stsc, co, x;
    bool co64 = false;
    if (!child(stbl, CC('s', 't', 's', 'z'), &stsz) || !child(stbl, CC('s', 't', 't', 's'), &stts) || !child(stbl, CC('s', 't', 's', 'c'), &stsc))
        return false;
    if (!child(stbl, CC('s', 't', 'c', 'o'), &co)) {
        if (!child(stbl, CC('c', 'o', '6', '4'), &co))
            return false;
        co64 = true;
    }
    if (stsz.n < 12 || stts.n < 8 || stsc.n < 8 || co.n < 8)
        return false;
    uint32_t same = r32(stsz.d + 4), n = r32(stsz.d + 8), nc = r32(co.d + 4), nsc = r32(stsc.d + 4), ntt = r32(stts.d + 4);
    if (!n)
        return true;
    if (n > 8000000 || (!same && (int64_t)n * 4 > stsz.n - 12) || (int64_t)nc * (co64 ? 8 : 4) > co.n - 8 || (int64_t)nsc * 12 > stsc.n - 8 || (int64_t)ntt * 8 > stts.n - 8)
        return false;
    /* uncompressed sound (and the like) has a sample for each pair of numbers; nothing here does */
    struct shot *s = r->grab(n * sizeof *s);
    if (!s) {
        r->why = "There isn't enough memory to open a film as long as this.";
        return false;
    }
    uint32_t k = 0, per = 0, e = 0;
    for (uint32_t c = 0; c < nc && k < n; c++) {
        while (e < nsc && r32(stsc.d + 8 + e * 12) == c + 1)
            per = r32(stsc.d + 8 + e * 12 + 4), e++;
        int64_t at = co64 ? (int64_t)r64(co.d + 8 + c * 8) : r32(co.d + 8 + c * 4);
        for (uint32_t i = 0; i < per && k < n; i++, k++) {
            s[k].size = same ? same : r32(stsz.d + 12 + k * 4);
            s[k].at = at;
            s[k].flags = 0;
            at += s[k].size;
        }
    }
    n = k;
    int64_t t = 0;
    for (uint32_t i = 0, j = 0; i < ntt; i++)
        for (uint32_t m = r32(stts.d + 8 + i * 8), d = r32(stts.d + 12 + i * 8); m && j < n; m--, j++)
            s[j].pts = t, t += d;
    if (child(stbl, CC('c', 't', 't', 's'), &x) && x.n >= 8) {
        uint32_t m = r32(x.d + 4);
        for (uint32_t i = 0, j = 0; i < m && (int64_t)i * 8 + 16 <= x.n; i++)
            for (uint32_t c = r32(x.d + 8 + i * 8); c && j < n; c--, j++)
                s[j].pts += (int32_t)r32(x.d + 12 + i * 8);
    }
    for (uint32_t i = 0; i < n; i++)
        s[i].pts = to_us(s[i].pts, scale) + shift;
    if (child(stbl, CC('s', 't', 's', 's'), &x) && x.n >= 8) {
        uint32_t m = r32(x.d + 4);
        for (uint32_t i = 0; i < m && (int64_t)i * 4 + 12 <= x.n; i++) {
            uint32_t j = r32(x.d + 8 + i * 4);
            if (j && j <= n)
                s[j - 1].flags = REEL_KEY;
        }
    } else {
        for (uint32_t i = 0; i < n; i++)
            s[i].flags = REEL_KEY;
    }
    r->shot[which] = s, r->nshot[which] = (int)n;
    return true;
}
static bool mp4_track(struct reel *r, const struct box *trak, uint32_t movie_scale)
{
    struct box tkhd, mdhd, hdlr, stbl, stsd, x, elst;
    if (!child(trak, CC('t', 'k', 'h', 'd'), &tkhd) || !deep(trak, (uint32_t[]){ CC('m', 'd', 'i', 'a'), CC('m', 'd', 'h', 'd'), 0 }, &mdhd) ||
        !deep(trak, (uint32_t[]){ CC('m', 'd', 'i', 'a'), CC('h', 'd', 'l', 'r'), 0 }, &hdlr) ||
        !deep(trak, (uint32_t[]){ CC('m', 'd', 'i', 'a'), CC('m', 'i', 'n', 'f'), CC('s', 't', 'b', 'l'), 0 }, &stbl) ||
        !child(&stbl, CC('s', 't', 's', 'd'), &stsd) || hdlr.n < 12 || mdhd.n < 24 || stsd.n < 16)
        return true;                            /* (not one to show) */
    uint32_t kind = r32(hdlr.d + 8);
    int which = kind == CC('v', 'i', 'd', 'e') ? REEL_V : kind == CC('s', 'o', 'u', 'n') ? REEL_A : -1;
    if (which < 0 || r->nshot[which])
        return true;
    bool v1 = mdhd.d[0] == 1;
    uint32_t scale = r32(mdhd.d + (v1 ? 20 : 12));
    if (!scale)
        return false;
    int64_t shift = 0;
    if (deep(trak, (uint32_t[]){ CC('e', 'd', 't', 's'), CC('e', 'l', 's', 't'), 0 }, &elst) && elst.n >= 8) {
        bool e1 = elst.d[0] == 1;
        int sz = e1 ? 20 : 12;
        uint32_t m = r32(elst.d + 4);
        for (uint32_t i = 0; i < m && 8 + (int64_t)(i + 1) * sz <= elst.n; i++) {
            const uint8_t *q = elst.d + 8 + i * (uint32_t)sz;
            int64_t dur = e1 ? (int64_t)r64(q) : r32(q), from = e1 ? (int64_t)r64(q + 8) : (int32_t)r32(q + 4);
            if (from < 0) {
                shift += movie_scale ? to_us(dur, movie_scale) : 0;
            } else {
                shift -= to_us(from, scale);
                break;
            }
        }
    }
    const uint8_t *p = stsd.d + 8;
    struct box en;
    if (!next_box(&p, stsd.d + stsd.n, &en))
        return true;
    if (which == REEL_V) {
        if (en.type != CC('a', 'v', 'c', '1') && en.type != CC('a', 'v', 'c', '3')) {
            if (en.type == CC('m', 'p', '4', 'v') || en.type == CC('j', 'p', 'e', 'g') || en.type == CC('m', 'j', 'p', 'a') || en.type == CC('p', 'n', 'g', ' '))
                r->why = "The pictures in this film are of an old kind (not H.264), which the Fleapit can't show.";
            else if (en.type == CC('h', 'v', 'c', '1') || en.type == CC('h', 'e', 'v', '1'))
                r->why = "This film's pictures are H.265 (HEVC), which is a good deal of work even for a new computer. The Fleapit shows H.264.";
            else
                r->why = "The Fleapit doesn't know this film's kind of pictures. It shows H.264.";
            return en.type == CC('j', 'p', 'e', 'g') || en.type == CC('p', 'n', 'g', ' ');      /* (a cover: there may be a film as well) */
        }
        if (en.n < 78)
            return false;
        struct box in = { en.d + 78, en.n - 78, 0 };
        r->w = r16(en.d + 24), r->h = r16(en.d + 26);
        if (!child(&in, CC('a', 'v', 'c', 'C'), &x) || x.n > 20000)
            return false;
        if (!(r->v_extra = r->grab((size_t)x.n + 16)))
            return false;
        memcpy(r->v_extra, x.d, (size_t)x.n);
        r->v_len = (int)x.n;
        int m = tkhd.d[0] == 1 ? 52 : 40;
        if (tkhd.n >= m + 36) {
            int32_t a = (int32_t)r32(tkhd.d + m), b = (int32_t)r32(tkhd.d + m + 4), c = (int32_t)r32(tkhd.d + m + 12), d = (int32_t)r32(tkhd.d + m + 16);
            r->turn = !a && b > 0 && c < 0 ? 1 : a < 0 && d < 0 && !b ? 2 : !a && b < 0 && c > 0 ? 3 : 0;
        }
    } else {
        int64_t head = 28;
        if (en.n < head)
            return true;
        int ver = r16(en.d + 8);
        if (ver == 1)
            head += 16;
        else if (ver == 2)
            head += 36;
        r->a_rate = (int)(r32(en.d + 24) >> 16);
        struct box in = { en.d + MIN(head, en.n), MAX(en.n - head, 0), 0 };
        if (en.type == CC('m', 'p', '4', 'a')) {
            if (child(&in, CC('e', 's', 'd', 's'), &x) || deep(&in, (uint32_t[]){ CC('w', 'a', 'v', 'e'), CC('e', 's', 'd', 's'), 0 }, &x))
                desc_sound(r, x.d, x.n);
        } else if (en.type == CC('.', 'm', 'p', '3')) {
            r->sound = SOUND_MP3;
        } else {
            r->sound = SOUND_OTHER;
        }
        if (r->sound == SOUND_OTHER || r->sound == SOUND_NONE) {
            r->sound = SOUND_OTHER;
            name_of(r, en.type);
            return true;
        }
    }
    return table(r, &stbl, which, scale, shift);
}
static bool mp4_open(struct reel *r, int (*read)(int64_t, void *, int))
{
    uint8_t h[16];
    int64_t at = 0;
    bool parts = false;
    while (at + 8 <= r->size && read(at, h, 16) >= 8) {
        int64_t n = r32(h);
        uint32_t type = r32(h + 4);
        int head = 8;
        if (n == 1)
            n = (int64_t)r64(h + 8), head = 16;
        else if (!n)
            n = r->size - at;
        if (n < head)
            break;
        if (type == CC('m', 'o', 'o', 'f'))
            parts = true;
        if (type == CC('m', 'o', 'o', 'v')) {
            if (n > 200 << 20 || at + n > r->size)
                break;
            uint8_t *m = r->grab((size_t)n);
            if (!m) {
                r->why = "There isn't enough memory to open this film.";
                return false;
            }
            for (int64_t k = 0; k < n;) {
                int s = (int)MIN(n - k, 4 << 20);
                if (read(at + k, m + k, s) != s) {
                    r->why = "The film's file can't be read.";
                    return false;
                }
                k += s;
            }
            struct box moov = { m + head, n - head, type }, b, mvhd;
            uint32_t scale = 0;
            if (child(&moov, CC('m', 'v', 'h', 'd'), &mvhd) && mvhd.n >= 32) {
                bool v1 = mvhd.d[0] == 1;
                scale = r32(mvhd.d + (v1 ? 20 : 12));
                if (scale)
                    r->length = to_us(v1 ? (int64_t)r64(mvhd.d + 24) : r32(mvhd.d + 16), scale);
            }
            if (child(&moov, CC('m', 'v', 'e', 'x'), &b))
                parts = true;
            const uint8_t *p = moov.d;
            while (next_box(&p, moov.d + moov.n, &b))
                if (b.type == CC('t', 'r', 'a', 'k') && !mp4_track(r, &b, scale)) {
                    if (!r->why)
                        r->why = "This film's file is damaged.";
                    return false;
                }
            if (!r->nshot[REEL_V]) {
                if (!r->why)
                    r->why = parts ? "This film is in a thousand little pieces, as they come from the web. The Fleapit needs it in one." :
                             r->nshot[REEL_A] || r->sound ? "There are no pictures in this file, only sound. Jukebox is the place for that." : "There is no film in this file.";
                return false;
            }
            r->why = NULL;
            const struct shot *last = &r->shot[REEL_V][r->nshot[REEL_V] - 1];
            if (r->length <= 0 || r->length < last->pts / 2)
                r->length = last->pts;
            return true;
        }
        at += n;
    }
    r->why = at < r->size ? "This film's file is damaged, or only part of it is here." : "This film was never finished: the page that says where everything is isn't there.";
    return false;
}

/* ---- Matroska ---- */
static int vint(const uint8_t *p, int n, int64_t *v, bool keep)         /* bytes it took; 0: not all here; -1: wrong */
{
    if (n < 1)
        return 0;
    int l = 1;
    while (l <= 8 && !(p[0] & 0x100 >> l))
        l++;
    if (l > 8)
        return -1;
    if (n < l)
        return 0;
    uint64_t x = keep ? p[0] : p[0] & (0xffu >> l), ones = p[0] & (0xffu >> l);
    bool all = ones == (0xffu >> l);
    for (int i = 1; i < l; i++)
        x = x << 8 | p[i], all = all && p[i] == 0xff;
    *v = !keep && all ? -1 : (int64_t)x;        /* -1: as long as it turns out to be */
    return l;
}
static int element(const uint8_t *p, int n, int64_t *id, int64_t *len)
{
    int a = vint(p, n, id, true);
    if (a <= 0)
        return a;
    if (a > 4)
        return -1;
    int b = vint(p + a, n - a, len, false);
    return b <= 0 ? b : a + b;
}
static int64_t number(const uint8_t *p, int64_t n)
{
    uint64_t v = 0;
    for (int64_t i = 0; i < n && i < 8; i++)
        v = v << 8 | p[i];
    return (int64_t)v;
}
static int64_t whole(const uint8_t *p, int64_t n)       /* a floating-point number, its whole part */
{
    uint64_t v = (uint64_t)number(p, n);
    int e = n == 4 ? (int)(v >> 23 & 255) - 127 : (int)(v >> 52 & 2047) - 1023;
    uint64_t m = n == 4 ? (v & 0x7fffff) << 29 | 1ull << 52 : (v & 0xfffffffffffffull) | 1ull << 52;
    return e < 0 || (n != 4 && n != 8) ? 0 : e > 62 ? 0 : e >= 52 ? (int64_t)(m << MIN(e - 52, 10)) : (int64_t)(m >> (52 - e));
}
struct el { const uint8_t *d; int64_t n, id; };
static bool next_el(const uint8_t **p, const uint8_t *end, struct el *e)
{
    int k = element(*p, (int)MIN(end - *p, 1 << 30), &e->id, &e->n);
    if (k <= 0)
        return false;
    if (e->n < 0 || e->n > end - *p - k)
        e->n = end - *p - k;
    e->d = *p + k;
    *p = e->d + e->n;
    return true;
}
static bool is(const struct el *e, const char *s) { return e->n >= (int64_t)strlen(s) && !memcmp(e->d, s, strlen(s)); }
static bool mkv_track(struct reel *r, const struct el *t)
{
    const uint8_t *p = t->d, *q;
    struct el e, x, codec = { 0 }, priv = { 0 };
    int64_t num = 0, type = 0, step = 0, delay = 0, rate = 8000, chans = 1;
    int w = 0, h = 0, dw = 0, dh = 0, strip = 0;
    uint8_t stripped[32];
    bool odd = false;
    while (next_el(&p, t->d + t->n, &e)) {
        q = e.d;
        if (e.id == 0xd7) num = number(e.d, e.n);
        else if (e.id == 0x83) type = number(e.d, e.n);
        else if (e.id == 0x86) codec = e;
        else if (e.id == 0x63a2) priv = e;
        else if (e.id == 0x56aa) delay = number(e.d, e.n) / 1000;
        else if (e.id == 0x23e383) step = number(e.d, e.n) / 1000;
        else if (e.id == 0xe0) {
            while (next_el(&q, e.d + e.n, &x)) {
                int v = (int)number(x.d, x.n);
                if (x.id == 0xb0) w = v;
                else if (x.id == 0xba) h = v;
                else if (x.id == 0x54b0) dw = v;
                else if (x.id == 0x54ba) dh = v;
            }
        } else if (e.id == 0xe1) {
            while (next_el(&q, e.d + e.n, &x))
                if (x.id == 0xb5) rate = whole(x.d, x.n);
                else if (x.id == 0x9f) chans = number(x.d, x.n);
        } else if (e.id == 0x6d80) {            /* how it was packed */
            const uint8_t *a = e.d, *b, *c;
            struct el en, co, s;
            while (next_el(&a, e.d + e.n, &en))
                for (b = en.d; next_el(&b, en.d + en.n, &co);)
                    if (co.id == 0x5034) {
                        int64_t how = 0;
                        for (c = co.d; next_el(&c, co.d + co.n, &s);)
                            if (s.id == 0x4254)
                                how = number(s.d, s.n);
                            else if (s.id == 0x4255 && s.n <= 32)
                                memcpy(stripped, s.d, (size_t)s.n), strip = (int)s.n;
                        odd = odd || how != 3;
                    } else if (co.id == 0x5035) {
                        odd = true;
                    }
        }
    }
    if (type == 1 && !r->v_num) {
        if (!is(&codec, "V_MPEG4/ISO/AVC")) {
            r->why = is(&codec, "V_MPEGH") ? "This film's pictures are H.265 (HEVC), which is a good deal of work even for a new computer. The Fleapit shows H.264." :
                     "The Fleapit doesn't know this film's kind of pictures. It shows H.264.";
            return false;
        }
        if (odd || priv.n < 7 || priv.n > 20000) {
            r->why = "This film was packed in a way the Fleapit can't undo.";
            return false;
        }
        if (!(r->v_extra = r->grab((size_t)priv.n + 16)))
            return false;
        memcpy(r->v_extra, priv.d, (size_t)priv.n);
        r->v_len = (int)priv.n, r->v_num = (int)num, r->w = w, r->h = h;
        if (dw > 0 && dh > 0)
            r->dw = dw, r->dh = dh;
        memcpy(r->strip[0], stripped, sizeof stripped), r->strip_n[0] = strip;
    } else if (type == 2 && !r->a_num && !odd) {
        r->a_rate = (int)rate;
        if (is(&codec, "A_AAC")) {
            static const int rates[13] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
            r->sound = SOUND_AAC;
            r->a_len = (int)MIN(priv.n, (int64_t)sizeof r->a_extra);
            if (r->a_len)
                memcpy(r->a_extra, priv.d, (size_t)r->a_len);
            if (!r->a_len) {
                int k = 0;
                while (k < 12 && rates[k] > rate)
                    k++;
                r->a_extra[0] = (uint8_t)(2 << 3 | k >> 1), r->a_extra[1] = (uint8_t)(k << 7 | (int)chans << 3), r->a_len = 2;
            }
        } else if (is(&codec, "A_MPEG/L3")) {
            r->sound = SOUND_MP3;
        } else {
            if (r->sound == SOUND_NONE) {       /* (there may be another sound track after it that will do) */
                r->sound = SOUND_OTHER;
                name_of(r, is(&codec, "A_AC3") || is(&codec, "A_EAC3") ? CC('a', 'c', '-', '3') : is(&codec, "A_OPUS") ? CC('O', 'p', 'u', 's') : is(&codec, "A_FLAC") ? CC('f', 'L', 'a', 'C') : 0);
            }
            return true;
        }
        r->a_num = (int)num;
        r->a_delay = MAX(0, MIN(delay, 1000000));
        r->a_step = step ? step : (int64_t)(r->sound == SOUND_MP3 ? 1152 : 1024) * 1000000 / MAX(rate, 1);
        memcpy(r->strip[1], stripped, sizeof stripped), r->strip_n[1] = strip;
    }
    return true;
}
static bool mkv_open(struct reel *r, int (*read)(int64_t, void *, int))
{
    uint8_t h[32];
    int64_t at = 0, id, n, seg = -1, end = r->size, cues = 0;
    r->mkv = true;
    r->scale = 1000000;
    bool infos = false, tracks = false, did_cues = false;
    int64_t dur = 0;
    for (int turns = 0; turns < 400 && at < r->size;) {
        int got = read(at, h, 32), k = element(h, got, &id, &n);
        if (k <= 0)
            break;
        turns++;
        if (id == 0x18538067) {                 /* the segment: go in */
            at += k, seg = at;
            if (n >= 0)
                end = MIN(end, at + n);
            continue;
        }
        if (id == 0x1f43b675) {
            if (!r->clusters)
                r->clusters = at;
            if (!did_cues && cues && tracks) {
                at = cues, cues = 0;
                continue;
            }
            break;
        }
        if ((id == 0x1549a966 || id == 0x1654ae6b || id == 0x1c53bb6b || id == 0x114d9b74) && n > 0 && n < 32 << 20) {
            uint8_t *m = r->grab((size_t)n);
            if (!m) {
                r->why = "There isn't enough memory to open this film.";
                return false;
            }
            int s = 0, g;
            while (s < n && (g = read(at + k + s, m + s, (int)MIN(n - s, 4 << 20))) > 0)
                s += g;
            const uint8_t *p = m, *q;
            struct el e, x;
            if (id == 0x1549a966 && !infos) {
                infos = true;
                while (next_el(&p, m + s, &e))
                    if (e.id == 0x2ad7b1) r->scale = MAX(number(e.d, e.n), 1);
                    else if (e.id == 0x4489) dur = whole(e.d, e.n);
            } else if (id == 0x1654ae6b && !tracks) {
                tracks = true;
                while (next_el(&p, m + s, &e))
                    if (e.id == 0xae && !mkv_track(r, &e))
                        return false;
            } else if (id == 0x114d9b74) {
                while (next_el(&p, m + s, &e))
                    if (e.id == 0x4dbb) {
                        int64_t what = 0, where = -1;
                        for (q = e.d; next_el(&q, e.d + e.n, &x);)
                            if (x.id == 0x53ab) what = number(x.d, x.n);
                            else if (x.id == 0x53ac) where = number(x.d, x.n);
                        if (what == 0x1c53bb6b && where >= 0 && seg >= 0)
                            cues = seg + where;
                    }
            } else if (id == 0x1c53bb6b && !did_cues) {
                did_cues = true;
                int cap = (int)(s / 10) + 1;
                if ((r->cue = r->grab((size_t)cap * sizeof *r->cue)))
                    while (next_el(&p, m + s, &e))
                        if (e.id == 0xbb && r->ncue < cap) {
                            int64_t t = 0, where = -1, tr = 0;
                            for (q = e.d; next_el(&q, e.d + e.n, &x);)
                                if (x.id == 0xb3) {
                                    t = number(x.d, x.n);
                                } else if (x.id == 0xb7) {
                                    const uint8_t *c = x.d;
                                    struct el y;
                                    int64_t tt = 0, w = -1;
                                    while (next_el(&c, x.d + x.n, &y))
                                        if (y.id == 0xf7) tt = number(y.d, y.n);
                                        else if (y.id == 0xf1) w = number(y.d, y.n);
                                    if (tr != r->v_num)
                                        tr = tt, where = w;
                                }
                            if (where >= 0 && tr == r->v_num)
                                r->cue[r->ncue++] = (struct cue){ (t & 0x1ffffffff) * MIN(r->scale, 1000000000) / 1000, seg + where };
                        }
                if (r->clusters)
                    break;
            }
        }
        if (n < 0)
            break;
        at += k + n;
    }
    if (!r->v_num || !r->clusters) {
        if (!r->why)
            r->why = r->a_num ? "There are no pictures in this file, only sound." : "This film's file is damaged, or only part of it is here.";
        return false;
    }
    r->size = end;
    r->scale = MIN(r->scale, 1000000000);
    r->length = MAX(0, MIN(dur, 1ll << 33)) * r->scale / 1000;
    r->part_cap = 24 << 20;
    r->part = r->grab((size_t)r->part_cap);
    if (!r->part) {
        r->why = "There isn't enough memory to show this film.";
        return false;
    }
    return true;
}
static void mkv_frame(struct reel *r, int which, const uint8_t *d, int n, int64_t pts, bool key)
{
    if (which == REEL_V) {
        if (key)
            r->seen_key = true;
        if (!r->seen_key)
            return;
    }
    int s = r->strip_n[which];
    uint8_t *to = q_put(&r->q[which], (uint32_t)(n + s), pts, key ? REEL_KEY : 0);
    if (!to)
        return;
    memcpy(to, r->strip[which], (size_t)s);
    memcpy(to + s, d, (size_t)n);
    q_done(&r->q[which]);
}
static void mkv_block(struct reel *r, const uint8_t *d, int64_t n, bool simple, bool key)
{
    int64_t tr;
    int k = vint(d, (int)MIN(n, 8), &tr, false);
    if (k <= 0 || n < k + 3)
        return;
    int which = tr == r->v_num ? REEL_V : r->a_num && tr == r->a_num && (r->sound == SOUND_AAC || r->sound == SOUND_MP3) ? REEL_A : -1;
    if (which < 0)
        return;
    int64_t pts = (r->cluster_ms + (int16_t)r16(d + k)) * r->scale / 1000;
    int flags = d[k + 2], lace = flags >> 1 & 3;
    if (simple)
        key = flags & 128;
    pts -= which == REEL_A ? r->a_delay : 0;
    const uint8_t *p = d + k + 3, *end = d + n;
    if (!lace) {
        mkv_frame(r, which, p, (int)(end - p), pts, key);
        return;
    }
    if (p >= end)
        return;
    int count = *p++ + 1, size[256];
    int64_t sum = 0;
    for (int i = 0; i < count - 1; i++) {
        int64_t v = 0;
        if (lace == 1) {
            do {
                if (p >= end)
                    return;
                v += *p;
            } while (*p++ == 255);
        } else if (lace == 3) {
            int l = vint(p, (int)MIN(end - p, 8), &v, false);
            if (l <= 0)
                return;
            p += l;
            if (i)
                v = size[i - 1] + v - ((1ll << (7 * l - 1)) - 1);
        } else {
            v = (end - p) / count;
        }
        if (v < 0 || v > end - p)
            return;
        size[i] = (int)v, sum += v;
    }
    if (sum > end - p)
        return;
    size[count - 1] = (int)(end - p - sum);
    for (int i = 0; i < count; p += size[i++])
        mkv_frame(r, which, p, size[i], pts + (which == REEL_A ? i * r->a_step : 0), key);
}
static void mkv_took(struct reel *r, const uint8_t *d, int len)
{
    int k = (int)MIN(r->skip, (int64_t)len);
    r->skip -= k, d += k, len -= k;
    memcpy(r->part + r->part_n, d, (size_t)len);
    r->part_n += len;
    const uint8_t *p = r->part, *end = p + r->part_n;
    while (p < end) {
        if (r->lost) {                          /* (a cluster begins with 1f 43 b6 75) */
            while (end - p >= 4 && r32(p) != 0x1f43b675)
                p++;
            if (end - p < 4)
                break;
            r->lost = false;
        }
        int64_t id, n;
        int h = element(p, (int)(end - p), &id, &n);
        if (!h)
            break;
        if (h < 0) {
            r->lost = true, p++;
            continue;
        }
        if (id == 0x1f43b675 || id == 0xa0) {   /* go in: a cluster, or a group of a block and what is said of it */
            if (id == 0xa0) {
                if (n > r->part_cap - REEL_STEP - 64 || n < 0) {
                    r->lost = true, p++;
                    continue;
                }
                if (end - p - h < n)
                    break;
                const uint8_t *q = p + h;
                struct el e, b = { 0 };
                bool ref = false;
                while (next_el(&q, p + h + n, &e))
                    if (e.id == 0xa1) b = e;
                    else if (e.id == 0xfb) ref = true;
                if (b.d)
                    mkv_block(r, b.d, b.n, false, !ref);
                p += h + n;
            } else {
                p += h;
            }
            continue;
        }
        if (n < 0) {
            r->lost = true, p++;
            continue;
        }
        if (id == 0xe7 || id == 0xa3) {
            if (n > r->part_cap - REEL_STEP - 64) {
                r->lost = true, p++;
                continue;
            }
            if (end - p - h < n)
                break;
            if (id == 0xe7)
                r->cluster_ms = number(p + h, n) & 0x1ffffffff;
            else
                mkv_block(r, p + h, n, true, false);
            p += h + n;
            continue;
        }
        if (end - p - h < n) {                  /* anything else is passed over */
            r->skip = n - (end - p - h);
            p = end;
            break;
        }
        p += h + n;
    }
    memmove(r->part, p, (size_t)(end - p));
    r->part_n = (int)(end - p);
}

/* ---- both ---- */
bool reel_open(struct reel *r, int64_t size, int (*read)(int64_t, void *, int), void *(*grab)(size_t))
{
    uint8_t h[16];
    memset(r, 0, sizeof *r);
    r->size = size, r->grab = grab;
    if (size < 16 || read(0, h, 16) != 16) {
        r->why = "The film's file can't be read.";
        return false;
    }
    uint32_t t = r32(h + 4);
    bool ok;
    if (r32(h) == 0x1a45dfa3)
        ok = mkv_open(r, read);
    else if (t == CC('f', 't', 'y', 'p') || t == CC('m', 'o', 'o', 'v') || t == CC('m', 'd', 'a', 't') || t == CC('f', 'r', 'e', 'e') || t == CC('w', 'i', 'd', 'e') || t == CC('s', 'k', 'i', 'p') || t == CC('p', 'n', 'o', 't'))
        ok = mp4_open(r, read);
    else
        r->why = r32(h) == CC('R', 'I', 'F', 'F') ? "This is an AVI film, from before H.264. The Fleapit shows MP4, MOV and MKV films." :
                 "This isn't a film the Fleapit knows. It shows MP4, MOV and MKV films with H.264 pictures.", ok = false;
    if (!ok)
        return false;
    if (r->sound == SOUND_OTHER)
        r->nshot[REEL_A] = 0;
    bool a = r->sound == SOUND_AAC || r->sound == SOUND_MP3;
    r->q[0].cap = V_RING, r->q[1].cap = A_RING;
    r->q[0].ring = grab(V_RING), r->q[1].ring = a ? grab(A_RING) : NULL;
    if (!r->q[0].ring || (a && !r->q[1].ring)) {
        r->why = "There isn't enough memory to show this film. Quit some other programs, and try again.";
        return false;
    }
    reel_seek(r, 0);
    return true;
}
void reel_seek(struct reel *r, int64_t us)
{
    for (int i = 0; i < 2; i++)
        r->q[i].head = r->q[i].tail = 0, r->q[i].w = 0, r->lo[i] = -1, r->over[i] = false;
    if (!r->mkv) {
        int k = 0;
        int64_t from = 0;
        for (int i = 0; i < r->nshot[0]; i++)
            if (r->shot[0][i].flags & REEL_KEY) {
                if (r->shot[0][i].pts > us)
                    break;
                k = i;
            }
        r->next[0] = k;
        from = us - 100000;                     /* (a little earlier: a decoder of sound has to warm up) */
        int lo = 0, hi = r->nshot[1];
        while (lo < hi) {
            int m = (lo + hi) / 2;
            if (r->shot[1][m].pts < from)
                lo = m + 1;
            else
                hi = m;
        }
        r->next[1] = lo;
        return;
    }
    r->part_n = 0, r->skip = 0, r->lost = false, r->seen_key = us <= 0;
    r->at = r->clusters;
    if (us <= 0)
        return;
    if (r->ncue) {
        for (int i = 0; i < r->ncue && r->cue[i].us <= us; i++)
            r->at = r->cue[i].at;
    } else if (r->length > 0) {                 /* no list: somewhere near, and a little before */
        int64_t back = MIN(us, 8000000);
        r->at = r->clusters + (int64_t)((uint64_t)((r->size - r->clusters) / 1000) * (uint64_t)((us - back) / 1000) / (uint64_t)MAX(r->length / 1000, 1)) * 1000;
        r->lost = true;
    }
}
bool reel_want(struct reel *r, int which, int64_t *at, int *len)
{
    if (r->lo[which] >= 0 || r->over[which])
        return false;
    if (r->mkv) {
        if (which)
            return false;
        bool a = r->a_num && r->q[1].ring;
        if (!q_room(&r->q[0], REEL_STEP * 4) || (a && !q_room(&r->q[1], REEL_STEP)))
            return false;
        int64_t n = MIN((int64_t)REEL_STEP, r->size - r->at);
        if (n <= 0) {
            r->over[0] = r->over[1] = true;
            return false;
        }
        *at = r->lo[0] = r->at, *len = (int)n;
        r->at += n;
        return true;
    }
    int i = r->next[which], n = r->nshot[which];
    const struct shot *s = r->shot[which];
    while (i < n && (!s[i].size || s[i].size > 12 << 20 || s[i].at + s[i].size > r->size))
        r->next[which] = ++i;                   /* not there, or nonsense */
    if (i >= n || !r->q[which].ring) {
        r->over[which] = true;
        return false;
    }
    int64_t lo = s[i].at, hi = lo + s[i].size;
    int most = which ? 128 << 10 : REEL_STEP, k = i + 1;
    while (k < n && k - i < 500 && s[k].at >= hi && s[k].at <= hi + 65536 && s[k].at + s[k].size - lo <= most)
        hi = s[k].at + s[k].size, k++;
    if (!q_room(&r->q[which], (uint32_t)(hi - lo)))
        return false;
    *at = r->lo[which] = lo, *len = (int)(hi - lo);
    return true;
}
void reel_took(struct reel *r, int which, int64_t at, const uint8_t *d, int len)
{
    if (r->lo[which] != at)
        return;
    r->lo[which] = -1;
    if (r->mkv) {
        mkv_took(r, d, len);
        return;
    }
    const struct shot *s = r->shot[which];
    int i = r->next[which];
    do {
        if (s[i].at < at || s[i].at + s[i].size > at + len)
            break;
        uint8_t *to = q_put(&r->q[which], s[i].size, s[i].pts, s[i].flags);
        if (!to)
            break;
        memcpy(to, d + (s[i].at - at), s[i].size);
        q_done(&r->q[which]);
        i++;
    } while (i < r->nshot[which]);
    r->next[which] = i > r->next[which] ? i : r->next[which] + 1;       /* (it could not be read: go on past it) */
}
