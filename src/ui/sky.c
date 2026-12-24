/* The Living Desktop's picture: see sky.h. Original code; whole numbers only. */
#include "ui/sky.h"
#include "heap.h"
#include "kprintf.h"

enum { GRID = 16, RIBBONS = 7, HUES = 5 };
struct sky {
    int w, h, y, gw, gh;                        /* the next row; the glow's grid */
    uint16_t *glow;                             /* three to a place, 1/256ths */
    int32_t *a, *b;                             /* each ribbon's two edges at each column, 1/16 pixels */
    uint32_t hue[HUES], ground[2];
    int dark;                                   /* 0 by day to 256 at night */
    int solid;                                  /* how strong the ribbons are, of 256 */
};

/* ---- numbers ---- */
static const int16_t quarter[65] = {
    0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474,
    1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824,
    2896, 2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745,
    3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096,
};
static int sin64k(int a)                        /* 65536 to a turn; times 4096 */
{
    a &= 65535;
    int q = a >> 14, r = a & 16383;
    if (q & 1)
        r = 16384 - r;
    int i = r >> 8, f = r & 255, v = i >= 64 ? 4096 : quarter[i] + (quarter[i + 1] - quarter[i]) * f / 256;
    return q & 2 ? -v : v;
}
static int cos64k(int a) { return sin64k(a + 16384); }
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int ease(int v, int lo, int hi)          /* 0 at lo to 256 at hi, gently */
{
    int t = lim((v - lo) * 256 / (hi - lo), 0, 256);
    return t * t * (768 - 2 * t) >> 16;
}
static uint32_t mix(uint32_t a, uint32_t b, int t)      /* 0: a, 256: b */
{
    uint32_t u = (uint32_t)lim(t, 0, 256), v = 256 - u;
    return (((a & 0xff00ff) * v + (b & 0xff00ff) * u) >> 8 & 0xff00ff) | (((a & 0xff00) * v + (b & 0xff00) * u) >> 8 & 0xff00);
}
static uint32_t hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}

int sky_sun(int minute, int yday, int lat)
{
    int dec = -4267 * cos64k((yday + 10) * 65536 / 365) / 4096;         /* 23.44 degrees */
    int l = lat * 65536 / 360, hour = (minute - 720) * 65536 / 1440;
    return (sin64k(l) * sin64k(dec) >> 12) + ((cos64k(l) * cos64k(dec) >> 12) * cos64k(hour) >> 12);
}

static uint32_t add(uint32_t c, uint32_t light, int f)          /* f: of 256 */
{
    uint32_t v = 0;
    f = lim(f, 0, 256);
    for (int q = 16; q >= 0; q -= 8)
        v = v << 8 | MIN((c >> q & 255) + (light >> q & 255) * (uint32_t)f / 256, 255u);
    return v;
}

/* ---- the colours of the day ---- */
struct mood { int sun; uint32_t ground[2], hue[HUES]; };        /* top left and bottom right; the rest lie over them */
static const struct mood morning[] = {
    { -1700, { 0x070a26, 0x150a3a }, { 0x1c2ea0, 0x4e1c94, 0x08667f, 0x82227a, 0x2c55c8 } },     /* night */
    { -500,  { 0x1c1c5c, 0x5a2a78 }, { 0x5a48d8, 0xc04a9c, 0x2a8ac8, 0xf07898, 0x8a5af0 } },     /* first light */
    { 150,   { 0x8a78e0, 0xffa8a0 }, { 0xff7aa8, 0xffc07a, 0x7ab8ff, 0xffe0a8, 0xb07af0 } },     /* sunrise */
    { 1000,  { 0x48c0f0, 0xa8f0d0 }, { 0x30d8d0, 0xffe070, 0x58a0ff, 0xff9a88, 0x78e8a0 } },     /* morning */
    { 2600,  { 0x1880f8, 0x38d8f0 }, { 0x20c8f8, 0xffd838, 0xff5aa8, 0x88e858, 0x6a68ff } },     /* noon */
};
static const struct mood evening[] = {
    { -1700, { 0x070a26, 0x150a3a }, { 0x1c2ea0, 0x4e1c94, 0x08667f, 0x82227a, 0x2c55c8 } },
    { -500,  { 0x24165e, 0x7a1e6e }, { 0x7a30c8, 0xe8407c, 0x3a48c8, 0xff7a58, 0xb038b8 } },     /* dusk */
    { 150,   { 0xc03a98, 0xff8a40 }, { 0xff4a78, 0xffb038, 0x8a3ad8, 0xffd868, 0xff6a40 } },     /* sunset */
    { 1000,  { 0x4a90f0, 0xffc070 }, { 0xff9a50, 0x38c8e0, 0xff6a98, 0xffd850, 0x9a78f8 } },     /* afternoon */
    { 2600,  { 0x1880f8, 0x38d8f0 }, { 0x20c8f8, 0xffd838, 0xff5aa8, 0x88e858, 0x6a68ff } },
};

struct sky *sky_new(int w, int h)
{
    struct sky *s = kmalloc(sizeof *s);
    if (!s)
        return NULL;
    memset(s, 0, sizeof *s);
    s->w = w, s->h = h, s->y = h, s->gw = w / GRID + 2, s->gh = h / GRID + 2;
    s->glow = kmalloc((size_t)(s->gw * s->gh * 3) * sizeof *s->glow);
    s->a = kmalloc((size_t)(w * RIBBONS * 2) * sizeof *s->a);
    if (!s->glow || !s->a) {
        sky_free(s);
        return NULL;
    }
    s->b = s->a + w * RIBBONS;
    return s;
}

void sky_free(struct sky *s)
{
    if (s)
        kfree(s->glow), kfree(s->a), kfree(s);
}

static uint32_t weathered(uint32_t c, int kind)
{
    int grey = (int)((c >> 16 & 255) * 5 + (c >> 8 & 255) * 9 + (c & 255) * 2) / 16;
    static const struct { uint32_t with; int dull, tint; } k[SKY_KINDS] = {
        { 0, 0, 0 }, { 0, 0, 0 }, { 0x88a8f0, 20, 40 }, { 0xe0d8f8, 40, 90 }, { 0x2868d8, 10, 90 }, { 0xe0f0ff, 20, 100 }, { 0x4a28a8, 10, 120 },
    };
    uint32_t tint = mix(0, k[kind].with, 20 + grey * 236 / 255);        /* (dark stays dark) */
    return mix(mix(c, (uint32_t)grey * 0x10101u, k[kind].dull), tint, k[kind].tint);
}

void sky_begin(struct sky *s, const struct sky_when *t)
{
    int w = s->w, h = s->h, sun = sky_sun(t->minute, t->yday, t->lat), most = MAX(sky_sun(720, t->yday, t->lat), 300);
    s->y = 0;
    if (sun > 0)                                /* a winter's noon is a noon too */
        sun = sun * 2600 / most;
    const struct mood *m = t->minute < 720 ? morning : evening;
    int i = 0;
    while (i < 3 && sun > m[i + 1].sun)
        i++;
    int f = ease(sun, m[i].sun, m[i + 1].sun);
    for (int k = 0; k < HUES; k++)
        s->hue[k] = weathered(mix(m[i].hue[k], m[i + 1].hue[k], f), t->kind);
    for (int k = 0; k < 2; k++)
        s->ground[k] = weathered(mix(m[i].ground[k], m[i + 1].ground[k], f), t->kind);
    s->dark = 256 - ease(sun, -1100, 200);
    s->solid = t->kind == SKY_FOG ? 120 : t->kind == SKY_SNOW ? 180 : 256;

    /* the glow: a place for each hue, wandering */
    int turn = (int)(t->drift & 0xffff);       /* always whole times of it, so that nothing jumps when it comes round */
    int cx[HUES], cy[HUES], r[HUES];
    for (int k = 0; k < HUES; k++) {
        cx[k] = w / 2 + (w * 9 / 16) * cos64k(k * 13107 + turn) / 4096;
        cy[k] = h / 2 + (h * 9 / 16) * sin64k(k * 26214 + 5000 - turn * 2) / 4096;
        r[k] = h * (62 + k * 7) / 100 + 1;
    }
    uint16_t *g = s->glow;
    for (int y = 0; y < s->gh; y++)
        for (int x = 0; x < s->gw; x++) {
            int px = x * GRID, py = y * GRID, at = (px * 128 / w + py * 128 / h), c[3];
            for (int q = 0; q < 3; q++) {
                int p0 = (int)(s->ground[0] >> (16 - 8 * q) & 255), p1 = (int)(s->ground[1] >> (16 - 8 * q) & 255);
                c[q] = p0 * 256 + (p1 - p0) * MIN(at, 256);
            }
            for (int k = 0; k < HUES; k++) {
                int dx = (px - cx[k]) * 256 / r[k], dy = (py - cy[k]) * 256 / r[k], d = (dx * dx + dy * dy) >> 8;
                if (d >= 256)
                    continue;
                int v = (256 - d) * (256 - d) >> 8;
                for (int q = 0; q < 3; q++)
                    c[q] += ((int)(s->hue[k] >> (16 - 8 * q) & 255) * 256 - c[q]) * (v * 7 / 8) >> 8;
            }
            for (int q = 0; q < 3; q++)
                *g++ = (uint16_t)lim(c[q], 0, 65279);
        }

    /* the ribbons: two edges each, which cross here and there, so that they seem to turn over */
    for (int k = 0; k < RIBBONS; k++) {
        int32_t *a = s->a + w * k, *b = s->b + w * k;
        int ph = turn * (k & 1 ? 1 : -1) + k * 9362 + (int)(hash(k, 3) & 0xffff), base = h * (18 + k * 11) / 100, wave = 65536 * (52 + k * 9) / 100;
        for (int x = 0; x < w; x++) {
            int u = (int)((int64_t)x * wave / w), slant = (x - w / 2) * h * (k & 1 ? -22 : 30) / 100 * 16 / w;
            int mid = base * 16 + slant + h * 240 / 100 * sin64k(u + ph) / 4096 + h * 80 / 100 * sin64k(u * 2 - ph + turn) / 4096;
            int wide = h * (9 + k % 3 * 3) * 16 / 100 * sin64k(u * 5 / 4 + ph * 2 + 9000) / 4096 + h * (k % 3 ? 80 : 144) / 100;
            a[x] = mid - wide + sin64k(u * 3 + ph) * (h * 16 / 60) / 4096;
            b[x] = mid + wide;
        }
    }
}

static inline uint32_t glow_at(const struct sky *s, const uint16_t *g, int x, int fy, uint32_t dither)
{
    int i = x / GRID * 3, fx = x % GRID, down = s->gw * 3;
    uint32_t v = 0;
    for (int q = 0; q < 3; q++, i++, dither >>= 8) {
        int c = ((g[i] * (GRID - fx) + g[i + 3] * fx) * (GRID - fy) + (g[i + down] * (GRID - fx) + g[i + down + 3] * fx) * fy) / (GRID * GRID);
        v = v << 8 | (uint32_t)(c + (int)(dither & 255)) >> 8;
    }
    return v;
}

static void row(const struct sky *s, uint32_t *o, int y)
{
    int w = s->w, h = s->h, fy = y % GRID, y16 = y * 16 + 8;
    const uint16_t *g = s->glow + (size_t)(y / GRID) * (size_t)s->gw * 3;
    static const uint8_t first[RIBBONS] = { 0, 2, 4, 1, 3, 0, 2 }, second[RIBBONS] = { 4, 0, 1, 3, 2, 1, 4 };
    for (int x = 0; x < w; x++) {
        uint32_t r = hash(x, y), c = glow_at(s, g, x, fy, r);
        for (int k = 0; k < RIBBONS; k++) {
            const int32_t *pa = s->a + w * k + x, *pb = s->b + w * k + x;
            int a = *pa, b = *pb, n = x + 1 < w ? 1 : -1, sa = 16 + ABS(pa[n] - a), sb = 16 + ABS(pb[n] - b);  /* s: how tall the edge is in one column */
            bool over = b < a;                  /* its other side */
            if (over) {
                int q = a;
                a = b, b = q, q = sa, sa = sb, sb = q;
            }
            if (y16 <= a - h / 3 || y16 >= b + sb / 2)
                continue;
            if (y16 < a + sa / 2) {                    /* its shadow, on what is behind */
                int d = MAX(a - y16, 0) * 256 / MAX(h / 3, 1);
                c = mix(c, mix(0, c, 130), (256 - d) * (256 - d) / 256 * 90 / 256 * s->solid / 256);
                if (y16 <= a - sa / 2)
                    continue;
            }
            int wide = MAX(b - a, 16), t = lim((y16 - a) * 256 / wide, 0, 256), edge = lim(MIN((y16 - a + sa / 2) * 64 / sa, (b + sb / 2 - y16) * 64 / sb), 0, 64);
            uint32_t hue = mix(s->hue[first[k]], s->hue[second[k]], (x * 256 / w + t / 2) * 2 / 3);
            int solid = over ? 70 + t * 120 / 256 : 215 - t * 165 / 256;        /* clear at one side, as silk is */
            int shine = 256 - ABS(t - (over ? 200 : 50)) * 5;
            hue = over ? mix(hue, mix(0, hue, 150), 110) : hue;
            if (shine > 0)
                hue = add(hue, 0xffffff, shine * shine / 256 * (over ? 40 : 105 - s->dark / 5) / 256);
            if (y16 - a < 24)                   /* the light on its fold */
                hue = add(hue, 0xffffff, MIN(24 - (y16 - a), 24) * (over ? 3 : 7) * (256 - s->dark / 2) / 256);
            c = mix(c, hue, solid * edge / 64 * s->solid / 256);
        }
        if (s->dark > 100 && (r & 0x7ff) == 5 && (hash(x / 3, y / 3) & 7) == 0)     /* a little glitter at night */
            c = add(c, 0xe0e8ff, (int)(r >> 24) * (s->dark - 100) / 160);
        o[x] = c;
    }
}

bool sky_more(struct sky *s, uint32_t *px, int n)
{
    for (; n && s->y < s->h; n--, s->y++)
        row(s, px + (size_t)s->y * (size_t)s->w, s->y);
    return s->y >= s->h;
}
