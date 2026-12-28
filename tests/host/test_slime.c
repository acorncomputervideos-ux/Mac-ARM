/* Slime and Punishment (apps/slime/snails.h) by itself: whole games between
 * the computer's snails on many landscapes, games where anything at all is
 * pressed, and each weapon tried. With SLIME_SHOW,
 * "art.bin FROM TO [DIR]" plays the places drawn, and saves pictures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef SLIME_SHOW
#include "apps/slime/game.h"
#else
#include "apps/slime/snails.h"
#endif
static int bad, checks, sounds[64];
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
#ifdef SLIME_SHOW
static void play_sound(int id) { CHECK(id >= SO_LAUNCH && id <= SO_CLICK, "sound %d", id); sounds[id - SO_LAUNCH]++; }
static void play_music(int id) { (void)id; }
static void keep(void) { }
#else
static void gn_sound(int id) { CHECK(id >= SO_LAUNCH && id <= SO_CLICK, "sound %d", id); sounds[id - SO_LAUNCH]++; }
#endif
#ifndef SLIME_SHOW
static void gn_dug(int x, int y, int r) { (void)x, (void)y, (void)r; }
static void gn_puff(int what, int x, int y, int n) { (void)what, (void)x, (void)y, (void)n; }
static int says[SAYS];
static void gn_say(int who, int what) { CHECK(who >= 0 && who < SNAILS, "who"); says[what]++; }
#endif
static void holds(const char *when)
{
    CHECK(gn.team < TEAMS && gn.who < SNAILS && gn.phase <= T_OVER && gn.power <= 100, "%s: turn", when);
    for (int i = 0; i < SNAILS; i++)
        if (alive(i)) {
            struct snail *s = &gn.s[i];
            CHECK(s->x > -4000 * Q && s->x < 5000 * Q && s->y > -4000 * Q && s->y < (WH + 40) * Q, "%s: snail %d at %d, %d", when, i, s->x / Q, s->y / Q);
            CHECK(s->hp >= 0 && s->hp <= 200, "%s: health %d", when, s->hp);
            CHECK(s->state != S_STAND || !body(s->x / Q, s->y / Q) || gn.phase != T_PLAY, "%s: snail %d in the ground", when, i);
        }
    for (int t = 0; t < TEAMS; t++)
        for (int w = 0; w < WEAPONS; w++)
            CHECK(gn.t[t].ammo[w] >= -1 && gn.t[t].ammo[w] < 12, "%s: ammo", when);
}
static bool fresh(uint32_t seed, int a, int b, int c, int d, int per)
{
    int k[4] = { a, b, c, d };
    for (int i = 0; i < 4; i++) gn.t[i].kind = (uint8_t)k[i];
    gn.per = (uint8_t)per, gn.health = 100, gn.secs = 45;
    for (int i = 0; i < 20; i++) {
        gn_new(seed + (uint32_t)i * 977, 0);
        if (gn_begin()) return true;
    }
    return false;
}
#ifndef SLIME_SHOW
int main(int argc, char **argv)
{
    int part = argc > 1 ? atoi(argv[1]) : 0, wins[KINDS] = { 0 }, draws = 0;
    long all = 0, longest = 0, turns = 0;
    if (part < 2)
        for (int g = 0; g < 60; g++) {                  /* the computer against itself */
            CHECK(fresh(1000 + (uint32_t)g * 31, K_EASY, K_CRAFTY, g % 2 ? K_CLEVER : 0, g % 3 ? 0 : K_EASY, 2 + g % 3), "game %d: nowhere to stand", g);
            long n = 0;
            for (; gn.phase != T_OVER && n < 60 * 60 * 60; n++) { gn_step(0); if (n % 20 == 0) holds("computers"); }
            CHECK(gn.phase == T_OVER, "game %d never ends (phase %d, turn %d)", g, gn.phase, gn.turns);
            if (gn.winner >= 0) wins[gn.t[gn.winner].kind]++; else draws++;
            all += n, turns += gn.turns;
            if (n > longest) longest = n;
        }
    if (part < 2) {
        printf("slime: 60 games of %ld minutes and %ld turns, the longest %ld; won: easy %d, clever %d, crafty %d, nobody %d\n", all / 3600 / 60, turns / 60, longest / 3600, wins[K_EASY], wins[K_CLEVER], wins[K_CRAFTY], draws);
        CHECK(wins[K_CRAFTY] > wins[K_EASY] * 2, "crafty isn't");
        for (int i = 0; i < SAYS; i++) CHECK(says[i], "never says %d", i);
    }
    if (part != 1) {
        srand(7);
        int seen = 0;
        for (int g = 0; g < 25; g++) {                  /* anything pressed */
            fresh(90000 + (uint32_t)g, K_PERSON, 1 + g % 4, g & 1, 0, 1 + g % 4);
            int in = 0;
            for (int n = 0; n < 40000 && gn.phase != T_OVER; n++) {
                if (rand() % 14 == 0) in = rand() & 127 & rand();
                if (rand() % 60 == 0) choose(rand() % WEAPONS);
                if (rand() % 200 == 0) gn_change();
                if (rand() % 90 == 0) gn.t[gn.team].fuse = (uint8_t)(1 + rand() % 5);
                if (rand() % 90 == 0) gn.tx = rand() % WW, gn.ty = rand() % gn.water;
                gn_step(in), seen |= 1 << gn.phase;
                if (n % 7 == 0) holds("anything");
            }
        }
        CHECK(seen == 255, "phases %x", seen);
        /* each weapon, by hand, at a snail put in front */
        for (int w = 0; w < WEAPONS; w++) {
            fresh(5, K_PERSON, K_PERSON, 0, 0, 1);
            memset(land, 0, sizeof land);
            for (int y = 300; y < WH; y++) memset(land[y], 1, WW);
            for (int i = 0; i < SHOTS; i++) gn.shot[i].on = 0;
            for (int i = 0; i < PARCELS; i++) gn.box[i].on = 0;
            int a = gn.who, b = a < PER ? PER : 0;
            gn.s[a].x = 400 * Q, gn.s[b].x = 418 * Q, gn.s[a].y = gn.s[b].y = 299 * Q, gn.s[a].dir = 1, gn.s[a].aim = 0, gn.wind = 0;
            gn_step(0), gn_step(1), gn_step(0), gn_step(0);
            CHECK(gn.phase == T_PLAY, "ready");
            choose(w);
            int ammo = gn.t[gn.team].ammo[w];
            gn.tx = w == W_MAIL ? 200 : 418, gn.ty = 280;
            if (w == W_TROWEL) gn.s[a].aim = 40;
            for (int n = 0; n < 3000 && gn.turns == 1 && gn.phase != T_OVER; n++) gn_step(n % 40 < (w == W_CABBAGE ? 2 : 6) && n > 3 ? IN_FIRE : 0);
            bool hit = gn.s[b].hp < 100 || gn.s[b].state == S_DEAD || (w == W_MALLET);
            if (w == W_MAIL) CHECK(gn_abs(gn.s[a].x / Q - 200) < 3, "the post: %d", gn.s[a].x / Q);
            else if (w == W_LETTUCE) CHECK(gn.s[a].hp == 140, "lunch %d", gn.s[a].hp);
            else if (w == W_SHELL) CHECK(gn.s[a].armour, "the shell");
            else if (w == W_TROWEL) CHECK(gn.s[a].y / Q > 310, "dug to %d", gn.s[a].y / Q);
            else CHECK(hit, "%s does nothing", arms[w].name);
            CHECK(ammo < 0 || gn.t[a / PER].ammo[w] == ammo - 1, "%s: used %d of %d", arms[w].name, gn.t[a / PER].ammo[w], ammo);
        }
        /* a fall into the water */
        fresh(5, 1, 1, 0, 0, 1);
        gn.s[gn.who].x = 5 * Q, gn.s[gn.who].y = 100 * Q;
        memset(land, 0, sizeof land);
        for (int n = 0; n < 600; n++) gn_step(0);
        CHECK(gn.winner == -2 && gn.phase == T_OVER, "both drowned: nobody wins (%d)", gn.winner);
    }
    printf("slime: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
#ifdef SLIME_SHOW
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
static void run(int in, int n) { for (int i = 0; i < n; i++) { game_step(in); if (i % 9 == 0) game_draw(), holds("shown"); } }
int main(int argc, char **argv)
{
    static uint8_t art[4 << 20];
    FILE *f = fopen(argv[1], "rb");
    size_t n = fread(art, 1, sizeof art, f);
    fclose(f);
    CHECK(art_open(art, (uint32_t)n), "the art");
    int from = atoi(argv[2]), to = atoi(argv[3]);
    dir = argc > 4 ? argv[4] : 0;
    game_first();
    run(0, 500), shot("title");
    run(IN_FIRE, 2), run(0, 2);
    CHECK(ui.screen == U_SETUP, "setup");
    shot("setup");
    for (int r = 0; r < 9; r++) for (int k = 0; k < 14; k++) game_click(k * 28, row_y(r) + 3 - 400 * (r == 8)), game_draw();
    char name[20];
    for (int p = from; p <= to; p++) {
        prefs.kind[0] = K_PERSON, prefs.kind[1] = K_CRAFTY, prefs.kind[2] = p > 2 ? K_EASY : 0, prefs.kind[3] = p == 4 ? K_CLEVER : 0, prefs.per = (uint8_t)(2 + p % 3), prefs.place = (uint8_t)p, prefs.health = 1;
        play_new(4000u + (uint32_t)p * 17);
        sprintf(name, "p%da", p), run(0, 30), shot(name);
        for (int turn = 0; turn < 9 && gn.phase != T_OVER; turn++) {
            for (int i = 0; i < 9000 && gn.phase != T_OVER && !(gn.phase == T_PLAY && person()); i++) {
                run(0, 1);
                for (int k = 0; k < 10; k++) if (bangs[k].t == 13 && turn == 2) sprintf(name, "p%dc", p), shot(name);
            }
            if (gn.phase == T_OVER) break;
            int w = (turn + p * 2) % WEAPONS;
            bag_open(), run(0, 2);
            if (p == 0 && turn == 0) shot("bag");
            run(IN_R, 1), run(0, 1), ui.pick = (uint8_t)w, run(IN_FIRE, 1), run(0, 2);
            run(IN_U, 20), run(IN_R, 12), run(IN_FIRE, 50);
            sprintf(name, "p%db%d", p, turn);
            if (turn < 3) shot(name);
            run(0, 70);
            if (turn == 1) sprintf(name, "p%dd", p), shot(name);
        }
        for (int i = 0; i < 200 && gn.phase != T_OVER; i++) { prefs.kind[0] = gn.t[0].kind = K_CRAFTY; run(0, 400); }
        CHECK(gn.phase == T_OVER, "place %d never ends", p);
        run(0, 120), sprintf(name, "p%dz", p), shot(name);
    }
    escape(); CHECK(ui.screen == U_SETUP, "out"); escape(); CHECK(ui.screen == U_TITLE, "title");
    printf("slime: %d checks while drawing, %d failed\n", checks, bad);
    return bad != 0;
}
#endif
