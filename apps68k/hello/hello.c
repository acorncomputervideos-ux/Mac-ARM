/*
 * Hello 68k: a small classic Macintosh application, compiled to 68k code
 * (original code; docs/MAC68K.md). It does what a first Mac program
 * does: sets up the Toolbox, puts up a menu bar and a window, and runs an
 * event loop. Clicks in the window leave circles; the Shape menu picks
 * what they look like. Nothing in it is Ninefold-specific: it calls the
 * Toolbox through A-line traps, as any Mac application does.
 */
#include "Mac.h"

enum { mApple = 128, mFile = 129, mEdit = 130, mShape = 131 };
enum { iAbout = 1, iClose = 1, iQuit = 3 };
enum { kMaxSpots = 64 };

static WindowPtr win;
static short shape = 1;                     /* Shape menu item: 1 circle, 2 square, 3 ring */
static Point spots[kMaxSpots];
static short nspots;
static long clicks;
static Boolean done;

static const RGBColor kColors[] = {
    { 0x6600, 0x2300, 0x9700 }, { 0xD000, 0x3000, 0x3000 }, { 0x1000, 0x7000, 0xD000 },
    { 0x2000, 0x9000, 0x3000 }, { 0xE000, 0x9000, 0x1000 },
};

static void draw_spot(short i)
{
    Rect r;
    SetRect(&r, spots[i].h - 12, spots[i].v - 12, spots[i].h + 12, spots[i].v + 12);
    RGBForeColor(&kColors[i % 5]);
    if (shape == 1)
        PaintOval(&r);
    else if (shape == 2)
        PaintRect(&r);
    else {
        PenSize(3, 3);
        FrameOval(&r);
        PenNormal();
    }
    ForeColor(blackColor);
}

static void draw_window(void)
{
    Rect r = win->portRect;
    EraseRect(&r);
    TextFont(systemFont);
    TextSize(12);
    MoveTo(16, 24);
    DrawString("\pHello from 68k code!");
    TextFont(applFont);
    TextSize(9);
    MoveTo(16, 42);
    DrawString("\pThis window was opened by a 68020 program, through A-line traps.");
    MoveTo(16, 56);
    DrawString("\pClick to leave a mark. Clicks so far: ");
    Str255 n;
    NumToString(clicks, n);
    DrawString(n);
    SetRect(&r, 16, 66, (short)(win->portRect.right - 16), 67);
    PaintRect(&r);
    for (short i = 0; i < nspots; i++)
        draw_spot(i);
}

static void set_shape(short item)
{
    MenuHandle m = GetMenuHandle(mShape);
    CheckItem(m, shape, false);
    shape = item;
    CheckItem(m, shape, true);
    InvalRect(&win->portRect);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    switch (menu) {
    case mApple:
        if (item == iAbout)
            NoteAlert(128, nil);
        break;
    case mFile:
        if (item == iQuit || item == iClose)
            done = true;
        break;
    case mShape:
        set_shape(item);
        break;
    }
    HiliteMenu(0);
}

static void do_click(EventRecord *e)
{
    WindowPtr w;
    short part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        do_menu(MenuSelect(e->where));
        break;
    case inDrag:
        DragWindow(w, e->where, &qd.screenBits.bounds);
        break;
    case inGoAway:
        if (TrackGoAway(w, e->where))
            done = true;
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
            break;
        }
        SetPort(w);
        Point p = e->where;
        GlobalToLocal(&p);
        if (p.v < 72)
            break;
        if (nspots == kMaxSpots) {
            nspots = 0;
            InvalRect(&w->portRect);
        }
        spots[nspots] = p;
        draw_spot(nspots++);
        clicks++;
        Rect r;
        SetRect(&r, 0, 44, w->portRect.right, 60);
        InvalRect(&r);
        break;
    }
}

int main(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(0);
    InitCursor();
    FlushEvents(everyEvent, 0);

    SetMenuBar(GetNewMBar(128));
    AppendResMenu(GetMenuHandle(mApple), 'DRVR');
    CheckItem(GetMenuHandle(mShape), shape, true);
    DrawMenuBar();

    win = GetNewCWindow(128, nil, WindowFirst);
    SetPort(win);

    while (!done) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, nil))
            continue;
        switch (e.what) {
        case mouseDown:
            do_click(&e);
            break;
        case keyDown:
        case autoKey:
            if (e.modifiers & cmdKey)
                do_menu(MenuKey((short)(e.message & charCodeMask)));
            break;
        case updateEvt:
            if ((WindowPtr)e.message == win) {
                BeginUpdate(win);
                draw_window();
                EndUpdate(win);
            }
            break;
        }
    }
    return 0;
}
