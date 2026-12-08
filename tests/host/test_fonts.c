/* Host unit test for src/toolbox/fonts.c (Font Manager + text renderer).
 *
 *   test_fonts System.rsrc third_party/fonts
 *
 * Opens the system resource file made by tools/mksystem.py, checks family
 * lookup and strike selection, then draws every ASCII character and
 * compares the pixels with the BDF font the NFNT was built from. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/fonts.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

/* ---- minimal BDF reader ---- */
struct bglyph { int adv, w, h, xoff, yoff; unsigned rows[32]; bool present; };
static struct bglyph bdf[256];
static int bdf_ascent;

static void load_bdf(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(1); }
    memset(bdf, 0, sizeof bdf);
    char line[256];
    int code = -1, row = -1;
    while (fgets(line, sizeof line, f)) {
        struct bglyph *g = code >= 0 && code < 256 ? &bdf[code] : NULL;
        if (sscanf(line, "FONT_ASCENT %d", &bdf_ascent) == 1) continue;
        if (sscanf(line, "ENCODING %d", &code) == 1) { row = -1; continue; }
        if (g && sscanf(line, "DWIDTH %d", &g->adv) == 1) continue;
        if (g && sscanf(line, "BBX %d %d %d %d", &g->w, &g->h, &g->xoff, &g->yoff) == 4) continue;
        if (g && !strncmp(line, "BITMAP", 6)) { row = 0; g->present = true; continue; }
        if (!strncmp(line, "ENDCHAR", 7)) { row = -1; code = -1; continue; }
        if (g && row >= 0 && row < 32) {
            unsigned v = (unsigned)strtoul(line, NULL, 16);
            int bits = (int)(strlen(line) - 1) * 4;
            g->rows[row++] = g->w ? v >> (bits - g->w) : 0;
        }
    }
    fclose(f);
}

#define W 200
#define H 60
static uint32_t buf[W * H];

static void compare_font(const char *dir, const char *bdfname, int16_t family, int16_t size, uint8_t style)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, bdfname);
    load_bdf(path);
    struct fm_font f;
    CHECK(fm_get(family, size, style, &f) && f.synth == 0, "%s: strike", bdfname);
    struct fm_target t = { buf, W, 0, 0, W, H };
    int bad = 0;
    for (int c = 0x21; c < 0x7f; c++) {
        struct bglyph *g = &bdf[c];
        if (!g->present) continue;
        memset(buf, 0, sizeof buf);
        char s[2] = { (char)c, 0 };
        int adv = fm_draw(&f, &t, 50, 40, s, 1, 1);
        if (adv != g->adv) { CHECK(0, "%s: width of '%c' %d, BDF %d", bdfname, c, adv, g->adv); bad++; continue; }
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int gx = x - 50 - g->xoff, gy = y - (40 - g->yoff - g->h);
                int want = gx >= 0 && gx < g->w && gy >= 0 && gy < g->h && (g->rows[gy] >> (g->w - 1 - gx) & 1);
                if ((buf[y * W + x] == 1) != want) { bad++; x = W; y = H; }
            }
        if (bad) { CHECK(0, "%s: pixels of '%c' differ", bdfname, c); break; }
    }
    CHECK(fm_text_width(&f, "Hello", -1) == bdf['H'].adv + bdf['e'].adv + 2 * bdf['l'].adv + bdf['o'].adv,
          "%s: fm_text_width", bdfname);
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_fonts System.rsrc fontdir\n"); return 2; }
    uint32_t size = 2u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 64);
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    struct res_io io = { fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io, "System.rsrc") > 0, "open System.rsrc");

    uint8_t name[256];
    int16_t id = -1;
    c2pstr_copy(name, "ninefold sans");
    GetFNum(name, &id);
    CHECK(id == kFontSans, "GetFNum: %d", id);
    GetFontName(systemFont, name);
    CHECK(name[0] == 15 && !memcmp(name + 1, "Ninefold System", 15), "GetFontName(0)");
    GetFontName(applFont, name);
    CHECK(!memcmp(name + 1, "Ninefold Sans", 13), "application font is Ninefold Sans");
    CHECK(RealFont(kFontSans, 12) && RealFont(kFontSans, 9) && !RealFont(kFontSans, 11), "RealFont");

    struct fm_font f;
    CHECK(fm_get(systemFont, 12, bold, &f) && f.synth == bold, "system font bold is synthetic");
    CHECK(fm_get(kFontSans, 11, normal, &f) && (f.size == 10 || f.size == 12), "nearest size: %d", f.size);
    CHECK(fm_get(999, 12, normal, &f) && f.family == kFontSans, "unknown family falls back to the application font");
    struct fm_metrics m;
    fm_get(systemFont, 12, normal, &f);
    fm_metrics(&f, &m);
    CHECK(m.ascent > 8 && m.descent > 1 && m.widmax > 6, "metrics %d %d %d", m.ascent, m.descent, m.widmax);
    struct fm_font fb;
    fm_get(systemFont, 12, bold, &fb);
    CHECK(fm_text_width(&fb, "abc", 3) == fm_text_width(&f, "abc", 3) + 3, "synthetic bold adds 1 per char");
    CHECK(fm_char_width(&f, 0xf0) > 0, "missing character has the missing symbol's width");

    /* Clipping: nothing outside the rectangle changes. */
    for (int i = 0; i < W * H; i++) buf[i] = 7;
    struct fm_target t = { buf, W, 60, 30, 90, 38 };
    fm_draw(&f, &t, 40, 40, "Clipping test WWW", -1, 1);
    int outside = 0, inside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            bool in = x >= 60 && x < 90 && y >= 30 && y < 38;
            if (buf[y * W + x] == 1) { if (in) inside++; else outside++; }
        }
    CHECK(outside == 0 && inside > 0, "clipping: %d outside, %d inside", outside, inside);

    compare_font(argv[2], "ninefold-system-12.bdf", systemFont, 12, normal);
    compare_font(argv[2], "ninefold-sans-9.bdf", kFontSans, 9, normal);
    compare_font(argv[2], "ninefold-sans-12.bdf", kFontSans, 12, normal);
    compare_font(argv[2], "ninefold-system-12.bdf", kFontSans, 12, bold);
    compare_font(argv[2], "ninefold-mono-10.bdf", kFontMono, 10, normal);
    compare_font(argv[2], "ninefold-mono-10b.bdf", kFontMono, 10, bold);

    if (fails) { printf("fonts: %d check(s) FAILED\n", fails); return 1; }
    printf("fonts: all checks passed\n");
    return 0;
}
