#pragma once
/*
 * It Was Like That: what happens (original; docs/INNOCENT.md). One night of
 * one room, sixty steps a second, no pictures and no sound in here: ev[]
 * says what was heard, say what was said. Places are in dots, his own and
 * whatever moves in 256ths of one.
 */
#include <stdbool.h>
#include <stdint.h>
#include "apps/innocent/art.gen.h"

enum { RW = 640, RH = 272, FLOOR = 246, MAXT = 28, MAXL = 16, NTASK = 5, HOUR = 9000, MESSES = 28 };
enum { SP_SCRATCH, SP_STEAL, SP_UNROLL, SP_KEYS, SP_SHAKE };
enum { TK_BREAK, TK_THING, TK_SPECIAL, TK_INNOCENT, TK_FED, TK_DOT, TK_CRISPS, TK_CHAIN, TK_HAIR, TK_ZOOM };
struct ledge { int16_t x0, x1, y; };
struct place {                                  /* as the room's file has it */
    int door, box, bowl, crispx, crispy, nap0, nap1, napy, special, sp0, sp1, spy;
    int nledge, nthing;
    struct ledge ledge[MAXL];
    struct { int16_t kind, x, y; } thing[MAXT];
    struct { int16_t kind, n; const char *text; } task[NTASK];
    const char *name;
};

enum { IN_LEFT = 1, IN_RIGHT = 2, IN_JUMP = 4, IN_PAW = 8, IN_DOWN = 16, IN_MEOW = 32, IN_ZOOM = 64, IN_HAIR = 128 };
enum { EV_STEP = 1, EV_JUMP, EV_LAND, EV_PAW, EV_SLIDE, EV_SMASH, EV_CLATTER, EV_SOFT, EV_MEOW, EV_YOWL, EV_THUMP, EV_CLICK, EV_CREAK, EV_SWEEP, EV_POUR, EV_EAT, EV_CAUGHT, EV_INNOCENT,
    EV_ZOOM, EV_SCRATCH, EV_KEYS, EV_ROLL, EV_BAG, EV_CRUNCH, EV_HAIR, EV_SQUELCH, EV_DOT, EV_TASK, EV_BELL, EV_YAWN, EV_COUNT };

enum { T_STANDS, T_FALLS, T_GONE };
struct thing { int32_t x, y, vx, vy; int16_t kind, ledge, turn, spin, rock; uint8_t state; };
enum { M_NONE, M_THERE };
struct mess { int16_t x, kind; uint8_t state; uint32_t seed; };

enum { H_ASLEEP, H_WAKES, H_STAIRS, H_WALKS, H_LOOKS, H_SWEEPS, H_POURS, H_CROSS, H_SLIPS, H_LEAVES, H_BACK };
enum { P_FREE, P_ANGEL_, P_LOAF_, P_BOX_, P_NAP_, P_EATS, P_COUGHS, P_TOLD, P_WORKS };
struct said { const char *text; int t; };

struct night {
    const struct place *p;
    uint32_t seed;
    int t, over;                                /* steps since three; over: 0, 1 four o'clock, 2 shut in the kitchen */
    /* him */
    int32_t x, y, vx, vy;
    int dir, ledge, air, coyote, want_jump, was, paw, down, pose, pose_t, still, meow, busy, walked;
    int zoom, charge, hair_t, zoomed, bored, landed;
    /* what is about */
    struct thing thing[MAXT];
    struct mess mess[MESSES];
    int bowl, bites;                            /* bowl: 0 empty, 1 full, 2 looked at */
    int crisps, crisps_n;                       /* 0 a bag, up to 2 blows, 3 open, 4 eaten */
    int hairball;                               /* where, or 0 */
    int work, worked;                           /* what this room is really for, of 1000 */
    int32_t dotx, doty, dotgx, dotgy;
    int dot, dots;
    /* the human */
    int noise, h, ht, hx, hdir, hstep, goal, visits, seen_mess, light, up_light, sus, grace, got_him, fed_now, face;
    /* how it goes */
    int score, broken, chain, chain_t, best_chain, strikes, innocent, fed, hairs, best_zoom, pop, pop_x, pop_y, pop_t, shake;
    bool done[NTASK];
    int task_t, task_i;
    struct said cat, man;
    uint8_t ev[16];
    int nev;
};

static int rnd(struct night *g, int n) { g->seed = g->seed * 1664525u + 1013904223u; return (int)((g->seed >> 16) * (uint32_t)n >> 16); }
static int gabs(int a) { return a < 0 ? -a : a; }
static void ev(struct night *g, int e) { if (g->nev < 16) g->ev[g->nev++] = (uint8_t)e; }
static void cat_says(struct night *g, const char *s) { g->cat = (struct said){ s, 130 }; }
static void man_says(struct night *g, const char *s) { g->man = (struct said){ s, 130 }; }
#define ONE_OF(g, a) (a)[rnd(g, (int)(sizeof(a) / sizeof *(a)))]

static const char *const hungry[] = { "FOOD.", "I have never been fed.", "FEED ME.", "I am wasting away.", "It has been MINUTES.", "Dinner? Anyone?", "My bowl has a bald spot.", "I'm all fur and bones.",
    "Second breakfast?", "Remember food? I do.", "I could eat a horse. Is there horse?", "FOOD NOW.", "I'd like to speak to the manager.", "So. Hungry." };
static const char *const guilty[] = { "Oops.", "It was like that.", "Gravity.", "It jumped.", "Nobody liked it.", "Science.", "And another.", "I regret nothing.", "It looked at me.", "Mind out below.", "Worth it.", "That was load-bearing?", "It fell. Slowly. Then quickly." };
static const char *const asleep[] = { "Hm? Was that...", "Mmf. Edwin?", "What was...", "Not again...", "Ngh. Wind." };
static const char *const coming[] = { "RIGHT.", "EDWIN?", "What NOW?", "I have WORK tomorrow!", "It is THREE in the MORNING!" };
static const char *const sees[] = { "Was that you?", "Hmmm.", "Who did this?", "I heard something.", "What a mess...", "Edwin, are you... no." };
static const char *const trusts[] = { "Aww. Fast asleep.", "Good boy, Edwin.", "Must have been the wind.", "Couldn't have been you.", "Bless him.", "Look at that little face." };
static const char *const caught[] = { "EDWIN!", "I SAW THAT!", "BAD CAT!", "GET DOWN!" };
static const char *const pleads[] = { "It was like that when I got here.", "Moi?", "I've been here all night.", "It was the dog. We have a dog?", "Prrp?" };
static const char *const bites_[] = { "One bite. No.", "Not THIS one.", "I liked it yesterday.", "That will be all." };

static void score(struct night *g, int n, int x, int y)
{
    g->score += n, g->pop = n, g->pop_x = x, g->pop_y = y, g->pop_t = 60;
}
static int had(const struct night *g, int kind)
{
    switch (kind) {
    case TK_BREAK: return g->broken;
    case TK_SPECIAL: return g->worked;
    case TK_INNOCENT: return g->innocent;
    case TK_FED: return g->fed;
    case TK_DOT: return g->dots;
    case TK_CRISPS: return g->crisps == 4;
    case TK_CHAIN: return g->best_chain;
    case TK_HAIR: return g->hairs;
    case TK_ZOOM: return g->best_zoom;
    }
    return 0;
}
static void tasks_look(struct night *g, int thing)      /* thing: what has just broken, or -1 */
{
    for (int i = 0; i < NTASK; i++) {
        int k = g->p->task[i].kind, n = g->p->task[i].n;
        if (g->done[i] || !(k == TK_THING ? thing == n : had(g, k) >= n)) continue;
        g->done[i] = true, g->task_t = 200, g->task_i = i, g->score += 500;
        ev(g, EV_TASK);
    }
}
static int paws(const struct night *g) { int n = 0; for (int i = 0; i < NTASK; i++) n += g->done[i]; return n; }

static void begin_night(struct night *g, const struct place *p, uint32_t seed)
{
    *g = (struct night){ .p = p, .seed = seed | 1, .dir = 1, .ledge = -1, .hair_t = 300, .face = 1 };
    g->x = (p->bowl + 40) * 256, g->y = FLOOR * 256;
    for (int i = 0; i < p->nthing; i++) {
        struct thing *t = &g->thing[i];
        *t = (struct thing){ .kind = p->thing[i].kind, .x = (p->thing[i].x + thing_info[p->thing[i].kind].w / 2) * 256, .y = p->thing[i].y * 256, .ledge = -1 };
        for (int k = 0; k < p->nledge; k++)
            if (p->ledge[k].y == p->thing[i].y && t->x / 256 >= p->ledge[k].x0 - 2 && t->x / 256 <= p->ledge[k].x1 + 2) t->ledge = (int16_t)k;
    }
    cat_says(g, "Three o'clock. Time to begin.");
}

/* ---- noise, and who hears it ---- */
static bool man_here(const struct night *g) { return g->h >= H_WALKS && g->h <= H_LEAVES; }
static void noise(struct night *g, int n, int x)
{
    if (g->h == H_ASLEEP) {
        int was = g->noise;
        g->noise += n;
        if (was < 45 && g->noise >= 45 && g->noise < 100) man_says(g, ONE_OF(g, asleep));
        if (g->noise >= 100) g->noise = 100, g->h = H_WAKES, g->ht = 0, man_says(g, ONE_OF(g, coming)), ev(g, EV_CREAK);
    } else if (man_here(g) && g->h != H_CROSS && n >= 15) {
        if (g->h != H_SLIPS && g->h != H_POURS && g->h != H_SWEEPS) g->face = x * 1 > g->hx ? 1 : -1;
        if (!g->grace) g->sus += 30;
        g->goal = 0;
    } else if (g->h == H_BACK) {
        g->noise = 60;
    }
}
static void smash(struct night *g, struct thing *t)
{
    const struct thing_info *k = &thing_info[t->kind];
    int x = t->x >> 8;
    t->state = T_GONE;
    ev(g, k->lands == 0 ? EV_SMASH : k->lands == 1 ? EV_CLATTER : EV_SOFT);
    for (int i = 0; i < MESSES; i++)
        if (!g->mess[i].state) { g->mess[i] = (struct mess){ (int16_t)(x < 8 ? 8 : x > RW - 8 ? RW - 8 : x), t->kind, M_THERE, g->seed ^ (uint32_t)i * 7919u }; break; }
    g->chain = g->chain_t ? g->chain + 1 : 1, g->chain_t = 170;
    if (g->chain > g->best_chain) g->best_chain = g->chain;
    g->broken++, g->charge += 14, g->shake = k->noise + 3;
    if (g->zoom && ++g->zoomed > g->best_zoom) g->best_zoom = g->zoomed;
    score(g, k->points * 10 * (g->chain > 8 ? 8 : g->chain), x, FLOOR - 34);
    if (rnd(g, 3) == 0) cat_says(g, ONE_OF(g, guilty));
    noise(g, k->noise * 9, x);
    tasks_look(g, t->kind);
}
static void topple(struct night *g, struct thing *t, int vx)
{
    t->state = T_FALLS, t->vx = vx, t->vy = -260, t->spin = (int16_t)(vx >= 0 ? 3 + rnd(g, 4) : -3 - rnd(g, 4));
}
static void things_step(struct night *g)
{
    const struct place *p = g->p;
    for (int i = 0; i < p->nthing; i++) {
        struct thing *t = &g->thing[i];
        if (t->state == T_FALLS) {
            t->vy += 56, t->x += t->vx, t->y += t->vy, t->turn = (int16_t)(t->turn + t->spin);
            if (t->x < 8 * 256) t->x = 8 * 256;
            if (t->x > (RW - 8) * 256) t->x = (RW - 8) * 256;
            if (t->y >= FLOOR * 256) t->y = FLOOR * 256, smash(g, t);
        } else if (t->state == T_STANDS) {
            if (t->rock) t->rock--;
            if (!t->vx) continue;
            t->x += t->vx, t->vx = t->vx * 13 / 16;
            if (gabs(t->vx) < 30) t->vx = 0;
            /* what is in the way goes along */
            for (int j = 0; j < p->nthing && t->vx; j++) {
                struct thing *o = &g->thing[j];
                int near = (thing_info[t->kind].w + thing_info[o->kind].w) / 2 - 2, d = (o->x - t->x) >> 8;
                if (j == i || o->state != T_STANDS || o->ledge != t->ledge || d * t->vx <= 0 || gabs(d) >= near) continue;
                o->x = t->x + (d > 0 ? near : -near) * 256, o->rock = 10;
                if (gabs(o->vx) < gabs(t->vx)) o->vx = t->vx;
            }
            if (t->ledge >= 0) {
                const struct ledge *l = &p->ledge[t->ledge];
                if (t->x < l->x0 * 256) topple(g, t, -220);
                else if (t->x > l->x1 * 256) topple(g, t, 220);
            }
        }
    }
    /* and what was pushed over the edge by another */
    for (int i = 0; i < p->nthing; i++) {
        struct thing *t = &g->thing[i];
        if (t->state != T_STANDS || t->ledge < 0) continue;
        const struct ledge *l = &p->ledge[t->ledge];
        if (t->x < l->x0 * 256) topple(g, t, -220);
        else if (t->x > l->x1 * 256) topple(g, t, 220);
    }
}

/* ---- Edwin ---- */
static int under(const struct night *g, int x, int from, int to)        /* what he comes down on between two heights: a ledge, -1 the floor, -2 nothing */
{
    int best = -2, y = 9999;
    for (int k = 0; k < g->p->nledge; k++) {
        const struct ledge *l = &g->p->ledge[k];
        if (x < l->x0 - 5 || x > l->x1 + 5 || l->y * 256 < from || l->y * 256 > to || l->y >= y) continue;
        best = k, y = l->y;
    }
    return best == -2 && to >= FLOOR * 256 ? -1 : best;
}
static bool at_special(const struct night *g)
{
    int x = g->x >> 8, y = g->y >> 8;
    return !g->air && y == g->p->spy && x >= g->p->sp0 - 12 && x <= g->p->sp1 + 12;
}
static bool innocent(const struct night *g) { return g->pose >= P_ANGEL_ && g->pose <= P_NAP_; }
static bool hidden(const struct night *g) { return g->pose == P_BOX_ || g->pose == P_NAP_; }
static void work_on(struct night *g, int n)
{
    if (g->worked) return;
    int was = g->work;
    g->work += n;
    if (g->work / 100 != was / 100) score(g, 50, g->x >> 8, (g->y >> 8) - 50);
    if (g->work < 1000) return;
    g->work = 1000, g->worked = 1;
    static const char *const proud[] = { "My finest work.", "Chicken. My chicken.", "Unrolled. You're welcome.", "'jjjjkkkk;;p' - Sent to ALL.", "Timber! Almost." };
    cat_says(g, proud[g->p->special]);
    score(g, 1000, g->x >> 8, (g->y >> 8) - 50);
    if (g->p->special == SP_SHAKE)
        for (int i = 0; i < g->p->nthing; i++)
            if (g->thing[i].state == T_STANDS && g->thing[i].x < 230 * 256) topple(g, &g->thing[i], (rnd(g, 5) - 2) * 90);
    tasks_look(g, -1);
}
static void crisps_hit(struct night *g)
{
    if (g->crisps >= 3) return;
    g->crisps++, ev(g, EV_BAG);
    if (g->crisps == 3) { noise(g, 22, g->p->crispx), g->charge += 30; cat_says(g, "Ooh. Cheese and onion."); score(g, 100, g->p->crispx, g->p->crispy - 40); }
}
static void swat(struct night *g)               /* his paw lands */
{
    int x = g->x >> 8, y = g->y >> 8, best = 60, at = -1;
    for (int i = 0; i < g->p->nthing; i++) {
        const struct thing *t = &g->thing[i];
        int d = ((t->x >> 8) - x) * g->dir - thing_info[t->kind].w / 2, dy = (t->y >> 8) - y;
        if (t->state != T_STANDS || d < -22 || d > 30 || dy > 6 || dy < -26) continue;
        int far = gabs(d - 10) + gabs(dy);
        if (far < best) best = far, at = i;
    }
    if (g->dot && gabs((g->dotx >> 8) - x - g->dir * 20) < 30 && gabs((g->doty >> 8) - y) < 34) {
        g->dots++, ev(g, EV_DOT), score(g, 150, g->dotx >> 8, (g->doty >> 8) - 20);
        cat_says(g, g->dots == 1 ? "Got it! ...Where is it?" : g->dots == 2 ? "It was RIGHT here." : "One day, dot. One day.");
        g->dotgx = (20 + rnd(g, RW - 40)) * 256, g->dotgy = FLOOR * 256, g->dot -= g->dot > 300 ? 60 : 0;
        tasks_look(g, -1);
        return;
    }
    if (at >= 0) {
        struct thing *t = &g->thing[at];
        t->vx = g->dir * 1000, t->rock = 14, ev(g, EV_SLIDE);
        return;
    }
    if (g->crisps < 3 && gabs(g->p->crispx - x - g->dir * 14) < 28 && gabs(g->p->crispy - y) < 10) crisps_hit(g);
}
static void walk_off(struct night *g)
{
    int x = g->x >> 8;
    if (g->x < 14 * 256) g->x = 14 * 256, g->vx = 0;
    if (g->x > (RW - 14) * 256) g->x = (RW - 14) * 256, g->vx = 0;
    if (g->air || g->ledge < 0) return;
    const struct ledge *l = &g->p->ledge[g->ledge];
    if (x < l->x0 - 5 || x > l->x1 + 5) g->air = 1, g->coyote = 7, g->vy = 0;
}
static void cat_step(struct night *g, int in)
{
    int hit = in & ~g->was, x = g->x >> 8, y = g->y >> 8;
    g->was = in;
    if (g->paw) g->paw--;
    if (g->meow) g->meow--;
    if (g->landed) g->landed--;
    if (g->hair_t) g->hair_t--;
    if (g->zoom && !--g->zoom) cat_says(g, "Right. That's that.");
    if (g->pose == P_TOLD) { if (++g->pose_t > 150) g->pose = P_FREE; g->vx = 0; }
    if (g->pose == P_COUGHS) {
        g->vx = 0;
        if (++g->pose_t % 24 == 12) ev(g, EV_HAIR);
        if (g->pose_t >= 84) g->pose = P_FREE, g->hairball = x + g->dir * 26, g->hairball = g->hairball < 20 ? 20 : g->hairball > RW - 20 ? RW - 20 : g->hairball, g->hair_t = 1200, cat_says(g, "A gift.");
    }
    bool free = g->pose != P_TOLD && g->pose != P_COUGHS;
    /* the innocent look; or, by the bowl, one bite */
    if (free && (in & IN_DOWN) && !g->air && !(in & (IN_LEFT | IN_RIGHT)) && !(hit & IN_JUMP)) {
        g->vx = 0;
        if (g->pose < P_ANGEL_ || g->pose > P_EATS) {
            g->pose_t = 0;
            if (gabs(x - g->p->bowl) < 34 && y == FLOOR && g->bowl == 1) g->pose = P_EATS, g->bites = 0, g->dir = g->p->bowl > x ? 1 : -1;
            else if (g->crisps == 3 && gabs(x - g->p->crispx) < 34 && y == g->p->crispy) g->pose = P_EATS, g->bites = 1, g->dir = g->p->crispx > x ? 1 : -1;
            else if (gabs(x - g->p->box) < 22 && y == FLOOR) g->pose = P_BOX_, g->x = g->p->box * 256, ev(g, EV_SOFT);
            else if (x >= g->p->nap0 && x <= g->p->nap1 && y == g->p->napy && !(g->p->special == SP_KEYS && at_special(g))) g->pose = P_NAP_;
            else g->pose = g->ledge >= 0 && !(g->p->special == SP_KEYS && at_special(g)) ? P_LOAF_ : P_ANGEL_;
        }
        g->pose_t++;
        if (g->pose == P_EATS) {
            if (g->pose_t % 20 == 10) ev(g, g->bites ? EV_CRUNCH : EV_EAT);
            if (!g->bites && g->pose_t >= 50) {
                g->bowl = 2, g->fed++, g->pose = P_ANGEL_, cat_says(g, ONE_OF(g, bites_)), score(g, 300, x, y - 50), tasks_look(g, -1);
            } else if (g->bites && g->pose_t >= 120) {
                g->crisps = 4, g->pose = P_ANGEL_, g->charge = 100, cat_says(g, "Best night of my life."), score(g, 500, x, y - 50), tasks_look(g, -1);
            }
        }
        if (g->pose == P_ANGEL_ && g->p->special == SP_KEYS && at_special(g)) {
            if (g->pose_t % 9 == 0 && !g->worked) ev(g, EV_KEYS);
            work_on(g, 3);
        }
    } else if (free && (g->pose >= P_ANGEL_ && g->pose <= P_EATS)) {
        g->pose = P_FREE, g->pose_t = 0;
    }
    if (g->pose == P_WORKS) g->pose = P_FREE;
    bool can = free && g->pose == P_FREE;
    /* left and right */
    int most = g->zoom ? 1150 : 590, push = g->zoom ? 130 : g->air ? 44 : 62, go = can ? !!(in & IN_RIGHT) - !!(in & IN_LEFT) : 0;
    if (g->paw > 6 && !g->air) go = 0;
    if (go) {
        g->dir = go, g->vx += go * push;
        if (g->vx > most) g->vx = most;
        if (g->vx < -most) g->vx = -most;
        g->still = 0;
    } else {
        g->vx = g->air ? g->vx * 15 / 16 : g->vx * 11 / 16;
        if (gabs(g->vx) < 24) g->vx = 0;
        g->still++;
    }
    g->x += g->vx, g->walked += gabs(g->vx);
    if (!g->air && g->walked > 26 * 256) g->walked = 0, ev(g, EV_STEP);
    walk_off(g);
    /* up and down */
    if (hit & IN_JUMP) g->want_jump = 7;
    if (g->want_jump) g->want_jump--;
    if (g->coyote) g->coyote--;
    if (can && g->want_jump && (!g->air || g->coyote)) {
        if ((in & IN_DOWN) && g->ledge >= 0) g->air = 1, g->vy = 60, g->y += 2 * 256;                   /* down through it */
        else g->air = 1, g->vy = g->zoom ? -1800 : -1690, ev(g, EV_JUMP);
        g->want_jump = g->coyote = 0, g->ledge = -1;
    } else if ((in & IN_DOWN) && (hit & IN_JUMP) && !g->air && g->ledge >= 0 && free) {
        g->pose = P_FREE, g->air = 1, g->vy = 60, g->y += 2 * 256, g->ledge = -1, g->want_jump = 0;
    }
    if (g->air) {
        int from = g->y;
        if (g->vy < -560 && !(in & IN_JUMP)) g->vy = -560;
        g->vy += 62;
        if (g->vy > 1700) g->vy = 1700;
        g->y += g->vy;
        if (g->vy > 0) {
            int on = under(g, g->x >> 8, from, g->y);
            if (on != -2) g->ledge = on, g->air = 0, g->vy = 0, g->y = (on < 0 ? FLOOR : g->p->ledge[on].y) * 256, g->landed = 8, ev(g, EV_LAND);
        }
    }
    x = g->x >> 8, y = g->y >> 8;
    /* the paw */
    if (can && (hit & IN_PAW) && g->paw < 5) g->paw = 16, g->still = 0, ev(g, EV_PAW);
    if (g->paw == 11) swat(g);
    if (can && (in & IN_PAW) && at_special(g) && g->p->special != SP_KEYS && !g->worked && !go) {
        g->pose = P_WORKS, g->vx = 0;
        static const uint8_t rate[] = { 5, 7, 6, 0, 6 }, sound[] = { EV_SCRATCH, EV_SLIDE, EV_ROLL, 0, EV_SCRATCH };
        if (g->t % 12 == 0) ev(g, sound[g->p->special]);
        if (g->t % 24 == 0) noise(g, g->p->special == SP_UNROLL ? 1 : 3, x);
        if (g->p->special == SP_SHAKE) g->shake = 2;
        work_on(g, rate[g->p->special]);
    }
    /* the voice */
    if ((hit & IN_MEOW) && free && !g->meow) {
        g->meow = 50, ev(g, EV_MEOW), cat_says(g, ONE_OF(g, hungry)), g->bored = 0;
        if (man_here(g) && g->h != H_CROSS && g->h != H_SLIPS && g->h != H_POURS && g->bowl != 1) g->fed_now = 1, man_says(g, g->bowl == 2 ? "There's food IN it! Oh, fine." : "All right, all right!");
        else noise(g, 26, x);
    }
    if ((hit & IN_HAIR) && can && !g->air) {
        if (g->hair_t || g->hairball) cat_says(g, "Not ready yet. Hup.");
        else g->pose = P_COUGHS, g->pose_t = 0;
    }
    if (g->charge > 100) g->charge = 100;
    if ((((hit & IN_ZOOM) && g->charge >= 100) || g->t == HOUR * 33 / 60) && free && !g->zoom) {
        g->zoom = 330, g->zoomed = 0, g->charge = 0, ev(g, EV_ZOOM);
        cat_says(g, g->t == HOUR * 33 / 60 ? "3:33. It is TIME." : "ZOOMIES!");
    }
    if (g->zoom)
        for (int i = 0; i < g->p->nthing; i++) {
            struct thing *t = &g->thing[i];
            if (t->state == T_STANDS && gabs((t->x >> 8) - x) < 16 && gabs((t->y >> 8) - y) < 22 && gabs(g->vx) > 500) topple(g, t, g->vx * 3 / 5);
        }
    if (++g->bored > 900 && !g->cat.t && !hidden(g)) g->bored = rnd(g, 300), cat_says(g, ONE_OF(g, hungry)), ev(g, EV_YOWL);
}

/* ---- the red dot: there, and then not ---- */
static void dot_step(struct night *g)
{
    if (!g->dot) {
        if (g->t % 2100 == 900) g->dot = 900, g->dotx = g->dotgx = (60 + rnd(g, RW - 120)) * 256, g->doty = g->dotgy = FLOOR * 256, cat_says(g, "THE DOT.");
        return;
    }
    g->dot--;
    int dx = g->dotgx - g->dotx, dy = g->dotgy - g->doty;
    g->dotx += dx / 14 + (dx > 0) - (dx < 0), g->doty += dy / 14 + (dy > 0) - (dy < 0);
    if (gabs(dx) + gabs(dy) < 600 && rnd(g, 50) == 0) {
        int k = rnd(g, g->p->nledge * 2);
        if (k < g->p->nledge) g->dotgx = (g->p->ledge[k].x0 + rnd(g, g->p->ledge[k].x1 - g->p->ledge[k].x0)) * 256, g->dotgy = g->p->ledge[k].y * 256;
        else g->dotgx = (30 + rnd(g, RW - 60)) * 256, g->dotgy = FLOOR * 256;
    }
}

/* ---- the human ---- */
static int next_mess(const struct night *g)     /* which is nearest, or -1 */
{
    int at = -1, d = 9999;
    for (int i = 0; i < MESSES; i++)
        if (g->mess[i].state && gabs(g->mess[i].x - g->hx) < d) d = gabs(g->mess[i].x - g->hx), at = i;
    return at;
}
static bool man_walk(struct night *g, int to)   /* there yet? */
{
    int d = to - g->hx;
    if (gabs(d) <= 2) return true;
    g->face = d > 0 ? 1 : -1, g->hx += g->face * 2, g->hstep += 2;
    if (g->hstep % 40 == 0) ev(g, EV_THUMP);
    if (g->hairball && gabs(g->hairball - g->hx) < 4) {
        g->hairball = 0, g->h = H_SLIPS, g->ht = 0, g->hairs++, g->hair_t = 600;
        ev(g, EV_SQUELCH), man_says(g, "Eurgh! What IS that?"), score(g, 400, g->hx, FLOOR - 60), tasks_look(g, -1);
    }
    return false;
}
static void watch(struct night *g)              /* what does it look like? */
{
    int x = g->x >> 8;
    if (g->grace) { g->grace--, g->sus = 0; return; }
    bool looks = g->h == H_LOOKS || (x - g->hx) * g->face > -12;
    int d = -2;
    if (hidden(g) || g->h == H_SLIPS || g->h == H_POURS) d = -3;
    else if (!looks) d = -1;
    else if (innocent(g)) {
        d = -1;
        if (g->t % 3 == 0) {
            if (g->pose == P_LOAF_) d = 1;      /* cats are not allowed up there */
            for (int i = 0; i < MESSES; i++)
                if (g->mess[i].state && gabs(g->mess[i].x - x) < 46 && g->h != H_SWEEPS) { d = 2; break; }
        }
    } else if (g->pose == P_EATS && !g->bites) d = -1;
    else if (g->paw || g->pose == P_WORKS) d = 5;
    else if (g->air || g->zoom) d = 2;
    else d = g->vx ? 2 : 1;
    g->sus += d;
    if (g->sus < 0) g->sus = 0;
    if (g->sus < 100) return;
    g->sus = 0, g->strikes++, g->got_him = 1, g->h = H_CROSS, g->ht = 0, g->grace = 320, g->chain = 0, g->zoom = 0;
    g->pose = P_TOLD, g->pose_t = 0, g->face = x > g->hx ? 1 : -1;
    ev(g, EV_CAUGHT), man_says(g, ONE_OF(g, caught)), cat_says(g, ONE_OF(g, pleads));
}
static void man_step(struct night *g)
{
    int m;
    g->ht++;
    int up = g->h == H_WAKES ? g->ht > 40 : g->h >= H_STAIRS, down = g->h >= H_WALKS && g->h <= H_LEAVES;
    g->up_light += up ? (g->up_light < 256) * 32 : -(g->up_light > 0) * 16, g->light += down ? (g->light < 256) * 64 : -(g->light > 0) * 16;
    if (man_here(g)) watch(g);
    switch (g->h) {
    case H_ASLEEP:
        if (g->t % 9 == 0 && g->noise > 0) g->noise--;
        break;
    case H_WAKES:
        if (g->ht == 40) ev(g, EV_CLICK);
        if (g->ht >= 80) g->h = H_STAIRS, g->ht = 0, g->visits++;
        break;
    case H_STAIRS:
        if (g->ht % 26 == 8) ev(g, EV_THUMP);
        if (g->ht >= (g->visits < 5 ? 190 - g->visits * 14 : 120)) {
            g->h = H_WALKS, g->ht = 0, g->hx = g->p->door, g->face = 1, g->goal = 0, g->seen_mess = 0, g->got_him = 0, g->sus = 0, g->fed_now = 0;
            ev(g, EV_CLICK), ev(g, EV_CREAK), man_says(g, ONE_OF(g, sees));
            for (int i = 0; i < MESSES; i++) g->seen_mess += g->mess[i].state != 0;
        }
        break;
    case H_WALKS:
        if (g->fed_now) {
            if (man_walk(g, g->p->bowl - 34)) g->face = 1, g->h = H_POURS, g->ht = 0;
        } else if ((m = next_mess(g)) >= 0 && g->goal < 6) {
            int to = g->mess[m].x + (g->mess[m].x > g->hx ? -30 : 30);
            if (gabs(g->mess[m].x - g->hx) <= 32 || man_walk(g, to < 24 ? g->mess[m].x + 30 : to > RW - 24 ? g->mess[m].x - 30 : to))
                if (g->h == H_WALKS) g->face = g->mess[m].x > g->hx ? 1 : -1, g->h = H_SWEEPS, g->ht = 0, g->goal++;
        } else if (g->goal < 100) {             /* nothing on the floor: well, who is that over there? */
            int cat = g->x >> 8, to = cat > 320 ? cat - 90 : cat + 90;
            if (gabs(cat - g->hx) < 130 || man_walk(g, to)) if (g->h == H_WALKS) g->h = H_LOOKS, g->ht = 0, g->goal = 100;
        }
        break;
    case H_SWEEPS:
        if (g->ht % 22 == 5) ev(g, EV_SWEEP);
        if (g->ht >= 62) {
            for (int i = 0; i < MESSES; i++) if (g->mess[i].state && gabs(g->mess[i].x - g->hx) < 50 && (g->mess[i].x - g->hx) * g->face >= 0) g->mess[i].state = 0;
            g->h = H_WALKS, g->ht = 0;
        }
        break;
    case H_POURS:
        if (g->ht == 20) ev(g, EV_POUR);
        if (g->ht >= 80) g->bowl = 1, g->fed_now = 0, g->h = H_WALKS, g->ht = 0, man_says(g, "There. Happy?");
        break;
    case H_LOOKS:
        if (g->ht == 70 && !g->got_him) man_says(g, ONE_OF(g, trusts));
        if (g->fed_now) g->h = H_WALKS, g->goal = 0;
        else if (g->ht >= 130) {
            g->h = H_LEAVES, g->ht = 0;
            if (!g->got_him && g->seen_mess) {
                g->innocent++, score(g, 250 * g->innocent, g->x >> 8, (g->y >> 8) - 56), ev(g, EV_INNOCENT), cat_says(g, ONE_OF(g, pleads)), tasks_look(g, -1);
            }
        }
        break;
    case H_CROSS:
        if (g->ht >= 150) { if (g->strikes >= 3) g->over = 2; g->h = H_WALKS, g->ht = 0; }
        break;
    case H_SLIPS:
        if (g->ht >= 100) g->h = H_WALKS, g->ht = 0;
        break;
    case H_LEAVES:
        if (g->fed_now) g->h = H_WALKS, g->goal = 0;
        else if (man_walk(g, g->p->door)) if (g->h == H_LEAVES) g->h = H_BACK, g->ht = 0, ev(g, EV_CLICK), ev(g, EV_CREAK);
        break;
    case H_BACK:
        if (g->ht % 30 == 10 && g->ht < 100) ev(g, EV_THUMP);
        if (g->ht >= 130) g->h = H_ASLEEP, g->ht = 0, g->noise = g->noise > 40 ? 40 : 0, ev(g, EV_YAWN), man_says(g, "Zzz...");
        break;
    }
}

static void night_step(struct night *g, int in)
{
    g->nev = 0;
    if (g->over) return;
    g->t++;
    if (g->cat.t) g->cat.t--;
    if (g->man.t) g->man.t--;
    if (g->pop_t) g->pop_t--;
    if (g->task_t) g->task_t--;
    if (g->shake) g->shake--;
    if (g->chain_t && !--g->chain_t) g->chain = 0;
    cat_step(g, in), things_step(g), dot_step(g), man_step(g);
    if (g->t >= HOUR) g->over = 1, ev(g, EV_BELL);
}
