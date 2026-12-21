/* Host unit test for QuickDraw (quickdraw.c, qdshapes.c, region.c):
 *
 *   test_quickdraw System.rsrc
 *
 * Draws into a 32-bit "screen" pixmap in guest memory through ordinary
 * QuickDraw calls and checks the pixels against small independent models. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

#define SW 200
#define SH 150
static Ptr screen;

static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

/* Compare the whole screen with want(x, y); report the first difference. */
#define EXPECT(what, expr) do { \
    int bad_ = 0; \
    for (int y = 0; y < SH && !bad_; y++) \
        for (int x = 0; x < SW && !bad_; x++) { \
            uint32_t want_ = (expr); \
            if (px(x, y) != want_) { CHECK(0, "%s: pixel %d,%d is %06x, want %06x", what, x, y, px(x, y), want_); bad_ = 1; } \
        } \
} while (0)

static bool in_rect(int x, int y, int l, int t, int r, int b) { return x >= l && x < r && y >= t && y < b; }
static bool in_oval(int x, int y, int l, int t, int r, int b)
{
    long long W = r - l, H = b - t, X = 2 * x + 1 - (l + r), Y = 2 * y + 1 - (t + b);
    return W > 0 && H > 0 && X * X * H * H + Y * Y * W * W < W * W * H * H;
}
static bool pat_bit(const Pattern *p, int x, int y) { return p->pat[y & 7] >> (7 - (x & 7)) & 1; }

static void erase_all(void)
{
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
}

static int dirty_t, dirty_l, dirty_b, dirty_r, dirty_n;
static void hook(int16_t t, int16_t l, int16_t b, int16_t r) { dirty_t = t; dirty_l = l; dirty_b = b; dirty_r = r; dirty_n++; }

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: test_quickdraw System.rsrc\n"); return 2; }
    uint32_t size = 16u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 128);
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    struct res_io io = { fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io, "System.rsrc") > 0, "open System.rsrc");

    screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    qd_dirty_hook = hook;
    Ptr globals = NewPtrClear(256);
    Ptr thePort = globals + 200;
    InitGraf(thePort);
    CHECK(!memcmp(G(thePort - 24), qdGray.pat, 8) && rd32(thePort - 122) == screen && rd16(thePort - 122 + 4) == SW * 4,
          "QDGlobals: gray and screenBits");
    CHECK(Random() == 16807 % 65536 - 65536 * (16807 % 65536 >= 32768), "Random follows the minimal standard generator");

    GrafPtr port = NewPortNative(true);
    CHECK(port && rd32(thePort) == port && qd_is_color_port(port), "OpenCPort sets thePort");
    Rect pr;
    GetPortRect(&pr);
    CHECK(pr.right == SW && pr.bottom == SH, "portRect is the screen");

    /* EraseRect, PaintRect with a clip rectangle, dirty hook */
    erase_all();
    EXPECT("erase", 0xffffffu);
    Rect r = { 10, 20, 60, 90 }, c = { 30, 0, 200, 50 };
    ClipRect(&c);
    dirty_n = 0;
    PaintRect(&r);
    EXPECT("clipped PaintRect", in_rect(x, y, 20, 30, 50, 60) ? 0 : 0xffffff);
    CHECK(dirty_n == 1 && dirty_t == 30 && dirty_l == 20 && dirty_b == 60 && dirty_r == 50, "dirty hook rect");
    ClipRect(&pr);

    /* FillOval with a pattern aligned to the bitmap */
    erase_all();
    Rect o = { 13, 17, 94, 150 };
    FillOval(&o, &qdGray);
    EXPECT("FillOval gray", in_oval(x, y, 17, 13, 150, 94) && pat_bit(&qdGray, x, y) ? 0 : 0xffffff);

    /* InvertRect twice is the identity; invert of white is black */
    InvertRect(&r);
    EXPECT("InvertRect", (in_rect(x, y, 20, 10, 90, 60) ^ (in_oval(x, y, 17, 13, 150, 94) && pat_bit(&qdGray, x, y))) ? 0 : 0xffffff);
    InvertRect(&r);
    EXPECT("InvertRect twice", in_oval(x, y, 17, 13, 150, 94) && pat_bit(&qdGray, x, y) ? 0 : 0xffffff);

    /* FrameRect with a 3x2 pen */
    erase_all();
    PenSize(3, 2);
    FrameRect(&r);
    EXPECT("FrameRect 3x2", in_rect(x, y, 20, 10, 90, 60) && !in_rect(x, y, 23, 12, 87, 58) ? 0 : 0xffffff);
    PenNormal();

    /* FrameOval = oval minus the oval inset by the pen */
    erase_all();
    FrameOval(&o);
    EXPECT("FrameOval", in_oval(x, y, 17, 13, 150, 94) && !in_oval(x, y, 18, 14, 149, 93) ? 0 : 0xffffff);

    /* Lines include both end points; pen patXor */
    erase_all();
    MoveTo(10, 10);
    LineTo(50, 10);
    LineTo(50, 40);
    Point pen;
    GetPen(&pen);
    EXPECT("LineTo", (y == 10 && x >= 10 && x <= 50) || (x == 50 && y >= 10 && y <= 40) ? 0 : 0xffffff);
    CHECK(pen.h == 50 && pen.v == 40, "pen moves");
    PenMode(patXor);
    MoveTo(10, 10);
    LineTo(50, 10);
    EXPECT("LineTo patXor", x == 50 && y > 10 && y <= 40 ? 0 : 0xffffff);      /* the corner was drawn twice */
    PenNormal();
    HidePen();
    MoveTo(0, 0);
    LineTo(100, 100);
    ShowPen();
    EXPECT("hidden pen draws nothing", x == 50 && y > 10 && y <= 40 ? 0 : 0xffffff);

    /* Colour */
    erase_all();
    RGBColor red = { 0xffff, 0, 0 }, blue = { 0, 0, 0xffff };
    RGBForeColor(&red);
    RGBBackColor(&blue);
    FillRect(&r, &qdGray);
    EXPECT("RGB colours", !in_rect(x, y, 20, 10, 90, 60) ? 0xffffff : pat_bit(&qdGray, x, y) ? 0xff0000 : 0x0000ff);
    CHECK(rd8(screen + (10 * SW + 20) * 4 + 1) == (pat_bit(&qdGray, 20, 10) ? 0xff : 0), "pixels are big-endian xRGB");
    ForeColor(blackColor);
    BackColor(whiteColor);

    /* Polygons: a closed rectangle paints like PaintRect */
    erase_all();
    MoveTo(10, 10);
    PolyHandle poly = OpenPoly();
    LineTo(40, 10); LineTo(40, 30); LineTo(10, 30); LineTo(10, 10);
    ClosePoly();
    EXPECT("drawing while a polygon is open draws nothing", 0xffffff);
    PaintPoly(poly);
    EXPECT("PaintPoly", in_rect(x, y, 10, 10, 40, 30) ? 0 : 0xffffff);
    OffsetPoly(poly, 100, 50);
    ErasePoly(poly);
    InvertPoly(poly);
    EXPECT("Offset/InvertPoly", in_rect(x, y, 10, 10, 40, 30) || in_rect(x, y, 110, 60, 140, 80) ? 0 : 0xffffff);
    KillPoly(poly);

    /* OpenRgn: framed shapes combine by XOR, lines by even-odd */
    RgnHandle rg = NewRgn(), want = NewRgn(), t = NewRgn();
    OpenRgn();
    FrameRect(&(Rect){ 0, 0, 20, 20 });
    FrameRect(&(Rect){ 5, 5, 15, 15 });
    CloseRgn(rg);
    SetRectRgn(want, 0, 0, 20, 20);
    SetRectRgn(t, 5, 5, 15, 15);
    DiffRgn(want, t, want);
    CHECK(EqualRgn(rg, want), "OpenRgn with two frames makes a ring");
    OpenRgn();
    MoveTo(30, 30); LineTo(60, 30); LineTo(60, 50); LineTo(30, 50); LineTo(30, 30);
    CloseRgn(rg);
    SetRectRgn(want, 30, 30, 60, 50);
    CHECK(EqualRgn(rg, want), "OpenRgn with lines");

    /* Regions as shapes, FrameRgn */
    erase_all();
    OpenRgn();
    FrameRect(&(Rect){ 20, 20, 80, 80 });
    FrameOval(&(Rect){ 40, 40, 120, 120 });
    CloseRgn(rg);
    PaintRgn(rg);
    EXPECT("PaintRgn (xor of rect and oval)",
           (in_rect(x, y, 20, 20, 80, 80) != in_oval(x, y, 40, 40, 120, 120)) ? 0 : 0xffffff);
    erase_all();
    SetRectRgn(rg, 10, 10, 50, 40);
    FrameRgn(rg);
    EXPECT("FrameRgn", in_rect(x, y, 10, 10, 50, 40) && !in_rect(x, y, 11, 11, 49, 39) ? 0 : 0xffffff);

    /* Round rects and arcs: inside the bounding oval/rect, symmetric */
    erase_all();
    PaintRoundRect(&(Rect){ 10, 10, 60, 90 }, 20, 16);
    CHECK(px(10, 10) == 0xffffff && px(50, 10) == 0 && px(10, 35) == 0 && px(89, 59) == 0xffffff && px(50, 30) == 0, "PaintRoundRect corners");
    erase_all();
    /* pixel centres on the start ray are in, on the end ray out */
    PaintArc(&o, 0, 90);                        /* upper right quarter */
    EXPECT("PaintArc 0..90", in_oval(x, y, 17, 13, 150, 94) && 2 * x + 1 >= 17 + 150 &&
           (2 * y + 1 < 13 + 94 || (x == 83 && y == 53)) ? 0 : 0xffffff);   /* the centre goes with 12 o'clock */
    erase_all();
    PaintArc(&o, 90, 180);                      /* lower half */
    EXPECT("PaintArc 90..270", in_oval(x, y, 17, 13, 150, 94) &&
           (2 * y + 1 > 13 + 94 || (2 * y + 1 == 13 + 94 && 2 * x + 1 > 17 + 150)) ? 0 : 0xffffff);

    /* arcs that tile the circle cover each oval pixel exactly once */
    static const int16_t cuts[][5] = { { 0, 90, 180, 270, 360 }, { 37, 100, 223, 300, 397 }, { -45, 45, 135, 200, 315 } };
    for (int k = 0; k < 3; k++) {
        erase_all();
        for (int i = 0; i < 4; i++)
            InvertArc(&o, cuts[k][i], (int16_t)(cuts[k][i + 1] - cuts[k][i]));
        EXPECT("arcs tile the oval", in_oval(x, y, 17, 13, 150, 94) ? 0 : 0xffffff);
    }
    erase_all();
    PaintArc(&o, 30, 360);
    EXPECT("PaintArc 360 is the oval", in_oval(x, y, 17, 13, 150, 94) ? 0 : 0xffffff);

    /* CopyBits: scale a 10x10 GWorld by 2 */
    GWorldPtr gw = qd_new_gworld(&(Rect){ 0, 0, 10, 10 });
    CHECK(gw && qd_port() == port, "GWorld does not change the port");
    SetPort(gw);
    FillRect(&(Rect){ 0, 0, 10, 10 }, &qdGray);
    SetPort(port);
    erase_all();
    CopyBits(gw + gpPortBits, port + gpPortBits, &(Rect){ 0, 0, 10, 10 }, &(Rect){ 20, 30, 40, 50 }, srcCopy, 0);
    EXPECT("CopyBits x2", in_rect(x, y, 30, 20, 50, 40) && pat_bit(&qdGray, (x - 30) / 2, (y - 20) / 2) ? 0 : 0xffffff);
    /* srcBic clears where the source is black; mask region limits it */
    PaintRect(&pr);
    SetRectRgn(rg, 0, 0, 200, 25);
    CopyBits(gw + gpPortBits, port + gpPortBits, &(Rect){ 0, 0, 10, 10 }, &(Rect){ 20, 30, 40, 50 }, srcBic, rg);
    EXPECT("CopyBits srcBic + mask", y < 25 && in_rect(x, y, 30, 20, 50, 40) && pat_bit(&qdGray, (x - 30) / 2, (y - 20) / 2) ? 0xffffff : 0);
    qd_dispose_gworld(gw);
    /* CopyBits scaling by an uneven factor, and partly clipped: pixel
     * (x, y) shows source ((x - left) * sw / dw, (y - top) * sh / dh) */
    gw = qd_new_gworld(&(Rect){ 0, 0, 5, 7 });
    SetPort(gw);
    for (int sy = 0; sy < 5; sy++)
        for (int sx = 0; sx < 7; sx++) {
            RGBForeColor(&(RGBColor){ (uint16_t)(sx * 30 * 257), (uint16_t)(sy * 40 * 257), 0x5555 });
            PaintRect(&(Rect){ (int16_t)sy, (int16_t)sx, (int16_t)(sy + 1), (int16_t)(sx + 1) });
        }
    SetPort(port);
    RGBForeColor(&(RGBColor){ 0, 0, 0 });
    erase_all();
    ClipRect(&(Rect){ 0, 0, 68, SW });
    CopyBits(gw + gpPortBits, port + gpPortBits, &(Rect){ 0, 0, 5, 7 }, &(Rect){ 60, 61, 73, 78 }, srcCopy, 0);
    ClipRect(&(Rect){ -32000, -32000, 32000, 32000 });
    EXPECT("CopyBits 7x5 to 17x13, clipped",
           in_rect(x, y, 61, 60, 78, 68) ? (uint32_t)((x - 61) * 7 / 17 * 30) << 16 | (uint32_t)((y - 60) * 5 / 13 * 40) << 8 | 0x55
                                         : 0xffffff);
    CopyBits(gw + gpPortBits, port + gpPortBits, &(Rect){ 1, 2, 4, 6 }, &(Rect){ 10, 10, 13, 14 }, srcCopy, 0);
    EXPECT("CopyBits 1:1 part",
           in_rect(x, y, 61, 60, 78, 68) ? (uint32_t)((x - 61) * 7 / 17 * 30) << 16 | (uint32_t)((y - 60) * 5 / 13 * 40) << 8 | 0x55
           : in_rect(x, y, 10, 10, 14, 13) ? (uint32_t)((x - 10 + 2) * 30) << 16 | (uint32_t)((y - 10 + 1) * 40) << 8 | 0x55
                                           : 0xffffff);
    qd_dispose_gworld(gw);

    /* CopyBits from a 1-bit BitMap, srcOr in colour */
    Ptr bits = NewPtrClear(2 * 8);
    for (int i = 0; i < 8; i++)
        wr8(bits + 2 * (uint32_t)i, (uint8_t)(0x80 >> i));  /* diagonal */
    Ptr bm = NewPtrClear(14);
    wr32(bm, bits);
    wr16(bm + 4, 2);
    wr_rect(bm + 6, &(Rect){ 0, 0, 8, 16 });
    erase_all();
    RGBForeColor(&red);
    CopyBits(bm, port + gpPortBits, &(Rect){ 0, 0, 8, 16 }, &(Rect){ 100, 100, 108, 116 }, srcOr, 0);
    EXPECT("CopyBits 1-bit srcOr", x - 100 == y - 100 && x >= 100 && x < 108 ? 0xff0000 : 0xffffff);
    ForeColor(blackColor);

    /* CopyBits into a port with nothing visible draws nothing */
    RgnHandle vis = (RgnHandle)rd32(port + gpVisRgn);
    erase_all();
    SetEmptyRgn(vis);
    CopyBits(bm, port + gpPortBits, &(Rect){ 0, 0, 8, 16 }, &(Rect){ 100, 100, 108, 116 }, srcCopy, 0);
    SetRectRgn(vis, 0, 0, SW, SH);
    EXPECT("CopyBits into an empty visRgn", 0xffffff);

    /* qd_blit_native: host pixels, clipped to the clip region, keyed */
    static uint32_t img[12 * 20];
    for (int y = 0; y < 12; y++)
        for (int x = 0; x < 20; x++)
            img[y * 20 + x] = (x + y) % 5 == 0 ? 0xff000000u : (uint32_t)(x * 10) << 16 | (uint32_t)(y * 20);
    erase_all();
    ClipRect(&(Rect){ 0, 0, SH, 60 });                      /* cut the right part off */
    qd_blit_native(img, 16, 10, 20, 50, 40, true);           /* a 16x10 window of it at (50,40) */
    ClipRect(&pr);
    EXPECT("qd_blit_native", in_rect(x, y, 50, 40, 60, 50) && (x - 50 + y - 40) % 5 != 0
           ? (uint32_t)((x - 50) * 10) << 16 | (uint32_t)((y - 40) * 20) : 0xffffff);
    SetEmptyRgn(vis);
    qd_blit_native(img, 16, 10, 20, 0, 0, false);
    SetRectRgn(vis, 0, 0, SW, SH);
    CHECK(px(0, 0) == 0xffffff, "qd_blit_native into an empty visRgn drew");

    /* ScrollRect: content moves, the uncovered strip is erased */
    erase_all();
    PaintRect(&(Rect){ 20, 20, 30, 30 });
    RgnHandle upd = NewRgn();
    ScrollRect(&(Rect){ 0, 0, 100, 100 }, 5, -10, upd);
    EXPECT("ScrollRect", in_rect(x, y, 25, 10, 35, 20) ? 0 : 0xffffff);
    SetRectRgn(want, 0, 0, 100, 100);
    SetRectRgn(t, 5, 0, 100, 90);
    DiffRgn(want, t, want);
    CHECK(EqualRgn(upd, want), "ScrollRect update region");

    /* SetOrigin: local coordinates move, the pixels do not */
    erase_all();
    SetOrigin(100, 50);
    PaintRect(&(Rect){ 50, 100, 60, 110 });
    Point p = { 0, 0 };
    LocalToGlobal(&p);
    CHECK(p.h == -100 && p.v == -50, "LocalToGlobal after SetOrigin: %d,%d", p.h, p.v);
    p = (Point){ 5, 5 };
    GlobalToLocal(&p);
    CHECK(p.h == 105 && p.v == 55, "GlobalToLocal");
    SetOrigin(0, 0);
    EXPECT("SetOrigin", in_rect(x, y, 0, 0, 10, 10) ? 0 : 0xffffff);

    /* Text: DrawString matches the Font Manager's renderer, and advances the pen */
    erase_all();
    TextFont(kFontSans);
    TextSize(12);
    uint8_t s[32];
    c2pstr_copy(s, "Hello, QuickDraw");
    MoveTo(20, 40);
    DrawString(s);
    GetPen(&pen);
    CHECK(pen.h == 20 + StringWidth(s) && pen.v == 40 && StringWidth(s) > 60, "DrawString advances by StringWidth");
    static uint32_t ref[SW * SH];
    struct fm_font f;
    fm_get(kFontSans, 12, 0, &f);
    struct fm_target tg = { ref, SW, 0, 0, SW, SH, FM_COVER };
    fm_draw(&f, &tg, 20, 40, "Hello, QuickDraw", -1, 0);
    /* smooth: black blended over white by the coverage */
#define SMOOTH(c) ((c) >= 255 ? 0u : (uint32_t)(255 + (-255 * (int)(c) + 127) / 255) * 0x010101u)
    EXPECT("DrawString", SMOOTH(ref[y * SW + x]));
    FontInfo fi;
    GetFontInfo(&fi);
    CHECK(fi.ascent > 7 && fi.descent > 0, "GetFontInfo");
    /* srcCopy fills the text box with the background colour */
    PaintRect(&pr);
    TextMode(srcCopy);
    MoveTo(20, 40);
    DrawString(s);
    EXPECT("DrawString srcCopy", in_rect(x, y, 20, 40 - fi.ascent, 20 + StringWidth(s), 40 + fi.descent) ? SMOOTH(ref[y * SW + x]) : 0);
    TextMode(srcOr);

    /* An old-style port drawing into a 1-bit BitMap */
    GrafPtr old = NewPortNative(false);
    CHECK(!qd_is_color_port(old), "OpenPort makes an old-style port");
    Ptr b1 = NewPtrClear(4 * 16);
    wr32(bm, b1);
    wr16(bm + 4, 4);
    wr_rect(bm + 6, &(Rect){ 0, 0, 16, 32 });
    SetPortBits(bm);
    PortSize(32, 16);
    ClipRect(&(Rect){ 0, 0, 16, 32 });
    PaintRect(&(Rect){ 2, 3, 4, 13 });           /* rows 2-3, columns 3..12 */
    CHECK(rd8(b1 + 8) == 0x1f && rd8(b1 + 9) == 0xf8 && rd8(b1 + 12) == 0x1f && rd8(b1 + 16) == 0, "1-bit PaintRect");
    FillRect(&(Rect){ 8, 0, 9, 32 }, &qdGray);
    CHECK(rd8(b1 + 32) == qdGray.pat[0] && rd8(b1 + 35) == qdGray.pat[0], "1-bit FillRect pattern");
    ClosePort(old);

    /* RGB colours in a basic port on the (32-bit) screen: drawn exactly, with
     * the nearest basic colour in fgColor/bkColor (8f) */
    GrafPtr bw = NewPortNative(false);
    PortSize(SW, SH);
    ClipRect(&(Rect){ 0, 0, SH, SW });
    RGBColor grey = { 0x8888, 0x8888, 0x8888 }, got;
    RGBForeColor(&grey);
    PaintRect(&(Rect){ 20, 20, 30, 30 });
    GetForeColor(&got);
    CHECK(px(25, 25) == 0x888888 && got.red == 0x8888 && (int32_t)rd32(bw + gpFgColor) == whiteColor,
          "basic port: RGBForeColor draws the RGB, fgColor is the nearest basic colour (%06x, %d)", px(25, 25),
          (int)rd32(bw + gpFgColor));
    ForeColor(redColor);
    PaintRect(&(Rect){ 20, 20, 30, 30 });
    CHECK(px(25, 25) == 0xdd0806 && (int32_t)rd32(bw + gpFgColor) == redColor, "basic port: ForeColor after RGBForeColor");
    RGBColor dark = { 0x2000, 0x2000, 0x3000 };
    RGBBackColor(&dark);
    EraseRect(&(Rect){ 20, 20, 30, 30 });
    CHECK(px(25, 25) == 0x202030 && (int32_t)rd32(bw + gpBkColor) == blackColor, "basic port: RGBBackColor");
    ClosePort(bw);
    OpenPort(bw);
    GetBackColor(&got);
    CHECK(got.red == 0xffff && got.blue == 0xffff, "a port opened again has the basic colours");
    ClosePort(bw);

    /* Colour pixel patterns (IM Imaging With QuickDraw ch. 4): an RGB pattern
     * fills in its colour; as the pen pattern it paints in it */
    SetPort(port);
    ClipRect(&pr);
    PixPatHandle rpp = NewPixPat();
    CHECK(rpp && rd16(rd32(rpp)) == 1, "NewPixPat makes a newPat");
    RGBColor rc = { 0xffff, 0, 0 };
    MakeRGBPat(rpp, &rc);
    CHECK(rd16(rd32(rpp)) == 2, "MakeRGBPat makes an rgbPat");
    erase_all();
    FillCRect(&(Rect){ 10, 10, 20, 30 }, rpp);
    CHECK(px(15, 15) == 0xff0000 && px(35, 15) == 0xffffff, "FillCRect in the RGB colour (%06x)", px(15, 15));
    FillCOval(&(Rect){ 40, 40, 80, 80 }, rpp);
    CHECK(px(60, 60) == 0xff0000 && px(41, 41) == 0xffffff, "FillCOval in the RGB colour");
    RGBColor bc = { 0, 0, 0xffff };
    PixPatHandle bpp = NewPixPat();
    MakeRGBPat(bpp, &bc);
    PenPixPat(bpp);
    PaintRect(&(Rect){ 100, 100, 110, 110 });
    CHECK(px(105, 105) == 0x0000ff, "PenPixPat paints in the RGB colour (%06x)", px(105, 105));
    BackPixPat(rpp);
    EraseRect(&(Rect){ 120, 120, 130, 130 });
    CHECK(px(125, 125) == 0xff0000, "BackPixPat erases in the RGB colour (%06x)", px(125, 125));
    PenPat(&qdBlack);
    BackPat(&qdWhite);
    PaintRect(&(Rect){ 100, 100, 110, 110 });
    CHECK(px(105, 105) == 0, "PenPat goes back to a plain pattern");
    PixPatHandle cp = NewPixPat();
    CopyPixPat(rpp, cp);
    FillCRect(&(Rect){ 140, 140, 150, 150 }, cp);
    CHECK(px(145, 145) == 0xff0000, "CopyPixPat copies the colour");
    DisposePixPat(rpp); DisposePixPat(bpp); DisposePixPat(cp);

    /* Full-colour pixel patterns from 'ppat' resources (mk_ppat_tests.py) */
    if (argc > 2) {
        FILE *pf = fopen(argv[2], "rb");
        CHECK(pf != NULL, "open %s", argv[2]);
        if (pf) {
            fseek(pf, 0, SEEK_END);
            struct res_io pio = { fread_at, NULL, pf, (uint32_t)ftell(pf), NULL };
            int16_t prf = OpenResFileWith(&pio, "ppat.rsrc");
            CHECK(prf > 0, "open ppat.rsrc");
            UseResFile(prf);
            PixPatHandle chk = GetPixPat(128), dir = GetPixPat(129);
            CHECK(chk && dir && rd16(rd32(chk)) == 1, "GetPixPat makes full-colour patterns");
            CHECK(GetPixPat(130) == 0 && GetPixPat(131) == 0, "GetPixPat: a cut-short or missing 'ppat' gives 0");
            erase_all();
            FillCRect(&(Rect){ 10, 10, 30, 30 }, chk);
            bool ok = true;
            for (int y = 10; y < 30; y++)
                for (int x = 10; x < 30; x++)
                    ok &= px(x, y) == (((x + y) & 1) ? 0x0000ffu : 0xff0000u);
            CHECK(ok && px(31, 31) == 0xffffff, "FillCRect tiles an indexed pattern through its colour table (%06x %06x)",
                  px(10, 10), px(11, 10));
            FillCOval(&(Rect){ 40, 40, 60, 60 }, dir);
            static const uint32_t row0[4] = { 0xff0000, 0x00ff00, 0x0000ff, 0xffffff };
            ok = true;
            for (int x = 44; x < 56; x++)
                ok &= px(x, 50) == row0[x & 3] && px(x, 51) == 0;
            CHECK(ok, "a 32-bit pattern tiles from the port's origin (%06x %06x)", px(44, 50), px(45, 50));
            PenPixPat(chk);
            DisposePixPat(chk);                 /* the port has its own copy */
            PaintRect(&(Rect){ 70, 70, 74, 74 });
            CHECK(px(70, 70) == 0xff0000 && px(71, 70) == 0x0000ff, "PenPixPat with a full-colour pattern");
            BackPixPat(dir);
            EraseRect(&(Rect){ 80, 80, 82, 84 });
            CHECK(px(80, 80) == 0xff0000 && px(81, 80) == 0x00ff00 && px(80, 81) == 0, "BackPixPat with one");
            PixPatHandle cp2 = NewPixPat();
            CopyPixPat(dir, cp2);
            DisposePixPat(dir);
            FillCRect(&(Rect){ 90, 90, 92, 94 }, cp2);
            CHECK(px(92 - 2, 90) == 0x0000ff && px(91, 90) == 0xffffff, "CopyPixPat copies the pixels (%06x)", px(90, 90));
            DisposePixPat(cp2);
            PenPat(&qdBlack);
            BackPat(&qdWhite);
            PaintRect(&(Rect){ 70, 70, 74, 74 });
            CHECK(px(70, 70) == 0 && px(71, 70) == 0, "PenPat after a full-colour pattern");
            /* an old-style port gets the one-bit form */
            GrafPtr bwp = NewPortNative(false);
            PortSize(SW, SH);
            ClipRect(&(Rect){ 0, 0, SH, SW });
            PixPatHandle again = GetPixPat(128);
            PenPixPat(again);
            PaintRect(&(Rect){ 100, 96, 102, 104 });
            CHECK(px(96, 100) == 0 && px(97, 100) == 0xffffff, "a basic port draws pat1Data (%06x %06x)", px(96, 100),
                  px(97, 100));
            DisposePixPat(again);
            ClosePort(bwp);
            SetPort(port);
            CloseResFile(prf);
        }
    }

    SetPort(port);
    CloseCPort(port);
    DisposeRgn(rg); DisposeRgn(want); DisposeRgn(t); DisposeRgn(upd);
    CHECK(mm_check_zone(z, report) == 0, "zone ok");
    if (fails) { printf("quickdraw: %d check(s) FAILED\n", fails); return 1; }
    printf("quickdraw: all checks passed\n");
    return 0;
}
