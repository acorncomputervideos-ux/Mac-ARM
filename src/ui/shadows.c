/* Soft shadows under windows (see shadows.h). Original code. */
#include "ui/shadows.h"
#include "toolbox/windows.h"
#include "toolbox/quickdraw.h"
#include "toolbox/theme.h"
#include "toolbox/menus.h"
#include "kprintf.h"
#ifndef SHADOWS_HOST
#include "gfx/gfx.h"
#include "heap.h"
#endif

/* The edge of a box seen through a blur (a normal distribution, sigma 6):
 * 0..255 from 18 pixels outside it to 18 inside. The shadow of a whole box
 * is that along x times that along y. */
static const uint8_t edge[2 * SHADOW_REACH + 1] = {
    0, 1, 1, 2, 3, 4, 6, 9, 12, 17, 23, 31, 40, 52, 64, 79, 94, 111, 128,
    144, 161, 176, 191, 203, 215, 224, 232, 238, 243, 246, 249, 251, 252, 253, 254, 254, 255,
};
/* at the middle of pixel d */
static int soft(int d) { return d < -SHADOW_REACH ? 0 : d >= SHADOW_REACH ? 255 : (edge[d + SHADOW_REACH] + edge[d + SHADOW_REACH + 1] + 1) / 2; }
static int along(int p, int n) { return MAX(soft(p) - soft(p - n), 0); }

enum { DROP = 4 };                      /* the light comes from above */
int shadow_at(int x, int y, int w, int h, bool front)
{
    return along(x, w) * along(y - DROP, h) / 255 * (front ? 112 : 64) / 255;
}

/* ---- the map ---- */
struct job { uint8_t *map; int16_t *lo, *hi; int w, h; };

static void clear_rect(const Rect *r, void *ctx)
{
    const struct job *j = ctx;
    int l = MAX(r->left, 0), rr = MIN(r->right, j->w);
    for (int y = MAX(r->top, 0); y < MIN(r->bottom, j->h); y++) {
        int a = MAX(l, j->lo[y]), b = MIN(rr, j->hi[y]);
        if (a < b)
            memset(j->map + y * j->w + a, 0, (size_t)(b - a));
    }
}

static void cast(const struct job *j, const Rect *f, bool front, int top)
{
    int w = f->right - f->left, h = f->bottom - f->top;
    int l = MAX(f->left - SHADOW_REACH, 0), r = MIN(f->right + SHADOW_REACH, j->w);
    for (int y = MAX(f->top - SHADOW_REACH, top); y < MIN(f->bottom + SHADOW_REACH + DROP, j->h); y++) {
        bool beside = y >= f->top && y < f->bottom;     /* the window hides the middle */
        int down = along(y - f->top - DROP, h) * (front ? 112 : 64) / 255;
        uint8_t *row = j->map + y * j->w;
        for (int x = l; x < r; x++) {
            if (beside && x >= f->left && x < f->right)
                x = f->right;
            if (x >= r)
                break;
            int v = along(x - f->left, w) * down / 255, old = row[x];
            row[x] = (uint8_t)(old + v - old * v / 255);
        }
        j->lo[y] = (int16_t)MIN(j->lo[y], l);
        j->hi[y] = (int16_t)MAX(j->hi[y], r);
    }
}

/* Where a round corner cuts through a pixel that is not the window's, the
 * dark line round the window is carried on into it, thinly. */
static void corners(const struct job *j, const Rect *f, int round)
{
    int w = f->right - f->left;
    for (int y = 0; y < round; y++)
        for (int x = 0; x < theme_round(y, 999, round); x++) {
            int a = theme_cover(x, y, w, 999, round) * 150 / 256, yy = f->top + y;
            if (!a || yy < 0 || yy >= j->h)
                continue;
            int at[2] = { f->left + x, f->right - 1 - x };
            for (int s = 0; s < 2; s++)
                if (at[s] >= j->lo[yy] && at[s] < j->hi[yy])
                    j->map[yy * j->w + at[s]] = (uint8_t)MAX(j->map[yy * j->w + at[s]], a);
        }
}

static WindowPtr order[256];
static int visible(void)
{
    int n = 0;
    for (WindowPtr w = wm_first_window(); w && n < 256; w = wm_next_window(w))
        if (wm_is_visible(w))
            order[n++] = w;
    return n;
}

void shadow_map(uint8_t *map, int16_t *lo, int16_t *hi, int w, int h, int top)
{
    struct job j = { map, lo, hi, w, h };
    for (int y = 0; y < h; y++) {               /* what was there last time goes */
        if (lo[y] < hi[y])
            memset(map + y * w + lo[y], 0, (size_t)(hi[y] - lo[y]));
        lo[y] = (int16_t)w;
        hi[y] = 0;
    }
    if (!theme_soft())
        return;
    for (int i = visible() - 1; i >= 0; i--) {  /* from the back */
        Rect f;
        bool has = wm_frame(order[i], &f);
        if (has)
            cast(&j, &f, i == 0, top);
        qd_rgn_rects(wm_structure(order[i]), clear_rect, &j);
        if (has && WINDOW_ROUND)
            corners(&j, &f, WINDOW_ROUND);
    }
}

#ifndef SHADOWS_HOST
/* ---- on the screen ----
 * There are two maps: one is shown while the other is made, as the
 * pointer may be drawn from another thread at any moment. */
static struct { uint8_t *map; int16_t *lo, *hi; } maps[2];
static int sw, sh, shown;
static struct seen { Rect f; bool front; } seen[256];
static int nseen;
static bool was_soft;
static uint32_t key;

static void spoil(const Rect *f)
{
    gfx_mark_dirty(R(f->left - SHADOW_REACH, f->top - SHADOW_REACH, f->right - f->left + 2 * SHADOW_REACH, f->bottom - f->top + 2 * SHADOW_REACH + DROP));
}

static void arranged(void)
{
    if (sw != screen.w || sh != screen.h) {
        gfx_shadows_set(NULL, NULL, NULL);
        for (int i = 0; i < 2; i++) {
            kfree(maps[i].map);
            kfree(maps[i].lo);
            maps[i].map = kzalloc((size_t)screen.w * (size_t)screen.h);
            maps[i].lo = kzalloc(sizeof(int16_t) * 2 * (size_t)screen.h);
            maps[i].hi = maps[i].lo ? maps[i].lo + screen.h : NULL;
        }
        sw = screen.w;
        sh = screen.h;
        nseen = -1;
    }
    if (!maps[0].map || !maps[1].map || !maps[0].lo || !maps[1].lo)
        return;
    /* the same windows in the same places? */
    static struct seen now[256];
    int n = visible(), m = 0;
    uint32_t k = (uint32_t)LOOK * 31 + (uint32_t)WINDOW_ROUND + (mm_bar_hidden() ? 997 : 0);
    for (int i = 0; i < n; i++) {
        Rect f;
        bool has = wm_frame(order[i], &f);
        if (!has)
            GetRegionBounds(wm_structure(order[i]), &f);
        const int16_t v[6] = { f.top, f.left, f.bottom, f.right, has, (int16_t)i };
        for (int q = 0; q < 6; q++)
            k = (k ^ (uint16_t)v[q]) * 16777619u;
        now[m++] = (struct seen){ f, i == 0 };
    }
    if (k == key && nseen == m)
        return;
    key = k;
    int next = !shown;
    shadow_map(maps[next].map, maps[next].lo, maps[next].hi, sw, sh, mm_bar_hidden() ? 0 : kMenuBarHeight);
    gfx_shadows_set(maps[next].map, maps[next].lo, maps[next].hi);
    shown = next;
    if (theme_soft() || was_soft) {
        for (int i = 0; i < m || i < nseen; i++) {
            if (i < m && i < nseen && EqualRect(&now[i].f, &seen[i].f) && now[i].front == seen[i].front)
                continue;
            if (i < m)
                spoil(&now[i].f);
            if (i < nseen)
                spoil(&seen[i].f);
        }
    }
    was_soft = theme_soft();
    memcpy(seen, now, sizeof seen);
    nseen = m;
}

void shadows_init(void) { wm_hooks.arranged = arranged; }
#endif
