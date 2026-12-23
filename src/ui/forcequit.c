/*
 * Force Quit (0.994): the programs that are open, which of them have
 * stopped answering, and a button that ends one without asking it.
 * Command-Option-Escape opens it even when the program in front is stuck
 * (process.c ends such a program's turns for it). Original drawing and
 * code.
 */
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "toolbox/icons.h"
#include "toolbox/theme.h"
#include "toolbox/process.h"
#include "kprintf.h"

#define ROWS  7
#define ROW_H 22

static int pid[MAX_PROCESSES], n, top;
static bool stuck[MAX_PROCESSES];
static char chosen[64];
static bool shown_empty;

static rect_t list(rect_t c) { return R(c.x + 14, c.y + 48, c.w - 28, ROWS * ROW_H + 4); }
static rect_t quit_button(rect_t c) { return R(c.x + c.w - 114, c.y + c.h - 34, 100, 22); }
static rect_t show_button(rect_t c) { return R(c.x + c.w - 226, c.y + c.h - 34, 100, 22); }

static int chosen_row(void)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(proc_name(pid[i]) ? proc_name(pid[i]) : "", chosen))
            return i;
    return -1;
}

/* Look again: true if something is different. */
bool forcequit_changed(void)
{
    static uint32_t was;
    uint32_t sum = 0;
    n = 0;
    for (int p = 1; p < MAX_PROCESSES; p++) {
        if (!proc_name(p))
            continue;
        pid[n] = p;
        stuck[n++] = proc_hung(p);
        sum = sum * 33 + (uint32_t)p * 2 + proc_hung(p);
        for (const char *s = proc_name(p); *s; s++)
            sum = sum * 33 + (uint8_t)*s;
    }
    if (n && chosen_row() < 0) {                /* the stuck one, else the first */
        int i = 0;
        while (i < n && !stuck[i])
            i++;
        ksnprintf(chosen, sizeof chosen, "%s", proc_name(pid[i < n ? i : 0]));
    }
    int at = chosen_row();
    if (at >= 0 && at < top) top = at;
    if (at >= top + ROWS) top = at - ROWS + 1;
    top = MAX(0, MIN(top, n - ROWS));
    bool r = sum != was || shown_empty != !n;
    was = sum;
    return r;
}

/* As it opens: what is in front, or the one that is stuck. */
void forcequit_opening(void)
{
    int f = proc_front();
    chosen[0] = 0;
    for (int p = 1; p < MAX_PROCESSES; p++)
        if (proc_name(p) && proc_hung(p))
            f = p;
    if (f > 0 && proc_name(f))
        ksnprintf(chosen, sizeof chosen, "%s", proc_name(f));
    forcequit_changed();
}

void forcequit_draw(rect_t r)
{
    draw_window_frame(r, "Force Quit");
    rect_t c = window_content(r);
    ui_fill(c, C_PLAT);
    ui_text(c.x + 14, c.y + 8, "If a program has stopped answering, choose it", C_BLACK);
    ui_text(c.x + 14, c.y + 25, "and click Force Quit.", C_BLACK);
    rect_t l = list(c);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_BLACK);
    shown_empty = !n;
    if (!n)
        ui_text(l.x + 10, l.y + 8, "No programs are open.", C_SHADOW);
    for (int i = top; i < n && i < top + ROWS; i++) {
        const char *name = proc_name(pid[i]);
        if (!name)
            continue;
        rect_t row = R(l.x + 2, l.y + 2 + (i - top) * ROW_H, l.w - 4, ROW_H);
        bool on = !strcmp(name, chosen);
        if (on)
            ui_fill(row, C_HILITE);
        const struct icon32 *ic = proc_icon(pid[i]);
        if (ic) {                               /* at half its size */
            uint32_t px[16 * 16];
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    uint32_t sum[3] = { 0, 0, 0 }, k = 0;
                    for (int q = 0; q < 4; q++) {
                        uint32_t v = ic->px[(y * 2 + (q >> 1)) * ICON_SIZE + x * 2 + (q & 1)];
                        if (v >> 24)
                            continue;
                        k++;
                        sum[0] += v >> 16 & 255; sum[1] += v >> 8 & 255; sum[2] += v & 255;
                    }
                    px[y * 16 + x] = k < 2 ? 0xff000000u : sum[0] / k << 16 | sum[1] / k << 8 | sum[2] / k;
                }
            ui_blit_keyed(row.x + 6, row.y + 3, 16, 16, px, 16);
        }
        ui_text_clipped(row.x + 28, row.y + 4, name, stuck[i] ? 170 : row.w - 34, on ? C_WHITE : C_BLACK);
        if (stuck[i])
            ui_text(row.x + row.w - 8 - ui_text_width("not responding"), row.y + 4, "not responding", on ? C_WHITE : C_ERROR);
    }
    ui_text_clipped(c.x + 14, l.y + l.h + 6, "What it had not saved will be lost.", c.w - 28, C_SHADOW);
    ui_button(show_button(c), "Show", false);
    ui_button(quit_button(c), "Force Quit", true);
}

static bool act(bool quit)
{
    int i = chosen_row();
    if (i < 0)
        return false;
    if (quit) {
        proc_force_quit(pid[i]);
        chosen[0] = 0;
    } else {
        proc_bring_front(pid[i]);
    }
    return true;
}

bool forcequit_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r), l = list(c);
    if (rect_contains(quit_button(c), x, y))
        return act(true);
    if (rect_contains(show_button(c), x, y))
        return act(false);
    int i = top + (y - l.y - 2) / ROW_H;
    if (!rect_contains(l, x, y) || y < l.y + 2 || i >= n || !proc_name(pid[i]))
        return false;
    ksnprintf(chosen, sizeof chosen, "%s", proc_name(pid[i]));
    return true;
}

/* Return: Force Quit; the arrows: another one. */
bool forcequit_key(int ch)
{
    int i = chosen_row();
    if (ch == '\r' || ch == 3)
        return act(true);
    if ((ch != 0x1e && ch != 0x1f) || i < 0)
        return false;
    i = MAX(0, MIN(n - 1, i + (ch == 0x1e ? -1 : 1)));
    ksnprintf(chosen, sizeof chosen, "%s", proc_name(pid[i]) ? proc_name(pid[i]) : "");
    forcequit_changed();
    return true;
}
