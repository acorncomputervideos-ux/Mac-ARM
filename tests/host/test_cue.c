/* Green Baize's and Corner Pocket's table, rules and players (apps/cue). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#define ksnprintf snprintf
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a)[0])
#include "apps/cue/player.h"
static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static struct rack lone(int n) { struct rack k = { .n = n, .first = -1 }; return k; }
static double mm(int64_t v) { return (double)v / MM; }

static void sums(void)
{
    for (int i = 0; i < 2000; i++) {
        int32_t a = q_rand(FULL);
        double t = a * 2 * M_PI / FULL;
        CHECK(fabs(q_sin(a) / 1073741824.0 - sin(t)) < 1e-6, "sine of %d", a);
        int64_t r = 1000000 + q_rand(200000000);
        int32_t b = q_angle((int64_t)(r * sin(t)), (int64_t)(r * cos(t))), d = abs(((b - a + FULL * 3 / 2) & (FULL - 1)) - FULL / 2);
        CHECK(d < 12, "angle of %d is %d", a, b);
    }
}
static void laws(void)
{
    table_for(G_SNOOKER);
    struct rack k = lone(2);
    k.b[0] = (struct ball){ .x = 700 * MM, .y = tb.h / 2, .on = 1 };
    strike(&k, 0, 1000, 0, 102);        /* struck to roll at once */
    CHECK(abs(k.b[0].sx - k.b[0].vx) < MMS(20), "a natural roll");
    run(&k);
    double want = 1000.0 * 1000 / (2 * 74);     /* v squared over 2a: 6757 mm, and there are cushions */
    CHECK(k.rails >= 1 && k.rails <= 3 && want > 6000, "%d cushions", k.rails);
    /* a full stop, a screw back and a follow through */
    double end[3];
    for (int n = 0; n < 3; n++) {
        k = lone(2);
        k.b[0] = (struct ball){ .x = 1000 * MM, .y = 889 * MM, .on = 1 };
        k.b[1] = (struct ball){ .x = 1400 * MM, .y = 889 * MM, .on = 1 };
        strike(&k, 0, 2200, 0, n == 0 ? 0 : n == 1 ? -110 : 110);
        for (int i = 0; i < STEPS * 1; i++)
            step(&k);
        end[n] = mm(k.b[0].x);
        CHECK(k.first == 1, "it met the other");
    }
    CHECK(end[1] < 1250 && end[1] < end[0] - 60, "screw: %.0f, stun %.0f", end[1], end[0]);
    CHECK(end[2] > 1450 && end[2] > end[0] + 60, "follow: %.0f, stun %.0f", end[2], end[0]);
    /* a half-ball stroke sends the other off at 30 degrees, and the two part at a right angle */
    k = lone(2);
    k.b[0] = (struct ball){ .x = 1000 * MM, .y = 700 * MM, .on = 1 };
    k.b[1] = (struct ball){ .x = 1300 * MM, .y = 700 * MM + tb.r, .on = 1 };
    strike(&k, 0, 2000, 0, 0);
    while (k.first < 0)
        step(&k);
    double t = atan2(k.b[1].vy, k.b[1].vx) * 180 / M_PI, u = atan2(k.b[0].vy, k.b[0].vx) * 180 / M_PI;
    CHECK(fabs(t - 30) < 0.4, "half ball: %.2f degrees", t);
    CHECK(t - u > 82 && t - u < 92, "apart by %.1f degrees", t - u);
    /* side makes a ball come off a cushion to that side */
    double out[3];
    for (int n = 0; n < 3; n++) {
        k = lone(1);
        k.b[0] = (struct ball){ .x = 2400 * MM, .y = 500 * MM, .on = 1 };
        strike(&k, FULL / 4, 1800, (n - 1) * 110, 0);
        while (!k.rails)
            step(&k);
        for (int i = 0; i < 100; i++)
            step(&k);
        out[n] = mm(k.b[0].x) - 2400;
    }
    CHECK(out[0] < -40 && fabs(out[1]) < 1 && out[2] > 40, "side: %.0f %.0f %.0f", out[0], out[1], out[2]);
    /* nothing gains strength, nothing overlaps, nothing leaves the table: wild strokes */
    for (int kind = 0; kind < G_KINDS; kind++)
        for (int n = 0; n < 40; n++) {
            game_begin(kind, 1);
            strike(&g.k, q_rand(FULL), 500 + q_rand(9500), q_rand(257) - 128, q_rand(257) - 128);
            double was = 1e30;
            int s = 0;
            for (; !still(&g.k) && s < STEPS * 40; s++) {
                step(&g.k);
                double e = 0;
                for (int i = 0; i < g.k.n; i++) {
                    struct ball *b = &g.k.b[i];
                    e += pow(b->vx, 2) + pow(b->vy, 2) + 0.4 * (pow(b->sx, 2) + pow(b->sy, 2) + pow(b->sz, 2));
                    CHECK(!b->on || (b->x > -60 * MM && b->x < tb.w + 60 * MM && b->y > -60 * MM && b->y < tb.h + 60 * MM), "ball %d is out", i);
                }
                CHECK(e <= was * 1.0001 + 1e4, "strength from nowhere: %g then %g", was, e);
                was = e;
            }
            CHECK(s < STEPS * 40, "it never stopped");
            for (int i = 0; i < g.k.n; i++)
                for (int j = 0; j < i; j++)
                    if (g.k.b[i].on && g.k.b[j].on)
                        CHECK(mm(q_len(g.k.b[i].x - g.k.b[j].x, g.k.b[i].y - g.k.b[j].y)) > mm(2 * tb.r) - 0.7, "%d and %d overlap", i, j);
        }
    /* a straight pot into each pocket goes in */
    for (int kind = G_SNOOKER; kind <= G_EIGHT; kind += 2) {
        table_for(kind);
        for (int p = 0; p < 6; p++)
            for (int off = -12; off <= 12; off += 6) {
                k = lone(2);
                double px = mm(tb.pocket[p].x), py = mm(tb.pocket[p].y), cx = mm(tb.w) * (p % 3 == 1 ? .5 : p % 3 ? .75 : .25), cy = mm(tb.h) / 2;
                px += off * (p % 3 == 1 ? 1 : 0.7), py += off * (p % 3 == 1 ? 0 : (p == 0 || p == 5) ? 0.7 : -0.7);
                double d = hypot(px - cx, py - cy);
                k.b[1] = (struct ball){ .x = (int32_t)(cx * MM), .y = (int32_t)(cy * MM), .on = 1 };
                k.b[0] = (struct ball){ .x = (int32_t)((cx - (px - cx) / d * 250) * MM), .y = (int32_t)((cy - (py - cy) / d * 250) * MM), .on = 1 };
                strike(&k, q_angle(k.b[1].y - k.b[0].y, k.b[1].x - k.b[0].x), 1800, 0, -60);
                run(&k);
                CHECK(k.down & 2, "table %d: pocket %d, %d mm off: not in, ends %.0f %.0f", kind, p, off, mm(k.b[1].x), mm(k.b[1].y));
            }
        k = lone(2);                    /* and a bad one doesn't */
        k.b[1] = (struct ball){ .x = tb.w / 4, .y = tb.h / 2, .on = 1 };
        k.b[0] = (struct ball){ .x = tb.w / 4 + 300 * MM, .y = tb.h / 2, .on = 1 };
        strike(&k, FULL / 2, 1500, 0, -60);
        run(&k);
        CHECK(!k.down, "no pocket there");
    }
}

static void stroke(int first, uint32_t down)    /* as if it had been played */
{
    strike(&g.k, 0, 1, 0, 0);
    g.k.b[0].vx = g.k.b[0].vy = g.k.b[0].sx = g.k.b[0].sy = g.k.b[0].sz = 0;
    g.k.first = first, g.k.down = down, g.k.after = 1;
    for (int i = 0; i < g.k.n; i++)
        if (down >> i & 1)
            g.k.b[i].on = 0;
    game_settle();
}
#define B(i) (1u << (i))
static void rules(void)
{
    strcpy(g.name[0], "A"), strcpy(g.name[1], "B");
    g.starts = 0;
    game_begin(G_SNOOKER, 1);
    CHECK(ball_on(3) && !ball_on(BLACK) && points_left() == 147, "%d", points_left());
    for (int i = 1; i <= 15; i++) {     /* a hundred and forty-seven */
        stroke(i, B(i));
        CHECK(g.phase == ON_COLOUR && g.turn == 0 && ball_on(BLACK), "red %d", i);
        stroke(BLACK, B(BLACK));
        CHECK(g.k.b[BLACK].on && g.brk == i * 8, "black after red %d: %d", i, g.brk);
    }
    for (int i = YELLOW; i <= BLACK; i++) {
        CHECK(g.phase == ON_LAST && ball_on(i) && !ball_on(i == BLACK ? 1 : i + 1), "colour %d", i);
        stroke(i, B(i));
    }
    CHECK(g.over && g.score[0] == 147 && g.winner == 0 && g.best[0] == 147, "147: %d", g.score[0]);
    game_begin(G_SNOOKER, 1);
    g.turn = 0;
    stroke(BLACK, 0);
    CHECK(g.foul == 7 && g.score[1] == 7 && g.turn == 1 && g.may_pass, "black first: %d", g.foul);
    game_pass();
    CHECK(g.turn == 0 && !g.may_pass, "play again");
    stroke(1, B(1) | B(2));
    CHECK(g.score[0] == 2 && g.phase == ON_COLOUR, "two reds");
    stroke(BLUE, B(PINK));
    CHECK(g.foul == 6 && g.k.b[PINK].on && g.phase == ON_RED && g.turn == 1, "pink for blue: %d", g.foul);
    stroke(3, B(0));
    CHECK(g.foul == 4 && g.hand == 2 && g.turn == 0 && may_place(g.k.b[0].x, g.k.b[0].y), "in off");
    stroke(-1, 0);
    CHECK(g.foul == 4, "a miss");
    g.free_ball = 1;                    /* a free ball counts as a red */
    int was = g.score[g.turn];
    stroke(GREEN, B(GREEN));
    CHECK(!g.foul && g.score[g.turn] == was + 1 && g.k.b[GREEN].on && g.phase == ON_COLOUR, "free ball");
    /* all square on the black: it is put back */
    game_begin(G_SIX, 1);
    CHECK(points_left() == 75, "six reds: %d", points_left());
    for (int i = 1; i < BLACK; i++)
        g.k.b[i].on = 0;
    g.phase = ON_LAST, g.last = BLACK, g.turn = 0, g.score[0] = 10, g.score[1] = 17;
    stroke(BLACK, B(BLACK));
    CHECK(!g.over && g.k.b[BLACK].on && g.hand == 2 && ball_on(BLACK), "level");
    g.turn = 0;
    stroke(-1, 0);
    CHECK(g.over && g.winner == 1, "a foul on the black");
    /* eight ball */
    game_begin(G_EIGHT, 1);
    g.turn = 0;
    stroke(1, B(3));
    CHECK(g.turn == 0 && !g.group[0], "the break settles nothing");
    stroke(10, B(10));
    CHECK(g.turn == 0 && g.group[0] == 2 && g.group[1] == 1 && !ball_on(8) && !ball_on(1) && ball_on(9), "stripes");
    stroke(1, 0);
    CHECK(g.foul && g.turn == 1 && g.hand == 1, "the wrong one");
    stroke(1, B(11));
    CHECK(!g.foul && g.turn == 0, "one of theirs");
    for (int i = 9; i < 16; i++)
        g.k.b[i].on = 0;
    CHECK(ball_on(8), "the eight");
    struct game keep = g;
    stroke(8, B(8));
    CHECK(g.over && g.winner == 0, "won");
    g = keep;
    stroke(8, B(8) | B(0));
    CHECK(g.over && g.winner == 1, "lost, by the cue ball");
    game_begin(G_EIGHT, 1);
    g.turn = 0;
    stroke(1, 0), g.turn = 0;
    stroke(1, B(8));
    CHECK(g.over && g.winner == 1, "too soon");
    /* nine ball */
    game_begin(G_NINE, 2);
    g.turn = 0;
    stroke(1, 0);
    CHECK(g.turn == 1, "nothing down");
    stroke(1, B(4));
    CHECK(g.turn == 1 && ball_on(1) && !ball_on(2), "a combination");
    stroke(2, B(9));
    CHECK(g.foul && g.k.b[9].on && !g.over, "the nine comes back");
    stroke(1, B(9));
    CHECK(g.over && g.winner == 0 && !g.match_over, "and wins");
}

static void matches(int kind, int a, int b, int frames, uint32_t seed)
{
    int who[2] = { a, b }, strokes = 0, fouls = 0, pots = 0, tries = 0, top = 0, wins[2] = { 0, 0 };
    clock_t t0 = clock();
    long thought = 0;
    q_seed = seed;
    for (int f = 0; f < frames; f++) {
        g.starts = (int8_t)(f & 1);
        game_begin(kind, 1);
        int n = 0;
        for (; !g.over && n < 900; n++) {
            int me = who[g.turn], turn = g.turn;
            think_begin(me);
            while (!think())
                thought++;
            CHECK(!g.hand || may_place(g.k.b[0].x, g.k.b[0].y), "placed badly");
            if (mind.pass) {
                game_pass();
                continue;
            }
            bool tried = mind.pots;
            struct shot s = take_aim(me);
            strike(&g.k, s.a, s.v, s.side, s.up);
            run(&g.k);
            game_settle();
            strokes++, fouls += g.foul > 0, tries += tried;
            pots += tried && (g.turn == turn || g.over) && !g.foul;
        }
        CHECK(g.over, "a frame that never ends: %d %d", g.score[0], g.score[1]);
        if (g.over)
            wins[g.winner]++;
        top = MAX(top, MAX(g.best[0], g.best[1]));
    }
    printf("%s, %s and %s: %d-%d, %d strokes, %d fouls, %d of %d pots, best break %d; %.2f ms a thought\n", (const char *[]){ "snooker", "six reds", "eight ball", "nine ball" }[kind],
           people[a].name, people[b].name, wins[0], wins[1], strokes, fouls, pots, tries, top, (clock() - t0) * 1000.0 / CLOCKS_PER_SEC / (thought + 1));
}
int main(int argc, char **argv)
{
    sums();
    laws();
    rules();
    if (argc > 1) {
        matches(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), 77);
    } else {
        matches(G_SIX, 5, 1, 2, 5);
        matches(G_EIGHT, 4, 2, 3, 6);
        matches(G_NINE, 3, 0, 3, 7);
    }
    printf("test_cue: %d checks, %d failures\n", checks, bad);
    return bad != 0;
}
