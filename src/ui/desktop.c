/*
 * Ninefold desktop shell.
 *
 * A Platinum-style desktop drawn natively in ARM code: menu bar with
 * pull-down menus, a window with title-bar stripes and widgets, volume
 * icons and a pointer. Input comes from a USB mouse and keyboard (Pi 4 /
 * Pi 400) or the serial console.
 *
 * It runs as a kernel thread pinned to core 0 and sleeps on the kernel
 * event queue: EV_KEY_DOWN from the UART interrupt or the USB keyboard,
 * EV_MOUSE_MOVED / EV_MOUSE_DOWN from the USB mouse. Keys:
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
#include "events.h"
#include "toolbox/toolbox.h"
#include "toolbox/quickdraw.h"
#include "ui/uifonts.h"
#include "irq.h"
#include "sched.h"
#include "ui/pdemo.h"
#include "storage.h"
#include "sdhci.h"
#include "ui/wm.h"
#include "vfs.h"

/* ---- State --------------------------------------------------------------- */
static uint64_t g_boot_el;
static uint64_t g_boot_us;

static int  cur_x = 200, cur_y = 200;
static bool cur_visible;
static uint32_t cur_save[CURSOR_W * CURSOR_H];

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
    { NULL,      { "About Ninefold...", "-", "Desktop Settings...", "(Chooser" } },
    { "File",    { "New Folder", "Open Volume", "-", "Get Info", "-", "Close Window" } },
    { "Edit",    { "(Undo", "-", "(Cut", "(Copy", "(Paste", "(Clear", "(Select All" } },
    { "View",    { "(as Icons", "(as List", "-", "Clean Up" } },
    { "Special", { "(Empty Bin...", "Memory Test", "CPU Monitor", "Parallel Demo", "QuickDraw Demo", "-", "Restart", "Shut Down" } },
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

/* Four small per-core load bars left of the clock. */
static void draw_cpu_meter(void)
{
    int x0 = screen.w - 170;
    gfx_fill(R(x0, 2, 4 * 7, MENU_H - 4), C_PLAT);
    for (int i = 0; i < MAX_CPUS; i++) {
        rect_t b = R(x0 + i * 7, 3, 5, MENU_H - 6);
        gfx_frame(b, cpus[i].online ? C_SHADOW : C_DISABLED);
        int h = (int)(cpus[i].load_pct * (uint32_t)(b.h - 2) / 100);
        if (h)
            gfx_fill(R(b.x + 1, b.y + b.h - 1 - h, 3, h), cpus[i].load_pct > 75 ? 0xcc5544 : 0x33aa55);
    }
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
    draw_cpu_meter();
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

void draw_window_frame(rect_t r, const char *title)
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

rect_t window_content(rect_t r)
{
    return R(r.x + 6, r.y + TITLE_H + 2, r.w - 12, r.h - TITLE_H - 8);
}

void draw_button(rect_t r, const char *label, bool def)
{
    if (def)
        gfx_frame(R(r.x - 3, r.y - 3, r.w + 6, r.h + 6), C_BLACK);
    gfx_fill(r, C_PLAT);
    gfx_frame(r, C_BLACK);
    gfx_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), C_WHITE, C_PLAT_DK);
    gfx_text(r.x + (r.w - gfx_text_width(label)) / 2, r.y + (r.h - gfx_font_height()) / 2, label, C_BLACK);
}

void draw_text_clipped(int x, int y, const char *s, int maxw, color_t c)
{
    if (gfx_text_width(s) <= maxw) {
        gfx_text(x, y, s, c);
        return;
    }
    char buf[160];
    int n = 0, dots = gfx_text_width("...");
    while (s[n] && n < (int)sizeof buf - 4) {
        buf[n] = s[n];
        buf[n + 1] = 0;
        if (gfx_text_width(buf) + dots > maxw)
            break;
        n++;
    }
    buf[n] = 0;
    gfx_text(x, y, buf, c);
    gfx_text(x + gfx_text_width(buf), y, "...", c);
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
    gfx_text(r.x + 44, y, "Ninefold 0.8 - Milestone 6b", C_BLACK);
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
        "Use a USB mouse (Pi 4 / Pi 400), or the keyboard:",
        "",
        "  arrow keys, w a s d   move the pointer",
        "  W A S D               move faster",
        "  space / Enter         click",
        "",
        "Click the SD card icon to browse it. Files menu:",
        "New Folder, Get Info. System menu: Desktop Settings.",
        "",
        "Serial: GPIO14 = TX (pin 8), GPIO15 = RX (pin 10),",
        "GND (pin 6), 115200 baud 8N1, 3.3 V levels only.",
    };
    draw_window_frame(r, "Ninefold Help");
    content_lines(r, r.y + TITLE_H + 14, lines, ARRAY_SIZE(lines));
}

static void draw_volume(rect_t r)
{
    char l[100];
    const char *vn = storage_volume_name();
    draw_window_frame(r, vn ? vn : "SD Card");
    int x = r.x + 20, y = r.y + TITLE_H + 14, lh = gfx_font_height() + 5;

    if (storage.state == STORAGE_PROBING) {
        gfx_text(x, y, "Looking for an SD card...", C_BLACK);
        return;
    }
    if (storage.state != STORAGE_READY) {
        ksnprintf(l, sizeof l, storage.state == STORAGE_NO_CARD ? "No SD card found."
                  : "The SD card could not be initialised (error %d).", storage.error);
        gfx_text(x, y, l, C_BLACK);
        gfx_text(x, y + lh, "Details are on the serial console.", C_SHADOW);
        return;
    }

    uint64_t mb = sd_info.blocks >> 11;
    char size[24];
    if (mb >= 1024)
        ksnprintf(size, sizeof size, "%lu.%lu GB", mb / 1024, (mb % 1024) * 10 / 1024);
    else
        ksnprintf(size, sizeof size, "%lu MB", mb);
    ksnprintf(l, sizeof l, "Card:  %s \"%s\"  %s   maker 0x%02x  made %u/%u",
              sd_info.sdhc ? "SDHC/XC" : "SDSC", sd_info.product, size,
              sd_info.manufacturer, sd_info.mfg_month, sd_info.mfg_year);
    gfx_text(x, y, l, C_BLACK); y += lh;
    ksnprintf(l, sizeof l, "Bus:   %s, %d-bit, %u MHz, PIO     read %u KB/s",
              sd_info.controller, sd_info.bus_width, sd_info.clock_hz / 1000000, storage.read_kbps);
    gfx_text(x, y, l, C_BLACK); y += lh;
    ksnprintf(l, sizeof l, "Test:  %s", storage.selftest_msg);
    gfx_text(x, y, l, storage.selftest_ok ? C_BLACK : 0xcc2222); y += lh;
    uint64_t h, m;
    bcache_stats(&h, &m);
    ksnprintf(l, sizeof l, "Cache: %lu hits, %lu misses", h, m);
    gfx_text(x, y, l, C_BLACK); y += lh;
    for (int i = 0; i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        int64_t fb = fat_free_bytes(v->fat);
        ksnprintf(l, sizeof l, "Volume: /%s  FAT32, %lu of %lu MB free, %u-byte clusters, %s",
                  v->name, fb > 0 ? (uint64_t)fb >> 20 : 0, fat_total_bytes(v->fat) >> 20,
                  fat_cluster_bytes(v->fat), v->writable ? "writable" : "read-only");
        gfx_text(x, y, l, C_BLACK); y += lh;
    }
    y += 6;

    gfx_hline(r.x + 16, y - 4, r.w - 32, C_PLAT_DK);
    ksnprintf(l, sizeof l, "Partition map: %s", part_scheme_name(storage.parts.scheme));
    gfx_text(x, y, l, C_BLACK); y += lh;
    gfx_text(x, y, " #  Type                  Format     Size      Name", C_SHADOW); y += lh;
    for (int i = 0; i < storage.parts.n && y < r.y + r.h - 20; i++) {
        struct part_info *p = &storage.parts.p[i];
        uint64_t pm = p->count >> 11;
        ksnprintf(l, sizeof l, "%2d  %-20s  %-9s %5lu MB  %s", i + 1, p->type, fs_kind_name(p->fs),
                  pm, p->label[0] ? p->label : p->name);
        gfx_text(x, y, l, C_BLACK);
        y += lh;
    }
    if (!storage.parts.n)
        gfx_text(x, y, "(no partitions)", C_SHADOW);
}

static void draw_window(void);
static void redraw_all(void);

/* ---- CPU Monitor --------------------------------------------------- */
static const char *const state_names[] = { "-", "ready", "running", "sleeping", "exiting" };

static void draw_cpu(rect_t r)
{
    char l[96];
    draw_window_frame(r, "CPU Monitor");
    int x = r.x + 20, y = r.y + TITLE_H + 14, lh = gfx_font_height() + 5;

    ksnprintf(l, sizeof l, "%d of %d cores online   interrupts: %s   tick: %u Hz",
              cpus_online(), MAX_CPUS, irq_controller_name(), HZ);
    gfx_text(x, y, l, C_BLACK);
    y += lh + 6;

    for (int i = 0; i < MAX_CPUS; i++) {
        struct cpu *c = &cpus[i];
        ksnprintf(l, sizeof l, "Core %d", i);
        gfx_text(x, y + 2, l, c->online ? C_BLACK : C_DISABLED);
        rect_t bar = R(x + 60, y, 200, 15);
        gfx_fill(bar, C_PLAT_LT);
        int w = c->online ? (int)(c->load_pct * 198 / 100) : 0;
        gfx_fill(R(bar.x + 1, bar.y + 1, w, bar.h - 2), c->load_pct > 75 ? 0xcc5544 : 0x5577cc);
        gfx_frame(bar, C_SHADOW);
        if (c->online)
            ksnprintf(l, sizeof l, "%3u%%  %lu IRQs", c->load_pct, c->irqs);
        else
            ksnprintf(l, sizeof l, "offline");
        gfx_text(bar.x + bar.w + 10, y + 2, l, C_BLACK);
        y += lh + 4;
    }

    y += 6;
    gfx_hline(r.x + 16, y - 4, r.w - 32, C_PLAT_DK);
    gfx_text(x, y, "ID  Thread          State     Core  CPU time", C_SHADOW);
    y += lh;
    static struct thread snap[MAX_THREADS];
    int n = thread_snapshot(snap, MAX_THREADS);
    for (int i = 0; i < n && y < r.y + r.h - 24; i++) {
        struct thread *t = &snap[i];
        ksnprintf(l, sizeof l, "%2d  %-14s  %-8s  %4d  %lu.%02lu s", t->id, t->name,
                  state_names[t->state], t->cpu, t->run_ticks / HZ, t->run_ticks % HZ);
        gfx_text(x, y, l, C_BLACK);
        y += lh;
    }
}

/* ---- Parallel demo ------------------------------------------------- */
enum { DEMO_IDLE, DEMO_ONE, DEMO_ALL, DEMO_DONE };
static int demo_phase = DEMO_IDLE;
static uint32_t *demo_buf;
static uint64_t demo_t1, demo_tn;
static int demo_rows_shown;

static rect_t demo_image_rect(void)
{
    return R(win_rect.x + 20, win_rect.y + TITLE_H + 12, PDEMO_W, PDEMO_H);
}

static void draw_demo(rect_t r)
{
    char l[96];
    draw_window_frame(r, "Parallel Demo");
    rect_t img = demo_image_rect();
    gfx_frame(R(img.x - 1, img.y - 1, img.w + 2, img.h + 2), C_SHADOW);
    gfx_fill(img, C_PLAT_LT);
    if (demo_buf)
        gfx_blit(img.x, img.y, PDEMO_W, demo_rows_shown, demo_buf, PDEMO_W);

    int y = img.y + img.h + 10, lh = gfx_font_height() + 4;
    switch (demo_phase) {
    case DEMO_ONE:
        gfx_text(img.x, y, "Pass 1: rendering with 1 thread...", C_BLACK);
        break;
    case DEMO_ALL:
        ksnprintf(l, sizeof l, "Pass 1: 1 thread       %4lu ms", demo_t1 / 1000);
        gfx_text(img.x, y, l, C_BLACK);
        ksnprintf(l, sizeof l, "Pass 2: rendering with %d threads...", cpus_online());
        gfx_text(img.x, y + lh, l, C_BLACK);
        break;
    case DEMO_DONE: {
        ksnprintf(l, sizeof l, "1 thread:  %4lu ms", demo_t1 / 1000);
        gfx_text(img.x, y, l, C_BLACK);
        uint64_t x10 = demo_tn ? demo_t1 * 10 / demo_tn : 0;
        ksnprintf(l, sizeof l, "%d threads: %4lu ms   speed-up %lu.%lux", cpus_online(),
                  demo_tn / 1000, x10 / 10, x10 % 10);
        gfx_text(img.x, y + lh, l, C_BLACK);
        break;
    }
    default:
        break;
    }
}

static void demo_begin(void)
{
    if (demo_phase == DEMO_ONE || demo_phase == DEMO_ALL)
        return;
    if (!demo_buf)
        demo_buf = kmalloc(PDEMO_W * PDEMO_H * 4);
    if (!demo_buf)
        return;
    demo_rows_shown = 0;
    demo_phase = DEMO_ONE;
    win = WIN_DEMO;
    redraw_all();
    pdemo_start(1, demo_buf, DEMO_ONE);
}

static void demo_finished(uint32_t tag)
{
    if (tag == DEMO_ONE) {
        demo_t1 = pdemo_elapsed_us();
        kprintf("demo: 1 thread: %lu ms\n", demo_t1 / 1000);
        demo_rows_shown = 0;
        demo_phase = DEMO_ALL;
        pdemo_start(cpus_online(), demo_buf, DEMO_ALL);
    } else if (tag == DEMO_ALL) {
        demo_tn = pdemo_elapsed_us();
        kprintf("demo: %d threads: %lu ms\n", cpus_online(), demo_tn / 1000);
        demo_phase = DEMO_DONE;
    }
    demo_rows_shown = PDEMO_H;
    if (win == WIN_DEMO) {
        cursor_hide();
        draw_window();
        cursor_show();
    }
}

/* Show newly finished rows while a pass is running. */
static void demo_progress(void)
{
    if (win != WIN_DEMO || !demo_buf || (demo_phase != DEMO_ONE && demo_phase != DEMO_ALL))
        return;
    int done = pdemo_rows_done();
    if (done <= demo_rows_shown)
        return;
    rect_t img = demo_image_rect();
    cursor_hide();
    gfx_blit(img.x, img.y + demo_rows_shown, PDEMO_W, done - demo_rows_shown,
             demo_buf + demo_rows_shown * PDEMO_W, PDEMO_W);
    demo_rows_shown = done;
    cursor_show();
}

static void draw_window(void)
{
    switch (win) {
    case WIN_ABOUT:  win_rect = R(screen.w / 2 - 260, 90, 520, 330); draw_about(win_rect); break;
    case WIN_HELP:   win_rect = R(screen.w / 2 - 230, 140, 460, 270); draw_help(win_rect); break;
    case WIN_VOLUME: win_rect = R(60, 100, 640, 350); draw_volume(win_rect); break;
    case WIN_FILES:  win_rect = R(40, 64, 640, 440); files_draw(win_rect); break;
    case WIN_TEXT:   win_rect = R(70, 50, 640, 500); viewer_draw_text(win_rect); break;
    case WIN_PICTURE: win_rect = R(60, 50, 660, 500); viewer_draw_picture(win_rect); break;
    case WIN_DESKSET: win_rect = R(screen.w / 2 - 290, 120, 580, 300); panel_draw(win_rect); break;
    case WIN_CPU:    win_rect = R(screen.w / 2 - 270, 80, 540, 420); draw_cpu(win_rect); break;
    case WIN_DEMO:   win_rect = R(screen.w / 2 - 220, 60, 440, 380); draw_demo(win_rect); break;
    case WIN_QD:     win_rect = R(screen.w / 2 - 306, 56, 612, 384); qddemo_draw(win_rect); break;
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
    appearance_draw(R(0, MENU_H, screen.w, screen.h - MENU_H));
    const char *vn = storage_volume_name();
    draw_icon(SEL_SD, &sdcard_pm, vn ? vn : (storage.state == STORAGE_PROBING ? "SD Card" : "No Card"));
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

static void open_volume(void)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v) {
        win = WIN_VOLUME;           /* no FAT volume: show the card details */
        return;
    }
    char path[40];
    ksnprintf(path, sizeof path, "/%s", v->name);
    files_open(path);
    win = WIN_FILES;
}

static void close_window(void)
{
    if (win == WIN_TEXT || win == WIN_PICTURE) {
        viewer_close();
        win = WIN_FILES;            /* back to the folder it came from */
    } else {
        win = WIN_NONE;
    }
}

static void menu_action(int m, int item)
{
    const char *it = menus[m].items[item];
    if (!it || it[0] == '(' || it[0] == '-')
        return;
    kprintf("menu: %s\n", it);
    switch (m) {
    case M_SYSTEM:
        win = it[0] == 'D' ? WIN_DESKSET : WIN_ABOUT;
        redraw_all();
        break;
    case M_FILE:
        if (it[0] == 'N') {                 /* New Folder */
            if (win != WIN_FILES)
                open_volume();
            if (win == WIN_FILES)
                files_new_folder();
        } else if (it[0] == 'O') {
            open_volume();
        } else if (it[0] == 'G') {
            win = WIN_VOLUME;
        } else {
            close_window();
        }
        redraw_all();
        break;
    case M_VIEW:    redraw_all(); break;
    case M_SPECIAL:
        if (it[0] == 'M') {
            memtest_run();
            memtest_run_smp();
            if (win == WIN_ABOUT)
                redraw_all();
            break;
        }
        if (it[0] == 'C') {
            win = WIN_CPU;
            redraw_all();
            break;
        }
        if (it[0] == 'P') {
            demo_begin();
            break;
        }
        if (it[0] == 'Q') {
            win = WIN_QD;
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
        close_window();
        cursor_show();
        redraw_all();
        return;
    } else if (win != WIN_NONE && rect_contains(win_rect, x, y)) {
        bool redraw = true;
        switch (win) {
        case WIN_FILES:   win = files_click(win_rect, x, y); break;
        case WIN_TEXT:    win = viewer_click_text(win_rect, x, y); break;
        case WIN_PICTURE: win = viewer_click_picture(win_rect, x, y); break;
        case WIN_DESKSET: redraw = panel_click(win_rect, x, y); break;
        default:          redraw = false; break;
        }
        cursor_show();
        if (redraw)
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
                open_volume();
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

/* QuickDraw drew straight into the back buffer: present that area. */
static void qd_dirty(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    gfx_mark_dirty(R(left, top, right - left, bottom - top));
}

/* ---- Public ------------------------------------------------------------ */
void desktop_init(uint64_t boot_el)
{
    g_boot_el = boot_el;
    g_boot_us = timer_us();
    cur_x = screen.w / 2;
    cur_y = screen.h / 2 + 60;
    if (screen.mac_order && !toolbox_init_quickdraw(screen.w, screen.h, screen.stride * 4))
        kprintf("desktop: QuickDraw is not available\n");
    qd_dirty_hook = qd_dirty;
    uint64_t t0 = timer_us();
    redraw_all();
    uint64_t t1 = timer_us();
    gfx_present();
    kprintf("desktop: drawn in %lu us, presented in %lu us\n", t1 - t0, timer_us() - t1);
}

/* Mouse motion with simple acceleration: slow movements stay precise,
 * fast ones cover the 1024-pixel screen without lifting the mouse. */
static void handle_mouse_moved(uint32_t m)
{
    int dx = (int16_t)(m & 0xffff), dy = (int16_t)(m >> 16);
    int speed = ABS(dx) + ABS(dy);
    int k = speed > 24 ? 3 : speed > 8 ? 2 : 1;
    move_cursor(dx * k, dy * k);
}

static void handle_key(uint32_t msg)
{
    static int esc;
    int c = (int)(msg & 0xff);
    bool usb = (msg >> 8) & 0xff;           /* USB keys carry their HID usage */
    switch (c) {                            /* USB arrow keys (Mac key codes) */
    case KEY_UP:    move_cursor(0, -8); return;
    case KEY_DOWN:  move_cursor(0, 8);  return;
    case KEY_LEFT:  move_cursor(-8, 0); return;
    case KEY_RIGHT: move_cursor(8, 0);  return;
    }
    {
        {
            if (usb && c == 27)                 /* a real Esc key, not a VT100 sequence */
                return;
            if (esc == 1) { esc = (c == '[') ? 2 : 0; return; }
            if (esc == 2) {
                esc = 0;
                if (c == 'A') move_cursor(0, -8);
                else if (c == 'B') move_cursor(0, 8);
                else if (c == 'C') move_cursor(8, 0);
                else if (c == 'D') move_cursor(-8, 0);
                return;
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
    }
}

void desktop_thread(void *arg)
{
    desktop_init((uint64_t)(uintptr_t)arg);
    kprintf("Desktop ready (thread on core %d). Mouse, or keys: arrows/wasd move, space/Enter click, ? help.\n",
            this_cpu()->id);
    uint64_t last_s = 0;
    for (;;) {
        /* Sleep until an event, the next clock second, or (while the demo
         * runs) the next progress update. */
        uint64_t now = timer_us();
        uint64_t next_s = g_boot_us + ((now - g_boot_us) / 1000000 + 1) * 1000000;
        uint64_t deadline = pdemo_running() ? MIN(next_s, now + 100000) : next_s;
        struct event e;
        while (event_wait(&e, deadline)) {
            if (e.what == EV_KEY_DOWN)
                handle_key(e.message);
            else if (e.what == EV_MOUSE_MOVED)
                handle_mouse_moved(e.message);
            else if (e.what == EV_MOUSE_DOWN && e.message == 1)
                click(cur_x, cur_y);
            else if (e.what == EV_APP)
                demo_finished(e.message);
            else if (e.what == EV_DISK) {
                if (vfs_volume_count()) {
                    if (toolbox_open_system())
                        uifonts_load();
                    appearance_load();
                }
                redraw_all();      /* new volume name on the icon, desktop picture */
            }
            deadline = timer_us();     /* drain the queue, then update */
        }
        demo_progress();

        uint64_t s = (timer_us() - g_boot_us) / 1000000;
        if (s != last_s) {
            last_s = s;
            bool over = cur_y < MENU_H;
            if (over) cursor_hide();
            draw_clock();
            if (over) cursor_show();
            if (win == WIN_CPU) {
                cursor_hide();
                draw_window();
                cursor_show();
            }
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
