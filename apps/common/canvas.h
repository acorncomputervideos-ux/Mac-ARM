#pragma once
/*
 * A small painter for Ninefold's own programs (0.80; original code;
 * docs/NATIVE.md): smooth-edged shapes in a 32-bit picture kept off the
 * screen, integer arithmetic only. Shapes are paths of points in 1/16
 * pixels; text is QuickDraw's, drawn into the same picture.
 */
#include "ninefold.h"
#pragma clang diagnostic ignored "-Wunused-function"      /* each program uses what it needs */

struct canvas { GWorldPtr gw; Handle pixels; int w, h; };
static struct canvas *cv;               /* the one being painted */
static uint32_t *cv_px;                 /* its pixels: 00 RR GG BB in memory */

static void cv_use(struct canvas *c)
{
    cv = c;
    cv_px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(c->gw))), (uint32_t)(c->w * c->h * 4));
}

static bool cv_new(struct canvas *c, int w, int h)
{
    c->gw = NFNewGWorld((int16_t)w, (int16_t)h);
    c->w = w;
    c->h = h;
    if (c->gw)
        cv_use(c);
    return c->gw != 0;
}

/* Into the current port, which should be the window. */
static void cv_show(const struct canvas *c, const Rect *from, const Rect *to)
{
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&black);
    RGBBackColor(&white);
    GrafPtr port;
    GetPort(&port);
    CopyBits(rd32(GetGWorldPixMap(c->gw)), port + 2, from, to, 0, 0);
}

/* ---- numbers ---- */
static const int16_t cv_quarter[65] = {
    0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474,
    1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824,
    2896, 2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745,
    3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095,
    4096,
};

/* sin of a (256 to a turn), times 4096 */
static int cv_sin(int a)
{
    a &= 255;
    int q = a & 63;
    switch (a >> 6) {
    case 0:  return cv_quarter[q];
    case 1:  return cv_quarter[64 - q];
    case 2:  return -cv_quarter[q];
    default: return -cv_quarter[64 - q];
    }
}
static int cv_cos(int a) { return cv_sin(a + 64); }

static int cv_sqrt(int64_t v)
{
    int64_t r = 0, bit = 1LL << 40;
    while (bit > v)
        bit >>= 2;
    for (; bit; bit >>= 2) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return (int)r;
}

static uint32_t cv_seed = 0x9d2c5681;
static int cv_rand(int n)               /* 0 to n - 1 */
{
    cv_seed ^= cv_seed << 13;
    cv_seed ^= cv_seed >> 17;
    cv_seed ^= cv_seed << 5;
    return (int)((cv_seed >> 3) % (uint32_t)n);
}

/* ---- colours, 0xRRGGBB ---- */
static uint32_t cv_mix(uint32_t a, uint32_t b, int t)          /* t of 256 */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    uint32_t g = ((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00;
    return rb | g;
}

static uint32_t cv_get(int x, int y) { return __builtin_bswap32(cv_px[y * cv->w + x]); }
static void cv_set(int x, int y, uint32_t c)
{
    if (x >= 0 && y >= 0 && x < cv->w && y < cv->h)
        cv_px[y * cv->w + x] = __builtin_bswap32(c);
}

static void cv_rect(int x, int y, int w, int h, uint32_t c)
{
    int x1 = MIN(x + w, cv->w), y1 = MIN(y + h, cv->h);
    x = MAX(x, 0);
    uint32_t v = __builtin_bswap32(c);
    for (int j = MAX(y, 0); j < y1; j++)
        for (int i = x; i < x1; i++)
            cv_px[j * cv->w + i] = v;
}

/* A block of another canvas; pixels of colour `key` are left out (-1: none). */
static void cv_blit(const struct canvas *s, int sx, int sy, int w, int h, int dx, int dy, int key)
{
    const uint32_t *p = (const uint32_t *)(const void *)Gn(rd32(rd32(GetGWorldPixMap(s->gw))), (uint32_t)(s->w * s->h * 4));
    uint32_t k = __builtin_bswap32((uint32_t)key);
    for (int j = MAX(0, -dy); j < h && dy + j < cv->h; j++)
        for (int i = MAX(0, -dx); i < w && dx + i < cv->w; i++) {
            uint32_t v = p[(sy + j) * s->w + sx + i];
            if (key < 0 || v != k)
                cv_px[(dy + j) * cv->w + dx + i] = v;
        }
}

/* ---- paths ----
 * cv_begin, then parts, then cv_fill (which leaves the path, so a
 * shadow and a shape can share one). Parts that overlap are one shape;
 * a part ended with cv_hole is cut out. */
#define CV_MAXPT 1400
static int cv_x[CV_MAXPT], cv_y[CV_MAXPT], cv_next[CV_MAXPT], cv_n, cv_from;
static int8_t cv_way[CV_MAXPT];

static void cv_begin(void) { cv_n = cv_from = 0; }
static void cv_pt(int x, int y)
{
    if (cv_n < CV_MAXPT) {
        cv_x[cv_n] = x;
        cv_y[cv_n] = y;
        cv_next[cv_n] = cv_n + 1;
        cv_n++;
    }
}

static void cv_end(bool hole)
{
    int64_t area = 0;
    if (cv_n - cv_from < 3) {
        cv_n = cv_from;
        return;
    }
    cv_next[cv_n - 1] = cv_from;
    for (int i = cv_from; i < cv_n; i++)
        area += (int64_t)cv_x[i] * cv_y[cv_next[i]] - (int64_t)cv_x[cv_next[i]] * cv_y[i];
    for (int i = cv_from; i < cv_n; i++)
        cv_way[i] = (int8_t)((area < 0) != hole ? -1 : 1);
    cv_from = cv_n;
}
static void cv_close(void) { cv_end(false); }
static void cv_hole(void) { cv_end(true); }

static void cv_curve(int x1, int y1, int x2, int y2, int x, int y)     /* a Bezier from the last point */
{
    int x0 = cv_x[cv_n - 1], y0 = cv_y[cv_n - 1];
    for (int i = 1; i <= 10; i++) {
        int t = i, u = 10 - i;
        cv_pt((x0 * u * u * u + 3 * x1 * u * u * t + 3 * x2 * u * t * t + x * t * t * t) / 1000,
              (y0 * u * u * u + 3 * y1 * u * u * t + 3 * y2 * u * t * t + y * t * t * t) / 1000);
    }
}

static void cv_arc(int cx, int cy, int rx, int ry, int a0, int a1)     /* points from angle a0 to a1 */
{
    int step = MAX(rx, ry) > 600 ? 4 : MAX(rx, ry) > 100 ? 8 : 16;
    for (int a = a0;; a += step) {
        if (a > a1)
            a = a1;
        cv_pt(cx + rx * cv_cos(a) / 4096, cy + ry * cv_sin(a) / 4096);
        if (a == a1)
            break;
    }
}
static void cv_ellipse(int cx, int cy, int rx, int ry) { cv_arc(cx, cy, rx, ry, 0, 252); cv_close(); }

static void cv_round(int x, int y, int w, int h, int r)
{
    cv_arc(x + w - r, y + r, r, r, -64, 0);
    cv_arc(x + w - r, y + h - r, r, r, 0, 64);
    cv_arc(x + r, y + h - r, r, r, 64, 128);
    cv_arc(x + r, y + r, r, r, 128, 192);
    cv_close();
}

/* The ground of a window of H lines, or a piece of it: porcelain, a little lighter above. */
static inline void cv_ground(int x, int y, int w, int h, int H)
{
    for (int i = y; i < y + h; i++)
        cv_rect(x, i, w, 1, cv_mix(0xf7f7fc, 0xe7e8f0, H > 1 ? MIN(MAX(i, 0), H - 1) * 255 / (H - 1) : 0));
}

static void cv_line(int x0, int y0, int x1, int y1, int width)         /* with round ends */
{
    int dx = x1 - x0, dy = y1 - y0, len = cv_sqrt((int64_t)dx * dx + (int64_t)dy * dy);
    if (len) {
        int nx = -dy * width / 2 / len, ny = dx * width / 2 / len;
        cv_pt(x0 + nx, y0 + ny);
        cv_pt(x1 + nx, y1 + ny);
        cv_pt(x1 - nx, y1 - ny);
        cv_pt(x0 - nx, y0 - ny);
        cv_close();
    }
    if (width > 20) {
        cv_ellipse(x0, y0, width / 2, width / 2);
        cv_ellipse(x1, y1, width / 2, width / 2);
    }
}

/* Fill the path: c0 at its top to c1 at its bottom, over what is there by
 * `alpha` (255: opaque). Moved by (ox, oy) sixteenths. */
static void cv_fill_at(uint32_t c0, uint32_t c1, int alpha, int ox, int oy)
{
    static int16_t cover[2048];
    int top = 1 << 30, bot = -(1 << 30);
    for (int i = 0; i < cv_from; i++) {
        top = MIN(top, cv_y[i] + oy);
        bot = MAX(bot, cv_y[i] + oy);
    }
    if (bot <= top)
        return;
    int W = MIN(cv->w, 2047);
    for (int y = MAX(top >> 4, 0); y <= bot >> 4 && y < cv->h; y++) {
        int lo = W, hi = -1, in0 = 0, in1 = W;         /* in0 to in1: inside at every height, if the row is one plain stretch */
        struct { int a, b; } span[4];
        bool plain = true;
        for (int k = 0; k < 4; k++) {
            int sy = y * 16 + 2 + k * 4, nx = 0;
            struct { int x, way; } cross[64];
            for (int i = 0; i < cv_from && nx < 64; i++) {
                int j = cv_next[i], y0 = cv_y[i] + oy, y1 = cv_y[j] + oy;
                if ((y0 <= sy) == (y1 <= sy))
                    continue;
                int x = cv_x[i] + ox + (int)((int64_t)(cv_x[j] - cv_x[i]) * (sy - y0) / (y1 - y0));
                int way = (y1 > y0 ? 1 : -1) * cv_way[i], at = nx++;
                while (at && cross[at - 1].x > x) {
                    cross[at] = cross[at - 1];
                    at--;
                }
                cross[at].x = x;
                cross[at].way = way;
            }
            span[k].a = span[k].b = 0;
            if (plain && nx == 2 && cross[0].way) {  /* put off, in case all four are like it */
                span[k].a = MAX(cross[0].x, 0), span[k].b = MIN(cross[1].x, W * 16);
                in0 = MAX(in0, (span[k].a >> 4) + 1), in1 = MIN(in1, ((span[k].b - 1) >> 4) - 1);
                if (in1 - in0 >= 8)
                    continue;
            }
            for (int q = 0; q < k && plain; q++) {   /* not so: those put off, dot by dot */
                int a = span[q].a, b = span[q].b;
                if (b <= a)
                    continue;
                int pa = a >> 4, pb = (b - 1) >> 4;
                lo = MIN(lo, pa);
                hi = MAX(hi, pb);
                for (int p = pa; p <= pb; p++)
                    cover[p] = (int16_t)(cover[p] + MIN(b, p * 16 + 16) - MAX(a, p * 16));
            }
            plain = false;
            int wind = 0;
            for (int i = 0; i + 1 < nx; i++) {
                wind += cross[i].way;
                if (!wind)
                    continue;
                int a = MAX(cross[i].x, 0), b = MIN(cross[i + 1].x, W * 16);
                if (b <= a)
                    continue;
                int pa = a >> 4, pb = (b - 1) >> 4;
                lo = MIN(lo, pa);
                hi = MAX(hi, pb);
                if (pa == pb) {
                    cover[pa] = (int16_t)(cover[pa] + b - a);
                } else {
                    cover[pa] = (int16_t)(cover[pa] + 16 - (a & 15));
                    for (int p = pa + 1; p < pb; p++)
                        cover[p] = (int16_t)(cover[p] + 16);
                    cover[pb] = (int16_t)(cover[pb] + b - pb * 16);
                }
            }
        }
        if (plain) {                    /* the ends dot by dot, the middle at one go */
            for (int k = 0; k < 4; k++) {
                int a = span[k].a, b = span[k].b;
                lo = MIN(lo, a >> 4);
                hi = MAX(hi, (b - 1) >> 4);
                for (int p = a >> 4; p < in0; p++)
                    cover[p] = (int16_t)(cover[p] + p * 16 + 16 - MAX(a, p * 16));
                for (int p = in1 + 1; p <= (b - 1) >> 4; p++)
                    cover[p] = (int16_t)(cover[p] + MIN(b, p * 16 + 16) - p * 16);
            }
        }
        if (hi < lo)
            continue;
        uint32_t c = c0 == c1 ? c0 : cv_mix(c0, c1, MIN(MAX((y * 16 + 8 - top) * 256 / (bot - top), 0), 256));
        uint32_t full = __builtin_bswap32(c);
        if (plain) {
            uint32_t *p = &cv_px[y * cv->w + in0], *end = p + (in1 - in0 + 1);
            int t = alpha + (alpha >> 7);
            if (t >= 256)
                while (p < end)
                    *p++ = full;
            else if (t > 0)
                for (; p < end; p++)
                    *p = __builtin_bswap32(cv_mix(__builtin_bswap32(*p) & 0xffffff, c, t));
        }
        for (int x = lo; x <= hi; x++) {
            if (plain && x == in0) {
                x = in1;
                continue;
            }
            int t = MIN((int)cover[x], 64) * (alpha + (alpha >> 7)) / 64;
            cover[x] = 0;
            if (t >= 256)
                cv_px[y * cv->w + x] = full;
            else if (t > 0)
                cv_px[y * cv->w + x] = __builtin_bswap32(cv_mix(__builtin_bswap32(cv_px[y * cv->w + x]) & 0xffffff, c, t));
        }
    }
}
static void cv_fill(uint32_t c0, uint32_t c1) { cv_fill_at(c0, c1, 255, 0, 0); }

/* Whole shapes, in pixels */
static void cv_disc(int x, int y, int r, uint32_t c0, uint32_t c1)
{
    cv_begin();
    cv_ellipse(x * 16, y * 16, r * 16, r * 16);
    cv_fill(c0, c1);
}
static void cv_box(int x, int y, int w, int h, int r, uint32_t c0, uint32_t c1)
{
    cv_begin();
    cv_round(x * 16, y * 16, w * 16, h * 16, r * 16);
    cv_fill(c0, c1);
}
static void cv_stroke(int x0, int y0, int x1, int y1, int width16, uint32_t c)
{
    cv_begin();
    cv_line(x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, width16);
    cv_fill(c, c);
}

/* ---- text ---- */
static void cv_font(int font, int size, int face)      /* for the canvas */
{
    SetPort(cv->gw);
    TextFont((int16_t)font);
    TextSize((int16_t)size);
    TextFace((int16_t)face);
}
static int cv_width(const char *s) { return TextWidth(s, 0, (int16_t)strlen(s)); }
static void cv_text(int x, int y, const char *s, uint32_t c)           /* y: the baseline */
{
    RGBColor rgb = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    SetPort(cv->gw);
    RGBForeColor(&rgb);
    MoveTo((int16_t)x, (int16_t)y);
    DrawText(s, 0, (int16_t)strlen(s));
}
static void cv_centre(int x, int y, const char *s, uint32_t c) { cv_text(x - cv_width(s) / 2, y, s, c); }
