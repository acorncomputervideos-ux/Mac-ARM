#pragma once
/*
 * Hellcat: the rules (original; docs/HELLCAT.md). Whole numbers, nothing of
 * the machine's, and the same every time, so they can be played by the tests.
 * Places are in 1/4096 m, speeds in the same each tick, sixty ticks a second.
 */
#include "apps/hellcat/level.h"
#include "apps/common/sines.h"
enum { ONE = 4096, FOES_MAX = THINGS + 24, SHOTS = 160, FXS = 220, SPECKS = 700, EVS = 24 };
#define CM(n) ((n) * ONE / 100)

enum { A_CLAWS, A_NAILS, A_BLUNDER, A_HAIR, A_LASER, A_TAILS };         /* weapons */
enum { AM_BONES, AM_HAIR, AM_CELLS, AM_SOULS, AMMOS };
enum { IN_FIRE = 1, IN_JUMP = 2, IN_USE = 4, IN_NEXT = 8, IN_PREV = 16, IN_RUN = 32, IN_MEOW = 64 };
struct input { int go, side, turn, look; int keys; int pick; };         /* go, side: -256 to 256; turn, look: 65536 to the turn; pick: 1 to 6, a weapon */
enum { EV_CLAW = 1, EV_NAIL, EV_BLUNDER, EV_HAIR, EV_LASER, EV_TAILS, EV_NONE, EV_BOOM, EV_HIT, EV_PICK, EV_AMMO, EV_GUN, EV_KEY, EV_LIFE, EV_NIP, EV_HURT, EV_DIE, EV_JUMP, EV_LAND, EV_DOOR, EV_LOCKED, EV_LIFT, EV_SECRET, EV_MEOW,
       EV_LETTER, EV_FIRE, EV_GOO, EV_SUCK, EV_FUSE, EV_CLIMB, EV_EXIT, EV_WAVE, EV_WAKE, EV_GONE = EV_WAKE + FOES, EV_SPLASH = EV_GONE + FOES, EV_COUNT };
struct ev_ { int id, x, z; };

struct foe {
    uint8_t kind, state, skill, tag;            /* kind: T_; 0: nobody */
    int32_t x, y, z, vx, vy, vz;
    int yaw, hp, t, cool, way, wayt, foe;       /* t: in this state; way: off the straight line; foe: which player */
    int32_t fromx, fromz;
};
enum { F_ASLEEP, F_WAITING, F_COMING, F_HITTING, F_HURT, F_DYING, F_GONE };     /* waiting: for its tag to be woken */
struct item { uint8_t kind, tag, skill, gone; int32_t x, y, z; int hp, turn, t; };
struct shot { uint8_t kind, by; int32_t x, y, z, vx, vy, vz; int life, hurt; };  /* kind: FX_ - S_FX + 1; by: 1 + player, 0 a foe's */
struct fx { int16_t pic, n, each, size; int32_t x, y, z, vy; int t; };           /* n pictures from pic on, so many ticks each */
struct speck { int32_t x, y, z, vx, vy, vz; uint32_t c; int16_t left, size; };
struct player {
    bool in;
    int32_t x, y, z, vx, vy, vz, up;            /* up: how far the eye lags behind a step */
    int yaw, pitch, hp, armour, coat;           /* coat: 0 none, 1 collar, 2 cone */
    int ammo[AMMOS], have, gun, next, swap, cool, kick;       /* swap: 0 up, counting while it changes */
    int keys, nip, bob, red, gold, dead, air, jumps, step, ouch, grin, was, meow, frame, climb;
    int32_t hx, hz;                             /* where he was hurt from */
    int fish;                                   /* foes seen off */
};
struct mv_ { int32_t dy; int state, t; };       /* 0 shut, 1 opening, 2 open, 3 shutting */
static struct {
    const struct place *p;
    struct foe foe[FOES_MAX]; int nfoe;
    struct item item[THINGS + 40]; int nitem;
    struct shot shot[SHOTS]; struct fx fx[FXS]; struct speck speck[SPECKS];
    int fxat, speckat;
    struct player pl[2];
    struct mv_ mv[MOVERS];
    bool did[TRIGGERS], woken[256];
    int skill, time, foes, gone, secrets, found, picks, got, wave, wavet, done, next;          /* next: the place this flap goes to + 1; 0: whatever comes after */
    const char *say; int sayt;
    struct ev_ ev[EVS]; int nev;
    int shake, lives;
    int32_t dotx, doty, dotz; int dott;         /* where the laser's dot is */
    int boss;
} W;
static uint32_t w_seed = 1;
static int wr(int n) { w_seed = w_seed * 1664525u + 1013904223u; return n > 0 ? (int)(((uint64_t)(w_seed >> 4) * (uint32_t)n) >> 28) : 0; }
static void ev(int id, int32_t x, int32_t z) { if (W.nev < EVS) W.ev[W.nev++] = (struct ev_){ id, x, z }; }
static void say_(const char *s) { W.say = s, W.sayt = 240; }

static const struct foe_is { int16_t hp, speed, r, h, bite, reach, cool, flinch; bool flies; } foe_is[FOES] = {      /* speed: cm a second; r, h, reach: cm; flinch: of 256 */
    { 20, 330, 28, 95, 6, 110, 40, 200, false }, { 55, 520, 45, 120, 13, 150, 50, 110, false }, { 45, 210, 32, 185, 9, 0, 110, 170, false }, { 130, 260, 50, 105, 14, 150, 45, 60, false }, { 25, 420, 34, 60, 0, 0, 100, 220, true },
    { 24, 560, 26, 115, 0, 130, 0, 90, false }, { 230, 190, 48, 225, 20, 170, 110, 40, false }, { 1100, 230, 60, 300, 26, 210, 90, 10, false }, { 850, 560, 95, 200, 22, 240, 80, 8, true }, { 2000, 300, 105, 280, 34, 300, 100, 6, false },
};
static const struct gun_is { int16_t ammo, uses, cool, kick; } gun_is[WEAPONS] = { { -1, 0, 22, 0 }, { AM_BONES, 1, 7, 60 }, { AM_BONES, 4, 48, 260 }, { AM_HAIR, 1, 44, 200 }, { AM_CELLS, 1, 4, 8 }, { AM_SOULS, 1, 62, 120 } };
static const int ammo_most[AMMOS] = { 250, 50, 300, 30 };

/* ---- what is solid ---- */
static unsigned vox_at(int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= MX || y >= MY || z >= MZ ? 1u : W.p->vox[VOX(x, y, z)]; }
static bool cell_hits(unsigned v, int cx, int cz, int32_t x0, int32_t x1, int32_t z0, int32_t z1)      /* a box in that cell, seen from above */
{
    int32_t u0 = MAX(x0 - cx * ONE, 0), u1 = MIN(x1 - cx * ONE, ONE), w0 = MAX(z0 - cz * ONE, 0), w1 = MIN(z1 - cz * ONE, ONE);
    switch (V_SHAPE(v)) {
    case SH_SW: return u0 + w0 < ONE;
    case SH_SE: return w0 < u1;
    case SH_NE: return u1 + w1 > ONE;
    case SH_NW: return u0 < w1;
    }
    return true;
}
static bool mover_box(int i, int32_t *b)                /* where it is now: x0 y0 z0 x1 y1 z1 */
{
    const struct mover *m = &W.p->mover[i];
    int32_t dy = m->kind == MV_STILL ? 0 : W.mv[i].dy;
    b[0] = m->x0 * 16, b[1] = m->y0 * 16 + dy, b[2] = m->z0 * 16, b[3] = m->x1 * 16, b[4] = m->y1 * 16 + dy, b[5] = m->z1 * 16;
    return m->kind != MV_STILL;
}
static bool blocked(int32_t x, int32_t y, int32_t z, int32_t r, int32_t h)
{
    int32_t x0 = x - r, x1 = x + r, z0 = z - r, z1 = z + r;
    for (int cy = y >> 11; cy <= (y + h - 1) >> 11; cy++)
        for (int cz = z0 >> 12; cz <= (z1 - 1) >> 12; cz++)
            for (int cx = x0 >> 12; cx <= (x1 - 1) >> 12; cx++) {
                unsigned v = vox_at(cx, cy, cz);
                if (V_MAT(v) && (!V_SHAPE(v) || cell_hits(v, cx, cz, x0, x1, z0, z1)))
                    return true;
            }
    for (int i = 0; i < W.p->nmover; i++) {
        int32_t b[6];
        if (mover_box(i, b) && x1 > b[0] && x0 < b[3] && z1 > b[2] && z0 < b[5] && y + h > b[1] && y < b[4])
            return true;
    }
    return false;
}
static bool solid_at(int32_t x, int32_t y, int32_t z)
{
    int cx = x >> 12, cy = y >> 11, cz = z >> 12;
    unsigned v = vox_at(cx, cy, cz);
    if (V_MAT(v) && (!V_SHAPE(v) || cell_hits(v, cx, cz, x, x + 1, z, z + 1)))
        return true;
    for (int i = 0; i < W.p->nmover; i++) {
        int32_t b[6];
        if (mover_box(i, b) && x >= b[0] && x < b[3] && z >= b[2] && z < b[5] && y >= b[1] && y < b[4])
            return true;
    }
    return false;
}
static int32_t floor_under(int32_t x, int32_t y, int32_t z, int32_t r, int *on)         /* the highest thing to stand on at y or below; on: the mover, or -1 */
{
    int32_t x0 = x - r, x1 = x + r, z0 = z - r, z1 = z + r, top = 0;
    *on = -1;
    for (int cz = z0 >> 12; cz <= (z1 - 1) >> 12; cz++)
        for (int cx = x0 >> 12; cx <= (x1 - 1) >> 12; cx++)
            for (int cy = (y + 40) / 2048 - 1; cy >= 0; cy--) {
                unsigned v = vox_at(cx, cy, cz);
                if (V_MAT(v) && (!V_SHAPE(v) || cell_hits(v, cx, cz, x0, x1, z0, z1))) {
                    top = MAX(top, (cy + 1) * 2048);
                    break;
                }
            }
    for (int i = 0; i < W.p->nmover; i++) {
        int32_t b[6];
        if (mover_box(i, b) && x1 > b[0] && x0 < b[3] && z1 > b[2] && z0 < b[5] && b[4] <= y + 200 && b[4] > top)
            top = b[4], *on = i;
    }
    return top;
}
/* From a to b in a straight line: how far of 65536 it gets. */
static int trace(int32_t ax, int32_t ay, int32_t az, int32_t bx, int32_t by, int32_t bz)
{
    int64_t dx = bx - ax, dy = by - ay, dz = bz - az;
    int n = fsqrt(dx * dx + dy * dy + dz * dz) / 380 + 1;
    for (int i = 1; i <= n; i++)
        if (solid_at((int32_t)(ax + dx * i / n), (int32_t)(ay + dy * i / n), (int32_t)(az + dz * i / n)))
            return (int)((int64_t)(i - 1) * 65536 / n);
    return 65536;
}
/* Walks: what stops one is walked along, and half a metre is a step. True: got somewhere. */
static bool walk(int32_t *x, int32_t *y, int32_t *z, int32_t r, int32_t h, int32_t dx, int32_t dz, bool step)
{
    bool any = false;
    for (int k = 0; k < 2; k++) {
        int32_t mx = k ? 0 : dx, mz = k ? dz : 0, q = ABS(mx + mz);
        if (!q)
            continue;
        if (!blocked(*x + mx, *y, *z + mz, r, h)) {
            *x += mx, *z += mz, any = true;
        } else if (step && !blocked(*x + mx, *y + 2060, *z + mz, r, h) && !blocked(*x, *y + 2060, *z, r, h)) {
            int on;
            *x += mx, *z += mz, *y = MAX(floor_under(*x, *y + 2060, *z, r, &on), *y), any = true;
        } else {
            for (int s = -1; s <= 1; s += 2)                    /* along a wall that runs aslant */
                if (!blocked(*x + mx + (k ? s * q : 0), *y, *z + mz + (k ? 0 : s * q), r, h)) {
                    *x += mx + (k ? s * q : 0), *z += mz + (k ? 0 : s * q), any = true;
                    break;
                }
        }
    }
    return any;
}

/* ---- things to look at ---- */
static void fx_add(int pic, int n, int each, int size, int32_t x, int32_t y, int32_t z, int32_t vy) { W.fx[W.fxat++ % FXS] = (struct fx){ (int16_t)pic, (int16_t)n, (int16_t)each, (int16_t)size, x, y, z, vy, 1 }; }
static void spray(int n, uint32_t c, int32_t x, int32_t y, int32_t z, int fast, int size)
{
    for (int i = 0; i < n; i++)
        W.speck[W.speckat++ % SPECKS] = (struct speck){ x, y, z, wr(fast * 2) - fast, wr(fast * 2) - fast / 2, wr(fast * 2) - fast, c, (int16_t)(20 + wr(30)), (int16_t)size };
}
static const uint32_t bits_of[FOES] = { 0xa08080, 0xff8020, 0xe8dcb8, 0xc03038, 0x90a0b8, 0x70d040, 0xe080b0, 0xe8f0f8, 0x4060c0, 0xff8020 };

/* ---- hurting ---- */
static void boom(int32_t x, int32_t y, int32_t z, int most, int32_t reach, int by);
static void wake(struct foe *f) { if (f->state == F_ASLEEP) f->state = F_COMING, f->t = 0, f->cool = 20 + wr(40), ev(EV_WAKE + f->kind - T_MOUSE, f->x, f->z); }
static void noise(int32_t x, int32_t z, int32_t far)
{
    for (int i = 0; i < W.nfoe; i++) {
        struct foe *f = &W.foe[i];
        if (f->kind && f->state == F_ASLEEP && ABS(f->x - x) < far && ABS(f->z - z) < far && trace(f->x, f->y + ONE, f->z, x, f->y + ONE, z) == 65536)
            wake(f);
    }
}
static void item_add(int kind, int32_t x, int32_t y, int32_t z)
{
    if (W.nitem < THINGS + 40)
        W.item[W.nitem++] = (struct item){ .kind = (uint8_t)kind, .x = x, .y = y, .z = z, .hp = 20 };
}
static void foe_hurt(struct foe *f, int n, int32_t x, int32_t z, int by)
{
    const struct foe_is *k = &foe_is[f->kind - T_MOUSE];
    if (f->state >= F_DYING || f->state == F_WAITING)
        return;
    wake(f);
    if (by) {
        f->foe = by - 1;
        if (W.pl[by - 1].nip) n *= 3;
    }
    f->hp -= n;
    spray(MIN(n / 3, 8) + 2, bits_of[f->kind - T_MOUSE], f->x, f->y + CM(k->h) * 2 / 3, f->z, 150, 10);
    int64_t dx = f->x - x, dz = f->z - z;
    int q = MAX(fsqrt(dx * dx + dz * dz), 1), push = MIN(n * 9, 420) * 40 / MAX(k->r, 1);
    f->vx += (int32_t)(dx * push / q), f->vz += (int32_t)(dz * push / q);
    if (f->hp <= 0) {
        f->state = F_DYING, f->t = 0, W.gone++;
        if (by) {
            W.pl[by - 1].fish++;
            if (W.pl[by - 1].fish % 9 == 0) W.pl[by - 1].grin = 60;
        }
        ev(EV_GONE + f->kind - T_MOUSE, f->x, f->z);
        spray(16, 0xff9030, f->x, f->y + ONE / 2, f->z, 200, 12);
        if (f->kind == T_CUCUMBER) boom(f->x, f->y + ONE / 2, f->z, 60, CM(260), by);
        else if (f->kind == T_POSTMAN && wr(3) == 0) item_add(T_BONES, f->x, f->y, f->z);
        else if (f->kind == T_GROOMER) item_add(T_HAIR, f->x, f->y, f->z);
        else if (f->kind == T_VACUUM && wr(2)) item_add(T_CELL, f->x, f->y, f->z);
        else if (f->kind == T_MOUSE && wr(5) == 0) item_add(T_TREAT, f->x, f->y, f->z);
        if (f->kind >= T_VET) for (int i = 0; i < 6; i++) fx_add(FX_BOOM, 6, 7, 300, f->x + wr(2 * ONE) - ONE, f->y + wr(3 * ONE), f->z + wr(2 * ONE) - ONE, 0);
    } else if (f->state != F_HURT && wr(256) < k->flinch) {
        f->state = F_HURT, f->t = 0;
    }
}
static void player_hurt(struct player *p, int n, int32_t x, int32_t z)
{
    static const int scale[4] = { 45, 80, 100, 145 };
    if (p->dead || p->nip || W.done)
        return;
    n = MAX(n * scale[W.skill] / 100, 1);
    int held = MIN(n * (p->coat == 2 ? 50 : 33) / 100, p->armour);
    p->armour -= held, n -= held;
    if (!p->armour) p->coat = 0;
    p->hp -= n, p->red = MIN(p->red + 8 + n * 2, 90), p->ouch = n > 20 ? 40 : 24, p->hx = x, p->hz = z;
    ev(EV_HURT, p->x, p->z);
    if (p->hp <= 0) p->hp = 0, p->dead = 1, p->vy = 0, W.lives--, ev(EV_DIE, p->x, p->z);
}
static void boom(int32_t x, int32_t y, int32_t z, int most, int32_t reach, int by)
{
    fx_add(FX_BOOM, 6, 5, reach / CM(1) * 256 / 260, x, y, z, 0);
    spray(26, 0xffa030, x, y, z, 420, 14), spray(10, 0xffffa0, x, y, z, 300, 10);
    W.shake = MAX(W.shake, 14), ev(EV_BOOM, x, z);
    for (int i = 0; i < W.nfoe; i++) {
        struct foe *f = &W.foe[i];
        if (!f->kind || f->state >= F_DYING || f->state == F_WAITING) continue;
        int64_t dx = f->x - x, dy = f->y + ONE / 2 - y, dz = f->z - z;
        int d = MAX(fsqrt(dx * dx + dy * dy + dz * dz) - CM(foe_is[f->kind - T_MOUSE].r), 0);
        if (d < reach && trace(x, y, z, f->x, f->y + ONE / 2, f->z) > 60000) foe_hurt(f, most * (reach - d) / reach + 1, x, z, by);
    }
    for (int i = 0; i < 2; i++) {
        struct player *p = &W.pl[i];
        if (!p->in || p->dead) continue;
        int64_t dx = p->x - x, dy = p->y + ONE / 2 - y, dz = p->z - z;
        int d = fsqrt(dx * dx + dy * dy + dz * dz);
        if (d >= reach || trace(x, y, z, p->x, p->y + ONE, p->z) < 60000) continue;
        player_hurt(p, most * (reach - d) / reach / 2 + 1, x, z);
        if (d) p->vx += (int32_t)(dx * 260 / d), p->vz += (int32_t)(dz * 260 / d), p->vy += 260 * (reach - d) / reach;
    }
    for (int i = 0; i < W.nitem; i++) {
        struct item *t = &W.item[i];
        if (t->kind == T_BARREL && !t->gone && !t->t && ABS(t->x - x) < reach && ABS(t->z - z) < reach && ABS(t->y - y) < reach) t->t = 6 + wr(8);   /* one sets off the next */
    }
}

/* ---- shots ---- */
enum { SH_LETTER = 1, SH_BONE, SH_HAIR, SH_CONE, SH_GOO, SH_FIRE, SH_FEATHER, SH_SOUL };
static struct shot *shoot(int kind, int by, int32_t x, int32_t y, int32_t z, int yaw, int pitch, int fast, int hurt)    /* fast: cm a second */
{
    for (int i = 0; i < SHOTS; i++) {
        struct shot *s = &W.shot[i];
        if (s->kind) continue;
        int32_t v = CM(fast) / 60, c = fcos(pitch);
        *s = (struct shot){ (uint8_t)kind, (uint8_t)by, x, y, z, (int32_t)((int64_t)v * fsin(yaw) / 16384 * c / 16384), v * fsin(pitch) / 16384, (int32_t)((int64_t)v * fcos(yaw) / 16384 * c / 16384), 360, hurt };
        return s;
    }
    return 0;
}
static struct foe *foe_near(int32_t x, int32_t y, int32_t z, int32_t more)      /* whom a point is in */
{
    for (int i = 0; i < W.nfoe; i++) {
        struct foe *f = &W.foe[i];
        if (!f->kind || f->state >= F_DYING || f->state == F_WAITING) continue;
        int32_t r = CM(foe_is[f->kind - T_MOUSE].r) + more;
        if (ABS(f->x - x) < r && ABS(f->z - z) < r && y > f->y - more && y < f->y + CM(foe_is[f->kind - T_MOUSE].h) + more) return f;
    }
    return 0;
}
static struct item *barrel_near(int32_t x, int32_t y, int32_t z, int32_t more)
{
    for (int i = 0; i < W.nitem; i++) {
        struct item *t = &W.item[i];
        if (t->kind == T_BARREL && !t->gone && ABS(t->x - x) < CM(34) + more && ABS(t->z - z) < CM(34) + more && y > t->y && y < t->y + ONE) return t;
    }
    return 0;
}
static void barrel_hurt(struct item *t, int n) { if ((t->hp -= n) <= 0 && !t->t) t->t = 1; }
static void secret_hit(int32_t x, int32_t y, int32_t z, int32_t near)          /* a wall that isn't, scratched or shot */
{
    for (int i = 0; i < W.p->nmover; i++) {
        int32_t b[6];
        if (W.p->mover[i].kind != MV_SECRET || W.mv[i].state) continue;
        mover_box(i, b);
        if (x > b[0] - near && x < b[3] + near && y > b[1] - near && y < b[4] + near && z > b[2] - near && z < b[5] + near)
            W.mv[i].state = 1, ev(EV_DOOR, x, z);
    }
}
/* A shot that gets there at once. True: it met somebody. */
static bool ray(int by, int32_t x, int32_t y, int32_t z, int yaw, int pitch, int32_t far, int hurt, uint32_t c, int32_t wide)
{
    int64_t vx = (int64_t)fsin(yaw) * fcos(pitch) >> 14, vy = fsin(pitch), vz = (int64_t)fcos(yaw) * fcos(pitch) >> 14;
    int step = 500, n = far / step;
    for (int i = 1; i <= n; i++) {
        int32_t px = (int32_t)(x + vx * i * step / 16384), py = (int32_t)(y + vy * i * step / 16384), pz = (int32_t)(z + vz * i * step / 16384);
        struct foe *f = foe_near(px, py, pz, wide);
        if (f) {
            foe_hurt(f, hurt, x, z, by);
            W.dotx = px, W.doty = py, W.dotz = pz;
            return true;
        }
        struct item *t = barrel_near(px, py, pz, wide / 2);
        if (t) {
            barrel_hurt(t, hurt);
            W.dotx = px, W.doty = py, W.dotz = pz;
            return true;
        }
        if (solid_at(px, py, pz)) {
            px = (int32_t)(x + vx * (i * step - 300) / 16384), py = (int32_t)(y + vy * (i * step - 300) / 16384), pz = (int32_t)(z + vz * (i * step - 300) / 16384);
            secret_hit(px, py, pz, 700);
            if (c) spray(3, c, px, py, pz, 90, 8);
            W.dotx = px, W.doty = py, W.dotz = pz;
            return false;
        }
        W.dotx = px, W.doty = py, W.dotz = pz;
    }
    return false;
}
static void shots_step(void)
{
    for (int i = 0; i < SHOTS; i++) {
        struct shot *s = &W.shot[i];
        if (!s->kind) continue;
        if (--s->life <= 0) { s->kind = 0; continue; }
        if (s->kind == SH_HAIR || s->kind == SH_GOO) s->vy -= s->kind == SH_HAIR ? 5 : 9;
        if (s->kind == SH_SOUL) {                               /* each finds somebody */
            struct foe *best = 0; int64_t near = (int64_t)20 * ONE * 20 * ONE;
            for (int k = 0; k < W.nfoe; k++) {
                struct foe *f = &W.foe[k];
                if (!f->kind || f->state >= F_DYING || f->state == F_WAITING) continue;
                int64_t dx = f->x - s->x, dz = f->z - s->z, q = dx * dx + dz * dz + (int64_t)((k * 7 + i * 13) % 16) * ONE * ONE;
                if (q < near) near = q, best = f;
            }
            if (best && s->life < 345) {
                int64_t dx = best->x - s->x, dy = best->y + CM(foe_is[best->kind - T_MOUSE].h) / 2 - s->y, dz = best->z - s->z;
                int q = MAX(fsqrt(dx * dx + dy * dy + dz * dz), 1);
                s->vx += (int32_t)((dx * 900 / q - s->vx) / 9), s->vy += (int32_t)((dy * 900 / q - s->vy) / 9), s->vz += (int32_t)((dz * 900 / q - s->vz) / 9);
            }
            if (W.time % 2 == 0) spray(1, i & 1 ? 0x60c0ff : 0xc080ff, s->x, s->y, s->z, 20, 10);
        }
        int n = MAX(MAX(ABS(s->vx), ABS(s->vy)), ABS(s->vz)) / 900 + 1;
        for (int k = 0; k < n && s->kind; k++) {
            s->x += s->vx / n, s->y += s->vy / n, s->z += s->vz / n;
            bool stop = false;
            if (s->by) {
                struct foe *f = foe_near(s->x, s->y, s->z, 250);
                struct item *t = f ? 0 : barrel_near(s->x, s->y, s->z, 200);
                if (f && s->kind != SH_HAIR) foe_hurt(f, s->hurt, s->x - s->vx * 8, s->z - s->vz * 8, s->by), ev(EV_HIT, s->x, s->z);
                if (t && s->kind != SH_HAIR) barrel_hurt(t, s->hurt);
                stop = f || t;
            } else {
                for (int q = 0; q < 2; q++) {
                    struct player *p = &W.pl[q];
                    if (p->in && !p->dead && ABS(p->x - s->x) < CM(45) && ABS(p->z - s->z) < CM(45) && s->y > p->y && s->y < p->y + CM(165)) {
                        player_hurt(p, s->hurt, s->x - s->vx * 20, s->z - s->vz * 20), stop = true;
                        if (s->kind == SH_CONE) p->step = -90;  /* he can't see his feet for a while */
                    }
                }
            }
            if (!stop && solid_at(s->x, s->y, s->z)) {
                stop = true;
                s->x -= s->vx / n, s->y -= s->vy / n, s->z -= s->vz / n;
                if (s->by) secret_hit(s->x, s->y, s->z, 900);
                if (s->kind == SH_BONE) spray(3, 0xf0e4c0, s->x, s->y, s->z, 100, 8);
            }
            if (stop) {
                if (s->kind == SH_HAIR) boom(s->x, s->y, s->z, 110, CM(330), s->by);
                else if (s->kind == SH_SOUL) fx_add(FX_STAR, 4, 4, 400, s->x, s->y, s->z, 0);
                else if (s->kind == SH_FIRE || s->kind == SH_LETTER) fx_add(FX_BOOM + 1, 4, 3, 110, s->x, s->y, s->z, 0), spray(8, 0xff8020, s->x, s->y, s->z, 160, 10);
                else if (s->kind == SH_GOO) spray(12, 0x80ff40, s->x, s->y, s->z, 150, 12);
                else if (s->kind != SH_BONE) fx_add(FX_PUFF, 3, 4, 200, s->x, s->y, s->z, 0);
                s->kind = 0;
            }
        }
    }
}

/* ---- him ---- */
static void fire(int who)
{
    struct player *p = &W.pl[who];
    const struct gun_is *g = &gun_is[p->gun];
    int32_t ex = p->x, ey = p->y + CM(118), ez = p->z;
    int rx = fcos(p->yaw), rz = -fsin(p->yaw);
    if (g->ammo >= 0 && p->ammo[g->ammo] < g->uses) {           /* nothing left: the best of the rest */
        ev(EV_NONE, p->x, p->z), p->cool = 20;
        static const uint8_t best[] = { A_HAIR, A_BLUNDER, A_NAILS, A_LASER, A_CLAWS };
        for (unsigned i = 0; i < sizeof best; i++) {
            int b = best[i], a = gun_is[b].ammo;
            if ((p->have >> b & 1) && (a < 0 || p->ammo[a] >= gun_is[b].uses) && b != p->gun) { p->next = b, p->swap = 1; break; }
        }
        return;
    }
    if (g->ammo >= 0) p->ammo[g->ammo] -= g->uses;
    p->cool = g->cool, p->kick = g->kick, p->frame = MIN(g->cool, 16);
    switch (p->gun) {
    case A_CLAWS: {
        ev(EV_CLAW, ex, ez);
        bool hit = false;
        for (int i = -1; i <= 1 && !hit; i++) hit = ray(who + 1, ex, ey - CM(25), ez, p->yaw + i * 2400, p->pitch, CM(215), 26, i ? 0 : 0xffffff, CM(12));
        if (hit) ev(EV_HIT, ex, ez);
        else secret_hit(ex + (int32_t)((int64_t)fsin(p->yaw) * CM(150) >> 14), ey - CM(40), ez + (int32_t)((int64_t)fcos(p->yaw) * CM(150) >> 14), 900);
        noise(ex, ez, 4 * ONE);
        return;
    }
    case A_NAILS: ev(EV_NAIL, ex, ez), shoot(SH_BONE, who + 1, ex + rx * CM(6) / 16384, ey - CM(14), ez + rz * CM(6) / 16384, p->yaw + wr(500) - 250, p->pitch + 90 + wr(400) - 200, 3600, 11); break;
    case A_BLUNDER: ev(EV_BLUNDER, ex, ez); for (int i = 0; i < 11; i++) ray(who + 1, ex, ey, ez, p->yaw + wr(2600) - 1300, p->pitch + wr(1700) - 850, 40 * ONE, 9, 0xe0b060, CM(4)); break;
    case A_HAIR: { ev(EV_HAIR, ex, ez); struct shot *s = shoot(SH_HAIR, who + 1, ex, ey - CM(10), ez, p->yaw, p->pitch + 500, 2000, 0); if (s) s->life = 240; break; }
    case A_LASER: ev(EV_LASER, ex, ez), ray(who + 1, ex, ey, ez, p->yaw, p->pitch, 60 * ONE, 9, 0xff4030, CM(4)), W.dott = 5; break;
    case A_TAILS: ev(EV_TAILS, ex, ez); for (int i = -4; i <= 4; i++) shoot(SH_SOUL, who + 1, ex, ey - CM(10), ez, p->yaw + i * 2600, p->pitch + 1500 - ABS(i) * 200, 1100, 48); W.shake = MAX(W.shake, 6); break;
    }
    noise(ex, ez, 26 * ONE);
}
static void give_gun(struct player *p, int g, int ammo, int n)
{
    bool had = p->have >> g & 1;
    p->have |= 1 << g, p->ammo[ammo] = MIN(p->ammo[ammo] + n, ammo_most[ammo]), p->grin = 90;
    if (!had && g > p->gun) p->next = g, p->swap = 1;
    ev(EV_GUN, p->x, p->z);
}
static bool take(struct player *p, int kind)
{
    static const char *const keys[3] = { "The fish tag. It opens blue doors.", "The mouse tag. It opens yellow doors.", "The bird tag. It opens red doors." };
#define AMMO(a, n) do { if (p->ammo[a] >= ammo_most[a]) return false; p->ammo[a] = MIN(p->ammo[a] + (n), ammo_most[a]), ev(EV_AMMO, p->x, p->z); } while (0)
    switch (kind) {
    case T_MILK: if (p->hp >= 100) return false; p->hp = MIN(p->hp + 12, 100), ev(EV_PICK, p->x, p->z); break;
    case T_SARDINE: if (p->hp >= 100) return false; p->hp = MIN(p->hp + 30, 100), ev(EV_PICK, p->x, p->z); break;
    case T_TREAT: p->hp = MIN(p->hp + 2, 199), ev(EV_PICK, p->x, p->z); break;
    case T_COLLAR: if (p->armour >= 100) return false; p->armour = 100, p->coat = MAX(p->coat, 1), ev(EV_AMMO, p->x, p->z), say_("A spiked collar. Very smart."); break;
    case T_CONE: if (p->armour >= 200) return false; p->armour = 200, p->coat = 2, ev(EV_AMMO, p->x, p->z), say_("The Cone. Undignified, but nothing gets past it."); break;
    case T_BONES: AMMO(AM_BONES, 12); break;
    case T_BONEBOX: AMMO(AM_BONES, 50); say_("A box of fishbones"); break;
    case T_HAIR: AMMO(AM_HAIR, 2); break;
    case T_HAIRBOX: AMMO(AM_HAIR, 8); say_("Hairballs. Best not to ask."); break;
    case T_CELL: AMMO(AM_CELLS, 25); break;
    case T_CELLBOX: AMMO(AM_CELLS, 90); say_("Batteries for the pointer"); break;
    case T_SOUL: AMMO(AM_SOULS, 3); break;
    case T_NAILGUN: give_gun(p, A_NAILS, AM_BONES, 30), say_("The Fishbone Nailgun! Today's Tom purrior."); break;
    case T_BLUNDER: give_gun(p, A_BLUNDER, AM_BONES, 24), say_("The Tin Can Blunderbuss!"); break;
    case T_HAIRGUN: give_gun(p, A_HAIR, AM_HAIR, 6), say_("The Hairball Launcher!"); break;
    case T_LASER: give_gun(p, A_LASER, AM_CELLS, 80), say_("The Laser Pointer! Now they can chase it."); break;
    case T_TAILS: give_gun(p, A_TAILS, AM_SOULS, 4), say_("The Nine Tails!"); break;
    case T_KEYFISH: case T_KEYMOUSE: case T_KEYBIRD: for (int i = 0; i < 2; i++) W.pl[i].keys |= 1 << (kind - T_KEYFISH); ev(EV_KEY, p->x, p->z), say_(keys[kind - T_KEYFISH]); break;
    case T_CATNIP: p->nip = 60 * 20, p->hp = MAX(p->hp, 100), ev(EV_NIP, p->x, p->z), say_("CATNIP!"); break;
    case T_NINTH: W.lives++, p->hp = MIN(p->hp + 100, 199), ev(EV_LIFE, p->x, p->z), say_("Another life!"); break;
    default: return false;
    }
    p->gold = 10;
    return true;
}
/* A meow, and they all turn round: those who are asleep come, and those who aren't lose the thread for a moment. */
static void taunt(const struct player *p)
{
    noise(p->x, p->z, 30 * ONE);
    for (int i = 0; i < W.nfoe; i++) {
        struct foe *f = &W.foe[i];
        if (f->kind && f->kind < T_VET && (f->state == F_COMING || f->state == F_HITTING) && ABS(f->x - p->x) < 9 * ONE && ABS(f->z - p->z) < 9 * ONE && ABS(f->y - p->y) < 3 * ONE)
            f->state = F_HURT, f->t = -40, f->cool = MAX(f->cool, 40), fx_add(FX_STAR, 4, 10, 300, f->x, f->y + CM(foe_is[f->kind - T_MOUSE].h) + 600, f->z, 4);
    }
}
static void player_start(struct player *p, bool fresh)  /* fresh: with nothing but his claws */
{
    const struct place *q = W.p;
    int32_t x = q->sx * 16, y = q->sy * 16, z = q->sz * 16;
    if (p == &W.pl[1]) x += fcos(q->sturn * 256) * ONE / 16384, z -= fsin(q->sturn * 256) * ONE / 16384;
    if (fresh) *p = (struct player){ .in = p->in, .hp = 100, .have = 1 << A_CLAWS };
    p->x = x, p->y = y, p->z = z, p->yaw = q->sturn * 256, p->pitch = 0, p->vx = p->vy = p->vz = 0, p->up = 0, p->dead = 0, p->nip = p->red = p->cool = p->swap = p->kick = p->meow = 0, p->next = p->gun;
    p->hp = MAX(p->hp, 100), p->ouch = 0;
}
static void player_step(int who, const struct input *in)
{
    struct player *p = &W.pl[who];
    int32_t r = CM(32), h = CM(150);
    if (!p->in) return;
    p->red -= p->red > 0, p->gold -= p->gold > 0, p->ouch -= p->ouch > 0, p->grin -= p->grin > 0, p->nip -= p->nip > 0, p->meow -= p->meow > 0, p->step += p->step < 0;
    p->up -= p->up / 6 + (p->up > 0) - (p->up < 0);
    int keys = in->keys, tap = keys & ~p->was, on;
    p->was = keys;
    if (p->dead) {
        p->dead++;
        p->vy -= 11, p->y = MAX(p->y + p->vy, floor_under(p->x, p->y, p->z, CM(20), &on));
        return;
    }
    p->yaw = (p->yaw + in->turn) & 65535, p->pitch = MIN(MAX(p->pitch + in->look, -14000), 14000);
    /* going */
    int fast = (keys & IN_RUN ? 128 : 78) + (p->nip ? 26 : 0), go = in->go, side = in->side;
    if (p->step < 0) fast /= 2;
    if (go && side) go = go * 181 / 256, side = side * 181 / 256;
    int64_t wx = ((int64_t)fsin(p->yaw) * go + (int64_t)fcos(p->yaw) * side) * fast * 4 >> 22, wz = ((int64_t)fcos(p->yaw) * go - (int64_t)fsin(p->yaw) * side) * fast * 4 >> 22;
    int grip = p->air ? 26 : 5;
    p->vx += (int32_t)((wx - p->vx) / grip), p->vz += (int32_t)((wz - p->vz) / grip);
    int32_t oy = p->y, wasx = p->x, wasz = p->z;
    walk(&p->x, &p->y, &p->z, r, h, p->vx, p->vz, true);
    p->climb = 0;
    if (in->go > 60) {                                          /* rope is for climbing */
        int32_t fx = p->x + (int32_t)((int64_t)fsin(p->yaw) * CM(60) >> 14), fz = p->z + (int32_t)((int64_t)fcos(p->yaw) * CM(60) >> 14);
        if (W.p->floors[V_MAT(vox_at(fx >> 12, (p->y + CM(20)) >> 11, fz >> 12))] == 4 && ABS(p->x - wasx) + ABS(p->z - wasz) < 60) {
            p->climb = 1, p->air = 1, p->jumps = 0, p->vy = 0;
            if (!blocked(p->x, p->y + 150, p->z, r, h)) p->y += 150, oy = p->y; 
            if (W.time % 14 == 0) ev(EV_CLIMB, p->x, p->z), spray(2, 0xc8a468, fx, p->y + ONE, fz, 50, 7);
        }
    }
    if (p->y != oy) p->up = MAX(MIN(p->up + oy - p->y, ONE), -ONE), p->vy = 0;
    int32_t floor = floor_under(p->x, p->y, p->z, r, &on);
    if (!p->climb && !p->air && p->vy <= 0 && p->y - floor <= 2100 && p->y > floor) p->up = MIN(p->up + p->y - floor, ONE), p->y = floor;        /* down a step */
    if ((tap & IN_JUMP) && (!p->air || p->jumps < 2)) p->vy = p->air ? 250 : 285, p->jumps = p->air ? 2 : 1, p->air = 1, ev(EV_JUMP, p->x, p->z);
    if (p->climb) {
    } else if (p->vy > 0 || p->y > floor) {
        p->vy -= 13, p->vy = MAX(p->vy, -900);
        if (p->vy > 0) { if (blocked(p->x, p->y + p->vy, p->z, r, h)) p->vy = 0; else p->y += p->vy; }
        else if (p->y + p->vy <= floor) {
            if (p->vy < -260) ev(EV_LAND, p->x, p->z), p->up = MIN(-p->vy * 2, CM(35));         /* cats land on their feet */
            p->y = floor, p->vy = 0, p->air = 0, p->jumps = 0;
        } else p->y += p->vy;
        if (p->y > floor + 200 && !p->air) p->air = 1, p->jumps = 1;
    } else {
        p->y = floor, p->vy = 0, p->air = 0, p->jumps = 0;
    }
    int q = fsqrt((int64_t)p->vx * p->vx + (int64_t)p->vz * p->vz);
    if (!p->air) p->bob = (p->bob + q * 5) & 65535;
    /* what he stands in */
    int cx = p->x >> 12, cy = (p->y - 100) >> 11, cz = p->z >> 12;
    unsigned under = V_MAT(vox_at(cx, cy, cz));
    if (p->y <= floor + 100 && on < 0 && W.time % 30 == 0) {
        if (W.p->floors[under] == 1) player_hurt(p, 14, p->x, p->z), ev(EV_SPLASH, p->x, p->z);
        if (W.p->floors[under] == 2) player_hurt(p, 6, p->x, p->z), ev(EV_SPLASH, p->x, p->z);
    }
    /* what he does */
    if (in->pick && (p->have >> (in->pick - 1) & 1) && in->pick - 1 != p->gun) p->next = in->pick - 1, p->swap = MAX(p->swap, 1);
    for (int d = -1; d <= 1; d += 2)
        if (tap & (d > 0 ? IN_NEXT : IN_PREV))
            for (int i = 1; i < WEAPONS; i++) {
                int g = (p->next + d * i + WEAPONS * 2) % WEAPONS;
                if (p->have >> g & 1) { p->next = g, p->swap = MAX(p->swap, 1); break; }
            }
    if (p->swap) {
        if (++p->swap == 10) p->gun = p->next;
        if (p->swap >= 20) p->swap = 0;
    }
    p->cool -= p->cool > 0, p->frame -= p->frame > 0, p->kick -= p->kick / 5 + (p->kick > 0);
    if ((keys & IN_FIRE) && !p->cool && !p->swap) fire(who);
    if ((tap & IN_MEOW) && !p->meow) p->meow = 260, ev(EV_MEOW, p->x, p->z), taunt(p);
    if (tap & IN_USE) secret_hit(p->x + (int32_t)((int64_t)fsin(p->yaw) * ONE >> 14), p->y + ONE, p->z + (int32_t)((int64_t)fcos(p->yaw) * ONE >> 14), ONE);
    /* what he finds */
    for (int i = 0; i < W.nitem; i++) {
        struct item *t = &W.item[i];
        if (t->gone || t->kind >= T_BOX || ABS(t->x - p->x) > CM(75) || ABS(t->z - p->z) > CM(75) || t->y > p->y + CM(150) || t->y < p->y - CM(80)) continue;
        if (take(p, t->kind)) t->gone = 1, W.got++;
    }
    for (int i = 0; i < W.p->ntrigger; i++) {
        const struct trigger *t = &W.p->trigger[i];
        int32_t x = p->x >> 4, y = p->y >> 4, z = p->z >> 4;
        if (W.did[i] || x < t->x0 || x >= t->x1 || z < t->z0 || z >= t->z1 || y < t->y0 || y >= t->y1) continue;
        W.did[i] = true;
        if (t->what == TR_SECRET) W.found++, ev(EV_SECRET, p->x, p->z), say_("A secret place!");
        if (t->what == TR_WORDS) say_(W.p->words + t->say);
        if (t->what == TR_EXIT) W.done = 1, W.next = t->tag, ev(EV_EXIT, p->x, p->z);
        if (t->what == TR_WAKE) W.woken[t->tag] = true;
    }
}

/* ---- them ---- */
static bool foe_sees(const struct foe *f, const struct player *p)
{
    int32_t eye = f->y + CM(foe_is[f->kind - T_MOUSE].h) * 3 / 4;
    return trace(f->x, eye, f->z, p->x, p->y + CM(110), p->z) == 65536;
}
static void foe_throw(struct foe *f, const struct player *p, int kind, int fast, int hurt, int off, int up)
{
    const struct foe_is *k = &foe_is[f->kind - T_MOUSE];
    int32_t y = f->y + CM(k->h) * 2 / 3;
    int64_t dx = p->x - f->x, dz = p->z - f->z;
    int d = fsqrt(dx * dx + dz * dz), yaw = fatan(dx, dz) + off, pitch = fatan(p->y + CM(80) - y, MAX(d, 1)) + up;
    shoot(kind, 0, f->x + (int32_t)((int64_t)fsin(yaw) * CM(k->r) >> 14), y, f->z + (int32_t)((int64_t)fcos(yaw) * CM(k->r) >> 14), yaw, pitch, fast * (W.skill == 3 ? 130 : W.skill == 0 ? 75 : 100) / 100, hurt);
}
static void foe_step(int i)
{
    struct foe *f = &W.foe[i];
    if (!f->kind || f->state == F_GONE) return;
    const struct foe_is *k = &foe_is[f->kind - T_MOUSE];
    int32_t r = CM(k->r), h = CM(k->h);
    int on;
    f->t++;
    if (f->state == F_WAITING) {
        if (W.woken[f->tag] && f->t > 1) {
            f->state = F_COMING, f->t = 0, f->cool = 50 + wr(60);
            fx_add(FX_PUFF, 4, 6, 500, f->x, f->y + ONE / 2, f->z, 0), spray(20, 0xff6020, f->x, f->y + ONE / 2, f->z, 200, 12), ev(EV_WAKE + f->kind - T_MOUSE, f->x, f->z);
        }
        return;
    }
    /* being pushed, and falling */
    if (f->vx || f->vz) {
        walk(&f->x, &f->y, &f->z, r, h, f->vx, f->vz, false);
        f->vx = f->vx * 220 / 256, f->vz = f->vz * 220 / 256;
        if (ABS(f->vx) < 6) f->vx = 0;
        if (ABS(f->vz) < 6) f->vz = 0;
    }
    if (!k->flies || f->state == F_DYING) {
        int32_t fl = floor_under(f->x, f->y, f->z, r, &on);
        if (f->vy > 0) { if (!blocked(f->x, f->y + f->vy, f->z, r, h)) f->y += f->vy; f->vy -= 13; }
        else if (f->y > fl) f->vy = MAX(f->vy - 13, -700), f->y = MAX(f->y + f->vy, fl);
        else f->vy = 0, f->y = fl;
    }
    if (f->state == F_DYING) {
        if (f->t == 32) f->state = F_GONE;
        return;
    }
    struct player *p = &W.pl[f->foe];
    if (!p->in || p->dead) {
        f->foe ^= 1, p = &W.pl[f->foe];
        if (!p->in || p->dead) { if (f->state != F_ASLEEP) f->state = F_COMING; f->t = 0; return; }
    }
    int64_t dx = p->x - f->x, dz = p->z - f->z;
    int d = fsqrt(dx * dx + dz * dz), to = fatan(dx, dz);
    int32_t high = ABS(p->y - f->y);
    if (f->state == F_ASLEEP) {
        if ((f->t + i * 5) % 12 == 0 && d < 30 * ONE && (ABS(turn_to(f->yaw, to)) < 17000 || d < 3 * ONE) && foe_sees(f, p)) wake(f);
        if (W.pl[0].in && W.pl[1].in && f->t % 24 == 0) f->foe ^= 1;
        return;
    }
    if (f->state == F_HURT) {
        if (f->t > 14) f->state = F_COMING, f->t = 0;
        return;
    }
    f->yaw = (f->yaw + MIN(MAX(turn_to(f->yaw, to), -1500), 1500)) & 65535;
    f->cool -= f->cool > 0;
    int fast = W.skill == 3 ? 125 : W.skill == 0 ? 80 : 100, kind = f->kind;
    if (f->state == F_HITTING) {
        int at = kind == T_CUCUMBER ? 26 : 22;
        if (kind == T_VACUUM && d < 9 * ONE && !p->dead) {              /* he is pulled in */
            int64_t pull = 58;
            if (d) p->vx -= (int32_t)(dx * pull / d / 4), p->vz -= (int32_t)(dz * pull / d / 4);
            if (f->t % 5 == 0) spray(2, 0xb0a8b8, p->x, p->y + ONE / 2, p->z, 120, 8);
        }
        if (kind == T_HOUND && f->t < at + 6 && d > r) walk(&f->x, &f->y, &f->z, r, h, (int32_t)((int64_t)fsin(f->yaw) * 520 >> 14), (int32_t)((int64_t)fcos(f->yaw) * 520 >> 14), true);
        if (f->t == at) {
            bool sees = foe_sees(f, p);
            if (kind == T_CUCUMBER) { f->hp = 0, f->state = F_DYING, f->t = 0, W.gone++, ev(EV_GONE + kind - T_MOUSE, f->x, f->z), boom(f->x, f->y + ONE / 2, f->z, 90, CM(300), 0); return; }
            if (k->bite && d < CM(k->reach + 60) && high < CM(200) && sees) player_hurt(p, k->bite, f->x, f->z), p->vx += (int32_t)(d ? dx * 120 / d : 0), p->vz += (int32_t)(d ? dz * 120 / d : 0);
            else if (kind == T_POSTMAN) foe_throw(f, p, SH_LETTER, 1000, 10, 0, 0), ev(EV_LETTER, f->x, f->z);
            else if (kind == T_PIGEON) for (int s = -1; s <= 1; s++) foe_throw(f, p, SH_FEATHER, 1300, 5, s * 1100, 0), ev(EV_LETTER, f->x, f->z);
            else if (kind == T_GROOMER) for (int s = -1; s <= 1; s++) foe_throw(f, p, SH_FIRE, 1150, 13, s * 1700, 0), ev(EV_FIRE, f->x, f->z);
            else if (kind == T_VET) { if (wr(3)) for (int s = -2; s <= 2; s++) foe_throw(f, p, SH_GOO, 1300, 12, s * 1500, 700), ev(EV_GOO, f->x, f->z); else foe_throw(f, p, SH_CONE, 1500, 16, 0, 0), ev(EV_LETTER, f->x, f->z); }
            else if (kind == T_MAGPIE) { for (int s = -3; s <= 3; s++) foe_throw(f, p, SH_FEATHER, 1700, 9, s * 1000, (s & 1) * 500); ev(EV_LETTER, f->x, f->z); }
            else if (kind == T_CERBERUS) { int n = f->hp < 900 ? 4 : 3; for (int s = -n; s <= n; s++) foe_throw(f, p, SH_FIRE, 1400, 15, s * 1500, 0); ev(EV_FIRE, f->x, f->z), W.shake = MAX(W.shake, 8); }
        }
        if (f->t >= (kind == T_VACUUM ? 80 : at + 14)) f->state = F_COMING, f->t = 0, f->cool = k->cool * (60 + wr(80)) / fast;
        return;
    }
    /* coming */
    bool near = d < CM(k->reach) && high < CM(200);
    if (!f->cool && (f->t + i) % 4 == 0) {
        bool thrower = kind == T_POSTMAN || kind == T_PIGEON || kind >= T_GROOMER, far = thrower && d < 32 * ONE;
        if (kind == T_HOUND && d < 5 * ONE && high < ONE) near = true;
        if (kind == T_VACUUM && d < 8 * ONE && high < 2 * ONE) near = true;
        if ((near || far) && foe_sees(f, p)) {
            f->state = F_HITTING, f->t = 0;
            if (kind == T_CUCUMBER) ev(EV_FUSE, f->x, f->z);
            if (kind == T_VACUUM) ev(EV_SUCK, f->x, f->z);
            if (kind == T_VET && f->hp < 700 && wr(3) == 0) for (int n = 0; n < W.nfoe; n++) if (W.foe[n].state == F_GONE && W.foe[n].kind == T_MOUSE) { W.foe[n].x = f->x, W.foe[n].y = f->y, W.foe[n].z = f->z, W.foe[n].hp = 20, W.foe[n].state = F_COMING, W.foe[n].t = 0, W.gone--; break; }
            return;
        }
    }
    if (d < r + CM(50) && high < h) return;
    int v = CM(k->speed) / 60 * fast / 100, way = to;
    if (f->wayt > 0) f->wayt--, way += f->way;
    else if ((kind == T_PIGEON || kind == T_POSTMAN || kind >= T_GROOMER) && f->t % 90 == 0) f->way = (wr(3) - 1) * 13000, f->wayt = 30 + wr(40);
    int32_t mx = (int32_t)((int64_t)fsin(way) * v >> 14), mz = (int32_t)((int64_t)fcos(way) * v >> 14), ox = f->x, oz = f->z;
    if (!k->flies) {                                            /* they look before they leap: not into the lava, not off a height */
        int32_t ax = f->x + mx * 12, az = f->z + mz * 12, fl = floor_under(ax, f->y + 2060, az, 40, &on);
        unsigned u = V_MAT(vox_at(ax >> 12, (fl - 100) >> 11, az >> 12));
        if (f->y - fl > (kind == T_HOUND || kind == T_MOUSE || kind == T_CUCUMBER ? CM(420) : CM(120)) || (on < 0 && W.p->floors[u] == 1)) mx = mz = 0;
    }
    /* not through one another */
    for (int j = 0; j < W.nfoe; j++) {
        const struct foe *o = &W.foe[j];
        if (j == i || !o->kind || o->state >= F_DYING || o->state == F_WAITING) continue;
        int32_t rr = r + CM(foe_is[o->kind - T_MOUSE].r), ex = f->x - o->x, ez = f->z - o->z;
        if (ABS(ex) < rr && ABS(ez) < rr && ABS(f->y - o->y) < h) mx += ex > 0 ? 12 : -12, mz += ez > 0 ? 12 : -12;
    }
    walk(&f->x, &f->y, &f->z, r, h, mx, mz, !k->flies);
    if (ABS(f->x - ox) + ABS(f->z - oz) < v / 3 && f->wayt <= 0) f->way = wr(2) ? 11000 + wr(9000) : -11000 - wr(9000), f->wayt = 20 + wr(50);   /* stuck: round it */
    if (k->flies) {
        int32_t want = p->y + (kind == T_MAGPIE ? (W.time / 200 % 3 == 2 ? CM(40) : CM(420)) : CM(190)) + fsin(W.time * 500 + i * 9000) * CM(40) / 16384, go = MIN(MAX(want - f->y, -90), 90);
        if (!blocked(f->x, f->y + go, f->z, r, h)) f->y += go;
    } else if (kind == T_MOUSE && d < 4 * ONE && d > 2 * ONE && !f->vy && wr(40) == 0) f->vy = 200;
}

/* ---- doors, lifts ---- */
static void movers_step(void)
{
    for (int i = 0; i < W.p->nmover; i++) {
        const struct mover *m = &W.p->mover[i];
        struct mv_ *v = &W.mv[i];
        int32_t b[6], most = m->travel * 16, fast = m->speed * 16;
        if (m->kind == MV_STILL) continue;
        mover_box(i, b);
        bool in = false, someone = false;
        int32_t far = m->kind == MV_DOOR ? CM(190) : 0;
        for (int k = 0; k < 2; k++) {
            const struct player *p = &W.pl[k];
            if (!p->in || p->dead) continue;
            bool by = p->x > b[0] - far && p->x < b[3] + far && p->z > b[2] - far && p->z < b[5] + far;
            if (m->kind == MV_LIFT) by = by && p->y >= b[4] - 100 && p->y < b[4] + 300;
            else by = by && p->y > m->y0 * 16 - ONE && p->y < m->y1 * 16 + ONE;
            if (!by) continue;
            someone = true;
            if (m->kind == MV_DOOR && m->key && !(p->keys >> (m->key - 1) & 1)) {
                if (!v->t && !v->state) say_(m->key == 1 ? "It wants a fish tag" : m->key == 2 ? "It wants a mouse tag" : "It wants a bird tag"), ev(EV_LOCKED, p->x, p->z), v->t = 150;
            } else in = true;
        }
        if (m->kind == MV_DOOR && m->tag) {                     /* until they have all gone */
            in = W.woken[m->tag] || !W.p->arena;
            for (int k = 0; k < W.nfoe && in; k++) in = W.foe[k].tag != m->tag || W.foe[k].state >= F_DYING;
        }
        if (m->kind == MV_DOOR && !in && !v->state)             /* they can open them too, once they are after him */
            for (int k = 0; k < W.nfoe && !in && !m->key && !m->tag; k++) {
                const struct foe *f = &W.foe[k];
                in = f->kind && f->state >= F_COMING && f->state < F_DYING && f->x > b[0] - ONE && f->x < b[3] + ONE && f->z > b[2] - ONE && f->z < b[5] + ONE && ABS(f->y - m->y0 * 16) < ONE;
            }
        v->t -= v->t > 0;
        switch (v->state) {
        case 0:
            if (m->kind == MV_CRUSHER ? !v->t : in && m->kind != MV_SECRET) v->state = 1, ev(m->kind == MV_LIFT ? EV_LIFT : EV_DOOR, (b[0] + b[3]) / 2, (b[2] + b[5]) / 2);
            break;
        case 1: {
            int32_t was = v->dy;
            v->dy = MIN(v->dy + fast, most);
            if (m->kind == MV_LIFT) {                           /* whoever stands on it goes up with it */
                for (int k = 0; k < 2; k++) { struct player *p = &W.pl[k]; if (p->in && p->x + CM(30) > b[0] && p->x - CM(30) < b[3] && p->z + CM(30) > b[2] && p->z - CM(30) < b[5] && p->y >= b[4] - 200 && p->y < b[4] + 400 && p->vy <= 0) p->y = b[4] + v->dy - was; }
                for (int k = 0; k < W.nfoe; k++) { struct foe *f = &W.foe[k]; if (f->kind && f->x > b[0] && f->x < b[3] && f->z > b[2] && f->z < b[5] && f->y >= b[4] - 200 && f->y < b[4] + 400) f->y = b[4] + v->dy - was; }
            }
            if (v->dy == most) v->state = 2, v->t = m->wait;
            break;
        }
        case 2:
            if (m->kind == MV_SECRET || m->tag) break;
            if (someone && m->kind != MV_CRUSHER) v->t = MAX(v->t, 60);
            if (!v->t) v->state = 3;
            break;
        case 3: {
            int32_t was = v->dy;
            v->dy = MAX(v->dy - fast, 0);
            bool stop = false;
            for (int k = 0; k < 2; k++) {
                struct player *p = &W.pl[k];
                if (!p->in || p->x + CM(32) <= b[0] || p->x - CM(32) >= b[3] || p->z + CM(32) <= b[2] || p->z - CM(32) >= b[5]) continue;
                if (m->kind == MV_LIFT && p->y >= b[4] - 200 && p->y < b[4] + 400 && p->vy <= 0) p->y = b[4] + v->dy - was;
                else if (p->y < b[1] + v->dy - was + 10 && p->y + CM(150) > b[1] + v->dy - was) stop = true, m->kind == MV_CRUSHER ? player_hurt(p, 10, p->x, p->z) : (void)0;
            }
            for (int k = 0; k < W.nfoe && !stop; k++) {
                struct foe *f = &W.foe[k];
                if (!f->kind || f->state == F_GONE || f->state == F_WAITING) continue;
                int32_t q = CM(foe_is[f->kind - T_MOUSE].r);
                stop = f->x + q > b[0] && f->x - q < b[3] && f->z + q > b[2] && f->z - q < b[5] && f->y < b[4] && f->y + CM(foe_is[f->kind - T_MOUSE].h) > b[1] + v->dy - was;
            }
            if (stop) v->dy = was, v->state = m->kind == MV_CRUSHER ? 3 : 1;
            else if (!v->dy) v->state = 0, v->t = m->kind == MV_CRUSHER ? m->wait / 3 : 0;
            break;
        }
        }
    }
}

/* ---- all of it ---- */
static void world_enter(const struct place *p, int skill, int players, bool fresh)
{
    struct player was[2] = { W.pl[0], W.pl[1] };
    int lives = W.lives;
    memset(&W, 0, sizeof W);
    W.p = p, W.skill = skill, W.lives = lives;
    for (int i = 0; i < 2; i++) W.pl[i] = was[i], W.pl[i].in = i < players, W.pl[i].keys = 0, W.pl[i].fish = 0, player_start(&W.pl[i], fresh);
    for (int i = 0; i < p->nthing; i++) {
        const struct thing *t = &p->thing[i];
        int32_t x = t->x * 16, y = t->y * 16, z = t->z * 16;
        if (t->skill > skill) continue;
        if (t->kind <= T_LASTFOE) {
            struct foe *f = &W.foe[W.nfoe++];
            *f = (struct foe){ .kind = t->kind, .state = t->tag ? F_WAITING : F_ASLEEP, .tag = t->tag, .x = x, .y = y, .z = z, .yaw = t->turn * 256, .hp = foe_is[t->kind - T_MOUSE].hp * (skill == 0 ? 75 : 100) / 100 };
            if (t->kind >= T_VET) f->hp = f->hp * (players > 1 ? 3 : 2) / 2, W.boss = W.nfoe;
            W.foes++;
        } else {
            W.item[W.nitem++] = (struct item){ .kind = t->kind, .tag = t->tag, .x = x, .y = y, .z = z, .hp = 20, .turn = t->turn * 256 };
            W.picks += t->kind < T_BOX;
        }
    }
    for (int i = 0; i < p->ntrigger; i++) W.secrets += p->trigger[i].what == TR_SECRET;
    for (int i = 0; i < p->nmover; i++) if (p->mover[i].kind == MV_CRUSHER) W.mv[i].t = i * 37 % 90;
}
static void world_step(const struct input in[2])
{
    W.nev = 0, W.time++;
    W.shake -= W.shake > 0, W.sayt -= W.sayt > 0, W.dott -= W.dott > 0;
    if (W.done) { W.done++; for (int i = 0; i < FXS; i++) W.fx[i].t += W.fx[i].t > 0; return; }
    movers_step();
    for (int i = 0; i < 2; i++) player_step(i, &in[i]);
    for (int i = 0; i < W.nfoe; i++) foe_step(i);
    shots_step();
    for (int i = 0; i < W.nitem; i++) {
        struct item *t = &W.item[i];
        if (t->kind == T_BARREL && t->t && !t->gone && --t->t == 0) t->gone = 1, boom(t->x, t->y + ONE / 2, t->z, 100, CM(380), 1);
    }
    for (int i = 0; i < FXS; i++) { struct fx *f = &W.fx[i]; if (f->t) { f->y += f->vy; if (++f->t > f->n * f->each) f->t = 0; } }
    for (int i = 0; i < SPECKS; i++) {
        struct speck *s = &W.speck[i];
        if (!s->left) continue;
        s->left--, s->vy -= 12, s->x += s->vx, s->y += s->vy, s->z += s->vz;
        if ((s->left & 3) == 0 && solid_at(s->x, s->y, s->z)) s->x -= s->vx, s->y -= s->vy, s->z -= s->vz, s->vy = -s->vy / 3, s->vx /= 2, s->vz /= 2;
    }
    if (W.p->arena && W.time > 120) {                           /* wave after wave */
        bool left = false;
        for (int i = 0; i < W.nfoe; i++) left = left || (W.foe[i].kind && W.foe[i].state != F_GONE && W.foe[i].state != F_WAITING);
        if (left) W.wavet = 0;
        else if (++W.wavet == 150) {
            W.wavet = 0, W.wave++;
            int tag = (W.wave - 1) % W.p->arena + 1;
            for (int i = 0; i < W.nfoe; i++) { struct foe *f = &W.foe[i]; if (f->tag == tag) { const struct thing *t = 0; for (int k = 0, n = 0; k < W.p->nthing; k++) if (W.p->thing[k].kind <= T_LASTFOE && W.p->thing[k].skill <= W.skill && n++ == i) t = &W.p->thing[k]; if (t) f->x = t->x * 16, f->y = t->y * 16, f->z = t->z * 16; f->state = F_WAITING, f->t = wr(60) > 30 ? -40 : 0, f->hp = foe_is[f->kind - T_MOUSE].hp * (4 + W.wave / W.p->arena) / 4; } }
            W.woken[tag] = true, W.gone = 0;
            for (int i = 0; i < W.nitem; i++) if (W.item[i].gone && W.item[i].kind < T_NAILGUN) W.item[i].gone = 0;
            ev(EV_WAVE, 0, 0);
        }
    }
}
/* He has died: one life fewer, and there he is again. False: there are none left. */
static bool world_again(int who)
{
    if (W.lives <= 0) return false;
    struct player *p = &W.pl[who];
    int have = p->have, bones = MAX(p->ammo[AM_BONES], 40), keys = p->keys, fish = p->fish;
    p->hp = 100, player_start(p, false);
    p->have = have, p->ammo[AM_BONES] = have > 1 ? bones : 0, p->keys = keys, p->fish = fish;
    fx_add(FX_STAR, 4, 6, 900, p->x, p->y + ONE, p->z, 0);
    return true;
}
