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
 * Window contents are drawn with QuickDraw through each window's port
 * (src/ui/uidraw.c is a thin kit over it), in local coordinates, so
 * QuickDraw clips them to whatever part of the window needs drawing; the
 * Control Manager then draws the window's controls. Only the desktop
 * (pattern, picture, icons) and the menu bar clock still use the screen
 * renderer directly. The Files and Text windows have scroll bars ('CNTL' 128), Desktop
 * Settings has radio buttons; New Folder is a dialog ('DLOG' 128),
 * Restart and Shut Down ask first with a caution alert ('ALRT' 128, 129)
 * and errors are shown with a stop alert ('ALRT' 130).
 *
 * Runs as a kernel thread pinned to core 0.
 */
#include "trophies.h"
#include "gamepad.h"
#include "update.h"
#include "version.h"
#include "ui/zoom.h"
#include "ui/menulayer.h"
#include "ui/shadows.h"
#include "ui/bootscreen.h"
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
#include "hidreport.h"
#include "toolbox/tabkeys.h"
#include "report.h"
#include "toolbox/desktopdb.h"
#include "package.h"
#include "toolbox/toolbox.h"
#include "toolbox/quickdraw.h"
#include "toolbox/eventmgr.h"
#include "toolbox/eventsrc.h"
#include "toolbox/menus.h"
#include "toolbox/windows.h"
#include "toolbox/controls.h"
#include "toolbox/dialogs.h"
#include "ui/uifonts.h"
#include "irq.h"
#include "sched.h"
#include "ui/pdemo.h"
#include "storage.h"
#include "settings.h"
#include "sdhci.h"
#include "ui/padpanel.h"
#include "ui/wm.h"
#include "ui/bigicon.h"
#include "anything.h"
#include "toolbox/scrap.h"
#include "ui/uidraw.h"
#include "vfs.h"
#include "settings.h"
#include "toolbox/process.h"
#include "toolbox/indigomenu.h"
#include "toolbox/utils.h"
#include "toolbox/sound.h"
#include "ui/balloon.h"
#include "ui/saver.h"
#include "ui/welcome.h"
#include "ui/screenshot.h"
#include "ui/pet.h"
#include "ui/eyes.h"
#include "ui/widget.h"
#include "ui/cards.h"
#include "ui/christmas.h"
#include "toolbox/speak.h"
#include "toolbox/nfsys.h"
#include "ui/ctlstrip.h"
#include "nethost.h"
#include "bthost.h"
#include "net.h"
#include "toolbox/kchr.h"
#include "clock.h"
#include "timezone.h"
#include "mac68k/mac68k.h"
#include "ui/iconpos.h"
#include "ui/drawers.h"
#include "ui/living.h"
#include "ui/weather.h"
#include "share.h"

/* ---- State --------------------------------------------------------------- */
static uint64_t g_boot_el;
static uint64_t g_boot_us;

static WindowPtr wins[WIN_LAST + 1];          /* one window per kind, made on first use */
static ControlHandle sbar[WIN_LAST + 1];      /* vertical scroll bars: Files, Text */
static ControlHandle radios[PANEL_MODES];             /* Desktop Settings: picture mode */

/* Desktop icons: the card, the Bin (at the bottom), and each other
 * volume (an HFS partition or a mounted disk image) below the card:
 * volume i (from 1) is icon SEL_VOL + i - 1. */
#define DESK_H (icon_side() > 32 ? 66 : 56)      /* an icon and its name */
#define DESK_STEP (icon_side() > 32 ? 82 : 70)   /* and the room to the next */
enum { SEL_NONE = -1, SEL_SD = 0, SEL_BIN = 1, SEL_WEB = 2, SEL_VOL = 3 };
#define MAX_DESK_VOLS 8
static int icon_sel = SEL_NONE;                 /* the one clicked last */
static int last_click_icon = SEL_NONE;
static uint32_t last_click_when;

/* menu IDs and item numbers (tools/mkrom.py) */
/* The last click was on the desktop, not in a window: Clean Up means the
 * desktop then, even with a window open (1.0). */
static bool desk_clicked;

enum { MENU_INDIGO = 128, MENU_FILE, MENU_EDIT, MENU_VIEW, MENU_SPECIAL, MENU_HELP };
enum { I_BALLOONS = 1, I_TOUR = 4 };                     /* Help menu */
enum { MENU_WIDGETS = 249 };                              /* beside Special > Widgets (2.2) */
enum { MENU_LABEL = 134, I_LABEL_NONE = 1, I_LABEL_FIRST = 3 };   /* Label (0.72): item - 2 = colour */
enum { I_NEW_FOLDER = 1, I_OPEN = 2, I_OPEN_VOLUME = 3, I_GET_INFO = 5, I_DUPLICATE = 6, I_MAKE_ALIAS = 7,
       I_FIND = 9, I_FIND_AGAIN = 10, I_MOVE_TO_BIN = 12, I_PUT_AWAY = 13, I_CLOSE = 15 };
enum { I_AS_ICONS = 1, I_AS_LIST = 2, I_BY_NAME = 4, I_BY_KIND = 7, I_CLEAN_UP = 9, I_PEEK = 10 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_SELECT_ALL = 7 };
enum { I_EMPTY_BIN = 1, I_EJECT = 2, I_PET = 4, I_FISH = 5, I_TALK = 6, I_EYES = 7, I_XMAS = 8, I_CLOCK = 9,
       I_LOCK = 11, I_LOGOUT = 12, I_SLEEP = 13, I_RESTART = 14, I_SHUTDOWN = 15,
       I_CPU = 17, I_MEMTEST = 18, I_PDEMO = 19, I_QDDEMO = 20 };       /* only with Option held (special_extras) */
/* dialogs and alerts (tools/mkrom.py: FINDER_ID, in the system's range of IDs) */
enum { ALRT_RESTART = FINDER_ID, ALRT_SHUTDOWN = FINDER_ID + 1, ALRT_ERROR = FINDER_ID + 2, ALRT_NOTIFY = FINDER_ID + 5, ALRT_SHORT = FINDER_ID + 6, ALRT_CRASHED = FINDER_ID + 7,
       DLOG_NEW_FOLDER = FINDER_ID, DLOG_FIND = FINDER_ID + 1, DLOG_WEATHER = FINDER_ID + 2, DLOG_RATE = FINDER_ID + 3 };
enum { SD_SHUT_DOWN = 1, SD_CANCEL = 2, SD_RESTART = 4, SD_SLEEP = 5 };       /* the Shut Down alert's buttons */
enum { NF_CREATE = 1, NF_CANCEL = 2, NF_NAME = 4 };

/* ---- Menu bar extras ------------------------------------------------------ */
/* The time as the menu bar shows it: "Wed 2:05 PM" or "Wed 14:05". */
void clock_text(uint32_t secs, char *buf, size_t n, bool weekday)
{
    static const char days[] = "SunMonTueWedThuFriSat";
    DateTimeRec d;
    SecondsToDate(secs, &d);
    char day[5] = "";
    if (weekday) {
        memcpy(day, days + (d.dayOfWeek - 1) * 3, 3);
        day[3] = ' ';
        day[4] = 0;
    }
    if (clock_24h())
        ksnprintf(buf, n, "%s%d:%02d", day, d.hour, d.minute);
    else
        ksnprintf(buf, n, "%s%d:%02d %s", day, (d.hour + 11) % 12 + 1, d.minute, d.hour < 12 ? "AM" : "PM");
}

static void draw_clock(void)
{
    char buf[32] = "";
    if (mm_bar_hidden())
        return;
    eyes_draw();
    if (clock_in_menubar())
        clock_text(clock_now(), buf, sizeof buf, true);
    int w = gfx_text_width(buf);
    appearance_bar(screen.w - 130, 130 - 12);
    gfx_text(screen.w - 12 - w, 4, buf, BAR_INK);
}


/* The Ninefold icon, 16 pixels in the 20-pixel bar, blended by its alpha
 * onto the title's grey or, while the menu is down, its highlight. */
static void draw_logo(int x, int y, bool hilited);

/* The Application menu's title: the front application's icon at half
 * size (each pixel the average of the opaque ones of its four), or, for
 * the Finder, the system's. */
static bool nm_flash;                       /* showing a notification's icon this second */

static bool draw_dialog_icon(int16_t id, const Rect *r)       /* a program's own icon in its About box */
{
    struct icon32 *ic = id >= 128 ? kmalloc(sizeof *ic) : NULL;
    bool ok = ic && icon_get_family(id, true, ic);
    if (ok)
        qd_blit_native(ic->px, 32, 32, 32, r->left, r->top, true);
    kfree(ic);
    return ok;
}
static void draw_app_icon(int x, int y, bool hilited)
{
    const uint8_t *sicn = proc_nm_icon();
    if (sicn && nm_flash) {                 /* a notification's small icon, by turns */
        for (int sy = 0; sy < 16; sy++)
            for (int sx = 0; sx < 16; sx++)
                if (sicn[sy * 2 + sx / 8] & (0x80 >> (sx % 8)))
                    gfx_pixel(x + sx, y + sy, BAR_INK);
        return;
    }
    const struct icon32 *ic = proc_icon(proc_front());
    if (!ic) {
        draw_logo(x + 1, y + 2, hilited);
        return;
    }
    uint32_t px[16 * 16];
    icon_little(ic, px, false);
    for (int sy = 0; sy < 16; sy++)
        for (int sx = 0; sx < 16; sx++) {
            uint32_t c = px[sy * 16 + sx];
            if (c != ICON_CLEAR)
                gfx_pixel(x + sx, y + sy, icon_over(c, c >> 24 ? gfx_get_pixel(x + sx, y + sy) : 0));
        }
}

static void draw_logo(int x, int y, bool hilited)
{
    (void)hilited;
    x -= 1;
    y -= 2;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            uint32_t p = brand_icon16[j * 16 + i], a = p >> 24;
            if (!a)
                continue;
            uint32_t b = a == 255 ? 0 : gfx_get_pixel(x + i, y + j), c = 0;
            for (int s = 0; s < 24; s += 8)
                c |= ((((p >> s) & 0xff) * a + ((b >> s) & 0xff) * (255 - a)) / 255) << s;
            gfx_pixel(x + i, y + j, c);
        }
}

/* ---- Window contents ------------------------------------------------------ */
void draw_window_frame(rect_t r, const char *title)
{
    (void)title;
    ui_fill(window_content(r), C_WHITE);
}

void draw_panel_frame(rect_t r, const char *title)
{
    (void)title;
    ui_fill(window_content(r), C_PLAT);
}

rect_t window_content(rect_t r)
{
    return R(r.x + 6, r.y + TITLE_H + 2, r.w - 12, r.h - TITLE_H - 8);
}

/* "1,024 MB", "903 MB", "1.3 MB", "640 K" */
static void fmt_mem(char *out, int cap, uint64_t bytes)
{
    uint64_t kb = bytes >> 10, mb = bytes >> 20;
    if (kb < 1024)
        ksnprintf(out, cap, "%u K", (unsigned)kb);
    else if (mb < 10)
        ksnprintf(out, cap, "%u.%u MB", (unsigned)mb, (unsigned)((bytes - (mb << 20)) * 10 >> 20));
    else if (mb >= 1000)
        ksnprintf(out, cap, "%u,%03u MB", (unsigned)(mb / 1000), (unsigned)(mb % 1000));
    else
        ksnprintf(out, cap, "%u MB", (unsigned)mb);
}

/* A 16x16 icon at x, y over white: 0xTTRRGGBB pixels (icon_half's) */
static void about_icon16(int x, int y, const uint32_t *px) { ui_blit_keyed(x, y, 16, 16, px, 16); }

/* A disk's size, as its maker counts: thousands of thousands. */
static void size_text(char *out, int cap, uint64_t bytes)
{
    unsigned tenths = (unsigned)(bytes / 100000000);
    if (tenths >= 10)
        ksnprintf(out, cap, "%u.%u GB", tenths / 10, tenths % 10);
    else
        ksnprintf(out, cap, "%u MB", (unsigned)(bytes / 1000000));
}

/* A colour, `by` lighter. */
static color_t shade(color_t c, int by)
{
    int r = MIN((int)(c >> 16 & 255) + by, 255), g = MIN((int)(c >> 8 & 255) + by, 255), b = MIN((int)(c & 255) + by, 255);
    return (color_t)(r << 16 | g << 8 | b);
}

/* One program's row: its icon, name, the memory it was given and a bar
 * with the part in use filled, as About This Computer shows them. */
/* the brand icon's 0xAARRGGBB (alpha) as icon pixels (0xTT: transparency) */
static const uint32_t *brand16_as_icon(void)
{
    static uint32_t px[16 * 16];
    for (int i = 0; i < 16 * 16; i++)
        px[i] = (255 - (brand_icon16[i] >> 24)) << 24 | (brand_icon16[i] & 0xffffff);
    return px;
}

static void meter(rect_t bar, uint64_t used, uint64_t given, color_t c)
{
    int fill = given ? (int)((uint64_t)(bar.w - 2) * MIN(used, given) / given) : 0;
    if (ui_gel_meter(bar, given && used ? MAX(fill, 1) : 0, c == C_FILL && ROUNDED ? GEL : c))
        return;
    ui_fill(bar, C_PLAT_LT);
    ui_fill(R(bar.x + 1, bar.y + 1, MAX(fill, 1), bar.h - 2), c);
    ui_hline(bar.x + 1, bar.y + 1, MAX(fill, 1), shade(c, 60));
    ui_frame(bar, C_SHADOW);
}

static void about_row(rect_t c, int y, const uint32_t *icon16, const char *name, uint64_t given, uint64_t used)
{
    char sz[24];
    if (icon16)
        about_icon16(c.x + 8, y + 1, icon16);
    ui_text_clipped(c.x + 32, y + 2, name, 180, C_BLACK);
    fmt_mem(sz, sizeof sz, given);
    ui_text(c.x + 280 - ui_text_width(sz), y + 2, sz, C_BLACK);
    meter(R(c.x + 296, y + 4, c.w - 308, 10), used, given, C_FILL);
}

/* About This Computer (1.0): who made Ninefold and its version, what the
 * computer is, where its memory goes, and each program with the memory it
 * was given and how much of that is in use. Ninefold's own drawing and
 * artwork. */
/* Nine clicks on the 9: who made it, rolling up a night sky. */
static uint64_t credits_from;           /* 0: not showing */
static void draw_credits(rect_t c)
{
    static const char *const lines[] = {
        "*Ninefold", "a small computer's big day out", "", "*Dreamed up by", "somebody with a Raspberry Pi 400",
        "and a soft spot for platinum windows", "", "*Typed by", "Claude, who has no hands", "", "*Starring",
        "Edwin the cat", "Two eyes in the menu bar", "A parrot with opinions", "Several hundred Waddlers", "",
        "*Stunts", "One windowful of 68000 instructions", "at a time", "", "*Letters by",
        "the makers of the open fonts", "it borrows, with thanks", "", "*Catering", "The Bin", "",
        "No sheep were shaved", "in the making of this system.", "", "", "*Thank you for clicking nine times.", "", "9", NULL,
    };
    int t = (int)((timer_us() - credits_from) / 1000), fh = ui_font_height() + 5, n = 0;
    for (int y = 0; y < c.h; y += 4)
        ui_fill(R(c.x, c.y + y, c.w, MIN(4, c.h - y)), (color_t)((8 + y * 30 / c.h) << 16 | (6 + y * 12 / c.h) << 8 | (34 + y * 60 / c.h)));
    uint32_t h = 12345;
    for (int i = 0; i < 90; i++) {
        h = h * 1103515245u + 12345u;
        int x = (int)(h >> 16) % c.w, y = (int)(((h >> 8) % (uint32_t)c.h + (uint32_t)(t / (90 + i % 3 * 60))) % (uint32_t)c.h);
        int v = 110 + ((t / 8 + i * 37) & 127);
        ui_fill(R(c.x + x, c.y + c.h - 1 - y, 1 + (i % 11 == 0), 1), (color_t)(v << 16 | v << 8 | 0xff));
    }
    while (lines[n])
        n++;
    int up = t / 28;
    if (up > c.h + n * fh) {                            /* and round again */
        credits_from = timer_us();
        up = 0;
    }
    for (int i = 0; i < n; i++) {
        int y = c.y + c.h - up + i * fh;
        const char *l = lines[i];
        if (!*l || y < c.y + 2 || y + fh > c.y + c.h)
            continue;
        bool head = *l == '*';
        l += head;
        int edge = MIN(y - c.y, c.y + c.h - fh - y), v = MIN(60 + edge * 6, 255);      /* it fades at the ends */
        ui_text(c.x + (c.w - ui_text_width(l)) / 2, y, l, head ? (color_t)(v << 16 | (v * 200 / 255) << 8 | v * 90 / 255) : (color_t)(v << 16 | v << 8 | v));
    }
}
static void about_click(rect_t r, int x, int y)
{
    static int clicks;
    static uint64_t last;
    rect_t c = window_content(r);
    int lw, lh;
    bootscreen_about_logo_size(&lw, &lh);
    if (credits_from) {
        credits_from = 0;
        clicks = 0;
    } else if (rect_contains(R(c.x + 16, c.y + 10, lw, lh + 10), x, y)) {
        clicks = timer_us() - last < 1500000 ? clicks + 1 : 1;
        last = timer_us();
        if (clicks < 9)
            return;
        credits_from = timer_us();
        snd_ui(SND_UI_REMIND);
    }
}

static void draw_about(rect_t r)
{
    char v[96];
    draw_window_frame(r, "About This Computer");
    rect_t c = window_content(r);
    if (credits_from) {
        draw_credits(c);
        return;
    }
    int lw, lh, fh = ui_font_height() + 4;
    bootscreen_about_logo_size(&lw, &lh);
    /* the top: the logo, and what it is */
    int top = MAX(lh + 20, 14 + 6 * fh + 14);
    ui_fill(R(c.x, c.y, c.w, top), C_WHITE);
    ui_fill(R(c.x, c.y + top, c.w, c.h - top), C_PLAT);
    ui_hline(c.x, c.y + top, c.w, C_SHADOW);
    bootscreen_about_logo(c.x + 16, c.y + (top - lh) / 2, C_WHITE);
    int x = c.x + lw + 40, vx = x + 92, y = c.y + 14;
    int vw = ui_text_font(x, y, "Version " NINEFOLD_VERSION, C_BLACK, 0, 1);
    ksnprintf(v, sizeof v, "for the %s", board.model);
    ui_text_clipped(x + vw + 8, y, v, c.x + c.w - x - vw - 16, C_SHADOW);
    y += fh + 6;
    struct { const char *label; char val[72]; } facts[5] = { { "Processor", "" }, { "Memory", "" }, { "Display", "" }, { "Start-up disk", "" }, { "Running for", "" } };
    NFSystemStats st;
    NFGetSystemStats(&st);
    ksnprintf(facts[0].val, 72, "%d x %s, %u MHz", cpus_online(), board.cpu_name, board.arm_clock_hz / 1000000);
    char m[24];
    fmt_mem(m, sizeof m, (uint64_t)board.ram_mb << 20);
    ksnprintf(facts[1].val, 72, "%s", m);
    ksnprintf(facts[2].val, 72, "%u x %u, millions of colours", fb.width, fb.height);
    struct vfs_volume *disk = vfs_volume_count() ? vfs_volume(0) : NULL;
    int64_t left = disk ? vfs_free_bytes(disk) : -1;
    if (left >= 0) {
        uint64_t all = vfs_total_bytes(disk);
        char f[24];
        size_text(f, sizeof f, (uint64_t)left);
        size_text(m, sizeof m, all);
        ksnprintf(facts[3].val, 72, "%s, %s free of %s", disk->name, f, m);
    } else {
        ksnprintf(facts[3].val, 72, "%s", disk ? disk->name : "none");
    }
    unsigned mins = st.seconds / 60, hours = mins / 60, days = hours / 24;
    if (days)
        ksnprintf(facts[4].val, 72, "%u day%s, %u h %u min", days, days == 1 ? "" : "s", hours % 24, mins % 60);
    else if (hours)
        ksnprintf(facts[4].val, 72, "%u h %u min", hours, mins % 60);
    else
        ksnprintf(facts[4].val, 72, mins ? "%u minute%s" : "less than a minute", mins, mins == 1 ? "" : "s");
    for (unsigned i = 0; i < ARRAY_SIZE(facts); i++, y += fh) {
        ui_text(x, y, facts[i].label, C_SHADOW);
        ui_text_clipped(vx, y, facts[i].val, c.x + c.w - vx - 8, C_BLACK);
    }

    /* where the memory goes */
    uint64_t given_all = 0, whole = (uint64_t)board.ram_mb << 20, spare = (uint64_t)pmm_free_pages() << 12;
    for (int p = 1; p < MAX_PROCESSES; p++) {
        uint32_t g, u;
        if (proc_memory(p, &g, &u))
            given_all += g;
    }
    uint64_t sys = whole > spare + given_all ? whole - spare - given_all : 0;
    rect_t box = R(c.x + 12, c.y + top + 10, c.w - 24, 62);
    ui_group(box, "Memory");
    rect_t bar = R(box.x + 12, box.y + 18, box.w - 24, 14);
    static const color_t part[3] = { 0x6a3fa0, 0xe08a2c, 0xffffff };
    const char *const names[3] = { "Ninefold", "Programs", "Free" };
    uint64_t sizes[3] = { sys, given_all, spare };
    int at = 0, lx = bar.x;
    ui_fill(bar, C_WHITE);
    for (int i = 0; i < 3; i++) {
        int w = i == 2 ? bar.w - at : whole ? (int)(sizes[i] * (uint64_t)bar.w / whole) : 0;
        if (sizes[i] && !w)
            w = 1;
        ui_fill(R(bar.x + at, bar.y, w, bar.h), part[i]);
        ui_fill(R(bar.x + at, bar.y, w, 5), shade(part[i], 36));
        if (ROUNDED && i < 2 && w > 2)
            theme_box(bar.x + at, bar.y, bar.x + at + w, bar.y + bar.h, 0, theme_flatshade(part[i]), theme_mix(part[i], 0x000000, 90), GLASS, false);
        at += w;
        ui_fill(R(lx, box.y + 41, 10, 10), part[i]);
        ui_frame(R(lx, box.y + 41, 10, 10), C_SHADOW);
        fmt_mem(m, sizeof m, sizes[i]);
        ksnprintf(v, sizeof v, "%s  %s", names[i], m);
        ui_text(lx + 16, box.y + 39, v, C_BLACK);
        lx += box.w / 3;
    }
    ui_frame(bar, ROUNDED ? GEL_LINE : C_BLACK);

    /* the programs: Ninefold itself, then each application */
    int mw, mh;
    bootscreen_maker_size(&mw, &mh);
    int foot = c.y + c.h - mh - 12, row_h = 20;
    rect_t list = R(c.x + 12, box.y + box.h + 12, c.w - 24, foot - box.y - box.h - 22);
    ui_well(list, true, false);
    int ry = list.y + 5, bottom = list.y + list.h - 2;
    about_row(list, ry, brand16_as_icon(), "Ninefold", sys, sys);
    ry += row_h;
    int hidden = 0;
    for (int p = 1; p < MAX_PROCESSES; p++) {
        uint32_t g, u;
        if (!proc_memory(p, &g, &u))
            continue;
        if (ry + row_h > bottom) {
            hidden++;
            continue;
        }
        uint32_t px[16 * 16];
        const struct icon32 *ic = proc_icon(p);
        static struct icon32 generic;
        if (!ic && icon_get_family(kGenericApplicationIconResource, false, &generic))
            ic = &generic;
        if (ic)
            icon_little(ic, px, false);
        about_row(list, ry, ic ? px : NULL, proc_name(p) ? proc_name(p) : "?", g, u);
        ry += row_h;
    }
    if (hidden) {
        ksnprintf(v, sizeof v, "and %d more", hidden);
        ui_text(list.x + list.w - ui_text_width(v) - 12, list.y + list.h + 1, v, C_SHADOW);
    }

    /* the foot: the maker */
    bootscreen_maker(c.x + 12, foot + 4, C_PLAT);
    static const char owner[] = "\xc2\xa9 Indigo Computers 2026";
    static const char creator[] = "Created and directed by Justin Lawes";
    ui_text(c.x + c.w - 14 - ui_text_width(creator), foot + 18 - fh, creator, C_BLACK);
    ui_text(c.x + c.w - 14 - ui_text_width(owner), foot + 18, owner, C_BLACK);
    ksnprintf(v, sizeof v, "Board 0x%06x, firmware 0x%08x", board.revision, board.fw_revision);
    ui_text(c.x + c.w - 14 - ui_text_width(v), foot + 18 + fh, v, C_SHADOW);
}

static void draw_help(rect_t r)
{
    static const struct { const char *head, *text[5]; } topic[] = {
        { "Opening things", { "Double-click a disk or folder to look inside it, and an application or",
                              "document to open it. The menu at the right of the menu bar lists the",
                              "programs that are open. Command-Q quits the one in front." } },
        { "Moving, copying and naming", { "Drag an item to a folder to move it, or to another disk to copy it. Hold",
                                          "down Option to copy it on the same disk. Press Return to change its name." } },
        { "Throwing away", { "Drag an item to the Bin. To take it out again, choose File > Put Away.",
                             "Special > Empty Bin removes what is in the Bin for good." } },
        { "Finding out", { "File > Find looks for items by name. File > Get Info tells you an item's",
                           "size, kind and place. Help > Show Balloons explains what you point at." } },
        { "If a program stops answering", { "Press Command-Option-Escape (or Ctrl-Alt-Delete), choose the program and",
                                            "click Force Quit. The rest of Ninefold carries on." } },
        { "If a program stops by itself", { "Ninefold says so, offers to open it again, and writes down what happened.",
                                            "Find Anything > \"Crash Reports\" shows what it wrote." } },
        { "Changing programs", { "Hold down Command (or Alt) and tap Tab until the one you want is chosen, then",
                                 "let go. Q quits the chosen one. Command-Space finds anything." } },
        { "Keys", { "Command is the key with the Raspberry (or Windows) on it; Option is Alt." } },
    };
    draw_window_frame(r, "Ninefold Help");
    rect_t c = window_content(r);
    int y = c.y + 14, lh = ui_font_height() + 2;
    for (unsigned i = 0; i < ARRAY_SIZE(topic); i++) {
        ui_text_font(c.x + 20, y, topic[i].head, C_HILITE, 0, 1);
        y += lh + 1;
        for (int k = 0; k < 5 && topic[i].text[k]; k++, y += lh)
            ui_text(c.x + 20, y, topic[i].text[k], C_BLACK);
        y += 9;
    }
}

/* Get Info is files.c's (files_info_draw); with Option held, or when no disk
 * could be used, it shows the card itself, for finding out what is wrong. */
static bool info_card = true;

static void draw_volume(rect_t r)
{
    char l[100];
    const char *vn = storage_volume_name();
    draw_window_frame(r, vn ? vn : "SD Card");
    int x = r.x + 20, y = r.y + TITLE_H + 14, lh = ui_font_height() + 5;

    if (storage.state == STORAGE_PROBING) {
        ui_text(x, y, "Looking for an SD card...", C_BLACK);
        return;
    }
    if (storage.state != STORAGE_READY) {
        ksnprintf(l, sizeof l, storage.state == STORAGE_NO_CARD ? "No SD card found."
                  : "The SD card did not start (error %d).", storage.error);
        ui_text(x, y, l, C_BLACK);
        ui_text(x, y + lh, "Push the card all the way in, then restart.", C_SHADOW);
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
    ui_text(x, y, l, C_BLACK); y += lh;
    ksnprintf(l, sizeof l, "Bus:   %s, %d-bit, %u MHz, PIO     read %u KB/s",
              sd_info.controller, sd_info.bus_width, sd_info.clock_hz / 1000000, storage.read_kbps);
    ui_text(x, y, l, C_BLACK); y += lh;
    ksnprintf(l, sizeof l, "Test:  %s", storage.selftest_msg);
    ui_text(x, y, l, storage.selftest_ok ? C_BLACK : 0xcc2222); y += lh;
    uint64_t h, m;
    bcache_stats(&h, &m);
    ksnprintf(l, sizeof l, "Cache: %lu hits, %lu misses", h, m);
    ui_text(x, y, l, C_BLACK); y += lh;
    struct dt_stats ds;
    dt_stats(&ds);
    ksnprintf(l, sizeof l, "Desktop: %d application%s in %d folder%s%s", ds.apps, ds.apps == 1 ? "" : "s",
              ds.folders, ds.folders == 1 ? "" : "s", dt_scanning() ? " (still looking)" : "");
    ui_text(x, y, l, C_BLACK); y += lh;
    for (int i = 0; i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        int64_t fb = vfs_free_bytes(v);
        ksnprintf(l, sizeof l, "Volume: /%s  %s, %lu of %lu MB free, %s%s", v->name,
                  vfs_format_name(v), fb > 0 ? (uint64_t)fb >> 20 : 0, vfs_total_bytes(v) >> 20,
                  v->writable ? "writable" : "read-only", v->image[0] ? ", disk image" : "");
        ui_text(x, y, l, C_BLACK); y += lh;
    }
    y += 6;

    ui_hline(r.x + 16, y - 4, r.w - 32, C_PLAT_DK);
    ksnprintf(l, sizeof l, "Partition map: %s", part_scheme_name(storage.parts.scheme));
    ui_text(x, y, l, C_BLACK); y += lh;
    ui_text(x, y, " #  Type                  Format     Size      Name", C_SHADOW); y += lh;
    for (int i = 0; i < storage.parts.n && y < r.y + r.h - 20; i++) {
        struct part_info *p = &storage.parts.p[i];
        uint64_t pm = p->count >> 11;
        ksnprintf(l, sizeof l, "%2d  %-20s  %-9s %5lu MB  %s", i + 1, p->type, fs_kind_name(p->fs),
                  pm, p->label[0] ? p->label : p->name);
        ui_text(x, y, l, C_BLACK);
        y += lh;
    }
    if (!storage.parts.n)
        ui_text(x, y, "(no partitions)", C_SHADOW);
}

/* ---- CPU Monitor --------------------------------------------------- */
/* CPU Monitor (1.0): each processor's last minute, and what the system's
 * own threads are doing. */
enum { CPU_PAST = 60 };
static uint8_t cpu_past[MAX_CPUS][CPU_PAST];
static struct { int id; uint64_t ticks; int share; } cpu_task[MAX_THREADS];     /* share: tenths of a percent of one processor */
static uint32_t cpu_irqs;               /* a second */

/* Once a second, whether the window is open or not: so it opens with a
 * minute already in it. */
static void cpu_sample(void)
{
    static struct thread snap[MAX_THREADS];
    static uint64_t irqs, when;
    uint64_t sum = 0, us = timer_us(), ms = MAX((us - when) / 1000, (uint64_t)1);
    for (int i = 0; i < MAX_CPUS; i++) {
        memmove(cpu_past[i], cpu_past[i] + 1, CPU_PAST - 1);
        cpu_past[i][CPU_PAST - 1] = cpus[i].online ? (uint8_t)MIN(cpus[i].load_pct, 100u) : 0;
        sum += cpus[i].irqs;
    }
    cpu_irqs = when ? (uint32_t)((sum - irqs) * 1000 / ms) : 0;
    int n = thread_snapshot(snap, MAX_THREADS);
    for (int i = 0; i < MAX_THREADS; i++) {
        uint64_t before = i < n ? snap[i].run_ticks : 0;
        int share = 0;
        for (int j = 0; j < MAX_THREADS && i < n; j++)
            if (cpu_task[j].id == snap[i].id)
                before = MIN(cpu_task[j].ticks, snap[i].run_ticks);
        if (i < n && when)
            share = (int)MIN((snap[i].run_ticks - before) * 1000 * 1000 / HZ / ms, (uint64_t)1000);
        snap[i].wake_at_us = (uint64_t)share;
    }
    for (int i = 0; i < MAX_THREADS; i++) {
        cpu_task[i].id = i < n ? snap[i].id : -1;
        cpu_task[i].ticks = i < n ? snap[i].run_ticks : 0;
        cpu_task[i].share = i < n ? (int)snap[i].wake_at_us : 0;
    }
    irqs = sum;
    when = us;
}

static void cpu_graph(rect_t g, const uint8_t *past, color_t c)
{
    ui_fill(g, 0x101820);
    for (int i = 1; i < 4; i++)
        ui_hline(g.x, g.y + g.h * i / 4, g.w, 0x26343f);
    for (int i = 1; i < 6; i++)
        ui_vline(g.x + g.w * i / 6, g.y, g.h, 0x1c2832);
    int prev = -1;
    for (int x = 0; x < g.w; x++) {             /* the line runs from one second's figure to the next */
        int at = x * (CPU_PAST - 1) * 16 / MAX(g.w - 1, 1), i = MIN(at / 16, CPU_PAST - 2), f = at - i * 16;
        int v = (past[i] * (16 - f) + past[i + 1] * f) / 16, h = v * (g.h - 3) / 100, y = g.y + g.h - 2 - h;
        if (h)
            ui_vline(g.x + x, y, g.y + g.h - y, (c >> 2 & 0x3f3f3f) + 0x0c1218);
        int from = prev < 0 ? y : MIN(prev, y), to = prev < 0 ? y : MAX(prev, y);
        ui_vline(g.x + x, from, to - from + 2, c);
        prev = y;
    }
    ui_frame(R(g.x - 1, g.y - 1, g.w + 2, g.h + 2), C_SHADOW);
}

static void draw_cpu(rect_t r)
{
    static const char *const states[] = { "", "Ready", "Running", "Waiting", "Ending" };
    static const color_t core[4] = { 0x58e08a, 0x4ac0f8, 0xffc24a, 0xf87ab0 };
    char l[96];
    draw_window_frame(r, "CPU Monitor");
    rect_t c = window_content(r);
    ui_fill(c, C_PLAT);
    int fh = ui_font_height() + 4, pad = 14, gap = 10, w = (c.w - 2 * pad - 3 * gap) / 4;
    int sum = 0, on = MAX(cpus_online(), 1);
    for (int i = 0; i < MAX_CPUS && i < 4; i++) {
        int x = c.x + pad + i * (w + gap), y = c.y + 10;
        bool up = cpus[i].online;
        ksnprintf(l, sizeof l, "Processor %d", i + 1);
        ui_text(x, y, l, up ? C_BLACK : C_DISABLED);
        ksnprintf(l, sizeof l, up ? "%u%%" : "off", cpus[i].load_pct);
        ui_text(x + w - ui_text_width(l), y, l, up ? C_BLACK : C_DISABLED);
        cpu_graph(R(x + 1, y + fh + 1, w - 2, 76), cpu_past[i], core[i]);
        sum += up ? (int)cpus[i].load_pct : 0;
    }
    int y = c.y + 10 + fh + 76 + 14;

    /* all of it, in figures */
    NFSystemStats st;
    NFGetSystemStats(&st);
    struct { const char *label; char val[32]; } fact[4] = { { "All together", "" }, { "Speed", "" }, { "Temperature", "" }, { "Interrupts", "" } };
    ksnprintf(fact[0].val, 32, "%d%% busy", sum / on);
    ksnprintf(fact[1].val, 32, "%d MHz", (int)st.clockMHz);
    if (st.celsius)
        ksnprintf(fact[2].val, 32, "%d.%d \xc2\xb0""C", st.celsius / 10, st.celsius % 10);
    else
        ksnprintf(fact[2].val, 32, "not known");
    ksnprintf(fact[3].val, 32, "%u a second", cpu_irqs);
    for (int i = 0; i < 4; i++) {
        int x = c.x + pad + i * (w + gap);
        ui_text(x, y, fact[i].label, C_SHADOW);
        ui_text(x, y + fh - 2, fact[i].val, i == 2 && st.celsius >= 800 ? C_ERROR : C_BLACK);
    }
    y += 2 * fh + 8;

    /* the system's threads, the busiest first */
    static struct thread snap[MAX_THREADS];
    int n = thread_snapshot(snap, MAX_THREADS), order[MAX_THREADS], share[MAX_THREADS];
    for (int i = 0; i < n; i++) {
        share[i] = 0;
        for (int j = 0; j < MAX_THREADS; j++)
            if (cpu_task[j].id == snap[i].id)
                share[i] = cpu_task[j].share;
        int k = i;
        for (; k && (share[order[k - 1]] < share[i] || (share[order[k - 1]] == share[i] && snap[order[k - 1]].run_ticks < snap[i].run_ticks)); k--)
            order[k] = order[k - 1];
        order[k] = i;
    }
    rect_t list = R(c.x + pad, y, c.w - 2 * pad, c.y + c.h - y - pad);
    int row_h = fh + 1, cx[5] = { list.x + 10, list.x + 160, list.x + 240, list.x + 320, list.x + list.w - 14 };
    ui_well(list, true, false);
    ui_fill(R(list.x + 2, list.y + 2, list.w - 4, row_h), C_PLAT_LT);
    ui_hline(list.x + 2, list.y + 2 + row_h, list.w - 4, C_PLAT_DK);
    static const char *const head[4] = { "Part of the system", "Doing", "Processor", "Busy" };
    for (int i = 0; i < 4; i++)
        ui_text(cx[i], list.y + 4, head[i], C_BLACK);
    ui_text(cx[4] - ui_text_width("Time"), list.y + 4, "Time", C_BLACK);
    int ty = list.y + 3 + row_h;
    for (int i = 0; i < n && ty + row_h < list.y + list.h; i++, ty += row_h) {
        const struct thread *t = &snap[order[i]];
        int s = share[order[i]];
        if (i & 1)
            ui_fill(R(list.x + 2, ty, list.w - 4, row_h), 0xf2f2f8);
        ui_text_clipped(cx[0], ty + 2, t->name, 140, C_BLACK);
        ui_text(cx[1], ty + 2, states[t->state], t->state == T_RUNNING ? C_BLACK : C_SHADOW);
        ksnprintf(l, sizeof l, "%d", t->cpu + 1);
        ui_text(cx[2] + 24, ty + 2, l, C_BLACK);
        meter(R(cx[3], ty + 4, 70, 9), (uint64_t)s, 1000, s > 750 ? 0xcc5544 : C_FILL);
        ksnprintf(l, sizeof l, "%d.%d%%", s / 10, s % 10);
        ui_text(cx[3] + 78, ty + 2, l, C_BLACK);
        uint64_t sec = t->run_ticks / HZ;
        ksnprintf(l, sizeof l, "%lu:%02lu.%lu", sec / 60, sec % 60, t->run_ticks % HZ * 10 / HZ);
        ui_text(cx[4] - ui_text_width(l), ty + 2, l, C_BLACK);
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
    ui_frame(R(img.x - 1, img.y - 1, img.w + 2, img.h + 2), C_SHADOW);
    ui_fill(img, C_PLAT_LT);
    if (demo_buf)
        ui_blit(img.x, img.y, PDEMO_W, demo_rows_shown, demo_buf, PDEMO_W);

    int y = img.y + img.h + 10, lh = ui_font_height() + 4;
    switch (demo_phase) {
    case DEMO_ONE:
        ui_text(img.x, y, "Pass 1: rendering with 1 thread...", C_BLACK);
        break;
    case DEMO_ALL:
        ksnprintf(l, sizeof l, "Pass 1: 1 thread       %4lu ms", demo_t1 / 1000);
        ui_text(img.x, y, l, C_BLACK);
        ksnprintf(l, sizeof l, "Pass 2: rendering with %d threads...", cpus_online());
        ui_text(img.x, y + lh, l, C_BLACK);
        break;
    case DEMO_DONE: {
        ksnprintf(l, sizeof l, "1 thread:  %4lu ms", demo_t1 / 1000);
        ui_text(img.x, y, l, C_BLACK);
        uint64_t x10 = demo_tn ? demo_t1 * 10 / demo_tn : 0;
        ksnprintf(l, sizeof l, "%d threads: %4lu ms   speed-up %lu.%lux", cpus_online(),
                  demo_tn / 1000, x10 / 10, x10 % 10);
        ui_text(img.x, y + lh, l, C_BLACK);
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
    case WIN_VOLUME:
        if (info_card)
            draw_volume(r);
        else
            files_info_draw(r);
        break;
    case WIN_FILES:   files_draw(r); break;
    case WIN_TEXT:    viewer_draw_text(r); break;
    case WIN_PICTURE: viewer_draw_picture(r); break;
    case WIN_DESKSET: panel_draw(r); break;
    case WIN_KEYBOARD: kbdpanel_draw(r); break;
    case WIN_DATETIME: datepanel_draw(r); break;
    case WIN_APPEARANCE: appearpanel_draw(r); break;
    case WIN_SOUND:   soundpanel_draw(r); break;
    case WIN_NETWORK: netpanel_draw(r); break;
    case WIN_WIFI: wifipanel_draw(r); break;
    case WIN_BLUETOOTH: btpanel_draw(r); break;
    case WIN_PADS: padpanel_draw(r); break;
    case WIN_FOUND: findpanel_draw(r); break;
    case WIN_ANYTHING: anypanel_draw(r); break;
    case WIN_SHARING: sharepanel_draw(r); break;
    case WIN_LAUNCHER: launcher_draw(r); break;
    case WIN_CHOOSER: chooser_draw(r); break;
    case WIN_FORCE: forcequit_draw(r); break;
    case WIN_UPDATE: updatepanel_draw(r); break;
    case WIN_SAVER: saverpanel_draw(r); break;
    case WIN_DRAWER: drawer_draw(window_content(r)); break;
    case WIN_CPU:     draw_cpu(r); break;
    case WIN_DEMO:    draw_demo(r); break;
    default:          draw_window_frame(r, ""); break;
    }
}

/* ---- Windows ---------------------------------------------------------------- */
static int kind_of(WindowPtr w)
{
    for (int k = 1; k <= WIN_LAST; k++)
        if (w && wins[k] == w)
            return k;
    return WIN_NONE;
}

/* The rectangle the content functions expect, in the window's local
 * coordinates: the content area (the port rectangle) outset by the old
 * frame widths, so that window_content() of it is the port rectangle. */
static rect_t outer_of(WindowPtr w)
{
    Rect c;
    wm_content_rect(w, &c);
    Point o = { c.top, c.left };
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    GlobalToLocal(&o);
    SetPort(save);
    return R(o.h - 6, o.v - TITLE_H - 2, c.right - c.left + 12, c.bottom - c.top + TITLE_H + 8);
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
        return !info_card && files_info_title() ? files_info_title() : vn ? vn : "SD Card";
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

/* ---- Controls ----------------------------------------------------------------- */
static Rect qrect(rect_t r)
{
    return (Rect){ (int16_t)r.y, (int16_t)r.x, (int16_t)(r.y + r.h), (int16_t)(r.x + r.w) };
}

/* Setters that draw only when something changes. */
static void place(ControlHandle c, Rect r)
{
    Rect b;
    GetControlBounds(c, &b);
    if (b.left != r.left || b.top != r.top)
        MoveControl(c, r.left, r.top);
    if (b.right - b.left != r.right - r.left || b.bottom - b.top != r.bottom - r.top)
        SizeControl(c, (int16_t)(r.right - r.left), (int16_t)(r.bottom - r.top));
}

static void set_value(ControlHandle c, int v)
{
    if (GetControlValue(c) != v)
        SetControlValue(c, (int16_t)v);
}

static void set_max(ControlHandle c, int v)
{
    if (GetControlMaximum(c) != v)
        SetControlMaximum(c, (int16_t)v);
}

static void set_hilite(ControlHandle c, bool active)
{
    int16_t h = active ? 0 : kControlInactivePart;
    if (GetControlHilite(c) != h)
        HiliteControl(c, h);
}

static void scroll_info(int kind, int *top, int *max, int *page)
{
    rect_t r = outer_of(wins[kind]);
    if (kind == WIN_FILES)
        files_scroll_info(r, top, max, page);
    else
        viewer_scroll_info(r, top, max, page);
    *top = MIN(*top, 32767);
    *max = MIN(*max, 32767);
}

static void set_top(int kind, int v)
{
    if (kind == WIN_FILES)
        files_set_top(v);
    else
        viewer_set_line(v);
}

/* Controls are active in the front window only (dimmed behind a dialog,
 * too); a scroll bar with nothing to scroll and a picture mode without
 * a picture stay dimmed. */
static void set_active(int kind, bool active)
{
    if (sbar[kind])
        set_hilite(sbar[kind], active && GetControlMaximum(sbar[kind]) > 0);
    if (kind == WIN_DESKSET)
        for (int i = 0; i < PANEL_MODES; i++)
            if (radios[i])
                set_hilite(radios[i], active && panel_mode_enabled(i));
}

/* Bring a window's controls in line with its size and its content. */
static void sync_controls(int kind)
{
    WindowPtr w = wins[kind];
    if (!w)
        return;
    rect_t r = outer_of(w);
    if (sbar[kind]) {
        int top, max, page;
        scroll_info(kind, &top, &max, &page);
        place(sbar[kind], qrect(kind == WIN_FILES ? files_scroll_rect(r) : viewer_scroll_rect(r)));
        set_max(sbar[kind], max);
        set_value(sbar[kind], top);
        set_top(kind, GetControlValue(sbar[kind]));
    }
    if (kind == WIN_DESKSET)
        for (int i = 0; i < PANEL_MODES; i++)
            if (radios[i]) {
                place(radios[i], qrect(panel_radio_rect(r, i)));
                set_value(radios[i], panel_mode() == i);
            }
    set_active(kind, w == FrontWindow());
}

static void make_controls(int kind)
{
    WindowPtr w = wins[kind];
    if (kind == WIN_FILES || kind == WIN_TEXT) {
        sbar[kind] = GetNewControl(128, w);
        if (sbar[kind])
            SetControlReference(sbar[kind], kind);
    } else if (kind == WIN_DESKSET) {
        for (int i = 0; i < PANEL_MODES; i++) {
            Str255 t;
            c2pstr_copy(t, panel_mode_label(i));
            Rect b = { 0, 0, 18, 220 };
            radios[i] = NewControl(w, &b, t, true, 0, 0, 1, radioButProc, i);
        }
    }
    sync_controls(kind);
}

static void panel_back(void)
{
    RGBColor k = { (uint16_t)((C_PLAT >> 16 & 0xff) * 0x101), (uint16_t)((C_PLAT >> 8 & 0xff) * 0x101), (uint16_t)((C_PLAT & 0xff) * 0x101) };
    RGBBackColor(&k);
}

static void open_kind(int kind)
{
    desk_clicked = false;
    if (!wins[kind]) {
        wins[kind] = GetNewCWindow((int16_t)(128 + kind), 0, kFirstWindowOfClass);
        if (wins[kind]) {
            if (kind == WIN_DESKSET) {          /* a grey panel: so its radio buttons are on grey */
                GrafPtr save;
                GetPort(&save);
                SetPort(wins[kind]);
                panel_back();
                SetPort(save);
            }
            make_controls(kind);
        }
    }
    WindowPtr w = wins[kind];
    if (!w) {
        kprintf("desktop: no 'WIND' %d\n", 128 + kind);
        return;
    }
    update_title(kind);
    if (!wm_is_visible(w)) {
        ShowWindow(w);
        snd_ui(SND_UI_OPEN);
    }
    if (IsWindowCollapsed(w))
        CollapseWindow(w, false);
    zoom_cancel();
    SelectWindow(w);
    inval_window(w);
}

static void hide_kind(int kind)
{
    if (wm_is_visible(wins[kind]))
        HideWindow(wins[kind]);
}

/* Windows are hidden, not disposed, so they reopen where they were. */
static void with_files_port(void (*fn)(bool), bool arg);
static void close_drawer(bool gently);

static void close_window(WindowPtr w)
{
    int kind = kind_of(w);
    if (kind == WIN_DRAWER) {
        snd_ui(SND_UI_CLOSE);
        close_drawer(true);
        return;
    }
    if (kind == WIN_TEXT || kind == WIN_PICTURE)
        viewer_close();
    if (kind == WIN_PADS)
        padpanel_shut();
    if (kind == WIN_FILES && files_renaming())
        with_files_port(files_rename_end, true);     /* closing keeps the new name, as the Finder does */
    HideWindow(w);
    snd_ui(SND_UI_CLOSE);
}

/* ---- Update events ------------------------------------------------------------ */
static rect_t rect_of(const Rect *g) { return R(g->left, g->top, g->right - g->left, g->bottom - g->top); }

/* The content, then the controls, through the window's port: QuickDraw
 * clips both to the visible region (during an update, to the part that
 * needs redrawing). The port must be the window's. */
static void draw_window(WindowPtr w)
{
    int kind = kind_of(w);
    if (kind == WIN_DESKSET)                    /* the theme may have changed */
        panel_back();
    if (kind == WIN_QD)
        qddemo_draw();
    else
        draw_content(kind, outer_of(w));
    DrawControls(w);
}

static void do_update(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    sync_controls(kind_of(w));              /* may add to the update region */
    BeginUpdate(w);                         /* limits the visRgn to the update region */
    draw_window(w);
    EndUpdate(w);
    SetPort(save);
}

/* Redraw now, while a control is being tracked (no update events then). */
static void redraw_now(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    draw_window(w);
    SetPort(save);
}

/* A folder sprang open during a drag (0.72): show it at once. */
static void spring_shown(void)
{
    update_title(WIN_FILES);
    sync_controls(WIN_FILES);
    if (wins[WIN_FILES])
        redraw_now(wins[WIN_FILES]);
}

static void scroll_action(ControlHandle c, int16_t part)
{
    int kind = (int)GetControlReference(c);
    int top, max, page;
    scroll_info(kind, &top, &max, &page);
    int v = GetControlValue(c);
    switch (part) {
    case inUpButton:   v -= 1; break;
    case inDownButton: v += 1; break;
    case inPageUp:     v -= page; break;
    case inPageDown:   v += page; break;
    case inThumb:      break;           /* the Control Manager moved it already */
    default:           return;
    }
    set_value(c, MAX(0, MIN(v, max)));
    if (GetControlValue(c) == top)
        return;
    set_top(kind, GetControlValue(c));
    redraw_now(wins[kind]);
}

/* Scroll from the keyboard (Text window). */
static void scroll_by(int kind, int lines, int pages)
{
    if (!sbar[kind])
        return;
    int top, max, page;
    scroll_info(kind, &top, &max, &page);
    int v = MAX(0, MIN(top + lines + pages * page, max));
    if (v != top) {
        set_top(kind, v);
        refresh(kind);
    }
}

/* ---- Desktop -------------------------------------------------------------------- */
/* Ninefold Navigator on the card (Applications/Ninefold Navigator): its path in
 * `out`, or false if the card has none. Its desktop icon shows only then. */
static bool web_browser_path(char *out, int cap)
{
    static uint32_t seen = ~0u;
    static bool there;
    static char path[96];
    if (vfs_generation() != seen) {             /* look again when the volumes change */
        seen = vfs_generation();
        struct vfs_volume *v = vfs_volume(0);
        struct vfs_dirent st;
        there = false;
        if (v) {
            static const char *const names[] = { "Ninefold Navigator", "Web Browser" };      /* (its name before 2.1, on a locked card) */
            for (int i = 0; i < 2 && !there; i++) {
                ksnprintf(path, sizeof path, "/%s/Applications/%s", v->name, names[i]);
                there = vfs_stat(path, &st) == 0 && !st.dir;
            }
        }
    }
    if (there && out)
        ksnprintf(out, (size_t)cap, "%s", path);
    return there;
}

/* The browser was called Web Browser until 2.1. At start-up: a card's copy
 * gets its new name, or makes way for the new one that came with an
 * update; its button in the Launcher goes along. */
static void navigator_moves_in(void)
{
    static const char old[] = "/boot/Applications/Web Browser", new_[] = "/boot/Applications/Ninefold Navigator";
    struct vfs_dirent st;
    if (vfs_stat(old, &st) || st.dir)
        return;
    if (vfs_stat(new_, &st)) {
        kprintf("desktop: Web Browser is Ninefold Navigator now: %s\n", vfs_strerror(vfs_rename(old, new_)));
    } else {
        update_keep_gone("Applications/._Web Browser");
        update_keep_gone("Applications/Web Browser");
        if (!vfs_stat(old, &st))
            vfs_delete(old);
    }
    vfs_rename("/boot/ninefold/Launcher Items/Web Browser alias", "/boot/ninefold/Launcher Items/Ninefold Navigator alias");
}

static int desk_icons(void) { return SEL_VOL + MIN(MAX(vfs_volume_count() - 1, 0), MAX_DESK_VOLS); }

/* ---- Items on the desktop (0.69) ----
 * Kept in "Desktop Folder" at the top of the boot card, as a Mac's Finder
 * keeps them, and shown by name in columns to the left of the disks. */
#define SEL_DESK 100
#define DESK_MAX 40
struct desk_item {
    char name[VFS_MAX_NAME];
    char shown[VFS_MAX_NAME];                   /* as the Finder shows it (no ".hqx") */
    bool dir, has_ic;
    struct icon32 ic;
    rect_t r;                                   /* where it is (0.69.1: where it was put) */
};
static struct desk_item *desk;                  /* DESK_MAX of them */
static int ndesk;

/* What is selected: icon_sel, and with a selection rectangle or
 * Shift-clicks any number of others. */
static bool desk_more[SEL_DESK + DESK_MAX];
static bool desk_on(int i) { return i == icon_sel || (i >= 0 && i < SEL_DESK + DESK_MAX && desk_more[i]); }
static void desk_select(int i)
{
    memset(desk_more, 0, sizeof desk_more);
    icon_sel = i;
}
/* The selection rectangle, while it is dragged (on the screen) */
static struct { bool on; int x0, y0, x1, y1; } desk_marq;

static int desk_rows(void) { return MAX(1, (screen.h - MENU_H - 40) / 70); }

static bool desk_folder(char *out, int cap)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        return false;
    ksnprintf(out, (size_t)cap, "/%s/%s", v->name, DESKTOP_FOLDER);
    return true;
}

static bool desk_path(int k, char *out, int cap)
{
    char dir[80];
    if (k < 0 || k >= ndesk || !desk_folder(dir, sizeof dir))
        return false;
    ksnprintf(out, (size_t)cap, "%s/%s", dir, desk[k].name);
    return true;
}

/* The k-th place in the columns left of the disks, for items not put
 * anywhere in particular. */
static rect_t desk_slot(int k)
{
    int rows = desk_rows();
    return R(screen.w - 80 - 90 * (k / rows + 1), MENU_H + 20 + (k % rows) * DESK_STEP, 64, DESK_H);
}

static void error_alert(const char *msg);
static rect_t icon_rect(int i);
static void redraw_now(WindowPtr w);

static bool overlaps(rect_t a, rect_t b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

/* Each item where it was put (ninefold/positions.txt, by path), the rest
 * in the first free places. */
static void desk_layout(void)
{
    char path[340];
    bool *placed = kzalloc(sizeof(bool) * DESK_MAX);
    if (!placed)
        return;
    for (int k = 0; k < ndesk; k++) {
        int16_t h, v;
        if (desk_path(k, path, sizeof path) && iconpos_get(path, &h, &v)) {
            /* on a smaller screen than it was put on (1280 x 720): at the edge, and its place is kept */
            desk[k].r = R(MAX(0, MIN(h, screen.w - 64)), MAX(MENU_H + 2, MIN(v, screen.h - DESK_H)), 64, DESK_H);
            placed[k] = true;
        }
    }
    int slot = 0;
    for (int k = 0; k < ndesk; k++) {
        if (placed[k])
            continue;
        for (; slot < 400; slot++) {
            rect_t c = desk_slot(slot);
            bool clash = false;
            for (int j = 0; j < ndesk && !clash; j++)
                clash = placed[j] && overlaps(c, desk[j].r);
            for (int i = 0; i < desk_icons() && !clash; i++)
                clash = overlaps(c, icon_rect(i));
            if (!clash)
                break;
        }
        desk[k].r = desk_slot(slot++);
        placed[k] = true;
    }
    kfree(placed);
}

/* The disks, the Bin and Navigator can be put anywhere too (0.996):
 * kept with the other icons' places, under names no file has. */
static struct vfs_volume *icon_volume(int i);
static bool icon_key(int i, char *out, int cap)
{
    struct vfs_volume *v = icon_volume(i);
    if (i != SEL_BIN && i != SEL_WEB && !v)
        return false;
    ksnprintf(out, (size_t)cap, "/.desktop/%s%s", v ? "disk " : "", v ? v->name : i == SEL_BIN ? "Bin" : "Web Browser");       /* (Navigator: its place from before its name) */
    return true;
}

static rect_t icon_rect(int i)
{
    if (i >= SEL_DESK)
        return i - SEL_DESK < ndesk ? desk[i - SEL_DESK].r : R(-100, -100, 0, 0);
    char key[80];
    int16_t h, v;
    if (icon_key(i, key, sizeof key) && iconpos_get(key, &h, &v))
        return R(MAX(0, MIN(h, screen.w - 64)), MAX(MENU_H + 2, MIN(v, screen.h - DESK_H)), 64, DESK_H);
    int x = screen.w - 80;
    if (i == SEL_BIN)
        return R(x, screen.h - 24 - DESK_H, 64, DESK_H);
    if (i == SEL_WEB)                           /* just above the Bin */
        return R(x, screen.h - 24 - DESK_H - DESK_STEP, 64, DESK_H);
    int slot = i == SEL_SD ? 0 : i - SEL_VOL + 1;
    return R(x, MENU_H + 20 + slot * DESK_STEP, 64, DESK_H);
}

/* The volume an icon stands for, or NULL. */
static struct vfs_volume *icon_volume(int i)
{
    if (i == SEL_SD)
        return vfs_volume(0);
    return i >= SEL_VOL && i < desk_icons() ? vfs_volume(i - SEL_VOL + 1) : NULL;
}

static void draw_icon(int i, const struct pixmap *pm, const char *label);
static void draw_icon32(int i, const struct icon32 *ic, const char *label);

/* A built-in icon family, decoded once (NULL if the ROM lacks it). */
static const struct icon32 *rom_icon(int16_t id, struct icon32 **slot)
{
    if (!*slot) {
        *slot = kmalloc(sizeof **slot);
        if (*slot && !icon_get_family(id, false, *slot)) {
            kfree(*slot);
            *slot = NULL;
        }
    }
    return *slot;
}

static const struct icon32 *disk_icon(void)
{
    static struct icon32 *ic;
    return rom_icon(kGenericHardDiskIconResource, &ic);
}

/* The card, and the Bin empty and full: Ninefold's own families 9003,
 * 9006 and 9007 (tools/icons.py); the old pixmaps if they are missing. */
enum { IC_SD_CARD = 9003, IC_BIN_EMPTY = 9006, IC_BIN_FULL = 9007, IC_USB = 9008, IC_WEB = 9010 };

static const struct icon32 *usb_icon(void)
{
    static struct icon32 *ic;
    const struct icon32 *u = rom_icon(IC_USB, &ic);
    return u ? u : disk_icon();
}

static bool bin_away;                           /* its picture is in the air (bounce_bin) */
static void draw_rom_icon(int i, int16_t id, const struct pixmap *fallback, const char *label)
{
    static struct icon32 *cache[3];
    int k = id == IC_SD_CARD ? 0 : id == IC_BIN_EMPTY ? 1 : 2;
    const struct icon32 *ic = rom_icon(id, &cache[k]);
    if (i == SEL_BIN && bin_away)
        draw_icon32(i, NULL, label);
    else if (ic)
        draw_icon32(i, ic, label);
    else
        draw_icon(i, fallback, label);
}

/* An icon's name: on white as ever, or in the round looks white words on a
 * smoky pill, the chosen one's in the theme's own colour (1.3). */
static void desk_label(int i, int cx, int y, const char *label)
{
    int tw = gfx_text_width(label), h = gfx_font_height() + 2;
    cx = MAX(tw / 2 + 10, MIN(cx, screen.w - tw / 2 - 10));     /* a long name stays on the screen */
    rect_t lr = R(cx - tw / 2 - 2, y, tw + 4, h);
    if (ROUNDED) {
        bool on = desk_on(i);
        desk_box(R(lr.x - 5, y, tw + 14, h), h / 2, theme_flatshade(on ? C_HILITE : 0x101828), on ? 256 : 118);
        gfx_text(lr.x + 2, lr.y + 2, label, theme_mix(on ? C_HILITE : 0x101828, 0x000000, 128));
        gfx_text(lr.x + 2, lr.y + 1, label, C_WHITE);
        return;
    }
    gfx_fill(lr, desk_on(i) ? C_BLACK : C_WHITE);
    gfx_text(lr.x + 2, lr.y + 1, label, desk_on(i) ? C_WHITE : C_BLACK);
}

static void draw_icon(int i, const struct pixmap *pm, const char *label)
{
    rect_t r = icon_rect(i);
    int cx = r.x + r.w / 2;
    gfx_pixmap(cx - 16, r.y, pm);
    if (desk_on(i))    /* darken selected icon */
        for (int y = r.y; y < r.y + 32; y++)
            for (int x = cx - 16; x < cx + 16; x++)
                if (gfx_get_pixel(x, y) != gfx_get_pixel(cx - 17, y))
                    gfx_pixel(x, y, (gfx_get_pixel(x, y) >> 1) & 0x7f7f7f);
    desk_label(i, cx, r.y + 36, label);
}

static void draw_icon32(int i, const struct icon32 *ic, const char *label)
{
    rect_t r = icon_rect(i);
    int cx = r.x + r.w / 2;
    int n = icon_side();
    if (ic) {
        const uint32_t *px = icon_face(ic, desk_on(i));
        for (int y = 0; y < n; y++)             /* straight to the screen, as the desktop draws */
            for (int x = 0; x < n; x++) {
                uint32_t c = px[y * n + x];
                if (c != ICON_CLEAR)
                    gfx_pixel(cx - n / 2 + x, r.y + y, icon_over(c, c >> 24 ? gfx_get_pixel(cx - n / 2 + x, r.y + y) : 0));
            }
    }
    desk_label(i, cx, r.y + n + (n > 32 ? 2 : 4), label);
}

static void draw_desktop(void)
{
    appearance_draw(R(0, MENU_H, screen.w, screen.h - MENU_H));
    widget_draw();
    cards_draw();
    const char *vn = storage_volume_name();
    draw_rom_icon(SEL_SD, IC_SD_CARD, &sdcard_pm, vn ? vn : (storage.state == STORAGE_PROBING ? "SD Card" : "No Card"));
    for (int i = SEL_VOL; i < desk_icons(); i++)
        draw_icon32(i, storage_disk_kind(i - SEL_VOL + 1) == DISK_USB ? usb_icon() : disk_icon(),
                    icon_volume(i)->name);
    if (web_browser_path(NULL, 0)) {
        static struct icon32 *web;
        draw_icon32(SEL_WEB, rom_icon(IC_WEB, &web), "Ninefold Navigator");
    }
    for (int k = 0; k < ndesk; k++) {
        static char label[64];                  /* a long name, shortened to fit its column */
        ksnprintf(label, sizeof label, "%s", desk[k].shown);
        for (size_t n = strlen(label); n > 4 && gfx_text_width(label) > 86; n--)
            memcpy(label + n - 4, "...", 4);
        draw_icon32(SEL_DESK + k, desk[k].has_ic ? &desk[k].ic : NULL, label);
    }
    bool full = files_bin_count() > 0;
    draw_rom_icon(SEL_BIN, full ? IC_BIN_FULL : IC_BIN_EMPTY, full ? &bin_full_pm : &bin_pm, "Bin");
    if (desk_marq.on) {                         /* dotted, as in a window */
        int x0 = MIN(desk_marq.x0, desk_marq.x1), x1 = MAX(desk_marq.x0, desk_marq.x1);
        int y0 = MIN(desk_marq.y0, desk_marq.y1), y1 = MAX(desk_marq.y0, desk_marq.y1);
        for (int x = x0; x <= x1; x++) {
            gfx_pixel(x, y0, (x + y0) & 1 ? C_WHITE : C_BLACK);
            gfx_pixel(x, y1, (x + y1) & 1 ? C_WHITE : C_BLACK);
        }
        for (int y = y0; y <= y1; y++) {
            gfx_pixel(x0, y, (x0 + y) & 1 ? C_WHITE : C_BLACK);
            gfx_pixel(x1, y, (x1 + y) & 1 ? C_WHITE : C_BLACK);
        }
    }
    ctlstrip_draw();
    drawers_draw();
}

/* qd_night_port: at night the system's own windows, every dialog and all
 * frames and menus are dark; what a program draws in its window is its own. */
static bool at_night(GrafPtr p)
{
    for (WindowPtr w = wm_first_window(); w; w = wm_next_window(w))
        if (w == p)
            return !wm_hooks.owner || !wm_hooks.owner(w) || (int16_t)rd16(w + wWindowKind) == dialogKind;
    return qd_on_screen();                      /* not a program's picture in memory */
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

/* The bottom edge, where the drawers' tabs are. */
static void repaint_tabs(void)
{
    RgnHandle r = NewRgn();
    SetRectRgn(r, 0, (int16_t)(screen.h - DRAWER_TAB_H), (int16_t)screen.w, (int16_t)screen.h);
    PaintOne(0, r);
    DisposeRgn(r);
}

/* ---- Drawers (0.86; src/ui/drawers.c) ----
 * The open one is a plain window that stands on the bottom of the screen;
 * it goes down again when anything else comes to the front. */
static void slide(WindowPtr w, rect_t r, bool up)
{
    enum { STEPS = 9 };
    for (int i = 1; i <= STEPS; i++) {
        int k = up ? STEPS - i : i, y = r.y + (r.h - 20) * k * k / (STEPS * STEPS);     /* slower at the top */
        MoveWindow(w, (int16_t)r.x, (int16_t)y, false);
        redraw_now(w);
        uint64_t t = timer_us();
        while (timer_us() - t < 14000)
            thread_yield();
    }
}

static void close_drawer(bool gently)
{
    WindowPtr w = wins[WIN_DRAWER];
    if (!w)
        return;
    if (gently && wm_is_visible(w))
        slide(w, drawer_rect(), false);
    wins[WIN_DRAWER] = 0;
    DisposeWindow(w);
    drawer_closed();
    repaint_tabs();
}

static void open_drawer(int i)
{
    close_drawer(false);
    if (!drawer_open(i)) {
        error_alert("That drawer's folder can't be opened.");
        return;
    }
    rect_t r = drawer_rect();
    Rect b = { (int16_t)(r.y + r.h - 20), (int16_t)r.x, (int16_t)(r.y + 2 * r.h - 20), (int16_t)(r.x + r.w) };
    WindowPtr w = NewCWindow(0, &b, (const uint8_t *)"\000", false, plainDBox, kFirstWindowOfClass, false, WIN_DRAWER);
    if (!w) {
        drawer_closed();
        return;
    }
    wins[WIN_DRAWER] = w;
    snd_ui(SND_UI_OPEN);
    SelectWindow(w);
    ShowWindow(w);
    slide(w, r, true);
}

/* The column of icons at the right (volumes come and go there). */
static void repaint_icons(void)
{
    RgnHandle r = NewRgn(), t = NewRgn();
    SetRectRgn(r, (int16_t)(screen.w - 120), MENU_H + 20, (int16_t)screen.w, (int16_t)screen.h);
    for (int k = -desk_icons(); k < ndesk; k++) {       /* the disks and the Bin, then the items, labels and all */
        rect_t d = k < 0 ? icon_rect(-1 - k) : desk[k].r;
        SetRectRgn(t, (int16_t)(d.x - 22), (int16_t)d.y, (int16_t)(d.x + d.w + 22), (int16_t)(d.y + d.h));
        UnionRgn(r, t, r);
    }
    PaintOne(0, r);
    DisposeRgn(t);
    DisposeRgn(r);
}

/* Read the Desktop Folder again; if its items changed, show them. */
struct desk_list { struct vfs_dirent *d; int n; };

static int desk_collect(void *ctx, const struct vfs_dirent *d)
{
    struct desk_list *l = ctx;
    if (d->name[0] == '.' || d->hidden)
        return 0;
    if (l->n >= DESK_MAX)
        return 1;
    l->d[l->n++] = *d;
    return 0;
}

static int desk_cmp(const char *a, const char *b)
{
    for (;; a++, b++) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y || !x)
            return x - y;
    }
}

static void desk_rescan(void)
{
    char dir[80], path[340];
    if (!desk && !(desk = kzalloc(sizeof *desk * DESK_MAX)))
        return;
    struct desk_list l = { kmalloc(sizeof(struct vfs_dirent) * DESK_MAX), 0 };
    if (!l.d)
        return;
    if (desk_folder(dir, sizeof dir))
        vfs_list(dir, desk_collect, &l);
    for (int i = 1; i < l.n; i++)               /* by name */
        for (int j = i; j > 0 && desk_cmp(l.d[j - 1].name, l.d[j].name) > 0; j--) {
            struct vfs_dirent t = l.d[j];
            l.d[j] = l.d[j - 1];
            l.d[j - 1] = t;
        }
    bool same = l.n == ndesk;
    for (int i = 0; same && i < l.n; i++)
        same = !strcmp(l.d[i].name, desk[i].name) && l.d[i].dir == desk[i].dir;
    if (!same) {
        int old = ndesk;
        for (int i = 0; i < l.n; i++) {
            ksnprintf(desk[i].name, sizeof desk[i].name, "%s", l.d[i].name);
            ksnprintf(desk[i].shown, sizeof desk[i].shown, "%s", files_shown_name(&l.d[i]));
            desk[i].dir = l.d[i].dir;
            ksnprintf(path, sizeof path, "%s/%s", dir, l.d[i].name);
            desk[i].has_ic = files_icon_for(path, &l.d[i], &desk[i].ic);
        }
        ndesk = l.n;
        desk_layout();
        if (icon_sel >= SEL_DESK)
            desk_select(SEL_NONE);
        if (old || ndesk)
            repaint_desktop();
    }
    kfree(l.d);
}

/* The desktop item selected (an index), or -1. */
static int selected_desk_item(void)
{
    return icon_sel >= SEL_DESK && icon_sel < SEL_DESK + ndesk ? icon_sel - SEL_DESK : -1;
}

/* Everything: after the fonts or the desktop picture changed. */
static void repaint_all(void)
{
    appearance_glass();
    for (int i = MENU_INDIGO; i <= MENU_LABEL && proc_front() == 0; i++)  /* the Finder's menus */
        if (GetMenuHandle((int16_t)i))
            CalcMenuSize(GetMenuHandle((int16_t)i));
    DrawMenuBar();
    for (int k = 1; k <= WIN_LAST; k++)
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
    rect_t img = demo_image_rect(outer_of(w));
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    ui_blit(img.x, img.y + demo_rows_shown, PDEMO_W, done - demo_rows_shown,
            demo_buf + demo_rows_shown * PDEMO_W, PDEMO_W);
    SetPort(save);
    demo_rows_shown = done;
}

/* ---- Actions ------------------------------------------------------------------ */
static void system_restart(void)
{
    rescue_leaving();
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
    rescue_leaving();
    bootscreen_goodbye();
}

static void open_volume(void)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v) {
        info_card = true;           /* no volume: show the card itself */
        open_kind(WIN_VOLUME);
        return;
    }
    char path[40];
    ksnprintf(path, sizeof path, "/%s", v->name);
    files_open(path);
    zoom_from(icon_rect(SEL_SD));
    open_kind(WIN_FILES);
}

/* A message in an alert: the shorter box if it takes two lines or fewer. */
static bool fits_short(const char *msg)
{
    enum { LINE = 300 };                        /* the text's width in the template, less a little */
    char w[64];
    int x = 0, lines = 1, space = ui_text_width(" ");
    while (*msg) {
        int n = 0;
        while (*msg && *msg != ' ' && n < (int)sizeof w - 1)
            w[n++] = *msg++;
        w[n] = 0;
        while (*msg == ' ')
            msg++;
        int k = ui_text_width(w);
        if (x && x + space + k > LINE) {
            lines++;
            x = k;
        } else {
            x += (x ? space : 0) + k;
        }
    }
    return lines <= 2;
}

static void message(const char *msg, bool stop)
{
    Str255 t;
    c2pstr_copy(t, msg);
    ParamText(t, NULL, NULL, NULL);
    int16_t id = fits_short(msg) ? ALRT_SHORT : ALRT_ERROR;
    if (stop)
        StopAlert(id, NULL);
    else
        NoteAlert(id, NULL);
}

static void error_alert(const char *msg) { message(msg, true); }

/* Before Restart and Shut Down: applications are asked to quit (8k). */
static bool quit_applications(const char *what)
{
    char why[160], msg[220];
    if (proc_quit_all(why, sizeof why))
        return true;
    ksnprintf(msg, sizeof msg, "%s was cancelled: %s", what, why);
    kprintf("desktop: %s\n", msg);
    error_alert(msg);
    return false;
}

/* ---- Software Update (update.c) ---- */
static void put_in_place(enum update_what what)
{
    char v[16];
    settings_set("update.was", NINEFOLD_VERSION);       /* the next start says how it went */
    settings_set("update.failed", "");
    settings_save();
    bootscreen_installing(0, 0);
    if (update_apply(what, v, sizeof v, bootscreen_installing)) {
        settings_set("update.failed", "yes");
        settings_save();
    }
}

/* An update that was prepared goes in with any Restart or Shut Down. */
static bool install_ready(enum update_what what)
{
    static struct update_status s;
    update_get_status(&s);
    if (what == UPDATE_INSTALL && s.state != UPDATE_READY)
        return false;
    put_in_place(what);
    return true;
}

static void restart_now(void)
{
    clock_save();
    if (!install_ready(UPDATE_INSTALL))
        bootscreen_restarting();
    system_restart();
}

/* ---- the welcome and the login screen (1.9; welcome.c) ---- */
static void restart_now(void);
static void system_shutdown(void);
static void repaint_all(void);
static void dispatch(const EventRecord *e);
static void redraw_everything(void)             /* in the look just chosen */
{
    EventRecord e;
    for (int k = 1; k <= WIN_LAST; k++)
        refresh(k);
    repaint_all();
    while (GetNextEvent(updateMask | activMask, &e))
        dispatch(&e);
}
static int welcome_spots(struct welcome_spot *s, int cap)
{
    int n = 0;
    s[n++] = (struct welcome_spot){ R(2, 0, 34, MENU_H), "This is the Indigo Menu. It's the same\nwherever you are. Settings, little tools\nand the things you opened last." };
    s[n++] = (struct welcome_spot){ R(38, 0, 230, MENU_H), "These belong to whatever's in front.\nRight now, that's the desktop. And me." };
    if (icon_volume(SEL_SD))
        s[n++] = (struct welcome_spot){ icon_rect(SEL_SD), "Your disk. Double-click it, and the\nprograms and games are in Applications.\nCorner Shop in there has more." };
    if (vfs_volume_count())
        s[n++] = (struct welcome_spot){ icon_rect(SEL_WEB), "Ninefold Navigator, for the internet.\nThere are a lot of cats on it.\nNone of them as good." };
    s[n++] = (struct welcome_spot){ icon_rect(SEL_BIN), "The Bin. Drag things here when you've\nfinished with them. I also nap on it,\nso do mind." };
    if (ctlstrip_shown())
        s[n++] = (struct welcome_spot){ ctlstrip_rect(), "Sound, Wi-Fi, looks, sleep: the small\nthings, all in one strip." };
    s[n++] = (struct welcome_spot){ R(screen.w / 2 - 60, screen.h / 2 - 90, 0, 0), "And this is me. Click on me for\nconversation. Fish is under Special.\nThat's the whole tour. You did well." };
    return MIN(n, cap);
}
static const struct welcome_desk welcome_desk = { redraw_everything, welcome_spots };

static void log_in(bool locked)
{
    enum login_said w = login_run(locked);
    tab_forget();                           /* what was pressed there stays there */
    eventsrc_take_anything();
    if (w == LOGIN_RESTART)
        restart_now();
    if (w == LOGIN_SHUTDOWN) {
        clock_save();
        install_ready(UPDATE_INSTALL);
        system_shutdown();
    }
}
static void after_update(void);
static void begin(void)                         /* once, when the card has been read */
{
    if (welcome_due()) {
        welcome_run(&welcome_desk);
    } else {
        if (login_wanted(false))
            log_in(false);
        soundpanel_chime();
    }
    after_update();
}
static void saver_then(bool sleep)              /* and the password after it, if that is wanted */
{
    saver_run(sleep);
    if (login_wanted(true))
        log_in(true);
}

static void saver_act(int a)
{
    if (a == 1)
        refresh(WIN_SAVER);
    if (a == 2)
        saver_then(false);
}

static void update_act(enum update_act a)
{
    if (a == UPDATE_ACT_DRAW)
        refresh(WIN_UPDATE);
    if ((a == UPDATE_ACT_RESTART || a == UPDATE_ACT_SWITCH) && CautionAlert(ALRT_RESTART, NULL) == 1 && quit_applications("Restart")) {
        if (a == UPDATE_ACT_RESTART)
            restart_now();
        clock_save();
        install_ready(UPDATE_SWITCH);
        system_restart();
    }
}

/* A new refresh rate is on trial (panel.c): can anybody see it? */
static bool rate_asked;
static uint32_t rate_until;
static int rate_left;
static void rate_text(DialogPtr d)
{
    int16_t type;
    Handle h;
    Rect box;
    Str255 p;
    char t[200], sig[60] = "";
    if (fb_signal.w)
        ksnprintf(sig, sizeof sig, " The display now gets %u x %u at %u Hz.", fb_signal.w, fb_signal.h, (fb_signal.mhz + 500) / 1000);
    ksnprintf(t, sizeof t, "Does the picture look right?%s In %d second%s Ninefold goes back to the old refresh rate and restarts.",
              sig, rate_left, rate_left == 1 ? "" : "s");
    GetDialogItem(d, 3, &type, &h, &box);
    c2pstr_copy(p, t);
    SetDialogItemText(h, p);
}
static bool rate_filter(DialogPtr d, EventRecord *e, int16_t *item)
{
    (void)e;
    int left = (int)((int32_t)(rate_until - TickCount()) + 59) / 60;
    if (left <= 0) {
        *item = 1;
        return true;
    }
    if (left != rate_left) {
        rate_left = left;
        rate_text(d);
    }
    return false;
}
static void ask_rate(void)
{
    rate_asked = false;
    DialogPtr d = GetNewDialog(DLOG_RATE, 0, kFirstWindowOfClass);
    if (!d) {
        panel_trial_over(true);
        return;
    }
    int16_t item;
    rate_left = 30;                             /* a television takes some seconds over a new signal */
    rate_until = TickCount() + 30 * 60;
    rate_text(d);
    ShowWindow(d);
    do
        ModalDialog(rate_filter, &item);
    while (item != 1 && item != 2);
    DisposeDialog(d);
    if (!panel_trial_over(item == 2))
        restart_now();
}

static char update_said[220];           /* for idle() to show, once the desktop is up */
static bool update_said_no;

/* Once, at start-up. */
static void after_update(void)
{
    char v[16], was[16];
    char *const msg = update_said;
    enum { SAID = sizeof update_said };
    int r;
    if (update_finish(v, sizeof v, &r)) {               /* it was cut off: it is whole now */
        settings_set("update.failed", r ? "yes" : "");
        settings_save();
        bootscreen_restarting();
        system_restart();
    }
    int trial = panel_trial();
    if (trial == TRIAL_BACK) {
        bootscreen_restarting();
        system_restart();
    }
    rate_asked = trial == TRIAL_ASK;
    package_finish();                                   /* an application's installation */
    ksnprintf(was, sizeof was, "%s", settings_get("update.was", ""));
    if (!was[0])
        return;
    bool failed = settings_get("update.failed", "")[0];
    if (!failed)
        package_retired();
    settings_set("update.was", "");
    settings_set("update.failed", "");
    settings_save();
    if (failed)
        ksnprintf(msg, SAID, "The update couldn't be installed. Ninefold %s is as it was.", NINEFOLD_VERSION);
    else if (strcmp(was, NINEFOLD_VERSION))
        ksnprintf(msg, SAID, "This is now Ninefold %s. To return to %s, choose Software Update in the Indigo menu.", NINEFOLD_VERSION, was);
    else
        ksnprintf(msg, SAID, "The update to Ninefold %s is installed.", NINEFOLD_VERSION);
    update_said_no = failed;
}

/* Volumes came or went (a USB disk, a disk image): everything that
 * remembers volumes by number starts again. */
static void volumes_changed(void)
{
    static uint32_t seen = ~0u;
    if (vfs_generation() == seen)
        return;
    seen = vfs_generation();
    dt_reset();
    files_volumes_changed();
    if (icon_sel >= desk_icons() && icon_sel < SEL_DESK)
        desk_select(SEL_NONE);
    desk_rescan();                              /* the boot card may be new */
}

/* Navigator's icon, double-clicked. */
static void open_web_browser(void)
{
    char path[96], why[120], msg[200];
    if (!web_browser_path(path, sizeof path))
        return;
    if (!proc_running(path))
        zoom_from(icon_rect(SEL_WEB));
    if (proc_open(path, NULL, why, sizeof why)) {
        zoom_cancel();
        ksnprintf(msg, sizeof msg, "Ninefold Navigator can't be opened: %s.", why);
        error_alert(msg);
    }
}

/* Put Away / Eject / dragging to the Bin, for a volume on the desktop
 * (vfs index): unmount everything on its disk. */
static void eject_volume(int vol)
{
    struct vfs_volume *v = vfs_volume(vol);
    if (!v)
        return;
    char name[40], msg[200];
    ksnprintf(name, sizeof name, "%s", v->name);
    int r = storage_eject(vol);
    if (r == E_INVAL) {
        ksnprintf(msg, sizeof msg, "\"%s\" holds Ninefold and cannot be put away.", name);
        error_alert(msg);
    } else if (r == E_BUSY) {
        ksnprintf(msg, sizeof msg, "The disk \"%s\" could not be put away, because it contains items "
                  "that are in use.", name);
        error_alert(msg);
    } else if (r < 0) {
        ksnprintf(msg, sizeof msg, "The disk \"%s\" could not be put away: %s.", name, vfs_strerror(r));
        error_alert(msg);
    } else {
        kprintf("desktop: put away \"%s\"\n", name);
    }
    desk_select(SEL_NONE);
    volumes_changed();
    repaint_all();
}

/* The desktop volume selected, as a vfs index, or -1. */
static int selected_volume(void)
{
    return icon_sel >= SEL_VOL && icon_volume(icon_sel) ? icon_sel - SEL_VOL + 1 : -1;
}

/* File > Find: ask for some text, then show the first item whose name
 * holds it (Find Again: the next). */
static void files_opened(int k);
static void find(bool ask)
{
    char text[64];
    text[0] = 0;
    if (ask || !files_find_text()[0]) {
        DialogPtr d = GetNewDialog(DLOG_FIND, 0, kFirstWindowOfClass);
        if (!d) {
            kprintf("desktop: no 'DLOG' %d\n", DLOG_FIND);
            return;
        }
        enum { F_FIND = 1, F_CANCEL = 2, F_TEXT = 4 };
        int16_t type, item;
        Handle h;
        Rect box;
        Str255 p;
        GetDialogItem(d, F_TEXT, &type, &h, &box);
        c2pstr_copy(p, files_find_text());
        SetDialogItemText(h, p);
        SetDialogCancelItem(d, F_CANCEL);
        SelectDialogItemText(d, F_TEXT, 0, 32767);
        ShowWindow(d);
        do
            ModalDialog(NULL, &item);
        while (item != F_FIND && item != F_CANCEL);
        GetDialogItemText(h, p);
        DisposeDialog(d);
        if (item == F_CANCEL || !p[0])
            return;
        int n = p[0] < (int)sizeof text - 1 ? p[0] : (int)sizeof text - 1;
        memcpy(text, p + 1, (size_t)n);
        text[n] = 0;
    }
    if (text[0] && findpanel_look(text)) {      /* a list of them (1.8) */
        open_kind(WIN_FOUND);
        refresh(WIN_FOUND);
        return;
    }
    if (!wm_is_visible(wins[WIN_FILES]))
        open_volume();
    if (!wins[WIN_FILES])
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(wins[WIN_FILES]);
    bool found = files_find(outer_of(wins[WIN_FILES]), text[0] ? text : NULL);
    SetPort(save);
    SelectWindow(wins[WIN_FILES]);
    update_title(WIN_FILES);
    sync_controls(WIN_FILES);
    refresh(WIN_FILES);
    if (!found)
        SysBeep(1);
}

/* Something was clicked or typed in Found Items. */
static void any_act(int what);
static void found_act(int what)
{
    char path[800];
    if (what == 1)
        refresh(WIN_FOUND);
    if (what < 2 || !findpanel_path())
        return;
    ksnprintf(path, sizeof path, "%s", findpanel_path());
    enum win_kind kind;
    if (what == 2 && !files_open_path(path, &kind)) {
        files_opened(kind);
        if (!files_took_folder())
            return;
    } else {
        if (!wm_is_visible(wins[WIN_FILES]))
            open_volume();
        if (!wins[WIN_FILES])
            return;
        GrafPtr save;
        GetPort(&save);
        SetPort(wins[WIN_FILES]);
        files_show(outer_of(wins[WIN_FILES]), path);
        SetPort(save);
        files_opened(WIN_FILES);
    }
    open_kind(WIN_FILES);
}

/* Desktop Settings > Weather: which town is it? */
static void ask_weather(void)
{
    DialogPtr d = GetNewDialog(DLOG_WEATHER, 0, kFirstWindowOfClass);
    if (!d)
        return;
    int16_t type, item;
    Handle h;
    Rect box;
    Str255 p;
    GetDialogItem(d, NF_NAME, &type, &h, &box);
    c2pstr_copy(p, weather_town());
    SetDialogItemText(h, p);
    SetDialogCancelItem(d, NF_CANCEL);
    SelectDialogItemText(d, NF_NAME, 0, 32767);
    ShowWindow(d);
    do
        ModalDialog(NULL, &item);
    while (item != NF_CREATE && item != NF_CANCEL);
    GetDialogItemText(h, p);
    DisposeDialog(d);
    if (item == NF_CANCEL)
        return;
    char t[64];
    int n = MIN(p[0], (int)sizeof t - 1);
    memcpy(t, p + 1, (size_t)n);
    t[n] = 0;
    if (strcmp(t, weather_town()))
        weather_set_town(t);
}

/* File > New Folder: ask for a name, then make the folder in the folder
 * the Files window shows. */
static void new_folder(void)
{
    if (!wm_is_visible(wins[WIN_FILES]))
        open_volume();
    if (!wm_is_visible(wins[WIN_FILES]))
        return;
    DialogPtr d = GetNewDialog(DLOG_NEW_FOLDER, 0, kFirstWindowOfClass);
    if (!d) {
        kprintf("desktop: no 'DLOG' %d\n", DLOG_NEW_FOLDER);
        return;
    }
    SetDialogCancelItem(d, NF_CANCEL);
    SelectDialogItemText(d, NF_NAME, 0, 32767);
    ShowWindow(d);
    for (;;) {
        int16_t item;
        do
            ModalDialog(NULL, &item);
        while (item != NF_CREATE && item != NF_CANCEL);
        if (item == NF_CANCEL)
            break;
        int16_t type;
        Handle h;
        Rect box;
        Str255 p;
        GetDialogItem(d, NF_NAME, &type, &h, &box);
        GetDialogItemText(h, p);
        char name[256];
        int n = p[0];
        for (int i = 0; i < n; i++)
            name[i] = (char)p[1 + i];
        name[n] = 0;
        const char *bad = NULL;
        if (!n)
            bad = "Please type a name for the new folder.";
        for (int i = 0; i < n && !bad; i++)
            if (name[i] == '/' || name[i] == ':' || name[i] == '\\')
                bad = "A folder name can't contain \"/\", \":\" or \"\\\".";
        if (!bad && n > 64)
            bad = "That name is too long.";
        int err = bad ? 0 : files_new_folder(name);
        if (err) {
            static char m[256];
            bool mild;                          /* files.c has the words for it */
            if (!files_take_alert(m, sizeof m, &mild))
                ksnprintf(m, sizeof m, "The folder \"%s\" could not be made: %s.", name, vfs_strerror(err));
            bad = m;
        }
        if (!bad)
            break;
        error_alert(bad);
        SelectDialogItemText(d, NF_NAME, 0, 32767);
    }
    DisposeDialog(d);
    update_title(WIN_FILES);
    refresh(WIN_FILES);
}

static void files_opened(int k);
static void open_selection(void);
static bool peek(void);
static void open_desk_item(int k);
static void bin_desk_item(int k);
static bool finder_folder(int gx, int gy, char *dir, int cap);
static void repaint_icons(void);

/* Call fn(arg) with the Files window's port current. */
static void with_files_port(void (*fn)(bool), bool arg)
{
    GrafPtr save;
    GetPort(&save);
    if (wins[WIN_FILES])
        SetPort(wins[WIN_FILES]);
    fn(arg);
    SetPort(save);
}

/* Emptied, the Bin jumps for joy (1.8): it squats, leaps, and lands on a
 * squashed foot, twice and a little. Only its picture moves, over the rest;
 * its name stays. Not if a window lies over it. */
static void bounce_bin(void)
{
    enum { ROOM = 56, W = 64, H = 48 + ROOM, TIME = 1010000 };
    int n = icon_side(), deep = n + ROOM;
    static uint32_t px[W * H];
    static struct icon32 *cache;
    const struct icon32 *ic = rom_icon(IC_BIN_EMPTY, &cache);
    rect_t r = icon_rect(SEL_BIN);
    if (!ic || !zoom_smooth() || FindWindow((Point){ (int16_t)(r.y + 16), (int16_t)(r.x + r.w / 2) }, &(WindowPtr){ 0 }) != inDesk)
        return;
    bin_away = true;
    repaint_icons();
    uint64_t t0 = timer_us();
    for (int t; (t = (int)((timer_us() - t0) / (uint64_t)zoom_slow())) < TIME; ) {
        /* each hop: how long (ms) and how high */
        static const struct { int ms, up; } hop[] = { { 110, 0 }, { 440, 46 }, { 300, 18 }, { 160, 5 } };
        int ms = t / 1000, k = 0, up = 0, fat = 0;      /* fat: 1/64 wider and lower */
        while (k < 4 && ms >= hop[k].ms)
            ms -= hop[k++].ms;
        if (!k) {
            fat = 14 * ms / hop[0].ms;                  /* squatting */
        } else if (k < 4) {
            int n = hop[k].ms, x = 2 * ms - n;
            up = hop[k].up - hop[k].up * x / n * x / n;
            fat = up < 6 ? (6 - up) * hop[k].up / 26 : -MIN(up / 8, 5);
        }
        int w = n * (64 + fat) / 64, h = n * (64 - fat) / 64;
        const uint32_t *face = icon_face(ic, false);
        memset(px, 0, sizeof px);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                uint32_t c = face[y * n / h * n + x * n / w];
                int yy = deep - up - h + y, xx = (W - w) / 2 + x;
                if (c != ICON_CLEAR && yy >= 0 && yy < H && xx >= 0 && xx < W)
                    px[yy * W + xx] = (255 - (c >> 24)) << 24 | (c & 0xffffff);
            }
        gfx_fly_set(px, R(r.x + r.w / 2 - W / 2, r.y - ROOM, W, deep));
        gfx_present();
        delay_us(12000);
    }
    gfx_fly_set(NULL, R(0, 0, 0, 0));
    bin_away = false;
    repaint_icons();
}

/* Special > Empty Bin: ask, then delete what is in the Bins. */
static void empty_bin(void)
{
    int n = files_bin_count();
    if (n <= 0)
        return;
    char a[32];
    Str255 p0, p1;
    ksnprintf(a, sizeof a, n == 1 ? "1 item" : "%d items", n);
    c2pstr_copy(p0, a);
    c2pstr_copy(p1, n == 1 ? "it" : "them");
    ParamText(p0, p1, NULL, NULL);
    if (CautionAlert(ALRT_EMPTY_BIN, NULL) != 1)
        return;
    int r = files_empty_bin();
    snd_ui(SND_UI_BIN);
    if (r) {
        char m[100];
        ksnprintf(m, sizeof m, "Some items could not be removed: %s.", vfs_strerror(r));
        error_alert(m);
    }
    repaint_icons();
    if (wins[WIN_FILES]) {
        sync_controls(WIN_FILES);
        refresh(WIN_FILES);
        if (wm_is_visible(wins[WIN_FILES]))
            do_update(wins[WIN_FILES]);         /* what the alert covered, before anything jumps */
    }
    if (!r)
        bounce_bin();
}

static void adjust_menus(void)
{
    MenuHandle hm = GetMenuHandle(MENU_HELP);
    if (hm) {
        Str255 t;
        c2pstr_copy(t, balloon_on() ? "Hide Balloons" : "Show Balloons");
        SetMenuItemText(hm, I_BALLOONS, t);
    }
    MenuHandle f = GetMenuHandle(MENU_FILE);
    if (!f)
        return;
    if (FrontWindow())
        EnableItem(f, I_CLOSE);
    else
        DisableItem(f, I_CLOSE);
    bool can = kind_of(FrontWindow()) == WIN_FILES && files_has_selection();
    if (can) {
        EnableItem(f, I_DUPLICATE);
        EnableItem(f, I_MAKE_ALIAS);
        EnableItem(f, I_MOVE_TO_BIN);
    } else {
        DisableItem(f, I_DUPLICATE);
        DisableItem(f, I_MAKE_ALIAS);
        DisableItem(f, I_MOVE_TO_BIN);
    }
    if (files_find_text()[0])
        EnableItem(f, I_FIND_AGAIN);
    else
        DisableItem(f, I_FIND_AGAIN);
    if (kind_of(FrontWindow()) != WIN_FILES && selected_desk_item() >= 0)
        EnableItem(f, I_MOVE_TO_BIN);           /* an item on the desktop */
    bool desk_vol = selected_volume() >= 0 && kind_of(FrontWindow()) != WIN_FILES;
    if ((can && files_showing_bin()) || desk_vol)
        EnableItem(f, I_PUT_AWAY);
    else
        DisableItem(f, I_PUT_AWAY);
    MenuHandle sp = GetMenuHandle(MENU_SPECIAL);
    if (sp) {
        if (files_bin_count() > 0)
            EnableItem(sp, I_EMPTY_BIN);
        else
            DisableItem(sp, I_EMPTY_BIN);
        if (selected_volume() >= 0)
            EnableItem(sp, I_EJECT);
        else
            DisableItem(sp, I_EJECT);
    }
    if (sp) {
        CheckItem(sp, I_PET, pet_on());
        CheckItem(sp, I_TALK, pet_on() && pet_talks());
        CheckItem(sp, I_EYES, eyes_on());
        MenuHandle side = GetMenuHandle(MENU_WIDGETS);
        for (int k = -1; side && k < CARDS; k++)
            CheckItem(side, (int16_t)(k + 2), k < 0 ? widget_on() : card_on(k));
        CheckItem(sp, I_XMAS, christmas_on());
    }
    MenuHandle v = GetMenuHandle(MENU_VIEW);
    if (v) {
        bool win = kind_of(FrontWindow()) == WIN_FILES && !desk_clicked;
        Str255 cu;
        c2pstr_copy(cu, win ? "Clean Up Window" : "Clean Up Desktop");
        SetMenuItemText(v, I_CLEAN_UP, cu);
        if (win && files_get_view() != FILES_ICONS)
            DisableItem(v, I_CLEAN_UP);         /* a list is always tidy */
        else
            EnableItem(v, I_CLEAN_UP);
        CheckItem(v, I_AS_ICONS, files_get_view() == FILES_ICONS);
        CheckItem(v, I_AS_LIST, files_get_view() == FILES_LIST);
        if (kind_of(FrontWindow()) == WIN_FILES && files_has_selection())
            EnableItem(v, I_PEEK);
        else
            DisableItem(v, I_PEEK);
        for (int i = I_BY_NAME; i <= I_BY_KIND; i++)    /* the menu's order is the enum's */
            CheckItem(v, (int16_t)i, (int)files_get_sort() == i - I_BY_NAME);
    }
    MenuHandle ed = GetMenuHandle(MENU_EDIT);
    if (ed) {
        const char *un = files_undo_name();
        Str255 t;
        c2pstr_copy(t, un ? un : "Undo");
        SetMenuItemText(ed, I_UNDO, t);
        if (un)
            EnableItem(ed, I_UNDO);
        else
            DisableItem(ed, I_UNDO);
        if (kind_of(FrontWindow()) == WIN_FILES)
            EnableItem(ed, I_SELECT_ALL);
        else
            DisableItem(ed, I_SELECT_ALL);
        bool files_front = kind_of(FrontWindow()) == WIN_FILES && !files_renaming();
        bool picked = files_front && files_has_selection();
        for (int i = I_CUT; i <= I_COPY; i++)
            if (picked)
                EnableItem(ed, (int16_t)i);
            else
                DisableItem(ed, (int16_t)i);
        if (files_front && files_can_paste())
            EnableItem(ed, I_PASTE);
        else
            DisableItem(ed, I_PASTE);
    }
    MenuHandle lm = GetMenuHandle(MENU_LABEL);
    if (lm) {
        bool on = kind_of(FrontWindow()) == WIN_FILES && !files_renaming() && files_has_selection();
        for (int i = I_LABEL_NONE; i < I_LABEL_FIRST + 7; i++)
            if (i == I_LABEL_NONE + 1)
                continue;                       /* the separator */
            else if (on)
                EnableItem(lm, (int16_t)i);
            else
                DisableItem(lm, (int16_t)i);
        int lab = on ? files_selection_label() : -1;
        CheckItem(lm, I_LABEL_NONE, lab == 0);
        for (int i = 1; i < 8; i++)
            CheckItem(lm, (int16_t)(I_LABEL_FIRST + i - 1), lab == i);
    }
}

static void toggle_eyes(void)
{
    eyes_set_on(!eyes_on());
    mm_hooks.right_margin = (int16_t)(136 + (eyes_on() ? EYES_W : 0));
    DrawMenuBar();
}

/* The clock on the desktop (1.8; src/ui/widget.c): r is where it was, too. */
static void repaint_widget(rect_t was);
static void widgets_menu(void)
{
    MenuHandle sp = GetMenuHandle(MENU_SPECIAL), m = NewMenu(MENU_WIDGETS, (const uint8_t *)"\001w");
    if (!sp || !m)
        return;
    Str255 t;
    c2pstr_copy(t, "Clock and Weather");
    for (int k = 0;; k++) {
        AppendMenu(m, t);
        if (k == CARDS)
            break;
        c2pstr_copy(t, card_name(k));
    }
    InsertMenu(m, -1);
    SetItemCmd(sp, I_CLOCK, hMenuCmd);
    SetItemMark(sp, I_CLOCK, MENU_WIDGETS);
}
static void repaint_widget(rect_t was)
{
    rect_t r = widget_rect();
    RgnHandle a = NewRgn(), b = NewRgn();
    SetRectRgn(a, (int16_t)was.x, (int16_t)was.y, (int16_t)(was.x + was.w), (int16_t)(was.y + was.h));
    SetRectRgn(b, (int16_t)r.x, (int16_t)r.y, (int16_t)(r.x + r.w), (int16_t)(r.y + r.h));
    UnionRgn(a, b, a);
    PaintOne(0, a);
    DisposeRgn(b);
    DisposeRgn(a);
}

/* File > Get Info: the item selected, in the window or on the desktop; else
 * the folder in the window, else the start-up disk. */
static void get_info(void)
{
    char path[340];
    struct vfs_volume *v = icon_volume(icon_sel);
    bool ok;
    if (kind_of(FrontWindow()) == WIN_FILES)
        ok = files_info_selection();
    else if (selected_desk_item() >= 0)
        ok = desk_path(selected_desk_item(), path, sizeof path) && files_info_set(path);
    else {
        if (!v)
            v = vfs_volume(0);
        ksnprintf(path, sizeof path, "/%s", v ? v->name : "");
        ok = v && files_info_set(path);
    }
    info_card = !ok || (em_modifiers() & optionKey);
    open_kind(WIN_VOLUME);
    update_title(WIN_VOLUME);
    refresh(WIN_VOLUME);
}

/* The Special menu with Option held: the tools for trying the machine out. */
static void special_extras(bool on)
{
    MenuHandle m = GetMenuHandle(MENU_SPECIAL);
    if (!m)
        return;
    int n = CountMenuItems(m);
    if (on && n == I_SHUTDOWN) {
        AppendMenu(m, (const uint8_t *)"\x38(-;CPU Monitor;Memory Test;Parallel Demo;QuickDraw Demo");
    } else if (!on) {
        for (; n > I_SHUTDOWN; n--)
            DeleteMenuItem(m, (int16_t)n);
    }
}

static void do_command(int32_t choice)
{
    int id = choice >> 16, item = choice & 0xffff;
    if (id && item)
        snd_ui(SND_UI_MENU);
    if (!id || ami_choose(choice))
        return;
    kprintf("menu: %d, item %d\n", id, item);
    HiliteMenu(0);                      /* before any dialog comes up */
    if (files_renaming()) {             /* a command ends an edit of a name */
        with_files_port(files_rename_end, true);
        refresh(WIN_FILES);
    }
    switch (id) {
    case MENU_INDIGO:                           /* (the rest of it is indigomenu.c's) */
        open_kind(WIN_ABOUT);
        break;
    case MENU_FILE:
        if (item == I_NEW_FOLDER) {
            new_folder();
        } else if (item == I_OPEN) {
            if (kind_of(FrontWindow()) == WIN_FILES)
                open_selection();
            else if (selected_desk_item() >= 0)
                open_desk_item(selected_desk_item());
            else
                open_volume();
        } else if (item == I_OPEN_VOLUME) {
            open_volume();
        } else if (item == I_GET_INFO) {
            get_info();
        } else if (item == I_DUPLICATE && kind_of(FrontWindow()) == WIN_FILES) {
            GrafPtr save;
            GetPort(&save);
            SetPort(FrontWindow());
            files_duplicate(outer_of(FrontWindow()));
            SetPort(save);
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
        } else if (item == I_MAKE_ALIAS && kind_of(FrontWindow()) == WIN_FILES) {
            files_make_alias();
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
        } else if (item == I_FIND || item == I_FIND_AGAIN) {
            find(item == I_FIND);
        } else if (item == I_MOVE_TO_BIN && kind_of(FrontWindow()) != WIN_FILES && selected_desk_item() >= 0) {
            bin_desk_item(selected_desk_item());
        } else if (item == I_MOVE_TO_BIN && kind_of(FrontWindow()) == WIN_FILES) {
            files_move_to_bin();
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
            repaint_icons();
        } else if (item == I_PUT_AWAY && kind_of(FrontWindow()) != WIN_FILES && selected_volume() >= 0) {
            eject_volume(selected_volume());
        } else if (item == I_PUT_AWAY && kind_of(FrontWindow()) == WIN_FILES) {
            files_put_away();
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
            repaint_icons();
        } else if (item == I_CLOSE && FrontWindow()) {
            close_window(FrontWindow());
        }
        break;
    case MENU_EDIT:
        if (item == I_UNDO && files_undo_name()) {
            files_undo();
            update_title(WIN_FILES);
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
            desk_rescan();
            repaint_icons();
        } else if (item == I_SELECT_ALL && kind_of(FrontWindow()) == WIN_FILES) {
            files_select_all();
            refresh(WIN_FILES);
        } else if ((item == I_CUT || item == I_COPY) && kind_of(FrontWindow()) == WIN_FILES && !files_renaming()) {
            files_copy_items(item == I_CUT);
            refresh(WIN_FILES);
        } else if (item == I_PASTE && kind_of(FrontWindow()) == WIN_FILES && !files_renaming()) {
            GrafPtr save;
            GetPort(&save);
            SetPort(FrontWindow());
            files_paste(outer_of(FrontWindow()));
            SetPort(save);
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
            repaint_icons();
        }
        break;
    case MENU_VIEW:
        if (item == I_PEEK) {
            peek();
        } else if (item == I_CLEAN_UP) {
            WindowPtr fw = FrontWindow();
            if (fw && kind_of(fw) == WIN_FILES && !desk_clicked) {
                files_clean_up(outer_of(fw));
                sync_controls(WIN_FILES);
                refresh(WIN_FILES);
            } else {                            /* the desktop: everything back in its column */
                char path[256];
                iconpos_forget("/.desktop");
                for (int k = 0; k < ndesk; k++)
                    if (desk_path(k, path, sizeof path))
                        iconpos_forget(path);
                iconpos_save();
                desk_layout();
            }
            repaint_desktop();
        } else if (item >= I_BY_NAME && item <= I_BY_KIND) {
            files_arrange((enum files_sort)(item - I_BY_NAME));
            if (wins[WIN_FILES]) {
                sync_controls(WIN_FILES);
                refresh(WIN_FILES);
            }
        } else if (item == I_AS_ICONS || item == I_AS_LIST) {
            files_set_view(item == I_AS_ICONS ? FILES_ICONS : FILES_LIST);
            if (wins[WIN_FILES]) {
                sync_controls(WIN_FILES);
                refresh(WIN_FILES);
            }
        }
        break;
    case MENU_WIDGETS:
        if (item == 1)
            widget_set_on(!widget_on());
        else if (item - 2 < CARDS)
            card_set_on(item - 2, !card_on(item - 2));
        repaint_widget(R(0, MENU_H, screen.w, screen.h - MENU_H));
        break;
    case MENU_SPECIAL:
        switch (item) {
        case I_EJECT:
            if (selected_volume() >= 0)
                eject_volume(selected_volume());
            break;
        case I_EMPTY_BIN:
            empty_bin();
            break;
        case I_MEMTEST:
        {
            HiliteMenu(0);
            uint64_t t0 = timer_us();
            bool one = memtest_run(), all = memtest_run_smp();
            char said[160];
            ksnprintf(said, sizeof said, one && all ? "The memory test passed, with one processor and then with all %d (%lu ms)."
                      : "The memory test failed. The file ninefold/log.txt says more. (%d processors, %lu ms.)",
                      cpus_online(), (timer_us() - t0) / 1000);
            refresh(WIN_ABOUT);
            message(said, !(one && all));
        }
            break;
        case I_CPU:      open_kind(WIN_CPU); break;
        case I_PDEMO:    demo_begin(); break;
        case I_QDDEMO:   open_kind(WIN_QD); break;
        case I_PET:      pet_set_on(!pet_on()); break;
        case I_FISH:     pet_feed(); break;
        case I_TALK:
            if (!pet_on())
                pet_set_on(true), pet_set_talks(true);
            else
                pet_set_talks(!pet_talks());
            break;
        case I_EYES:     toggle_eyes(); break;
        case I_XMAS:     christmas_set_on(!christmas_on()); break;
        case I_LOCK:
            HiliteMenu(0);
            log_in(true);
            break;
        case I_LOGOUT:
            HiliteMenu(0);
            if (quit_applications("Log Out")) {
                while (FrontWindow())           /* nobody sees what was open */
                    close_window(FrontWindow());
                snd_ui(SND_UI_MENU);
                log_in(false);
                soundpanel_chime();
            }
            break;
        case I_SLEEP:
            HiliteMenu(0);
            saver_then(true);
            break;
        case I_RESTART:
            if (CautionAlert(ALRT_RESTART, NULL) == 1 && quit_applications("Restart")) {
                restart_now();
            }
            break;
        case I_SHUTDOWN:
        {
            int what = CautionAlert(ALRT_SHUTDOWN, NULL);
            if (what == SD_SHUT_DOWN && quit_applications("Shut Down")) {
                clock_save();
                install_ready(UPDATE_INSTALL);
                system_shutdown();
            } else if (what == SD_RESTART && quit_applications("Restart")) {
                restart_now();
            } else if (what == SD_SLEEP) {
                saver_then(true);
            }
        }
            break;
        }
        break;
    case MENU_HELP:
        if (item == I_BALLOONS)
            balloon_set_on(!balloon_on());
        else if (item == I_TOUR)
            welcome_tour(&welcome_desk);
        else
            open_kind(WIN_HELP);
        break;
    case MENU_LABEL:
        if (kind_of(FrontWindow()) == WIN_FILES && !files_renaming() &&
            (item == I_LABEL_NONE || item >= I_LABEL_FIRST)) {
            files_set_label(item == I_LABEL_NONE ? 0 : item - I_LABEL_FIRST + 1);
            refresh(WIN_FILES);
        }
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

/* A click in a control; false if there was none. */
static bool control_click(WindowPtr w, Point global)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    Point lp = global;
    GlobalToLocal(&lp);
    ControlHandle c;
    int16_t part = FindControl(lp, w, &c);
    if (part) {
        int kind = kind_of(w);
        if (c == sbar[kind]) {
            TrackControl(c, lp, scroll_action);
        } else if (kind == WIN_DESKSET && TrackControl(c, lp, NULL)) {
            if (panel_set_mode((int)GetControlReference(c))) {
                repaint_desktop();
                sync_controls(WIN_DESKSET);
                refresh(WIN_DESKSET);           /* the preview */
            }
        }
    }
    SetPort(save);
    return part != 0;
}

/* Peek (0.94): the space bar shows what the selected item holds, the
 * arrow keys go on to the next one, the space bar again puts it away. */
static bool peeking;
static bool peek(void)
{
    enum win_kind k = files_peek();
    if (k == WIN_NONE)
        return false;
    open_viewer(k);
    peeking = true;
    return true;
}
static bool peek_key(int kind, int c, int arrow)        /* true: it was for Peek */
{
    if (!peeking || (kind != WIN_TEXT && kind != WIN_PICTURE))
        return peeking = false;
    if (c == ' ' || c == 0x1b) {
        close_window(FrontWindow());
        if (wm_is_visible(wins[WIN_FILES]))
            SelectWindow(wins[WIN_FILES]);
        peeking = false;
        return true;
    }
    if (arrow < 0 || !wins[WIN_FILES] || !wm_is_visible(wins[WIN_FILES]))
        return false;
    files_arrow(outer_of(wins[WIN_FILES]), arrow);
    sync_controls(WIN_FILES);
    refresh(WIN_FILES);
    peek();
    return true;
}

/* After the Files window opened something. */
static void files_opened(int k)
{
    update_title(WIN_FILES);
    sync_controls(WIN_FILES);
    refresh(WIN_FILES);
    peeking = false;
    if (k == WIN_TEXT || k == WIN_PICTURE)
        open_viewer(k);
}

/* File > Open and its keys: what is selected, wherever the pointer is. */
static void open_selection(void)
{
    rect_t b, f = outer_of(wins[WIN_FILES]);
    Rect c;
    if (files_selected_box(f, &b)) {
        wm_content_rect(wins[WIN_FILES], &c);
        zoom_from(R(c.left + b.x - (f.x + 6), c.top + b.y - (f.y + TITLE_H + 2), b.w, b.h));
    }
    files_opened(files_open_selection());
}

/* After a mouse-down at `p` (local to w): does the mouse move more than
 * a few pixels before the button comes up? Then it is a drag. */
static bool drag_begins(WindowPtr w, Point p)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    bool drag = false;
    EventRecord e;
    while (StillDown()) {
        Point q;
        GetMouse(&q);
        if (ABS(q.h - p.h) > 3 || ABS(q.v - p.v) > 3) {
            drag = true;
            break;
        }
        WaitNextEvent(0, &e, 1, 0);
    }
    SetPort(save);
    return drag;
}

/* A selection rectangle, from an empty place in a Files window to where
 * the mouse comes up (p: local); the window is redrawn as it goes. */
static void marquee(WindowPtr w, rect_t r, Point p)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    bool extend = (em_modifiers() & (shiftKey | cmdKey)) != 0;
    Point last = p;
    EventRecord e;
    while (StillDown()) {
        Point q;
        GetMouse(&q);
        if (q.h != last.h || q.v != last.v) {
            last = q;
            files_marquee_to(r, q.h, q.v, extend);
            redraw_now(w);
        }
        WaitNextEvent(0, &e, 1, 0);
    }
    files_marquee_end();
    SetPort(save);
    refresh(WIN_FILES);
}

static void drawer_click(WindowPtr w, rect_t c, Point p, Point gp, uint32_t when);
static MenuHandle pop_menu(const char *const *items, int n, int check);

static void content_click(WindowPtr w, Point p, uint32_t when)
{
    int kind = kind_of(w);
    rect_t r = outer_of(w);
    if (control_click(w, p))
        return;
    GrafPtr save;
    Point gp = p;
    GetPort(&save);
    SetPort(w);
    GlobalToLocal(&p);                      /* the content functions work locally */
    SetPort(save);
    switch (kind) {
    case WIN_ABOUT:
        about_click(r, p.h, p.v);
        refresh(WIN_ABOUT);
        break;
    case WIN_FILES: {
        if (files_renaming()) {
            bool in_box = files_rename_click(p.h, p.v, false);
            refresh(WIN_FILES);
            if (in_box)
                break;
        }
        int k = files_click(r, p.h, p.v, when);
        if (k == WIN_FILES && files_can_drag(r, p.h, p.v)) {
            refresh(WIN_FILES);                 /* show the selection before it moves */
            redraw_now(w);
            if (drag_begins(w, p)) {
                k = files_drag(r, p.h, p.v, gp.h - p.h, gp.v - p.v);
                desk_rescan();                  /* dropped on the desktop? */
                repaint_tabs();                 /* or a new drawer */
                repaint_icons();                /* the Bin may be full now */
            } else {
                files_click_up();
            }
        } else if (k == WIN_FILES && files_marquee_begin(r, p.h, p.v)) {
            marquee(w, r, p);
        }
        files_opened(k);
        break;
    }
    case WIN_PICTURE:
        if (viewer_click_picture(r, p.h, p.v) == WIN_DESKSET) {
            repaint_desktop();
            refresh(WIN_DESKSET);
        }
        refresh(WIN_PICTURE);
        break;
    case WIN_DESKSET:
        if (rect_contains(panel_weather_rect(r), p.h, p.v)) {
            ask_weather();
            refresh(WIN_DESKSET);
            break;
        }
        if (rect_contains(panel_size_rect(r), p.h, p.v)) {     /* the pop-up menu: its choice over the box */
            static char name[12][32];
            const char *items[12];
            int n = MIN(panel_sizes(), 12), now = panel_size();
            for (int i = 0; i < n; i++)
                items[i] = panel_size_name(i, name[i], sizeof name[i]);
            rect_t b = panel_size_rect(r);
            int32_t got = PopUpMenuSelect(pop_menu(items, n, now + 1), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h),
                                          (int16_t)MAX(now + 1, 1));
            if (got & 0xffff)
                panel_set_size((got & 0xffff) - 1);
            refresh(WIN_DESKSET);
            break;
        }
        if (rect_contains(panel_rate_rect(r), p.h, p.v)) {
            static char name[8][32];
            const char *items[8];
            int n = MIN(panel_rates(), 8), now = panel_rate();
            for (int i = 0; i < n; i++)
                items[i] = panel_rate_name(i, name[i], sizeof name[i]);
            rect_t b = panel_rate_rect(r);
            int32_t got = PopUpMenuSelect(pop_menu(items, n, now + 1), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h),
                                          (int16_t)MAX(now + 1, 1));
            if (got & 0xffff)
                panel_set_rate((got & 0xffff) - 1);
            refresh(WIN_DESKSET);
            break;
        }
        if (panel_click(r, p.h, p.v)) {
            repaint_desktop();
            refresh(WIN_DESKSET);
        }
        break;
    case WIN_KEYBOARD:
        if (kbdpanel_click(r, p.h, p.v))
            refresh(WIN_KEYBOARD);
        break;
    case WIN_APPEARANCE:
        if (rect_contains(appearpanel_font_rect(r), p.h, p.v)) {
            const char *items[16];
            int n = MIN(fm_sysfont_count(), 16), now = fm_sysfont_index() + 1;
            for (int i = 0; i < n; i++)
                items[i] = fm_sysfont_name(i);
            rect_t b = appearpanel_font_rect(r);
            int32_t got = PopUpMenuSelect(pop_menu(items, n, now), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h), (int16_t)now);
            appearpanel_font((got & 0xffff) - 1);
            repaint_all();
            break;
        }
        if (appearpanel_click(r, p.h, p.v)) {
            sync_controls(WIN_DESKSET);         /* the theme may have set a picture */
            repaint_all();                      /* new colours everywhere */
        }
        break;
    case WIN_SOUND:
        if (soundpanel_click(r, p.h, p.v))
            refresh(WIN_SOUND);
        break;
    case WIN_NETWORK:
        if (rect_contains(netpanel_how_rect(r), p.h, p.v)) {
            static const char *const how[] = { "Using DHCP", "Manually" };
            rect_t b = netpanel_how_rect(r);
            int now = netpanel_manual() ? 2 : 1;
            int32_t got = PopUpMenuSelect(pop_menu(how, 2, now), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h), (int16_t)now);
            if (got & 0xffff)
                netpanel_set_manual((got & 0xffff) == 2);
            refresh(WIN_NETWORK);
            break;
        }
        if (netpanel_click(r, p.h, p.v))
            refresh(WIN_NETWORK);
        break;
    case WIN_SHARING:
        if (sharepanel_click(r, p.h, p.v))
            refresh(WIN_SHARING);
        break;
    case WIN_PADS: {
        const char *items[24];
        rect_t b;
        int now, n = padpanel_popup(r, p.h, p.v, items, &b, &now);
        if (n) {
            int32_t got = PopUpMenuSelect(pop_menu(items, n, now + 1), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h), (int16_t)MAX(now + 1, 1));
            if (got & 0xffff)
                padpanel_chose((got & 0xffff) - 1);
            refresh(WIN_PADS);
        } else if (padpanel_click(r, p.h, p.v)) {
            refresh(WIN_PADS);
        }
        break;
    }
    case WIN_FOUND: {
        static uint32_t before;
        uint32_t t = TickCount();
        bool twice = t - before <= GetDblTime();
        before = t;
        found_act(findpanel_click(r, p.h, p.v, twice));
        break;
    }
    case WIN_ANYTHING:
        any_act(anypanel_click(r, p.h, p.v));
        break;
    case WIN_BLUETOOTH: {
        static uint32_t before;
        uint32_t t = TickCount();
        bool twice = t - before <= GetDblTime();
        before = t;
        if (btpanel_click(r, p.h, p.v, twice))
            refresh(WIN_BLUETOOTH);
        break;
    }
    case WIN_WIFI:
        if (wifipanel_click(r, p.h, p.v))
            refresh(WIN_WIFI);
        break;
    case WIN_CHOOSER:
        if (chooser_click(r, p.h, p.v))
            refresh(WIN_CHOOSER);
        break;
    case WIN_SAVER:
        if (rect_contains(saverpanel_when(r), p.h, p.v)) {
            rect_t b = saverpanel_when(r);
            int n, now;
            const char *const *times = saverpanel_times(&n, &now);
            int32_t got = PopUpMenuSelect(pop_menu(times, n, now + 1), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h), (int16_t)(now + 1));
            if (got & 0xffff)
                saverpanel_set_time((got & 0xffff) - 1);
            refresh(WIN_SAVER);
            break;
        }
        saver_act(saverpanel_click(r, p.h, p.v));
        break;
    case WIN_UPDATE:
        update_act(updatepanel_click(r, p.h, p.v));
        break;
    case WIN_FORCE:
        if (forcequit_click(r, p.h, p.v))
            refresh(WIN_FORCE);
        break;
    case WIN_DRAWER:
        drawer_click(w, window_content(r), p, gp, when);
        break;
    case WIN_LAUNCHER: {                        /* one click opens (0.72) */
        int b = launcher_hit(r, p.h, p.v);
        if (b < 0)
            break;
        bool in = true;
        launcher_press(b);
        redraw_now(w);
        while (StillDown()) {
            Point q;
            GrafPtr sv;
            GetPort(&sv);
            SetPort(w);
            GetMouse(&q);
            SetPort(sv);
            bool now = launcher_hit(r, q.h, q.v) == b;
            if (now != in) {
                in = now;
                launcher_press(in ? b : -1);
                redraw_now(w);
            }
        }
        launcher_press(-1);
        redraw_now(w);
        const char *path = launcher_path(b);
        if (in && path)
            proc_request_open(path);            /* as the Indigo menu's items open */
        break;
    }
    case WIN_DATETIME: {
        bool redraw;
        if (rect_contains(datepanel_zone(r), p.h, p.v)) {
            const char *items[48];
            rect_t b = datepanel_zone(r);
            int n = MIN(zone_count(), 48), now = clock_zone();
            for (int i = 0; i < n; i++)
                items[i] = zone_name(i);
            int32_t got = PopUpMenuSelect(pop_menu(items, n, now + 1), (int16_t)(b.y + gp.v - p.v), (int16_t)(b.x + gp.h - p.h), (int16_t)(now + 1));
            if (got & 0xffff)
                clock_set_zone((got & 0xffff) - 1);
            draw_clock();
            refresh(WIN_DATETIME);
            break;
        }
        if (datepanel_click(r, p.h, p.v, &redraw))
            draw_clock();
        if (redraw)
            refresh(WIN_DATETIME);
        break;
    }
    }
}

int desktop_drop_target(int gx, int gy, char *dir, int cap)
{
    WindowPtr w;
    int part = FindWindow((Point){ (int16_t)gy, (int16_t)gx }, &w);
    if (part == inContent && kind_of(w) == WIN_DRAWER) {    /* a folder in the open drawer, else the drawer's */
        rect_t c = drawer_rect();
        int k = drawer_item_at(c, gx, gy);
        if (!drawer_item_folder(k) || !drawer_item_path(k, dir, cap))
            ksnprintf(dir, (size_t)cap, "%s", drawers_path(drawer_showing()));
        return DROP_DESKTOP;
    }
    if (part != inDesk)
        return DROP_NONE;
    if (drawers_hit(gx, gy) >= 0) {
        ksnprintf(dir, (size_t)cap, "%s", drawers_path(drawers_hit(gx, gy)));
        return DROP_DESKTOP;
    }
    if (drawers_edge(gx, gy))
        return DROP_DRAWER;
    if (rect_contains(icon_rect(SEL_BIN), gx, gy))
        return DROP_BIN;
    for (int i = 0; i < desk_icons(); i++) {
        struct vfs_volume *v = icon_volume(i);
        if (v && rect_contains(icon_rect(i), gx, gy)) {
            ksnprintf(dir, (size_t)cap, "/%s", v->name);
            return DROP_VOLUME;
        }
    }
    if (rect_contains(icon_rect(SEL_WEB), gx, gy) && web_browser_path(NULL, 0))
        return DROP_NONE;
    /* A folder on the desktop; else the desktop itself, which is the
     * Desktop Folder (made the first time it is needed). */
    for (int k = 0; k < ndesk; k++)
        if (desk[k].dir && rect_contains(icon_rect(SEL_DESK + k), gx, gy))
            return desk_path(k, dir, cap) ? DROP_DESKTOP : DROP_NONE;
    struct vfs_volume *boot = vfs_volume(0);
    if (!boot || boot->kind != VFS_FAT || !boot->writable || !desk_folder(dir, cap))
        return DROP_NONE;
    static bool made;
    struct vfs_dirent st;
    if (!made && vfs_stat(dir, &st) && vfs_mkdir(dir))
        return DROP_NONE;
    made = true;
    return DROP_DESKTOP;
}

/* ---- Drops from programs (the Drag Manager, 0.62) ----
 * A program's drag dropped on the Files window (a folder or volume icon
 * in it, else its folder) or on a volume's desktop icon: the Drag Manager
 * asks where (finder_folder), then hands the drop over (finder_drop),
 * which the Finder carries out in its own time, in idle(). */
#define DROP_MAXF 64
static struct {
    bool on;
    char dir[256];
    char paths[DROP_MAXF][256];
    int n;
    uint8_t *text;
    uint32_t len;
    char name[64];
} drop_q;

static bool finder_folder(int gx, int gy, char *dir, int cap)
{
    WindowPtr w;
    Point g = { (int16_t)gy, (int16_t)gx };
    int16_t part = FindWindow(g, &w);
    if (part == inContent && kind_of(w) == WIN_FILES) {
        GrafPtr save;
        GetPort(&save);
        SetPort(w);
        GlobalToLocal(&g);
        SetPort(save);
        return files_folder_at(outer_of(w), g.h, g.v, dir, cap);
    }
    if (part != inDesk && !(part == inContent && kind_of(w) == WIN_DRAWER))
        return false;
    int where = desktop_drop_target(gx, gy, dir, cap);
    if (where == DROP_BIN)                      /* files only: the Drag Manager sees to that (0.68) */
        ksnprintf(dir, (size_t)cap, "%s", MAC68K_BIN_DIR);
    return where == DROP_VOLUME || where == DROP_BIN || where == DROP_DESKTOP;
}

/* While a program's drag is over a place the Finder takes drops in, that
 * place is framed (0.67): the folder or volume icon under the mouse, else
 * the Files window's list; a volume's desktop icon. The frame is inverted
 * and inverted back, so whatever is under it comes back as it was. */
static struct { bool on; WindowPtr w; Rect r; } dhl;

static void dhl_invert(void)
{
    GrafPtr save, wm;
    GetPort(&save);
    GetWMgrPort(&wm);
    SetPort(dhl.w ? dhl.w : wm);
    RgnHandle a = NewRgn(), b = NewRgn();
    RectRgn(a, &dhl.r);
    RectRgn(b, &dhl.r);
    InsetRgn(b, 2, 2);
    DiffRgn(a, b, a);
    InvertRgn(a);
    DisposeRgn(a);
    DisposeRgn(b);
    SetPort(save);
}

static void finder_hilite(int gx, int gy, bool on)
{
    WindowPtr w = 0;
    Rect r = { 0, 0, 0, 0 };
    bool want = false;
    if (on) {
        WindowPtr hit;
        Point g = { (int16_t)gy, (int16_t)gx };
        int16_t part = FindWindow(g, &hit);
        rect_t box;
        if (part == inContent && kind_of(hit) == WIN_FILES) {
            GrafPtr save;
            GetPort(&save);
            SetPort(hit);
            GlobalToLocal(&g);
            SetPort(save);
            if (files_drop_box(outer_of(hit), g.h, g.v, &box)) {
                w = hit;
                want = true;
            }
        } else if (part == inDesk) {
            int where = desktop_drop_target(gx, gy, (char[256]){ 0 }, 256);
            for (int i = 0; i < desk_icons() && !want; i++)
                if ((where == DROP_VOLUME && icon_volume(i) && rect_contains(icon_rect(i), gx, gy)) ||
                    (where == DROP_BIN && i == SEL_BIN)) {
                    box = icon_rect(i);
                    want = true;
                }
            for (int k = 0; k < ndesk && !want; k++)  /* a folder on the desktop (the desktop itself: no frame) */
                if (where == DROP_DESKTOP && desk[k].dir && rect_contains(icon_rect(SEL_DESK + k), gx, gy)) {
                    box = icon_rect(SEL_DESK + k);
                    want = true;
                }
            if (!want && where == DROP_DESKTOP && drawers_hit(gx, gy) >= 0) {
                box = drawers_tab(drawers_hit(gx, gy));
                want = true;
            }
        }
        if (want)
            SetRect(&r, (int16_t)box.x, (int16_t)box.y, (int16_t)(box.x + box.w), (int16_t)(box.y + box.h));
    }
    if (dhl.on && (!want || dhl.w != w || !EqualRect(&dhl.r, &r))) {
        dhl_invert();
        dhl.on = false;
    }
    if (want && !dhl.on) {
        dhl.w = w;
        dhl.r = r;
        dhl_invert();
        dhl.on = true;
    }
}

static bool finder_drop(const char *dir, char (*paths)[256], int n, const uint8_t *text, uint32_t len, const char *name)
{
    if (drop_q.on || n > DROP_MAXF)
        return false;                           /* one at a time */
    if (!strcmp(dir, MAC68K_BIN_DIR)) {
        if (!n)
            return false;                       /* the Bin takes files, not text */
        text = NULL;
    }
    uint8_t *t = NULL;
    if (text) {
        t = kmalloc(len ? len : 1);
        if (!t)
            return false;
        memcpy(t, text, len);
    }
    ksnprintf(drop_q.dir, sizeof drop_q.dir, "%s", dir);
    for (int i = 0; i < n; i++)
        ksnprintf(drop_q.paths[i], sizeof drop_q.paths[i], "%s", paths[i]);
    drop_q.n = n;
    drop_q.text = t;
    drop_q.len = len;
    ksnprintf(drop_q.name, sizeof drop_q.name, "%s", name ? name : "");
    drop_q.on = true;
    return true;
}

static void take_drop(void)
{
    if (!drop_q.on)
        return;
    kprintf("desktop: a program dropped %d file(s)%s in %s\n", drop_q.n, drop_q.text ? " and text" : "", drop_q.dir);
    if (!wins[WIN_FILES])
        open_kind(WIN_FILES);
    rect_t r = outer_of(wins[WIN_FILES]);
    if (!strcmp(drop_q.dir, MAC68K_BIN_DIR))
        files_bin_paths(drop_q.paths, drop_q.n);   /* each to its volume's Bin, as the Finder's own drags */
    else if (drop_q.n)
        files_take(r, drop_q.dir, drop_q.paths, drop_q.n);
    if (drop_q.text)
        files_clipping(drop_q.dir, drop_q.text, drop_q.len, drop_q.name);
    if (!drop_q.n && !drop_q.text)
        files_reread();                         /* a file a program made there */
    kfree(drop_q.text);
    drop_q.text = NULL;
    drop_q.on = false;
    refresh(WIN_FILES);
    desk_rescan();
    repaint_icons();
}

/* An item on the desktop, double-clicked or File > Open: as in a window. */
static void open_desk_item(int k)
{
    char path[340];
    enum win_kind kind;
    zoom_from(icon_rect(SEL_DESK + k));
    if (!desk_path(k, path, sizeof path) || files_open_path(path, &kind))
        return;
    if (desk[k].dir)
        open_kind(WIN_FILES);                   /* shows it */
    files_opened(kind);
}

/* Desktop items to the Bin (File > Move to Bin, Command-Delete, a drag). */
static char desk_paths[DESK_MAX][256];

/* The items selected on the desktop, item k among them: their paths in
 * desk_paths and, if `ks`, which they are. */
static int desk_picked(int k, int *ks)
{
    int n = 0;
    for (int i = 0; i < ndesk; i++)
        if ((i == k || (desk_on(SEL_DESK + k) && desk_on(SEL_DESK + i))) && desk_path(i, desk_paths[n], sizeof desk_paths[n])) {
            if (ks)
                ks[n] = i;
            n++;
        }
    return n;
}

static void bin_desk_item(int k)
{
    int n = desk_picked(k, NULL);
    if (!n)
        return;
    files_bin_paths(desk_paths, n);
    desk_select(SEL_NONE);
    desk_rescan();
    repaint_icons();
    refresh(WIN_FILES);
}

/* An item dragged from the desktop (item k of it) or from the open drawer
 * (k < 0): into a program's window (the Drag Manager), the Bin, a disk, a
 * folder on the desktop, a drawer or a Files window. `ir`: its icon, on
 * the screen. */
/* The disks, the Bin and the browser that are selected (and icon `with`),
 * moved by (dh, dv); where they were is added to `was`, to be painted. */
static void move_fixed_icons(int with, int dh, int dv, RgnHandle was)
{
    RgnHandle t = NewRgn();
    char key[80];
    rect_t from[SEL_VOL + MAX_DESK_VOLS];
    for (int i = 0; i < desk_icons(); i++)
        from[i] = icon_rect(i);
    for (int i = 0; i < desk_icons(); i++) {
        rect_t r = from[i];
        if ((i != with && !desk_on(i)) || !icon_key(i, key, sizeof key))
            continue;
        iconpos_set(key, (int16_t)MAX(0, MIN(r.x + dh, screen.w - 64)), (int16_t)MAX(MENU_H + 2, MIN(r.y + dv, screen.h - DESK_H)));
        SetRectRgn(t, (int16_t)(r.x - 40), (int16_t)r.y, (int16_t)(r.x + r.w + 40), (int16_t)(r.y + r.h + 2));
        UnionRgn(was, t, was);
    }
    DisposeRgn(t);
}

/* The items `ks` on the desktop, the same */
static void move_desk_items(const int *ks, int n, int dh, int dv, RgnHandle was)
{
    RgnHandle t = NewRgn();
    char path[256];
    for (int i = 0; i < n; i++) {
        rect_t r = desk[ks[i]].r;
        if (!desk_path(ks[i], path, sizeof path))
            continue;
        iconpos_set(path, (int16_t)MAX(0, MIN(r.x + dh, screen.w - 64)), (int16_t)MAX(MENU_H + 2, MIN(r.y + dv, screen.h - DESK_H)));
        SetRectRgn(t, (int16_t)(r.x - 16), (int16_t)r.y, (int16_t)(r.x + r.w + 16), (int16_t)(r.y + r.h));
        UnionRgn(was, t, was);
    }
    DisposeRgn(t);
}

/* Everything selected (and icon `with`) moves by the same amount: as much
 * of (dh, dv) as leaves all of it on the screen. */
static void keep_on_screen(int with, int *dh, int *dv)
{
    for (int i = 0; i < SEL_DESK + ndesk; i++) {
        if ((i != with && !desk_on(i)) || (i >= desk_icons() && i < SEL_DESK))
            continue;
        rect_t r = icon_rect(i);
        *dh = MAX(-r.x, MIN(*dh, screen.w - 64 - r.x));
        *dv = MAX(MENU_H + 2 - r.y, MIN(*dv, screen.h - 56 - r.y));
    }
}

static void drag_item(const char *path, rect_t ir, int k, Point start)
{
    char (*paths)[256] = desk_paths;
    int ks[DESK_MAX], np = 1;
    RgnHandle o = NewRgn();
    SetRectRgn(o, (int16_t)ir.x, (int16_t)ir.y, (int16_t)(ir.x + ir.w), (int16_t)(ir.y + ir.h));
    if (k >= 0) {                               /* and whatever is selected with it */
        np = desk_picked(k, ks);
        RgnHandle t = NewRgn();
        for (int i = 0; i < np; i++) {
            rect_t q = desk[ks[i]].r;
            SetRectRgn(t, (int16_t)q.x, (int16_t)q.y, (int16_t)(q.x + q.w), (int16_t)(q.y + q.h));
            UnionRgn(o, t, o);
        }
        DisposeRgn(t);
    } else {
        ksnprintf(paths[0], sizeof paths[0], "%s", path);
    }
    Point end = start;
    int took = mac68k_finder_drag(paths, np, o, start, &end);
    int32_t off;
    if (took < 0) {
        Rect anywhere = { -32000, -32000, 32000, 32000 };
        off = DragGrayRgn(o, start, &anywhere, &anywhere, 0);
    } else {
        off = (int32_t)((uint32_t)(uint16_t)(end.v - start.v) << 16 | (uint16_t)(end.h - start.h));
    }
    DisposeRgn(o);
    if (took == 1 || off == (int32_t)0x80008000 || off == 0)
        return;
    last_click_icon = SEL_NONE;                 /* a drag, not the first click of a double-click */
    int ex = start.h + (int16_t)(off & 0xffff), ey = start.v + (int16_t)(off >> 16);
    char dir[300], here[300];
    int where = desktop_drop_target(ex, ey, dir, sizeof dir);
    if (where == DROP_BIN) {
        if (k >= 0) {
            bin_desk_item(k);
            return;
        }
        files_bin_paths(paths, np);
        repaint_icons();
        refresh(WIN_FILES);
        return;
    }
    if (where == DROP_DRAWER) {                 /* the bottom of the screen: a folder becomes a drawer */
        const char *why = NULL;
        for (int i = 0; i < np && !why; i++)
            why = drawers_add(paths[i], ex);
        if (why) {
            char m[80];
            ksnprintf(m, sizeof m, "That can't be a drawer: %s", why);
            error_alert(m);
        }
        repaint_tabs();
        return;
    }
    desk_folder(here, sizeof here);
    int h = MAX(0, MIN(ir.x + (int16_t)(off & 0xffff), screen.w - 64));
    int v = MAX(MENU_H + 2, MIN(ir.y + (int16_t)(off >> 16), screen.h - DESK_H));
    bool onto_self = false;
    for (int i = 0; i < np; i++)
        onto_self |= !strcmp(dir, paths[i]);
    if (k >= 0 && where == DROP_DESKTOP && (!strcmp(dir, here) || onto_self)) {
        /* moved on the desktop: they stay where they were put */
        RgnHandle old = NewRgn();
        int dh = (int16_t)(off & 0xffff), dv = (int16_t)(off >> 16);
        keep_on_screen(SEL_DESK + k, &dh, &dv);
        move_desk_items(ks, np, dh, dv, old);
        if (desk_on(SEL_DESK + k))
            move_fixed_icons(-1, dh, dv, old);
        iconpos_save();
        desk_layout();
        PaintOne(0, old);
        DisposeRgn(old);
        repaint_icons();
        return;
    }
    bool go = where == DROP_VOLUME || (where == DROP_DESKTOP && !onto_self);
    if (where == DROP_NONE && finder_folder(ex, ey, dir, sizeof dir) && strcmp(dir, MAC68K_BIN_DIR))
        go = true;                              /* a Files window */
    if (!go)
        return;
    rect_t r = wins[WIN_FILES] ? outer_of(wins[WIN_FILES]) : R(100, 100, 400, 300);
    files_take(r, dir, paths, np);
    if (k < 0 && where == DROP_DESKTOP && !strcmp(dir, here)) {
        char at[600];
        const char *name = paths[0];
        for (const char *c = paths[0]; *c; c++)
            if (*c == '/' && c[1])
                name = c + 1;
        ksnprintf(at, sizeof at, "%s/%s", here, name);
        iconpos_set(at, (int16_t)h, (int16_t)v);
        iconpos_save();
    }
    desk_rescan();
    repaint_icons();
    refresh(WIN_FILES);
}

static void drag_desk_item(int k, Point start)
{
    char path[256];
    if (desk_path(k, path, sizeof path))
        drag_item(path, icon_rect(SEL_DESK + k), k, start);
}

/* A drawer's tab: a click opens it; dragged along the bottom it moves,
 * and dragged up off it, it is an ordinary folder again, opened. */
static void tab_click(int i, Point start)
{
    rect_t t = drawers_tab(i);
    char path[256];
    ksnprintf(path, sizeof path, "%s", drawers_path(i));
    RgnHandle o = NewRgn();
    SetRectRgn(o, (int16_t)t.x, (int16_t)t.y, (int16_t)(t.x + t.w), (int16_t)(t.y + t.h));
    Rect anywhere = { -32000, -32000, 32000, 32000 };
    int32_t off = StillDown() ? DragGrayRgn(o, start, &anywhere, &anywhere, 0) : 0;
    DisposeRgn(o);
    int dh = off == (int32_t)0x80008000 ? 0 : (int16_t)(off & 0xffff);
    int dv = off == (int32_t)0x80008000 ? 0 : (int16_t)(off >> 16);
    if (ABS(dh) < 4 && ABS(dv) < 4) {
        open_drawer(i);
        return;
    }
    if (start.v + dv >= screen.h - 60) {
        drawers_add(path, t.x + t.w / 2 + dh);
        repaint_tabs();
        return;
    }
    drawers_remove(i);
    repaint_tabs();
    files_open(path);
    open_kind(WIN_FILES);
    files_opened(WIN_FILES);
}

/* A click in the open drawer (c: its content, in the window; gp: global). */
static void drawer_click(WindowPtr w, rect_t c, Point p, Point gp, uint32_t when)
{
    static int last = -1;
    static uint32_t last_at;
    if (drawer_on_tab(c, p.h, p.v)) {
        close_window(w);
        return;
    }
    int k = drawer_item_at(c, p.h, p.v);
    drawer_select(k);
    redraw_now(w);
    char path[256];
    if (k < 0 || !drawer_item_path(k, path, sizeof path))
        return;
    if (k == last && when - last_at <= GetDblTime()) {
        last = -1;
        bool folder = drawer_item_folder(k);
        close_window(w);
        enum win_kind kind;
        files_took_folder();
        if (files_open_path(path, &kind))
            return;
        if (files_took_folder() || folder)
            open_kind(WIN_FILES);
        files_opened(kind);
        return;
    }
    last = k;
    last_at = when;
    if (drag_begins(w, p)) {
        last = -1;
        rect_t r = drawer_item_rect(c, k);
        drag_item(path, R(r.x + 12 + gp.h - p.h, r.y + gp.v - p.v, 64, 52), -1, gp);
        close_drawer(false);                    /* what is in it may have changed */
    }
}

/* ---- the Control Strip (0.72; src/ui/ctlstrip.c) ---- */
static void repaint_strip(rect_t also)
{
    rect_t r = ctlstrip_rect();
    int x1 = MIN(r.x, also.w ? also.x : r.x), y1 = MIN(r.y, also.w ? also.y : r.y);
    int x2 = MAX(r.x + r.w, also.x + also.w), y2 = MAX(r.y + r.h, also.y + also.h);
    RgnHandle g = NewRgn();
    SetRectRgn(g, (int16_t)x1, (int16_t)y1, (int16_t)(x2 + 3), (int16_t)(y2 + 3));   /* and its shadow */
    PaintOne(0, g);
    DisposeRgn(g);
}

/* A pop-up menu of `n` items (NULL: a line; a leading '!' disabled) on a
 * button; the item chosen, or 0. `check`: the item ticked. */
static MenuHandle pop_menu(const char *const *items, int n, int check)
{
    static MenuHandle m;
    if (!m) {
        static const uint8_t title[] = { 5, 'S', 't', 'r', 'i', 'p' };
        m = NewMenu(250, title);
        InsertMenu(m, -1);                          /* a pop-up menu, not in the bar */
    }
    while (CountMenuItems(m))
        DeleteMenuItem(m, CountMenuItems(m));
    for (int i = 0; i < n; i++) {
        if (!items[i]) {
            static const uint8_t line[] = { 2, '(', '-' };
            AppendMenu(m, line);
            continue;
        }
        static const uint8_t x[] = { 1, 'x' };
        AppendMenu(m, x);
        bool off = items[i][0] == '!';
        Str255 t;
        c2pstr_copy(t, items[i] + off);
        SetMenuItemText(m, (int16_t)(i + 1), t);
        if (off)
            DisableItem(m, (int16_t)(i + 1));
        CheckItem(m, (int16_t)(i + 1), i + 1 == check);
    }
    return m;
}

static int strip_menu(int tile, const char *const *items, int n, int check)
{
    MenuHandle m = pop_menu(items, n, check);
    rect_t k = ctlstrip_tile_rect(tile);
    int16_t top = (int16_t)MAX(MENU_H + 2, k.y - 18 * n - 4);    /* above the button */
    int32_t r = PopUpMenuSelect(m, top, (int16_t)k.x, 0);
    return (int16_t)(r & 0xffff);
}

/* The desktop pictures on the card, in order of name. */
#define PICNAMES 24
struct picnames { char name[PICNAMES][64], shown[PICNAMES][64]; int n; };
static int picname(void *ctx, const struct vfs_dirent *e)
{
    struct picnames *p = ctx;
    size_t len = strlen(e->name);
    if (e->dir || e->hidden || e->name[0] == '.' || len >= sizeof p->name[0] || p->n == PICNAMES)
        return 0;
    size_t dot = len;
    while (dot && e->name[dot] != '.')
        dot--;
    const char *x = e->name + dot;
    if (!dot || (strcmp(x, ".jpg") && strcmp(x, ".JPG") && strcmp(x, ".jpeg") && strcmp(x, ".png") && strcmp(x, ".PNG") && strcmp(x, ".bmp") && strcmp(x, ".webp")))
        return 0;
    int j = p->n++;
    for (; j && strcmp(p->name[j - 1], e->name) > 0; j--) {
        memcpy(p->name[j], p->name[j - 1], sizeof p->name[j]);
        memcpy(p->shown[j], p->shown[j - 1], sizeof p->shown[j]);
    }
    memcpy(p->name[j], e->name, len + 1);
    memcpy(p->shown[j], e->name, dot);
    p->shown[j][dot] = 0;
    return 0;
}

static void show_folder(const char *path)
{
    files_open(path);
    open_kind(WIN_FILES);
    update_title(WIN_FILES);
    refresh(WIN_FILES);
}

static uint64_t shot_at;                    /* a picture of the screen is due */

static void strip_click(int tile, const EventRecord *e)
{
    ctlstrip_press(tile, true);
    repaint_strip(R(0, 0, 0, 0));
    if (tile == STRIP_TAB) {                /* a button: acts on release inside */
        bool in = true;
        while (StillDown()) {
            Point p = em_mouse();
            bool now = ctlstrip_hit(p.h, p.v) == tile;
            if (now != in) {
                in = now;
                ctlstrip_press(tile, in);
                repaint_strip(R(0, 0, 0, 0));
            }
            EventRecord x;
            EventAvail(0, &x);
        }
        ctlstrip_press(STRIP_NONE, false);
        if (in && tile == STRIP_TAB) {
            rect_t was = ctlstrip_rect();
            ctlstrip_toggle();
            repaint_strip(was);
        } else {
            repaint_strip(R(0, 0, 0, 0));
        }
        return;
    }
    (void)e;
    int item;
    switch (tile) {
    case STRIP_PROGRAMS: {                  /* the Launcher's items */
        const char *items[28];
        launcher_rescan();
        int n = 0;
        while (n < 24 && launcher_name(n)) {
            items[n] = launcher_name(n);
            n++;
        }
        int progs = n;
        if (n)
            items[n++] = NULL;
        items[n++] = "All Applications";
        items[n++] = "Launcher";
        item = strip_menu(tile, items, n, 0);
        if (item >= 1 && item <= progs)
            proc_request_open(launcher_path(item - 1));
        else if (item == n - 1)
            show_folder("/boot/Applications");
        else if (item == n)
            open_kind(WIN_LAUNCHER);
        break;
    }
    case STRIP_SHARING: {
        struct share_status st;
        struct net_config cfg;
        static char state[64], sent[64];
        char ip[20];
        share_get_status(&st);
        net_get_config(&cfg);
        if (st.on && cfg.ip && net_ready()) {
            net_format_ip(cfg.ip, ip, sizeof ip);
            ksnprintf(state, sizeof state, "!At http://%s/", ip);
        } else {
            ksnprintf(state, sizeof state, st.on ? "!Waiting for the network" : "!Files are not shared");
        }
        ksnprintf(sent, sizeof sent, "!%u sent, %u received", st.sent, st.received);
        const char *items[] = { state, sent, NULL, st.on ? "Stop Sharing" : "Start Sharing", "Sharing Settings\xC9" };
        item = strip_menu(tile, items, 5, 0);
        if (item == 4) {
            sharepanel_toggle();
            refresh(WIN_SHARING);
        } else if (item == 5) {
            open_kind(WIN_SHARING);
        }
        break;
    }
    case STRIP_DISK: {                      /* what is free; choose a disk to open it */
        static char text[8][96];
        char names[8][40];
        const char *items[10];
        int n = 0;
        for (int i = 0; i < 8 && i < vfs_volume_count(); i++) {
            struct vfs_volume *v = vfs_volume(i);
            char room[24], all[24];
            int64_t left = vfs_free_bytes(v);
            ksnprintf(names[n], sizeof names[n], "%s", v->name);
            fmt_mem(all, sizeof all, vfs_total_bytes(v));
            if (left >= 0) {
                fmt_mem(room, sizeof room, (uint64_t)left);
                ksnprintf(text[n], sizeof text[n], "%s: %s free of %s", v->name, room, all);
            } else {
                ksnprintf(text[n], sizeof text[n], "%s: %s", v->name, all);
            }
            items[n] = text[n];
            n++;
        }
        if (!n)
            items[n++] = "!No disk";
        item = strip_menu(tile, items, n, 0);
        if (item >= 1 && vfs_volume_count()) {
            char path[48];
            ksnprintf(path, sizeof path, "/%s", names[item - 1]);
            show_folder(path);
        }
        break;
    }
    case STRIP_ACTIVITY: {
        static char busy[64], heat[64], mem[64], since[64];
        char room[24];
        NFSystemStats st;
        NFGetSystemStats(&st);
        int sum = 0, cores = MAX(MIN(st.cores, 4), 1);
        for (int i = 0; i < cores; i++)
            sum += st.load[i];
        ksnprintf(busy, sizeof busy, "!Processors: %d%% busy", sum / cores);
        if (st.celsius)
            ksnprintf(heat, sizeof heat, "!%d \xA1""C at %d MHz", st.celsius / 10, st.clockMHz);
        else
            ksnprintf(heat, sizeof heat, "!Temperature: not known");
        fmt_mem(room, sizeof room, (uint64_t)st.zoneFreeKB << 10);
        ksnprintf(mem, sizeof mem, "!Memory for programs: %s free", room);
        ksnprintf(since, sizeof since, "!On for %u h %u min", st.seconds / 3600, st.seconds / 60 % 60);
        const char *items[] = { busy, heat, mem, since, NULL, "Open Gauges", "CPU Monitor" };
        item = strip_menu(tile, items, 7, 0);
        if (item == 6)
            proc_request_open("/boot/Applications/Gauges");
        else if (item == 7)
            open_kind(WIN_CPU);
        break;
    }
    case STRIP_PICTURE: {
        static struct picnames p;
        const char *items[PICNAMES + 5];
        char path[200];
        int check = 0;
        p.n = 0;
        vfs_list("/boot/" DESKTOP_PICTURES, picname, &p);
        for (int i = 0; i < p.n; i++) {
            items[i] = p.shown[i];
            ksnprintf(path, sizeof path, "%s/%s", DESKTOP_PICTURES, p.name[i]);
            if (!strcmp(path, appearance_picture()))
                check = i + 1;
        }
        int n = p.n;
        if (n)
            items[n++] = NULL;
        items[n++] = "Living Desktop";
        items[n++] = "Pattern Only";
        items[n++] = "Desktop Settings\xC9";
        if (appearance_living())
            check = n - 2;
        else if (!appearance_picture()[0])
            check = n - 1;
        item = strip_menu(tile, items, n, check);
        const char *msg = NULL;
        bool changed = false;
        if (item >= 1 && item <= p.n && item != check) {
            ksnprintf(path, sizeof path, "/boot/%s/%s", DESKTOP_PICTURES, p.name[item - 1]);
            changed = appearance_set_picture(path, &msg);
            if (!changed && msg)
                error_alert(msg);
        } else if (item == n - 2) {
            changed = panel_set_mode(4);
        } else if (item == n - 1) {
            changed = panel_set_mode(0);
        } else if (item == n) {
            open_kind(WIN_DESKSET);
        }
        if (changed) {
            sync_controls(WIN_DESKSET);
            repaint_all();
        }
        break;
    }
    case STRIP_KEYBOARD: {
        static char names[16][32];
        int16_t ids[16];
        const char *items[20];
        int n = kbd_layouts(names, ids, 16), layouts = n, check = 0;
        for (int i = 0; i < n; i++) {
            items[i] = names[i];
            if (ids[i] == kbd_layout())
                check = i + 1;
        }
        if (n)
            items[n++] = NULL;
        items[n++] = "Keyboard Settings\xC9";
        item = strip_menu(tile, items, n, check);
        if (item >= 1 && item <= layouts && item != check) {
            kbdpanel_choose(names[item - 1]);
            refresh(WIN_KEYBOARD);
        } else if (item == n) {
            open_kind(WIN_KEYBOARD);
        }
        break;
    }
    case STRIP_CAMERA: {
        static const char *const items[] = { "Picture of the Screen", "Picture of an Area", "Picture in 5 Seconds" };
        item = strip_menu(tile, items, 3, 0);
        ctlstrip_press(STRIP_NONE, false);
        repaint_strip(R(0, 0, 0, 0));
        if (item == 1)
            shot_screen();
        else if (item == 2)
            shot_area_begin();
        else if (item == 3)
            shot_at = timer_us() + 5000000;
        break;
    }
    case STRIP_CAT: {
        const char *items[] = { pet_on() ? "Send Edwin Home" : "Let Edwin Out", pet_on() ? "Give Edwin a Fish" : "!Give Edwin a Fish",
                                !pet_on() ? "!Hush, Edwin" : pet_talks() ? "Hush, Edwin" : "Let Edwin Talk", NULL, eyes_on() ? "Shut the Menu Bar Eyes" : "Open the Menu Bar Eyes" };
        item = strip_menu(tile, items, 5, 0);
        if (item == 1)
            pet_set_on(!pet_on());
        else if (item == 2)
            pet_feed();
        else if (item == 3)
            pet_set_talks(!pet_talks());
        else if (item == 5)
            toggle_eyes();
        break;
    }
    case STRIP_SOUND: {
        static const int pct[] = { 0, 25, 50, 75, 100 };
        static char blue[64];
        const char *items[] = { "Mute", "25%", "50%", "75%", "100%", NULL, "Sound Settings\xC9", "Bluetooth Settings\xC9", blue };
        bool offer = btpanel_offer(blue, sizeof blue);
        int v = soundpanel_volume(), near = 0;
        for (int i = 1; i < 5; i++)
            if ((v > pct[i] ? v - pct[i] : pct[i] - v) < (v > pct[near] ? v - pct[near] : pct[near] - v))
                near = i;
        item = strip_menu(tile, items, offer ? 9 : 8, near + 1);
        if (item >= 1 && item <= 5)
            soundpanel_set_volume(pct[item - 1]);
        else if (item == 7)
            open_kind(WIN_SOUND);
        else if (item == 8)
            open_kind(WIN_BLUETOOTH);
        else if (item == 9)
            btpanel_offered();
        break;
    }
    case STRIP_NETWORK: {
        static char eth[80], wifi[80];
        struct wifi_status w;
        wifi_get_status(&w);
        ksnprintf(eth, sizeof eth, "!Ethernet: %s", net_status);
        if (!w.present)
            ksnprintf(wifi, sizeof wifi, "!Wi-Fi: off");
        else if (w.state == WIFI_CONNECTED)
            ksnprintf(wifi, sizeof wifi, "!Wi-Fi: joined %s", w.ssid);
        else if (w.state == WIFI_JOINING)
            ksnprintf(wifi, sizeof wifi, "!Wi-Fi: joining %s", w.ssid);
        else
            ksnprintf(wifi, sizeof wifi, "!Wi-Fi: not joined");
        const char *items[] = { eth, wifi, NULL, "Network Settings\xC9", "Wi-Fi Settings\xC9" };
        item = strip_menu(tile, items, 5, 0);
        if (item == 4)
            open_kind(WIN_NETWORK);
        else if (item == 5)
            open_kind(WIN_WIFI);
        break;
    }
    case STRIP_THEME: {
        const char *items[34];
        int n = 0;
        for (int i = 0; i < theme_count() && n < 32; i++)
            items[n++] = theme_at(i)->name;
        int themes = n;
        items[n++] = NULL;
        items[n++] = "Appearance\xC9";
        item = strip_menu(tile, items, n, theme_index() + 1);
        if (item >= 1 && item <= themes && item - 1 != theme_index()) {
            appearpanel_choose(item - 1);
            sync_controls(WIN_DESKSET);
            refresh(WIN_APPEARANCE);
            repaint_all();
        } else if (item == n) {
            open_kind(WIN_APPEARANCE);
        }
        break;
    }
    case STRIP_SLEEP: {
        const char *items[4 + SAVER_KINDS + 1] = { "Sleep", "Start Screen Saver", NULL };
        for (int i = 0; i < SAVER_KINDS; i++)
            items[3 + i] = saver_name(i);
        items[3 + SAVER_KINDS] = NULL;
        items[4 + SAVER_KINDS] = "Screen Saver Settings\xC9";
        item = strip_menu(tile, items, 5 + SAVER_KINDS, 4 + saver_kind());
        ctlstrip_press(STRIP_NONE, false);
        repaint_strip(R(0, 0, 0, 0));
        if (item == 5 + SAVER_KINDS) {
            open_kind(WIN_SAVER);
            break;
        }
        if (item >= 4) {
            saver_choose(item - 4);
            refresh(WIN_SAVER);
        }
        if (item)
            saver_then(item == 1);
        break;
    }
    }
    ctlstrip_press(STRIP_NONE, false);
    repaint_strip(R(0, 0, 0, 0));
}

/* A disk, the Bin or Navigator, dragged: put where it is let go,
 * or a disk on the Bin: put away. */
static void drag_fixed_icon(int i, Point start)
{
    rect_t ir = icon_rect(i);
    RgnHandle o = NewRgn();
    SetRectRgn(o, (int16_t)ir.x, (int16_t)ir.y, (int16_t)(ir.x + ir.w), (int16_t)(ir.y + ir.h));
    RgnHandle t = NewRgn();                     /* and whatever is selected with it */
    for (int k = 0; k < SEL_DESK + ndesk; k++) {
        if (!desk_on(k) || (k >= desk_icons() && k < SEL_DESK))
            continue;
        rect_t q = icon_rect(k);
        SetRectRgn(t, (int16_t)q.x, (int16_t)q.y, (int16_t)(q.x + q.w), (int16_t)(q.y + q.h));
        UnionRgn(o, t, o);
    }
    DisposeRgn(t);
    Rect anywhere = { -32000, -32000, 32000, 32000 };
    int32_t off = DragGrayRgn(o, start, &anywhere, &anywhere, 0);
    DisposeRgn(o);
    if (off == (int32_t)0x80008000 || !off)
        return;                                 /* a click */
    last_click_icon = SEL_NONE;                 /* a drag, not the first click of a double-click */
    int dh = (int16_t)(off & 0xffff), dv = (int16_t)(off >> 16);
    if (i != SEL_BIN && rect_contains(icon_rect(SEL_BIN), start.h + dh, start.v + dv)) {
        if (i >= SEL_VOL)
            eject_volume(i - SEL_VOL + 1);
        return;                                 /* the card Ninefold runs from stays, and so does the browser */
    }
    WindowPtr w;
    if (FindWindow((Point){ (int16_t)(start.v + dv), (int16_t)(start.h + dh) }, &w) != inDesk)
        return;
    RgnHandle was = NewRgn();
    keep_on_screen(i, &dh, &dv);
    int ks[DESK_MAX], n = 0;
    for (int k = 0; k < ndesk; k++)
        if (desk_on(SEL_DESK + k))
            ks[n++] = k;
    move_fixed_icons(i, dh, dv, was);
    move_desk_items(ks, n, dh, dv, was);
    iconpos_save();
    desk_layout();
    PaintOne(0, was);
    DisposeRgn(was);
    repaint_icons();
}

/* The four thin sides of the selection rectangle, added to r */
static void add_sides(RgnHandle r)
{
    int x0 = MIN(desk_marq.x0, desk_marq.x1), x1 = MAX(desk_marq.x0, desk_marq.x1);
    int y0 = MIN(desk_marq.y0, desk_marq.y1), y1 = MAX(desk_marq.y0, desk_marq.y1);
    rect_t side[4] = { R(x0, y0, x1 - x0 + 1, 1), R(x0, y1, x1 - x0 + 1, 1), R(x0, y0, 1, y1 - y0 + 1), R(x1, y0, 1, y1 - y0 + 1) };
    RgnHandle t = NewRgn();
    for (int i = 0; i < 4; i++) {
        SetRectRgn(t, (int16_t)side[i].x, (int16_t)side[i].y, (int16_t)(side[i].x + side[i].w), (int16_t)(side[i].y + side[i].h));
        UnionRgn(r, t, r);
    }
    DisposeRgn(t);
}

/* From an empty place on the desktop: a selection rectangle, to where the
 * mouse comes up. What it touches is selected; with Shift, what was
 * selected before stays so. */
static void desk_marquee(Point start, bool extend)
{
    static bool before[SEL_DESK + DESK_MAX];
    GrafPtr save, wmgr;
    GetPort(&save);
    GetWMgrPort(&wmgr);
    SetPort(wmgr);                              /* its coordinates are the screen's */
    for (int i = 0; i < SEL_DESK + DESK_MAX; i++)
        before[i] = extend && desk_on(i);
    Point last = start;
    EventRecord e;
    while (StillDown()) {
        Point q;
        GetMouse(&q);
        q.v = MAX(q.v, (int16_t)MENU_H);
        if (q.h != last.h || q.v != last.v) {
            RgnHandle r = NewRgn(), t = NewRgn();
            if (desk_marq.on)
                add_sides(r);
            last = q;
            desk_marq.on = true;
            desk_marq.x0 = start.h; desk_marq.y0 = start.v;
            desk_marq.x1 = q.h; desk_marq.y1 = q.v;
            add_sides(r);
            rect_t box = R(MIN(start.h, q.h), MIN(start.v, q.v), ABS(q.h - start.h) + 1, ABS(q.v - start.v) + 1);
            icon_sel = SEL_NONE;
            for (int i = 0; i < SEL_DESK + ndesk; i++) {
                if (i >= desk_icons() && i < SEL_DESK)
                    continue;
                if (i == SEL_WEB && !web_browser_path(NULL, 0))
                    continue;
                rect_t ic = icon_rect(i);
                bool on = before[i] || overlaps(box, R(ic.x + 8, ic.y, ic.w - 16, ic.h));
                if (on != desk_more[i]) {
                    desk_more[i] = on;
                    SetRectRgn(t, (int16_t)(ic.x - 40), (int16_t)ic.y, (int16_t)(ic.x + ic.w + 40), (int16_t)(ic.y + ic.h));
                    UnionRgn(r, t, r);
                }
            }
            PaintOne(0, r);
            DisposeRgn(t);
            DisposeRgn(r);
        }
        WaitNextEvent(0, &e, 1, 0);
    }
    if (desk_marq.on) {
        RgnHandle r = NewRgn();
        add_sides(r);
        desk_marq.on = false;
        PaintOne(0, r);
        DisposeRgn(r);
    }
    for (int i = 0; i < SEL_DESK + ndesk && icon_sel == SEL_NONE; i++) {     /* items before disks, for the menus */
        int j = i < ndesk ? SEL_DESK + i : i - ndesk;
        if (desk_more[j])
            icon_sel = j;
    }
    SetPort(save);
}

/* Dragged, the clock moves; clicked, it has a menu. */
static void widget_click(Point start)
{
    rect_t r = widget_rect();
    EventRecord e;
    bool moved = false;
    while (StillDown()) {
        Point q = em_mouse();
        if (moved || ABS(q.h - start.h) > 3 || ABS(q.v - start.v) > 3) {
            rect_t was = widget_rect();
            moved = true;
            widget_move(r.x + q.h - start.h, r.y + q.v - start.v);
            if (widget_rect().x != was.x || widget_rect().y != was.y)
                repaint_widget(was);
        }
        WaitNextEvent(0, &e, 1, 0);
    }
    if (moved) {
        widget_save();
        return;
    }
    static char names[40][32];
    const char *items[48];
    int zones = MIN(zone_count(), 40), n = 0;
    items[n++] = "Weather\xC9";
    items[n++] = "Hide the Clock";
    items[n++] = NULL;
    for (int i = 0; i < zones; i++) {           /* (a menu's words are Mac Roman, and so are these) */
        const char *z = zone_name(i);
        int k = 0;
        for (; z[k] && z[k] != ',' && k < 31; k++)
            names[i][k] = z[k];
        names[i][k] = 0;
        items[n++] = names[i];
    }
    MenuHandle m = pop_menu(items, n, 0);
    for (int i = 0; i < zones; i++)
        CheckItem(m, (int16_t)(i + 4), widget_city(i));
    int got = (int16_t)(PopUpMenuSelect(m, start.v, start.h, 0) & 0xffff);
    if (got == 1)
        ask_weather();
    else if (got == 2)
        widget_set_on(false);
    else if (got >= 4)
        widget_toggle_city(got - 4);
    repaint_widget(r);
}

static void repaint_part(rect_t r);
static void leave_note(const char *name, int32_t n);
/* The others: dragged, they move too; a click does the useful thing. */
static void card_click(int k, Point start)
{
    rect_t r = card_rect(k);
    EventRecord e;
    bool moved = false;
    while (StillDown()) {
        Point q = em_mouse();
        if (moved || ABS(q.h - start.h) > 3 || ABS(q.v - start.v) > 3) {
            rect_t was = card_rect(k);
            moved = true;
            card_move(k, r.x + q.h - start.h, r.y + q.v - start.v);
            if (card_rect(k).x != was.x || card_rect(k).y != was.y) {
                rect_t now = card_rect(k);
                int x = MIN(was.x, now.x), y = MIN(was.y, now.y);
                bool near = ABS(was.x - now.x) < was.w && ABS(was.y - now.y) < was.h;
                repaint_part(was);
                if (near)
                    repaint_part(R(x, y, was.w + ABS(was.x - now.x), was.h + ABS(was.y - now.y)));
                else
                    repaint_part(now);
            }
        }
        WaitNextEvent(0, &e, 1, 0);
    }
    if (moved) {
        cards_save();
        return;
    }
    if (card_cross(k, start.h, start.v)) {
        card_set_on(k, false);
        cards_hover(-1);
        repaint_part(r);
        return;
    }
    switch (k) {
    case CARD_DIARY:
        if (card_day())
            leave_note("Daybook Open", card_day());
        proc_request_open("/boot/Applications/Daybook");
        break;
    case CARD_PLAYING:
        if (card_player() > 0)
            NFBringToFront((int16_t)card_player());
        else
            proc_request_open("/boot/Applications/Jukebox");
        break;
    case CARD_EDWIN:
        pet_feed();
        break;
    case CARD_NOTES:
        proc_request_open("/boot/ninefold/Indigo Menu Items/Note Pad");
        break;
    }
}

static void desk_click(const EventRecord *e)
{
    desk_clicked = true;
    int strip = ctlstrip_hit(e->where.h, e->where.v);
    if (strip != STRIP_NONE) {
        strip_click(strip, e);
        return;
    }
    if (drawers_hit(e->where.h, e->where.v) >= 0) {
        tab_click(drawers_hit(e->where.h, e->where.v), e->where);
        return;
    }
    int hit = SEL_NONE;
    for (int i = 0; i < desk_icons(); i++)
        if (rect_contains(icon_rect(i), e->where.h, e->where.v) && (i != SEL_WEB || web_browser_path(NULL, 0)))
            hit = i;
    for (int k = 0; k < ndesk; k++)
        if (rect_contains(icon_rect(SEL_DESK + k), e->where.h, e->where.v))
            hit = SEL_DESK + k;
    bool dbl = hit != SEL_NONE && hit == last_click_icon && e->when - last_click_when <= GetDblTime();
    last_click_icon = dbl ? SEL_NONE : hit;
    last_click_when = e->when;
    bool shift = (e->modifiers & shiftKey) != 0;
    if (shift && hit != SEL_NONE) {             /* one more, or one fewer */
        bool was = desk_on(hit);
        if (icon_sel != SEL_NONE)
            desk_more[icon_sel] = true;
        desk_more[hit] = !was;
        icon_sel = was ? SEL_NONE : hit;
        for (int i = 0; was && i < SEL_DESK + DESK_MAX && icon_sel == SEL_NONE; i++)
            if (desk_more[i])
                icon_sel = i;
        last_click_icon = SEL_NONE;
        repaint_icons();
        if (was)
            return;
    } else if (hit != SEL_NONE && desk_on(hit)) {
        icon_sel = hit;                         /* one of several: they may be dragged together */
        desk_more[hit] = true;
    } else if (hit != icon_sel || !shift) {
        desk_select(hit);
        repaint_icons();
    }
    if (hit == SEL_NONE && !shift && rect_contains(widget_rect(), e->where.h, e->where.v)) {
        widget_click(e->where);
        return;
    }
    if (hit == SEL_NONE && !shift && cards_at(e->where.h, e->where.v) >= 0) {
        card_click(cards_at(e->where.h, e->where.v), e->where);
        return;
    }
    if (hit == SEL_NONE) {
        desk_marquee(e->where, shift);
        return;
    }
    if (hit >= SEL_DESK) {
        if (dbl)
            open_desk_item(hit - SEL_DESK);
        else if (StillDown())
            drag_desk_item(hit - SEL_DESK, e->where);
        if (!dbl && last_click_icon == hit && !shift) {     /* only a click: just that one */
            desk_select(hit);
            repaint_icons();
        }
        return;
    }
    if (!dbl) {
        if (StillDown())
            drag_fixed_icon(hit, e->where);
        if (last_click_icon == hit && !shift) {
            desk_select(hit);
            repaint_icons();
        }
        return;
    }
    if (dbl && hit == SEL_SD)
        open_volume();
    if (dbl && hit == SEL_WEB)
        open_web_browser();
    if (dbl && hit >= SEL_VOL && icon_volume(hit)) {
        char path[40];
        ksnprintf(path, sizeof path, "/%s", icon_volume(hit)->name);
        files_open(path);
        zoom_from(icon_rect(hit));
        open_kind(WIN_FILES);
        update_title(WIN_FILES);
        refresh(WIN_FILES);
    }
    if (dbl && hit == SEL_BIN && vfs_volume_count()) {
        files_open_bin();
        zoom_from(icon_rect(hit));
        open_kind(WIN_FILES);
        update_title(WIN_FILES);
        refresh(WIN_FILES);
    }
}

static void do_mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    if (part != inMenuBar)
        desk_clicked = false;                   /* desk_click says otherwise */
    if (wins[WIN_DRAWER] && part != inMenuBar && w != wins[WIN_DRAWER]) {
        bool tab = part == inDesk && drawers_hit(e->where.h, e->where.v) >= 0;
        close_drawer(!tab);                     /* a click anywhere else puts the drawer away */
    }
    switch (part) {
    case inMenuBar:
        adjust_menus();
        special_extras(e->modifiers & optionKey);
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
            content_click(w, e->where, e->when);
        break;
    case inDesk:
        desk_click(e);
        break;
    }
}

static void do_key(const EventRecord *e)
{
    int c = (int)(e->message & charCodeMask), code = (int)((e->message & keyCodeMask) >> 8);
    int arrow = code == 0x7b || c == 0x1c ? 0 : code == 0x7c || c == 0x1d ? 1
              : code == 0x7e || c == 0x1e ? 2 : code == 0x7d || c == 0x1f ? 3 : -1;
    bool in_files = kind_of(FrontWindow()) == WIN_FILES && !files_renaming();
    if ((e->modifiers & cmdKey) && (in_files || (kind_of(FrontWindow()) != WIN_FILES && selected_desk_item() >= 0)) &&
        (c == 0x08 || code == 0x33)) {
        do_command((int32_t)MENU_FILE << 16 | I_MOVE_TO_BIN);  /* Command-Delete */
        return;
    }
    if ((e->modifiers & cmdKey) && in_files && (arrow == 2 || arrow == 3)) {
        if (arrow == 2 ? files_enclosing() : files_has_selection()) {
            if (arrow == 3)
                open_selection();               /* Command-Down: open */
            sync_controls(WIN_FILES);
            refresh(WIN_FILES);
        }
        return;
    }
    if (kind_of(FrontWindow()) == WIN_ANYTHING && (!(e->modifiers & cmdKey) || c == '\r' || c == 3 || c == 8 || c == 0x1c || c == 0x1d)) {
        any_act(anypanel_key(arrow >= 0 ? 0x1c + arrow : c, e->modifiers & cmdKey));
        return;
    }
    if (e->modifiers & cmdKey) {
        adjust_menus();
        do_command(MenuKey((int16_t)c));
        return;
    }
    int kind = kind_of(FrontWindow());
    if (peek_key(kind, c, arrow) || (kind == WIN_FILES && c == ' ' && !files_renaming() && !files_typing(e->when) && peek()))
        return;
    if (kind == WIN_DRAWER) {
        if (c == 0x1b)
            close_window(FrontWindow());
        return;
    }
    if (kind == WIN_FORCE) {
        if (c == 0x1b)
            close_window(FrontWindow());
        else if (forcequit_key(c))
            refresh(WIN_FORCE);
        return;
    }
    if (kind == WIN_FOUND) {
        if (c == 0x1b)
            close_window(FrontWindow());
        else
            found_act(findpanel_key(c));
        return;
    }
    if (kind == WIN_SAVER) {
        if (c == 0x1b)
            close_window(FrontWindow());
        else
            saver_act(saverpanel_key(c));
        return;
    }
    if (kind == WIN_UPDATE) {
        if (c == 0x1b)
            close_window(FrontWindow());
        else
            update_act(updatepanel_key(c));
        return;
    }
    if (kind == WIN_KEYBOARD) {
        if (kbdpanel_key((uint8_t)c))
            refresh(WIN_KEYBOARD);
        return;
    }
    if (kind == WIN_NETWORK) {
        if (netpanel_key((uint8_t)c))
            refresh(WIN_NETWORK);
        return;
    }
    if (kind == WIN_PADS) {
        if (padpanel_key((uint8_t)c, (uint8_t)(e->message >> 8)))
            refresh(WIN_PADS);
        return;
    }
    if (kind == WIN_BLUETOOTH) {
        if (btpanel_key((uint8_t)c))
            refresh(WIN_BLUETOOTH);
        return;
    }
    if (kind == WIN_WIFI) {
        if (wifipanel_key((uint8_t)c))
            refresh(WIN_WIFI);
        return;
    }
    if (kind == WIN_DATETIME) {
        bool mb;
        if (datepanel_key((uint8_t)c, (uint8_t)code, &mb))
            refresh(WIN_DATETIME);
        if (mb)
            draw_clock();
        return;
    }
    if (kind == WIN_FILES && files_renaming()) {
        GrafPtr save;
        GetPort(&save);
        SetPort(FrontWindow());
        bool redraw = files_rename_key((uint8_t)c);
        SetPort(save);
        if (redraw)
            refresh(WIN_FILES);
        return;
    }
    if (kind == WIN_FILES && (c == '\r' || c == 0x03)) {   /* Return, Enter: rename the selection, as the Finder does */
        if (files_rename_begin())
            refresh(WIN_FILES);
        return;
    }
    if (kind == WIN_FILES && arrow >= 0) {          /* move the selection */
        files_arrow(outer_of(FrontWindow()), arrow);
        sync_controls(WIN_FILES);
        refresh(WIN_FILES);
        return;
    }
    if (kind == WIN_FILES && c < 0x7f && (c > ' ' || (c == ' ' && files_typing(e->when)))) {  /* type a name to select it */
        files_type(outer_of(FrontWindow()), (char)c, e->when);
        sync_controls(WIN_FILES);
        refresh(WIN_FILES);
        return;
    }
    if (kind == WIN_TEXT || kind == WIN_FILES) {    /* scroll */
        if (code == 0x7d || c == 0x1f)              scroll_by(kind, 1, 0);     /* down arrow */
        else if (code == 0x7e || c == 0x1e)         scroll_by(kind, -1, 0);    /* up arrow */
        else if (code == 0x79 || c == 0x0c || c == ' ') scroll_by(kind, 0, 1); /* page down */
        else if (code == 0x74 || c == 0x0b)         scroll_by(kind, 0, -1);    /* page up */
        else if (code == 0x73 || c == 0x01)         scroll_by(kind, -32767, 0);/* home */
        else if (code == 0x77 || c == 0x04)         scroll_by(kind, 32767, 0); /* end */
    }
}

static bool begin_due;                          /* the card is there: whose is it? */
static void do_disk(void)
{
    storage_reap();             /* USB disks pulled out */
    volumes_changed();
    files_bin_changed();
    if (vfs_volume_count()) {
        if (toolbox_open_system())
            uifonts_load();
        weather_load();
        static bool kbd_done;
        if (!kbd_done) {                    /* the layout and other settings in settings.txt */
            kbd_done = true;
            appearance_load();
            kbd_load_setting();
            prefs_load();
            appearance_load_picture();
            drawers_load();
            sharing_load();
            nfsafety_load();
            begin_due = true;
        }
    }
    repaint_all();          /* new fonts, volume name, desktop picture */
}

/* Files and programs another program asked to have opened: an Apple
 * menu item chosen in its menu bar (indigomenu.c) */
static void open_anything(void);
static void open_panel(int panel)
{
    static const uint8_t win[] = {
        [kPanelAppearance] = WIN_APPEARANCE, [kPanelDesktop] = WIN_DESKSET, [kPanelSaver] = WIN_SAVER, [kPanelBluetooth] = WIN_BLUETOOTH,
        [kPanelControllers] = WIN_PADS, [kPanelKeyboard] = WIN_KEYBOARD, [kPanelSound] = WIN_SOUND, [kPanelNetwork] = WIN_NETWORK,
        [kPanelSharing] = WIN_SHARING, [kPanelWiFi] = WIN_WIFI, [kPanelDateTime] = WIN_DATETIME, [kPanelLauncher] = WIN_LAUNCHER,
        [kPanelChooser] = WIN_CHOOSER, [kPanelUpdate] = WIN_UPDATE, [kPanelForceQuit] = WIN_FORCE,
    };
    if (panel == kPanelLogin) {
        welcome_account();
        return;
    }
    if (panel == kPanelForgetRecent) {
        files_recent_clear();
        return;
    }
    if (panel == kPanelAnything) {
        open_anything();
        return;
    }
    if (panel < 1 || panel >= (int)ARRAY_SIZE(win))
        return;
    if (panel == kPanelLauncher)
        launcher_rescan();                      /* items may have come and gone */
    if (panel == kPanelForceQuit)
        forcequit_opening();                    /* (before the Finder comes forward: it notes who was there) */
    if (panel == kPanelUpdate)
        updatepanel_opening();
    if (proc_front() != 0)
        proc_bring_front(0);
    open_kind(win[panel]);
}

static int any_from;                            /* the program in front when Find Anything was asked for */
static void open_anything(void)
{
    if (wins[WIN_ANYTHING] && wm_is_visible(wins[WIN_ANYTHING]) && FrontWindow() == wins[WIN_ANYTHING] && !proc_front()) {
        any_act(4);                             /* the same keys again */
        return;
    }
    any_from = proc_front();
    anypanel_opening();
    proc_bring_front(0);
    open_kind(WIN_ANYTHING);
}

/* A word for a program, in a file among the preferences: it looks when it comes to the front. */
static void leave_note(const char *name, int32_t n)
{
    char path[80], t[16];
    ksnprintf(path, sizeof path, "/boot/ninefold/Preferences/%s", name);
    vfs_write_file(path, t, (uint32_t)ksnprintf(t, sizeof t, "%d\n", n));
}

static void any_act(int what)
{
    const struct any_hit *h = anypanel_chosen();
    if (what == 1)
        refresh(WIN_ANYTHING);
    if (what < 2 || (what < 4 && !h))
        return;
    struct any_hit c = h ? *h : (struct any_hit){ 0 };
    char path[520], t[1400];
    ksnprintf(path, sizeof path, "%s", h ? c.path : "");
    close_window(wins[WIN_ANYTHING]);
    if (what == 4) {
        if (any_from > 0 && proc_name(any_from))
            proc_bring_front(any_from);
        return;
    }
    switch (c.kind) {
    case ANY_SUM:
        ZeroScrap();
        scrap_put_text(c.name, (int32_t)strlen(c.name));
        if (any_from > 0 && proc_name(any_from))
            proc_bring_front(any_from);
        return;
    case ANY_SETTING:
        open_panel(c.ref);
        return;
    case ANY_ACTION: {
        static const int32_t does[] = {
            [ANY_DO_SLEEP] = MENU_SPECIAL << 16 | I_SLEEP, [ANY_DO_RESTART] = MENU_SPECIAL << 16 | I_RESTART, [ANY_DO_SHUTDOWN] = MENU_SPECIAL << 16 | I_SHUTDOWN,
            [ANY_DO_BIN] = MENU_SPECIAL << 16 | I_EMPTY_BIN, [ANY_DO_FOLDER] = MENU_FILE << 16 | I_NEW_FOLDER, [ANY_DO_ABOUT] = MENU_INDIGO << 16 | 1,
        };
        if (c.ref == ANY_DO_HELP)
            open_kind(WIN_HELP);
        else if (c.ref == ANY_DO_RESCUE)
            rescue_next_time(), do_command(does[ANY_DO_RESTART]);
        else if (c.ref == ANY_DO_REPORTS)
            vfs_mkdir(REPORTS), proc_request_open(REPORTS);
        else
            do_command(does[c.ref]);
        return;
    }
    case ANY_LETTER:
        leave_note("Letterbox Open", c.ref);
        proc_request_open("/boot/Applications/Letterbox");
        return;
    case ANY_DATE:
        leave_note("Daybook Open", c.ref);
        proc_request_open("/boot/Applications/Daybook");
        return;
    case ANY_WEB: {                             /* a page that sends the browser on, as apps/common/weblink.h */
        char q[620];
        int k = 0;
        for (const char *s = anypanel_text(); *s && k < (int)sizeof q - 4; s++) {
            char c = *s, l = c | 32;
            if ((l >= 'a' && l <= 'z') || (c >= '0' && c <= '9') || c == ' ')
                q[k++] = c == ' ' ? '+' : c;
            else
                k += ksnprintf(q + k, 4, "%%%02X", (uint8_t)c);
        }
        q[k] = 0;
        int n = ksnprintf(t, sizeof t, "<title>Find Anything</title><meta http-equiv=\"refresh\" content=\"0;url=https://html.duckduckgo.com/html/?q=%s\"><h2><a href=\"https://html.duckduckgo.com/html/?q=%s\">Look for it</a></h2>", q, q);
        vfs_write_file("/boot/ninefold/Preferences/Find Anything Link.html", t, (uint32_t)n);
        proc_request_open("/boot/ninefold/Preferences/Find Anything Link.html");
        return;
    }
    default:
        break;
    }
    if (what == 2) {
        proc_request_open(path);
        return;
    }
    if (!wm_is_visible(wins[WIN_FILES]))        /* where it is */
        open_volume();
    if (!wins[WIN_FILES])
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(wins[WIN_FILES]);
    files_show(outer_of(wins[WIN_FILES]), path);
    SetPort(save);
    files_opened(WIN_FILES);
    open_kind(WIN_FILES);
}

static void open_requests(void)
{
    char req[256];
    while (proc_take_open_request(req, sizeof req)) {
        enum win_kind k;
        if (req[0] == AMI_PANEL[0]) {           /* from the Indigo menu */
            int p = 0;
            for (const char *c = req + 1; *c >= '0' && *c <= '9'; c++)
                p = p * 10 + *c - '0';
            kprintf("desktop: panel %d\n", p);
            open_panel(p);
            continue;
        }
        kprintf("desktop: opening %s\n", req);
        size_t n = strlen(req);
        if (n > 11 && !strcmp(req + n - 11, "-Update.zip")) {  /* fetched by Corner Shop */
            updatepanel_opening();
            open_kind(WIN_UPDATE);
            continue;
        }
        files_took_folder();
        if (files_open_path(req, &k))
            continue;
        if (files_took_folder())
            open_kind(WIN_FILES);               /* a folder (an alias of one, in the Indigo menu): show it */
        else
            files_opened(k);
    }
}

/* An Apple event from an application (8k): Open Documents opens each
 * item as a double-click would; Open Application is nothing to do. */
static void do_apple_event(void)
{
    static char paths[8][256];
    uint32_t cls, id;
    int n = 0;
    if (!proc_finder_event(&cls, &id, paths, 8, &n))
        return;
    OSErr err = -1708;                          /* errAEEventNotHandled */
    if (cls == FOUR_CC('a', 'e', 'v', 't') && id == FOUR_CC('o', 'a', 'p', 'p'))
        err = noErr;
    else if (cls == FOUR_CC('a', 'e', 'v', 't') && id == FOUR_CC('o', 'd', 'o', 'c')) {
        err = n ? noErr : -1715;                /* errAEParamMissed: no documents */
        for (int i = 0; i < n; i++) {
            enum win_kind k;
            kprintf("desktop: an application asked to open %s\n", paths[i]);
            struct vfs_dirent d;
            bool folder = vfs_stat(paths[i], &d) == 0 && d.dir;
            if (files_open_path(paths[i], &k))
                err = -43;                      /* fnfErr */
            else if (folder)
                open_kind(WIN_FILES);           /* shows it */
            else
                files_opened(k);
        }
    }
    proc_finder_done(err);
}

static void dispatch(const EventRecord *e)
{
    switch (e->what) {
    case mouseDown:   do_mouse_down(e); break;
    case keyDown:
    case autoKey:     do_key(e); break;
    case updateEvt:   do_update((WindowPtr)e->message); break;
    case activateEvt:
        if (kind_of((WindowPtr)e->message) == WIN_DRAWER && !(e->modifiers & activeFlag))
            close_drawer(false);                /* something else came to the front */
        else if (kind_of((WindowPtr)e->message))
            set_active(kind_of((WindowPtr)e->message), e->modifiers & activeFlag);
        break;
    case diskEvt:     do_disk(); break;
    case app1Evt:     demo_finished(e->message); break;
    case 23:          do_apple_event(); break;      /* kHighLevelEvent */
    default:          break;
    }
}

/* The power, sleep and volume keys (1.0). */
static void special_keys(void)
{
    static bool asking;                         /* the Shut Down alert is up already */
    int k = eventsrc_take_special();
    if (k == HK_LOUDER || k == HK_SOFTER || k == HK_MUTE) {
        static int before = 50;
        int v = soundpanel_volume();
        if (k != HK_MUTE)
            v = MAX(0, MIN(100, v + (k == HK_LOUDER ? 10 : -10)));
        else if (v)
            before = v, v = 0;
        else
            v = before;
        soundpanel_set_volume(v);
        if (wins[WIN_SOUND])
            refresh(WIN_SOUND);
        snd_ui(SND_UI_MENU);
    } else if ((k == HK_POWER || k == HK_SLEEP) && !asking) {
        asking = true;
        proc_bring_front(0);
        do_command((int32_t)MENU_SPECIAL << 16 | (k == HK_POWER ? I_SHUTDOWN : I_SLEEP));
        asking = false;
    }
}

/* The mouse's wheel over one of the desktop's own windows (1.0). */
static void wheel_turned(void)
{
    WindowPtr w;
    int n = NFTakeWheel(&w), kind = n ? kind_of(w) : 0;
    if (kind == WIN_FOUND && findpanel_wheel(n * 3))
        refresh(WIN_FOUND);
    if (kind == WIN_ANYTHING && anypanel_wheel(-n * 2))
        refresh(WIN_ANYTHING);
    if (kind == WIN_FILES || kind == WIN_TEXT)
        scroll_by(kind, kind == WIN_FILES && files_get_view() == FILES_ICONS ? n : n * 3, 0);
}

/* Work done between events: the demo's progress, the desktop database's
 * scan (about 10 ms at a time) and the clock. */
/* What a help balloon says about the place (gx, gy), or false. */
static const char *const win_help[WIN_LAST + 1] = {
    [WIN_ABOUT] = "About This Computer: the version of Ninefold, the memory and what programs are running.",
    [WIN_HELP] = "Ninefold Help: how to use the desktop and the Finder.",
    [WIN_VOLUME] = "Get Info: what an item is, how large it is and where it is kept; or how full a disk is.",
    [WIN_FILES] = "A Finder window.",
    [WIN_TEXT] = "A text document, shown as read-only text.",
    [WIN_PICTURE] = "A picture. Choose Use as Desktop Picture to put it on the desktop.",
    [WIN_DESKSET] = "Desktop Settings: choose the desktop picture and how it fills the screen.",
    [WIN_KEYBOARD] = "Keyboard: choose the keyboard layout and how fast keys repeat.",
    [WIN_DATETIME] = "Date & Time: your time zone, the clock set over the internet or by hand, and a 12- or 24-hour clock.",
    [WIN_APPEARANCE] = "Appearance: choose a theme, a desktop picture, and how text and windows look.",
    [WIN_SOUND] = "Sound: choose the alert sound and the volume.",
    [WIN_NETWORK] = "Network: how this computer connects to a network.",
    [WIN_SHARING] = "Sharing: let other computers and phones in the house fetch and send files with a web browser.",
    [WIN_FOUND] = "Found Items: everything Find found. Double-click an item to open it.",
    [WIN_ANYTHING] = "Find Anything: type a few letters, and press Return to open what you meant. Command-Space brings it from anywhere.",
    [WIN_PADS] = "Controllers: what a game controller's buttons and sticks do, in each program.",
    [WIN_BLUETOOTH] = "Bluetooth: send this computer's sound to wireless headphones or a speaker.",
    [WIN_WIFI] = "Wi-Fi: choose a wireless network to join.",
    [WIN_LAUNCHER] = "Launcher: click a button once to open its item. Add aliases to the Launcher Items folder to add buttons.",
    [WIN_SAVER] = "Screen Saver: what to show when nobody is using the computer, and how soon.",
    [WIN_UPDATE] = "Software Update: install a new version of Ninefold from a file, or go back to the version before.",
    [WIN_FORCE] = "Force Quit: end a program that has stopped answering. Command-Option-Escape opens this window from anywhere.",
    [WIN_CHOOSER] = "Chooser: choose where printed pages go and the paper size.",
    [WIN_DRAWER] = "A drawer: a folder kept at the bottom of the screen. Double-click things to open them, or drag them out.",
};

static bool help_at(int gx, int gy, char *out, int cap)
{
    WindowPtr w;
    Point g = { (int16_t)gy, (int16_t)gx };
    int16_t part = FindWindow(g, &w);
    const char *t = NULL;
    switch (part) {
    case inMenuBar:
        t = "This is the menu bar. Press on a menu title to see its commands.";
        break;
    case inDrag:
        t = "This is the title bar. Drag it to move the window; click it to bring the window to the front.";
        break;
    case inGoAway:
        t = "Click the close box to close this window.";
        break;
    case inZoomIn: case inZoomOut:
        t = "Click the zoom box to switch the window between its standard size and the size you made it.";
        break;
    case inGrow:
        t = "Drag the size box to make the window larger or smaller.";
        break;
    case inCollapseBox:
        t = "Click the collapse box to roll the window up into its title bar, or to roll it down again.";
        break;
    case inContent: {
        enum win_kind k = kind_of(w);
        if (k == WIN_FILES) {
            GrafPtr save;
            GetPort(&save);
            SetPort(w);
            GlobalToLocal(&g);
            SetPort(save);
            if (files_help_at(outer_of(w), g.h, g.v, out, cap))
                return true;
        }
        t = k != WIN_NONE ? win_help[k] : "This window belongs to a program. Choose the program from the Application menu to bring it forward.";
        break;
    }
    case inDesk: {
        switch (ctlstrip_hit(gx, gy)) {
        case STRIP_TAB: t = "Click the tab to fold the Control Strip away, or to open it again."; break;
        case STRIP_PROGRAMS: t = "Programs: press to open one. The list is the Launcher's: put aliases in ninefold/Launcher Items."; break;
        case STRIP_SHARING: t = "Sharing: green while other computers here can reach this one's files, yellow while waiting for the network."; break;
        case STRIP_DISK: t = "Disks: press to see how much room is left, or to open one."; break;
        case STRIP_ACTIVITY: t = "Activity: how busy the processors have been in the last half minute. Press to see more."; break;
        case STRIP_PICTURE: t = "Desktop Picture: press to choose another."; break;
        case STRIP_KEYBOARD: t = "Keyboard: press to choose the layout."; break;
        case STRIP_CAMERA: t = "Camera: press to take a picture of the screen. It is put on the desktop."; break;
        case STRIP_CAT: t = "Edwin: press to let the cat out, send him home, give him a fish or hush him."; break;
        case STRIP_SOUND: t = "Sound: press to choose the volume."; break;
        case STRIP_NETWORK: t = "Network: the light is green while the network is connected. Press to see more."; break;
        case STRIP_THEME: t = "Appearance: press to choose a theme."; break;
        case STRIP_SLEEP: t = "Sleep: press to blank the screen, or to choose and start a screen saver. Move the mouse to come back."; break;
        default: break;
        }
        if (t)
            break;
        for (int k = 0; k < ndesk; k++)
            if (rect_contains(icon_rect(SEL_DESK + k), gx, gy)) {
                ksnprintf(out, (size_t)cap, desk[k].dir ? "\"%s\" is a folder on the desktop. Double-click it to open it."
                          : "\"%s\" is on the desktop. Double-click it to open it.", desk[k].shown);
                return true;
            }
        for (int i = 0; i < desk_icons(); i++) {
            if (!rect_contains(icon_rect(i), gx, gy) || (i == SEL_WEB && !web_browser_path(NULL, 0)))
                continue;
            if (i == SEL_BIN)
                t = files_bin_count() ? "The Bin holds items you have thrown away. Choose Empty Bin from the Special menu to delete them for good."
                  : "The Bin: drag items here to throw them away, or a disk to put it away.";
            else if (i == SEL_WEB)
                t = "Ninefold Navigator: double-click to browse the web.";
            else if (i == SEL_SD)
                t = "The SD card Ninefold started from. Double-click it to see what is on it.";
            else
                t = "A disk. Double-click it to see what is on it; drag it to the Bin to put it away.";
            break;
        }
        if (!t)
            t = "This is the desktop. Drag items here to keep them handy.";
        break;
    }
    default:
        return false;
    }
    if (!t)
        return false;
    ksnprintf(out, (size_t)cap, "%s", t);
    return true;
}

static void balloon_idle(void)
{
    static int16_t lx = -1, ly = -1;
    if (!balloon_on())
        return;
    Point p = em_mouse();
    if (em_button()) {
        balloon_hide();
        lx = -1;
        return;
    }
    if (p.h == lx && p.v == ly)
        return;
    lx = p.h;
    ly = p.v;
    char t[300];
    static char last[300];
    if (!help_at(p.h, p.v, t, sizeof t)) {
        balloon_hide();
        last[0] = 0;
        return;
    }
    if (!strcmp(t, last))
        return;                                 /* the same thing: leave the balloon where it is */
    ksnprintf(last, sizeof last, "%s", t);
    balloon_show(p.h, p.v, t);
}

static void post_arrived(int letters)
{
    const char *path = proc_path(proc_current());
    if (path && path[0])
        pet_post(letters, path);
}

static void repaint_part(rect_t r)              /* of the desktop, where it shows */
{
    static RgnHandle g;
    if (!g)
        g = NewRgn();
    SetRectRgn(g, (int16_t)MAX(r.x, 0), (int16_t)MAX(r.y, MENU_H), (int16_t)MIN(r.x + r.w, screen.w), (int16_t)MIN(r.y + r.h, screen.h));
    if (!EmptyRgn(g))
        PaintOne(0, g);
}

/* A controller's Home button: to the Games Room, or back to it. */
#define GAMES_ROOM "/boot/Applications/Games Room"
static void home_button(void)
{
    int f = proc_front();
    struct vfs_dirent st;
    if (proc_opened_by(f, "Games Room"))
        proc_ask_quit(f);
    else if (!vfs_stat(GAMES_ROOM, &st))
        proc_request_open(GAMES_ROOM);
}

/* A program crashed: open it again, or read what is known about it (2.3).
 * One that does so twice as soon as it opens is not offered again. */
static void quit_badly(const char *what)
{
    static char last[256];
    static bool soon;
    struct proc_ended e = *proc_bad_end();
    bool again = soon && e.ran_s < 20 && !strcmp(last, e.path);
    soon = e.ran_s < 20;
    ksnprintf(last, sizeof last, "%s", e.path);
    proc_notice_up(true);
    int a = 0;
    if (e.report[0] && !again) {
        Str255 t;
        c2pstr_copy(t, what);
        ParamText(t, NULL, NULL, NULL);
        a = StopAlert(ALRT_CRASHED, NULL);
    } else {
        char m[256];
        if (again)
            ksnprintf(m, sizeof m, "\"%s\" quit again as soon as it was opened. Corner Shop may have a newer one. What is known is in the Reports folder (find \"Crash Reports\").", e.name);
        error_alert(again ? m : what);
    }
    proc_notice_up(false);
    if (a == 1)
        proc_request_open(e.path);
    else if (a == 4)
        proc_request_open(e.report);
}

static void idle(void)
{
    toast_idle();
    switcher_idle();
    if (gamepad_home())
        home_button();
    rescue_alive();
    padpanel_idle();
    if (wins[WIN_PADS] && padpanel_changed())
        refresh(WIN_PADS);
    if (saver_idle() && login_wanted(true))
        log_in(true);
    if (appearance_living() && !mm_bar_hidden())
        living_idle(repaint_part);
    static char said[128];
    if (wins[WIN_DESKSET] && wm_is_visible(wins[WIN_DESKSET]) && strcmp(said, weather_text())) {
        ksnprintf(said, sizeof said, "%s", weather_text());
        refresh(WIN_DESKSET);
    }
    balloon_idle();
    christmas_idle();
    pet_idle(icon_rect(SEL_BIN));
    char post[256];
    if (pet_wants(post, sizeof post))
        proc_request_open(post);
    if (!mm_bar_hidden())
        eyes_idle();
    if (wins[WIN_APPEARANCE] && wm_is_visible(wins[WIN_APPEARANCE]) && !IsWindowCollapsed(wins[WIN_APPEARANCE]) && appearpanel_idle())
        refresh(WIN_APPEARANCE);
    if (!mm_bar_hidden() && widget_idle())
        repaint_widget(widget_rect());
    if (!mm_bar_hidden()) {
        Point at = em_mouse();
        WindowPtr above;
        rect_t part;
        cards_hover(FindWindow(at, &above) == inDesk ? cards_at(at.h, at.v) : -1);
        if (cards_idle(&part))
            repaint_part(part);
    }
    if (shot_at && timer_us() >= shot_at) {
        shot_at = 0;
        shot_screen();
    }
    static uint64_t strip_at;
    if (timer_us() >= strip_at) {               /* the Control Strip's lights and graph */
        strip_at = timer_us() + 2000000;
        if (ctlstrip_changed())
            repaint_strip(R(0, 0, 0, 0));
    }
    static uint64_t sun_at;
    if (timer_us() >= sun_at && !mm_bar_hidden()) {
        sun_at = timer_us() + 20000000;
        if (appearpanel_sun())
            repaint_all();
    }
    special_keys();
    wheel_turned();
    int force = eventsrc_take_force_quit();     /* Command-Option-Escape, in whatever program */
    if (force == 2 && proc_front() > 0) {       /* with Shift: that one goes, and nothing is asked */
        proc_force_quit(proc_front());
        force = 0;
    }
    if (eventsrc_take_anything() && !mm_bar_hidden())
        open_anything();
    if (wins[WIN_ANYTHING] && wm_is_visible(wins[WIN_ANYTHING]) && anypanel_changed())
        refresh(WIN_ANYTHING);
    if (force) {
        forcequit_opening();
        proc_bring_front(0);
        open_kind(WIN_FORCE);
    }
    if (wins[WIN_FORCE] && wm_is_visible(wins[WIN_FORCE]) && forcequit_changed())
        refresh(WIN_FORCE);
    if (rate_asked)
        ask_rate();
    if (update_said[0]) {
        char msg[sizeof update_said];
        memcpy(msg, update_said, sizeof msg);
        update_said[0] = 0;
        message(msg, update_said_no);
    }
    if (wins[WIN_UPDATE] && wm_is_visible(wins[WIN_UPDATE]) && updatepanel_changed())
        refresh(WIN_UPDATE);
    static uint64_t last_s;
    char notice[256];
    if (proc_take_notice(notice, sizeof notice))        /* an application crashed */
        quit_badly(notice);
    if (shot_take_error(notice, sizeof notice)) {
        proc_notice_up(true);
        error_alert(notice);
        proc_notice_up(false);
    }
    bool mild;
    if (files_take_alert(notice, sizeof notice, &mild)) {   /* a copy, a move, a name that couldn't be */
        proc_notice_up(true);
        message(notice, !mild);
        proc_notice_up(false);
    }
    take_drop();
    static uint64_t desk_at;
    if (timer_us() >= desk_at) {                /* items a program or a window put there */
        desk_at = timer_us() + 2000000;
        desk_rescan();
        if (drawers_rescan())
            repaint_tabs();
    }
    int nm_id;
    if (proc_take_nm_alert(notice, sizeof notice, &nm_id)) {   /* an application's notification */
        Str255 t;
        c2pstr_copy(t, notice);
        ParamText(t, NULL, NULL, NULL);
        proc_notice_up(true);
        NoteAlert(ALRT_NOTIFY, NULL);
        proc_notice_up(false);
        proc_nm_alert_done(nm_id);
    }
    static unsigned ends;
    if (proc_ends() != ends) {                  /* it may have saved files */
        ends = proc_ends();
        files_bin_changed();
        if (wins[WIN_FILES]) {
            files_reread();
            refresh(WIN_FILES);
        }
    }
    demo_progress();
    if (dt_scanning()) {
        uint64_t t0 = timer_us();
        while (dt_some() && timer_us() - t0 < 10000) { }
        if (!dt_scanning())
            refresh(WIN_VOLUME);
    }
    if (files_desktop_changed())
        refresh(WIN_FILES);
    static int bin_shown = -1, vols_shown = -1; /* the Bin's icon: full or empty; the volumes */
    int full = files_bin_count() > 0;
    if (full != bin_shown || (int)vfs_generation() != vols_shown) {
        bin_shown = full;
        vols_shown = (int)vfs_generation();
        if (icon_sel >= desk_icons() && icon_sel < SEL_DESK)
            desk_select(SEL_NONE);
        repaint_icons();
    }
    if (wins[WIN_FILES] && wm_is_visible(wins[WIN_FILES])) {
        GrafPtr save;
        GetPort(&save);
        SetPort(wins[WIN_FILES]);
        bool redraw = files_rename_idle(TickCount());
        SetPort(save);
        if (redraw)
            refresh(WIN_FILES);
    }
    if (credits_from) {
        static uint64_t credits_at;
        if (!wins[WIN_ABOUT])
            credits_from = 0;
        else if (timer_us() - credits_at > 40000) {
            credits_at = timer_us();
            refresh(WIN_ABOUT);
        }
    }
    uint64_t s = (timer_us() - g_boot_us) / 1000000;
    if (s != last_s) {
        last_s = s;
        draw_clock();
        speak_hours();
        if (reminders_due(notice, sizeof notice)) {     /* the calendar's, whatever is in front */
            Str255 t;
            snd_ui(SND_UI_REMIND);
            c2pstr_copy(t, notice);
            ParamText(t, NULL, NULL, NULL);
            proc_notice_up(true);
            NoteAlert(ALRT_NOTIFY, NULL);
            proc_notice_up(false);
        }
        bool flash = proc_nm_icon() && (s & 1);
        if (flash != nm_flash) {                /* the Application menu's title alternates */
            nm_flash = flash;
            DrawMenuBar();
        }
        cpu_sample();
        refresh(WIN_CPU);
        if (wins[WIN_ABOUT]) {                  /* when its figures change */
            static uint64_t about_sig;
            uint64_t sig = pmm_free_pages() + s / 60;
            for (int p = 1; p < MAX_PROCESSES; p++) {
                uint32_t g, u;
                if (proc_memory(p, &g, &u))
                    sig = sig * 31 + g + (u >> 10) + (uint64_t)p;
            }
            if (sig != about_sig) {
                about_sig = sig;
                refresh(WIN_ABOUT);
            }
        }
        if (datepanel_live())
            refresh(WIN_DATETIME);
        if (wins[WIN_NETWORK] && netpanel_changed())
            refresh(WIN_NETWORK);
        if (wins[WIN_SHARING] && sharepanel_changed())
            refresh(WIN_SHARING);
        static uint32_t came;                   /* files that sharing put on the disk show at once */
        struct share_status shs;
        share_get_status(&shs);
        if (shs.changes != came) {
            came = shs.changes;
            if (wins[WIN_FILES] && files_changed_outside()) {
                sync_controls(WIN_FILES);
                refresh(WIN_FILES);
            }
        }
        static uint32_t brought;                /* a program was installed or removed */
        if (package_changes() != brought) {
            brought = package_changes();
            dt_reset();
            if (files_changed_outside() && wins[WIN_FILES]) {
                sync_controls(WIN_FILES);
                refresh(WIN_FILES);
            }
        }
        if (wins[WIN_BLUETOOTH] && btpanel_changed())
            refresh(WIN_BLUETOOTH);
        static bool by_air;                     /* the sound goes somewhere else now */
        if (by_air != bluetooth_plays()) {
            by_air = !by_air;
            refresh(WIN_SOUND);
        }
        if (wins[WIN_WIFI] && wifipanel_changed())
            refresh(WIN_WIFI);
    }
    if (nf_restart_wanted) {
        nf_restart_wanted = false;
        if (quit_applications("Restart"))
            restart_now();
    }
    clock_idle();
}

/* While a modal dialog or alert is up: the other windows still update,
 * the clock still ticks and the demo still finishes. */
static bool dialog_event(const EventRecord *e)
{
    if (e->what == nullEvent)
        idle();
    else if (e->what == updateEvt && !kind_of((WindowPtr)e->message))
        return false;                       /* an application's: it draws it after the dialog */
    else
        dispatch(e);
    return true;
}

/* QuickDraw drew straight into the back buffer: present that area. */
static void qd_dirty(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    gfx_mark_dirty(R(left, top, right - left, bottom - top));
}

/* The Window Manager's gray outline: above everything (gfx.c). */
static bool show_outline(const Rect *r, int n)
{
    static rect_t b[512];
    if (n > 512)
        return false;
    for (int i = 0; i < n; i++)
        b[i] = R(r[i].left, r[i].top, r[i].right - r[i].left, r[i].bottom - r[i].top);
    return gfx_outline_set(b, n);
}

/* ---- Public ------------------------------------------------------------ */
/* QuickDraw, the ROM's resources and its fonts: early, so the start-up
 * screen can write with the System font while the SD card is read. */
static bool start_fonts(void)
{
    static int done;                        /* 0: not tried, 1: ok, -1: failed */
    if (done)
        return done > 0;
    done = -1;
    if (!screen.mac_order || !toolbox_init_quickdraw(screen.w, screen.h, screen.stride * 4)) {
        kprintf("desktop: QuickDraw is not available on this display\n");
        return false;
    }
    qd_dirty_hook = qd_dirty;
    if (!toolbox_open_rom()) {
        kprintf("desktop: the built-in resources are missing\n");
        return false;
    }
    uifonts_load();                         /* the ROM's fonts, until the System file opens */
    done = 1;
    return true;
}

static bool start_toolbox(void)
{
    if (!start_fonts())
        return false;
    mm_hooks.draw_logo = draw_logo;
    mm_hooks.draw_extras = draw_clock;
    SetDateTimeSource(clock_now, clock_set);
    mm_hooks.draw_app_icon = draw_app_icon;
    mm_hooks.right_margin = (int16_t)(136 + (eyes_on() ? EYES_W : 0));      /* the clock and the eyes */
    wm_hooks.paint_desk = paint_desk;
    qd_night_port = at_night;
    wm_hooks.outline = show_outline;
    zoom_init();
    menulayer_init();
    shadows_init();
    dm_hooks.other_event = dialog_event;
    dm_hooks.draw_icon = draw_dialog_icon;
    speak_init();
    InitWindows();
    InitMenus();
    Handle mbar = GetNewMBar(128);
    if (!mbar) {
        kprintf("desktop: no 'MBAR' 128\n");
        return false;
    }
    SetMenuBar(mbar);
    widgets_menu();
    ami_setup();
    navigator_moves_in();
    files_recent_setup();
    launcher_setup();
    files_set_spring_shown(spring_shown);
    ami_extend(GetMenuHandle(MENU_INDIGO));  /* Settings, the desk accessories and the others */
    struct vfs_dirent pd;                   /* where they keep their pages, notes and clippings */
    if (vfs_stat("/boot/ninefold/Preferences", &pd))
        vfs_mkdir("/boot/ninefold/Preferences");
    DrawMenuBar();
    eventsrc_init(screen.w, screen.h);
    proc_init();                            /* native applications */
    return true;
}

static bool desktop_started;
static void rescue(void)
{
    switch (rescue_run()) {
    case RESCUE_GO:      return;
    case RESCUE_BACK:    put_in_place(UPDATE_SWITCH); break;
    case RESCUE_INSTALL: put_in_place(UPDATE_INSTALL); break;
    case RESCUE_RESTART: bootscreen_restarting(); break;
    case RESCUE_OFF:     system_shutdown();
    }
    system_restart();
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
    /* About This Computer is in the Indigo menu; "desktop.about = on" in
     * settings.txt opens it at start-up too, as before 0.50.1 */
    if (!strcmp(settings_get("desktop.about", "off"), "on"))
        open_kind(WIN_ABOUT);
    if (!strcmp(settings_get("desktop.launcher", "off"), "on"))
        open_kind(WIN_LAUNCHER);                /* 0.72: the Launcher at start-up */
    EventRecord e;
    while (GetNextEvent(updateMask | activMask, &e))
        dispatch(&e);
    uint64_t t1 = timer_us();
    gfx_present();
    desktop_started = true;
    gfx_check();
    kprintf("desktop: drawn in %lu us, presented in %lu us\n", t1 - t0, timer_us() - t1);
}

/* How long starting took, for log.txt: on the user's own card that is the only way to know (2.3). */
static void started(const char *what)
{
    uint64_t asked, blocks;
    blk_work(&asked, &blocks);
    kprintf("start: %s at %u ms; the disks were asked %u times, for %u KB\n", what, (unsigned)(timer_us() / 1000), (unsigned)asked, (unsigned)(blocks / 2));
}

void desktop_thread(void *arg)
{
    start_fonts();
    bootscreen_fonts_ready();               /* with the System font, or the built-in one */
    bootscreen_wait_for_storage();          /* the desktop draws over the start-up screen */
    started("card ready");
    if (vfs_volume_count()) {
        welcome_before();
        gfx_hold(true);                     /* nothing is seen of the desktop before its owner is */
        rescue_note();
    }
    desktop_init((uint64_t)(uintptr_t)arg);
    if (!desktop_started)                   /* the system error is on the screen */
        for (;;)
            thread_sleep_ms(1000);
    if (vfs_volume_count() && rescue_wanted())
        rescue();
    mac68k_hooks.finder_folder = finder_folder;
    nf_post_hook = post_arrived;
    mac68k_hooks.finder_drop = finder_drop;
    mac68k_hooks.finder_hilite = finder_hilite;
    kprintf("Desktop ready (thread on core %d). Mouse, or serial keys: wasd/arrows move, space click, h press/release, ` typing, ? help.\n",
            this_cpu()->id);
    EventRecord d;
    while (GetNextEvent(diskMask, &d))
        dispatch(&d);
    if (!begin_due) {                       /* no card (yet); else begin() has somebody to ask first */
        gfx_hold(false);
        soundpanel_chime();
    }
    for (;;) {
        /* Sleep until an event, the next clock second, or (while the demo
         * runs) the next progress update. */
        uint64_t to_next = 1000000 - (timer_us() - g_boot_us) % 1000000;
        uint32_t sleep = (uint32_t)((to_next * 60 + 999999) / 1000000);
        if (pdemo_running())
            sleep = MIN(sleep, 6u);
        if (pet_on() || eyes_on() || appearance_living() || christmas_on())
            sleep = MIN(sleep, 3u);
        if (switcher_on())
            sleep = MIN(sleep, 2u);
        if (dt_scanning())
            sleep = 1;
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, MAX(sleep, 1u), 0))
            dispatch(&e);
        if (begin_due) {
            begin_due = false;
            begin();
            gfx_hold(false);
            started("desktop shown");
            nfsys_start_programs();
        }
        static bool all;
        if (!all && !begin_due && !dt_scanning()) {
            all = true;
            started("folders read");
        }
        open_requests();
        idle();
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
    gfx_text(r.x + 70, r.y + 82, "Ninefold " NINEFOLD_VERSION ". What was saved is safe. Switch off and on again;", C_SHADOW);
    gfx_text(r.x + 70, r.y + 98, "a photograph of this box helps to find out why it happened.", C_SHADOW);
    gfx_hold(false);
    gfx_present();
}
