/*
 * Almanac - a small classic Mac application, original, written for
 * Ninefold to try its List Manager and Toolbox utilities with a real
 * compiler: Retro68 and its open Multiversal Interfaces (no Apple code),
 * which declare the List Manager along with the rest of the Toolbox.
 *
 * The window lists the months of this year with their length and the
 * weekday each starts on, worked out with DateToSeconds and
 * SecondsToDate. Click or Shift-click months to select them; the line
 * under the list counts the selection, and a double-click "opens" a
 * month. File > Quit or Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <OSUtils.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <string.h>

#define P(s) ((ConstStr255Param)(s))      /* a "\p..." literal as a Str255 */

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kRows = 12, kVisible = 8, kCellHeight = 16 };

static const char *const kMonths[12] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December",
};
static const char *const kDays[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
};

static WindowPtr win;
static ListHandle list;
static Rect listFrame;              /* rView and its scroll bar, framed */
static Str255 note;                 /* what the last double-click opened */
static Boolean quitting;

/* ---- Pascal strings ---- */
static void pcat(Str255 s, const char *c)
{
    size_t n = strlen(c);
    if (n > 255u - s[0])
        n = 255u - s[0];
    memcpy(s + 1 + s[0], c, n);
    s[0] = (unsigned char)(s[0] + n);
}

static void pcatp(Str255 s, ConstStr255Param p)
{
    char c[256];
    memcpy(c, p + 1, p[0]);
    c[p[0]] = 0;
    pcat(s, c);
}

static void pnum(Str255 s, long v)
{
    Str255 t;
    NumToString(v, t);
    pcatp(s, t);
}

/* ---- the months ---- */
static unsigned long first_of(short year, short month)
{
    DateTimeRec d;
    unsigned long secs;
    memset(&d, 0, sizeof d);
    d.year = year;
    d.month = month;
    d.day = 1;
    DateToSeconds(&d, &secs);
    return secs;
}

static void fill_list(short year)
{
    Cell c = { 0, 0 };
    LSetDrawingMode(false, list);
    LAddRow(kRows, 0, list);
    for (short m = 1; m <= 12; m++) {
        unsigned long start = first_of(year, m);
        unsigned long next = m < 12 ? first_of(year, (short)(m + 1)) : first_of((short)(year + 1), 1);
        DateTimeRec d;
        SecondsToDate(start, &d);
        Str255 s = { 0 };
        pcat(s, kMonths[m - 1]);
        pcat(s, ": ");
        pnum(s, (long)((next - start) / 86400UL));
        pcat(s, " days, starts on a ");
        pcat(s, kDays[(d.dayOfWeek + 6) % 7]);
        c.v = (short)(m - 1);
        LSetCell((Ptr)s + 1, s[0], c, list);
    }
    LSetDrawingMode(true, list);
}

/* ---- drawing ---- */
static void draw_status(void)
{
    Rect r = win->portRect;
    r.top = (short)(listFrame.bottom + 6);
    EraseRect(&r);

    short n = 0;
    Cell c = { 0, 0 }, first = { -1, -1 };
    while (LGetSelect(true, &c, list)) {
        if (!n)
            first = c;
        n++;
        if (!LNextCell(true, true, &c, list))
            break;
    }
    Str255 s = { 0 };
    if (n == 0) {
        pcat(s, "No month selected.");
    } else if (n == 1) {
        pcat(s, "Selected: ");
        pcat(s, kMonths[first.v]);
    } else {
        pnum(s, n);
        pcat(s, " months selected.");
    }
    MoveTo((short)(listFrame.left), (short)(listFrame.bottom + 20));
    DrawString(s);
    if (note[0]) {
        MoveTo((short)(listFrame.left), (short)(listFrame.bottom + 38));
        DrawString(note);
    }
}

static void draw_window(void)
{
    PenState saved;
    GetPenState(&saved);                /* the frame's pen is put back as it was */
    PenSize(1, 1);
    PenPat(&qd.black);
    Rect f = listFrame;
    InsetRect(&f, -1, -1);
    FrameRect(&f);
    SetPenState(&saved);
    LUpdate(win->visRgn, list);
    draw_status();
}

/* ---- events ---- */
static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu) {
        Str255 s = { 0 };
        pcat(s, "Almanac: a Retro68 application for Ninefold.");
        BlockMoveData(s, note, s[0] + 1);
        draw_status();
    } else if (menu == kFileMenu && item == kQuitItem) {
        quitting = true;
    }
    HiliteMenu(0);
}

static void do_content(EventRecord *e)
{
    Point p = e->where;
    GlobalToLocal(&p);
    if (LClick(p, e->modifiers, list)) {    /* a double-click */
        Cell c = { 0, 0 };
        if (LGetSelect(true, &c, list)) {
            char buf[64];
            short len = sizeof buf - 1;
            LGetCell((Ptr)buf, &len, c, list);
            note[0] = 0;
            pcat(note, "Opened ");
            buf[len] = 0;
            pcat(note, buf);
        }
    }
    draw_status();
}

int main(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();

    MenuHandle apple = NewMenu(kAppleMenu, P("\p\x14"));
    AppendMenu(apple, P("\pAbout Almanac"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    unsigned long now;
    DateTimeRec today;
    GetDateTime(&now);
    SecondsToDate(now, &today);

    Str255 title = { 0 };
    pcat(title, "Almanac ");
    pnum(title, today.year);
    Rect wr = { 70, 60, 70 + 200, 60 + 330 };
    win = NewWindow(NULL, &wr, title, true, noGrowDocProc, (WindowPtr)-1, true, 0);
    SetPort(win);
    TextFont(systemFont);
    TextSize(12);

    Rect view = { 14, 14, 14 + kVisible * kCellHeight, 330 - 14 - 15 };
    Rect bounds = { 0, 0, 0, 1 };
    Point cell = { kCellHeight, (short)(view.right - view.left) };
    list = LNew(&view, &bounds, cell, 0, win, true, false, false, true);
    listFrame = view;
    listFrame.right = (short)(listFrame.right + 15);
    fill_list(today.year);

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        switch (e.what) {
        case mouseDown:
            switch (FindWindow(e.where, &w)) {
            case inMenuBar:
                do_menu(MenuSelect(e.where));
                break;
            case inDrag:
                DragWindow(w, e.where, &qd.screenBits.bounds);
                break;
            case inGoAway:
                if (TrackGoAway(w, e.where))
                    quitting = true;
                break;
            case inContent:
                if (w != FrontWindow())
                    SelectWindow(w);
                else
                    do_content(&e);
                break;
            }
            break;
        case keyDown:
            if (e.modifiers & cmdKey)
                do_menu(MenuKey((char)(e.message & charCodeMask)));
            break;
        case updateEvt:
            BeginUpdate((WindowPtr)e.message);
            draw_window();
            EndUpdate((WindowPtr)e.message);
            break;
        case activateEvt:
            LActivate((e.modifiers & activeFlag) != 0, list);
            break;
        }
    }
    LDispose(list);
    DisposeWindow(win);
    return 0;
}
