/*
 * Notes - a native Ninefold application (original code; docs/NATIVE.md).
 *
 * Short notes in windows, typed with TextEdit: the second sample
 * application, there to show the keyboard, activate events, TextEdit and
 * the Edit menu working in an application of its own, alongside the
 * Finder and Sketch. Notes are saved as text files (type 'TEXT') with the
 * File Manager and Standard File (R2), and open again with File > Open.
 * It takes the required Apple events (R2c): the Finder opens its
 * documents in it, and asks it to quit when shutting down; a changed note
 * asks to be saved before it closes. The Font and Size menus set the
 * typeface of a note (the whole note: TextEdit here is monostyled).
 * Edit > Find looks for text in the front note (upper and lower case
 * alike), from the selection on, and goes round to the start.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, ALRT_SAVE = 129, DLOG_FIND = 130 };
enum { FIND_FIND = 1, FIND_CANCEL = 2, FIND_TEXT = 4 };
enum { SAVE_SAVE = 1, SAVE_CANCEL = 2, SAVE_DONT = 3 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_FONT = 131, M_SIZE = 132 };
enum { NOTE_FONT = 3, NOTE_SIZE = 12 };     /* Ninefold Sans 12, the application font */
static const int16_t sizes[] = { 9, 10, 12, 14, 18, 24 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_OPEN = 2, I_CLOSE = 4, I_SAVE = 5, I_SAVE_AS = 6, I_QUIT = 8 };
enum { MAX_TEXT = 32000 };                  /* TextEdit's limit */
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */
#define NOTES_SIG 0x4e664e74u               /* 'NfNt' */

/* Each note window's file, if it has one. */
#define MAX_NOTES 32
static struct note { WindowPtr w; bool has_file, changed; FSSpec spec; } notes[MAX_NOTES];

static struct note *note_of(WindowPtr w)
{
    for (int i = 0; i < MAX_NOTES; i++)
        if (w && notes[i].w == w)
            return &notes[i];
    return NULL;
}
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_SELECT_ALL = 8, I_FIND = 10,
       I_FIND_AGAIN = 11 };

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
    TextFont(NOTE_FONT);
    TextSize(NOTE_SIZE);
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

static void dispose_note(WindowPtr w)
{
    struct note *n = note_of(w);
    if (n)
        n->w = 0;
    TEDispose(te_of(w));
    DisposeWindow(w);
}

static void mark_changed(WindowPtr w)
{
    struct note *n = note_of(w);
    if (n)
        n->changed = true;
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
    n->changed = false;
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

static bool same_spec(const FSSpec *a, const FSSpec *b)
{
    return a->vRefNum == b->vRefNum && a->parID == b->parID && a->name[0] == b->name[0] &&
           !memcmp(a->name + 1, b->name + 1, a->name[0]);
}

/* Open the note in this file (or bring forward its window, if it is open). */
static void open_spec(const FSSpec *spec)
{
    for (int i = 0; i < MAX_NOTES; i++)
        if (notes[i].w && notes[i].has_file && same_spec(&notes[i].spec, spec)) {
            SelectWindow(notes[i].w);
            return;
        }
    int16_t ref;
    OSErr e = FSpOpenDF(spec, fsRdPerm, &ref);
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
        n->spec = *spec;
        n->has_file = true;
        SetWTitle(w, n->spec.name);
        Rect r;
        GetPortRect(&r);
        InvalRect(&r);
    }
    DisposePtr(buf);
}

static void open_note(void)
{
    OSType types[1] = { TEXT_TYPE };
    StandardFileReply reply;
    StandardGetFile(NULL, 1, types, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile);
}

/* ---- Find ---- */
static uint8_t find_what[256];              /* a Pascal string: what Find looks for */

static uint8_t lower(uint8_t c) { return c >= 'A' && c <= 'Z' ? (uint8_t)(c | 0x20) : c; }

/* Look for find_what in the note after the selection, going round to the
 * start; select it, or beep. */
static void find_next(WindowPtr w)
{
    TEHandle te = te_of(w);
    int n = find_what[0];
    if (!te || !n)
        return;
    uint32_t b = deref(te);
    int len = (int16_t)rd16(b + teLength), from = (int16_t)rd16(b + teSelEnd);
    if (rd16(b + teSelEnd) == rd16(b + teSelStart) && from > 0)
        from = (int16_t)rd16(b + teSelStart);   /* a caret: from the caret itself */
    const uint8_t *t = G(deref(TEGetText(te)));
    for (int k = 0; k < len; k++) {
        int i = (from + k) % len;
        if (i + n > len)
            continue;
        int j = 0;
        while (j < n && lower(t[i + j]) == lower(find_what[1 + j]))
            j++;
        if (j == n) {
            TESetSelect(i, i + n, te);
            return;
        }
    }
    SysBeep(1);
}

static void find(WindowPtr w)
{
    DialogPtr d = GetNewDialog(DLOG_FIND, 0, (WindowPtr)-1);
    if (!d)
        return;
    int16_t type, item;
    Handle h;
    Rect box;
    GetDialogItem(d, FIND_TEXT, &type, &h, &box);
    SetDialogItemText(h, find_what);
    SelectDialogItemText(d, FIND_TEXT, 0, 32767);
    SetDialogDefaultItem(d, FIND_FIND);
    SetDialogCancelItem(d, FIND_CANCEL);
    do
        ModalDialog(NULL, &item);
    while (item != FIND_FIND && item != FIND_CANCEL);
    if (item == FIND_FIND)
        GetDialogItemText(h, find_what);
    DisposeDialog(d);
    if (item == FIND_FIND && w) {
        SetPort(w);
        find_next(w);
    }
}

static void handle_event(EventRecord *e);

/* Close a note, asking first whether to save it if it has changed. False
 * if the user cancelled (or the save did not happen). */
static bool close_note(WindowPtr w, bool quitting)
{
    struct note *n = note_of(w);
    if (n && n->changed) {
        uint8_t title[256];
        GetWTitle(w, title);
        HiliteMenu(0);                          /* the menu chosen from (Quit, Close) is done with */
        AEInteractWithUser(-1, NULL, NULL);     /* asked by the Finder (Shut Down): come forward */
        SelectWindow(w);
        EventRecord ev;                         /* it shows its note as it is, active, behind the alert */
        while (GetNextEvent(activMask | updateMask, &ev))
            handle_event(&ev);
        ParamText(title, (const uint8_t *)(quitting ? "\x08" "quitting" : "\x07" "closing"), NULL, NULL);
        int16_t item = CautionAlert(ALRT_SAVE, NULL);
        if (item == SAVE_CANCEL)
            return false;
        if (item == SAVE_SAVE) {
            SetPort(w);
            save(w);
            if (n->changed)
                return false;                   /* Save As was cancelled, or the write failed */
        }
    }
    dispose_note(w);
    return true;
}

/* Close every note (each may ask to be saved); false if one stays. */
static bool quit_notes(void)
{
    while (FrontWindow())
        if (!close_note(FrontWindow(), true))
            return false;
    quitting = true;
    return true;
}

/* ---- the required Apple events ---- */
static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    new_note();
    return noErr;
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    if (e != noErr)
        return e;
    int32_t n = 0;
    AECountItems(&docs, &n);
    for (int32_t i = 1; i <= n; i++) {
        FSSpec spec;
        AEKeyword key;
        DescType type;
        int32_t got;
        if (AEGetNthPtr(&docs, i, typeFSS, &key, &type, &spec, (int32_t)sizeof spec, &got) == noErr)
            open_spec(&spec);
    }
    AEDisposeDesc(&docs);
    return noErr;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return quit_notes() ? noErr : userCanceledErr;
}

/* ---- typefaces ---- */
static void set_font(WindowPtr w, int16_t family, int16_t size)
{
    TEHandle te = te_of(w);
    if (!te)
        return;
    SetPort(w);
    TextFont(family);
    TextSize(size);
    FontInfo fi;
    GetFontInfo(&fi);
    uint32_t b = deref(te);
    wr16(b + teTxFont, (uint16_t)family);
    wr16(b + teTxSize, (uint16_t)size);
    wr16(b + teLineHeight, (uint16_t)(fi.ascent + fi.descent + fi.leading));
    wr16(b + teFontAscent, (uint16_t)fi.ascent);
    TECalText(te);
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
    InvalRect(&r);
}

static int16_t font_of(WindowPtr w) { return w && te_of(w) ? (int16_t)rd16(deref(te_of(w)) + teTxFont) : -1; }
static int16_t size_of(WindowPtr w) { return w && te_of(w) ? (int16_t)rd16(deref(te_of(w)) + teTxSize) : -1; }

/* Check the front note's font and size. */
static void mark_fonts(void)
{
    MenuHandle fm = GetMenuHandle(M_FONT), sm = GetMenuHandle(M_SIZE);
    WindowPtr w = FrontWindow();
    int16_t fam = font_of(w), size = size_of(w);
    for (int i = 1; i <= CountMenuItems(fm); i++) {
        uint8_t name[256];
        int16_t id;
        GetMenuItemText(fm, (int16_t)i, name);
        GetFNum(name, &id);
        CheckItem(fm, (int16_t)i, w && id == fam);
    }
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        CheckItem(sm, (int16_t)(i + 1), w && sizes[i] == size);
}

static void update_menus(void)
{
    mark_fonts();
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT);
    bool any = FrontWindow() != 0;
    int items[] = { I_CUT, I_COPY, I_PASTE, I_CLEAR, I_SELECT_ALL, I_FIND, I_FIND_AGAIN };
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
            close_note(w, false);
        else if (item == I_QUIT)
            quit_notes();
        break;
    case M_EDIT:
        if (!te)
            break;
        if (item == I_CUT || item == I_PASTE || item == I_CLEAR)
            mark_changed(w);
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
        else if (item == I_FIND)
            find(w);
        else if (item == I_FIND_AGAIN) {
            if (find_what[0])
                find_next(w);
            else
                find(w);
        }
        break;
    case M_FONT:
        if (te) {
            uint8_t name[256];
            int16_t id;
            GetMenuItemText(GetMenuHandle(M_FONT), (int16_t)item, name);
            GetFNum(name, &id);
            set_font(w, id, size_of(w));
        }
        break;
    case M_SIZE:
        if (te && item >= 1 && item <= (int)(sizeof sizes / sizeof sizes[0]))
            set_font(w, font_of(w), sizes[item - 1]);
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
            close_note(w, false);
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
        if (c < 0x1c || c > 0x1f)               /* the arrow keys only move */
            mark_changed(w);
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
    case updateEvt:
        update((WindowPtr)e->message);
        break;
    case kHighLevelEvent:
        AEProcessAppleEvent(e);
        break;
    case activateEvt: {
        WindowPtr w = (WindowPtr)e->message;
        SetPort(w);
        if (e->modifiers & activeFlag)
            TEActivate(te_of(w));
        else
            TEDeactivate(te_of(w));
        break;
    }
    }
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    AppendResMenu(GetMenuHandle(M_FONT), 0x464f4e44u);     /* 'FOND': the installed families */
    DrawMenuBar();
    InitCursor();
    /* The first event is Open Application (a new note) or Open Documents. */
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, do_open_app, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    while (!quitting) {
        EventRecord e;
        WindowPtr f = FrontWindow();
        if (f)
            TEIdle(te_of(f));                   /* the caret blinks */
        if (!WaitNextEvent(everyEvent, &e, 15, 0))
            continue;
        handle_event(&e);
    }
    while (FrontWindow())
        dispose_note(FrontWindow());
    return 0;
}
