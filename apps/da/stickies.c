/*
 * Stickies - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * Coloured notes to leave on the screen. New Note makes one; type in it,
 * drag it by its title bar, size it from its bottom right corner, colour
 * it from the Color menu. Closing a note with writing on it asks first.
 * The notes - where they are, their size, colour and words - are kept in
 * ninefold/Preferences/Stickies File and come back the next time.
 */
#include "../da/da.h"

enum { MBAR_ID = 128, ALRT_ABOUT = 128, ALRT_DELETE = 129 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_COLOR = 131 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_CLOSE = 2, I_QUIT = 4 };
enum { I_UNDO = 1, I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_SELECT_ALL = 8 };
enum { MAX_NOTES = 20, NOTE_MAX = 4000, COLOURS = 6, GRIP = 12, INSET = 6 };
#define FILE_NAME "Stickies File"
#define SIG FOUR_CC('N', 'f', 'S', 't')

static const RGBColor paper[COLOURS] = {
    { 0xffff, 0xf6f6, 0x9e9e },                 /* yellow */
    { 0xb8b8, 0xdcdc, 0xffff },                 /* blue */
    { 0xbcbc, 0xf0f0, 0xb4b4 },                 /* green */
    { 0xffff, 0xc8c8, 0xdcdc },                 /* pink */
    { 0xdcdc, 0xc8c8, 0xffff },                 /* purple */
    { 0xe4e4, 0xe4e4, 0xe4e4 },                 /* grey */
};
static const RGBColor ink = { 0x2020, 0x2020, 0x2020 }, grip_ink = { 0x0000, 0x0000, 0x0000 };

static struct sticky {
    WindowPtr w;
    TEHandle te;
    uint8_t colour;
} notes[MAX_NOTES];
static bool quit, dirty;
static uint8_t next_colour;

static struct sticky *of(WindowPtr w)
{
    for (int i = 0; i < MAX_NOTES; i++)
        if (w && notes[i].w == w)
            return &notes[i];
    return 0;
}

static void text_rect(WindowPtr w, Rect *r)
{
    SetPort(w);
    GetPortRect(r);
    InsetRect(r, INSET, INSET);
    r->bottom -= GRIP - INSET + 2;
}

static void set_te_rects(struct sticky *s)
{
    Rect r;
    text_rect(s->w, &r);
    uint32_t t = deref(s->te);
    for (int k = 0; k < 2; k++) {               /* destRect and viewRect */
        uint32_t at = t + (k ? teViewRect : teDestRect);
        wr16(at, r.top), wr16(at + 2, r.left), wr16(at + 4, r.bottom), wr16(at + 6, r.right);
    }
    TECalText(s->te);
}

/* A new note's window: `where` in global coordinates */
static struct sticky *make(const Rect *where, uint8_t colour, const char *text, int len)
{
    struct sticky *s = of(0);
    for (int i = 0; i < MAX_NOTES && !s; i++)
        if (!notes[i].w)
            s = &notes[i];
    if (!s)
        return 0;
    uint8_t title[1] = { 0 };
    WindowPtr w = NewCWindow(0, where, title, false, 0, kFirstWindowOfClass, true, 0);
    if (!w)
        return 0;
    s->w = w;
    s->colour = colour % COLOURS;
    SetPort(w);
    RGBBackColor(&paper[s->colour]);
    TextFont(3);
    TextSize(12);
    Rect r;
    text_rect(w, &r);
    s->te = TENew(&r, &r);
    TESetText(text, len, s->te);
    TESetSelect(len, len, s->te);
    ShowWindow(w);
    SelectWindow(w);
    return s;
}

static void new_note(void)
{
    static int n;
    Rect r = { (int16_t)(120 + n * 22), (int16_t)(260 + n * 22), (int16_t)(120 + n * 22 + 150),
               (int16_t)(260 + n * 22 + 190) };
    n = (n + 1) % 12;
    if (make(&r, next_colour, "", 0))
        dirty = true;
    next_colour = (uint8_t)((next_colour + 1) % COLOURS);
}

static void forget(struct sticky *s)
{
    TEDispose(s->te);
    DisposeWindow(s->w);
    s->w = 0;
    s->te = 0;
    dirty = true;
}

/* ---- the file ---- */

static uint8_t buf[4 + 2 + MAX_NOTES * (12 + NOTE_MAX)];

static void save(void)
{
    if (!dirty)
        return;
    memcpy(buf, "STIK", 4);
    int32_t at = 6, n = 0;
    /* back to front, so they come back stacked the same way */
    WindowPtr order[MAX_NOTES];
    int k = 0;
    for (WindowPtr w = FrontWindow(); w && k < MAX_NOTES; w = GetNextWindow(w))
        if (of(w))
            order[k++] = w;
    for (int i = k - 1; i >= 0; i--) {
        struct sticky *s = of(order[i]);
        SetPort(s->w);
        Rect r;
        GetPortRect(&r);
        Point tl = { r.top, r.left }, br = { r.bottom, r.right };
        LocalToGlobal(&tl);
        LocalToGlobal(&br);
        int32_t len = (int16_t)rd16(deref(s->te) + teLength);
        if (len > NOTE_MAX)
            len = NOTE_MAX;
        da_put16(buf + at, tl.v), da_put16(buf + at + 2, tl.h);
        da_put16(buf + at + 4, br.v), da_put16(buf + at + 6, br.h);
        buf[at + 8] = s->colour;
        buf[at + 9] = 0;
        da_put16(buf + at + 10, len);
        memcpy(buf + at + 12, G(deref(TEGetText(s->te))), (size_t)len);
        at += 12 + len;
        n++;
    }
    da_put16(buf + 4, n);
    if (da_save(FILE_NAME, buf, at, SIG, FOUR_CC('S', 'T', 'f', 'l')))
        dirty = false;
}

static void load(void)
{
    int32_t n = da_load(FILE_NAME, buf, sizeof buf);
    if (n < 6 || memcmp(buf, "STIK", 4)) {
        static const char *hello =
            "Stickies are notes for the screen.\r\rChoose New Note from the File menu for another, "
            "and a colour from the Color menu. They are kept until you close them.";
        Rect r = { 90, 640, 260, 860 };
        make(&r, 0, hello, (int)strlen(hello));
        dirty = true;
        return;
    }
    int count = da_get16(buf + 4);
    int32_t at = 6;
    for (int i = 0; i < count && at + 12 <= n; i++) {
        Rect r = { (int16_t)da_get16(buf + at), (int16_t)da_get16(buf + at + 2), (int16_t)da_get16(buf + at + 4),
                   (int16_t)da_get16(buf + at + 6) };
        uint8_t colour = buf[at + 8];
        int len = da_get16(buf + at + 10);
        if (len < 0 || len > NOTE_MAX || at + 12 + len > n)
            break;
        if (r.bottom - r.top < 60 || r.right - r.left < 80 || r.top < 20 || r.top > 760 || r.left > 1000)
            r = (Rect){ 120, 300, 270, 490 };   /* somewhere it can be seen */
        make(&r, colour, (const char *)buf + at + 12, len);
        at += 12 + len;
    }
}

/* ---- drawing ---- */

static void draw(struct sticky *s)
{
    SetPort(s->w);
    Rect r;
    GetPortRect(&r);
    RGBBackColor(&paper[s->colour]);
    EraseRect(&r);
    RGBForeColor(&ink);
    TEUpdate(&r, s->te);
    /* the grip: three short diagonals in the corner */
    RGBForeColor(&grip_ink);
    for (int k = 3; k <= 9; k += 3) {
        MoveTo((int16_t)(r.right - k - 1), (int16_t)(r.bottom - 2));
        LineTo((int16_t)(r.right - 2), (int16_t)(r.bottom - k - 1));
    }
}

static void update_menus(void)
{
    struct sticky *s = of(FrontWindow());
    MenuHandle e = GetMenuHandle(M_EDIT), c = GetMenuHandle(M_COLOR), f = GetMenuHandle(M_FILE);
    int16_t s0 = s ? (int16_t)rd16(deref(s->te) + teSelStart) : 0, s1 = s ? (int16_t)rd16(deref(s->te) + teSelEnd) : 0;
    for (int i = I_CUT; i <= I_SELECT_ALL; i++)
        if (s && (i == I_PASTE || i == I_SELECT_ALL || s0 < s1))
            EnableItem(e, (int16_t)i);
        else
            DisableItem(e, (int16_t)i);
    if (s)
        EnableItem(f, I_CLOSE);
    else
        DisableItem(f, I_CLOSE);
    for (int i = 0; i < COLOURS; i++)
        CheckItem(c, (int16_t)(i + 1), s && s->colour == i);
}

static void close_note(struct sticky *s)
{
    if (!s)
        return;
    int16_t len = (int16_t)rd16(deref(s->te) + teLength);
    if (len && Alert(ALRT_DELETE, 0) != 1)
        return;
    forget(s);
}

static void do_command(int32_t mc)
{
    int16_t m = (int16_t)(mc >> 16), i = (int16_t)mc;
    struct sticky *s = of(FrontWindow());
    switch (m) {
    case M_APPLE:
        if (i == I_ABOUT)
            Alert(ALRT_ABOUT, 0);
        break;
    case M_FILE:
        if (i == I_NEW)
            new_note();
        else if (i == I_CLOSE)
            close_note(s);
        else if (i == I_QUIT)
            quit = true;
        break;
    case M_EDIT:
        if (!s)
            break;
        SetPort(s->w);
        RGBForeColor(&ink);
        dirty = true;
        switch (i) {
        case I_CUT: TECut(s->te); break;
        case I_COPY: TECopy(s->te); break;
        case I_PASTE: TEPaste(s->te); break;
        case I_CLEAR: TEDelete(s->te); break;
        case I_SELECT_ALL: TESetSelect(0, 32767, s->te); break;
        }
        break;
    case M_COLOR:
        if (s && i >= 1 && i <= COLOURS) {
            s->colour = (uint8_t)(i - 1);
            next_colour = s->colour;
            SetPort(s->w);
            Rect r;
            GetPortRect(&r);
            InvalRect(&r);
            dirty = true;
        }
        break;
    }
    HiliteMenu(0);
}

static void grow(struct sticky *s, Point where)
{
    Rect limits = { 60, 90, 700, 900 };
    int32_t sz = GrowWindow(s->w, where, &limits);
    if (!sz)
        return;
    SizeWindow(s->w, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
    set_te_rects(s);
    SetPort(s->w);
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
    dirty = true;
}

int main(void)
{
    da_start(GetNewMBar(MBAR_ID), &quit);
    load();
    uint32_t last_save = TickCount();
    while (!quit) {
        EventRecord e;
        struct sticky *front = of(FrontWindow());
        if (front)
            TEIdle(front->te);
        if (dirty && TickCount() - last_save > 600) {
            save();
            last_save = TickCount();
        }
        bool any = false;
        for (int i = 0; i < MAX_NOTES; i++)
            any |= notes[i].w != 0;
        if (!any) {                             /* the last note closed: Stickies is done */
            quit = true;
            break;
        }
        if (!WaitNextEvent(everyEvent, &e, 15, 0))
            continue;
        WindowPtr w;
        struct sticky *s;
        switch (e.what) {
        case mouseDown: {
            int part = FindWindow(e.where, &w);
            s = of(w);
            switch (part) {
            case inMenuBar:
                update_menus();
                do_command(MenuSelect(e.where));
                break;
            case inDrag:
                if (s) {
                    da_drag(w, e.where);
                    dirty = true;
                }
                break;
            case inGoAway:
                if (s && TrackGoAway(w, e.where))
                    close_note(s);
                break;
            case inGrow:
                if (s && w == FrontWindow())
                    grow(s, e.where);
                else if (s)
                    SelectWindow(w);
                break;
            case inContent:
                if (!s)
                    break;
                if (w != FrontWindow()) {
                    SelectWindow(w);
                } else {
                    Point p = e.where;
                    SetPort(w);
                    GlobalToLocal(&p);
                    Rect r;
                    GetPortRect(&r);
                    if (p.h >= r.right - GRIP && p.v >= r.bottom - GRIP)
                        grow(s, e.where);
                    else
                        TEClick(p, (e.modifiers & shiftKey) != 0, s->te);
                }
                break;
            }
            break;
        }
        case keyDown:
        case autoKey: {
            uint8_t c = (uint8_t)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                update_menus();
                do_command(MenuKey((int16_t)c));
                break;
            }
            s = of(FrontWindow());
            if (!s)
                break;
            SetPort(s->w);
            RGBForeColor(&ink);
            int32_t l = (int16_t)rd16(deref(s->te) + teLength);
            if (l < NOTE_MAX - 1 || c == 8 || (c >= 0x1c && c <= 0x1f)) {
                TEKey((int16_t)c, s->te);
                dirty = true;
            } else {
                SysBeep(1);
            }
            break;
        }
        case updateEvt:
            s = of((WindowPtr)e.message);
            if (s) {
                SetPort(s->w);
                BeginUpdate(s->w);
                draw(s);
                EndUpdate(s->w);
            }
            break;
        case activateEvt:
            s = of((WindowPtr)e.message);
            if (s) {
                SetPort(s->w);
                if (e.modifiers & activeFlag)
                    TEActivate(s->te);
                else
                    TEDeactivate(s->te);
            }
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    dirty = true;
    save();
    for (int i = 0; i < MAX_NOTES; i++)
        if (notes[i].w)
            forget(&notes[i]);
    return 0;
}
