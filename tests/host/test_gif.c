/* GIF decoder test (original): each file of a folder against raw frames
 * Pillow made; then damaged copies (under AddressSanitizer). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx/gif.h"

void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
static uint8_t *slurp(const char *p, uint32_t *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = (uint32_t)ftell(f); rewind(f);
    uint8_t *b = malloc(*n + 1);
    if (fread(b, 1, *n, f) != *n) exit(2);
    fclose(f);
    return b;
}
int main(int c, char **v)
{
    int fails = 0, files = 0, shown = 0;
    char p[600];
    for (int i = 0; ; i++) {
        uint32_t n, rn;
        snprintf(p, sizeof p, "%s/%d.gif", c > 1 ? v[1] : ".", i);
        uint8_t *d = slurp(p, &n);
        if (!d) break;
        snprintf(p, sizeof p, "%s/%d.raw", v[1], i);
        uint8_t *raw = slurp(p, &rn);
        struct gif *g = gif_open(d, n);
        int w = 0, h = 0, k = 0;
        files++;
        if (!g) { printf("FAIL %d: not opened\n", i); fails++; continue; }
        gif_size(g, &w, &h, &k);
        if (rn != (uint32_t)(w * h * 3 * k)) { printf("FAIL %d: %dx%d, %d frames, %u bytes expected\n", i, w, h, k, rn); fails++; }
        else for (int f = 0; f < k; f++) {
            const uint32_t *px = gif_frame(g, f);
            const uint8_t *q = raw + (size_t)f * (size_t)(w * h * 3);
            int bad = 0;
            for (int j = 0; j < w * h; j++)
                bad += (px[j] & 0xffffff) != ((uint32_t)q[3 * j] << 16 | (uint32_t)q[3 * j + 1] << 8 | q[3 * j + 2]);
            if (bad) { printf("FAIL %d frame %d: %d pixels differ\n", i, f, bad); fails++; }
            shown++;
        }
        gif_frame(g, 0);
        gif_close(g);
        srand((unsigned)i);
        for (int t = 0; t < 300; t++) {                  /* damaged and cut short, in a buffer of just that size */
            uint32_t m = t % 3 ? n : 1 + (uint32_t)rand() % n;
            uint8_t *e = malloc(m);
            memcpy(e, d, m);
            for (int j = rand() % 12; j >= 0; j--) e[(uint32_t)rand() % (t % 2 ? m : MIN(m, 60u))] = (uint8_t)rand();
            if (m > 9) { e[7] &= 1; e[9] &= 1; }         /* keep it small */
            struct gif *x = gif_open(e, m);
            if (x) { gif_size(x, &w, &h, &k); for (int f = 0; f < MIN(k, 6); f++) gif_frame(x, f); gif_close(x); }
            free(e);
        }
        free(d); free(raw);
    }
    printf("gif: %d files, %d frames, %s\n", files, shown, fails || !files ? "FAILED" : "all as Pillow shows them");
    return fails || !files;
}
