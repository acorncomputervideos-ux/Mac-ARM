/* Route One's football (apps/routeone/soccer.h) by itself: whole matches
 * between the computer's teams, then with anything at all pressed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, checks;
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
#include "apps/routeone/soccer.h"
static long said[32], chips[2], firm[2], first[2], wobbled, pens_in[2], pens_out[2], pen_kicks;
static struct { int x, y; } was[MEN];
static void so_sound(int id) { CHECK(id >= SO_WHISTLE && id <= SO_MEOW, "sound %d", id); }
static void so_said(int what, int side, int who) { CHECK(what > 0 && what < 32 && side >= -1 && side < 2 && who >= -1 && who < MEN, "said %d %d %d", what, side, who); said[what]++; if (what == SAY_IN || what == SAY_MISSED) { if (so.chip) { chips[what == SAY_MISSED]++; if (so.cheek[side] == 1 && so.s[side].pad >= 0) first[what == SAY_MISSED]++; } else firm[what == SAY_MISSED]++; } if (what == SAY_LEGS) wobbled++; if (what == SAY_IN) pens_in[side]++; if (what == SAY_MISSED) pens_out[side]++; }
static void holds(void)
{
    int off = 0;
    for (int i = 0; i < MEN; i++) {
        struct man *m = &so.m[i];
        int in = m->x > PL ? m->x - PL : -m->x, before = was[i].x > PL ? was[i].x - PL : -was[i].x;
        bool inside = in > 20 * Q && in < 200 * Q && so_abs(m->y - MID) < GOAL_W, outside = before > 20 * Q && !(before < 200 * Q && so_abs(was[i].y - MID) < GOAL_W);
        CHECK(!(inside && outside && so_far(m->x - was[i].x, m->y - was[i].y) < 300 * Q), "man %d went through the net", i);
        was[i].x = m->x, was[i].y = m->y;
        off += m->off;
        CHECK(m->x >= -400 * Q && m->x <= PL + 400 * Q && m->y >= -400 * Q && m->y <= PW + 400 * Q && m->z >= 0 && m->z < 400 * Q, "man %d at %d %d %d", i, m->x / Q, m->y / Q, m->z / Q);
        CHECK(so_abs(m->vx) < 500 && so_abs(m->vy) < 500, "speed");
    }
    CHECK(off <= 6, "sent off");
    CHECK(so.b.x > -600 * Q && so.b.x < PL + 600 * Q && so.b.y > -600 * Q && so.b.y < PW + 600 * Q && so.b.z >= 0 && so.b.z < 9000 * Q, "ball %d %d %d", so.b.x / Q, so.b.y / Q, so.b.z / Q);
    CHECK(so.b.owner >= -1 && so.b.owner < MEN && so.cur[0] >= 0 && so.cur[0] < 11 && so.cur[1] >= 11 && so.cur[1] < 22, "who");
}
static void penalty(void)
{
    if (so.phase == PH_SHOOTOUT && so.kicked == 90) {                   /* both sides: at the right-hand goal, with a keeper in it */
        struct man *k = &so.m[!so.taker_side * 11];
        pen_kicks++;
        CHECK(team_of(so.taker) == so.turn && so.taker_side == so.turn, "man %d takes a penalty for side %d", so.taker, so.turn);
        CHECK(so_abs(so.s[0].pens - so.s[1].pens) <= 1, "out of turn");
        CHECK(k->act == A_MOVE || k->act == A_DIVE_L || k->act == A_DIVE_R || k->act == A_WOBBLE, "the keeper is busy: act %d", k->act);
        CHECK(so.b.vx > 0, "side %d kicks its penalty away from the goal", so.taker_side);
        CHECK(k->x > PL - 200 * Q && so_abs(k->y - MID) < GOAL_W, "no keeper for side %d's penalty: %d %d", so.taker_side, k->x / Q, k->y / Q);
    }
}
static void team(int s, int r, int pad) { so.s[s] = (struct side_of){ .pace = (uint8_t)r, .skill = (uint8_t)r, .shot = (uint8_t)r, .tackle = (uint8_t)r, .keeper = (uint8_t)r, .shape = (uint8_t)(rand() % SHAPES), .pad = (int8_t)pad }; }
int main(int argc, char **argv)
{
    int games = argc > 1 ? atoi(argv[1]) : 40, from = argc > 2 ? atoi(argv[2]) : 0;
    long goals = 0, shots = 0, on = 0, corners = 0, fouls = 0, cards = 0, steps = 0, dead = 0, strong = 0, weak = 0, mine = 0, drawn = 0;
    srand((unsigned)from + 5);
    for (int g = 0; g < games; g++) {
        int kind = g % 4, a = kind == 1 ? 9 : 6, b = kind == 1 ? 4 : 6;         /* 0: even; 1: uneven; 2, 3: anything pressed */
        team(0, a, kind >= 2 ? 0 : -1), team(1, b, kind == 3 ? 1 : -1);
        so_new((uint32_t)(g + from * 1000), 150, g / 4 % 4, g & 8, g % 3 == 0);
        int in0 = 0, in1 = 0;
        long n = 0;
        for (; so.phase != PH_OVER && n < 60 * 60 * 30; n++) {
            if (kind >= 2 && rand() % 9 == 0) in0 = rand() & 255;
            if (kind == 3 && rand() % 9 == 0) in1 = rand() & 255;
            so_step(in0, in1);
            if (so.phase != PH_PLAY) dead++;
            if (n % 8 == 0) holds();
            penalty();
        }
        steps += n;
        CHECK(so.phase == PH_OVER, "game %d never over: phase %d", g, so.phase);
        CHECK(!so.knockout || so.champion >= 0, "a cup match has to be won");
        if (kind < 2) for (int s = 0; s < 2; s++) goals += so.s[s].score, shots += so.s[s].shots, on += so.s[s].on, corners += so.s[s].corners, fouls += so.s[s].fouls, cards += so.s[s].cards;
        if (kind == 1) strong += so.champion == 0, weak += so.champion == 1, drawn += so.champion < 0;
        if (argc > 3 && kind < 2) printf("%d-%d  shots %d-%d on %d-%d corners %d-%d fouls %d-%d had %u%%\n", so.s[0].score, so.s[1].score, so.s[0].shots, so.s[1].shots, so.s[0].on, so.s[1].on, so.s[0].corners, so.s[1].corners, so.s[0].fouls, so.s[1].fouls, 100 * so.s[0].had / (so.s[0].had + so.s[1].had + 1));
    }
    for (int g = 0; g < 12; g++) {              /* nothing but penalties */
        team(0, 6, -1), team(1, 6, -1);
        so_new((uint32_t)(g + 77 + from * 1000), 150, g % 4, true, false);
        for (int n = g * 20; n > 0; n--) so_step(0, 0);
        so.half = 3, so.turn = g & 1, next_penalty();
        for (int n = 0; so.phase != PH_OVER && n < 60 * 60 * 6; n++) { so_step(0, 0); penalty(); if (n % 8 == 0) holds(); }
        CHECK(so.phase == PH_OVER && so.champion >= 0, "penalties %d: no winner", g);
    }
    for (int mode = 0; mode < 3; mode++) {      /* a person: always shooting; always chipping; always wobbling in goal */
        long a = chips[0] + firm[0], b = chips[1] + firm[1], c0 = chips[0], c1 = chips[1], t0 = pens_in[1], t1 = pens_out[1];
        for (int g = 0; g < 60; g++) {
            team(0, 6, 0), team(1, 6, -1);
            so_new((uint32_t)(g + 300 + from * 1000), 150, 2, true, false);
            so.half = 3, so.turn = 0, next_penalty();
            for (int n = 0; so.phase != PH_OVER && n < 60 * 60 * 6; n++) {
                int in = 0;
                if (so.turn == 0) in = mode == 1 ? (so.dead % 40 > 20 ? IN_LOB : 0) : (g & 1 ? IN_U : IN_D) | (so.dead % 60 > 30 ? IN_SHOOT : 0);
                else in = (so.s[1].pens & 1 ? IN_U : IN_D) | (mode == 2 ? IN_PASS : 0);
                so_step(in, 0), penalty();
                if (n % 8 == 0) holds();
            }
            CHECK(so.phase == PH_OVER, "a person's penalties %d.%d never end", mode, g);
        }
        printf("a person %s: all pens in %ld out %ld; chips in %ld out %ld; the other side in %ld out %ld\n", mode == 1 ? "chips" : mode == 2 ? "wobbles" : "shoots", chips[0] + firm[0] - a, chips[1] + firm[1] - b, chips[0] - c0, chips[1] - c1, pens_in[1] - t0, pens_out[1] - t1);
        if (mode == 1) CHECK(chips[0] - c0 > 60 && chips[1] - c1 > 40, "a chip should be a gamble");
        if (mode == 1) CHECK(first[0] > 40 && first[1] > 3, "the first chip: %ld in, %ld out", first[0], first[1]);
    }
    CHECK(wobbled > 20, "nobody's legs wobble");
    int k = games / 2 ? games / 2 : 1;
    printf("routeone: %d checks, %d bad; a match: %.1f goals, %.1f shots, %.1f on target, %.1f corners, %.1f fouls, %.2f cards; stopped %ld%%; stronger wins %ld, loses %ld, draws %ld\n", checks, bad, (double)goals / k, (double)shots / k, (double)on / k, (double)corners / k, (double)fouls / k, (double)cards / k, 100 * dead / steps, strong, weak, drawn);
    printf("said: goal %ld own %ld throw %ld offside %ld save %ld post %ld wide %ld pen %ld tackle %ld red %ld shootout %ld in %ld missed %ld cat %ld\n", said[SAY_GOAL], said[SAY_OWN], said[SAY_THROW], said[SAY_OFFSIDE], said[SAY_SAVE], said[SAY_POST], said[SAY_WIDE], said[SAY_PEN], said[SAY_TACKLE], said[SAY_RED], said[SAY_SHOOTOUT], said[SAY_IN], said[SAY_MISSED], said[SAY_CAT]);
    printf("shoot-out kicks %ld: side 0 %ld in %ld out, side 1 %ld in %ld out\n", pen_kicks, pens_in[0], pens_out[0], pens_in[1], pens_out[1]);
    if (pen_kicks > 60) CHECK(pens_in[0] * 4 > pens_out[0] && pens_in[1] * 4 > pens_out[1], "one side cannot score its penalties");
    (void)mine;
    return bad != 0;
}
