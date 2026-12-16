/*
 * The Control Strip (0.72; docs/DESKTOP.md). Original drawing: a bevelled
 * platinum bar with 16 x 14 pictures made for Ninefold, and a tab at its
 * right end that folds it away. It lives on the desktop, under the
 * windows, so a window can cover it.
 */
#include "ui/ctlstrip.h"
#include "ui/wm.h"
#include "toolbox/theme.h"
#include "nethost.h"
#include "settings.h"
#include "kprintf.h"

#define TILE_W 30
#define TAB_W 12
#define BAR_H 24

static bool folded, pressed_on;
static int pressed = STRIP_NONE;
static int light_drawn = -1;

bool ctlstrip_shown(void) { return strcmp(settings_get("desktop.controlstrip", "on"), "off") != 0; }

rect_t ctlstrip_rect(void)
{
    int w = folded ? TAB_W : TAB_W + TILE_W * (STRIP_NTILES - 1);
    return R(0, screen.h - BAR_H - 6, w, BAR_H);
}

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

bool ctlstrip_changed(void) { return ctlstrip_shown() && !folded && net_light() != light_drawn; }

/* The pictures: K black, W white, G grey, D dark grey, B blue, L light
 * blue, Y yellow, O orange, R red, P purple, N green, '.' clear. */
static const char *const pics[STRIP_NTILES][14] = {
    [STRIP_SOUND] = {
        "......K.........",
        ".....KK......K..",
        "....KWK...K...K.",
        "KKKKWGK....K..K.",
        "KWWWWGK....K...K",
        "KWWWWGK.K..K...K",
        "KWWWWGK.K..K...K",
        "KWWWWGK....K...K",
        "KKKKWGK....K..K.",
        "....KWK...K...K.",
        ".....KK......K..",
        "......K.........",
        "................",
        "................" },
    [STRIP_NETWORK] = {
        "................",
        "...KKKKKKKKKK...",
        "...KLLLLLLLLK...",
        "...KLBBBBBBLK...",
        "...KLBBBBBBLK...",
        "...KLLLLLLLLK...",
        "...KKKKKKKKKK...",
        ".......KK.......",
        ".....KKKKKK.....",
        "........K.......",
        "........K.......",
        "KKKKKKKKKKKKKKKK",
        "................",
        "................" },
    [STRIP_THEME] = {
        "....KKKKKKK.....",
        "..KKWWWWWWWKK...",
        ".KWWRRWWWWWWWK..",
        "KWWWRRWWWYYWWWK.",
        "KWWWWWWWWYYWWWK.",
        "KWNNWWWWWWWWWK..",
        "KWNNWWWWWWWKK...",
        "KWWWWWWWWWK.....",
        "KWBBWWWKKWK.....",
        ".KBBWWK..KWK....",
        "..KWWWK..KWK....",
        "...KKWWKKWK.....",
        ".....KKKKK......",
        "................" },
    [STRIP_SLEEP] = {
        ".....KKKK.......",
        "...KKYYK........",
        "..KYYYK.........",
        ".KYYYK.......K..",
        ".KYYK.......KKK.",
        "KYYYK........K..",
        "KYYYK...........",
        "KYYYK...........",
        "KYYYYK......K...",
        ".KYYYYK....KK...",
        ".KYYYYYKKKKYK...",
        "..KKYYYYYYYK....",
        "....KKKKKKK.....",
        "................" },
};

static color_t pic_colour(char c)
{
    switch (c) {
    case 'K': return 0x000000;
    case 'W': return 0xffffff;
    case 'G': return 0xbbbbbb;
    case 'D': return 0x666666;
    case 'B': return 0x3366cc;
    case 'L': return 0xa8c8f0;
    case 'Y': return 0xf0d040;
    case 'O': return 0xf09030;
    case 'R': return 0xe03030;
    case 'P': return 0x9040c0;
    case 'N': return 0x30a040;
    default:  return 0;
    }
}

static void draw_pic(int x, int y, int tile)
{
    for (int j = 0; j < 14; j++)
        for (int i = 0; i < 16; i++) {
            char c = pics[tile][j][i];
            if (c != '.')
                gfx_pixel(x + i, y + j, pic_colour(c));
        }
}

void ctlstrip_draw(void)
{
    if (!ctlstrip_shown())
        return;
    rect_t r = ctlstrip_rect();
    gfx_fill(R(r.x + 2, r.y + r.h, r.w, 2), C_SHADOW);           /* a shadow below and right */
    gfx_fill(R(r.x + r.w, r.y + 2, 2, r.h), C_SHADOW);
    gfx_fill(r, C_PLAT);
    gfx_frame(r, C_BLACK);
    gfx_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), C_WHITE, C_PLAT_DK);
    for (int t = STRIP_SOUND; t < STRIP_NTILES && !folded; t++) {
        rect_t k = ctlstrip_tile_rect(t);
        bool down = pressed == t && pressed_on;
        if (down)
            gfx_fill(R(k.x + 2, k.y + 2, k.w - 3, k.h - 4), C_PRESSED);
        draw_pic(k.x + 6, k.y + 5, t);
        if (t != STRIP_SLEEP) {                                 /* a menu: the small arrow */
            int ax = k.x + k.w - 6, ay = k.y + k.h - 7;
            gfx_hline(ax - 2, ay, 5, C_BLACK);
            gfx_hline(ax - 1, ay + 1, 3, C_BLACK);
            gfx_pixel(ax, ay + 2, C_BLACK);
        }
        if (t == STRIP_NETWORK) {
            light_drawn = net_light();
            gfx_fill(R(k.x + 22, k.y + 4, 4, 4), light_drawn ? 0x30c040 : 0x999999);
            gfx_frame(R(k.x + 21, k.y + 3, 6, 6), C_PLAT_DK);
        }
        gfx_vline(k.x + k.w - 1, k.y + 3, k.h - 6, C_PLAT_DK);  /* between the buttons */
        gfx_vline(k.x + k.w, k.y + 3, k.h - 6, C_WHITE);
    }
    rect_t tab = ctlstrip_tile_rect(STRIP_TAB);                  /* the tab: grip lines and a pointer */
    if (pressed == STRIP_TAB && pressed_on)
        gfx_fill(R(tab.x + 1, tab.y + 2, tab.w - 3, tab.h - 4), C_PRESSED);
    int cx = tab.x + tab.w / 2, cy = tab.y + tab.h / 2;
    for (int i = 0; i < 4; i++)
        gfx_vline(folded ? cx - 2 + i : cx + 1 - i, cy - i, 2 * i + 1, C_BLACK);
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
