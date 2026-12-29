/*
 * The forge (original): makes everything Hellcat looks like, on the computer
 * that builds Ninefold. The game itself only reads what comes out of it.
 *   forge OUT: OUT.tex, OUT.pic, OUT.0 ... (forge OUT 3: only OUT.3; forge OUT pic: only that)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "apps/hellcat/level.h"
#include "textures.h"
#include "build.h"
#include "levels.h"
#include "shapes.h"
#include "beasts.h"
#include "things.h"
static struct made made[X_COUNT];
static void save(const char *out, const char *ext, const void *a, size_t an, const void *b, size_t bn)
{
    char n[600];
    snprintf(n, sizeof n, "%s.%s", out, ext);
    FILE *f = fopen(n, "wb");
    if (!f || fwrite(a, 1, an, f) != an || (bn && fwrite(b, 1, bn, f) != bn) || fclose(f)) perror(n), exit(1);
}
int main(int argc, char **argv)
{
    if (argc < 2) return 1;
    int only = argc > 2 ? *argv[2] == 'p' ? PLACES : atoi(argv[2]) : -1;
    for (int i = 0; i < X_COUNT; i++) {
        texture_make(i, &made[i]);
        for (int k = 0; k < 4096; k++) { unsigned c = made[i].pal[made[i].dot[k]]; for (int j = 0; j < 3; j++) albedo[i][j] += (c >> (16 - 8 * j) & 255) / 255.f / 4096; }
    }
    if (only < 0 || only == PLACES) save(argv[1], "tex", made, sizeof made, 0, 0);
    if (only < 0 || only == PLACES) {                   /* the pictures: where each is, the 256 colours, which ramps need no light, the dots */
        static unsigned head[256 + 8];
        all_pictures();
        for (int c = 0; c < 256; c++) head[c] = ramp_colour(c);
        for (int r = 0; r < 32; r++) ((unsigned char *)&head[256])[r] = (unsigned char)ramps[r].shine;
        unsigned char *b = malloc(sizeof pics[0] * S_COUNT + sizeof head);
        memcpy(b, head, sizeof head), memcpy(b + sizeof head, pics, sizeof pics[0] * S_COUNT);
        save(argv[1], "pic", b, sizeof head + sizeof pics[0] * S_COUNT, dots, (size_t)ndots);
    }
    for (int i = 0; i < PLACES; i++) {
        if (only >= 0 && i != only) continue;
        forge[i](), faces(), bake();
        char e[8];
        snprintf(e, sizeof e, "%d", i), save(argv[1], e, &P, sizeof P, lux, (size_t)P.nlux);
        fprintf(stderr, "%-24s %d surfaces, %d lights, %d things\n", P.name, P.nsurf, P.nlux / 3, P.nthing);
    }
    return 0;
}
