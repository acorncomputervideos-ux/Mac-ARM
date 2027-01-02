#pragma once
/*
 * What is behind the pages of Dunfermline Manager (docs/DUNFERMLINE.md): one
 * of six pictures, darkened and dithered into sixteen steps of each colour.
 * They are made, not photographed: art/football/scenes.py. And two things
 * others draw with: a light, and a floodlight.
 */
static unsigned speck(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static int root(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
static void glow(int x, int y, int r, uint32_t v, int most)     /* light added round x, y; in dots */
{
    for (int j = MAX(y - r, cy0); j < MIN(y + r, cy1); j++)
        for (int i = MAX(x - r, cx0); i < MIN(x + r, cx1); i++) {
            int d = (i - x) * (i - x) + (j - y) * (j - y);
            if (d >= r * r)
                continue;
            int t = most - most * (d / r) / r;
            t = t * t / most;
            uint32_t p = scr[j][i];
            int a = (int)(p >> 16 & 255) + (int)(v >> 16 & 255) * t / 256, b = (int)(p >> 8 & 255) + (int)(v >> 8 & 255) * t / 256, c = (int)(p & 255) + (int)(v & 255) * t / 256;
            scr[j][i] = (uint32_t)MIN(a, 255) << 16 | (uint32_t)MIN(b, 255) << 8 | (uint32_t)MIN(c, 255);
        }
}
static void tower(int x, int top, int foot, int w)      /* a floodlight on its lattice, lit; in dots */
{
    for (int y = top; y < foot; y += 2) {
        int half = w / 6 + (y - top) * w / 4 / (foot - top), z = (y - top) % (w / 2) * 2 * half / (w / 2);
        fade(x - half, y, 4, 2, 0x0a1020, 0x0a1020), fade(x + half - 2, y, 4, 2, 0x0a1020, 0x0a1020);
        fade(x - half + z, y, 2, 2, 0x0a1020, 0x0a1020), fade(x + half - z, y, 2, 2, 0x0a1020, 0x0a1020);
    }
    glow(x, top, w * 2, 0xc8dcff, 110);
    fade(x - w / 2 - 2, top - w / 3 - 2, w + 4, w * 2 / 3 + 4, 0x141c30, 0x141c30);
    int d = w / 6;
    for (int r = 0; r < 4; r++)
        for (int i = 0; i < 6; i++)
            fade(x - w / 2 + i * d + 1, top - w / 3 + r * d + 1, d - 2, d - 2, 0xfffce0, 0xffe890);
}
/* the six pictures (art/football/scenes.py), as art.py packs them behind the letters */
enum { B_TUNNEL, B_NET, B_BOOTS, B_CUP, B_RAIN, B_DESK, B_TITLE };
static bool unpack(const uint8_t *from, int len, uint8_t *to, int room);        /* what was deflated; the program's, or the test's */
static void backdrop(int what)
{
    static int is = -1;
    static uint8_t raw[PH * (PW + 1)];
    if (what != is) {
        int n = what == B_TITLE ? B_TUNNEL : what, at = le32(letters + 20 + 4 * n), end = n < B_DESK ? le32(letters + 24 + 4 * n) : le32(letters);
        const uint8_t *c = letters + at;
        unsigned level = what == B_TITLE ? 256 : what == B_TUNNEL || what == B_DESK ? 190 : 132;
        is = what;
        if (!unpack(c + 768, end - at - 768, raw, (int)sizeof raw))
            memset(raw, 0, sizeof raw);
        for (int j = 0; j < PH; j++)
            for (int i = 0; i < PW; i++) {
                static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
                const uint8_t *p = c + 3 * raw[j * (PW + 1) + 1 + i];
                int t = bayer[j & 3][i & 3], r = (int)(p[0] * level >> 8) + t, g = (int)(p[1] * level >> 8) + t, b = (int)(p[2] * level >> 8) + t;
                back[j][i] = (uint32_t)(MIN(r, 255) & 0xf0) * 17 / 16 << 16 | (uint32_t)(MIN(g, 255) & 0xf0) * 17 / 16 << 8 | (uint32_t)(MIN(b, 255) & 0xf0) * 17 / 16;       /* sixteen steps of each colour */
            }
    }
    memcpy(scr, back, sizeof scr);
}
