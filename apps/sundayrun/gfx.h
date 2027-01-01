#pragma once
/*
 * The Sunday Run's picture: 480 x 270 dots, 0RGB each, and what paints on it
 * (original code): pictures that come at any size, tinted by the hour and the
 * haze, and light that adds. Whole numbers throughout.
 */
#include <stdbool.h>
#include <stdint.h>

enum { SW = 480, SH = 270 };
static uint32_t scr[SH][SW];
static const uint8_t *art_data;
static inline uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline int be16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
/* w, h, colours, smaller copies, how wide it is in the world, where its foot is */
struct pic { int w, h, n, mips, wide, foot; const uint8_t *pal, *px; };
static struct pic pic_of(int i)
{
    const uint8_t *p = art_data + be32(art_data + 4 + 4 * i);
    return (struct pic){ be16(p), be16(p + 2), be16(p + 4), be16(p + 6), be16(p + 8), be16(p + 10), p + 12, p + 12 + 4 * be16(p + 4) };
}
static inline uint32_t mixed(uint32_t a, uint32_t b, int t)     /* t of 256 of b */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return rb | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}
static inline uint32_t added(uint32_t a, uint32_t b, int t)
{
    uint32_t r = (a >> 16 & 255) + ((b >> 16 & 255) * (uint32_t)t >> 8), g = (a >> 8 & 255) + ((b >> 8 & 255) * (uint32_t)t >> 8), l = (a & 255) + ((b & 255) * (uint32_t)t >> 8);
    return (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (l > 255 ? 255 : l);
}
static inline uint32_t times(uint32_t a, uint32_t b)            /* seen by light of colour b: 0x80 leaves it alone */
{
    uint32_t r = (a >> 16 & 255) * (b >> 16 & 255) >> 7, g = (a >> 8 & 255) * (b >> 8 & 255) >> 7, l = (a & 255) * (b & 255) >> 7;
    return (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (l > 255 ? 255 : l);
}
static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static inline uint32_t hash2(uint32_t a, uint32_t b) { a = (a * 374761393u) ^ (b * 668265263u); a = (a ^ a >> 13) * 1274126177u; return a ^ a >> 16; }

struct tint { uint32_t light, haze; int much; };                /* the hour's light, then the haze, `much` of 256 */
static inline uint32_t tinted(uint32_t c, const struct tint *t) { return mixed(times(c, t->light), t->haze, t->much); }

/* Picture i, `dw` dots wide, its foot at y and its middle at x; nothing at or below `floor` */
static void sprite(int i, int x, int y, int dw, bool flip, int floor, const struct tint *t)
{
    struct pic p = pic_of(i);
    if (dw < 1 || dw > 1600)
        return;
    const uint8_t *px = p.px;
    int w = p.w, h = p.h, dh = (dw * p.h + p.w / 2) / p.w, m = 0;
    if (dh < 1)
        return;
    while (m + 1 < p.mips && w / 2 >= dw - dw / 8 && w > 2 && h > 2)
        px += w * h, w = (w + 1) / 2, h = (h + 1) / 2, m++;
    int x0 = x - dw / 2, y0 = y - dh + dh * p.foot / p.h, sx0 = x0 < 0 ? 0 : x0, sx1 = x0 + dw > SW ? SW : x0 + dw, sy0 = y0 < 0 ? 0 : y0, sy1 = y0 + dh > floor ? floor : y0 + dh;
    if (sy1 > SH)
        sy1 = SH;
    if (sx0 >= sx1 || sy0 >= sy1)
        return;
    uint32_t pal[256];
    for (int c = 1; c < p.n; c++)
        pal[c] = tinted(be32(p.pal + 4 * c), t);
    int step = (w << 16) / dw, vs = (h << 16) / dh, v = (sy0 - y0) * vs + vs / 2;
    for (int r = sy0; r < sy1; r++, v += vs) {
        const uint8_t *from = px + MIN(v >> 16, h - 1) * w;
        uint32_t *to = scr[r];
        int u = (sx0 - x0) * step + step / 2;
        for (int c = sx0; c < sx1; c++, u += step) {
            int q = from[flip ? w - 1 - (u >> 16) : u >> 16];
            if (q)
                to[c] = pal[q];
        }
    }
}
/* One that joins itself left and right, for what is far away: its top at y, `off` dots along */
static void ribbon(int i, int off, int y, int low, const struct tint *t)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    for (int c = 1; c < p.n; c++)
        pal[c] = tinted(be32(p.pal + 4 * c), t);
    off = (off % p.w + p.w) % p.w;
    for (int r = y < 0 ? -y : 0; r < p.h && y + r < low && y + r < SH; r++) {
        const uint8_t *from = p.px + r * p.w;
        uint32_t *to = scr[y + r];
        for (int x = 0, c = off; x < SW; x++) {
            if (from[c])
                to[x] = pal[from[c]];
            if (++c == p.w)
                c = 0;
        }
    }
}
static void box(int x, int y, int w, int h, uint32_t c, int t)
{
    for (int r = MAX(y, 0); r < MIN(y + h, SH); r++)
        for (int q = MAX(x, 0); q < MIN(x + w, SW); q++)
            scr[r][q] = mixed(scr[r][q], c, t);
}
static void glow(int x, int y, int rx, int ry, uint32_t c, int much, int floor)
{
    if (rx < 1 || ry < 1 || x + rx < 0 || x - rx >= SW)
        return;
    for (int r = MAX(y - ry, 0); r < MIN(MIN(y + ry + 1, SH), floor); r++) {
        int dy = (r - y) * 256 / ry, d2 = dy * dy;
        for (int q = MAX(x - rx, 0); q < MIN(x + rx + 1, SW); q++) {
            int dx = (q - x) * 256 / rx, d = 65536 - dx * dx - d2;
            if (d <= 0)
                continue;
            d = (d >> 8) * (d >> 8) >> 8;
            int v = (d * much >> 8) + (bayer[r & 3][q & 3] >> 1);
            scr[r][q] = added(scr[r][q], c, v & ~7);
        }
    }
}

/* ---- words ---- */
static int letter(int font, int ch) { return font + ch - 32; }
static int words_wide(int font, const char *s)
{
    int w = 0;
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            w += pic_of(letter(font, *s)).w;
    return w;
}
static void stamp(int i, int x, int y, uint32_t c, bool own)    /* as it is, its top left at x, y */
{
    struct pic p = pic_of(i);
    for (int r = MAX(0, -y); r < p.h && y + r < SH; r++)
        for (int q = MAX(0, -x); q < p.w && x + q < SW; q++) {
            int v = p.px[r * p.w + q];
            if (v)
                scr[y + r][x + q] = own ? be32(p.pal + 4 * v) : c;
        }
}
static void words(int font, int x, int y, const char *s, uint32_t c, uint32_t edge)
{
    for (int pass = 0; pass < 2; pass++) {
        int at = x;
        for (const char *q = s; *q; q++)
            if (*q >= 32 && *q < 127) {
                int g = letter(font, *q);
                if (pass)
                    stamp(g, at, y, c, false);
                else
                    for (int d = 0; d < 9; d++)
                        if (d != 4)
                            stamp(g, at + d % 3 - 1, y + d / 3 - 1, edge, false);
                at += pic_of(g).w;
            }
    }
}
static void words_mid(int font, int x, int y, const char *s, uint32_t c, uint32_t edge) { words(font, x - words_wide(font, s) / 2, y, s, c, edge); }
