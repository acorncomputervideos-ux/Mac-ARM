/* The band in VECTOR: that every tune goes round without a gap or a click, that
 * the layers come in, and that a damaged record does no harm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#include "media/mp3.c"
#include "apps/vector/player.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) bad++, printf("FAILED " __VA_ARGS__), puts(""); } while (0)
static int level(int64_t *e, int n) { int64_t v = *e / n; int r = 0; *e = 0; while ((int64_t)(r + 1) * (r + 1) <= v) r++; return r; }
static int sixteen(int16_t v) { return (int16_t)__builtin_bswap16((uint16_t)v); }
int main(int c, char **v)
{
    static int16_t o[4096 * 2];
    static uint8_t *data[LAYERS];
    static int len[LAYERS];
    for (int i = 1; i < c; i++) {
        int n = strstr(v[i], "boss") || strstr(v[i], "null") ? 3 : 1;
        for (int l = 0; l < n; l++) {
            char t[300];
            snprintf(t, sizeof t, "%s", v[i]);
            if (n > 1) t[strlen(t) - 5] = (char)('1' + l);
            FILE *f = fopen(t, "rb");
            if (!f) { printf("no %s\n", t); return 1; }
            fseek(f, 0, SEEK_END), len[l] = (int)ftell(f), rewind(f);
            free(data[l]), data[l] = malloc((size_t)len[l]);
            if (fread(data[l], 1, (size_t)len[l], f) != (size_t)len[l]) return 1;
            fclose(f);
        }
        band_layers(true, false, 0, 1);
        for (int l = 0; l < n; l++) CHECK(band_open(l, data[l], len[l]), "%s opens", v[i]);
        int total = band.reel[0].total, step = 0, seam = 0, last = 0, quiet = 1 << 30, loudest = 0;
        for (int l = 1; l < n; l++) CHECK(band.reel[l].total == total, "%s: the layers are as long as each other", v[i]);
        int64_t e = 0;
        CHECK(total > 44100 * 10 && total < 44100 * 120, "%s: %d long", v[i], total);
        for (int at = 0; at < total + 44100; at += 4096) {      /* once round, and into it again */
            band_take(o, 4096);
            for (int k = 0; k < 4096; k++) {
                int a = sixteen(o[k * 2]), d = abs(a - last);
                e += (int64_t)a * a, last = a;
                if (abs(at + k - total) < 60) seam = MAX(seam, d); else step = MAX(step, d);
            }
            int now = level(&e, 4096);
            if (abs(at + 2048 - total) < 4096) quiet = MIN(quiet, now);
            loudest = MAX(loudest, now);
        }
        CHECK(seam <= step, "%s: a click where it goes round: %d, against %d", v[i], seam, step);
        printf("%s: %d.%02d s, loudest %d, at the join %d, step there %d of %d\n", strrchr(v[i], '/') + 1, total / 44100, total % 44100 / 441, loudest, quiet, seam, step);
        if (n == 3) {                           /* the first of them alone, then two, then all; and under water */
            int got[4];
            for (int k = 0; k < 4; k++) {
                band_layers(false, k > 0, k ? k - 1 : 0, 3);
                if (k == 3) band_layers(false, true, 2, 3);
                for (int l = 0; l < n; l++) band_open(l, data[l], len[l]);
                for (int at = 0; at < total; at += 4096) { band_take(o, 4096); for (int j = 0; j < 4096; j++) e += (int64_t)sixteen(o[j * 2]) * sixteen(o[j * 2]); }
                got[k] = level(&e, total);
            }
            CHECK(got[0] < got[1] && got[1] < got[2] && got[2] < got[3], "it builds: %d %d %d %d", got[0], got[1], got[2], got[3]);
        }
        band_open(0, data[0], len[0]), band.mudto = 0;
        for (int at = 0; at < 100000; at += 4096) band_take(o, 4096);
        CHECK(band.mud == 0, "under water");
        for (int k = 0; k < 3; k++) {           /* scratched */
            srand((unsigned)k);
            uint8_t *d = malloc((size_t)len[0]);
            memcpy(d, data[0], (size_t)len[0]);
            for (int j = 0; j < 400; j++) d[(size_t)rand() % (size_t)len[0]] = (uint8_t)rand();
            band_open(0, d, k == 2 ? len[0] / 3 : len[0]);
            for (int j = 0; j < 500; j++) band_take(o, 4096);
            free(d);
        }
        band_open(0, data[0], 3), band_take(o, 4096);
    }
    printf("vector's band: %d failed\n", bad);
    return bad != 0;
}
