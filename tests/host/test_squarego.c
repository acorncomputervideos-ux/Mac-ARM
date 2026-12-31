/* Square Go (apps/squarego/fight.h) by itself: every move lands, every guard
 * holds, the computer's players fight one another, and anything pressed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, checks;
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
#ifndef SQUARE_SHOW
#include "apps/squarego/art.gen.h"
#include "apps/squarego/fight.h"
static int says[8], sounds[40];
static void fg_sound(int id) { CHECK(id >= SO_WHIFF && id <= SO_LAST, "sound %d", id); sounds[id - 200]++; }
static void fg_bang(int k, int x, int y, int what) { CHECK(k >= 0 && k <= B_SPLAT && x > -80 && x < WIDE + 80 && y > -20 && y < 260 && what < 4, "bang %d %d %d", k, x, y); }
static void fg_said(int w) { says[w]++; }
#else
#include "apps/squarego/game.h"
static void play_sound(int id) { CHECK(id >= SO_WHIFF && id <= SO_LAST, "sound %d", id); }
static void play_music(int id) { CHECK(id >= 0 && id <= MU_LAST, "music %d", id); }
static void keep(void) { }
#endif
static void holds(void)
{
    for (int i = 0; i < 2; i++) {
        struct man *p = &fg.m[i];
        CHECK(p->x >= EDGE * Q - 400 && p->x <= (WIDE - EDGE) * Q + 400 && p->y >= 0 && p->y < 225 * Q, "man %d at %d, %d", i, p->x / Q, p->y / Q);
        CHECK(p->dignity >= 0 && p->dignity <= FULL && p->huff >= 0 && p->huff <= FULL && p->pose < POSES && p->state <= S_LOSE && p->move < MOVES, "man %d: %d %d pose %d", i, p->dignity, p->huff, p->pose);
        CHECK(p->beat < 7, "beat");
    }
    CHECK(fg.cam >= 0 && fg.cam <= (WIDE - 384) * Q, "camera");
}
#ifndef SQUARE_SHOW
static void step(int a, int b) { fg_step(a, b); holds(); }
static void ready(int a, int b, int gap) { fg_new(7, a, b, 0, 0, 0, 2); while (fg.phase != R_FIGHT) step(0, 0); fg.m[0].x = (240 - gap / 2) * Q, fg.m[1].x = (240 + gap - gap / 2) * Q; }
static int lost(int in, int theirs, int n) { int d = fg.m[1].dignity; for (int i = 0; i < n; i++) step(i < 2 ? in : in & 15, theirs); return d - fg.m[1].dignity; }
static long match(int a, int b, int ka, int kb, int place, uint32_t seed)
{
    fg_new(seed, a, b, ka, kb, place, 2);
    long n = 0;
    while (fg.phase != R_OVER && n < 60 * 600) step(0, 0), n++;
    CHECK(fg.phase == R_OVER, "%s and %s never finish", people[a].name, people[b].name);
    return n;
}
int main(int argc, char **argv)
{
    int part = argc > 1 ? atoi(argv[1]) : 0;
    if (part != 2) {
        for (int w = 0; w < PEOPLE; w++) {
            const char *n = people[w].name;
            /* what each blow does at arm's length, to one who only stands there and to one who guards */
            struct { int in, low; } blow[] = { { IN_LIGHT, 0 }, { IN_HEAVY, 0 }, { IN_D | IN_LIGHT, 1 }, { IN_D | IN_HEAVY, 1 } };
            for (int k = 0; k < 4; k++) {
                ready(w, 0, 44); int d = lost(blow[k].in, 0, 50); CHECK(d > 15 && d < 130, "%s blow %d: %d", n, k, d);
                ready(w, 0, 44); d = lost(blow[k].in, IN_R | (blow[k].low ? IN_D : 0), 50); CHECK(d == 0, "%s blow %d guarded: %d", n, k, d);
                if (blow[k].low) { ready(w, 0, 44); d = lost(blow[k].in, IN_R, 50); CHECK(d > 15, "%s low blow, high guard", n); }
            }
            ready(w, 0, 34); int d = lost(IN_R | IN_LIGHT, IN_R, 90); CHECK(d > 60, "%s throws one who guards: %d", n, d);
            ready(w, 0, 90); d = lost(IN_SPECIAL, 0, 120); CHECK(d > 20, "%s, %s: %d", n, people[w].na, d);
            ready(w, 0, people[w].b == M_RISE ? 44 : 60); d = lost(IN_R | IN_SPECIAL, 0, 60); CHECK(d > 20, "%s, %s: %d", n, people[w].nb, d);
            ready(w, 0, 110); fg.m[0].huff = FULL; d = lost(IN_HUFF, 0, 260); CHECK(d > 130 && d < 420, "%s, %s: %d", n, people[w].nbig, d); CHECK(fg.m[0].huff < FULL, "spent");
            printf("square go: %-8s reaches %d with a jab, %d with the big one; the special takes %d\n", n, reach_of(w, F_JAB1), reach_of(w, F_BIG2), d);
            ready(w, 0, 110); fg.m[0].huff = FULL; d = lost(IN_HUFF, IN_R, 260); CHECK(d < 90, "%s, %s guarded: %d", n, people[w].nbig, d);
            ready(w, 0, 200); d = fg.m[0].huff; lost(IN_HUFF, 0, 60); CHECK(fg.m[0].huff > d + 100, "a huff");
            /* from the air, over a low guard */
            bool over = false; for (int when = 18; when < 30; when += 4) for (int gap = 60; gap < 130; gap += 10) { ready(w, 0, gap); int was = fg.m[1].dignity; for (int i = 0; i < 60; i++) step(i < 3 ? IN_U | IN_R : i == when ? IN_HEAVY : 0, IN_R | IN_D); over |= was > fg.m[1].dignity; }
            CHECK(over, "%s from the air", n);
            /* nobody is held for ever: the best to be had from one opening */
            int most = 0;
            srand((unsigned)w + 5);
            for (int g = 0; g < 1500; g++) {
                ready(w, 0, 40);
                int d0 = fg.m[1].dignity;
                static const uint8_t bits[] = { IN_LIGHT, IN_HEAVY, IN_SPECIAL, IN_D | IN_LIGHT, IN_D | IN_HEAVY, IN_R | IN_SPECIAL };
                int cur = 0;
                for (int i = 0; i < 260; i++) {
                    if (i % 6 == 0) cur = bits[rand() % 6];
                    step(i % 6 < 2 ? cur : cur & 15, 0);
                    if (i > 12 && fg.m[1].state == S_FREE) break;
                }
                if (d0 - fg.m[1].dignity > most) most = d0 - fg.m[1].dignity;
            }
            CHECK(most > 120 && most < 480, "%s's best run takes %d", n, most);
        }
        ready(0, 0, 60); fg.clock = 2, fg.m[1].dignity = 900; for (int i = 0; i < 200; i++) step(0, 0); CHECK(fg.wins[0] == 1, "time");
        ready(0, 0, 60); fg.clock = 2; for (int i = 0; i < 200; i++) step(0, 0); CHECK(fg.wins[0] == 0 && fg.wins[1] == 0 && fg.round == 1, "a draw");
    }
    if (part != 1) {
        int by[PEOPLE] = { 0 }, win[LEVELS + 1] = { 0 }; long all = 0, blows = 0; int games = 0, best = 0;
        for (int g = 0; g < 48; g++) {                  /* the better player wins more */
            int lo = 1 + g % 3, flip = g & 1;
            match(g / 6, g / 6, flip ? lo + 1 : lo, flip ? lo : lo + 1, g % 8, 50u + (uint32_t)g * 13);
            if ((fg.champion == 0) == flip) win[lo]++;
        }
        for (int a = 0; a < PEOPLE; a++) for (int b = 0; b < PEOPLE; b++) if (a != b) for (int k = 0; k < 3; k++) {
            all += match(a, b, 3, 3, (a + b) % 8, 900u + (uint32_t)(a * 64 + b * 8 + k)), games++;
            by[fg.champion ? b : a]++, blows += fg.blows[0] + fg.blows[1];
            if (fg.best[0] > best) best = fg.best[0];
        }
        printf("square go: %d matches of %ld seconds, %ld blows; longest run %d; of 16 each the better won %d, %d, %d\nsquare go: of 42 each:", games, all / games / 60, blows / games, best, win[1], win[2], win[3]);
        for (int i = 0; i < PEOPLE; i++) printf(" %s %d%s", people[i].name, by[i], i < PEOPLE - 1 ? "," : "\n"), CHECK(by[i] >= 10 && by[i] <= 32, "%s wins %d", people[i].name, by[i]);
        for (int i = 1; i < LEVELS; i++) CHECK(win[i] >= 10, "level %d", i);
        for (int i = 0; i <= SO_LAST - 200; i++) if (i != SO_CLICK - 200 && i != SO_PICK - 200) CHECK(sounds[i], "never heard %d", i + 200);
        srand(9);
        for (int g = 0; g < 40; g++) {                  /* anything at all */
            fg_new((uint32_t)g, g % 8, (g / 8 + g) % 8, 0, g % 3 ? g % 5 : 0, g % 8, 2);
            int in = 0, in2 = 0;
            for (int n = 0; n < 9000 && fg.phase != R_OVER; n++) { if (rand() % 6 == 0) in = rand() & rand() & 255, in2 = rand() & rand() & 255; step(in, in2); }
        }
    }
    printf("square go: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
#ifdef SQUARE_SHOW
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
static void run(int in, int n) { for (int i = 0; i < n; i++) { game_step(in, 0); if (ui.t % 23 == 0) game_draw(), holds(); } }
int main(int argc, char **argv)
{
    static uint8_t art[8 << 20];
    FILE *f = fopen(argv[1], "rb");
    size_t n = fread(art, 1, sizeof art, f);
    fclose(f);
    CHECK(art_open(art, (uint32_t)n), "the art");
    int part = argc > 2 ? atoi(argv[2]) : 0;            /* 1, 2: half the tours each; 3: the rest */
    dir = argc > 3 ? argv[3] : 0;
    game_first(), run(0, 260), shot("title");
    run(IN_LIGHT, 1), run(0, 30);
    CHECK(ui.screen == U_MENU, "menu"), shot("menu");
    for (int r = 0; r < ROWS - 1; r++) for (int k = 0; k < 13; k++) game_click(80 + k * 16, row_y(r) + 3), game_draw();
    char name[20];
    for (int w = part == 2 ? 4 : part == 3 ? PEOPLE : 0; w < (part == 1 ? 4 : PEOPLE); w++) {                  /* the whole tour, with each of them */
        to_menu(), prefs.game = G_TOUR, prefs.stage = 0, prefs.level = 1, prefs.rounds = 0;
        run(0, 2), run(IN_HEAVY, 1), run(0, 1);
        CHECK(ui.screen == U_CHOOSE, "choose");
        prefs.who[0] = (uint8_t)w, run(0, 5);
        if (w == 0) shot("choose");
        run(IN_LIGHT, 1), run(0, 40);
        for (int m = 0; m < PEOPLE - 1; m++) {
            CHECK(ui.screen == U_VERSUS && fg.m[1].who != w && (m < 6 || w == EDWIN || fg.m[1].who == EDWIN), "fight %d of %d", m, w);
            if (w == 2 && m < 3) sprintf(name, "versus%d", m), shot(name);
            run(0, 20), run(IN_LIGHT, 1), run(0, 1);
            CHECK(ui.screen == U_PLAY, "on");
            fg.m[0].kind = 4;
            int shots = 0;
            for (int i = 0; i < 30000 && ui.screen == U_PLAY; i++) {
                run(0, 1);
                if (w == m && shots < 2 && (fg.m[0].state == S_MOVE || fg.m[1].state == S_FLY) && fg.stop > 4) sprintf(name, "f%d%d", w, shots++), shot(name);
                if (w == m && fg.flash == 20) sprintf(name, "g%d", w), shot(name);
                if (fg.phase == R_FIGHT && fg.t > 900) fg.m[1].dignity = 1;
            }
            CHECK(ui.screen == U_AFTER, "after");
            run(0, 60);
            if (w == 3 && m < 2) sprintf(name, "after%d", m), shot(name);
            if (fg.champion) { m--; run(IN_LIGHT, 1), run(0, 1); continue; }
            run(IN_LIGHT, 1), run(0, 1);
        }
        CHECK(ui.screen == U_END, "the end");
        run(0, 130);
        if (w % 3 == 1) sprintf(name, "end%d", w), shot(name);
        run(IN_LIGHT, 1), run(0, 1);
    }
    CHECK(prefs.crowns == (part == 3 ? 0 : part ? 4 : PEOPLE), "crowns %d", prefs.crowns);
    if (part == 1 || part == 2) goto done;
    to_menu(), prefs.game = G_TWO, run(0, 2), run(IN_LIGHT, 1), run(0, 2);
    game_step(IN_R, IN_D), game_step(0, 0), run(0, 4), shot("two");
    game_step(IN_LIGHT, IN_HEAVY), run(0, 60);
    CHECK(ui.screen == U_VERSUS && !fg.m[0].kind && !fg.m[1].kind, "two of them");
    run(0, 260), CHECK(ui.screen == U_PLAY, "on"), escape(), CHECK(ui.paused, "paused"), shot("paused"), to_menu();
    srand(4);
    for (int i = 0; i < 24000; i++) {                   /* leaned upon */
        int a = rand() & rand() & 255, b = rand() & rand() & 255;
        game_step(a, b);
        if (rand() % 40 == 0) game_click(rand() % SW, rand() % SH);
        if (rand() % 900 == 0) escape();
        if (i % 24 == 0) game_draw(), holds();
    }
done:
    printf("square go: %d checks while drawing, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
