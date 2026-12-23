/*
 * Screen Saver (0.997): which one, and after how long. Original drawing
 * and code.
 */
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "ui/saver.h"
#include "toolbox/theme.h"
#include "kprintf.h"

enum { PW = 208, PH = 156, ROW = 22 };
static const int mins[] = { 1, 2, 3, 5, 10, 15, 20, 30, 60, 0 };
static const char *const names[] = { "1 minute", "2 minutes", "3 minutes", "5 minutes", "10 minutes", "15 minutes", "20 minutes",
                                     "30 minutes", "1 hour", "Never" };
enum { NMINS = sizeof mins / sizeof *mins };

static rect_t list(rect_t c) { return R(c.x + 20, c.y + 38, 220, SAVER_KINDS * ROW + 4); }
static rect_t view(rect_t c) { return R(c.x + c.w - 20 - PW, c.y + 38, PW, PH); }
static rect_t when(rect_t c) { return R(c.x + 120, c.y + 214, 130, 20); }
static rect_t test(rect_t c) { return R(c.x + c.w - 120, c.y + 213, 100, 22); }
rect_t saverpanel_when(rect_t r) { return when(window_content(r)); }

const char *const *saverpanel_times(int *n, int *now)
{
    int m = saver_minutes(), i = 0;
    while (i < NMINS - 1 && (m <= 0 || m > mins[i]))
        i++;
    *n = NMINS;
    *now = i;
    return names;
}
void saverpanel_set_time(int i) { saver_set_minutes(mins[MIN(MAX(i, 0), NMINS - 1)]); }

void saverpanel_draw(rect_t r)
{
    static uint32_t px[PW * PH];
    static int pic = -1;
    int n, now, kind = saver_kind();
    draw_panel_frame(r, "Screen Saver");
    rect_t c = window_content(r), l = list(c), v = view(c);
    ui_text(c.x + 20, c.y + 14, "When nobody is using the computer, show:", C_BLACK);
    ui_well(l, true, false);
    for (int i = 0; i < SAVER_KINDS; i++) {
        rect_t row = R(l.x + 2, l.y + 2 + i * ROW, l.w - 4, ROW);
        if (i == kind)
            ui_fill(row, C_HILITE);
        ui_text_clipped(row.x + 8, row.y + 4, saver_name(i), row.w - 12, i == kind ? C_WHITE : C_BLACK);
    }
    if (pic != kind) {
        saver_picture(kind, px, PW, PH);
        pic = kind;
    }
    ui_bevel(R(v.x - 3, v.y - 3, v.w + 6, v.h + 6), C_PLAT_DK, C_WHITE);
    ui_frame(R(v.x - 2, v.y - 2, v.w + 4, v.h + 4), C_BLACK);
    ui_blit(v.x, v.y, PW, PH, px, PW);
    rect_t w = when(c);
    ui_text(c.x + 20, w.y + 3, "Start it after", C_BLACK);
    const char *const *t = saverpanel_times(&n, &now);
    ui_popup(w, t[now]);
    ui_button(test(c), "Try It", true);
    ui_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    ui_text_clipped(c.x + 8, c.y + c.h - 16, saver_minutes() > 0 ? "Move the mouse or press a key to come back." :
                    "It starts only from here or from the moon on the Control Strip.", c.w - 16, C_SHADOW);
}

/* 0: nothing; 1: draw again; 2: show it */
int saverpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r), l = list(c);
    if (rect_contains(test(c), x, y) || rect_contains(view(c), x, y))
        return 2;
    int i = (y - l.y - 2) / ROW;
    if (!rect_contains(l, x, y) || y < l.y + 2 || i >= SAVER_KINDS || i == saver_kind())
        return 0;
    saver_choose(i);
    return 1;
}

int saverpanel_key(int ch)
{
    int k = saver_kind(), to = MIN(MAX(k + (ch == 0x1e ? -1 : 1), 0), SAVER_KINDS - 1);
    if (ch == '\r' || ch == 3)
        return 2;
    if ((ch != 0x1e && ch != 0x1f) || to == k)
        return 0;
    saver_choose(to);
    return 1;
}
