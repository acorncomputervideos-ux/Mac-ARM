/*
 * Jukebox - the visualisers (original code and designs): a fixed-point
 * FFT of what is playing, and five pictures drawn from it, a frame at a
 * time, into 0xRRGGBB pixels. No Toolbox calls and no floating point
 * (native programs have none); the host test draws frames of each to
 * look at. jukebox.c includes this file.
 */

/* sin(2 pi i / 1024), Q15 */
static const int16_t vz_sin[1024] = {
    0, 201, 402, 603, 804, 1005, 1206, 1407, 1608, 1809, 2009, 2210, 2410, 2611, 2811, 3012,
    3212, 3412, 3612, 3811, 4011, 4210, 4410, 4609, 4808, 5007, 5205, 5404, 5602, 5800, 5998, 6195,
    6393, 6590, 6786, 6983, 7179, 7375, 7571, 7767, 7962, 8157, 8351, 8545, 8739, 8933, 9126, 9319,
    9512, 9704, 9896, 10087, 10278, 10469, 10659, 10849, 11039, 11228, 11417, 11605, 11793, 11980, 12167, 12353,
    12539, 12725, 12910, 13094, 13279, 13462, 13645, 13828, 14010, 14191, 14372, 14553, 14732, 14912, 15090, 15269,
    15446, 15623, 15800, 15976, 16151, 16325, 16499, 16673, 16846, 17018, 17189, 17360, 17530, 17700, 17869, 18037,
    18204, 18371, 18537, 18703, 18868, 19032, 19195, 19357, 19519, 19680, 19841, 20000, 20159, 20317, 20475, 20631,
    20787, 20942, 21096, 21250, 21403, 21554, 21705, 21856, 22005, 22154, 22301, 22448, 22594, 22739, 22884, 23027,
    23170, 23311, 23452, 23592, 23731, 23870, 24007, 24143, 24279, 24413, 24547, 24680, 24811, 24942, 25072, 25201,
    25329, 25456, 25582, 25708, 25832, 25955, 26077, 26198, 26319, 26438, 26556, 26674, 26790, 26905, 27019, 27133,
    27245, 27356, 27466, 27575, 27683, 27790, 27896, 28001, 28105, 28208, 28310, 28411, 28510, 28609, 28706, 28803,
    28898, 28992, 29085, 29177, 29268, 29358, 29447, 29534, 29621, 29706, 29791, 29874, 29956, 30037, 30117, 30195,
    30273, 30349, 30424, 30498, 30571, 30643, 30714, 30783, 30852, 30919, 30985, 31050, 31113, 31176, 31237, 31297,
    31356, 31414, 31470, 31526, 31580, 31633, 31685, 31736, 31785, 31833, 31880, 31926, 31971, 32014, 32057, 32098,
    32137, 32176, 32213, 32250, 32285, 32318, 32351, 32382, 32412, 32441, 32469, 32495, 32521, 32545, 32567, 32589,
    32609, 32628, 32646, 32663, 32678, 32692, 32705, 32717, 32728, 32737, 32745, 32752, 32757, 32761, 32765, 32766,
    32767, 32766, 32765, 32761, 32757, 32752, 32745, 32737, 32728, 32717, 32705, 32692, 32678, 32663, 32646, 32628,
    32609, 32589, 32567, 32545, 32521, 32495, 32469, 32441, 32412, 32382, 32351, 32318, 32285, 32250, 32213, 32176,
    32137, 32098, 32057, 32014, 31971, 31926, 31880, 31833, 31785, 31736, 31685, 31633, 31580, 31526, 31470, 31414,
    31356, 31297, 31237, 31176, 31113, 31050, 30985, 30919, 30852, 30783, 30714, 30643, 30571, 30498, 30424, 30349,
    30273, 30195, 30117, 30037, 29956, 29874, 29791, 29706, 29621, 29534, 29447, 29358, 29268, 29177, 29085, 28992,
    28898, 28803, 28706, 28609, 28510, 28411, 28310, 28208, 28105, 28001, 27896, 27790, 27683, 27575, 27466, 27356,
    27245, 27133, 27019, 26905, 26790, 26674, 26556, 26438, 26319, 26198, 26077, 25955, 25832, 25708, 25582, 25456,
    25329, 25201, 25072, 24942, 24811, 24680, 24547, 24413, 24279, 24143, 24007, 23870, 23731, 23592, 23452, 23311,
    23170, 23027, 22884, 22739, 22594, 22448, 22301, 22154, 22005, 21856, 21705, 21554, 21403, 21250, 21096, 20942,
    20787, 20631, 20475, 20317, 20159, 20000, 19841, 19680, 19519, 19357, 19195, 19032, 18868, 18703, 18537, 18371,
    18204, 18037, 17869, 17700, 17530, 17360, 17189, 17018, 16846, 16673, 16499, 16325, 16151, 15976, 15800, 15623,
    15446, 15269, 15090, 14912, 14732, 14553, 14372, 14191, 14010, 13828, 13645, 13462, 13279, 13094, 12910, 12725,
    12539, 12353, 12167, 11980, 11793, 11605, 11417, 11228, 11039, 10849, 10659, 10469, 10278, 10087, 9896, 9704,
    9512, 9319, 9126, 8933, 8739, 8545, 8351, 8157, 7962, 7767, 7571, 7375, 7179, 6983, 6786, 6590,
    6393, 6195, 5998, 5800, 5602, 5404, 5205, 5007, 4808, 4609, 4410, 4210, 4011, 3811, 3612, 3412,
    3212, 3012, 2811, 2611, 2410, 2210, 2009, 1809, 1608, 1407, 1206, 1005, 804, 603, 402, 201,
    0, -201, -402, -603, -804, -1005, -1206, -1407, -1608, -1809, -2009, -2210, -2410, -2611, -2811, -3012,
    -3212, -3412, -3612, -3811, -4011, -4210, -4410, -4609, -4808, -5007, -5205, -5404, -5602, -5800, -5998, -6195,
    -6393, -6590, -6786, -6983, -7179, -7375, -7571, -7767, -7962, -8157, -8351, -8545, -8739, -8933, -9126, -9319,
    -9512, -9704, -9896, -10087, -10278, -10469, -10659, -10849, -11039, -11228, -11417, -11605, -11793, -11980, -12167, -12353,
    -12539, -12725, -12910, -13094, -13279, -13462, -13645, -13828, -14010, -14191, -14372, -14553, -14732, -14912, -15090, -15269,
    -15446, -15623, -15800, -15976, -16151, -16325, -16499, -16673, -16846, -17018, -17189, -17360, -17530, -17700, -17869, -18037,
    -18204, -18371, -18537, -18703, -18868, -19032, -19195, -19357, -19519, -19680, -19841, -20000, -20159, -20317, -20475, -20631,
    -20787, -20942, -21096, -21250, -21403, -21554, -21705, -21856, -22005, -22154, -22301, -22448, -22594, -22739, -22884, -23027,
    -23170, -23311, -23452, -23592, -23731, -23870, -24007, -24143, -24279, -24413, -24547, -24680, -24811, -24942, -25072, -25201,
    -25329, -25456, -25582, -25708, -25832, -25955, -26077, -26198, -26319, -26438, -26556, -26674, -26790, -26905, -27019, -27133,
    -27245, -27356, -27466, -27575, -27683, -27790, -27896, -28001, -28105, -28208, -28310, -28411, -28510, -28609, -28706, -28803,
    -28898, -28992, -29085, -29177, -29268, -29358, -29447, -29534, -29621, -29706, -29791, -29874, -29956, -30037, -30117, -30195,
    -30273, -30349, -30424, -30498, -30571, -30643, -30714, -30783, -30852, -30919, -30985, -31050, -31113, -31176, -31237, -31297,
    -31356, -31414, -31470, -31526, -31580, -31633, -31685, -31736, -31785, -31833, -31880, -31926, -31971, -32014, -32057, -32098,
    -32137, -32176, -32213, -32250, -32285, -32318, -32351, -32382, -32412, -32441, -32469, -32495, -32521, -32545, -32567, -32589,
    -32609, -32628, -32646, -32663, -32678, -32692, -32705, -32717, -32728, -32737, -32745, -32752, -32757, -32761, -32765, -32766,
    -32767, -32766, -32765, -32761, -32757, -32752, -32745, -32737, -32728, -32717, -32705, -32692, -32678, -32663, -32646, -32628,
    -32609, -32589, -32567, -32545, -32521, -32495, -32469, -32441, -32412, -32382, -32351, -32318, -32285, -32250, -32213, -32176,
    -32137, -32098, -32057, -32014, -31971, -31926, -31880, -31833, -31785, -31736, -31685, -31633, -31580, -31526, -31470, -31414,
    -31356, -31297, -31237, -31176, -31113, -31050, -30985, -30919, -30852, -30783, -30714, -30643, -30571, -30498, -30424, -30349,
    -30273, -30195, -30117, -30037, -29956, -29874, -29791, -29706, -29621, -29534, -29447, -29358, -29268, -29177, -29085, -28992,
    -28898, -28803, -28706, -28609, -28510, -28411, -28310, -28208, -28105, -28001, -27896, -27790, -27683, -27575, -27466, -27356,
    -27245, -27133, -27019, -26905, -26790, -26674, -26556, -26438, -26319, -26198, -26077, -25955, -25832, -25708, -25582, -25456,
    -25329, -25201, -25072, -24942, -24811, -24680, -24547, -24413, -24279, -24143, -24007, -23870, -23731, -23592, -23452, -23311,
    -23170, -23027, -22884, -22739, -22594, -22448, -22301, -22154, -22005, -21856, -21705, -21554, -21403, -21250, -21096, -20942,
    -20787, -20631, -20475, -20317, -20159, -20000, -19841, -19680, -19519, -19357, -19195, -19032, -18868, -18703, -18537, -18371,
    -18204, -18037, -17869, -17700, -17530, -17360, -17189, -17018, -16846, -16673, -16499, -16325, -16151, -15976, -15800, -15623,
    -15446, -15269, -15090, -14912, -14732, -14553, -14372, -14191, -14010, -13828, -13645, -13462, -13279, -13094, -12910, -12725,
    -12539, -12353, -12167, -11980, -11793, -11605, -11417, -11228, -11039, -10849, -10659, -10469, -10278, -10087, -9896, -9704,
    -9512, -9319, -9126, -8933, -8739, -8545, -8351, -8157, -7962, -7767, -7571, -7375, -7179, -6983, -6786, -6590,
    -6393, -6195, -5998, -5800, -5602, -5404, -5205, -5007, -4808, -4609, -4410, -4210, -4011, -3811, -3612, -3412,
    -3212, -3012, -2811, -2611, -2410, -2210, -2009, -1809, -1608, -1407, -1206, -1005, -804, -603, -402, -201,
};
#define VZ_SIN(i) vz_sin[(unsigned)(i) & 1023]
#define VZ_COS(i) vz_sin[((unsigned)(i) + 256) & 1023]

#define VZ_N 1024                       /* samples analysed */
#define VZ_BANDS 48

struct vz_audio {
    int16_t wave[VZ_N];                 /* the newest samples, mono */
    uint8_t band[VZ_BANDS];             /* levels, low to high frequencies, 0..255 */
    int bass, mid, treble, level;       /* 0..255 */
    bool beat;
    int gain;                           /* x256: brings quiet music's wave up to a good height */
};

struct vz_analysis {
    int32_t re[VZ_N], im[VZ_N];
    int16_t smooth[VZ_BANDS];           /* levels as shown: they fall slowly */
    int bass_avg;                       /* x16 */
    int since_beat;
    int peak;                           /* the wave's recent peak, falling slowly */
};

static uint32_t vz_isqrt(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return (uint32_t)r;
}

/* 16 log2(v), for v >= 1 */
static int vz_log2_16(uint32_t v)
{
    if (!v)
        return 0;
    int e = 31 - __builtin_clz(v);
    uint32_t m = e >= 4 ? v >> (e - 4) : v << (4 - e);   /* 16..31 */
    return e * 16 + (int)(m - 16);
}

/* In-place radix-2 FFT of VZ_N points, halving at each stage (so the
 * output is the transform over VZ_N). */
static void vz_fft(int32_t *re, int32_t *im)
{
    for (int i = 1, j = 0; i < VZ_N; i++) {
        int bit = VZ_N >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j |= bit;
        if (i < j) {
            int32_t t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (int len = 2; len <= VZ_N; len <<= 1) {
        int half = len >> 1, step = 1024 / len;
        for (int i = 0; i < VZ_N; i += len)
            for (int k = 0; k < half; k++) {
                int32_t c = VZ_COS(k * step), s = -VZ_SIN(k * step);
                int32_t *ar = &re[i + k], *ai = &im[i + k], *br = &re[i + k + half], *bi = &im[i + k + half];
                int32_t tr = (int32_t)(((int64_t)*br * c - (int64_t)*bi * s) >> 15);
                int32_t ti = (int32_t)(((int64_t)*br * s + (int64_t)*bi * c) >> 15);
                *br = (*ar - tr) >> 1;
                *bi = (*ai - ti) >> 1;
                *ar = (*ar + tr) >> 1;
                *ai = (*ai + ti) >> 1;
            }
    }
}

/* Band edges, Hz: 40 to 16000, evenly in pitch. */
static const uint16_t vz_edges[VZ_BANDS + 1] = {
    40, 45, 51, 58, 66, 75, 85, 96, 109, 123, 139, 158, 179, 203, 230, 260, 295, 334, 378, 429, 486, 550, 623,
    706, 800, 906, 1027, 1163, 1318, 1493, 1692, 1917, 2172, 2460, 2787, 3158, 3578, 4053, 4592, 5203, 5894,
    6678, 7566, 8572, 9711, 11002, 12465, 14122, 16000,
};

/* Fill a's levels from its wave (sampled at `rate`). */
static void vz_analyse(struct vz_analysis *z, struct vz_audio *a, int rate)
{
    for (int i = 0; i < VZ_N; i++) {
        int32_t w = 16384 - (VZ_COS(i) >> 1);           /* Hann window, Q15 */
        z->re[i] = (int32_t)(((int64_t)a->wave[i] * w) >> 15);
        z->im[i] = 0;
    }
    vz_fft(z->re, z->im);
    int pk = 0;
    for (int i = 0; i < VZ_N; i++) {
        int v = a->wave[i] < 0 ? -a->wave[i] : a->wave[i];
        if (v > pk)
            pk = v;
    }
    z->peak = pk > z->peak ? pk : z->peak - (z->peak >> 6);
    a->gain = 256 * 26000 / (z->peak > 6000 ? z->peak : 6000);
    if (rate < 8000)
        rate = 44100;
    for (int b = 0; b < VZ_BANDS; b++) {
        int lo = vz_edges[b] * VZ_N / rate, hi = vz_edges[b + 1] * VZ_N / rate;
        if (lo < 1)
            lo = 1;
        if (hi <= lo)
            hi = lo + 1;
        if (hi > VZ_N / 2)
            hi = VZ_N / 2;
        uint32_t peak = 0;
        for (int k = lo; k < hi; k++) {
            uint32_t m = vz_isqrt((uint64_t)((int64_t)z->re[k] * z->re[k] + (int64_t)z->im[k] * z->im[k]));
            if (m > peak)
                peak = m;
        }
        /* full scale is about 8192 (13 octaves): show the top 10, the
         * higher bands lifted (music has less there) */
        int l = (vz_log2_16(peak + 1) - 48 + b / 3) * 255 / 150;
        if (l < 0)
            l = 0;
        if (l > 255)
            l = 255;
        if (l > z->smooth[b])
            z->smooth[b] = (int16_t)l;
        else
            z->smooth[b] = (int16_t)(z->smooth[b] - 6 > l ? z->smooth[b] - 6 : l);
        a->band[b] = (uint8_t)z->smooth[b];
    }
    int s = 0;
    for (int b = 0; b < 8; b++)
        s += a->band[b];
    a->bass = s / 8;
    s = 0;
    for (int b = 8; b < 28; b++)
        s += a->band[b];
    a->mid = s / 20;
    s = 0;
    for (int b = 28; b < VZ_BANDS; b++)
        s += a->band[b];
    a->treble = s / 20;
    a->level = (a->bass * 2 + a->mid * 2 + a->treble) / 5;
    /* a beat: the bass well above its recent average */
    int avg = z->bass_avg / 16;
    a->beat = z->since_beat > 8 && a->bass > 60 && a->bass * 10 > avg * 13 + 100;
    z->since_beat = a->beat ? 0 : z->since_beat + 1;
    z->bass_avg += a->bass - avg;
}

/* ---- drawing ---- */

enum { VZ_SPECTRUM, VZ_SCOPE, VZ_SWIRL, VZ_PLASMA, VZ_STARS, VZ_COUNT };
static const char *const vz_names[VZ_COUNT] = { "Spectrum", "Oscilloscope", "Swirl", "Plasma", "Starfield" };

#define VZ_STARS_N 420

struct vz_canvas {
    int w, h;
    uint32_t *buf[2];                   /* w * h each: this frame and the last */
    int cur;
    int mode;
    uint32_t frame;
    int hue;                            /* 0..1535, drifting */
    int angle;                          /* the swirl's turn, 1024ths of a circle, x16 */
    int spin;                           /* its direction and speed */
    int flash;
    int16_t peaks[VZ_BANDS];            /* spectrum: the caps, x8 */
    int32_t sx[VZ_STARS_N], sy[VZ_STARS_N], sz[VZ_STARS_N];   /* starfield (z x16) */
    uint32_t seed;
    uint32_t plasma_t[4];
};

static uint32_t vz_rand(struct vz_canvas *c)
{
    uint32_t x = c->seed ? c->seed : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return c->seed = x;
}

/* Colour of hue h (0..1535 around the wheel) at brightness v (0..255). */
static uint32_t vz_hue(int h, int v)
{
    h %= 1536;
    if (h < 0)
        h += 1536;
    int f = h & 255, r, g, b;
    switch (h >> 8) {
    case 0: r = 255, g = f, b = 0; break;
    case 1: r = 255 - f, g = 255, b = 0; break;
    case 2: r = 0, g = 255, b = f; break;
    case 3: r = 0, g = 255 - f, b = 255; break;
    case 4: r = f, g = 0, b = 255; break;
    default: r = 255, g = 0, b = 255 - f; break;
    }
    return (uint32_t)(r * v / 255) << 16 | (uint32_t)(g * v / 255) << 8 | (uint32_t)(b * v / 255);
}

/* Towards white by w (0..255). */
static uint32_t vz_whiten(uint32_t c, int w)
{
    int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    r += (255 - r) * w / 255, g += (255 - g) * w / 255, b += (255 - b) * w / 255;
    return (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

static inline uint32_t vz_add(uint32_t a, uint32_t b)
{
    uint32_t r = (a & 0xff0000) + (b & 0xff0000), g = (a & 0xff00) + (b & 0xff00), l = (a & 0xff) + (b & 0xff);
    if (r > 0xff0000) r = 0xff0000;
    if (g > 0xff00) g = 0xff00;
    if (l > 0xff) l = 0xff;
    return r | g | l;
}

static inline uint32_t vz_scale(uint32_t c, int k)    /* k/256 */
{
    return ((c >> 16 & 255) * (uint32_t)k >> 8) << 16 | ((c >> 8 & 255) * (uint32_t)k >> 8) << 8 | ((c & 255) * (uint32_t)k >> 8);
}

static inline void vz_plot(struct vz_canvas *c, int x, int y, uint32_t col)
{
    if ((unsigned)x < (unsigned)c->w && (unsigned)y < (unsigned)c->h) {
        uint32_t *p = &c->buf[c->cur][y * c->w + x];
        *p = vz_add(*p, col);
    }
}

static void vz_dot(struct vz_canvas *c, int x, int y, int r, uint32_t col)
{
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + r)
                vz_plot(c, x + dx, y + dy, dx || dy ? vz_scale(col, 150) : col);
}

static void vz_line(struct vz_canvas *c, int x0, int y0, int x1, int y1, uint32_t col)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int n = 0; n < 4096; n++) {
        vz_plot(c, x0, y0, col);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy)
            err += dy, x0 += sx;
        if (e2 <= dx)
            err += dx, y0 += sy;
    }
}

/* Darken the whole frame: k/256 of each channel kept. */
static void vz_fade(struct vz_canvas *c, int k)
{
    uint32_t *p = c->buf[c->cur];
    int n = c->w * c->h;
    if (k == 224)                       /* 7/8, the common case, without multiplying */
        for (int i = 0; i < n; i++) {
            uint32_t v = p[i];
            p[i] = v - ((v >> 3) & 0x1f1f1f);
        }
    else
        for (int i = 0; i < n; i++)
            p[i] = vz_scale(p[i], k);
}

/* Bars, a floor that reflects them, and caps that fall. */
static void vz_draw_spectrum(struct vz_canvas *c, const struct vz_audio *a)
{
    uint32_t *p = c->buf[c->cur];
    int w = c->w, h = c->h, base = h * 70 / 100;
    for (int y = 0; y < h; y++) {          /* the background: night blue, darker towards the floor */
        int t = y < base ? y * 255 / base : 255 - (y - base) * 255 / (h - base + 1);
        uint32_t col = (uint32_t)(8 + t / 24) << 16 | (uint32_t)(6 + t / 20) << 8 | (uint32_t)(22 + t / 7);
        for (int x = 0; x < w; x++)
            p[y * w + x] = col;
    }
    int nb = 32, gap = w / 160 + 1;
    int bw = (w - 16) / nb;
    int x0 = (w - bw * nb) / 2;
    int top_h = base * 88 / 100;
    for (int i = 0; i < nb; i++) {
        int lv = a->band[i * VZ_BANDS / nb] + a->band[(i * VZ_BANDS + VZ_BANDS / 2) / nb];
        lv /= 2;
        int bh = lv * top_h / 255;
        int hue = c->hue + i * 24;
        int l = x0 + i * bw + gap / 2, r = l + bw - gap;
        for (int y = 0; y < bh; y++) {
            int yy = base - 1 - y;
            uint32_t col = vz_hue(hue + y * 384 / (top_h + 1), 170 + y * 85 / (top_h + 1));
            if (y > bh - 3)
                col = vz_whiten(col, 120);
            for (int x = l; x < r; x++)
                p[yy * w + x] = col;
        }
        /* the floor's reflection: shorter, dimmer, fading out */
        int rh = bh * 40 / 100;
        for (int y = 0; y < rh && base + y < h; y++) {
            uint32_t col = vz_hue(hue + y * 384 / (top_h + 1), 90 - y * 90 / (rh + 1));
            for (int x = l; x < r; x++)
                p[(base + y) * w + x] = vz_add(p[(base + y) * w + x], col);
        }
        int pk = c->peaks[i] / 8;
        if (bh > pk)
            c->peaks[i] = (int16_t)(bh * 8);
        else
            c->peaks[i] = (int16_t)(c->peaks[i] > 12 ? c->peaks[i] - 12 : 0);
        pk = c->peaks[i] / 8;
        int py = base - 1 - pk - 3;
        for (int y = py; y < py + 2; y++)
            if (y >= 0)
                for (int x = l; x < r; x++)
                    p[y * w + x] = 0xf4f0ff;
    }
    for (int x = 0; x < w; x++)            /* the floor's edge */
        p[base * w + x] = vz_add(p[base * w + x], 0x303048);
}

/* Two traces of the wave, glowing, leaving trails. */
static void vz_draw_scope(struct vz_canvas *c, const struct vz_audio *a)
{
    vz_fade(c, 224);
    int w = c->w, h = c->h, mid = h / 2;
    for (int x = 0; x < w; x += 2)
        vz_plot(c, x, mid, 0x0a1410);
    int amp = h * 42 / 100;
    for (int pass = 0; pass < 2; pass++) {
        uint32_t col = vz_hue(c->hue + pass * 640, pass ? 150 : 230);
        int px = 0, py = mid;
        int span = VZ_N / 2;
        int off = pass ? VZ_N / 4 : 0;
        for (int x = 0; x < w; x++) {
            int s = a->wave[off + x * span / w] * a->gain / 256;
            if (pass)
                s = -s * 3 / 4;
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            int y = mid + s * amp / 32768;
            if (x)
                vz_line(c, px, py, x, y, col);
            vz_plot(c, x, y + 1, vz_scale(col, 90));
            vz_plot(c, x, y - 1, vz_scale(col, 90));
            px = x, py = y;
        }
    }
}

/* The last frame turned, zoomed and faded, with a ring that the wave
 * bends drawn on top: patterns that spiral outwards. */
static void vz_draw_swirl(struct vz_canvas *c, const struct vz_audio *a)
{
    int w = c->w, h = c->h, cx = w / 2, cy = h / 2;
    const uint32_t *src = c->buf[c->cur ^ 1];
    uint32_t *dst = c->buf[c->cur];
    if (!(c->frame % 400))
        c->spin = (int)(vz_rand(c) % 5) - 2;
    c->angle += c->spin * 4 + (a->bass > 160 ? 6 : 0);
    int ang = c->angle >> 4;
    int zoom = 63800 - a->level * 8;       /* Q16: < 1, so the picture grows */
    int64_t ca = (int64_t)VZ_COS(ang) * zoom >> 15, sa = (int64_t)VZ_SIN(ang) * zoom >> 15;   /* Q16 */
    for (int y = 0; y < h; y++) {
        int dy = y - cy;
        int64_t fx = ((int64_t)cx << 16) + ca * (0 - cx) - sa * dy;
        int64_t fy = ((int64_t)cy << 16) + sa * (0 - cx) + ca * dy;
        uint32_t *o = dst + y * w;
        for (int x = 0; x < w; x++) {
            int sx = (int)(fx >> 16), sy = (int)(fy >> 16);
            uint32_t v = 0;
            if ((unsigned)sx < (unsigned)(w - 1) && (unsigned)sy < (unsigned)(h - 1)) {
                /* the four pixels about the point, averaged: smooth, and a
                 * little blur that makes the old rings glow */
                const uint32_t *q = src + sy * w + sx;
                v = ((q[0] & 0xfcfcfc) >> 2) + ((q[1] & 0xfcfcfc) >> 2) + ((q[w] & 0xfcfcfc) >> 2) +
                    ((q[w + 1] & 0xfcfcfc) >> 2);
            }
            /* fade: a little more from red than blue, so old rings cool */
            o[x] = ((v >> 16 & 255) * 238 >> 8) << 16 | ((v >> 8 & 255) * 243 >> 8) << 8 | ((v & 255) * 248 >> 8);
            fx += ca;
            fy += sa;
        }
    }
    int r0 = h / 7 + a->bass * h / 1400;
    uint32_t col = vz_hue(c->hue, 255);
    int pts = 192;
    int lx = 0, ly = 0, fx0 = 0, fy0 = 0;
    for (int i = 0; i <= pts; i++) {
        int k = i % pts;
        int s = a->wave[k * (VZ_N / pts)] * a->gain / 256;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        int r = r0 + s * (h / 5) / 32768;
        int an = k * 1024 / pts + (c->angle >> 3);
        int x = cx + VZ_COS(an) * r / 32767, y = cy + VZ_SIN(an) * r / 32767;
        if (i) {
            vz_line(c, lx, ly, x, y, col);
            vz_line(c, lx + 1, ly, x + 1, y, vz_scale(col, 110));
            vz_line(c, lx, ly + 1, x, y + 1, vz_scale(col, 110));
        } else
            fx0 = x, fy0 = y;
        lx = x, ly = y;
    }
    (void)fx0, (void)fy0;
    if (a->beat)
        c->flash = 6;
    if (c->flash) {                         /* sparks thrown out on a beat */
        for (int i = 0; i < 24; i++) {
            int an = (int)(vz_rand(c) & 1023), r = r0 + (int)(vz_rand(c) % (unsigned)(h / 3 + 1));
            vz_dot(c, cx + VZ_COS(an) * r / 32767, cy + VZ_SIN(an) * r / 32767, 1, vz_hue(c->hue + 768, 200));
        }
        c->flash--;
    }
}

/* Sums of moving waves, coloured through a palette that turns; the
 * music speeds it and brightens it. */
static void vz_draw_plasma(struct vz_canvas *c, const struct vz_audio *a)
{
    uint32_t *p = c->buf[c->cur];
    int w = c->w, h = c->h;
    uint32_t pal[256];
    int bright = 110 + a->level * 145 / 255;
    for (int i = 0; i < 256; i++) {
        int v = VZ_SIN(i * 4) / 256 + 128;  /* 0..255, twice round */
        pal[i] = vz_hue(c->hue + i * 3, bright * (90 + v * 165 / 255) / 255);
    }
    int speed = 2 + a->bass / 40;
    c->plasma_t[0] += (uint32_t)speed * 3;
    c->plasma_t[1] += (uint32_t)speed * 2;
    c->plasma_t[2] += (uint32_t)speed * 5;
    c->plasma_t[3] += (uint32_t)speed;
    int t0 = (int)c->plasma_t[0], t1 = (int)c->plasma_t[1], t2 = (int)c->plasma_t[2], t3 = (int)c->plasma_t[3];
    int kx = 1024 * 3 / (w + 1) + 1, ky = 1024 * 2 / (h + 1) + 1;
    /* a centre that wanders, for the rings */
    int mx = w / 2 + VZ_SIN(t3 * 3) * (w / 4) / 32767, my = h / 2 + VZ_COS(t3 * 2) * (h / 4) / 32767;
    for (int y = 0; y < h; y++) {
        int ry = VZ_SIN(y * ky + t1) + VZ_SIN((y * ky >> 1) - t2);
        int dy = y - my;
        for (int x = 0; x < w; x++) {
            int dx = x - mx;
            int d = (int)vz_isqrt((uint64_t)(dx * dx + dy * dy)) * 1024 / (h + 1);
            int v = VZ_SIN(x * kx + t0) + ry + VZ_SIN(((x + y) * kx >> 1) + t2) + VZ_SIN(d * 3 - t0 * 2);
            p[y * w + x] = pal[((v >> 9) + t3) & 255];
        }
    }
}

/* Stars rushing past; the louder, the faster. */
static void vz_draw_stars(struct vz_canvas *c, const struct vz_audio *a)
{
    vz_fade(c, a->beat ? 150 : 170);
    int w = c->w, h = c->h, cx = w / 2, cy = h / 2;
    int speed = 6 + a->level / 6 + (a->beat ? 40 : 0);
    int fov = w / 2;
    uint32_t tint = vz_hue(c->hue + a->treble * 2, 255);
    for (int i = 0; i < VZ_STARS_N; i++) {
        if (c->sz[i] <= 16) {
            c->sx[i] = (int32_t)(vz_rand(c) % 2001) - 1000;
            c->sy[i] = (int32_t)(vz_rand(c) % 2001) - 1000;
            c->sz[i] = 1024 * 16 + (int32_t)(vz_rand(c) % (1024 * 16));
        }
        int z0 = c->sz[i] >> 4;
        c->sz[i] -= speed * 16 / 2;
        int z1 = c->sz[i] >> 4;
        if (z1 < 8) {
            c->sz[i] = 0;
            continue;
        }
        int x0 = cx + c->sx[i] * fov / z0 / 2, y0 = cy + c->sy[i] * fov / z0 / 2;
        int x1 = cx + c->sx[i] * fov / z1 / 2, y1 = cy + c->sy[i] * fov / z1 / 2;
        if ((unsigned)x1 >= (unsigned)w || (unsigned)y1 >= (unsigned)h) {
            c->sz[i] = 0;
            continue;
        }
        int b = 255 - z1 * 255 / 2048;
        if (b < 30)
            b = 30;
        uint32_t col = vz_scale(vz_whiten(tint, 160), b);
        vz_line(c, x0, y0, x1, y1, col);
        if (z1 < 300)
            vz_dot(c, x1, y1, 1, col);
    }
}

/* Size the canvas (pixels from the caller, two buffers of w*h). */
static void vz_init(struct vz_canvas *c, uint32_t *a, uint32_t *b, int w, int h)
{
    int mode = c->mode;
    memset(c, 0, sizeof *c);
    c->mode = mode;
    c->w = w, c->h = h;
    c->buf[0] = a, c->buf[1] = b;
    memset(a, 0, (size_t)w * (size_t)h * 4);
    memset(b, 0, (size_t)w * (size_t)h * 4);
    c->seed = 0x2545f491u;
    c->spin = 1;
}

/* Draw the next frame: the pixels are then c->buf[c->cur]. */
static void vz_draw(struct vz_canvas *c, const struct vz_audio *a)
{
    c->cur ^= 1;
    if (c->mode == VZ_SCOPE || c->mode == VZ_STARS)    /* these build on the last frame in place */
        memcpy(c->buf[c->cur], c->buf[c->cur ^ 1], (size_t)c->w * (size_t)c->h * 4);
    c->frame++;
    c->hue = (c->hue + 2 + a->level / 64) % 1536;
    switch (c->mode) {
    case VZ_SPECTRUM: vz_draw_spectrum(c, a); break;
    case VZ_SCOPE: vz_draw_scope(c, a); break;
    case VZ_SWIRL: vz_draw_swirl(c, a); break;
    case VZ_PLASMA: vz_draw_plasma(c, a); break;
    default: vz_draw_stars(c, a); break;
    }
}
