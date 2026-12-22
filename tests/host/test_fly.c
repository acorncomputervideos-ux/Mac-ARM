/* Paper Wings flown by a machine: every course can be flown to its end by
 * the pilot, nothing is written outside the picture, and the sums hold up
 * wherever the plane goes. "test_fly shots DIR" also saves pictures. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "apps/paperwings/fly.h"

static int count[16], bad;
static int listed, batched;
static bool fl_chip_draw(void);
static void fl_event(int what) { count[what]++; }
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

/* A chip that only looks: what it is given is in order, then it refuses. */
static bool fl_chip_draw(void)
{
    uint32_t at = 0;
    for (int i = 0; i < fl_nb; i++) {
        CHECK(fl_b[i].first == at && fl_b[i].count && fl_b[i].count % 3 == 0 && (!i || fl_b[i].solid != fl_b[i - 1].solid), "batch %d", i);
        at += fl_b[i].count;
    }
    CHECK(at == (uint32_t)fl_nv, "vertices");
    for (int i = 0; i < fl_nv; i++)
        if (fl_v[i].r > fl_v[i].a || fl_v[i].g > fl_v[i].a || fl_v[i].b > fl_v[i].a) {
            CHECK(false, "colour of %d", i);
            break;
        }
    listed = MAX(listed, fl_nv), batched = MAX(batched, fl_nb);
    return false;
}

enum { W = 800, H = 520, S = W + 8 };
static uint32_t pic[(H + 2) * S];
static void save(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f)
        return;
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            fwrite((uint8_t *)&pic[(y + 1) * S + x + 4] + 1, 1, 3, f);
    fclose(f);
}
static void draw(void)
{
    for (int i = 0; i < (H + 2) * S; i++)
        pic[i] = 0xa5a5a5a5;
    static uint32_t first[ARRAY_SIZE(pic)];
    fl_chip = true;                     /* a chip that refuses leaves the picture as it is without one */
    fl_draw(pic + S + 4, W, H, S);
    memcpy(first, pic, sizeof pic);
    fl_chip = false;
    fl_draw(pic + S + 4, W, H, S);
    CHECK(!memcmp(first, pic, sizeof pic), "world %d: the chip's refusal shows", fl_world);
    int stray = 0, left = 0;
    for (int y = 0; y < H + 2; y++)
        for (int x = 0; x < S; x++) {
            bool in = y >= 1 && y <= H && x >= 4 && x < W + 4;
            stray += !in && pic[y * S + x] != 0xa5a5a5a5;
            left += in && pic[y * S + x] == 0xa5a5a5a5;
        }
    CHECK(!stray && !left, "world %d: %d dots outside the picture, %d never drawn", fl_world, stray, left);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 2 ? argv[2] : NULL;
    for (int a = 0; a < 65536; a += 1024)
        CHECK(ABS(turn_to(a, fatan(fsin(a), fcos(a)))) < 60, "angle %d comes back as %d", a, fatan(fsin(a), fcos(a)));
    for (int w = 0; w < FL_WORLDS; w++) {
        clock_t t0 = clock();
        fl_load(w);
        double load = (double)(clock() - t0) / CLOCKS_PER_SEC;
        CHECK(nmv < (int)ARRAY_SIZE(mv) - 1 && nmf < (int)ARRAY_SIZE(mf), "too much in the meshes: %d %d", nmv, nmf);
        for (int i = 0; i < M_COUNT; i++)
            CHECK(meshes[i].nv <= 1200, "mesh %d", i);
        memset(count, 0, sizeof count);
        me.auto_pilot = true;
        fl_begin(false);
        int frames = 0, shots = 0, most = 0, n = 0;
        t0 = clock();
        while (me.state != FL_FINISHED && n < 60 * 400) {
            fl_step(0, 0);
            fl_follow(1);
            if (n % 97 == 0) {
                draw();
                frames++;
                most = MAX(most, fl_tris);
                if (dir && n % 970 == 0) {
                    char nm[40];
                    snprintf(nm, sizeof nm, "w%d_%02d", w, shots++);
                    save(dir, nm);
                }
            }
            n++;
        }
        printf("%-14s made in %.2f s; the pilot: %d.%02d s, %d of %d rings, %d falls, %d stars; %d things, up to %d triangles, %.1f ms a frame here\n", look->name, load,
               fl_time() / 60, fl_time() % 60 * 100 / 60, count[FE_RING], nrings, count[FE_CRASH], me.got, nthings, most, (double)(clock() - t0) * 1000 / CLOCKS_PER_SEC / MAX(frames, 1));
        CHECK(me.state == FL_FINISHED, "world %d: the pilot never got round (ring %d)", w, me.next);
        CHECK(count[FE_CRASH] == 0 && me.missed <= 1, "world %d: %d falls, %d missed", w, count[FE_CRASH], me.missed);
        for (n = 0; n < 60 * 60; n++)           /* after the end it goes on, and nothing more happens */
            fl_step(0, 0);
        CHECK(me.state == FL_FINISHED && count[FE_CRASH] == 0, "world %d: something happened after the end", w);
        me.auto_pilot = false;                  /* the stick to the right turns right, back goes up */
        for (int k = 0; k < 2; k++) {
            fl_begin(false);
            me.wait = 0;
            me.y += 65536 * 60;
            int yaw = me.yaw >> 8, y = me.y;
            for (n = 0; n < 40; n++)
                fl_step(k ? -256 : 256, k ? -256 : 256);
            int d = turn_to(yaw, me.yaw >> 8);
            CHECK((k ? -d : d) > 1000 && (k ? me.y < y : me.y > y), "world %d: steering: turned %d, rose %d", w, d, me.y - y);
        }
        /* just flying: round and round */
        me.auto_pilot = true;
        fl_begin(true);
        count[FE_RING] = 0;
        for (n = 0; n < 60 * 150; n++)
            fl_step(0, 0);
        CHECK(count[FE_RING] > nrings && me.state == FL_FLYING, "world %d: %d rings in free flight", w, count[FE_RING]);
        /* anyone's flying: the stick thrown about */
        me.auto_pilot = false;
        fl_begin(true);
        srand(5 + (unsigned)w);
        int turn = 0, tilt = 0;
        for (n = 0; n < 60 * 120; n++) {
            if (n % 40 == 0)
                turn = rand() % 513 - 256, tilt = rand() % 513 - 256;
            if (rand() % 400 == 0)
                fl_puff();
            fl_step(turn, tilt);
            fl_follow(1);
            CHECK(ABS(me.x >> 16) < 1500 && ABS(me.z >> 16) < 1500 && me.y >= 0 && me.y >> 16 <= 262, "world %d: gone to %d,%d,%d", w, me.x >> 16, me.y >> 16, me.z >> 16);
            if (n % 151 == 0) {
                cam.nose = n % 302 == 0;
                draw();
            }
        }
        cam.nose = false;
    }
    printf("for a chip: up to %d vertices in %d batches\n", listed, batched);
    CHECK(listed < FL_VERTS - 3000 && batched < FL_BATCHES, "too much for the chip's list");
    if (bad)
        printf("fly: %d check(s) FAILED\n", bad);
    else
        printf("fly: all checks passed\n");
    return bad != 0;
}
