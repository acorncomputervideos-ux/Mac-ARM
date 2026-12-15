/* Host test for printing to PDF (src/toolbox/print.c):
 *
 *   test_print System.rsrc OUTDIR
 *
 * Draws two pages through ordinary QuickDraw calls into a recording port,
 * as the Print Manager does, turns them into a PDF, and checks the file
 * with an independent reader: pdfinfo (poppler) for its structure, and
 * pdftoppm's rendering for what is on the paper, pixel by pixel. Without
 * poppler, only the file's own structure is checked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"
#include "toolbox/picture.h"
#include "toolbox/print.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

/* a rendered page: P6 PPM */
struct img { int w, h; unsigned char *p; };

static bool load_ppm(const char *path, struct img *im)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    int maxv;
    bool ok = fscanf(f, "P6 %d %d %d", &im->w, &im->h, &maxv) == 3 && maxv == 255 && fgetc(f) != EOF;
    if (ok) {
        im->p = malloc((size_t)im->w * im->h * 3);
        ok = im->p && fread(im->p, 3, (size_t)im->w * im->h, f) == (size_t)im->w * im->h;
    }
    fclose(f);
    return ok;
}

static unsigned rgb_at(const struct img *im, int x, int y)
{
    const unsigned char *q = im->p + ((size_t)y * im->w + x) * 3;
    return (unsigned)q[0] << 16 | (unsigned)q[1] << 8 | q[2];
}

static bool near(unsigned a, unsigned b, int tol)
{
    for (int s = 0; s < 24; s += 8) {
        int d = (int)(a >> s & 255) - (int)(b >> s & 255);
        if (d < -tol || d > tol)
            return false;
    }
    return true;
}

/* the page as on paper: (x, y) in QuickDraw coordinates, the frame 36 points in */
#define AT(im, x, y) rgb_at(im, 36 + (x), 36 + (y))

static uint8_t *page_one(uint32_t *len)
{
    Rect page = { 0, 0, 720, 540 };
    GrafPtr port = NewPortNative(true);
    CHECK(OpenPicture(&page) != 0, "OpenPicture");
    RGBColor red = { 0xffff, 0, 0 }, blue = { 0, 0, 0xffff };
    Rect r = { 20, 20, 120, 220 };
    RGBForeColor(&red);
    PaintRect(&r);                                  /* a red block */
    RGBForeColor(&blue);
    PenSize(4, 4);
    Rect o = { 150, 20, 250, 220 };
    FrameOval(&o);                                  /* a blue ring, 4 points thick */
    ForeColor(blackColor);
    PenSize(1, 1);
    MoveTo(20, 300);
    LineTo(400, 300);                               /* a hairline */
    Rect g = { 320, 20, 380, 120 };
    FillRect(&g, &qdGray);                          /* 50% gray */
    TextFont(21);                                   /* Ninefold Grotesque: Helvetica's widths */
    TextSize(24);
    MoveTo(20, 450);
    DrawString((const uint8_t *)"\x08" "Ninefold");
    Rect a = { 500, 300, 700, 500 };
    PaintArc(&a, 90, 90);                           /* the bottom right quarter */
    PolyHandle ph = OpenPoly();
    MoveTo(300, 20);
    LineTo(500, 20);
    LineTo(400, 120);
    LineTo(300, 20);
    ClosePoly();
    RGBForeColor(&red);
    PaintPoly(ph);                                  /* a red triangle */
    KillPoly(ph);
    /* pixels: a GWorld, a green square in it, copied to the page doubled */
    Rect gb = { 0, 0, 20, 20 };
    GWorldPtr gw = qd_new_gworld(&gb);
    GrafPtr save = qd_port();
    SetPort(gw);
    RGBColor green = { 0, 0xffff, 0 };
    RGBForeColor(&green);
    PaintRect(&gb);
    SetPort(save);
    Rect dst = { 600, 300, 640, 340 };
    CopyBits(gw + cpPortPixMap, port + cpPortPixMap, &gb, &dst, srcCopy, 0);
    qd_dispose_gworld(gw);
    uint8_t *buf = NULL;
    CHECK(pic_take(&buf, len), "pic_take");
    CHECK(!rd32(port + gpPicSave), "pic_take ends the recording");
    return buf;
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_print System.rsrc OUTDIR\n"); return 2; }
    uint32_t size = 32u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 128);
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    struct res_io io = { fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io, "System.rsrc") > 0, "open System.rsrc");
    Ptr screen = NewPtrClear(64 * 64 * 4);
    qd_init_screen(screen, 64, 64, 64 * 4);
    Ptr globals = NewPtrClear(256);
    InitGraf(globals + 200);

    struct pdf_doc *d = pdf_new();
    CHECK(d != NULL, "pdf_new");
    uint32_t len1 = 0, len2 = 0;
    uint8_t *p1 = page_one(&len1);
    CHECK(p1 && pdf_page(d, p1, len1, 612, 792, 36, 36), "page 1");
    /* page 2, landscape: text in Ninefold Serif (Times' widths), bold */
    Rect land = { 0, 0, 540, 720 };
    NewPortNative(true);
    CHECK(OpenPicture(&land) != 0, "OpenPicture 2");
    TextFont(20);
    TextFace(1);
    TextSize(48);
    MoveTo(100, 200);
    DrawString((const uint8_t *)"\x0b" "Second page");
    uint8_t *p2 = NULL;
    CHECK(pic_take(&p2, &len2), "pic_take 2");
    CHECK(p2 && pdf_page(d, p2, len2, 792, 612, 36, 36), "page 2");
    CHECK(pdf_pages(d) == 2, "two pages");
    const uint8_t *out;
    uint32_t olen;
    CHECK(pdf_finish(d, "Test (print)", &out, &olen), "pdf_finish");
    char path[512];
    snprintf(path, sizeof path, "%s/print.pdf", argv[2]);
    FILE *f = fopen(path, "wb");
    CHECK(f && fwrite(out, 1, olen, f) == olen, "write %s", path);
    if (f)
        fclose(f);
    CHECK(olen > 1000 && !memcmp(out, "%PDF-1.4", 8) && !memcmp(out + olen - 6, "%%EOF\n", 6), "header and trailer");
    pdf_free(d);
    qd_free(p1);
    qd_free(p2);

    char cmd[1200];
    snprintf(cmd, sizeof cmd, "pdfinfo '%s' > '%s/pdfinfo.txt' 2>&1", path, argv[2]);
    if (system("command -v pdfinfo >/dev/null 2>&1 && command -v pdftoppm >/dev/null 2>&1") != 0) {
        printf("(poppler's pdfinfo and pdftoppm are not installed: the PDF was not rendered)\n");
    } else {
        CHECK(system(cmd) == 0, "pdfinfo reads the file");
        snprintf(cmd, sizeof cmd, "%s/pdfinfo.txt", argv[2]);
        FILE *info = fopen(cmd, "r");
        char line[256];
        bool pages2 = false, title = false, syntax = false;
        while (info && fgets(line, sizeof line, info)) {
            if (!strncmp(line, "Pages:", 6) && strstr(line, " 2"))
                pages2 = true;
            if (!strncmp(line, "Title:", 6) && strstr(line, "Test (print)"))
                title = true;
            if (strstr(line, "Syntax Error") || strstr(line, "Syntax Warning"))
                syntax = true;
        }
        if (info)
            fclose(info);
        CHECK(pages2 && title && !syntax, "pdfinfo: two pages, the title, no syntax errors");
        snprintf(cmd, sizeof cmd, "pdftoppm -r 72 '%s' '%s/page' 2>'%s/pdftoppm.txt'", path, argv[2], argv[2]);
        CHECK(system(cmd) == 0, "pdftoppm renders it");
        struct img a = { 0 }, b = { 0 };
        snprintf(cmd, sizeof cmd, "%s/page-1.ppm", argv[2]);
        CHECK(load_ppm(cmd, &a) && a.w == 612 && a.h == 792, "page 1 is US Letter, portrait");
        snprintf(cmd, sizeof cmd, "%s/page-2.ppm", argv[2]);
        CHECK(load_ppm(cmd, &b) && b.w == 792 && b.h == 612, "page 2 is landscape");
        if (a.p) {
            CHECK(near(AT(&a, 100, 60), 0xff0000, 8) && near(AT(&a, 20, 20), 0xff0000, 8), "the red block");
            CHECK(near(AT(&a, 19, 60), 0xffffff, 8) && near(AT(&a, 220, 60), 0xffffff, 8), "the red block's edges");
            CHECK(near(rgb_at(&a, 10, 10), 0xffffff, 0), "the margin is white");
            CHECK(near(AT(&a, 21, 200), 0x0000ff, 8) && near(AT(&a, 120, 151), 0x0000ff, 8), "the blue ring");
            CHECK(near(AT(&a, 120, 200), 0xffffff, 8) && near(AT(&a, 26, 200), 0xffffff, 40), "the ring is hollow, 4 points wide");
            CHECK(near(AT(&a, 200, 300), 0x000000, 60) && near(AT(&a, 200, 302), 0xffffff, 8), "the hairline");
            CHECK(near(AT(&a, 70, 350), 0x7f7f7f, 12), "50%% gray prints as gray");
            CHECK(near(AT(&a, 430, 630), 0x000000, 8) && near(AT(&a, 430, 570), 0xffffff, 8) &&
                  near(AT(&a, 370, 630), 0xffffff, 8), "the arc: one quarter, 3 to 6 o'clock");
            CHECK(near(AT(&a, 400, 40), 0xff0000, 8) && near(AT(&a, 310, 100), 0xffffff, 8), "the triangle");
            CHECK(near(AT(&a, 320, 620), 0x00ff00, 8) && near(AT(&a, 299, 620), 0xffffff, 8), "the copied pixels");
            int ink = 0, inkx1 = 0;
            for (int y = 410; y < 460; y++)
                for (int x = 0; x < 300; x++)
                    if (AT(&a, x, y) < 0x404040) {
                        ink++;
                        if (x > inkx1) inkx1 = x;
                    }
            /* Ninefold Grotesque has Helvetica's widths: the printed text ends where QuickDraw's does */
            struct fm_font fnt;
            int qdw = fm_get(21, 24, 0, &fnt) ? fm_text_width(&fnt, "Ninefold", 8) : -1;
            CHECK(ink > 300 && inkx1 > 20 + qdw - 4 && inkx1 <= 20 + qdw + 2,
                  "the text is there and as wide as on screen (ink to %d, QuickDraw width %d)", inkx1, qdw);
        }
        if (b.p) {
            int ink = 0;
            for (int y = 150; y < 260; y++)
                for (int x = 120; x < 500; x++)
                    ink += rgb_at(&b, x, y) < 0x404040;
            CHECK(ink > 2000, "page 2's text (%d dark pixels)", ink);
        }
        free(a.p);
        free(b.p);
    }
    if (fails) {
        printf("print: %d FAILED\n", fails);
        return 1;
    }
    printf("print: all checks passed (%u bytes of PDF, 2 pages)\n", olen);
    return 0;
}
