/* Bedpan Alley run without a screen: a manager of no great brain builds,
 * hires and answers the post in all eight hospitals, and a monkey sells,
 * moves and meddles in them. Everything has to add up after every second. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof *(a))
#include "apps/bedpan/world.h"
#include "apps/bedpan/sim.h"
#include "apps/bedpan/robot.h"

static int bad;
#define OK(c, ...) do { if (!(c)) { printf("bedpan: %s, step %u: ", place[W.where].name, W.steps); printf(__VA_ARGS__); puts(""); bad++; } } while (0)
static void check(void)
{
    for (int r = 0; r < ROOMS; r++) {
        const struct room *o = &W.room[r];
        if (!o->kind)
            continue;
        OK(o->main >= 0 && W.thing[o->main].kind == room_kind[o->kind].kit[0], "the %s has lost what it is for", room_kind[o->kind].name);
        for (int i = 0; i < o->nq; i++) {
            const struct folk *p = &W.folk[o->queue[i]];
            OK(p->what == PATIENT && p->room == r, "a stranger in the queue for the %s: %d in state %d", room_kind[o->kind].name, p->what, p->state);
            for (int j = 0; j < i; j++)
                OK(o->queue[i] != o->queue[j], "in the queue twice");
        }
        if (o->in >= 0)
            OK(W.folk[o->in].what == PATIENT && W.folk[o->in].room == r && (W.folk[o->in].state == ST_CALLED || W.folk[o->in].state == ST_SEEN), "the wrong one in the %s: state %d", room_kind[o->kind].name, W.folk[o->in].state);
        for (int k = 0; k < 2; k++)
            if (o->who[k] >= 0)
                OK(W.folk[o->who[k]].what == room_kind[o->kind].staff[k] && W.folk[o->who[k]].room == r, "the wrong person works in the %s", room_kind[o->kind].name);
    }
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind)
            for (int s = 0; s < 2; s++)
                if (W.thing[i].sit[s] >= 0) {
                    const struct folk *p = &W.folk[W.thing[i].sit[s]];
                    OK(p->what != GONE && p->thing == i && p->seat == s, "a ghost on the %s (%d, state %d)", thing_kind[W.thing[i].kind].name, p->what, p->state);
                }
    EACH(i) {
        const struct folk *p = &W.folk[i];
        OK(W.ground[AT(p->cx, p->cy)], "somebody (%d, state %d) is outside at %d,%d, for %d,%d", p->what, p->state, p->cx, p->cy, p->gx, p->gy);
        if (p->seat >= 0 && p->thing >= 0)
            OK(W.thing[p->thing].kind && W.thing[p->thing].sit[p->seat] == i, "%d in state %d sits on nothing", p->what, p->state);
        if (p->state == ST_QUEUE || p->state == ST_SEATED)
            OK(p->what != PATIENT || p->room >= 0, "waiting for nothing");
    }
    OK(all_reached(), "something cannot be got to");
}
static void meddle(void)
{
    int i = rand();
    switch (rand() % 9) {
    case 0: { int r = i % ROOMS; if (W.room[r].kind) room_sell(r); break; }
    case 1: case 2: thing_sell(i % THINGS); break;
    case 3: { struct folk *p = &W.folk[i % FOLK]; if (p->what < ROLES && p->state != ST_LEAVE && p->state != ST_GONE) { pick_up(p); int x = rand() % GW, y = rand() % GH, n = 0; while (!put_down(p, x, y) && n++ < 9999) x = rand() % GW, y = rand() % GH; } break; }
    case 4: thing_put(1 + i % (THINGS_ - 1), rand() % GW, rand() % GH, rand() & 1); break;
    case 5: { struct folk *p = &W.folk[i % FOLK]; if (p->what < ROLES && p->state != ST_LEAVE && p->state != ST_GONE && rand() % 3 == 0) sack(p); break; }
    case 6: letter_answer(i % LETTERS, rand() & 1); break;
    case 7: W.price = (uint8_t)(50 + rand() % 150), W.sure_at = (uint8_t)(30 + rand() % 70), W.rest_at = (uint8_t)(30 + rand() % 60); break;
    case 8: if (rand() % 20 == 0) W.cash = -500; else W.cash += 4000; break;
    }
}
int main(int argc, char **argv)
{
    int seeds = argc > 1 ? atoi(argv[1]) : 2, from = argc > 2 ? atoi(argv[2]) : 0, by = argc > 3 ? atoi(argv[3]) : 1, talk = argc > 4;       /* every by'th place */
    for (int p = from; p < PLACES; p += by)
        for (int s = 0; s < seeds; s++) {
            world_new(p, (uint32_t)(s * 7919 + p + 1));
            robot_new();
            while (!W.won && W.steps < (uint32_t)MONTH * 60) {
                sim_step(), robot(), nev = 0;
                if (W.steps % 300 == 0)
                    check();
                if (talk && W.steps % (MONTH * 3) == 0) {
                    int rooms = 0;
                    for (int r = 0; r < ROOMS; r++)
                        rooms += W.room[r].kind > 0;
                    printf("  m%2d cash %6d loan %5d liked %4d cured %3d failed %3d cross %3d rooms %2d staff %d %d %d %d in %d took %d spent %d wages %d\n", W.year * 12 + W.month, W.cash, W.loan, W.liked, W.cured, W.failed, W.cross, rooms,
                           count(DOCTOR), count(NURSE), count(PORTER), count(CLERK), count(PATIENT), W.took_was, W.spent_was, W.wages_was);
                }
                if (bad > 20)
                    return 1;
            }
            printf("bedpan: %-16s %s in month %d: cured %d, failed %d, cross %d, liked %d, cash %d\n", place[p].name, W.won == 1 ? "won" : W.won == 2 ? "LOST" : "not won", W.year * 12 + W.month, W.cured, W.failed, W.cross, W.liked, W.cash);
            W.sum = world_sum();
            OK(world_sound(), "the saved game is not sound");
            OK(W.won == 1, "the robot did not win");
            static struct world twin;       /* the same again from the same place */
            twin = W;
            for (int i = 0; i < 3000; i++)
                sim_step();
            uint32_t a = world_sum();
            W = twin, w_map();
            for (int i = 0; i < 3000; i++)
                sim_step();
            OK(a == world_sum(), "a game taken up again goes another way");
            for (int i = 0; i < 20000; i++) {
                sim_step(), nev = 0;
                if (W.won == 2)
                    W.won = 0, W.debt = 0, W.cash = 5000;
                if (i % 5 == 0)
                    robot();
                if (i % 7 == 0)
                    meddle();
                if (i % 40 == 0)
                    check();
                if (bad > 20)
                    return 1;
            }
        }
    printf("bedpan: %s\n", bad ? "FAILED" : "all good");
    return bad != 0;
}
