/* A film's sound against what another decoder made of it.
 * sound film.aac (ADTS) sound.raw (16 bits, two channels) decibels [fuzz seconds] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../aac.h"
static void *grab(size_t n) { return calloc(1, n); }
static uint8_t d[1 << 24];
static int16_t out[1 << 24], ref[1 << 24];
int main(int argc, char **argv)
{
    FILE *f = fopen(argv[1], "rb");
    long n = (long)fread(d, 1, sizeof d - 16, f), at = 0, got = 0, bad = 0;
    struct aac *a = aac_new(grab);
    int rate = 0;
    clock_t c0 = clock();
    while (at + 7 < n && d[at] == 0xff) {
        int len = (d[at + 3] & 3) << 11 | d[at + 4] << 3 | d[at + 5] >> 5, h = d[at + 1] & 1 ? 7 : 9;
        if (!at) {
            int sfi = d[2] >> 2 & 15, c = (d[2] & 1) << 2 | d[3] >> 6;
            uint8_t asc[2] = { (uint8_t)(2 << 3 | sfi >> 1), (uint8_t)(sfi << 7 | c << 3) };
            if (!aac_setup(a, asc, 2, &rate)) return 2;
            if (argc > 4) {
                srand(1);
                long rounds = 0;
                for (time_t t = time(0) + atoi(argv[4]); time(0) < t; rounds++) {
                    long p = 0;
                    for (int k = rand() % 200; k-- && p + 7 < n;) p += (d[p + 3] & 3) << 11 | d[p + 4] << 3 | d[p + 5] >> 5;
                    if (p + 7 >= n) continue;
                    int l = ((d[p + 3] & 3) << 11 | d[p + 4] << 3 | d[p + 5] >> 5) - h;
                    uint8_t *q = malloc((size_t)l);
                    memcpy(q, d + p + h, (size_t)l);
                    for (int k = 1 + rand() % 8; k--;) q[rand() % (k & 1 ? l : MIN(l, 40))] ^= (uint8_t)(1 << rand() % 8);
                    aac_decode(a, q, l, out);
                    free(q);
                }
                printf("%ld damaged packets\n", rounds);
                return 0;
            }
        }
        int k = aac_decode(a, d + at + h, len - h, out + got * 2);
        if (!k) bad++, memset(out + got * 2, 0, 4096);
        got += 1024, at += len;
    }
    double sec = (double)(clock() - c0) / CLOCKS_PER_SEC;
    f = fopen(argv[2], "rb");
    long rn = (long)fread(ref, 4, sizeof ref / 4, f);
    double best = -99;
    int lag_ = 0;
    for (int lag = -1024; lag <= 2048; lag += 1024) {
        double s = 0, e = 0, xy = 0, yy = 0;     /* (one channel, or six, may be mixed to a different loudness) */
        for (long i = 4096; i < MIN(got - 2048, rn - 2048) * 2; i++)
            xy += (double)ref[i] * out[i + lag * 2], yy += (double)out[i + lag * 2] * out[i + lag * 2];
        double g = yy > 0 ? xy / yy : 1;
        g = g < 0.6 || g > 1.7 ? 1 : g;
        for (long i = 4096; i < MIN(got - 2048, rn - 2048) * 2; i++) {
            double x = ref[i], y = g * out[i + lag * 2] - x;
            s += x * x, e += y * y;
        }
        double db = 10 * log10(s / (e + 1e-9));
        if (db > best) best = db, lag_ = lag;
    }
    printf("%ld packets, %ld bad, %d Hz, %.1f dB apart (lag %d), %.2f s\n", got / 1024, bad, rate, best, lag_, sec);
    return bad || best < atof(argv[3]);
}
