/*
 * The Control Strip (0.72; docs/DESKTOP.md). Original drawing: a bevelled
 * platinum bar with small pictures made for Ninefold (strip_art.h), lights
 * and a graph of how busy the processors are, and a tab at its
 * right end that folds it away. It lives on the desktop, under the
 * windows, so a window can cover it.
 */
#include "ui/ctlstrip.h"
#include "ui/wm.h"
#include "toolbox/theme.h"
#include "nethost.h"
#include "percpu.h"
#include "share.h"
#include "settings.h"
#include "kprintf.h"

#define TILE_W 31
#define TAB_W 12
#define BAR_H 26

static bool folded, pressed_on;
static int pressed = STRIP_NONE;
static int light_drawn = -1, share_drawn = -1;

bool ctlstrip_shown(void) { return strcmp(settings_get("desktop.controlstrip", "on"), "off") != 0; }

rect_t ctlstrip_rect(void)
{
    int w = folded ? TAB_W : TAB_W + TILE_W * (STRIP_NTILES - 1);
    return R(0, screen.h - BAR_H - 6, w, BAR_H);
}

int ctlstrip_room(void) { return ctlstrip_shown() ? TAB_W + TILE_W * (STRIP_NTILES - 1) + 10 : 0; }

rect_t ctlstrip_tile_rect(int tile)
{
    rect_t r = ctlstrip_rect();
    if (tile == STRIP_TAB)
        return R(r.x + r.w - TAB_W, r.y, TAB_W, r.h);
    if (folded || tile <= STRIP_TAB || tile >= STRIP_NTILES)
        return R(0, 0, 0, 0);
    return R(r.x + (tile - 1) * TILE_W, r.y, TILE_W, r.h);
}

/* Is the network up (Ethernet with an address, or Wi-Fi joined)? */
static int net_light(void)
{
    struct wifi_status w;
    wifi_get_status(&w);
    return !strcmp(net_status, "connected") || (w.present && w.state == WIFI_CONNECTED);
}

/* Sharing: 0 off, 1 waiting for the network, 2 on. */
static int share_light(void)
{
    struct share_status st;
    share_get_status(&st);
    return !st.on ? 0 : st.listening ? 2 : 1;
}

/* How busy the processors were, 0 to GRAPH_H, a sample every 2 s. */
#define GRAPH_W 14
#define GRAPH_H 9
static uint8_t graph[GRAPH_W];

static int load_now(void)
{
    uint32_t sum = 0, n = 0;
    for (int i = 0; i < MAX_CPUS; i++)
        if (cpus[i].online)
            sum += MIN(cpus[i].load_pct, 100u), n++;
    return n ? (int)((sum * GRAPH_H + n * 50) / (n * 100)) : 0;
}

bool ctlstrip_changed(void)
{
    bool moved = false;
    for (int i = 0; i < GRAPH_W; i++) {
        uint8_t v = i + 1 < GRAPH_W ? graph[i + 1] : (uint8_t)load_now();
        moved |= v != graph[i];
        graph[i] = v;
    }
    return ctlstrip_shown() && !folded && (moved || net_light() != light_drawn || share_light() != share_drawn);
}

#include "ui/strip_art.h"
#include "ui/strip_smooth.h"

static void draw_pic(int x, int y, int tile)
{
    if (PORCELAIN) {
        const uint32_t *s = smooth_pics[NIGHT ? 1 : 0][tile];
        for (int j = 0; j < SMOOTH_H; j++)
            for (int i = 0; i < SMOOTH_W; i++, s++) {
                int a = (int)(*s >> 24), px = x - 1 + i, py = y - 1 + j;
                if (a)
                    gfx_pixel(px, py, a == 255 ? *s & 0xffffff : theme_mix(gfx_get_pixel(px, py) & 0xffffff, *s & 0xffffff, a * 256 / 255));
            }
        return;
    }
    for (int j = 0; j < PIC_H; j++)
        for (int i = 0; i < PIC_W; i++) {
            char c = pics[tile][j][i];
            if (c != '.')
                gfx_pixel(x + i, y + j, strip_colour(c));
        }
}

void desk_box(rect_t r, int radius, struct shade s, int a);
static void light(rect_t k, color_t c)
{
    rect_t l = R(k.x + k.w - 9, k.y + 3, 6, 6);
    if (PORCELAIN) {                            /* a small round lamp, with a clear edge round it */
        desk_box(R(l.x - 2, l.y - 1, 9, 9), 4, theme_flatshade(NIGHT ? 0x2a2450 : 0xf4f4fa), 256);
        desk_box(R(l.x - 1, l.y, 7, 7), 3, theme_flatshade(c), 256);
        return;
    }
    gfx_fill(l, c);
    gfx_frame(l, 0x1a1c2c);
    gfx_pixel(l.x + 1, l.y + 1, C_WHITE);
}

void desk_box(rect_t r, int radius, struct shade s, int a)
{
    for (int y = 0; y < r.h; y++) {
        uint32_t c = theme_shade(s, y, r.h);
        for (int x = 0; x < r.w; x++) {
            int k = theme_cover(x, y, r.w, r.h, radius) * a / 256;
            if (k > 0 && r.x + x >= 0 && r.y + y < (int)screen.h && r.x + x < (int)screen.w)
                gfx_pixel(r.x + x, r.y + y, k >= 256 ? c : theme_mix(gfx_get_pixel(r.x + x, r.y + y) & 0xffffff, c, k));
        }
    }
}

void ctlstrip_draw(void)
{
    if (!ctlstrip_shown())
        return;
    rect_t r = ctlstrip_rect();
    if (ROUNDED) {                          /* from the screen's edge, its right end round, a soft shadow under it */
        rect_t o = R(-12, r.y, r.x + r.w + 12, r.h);
        for (int i = 2; i > 0; i--)
            desk_box(R(o.x, o.y + 1, o.w + i, o.h + i), 8 + i, theme_flatshade(0x000000), 44);
        uint32_t line = DRESS ? DRESS->line : GEL_LINE;
        if (PORCELAIN) {                    /* glass: one sees the desktop through it */
            desk_box(o, 9, theme_flatshade(NIGHT ? 0x8a80c8 : 0xffffff), NIGHT ? 110 : 150);
            desk_box(R(o.x, o.y + 1, o.w - 1, o.h - 2), 8, theme_flatshade(GLASS_TINT), GLASS_MORE);
        } else {
        desk_box(o, 8, theme_flatshade(line), 256);
        desk_box(R(o.x, o.y + 1, o.w - 1, o.h - 2), 7, (struct shade){ 0xffffff, theme_mix(C_PLAT, 0x000000, 26) }, 256);
        }
    } else {
    gfx_fill(R(r.x + 2, r.y + r.h, r.w, 2), C_SHADOW);           /* a shadow below and right */
    gfx_fill(R(r.x + r.w, r.y + 2, 2, r.h), C_SHADOW);
    gfx_fill(r, C_PLAT);
    gfx_frame(r, C_BLACK);
    gfx_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), C_WHITE, C_PLAT_DK);
    }
    for (int t = STRIP_TAB + 1; t < STRIP_NTILES && !folded; t++) {
        rect_t k = ctlstrip_tile_rect(t);
        bool down = pressed == t && pressed_on;
        if (down)
            gfx_fill(R(k.x + 2, k.y + 2, k.w - 3, k.h - 4), NIGHT ? 0x5a4a9c : C_PRESSED);
        draw_pic(k.x + 3, k.y + 5, t);
        {                                /* a menu: the small arrow */
            int ax = k.x + k.w - 6, ay = k.y + k.h - 8;
            if (PORCELAIN) {                    /* soft edges */
                uint32_t bg = gfx_get_pixel(ax, ay + 4) & 0xffffff;
                for (int j = 0; j < 4; j++)
                    for (int i = -3; i <= 3; i++) {
                        int d = 256 * 3 - 300 * (i < 0 ? -i : i) - 230 * j, a = MAX(0, MIN(256, d));
                        gfx_pixel(ax + i, ay + j, theme_mix(bg, NIGHT ? 0xc8c0f0 : 0x6a6884, a));
                    }
                goto arrowed;
            }
            gfx_hline(ax - 2, ay, 5, BAR_INK);
            gfx_hline(ax - 1, ay + 1, 3, BAR_INK);
            gfx_pixel(ax, ay + 2, BAR_INK);
        }
arrowed:
        if (t == STRIP_NETWORK) {
            light_drawn = net_light();
            light(k, light_drawn ? 0x40d050 : 0x909090);
        } else if (t == STRIP_SHARING) {
            share_drawn = share_light();
            light(k, share_drawn == 2 ? 0x40d050 : share_drawn ? 0xe8b840 : 0x909090);
        } else if (t == STRIP_ACTIVITY) {
            for (int i = 0; i < GRAPH_W; i++) {
                int h = graph[i], x = k.x + 5 + i, y = k.y + 5 + 3 + GRAPH_H;
                for (int j = 0; j <= h; j++)
                    gfx_pixel(x, y - j, j == h ? 0xa0f090 : j > 6 ? 0xe05048 : 0x2f7a44);
            }
        }
        if (PORCELAIN) {
            gfx_vline(k.x + k.w - 1, k.y + 6, k.h - 12, NIGHT ? 0x5a4f96 : 0xd4d4e2);
            continue;
        }
        gfx_vline(k.x + k.w - 1, k.y + 3, k.h - 6, NIGHT ? 0x4a3f86 : ROUNDED ? theme_mix(C_PLAT_DK, C_PLAT, 130) : C_PLAT_DK);  /* between the buttons */
        gfx_vline(k.x + k.w, k.y + 3, k.h - 6, C_WHITE);
    }
    rect_t tab = ctlstrip_tile_rect(STRIP_TAB);                  /* the tab: grip lines and a pointer */
    if (pressed == STRIP_TAB && pressed_on)
        gfx_fill(R(tab.x + 1, tab.y + 2, tab.w - 3, tab.h - 4), C_PRESSED);
    int cx = tab.x + tab.w / 2, cy = tab.y + tab.h / 2;
    for (int i = 0; i < 4; i++)
        gfx_vline(folded ? cx - 2 + i : cx + 1 - i, cy - i, 2 * i + 1, BAR_INK);
}

int ctlstrip_hit(int x, int y)
{
    if (!ctlstrip_shown() || !rect_contains(ctlstrip_rect(), x, y))
        return STRIP_NONE;
    for (int t = 0; t < STRIP_NTILES; t++)
        if (rect_contains(ctlstrip_tile_rect(t), x, y))
            return t;
    return STRIP_NONE;
}

void ctlstrip_toggle(void) { folded = !folded; }

void ctlstrip_press(int tile, bool down)
{
    pressed = tile;
    pressed_on = down;
}
