/*
 * Ninefold desktop shell: the built-in Finder-like application.
 *
 * It is written as a Toolbox application, the way a Mac OS application is:
 * it opens its menus and window templates from resources (the built-in
 * ROM resources made by tools/mkrom.py: 'MBAR' 128, 'MENU' 128-133 and
 * 'WIND' 128+kind), and runs a WaitNextEvent loop. The Window Manager
 * owns the windows (several can be open; they can be dragged, zoomed,
 * collapsed and closed), the Menu Manager owns the menu bar, and the Event
 * Manager turns USB and serial input into events (src/toolbox/eventsrc.c
 * documents the serial "mouse keys").
 *
 * Window contents are still drawn with the shell's own gfx helpers (the
 * QuickDraw Demo window excepted): on an update event each rectangle of
 * the region to redraw becomes the gfx clip rectangle and the content is
 * drawn into it. Moving those helpers onto QuickDraw comes later.
 *
 * Runs as a kernel thread pinned to core 0.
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
#include "events.h"
#include "toolbox/toolbox.h"
#include "toolbox/quickdraw.h"
#include "toolbox/eventmgr.h"
#include "toolbox/eventsrc.h"
#include "toolbox/menus.h"
#include "toolbox/windows.h"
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

static WindowPtr wins[WIN_QD + 1];          /* one window per kind, made on first use */

enum { SEL_NONE = -1, SEL_SD = 0, SEL_BIN = 1 };
static int icon_sel = SEL_NONE;
static int last_click_icon = SEL_NONE;
static uint32_t last_click_when;

/* menu IDs and item numbers (tools/mkrom.py) */
enum { MENU_APPLE = 128, MENU_FILE, MENU_EDIT, MENU_VIEW, MENU_SPECIAL, MENU_HELP };
enum { I_ABOUT = 1, I_DESKSET = 3 };
enum { I_NEW_FOLDER = 1, I_OPEN_VOLUME = 2, I_GET_INFO = 4, I_CLOSE = 6 };
enum { I_CLEAN_UP = 4 };
enum { I_MEMTEST = 2, I_CPU = 3, I_PDEMO = 4, I_QDDEMO = 5, I_RESTART = 7, I_SHUTDOWN = 8 };

/* ---- Menu bar extras ------------------------------------------------------ */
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


static void draw_logo(int x, int y, bool hilited)
{
    (void)hilited;
    gfx_pixmap(x, y, &logo_pm);
}

/* ---- Window contents ------------------------------------------------------ */
void draw_window_frame(rect_t r, const char *title)
{
    (void)title;
    gfx_fill(window_content(r), C_WHITE);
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
    gfx_text(r.x + 44, y, "Ninefold 0.9 - Milestone 6c", C_BLACK);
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
        "Use a USB mouse and keyboard (Pi 4 / Pi 400), or the",
        "serial console: w a s d or arrows move the pointer",
        "(W A S D faster), space clicks, h presses and releases",
        "the button (to drag a window), ` switches to typing.",
        "",
        "Double-click the SD card icon to browse it. Windows can",
        "be dragged, zoomed, collapsed and closed; several can be",
        "open at once. Menus stay open after a click.",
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

static rect_t demo_image_rect(rect_t r)
{
    return R(r.x + 20, r.y + TITLE_H + 12, PDEMO_W, PDEMO_H);
}

static void draw_demo(rect_t r)
{
    char l[96];
    draw_window_frame(r, "Parallel Demo");
    rect_t img = demo_image_rect(r);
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

static void draw_content(int kind, rect_t r)
{
    switch (kind) {
    case WIN_ABOUT:   draw_about(r); break;
    case WIN_HELP:    draw_help(r); break;
    case WIN_VOLUME:  draw_volume(r); break;
    case WIN_FILES:   files_draw(r); break;
    case WIN_TEXT:    viewer_draw_text(r); break;
    case WIN_PICTURE: viewer_draw_picture(r); break;
    case WIN_DESKSET: panel_draw(r); break;
    case WIN_CPU:     draw_cpu(r); break;
    case WIN_DEMO:    draw_demo(r); break;
    default:          draw_window_frame(r, ""); break;
    }
}

/* ---- Windows ---------------------------------------------------------------- */
static int kind_of(WindowPtr w)
{
    for (int k = 1; k <= WIN_QD; k++)
        if (w && wins[k] == w)
            return k;
    return WIN_NONE;
}

/* The rectangle the content functions expect: the content area outset
 * by the old frame widths. */
static rect_t outer_of(WindowPtr w)
{
    Rect c;
    wm_content_rect(w, &c);
    return R(c.left - 6, c.top - TITLE_H - 2, c.right - c.left + 12, c.bottom - c.top + TITLE_H + 8);
}

static void set_title(WindowPtr w, const char *s)
{
    Str255 t;
    c2pstr_copy(t, s);
    SetWTitle(w, t);
}

static const char *title_for(int kind)
{
    switch (kind) {
    case WIN_VOLUME: {
        const char *vn = storage_volume_name();
        return vn ? vn : "SD Card";
    }
    case WIN_FILES:   return files_title();
    case WIN_TEXT:
    case WIN_PICTURE: return viewer_title();
    default:          return NULL;
    }
}

static void update_title(int kind)
{
    const char *t = title_for(kind);
    if (wins[kind] && t)
        set_title(wins[kind], t);
}

/* Redraw a window's whole content at the next update event. */
static void inval_window(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    Rect pr;
    GetPortRect(&pr);
    InvalRect(&pr);
    SetPort(save);
}

static void refresh(int kind)
{
    if (wm_is_visible(wins[kind]))
        inval_window(wins[kind]);
}

static void open_kind(int kind)
{
    if (!wins[kind])
        wins[kind] = GetNewCWindow((int16_t)(128 + kind), 0, kFirstWindowOfClass);
    WindowPtr w = wins[kind];
    if (!w) {
        kprintf("desktop: no 'WIND' %d\n", 128 + kind);
        return;
    }
    update_title(kind);
    if (!wm_is_visible(w))
        ShowWindow(w);
    if (IsWindowCollapsed(w))
        CollapseWindow(w, false);
    SelectWindow(w);
    inval_window(w);
}

static void hide_kind(int kind)
{
    if (wm_is_visible(wins[kind]))
        HideWindow(wins[kind]);
}

/* Windows are hidden, not disposed, so they reopen where they were. */
static void close_window(WindowPtr w)
{
    int kind = kind_of(w);
    if (kind == WIN_TEXT || kind == WIN_PICTURE)
        viewer_close();
    HideWindow(w);
}

/* ---- Update events ------------------------------------------------------------ */
struct upd { int kind; rect_t r; };

static rect_t rect_of(const Rect *g) { return R(g->left, g->top, g->right - g->left, g->bottom - g->top); }

static void update_rect(const Rect *g, void *ctx)
{
    struct upd *u = ctx;
    gfx_set_clip(rect_of(g));
    draw_content(u->kind, u->r);
    gfx_clip_reset();
}

static void do_update(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    BeginUpdate(w);
    int kind = kind_of(w);
    if (kind == WIN_QD && qd_screen_pixmap()) {
        qddemo_draw();                      /* QuickDraw clips to the visRgn itself */
    } else {
        RgnHandle v = NewRgn();
        wm_vis_global(w, v);                /* BeginUpdate limited it to the update region */
        struct upd u = { kind, outer_of(w) };
        qd_rgn_rects(v, update_rect, &u);
        DisposeRgn(v);
    }
    EndUpdate(w);
    SetPort(save);
}

/* ---- Desktop -------------------------------------------------------------------- */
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

static void paint_desk_rect(const Rect *g, void *ctx)
{
    (void)ctx;
    gfx_set_clip(rect_of(g));
    draw_desktop();
    gfx_clip_reset();
}

/* wm_hooks.paint_desk: `rgn` is the visible part of the desktop to paint. */
static void paint_desk(RgnHandle rgn)
{
    qd_rgn_rects(rgn, paint_desk_rect, NULL);
}

static void repaint_desktop(void)
{
    PaintOne(0, GetGrayRgn());
}

static void repaint_icons(void)
{
    RgnHandle r = NewRgn(), t = NewRgn();
    for (int i = 0; i < 2; i++) {
        rect_t ir = icon_rect(i);
        Rect q = { (int16_t)ir.y, (int16_t)(ir.x - 20), (int16_t)(ir.y + ir.h), (int16_t)(ir.x + ir.w + 20) };
        RectRgn(t, &q);
        UnionRgn(r, t, r);
    }
    PaintOne(0, r);
    DisposeRgn(r);
    DisposeRgn(t);
}

/* Everything: after the fonts or the desktop picture changed. */
static void repaint_all(void)
{
    for (int i = MENU_APPLE; i <= MENU_HELP; i++)
        if (GetMenuHandle((int16_t)i))
            CalcMenuSize(GetMenuHandle((int16_t)i));
    DrawMenuBar();
    for (int k = 1; k <= WIN_QD; k++)
        update_title(k);
    PaintBehind(wm_first_window(), GetGrayRgn());
}

/* ---- Parallel demo progress -------------------------------------------------- */
static void demo_begin(void)
{
    open_kind(WIN_DEMO);
    if (demo_phase == DEMO_ONE || demo_phase == DEMO_ALL)
        return;
    if (!demo_buf)
        demo_buf = kmalloc(PDEMO_W * PDEMO_H * 4);
    if (!demo_buf)
        return;
    demo_rows_shown = 0;
    demo_phase = DEMO_ONE;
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
    refresh(WIN_DEMO);
}

struct rows { rect_t img; int from, to; };

static void blit_rows(const Rect *g, void *ctx)
{
    struct rows *r = ctx;
    gfx_set_clip(rect_of(g));
    gfx_blit(r->img.x, r->img.y + r->from, PDEMO_W, r->to - r->from,
             demo_buf + r->from * PDEMO_W, PDEMO_W);
    gfx_clip_reset();
}

/* Show newly finished rows while a pass is running, in whatever part of
 * the window is visible. */
static void demo_progress(void)
{
    WindowPtr w = wins[WIN_DEMO];
    if (!wm_is_visible(w) || !demo_buf || (demo_phase != DEMO_ONE && demo_phase != DEMO_ALL))
        return;
    int done = pdemo_rows_done();
    if (done <= demo_rows_shown)
        return;
    struct rows r = { demo_image_rect(outer_of(w)), demo_rows_shown, done };
    RgnHandle v = NewRgn();
    wm_vis_global(w, v);
    qd_rgn_rects(v, blit_rows, &r);
    DisposeRgn(v);
    demo_rows_shown = done;
}

/* ---- Actions ------------------------------------------------------------------ */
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
        open_kind(WIN_VOLUME);      /* no FAT volume: show the card details */
        return;
    }
    char path[40];
    ksnprintf(path, sizeof path, "/%s", v->name);
    files_open(path);
    open_kind(WIN_FILES);
}

static void adjust_menus(void)
{
    MenuHandle f = GetMenuHandle(MENU_FILE);
    if (!f)
        return;
    if (FrontWindow())
        EnableItem(f, I_CLOSE);
    else
        DisableItem(f, I_CLOSE);
}

static void do_command(int32_t choice)
{
    int id = choice >> 16, item = choice & 0xffff;
    if (!id)
        return;
    kprintf("menu: %d, item %d\n", id, item);
    switch (id) {
    case MENU_APPLE:
        open_kind(item == I_DESKSET ? WIN_DESKSET : WIN_ABOUT);
        break;
    case MENU_FILE:
        if (item == I_NEW_FOLDER) {
            if (!wm_is_visible(wins[WIN_FILES]))
                open_volume();
            if (wm_is_visible(wins[WIN_FILES])) {
                files_new_folder();
                refresh(WIN_FILES);
            }
        } else if (item == I_OPEN_VOLUME) {
            open_volume();
        } else if (item == I_GET_INFO) {
            open_kind(WIN_VOLUME);
        } else if (item == I_CLOSE && FrontWindow()) {
            close_window(FrontWindow());
        }
        break;
    case MENU_VIEW:
        if (item == I_CLEAN_UP)
            repaint_desktop();
        break;
    case MENU_SPECIAL:
        switch (item) {
        case I_MEMTEST:
            memtest_run();
            memtest_run_smp();
            refresh(WIN_ABOUT);
            break;
        case I_CPU:      open_kind(WIN_CPU); break;
        case I_PDEMO:    demo_begin(); break;
        case I_QDDEMO:   open_kind(WIN_QD); break;
        case I_RESTART:  system_restart(); break;
        case I_SHUTDOWN: system_shutdown();
        }
        break;
    case MENU_HELP:
        open_kind(WIN_HELP);
        break;
    }
    HiliteMenu(0);
}

/* ---- Mouse and keyboard ------------------------------------------------------- */
static void open_viewer(int kind)
{
    hide_kind(kind == WIN_TEXT ? WIN_PICTURE : WIN_TEXT);   /* one file is open at a time */
    open_kind(kind);
}

static void content_click(WindowPtr w, Point p)
{
    int kind = kind_of(w);
    rect_t r = outer_of(w);
    switch (kind) {
    case WIN_FILES: {
        int k = files_click(r, p.h, p.v);
        update_title(WIN_FILES);
        refresh(WIN_FILES);
        if (k == WIN_TEXT || k == WIN_PICTURE)
            open_viewer(k);
        break;
    }
    case WIN_TEXT:
        viewer_click_text(r, p.h, p.v);
        refresh(WIN_TEXT);
        break;
    case WIN_PICTURE:
        if (viewer_click_picture(r, p.h, p.v) == WIN_DESKSET) {
            repaint_desktop();
            refresh(WIN_DESKSET);
        }
        refresh(WIN_PICTURE);
        break;
    case WIN_DESKSET:
        if (panel_click(r, p.h, p.v)) {
            repaint_desktop();
            refresh(WIN_DESKSET);
        }
        break;
    }
}

static void desk_click(const EventRecord *e)
{
    int hit = SEL_NONE;
    for (int i = 0; i < 2; i++)
        if (rect_contains(icon_rect(i), e->where.h, e->where.v))
            hit = i;
    bool dbl = hit != SEL_NONE && hit == last_click_icon && e->when - last_click_when <= GetDblTime();
    last_click_icon = dbl ? SEL_NONE : hit;
    last_click_when = e->when;
    if (hit != icon_sel) {
        icon_sel = hit;
        repaint_icons();
    }
    if (dbl && hit == SEL_SD)
        open_volume();
}

static void do_mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        adjust_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect b = { (int16_t)(MENU_H + 4), 4, (int16_t)(screen.h - 4), (int16_t)(screen.w - 4) };
        DragWindow(w, e->where, &b);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            close_window(w);
        break;
    case inZoomIn:
    case inZoomOut:
        if (TrackBox(w, e->where, (int16_t)part)) {
            ZoomWindow(w, (int16_t)part, true);
            inval_window(w);                /* the layout follows the size */
        }
        break;
    case inCollapseBox:
        if (TrackBox(w, e->where, (int16_t)part))
            CollapseWindow(w, !IsWindowCollapsed(w));
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        else
            content_click(w, e->where);
        break;
    case inDesk:
        desk_click(e);
        break;
    }
}

static void do_key(const EventRecord *e)
{
    int c = (int)(e->message & charCodeMask), code = (int)((e->message & keyCodeMask) >> 8);
    if (e->modifiers & cmdKey) {
        adjust_menus();
        do_command(MenuKey((int16_t)c));
        return;
    }
    WindowPtr f = FrontWindow();
    if (kind_of(f) == WIN_TEXT) {           /* page through the text */
        rect_t r = outer_of(f);
        if (code == 0x7d || code == 0x79 || c == ' ')         /* down arrow, page down */
            viewer_click_text(r, r.x, r.y + r.h - 2);
        else if (code == 0x7e || code == 0x74)                /* up arrow, page up */
            viewer_click_text(r, r.x, r.y);
        else
            return;
        refresh(WIN_TEXT);
    }
}

static void do_disk(void)
{
    if (vfs_volume_count()) {
        if (toolbox_open_system())
            uifonts_load();
        appearance_load();
    }
    repaint_all();          /* new fonts, volume name, desktop picture */
}

static void dispatch(const EventRecord *e)
{
    switch (e->what) {
    case mouseDown:   do_mouse_down(e); break;
    case keyDown:
    case autoKey:     do_key(e); break;
    case updateEvt:   do_update((WindowPtr)e->message); break;
    case diskEvt:     do_disk(); break;
    case app1Evt:     demo_finished(e->message); break;
    default:          break;
    }
}

/* QuickDraw drew straight into the back buffer: present that area. */
static void qd_dirty(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    gfx_mark_dirty(R(left, top, right - left, bottom - top));
}

/* ---- Public ------------------------------------------------------------ */
static bool start_toolbox(void)
{
    if (!screen.mac_order || !toolbox_init_quickdraw(screen.w, screen.h, screen.stride * 4)) {
        kprintf("desktop: QuickDraw is not available on this display\n");
        return false;
    }
    qd_dirty_hook = qd_dirty;
    if (!toolbox_open_rom()) {
        kprintf("desktop: the built-in resources are missing\n");
        return false;
    }
    mm_hooks.draw_logo = draw_logo;
    mm_hooks.draw_extras = draw_clock;
    wm_hooks.paint_desk = paint_desk;
    InitWindows();
    InitMenus();
    Handle mbar = GetNewMBar(128);
    if (!mbar) {
        kprintf("desktop: no 'MBAR' 128\n");
        return false;
    }
    SetMenuBar(mbar);
    DrawMenuBar();
    eventsrc_init(screen.w, screen.h);
    return true;
}

void desktop_init(uint64_t boot_el)
{
    g_boot_el = boot_el;
    g_boot_us = timer_us();
    uint64_t t0 = timer_us();
    if (!start_toolbox()) {
        desktop_system_error("The desktop needs QuickDraw and its", "built-in resources to start.");
        return;
    }
    open_kind(WIN_ABOUT);
    EventRecord e;
    while (GetNextEvent(updateMask | activMask, &e))
        dispatch(&e);
    uint64_t t1 = timer_us();
    gfx_present();
    kprintf("desktop: drawn in %lu us, presented in %lu us\n", t1 - t0, timer_us() - t1);
}

void desktop_thread(void *arg)
{
    desktop_init((uint64_t)(uintptr_t)arg);
    if (!wm_first_window())
        for (;;)
            thread_sleep_ms(1000);
    kprintf("Desktop ready (thread on core %d). Mouse, or serial keys: wasd/arrows move, space click, h press/release, ` typing, ? help.\n",
            this_cpu()->id);
    uint64_t last_s = 0;
    for (;;) {
        /* Sleep until an event, the next clock second, or (while the demo
         * runs) the next progress update. */
        uint64_t to_next = 1000000 - (timer_us() - g_boot_us) % 1000000;
        uint32_t sleep = (uint32_t)((to_next * 60 + 999999) / 1000000);
        if (pdemo_running())
            sleep = MIN(sleep, 6u);
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, MAX(sleep, 1u), 0))
            dispatch(&e);
        demo_progress();

        uint64_t s = (timer_us() - g_boot_us) / 1000000;
        if (s != last_s) {
            last_s = s;
            draw_clock();
            refresh(WIN_CPU);
        }
    }
}

void desktop_system_error(const char *line1, const char *line2)
{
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
