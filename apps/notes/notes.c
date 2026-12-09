/*
 * Notes - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Short notes in windows, typed with TextEdit: the second sample
 * application, there to show the keyboard, activate events, TextEdit and
 * the Edit menu working in an application of its own, alongside the
 * Finder and Sketch. Notes are saved as text files (type 'TEXT') with the
 * File Manager and Standard File (R2), and open again with File > Open.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_OPEN = 2, I_CLOSE = 4, I_SAVE = 5, I_SAVE_AS = 6, I_QUIT = 8 };
enum { MAX_TEXT = 32000 };                  /* TextEdit's limit */
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */
#define NOTES_SIG 0x4e664e74u               /* 'NfNt' */

/* Each note window's file, if it has one. */
#define MAX_NOTES 32
static struct note { WindowPtr w; bool has_file; FSSpec spec; } notes[MAX_NOTES];

static struct note *note_of(WindowPtr w)
{
    for (int i = 0; i < MAX_NOTES; i++)
        if (w && notes[i].w == w)
            return &notes[i];
    return NULL;
}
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

static WindowPtr new_note(void)
{
    struct note *n = note_of(0);
    for (int i = 0; i < MAX_NOTES && !n; i++)
        if (!notes[i].w)
            n = &notes[i];
    WindowPtr w = n ? GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass) : 0;
    if (!w) {
        SysBeep(1);
        return 0;
    }
    SetPort(w);
    Rect r;
    text_rect(&r);
    TEHandle te = TENew(&r, &r);
    if (!te) {
        DisposeWindow(w);
        SysBeep(1);
        return 0;
    }
    SetWRefCon(w, (int32_t)te);
    memset(n, 0, sizeof *n);
    n->w = w;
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
    return w;
}

static void close_note(WindowPtr w)
{
    struct note *n = note_of(w);
    if (n)
        n->w = 0;
    TEDispose(te_of(w));
    DisposeWindow(w);
}

/* ---- files ---- */
static void file_error(const char *what, OSErr e)
{
    kprintf("Notes: can't %s (error %d)\n", what, e);
    SysBeep(1);
}

/* Write the note's text to its file: the data fork, a 'TEXT' file of
 * ours, created if it isn't there yet. */
static bool write_note(WindowPtr w, struct note *n)
{
    TEHandle te = te_of(w);
    int32_t len = (int16_t)rd16(deref(te) + teLength);
    Handle text = TEGetText(te);
    OSErr e = FSpCreate(&n->spec, NOTES_SIG, TEXT_TYPE, smSystemScript);
    if (e != noErr && e != dupFNErr) {
        file_error("create the file", e);
        return false;
    }
    int16_t ref;
    if ((e = FSpOpenDF(&n->spec, fsRdWrPerm, &ref)) != noErr) {
        file_error("open the file", e);
        return false;
    }
    int32_t count = len;
    HLock(text);
    e = FSWrite(ref, &count, G(deref(text)));
    HUnlock(text);
    if (e == noErr)
        e = SetEOF(ref, len);
    OSErr ce = FSClose(ref);
    if (e == noErr)
        e = ce;
    if (e != noErr) {
        file_error("write the file", e);
        return false;
    }
    return true;
}

static void save_as(WindowPtr w)
{
    struct note *n = note_of(w);
    if (!n)
        return;
    uint8_t title[256];
    GetWTitle(w, title);
    StandardFileReply reply;
    StandardPutFile((const uint8_t *)"\x0d" "Save note as:", title, &reply);
    if (!reply.sfGood)
        return;
    if (reply.sfReplacing)
        FSpDelete(&reply.sfFile);
    n->spec = reply.sfFile;
    n->has_file = true;
    if (write_note(w, n))
        SetWTitle(w, n->spec.name);
}

static void save(WindowPtr w)
{
    struct note *n = note_of(w);
    if (n && n->has_file)
        write_note(w, n);
    else
        save_as(w);
}

static void open_note(void)
{
    OSType types[1] = { TEXT_TYPE };
    StandardFileReply reply;
    StandardGetFile(NULL, 1, types, &reply);
    if (!reply.sfGood)
        return;
    int16_t ref;
    OSErr e = FSpOpenDF(&reply.sfFile, fsRdPerm, &ref);
    if (e != noErr) {
        file_error("open the file", e);
        return;
    }
    int32_t len = 0;
    GetEOF(ref, &len);
    if (len > MAX_TEXT)
        len = MAX_TEXT;                         /* TextEdit holds 32000 characters */
    Ptr buf = NewPtr(len ? len : 1);
    if (!buf) {
        FSClose(ref);
        file_error("make room for the text", memFullErr);
        return;
    }
    e = FSRead(ref, &len, G(buf));
    FSClose(ref);
    if (e != noErr && e != eofErr) {
        DisposePtr(buf);
        file_error("read the file", e);
        return;
    }
    WindowPtr w = new_note();
    if (w) {
        struct note *n = note_of(w);
        TEHandle te = te_of(w);
        TESetText(G(buf), len, te);
        TESetSelect(0, 0, te);
        n->spec = reply.sfFile;
        n->has_file = true;
        SetWTitle(w, n->spec.name);
        Rect r;
        GetPortRect(&r);
        InvalRect(&r);
    }
    DisposePtr(buf);
}

static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT);
    bool any = FrontWindow() != 0;
    int items[] = { I_CUT, I_COPY, I_PASTE, I_CLEAR, I_SELECT_ALL };
    if (any) {
        EnableItem(f, I_CLOSE);
        EnableItem(f, I_SAVE);
        EnableItem(f, I_SAVE_AS);
    } else {
        DisableItem(f, I_CLOSE);
        DisableItem(f, I_SAVE);
        DisableItem(f, I_SAVE_AS);
    }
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
        else if (item == I_OPEN)
            open_note();
        else if (item == I_SAVE && w)
            save(w);
        else if (item == I_SAVE_AS && w)
            save_as(w);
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
