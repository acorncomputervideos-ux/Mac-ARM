/* apps/pressroom/ipp.h: printers' answers whole and damaged, and rows of
 * pixels packed and unpacked again by a reader written apart from it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#define ksnprintf snprintf
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof *(a))
#include "apps/pressroom/ipp.h"

static int bad, checks;
#define CHECK(x) do { checks++; if (!(x)) printf("line %d: %s\n", __LINE__, #x), bad++; } while (0)

static uint32_t seed = 1;
static uint32_t rnd(uint32_t n) { seed = seed * 1103515245u + 12345u; return (seed >> 8) % n; }

static uint8_t pk[4000];
static uint32_t at;
static void b8(int v) { pk[at++] = (uint8_t)v; }
static void b16(int v) { b8(v >> 8), b8(v); }
static void raw(const char *s, int n) { memcpy(pk + at, s, (size_t)n), at += (uint32_t)n; }
static void rr(const char *name, int nn, int type, int ttl) { raw(name, nn), b16(type), b16(0x8001), b16(0), b16(ttl); }
#define N(s) s, (int)sizeof s - 1

static void answer(void)                /* as a printer gives it, with names pointed back at */
{
    at = 0;
    b16(7), b16(0x8400), b16(0), b16(1), b16(0), b16(3);
    rr(N("\x04_ipp\x04_tcp\x05local\0"), 12, 120), b16(12), raw(N("\x09H.P. Desk\xc0\x0c"));    /* at 39 */
    int who = 39;
    char w[2] = { (char)(0xc0 | who >> 8), (char)who };
    rr(w, 2, 33, 120), b16(6 + 7), b16(0), b16(0), b16(631), raw(N("\x04pogo\xc0\x16"));
    rr(w, 2, 16, 120), b16(1 + 12 + 1 + 9 + 1 + 9), raw(N("\x0crp=ipp/room1")), raw(N("\x09ty=DeskJt")), raw(N("\x09note=Hall"));
    rr(N("\x04pogo\x05local\0"), 1, 120), b16(4), raw(N("\x0a\x00\x02\x09"));
}

static uint8_t *unrow(const uint8_t *p, const uint8_t *end, uint8_t *row, int w, int size, int *times)
{
    *times = *p++ + 1;
    int x = 0;
    while (x < w) {
        if (p >= end)
            return NULL;
        int c = *p++, k = c < 128 ? c + 1 : 257 - c, lit = c > 128;
        if (c == 128 || x + k > w || p + (lit ? k : 1) * size > end)
            return NULL;
        for (int i = 0; i < k; i++)
            memcpy(row + (x + i) * size, p + (lit ? i : 0) * size, (size_t)size);
        p += (lit ? k : 1) * size, x += k;
    }
    return (uint8_t *)(uintptr_t)p;
}

int main(void)
{
    /* finding */
    uint8_t q[1500];
    uint32_t n = md_ask(q, sizeof q, 7, false);
    CHECK(n > 12 && q[1] == 7 && q[5] == 1 && !memcmp(q + 12, "\x04_ipp\x04_tcp\x05local\0\0\x0c\x80\x01", 22));
    answer();
    md_hear(pk, at);
    CHECK(pr_n == 1);
    CHECK(!strcmp(pr_list[0].name, "H.P. Desk") && !strcmp(pr_list[0].path, "ipp/room1") && !strcmp(pr_list[0].place, "Hall") && !strcmp(pr_list[0].make, "DeskJt"));
    CHECK(pr_list[0].ip == 0x0a000209 && pr_list[0].port == 631 && pr_ready(&pr_list[0]));
    md_hear(pk, at);
    CHECK(pr_n == 1);
    uint8_t keep[4000];
    uint32_t len = at;
    memcpy(keep, pk, sizeof keep);
    for (int i = 0; i < 60000; i++) {
        uint32_t k = i & 1 ? len : 1 + rnd(len);
        uint8_t *d = malloc(k);         /* (its very own size, so that a step outside shows) */
        memcpy(d, keep, k);
        for (int j = (int)rnd(6); j > 0; j--)
            d[rnd(k)] = (uint8_t)rnd(256);
        if (i % 50 == 0)
            pr_n = 0;
        md_hear(d, k);
        CHECK(pr_n >= 0 && pr_n <= PR_MOST);
        free(d);
        if (i % 7 == 0)
            CHECK(md_ask(q, sizeof q, 1, true) <= sizeof q);
    }

    /* what a printer says of itself */
    static uint8_t buf[4000];
    struct out o = { buf, 0, sizeof buf, false };
    o_16(&o, 0x101), o_16(&o, 0), o_32(&o, 5), o_8(&o, 1);
    ipp_text(&o, 0x47, "attributes-charset", "utf-8");
    o_8(&o, 4);
    ipp_text(&o, 0x41, "printer-make-and-model", "Lumen 12");
    ipp_attr(&o, 0x23, "printer-state", "\0\0\0\3", 4);
    ipp_attr(&o, 0x22, "color-supported", "\1", 1);
    ipp_text(&o, 0x49, "document-format-supported", "application/pdf"), ipp_text(&o, 0x49, "", "image/pwg-raster");
    ipp_text(&o, 0x44, "sides-supported", "one-sided"), ipp_text(&o, 0x44, "", "two-sided-long-edge");
    ipp_text(&o, 0x44, "media-supported", "iso_a4_210x297mm"), ipp_text(&o, 0x44, "", "na_letter_8.5x11in");
    ipp_text(&o, 0x44, "printer-state-reasons", "media-empty-error");
    ipp_attr(&o, 0x32, "pwg-raster-document-resolution-supported", "\0\0\1\x2c\0\0\1\x2c\3", 9);
    ipp_text(&o, 0x44, "pwg-raster-document-type-supported", "srgb_8");
    o_8(&o, 3);
    static struct ipp_about a;
    CHECK(!o.full && ipp_read(&a, buf, o.n));
    CHECK(a.pdf && a.pwg && a.pwg_rgb && a.colour && a.two_sided && a.state == 3 && a.nres == 1 && a.res[0] == 300);
    CHECK(a.nmedia == 2 && !strcmp(a.media[1], "na_letter_8.5x11in"));
    CHECK(ipp_problem(&a) != NULL);
    for (int i = 0; i < 60000; i++) {
        uint32_t k = i & 1 ? o.n : 1 + rnd(o.n);
        uint8_t *d = malloc(k);
        memcpy(d, buf, k);
        for (int j = (int)rnd(6); j > 0; j--)
            d[rnd(k)] = (uint8_t)rnd(256);
        memset(&a, 0, sizeof a);
        ipp_read(&a, d, k);
        ipp_problem(&a);
        for (int m = 0, x, y; m < a.nmedia; m++) {
            char s[60];
            paper_size(a.media[m], &x, &y), paper_name(a.media[m], s, sizeof s);
        }
        CHECK(a.nmedia <= 48 && a.nres <= 12 && a.nwhy <= 8 && a.ninks <= 10);
        free(d);
    }
    struct ipp_job j = { .title = "A", .format = "image/pwg-raster", .media = "iso_a4_210x297mm", .copies = 2, .dpi = 300 };
    for (uint32_t cap = 0; cap < 600; cap++) {                  /* no room is no harm */
        uint8_t *d = malloc(cap + 1);
        struct out t = { d, 0, cap, false };
        ipp_ask_print(&t, 1, "ipp://a/ipp/print", &j), ipp_ask_about(&t, 1, "ipp://a/"), ipp_ask_job(&t, IPP_JOB, 1, "ipp://a/", 3);
        CHECK(t.n <= cap);
        free(d);
    }

    /* paper */
    int w, h;
    CHECK(paper_size("iso_a4_210x297mm", &w, &h) && w == 21000 && h == 29700);
    CHECK(paper_size("na_letter_8.5x11in", &w, &h) && w == 21590 && h == 27940);
    CHECK(!paper_size("nonsense", &w, &h));

    /* rows of pixels */
    for (int i = 0; i < 20000; i++) {
        int size = i & 1 ? 3 : 1, wide = 1 + (int)rnd(700), times = 1 + (int)rnd(256), got;
        uint8_t *p = malloc((size_t)(wide * size)), *u = malloc((size_t)(wide * size));
        uint32_t most = raster_most(wide, size), some = 1 + rnd(4);
        for (int x = 0; x < wide; ) {
            int run = rnd(3) ? 1 + (int)rnd(some * 3) : 1 + (int)rnd(300);
            uint8_t c[3] = { (uint8_t)rnd(some + 1), (uint8_t)rnd(some), 7 };
            for (; run && x < wide; run--, x++)
                memcpy(p + x * size, c, (size_t)size);
        }
        struct out t = { malloc(most), 0, most, false };
        raster_row(&t, p, wide, size, times);
        CHECK(!t.full);
        uint8_t *e = unrow(t.p, t.p + t.n, u, wide, size, &got);
        CHECK(e == t.p + t.n && got == times && !memcmp(p, u, (size_t)(wide * size)));
        free(p), free(u), free(t.p);
    }
    printf("printers: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
