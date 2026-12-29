#pragma once
/*
 * Edwin's Night Out 3D: what happens (original code; docs/NATIVE.md). A
 * level is a list of boxes to stand on, things to pick up and creatures, from
 * levels.py; a `struct world` is one moment of it, small enough for the test
 * to keep a great many. Sixty steps a second, lengths in 1/4096 of a unit (a
 * cat is about two units long), no floating point.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/common/solid.h"

enum { P = 4096 };
enum { IN_JUMP = 1, IN_POUNCE = 2 };
struct in { int ang, go, keys; };               /* which way (0 north, 65536 a turn), how hard (of 256), and the buttons */
enum { F_BOUNCE = 1, F_CRUMB = 2, F_ICE = 4, F_IVY = 8, F_ROUND = 16, F_ORBIT = 32, F_RIDGE_X = 64, F_RIDGE_Z = 128, F_SHOW = 256 };
enum { T_FISH = 1, T_BELL, T_MILK, T_CATNIP, T_HOME };
enum { C_PIGEON = 1, C_HOG, C_DOG, C_OWL, C_MAGPIE };
enum { MAX_BOX = 260, MAX_THING = 180, MAX_FOE = 32, MAX_PATH = 64, MAX_PROP = 160, MAX_CRUMB = 6, LIVES = 9 };
enum { E_JUMP = 1, E_LAND = 2, E_FISH = 4, E_BELL = 8, E_MILK = 16, E_CATNIP = 32, E_HURT = 64, E_SPLASH = 128, E_SPRING = 256, E_POUNCE = 512, E_BONK = 1024,
       E_CLIMB = 2048, E_COO = 4096, E_BARK = 8192, E_HOME = 16384, E_CRACK = 32768, E_CAW = 65536, E_SWOOP = 131072, E_FALL = 262144 };

struct box { int32_t x, z, hx, hz, top, bot, rise, mx, my, mz; int16_t period, phase, flags, style; };
struct thing { int32_t x, y, z; int16_t kind, arg; };
struct foedef { int32_t x, y, z, a, b; int16_t c, kind; };
struct prop { int32_t x, y, z; int16_t kind, arg; };
struct level {
    int zone, nbox, nthing, nfoe, npath, nprop, nfish, yaw0;
    int32_t x0, y0, z0, floor;                  /* floor: water, or the street, where nobody comes back from */
    struct box box[MAX_BOX];
    struct thing thing[MAX_THING];
    struct foedef foe[MAX_FOE];
    int16_t path[MAX_PATH];                     /* the boxes to go by, in order */
    struct prop prop[MAX_PROP];
};
struct foe { int32_t x, y, z; int16_t t, yaw; uint8_t state, hits; };
struct world {
    int32_t x, y, z, vx, vy, vz;
    int32_t sx, sy, sz;                         /* where he last stood safely */
    uint16_t yaw;
    int16_t on, climb;                          /* the box he is on, or -1; steps of scrambling left */
    uint8_t ground, coyote, want, was, sprung, pounced, ivy, lives, bells, over;
    int16_t pounce, safe, mad, down, stun, done, fish, at, bird;     /* at: how far along the path; bird: the magpie, ahead of him */
    uint32_t time, events;
    uint32_t got[(MAX_THING + 31) / 32];
    struct { int16_t box, t; } crumb[MAX_CRUMB];
    struct foe foe[MAX_FOE];
};

/* ---- the level, out of its file ---- */
static int w16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static int32_t len_at(const uint8_t *p) { return w16(p) * (P / 16); }
enum { HEAD = 24, BOX = 28, THING = 10, FOE = 14, PROP = 10 };
/* False if it isn't one: nothing in it is believed without looking. */
static bool level_read(struct level *l, const uint8_t *p, uint32_t len)
{
    if (len < HEAD)
        return false;
    l->zone = w16(p), l->x0 = len_at(p + 2), l->y0 = len_at(p + 4), l->z0 = len_at(p + 6), l->floor = len_at(p + 8), l->yaw0 = w16(p + 10) * 16384;
    l->nbox = w16(p + 12), l->nthing = w16(p + 14), l->nfoe = w16(p + 16), l->npath = w16(p + 18), l->nprop = w16(p + 20);
    if (l->zone < 0 || l->zone > 4 || l->nbox < 1 || l->nbox > MAX_BOX || l->nthing < 0 || l->nthing > MAX_THING || l->nfoe < 0 || l->nfoe > MAX_FOE || l->npath < 2 || l->npath > MAX_PATH
        || l->nprop < 0 || l->nprop > MAX_PROP || len < (uint32_t)(HEAD + l->nbox * BOX + l->nthing * THING + l->nfoe * FOE + l->npath * 2 + l->nprop * PROP))
        return false;
    p += HEAD;
    for (int i = 0; i < l->nbox; i++, p += BOX) {
        struct box *b = &l->box[i];
        *b = (struct box){ len_at(p), len_at(p + 2), len_at(p + 4), len_at(p + 6), len_at(p + 8), len_at(p + 10), len_at(p + 12), len_at(p + 14), len_at(p + 16), len_at(p + 18),
                           (int16_t)w16(p + 20), (int16_t)w16(p + 22), (int16_t)w16(p + 24), (int16_t)w16(p + 26) };
        if (b->hx < P / 8 || b->hz < P / 8 || b->top <= b->bot || b->rise < 0 || b->period < 0 || b->phase < 0 || b->style < 0)
            return false;
    }
    l->nfish = 0;
    for (int i = 0; i < l->nthing; i++, p += THING) {
        l->thing[i] = (struct thing){ len_at(p + 2), len_at(p + 4), len_at(p + 6), (int16_t)w16(p), (int16_t)w16(p + 8) };
        if (l->thing[i].kind < T_FISH || l->thing[i].kind > T_HOME || (l->thing[i].kind == T_BELL && (l->thing[i].arg < 0 || l->thing[i].arg > 2)))
            return false;
        l->nfish += l->thing[i].kind == T_FISH;
    }
    for (int i = 0; i < l->nfoe; i++, p += FOE) {
        l->foe[i] = (struct foedef){ len_at(p + 2), len_at(p + 4), len_at(p + 6), len_at(p + 8), len_at(p + 10), (int16_t)w16(p + 12), (int16_t)w16(p) };
        if (l->foe[i].kind < C_PIGEON || l->foe[i].kind > C_MAGPIE || l->foe[i].c < 1)
            return false;
    }
    for (int i = 0; i < l->npath; i++, p += 2) {
        l->path[i] = (int16_t)w16(p);
        if (l->path[i] < 0 || l->path[i] >= l->nbox)
            return false;
    }
    for (int i = 0; i < l->nprop; i++, p += PROP)
        l->prop[i] = (struct prop){ len_at(p + 2), len_at(p + 4), len_at(p + 6), (int16_t)w16(p), (int16_t)w16(p + 8) };
    return true;
}

/* ---- boxes ---- */
struct at { int32_t x, y, z; };                 /* how far a box has gone from its place */
static struct at box_at(const struct box *b, uint32_t t)
{
    if (!b->period)
        return (struct at){ 0, 0, 0 };
    int a = (int)((uint64_t)((t + (uint32_t)b->phase) % (uint32_t)b->period) * 65536 / (uint32_t)b->period);
    int s = fsin(a), c = fcos(a);
    if (b->flags & F_ORBIT)
        return (struct at){ (int32_t)((int64_t)b->mx * s >> 14), (int32_t)((int64_t)b->my * c >> 14), (int32_t)((int64_t)b->mz * c >> 14) };
    c = 16384 - c;
    return (struct at){ (int32_t)((int64_t)b->mx * c >> 15), (int32_t)((int64_t)b->my * c >> 15), (int32_t)((int64_t)b->mz * c >> 15) };
}
/* How high it is at (dx, dz) from its middle; past an edge, as high as the edge. */
static int32_t surface(const struct box *b, int32_t dx, int32_t dz)
{
    if (!b->rise)
        return b->top;
    int32_t d = b->flags & F_RIDGE_X ? ABS(dz) : ABS(dx), h = b->flags & F_RIDGE_X ? b->hz : b->hx;
    return b->top + (int32_t)((int64_t)b->rise * (h - MIN(d, h)) / h);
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
static bool gone(const struct level *l, const struct world *w, int i)
{
    return l->box[i].flags & F_SHOW || (l->box[i].flags & F_CRUMB && crumb_of(w, i) > CRUMB_HOLDS);
}
static bool got(const struct world *w, int i) { return w->got[i / 32] >> (i % 32) & 1; }
/* The box under a place, and how high; -1 for none. */
static int under(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z, int32_t *h)
{
    int best = -1;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (ABS(b->x - x) > b->hx + 24 * P || ABS(b->z - z) > b->hz + 24 * P || gone(l, w, i))
            continue;
        struct at m = box_at(b, w->time);
        int32_t dx = x - b->x - m.x, dz = z - b->z - m.z;
        if (!over(b, dx, dz, P / 4))
            continue;
        int32_t s = surface(b, dx, dz) + m.y;
        if (s <= y + P / 2 && (best < 0 || s > *h))
            best = i, *h = s;
    }
    return best;
}

/* ---- Edwin ---- */
enum { RAD = 2200, TALL = 6600, STEP = 1900, RUN = 720, LEAP = 1720, FALL = 76, FAST = 2300, POUNCE = 15, SPEED = 1300, SPRING = 2500 };

static void world_start(const struct level *l, struct world *w)
{
    __builtin_memset(w, 0, sizeof *w);
    w->x = w->sx = l->x0, w->y = w->sy = l->y0, w->z = w->sz = l->z0, w->yaw = (uint16_t)l->yaw0;
    w->on = -1, w->lives = LIVES, w->bird = 2;
    for (int i = 0; i < l->nfoe; i++)
        w->foe[i] = (struct foe){ .x = l->foe[i].x, .y = l->foe[i].y, .z = l->foe[i].z, .t = (int16_t)(i * 7) };
}
static void lose_life(struct world *w, uint32_t event)
{
    if (w->down || w->done)
        return;
    w->events |= event;
    w->lives--;
    w->down = 60;
    w->mad = 0, w->pounce = 0;
}
static void hurt(struct world *w, int32_t fx, int32_t fz)
{
    if (w->safe || w->mad || w->down || w->done)
        return;
    w->events |= E_HURT;
    if (w->lives == 1) {
        lose_life(w, 0);
        return;
    }
    w->lives--;
    int a = fatan(w->x - fx, w->z - fz);
    w->safe = 120, w->stun = 16, w->pounce = 0, w->on = -1, w->ground = 0;
    w->vx = 620 * fsin(a) >> 14, w->vz = 620 * fcos(a) >> 14, w->vy = 900;
}
static int32_t toward(int32_t v, int32_t to, int32_t by) { return v < to ? MIN(v + by, to) : MAX(v - by, to); }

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

/* Walls push him out; a low enough one he scrambles up, and ivy he climbs. */
static void walls(const struct level *l, struct world *w, int32_t y, bool pushing, int ang)     /* y: how high he was */
{
    w->ivy = 0;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (ABS(b->x - w->x) > b->hx + 24 * P || ABS(b->z - w->z) > b->hz + 24 * P || gone(l, w, i))
            continue;
        struct at m = box_at(b, w->time);
        int32_t dx = w->x - b->x - m.x, dz = w->z - b->z - m.z;
        if (!over(b, dx, dz, RAD))
            continue;
        int32_t s = surface(b, dx, dz) + m.y, up = s - w->y;
        if (up <= (w->ground ? STEP : STEP / 3) || w->y + TALL <= b->bot + m.y)
            continue;
        if (!w->ground && w->vy <= 0 && y >= s - STEP / 3 - P / 8)
            continue;                           /* he is coming down on it, not walking into it */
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
        if (!pushing || w->stun || ((int64_t)fsin(ang) * nx + (int64_t)fcos(ang) * nz) > -(8192 * 16384))
            continue;
        w->pounce = 0;
        if (b->flags & F_IVY && up > P / 4) {
            w->ivy = 1, w->vy = 420, w->ground = 0, w->on = -1, w->pounced = 0;
            if (up < P)
                w->vy = 900;
        } else if (!w->ground && w->vy < 500 && up < 7200) {
            if (!w->climb)
                w->events |= E_CLIMB;
            w->climb = 10, w->vy = MAX(w->vy, 40 + fsqrt((int64_t)2 * FALL * (up + 700)));
        }
    }
}

static void creatures(const struct level *l, struct world *w);

static void edwin(const struct level *l, struct world *w, const struct in *in)
{
    int press = in->keys & ~w->was;
    w->was = (uint8_t)in->keys;
    if (w->on >= 0) {                           /* carried along */
        struct at a = box_at(&l->box[w->on], w->time - 1), b = box_at(&l->box[w->on], w->time);
        w->x += b.x - a.x, w->y += b.y - a.y, w->z += b.z - a.z;
    }
    bool pushing = in->go > 60 && !w->stun;
    int run = (w->mad ? RUN * 5 / 4 : RUN) * MIN(in->go, 256) / 256, ice = w->on >= 0 && l->box[w->on].flags & F_ICE;
    int grip = !w->ground ? 38 : ice ? 13 : 95;
    if (w->pounce) {
        w->pounce--;
        w->vx = SPEED * fsin(w->yaw) >> 14, w->vz = SPEED * fcos(w->yaw) >> 14;
        if (!w->pounce)
            w->vx = w->vx * 6 / 10, w->vz = w->vz * 6 / 10;
    } else if (!w->stun) {
        int32_t tx = pushing ? run * fsin(in->ang) >> 14 : 0, tz = pushing ? run * fcos(in->ang) >> 14 : 0, dx = tx - w->vx, dz = tz - w->vz;
        int d = fsqrt((int64_t)dx * dx + (int64_t)dz * dz);
        if (d <= grip)
            w->vx = tx, w->vz = tz;
        else
            w->vx += dx * grip / d, w->vz += dz * grip / d;
        if (pushing)
            w->yaw = (uint16_t)(w->yaw + MAX(-3400, MIN(3400, turn_to(w->yaw, in->ang))));
    } else {
        w->stun--;
    }
    if (press & IN_JUMP)
        w->want = 8;
    if (w->want) {
        w->want--;
        if ((w->ground || w->coyote || w->ivy) && !w->stun) {
            if (w->ivy)                         /* away from the wall */
                w->vx = -(500 * fsin(in->ang) >> 14), w->vz = -(500 * fcos(in->ang) >> 14);
            w->vy = LEAP, w->ground = 0, w->coyote = 0, w->want = 0, w->on = -1, w->sprung = 0, w->ivy = 0, w->climb = 0;
            w->events |= E_JUMP;
        }
    }
    if (press & IN_POUNCE && !w->pounce && !w->pounced && !w->stun) {
        w->pounce = POUNCE, w->pounced = 1;
        if (pushing)
            w->yaw = (uint16_t)in->ang;
        if (!w->ground)
            w->vy = MAX(w->vy, 420);
        w->events |= E_POUNCE;
    }
    if (w->coyote)
        w->coyote--;
    if (w->climb)
        w->climb--;
    w->vy -= w->vy > 0 && !(in->keys & IN_JUMP) && !w->sprung && !w->climb && !w->ivy && !w->pounce ? FALL * 2 : FALL;
    w->vy = MAX(w->vy, -FAST);
    int32_t y = w->y;
    w->x += w->vx, w->z += w->vz, w->y += w->vy;
    walls(l, w, y, pushing, in->ang);
    /* what is over his head, and under his feet */
    int best = -1;
    int32_t h = 0;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (ABS(b->x - w->x) > b->hx + 24 * P || ABS(b->z - w->z) > b->hz + 24 * P || gone(l, w, i))
            continue;
        struct at m = box_at(b, w->time);
        int32_t dx = w->x - b->x - m.x, dz = w->z - b->z - m.z;
        if (!over(b, dx, dz, RAD / 2))
            continue;
        int32_t s = surface(b, dx, dz) + m.y, u = b->bot + m.y;
        if (w->vy > 0 && y + TALL <= u + P / 8 && w->y + TALL > u)
            w->y = u - TALL, w->vy = 0;
        bool feet = w->ground ? w->y <= s + STEP / 2 && y >= s - STEP : w->y <= s && y >= s - STEP / 3 - P / 8;
        if (w->vy <= 0 && feet && (best < 0 || s > h))
            best = i, h = s;
    }
    if (best >= 0) {
        const struct box *b = &l->box[best];
        if (!w->ground && w->vy < -700)
            w->events |= E_LAND;
        w->y = h, w->pounced = w->pounce ? 1 : 0, w->sprung = 0;
        if (b->flags & F_BOUNCE) {
            w->vy = SPRING, w->sprung = 1, w->ground = 0, w->on = -1, w->coyote = 0, w->pounced = 0;
            w->events |= E_SPRING;
        } else {
            w->vy = 0, w->ground = 1, w->on = (int16_t)best, w->coyote = 7;
            if (b->flags & F_CRUMB)
                crack(w, best);
            struct at m = box_at(b, w->time);
            if (!b->period && !(b->flags & F_CRUMB) && over(b, w->x - b->x - m.x, w->z - b->z - m.z, -P * 3 / 4))
                w->sx = w->x, w->sy = w->y, w->sz = w->z;
            for (int k = 0; k < l->npath; k++)
                if (l->path[k] == best && ABS(k - w->at) < 5)
                    w->at = (int16_t)k;
        }
    } else {
        w->ground = 0, w->on = -1;
    }
    if (w->y < l->floor)
        lose_life(w, E_SPLASH);
    else if (w->y < w->sy - 12 * P)
        lose_life(w, E_FALL);
}

/* ---- picking up, and being met ---- */
static bool near(const struct world *w, int32_t x, int32_t y, int32_t z, int32_t r, int32_t lo, int32_t hi)
{
    int64_t dx = w->x - x, dz = w->z - z;
    return y - w->y > lo && y - w->y < hi && dx * dx + dz * dz < (int64_t)r * r;
}
static void things(const struct level *l, struct world *w)
{
    for (int i = 0; i < l->nthing; i++) {
        const struct thing *t = &l->thing[i];
        if (got(w, i) || !near(w, t->x, t->y, t->z, t->kind == T_HOME ? 6000 : 5200, t->kind == T_HOME ? -P * 2 : -P, TALL + P))
            continue;
        if (t->kind == T_HOME) {
            if (w->ground && !w->done)
                w->done = 1, w->events |= E_HOME;
            continue;
        }
        w->got[i / 32] |= 1u << (i % 32);
        switch (t->kind) {
        case T_FISH: w->fish++, w->events |= E_FISH; break;
        case T_BELL: w->bells |= (uint8_t)(1 << t->arg), w->events |= E_BELL; break;
        case T_MILK: w->lives = (uint8_t)MIN(w->lives + 1, LIVES), w->events |= E_MILK; break;
        case T_CATNIP: w->mad = 480, w->events |= E_CATNIP; break;
        }
    }
}
/* Landing on it from above, or pouncing into it. */
static bool bopped(struct world *w, int32_t y, bool pounce_too)
{
    if (w->vy < -100 && w->y > y + P / 2 && !w->ground) {
        w->vy = 1500, w->sprung = 1, w->pounced = 0;
        return true;
    }
    return pounce_too && (w->pounce || w->mad);
}
static void creatures(const struct level *l, struct world *w)
{
    for (int i = 0; i < l->nfoe; i++) {
        const struct foedef *d = &l->foe[i];
        struct foe *f = &w->foe[i];
        if (f->t > 0)
            f->t--;
        if (d->kind != C_MAGPIE && (ABS(d->x - w->x) > 60 * P || ABS(d->z - w->z) > 60 * P))
            continue;
        int a = (int)((uint64_t)((w->time + (uint32_t)i * 37u) % (uint32_t)d->c) * 65536 / (uint32_t)d->c);
        switch (d->kind) {
        case C_PIGEON:                          /* harmless, and easily surprised */
            if (f->state) {
                if (!f->t)
                    f->state = 0;
            } else if (near(w, f->x, f->y, f->z, 6400, -P * 2, TALL) && (w->pounce || w->mad || (w->vy < 0 && !w->ground))) {
                f->state = 1, f->t = 600, w->fish += 3;
                w->events |= E_COO;
            }
            break;
        case C_HOG: {                           /* to and fro; not for landing on */
            int k = 16384 - fcos(a);
            f->x = d->x + (int32_t)((int64_t)d->a * k >> 15), f->z = d->z + (int32_t)((int64_t)d->b * k >> 15);
            f->yaw = (int16_t)(fatan(d->a, d->b) + (a > 32768 ? 32768 : 0));
            if (near(w, f->x, f->y, f->z, 4600, -P * 3 / 2, TALL))
                hurt(w, f->x, f->z);
            break;
        }
        case C_DOG: {                           /* on a long lead */
            if (f->state) {                     /* seeing stars */
                if (!f->t)
                    f->state = 0;
                break;
            }
            int64_t hx = w->x - d->x, hz = w->z - d->z;
            bool sees = ABS(w->y - d->y) < 5 * P && hx * hx + hz * hz < (int64_t)d->a * d->a && !w->down;
            int32_t tx = sees ? w->x : d->x, tz = sees ? w->z : d->z;
            int dist = fsqrt((int64_t)(tx - f->x) * (tx - f->x) + (int64_t)(tz - f->z) * (tz - f->z));
            if (dist > P / 4) {
                int s = MIN(sees ? 440 : 200, dist);
                f->x += (int32_t)((int64_t)(tx - f->x) * s / dist), f->z += (int32_t)((int64_t)(tz - f->z) * s / dist);
                f->yaw = (int16_t)fatan(tx - f->x, tz - f->z);
            }
            if (sees && w->time % 50 == 0)
                w->events |= E_BARK;
            if (near(w, f->x, f->y, f->z, 5600, -P * 3, TALL)) {
                if (bopped(w, f->y, true))
                    f->state = 1, f->t = 300, w->events |= E_BONK;
                else if (w->y < f->y + P * 3 / 2)
                    hurt(w, f->x, f->z);
            }
            break;
        }
        case C_OWL:                             /* round and round, on his own business */
            f->x = d->x + (int32_t)((int64_t)d->a * fsin(a) >> 14), f->z = d->z + (int32_t)((int64_t)d->a * fcos(a) >> 14), f->yaw = (int16_t)(a + 16384);
            if (f->state) {
                if (!f->t)
                    f->state = 0;
            } else if (near(w, f->x, f->y, f->z, 5000, -P * 3 / 2, TALL)) {
                if (bopped(w, f->y, true))
                    f->state = 1, f->t = 400, w->events |= E_BONK;
                else if (w->y < f->y + P * 3 / 2)
                    hurt(w, f->x, f->z);
            }
            break;
        case C_MAGPIE: {                        /* him. Round, then at Edwin, then on the ground with his beak in it */
            int fast = 100 + f->hits * 25;
            if (!f->t) {
                f->state = (uint8_t)((f->state + 1) % 3);
                f->t = (int16_t)(f->state == 0 ? 200 : f->state == 1 ? 9000 / fast : 190 - f->hits * 25);
                if (f->state == 1)
                    w->events |= E_SWOOP, f->yaw = (int16_t)fatan(w->x - f->x, w->z - f->z);
                else if (f->state == 0)
                    w->events |= E_CAW;
            }
            int32_t dx = f->x - d->x, dz = f->z - d->z;
            if (f->state == 0) {
                int b = (int)(w->time * (uint32_t)(260 + f->hits * 60) & 65535);
                f->x = toward(f->x, d->x + (int32_t)((int64_t)d->a * fsin(b) >> 14), 900), f->z = toward(f->z, d->z + (int32_t)((int64_t)d->a * fcos(b) >> 14), 900);
                f->y = toward(f->y, d->y + 7 * P, 420), f->yaw = (int16_t)(b + 16384);
            } else if (f->state == 1) {
                int s = 6 * fast;
                if (ABS(dx) < d->a && ABS(dz) < d->a)
                    f->yaw = (int16_t)(f->yaw + MAX(-300, MIN(300, turn_to((uint16_t)f->yaw, fatan(w->x - f->x, w->z - f->z)))));
                f->x = d->x + MAX(-d->a, MIN(d->a, dx + (s * fsin(f->yaw) >> 14))), f->z = d->z + MAX(-d->a, MIN(d->a, dz + (s * fcos(f->yaw) >> 14)));
                f->y = toward(f->y, d->y + P, 330);
            } else {
                f->y = toward(f->y, d->y, 300);
            }
            if (near(w, f->x, f->y, f->z, 6000, -P * 3, TALL)) {
                if (f->state == 2 && bopped(w, f->y, true)) {
                    w->events |= E_BONK, f->hits++, f->state = 2, f->t = 1;
                    if (f->hits >= 3) {
                        w->done = 1, w->events |= E_HOME | E_BELL;
                        f->state = 3, f->t = 32000;
                    }
                } else if (f->state == 1) {
                    hurt(w, f->x, f->z);
                }
            }
            break;
        }
        }
    }
}

/* A sixtieth of a second. */
static void world_step(const struct level *l, struct world *w, const struct in *in)
{
    static const struct in still;
    w->events = 0;
    if (w->over)
        return;
    w->time++;
    for (int i = 0; i < MAX_CRUMB; i++)
        if (w->crumb[i].t && ++w->crumb[i].t > CRUMB_BACK)
            w->crumb[i].t = 0;
    if (w->down) {
        if (--w->down)
            return;
        if (!w->lives) {
            w->over = 1;
            return;
        }
        w->x = w->sx, w->y = w->sy, w->z = w->sz, w->vx = w->vy = w->vz = 0;
        w->ground = 1, w->on = -1, w->safe = 120, w->pounce = w->pounced = w->sprung = w->climb = w->ivy = 0, w->stun = 0;
        return;
    }
    edwin(l, w, w->done ? &still : in);
    if (w->safe) w->safe--;
    if (w->mad) w->mad--;
    if (w->down)
        return;
    if (!w->done)
        things(l, w), creatures(l, w);
    if (w->at + 2 > w->bird && w->bird < l->npath - 1)          /* the magpie keeps ahead */
        w->bird = (int16_t)MIN(w->at + 3, l->npath - 1), w->events |= E_CAW;
}
