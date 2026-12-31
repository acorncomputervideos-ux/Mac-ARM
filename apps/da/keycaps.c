/*
 * Key Caps - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * A picture of the keyboard with what each key types in the keyboard
 * layout in use (chosen in the Keyboard control panel). Hold Shift,
 * Option or both and the caps change; keys held down are shown pressed;
 * what is typed collects in the strip above, where Copy takes it. Keys
 * that start an accent (dead keys) are tinted.
 *
 * The U.S. layout is drawn on an ANSI keyboard (a wide Return, \ above
 * it), the others on an ISO one (a tall Return, a key left of Z) - the
 * keyboards those layouts come on. The key codes are the Apple Extended
 * Keyboard's virtual key codes, as in tools/kchr.py.
 */
#include "../da/da.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_COPY = 4, I_CLEAR = 6 };
enum { U = 30, MARGIN = 12, STRIP_TOP = 10, STRIP_H = 30, KB_TOP = 52, FOOT = 20 };
enum { MAX_TYPED = 200 };

/* A key: virtual key code (0xff: none), place and width in quarter units,
 * and a name for keys that don't type a character */
struct key {
    uint8_t vk;
    uint8_t row, x4, w4, h;                     /* h: rows tall (ISO Return) */
    const char *name;
};


static const uint8_t row0[] = { 0x32, 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1a, 0x1c, 0x19, 0x1d, 0x1b, 0x18 };
static const uint8_t row1[] = { 0x0c, 0x0d, 0x0e, 0x0f, 0x11, 0x10, 0x20, 0x22, 0x1f, 0x23, 0x21, 0x1e };
static const uint8_t row2[] = { 0x00, 0x01, 0x02, 0x03, 0x05, 0x04, 0x26, 0x28, 0x25, 0x29, 0x27 };
static const uint8_t row3[] = { 0x06, 0x07, 0x08, 0x09, 0x0b, 0x2d, 0x2e, 0x2b, 0x2f, 0x2c };

static struct key kb[80];
static int nkb;
static bool iso;

static void add(uint8_t vk, int row, int x4, int w4, int h, const char *name)
{
    kb[nkb++] = (struct key){ vk, (uint8_t)row, (uint8_t)x4, (uint8_t)w4, (uint8_t)h, name };
}

/* The keyboard's keys, ANSI or ISO; widths in quarters of a key */
static void build(void)
{
    nkb = 0;
    int x = 0;
    for (unsigned i = 0; i < sizeof row0; i++, x += 4)
        add(row0[i], 0, x, 4, 1, 0);
    add(0x33, 0, x, 8, 1, "delete");
    add(0x30, 1, 0, 6, 1, "tab");
    x = 6;
    for (unsigned i = 0; i < sizeof row1; i++, x += 4)
        add(row1[i], 1, x, 4, 1, 0);
    if (!iso)
        add(0x2a, 1, x, 6, 1, 0);
    else
        add(0x24, 1, x + 1, 5, 2, "return");    /* tall, across two rows */
    add(0x39, 2, 0, 7, 1, "caps lock");
    x = 7;
    for (unsigned i = 0; i < sizeof row2; i++, x += 4)
        add(row2[i], 2, x, 4, 1, 0);
    if (iso)
        add(0x2a, 2, x, 4, 1, 0);
    else
        add(0x24, 2, x, 9, 1, "return");
    if (iso) {
        add(0x38, 3, 0, 5, 1, "shift");
        add(0x0a, 3, 5, 4, 1, 0);
        x = 9;
    } else {
        add(0x38, 3, 0, 9, 1, "shift");
        x = 9;
    }
    for (unsigned i = 0; i < sizeof row3; i++, x += 4)
        add(row3[i], 3, x, 4, 1, 0);
    add(0x3c, 3, x, 60 - x, 1, "shift");
    add(0x3b, 4, 0, 6, 1, "control");
    add(0x3a, 4, 6, 5, 1, "option");
    add(0x37, 4, 11, 6, 1, "cmd");
    add(0x31, 4, 17, 26, 1, 0);
    add(0x36, 4, 43, 6, 1, "cmd");
    add(0x3d, 4, 49, 5, 1, "option");
    add(0x3e, 4, 54, 6, 1, "control");
}

static const RGBColor back = { 0xdede, 0xdede, 0xe2e2 }, case_c = { 0x4444, 0x4848, 0x5252 },
                      cap = { 0xf8f8, 0xf8f8, 0xf6f6 }, cap_side = { 0xa4a4, 0xa6a6, 0xaeae },
                      cap_down = { 0xb4b4, 0xcccc, 0xf0f0 }, mod_cap = { 0xd8d8, 0xdada, 0xe0e0 },
                      dead_cap = { 0xffff, 0xe4e4, 0xb4b4 }, ink = { 0x1c1c, 0x1c1c, 0x2020 },
                      faint = { 0x6060, 0x6060, 0x6868 }, strip = { 0xffff, 0xffff, 0xffff },
                      strip_edge = { 0x8080, 0x8080, 0x8888 };

static bool quit;
static WindowPtr win;
static KeyMap held;
static uint16_t mods;
static char typed[MAX_TYPED + 1];
static int ntyped;

static bool is_down(const KeyMap k, uint8_t vk) { return vk < 128 && (k[vk >> 3] >> (vk & 7) & 1); }

static uint16_t mods_of(const KeyMap k)
{
    uint16_t m = 0;
    if (is_down(k, 0x38) || is_down(k, 0x3c)) m |= shiftKey;
    if (is_down(k, 0x39)) m |= alphaLock;
    if (is_down(k, 0x3a) || is_down(k, 0x3d)) m |= optionKey;
    if (is_down(k, 0x3b) || is_down(k, 0x3e)) m |= controlKey;
    if (is_down(k, 0x37) || is_down(k, 0x36)) m |= cmdKey;
    return m;
}

/* Whether a modifier key is "down": held, or its modifier is */
static bool key_down(const struct key *k)
{
    switch (k->vk) {
    case 0x38: case 0x3c: return mods & shiftKey;
    case 0x39: return mods & alphaLock;
    case 0x3a: case 0x3d: return mods & optionKey;
    case 0x3b: case 0x3e: return mods & controlKey;
    case 0x37: case 0x36: return mods & cmdKey;
    }
    return is_down(held, k->vk);
}

static void key_rect(const struct key *k, Rect *r)
{
    r->left = (int16_t)(MARGIN + 6 + k->x4 * U / 4);
    r->right = (int16_t)(MARGIN + 6 + (k->x4 + k->w4) * U / 4 - 3);
    r->top = (int16_t)(KB_TOP + 6 + k->row * U);
    r->bottom = (int16_t)(KB_TOP + 6 + (k->row + k->h) * U - 3);
}

static void draw_key(const struct key *k)
{
    Rect r;
    key_rect(k, &r);
    bool down = key_down(k);
    uint32_t c = k->name ? 0 : kbd_key_cap(k->vk, mods & ~cmdKey);
    bool dead = (c & 0x10000) != 0;
    uint8_t ch = (uint8_t)c;
    RGBForeColor(&case_c);                      /* the gap the key sits in */
    Rect well = r;
    well.right += 1, well.bottom += 1;
    PaintRect(&well);
    Rect top = r;
    if (down) {
        top.top += 2;
    } else {
        RGBForeColor(&cap_side);
        PaintRoundRect(&r, 6, 6);
        top.bottom -= 3, top.right -= 1;
    }
    RGBForeColor(down ? &cap_down : k->name ? &mod_cap : dead ? &dead_cap : &cap);
    PaintRoundRect(&top, 6, 6);
    RGBForeColor(&ink);
    if (k->name) {
        if (k->vk == 0x31)
            return;
        TextFont(3);
        TextSize(9);
        RGBForeColor(&faint);
        MoveTo((int16_t)(top.left + 4), (int16_t)(top.bottom - 4));
        DrawText(k->name, 0, (int16_t)strlen(k->name));
        return;
    }
    if (ch < 0x20 || ch == 0x7f)
        return;
    char s[2] = { (char)ch, 0 };
    TextFont(3);
    TextSize(14);
    da_centre(s, (top.left + top.right) / 2, (top.top + top.bottom) / 2 + 5);
}

static void strip_rect(Rect *r)
{
    Rect p;
    GetPortRect(&p);
    r->left = MARGIN, r->right = (int16_t)(p.right - MARGIN), r->top = STRIP_TOP, r->bottom = STRIP_TOP + STRIP_H;
}

static void draw_strip(void)
{
    Rect r;
    strip_rect(&r);
    RGBForeColor(&strip_edge);
    FrameRect(&r);
    InsetRect(&r, 1, 1);
    RGBForeColor(&strip);
    PaintRect(&r);
    TextFont(3);
    TextSize(18);
    RGBForeColor(&ink);
    int start = 0, room = r.right - r.left - 12;
    while (start < ntyped && TextWidth(typed, (int16_t)start, (int16_t)(ntyped - start)) > room)
        start++;                                /* the end of it, when it's too long */
    MoveTo((int16_t)(r.left + 6), (int16_t)(r.bottom - 8));
    DrawText(typed, (int16_t)start, (int16_t)(ntyped - start));
}

static void draw_footer(void)
{
    Rect p;
    GetPortRect(&p);
    Rect r = { (int16_t)(p.bottom - FOOT), p.left, p.bottom, p.right };
    RGBForeColor(&back);
    PaintRect(&r);
    char s[64];
    ksnprintf(s, sizeof s, "Keyboard layout: %s", kbd_layout_name());
    TextFont(3);
    TextSize(10);
    RGBForeColor(&faint);
    MoveTo((int16_t)(MARGIN + 2), (int16_t)(p.bottom - 7));
    DrawText(s, 0, (int16_t)strlen(s));
    const char *hint = "Hold Shift or Option to see more";
    int16_t w = TextWidth(hint, 0, (int16_t)strlen(hint));
    MoveTo((int16_t)(p.right - MARGIN - 2 - w), (int16_t)(p.bottom - 7));
    DrawText(hint, 0, (int16_t)strlen(hint));
}

static void draw_all(void)
{
    Rect p;
    GetPortRect(&p);
    RGBForeColor(&back);
    PaintRect(&p);
    draw_strip();
    Rect c = { KB_TOP, MARGIN, (int16_t)(KB_TOP + 5 * U + 9), (int16_t)(MARGIN + 15 * U + 9) };
    RGBForeColor(&case_c);
    PaintRoundRect(&c, 12, 12);
    for (int i = 0; i < nkb; i++)
        draw_key(&kb[i]);
    draw_footer();
}

/* Keys and modifiers as they are now; redraw what changed */
static void poll(void)
{
    KeyMap now;
    GetKeys(now);
    uint16_t m = mods_of(now);
    bool layout_changed = false;
    static char last_layout[32];
    if (strcmp(last_layout, kbd_layout_name())) {
        int n = (int)strlen(kbd_layout_name());
        memcpy(last_layout, kbd_layout_name(), (size_t)(n < 31 ? n : 31) + 1);
        last_layout[31] = 0;
        bool want = strcmp(last_layout, "U.S.") != 0;
        if (want != iso) {
            iso = want;
            build();
        }
        layout_changed = true;
    }
    SetPort(win);
    if (layout_changed) {
        memcpy(held, now, sizeof held);
        mods = m;
        draw_all();
        return;
    }
    bool all = m != mods;
    mods = m;
    for (int i = 0; i < nkb; i++) {
        bool was = is_down(held, kb[i].vk), is = is_down(now, kb[i].vk);
        if (all || was != is) {
            memcpy(held, now, sizeof held);
            draw_key(&kb[i]);
        }
    }
    memcpy(held, now, sizeof held);
}

static void copy(void)
{
    if (!ntyped)
        return;
    Ptr p = NewPtr(ntyped);
    if (!p)
        return;
    memcpy(G(p), typed, (size_t)ntyped);
    ZeroScrap();
    PutScrap(ntyped, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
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
        if (i == I_COPY) {
            copy();
        } else if (i == I_CLEAR) {
            ntyped = 0;
            SetPort(win);
            draw_strip();
        }
        break;
    }
    HiliteMenu(0);
}

int main(void)
{
    da_start(GetNewMBar(MBAR_ID), &quit);
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    RGBBackColor(&back);
    iso = strcmp(kbd_layout_name(), "U.S.") != 0;
    build();
    ShowWindow(win);
    SelectWindow(win);
    while (!quit) {
        EventRecord e;
        bool got = WaitNextEvent(everyEvent, &e, 2, 0);
        if (win == FrontWindow())
            poll();
        if (!got)
            continue;
        WindowPtr w;
        switch (e.what) {
        case mouseDown:
            switch (FindWindow(e.where, &w)) {
            case inMenuBar:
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
                if (w != FrontWindow())
                    SelectWindow(w);
                break;
            }
            break;
        case keyDown:
        case autoKey: {
            uint8_t c = (uint8_t)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_command(MenuKey((int16_t)c));
                break;
            }
            if (c == 8) {
                if (ntyped)
                    ntyped--;
            } else if (c >= 0x20 && c != 0x7f) {
                if (ntyped == MAX_TYPED) {
                    memmove(typed, typed + 1, MAX_TYPED - 1);
                    ntyped--;
                }
                typed[ntyped++] = (char)c;
            } else {
                break;
            }
            SetPort(win);
            draw_strip();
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
    DisposeWindow(win);
    return 0;
}
