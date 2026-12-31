/*
 * Scrapbook - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * A book of clippings: Paste puts what is on the clipboard (a picture,
 * else text) in as a new page after the one showing; Copy puts the page
 * showing back on the clipboard; Cut does both and takes the page out;
 * Clear just takes it out. The arrows at the bottom, or the arrow keys,
 * turn the pages. The book is kept in ninefold/Preferences/Scrapbook File.
 */
#include "../da/da.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6 };
enum { MAX_ITEMS = 64, STORE = 384 * 1024, FOOT = 30, ARROW = 22 };
#define FILE_NAME "Scrapbook File"
#define SIG FOUR_CC('N', 'f', 'S', 'b')
#define TEXT_TYPE FOUR_CC('T', 'E', 'X', 'T')
#define PICT_TYPE FOUR_CC('P', 'I', 'C', 'T')

static const RGBColor back = { 0xe8e8, 0xe8e8, 0xe6e6 }, page_c = { 0xffff, 0xffff, 0xffff },
                      edge = { 0x9090, 0x9090, 0x9898 }, ink = { 0x2222, 0x2222, 0x2626 },
                      faint = { 0x7070, 0x7070, 0x7878 }, arrow_c = { 0x4c4c, 0x5c5c, 0x8080 },
                      arrow_off = { 0xbcbc, 0xbcbc, 0xc4c4 };

static struct item {
    OSType type;
    int32_t at, len;                            /* in store[] */
} items[MAX_ITEMS];
static int nitems, cur;
static uint8_t store[STORE];
static int32_t used;
static bool quit, dirty;
static WindowPtr win;

/* ---- the book ---- */

static void remove_item(int i)
{
    struct item it = items[i];
    memmove(store + it.at, store + it.at + it.len, (size_t)(used - it.at - it.len));
    used -= it.len;
    for (int k = i; k < nitems - 1; k++)
        items[k] = items[k + 1];
    nitems--;
    for (int k = 0; k < nitems; k++)
        if (items[k].at > it.at)
            items[k].at -= it.len;
    if (cur >= nitems)
        cur = nitems ? nitems - 1 : 0;
    dirty = true;
}

/* A new page after the current one (or the first) */
static bool insert_item(OSType type, const void *data, int32_t len)
{
    if (nitems == MAX_ITEMS || used + len > STORE) {
        SysBeep(1);
        return false;
    }
    memcpy(store + used, data, (size_t)len);
    int at = nitems ? cur + 1 : 0;
    for (int k = nitems; k > at; k--)
        items[k] = items[k - 1];
    items[at] = (struct item){ type, used, len };
    used += len;
    nitems++;
    cur = at;
    dirty = true;
    return true;
}

static uint8_t file_buf[8 + MAX_ITEMS * 8 + STORE];

static void save(void)
{
    if (!dirty)
        return;
    memcpy(file_buf, "SCRB", 4);
    da_put16(file_buf + 4, nitems);
    da_put16(file_buf + 6, cur);
    int32_t at = 8;
    for (int i = 0; i < nitems; i++) {
        OSType t = items[i].type;
        int32_t l = items[i].len;
        file_buf[at] = (uint8_t)(t >> 24), file_buf[at + 1] = (uint8_t)(t >> 16);
        file_buf[at + 2] = (uint8_t)(t >> 8), file_buf[at + 3] = (uint8_t)t;
        file_buf[at + 4] = (uint8_t)(l >> 24), file_buf[at + 5] = (uint8_t)(l >> 16);
        file_buf[at + 6] = (uint8_t)(l >> 8), file_buf[at + 7] = (uint8_t)l;
        memcpy(file_buf + at + 8, store + items[i].at, (size_t)l);
        at += 8 + l;
    }
    if (da_save(FILE_NAME, file_buf, at, SIG, FOUR_CC('S', 'B', 'f', 'l')))
        dirty = false;
}

static void load(void)
{
    int32_t n = da_load(FILE_NAME, file_buf, sizeof file_buf);
    if (n < 8 || memcmp(file_buf, "SCRB", 4)) {
        static const char *hello =
            "The Scrapbook keeps things to use again.\r\rCopy a picture or some text in any program, "
            "then choose Paste here to add it as a page. Copy takes the page showing back out.";
        insert_item(TEXT_TYPE, hello, (int32_t)strlen(hello));
        return;
    }
    int count = da_get16(file_buf + 4), want = da_get16(file_buf + 6);
    int32_t at = 8;
    for (int i = 0; i < count && at + 8 <= n; i++) {
        const uint8_t *p = file_buf + at;
        OSType t = (OSType)p[0] << 24 | (OSType)p[1] << 16 | (OSType)p[2] << 8 | p[3];
        int32_t l = (int32_t)((uint32_t)p[4] << 24 | (uint32_t)p[5] << 16 | (uint32_t)p[6] << 8 | p[7]);
        if (l < 0 || at + 8 + l > n)
            break;
        insert_item(t, p + 8, l);
        at += 8 + l;
    }
    cur = want >= 0 && want < nitems ? want : 0;
    dirty = false;
}

/* ---- drawing ---- */

static void page_rect(Rect *r)
{
    GetPortRect(r);
    InsetRect(r, 10, 10);
    r->bottom -= FOOT - 6;
}

static void arrow_rect(int dir, Rect *r)
{
    Rect p;
    GetPortRect(&p);
    int x = dir < 0 ? p.left + 12 : p.right - 12 - ARROW;
    r->left = (int16_t)x, r->right = (int16_t)(x + ARROW);
    r->top = (int16_t)(p.bottom - FOOT + 4), r->bottom = (int16_t)(p.bottom - 6);
}

static void draw_arrow(int dir)
{
    Rect r;
    arrow_rect(dir, &r);
    bool on = dir < 0 ? cur > 0 : cur < nitems - 1;
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    PolyHandle p = OpenPoly();
    MoveTo((int16_t)(cx - 4 * dir), (int16_t)(cy - 7));
    LineTo((int16_t)(cx + 5 * dir), (int16_t)cy);
    LineTo((int16_t)(cx - 4 * dir), (int16_t)(cy + 7));
    LineTo((int16_t)(cx - 4 * dir), (int16_t)(cy - 7));
    ClosePoly();
    RGBForeColor(on ? &arrow_c : &arrow_off);
    PaintPoly(p);
    KillPoly(p);
}

static void draw_item(const Rect *box)
{
    if (!nitems) {
        RGBForeColor(&faint);
        TextFont(3);
        TextSize(12);
        da_centre("The Scrapbook is empty", (box->left + box->right) / 2, (box->top + box->bottom) / 2);
        return;
    }
    const struct item *it = &items[cur];
    Rect in = *box;
    InsetRect(&in, 12, 10);
    if (it->type == PICT_TYPE && it->len >= 10) {
        const uint8_t *p = store + it->at;
        Rect f = { (int16_t)da_get16(p + 2), (int16_t)da_get16(p + 4), (int16_t)da_get16(p + 6),
                   (int16_t)da_get16(p + 8) };
        int w = f.right - f.left, h = f.bottom - f.top, bw = in.right - in.left, bh = in.bottom - in.top;
        if (w <= 0 || h <= 0)
            return;
        if (w > bw || h > bh) {                 /* smaller, keeping its shape */
            if (w * bh > h * bw)
                h = h * bw / w, w = bw;
            else
                w = w * bh / h, h = bh;
        }
        Rect d = { (int16_t)((in.top + in.bottom - h) / 2), (int16_t)((in.left + in.right - w) / 2), 0, 0 };
        d.bottom = (int16_t)(d.top + h), d.right = (int16_t)(d.left + w);
        Handle ph = NewHandle(it->len);
        if (ph) {
            memcpy(G(deref(ph)), p, (size_t)it->len);
            RGBForeColor(&ink);
            DrawPicture((PicHandle)ph, &d);
            DisposeHandle(ph);
        }
    } else if (it->type == TEXT_TYPE) {
        RGBForeColor(&ink);
        TextFont(3);
        TextSize(12);
        int32_t l = it->len > 4000 ? 4000 : it->len;
        RGBBackColor(&page_c);                  /* TETextBox erases its box first */
        TETextBox(store + it->at, l, &in, 0);
        RGBBackColor(&back);
    } else {
        char s[40];
        OSType t = it->type;
        ksnprintf(s, sizeof s, "A clipping of type '%c%c%c%c'", (char)(t >> 24), (char)(t >> 16), (char)(t >> 8),
                  (char)t);
        RGBForeColor(&faint);
        da_centre(s, (box->left + box->right) / 2, (box->top + box->bottom) / 2);
    }
}

static void draw_all(void)
{
    SetPort(win);
    Rect p;
    GetPortRect(&p);
    RGBForeColor(&back);
    PaintRect(&p);
    Rect box;
    page_rect(&box);
    RGBForeColor(&page_c);
    PaintRect(&box);
    RGBForeColor(&edge);
    FrameRect(&box);
    draw_item(&box);
    draw_arrow(-1);
    draw_arrow(1);
    char s[48];
    if (nitems) {
        OSType t = items[cur].type;
        ksnprintf(s, sizeof s, "%d of %d    %s", cur + 1, nitems,
                  t == PICT_TYPE ? "Picture" : t == TEXT_TYPE ? "Text" : "Other");
    } else {
        ksnprintf(s, sizeof s, "No pages");
    }
    RGBForeColor(&faint);
    TextFont(3);
    TextSize(10);
    da_centre(s, (p.left + p.right) / 2, p.bottom - 11);
}

static void redraw(void)
{
    SetPort(win);
    Rect p;
    GetPortRect(&p);
    InvalRect(&p);
}

/* ---- the clipboard ---- */

static void copy(void)
{
    if (!nitems)
        return;
    const struct item *it = &items[cur];
    Ptr p = NewPtr(it->len ? it->len : 1);
    if (!p)
        return;
    memcpy(G(p), store + it->at, (size_t)it->len);
    ZeroScrap();
    PutScrap(it->len, it->type, p);
    DisposePtr(p);
}

static void paste(void)
{
    Handle h = NewHandle(0);
    if (!h)
        return;
    uint32_t off;
    OSType type = PICT_TYPE;
    int32_t n = GetScrap(h, type, &off);
    if (n <= 0) {
        type = TEXT_TYPE;
        n = GetScrap(h, type, &off);
    }
    if (n > 0 && insert_item(type, G(deref(h)), n))
        redraw();
    else if (n <= 0)
        SysBeep(1);
    DisposeHandle(h);
}

static void update_menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT);
    for (int i = I_CUT; i <= I_CLEAR; i++)
        if (i == I_PASTE || nitems)
            EnableItem(e, (int16_t)i);
        else
            DisableItem(e, (int16_t)i);
}

static void turn(int to)
{
    if (to < 0 || to >= nitems || to == cur)
        return;
    cur = to;
    dirty = true;
    redraw();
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
        if (i == I_COPY || i == I_CUT)
            copy();
        if ((i == I_CUT || i == I_CLEAR) && nitems) {
            remove_item(cur);
            redraw();
        }
        if (i == I_PASTE)
            paste();
        break;
    }
    HiliteMenu(0);
}

int main(void)
{
    da_start(GetNewMBar(MBAR_ID), &quit);
    load();
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    RGBBackColor(&back);
    ShowWindow(win);
    SelectWindow(win);
    uint32_t last_save = TickCount();
    while (!quit) {
        EventRecord e;
        if (dirty && TickCount() - last_save > 600) {
            save();
            last_save = TickCount();
        }
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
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
                    Rect a, b;
                    arrow_rect(-1, &a);
                    arrow_rect(1, &b);
                    if (PtInRect(p, &a))
                        turn(cur - 1);
                    else if (PtInRect(p, &b))
                        turn(cur + 1);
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
            } else if (c == 0x1c || c == 0x1e) {
                turn(cur - 1);
            } else if (c == 0x1d || c == 0x1f) {
                turn(cur + 1);
            } else if (c == 8 && nitems) {
                remove_item(cur);
                redraw();
            }
            break;
        }
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            draw_all();
            EndUpdate(win);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    dirty = true;
    save();
    DisposeWindow(win);
    return 0;
}
