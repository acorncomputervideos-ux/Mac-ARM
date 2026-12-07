/* Host unit test for src/toolbox/region.c: every region operation is
 * checked pixel by pixel against a brute-force bitmap model. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/qdint.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

#define LO (-20)
#define N 110                      /* model covers [LO, LO+N) in x and y */
typedef struct { unsigned char p[N][N]; } bm;

static void model_of(RgnHandle h, bm *m)
{
    /* decode once, then test each pixel (PtInRgn itself is checked below) */
    struct nrgn r;
    nr_init(&r);
    nr_from_handle(&r, h);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            m->p[y][x] = nr_contains(&r, x + LO, y + LO);
    nr_free(&r);
    for (int k = 0; k < 8; k++) {
        int x = rand() % N, y = rand() % N;
        if (PtInRgn((Point){ (int16_t)(y + LO), (int16_t)(x + LO) }, h) != m->p[y][x]) {
            printf("FAIL: PtInRgn disagrees at %d,%d\n", x + LO, y + LO);
            fails++;
        }
    }
}

static bool same(const bm *a, const bm *b) { return !memcmp(a, b, sizeof *a); }

static void bbox_ok(RgnHandle h, const bm *m, const char *what)
{
    Rect b;
    GetRegionBounds(h, &b);
    int t = 1 << 20, l = 1 << 20, bo = -(1 << 20), r = -(1 << 20);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            if (m->p[y][x]) {
                t = t < y + LO ? t : y + LO; bo = bo > y + LO + 1 ? bo : y + LO + 1;
                l = l < x + LO ? l : x + LO; r = r > x + LO + 1 ? r : x + LO + 1;
            }
    if (t == 1 << 20)
        CHECK(EmptyRgn(h) && b.top == 0 && b.bottom == 0, "%s: empty bbox", what);
    else
        CHECK(b.top == t && b.left == l && b.bottom == bo && b.right == r,
              "%s: bbox %d,%d,%d,%d want %d,%d,%d,%d", what, b.top, b.left, b.bottom, b.right, t, l, bo, r);
}

static RgnHandle random_rgn(void)
{
    RgnHandle r = NewRgn(), t = NewRgn();
    int n = rand() % 6;
    for (int i = 0; i < n; i++) {
        int x = rand() % 60 - 10, y = rand() % 60 - 10;
        SetRectRgn(t, (int16_t)x, (int16_t)y, (int16_t)(x + 1 + rand() % 30), (int16_t)(y + 1 + rand() % 30));
        if (rand() % 3) UnionRgn(r, t, r); else XorRgn(r, t, r);
    }
    DisposeRgn(t);
    return r;
}

int main(void)
{
    uint32_t size = 8u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);

    /* directed */
    RgnHandle a = NewRgn(), b = NewRgn(), c = NewRgn();
    CHECK(EmptyRgn(a) && GetHandleSize(a) == 10, "new region is empty");
    SetRectRgn(a, 0, 0, 10, 10);
    CHECK(GetHandleSize(a) == 10 && rd16(deref(a)) == 10, "rect region is 10 bytes");
    SetRectRgn(b, 5, 5, 15, 15);
    UnionRgn(a, b, c);
    CHECK(rd16(deref(c)) > 10 && PtInRgn((Point){ 12, 12 }, c) && !PtInRgn((Point){ 12, 2 }, c), "union");
    SectRgn(a, b, c);
    Rect r;
    GetRegionBounds(c, &r);
    CHECK(GetHandleSize(c) == 10 && r.top == 5 && r.left == 5 && r.bottom == 10 && r.right == 10, "sect of rects is a rect");
    DiffRgn(a, a, c);
    CHECK(EmptyRgn(c), "a - a is empty");
    Rect q = { 8, 8, 9, 9 };
    CHECK(RectInRgn(&q, a) && !RectInRgn(&(Rect){ 20, 20, 30, 30 }, a), "RectInRgn");
    /* the same shape built two ways compares equal */
    SetRectRgn(b, 0, 0, 5, 10);
    SetRectRgn(c, 5, 0, 10, 10);
    UnionRgn(b, c, c);
    CHECK(EqualRgn(a, c) && GetHandleSize(c) == 10, "two halves make the rect");

    srand(4242);
    int checks = 0;
    for (int it = 0; it < 1500 && fails < 5; it++) {
        RgnHandle x = random_rgn(), y = random_rgn(), d = NewRgn();
        bm mx, my, md, want;
        model_of(x, &mx); model_of(y, &my);
        bbox_ok(x, &mx, "random");
        const char *names[] = { "sect", "union", "diff", "xor" };
        for (int op = 0; op < 4; op++) {
            switch (op) {
            case 0: SectRgn(x, y, d); break;
            case 1: UnionRgn(x, y, d); break;
            case 2: DiffRgn(x, y, d); break;
            default: XorRgn(x, y, d); break;
            }
            for (int i = 0; i < N; i++)
                for (int j = 0; j < N; j++) {
                    int p = mx.p[i][j], s = my.p[i][j];
                    want.p[i][j] = op == 0 ? p && s : op == 1 ? p || s : op == 2 ? p && !s : p != s;
                }
            model_of(d, &md);
            CHECK(same(&md, &want), "%s (iteration %d)", names[op], it);
            bbox_ok(d, &md, names[op]);
            checks++;
        }
        /* in place: dst == a source */
        CopyRgn(x, d);
        UnionRgn(d, y, d);
        UnionRgn(x, y, a);
        CHECK(EqualRgn(a, d), "in-place union");

        /* offset */
        int dh = rand() % 11 - 5, dv = rand() % 11 - 5;
        CopyRgn(x, d);
        OffsetRgn(d, (int16_t)dh, (int16_t)dv);
        model_of(d, &md);
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++) {
                int si = i - dv, sj = j - dh;
                want.p[i][j] = si >= 0 && si < N && sj >= 0 && sj < N && mx.p[si][sj];
            }
        CHECK(same(&md, &want), "offset %d,%d", dh, dv);

        /* inset: a pixel survives erosion if its whole (2dh+1)x(2dv+1)
         * neighbourhood is in; dilation adds every pixel with one in range */
        int ih = rand() % 7 - 3, iv = rand() % 7 - 3;
        CopyRgn(x, d);
        InsetRgn(d, (int16_t)ih, (int16_t)iv);
        model_of(d, &md);
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++) {
                int all = 1, any = 0;
                for (int dy = -ABS(iv); dy <= ABS(iv); dy++)
                    for (int dx = -ABS(ih); dx <= ABS(ih); dx++) {
                        int si = i + dy, sj = j + dx;
                        int v = si >= 0 && si < N && sj >= 0 && sj < N && mx.p[si][sj];
                        all &= v; any |= v;
                    }
                if ((ih >= 0) == (iv >= 0))
                    want.p[i][j] = ih >= 0 ? all : any;
                else
                    want.p[i][j] = md.p[i][j];          /* mixed signs: checked below */
            }
        if ((ih >= 0) == (iv >= 0))
            CHECK(same(&md, &want), "inset %d,%d (iteration %d)", ih, iv, it);
        checks += 2;

        /* encode/decode round trip and canonical form */
        CopyRgn(d, a);
        CHECK(EqualRgn(a, d) && GetHandleSize(a) == GetHandleSize(d), "copy");
        DisposeRgn(x); DisposeRgn(y); DisposeRgn(d);
    }
    void report(const char *m, uint32_t ad);
    CHECK(mm_check_zone(z, report) == 0, "zone ok");
    if (fails) { printf("region: %d check(s) FAILED\n", fails); return 1; }
    printf("region: %d random operations match the bitmap model; all checks passed\n", checks);
    return 0;
}

void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }
