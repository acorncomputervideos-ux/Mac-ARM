/*
 * An open menu lies above everything the programs draw (0.994). While a
 * menu is down the other programs go on running, and one that draws all
 * the time (a game, the Jukebox's lights) used to draw over it, and what
 * the menu put back when it closed was out of date. So the Menu Manager
 * draws a menu on the screen as before, and then the picture is lifted off
 * into an overlay (gfx.c) and what was there comes back at once; for a
 * change it is laid down, drawn on, and lifted again. Nobody else runs in
 * between. In most looks the overlay also has a soft shadow round the menu,
 * and smooth round corners (1.3). Original code.
 */
#include "ui/menulayer.h"
#include "ui/shadows.h"
#include "toolbox/theme.h"
#include "toolbox/menus.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"

static rect_t at, body;                 /* the overlay; the menu in it */
static bool soft;
static uint32_t *menu, *under;          /* 0xffRRGGBB; the back buffer's own */

static uint32_t *row(int y) { return &screen.px[(at.y + y) * screen.stride + at.x]; }

static void let_go(void)
{
    gfx_menu_set(NULL, at);
    kfree(menu);
    kfree(under);
    menu = under = NULL;
}

static void keep_under(void)
{
    for (int y = 0; y < at.h; y++)
        memcpy(under + y * at.w, row(y), (size_t)at.w * 4);
}

enum { ROUND = 5 };
static bool in_corner(int x, int y)
{
    x += at.x - body.x;
    y += at.y - body.y;
    return x >= 0 && y >= 0 && x < body.w && y < body.h && (x < ROUND || x >= body.w - ROUND) && (y >= body.h - ROUND || (y < ROUND && body.y > kMenuBarHeight));
}

/* The overlay's pixel x, y, where the menu was drawn as c: its corners are
 * round (not the upper ones of a menu that hangs from the bar), and there is
 * its shadow. */
static uint32_t softly(int x, int y, uint32_t c)
{
    x += at.x - body.x;
    y += at.y - body.y;
    bool hangs = body.y <= kMenuBarHeight;
    int more = hangs ? ROUND : 0, h = body.h + more;        /* the top is behind the bar */
    int cover = theme_cover(x, y + more, body.w, h, ROUND) * (y >= 0), dark = shadow_at(x, y, body.w, body.h, true) * 5 / 4;
    if (cover >= 256 && (y > body.h - ROUND || (!hangs && y < ROUND)))     /* the line follows the corner */
        c = theme_mix(menu_line(), c, theme_cover(x - 1, y + more - 1, body.w - 2, h - 2, ROUND - 1));
    if (cover >= 256) {                     /* in Glass one sees a little through it, but not its words */
        bool paper = LOOK == LOOK_GLASS && (c & 255) > 0xe0 && (c >> 8 & 255) > 0xe0 && (c >> 16) > 0xe0;
        return (paper ? 0xec000000u : 0xff000000u) | c;
    }
    if (hangs && y < 0)
        return 0;
    if (!cover)
        return (uint32_t)MIN(dark, 255) << 24;
    int a = MIN(cover, 255), all = a + dark * (255 - a) / 255;             /* the line, over the shadow */
    return (uint32_t)all << 24 | theme_mix(0, menu_line(), a * 256 / MAX(all, 1));
}

static bool layer(enum mm_layer what, const Rect *r)
{
    if (what == mmLayerOpen) {
        let_go();
        soft = theme_soft();
        int more = soft ? SHADOW_REACH : 0;
        body = (rect_t){ r->left, r->top, r->right - r->left, r->bottom - r->top };
        int x0 = MAX(r->left - more, 0), y0 = MAX(r->top - (soft && r->top > kMenuBarHeight ? more : 0), 0);
        int x1 = MIN(r->right + more, screen.w), y1 = MIN(r->bottom + more + 4 * soft, screen.h);
        if (x1 <= x0 || y1 <= y0)
            return false;
        at = (rect_t){ x0, y0, x1 - x0, y1 - y0 };
        menu = kmalloc((size_t)at.w * (size_t)at.h * 4);
        under = kmalloc((size_t)at.w * (size_t)at.h * 4);
        if (!menu || !under) {
            let_go();
            return false;
        }
        keep_under();
        return true;
    }
    if (!menu)
        return false;
    if (what == mmLayerClose) {
        let_go();
    } else if (what == mmLayerDown) {
        keep_under();
        for (int y = 0; y < at.h; y++)
            for (int x = 0; x < at.w; x++)
                if (soft && in_corner(x, y))        /* the plain menu again */
                    row(y)[x] = __builtin_bswap32(C_PLAT);
                else if (menu[y * at.w + x] >> 24 > 200)
                    row(y)[x] = __builtin_bswap32(menu[y * at.w + x] & 0xffffff);
    } else {
        for (int y = 0; y < at.h; y++)
            for (int x = 0; x < at.w; x++) {
                uint32_t v = row(y)[x], u = under[y * at.w + x];
                if (soft) {
                    menu[y * at.w + x] = softly(x, y, __builtin_bswap32(v) & 0xffffff);
                    row(y)[x] = u;
                    continue;
                }
                /* beside the shadow's ends nothing was drawn: what is there now shows */
                bool corner = (x >= at.w - 2 && y < 2) || (y >= at.h - 2 && x < 2);
                menu[y * at.w + x] = corner && v == u ? 0 : 0xff000000u | __builtin_bswap32(v);
                row(y)[x] = u;
            }
        gfx_menu_set(menu, at);
    }
    return true;
}

void menulayer_init(void) { mm_hooks.layer = layer; }
