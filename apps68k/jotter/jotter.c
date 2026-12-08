/*
 * Jotter: a small classic Macintosh text editor, compiled to 68k code
 * (original code; docs/MAC68K.md). One document at a time, in a window
 * with TextEdit and a scroll bar. It opens and saves plain text files
 * through Standard File and the File Manager, and opens the document the
 * Finder launched it with. It keeps each document's window position and
 * selection in a 'JSTA' resource in the document's resource fork, as
 * classic editors did. Like Hello 68k, it is an ordinary Mac application:
 * nothing in it is Ninefold-specific.
 */
#include "Mac.h"

enum { mApple = 128, mFile = 129, mEdit = 130 };
enum { iAbout = 1 };
enum { iNew = 1, iOpen = 2, iClose = 4, iSave = 5, iSaveAs = 6, iQuit = 8 };
enum { iUndo = 1, iCut = 3, iCopy = 4, iPaste = 5, iClear = 6, iSelectAll = 8 };
enum { kAbout = 128, kSaveChanges = 129, kError = 130 };
enum { kMaxText = 32000 };
#define kCreator 'NfJt'
#define kTextType 'TEXT'
#define kStateType 'JSTA'
enum { kStateID = 128 };
/* 'JSTA' 128: the window's top left (global), the selection, the top line */
struct jsta { short top, left, sel_start, sel_end, line; };

/* TERec fields (Inside Macintosh: Text, 2-74) */
#define TE_SHORT(te, off) (*(short *)(*(te) + (off)))
enum { teDestRect = 0, teViewRect = 8, teLineHeight = 24, teSelStart = 32, teSelEnd = 34,
       teLength = 60, teNLines = 94, teLineStarts = 96 };

static WindowPtr win;
static TEHandle te;
static ControlHandle bar;
static Boolean done, dirty, has_file, unix_eol;
static FSSpec file;
static Str63 title;

/* ---- alerts ---- */
static void error(const char *what, OSErr e)
{
    Str255 s, n;
    CopyCStringToPascal(what, s);
    NumToString(e, n);
    ParamText(s, n, nil, nil);
    StopAlert(kError, nil);
}

/* ---- the window ---- */
static void text_rect(Rect *r)
{
    *r = win->portRect;
    r->right -= 15;
    r->top += 4;
    r->left += 4;
    r->right -= 4;
    r->bottom -= 4;
}

static short visible_lines(void)
{
    Rect v = *(Rect *)(*te + teViewRect);
    short lh = TE_SHORT(te, teLineHeight);
    return lh ? (short)((v.bottom - v.top) / lh) : 1;
}

static short top_line(void)
{
    Rect v = *(Rect *)(*te + teViewRect), d = *(Rect *)(*te + teDestRect);
    short lh = TE_SHORT(te, teLineHeight);
    return lh ? (short)((v.top - d.top) / lh) : 0;
}

static void scroll_to(short line)
{
    short lines = TE_SHORT(te, teNLines), max = lines - visible_lines();
    if (max < 0)
        max = 0;
    if (line > max)
        line = max;
    if (line < 0)
        line = 0;
    SetControlMaximum(bar, max);
    short now = top_line();
    if (line != now)
        TEScroll(0, (short)((now - line) * TE_SHORT(te, teLineHeight)), te);
    SetControlValue(bar, line);
}

/* keep the insertion point in view */
static void show_caret(void)
{
    short sel = TE_SHORT(te, teSelStart), n = TE_SHORT(te, teNLines), line = 0;
    for (short i = 0; i < n; i++)
        if (TE_SHORT(te, teLineStarts + 2 * i) <= sel)
            line = i;
    short top = top_line(), vis = visible_lines();
    if (line < top)
        scroll_to(line);
    else if (line >= top + vis)
        scroll_to((short)(line - vis + 1));
    else
        scroll_to(top);
}

static void set_title(ConstStr255Param name)
{
    memcpy(title, name, (unsigned long)(name[0] > 63 ? 63 : name[0]) + 1);
    if (title[0] > 63)
        title[0] = 63;
    SetWTitle(win, title);
}

static void open_window(void)
{
    win = GetNewCWindow(128, nil, WindowFirst);
    SetPort(win);
    TextFont(applFont);
    TextSize(9);
    Rect r;
    text_rect(&r);
    te = TENew(&r, &r);
    Rect b = win->portRect;
    b.left = (short)(b.right - 16);
    b.top -= 1;
    b.right += 1;
    b.bottom += 1;
    bar = NewControl(win, &b, "\p", true, 0, 0, 0, scrollBarProc, 0);
    dirty = has_file = unix_eol = false;
    set_title("\puntitled");
    TEActivate(te);
}

static void close_window(void)
{
    TEDispose(te);
    DisposeWindow(win);
    win = nil;
    te = nil;
}

/* ---- files ---- */
static OSErr read_file(const FSSpec *spec)
{
    short ref;
    OSErr e = FSpOpenDF(spec, fsRdPerm, &ref);
    if (e)
        return e;
    long len = 0;
    GetEOF(ref, &len);
    if (len > kMaxText) {
        FSClose(ref);
        return -1;
    }
    Ptr buf = NewPtr(len ? len : 1);
    if (!buf) {
        FSClose(ref);
        return memFullErr;
    }
    e = FSRead(ref, &len, buf);
    FSClose(ref);
    if (e && e != eofErr) {
        DisposePtr(buf);
        return e;
    }
    /* Mac text ends lines with CR; a file from elsewhere may use LF or
     * CR LF. Read them as CR, and write LF back if that was the file's. */
    long out = 0;
    unix_eol = false;
    for (long i = 0; i < len; i++) {
        char c = buf[i];
        if (c == '\r' && i + 1 < len && buf[i + 1] == '\n') {
            i++;                        /* CR LF: one line end */
        } else if (c == '\n') {
            unix_eol = true;
            c = '\r';
        }
        buf[out++] = c;
    }
    TESetText(buf, out, te);
    DisposePtr(buf);
    TESetSelect(0, 0, te);
    return noErr;
}

static OSErr write_file(const FSSpec *spec)
{
    OSErr e = FSpCreate(spec, kCreator, kTextType, 0);
    if (e && e != dupFNErr)
        return e;
    short ref;
    if ((e = FSpOpenDF(spec, fsWrPerm, &ref)))
        return e;
    Handle h = TEGetText(te);
    long len = TE_SHORT(te, teLength);
    HLock(h);
    if (unix_eol) {
        char *p = *h;
        for (long i = 0; i < len; i++)
            if (p[i] == '\r')
                p[i] = '\n';
    }
    e = SetEOF(ref, 0);
    if (!e)
        e = FSWrite(ref, &len, *h);
    if (unix_eol) {
        char *p = *h;
        for (long i = 0; i < len; i++)
            if (p[i] == '\n')
                p[i] = '\r';
    }
    HUnlock(h);
    OSErr c = FSClose(ref);
    return e ? e : c;
}

/* ---- the document's state, in its resource fork ---- */
static void save_state(const FSSpec *spec)
{
    short saved = CurResFile();
    FSpCreateResFile(spec, kCreator, kTextType, 0);     /* dupFNErr if it has one: fine */
    short ref = FSpOpenResFile(spec, fsRdWrPerm);
    if (ref == -1)
        return;                         /* not where resources can be written: no state kept */
    UseResFile(ref);
    struct jsta st;
    Point p = { 0, 0 };
    SetPort(win);
    LocalToGlobal(&p);
    st.top = p.v;
    st.left = p.h;
    st.sel_start = TE_SHORT(te, teSelStart);
    st.sel_end = TE_SHORT(te, teSelEnd);
    st.line = top_line();
    Handle h = Get1Resource(kStateType, kStateID);
    if (h) {
        SetHandleSize(h, sizeof st);
        if (!MemError()) {
            memcpy(*h, &st, sizeof st);
            ChangedResource(h);
        }
    } else if ((h = NewHandle(sizeof st))) {
        memcpy(*h, &st, sizeof st);
        AddResource(h, kStateType, kStateID, "\pJotter window");
    }
    CloseResFile(ref);                  /* writes the changes */
    UseResFile(saved);
}

static void restore_state(const FSSpec *spec)
{
    short saved = CurResFile();
    short ref = FSpOpenResFile(spec, fsRdPerm);
    if (ref == -1)
        return;
    Handle h = Get1Resource(kStateType, kStateID);
    if (h && GetHandleSize(h) >= (Size)sizeof(struct jsta)) {
        struct jsta st;
        memcpy(&st, *h, sizeof st);
        if (st.top >= 40 && st.left >= 0 && st.top < 700 && st.left < 1000)
            MoveWindow(win, st.left, st.top, true);
        TESetSelect(st.sel_start, st.sel_end, te);
        scroll_to(st.line);
    }
    CloseResFile(ref);
    UseResFile(saved);
}

static Boolean save_as(void)
{
    StandardFileReply reply;
    StandardPutFile("\pSave the document as:", title, &reply);
    if (!reply.sfGood)
        return false;
    OSErr e = write_file(&reply.sfFile);
    if (e) {
        error("The document could not be saved.", e);
        return false;
    }
    file = reply.sfFile;
    has_file = true;
    dirty = false;
    set_title(file.name);
    save_state(&file);
    return true;
}

static Boolean save(void)
{
    if (!has_file)
        return save_as();
    OSErr e = write_file(&file);
    if (e) {
        error("The document could not be saved.", e);
        return false;
    }
    dirty = false;
    save_state(&file);
    return true;
}

/* close the document, asking about changes; false if the user cancels */
static Boolean close_doc(void)
{
    if (!win)
        return true;
    if (dirty) {
        ParamText(title, nil, nil, nil);
        short item = CautionAlert(kSaveChanges, nil);
        if (item == 2)                  /* Cancel */
            return false;
        if (item == 1 && !save())       /* Save */
            return false;
    }
    close_window();
    return true;
}

static void open_spec(const FSSpec *spec)
{
    if (!close_doc())
        return;
    open_window();
    OSErr e = read_file(spec);
    if (e) {
        error(e == -1 ? "The document is too long for Jotter (32,000 characters at most)."
                      : "The document could not be opened.", e);
        close_window();
        return;
    }
    file = *spec;
    has_file = true;
    set_title(file.name);
    scroll_to(0);
    restore_state(spec);
    InvalRect(&win->portRect);
}

static void open_doc(void)
{
    StandardFileReply reply;
    SFTypeList types = { kTextType };
    StandardGetFile(nil, 1, types, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile);
}

/* ---- menus ---- */
static void update_menus(void)
{
    MenuHandle f = GetMenuHandle(mFile), e = GetMenuHandle(mEdit);
    if (win) {
        EnableItem(f, iClose), EnableItem(f, iSave), EnableItem(f, iSaveAs);
        EnableItem(e, iCut), EnableItem(e, iCopy), EnableItem(e, iPaste), EnableItem(e, iClear);
        EnableItem(e, iSelectAll);
    } else {
        DisableItem(f, iClose), DisableItem(f, iSave), DisableItem(f, iSaveAs);
        DisableItem(e, iCut), DisableItem(e, iCopy), DisableItem(e, iPaste), DisableItem(e, iClear);
        DisableItem(e, iSelectAll);
    }
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    switch (menu) {
    case mApple:
        if (item == iAbout)
            Alert(kAbout, nil);             /* no alert icon: the About box has its picture */
        break;
    case mFile:
        switch (item) {
        case iNew:
            if (close_doc())
                open_window();
            break;
        case iOpen: open_doc(); break;
        case iClose: close_doc(); break;
        case iSave: if (win) save(); break;
        case iSaveAs: if (win) save_as(); break;
        case iQuit: if (close_doc()) done = true; break;
        }
        break;
    case mEdit:
        if (!win)
            break;
        switch (item) {
        case iCut: TECut(te); dirty = true; break;
        case iCopy: TECopy(te); break;
        case iPaste: TEPaste(te); dirty = true; break;
        case iClear: TEDelete(te); dirty = true; break;
        case iSelectAll: TESetSelect(0, kMaxText, te); break;
        }
        show_caret();
        break;
    }
    HiliteMenu(0);
    update_menus();
}

/* ---- events ---- */
static void do_click(EventRecord *e)
{
    WindowPtr w;
    short part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_menu(MenuSelect(e->where));
        break;
    case inDrag:
        DragWindow(w, e->where, &qd.screenBits.bounds);
        break;
    case inGoAway:
        if (TrackGoAway(w, e->where))
            close_doc();
        update_menus();
        break;
    case inContent: {
        if (w != FrontWindow()) {
            SelectWindow(w);
            break;
        }
        SetPort(w);
        Point p = e->where;
        GlobalToLocal(&p);
        ControlHandle c;
        short cp = FindControl(p, w, &c);
        if (cp && c == bar) {
            /* TrackControl's action procedure would be Pascal; without
             * one, a click moves by a line or a page when released */
            short v = GetControlValue(bar);
            if (TrackControl(c, p, nil)) {
                short page = (short)(visible_lines() - 1);
                switch (cp) {
                case inUpButton: scroll_to((short)(v - 1)); break;
                case inDownButton: scroll_to((short)(v + 1)); break;
                case inPageUp: scroll_to((short)(v - page)); break;
                case inPageDown: scroll_to((short)(v + page)); break;
                case inThumb: scroll_to(GetControlValue(bar)); break;
                }
            }
            break;
        }
        TEClick(p, (e->modifiers & shiftKey) != 0, te);
        break;
    }
    }
}

static void do_key(EventRecord *e)
{
    char c = (char)(e->message & charCodeMask);
    if (e->modifiers & cmdKey) {
        update_menus();
        do_menu(MenuKey(c));
        return;
    }
    if (!win)
        return;
    Boolean moves = c == 0x1C || c == 0x1D || c == 0x1E || c == 0x1F;
    if (!moves && c != 8 && TE_SHORT(te, teLength) >= kMaxText) {
        SysBeep(1);
        return;
    }
    TEKey(c, te);
    if (!moves)
        dirty = true;
    show_caret();
}

static void draw_window(void)
{
    EraseRect(&win->portRect);
    Rect r;
    text_rect(&r);
    TEUpdate(&r, te);
    DrawControls(win);
}

static void open_finder_doc(void)
{
    short message, count;
    CountAppFiles(&message, &count);
    if (count < 1 || message != appOpen) {
        open_window();
        return;
    }
    AppFile f;
    GetAppFiles(1, &f);
    FSSpec spec;
    OSErr e = FSMakeFSSpec(f.vRefNum, 0, f.fName, &spec);
    if (e) {
        error("The document could not be found.", e);
        open_window();
    } else {
        open_spec(&spec);
        if (!win)
            open_window();
    }
    ClrAppFiles(1);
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
    DrawMenuBar();
    open_finder_doc();
    update_menus();

    while (!done) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 15, nil)) {
            if (win && FrontWindow() == win)
                TEIdle(te);
            continue;
        }
        switch (e.what) {
        case mouseDown: do_click(&e); break;
        case keyDown:
        case autoKey: do_key(&e); break;
        case activateEvt:
            if ((WindowPtr)e.message == win) {
                if (e.modifiers & activeFlag)
                    TEActivate(te), HiliteControl(bar, 0);
                else
                    TEDeactivate(te), HiliteControl(bar, 255);
            }
            break;
        case updateEvt: {
            WindowPtr w = (WindowPtr)e.message;
            BeginUpdate(w);                 /* any window's: else the update comes back */
            if (win && w == win)
                draw_window();
            EndUpdate(w);
            break;
        }
        }
    }
    return 0;
}
