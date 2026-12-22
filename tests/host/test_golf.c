/* A round of Nine Greens by a machine: the ball never leaves the green,
 * always stops, and every hole can be done within its par. -v: how. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static long ev[10];
static void gf_event(int e, int x, int y);
#include "apps/ninegreens/course.h"
static void gf_event(int e, int x, int y) { (void)x, (void)y; ev[e]++; }

enum { CELL = 10, GW = GF_W / CELL, GH = GF_H / CELL };
static int far_[GH][GW];                /* steps from each square to the cup, round the walls */

static bool inside(int x, int y)
{
    int n = 0;
    bool in = false;
    for (const int16_t *p = gf_at->edge; *p != -2; n++) {
        const int16_t *q = p;
        int k = 0;
        while (q[2 * k] != -1)
            k++;
        bool c = false;
        for (int i = 0, j = k - 1; i < k; j = i++)
            if ((p[2 * i + 1] > y) != (p[2 * j + 1] > y) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i])
                c = !c;
        if (n < gf_at->greens ? c : false)
            in = true;
        if (n >= gf_at->greens && c)
            in = false;
        p += 2 * k + 1;
    }
    return in;
}
static void flood(void)
{
    static int qx[GW * GH * 4], qy[GW * GH * 4];
    int a = 0, b = 0;
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++)
            far_[y][x] = 9999;
    far_[gf_at->cup[1] / CELL][gf_at->cup[0] / CELL] = 0;
    qx[b] = gf_at->cup[0] / CELL;
    qy[b++] = gf_at->cup[1] / CELL;
    while (a < b) {
        int x = qx[a], y = qy[a++];
        for (int d = 0; d < 4; d++) {
            int nx = x + (d == 0) - (d == 1), ny = y + (d == 2) - (d == 3);
            if (nx < 0 || ny < 0 || nx >= GW || ny >= GH || far_[ny][nx] < 9999 || !inside(nx * CELL + 5, ny * CELL + 5))
                continue;
            far_[ny][nx] = far_[y][x] + 1;
            qx[b] = nx;
            qy[b++] = ny;
        }
        for (const struct gf_part *f = gf_at->part; f < gf_at->part + 9 && f->kind; f++)
            if (f->kind == F_PIPE && f->w / CELL == x && f->h / CELL == y && far_[f->y / CELL][f->x / CELL] == 9999) {
                far_[f->y / CELL][f->x / CELL] = far_[y][x] + 1;
                qx[b] = f->x / CELL;
                qy[b++] = f->y / CELL;
            }
    }
}

struct state { struct gf_ball ball; uint32_t t; int strokes, score; int32_t vx, vy; };
static int bad;
static long longest;
static struct state shot(struct state s, int32_t vx, int32_t vy)
{
    gf_ball = s.ball;
    gf_t = s.t;
    gf_strokes = s.strokes;
    gf_state = GF_STILL;
    gf_piped = 0;
    gf_strike(vx, vy);
    long n = 0;
    while (gf_state == GF_ROLLING && n < 60 * GF_HZ) {
        gf_step();
        n++;
        if (!inside(gf_ball.x >> 16, gf_ball.y >> 16) && !bad++)
            printf("  hole %d: the ball got out at %d, %d\n", (int)(gf_at - gf_hole) + 1, gf_ball.x >> 16, gf_ball.y >> 16);
    }
    if (n >= 60 * GF_HZ && !bad++)
        printf("  hole %d: the ball never stopped at %d, %d\n", (int)(gf_at - gf_hole) + 1, gf_ball.x >> 16, gf_ball.y >> 16);
    longest = n > longest ? n : longest;
    if (gf_state == GF_WET)
        gf_replace();
    int f = far_[(gf_ball.y >> 16) / CELL][(gf_ball.x >> 16) / CELL];
    return (struct state){ gf_ball, gf_t, gf_strokes, gf_state == GF_IN ? -1 : f, vx, vy };
}
static int cmp(const void *a, const void *b) { return ((const struct state *)a)->score - ((const struct state *)b)->score; }

int main(int argc, char **argv)
{
    bool verbose = argc > 1 && !strcmp(argv[1], "-v");
    enum { TRIES = 260, KEEP = 8 };
    static struct state all[TRIES * KEEP];
    srand(9);
    int total = 0, par = 0;
    for (int h = 0; h < GF_HOLES; h++) {
        gf_begin(h);
        flood();
        if (far_[gf_at->tee[1] / CELL][gf_at->tee[0] / CELL] == 9999 && ++bad)
            printf("  hole %d: no way from the tee to the cup\n", h + 1);
        struct state from[KEEP] = { { gf_ball, 0, 0, 0, 0, 0 } };
        int nfrom = 1, done = 0, aces = 0;
        for (int stroke = 1; stroke <= gf_at->par && !done; stroke++) {
            int n = 0;
            for (int i = 0; i < nfrom; i++)
                for (int k = 0; k < TRIES * (nfrom == 1 ? 3 : 1) && n < TRIES * KEEP; k++) {
                    int a = rand() % 65536, v = GF_SPEED(60 + rand() % 840);
                    struct state s = from[i];
                    s.t += (uint32_t)(rand() % (3 * GF_HZ));
                    all[n++] = shot(s, (int32_t)((int64_t)ph_cos(a) * v / 16384), (int32_t)((int64_t)ph_sin(a) * v / 16384));
                }
            qsort(all, (size_t)n, sizeof all[0], cmp);
            nfrom = 0;
            for (int i = 0; i < n; i++) {
                if (all[i].score < 0 && all[i].strokes <= gf_at->par)
                    done = all[i].strokes;
                aces += stroke == 1 && all[i].score < 0;
                if (nfrom < KEEP && all[i].score >= 0)
                    from[nfrom++] = all[i];
            }
        }
        if (verbose)
            printf("  %d %-20s par %d: done in %d%s\n", h + 1, gf_at->name, gf_at->par, done, aces ? " (a hole in one is possible)" : "");
        if (!done && ++bad)
            printf("  hole %d could not be done in its par\n", h + 1);
        total += done;
        par += gf_at->par;
    }
    if (verbose) {
        printf("  longest roll %ld s; events:", longest / GF_HZ);
        for (int i = 1; i <= GE_SQUEAK; i++)
            printf(" %ld", ev[i]);
        printf("\n");
    }
    for (int i = 1; i <= GE_SQUEAK; i++)
        if (!ev[i] && ++bad)
            printf("  event %d never happened\n", i);
    printf(bad ? "golf: %d FAILED\n" : "golf: nine holes done in %d, par %d\n", bad ? bad : total, par);
    return bad != 0;
}
