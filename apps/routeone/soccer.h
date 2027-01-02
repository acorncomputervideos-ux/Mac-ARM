#pragma once
/*
 * Route One's football (original; docs/ROUTEONE.md): twenty-two players, a
 * ball and a referee, sixty steps to the second, whole numbers only. Nothing
 * here draws or makes a noise: it says so, with so_sound() and so_said().
 *
 * x goes along the pitch and y across it, from the corner at the left of the
 * picture; z is up. All in sixteenths of a centimetre (Q).
 */
#include <stdbool.h>
#include <stdint.h>

enum { Q = 16, PL = 10500 * Q, PW = 6800 * Q, MID = PW / 2, GOAL_W = 366 * Q, GOAL_H = 244 * Q, BOX_L = 1650 * Q, BOX_W = 2016 * Q, SPOT = 1100 * Q, GRAVITY = 44 };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_PASS = 16, IN_SHOOT = 32, IN_LOB = 64, IN_SPRINT = 128 };
enum { A_MOVE, A_KICK, A_SLIDE, A_HEAD, A_THROW, A_FALL, A_HURT, A_CHEER, A_KNEES, A_PLANE, A_SAD, A_OVER, A_CARD, A_DIVE_L, A_DIVE_R, A_HOLD, A_LOW, A_UP, A_BOWL, A_WOBBLE };
enum { PH_KICKOFF, PH_PLAY, PH_THROW, PH_CORNER, PH_GOALKICK, PH_FREE, PH_PEN, PH_GOAL, PH_HALF, PH_SHOOTOUT, PH_OVER, PH_CAT };
enum { SO_WHISTLE = 200, SO_LONG, SO_KICK, SO_HARD, SO_BOUNCE, SO_POST, SO_NET, SO_SAVE, SO_TACKLE, SO_HEAD, SO_ROAR, SO_OOH, SO_BOO, SO_CLAP, SO_MEOW };
enum { SAY_NONE, SAY_GOAL, SAY_OWN, SAY_CORNER, SAY_THROW, SAY_GOALKICK, SAY_FOUL, SAY_YELLOW, SAY_RED, SAY_PEN, SAY_OFFSIDE, SAY_SAVE, SAY_POST, SAY_WIDE, SAY_HALF, SAY_FULL, SAY_KICKOFF, SAY_EXTRA, SAY_SHOOTOUT, SAY_IN, SAY_MISSED, SAY_CAT, SAY_TACKLE, SAY_ADDED, SAY_CHIP, SAY_CHIPPED, SAY_LEGS, SAY_CHANCE, SAY_OVER, SAY_AGAIN, SAY_STOPPED, SAY_CUP };
enum { SHAPES = 6, LEVELS = 4, MEN = 22, KICK_AT = 5 };

struct man {
    int32_t x, y, z, tx, ty;                    /* where; where to */
    int32_t vx, vy, vz;
    uint8_t face, act, yellow, off, mark, hurry, run, near;
    int16_t t, think, cool, tired, chase;       /* of the act; until the next thought; until the ball can be had again */
    uint16_t legs;                              /* how far along a stride */
    uint8_t plan, way;                          /* the kick there will be: its button, and which way */
    int16_t power;
    int8_t mate;
};
struct side_of {                                /* a team as it is today */
    uint8_t pace, skill, shot, tackle, keeper, shape, hearts;   /* 1 to 10 */
    int8_t pad, pad2;                           /* who steers it: -1 the computer */
    uint8_t score, shots, on, corners, fouls, cards, held10, pens, penbits;
    uint32_t had;
};
static struct {
    struct man m[MEN], ref;
    struct side_of s[2];
    struct { int32_t x, y, z, vx, vy, vz; int16_t curl; int8_t owner, last, by, keep; uint8_t roll; } b;
    uint32_t t, seed, clock, half_len;          /* steps of this half played */
    int32_t sx, sy;                             /* where it starts again from */
    int16_t wait, charge[2], after[2], added, dead;
    uint8_t phase, half, left, level, offside, knockout, taker_side, forced, neutral, kicked, turn, wet;
    int8_t taker, cur[2], target, scorer, sinned, offmen[2], champion, hitpost;
    uint16_t offs;                              /* who stood offside when it was last passed */
    int8_t offside_of;
    int32_t net_x, net_y, net_z; int16_t net_t;
    struct { uint8_t side, who, minute, own; } goals[24];
    uint8_t ngoals, catpaws;
    int32_t cat_x, cat_y; int16_t cat_dx, cat_dy; int16_t cat_t;
    uint8_t pressed[2], were[2];
    int16_t nerves;                             /* how long the keeper has wobbled at this penalty; -1: he is not the sort */
    uint8_t chip, cheek[2];                     /* this penalty went gently down the middle; how many of each side's have */
} so;
static void so_sound(int id);
static void so_said(int what, int side, int who);

/* ---- sums ---- */
static int so_abs(int v) { return v < 0 ? -v : v; }
static int so_min(int a, int b) { return a < b ? a : b; }
static int so_max(int a, int b) { return a > b ? a : b; }
static int so_clip(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int so_rand(int n)
{
    uint32_t v = so.seed = so.seed * 1103515245u + 12345u;
    v = (v ^ v >> 16) * 0x45d9f3bu, v ^= v >> 15;       /* (the plain sum repeats itself when it is asked at regular times) */
    return n > 0 ? (int)(v % (uint32_t)n) : 0;
}
static int so_sin(int a)                        /* 256 to the round, 4096 high */
{
    int x = a & 127, v = x * (128 - x);
    v += (v * v / 4096 - v) * 230 / 1024;
    return a & 128 ? -v : v;
}
static int so_cos(int a) { return so_sin(a + 64); }
static int so_root(int64_t v)
{
    if (v <= 0) return 0;
    uint64_t r = 0, b = 1ull << 62, n = (uint64_t)v;
    while (b > n) b >>= 2;
    for (; b; b >>= 2)
        if (n >= r + b) n -= r + b, r = (r >> 1) + b;
        else r >>= 1;
    return (int)r;
}
static int so_far(int dx, int dy) { return so_root((int64_t)dx * dx + (int64_t)dy * dy); }
static int so_angle(int dx, int dy)             /* 0 to 255 */
{
    int ax = so_abs(dx), ay = so_abs(dy);
    if (!ax && !ay) return 0;
    bool steep = ay > ax;
    int r = (int)((int64_t)(steep ? ax : ay) * 1024 / (steep ? ay : ax));
    int a = r * (326 - 70 * r / 1024) / 1024 * 32 / 256;
    if (steep) a = 64 - a;
    if (dx < 0) a = 128 - a;
    return (dy < 0 ? -a : a) & 255;
}
static int so_turn(int from, int to) { return (int8_t)(uint8_t)(to - from); }

static int team_of(int i) { return i >= 11; }
static bool is_keeper(int i) { return i % 11 == 0; }
static int way_of(int side)                     /* +1: shoots at the right-hand goal */
{
    if (so.phase == PH_SHOOTOUT) return side == so.taker_side ? 1 : -1;         /* one goal for everybody */
    return (side ^ (so.half & 1)) ? -1 : 1;
}
static int goal_x(int side) { return way_of(side) > 0 ? PL : 0; }           /* the one it shoots at */
static int own_x(int side) { return way_of(side) > 0 ? 0 : PL; }
static int ahead(int side, int x) { return way_of(side) > 0 ? x : PL - x; } /* from its own line */
static bool in_box(int side, int x, int y) { return ahead(side, x) < BOX_L && ahead(side, x) >= 0 && so_abs(y - MID) < BOX_W; }      /* that side defends it */
static bool human(int side) { return so.s[side].pad >= 0; }
static bool steered(int i)
{
    int s = team_of(i);
    return human(s) && so.cur[s] == i;
}
static int dist(int i, int x, int y) { return so_far(so.m[i].x - x, so.m[i].y - y); }

/* ---- shapes: how far up, and how far over, in hundredths ---- */
static const char *const shape_name[SHAPES] = { "4-4-2", "4-3-3", "3-5-2", "4-5-1", "5-3-2", "4-2-4" };
static const int8_t shapes[SHAPES][10][2] = {
    { { 20, -78 }, { 15, -26 }, { 15, 26 }, { 20, 78 }, { 48, -80 }, { 42, -24 }, { 42, 24 }, { 48, 80 }, { 76, -24 }, { 76, 24 } },
    { { 20, -78 }, { 15, -26 }, { 15, 26 }, { 20, 78 }, { 46, -46 }, { 38, 0 }, { 46, 46 }, { 74, -72 }, { 80, 0 }, { 74, 72 } },
    { { 16, -46 }, { 13, 0 }, { 16, 46 }, { 44, -84 }, { 42, -34 }, { 36, 0 }, { 42, 34 }, { 44, 84 }, { 76, -24 }, { 76, 24 } },
    { { 20, -78 }, { 15, -26 }, { 15, 26 }, { 20, 78 }, { 52, -80 }, { 44, -34 }, { 36, 0 }, { 44, 34 }, { 52, 80 }, { 78, 0 } },
    { { 22, -84 }, { 15, -40 }, { 12, 0 }, { 15, 40 }, { 22, 84 }, { 44, -46 }, { 38, 0 }, { 44, 46 }, { 74, -24 }, { 74, 24 } },
    { { 20, -78 }, { 15, -26 }, { 15, 26 }, { 20, 78 }, { 42, -28 }, { 42, 28 }, { 72, -78 }, { 78, -24 }, { 78, 24 }, { 72, 78 } },
};
static void home_of(int i, int *x, int *y)      /* where it should be, for where the ball is */
{
    int s = team_of(i), k = i % 11, w = way_of(s), bx = ahead(s, so_clip(so.b.x, 0, PL)) / 100, by = so.b.y - MID;
    if (!k) { *x = own_x(s) + w * 300 * Q, *y = MID; return; }
    const int8_t *h = shapes[so.s[s].shape][k - 1];
    bool ours = so.b.owner >= 0 && team_of(so.b.owner) == s;
    int up = h[0] * 56 + bx * 46 / 1050 * 1050 / 1680 + (ours ? 700 : -100);        /* centimetres */
    up = h[0] * 56 + (int)((int64_t)bx * 100 / Q * 46 / 100) + (ours ? 650 : -150);
    int over = h[1] * 30 * Q * (ours ? 108 : 84) / 100 + by * (ours ? 30 : 42) / 100;
    up = so_clip(up, 500, 9700);
    *x = own_x(s) + w * up * Q, *y = so_clip(MID + over * w, 250 * Q, PW - 250 * Q);
}
static int last_line_now(int side);
static int last_line(int side)                  /* (once a step) */
{
    static uint32_t at[2];
    static int v[2], bx[2];
    if (at[side] != so.t || bx[side] != so.b.x || !v[side]) v[side] = last_line_now(side), at[side] = so.t, bx[side] = so.b.x;
    return v[side];
}
static int last_line_now(int side)              /* how far up `side` may stand: the last but one of the others, or the ball */
{
    int a = 0, b = 0;
    for (int i = 0; i < 11; i++) {
        struct man *m = &so.m[(!side) * 11 + i];
        int v = ahead(side, m->x);
        if (m->off) continue;
        if (v > a) b = a, a = v;
        else if (v > b) b = v;
    }
    return so_max(so_max(b, ahead(side, so.b.x)), PL / 2);
}

/* ---- the ball is kicked ---- */
static void ball_go(int by, int a, int flat, int up, int curl)
{
    int s = team_of(by);
    so.b.vx = (int)((int64_t)so_cos(a) * flat / 4096), so.b.vy = (int)((int64_t)so_sin(a) * flat / 4096), so.b.vz = up;
    so.b.curl = (int16_t)curl, so.b.owner = -1, so.b.last = (int8_t)by, so.b.by = (int8_t)s, so.b.keep = -1;
    so.m[by].cool = 16;
    so.offside_of = -1, so.offs = 0;
    if (so.offside && so.phase == PH_PLAY) {    /* throws, corners and goal kicks don't count */
        int line = last_line(s);
        so.offside_of = (int8_t)s;
        for (int i = 1; i < 11; i++)
            if (s * 11 + i != by && !so.m[s * 11 + i].off && ahead(s, so.m[s * 11 + i].x) > line + 30 * Q)
                so.offs |= (uint16_t)(1u << i);
    }
}
static int roll_speed(int d)                    /* along the grass, to be there with something left */
{
    return so_clip(so_root((int64_t)d * 2 * 3 + 150 * 150), 200, 620);
}
static int clear_of(int s, int x0, int y0, int x1, int y1)      /* how near to that line the other side comes */
{
    int len = so_max(so_far(x1 - x0, y1 - y0) / Q, 1), best = 3000 * Q;
    int ux = (x1 - x0) / len, uy = (y1 - y0) / len;             /* Q to a centimetre of it */
    for (int i = 0; i < 11; i++) {
        struct man *m = &so.m[(!s) * 11 + i];
        if (m->off) continue;
        int al = so_clip((int)(((int64_t)(m->x - x0) * ux + (int64_t)(m->y - y0) * uy) / (Q * Q)), 0, len);
        int d = so_far(x0 + ux * al - m->x, y0 + uy * al - m->y) - al * Q / 9;    /* it has time to step across */
        best = so_min(best, d);
    }
    return best;
}
static int best_mate(int i, int way, bool high) /* way: 0 to 255, or -1 for whichever is best */
{
    int s = team_of(i), w = way_of(s), best = -1, most = -(1 << 28), line = last_line(s);
    struct man *me = &so.m[i];
    for (int k = 0; k < 11; k++) {
        int j = s * 11 + k;
        struct man *m = &so.m[j];
        if (j == i || m->off || (way < 0 && !k && ahead(s, me->x) > PL / 3) || m->act == A_FALL || m->act == A_HURT) continue;
        int x = m->x + m->vx * 24, y = m->y + m->vy * 24, d = so_far(x - me->x, y - me->y) / Q, score;
        if (d < 300 || d > (high ? 5600 : 4200)) continue;
        int open = so_min(clear_of(s, me->x, me->y, x, y) / Q, 700), on = (x - me->x) * w / Q;
        if (way >= 0) {
            int off = so_abs(so_turn(way, so_angle(x - me->x, y - me->y)));
            if (off > 40) continue;
            score = -off * 62 - so_abs(d - 1500) + open * 2;
            if (!k) score -= 2500;
        } else {
            score = open * (high ? 1 : 4) + on * 9 / 10 - so_abs(d - 1600) / 3 + so_rand(500);
            if (ahead(s, x) > line + 50 * Q && so.offside) score -= 5000;
            if (in_box(!s, x, y)) score += 900;
            if (!k) score -= 900;
            if (!high && open < 130) score -= 1600;
        }
        if (score > most) most = score, best = j;
    }
    return way < 0 && most < (high ? -900 : -300) ? -1 : best;
}
static int miss(int i, int a, int amount)       /* nobody is perfect, and fewer so when hurried */
{
    int s = team_of(i), n = (13 - so.s[s].skill) * amount / 10;
    return (a + so_rand(2 * n + 1) - n) & 255;
}
static void kick_pass(int i, int way)
{
    struct man *me = &so.m[i];
    int j = best_mate(i, way, false), a, v;
    if (j >= 0) {
        struct man *m = &so.m[j];
        int d = so_far(m->x - me->x, m->y - me->y), v0 = roll_speed(d), t = so_min(d * 5 / 4 / v0, 90);
        int x = m->x + m->vx * t, y = m->y + m->vy * t;
        d = so_far(x - so.b.x, y - so.b.y), v = roll_speed(d);
        a = miss(i, so_angle(x - so.b.x, y - so.b.y), 2);
        m->chase = 70, so.target = (int8_t)j;
    } else {
        a = way >= 0 ? way : me->face, v = 400;
        so.target = -1;
    }
    ball_go(i, a, v, v > 480 ? 60 : 0, 0);
    so_sound(SO_KICK);
}
static void kick_to(int i, int x, int y, int flight, int off)   /* through the air, to be there after so many steps */
{
    int d = so_far(x - so.b.x, y - so.b.y), a = miss(i, so_angle(x - so.b.x, y - so.b.y), off);
    flight = so_clip(flight, 24, 150);
    ball_go(i, a, so_min(d / flight * 108 / 100, 760), GRAVITY * flight / 2, 0);
    so_sound(SO_KICK);
}
static void kick_lob(int i, int way, int power)
{
    struct man *me = &so.m[i];
    int s = team_of(i), w = way_of(s), up = ahead(s, me->x);
    so.target = -1;
    if (up > PL - 2900 * Q && so_abs(me->y - MID) > 1150 * Q) {                 /* a cross: to whoever is in the middle */
        int j = -1, near = 1 << 30, x = goal_x(s) - w * (650 + so_rand(450)) * Q, y = MID + (so_rand(900) - 450) * Q;
        for (int k = 5; k < 11; k++) {
            struct man *m = &so.m[s * 11 + k];
            int d = so_far(m->x - x, m->y - y);
            if (s * 11 + k != i && !m->off && d < near) near = d, j = s * 11 + k;
        }
        if (j >= 0 && near < 1500 * Q) x = (x + so.m[j].x + w * 150 * Q) / 2, y = (y + so.m[j].y) / 2, so.m[j].chase = 100, so.m[j].tx = x, so.m[j].ty = y, so.target = (int8_t)j;
        kick_to(i, x, y, 52 + so_far(x - me->x, y - me->y) / (62 * Q), 3);
        so.b.curl = (int16_t)((me->y > MID ? -1 : 1) * w * 5);
        return;
    }
    int j = best_mate(i, way, true);
    if (j >= 0) {
        struct man *m = &so.m[j];
        int d = so_far(m->x - me->x, m->y - me->y), f = 44 + d / (55 * Q);
        m->chase = 110, so.target = (int8_t)j;
        kick_to(i, m->x + m->vx * f * 3 / 4 + w * 120 * Q, m->y + m->vy * f * 3 / 4, f, 3);
    } else {
        int a = way >= 0 ? way : me->face, d = (2000 + power * 30) * Q;
        kick_to(i, me->x + (int)((int64_t)so_cos(a) * d / 4096), me->y + (int)((int64_t)so_sin(a) * d / 4096), 80, 2);
    }
}
static void kick_shot(int i, int power, int aim)        /* aim: -1, 0, 1 across the goal; power 0 to 100 */
{
    struct man *me = &so.m[i];
    int s = team_of(i), gx = goal_x(s), d = so_far(gx - me->x, MID - me->y), close = d / Q;
    int wide = 40 + so_max(0, 10 - so.s[s].shot) * 14 + so_max(0, power - 78) * 5 + close / 11 + so_clip(so.nerves, 0, 60) * 2;
    int y = MID + aim * 262 * Q + (so_rand(2 * wide + 1) - wide) * Q, v = 440 + power * 36 / 10, t, h;
    int near = 1 << 30;
    for (int k = 0; k < 11; k++) near = so_min(near, dist((!s) * 11 + k, me->x, me->y));
    if (near < 180 * Q) y += (so_rand(361) - 180) * Q;
    t = so_max(so_far(gx - so.b.x, y - so.b.y) / so_max(v, 1), 4);
    h = power < 24 ? 30 : 40 + (power - 24) * 24 / 10 + so_rand(90 + close / 14) - 20 + so_max(0, power - 82) * 7;       /* how high it is to be there, in cm */
    if (close > 2800) h += (close - 2800) / 14;
    int up = so_clip(h * Q / t + GRAVITY * t / 2, 0, 560);
    if (power < 20) up = so_min(up, 90);
    if (so.nerves >= 30 && so_rand(100) < (human(s) ? 8 : 17)) up = GRAVITY * t / 2 + (400 + so_rand(200)) * Q / t;        /* his own legs went: into the car park */
    ball_go(i, so_angle(gx - so.b.x, y - so.b.y), v, up, 0);
    so.s[s].shots++;
    so.kicked = 90, so.target = -1;
    so_sound(SO_HARD);
}

static void kick_chip(int i)                    /* a penalty, for the brave: over where the keeper was */
{
    int s = team_of(i), gx = goal_x(s), v = 450, t = so_far(gx - so.b.x, 0) * 21 / 20 / v - 1;      /* (the air is thick in Fife) */
    int y = MID + (so_rand(101) - 50) * Q, h = 90 + so_rand(70) + so_clip(so.nerves, 0, 60) * so_rand(3) / 3;
    ball_go(i, so_angle(gx - so.b.x, y - so.b.y), v, h * Q / t + GRAVITY * t / 2, 0);
    so.s[s].shots++;
    so.kicked = 90, so.target = -1, so.chip = 1;
    so_sound(SO_KICK);
}
static void act(int i, int what) { so.m[i].act = (uint8_t)what, so.m[i].t = 0; }
static void have(int i)                         /* it is this one's ball now */
{
    int s = team_of(i);
    so.b.owner = so.b.last = (int8_t)i, so.b.by = (int8_t)s, so.b.curl = 0, so.target = -1;
    so.m[i].chase = 0;
    if (human(s) && !is_keeper(i)) so.cur[s] = (int8_t)i;
    for (int k = 0; k < MEN; k++) so.m[k].chase = 0;
}
static void plan(int i, int button, int way, int power, int mate)
{
    struct man *m = &so.m[i];
    m->plan = (uint8_t)button, m->way = (uint8_t)(way < 0 ? 0 : way), m->mate = (int8_t)(way < 0 ? -1 : 1), m->power = (int16_t)power;
    (void)mate;
    act(i, A_KICK);
}
static int aim_of(int i)                        /* from the way it is pushed: which side of the goal */
{
    struct man *m = &so.m[i];
    if (m->mate < 0) return so_rand(3) - 1;
    int y = so_sin(m->way);
    return y > 1400 ? 1 : y < -1400 ? -1 : 0;
}
static void do_plan(int i)
{
    struct man *m = &so.m[i];
    int way = m->mate < 0 ? -1 : m->way;
    if (m->plan == IN_PASS) kick_pass(i, way);
    else if (m->plan == IN_LOB) kick_lob(i, way, m->power);
    else if (m->plan == IN_SHOOT) {
        int s = team_of(i), d = so_far(goal_x(s) - m->x, MID - m->y);
        int a = so_angle(goal_x(s) - m->x, MID - m->y);
        if (d > 4200 * Q || (way >= 0 && so_abs(so_turn(a, way)) > 72)) {       /* away with it */
            int q = way >= 0 ? way : m->face;
            ball_go(i, q, 480 + m->power * 2, 120 + m->power * 3, 0);
            so.target = -1, so_sound(SO_HARD);
        } else
            kick_shot(i, m->power, aim_of(i));
    }
    m->plan = 0;
}

/* ---- it stops, and starts again ---- */
static void stop_for(int phase, int side, int x, int y, int wait)
{
    so.phase = (uint8_t)phase, so.taker_side = (uint8_t)side, so.sx = x, so.sy = y, so.wait = (int16_t)wait, so.dead = 0;
    so.taker = -1, so.b.owner = -1, so.target = -1, so.charge[0] = so.charge[1] = 0, so.nerves = 0, so.chip = 0;
    so.offs = 0, so.offside_of = -1;
    for (int i = 0; i < MEN; i++) {
        so.m[i].plan = 0, so.m[i].chase = 0;
        if (so.m[i].act == A_HOLD) so.m[i].act = A_MOVE;        /* he has not got it any more */
    }
}
static int nearest(int side, int x, int y, bool keeper)
{
    int best = -1, near = 1 << 30;
    for (int k = keeper ? 0 : 1; k < 11; k++) {
        int i = side * 11 + k, d = dist(i, x, y);
        if (so.m[i].off || so.m[i].act == A_FALL || so.m[i].act == A_HURT || so.m[i].act == A_SLIDE) continue;
        if (d < near) near = d, best = i;
    }
    return best < 0 ? side * 11 + 1 : best;
}
static int shooter(int side)                    /* whoever is best at it: from the front backwards */
{
    for (int k = 10; k > 0; k--)
        if (!so.m[side * 11 + k].off) return side * 11 + k;
    return side * 11;
}
static void kickoff(int side) { stop_for(PH_KICKOFF, side, PL / 2, MID, 50); }
static int minute(void) { int per = so.half < 2 ? 45 : 15, from = so.half < 2 ? so.half * 45 : 60 + so.half * 15; return from + (int)so_min((int)(so.clock * (uint32_t)per / so.half_len), per) + 0; }
static void goal(int side)
{
    int who = so.b.last, own = who >= 0 && team_of(who) != side;
    so.scorer = (int8_t)(who < 0 ? side * 11 + 9 : who);
    so.s[side].score++;
    so.s[side].on++;
    if (so.ngoals < 24) {
        so.goals[so.ngoals].side = (uint8_t)side, so.goals[so.ngoals].who = (uint8_t)so.scorer, so.goals[so.ngoals].own = (uint8_t)own;
        so.goals[so.ngoals++].minute = (uint8_t)so_min(minute() + 1, 120);
    }
    so.phase = PH_GOAL, so.wait = 330, so.taker_side = (uint8_t)!side, so.b.owner = -1, so.dead = 0;
    so.net_x = so.b.x, so.net_y = so.b.y, so.net_z = so.b.z, so.net_t = 50;
    so_sound(SO_NET), so_sound(SO_ROAR), so_sound(SO_WHISTLE);
    so_said(own ? SAY_OWN : SAY_GOAL, side, so.scorer);
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        m->plan = 0, m->chase = 0;
        if (team_of(i) != side && m->act == A_MOVE && so_rand(3) == 0) act(i, A_SAD);
    }
}
static int shoot_order(int side) { int n = so.s[side].pens % 10, i = side * 11 + 10 - n; for (int k = 0; k < 10 && so.m[i].off; k++) i = i % 11 > 1 ? i - 1 : side * 11 + 10; return i; }
static void pen_place(int i, int *x, int *y)    /* in a shoot-out: who stands where */
{
    int t = team_of(i), k = i % 11;
    if (k) *x = PL / 2 + (t ? -180 : 180) * Q, *y = MID + (k * 110 - 600 + (t ? 0 : 50)) * Q;
    else if (t != so.taker_side) *x = PL - 20 * Q, *y = MID;
    else *x = PL - 60 * Q, *y = MID + 800 * Q;  /* the other keeper waits beside the goal */
}
static void next_penalty(void)
{
    so.half = 2;                                /* all of them at one end: +1 for side 0 */
    stop_for(PH_SHOOTOUT, so.turn, 0, 0, 70);
    so.sx = PL - SPOT, so.sy = MID, so.taker = (int8_t)shoot_order(so.turn);
    if (so.s[0].pens + so.s[1].pens == 0)       /* the first one: everybody is there already */
        for (int i = 0; i < MEN; i++) {
            struct man *m = &so.m[i];
            if (!m->off) pen_place(i, &m->x, &m->y), m->vx = m->vy = m->z = m->vz = 0, m->act = A_MOVE;
        }
    so.m[so.taker].x = PL - SPOT - 900 * Q, so.m[so.taker].y = MID;
}
static void finish(void)
{
    so.phase = PH_OVER, so.wait = 0, so.b.owner = -1;
    int d = so.s[0].score - so.s[1].score;
    if (!d) d = so.s[0].held10 - so.s[1].held10;
    so.champion = (int8_t)(d > 0 ? 0 : d < 0 ? 1 : -1);
    so_sound(SO_LONG), so_said(SAY_FULL, so.champion, -1);
    for (int i = 0; i < MEN; i++)
        if (so.champion >= 0) act(i, team_of(i) == so.champion ? so_rand(2) ? A_CHEER : A_PLANE : so_rand(3) ? A_MOVE : A_SAD);
}
static void half_over(void)
{
    so_sound(SO_LONG);
    bool level = so.s[0].score == so.s[1].score;
    if (so.half == 0 || so.half == 2) {
        so.phase = PH_HALF, so.wait = 240, so.b.owner = -1;
        so_said(SAY_HALF, -1, -1);
    } else if (so.half == 1 && so.knockout && level) {
        so.phase = PH_HALF, so.wait = 200, so.b.owner = -1;
        so_said(SAY_EXTRA, -1, -1);
    } else if (so.half == 3 && so.knockout && level) {
        so.turn = (uint8_t)so_rand(2);
        so_said(SAY_SHOOTOUT, -1, -1);
        next_penalty(), so.wait = 200;
    } else
        finish();
}
static void line_up(void)                       /* for a kick-off, at once: nobody wants to watch them walk */
{
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        int s = team_of(i), x, y;
        so.b.x = PL / 2, so.b.y = MID, so.b.owner = -1;
        home_of(i, &x, &y);
        if (ahead(s, x) > PL / 2 - 120 * Q) x = own_x(s) + way_of(s) * (PL / 2 - 180 * Q);
        if (so_far(x - PL / 2, y - MID) < 950 * Q && so.taker_side != s) x = own_x(s) + way_of(s) * (PL / 2 - 960 * Q);
        m->x = x, m->y = y, m->z = m->vx = m->vy = m->vz = 0, m->act = A_MOVE, m->t = 0, m->face = way_of(s) > 0 ? 0 : 128, m->plan = 0, m->cool = 0, m->chase = 0;
    }
}
static void so_new(uint32_t seed, int half_seconds, int level, bool offside, bool knockout)      /* so.s has the teams already */
{
    struct side_of a = so.s[0], b = so.s[1];
    uint8_t wet = so.wet;
    uint8_t *p = (uint8_t *)&so;
    for (unsigned i = 0; i < sizeof so; i++) p[i] = 0;
    so.s[0] = a, so.s[1] = b, so.wet = wet;
    for (int i = 0; i < 2; i++) so.s[i].score = so.s[i].shots = so.s[i].on = so.s[i].corners = so.s[i].fouls = so.s[i].cards = so.s[i].held10 = so.s[i].pens = so.s[i].penbits = 0, so.s[i].had = 0;
    so.seed = seed * 2654435761u + 99, so.half_len = (uint32_t)half_seconds * 60, so.level = (uint8_t)level, so.offside = offside, so.knockout = knockout;
    so.cur[0] = 9, so.cur[1] = 20, so.target = so.scorer = so.b.last = so.b.keep = so.sinned = so.champion = -1;
    so.left = (uint8_t)so_rand(2);
    so.ref.x = PL / 2 - 900 * Q, so.ref.y = MID - 700 * Q;
    kickoff(so.left), line_up();
    so.added = (int16_t)(so_rand(3) * 60);
    so.cat_t = (int16_t)(so_rand(7) ? 0 : 1);   /* now and then somebody gets in without paying */
}

/* ---- fouls ---- */
static void foul(int bad, int hurt, bool behind)
{
    int s = team_of(hurt);
    struct man *v = &so.m[hurt], *m = &so.m[bad];
    int x = so_clip(v->x, 50 * Q, PL - 50 * Q), y = so_clip(v->y, 50 * Q, PW - 50 * Q);
    bool box = in_box(!s, x, y);
    so.s[!s].fouls++;
    so_sound(SO_WHISTLE), so_sound(SO_BOO);
    int card = so_rand(100) < (behind ? 46 : 12) ? 1 : 0;
    if (behind && so_rand(100) < 5) card = 2;
    so.sinned = (int8_t)bad;
    if (card) {
        so.s[!s].cards++;
        if (card == 1 && m->yellow) card = 2;
        m->yellow = 1;
        if (card == 2 && !is_keeper(bad) && so.offmen[!s] < 3) m->off = 1, so.offmen[!s]++;
        else card = 1;
        so.ref.act = A_CARD, so.ref.t = 0, so.ref.plan = (uint8_t)card;
        so_said(card == 2 ? SAY_RED : SAY_YELLOW, !s, bad);
    } else
        so_said(box ? SAY_PEN : SAY_FOUL, s, hurt);
    if (box) stop_for(PH_PEN, s, goal_x(s) - way_of(s) * SPOT, MID, card ? 190 : 130);
    else stop_for(PH_FREE, s, x, y, card ? 170 : 90);
    act(hurt, v->act == A_FALL ? A_FALL : A_FALL);
    if (behind) v->mark = 1;                    /* and stays down a while */
}

/* ---- getting about ---- */
static int top_speed(int i)
{
    int s = team_of(i), v = 128 + so.s[s].pace * 4 + (i % 11 > 7 ? 7 : 0);
    if (!human(s)) v += so.level * 4 - 6;
    return v - so.m[i].tired / 220;
}
static void move_to(int i, int x, int y, bool fast)
{
    struct man *m = &so.m[i];
    int dx = x - m->x, dy = y - m->y, d = so_far(dx, dy), v = top_speed(i);
    if (fast) v = v * 128 / 100;
    if (d < 24 * Q) { m->near = 1, v = 0; }
    else if (d < 90 * Q && m->near) v = 0;      /* no fidgeting */
    else m->near = 0;
    if (!fast && d < 500 * Q) v = so_max(v * d / (500 * Q), 62) * (v != 0);
    int a = so_angle(dx, dy), wx = (int)((int64_t)so_cos(a) * v / 4096), wy = (int)((int64_t)so_sin(a) * v / 4096);
    m->vx += so_clip(wx - m->vx, -13, 13), m->vy += so_clip(wy - m->vy, -13, 13);
}
static void turn_to(struct man *m, int a, int most) { int d = so_turn(m->face, a); m->face = (uint8_t)(m->face + so_clip(d, -most, most)); }
static int lasts(int i)                         /* how many steps an act goes on for; 0: until told */
{
    static const uint8_t n[] = { 0, 20, 46, 34, 26, 62, 0, 90, 130, 150, 120, 62, 90, 66, 66, 0, 26, 30, 30, 0 };
    int a = so.m[i].act;
    return a == A_HURT ? 150 : a == A_DIVE_L || a == A_DIVE_R ? 66 : n[a];
}
static void body_step(struct man *m, int i)
{
    m->x += m->vx, m->y += m->vy;
    if (m->vz || m->z) {
        m->z += m->vz, m->vz -= GRAVITY;
        if (m->z <= 0) m->z = m->vz = 0;
    }
    int v = so_far(m->vx, m->vy);
    m->legs = (uint16_t)(m->legs + v * 3 / 4);  /* 4096: two strides at a run, or twice two at a trot */
    if (m->act == A_MOVE) {
        if (v > 20) turn_to(m, so_angle(m->vx, m->vy), v > 110 ? 12 : 16);
        if (v > 175) m->tired = (int16_t)so_min(m->tired + 1, 6000);
        else if (v < 60 && m->tired) m->tired--;
    } else {
        m->t++;
        if (m->act == A_SLIDE) m->vx = m->vx * 247 / 256, m->vy = m->vy * 247 / 256;
        else if (m->act == A_KICK || m->act == A_HEAD || m->act == A_PLANE || m->act == A_KNEES) m->vx = m->vx * 250 / 256, m->vy = m->vy * 250 / 256;
        else if (m->act == A_DIVE_L || m->act == A_DIVE_R) { if (m->t > 22) m->vx = m->vx * 220 / 256, m->vy = m->vy * 220 / 256; }
        else if (m->act != A_HOLD && m->act != A_CHEER) m->vx = m->vx * 232 / 256, m->vy = m->vy * 232 / 256;
        if (i >= 0 && lasts(i) && m->t >= lasts(i)) {
            bool stay = m->act == A_FALL && m->mark;
            m->mark = 0, m->t = 0, m->act = stay ? A_HURT : A_MOVE;
        }
    }
    m->x = so_clip(m->x, -380 * Q, PL + 380 * Q), m->y = so_clip(m->y, -330 * Q, PW + 330 * Q);
    if (m->cool > 0) m->cool--;
    if (m->chase > 0) m->chase--;
    if (m->think > 0) m->think--;
}
static bool free_to(int i) { return so.m[i].act == A_MOVE && !so.m[i].off; }

/* ---- where the ball will be ---- */
static void ball_in(int n, int *x, int *y, int *z)      /* n steps from now, roughly */
{
    int f = so.b.z > 0 || so.b.vz > 0 ? n : n - n * n / 300;
    *x = so.b.x + so.b.vx * f, *y = so.b.y + so.b.vy * f + so.b.curl * n * n / 2;
    int h = so.b.z + so.b.vz * n - GRAVITY * n * n / 2;
    *z = so_max(h, 0);
}
static struct { uint32_t t; int32_t bx, bvx, x, y; int n; } met[MEN];           /* worked out once a step */
static int meet_now(int i, int *mx, int *my);
static int meet(int i, int *mx, int *my)        /* where it can be got to first; how soon */
{
    if (met[i].t != so.t || met[i].bx != so.b.x || met[i].bvx != so.b.vx)
        met[i].n = meet_now(i, &met[i].x, &met[i].y), met[i].t = so.t, met[i].bx = so.b.x, met[i].bvx = so.b.vx;
    *mx = met[i].x, *my = met[i].y;
    return met[i].n;
}
static int meet_now(int i, int *mx, int *my)
{
    int v = top_speed(i) * 118 / 100, x = 0, y = 0, z = 0;
    for (int n = 4; n < 130; n += 6) {
        ball_in(n, &x, &y, &z);
        x = so_clip(x, 30 * Q, PL - 30 * Q), y = so_clip(y, 30 * Q, PW - 30 * Q);
        if (z < 200 * Q && so_far(x - so.m[i].x, y - so.m[i].y) < v * n + 50 * Q) { *mx = x, *my = y; return n; }
    }
    *mx = x, *my = y;
    return 130;
}

/* ---- the goalkeeper ---- */
static void keeper(int i)
{
    struct man *m = &so.m[i];
    int s = team_of(i), w = way_of(s), gx = own_x(s), d = so_far(so.b.x - gx, so.b.y - MID);
    if (so.b.owner == i) return;
    if (!free_to(i)) return;
    int toward = -so.b.vx * w;                  /* how fast it comes */
    int gap = (so.b.x - gx) * w - 60 * Q;
    bool theirs = so.b.owner < 0 && so.b.last >= 0 && (team_of(so.b.last) != s || so.kicked);
    if (theirs && toward > 170 && gap > 0 && gap < 3400 * Q && so.b.owner < 0) {
        int n = gap / toward, y = so.b.y + so.b.vy * n + so.b.curl * n * n / 2, z = so.b.z + so.b.vz * n - GRAVITY * n * n / 2;
        if (z < 0) z = 0;
        if (so_abs(y - MID) < GOAL_W + 160 * Q && z < GOAL_H + 90 * Q && n < 70) {
            int off = y - m->y, far = so_abs(off), need = far > 110 * Q ? 10 + far / (19 * Q) : 6;
            if (n > need + 4) {                 /* get along the line first */
                int step = so_clip(off, -95, 95);
                m->vy += so_clip(step - m->vy, -16, 16), m->vx = m->vx * 3 / 4, m->face = w > 0 ? 0 : 128;
                m->cool = 0;
                return;
            }
            if (m->think) { m->vx = m->vx * 3 / 4, m->vy = m->vy * 3 / 4; return; }
            int react = 25 + so.s[s].keeper * 5 + (human(s) ? 12 : so.level * 5);                       /* does it see it in time? */
            if (so_rand(100) > react) { m->think = (int16_t)(4 + so_rand(8)); return; }
            if (far < 75 * Q) {
                act(i, z > 190 * Q ? A_UP : z < 60 * Q ? A_LOW : A_UP);
                if (z > 190 * Q) m->vz = 230;
                m->vx = m->vy = 0;
            } else {
                int reach = so_min(far, (204 + so.s[s].keeper * 9) * Q), t = so_max(n, 8);
                m->vy = so_clip((off > 0 ? 1 : -1) * (reach - 90 * Q) / t, -235, 235);
                m->vx = 0, m->vz = so_clip(z / so_max(t, 6) / 2, 30, 190);
                m->face = w > 0 ? 0 : 128;
                act(i, (off > 0) == (w > 0) ? A_DIVE_R : A_DIVE_L);    /* facing +x, +y is to the right */
            }
            return;
        }
    }
    /* loose in the box: get it */
    bool loose = so.b.owner < 0 && in_box(s, so.b.x, so.b.y) && so.phase == PH_PLAY;
    if (loose && toward < 420) {
        int mx, my, me = meet(i, &mx, &my), them = 999;
        for (int k = 1; k < 11; k++)
            if (!so.m[(!s) * 11 + k].off) { int q, r; them = so_min(them, meet((!s) * 11 + k, &q, &r)); }
        int ours = nearest(s, so.b.x, so.b.y, false);
        if (me < them + 6 && in_box(s, mx, my) && !(so.b.last >= 0 && team_of(so.b.last) == s && dist(ours, so.b.x, so.b.y) < 250 * Q && them > 30)) { move_to(i, mx, my, true); return; }
    }
    if (so.b.owner >= 0 && team_of(so.b.owner) != s && in_box(s, so.b.x, so.b.y) && so_abs(so.b.y - MID) < 1100 * Q) {      /* one against one */
        bool alone = true;
        for (int k = 1; k < 11; k++) if (!so.m[s * 11 + k].off && (so.m[s * 11 + k].x - so.b.x) * w < 0 && dist(s * 11 + k, so.b.x, so.b.y) < 600 * Q) alone = false;
        if (alone) {
            move_to(i, so.b.x - w * 90 * Q, (so.b.y * 3 + MID) / 4, true);
            if (dist(i, so.b.x, so.b.y) < 190 * Q && so_rand(100) < 9 + so.s[s].keeper) { act(i, A_LOW); so.b.vx = so.b.vy = 0; }
            return;
        }
    }
    int out = so_clip(d / 9, 90 * Q, 950 * Q);  /* narrow the angle */
    if (d > 5000 * Q) out = 1000 * Q;
    int ux = (so.b.x - gx) / so_max(d / 1024, 1), uy = (so.b.y - MID) / so_max(d / 1024, 1);
    int tx = gx + (int)((int64_t)ux * out / 1024), ty = MID + so_clip((int)((int64_t)uy * out / 1024), -300 * Q, 300 * Q);
    if ((tx - gx) * w < 60 * Q) tx = gx + w * 60 * Q;
    move_to(i, tx, ty, d < 2500 * Q);
    if (so_far(m->vx, m->vy) < 40) turn_to(m, so_angle(so.b.x - m->x, so.b.y - m->y), 8);
}

/* ---- those nobody steers ---- */
static int press_rank(int i)                    /* how many of ours are nearer to the ball */
{
    int s = team_of(i), d = dist(i, so.b.x, so.b.y), n = 0;
    for (int k = 1; k < 11; k++) {
        int j = s * 11 + k;
        if (j != i && !so.m[j].off && so.m[j].act != A_FALL && so.m[j].act != A_HURT && dist(j, so.b.x, so.b.y) < d) n++;
    }
    return n;
}
static void slide(int i, int a)
{
    struct man *m = &so.m[i];
    m->face = (uint8_t)a;
    int v = top_speed(i) * 155 / 100;
    m->vx = (int)((int64_t)so_cos(a) * v / 4096), m->vy = (int)((int64_t)so_sin(a) * v / 4096);
    act(i, A_SLIDE), m->yellow = m->yellow, m->run = 0;
}
static void header(int i, int button)           /* or a volley, or something for the cameras */
{
    struct man *m = &so.m[i];
    int s = team_of(i);
    bool up = so.b.z > 105 * Q;
    int a = so_angle(goal_x(s) - m->x, MID - m->y);
    bool back = so_abs(so_turn(m->face, a)) > 80 && so.b.z > 70 * Q && so.b.z < 230 * Q && button == IN_SHOOT && so_far(goal_x(s) - m->x, MID - m->y) < 2000 * Q;
    m->plan = (uint8_t)button;
    act(i, back ? A_OVER : up ? A_HEAD : A_KICK);
    if (back) m->face = (uint8_t)(a + 128);
    if (up && so.b.z > 190 * Q && !back) m->vz = so_min((so.b.z - 180 * Q) / 9 + 100, 260);
    m->t = (int16_t)(back ? 8 : 3);
    if (button == IN_SHOOT && so_far(goal_x(s) - m->x, MID - m->y) < 3000 * Q) {
        int aim = m->mate < 0 ? so_rand(3) - 1 : aim_of(i);
        kick_shot(i, back ? 84 : up ? 34 + so_rand(20) : 58 + so_rand(26), aim);
        if (up && !back) so.b.vx = so.b.vx * 3 / 4, so.b.vy = so.b.vy * 3 / 4, so.b.vz = so_min(so.b.vz, 60);
    } else if (button == IN_PASS) {
        kick_pass(i, m->mate < 0 ? -1 : m->way);
    } else {
        int q = m->mate < 0 ? (way_of(s) > 0 ? 0 : 128) : m->way;
        ball_go(i, q, 360, 190, 0);
    }
    so_sound(SO_HEAD);
    m->plan = 0;
}
static void carry(int i)                        /* the computer has the ball */
{
    struct man *m = &so.m[i];
    int s = team_of(i), w = way_of(s), gx = goal_x(s), d = so_far(gx - m->x, MID - m->y) / Q, lv = human(s) ? 2 : so.level;
    int close = 1 << 30, who = -1, front = 1 << 30;
    for (int k = 0; k < 11; k++) {
        struct man *o = &so.m[(!s) * 11 + k];
        int q = dist((!s) * 11 + k, m->x, m->y);
        if (o->off) continue;
        if (q < close) close = q, who = (!s) * 11 + k;
        if ((o->x - m->x) * w > 0) front = so_min(front, q);
    }
    if (!m->think) {
        m->think = (int16_t)(20 - lv * 3 + so_rand(14));
        int off = so_abs(m->y - MID) / Q, chance = 0;
        if (d < 2700) chance = (2700 - d) / 22 + so.s[s].shot * 2 - off / 50;
        if (d < 1500 && off < 900) chance += 42;
        if (close < 200 * Q && d < 2000) chance += 14;
        if (so_rand(100) < chance && ahead(s, m->x) < PL - 150 * Q) {
            int gk = so.m[(!s) * 11].y;
            plan(i, IN_SHOOT, gk > MID + 40 * Q ? 192 : gk < MID - 40 * Q ? 64 : so_rand(2) ? 64 : 192, 30 + so_rand(40) + d / 60, 0);
            return;
        }
        if (ahead(s, m->x) > PL - 1900 * Q && off > 1500 && so_rand(100) < 46) { plan(i, IN_LOB, -1, 50, 0); return; }
        int want = close < 260 * Q ? 62 : front > 900 * Q ? 7 : 26;
        if (so_rand(100) < want) {
            int j = best_mate(i, -1, false);
            if (j >= 0) { plan(i, IN_PASS, so_angle(so.m[j].x - m->x, so.m[j].y - m->y), 0, j); return; }
            if (close < 260 * Q && so_rand(100) < 40 && (j = best_mate(i, -1, true)) >= 0) { plan(i, IN_LOB, so_angle(so.m[j].x - m->x, so.m[j].y - m->y), 50, j); return; }
            if (ahead(s, m->x) < 2200 * Q && close < 200 * Q) { plan(i, IN_SHOOT, w > 0 ? 0 : 128, 70, 0); return; }
        }
        /* along, and round whoever is in the way */
        int a = so_angle(gx - m->x, (d > 2600 ? (m->y * 3 + MID) / 4 : MID) - m->y);
        if (who >= 0 && close < 520 * Q) {
            int b = so_angle(so.m[who].x - m->x, so.m[who].y - m->y), t = so_turn(b, a);
            if (so_abs(t) < 46) a = (b + (t >= 0 ? 46 : -46)) & 255;
        }
        m->way = (uint8_t)a;
        m->hurry = front > 420 * Q && so_rand(3) > 0;
    }
    int x = m->x + so_cos(m->way) * 4 * Q / 10, y = m->y + so_sin(m->way) * 4 * Q / 10;
    if (y < 130 * Q || y > PW - 130 * Q) y = so_clip(y, 200 * Q, PW - 200 * Q), x = m->x + w * 1000 * Q;
    if (ahead(s, x) > PL - 100 * Q) x = gx - w * 120 * Q, y = m->y + (MID > m->y ? 900 : -900) * Q;
    move_to(i, x, y, m->hurry);
}
static void alone(int i)
{
    struct man *m = &so.m[i];
    int s = team_of(i), x, y, lv = human(s) ? 2 : so.level;
    if (!free_to(i)) return;
    if (so.b.owner == i) { carry(i); return; }
    bool ours = so.b.owner >= 0 ? team_of(so.b.owner) == s : so.b.by == s, loose = so.b.owner < 0;
    int near = dist(i, so.b.x, so.b.y);
    /* in the air, and within reach */
    if (loose && !m->cool && so.b.z > 80 * Q && so.b.z < 235 * Q && near < 95 * Q && so.phase == PH_PLAY) {
        int d = so_far(goal_x(s) - m->x, MID - m->y);
        m->mate = -1;
        header(i, d < 1700 * Q ? IN_SHOOT : so_rand(3) && ahead(s, m->x) > PL / 3 ? IN_PASS : IN_LOB);
        return;
    }
    if (loose) {
        int mx, my, n = meet(i, &mx, &my), rank = 0;
        for (int k = 1; k < 11; k++) {
            int j = s * 11 + k, a, b;
            if (j != i && !so.m[j].off && free_to(j) && dist(j, so.b.x, so.b.y) < near + 900 * Q && (a = meet(j, &a, &b), a < n || (a == n && j < i))) rank++;
        }
        if (so.target == i || m->chase || rank == 0 || (rank == 1 && !ours && near < 1500 * Q)) {
            if (so.b.z > 0 && so.target == i && m->chase > 30 && near > 800 * Q) { move_to(i, mx, my, true); return; }
            move_to(i, mx, my, n > 12);
            return;
        }
    }
    home_of(i, &x, &y);
    int w = way_of(s);
    if (!ours || loose) {
        int rank = press_rank(i);
        if (!loose && !ours) {
            struct man *o = &so.m[so.b.owner];
            bool helped = human(s);             /* whoever is steered sees to it; the rest keep their places */
            if (rank == 0 || (rank == 1 && near < 1400 * Q)) {
                int lead = rank ? 420 * Q : so_min(near / 3, 260 * Q), gx = own_x(s);
                int gy = MID, d = so_max(so_far(gx - o->x, gy - o->y) / 256, 1);
                x = o->x + o->vx * 10 + (gx - o->x) / d * (lead / 256), y = o->y + o->vy * 10 + (gy - o->y) / d * (lead / 256);
                if (helped && rank == 0 && near < 300 * Q) x += (gx - o->x) / d * Q;
                move_to(i, x, y, near > 330 * Q || lv > 1);
                if (rank == 0 && near < 210 * Q && !m->think && !m->cool) {
                    m->think = (int16_t)(26 - lv * 4);
                    int a = so_angle(so.b.x + so.b.vx * 8 - m->x, so.b.y + so.b.vy * 8 - m->y), from = so_abs(so_turn(o->face, a));
                    bool box = in_box(s, m->x, m->y);
                    if (so_rand(100) < 8 + lv * 2 && (from > 60 || so_rand(2)) && !(box && so_rand(6)) && !(m->yellow && so_rand(3))) slide(i, a);
                }
                return;
            }
            /* goal side of somebody */
            int best = -1, far = 1300 * Q;
            for (int k = 1; k < 11; k++) {
                struct man *q = &so.m[(!s) * 11 + k];
                int dd = so_far(q->x - x, q->y - y);
                if (!q->off && dd < far) far = dd, best = (!s) * 11 + k;
            }
            if (best >= 0 && ahead(s, so.b.x) < PL * 2 / 3) x = (x + so.m[best].x - w * 200 * Q) / 2, y = (y * 2 + so.m[best].y * 3) / 5;
        }
    } else if (i % 11 > 3) {                    /* somebody else has it: get free */
        if (m->run) {
            m->run--;
            x = m->x + w * 900 * Q, y = m->y + (so_abs(m->y - MID) > 900 * Q ? 0 : (i & 1 ? 180 : -180)) * Q;
        } else if (i % 11 > 5 && so_rand(260) == 0) m->run = (uint8_t)(70 + so_rand(70));
        if (ahead(s, so.b.x) > PL - 2400 * Q && i % 11 > 7 && so_abs(so.b.y - MID) > 1000 * Q)   /* a cross may come */
            x = goal_x(s) - w * (620 + (i % 3) * 260) * Q, y = MID + ((i % 3) - 1) * 420 * Q;
        int close = nearest(!s, x, y, false);
        if (dist(close, x, y) < 320 * Q) y += (so.m[close].y > y ? -240 : 240) * Q;
    }
    if (so.offside && ours) { int line = last_line(s) - 60 * Q; if (ahead(s, x) > line) x = own_x(s) + w * line; }
    move_to(i, so_clip(x, 60 * Q, PL - 60 * Q), so_clip(y, 60 * Q, PW - 60 * Q), so_far(x - m->x, y - m->y) > 900 * Q || m->run);
}

/* ---- somebody steers ---- */
static int pushed(int in)                       /* the way the stick goes, as it is on the picture: 0 to 255, or -1 */
{
    int dx = !!(in & IN_R) - !!(in & IN_L), dy = !!(in & IN_D) - !!(in & IN_U);
    if (!dx && !dy) return -1;
    return so_angle(dx - dy, dx + dy);          /* along the pitch is up and to the right */
}
static void steer(int s, int in)
{
    int i = so.cur[s], way = pushed(in), hit = in & ~so.were[s], let = so.were[s] & ~in;
    struct man *m = &so.m[i];
    so.were[s] = (uint8_t)in;
    if (so.b.owner < 0 && so.b.last >= 0 && team_of(so.b.last) == s && so.after[s] > 0 && so.b.owner < 0) {      /* bend it */
        so.after[s]--;
        if (way >= 0 && so_abs(so.b.vx) + so_abs(so.b.vy) > 300) {
            int a = so_angle(so.b.vx, so.b.vy), t = so_turn(a, way);
            if (so_abs(t) > 12 && so_abs(t) < 116) {
                int p = (a + (t > 0 ? 64 : -64)) & 255;
                so.b.vx += so_cos(p) * 5 / 4096, so.b.vy += so_sin(p) * 5 / 4096;
            } else if (so_abs(t) >= 116) so.b.vz += 5;                  /* lean back */
            else so.b.vz -= 4;
        }
    }
    if (m->off || !free_to(i)) {
        if (so.charge[s] && m->act != A_KICK) so.charge[s] = 0;
        if (m->act == A_KICK && m->plan && way >= 0) m->way = (uint8_t)way, m->mate = 1;
        if (so.b.owner != i && !m->plan && (hit & IN_PASS) && so.b.owner < 0) so.cur[s] = (int8_t)nearest(s, so.b.x, so.b.y, false);
        return;
    }
    if (way >= 0) move_to(i, m->x + so_cos(way) * Q / 4, m->y + so_sin(way) * Q / 4, in & IN_SPRINT);
    else if (so.b.owner < 0 && so.target == i) { int x, y; meet(i, &x, &y); move_to(i, x, y, true); }          /* goes to meet it by itself */
    else m->vx = m->vx * 222 / 256, m->vy = m->vy * 222 / 256;
    if (way >= 0 && so.b.owner < 0 && so.target == i && so.m[i].chase) {                                      /* pushed roughly the right way: help a little */
        int x, y, a; meet(i, &x, &y), a = so_angle(x - m->x, y - m->y);
        if (so_abs(so_turn(a, way)) < 34) move_to(i, x, y, true);
    }
    if (so.b.owner == i) {
        if (hit & IN_PASS) { plan(i, IN_PASS, way >= 0 ? way : m->face, 0, 0), so.charge[s] = 0; return; }
        if (hit & IN_LOB) { plan(i, IN_LOB, way >= 0 ? way : m->face, 50, 0), so.charge[s] = 0; return; }
        if (in & IN_SHOOT && (so.charge[s] || hit & IN_SHOOT)) so.charge[s] = (int16_t)so_min(so.charge[s] + 3, 100);
        if (so.charge[s] && ((let & IN_SHOOT) || so.charge[s] >= 100)) {
            plan(i, IN_SHOOT, way, so_max(so.charge[s], 18), 0), m->mate = (int8_t)(way < 0 ? 1 : 1), m->way = (uint8_t)(way < 0 ? so_angle(goal_x(s) - m->x, 0) : way);
            so.charge[s] = 0, so.after[s] = 46;
        }
        return;
    }
    so.charge[s] = 0;
    bool reach = so.b.owner < 0 && !m->cool && dist(i, so.b.x + so.b.vx * 4, so.b.y + so.b.vy * 4) < 150 * Q;
    if (reach && so.b.z > 55 * Q && so.b.z < 270 * Q && (hit & (IN_SHOOT | IN_PASS | IN_LOB))) {
        m->mate = (int8_t)(way < 0 ? -1 : 1), m->way = (uint8_t)so_max(way, 0);
        header(i, hit & IN_SHOOT ? IN_SHOOT : hit & IN_PASS ? IN_PASS : IN_LOB), so.after[s] = 40;
        return;
    }
    if (reach && so.b.z <= 55 * Q && (hit & (IN_SHOOT | IN_PASS | IN_LOB))) {          /* first time */
        plan(i, hit & IN_SHOOT ? IN_SHOOT : hit & IN_PASS ? IN_PASS : IN_LOB, way >= 0 ? way : m->face, 58, 0), m->t = 2, so.after[s] = 46;
        return;
    }
    if (hit & IN_PASS) {                        /* the next one, please */
        int best = -1, near = 1 << 30, x, y, z;
        ball_in(18, &x, &y, &z);
        for (int k = 1; k < 11; k++) {
            int j = s * 11 + k, d = dist(j, x, y) + ((so.m[j].x - so.b.x) * way_of(s) > 0 ? 250 * Q : 0);
            if (j != i && !so.m[j].off && d < near) near = d, best = j;
        }
        if (best >= 0) so.cur[s] = (int8_t)best;
    } else if (hit & (IN_SHOOT | IN_LOB))
        slide(i, way >= 0 ? way : m->face);
}
static void choose(int s)                       /* who is steered, when nobody has asked */
{
    if (!human(s)) return;
    int o = so.b.owner;
    if (o >= 0 && team_of(o) == s && !is_keeper(o)) { so.cur[s] = (int8_t)o; return; }
    if (so.target >= 0 && team_of(so.target) == s && !is_keeper(so.target)) { so.cur[s] = so.target; return; }
    if (so.m[so.cur[s]].off || (so.t % 24 == 0 && so.b.owner < 0)) {
        int j = nearest(s, so.b.x, so.b.y, false);
        if (so.m[so.cur[s]].off || dist(so.cur[s], so.b.x, so.b.y) > dist(j, so.b.x, so.b.y) + 700 * Q) so.cur[s] = (int8_t)j;
    } else if (o >= 0 && team_of(o) != s && so.t % 40 == 0) {
        int j = nearest(s, so.b.x, so.b.y, false);
        if (dist(so.cur[s], so.b.x, so.b.y) > dist(j, so.b.x, so.b.y) + 1400 * Q) so.cur[s] = (int8_t)j;
    }
}

/* ---- the ball ---- */
static void offside_now(int who)
{
    int s = team_of(who);
    struct man *m = &so.m[who];
    so_sound(SO_WHISTLE), so_said(SAY_OFFSIDE, s, who);
    stop_for(PH_FREE, !s, so_clip(m->x, 60 * Q, PL - 60 * Q), so_clip(m->y, 60 * Q, PW - 60 * Q), 90);
}
static void out_at_side(void)
{
    int s = so.b.by == 0;
    so_said(SAY_THROW, s, -1);
    stop_for(PH_THROW, s, so_clip(so.b.x, 100 * Q, PL - 100 * Q), so.b.y < MID ? 0 : PW, 50);
}
static void out_at_end(void)
{
    int end = so.b.x > PL / 2 ? PL : 0, def = own_x(0) == end ? 0 : 1;
    so_sound(SO_WHISTLE);
    if (so.b.by == def) {
        so.s[!def].corners++;
        so_said(SAY_CORNER, !def, -1);
        stop_for(PH_CORNER, !def, end ? PL - 30 * Q : 30 * Q, so.b.y < MID ? 30 * Q : PW - 30 * Q, 80);
    } else {
        if (so.kicked && so_abs(so.b.y - MID) < 900 * Q) so_sound(SO_OOH), so_said(SAY_WIDE, !def, so.b.last);
        else so_said(SAY_GOALKICK, def, -1);
        stop_for(PH_GOALKICK, def, end ? PL - 550 * Q : 550 * Q, so.b.y < MID ? MID - 500 * Q : MID + 500 * Q, 80);
    }
    so.kicked = 0;
}
static void bounce_off(int cx, int cy, int r)   /* a post */
{
    int dx = so.b.x - cx, dy = so.b.y - cy, d = so_far(dx, dy);
    if (d >= r || so.b.z > GOAL_H || !d) return;
    int a = so_angle(dx, dy), nx = so_cos(a), ny = so_sin(a), in = (so.b.vx * nx + so.b.vy * ny) / 4096;
    so.b.x = cx + nx * r / 4096, so.b.y = cy + ny * r / 4096;
    if (in < 0) {
        so.b.vx -= nx * in / 4096 * 17 / 10, so.b.vy -= ny * in / 4096 * 17 / 10;
        so_sound(SO_POST), so.hitpost = 30;
        if (so.phase == PH_PLAY || so.phase == PH_SHOOTOUT) so_sound(SO_OOH), so_said(SAY_POST, so.b.by, so.b.last);
    }
}
static void ball_step(void)
{
    int o = so.b.owner;
    if (o >= 0) {                               /* at somebody's feet, or in somebody's arms */
        struct man *m = &so.m[o];
        so.b.x = so_clip(so.b.x, -300 * Q, PL + 300 * Q);
        if (m->act == A_HOLD || m->act == A_LOW || m->act == A_UP || (is_keeper(o) && so.b.keep == o)) {
            so.b.x = m->x + so_cos(m->face) * 26 * Q / 4096, so.b.y = m->y + so_sin(m->face) * 26 * Q / 4096, so.b.z = m->z + (m->act == A_LOW ? 30 : m->act == A_UP ? 210 : 112) * Q;
            so.b.vx = m->vx, so.b.vy = m->vy, so.b.vz = 0;
            return;
        }
        int v = so_far(m->vx, m->vy), beat = so_sin(m->legs / 16), lead = (34 + v * 20 / 100) * Q + (v > 60 ? (beat + 4096) * v / 4096 * Q / 20 : 0);
        int x = m->x + so_cos(m->face) * lead / 4096, y = m->y + so_sin(m->face) * lead / 4096;
        so.b.vx = (x - so.b.x) * 5 / 16, so.b.vy = (y - so.b.y) * 5 / 16;
        int q = so_far(so.b.vx, so.b.vy);
        if (q > 330) so.b.vx = so.b.vx * 330 / q, so.b.vy = so.b.vy * 330 / q;
        so.b.z = so.b.vz = 0;
    }
    so.b.x += so.b.vx, so.b.y += so.b.vy, so.b.z += so.b.vz;
    int v = so_far(so.b.vx, so.b.vy);
    so.b.roll = (uint8_t)(so.b.roll + v / 26 + (v > 8));
    if (o >= 0) return;
    if (so.b.curl && v > 60) {
        int a = (so_angle(so.b.vx, so.b.vy) + 64) & 255;
        so.b.vx += so_cos(a) * so.b.curl / 4096, so.b.vy += so_sin(a) * so.b.curl / 4096;
    }
    if (so.b.z || so.b.vz) {
        so.b.vz -= GRAVITY;
        so.b.vx -= so.b.vx / 260, so.b.vy -= so.b.vy / 260;
        if (so.b.z <= 0) {
            so.b.z = 0, so.b.curl = 0;
            if (so.b.vz < -130) { if (so.b.vz < -230) so_sound(SO_BOUNCE); so.b.vz = -so.b.vz * (so.wet ? 48 : 58) / 100, so.b.vx = so.b.vx * 86 / 100, so.b.vy = so.b.vy * 86 / 100; }
            else so.b.vz = 0;
        }
    } else if (v) {
        int slow = so.wet ? 2 : 3;
        int k = so_max(v - slow, 0);
        so.b.vx = so.b.vx * k / v, so.b.vy = so.b.vy * k / v;
    }
    if (so.kicked) so.kicked--;
    if (so.hitpost) so.hitpost--;
    /* the goals */
    for (int e = 0; e < 2; e++) {
        int gx = e ? PL : 0, w = e ? 1 : -1, in = (so.b.x - gx) * w;
        if (so_abs(so.b.x - gx) < 60 * Q) bounce_off(gx, MID - GOAL_W, 17 * Q), bounce_off(gx, MID + GOAL_W, 17 * Q);
        if (so_abs(so.b.x - gx) < 20 * Q && so_abs(so.b.y - MID) < GOAL_W && so_abs(so.b.z - GOAL_H) < 17 * Q && so.hitpost < 20 && in < 0 + 20 * Q) {
            so.b.vx = -so.b.vx * 6 / 10, so.b.vz = so.b.z > GOAL_H ? so_abs(so.b.vz) / 2 + 60 : -so_abs(so.b.vz) / 2 - 60;
            so.b.x = gx - w * 20 * Q * (so.b.vx * w < 0 ? 1 : -1);
            so.hitpost = 30, so_sound(SO_POST), so_sound(SO_OOH);
            if (so.phase == PH_PLAY) so_said(SAY_POST, so.b.by, so.b.last);
        }
        bool between = so_abs(so.b.y - MID) < GOAL_W && so.b.z < GOAL_H;
        if (in > 11 * Q && in < 230 * Q && so_abs(so.b.y - MID) < GOAL_W + 10 * Q && so.b.z < GOAL_H) {      /* in the net */
            int deep = 190 * Q - so.b.z * 90 / 244;
            if (in > deep) {
                if (so.b.vx * w > 120) { so.net_x = gx + w * deep, so.net_y = so.b.y, so.net_z = so.b.z, so.net_t = 50; }
                so.b.x = gx + w * deep, so.b.vx = -so.b.vx / 8, so.b.vy /= 3, so.b.vz = so_min(so.b.vz, 0) / 2;
            }
            if (so_abs(so.b.y - MID) > GOAL_W - 20 * Q) so.b.y = MID + (so.b.y > MID ? 1 : -1) * (GOAL_W - 20 * Q), so.b.vy = -so.b.vy / 5;
        }
        if (so.phase == PH_PLAY && in > 11 * Q && between && in < 320 * Q) { goal(own_x(0) == gx ? 1 : 0); return; }
    }
    if (so.phase == PH_PLAY) {
        if (so.b.x < -11 * Q || so.b.x > PL + 11 * Q) out_at_end();
        else if (so.b.y < -11 * Q || so.b.y > PW + 11 * Q) out_at_side();
    }
    so.b.x = so_clip(so.b.x, -480 * Q, PL + 480 * Q), so.b.y = so_clip(so.b.y, -480 * Q, PW + 480 * Q);
    if (so.b.x == -480 * Q || so.b.x == PL + 480 * Q) so.b.vx = -so.b.vx / 3;                /* the boards */
    if (so.b.y == -480 * Q || so.b.y == PW + 480 * Q) so.b.vy = -so.b.vy / 3;
}

/* ---- who gets it ---- */
static void contest(void)
{
    int o = so.b.owner;
    for (int i = 0; i < MEN; i++) {             /* hands first */
        struct man *m = &so.m[i];
        if (!is_keeper(i) || o == i) continue;
        int s = team_of(i);
        bool dive = m->act == A_DIVE_L || m->act == A_DIVE_R, up = m->act == A_UP || m->act == A_LOW;
        if ((dive || up || (free_to(i) && !m->cool)) && in_box(s, so.b.x, so.b.y)) {
            int bx = so.b.x - m->x, by = so.b.y - m->y, d;
            int side = (m->act == A_DIVE_R ? 1 : -1) * way_of(s);
            if (dive) by = (by * side) < 0 ? by : so_max(0, so_abs(by) - 125 * Q);              /* stretched out */
            d = so_far(bx * 3 / 4, by);
            if (d < (dive ? 62 : 70) * Q && so.b.z < (dive ? 215 : 255) * Q && !(o >= 0 && !up)) {
                int v = so_far(so.b.vx, so.b.vy);
                if (so.b.last == i && m->cool) continue;
                if (o < 0 && so.b.last >= 0 && team_of(so.b.last) == s && v < 260 && !in_box(s, m->x, m->y)) continue;
                if (so.kicked && team_of(so.b.last) != s) so.s[!s].on++, so_sound(SO_SAVE), so_sound(SO_OOH), so_said(SAY_SAVE, s, i);
                bool sticks = v < 300 || so_rand(100) < 30 + so.s[s].keeper * 5 - (dive ? 24 : 0);
                so.kicked = 0;
                if (sticks) {
                    have(i), so.b.keep = (int8_t)i;
                    if (!dive) act(i, A_HOLD);
                    m->think = 70, so.wait = 0;
                } else {
                    so.b.last = (int8_t)i, so.b.by = (int8_t)s, so.b.owner = -1;
                    if (so_rand(100) < (so_abs(so.b.y - MID) > 180 * Q ? 62 : 25)) so.b.vx = -way_of(s) * (110 + so_rand(60)), so.b.vy = (so.b.y > MID ? 1 : -1) * (190 + so_rand(110));       /* round the post */
                    else so.b.vx = -so.b.vx * 3 / 10, so.b.vy = so.b.vy / 3 + (so_rand(2) ? 1 : -1) * (120 + so_rand(140));
                    so.b.vz = 130 + so_rand(160), so.b.curl = 0;
                    m->cool = 24;
                }
                return;
            }
        }
    }
    if (o >= 0 && is_keeper(o) && so.b.keep == o) return;
    if (so.b.z > 75 * Q) return;
    int best = -1, near = 1 << 30;
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        int s = team_of(i), d = dist(i, so.b.x, so.b.y);
        if (m->off || i == o) continue;
        if (m->act == A_SLIDE && m->t < 30) {   /* a boot arrives */
            int fx = m->x + so_cos(m->face) * 78 * Q / 4096, fy = m->y + so_sin(m->face) * 78 * Q / 4096, f = so_min(so_far(fx - so.b.x, fy - so.b.y), d);
            if (o >= 0 && team_of(o) == s) continue;
            if (!m->run && f < 72 * Q && so.b.z < 45 * Q) {
                m->run = 1;
                if (o >= 0) { int q = o; so.m[q].cool = 40; if (dist(q, m->x, m->y) < 130 * Q && so_rand(2)) act(q, A_FALL), so.m[q].vz = 60; }
                so.b.owner = -1, so.b.last = (int8_t)i, so.b.by = (int8_t)s, so.target = -1, so.b.keep = -1;
                int a = (m->face + so_rand(41) - 20) & 255;
                so.b.vx = so_cos(a) * 210 / 4096 + m->vx / 3, so.b.vy = so_sin(a) * 210 / 4096 + m->vy / 3, so.b.vz = so_rand(60);
                so_sound(SO_TACKLE), so_said(SAY_TACKLE, s, i);
                return;
            }
            if (!m->run && o >= 0 && dist(o, fx, fy) < 48 * Q) {                 /* missed it, but not him */
                int from = so_abs(so_turn(so.m[o].face, m->face));
                m->run = 1;
                so_sound(SO_TACKLE);
                foul(i, o, from < 44);
                return;
            }
            continue;
        }
        if (!free_to(i) || m->cool) continue;
        if (o < 0) { if (d < near) near = d, best = i; continue; }
        if (team_of(o) == s || is_keeper(i)) continue;
        if (d < 62 * Q) {                       /* shoulder to shoulder */
            int us = so.s[s].tackle + (human(s) ? 1 : so.level - 1) + (steered(i) ? 3 : 0), them = so.s[!s].skill + (so_far(so.m[o].vx, so.m[o].vy) > top_speed(o) ? -2 : 1);
            if (so_rand(1000) < 24 + (us - them) * 5) {
                so.m[o].cool = 34, so.m[o].think = 0;
                so_sound(SO_TACKLE);
                have(i), m->cool = 0, m->think = 6;
                return;
            }
        }
    }
    if (o < 0 && best >= 0) {
        int v = so_far(so.b.vx - so.m[best].vx, so.b.vy - so.m[best].vy), s = team_of(best), r = so.target == best ? 92 : 70;
        if (near < r * Q) {
            if (v > 520 && so.target != best && so_rand(100) > 12) {             /* too hard to hold: it comes off a shin */
                if (near < 46 * Q && so_rand(3) == 0) {
                    so.b.vx = so.b.vx / 3 + so_rand(160) - 80, so.b.vy = so.b.vy / 3 + so_rand(160) - 80, so.b.vz = so_rand(140), so.b.last = (int8_t)best, so.b.by = (int8_t)s, so.kicked = 0;
                    so.m[best].cool = 14;
                    so_sound(SO_KICK);
                }
                return;
            }
            if (so.offside_of == s && (so.offs >> (best % 11) & 1)) { offside_now(best); return; }
            so.kicked = 0;
            have(best);
            so.m[best].think = (int16_t)(8 + so_rand(10));
        }
    }
}
static void hold_ball(int i, int in)            /* the goalkeeper has it in his hands */
{
    struct man *m = &so.m[i];
    int s = team_of(i), hit = in & ~so.were[s];
    if (human(s)) so.were[s] = (uint8_t)in;
    if (m->act != A_HOLD) { if (m->act == A_MOVE || m->act == A_LOW || m->act == A_UP) act(i, A_HOLD), m->vx = m->vy = 0; if (m->act != A_HOLD) return; }
    m->vx = m->vy = 0;
    turn_to(m, way_of(s) > 0 ? 0 : 128, 4);
    int way = human(s) ? pushed(in) : -1, b = 0;
    if (human(s) && m->t > 14 && hit & (IN_PASS | IN_SHOOT | IN_LOB)) b = hit & IN_PASS ? IN_PASS : IN_LOB;
    if (!b && m->t > (human(s) ? 260 : 80)) b = so_rand(3) ? IN_PASS : IN_LOB;
    if (!b) return;
    so.b.keep = -1;
    so.b.x = m->x + way_of(s) * 60 * Q, so.b.y = m->y;
    if (b == IN_PASS) {
        so.b.z = 60 * Q, act(i, A_BOWL), m->t = 12;
        int j = best_mate(i, way, false);
        if (j < 0) j = nearest(s, m->x + way_of(s) * 1800 * Q, m->y, false);
        int d = dist(j, so.b.x, so.b.y);
        ball_go(i, miss(i, so_angle(so.m[j].x - so.b.x, so.m[j].y - so.b.y), 1), roll_speed(d), 60, 0);
        so.target = (int8_t)j, so.m[j].chase = 90;
    } else {
        so.b.z = 70 * Q, act(i, A_KICK), m->t = KICK_AT;
        int a = way >= 0 ? way : 0, x = own_x(s) + way_of(s) * (5600 + so_rand(900)) * Q, y = way >= 0 ? MID + so_sin(a) * 2000 / 4096 * Q : MID + (so_rand(3000) - 1500) * Q;
        kick_to(i, x, y, 124, 3), so_sound(SO_HARD);
    }
    so.offs = 0, so.offside_of = -1;
    m->cool = 40;
}

/* ---- while it is stopped ---- */
static void places(void)                        /* everybody goes where they should for this */
{
    int s = so.taker_side, w = way_of(s);
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        int t = team_of(i), k = i % 11, x, y;
        if (m->off || !free_to(i) || i == so.taker) continue;
        so.b.owner = -1;
        home_of(i, &x, &y);
        if (so.phase == PH_KICKOFF) continue;
        if (so.phase == PH_CORNER) {
            if (k == 0) x = own_x(t) + way_of(t) * 80 * Q, y = MID;
            else if (t == s && k > 3) { static const int16_t at[7][2] = { { 1500, -700 }, { 2100, 300 }, { 1700, 900 }, { 1250, 250 }, { 900, -420 }, { 700, 120 }, { 1050, 520 } }; x = goal_x(s) - w * at[k - 4][0] * Q, y = MID + at[k - 4][1] * Q; }
            else if (t != s && k < 9) { static const int16_t at[8][2] = { { 90, -340 }, { 90, 340 }, { 620, 0 }, { 780, -380 }, { 640, 430 }, { 1000, 180 }, { 1350, -240 }, { 1500, 700 } }; x = own_x(t) + way_of(t) * at[k - 1][0] * Q, y = MID + at[k - 1][1] * Q; }
        } else if (so.phase == PH_GOALKICK) {
            if (t != s && in_box(s, x, y)) x = own_x(s) + w * 1900 * Q;
            if (!k && t != s) { }
        } else if (so.phase == PH_PEN || so.phase == PH_SHOOTOUT) {
            if (!k && t != s) x = own_x(t) + way_of(t) * 20 * Q, y = MID;
            else if (so.phase == PH_SHOOTOUT) pen_place(i, &x, &y);
            else if (k && ahead(s, x) > PL - 2150 * Q) x = goal_x(s) - w * (2150 + (k % 3) * 120) * Q, y = MID + (k * 260 - 1400) * Q;
        } else if (so.phase == PH_FREE) {
            int d = so_far(goal_x(s) - so.sx, MID - so.sy);
            if (t != s && d < 3000 * Q && k > 3 && k < 8) {                     /* the wall */
                int a = so_angle(own_x(t) - so.sx, MID - so.sy), p = (a + 64) & 255, off = (k - 5) * 62 - 31;
                x = so.sx + so_cos(a) / 4 * 915 * Q / 1024 + so_cos(p) / 4 * off * Q / 1024, y = so.sy + so_sin(a) / 4 * 915 * Q / 1024 + so_sin(p) / 4 * off * Q / 1024;
            } else if (t != s && so_far(x - so.sx, y - so.sy) < 915 * Q && k) x -= way_of(t) * 950 * Q;
        } else if (so.phase == PH_THROW) {
            if (t == s && k > 3 && so_abs(x - so.sx) < 2200 * Q) x = (x + so.sx) / 2, y = (y * 2 + so.sy) / 3;
            if (so_far(x - so.sx, y - so.sy) < 300 * Q) y += (so.sy ? -350 : 350) * Q;
        }
        if (k && so.offside && t == s && so.phase != PH_CORNER && so.phase != PH_THROW && so.phase != PH_SHOOTOUT) { int l = last_line(s); if (ahead(s, x) > l) x = own_x(s) + w * (l - 60 * Q); }
        move_to(i, x, y, so_far(x - m->x, y - m->y) > 500 * Q);
        if (so_far(m->vx, m->vy) < 30) turn_to(m, so_angle(so.sx - m->x, so.sy - m->y), 6);
    }
}
static void restart(int in0, int in1)
{
    int s = so.taker_side, w = way_of(s), ph = so.phase;
    if (so.taker < 0) {
        so.taker = (int8_t)(ph == PH_GOALKICK ? s * 11 : ph == PH_PEN ? shooter(s) : ph == PH_KICKOFF ? s * 11 + 10 : nearest(s, so.sx, so.sy, false));
        if (so.m[so.taker].off) so.taker = (int8_t)shooter(s);
    }
    struct man *m = &so.m[so.taker];
    if (human(s)) so.cur[s] = so.taker % 11 ? so.taker : so.cur[s];
    places();
    so.dead++;
    if (so.wait > 0) {
        so.wait--;
        struct man *g = &so.m[!s * 11];
        if ((ph == PH_PEN || ph == PH_SHOOTOUT) && so.wait == 26 && !g->off && so_far(own_x(!s) + way_of(!s) * 20 * Q - g->x, MID - g->y) > 60 * Q) {
            if (so.dead < 480) so.wait = 27;    /* nobody kicks until there is a keeper */
            else g->x = own_x(!s) + way_of(!s) * 20 * Q, g->y = MID, g->vx = g->vy = 0;
        }
        if (so.b.x > -470 * Q && so.wait > 26) so.b.vx = so.b.vx * 248 / 256, so.b.vy = so.b.vy * 248 / 256, ball_step();
    }
    bool hands = ph == PH_THROW;
    int back = hands ? 30 : ph == PH_CORNER ? 110 : ph == PH_KICKOFF ? 60 : ph == PH_PEN || ph == PH_SHOOTOUT ? 210 : 130;
    int a = ph == PH_CORNER ? so_angle(goal_x(s) - w * 700 * Q - so.sx, MID - so.sy) : hands ? (so.sy ? 192 : 64) : ph == PH_KICKOFF ? (w > 0 ? 0 : 128) : so_angle(goal_x(s) - so.sx, MID - so.sy);
    if (ph == PH_GOALKICK) a = w > 0 ? 0 : 128;
    int tx = so.sx - so_cos(a) * back / 4096 * Q, ty = so.sy - so_sin(a) * back / 4096 * Q;
    if (so.wait <= 26) {                        /* the ball is put down, and its kicker is there */
        so.b.x = so.sx, so.b.y = so.sy, so.b.z = hands ? 205 * Q : 0, so.b.vx = so.b.vy = so.b.vz = so.b.curl = 0;
        if (so.wait == 26 || so_far(tx - m->x, ty - m->y) > 250 * Q) {
            if (so_far(tx - m->x, ty - m->y) > 400 * Q) m->x = tx, m->y = ty;
            m->act = A_MOVE, m->vx = m->vy = m->z = m->vz = 0, m->plan = 0;
        }
        if (!m->plan && m->act == A_MOVE) {
            move_to(so.taker, tx, ty, false);
            if (so_far(tx - m->x, ty - m->y) < 60 * Q) m->vx = m->vy = 0, turn_to(m, a, 12);
        }
        if (hands && m->act == A_MOVE && so.wait < 20) act(so.taker, A_THROW);
        if (m->act == A_THROW && m->t > 9 && !m->plan) m->t = 9;                 /* over the head, and wait */
        if (m->act == A_THROW) m->x = so.sx, m->y = ty;
    } else if (free_to(so.taker)) move_to(so.taker, tx, ty, true);
    if (so.wait > 0) { so.were[0] = (uint8_t)in0, so.were[1] = (uint8_t)in1; return; }
    if (so.phase == PH_KICKOFF && so.dead < 60) return;

    if (ph == PH_PEN || ph == PH_SHOOTOUT) {    /* the keeper may put him off: he cannot spring so far while he does */
        struct man *g = &so.m[!s * 11];
        bool more = human(!s) ? (s ? in0 : in1) & IN_PASS : so.nerves > 0;
        if (!so.nerves) so.nerves = (int16_t)(human(!s) ? more : so_rand(100) < 30 ? 1 : -1), more = so.nerves > 0;
        if (more && !g->off && (g->act == A_MOVE || g->act == A_WOBBLE)) {
            if (g->act == A_MOVE) act(!s * 11, A_WOBBLE);
            g->vx = g->vy = 0, g->face = way_of(!s) > 0 ? 0 : 128;
            so.nerves = (int16_t)so_min(so.nerves + 1, 600);
            if (so.nerves == 30) so_said(SAY_LEGS, !s, !s * 11);
        } else if (g->act == A_WOBBLE) act(!s * 11, A_MOVE);
    }
    int in = human(s) ? (s ? in1 : in0) : 0, hit = in & ~so.were[s], let = so.were[s] & ~in, way = pushed(in), go = 0, power = 50;
    so.were[0] = (uint8_t)in0, so.were[1] = (uint8_t)in1;
    bool pen = ph == PH_PEN || ph == PH_SHOOTOUT, shot = pen || (ph == PH_FREE && so_far(goal_x(s) - so.sx, MID - so.sy) < 3100 * Q);
    if (!m->plan) {
        if (human(s) && so.dead < 1200) {
            if (ph == PH_KICKOFF) { if (hit & (IN_PASS | IN_SHOOT | IN_LOB) || so.dead > 400) go = IN_PASS; }
            else if (shot || ph == PH_GOALKICK || ph == PH_FREE) {
                if (in & IN_SHOOT) so.charge[s] = (int16_t)so_min(so.charge[s] + (pen && so.m[!s * 11].act == A_WOBBLE ? 3 : 2), 100);
                if (so.charge[s] && ((let & IN_SHOOT) || so.charge[s] >= 100)) go = IN_SHOOT, power = so_max(so.charge[s], 20), so.charge[s] = 0;
                else if (!pen && hit & IN_PASS) go = IN_PASS;
                else if (hit & IN_LOB) go = IN_LOB;
                else if (pen && hit & IN_PASS) go = IN_SHOOT, power = 45;
                if (ph == PH_GOALKICK && go == IN_SHOOT) go = IN_LOB;
            } else if (hit & (IN_PASS | IN_LOB | IN_SHOOT)) go = hit & IN_PASS ? IN_PASS : IN_LOB;
        } else if (so.dead > (pen ? 110 : 60) + 20) {
            way = -1;
            if (ph == PH_KICKOFF || ph == PH_THROW) go = IN_PASS;
            else if (ph == PH_CORNER) go = IN_LOB;
            else if (shot) go = IN_SHOOT, way = so_rand(5) == 0 ? (w > 0 ? 0 : 128) : so_rand(2) ? 64 : 192, power = 36 + so_rand(38), go = pen && so_rand(9) == 0 ? IN_LOB : go;
            else go = so_rand(3) ? IN_LOB : IN_PASS;
        }
        if (!go) return;
        m->plan = (uint8_t)go, m->mate = (int8_t)(way < 0 ? -1 : 1), m->way = (uint8_t)so_max(way, 0), m->power = (int16_t)power;
        if (way < 0 && pen) m->mate = 1, m->way = (uint8_t)(w > 0 ? 0 : 128);
        if (!hands) m->act = A_MOVE;
        else m->t = 10;
    }
    if (!hands) {                               /* the run-up */
        int d = so_far(so.sx - m->x, so.sy - m->y);
        if (d > 52 * Q && m->act == A_MOVE) { m->near = 0, move_to(so.taker, so.sx, so.sy, true); return; }
        if (m->act != A_KICK) { act(so.taker, A_KICK), m->face = (uint8_t)a; return; }
        if (m->t < KICK_AT) return;
    } else if (m->t < 16) return;
    int button = m->plan, i = so.taker;
    so.phase = PH_PLAY;
    if (hands) {
        int j = best_mate(i, m->mate < 0 ? -1 : m->way, button == IN_LOB);
        if (j < 0) j = nearest(s, so.sx + w * 500 * Q, so.sy ? so.sy - 600 * Q : 600 * Q, false) == i ? s * 11 + 5 : nearest(s, so.sx + w * 500 * Q, so.sy ? so.sy - 600 * Q : 600 * Q, false);
        int d = so_min(dist(j, so.b.x, so.b.y), 2300 * Q), f = 24 + d / (60 * Q);
        ball_go(i, so_angle(so.m[j].x + so.m[j].vx * f / 2 - so.b.x, so.m[j].y + so.m[j].vy * f / 2 - so.b.y), so_min(d / f, 420), GRAVITY * f / 2 - 205 * Q / f, 0);
        so.target = (int8_t)j, so.m[j].chase = 80, m->y = so.sy ? PW + 20 * Q : -20 * Q;
        so.offs = 0, so.offside_of = -1, m->plan = 0, m->cool = 50;
        return;
    }
    if (ph == PH_SHOOTOUT || ph == PH_PEN) {
        int aim = m->way == (w > 0 ? 0 : 128) ? 0 : aim_of(i), k = (!s) * 11, pw = m->power;
        if (ph == PH_SHOOTOUT) so.phase = PH_SHOOTOUT, so.wait = -1, so.dead = 0;
        if (button == IN_LOB) kick_chip(i), aim = 0;
        else kick_shot(i, pw, aim);
        m->plan = 0, so.kicked = 90;
        int guess = so_rand(3) - 1;
        if (so.chip) guess = so_rand(100) < so_min(20 + so.cheek[s] * 35, 85) ? 0 : so_rand(2) * 2 - 1, so.cheek[s]++;     /* once is cheek; twice is a habit */
        if (human(!s)) { int q = pushed(s ? in0 : in1); guess = q < 0 ? 0 : so_sin(q) > 1400 ? 1 : so_sin(q) < -1400 ? -1 : 0; }
        else if (!so.chip && so_rand(100) < so.level * 7 + so.s[!s].keeper * 2) guess = aim;
        struct man *g = &so.m[k];
        bool legs = g->act == A_WOBBLE;
        g->vx = 0, g->face = way_of(!s) > 0 ? 0 : 128;
        if (legs) act(k, A_MOVE);
        if (guess) g->vy = guess * (legs ? 168 : 175), g->vz = 100 + so_rand(70), act(k, (guess > 0) == (way_of(!s) > 0) ? A_DIVE_R : A_DIVE_L);
        else g->think = 1;
        return;
    }
    if (ph == PH_CORNER) m->mate = (int8_t)(button == IN_PASS ? m->mate : -1);
    do_plan(i);
    if (ph == PH_FREE && button == IN_SHOOT) so.after[s] = 46, so.b.curl = (int16_t)(human(s) ? 0 : (so_rand(2) ? 4 : -4));
    so.offs = 0, so.offside_of = -1;
    if (ph == PH_KICKOFF) so_sound(SO_WHISTLE);
}
static void penalty_done(bool in)
{
    int s = so.turn;
    so.s[s].pens++;
    so.s[s].penbits = (uint8_t)(so.s[s].penbits << 1 | in);
    if (in) so.s[s].held10++;
    so_sound(in ? SO_ROAR : SO_OOH), so_said(in ? SAY_IN : SAY_MISSED, s, so.taker);
    int a = so.s[0].held10, b = so.s[1].held10, na = so.s[0].pens, nb = so.s[1].pens;
    bool over = na <= 5 && nb <= 5 ? a > b + 5 - nb || b > a + 5 - na : na == nb && a != b;
    if (in) act(so.taker, A_CHEER); else act(so.taker, A_SAD);
    if (over) { finish(); return; }
    so.turn = (uint8_t)!so.turn;
    so.dead = -130, so.wait = -1;            /* (a keeper who catches it sets the wait to nothing) */
}
static void shootout(int in0, int in1)
{
    if (so.wait >= 0) { restart(in0, in1); return; }
    if (so.dead < 0) {                          /* between two of them */
        if (++so.dead == 0) next_penalty();
        ball_step();
        return;
    }
    so.dead++;
    places();
    ball_step();
    if (so.net_t == 50) so_sound(SO_NET);
    contest();
    bool in = so.b.x > PL + 11 * Q && so_abs(so.b.y - MID) < GOAL_W && so.b.z < GOAL_H;
    if (in) penalty_done(true);
    else if (so.b.owner >= 0 || so.b.x > PL + 100 * Q || so.dead > 130 || (so.dead > 24 && so.b.vx < 30)) { so.b.owner = -1, so.b.keep = -1; penalty_done(false); }
}
static void party(void)                         /* after a goal */
{
    int who = so.scorer, s = so.taker_side ^ 1, t = 330 - so.wait;
    int cx = goal_x(s) - way_of(s) * 260 * Q, cy = so.m[who].y < MID ? 220 * Q : PW - 220 * Q;
    bool own = team_of(who) != s;
    if (own) who = s * 11 + 9;
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        int x, y;
        if (m->off) continue;
        if (team_of(i) != s || !(i % 11)) {
            home_of(i, &x, &y);
            if (free_to(i)) move_to(i, (m->x * 3 + x) / 4, (m->y * 3 + y) / 4, false), m->vx = m->vx * 3 / 4, m->vy = m->vy * 3 / 4;
            continue;
        }
        int d = dist(i, cx, cy);
        if (i == who) {
            if (m->act == A_MOVE) {
                if (d < 700 * Q || t > 130) act(i, so.ngoals % 3 == 0 ? A_PLANE : so.ngoals % 3 == 1 ? A_KNEES : A_CHEER);
                else move_to(i, cx, cy, true);
            }
        } else if (m->act == A_MOVE && i % 11 > 2) {
            struct man *h = &so.m[who];
            int e = so_far(h->x - m->x, h->y - m->y);
            if (e < 190 * Q) act(i, A_CHEER), m->vx = m->vy = 0;
            else move_to(i, h->x + (i % 3 - 1) * 110 * Q, h->y + (i % 4 - 2) * 80 * Q, true);
        }
    }
}
static void ref_step(void)
{
    struct man *r = &so.ref;
    if (r->act == A_CARD) {
        r->vx = r->vy = 0;
        if (so.sinned >= 0) turn_to(r, so_angle(so.m[so.sinned].x - r->x, so.m[so.sinned].y - r->y), 8);
        if (++r->t > 90) r->act = A_MOVE;
        return;
    }
    int x = so.b.x - 700 * Q * (so.b.x > PL / 2 ? 1 : -1), y = so.b.y + (so.b.y > MID ? -750 : 750) * Q, d = so_far(x - r->x, y - r->y), v = so_min(d / (16 * 8), 165);
    if (d < 250 * Q) v = 0;
    int a = so_angle(x - r->x, y - r->y);
    r->vx += so_clip(so_cos(a) * v / 4096 - r->vx, -9, 9), r->vy += so_clip(so_sin(a) * v / 4096 - r->vy, -9, 9);
    body_step(r, -1);
    if (v < 20) turn_to(r, so_angle(so.b.x - r->x, so.b.y - r->y), 6);
}
static void cat_step(void)                      /* he has every right to be here */
{
    if (so.cat_t == 1 && so.phase == PH_PLAY && so.clock > so.half_len / 4 && so.half == 1 && so_rand(1500) == 0)
        so.cat_t = 2, so.cat_x = so.b.x - 700 * Q, so.cat_y = so.b.y < MID ? -330 * Q : PW + 330 * Q;
    if (so.cat_t < 2) return;
    int x = so.b.x - 260 * Q, y = so.b.y, d = so_far(x - so.cat_x, y - so.cat_y);
    if (so.cat_t > 2) so.cat_t++;
    else if (d < 900 * Q) so.cat_t = 3, so_said(SAY_CAT, -1, -1), so_sound(SO_MEOW);      /* nobody mentions him until he can be seen */
    if (so.cat_t > 620) x = so.cat_x, y = PW + 900 * Q, d = so_far(x - so.cat_x, y - so.cat_y);
    int a = so_angle(x - so.cat_x, y - so.cat_y), v = d < 140 * Q ? 0 : d > 700 * Q && so.cat_t < 620 ? 240 : 128;
    so.cat_dx = (int16_t)(so_cos(a) * v / 4096), so.cat_dy = (int16_t)(so_sin(a) * v / 4096);
    so.cat_x += so.cat_dx, so.cat_y += so.cat_dy;
    if (so.cat_y > PW + 600 * Q) so.cat_t = 0;
}

static void no_ghosts(struct man *m, int ox, int oy)    /* nobody goes through a net: round it, or into it by the front */
{
    for (int e = 0; e < 2; e++) {
        int w = e ? 1 : -1, gx = e ? PL : 0, in = (m->x - gx) * w, was = (ox - gx) * w, dy = m->y - MID, wasy = oy - MID, side = GOAL_W + 24 * Q;
        if (in <= 0 || in >= 230 * Q || so_abs(dy) >= side) continue;
        if (was > 0 && was < 230 * Q && so_abs(wasy) >= side) m->y = MID + (wasy > 0 ? side : -side);          /* from the side */
        else if (was >= 230 * Q) m->x = gx + w * 230 * Q;                       /* from behind */
        else if (was <= 0 && so_abs(dy) > GOAL_W - 30 * Q) m->x = gx;           /* a post */
        else {
            m->y = MID + so_clip(dy, -GOAL_W + 30 * Q, GOAL_W - 30 * Q);
            if (in > 140 * Q) m->x = gx + w * 140 * Q;
        }
    }
}
static void so_step(int in0, int in1)
{
    int32_t from[MEN][2];
    for (int i = 0; i < MEN; i++) from[i][0] = so.m[i].x, from[i][1] = so.m[i].y;
    so.t++;
    if (so.net_t) so.net_t--;
    switch (so.phase) {
    case PH_OVER:
        for (int i = 0; i < MEN; i++) {
            if (so.m[i].act == A_MOVE) so.m[i].vx = so.m[i].vx * 7 / 8, so.m[i].vy = so.m[i].vy * 7 / 8;
            if (team_of(i) == so.champion && so.m[i].act == A_MOVE && so_rand(40) == 0) act(i, so_rand(2) ? A_CHEER : A_PLANE);
            body_step(&so.m[i], i);
        }
        ball_step();
        return;
    case PH_HALF:
        for (int i = 0; i < MEN; i++) if (so.m[i].act == A_MOVE) move_to(i, PL / 2 + (team_of(i) ? 300 : -300) * Q, -200 * Q, false), so.m[i].vx /= 2, so.m[i].vy /= 2;
        if (--so.wait <= 0) {
            so.half++, so.clock = 0, so.added = (int16_t)(so_rand(4) * 60);
            kickoff((so.left + so.half) & 1), line_up();
            so_said(SAY_KICKOFF, -1, -1);
        }
        break;
    case PH_GOAL:
        party();
        ball_step();
        if (--so.wait <= 0) { kickoff(so.taker_side), line_up(); }
        break;
    case PH_SHOOTOUT: shootout(in0, in1); break;
    case PH_PLAY: {
        so.clock++;
        int o = so.b.owner;
        if (so.b.by >= 0 && so.b.last >= 0) so.s[so.b.by].had++;
        bool hands = o >= 0 && is_keeper(o) && so.b.keep == o;
        choose(0), choose(1);
        for (int i = 0; i < MEN; i++) {
            if (so.m[i].off || steered(i)) continue;
            if (is_keeper(i)) {
                if (o == i && so.b.keep != i) { carry(i); continue; }
                keeper(i);
            } else alone(i);
        }
        for (int s = 0; s < 2; s++) {
            int in = s ? in1 : in0;
            if (hands && team_of(o) == s) hold_ball(o, in);
            else if (human(s)) steer(s, in);
        }
        for (int i = 0; i < MEN; i++) if (so.m[i].act == A_KICK && so.m[i].plan && so.m[i].t >= KICK_AT) {
            if (so.b.owner == i || (so.b.owner < 0 && dist(i, so.b.x, so.b.y) < 170 * Q && so.b.z < 110 * Q)) do_plan(i);
            else so.m[i].plan = 0;
        }
        ball_step();
        if (so.phase == PH_PLAY) contest();
        if (so.phase == PH_PLAY && so.clock >= so.half_len + (uint32_t)so.added && !(so.kicked && so.b.owner < 0)) {
            int d = so_min(so.b.x, PL - so.b.x);
            if (d > 2000 * Q || so.clock > so.half_len + (uint32_t)so.added + 600) half_over();
        }
        break; }
    default: restart(in0, in1); break;
    }
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        if (m->off) {                           /* the long walk */
            if (m->act != A_MOVE) m->t = 0, m->act = A_MOVE;
            if (m->y > -310 * Q) move_to(i, m->x, -400 * Q, false);
            else m->vx = m->vy = 0;
        }
        body_step(m, i);
    }
    for (int i = 0; i < MEN; i++)               /* they can't stand in the same place */
        for (int j = i + 1; j < MEN; j++) {
            struct man *a = &so.m[i], *b = &so.m[j];
            int dx = b->x - a->x, dy = b->y - a->y;
            if (so_abs(dx) > 48 * Q || so_abs(dy) > 48 * Q || a->act == A_SLIDE || b->act == A_SLIDE || a->off || b->off) continue;
            int d = so_far(dx, dy);
            if (d < 48 * Q && d > 0) { int p = (48 * Q - d) / 4; a->x -= dx * p / d, a->y -= dy * p / d, b->x += dx * p / d, b->y += dy * p / d; }
        }
    for (int i = 0; i < MEN; i++) no_ghosts(&so.m[i], from[i][0], from[i][1]);
    ref_step();
    cat_step();
}
