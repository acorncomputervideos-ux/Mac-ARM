/* On the workbench: pictures of the road, without a Ninefold to run it on
 * (original). A careful driver, whose feet are these, does the driving.
 *     prev ART WHAT PICTURES EVERY [FROM] > raw 960x540 BGR0 pictures
 * WHAT: a way through (left and right, as in lrlr), title, radio, where, how,
 * or a place against the clock (its number). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define SPRINT(b, ...) snprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) snprintf(b, n, __VA_ARGS__)
static int cv_sin(int a) { return (int)lrint(4096 * sin((a & 255) * M_PI / 128)); }
static int cv_cos(int a) { return cv_sin(a + 64); }
static int cv_wave(int a) { return (cv_sin(a) + cv_sin(a * 3 / 2 + 40)) / 205; }
#include "art.gen.h"
#include "gfx.h"
#define SCREEN_DOT(c) (c)
#include "letters.h"
#include "road.h"
#include "edition.h"
#include "stage.h"
#include "drive.h"
#include "places.h"
#include "run.h"
#include "screens.h"
static int heard[SO_LAST];
static FILE *noises;                           /* for a film: what is heard, and when */
static int step_;
static void play_sound(int which) { heard[which]++; if (noises && (!G1.demo || which == SO_CHECK)) fprintf(noises, "s %d %d\n", step_, which); }
static void play_music(int which) { (void)which; }
static void rumble(int much, int time) { (void)much, (void)time; }
static void keep(void) {}
static bool ghost_load(int place) { (void)place; return false; }
static void ghost_keep(int place) { (void)place; }

int main(int argc, char **argv)
{
    static uint8_t art[8 << 20];
    FILE *f = fopen(argv[1], "rb");
    if (argc < 5 || !f || !fread(art, 1, sizeof art, f))
        return 1;
    static uint8_t let[3 << 20];
    char name[300];
    snprintf(name, sizeof name, "%.*sletters.bin", (int)strlen(argv[1]) - 7, argv[1]);
    FILE *l = fopen(name, "rb");
    if (!l || !fread(let, 1, sizeof let, l))
        return 1;
    letters_open(let);
    art_data = art;
    tex_open(P_TEX0, 7);
    prefs.seen = 0x3ff;
    const char *what = argv[2];
    int n = atoi(argv[3]), every = atoi(argv[4]), from = argc > 5 ? atoi(argv[5]) : 0, worst = 0;
    to_title();
    if (what[0] == 'l' || (what[0] == 'r' && what[1] != 'a'))
        G1.mode = RUN_, begin();
    else if (what[0] >= '0' && what[0] <= '9')
        G1.mode = CLOCK_, G1.place = atoi(what), begin();
    else
        G1.screen = what[0] == 't' ? S_TITLE : what[0] == 'r' ? S_RADIO : what[0] == 'w' ? S_WHERE : what[0] == 'h' ? S_HOW : S_BOARD;
    if (what[0] == 'a')
        attract(true);
    if (getenv("NOISES"))
        noises = fopen(getenv("NOISES"), "w");
    for (int i = 0; i < n; i++) {
        step_ = i;
        uint32_t k = feet();
        int z = me.pos + CARZ - NEARZ + 200;
        if (G1.screen == S_RUN && z / SEG >= fork_at - 200 && what[MIN(G1.leg, 3)]) {
            int want = (what[G1.leg] == 'r' ? MAX(twin_at(z), 900) : -500) - (me.x >> 8);
            k = (k & ~(uint32_t)(K_LEFT | K_RIGHT)) | (want > 130 ? K_RIGHT : want < -130 ? K_LEFT : 0);
        }
        int place = G1.place, leg = G1.leg, left = G1.clock;
        game_step(k, k & K_LEFT ? -256 : k & K_RIGHT ? 256 : 0, 0);
        if (noises)
            fprintf(noises, "r %d %d\n", i, G1.screen == S_RUN ? me.revs + (me.boosting ? 1000 : 0) : 0);
        worst = MAX(worst, segs);
        if (G1.passed_check != leg && G1.place != place)
            fprintf(stderr, "picture %d: %s, %d seconds left, score %d, %d pieces %d things\n", i, places[G1.place].name, left / 60, me.score, segs, nthings);
        if (i >= from && (i - from) % every == 0) {
            game_draw();
            static uint32_t large[SH * 2][SW * 2];
            for (int y = 0; y < SH * 2; y++)
                for (int x = 0; x < SW * 2; x++)
                    large[y][x] = scr[y / 2][x / 2];
            write_notes(large[0], SW * 2, SW * 2, SH * 2);
            fwrite(large, 1, sizeof large, stdout);
        }
    }
    fprintf(stderr, "screen %d, %s, %d seconds left, took %d.%02d, score %d, tins %d, passed %d, spins %d, best combo %d, wardens %d, heard", G1.screen, places[G1.place].name, G1.clock / 60, G1.took / 60, G1.took % 60 * 100 / 60, me.score, me.tins, me.passed, me.spins, me.best_combo, prefs.wardens);
    for (int i = 1; i < SO_LAST; i++)
        fprintf(stderr, " %d", heard[i]);
    fprintf(stderr, "\n");
    return 0;
}
