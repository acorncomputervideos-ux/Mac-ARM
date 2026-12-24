/*
 * Sketch - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Draw with the mouse in as many windows as you like. Written the way a
 * classic Mac application is: an event loop around WaitNextEvent, menus
 * from 'MBAR'/'MENU' resources, windows from a 'WIND' template, an
 * 'ALRT' for the About box, and each window redrawn from its own record
 * of strokes on update events.
 */
#include "ninefold.h"
#include "../common/grow.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_PEN = 131 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_CLOSE = 2, I_QUIT = 4 };
enum { I_CLEAR = 3 };
enum { I_THIN = 1, I_THICK = 2, I_BLACK = 4, I_RED = 5, I_BLUE = 6 };

/* A window's drawing: a Handle of points; a point with h < 0 starts a
 * stroke and says its pen (v: size << 8 | colour). */
typedef struct { int16_t h, v; } Pt;

static const RGBColor colours[] = {
    { 0, 0, 0 }, { 0xdddd, 0x1111, 0x1111 }, { 0x1111, 0x4444, 0xdddd },
};
static int pen_size = 2, pen_colour = 0;
static bool quitting;
static int untitled = 1;

static Handle strokes_of(WindowPtr w) { return (Handle)GetWRefCon(w); }

static int npoints(Handle h) { return (int)(GetHandleSize(h) / (Size)sizeof(Pt)); }
static Pt *points(Handle h) { return (Pt *)G(rd32(h)); }   /* until the handle moves */

static void add_point(Handle h, int16_t x, int16_t y)
{
    int n = npoints(h);
    SetHandleSize(h, (Size)((n + 1) * (int)sizeof(Pt)));
    if (MemError())
        return;                                 /* full: stop recording */
    points(h)[n] = (Pt){ x, y };
}

static void set_pen(int size, int colour)
{
    PenSize((int16_t)size, (int16_t)size);
    RGBForeColor(&colours[colour]);
}

static void draw_strokes(WindowPtr w)
{
    Handle h = strokes_of(w);
    int n = npoints(h);
    Pt *p = points(h);
    for (int i = 0; i < n; i++) {
        if (p[i].h < 0) {                       /* a new stroke: its pen, then its start */
            set_pen(p[i].v >> 8, p[i].v & 0xff);
            if (i + 1 < n) {
                MoveTo(p[i + 1].h, p[i + 1].v);
                LineTo(p[i + 1].h, p[i + 1].v);
                i++;
            }
        } else {
            LineTo(p[i].h, p[i].v);
        }
    }
    PenNormal();
    RGBForeColor(&colours[0]);
}

static void new_window(void)
{
    WindowPtr w = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!w) {
        SysBeep(1);
        return;
    }
    Handle h = NewHandle(0);
    if (!h) {
        DisposeWindow(w);
        SysBeep(1);
        return;
    }
    SetWRefCon(w, (int32_t)h);
    if (untitled > 1) {
        char t[32];
        uint8_t pt[33];
        ksnprintf(t, sizeof t, "Sketch %d", untitled);
        SetWTitle(w, nf_pstr(pt, t));
        MoveWindow(w, (int16_t)(60 + 24 * (untitled % 8)), (int16_t)(80 + 24 * (untitled % 8)), false);
    }
    untitled++;
    ShowWindow(w);
    SelectWindow(w);
}

static void close_window(WindowPtr w)
{
    DisposeHandle(strokes_of(w));
    DisposeWindow(w);
}

static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), p = GetMenuHandle(M_PEN);
    if (FrontWindow()) {
        EnableItem(f, I_CLOSE);
        EnableItem(e, I_CLEAR);
    } else {
        DisableItem(f, I_CLOSE);
        DisableItem(e, I_CLEAR);
    }
    CheckItem(p, I_THIN, pen_size == 2);
    CheckItem(p, I_THICK, pen_size == 6);
    CheckItem(p, I_BLACK, pen_colour == 0);
    CheckItem(p, I_RED, pen_colour == 1);
    CheckItem(p, I_BLUE, pen_colour == 2);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    WindowPtr w = FrontWindow();
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_NEW)
            new_window();
        else if (item == I_CLOSE && w)
            close_window(w);
        else if (item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_CLEAR && w) {
            SetHandleSize(strokes_of(w), 0);
            SetPort(w);
            Rect r;
            GetPortRect(&r);
            InvalRect(&r);
        }
        break;
    case M_PEN:
        if (item == I_THIN || item == I_THICK)
            pen_size = item == I_THIN ? 2 : 6;
        else if (item >= I_BLACK && item <= I_BLUE)
            pen_colour = item - I_BLACK;
        break;
    }
    HiliteMenu(0);
}

/* Draw while the button is down, recording the stroke. */
static void track(WindowPtr w, Point start)
{
    SetPort(w);
    GlobalToLocal(&start);
    Handle h = strokes_of(w);
    add_point(h, -1, (int16_t)(pen_size << 8 | pen_colour));
    add_point(h, start.h, start.v);
    set_pen(pen_size, pen_colour);
    MoveTo(start.h, start.v);
    LineTo(start.h, start.v);
    Point last = start;
    while (StillDown()) {
        Point p;
        GetMouse(&p);
        if (p.h != last.h || p.v != last.v) {
            LineTo(p.h, p.v);
            add_point(h, p.h, p.v);
            last = p;
        }
    }
    PenNormal();
    RGBForeColor(&colours[0]);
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
    case inGrow:
    case inZoomIn:
    case inZoomOut:
        grow_window(w, part, e->where, 160, 100);
        break;
    case inGoAway:
        if (TrackGoAway(w, e->where))
            close_window(w);
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        else
            track(w, e->where);
        break;
    }
}

static void update(WindowPtr w)
{
    SetPort(w);
    BeginUpdate(w);
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
    draw_strokes(w);
    DrawGrowIcon(w);
    EndUpdate(w);
}

/* The required Apple events (R2c): a window to draw in at the start;
 * Quit when the Finder shuts down (drawings are not kept, so there is
 * nothing to ask). */
static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    new_window();
    return noErr;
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
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    while (!quitting) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            if (e.modifiers & cmdKey) {
                update_menus();
                do_command(MenuKey((int16_t)(e.message & charCodeMask)));
            }
            break;
        case updateEvt:
            update((WindowPtr)e.message);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    while (FrontWindow())
        close_window(FrontWindow());
    return 0;
}
