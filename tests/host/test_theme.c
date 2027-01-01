/* The themes (src/toolbox/theme.c):
 *
 *   test_theme ROM.rsrc System.rsrc art/wallpapers art/themes/views.jpg
 *
 * every theme's words can be read on what they stand on, its picture is
 * there, the pictures in Appearance are as many as the themes, and smooth
 * shapes are the same on all sides.
 * Original code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "toolbox/theme.h"
#include "toolbox/quickdraw.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static double lum(uint32_t c)
{
    double v[3];
    for (int i = 0; i < 3; i++) {
        double x = (c >> (16 - 8 * i) & 255) / 255.0;
        v[i] = x <= 0.03928 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
    }
    return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}
static double contrast(uint32_t a, uint32_t b)
{
    double x = lum(a), y = lum(b);
    return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

int main(int argc, char **argv)
{
    if (argc < 5)
        return 2;
    for (int i = 0; i < theme_count(); i++) {
        const struct theme *t = theme_at(i);
        CHECK(theme_choose(t->name) && theme_index() == i, "%s: chosen by its name", t->name);
        CHECK(contrast(0xffffff, t->hilite) >= 4.5, "%s: white on what is chosen: %.2f", t->name, contrast(0xffffff, t->hilite));
        CHECK(contrast(0x000000, t->plat) >= 7, "%s: black on its panels: %.2f", t->name, contrast(0x000000, t->plat));
        CHECK((LOOK == LOOK_DRESS) == (t->dress != NULL), "%s: dressed or not", t->name);
        for (int y = 0; y < 18; y++)
            CHECK(contrast(BAR_INK, NIGHT ? GLASS_TINT : theme_bar(y, 18)) >= 4.5, "%s: the menu bar's words, line %d", t->name, y);
        if (DRESS) {
            CHECK(contrast(DRESS->ink, DRESS->title.top) >= 4.5 && contrast(DRESS->ink, DRESS->title.foot) >= 4.5, "%s: its titles", t->name);
            CHECK(contrast(0xffffff, theme_mix(DRESS->chosen.top, DRESS->chosen.foot, 128)) >= 4.5, "%s: the chosen menu item", t->name);
        }
        if (ROUNDED)                        /* black words on a button of gel, whose middle is about this */
            CHECK(contrast(0x000000, theme_mix(GEL, 0xffffff, 50)) >= 4.5, "%s: the default button: %.2f", t->name, contrast(0x000000, theme_mix(GEL, 0xffffff, 50)));
        if (t->picture[0] != '=' && t->picture[0] != '#') {
            char path[600];
            snprintf(path, sizeof path, "%s/%s.jpg", argv[3], t->picture);
            FILE *f = fopen(path, "rb");
            CHECK(f, "%s: its picture, %s", t->name, path);
            if (f) fclose(f);
        }
        for (int k = 0; k < i; k++)
            CHECK(strcmp(t->name, theme_at(k)->name), "%s: twice", t->name);
    }
    int last = theme_index();
    CHECK(!theme_choose("No Such Theme") && theme_index() == last, "a name no theme has");
    CHECK(theme_choose("Jelly") && !strcmp(theme_at(theme_index())->name, "Glass"), "Jelly is Glass now");

    /* the pictures in Appearance: 88 x 60 for each, one above the other */
    FILE *f = fopen(argv[4], "rb");
    static uint8_t jpg[1 << 20];
    size_t n = f ? fread(jpg, 1, sizeof jpg, f) : 0;
    int w = 0, h = 0;
    for (size_t i = 2; i + 9 < n && jpg[i] == 0xff; i += 2u + (size_t)(jpg[i + 2] << 8 | jpg[i + 3]))
        if (jpg[i + 1] == 0xc0 || jpg[i + 1] == 0xc2) {
            h = jpg[i + 5] << 8 | jpg[i + 6], w = jpg[i + 7] << 8 | jpg[i + 8];
            break;
        }
    CHECK(w == 88 && h == 60 * theme_count(), "%s is %dx%d for %d themes: make themeviews", argv[4], w, h, theme_count());

    /* round corners: the same on all four sides, and as big as they should be */
    for (int r = 0; r <= 12; r++) {
        int sum = 0;
        for (int y = 0; y < 24; y++)
            for (int x = 0; x < 40; x++) {
                int c = theme_cover(x, y, 40, 24, r);
                sum += c;
                CHECK(c >= 0 && c <= 256 && c == theme_cover(39 - x, y, 40, 24, r) && c == theme_cover(x, 23 - y, 40, 24, r), "corner %d at %d, %d", r, x, y);
            }
        double want = 40 * 24 - (4 - M_PI) * r * r;
        CHECK(fabs(sum / 256.0 - want) < 4, "corners of %d: %.1f pixels, %.1f wanted", r, sum / 256.0, want);
    }
    CHECK(!theme_cover(-1, 3, 40, 24, 4) && !theme_cover(40, 3, 40, 24, 4), "nothing outside");
    if (fails) printf("theme: %d check(s) failed\n", fails);
    else printf("theme: %d themes, all checks passed\n", theme_count());
    return fails != 0;
}
