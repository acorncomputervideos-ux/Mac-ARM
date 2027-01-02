/* Must Be This Tall's screens without a window: a script of presses and keys, and
 * pictures of what is there. tall_look PICS OUTDIR ACTION...
 *   steps:N  cell:X,Y (to a square of the floor)  go:X,Y  down  up  click:X,Y  key:C  esc  ret  shot:NAME  place:N  months:N (the robot runs it)  cash:N  monkey:N  save:FILE */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof *(a))
#define SPRINT(b, ...) snprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) snprintf(b, (size_t)(n), __VA_ARGS__)
#include <math.h>
static int cv_wave(int a) { return (int)(sin(a * 3.14159265 / 128) * 9); }
#include "apps/tall/world.h"
#include "apps/tall/sim.h"
#include "apps/tall/robot.h"
#include "apps/tall/view.h"
#include "apps/tall/words.h"
#include "apps/tall/game.h"
static int sounds;
static void play_sound(int id) { sounds += id > 0; }
static void play_music(int id) { (void)id; }
static void keep(void) {}
static void want_full(void) {}
static void shot(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f) { puts("tall_look: cannot write"); exit(1); }
    fprintf(f, "P6 %d %d 255\n", VW, VH);
    for (int i = 0; i < VW * VH; i++) {
        uint32_t c = pal_rgb[scr[i]];
        fputc(c >> 16, f), fputc(c >> 8 & 255, f), fputc(c & 255, f);
    }
    fclose(f);
}
int main(int n, char **a)
{
    static uint8_t data[P_BYTES];
    FILE *f = n > 2 ? fopen(a[1], "rb") : 0;
    if (!f || fread(data, 1, sizeof data, f) != sizeof data) { puts("tall_look: no pictures"); return 1; }
    fclose(f);
    game_begin(data);
    for (int i = 3; i < n; i++) {
        const char *s = a[i], *v = strchr(s, ':');
        int x = v ? atoi(v + 1) : 0, y = v && strchr(v, ',') ? atoi(strchr(v, ',') + 1) : 0;
        if (!strncmp(s, "steps", 5)) for (int k = 0; k < x; k++) { game_step(0); if (k % 50 == 0) game_draw(); }
        else if (!strncmp(s, "cell", 4)) printf("cell %d,%d is at %d,%d\n", x, y, at_x(x * ONE + ONE / 2, y * ONE + ONE / 2), at_y(x * ONE + ONE / 2, y * ONE + ONE / 2)), ptr_move(at_x(x * ONE + ONE / 2, y * ONE + ONE / 2), at_y(x * ONE + ONE / 2, y * ONE + ONE / 2));
        else if (!strncmp(s, "go", 2)) ptr_move(x, y);
        else if (!strcmp(s, "down")) ptr_down(G.px, G.py);
        else if (!strcmp(s, "up")) ptr_up(G.px, G.py);
        else if (!strncmp(s, "click", 5)) game_draw(), ptr_move(x, y), ptr_down(x, y), ptr_up(x, y);
        else if (!strcmp(s, "esc")) key_down(27);
        else if (!strcmp(s, "ret")) key_down(13);
        else if (!strncmp(s, "key", 3)) key_down(v[1]);
        else if (!strncmp(s, "place", 5)) begin(x);
        else if (!strncmp(s, "cash", 4)) W.cash += x;
        else if (!strncmp(s, "months", 6)) { robot_new(); for (int k = 0; k < x * MONTH; k++) { sim_step(), robot(), nev = 0; if (W.nletter && k % 400 == 0) letter_answer(0, 1); } }
        else if (!strncmp(s, "hour", 4)) { for (int k = 0; k < DAY && (int)(W.steps % DAY) != x % DAY; k++) sim_step(), nev = 0; }
        else if (!strncmp(s, "look", 4)) look_at(x, y);
        else if (!strncmp(s, "rain", 4)) W.sky = (int16_t)x, W.wet = 2;
        else if (!strcmp(s, "know")) W.know = ~0u;
        else if (!strncmp(s, "bare", 4)) view_h = VH, draw_world(), blit(P_LOGO, VW / 2, x, -1, false, plain), shot(a[2], "bare");
        else if (!strcmp(s, "rockets")) G.rockets = 1000;
        else if (!strcmp(s, "coaster")) { for (int k = 0; k < TRACKS; k++) if (W.track[k].used) { const struct thing *t = &W.thing[W.track[k].thing]; look_at(t->x + 2, t->y - 2); printf("coaster %d at %d,%d, %d pieces\n", k, t->x, t->y, W.track[k].n); break; } }
        else if (!strncmp(s, "save", 4)) {                      /* what the program itself would keep */
            prefs.magic = TALL_MAGIC, prefs.saved = 1, W.sum = world_sum(), memcpy(&prefs.kept, &W, sizeof W);
            FILE *o = fopen(v + 1, "wb");
            if (o) fwrite(&prefs, 1, sizeof prefs, o), fclose(o);
        } else if (!strncmp(s, "shot", 4)) game_draw(), shot(a[2], v + 1);
        else if (!strncmp(s, "monkey", 6)) {
            srand((unsigned)x + 1);
            for (int k = 0; k < x; k++) {
                int b = nbtn && rand() % 2 ? rand() % nbtn : -1;
                int px = b >= 0 ? btn[b].x + rand() % btn[b].w : rand() % VW, py = b >= 0 ? btn[b].y + rand() % btn[b].h : rand() % VH;
                switch (rand() % 6) {
                case 0: key_down("rtpsb123 xx\x1b\r\x1c\x1d"[rand() % 15]); break;
                case 1: ptr_right(); break;
                case 2: ptr_down(px, py), ptr_move(rand() % VW, rand() % VH), ptr_up(G.px, G.py); break;
                default: ptr_move(px, py), ptr_down(px, py), ptr_up(px, py);
                }
                for (int q = rand() % 12; q > 0; q--) game_step(rand() & 15);
                game_draw();
                if (!prefs.no_sound && G.screen == S_TITLE && rand() % 3 == 0) begin(rand() % PLACES), W.cash += 5000000, W.know = ~0u;
            }
        } else { printf("tall_look: what is %s?\n", s); return 1; }
    }
    printf("tall_look: done, %d sounds\n", sounds);
    return 0;
}
