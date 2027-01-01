/* WebP decoder test (original): each file of a folder against raw RGBA
 * frames from Pillow; then damaged copies (under AddressSanitizer). Lossless
 * ones must be just so; lossy ones within a whisker, as the mixing of the
 * colours between samples is rounded differently. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx/webp.h"

void *kmalloc(size_t n) { return n > 1u << 30 ? NULL : malloc(n); }
void *kzalloc(size_t n) { return n > 1u << 30 ? NULL : calloc(1, n); }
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
    int fails = 0, files = 0, shown = 0, worst = 0, tries = c > 2 ? atoi(v[2]) : 60;
    char p[600];
    for (int i = 0; ; i++) {
        uint32_t n, rn, hn;
        snprintf(p, sizeof p, "%s/%d.webp", v[1], i);
        uint8_t *d = slurp(p, &n);
        if (!d) break;
        snprintf(p, sizeof p, "%s/%d.raw", v[1], i);
        uint8_t *raw = slurp(p, &rn);
        snprintf(p, sizeof p, "%s/%d.how", v[1], i);
        uint8_t *how = slurp(p, &hn);
        struct webp *g = webp_open(d, n);
        int w = 0, h = 0, k = 0, most = how[0] == '1' ? 0 : 3;
        files++;
        if (!g) { printf("FAIL %d: not opened\n", i); fails++; continue; }
        webp_size(g, &w, &h, &k);
        if (rn != (uint32_t)(w * h * 4 * k)) { printf("FAIL %d: %dx%d, %d frames, %u bytes expected\n", i, w, h, k, rn); fails++; }
        else for (int f = 0; f < k; f++) {
            const uint32_t *px = webp_frame(g, f);
            const uint8_t *q = raw + (size_t)f * (size_t)(w * h * 4);
            int bad = 0, far = 0;
            if (!px) { printf("FAIL %d frame %d: nothing\n", i, f); fails++; continue; }
            for (int j = 0; j < w * h; j++) {
                int a = q[4 * j + 3], off = abs(255 - a - (int)(px[j] >> 24));
                for (int t = 0; t < 3; t++) {
                    int is = (int)(px[j] >> (16 - 8 * t) & 255), want = (q[4 * j + t] * a + 255 * (255 - a) + 127) / 255;
                    off = abs(is - want) > off ? abs(is - want) : off;
                }
                bad += off > most + (k > 1 && a != 255);
                far = off > far ? off : far;
            }
            worst = far > worst ? far : worst;
            if (bad) { printf("FAIL %d frame %d (%dx%d): %d pixels differ, by %d\n", i, f, w, h, bad, far); fails++; }
            shown++;
        }
        webp_close(g);
        srand((unsigned)i);
        for (int t = 0; t < (w * h > 100000 ? tries / 10 : tries); t++) {       /* damaged and cut short, in a buffer of just that size */
            uint32_t m = t % 3 ? n : 1 + (uint32_t)rand() % n;
            uint8_t *e = malloc(m);
            memcpy(e, d, m);
            for (int j = 0; j < 1 + t % 6 && t % 3; j++)
                e[t % 2 ? (uint32_t)rand() % m : (uint32_t)rand() % (m < 60 ? m : 60)] = (uint8_t)rand();
            struct webp *b = webp_open(e, m);
            if (b) {
                webp_size(b, &w, &h, &k);
                if ((int64_t)w * h < 2000000)
                    webp_frame(b, k - 1 < 3 ? k - 1 : 3);
            }
            webp_close(b);
            free(e);
        }
        free(d), free(raw), free(how);
    }
    printf("webp: %d files, %d frames, %d failures (furthest off: %d)\n", files, shown, fails, worst);
    return fails || !files;
}
