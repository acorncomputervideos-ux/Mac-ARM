#pragma once
/*
 * Night Fair's table: the ball, what it hits, and the rules (0.82;
 * original code and design; docs/NATIVE.md). Whole numbers only, and
 * nothing of the Toolbox's, so tests/host/test_pinball.c can play it.
 *
 * Lengths are 1/65536 pixel and the clock is 1/960 second, short enough
 * that the ball never moves far against its own size.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/common/phys.h"

enum { TB_W = 440, TB_H = 690, TB_HZ = 960, TB_STEPS = TB_HZ / 60, TB_R = 9, TB_BALLS = 3 };
#define TB_PX(v) ((int32_t)((v) * 65536))
#define TB_SPEED(v) ((int32_t)((v) * 4096 / 60))        /* pixels a second to units a step */

enum { S_FLIP = 1, S_BUMPER, S_SLING, S_TARGET, S_LANE, S_SPIN, S_LAUNCH, S_DRAIN, S_SAUCER, S_BANK, S_JACKPOT, S_BELL, S_TILT, S_KICK };
static void tb_sound(int id);           /* the program's */
static void tb_say(const char *s);      /* words for the display */

enum { K_WALL, K_RUBBER, K_SLING, K_GATE, K_TARGET, K_BELL };
struct tb_seg { int16_t x0, y0, x1, y1; uint8_t kind, n; };
struct tb_ball { int32_t x, y, vx, vy; bool live, lane; int still; };
struct tb_flip { int16_t x, y; int32_t a, w; bool held; };

static const struct tb_seg tb_walls[] = {
    { 20, 180, 20, 690, K_WALL, 0 }, { 420, 180, 420, 655, K_WALL, 0 }, { 390, 150, 390, 690, K_WALL, 0 }, { 390, 655, 420, 655, K_WALL, 0 },
    { 390, 150, 420, 128, K_GATE, 0 },
    /* the ways down to the flippers, and the kickers beside them */
    { 54, 468, 54, 545, K_RUBBER, 0 }, { 54, 545, 138, 589, K_WALL, 0 }, { 356, 468, 356, 545, K_RUBBER, 0 }, { 356, 545, 272, 589, K_WALL, 0 },
    { 88, 455, 128, 545, K_SLING, 0 }, { 88, 455, 88, 519, K_RUBBER, 0 }, { 88, 519, 128, 545, K_WALL, 0 },
    { 322, 455, 282, 545, K_SLING, 1 }, { 322, 455, 322, 519, K_RUBBER, 0 }, { 322, 519, 282, 545, K_WALL, 0 },
    /* the lanes at the top */
    { 152, 84, 152, 112, K_RUBBER, 0 }, { 188, 78, 188, 108, K_RUBBER, 0 }, { 224, 78, 224, 108, K_RUBBER, 0 }, { 260, 84, 260, 112, K_RUBBER, 0 },
    /* the way round the right, and the big wheel's cup beside it */
    { 350, 222, 350, 330, K_WALL, 0 }, { 306, 282, 350, 270, K_WALL, 0 },
    { 28, 292, 28, 320, K_TARGET, 0 }, { 28, 326, 28, 354, K_TARGET, 1 }, { 28, 360, 28, 388, K_TARGET, 2 }, { 28, 394, 28, 422, K_TARGET, 3 },
    { 383, 378, 383, 412, K_BELL, 0 }, { 390, 372, 383, 378, K_WALL, 0 }, { 390, 418, 383, 412, K_WALL, 0 },
};
enum { TB_NWALLS = sizeof tb_walls / sizeof tb_walls[0], TB_NARCH = 28, TB_CUPX = 328, TB_CUPY = 302 };
static struct tb_seg tb_seg[TB_NWALLS + TB_NARCH];
static const struct { int16_t x, y, r; } tb_bumper[3] = { { 142, 208, 21 }, { 238, 200, 21 }, { 190, 278, 21 } };

/* the state of the game */
static struct tb_ball tb_ball[TB_BALLS];
static struct tb_flip tb_flip[2] = { { 134, 595, 0, 0, false }, { 276, 595, 0, 0, false } };
static uint32_t tb_score, tb_steps_run;
static int tb_ballno, tb_mult, tb_bonus, tb_extra;      /* tb_ballno: 1 to 3; 0: no game */
static bool tb_lane[3], tb_target[4], tb_wheel_lit, tb_multi, tb_tilt;
static int tb_skill;                    /* the lane that pays more straight from the plunger; -1: none */
static int tb_bump[3], tb_sling[2], tb_spin, tb_bell, tb_bell_high, tb_flash;    /* counting down, for the lights */
static int tb_spin_left, tb_cup, tb_cup_wait, tb_save, tb_banks, tb_frenzy, tb_queue, tb_queue_at, tb_end_at, tb_warn;
static bool tb_extra_given;
static uint32_t tb_seed = 77777;

static int tb_rand(int n)
{
    tb_seed ^= tb_seed << 13;
    tb_seed ^= tb_seed >> 17;
    tb_seed ^= tb_seed << 5;
    return (int)(tb_seed % (uint32_t)n);
}

static int32_t tb_speed_of(const struct tb_ball *b) { return ph_root((int64_t)b->vx * b->vx + (int64_t)b->vy * b->vy); }
static void tb_add(int points)
{
    if (!tb_tilt)
        tb_score += (uint32_t)points;
}

static void tb_place(struct tb_ball *b)         /* on the plunger */
{
    *b = (struct tb_ball){ TB_PX(405), TB_PX(645), 0, 0, true, true, 0 };
}
static void tb_new_ball(void)
{
    for (int i = 0; i < TB_BALLS; i++)
        tb_ball[i].live = false;
    tb_place(&tb_ball[0]);
    tb_mult = 1;
    tb_bonus = 0;
    tb_multi = tb_tilt = tb_extra_given = false;
    tb_cup = tb_queue = tb_frenzy = tb_warn = tb_end_at = 0;
    for (int i = 0; i < 3; i++)
        tb_lane[i] = false;
    tb_skill = tb_rand(3);
    tb_save = 10 * TB_HZ;                       /* a ball lost soon comes back once */
}
static void tb_new_game(void)
{
    tb_score = 0;
    tb_ballno = 1;
    tb_extra = tb_banks = 0;
    tb_wheel_lit = false;
    for (int i = 0; i < 4; i++)
        tb_target[i] = false;
    tb_new_ball();
}
static void tb_setup(void)
{
    int n = 0;
    for (int i = 0; i < TB_NWALLS; i++)
        tb_seg[n++] = tb_walls[i];
    int px = 20, py = 180;                      /* the arch over the top */
    for (int i = 1; i <= TB_NARCH; i++) {
        int a = 32768 + 32768 * i / TB_NARCH;
        int x = 220 + (200 * ph_cos(a) + 8192) / 16384, y = 180 + (int)((158 * (int64_t)ph_sin(a)) / 16384);
        tb_seg[n++] = (struct tb_seg){ (int16_t)px, (int16_t)py, (int16_t)x, (int16_t)y, K_WALL, 0 };
        px = x;
        py = y;
    }
    for (int i = 0; i < 2; i++)
        tb_flip[i].a = 5000;
    tb_ballno = 0;
}
static int tb_live(void)
{
    int n = 0;
    for (int i = 0; i < TB_BALLS; i++)
        n += tb_ball[i].live;
    return n + tb_queue;
}

/* ---- the player ---- */
static void tb_flipper(int side, bool down)
{
    if (down == tb_flip[side].held)
        return;
    tb_flip[side].held = down;
    if (!down || tb_tilt || !tb_ballno)
        return;
    tb_sound(S_FLIP);
    bool t = tb_lane[side ? 2 : 0];             /* the lanes' lights step along with the flippers */
    if (side) {
        tb_lane[2] = tb_lane[1];
        tb_lane[1] = tb_lane[0];
        tb_lane[0] = t;
    } else {
        tb_lane[0] = tb_lane[1];
        tb_lane[1] = tb_lane[2];
        tb_lane[2] = t;
    }
}
static bool tb_launch(int power)                /* 0 to 100 */
{
    bool any = false;
    for (int i = 0; i < TB_BALLS; i++)
        if (tb_ball[i].live && tb_ball[i].lane && tb_ball[i].y > TB_PX(560)) {
            tb_ball[i].vy = -TB_SPEED(500 + power * 10 + tb_rand(20));
            any = true;
        }
    if (any)
        tb_sound(S_LAUNCH);
    return any;
}
static void tb_nudge(int dir)                   /* -1 from the left.., 0 up, 1 */
{
    if (tb_tilt || !tb_ballno)
        return;
    tb_warn += 2 * TB_HZ;
    if (tb_warn > 5 * TB_HZ) {
        tb_tilt = true;
        tb_flip[0].held = tb_flip[1].held = false;
        tb_sound(S_TILT);
        tb_say("TILT");
        return;
    }
    if (tb_warn > 3 * TB_HZ)
        tb_say("CAREFUL!");
    for (int i = 0; i < TB_BALLS; i++)
        if (tb_ball[i].live && !tb_ball[i].lane) {
            tb_ball[i].vx += dir * TB_SPEED(110);
            tb_ball[i].vy -= TB_SPEED(dir ? 40 : 120);
        }
}

/* ---- the rules ---- */
static void tb_check_lanes(int n, bool skill)
{
    tb_add(500 * tb_mult);
    tb_bonus += 2;
    tb_sound(S_LANE);
    if (skill) {
        tb_add(7500);
        tb_say("SKILL SHOT  7,500");
        tb_sound(S_BANK);
    }
    tb_lane[n] = true;
    if (tb_lane[0] && tb_lane[1] && tb_lane[2]) {
        tb_lane[0] = tb_lane[1] = tb_lane[2] = false;
        tb_add(2000);
        tb_flash = TB_HZ;
        if (tb_mult < 5) {
            static const char *const m[] = { "BONUS x2", "BONUS x3", "BONUS x4", "BONUS x5" };
            tb_say(m[tb_mult++ - 1]);
        }
        tb_sound(S_BANK);
    }
}
static void tb_hit_target(int n)
{
    if (tb_target[n])
        return;
    tb_target[n] = true;
    tb_add(500);
    tb_bonus += 3;
    tb_sound(S_TARGET);
    if (tb_target[0] && tb_target[1] && tb_target[2] && tb_target[3]) {
        for (int i = 0; i < 4; i++)
            tb_target[i] = false;
        tb_banks++;
        tb_wheel_lit = true;
        tb_add(5000);
        tb_flash = TB_HZ;
        tb_sound(S_BANK);
        tb_say("THE BIG WHEEL IS LIT");
    }
}
static void tb_ride(void)                       /* a ball has settled in the big wheel's cup */
{
    static const struct { int points; const char *say; } prize[] = {
        { 3000, "TOFFEE APPLE  3,000" }, { 5000, "COCONUT  5,000" }, { 8000, "GOLDFISH BOWL  8,000" }, { 12000, "GIANT TEDDY  12,000" },
    };
    if (tb_multi) {
        tb_add(25000);
        tb_say("JACKPOT  25,000");
        tb_sound(S_JACKPOT);
        tb_flash = 2 * TB_HZ;
    } else if (tb_wheel_lit) {
        tb_wheel_lit = false;
        tb_multi = true;
        tb_queue = 1;
        tb_queue_at = 2 * TB_HZ;
        tb_save = 14 * TB_HZ;
        tb_add(5000);
        tb_say("ALL ABOARD!  TWO BALLS");
        tb_sound(S_JACKPOT);
        tb_flash = 2 * TB_HZ;
    } else if (!tb_extra_given && tb_rand(9) == 0) {
        tb_extra_given = true;
        tb_extra++;
        tb_say("EXTRA BALL!");
        tb_sound(S_JACKPOT);
    } else if (tb_rand(4) == 0) {
        tb_frenzy = 20 * TB_HZ;
        tb_say("DODGEMS: BUMPERS x5");
        tb_sound(S_BANK);
    } else {
        int k = tb_rand(4);
        tb_add(prize[k].points);
        tb_say(prize[k].say);
        tb_sound(S_SAUCER);
    }
    tb_bonus += 5;
}
static void tb_lost(struct tb_ball *b)
{
    b->live = false;
    if (tb_save > 0 && !tb_tilt) {
        tb_queue++;                             /* once for each time it is lit */
        tb_queue_at = TB_HZ;
        if (!tb_multi)
            tb_save = 0;
        tb_say("HAVE ANOTHER GO");
        return;
    }
    if (tb_live() == 1)
        tb_multi = false;
    if (tb_live())
        return;
    tb_sound(S_DRAIN);
    tb_add(tb_bonus * 100 * tb_mult);
    tb_end_at = 2 * TB_HZ + TB_HZ / 2;
}
static void tb_ball_over(void)                  /* the bonus has been shown */
{
    if (tb_extra) {
        tb_extra--;
        tb_new_ball();
        tb_say("SHOOT AGAIN");
    } else if (tb_ballno < 3) {
        tb_ballno++;
        tb_new_ball();
        tb_say(tb_ballno == 3 ? "LAST BALL" : "BALL TWO");
    } else {
        tb_ballno = 0;
        tb_say("THE FAIR IS CLOSED");
    }
}

/* ---- the physics ---- */
/* Bounce off a surface with unit normal n (1/16384), moving at (sx, sy), `gap` within it.
 * give: 256 is a perfect bounce. Returns the speed it was struck with. */
static int32_t tb_bounce(struct tb_ball *b, int32_t nx, int32_t ny, int32_t gap, int give, int32_t sx, int32_t sy)
{
    b->x += (int32_t)((int64_t)nx * gap >> 14);
    b->y += (int32_t)((int64_t)ny * gap >> 14);
    int32_t vn = (int32_t)(((int64_t)(b->vx - sx) * nx + (int64_t)(b->vy - sy) * ny) >> 14);
    if (vn >= 0)
        return 0;
    if (vn > -TB_SPEED(25))
        give = 0;                               /* it comes to rest */
    int32_t j = (int32_t)(-(int64_t)vn * (256 + give) >> 8);
    b->vx += (int32_t)((int64_t)nx * j >> 14);
    b->vy += (int32_t)((int64_t)ny * j >> 14);
    return -vn;
}
static void tb_kick(struct tb_ball *b, int32_t nx, int32_t ny, int32_t speed)   /* away at no less than this */
{
    int32_t vn = (int32_t)(((int64_t)b->vx * nx + (int64_t)b->vy * ny) >> 14);
    if (vn < speed) {
        b->vx += (int32_t)((int64_t)nx * (speed - vn) >> 14);
        b->vy += (int32_t)((int64_t)ny * (speed - vn) >> 14);
    }
}
/* Is the ball within r of the line? Then the normal and how deep. */
static bool tb_near(const struct tb_ball *b, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t r, int32_t r1,
                    int32_t *nx, int32_t *ny, int32_t *gap, int32_t *cx, int32_t *cy)   /* all 1/65536 px */
{
    int64_t dx = (x1 - x0) >> 8, dy = (y1 - y0) >> 8, px = (b->x - x0) >> 8, py = (b->y - y0) >> 8;
    int64_t l2 = dx * dx + dy * dy, t = dx * px + dy * py;
    t = t <= 0 || !l2 ? 0 : t >= l2 ? 4096 : t * 4096 / l2;
    int64_t qx = px - (dx * t >> 12), qy = py - (dy * t >> 12), d2 = qx * qx + qy * qy;
    int64_t reach = (TB_PX(TB_R) + r + (r1 - r) * t / 4096) >> 8;
    if (d2 >= reach * reach || !d2)
        return false;
    int64_t d = ph_root(d2);
    if (!d)
        return false;
    *nx = (int32_t)(qx * 16384 / d);
    *ny = (int32_t)(qy * 16384 / d);
    *gap = (int32_t)((reach - d) * 256);
    *cx = (int32_t)((dx * t >> 12) * 256);
    *cy = (int32_t)((dy * t >> 12) * 256);
    return true;
}

static void tb_ball_step(struct tb_ball *b)
{
    int32_t nx, ny, gap, cx, cy;
    int32_t was_y = b->y;
    b->vy += 40;                                /* the slope: about 560 pixels a second, a second */
    b->vx -= b->vx / 8192;
    b->vy -= b->vy / 8192;
    int32_t top = TB_SPEED(1700);
    b->vx = b->vx > top ? top : b->vx < -top ? -top : b->vx;
    b->vy = b->vy > top ? top : b->vy < -top ? -top : b->vy;
    b->x += b->vx;
    b->y += b->vy;
    int bx = b->x >> 16, by = b->y >> 16;
    if (b->lane && by < 125)
        b->lane = false;
    /* walls */
    for (int i = 0; i < TB_NWALLS + TB_NARCH; i++) {
        const struct tb_seg *s = &tb_seg[i];
        int lo = s->x0 < s->x1 ? s->x0 : s->x1, hi = s->x0 + s->x1 - lo, lt = s->y0 < s->y1 ? s->y0 : s->y1, lb = s->y0 + s->y1 - lt;
        if (bx < lo - 14 || bx > hi + 14 || by < lt - 14 || by > lb + 14)
            continue;
        if (s->kind == K_TARGET && tb_target[s->n])
            continue;
        if (!tb_near(b, TB_PX(s->x0), TB_PX(s->y0), TB_PX(s->x1), TB_PX(s->y1), TB_PX(2), TB_PX(2), &nx, &ny, &gap, &cx, &cy))
            continue;
        if (s->kind == K_GATE && (b->lane || b->vy < 0 || ny > 0))      /* it opens for a ball on its way up */
            continue;
        int32_t v = tb_bounce(b, nx, ny, gap, s->kind == K_RUBBER ? 150 : s->kind == K_WALL ? 90 : 110, 0, 0);
        if (s->kind == K_SLING && v > TB_SPEED(70) && (s->n ? nx < 0 : nx > 0) && !tb_tilt) {
            tb_kick(b, nx, ny, TB_SPEED(430 + tb_rand(60)));
            tb_sling[s->n] = TB_HZ / 8;
            tb_add(10);
            tb_sound(S_SLING);
        } else if (s->kind == K_TARGET && v > TB_SPEED(20)) {
            tb_hit_target(s->n);
        } else if (s->kind == K_BELL && v > TB_SPEED(60) && !tb_tilt && !tb_bell) {
            int h = v / TB_SPEED(9);            /* the high striker: the harder the better */
            h = h > 100 ? 100 : h;
            tb_bell = TB_HZ;
            tb_bell_high = h;
            tb_add(h / 10 * 500);
            tb_bonus++;
            tb_sound(h >= 90 ? S_JACKPOT : S_BELL);
            if (h >= 90) {
                tb_add(5000);
                tb_say("RANG THE BELL  10,000");
            }
        }
    }
    for (int i = 0; i < 3; i++) {
        int32_t x = TB_PX(tb_bumper[i].x), y = TB_PX(tb_bumper[i].y);
        if (!tb_near(b, x, y, x, y, TB_PX(tb_bumper[i].r), TB_PX(tb_bumper[i].r), &nx, &ny, &gap, &cx, &cy))
            continue;
        if (tb_bounce(b, nx, ny, gap, 160, 0, 0) > TB_SPEED(12) && !tb_tilt) {
            tb_kick(b, nx, ny, TB_SPEED(400 + tb_rand(90)));
            tb_bump[i] = TB_HZ / 6;
            tb_add(tb_frenzy ? 500 : 100);
            tb_bonus += tb_rand(3) == 0;
            tb_sound(S_BUMPER);
        }
    }
    for (int i = 0; i < 2; i++) {
        struct tb_flip *f = &tb_flip[i];
        int32_t c = ph_cos(f->a) * (i ? -1 : 1), s = ph_sin(f->a), len = 54;
        int32_t x0 = TB_PX(f->x), y0 = TB_PX(f->y), x1 = x0 + c * len * 4, y1 = y0 + s * len * 4;
        if (!tb_near(b, x0, y0, x1, y1, TB_PX(9), TB_PX(5), &nx, &ny, &gap, &cx, &cy))
            continue;
        /* the surface moves with the flipper: radius times the angle it turns in a step */
        int32_t w = i ? -f->w : f->w;
        cx += (int32_t)(-(int64_t)nx * TB_PX(7) >> 14) * -1;
        cy += (int32_t)(-(int64_t)ny * TB_PX(7) >> 14) * -1;
        int32_t sx = (int32_t)(-(int64_t)cy * w * 6434 >> 26), sy = (int32_t)((int64_t)cx * w * 6434 >> 26);
        tb_bounce(b, nx, ny, gap, 70, sx, sy);
    }
    /* what it rolls over */
    bx = b->x >> 16;
    by = b->y >> 16;
    int py = was_y >> 16;
    if ((py < 96) != (by < 96) && bx > 152 && bx < 260) {
        int n = (bx - 152) / 36;
        if (b->vy > 0) {
            tb_check_lanes(n > 2 ? 2 : n, n == tb_skill);
            tb_skill = -1;
        }
    }
    if ((py < 270) != (by < 270) && bx > 350 && bx < 390) {
        int32_t v = b->vy < 0 ? -b->vy : b->vy;
        tb_spin_left = 1 + v / TB_SPEED(90);
    }
    if (by > 250 && tb_skill >= 0 && !b->lane)
        tb_skill = -1;
    int64_t ux = (b->x - TB_PX(TB_CUPX)) >> 8, uy = (b->y - TB_PX(TB_CUPY)) >> 8;
    if (!tb_cup && !tb_cup_wait && !tb_tilt && ux * ux + uy * uy < (11 * 256) * (11 * 256) && tb_speed_of(b) < TB_SPEED(1000)) {
        b->x = TB_PX(TB_CUPX);
        b->y = TB_PX(TB_CUPY);
        b->vx = b->vy = 0;
        tb_cup = TB_HZ + TB_HZ / 2;
        b->still = -1;                          /* held */
        tb_ride();
        return;
    }
    if (b->y > TB_PX(TB_H + 12)) {
        tb_lost(b);
        return;
    }
    if (b->lane) {
        b->still = 0;
    } else if (tb_speed_of(b) < TB_SPEED(14)) {
        if (++b->still > (tb_flip[0].held || tb_flip[1].held ? 12 : 3) * TB_HZ) {           /* it has found somewhere to rest: shake it out */
            b->still = 0;
            b->vx = TB_SPEED(tb_rand(300) - 150);
            b->vy = -TB_SPEED(150 + tb_rand(100));
        }
    } else {
        b->still = 0;
    }
}

static void tb_down(int *v) { if (*v > 0) --*v; }

static void tb_step(void)                       /* 1/960 second */
{
    tb_steps_run++;
    for (int i = 0; i < 2; i++) {
        struct tb_flip *f = &tb_flip[i];
        int32_t to = f->held && !tb_tilt ? -5600 : 5000, by = f->held ? 170 : 110, was = f->a;
        f->a += to > f->a ? (to - f->a < by ? to - f->a : by) : (f->a - to < by ? to - f->a : -by);
        f->w = f->a - was;
    }
    for (int i = 0; i < 3; i++)
        tb_down(&tb_bump[i]);
    tb_down(&tb_sling[0]);
    tb_down(&tb_sling[1]);
    tb_down(&tb_bell);
    tb_down(&tb_flash);
    tb_down(&tb_frenzy);
    tb_down(&tb_warn);
    tb_down(&tb_cup_wait);
    if (tb_spin_left && tb_steps_run % (TB_HZ / 14) == 0) {
        tb_spin_left--;
        tb_spin++;
        tb_add(150);
        tb_sound(S_SPIN);
    }
    if (!tb_ballno)
        return;
    bool lane = false, playing = false;
    for (int i = 0; i < TB_BALLS; i++) {
        lane = lane || (tb_ball[i].live && tb_ball[i].lane);
        playing = playing || (tb_ball[i].live && !tb_ball[i].lane);
    }
    if (playing)
        tb_down(&tb_save);
    if (tb_queue) {                             /* a ball the machine sends up itself */
        tb_down(&tb_queue_at);
        for (int i = 0; i < TB_BALLS && !tb_queue_at && !lane && tb_queue; i++)
            if (!tb_ball[i].live) {
                tb_place(&tb_ball[i]);
                tb_ball[i].vy = -TB_SPEED(1150 + tb_rand(250));
                tb_queue--;
                tb_queue_at = TB_HZ;
                tb_sound(S_LAUNCH);
                break;
            }
    }
    if (tb_end_at && --tb_end_at == 0) {
        tb_ball_over();
        return;
    }
    for (int i = 0; i < TB_BALLS; i++) {
        struct tb_ball *b = &tb_ball[i];
        if (!b->live)
            continue;
        if (b->still == -1) {
            if (--tb_cup > 0)
                continue;
            b->still = 0;
            tb_cup = 0;
            tb_cup_wait = TB_HZ / 2;
            b->vx = -TB_SPEED(180 + tb_rand(200));
            b->vy = TB_SPEED(120 + tb_rand(160));
            tb_sound(S_KICK);
        }
        tb_ball_step(b);
    }
    for (int i = 0; i < TB_BALLS; i++)          /* balls against each other: they swap speeds along the line */
        for (int j = i + 1; j < TB_BALLS; j++) {
            struct tb_ball *a = &tb_ball[i], *b = &tb_ball[j];
            if (!a->live || !b->live || a->still == -1 || b->still == -1)
                continue;
            int64_t dx = (b->x - a->x) >> 8, dy = (b->y - a->y) >> 8, d2 = dx * dx + dy * dy, r = 2 * TB_R * 256;
            if (d2 >= r * r || !d2)
                continue;
            int64_t d = ph_root(d2);
            int64_t vn = ((b->vx - a->vx) * dx + (b->vy - a->vy) * dy) / d;
            if (vn < 0) {
                a->vx += (int32_t)(vn * dx / d);
                a->vy += (int32_t)(vn * dy / d);
                b->vx -= (int32_t)(vn * dx / d);
                b->vy -= (int32_t)(vn * dy / d);
            }
            int64_t push = (r - d) * 128;
            a->x -= (int32_t)(push * dx / d);
            a->y -= (int32_t)(push * dy / d);
            b->x += (int32_t)(push * dx / d);
            b->y += (int32_t)(push * dy / d);
        }
}
