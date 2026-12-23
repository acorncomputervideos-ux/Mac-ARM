/*
 * What Nimby shows, made on a PC. Without OUT, everything there is, drawn
 * from all over the map, to see that nothing goes astray:
 *   nimby_look ART.bin TOWN.nim [OUT.ppm [x y [panel [map [night [month [tool [hx hy]]]]]]]]
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#pragma GCC diagnostic ignored "-Wunused-function"
static int cv_wave(int a) { (void)a; return 0; }
#include "apps/nimby/city.h"
#include "apps/nimby/view.h"

int main(int argc, char **argv)
{
    static uint8_t art[1 << 20], file[C_FILE + 1];
#define ARG(i, d) (argc > (i) ? atoi(argv[i]) : (d))
    FILE *f = fopen(argv[1], "rb");
    if (!f || !fread(art, 1, sizeof art, f) || !v_start(art))
        return 1;
    fclose(f), f = fopen(argv[2], "rb");
    int n = f ? (int)fread(file, 1, sizeof file, f) : 0;
    if (!c_load(&town, file, n))
        return puts("not a town"), 1;
    if (argc < 4) {
        int drawn = 0;
        for (int i = 0; i < 3000; i++, drawn++) {
            see.frame = i * 7, see.x = rand() % (CN * 32) - CN * 16, see.y = rand() % (CN * 16), see.panel = i % P_DISK, see.map = i / 7 % MAPS, see.night = i & 1;
            see.look_x = rand() % CN, see.look_y = rand() % CN, see.tool = rand() % TOOLS, see.hx = rand() % CN, see.hy = rand() % CN;
            town.month = i, nplan = 0;
            int why;
            if (see.tool && see.hx < CN - 2 && see.hy < CN - 2)
                plan[nplan++] = (uint16_t)(see.hy * CN + see.hx), plan_cost = c_price(&town, see.tool, see.hx, see.hy, &why), plan_bad = why != 0;
            if (i % 200 == 0)
                c_let_loose(&town, 1 + i / 200 % 2), c_set_fire(&town);
            c_act(&town), c_step(&town);
            draw_all();
            int sx, sy;
            seen_at(&town, rand() % SW_, rand() % SH_, &sx, &sy);
        }
        printf("nimby: %d pictures drawn\n", drawn);
        return 0;
    }
    see.x = ARG(4, 0), see.y = ARG(5, CN * 8), see.panel = ARG(6, 0), see.map = ARG(7, 0), see.night = ARG(8, 0);
    if (argc > 9)
        town.month = town.month / 12 * 12 + atoi(argv[9]);
    see.tool = ARG(10, 0), see.hx = ARG(11, -1), see.hy = ARG(12, -1), see.look_x = 30, see.look_y = 30, see.frame = 200;
    if (see.hx >= 0 && see.tool) {
        int why;
        plan[nplan++] = (uint16_t)(see.hy * CN + see.hx);
        plan_cost = c_price(&town, see.tool, see.hx, see.hy, &why), plan_bad = why != 0;
    }
    if (see.panel == P_NEW)
        c_new(&plan_land, 5, 0, 1), strcpy(see.name, "Little Snoring");
    draw_all();
    f = fopen(argv[3], "wb");
    fprintf(f, "P6 %d %d 255\n", SW_ * 2, SH_ * 2);
    for (int y = 0; y < SH_ * 2; y++)
        for (int x = 0; x < SW_ * 2; x++) {
            uint32_t c = pal[scr[y / 2][x / 2]];
            fputc((int)(c >> 16 & 255), f), fputc((int)(c >> 8 & 255), f), fputc((int)(c & 255), f);
        }
    fclose(f);
    return 0;
}
