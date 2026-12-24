/*
 * Edwin's Night Out, played by a machine: from the start of each level it
 * tries everything a player could, keeps every new place it gets to, and
 * must reach the way home, all three bells and every fish. Then every
 * screen is drawn, with somebody leaning on the keys.
 *
 *     test_nightout LEVELS.bin FIRST LAST      the levels
 *     test_nightout LEVELS.bin ART.bin         the pictures
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/nightout/night.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { NODES = 260000, CELL = 1 << 22 };
static struct world *node;
static uint8_t *seen;
static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u ^ h >> 13; }

/* two moments are the same place if Edwin is within half a tile, going about as fast, and has beaten as much of the magpie */
static bool fighting;                   /* the magpie is all that is left */
static uint32_t key_of(const struct level *l, const struct world *w)
{
    uint32_t h = 2166136261u;
    h = hash(h, (uint32_t)(w->x >> 11)), h = hash(h, (uint32_t)(w->y >> 11));
    h = hash(h, (uint32_t)((w->vx + 2000) / 400)), h = hash(h, (uint32_t)((w->vy + 2000) / 500));
    h = hash(h, (uint32_t)(w->ground | w->climb << 1 | w->pounced << 2));
    h = hash(h, w->mover >= 0 ? w->time / 24 % 12 : w->ground ? w->time / 60 % 4 : 0);
    if (fighting) {
        const struct foe *b = &w->foe[l->nfoe - 1];
        h = hash(h, (uint32_t)(b->hits * 16 + b->state)), h = hash(h, (uint32_t)(b->t / 16) + ((uint32_t)(b->x >> 13) << 8));
    }
    return h % CELL;
}
static void explore(const struct level *l, const char *name, int n)
{
    static const int moves[] = { IN_R, IN_R | IN_JUMP, IN_L | IN_JUMP, IN_L, IN_JUMP, 0, IN_U, IN_D, IN_R | IN_POUNCE, IN_L | IN_POUNCE };
    uint32_t all[MAX_ITEMS / 32] = { 0 };
    int have = 0, tail = 0, home = -1;
    uint32_t best = 0;
    bool boss = false;
    memset(seen, 0, CELL);
    world_start(l, &node[have++], LIVES);
    for (int i = 0; i < l->nfoe; i++)
        boss |= l->foe[i].kind == O_BIRD;
    int bells = 0, fish = 0, hits = 0;
    fighting = false;
    while (tail < have && have < NODES) {
        const struct world from = node[tail++];
        for (int m = 0; m < 10 && have < NODES; m++) {
            struct world w = from;
            int in = moves[m];
            if (w.pounce && m)
                break;
            w.was &= (uint8_t)~IN_POUNCE;
            if (w.ground || w.coyote)
                w.was &= (uint8_t)~IN_JUMP;
            for (int t = 0; t < 8 && !w.down && !w.done && !w.stun; t++)
                step(l, &w, in);
            for (int i = 0; i < l->nitem; i++)
                if (got(&w, i) && !(all[i / 32] >> i % 32 & 1)) {
                    all[i / 32] |= 1u << i % 32;
                    bells += l->item[i].kind == O_BELL, fish += l->item[i].kind == O_FISH;
                }
            if (w.done && home < 0)
                home = tail, best = w.time;
            if (w.down || w.done || w.lives < from.lives || (fighting && w.y / U > node[0].fy + 20))
                continue;               /* it must be done without losing one */
            uint32_t k = key_of(l, &w);
            if (seen[k])
                continue;
            seen[k] = 1;
            if (fighting && w.foe[l->nfoe - 1].hits > hits)
                hits = w.foe[l->nfoe - 1].hits, memset(seen, 0, CELL), tail = have, m = 10;
            node[have++] = w;
        }
        if (bells == 3 && fish == l->nfish) {
            if (home >= 0)
                break;
            if (boss && !fighting) {    /* now only the way to beat it counts, from where the last lamp is */
                fighting = true;
                for (int i = 0; i < have; i++)
                    if (node[i].lamp != 255 && l->item[node[i].lamp].y < l->foe[l->nfoe - 1].y + 200) {
                        node[0] = node[i];
                        break;
                    }
                memset(seen, 0, CELL), tail = 0, have = 1;
            }
        }
    }
    CHECK(home >= 0, "%d %s: no way home, from %d places", n + 1, name, have);
    if (home < 0 && !boss) {
        int far = 0, high = 1 << 30;
        for (int i = 0; i < have; i++)
            far = node[i].x >> 12 > far ? node[i].x >> 12 : far, high = node[i].y >> 12 < high ? node[i].y >> 12 : high;
        printf("    as far as column %d of %d, row %d of %d\n", far, l->w, high, l->h);
    }
    char left[400] = "";
    for (int i = 0; i < l->nitem; i++)
        if (l->item[i].kind != O_SIGN && l->item[i].kind != O_HOME && !(all[i / 32] >> i % 32 & 1) && strlen(left) < 360)
            sprintf(left + strlen(left), " %s %d,%d", l->item[i].kind == O_FISH ? "fish" : l->item[i].kind == O_BELL ? "BELL" : "thing", l->item[i].x / 16, l->item[i].y / 16);
    CHECK(!left[0], "%d %s: nobody can get%s", n + 1, name, left);
    printf("%2d %-24s %3d x %2d  %3d fish  home in %2u.%us at best, %d places\n", n + 1, name, l->w, l->h, l->nfish, best / 60, best % 60 / 6, have);
}

/* Any keys at all, for a long time: nothing out of its bounds. */
static void at_random(const struct level *l, uint32_t seed)
{
    struct world w;
    world_start(l, &w, LIVES);
    int in = 0;
    for (int t = 0; t < 60 * 90; t++) {
        if (t % 9 == 0) {
            seed = seed * 1664525u + 1013904223u;
            in = (seed >> 24 & 63) | (seed >> 20 & 3 ? IN_R : 0);
            if (seed >> 18 & 1)
                in &= ~IN_L;
        }
        step(l, &w, in);
        checks++;
        if (w.x < 0 || w.x > l->w * 4096 || (!w.down && !w.done && !w.over && solid(l, &w, w.x, w.y - 6 * U))) {
            CHECK(false, "at random: inside a wall at %d,%d", w.x >> 12, w.y >> 12);
            return;
        }
        if (w.over || w.done)
            world_start(l, &w, LIVES);
    }
}

static int sounds, kept, music;
static void play_sound(int id) { sounds++; CHECK(id >= SO_JUMP && id <= SO_PICK, "sound %d", id); }
static void play_music(int id) { music = id; CHECK(id >= 0 && id <= MU_BIRD, "music %d", id); }
static void keep(void) { kept++; }

static void pictures(void)
{
    uint32_t seed = 5, sum[2] = { 0 };
    hat = true;
    to_title();
    for (int i = 0; i < 60 * 23; i++) {
        night_step(i > 900 && i % 200 == 0 ? IN_JUMP : 0);
        if (i % 7 == 0)
            night_draw();
    }
    CHECK(N.screen == N_PLAY && N.level == 0, "Space, Space and he is out: screen %d", N.screen);
    CHECK(!may_play(1) && !may_play(-1) && !may_play(LEVELS), "one at a time");
    for (int q = 0; q < LEVELS; q++) {
        begin(q);
        CHECK(N.screen == N_CARD && N.level == q, "level %d begins", q + 1);
        for (int i = 0, in = 0; i < 60 * 25; i++) {
            if (i % 13 == 0)
                seed = seed * 1664525u + 1013904223u, in = (int)(seed >> 24 & 63) | (seed >> 20 & 3 ? IN_R : 0);
            if (i == 900)               /* a bit of catnip */
                N.w.mad = 480;
            night_step(N.screen == N_PLAY ? in : 0);
            if (i % 5 == 0)
                night_draw();
        }
        N.screen = N_PLAY, N.w.over = 0, N.w.down = 0, N.w.done = 1;
        for (int i = 0; i < 160; i++)
            night_step(0), night_draw();
        CHECK(N.screen == N_TALLY && prefs.best[q].done && may_play(q + 1) == (q + 1 < LEVELS), "home again");
        night_step(IN_JUMP);
        CHECK(N.screen == (q == LEVELS - 1 ? N_END : N_STREET), "and on");
        night_step(0);
    }
    for (int i = 0; i < 200; i++)
        night_step(0), night_draw();
    N.w.over = 1, go(N_OVER);
    for (int i = 0; i < 60; i++)
        night_step(0), night_draw();
    night_step(IN_JUMP);
    CHECK(N.screen == N_CARD, "nine more lives");
    to_title();
    for (int k = 0; k < 2; k++) {
        to_title();
        N.v = (struct view){ 0 };
        night_draw();
        for (int i = 0; i < SW * SH; i++)
            sum[k] = sum[k] * 31 + scr[i / SW][i % SW];
    }
    CHECK(sum[0] == sum[1] && kept >= LEVELS && sounds > 100 && music == MU_TITLE, "the same picture twice; %d kept, %d sounds", kept, sounds);
}

int main(int argc, char **argv)
{
    static uint8_t f[1 << 20];
    static struct level l;
    FILE *h = fopen(argv[1], "rb");
    uint32_t len = (uint32_t)fread(f, 1, sizeof f, h);
    fclose(h);
    CHECK(levels_open(f, len) && !levels_open(f, 20), "the levels open");
    if (argc == 3) {
        static uint8_t a[1 << 22];
        h = fopen(argv[2], "rb");
        uint32_t m = (uint32_t)fread(a, 1, sizeof a, h);
        fclose(h);
        CHECK(art_open(a, m), "the pictures open");
        pictures();
        printf("night out, drawn: %d checks, %d failed\n", checks, failed);
        return failed != 0;
    }
    node = malloc(sizeof *node * (NODES + 1)), seen = malloc(CELL);
    int n = no16(f), first = argc > 2 ? atoi(argv[2]) : 1, last = argc > 3 ? atoi(argv[3]) : n;
    CHECK(n == 15, "fifteen levels");
    const char *name = (const char *)f + 8 + 8 * n;
    for (int i = 0; i < n; i++, name += strlen(name) + 1) {
        const uint8_t *e = f + 8 + 8 * i;
        uint32_t at = (uint32_t)no16(e) << 16 | (uint16_t)no16(e + 2), size = (uint32_t)no16(e + 4) << 16 | (uint16_t)no16(e + 6);
        if (i + 1 < first || i + 1 > last)
            continue;
        CHECK(at + size <= len && level_read(&l, f + at, size), "level %d can be read", i + 1);
        CHECK(!level_read(&(struct level){ 0 }, f + at, 40), "half a level is refused");
        level_read(&l, f + at, size);
        for (uint32_t s = 1; s < 5; s++)
            at_random(&l, s * 7919);
        explore(&l, name, i);
    }
    printf("night out: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
