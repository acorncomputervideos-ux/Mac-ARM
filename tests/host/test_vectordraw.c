/* VECTOR's pictures, drawn by one core and by several at once: they have to be
 * the same, dot for dot. And its eye (1.6): on test_vector's runs through the
 * levels it moves without jolts and does not lose sight of him.
 *   test_vectordraw ART LEVELS DEMO FILM HELPERS RUNS      prints a sum of all the pictures */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "apps/vector/game.h"
static void play_sound(int id) { (void)id; }
static void play_music(int id) { (void)id; }
static int pad_kind(void) { return 0; }
static void pad_shake(int a, int b, int c) { (void)a, (void)b, (void)c; }
static uint8_t *load(const char *n, uint32_t *len)
{
    FILE *f = fopen(n, "rb");
    if (!f) exit(2);
    fseek(f, 0, 2), *len = (uint32_t)ftell(f), rewind(f);
    uint8_t *p = malloc(*len);
    if (fread(p, 1, *len, f) != *len) exit(2);
    fclose(f);
    return p;
}
static void *helper(void *me)
{
    for (;;)
        if (!crew_step(0, (int16_t)(intptr_t)me)) nanosleep(&(struct timespec){ 0, 100000 }, 0);
    return 0;
}
static int done[40];
static void piece(int k) { done[k]++; }
int main(int c, char **v)
{
    if (c != 7) return 2;
    uint32_t n, m;
    uint8_t *a = load(v[1], &n), *l = load(v[2], &m);
    demo_data = load(v[3], &demo_len), film_data = load(v[4], &film_len);
    if (!art_split(a, n) || !levels_open(l, m)) return 1;
    game_first();
    int bad = 0;
    for (intptr_t i = 0; i < atoi(v[5]); i++) { pthread_t t; pthread_create(&t, 0, helper, (void *)i), crew++; }
    uint64_t sum = 0;
    for (int lv = 1; lv <= LEVELS; lv++) {
        char f[300];
        uint32_t len;
        snprintf(f, sizeof f, "%s%d", v[6], lv);
        struct in *t = (struct in *)(void *)load(f, &len);
        uint8_t *d = malloc(demo_len = len / 3);
        for (uint32_t k = 0; k < len / 12; k++) d[4 * k] = (uint8_t)(t[k].ang >> 8), d[4 * k + 1] = (uint8_t)t[k].ang, d[4 * k + 2] = (uint8_t)(t[k].go >> 3), d[4 * k + 3] = (uint8_t)(t[k].go << 5 | t[k].keys);
        demo_data = d;
        ui.wipe = 0, ui.lv = (uint8_t)lv, ui.trial = 0, enter(U_DEMO, 0), world_start(&lvl, &wld, *(int *)(void *)(t + len / 12 - 1));
        int lost = 0, yaw = 0, pitch = 0, went = 0, nod = 0, run = 0, steps = 0;
        int64_t ys = 0, ps = 0;
        for (uint32_t k = 0; k < len / 12 + 1500 && ui.steps + 1 < (int)(len / 12) && ui.screen == U_DEMO && !wld.done; k++) {
            int was = ui.steps;
            game_step(0, 0);
            if (wld.cells < 4 && !wld.down) wld.cells = 4;
            if (ui.steps == was) run = 0;
            else {
                eye.x = cam.x, eye.y = cam.y, eye.z = cam.z, eye_look(cam.yaw + (lvl.ride ? cam.hand : 0), cam.pitch, 0);
                V b = to_eye(wld.x >> 4, (wld.y >> 4) + 250, wld.z >> 4);
                int x = b.z > 0 ? b.x * FOCUS / b.z : 999, y = b.z > 0 ? b.y * FOCUS / b.z : 999;
                if (ABS(x) > SW / 2 || ABS(y) > SH / 2 + 10) lost++;
                int w = turn_to(yaw, cam.yaw), o = cam.pitch - pitch;
                if (++run > 3) steps++, ys += (w - went) * (w - went), ps += (o - nod) * (o - nod);
                yaw = cam.yaw, pitch = cam.pitch, went = w, nod = o;
            }
            if (k % 40) continue;
            game_draw();
            for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) sum = (sum ^ scr[y][x]) * 1099511628211ull;
            memset(done, 0, sizeof done), in_pieces(1 + (int)k % 40 + 7, piece);
            for (int i = 0; i < 40; i++) if (done[i] != (i < 8)) bad++, puts("a piece was forgotten, or done twice");
        }
        /* how hard the eye is jolted. In 1.5 it was 11 to 20 up and down, and 48 in the cart, which has to keep up with its leaps. */
        int y = (int)fsqrt(ys / MAX(1, steps)), p = (int)fsqrt(ps / MAX(1, steps));
        if (y > 7 || p > (lvl.ride ? 20 : 10) || lost * 100 > steps) bad++, printf("level %d: the eye: %d round, %d up and down, %d of %d out of sight\n", lv, y, p, lost, steps);
        free(d), free(t);
    }
    printf("vector: pictures %016llx\n", (unsigned long long)sum);
    return bad != 0;
}
