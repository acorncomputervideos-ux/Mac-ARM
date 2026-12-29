/* Hellcat on a PC: a pretend player finds his way through every place by the
 * game's own rules, from the start to the way out, tags, lifts, ropes and
 * jumps and all, and fights whoever is in it.
 *   test_hellcat BASE FIRST LAST     those places
 *   test_hellcat BASE menus          the whole evening, and every screen drawn */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ksnprintf snprintf
#include "apps/hellcat/game.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) bad++, printf("FAILED: " __VA_ARGS__), printf("\n"); } while (0)
static const char *base;
static uint8_t *blob[PLACES_];
static uint8_t *file(const char *ext, long *n)
{
    char f[400];
    snprintf(f, sizeof f, "%s.%s", base, ext);
    FILE *q = fopen(f, "rb");
    if (!q) { perror(f); exit(2); }
    fseek(q, 0, SEEK_END), *n = ftell(q), rewind(q);
    uint8_t *b = malloc((size_t)*n);
    if (fread(b, 1, (size_t)*n, q) != (size_t)*n) exit(2);
    fclose(q);
    return b;
}
static bool place_get(int l)
{
    char e[12];
    long n;
    snprintf(e, sizeof e, "%d", l);
    if (!blob[l]) {
        blob[l] = file(e, &n);
        const struct place *p = (const void *)blob[l];
        CHECK(p->magic == 0x48434154 && n == (long)sizeof *p + p->nlux && p->nsurf <= SURFS && p->nlux <= LUX, "place %d is whole", l);
    }
    g_place = (const void *)blob[l], W.p = g_place;
    place_use(g_place, blob[l] + sizeof(struct place));
    if (rd_shelf) sky_make(MIN(g_place->sky, 2));
    Q.ready = true;
    return true;
}

/* ---- where one can stand, and how to get from there to there ---- */
enum { NN = MX * MZ * MY };
#define ND(x, y, z) ((y) * MX * MZ + (z) * MX + (x))
static int from[NN], dist[NN], how[NN], queue[NN * 2];
enum { H_WALK, H_JUMP, H_ROPE, H_LIFT, H_DOOR };
static int32_t mid(int c) { return c * ONE + ONE / 2; }
static bool open_mover(int i, int keys, bool secrets)
{
    const struct mover *m = &W.p->mover[i];
    return m->kind == MV_STILL || m->kind == MV_LIFT || (m->kind == MV_DOOR && (!m->key || (keys >> (m->key - 1) & 1))) || (m->kind == MV_SECRET && secrets) || m->kind == MV_CRUSHER;
}
static uint8_t shut[NN];                        /* cells a mover is in the way of */
static void movers_mark(int keys, bool secrets)
{
    memset(shut, 0, sizeof shut);
    for (int i = 0; i < W.p->nmover; i++) {
        const struct mover *m = &W.p->mover[i];
        if (m->kind == MV_STILL || open_mover(i, keys, secrets)) continue;
        for (int y = MAX(m->y0 / HALF, 0); y < (m->y1 + HALF - 1) / HALF && y < MY; y++)
            for (int z = m->z0 / M; z < (m->z1 + M - 1) / M; z++)
                for (int x = m->x0 / M; x < (m->x1 + M - 1) / M; x++) shut[ND(x, y, z)] = 1;
    }
}
static int real_movers;
static bool room(int x, int y, int z)           /* a cat fits there, movers aside */
{
    if (x < 1 || z < 1 || y < 1 || x >= MX - 1 || z >= MZ - 1 || y + 3 > MY) return false;
    for (int k = 0; k < 3; k++) if (shut[ND(x, y + k, z)]) return false;
    ((struct place *)(uintptr_t)W.p)->nmover = 0;
    bool b = blocked(mid(x), y * 2048, mid(z), CM(32), CM(150));
    ((struct place *)(uintptr_t)W.p)->nmover = real_movers;
    return !b;
}
static int8_t stand_[NN];
static bool stands(int x, int y, int z)
{
    if (x < 1 || z < 1 || y < 1 || x >= MX - 1 || z >= MZ - 1 || y >= MY - 3) return false;
    int8_t *s = &stand_[ND(x, y, z)];
    if (*s < 0) {
        unsigned u = vox_at(x, y - 1, z);
        *s = V_MAT(u) && W.p->floors[V_MAT(u)] != 1 && room(x, y, z);
        for (int i = 0; i < W.p->nmover && !*s; i++) {          /* a lift, down */
            const struct mover *m = &W.p->mover[i];
            if (m->kind == MV_LIFT && x * M >= m->x0 && x * M < m->x1 && z * M >= m->z0 && z * M < m->z1 && ABS(m->y1 - y * HALF) < HALF / 2 && room(x, y, z)) *s = 1;
        }
    }
    return *s;
}
static bool rope(int x, int y, int z) { return W.p->floors[V_MAT(vox_at(x, y, z))] == 4; }
static const int dx8[8] = { 0, 1, 0, -1, 1, 1, -1, -1 }, dz8[8] = { 1, 0, -1, 0, 1, -1, 1, -1 };
static int qn;
static void reach(int a, int b, int cost, int way)
{
    if (dist[b] >= 0 && dist[b] <= dist[a] + cost) return;
    dist[b] = dist[a] + cost, from[b] = a, how[b] = way;
    queue[qn++ % (NN * 2)] = b;
}
static struct { int a, b; } spoil[400];
static int nspoil;
static bool is_spoilt(int a, int b) { for (int i = 0; i < nspoil; i++) if (spoil[i].a == a && spoil[i].b == b) return true; return false; }
static void explore(int start, int keys, bool secrets)
{
    real_movers = W.p->nmover;
    movers_mark(keys, secrets);
    memset(stand_, -1, sizeof stand_), memset(dist, -1, sizeof dist);
    qn = 0, dist[start] = 0, from[start] = -1, queue[qn++] = start;
    for (int q = 0; q < qn; q++) {
        int a = queue[q % (NN * 2)], y = a / (MX * MZ), z = a / MX % MZ, x = a % MX;
        for (int d = 0; d < 8; d++) {
            int nx = x + dx8[d], nz = z + dz8[d];
            if (nx < 1 || nz < 1 || nx >= MX - 1 || nz >= MZ - 1) continue;
            if (d >= 4 && !(room(x, y, nz) && room(nx, y, z))) continue;
            bool up = false;
            for (int k = 4; k >= 0 && !up; k--) {               /* up a step, or a jump up */
                if (d >= 4 && k) continue;
                bool over = true;
                for (int j = 1; j <= k; j++) over = over && room(x, y + j, z);
                if (!over) continue;
                if (stands(nx, y + k, nz) && !is_spoilt(a, ND(nx, y + k, nz)))
                    reach(a, ND(nx, y + k, nz), d >= 4 ? 14 : k > 1 ? 40 : 10, k > 1 ? H_JUMP : H_WALK), up = true;
            }
            if (!up && room(nx, y, nz)) {
                int k = y - 1;                                  /* or down */
                while (k > 0 && !V_MAT(vox_at(nx, k - 1, nz)) && !stands(nx, k, nz)) k--;
                if (stands(nx, k, nz) && !is_spoilt(a, ND(nx, k, nz))) reach(a, ND(nx, k, nz), 12 + (y - k) * 2, H_WALK);
                for (int f = 2; f <= 7 && d < 4; f++) {         /* or over */
                    int fx = x + dx8[d] * f, fz = z + dz8[d] * f;
                    if (!room(fx, y + 1, fz) || !room(fx, y + 2, fz)) break;
                    for (int t = y + (f < 6); t >= y - 1; t--) if (stands(fx, t, fz) && !is_spoilt(a, ND(fx, t, fz))) { reach(a, ND(fx, t, fz), 50 + f * 10, H_JUMP); f = 9; break; }
                }
            }
            if (d < 4 && rope(nx, y, nz)) {                     /* or climb */
                int k = y;
                while (k < MY - 3 && rope(nx, k, nz) && room(x, k, z)) k++;
                if (!stands(nx, k, nz)) k++;                    /* the lid is a step more */
                if (stands(nx, k, nz) && room(x, k, z) && !is_spoilt(a, ND(nx, k, nz))) reach(a, ND(nx, k, nz), 20 + (k - y) * 8, H_ROPE);
            }
        }
        for (int i = 0; i < W.p->nmover; i++) {                 /* or go up in a lift, and off it */
            const struct mover *m = &W.p->mover[i];
            if (m->kind != MV_LIFT || x * M < m->x0 || x * M >= m->x1 || z * M < m->z0 || z * M >= m->z1 || ABS(m->y1 - y * HALF) >= HALF / 2) continue;
            int ty = (m->y1 + m->travel + 8) / HALF;
            for (int d = 0; d < 4; d++) {
                int nx = x + dx8[d], nz = z + dz8[d];
                for (int t = ty + 1; t >= ty - 1; t--) if (stands(nx, t, nz) && !is_spoilt(a, ND(nx, t, nz))) { reach(a, ND(nx, t, nz), 60, H_LIFT); break; }
            }
        }
    }
}
static int near_node(int32_t x, int32_t y, int32_t z)           /* the nearest place to stand that was reached, or -1 */
{
    int best = -1, bd = 1 << 30, cx = x >> 12, cy = (y + 300) >> 11, cz = z >> 12;
    for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        int nx = cx + dx, ny = cy + dy, nz = cz + dz;
        if (nx < 1 || nz < 1 || ny < 1 || nx >= MX - 1 || nz >= MZ - 1 || ny >= MY - 3 || dist[ND(nx, ny, nz)] < 0) continue;
        int d = ABS(mid(nx) - x) + ABS(mid(nz) - z) + ABS(ny * 2048 - y);
        if (d < bd) bd = d, best = ND(nx, ny, nz);
    }
    return best;
}
static int here(void)                           /* where he is, as a place to stand */
{
    const struct player *p = &W.pl[0];
    int x = p->x >> 12, z = p->z >> 12, y = (p->y + 200) >> 11;
    real_movers = W.p->nmover;
    for (int r = 0; r < 2; r++) for (int dy = 0; dy >= -1; dy--) for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++)
        if (stands(x + dx, y + dy, z + dz)) return ND(x + dx, y + dy, z + dz);
    return ND(x, MAX(y, 1), z);
}

/* ---- he goes there, really ---- */
static int route[4000], nroute;
static int ticks, hurt_, jumps_tried;
static bool peace, trace_on;
static void aim(struct input *in, int to_yaw, int to_pitch)
{
    const struct player *p = &W.pl[0];
    in->turn = MIN(MAX(turn_to(p->yaw, to_yaw), -2600), 2600), in->look = MIN(MAX(to_pitch - p->pitch, -1800), 1800);
}
static int bored[FOES_MAX];                     /* of trying: until when */
static struct foe *seen_foe(int32_t far)
{
    const struct player *p = &W.pl[0];
    struct foe *best = 0;
    int bd = far;
    for (int i = 0; i < W.nfoe; i++) {
        struct foe *f = &W.foe[i];
        if (!f->kind || f->state >= F_DYING || f->state == F_WAITING || bored[i] > ticks) continue;
        int64_t dx = f->x - p->x, dz = f->z - p->z;
        int d = fsqrt(dx * dx + dz * dz);
        if (d < bd && trace(p->x, p->y + CM(118), p->z, f->x, f->y + CM(foe_is[f->kind - T_MOUSE].h) * 2 / 3, f->z) == 65536) bd = d, best = f;
    }
    return best;
}
static void one(struct input *in)
{
    struct player *p = &W.pl[0];
    static struct input no;
    struct input two[2] = { *in, no };
    int hp = p->hp + p->armour;
    if (peace) for (int i = 0; i < W.nfoe; i++) if (W.foe[i].state != F_WAITING) W.foe[i].state = F_GONE;
    world_step(two), ticks++;
    if (p->hp + p->armour < hp) hurt_ += hp - p->hp - p->armour;
    if (p->hp < 60) p->hp = 100;                /* he is only looking whether it can be done; what it cost is counted */
    p->dead = 0;
    W.nev = 0;
}
static bool fight(void)                         /* whoever can be seen, first. True: somebody was */
{
    struct player *p = &W.pl[0];
    struct foe *f;
    int t = 0, last = -1, hp = 0, since = 0;
    while (!peace && (f = seen_foe(18 * ONE)) && t < 1500) {
        int who = (int)(f - W.foe);
        if (who != last || f->hp != hp) last = who, hp = f->hp, since = t;
        if (t - since > 240) { bored[who] = ticks + 600; continue; }
        for (int a = 0; a < AMMOS; a++) if (p->have > 1 && a != AM_SOULS) p->ammo[a] = MAX(p->ammo[a], 20);      /* he doesn't stop to look for more */
        struct input in = { 0 };
        int64_t dx = f->x - p->x, dz = f->z - p->z;
        int d = fsqrt(dx * dx + dz * dz), yaw = fatan(dx, dz), pitch = turn_to(0, fatan(f->y + CM(foe_is[f->kind - T_MOUSE].h) / 2 - p->y - CM(118), MAX(d, 1)));
        aim(&in, yaw, pitch);
        in.pick = p->have >> A_LASER & 1 && p->ammo[AM_CELLS] > 5 ? 5 : p->have >> A_BLUNDER & 1 && p->ammo[AM_BONES] >= 4 && d < 7 * ONE ? 3 : p->have >> A_NAILS & 1 && p->ammo[AM_BONES] ? 2 : 1;
        if (ABS(turn_to(p->yaw, yaw)) < 1500) in.keys |= IN_FIRE;
        if (in.pick == 1 && d < 6 * ONE && p->y - floor_under(p->x + (int32_t)(dx * ONE / MAX(d, 1)), p->y, p->z + (int32_t)(dz * ONE / MAX(d, 1)), 40, &(int){ 0 }) < 2200) in.go = 256, in.keys |= IN_RUN;      /* with his claws he has to go to them */
        else if (in.pick == 1 && d > 3 * ONE) break;
        one(&in), t++;
        if (W.done) return true;
    }
    return t > 0;
}
static bool go_to(int goal, int keys, bool secrets)
{
    struct player *p = &W.pl[0];
    for (int tries = 0; tries < 60; tries++) {
        explore(here(), keys, secrets);
        if (dist[goal] < 0) return false;
        nroute = 0;
        for (int n = goal; n >= 0 && nroute < 4000; n = from[n]) route[nroute++] = n;
        bool lost = false;
        for (int i = nroute - 2; i >= 0 && !lost; i--) {
            int b = route[i], a = route[i + 1], w = how[b], x = b % MX, z = b / MX % MZ, y = b / (MX * MZ), t = 0;
            if (fight()) { int h = here(); if (h != a && h != b) { lost = true; break; } }
            bool second = false;
            for (; t < (w == H_LIFT ? 900 : w == H_ROPE ? 400 : 300); t++) {
                int64_t dx = mid(x) - p->x, dz = mid(z) - p->z;
                int d = fsqrt(dx * dx + dz * dz);
                if (W.done) return true;
                if (d < 1100 && ABS(p->y - y * 2048) < 300 && !p->air) break;
                struct input in = { 0 };
                int ax = a % MX, az = a / MX % MZ;
                int64_t ex = mid(ax) - p->x, ez = mid(az) - p->z;
                bool set = fsqrt(ex * ex + ez * ez) < 800;
                if (w == H_JUMP && !p->air && !second && !set && t < 90) dx = ex, dz = ez, d = fsqrt(ex * ex + ez * ez);
                else if (w == H_JUMP && !p->air && !second && t < 200) in.keys |= t & 1 ? IN_JUMP : 0, second = (t & 1) != 0, jumps_tried++;
                else if (w == H_JUMP && p->air && p->vy < 20 && p->jumps < 2 && (p->y < y * 2048 + 200 || d > 2 * ONE)) in.keys |= t & 1 ? IN_JUMP : 0;
                if (w == H_LIFT && ABS(p->y - y * 2048) > 1500) {               /* wait for it */
                    int32_t kx = mid(ax) - p->x, kz = mid(az) - p->z;
                    dx = kx, dz = kz, d = fsqrt(dx * dx + dz * dz);
                    if (d < 700) { one(&in); continue; }
                }
                aim(&in, fatan(dx, dz), 0);
                if (ABS(in.turn) < 2600 && ABS(turn_to(p->yaw, fatan(dx, dz))) < 6000) in.go = d < 700 && w != H_ROPE ? 90 : 256;
                in.keys |= IN_RUN;
                if (t % 30 == 15 && secrets) in.keys |= IN_USE;
                if (w == H_WALK && t > 200 && t % 40 == 0) in.keys |= IN_JUMP;
                one(&in);
                if (!peace && t % 20 == 0 && seen_foe(9 * ONE) && !p->air && w != H_LIFT) { fight(); if (here() != a && here() != b) { lost = true; break; } }
                if (p->y < MIN(y, a / (MX * MZ)) * 2048 - 2500) { lost = true; break; }                /* fell */
            }
            if (!lost && t >= (w == H_LIFT ? 900 : w == H_ROPE ? 400 : 300)) {
                if (trace_on) printf("    stuck: %d,%d,%d to %d,%d,%d way %d; at %.2f %.2f %.2f\n", a % MX, a / (MX * MZ), a / MX % MZ, x, y, z, w, p->x / 4096., p->y / 2048., p->z / 4096.);
                if (nspoil < 400) spoil[nspoil].a = a, spoil[nspoil++].b = b;
                lost = true;
            }
        }
        if (!lost) return true;
    }
    return false;
}
static bool trigger_node(const struct trigger *t, int *n)
{
    int best = -1;
    for (int y = MAX(t->y0 / HALF, 1); y * HALF < t->y1 && y < MY; y++) for (int z = t->z0 / M; z * M < t->z1; z++) for (int x = t->x0 / M; x * M < t->x1; x++)
        if (dist[ND(x, y, z)] >= 0 && x * M + 128 >= t->x0 && z * M + 128 >= t->z0 && (best < 0 || dist[ND(x, y, z)] < dist[best])) best = ND(x, y, z);
    *n = best;
    return best >= 0;
}
static void play(int level, bool quiet)
{
    memset(bored, 0, sizeof bored);
    peace = quiet, nspoil = 0, ticks = hurt_ = jumps_tried = 0;
    K.skill = 1, K.players = 1;
    place_get(level);
    world_enter(g_place, 1, 1, true);
    struct player *p = &W.pl[0];
    if (!quiet && level) { p->have = level < 2 ? 3 : level < 4 ? 7 : 31; p->ammo[0] = 200, p->ammo[1] = 20, p->ammo[2] = 200; }
    if (quiet) p->have = 1;
    /* on paper first: with every tag, everything can be got to */
    explore(here(), 7, true);
    const struct place *pl = g_place;
    int start = here();
    if (quiet) {
        for (int i = 0; i < pl->nthing; i++) {
            const struct thing *t = &pl->thing[i];
            if (t->kind >= T_MILK && t->kind < T_BOX) CHECK(near_node(t->x * 16, t->y * 16, t->z * 16) >= 0, "place %d: thing %d at %.1f %.1f %.1f can be got to", level, t->kind, t->x / 256., t->y / 256., t->z / 256.);
            if (t->kind >= T_MOUSE && t->kind <= T_LASTFOE && t->kind != T_PIGEON && t->kind != T_MAGPIE)
                CHECK(!blocked(t->x * 16, t->y * 16, t->z * 16, CM(foe_is[t->kind - T_MOUSE].r), CM(foe_is[t->kind - T_MOUSE].h) - 100), "place %d: foe %d at %.1f %.1f %.1f isn't in a wall", level, t->kind, t->x / 256., t->y / 256., t->z / 256.);
        }
        for (int i = 0; i < pl->ntrigger; i++) { int n; if (pl->trigger[i].what == TR_SECRET || pl->trigger[i].what == TR_EXIT) CHECK(trigger_node(&pl->trigger[i], &n), "place %d: trigger %d (%d) at %d %d %d can be got to", level, i, pl->trigger[i].what, pl->trigger[i].x0 / 256, pl->trigger[i].y0 / 128, pl->trigger[i].z0 / 256); }
    }
    if (quiet && pl->arena) return;
    /* then on foot: the tags as they can be had, and the way out */
    if (!pl->arena) for (int round = 0; round < 8 && !W.done; round++) {
        int keys = p->keys, goal = -1, best = 1 << 30, what = 0;
        explore(here(), keys, false);
        for (int i = 0; i < W.nitem; i++) {
            const struct item *t = &W.item[i];
            if (t->gone || t->kind < T_KEYFISH || t->kind > T_KEYBIRD) continue;
            int n = near_node(t->x, t->y, t->z);
            if (n >= 0 && dist[n] < best) best = dist[n], goal = n, what = t->kind;
        }
        if (goal < 0) for (int i = 0; i < pl->ntrigger; i++) if (pl->trigger[i].what == TR_EXIT && (pl->trigger[i].tag == 0 || level == HOUSE) && trigger_node(&pl->trigger[i], &goal)) { what = 1; break; }
        CHECK(goal >= 0, "place %d: somewhere to go with tags %d, from %d %d %d", level, keys, start % MX, start / (MX * MZ), start / MX % MZ);
        if (goal < 0) break;
        bool got = go_to(goal, keys, false);
        CHECK(got, "place %d: gets to %d at %d %d %d (is at %.1f %.1f %.1f)", level, what, goal % MX, goal / (MX * MZ), goal / MX % MZ, p->x / 4096., p->y / 2048., p->z / 4096.);
        if (!got) break;
        if (what != 1) {                        /* the last step to it */
            struct input in = { 0 };
            for (int t = 0; t < 60 && p->keys == keys; t++) one(&in);
            CHECK(p->keys != keys, "place %d: picks up tag %d", level, what);
            if (p->keys == keys) break;
        } else for (int t = 0; t < 120 && !W.done; t++) one(&(struct input){ 0 });
    }
    if (!pl->arena) CHECK(W.done, "place %d (%s): he gets out", level, pl->name);
    else {                                      /* stay there, and see who comes */
        struct input in = { 0 };
        for (int t = 0; t < 60 * 60 * 3 && W.wave < 8; t++) { fight(); in.turn = t / 200 % 3 ? 60 : 500, in.go = 200; one(&in); }
        CHECK(W.wave >= 8, "the pit gets to wave 8 (%d)", W.wave);
    }
    printf("%-2d %-24s %s %3d:%02d, hurt %4d, gone %d of %d, %d ways spoilt\n", level, pl->name, quiet ? "alone   " : "fighting", ticks / 3600, ticks / 60 % 60, hurt_, W.gone, W.foes, nspoil);
}
static void menus(void)
{
    long n;
    rd_tex = (void *)file("tex", &n), tex_shrink((int)(n / (long)sizeof(struct texture)));
    uint8_t *p = file("pic", &n);
    memcpy(rd_ramp, p, 1024), memcpy(rd_shine, p + 1024, 32), rd_sprites = (void *)(p + 1056), rd_dots = p + 1056 + sizeof(struct sprite) * S_COUNT;
    for (int i = 0; i < S_COUNT; i++) CHECK(rd_sprites[i].at + (uint32_t)(rd_sprites[i].w * rd_sprites[i].h) <= (uint32_t)n - 1056 - sizeof(struct sprite) * S_COUNT, "picture %d is inside", i);
    vw_font = file("font", &n);
    rd_shelf_n = 3000000, rd_shelf = malloc(12000000);
    static uint32_t px[480 * 384];
    vw_px = px;
    static const int sizes[5][2] = { { 320, 200 }, { 427, 341 }, { 342, 256 }, { 480, 270 }, { 427, 240 } };
    struct input in[2];
    double most = 0;
    long shots = 0;
    for (int level = 0; level < PLACES_; level++) {
        K.players = 1 + (level & 1), K.skill = (uint8_t)(level & 3);
        enter(level, true);
        for (int t = 0; t < 1100; t++) {
            memset(in, 0, sizeof in);
            for (int k = 0; k < 2; k++) in[k].go = wr(3) * 200 - 100, in[k].side = wr(513) - 256, in[k].turn = wr(1200) - 600, in[k].look = wr(600) - 300, in[k].keys = wr(128), in[k].pick = wr(7);
            game_step(in, t == 30 ? MK_YES : 0);
            for (int k = 0; k < 2; k++) if (t % 100 == 0) { W.pl[k].have = 63; for (int a = 0; a < AMMOS; a++) W.pl[k].ammo[a] = ammo_most[a]; W.pl[k].hp = 100; }
            if (t == 700) Q.plan = true;
            if (t % 9 == 0) {
                vw_w = vw_stride = sizes[t / 9 % 5][0], vw_h = sizes[t / 9 % 5][1];
                clock_t c = clock();
                game_draw(), shots++;
                most = MAX(most, (double)(clock() - c) / CLOCKS_PER_SEC);
            }
            W.nev = 0;
        }
    }
    /* the evening, by the keys */
    memset(&K, 0, sizeof K), K.skill = 1, K.players = 1;
    memset(in, 0, sizeof in);
    to_title();
#define DO(p) do { for (int k = 0; k < 50; k++) game_step(in, 0); game_step(in, p), game_draw(); } while (0)
    DO(MK_DOWN); CHECK(Q.pick == TI_TWO, "the menu goes down past what isn't there");
    DO(MK_UP); DO(MK_YES); CHECK(Q.screen == S_SKILL, "how bad a night");
    DO(MK_YES); CHECK(Q.screen == S_CARD && Q.level == 0, "the first circle");
    DO(MK_YES); CHECK(Q.screen == S_PLAY, "and in");
    for (int l = 0; l < LAST; l++) {
        CHECK(Q.level == l && Q.screen == S_PLAY, "place %d comes in its turn", l);
        W.done = 1;
        for (int k = 0; k < 90; k++) game_step(in, 0);
        CHECK(Q.screen == S_TALLY, "what he did in %d", l);
        DO(MK_YES);
        if (l < LAST - 1) DO(MK_YES);
    }
    CHECK(Q.screen == S_END && !K.going, "breakfast");
    for (int k = 0; k < 220; k++) game_step(in, 0);
    DO(MK_YES); CHECK(Q.screen == S_TITLE, "and round again");
    for (const char *s = "2112"; *s; s++) game_typed(*s);
    CHECK(Q.screen == S_CARD && Q.level == HOUSE, "the old house, for those who know");
    DO(MK_YES);
    W.lives = 1, W.pl[0].hp = 1, player_hurt(&W.pl[0], 200, 0, 0);
    for (int k = 0; k < 500 && Q.screen == S_PLAY; k++) game_step(in, 0);
    CHECK(Q.screen == S_OVER, "all nine");
    game_draw();
    for (int i = 0; i < PLACES_; i++) {         /* everything he is told fits the glass */
        vw_w = 320;
        place_get(i);
        CHECK(word_width(g_place->name, 1) <= 310, "%s fits", g_place->name);
    }
    for (unsigned i = 0; i < sizeof puns / sizeof *puns; i++) CHECK(word_width(puns[i], 1) <= 300, "%s fits", puns[i]);
    printf("%ld pictures; the slowest took %.1f ms\n", shots, most * 1000);
}
int main(int c, char **v)
{
    if (c < 3) return 2;
    base = v[1];
    trace_on = getenv("TRACE") != 0;
    if (!strcmp(v[2], "menus")) menus();
    else for (int i = atoi(v[2]); i <= atoi(v[c > 3 ? 3 : 2]); i++) {
        play(i, true);
        play(i, false);
    }
    printf("hellcat: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
