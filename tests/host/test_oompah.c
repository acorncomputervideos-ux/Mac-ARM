/*
 * Oompah's tunes and players on a PC: every voice in tune and about as
 * loud as the others, notes begin when they should, nothing goes over the
 * top, tunes there and back as files, damaged files.
 *   test_oompah FILE.tune...       also: these are tunes, and make a sound
 *   test_oompah wav IN.tune OUT    a tune played into a sound file
 *   test_oompah voices OUT         each voice and drum by turns
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#pragma GCC diagnostic ignored "-Wunused-function"
#include "apps/oompah/tune.h"
#include "apps/oompah/synth.h"
#include "apps/oompah/band.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 30) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)
enum { RATE = 44100, LONG = RATE * 200 };
static struct sy sy;
static int16_t pcm[LONG * 2];
static char file[400000], file2[400000];
static struct tune t, u;

static bool load(const char *name)
{
    FILE *f = fopen(name, "rb");
    int n = f ? (int)fread(file, 1, sizeof file, f) : 0;
    if (f)
        fclose(f);
    return tn_read(&t, file, n);
}
static int all(void)                    /* the tune, and two seconds after it */
{
    int n = 0;
    sy_init(&sy, RATE);
    sy_play(&sy, 0, -1, false);
    while (!sy.over && n + 8192 < LONG)
        sy_render(&sy, &t, pcm + 2 * n, 8192), n += 8192;
    for (int i = 0; i < 11 && n + 8192 < LONG; i++)
        sy_render(&sy, &t, pcm + 2 * n, 8192), n += 8192;
    return n;
}
static void le(FILE *f, uint32_t v, int n) { while (n--) fputc((int)(v & 255), f), v >>= 8; }
static void wav(const char *name, int n)
{
    FILE *f = fopen(name, "wb");
    fwrite("RIFF", 1, 4, f), le(f, 36 + (uint32_t)n * 4, 4), fwrite("WAVEfmt ", 1, 8, f), le(f, 16, 4), le(f, 1, 2), le(f, 2, 2), le(f, RATE, 4), le(f, RATE * 4, 4), le(f, 4, 2), le(f, 16, 2);
    fwrite("data", 1, 4, f), le(f, (uint32_t)n * 4, 4), fwrite(pcm, 4, (size_t)n, f), fclose(f);
}
static double pitch_of(const int16_t *s, int n, double near)    /* by how well it matches itself a while later */
{
    double best = -1e30, at = 0, was[3] = { 0 };
    int from = (int)(near * 0.94), to = (int)(near * 1.06) + 2;
    for (int lag = from; lag <= to; lag++) {
        double c = 0, a = 0, b = 0;
        for (int i = 0; i + to + 1 < n; i++)
            c += (double)s[2 * i] * s[2 * (i + lag)], a += (double)s[2 * i] * s[2 * i], b += (double)s[2 * (i + lag)] * s[2 * (i + lag)];
        c /= sqrt(a * b) + 1;
        was[0] = was[1], was[1] = was[2], was[2] = c;
        if (lag > from + 1 && was[1] >= was[0] && was[1] >= was[2] && was[1] > best)
            best = was[1], at = lag - 1 + 0.5 * (was[0] - was[2]) / (was[0] - 2 * was[1] + was[2]);
    }
    return at;
}
int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "wav")) {
        if (!load(argv[2]))
            return 1;
        wav(argv[3], all());
        return 0;
    }
    tn_new(&t);
    for (int i = 0; i < TN_TRACKS; i++)
        t.track[i].pan = 128, t.track[i].vol = 255, t.track[i].echo = 0;
    t.drum_vol = 255;
    /* each voice */
    int n = 0;
    double loud[SY_INSTS];
    for (int k = 0; k < SY_INSTS; k++) {
        const struct sy_inst *in = &sy_insts[k];
        for (int p = 36; p <= 84; p += 12) {
            sy_init(&sy, RATE);
            sy_note(&sy, 0, k, p, -1);
            int m = RATE;
            sy_render(&sy, &t, pcm + 2 * n, m);
            double want = 440 * pow(2, (p + 12 * in->octave - 69) / 12.0), sum = 0, off = 0;
            for (int i = 0; i < m; i++)
                sum += (double)pcm[2 * (n + i)] * pcm[2 * (n + i)], off += pcm[2 * (n + i)];
            if (p == 60)
                loud[k] = sqrt(sum / m);
            CHECK(sum / m > 200 * 200, "%s %d is silent", in->name, p);
            CHECK(fabs(off / m) < 700, "%s %d leans to one side: %.0f", in->name, p, off / m);
            double turns = sy_inc(&sy, sy.v[0].pitch, 0) * (double)RATE / 4294967296.0;
            CHECK(fabs(1200 * log2(turns / want)) < 0.1, "%s %d: %.3f Hz asked for", in->name, p, turns);
            int len = (int)MAX(RATE / want * 12, 2000);         /* a filter still closing moves the wave along, and a bell's parts don't agree */
            double got = in->wave == W_BELL ? want : RATE / pitch_of(pcm + 2 * (n + (in->cut ? RATE * 7 / 10 : 3000)), len, RATE / want), cents = 1200 * log2(got / want);
            CHECK(fabs(cents) < (in->wave == W_WIDE ? 12 : 5) + (in->cut ? in->vibrato * 100 / 256 : 0), "%s %d: %.2f Hz, wanted %.2f: %.1f cents", in->name, p, got, want, cents);
            sy_let_go(&sy);
            sy_render(&sy, &t, pcm + 2 * (n + m), RATE * 3 / 2);
            CHECK(!sy.v[0].on, "%s %d goes on for ever", in->name, p);
            n = n + m + RATE / 4 < LONG - RATE * 4 ? n + m + RATE / 4 : n;
        }
    }
    for (int d = 0; d < TN_DRUMS; d++) {
        sy_init(&sy, RATE);
        sy_hit(&sy, d, TN_LOUD);
        sy_render(&sy, &t, pcm + 2 * n, RATE * 5 / 4);
        double sum = 0;
        int top = 0;
        for (int i = 0; i < RATE / 5; i++)
            sum += (double)pcm[2 * (n + i)] * pcm[2 * (n + i)], top = MAX(top, ABS(pcm[2 * (n + i)]));
        CHECK(top > 3000 && sy.d[d].t < 0, "%s: %d, and ends", tn_drums[d], top);
        if (argc == 3)
            printf("%-14s %6.0f, %6d at most\n", tn_drums[d], sqrt(sum / (RATE / 5)), top);
        n += RATE;
    }
    if (argc == 3 && !strcmp(argv[1], "voices")) {
        for (int k = 0; k < SY_INSTS; k++)
            printf("%-14s %6.0f\n", sy_insts[k].name, loud[k]);
        wav(argv[2], n);
        return bad != 0;
    }
    for (int k = 0; k < SY_INSTS; k++)
        CHECK(loud[k] > 1000 && loud[k] < 5000, "%s: loudness %.0f", sy_insts[k].name, loud[k]);
    /* the band: everybody with everything, moving; it stays on its stage (the sanitizers watch) and does move */
    for (int k = 0; k < 5; k++)
        for (int i = -1; i < SY_INSTS; i++) {
            static uint32_t first[BAND_H][BAND_W];
            int moved = 0;
            CHECK(k < 4 || band_prop(-1) == P_DRUM, "the drummer drums");
            for (uint32_t now = 0; now < 400; now++) {
                band_paint(k, i, 0xe0524a, (int)(now * 7 % 101), now);
                if (now)
                    moved += memcmp(first, band_px, sizeof first) != 0;
                else
                    memcpy(first, band_px, sizeof first);
            }
            CHECK(moved > 200, "player %d with %d moves", k, i);
        }
    /* steps begin when they should, however the work is cut up */
    for (int swing = 0; swing <= 60; swing += 60) {
        t.tempo = 97, t.swing = (uint8_t)swing;
        sy_init(&sy, RATE);
        sy_play(&sy, 0, 0, true);
        for (int i = 0; i < 900; i++)
            sy_render(&sy, &t, pcm, 1 + i * 7 % 700);
        for (int i = MAX(sy.nmark - SY_MARKS, 0); i < sy.nmark; i++) {
            double want = (i / 2 * 2 + (i & 1 ? 1 + swing / 300.0 : 0)) * RATE * 15.0 / 97;
            CHECK(sy.mark[i % SY_MARKS].step == i % 32 && fabs(sy.mark[i % SY_MARKS].frame - want) < 2, "step %d at %u, not %.1f", i, sy.mark[i % SY_MARKS].frame, want);
        }
        CHECK(sy.nmark > 40, "it goes round");
    }
    /* everything at once is loud, but not over the top; and quick enough */
    tn_new(&t);
    clock_t began = clock();
    for (int k = 0; k < TN_TRACKS; k++) {
        t.track[k].vol = t.track[k].echo = 255;
        for (int i = 0; i < 8; i++)
            for (int j = 0; j < 7; j++)
                tn_put(&t.part[0], k, i * 4, 4, 36 + k * 7 + j * 5);
    }
    memset(t.part[0].drum, TN_LOUD, sizeof t.part[0].drum);
    for (int k = 0; k < SY_INSTS; k++) {
        for (int i = 0; i < TN_TRACKS; i++)
            t.track[i].inst = (uint8_t)k;
        n = all();
        int top = 0;
        for (int i = 0; i < 2 * n; i++)
            top = MAX(top, ABS(pcm[i]));
        CHECK(top > 20000 && top < 32100, "%s, all at once: %d", sy_insts[k].name, top);
        CHECK(ABS(pcm[2 * n - 2]) < 1500, "and it dies away: %d", pcm[2 * n - 2]);
    }
    double took = (double)(clock() - began) / CLOCKS_PER_SEC;
    /* notes in each other's way */
    srand(5);
    for (int round = 0; round < 300; round++) {
        struct tn_part *p = &t.part[0];
        memset(p, 0, sizeof *p);
        for (int i = 0; i < 150; i++) {
            int at = rand() % 32, len = 1 + rand() % 12, pitch = 50 + rand() % 20, got = tn_put(p, 1, at, len, pitch);
            CHECK(got < 0 ? p->count[1] == TN_NOTES : p->n[1][got].at == at && p->n[1][got].pitch == pitch, "put in");
            if (i % 9 == 0 && p->count[1])
                tn_drop(p, 1, rand() % p->count[1]);
        }
        for (int i = 0; i < p->count[1]; i++) {
            const struct tn_note *a = &p->n[1][i];
            CHECK(a->len && a->at + a->len <= 32, "inside");
            for (int j = 0; j < i; j++)
                CHECK(p->n[1][j].pitch != a->pitch || p->n[1][j].at + p->n[1][j].len <= a->at || a->at + a->len <= p->n[1][j].at, "none on top of another");
        }
    }
    /* made up, saved and read again */
    for (int round = 0; round < 200; round++) {
        tn_new(&t);
        tn_seed = (uint32_t)round * 7919 + 1;
        t.tempo = (uint8_t)(40 + rand() % 201), t.swing = (uint8_t)(rand() % 101), t.key = (uint8_t)(rand() % 12), t.scale = (uint8_t)(rand() % TN_SCALES);
        t.norder = (uint8_t)(1 + rand() % TN_ORDER);
        for (int i = 0; i < t.norder; i++)
            t.order[i] = (uint8_t)(rand() % TN_PARTS);
        for (int i = 0; i < TN_TRACKS; i++)
            t.track[i].inst = (uint8_t)(rand() % SY_INSTS), t.track[i].vol = (uint8_t)rand(), t.track[i].mute = rand() & 1;
        for (int i = 0; i < TN_PARTS; i += 1 + rand() % 3)
            tn_make_tune(&t, &t.part[i]), tn_make_drums(&t.part[i]);
        for (int i = 0; i < t.part[0].count[0]; i++)
            CHECK(t.scale == TN_FIVE || t.scale == TN_BLUES || tn_fits(&t, t.part[0].n[0][i].pitch), "in the key");
        CHECK(t.part[0].count[0] >= 8 && t.part[0].count[2] == 12, "something to hear");
        if (round % 50 == 0) {
            t.norder = 2;
            memset(t.order + 2, 0, TN_ORDER - 2);
            n = all();
            CHECK(n > RATE, "played");
        }
        int k = tn_write(&t, file, sizeof file);
        CHECK(k > 0 && tn_read(&u, file, k), "read");
        /* the notes may come in another order, but not here: none are in each other's way */
        CHECK(!memcmp(&t, &u, sizeof t), "there and back, %d", round);
        CHECK(tn_write(&t, file2, 100) < 0, "no room");
        for (int i = 0; i < 40; i++) {
            memcpy(file2, file, (size_t)k);
            for (int j = rand() % 12; j >= 0; j--)
                file2[13 + rand() % (k - 13)] = " \n9xAp0-\xff"[rand() % 9];
            tn_read(&u, file2, i % 3 ? k : 13 + rand() % (k - 13));
            CHECK(u.norder && u.norder <= TN_ORDER && u.tempo >= 40 && u.scale < TN_SCALES && u.track[0].inst < SY_INSTS, "sound, whatever was in it");
            for (int q = 0; q < TN_PARTS; q++)
                for (int w = 0; w < TN_TRACKS; w++)
                    for (int e = 0; e < u.part[q].count[w]; e++)
                        CHECK(u.part[q].n[w][e].at + u.part[q].n[w][e].len <= TN_STEPS && u.part[q].n[w][e].pitch <= TN_HIGH && u.part[q].n[w][e].pitch >= TN_LOW, "a note that can be played");
        }
    }
    CHECK(!tn_read(&u, "Something else", 14) && u.tempo == 116, "not a tune");
    for (int i = 1; i < argc; i++) {
        CHECK(load(argv[i]), "%s is a tune", argv[i]);
        n = all();
        CHECK(n > RATE * 8, "%s: %d seconds", argv[i], n / RATE);
    }
    printf("oompah: %d checks, %d failed; the busiest tunes took %.1f s to play\n", checks, bad, took);
    return bad != 0;
}
