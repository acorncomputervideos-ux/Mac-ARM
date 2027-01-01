#pragma once
/*
 * The Fleapit's projector (original code; docs/FLEAPIT.md): the program's
 * own side of showing a film, on core 0. It opens the file, hands it to
 * the reel piece by piece, plays the sound, keeps the time, and says when
 * a painted picture is to be seen. The heavy work is hands.h's.
 */
#include "apps/fleapit/hands.h"

enum { SND_FRAMES = 2048 };
enum { F_NONE, F_OPENING, F_READY, F_FAILED };
static struct {
    int state;
    bool playing, over;                 /* playing: as far as the person is concerned */
    const char *why;
    char path[512];
    int64_t size, length, now;          /* now: micros into it */
    struct reel reel;
    struct hands h;
    int store, asked[2], gen;           /* asked: a read is on its way, for pictures and for sound */
    uint8_t *tray;
    int tray_n;
    void *loans[24];
    int nloans;
    bool rolling, hired;
    int64_t last;                       /* NFMicros at the last look */
    int shown;                          /* the easel being looked at, or -1 */
    int pw, ph;                         /* its picture's shape as it should be seen */
} f = { .store = -1, .shown = -1 };

static void *borrow(size_t n)
{
    if (n > 0x40000000 || f.nloans >= (int)ARRAY_SIZE(f.loans))
        return NULL;
    void *p = NFBorrow((int32_t)n);
    if (p)
        f.loans[f.nloans++] = p;
    return p;
}
static void give_back(void *p)
{
    for (int i = 0; p && i < f.nloans; i++)
        if (f.loans[i] == p) {
            f.loans[i] = f.loans[--f.nloans];
            NFGiveBack(p);
            return;
        }
}
static void serve(void)                 /* a helper is waiting for memory */
{
    size_t n = __atomic_load_n(&f.h.need, __ATOMIC_ACQUIRE);
    if (!n)
        return;
    f.h.got = f.h.closing ? NULL : borrow(n);
    __atomic_store_n(&f.h.need, 0, __ATOMIC_RELEASE);
}
static void everybody_out(void)         /* of the workshop; they stay out until hold is nought */
{
    __atomic_store_n(&f.h.hold, 1, __ATOMIC_SEQ_CST);
    for (int i = 0; i < 2000 && __atomic_load_n(&f.h.inside, __ATOMIC_SEQ_CST) && NFHelpers(); i++) {
        serve();
        NFRest(1000);
    }
}
static void back_in(void) { __atomic_store_n(&f.h.hold, 0, __ATOMIC_SEQ_CST); }

/* ---- the sound ---- */
static SndChannelPtr chan;
static Ptr heads, sbuf[2];
static uint32_t spos[2], slen[2];       /* where in pcm each half begins, and how much of it is film */
static volatile int sdue;               /* the half being heard */
static volatile int64_t sdue_at;
static int loudness = 80;
static void set_loudness(int v)
{
    loudness = MAX(0, MIN(100, v));
    uint32_t g = (uint32_t)(loudness * loudness * 256 / 10000);
    SndCommand c = { volumeCmd, 0, (int32_t)(g << 16 | g) };
    if (chan)
        SndDoImmediate(chan, &c);
}
static void fill(int i)
{
    uint32_t at = f.h.heard, n = MIN(__atomic_load_n(&f.h.made, __ATOMIC_ACQUIRE) - at, (uint32_t)SND_FRAMES);
    int16_t *o = (int16_t *)(void *)Gn(sbuf[i] + 16, SND_FRAMES * 4);
    for (uint32_t k = 0; k < n; k++) {
        const int16_t *s = &f.h.pcm[(at + k) % PCM_CAP * 2];
        o[k * 2] = (int16_t)__builtin_bswap16((uint16_t)s[0]), o[k * 2 + 1] = (int16_t)__builtin_bswap16((uint16_t)s[1]);
    }
    spos[i] = at, slen[i] = n;
    uint32_t all = n ? n : 512;         /* nothing ready: a short silence, and the film waits */
    if (!n)
        memset(o, 0, 512 * 4);
    __atomic_store_n(&f.h.heard, at + n, __ATOMIC_RELEASE);
    wr32(sbuf[i], all), wr32(sbuf[i] + 4, 1);
}
static void sound_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd != SND_DOUBLEBACK || !f.rolling)
        return;
    sdue = (cmd->param1 & 1) ^ 1;
    sdue_at = NFMicros();
    fill(cmd->param1 & 1);
}
static uint32_t frame_now(void)         /* of pcm: the one being heard */
{
    int i = sdue;
    return spos[i] + MIN((uint32_t)((NFMicros() - sdue_at) * f.h.rate / 1000000), slen[i]);
}
static void hush(void)
{
    if (!chan)
        return;
    uint32_t at = frame_now();
    SndDisposeChannel(chan, true);
    chan = 0;
    f.h.heard = at;                     /* what was not heard yet is still in pcm */
}
static void speak_up(void)
{
    if (!f.h.rate || chan)
        return;
    if (!heads)
        heads = NewPtrClear(24), sbuf[0] = NewPtrClear(16 + SND_FRAMES * 4), sbuf[1] = NewPtrClear(16 + SND_FRAMES * 4);
    if (!heads || !sbuf[0] || !sbuf[1] || SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        return;
    }
    SndSetNativeCallBack(chan, sound_back);
    set_loudness(loudness);
    wr16(heads, 2), wr16(heads + 2, 16), wr16(heads + 4, 0), wr16(heads + 6, 0);
    wr32(heads + 8, (uint32_t)f.h.rate << 16);
    wr32(heads + 12, sbuf[0]), wr32(heads + 16, sbuf[1]), wr32(heads + 20, 0);
    fill(0), fill(1);
    sdue = 0, sdue_at = NFMicros();
    if (SndPlayDoubleBuffer(chan, heads) != noErr) {
        SndDisposeChannel(chan, true);
        chan = 0;
    }
}

/* ---- the file ---- */
static int read_now(int64_t at, void *to, int n)        /* while it is being opened */
{
    int done = 0;
    while (done < n && at < f.size) {
        int k = (int)MIN(MIN((int64_t)(n - done), f.size - at), (int64_t)(4 << 20));
        NFStoreResult r;
        if (NFStoreRead(f.store, at, k, -1) < 0)
            return done;
        int64_t t0 = NFMicros();
        while (!NFStoreDone(f.store, &r, (uint8_t *)to + done, k)) {
            if (NFMicros() - t0 > 20000000)
                return done;
            NFRest(1000);
        }
        if (r.error || r.len <= 0)
            return done;
        done += r.len, at += r.len;
    }
    return done;
}
static void fetch(void)                 /* keep the reel full */
{
    NFStoreResult r;
    while (f.store >= 0 && NFStoreDone(f.store, &r, f.tray, f.tray_n)) {
        if (r.op != kStoreRead || r.tag < 0 || r.tag >> 1 != f.gen)
            continue;                   /* from before a jump */
        int which = r.tag & 1;
        f.asked[which] = 0;
        if (r.error || r.len <= 0) {
            f.why = r.error ? "The rest of this film can't be read. Is the stick still in?" : NULL;
            f.state = r.error ? F_FAILED : f.state;
            continue;
        }
        reel_took(&f.reel, which, r.at, f.tray, r.len);
    }
    for (int w = 0; w < 2 && f.state == F_READY; w++) {
        int64_t at;
        int len;
        if (!f.asked[w] && reel_want(&f.reel, w, &at, &len)) {
            if (len > f.tray_n) {
                give_back(f.tray);
                f.tray = borrow((size_t)len), f.tray_n = f.tray ? len : 0;
                if (!f.tray) {
                    f.why = "There isn't enough memory to go on with this film.", f.state = F_FAILED;
                    return;
                }
            }
            if (NFStoreRead(f.store, at, len, f.gen << 1 | w) >= 0)
                f.asked[w] = 1;
        }
    }
}

/* ---- for the program ---- */
static void film_close(void)
{
    f.rolling = false;
    hush();
    if (f.hired) {
        f.h.closing = true;
        everybody_out();
        serve();
        NFHelpersStop();
    }
    f.hired = false;
    if (f.store >= 0)
        NFStoreClose(f.store);
    while (f.nloans)
        NFGiveBack(f.loans[--f.nloans]);
    memset(&f, 0, sizeof f);
    f.store = -1, f.shown = -1;
}
static void film_seek(int64_t us)
{
    if (f.state != F_READY)
        return;
    us = MAX((int64_t)0, MIN(us, MAX(f.length - 500000, 0)));
    f.rolling = false;
    hush();
    everybody_out();
    reel_seek(&f.reel, us);
    f.gen = (f.gen + 1) & 0xffffff;
    f.asked[0] = f.asked[1] = 0;
    f.h.from = f.h.now = f.now = us;
    f.h.first = false;
    f.h.begin = 1;
    f.over = false;
    back_in();
}
static bool film_size(int w, int h)     /* how large the pictures are to be painted */
{
    if (w == f.h.ow && h == f.h.oh)
        return true;
    bool there = f.hired;
    if (there)
        everybody_out();
    for (int i = 0; i < 2; i++) {
        give_back(f.h.easel[i].px);
        f.h.easel[i].px = NULL, f.h.easel[i].state = E_FREE;
    }
    f.shown = -1;
    f.h.next_band = f.h.bands_of = 0;
    f.h.ow = f.h.oh = 0;
    if (w > 0 && h > 0) {
        f.h.easel[0].px = borrow((size_t)(w * h) * 4), f.h.easel[1].px = borrow((size_t)(w * h) * 4);
        if (f.h.easel[0].px && f.h.easel[1].px)
            f.h.ow = w, f.h.oh = h;
    }
    if (there)
        back_in();
    if (there && f.h.ow && f.h.first && !f.rolling)
        film_seek(f.now);               /* the picture it has stopped at, in the new size */
    return f.h.ow > 0;
}
static bool film_open(const char *path, int64_t from)
{
    film_close();
    f.state = F_FAILED;
    ksnprintf(f.path, sizeof f.path, "%s", path);
    f.size = NFFileSize(path);
    if (f.size < 0)
        f.why = "This film isn't there any more. Is its stick in?";
    else if (f.size > 0xffffffffLL)
        f.why = "This file is over 4 GB, which is more than the Fleapit can take in.";
    if (f.why)
        return false;
    f.store = NFStoreNew();
    if (f.store < 0 || NFStoreAddFile(f.store, path, (uint32_t)f.size, true) < 0 || NFStorePrepare(f.store, false, -1) < 0) {
        f.why = "This film can't be read.";
        return false;
    }
    NFStoreResult r;
    for (int i = 0; i < 20000 && !NFStoreDone(f.store, &r, NULL, 0); i++)
        NFRest(1000);
    if (!reel_open(&f.reel, f.size, read_now, borrow)) {
        f.why = f.reel.why ? f.reel.why : "This film can't be read.";
        return false;
    }
    f.length = f.reel.length;
    f.tray = borrow(2 << 20), f.tray_n = 2 << 20;
    f.h.pcm = borrow(PCM_CAP * 4);
    if (!f.tray || !f.h.pcm) {
        f.why = "There isn't enough memory to show this film. Quit some other programs, and try again.";
        return false;
    }
    f.h.reel = &f.reel;
    f.state = F_READY;
    from = MAX((int64_t)0, MIN(from, MAX(f.length - 1000000, 0)));
    if (from)
        reel_seek(&f.reel, from);
    f.h.from = f.h.now = f.now = from;
    f.h.begin = 1;
    f.hired = true;
    if (!NFHelpersStart(hands_step, &f.h, 3)) {
        f.hired = false;
        f.state = F_FAILED, f.why = "Another program is using the rest of the computer's cores. Quit it, and try again.";
        return false;
    }
    return true;
}
static void film_play(bool on)
{
    f.playing = on;
    if (!on && f.rolling) {
        f.rolling = false;
        hush();
        if (f.h.rate)
            f.h.now = f.now;
    }
}
/* As often as possible. True: there is another picture to be seen. */
static bool film_tick(void)
{
    if (f.state != F_READY)
        return false;
    serve();
    if (f.h.why || !NFHelpers()) {
        f.why = f.h.why ? (const char *)f.h.why : "Something in this film was too much for the Fleapit.";
        f.state = F_FAILED;
        f.rolling = false;
        hush();
        return true;
    }
    fetch();
    if (!f.h.ready || f.h.begin)
        return false;
    if (!f.pw) {
        int w = f.h.w, h = f.h.h;
        if (f.reel.dw > 0 && f.reel.dh > 0)
            w = f.reel.dw, h = f.reel.dh;
        else if (f.h.aw > 0 && f.h.ah > 0)
            w = w * f.h.aw / f.h.ah;
        f.pw = f.reel.turn & 1 ? h : w, f.ph = f.reel.turn & 1 ? w : h;
        return true;
    }
    int64_t t = NFMicros();
    bool want = f.playing && f.h.first && !f.over;
    if (want && !f.rolling) {
        /* a little sound in hand, and then away */
        if (!f.h.rate || f.h.sound_over || f.h.made - f.h.heard > (uint32_t)f.h.rate / 4) {
            f.rolling = true;
            if (!f.h.sound_over || f.h.made != f.h.heard)
                speak_up();
            f.last = t;
        }
    } else if (f.rolling) {
        int64_t step = t - f.last;
        f.last = t;
        f.now += MAX(step, 0);
        if (chan && !(f.h.sound_over && f.h.heard == f.h.made && !slen[sdue])) {
            int64_t heard = f.h.from + (int64_t)frame_now() * 1000000 / f.h.rate, off = heard - f.now;
            f.now = ABS(off) > 120000 ? heard : f.now + off / 12;       /* the sound keeps the time, smoothly */
        } else if (!f.h.pictures_over && f.h.late_ms > 1500) {
            f.now -= step;              /* (without any, the pictures do) */
        }
        if (f.length && f.now > f.length)
            f.now = f.length;
        if (f.h.pictures_over && (!f.h.rate || (f.h.sound_over && f.h.heard == f.h.made && !slen[sdue])) && f.h.easel[0].state != E_DONE && f.h.easel[1].state != E_DONE) {
            f.over = true;
            f.rolling = false;
            hush();
        }
    }
    f.h.now = f.now;
    for (int i = 0; i < 2; i++)
        if (__atomic_load_n(&f.h.easel[i].state, __ATOMIC_ACQUIRE) == E_DONE && (f.h.easel[i].pts <= f.now || f.shown < 0 || !f.rolling)) {
            if (f.shown >= 0)
                __atomic_store_n(&f.h.easel[f.shown].state, E_FREE, __ATOMIC_RELEASE);
            f.h.easel[i].state = E_ON_SHOW;
            f.shown = i;
            return true;
        }
    return false;
}
