#pragma once
/*
 * What is behind the pages of Dunfermline Manager (docs/DUNFERMLINE.md):
 * a ground at night, a ball on the grass, a crowd, shirts on their pegs;
 * the title is the first of them, undimmed. They are worked out here, in
 * dots two across, and dithered into eight steps of each colour.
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
static void ball(int bx, int by, int r)         /* of the old black and white kind, and its shadow; in dots */
{
    for (int j = -r / 4; j < r / 4; j++)
        for (int i = -r * 5 / 4; i < r * 5 / 4; i++) {          /* its shadow */
            int d = i * i * 16 / 25 + j * j * 16, x = bx + i - r / 4, y = by + r * 9 / 10 + j;
            if (d < r * r && x >= 0 && x < PW && y >= 0 && y < PH)
                scr[y][x] = mix(scr[y][x], 0x04120a, (unsigned)(200 - 200 * (d / r) / r));
        }
    static const int16_t five[12][3] = { { 526, 851, 0 }, { -526, 851, 0 }, { 526, -851, 0 }, { -526, -851, 0 }, { 0, 526, 851 }, { 0, -526, 851 }, { 0, 526, -851 }, { 0, -526, -851 }, { 851, 0, 526 }, { 851, 0, -526 }, { -851, 0, 526 }, { -851, 0, -526 } };
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++) {
            int d = r * r - i * i - j * j, x = bx + i, y = by + j;
            if (d < 0 || x < 0 || x >= PW || y < 0 || y >= PH)
                continue;
            int nx = i * 1000 / r, ny = j * 1000 / r, nz = root(d) * 1000 / r;
            int tx = (nx * 906 + ny * 423) / 1000, ty = (-nx * 423 + ny * 906) / 1000, tz = nz, one = -1000, two = -1000, three = -1000;
            int u = (ty * 940 + tz * 342) / 1000;       /* turned a little */
            tz = (tz * 940 - ty * 342) / 1000, ty = u;
            for (int k = 0; k < 12; k++) {
                int v = (tx * five[k][0] + ty * five[k][1] + tz * five[k][2]) / 1000;
                if (v > one)
                    three = two, two = one, one = v;
                else if (v > two)
                    three = two, two = v;
                else if (v > three)
                    three = v;
            }
            uint32_t v = one > 930 ? 0x15181e : one > 918 || (one - two < 14 && one < 925) ? 0x8a8e94 : 0xeef0ee;
            (void)three;
            int light = lim(150 + (-nx * 4 - ny * 7 + nz * 5) * 130 / 9500, 24, 256);
            v = mix(0x0c1810, v, (unsigned)light);
            scr[y][x] = d < 3 * r ? mix(scr[y][x], v, (unsigned)(d * 256 / (3 * r))) : v;
        }
}
static void turf(int bx, int by, int r)         /* a ball on the grass, close to */
{
    fade(0, 0, PW, 190, 0x0a1420, 0x2a4858);
    for (int i = 0; i < 26; i++)
        disc((int)(speck(i, 1) % PW), 20 + (int)(speck(i, 2) % 130), 12 + (int)(speck(i, 3) % 16), mix(0x203040, 0xc8d8f0, speck(i, 4) % 120));
    fade(0, 190, PW, PH - 190, 0x4a9a50, 0x103c1c);
    for (int j = 190; j < PH; j++)
        for (int i = 0; i < PW; i++) {  /* blades: longer the nearer */
            unsigned p = speck(i * 40 / (20 + (j - 190) / 6), (j * 6 + (int)(speck(i, 9) % 40)) / (8 + (j - 190) / 8));
            scr[j][i] = mix(scr[j][i], p & 1 ? 0x0a2c14 : 0x7cc060, 20 + p % 70);
        }
    for (int j = 250; j < 330; j++)     /* a line, across */
        for (int i = 0; i < PW; i++)
            if (j > 262 + i / 24 && j < 290 + i / 16 + (int)(speck(i, 5) % 5))
                scr[j][i] = mix(scr[j][i], 0xf0f4f0, 170 + speck(i, j) % 60);
    ball(bx, by, r);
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
static void fans(int y0, int rows, int u, int dark, int lift, int full, struct kit k)       /* people in rows from y0 down, in dots of u; the back ones dark, each row less so by lift */
{
    static const uint32_t coat[8] = { 0x2c3450, 0x5a5e68, 0x64482c, 0x343c4c, 0x888c94, 0x345844, 0x44342c, 0x8c3438 };
    for (int r = 0; r < rows; r++)
        for (int i = -1; i <= PW / 4 / u; i++) {
            unsigned p = speck(i, r + 60);
            int x = (i * 4 + (r & 1) * 2) * u, y = y0 + (r * 5 - ((p >> 5) % 7 == 6 ? 2 : 0)) * u, d = MAX(dark - r * lift, 0);
            uint32_t v = (p >> 9) % 5 < 3 ? pal_[kit((p >> 12) & 1 ? k.c1 : k.c2, 1)] : coat[(p >> 13) & 7], f = (p >> 17) % 6 ? 0xeab890 : 0x74503a;
            if ((int)(p % 100) >= full)
                continue;
            v = mix(v, 0x0e1020, (unsigned)d), f = mix(f, 0x0e1020, (unsigned)d);
            fade(x, y + 2 * u, 3 * u, 3 * u, v, v), fade(x + u, y, u, 2 * u, f, f);
        }
}
static void ground(struct kit k, bool title)    /* the ground on a Wednesday in November; for the title a ball on the grass too */
{
    static const uint32_t sky[6] = { 0x060a1c, 0x0c1636, 0x162a5c, 0x284884, 0x4c74ac, 0x90b0d0 };
    for (int i = 0; i < 5; i++)
        fade(0, i * 66, PW, 66, sky[i], sky[i + 1]);
    for (int i = 0; i < 60; i++)
        fade((int)(speck(i, 21) % PW) & ~1, (int)(speck(i, 22) % 110) & ~1, 2, 2, 0xc8c8f0, 0xc8c8f0);
    for (int c = 0; c < 9; c++) {       /* long thin clouds, lit from under */
        int y = 150 + c * 17, x = (int)(speck(c, 31) % PW) - 120, w = 200 + (int)(speck(c, 32) % 260);
        for (int j = 0; j < 10; j += 2) {
            int in = (j < 4 ? 4 - j : j - 4) * w / 14 + (int)(speck(c, j + 40) % 24);
            fade(x + in, y + j, w - 2 * in, 2, j < 6 ? 0x1c2c54 : 0x7c9cc8, j < 6 ? 0x1c2c54 : 0x7c9cc8);
        }
    }
    for (int x = 0; x < PW; x += 2) {   /* roofs and chimneys, far off, and an old abbey among them */
        unsigned p = speck(x / 34, 51), q = speck(x / 34, 52);
        int in = x % 34, h = 14 + (int)(p % 16) + (q % 3 ? (in < 17 ? in : 34 - in) / 2 : 0) + (in > 5 && in < 11 && q % 4 == 1 ? 12 : 0);
        if (x > 168 && x < 300)
            h = x < 200 ? 74 : x < 270 ? 38 + MIN(x - 200, 270 - x) / 2 : x < 292 ? 48 : h;
        if (x > 178 && x < 190)
            h += 26 - 4 * ABS(x - 184);
        fade(x, 306 - h, 2, h, 0x101a34, 0x101a34);
        if (h < 40 && in == 14 && q % 5 < 2)
            fade(x, 312 - h, 4, 4, 0xffd870, 0xffd870);
    }
    tower(250, 214, 330, 48), tower(PW - 250, 214, 330, 48);
    tower(56, 194, 330, 80), tower(PW - 56, 194, 330, 80);
    /* the stand: a long roof with a gable in the middle, and everybody under it */
    for (int y = 0; y < 34; y += 2)
        fade(PW / 2 - 6 - y * 2, 262 + y, 12 + y * 4, 2, y < 4 ? 0x8890a8 : 0x2a2c44, y < 4 ? 0x8890a8 : 0x2a2c44);
    disc(PW / 2, 284, 9, 0xf4f0e0), fade(PW / 2 - 1, 277, 2, 8, 0x14141c, 0x14141c), fade(PW / 2, 283, 6, 2, 0x14141c, 0x14141c);
    fade(0, 296, PW, 4, 0x8890a8, 0x8890a8), fade(0, 300, PW, 14, 0x34384e, 0x34384e), fade(0, 314, PW, 84, 0x0e1020, 0x1c2034);
    fans(322, 8, 2, 130, 18, 94, k);
    for (int x = 58; x < PW; x += 119)
        fade(x, 314, 4, 84, 0x70788c, 0x70788c);
    fade(0, 398, PW, 18, 0xe4e6ec, 0xb8bcc8), fade(0, 416, PW, 2, 0x0c1810, 0x0c1810);
    for (int i = 0; i * 68 < PW; i++)   /* the boards: only colours, from here */
        fade(i * 68, 398, 66, 18, i % 4 == 0 ? 0x2c4ca0 : i % 4 == 1 ? 0xe8c030 : i % 4 == 2 ? 0xa82830 : 0xe4e6ec, i % 4 == 0 ? 0x2c4ca0 : i % 4 == 1 ? 0xe8c030 : i % 4 == 2 ? 0xa82830 : 0xe4e6ec);
    for (int y = 418; y < PH; y += 2) { /* the grass, going away */
        int half = 300 + (y - 418) * 3;
        for (int b = -12; b < 22; b++) {
            int a = PW / 2 + (b - 5) * half / 5, c = PW / 2 + (b - 4) * half / 5;
            uint32_t v = mix(b & 1 ? 0x2a7a38 : 0x3c9a48, 0x0a3018, (unsigned)lim((y - 418) * 110 / 198, 0, 200));
            fade(a, y, c - a, 2, v, v);
        }
        for (int x = 0; x < PW; x += 2)
            if (speck(x, y) % 9 == 0)
                fade(x, y, 2, 2 + (y - 418) / 60, mix(scr[y][x], speck(y, x) & 1 ? 0x88c860 : 0x06200e, 80), mix(scr[y][x], speck(y, x) & 1 ? 0x88c860 : 0x06200e, 80));
    }
    fade(0, 440, PW, 4, 0xe4ece4, 0xe4ece4);
    if (!title)
        return;
    ball(710, 462, 116);
    for (int x = 600; x < 820; x += 2) {        /* it sits in the grass, not on it */
        int h = (int)(speck(x, 71) % 16) * (110 - ABS(x - 710)) / 70 + 2, y = 582 + (int)(speck(x, 72) % 6);
        if (speck(x, 73) % 3)
            fade(x, y - h, 2, h, 0x46a04c, 0x2a7a38);
    }
}
static void pegs(struct kit k)          /* shirts hanging in the dressing room */
{
    fade(0, 0, PW, PH, 0x3c4654, 0x181e28);
    for (int y = 0; y < PH; y += 44)
        for (int x = y / 44 % 2 * 50 - 50; x < PW; x += 100)
            fade(x + 2, y + 2, 96, 40, mix(0x46525f, 0x606e7c, speck(x, y) % 200), 0x3a4450);
    fade(0, 60, PW, 26, 0x6a4a2c, 0x3a2818);
    static const char *const cut[16] = { ".....ooo.ooo.....", "...oo###o###oo...", ".oossb######bsso.", "osssob######bosso", "osssob######bosso", ".ossob######boso.", "..ooob######booo.", "....ob######bo...",
                                         "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo..." };
    for (int s = 0; s < 4; s++) {
        int x0 = 6 + s * 240, u = 13;
        fade(x0 + 108, 66, 8, 40, 0xc0c8d0, 0x606870);
        for (int j = 0; j < 16 * u * 2; j++)
            for (int i = 0; i < 17 * u; i++) {
                int c = cut[MIN(j / u / 2 + (j < 7 * u ? j / u / 2 : 3), 15)][i / u], x = x0 + i, y = 96 + j;
                if (c == '.' || x >= PW || y >= PH)
                    continue;
                int fold = (int)(speck(i / 9, 3) % 3) * 8 + ABS(i - 8 * u) * 100 / (8 * u);
                uint32_t v = pal_[kit(cloth(k, i * 8 / u - 40, j * 8 / u - 8, 64, c == 's'), 1)];
                scr[y][x] = mix(v, 0x05070c, (unsigned)lim(fold + (c == 's' ? 40 : 0), 0, 200));
            }
    }
}
enum { B_NIGHT, B_BALL, B_CROWD, B_PEGS, B_TITLE };
static void backdrop(int what, int club)
{
    static int is = -1;
    int key = what * 1000 + club;
    if (key != is) {
        struct kit k = kit_of(club);
        is = key;
        unclip();
        if (what == B_BALL)
            turf(700, 330, 170);
        else if (what == B_CROWD)
            fade(0, 0, PW, PH, 0x0e1020, 0x1c2034), fans(-10, 21, 6, 120, 4, 94, k);
        else if (what == B_PEGS)
            pegs(k);
        else
            ground(k, what == B_TITLE);
        int level = what == B_TITLE ? 256 : what == B_CROWD ? 120 : what == B_NIGHT ? 140 : 160;
        for (int j = 0; j < PH; j++)
            for (int i = 0; i < PW; i++) {
                static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
                uint32_t v = mix(0, scr[j & ~1][i & ~1], (unsigned)level);
                int t = bayer[j >> 1 & 3][i >> 1 & 3] * 2;        /* eight steps of each colour */
                back[j][i] = (uint32_t)(MIN((int)(v >> 16 & 255) + t, 255) & 0xe0) * 73 / 64 << 16 | (uint32_t)(MIN((int)(v >> 8 & 255) + t, 255) & 0xe0) * 73 / 64 << 8 | (uint32_t)(MIN((int)(v & 255) + t, 255) & 0xe0) * 73 / 64;
            }
    }
    memcpy(scr, back, sizeof scr);
}
