/* On the workbench: Route One's pictures without a Ninefold (original).
 *     look ART W H SCREEN STEPS EVERY [FROM] [HOME AWAY WEATHER] > raw BGR0 pictures, W x H
 * SCREEN: title menu teams lineup demo play pens paper tables knock cup options how0-2 pause half */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/routeone/art.gen.h"
#include "apps/routeone/game.h"
static void play_sound(int id) { (void)id; }
static void play_music(int id) { (void)id; }
static void rumble(int a, int b) { (void)a, (void)b; }
static void keep(void) {}
static void prize(int n) { fprintf(stderr, "prize %d\n", n); }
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
int main(int c, char **v)
{
    if (c < 7) return 1;
    vw = atoi(v[2]), vh = atoi(v[3]);
    const char *s = v[4];
    int n = atoi(v[5]), every = atoi(v[6]), from = c > 7 ? atoi(v[7]) : 0;
    dice = getenv("DICE") ? (uint32_t)atoi(getenv("DICE")) : 7;
    game_open(load(v[1], "men.bin"), load(v[1], "ground.bin"), load(v[1], "pics.bin"));
    if (c > 10) G.home = atoi(v[8]), G.away = atoi(v[9]), prefs.weather = (uint8_t)atoi(v[10]); else G.home = 0, G.away = 8;
    if (!strcmp(s, "menu")) G.screen = S_MENU;
    else if (!strcmp(s, "teams")) G.screen = S_TEAMS, G.step = 0, G.pick = 6;
    else if (!strcmp(s, "lineup")) lineup(G_FRIENDLY);
    else if (!strcmp(s, "options")) G.screen = S_OPTIONS;
    else if (!strncmp(s, "how", 3)) G.screen = S_HOW, G.how_page = s[3] - '0';
    else if (!strcmp(s, "demo")) { G.kind = G_DEMO; begin_match(); weather = prefs.weather % 3; }
    else if (!strcmp(s, "play") || !strcmp(s, "pause") || !strcmp(s, "pens")) { lineup(s[1] == 'e' ? G_PENS : G_FRIENDLY); begin_match(); if (!getenv("HAND")) so.s[0].pad = -1; G.paused = s[1] == 'a'; }
    else if (!strcmp(s, "paper")) { lineup(G_FRIENDLY); begin_match(); so.s[0].pad = -1; while (G.screen == S_PLAY) { game_step(0, 0, 0); if (G.photo_t) game_draw(); } }
    else if (!strcmp(s, "tables") || !strcmp(s, "knock") || !strcmp(s, "cup")) {
        cup_new(0);
        int8_t won[2] = { 2, 0 }, p[2] = { -1, -1 };
        for (int i = 0; i < (s[0] == 't' ? 2 : s[0] == 'k' ? 5 : 6); i++) cup_round(won, p);
        G.kind = G_CUP_, G.screen = s[0] == 't' ? S_TABLES : s[0] == 'k' ? S_KNOCK : S_CUP;
    }
    for (int i = 0; i < n; i++) {
        int ph = so.phase;
        game_step(0, 0, 0);
        if (getenv("TELL") && so.phase != ph) fprintf(stderr, "%d: %d to %d\n", i, ph, so.phase);
        bool show = i >= from && (i - from) % every == 0;
        if (show || G.photo_t) game_draw();
        if (show) for (int y = 0; y < vh; y++) fwrite(scr[y], 4, (size_t)vw, stdout);
    }
    return 0;
}
