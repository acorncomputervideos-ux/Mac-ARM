/* Host unit test for QuickDraw pictures (picture.c):
 *
 *   test_picture System.rsrc PICTDIR
 *
 * PICTDIR holds pictures made by other programs (tests/host/mk_pict_tests.py:
 * Netpbm's ppmtopict and ImageMagick) with the images they were made from;
 * DrawPicture must reproduce those pixels. Pictures recorded here must
 * play back as the drawing they recorded, and one is written out
 * (ours.pic, ours.ppm) for check_pict_ours.py to read with ImageMagick. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/qdint.h"
#include "toolbox/picture.h"
#include "toolbox/fonts.h"
#include "toolbox/resource.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

#define SW 200
#define SH 150
static Ptr screen;
static uint32_t snap[SW * SH];

static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

static void take(uint32_t *s)
{
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            s[y * SW + x] = px(x, y);
}

/* the first pixel that differs from s, or -1 */
static int differs(const uint32_t *s)
{
    for (int i = 0; i < SW * SH; i++)
        if (px(i % SW, i / SW) != s[i])
            return i;
    return -1;
}

static bool all_white(void)
{
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            if (px(x, y) != 0xffffff)
                return false;
    return true;
}

static void erase_all(void)
{
    Rect r = { 0, 0, SH, SW };
    EraseRect(&r);
}

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }

static uint8_t *read_all(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { free(b); b = NULL; }
    fclose(f);
    return b;
}

static PicHandle pic_from(const uint8_t *b, long n)
{
    PicHandle h = NewHandle((Size)n);
    memcpy(G(deref(h)), b, (size_t)n);
    return h;
}

/* A PPM (P6) or PBM (P4) image as 0xRRGGBB pixels. */
static uint32_t *read_image(const char *path, int *w, int *h)
{
    long n;
    uint8_t *b = read_all(path, &n);
    if (!b)
        return NULL;
    int kind = b[1] - '0', mx = 1, pos = 2;
    int vals[3], got = 0, need = kind == 6 ? 3 : 2;
    while (got < need) {
        while (b[pos] == ' ' || b[pos] == '\n' || b[pos] == '\r' || b[pos] == '\t') pos++;
        if (b[pos] == '#') { while (b[pos] != '\n') pos++; continue; }
        vals[got++] = atoi((char *)b + pos);
        while (b[pos] >= '0' && b[pos] <= '9') pos++;
    }
    pos++;
    *w = vals[0];
    *h = vals[1];
    if (kind == 6) mx = vals[2];
    (void)mx;
    uint32_t *img = malloc(sizeof(uint32_t) * (size_t)(*w * *h));
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++) {
            if (kind == 6) {
                const uint8_t *p = b + pos + 3 * (y * *w + x);
                img[y * *w + x] = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
            } else {
                int rb = (*w + 7) / 8;
                bool black = b[pos + y * rb + x / 8] >> (7 - x % 8) & 1;
                img[y * *w + x] = black ? 0 : 0xffffff;
            }
        }
    free(b);
    return img;
}

/* A picture made by another program: drawn at (left, top), it must be the image. */
static void foreign(const char *dir, const char *pic, const char *image, int left, int top)
{
    char pp[512], ip[512];
    snprintf(pp, sizeof pp, "%s/%s", dir, pic);
    snprintf(ip, sizeof ip, "%s/%s", dir, image);
    long n;
    uint8_t *b = read_all(pp, &n);
    if (!b) {
        printf("  (%s not made: skipped)\n", pic);
        return;
    }
    int w = 0, h = 0;
    uint32_t *img = read_image(ip, &w, &h);
    PicHandle ph = pic_from(b, n);
    erase_all();
    Rect fr = { (int16_t)be16(b + 2), (int16_t)be16(b + 4), (int16_t)be16(b + 6), (int16_t)be16(b + 8) };
    CHECK(fr.right - fr.left == w && fr.bottom - fr.top == h, "%s: frame %dx%d", pic, fr.right - fr.left, fr.bottom - fr.top);
    Rect dst = { (int16_t)top, (int16_t)left, (int16_t)(top + h), (int16_t)(left + w) };
    DrawPicture(ph, &dst);
    int bad = 0;
    for (int y = 0; y < SH && bad < 1; y++)
        for (int x = 0; x < SW && bad < 1; x++) {
            bool in = x >= left && x < left + w && y >= top && y < top + h;
            uint32_t want = in ? img[(y - top) * w + (x - left)] : 0xffffff;
            if (px(x, y) != want) {
                CHECK(0, "%s: pixel %d,%d is %06x, want %06x", pic, x, y, px(x, y), want);
                bad++;
            }
        }
    if (!bad)
        printf("  %s: %dx%d pixels as %s\n", pic, w, h, image);
    KillPicture(ph);
    free(img);
    free(b);
}

static PolyHandle tri;
static RgnHandle ell;

/* Some drawing of every kind, with state changes along the way. */
static void scene(void)
{
    Rect r = { 5, 5, 40, 60 };
    FrameRect(&r);
    PenSize(3, 2);
    Rect o = { 10, 70, 50, 130 };
    FrameOval(&o);
    PenNormal();
    Rect f = { 45, 10, 80, 50 };
    FillRect(&f, &qdGray);
    Rect rr = { 50, 60, 90, 110 };
    PaintRoundRect(&rr, 16, 12);
    Rect inv = { 20, 20, 70, 90 };
    InvertRect(&inv);
    PenPat(&qdDkGray);
    PenSize(2, 2);
    MoveTo(5, 140);
    LineTo(190, 100);
    PenNormal();
    Rect a = { 90, 120, 140, 190 };
    PaintArc(&a, 45, 135);
    PaintPoly(tri);
    FillRgn(ell, &qdLtGray);
    FrameRgn(ell);
    BackPat(&qdLtGray);
    Rect e = { 100, 10, 120, 60 };
    EraseRect(&e);
    BackPat(&qdWhite);
    MoveTo(140, 30);
    DrawString((const uint8_t *)"\x07Picture");
    TextMode(srcCopy);
    MoveTo(140, 50);
    DrawString((const uint8_t *)"\x03" "Box");
    TextMode(srcOr);
    static uint32_t pix[8 * 6];
    for (int i = 0; i < 48; i++)
        pix[i] = (uint32_t)(i * 5) << 16 | (uint32_t)(255 - i * 5) << 8 | 0x40;
    qd_blit_native(pix, 8, 6, 8, 170, 120, false);
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_picture System.rsrc PICTDIR\n"); return 2; }
    const char *dir = argv[2];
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
    Ptr globals = NewPtrClear(256);
    InitGraf(globals + 200);
    GrafPtr port = NewPortNative(true);
    CHECK(port != 0, "a colour port");

    /* ---- pictures from other programs ---- */
    foreign(dir, "p_ppmtopict.pic", "p.ppm", 11, 7);     /* PackBitsRect, 8-bit indexed */
    foreign(dir, "c_im.pic", "c.ppm", 0, 0);             /* DirectBitsRect, 32-bit */
    foreign(dir, "b_im.pic", "b.pbm", 150, 120);

    /* ---- record, play back, compare ---- */
    tri = OpenPoly();
    MoveTo(100, 100);
    LineTo(140, 145);
    LineTo(80, 140);
    LineTo(100, 100);
    ClosePoly();
    ell = NewRgn();
    Rect e1 = { 60, 130, 80, 180 }, e2 = { 70, 150, 95, 165 };
    RgnHandle t = NewRgn();
    RectRgn(ell, &e1);
    RectRgn(t, &e2);
    UnionRgn(ell, t, ell);                     /* not a rectangle */
    DisposeRgn(t);

    erase_all();
    scene();
    static uint32_t direct[SW * SH];
    take(direct);

    erase_all();
    Rect frame = { 0, 0, SH, SW };
    PicHandle pic = OpenPicture(&frame);
    CHECK(pic && rd32(port + gpPicSave) == pic && pic_recording(), "OpenPicture: the port records");
    scene();
    ClosePicture();
    CHECK(rd32(port + gpPicSave) == 0 && !pic_recording(), "ClosePicture: it stops");
    CHECK(all_white(), "nothing drawn while recording");
    Size n = GetHandleSize(pic);
    CHECK(n > 40 && rd16(deref(pic)) == (uint16_t)n, "picSize (%d)", (int)n);
    CHECK(rd16(deref(pic) + 10) == 0x0011 && rd16(deref(pic) + 12) == 0x02ff && rd16(deref(pic) + n - 2) == 0x00ff,
          "version 2, ends with OpEndPic");

    PenSize(4, 4);
    TextFont(3);
    DrawPicture(pic, &frame);
    int d = differs(direct);
    CHECK(d < 0, "played back = drawn directly (first difference at %d,%d: %06x, want %06x)", d % SW, d / SW,
          d < 0 ? 0 : px(d % SW, d / SW), d < 0 ? 0 : direct[d]);
    CHECK(rd16(port + gpPnSize) == 4 && rd16(port + gpTxFont) == 3, "the port's state is put back");

    /* a picture recorded while a picture plays: the same drawing again */
    erase_all();
    PicHandle pic2 = OpenPicture(&frame);
    DrawPicture(pic, &frame);
    ClosePicture();
    PenNormal();
    TextFont(0);
    DrawPicture(pic2, &frame);
    d = differs(direct);
    CHECK(d < 0, "a picture of the picture (first difference at %d,%d)", d % SW, d / SW);
    KillPicture(pic2);

    /* scaled: a 10x10 rectangle in a 10x10 frame, into 20x20 */
    Rect sf = { 0, 0, 10, 10 };
    PicHandle sq = OpenPicture(&sf);
    Rect in = { 2, 2, 8, 8 };
    PaintRect(&in);
    ClosePicture();
    erase_all();
    Rect big = { 30, 40, 50, 60 };
    DrawPicture(sq, &big);
    take(snap);
    bool ok = true;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            ok &= snap[y * SW + x] == ((x >= 44 && x < 56 && y >= 34 && y < 46) ? 0u : 0xffffffu);
    CHECK(ok, "scaled 2x");
    KillPicture(sq);

    /* a version 1 picture written by hand from the documented format */
    static const uint8_t v1[] = {
        0, 0, 0, 0, 0, 0, 0, 30, 0, 40,        /* picSize, frame 0,0,30,40 */
        0x11, 0x01,                             /* version 1 */
        0x31, 0, 2, 0, 3, 0, 12, 0, 13,         /* paintRect */
        0x0A, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55,   /* fillPat gray */
        0x54, 0, 14, 0, 4, 0, 28, 0, 30,        /* fillOval */
        0x07, 0, 2, 0, 2,                       /* pnSize 2,2 */
        0x22, 0, 1, 0, 20, 10, 5,               /* shortLine from 20,1 by 10,5 */
        0xFF,
    };
    PicHandle p1 = pic_from(v1, sizeof v1);
    erase_all();
    Rect where = { 100, 100, 130, 140 };
    DrawPicture(p1, &where);
    take(snap);
    erase_all();
    Rect r1 = { 102, 103, 112, 113 }, o1 = { 114, 104, 128, 130 };
    PaintRect(&r1);
    FillOval(&o1, &qdGray);
    PenSize(2, 2);
    MoveTo(120, 101);
    LineTo(130, 106);
    PenNormal();
    d = differs(snap);
    CHECK(d < 0, "a version 1 picture (first difference at %d,%d)", d % SW, d / SW);
    KillPicture(p1);

    /* for ImageMagick: a recorded picture of pixels */
    Rect pf = { 0, 0, 20, 30 };
    PicHandle pp = OpenPicture(&pf);
    static uint32_t pix[30 * 20];
    for (int y = 0; y < 20; y++)
        for (int x = 0; x < 30; x++)
            pix[y * 30 + x] = (uint32_t)(x * 8) << 16 | (uint32_t)(y * 12) << 8 | (uint32_t)((x ^ y) * 9 & 255);
    qd_blit_native(pix, 30, 20, 30, 0, 0, false);
    ClosePicture();
    char path[512];
    snprintf(path, sizeof path, "%s/ours.pic", dir);
    FILE *o = fopen(path, "wb");
    fwrite(G(deref(pp)), 1, (size_t)GetHandleSize(pp), o);
    fclose(o);
    snprintf(path, sizeof path, "%s/ours.ppm", dir);
    o = fopen(path, "wb");
    fprintf(o, "P6\n30 20\n255\n");
    for (int i = 0; i < 600; i++)
        fputc((int)(pix[i] >> 16), o), fputc((int)(pix[i] >> 8 & 255), o), fputc((int)(pix[i] & 255), o);
    fclose(o);
    erase_all();
    DrawPicture(pp, &pf);
    ok = true;
    for (int i = 0; i < 600; i++)
        ok &= px(i % 30, i / 30) == pix[i];
    CHECK(ok, "recorded pixels play back");

    /* damaged pictures: no crash, the heap stays sound */
    long cn;
    snprintf(path, sizeof path, "%s/c_im.pic", dir);
    uint8_t *cb = read_all(path, &cn);
    Size pn = GetHandleSize(pic);
    uint8_t *orig = malloc((size_t)pn);
    memcpy(orig, G(deref(pic)), (size_t)pn);
    srand(1);
    for (int i = 0; i < 3000; i++) {
        const uint8_t *src = (i & 1) && cb ? cb : orig;
        long len = (i & 1) && cb ? cn : pn;
        uint8_t *m = malloc((size_t)len);
        memcpy(m, src, (size_t)len);
        int k = 1 + rand() % 6;
        for (int j = 0; j < k; j++)
            m[12 + rand() % (len - 12)] = (uint8_t)rand();
        long cut = rand() % 4 == 0 ? 12 + rand() % (len - 12) : len;
        PicHandle fz = pic_from(m, cut);
        DrawPicture(fz, &frame);
        KillPicture(fz);
        free(m);
    }
    CHECK(mm_check_zone(z, report) == 0, "zone consistent after damaged pictures");
    free(orig);
    free(cb);

    KillPicture(pic);
    KillPicture(pp);
    if (fails) { printf("picture: %d check(s) FAILED\n", fails); return 1; }
    printf("picture: all checks passed\n");
    return 0;
}
