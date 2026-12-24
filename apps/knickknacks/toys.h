#pragma once
/*
 * The three toys of Knick-Knacks and how they move (1.5; original code;
 * docs/NATIVE.md): wax that is warmed, rises, cools and sinks; flakes in a
 * globe of water; five steel balls on strings. Whole numbers only. What
 * they look like is shelf.h. tests/host/test_knickknacks.c plays with them.
 */
#include "apps/common/canvas.h"

/* ---- the lamp: blobs in a bottle, 1/256 pixels from the middle of its foot, up being less ---- */
enum { WAXES = 8, LAMP_H = 190, LAMP_POOL = 15 };
static struct wax { int x, y, vx, vy, heat, r; } wax[WAXES];
static bool lamp_on = true;
static int lamp_warm;                           /* 0 cold to 256 */

static int lamp_half(int up)                    /* how wide the bottle is that high up, in pixels */
{
    return 46 - up * 21 / LAMP_H;
}

static void lamp_start(void)
{
    for (int i = 0; i < WAXES; i++) {
        static const uint8_t size[WAXES] = { 21, 17, 19, 13, 15, 11, 16, 9 };
        wax[i] = (struct wax){ (cv_rand(40) - 20) * 256, -(10 + i * 21) * 256, 0, 0, 60 + cv_rand(140), size[i] };
    }
    lamp_warm = lamp_on ? 256 : 0;
}

static void lamp_step(void)
{
    lamp_warm = MIN(MAX(lamp_warm + (lamp_on ? 1 : -1), 0), 256);
    for (int i = 0; i < WAXES; i++) {
        struct wax *w = &wax[i];
        int up = -w->y / 256;
        w->heat += up < 34 ? lamp_warm / 85 : up > LAMP_H - 60 ? -3 : cv_rand(3) ? 0 : -1;      /* the bulb is below */
        w->heat = MIN(MAX(w->heat, 0), 255);
        w->vy += (118 - w->heat) / 24;                                  /* warm wax is light */
        w->vy -= w->vy / 24;
        w->vy = MIN(MAX(w->vy, -110), 130);
        w->vx += cv_rand(5) - 2 - w->x / 4096;
        for (int k = 0; k < WAXES; k++)                 /* they push a little, and don't all sit in one place */
            if (k != i && ABS(wax[k].x - w->x) + ABS(wax[k].y - w->y) < 22 * 256)
                w->vx += w->x < wax[k].x || (w->x == wax[k].x && i < k) ? -2 : 2;
        w->vx -= w->vx / 16;
        w->x += w->vx, w->y += w->vy;
        int low = -(w->r / 2) * 256, high = -(LAMP_H - w->r - 4) * 256;
        if (w->y > low)
            w->y = low, w->vy = 0;
        if (w->y < high)
            w->y = high, w->vy = 0;
        int side = MAX(lamp_half(-w->y / 256) - w->r - 2, 0) * 256;
        if (ABS(w->x) > side)
            w->x = w->x < 0 ? -side : side, w->vx = -w->vx / 2;
    }
}

/* How much wax there is at a point, 256 and more being in it. */
static int lamp_at(int x, int up)
{
    int v = up < LAMP_POOL * 2 ? 256 * LAMP_POOL / MAX(up, 1) * LAMP_POOL / MAX(up, 1) : 0;
    v = MIN(v, 600);
    for (int i = 0; i < WAXES; i++) {
        int dx = x - (wax[i].x >> 8), dy = -up - (wax[i].y >> 8), d = dx * dx + dy * dy, r = wax[i].r * wax[i].r;
        if (d < r * 6)
            v += r * 256 / (d + 24) - 40;
    }
    return v;
}

/* ---- the globe: 1/256 pixels from its middle ---- */
enum { GLOBE_R = 88, FLURRY = 230, GROUND = 46 };
static struct bit { int x, y, vx, vy; uint8_t z; bool lies; } bits[FLURRY];
static int globe_x, globe_y, globe_vx, globe_vy, globe_tx, globe_ty;    /* where it is held; 1/256 pixels from its place */
static int globe_swirl;                                                 /* the water goes round */
static bool globe_held;

static int ground_at(int x)                     /* pixels below the middle, for x in pixels: a low hill */
{
    return GROUND - 7 * cv_cos(ABS(x) * 3 / 4) / 4096;
}

static void globe_start(void)
{
    for (int i = 0; i < FLURRY; i++) {
        int x = cv_rand(140) - 70;
        bits[i] = (struct bit){ x * 256, ground_at(x) * 256, 0, 0, (uint8_t)cv_rand(3), true };
    }
}

static int globe_stir;                          /* how hard it was shaken just now, for the sound */
static void globe_step(void)
{
    int ox = globe_vx, oy = globe_vy;
    globe_vx += ((globe_held ? globe_tx : 0) - globe_x) / 5 - globe_vx * 2 / 5;
    globe_vy += ((globe_held ? globe_ty : 0) - globe_y) / 5 - globe_vy * 2 / 5;
    globe_x += globe_vx, globe_y += globe_vy;
    if (!globe_held && globe_y > 0)
        globe_y = 0, globe_vy = 0;
    int ax = globe_vx - ox, ay = globe_vy - oy, hard = ABS(ax) + ABS(ay);
    globe_stir = hard;
    globe_swirl += ax / 40;
    globe_swirl -= globe_swirl / 70;
    globe_swirl = MIN(MAX(globe_swirl, -160), 160);
    for (int i = 0; i < FLURRY; i++) {
        struct bit *b = &bits[i];
        if (b->lies) {
            if (hard < 380 || cv_rand(3000) > hard)
                continue;
            b->lies = false;
            b->vy = -cv_rand(700) - 200 - hard / 8, b->vx = cv_rand(900) - 450 - ax / 6;
        }
        if (hard > 200)
            b->vx += cv_rand(hard / 3 + 1) - hard / 6 - ax / 10, b->vy += cv_rand(hard / 3 + 1) - hard / 6 - ay / 14;
        int wx = -(b->y >> 8) * globe_swirl / 40 + cv_rand(41) - 20, wy = (b->x >> 8) * globe_swirl / 40 + 70 + b->z * 26;      /* the water, and its weight */
        b->vx += (wx - b->vx) / 14, b->vy += (wy - b->vy) / 14;
        b->x += b->vx, b->y += b->vy;
        int px = b->x >> 8, py = b->y >> 8, lim = GLOBE_R - 6, d = px * px + py * py;
        if (d > lim * lim) {                            /* the glass */
            int l = MAX(cv_sqrt(d), 1);
            b->x = b->x * lim / l, b->y = b->y * lim / l;
            b->vx /= 2, b->vy /= 2;
            if (b->y > 34 * 256 && hard < 380)          /* where the hill meets the glass */
                b->lies = true, b->vx = b->vy = 0;
        }
        if (b->y >= ground_at(b->x >> 8) * 256) {
            b->y = ground_at(b->x >> 8) * 256;
            if (hard < 380)
                b->lies = true, b->vx = b->vy = 0;
        }
    }
}

/* ---- the cradle: angles in 1/65536 of a radian, speeds the same a second ---- */
enum { BALLS = 5, STRING = 106, BALL_R = 13, SWING = 55000, OFTEN = 4 };
static struct ball { int a, v; } ball[BALLS];
static int ball_held = -1, ball_to;             /* which, and the angle it is held at */
static bool ball_forever;
static int ball_clack;                          /* the hardest knock in the last step */

static int rad_sin(int a)                       /* times 4096 */
{
    int u = (int)((int64_t)a * 10430 >> 16), i = u >> 8, f = u & 255;
    return cv_sin(i) + (cv_sin(i + 1) - cv_sin(i)) * f / 256;
}
static int rad_cos(int a) { return rad_sin(a + 102944); }

static bool ball_in_hand(int i) { return ball_held >= 0 && (ball_to < 0 ? i <= ball_held : i >= ball_held); }

static void cradle_step(void)                   /* a sixtieth of a second */
{
    ball_clack = 0;
    for (int s = 0; s < OFTEN; s++) {
        for (int i = 0; i < BALLS; i++) {
            if (ball_in_hand(i)) {
                ball[i].a += (ball_to - ball[i].a) / 6;
                ball[i].v = 0;
                continue;
            }
            ball[i].v -= (int)((int64_t)32 * rad_sin(ball[i].a) * 16 / (60 * OFTEN));
            if (!ball_forever)
                ball[i].v -= ball[i].v / 9000;
            ball[i].a += ball[i].v / (60 * OFTEN);
            if (ABS(ball[i].a) > 80000)
                ball[i].a = ball[i].a < 0 ? -80000 : 80000, ball[i].v = 0;
        }
        for (int pass = 0; pass < 2 * BALLS; pass++) {  /* equal balls: each hands its speed on */
            bool any = false;
            for (int k = 0; k < BALLS - 1; k++) {
                int i = pass & 1 ? BALLS - 2 - k : k;
                struct ball *l = &ball[i], *r = &ball[i + 1];
                if (l->a < r->a)
                    continue;
                bool hl = ball_in_hand(i), hr = ball_in_hand(i + 1);
                int mid = (l->a + r->a) / 2;
                if (hl != hr) {
                    any |= l->a - r->a > 2;
                    if (hl)
                        r->a = l->a, r->v = MAX(r->v, 0);
                    else
                        l->a = r->a, l->v = MIN(l->v, 0);
                    continue;
                }
                int by = l->v - r->v;
                if (l->a - r->a > 2)
                    l->a = mid, r->a = mid, any = true;
                if (by > 40) {
                    int lv = l->v, lose = ball_forever ? 0 : by / 300;
                    l->v = r->v + lose, r->v = lv - lose;
                    ball_clack = MAX(ball_clack, by);
                    any = true;
                }
            }
            if (!any)
                break;
        }
    }
}
