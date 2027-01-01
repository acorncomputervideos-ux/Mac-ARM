/* Host unit test for src/toolbox/fonts.c (Font Manager + text renderer).
 *
 *   test_fonts System.rsrc third_party/fonts
 *
 * Opens the system resource file made by tools/mksystem.py, checks family
 * lookup and strike selection, then draws every ASCII character and
 * compares the pixels with the BDF greymap the NFNT and NGRY were built
 * from: 1-bit drawing (FM_SET) against the greymap thresholded as
 * tools/mksystem.py does, coverage (FM_COVER) level for level, and a blend
 * (FM_BLEND) of white ink over black. */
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
struct bglyph { int adv, w, h, xoff, yoff; uint8_t lv[40][40]; bool present; };
static struct bglyph bdf[256];
static int bdf_ascent, bdf_bpp;
#define THRESHOLD 7             /* as tools/mksystem.py */

static void load_bdf(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(1); }
    memset(bdf, 0, sizeof bdf);
    char line[256];
    int code = -1, row = -1, dummy;
    bdf_bpp = 1;
    while (fgets(line, sizeof line, f)) {
        struct bglyph *g = code >= 0 && code < 256 ? &bdf[code] : NULL;
        if (sscanf(line, "SIZE %d %d %d %d", &dummy, &dummy, &dummy, &bdf_bpp) == 4) continue;
        if (sscanf(line, "FONT_ASCENT %d", &bdf_ascent) == 1) continue;
        if (sscanf(line, "ENCODING %d", &code) == 1) { row = -1; continue; }
        if (g && sscanf(line, "DWIDTH %d", &g->adv) == 1) continue;
        if (g && sscanf(line, "BBX %d %d %d %d", &g->w, &g->h, &g->xoff, &g->yoff) == 4) continue;
        if (g && !strncmp(line, "BITMAP", 6)) { row = 0; g->present = true; continue; }
        if (!strncmp(line, "ENDCHAR", 7)) { row = -1; code = -1; continue; }
        if (g && row >= 0 && row < 40) {
            for (int x = 0; x < g->w && x < 40; x++) {
                char hx[2] = { line[bdf_bpp == 4 ? x : x / 4], 0 };
                int v = (int)strtol(hx, NULL, 16);
                g->lv[row][x] = (uint8_t)(bdf_bpp == 4 ? v : ((v >> (3 - x % 4)) & 1) * 15);
            }
            row++;
        }
    }
    fclose(f);
}

#define W 200
#define H 60
static uint32_t buf[W * H];

/* The BDF level at buffer pixel x,y for glyph g drawn at pen 50, baseline 40. */
static int level(const struct bglyph *g, int x, int y)
{
    int gx = x - 50 - g->xoff, gy = y - (40 - g->yoff - g->h);
    return gx >= 0 && gx < g->w && gy >= 0 && gy < g->h ? g->lv[gy][gx] : 0;
}

static void compare_font(const char *dir, const char *bdfname, int16_t family, int16_t size, uint8_t style)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, bdfname);
    load_bdf(path);
    struct fm_font f;
    CHECK(fm_get(family, size, style, &f) && f.synth == 0, "%s: strike", bdfname);
    CHECK(bdf_bpp != 4 || f.grey, "%s: has a greymap", bdfname);
    int bad = 0;
    for (int c = 0x21; c < 0x7f && !bad; c++) {
        struct bglyph *g = &bdf[c];
        if (!g->present) continue;
        char s[2] = { (char)c, 0 };
        for (int mode = FM_SET; mode <= FM_COVER && !bad; mode++) {
            struct fm_target t = { buf, W, 0, 0, W, H, (enum fm_mode)mode };
            memset(buf, 0, sizeof buf);
            uint32_t ink = mode == FM_SET ? 1 : 0x00ffffff;
            int adv = fm_draw(&f, &t, 50, 40, s, 1, ink);
            if (adv != g->adv) { CHECK(0, "%s: width of '%c' %d, BDF %d", bdfname, c, adv, g->adv); bad++; break; }
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    int lv = level(g, x, y);
                    uint32_t want = mode == FM_SET ? (lv >= THRESHOLD) : mode == FM_COVER ? (uint32_t)lv * 17
                                  : (uint32_t)lv * 17 * 0x010101u;
                    if (buf[y * W + x] != want) {
                        CHECK(0, "%s: pixels of '%c' differ (mode %d at %d,%d: %x, want %x)",
                              bdfname, c, mode, x, y, buf[y * W + x], want);
                        bad++; x = W; y = H;
                    }
                }
        }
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
    static const struct { int16_t id; const char *name; } fams[] = {
        { 2, "Ninefold Book" }, { 4, "Ninefold Mono" }, { 20, "Ninefold Serif" },
        { 21, "Ninefold Grotesque" }, { 22, "Ninefold Typewriter" },
    };
    for (unsigned i = 0; i < sizeof fams / sizeof fams[0]; i++) {
        c2pstr_copy(name, fams[i].name);
        GetFNum(name, &id);
        CHECK(id == fams[i].id, "GetFNum(%s): %d", fams[i].name, id);
        CHECK(RealFont(fams[i].id, 12) && RealFont(fams[i].id, 10), "%s 10 and 12", fams[i].name);
    }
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
    CHECK(fm_get(20, 12, bold | italic, &f) && f.synth == bold && f.size == 12,
          "bold italic: the italic strike with synthetic bold (synth %d)", f.synth);
    CHECK(fm_get(kFontSans, 14, italic, &f) && f.synth == 0 && f.grey, "Sans 14 italic is real and smooth");
    fm_get(systemFont, 12, normal, &f);

    /* Clipping: nothing outside the rectangle changes. */
    for (int i = 0; i < W * H; i++) buf[i] = 7;
    struct fm_target t = { buf, W, 60, 30, 90, 38, FM_SET };
    fm_draw(&f, &t, 40, 40, "Clipping test WWW", -1, 1);
    int outside = 0, inside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            bool in = x >= 60 && x < 90 && y >= 30 && y < 38;
            if (buf[y * W + x] == 1) { if (in) inside++; else outside++; }
        }
    CHECK(outside == 0 && inside > 0, "clipping: %d outside, %d inside", outside, inside);

    /* Smooth clipping too */
    for (int i = 0; i < W * H; i++) buf[i] = 7;
    t.mode = FM_BLEND;
    fm_draw(&f, &t, 40, 40, "Clipping test WWW", -1, 0x00ffffff);
    outside = inside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (buf[y * W + x] != 7) { if (x >= 60 && x < 90 && y >= 30 && y < 38) inside++; else outside++; }
    CHECK(outside == 0 && inside > 0, "smooth clipping: %d outside, %d inside", outside, inside);

    compare_font(argv[2], "ninefold-system-12.bdf", systemFont, 12, normal);
    compare_font(argv[2], "ninefold-sans-9.bdf", kFontSans, 9, normal);
    compare_font(argv[2], "ninefold-sans-12.bdf", kFontSans, 12, normal);
    compare_font(argv[2], "ninefold-sans-12b.bdf", kFontSans, 12, bold);
    compare_font(argv[2], "ninefold-sans-24i.bdf", kFontSans, 24, italic);
    compare_font(argv[2], "ninefold-mono-10.bdf", kFontMono, 10, normal);
    compare_font(argv[2], "ninefold-mono-10b.bdf", kFontMono, 10, bold);
    compare_font(argv[2], "ninefold-serif-18.bdf", 20, 18, normal);
    compare_font(argv[2], "ninefold-book-14i.bdf", 2, 14, italic);
    compare_font(argv[2], "ninefold-rounded-12.bdf", 240, 12, normal);
    compare_font(argv[2], "ninefold-pixel-12.bdf", 243, 12, normal);
    compare_font(argv[2], "ninefold-arcade-12.bdf", 244, 12, normal);

    /* The system font choice (0.74): family 0 becomes the chosen one,
     * with its style, for every request, and comes back. */
    {
        static const int16_t want_fam[] = { systemFont, 21, 2, 240, 241, 242, 243, 244 };
        static const uint8_t want_style[] = { normal, bold, bold, normal, normal, normal, normal, normal };
        static const int16_t want_size[] = { 12, 12, 14, 12, 12, 12, 12, 12 };     /* Book one size up (0.75) */
        CHECK(fm_sysfont_count() == 8 && fm_sysfont_index() == 0, "system font choices: %d", fm_sysfont_count());
        for (int i = 0; i < fm_sysfont_count(); i++) {
            CHECK(fm_sysfont_choose(i) && fm_sysfont_index() == i, "choose %s", fm_sysfont_name(i));
            CHECK(fm_sysfont_find(fm_sysfont_name(i)) == i, "find %s", fm_sysfont_name(i));
            struct fm_font g;
            CHECK(fm_get(systemFont, 12, normal, &g) && g.family == want_fam[i] && g.style == want_style[i] &&
                  g.synth == 0 && g.size == want_size[i] && g.grey,
                  "%s: family %d style %d synth %d size %d", fm_sysfont_name(i), g.family, g.style, g.synth, g.size);
            fm_get(systemFont, 12, normal, &g);         /* from the cache, the same */
            CHECK(g.family == want_fam[i], "%s from the cache", fm_sysfont_name(i));
            struct fm_metrics gm;
            fm_metrics(&g, &gm);
            CHECK(gm.ascent <= 14 && gm.descent <= 4, "%s fits the menu bar: %d %d", fm_sysfont_name(i), gm.ascent, gm.descent);
            fm_sysfont_raw(true);                       /* the panel showing Ninefold System */
            CHECK(fm_get(systemFont, 12, normal, &g) && g.family == systemFont, "%s: raw", fm_sysfont_name(i));
            fm_sysfont_raw(false);
            CHECK(fm_get(systemFont, 12, normal, &g) && g.family == want_fam[i], "%s: after raw", fm_sysfont_name(i));
            CHECK(fm_get(kFontSans, 12, normal, &g) && g.family == kFontSans, "%s: other families stay", fm_sysfont_name(i));
        }
        CHECK(fm_sysfont_choose(6), "Pixel");
        compare_font(argv[2], "ninefold-pixel-12.bdf", systemFont, 12, normal);   /* drawn as the system font */
        int grey_levels = 0;
        for (int c = 0x21; c < 0x7f; c++)
            for (int y = 0; bdf[c].present && y < bdf[c].h; y++)
                for (int x = 0; x < bdf[c].w; x++)
                    grey_levels += bdf[c].lv[y][x] != 0 && bdf[c].lv[y][x] != 15;
        CHECK(grey_levels == 0, "Pixel is crisp: %d grey pixels", grey_levels);
        CHECK(!fm_sysfont_choose(8) && !fm_sysfont_choose(-1) && fm_sysfont_index() == 6, "bad choices change nothing");
        CHECK(fm_sysfont_find("Chicago") == -1, "no such choice");
        CHECK(fm_sysfont_choose(0), "back to Ninefold System");
        struct fm_font g;
        CHECK(fm_get(systemFont, 12, normal, &g) && g.family == systemFont && g.style == normal, "Ninefold System again");
        printf("ok   system font choices: %d, each resolved, cached, shown raw and undone\n", fm_sysfont_count());
    }
    compare_font(argv[2], "ninefold-typewriter-12.bdf", 22, 12, normal);

    if (fails) { printf("fonts: %d check(s) FAILED\n", fails); return 1; }
    printf("fonts: all checks passed\n");
    return 0;
}
