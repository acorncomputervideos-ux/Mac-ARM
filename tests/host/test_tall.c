/* Must Be This Tall without a window: every roller coaster there is goes round,
 * and a manager of no great brain runs every park for years. test_tall [SEED [PART OF]] */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof *(a))
#include "apps/tall/world.h"
#include "apps/tall/sim.h"
#include "apps/tall/robot.h"

static int checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("test_tall: line %d: %s (place %d, step %u)\n", __LINE__, #c, W.where, W.steps); exit(1); } } while (0)
static void sound(void)                                         /* nothing may be in two places, or nowhere */
{
    static uint8_t in[FOLK];
    memset(in, 0, sizeof in);
    for (int s = 0; s < SHOPS; s++) {
        const struct shop *o = &W.shop[s];
        if (!kind_of(s))
            continue;
        CHECK(W.thing[o->thing].shop == s && o->nq <= QUEUE && o->nin <= SEATS && o->cond <= 100);
        for (int i = 0; i < o->nq; i++)
            CHECK(W.folk[o->q[i]].what != GONE && W.folk[o->q[i]].state == ST_QUEUE && W.folk[o->q[i]].shop == s && !in[o->q[i]]++);
        for (int i = 0; i < o->nin; i++)
            CHECK(W.folk[o->in[i]].what != GONE && (W.folk[o->in[i]].state == ST_RIDE || W.folk[o->in[i]].state == ST_SIT) && !in[o->in[i]]++);
    }
    EACH(i) {
        const struct folk *p = &W.folk[i];
        CHECK(inside(p->cx, p->cy) && p->x >= 0 && p->y >= 0 && p->x < GW * ONE && p->y < GH * ONE && p->happy >= 0 && p->happy <= 1000 && p->purse >= 0);
        CHECK(!(p->state == ST_QUEUE || p->state == ST_RIDE || p->state == ST_SIT) || in[i]);
    }
}
static void coasters(void)
{
    for (int n = 0; n < (int)ARRAY_SIZE(ready_made); n++)
        for (int f = 0; f < 2; f++) {
            world_new(0, 5), memset(W.ground, G_GRASS, CELLS), W.cash = 100000000, W.know = ~0u, w_map();
            int i = -1, had = W.cash;
            for (int y = 2; y < GH && i < 0; y++)
                for (int x = 2; x < GW && i < 0; x++)
                    if (!ready_may(n, x, y, f))
                        i = ready_put(n, x, y, f);
            if (i < 0) printf("%s face %d: %d\n", ready_made[n].name, f, i);
            CHECK(i >= 0 && W.cash == had - ready_cost(n));
            const struct track *t = &W.track[track_of(i)];
            const struct rails *r = &rails[track_of(i)];
            CHECK(t->done && !t->fail && r->n < SMP && !W.shop[W.thing[i].shop].shut);
            for (int k = 1; k < r->n; k++)                      /* no gaps */
                CHECK(ABS(r->s[k].x - r->s[k - 1].x) < 60 && ABS(r->s[k].y - r->s[k - 1].y) < 60 && ABS(r->s[k].z - r->s[k - 1].z) < 90 && r->v[k] > 3);
            if (!f)
                printf("  %-22s thrill %3d, queasy %3d, %d mph, drop %d.%d, %d loops, %d pieces, %d pounds\n", ready_made[n].name, t->thrill, t->queasy, t->fast, t->drop / 10, t->drop % 10, t->loops, t->n, ready_cost(n) / 100);
            thing_sell(i);
            for (int c = 0; c < CELLS; c++)
                CHECK(!over[c] && !taken[c]);
        }
    int home = 0, stuck = 0;                                               /* anything at all, and then "finish it for me" */
    for (int seed = 1; seed <= 300; seed++) {
        world_new(seed % PLACES, (uint32_t)seed * 77), W.cash = 100000000, W.know = ~0u;
        int i = -1;
        for (int k = 0; k < 200 && i < 0; k++)
            i = thing_put(T_COASTER, rnd(GW), rnd(GH), rnd(2));
        if (i < 0)
            continue;
        int id = track_of(i);
        for (int k = 0; k < 60; k++) {
            track_add(id, "suUdDlrjkmnO"[rnd(12)], true);
            if (rnd(9) == 0)
                track_undo(id);
        }
        int was = W.track[id].n, got = track_finish(id);
        CHECK(got >= 0 ? W.track[id].done : W.track[id].done || W.track[id].n == was);
        home += W.track[id].done && W.track[id].n, stuck += got < 0 && track_back(id, 0) == -2;
        thing_sell(i);
    }
    printf("  %d of 300 scribbles were brought home, %d had no way back\n", home, stuck);
    CHECK(home + stuck > 200);
}
int main(int n, char **a)
{
    uint32_t seed = n > 1 ? (uint32_t)atoi(a[1]) : 1;
    int part = n > 2 ? atoi(a[2]) : 0, of = n > 3 ? atoi(a[3]) : 1, won = 0;
    if (!part)
        coasters();
    for (int w = part; w < PLACES; w += of) {
        int most = 0, m = 0;
        world_new(w, seed * 2654435u + (uint32_t)w), robot_new();
        for (; m < 72 && !W.won; m++)
            for (int k = 0; k < MONTH; k++) {
                sim_step(), robot(), nev = 0, most = MAX(most, W.here);
                if (k % 97 == 0)
                    sound();
                if (n > 4 && k == 0 && m % atoi(a[4]) == 0)
                    printf("    month %d: cash %d, loan %d, here %d want %d, liked %d, came %u, took %d spent %d gate %d, wages %d\n", m, W.cash / 100, W.loan / 100, W.here, W.want, W.liked, W.came, W.took_was / 100, W.spent_was / 100, W.gate_was / 100, W.wages_was / 100);
            }
        static struct world b;
        W.sum = world_sum(), b = W;
        CHECK(world_sound());
        for (int k = 0; k < 500; k++) sim_step(), nev = 0;
        uint32_t one = world_sum();
        W = b, W.sum = b.sum;
        CHECK(world_sound());
        for (int k = 0; k < 500; k++) sim_step(), nev = 0;
        CHECK(one == world_sum());                              /* a saved game goes on just as it would have */
        W = b, W.cash++;
        CHECK(!world_sound());
        int best = 0, rides = 0;
        for (int i = 0; i < TRACKS; i++) best = MAX(best, b.track[i].thrill);
        for (int s = 0; s < SHOPS; s++) rides += b.shop[s].thing >= 0 && thing_kind[b.thing[b.shop[s].thing].kind].group == G_RIDE;
        printf("  %-20s %s in %2d months: %5u came, most at once %3d, liked %d%%, cash %d, loan %d, %d rides, best coaster %d\n", place[w].name, b.won == 1 ? "won " : b.won ? "LOST" : "not ", m, b.came, most, b.liked / 10, b.cash / 100, b.loan / 100, rides, best);
        won += b.won == 1;
    }
    printf("test_tall: %d checks, %d won\n", checks, won);
    return 0;
}
