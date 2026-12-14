/*
 * Console - a native Ninefold application (original code; docs/APPS.md).
 *
 * The kernel log, live: the last 32 KB that Ninefold printed (the same
 * text as the serial console), following new lines while the view is at
 * the bottom. Lines that mention an error or a failure are shown in
 * amber. Console > Save Log… writes the log to a text file (Standard
 * File); Edit > Copy puts it on the scrap; Clear starts afresh.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_CONSOLE = 131 };
enum { I_ABOUT = 1 };
enum { I_SAVE_LOG = 1, I_CLOSE = 3, I_QUIT = 5 };
enum { I_COPY = 4 };
enum { I_CLEAR = 1, I_FOLLOW = 2 };
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */
#define CONSOLE_SIG 0x4e66436fu             /* 'NfCo' */

#define LOGCAP 32768
#define MAXLINES 4096
#define SBAR 16
#define STRIP 22
#define LINE_H 13
#define CHAR_W 7

static WindowPtr win;
static ControlHandle sbar;
static char text[LOGCAP];
static uint32_t text_len, seen_pos, cleared_at;
static int line_start[MAXLINES], line_len[MAXLINES], nlines;
static int top_line;
static uint32_t last_status;
static bool quitting, follow = true;

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

static RGBColor rgbc(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    return r;
}
static void rgb(uint32_t c) { RGBColor r = rgbc(c); RGBForeColor(&r); }

static Rect rect(int l, int t, int r, int b)
{
    Rect x;
    SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b);
    return x;
}

static Rect log_rect(void)
{
    Rect r;
    GetPortRect(&r);
    return rect(r.left, r.top + STRIP, r.right - SBAR + 1, r.bottom - SBAR + 1);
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

/* Does the line mention trouble? (case-insensitive "error", "fail", "can't") */
static bool troubled(const char *s, int n)
{
    static const char *const words[] = { "error", "fail", "can't", "panic" };
    for (unsigned w = 0; w < sizeof words / sizeof words[0]; w++) {
        int k = (int)strlen(words[w]);
        for (int i = 0; i + k <= n; i++) {
            int j = 0;
            while (j < k && (s[i + j] | 0x20) == words[w][j])
                j++;
            if (j == k)
                return true;
        }
    }
    return false;
}

static void draw_log(void)
{
    Rect l = log_rect();
    rgb(0x1e2228);
    PaintRect(&l);
    TextFont(kFontMono);
    TextSize(10);
    int rows = rows_in_view();
    for (int i = 0; i < rows && top_line + i < nlines; i++) {
        int k = top_line + i;
        rgb(troubled(text + line_start[k], line_len[k]) ? 0xf0b040 : 0xd8e0d0);
        MoveTo((int16_t)(l.left + 6), (int16_t)(l.top + 4 + (i + 1) * LINE_H - 3));
        DrawText(text, (int16_t)line_start[k], (int16_t)line_len[k]);
    }
    rgb(0x000000);
}

static void draw_status(void)
{
    Rect r;
    GetPortRect(&r);
    Rect s = rect(r.left, r.top, r.right, r.top + STRIP - 1);
    rgb(0xdddddd);
    PaintRect(&s);
    rgb(0x999999);
    MoveTo(s.left, s.bottom);
    LineTo(s.right, s.bottom);
    uint32_t up = TickCount() / 60;
    char b[160];
    ksnprintf(b, sizeof b, "Up %u:%02u:%02u     %d lines, %u KB of log     %s",
              (unsigned)(up / 3600), (unsigned)(up / 60 % 60), (unsigned)(up % 60), nlines,
              (unsigned)((text_len + 1023) / 1024), follow ? "Following new lines" : "Paused");
    TextFont(kFontSans);
    TextSize(10);
    rgb(0x000000);
    MoveTo((int16_t)(s.left + 6), (int16_t)(s.top + 15));
    DrawText(b, 0, (int16_t)strlen(b));
}

static void draw_all(void)
{
    Rect l = log_rect();
    Rect strip = rect(l.left, l.bottom, l.right + SBAR, l.bottom + SBAR);
    rgb(0xdddddd);
    PaintRect(&strip);
    Rect r;
    GetPortRect(&r);
    for (int i = 0; i < 3; i++) {           /* the size box */
        int o = 4 + i * 4;
        rgb(0x777777);
        MoveTo((int16_t)(r.right - o), (int16_t)(r.bottom - 2));
        LineTo((int16_t)(r.right - 2), (int16_t)(r.bottom - o));
    }
    draw_status();
    draw_log();
    DrawControls(win);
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

static void idle(void)
{
    if (!win)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(win);
    uint32_t s = TickCount() / 60;
    if (s != last_status) {
        last_status = s;
        draw_status();
    }
    if (follow && refresh_text()) {
        bool at_end = top_line >= max_top();
        split();
        if (at_end)
            top_line = max_top();
        sync_scrollbar();
        draw_log();
    }
    SetPort(save);
}

/* ---- the log as text ---- */
static void save_log(void)
{
    StandardFileReply reply;
    StandardPutFile((const uint8_t *)"\x0d" "Save log as:", (const uint8_t *)"\x0b" "console.txt", &reply);
    if (!reply.sfGood)
        return;
    OSErr e = FSpCreate(&reply.sfFile, CONSOLE_SIG, TEXT_TYPE, smSystemScript);
    int16_t ref;
    if ((e == noErr || e == dupFNErr) && (e = FSpOpenDF(&reply.sfFile, fsRdWrPerm, &ref)) == noErr) {
        int32_t n = (int32_t)text_len;
        e = FSWrite(ref, &n, text);
        if (e == noErr)
            e = SetEOF(ref, (int32_t)text_len);
        FSClose(ref);
    }
    if (e != noErr) {
        kprintf("Console: can't save the log (error %d)\n", e);
        SysBeep(1);
    }
}

static void copy_log(void)
{
    uint32_t n = MIN(text_len, 32000u);     /* TextEdit's limit */
    uint32_t from = text_len - n;
    Ptr p = NewPtr((Size)n);
    if (!p)
        return;
    char *d = G(p);
    for (uint32_t i = 0; i < n; i++)        /* TextEdit's lines end in Return */
        d[i] = text[from + i] == '\n' ? '\r' : text[from + i];
    ZeroScrap();
    PutScrap((int32_t)n, TEXT_TYPE, p);
    DisposePtr(p);
}

/* ---- menus and events ---- */
static void update_menus(void)
{
    CheckItem(GetMenuHandle(M_CONSOLE), I_FOLLOW, follow);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    SetPort(win);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_SAVE_LOG)
            save_log();
        else if (item == I_CLOSE || item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_COPY)
            copy_log();
        break;
    case M_CONSOLE:
        if (item == I_CLEAR) {
            cleared_at = klog_pos();
            seen_pos = (uint32_t)-1;
            refresh_text();
            split();
            top_line = 0;
            sync_scrollbar();
            draw_all();
        } else if (item == I_FOLLOW) {
            follow = !follow;
            draw_status();
        }
        break;
    }
    HiliteMenu(0);
}

static void resized(void)
{
    bool at_end = top_line >= max_top();
    split();
    if (at_end)
        top_line = max_top();
    top_line = MIN(top_line, max_top());
    sync_scrollbar();
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGrow: {
        Rect limit = { 120, 300, 760, 1020 };
        int32_t sz = GrowWindow(w, e->where, &limit);
        if (sz) {
            SizeWindow(w, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
            SetPort(w);
            resized();
        }
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quitting = true;
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            ControlHandle c;
            int16_t cp = FindControl(p, w, &c);
            if (cp == inThumb) {
                TrackControl(c, p, NULL);
                scroll_to(GetControlValue(c));
            } else if (cp)
                TrackControl(c, p, scroll_action);
        }
        break;
    }
}

static void key_down(const EventRecord *e)
{
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    if (e->modifiers & cmdKey) {
        update_menus();
        do_command(MenuKey((int16_t)c));
        return;
    }
    SetPort(win);
    int code = (int)((e->message & keyCodeMask) >> 8);
    int page = MAX(1, rows_in_view() - 1);
    if (code == 0x7e || c == 0x1e)      scroll_to(top_line - 1);
    else if (code == 0x7d || c == 0x1f) scroll_to(top_line + 1);
    else if (code == 0x74 || c == 0x0b) scroll_to(top_line - page);
    else if (code == 0x79 || c == 0x0c || c == ' ') scroll_to(top_line + page);
    else if (code == 0x73 || c == 0x01) scroll_to(0);
    else if (code == 0x77 || c == 0x04) scroll_to(max_top());
}

static void handle_event(EventRecord *e)
{
    switch (e->what) {
    case mouseDown:
        mouse_down(e);
        break;
    case keyDown:
    case autoKey:
        key_down(e);
        break;
    case updateEvt: {
        WindowPtr w = (WindowPtr)e->message;
        SetPort(w);
        BeginUpdate(w);
        draw_all();
        EndUpdate(w);
        break;
    }
    case activateEvt:
        SetPort(win);
        sync_scrollbar();
        break;
    case kHighLevelEvent:
        AEProcessAppleEvent(e);
        break;
    }
}

static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return noErr;
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return errAEEventNotHandled;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, do_open_app, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    Rect b = rect(0, 0, 100, SBAR);
    sbar = NewControl(win, &b, (const uint8_t *)"", true, 0, 0, 0, scrollBarProc, 0);
    seen_pos = (uint32_t)-1;
    refresh_text();
    split();
    top_line = max_top();
    sync_scrollbar();
    ShowWindow(win);
    SelectWindow(win);
    while (!quitting) {
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, 10, 0))
            handle_event(&e);
        idle();
    }
    DisposeWindow(win);
    return 0;
}
