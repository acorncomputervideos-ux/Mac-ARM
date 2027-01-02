/*
 * An open menu lies above everything the programs draw (0.994). While a
 * menu is down the other programs go on running, and one that draws all
 * the time (a game, the Jukebox's lights) used to draw over it, and what
 * the menu put back when it closed was out of date. So the Menu Manager
 * draws a menu on the screen as before, and then the picture is lifted off
 * into an overlay (gfx.c) and what was there comes back at once; for a
 * change it is laid down, drawn on, and lifted again. Nobody else runs in
 * between. In most looks the overlay also has a soft shadow round the menu,
 * and smooth round corners (1.3). A menu beside another's item (1.9) has a
 * layer of its own, over those before it; the screen gets all of them laid
 * together. Original code.
 */
#include "ui/menulayer.h"
#include "ui/shadows.h"
#include "ui/glass.h"
#include "toolbox/quickdraw.h"
#include "toolbox/theme.h"
#include "toolbox/menus.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"

enum { DEEP = 6 };
static struct sheet {
    rect_t where, in;                   /* the overlay; the menu in it */
    uint32_t *dots, *kept;            /* 0xAARRGGBB; the back buffer's own */
    uint32_t *pane;                     /* what paper looks like there, when the look has frosted glass; 0xRRGGBB */
} sheets[DEEP];
static int nsheets;                     /* the last is the one that changes */
static struct sheet *sh = sheets;
#define at    sh->where
#define body  sh->in
#define menu  sh->dots
#define under sh->kept
static bool soft;
static const uint32_t *desk_glass;      /* qd_glass, while a menu is drawn on paper that is only plain */
static uint32_t plain;                  /* and that paper */
static uint32_t *together;              /* all of them, when there are several */

static uint32_t *row(int y) { return &screen.px[(at.y + y) * screen.stride + at.x]; }

/* Colour a over b, both with their cover in the top byte. */
static uint32_t over(uint32_t a, uint32_t b)
{
    uint32_t ca = a >> 24, cb = (b >> 24) * (255 - ca) / 255, all = ca + cb;
    if (ca == 255 || !b)
        return a;
    if (!all)
        return 0;
    return all << 24 | (theme_mix(b & 0xffffff, a & 0xffffff, (int)(ca * 256 / all)) & 0xffffff);
}

/* The screen gets what the sheets are now. */
static void show(void)
{
    rect_t all = sheets[0].where;
    gfx_menu_set(NULL, all);
    kfree(together);
    together = NULL;
    if (!nsheets)
        return;
    if (nsheets > 1) {
        int x1 = all.x + all.w, y1 = all.y + all.h;
        for (int i = 1; i < nsheets; i++) {
            const struct sheet *q = &sheets[i];
            all.x = MIN(all.x, q->where.x), all.y = MIN(all.y, q->where.y);
            x1 = MAX(x1, q->where.x + q->where.w), y1 = MAX(y1, q->where.y + q->where.h);
        }
        all.w = x1 - all.x, all.h = y1 - all.y;
        together = kzalloc((size_t)all.w * (size_t)all.h * 4);
        for (int i = 0; together && i < nsheets; i++) {
            const struct sheet *q = &sheets[i];
            for (int y = 0; y < q->where.h; y++) {
                uint32_t *d = together + (q->where.y - all.y + y) * all.w + q->where.x - all.x;
                const uint32_t *m = q->dots + y * q->where.w;
                for (int x = 0; x < q->where.w; x++)
                    d[x] = over(m[x], d[x]);
            }
        }
    }
    const struct sheet *last = &sheets[nsheets - 1];
    gfx_menu_set(together ? together : last->dots, together ? all : last->where);
}

static void let_go(void)                /* of the last */
{
    if (!nsheets)
        return;
    gfx_menu_set(NULL, at);
    kfree(menu);
    kfree(under);
    kfree(sh->pane);
    menu = under = sh->pane = NULL;
    if (--nsheets)
        sh = &sheets[nsheets - 1];
}

static void keep_under(void)
{
    for (int y = 0; y < at.h; y++)
        memcpy(under + y * at.w, row(y), (size_t)at.w * 4);
}

#define ROUND (PORCELAIN ? 8 : 5)
static bool in_corner(int x, int y)
{
    x += at.x - body.x;
    y += at.y - body.y;
    return x >= 0 && y >= 0 && x < body.w && y < body.h && (x < ROUND || x >= body.w - ROUND) && (y >= body.h - ROUND || (y < ROUND && body.y > kMenuBarHeight));
}

static uint32_t edge(void) { return NIGHT ? 0x6a5fa6 : menu_line(); }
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
        c = theme_mix(edge(), c, theme_cover(x - 1, y + more - 1, body.w - 2, h - 2, ROUND - 1));
    if (cover >= 256) {                     /* in Glass one sees a little through it, but not its words */
        bool paper = LOOK == LOOK_GLASS && (c & 255) > 0xe0 && (c >> 8 & 255) > 0xe0 && (c >> 16) > 0xe0;
        return (paper ? 0xec000000u : 0xff000000u) | c;
    }
    if (hangs && y < 0)
        return 0;
    if (!cover)
        return (uint32_t)MIN(dark, 255) << 24;
    int a = MIN(cover, 255), all = a + dark * (255 - a) / 255;             /* the line, over the shadow */
    return (uint32_t)all << 24 | theme_mix(0, edge(), a * 256 / MAX(all, 1));
}

static void draw_plain(void)
{
    if (qd_glass)
        desk_glass = qd_glass;
    qd_glass = NULL;
    plain = NIGHT ? qd_night_fill(C_PLAT) : C_PLAT;
}
static void draw_glass(void)
{
    if (desk_glass)
        qd_glass = desk_glass;
    desk_glass = NULL;
}

static bool layer(enum mm_layer what, const Rect *r)
{
    if (what == mmLayerOpen) {
        if (nsheets == DEEP)
            return false;
        sh = &sheets[nsheets++];
        soft = theme_soft();
        int more = soft ? SHADOW_REACH : 0;
        body = (rect_t){ r->left, r->top, r->right - r->left, r->bottom - r->top };
        int x0 = MAX(r->left - more, 0), y0 = MAX(r->top - (soft && r->top > kMenuBarHeight ? more : 0), 0);
        int x1 = MIN(r->right + more, screen.w), y1 = MIN(r->bottom + more + 4 * soft, screen.h);
        menu = under = sh->pane = NULL;
        if (x1 <= x0 || y1 <= y0) {
            let_go();
            return false;
        }
        at = (rect_t){ x0, y0, x1 - x0, y1 - y0 };
        menu = kmalloc((size_t)at.w * (size_t)at.h * 4);
        under = kmalloc((size_t)at.w * (size_t)at.h * 4);
        if (!menu || !under) {
            let_go();
            return false;
        }
        keep_under();
        if (PORCELAIN && (sh->pane = kmalloc((size_t)at.w * (size_t)at.h * 4))) {
            for (int i = 0; i < at.w * at.h; i++)
                sh->pane[i] = __builtin_bswap32(under[i]) & 0xffffff;
            if (!glass_make(sh->pane, sh->pane, at.w, at.w, at.h, 6, GLASS_TINT, NIGHT ? 168 : 222)) {
                kfree(sh->pane);
                sh->pane = NULL;
            }
        }
        draw_plain();
        return true;
    }
    if (!nsheets || !menu)
        return false;
    if (what == mmLayerClose) {
        let_go();
        show();
    } else if (what == mmLayerDown) {
        keep_under();
        draw_plain();
        for (int y = 0; y < at.h; y++)
            for (int x = 0; x < at.w; x++)
                if (soft && in_corner(x, y))        /* the plain menu again */
                    row(y)[x] = __builtin_bswap32(plain);
                else if (menu[y * at.w + x] >> 24 > 200)
                    row(y)[x] = __builtin_bswap32(menu[y * at.w + x] & 0xffffff);
    } else {
        draw_glass();
        for (int y = 0; y < at.h; y++)
            for (int x = 0; x < at.w; x++) {
                uint32_t v = row(y)[x], u = under[y * at.w + x];
                if (soft) {
                    uint32_t c = __builtin_bswap32(v) & 0xffffff;
                    menu[y * at.w + x] = softly(x, y, sh->pane && c == (plain & 0xffffff) ? sh->pane[y * at.w + x] : c);
                    row(y)[x] = u;
                    continue;
                }
                /* beside the shadow's ends nothing was drawn: what is there now shows */
                bool corner = (x >= at.w - 2 && y < 2) || (y >= at.h - 2 && x < 2);
                menu[y * at.w + x] = corner && v == u ? 0 : 0xff000000u | __builtin_bswap32(v);
                row(y)[x] = u;
            }
        show();
    }
    return true;
}

void menulayer_init(void) { mm_hooks.layer = layer; }
