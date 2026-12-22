#pragma once
/*
 * The chessmen and the board (0.87; original artwork, worked out by code).
 * Each man but the knight is turned on a lathe: a list of heights and
 * half widths, shaded as round wood lit from the upper left and seen a
 * little from above. The knight's head is carved from an outline. Sizes
 * are in a box 100 units high.
 */
#include "apps/common/canvas.h"

enum { SQ = 68, MAN = 68, MINI = 24 };

/* height from the top, half width, both times 10 */
static const int16_t turn_pawn[][2] = {
    { 285, 0 }, { 290, 40 }, { 305, 72 }, { 330, 100 }, { 370, 122 }, { 410, 126 }, { 450, 118 }, { 485, 95 }, { 505, 80 },
    { 512, 128 }, { 530, 150 }, { 548, 128 }, { 556, 82 }, { 620, 88 }, { 690, 112 }, { 740, 150 }, { 765, 190 }, { 775, 215 },
    { 800, 226 }, { 822, 215 }, { 826, 245 }, { 870, 262 }, { 905, 258 }, { -1, 0 } };
static const int16_t turn_rook[][2] = {
    { 215, 185 }, { 225, 190 }, { 330, 190 }, { 345, 175 }, { 365, 140 }, { 400, 128 }, { 560, 136 }, { 660, 156 }, { 715, 190 },
    { 735, 225 }, { 745, 245 }, { 775, 254 }, { 800, 243 }, { 806, 275 }, { 860, 292 }, { 905, 287 }, { -1, 0 } };
static const int16_t turn_bishop[][2] = {
    { 95, 0 }, { 100, 22 }, { 118, 38 }, { 140, 34 }, { 152, 20 }, { 160, 40 }, { 190, 78 }, { 240, 115 }, { 290, 130 },
    { 340, 124 }, { 385, 95 }, { 405, 82 }, { 412, 140 }, { 432, 160 }, { 452, 138 }, { 460, 100 }, { 474, 118 }, { 490, 100 },
    { 500, 80 }, { 600, 92 }, { 680, 125 }, { 730, 175 }, { 750, 215 }, { 780, 238 }, { 805, 225 }, { 810, 260 }, { 860, 278 },
    { 905, 273 }, { -1, 0 } };
static const int16_t turn_queen[][2] = {
    { 60, 0 }, { 64, 22 }, { 84, 36 }, { 104, 24 }, { 112, 60 }, { 130, 100 }, { 150, 120 }, { 158, 205 }, { 175, 210 }, { 215, 180 },
    { 290, 142 }, { 340, 122 }, { 352, 165 }, { 372, 178 }, { 392, 160 }, { 402, 115 }, { 418, 135 }, { 436, 115 }, { 446, 90 },
    { 560, 98 }, { 660, 132 }, { 715, 185 }, { 740, 228 }, { 772, 254 }, { 800, 240 }, { 806, 278 }, { 860, 298 }, { 905, 292 },
    { -1, 0 } };
static const int16_t turn_king[][2] = {
    { 150, 60 }, { 165, 120 }, { 185, 175 }, { 205, 192 }, { 225, 186 }, { 290, 146 }, { 335, 124 }, { 346, 170 }, { 368, 184 },
    { 390, 165 }, { 400, 118 }, { 418, 138 }, { 436, 118 }, { 446, 94 }, { 560, 102 }, { 660, 138 }, { 715, 192 }, { 740, 235 },
    { 772, 262 }, { 800, 247 }, { 806, 286 }, { 860, 306 }, { 905, 300 }, { -1, 0 } };
static const int16_t turn_base[][2] = {         /* under the knight */
    { 700, 185 }, { 712, 200 }, { 735, 222 }, { 745, 242 }, { 775, 252 }, { 800, 240 }, { 806, 272 }, { 860, 290 }, { 905, 285 },
    { -1, 0 } };
static const int16_t carve_knight[][2] = {      /* across from the middle, down */
    { 20, 95 }, { 48, 172 }, { 120, 215 }, { 190, 290 }, { 232, 390 }, { 244, 500 }, { 232, 610 }, { 205, 730 }, { -190, 730 },
    { -185, 670 }, { -140, 590 }, { -60, 520 }, { -10, 455 }, { 0, 420 }, { -50, 440 }, { -120, 452 }, { -165, 480 }, { -210, 515 },
    { -262, 512 }, { -300, 470 }, { -302, 420 }, { -262, 360 }, { -222, 290 }, { -180, 225 }, { -110, 180 }, { -62, 160 },
    { -50, 105 }, { -20, 150 } };

static int half_width(const int16_t (*t)[2], int y)     /* -1: above or below it all */
{
    if (y < t[0][0])
        return -1;
    for (int i = 1; t[i][0] >= 0; i++)
        if (y <= t[i][0]) {
            int h = t[i][0] - t[i - 1][0];
            return t[i - 1][1] + (h ? (t[i][1] - t[i - 1][1]) * (y - t[i - 1][0]) / h : 0);
        }
    return -1;
}

/* How light (0 to 511, 256 is the wood as it is) the wood is where it
 * faces this way: across, up the page, and towards us, in 1024ths. */
static int lit(int nx, int ny, int nz)
{
    int d = (-nx * 470 + ny * 520 + nz * 740) / 1024;           /* the light: left, above, in front */
    int s = MAX(0, d - 850);                                    /* a gleam of polish */
    return MIN(110 + MAX(0, d) * 190 / 1024 + s * s / 90, 511);
}

/* The light at (x, y), or -1 where there is no wood. */
static int lathe(const int16_t (*t)[2], int x, int y)
{
    int h = y, w = 0;
    for (int i = 0; i < 3; i++) {       /* seen from above, a ring's front hangs lower */
        w = half_width(t, h);
        if (w < 0)
            w = half_width(t, MAX(t[0][0], MIN(h, 905)));
        int in = w * w - x * x;
        h = y - (in > 0 ? cv_sqrt(in) : 0) * 22 / 100;
    }
    w = half_width(t, h);
    if (w <= 0 || ABS(x) > w) {
        w = half_width(t, y);           /* the back edge of the top */
        if (w <= 0 || ABS(x) > w || y > 905)
            return -1;
        return lit(0, 900, 480);
    }
    int nx = x * 1024 / w, nz = cv_sqrt(1024 * 1024 - nx * nx);
    int a = half_width(t, h - 8), b = half_width(t, h + 8), ny = a < 0 || b < 0 ? 0 : MAX(-700, MIN((b - a) * 1024 / 34, 700));
    int len = cv_sqrt((int64_t)nx * nx + ny * ny + nz * nz);
    int l = lit(nx * 1024 / len, ny * 1024 / len, nz * 1024 / len);
    return ABS(nx) > 950 ? l * 5 / 8 : l;
}

static int carved(int x, int y)
{
    enum { N = ARRAY_SIZE(carve_knight) };
    bool in = false;
    int64_t near = 1ll << 40;
    int dx = 0, dy = 0;
    for (int i = 0, j = N - 1; i < N; j = i++) {
        int xi = carve_knight[i][0], yi = carve_knight[i][1], xj = carve_knight[j][0], yj = carve_knight[j][1];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
            in = !in;
        if (yi == 730 && yj == 730)
            continue;                   /* it goes on into the base */
        int ex = xj - xi, ey = yj - yi, l = ex * ex + ey * ey;
        int k = MAX(0, MIN((x - xi) * ex + (y - yi) * ey, l));
        int px = xi + (int)((int64_t)ex * k / l) - x, py = yi + (int)((int64_t)ey * k / l) - y;
        int64_t d = (int64_t)px * px + py * py;
        if (d < near)
            near = d, dx = px, dy = py;
    }
    if (!in)
        return -1;
    int d = MAX(1, cv_sqrt(near)), tilt = d >= 95 ? 0 : 880 - d * 880 / 95;     /* rounded towards the edges */
    int l = lit(dx * tilt / d, -dy * tilt / d, cv_sqrt(1024 * 1024 - tilt * tilt));
    if (d < 9)
        return l * 5 / 8;
    int ex = x + 95, ey = y - 262;                                               /* the eye */
    if (ex * ex + ey * ey < 21 * 21)
        return 30;
    if ((x + 268) * (x + 268) + (y - 425) * (y - 425) < 14 * 14)                 /* a nostril */
        return 60;
    if (y > 470 && y < 484 && x < -190 && x > -285)                              /* the mouth */
        return 80;
    int m = x - (y < 290 ? 60 + (y - 170) / 2 : 120 + (y - 290) / 8);            /* the mane: grooves down the neck */
    if (y > 170 && m > 0 && y < 690) {
        int g = (y + m * 3 / 2) % 74;
        return g < 12 ? l * 6 / 10 : g < 22 ? MIN(l * 9 / 8, 511) : l;
    }
    if (y > 170 && m > -13 && y < 690)
        return l * 6 / 10;
    return l;
}

static int man_light(int k, int x, int y)
{
    static const int16_t (*const shape[7])[2] = { 0, turn_pawn, turn_base, turn_bishop, turn_rook, turn_queen, turn_king };
    if (k == 2) {
        int l = carved(x, y);
        return l >= 0 ? l : lathe(turn_base, x, y);
    }
    if (k == 6 && y < 172) {            /* the cross */
        bool up = ABS(x) < 23 + ABS(y - 90) / 8 && y > 20, over = ABS(y - 72) < 22 + ABS(x) / 8 && ABS(x) < 66;
        if (up || over)
            return x < -12 || (over && y < 62) ? 330 : x > 14 || (over && y > 82) ? 190 : 262;
    }
    if (k == 4 && y < 285 && y > 212 && (ABS(x) < 28 || (ABS(x) > 78 && ABS(x) < 118)))
        return y > 262 && ABS(x) < 185 ? 90 : -1;       /* battlements */
    if (k == 5 && y >= 150 && y < 200 && (ABS(x) + 28) % 84 < 14 + (200 - y) / 4)
        return y > 184 && ABS(x) < 190 ? 100 : -1;      /* her crown */
    if (k == 3) {                       /* the bishop's cut */
        int c = x + (y - 230) * 2 / 3;
        if (c > 30 && c < 58 && y > 170 && y < 295 && x < 200)
            return 50;
    }
    return lathe(shape[k], x, y);
}

/* Wood: 0 to 255, streaks along x. Smooth random values, two sizes. */
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (h ^ h >> 16) & 255; }
static int smooth(int x, int y, int sx, int sy)
{
    int gx = x / sx, gy = y / sy, fx = (x % sx) * 256 / sx, fy = (y % sy) * 256 / sy;
    fx = fx * fx * (768 - 2 * fx) >> 16;
    fy = fy * fy * (768 - 2 * fy) >> 16;
    int a = (int)hash2(gx, gy) * (256 - fx) + (int)hash2(gx + 1, gy) * fx, b = (int)hash2(gx, gy + 1) * (256 - fx) + (int)hash2(gx + 1, gy + 1) * fx;
    return (a / 256 * (256 - fy) + b / 256 * fy) >> 8;
}
static int grain(int x, int y)          /* x and y: 8ths of a pixel, not negative */
{
    int bend = smooth(x, y, 420, 160) / 6;
    int fine = smooth(x, y + bend, 900, 11), broad = smooth(x + 5000, y + bend, 1500, 60);
    return (fine * 2 + broad * 3) / 5;
}

/* Pixels with how solid they are in the top byte. */
static uint32_t man_big[2][7][MAN * MAN], man_small[2][7][MINI * MINI];

static void paint_man(uint32_t *out, int size, int k, bool black)
{
    enum { SS = 4 };
    static const uint32_t wood[2] = { 0xe6bd80, 0x6b3423 };
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) {
            int sum = 0, n = 0;
            for (int b = 0; b < SS; b++)
                for (int a = 0; a < SS; a++) {
                    int x = ((i * SS + a) * 2 + 1) * 1000 / (size * SS * 2) - 500, y = ((j * SS + b) * 2 + 1) * 1000 / (size * SS * 2);
                    int l = man_light(k, x, y);
                    if (l >= 0)
                        sum += l, n++;
                }
            if (!n) {
                out[j * size + i] = 0;
                continue;
            }
            int l = sum / n, g = grain(j * 8 + 900 * k, i * 8 + 400 * k + (black ? 9000 : 0));      /* the grain runs up it */
            uint32_t c = cv_mix(wood[black], black ? 0x34140c : 0xc08a4a, g * 3 / 5);
            c = l < 256 ? cv_mix(black ? 0x0c0403 : 0x3c200a, c, l) : cv_mix(c, black ? 0xffd9b8 : 0xfffaf0, l - 256);
            out[j * size + i] = (uint32_t)(n * 255 / (SS * SS)) << 24 | c;
        }
}

/* size x size pixels of it, at (x, y), kept inside the canvas; ghost: 256
 * is solid. */
static void put_man(const uint32_t *m, int size, int x, int y, int ghost)
{
    for (int j = MAX(0, -y); j < size && y + j < cv->h; j++)
        for (int i = MAX(0, -x); i < size && x + i < cv->w; i++) {
            uint32_t c = m[j * size + i];
            int a = (int)(c >> 24) * ghost >> 8;
            if (a)
                cv_px[(y + j) * cv->w + x + i] = __builtin_bswap32(cv_mix(cv_get(x + i, y + j), c & 0xffffff, a + (a >> 7)));
        }
}

/* The board without its men, with its frame, at (0, 0) in the canvas. */
static void paint_board(int side, int edge, bool turned)
{
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            int bx = x - edge, by = y - edge;
            uint32_t c;
            if (bx < 0 || by < 0 || bx >= 8 * SQ || by >= 8 * SQ) {
                bool across = (bx < 0 ? x : bx >= 8 * SQ ? side - 1 - x : 9999) > (by < 0 ? y : by >= 8 * SQ ? side - 1 - y : 9999);
                int g = across ? grain(x * 8 + 7000, y * 8 + (by > 0) * 4000) : grain(y * 8 + 3000, x * 8 + (bx > 0) * 2500);
                c = cv_mix(0x5a2c16, 0x2c1208, g);
                int d = MIN(MIN(x, y), MIN(side - 1 - x, side - 1 - y)), in = MAX(MAX(-bx, -by), MAX(bx - 8 * SQ + 1, by - 8 * SQ + 1));
                if (d < 2)
                    c = cv_mix(c, x < 2 || y < 2 ? 0xffd0a0 : 0, 90);
                if (in <= 2)
                    c = in == 1 ? 0x1c0a04 : 0xc99a4c;         /* a brass line */
            } else {
                int f = bx / SQ, r = by / SQ, ix = bx % SQ, iy = by % SQ, o = (int)hash2(f + 31, r + 17);
                bool light = (f + r) % 2 == 0;
                int g = o & 1 ? grain(iy * 8 + o * 90, ix * 8 + o * 37) : grain(ix * 8 + o * 90, iy * 8 + o * 37);
                c = light ? cv_mix(0xf0d6a4, 0xcfa268, g) : cv_mix(0xa4683a, 0x6c3a1c, g);
                c = cv_mix(c, o & 2 ? 0xffffff : 0, (o >> 3) / 2);
                if (!ix || !iy)
                    c = cv_mix(c, 0x201008, 60);
            }
            cv_px[y * cv->w + x] = __builtin_bswap32(c);
        }
    cv_font(kFontSans, 12, bold);
    for (int i = 0; i < 8; i++) {
        char f[2] = { (char)('a' + (turned ? 7 - i : i)), 0 }, r[2] = { (char)('8' - (turned ? 7 - i : i)), 0 };
        for (int k = 0; k < 2; k++) {           /* cut into the wood: a light edge below a dark letter */
            uint32_t ink = k ? 0xe2b878 : 0x180804;
            cv_centre(edge + i * SQ + SQ / 2, edge + 8 * SQ + edge / 2 + 5 - !k, f, ink);
            cv_centre(edge / 2, edge + i * SQ + SQ / 2 + 5 - !k, r, ink);
        }
    }
}
