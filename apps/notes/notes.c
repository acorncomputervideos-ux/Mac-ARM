/*
 * Notes - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Short notes in windows, typed with TextEdit: the second sample
 * application, there to show the keyboard, activate events, TextEdit and
 * the Edit menu working in an application of its own, alongside the
 * Finder and Sketch. Notes are not saved yet (no File Manager calls for
 * applications so far).
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_CLOSE = 2, I_QUIT = 4 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_SELECT_ALL = 8 };

static bool quitting;
static int untitled = 1;

static TEHandle te_of(WindowPtr w) { return w ? (TEHandle)GetWRefCon(w) : 0; }

static const char welcome[] =
    "This is Notes, a native Ninefold application.\r\r"
    "Type here. Cut, Copy and Paste are in the Edit menu, with their usual "
    "keys. Each note is a window of its own; File > New makes another.";

static void text_rect(Rect *r)
{
    GetPortRect(r);
    InsetRect(r, 6, 4);
}

static void new_note(void)
{
    WindowPtr w = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!w) {
        SysBeep(1);
        return;
    }
    SetPort(w);
    Rect r;
    text_rect(&r);
    TEHandle te = TENew(&r, &r);
    if (!te) {
        DisposeWindow(w);
        SysBeep(1);
        return;
    }
    SetWRefCon(w, (int32_t)te);
    if (untitled == 1) {
        TESetText(welcome, (int32_t)strlen(welcome), te);
        TESetSelect(32767, 32767, te);
    } else {
        char t[32];
        uint8_t pt[33];
        ksnprintf(t, sizeof t, "Note %d", untitled);
        SetWTitle(w, nf_pstr(pt, t));
        MoveWindow(w, (int16_t)(120 + 24 * (untitled % 8)), (int16_t)(100 + 24 * (untitled % 8)), false);
    }
    untitled++;
    ShowWindow(w);
    SelectWindow(w);
}

static void close_note(WindowPtr w)
{
    TEDispose(te_of(w));
    DisposeWindow(w);
}

static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT);
    bool any = FrontWindow() != 0;
    int items[] = { I_CUT, I_COPY, I_PASTE, I_CLEAR, I_SELECT_ALL };
    if (any)
        EnableItem(f, I_CLOSE);
    else
        DisableItem(f, I_CLOSE);
    for (unsigned i = 0; i < sizeof items / sizeof items[0]; i++) {
        if (any)
            EnableItem(e, (int16_t)items[i]);
        else
            DisableItem(e, (int16_t)items[i]);
    }
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    WindowPtr w = FrontWindow();
    TEHandle te = te_of(w);
    if (w)
        SetPort(w);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_NEW)
            new_note();
        else if (item == I_CLOSE && w)
            close_note(w);
        else if (item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (!te)
            break;
        if (item == I_CUT)
            TECut(te);
        else if (item == I_COPY)
            TECopy(te);
        else if (item == I_PASTE)
            TEPaste(te);
        else if (item == I_CLEAR)
            TEDelete(te);
        else if (item == I_SELECT_ALL)
            TESetSelect(0, 32767, te);
        break;
    }
    HiliteMenu(0);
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
    case inGoAway:
        if (TrackGoAway(w, e->where))
            close_note(w);
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            TEClick(p, (e->modifiers & shiftKey) != 0, te_of(w));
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
    WindowPtr w = FrontWindow();
    if (w) {
        SetPort(w);
        TEKey(c, te_of(w));
    }
}

static void update(WindowPtr w)
{
    SetPort(w);
    BeginUpdate(w);
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
    TEUpdate(&r, te_of(w));
    EndUpdate(w);
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    new_note();
    while (!quitting) {
        EventRecord e;
        WindowPtr f = FrontWindow();
        if (f)
            TEIdle(te_of(f));                   /* the caret blinks */
        if (!WaitNextEvent(everyEvent, &e, 15, 0))
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            key_down(&e);
            break;
        case updateEvt:
            update((WindowPtr)e.message);
            break;
        case activateEvt: {
            WindowPtr w = (WindowPtr)e.message;
            SetPort(w);
            if (e.modifiers & activeFlag)
                TEActivate(te_of(w));
            else
                TEDeactivate(te_of(w));
            break;
        }
        }
    }
    while (FrontWindow())
        close_note(FrontWindow());
    return 0;
}
