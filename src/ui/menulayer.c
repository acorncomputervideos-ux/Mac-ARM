/*
 * An open menu lies above everything the programs draw (0.994). While a
 * menu is down the other programs go on running, and one that draws all
 * the time (a game, the Jukebox's lights) used to draw over it, and what
 * the menu put back when it closed was out of date. So the Menu Manager
 * draws a menu on the screen as before, and then the picture is lifted off
 * into an overlay (gfx.c) and what was there comes back at once; for a
 * change it is laid down, drawn on, and lifted again. Nobody else runs in
 * between. Original code.
 */
#include "ui/menulayer.h"
#include "toolbox/menus.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"

static rect_t at;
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

static bool layer(enum mm_layer what, const Rect *r)
{
    if (what == mmLayerOpen) {
        let_go();
        int x0 = MAX(r->left, 0), y0 = MAX(r->top, 0), x1 = MIN(r->right, screen.w), y1 = MIN(r->bottom, screen.h);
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
                if (menu[y * at.w + x] >> 24)
                    row(y)[x] = __builtin_bswap32(menu[y * at.w + x] & 0xffffff);
    } else {
        for (int y = 0; y < at.h; y++)
            for (int x = 0; x < at.w; x++) {
                uint32_t v = row(y)[x], u = under[y * at.w + x];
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
