/* VECTOR: Beyond the Grid on a PC: a pretend player finds its own way along
 * every level, out to every shard and back, and past the four that are in the
 * way, with no more than it has been given by then; then anything at all is
 * pressed.   test_vector LEVELS ROUTES [which level, from 1 [file for its keys]] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "apps/vector/world.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static struct level L;
static uint32_t seed = 1;
static int roll(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)MAX(n, 1)); }

/* what was pressed on the way that worked */
static struct in *tape;
static int ntape;
static bool do_step(struct world *w, const struct in *in)
{
    world_step(&L, w, in);
    tape[ntape++] = *in;
    if (w->cells < 4 && !w->down) w->cells = 4;         /* it may be hurt, as long as it gets there: nerves are another matter */
    return !w->down;
}
static struct in to(const struct world *w, int32_t x, int32_t z, int keys)
{
    int64_t dx = x - w->x, dz = z - w->z;
    int d = fsqrt(dx * dx + dz * dz);
    return (struct in){ fatan(dx, dz), d < P / 3 ? 0 : MIN(256, d / 24), keys };
}
static int32_t inside(int32_t v, int32_t lo, int32_t hi) { return lo > hi ? (lo + hi) / 2 : v < lo ? lo : v > hi ? hi : v; }
static long tries;
struct goal { int box, thing; int32_t x, y, z; };       /* one of them */
static struct at off_of(const struct world *w, int box) { return box >= 0 ? box_at(w, &L.box[box], w->time) : (struct at){ 0, 0, 0 }; }
static bool there(const struct world *w, const struct goal *g)
{
    if (g->thing >= 0) return got(w, g->thing);
    if (g->box < 0) return near_to(w->x - g->x, w->y + P - g->y, w->z - g->z, P * 3 / 2);
    const struct box *b = &L.box[g->box];
    if (b->flags & F_BOUNCE) return w->events & E_SPRING && ABS(w->x - b->x) < b->hx + P && ABS(w->z - b->z) < b->hz + P && ABS(w->y - b->top) < P;
    return w->ground && w->on == g->box;
}
/* One way of getting there, made of a little of everything. */
static bool attempt(struct world *w, const struct goal *g, int n)
{
    int from = w->on;
    const struct box *a = &L.box[MAX(from, 0)];
    int32_t hx = P / 3, hz = P / 3, gx = g->x, gz = g->z, gy = g->y;
    if (g->box >= 0) gx = L.box[g->box].x, gz = L.box[g->box].z, gy = L.box[g->box].top, hx = L.box[g->box].hx - P, hz = L.box[g->box].hz - P;
    if (g->thing >= 0) gx = L.thing[g->thing].x, gz = L.thing[g->thing].z, gy = L.thing[g->thing].y - P;
    gx += n ? roll(2 * MAX(hx, 1)) - MAX(hx, 0) : 0, gz += n ? roll(2 * MAX(hz, 1)) - MAX(hz, 0) : 0;
    int period = MAX(a->period, g->box >= 0 ? L.box[g->box].period : 0);
    int has = w->skills;
    int second = has & A_DOUBLE && n % 3 ? 14 + roll(45) : 0, dash = has & A_DASH && n % 5 >= 3 ? 8 + roll(70) : 0, spin = n % 4 == 3 ? roll(60) : 0;
    bool pound = has & A_POUND && from >= 0 && a->flags & (F_CRACK | F_BREAK) && g->box >= 0 && L.box[g->box].top < a->bot;
    int hold = n % 7 == 6 ? 4 + roll(20) : 60, delay = roll(3) ? 0 : roll(24);
    if (from >= 0) {                            /* to the place to go from, and wait for the time */
        struct at m0 = off_of(w, from);
        int32_t ax, az;
        bool any = n >= 300 && roll(3);
        ax = inside(any ? a->x + m0.x + roll(2 * a->hx) - a->hx : gx, a->x + m0.x - a->hx + P / 2, a->x + m0.x + a->hx - P / 2);
        az = inside(any ? a->z + m0.z + roll(2 * a->hz) - a->hz : gz, a->z + m0.z - a->hz + P / 2, a->z + m0.z + a->hz - P / 2);
        if (a->flags & F_ROUND && !any) {
            int d = fsqrt(dist2(gx - a->x - m0.x, 0, gz - a->z - m0.z));
            if (d > a->hx - P / 2) ax = a->x + m0.x + (int32_t)((int64_t)(gx - a->x - m0.x) * (a->hx - P / 2) / d), az = a->z + m0.z + (int32_t)((int64_t)(gz - a->z - m0.z) * (a->hx - P / 2) / d);
        }
        if (pound) ax = a->x, az = a->z;
        int walk = fsqrt(dist2(ax - w->x, 0, az - w->z)) / 640;
        int wait = a->flags & F_CRUMB ? roll(26) : a->flags & F_CONV ? roll(walk + 60) : walk + 8 + (period ? roll(period) : 0) + (n > 30 ? roll(260) : 0);
        for (int i = 0; i < wait; i++) {
            struct at m = off_of(w, from);
            int32_t tx = ax + m.x - m0.x, tz = az + m.z - m0.z, dx = tx - w->x, dz = tz - w->z;
            struct in in = to(w, tx, tz, 0);
            /* over whatever comes by, and round whatever stands there */
            int d = fsqrt(dist2(dx, 0, dz));
            if (d > P && n % 2) for (int k = 0; k < L.nfoe; k++) if (!w->foe[k].state && near_to(w->foe[k].x - w->x, w->foe[k].y - w->y, w->foe[k].z - w->z, 3 * P)) in.keys = w->was & IN_SPIN ? 0 : IN_SPIN;
            if (n > 12 && n % 3 == 0 && d > 2 * P && i % 70 < 40) in.ang = (in.ang + (n & 64 ? 9000 : -9000)) & 65535;
            if (n > 20 && n % 5 == 0 && i % 50 < 20) in.keys |= IN_JUMP;
            if (!do_step(w, &in)) return false;
            if (there(w, g)) return true;
        }
    }
    bool jump = !w->wet && !(n % 9 == 8);
    int still = 0;
    for (int i = 0; i < (w->wet || g->box < 0 ? 700 : 260); i++) {
        struct at m = off_of(w, g->box);
        struct in in = to(w, gx + m.x, gz + m.z, 0);
        if (pound) {
            in = (struct in){ 0, 0, i < 14 ? IN_JUMP : i == 20 ? IN_POUND : 0 };
            if (i > 44) pound = false, second = dash = 0, jump = false;
        } else if (w->wet) {                    /* a stroke when it is above; and over a wall if there is one */
            int32_t dx = gx + m.x - w->x, dz = gz + m.z - w->z;
            bool far = !near_to(dx, 0, dz, 3 * P);
            int32_t need = gy + m.y + (g->box >= 0 ? (far || w->y < gy + m.y ? 5 * P / 2 : 0) : 0);
            if (w->y < need) in.keys = IN_JUMP;
            if (g->box >= 0 && w->y < gy + m.y - P / 2 && !far && n % 2) in.go = 0;
            if (n % 4 == 3 && i % 90 < 30) in.ang = (in.ang + (n & 8 ? 12000 : -12000)) & 65535;
        } else {
            int k = i - delay;
            bool air = jump && from >= 0 && k >= 0;
            if (air && k < hold) in.keys = IN_JUMP;
            if (from < 0) k = i;                /* thrown up by something */
            if (second && k >= second && k < second + 40) in.keys |= IN_JUMP;
            if (second && k == second - 1) in.keys &= ~IN_JUMP;
            if (dash && k == dash) in.keys |= IN_DASH;
            if (spin && k == spin) in.keys |= IN_SPIN;
            if (g->box < 0 && w->ground && i > 60 && i % 60 < 30) in.keys |= IN_JUMP;
        }
        if (!do_step(w, &in)) return false;
        if (there(w, g)) return true;
        if (w->ground && w->on != from && i > 6) {
            if (w->on == g->box) return true;
            if (g->box >= 0 && L.box[w->on].style == 19 && w->wet) { from = w->on; continue; }  /* the bottom of the sea is on the way to anywhere */
            if (++still > 50) return false;
        }
    }
    return false;
}
static bool go(struct world *w, struct goal g, int limit)
{
    struct world was = *w;
    int t = ntape;
    for (int n = 0; n < limit; n++) {
        tries++;
        *w = was, ntape = t;
        if (there(w, &g) && !(g.box >= 0 && L.box[g.box].flags & F_BOUNCE)) return true;
        if (attempt(w, &g, n) && w->restarts == was.restarts) return true;
    }
    *w = was, ntape = t;
    return false;
}
static bool settle(struct world *w)
{
    struct in in = { 0, 0, 0 };
    for (int i = 0; i < 200 && !(w->ground && w->on >= 0); i++) if (!do_step(w, &in)) return false;
    return w->on >= 0;
}
static bool work(struct world *w, int d)        /* a plate, a node or a glyph */
{
    const struct dev *v = &L.dev[d];
    if (w->lit[d]) return true;
    struct world was = *w;
    int t = ntape;
    for (int n = 0; n < 400; n++) {
        *w = was, ntape = t;
        int32_t r = v->kind == D_PLATE ? P / 2 : v->kind == D_GLYPH ? P : 5 * P / 2, x = v->x + roll(2 * r) - r, z = v->z + roll(2 * r) - r;
        bool ok = true;
        for (int i = 0; i < 420 && ok && !near_to(x - w->x, 0, z - w->z, P * 3 / 4); i++) {
            struct in in = to(w, x, z, w->wet && w->y < v->y + P ? IN_JUMP : 0);
            if (n > 10 && i % 60 < 14) in.keys |= IN_JUMP;
            if (n > 5 && i % 40 == 20) in.keys |= IN_SPIN;
            if (n > 4 && n % 3 == 0 && i % 80 < 40) in.ang = (in.ang + (n & 1 ? 11000 : -11000)) & 65535;
            ok = do_step(w, &in);
        }
        for (int i = 0; i < 90 && ok && !w->lit[d]; i++) {
            struct in in = to(w, x, z, v->kind == D_PLATE ? (i > 10 && i < 24 ? IN_JUMP : i == 34 ? IN_POUND : 0) : i % 60 == 5 ? IN_PULSE : 0);
            ok = do_step(w, &in);
        }
        if (ok && w->lit[d]) return true;
    }
    *w = was, ntape = t;
    return false;
}

static const uint8_t *D, *R;
static uint32_t dlen;
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static bool open_level(int i) { uint32_t at = b32(D + 4 + 8 * i), n = b32(D + 8 + 8 * i); return at + n <= dlen && level_read(&L, D + at, n); }
static uint8_t *load(const char *f, uint32_t *n)
{
    FILE *fp = fopen(f, "rb");
    if (!fp) { perror(f); exit(1); }
    uint8_t *p = malloc(1 << 20);
    *n = (uint32_t)fread(p, 1, 1 << 20, fp);
    fclose(fp);
    return p;
}

/* The four that are in the way. No free cells here. */
static void fight(struct world *w, int level)
{
    int kind = L.foe[L.boss].kind, won = 0, best = 9;
    struct world was = *w;
    int t0 = ntape;
    was.cells = 5;
    static struct in keep[60000];
    int nkeep = 0;
    for (int n = 0; n < 24; n++) {
        *w = was, ntape = t0;
        int t = 0;
        for (; t < 60 * 170 && w->b.state != 99 && !w->restarts; t++) {
            struct boss *b = &w->b;
            const struct foedef *d = &L.foe[L.boss];
            int32_t dx = b->x - w->x, dz = b->z - w->z;
            struct in in = { 0, 0, 0 };
            if (!b->state) in = to(w, d->x, d->z, 0);
            else if (boss_open(kind, b)) {
                in = to(w, b->x, b->z, 0);
                if (near_to(dx, 0, dz, 7 * P / 2) && !(w->was & IN_SPIN)) in.keys = IN_SPIN;
            } else if (kind == C_HARVESTER) {   /* to one side of where it is going */
                if (b->state == H_CHARGE) in.ang = (fatan(b->vx, b->vz) + (((int64_t)b->vx * dz - (int64_t)b->vz * dx) > 0 ? -16384 : 16384)) & 65535, in.go = 256;
                else in = to(w, d->x - (b->x - d->x) * 7 / 10 + roll(100), d->z - (b->z - d->z) * 7 / 10, t % 70 < 20 && b->hits ? IN_JUMP : 0);
            } else if (kind == C_FOREMAN) {
                int a = fatan(w->x - d->x, w->z - d->z) + 11000;
                in = to(w, d->x + (9 * P * fsin(a) >> 14), d->z + (9 * P * fcos(a) >> 14), 0);
            } else if (kind == C_WARDEN) {
                int k = 0;
                while (k < L.ndev && w->lit[k]) k++;
                if (k < L.ndev) {
                    in = to(w, L.dev[k].x * 10 / 9, L.dev[k].z, 0);
                    in = to(w, L.dev[k].x, L.dev[k].z, 0);
                    if (near_to(L.dev[k].x - w->x, 0, L.dev[k].z - w->z, 6 * P) && !w->pulse) in.keys = IN_PULSE;
                }
                if (near_to(dx, 0, dz, 6 * P)) in.keys |= t % 34 < 14 ? IN_JUMP : 0, in.ang = fatan(-dx, -dz), in.go = 256;
            } else {
                int a = fatan(w->x - d->x, w->z - d->z) + 7000;
                in = to(w, d->x + (12 * P * fsin(a) >> 14), d->z + (12 * P * fcos(a) >> 14), 0);
                for (int k = 0; k < MAX_ORB; k++)
                    if (w->orb[k].t && w->orb[k].kind == 2 && near_to(w->orb[k].x - w->x, w->orb[k].y - w->y, w->orb[k].z - w->z, 7 * P)) { in.go = 0; if (!w->pulse) in.keys = IN_PULSE; }
                    else if (w->orb[k].t && w->orb[k].kind == 2) in.go = 0;
            }
            for (int k = 0; k < MAX_RING; k++)
                if (w->ring[k].t) {
                    int away = fsqrt(dist2(w->x - w->ring[k].x, 0, w->z - w->ring[k].z)) - w->ring[k].r;
                    if (away > 0 && away < 560 * 12) in.keys |= IN_JUMP;
                }
            for (int k = 0; k < MAX_ORB; k++)
                if (w->orb[k].t && w->orb[k].kind < 2 && near_to(w->orb[k].x - w->x, w->orb[k].y - w->y - P, w->orb[k].z - w->z, 3 * P) && !(w->was & IN_SPIN)) in.keys |= IN_SPIN;
            if (roll(12) == 0) in.ang = roll(65536);
            world_step(&L, w, &in), tape[ntape++] = in;
        }
        if (w->b.state == 99 && !w->restarts) {
            won++;
            if (nkeep == 0 || 5 - w->cells < best) best = 5 - w->cells, nkeep = ntape - t0, memcpy(keep, tape + t0, (size_t)nkeep * sizeof *tape);
        }
    }
    printf("level %2d: won %d of 24, best hurt %d times, %d s\n", level + 1, won, best, nkeep / 60);
    CHECK(won > 1, "level %d: %d can be beaten", level + 1, kind);
    *w = was, ntape = t0;
    if (won) for (int i = 0; i < nkeep; i++) { struct in in = keep[i]; world_step(&L, w, &in), tape[ntape++] = in; }
}

static void play_level(int i, const uint8_t *p, const char *save)
{
    static struct world at[MAX_PATH * 3], w;
    static int from[MAX_PATH * 3];
    int has = w16(p), nroute = w16(p + 2), shards = 0, dead = 0;
    p += 4;
    world_start(&L, &w, has);
    ntape = 0;
    CHECK(settle(&w) && w.on == L.path[0], "level %d: he starts on box %d", i + 1, w.on);
    int nat = 0;
    static struct in *way;
    static int nway;
    for (int r = 0; r < nroute; r++) {
        int n = w16(p);
        p += 2;
        if (r) {                                /* from the place where it leaves the way */
            int b = w16(p + 2), k = nat - 1;
            while (k >= 0 && from[k] != b) k--;
            CHECK(k >= 0, "level %d, side %d begins on the way", i + 1, r);
            if (k < 0) { p += 8 * n; continue; }
            w = at[k], ntape = 0;
            if (w.on < 0) settle(&w);
        }
        for (int k = r ? 1 : 0; k < n; k++) {
            int kind = w16(p + 8 * k), a = w16(p + 8 * k + 2);
            bool ok = true;
            if (kind == 0 && !(k == 0 && r == 0)) ok = go(&w, (struct goal){ a, -1, 0, 0, 0 }, 3500);
            else if (kind == 1) ok = work(&w, a);
            else if (kind == 2) { ok = got(&w, a) || go(&w, (struct goal){ -1, a, 0, 0, 0 }, 1500); if (ok && w.on < 0) ok = settle(&w); shards += ok && L.thing[a].kind == T_SHARD; }
            else if (kind == 3) ok = go(&w, (struct goal){ -1, -1, len_at(p + 8 * k + 2), len_at(p + 8 * k + 4), len_at(p + 8 * k + 6) }, 600);
            CHECK(ok, "level %d, %s %d, step %d: no way to %s %d (from box %d)", i + 1, r ? "side" : "way", r, k, kind == 0 ? "box" : kind == 1 ? "device" : kind == 2 ? "thing" : "place", a, w.on);
            if (!ok) { dead = !r; break; }
            if (!r) at[nat] = w, from[nat] = kind == 0 ? a : -1, nat++;
            if (r && kind == 0 && k == n - 1) {}
        }
        p += 8 * n;
        if (!r && !dead) {
            if (L.boss >= 0) fight(&w, i);
            int e = -1;
            for (int k = 0; k < L.nthing; k++) if (L.thing[k].kind == T_EXIT) e = k;
            CHECK(e >= 0, "level %d ends", i + 1);
            if (w.on < 0) settle(&w);
            CHECK(go(&w, (struct goal){ -1, e, 0, 0, 0 }, 600) && w.done, "level %d: he gets to the end", i + 1);
            CHECK(w.at >= L.npath - 2, "level %d: the way is counted (%d of %d)", i + 1, w.at, L.npath);
            nway = ntape, way = realloc(way, (size_t)(nway + 1) * sizeof *way), memcpy(way, tape, (size_t)nway * sizeof *way);
        }
        if (dead) break;
    }
    int want = 0;
    for (int k = 0; k < L.nthing; k++) want += L.thing[k].kind == T_SHARD;
    CHECK(shards == want, "level %d: %d shards of %d", i + 1, shards, want);
    printf("level %2d: %d s along the way (par %d), %d shards, %d crystals\n", i + 1, nway / 60, L.par / 60, shards, L.ncrys);
    if (save && !dead) {                        /* the keys, to see it done */
        world_start(&L, &w, has);
        FILE *f = fopen(save, "wb");
        fwrite(way, sizeof *way, (size_t)nway, f);
        fwrite(&(struct in){ has, 0, 0 }, sizeof(struct in), 1, f);        /* and what it could do */
        fclose(f);
    }
}
/* Every crystal can be got at by somebody who stands near it. */
static void crystals(int i, int has)
{
    int left = 0;
    for (int k = 0; k < L.nthing; k++) {
        if (L.thing[k].kind > T_CELL) continue;
        bool ok = false;
        for (int n = 0; n < 14 && !ok; n++) {
            struct world w;
            world_start(&L, &w, has | (n > 8 ? 15 : 0));
            for (int c = 0; c < MAX_CHAN; c++) w.since[c] = 0;
            for (int d = 0; d < L.ndev; d++) w.lit[d] = -1;     /* everything on */
            w.time = (uint32_t)(1 + roll(3000));
            struct in in = { 0, 0, 0 };
            world_step(&L, &w, &in);
            for (int q = 0; q < 200; q++) world_step(&L, &w, &in);
            /* the nearest thing to stand on */
            int best = -1;
            int64_t bd = 0;
            for (int b = 0; b < L.nbox; b++) {
                const struct box *x = &L.box[b];
                if (gone(&L, &w, b) || x->style == 0 || x->flags & (F_HURT | F_CRUSH | F_GATE)) continue;
                struct at m = box_at(&w, x, w.time);
                int32_t dx = MAX(ABS(L.thing[k].x - x->x - m.x) - x->hx, 0), dz = MAX(ABS(L.thing[k].z - x->z - m.z) - x->hz, 0), dy = L.thing[k].y - x->top - m.y;
                if (dy < -2 * P) continue;
                int64_t d = dist2(dx, dy, dz) + (int64_t)roll(n * 100000 + 1) * P;
                if (best < 0 || d < bd) best = b, bd = d;
            }
            if (best < 0) continue;
            struct at m = box_at(&w, &L.box[best], w.time);
            w.down = 0, w.cells = 4, w.x = L.box[best].x + m.x, w.z = L.box[best].z + m.z, w.y = L.box[best].top + m.y + MAX(L.box[best].rise, 0) + P / 8, w.vx = w.vy = w.vz = 0, w.on = -1, w.ground = 0, w.safe = 30000;
            for (int q = 0; q < L.nvol; q++)    /* carried to it, by the sea */
                if (n & 1 && L.vol[q].kind == V_CURRENT && in_vol(&L.vol[q], L.thing[k].x, L.thing[k].y, L.thing[k].z)) w.x = L.thing[k].x - L.vol[q].mx / 2, w.y = L.thing[k].y - L.vol[q].my / 2, w.z = L.thing[k].z - L.vol[q].mz / 2;
            ntape = 0;
            if (!(L.box[best].flags & F_BOUNCE)) for (int q = 0; q < 30 && !w.ground; q++) world_step(&L, &w, &in);
            ok = got(&w, k) || go(&w, (struct goal){ -1, k, 0, 0, 0 }, 40);
        }
        if (!ok) left++, printf("  level %d: thing %d (kind %d) at %d %d %d was not got\n", i + 1, k, L.thing[k].kind, L.thing[k].x / P, L.thing[k].y / P, L.thing[k].z / P);
    }
    CHECK(!left, "level %d: %d things are out of reach", i + 1, left);
}

/* The one that is ridden: everybody who could be on the line at each moment, kept apart by where they are and how they go. */
enum { FEW = 300, TICK = 5, RIDES = 2000000 };
static int bits_of(int v) { int n = 0; while (v) n += v & 1, v >>= 1; return n; }
struct rider { struct world w; int32_t node; int worth; };
static struct { int32_t up; uint8_t key; } *ridden;
static int32_t nridden;
static int ride_from(const struct world *w0, int limit, int32_t until, uint32_t *all, int32_t *end)     /* best worth; end: its last node */
{
    static struct rider now[FEW], next[FEW];
    static uint64_t name[FEW];
    int n = 1, best = -1;
    int32_t far = 0;
    now[0] = (struct rider){ *w0, -1, 0 }, nridden = 0;
    for (int t = 0; n && t < 100 * 60 / TICK; t++) {
        int m = 0;
        for (int i = 0; i < n; i++)
            for (int k = 0; k < 4; k++) {
                struct rider r = now[i];
                struct in in = { 0, 0, (k & 1 ? IN_JUMP : 0) | (k & 2 ? IN_SPIN : 0) };
                bool ok = true;
                for (int q = 0; q < TICK && ok && !r.w.done; q++) world_step(&L, &r.w, &in), ok = !(r.w.events & (E_HURT | E_FALL)) && !r.w.down;
                if (!ok || nridden >= RIDES) continue;
                for (int q = 0; q < (MAX_THING + 31) / 32; q++) all[q] |= r.w.got[q];
                ridden[nridden].up = now[i].node, ridden[nridden].key = (uint8_t)in.keys, r.node = nridden++;
                r.worth = r.w.crys + 40 * bits_of(r.w.shards);
                if (r.w.done || r.w.s >= until) { if (r.worth > best) best = r.worth, *end = r.node; continue; }
                uint64_t id = (uint64_t)(r.w.s >> 12) << 40 ^ (uint64_t)((r.w.y + 400 * P) >> 11) << 16 ^ (uint64_t)((r.w.vy + 4000) >> 8) << 8 ^ (uint64_t)(r.w.spin > 14) << 4 ^ (uint64_t)in.keys << 2 ^ r.w.ground;
                int at = -1, low = 0;
                for (int j = 0; j < m; j++) { if (name[j] == id) { at = j; break; } if (next[j].worth < next[low].worth) low = j; }
                if (at < 0 && m < limit) at = m++;
                else if (at < 0) at = low;
                else if (next[at].worth >= r.worth) continue;
                if (at == low && name[at] != id && at < m - 1 && next[at].worth > r.worth) continue;
                next[at] = r, name[at] = id;
            }
        for (int j = 0; j < m; j++) far = MAX(far, next[j].w.s);
        memcpy(now, next, (size_t)m * sizeof *now), n = m;
    }
    if (best < 0) printf("  nobody got past %d\n", (int)(far / P));
    return best;
}
static void ride(int i, const char *save)
{
    static struct world w;
    uint32_t all[(MAX_THING + 31) / 32] = { 0 }, some[(MAX_THING + 31) / 32] = { 0 };
    int32_t end = -1;
    ridden = malloc(RIDES * sizeof *ridden);
    world_start(&L, &w, 15);
    int best = ride_from(&w, FEW, 1 << 30, all, &end), left = 0, shards = 0, hurt = 0;
    CHECK(best >= 0, "level %d: the end of the line", i + 1);
    for (int k = 0; k < L.nthing; k++) if (L.thing[k].kind <= T_CELL && !(all[k / 32] >> (k % 32) & 1)) left++, printf("  level %d: thing %d (kind %d) at %d %d %d was not got\n", i + 1, k, L.thing[k].kind, L.thing[k].x / P, L.thing[k].y / P, L.thing[k].z / P);
    CHECK(!left, "level %d: %d things are out of reach", i + 1, left);
    if (best < 0) return;
    static uint8_t key[8000];
    int n = 0;
    for (int32_t k = end; k >= 0; k = ridden[k].up) key[n++] = ridden[k].key;
    FILE *f = save ? fopen(save, "wb") : 0;
    world_start(&L, &w, 15);
    int steps = 0;
    for (int k = n - 1; k >= 0; k--)
        for (int q = 0; q < TICK && !w.done; q++, steps++) {
            struct in in = { 0, 0, key[k] };
            world_step(&L, &w, &in), hurt += !!(w.events & (E_HURT | E_FALL));
            if (f) fwrite(&in, sizeof in, 1, f);
        }
    if (f) fwrite(&(struct in){ 15, 0, 0 }, sizeof(struct in), 1, f), fclose(f);
    shards = bits_of(w.shards);
    CHECK(w.done && !hurt && shards == 3, "level %d: the way again: %d, %d records", i + 1, w.done, shards);
    CHECK(w.at >= L.npath - 2, "level %d: the way is counted (%d of %d)", i + 1, w.at, L.npath);
    printf("level %2d: %d s along the line (par %d), %d records, %d crystals of %d\n", i + 1, steps / 60, L.par / 60, shards, w.crys, L.ncrys);
    /* from wherever he is put back, there is a way on, and not by a hair */
    for (int k = 0; k < L.nbox; k++) {
        const struct box *b = &L.box[k];
        if (b->style || !(b->phase & R_SAFE) || b->arg == R_HIGH || b->arg == R_GAP) continue;
        world_start(&L, &w, 15), w.at = 0, w.falls = 1, w.ss = b->my + P, cart_put(&L, &w, w.ss), w.ground = 1, w.vy = 0;
        CHECK(ride_from(&w, 160, w.ss + 60 * P, some, &end) >= 0 || w.ss + 80 * P > L.box[L.path[L.npath - 1]].my, "level %d: put back at %d, there is no way on", i + 1, (int)(b->my / P));
    }
    for (int k = 0; k < L.nbox; k++) {          /* each jump, tried from everywhere */
        const struct box *b = &L.box[k];
        if (b->arg != R_GAP || (k && L.box[k - 1].arg == R_GAP)) continue;
        int32_t to = b->my;
        for (int j = k; L.box[j].arg == R_GAP; j++) to = L.box[j].my + 2 * L.box[j].hz;
        int good = 0;
        for (int d = 0; d < 90; d++) {
            int32_t x, y, z, from = b->my - 22 * P;
            world_start(&L, &w, 15), w.safe = 0;
            const struct box *on = &L.box[way_at(&L, from, &x, &y, &z)];
            if (on->arg == R_GAP) from = b->my - 13 * P, on = &L.box[way_at(&L, from, &x, &y, &z)];
            cart_put(&L, &w, from), w.v = on->arg == R_FAST ? CART_FAST : CART, w.ground = 1, w.vy = 0;
            for (int j = 0; j < L.nfoe; j++) w.foe[j].state = 1;
            for (int t = 0; t < 200 && w.s < to + P && !(w.events & E_FALL); t++) { struct in in = { 0, 0, t >= d && t < d + 40 ? IN_JUMP : 0 }; world_step(&L, &w, &in); }
            int32_t deep = 0;
            way_at(&L, w.s, &x, &deep, &z);
            good += w.s >= to + P && w.y > deep - P;
        }
        printf("  jump at %d, %d long: %d of 90\n", (int)(b->my / P), (int)((to - b->my) / P), good);
        CHECK(good >= 9, "level %d: the jump at %d has to be too good (%d)", i + 1, (int)(b->my / P), good);
    }
    free(ridden);
}

int main(int c, char **v)
{
    uint32_t n;
    D = load(v[1], &dlen), R = load(v[2], &n);
    tape = malloc(sizeof *tape * 4000000);
    int levels = w16(D), only = c > 3 ? atoi(v[3]) : 0;
    CHECK(levels == 21 && w16(R) == levels, "twenty-one levels");
    const uint8_t *p = R + 2;
    for (int i = 0; i < levels; i++) {
        seed = (uint32_t)i + 1;
        CHECK(open_level(i), "level %d opens", i + 1);
        if (L.ride) { if (only == i + 1 || only == -1) ride(i, c > 4 ? v[4] : 0); }
        else if (only == i + 1 || only == -1 - i % 4) play_level(i, p, c > 4 ? v[4] : 0), crystals(i, w16(p) | (i % 5 < 3 ? 15 : 0));
        int nr = w16(p + 2);
        p += 4;
        while (nr--) p += 2 + 8 * w16(p);
    }
    for (int k = 0; k < (only ? 0 : 60); k++) { /* anything at all */
        open_level(k % levels);
        struct world w;
        world_start(&L, &w, k < 20 ? 255 : roll(256));
        struct in in = { 0, 0, 0 };
        for (int t = 0; t < 4000 && !w.done; t++) {
            if (t % 17 == 0) in = (struct in){ roll(65536), roll(3) * 128, roll(32) & roll(32) };
            world_step(&L, &w, &in);
            CHECK(ABS(w.x) < 2000 * P && ABS(w.z) < 2000 * P && w.y > -300 * P && w.y < 400 * P && w.cells <= most_cells(&w) && w.at < L.npath && w.on < L.nbox && w.crys <= L.ncrys, "level %d: he is somewhere (%d %d %d)", k % levels + 1, w.x / P, w.y / P, w.z / P);
        }
    }
    uint8_t *copy = malloc(dlen);
    static struct level M;
    for (int k = 0; k < (only ? 0 : 6000); k++) {               /* and a level that isn't one */
        uint32_t at = b32(D + 4 + 8 * (k % levels)), len = b32(D + 8 + 8 * (k % levels));
        memcpy(copy, D + at, len);
        for (int j = 0; j < 3; j++) copy[roll(k % 2 ? 32 : (int)len)] = (uint8_t)roll(256);
        level_read(&M, copy, (uint32_t)roll((int)len + 1));
        checks++;
    }
    free(copy), free(tape), free((void *)(uintptr_t)D), free((void *)(uintptr_t)R);
    printf("vector: %d checks, %d failed (%ld ways tried)\n", checks, bad, tries);
    return bad != 0;
}
