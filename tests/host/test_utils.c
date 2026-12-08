/* Host unit test for 8e's Toolbox additions: Munger, string handles, the
 * calendar (utils.c), and GetPixel, pen state, CopyMask, ScalePt, MapPt,
 * MapRect, MapRgn, MapPoly (quickdraw.c).
 *
 *   test_utils System.rsrc
 *
 * The reference dates were computed with Python's datetime. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/qdint.h"
#include "toolbox/utils.h"
#include "toolbox/resource.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static Handle text_handle(const char *s)
{
    Handle h = NewHandle((Size)strlen(s));
    memcpy(G(deref(h)), s, strlen(s));
    return h;
}

static Ptr guest_str(const char *s)
{
    Ptr p = NewPtr((Size)strlen(s) + 1);
    memcpy(G(p), s, strlen(s) + 1);
    return p;
}

static bool is(Handle h, const char *s)
{
    return (size_t)GetHandleSize(h) == strlen(s) && !memcmp(G(deref(h)), s, strlen(s));
}

static void test_munger(void)
{
    Handle h = text_handle("the cat sat on the mat");
    Ptr the = guest_str("the"), a = guest_str("a"), dog = guest_str("dog"), cat = guest_str("cat");
    CHECK(Munger(h, 0, the, 3, 0, 0) == 0, "search from 0");
    CHECK(Munger(h, 1, the, 3, 0, 0) == 15, "search from 1");
    CHECK(Munger(h, 16, the, 3, 0, 0) < 0, "not found");
    int32_t r = Munger(h, 0, cat, 3, dog, 3);
    CHECK(r == 7 && is(h, "the dog sat on the mat"), "replace same length: %d", r);
    r = Munger(h, 0, dog, 3, a, 1);
    CHECK(r == 5 && is(h, "the a sat on the mat"), "replace shorter: %d", r);
    r = Munger(h, 0, a, 1, cat, 3);
    CHECK(r == 7 && is(h, "the cat sat on the mat"), "replace longer: %d", r);
    r = Munger(h, 3, 0, 4, 0, 0);
    CHECK(r == 3, "nil ptr1 without ptr2: the offset");
    r = Munger(h, 3, 0, 4, a, 0);
    CHECK(r == 3 && is(h, "the sat on the mat"), "delete 4 bytes at 3: %d", r);
    r = Munger(h, 0, 0, 0, cat, 3);
    CHECK(r == 3 && is(h, "catthe sat on the mat"), "insert at 0: %d", r);
    r = Munger(h, 10, 0, -1, dog, 3);
    CHECK(r == 13 && is(h, "catthe satdog"), "replace the rest: %d", r);
    CHECK(Munger(h, 99, 0, 0, a, 1) < 0, "offset past the end");
    DisposeHandle(h);

    uint8_t s1[] = "\x05Hello", s2[] = "\x0bHello again";
    Handle sh = NewString(s1);
    CHECK(sh && GetHandleSize(sh) == 6 && !memcmp(G(deref(sh)), s1, 6), "NewString");
    SetString(sh, s2);
    CHECK(GetHandleSize(sh) == 12 && !memcmp(G(deref(sh)), s2, 12), "SetString");
    DisposeHandle(sh);
}

static void test_math(void)
{
    CHECK(HiWord(0x12345678) == 0x1234 && LoWord(0x12345678) == 0x5678, "HiWord, LoWord");
    CHECK(HiWord(-2) == -1 && LoWord(-2) == -2, "HiWord, LoWord of a negative long");
    CHECK(FixRatio(1, 2) == 0x8000 && FixRatio(-3, 2) == -0x18000, "FixRatio");
    CHECK(FixRatio(5, 0) == INT32_MAX && FixRatio(-5, 0) == INT32_MIN, "FixRatio by 0");
    CHECK(FixMul(0x18000, 0x20000) == 0x30000 && FixMul(-0x18000, 0x8000) == -0xC000, "FixMul");
    CHECK(FixMul(0x7FFF0000, 0x7FFF0000) == INT32_MAX, "FixMul overflows to the largest Fixed");
    CHECK(FixRound(0x18000) == 2 && FixRound(0x17FFF) == 1 && FixRound(-0x18000) == -2, "FixRound");
}

static void test_dates(void)
{
    static const struct { uint32_t s; int16_t f[7]; } ref[] = {
        { 0, { 1904, 1, 1, 0, 0, 0, 6 } },
        { 86399, { 1904, 1, 1, 23, 59, 59, 6 } },
        { 2082844800u, { 1970, 1, 1, 0, 0, 0, 5 } },
        { 3000000000u, { 1999, 1, 24, 5, 20, 0, 1 } },
        { 4294967295u, { 2040, 2, 6, 6, 28, 15, 2 } },
        { 3874533945u, { 2026, 10, 11, 3, 25, 45, 1 } },
    };
    for (size_t i = 0; i < sizeof ref / sizeof ref[0]; i++) {
        DateTimeRec d;
        SecondsToDate(ref[i].s, &d);
        const int16_t got[7] = { d.year, d.month, d.day, d.hour, d.minute, d.second, d.dayOfWeek };
        CHECK(!memcmp(got, ref[i].f, sizeof got), "SecondsToDate(%u): %d-%d-%d %d:%d:%d dow %d", ref[i].s,
              got[0], got[1], got[2], got[3], got[4], got[5], got[6]);
        CHECK(DateToSeconds(&d) == ref[i].s, "DateToSeconds(%u)", ref[i].s);
    }
    uint32_t x = 12345;                         /* round trips across the whole range */
    for (int i = 0; i < 100000; i++) {
        x = x * 1103515245u + 12345u;
        DateTimeRec d;
        SecondsToDate(x, &d);
        if (DateToSeconds(&d) != x) {
            CHECK(0, "round trip %u", x);
            break;
        }
    }
    DateTimeRec over = { 2025, 13, 1, 0, 0, 0, 0 };   /* month 13: January of the next year */
    DateTimeRec jan = { 2026, 1, 1, 0, 0, 0, 0 };
    CHECK(DateToSeconds(&over) == DateToSeconds(&jan), "fields carry over");
}

#define SW 64
#define SH 48

static void test_quickdraw(void)
{
    Ptr screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    Ptr globals = NewPtrClear(256);
    InitGraf(globals + 200);
    GrafPtr port = NewPortNative(true);
    CHECK(port != 0, "a colour port");
    Rect all = { 0, 0, SH, SW };
    EraseRect(&all);
    Rect r = { 10, 10, 20, 30 };
    PaintRect(&r);
    CHECK(GetPixel(10, 10) && GetPixel(29, 19) && !GetPixel(30, 19) && !GetPixel(9, 10), "GetPixel");
    CHECK(!GetPixel(-1, 0) && !GetPixel(SW, 0), "GetPixel outside");

    PenState s, t;
    MoveTo(3, 4);
    PenSize(2, 5);
    PenMode(patXor);
    PenPat(&qdGray);
    GetPenState(&s);
    CHECK(s.pnLoc.h == 3 && s.pnLoc.v == 4 && s.pnSize.h == 2 && s.pnSize.v == 5 && s.pnMode == patXor &&
          !memcmp(&s.pnPat, &qdGray, 8), "GetPenState");
    PenNormal();
    MoveTo(0, 0);
    SetPenState(&s);
    GetPenState(&t);
    CHECK(!memcmp(&s, &t, sizeof s), "SetPenState");
    PenNormal();

    /* CopyMask: a 1-bit source (all black) through a checkerboard mask */
    Ptr srcbits = NewPtrClear(2 * 8), maskbits = NewPtrClear(2 * 8);
    for (int y = 0; y < 8; y++) {
        wr8(srcbits + 2u * (uint32_t)y, 0xff);
        wr8(maskbits + 2u * (uint32_t)y, y & 1 ? 0x55 : 0xaa);
    }
    Ptr src = NewPtrClear(14), mask = NewPtrClear(14);
    Rect b8 = { 0, 0, 8, 8 };
    wr32(src, srcbits); wr16(src + 4, 2); wr_rect(src + 6, &b8);
    wr32(mask, maskbits); wr16(mask + 4, 2); wr_rect(mask + 6, &b8);
    EraseRect(&all);
    Rect d = { 30, 40, 38, 48 };
    CopyMask(src, mask, port + gpPortBits, &b8, &b8, &d);
    int ok = 0;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            ok += GetPixel((int16_t)(40 + x), (int16_t)(30 + y)) == (((x + y) & 1) == 0);
    CHECK(ok == 64, "CopyMask: %d of 64 pixels", ok);
    CHECK(!GetPixel(39, 30) && !GetPixel(48, 30), "CopyMask stays in dstRect");

    Rect from = { 0, 0, 10, 20 }, to = { 100, 50, 120, 90 };
    Point p = { 5, 10 };
    MapPt(&p, &from, &to);
    CHECK(p.h == 70 && p.v == 110, "MapPt: %d,%d", p.h, p.v);
    Point sz = { 1, 3 };
    ScalePt(&sz, &to, &from);
    CHECK(sz.h == 1 && sz.v == 1, "ScalePt: at least 1 (%d,%d)", sz.h, sz.v);
    sz = (Point){ 4, 4 };
    ScalePt(&sz, &from, &to);
    CHECK(sz.h == 8 && sz.v == 8, "ScalePt: %d,%d", sz.h, sz.v);
    Rect m = { 0, 0, 10, 20 };
    MapRect(&m, &from, &to);
    CHECK(EqualRect(&m, &to), "MapRect");

    RgnHandle rg = NewRgn(), t2 = NewRgn(), want = NewRgn(), t3 = NewRgn();
    Rect a1 = { 0, 0, 5, 10 }, a2 = { 5, 10, 10, 20 };
    RectRgn(rg, &a1);
    RectRgn(t2, &a2);
    UnionRgn(rg, t2, rg);
    MapRgn(rg, &from, &to);
    Rect w1 = { 100, 50, 110, 70 }, w2 = { 110, 70, 120, 90 };
    RectRgn(want, &w1);
    RectRgn(t3, &w2);
    UnionRgn(want, t3, want);
    CHECK(EqualRgn(rg, want), "MapRgn");

    PolyHandle poly = OpenPoly();
    MoveTo(0, 0);
    LineTo(20, 0);
    LineTo(10, 10);
    LineTo(0, 0);
    ClosePoly();
    MapPoly(poly, &from, &to);
    uint32_t q = deref(poly);
    Rect pb;
    rd_rect(q + 2, &pb);
    CHECK(EqualRect(&pb, &to), "MapPoly bounds");
    CHECK(rd16(q + 10 + 4) == 100 && rd16(q + 10 + 6) == 90 && rd16(q + 10 + 8) == 120 && rd16(q + 10 + 10) == 70,
          "MapPoly points");
}

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: test_utils System.rsrc\n"); return 2; }
    uint32_t size = 8u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 128);
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    struct res_io io = { fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io, "System.rsrc") > 0, "open System.rsrc");
    test_munger();
    test_math();
    test_dates();
    test_quickdraw();
    CHECK(mm_check_zone(z, report) == 0, "the zone is sound");
    if (fails) { printf("utils: %d failure(s)\n", fails); return 1; }
    printf("utils: all checks passed\n");
    return 0;
}
