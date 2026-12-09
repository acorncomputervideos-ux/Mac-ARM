/*
 * Appearance themes (original; see theme.h). The colours are Ninefold's
 * own choices.
 */
#include "toolbox/theme.h"
#include "kprintf.h"

static const struct theme themes[] = {
    /*  name        plat      light     dark      track     pressed   hilite    fill      text */
    { "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff },
    { "Graphite", 0xdadbdd, 0xecedef, 0x95989e, 0xb8bbc1, 0x60646b, 0x56606e, 0x7a8494, 0xd2d7df },
    { "Sage",     0xd8dfd4, 0xe9eee6, 0x919c8d, 0xb4beb0, 0x5d6a59, 0x3c7649, 0x5a9a68, 0xcfe6d2 },
    { "Sand",     0xe1dbcd, 0xefeadf, 0xa19886, 0xc3bba8, 0x6f6655, 0x9c5426, 0xc07840, 0xf2d8bf },
    { "Lavender", 0xdedae7, 0xedeaf3, 0x9893a6, 0xbab5c9, 0x645e75, 0x6446ac, 0x8a6cd0, 0xddd2f5 },
    { "Ocean",    0xd6dde3, 0xe8edf1, 0x8e99a3, 0xb0bcc6, 0x56636e, 0x1f6f8b, 0x3f93ad, 0xc8e4ee },
};
#define N_THEMES (int)(sizeof themes / sizeof themes[0])

struct theme ui_theme = {
    "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff,
};
static int current;

int theme_count(void) { return N_THEMES; }
const struct theme *theme_at(int i) { return i >= 0 && i < N_THEMES ? &themes[i] : NULL; }
int theme_index(void) { return current; }

static bool same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a;
        char y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y)
            return false;
    }
    return *a == *b;
}

bool theme_choose(const char *name)
{
    for (int i = 0; i < N_THEMES; i++)
        if (same(themes[i].name, name)) {
            current = i;
            ui_theme = themes[i];
            return true;
        }
    return false;
}
