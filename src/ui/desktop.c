/*
 * Ninefold desktop shell - milestone 0.
 *
 * A Platinum-style desktop drawn natively in ARM code: menu bar with
 * pull-down menus, a window with title-bar stripes and widgets, volume
 * icons and a pointer. Input comes from the serial console until the
 * USB (xHCI) driver lands:
 *
 *   arrow keys / w a s d  move pointer 8 px     W A S D  move 32 px
 *   space or Enter        click                  ?        help on serial
 *   !                     trigger a test exception (debug)
 *
 * This file is a deliberately simple precursor of the Window Manager,
 * Menu Manager and Finder; it is replaced piece by piece by the Toolbox.
 */
#include "ui/desktop.h"
#include "ui/art.h"
#include "gfx/gfx.h"
#include "board.h"
#include "fb.h"
#include "heap.h"
#include "memmap.h"
#include "memtest.h"
#include "mmu.h"
#include "pmm.h"
#include "kprintf.h"
#include "mmio.h"
#include "timer.h"
#include "uart.h"

/* ---- Palette ----------------------------------------------------------- */
#define C_BLACK      0x000000
#define C_WHITE      0xffffff
#define C_PLAT       0xdddddd
#define C_PLAT_LT    0xeeeeee
#define C_PLAT_DK    0x999999
#define C_SHADOW     0x555555
#define C_HILITE     0x3355cc
#define C_DISABLED   0x9a9a9a
#define C_DESK_FG    0x5a64a8
#define C_DESK_BG    0x6670b4

#define MENU_H   20
#define TITLE_H  19

static const uint8_t desk_pattern[8] = {
    0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00,
};

/* ---- State --------------------------------------------------------------- */
static uint64_t g_boot_el;
static uint64_t g_boot_us;

static int  cur_x = 200, cur_y = 200;
static bool cur_visible;
static uint32_t cur_save[CURSOR_W * CURSOR_H];

enum win_kind { WIN_NONE, WIN_ABOUT, WIN_HELP, WIN_VOLUME };
static enum win_kind win = WIN_ABOUT;
static rect_t win_rect;

enum { SEL_NONE = -1, SEL_SD = 0, SEL_BIN = 1 };
static int icon_sel = SEL_NONE;

struct menu {
    const char *title;          /* NULL: system logo menu */
    const char *items[8];       /* "-" separator, "(" prefix = disabled */
    int x, w;                   /* title hit box, filled at layout time */
};

enum { M_SYSTEM, M_FILE, M_EDIT, M_VIEW, M_SPECIAL, M_HELP, M_COUNT };

static struct menu menus[M_COUNT] = {
    { NULL,      { "About Ninefold...", "-", "(Control Panels", "(Chooser" } },
    { "File",    { "(New Folder", "(Open", "-", "(Get Info", "-", "Close Window" } },
    { "Edit",    { "(Undo", "-", "(Cut", "(Copy", "(Paste", "(Clear", "(Select All" } },
    { "View",    { "(as Icons", "(as List", "-", "Clean Up" } },
    { "Special", { "(Empty Bin...", "Memory Test", "-", "(Sleep", "Restart", "Shut Down" } },
    { "Help",    { "Ninefold Help" } },
};

static int open_menu = -1;
static rect_t menu_drop;
static uint32_t *menu_save;          /* kmalloc'd while a menu is open */

/* ---- Cursor -------------------------------------------------------------- */
static rect_t cursor_rect(void) { return R(cur_x, cur_y, CURSOR_W, CURSOR_H); }

static void cursor_hide(void)
{
    if (cur_visible) {
        gfx_restore(cursor_rect(), cur_save);
        cur_visible = false;
    }
}

static void cursor_show(void)
{
    if (!cur_visible) {
        gfx_save(cursor_rect(), cur_save);
        gfx_pixmap(cur_x, cur_y, &cursor_pm);
        cur_visible = true;
    }
}

/* ---- Menu bar ------------------------------------------------------------ */
static void draw_menu_title(int i, bool hilite)
{
    struct menu *m = &menus[i];
    rect_t r = R(m->x, 1, m->w, MENU_H - 2);
    gfx_fill(r, hilite ? C_HILITE : C_PLAT);
    if (m->title)
        gfx_text(m->x + 8, 4, m->title, hilite ? C_WHITE : C_BLACK);
    else
        gfx_pixmap(m->x + 8, 4, &logo_pm);
}

static void draw_clock(void)
{
    char buf[32];
    uint64_t s = (timer_us() - g_boot_us) / 1000000;
    ksnprintf(buf, sizeof buf, "Up %u:%02u:%02u",
              (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    int w = gfx_text_width(buf);
    gfx_fill(R(screen.w - 130, 1, 130 - 12, MENU_H - 2), C_PLAT);
    gfx_text(screen.w - 12 - w, 4, buf, C_BLACK);
}

static void draw_menubar(void)
{
    gfx_fill(R(0, 0, screen.w, MENU_H), C_PLAT);
    gfx_hline(0, 0, screen.w, C_WHITE);
    gfx_hline(0, MENU_H - 2, screen.w, C_PLAT_DK);
    gfx_hline(0, MENU_H - 1, screen.w, C_BLACK);

    int x = 10;
    for (int i = 0; i < M_COUNT; i++) {
        menus[i].x = x;
        menus[i].w = menus[i].title ? gfx_text_width(menus[i].title) + 16 : 30;
        x += menus[i].w;
        draw_menu_title(i, i == open_menu);
    }
    draw_clock();
    /* Rounded screen corners, as on the classic desktop. */
    gfx_pixel(0, 0, C_BLACK); gfx_pixel(1, 0, C_BLACK); gfx_pixel(0, 1, C_BLACK);
    int r = screen.w - 1;
    gfx_pixel(r, 0, C_BLACK); gfx_pixel(r - 1, 0, C_BLACK); gfx_pixel(r, 1, C_BLACK);
}

static int menu_item_count(int i)
{
    int n = 0;
    while (n < 8 && menus[i].items[n])
        n++;
    return n;
}

static int item_height(const char *it) { return it[0] == '-' ? 8 : 18; }

static void menu_open(int i)
{
    struct menu *m = &menus[i];
    int n = menu_item_count(i), h = 4, w = 0;
    for (int k = 0; k < n; k++) {
        const char *t = m->items[k][0] == '(' ? m->items[k] + 1 : m->items[k];
        h += item_height(m->items[k]);
        w = MAX(w, gfx_text_width(t));
    }
    w += 40;
    menu_drop = R(m->x, MENU_H - 1, w + 2, h + 2);   /* +2 for drop shadow */
    menu_save = kmalloc((size_t)menu_drop.w * (size_t)menu_drop.h * 4);
    if (!menu_save)
        return;
    gfx_save(menu_drop, menu_save);

    rect_t body = R(menu_drop.x, menu_drop.y, w, h);
    gfx_fill(body, C_PLAT);
    gfx_frame(body, C_BLACK);
    gfx_bevel(R(body.x + 1, body.y + 1, body.w - 2, body.h - 2), C_WHITE, C_PLAT_DK);
    gfx_fill(R(body.x + 2, body.y + body.h, body.w, 2), C_SHADOW);
    gfx_fill(R(body.x + body.w, body.y + 2, 2, body.h), C_SHADOW);

    int y = body.y + 2;
    for (int k = 0; k < n; k++) {
        const char *it = m->items[k];
        if (it[0] == '-') {
            gfx_hline(body.x + 1, y + 3, body.w - 2, C_PLAT_DK);
            gfx_hline(body.x + 1, y + 4, body.w - 2, C_WHITE);
        } else if (it[0] == '(') {
            gfx_text(body.x + 16, y + 3, it + 1, C_DISABLED);
        } else {
            gfx_text(body.x + 16, y + 3, it, C_BLACK);
        }
        y += item_height(it);
    }
    open_menu = i;
    draw_menu_title(i, true);
}

static void menu_close(void)
{
    if (open_menu < 0)
        return;
    gfx_restore(menu_drop, menu_save);
    kfree(menu_save);
    menu_save = NULL;
    draw_menu_title(open_menu, false);
    open_menu = -1;
}

/* Returns item index under (x, y) in the open menu, or -1. */
static int menu_hit(int x, int y)
{
    if (open_menu < 0 || !rect_contains(menu_drop, x, y))
        return -1;
    int iy = menu_drop.y + 2, n = menu_item_count(open_menu);
    for (int k = 0; k < n; k++) {
        int h = item_height(menus[open_menu].items[k]);
        if (y >= iy && y < iy + h)
            return k;
        iy += h;
    }
    return -1;
}

/* ---- Windows ------------------------------------------------------------- */
static void draw_title_box(int x, int y)
{
    gfx_fill(R(x, y, 11, 11), C_PLAT);
    gfx_frame(R(x, y, 11, 11), C_SHADOW);
    gfx_bevel(R(x + 1, y + 1, 9, 9), C_WHITE, C_PLAT_DK);
}

static rect_t close_box(void) { return R(win_rect.x + 8, win_rect.y + 4, 11, 11); }

static void draw_window_frame(rect_t r, const char *title)
{
    gfx_fill(R(r.x + 3, r.y + r.h, r.w, 2), C_SHADOW);       /* drop shadow */
    gfx_fill(R(r.x + r.w, r.y + 3, 2, r.h), C_SHADOW);
    gfx_fill(r, C_PLAT);
    gfx_frame(r, C_BLACK);
    gfx_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), C_WHITE, C_PLAT_DK);

    /* Title bar stripes */
    for (int k = 0; k < 6; k++) {
        gfx_hline(r.x + 4, r.y + 4 + 2 * k, r.w - 8, C_PLAT_DK);
        gfx_hline(r.x + 4, r.y + 5 + 2 * k, r.w - 8, C_WHITE);
    }
    draw_title_box(r.x + 8, r.y + 4);                  /* close    */
    draw_title_box(r.x + r.w - 38, r.y + 4);           /* zoom     */
    gfx_frame(R(r.x + r.w - 35, r.y + 7, 5, 5), C_SHADOW);
    draw_title_box(r.x + r.w - 21, r.y + 4);           /* collapse */
    gfx_hline(r.x + r.w - 18, r.y + 9, 5, C_SHADOW);

    int tw = gfx_text_width(title);
    int tx = r.x + (r.w - tw) / 2;
    gfx_fill(R(tx - 8, r.y + 2, tw + 16, TITLE_H - 3), C_PLAT);
    gfx_text(tx, r.y + 4, title, C_BLACK);

    rect_t c = R(r.x + 6, r.y + TITLE_H + 2, r.w - 12, r.h - TITLE_H - 8);
    gfx_frame(R(c.x - 1, c.y - 1, c.w + 2, c.h + 2), C_SHADOW);
    gfx_fill(c, C_WHITE);
}

static void content_lines(rect_t r, int y, const char *const *lines, int n)
{
    int lh = gfx_font_height() + 4;
    for (int i = 0; i < n; i++)
        gfx_text(r.x + 20, y + i * lh, lines[i], C_BLACK);
}

static void draw_about(rect_t r)
{
    char l[9][80];
    draw_window_frame(r, "About Ninefold");

    int y = r.y + TITLE_H + 14;
    gfx_pixmap(r.x + 20, y, &logo_pm);
    gfx_text(r.x + 44, y, "Ninefold 0.2 - Milestone 1", C_BLACK);
    gfx_text(r.x + 44, y + 15, "bare-metal AArch64, no Linux underneath", C_SHADOW);
    y += 40;
    gfx_hline(r.x + 16, y - 8, r.w - 32, C_PLAT_DK);

    ksnprintf(l[0], 80, "Computer:   %s", board.model);
    ksnprintf(l[1], 80, "Processor:  %s @ %u MHz", board.cpu_name, board.arm_clock_hz / 1000000);
    ksnprintf(l[2], 80, "Built-in memory: %u MB", board.ram_mb);
    ksnprintf(l[3], 80, "Usable RAM: %lu MB in %d region(s) (%s)", memmap_total_ram() >> 20,
              memmap.nram, memmap.from_dtb ? "device tree" : "mailbox");
    ksnprintf(l[4], 80, "Free: %lu MB   kernel heap: %lu KB   GPU: %u MB",
              (uint64_t)(pmm_free_pages() >> 8), (uint64_t)(heap_bytes_in_use() >> 10),
              board.vc_mem_size >> 20);
    ksnprintf(l[5], 80, "Display:    %ux%u, 32-bit", fb.width, fb.height);
    ksnprintf(l[6], 80, "Firmware:   0x%08x   Board rev 0x%06x", board.fw_revision, board.revision);
    ksnprintf(l[7], 80, "Booted at EL%u, running at EL1", (unsigned)g_boot_el);
    ksnprintf(l[8], 80, "MMU %s, caches %s, framebuffer %s", mmu_enabled() ? "on" : "off",
              mmu_enabled() ? "on" : "off", mmu_attr_name((uintptr_t)fb.pixels));
    const char *const lines[] = { l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7], l[8] };
    content_lines(r, y, lines, 9);

    /* Memory bar: GPU share | used by kernel | free. */
    y += 9 * (gfx_font_height() + 4) + 8;
    int bw = r.w - 40;
    rect_t bar = R(r.x + 20, y, bw, 14);
    uint64_t total = board.ram_mb ? board.ram_mb : 1;
    uint64_t used_mb = (pmm_total_pages() - pmm_free_pages()) >> 8;
    int gpu = (int)((uint64_t)(board.vc_mem_size >> 20) * (uint64_t)bw / total);
    int used = (int)(used_mb * (uint64_t)bw / total);
    gfx_fill(bar, 0x88aa66);
    gfx_fill(R(bar.x, bar.y, MAX(gpu, 2), bar.h), 0xcc6655);
    gfx_fill(R(bar.x + MAX(gpu, 2), bar.y, MAX(used, 2), bar.h), 0x5577cc);
    gfx_frame(bar, C_BLACK);
    gfx_text(r.x + 20, y + 18, "red: GPU   blue: in use   green: free", C_SHADOW);
}

static void draw_help(rect_t r)
{
    static const char *const lines[] = {
        "Input currently comes from the serial console",
        "(USB keyboard/mouse arrive with the xHCI driver).",
        "",
        "  arrow keys, w a s d   move the pointer",
        "  W A S D               move faster",
        "  space / Enter         click",
        "",
        "Serial: GPIO14 = TX (pin 8), GPIO15 = RX (pin 10),",
        "GND (pin 6), 115200 baud 8N1, 3.3 V levels only.",
    };
    draw_window_frame(r, "Ninefold Help");
    content_lines(r, r.y + TITLE_H + 14, lines, ARRAY_SIZE(lines));
}

static void draw_volume(rect_t r)
{
    static const char *const lines[] = {
        "No file system drivers yet.",
        "",
        "Planned: EMMC2 SD driver (milestone 3),",
        "FAT32 (milestone 4), HFS / HFS+ read (milestone 5).",
    };
    draw_window_frame(r, "SD Card");
    content_lines(r, r.y + TITLE_H + 14, lines, ARRAY_SIZE(lines));
}

static void draw_window(void)
{
    switch (win) {
    case WIN_ABOUT:  win_rect = R(screen.w / 2 - 260, 90, 520, 330); draw_about(win_rect); break;
    case WIN_HELP:   win_rect = R(screen.w / 2 - 230, 140, 460, 210); draw_help(win_rect); break;
    case WIN_VOLUME: win_rect = R(120, 120, 420, 140); draw_volume(win_rect); break;
    case WIN_NONE:   break;
    }
}

/* ---- Desktop icons ------------------------------------------------------ */
static rect_t icon_rect(int i)
{
    int x = screen.w - 80;
    int y = MENU_H + 20 + i * 70;
    return R(x, y, 64, 56);
}

static void draw_icon(int i, const struct pixmap *pm, const char *label)
{
    rect_t r = icon_rect(i);
    int cx = r.x + r.w / 2;
    gfx_pixmap(cx - 16, r.y, pm);
    if (icon_sel == i)    /* darken selected icon */
        for (int y = r.y; y < r.y + 32; y++)
            for (int x = cx - 16; x < cx + 16; x++)
                if (gfx_get_pixel(x, y) != gfx_get_pixel(cx - 17, y))
                    gfx_pixel(x, y, (gfx_get_pixel(x, y) >> 1) & 0x7f7f7f);
    int tw = gfx_text_width(label);
    rect_t lr = R(cx - tw / 2 - 2, r.y + 36, tw + 4, gfx_font_height() + 2);
    gfx_fill(lr, icon_sel == i ? C_BLACK : C_WHITE);
    gfx_text(lr.x + 2, lr.y + 1, label, icon_sel == i ? C_WHITE : C_BLACK);
}

static void draw_desktop(void)
{
    gfx_pattern(R(0, MENU_H, screen.w, screen.h - MENU_H), desk_pattern, C_DESK_FG, C_DESK_BG);
    draw_icon(SEL_SD, &sdcard_pm, "SD Card");
    draw_icon(SEL_BIN, &bin_pm, "Bin");
}

static void redraw_all(void)
{
    cursor_hide();
    draw_desktop();
    draw_window();
    draw_menubar();
    cursor_show();
}

/* ---- Actions --------------------------------------------------------- */
static void system_restart(void)
{
    kprintf("Restarting via watchdog...\n");
    const uint32_t PM = 0x100000, RSTC = PM + 0x1c, WDOG = PM + 0x24, PASS = 0x5a000000;
    mmio_write(WDOG, PASS | 10);
    mmio_write(RSTC, PASS | (mmio_read(RSTC) & ~0x30u) | 0x20);
    for (;;)
        __asm__ volatile("wfe");
}

static void system_shutdown(void) __attribute__((noreturn));
static void system_shutdown(void)
{
    cursor_hide();
    gfx_fill(R(0, 0, screen.w, screen.h), C_BLACK);
    const char *msg = "It is now safe to switch off your computer.";
    gfx_text((screen.w - gfx_text_width(msg)) / 2, screen.h / 2, msg, C_PLAT);
    kprintf("%s\n", msg);
    gfx_present();
    for (;;)
        __asm__ volatile("wfe");
}

static void menu_action(int m, int item)
{
    const char *it = menus[m].items[item];
    if (!it || it[0] == '(' || it[0] == '-')
        return;
    kprintf("menu: %s\n", it);
    switch (m) {
    case M_SYSTEM:  win = WIN_ABOUT; redraw_all(); break;
    case M_FILE:    win = WIN_NONE; redraw_all(); break;
    case M_VIEW:    redraw_all(); break;
    case M_SPECIAL:
        if (it[0] == 'M') {
            memtest_run();
            if (win == WIN_ABOUT)
                redraw_all();
            break;
        }
        if (it[0] == 'R')
            system_restart();
        system_shutdown();
        break;
    case M_HELP:    win = WIN_HELP; redraw_all(); break;
    }
}

static void click(int x, int y)
{
    cursor_hide();
    if (open_menu >= 0) {
        int m = open_menu, item = menu_hit(x, y);
        menu_close();
        if (item >= 0) {
            cursor_show();
            menu_action(m, item);
            return;
        }
    } else if (y < MENU_H) {
        for (int i = 0; i < M_COUNT; i++)
            if (x >= menus[i].x && x < menus[i].x + menus[i].w)
                menu_open(i);
    } else if (win != WIN_NONE && rect_contains(close_box(), x, y)) {
        win = WIN_NONE;
        cursor_show();
        redraw_all();
        return;
    } else {
        int hit = SEL_NONE;
        for (int i = 0; i < 2; i++)
            if (rect_contains(icon_rect(i), x, y) && !(win != WIN_NONE && rect_contains(win_rect, x, y)))
                hit = i;
        if (hit != icon_sel) {
            icon_sel = hit;
            if (hit == SEL_SD)
                win = WIN_VOLUME;
            cursor_show();
            redraw_all();
            return;
        }
    }
    cursor_show();
}

static void move_cursor(int dx, int dy)
{
    cursor_hide();
    cur_x = MAX(0, MIN(screen.w - 1, cur_x + dx));
    cur_y = MAX(0, MIN(screen.h - 1, cur_y + dy));
    cursor_show();
}

/* ---- Public ------------------------------------------------------------ */
void desktop_init(uint64_t boot_el)
{
    g_boot_el = boot_el;
    g_boot_us = timer_us();
    cur_x = screen.w / 2;
    cur_y = screen.h / 2 + 60;
    uint64_t t0 = timer_us();
    redraw_all();
    uint64_t t1 = timer_us();
    gfx_present();
    kprintf("desktop: drawn in %lu us, presented in %lu us\n", t1 - t0, timer_us() - t1);
}

void desktop_run(void)
{
    int esc = 0;
    uint64_t last_s = 0;
    kprintf("Desktop ready. Keys: arrows/wasd move, space/Enter click, ? help.\n");
    for (;;) {
        int c = uart_getc_nonblock();
        if (c >= 0) {
            if (esc == 1) { esc = (c == '[') ? 2 : 0; continue; }
            if (esc == 2) {
                esc = 0;
                if (c == 'A') move_cursor(0, -8);
                else if (c == 'B') move_cursor(0, 8);
                else if (c == 'C') move_cursor(8, 0);
                else if (c == 'D') move_cursor(-8, 0);
                continue;
            }
            switch (c) {
            case 27:  esc = 1; break;
            case 'w': move_cursor(0, -8); break;
            case 's': move_cursor(0, 8); break;
            case 'a': move_cursor(-8, 0); break;
            case 'd': move_cursor(8, 0); break;
            case 'W': move_cursor(0, -32); break;
            case 'S': move_cursor(0, 32); break;
            case 'A': move_cursor(-32, 0); break;
            case 'D': move_cursor(32, 0); break;
            case ' ': case '\r': case '\n': click(cur_x, cur_y); break;
            case '!':   /* deliberate BRK: tests the exception path */
                kprintf("Triggering a test exception...\n");
                __asm__ volatile("brk #0x99");
                break;
            case '?':
                kprintf("pointer at %d,%d. arrows/wasd move, WASD fast, space click\n", cur_x, cur_y);
                break;
            }
        }
        uint64_t s = (timer_us() - g_boot_us) / 1000000;
        if (s != last_s) {
            last_s = s;
            bool over = cur_y < MENU_H;
            if (over) cursor_hide();
            draw_clock();
            if (over) cursor_show();
        }
        gfx_present();
    }
}

void desktop_system_error(const char *line1, const char *line2)
{
    cursor_hide();
    rect_t r = R(screen.w / 2 - 250, screen.h / 2 - 70, 500, 130);
    gfx_fill(R(r.x + 3, r.y + r.h, r.w, 3), C_SHADOW);
    gfx_fill(R(r.x + r.w, r.y + 3, 3, r.h), C_SHADOW);
    gfx_fill(r, C_PLAT);
    gfx_frame(r, C_BLACK);
    gfx_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), C_WHITE, C_PLAT_DK);
    gfx_pixmap(r.x + 20, r.y + 20, &alert_pm);
    gfx_text(r.x + 70, r.y + 20, "Sorry, a system error occurred.", C_BLACK);
    gfx_text(r.x + 70, r.y + 42, line1, C_BLACK);
    gfx_text(r.x + 70, r.y + 58, line2, C_BLACK);
    gfx_text(r.x + 70, r.y + 96, "Details were written to the serial console.", C_SHADOW);
    gfx_present();
}
