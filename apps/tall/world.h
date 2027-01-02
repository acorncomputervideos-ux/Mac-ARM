#pragma once
/*
 * Must Be This Tall: the park itself (original; docs/TALL.md). Whole
 * numbers only, thirty steps to the second, and everything that matters is
 * in W, so that a saved game is W and nothing else. No Toolbox here:
 * tests/host/test_tall.c runs years of it on a PC.
 */
#include "tables.h"
enum { GW = 48, GH = 48, CELLS = GW * GH, FOLK = 300, THINGS = 700, SHOPS = 70, QUEUE = 36, SEATS = 16, LETTERS = 10, TRACKS = 4, PIECES = 150, MONTH = 1800, DAY = 3600, SEC = 30, ONE = 256, LEVEL = 128, TOP = 12 };
enum { N_, E_, S_, W_ };                                        /* ways: up the grid, right, down, left */
static const int8_t way_x[4] = { 0, 1, 0, -1 }, way_y[4] = { -1, 0, 1, 0 };
enum { G_OUT, G_GRASS, G_SAND, G_WATER, G_ROCK, G_TREE, G_ROAD }; /* what the ground is */
enum { PA_NONE, PA_PATH, PA_QUEUE };

struct spot { int16_t x, y; };
struct thing { uint8_t kind, x, y, face; int8_t shop; uint8_t used; };
struct shop {                                                   /* whatever people stand in line for */
    int16_t thing, price, q[QUEUE], in[SEATS];
    uint8_t nq, nin, cond, shut, busy, called;                  /* shut: 1 by the user, 2 broken; called: a fixer is coming */
    uint8_t thrill, queasy, fussed, pad;
    int32_t t;
    int32_t took, took_was;
    uint16_t rides, age;
};
struct track {
    uint8_t used, car, n, done, fail;                           /* fail: where it stopped, and why */
    int16_t thing;
    char way[PIECES];
    int16_t thrill, queasy, fast, drop, loops, air;
};
enum { ST_NONE, ST_WALK, ST_QUEUE, ST_RIDE, ST_SERVED, ST_SIT, ST_SICK, ST_LEAVE, ST_IDLE, ST_JOB, ST_DOING, ST_HELD, ST_GONE };
enum { B_NONE, B_HAPPY, B_CROSS, B_SICK, B_FOOD, B_DRINK, B_LOO, B_TIRED, B_MONEY, B_HEART, B_BROKEN, B_TALL, B_RAIN, B_NOTE, B_LOST, B_IDEA };    /* in the bubble over a head */
enum { HOLD_NONE, HOLD_CHIPS, HOLD_ICE, HOLD_TEA, HOLD_FLOSS, HOLD_BALLOON, HOLD_HAT = 8, HOLD_BROLLY = 16 };    /* one thing to eat, and perhaps a hat and a brolly */
enum { TH_NONE, TH_IN, TH_GREAT, TH_DULL, TH_SCARY, TH_SICK, TH_SMALL, TH_DEAR, TH_QUEUE, TH_SHUT, TH_HUNGRY, TH_THIRSTY, TH_LOO, TH_TIRED, TH_MESS, TH_PRETTY, TH_RAIN, TH_BORED, TH_BROKE, TH_HOME, TH_GULL, TH_GOOSE, TH_FOOD, TH_HAT, TH_LOST, TH_DARK, TH_STUCK, TH_MASCOT, THOUGHTS };
struct folk {
    uint8_t what, state, way, look;
    int16_t x, y;                                               /* in ONEths of a cell, where the feet are */
    uint8_t cx, cy, tx, ty, walking, step;
    uint8_t first, last, tall, brave, belly;                    /* tall: cm; brave and belly: what they like, and what they can stand */
    uint8_t hold, hold_t, thinks, about, bubble, bt;
    int16_t happy, food, drink, wee, tired, sick;               /* 0 to 1000 each */
    int16_t shop, last_shop, t, purse, spent;                   /* purse: in tens of pence */
    uint32_t been;                                              /* which kinds of ride */
    uint8_t rides, seat, job, hue;
    int16_t jx, jy, hours;
};
struct letter { uint8_t kind, a, x, y; int16_t n, t; };
struct world {
    char magic[4];
    uint32_t seed, steps;
    uint8_t where, month, year, won;                            /* won: 1 yes, 2 lost */
    int32_t cash, loan;                                         /* pence */
    int16_t liked, liked_was, want, here;
    uint32_t came;
    uint16_t cross, sick, small;
    int32_t took, spent, took_was, spent_was, wages_was, gate_was, gate_took;
    int16_t gate_price;
    uint8_t ground[CELLS], path[CELLS], mess[CELLS];
    struct thing thing[THINGS];
    struct shop shop[SHOPS];
    struct track track[TRACKS];
    struct folk folk[FOLK];
    struct letter letter[LETTERS];
    int16_t nletter, next_in, debt;
    uint32_t know;
    int32_t ideas;
    uint8_t idea_for, think, wet, pad;                          /* think: how much is spent on it, 0 to 3; wet: how hard it rains */
    int16_t sky, goose, gulls, inspect, bus, cut, famous;       /* till when, or who */
    uint8_t had;
    int16_t graph[3][48], ngraph;
    uint8_t demo;
    uint32_t sum;
};
static struct world W;
enum { L_NONE, L_BUS, L_GOOSE, L_GOOSE_IN, L_GULLS, L_CHILD, L_INSPECT, L_INSPECTED, L_CUT, L_CUT_OVER, L_FAMOUS, L_FAMOUS_WELL, L_FAMOUS_BADLY, L_BROKEN, L_IDEA, L_DEBT, L_WON, L_LOST, L_MESS, L_LOOS, L_HUNGRY, L_SMALL, L_RAIN, L_SICK, L_YEAR, L_NO_WAY, L_STUCK, LETTER_KINDS };

/* sounds and so on that the screen may want to know of; emptied by it */
enum { EV_NONE, EV_MONEY, EV_BUILT, EV_LETTER, EV_HONK, EV_BROKEN, EV_MENDED, EV_IDEA, EV_SCREAM, EV_SICK, EV_POP, EV_NO, EV_GULL, EV_BELL, EV_WIN };
static struct { uint8_t what, x, y; int16_t n; } ev[32];
static int nev;
static void tell(int what, int x, int y, int n)
{
    if (nev < 32)
        ev[nev].what = (uint8_t)what, ev[nev].x = (uint8_t)x, ev[nev].y = (uint8_t)y, ev[nev].n = (int16_t)n, nev++;
}
static int rnd(int n)
{
    W.seed ^= W.seed << 13, W.seed ^= W.seed >> 17, W.seed ^= W.seed << 5;
    return n > 0 ? (int)((W.seed >> 4) % (uint32_t)n) : 0;
}
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < GW && y < GH; }
#define AT(x, y) ((y) * GW + (x))
#define EACH(i) for (int i = 0; i < FOLK; i++) if (W.folk[i].what != GONE)
static int hash2(int x, int y) { uint32_t h = (uint32_t)(x * 374761 + y * 668265 + 9176); h ^= h >> 13, h *= 1274126177u; return (int)(h >> 16 & 0x7fff); }
static int root(uint32_t n) { uint32_t r = 0, b = 1u << 30; while (b > n) b >>= 2; for (; b; b >>= 2) { if (n >= r + b) n -= r + b, r = (r >> 1) + b; else r >>= 1; } return (int)r; }
static int sine(int a)                                          /* 256 to a turn, 4096 to one */
{
    static const uint16_t q[65] = { 0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474, 1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896,
        2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096 };
    a &= 255;
    return a < 64 ? q[a] : a < 128 ? q[128 - a] : a < 192 ? -q[a - 128] : -q[256 - a];
}

/* ---- where a thing is ---- */
static struct spot gate(void) { return (struct spot){ GW / 2, GH - 4 }; }    /* the square just inside it */
static struct spot turned(const struct thing *t, int u, int v) { return t->face ? (struct spot){ (int16_t)(t->x + v), (int16_t)(t->y + u) } : (struct spot){ (int16_t)(t->x + u), (int16_t)(t->y + v) }; }
static void size_of(int kind, int face, int *w, int *h) { *w = face ? thing_kind[kind].d : thing_kind[kind].w, *h = face ? thing_kind[kind].w : thing_kind[kind].d; }
static struct spot door_of(const struct thing *t) { return turned(t, (thing_kind[t->kind].w - 1) / 2, thing_kind[t->kind].d); }
static bool has_door(int kind) { return thing_kind[kind].group != G_PRETTY && kind != T_BIN; }
static bool lines_up(int kind) { return thing_kind[kind].group == G_RIDE; }      /* has a queue laid for it */

/* ---- roller coasters ---- */
struct joint { int16_t x, y; int8_t way, h, d; };               /* the square to come, which way, how high, and how it got there */
struct smp { int16_t x, y, z; uint8_t yaw, pitch, kind; };      /* kind: 1 pulled along, 2 in the station, 4 in a loop */
enum { SMP = 1900 };
struct rails { int n; int32_t all; struct smp s[SMP]; int32_t at[SMP]; uint8_t v[SMP]; };
static struct rails rails[TRACKS];
static uint16_t over[CELLS];                                    /* which levels over each square have a track in them */
static uint8_t over_by[CELLS];                                  /* whose, and one more: only the last one counts */
static int way_of(char c, int *d)                               /* 0 on, -1 left, 1 right, 2 a loop, 9: no such piece */
{
    *d = c == 'u' || c == 'j' || c == 'k' ? 1 : c == 'U' ? 2 : c == 'd' || c == 'm' || c == 'n' ? -1 : c == 'D' ? -2 : 0;
    return c == 's' || c == 'u' || c == 'd' || c == 'U' || c == 'D' ? 0 : c == 'l' || c == 'j' || c == 'm' ? -1 : c == 'r' || c == 'k' || c == 'n' ? 1 : c == 'O' ? 2 : 9;
}
static struct joint joint_start(const struct thing *t)
{
    struct spot s = turned(t, 4, 0);
    return (struct joint){ s.x, s.y, t->face ? S_ : E_, 0, 0 };
}
static int piece_cells(struct joint j, char c, struct spot *out, struct joint *next)     /* which squares it goes over, and where it leaves off */
{
    int d, k = way_of(c, &d), fx = way_x[j.way], fy = way_y[j.way], n = 0;
    out[n++] = (struct spot){ j.x, j.y };
    *next = j;
    next->d = (int8_t)d, next->h = (int8_t)(j.h + d);
    if (k == 0) {
        next->x = (int16_t)(j.x + fx), next->y = (int16_t)(j.y + fy);
    } else if (k == 2) {
        out[n++] = (struct spot){ (int16_t)(j.x + fx), (int16_t)(j.y + fy) };
        next->x = (int16_t)(j.x + 2 * fx), next->y = (int16_t)(j.y + 2 * fy);
    } else {
        int w = (j.way + k) & 3, sx = way_x[w], sy = way_y[w];
        out[n++] = (struct spot){ (int16_t)(j.x + fx), (int16_t)(j.y + fy) }, out[n++] = (struct spot){ (int16_t)(j.x + fx + sx), (int16_t)(j.y + fy + sy) };
        next->x = (int16_t)(j.x + fx + 2 * sx), next->y = (int16_t)(j.y + fy + 2 * sy), next->way = (int8_t)w;
    }
    return n;
}
static uint32_t piece_takes(struct joint j, char c)             /* the levels it needs to itself */
{
    int d, k = way_of(c, &d), lo = MIN(j.h, j.h + d), hi = MAX(j.h, j.h + d) + (k == 2 ? 5 : 0);
    return ((1u << (hi + 3)) - 1) & ~((1u << MAX(lo - 1, 0)) - 1);
}
static uint8_t taken[CELLS];                                    /* a thing stands there */
static int piece_may(struct joint j, char c)                    /* 0, or: 1 off the edge, 2 something in the way, 3 too high, 4 too low, 5 a path, 6 itself or another, 7 a loop has to begin flat */
{
    struct spot s[3];
    struct joint e;
    int n = piece_cells(j, c, s, &e), d, k = way_of(c, &d);
    if (e.h < 0)
        return 4;
    if (e.h > TOP || (k == 2 && j.h > TOP - 4))
        return 3;
    if (k == 2 && j.d)
        return 7;
    uint32_t m = piece_takes(j, c);
    for (int i = 0; i < n; i++) {
        if (!inside(s[i].x, s[i].y) || W.ground[AT(s[i].x, s[i].y)] == G_OUT || W.ground[AT(s[i].x, s[i].y)] == G_ROAD)
            return 1;
        int a = AT(s[i].x, s[i].y);
        if (taken[a] || (W.ground[a] == G_ROCK && MIN(j.h, e.h) < 2))
            return 2;
        if (W.path[a] && MIN(j.h, e.h) < 4)
            return 5;
        if (over[a] & m)
            return 6;
    }
    return 0;
}
static const char *const piece_why[] = { "", "That would leave the park.", "There is something in the way.", "Any higher and they would need a visa.", "It can't go under the ground.", "It would take somebody's head off on the path.", "It would run into some track.", "A loop has to begin and end on the flat." };
static void over_add(struct joint j, char c, int who)
{
    struct spot s[3];
    struct joint e;
    int n = piece_cells(j, c, s, &e);
    for (int i = 0; i < n; i++)
        over[AT(s[i].x, s[i].y)] |= (uint16_t)piece_takes(j, c), over_by[AT(s[i].x, s[i].y)] = (uint8_t)(who + 1);
}
static struct joint track_end(const struct track *t)
{
    struct joint j = joint_start(&W.thing[t->thing]), e;
    struct spot s[3];
    for (int i = 0; i < t->n; i++)
        piece_cells(j, t->way[i], s, &e), j = e;
    return j;
}
static bool track_home(const struct track *t, struct joint j)   /* has it come back to where it began? */
{
    const struct thing *o = &W.thing[t->thing];
    return t->n && j.x == o->x && j.y == o->y && j.h == 0 && j.way == (o->face ? S_ : E_);
}
static void over_all(void)
{
    memset(over, 0, sizeof over), memset(over_by, 0, sizeof over_by);
    for (int k = 0; k < TRACKS; k++)
        if (W.track[k].used) {
            struct joint j = joint_start(&W.thing[W.track[k].thing]), e;
            struct spot s[3];
            for (int i = 0; i < W.track[k].n; i++)
                over_add(j, W.track[k].way[i], k), piece_cells(j, W.track[k].way[i], s, &e), j = e;
        }
}
static void smp_add(struct rails *r, int x, int y, int z, int yaw, int pitch, int kind)
{
    if (r->n >= SMP)
        return;
    struct smp *s = &r->s[r->n];
    *s = (struct smp){ (int16_t)x, (int16_t)y, (int16_t)z, (uint8_t)yaw, (uint8_t)(pitch & 15), (uint8_t)kind };
    if (r->n) {
        int a = x - s[-1].x, b = y - s[-1].y, c = z - s[-1].z;
        r->all += root((uint32_t)(a * a + b * b + c * c));
    }
    r->at[r->n++] = r->all;
}
static int slope_in(int a, int b) { return a * b <= 0 ? 0 : 2 * a * b / (a + b); }      /* between two pieces: never more than either */
static const uint8_t yaw_of[4] = { 192, 0, 64, 128 };
/* All of the rails, as points along them, and how fast it goes at each. Gives back 0, or 1 and where it stuck. */
static int track_lay(int id)
{
    struct track *t = &W.track[id];
    struct rails *r = &rails[id];
    const struct thing *o = &W.thing[t->thing];
    struct joint j = joint_start(o), e;
    struct spot s[3];
    int prev = 0;
    r->n = 0, r->all = 0;
    enum { LOW = 90 };                                          /* how far the lowest rails are off the ground */
    for (int i = 0; i <= 4 * 8; i++) {                          /* the station, which is four squares of nothing */
        int a = i * 32;
        smp_add(r, o->x * ONE + (o->face ? 128 : a), o->y * ONE + (o->face ? a : 128), LOW, yaw_of[j.way], 0, 2);
    }
    for (int i = 0; i < t->n; i++) {
        int d, k = way_of(t->way[i], &d), nd = 0, len = k == 1 || k == -1 ? 604 : 256;
        if (i + 1 < t->n)
            way_of(t->way[i + 1], &nd);
        piece_cells(j, t->way[i], s, &e);
        int nk = 0, q;
        if (i + 1 < t->n)
            nk = way_of(t->way[i + 1], &q);
        int mine = d * LEVEL * 256 / len, next = nd * LEVEL * 256 / (nk == 1 || nk == -1 ? 604 : 256);
        int m0 = slope_in(prev, mine), m1 = slope_in(mine, next), z0 = j.h * LEVEL + LOW, z1 = e.h * LEVEL + LOW;
        int fx = way_x[j.way], fy = way_y[j.way], x0 = j.x * ONE + 128 - fx * 128, y0 = j.y * ONE + 128 - fy * 128;
        int steps = k == 2 ? 64 : k ? 16 : 8;
        for (int b = 1; b <= steps; b++) {
            if (k == 2) {                                       /* in, round, and out again, a little to one side */
                int sx = way_x[(j.way + 1) & 3], sy = way_y[(j.way + 1) & 3];
                int a = b <= 8 ? b * 32 : b > 56 ? 256 + (b - 56) * 32 : 256, c = b <= 8 || b > 56 ? 0 : (b - 8) * 256 / 48, off = (b * 3 - 96) * 2 / 3;
                off = off < -40 ? -(64 + off) * 40 / 24 : off > 40 ? (64 - off) * 40 / 24 : off;
                a += sine(c) * 225 / 4096;
                smp_add(r, x0 + fx * a + sx * off, y0 + fy * a + sy * off, z0 + (4096 - sine(c + 64)) * 275 / 4096, yaw_of[j.way], (c + 8) / 16, 4);
                continue;
            }
            int a = b * 256 / steps, a2 = a * a / 256, a3 = a2 * a / 256;
            int z = (z0 * (2 * a3 - 3 * a2 + 256) + z1 * (3 * a2 - 2 * a3) + (m0 * len / 256) * (a3 - 2 * a2 + a) + (m1 * len / 256) * (a3 - a2)) / 256;
            int x = x0 + fx * a, y = y0 + fy * a, yaw = yaw_of[j.way];
            if (k) {
                int w = (j.way + k) & 3, g = a / 4;             /* a quarter of a circle one and a half squares across */
                x = x0 + fx * (sine(g) * 384 / 4096) + way_x[w] * (384 - sine(g + 64) * 384 / 4096);
                y = y0 + fy * (sine(g) * 384 / 4096) + way_y[w] * (384 - sine(g + 64) * 384 / 4096);
                yaw += k * g;
            }
            int dz = z - r->s[r->n - 1].z, dl = MAX(len / steps, 1), p = ABS(dz) * 100 / dl;
            p = p < 20 ? 0 : p < 72 ? 1 : 2;
            smp_add(r, x, y, z, yaw, dz < 0 ? -p : p, 0);
        }
        prev = mine, j = e;
    }
    /* how fast */
    int e2 = 14 * 14, best = 0, drop = 0, peak = LOW, loops = 0, drops = 0, air = 0, turn = 0, bad = 0;
    for (int i = 0; i < r->n; i++) {
        struct smp *q = &r->s[i];
        int ds = i ? (int)(r->at[i] - r->at[i - 1]) : 0, dz = i ? q->z - q[-1].z : 0;
        e2 -= dz * 147 / 32 + ds / 9 + (int)((int64_t)e2 * ds / 52000);
        if (e2 < (q->kind == 4 ? 560 - (4096 - sine(q->pitch * 16 + 64)) / 12 * 0 : 196)) {
            if (q->kind == 4 && q->pitch > 5 && q->pitch < 11 && !bad)
                bad = i;
            if (e2 < 196)
                e2 = 196, q->kind |= q->kind == 4 ? 0 : 1;
        }
        int v = root((uint32_t)e2);
        r->v[i] = (uint8_t)MIN(v, 250);
        best = MAX(best, v);
        if (q->z > peak || dz > 4)
            drop = MAX(drop, peak - (i ? q[-1].z : LOW)), drops += peak - (i ? q[-1].z : LOW) > 300, peak = q->z;
        if (i > 1 && !(q->kind & 5) && v > 30 && dz < 0 && q[-1].z - q[-2].z >= 0)
            air++;
        if (i && q->yaw != q[-1].yaw)
            turn += e2 * 4 / 2300;
        loops += q->kind == 4 && q[-1].kind != 4;
    }
    drop = MAX(drop, peak - r->s[MAX(r->n - 1, 0)].z);
    t->fast = (int16_t)(best / 2), t->drop = (int16_t)(drop * 10 / 256), t->loops = (int16_t)loops, t->air = (int16_t)air;
    t->thrill = (int16_t)lim(6 + best * 34 / 100 + drop * 18 / 1280 + MIN(drops, 5) * 4 + MIN(air, 5) * 3 + MIN(loops, 3) * 9 + MIN((int)(r->all / 1024), 12), 5, 100);
    t->queasy = (int16_t)lim(4 + turn / 9 + loops * 13 + best / 8, 3, 100);
    t->fail = bad ? 1 : 0;
    return bad;
}
static int track_of(int thing) { for (int k = 0; k < TRACKS; k++) if (W.track[k].used && W.track[k].thing == thing) return k; return -1; }

/* ---- ways about ---- */
static uint8_t can[CELLS];                                      /* bits of the ways that are open */
static uint8_t q_whose[CELLS], q_nth[CELLS], q_len[SHOPS];      /* whose line a square is in, and one more; how far along; how long */
static uint8_t q_x[SHOPS][16], q_y[SHOPS][16];
enum { FIELDS = 80, FAR = 0xffff };
static uint16_t field[FIELDS][CELLS];
static int16_t field_for[FIELDS];
static uint32_t field_used[FIELDS], field_now;
static bool linked(int a, int b)                                /* two squares side by side */
{
    if (!W.path[a] || !W.path[b] || (W.path[a] == PA_PATH && W.path[b] == PA_PATH))
        return W.path[a] && W.path[b];
    int qa = q_whose[a], qb = q_whose[b];
    if (qa && qa == qb)
        return ABS(q_nth[a] - q_nth[b]) == 1;
    if (qa && !qb)
        return q_nth[a] == q_len[qa - 1] - 1;
    if (qb && !qa)
        return q_nth[b] == q_len[qb - 1] - 1;
    return !qa;                                                 /* a line for nothing is a path */
}
static void w_map(void)                                         /* after anything has been built */
{
    memset(taken, 0, sizeof taken), memset(can, 0, sizeof can), memset(q_whose, 0, sizeof q_whose), memset(q_len, 0, sizeof q_len);
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        int w, h;
        if (!t->kind)
            continue;
        size_of(t->kind, t->face, &w, &h);
        for (int b = 0; b < h; b++)
            for (int a = 0; a < w; a++)
                taken[AT(t->x + a, t->y + b)] = 1;
    }
    over_all();
    for (int s = 0; s < SHOPS; s++) {
        if (W.shop[s].thing < 0 || !lines_up(W.thing[W.shop[s].thing].kind))
            continue;
        struct spot d = door_of(&W.thing[W.shop[s].thing]);
        int x = d.x, y = d.y, way = W.thing[W.shop[s].thing].face ? E_ : S_, n = 0;
        while (n < 16 && inside(x, y) && W.path[AT(x, y)] == PA_QUEUE && !q_whose[AT(x, y)]) {
            q_whose[AT(x, y)] = (uint8_t)(s + 1), q_nth[AT(x, y)] = (uint8_t)n, q_x[s][n] = (uint8_t)x, q_y[s][n++] = (uint8_t)y;
            int best = -1;
            for (int k = 0; k < 4 && best < 0; k++) {
                int w = (way + (k == 0 ? 0 : k == 1 ? 1 : 3)) & 3, a = x + way_x[w], b = y + way_y[w];
                if (k < 3 && inside(a, b) && W.path[AT(a, b)] == PA_QUEUE && !q_whose[AT(a, b)])
                    best = w;
            }
            if (best < 0)
                break;
            way = best, x += way_x[way], y += way_y[way];
        }
        q_len[s] = (uint8_t)n;
    }
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++)
            for (int k = 0; k < 4; k++)
                if (W.path[AT(x, y)] && inside(x + way_x[k], y + way_y[k]) && linked(AT(x, y), AT(x + way_x[k], y + way_y[k])))
                    can[AT(x, y)] |= (uint8_t)(1 << k);
    for (int i = 0; i < FIELDS; i++)
        field_for[i] = -1;
}
static void spread(uint16_t *f, int gx, int gy)                 /* how far every square is from there */
{
    static uint16_t list[CELLS];
    int a = 0, b = 0;
    memset(f, 0xff, CELLS * sizeof *f);
    f[AT(gx, gy)] = 0, list[b++] = (uint16_t)AT(gx, gy);
    while (a < b) {
        int c = list[a++], x = c % GW, y = c / GW;
        for (int k = 0; k < 4; k++)
            if (can[c] >> k & 1) {
                int n = AT(x + way_x[k], y + way_y[k]);
                if (f[n] == FAR)
                    f[n] = (uint16_t)(f[c] + 1), list[b++] = (uint16_t)n;
            }
    }
}
static const uint16_t *to_cell(int gx, int gy)
{
    int c = AT(gx, gy), old = 0;
    field_now++;
    for (int i = 0; i < FIELDS; i++) {
        if (field_for[i] == c) {
            field_used[i] = field_now;
            return field[i];
        }
        if (field_for[i] < 0 ? field_for[old] >= 0 : field_for[old] >= 0 && field_used[i] < field_used[old])
            old = i;
    }
    spread(field[old], gx, gy);
    field_for[old] = (int16_t)c, field_used[old] = field_now;
    return field[old];
}
static int far_off(int x, int y, int gx, int gy) { return to_cell(gx, gy)[AT(x, y)]; }

/* ---- money ---- */
static void spend(int pence) { W.cash -= pence, W.spent += pence; }
static void earn(int pence, int x, int y)
{
    W.cash += pence, W.took += pence;
    if (pence > 0)
        tell(EV_MONEY, x, y, pence);
}

/* ---- what may be built, and where ---- */
enum { NO_HERE = 1, NO_MONEY, NO_MORE, NO_KNOW, NO_WATER, NO_ROCK, NO_TRACK, NO_OURS, NO_DOOR };
static const char *const no_why[] = { "", "There is something in the way.", "There is not the money for it.", "There is no more room in the park.", "Nobody here knows how to build that yet.", "It would float off.", "There is a great big rock there.", "A roller coaster goes through there.", "That bit is not ours.", "Nobody could get in. Turn it round with X." };
static bool knows(int kind) { return W.know >> kind & 1; }
static int cell_may(int x, int y)                               /* could anything stand there? */
{
    if (!inside(x, y))
        return NO_OURS;
    int c = AT(x, y), g = W.ground[c];
    return g == G_OUT || g == G_ROAD ? NO_OURS : g == G_WATER ? NO_WATER : g == G_ROCK ? NO_ROCK : taken[c] || W.path[c] ? NO_HERE : over[c] ? NO_TRACK : 0;
}
static int thing_may(int kind, int x, int y, int face)          /* 0, or why not */
{
    int w, h;
    size_of(kind, face, &w, &h);
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++) {
            int no = cell_may(x + a, y + b);
            if (no)
                return no;
        }
    if (has_door(kind)) {
        struct thing t = { (uint8_t)kind, (uint8_t)x, (uint8_t)y, (uint8_t)face, -1, 0 };
        struct spot d = door_of(&t);
        if (!inside(d.x, d.y) || taken[AT(d.x, d.y)] || (!W.path[AT(d.x, d.y)] && cell_may(d.x, d.y)))
            return NO_DOOR;
        if (kind == T_COASTER) {                                /* and room to go out of it, and come back */
            struct spot a = turned(&t, 4, 0), b = turned(&t, -1, 0);
            if (cell_may(a.x, a.y) || cell_may(b.x, b.y))
                return NO_HERE;
        }
    }
    return 0;
}
static int trees_cost(int x, int y, int w, int h)
{
    int n = 0;
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
            n += inside(x + a, y + b) && W.ground[AT(x + a, y + b)] == G_TREE;
    return n * 1500;
}
static int thing_cost(int kind, int x, int y, int face)
{
    int w, h;
    size_of(kind, face, &w, &h);
    return thing_kind[kind].cost * 100 + trees_cost(x, y, w, h);
}
static int thing_put(int kind, int x, int y, int face)          /* which one, or minus why not */
{
    int no = !knows(kind) ? NO_KNOW : thing_may(kind, x, y, face), cost = thing_cost(kind, x, y, face), i = 0, s = -1, w, h;
    if (no)
        return -no;
    if (W.cash < cost)
        return -NO_MONEY;
    while (i < THINGS && W.thing[i].kind)
        i++;
    if (i == THINGS)
        return -NO_MORE;
    if (has_door(kind)) {
        for (s = 0; s < SHOPS && W.shop[s].thing >= 0; s++) {}
        if (s == SHOPS)
            return -NO_MORE;
    }
    if (kind == T_COASTER) {
        int k = 0;
        while (k < TRACKS && W.track[k].used)
            k++;
        if (k == TRACKS)
            return -NO_MORE;
        memset(&W.track[k], 0, sizeof W.track[k]), rails[k].n = 0;
        W.track[k].used = 1, W.track[k].thing = (int16_t)i;
    }
    W.thing[i] = (struct thing){ (uint8_t)kind, (uint8_t)x, (uint8_t)y, (uint8_t)face, (int8_t)s, 0 };
    size_of(kind, face, &w, &h);
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
            if (W.ground[AT(x + a, y + b)] == G_TREE)
                W.ground[AT(x + a, y + b)] = G_GRASS;
    if (s >= 0) {
        struct shop *o = &W.shop[s];
        memset(o, 0, sizeof *o);
        o->thing = (int16_t)i, o->price = (int16_t)thing_kind[kind].price, o->cond = 100, o->thrill = thing_kind[kind].thrill, o->queasy = thing_kind[kind].queasy;
        o->shut = kind == T_COASTER;
        struct spot d = door_of(&W.thing[i]);
        if (!W.path[AT(d.x, d.y)]) {
            W.path[AT(d.x, d.y)] = lines_up(kind) ? PA_QUEUE : PA_PATH;
            if (W.ground[AT(d.x, d.y)] == G_TREE)
                W.ground[AT(d.x, d.y)] = G_GRASS;
        }
    }
    spend(cost);
    w_map();
    tell(EV_BUILT, x, y, 0);
    return i;
}
static bool is_gate(int x, int y) { struct spot g = gate(); return y >= g.y && (x == g.x || x == g.x - 1); }
static int path_may(int x, int y)
{
    int no = inside(x, y) && W.path[AT(x, y)] ? 0 : cell_may(x, y);
    return no == NO_TRACK && !(over[AT(x, y)] & 15) ? 0 : no;
}
static int path_cost(int x, int y, int sort) { return !inside(x, y) || W.path[AT(x, y)] == sort ? 0 : W.path[AT(x, y)] ? 200 : 800 + trees_cost(x, y, 1, 1); }
static int path_put(int x, int y, int sort)                     /* 0, or why not */
{
    int no = path_may(x, y), cost = path_cost(x, y, sort);
    if (no || !cost)
        return no;
    if (is_gate(x, y))
        return 0;
    if (W.cash < cost)
        return NO_MONEY;
    spend(cost), W.path[AT(x, y)] = (uint8_t)sort;
    if (W.ground[AT(x, y)] == G_TREE)
        W.ground[AT(x, y)] = G_GRASS;
    w_map();
    return 0;
}
