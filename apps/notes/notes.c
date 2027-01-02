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
 * Since 0.66 notes take part in drags (the Drag Manager, nfdrag.h):
 * text dragged from any program, and text files dragged from the Finder,
 * go in where they are dropped; selected text dragged out of a note goes
 * to another note, another program, or the Finder as a clipping; dragged
 * within its note, it moves.
 * Since 1.5 a note longer than its window scrolls, with a scroll bar.
 */
#include "ninefold.h"
#include "../common/grow.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, ALRT_SAVE = 129, ALRT_SORRY = 130 };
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
static struct note { WindowPtr w; bool has_file, changed; FSSpec spec; ControlHandle bar; } notes[MAX_NOTES];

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

static void text_rect(Rect *r)
{
    GetPortRect(r);
    InsetRect(r, 8, 6);
    r->right = (int16_t)(r->right - 15);        /* the scroll bar */
}

/* ---- scrolling (1.5) ---- */
/* Where the text and the window through which it shows begin and end, down the page. */
static void heights(TEHandle te, int *dest, int *top, int *bottom, int *all)
{
    uint32_t b = deref(te);
    *dest = (int16_t)rd16(b + teDestRect);
    *top = (int16_t)rd16(b + teViewRect), *bottom = (int16_t)rd16(b + teViewRect + 4);
    int n = (int16_t)rd16(b + teNLines), len = (int16_t)rd16(b + teLength);
    if (len && *((const uint8_t *)G(deref(TEGetText(te))) + len - 1) == '\r')
        n++;                                    /* the empty line after the last Return */
    *all = n * (int16_t)rd16(b + teLineHeight);
}

/* Scroll the text to begin `to` pixels down, as far as it goes. */
static void scroll_to(WindowPtr w, int to)
{
    TEHandle te = te_of(w);
    int dest, top, bottom, all;
    heights(te, &dest, &top, &bottom, &all);
    int lh = (int16_t)rd16(deref(te) + teLineHeight), most = MAX(0, all - (bottom - top));
    most = (most + lh - 1) / lh * lh;           /* whole lines */
    to = MAX(0, MIN(to, most));
    if (top - dest != to)
        TEScroll(0, (int16_t)(top - dest - to), te);
    struct note *n = note_of(w);
    if (n && n->bar) {
        if (GetControlMaximum(n->bar) != most)
            SetControlMaximum(n->bar, (int16_t)most);
        if (GetControlValue(n->bar) != to)
            SetControlValue(n->bar, (int16_t)to);
    }
}

/* After an edit: the insertion point stays in sight. */
static void follow(WindowPtr w)
{
    TEHandle te = te_of(w);
    if (!te)
        return;
    int dest, top, bottom, all;
    heights(te, &dest, &top, &bottom, &all);
    int lh = (int16_t)rd16(deref(te) + teLineHeight), asc = (int16_t)rd16(deref(te) + teFontAscent);
    Point p = TEGetPoint((int16_t)rd16(deref(te) + teSelEnd), te);
    int line = p.v - asc, at = top - dest;      /* the top of its line; how far down we are */
    if (line < top)
        at -= top - line;
    else if (line + lh > bottom)
        at += (line + lh - bottom + lh - 1) / lh * lh;
    scroll_to(w, at);
}

static void bar_moved(ControlHandle c, int16_t part)
{
    WindowPtr w = FrontWindow();
    TEHandle te = te_of(w);
    if (!te || !part)
        return;
    int dest, top, bottom, all, lh = (int16_t)rd16(deref(te) + teLineHeight);
    heights(te, &dest, &top, &bottom, &all);
    int page = MAX(lh, (bottom - top) / lh * lh - lh), at = top - dest;
    (void)c;
    scroll_to(w, part == inUpButton ? at - lh : part == inDownButton ? at + lh : part == inPageUp ? at - page :
                 part == inPageDown ? at + page : at);
}

/* The scroll bar down the right-hand side, above the corner that sizes the window. */
static void bar_rect(Rect *r)
{
    GetPortRect(r);
    SetRect(r, (int16_t)(r->right - 15), (int16_t)(r->top - 1), (int16_t)(r->right + 1), (int16_t)(r->bottom - 14));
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
    bar_rect(&r);
    n->bar = NewControl(w, &r, (const uint8_t *)"", true, 0, 0, 0, scrollBarProc, 0);
    if (untitled > 1) {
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
    char msg[120];
    ksnprintf(msg + 1, sizeof msg - 1, "Notes couldn't %s. %s", what, e == dskFulErr ? "The disk is full." :
              e == wPrErr || e == vLckdErr || e == fLckdErr || e == wrPermErr ? "It can't be written to." : "");
    msg[0] = (char)strlen(msg + 1);
    ParamText((const uint8_t *)msg, NULL, NULL, NULL);
    SysBeep(1);
    Alert(ALRT_SORRY, NULL);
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
        scroll_to(w, 0);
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
    follow(w);
    Rect r;
    text_rect(&r);
    InsetRect(&r, -8, -6);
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
        if (item == I_CUT || item == I_PASTE || item == I_CLEAR)
            follow(w);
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

/* ---- drag and drop (0.66) ---- */
static WindowPtr drag_from;                 /* the note a drag of ours started in, and what */
static int16_t from_start, from_end;

static uint32_t rd_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* a text file's contents, from an 'hfs ' flavour (an HFSFlavor, as the
 * Finder gives it: big-endian, the FSSpec at byte 10) */
static int32_t file_text(const uint8_t *hf, char *buf, int32_t room)
{
    if (rd_be32(hf) != TEXT_TYPE)
        return -1;
    FSSpec spec;
    spec.vRefNum = (int16_t)(hf[10] << 8 | hf[11]);
    spec.parID = (int32_t)rd_be32(hf + 12);
    memcpy(spec.name, hf + 16, 64);
    int16_t ref;
    if (FSpOpenDF(&spec, fsRdPerm, &ref))
        return -1;
    int32_t n = room;
    OSErr e = FSRead(ref, &n, buf);
    FSClose(ref);
    return e && e != eofErr ? -1 : n;
}

/* the drag's text: each item's 'TEXT', or its text file; how long (0: none) */
static int32_t drag_text_of(DragRef drag, char *buf, int32_t room)
{
    uint16_t items = 0;
    int32_t len = 0;
    CountDragItems(drag, &items);
    for (uint16_t i = 1; i <= items && len < room; i++) {
        ItemReference item;
        if (GetDragItemReferenceNumber(drag, i, &item))
            continue;
        int32_t size = room - len;
        FlavorFlags ff;
        if (!GetFlavorFlags(drag, item, TEXT_TYPE, &ff)) {
            if (!GetFlavorData(drag, item, TEXT_TYPE, buf + len, &size, 0))
                len += size;
            continue;
        }
        uint8_t hf[80];
        size = sizeof hf;
        if (!GetFlavorData(drag, item, flavorTypeHFS, hf, &size, 0) && size == sizeof hf) {
            int32_t got = file_text(hf, buf + len, room - len);
            if (got > 0)
                len += got;
        }
    }
    return len;
}

static bool takes(DragRef drag)
{
    uint16_t items = 0;
    CountDragItems(drag, &items);
    for (uint16_t i = 1; i <= items; i++) {
        ItemReference item;
        FlavorFlags ff;
        uint8_t hf[80];
        int32_t size = sizeof hf;
        if (GetDragItemReferenceNumber(drag, i, &item))
            continue;
        if (!GetFlavorFlags(drag, item, TEXT_TYPE, &ff))
            return true;
        if (!GetFlavorData(drag, item, flavorTypeHFS, hf, &size, 0) && size == sizeof hf && rd_be32(hf) == TEXT_TYPE)
            return true;
    }
    return false;
}

static OSErr track_note(DragTrackingMessage msg, WindowPtr w, void *refcon, DragRef drag)
{
    (void)refcon;
    if (!note_of(w))
        return noErr;
    DragAttributes a = 0;
    GetDragAttributes(drag, &a);
    if (msg == kDragTrackingEnterWindow && takes(drag) && !(a & kDragInsideSenderWindow)) {
        SetPort(w);                             /* the frame: not round the note it comes from */
        Rect r;
        GetPortRect(&r);
        RgnHandle g = NewRgn();
        RectRgn(g, &r);
        ShowDragHilite(drag, g, true);
        DisposeRgn(g);
    } else if (msg == kDragTrackingLeaveWindow) {
        HideDragHilite(drag);
    }
    return noErr;
}

static OSErr receive_note(WindowPtr w, void *refcon, DragRef drag)
{
    static char buf[MAX_TEXT];
    (void)refcon;
    TEHandle te = te_of(w);
    if (!note_of(w) || !te)
        return dragNotAcceptedErr;
    int32_t len = drag_text_of(drag, buf, sizeof buf);
    if (len <= 0)
        return dragNotAcceptedErr;
    Point m;
    GetDragMouse(drag, &m, 0);
    SetPort(w);
    GlobalToLocal(&m);
    int16_t at = TEGetOffset(m, te);
    DragAttributes a = 0;
    GetDragAttributes(drag, &a);
    bool move = drag_from == w && (a & kDragInsideSenderWindow);
    if (move) {                                 /* within its note: it moves */
        if (at >= from_start && at <= from_end)
            return noErr;                       /* onto itself: nothing to do */
        TESetSelect(from_start, from_end, te);
        TEDelete(te);
        if (at > from_end)
            at = (int16_t)(at - (from_end - from_start));
    } else if ((int32_t)rd16(deref(te) + teLength) + len > MAX_TEXT) {
        SysBeep(1);
        return dragNotAcceptedErr;
    }
    TESetSelect(at, at, te);
    TEInsert(buf, len, te);
    TESetSelect(at, at + len, te);
    follow(w);
    mark_changed(w);
    return noErr;
}

/* the selection, dragged out of its note */
static void drag_selection(WindowPtr w, TEHandle te, int16_t start, int16_t end, const EventRecord *e)
{
    DragRef drag;
    if (NewDrag(&drag))
        return;
    const char *text = (const char *)G(deref(TEGetText(te))) + start;
    uint8_t name[32];                           /* its clipping's name: the first words */
    int k = 0;
    while (k < end - start && k < 24 && text[k] != '\r')
        name[1 + k] = (uint8_t)text[k], k++;
    name[0] = (uint8_t)k;
    OSErr err = AddDragItemFlavor(drag, 1, TEXT_TYPE, text, end - start, 0);
    if (!err && k)
        err = AddDragItemFlavor(drag, 1, kFlavorTypeClippingName, name, k + 1, 0);
    /* the outline: from the selection's first line to its last */
    int16_t lh = (int16_t)rd16(deref(te) + teLineHeight);
    Point a = TEGetPoint(start, te), b = TEGetPoint(end, te);
    Rect r, tr;
    text_rect(&tr);
    if (a.v == b.v)
        SetRect(&r, a.h, (int16_t)(a.v - lh), b.h, b.v);
    else
        SetRect(&r, tr.left, (int16_t)(a.v - lh), tr.right, b.v);
    LocalToGlobal((Point *)&r.top);
    LocalToGlobal((Point *)&r.bottom);
    RgnHandle g = NewRgn();
    RectRgn(g, &r);
    drag_from = w, from_start = start, from_end = end;
    if (!err)
        TrackDrag(drag, e, g);
    drag_from = 0;
    DisposeRgn(g);
    DisposeDrag(drag);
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
        if (grow_window(w, part, e->where, 200, 100)) {
            TEHandle te = te_of(w);
            Rect r;
            text_rect(&r);
            for (int k = 0; k < 2; k++) {
                uint32_t at = deref(te) + (k ? teViewRect : teDestRect);
                wr16(at, (uint16_t)r.top), wr16(at + 2, (uint16_t)r.left);
                wr16(at + 4, (uint16_t)r.bottom), wr16(at + 6, (uint16_t)r.right);
            }
            TECalText(te);
            struct note *n = note_of(w);
            if (n && n->bar) {
                bar_rect(&r);
                MoveControl(n->bar, r.left, r.top);
                SizeControl(n->bar, (int16_t)(r.right - r.left), (int16_t)(r.bottom - r.top));
            }
            follow(w);
        }
        break;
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
            ControlHandle c;
            int16_t at = FindControl(p, w, &c);
            if (at) {
                if (at == inThumb) {
                    if (TrackControl(c, p, NULL))
                        scroll_to(w, GetControlValue(c));
                } else {
                    TrackControl(c, p, bar_moved);
                }
                break;
            }
            TEHandle te = te_of(w);
            int16_t s0 = (int16_t)rd16(deref(te) + teSelStart), s1 = (int16_t)rd16(deref(te) + teSelEnd);
            int16_t off = TEGetOffset(p, te);
            if (s0 < s1 && off > s0 && off < s1 && !(e->modifiers & shiftKey) && WaitMouseMoved(e->where)) {
                drag_selection(w, te, s0, s1, e);   /* a press in the selection that moves: a drag */
                break;
            }
            TEClick(p, (e->modifiers & shiftKey) != 0, te);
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
        follow(w);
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
    DrawControls(w);
    SetRect(&r, (int16_t)(r.right - 15), (int16_t)(r.bottom - 15), r.right, r.bottom);
    RgnHandle all = NewRgn();                   /* the corner only, not its lines across the page */
    GetClip(all);
    ClipRect(&r);
    DrawGrowIcon(w);
    SetClip(all);
    DisposeRgn(all);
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
    InstallTrackingHandler(track_note, 0, 0);       /* drags, into any note (0.66) */
    InstallReceiveHandler(receive_note, 0, 0);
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
