/*
 * Pictures of the screen: see screenshot.h. Original code.
 *
 * The pixels are copied at once, so the picture is what was there when the
 * keys were pressed. Packing and saving take longer, so a thread does them
 * while everything goes on. The file is "Picture 1.png" (then 2, 3...) in
 * the card's Desktop Folder.
 */
#include "ui/screenshot.h"
#include "gfx/gfx.h"
#include "gfx/png.h"
#include "toolbox/eventmgr.h"
#include "toolbox/sound.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "mutex.h"
#include "sched.h"
#include "vfs.h"

#define FOLDER "/boot/Desktop Folder"

struct job { uint32_t *px; int w, h; };
static mutex_t saving = MUTEX_INIT("screenshot");
static volatile int failed;                     /* an E_ code to report, or 0 */

static void save_thread(void *arg)
{
    struct job *j = arg;
    uint8_t *png = NULL;
    uint32_t len = 0;
    int r = png_encode(j->px, j->w, j->h, j->w, &png, &len);
    if (!r) {
        mutex_lock(&saving);                    /* one at a time: each takes the next number */
        struct vfs_dirent d;
        if (vfs_stat(FOLDER, &d))
            vfs_mkdir(FOLDER);
        char path[80];
        int n = 1;
        do
            ksnprintf(path, sizeof path, FOLDER "/Picture %d.png", n);
        while (!vfs_stat(path, &d) && n++ < 9999);
        r = vfs_write_file(path, png, len);
        if (!r) {
            vfs_set_finder_info(path, FOUR_CC('P', 'N', 'G', 'f'), 0, 0);
            kprintf("screenshot: %d x %d saved as %s (%u bytes)\n", j->w, j->h, path, (unsigned)len);
        }
        mutex_unlock(&saving);
    }
    if (r) {
        failed = r;
        kprintf("screenshot: not saved (%d)\n", r);
    }
    kfree(png);
    kfree(j->px);
    kfree(j);
    thread_exit();
}

static void take(rect_t r)
{
    struct job *j = kmalloc(sizeof *j);
    uint32_t *px = j ? kmalloc((size_t)r.w * (size_t)r.h * 4) : NULL;
    if (!px) {
        kfree(j);
        failed = E_NOMEM;
        return;
    }
    gfx_capture(r, px);
    *j = (struct job){ px, r.w, r.h };
    if (!thread_create("screenshot", save_thread, j, -1)) {
        kfree(px);
        kfree(j);
        failed = E_NOMEM;
        return;
    }
    snd_ui(SND_UI_SHOT);
}

void shot_screen(void) { take(R(0, 0, screen.w, screen.h)); }

bool shot_take_error(char *buf, int cap)
{
    int r = failed;
    if (!r)
        return false;
    failed = 0;
    ksnprintf(buf, (size_t)cap, "The picture of the screen couldn't be saved: %s.", vfs_strerror(r));
    return true;
}

/* ---- an area ---- */
static bool choosing, dragging;
static Point from;

void shot_area_begin(void)
{
    if (choosing || em_button())
        return;
    static uint32_t cross[17 * 17];
    for (int y = 0; y < 17; y++)
        for (int x = 0; x < 17; x++) {
            bool line = (x == 8) != (y == 8);
            bool edge = x == 7 || x == 9 || y == 7 || y == 9;
            cross[y * 17 + x] = line ? 0xff000000u : edge ? 0xffffffffu : 0;
        }
    choosing = true;
    dragging = false;
    gfx_cursor_borrow(cross, 17, 17, 8, 8);
}

bool shot_choosing(void) { return choosing; }

static rect_t area(void)
{
    Point p = em_mouse();
    int x0 = MIN(from.h, p.h), x1 = MAX(from.h, p.h), y0 = MIN(from.v, p.v), y1 = MAX(from.v, p.v);
    return R(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

void shot_cancel(void)
{
    if (!choosing)
        return;
    choosing = dragging = false;
    gfx_cursor_return();
}

void shot_button(bool down)
{
    if (down) {
        from = em_mouse();
        dragging = true;
        return;
    }
    if (!dragging)
        return;
    rect_t r = area();
    shot_cancel();
    if (r.w > 3 && r.h > 3)                     /* a plain click: thought better of it */
        take(r);
}

/* Turn the outline's pixels over; twice puts them back. */
static void outline(rect_t r)
{
    for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x; x < r.x + r.w; x += y == r.y || y == r.y + r.h - 1 ? 1 : MAX(1, r.w - 1))
            screen.px[y * screen.stride + x] ^= __builtin_bswap32(0xffffff);
    gfx_mark_dirty(r);
}

void shot_present(void)
{
    static rect_t shown;
    if (!dragging) {
        shown.w = 0;
        gfx_present();
        return;
    }
    rect_t r = area();
    if (shown.w)
        gfx_mark_dirty(shown);                  /* where the outline was */
    outline(r);
    gfx_present();
    outline(r);                                 /* never left in what programs drew */
    shown = r;
}
