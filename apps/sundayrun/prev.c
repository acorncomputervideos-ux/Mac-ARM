/* On the workbench: pictures of the road, without a Ninefold to run it on
 * (original). A careful driver, whose feet are these, does the driving.
 *     prev ART STAGE PICTURES EVERY > raw 480x270 BGR0 pictures */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define SPRINT(b, ...) snprintf(b, sizeof b, __VA_ARGS__)
static int cv_sin(int a) { return (int)lrint(4096 * sin((a & 255) * M_PI / 128)); }
static int cv_cos(int a) { return cv_sin(a + 64); }
static int cv_wave(int a) { return (cv_sin(a) + cv_sin(a * 3 / 2 + 40)) / 205; }
#include "art.gen.h"
#include "gfx.h"
#include "road.h"
#include "stage.h"
#include "drive.h"
#include "places.h"
static uint32_t bot(void)
{
    static int want;
    int z = me.pos + CARZ - NEARZ + 200, s = z / SEG, bend = road[MIN(s + 8, segs - 1)].bend, lane = 0;
    uint32_t k = K_GO;
    lane = MAX(-700, MIN(700, bend * 22));
    for (int i = 0; i < ncars; i++) {
        int d = cars[i].pos - z;
        if (d > 0 && d < 9000 && ABS(cars[i].x - lane) < 800)
            lane = cars[i].x > 0 ? cars[i].x - 1000 : cars[i].x + 1000;
    }
    want = lane;
    int off = want - (me.x >> 8) + road[MIN(s + 3, segs - 1)].bend * 14;
    if (off > 130)
        k |= K_RIGHT;
    if (off < -130)
        k |= K_LEFT;
    if (ABS(bend) > 34 && me.v > TOP * 7 / 8 && !me.drifting)
        k |= K_BRAKE;
    if (me.boost > 700 && ABS(bend) < 8)
        k |= K_BOOST;
    return k;
}
int main(int argc, char **argv)
{
    static uint8_t art[8 << 20];
    FILE *f = fopen(argv[1], "rb");
    if (argc < 5 || !f || !fread(art, 1, sizeof art, f))
        return 1;
    art_data = art;
    tex_open(P_TEX0, 7);
    place(atoi(argv[2]));
    int n = atoi(argv[3]), every = atoi(argv[4]);
    for (int i = 0; i < n; i++) {
        drive(bot());
        now_hour = hour_at(me.pos);
        if (i % every == 0) {
            picture();
            fwrite(scr, 1, sizeof scr, stdout);
        }
    }
    fprintf(stderr, "%d pieces, %d things, went %d pieces, score %d\n", segs, nthings, me.pos / SEG, me.score);
    return 0;
}
