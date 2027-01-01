/* No Fault Found on the workbench: prev DIR OUT SEED STEPS SHOT... where a
 * step is a letter (see below), or a number of ticks to wait; a picture after each '!'. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define SPRINT(b, ...) snprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) snprintf(b, n, __VA_ARGS__)
static int cv_wave(int a) { return (int)(9 * sin(a * 6.283 / 256)); }
#include "apps/nofault/words.h"
#include "apps/nofault/art.gen.h"
#include "apps/nofault/game.h"
#include "apps/nofault/screens.h"
static void play_sound(int id) { (void)id; }
static void play_music(int id) { (void)id; }
static void keep(void) {}
int main(int n, char **v)
{
    char p[300];
    static uint8_t art[ART_BYTES];
    SPRINT(p, "%s/art.bin", v[1]);
    FILE *f = fopen(p, "rb");
    if (!f || fread(art, 1, ART_BYTES, f) != ART_BYTES)
        return 1;
    fclose(f), art_data = art;
    attract(true);
    G1.t = atoi(v[3]);
    G1.since = G1.t;
    int shot = 0;
    for (int i = 4; i < n; i++) {
        if (v[i][0] == '!') {
            SPRINT(p, "%s%d.ppm", v[2], shot++), f = fopen(p, "wb");
            game_draw();
            fprintf(f, "P6 640 400 255\n");
            for (int y = 0; y < SH; y++)
                for (int x = 0; x < SW; x++)
                    for (int s = 16; s >= 0; s -= 8)
                        fputc((int)(ega[scr[y][x] & 15] >> s & 255), f);
            fclose(f);
        } else if (v[i][0] == '@') {            /* press this place */
            game_draw(), G1.focus = atoi(v[i] + 1), still_typing(), act(G1.focus);
        } else if (v[i][0] == 'j') {            /* a job of this sort: machine,fault,fault,lid */
            int a, b, c, d;
            sscanf(v[i] + 1, "%d,%d,%d,%d", &a, &b, &c, &d);
            make_job(&Y.jobs[0], W_TEACHER, a, b, c), Y.jobs[0].lid = (uint8_t)d, Y.bench = 0, to_bench();
        } else {
            int k = atoi(v[i]);
            if (k > 0)
                while (k--)
                    game_step(0);
            else
                game_step(v[i][0] == 'o' ? IN_OK : v[i][0] == 'b' ? IN_BACK : v[i][0] == 'l' ? IN_L : v[i][0] == 'r' ? IN_R : v[i][0] == 'u' ? IN_U : IN_D);
        }
    }
    return 0;
}
