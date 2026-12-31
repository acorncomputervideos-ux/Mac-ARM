#pragma once
/*
 * VECTOR's band, off the record (original): each tune is an MP3, or three of
 * them to be played at once, going round without a join. Decoded a little at a
 * time and a moment ahead, so that no picture ever has to wait for it.
 */
enum { LAYERS = 3, BLOCK = 6144, AHEAD = 16384 };      /* frames: in one buffer; in the ring */

struct reel {
    const uint8_t *data;
    int len, at, n, k, skip;                    /* where it is; what is decoded, and how much of that is used; still to be thrown away */
    int32_t left, total;                        /* until the end; from the start to the end */
    int start;
    struct mp3_decoder d;
    int16_t pcm[MP3_MAX_SAMPLES * 2];
};
static struct {
    struct reel reel[LAYERS];
    int layers, gain[LAYERS], to[LAYERS];       /* 0 to 4096 */
    int32_t mud, mudto, low[4];                 /* how much of the treble is let through: 0 to 4096 */
    int16_t ring[AHEAD * 2];
    uint32_t in, out;
} band;

static void reel_back(struct reel *r)
{
    struct mp3_header h;
    struct mp3_info x;
    mp3_init(&r->d);
    r->at = r->n = r->k = r->skip = 0, r->left = r->total = 0x7fffffff;
    int o = mp3_find(r->data, r->len, &h);
    if (o < 0) { r->len = 0; return; }
    r->start = r->at = o;
    if (o + h.bytes <= r->len && mp3_xing(r->data + o, h.bytes, &x) && x.frames) {
        r->at = o + h.bytes;
        int n = (int)x.frames * 1152 - x.delay - x.padding;
        if (n > 1152) r->total = r->left = n, r->skip = x.delay + 529;
    }
}
static bool reel_more(struct reel *r)
{
    for (int tries = 0; tries < 8 && r->len; tries++) {
        struct mp3_header h;
        int o = r->at < r->len ? mp3_find(r->data + r->at, r->len - r->at, &h) : -1;
        if (o < 0 || r->at + o + h.bytes > r->len) return false;
        int n = mp3_decode(&r->d, r->data + r->at + o, h.bytes, r->pcm, &h);
        r->at += o + h.bytes;
        if (n <= 0) continue;
        r->k = MIN(r->skip, n), r->skip -= r->k, r->n = n;
        if (r->k < n) return true;
        tries--;
    }
    return false;
}
static bool band_open(int layer, const uint8_t *data, int len)
{
    struct reel *r = &band.reel[layer];
    r->data = data, r->len = len;
    reel_back(r);
    if (!layer) band.in = band.out = 0, band.mud = band.mudto = 4096, band.low[0] = band.low[1] = band.low[2] = band.low[3] = 0;
    band.layers = layer + 1, band.gain[layer] = band.to[layer];
    return r->len > 0;
}
/* up to 1152 frames more */
static int band_make(void)
{
    static int32_t sum[1152 * 2];
    int n = (int)MIN(1152u, AHEAD - (band.in - band.out));
    if (n <= 0 || !band.layers) return 0;
    memset(sum, 0, sizeof sum);
    for (int l = 0; l < band.layers; l++) {
        struct reel *r = &band.reel[l];
        int g = band.gain[l], step = band.to[l] > g ? 1 : -1;
        for (int i = 0; i < n && r->len;) {
            if (r->left <= 0) { reel_back(r); continue; }
            if (r->k >= r->n && !reel_more(r)) {
                if (r->left == r->total) { r->len = 0; break; } /* there is nothing on it */
                if (r->total == 0x7fffffff) { reel_back(r); continue; }
                r->n = 1152, r->k = 0, memset(r->pcm, 0, sizeof r->pcm);        /* a bad patch: go on in silence */
            }
            int k = MIN(MIN(n - i, r->n - r->k), r->left);
            const int16_t *p = r->pcm + r->k * 2;
            for (int j = 0; j < k; j++) {
                if (g != band.to[l] && !((i + j) & 7)) g += step;       /* three quarters of a second, from nothing */
                sum[(i + j) * 2] += p[j * 2] * g, sum[(i + j) * 2 + 1] += p[j * 2 + 1] * g;
            }
            i += k, r->k += k, r->left -= k;
        }
        band.gain[l] = g;
    }
    for (int i = 0; i < n * 2; i++) {
        int32_t s = sum[i] / 4096;
        if (!(i & 7) && band.mud != band.mudto) band.mud += band.mudto > band.mud ? 1 : -1;
        if (band.mud < 4096) {                  /* under the water: twice through a blanket */
            int32_t *q = &band.low[(i & 1) * 2];
            q[0] += (int32_t)(((int64_t)s * 256 - q[0]) * 230 >> 12), q[1] += (int32_t)(((int64_t)q[0] - q[1]) * 230 >> 12);
            s = (s * band.mud + (q[1] >> 8) * (4096 - band.mud)) >> 12;
        } else band.low[(i & 1) * 2] = band.low[(i & 1) * 2 + 1] = s * 256;
        band.ring[(band.in * 2 + (uint32_t)i) % (AHEAD * 2)] = (int16_t)MAX(-32768, MIN(32767, s));
    }
    band.in += (uint32_t)n;
    return n;
}
static void band_take(int16_t *o, int n)        /* big-endian, as the Sound Manager likes it */
{
    while ((int)(band.in - band.out) < n && band_make()) { }
    for (int i = 0; i < n * 2; i++) {
        uint32_t at = band.out * 2 + (uint32_t)i;
        o[i] = at < band.in * 2 ? (int16_t)__builtin_bswap16((uint16_t)band.ring[at % (AHEAD * 2)]) : 0;
    }
    band.out += (uint32_t)MIN(n, (int)(band.in - band.out));
}
/* who is playing: the fewer lives it has left, the more of them */
static void band_layers(bool all, bool on, int hits, int lives)
{
    band.to[0] = 4096;
    band.to[1] = all || (on && hits) ? 4096 : on ? 1700 : 0;
    band.to[2] = all || (on && hits && lives - hits <= MAX(1, lives / 3)) ? 4096 : 0;
}
