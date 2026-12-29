/*
 * The forge (original): makes everything Hellcat looks like, on the computer
 * that builds Ninefold. The game itself only reads what comes out of it.
 *   forge OUT: OUT.tex, OUT.0 ...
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
    int only = argc > 2 ? atoi(argv[2]) : -1;
    for (int i = 0; i < X_COUNT; i++) {
        texture_make(i, &made[i]);
        for (int k = 0; k < 4096; k++) { unsigned c = made[i].pal[made[i].dot[k]]; for (int j = 0; j < 3; j++) albedo[i][j] += (c >> (16 - 8 * j) & 255) / 255.f / 4096; }
    }
    if (only < 0) save(argv[1], "tex", made, sizeof made, 0, 0);
    for (int i = 0; i < PLACES; i++) {
        if (only >= 0 && i != only) continue;
        forge[i](), faces(), bake();
        char e[8];
        snprintf(e, sizeof e, "%d", i), save(argv[1], e, &P, sizeof P, lux, (size_t)P.nlux);
        fprintf(stderr, "%-24s %d surfaces, %d lights, %d things\n", P.name, P.nsurf, P.nlux / 3, P.nthing);
    }
    return 0;
}
