/* New Balls Please (apps/tennis/tennis.h) by itself: the scoring by the
 * book, whole matches between the computer's players, and anything pressed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, checks;
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
#ifdef TENNIS_SHOW
#include "apps/tennis/game.h"
static void play_sound(int id) { CHECK(id >= SO_HIT && id <= SO_MEOW, "sound %d", id); }
static void play_music(int id) { (void)id; }
static void keep(void) { }
#else
#include "apps/tennis/tennis.h"
static int whys[10], marks;
static void tn_sound(int id) { CHECK(id >= SO_HIT && id <= SO_MEOW, "sound %d", id); }
static void tn_mark(int x, int y) { CHECK(tn_abs(x) < 1300 && tn_abs(y) < 2000, "mark"); marks++; }
static void tn_said(void) { whys[tn.why]++; }
#endif
static void holds(void)
{
    for (int i = 0; i < 2; i++) {
        struct player *p = &tn.p[i];
        CHECK(tn_abs(p->x) <= 760 * Q && p->y * up_to(i) >= 90 * Q && p->y * up_to(i) <= 1560 * Q, "player %d at %d, %d", i, p->x / Q, p->y / Q);
        CHECK(p->swing >= 0 && p->swing <= SWING, "swing");
    }
    CHECK(tn.b.z >= 0 && tn.b.z < 3000 * Q && tn_abs(tn.b.x) < 1400 * Q && tn_abs(tn.b.y) < 2100 * Q, "ball %d %d %d", tn.b.x / Q, tn.b.y / Q, tn.b.z / Q);
    CHECK(tn.pts[0] < 60 && tn.games[0] <= tn.to_games + 1 && tn.games[1] <= tn.to_games + 1, "score");
}
#ifndef TENNIS_SHOW
static void points(const char *s) { for (; *s; s++) point_to(*s == 'b'); }
static long match(int a, int b, int ka, int kb, int court, uint32_t seed)
{
    tn_new(seed, a, b, ka, kb, court, 3, 1), tn.quick = 1;
    long n = 0;
    for (; tn.phase != P_OVER && n < 60 * 60 * 90; n++) { tn_step(0, 0); if (n % 16 == 0) holds(); }
    CHECK(tn.phase == P_OVER, "never over");
    return n;
}
int main(int argc, char **argv)
{
    int part = argc > 1 ? atoi(argv[1]) : 0;
    if (part != 2) {                                    /* the book */
        tn_new(1, 0, 1, 1, 1, 0, 6, 2);
        int s0 = tn.server;
        points("aaa"); CHECK(tn.pts[0] == 3 && tn.games[0] == 0, "40-0");
        points("bbb"); CHECK(tn.pts[0] == 3 && tn.pts[1] == 3, "deuce");
        points("a"); CHECK(tn.pts[0] == 4, "advantage"); points("b"); CHECK(tn.pts[0] == 3 && tn.pts[1] == 3, "deuce again");
        points("bb"); CHECK(tn.games[1] == 1 && tn.pts[0] == 0 && tn.server != s0, "game");
        points("aaaa" "bbbb" "aaaa" "bbbb" "aaaa" "bbbb" "aaaa" "bbbb" "aaaa"); CHECK(tn.games[0] == 5 && tn.games[1] == 5, "5-5");
        points("aaaa"); CHECK(tn.games[0] == 6 && !tn.played, "6-5"); points("bbbb"); CHECK(tn.tie, "tie-break");
        int first = serving(); points("a"); CHECK(serving() != first, "then the other"); points("b"); CHECK(serving() != first, "for two"); points("a"); CHECK(serving() == first, "and back");
        points("bababababab"); CHECK(tn.tie && tn.pts[0] == 7 && tn.pts[1] == 7, "seven all: %d %d", tn.pts[0], tn.pts[1]);
        int sv = tn.server; points("aa"); CHECK(tn.sets[0] == 1 && tn.was[0][0] == 7 && tn.was[0][1] == 6 && !tn.tie && tn.server != sv, "7-6");
        points("bbbbbbbbbbbbbbbbbbbbbbbb"); CHECK(tn.sets[1] == 1 && tn.was[1][1] == 6 && tn.was[1][0] == 0, "0-6");
        for (int i = 0; i < 23; i++) CHECK(!point_to(0), "not yet");
        CHECK(point_to(0) && tn.champion == 0, "match");
        int win[LEVELS + 1] = { 0 }; long all = 0, pts = 0, rally = 0, dbl = 0, ace = 0;
        for (int g = 0; g < 60; g++) {                  /* better players win more */
            int lo = 1 + g % 3, hi = lo + 1, flip = g & 1;
            all += match(0, 0, flip ? hi : lo, flip ? lo : hi, g % COURTS, 100u + (uint32_t)g * 7);
            if ((tn.champion == 0) == flip) win[lo]++;
            pts += tn.total[0] + tn.total[1], rally += tn.longest, dbl += tn.doubles[0] + tn.doubles[1], ace += tn.aces[0] + tn.aces[1];
        }
        printf("tennis: 60 matches of %ld seconds and %ld points; longest rallies %ld strokes; %ld aces, %ld double faults; of 20 each the better won %d, %d, %d\n", all / 3600, pts / 60, rally / 60, ace, dbl, win[1], win[2], win[3]);
        printf("tennis: out %d net %d twice %d ace %d double %d fault %d let %d\n", whys[WHY_OUT], whys[WHY_NET], whys[WHY_TWICE], whys[WHY_ACE], whys[WHY_DOUBLE], whys[WHY_FAULT], whys[WHY_LET]);
        for (int i = 1; i < 4; i++) CHECK(win[i] >= 11, "level %d", i);
        for (int i = WHY_OUT; i <= WHY_LET; i++) CHECK(whys[i], "never %d", i);
        CHECK(whys[WHY_TWICE] * 7 > pts, "too few winners");
    }
    if (part != 1) {
        int by[PEOPLE] = { 0 };
        for (int g = 0; g < 56; g++) {                  /* everybody plays everybody */
            int a = g / 7, b = (a + 1 + g % 7) % PEOPLE;
            match(a, b, 4, 4, g % COURTS, 9000u + (uint32_t)g);
            by[tn.champion ? b : a]++;
        }
        printf("tennis: of 14 each:"); for (int i = 0; i < PEOPLE; i++) printf(" %s %d%s", people[i].name, by[i], i < PEOPLE - 1 ? "," : "\n");
        CHECK(by[7] >= 8, "Edwin %d", by[7]);
        srand(3);
        int hits = 0, points = 0;
        for (int g = 0; g < 14; g++) {                  /* anything pressed, and somebody who tries */
            tn_new((uint32_t)g, g % 8, 7 - g % 8, 0, g % 3 ? 1 : 0, g % COURTS, 2, 1), tn.quick = 1;
            int in = 0, in2 = 0;
            for (int n = 0; n < 60000 && tn.phase != P_OVER; n++) {
                if (rand() % 9 == 0) in = rand() & 127 & rand(), in2 = rand() & 127 & rand();
                if (g > 6) {                            /* runs to it and swings when it's near */
                    int mx = 0, when = 0;
                    in = 0;
                    if (tn.phase == P_WAIT) in = n % 30 == 0 ? IN_DRIVE : 0;
                    else if (tn.phase == P_TOSS) in = tn.b.vz < 0 && tn.b.z < 268 * Q ? IN_DRIVE : 0;
                    else if (may_hit(0) || (tn.b.fresh && tn.b.by)) {
                        if (meet(0, &mx, &when)) in = (mx > tn.p[0].x + 40 * Q ? IN_R : mx < tn.p[0].x - 40 * Q ? IN_L : 0) | (tn.p[0].goal > tn.p[0].y + 20 * Q ? IN_D : tn.p[0].goal < tn.p[0].y - 20 * Q ? IN_U : 0) | (when > 0 && when < 11 ? IN_DRIVE : 0);
                    }
                }
                int r = tn.rally;
                tn_step(in, in2);
                if (g > 6 && tn.rally > r && tn.b.by == 0) hits++;
                if (n % 5 == 0) holds();
            }
            if (g > 6) points += tn.total[0] + tn.total[1];
        }
        printf("tennis: a person hit %d balls back in %d points\n", hits, points);
        CHECK(hits > points, "nobody can hit it");
    }
    printf("tennis: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
#ifdef TENNIS_SHOW
static const char *dir;
static void shot(const char *name)
{
    static uint8_t row[SW * 2 * 3];
    char p[300];
    game_draw();
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6 %d %d 255\n", SW * 2, SH * 2);
    for (int y = 0; y < SH * 2; y++) {
        for (int x = 0; x < SW * 2; x++) for (int k = 0; k < 3; k++) row[x * 3 + k] = (uint8_t)(scr[y / 2][x / 2] >> (16 - 8 * k));
        fwrite(row, 1, sizeof row, f);
    }
    fclose(f);
}
static void run(int in, int n) { for (int i = 0; i < n; i++) { game_step(in, 0); if (i % 40 == 0) game_draw(), holds(); } }
int main(int argc, char **argv)
{
    static uint8_t art[6 << 20];
    FILE *f = fopen(argv[1], "rb");
    size_t n = fread(art, 1, sizeof art, f);
    fclose(f);
    CHECK(art_open(art, (uint32_t)n), "the art");
    dir = argc > 2 ? argv[2] : 0;
    game_first(), run(0, 500), shot("title");
    run(IN_DRIVE, 1), run(0, 2);
    CHECK(ui.screen == U_MENU, "menu");
    shot("menu");
    for (int r = 0; r < ROWS - 1; r++) for (int k = 0; k < 19; k++) game_click(80 + k * 12, row_y(r) + 3), game_draw();
    char name[20];
    for (int c = 0; c < COURTS; c++) {
        prefs.game = G_WATCH, prefs.who[0] = (uint8_t)c, prefs.who[1] = (uint8_t)(7 - c), prefs.level = 4, prefs.court = (uint8_t)c, prefs.games = 0, prefs.sets = c & 1;
        start_game(), tn.quick = 1;
        int rally = 0, said = 0;
        for (int i = 0; i < 400000 && tn.phase != P_OVER; i++) {
            game_step(0, 0);
            if (i % 40 == 0) game_draw(), holds();
            if (tn.rally == 5 && !rally && tn.p[0].swing == 9) rally = 1, sprintf(name, "c%dr", c), shot(name);
            if (tn.phase == P_DONE && tn.wait == 30 && said++ == c) sprintf(name, "c%dd", c), shot(name);
        }
        CHECK(tn.phase == P_OVER, "over: court %d phase %d wait %d rally %d points %d %d games %d %d sets %d live %d ball %d %d %d", c, tn.phase, tn.wait, tn.rally, tn.total[0], tn.total[1], tn.games[0], tn.games[1], tn.played, tn.b.live, tn.b.x / Q, tn.b.y / Q, tn.b.z / Q);
        run(0, 110);
        if (!c) shot("stats");
        run(IN_DRIVE, 1);
        CHECK(ui.screen == U_MENU, "and back");
    }
    prefs.game = G_CUP, prefs.who[0] = 3, start_game(), prefs.stage = 3;    /* the cup, with a little help */
    CHECK(ui.screen == U_CUP, "the cup");
    run(0, 20), shot("cup");
    for (int m = 0; m < 9 && ui.screen != U_TROPHY; m++) {
        run(0, 1), run(IN_DRIVE, 1);
        CHECK(ui.screen == U_PLAY && tn.p[1].kind >= 1 && tn.p[1].kind <= LEVELS, "match %d", m);
        if (!m) run(0, 60), shot("serve");
        point_to(0);
        for (int k = 0; k < 6 && tn.champion < 0; k++) for (int j = 0; j < 4 && tn.champion < 0; j++) point_to(m == 0);
        tn.phase = P_OVER, tn_said();
        run(0, 100), run(IN_DRIVE, 1);
    }
    CHECK(ui.screen == U_TROPHY && prefs.cups == 1 && !prefs.stage, "the trophy");
    run(0, 120), shot("trophy"), run(IN_DRIVE, 1);
    CHECK(ui.screen == U_MENU, "after it"); escape(); CHECK(ui.screen == U_TITLE, "title");
    printf("tennis: %d checks while drawing, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
