#pragma once
/* What the shelf and its toys look like (1.5; original pictures). */
#include "apps/knickknacks/toys.h"

enum { W = 720, H = 420, SHELF = 356, LAMP_X = 104, LAMP_FOOT = 292, GLOBE_X = 322, GLOBE_Y = 214, CRADLE_X = 574, PIVOT = 150 };
enum { WAX_COLOURS = 5 };
static const struct { const char *name; uint32_t top, foot, water0, water1, glow; } wax_colour[WAX_COLOURS] = {
    { "Sunset", 0xffb030, 0xf0304c, 0x541048, 0x8c1c44, 0xff6a3c },
    { "Lagoon", 0x7cf4e4, 0x1c98e8, 0x0c1c58, 0x14408c, 0x3cb8ff },
    { "Lime", 0xe8f860, 0x48c028, 0x0c3c38, 0x186450, 0x90f040 },
    { "Grape", 0xf0a0ff, 0x9030e0, 0x2c0c58, 0x501880, 0xc060ff },
    { "Snowball", 0xffffff, 0xf8a8c8, 0x7c1430, 0xb42844, 0xff90a8 },
};
static int wax_is;
static bool dim;                        /* the lights in the room are out */
static uint32_t backdrop[W * H];
static bool backdrop_old = true;

static uint32_t shade_by(uint32_t c, int t) { return t < 256 ? cv_mix(0, c, t) : cv_mix(c, 0xffffff, t - 256); }

static void add_glow(uint32_t *p, int cx, int cy, int r, uint32_t c, int most)          /* light on the wall */
{
    for (int y = MAX(cy - r, 0); y < MIN(cy + r, H); y++)
        for (int x = MAX(cx - r, 0); x < MIN(cx + r, W); x++) {
            int d = cv_sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
            if (d < r) {
                int k = (r - d) * 256 / r;
                p[y * W + x] = cv_mix(p[y * W + x], c, k * k / 256 * most / 256);
            }
        }
}

static void make_backdrop(void)
{
    static const uint32_t wood[2] = { 0xb0703c, 0x8a5028 };
    int light = dim ? 74 : 256;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint32_t c;
            if (y < SHELF - 20) {                       /* paper: a pattern of petals, tone on tone */
                int u = (x + (y / 48 & 1) * 24) % 48 - 24, v = y % 48 - 24, on = 0;
                for (int k = 0; k < 2; k++) {
                    int a = k ? (u + v) * 7 / 10 : u, b = k ? (u - v) * 7 / 10 : v;
                    on |= (a * a * 6 + (ABS(b) - 10) * (ABS(b) - 10)) < 80 || (b * b * 6 + (ABS(a) - 10) * (ABS(a) - 10)) < 80;
                }
                c = cv_mix(0x5c8c94, 0x34606c, y * 256 / SHELF);
                c = on ? cv_mix(c, 0xb8dcd8, 34) : u * u + v * v < 14 ? cv_mix(c, 0xffe0a0, 90) : c;
            } else {                                    /* the board: its top, then its edge */
                int front = y >= SHELF + 14, g = cv_sin((x * 3 + cv_sin(x / 5 + y * 3) / 300) / 9 + y * (front ? 23 : 9)) / 128 + cv_sin(x / 3 + y * 31) / 400;
                c = cv_mix(front ? wood[1] : wood[0], front ? 0x6a3a1c : 0xd49458, MIN(MAX(128 + g * 3, 0), 256));
                if (y >= SHELF - 20 && y < SHELF - 17)
                    c = shade_by(c, 150);
                if (y >= SHELF + 14 && y < SHELF + 17)
                    c = shade_by(c, 330);
                if (front)
                    c = shade_by(c, 256 - (y - SHELF - 14) * 2);
                if (y > H - 9)
                    c = shade_by(c, 120);
            }
            backdrop[y * W + x] = dim ? cv_mix(shade_by(c, light), 0x101838, 60) : c;
        }
    if (lamp_warm > 40) {
        add_glow(backdrop, LAMP_X, 200, dim ? 300 : 190, wax_colour[wax_is].glow, dim ? 190 : 80);
        add_glow(backdrop, LAMP_X, SHELF - 6, 130, wax_colour[wax_is].glow, dim ? 120 : 50);
    }
    /* what stands on it throws a shadow */
    static const int16_t foot[3][3] = { { LAMP_X + 8, SHELF - 2, 62 }, { GLOBE_X + 8, SHELF - 2, 92 }, { CRADLE_X + 8, SHELF - 2, 112 } };
    for (int k = 0; k < 3; k++)
        for (int y = -12; y <= 12; y++)
            for (int x = -foot[k][2]; x <= foot[k][2]; x++) {
                int d = x * x * 256 / (foot[k][2] * foot[k][2]) + y * y * 256 / 144;
                if (d < 256)
                    backdrop[(foot[k][1] + y) * W + foot[k][0] + x] = shade_by(backdrop[(foot[k][1] + y) * W + foot[k][0] + x], 256 - (256 - d) * 3 / 5);
            }
    for (int i = 0; i < W * H; i++)
        backdrop[i] = __builtin_bswap32(backdrop[i] & 0xffffff);
    backdrop_old = false;
}

/* ---- the lamp ---- */
static void metal(int cx, int y0, int w0, int y1, int w1)       /* a turned piece of brass */
{
    uint32_t lit = dim ? 150 : 256;
    for (int y = y0; y < y1; y++) {
        int w = w0 + (w1 - w0) * (y - y0) / MAX(y1 - y0 - 1, 1);
        for (int x = -w; x <= w; x++) {
            int u = x * 128 / MAX(w, 1), t = 150 + cv_cos(u / 2 + 18) / 30 - (ABS(u + 46) < 13 ? -110 : 0) - (ABS(u) > 112 ? 90 : 0) + ((y - y0) < 2 ? 60 : 0);
            uint32_t c = shade_by(0xb88c3c, MIN(MAX(t, 30), 440));
            cv_set(cx + x, y, shade_by(c, (int)lit));
        }
    }
}

static void draw_lamp(void)
{
    uint32_t c0 = wax_colour[wax_is].top, c1 = wax_colour[wax_is].foot, w0 = wax_colour[wax_is].water0, w1 = wax_colour[wax_is].water1;
    int lit = 90 + lamp_warm * 166 / 256;
    for (int up = 0; up < LAMP_H; up++) {
        int half = lamp_half(up), y = LAMP_FOOT - up;
        uint32_t water = shade_by(cv_mix(w1, w0, up * 256 / LAMP_H), lit * 5 / 4), wc = shade_by(cv_mix(c1, c0, up * 256 / LAMP_H), lit);
        for (int x = -half; x <= half; x++) {
            int v = lamp_at(x, up), u = x * 256 / half;
            uint32_t c = water;
            if (v > 210) {
                int in = MIN(v - 210, 46) * 256 / 46, deep = MIN(MAX(v - 256, 0), 400);
                uint32_t k = cv_mix(cv_mix(wc, c1, 110), cv_mix(wc, 0xffffff, 60), deep * 256 / 400);
                c = cv_mix(water, k, in);
            } else if (v > 90) {
                c = cv_mix(water, wc, (v - 90) * 60 / 120);     /* it lights the water round it */
            }
            int edge = ABS(u);                                  /* the glass is round */
            if (edge > 190)
                c = shade_by(c, 256 - (edge - 190) * 2);
            if (u > -200 && u < -160)
                c = cv_mix(c, 0xffffff, 74 - ABS(u + 180) * 3);
            if (u > 176 && u < 196)
                c = cv_mix(c, 0xffffff, 34);
            cv_set(LAMP_X + x, y, c);
        }
    }
    int top = LAMP_FOOT - LAMP_H;
    metal(LAMP_X, top - 26, 13, top - 22, 14);
    metal(LAMP_X, top - 22, 14, top + 2, 27);
    metal(LAMP_X, LAMP_FOOT, 49, LAMP_FOOT + 5, 50);
    metal(LAMP_X, LAMP_FOOT + 5, 47, SHELF - 26, 25);
    metal(LAMP_X, SHELF - 26, 25, SHELF - 6, 45);
    metal(LAMP_X, SHELF - 6, 48, SHELF, 48);
    cv_disc(LAMP_X, SHELF - 16, 4, lamp_on ? 0xffd0a0 : 0x502018, lamp_on ? 0xff4030 : 0x301010);       /* its switch */
}

/* ---- the globe: a cottage, two firs, a street lamp and a black cat ---- */
static int glx, gly;                              /* its middle, in pixels */
static void g_quad(int x0, int y0, int x1, int y1, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_pt((glx + x0) * 16, (gly + y0) * 16), cv_pt((glx + x1) * 16, (gly + y0) * 16), cv_pt((glx + x1) * 16, (gly + y1) * 16), cv_pt((glx + x0) * 16, (gly + y1) * 16);
    cv_close();
    cv_fill(a, b);
}
static void g_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_pt((glx + x0) * 16, (gly + y0) * 16), cv_pt((glx + x1) * 16, (gly + y1) * 16), cv_pt((glx + x2) * 16, (gly + y2) * 16);
    cv_close();
    cv_fill(a, b);
}
static void fir(int x, int y, int s)
{
    g_quad(x - 2, y - 4, x + 2, y + 2, 0x6a4424, 0x4a2c14);
    for (int i = 0; i < 3; i++) {
        int w = (17 - i * 4) * s / 16, b = y - 3 - i * 13 * s / 16, t = b - 22 * s / 16;
        g_tri(x, t, x + w, b, x - w, b, 0x3c8c5c, 0x1c5040);
        g_tri(x, t, x + w * 5 / 10, t + (b - t) * 6 / 10, x - w * 6 / 10, t + (b - t) * 6 / 10, 0xffffff, 0xdce8f8);
    }
}
static void draw_globe(void)
{
    glx = GLOBE_X + (globe_x >> 8), gly = GLOBE_Y + (globe_y >> 8);
    int r = GLOBE_R, lit = dim ? 1 : 0;
    /* the stand */
    int by = gly + 78;
    for (int y = 0; y < SHELF - GLOBE_Y - 78; y++) {
        int w = y < 7 ? 58 : y < 12 ? 62 : 60 + (y - 12) * 18 / 52;
        for (int x = -w; x <= w; x++) {
            int u = x * 128 / w, t = 160 + cv_cos(u / 2 + 16) / 34 - (ABS(u) > 116 ? 60 : 0) + (y == 0 || y == 12 ? 80 : 0) - (y == 11 ? 70 : 0) - y / 2 + cv_sin(x * 2 + y * 17) / 500;
            cv_set(glx + x, by + y, shade_by(shade_by(0x8c2c30, MAX(t, 30)), lit ? 130 : 256));
        }
    }
    cv_begin(), cv_round((glx - 34) * 16, (by + 24) * 16, 68 * 16, 20 * 16, 5 * 16), cv_fill(lit ? 0x8a6c34 : 0xf0cc70, lit ? 0x5c4418 : 0xa87828);
    cv_begin(), cv_round((glx - 32) * 16, (by + 26) * 16, 64 * 16, 16 * 16, 4 * 16), cv_fill(lit ? 0x705424 : 0xd8b050, lit ? 0x846834 : 0xecc868);
    cv_font(kFontSans, 9, bold);
    cv_centre(glx, by + 37, "NINEFOLD", lit ? 0x2c1c08 : 0x5a3c10);
    /* the key that winds it, at its side */
    cv_begin(), cv_line((glx + 70) * 16, (by + 40) * 16, (glx + 80) * 16, (by + 40) * 16, 48), cv_fill(0xc89c48, 0x8a6420);
    cv_begin(), cv_ellipse((glx + 86) * 16, (by + 34) * 16, 96, 112), cv_ellipse((glx + 86) * 16, (by + 46) * 16, 96, 112), cv_fill(0xf4d480, 0xa07428);
    cv_begin(), cv_ellipse((glx + 86) * 16, (by + 34) * 16, 40, 48), cv_ellipse((glx + 86) * 16, (by + 46) * 16, 40, 48), cv_fill(0x5c4018, 0x4a3010);
    /* the night inside */
    cv_begin(), cv_ellipse(glx * 16, gly * 16, r * 16, r * 16), cv_fill(0x182c68, 0x6c94d0);
    for (int i = 0; i < 14; i++)
        cv_set(glx + (i * 37 % 110) - 55, gly - 62 + i * 23 % 50, 0xd8e4ff);
    cv_disc(glx + 36, gly - 46, 9, 0xfffbe4, 0xf0e4b4);
    cv_begin();                                         /* hills behind */
    cv_pt((glx - 80) * 16, (gly + 34) * 16);
    for (int x = -80; x <= 80; x += 8)
        cv_pt((glx + x) * 16, (gly + 24 - cv_cos(x * 2 + 30) / 420 + ABS(x) / 12) * 16);
    cv_pt((glx + 72) * 16, (gly + 50) * 16), cv_pt((glx - 72) * 16, (gly + 50) * 16);
    cv_close(), cv_fill(0xa8c0e8, 0x88a4d8);
    cv_begin();                                         /* the snow they stand on */
    for (int x = -76; x <= 76; x += 4)
        cv_pt((glx + x) * 16, (gly + ground_at(x) - 1) * 16);
    for (int a = 20; a <= 108; a += 4)
        cv_pt(glx * 16 + (r - 2) * cv_cos(a) / 256, gly * 16 + (r - 2) * cv_sin(a) / 256);
    cv_close(), cv_fill(0xffffff, 0xb4c8ec);
    fir(-52, 40, 17), fir(-34, 43, 12), fir(56, 41, 14);
    g_quad(-14, 16, 26, 44, 0xe0a870, 0xb87848);        /* the cottage */
    g_quad(10, 0, 17, 14, 0xa85040, 0x883830);
    g_quad(9, -2, 18, 1, 0xffffff, 0xdce8f8);
    g_tri(-20, 18, 6, -4, 32, 18, 0xffffff, 0xd0dcf4);
    g_tri(-14, 16, 6, 0, 26, 16, 0xf4f8ff, 0xc4d4f0);
    g_quad(-9, 23, 0, 32, 0x6a4020, 0x6a4020), g_quad(-8, 24, -1, 31, 0xffe890, 0xffb840);
    g_quad(13, 23, 22, 32, 0x6a4020, 0x6a4020), g_quad(14, 24, 21, 31, 0xffe890, 0xffb840);
    g_quad(-5, 24, -4, 31, 0x6a4020, 0x6a4020), g_quad(17, 24, 18, 31, 0x6a4020, 0x6a4020);
    g_quad(3, 27, 10, 44, 0x3c6c58, 0x285040);
    cv_set(glx + 8, gly + 36, 0xffe080);
    cv_begin(), cv_ellipse((glx + 40) * 16, (gly + 4) * 16, 16 * 16, 16 * 16), cv_fill_at(0xffe8a0, 0xffe8a0, 60, 0, 0);
    g_quad(39, 8, 41, 43, 0x20242c, 0x20242c), g_quad(37, 0, 43, 8, 0xfff4b8, 0xffd060), g_tri(36, 0, 40, -4, 44, 0, 0x20242c, 0x20242c);
    cv_begin(), cv_ellipse((glx - 22) * 16, (gly + 41) * 16, 5 * 16, 6 * 16), cv_ellipse((glx - 20) * 16, (gly + 33) * 16, 4 * 16, 56), cv_fill(0x17171d, 0x17171d);    /* and Edwin */
    g_tri(-24, 32, -23, 27, -20, 31, 0x17171d, 0x17171d), g_tri(-20, 31, -17, 27, -16, 32, 0x17171d, 0x17171d);
    cv_stroke(glx - 26, gly + 45, glx - 32, gly + 41, 34, 0x17171d);
    cv_set(glx - 21, gly + 33, 0xf0f060), cv_set(glx - 18, gly + 33, 0xf0f060);
    cv_rect(glx - 21, gly + 37, 3, 3, 0xffffff);
    for (int i = 0; i < FLURRY; i++) {
        const struct bit *b = &bits[i];
        int x = glx + (b->x >> 8), y = gly + (b->y >> 8);
        if (x < 1 || y < 1 || x >= W - 2 || y >= H - 2)
            continue;
        cv_set(x, y, 0xffffff);
        if (b->z)
            cv_set(x + 1, y, cv_mix(cv_get(x + 1, y), 0xffffff, 210)), cv_set(x, y + 1, cv_mix(cv_get(x, y + 1), 0xffffff, 200));
        if (b->z > 1)
            cv_set(x + 1, y + 1, cv_mix(cv_get(x + 1, y + 1), 0xffffff, 190)), cv_set(x - 1, y, cv_mix(cv_get(x - 1, y), 0xffffff, 110));
    }
    /* the glass: darker at its edge, and a window's light on it */
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int d = x * x + y * y;
            if (d < (r - 16) * (r - 16) || d >= r * r || glx + x < 0 || glx + x >= W || gly + y < 0 || gly + y >= H)
                continue;
            int k = cv_sqrt(d * 64) - (r - 16) * 8;     /* 0..128 */
            uint32_t was = cv_get(glx + x, gly + y);
            cv_set(glx + x, gly + y, k > 112 ? cv_mix(was, 0xe8f4ff, 130) : cv_mix(was, x + y < 0 ? 0xc0d8ff : 0x081030, k * k / 128));
        }
    cv_begin();
    cv_arc(glx * 16, gly * 16, 76 * 16, 76 * 16, 142, 182), cv_arc((glx + 5) * 16, (gly + 5) * 16, 70 * 16, 70 * 16, 182, 182);
    for (int a = 178; a >= 146; a -= 4)
        cv_pt((glx + 6) * 16 + 70 * cv_cos(a) / 256, (gly + 5) * 16 + 70 * cv_sin(a) / 256);
    cv_close(), cv_fill_at(0xffffff, 0xffffff, dim ? 70 : 150, 0, 0);
    cv_begin(), cv_ellipse((glx - 30) * 16, (gly - 62) * 16, 13 * 16, 5 * 16), cv_fill_at(0xffffff, 0xffffff, dim ? 60 : 130, 0, 0);
}

/* ---- the cradle ---- */
static void ball_place(int i, int *x, int *y)           /* 1/16 pixels */
{
    *x = (CRADLE_X + (i * 2 - BALLS + 1) * BALL_R) * 16 + STRING * rad_sin(ball[i].a) / 256;
    *y = PIVOT * 16 + STRING * rad_cos(ball[i].a) / 256;
}
static void rail(int x0, int y0, int x1, int y1, int w)
{
    cv_begin(), cv_line(x0 * 16, y0 * 16, x1 * 16, y1 * 16, w * 16), cv_fill(dim ? 0x484c58 : 0x8a90a0, dim ? 0x30333c : 0x585c6a);
    cv_begin(), cv_line(x0 * 16 - 14, y0 * 16 - 14, x1 * 16 - 14, y1 * 16 - 14, w * 16 / 3), cv_fill(dim ? 0x9a9eb0 : 0xf8faff, dim ? 0x7c8090 : 0xd0d4e0);
}
static void draw_cradle(void)
{
    static uint32_t face[BALL_R * 2 + 2][BALL_R * 2 + 2];
    static int made = -1;
    int l = CRADLE_X - 92, r = CRADLE_X + 92, n = BALL_R * 2 + 2;
    if (made != dim) {                                  /* a steel ball: the room bent round it */
        made = dim;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int u = (x * 2 - n + 1) * 128 / (BALL_R * 2), v = (y * 2 - n + 1) * 128 / (BALL_R * 2), d = u * u + v * v;
                int bend = v + d / 420, t = bend < 6 ? 330 - (6 - bend) * -1 : bend < 30 ? 90 : 170 + bend;
                t = t - d * 110 / 16384;
                uint32_t c = shade_by(bend < 6 ? 0xb4bccc : bend < 30 ? 0x8890a0 : 0xa8a09c, MIN(MAX(t, 30), 480));
                int hu = u + 44, hv = v + 50, h = hu * hu + hv * hv;
                if (h < 900)
                    c = cv_mix(c, 0xffffff, 256 - h * 256 / 900);
                face[y][x] = d <= 16384 ? (dim ? shade_by(c, 150) : c) | 0x1000000 : 0;
            }
    }
    /* its board */
    cv_box(l - 14, SHELF - 16, r - l + 28, 16, 5, dim ? 0x281818 : 0x4a2c24, dim ? 0x140c0c : 0x24120e);
    cv_box(l - 12, SHELF - 15, r - l + 24, 4, 2, dim ? 0x4c3430 : 0x946054, dim ? 0x301c18 : 0x5c342c);
    rail(l + 10, PIVOT - 14, r - 10, PIVOT - 14, 4);
    rail(l + 10, PIVOT - 14, l + 10, SHELF - 14, 4), rail(r - 10, PIVOT - 14, r - 10, SHELF - 14, 4);
    for (int i = 0; i < BALLS; i++) {
        int x, y, px = (CRADLE_X + (i * 2 - BALLS + 1) * BALL_R) * 16;
        ball_place(i, &x, &y);
        cv_begin(), cv_line(px, (PIVOT - 14) * 16, x, y - BALL_R * 16, 14), cv_line(px, PIVOT * 16 + 16, x, y - BALL_R * 16, 14);
        cv_fill(dim ? 0x8088a0 : 0xe8ecf4, dim ? 0x8088a0 : 0xe8ecf4);
        int bx = (x >> 4) - n / 2, by = (y >> 4) - n / 2;
        for (int j = 0; j < n; j++)                     /* round, with a softened edge */
            for (int k = 0; k < n; k++)
                if (face[j][k])
                    cv_set(bx + k, by + j, face[j][k] & 0xffffff);
    }
    rail(l, PIVOT, r, PIVOT, 5);
    rail(l, PIVOT, l, SHELF - 10, 5), rail(r, PIVOT, r, SHELF - 10, 5);
}

static void draw_shelf(void)
{
    if (backdrop_old)
        make_backdrop();
    memcpy(cv_px, backdrop, sizeof backdrop);
    draw_lamp();
    draw_cradle();
    draw_globe();
}
