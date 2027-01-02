/* On the workbench: Route One's pictures without a Ninefold (original).
 *     look ART W H SCREEN STEPS EVERY [FROM] [HOME AWAY WEATHER] > raw BGR0 pictures, W x H
 * SCREEN: title menu teams lineup demo play pens paper tables knock cup options how0-2 pause half
 * Environment: DICE=n, HAND=1 (the left side waits for a person), TELL=1 and HEAR=1 (what happened, what would be heard),
 * KEYS=step:bits,... (buttons pressed), LOGO=1 (the name across it), CAP=words (said in big letters) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/routeone/art.gen.h"
#include "apps/routeone/game.h"
static int now;
static void play_sound(int id) { if (getenv("HEAR")) fprintf(stderr, "S %d %d\n", now, id); }
static void play_music(int id) { (void)id; }
static void rumble(int a, int b) { (void)a, (void)b; }
static void keep(void) {}
static void speak(int v) { if (getenv("HEAR")) fprintf(stderr, "V %d %d\n", now, v); }
static void sing(int t) { if (getenv("HEAR")) fprintf(stderr, "T %d %d\n", now, t); }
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
    if (c > 10) GM.home = atoi(v[8]), GM.away = atoi(v[9]), prefs.weather = (uint8_t)atoi(v[10]); else GM.home = 0, GM.away = 8;
    if (!strcmp(s, "menu")) GM.screen = S_MENU;
    else if (!strcmp(s, "teams")) GM.screen = S_TEAMS, GM.step = 0, GM.pick = 6;
    else if (!strcmp(s, "lineup")) lineup(G_FRIENDLY);
    else if (!strcmp(s, "options")) GM.screen = S_OPTIONS;
    else if (!strncmp(s, "how", 3)) GM.screen = S_HOW, GM.how_page = s[3] - '0';
    else if (!strcmp(s, "demo")) { GM.kind = G_DEMO; begin_match(); weather = prefs.weather % 3; }
    else if (!strcmp(s, "play") || !strcmp(s, "pause") || !strcmp(s, "pens")) { lineup(s[1] == 'e' ? G_PENS : G_FRIENDLY); begin_match(); if (!getenv("HAND")) so.s[0].pad = -1; GM.paused = s[1] == 'a'; }
    else if (!strcmp(s, "paper")) { lineup(G_FRIENDLY); begin_match(); so.s[0].pad = -1; while (GM.screen == S_PLAY) { game_step(0, 0, 0); if (GM.photo_t) game_draw(); } }
    else if (!strcmp(s, "tables") || !strcmp(s, "knock") || !strcmp(s, "cup")) {
        cup_new(0);
        int8_t won[2] = { 2, 0 }, p[2] = { -1, -1 };
        for (int i = 0; i < (s[0] == 't' ? 2 : s[0] == 'k' ? 5 : 6); i++) cup_round(won, p);
        GM.kind = G_CUP_, GM.screen = s[0] == 't' ? S_TABLES : s[0] == 'k' ? S_KNOCK : S_CUP;
    }
    for (int i = 0; i < n; i++) {
        int ph = so.phase;
        now = i;
        int key = 0;
        for (const char *k = getenv("KEYS"); k && *k; k = strchr(k, ',') ? strchr(k, ',') + 1 : NULL) if (atoi(k) == i && strchr(k, ':')) key = atoi(strchr(k, ':') + 1);
        int hold = 0, h0, h1, hb;               /* HOLD=from-to:bits,... : a person's hand, over and over within a penalty */
        for (const char *k = getenv("HOLD"); k && *k; k = strchr(k, ',') ? strchr(k, ',') + 1 : NULL) if (sscanf(k, "%d-%d:%d", &h0, &h1, &hb) == 3 && i >= h0 && i < h1) hold |= hb;
        game_step(hold, 0, key);
        if (getenv("TELL") && so.phase != ph) fprintf(stderr, "%d: %d to %d, act %d, %d-%d, %s\n", i, ph, so.phase, so.scorer >= 0 ? so.m[so.scorer].act : -1, so.s[0].score, so.s[1].score, so.b.last >= 0 ? teams[sides_team[so.b.last / 11]].men[so.b.last % 11] : "");
        bool show = i >= from && (i - from) % every == 0;
        if (show || GM.photo_t) game_draw();
        if (show && getenv("LOGO")) draw_match(), blit(P_LOGO, vw / 2 - pic_of(P_LOGO).w / 2, vh - 66, false, 0, 0);
        if (show && getenv("CAP")) big_mid(vw / 2, 34, getenv("CAP"));
        if (show && getenv("HEAR")) fprintf(stderr, "N %d %d\n", i, noise_);
        if (show) for (int y = 0; y < vh; y++) fwrite(scr[y], 4, (size_t)vw, stdout);
    }
    return 0;
}
