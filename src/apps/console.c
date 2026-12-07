/*
 * Console (original): the kernel log and the system's state, live.
 *
 * Shows the last 32 KB that the kernel printed (the same text as the
 * serial console), following new lines while the view is at the bottom.
 * A strip at the top shows uptime, memory and the load on each core.
 * Console > Save Log writes the log to Documents/console.txt.
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/textedit.h"
#include "toolbox/dialogs.h"
#include "percpu.h"
#include "heap.h"
#include "pmm.h"
#include "timer.h"
#include "vfs.h"
#include "kprintf.h"

#define LOGCAP 32768
#define MAXLINES 4096
#define SBAR 16
#define STRIP 22
#define LINE_H 13
#define CHAR_W 7

enum { M_SAVE = 1, M_CLEAR = 2 };

static WindowPtr win;
static ControlHandle sbar;
static char text[LOGCAP];
static uint32_t text_len, seen_pos, cleared_at;
static int line_start[MAXLINES], line_len[MAXLINES], nlines;
static int top_line;
static uint64_t boot_us;
static uint32_t last_status_s;

static Rect log_rect(void)
{
    Rect r;
    GetPortRect(&r);
    return app_rect(r.left, r.top + STRIP, r.right - SBAR + 1, r.bottom - SBAR + 1);   /* above the size box's strip */
}

static int rows_in_view(void)
{
    Rect l = log_rect();
    return MAX(1, (l.bottom - l.top - 6) / LINE_H);
}

static int cols(void)
{
    Rect l = log_rect();
    return MAX(10, (l.right - l.left - 12) / CHAR_W);
}

/* Lines, wrapped to the window's width. */
static void split(void)
{
    int w = cols();
    nlines = 0;
    int s = 0;
    for (uint32_t i = 0; i <= text_len && nlines < MAXLINES; i++) {
        if (i == text_len || text[i] == '\n' || (int)i - s >= w) {
            if (i == text_len && i == (uint32_t)s)
                break;
            line_start[nlines] = s;
            line_len[nlines] = (int)i - s;
            nlines++;
            s = (i < text_len && text[i] == '\n') ? (int)i + 1 : (int)i;
        }
    }
    if (nlines == MAXLINES) {                 /* too many: keep the newest */
        int drop = MAXLINES / 4;
        memmove(line_start, line_start + drop, sizeof(int) * (size_t)(MAXLINES - drop));
        memmove(line_len, line_len + drop, sizeof(int) * (size_t)(MAXLINES - drop));
        nlines -= drop;
    }
}

static int max_top(void) { return MAX(0, nlines - rows_in_view()); }

static void sync_scrollbar(void)
{
    Rect r;
    GetPortRect(&r);
    MoveControl(sbar, (int16_t)(r.right - SBAR + 1), (int16_t)(r.top + STRIP - 1));
    SizeControl(sbar, SBAR, (int16_t)(r.bottom - r.top - STRIP - SBAR + 3));
    SetControlMaximum(sbar, (int16_t)MIN(max_top(), 32767));
    SetControlValue(sbar, (int16_t)top_line);
    HiliteControl(sbar, win == FrontWindow() && max_top() > 0 ? 0 : kControlInactivePart);
}

static void draw_log(void)
{
    Rect l = log_rect();
    app_rgb(0x1e2228);
    PaintRect(&l);
    TextFont(kFontMono);
    TextSize(10);
    app_rgb(0xd8e0d0);
    int rows = rows_in_view();
    for (int i = 0; i < rows && top_line + i < nlines; i++) {
        int k = top_line + i;
        MoveTo((int16_t)(l.left + 6), (int16_t)(l.top + 4 + (i + 1) * LINE_H - 3));
        DrawText(text, (int16_t)line_start[k], (int16_t)line_len[k]);
    }
    app_rgb(0x000000);
}

static void draw_status(void)
{
    Rect r;
    GetPortRect(&r);
    Rect s = app_rect(r.left, r.top, r.right, r.top + STRIP);
    app_rgb(0xdddddd);
    PaintRect(&s);
    app_rgb(0x999999);
    MoveTo(s.left, (int16_t)(s.bottom - 1));
    LineTo(s.right, (int16_t)(s.bottom - 1));
    uint64_t up = (timer_us() - boot_us) / 1000000;
    char b[160];
    int n = ksnprintf(b, sizeof b, "Up %u:%02u:%02u   Free %u MB   Kernel heap %u KB   Cores:",
                      (unsigned)(up / 3600), (unsigned)(up / 60 % 60), (unsigned)(up % 60),
                      (unsigned)(pmm_free_pages() / 256), (unsigned)(heap_bytes_in_use() / 1024));
    for (int i = 0; i < MAX_CPUS && n < (int)sizeof b - 8; i++)
        if (cpus[i].online)
            n += ksnprintf(b + n, sizeof b - (size_t)n, " %u%%", (unsigned)cpus[i].load_pct);
    TextFont(kFontSans);
    TextSize(10);
    app_rgb(0x000000);
    app_text(s.left + 6, s.top + 15, b);
}

/* New log text since last time; true if anything changed. */
static bool refresh_text(void)
{
    uint32_t pos = klog_pos();
    if (pos == seen_pos)
        return false;
    seen_pos = pos;
    uint32_t start;
    text_len = klog_copy(cleared_at, text, LOGCAP, &start);
    return true;
}

static void scroll_to(int t)
{
    t = MAX(0, MIN(t, max_top()));
    if (t == top_line)
        return;
    top_line = t;
    SetControlValue(sbar, (int16_t)top_line);
    draw_log();
}

static void con_open(WindowPtr w)
{
    win = w;
    boot_us = 0;
    Rect b = app_rect(0, 0, 100, SBAR);
    sbar = NewControl(w, &b, (const uint8_t *)"", true, 0, 0, 0, scrollBarProc, 0);
    seen_pos = (uint32_t)-1;
    refresh_text();
    split();
    top_line = max_top();
    sync_scrollbar();
}

static void con_draw(WindowPtr w)
{
    Rect l = log_rect();
    Rect strip = app_rect(l.left, l.bottom, l.right, l.bottom + SBAR);
    EraseRect(&strip);
    draw_status();
    draw_log();
}

static void con_idle(WindowPtr w)
{
    uint32_t s = (uint32_t)(timer_us() / 1000000);
    if (s != last_status_s) {
        last_status_s = s;
        draw_status();
    }
    if (!refresh_text())
        return;
    bool follow = top_line >= max_top();
    split();
    if (follow)
        top_line = max_top();
    sync_scrollbar();
    draw_log();
}

static void scroll_action(ControlHandle c, int16_t part)
{
    int page = MAX(1, rows_in_view() - 1);
    switch (part) {
    case inUpButton:   scroll_to(top_line - 1); break;
    case inDownButton: scroll_to(top_line + 1); break;
    case inPageUp:     scroll_to(top_line - page); break;
    case inPageDown:   scroll_to(top_line + page); break;
    case inThumb:      scroll_to(GetControlValue(c)); break;
    }
}

static void con_click(WindowPtr w, Point p, const EventRecord *e)
{
    ControlHandle c;
    if (FindControl(p, w, &c))
        TrackControl(c, p, scroll_action);
}

static bool con_key(WindowPtr w, const EventRecord *e)
{
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    int code = (int)((e->message & keyCodeMask) >> 8);
    int page = MAX(1, rows_in_view() - 1);
    if (code == 0x7e || c == 0x1e)      scroll_to(top_line - 1);
    else if (code == 0x7d || c == 0x1f) scroll_to(top_line + 1);
    else if (code == 0x74 || c == 0x0b) scroll_to(top_line - page);
    else if (code == 0x79 || c == 0x0c || c == ' ') scroll_to(top_line + page);
    else if (code == 0x73 || c == 0x01) scroll_to(0);
    else if (code == 0x77 || c == 0x04) scroll_to(max_top());
    else return false;
    return true;
}

static void con_activate(WindowPtr w, bool active) { sync_scrollbar(); }

static void con_resized(WindowPtr w)
{
    bool follow = top_line >= max_top();
    split();
    if (follow)
        top_line = max_top();
    top_line = MIN(top_line, max_top());
    sync_scrollbar();
}

static void con_command(WindowPtr w, int item)
{
    if (item == M_CLEAR) {
        cleared_at = klog_pos();
        seen_pos = (uint32_t)-1;
        refresh_text();
        split();
        top_line = 0;
        sync_scrollbar();
        app_inval(w);
    } else if (item == M_SAVE) {
        char dir[200], p[240];
        if (!app_documents_folder(dir, sizeof dir)) {
            app_alert("There is no disk that Ninefold may write to. Add the file ninefold/allow-writes to the SD card.");
            return;
        }
        ksnprintf(p, sizeof p, "%s/console.txt", dir);
        int err = vfs_write_file(p, text, text_len);
        char m[200];
        if (err)
            ksnprintf(m, sizeof m, "The log could not be saved: %s.", vfs_strerror(err));
        else
            ksnprintf(m, sizeof m, "The log was saved as Documents/console.txt.");
        if (err)
            app_alert(m);
        else
            app_note(m);
    }
}

static bool con_can_edit(WindowPtr w, int cmd) { return cmd == EDIT_COPY && text_len; }

static void con_edit(WindowPtr w, int cmd)
{
    if (cmd != EDIT_COPY)
        return;
    static char buf[LOGCAP];                /* TextEdit's lines end in Return */
    for (uint32_t i = 0; i < text_len; i++)
        buf[i] = text[i] == '\n' ? '\r' : text[i];
    te_set_scrap(buf, (int32_t)MIN(text_len, 32000u));
}

const struct app app_console = {
    .name = "Console", .width = 640, .height = 380, .min_w = 300, .min_h = 120,
    .left = 60, .top = 360,
    .flags = APP_GROW | APP_SCROLLBARS,
    .menu_title = "Console", .menu_items = "Save Log;Clear",
    .open = con_open, .draw = con_draw, .click = con_click, .key = con_key,
    .activate = con_activate, .idle = con_idle, .resized = con_resized, .command = con_command,
    .edit = con_edit, .can_edit = con_can_edit,
};
