#pragma once
/*
 * Someone to play against (original). It looks for balls that will go,
 * tries each several ways in its head with the same laws as the real table,
 * and takes the one that leaves it best placed; if nothing will go it looks
 * for a stroke that leaves the other nothing. Then its hand shakes, more or
 * less, by who it is. think() does a little at a time.
 */
#include "apps/cue/rules.h"

struct person { const char *name, *about; int shake, looks, nerve; };  /* shake: FULL / 65536ths, at the worst; looks: strokes it tries */
static const struct person people[] = {
    { "Doris", "Here for the sherry", 420, 6, 60 },
    { "Little Barry", "Has watched it on television", 270, 10, 90 },
    { "The Major", "Plays every Thursday", 165, 18, 130 },
    { "Nan Pickles", "Never trust her with a safety", 95, 30, 150 },
    { "Midnight Mick", "Owns the hall", 50, 48, 175 },
    { "The Professor", "Does it with a slide rule", 18, 80, 220 },
};
enum { PEOPLE = ARRAY_SIZE(people) };

struct shot { int32_t a; int v, side, up; };
struct idea { struct shot s; int ball, pocket, ease; };
static struct mind {
    int stage;                          /* 0 idle, 1 pots, 2 safeties, 3 done */
    struct idea idea[24];
    int n, at, tries, looks;
    struct shot best;
    int64_t value;
    int32_t hx, hy;                     /* where to put the ball in hand */
    bool pots, pass;
} mind;

/* How easy is this pot, of 1000? 0: it won't go. The aim comes back in *a. */
static int ease_of(const struct rack *k, int32_t cx, int32_t cy, int i, int p, int32_t *a, int64_t *run_)
{
    const struct ball *b = &k->b[i];
    int64_t px = tb.pocket[p].x, py = tb.pocket[p].y, mx, my;
    if (p % 3 == 1) {
        py = p < 3 ? tb.h + 6 * MM : -6 * MM;
    } else {                            /* the middle of the mouth */
        px = px > tb.w / 2 ? tb.w - 8 * MM : 8 * MM, py = p < 3 ? tb.h - 8 * MM : 8 * MM;
    }
    int64_t dx = px - b->x, dy = py - b->y, d = MAX(q_len(dx, dy), 1);
    if (p % 3 == 1 && q_abs(dy) * 100 < d * 50)
        return 0;
    mx = b->x - dx * 2 * tb.r / d, my = b->y - dy * 2 * tb.r / d;
    if (mx < tb.r - MM || my < tb.r - MM || mx > tb.w - tb.r + MM || my > tb.h - tb.r + MM)
        return 0;
    int64_t ax = mx - cx, ay = my - cy, l = MAX(q_len(ax, ay), 1);
    int64_t full = (ax * (dx * 1000 / d) + ay * (dy * 1000 / d)) / l;  /* the cosine of the cut */
    if (full < 230)
        return 0;
    if (!clear_way(k, b->x, b->y, (int32_t)px, (int32_t)py, i, 0) || !clear_way(k, cx, cy, (int32_t)mx, (int32_t)my, 0, i))
        return 0;
    if (a)
        *a = q_angle(ay, ax);
    if (run_)
        *run_ = l + d;
    int64_t wide = p % 3 == 1 ? 700 + 300 * (q_abs(dy) * 100 / d - 50) / 50 : 1000;
    int64_t far = 1000ll * tb.w / (tb.w + 2 * d + l);
    return (int)MAX(full * far / 1000 * wide / 1000, 1);
}
static int chances(const struct rack *k, int *ball)     /* the easiest pot there is for the one to play, by the rules as they stand */
{
    int best = 0;
    for (int i = 1; i < k->n; i++) {
        if (!ball_on(i))
            continue;
        for (int p = 0; p < 6; p++) {
            int e = ease_of(k, k->b[0].x, k->b[0].y, i, p, 0, 0);
            if (snooker() && g.phase == ON_COLOUR)
                e = e * (20 + worth(i)) / 27;
            if (e > best) {
                best = e;
                if (ball)
                    *ball = i;
            }
        }
    }
    return best;
}

/* What is this stroke worth to who plays it? Tried on the real rules, then all is put back. */
static int64_t judge(const struct shot *s, bool *potted)
{
    static struct game keep;
    uint32_t seed = q_seed;
    int me = g.turn;
    keep = g;
    strike(&g.k, s->a, s->v, s->side, s->up);
    run(&g.k);
    game_settle();
    int64_t v;
    if (g.over)
        v = g.winner == me ? 1000000 : -1000000;
    else if (g.foul)
        v = -4000 - g.foul * 400 - (g.hand == 1 ? 3000 : 0) - chances(&g.k, 0);
    else if (g.turn == me)
        v = 3000 + (g.score[me] - keep.score[me]) * (snooker() ? 90 : 0) + chances(&g.k, 0) * 3 + g.potted * 20;
    else
        v = -chances(&g.k, 0) * 2 + (snookered() ? 700 : 0);
    *potted = g.turn == me && !g.foul && !(g.over && g.winner != me);
    g = keep;
    q_seed = seed;
    return v;
}
static void consider(const struct shot *s)
{
    bool pots;
    int64_t v = judge(s, &pots);
    if (v > mind.value) {
        mind.value = v;
        mind.best = *s;
        mind.pots = pots;
    }
}

static void find_ideas(void)
{
    const struct ball *c = &g.k.b[0];
    mind.n = 0;
    for (int i = 1; i < g.k.n; i++) {
        if (!ball_on(i))
            continue;
        for (int p = 0; p < 6; p++) {
            struct idea d = { .ball = i, .pocket = p };
            int64_t run_ = 0;
            d.ease = ease_of(&g.k, c->x, c->y, i, p, &d.s.a, &run_);
            if (!d.ease)
                continue;
            d.s.v = (int)MIN(700 + run_ / MM * 900 / 1000 * 1000 / MAX(d.ease, 250) / 2, 4200);
            if (snooker() && g.phase == ON_COLOUR)
                d.ease = d.ease * (20 + worth(i)) / 27;
            int at = mind.n < (int)ARRAY_SIZE(mind.idea) ? mind.n++ : (int)ARRAY_SIZE(mind.idea) - 1;
            if (at == (int)ARRAY_SIZE(mind.idea) - 1 && mind.idea[at].ease > d.ease)
                continue;
            while (at > 0 && mind.idea[at - 1].ease < d.ease)
                mind.idea[at] = mind.idea[at - 1], at--;
            mind.idea[at] = d;
        }
    }
}
static void place_ball(void)            /* ball in hand: a few places, the best chance */
{
    int best = -1, tries = g.opening ? 0 : 60;
    mind.hx = g.k.b[0].x, mind.hy = g.k.b[0].y;
    for (int n = 0; n < tries; n++) {
        int32_t x, y;
        if (snooker())
            x = (int32_t)(line_at() - q_rand(dee())), y = tb.h / 2 - dee() + q_rand(2 * dee());
        else
            x = tb.r + q_rand(g.hand == 2 ? tb.w / 4 : tb.w - 2 * tb.r), y = tb.r + q_rand(tb.h - 2 * tb.r);
        if (!may_place(x, y))
            continue;
        g.k.b[0].x = x, g.k.b[0].y = y;
        int c = chances(&g.k, 0);
        if (c > best)
            best = c, mind.hx = x, mind.hy = y;
    }
    g.k.b[0].x = mind.hx, g.k.b[0].y = mind.hy;
}

static void think_begin(int who)
{
    memset(&mind, 0, sizeof mind);
    mind.value = INT64_MIN;
    mind.looks = people[who].looks;
    if (g.may_pass && !g.free_ball && !g.hand && chances(&g.k, 0) < 120) {
        mind.pass = true;
        mind.stage = 3;
        return;
    }
    if (g.hand)
        place_ball();
    mind.hx = g.k.b[0].x, mind.hy = g.k.b[0].y;
    if (g.opening) {                    /* the break: snooker's thin and home again, pool's into the thick of it */
        const struct ball *c = &g.k.b[0];
        int to = snooker() ? (g.kind == G_SIX ? 6 : 15) : 1;
        if (snooker())
            for (int i = 1; i < 16; i++)
                if (g.k.b[i].on && g.k.b[i].x >= g.k.b[to].x - MM && g.k.b[i].y < g.k.b[to].y)
                    to = i;
        const struct ball *b = &g.k.b[to];
        int64_t off = snooker() ? -(2 * tb.r * 85ll / 100) : 0;
        mind.best = (struct shot){ q_angle(b->y + off - c->y, b->x - c->x), snooker() ? 2900 : 7600, snooker() ? 70 : 0, snooker() ? 30 : 20 };
        mind.stage = 3;
        return;
    }
    find_ideas();
    mind.stage = 1;
}
/* One stroke tried. True when it has made up its mind. */
static bool think(void)
{
    static const struct { short v, side, up; } way[] = {        /* v: of 100 */
        { 100, 0, 0 }, { 100, 0, -90 }, { 100, 0, 80 }, { 145, 0, 0 }, { 80, 0, 0 }, { 145, 0, -110 }, { 145, 0, 90 }, { 190, 0, -40 }, { 120, 70, 30 }, { 120, -70, 30 } };
    if (mind.stage == 1) {
        int per = MIN(3 + mind.looks / 8, (int)ARRAY_SIZE(way));
        if (mind.at < mind.n * per && mind.tries < mind.looks) {
            const struct idea *d = &mind.idea[mind.at / per];
            struct shot s = d->s;
            int w = mind.at++ % per;
            mind.tries++;
            s.v = MIN(s.v * way[w].v / 100, 6500), s.side = way[w].side, s.up = way[w].up;
            consider(&s);
            return false;
        }
        mind.at = 0;
        mind.stage = mind.pots ? 3 : 2;
    }
    if (mind.stage == 2) {              /* somewhere safe, or out of a snooker */
        int most = 24 + mind.looks * 2;
        if (mind.at < most || (mind.value < -4000 && mind.at < most + 160)) {
            const struct ball *c = &g.k.b[0];
            int to = 0, seen = 0;
            for (int i = 1; i < g.k.n; i++)
                if (ball_on(i) && q_rand(++seen) == 0)
                    to = i;
            struct shot s = { .v = 700 + q_rand(3300), .side = q_rand(3) ? 0 : q_rand(161) - 80, .up = q_rand(161) - 80 };
            if (to && mind.at < most) {
                const struct ball *b = &g.k.b[to];
                int64_t dx = b->x - c->x, dy = b->y - c->y, d = MAX(q_len(dx, dy), 1), off = (int64_t)(q_rand(361) - 180) * tb.r / 100;
                s.a = q_angle(dy + dx * off / d, dx - dy * off / d);
            } else {
                s.a = q_rand(FULL);
                s.v = 1500 + q_rand(3500);
            }
            mind.at++;
            consider(&s);
            return false;
        }
        mind.stage = 3;
    }
    return true;
}
static struct shot take_aim(int who)    /* what the hand makes of it */
{
    struct shot s = mind.best;
    const struct person *p = &people[who];
    s.a += q_bell(p->shake * (FULL / 65536)) / 2;
    s.v += s.v * q_bell(p->shake) / 2600;
    s.v = MAX(s.v, 200);
    return s;
}
