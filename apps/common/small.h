#pragma once
/*
 * A small screen of 384 x 240 dots, 0RGB each, and what paints on it: the
 * pictures of an art file (apps/common/pen.py makes them), boxes, light and
 * words (1.5; original). Edwin's Night Out and Skirting Board Grand Prix
 * share it. The program's art.gen.h, first, says which picture is which:
 * P_COUNT of them, the letters from P_FONT.
 */
#include <stdbool.h>
#include <stdint.h>

#ifndef SMALL_W                                 /* (Route One's is 480 x 270 at most) */
#define SMALL_W 384
#define SMALL_H 240
#endif
enum { SW = SMALL_W, SH = SMALL_H };
static uint32_t scr[SH][SW];
static int clip_x0, clip_y0, clip_x1 = SW, clip_y1 = SH;        /* nothing is painted outside this */
static void clip(int x, int y, int w, int h) { clip_x0 = x, clip_y0 = y, clip_x1 = x + w, clip_y1 = y + h; }
static const uint8_t *art_data;
static uint32_t art_len;
static int sm16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
struct pic { int w, h, n; const uint8_t *pal, *px; };
static uint32_t sm32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static struct pic pic_of(int i)
{
    const uint8_t *p = art_data + sm32(art_data + 4 + 4 * i);
    int n = sm16(p + 4);
    return (struct pic){ sm16(p), sm16(p + 2), n, p + 8, p + 8 + 4 * n };
}
static bool art_open(const uint8_t *p, uint32_t len)
{
    art_data = p, art_len = len;
    return len > 1000 && sm32(p) == P_COUNT;
}
static uint32_t mixed(uint32_t a, uint32_t b, int t)            /* t of 256 of b */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return rb | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}
static uint32_t added(uint32_t a, uint32_t b, int t)            /* light on it */
{
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) {
        uint32_t v = (a >> s & 255) + ((b >> s & 255) * (uint32_t)t >> 8);
        o |= (v > 255 ? 255 : v) << s;
    }
    return o;
}
/* tint: 0 as it is; else every dot goes `much` of 256 toward it */
static void blit(int i, int x, int y, bool flip, uint32_t tint, int much)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    int x0 = x < clip_x0 ? clip_x0 - x : 0, x1 = x + p.w > clip_x1 ? clip_x1 - x : p.w, y0 = y < clip_y0 ? clip_y0 - y : 0, y1 = y + p.h > clip_y1 ? clip_y1 - y : p.h;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int c = 0; c < p.n; c++)
        pal[c] = much ? mixed(sm32(p.pal + 4 * c), tint, much) : sm32(p.pal + 4 * c);
    for (int r = y0; r < y1; r++) {
        const uint8_t *from = p.px + r * p.w;
        uint32_t *to = scr[y + r] + x;
        for (int c = x0; c < x1; c++) {
            int v = from[flip ? p.w - 1 - c : c];
            if (v)
                to[c] = pal[v];
        }
    }
}
/* a picture that joins itself left and right, its left edge `off` dots back */
static void ribbon(int i, int off, int y)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    for (int c = 0; c < p.n; c++)
        pal[c] = sm32(p.pal + 4 * c);
    off = (off % p.w + p.w) % p.w;
    for (int r = y < 0 ? -y : 0; r < p.h && y + r < SH; r++) {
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
static void box(int x, int y, int w, int h, uint32_t c, int t)  /* t of 256 of c over what is there */
{
    for (int r = y < clip_y0 ? clip_y0 : y; r < y + h && r < clip_y1; r++)
        for (int q = x < clip_x0 ? clip_x0 : x; q < x + w && q < clip_x1; q++)
            scr[r][q] = t >= 256 ? c : mixed(scr[r][q], c, t);
}
static void glow(int x, int y, int r, uint32_t c, int t)
{
    for (int dy = -r; dy <= r; dy++) {
        int sy = y + dy;
        if (sy < clip_y0 || sy >= clip_y1)
            continue;
        for (int dx = -r; dx <= r; dx++) {
            int sx = x + dx, d = dx * dx + dy * dy;
            if (sx < clip_x0 || sx >= clip_x1 || d >= r * r)
                continue;
            int v = t - t * d / (r * r);
            v = (v * v / (t ? t : 1) + ((sx + sy) & 1) * 6) / 14 * 14;          /* in steps, as pixels have it */
            scr[sy][sx] = added(scr[sy][sx], c, v);
        }
    }
}
static void dot(int x, int y, uint32_t c)
{
    if (x >= clip_x0 && x < clip_x1 && y >= clip_y0 && y < clip_y1)
        scr[y][x] = c;
}

/* ---- words ---- */
#ifdef BADGES                                   /* a game may have 1 to 8 in its words mean a small picture: a key, a button */
static int badge(int which, int x, int y, bool draw);   /* how wide it is */
#else
#define badge(which, x, y, draw) 0
#endif
static int words_wide(const char *s)
{
    int w = 0;
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            w += pic_of(P_FONT + *s - 32).w;
        else if (*s > 0 && *s < 9)
            w += badge(*s, 0, 0, false);
    return w;
}
static void words_edge(int x, int y, const char *s)
{
    for (; *s; s++) {
        if (*s > 0 && *s < 9)
            x += badge(*s, x, y, false);
        if (*s < 32 || *s > 126)
            continue;
        int g = P_FONT + *s - 32;
        for (int d = 0; d < 9; d++)
            if (d != 4)
                blit(g, x + d % 3 - 1, y + d / 3 - 1, false, 0x100c24, 256);
        x += pic_of(g).w;
    }
}
static void write_at(int x, int y, const char *s, uint32_t c)   /* the edge of them all first */
{
    words_edge(x, y, s);
    for (; *s; s++)
        if (*s >= 32 && *s < 127) {
            blit(P_FONT + *s - 32, x, y, false, c, 256);
            x += pic_of(P_FONT + *s - 32).w;
        } else if (*s > 0 && *s < 9) {
            x += badge(*s, x, y, true);
        }
}
static void write_mid(int x, int y, const char *s, uint32_t c) { write_at(x - words_wide(s) / 2, y, s, c); }
static int number(char *t, int v)       /* no printf here: the test and the program share this */
{
    char b[12];
    int n = 0, k = 0;
    do b[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n)
        t[k++] = b[--n];
    t[k] = 0;
    return k;
}
/* in lines no wider than w; how many there were. draw false: only count. */
static int paragraph(int x, int y, int w, const char *s, uint32_t c, bool middle, bool draw)
{
    int lines = 0;
    while (*s) {
        char t[80];
        int n = 0, keep = 0;
        while (s[n] && n < 79) {
            t[n] = s[n], t[n + 1] = 0;
            if (words_wide(t) > w)
                break;
            n++;
            if (!s[n] || s[n] == ' ')
                keep = n;
        }
        n = keep ? keep : n ? n : 1;
        t[n] = 0;
        if (draw)
            write_at(middle ? x + (w - words_wide(t)) / 2 : x, y + lines * 13, t, c);
        lines++;
        s += n;
        while (*s == ' ')
            s++;
    }
    return lines;
}

