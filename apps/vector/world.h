#pragma once
/*
 * VECTOR: Beyond the Grid - what happens (original code; docs/NATIVE.md). A
 * level is boxes to stand on, places where the air is different, devices,
 * things to pick up and machines that have gone wrong, all from levels.py. A
 * `struct world` is one moment of it, small enough for the test to keep a
 * great many. Sixty steps a second, lengths in 1/4096 of a unit (VECTOR is
 * two units tall), no floating point.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/common/sines.h"

enum { P = 4096 };
enum { IN_JUMP = 1, IN_SPIN = 2, IN_DASH = 4, IN_POUND = 8, IN_PULSE = 16 };
enum { A_DOUBLE = 1, A_POUND = 2, A_DASH = 4, A_PULSE = 8, A_CELL5 = 16, A_MAGNET = 32, A_CELL6 = 64, A_WIDE = 128 };
struct in { int ang, go, keys; };               /* which way (0 north, 65536 a turn), how hard (of 256), and the buttons */
enum { F_BOUNCE = 1, F_CRUMB = 2, F_ROUND = 4, F_ORBIT = 8, F_CONV = 16, F_HURT = 32, F_BREAK = 64, F_CRACK = 128, F_GATE = 256, F_BRIDGE = 512, F_POWER = 1024, F_SHOW = 2048,
       F_RAMP_N = 4096, F_RAMP_E = 8192, F_CRUSH = 16384 };
enum { T_CRYSTAL = 1, T_CELL, T_SHARD, T_SKILL, T_CHECK, T_EXIT, T_HINT };
enum { V_WATER = 1, V_WIND, V_CURRENT, V_LIGHT };
enum { D_PLATE = 1, D_NODE, D_GLYPH };          /* stamped on; pulsed (for a while, or for good); pulsed in the right order */
enum { C_CRAB = 1, C_HOP, C_DRONE, C_TURRET, C_CHARGER, C_SHELL, C_EEL, C_BAR, C_JET, C_SAW, C_HARVESTER, C_FOREMAN, C_WARDEN, C_NULL };
enum { MAX_BOX = 230, MAX_THING = 150, MAX_FOE = 40, MAX_PATH = 64, MAX_PROP = 160, MAX_DEV = 16, MAX_VOL = 16, MAX_CHAN = 8, MAX_CRUMB = 6, MAX_ORB = 24, MAX_RING = 4, CELLS = 4 };
enum { E_JUMP = 1, E_LAND = 2, E_CRYSTAL = 4, E_CELL = 8, E_SHARD = 16, E_SKILL = 32, E_CHECK = 64, E_EXIT = 128, E_HURT = 256, E_FALL = 512, E_SPRING = 1024, E_SPIN = 2048, E_DASH = 4096, E_STAMP = 8192, E_PULSE = 16384,
       E_BONK = 32768, E_BREAK = 65536, E_SWITCH = 131072, E_OPEN = 262144, E_CRACK = 524288, E_SPLASH = 1048576, E_SHOT = 2097152, E_ROAR = 4194304, E_BOSS = 8388608, E_BOOM = 16777216, E_WRONG = 33554432,
       E_DOUBLE = 67108864, E_CLANG = 134217728, E_GRAV = 268435456, E_SWIM = 536870912, E_STEP = 1073741824 };

struct box { int32_t x, z, hx, hz, top, bot, rise, mx, my, mz; int16_t period, phase, flags, style, arg, chan; };
struct thing { int32_t x, y, z; int16_t kind, arg; };
struct foedef { int32_t x, y, z, a, b; int16_t c, kind; };
struct prop { int32_t x, y, z; int16_t kind, arg; };
struct dev { int32_t x, y, z; int16_t kind, chan, arg; };
struct vol { int32_t x, z, hx, hz, top, bot, mx, my, mz; int16_t kind; };
struct level {
    int zone, nbox, nthing, nfoe, npath, nprop, ndev, nvol, ncrys, yaw0, glitch, boss, par, ride;
    int32_t x0, y0, z0, floor;                  /* floor: nobody comes back from there */
    struct box box[MAX_BOX];
    struct thing thing[MAX_THING];
    struct foedef foe[MAX_FOE];
    int16_t path[MAX_PATH];                     /* the boxes to go by, in order */
    struct prop prop[MAX_PROP];
    struct dev dev[MAX_DEV];
    struct vol vol[MAX_VOL];
};
struct foe { int32_t x, y, z, vx, vz; int16_t t, yaw, stun; uint8_t state, hits; };
struct orb { int32_t x, y, z, vx, vy, vz; int16_t t, kind; };
struct ring { int32_t x, y, z, r; int16_t t, mine; };
struct boss { int32_t x, y, z, vx, vz, hx, hz; int16_t t, state, hits, yaw, n, shield; };
struct world {
    int32_t x, y, z, vx, vy, vz;
    int32_t s, v, ss, cs;                       /* in the cart: how far along, how fast; the same place as s_ and c_ here */
    int32_t sx, sy, sz, cx, cy, cz;             /* where he last stood safely; the last checkpoint */
    uint16_t yaw, cyaw;
    int16_t on;                                 /* the box he is on, or -1 */
    uint8_t ground, coyote, want, was, sprung, jumps, cells, over, wet, skills, boss_on, hitby;
    int16_t swift, chain, chaint;               /* still going from a dash; how many he has seen to without a rest, and how long that counts */
    int16_t dash, dashed, spin, pound, pulse, safe, down, stun, done, crys, at, check, kills, grav, stroke, restarts, falls, again;
    uint32_t time, events;
    uint32_t got[(MAX_THING + 31) / 32], broke[(MAX_BOX + 31) / 32];
    uint8_t shards;
    int8_t skill, hint;                         /* just been given; just been near */
    struct { int16_t box, t; } crumb[MAX_CRUMB];
    int16_t lit[MAX_DEV];                       /* steps left, or -1 for good */
    uint32_t since[MAX_CHAN];                   /* when the channel came on; 0: it is off */
    struct foe foe[MAX_FOE];
    struct orb orb[MAX_ORB];
    struct ring ring[MAX_RING];
    struct boss b;
};

/* ---- the level, out of its file ---- */
static int w16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static int32_t len_at(const uint8_t *p) { return w16(p) * (P / 16); }
enum { HEAD = 32, BOX = 32, THING = 10, FOE = 14, PROP = 10, DEV = 12, VOL = 20 };
/* False if it isn't one: nothing in it is believed without looking. */
static bool level_read(struct level *l, const uint8_t *p, uint32_t len)
{
    if (len < HEAD)
        return false;
    l->zone = w16(p), l->x0 = len_at(p + 2), l->y0 = len_at(p + 4), l->z0 = len_at(p + 6), l->floor = len_at(p + 8), l->yaw0 = w16(p + 10) * 16384;
    l->nbox = w16(p + 12), l->nthing = w16(p + 14), l->nfoe = w16(p + 16), l->npath = w16(p + 18), l->nprop = w16(p + 20), l->ndev = w16(p + 22), l->nvol = w16(p + 24), l->glitch = w16(p + 26), l->boss = w16(p + 28), l->par = w16(p + 30);
    if (l->zone < 0 || l->zone > 3 || l->nbox < 1 || l->nbox > MAX_BOX || l->nthing < 0 || l->nthing > MAX_THING || l->nfoe < 0 || l->nfoe > MAX_FOE || l->npath < 2 || l->npath > MAX_PATH || l->nprop < 0 || l->nprop > MAX_PROP
        || l->ndev < 0 || l->ndev > MAX_DEV || l->nvol < 0 || l->nvol > MAX_VOL || l->boss < -1 || l->boss >= l->nfoe || l->par < 1
        || len < (uint32_t)(HEAD + l->nbox * BOX + l->nthing * THING + l->nfoe * FOE + l->npath * 2 + l->nprop * PROP + l->ndev * DEV + l->nvol * VOL))
        return false;
    l->ride = l->glitch == 2, l->glitch = l->glitch == 1;
    p += HEAD, l->ncrys = 0;
    for (int i = 0; i < l->nbox; i++, p += BOX) {
        struct box *b = &l->box[i];
        *b = (struct box){ len_at(p), len_at(p + 2), len_at(p + 4), len_at(p + 6), len_at(p + 8), len_at(p + 10), len_at(p + 12), len_at(p + 14), len_at(p + 16), len_at(p + 18),
                           (int16_t)w16(p + 20), (int16_t)w16(p + 22), (int16_t)w16(p + 24), (int16_t)w16(p + 26), (int16_t)w16(p + 28), (int16_t)w16(p + 30) };
        if (b->hx < P / 8 || b->hz < P / 8 || b->top <= b->bot || b->period < 0 || b->phase < 0 || b->style < 0 || b->style > 63 || b->chan < -1 || b->chan >= MAX_CHAN || b->arg < 0 || b->arg > 50
            || (b->flags & (F_GATE | F_BRIDGE | F_POWER) && b->chan < 0))
            return false;
        if (b->flags & F_BREAK)
            l->ncrys += b->arg;
    }
    for (int i = 0; i < l->nthing; i++, p += THING) {
        l->thing[i] = (struct thing){ len_at(p + 2), len_at(p + 4), len_at(p + 6), (int16_t)w16(p), (int16_t)w16(p + 8) };
        if (l->thing[i].kind < T_CRYSTAL || l->thing[i].kind > T_HINT || l->thing[i].arg < 0 || l->thing[i].arg > (l->thing[i].kind == T_SHARD ? 2 : l->thing[i].kind == T_SKILL ? 3 : 63))
            return false;
        l->ncrys += l->thing[i].kind == T_CRYSTAL;
    }
    for (int i = 0; i < l->nfoe; i++, p += FOE) {
        l->foe[i] = (struct foedef){ len_at(p + 2), len_at(p + 4), len_at(p + 6), len_at(p + 8), len_at(p + 10), (int16_t)w16(p + 12), (int16_t)w16(p) };
        if (l->foe[i].kind < C_CRAB || l->foe[i].kind > C_NULL || l->foe[i].c < 1 || (l->foe[i].kind >= C_HARVESTER) != (i == l->boss))
            return false;
    }
    for (int i = 0; i < l->npath; i++, p += 2) {
        l->path[i] = (int16_t)w16(p);
        if (l->path[i] < 0 || l->path[i] >= l->nbox)
            return false;
    }
    for (int i = 0; i < l->nprop; i++, p += PROP)
        l->prop[i] = (struct prop){ len_at(p + 2), len_at(p + 4), len_at(p + 6), (int16_t)w16(p), (int16_t)w16(p + 8) };
    for (int i = 0; i < l->ndev; i++, p += DEV) {
        l->dev[i] = (struct dev){ len_at(p + 2), len_at(p + 4), len_at(p + 6), (int16_t)w16(p), (int16_t)w16(p + 8), (int16_t)w16(p + 10) };
        if (l->dev[i].kind < D_PLATE || l->dev[i].kind > D_GLYPH || l->dev[i].chan < 0 || l->dev[i].chan >= MAX_CHAN || l->dev[i].arg < 0)
            return false;
    }
    for (int i = 0; i < l->nvol; i++, p += VOL) {
        l->vol[i] = (struct vol){ len_at(p + 2), len_at(p + 4), len_at(p + 6), len_at(p + 8), len_at(p + 10), len_at(p + 12), len_at(p + 14), len_at(p + 16), len_at(p + 18), (int16_t)w16(p) };
        if (l->vol[i].kind < V_WATER || l->vol[i].kind > V_LIGHT)
            return false;
    }
    for (int i = 0, any = 0; l->ride && i <= l->nbox; i++) {         /* a way to ride on has a piece to begin with */
        if (i == l->nbox) { if (!any) return false; break; }
        any |= l->box[i].arg && l->box[i].arg != 3 && !l->box[i].style;
    }
    return true;
}

/* ---- boxes ---- */
struct at { int32_t x, y, z; };                 /* how far a box has gone from its place */
static struct at box_at(const struct world *w, const struct box *b, uint32_t t)
{
    if (b->flags & F_GATE) {                    /* down it goes */
        if (!w->since[b->chan])
            return (struct at){ 0, 0, 0 };
        return (struct at){ 0, -(int32_t)MIN((uint32_t)(t - w->since[b->chan]) * 320u, (uint32_t)(b->top - b->bot + P / 4)), 0 };
    }
    if (!b->period)
        return (struct at){ 0, 0, 0 };
    if (b->flags & F_POWER) {
        if (!w->since[b->chan])
            return (struct at){ 0, 0, 0 };
        t -= w->since[b->chan];
    }
    uint32_t n = (t + (uint32_t)b->phase) % (uint32_t)b->period;
    if (b->flags & F_CRUSH) {                   /* waits up there, comes down hard, and goes up slowly */
        int k = (int)(n * 1024 / (uint32_t)b->period), d = k < 420 ? 0 : k < 500 ? (k - 420) * (k - 420) * 1024 / 6400 : k < 640 ? 1024 : k < 960 ? 1024 - (k - 640) * 1024 / 320 : 0;
        return (struct at){ (int32_t)((int64_t)b->mx * d >> 10), (int32_t)((int64_t)b->my * d >> 10), (int32_t)((int64_t)b->mz * d >> 10) };
    }
    int a = (int)((uint64_t)n * 65536 / (uint32_t)b->period), s = fsin(a), c = fcos(a);
    if (b->flags & F_ORBIT)
        return (struct at){ (int32_t)((int64_t)b->mx * s >> 14), (int32_t)((int64_t)b->my * c >> 14), (int32_t)((int64_t)b->mz * c >> 14) };
    c = 16384 - c;
    return (struct at){ (int32_t)((int64_t)b->mx * c >> 15), (int32_t)((int64_t)b->my * c >> 15), (int32_t)((int64_t)b->mz * c >> 15) };
}
/* How high it is at (dx, dz) from its middle; past an edge, as high as the edge. */
static int32_t surface(const struct box *b, int32_t dx, int32_t dz)
{
    if (!(b->flags & (F_RAMP_N | F_RAMP_E)))
        return b->top;
    int32_t d = b->flags & F_RAMP_N ? dz : dx, h = b->flags & F_RAMP_N ? b->hz : b->hx;
    d = MAX(-h, MIN(h, d));
    return b->top + (int32_t)((int64_t)b->rise * (d + h) / (2 * h));
}
static bool over(const struct box *b, int32_t dx, int32_t dz, int32_t r)        /* within r of being on it */
{
    if (b->flags & F_ROUND) {
        int64_t q = b->hx + r;
        return q > 0 && (int64_t)dx * dx + (int64_t)dz * dz < q * q;
    }
    return ABS(dx) < b->hx + r && ABS(dz) < b->hz + r;
}
enum { CRUMB_HOLDS = 45, CRUMB_BACK = 260 };
static int crumb_of(const struct world *w, int box)
{
    for (int i = 0; i < MAX_CRUMB; i++)
        if (w->crumb[i].t && w->crumb[i].box == box)
            return w->crumb[i].t;
    return 0;
}
static bool broken(const struct world *w, int i) { return w->broke[i / 32] >> (i % 32) & 1; }
static bool gone(const struct level *l, const struct world *w, int i)
{
    const struct box *b = &l->box[i];
    return b->flags & F_SHOW || (b->flags & (F_BREAK | F_CRACK) && broken(w, i)) || (b->flags & F_BRIDGE && !w->since[b->chan]) || (b->flags & F_CRUMB && crumb_of(w, i) > CRUMB_HOLDS);
}
static bool far_off(const struct box *b, int32_t x, int32_t z) { return ABS(b->x - x) > b->hx + ABS(b->mx) + 4 * P || ABS(b->z - z) > b->hz + ABS(b->mz) + 4 * P; }
static bool got(const struct world *w, int i) { return w->got[i / 32] >> (i % 32) & 1; }
/* The box under a place, and how high; -1 for none. */
static int under(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z, int32_t *h)
{
    int best = -1;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (far_off(b, x, z) || gone(l, w, i))
            continue;
        struct at m = box_at(w, b, w->time);
        int32_t dx = x - b->x - m.x, dz = z - b->z - m.z;
        if (!over(b, dx, dz, P / 4))
            continue;
        int32_t s = surface(b, dx, dz) + m.y;
        if (s <= y + P / 2 && (best < 0 || s > *h))
            best = i, *h = s;
    }
    return best;
}
static bool in_vol(const struct vol *v, int32_t x, int32_t y, int32_t z) { return ABS(x - v->x) < v->hx && ABS(z - v->z) < v->hz && y < v->top && y > v->bot; }

/* ---- VECTOR ---- */
enum { RAD = 2100, TALL = 7600, STEP = 1900, RUN = 880, LEAP = 1970, LEAP2 = 1790, RISE = 100, FALL = 152, FAST = 3000, DASH = 15, DSPEED = 1650, SPRING = 2940, SWIFT = 1300, SPIN = 24, WADE = 520, PULSE = 24, PULSE_WAIT = 50, STAMP_R = 4 * P };

static int most_cells(const struct world *w) { return CELLS + !!(w->skills & A_CELL5) + !!(w->skills & A_CELL6); }
static void cart_put(const struct level *l, struct world *w, int32_t s);
static void world_start(const struct level *l, struct world *w, int skills)
{
    __builtin_memset(w, 0, sizeof *w);
    w->x = w->sx = w->cx = l->x0, w->y = w->sy = w->cy = l->y0, w->z = w->sz = w->cz = l->z0, w->yaw = w->cyaw = (uint16_t)l->yaw0;
    w->on = -1, w->skills = (uint8_t)skills, w->cells = (uint8_t)most_cells(w), w->check = -1, w->skill = w->hint = -1, w->time = 1, w->grav = 256;
    for (int i = 0; i < l->nfoe; i++)
        w->foe[i] = (struct foe){ .x = l->foe[i].x, .y = l->foe[i].y, .z = l->foe[i].z, .t = (int16_t)(i * 7) };
    if (l->boss >= 0)
        w->b.x = w->b.hx = l->foe[l->boss].x, w->b.y = l->foe[l->boss].y, w->b.z = w->b.hz = l->foe[l->boss].z, w->b.yaw = (int16_t)32767;
    if (l->ride) w->ss = w->cs = 4 * P, cart_put(l, w, w->ss), w->v = 0, w->ground = 1;
}
static void put_down(struct world *w)
{
    w->vx = w->vy = w->vz = 0;
    w->ground = 0, w->on = -1, w->safe = 100, w->dash = w->dashed = w->spin = w->pound = w->sprung = w->stun = w->pulse = 0, w->jumps = 0;
}
static void fell(struct world *w)               /* off the edge of the world */
{
    if (w->down || w->done)
        return;
    w->events |= E_FALL;
    w->falls++, w->down = 50;
    if (w->cells) w->cells--;
}
static void hurt(struct world *w, int32_t fx, int32_t fz)
{
    if (w->safe || w->down || w->done || w->dash > 2)
        return;
    w->events |= E_HURT;
    if (w->cells) w->cells--;
    if (!w->cells) {
        w->down = 70;
        return;
    }
    int a = fatan(w->x - fx, w->z - fz);
    w->safe = 110, w->stun = 16, w->dash = w->spin = w->pound = 0, w->on = -1, w->ground = 0;
    w->vx = 620 * fsin(a) >> 14, w->vz = 620 * fcos(a) >> 14, w->vy = w->wet ? 400 : 1150;
}
static int32_t toward(int32_t v, int32_t to, int32_t by) { return v < to ? MIN(v + by, to) : MAX(v - by, to); }
static int64_t dist2(int32_t dx, int32_t dy, int32_t dz) { return (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz; }
static bool near_to(int32_t dx, int32_t dy, int32_t dz, int32_t r) { return dist2(dx, dy, dz) < (int64_t)r * r; }

/* Another of them seen to. One after another is worth something: every fourth, a cell. */
static void bonk(struct world *w)
{
    w->events |= E_BONK, w->kills++, w->chain++, w->chaint = 170;
    if (w->chain % 4 == 0 && w->cells < most_cells(w)) w->cells++, w->events |= E_CELL;
}
static void crack(struct world *w, int box)
{
    if (crumb_of(w, box))
        return;
    for (int i = 0; i < MAX_CRUMB; i++)
        if (!w->crumb[i].t) {
            w->crumb[i].box = (int16_t)box, w->crumb[i].t = 1;
            w->events |= E_CRACK;
            return;
        }
}
static void smash(const struct level *l, struct world *w, int i)
{
    w->broke[i / 32] |= 1u << (i % 32);
    w->events |= E_BREAK, w->hitby = (uint8_t)i;
    if (l->box[i].flags & F_BREAK && l->box[i].arg)
        w->crys = (int16_t)(w->crys + l->box[i].arg), w->events |= E_CRYSTAL;
}
/* What a spin (or a stamp) does to the boxes about him. */
static void smash_near(const struct level *l, struct world *w, int32_t r, int flags)
{
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (!(b->flags & flags) || far_off(b, w->x, w->z) || broken(w, i))
            continue;
        if (over(b, w->x - b->x, w->z - b->z, r) && w->y < b->top + P && w->y + TALL > b->bot)
            smash(l, w, i);
    }
}

/* Walls push him out. */
static void walls(const struct level *l, struct world *w, int32_t y)            /* y: how high he was */
{
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (far_off(b, w->x, w->z) || gone(l, w, i))
            continue;
        struct at m = box_at(w, b, w->time);
        int32_t dx = w->x - b->x - m.x, dz = w->z - b->z - m.z;
        if (!over(b, dx, dz, RAD))
            continue;
        int32_t s = surface(b, dx, dz) + m.y, up = s - w->y;
        if (up <= (w->ground ? STEP : STEP / 3) || w->y + TALL <= b->bot + m.y)
            continue;
        if (!w->ground && w->vy <= 0 && y >= s - STEP / 3 - P / 8)
            continue;                           /* he is coming down on it, not walking into it */
        if (b->flags & F_CRUSH && w->y + TALL < b->bot + m.y + P * 3 / 2)
            continue;                           /* that is not a wall: that is the hammer */
        int32_t nx = 0, nz = 0;                 /* the way out */
        if (b->flags & F_ROUND) {
            int d = MAX(fsqrt((int64_t)dx * dx + (int64_t)dz * dz), 1);
            nx = (int32_t)((int64_t)dx * 16384 / d), nz = (int32_t)((int64_t)dz * 16384 / d);
            w->x = b->x + m.x + (int32_t)((int64_t)nx * (b->hx + RAD) >> 14), w->z = b->z + m.z + (int32_t)((int64_t)nz * (b->hx + RAD) >> 14);
        } else {
            int32_t ox = b->hx + RAD - ABS(dx), oz = b->hz + RAD - ABS(dz);
            if (ox < oz)
                nx = dx < 0 ? -16384 : 16384, w->x += dx < 0 ? -ox : ox;
            else
                nz = dz < 0 ? -16384 : 16384, w->z += dz < 0 ? -oz : oz;
        }
        int32_t in = (int32_t)(((int64_t)w->vx * nx + (int64_t)w->vz * nz) >> 14);
        if (in < 0)
            w->vx -= (int32_t)((int64_t)in * nx >> 14), w->vz -= (int32_t)((int64_t)in * nz >> 14);
        if (b->flags & F_HURT)
            hurt(w, b->x, b->z);
    }
}

static void stamp(const struct level *l, struct world *w);
static void foes_hit(const struct level *l, struct world *w, int32_t r, int how);
enum { BY_SPIN = 1, BY_STAMP, BY_DASH, BY_PULSE };

static void vector_step(const struct level *l, struct world *w, const struct in *in)
{
    int press = in->keys & ~w->was;
    w->was = (uint8_t)in->keys;
    if (w->on >= 0) {                           /* carried along */
        const struct box *b = &l->box[w->on];
        struct at a = box_at(w, b, w->time - 1), c = box_at(w, b, w->time);
        w->x += c.x - a.x, w->y += c.y - a.y, w->z += c.z - a.z;
        if (b->flags & F_CONV)
            w->x += b->mx / 60, w->z += b->mz / 60;
    }
    /* what the air is like */
    bool wet = false, light = false;
    int32_t wind = 0, top = 0;
    for (int i = 0; i < l->nvol; i++) {
        const struct vol *v = &l->vol[i];
        if (!in_vol(v, w->x, w->y + (v->kind == V_WATER ? TALL / 2 : P / 4), w->z))
            continue;
        if (v->kind == V_WATER) wet = true, top = v->top;
        else if (v->kind == V_LIGHT) light = true;
        else if (v->kind == V_CURRENT) w->x += v->mx / 60, w->y += v->my / 60, w->z += v->mz / 60;
        else wind = MAX(v->my, P);
    }
    if (l->glitch) {                            /* the Core forgets which way is down */
        int k = (int)(w->time % 600);
        light |= k >= 360;
        if (k == 360 || k == 0) w->events |= E_GRAV;
    }
    if (wet != w->wet) {
        w->events |= E_SPLASH, w->wet = wet;
        if (wet) w->vy /= 3, w->pound = 0;
    }
    w->grav = light ? 112 : 256;
    bool pushing = in->go > 60 && !w->stun;
    if (w->swift && (w->ground || wet || w->stun || w->pound || !--w->swift)) w->swift = 0;
    int run = (wet ? WADE : w->swift ? SWIFT : RUN) * MIN(in->go, 256) / 256, grip = w->ground ? pushing ? 96 : 130 : wet ? 34 : 52;
    if (w->dash) {
        w->dash--;
        int v = wet ? DSPEED * 3 / 4 : DSPEED;
        w->vx = v * fsin(w->yaw) >> 14, w->vz = v * fcos(w->yaw) >> 14;
        if (!w->dash)
            w->vx = w->vx * 5 / 8, w->vz = w->vz * 5 / 8;           /* out of it at a run and a bit */
    } else if (w->pound) {
        w->vx = w->vx * 3 / 4, w->vz = w->vz * 3 / 4;
    } else if (!w->stun) {
        int32_t tx = pushing ? run * fsin(in->ang) >> 14 : 0, tz = pushing ? run * fcos(in->ang) >> 14 : 0, dx = tx - w->vx, dz = tz - w->vz;
        int d = fsqrt((int64_t)dx * dx + (int64_t)dz * dz);
        if (d <= grip)
            w->vx = tx, w->vz = tz;
        else
            w->vx += dx * grip / d, w->vz += dz * grip / d;
        if (pushing)
            w->yaw = (uint16_t)(w->yaw + MAX(-3800, MIN(3800, turn_to(w->yaw, in->ang))));
    } else {
        w->stun--;
    }
    if (press & IN_JUMP)
        w->want = 8;
    if (w->stroke)
        w->stroke--;
    if (wet && !w->ground && !w->stun && in->keys & IN_JUMP && !w->stroke && !w->dash) {        /* a stroke; at the top, out he comes */
        bool out = w->y + TALL * 3 / 4 > top;
        w->vy = out ? LEAP : 620, w->stroke = 16, w->want = 0, w->jumps = 0, w->sprung = 0;
        w->events |= out ? E_JUMP : E_SWIM;
    }
    if (w->want) {
        w->want--;
        if ((w->ground || w->coyote) && !w->stun && !w->pound) {
            w->vy = wet ? 800 : LEAP, w->ground = 0, w->coyote = 0, w->want = 0, w->on = -1, w->sprung = 0, w->jumps = 0, w->stroke = 16;
            w->events |= E_JUMP;
            if (w->dash && !wet) w->dash = 0, w->swift = 90;           /* out of a dash, and he keeps the speed */
        } else if (!w->ground && !wet && w->want == 7 && w->skills & A_DOUBLE && !w->jumps && !w->stun && !w->pound) {
            w->vy = LEAP2, w->want = 0, w->jumps = 1, w->sprung = 0;
            w->events |= E_DOUBLE;
            if (w->dash) w->dash = 0, w->swift = 90;
        }
    }
    if (press & IN_DASH && w->skills & A_DASH && !w->dash && !w->dashed && !w->stun && !w->pound) {
        w->dash = DASH, w->dashed = 40;
        if (pushing)
            w->yaw = (uint16_t)in->ang;
        w->vy = 0, w->sprung = 0;
        w->events |= E_DASH;
    }
    if (w->dashed && (w->dashed > 1 || w->ground || wet))       /* once in the air, and not again at once on the ground */
        w->dashed--;
    if (press & IN_SPIN && !w->spin && !w->stun && !w->pound) {
        w->spin = SPIN + 14;
        if (!w->ground && !wet && w->vy < 260)
            w->vy = 260;
        w->events |= E_SPIN;
    }
    if (w->spin) {
        w->spin--;
        if (w->spin > 14) {
            int32_t r = w->skills & A_WIDE ? 13 * P / 4 : 10 * P / 4;
            foes_hit(l, w, r, BY_SPIN);
            smash_near(l, w, r - P, F_BREAK);
        }
    }
    if (press & IN_POUND && w->skills & A_POUND && !w->ground && !wet && !w->pound && !w->stun)
        w->pound = 1, w->dash = w->spin = 0, w->vy = 500;
    if (w->pound && w->pound < 60)
        w->pound++;
    if (w->pulse)
        w->pulse--;
    if (press & IN_PULSE && w->skills & A_PULSE && !w->pulse && !w->stun)
        w->pulse = PULSE + PULSE_WAIT, w->events |= E_PULSE;
    if (w->pulse > PULSE_WAIT) {                /* the ring goes out */
        int32_t r = (PULSE + PULSE_WAIT - w->pulse + 2) * (9 * P / PULSE);
        foes_hit(l, w, r, BY_PULSE);
        for (int i = 0; i < l->ndev; i++) {
            const struct dev *d = &l->dev[i];
            if (d->kind == D_PLATE || w->lit[i] < 0 || (w->lit[i] && d->kind == D_GLYPH) || !near_to(w->x - d->x, w->y - d->y, w->z - d->z, r))
                continue;
            if (d->kind == D_GLYPH) {           /* the ones before it first */
                bool wrong = false;
                for (int k = 0; k < l->ndev; k++)
                    wrong |= l->dev[k].chan == d->chan && l->dev[k].kind == D_GLYPH && l->dev[k].arg < d->arg && !w->lit[k];
                if (wrong) {
                    for (int k = 0; k < l->ndev; k++)
                        if (l->dev[k].chan == d->chan && w->lit[k] >= 0) w->lit[k] = 0;
                    w->events |= E_WRONG, w->pulse = PULSE_WAIT;
                    break;
                }
                w->lit[i] = 32000, w->events |= E_SWITCH;
                w->pulse = PULSE_WAIT;          /* one at a time */
                break;
            }
            if (!w->lit[i]) w->events |= E_SWITCH;
            w->lit[i] = d->arg ? d->arg : -1;
        }
    }
    if (w->coyote)
        w->coyote--;
    int32_t y = w->y;
    if (w->dash && !wet) {
        w->vy = 0;
    } else if (wet) {
        w->vy = MAX(w->vy - 26, -330);
        if (w->dash) w->vy = in->keys & IN_JUMP ? 500 : 0;
    } else if (w->pound) {
        w->vy = w->pound < 11 ? 0 : -3300;
    } else {
        w->vy -= (w->vy <= 0 ? FALL : !(in->keys & IN_JUMP) && !w->sprung ? RISE * 5 / 2 : RISE) * w->grav / 256;       /* down is quicker than up */
        w->vy = MAX(w->vy, -FAST);
        if (wind && w->vy < wind / 60 + 500)
            w->vy += 190;
    }
    w->x += w->vx, w->z += w->vz, w->y += w->vy;
    walls(l, w, y);
    /* what is over his head, and under his feet */
    int best = -1;
    int32_t h = 0;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (far_off(b, w->x, w->z) || gone(l, w, i))
            continue;
        struct at m = box_at(w, b, w->time);
        int32_t dx = w->x - b->x - m.x, dz = w->z - b->z - m.z;
        if (!over(b, dx, dz, RAD / 2))
            continue;
        int32_t s = surface(b, dx, dz) + m.y, u = b->bot + m.y;
        if (b->flags & F_CRUSH && w->y + TALL > u && w->y < u) {        /* under the hammer */
            if (w->ground || w->vy <= 0) hurt(w, b->x, b->z + 1);
            if (w->vy > 0) w->vy = 0;
            continue;
        }
        if (w->vy > 0 && y + TALL <= u + P / 8 && w->y + TALL > u)
            w->y = u - TALL, w->vy = 0;
        bool feet = w->ground ? w->y <= s + STEP / 2 && y >= s - STEP : w->y <= s && y >= s - STEP / 3 - P / 8;
        if (w->vy <= 0 && feet && (best < 0 || s > h))
            best = i, h = s;
    }
    if (best >= 0) {
        const struct box *b = &l->box[best];
        bool stamped = w->pound != 0;
        if (!w->ground && w->vy < -700)
            w->events |= E_LAND;
        w->y = h, w->sprung = 0, w->jumps = 0;
        w->ground = 1, w->on = (int16_t)best, w->coyote = 7, w->pound = 0;
        if (w->vy < 0) w->vy = 0;
        if (stamped) {
            stamp(l, w);
            if (b->flags & (F_CRACK | F_BREAK) && !broken(w, best)) {
                smash(l, w, best);
                w->ground = 0, w->on = -1, w->coyote = 0, w->vy = -400;
                return;
            }
        }
        if (b->flags & F_BOUNCE) {
            w->vy = stamped ? SPRING * 5 / 4 : SPRING, w->ground = 0, w->on = -1, w->coyote = 0, w->sprung = 1, w->dashed = 0;
            w->events |= E_SPRING;
        } else if (b->flags & F_HURT) {
            hurt(w, w->x - fsin(w->yaw), w->z - fcos(w->yaw));
        } else {
            if (b->flags & F_CRUMB)
                crack(w, best);
            else if (!b->period && !(b->flags & (F_BREAK | F_CRACK | F_CONV | F_BRIDGE | F_GATE)) && over(b, w->x - b->x, w->z - b->z, -P * 3 / 4) && !w->safe && !w->stun)
                w->sx = w->x, w->sy = w->y, w->sz = w->z;
            for (int k = w->at; k < l->npath && k < w->at + 6; k++)
                if (l->path[k] == best)
                    w->at = (int16_t)k;
        }
    } else {
        w->ground = 0, w->on = -1;
    }
    if (w->y < l->floor)
        fell(w);
}

/* ---- things, devices ---- */
static void stamp(const struct level *l, struct world *w)
{
    w->events |= E_STAMP;
    foes_hit(l, w, STAMP_R, BY_STAMP);
    smash_near(l, w, 3 * P / 2, F_BREAK);
    for (int i = 0; i < l->ndev; i++) {
        const struct dev *d = &l->dev[i];
        if (d->kind == D_PLATE && !w->lit[i] && ABS(w->y - d->y) < P && ABS(w->x - d->x) < 2 * P && ABS(w->z - d->z) < 2 * P)
            w->lit[i] = d->arg ? d->arg : -1, w->events |= E_SWITCH;
    }
}
static void channels(const struct level *l, struct world *w)
{
    uint8_t has[MAX_CHAN] = { 0 }, dark[MAX_CHAN] = { 0 };
    for (int i = 0; i < l->ndev; i++) {
        if (w->lit[i] > 0 && l->dev[i].kind != D_GLYPH)
            w->lit[i]--;
        has[l->dev[i].chan] = 1;
        if (!w->lit[i]) dark[l->dev[i].chan] = 1;
    }
    for (int c = 0; c < MAX_CHAN; c++) {
        bool on = has[c] && !dark[c];
        if (on && !w->since[c]) {
            w->since[c] = w->time, w->events |= E_OPEN;
            bool boss = l->boss >= 0 && l->foe[l->boss].kind == C_WARDEN && !c;
            for (int i = 0; i < l->ndev && !boss; i++)          /* together is enough: it stays */
                if (l->dev[i].chan == c) w->lit[i] = -1;
        } else if (!on) {
            w->since[c] = 0;
        }
    }
}
static void things(const struct level *l, struct world *w)
{
    int32_t reach = w->skills & A_MAGNET ? 3 * P : 0;
    w->hint = -1;
    for (int i = 0; i < l->nthing; i++) {
        const struct thing *t = &l->thing[i];
        if (got(w, i))
            continue;
        int32_t r = t->kind == T_CRYSTAL ? P * 7 / 4 + reach : t->kind == T_EXIT ? P * 2 : t->kind == T_CHECK ? P * 5 / 2 : t->kind == T_HINT ? P * (l->ride ? 22 : 5) : P * 3 / 2;
        if (!near_to(t->x - w->x, t->y - w->y - TALL / 2, t->z - w->z, r + RAD / 2))
            continue;
        if (t->kind == T_HINT) {
            w->hint = (int8_t)t->arg;
            continue;
        }
        if (t->kind == T_EXIT && l->boss >= 0 && w->b.state != 99)
            continue;                           /* not while that is still going */
        if (t->kind == T_CHECK) {
            if (w->check == i || !w->ground) continue;
            w->check = (int16_t)i, w->cx = t->x, w->cy = t->y - P, w->cz = t->z, w->cyaw = w->yaw, w->cs = w->s;
            w->cells = (uint8_t)most_cells(w), w->events |= E_CHECK;
            continue;
        }
        w->got[i / 32] |= 1u << (i % 32);
        switch (t->kind) {
        case T_CRYSTAL: w->crys++, w->events |= E_CRYSTAL; break;
        case T_CELL: w->cells = (uint8_t)MIN(w->cells + 1, most_cells(w)), w->events |= E_CELL; break;
        case T_SHARD: w->shards |= (uint8_t)(1 << t->arg), w->events |= E_SHARD; break;
        case T_SKILL: w->skills |= (uint8_t)(1 << t->arg), w->skill = (int8_t)t->arg, w->events |= E_SKILL; break;
        case T_EXIT: w->done = 1, w->events |= E_EXIT; break;
        }
    }
}

/* ---- the machines ---- */
static void shoot(struct world *w, int32_t x, int32_t y, int32_t z, int32_t vx, int32_t vy, int32_t vz, int kind)
{
    for (int i = 0; i < MAX_ORB; i++)
        if (!w->orb[i].t) {
            w->orb[i] = (struct orb){ x, y, z, vx, vy, vz, 1, (int16_t)kind };
            w->events |= E_SHOT;
            return;
        }
}
static void shoot_at(struct world *w, int32_t x, int32_t y, int32_t z, int speed, int aside, int kind)
{
    int64_t dx = w->x - x, dy = w->y + TALL / 2 - y, dz = w->z - z;
    int d = MAX(fsqrt(dx * dx + dy * dy + dz * dz), P), a = (fatan(dx, dz) + aside) & 65535, flat = fsqrt(dx * dx + dz * dz);
    int h = (int)((int64_t)speed * flat / d);
    shoot(w, x, y, z, h * fsin(a) >> 14, (int32_t)(dy * speed / d), h * fcos(a) >> 14, kind);
}
static void shock(struct world *w, int32_t x, int32_t y, int32_t z)
{
    for (int i = 0; i < MAX_RING; i++)
        if (!w->ring[i].t) {
            w->ring[i] = (struct ring){ x, y, z, P, 1, 0 };
            return;
        }
}
static bool boss_hit(const struct level *l, struct world *w, int how, int32_t r);
static bool steel(int kind) { return kind >= C_BAR; }
static int foe_tall(int kind) { return kind == C_DRONE ? P * 3 / 2 : kind == C_SHELL || kind == C_CHARGER ? 2 * P : P * 7 / 4; }
static void foes_hit(const struct level *l, struct world *w, int32_t r, int how)
{
    if (l->boss >= 0 && boss_hit(l, w, how, r))
        return;
    for (int i = 0; i < l->nfoe; i++) {
        struct foe *f = &w->foe[i];
        int kind = l->foe[i].kind;
        if (f->state || steel(kind) || ABS(f->y - w->y) > (how == BY_PULSE ? 6 * P : 2 * P) || !near_to(f->x - w->x, 0, f->z - w->z, r))
            continue;
        if (how == BY_PULSE) {
            if (f->stun < 100) f->stun = 200;
            continue;
        }
        if (kind == C_EEL)
            continue;
        if (kind == C_SHELL && how != BY_STAMP && !f->stun) {           /* it rings like a bell, and so do they both */
            if (!w->safe) {
                int a = fatan(w->x - f->x, w->z - f->z);
                w->vx = 700 * fsin(a) >> 14, w->vz = 700 * fcos(a) >> 14, w->spin = 14, w->stun = 8;
                w->events |= E_CLANG;
            }
            continue;
        }
        int a = fatan(f->x - w->x, f->z - w->z);
        f->state = 1, f->t = 0, f->vx = 1150 * fsin(a) >> 14, f->vz = 1150 * fcos(a) >> 14;
        bonk(w);
    }
    if (how == BY_SPIN || how == BY_PULSE)
        for (int i = 0; i < MAX_ORB; i++) {
            struct orb *o = &w->orb[i];
            if (!o->t || !near_to(o->x - w->x, o->y - w->y - TALL / 2, o->z - w->z, r))
                continue;
            if (o->kind == 2 && how == BY_PULSE) o->kind = 3, o->t = 1;         /* back where it came from */
            else if (o->kind < 2) o->t = 0;
        }
}

static int hop_at(const struct foedef *d, uint32_t time, int i)        /* how far through the air, of 65536; 0: on the ground */
{
    uint32_t a = (uint32_t)((time + (uint32_t)i * 37) % (uint32_t)d->c * 65536 / (uint32_t)d->c) * 8 & 65535;
    return a < 31500 ? 0 : (int)((a - 31500) * 65535 / 34036);
}
static void creatures(const struct level *l, struct world *w)
{
    for (int i = 0; i < l->nfoe; i++) {
        const struct foedef *d = &l->foe[i];
        struct foe *f = &w->foe[i];
        if (d->kind >= C_HARVESTER)
            continue;
        if (f->state) {                         /* over the horizon with it, and with whatever is in the way */
            for (int k = 0; k < l->nfoe && f->t < 24 && (f->vx || f->vz); k++) {
                struct foe *o = &w->foe[k];
                int kind = l->foe[k].kind;
                if (o->state || steel(kind) || kind == C_EEL || ABS(o->y - f->y) > 3 * P || !near_to(o->x - f->x, 0, o->z - f->z, 5 * P / 2)) continue;
                o->state = 1, o->t = 0, o->vx = f->vx, o->vz = f->vz, bonk(w);
            }
            if (f->t < 90) f->t++, f->x += f->vx, f->z += f->vz, f->y += f->vx || f->vz ? MAX(1700 - f->t * 130, -3200) : 0;       /* knocked away; or flat where it stood */
            continue;
        }
        f->t = (int16_t)((f->t + 1) % 30000);
        if (f->stun) {
            f->stun--;
            if (d->kind != C_BAR && d->kind != C_JET && d->kind != C_SAW) goto touch;
        }
        int a = (int)((uint32_t)(w->time + (uint32_t)i * 37) % (uint32_t)d->c * 65536 / (uint32_t)d->c);
        if (d->kind == C_HOP) {                 /* down, gathers itself, and off again */
            int u = hop_at(d, w->time, i);
            f->vz = a * 8 & 65535;              /* for whoever draws it */
            f->y = d->y + (int32_t)((int64_t)u * (65536 - u) * 10 * P >> 32), a = (int)(((uint32_t)a * 8 & 0x70000) + (uint32_t)u) / 8;
        } else if (d->kind == C_SHELL) {        /* a step, and a step: it leans into each */
            a += 65536 / d->c * (fsin((int)(w->time * 2600)) * 3 >> 10) >> 4;
        }
        switch (d->kind) {
        case C_CRAB: case C_SHELL: case C_HOP: case C_DRONE: case C_EEL: case C_SAW: {
            int32_t x = d->x + (int32_t)((int64_t)d->a * fsin(a) >> 14), z = d->z + (int32_t)((int64_t)d->b * fsin(a) >> 14);
            if (ABS(x - f->x) + ABS(z - f->z) > 40) f->yaw = (int16_t)fatan(x - f->x, z - f->z);
            else if (!d->a && !d->b) f->yaw = (int16_t)fatan(w->x - f->x, w->z - f->z);
            f->x = x, f->z = z;
            if (d->kind == C_DRONE) f->y = d->y + (fsin(a * 3) * P >> 15);
            break;
        }
        case C_TURRET:
            f->yaw = (int16_t)fatan(w->x - f->x, w->z - f->z);
            if (f->t % d->c == 0 && near_to(w->x - f->x, w->y - f->y, w->z - f->z, 20 * P) && ABS(w->y - f->y) < 6 * P)
                shoot_at(w, f->x, f->y + P * 3 / 2, f->z, 520, 0, 0);
            break;
        case C_CHARGER: {
            bool seen = near_to(w->x - d->x, 0, w->z - d->z, d->a) && ABS(w->y - d->y) < 4 * P && !w->down;
            int32_t tx = seen ? w->x : d->x, tz = seen ? w->z : d->z;
            if (near_to(tx - f->x, 0, tz - f->z, P / 2)) { f->vx = f->vx * 7 / 8, f->vz = f->vz * 7 / 8; }
            else {
                int to = fatan(tx - f->x, tz - f->z);
                f->yaw = (int16_t)(f->yaw + MAX(-900, MIN(900, turn_to((uint16_t)f->yaw, to))));
                int v = seen ? 560 : 300;
                f->vx = toward(f->vx, v * fsin((uint16_t)f->yaw) >> 14, 26), f->vz = toward(f->vz, v * fcos((uint16_t)f->yaw) >> 14, 26);
            }
            f->x += f->vx, f->z += f->vz;
            f->x = MAX(d->x - d->a, MIN(d->x + d->a, f->x)), f->z = MAX(d->z - d->b, MIN(d->z + d->b, f->z));
            break;
        }
        case C_BAR: {                           /* a beam that goes round, at the knee */
            f->yaw = (int16_t)a;
            if (ABS(w->y - f->y) > P * 3 / 2) continue;
            int32_t dx = w->x - f->x, dz = w->z - f->z;
            int s = fsin(a), c = fcos(a);
            int32_t along = (int32_t)(((int64_t)dx * s + (int64_t)dz * c) >> 14), off = (int32_t)(((int64_t)dx * c - (int64_t)dz * s) >> 14);
            if (ABS(along) < d->a && ABS(off) < RAD / 2 + P / 3 && w->y < f->y + P * 5 / 4)
                hurt(w, f->x, f->z);
            continue;
        }
        case C_JET:                             /* on for the second half of its time */
            f->yaw = 0;
            if (a > 32768 && w->y < f->y + d->a && w->y + TALL > f->y && near_to(w->x - f->x, 0, w->z - f->z, P + RAD / 2))
                hurt(w, f->x, f->z);
            continue;
        }
    touch:;
        int32_t dx = w->x - f->x, dy = w->y - f->y, dz = w->z - f->z, r = RAD + P * 3 / 4, tall = foe_tall(d->kind);
        if (dy > tall || dy < -TALL || !near_to(dx, 0, dz, r))
            continue;
        if (steel(d->kind)) {
            hurt(w, f->x, f->z);
        } else if (!w->wet && w->vy < 0 && dy > tall / 3 && !w->ground && d->kind != C_EEL) {   /* on the head */
            if (d->kind == C_SHELL && !f->stun && !w->pound) {
                w->events |= E_CLANG;
            } else {
                f->state = 1, f->t = 0, f->vx = f->vz = 0;
                bonk(w);
            }
            if (!w->pound) w->vy = w->was & IN_JUMP ? LEAP : 1300, w->jumps = 0, w->dashed = 0;
        } else if (w->dash && d->kind != C_SHELL && d->kind != C_EEL) {
            f->state = 1, f->t = 0, f->vx = w->vx, f->vz = w->vz, bonk(w);
        } else if (!f->stun) {
            hurt(w, f->x, f->z);
        }
    }
    for (int i = 0; i < MAX_ORB; i++) {
        struct orb *o = &w->orb[i];
        if (!o->t)
            continue;
        if (o->kind == 2) {                     /* it follows */
            int64_t dx = w->x - o->x, dy = w->y + TALL / 2 - o->y, dz = w->z - o->z;
            int d = MAX(fsqrt(dx * dx + dy * dy + dz * dz), 1);
            o->vx = toward(o->vx, (int32_t)(dx * 420 / d), 14), o->vy = toward(o->vy, (int32_t)(dy * 420 / d), 14), o->vz = toward(o->vz, (int32_t)(dz * 420 / d), 14);
        } else if (o->kind == 3) {
            int64_t dx = w->b.x - o->x, dy = w->b.y + 2 * P - o->y, dz = w->b.z - o->z;
            int d = MAX(fsqrt(dx * dx + dy * dy + dz * dz), 1);
            o->vx = (int32_t)(dx * 1100 / d), o->vy = (int32_t)(dy * 1100 / d), o->vz = (int32_t)(dz * 1100 / d);
        }
        o->x += o->vx, o->y += o->vy, o->z += o->vz;
        if (o->kind == 1) o->vy -= 30;          /* thrown, not fired */
        if (++o->t > (o->kind == 2 ? 420 : 240) || o->y < l->floor) {
            o->t = 0;
            continue;
        }
        if (o->kind != 3 && near_to(o->x - w->x, o->y - w->y - TALL / 2, o->z - w->z, P * 5 / 4)) {
            hurt(w, o->x, o->z);
            o->t = 0;
        }
    }
    for (int i = 0; i < MAX_RING; i++) {        /* jump */
        struct ring *r = &w->ring[i];
        if (!r->t)
            continue;
        r->r += 560;
        if (++r->t > 110) {
            r->t = 0;
            continue;
        }
        int32_t d = fsqrt(dist2(w->x - r->x, 0, w->z - r->z));
        if (ABS(d - r->r) < P * 3 / 4 && w->y < r->y + P * 5 / 4 && w->y > r->y - P)
            hurt(w, r->x, r->z);
    }
}
#include "apps/vector/bosses.h"
#include "apps/vector/cart.h"

/* A sixtieth of a second. */
static void world_step(const struct level *l, struct world *w, const struct in *in)
{
    static const struct in still;
    w->events = 0, w->skill = -1;
    w->time++;
    for (int i = 0; i < MAX_CRUMB; i++)
        if (w->crumb[i].t && ++w->crumb[i].t > CRUMB_BACK)
            w->crumb[i].t = 0;
    if (w->down) {
        if (--w->down)
            return;
        if (w->cells) {
            w->x = w->sx, w->y = w->sy, w->z = w->sz;
        } else {
            w->restarts++, w->cells = (uint8_t)most_cells(w);
            w->x = w->sx = w->cx, w->y = w->sy = w->cy, w->z = w->sz = w->cz, w->yaw = w->cyaw;
            w->at = 0;
            for (int i = 0; i < l->npath; i++) {
                const struct box *b = &l->box[l->path[i]];
                if (over(b, w->x - b->x, w->z - b->z, 0) && ABS(b->top - w->y) < 2 * P) w->at = (int16_t)i;
            }
            __builtin_memset(w->orb, 0, sizeof w->orb), __builtin_memset(w->ring, 0, sizeof w->ring);
            boss_again(l, w);
        }
        put_down(w);
        if (l->ride) {
            if (w->restarts != w->again) w->again = w->restarts, w->ss = w->cs;
            cart_put(l, w, w->ss);
        }
        return;
    }
    if (l->ride) cart_step(l, w, w->done ? &still : in);
    else vector_step(l, w, w->done ? &still : in);
    if (w->safe) w->safe--;
    if (w->chaint && !--w->chaint) w->chain = 0;
    channels(l, w);
    if (w->down || w->done)
        return;
    things(l, w);
    if (l->ride) { cart_foes(l, w); return; }
    creatures(l, w);
    if (l->boss >= 0)
        boss_step(l, w);
}
