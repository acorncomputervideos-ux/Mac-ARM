#pragma once
/*
 * Night Fair's screen, as a home computer of 1990 had it (2.0; original
 * code): 320 dots by 345 of 32 colours out of 4,096, with colour 0
 * changed on every line down the screen, and shown at twice the size.
 * Whole numbers, nothing of the Toolbox's.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/common/phys.h"

enum { LW = 320, LH = 345 };
static uint8_t (*px)[LW];               /* the picture being painted */
static uint8_t __attribute__((aligned(8))) px_back[LH][LW], px_scr[LH][LW];
static uint16_t px_copper[LH];          /* colour 0, line by line: 0xRGB */
static const uint16_t px_pal[32] = {
    0x000, 0x001, 0x113, 0x225, 0x347, 0x446, 0x779, 0xaab, 0xdde, 0xfff,       /* night and steel */
    0x402, 0x813, 0xd23, 0xf76, 0x520, 0xa50, 0xf91, 0xfc4, 0xfe9,              /* reds, golds */
    0x137, 0x26b, 0x4af, 0xaef, 0x032, 0x174, 0x4d6,                            /* blues, greens */
    0x214, 0x528, 0xb4b, 0xf9d, 0x321, 0xa75,                                   /* purples, wood */
};
enum { X_INK = 1, X_NAVY, X_BLUE0, X_SLATE, X_ST0, X_ST1, X_ST2, X_ST3, X_WHITE, X_RED0, X_RED1, X_RED2, X_RED3, X_GO0, X_GO1, X_GO2, X_GO3, X_GO4,
       X_BL0, X_BL1, X_BL2, X_BL3, X_GR0, X_GR1, X_GR2, X_PU0, X_PU1, X_PU2, X_PU3, X_WD0, X_WD1 };
struct ramp { uint8_t n, c[6]; };
static const struct ramp R_STEEL = { 6, { X_SLATE, X_ST0, X_ST1, X_ST2, X_ST3, X_WHITE } }, R_RED = { 5, { X_RED0, X_RED1, X_RED2, X_RED3, X_GO4 } },
    R_GOLD = { 5, { X_GO0, X_GO1, X_GO2, X_GO3, X_GO4 } }, R_BLUE = { 5, { X_BL0, X_BL1, X_BL2, X_BL3, X_WHITE } }, R_GREEN = { 4, { X_GR0, X_GR1, X_GR2, X_GO4 } },
    R_PINK = { 4, { X_PU0, X_PU1, X_PU2, X_PU3 } }, R_CREAM = { 5, { X_WD0, X_WD1, X_ST2, X_GO4, X_WHITE } };

static void dot(int x, int y, int c)
{
    if ((unsigned)x < LW && (unsigned)y < LH)
        px[y][x] = (uint8_t)c;
}
/* a colour of the ramp for a brightness of 0 to 255, dots of two mixed in between */
static int shade(const struct ramp *r, int v, int x, int y)
{
    static const uint8_t bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    int k = (v < 0 ? 0 : v > 255 ? 255 : v) * (r->n - 1) * 16 / 256 + bayer[(y & 3) * 4 + (x & 3)];
    return r->c[k / 16 < r->n ? k / 16 : r->n - 1];
}
static void bar(int x, int y, int w, int h, int c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            dot(i, j, c);
}
static void slope(int x, int y, int w, int h, const struct ramp *r, int v0, int v1)     /* from the top's brightness to the bottom's */
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            dot(x + i, y + j, shade(r, v0 + (v1 - v0) * j / (h > 1 ? h - 1 : 1), x + i, y + j));
}
static void frame(int x, int y, int w, int h, int light, int dark)
{
    bar(x, y, w, 1, light), bar(x, y, 1, h, light), bar(x, y + h - 1, w, 1, dark), bar(x + w - 1, y, 1, h, dark);
}
static void round_flat(int x, int y, int r, int c)
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + r / 2)
                dot(x + i, y + j, c);
}
static void round_veil(int x, int y, int r, int c)
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + r / 2 && ((x + i + y + j) & 1))
                dot(x + i, y + j, c);
}
static void globe(int x, int y, int r, const struct ramp *ramp, int add)                /* lit from the top left */
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + r / 2)
                dot(x + i, y + j, shade(ramp, 130 + add - (i * 75 + j * 95) / (r ? r : 1), x + i, y + j));
}
static void line(int x0, int y0, int x1, int y1, int c, int w)                          /* w dots thick, square ends */
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, sx = x1 > x0 ? 1 : -1, sy = y1 > y0 ? 1 : -1, e = dx - dy;
    for (;;) {
        for (int j = 0; j < w; j++)
            for (int i = 0; i < w; i++)
                dot(x0 - w / 2 + i, y0 - w / 2 + j, c);
        if (x0 == x1 && y0 == y1)
            return;
        int e2 = 2 * e;
        if (e2 > -dy)
            e -= dy, x0 += sx;
        if (e2 < dx)
            e += dx, y0 += sy;
    }
}
/* a shape with corners, bulging outwards only; light from v0 at its top to v1 at its foot */
static void shape(const int *p, int n, const struct ramp *r, int v0, int v1)
{
    int top = LH, foot = 0;
    for (int i = 0; i < n; i++)
        top = p[2 * i + 1] < top ? p[2 * i + 1] : top, foot = p[2 * i + 1] > foot ? p[2 * i + 1] : foot;
    for (int y = top; y <= foot; y++) {
        int l = LW * 16, rt = -LW * 16;
        for (int i = 0; i < n; i++) {
            const int *a = p + 2 * i, *b = p + 2 * ((i + 1) % n);
            if ((y < a[1] && y < b[1]) || (y > a[1] && y > b[1]))
                continue;
            int xa = a[0] * 16, xb = b[0] * 16;
            if (a[1] != b[1])
                xa = xb = a[0] * 16 + (b[0] - a[0]) * 16 * (y - a[1]) / (b[1] - a[1]);
            l = xa < l ? xa : l, l = xb < l ? xb : l, rt = xa > rt ? xa : rt, rt = xb > rt ? xb : rt;
        }
        for (int x = (l + 8) >> 4; x <= (rt + 7) >> 4; x++)
            dot(x, y, shade(r, v0 + (v1 - v0) * (y - top) / (foot > top ? foot - top : 1), x, y));
    }
}

/* ---- letters: 5 dots by 7, capitals only, each its own width ---- */
static const char px_have[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:!'/-*<>@";    /* @: a c in a ring */
static const uint8_t px_font[][7] = {
    { 14, 27, 27, 27, 27, 27, 14 }, { 6, 14, 6, 6, 6, 6, 15 }, { 30, 3, 3, 14, 24, 24, 31 }, { 30, 3, 3, 14, 3, 3, 30 }, { 27, 27, 27, 31, 3, 3, 3 },
    { 31, 24, 30, 3, 3, 27, 14 }, { 14, 24, 30, 27, 27, 27, 14 }, { 31, 3, 6, 6, 12, 12, 12 }, { 14, 27, 27, 14, 27, 27, 14 }, { 14, 27, 27, 15, 3, 3, 14 },
    { 14, 27, 27, 31, 27, 27, 27 }, { 30, 27, 27, 30, 27, 27, 30 }, { 15, 24, 24, 24, 24, 24, 15 }, { 30, 27, 27, 27, 27, 27, 30 }, { 31, 24, 24, 30, 24, 24, 31 },
    { 31, 24, 24, 30, 24, 24, 24 }, { 15, 24, 24, 27, 27, 27, 15 }, { 27, 27, 27, 31, 27, 27, 27 }, { 3, 3, 3, 3, 3, 3, 3 }, { 3, 3, 3, 3, 3, 27, 14 },
    { 27, 27, 30, 28, 30, 27, 27 }, { 24, 24, 24, 24, 24, 24, 31 }, { 17, 27, 31, 31, 21, 17, 17 }, { 25, 29, 31, 31, 27, 25, 25 }, { 14, 27, 27, 27, 27, 27, 14 },
    { 30, 27, 27, 30, 24, 24, 24 }, { 14, 27, 27, 27, 27, 30, 13 }, { 30, 27, 27, 30, 28, 30, 27 }, { 15, 24, 24, 14, 3, 3, 30 }, { 15, 6, 6, 6, 6, 6, 6 },
    { 27, 27, 27, 27, 27, 27, 14 }, { 27, 27, 27, 27, 27, 14, 4 }, { 17, 17, 21, 31, 31, 27, 17 }, { 27, 27, 14, 4, 14, 27, 27 }, { 27, 27, 27, 14, 6, 6, 6 },
    { 31, 3, 6, 14, 12, 24, 31 },
    { 0, 0, 0, 0, 0, 3, 3 }, { 0, 0, 0, 0, 3, 3, 1 }, { 0, 3, 3, 0, 3, 3, 0 }, { 3, 3, 3, 3, 3, 0, 3 }, { 3, 3, 1, 0, 0, 0, 0 }, { 3, 3, 6, 6, 12, 24, 24 },
    { 0, 0, 0, 15, 0, 0, 0 }, { 4, 4, 31, 14, 14, 27, 0 }, { 1, 3, 7, 15, 7, 3, 1 }, { 8, 12, 14, 15, 14, 12, 8 }, { 14, 17, 23, 20, 23, 17, 14 },
};
_Static_assert(sizeof px_font / sizeof px_font[0] == sizeof px_have - 1, "a letter for each");
static int glyph(char ch, int *w)
{
    char c = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
    for (int i = 0; px_have[i]; i++)
        if (px_have[i] == c) {
            int all = 0;
            for (int y = 0; y < 7; y++)
                all |= px_font[i][y];
            *w = all < 4 ? 2 : all < 16 ? 4 : 5;
            return i;
        }
    *w = 3;
    return -1;
}
static int wide(const char *s, int n, int k)
{
    int t = 0, w;
    for (int i = 0; i < n && s[i]; i++)
        glyph(s[i], &w), t += w * k + 1;
    return t ? t - 1 : 0;
}
/* k: how many dots wide each dot is, t: how tall; c: a colour, or 32 + a ramp's place in the table for a run of colours down the letters */
static void words(int x, int y, const char *s, int n, int k, int t, int c, int edge)
{
    static const uint8_t run[][7] = { { X_GO4, X_GO4, X_GO3, X_GO2, X_GO3, X_GO2, X_GO1 }, { X_WHITE, X_BL3, X_BL2, X_BL1, X_GO4, X_GO2, X_RED2 }, { X_GO3, X_GO3, X_GO2, X_GO2, X_GO2, X_GO1, X_GO1 } };
    for (int pass = edge ? 0 : 1; pass < 2; pass++) {
        int at = x, w;
        for (int i = 0; i < n && s[i]; i++) {
            int g = glyph(s[i], &w);
            if (g >= 0)
                for (int r = 0; r < 7; r++)
                    for (int b = 0; b < w; b++)
                        if (px_font[g][r] >> (w - 1 - b) & 1) {
                            if (pass)
                                bar(at + b * k, y + r * t, k, t, c >= 32 ? run[c - 32][r] : c);
                            else
                                bar(at + b * k - 1, y + r * t - 1, k + 2, t + 2 + (k > 1), edge);
                        }
            at += w * k + 1;
        }
    }
}
static int px_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void middle(int x, int y, const char *s, int c) { int n = px_len(s); words(x - wide(s, n, 1) / 2, y, s, n, 1, 1, c, 0); }
