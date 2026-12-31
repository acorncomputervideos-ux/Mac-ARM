/*
 * Note Pad - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * Eight pages of notes on a small pad of paper. Type on the page in
 * front; click the folded corner at the bottom left to turn the page
 * (its upper half goes on, its lower half back), or use the arrows in
 * the Pad menu. The pages are kept in ninefold/Preferences/Note Pad File,
 * written when a page is turned and when Note Pad closes.
 */
#include "../da/da.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_PAD = 131 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_SELECT_ALL = 8 };
enum { I_NEXT = 1, I_PREV = 2, I_FIRST = 4 };
enum { PAGES = 8, PAGE_MAX = 4000, FOLD = 22, FOOT = 18 };
#define FILE_NAME "Note Pad File"
#define SIG FOUR_CC('N', 'f', 'N', 'P')

static char text[PAGES][PAGE_MAX];
static int16_t len[PAGES];
static int page;
static bool quit, dirty;
static WindowPtr win;
static TEHandle te;

static const RGBColor paper = { 0xffff, 0xfbfb, 0xe2e2 }, rule = { 0xd0d0, 0xd8d8, 0xf2f2 },
                      shade = { 0xd8d8, 0xd0d0, 0xa8a8 }, ink = { 0x2222, 0x2222, 0x3333 },
                      white = { 0xffff, 0xffff, 0xffff };

static void load(void)
{
    static uint8_t buf[4 + PAGES * (2 + PAGE_MAX)];
    int32_t n = da_load(FILE_NAME, buf, sizeof buf);
    if (n < 6 || memcmp(buf, "NPAD", 4)) {
        static const char *first =
            "Note Pad keeps eight pages of notes.\r\rClick the folded corner below to turn the page: "
            "its top half goes forward, its bottom half back.";
        len[0] = (int16_t)strlen(first);
        memcpy(text[0], first, (size_t)len[0]);
        return;
    }
    int32_t at = 4;
    page = da_get16(buf + at) % PAGES;
    at += 2;
    for (int i = 0; i < PAGES && at + 2 <= n; i++) {
        int l = da_get16(buf + at);
        at += 2;
        if (l < 0 || l > PAGE_MAX || at + l > n)
            break;
        memcpy(text[i], buf + at, (size_t)l);
        len[i] = (int16_t)l;
        at += l;
    }
}

/* The page in front back into text[] */
static void take_page(void)
{
    Handle h = TEGetText(te);
    int32_t l = (int16_t)rd16(deref(te) + teLength);
    if (l > PAGE_MAX)
        l = PAGE_MAX;
    memcpy(text[page], G(deref(h)), (size_t)l);
    len[page] = (int16_t)l;
}

static void save(void)
{
    if (!dirty)
        return;
    take_page();
    static uint8_t buf[6 + PAGES * (2 + PAGE_MAX)];
    memcpy(buf, "NPAD", 4);
    int32_t at = 4;
    da_put16(buf + at, page);
    at += 2;
    for (int i = 0; i < PAGES; i++) {
        da_put16(buf + at, len[i]);
        memcpy(buf + at + 2, text[i], (size_t)len[i]);
        at += 2 + len[i];
    }
    if (da_save(FILE_NAME, buf, at, SIG, FOUR_CC('N', 'P', 'd', 'f')))
        dirty = false;
}

static void text_area(Rect *r)
{
    GetPortRect(r);
    r->left += 10, r->right -= 10, r->top += 8, r->bottom -= FOOT + 4;
}

static void draw_page(void)
{
    Rect r;
    GetPortRect(&r);
    RGBBackColor(&paper);
    EraseRect(&r);
    RGBForeColor(&rule);                        /* faint ruled lines, as on a pad */
    for (int y = r.top + 8 + 15; y < r.bottom - FOOT - 2; y += 15) {
        MoveTo((int16_t)(r.left + 6), (int16_t)y);
        LineTo((int16_t)(r.right - 6), (int16_t)y);
    }
    Rect t;
    text_area(&t);
    RGBForeColor(&ink);
    TEUpdate(&r, te);
    /* the folded corner: the next page showing under it */
    int16_t x0 = r.left, y1 = r.bottom;
    PolyHandle under = OpenPoly();
    MoveTo(x0, (int16_t)(y1 - FOLD));
    LineTo((int16_t)(x0 + FOLD), y1);
    LineTo(x0, y1);
    LineTo(x0, (int16_t)(y1 - FOLD));
    ClosePoly();
    RGBForeColor(&white);
    PaintPoly(under);
    KillPoly(under);
    PolyHandle fold = OpenPoly();
    MoveTo(x0, (int16_t)(y1 - FOLD));
    LineTo((int16_t)(x0 + FOLD), (int16_t)(y1 - FOLD));
    LineTo((int16_t)(x0 + FOLD), y1);
    LineTo(x0, (int16_t)(y1 - FOLD));
    ClosePoly();
    RGBForeColor(&shade);
    PaintPoly(fold);
    RGBForeColor(&ink);
    FramePoly(fold);
    KillPoly(fold);
    MoveTo(x0, (int16_t)(y1 - FOLD));
    LineTo((int16_t)(x0 + FOLD), y1);
    char n[8];
    ksnprintf(n, sizeof n, "%d", page + 1);
    TextFont(3);
    TextSize(10);
    da_centre(n, (r.left + r.right) / 2, r.bottom - 6);
    TextSize(12);
}

static void show_page(int p)
{
    take_page();
    page = (p + PAGES) % PAGES;
    TESetText(text[page], len[page], te);
    TESetSelect(len[page], len[page], te);
    dirty = true;
    save();
    SetPort(win);
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
}

static void update_menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT);
    int16_t s0 = (int16_t)rd16(deref(te) + teSelStart), s1 = (int16_t)rd16(deref(te) + teSelEnd);
    for (int i = I_CUT; i <= I_CLEAR; i++)
        if (i == I_PASTE || s0 < s1)
            EnableItem(e, (int16_t)i);
        else
            DisableItem(e, (int16_t)i);
}

static void do_command(int32_t mc)
{
    int16_t m = (int16_t)(mc >> 16), i = (int16_t)mc;
    switch (m) {
    case M_APPLE:
        if (i == I_ABOUT)
            Alert(ALRT_ABOUT, 0);
        break;
    case M_FILE:
        if (i == I_CLOSE || i == I_QUIT)
            quit = true;
        break;
    case M_EDIT:
        SetPort(win);
        dirty = true;
        switch (i) {
        case I_CUT: TECut(te); break;
        case I_COPY: TECopy(te); break;
        case I_PASTE: TEPaste(te); break;
        case I_CLEAR: TEDelete(te); break;
        case I_SELECT_ALL: TESetSelect(0, 32767, te); break;
        }
        break;
    case M_PAD:
        show_page(i == I_NEXT ? page + 1 : i == I_PREV ? page - 1 : 0);
        break;
    }
    HiliteMenu(0);
}

static void click(Point p, const EventRecord *e)
{
    Rect r;
    GetPortRect(&r);
    int dx = p.h - r.left, dy = r.bottom - p.v;
    if (dx >= 0 && dy >= 0 && dx < FOLD && dy < FOLD) {     /* the corner */
        show_page(dx + (FOLD - dy) > FOLD ? page - 1 : page + 1);
        return;
    }
    TEClick(p, (e->modifiers & shiftKey) != 0, te);
}

int main(void)
{
    da_start(GetNewMBar(MBAR_ID), &quit);
    load();
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    RGBBackColor(&paper);
    TextFont(3);
    TextSize(12);
    Rect t;
    text_area(&t);
    te = TENew(&t, &t);
    TESetText(text[page], len[page], te);
    TESetSelect(len[page], len[page], te);
    ShowWindow(win);
    SelectWindow(win);
    uint32_t last_save = TickCount();
    while (!quit) {
        EventRecord e;
        TEIdle(te);
        if (dirty && TickCount() - last_save > 600) {   /* every ten seconds of typing */
            save();
            last_save = TickCount();
        }
        if (!WaitNextEvent(everyEvent, &e, 15, 0))
            continue;
        WindowPtr w;
        switch (e.what) {
        case mouseDown:
            switch (FindWindow(e.where, &w)) {
            case inMenuBar:
                update_menus();
                do_command(MenuSelect(e.where));
                break;
            case inDrag:
                da_drag(w, e.where);
                break;
            case inGoAway:
                if (TrackGoAway(w, e.where))
                    quit = true;
                break;
            case inContent:
                if (w != FrontWindow()) {
                    SelectWindow(w);
                } else {
                    Point p = e.where;
                    SetPort(win);
                    GlobalToLocal(&p);
                    click(p, &e);
                }
                break;
            }
            break;
        case keyDown:
        case autoKey: {
            uint8_t c = (uint8_t)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                update_menus();
                do_command(MenuKey((int16_t)c));
            } else {
                SetPort(win);
                int32_t l = (int16_t)rd16(deref(te) + teLength);
                if (l < PAGE_MAX - 1 || c == 8 || (c >= 0x1c && c <= 0x1f)) {
                    TEKey((int16_t)c, te);
                    dirty = true;
                } else {
                    SysBeep(1);                 /* the page is full */
                }
            }
            break;
        }
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            draw_page();
            EndUpdate(win);
            break;
        case activateEvt:
            if (e.modifiers & activeFlag)
                TEActivate(te);
            else
                TEDeactivate(te);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    dirty = true;
    save();
    TEDispose(te);
    DisposeWindow(win);
    return 0;
}
