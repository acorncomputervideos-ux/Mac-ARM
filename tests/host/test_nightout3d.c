/* Edwin's Night Out 3D on a PC: a pretend player finds its own way along
 * every level, out to every bell and back, and to every fish; then anything
 * at all is pressed. With a directory, writes pictures too. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
enum { FL_MAXW = 1024, FL_MAXH = 768 };
#include "apps/nightout3d/world.h"
#include "apps/nightout3d/scene.h"
static bool fl_chip_draw(void) { return false; }

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static struct level L;
static uint32_t seed = 1;
static int roll(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); }

struct plan { int32_t ax, az, bx, bz; int wait, jump, hold, pounce, max; bool go_first; };
static struct in to(const struct world *w, int32_t x, int32_t z, int keys)
{
    int64_t dx = x - w->x, dz = z - w->z;
    int d = fsqrt(dx * dx + dz * dz);
    return (struct in){ fatan(dx, dz), d < P / 3 ? 0 : MIN(256, d / 24), keys };
}
/* Tries one way of getting to box `t` (or thing `item`). */
static bool attempt(struct world *w, const struct plan *p, int t, int item)
{
    int from = w->on;
    struct at m0 = box_at(&L.box[from], w->time);
    for (int i = 0; i < p->wait; i++) {
        struct at m = box_at(&L.box[from], w->time);
        struct in in = to(w, p->ax + m.x - m0.x, p->az + m.z - m0.z, 0);
        world_step(&L, w, &in);
        w->lives = LIVES; if (w->down) return false;
    }
    for (int i = 0; i < p->max; i++) {
        struct at m = t >= 0 ? box_at(&L.box[t], w->time) : (struct at){ 0, 0, 0 };
        bool air = i >= p->jump && i < p->jump + p->hold;
        struct in in = to(w, p->bx + m.x, p->bz + m.z, (air ? IN_JUMP : 0) | (p->pounce && i == p->jump + p->pounce ? IN_POUNCE : 0));
        world_step(&L, w, &in);
        w->lives = LIVES; if (w->down) return false;
        if (item >= 0 && got(w, item)) {        /* and down again somewhere */
            for (int k = 0; k < 200; k++) {
                if ((w->ground && w->on >= 0) || w->events & E_SPRING) return true;
                int32_t h; int u = under(&L, w, w->x, w->y, w->z, &h);
                in = u >= 0 ? to(w, w->x, w->z, 0) : p->hold & 1 ? (struct in){ w->yaw, 256, k == 6 ? IN_POUNCE : IN_JUMP } : to(w, w->sx, w->sz, 0);
                world_step(&L, w, &in);
                w->lives = LIVES; if (w->down) return false;
            }
            return false;
        }
        if (t >= 0 && L.box[t].flags & F_BOUNCE ? w->events & E_SPRING && ABS(w->x - L.box[t].x) < L.box[t].hx + P && ABS(w->z - L.box[t].z) < L.box[t].hz + P : t >= 0 && w->ground && w->on == t && i > 1)
            return true;
    }
    return false;
}
static int32_t clampi32(int32_t v, int32_t lo, int32_t hi) { return lo > hi ? (lo + hi) / 2 : v < lo ? lo : v > hi ? hi : v; }
static long tries;
/* From where he stands, or is in the air over a spring, to box t. */
static bool hop(struct world *w, int t, int item, int limit)
{
    struct world was = *w;
    const struct box *a = &L.box[w->on >= 0 ? w->on : 0];
    struct at ma = box_at(a, w->time);
    int32_t gx, gz, hx, hz;
    if (t >= 0) gx = L.box[t].x, gz = L.box[t].z, hx = L.box[t].hx - P, hz = L.box[t].hz - P;
    else gx = L.thing[item].x, gz = L.thing[item].z, hx = hz = P / 3;
    int period = MAX(a->period, t >= 0 ? L.box[t].period : 0);
    for (int n = 0; n < limit; n++) {
        tries++;
        *w = was;
        struct plan p;
        p.bx = gx + (n ? roll(2 * MAX(hx, 1)) - hx : 0), p.bz = gz + (n ? roll(2 * MAX(hz, 1)) - hz : 0);
        p.pounce = n % 3 == 2 ? 12 + roll(36) : 0, p.hold = n % 5 == 4 ? 4 + roll(20) : 30 + roll(2), p.max = 200;
        if (w->on >= 0) {
            p.ax = clampi32(n < 200 ? p.bx : a->x + ma.x + roll(2 * a->hx) - a->hx, a->x + ma.x - a->hx + P / 2, a->x + ma.x + a->hx - P / 2);
            p.az = clampi32(n < 200 ? p.bz : a->z + ma.z + roll(2 * a->hz) - a->hz, a->z + ma.z - a->hz + P / 2, a->z + ma.z + a->hz - P / 2);
            int64_t dx = p.ax - w->x, dz = p.az - w->z;
            int walk = fsqrt(dx * dx + dz * dz) / 600;
            p.wait = a->flags & F_CRUMB ? roll(24) : walk + 10 + (period ? roll(period) : 0) + (n > 40 ? roll(300) : 0);
            p.jump = n % 2 ? roll(30) : 0;
        } else {                                /* off a spring */
            p.ax = p.az = 0, p.wait = 0, p.jump = 300, p.hold = 0;
            if (p.pounce) p.jump = 0;
        }
        if (w->on < 0) {
            struct at m;
            bool ok = false;
            for (int i = 0; i < 170; i++) {
                m = t >= 0 ? box_at(&L.box[t], w->time) : (struct at){ 0, 0, 0 };
                struct in in = to(w, p.bx + m.x, p.bz + m.z, p.pounce && i == p.pounce ? IN_POUNCE : 0);
                world_step(&L, w, &in);
                w->lives = LIVES; if (w->down) break;
                if (t < 0 ? got(w, item) : L.box[t].flags & F_BOUNCE ? (w->events & E_SPRING) && ABS(w->x - L.box[t].x) < L.box[t].hx + P && ABS(w->z - L.box[t].z) < L.box[t].hz + P : w->ground && w->on == t) { ok = true; break; }
            }
            if (ok) return true;
            continue;
        }
        if (attempt(w, &p, t, item)) return true;
    }
    *w = was;
    return false;
}
static void settle(struct world *w)
{
    struct in in = { 0, 0, 0 };
    for (int i = 0; i < 90 && !(w->ground && w->on >= 0); i++) world_step(&L, w, &in);
}

static const uint8_t *D, *R;
static uint32_t dlen;
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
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

static void play_level(int i, const uint8_t *side)
{
    static struct world at[MAX_PATH];
    struct world w;
    world_start(&L, &w);
    settle(&w);
    CHECK(w.ground && w.on == L.path[0], "level %d: he starts on box %d", i + 1, w.on);
    at[0] = w;
    int reach = 0, home = -1, magpie = -1;
    for (int k = 1; k < L.npath; k++) {
        bool ok = hop(&w, L.path[k], -1, 6000);
        CHECK(ok, "level %d: no way from box %d to %d (step %d)", i + 1, L.path[k - 1], L.path[k], k);
        if (!ok) return;
        at[k] = w, reach = k;
    }
    for (int k = 0; k < L.nthing; k++) if (L.thing[k].kind == T_HOME) home = k;
    for (int k = 0; k < L.nfoe; k++) if (L.foe[k].kind == C_MAGPIE) magpie = k;
    CHECK((home >= 0) != (magpie >= 0), "level %d ends", i + 1);
    if (home >= 0) {
        for (int n = 0; n < 1200 && !w.done; n++) { struct in in = to(&w, L.thing[home].x, L.thing[home].z, n % 60 == 59 ? IN_JUMP : 0); world_step(&L, &w, &in); }
        CHECK(w.done, "level %d: he gets home", i + 1);
        CHECK(w.at >= L.npath - 2, "level %d: the way is counted (%d)", i + 1, w.at);
    } else {
        int hurt0 = w.lives;
        for (int n = 0; n < 12000 && !w.done && !w.over; n++) {
            struct foe *f = &w.foe[magpie];
            struct in in = f->state == 2 ? to(&w, f->x, f->z, n % 40 < 14 ? IN_JUMP : 0) : to(&w, L.foe[magpie].x + 11 * P * (n / 90 % 2 ? 1 : -1), L.foe[magpie].z + 9 * P * (n / 150 % 2 ? 1 : -1), n % 50 < 4 ? IN_JUMP : 0);
            world_step(&L, &w, &in);
        }
        CHECK(w.done && w.foe[magpie].hits == 3, "the magpie is seen to (%d hits, %d lives of %d)", w.foe[magpie].hits, w.lives, hurt0);
    }
    /* the ways off it */
    int ns = w16(side); side += 2;
    int bells = 0;
    for (int s = 0; s < ns; s++) {
        int n = w16(side), k = 0; side += 2;
        while (k <= reach && L.path[k] != w16(side)) k++;
        CHECK(k <= reach, "level %d, side %d begins on the way", i + 1, s);
        w = at[MIN(k, reach)];
        if (w.on < 0) settle(&w);
        for (int j = 1; j < n; j++) {
            int t = w16(side + 2 * j);
            bool ok = hop(&w, t, -1, 6000);
            CHECK(ok, "level %d: no way out from box %d to %d", i + 1, w16(side + 2 * j - 2), t);
            if (!ok) goto next;
        }
        for (int b = 0; b < L.nthing; b++)
            if (L.thing[b].kind == T_BELL && ABS(L.thing[b].x - L.box[w16(side + 2 * n - 2)].x) < P * 4 && ABS(L.thing[b].z - L.box[w16(side + 2 * n - 2)].z) < P * 4) {
                bool ok = got(&w, b) || hop(&w, -1, b, 3000);
                CHECK(ok, "level %d: bell %d", i + 1, L.thing[b].arg);
                bells += ok;
            }
        for (int j = n - 2; j >= 0; j--) {
            if (L.box[w16(side + 2 * j)].flags & F_BOUNCE && j) { /* the way back may skip a spring */
                struct world keep = w;
                if (hop(&w, w16(side + 2 * j - 2), -1, 800)) { j--; continue; }
                w = keep;
            }
            bool ok = hop(&w, w16(side + 2 * j), -1, 6000);
            CHECK(ok, "level %d: no way back from box %d to %d", i + 1, w16(side + 2 * j + 2), w16(side + 2 * j));
            if (!ok) break;
        }
    next:
        side += 2 * n;
    }
    CHECK(bells == 3, "level %d: %d bells", i + 1, bells);
    /* and every fish, from where it is meant to be caught */
    int fish = 0;
    for (int f = 0; f < L.nthing; f++) {
        if (L.thing[f].kind == T_BELL || L.thing[f].kind == T_HOME) continue;
        const struct box *b = &L.box[L.thing[f].arg];
        world_start(&L, &w);
        w.lives = 9;
        bool ok = false;
        for (int n = 0; n < 40 && !ok; n++) {   /* standing anywhere on it, at any time */
            world_start(&L, &w);
            w.time = (uint32_t)roll(3000);
            struct at m = box_at(b, w.time);
            int32_t dx = roll((int)(2 * b->hx - 2 * P)) - b->hx + P, dz = roll((int)(2 * b->hz - 2 * P)) - b->hz + P;
            w.x = b->x + m.x + dx, w.z = b->z + m.z + dz, w.y = b->top + m.y + (b->rise ? surface(b, dx, dz) - b->top : 0) + P / 8;
            w.sx = w.x, w.sy = w.y, w.sz = w.z, w.safe = 30000;
            if (b->flags & F_BOUNCE) w.y += P;
            else settle(&w);
            if (!(b->flags & F_BOUNCE) && w.on != L.thing[f].arg) continue;
            ok = got(&w, f) || hop(&w, -1, f, 150);
        }
        CHECK(ok, "level %d: thing %d (kind %d) at %d %d %d from box %d", i + 1, f, L.thing[f].kind, L.thing[f].x / P, L.thing[f].y / P, L.thing[f].z / P, L.thing[f].arg);
        fish += ok;
    }
    printf("level %2d: %2d along the way, %d bells, %d of %d things\n", i + 1, reach + 1, bells, fish, L.nthing - 3 - (home >= 0));
}

static uint32_t shot[FL_MAXW * FL_MAXH];
static void picture(const char *dir, const char *name, const struct world *w, int wide, int high)
{
    scene_draw(&L, w, shot, wide, high, wide);
    if (!dir) return;
    char f[300];
    snprintf(f, sizeof f, "%s/%s.ppm", dir, name);
    FILE *fp = fopen(f, "wb");
    if (!fp) return;
    fprintf(fp, "P6 %d %d 255\n", wide, high);
    for (int i = 0; i < wide * high; i++) fwrite((uint8_t *)&shot[i] + 1, 1, 3, fp);
    fclose(fp);
}
/* Up and down again on the spot, high or low, is where he was. */
static void hop_there(int i)
{
    for (int k = 0; k < L.nbox; k++) {
        const struct box *b = &L.box[k];
        if (b->period || b->rise || b->flags & (F_CRUMB | F_BOUNCE | F_SHOW) || MIN(b->hx, b->hz) < P)
            continue;
        for (int hold = 1; hold < 40; hold += 6) {
            struct world w;
            world_start(&L, &w);
            w.x = w.sx = b->x, w.z = w.sz = b->z, w.y = w.sy = b->top, w.ground = 1, w.on = (int16_t)k, w.safe = 200;
            struct in in = { 0, 0, 0 };
            int32_t h;
            world_step(&L, &w, &in);
            if (w.on != k || under(&L, &w, b->x, b->top + 8 * P, b->z, &h) != k)
                break;                          /* something else stands there */
            for (int t = 0; t < 75; t++) {
                in.keys = t < hold ? IN_JUMP : 0;
                world_step(&L, &w, &in);
            }
            CHECK(w.stun || w.sprung || w.on == k || ABS(w.y - b->top) > P * 4 || !w.safe, "level %d, box %d: he jumps %d on the spot and lands off it (on %d, %d up, sprung %d)", i + 1, k, hold, w.on, w.y - b->top, w.sprung);
        }
    }
}
/* Every level from several places along it, looked at as a player would. */
static void look_at(int i, const char *dir)
{
    struct world w;
    static const struct in ahead = { 0, 0, 0 };
    scene_load(&L);
    CHECK(nqd > 500 && nqd < QUADS && npt < PARTS, "level %d is built: %d faces of %d", i + 1, nqd, QUADS);
    int most = 0;
    for (int k = 0; k < L.npath; k += dir ? 1 : 3) {
        const struct box *b = &L.box[L.path[k]], *n = &L.box[L.path[MIN(k + 1, L.npath - 1)]];
        world_start(&L, &w);
        struct at m = box_at(b, 0);
        w.x = b->x + m.x, w.z = b->z + m.z, w.y = b->top + b->rise + m.y, w.at = (int16_t)k, w.bird = (int16_t)MIN(k + 2, L.npath - 1);
        w.yaw = (uint16_t)(k + 1 < L.npath ? fatan(n->x - b->x, n->z - b->z) : 0);
        cam_start(&L, &w);
        for (int t = 0; t < 30; t++) world_step(&L, &w, &ahead), cam_step(&L, &w, 0, 0);
        if (k % 3 == 1) cam.how = CAT_RUN, cam.step = 9000;
        char s[40];
        snprintf(s, sizeof s, "l%02d_%02d", i + 1, k);
        picture(dir, s, &w, 640, 400);
        most = MAX(most, fl_tris);
        CHECK(fl_tris > 200, "level %d, step %d shows something", i + 1, k);
    }
    /* everything he can be doing, dressed for Christmas, on a larger picture */
    santa = true;
    for (int k = 0; k <= CAT_DIZZY * 3 + 2; k++) {
        w.time += 37, cam.age += 37, cam.how = k / 3, cam.yaw = (cam.yaw + 9000) & 65535, w.mad = k % 3 == 1, w.done = k % 3 == 2;
        burst(w.x >> 4, w.y >> 4, w.z >> 4, 30, 40, 0xffffff, 30, 1, 30);
        picture(0, "", &w, 800, 520);
    }
    santa = false;
    printf("level %2d: %d faces, at most %d triangles at once\n", i + 1, nqd, most);
}

int main(int c, char **v)
{
    uint32_t n;
    D = load(v[1], &dlen), R = load(v[2], &n);
    int levels = w16(D), only = c > 3 ? atoi(v[3]) : 0;
    CHECK(levels == 10 && w16(R) == levels, "ten levels");
    const uint8_t *side = R + 2;
    for (int i = 0; i < levels; i++) {
        seed = (uint32_t)i + 1;
        CHECK(open_level(i), "level %d opens", i + 1);
        if (!only || only == i + 1) {
            if (c > 4) look_at(i, v[4]);
            else play_level(i, side), hop_there(i), look_at(i, 0);
        }
        int ns = w16(side); side += 2;
        while (ns--) side += 2 + 2 * w16(side);
    }
    for (int k = 0; k < (only ? 0 : 30); k++) {               /* anything at all */
        open_level(k % levels);
        struct world w;
        world_start(&L, &w);
        struct in in = { 0, 0, 0 };
        for (int t = 0; t < 4000 && !w.over; t++) {
            if (t % 20 == 0) in = (struct in){ roll(65536), roll(3) * 128, roll(4) };
            world_step(&L, &w, &in);
            CHECK(ABS(w.x) < 2000 * P && ABS(w.z) < 2000 * P && w.y > -200 * P && w.y < 400 * P && w.lives <= LIVES && w.at < L.npath && w.on < L.nbox, "he is somewhere");
        }
    }
    uint8_t *copy = malloc(dlen);
    static struct level M;
    for (int k = 0; k < 3000; k++) {            /* and a level that isn't one */
        uint32_t at = b32(D + 4 + 8 * (k % levels)), len = b32(D + 8 + 8 * (k % levels));
        memcpy(copy, D + at, len);
        for (int j = 0; j < 3; j++) copy[roll(k % 2 ? 24 : (int)len)] = (uint8_t)roll(256);
        level_read(&M, copy, (uint32_t)roll((int)len + 1));
        checks++;
    }
    free(copy);
    free((void *)(uintptr_t)D), free((void *)(uintptr_t)R);
    printf("nightout3d: %d checks, %d failed (%ld jumps tried)\n", checks, bad, tries);
    return bad != 0;
}
