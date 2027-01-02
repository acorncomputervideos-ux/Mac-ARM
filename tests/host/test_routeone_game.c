/* Route One, round the football (original): no name, joke or headline is cut
 * short anywhere; a tournament is played to its end; and a cat sits on the
 * keyboard for a good while.     test_routeone_game ART [SEED] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/routeone/art.gen.h"
#include "apps/routeone/game.h"
static int bad, checks, won_[16], spoken[64], sung[16];
#define CHECK(x, ...) do { checks++; if (!(x) && bad++ < 20) printf("BAD: " __VA_ARGS__), putchar('\n'); } while (0)
static void play_sound(int id) { CHECK((id >= 200 && id <= 214) || (id >= 220 && id <= 224), "sound %d", id); }
static void play_music(int id) { CHECK(id >= 0 && id <= 3, "music %d", id); }
static void speak(int v) { CHECK(v >= -1 && v < (int)(sizeof v_len / sizeof *v_len), "voice %d", v); if (v >= 0) spoken[v]++; }
static void sing(int t) { CHECK(t >= -1 && t < (int)(sizeof t_len / sizeof *t_len), "song %d", t); if (t >= 0) sung[t]++; }
static void rumble(int a, int b) { (void)a, (void)b; }
static void keep(void) {}
static void prize(int n) { won_[n]++; }
static uint8_t *load(const char *d, const char *n)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s", d, n);
    FILE *f = fopen(p, "rb");
    uint8_t *b = malloc(8 << 20);
    if (!f || !fread(b, 1, 8 << 20, f)) exit(2);
    fclose(f);
    return b;
}
static int lines_of(const char *s, int w) { clip(0, 0, 0, 0); int n = ink_lines(0, 0, w, s, 0, 99); clip(0, 0, vw, vh); return n; }
static void words(void)
{
    char t[400];
    for (int a = 0; a < TEAMS; a++) {
        const struct team *k = &teams[a];
        CHECK(words_wide(k->name) < 110 && big_wide(k->name) < 300 && TABLE_X + words_wide(k->name) < TABLE_P, "%s is too wide for the table", k->name);
        CHECK(lines_of(k->line, 126) <= 2, "%s: what is said of them", k->name);
        for (int m = 0; m < 11; m++) {
            const char *who = k->men[m];
            CHECK(NAMES_X + words_wide(who) < SHAPE_X, "%s is too wide for the line-up", who);
            strcpy(t, who), strcat(t, " (og) 120");
            CHECK(words_wide(t) <= 145, "%s is too wide for the paper", who);
            strcpy(t, "11 "), strcat(t, who);
            CHECK(strlen(t) < 24, "%s is too long for the plate", who);
            for (unsigned i = 0; i < sizeof lines_ / sizeof *lines_; i++) {
                fill_in(t, sizeof t, lines_[i].line, who, k->name, k->name);
                CHECK(strlen(t) < sizeof caption - 1 && (words_wide(t) <= 300 || lines_of(t, 290) <= 2), "too long to say: %s", t);
            }
            for (unsigned i = 0; i < sizeof clips_ / sizeof *clips_; i++) if (clips_[i].line) {
                fill_in(t, sizeof t, clips_[i].line, who, k->name, k->name);
                CHECK(strlen(t) < sizeof caption - 1 && (words_wide(t) <= 300 || lines_of(t, 290) <= 2), "too long to write: %s", t);
            }
        }
    }
    for (int k = 0; k < 7; k++) for (int v = 0; v < 3; v++) {
        fill_in(t, sizeof t, report[k][v], "", "Netherlands", "Netherlands");
        CHECK(strlen(t) < 239 && lines_of(t, 138) <= 8 && big_wide(headline[k][v]) < 284, "the paper: %s", t);
    }
    for (int i = 0; i < 5; i++) CHECK(words_wide(small_ads[i]) <= 282, "advert %d is %d wide", i, words_wide(small_ads[i]));
    for (int i = 0; i < PAPERS; i++) CHECK(big_wide(paper_name[i]) < 290, "paper %d", i);
    for (int i = 0; i < 4; i++) CHECK(words_wide(level_name[i]) < 130 && words_wide(weather_name[i]) < 150, "option %d", i);
}
static void step(int a, int b, int draw)
{
    game_step(a, b, 0);
    if (draw || GM.photo_t) game_draw();
    CHECK(GM.screen >= S_TITLE && GM.screen <= S_HOW && GM.home < TEAMS && GM.away < TEAMS && cam.x >= 0 && cam.y >= 0 && cam.x <= (GROUND_W - vw) * 16 && cam.y <= (GROUND_H - vh) * 16, "lost: screen %d", GM.screen);
}
static void tap(int b) { step(0, 0, 0), step(b, 0, 1), step(0, 0, 0); }
static void tournament(int mine)
{
    memset(&prefs, 0, sizeof prefs), prefs.magic = ROUTE_MAGIC, prefs.weather = 3;
    cup_new(mine), GM.kind = G_CUP_, GM.screen = S_TABLES, GM.t = 0;
    int played = 0, was = 0;
    for (long n = 0; n < 900000 && prefs.cup_on; n++) {
        if (GM.screen == S_PLAY) { so.s[0].pad = -1; step(0, 0, n % 97 == 0); was = 1; continue; }
        if (was && GM.screen == S_PAPER) played++, was = 0;
        step(n % 40 == 0 ? IN_PASS : 0, 0, n % 40 == 1);
        if (GM.screen == S_MENU) break;
    }
    CHECK(!prefs.cup_on && prefs.stage == 6, "the tournament stops at stage %d", prefs.stage);
    CHECK(played >= 3 && played <= 6, "%d matches", played);
    for (int m = 0; m < 7; m++) CHECK(ko_winner(m) >= 0, "match %d has no winner", m);
    for (int g = 0; g < 4; g++) { struct row r[4]; table(g, r); int p = 0; for (int i = 0; i < 4; i++) { CHECK(r[i].played == 3, "group %d", g); p += r[i].points; } CHECK(p >= 12 && p <= 18, "%d points", p); }
    printf("%s: %d matches; %s won it\n", teams[mine].name, played, teams[ko_team(6, ko_winner(6))].name);
}
static void cat(int n)                          /* on the keyboard */
{
    int a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        if (rand() % 9 == 0) a = rand() & 1023 & rand();
        if (rand() % 9 == 0) b = rand() & 255 & rand();
        if (GM.screen == S_PLAY && rand() % 40) a &= 255;
        step(a, b, i % 53 == 0);
    }
}
int main(int c, char **v)
{
    int seed = c > 2 ? atoi(v[2]) : 1;
    srand((unsigned)seed), dice = (uint32_t)seed;
    game_open(load(v[1], "men.bin"), load(v[1], "ground.bin"), load(v[1], "pics.bin"));
    words();
    static const int size[5][2] = { { 480, 270 }, { 426, 240 }, { 320, 256 }, { 341, 256 }, { 320, 240 } };
    vw = size[seed % 5][0], vh = size[seed % 5][1];
    tap(IN_PASS);
    CHECK(GM.screen == S_MENU, "no menu");
    tournament(seed % TEAMS);
    for (int i = 0; i < 4; i++) { to_title(); cat(60000); }
    to_title();
    for (int i = 0; i < 60 * 80; i++) step(0, 0, i % 31 == 0);          /* nobody there: it plays by itself */
    printf("routeone's game: %d checks, %d bad; trophies", checks, bad);
    for (int i = 0; i < 7; i++) printf(" %d", won_[i]);
    int lines = 0, songs = 0;
    for (unsigned i = 0; i < sizeof v_len / sizeof *v_len; i++) lines += spoken[i] > 0;
    for (unsigned i = 0; i < sizeof t_len / sizeof *t_len; i++) songs += sung[i] > 0;
    printf("; %d different remarks and %d songs heard\n", lines, songs);
    CHECK(lines > 17 && songs > 2, "a quiet sort of match");
    return bad != 0;
}
