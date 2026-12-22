/* PNG and inflate: against Pillow and zlib's files (mk_png_tests.py), and
 * damaged ones under ASan. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx/png.h"
#include "media/inflate.h"
void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }

static uint8_t *slurp(const char *p, uint32_t *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) { printf("FAIL: no %s\n", p); exit(1); }
    fseek(f, 0, SEEK_END);
    *n = (uint32_t)ftell(f);
    rewind(f);
    uint8_t *b = malloc(*n + 1);
    if (fread(b, 1, *n, f) != *n) exit(1);
    fclose(f);
    return b;
}

int main(int argc, char **argv)
{
    (void)argc;
    int fails = 0, good = 0;
    unsigned seed = 1;
    char path[512], name[200];
    snprintf(path, sizeof path, "%s/list", argv[1]);
    FILE *l = fopen(path, "r");
    while (l && fscanf(l, "%199s", name) == 1) {
        uint32_t n, m, *px;
        int w, h;
        snprintf(path, sizeof path, "%s/%s.png", argv[1], name);
        uint8_t *d = slurp(path, &n);
        snprintf(path, sizeof path, "%s/%s.rgb", argv[1], name);
        uint8_t *want = slurp(path, &m);
        int r = png_decode(d, n, &px, &w, &h);
        if (r || (uint32_t)(w * h * 3) != m) { printf("FAIL: %s: %d\n", name, r); fails++; continue; }
        int worst = 0;
        for (int i = 0; i < w * h; i++)
            for (int k = 0; k < 3; k++)
                worst = MAX(worst, abs((int)(px[i] >> (16 - 8 * k) & 255) - want[i * 3 + k]));
        if (worst > 1) { printf("FAIL: %s: off by %d\n", name, worst); fails++; }
        good++;
        /* the same with how clear each pixel is */
        uint32_t *cl, an;
        snprintf(path, sizeof path, "%s/%s.a", argv[1], name);
        uint8_t *alpha = slurp(path, &an);
        int off = png_decode_clear(d, n, &cl, &w, &h) || an != (uint32_t)(w * h);
        for (int i = 0; i < w * h && !off; i++)
            off = abs((int)(255 - (cl[i] >> 24)) - alpha[i]) > 1 || (cl[i] & 0xffffff) != px[i];
        if (off) { printf("FAIL: %s: its clear parts\n", name); fails++; }
        free(cl);
        free(alpha);
        uint8_t *e;
        uint32_t en, *px2;
        int w2, h2;
        if (png_encode(px, w, h, w, &e, &en) || png_decode(e, en, &px2, &w2, &h2) || w2 != w || h2 != h ||
            memcmp(px, px2, (size_t)w * h * 4)) { printf("FAIL: %s: round trip\n", name); fails++; }
        else {
            snprintf(path, sizeof path, "%s/%s.ours.png", argv[1], name);
            FILE *f = fopen(path, "wb");
            fwrite(e, 1, en, f);
            fclose(f);
            free(px2);
            free(e);
        }
        free(px);
        for (int t = 0; t < 300; t++) {                     /* damage it */
            uint32_t cut = t % 3 ? n : 1 + (uint32_t)rand_r(&seed) % n;
            uint8_t *c = malloc(cut);
            memcpy(c, d, cut);
            for (int k = 0; k < 1 + t % 5; k++)
                c[(uint32_t)rand_r(&seed) % cut] = (uint8_t)rand_r(&seed);
            if (!png_decode(c, cut, &px, &w, &h))
                free(px);
            free(c);
        }
        uint8_t out[5000];
        for (int t = 0; t < 2000; t++) {                    /* and noise straight into inflate */
            uint8_t junk[200];
            for (int k = 0; k < 200; k++) junk[k] = (uint8_t)rand_r(&seed);
            inflate_raw(junk, 200, out, sizeof out, NULL);
        }
        free(d);
        free(want);
    }
    printf("png: %d pictures, %s\n", good, fails || !good ? "FAILED" : "all as Pillow reads them");
    return fails || !good;
}
