/*
 * Galley's PDF engine on a PC.
 *   test_galley FONTS FILE.pdf...        every page draws; then damaged copies
 *   test_galley FONTS draw FILE DPI OUT  pages as OUT-1.ppm and on
 *   test_galley FONTS words FILE         the words of each page
 */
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
#include "apps/common/letters.h"
#include "apps/galley/page.h"
#include "gfx/jpeg.h"

static int64_t held, most;
static void *og_alloc(size_t n)
{
    size_t *p = n < (56u << 20) && held + (int64_t)n < (50 << 20) ? calloc(1, n + 16) : NULL;
    if (!p)
        return NULL;
    *p = n;
    held += (int64_t)n;
    most = MAX(most, held);
    return (uint8_t *)p + 16;
}
static void og_free(void *p)
{
    if (p) {
        held -= (int64_t) * (size_t *)(void *)((uint8_t *)p - 16);
        free((uint8_t *)p - 16);
    }
}
static struct slice fonts[12];
static struct slice pg_outline(int i) { return fonts[i]; }
static clock_t until;
static bool pg_stop(void) { return until && clock() > until; }
void *kmalloc(size_t n) { return calloc(1, n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
static uint32_t *pg_jpeg(const uint8_t *p, uint32_t n, int *w, int *h, int ww, int wh)
{
    uint32_t *px, *o = NULL;
    (void)ww, (void)wh;
    if (jpeg_decode(p, n, &px, w, h))
        return NULL;
    o = og_alloc((size_t)*w * (size_t)*h * 4);
    if (o)
        memcpy(o, px, (size_t)*w * (size_t)*h * 4);
    free(px);
    return o;
}
static uint8_t *slurp(const char *name, uint32_t *n)
{
    FILE *f = fopen(name, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = (uint32_t)ftell(f);
    rewind(f);
    uint8_t *p = malloc(*n + 1);
    if (fread(p, 1, *n, f) != *n)
        exit(1);
    fclose(f);
    return p;
}
int main(int argc, char **argv)
{
    static const char *const fam[] = { "serif", "grotesque", "typewriter" }, *const st[] = { "plain", "bold", "italic", "bolditalic" };
    uint32_t n;
    int bad = 0;
    for (int i = 0; i < 12; i++) {
        char t[300];
        snprintf(t, sizeof t, "%s/ninefold-outline-%s-%s.ttf", argv[1], fam[i / 4], st[i % 4]);
        fonts[i].p = slurp(t, &fonts[i].n);
        struct ofont f;
        if (!fonts[i].p || !of_open(&f, fonts[i].p, fonts[i].n))
            return printf("no font %s\n", t), 1;
    }
    if (argc >= 6 && !strcmp(argv[2], "draw")) {
        uint8_t *p = slurp(argv[3], &n);
        if (!p || !pd_open(p, n))
            return printf("%s: %s\n", argv[3], pd_trouble ? pd_trouble : "?"), 1;
        fx z = fx_div(FXI(atoi(argv[4])), FXI(72));
        for (int i = 0; i < pd_npages && i < 40; i++) {
            int w, h;
            pg_size(i, &w, &h);
            w = (int)(((int64_t)w * z + FX1 / 2) >> 20), h = (int)(((int64_t)h * z + FX1 / 2) >> 20);
            uint32_t *px = malloc((size_t)w * (size_t)h * 4);
            clock_t t = clock();
            pg_draw(i, px, w, h, z);
            char name[300];
            snprintf(name, sizeof name, "%s-%d.ppm", argv[5], i + 1);
            printf("page %d: %d by %d, %d letters, %ld ms, %ld KB at most\n", i + 1, w, h, pg_ntext, (long)((clock() - t) / 1000), (long)(most >> 10));
            FILE *f = fopen(name, "wb");
            fprintf(f, "P6 %d %d 255\n", w, h);
            for (int k = 0; k < w * h; k++)
                fputc((int)(px[k] >> 16 & 255), f), fputc((int)(px[k] >> 8 & 255), f), fputc((int)(px[k] & 255), f);
            fclose(f);
            free(px);
        }
        return 0;
    }
    if (argc >= 4 && !strcmp(argv[2], "words")) {
        uint8_t *p = slurp(argv[3], &n);
        if (!p || !pd_open(p, n))
            return 1;
        for (int i = 0; i < pd_npages; i++) {
            pg_draw(i, NULL, 600, 800, FX1);
            for (int k = 0; k < pg_ntext; k++) {
                char t[4];
                if (k && ABS(pg_text[k].y1 - pg_text[k - 1].y1) > 40)
                    putchar('\n');
                else if (k && pg_text[k].x0 - pg_text[k - 1].x1 > (pg_text[k].y1 - pg_text[k].y0) / 6)
                    putchar(' ');
                fwrite(t, 1, (size_t)tk_put_utf8(t, pg_text[k].u), stdout);
            }
            putchar('\n');
        }
        return 0;
    }
    int pages = 0, broken = 0, opened = 0;
    static uint32_t px[700 * 900];
    srand(7);
    for (int i = 2; i < argc; i++) {
        uint8_t *p = slurp(argv[i], &n);
        if (!p || !pd_open(p, n)) {
            printf("FAIL %s: %s\n", argv[i], pd_trouble ? pd_trouble : "not there");
            bad++;
            continue;
        }
        for (int k = 0; k < pd_npages && k < 12; k++, pages++) {
            int ink = 0;
            pg_draw(k, px, 700, 900, FX1);
            for (int q = 0; q < 700 * 900; q++)
                ink += px[q] != 0xffffff;
            if (ink < 20)
                printf("FAIL %s page %d is blank\n", argv[i], k + 1), bad++;
        }
        pd_close(), pg_forget();
        if (held)
            printf("FAIL %s: %ld bytes kept\n", argv[i], (long)held), bad++, held = 0;
        for (int r = 0; r < 40; r++) {
            uint8_t *q = malloc(n);     /* its exact size, so that reading past it shows */
            memcpy(q, p, n);
            uint32_t len = r % 5 ? n : 1 + (uint32_t)rand() % n;
            for (int k = rand() % 60; k >= 0; k--)
                q[(uint32_t)rand() % n] = (uint8_t)(rand() % 3 ? "0123456789/<>[]() "[rand() % 18] : rand());
            for (int k = r % 2 ? rand() % 30 : 0; k > 0; k--) {     /* enormous numbers */
                uint32_t at = (uint32_t)rand() % n;
                for (int j = rand() % 12; at < n && j >= 0; at++)
                    if (q[at] >= '0' && q[at] <= '9')
                        q[at] = '9', j--;
                    else if (q[at] == ' ' && j-- % 3 == 0)
                        q[at] = "9-"[rand() % 2];
            }
            if (len < n)
                q = realloc(q, len);
            until = clock() + CLOCKS_PER_SEC / 4;
            if (pd_open(q, len)) {
                opened++;
                for (int k = 0; k < pd_npages && k < 2; k++)
                    pg_draw(k, r % 3 ? px : NULL, 350, 450, FX1 / 2);
            }
            until = 0;
            pd_close(), pg_forget();
            if (held)
                printf("FAIL %s damaged: %ld bytes kept\n", argv[i], (long)held), bad++, held = 0;
            free(q);
            broken++;
        }
        free(p);
    }
    printf("galley: %d files, %d pages, %d damaged copies (%d opened), %d failed\n", argc - 2, pages, broken, opened, bad);
    return bad != 0;
}
