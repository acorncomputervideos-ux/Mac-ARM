/*
 * Host test for src/media/mp3.c: decodes the files tests/host/mk_mp3_tests.py
 * made and compares the sound with ffmpeg's decoding of them (signal to
 * noise ratio, and the same length once LAME's delay and padding are
 * taken off), then decodes thousands of damaged copies (built with the
 * address and undefined-behaviour sanitizers, so a bad read fails).
 *
 *   test_mp3 DIR
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "media/mp3.h"

static int failures;
static int fuzz_rounds = 40;            /* damaged copies of each file (argv[2] sets it) */
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint8_t *load(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = malloc((size_t)*n + 1);
    if (fread(p, 1, (size_t)*n, f) != (size_t)*n)
        *n = 0;
    fclose(f);
    return p;
}

static long skip_id3(const uint8_t *p, long n)
{
    if (n >= 10 && !memcmp(p, "ID3", 3))
        return 10 + ((long)(p[6] & 127) << 21 | (long)(p[7] & 127) << 14 | (long)(p[8] & 127) << 7 | (p[9] & 127));
    return 0;
}

/* Decode a whole file as a player would: find a frame, decode it, move on.
 * Returns the stereo samples made (out may be NULL); info gets the Xing tag. */
static long decode_all(const uint8_t *p, long n, int16_t *out, long cap, struct mp3_info *info, int *rate)
{
    static struct mp3_decoder d;
    static int16_t pcm[MP3_MAX_SAMPLES * 2];
    mp3_init(&d);
    long at = skip_id3(p, n), made = 0;
    if (at > n)
        at = n;
    bool first = true;
    info->frames = 0;
    info->delay = info->padding = -1;
    while (at < n) {
        struct mp3_header h;
        int k = mp3_find(p + at, (int)(n - at), &h);
        if (k < 0)
            break;
        at += k;
        if (at + h.bytes > n)
            break;
        if (first) {
            mp3_xing(p + at, h.bytes, info);
            first = false;
        }
        int got = mp3_decode(&d, p + at, h.bytes, pcm, &h);
        if (rate)
            *rate = h.rate;
        if (got < 0) {
            at++;
            continue;
        }
        at += h.bytes;
        for (int i = 0; i < got && out; i++)
            if (made + i < cap) {
                out[2 * (made + i)] = pcm[2 * i];
                out[2 * (made + i) + 1] = pcm[2 * i + 1];
            }
        made += got;
    }
    return made;
}

static void compare(const char *dir, const char *name, int rate, int nch)
{
    char path[512];
    long n, rn;
    snprintf(path, sizeof path, "%s/%s.mp3", dir, name);
    uint8_t *p = load(path, &n);
    snprintf(path, sizeof path, "%s/%s.pcm", dir, name);
    uint8_t *r = load(path, &rn);
    CHECK(p && r);
    if (!p || !r)
        return;
    const int16_t *ref = (const int16_t *)r;
    long ref_len = rn / (2 * nch);
    long cap = ref_len + 1152 * 8;
    int16_t *out = calloc((size_t)cap * 2, sizeof *out);
    struct mp3_info info;
    int got_rate = 0;
    clock_t t0 = clock();
    long made = decode_all(p, n, out, cap, &info, &got_rate);
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    if (made > cap)
        made = cap;
    /* LAME's gapless information: take the encoder delay (and the
     * decoder's own 529 samples) off the start, the padding off the end */
    long start = 0, len = made;
    if (info.delay >= 0) {
        start = info.delay + 529;
        len = (long)info.frames * (rate >= 32000 ? 1152 : 576) - info.delay - info.padding;
        if (start + len > made)
            len = made - start;
    }
    double sig = 0, err = 0;
    long cmp = len < ref_len ? len : ref_len;
    for (long i = 0; i < cmp; i++)
        for (int c = 0; c < 2; c++) {          /* mono: both sides must be the one channel */
            double a = ref[nch * i + (nch == 2 ? c : 0)], b = out[2 * (start + i) + c];
            sig += a * a;
            err += (a - b) * (a - b);
        }
    double snr = err > 0 ? 10 * log10(sig / err) : 200;
    printf("%-16s %5d Hz %d ch: %ld samples (ffmpeg %ld), SNR %.1f dB, %.0fx real time\n", name, got_rate, nch,
           len, ref_len, snr, secs > 0 ? (double)made / rate / secs : 0.0);
    CHECK(got_rate == rate);
    CHECK(len == ref_len);
    CHECK(snr > 70);
    /* damaged copies: nothing may go wrong (the sanitizers watch) */
    uint8_t *bad = malloc((size_t)n);
    srand(1234);
    for (int k = 0; k < fuzz_rounds; k++) {
        memcpy(bad, p, (size_t)n);
        int changes = 1 + rand() % 40;
        for (int c = 0; c < changes; c++) {
            long at = rand() % n;
            if (rand() % 4 == 0)
                bad[at] = 0xFF;
            else
                bad[at] ^= (uint8_t)(1 << (rand() % 8));
        }
        long cut = rand() % 3 == 0 ? rand() % n : n;
        struct mp3_info i2;
        decode_all(bad, cut, NULL, 0, &i2, NULL);
    }
    free(bad);
    free(out);
    free(p);
    free(r);
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    if (argc > 2)
        fuzz_rounds = atoi(argv[2]);
    char path[512];
    snprintf(path, sizeof path, "%s/cases.txt", argv[1]);
    FILE *f = fopen(path, "r");
    CHECK(f != NULL);
    char name[128];
    int rate, nch, cases = 0;
    while (f && fscanf(f, "%127s %d %d", name, &rate, &nch) == 3) {
        compare(argv[1], name, rate, nch);
        cases++;
    }
    if (f)
        fclose(f);
    CHECK(cases >= 10);
    /* random bytes: no frames, or nonsense ones */
    srand(99);
    uint8_t junk[20000];
    for (int k = 0; k < 200; k++) {
        for (size_t i = 0; i < sizeof junk; i++)
            junk[i] = (uint8_t)(rand() % 7 == 0 ? 0xFF : rand());
        struct mp3_info i2;
        decode_all(junk, sizeof junk, NULL, 0, &i2, NULL);
    }
    /* headers */
    struct mp3_header h;
    const uint8_t l3[4] = { 0xFF, 0xFB, 0x90, 0x64 };   /* MPEG-1 L3 128k 44.1 joint */
    CHECK(mp3_header(l3, &h) && h.mpeg1 && h.bitrate == 128 && h.rate == 44100 && h.bytes == 417 && h.channels == 2);
    const uint8_t l2[4] = { 0xFF, 0xFD, 0x90, 0x64 };   /* layer II: not ours */
    CHECK(!mp3_header(l2, &h));
    const uint8_t free_[4] = { 0xFF, 0xFB, 0x00, 0x64 };   /* free format */
    CHECK(!mp3_header(free_, &h));
    if (failures) {
        printf("mp3: %d FAILED\n", failures);
        return 1;
    }
    printf("mp3: all checks passed (%d files)\n", cases);
    return 0;
}
