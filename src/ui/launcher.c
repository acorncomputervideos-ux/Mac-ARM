/*
 * The Launcher (0.72; docs/DESKTOP.md): a window of large buttons, one
 * for each item in "ninefold/Launcher Items" (aliases, usually). One
 * click opens the item, as a double-click in the Finder would. Original
 * drawing and code; the idea is the classic Mac's Launcher.
 */
#include "ui/wm.h"
#include "ui/bigicon.h"
#include "ui/uidraw.h"
#include "toolbox/icons.h"
#include "toolbox/theme.h"
#include "vfs.h"
#include "kprintf.h"
#include "heap.h"

#define LAUNCH_DIR "/boot/ninefold/Launcher Items"
#define LAUNCH_MAX 24
#define BTN_W 88
#define BTN_H (38 + icon_side() + (long_names ? ui_font_height() : 0))
static bool long_names;                      /* some name needs two lines */

struct item {
    char name[VFS_MAX_NAME];
    char path[300];
    struct icon32 ic;
    bool has_ic;
};
static struct item *items;
static int nitems, pressed = -1;

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int name_cmp(const char *a, const char *b)
{
    for (; *a && lower((uint8_t)*a) == lower((uint8_t)*b); a++, b++)
        ;
    return lower((uint8_t)*a) - lower((uint8_t)*b);
}

static int entry(void *ctx, const struct vfs_dirent *e)
{
    (void)ctx;
    if (e->hidden || e->name[0] == '.' || nitems == LAUNCH_MAX)
        return 0;
    int j = nitems++;
    while (j > 0 && name_cmp(items[j - 1].name, e->name) > 0) {
        items[j] = items[j - 1];
        j--;
    }
    struct item *it = &items[j];
    ksnprintf(it->name, sizeof it->name, "%s", e->name);
    if (!e->dir) {                              /* "Mugshot alias" shows as "Mugshot" */
        size_t n = strlen(it->name), k = sizeof " alias" - 1;
        if (n > k && !strcmp(it->name + n - k, " alias"))
            it->name[n - k] = 0;
    }
    ksnprintf(it->path, sizeof it->path, "%s/%s", LAUNCH_DIR, e->name);
    char target[300];
    struct vfs_dirent d = *e, td;
    const char *ip = it->path;
    if (files_alias_target(it->path, target, sizeof target) && !vfs_stat(target, &td)) {
        d = td;                                 /* the original's own icon, without the arrow */
        ip = target;
    }
    it->has_ic = files_icon_for(ip, &d, &it->ic);
    return 0;
}

void launcher_rescan(void)
{
    if (!items)
        items = kmalloc(sizeof *items * LAUNCH_MAX);
    nitems = 0;
    if (items)
        vfs_list(LAUNCH_DIR, entry, NULL);
}

/* At start-up: the folder, with aliases of some programs if it is new. */
void launcher_setup(void)
{
    struct vfs_dirent st;
    if (vfs_stat(LAUNCH_DIR, &st) != E_NOENT)
        return;
    if (vfs_mkdir(LAUNCH_DIR))
        return;
    static const char *const first[] = { "Ninefold Navigator", "Jukebox", "Games Room", "Notes", "Daybook", "Tin Cans" };
    for (unsigned i = 0; i < sizeof first / sizeof first[0]; i++) {
        char app[96], at[160];
        ksnprintf(app, sizeof app, "/boot/Applications/%s", first[i]);
        if (vfs_stat(app, &st))
            continue;
        ksnprintf(at, sizeof at, "%s/%s alias", LAUNCH_DIR, first[i]);
        files_write_alias(at, app);
    }
}

static int columns(rect_t c) { int n = (c.w - 8) / BTN_W; return n < 1 ? 1 : n; }

static rect_t button(rect_t c, int i)
{
    int cols = columns(c), x0 = c.x + (c.w - cols * BTN_W) / 2;
    return R(x0 + (i % cols) * BTN_W + 2, c.y + 8 + (i / cols) * BTN_H, BTN_W - 4, BTN_H - 4);
}

void launcher_draw(rect_t r)
{
    draw_window_frame(r, "Launcher");
    rect_t c = window_content(r);
    ui_fill(c, C_PLAT);
    if (!items)
        launcher_rescan();
    if (!nitems) {
        ui_text(c.x + 16, c.y + 16, "Put aliases in the folder", C_BLACK);
        ui_text(c.x + 16, c.y + 34, "ninefold/Launcher Items.", C_BLACK);
        return;
    }
    char first[sizeof items->name];
    long_names = false;
    for (int i = 0; i < nitems; i++)
        long_names |= ui_text_width(items[i].name) > BTN_W - 10;
    for (int i = 0; i < nitems; i++) {
        rect_t b = button(c, i);
        if (b.y + b.h > c.y + c.h)
            break;
        bool down = i == pressed;
        rect_t in = R(b.x + 1, b.y + 1, b.w - 2, b.h - 2);
        if (ROUNDED)
            theme_box(b.x, b.y, b.x + b.w, b.y + b.h, 8, down ? (struct shade){ C_PRESSED, C_HILITE } : (struct shade){ 0xffffff, theme_mix(C_PLAT, 0x000000, 20) }, GEL_LINE, 0, !down);
        else {
        ui_fill(b, down ? C_PRESSED : C_PLAT);
        ui_frame(b, C_SHADOW);
        ui_bevel(in, down ? C_PLAT_DK : C_WHITE, down ? C_WHITE : C_PLAT_DK);
        }
        if (items[i].has_ic) {
            int n = icon_side();
            ui_blit_keyed(b.x + (b.w - n) / 2, b.y + (n > 32 ? 5 : 8), n, n, icon_face(&items[i].ic, down), n);
        }
        int at = files_name_break(items[i].name, first, sizeof first, b.w - 6), y = b.y + icon_side() + 14;
        if (at) {                               /* two lines, as in a window */
            ui_text(b.x + (b.w - ui_text_width(first)) / 2, y, first, C_BLACK);
            y += ui_font_height();
        } else if (long_names) {
            y += ui_font_height() / 2;
        }
        const char *s = items[i].name + at;
        ui_text_clipped(b.x + MAX(3, (b.w - ui_text_width(s)) / 2), y, s, b.w - 6, C_BLACK);
    }
}

int launcher_hit(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int i = 0; i < nitems; i++)
        if (rect_contains(button(c, i), x, y))
            return i;
    return -1;
}

void launcher_press(int i) { pressed = i; }

const char *launcher_name(int i) { return i >= 0 && i < nitems ? items[i].name : NULL; }
const char *launcher_path(int i) { return i >= 0 && i < nitems ? items[i].path : NULL; }
