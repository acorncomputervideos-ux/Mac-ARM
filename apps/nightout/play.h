#pragma once
/*
 * Edwin's Night Out: what happens (original code; docs/NATIVE.md). A
 * level is a map of tiles and a list of things, from levels.py; a
 * `struct world` is one moment of it, small enough for the test to keep a
 * great many and so to find a way through every level by itself. Sixty
 * steps a second, lengths in 1/256 of a dot, no floating point.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/nightout/art.gen.h"

enum { TILE = 16, U = 256 };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_JUMP = 16, IN_POUNCE = 32 };
/* the things, as levels.py numbers them */
enum { O_FISH = 1, O_BELL, O_MILK, O_CATNIP, O_LAMP, O_HOME, O_SIGN, O_PIGEON, O_HOG, O_DOG, O_OWL, O_PLANK, O_BARGE, O_WHEEL, O_BIRD };
enum { MAX_ITEMS = 256, MAX_FOES = 40, MAX_MOVERS = 32, MAX_CRUMBS = 8, LIVES = 9 };
/* what there is to hear, and to see, about a step */
enum { E_JUMP = 1, E_LAND = 2, E_FISH = 4, E_BELL = 8, E_MILK = 16, E_CATNIP = 32, E_HURT = 64, E_SPLASH = 128, E_SPRING = 256, E_POUNCE = 512, E_BONK = 1024,
       E_LAMP = 2048, E_COO = 4096, E_BARK = 8192, E_HOME = 16384, E_CRACK = 32768, E_CAW = 65536, E_SWOOP = 131072 };

struct item { int16_t x, y; uint8_t kind, arg; };       /* the middle of its foot, in dots */
struct def { int16_t x, y, a, b, c; uint8_t kind; };    /* where a foe or a plank begins, and how far it goes */
struct level {
    int w, h, zone, x0, y0, nitem, nfoe, nmover, nfish, name;
    const uint8_t *tile;
    struct item item[MAX_ITEMS];
    struct def foe[MAX_FOES], mover[MAX_MOVERS];
};
struct foe { int32_t x, y; int16_t vx, vy, t; int8_t dir; uint8_t state, hits; };
struct crumb { int16_t at, t; };
struct world {
    int32_t x, y;                       /* Edwin: the middle of his feet */
    int16_t vx, vy;
    int8_t dir, mover;                  /* mover: the plank he is on, or -1 */
    uint8_t ground, climb, coyote, want, sprung, pounced, was;
    int16_t pounce, safe, mad, down, stun;     /* counting back: a pounce, not to be hurt, catnip, lost a life, knocked */
    uint8_t lives, bells, done, over, lamp, chased;
    int16_t fish, fx, fy;               /* fx, fy: where he comes back to */
    uint32_t time, events;
    uint32_t got[MAX_ITEMS / 32];
    struct crumb crumb[MAX_CRUMBS];
    struct foe foe[MAX_FOES];
};

static const int16_t no_sin[65] = { 0, 101, 201, 301, 401, 501, 601, 700, 799, 897, 995, 1092, 1189, 1285, 1380, 1474, 1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191,
    2276, 2359, 2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967, 3035, 3102, 3166, 3229, 3290, 3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857,
    3889, 3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096 };
static int wave(int a)                  /* 256 to a turn; 4096 is one */
{
    a &= 255;
    int q = a & 63;
    return a < 64 ? no_sin[q] : a < 128 ? no_sin[64 - q] : a < 192 ? -no_sin[q] : -no_sin[64 - q];
}
static int no_abs(int v) { return v < 0 ? -v : v; }
static int toward(int v, int to, int by) { return v < to ? (v + by > to ? to : v + by) : (v - by < to ? to : v - by); }

/* ---- the level, out of its file ---- */
static int no16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
/* False if it isn't one: nothing in it is believed without looking. */
static bool level_read(struct level *l, const uint8_t *p, uint32_t len)
{
    if (len < 16)
        return false;
    l->w = no16(p), l->h = no16(p + 2), l->zone = no16(p + 4), l->x0 = no16(p + 6), l->y0 = no16(p + 8), l->name = no16(p + 12);
    int n = no16(p + 10);
    if (l->w < 24 || l->h < 15 || l->w > 400 || l->h > 200 || l->zone < 0 || l->zone > 4 || n < 0 || len < 16 + (uint32_t)(l->w * l->h) + (uint32_t)n * 12)
        return false;
    l->tile = p + 16;
    for (int i = 0; i < l->w * l->h; i++)
        if (l->tile[i] >= TILES)
            return false;
    l->nitem = l->nfoe = l->nmover = l->nfish = 0;
    p += 16 + l->w * l->h;
    for (; n--; p += 12) {
        int k = no16(p);
        struct def d = { (int16_t)no16(p + 2), (int16_t)no16(p + 4), (int16_t)no16(p + 6), (int16_t)no16(p + 8), (int16_t)no16(p + 10), (uint8_t)k };
        if (k >= O_FISH && k <= O_SIGN) {
            if (l->nitem == MAX_ITEMS)
                return false;
            l->item[l->nitem++] = (struct item){ d.x, d.y, (uint8_t)k, (uint8_t)d.a };
            l->nfish += k == O_FISH;
        } else if (k == O_PLANK || k == O_BARGE || k == O_WHEEL) {
            if (l->nmover == MAX_MOVERS || d.c < 16)
                return false;
            l->mover[l->nmover++] = d;
        } else if (k >= O_PIGEON && k <= O_BIRD) {
            if (l->nfoe == MAX_FOES)
                return false;
            l->foe[l->nfoe++] = d;
        } else {
            return false;
        }
    }
    return true;
}

static int tile_at(const struct level *l, int tx, int ty)       /* beyond the sides is wall, above and below is air */
{
    return tx < 0 || tx >= l->w ? T_WALL : ty < 0 || ty >= l->h ? T_NONE : l->tile[ty * l->w + tx];
}
static int crumb_of(const struct level *l, const struct world *w, int tx, int ty)
{
    for (int i = 0; i < MAX_CRUMBS; i++)
        if (w->crumb[i].t && w->crumb[i].at == ty * l->w + tx)
            return i;
    return -1;
}
enum { CRUMB_HOLDS = 34, CRUMB_BACK = 240 };                    /* it gives way, and somebody mends it */
static int kind_at(const struct level *l, const struct world *w, int tx, int ty)
{
    int k = tile_kind[tile_at(l, tx, ty)];
    if (k == K_CRUMB) {
        int c = crumb_of(l, w, tx, ty);
        if (c >= 0 && w->crumb[c].t > CRUMB_HOLDS)
            return K_AIR;
    }
    return k;
}
static bool solid(const struct level *l, const struct world *w, int x, int y) { return kind_at(l, w, x >> 12, y >> 12) == K_SOLID; }

/* Planks go to and fro (or round), barges too: where one is depends on the time alone. */
static void mover_at(const struct def *d, uint32_t t, int *x, int *y, int *half)
{
    int a = (int)((t % (uint32_t)d->c) * 256 / (uint32_t)d->c);
    *half = d->kind == O_BARGE ? 38 : 24;
    if (d->kind == O_WHEEL) {
        a += d->b;
        *x = d->x * U + d->a * wave(a + 64) / 16, *y = d->y * U + d->a * wave(a) / 16;
    } else {
        *x = d->x * U + d->a * (4096 - wave(a + 64)) / 32, *y = d->y * U + d->b * (4096 - wave(a + 64)) / 32;
    }
}
static bool got(const struct world *w, int i) { return w->got[i / 32] >> (i % 32) & 1; }

static void world_start(const struct level *l, struct world *w, int lives)
{
    __builtin_memset(w, 0, sizeof *w);
    w->x = l->x0 * U, w->y = l->y0 * U, w->fx = (int16_t)l->x0, w->fy = (int16_t)l->y0;
    w->dir = 1, w->mover = -1, w->lives = (uint8_t)lives, w->lamp = 255;
    for (int i = 0; i < l->nfoe; i++)
        w->foe[i] = (struct foe){ .x = l->foe[i].x * U, .y = l->foe[i].y * U, .dir = -1, .t = (int16_t)(i * 7) };
}

/* ---- Edwin ---- */
enum { HALF = 7 * U, TALL = 13 * U, RUN = 560, LEAP = 1190, FALL = 52, FAST = 1500, POUNCE = 16 };

static void lose_life(struct world *w, int event)
{
    if (w->down || w->done)
        return;
    w->events |= (uint32_t)event;
    w->lives--;
    w->down = 80;
    w->climb = 0, w->mad = 0, w->mover = -1;
    w->vx = 0, w->vy = event == E_SPLASH ? -500 : -900;
}
static void hurt(struct world *w, int from)
{
    if (w->safe || w->mad || w->down || w->done)
        return;
    w->events |= E_HURT;
    w->lives--;
    if (!w->lives) {
        w->lives = 1;
        lose_life(w, E_HURT);
        return;
    }
    w->safe = 110, w->stun = 18, w->pounce = 0, w->climb = 0, w->mover = -1, w->ground = 0;
    w->vx = (int16_t)(w->x < from ? -480 : 480), w->vy = -640;
}

static bool blocked(const struct level *l, const struct world *w, int x, int y)
{
    for (int dy = 1; dy < TALL; dy += 6 * U)
        if (solid(l, w, x, y - dy))
            return true;
    return solid(l, w, x, y - TALL);
}
static void go_across(const struct level *l, struct world *w, int dx)
{
    int nx = w->x + dx, edge = nx + (dx > 0 ? HALF - 1 : -HALF);
    if (dx && blocked(l, w, edge, w->y)) {
        nx = dx > 0 ? (edge >> 12 << 12) - HALF : (((edge >> 12) + 1) << 12) + HALF;
        if ((dx > 0 && nx < w->x) || (dx < 0 && nx > w->x))
            nx = w->x;
        w->vx = 0;
        w->pounce = 0;
    }
    w->x = nx;
}
static void crack(const struct level *l, struct world *w, int tx, int ty)
{
    if (crumb_of(l, w, tx, ty) >= 0)
        return;
    for (int i = 0; i < MAX_CRUMBS; i++)
        if (!w->crumb[i].t) {
            w->crumb[i] = (struct crumb){ (int16_t)(ty * l->w + tx), 1 };
            w->events |= E_CRACK;
            return;
        }
}
static void go_down(const struct level *l, struct world *w, int in)
{
    int from = w->y, to = w->y + w->vy;
    bool was = w->ground;
    w->ground = 0;
    if (w->vy < 0) {
        for (int s = -1; s <= 1; s++)
            if (solid(l, w, w->x + s * (HALF - U), to - TALL)) {
                to = ((((to - TALL) >> 12) + 1) << 12) + TALL;
                w->vy = 0;
                break;
            }
        w->y = to;
        w->mover = -1;
        return;
    }
    int ty = to >> 12, land = 0, spring = 0;
    for (int s = -1; s <= 1 && !land; s++) {
        int tx = (w->x + s * (HALF - U)) >> 12, k = kind_at(l, w, tx, ty);
        bool above = from <= ty << 12;
        if (k == K_SOLID)
            land = 1;
        else if (above && (k == K_LEDGE || k == K_CRUMB) && !(in & IN_D && in & IN_JUMP))
            land = 1;
        else if (above && k == K_SPRING && w->vy > 260)
            spring = 1;
        else if (above && k == K_SPRING)
            land = 1;
    }
    if (land || spring)
        for (int s = -1; s <= 1; s++) {
            int tx = (w->x + s * (HALF - U)) >> 12;
            if (kind_at(l, w, tx, ty) == K_CRUMB)
                crack(l, w, tx, ty);
        }
    w->mover = -1;
    if (!land)                          /* a plank that is going by */
        for (int i = 0; i < l->nmover; i++) {
            int x, y, px, py, half;
            mover_at(&l->mover[i], w->time, &x, &y, &half);
            mover_at(&l->mover[i], w->time - 1, &px, &py, &half);
            if (no_abs(w->x - x) < half * U + HALF - U && from <= py + U && to >= y - U && !(in & IN_D && in & IN_JUMP)) {
                w->y = y, w->vy = 0, w->ground = 1, w->mover = (int8_t)i;
                if (!was)
                    w->events |= E_LAND;
                return;
            }
        }
    if (land) {
        w->y = ty << 12;
        if (!was && w->vy > 500)
            w->events |= E_LAND;
        w->vy = 0, w->ground = 1;
    } else if (spring) {
        w->y = ty << 12;
        w->vy = (int16_t)(in & IN_JUMP ? -1660 : -1130);
        w->sprung = 1, w->pounced = 0;
        w->events |= E_SPRING;
    } else {
        w->y = to;
    }
}

static void edwin(const struct level *l, struct world *w, int in)
{
    int press = in & ~w->was;
    w->was = (uint8_t)in;
    if (w->stun)
        w->stun--, in = press = 0;
    int way = !!(in & IN_R) - !!(in & IN_L), top = w->mad ? RUN * 5 / 4 : RUN;
    bool ice = l->zone == 3;
    if (press & IN_JUMP)
        w->want = 8;
    else if (w->want)
        w->want--;
    /* pipes, ladders and ivy */
    int tx = w->x >> 12;
    bool pipe = kind_at(l, w, tx, (w->y - 6 * U) >> 12) == K_CLIMB, under = kind_at(l, w, tx, (w->y + U) >> 12) == K_CLIMB;
    if (!w->climb && !w->pounce && ((pipe && in & IN_U && w->vy > -500) || (pipe && in & IN_D && !w->ground) || (under && !pipe && w->ground && in & IN_D && !(in & IN_JUMP)))) {
        w->climb = 1, w->mover = -1, w->pounced = 0;
        if (!pipe)
            w->y += 8 * U;
    }
    if (w->climb) {
        pipe = kind_at(l, w, tx, (w->y - 6 * U) >> 12) == K_CLIMB;
        w->ground = 0, w->sprung = 0;
        w->x = toward(w->x, (tx << 12) + 8 * U, 200);
        w->vx = 0;
        if (way)
            w->dir = (int8_t)way;
        if (w->want) {                  /* off it goes */
            w->climb = 0, w->want = 0;
            w->vx = (int16_t)(way * top), w->vy = in & IN_D ? 0 : -LEAP * 7 / 8;
            w->events |= E_JUMP;
        } else if (!pipe) {             /* the top (or the bottom) */
            w->climb = 0;
            w->vy = in & IN_U ? -760 : 0;
        } else {
            int v = in & IN_U ? -330 : in & IN_D ? 420 : 0;
            int head = w->y + v - TALL, foot = w->y + v;
            if (v < 0 && solid(l, w, w->x, head))
                v = 0;
            if (v > 0 && solid(l, w, w->x, foot))
                w->climb = 0, v = 0;
            w->y += v, w->vy = 0;
            if (way && !(in & (IN_U | IN_D)) && !blocked(l, w, w->x + way * 12 * U, w->y))
                w->climb = 0, w->vx = (int16_t)(way * 300);
        }
        if (w->climb)
            return;
    }
    if (w->pounce) {
        w->pounce--;
        w->vx = (int16_t)(w->dir * 1040);
        if (!w->pounce)
            w->vx = (int16_t)(w->dir * top);
    } else if (!w->stun) {
        int by = way ? w->ground ? ice ? 18 : 40 : 30 : w->ground ? ice ? 7 : 52 : 14;
        if (way && way * w->vx < 0 && w->ground && !ice)
            by = 80;
        w->vx = (int16_t)toward(w->vx, way * top, by);
        if (way)
            w->dir = (int8_t)way;
    }
    if (press & IN_POUNCE && !w->pounced && !w->pounce && !w->stun) {
        w->pounce = POUNCE, w->pounced = 1;
        w->vy = (int16_t)(w->vy < -300 ? w->vy / 2 : -300);
        w->sprung = 0;
        w->events |= E_POUNCE;
    }
    if (w->ground)
        w->coyote = 7, w->sprung = 0;
    else if (w->coyote)
        w->coyote--;
    if (w->want && w->coyote && !(in & IN_D && w->ground)) {
        w->vy = -LEAP, w->want = 0, w->coyote = 0, w->ground = 0, w->sprung = 0;
        if (w->mover >= 0) {            /* what it gave him he keeps, if it was upward */
            int x, y, px, py, half;
            mover_at(&l->mover[w->mover], w->time, &x, &y, &half), mover_at(&l->mover[w->mover], w->time - 1, &px, &py, &half);
            if (y < py)
                w->vy = (int16_t)(w->vy + (y - py) / 2);
        }
        w->mover = -1;
        w->events |= E_JUMP;
    }
    int g = w->pounce ? FALL / 3 : w->vy < 0 && !(in & IN_JUMP) && !w->sprung ? FALL * 5 / 2 : FALL;
    w->vy = (int16_t)(w->vy + g > FAST ? FAST : w->vy + g);
    go_across(l, w, w->vx);
    go_down(l, w, in);
    if (w->ground && !w->pounce)
        w->pounced = 0;
}

/* ---- the others ---- */
static void puff_away(struct world *w, struct foe *f, int dir)
{
    f->state = 9, f->t = 0, f->vy = -700, f->vx = (int16_t)(dir * 400);
    w->events |= E_BONK;
}
static bool ground_ahead(const struct level *l, const struct world *w, const struct foe *f, int by)
{
    int k = kind_at(l, w, (f->x + f->dir * by * U) >> 12, (f->y + 4 * U) >> 12);
    return (k == K_SOLID || k == K_LEDGE) && !solid(l, w, f->x + f->dir * by * U, f->y - 6 * U);
}
static void bird(const struct level *l, struct world *w, struct foe *f, const struct def *d);
static void foes(const struct level *l, struct world *w)
{
    for (int i = 0; i < l->nfoe; i++) {
        struct foe *f = &w->foe[i];
        const struct def *d = &l->foe[i];
        int dx = w->x - f->x, dy = w->y - f->y;
        if (f->state == 10 || (d->kind != O_BIRD && (no_abs(w->x - d->x * U) > 340 * U || no_abs(w->y - d->y * U) > 260 * U)))
            continue;                   /* gone, or nobody to see it */
        f->t++;
        if (f->state == 9) {            /* off, and out of the story */
            f->x += f->vx, f->y += f->vy;
            if (d->kind != O_PIGEON && d->kind != O_OWL)
                f->vy = (int16_t)(f->vy + 40);
            if (f->t > 120)
                f->state = 10;
            continue;
        }
        int hw = 9, hh = 12;            /* half as wide, and as tall */
        switch (d->kind) {
        case O_PIGEON:
            if (f->t % 40 == 0 && ((f->t / 40 * 7 + i) & 3) == 0)
                f->dir = (int8_t)-f->dir;
            if (f->t % 60 < 24 && ground_ahead(l, w, f, 8) && no_abs(f->x + f->dir * U - d->x * U) < d->a * U)
                f->x += f->dir * 90;
            else if (f->t % 60 < 24)
                f->dir = (int8_t)-f->dir;
            if (!w->down && no_abs(dx) < (w->pounce ? 26 : no_abs(w->vx) > 300 ? 46 : 20) * U && no_abs(dy) < 34 * U && !(w->pounce && no_abs(dx) > 16 * U)) {
                bool caught = w->pounce && no_abs(dx) <= 16 * U && no_abs(dy) < 20 * U;
                f->dir = dx > 0 ? -1 : 1;
                puff_away(w, f, f->dir);
                f->vy = -430, f->vx = (int16_t)(f->dir * 520);
                w->events = (w->events & ~(uint32_t)E_BONK) | E_COO;
                w->chased++;
                if (caught)             /* only a feather, and what it was eating */
                    w->fish = (int16_t)(w->fish + 3), w->events |= E_BONK | E_FISH;
            }
            continue;
        case O_HOG:
            hw = 9, hh = 10;
            if (!ground_ahead(l, w, f, 10) || (f->x - d->x * U) * f->dir > d->a * U)
                f->dir = (int8_t)-f->dir;
            f->x += f->dir * 96;
            break;
        case O_DOG: {
            hw = 12, hh = 17;
            if (f->state == 1) {        /* seeing stars */
                if (f->t > 220)
                    f->state = 0;
                continue;
            }
            bool sees = !w->down && no_abs(dy) < 52 * U && no_abs(dx) < 150 * U && no_abs(w->x - d->x * U) < (d->a + 40) * U;
            if (sees && !f->hits)
                w->events |= E_BARK;
            f->hits = sees;
            if (sees && no_abs(dx) > 6 * U)
                f->dir = dx > 0 ? 1 : -1;
            bool may = ground_ahead(l, w, f, 13) && (f->x - d->x * U) * f->dir < d->a * U;
            f->vx = (int16_t)(may ? f->dir * (sees ? 390 : 130) : 0);
            if (!may && !sees)
                f->dir = (int8_t)-f->dir;
            f->x += f->vx;
            break;
        }
        case O_OWL: {
            hw = 10, hh = 15;
            int a = (int)(w->time * 256 / (uint32_t)d->c + (uint32_t)i * 40);
            int nx = d->x * U + d->a * wave(a) / 16, ny = d->y * U + d->b * wave(2 * a + 64) / 16;
            if ((a & 255) == 64)
                w->events |= E_SWOOP;
            f->dir = nx >= f->x ? 1 : -1;
            f->x = nx, f->y = ny;
            break;
        }
        case O_BIRD:
            bird(l, w, f, d);
            continue;
        }
        dx = w->x - f->x, dy = w->y - f->y;
        if (w->down || w->done || no_abs(dx) > hw * U + HALF || dy < -hh * U || dy - TALL > 0)
            continue;
        bool onto = w->vy > 0 && dy < -(hh - 8) * U && !w->ground;
        if (w->mad) {
            puff_away(w, f, w->dir);
        } else if (d->kind == O_HOG) {
            hurt(w, f->x);
        } else if (onto || w->pounce) {
            if (d->kind == O_DOG)
                f->state = 1, f->t = 0, w->events |= E_BONK;
            else
                puff_away(w, f, w->dir);
            if (onto || w->pounce) {
                w->vy = (int16_t)(w->was & IN_JUMP ? -1240 : -860), w->sprung = 1, w->pounced = 0, w->ground = 0;
                w->pounce = 0;
            }
        } else {
            hurt(w, f->x);
        }
    }
}

/* The magpie, on its own ground: it crosses high up, comes down at him,
 * and must catch its breath. Three times on the beak, and it lets go. */
enum { BIRD_HIGH, BIRD_AIM, BIRD_DIVE, BIRD_REST, BIRD_RISE, BIRD_DIZZY, BIRD_BEATEN };
static void bird(const struct level *l, struct world *w, struct foe *f, const struct def *d)
{
    (void)l;
    int left = (d->x - d->a) * U, right = (d->x + d->a) * U, high = d->y * U, low = (d->y + d->b) * U, speed = 420 + f->hits * 90;
    if (no_abs(w->x - d->x * U) > (d->a + 60) * U || no_abs(w->y - low) > 220 * U)
        return;
    switch (f->state) {
    case BIRD_HIGH:
        f->x += f->dir * speed;
        f->y = toward(f->y, high + wave(f->t * 4) * 6 / 16, 500);
        if (f->x < left || f->x > right)
            f->dir = f->x < left ? 1 : -1;
        if (f->t > 130 - f->hits * 20 && no_abs(f->x - w->x) < 110 * U && no_abs(f->x - w->x) > 40 * U && (w->x > f->x) == (f->dir > 0) && !w->down)
            f->state = BIRD_AIM, f->t = 0, w->events |= E_CAW;
        break;
    case BIRD_AIM:
        f->y -= 60;
        if (f->t > 26 - f->hits * 4) {
            f->state = BIRD_DIVE, f->t = 0;
            f->dir = w->x > f->x ? 1 : -1;
            f->vy = (int16_t)(900 + f->hits * 80);
            int n = (low - f->y) / f->vy + 1, vx = (w->x - f->x) / n;
            f->vx = (int16_t)(vx > 1100 ? 1100 : vx < -1100 ? -1100 : vx);
            w->events |= E_SWOOP;
        }
        break;
    case BIRD_DIVE:
        f->x += f->vx, f->y += f->vy;
        if (f->x < left || f->x > right)
            f->x = f->x < left ? left : right;
        if (f->y >= low)
            f->y = low, f->state = BIRD_REST, f->t = 0, w->events |= E_LAND;
        break;
    case BIRD_REST:
        f->dir = w->x > f->x ? 1 : -1;
        if (f->t > 105 - f->hits * 20)
            f->state = BIRD_RISE, f->t = 0;
        break;
    case BIRD_DIZZY:
        if (f->t > 70)
            f->state = BIRD_RISE, f->t = 0;
        return;
    case BIRD_RISE:
        f->y -= 620;
        if (f->y <= high)
            f->state = BIRD_HIGH, f->t = 0;
        break;
    case BIRD_BEATEN:
        f->x += 500, f->y -= 380;
        return;
    }
    int dx = w->x - f->x, dy = w->y - f->y;
    if (w->down || w->done || no_abs(dx) > 14 * U + HALF || dy < -26 * U || dy - TALL > 0)
        return;
    if ((w->vy > 0 && dy < -12 * U && !w->ground) || w->pounce) {
        w->vy = -1100, w->vx = (int16_t)(dx < 0 ? -500 : 500), w->sprung = 1, w->pounced = 0, w->ground = 0, w->pounce = 0;
        w->safe = w->safe > 60 ? w->safe : 60;
        w->events |= E_BONK;
        f->t = 0;
        if (++f->hits >= 3) {
            f->state = BIRD_BEATEN;
            w->events |= E_CAW;
        } else {
            f->state = BIRD_DIZZY;
            f->y = f->y > low ? low : f->y;
        }
    } else if (f->state != BIRD_RISE) {
        hurt(w, f->x);
    }
}
static bool bird_about(const struct level *l, const struct world *w)    /* is there one yet to beat? */
{
    for (int i = 0; i < l->nfoe; i++)
        if (l->foe[i].kind == O_BIRD && w->foe[i].state != BIRD_BEATEN)
            return true;
    return false;
}

static void items(const struct level *l, struct world *w)
{
    int x = w->x >> 8, y = (w->y >> 8) - 7;
    for (int i = 0; i < l->nitem; i++) {
        const struct item *t = &l->item[i];
        int dx = no_abs(t->x - x), dy = no_abs(t->y - 6 - y);
        if (dx > 28 || dy > 40 || got(w, i))
            continue;
        bool touch = dx < 15 && dy < 14;
        switch (t->kind) {
        case O_LAMP:
            if (dx < 14 && (w->y >> 8) <= t->y + 4) {       /* not through the floor */
                w->got[i / 32] |= 1u << i % 32;
                w->fx = t->x, w->fy = t->y, w->lamp = (uint8_t)i;
                w->events |= E_LAMP;
            }
            break;
        case O_HOME:
            if (dx < 12 && dy < 20 && w->ground && !bird_about(l, w))
                w->done = 1, w->events |= E_HOME;
            break;
        case O_SIGN:
            break;
        default:
            if (!touch)
                break;
            w->got[i / 32] |= 1u << i % 32;
            if (t->kind == O_FISH) {
                w->fish++, w->events |= E_FISH;
            } else if (t->kind == O_BELL) {
                w->bells |= (uint8_t)(1 << (t->arg & 7)), w->events |= E_BELL;
            } else if (t->kind == O_MILK) {
                w->lives += w->lives < 99, w->events |= E_MILK;
            } else {
                w->mad = 480, w->events |= E_CATNIP;
            }
        }
    }
}

static void step(const struct level *l, struct world *w, int in)
{
    w->events = 0;
    if (w->over)
        return;
    w->time++;
    for (int i = 0; i < MAX_CRUMBS; i++)
        if (w->crumb[i].t && ++w->crumb[i].t > CRUMB_BACK)
            w->crumb[i].t = 0;
    if (w->down) {                      /* one of the nine has gone */
        w->vy = (int16_t)(w->vy + FALL > FAST ? FAST : w->vy + FALL);
        w->y += w->vy;
        if (!--w->down) {
            if (!w->lives) {
                w->over = 1;
                return;
            }
            w->x = w->fx * U, w->y = w->fy * U, w->vx = w->vy = 0, w->safe = 90, w->ground = 1, w->pounce = w->stun = w->pounced = 0;
            for (int i = 0; i < l->nfoe; i++)
                if (l->foe[i].kind == O_BIRD && w->foe[i].state != BIRD_BEATEN)
                    w->foe[i].state = BIRD_RISE, w->foe[i].t = 0;
        }
    } else if (!w->done) {
        if (w->mover >= 0) {            /* it takes him along */
            int x, y, px, py, half;
            mover_at(&l->mover[w->mover], w->time, &x, &y, &half), mover_at(&l->mover[w->mover], w->time - 1, &px, &py, &half);
            int vx = w->vx, dir = w->pounce;
            go_across(l, w, x - px);
            w->vx = (int16_t)vx, w->pounce = (int16_t)dir;
            w->y = y;
        }
        edwin(l, w, in);
        int k = kind_at(l, w, w->x >> 12, (w->y - 4 * U) >> 12);
        if (k == K_WET || w->y > (l->h * TILE + 20) * U)
            lose_life(w, E_SPLASH);
        else if (k == K_SHARP && w->vy >= 0)
            hurt(w, w->x + w->dir * U);
        if (w->safe)
            w->safe--;
        if (w->mad)
            w->mad--;
        if (!w->down)
            items(l, w);
    }
    foes(l, w);
}
