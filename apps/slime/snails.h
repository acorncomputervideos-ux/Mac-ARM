#pragma once
/*
 * Slime and Punishment's rules (original; docs/NATIVE.md): teams of snails on
 * ground that can be blown to bits, taking turns to be rude to each other. No
 * drawing and no system calls: tests/host/test_slime.c plays it by itself.
 * Places are in dots of the land, times 256 where they move; time is ticks,
 * 60 a second; gn_step() is one of them.
 */
#include <stdbool.h>
#include <stdint.h>

enum { WW = 960, WH = 416, TEAMS = 4, PER = 4, SNAILS = TEAMS * PER, SHOTS = 24, PARCELS = 6, Q = 256, GRAVITY = 26, TIDE = 390 };
enum { W_SPROUT, W_EGG, W_PEAS, W_GHERKIN, W_HOG, W_GULLS, W_SALT, W_MALLET, W_TRAP, W_TROWEL, W_MAIL, W_LETTUCE, W_SHELL, W_CABBAGE, WEAPONS };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_FIRE = 16, IN_HOP = 32, IN_FLIP = 64 };
enum { K_NONE, K_PERSON, K_EASY, K_CLEVER, K_CRAFTY, KINDS };
enum { T_READY, T_PLAY, T_AWAY, T_SETTLE, T_HURT, T_GONE, T_DROP, T_OVER };
enum { S_STAND, S_FLY, S_DEAD };
enum { SAY_FIRE, SAY_HURT, SAY_MISS, SAY_BYE, SAY_TURN, SAY_WIN, SAYS };
enum { SO_LAUNCH = 200, SO_BOOM, SO_BOUNCE, SO_SPLASH, SO_OUCH, SO_GIGGLE, SO_TICK, SO_HOP, SO_WIN, SO_GULL, SO_HOG, SO_SALT, SO_WHACK, SO_PARCEL, SO_PICK, SO_PEA, SO_DIG, SO_MAIL, SO_MUNCH, SO_BIGBOOM, SO_TURN, SO_POP, SO_CLICK };
static const struct { const char *name, *what; int8_t ammo; bool charge, aim, point; } arms[WEAPONS] = {
    { "Sprout Launcher", "Goes off when it lands. Mind the wind.", -1, true, true, false },
    { "Pickled Egg", "Bounces. 1 to 5 sets the seconds.", -1, true, true, false },
    { "Pea Shooter", "Two peas, straight as you like.", -1, false, true, false },
    { "Jar of Gherkins", "One jar, five gherkins, no manners.", 2, true, true, false },
    { "Hungry Hedgehog", "Off he trots. Fire again to set him off.", 2, false, false, false },
    { "Seagull Strike", "Point where. Look up.", 1, false, false, true },
    { "Salt Shaker", "Up close and very unkind.", 3, false, true, false },
    { "Croquet Mallet", "Knocks a neighbour into next week.", 2, false, true, false },
    { "Beer Trap", "Put it down and crawl away.", 2, false, false, false },
    { "Trowel", "Digs the way you point.", 3, false, true, false },
    { "Snail Mail", "Point where, and post yourself.", 2, false, false, true },
    { "Lettuce", "Lunch. Forty points better.", 1, false, false, false },
    { "Shell Suit", "Stay in: half the harm till your next go.", 2, false, false, false },
    { "The Big Cabbage", "Everybody down.", 1, true, true, false },
};
struct snail { int32_t x, y, vx, vy; int16_t hp, owed; int8_t dir, state, aim; uint8_t name, armour, drowned; uint16_t anim, still; };
struct team { uint8_t kind, now, alive; uint16_t wins; int8_t ammo[WEAPONS]; uint8_t weapon, fuse; };
struct shot { uint8_t kind, on, armed; int8_t dir, from; int32_t x, y, vx, vy; int16_t fuse, age, spin; };
struct parcel { uint8_t on, what, landed; int32_t x, y, vy; };
static struct {
    struct snail s[SNAILS];
    struct team t[TEAMS];
    struct shot shot[SHOTS];
    struct parcel box[PARCELS];
    uint8_t per, health, theme, phase, team, who, moved, pointed, peas, digging, warned, fired, hits;
    uint16_t secs, power;
    int16_t clock, wait, wind, water, turns, busy;
    int32_t tx, ty;
    int8_t winner;                                      /* -1 nobody yet, -2 nobody at all */
    uint32_t seed, ticks;
    uint8_t held;                                       /* what was pressed the tick before */
    struct { int32_t best; int16_t at, angle, power, tries, walk, fuse; int8_t dir, weapon, stage; int32_t x, y; } bot;
} gn;
static uint8_t land[WH][WW];

/* what the program does about it */
static void gn_sound(int id);
static void gn_dug(int x, int y, int r);                /* a hole: paint it */
static void gn_puff(int what, int x, int y, int n);     /* bits in the air */
static void gn_say(int who, int what);
enum { PUFF_BOOM, PUFF_BIG, PUFF_SPLASH, PUFF_SALT, PUFF_DIRT, PUFF_STAR, PUFF_MAIL, PUFF_PEA, PUFF_BUBBLE, PUFF_SLIME };

static int gn_rand(int n)                               /* the same game from the same seed */
{
    gn.seed = gn.seed * 1664525u + 1013904223u;
    return (int)((gn.seed >> 8) % (uint32_t)(n < 1 ? 1 : n));
}
static int gn_abs(int v) { return v < 0 ? -v : v; }
static int gn_sin(int a)                                /* 256 to the round, 4096 high */
{
    int x = a & 127, v = x * (128 - x);
    v += (v * v / 4096 - v) * 230 / 1024;
    return a & 128 ? -v : v;
}
static int gn_cos(int a) { return gn_sin(a + 64); }
static int gn_root(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
static int team_of(int who) { return who / PER; }
static struct snail *me(void) { return &gn.s[gn.who]; }
static bool alive(int i) { return gn.t[team_of(i)].kind && i % PER < gn.per && gn.s[i].state != S_DEAD; }
static bool person(void) { return gn.t[gn.team].kind == K_PERSON; }
static int team_health(int t) { int n = 0; for (int i = t * PER; i < t * PER + PER; i++) if (alive(i)) n += gn.s[i].hp; return n; }

/* ---- the ground ---- */
static bool solid(int x, int y) { return x >= 0 && y >= 0 && x < WW && y < WH && land[y][x]; }
static bool body(int x, int y)                          /* would a snail whose foot is there be in the ground? */
{
    static const int8_t at[9][2] = { { 0, 0 }, { -3, -1 }, { 3, -1 }, { -5, -5 }, { 5, -5 }, { -3, -10 }, { 3, -10 }, { 0, -11 }, { 0, -5 } };
    for (int i = 0; i < 9; i++)
        if (solid(x + at[i][0], y + at[i][1]))
            return true;
    return false;
}
static void dig(int cx, int cy, int r)
{
    for (int y = cy - r < 0 ? 0 : cy - r; y <= cy + r && y < WH; y++)
        for (int x = cx - r < 0 ? 0 : cx - r; x <= cx + r && x < WW; x++)
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r)
                land[y][x] = 0;
    gn_dug(cx, cy, r);
}
static void lump(int cx, int cy, int rx, int ry, int v)
{
    for (int y = cy - ry < 0 ? 0 : cy - ry; y <= cy + ry && y < WH; y++)
        for (int x = cx - rx < 0 ? 0 : cx - rx; x <= cx + rx && x < WW; x++)
            if ((x - cx) * (x - cx) * 256 / (rx * rx) + (y - cy) * (y - cy) * 256 / (ry * ry) <= 256)
                land[y][x] = (uint8_t)v;
}
static int wavy(const uint8_t *n, int x, int step)      /* smooth between random heights, 0 to 255 */
{
    int i = x / step, f = x % step * 256 / step;
    f = f * f / 256 * (768 - 2 * f) / 256;
    return n[i & 63] + (n[(i + 1) & 63] - n[i & 63]) * f / 256;
}
static void land_make(void)
{
    uint8_t a[64], b[64], c[64];
    for (int i = 0; i < 64; i++)
        a[i] = (uint8_t)gn_rand(256), b[i] = (uint8_t)gn_rand(256), c[i] = (uint8_t)gn_rand(256);
    int kind = gn_rand(3), gap = WW / 2 + gn_rand(160) - 80;
    for (int x = 0; x < WW; x++) {
        int edge = x < WW - 1 - x ? x : WW - 1 - x, h = 150 + wavy(a, x, 120) * 150 / 256 + wavy(b, x, 47) * 56 / 256 + wavy(c, x, 13) * 8 / 256;
        if (edge < 90)                                  /* down into the water at both ends */
            h += (90 - edge) * (90 - edge) / 26;
        if (kind == 1 && gn_abs(x - gap) < 60)          /* two islands */
            h += (60 - gn_abs(x - gap)) * (60 - gn_abs(x - gap)) / 12;
        for (int y = 0; y < WH; y++)
            land[y][x] = y >= h;
    }
    for (int i = 0; i < 5; i++) {                       /* overhangs and hollows */
        int x = 130 + gn_rand(WW - 260), y = 0;
        while (y < WH - 1 && !land[y][x])
            y++;
        lump(x, y + 44 + gn_rand(40), 26 + gn_rand(40), 12 + gn_rand(14), 0);
    }
    for (int i = kind == 2 ? 5 : 3; i > 0; i--) {       /* pieces that float, because why not */
        int x = 140 + gn_rand(WW - 280), y = 0, rx = 30 + gn_rand(36);
        while (y < WH - 1 && !land[y][x])
            y++;
        y -= 62 + gn_rand(40);
        if (y > 60) {
            lump(x, y, rx, 10 + gn_rand(6), 1);
            lump(x + gn_rand(20) - 10, y + 6, rx * 2 / 3, 14 + gn_rand(8), 1);
        }
    }
    static uint8_t was[2][WW];                          /* the thin bits off, the pits filled */
    for (int pass = 0; pass < 2; pass++)
        for (int y = 1; y < WH - 1; y++) {
            uint8_t *up = was[y & 1], *row = was[~y & 1];
            for (int x = 0; x < WW; x++)
                row[x] = land[y][x];
            if (y == 1)
                for (int x = 0; x < WW; x++)
                    up[x] = land[0][x];
            for (int x = 1; x < WW - 1; x++) {
                int n = up[x - 1] + up[x] + up[x + 1] + row[x - 1] + row[x] + row[x + 1] + land[y + 1][x - 1] + land[y + 1][x] + land[y + 1][x + 1];
                land[y][x] = n > 4;
            }
        }
}
static bool stand_at(int x, int *foot, int from)        /* somewhere to stand below `from` */
{
    for (int y = from; y < gn.water - 24; y++)
        if (!body(x, y) && body(x, y + 1) && !body(x - 6, y - 5) && !body(x + 6, y - 5)) {
            *foot = y;
            return true;
        }
    return false;
}
static bool snails_place(void)
{
    int n = 0;
    for (int k = 0; k < PER; k++)
        for (int t = 0; t < TEAMS; t++) {
            struct snail *s = &gn.s[t * PER + k];
            *s = (struct snail){ .state = S_DEAD };
            if (!gn.t[t].kind || k >= gn.per)
                continue;
            int x = 0, y = 0, tries = 0;
            for (; tries < 400; tries++) {
                x = 70 + gn_rand(WW - 140);
                if (!stand_at(x, &y, 14 + gn_rand(200)))
                    continue;
                bool near = false;
                for (int i = 0; i < SNAILS; i++)
                    near |= i != t * PER + k && gn.s[i].state != S_DEAD && gn_abs(gn.s[i].x / Q - x) < 34 - tries / 14 && gn_abs(gn.s[i].y / Q - y) < 40;
                if (!near)
                    break;
            }
            if (tries == 400)
                return false;
            *s = (struct snail){ .x = x * Q, .y = y * Q, .hp = gn.health, .dir = x < WW / 2 ? 1 : -1, .state = S_STAND, .name = (uint8_t)(t * PER + k), .aim = -10 };
            n++;
        }
    return n > 1;
}

/* ---- being hurt ---- */
static void hurt(int i, int much)
{
    struct snail *s = &gn.s[i];
    if (!alive(i) || much < 1)
        return;
    if (s->armour)
        much = (much + 1) / 2;
    gn.hits = 1;
    if (!s->owed)
        gn_say(i, SAY_HURT);
    s->owed = (int16_t)(s->owed + much > 999 ? 999 : s->owed + much);
    gn_sound(SO_OUCH);
}
static void fling(struct snail *s, int vx, int vy)
{
    s->vx += vx, s->vy += vy;
    s->state = S_FLY, s->still = 0;
}
static void blast(int x, int y, int r, int harm)
{
    dig(x, y, r);
    gn_puff(harm > 60 ? PUFF_BIG : PUFF_BOOM, x, y, r);
    gn_sound(harm > 60 ? SO_BIGBOOM : SO_BOOM);
    int reach = r + 16;
    for (int i = 0; i < SNAILS; i++) {
        struct snail *s = &gn.s[i];
        if (!alive(i))
            continue;
        int dx = s->x / Q - x, dy = s->y / Q - 6 - y, d = gn_root(dx * dx + dy * dy);
        if (d >= reach)
            continue;
        hurt(i, harm * (reach - d) / reach + 1);
        int push = (reach - d) * (harm > 60 ? 7 : 5) * Q / reach;
        fling(s, d ? dx * push / d : 0, (d ? dy * push / d : -push) - Q * 3 / 2);
    }
    for (int i = 0; i < SHOTS; i++)                     /* a trap nearby goes too */
        if (gn.shot[i].on && gn.shot[i].kind == W_TRAP && !gn.shot[i].armed) {
            int dx = gn.shot[i].x / Q - x, dy = gn.shot[i].y / Q - y;
            if (dx * dx + dy * dy < reach * reach)
                gn.shot[i].armed = 1, gn.shot[i].fuse = 24;
        }
}

/* ---- things that fly ---- */
static struct shot *throw_it(int kind, int x, int y, int vx, int vy, int fuse)
{
    for (int i = 0; i < SHOTS; i++)
        if (!gn.shot[i].on) {
            gn.shot[i] = (struct shot){ .kind = (uint8_t)kind, .on = 1, .dir = (int8_t)(vx < 0 ? -1 : 1), .from = (int8_t)gn.who, .x = x, .y = y, .vx = vx, .vy = vy, .fuse = (int16_t)fuse };
            return &gn.shot[i];
        }
    return 0;
}
enum { BIT = WEAPONS, DROPPING };                       /* a gherkin by itself; what a gull lets go */
static int snail_near(int x, int y, int r, int but)
{
    for (int i = 0; i < SNAILS; i++)
        if (i != but && alive(i)) {
            int dx = gn.s[i].x / Q - x, dy = gn.s[i].y / Q - 5 - y;
            if (dx * dx + dy * dy < r * r)
                return i;
        }
    return -1;
}
static void shot_off(struct shot *b)
{
    int x = b->x / Q, y = b->y / Q;
    b->on = 0;
    switch (b->kind) {
    case W_EGG: blast(x, y, 27, 46); break;
    case W_GHERKIN:
        blast(x, y, 16, 22);
        for (int i = 0; i < 5; i++)
            throw_it(BIT, b->x, b->y - 6 * Q, (i - 2) * 230 + gn_rand(120) - 60, -900 - gn_rand(500), 600);
        break;
    case BIT: blast(x, y, 18, 24); break;
    case DROPPING: blast(x, y, 20, 26); break;
    case W_HOG: blast(x, y - 3, 32, 52); break;
    case W_TRAP: blast(x, y - 3, 26, 40); break;
    case W_CABBAGE: blast(x, y - 3, 54, 85); break;
    default: blast(x, y, 26, 46);
    }
}
static void shot_step(struct shot *b)
{
    b->age++;
    if (b->y / Q > gn.water + 4 || b->x < -300 * Q || b->x > (WW + 300) * Q) {
        if (b->x > 0 && b->x < WW * Q)
            gn_puff(PUFF_SPLASH, b->x / Q, gn.water, 5), gn_sound(SO_SPLASH);
        b->on = 0;
        return;
    }
    if (b->kind == W_TRAP) {
        if (!solid(b->x / Q, b->y / Q + 1)) {
            b->vy = b->vy < 1500 ? b->vy + GRAVITY : b->vy;
            for (int k = 0; k <= b->vy / Q && !solid(b->x / Q, b->y / Q + 1); k++)
                b->y += Q;
        } else {
            b->vy = 0;
        }
        if (!b->armed && b->age > 150 && snail_near(b->x / Q, b->y / Q, 17, -1) >= 0)
            b->armed = 1, b->fuse = 70;
        if (b->armed && b->fuse % 18 == 0)
            gn_sound(SO_TICK);
        if (b->armed && --b->fuse <= 0)
            shot_off(b);
        return;
    }
    if (b->kind == W_HOG) {
        int x = b->x / Q, y = b->y / Q;
        if (!solid(x, y + 1) && !solid(x - 2, y + 1) && !solid(x + 2, y + 1)) {
            b->vy += GRAVITY;
            for (int k = 0; k <= b->vy / Q; k++) {
                if (solid(x, b->y / Q + 1))
                    break;
                b->y += Q;
            }
            b->x += b->dir * 100;
            if (solid(b->x / Q, b->y / Q - 4))
                b->x -= b->dir * 100;
        } else {
            b->vy = 0;
            b->x += b->dir * 330;
            x = b->x / Q;
            int up = 0;
            while (up < 9 && solid(x, y - up))
                up++;
            if (up == 9)
                b->x -= b->dir * 330, b->dir = (int8_t)-b->dir;
            else
                b->y -= up * Q;
            for (int k = 0; k < 5 && !up && !solid(x, b->y / Q + 1); k++)
                b->y += Q;
        }
        if (b->age % 50 == 1)
            gn_sound(SO_HOG);
        if (--b->fuse <= 0 || (b->age > 30 && snail_near(b->x / Q, b->y / Q, 10, b->from) >= 0))
            shot_off(b);
        return;
    }
    bool bursts = b->kind == W_SPROUT || b->kind == BIT || b->kind == DROPPING;
    b->vy += GRAVITY;
    if (b->kind == W_SPROUT)
        b->vx += gn.wind / 10;
    b->spin = (int16_t)(b->spin + b->vx / 64);
    int n = (gn_abs(b->vx) > gn_abs(b->vy) ? gn_abs(b->vx) : gn_abs(b->vy)) / Q + 1;
    for (int k = 0; k < n; k++) {
        int nx = b->x + b->vx / n, ny = b->y + b->vy / n;
        bool there = solid(nx / Q, ny / Q);
        if (bursts && (there || snail_near(nx / Q, ny / Q, 9, b->age < 12 ? b->from : -1) >= 0)) {
            b->x = nx, b->y = ny;
            shot_off(b);
            return;
        }
        if (there) {
            bool sx = solid(nx / Q, b->y / Q), sy = solid(b->x / Q, ny / Q);
            int was = gn_abs(b->vx) + gn_abs(b->vy);
            if (sx || !sy)
                b->vx = -b->vx;
            if (sy || !sx)
                b->vy = -b->vy;
            b->vx = b->vx * 150 / 256, b->vy = b->vy * 130 / 256;
            if (was > 260)
                gn_sound(SO_BOUNCE);
            break;
        }
        b->x = nx, b->y = ny;
    }
    if (b->fuse < 200 && b->fuse % 30 == 0 && !bursts)
        gn_sound(SO_TICK);
    if (--b->fuse <= 0)
        shot_off(b);
}

/* ---- snails in the air, and on their one foot ---- */
static void drown(int i)
{
    struct snail *s = &gn.s[i];
    s->state = S_DEAD, s->drowned = 1, s->hp = 0, s->owed = 0;
    gn_puff(PUFF_SPLASH, s->x / Q, gn.water, 14);
    gn_puff(PUFF_BUBBLE, s->x / Q, gn.water + 6, 8);
    gn_sound(SO_SPLASH);
    gn_say(i, SAY_BYE);
}
static void snail_step(int i)
{
    struct snail *s = &gn.s[i];
    if (!alive(i))
        return;
    s->anim++;
    if (s->y / Q > gn.water + 8) {
        drown(i);
        return;
    }
    if (s->state == S_STAND) {
        if (!body(s->x / Q, s->y / Q + 1))
            s->state = S_FLY, s->vx = s->vy = 0;
        else
            s->still = (uint16_t)(s->still < 9999 ? s->still + 1 : 9999);
        return;
    }
    s->vy += GRAVITY;
    if (s->vy > 9 * Q) s->vy = 9 * Q;
    if (s->vx > 9 * Q) s->vx = 9 * Q;
    if (s->vx < -9 * Q) s->vx = -9 * Q;
    int n = (gn_abs(s->vx) > gn_abs(s->vy) ? gn_abs(s->vx) : gn_abs(s->vy)) / Q + 1;
    if (body(s->x / Q, s->y / Q)) {                     /* the ground came up: out of it */
        for (int k = 1; k < 14; k++)
            if (!body(s->x / Q, s->y / Q - k)) {
                s->y -= k * Q;
                break;
            }
        if (body(s->x / Q, s->y / Q)) {
            dig(s->x / Q, s->y / Q - 5, 8);
            return;
        }
    }
    for (int k = 0; k < n; k++) {
        int nx = s->x + s->vx / n, ny = s->y + s->vy / n;
        if (s->vx && body(nx / Q, s->y / Q)) {
            if (!body(nx / Q, s->y / Q - 2) && !body(s->x / Q, s->y / Q - 2) && gn_abs(s->vx) > 60)
                s->y -= 2 * Q, s->vx = s->vx * 7 / 8;
            else
                s->vx = -s->vx * 2 / 5;
            nx = s->x;
        }
        s->x = nx;
        if (!body(s->x / Q, ny / Q)) {
            s->y = ny;
            continue;
        }
        if (s->vy < 0) {
            s->vy = 0;
            break;
        }
        int hit = s->vy;
        while (!body(s->x / Q, s->y / Q + 1))
            s->y += Q;
        if (hit > 1330)                                 /* that was a long way down */
            hurt(i, (hit - 1330) / 40 + 2);
        if (hit > 700 || gn_abs(s->vx) > 420) {
            s->vy = -hit * 3 / 10, s->vx = s->vx * 3 / 5;
            gn_sound(SO_BOUNCE);
        } else {
            s->vx = s->vy = 0, s->state = S_STAND, s->still = 0;
        }
        break;
    }
}
static void crawl(struct snail *s, int dir)
{
    if (s->state != S_STAND)
        return;
    s->dir = (int8_t)dir;
    int x = (s->x + dir * 170) / Q, y = s->y / Q, k = 0;
    while (k < 5 && body(x, y - k))
        k++;
    if (k == 5)
        return;
    y -= k;
    for (int d = 0; d < 5 && !k && !body(x, y + 1); d++)
        y++;
    if (s->anim % 5 == 0 && (s->x + dir * 170) / Q != s->x / Q)
        gn_puff(PUFF_SLIME, x - dir * 7, y, 1);
    s->x += dir * 170, s->y = y * Q, s->still = 0;
    if (!body(x, y + 1))
        s->state = S_FLY, s->vx = dir * 130, s->vy = 0;
}
static void hop(struct snail *s, bool back)
{
    if (s->state != S_STAND)
        return;
    s->state = S_FLY, s->still = 0;
    s->vx = back ? -s->dir * 150 : s->dir * 420, s->vy = back ? -1120 : -760;
    s->y -= Q;
    gn_sound(SO_HOP);
}

/* ---- a turn ---- */
static void phase(int p, int wait) { gn.phase = (uint8_t)p, gn.wait = (int16_t)wait, gn.busy = 0; }
static bool has(int w) { return gn.t[gn.team].ammo[w] != 0; }
static void choose(int w)
{
    if (gn.phase == T_PLAY && w >= 0 && w < WEAPONS && has(w) && !gn.power && !gn.peas && !gn.digging)
        gn.t[gn.team].weapon = (uint8_t)w, gn.tx = me()->x / Q, gn.ty = me()->y / Q - 30, gn_sound(SO_PICK);
}
static void choose_next(int by)
{
    int w = gn.t[gn.team].weapon;
    do w = (w + by + WEAPONS) % WEAPONS; while (!has(w));
    choose(w);
}
static bool next_snail(int t)
{
    for (int k = 1; k <= PER; k++) {
        int i = (gn.t[t].now + k) % PER;
        if (alive(t * PER + i)) {
            gn.t[t].now = (uint8_t)i;
            return true;
        }
    }
    return false;
}
static int teams_left(int *who)
{
    int n = 0;
    for (int t = 0; t < TEAMS; t++) {
        gn.t[t].alive = 0;
        for (int i = t * PER; i < t * PER + PER; i++)
            gn.t[t].alive += alive(i);
        if (gn.t[t].alive)
            n++, *who = t;
    }
    return n;
}
static void turn_new(void)
{
    int who = -2, left = teams_left(&who);
    if (left < 2) {
        gn.winner = (int8_t)(left ? who : -2);
        if (left) {
            gn.t[who].wins++;
            for (int i = who * PER; i < who * PER + PER; i++)
                if (alive(i))
                    gn_say(i, SAY_WIN);
        }
        gn_sound(SO_WIN);
        phase(T_OVER, 0);
        return;
    }
    do gn.team = (uint8_t)((gn.team + 1) % TEAMS); while (!gn.t[gn.team].alive);
    next_snail(gn.team);
    gn.who = (uint8_t)(gn.team * PER + gn.t[gn.team].now);
    me()->armour = 0;
    gn.wind = (int16_t)(gn_rand(161) - 80);
    gn.clock = (int16_t)(gn.secs * 60), gn.power = 0, gn.moved = gn.pointed = gn.peas = gn.digging = gn.fired = gn.hits = 0;
    if (!has(gn.t[gn.team].weapon))
        gn.t[gn.team].weapon = W_SPROUT;
    gn.tx = me()->x / Q, gn.ty = me()->y / Q - 30;
    gn.bot.stage = 0, gn.bot.tries = 0, gn.bot.at = 0;
    gn.held = 0xff;
    gn.turns++;
    gn_say(gn.who, SAY_TURN);
    gn_sound(SO_TURN);
    phase(T_READY, person() ? 240 : 50);
}
static bool still(void)
{
    for (int i = 0; i < SHOTS; i++)
        if (gn.shot[i].on && (gn.shot[i].kind != W_TRAP || gn.shot[i].armed || gn.shot[i].vy))
            return false;
    for (int i = 0; i < SNAILS; i++)
        if (alive(i) && gn.s[i].state == S_FLY)
            return false;
    for (int i = 0; i < PARCELS; i++)
        if (gn.box[i].on && !gn.box[i].landed)
            return false;
    return true;
}
static void spend(int w) { int8_t *a = &gn.t[gn.team].ammo[w]; if (*a > 0) --*a; }
static void away(int ticks)                             /* it's done: a moment to crawl off */
{
    gn.power = 0;
    phase(T_AWAY, ticks);
}
static void fire(void)
{
    struct team *t = &gn.t[gn.team];
    struct snail *s = me();
    int w = t->weapon, c = gn_cos(s->aim) * s->dir, d = gn_sin(s->aim), x = s->x + c * 11 / 16, y = s->y - 7 * Q + d * 11 / 16;
    int go = 300 + gn.power * 18;                       /* the power goes to 100 */
    if (!has(w))
        return;
    if (solid(x / Q, y / Q))
        x = s->x, y = s->y - 7 * Q;
    switch (w) {
    case W_SPROUT:
        throw_it(w, x, y, c * go / 4096, d * go / 4096, 1200);
        gn_sound(SO_LAUNCH);
        break;
    case W_EGG:
    case W_GHERKIN:
    case W_CABBAGE:
        throw_it(w, x, y, c * go / 4096, d * go / 4096, w == W_CABBAGE ? 210 : t->fuse * 60);
        gn_sound(SO_HOP);
        break;
    case W_PEAS: {
        gn_sound(SO_PEA);
        x = s->x, y = s->y - 7 * Q;
        for (int k = 0; k < 700; k++) {
            x += c / 16, y += d / 16;
            int i = snail_near(x / Q, y / Q, 7, gn.who);
            if (i >= 0) {
                hurt(i, 22);
                fling(&gn.s[i], c * 3 / 16, d * 3 / 16 - 200);
                gn_puff(PUFF_STAR, x / Q, y / Q, 5);
                break;
            }
            if (solid(x / Q, y / Q)) {
                dig(x / Q, y / Q, 7);
                gn_puff(PUFF_DIRT, x / Q, y / Q, 6);
                break;
            }
            if (x < 0 || y < -100 * Q || x > WW * Q || y > gn.water * Q)
                break;
            if (k % 9 == 4)
                gn_puff(PUFF_PEA, x / Q, y / Q, 1);
        }
        if (!gn.peas) {
            gn.peas = 1, gn.moved = 1;
            return;
        }
        gn.peas = 0;
        break;
    }
    case W_HOG:
        throw_it(w, s->x + s->dir * 9 * Q, s->y - 2 * Q, s->dir, 0, 480);
        break;
    case W_GULLS:
        for (int i = 0; i < 5; i++)
            throw_it(DROPPING, (int)(gn.tx + (i - 2) * 24) * Q - s->dir * 40 * Q, (-30 - i * 26) * Q, s->dir * 200, 300, 1200);
        gn_sound(SO_GULL);
        break;
    case W_SALT:
        gn_puff(PUFF_SALT, s->x / Q + c * 12 / 4096, s->y / Q - 7 + d * 12 / 4096, s->dir * (s->aim + 128));
        gn_sound(SO_SALT);
        for (int i = 0; i < SNAILS; i++) {
            int dx = (gn.s[i].x - s->x) / Q, dy = (gn.s[i].y - s->y) / Q, far = gn_root(dx * dx + dy * dy);
            if (i != gn.who && alive(i) && far < 48 && (dx * c + dy * d) / 4096 * 10 >= far * 7)
                hurt(i, 38 - far / 4), fling(&gn.s[i], c / 8, d / 8 - 300);
        }
        break;
    case W_MALLET: {
        bool any = false;
        for (int i = 0; i < SNAILS; i++) {
            int dx = (gn.s[i].x - s->x) / Q, dy = (gn.s[i].y - s->y) / Q;
            if (i != gn.who && alive(i) && dx * s->dir > -3 && dx * s->dir < 24 && gn_abs(dy) < 17)
                hurt(i, 18), fling(&gn.s[i], c * 7 / 16, d * 7 / 16 - 350), any = true, gn_puff(PUFF_STAR, gn.s[i].x / Q, gn.s[i].y / Q - 6, 9);
        }
        gn_sound(any ? SO_WHACK : SO_HOP);
        break;
    }
    case W_TRAP:
        throw_it(w, s->x + s->dir * 10 * Q, s->y - 5 * Q, 0, 0, 70);
        gn_sound(SO_CLICK);
        break;
    case W_TROWEL:
        gn.digging = 150, gn.moved = 1;
        spend(w);
        return;
    case W_MAIL: {
        int foot = (int)gn.ty;
        for (int k = 0; k < 26 && body((int)gn.tx, foot); k++)
            foot--;
        if (gn.tx < 8 || gn.tx > WW - 8 || foot < 14 || foot > gn.water - 6 || body((int)gn.tx, foot)) {
            gn_sound(SO_TICK);
            return;
        }
        gn_puff(PUFF_MAIL, s->x / Q, s->y / Q - 6, 8);
        s->x = gn.tx * Q, s->y = foot * Q, s->state = S_FLY, s->vx = s->vy = 0;
        gn_puff(PUFF_MAIL, (int)gn.tx, foot - 6, 8);
        gn_sound(SO_MAIL);
        break;
    }
    case W_LETTUCE:
        s->hp = (int16_t)(s->hp + 40 > 200 ? 200 : s->hp + 40);
        gn_puff(PUFF_STAR, s->x / Q, s->y / Q - 8, 8);
        gn_sound(SO_MUNCH);
        break;
    case W_SHELL:
        s->armour = 1;
        gn_puff(PUFF_STAR, s->x / Q, s->y / Q - 8, 6);
        gn_sound(SO_POP);
        break;
    }
    spend(w);
    if (w != W_LETTUCE && w != W_SHELL && w != W_MAIL)
        gn_say(gn.who, SAY_FIRE), gn.fired = arms[w].aim;
    away(w == W_LETTUCE || w == W_SHELL || w == W_MAIL || w == W_GULLS ? 30 : w == W_TRAP ? 300 : 200);
}
static void drop_parcel(void)
{
    for (int i = 0; i < PARCELS; i++)
        if (!gn.box[i].on) {
            int y;
            for (int k = 0; k < 50; k++) {
                int x = 60 + gn_rand(WW - 120);
                if (stand_at(x, &y, 20)) {
                    gn.box[i] = (struct parcel){ .on = 1, .what = (uint8_t)(gn_rand(3) ? W_EGG + 2 + gn_rand(WEAPONS - 3) : 0), .x = x * Q, .y = -20 * Q };
                    if (gn.box[i].what == W_CABBAGE && gn_rand(2))
                        gn.box[i].what = W_GHERKIN;
                    gn_sound(SO_PARCEL);
                    return;
                }
            }
            return;
        }
}
static void parcels_step(void)
{
    for (int i = 0; i < PARCELS; i++) {
        struct parcel *b = &gn.box[i];
        if (!b->on)
            continue;
        if (!solid(b->x / Q, b->y / Q + 1)) {
            b->y += b->landed ? 2 * Q : 200, b->landed = 0;       /* on its little umbrella */
            if (b->y / Q > gn.water + 6)
                b->on = 0, gn_puff(PUFF_SPLASH, b->x / Q, gn.water, 6);
        } else {
            b->landed = 1;
        }
        int who = snail_near(b->x / Q, b->y / Q - 2, 14, -1);
        if (who >= 0) {
            b->on = 0;
            if (b->what)
                gn.t[team_of(who)].ammo[b->what] += gn.t[team_of(who)].ammo[b->what] >= 0 && gn.t[team_of(who)].ammo[b->what] < 9;
            else
                gn.s[who].hp = (int16_t)(gn.s[who].hp + 30 > 200 ? 200 : gn.s[who].hp + 30);
            gn_puff(PUFF_STAR, b->x / Q, b->y / Q - 6, 8);
            gn_sound(SO_POP);
        }
    }
}

/* ---- the computer's snails ---- */
static int bot_worth(int x, int y, int r, int harm)     /* what a bang there would do for us */
{
    int v = 0, reach = r + 16;
    for (int i = 0; i < SNAILS; i++) {
        if (!alive(i))
            continue;
        int dx = gn.s[i].x / Q - x, dy = gn.s[i].y / Q - 6 - y, d2 = dx * dx + dy * dy;
        if (d2 >= reach * reach) {
            if (team_of(i) != gn.team && d2 < 90 * 90)  /* near is better than nowhere */
                v += (90 - gn_root(d2)) / 12;
            continue;
        }
        int h = harm * (reach - gn_root(d2)) / reach + 1;
        if (h >= gn.s[i].hp)
            h += 30;
        if (gn.water - gn.s[i].y / Q < 60)
            h += 12;
        v += team_of(i) == gn.team ? i == gn.who ? -h * 3 : -h * 2 : h;
    }
    return v;
}
static int bot_try(int w, int dir, int aim, int power, int fuse)
{
    struct snail *s = me();
    int c = gn_cos(aim) * dir, d = gn_sin(aim), x = s->x + c * 11 / 16, y = s->y - 7 * Q + d * 11 / 16, go = 300 + power * 18, vx = c * go / 4096, vy = d * go / 4096;
    if (solid(x / Q, y / Q))
        return -999;
    for (int t = 0; t < 600; t++) {
        vy += GRAVITY;
        if (w == W_SPROUT)
            vx += gn.wind / 10;
        int n = (gn_abs(vx) > gn_abs(vy) ? gn_abs(vx) : gn_abs(vy)) / (2 * Q) + 1;
        for (int k = 0; k < n; k++) {
            int nx = x + vx / n, ny = y + vy / n;
            if (solid(nx / Q, ny / Q) || (w == W_SPROUT && t > 12 && snail_near(nx / Q, ny / Q, 9, -1) >= 0)) {
                if (w == W_SPROUT)
                    return bot_worth(nx / Q, ny / Q, 26, 46);
                bool sx = solid(nx / Q, y / Q), sy = solid(x / Q, ny / Q);
                if (sx || !sy) vx = -vx;
                if (sy || !sx) vy = -vy;
                vx = vx * 150 / 256, vy = vy * 130 / 256;
                break;
            }
            x = nx, y = ny;
        }
        if (y / Q > gn.water || x < -200 * Q || x > (WW + 200) * Q)
            return -999;
        if (w != W_SPROUT && t >= fuse * 60)
            return w == W_GHERKIN ? bot_worth(x / Q, y / Q, 40, 50) : bot_worth(x / Q, y / Q, 27, 46);
    }
    return -999;
}
static void bot_keep(int v, int w, int dir, int aim, int power, int fuse, int x, int y)
{
    if (v <= gn.bot.best || !has(w))
        return;
    gn.bot.best = v, gn.bot.weapon = (int8_t)w, gn.bot.dir = (int8_t)dir, gn.bot.angle = (int16_t)aim, gn.bot.power = (int16_t)power, gn.bot.fuse = (int16_t)fuse, gn.bot.x = x, gn.bot.y = y;
}
static int bot_near(void)
{
    int best = -1, far = 1 << 30;
    for (int i = 0; i < SNAILS; i++)
        if (alive(i) && team_of(i) != gn.team) {
            int d = gn_abs(gn.s[i].x - me()->x) + gn_abs(gn.s[i].y - me()->y) * 2;
            if (d < far)
                far = d, best = i;
        }
    return best;
}
static void bot_close(int kind)                         /* what can be done without lobbing anything */
{
    struct snail *s = me();
    for (int i = 0; i < SNAILS; i++) {
        if (!alive(i) || team_of(i) == gn.team)
            continue;
        int dx = (gn.s[i].x - s->x) / Q, dy = (gn.s[i].y - s->y) / Q, dir = dx < 0 ? -1 : 1, far = gn_root(dx * dx + dy * dy);
        if (gn_abs(dx) < 21 && gn_abs(dy) < 14)
            bot_keep(52 + gn_rand(12), W_MALLET, dir, -20, 0, 3, 0, 0);
        for (int a = -56; a <= 56 && far < 700; a += 2) {
            int c = gn_cos(a) * dir, d = gn_sin(a), x = s->x, y = s->y - 7 * Q;
            if ((dx * c + dy * d) / 4096 * 100 < far * 97)
                continue;
            if (far < 42)
                bot_keep(44, W_SALT, dir, a, 0, 3, 0, 0);
            for (int k = 0; k < 700; k++) {
                x += c / 16, y += d / 16;
                if (solid(x / Q, y / Q) || x < 0 || x > WW * Q || y < -100 * Q || y > WH * Q)
                    break;
                int hit = snail_near(x / Q, y / Q, 7, gn.who);
                if (hit >= 0) {
                    if (team_of(hit) != gn.team)
                        bot_keep(gn.s[hit].hp <= 44 ? 60 : 40, W_PEAS, dir, a, 0, 3, 0, 0);
                    break;
                }
            }
        }
        if (kind >= K_CLEVER) {                         /* from above, if nothing is over them */
            int roof = 0;
            for (int y = 0; y < gn.s[i].y / Q - 12; y++)
                roof |= solid(gn.s[i].x / Q, y);
            if (!roof && gn_abs(dx) > 70)
                bot_keep(38 + (gn.s[i].hp < 50) * 10, W_GULLS, dir, 0, 0, 3, gn.s[i].x / Q + dir * 10, gn.s[i].y / Q);
        }
    }
}
static int bot_step(void)                               /* what it would press */
{
    enum { ANGLES = 40, POWERS = 13, ALL = ANGLES * POWERS * 2 };
    int kind = gn.t[gn.team].kind;
    struct snail *s = me();
    if (gn.phase == T_AWAY) {                           /* off, unless there's a drop */
        for (int i = 0; i < SHOTS; i++)
            if (gn.shot[i].on && gn.shot[i].kind == W_HOG && gn.shot[i].age > 60 && bot_worth(gn.shot[i].x / Q, gn.shot[i].y / Q, 32, 52) > 34)
                return IN_FIRE;
        return 0;
    }
    if (gn.phase != T_PLAY)
        return 0;
    if (gn.peas && gn.wait-- > -40)
        return 0;
    switch (gn.bot.stage) {
    case 0:                                             /* think */
        if (gn.bot.at == 0)
            gn.bot.best = -500, gn.bot.weapon = -1;
        for (int k = 0; k < 24 && gn.bot.at < ALL * 2; k++, gn.bot.at++) {
            int i = gn.bot.at % ALL, a = -62 + i / 2 % ANGLES * 2, p = 22 + i / 2 / ANGLES * 6, dir = i & 1 ? 1 : -1, egg = gn.bot.at >= ALL;
            if (egg && kind == K_EASY)
                continue;
            int w = egg ? has(W_GHERKIN) && gn.turns > 6 ? W_GHERKIN : W_EGG : W_SPROUT, v = bot_try(w, dir, a, p, 3);
            if (v > 12)
                v += gn_rand(kind == K_EASY ? 30 : kind == K_CLEVER ? 12 : 3);
            bot_keep(v, w, dir, a, p, 3, 0, 0);
        }
        if (gn.bot.at < ALL * 2)
            return 0;
        bot_close(kind);
        if (s->hp < 45 && gn.bot.best < 45)
            bot_keep(46, W_LETTUCE, s->dir, s->aim, 0, 3, 0, 0);
        gn.bot.stage = gn.bot.best < 26 && gn.bot.tries < 2 && gn.clock > 600 ? 1 : 2;
        gn.bot.walk = (int16_t)(130 + gn_rand(120)), gn.bot.tries++;
        if (gn.bot.stage == 1 && gn.bot.tries == 2 && kind >= K_CLEVER && has(W_MAIL) && gn.bot.best < 8) {      /* get closer by post */
            int i = bot_near(), y;
            for (int k = 0; i >= 0 && k < 30; k++) {
                int x = gn.s[i].x / Q + (gn_rand(2) ? 1 : -1) * (70 + gn_rand(90));
                if (x > 40 && x < WW - 40 && stand_at(x, &y, 20)) {
                    bot_keep(20, W_MAIL, s->dir, 0, 0, 3, x, y);
                    gn.bot.stage = 2;
                    break;
                }
            }
        }
        if (kind != K_CRAFTY) {
            int e = kind == K_EASY ? 9 : 3;
            gn.bot.angle += (int16_t)(gn_rand(e) - e / 2), gn.bot.power += (int16_t)(gn_rand(e * 2) - e);
        }
        gn.bot.power = (int16_t)(gn.bot.power < 8 ? 8 : gn.bot.power > 100 ? 100 : gn.bot.power);
        return 0;
    case 1: {                                           /* crawl nearer, not off the edge */
        int i = bot_near(), dir = i >= 0 && gn.s[i].x < s->x ? -1 : 1, x = s->x / Q + dir * 14, y = s->y / Q;
        bool floor = false;
        for (int k = -12; k < 34; k++)
            floor |= solid(x, y + k) && y + k < gn.water - 8;
        if (--gn.bot.walk <= 0 || (!floor && s->state == S_STAND)) {
            if (s->state == S_STAND)
                gn.bot.stage = 0, gn.bot.at = 0;
            return 0;
        }
        return (dir < 0 ? IN_L : IN_R) | (gn.bot.walk % 40 == 0 && body(s->x / Q + dir * 5, y - 6) ? IN_HOP : 0);
    }
    case 2:                                             /* point it */
        if (gn.bot.weapon < 0)
            gn.bot.weapon = has(W_SHELL) ? W_SHELL : W_SPROUT, gn.bot.angle = -50, gn.bot.power = 90, gn.bot.dir = s->dir;
        if (gn.t[gn.team].weapon != gn.bot.weapon)
            choose(gn.bot.weapon);
        gn.t[gn.team].fuse = (uint8_t)(gn.bot.fuse ? gn.bot.fuse : 3);
        s->dir = gn.bot.dir, gn.tx = gn.bot.x, gn.ty = gn.bot.y;
        if (s->aim != gn.bot.angle && gn.bot.angle >= -62 && gn.bot.angle <= 62 && arms[gn.bot.weapon].aim) {
            if (gn.ticks & 1)
                s->aim += s->aim < gn.bot.angle ? 1 : -1;
            return 0;
        }
        gn.bot.stage = 3;
        return 0;
    default:
        if (arms[gn.bot.weapon].charge)
            return gn.power < gn.bot.power ? IN_FIRE : 0;
        return gn.ticks % 40 < 4 ? IN_FIRE : 0;
    }
}

/* ---- the whole of it ---- */
static void gn_new(uint32_t seed, int theme)            /* teams, `per`, `health` and `secs` are set already */
{
    gn.seed = seed, gn.theme = (uint8_t)theme;
    for (int i = 0; i < SHOTS; i++) gn.shot[i].on = 0;
    for (int i = 0; i < PARCELS; i++) gn.box[i].on = 0;
    gn.water = TIDE, gn.turns = 0, gn.ticks = 0, gn.winner = -1, gn.warned = 0, gn.power = 0;
    land_make();
}
static bool gn_begin(void)                              /* once the ground is painted and has its ornaments */
{
    if (!snails_place())
        return false;
    for (int t = 0; t < TEAMS; t++) {
        gn.t[t].now = PER - 1, gn.t[t].weapon = W_SPROUT, gn.t[t].fuse = 3;
        for (int w = 0; w < WEAPONS; w++)
            gn.t[t].ammo[w] = arms[w].ammo;
    }
    for (int i = 0, y; i < 4; i++) {                    /* traps somebody left */
        int x = 60 + gn_rand(WW - 120);
        if (stand_at(x, &y, 20) && snail_near(x, y, 46, -1) < 0) {
            struct shot *b = throw_it(W_TRAP, x * Q, y * Q, 0, 0, 70);
            if (b)
                b->from = -1;
        }
    }
    gn.team = (uint8_t)gn_rand(TEAMS);
    turn_new();
    return true;
}
static void control(int in)
{
    struct snail *s = me();
    struct team *t = &gn.t[gn.team];
    int fresh = in & ~gn.held;
    bool points = arms[t->weapon].point && gn.phase == T_PLAY;
    if (gn.digging) {
        int c = gn_cos(s->aim) * s->dir, d = gn_sin(s->aim);
        if (--gn.digging == 0 || (fresh & IN_FIRE)) {
            gn.digging = 0, s->state = S_FLY, s->vx = s->vy = 0;
            away(120);
            return;
        }
        if (gn.digging % 5 == 0) {
            int x = s->x / Q + c * 7 / 4096, y = s->y / Q - 6 + d * 7 / 4096;
            dig(x, y, 10);
            gn_puff(PUFF_DIRT, x, y, 3);
            if (gn.digging % 15 == 0)
                gn_sound(SO_DIG);
            int i = snail_near(x, y, 13, gn.who);
            if (i >= 0)
                hurt(i, 6), fling(&gn.s[i], c / 8, -400);
        }
        int x = s->x + c * 150 / 4096, y = s->y + d * 150 / 4096;
        if (!body(x / Q, y / Q))
            s->x = x, s->y = y;
        return;
    }
    if (points) {
        gn.tx += ((in & IN_R) != 0) * 3 - ((in & IN_L) != 0) * 3, gn.ty += ((in & IN_D) != 0) * 3 - ((in & IN_U) != 0) * 3;
        gn.tx = gn.tx < 0 ? 0 : gn.tx > WW - 1 ? WW - 1 : gn.tx, gn.ty = gn.ty < 0 ? 0 : gn.ty > gn.water ? gn.water : gn.ty;
    } else if (!gn.power) {
        if (in & (IN_L | IN_R))
            crawl(s, in & IN_L ? -1 : 1), gn.moved = 1;
        if (gn.ticks % 2 == 0)
            s->aim = (int8_t)(in & IN_U && s->aim > -62 ? s->aim - 1 : in & IN_D && s->aim < 62 ? s->aim + 1 : s->aim);
        if (fresh & IN_HOP)
            hop(s, false), gn.moved = 1;
        if (fresh & IN_FLIP)
            hop(s, true), gn.moved = 1;
    }
    if (gn.phase == T_AWAY) {
        if (fresh & IN_FIRE)
            for (int i = 0; i < SHOTS; i++)
                if (gn.shot[i].on && gn.shot[i].kind == W_HOG && gn.shot[i].age > 20)
                    shot_off(&gn.shot[i]);
        return;
    }
    if (s->state != S_STAND)
        return;
    if (arms[t->weapon].charge) {
        if (in & IN_FIRE && (gn.power || fresh & IN_FIRE)) {
            gn.power++, gn.moved = 1;
            if (gn.power >= 100)
                fire();
        } else if (gn.power) {
            fire();
        }
    } else if (fresh & IN_FIRE) {
        gn.moved = 1;
        fire();
    }
}
static void gn_change(void)                             /* another of the team, before anything is done */
{
    if (gn.phase == T_PLAY && !gn.moved && next_snail(gn.team))
        gn.who = (uint8_t)(gn.team * PER + gn.t[gn.team].now), gn.tx = me()->x / Q, gn.ty = me()->y / Q - 30, gn_sound(SO_PICK);
}
static void gn_step(int in)
{
    gn.ticks++;
    if (gn.phase == T_OVER) {
        for (int i = 0; i < SNAILS; i++)
            snail_step(i);
        return;
    }
    if (!person())
        in = bot_step();
    if (gn.phase == T_READY && (--gn.wait <= 0 || (person() && in & ~gn.held))) {
        phase(T_PLAY, 0);
        gn.held = 0xff;
    } else if (gn.phase == T_PLAY || gn.phase == T_AWAY) {
        if (alive(gn.who))
            control(in);
        if (gn.phase == T_PLAY) {
            if (!gn.digging && --gn.clock % 60 == 0 && gn.clock <= 300 && gn.clock > 0)
                gn_sound(SO_TICK);
            if (gn.clock <= 0 || !alive(gn.who) || me()->owed) {
                if (gn.clock <= 0 && gn.power)
                    fire();
                gn.digging = 0, gn.power = 0, gn.peas = 0;
                phase(T_SETTLE, 30);
            }
        } else if (--gn.wait <= 0 || !alive(gn.who)) {
            phase(T_SETTLE, 30);
        }
    }
    gn.held = (uint8_t)in;
    for (int i = 0; i < SHOTS; i++)
        if (gn.shot[i].on)
            shot_step(&gn.shot[i]);
    parcels_step();
    for (int i = 0; i < SNAILS; i++)
        if (!(gn.digging && i == gn.who))
            snail_step(i);
    switch (gn.phase) {
    case T_SETTLE:
        gn.wait = still() ? gn.wait - 1 : 30;
        if (++gn.busy > 1500) {                         /* somebody bouncing for ever: enough */
            for (int i = 0; i < SNAILS; i++)
                gn.s[i].vx = 0;
            for (int i = 0; i < SHOTS; i++)
                if (gn.shot[i].kind != W_TRAP)
                    gn.shot[i].on = 0;
            gn.busy = 1200;
        }
        if (gn.wait <= 0) {
            bool any = false;
            for (int i = 0; i < SNAILS; i++)
                any |= alive(i) && gn.s[i].owed;
            if (any)
                phase(T_HURT, 80);
            else {
                if (gn.fired && !gn.hits && alive(gn.who))
                    gn_say(gn.who, SAY_MISS);
                phase(T_DROP, gn.turns % 3 == 2 ? 1 : 0);
            }
        }
        break;
    case T_HURT:                                        /* the numbers go down where everybody can see */
        if (--gn.wait > 0) {
            for (int i = 0; i < SNAILS; i++) {
                struct snail *s = &gn.s[i];
                int by = s->owed > gn.wait ? s->owed / gn.wait : s->owed > 0 && gn.wait < 60;
                if (alive(i) && s->owed)
                    s->owed = (int16_t)(s->owed - by), s->hp = (int16_t)(s->hp > by ? s->hp - by : 0);
            }
        } else {
            for (int i = 0; i < SNAILS; i++)
                if (gn.s[i].owed)
                    gn.s[i].hp = (int16_t)(gn.s[i].hp > gn.s[i].owed ? gn.s[i].hp - gn.s[i].owed : 0), gn.s[i].owed = 0;
            phase(T_GONE, 20);
        }
        break;
    case T_GONE:                                        /* one after the other, with a pop */
        if (--gn.wait <= 0) {
            for (int i = 0; i < SNAILS; i++)
                if (alive(i) && gn.s[i].hp <= 0) {
                    gn.s[i].state = S_DEAD;
                    gn_say(i, SAY_BYE);
                    blast(gn.s[i].x / Q, gn.s[i].y / Q - 5, 15, 16);
                    gn.wait = 50;
                    return;
                }
            phase(T_SETTLE, 10);                        /* and whoever that hurt */
        }
        break;
    case T_DROP:
        if (gn.wait == 1) {
            gn.wait = 2;
            drop_parcel();
        } else if (still()) {
            int n = 0;
            for (int t = 0; t < TEAMS; t++)
                n += gn.t[t].kind != 0;
            if (gn.turns >= n * 9) {                    /* long enough: the water comes up */
                gn.warned = 1, gn.water = (int16_t)(gn.water - 7 < 60 ? 60 : gn.water - 7);
                for (int i = 0; i < SNAILS; i++)
                    if (alive(i) && gn.s[i].y / Q > gn.water + 2)
                        drown(i);
            }
            turn_new();
        }
        break;
    }
}
