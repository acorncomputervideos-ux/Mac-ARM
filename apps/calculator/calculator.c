/*
 * Calculator - a native Ninefold application (original code; docs/APPS.md).
 *
 * A desk calculator with a memory. There is no floating point in a
 * native application, so numbers are decimal: a 64-bit mantissa and a
 * power of ten, with 128-bit intermediate products (decimal.c). That also
 * means 0.1 + 0.2 is exactly 0.3. The display shows up to 12 significant
 * digits.
 *
 * Keys: digits, . + - * x / = Return Enter %, Delete, Escape or C to
 * clear; M adds to the memory, R recalls it. Edit > Copy copies the
 * display to the scrap; Paste enters the number on it.
 */
#include "ninefold.h"
#include "decimal.h"
#include "decimal.c"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6 };
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */

#define DIGITS DEC_DIGITS

static struct dec acc;                      /* the left operand */
static char entry[DIGITS + 3];              /* what is being typed, or "" */
static struct dec shown;                    /* what the display shows when not typing */
static struct dec memory;
static bool has_memory;
static char op;                             /* pending + - * /, or 0 */
static char last[48];                       /* the sum just worked out, above the number */
static bool error, fresh = true;
static bool quitting;
static WindowPtr win;

/* ---- the calculator ---- */
static struct dec current(void) { return entry[0] ? dec_parse(entry) : shown; }

static void apply(void)
{
    struct dec b = current();
    switch (op) {
    case '+': acc = dec_add(acc, b); break;
    case '-': acc = dec_add(acc, dec_neg(b)); break;
    case '*': acc = dec_mul(acc, b); break;
    case '/': acc = dec_div(acc, b, &error); break;
    default:  acc = b; break;
    }
    if (acc.e > 99 || acc.e < -99)
        error = true;
    shown = acc;
    entry[0] = 0;
}

static const char *op_name(char k)
{
    switch (k) {
    case '/': return "\xd6";                /* divide (Mac Roman) */
    case '*': return "x";
    case '-': return "-";
    case '+': return "+";
    default:  return "";
    }
}

static void press(char k)
{
    if (k == 'C') {
        acc = shown = (struct dec){ 0, 0 };
        entry[0] = 0;
        last[0] = 0;
        op = 0;
        error = false;
        fresh = true;
        return;
    }
    /* the memory works even after an error, except M+ and M- */
    if (k == 'c') {                         /* MC */
        memory = (struct dec){ 0, 0 };
        has_memory = false;
        return;
    }
    if (k == 'r') {                         /* MR */
        if (error)
            return;
        shown = memory;
        entry[0] = 0;
        fresh = true;
        return;
    }
    if (error)
        return;
    if (k == 'p' || k == 'm') {             /* M+ M- */
        struct dec v = current();
        memory = dec_add(memory, k == 'p' ? v : dec_neg(v));
        has_memory = memory.m != 0;
        shown = v;
        entry[0] = 0;
        fresh = true;
        return;
    }
    int n = (int)strlen(entry), digits = 0;
    for (int i = 0; i < n; i++)
        digits += entry[i] >= '0' && entry[i] <= '9';
    if ((k >= '0' && k <= '9') || k == '.') {
        if (fresh) {
            entry[0] = 0;
            n = 0;
            fresh = false;
        }
        for (int i = 0; i < n; i++)
            if (k == '.' && entry[i] == '.')
                return;
        if (digits >= DIGITS || n >= (int)sizeof entry - 2)
            return;
        if (k == '0' && n == 1 && entry[0] == '0')
            return;
        if (k != '.' && n == 1 && entry[0] == '0')
            n = 0;
        if (k == '.' && !n)
            entry[n++] = '0';
        entry[n++] = k;
        entry[n] = 0;
    } else if (k == '\b') {
        if (n)
            entry[n - 1] = 0;
    } else if (k == 'n') {                  /* +/- */
        if (entry[0] == '-')
            memmove(entry, entry + 1, (size_t)n);
        else if (entry[0] && n < (int)sizeof entry - 1) {
            memmove(entry + 1, entry, (size_t)n + 1);
            entry[0] = '-';
        } else if (!entry[0])
            shown = dec_neg(shown);
    } else if (k == '%') {                  /* a percentage of the left operand, or /100 */
        struct dec b = dec_mul(current(), (struct dec){ 1, -2 });
        if (op == '+' || op == '-')
            b = dec_mul(acc, b);
        shown = b;
        entry[0] = 0;
        fresh = true;
    } else if (k == '=') {
        if (op) {
            char a[24], b[24];
            dec_format(acc, a, sizeof a);
            dec_format(current(), b, sizeof b);
            ksnprintf(last, sizeof last, "%s %s %s =", a, op_name(op), b);
        }
        apply();
        op = 0;
        fresh = true;
    } else {                                /* + - * / */
        if (entry[0] || !op)
            apply();
        op = k;
        last[0] = 0;
        fresh = true;
    }
}

/* What the display shows. */
static void display_text(char *s, int cap)
{
    if (error)
        ksnprintf(s, (size_t)cap, "Error");
    else if (entry[0])
        ksnprintf(s, (size_t)cap, "%s", entry);
    else
        dec_format(shown, s, cap);
}

/* ---- the window ---- */
#define BW 50
#define BH 34
#define MH 24                               /* the memory keys are lower */
#define GAP 6
#define PAD 12
#define DISP_H 62
#define ROWS 6
#define WIN_W (2 * PAD + 4 * BW + 3 * GAP)
#define KEYS_TOP (PAD + DISP_H + PAD)
#define WIN_H (KEYS_TOP + MH + GAP + (ROWS - 1) * (BH + GAP) + PAD - GAP)

static const char keys[ROWS][4] = {
    { 'c', 'r', 'm', 'p' },                 /* MC MR M- M+ */
    { 'C', 'n', '%', '/' },
    { '7', '8', '9', '*' },
    { '4', '5', '6', '-' },
    { '1', '2', '3', '+' },
    { '0', 0, '.', '=' },                   /* 0 is two keys wide */
};

static const char *label(char k)
{
    static char s[2];
    switch (k) {
    case 'c': return "MC";
    case 'r': return "MR";
    case 'm': return "M-";
    case 'p': return "M+";
    case 'n': return "\xb1";                /* plus-minus (Mac Roman) */
    case '/': return "\xd6";                /* divide */
    case '*': return "x";
    case '-': return "-";
    case 'C': return "C";
    default:  s[0] = k; s[1] = 0; return s;
    }
}

static void rgb(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    RGBForeColor(&r);
}

static void text_at(int h, int v, const char *s)
{
    MoveTo((int16_t)h, (int16_t)v);
    DrawText(s, 0, (int16_t)strlen(s));
}

static int text_width(const char *s) { return TextWidth(s, 0, (int16_t)strlen(s)); }

static Rect key_rect(int row, int col)
{
    int t = row == 0 ? KEYS_TOP : KEYS_TOP + MH + GAP + (row - 1) * (BH + GAP);
    int l = PAD + col * (BW + GAP);
    int w = (row == ROWS - 1 && col == 0) ? 2 * BW + GAP : BW;
    Rect r;
    SetRect(&r, (int16_t)l, (int16_t)t, (int16_t)(l + w), (int16_t)(t + (row == 0 ? MH : BH)));
    return r;
}

static bool find_key(Point p, int *row, int *col)
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < 4; c++) {
            Rect k = key_rect(r, c);
            if (keys[r][c] && PtInRect(p, &k)) {
                *row = r;
                *col = c;
                return true;
            }
        }
    return false;
}

static void draw_key(int r, int c, bool down)
{
    char k = keys[r][c];
    if (!k)
        return;
    Rect b = key_rect(r, c);
    bool opk = k == '/' || k == '*' || k == '-' || k == '+';
    uint32_t face = r == 0 ? 0xd4d4dc : k == 'C' ? 0xe6b8a8 : k == '=' ? 0x8fa8dc : opk ? 0xb8c6e6 : 0xf0f0f0;
    rgb(down ? 0x666666 : face);
    PaintRoundRect(&b, 10, 10);
    if (!down) {                            /* a lighter top edge: the key stands up */
        rgb(0xffffff);
        MoveTo((int16_t)(b.left + 5), (int16_t)(b.top + 1));
        LineTo((int16_t)(b.right - 6), (int16_t)(b.top + 1));
    }
    rgb(0x444444);
    FrameRoundRect(&b, 10, 10);
    rgb(down ? 0xffffff : 0x000000);
    TextFont(kFontSans);
    TextSize(r == 0 ? 10 : 14);
    TextFace(bold);
    const char *s = label(k);
    int base = r == 0 ? b.top + 16 : b.top + 22;
    text_at((b.left + b.right - text_width(s)) / 2, base, s);
    TextFace(normal);
    rgb(0x000000);
}

static void draw_display(void)
{
    Rect d;
    SetRect(&d, PAD, PAD, (int16_t)(WIN_W - PAD), (int16_t)(PAD + DISP_H));
    rgb(0xe6eedb);
    PaintRect(&d);
    rgb(0x55604a);
    FrameRect(&d);
    rgb(0xffffff);
    MoveTo((int16_t)(d.left + 1), (int16_t)(d.bottom));
    LineTo((int16_t)d.right, (int16_t)d.bottom);
    /* the line above: the sum just worked out, or the pending operation */
    TextFont(kFontSans);
    TextSize(10);
    TextFace(normal);
    rgb(0x55604a);
    char top[64];
    if (last[0])
        ksnprintf(top, sizeof top, "%s", last);
    else if (op) {
        char a[24];
        dec_format(acc, a, sizeof a);
        ksnprintf(top, sizeof top, "%s %s", a, op_name(op));
    } else
        top[0] = 0;
    text_at(d.right - 8 - text_width(top), d.top + 15, top);
    if (has_memory)
        text_at(d.left + 7, d.top + 15, "M");
    /* the number, as big as it fits */
    char s[40];
    display_text(s, sizeof s);
    rgb(error ? 0xaa2222 : 0x10140c);
    TextFace(normal);
    int size = 24;
    TextSize((int16_t)size);
    while (size > 12 && text_width(s) > d.right - d.left - 16) {
        size = size == 24 ? 18 : size == 18 ? 14 : 12;
        TextSize((int16_t)size);
    }
    text_at(d.right - 8 - text_width(s), d.bottom - 10, s);
    rgb(0x000000);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    rgb(0xdcdcdc);
    PaintRect(&r);
    draw_display();
    for (int row = 0; row < ROWS; row++)
        for (int c = 0; c < 4; c++)
            draw_key(row, c, false);
}

static void flash_key(char k)
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < 4; c++)
            if (keys[r][c] == k) {
                draw_key(r, c, true);
                uint32_t until = TickCount() + 5;
                while (TickCount() < until) {
                    EventRecord ev;
                    WaitNextEvent(0, &ev, 1, 0);
                }
                draw_key(r, c, false);
            }
}

static void click(Point p)
{
    int r, c;
    if (!find_key(p, &r, &c))
        return;
    bool in = true;
    draw_key(r, c, true);
    while (StillDown()) {                   /* track like a button */
        Point q;
        GetMouse(&q);
        Rect k = key_rect(r, c);
        bool now = PtInRect(q, &k);
        if (now != in) {
            in = now;
            draw_key(r, c, in);
        }
        EventRecord ev;
        WaitNextEvent(0, &ev, 1, 0);
    }
    draw_key(r, c, false);
    if (in) {
        press(keys[r][c]);
        draw_display();
    }
}

static bool key(char k)
{
    switch (k) {
    case 'x': case 'X': k = '*'; break;
    case '\r': case 0x03: k = '='; break;
    case 0x1b: case 'c': case 'C': k = 'C'; break;
    case 0x08: case 0x7f: k = '\b'; break;
    case 'M': k = 'p'; break;
    case 'R': k = 'r'; break;
    default: break;
    }
    if (!((k >= '0' && k <= '9') || k == '.' || k == '+' || k == '-' || k == '*' || k == '/' ||
          k == '=' || k == '%' || k == 'C' || k == '\b' || k == 'p' || k == 'r'))
        return false;
    flash_key(k);
    press(k);
    draw_display();
    return true;
}

/* ---- the scrap ---- */
static void copy(void)
{
    if (error)
        return;
    char s[40];
    display_text(s, sizeof s);
    int32_t n = (int32_t)strlen(s);
    Ptr p = NewPtr(n);
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, TEXT_TYPE, p);
    DisposePtr(p);
}

static void paste(void)
{
    Handle h = NewHandle(0);
    if (!h)
        return;
    uint32_t off = 0;
    int32_t n = GetScrap(h, TEXT_TYPE, &off);
    if (n > 0) {
        const char *t = G(rd32(h));
        fresh = true;
        bool any = false;
        for (int i = 0; i < n && i < 40; i++) {
            if (t[i] == '-' && !any) {
                any = true;
                press('0');
                press('n');
            } else if ((t[i] >= '0' && t[i] <= '9') || t[i] == '.') {
                any = true;
                press(t[i]);
            } else if (t[i] != ',' && t[i] != ' ' && any)
                break;
        }
    }
    DisposeHandle(h);
    draw_display();
}

/* ---- menus and events ---- */
static void close_window(void)
{
    if (win)
        DisposeWindow(win);
    win = 0;
    quitting = true;                        /* one window: closing it is quitting */
}

static void update_menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT);
    DisableItem(e, I_CUT);
    if (error)
        DisableItem(e, I_COPY);
    else
        EnableItem(e, I_COPY);
    uint32_t off = 0;
    if (GetScrap(0, TEXT_TYPE, &off) > 0)
        EnableItem(e, I_PASTE);
    else
        DisableItem(e, I_PASTE);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    if (win)
        SetPort(win);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_CLOSE || item == I_QUIT)
            close_window();
        break;
    case M_EDIT:
        if (item == I_COPY)
            copy();
        else if (item == I_PASTE)
            paste();
        else if (item == I_CLEAR) {
            press('C');
            draw_display();
        }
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
            close_window();
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            click(p);
        }
        break;
    }
}

static void handle_event(EventRecord *e)
{
    switch (e->what) {
    case mouseDown:
        mouse_down(e);
        break;
    case keyDown:
    case autoKey: {
        char c = (char)(e->message & charCodeMask);
        if (e->modifiers & cmdKey) {
            update_menus();
            do_command(MenuKey((int16_t)c));
        } else if (win) {
            SetPort(win);
            if (!key(c))
                SysBeep(1);
        }
        break;
    }
    case updateEvt: {
        WindowPtr w = (WindowPtr)e->message;
        SetPort(w);
        BeginUpdate(w);
        draw_all();
        EndUpdate(w);
        break;
    }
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
    return errAEEventNotHandled;            /* the calculator has no documents */
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    close_window();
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
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SizeWindow(win, WIN_W, WIN_H, false);
    ShowWindow(win);
    SelectWindow(win);
    SetPort(win);
    while (!quitting) {
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, 30, 0))
            handle_event(&e);
    }
    return 0;
}
