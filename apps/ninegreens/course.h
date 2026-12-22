#pragma once
/*
 * Nine Greens' course: nine holes, and how the ball rolls on them (0.82;
 * original code and design; docs/NATIVE.md). Whole numbers only, and
 * nothing of the Toolbox's, so tests/host/test_golf.c can play a round.
 *
 * Lengths are 1/65536 pixel, the clock 1/480 second.
 */
#include "apps/common/phys.h"

enum { GF_W = 800, GF_H = 500, GF_HZ = 480, GF_STEPS = GF_HZ / 60, GF_R = 6, GF_CUP = 10, GF_HOLES = 9 };
#define GF_PX(v) ((int32_t)((v) * 65536))
#define GF_SPEED(v) ((int32_t)((int64_t)(v) * 65536 / GF_HZ))                          /* pixels a second */
#define GF_PULL(v) ((int32_t)((int64_t)(v) * 65536 / ((int64_t)GF_HZ * GF_HZ)))         /* pixels a second, a second */

enum { GE_KNOCK = 1, GE_SPLASH, GE_PIPE, GE_IN, GE_BOING, GE_SAND, GE_SQUEAK };
static void gf_event(int e, int x, int y);

enum {
    F_END,
    F_SLOPE,            /* x, y, w, h: pushes by (a, b) pixels a second, a second */
    F_SAND, F_WATER,    /* an ellipse at x, y of radii w, h */
    F_PIPE,             /* from x, y to w, h, leaving at (a, b) pixels a second */
    F_MILL,             /* a windmill whose gap at x, y (w wide, h tall) a sail shuts; a: how fast */
    F_SLIDER,           /* a block w by h whose middle goes from x, y by (a, b) and back */
    F_BUMPER,           /* a round post at x, y of radius w that bounces hard */
    F_HOG,              /* a hedgehog out for a walk from x, y by (a, b) and back */
    F_HILL,             /* a round hill at x, y: flat within h, falling away to w, pushing by a */
};
struct gf_part { uint8_t kind; int16_t x, y, w, h, a, b; };
struct gf_hole {
    const char *name, *hint;
    int16_t par, tee[2], cup[2];
    int16_t edge[60];                   /* closed shapes, x y x y.. with -1 after each; -2 ends. The first is the green */
    int8_t greens;                      /* how many of the shapes are greens; the rest stand on them */
    struct gf_part part[9];
};

static const struct gf_hole gf_hole[GF_HOLES] = {
    { "Straight and Narrow", "Pull back from the ball, and let go. Off the side, perhaps?", 2, { 130, 250 }, { 670, 250 },
      { 80, 190, 720, 190, 720, 310, 80, 310, -1, 400, 214, 430, 250, 400, 286, 370, 250, -1, -2 }, 1, { { 0 } } },
    { "Round the Bend", "The corner is there to be used.", 2, { 160, 120 }, { 660, 380 },
      { 80, 70, 240, 70, 240, 310, 720, 310, 720, 440, 160, 440, 80, 360, -1, -2 }, 1, { { 0 } } },
    { "The Windmill", "Wait for the sails.", 3, { 120, 250 }, { 680, 250 },
      { 60, 170, 740, 170, 740, 330, 60, 330, -1, 380, 172, 430, 172, 430, 230, 380, 230, -1, 380, 270, 430, 270, 430, 328, 380, 328, -1, -2 }, 1,
      { { F_MILL, 405, 250, 50, 40, 60, 0 } } },
    { "The Duck Pond", "The duck is not to be disturbed.", 3, { 140, 250 }, { 660, 250 },
      { 80, 70, 720, 70, 720, 430, 80, 430, -1, -2 }, 1, { { F_WATER, 400, 250, 170, 96, 0, 0 }, { F_SAND, 560, 110, 60, 28, 0, 0 } } },
    { "Up and Over", "Hard enough for the hill, soft enough for the sand.", 3, { 120, 250 }, { 690, 250 },
      { 60, 180, 740, 180, 740, 320, 60, 320, -1, -2 }, 1,
      { { F_SLOPE, 270, 180, 110, 140, -420, 0 }, { F_SLOPE, 400, 180, 110, 140, 420, 0 }, { F_SAND, 600, 212, 34, 24, 0, 0 }, { F_SAND, 600, 290, 34, 22, 0, 0 } } },
    { "Down the Pipes", "One of the three knows the way.", 3, { 110, 250 }, { 690, 160 },
      { 60, 110, 340, 110, 340, 390, 60, 390, -1, 440, 110, 740, 110, 740, 390, 440, 390, -1, 200, 200, 216, 200, 216, 300, 200, 300, -1, 560, 112, 576, 112, 576, 250, 560, 250, -1, -2 }, 2,
      { { F_PIPE, 306, 146, 480, 150, 0, 260 }, { F_PIPE, 306, 250, 480, 250, 120, 0 }, { F_PIPE, 306, 354, 640, 350, 70, -300 }, { F_SAND, 500, 340, 40, 34, 0, 0 } } },
    { "Dodgems", "They do not look where they are going.", 3, { 110, 250 }, { 690, 250 },
      { 60, 110, 740, 110, 740, 390, 60, 390, -1, -2 }, 1,
      { { F_SLIDER, 240, 160, 30, 74, 0, 180 }, { F_SLIDER, 400, 340, 30, 74, 0, -180 }, { F_SLIDER, 560, 160, 30, 74, 0, 180 },
        { F_BUMPER, 320, 250, 16, 0, 0, 0 }, { F_BUMPER, 480, 180, 16, 0, 0, 0 }, { F_BUMPER, 480, 320, 16, 0, 0, 0 } } },
    { "Hedgehog Crossing", "Bramble has the right of way.", 4, { 110, 120 }, { 110, 380 },
      { 60, 60, 680, 60, 740, 120, 740, 380, 680, 440, 60, 440, 60, 320, 620, 320, 620, 180, 60, 180, -1, -2 }, 1,
      { { F_HOG, 380, 84, 0, 0, 0, 72 }, { F_HOG, 300, 416, 0, 0, 0, -72 }, { F_SAND, 200, 350, 34, 18, 0, 0 } } },
    { "The Volcano", "Up the side, and into the top.", 4, { 120, 250 }, { 500, 250 },
      { 60, 60, 740, 60, 740, 440, 60, 440, -1, -2 }, 1, { { F_HILL, 500, 250, 160, 26, 300, 0 }, { F_BUMPER, 270, 150, 16, 0, 0, 0 }, { F_BUMPER, 270, 350, 16, 0, 0, 0 } } },
};

struct gf_ball { int32_t x, y, vx, vy; };
enum { GF_ROLLING, GF_STILL, GF_IN, GF_WET };
static struct gf_ball gf_ball, gf_from; /* and where it was struck from */
static const struct gf_hole *gf_at = &gf_hole[0];
static uint32_t gf_t;                   /* steps since the hole began: the moving parts go by it */
static int gf_state = GF_STILL, gf_strokes, gf_piped;
static struct gf_seg { int16_t x0, y0, x1, y1; } gf_seg[60];
static int gf_nseg;

static void gf_begin(int hole)
{
    gf_at = &gf_hole[hole];
    gf_nseg = 0;
    for (const int16_t *p = gf_at->edge; *p != -2;) {
        const int16_t *first = p;
        while (p[2] != -1) {
            gf_seg[gf_nseg++] = (struct gf_seg){ p[0], p[1], p[2], p[3] };
            p += 2;
        }
        gf_seg[gf_nseg++] = (struct gf_seg){ p[0], p[1], first[0], first[1] };
        p += 3;
    }
    gf_ball = (struct gf_ball){ GF_PX(gf_at->tee[0]), GF_PX(gf_at->tee[1]), 0, 0 };
    gf_from = gf_ball;
    gf_state = GF_STILL;
    gf_strokes = 0;
    gf_piped = 0;
}

/* How far a part that comes and goes is along its way at time t: 0 to 16384. */
static int gf_along(const struct gf_part *f, uint32_t t)
{
    int period = f->kind == F_HOG ? 7 * GF_HZ : 3 * GF_HZ;
    int p = (int)((t + (uint32_t)f->x * 7) % (uint32_t)period) * 2;
    p = p < period ? p : 2 * period - p;
    int64_t u = (int64_t)p * 16384 / period;
    return (int)(u * u / 16384 * (3 * 16384 - 2 * u) / 16384 / 1);      /* gently at the ends */
}
static void gf_where(const struct gf_part *f, uint32_t t, int32_t *x, int32_t *y)       /* 1/65536 px */
{
    int k = gf_along(f, t);
    *x = GF_PX(f->x) + f->a * k * 4;
    *y = GF_PX(f->y) + f->b * k * 4;
}
static int gf_sails(const struct gf_part *f, uint32_t t) { return (int)((uint64_t)t * (uint32_t)f->a * 65536 / 360 / GF_HZ & 65535); }
static bool gf_shut(const struct gf_part *f, uint32_t t)        /* one of four sails is over the gap */
{
    int a = gf_sails(f, t) & 16383;
    return a < 3200 || a > 16383 - 3200;
}

/* Off a surface whose nearest point is (px, py) and which moves at (sx, sy). */
static bool gf_off(int32_t px, int32_t py, int32_t r, int give, int32_t sx, int32_t sy)
{
    struct gf_ball *b = &gf_ball;
    int64_t dx = (b->x - px) >> 8, dy = (b->y - py) >> 8, d2 = dx * dx + dy * dy, reach = (GF_PX(GF_R) + r) >> 8;
    if (d2 >= reach * reach || !d2)
        return false;
    int64_t d = ph_root(d2);
    if (!d)
        return false;
    int32_t nx = (int32_t)(dx * 16384 / d), ny = (int32_t)(dy * 16384 / d);
    b->x += (int32_t)((reach - d) * nx / 64);
    b->y += (int32_t)((reach - d) * ny / 64);
    int32_t vn = (int32_t)(((int64_t)(b->vx - sx) * nx + (int64_t)(b->vy - sy) * ny) / 16384);
    if (vn >= 0)
        return false;
    int32_t j = (int32_t)(-(int64_t)vn * (256 + give) / 256);
    b->vx += (int32_t)((int64_t)nx * j / 16384);
    b->vy += (int32_t)((int64_t)ny * j / 16384);
    return -vn > GF_SPEED(20);
}
static bool gf_wall(int x0, int y0, int x1, int y1)     /* whole pixels */
{
    int32_t bx = gf_ball.x >> 16, by = gf_ball.y >> 16;
    if (bx < (x0 < x1 ? x0 : x1) - 12 || bx > (x0 > x1 ? x0 : x1) + 12 || by < (y0 < y1 ? y0 : y1) - 12 || by > (y0 > y1 ? y0 : y1) + 12)
        return false;
    int64_t dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    int64_t t = l2 ? (dx * (gf_ball.x - GF_PX(x0)) + dy * (gf_ball.y - GF_PX(y0))) / l2 : 0;    /* 65536: the far end */
    t = t < 0 ? 0 : t > 65536 ? 65536 : t;
    return gf_off(GF_PX(x0) + (int32_t)(dx * t), GF_PX(y0) + (int32_t)(dy * t), GF_PX(1), 190, 0, 0);
}
static bool gf_within(const struct gf_part *f)          /* an ellipse */
{
    int64_t ux = ((gf_ball.x >> 8) - f->x * 256) * 64 / f->w, uy = ((gf_ball.y >> 8) - f->y * 256) * 64 / f->h;
    return ux * ux + uy * uy < 16384ll * 16384;
}
static bool gf_on(const struct gf_part *f)              /* a rectangle */
{
    return gf_ball.x >= GF_PX(f->x) && gf_ball.x < GF_PX(f->x + f->w) && gf_ball.y >= GF_PX(f->y) && gf_ball.y < GF_PX(f->y + f->h);
}

static void gf_strike(int32_t vx, int32_t vy)
{
    gf_from = gf_ball;
    gf_ball.vx = vx;
    gf_ball.vy = vy;
    gf_state = GF_ROLLING;
    gf_strokes++;
}

static void gf_step(void)
{
    struct gf_ball *b = &gf_ball;
    gf_t++;
    bool rolling = gf_state == GF_ROLLING;
    int32_t px = 0, py = 0;
    int drag = 150, bx = b->x >> 16, by = b->y >> 16;
    bool knocked = false;
    if (rolling) {
        b->x += b->vx;
        b->y += b->vy;
        for (int i = 0; i < gf_nseg; i++)
            knocked |= gf_wall(gf_seg[i].x0, gf_seg[i].y0, gf_seg[i].x1, gf_seg[i].y1);
    }
    if (gf_piped)
        gf_piped--;
    for (const struct gf_part *f = gf_at->part; f < gf_at->part + 9 && f->kind; f++) {
        int32_t x, y, x2, y2;
        switch (f->kind) {
        case F_SLOPE:
            if (gf_on(f))
                px += f->a, py += f->b;
            break;
        case F_SAND:
            if (rolling && gf_within(f)) {
                drag = 900;
                if (ph_root((int64_t)b->vx * b->vx + (int64_t)b->vy * b->vy) > GF_SPEED(150) && gf_t % 48 == 0)
                    gf_event(GE_SAND, bx, by);
            }
            break;
        case F_WATER:
            if (rolling && gf_within(f)) {
                gf_event(GE_SPLASH, bx, by);
                gf_state = GF_WET;
                return;
            }
            break;
        case F_PIPE:
            if (rolling && !gf_piped) {
                int64_t ux = (b->x - GF_PX(f->x)) >> 8, uy = (b->y - GF_PX(f->y)) >> 8;
                if (ux * ux + uy * uy < (13 * 256) * (13 * 256)) {
                    b->x = GF_PX(f->w);
                    b->y = GF_PX(f->h);
                    b->vx = GF_SPEED(f->a);
                    b->vy = GF_SPEED(f->b);
                    gf_piped = GF_HZ / 2;
                    gf_event(GE_PIPE, f->x, f->y);
                    return;
                }
            }
            break;
        case F_MILL:
            if (rolling && gf_shut(f, gf_t)) {
                int l = f->x - 4, r = f->x + 4, t = f->y - f->h / 2, m = f->y + f->h / 2;
                knocked |= gf_wall(l, t, l, m);
                knocked |= gf_wall(r, t, r, m);
            }
            break;
        case F_SLIDER: {
            gf_where(f, gf_t, &x, &y);
            gf_where(f, gf_t + 1, &x2, &y2);
            int32_t nx = b->x, ny = b->y, hw = GF_PX(f->w) / 2, hh = GF_PX(f->h) / 2;   /* the nearest point of the block */
            nx = nx < x - hw ? x - hw : nx > x + hw ? x + hw : nx;
            ny = ny < y - hh ? y - hh : ny > y + hh ? y + hh : ny;
            if (nx == b->x && ny == b->y)               /* run over: out at the nearer side */
                b->x = b->x < x ? (nx = x - hw) - 1000 : (nx = x + hw) + 1000;
            int32_t vx = b->vx, vy = b->vy;
            if (gf_off(nx, ny, 0, 190, x2 - x, y2 - y)) {
                knocked = true;
                gf_event(GE_KNOCK, bx, by);
            }
            if (!rolling && gf_state == GF_STILL && (vx != b->vx || vy != b->vy))
                gf_state = GF_ROLLING;          /* it was pushed */
            break;
        }
        case F_BUMPER:
            if (rolling && gf_off(GF_PX(f->x), GF_PX(f->y), GF_PX(f->w), 300, 0, 0))
                gf_event(GE_BOING, f->x, f->y);
            break;
        case F_HOG:
            gf_where(f, gf_t, &x, &y);
            gf_where(f, gf_t + 1, &x2, &y2);
            {
                int32_t vx = b->vx, vy = b->vy;
                if (gf_off(x, y, GF_PX(13), 120, x2 - x, y2 - y))
                    gf_event(GE_SQUEAK, bx, by);
                if (gf_state == GF_STILL && (vx != b->vx || vy != b->vy))
                    gf_state = GF_ROLLING;
            }
            break;
        case F_HILL: {
            int64_t ux = (b->x - GF_PX(f->x)) >> 8, uy = (b->y - GF_PX(f->y)) >> 8, d = ph_root(ux * ux + uy * uy);
            if (d > f->h * 256 && d < f->w * 256) {
                px += (int32_t)(ux * f->a / d);
                py += (int32_t)(uy * f->a / d);
            }
            break;
        }
        }
    }
    if (gf_state != GF_ROLLING)
        return;
    if (knocked)
        gf_event(GE_KNOCK, bx, by);
    int32_t v = ph_root((int64_t)b->vx * b->vx + (int64_t)b->vy * b->vy);
    int64_t cx = (GF_PX(gf_at->cup[0]) - b->x) >> 8, cy = (GF_PX(gf_at->cup[1]) - b->y) >> 8, cd = ph_root(cx * cx + cy * cy);
    if (cd < GF_CUP * 256) {
        if (cd < 6 * 256 && v < GF_SPEED(380)) {
            b->x = GF_PX(gf_at->cup[0]);
            b->y = GF_PX(gf_at->cup[1]);
            b->vx = b->vy = 0;
            gf_state = GF_IN;
            gf_event(GE_IN, bx, by);
            return;
        }
        if (cd) {                               /* round the rim, falling in */
            px += (int32_t)(cx * 1500 / cd);
            py += (int32_t)(cy * 1500 / cd);
        }
    }
    b->vx += GF_PULL(px);
    b->vy += GF_PULL(py);
    int32_t slow = GF_PULL(drag);
    bool flat = px * px + py * py < drag * drag;
    if (v <= slow || (flat && v < GF_SPEED(5))) {
        if (flat) {
            b->vx = b->vy = 0;
            gf_state = GF_STILL;
        }
    } else {
        b->vx -= (int32_t)((int64_t)b->vx * slow / v);
        b->vy -= (int32_t)((int64_t)b->vy * slow / v);
    }
}
static void gf_replace(void)            /* after the water: where it was struck from, a stroke more */
{
    gf_ball = gf_from;
    gf_ball.vx = gf_ball.vy = 0;
    gf_state = GF_STILL;
    gf_strokes++;
}
