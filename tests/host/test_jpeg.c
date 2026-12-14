/*
 * Host test for the JPEG decoder (src/gfx/jpeg.c): every picture made by
 * tests/host/mk_jpeg_tests.py against the pixels Pillow's libjpeg decodes
 * from it, then damaged and truncated copies, which must be refused or
 * decoded without touching memory outside the buffers (run under
 * AddressSanitizer and UndefinedBehaviorSanitizer).
 *
 *     test_jpeg DIR      (DIR/list.txt, DIR/NAME.jpg, DIR/NAME.rgb)
 *
 * The two decoders' integer inverse DCTs round differently, and libjpeg
 * upsamples colour slightly differently at the picture's edges, so the
 * pixels may differ a little: on average under half a level in 255, and
 * at most four levels anywhere (three, in practice).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx/jpeg.h"
#include "errors.h"

void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static uint8_t *read_file(const char *path, uint32_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n + 1);
    if (d && fread(d, 1, (size_t)n, f) != (size_t)n) {
        free(d);
        d = NULL;
    }
    fclose(f);
    *len = (uint32_t)n;
    return d;
}

static void compare(const char *dir, const char *name, int w, int h)
{
    char path[600];
    uint32_t jl, rl;
    snprintf(path, sizeof path, "%s/%s.jpg", dir, name);
    uint8_t *jpg = read_file(path, &jl);
    snprintf(path, sizeof path, "%s/%s.rgb", dir, name);
    uint8_t *ref = read_file(path, &rl);
    if (!jpg || !ref || rl != (uint32_t)w * (uint32_t)h * 3) {
        CHECK(0, "%s: test files missing", name);
        free(jpg);
        free(ref);
        return;
    }
    uint32_t *px = NULL;
    int ow = 0, oh = 0;
    int r = jpeg_decode(jpg, jl, &px, &ow, &oh);
    CHECK(r == 0 && ow == w && oh == h, "%s: decoded (%d), %dx%d, want %dx%d", name, r, ow, oh, w, h);
    if (!r && ow == w && oh == h) {
        long long sum = 0;
        int worst = 0;
        for (int i = 0; i < w * h; i++)
            for (int k = 0; k < 3; k++) {
                int got = (int)(px[i] >> (16 - 8 * k) & 255), want = ref[3 * i + k];
                int d = abs(got - want);
                sum += d;
                if (d > worst)
                    worst = d;
            }
        double mean = (double)sum / (3.0 * w * h);
        printf("  %-28s %4dx%-4d  mean difference %.3f, largest %d\n", name, w, h, mean, worst);
        CHECK(mean < 0.5 && worst <= 4, "%s: differs from libjpeg (mean %.3f, largest %d)", name, mean, worst);
    }
    free(px);

    /* damaged copies: anything may come out, but nothing out of bounds */
    uint8_t *bad = malloc(jl);
    srand(77);
    int decoded = 0;
    int rounds = w * h > 100000 ? 6 : 150;      /* fewer for the full-screen pictures */
    for (int n = 0; n < rounds; n++) {
        memcpy(bad, jpg, jl);
        int flips = 1 + rand() % 8;
        for (int k = 0; k < flips; k++) {
            uint32_t at = (uint32_t)rand() % jl;
            bad[at] = (uint8_t)(rand() % 3 ? bad[at] ^ (1u << (rand() % 8)) : (unsigned)rand());
        }
        uint32_t len = rand() % 6 == 0 ? (uint32_t)rand() % jl : jl;
        uint32_t *p = NULL;
        int bw, bh;
        if (jpeg_decode(bad, len, &p, &bw, &bh) == 0) {
            decoded++;
            CHECK(p && bw > 0 && bh > 0, "%s: a damaged copy decoded to nothing", name);
        }
        free(p);
    }
    /* cut short at 24 places */
    for (uint32_t len = 0; len < jl; len += jl / 24 + 1) {
        uint32_t *p = NULL;
        int bw, bh;
        if (jpeg_decode(jpg, len, &p, &bw, &bh) == 0)
            CHECK(p != NULL, "%s: cut to %u bytes", name, len);
        free(p);
    }
    (void)decoded;
    free(bad);
    free(jpg);
    free(ref);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_jpeg DIR\n");
        return 2;
    }
    char path[600];
    snprintf(path, sizeof path, "%s/list.txt", argv[1]);
    FILE *f = fopen(path, "r");
    if (!f) {
        printf("test_jpeg: no %s\n", path);
        return 1;
    }
    char name[256];
    int w, h, n = 0;
    while (fscanf(f, "%255s %d %d", name, &w, &h) == 3) {
        compare(argv[1], name, w, h);
        n++;
    }
    fclose(f);

    /* not JPEGs, and JPEGs it doesn't read */
    static const uint8_t png[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    uint32_t *p = NULL;
    int bw, bh;
    CHECK(jpeg_decode(png, sizeof png, &p, &bw, &bh) == E_INVAL, "a PNG is refused");
    static const uint8_t lossless[] = { 0xFF, 0xD8, 0xFF, 0xC3, 0, 11, 8, 0, 1, 0, 1, 1, 1, 0x11, 0, 0xFF, 0xD9 };
    CHECK(jpeg_decode(lossless, sizeof lossless, &p, &bw, &bh) == E_INVAL, "a lossless JPEG is refused");
    static const uint8_t empty[] = { 0xFF, 0xD8, 0xFF, 0xD9 };
    CHECK(jpeg_decode(empty, sizeof empty, &p, &bw, &bh) == E_INVAL, "a JPEG with no picture is refused");

    if (fails) {
        printf("jpeg: %d of %d checks failed\n", fails, checks);
        return 1;
    }
    printf("jpeg: %d pictures; all %d checks passed\n", n, checks);
    return 0;
}
