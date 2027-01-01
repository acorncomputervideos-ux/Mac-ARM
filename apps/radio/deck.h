#pragma once
/*
 * The desk (original code; docs/RADIO.md): two decks for music and one for
 * talking, each an MP3 decoded a little at a time, and a mixer that turns the
 * music down when somebody speaks. What is mixed waits in a ring for the
 * Sound Manager.
 */
enum { BLOCK = 4096, AHEAD = 16384, MUSIC = 2 };        /* frames: in one buffer; in the ring */
struct deck {
    const uint8_t *data;
    int len, at, n, k, skip, up;                /* where it is; what is decoded, and how much of that is used; to be thrown away; 2: half the rate */
    int32_t left, total;                        /* frames until the end; from the start to the end */
    bool round, on;
    int gain, to, step;                         /* 0 to 4096 */
    int16_t last[2];
    struct mp3_decoder d;
    int16_t pcm[MP3_MAX_SAMPLES * 2];
};
static struct deck music[MUSIC], voice;
static int live;                                /* which of the two */
static int16_t ring[AHEAD * 2];
static uint32_t ring_in, ring_out;
static int duck = 4096;                         /* how loud the music is just now, for the talking */
static int level_m, level_v;                    /* for the needles */

static void deck_load(struct deck *d, const uint8_t *data, int len, bool round, int gain)
{
    struct mp3_header h;
    struct mp3_info x;
    d->data = data, d->len = len, d->round = round, d->on = false;
    d->at = d->n = d->k = d->skip = 0, d->left = d->total = 0x7fffffff, d->up = 1;
    d->gain = d->to = gain, d->step = 1, d->last[0] = d->last[1] = 0;
    mp3_init(&d->d);
    int o = mp3_find(data, len, &h);
    if (o < 0)
        return;
    d->at = o, d->on = true, d->up = h.rate < 30000 ? 2 : 1;
    if (o + h.bytes <= len && mp3_xing(data + o, h.bytes, &x) && x.frames) {
        d->at = o + h.bytes;
        int n = (int)x.frames * h.samples - x.delay - x.padding;
        if (n > h.samples)
            d->total = d->left = n, d->skip = x.delay + 529;
    }
}
static bool deck_more(struct deck *d)
{
    while (d->at < d->len) {
        struct mp3_header h;
        int o = mp3_find(d->data + d->at, d->len - d->at, &h);
        if (o < 0 || d->at + o + h.bytes > d->len)
            return false;
        int n = mp3_decode(&d->d, d->data + d->at + o, h.bytes, d->pcm, &h);
        d->at += o + h.bytes;
        if (n <= 0)
            continue;
        d->k = MIN(d->skip, n), d->skip -= d->k, d->n = n;
        if (d->k < n)
            return true;
    }
    return false;
}
static int deck_left_ms(const struct deck *d) { return !d->on ? 0 : d->left == 0x7fffffff ? 600000 : d->left / (d->up == 2 ? 22 : 44); }
/* n frames of it, added to sum (times 4096) */
static void deck_mix(struct deck *d, int32_t *sum, int n, bool under)
{
    for (int i = 0; i < n && d->on;) {
        if (d->left <= 0 || (d->k >= d->n && !deck_more(d))) {
            if (!d->round) {
                d->on = false;
                break;
            }
            int g = d->gain, to = d->to, st = d->step;
            deck_load(d, d->data, d->len, true, g);
            d->to = to, d->step = st;
            continue;
        }
        int k = MIN(MIN((n - i + d->up - 1) / d->up, d->n - d->k), d->left);
        const int16_t *p = d->pcm + d->k * 2;
        for (int j = 0; j < k; j++) {
            int l = p[j * 2], r = p[j * 2 + 1];
            for (int q = 0; q < d->up; q++, i++) {
                if (d->gain != d->to && !(i & 7)) {
                    d->gain += d->to > d->gain ? MIN(d->step, d->to - d->gain) : -MIN(d->step, d->gain - d->to);
                    if (!d->gain && !d->to)
                        d->on = false;
                }
                int g = under ? d->gain * (duck >> 2) >> 10 : d->gain;
                if (i < n) {                    /* (between two at half the rate: half way) */
                    bool mid = d->up == 2 && !q;
                    sum[i * 2] += (mid ? (d->last[0] + l) / 2 : l) * g, sum[i * 2 + 1] += (mid ? (d->last[1] + r) / 2 : r) * g;
                }
            }
            d->last[0] = (int16_t)l, d->last[1] = (int16_t)r;
        }
        d->k += k, d->left -= k;
    }
}
static void deck_fade(struct deck *d, int ms)   /* away, in that long */
{
    d->to = 0, d->step = MAX(1, 4096 * 8 / (ms * 44));
}
static void show_step(void);                    /* what comes next (show.h) */
static void desk_make(void)
{
    static int32_t sum[1152 * 2];
    static bool talking;
    int n = 1152;
    show_step();
    memset(sum, 0, sizeof sum);
    deck_mix(&voice, sum, n, false);
    talking = voice.on;
    int pv = 0, pm = 0;
    for (int i = 0; i < n * 2; i += 8)
        pv = MAX(pv, sum[i] < 0 ? -sum[i] >> 12 : sum[i] >> 12);
    int want = talking ? 1150 : 4096;
    for (int i = 0; i < 8 && duck != want; i++)                 /* a quarter of a second down, a whole one up */
        duck = want < duck ? MAX(want, duck - 34) : MIN(want, duck + 9);
    for (int i = 0; i < MUSIC; i++)
        deck_mix(&music[i], sum, n, true);
    for (int i = 0; i < n * 2; i++) {
        int32_t s = sum[i] / 4096;
        if (!(i & 7))
            pm = MAX(pm, s < 0 ? -s : s);
        ring[(ring_in * 2 + (uint32_t)i) % (AHEAD * 2)] = (int16_t)MAX(-32768, MIN(32767, s));
    }
    level_v = pv, level_m = pm;
    ring_in += (uint32_t)n;
}
static void desk_ahead(int most)                /* some more, if there is room */
{
    while (most-- && AHEAD - (ring_in - ring_out) >= 1152)
        desk_make();
}
static void received(int16_t *o, int n);        /* (show.h) */
static void desk_take(int16_t *o, int n)        /* big-endian, as the Sound Manager likes it */
{
    while ((int)(ring_in - ring_out) < n)
        desk_make();
    for (int i = 0; i < n * 2; i++)
        o[i] = (int16_t)__builtin_bswap16((uint16_t)ring[(ring_out * 2 + (uint32_t)i) % (AHEAD * 2)]);
    ring_out += (uint32_t)n;
    received(o, n);
}
