/*
 * Note Pad - a native Ninefold application (original code; docs/APPS.md).
 *
 * Eight pages of quick notes that save themselves. There is no Save: the
 * pages are written to one file ("Note Pad File", in the ninefold folder
 * when Note Pad can find it, otherwise beside the application), separated
 * by form feeds, when a page is turned, when Note Pad quits, and two
 * seconds after typing stops. Turn pages with the arrows at the bottom,
 * or Command-[ and Command-].
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_NOTE = 131 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_SELECT_ALL = 8 };
enum { I_NEXT = 1, I_PREV = 2, I_CLEAR_PAGE = 4 };
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */
#define NOTEPAD_SIG 0x4e664e50u             /* 'NfNP' */

#define PAGES 8
#define PAGE_MAX 4000
#define BAR 22
#define PAPER 0xfff6b8

static TEHandle te;
static WindowPtr win;
static Handle pages[PAGES];                 /* each page's text (the one showing is in TextEdit) */
static int cur;
static bool dirty, quitting;
static uint32_t typed_at;

static int te16(int off) { return (int16_t)rd16(rd32(te) + (uint32_t)off); }

static RGBColor rgbc(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    return r;
}
static void rgb(uint32_t c) { RGBColor r = rgbc(c); RGBForeColor(&r); }
static void rgb_back(uint32_t c) { RGBColor r = rgbc(c); RGBBackColor(&r); }

static Rect rect(int l, int t, int r, int b)
{
    Rect x;
    SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b);
    return x;
}

/* ---- the file ---- */
static bool file_spec(FSSpec *spec)
{
    OSErr e = FSMakeFSSpec(0, 0, (const uint8_t *)"\x18" "::ninefold:Note Pad File", spec);
    if (e == noErr || e == fnfErr)
        return true;
    e = FSMakeFSSpec(0, 0, (const uint8_t *)"\x0d" "Note Pad File", spec);
    return e == noErr || e == fnfErr;
}

/* The page in TextEdit, back into pages[cur]. */
static void stash(void)
{
    int n = te16(teLength);
    if (!pages[cur])
        pages[cur] = NewHandle(0);
    if (!pages[cur])
        return;
    SetHandleSize(pages[cur], n);
    if (MemError())
        return;
    memcpy(G(rd32(pages[cur])), G(rd32(TEGetText(te))), (size_t)n);
}

static void load(void)
{
    FSSpec spec;
    int16_t ref;
    for (int i = 0; i < PAGES; i++)
        pages[i] = NewHandle(0);
    if (!file_spec(&spec) || FSpOpenDF(&spec, fsRdPerm, &ref) != noErr)
        return;
    int32_t len = 0;
    GetEOF(ref, &len);
    if (len > PAGES * (PAGE_MAX + 1))
        len = PAGES * (PAGE_MAX + 1);
    Ptr buf = NewPtr(len ? len : 1);
    if (buf && FSRead(ref, &len, G(buf)) == noErr) {
        const char *s = G(buf);
        int pg = 0, start = 0;
        for (int32_t i = 0; i <= len && pg < PAGES; i++) {
            if (i == len || s[i] == '\f') {
                int n = (int)i - start;
                if (n > PAGE_MAX)
                    n = PAGE_MAX;
                SetHandleSize(pages[pg], n);
                if (!MemError()) {
                    char *t = G(rd32(pages[pg]));
                    for (int k = 0; k < n; k++)
                        t[k] = s[start + k] == '\n' ? '\r' : s[start + k];
                }
                pg++;
                start = (int)i + 1;
            }
        }
    }
    if (buf)
        DisposePtr(buf);
    FSClose(ref);
}

static void save(void)
{
    if (!dirty)
        return;
    stash();
    FSSpec spec;
    if (!file_spec(&spec))
        return;
    OSErr e = FSpCreate(&spec, NOTEPAD_SIG, TEXT_TYPE, smSystemScript);
    if (e != noErr && e != dupFNErr) {
        kprintf("Note Pad: can't create its file (error %d)\n", e);
        return;
    }
    int16_t ref;
    if ((e = FSpOpenDF(&spec, fsRdWrPerm, &ref)) != noErr) {
        kprintf("Note Pad: can't open its file (error %d)\n", e);
        return;
    }
    int32_t total = 0;
    static char line[PAGE_MAX + 1];
    for (int i = 0; i < PAGES && e == noErr; i++) {
        int32_t n = pages[i] ? (int32_t)GetHandleSize(pages[i]) : 0;
        const char *t = n ? G(rd32(pages[i])) : "";
        for (int k = 0; k < n; k++)
            line[k] = t[k] == '\r' ? '\n' : t[k];
        if (i < PAGES - 1)
            line[n++] = '\f';
        total += n;
        e = FSWrite(ref, &n, line);
    }
    if (e == noErr)
        e = SetEOF(ref, total);
    FSClose(ref);
    if (e != noErr)
        kprintf("Note Pad: can't write its file (error %d)\n", e);
    dirty = false;
}

/* ---- the window ---- */
static Rect text_rect(void)
{
    Rect r;
    GetPortRect(&r);
    return rect(r.left + 10, r.top + 8, r.right - 10, r.bottom - BAR - 4);
}

static void set_te_rects(void)
{
    Rect v = text_rect(), d = v;
    d.bottom = 32000;
    uint32_t b = rd32(te);
    const Rect *rs[2] = { &d, &v };
    for (int i = 0; i < 2; i++) {
        wr16(b + (uint32_t)i * 8, (uint16_t)rs[i]->top);
        wr16(b + (uint32_t)i * 8 + 2, (uint16_t)rs[i]->left);
        wr16(b + (uint32_t)i * 8 + 4, (uint16_t)rs[i]->bottom);
        wr16(b + (uint32_t)i * 8 + 6, (uint16_t)rs[i]->right);
    }
    TECalText(te);
}

static void inval_all(void)
{
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
}

static void show_page(int p)
{
    cur = (p + PAGES) % PAGES;
    int n = pages[cur] ? (int)GetHandleSize(pages[cur]) : 0;
    TESetText(n ? G(rd32(pages[cur])) : "", n, te);
    TESetSelect(n, n, te);
    inval_all();
}

static void turn(int by)
{
    if (dirty)
        save();
    else
        stash();
    show_page(cur + by);
}

static Rect arrow_rect(int which)           /* 0: back, 1: forward */
{
    Rect r;
    GetPortRect(&r);
    return which ? rect(r.right - 46, r.bottom - BAR, r.right - 20, r.bottom)
                 : rect(r.left + 4, r.bottom - BAR, r.left + 30, r.bottom);
}

static void draw_bar(void)
{
    Rect r;
    GetPortRect(&r);
    Rect bar = rect(r.left, r.bottom - BAR, r.right, r.bottom);
    rgb(0xf0e090);
    PaintRect(&bar);
    rgb(0xc8b860);
    MoveTo(bar.left, bar.top);
    LineTo(bar.right, bar.top);
    rgb(0x5a4a10);
    for (int i = 0; i < 2; i++) {           /* little triangles */
        Rect a = arrow_rect(i);
        int cx = (a.left + a.right) / 2, cy = (a.top + a.bottom) / 2;
        PolyHandle p = OpenPoly();
        MoveTo((int16_t)(cx + (i ? -4 : 4)), (int16_t)(cy - 5));
        LineTo((int16_t)(cx + (i ? 4 : -4)), (int16_t)cy);
        LineTo((int16_t)(cx + (i ? -4 : 4)), (int16_t)(cy + 5));
        ClosePoly();
        PaintPoly(p);
        KillPoly(p);
    }
    for (int i = 0; i < 3; i++) {           /* the size box: three diagonal ridges */
        int o = 4 + i * 4;
        MoveTo((int16_t)(r.right - o), (int16_t)(r.bottom - 2));
        LineTo((int16_t)(r.right - 2), (int16_t)(r.bottom - o));
    }
    char s[32];
    ksnprintf(s, sizeof s, "Page %d of %d", cur + 1, PAGES);
    TextFont(kFontSans);
    TextSize(10);
    TextFace(normal);
    int w = TextWidth(s, 0, (int16_t)strlen(s));
    MoveTo((int16_t)((bar.left + bar.right - w) / 2), (int16_t)(bar.bottom - 7));
    DrawText(s, 0, (int16_t)strlen(s));
    rgb(0x000000);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    rgb_back(PAPER);
    EraseRect(&r);
    rgb(0x000000);
    TEUpdate(&r, te);
    draw_bar();
}

static void mark_typed(void)
{
    dirty = true;
    typed_at = TickCount();
}

/* ---- menus and events ---- */
static void quit(void)
{
    save();
    quitting = true;
}

static void update_menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT);
    bool sel = te16(teSelEnd) > te16(teSelStart);
    int items[] = { I_CUT, I_COPY, I_CLEAR };
    for (unsigned i = 0; i < sizeof items / sizeof items[0]; i++) {
        if (sel)
            EnableItem(e, (int16_t)items[i]);
        else
            DisableItem(e, (int16_t)items[i]);
    }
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
        if (item == I_CLOSE || item == I_QUIT)
            quit();
        break;
    case M_EDIT:
        if (item == I_CUT) {
            TECut(te);
            mark_typed();
        } else if (item == I_COPY)
            TECopy(te);
        else if (item == I_PASTE) {
            Handle h = TEScrapHandle();
            if (h && te16(teLength) + (int)GetHandleSize(h) > PAGE_MAX)
                SysBeep(1);
            else {
                TEPaste(te);
                mark_typed();
            }
        } else if (item == I_CLEAR) {
            TEDelete(te);
            mark_typed();
        } else if (item == I_SELECT_ALL)
            TESetSelect(0, 32767, te);
        break;
    case M_NOTE:
        if (item == I_NEXT)
            turn(1);
        else if (item == I_PREV)
            turn(-1);
        else if (item == I_CLEAR_PAGE) {
            TESetSelect(0, 32767, te);
            TEDelete(te);
            mark_typed();
            inval_all();
        }
        break;
    }
    HiliteMenu(0);
}

static void content_click(Point p, const EventRecord *e)
{
    for (int i = 0; i < 2; i++) {
        Rect a = arrow_rect(i);
        if (PtInRect(p, &a)) {
            turn(i ? 1 : -1);
            return;
        }
    }
    Rect r;
    GetPortRect(&r);
    if (p.v < r.bottom - BAR)
        TEClick(p, (e->modifiers & shiftKey) != 0, te);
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
        Rect limit = { 120, 180, 760, 1000 };
        int32_t sz = GrowWindow(w, e->where, &limit);
        if (sz) {
            SizeWindow(w, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
            SetPort(w);
            set_te_rects();
            inval_all();
        }
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quit();
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            content_click(p, e);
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
    bool edits = !(c >= 0x1c && c <= 0x1f);
    if (edits && c != 0x08 && c != 0x7f && te16(teLength) >= PAGE_MAX) {
        SysBeep(1);
        return;
    }
    if (c == 0x03)
        c = '\r';
    TEKey(c, te);
    if (edits)
        mark_typed();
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
        if (e->modifiers & activeFlag)
            TEActivate(te);
        else
            TEDeactivate(te);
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
    quit();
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
    load();
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    rgb_back(PAPER);
    TextFont(kFontSans);
    TextSize(12);
    Rect v = text_rect(), d = v;
    d.bottom = 32000;
    te = TENew(&d, &v);
    if (!te)
        return 1;
    show_page(0);
    ShowWindow(win);
    SelectWindow(win);
    while (!quitting) {
        EventRecord e;
        TEIdle(te);
        if (WaitNextEvent(everyEvent, &e, 15, 0))
            handle_event(&e);
        if (dirty && TickCount() - typed_at > 120)     /* two seconds after typing stops */
            save();
    }
    TEDispose(te);
    DisposeWindow(win);
    return 0;
}
