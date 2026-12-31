/*
 * Calculator - an Indigo menu item of Ninefold's (original code;
 * docs/DESKTOP.md).
 *
 * A twelve-digit pocket calculator: click its keys or type them (digits,
 * . + - * / = Return Enter, Escape or c to clear, Delete for the last
 * digit, % and n for the sign). Copy puts the display on the clipboard;
 * Paste types the number on it.
 *
 * Native programs are built without floating point, so the sums are done
 * in fixed point: a 64-bit integer counting hundred-millionths, which
 * holds eleven digits before the point and eight after. Products and
 * quotients go through 128 bits, divided by the long-division routine
 * below (there is no 128-bit divide in the runtime).
 */
#include "../da/da.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_COPY = 4, I_PASTE = 5, I_CLEAR = 6 };

#define SCALE 100000000LL                       /* eight decimal places */
#define LIMIT 9999999999LL                      /* ten digits before the point */
#define DIGITS 12                               /* the display's width, in digits */

/* The keys: a label, the character that types it, and its place */
enum { K_DIGIT, K_POINT, K_OP, K_EQUALS, K_CLEAR, K_SIGN, K_PERCENT };
struct key {
    char ch;
    uint8_t kind, row, col, span;
};
static const struct key keys[] = {
    { 'c', K_CLEAR, 0, 0, 1 }, { 'n', K_SIGN, 0, 1, 1 }, { '%', K_PERCENT, 0, 2, 1 }, { '/', K_OP, 0, 3, 1 },
    { '7', K_DIGIT, 1, 0, 1 }, { '8', K_DIGIT, 1, 1, 1 }, { '9', K_DIGIT, 1, 2, 1 }, { '*', K_OP, 1, 3, 1 },
    { '4', K_DIGIT, 2, 0, 1 }, { '5', K_DIGIT, 2, 1, 1 }, { '6', K_DIGIT, 2, 2, 1 }, { '-', K_OP, 2, 3, 1 },
    { '1', K_DIGIT, 3, 0, 1 }, { '2', K_DIGIT, 3, 1, 1 }, { '3', K_DIGIT, 3, 2, 1 }, { '+', K_OP, 3, 3, 1 },
    { '0', K_DIGIT, 4, 0, 2 }, { '.', K_POINT, 4, 2, 1 }, { '=', K_EQUALS, 4, 3, 1 },
};
#define NKEYS ((int)(sizeof keys / sizeof keys[0]))
enum { KW = 40, KH = 32, GAP = 6, LEFT = 11, TOP = 66 };

static const RGBColor body = { 0xe4e4, 0xe2e2, 0xdcdc }, lcd = { 0xd6d6, 0xe0e0, 0xc6c6 },
                      lcd_ink = { 0x1c1c, 0x2424, 0x1818 }, edge = { 0x6060, 0x6060, 0x6464 },
                      digit_face = { 0xfafa, 0xfafa, 0xf6f6 }, op_face = { 0xf4f4, 0xc8c8, 0x8c8c },
                      clear_face = { 0xeeee, 0xa0a0, 0x9898 }, eq_face = { 0x9c9c, 0xc0c0, 0xecec },
                      fn_face = { 0xd4d4, 0xd4d4, 0xd0d0 }, ink = { 0x2020, 0x2020, 0x2424 };

static bool quit;

static void str_copy(char *d, const char *s)
{
    while ((*d++ = *s++))
        ;
}
static WindowPtr win;

/* The calculator's state */
static int64_t acc, shown;                      /* fixed point */
static char op;                                 /* 0, + - * / */
static char entry[DIGITS + 3];                  /* digits being typed, with '-' and '.' */
static bool entering, error;

/* ---- arithmetic ---- */

/* n / d for n < 2^127, d > 0: shift and subtract, a bit at a time */
static unsigned __int128 udiv128(unsigned __int128 n, uint64_t d, uint64_t *rem)
{
    unsigned __int128 q = 0, r = 0;
    for (int i = 127; i >= 0; i--) {
        r = r << 1 | ((n >> i) & 1);
        if (r >= d) {
            r -= d;
            q |= (unsigned __int128)1 << i;
        }
    }
    if (rem)
        *rem = (uint64_t)r;
    return q;
}

/* (a * b) / c, rounded half away from zero; false if it won't fit */
static bool muldiv(int64_t a, int64_t b, int64_t c, int64_t *out)
{
    bool neg = (a < 0) ^ (b < 0) ^ (c < 0);
    unsigned __int128 n = (unsigned __int128)(a < 0 ? -(uint64_t)a : (uint64_t)a) *
                          (b < 0 ? -(uint64_t)b : (uint64_t)b);
    uint64_t d = c < 0 ? -(uint64_t)c : (uint64_t)c, r;
    unsigned __int128 q = udiv128(n, d, &r);
    if (r >= d - r)
        q++;
    if (q > (unsigned __int128)LIMIT * SCALE + SCALE - 1)
        return false;
    *out = neg ? -(int64_t)q : (int64_t)q;
    return true;
}

static bool in_range(int64_t v) { return v <= LIMIT * SCALE + (SCALE - 1) && v >= -(LIMIT * SCALE + (SCALE - 1)); }

static bool apply(int64_t a, char o, int64_t b, int64_t *out)
{
    switch (o) {
    case '+': *out = a + b; return in_range(*out);
    case '-': *out = a - b; return in_range(*out);
    case '*': return muldiv(a, b, SCALE, out);
    case '/': return b && muldiv(a, SCALE, b, out);
    }
    *out = b;
    return true;
}

/* ---- numbers as text ---- */

static int64_t parse(const char *s)
{
    bool neg = *s == '-';
    if (neg)
        s++;
    int64_t whole = 0, frac = 0, unit = SCALE;
    for (; *s >= '0' && *s <= '9'; s++)
        whole = whole * 10 + (*s - '0');
    if (*s == '.')
        for (s++; *s >= '0' && *s <= '9' && unit > 1; s++) {
            unit /= 10;
            frac += (*s - '0') * unit;
        }
    int64_t v = whole * SCALE + frac;
    return neg ? -v : v;
}

static int ndigits(uint64_t v)
{
    int n = 1;
    while (v >= 10)
        v /= 10, n++;
    return n;
}

/* v as the display shows it: no more than DIGITS digits, no trailing zeros */
static void format(int64_t v, char *out)
{
    bool neg = v < 0;
    uint64_t u = neg ? -(uint64_t)v : (uint64_t)v;
    uint64_t whole = u / SCALE, frac = u % SCALE;
    int places = DIGITS - ndigits(whole);       /* the room left after the point */
    if (places > 8)
        places = 8;
    if (places < 0)
        places = 0;
    uint64_t div = 1, top = 1;
    for (int i = places; i < 8; i++)
        div *= 10;
    for (int i = 0; i < places; i++)
        top *= 10;
    uint64_t f = (frac + div / 2) / div;        /* rounded to the room there is */
    if (f >= top)                               /* rounding carried into the whole part */
        whole++, f = 0;
    char w[24];
    int nw = 0;
    do
        w[nw++] = (char)('0' + whole % 10);
    while (whole /= 10);
    char *p = out;
    if (neg && (nw > 1 || w[0] != '0' || f))
        *p++ = '-';
    while (nw)
        *p++ = w[--nw];
    if (f) {
        char d[9];
        for (int i = places - 1; i >= 0; i--, f /= 10)
            d[i] = (char)('0' + f % 10);
        int n = places;
        while (n && d[n - 1] == '0')
            n--;
        *p++ = '.';
        for (int i = 0; i < n; i++)
            *p++ = d[i];
    }
    *p = 0;
}

/* ---- drawing ---- */

static void key_rect(int k, Rect *r)
{
    const struct key *kk = &keys[k];
    r->left = (int16_t)(LEFT + kk->col * (KW + GAP));
    r->top = (int16_t)(TOP + kk->row * (KH + GAP));
    r->right = (int16_t)(r->left + kk->span * KW + (kk->span - 1) * GAP);
    r->bottom = (int16_t)(r->top + KH);
}

static void display_rect(Rect *r)
{
    r->left = LEFT, r->top = 12, r->right = LEFT + 4 * KW + 3 * GAP, r->bottom = 54;
}

static void draw_display(void)
{
    Rect r;
    display_rect(&r);
    RGBForeColor(&edge);
    FrameRoundRect(&r, 8, 8);
    InsetRect(&r, 1, 1);
    RGBForeColor(&lcd);
    PaintRoundRect(&r, 6, 6);
    char s[24];
    if (error)
        str_copy(s, "Error");
    else if (entering)
        str_copy(s, entry[0] ? entry : "0");
    else
        format(shown, s);
    RGBForeColor(&lcd_ink);
    TextFont(3);
    TextSize(24);
    TextFace(0);
    int16_t w = TextWidth(s, 0, (int16_t)strlen(s));
    MoveTo((int16_t)(r.right - 8 - w), (int16_t)(r.bottom - 10));
    DrawText(s, 0, (int16_t)strlen(s));
    if (op && !error) {                         /* the operation waiting for its second number */
        TextSize(10);
        char o[2] = { op == '*' ? 'x' : op, 0 };
        MoveTo((int16_t)(r.left + 6), (int16_t)(r.top + 13));
        DrawText(o, 0, 1);
    }
}

/* The operators and the sign key are drawn, not typed: the same strokes
 * whatever the font holds */
static void draw_symbol(char c, int cx, int cy)
{
    PenSize(2, 2);
    switch (c) {
    case '+':
        MoveTo((int16_t)(cx - 6), (int16_t)(cy - 1)); LineTo((int16_t)(cx + 5), (int16_t)(cy - 1));
        MoveTo((int16_t)(cx - 1), (int16_t)(cy - 6)); LineTo((int16_t)(cx - 1), (int16_t)(cy + 5));
        break;
    case '-':
        MoveTo((int16_t)(cx - 6), (int16_t)(cy - 1)); LineTo((int16_t)(cx + 5), (int16_t)(cy - 1));
        break;
    case '*':
        MoveTo((int16_t)(cx - 5), (int16_t)(cy - 5)); LineTo((int16_t)(cx + 4), (int16_t)(cy + 4));
        MoveTo((int16_t)(cx + 4), (int16_t)(cy - 5)); LineTo((int16_t)(cx - 5), (int16_t)(cy + 4));
        break;
    case '/': {
        MoveTo((int16_t)(cx - 6), (int16_t)(cy - 1)); LineTo((int16_t)(cx + 5), (int16_t)(cy - 1));
        Rect d = { (int16_t)(cy - 7), (int16_t)(cx - 2), (int16_t)(cy - 4), (int16_t)(cx + 1) };
        PaintOval(&d);
        OffsetRect(&d, 0, 9);
        PaintOval(&d);
        break;
    }
    case 'n':                                   /* plus over minus */
        MoveTo((int16_t)(cx - 5), (int16_t)(cy - 4)); LineTo((int16_t)(cx + 4), (int16_t)(cy - 4));
        MoveTo((int16_t)(cx - 1), (int16_t)(cy - 8)); LineTo((int16_t)(cx - 1), (int16_t)(cy));
        MoveTo((int16_t)(cx - 5), (int16_t)(cy + 4)); LineTo((int16_t)(cx + 4), (int16_t)(cy + 4));
        break;
    }
    PenSize(1, 1);
}

static void draw_key(int k, bool down)
{
    const struct key *kk = &keys[k];
    Rect r;
    key_rect(k, &r);
    const RGBColor *face = kk->kind == K_DIGIT || kk->kind == K_POINT ? &digit_face
                           : kk->kind == K_OP                         ? &op_face
                           : kk->kind == K_CLEAR                      ? &clear_face
                           : kk->kind == K_EQUALS                     ? &eq_face
                                                                      : &fn_face;
    Rect s = r;
    if (!down) {                                /* a shadow below, as if raised */
        OffsetRect(&s, 0, 2);
        RGBForeColor(&edge);
        PaintRoundRect(&s, 10, 10);
    } else {
        OffsetRect(&r, 0, 2);
    }
    RGBColor f = *face;
    if (down)
        f.red = (uint16_t)(f.red * 13 / 16), f.green = (uint16_t)(f.green * 13 / 16),
        f.blue = (uint16_t)(f.blue * 13 / 16);
    RGBForeColor(&f);
    PaintRoundRect(&r, 10, 10);
    RGBForeColor(&edge);
    FrameRoundRect(&r, 10, 10);
    RGBForeColor(&ink);
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    if (kk->kind == K_OP || kk->kind == K_SIGN) {
        draw_symbol(kk->ch, cx, cy);
        return;
    }
    char t[2] = { kk->kind == K_CLEAR ? 'C' : kk->ch, 0 };
    TextFont(3);
    TextSize(14);
    TextFace(1);
    da_centre(t, cx, cy + 5);
    TextFace(0);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    RGBForeColor(&body);
    PaintRect(&r);
    draw_display();
    for (int k = 0; k < NKEYS; k++)
        draw_key(k, false);
}

static void redisplay(void)
{
    SetPort(win);
    Rect r;
    display_rect(&r);
    RGBForeColor(&body);
    PaintRect(&r);
    draw_display();
}

/* ---- the keys' work ---- */

static int frac_digits(const char *e)
{
    int n = 0;
    bool after = false;
    for (; *e; e++)
        if (*e == '.')
            after = true;
        else if (after)
            n++;
    return n;
}

static int64_t current(void) { return entering ? parse(entry) : shown; }

static void press(char c)
{
    if (error && c != 'c')
        return;
    switch (c) {
    case 'c':
        acc = shown = 0;
        op = 0;
        entering = error = false;
        entry[0] = 0;
        break;
    case '.':
    case '0': case '1': case '2': case '3': case '4':
    case '5': case '6': case '7': case '8': case '9': {
        if (!entering) {
            entry[0] = 0;
            entering = true;
        }
        int n = (int)strlen(entry), digits = 0;
        bool point = false;
        for (int i = 0; i < n; i++)
            if (entry[i] == '.')
                point = true;
            else if (entry[i] != '-')
                digits++;
        if (c == '.') {
            if (point)
                return;
            if (!digits)
                entry[n++] = '0';
        } else if (digits >= DIGITS || (point && frac_digits(entry) >= 8)) {
            SysBeep(1);
            return;
        } else if (c == '0' && n == 1 && entry[0] == '0') {
            return;                             /* one leading zero is enough */
        } else if (n == 1 && entry[0] == '0') {
            n = 0;
        } else if (n == 2 && entry[0] == '-' && entry[1] == '0') {
            n = 1;
        }
        entry[n++] = c;
        entry[n] = 0;
        break;
    }
    case 8:                                     /* Delete: the last digit typed */
        if (entering) {
            int n = (int)strlen(entry);
            if (n)
                entry[n - 1] = 0;
            if (!strcmp(entry, "-"))
                entry[0] = 0;
        }
        break;
    case 'n':
        if (entering) {
            int n = (int)strlen(entry);
            if (entry[0] == '-')
                memmove(entry, entry + 1, (size_t)n);
            else if (n && n < DIGITS + 1) {
                memmove(entry + 1, entry, (size_t)n + 1);
                entry[0] = '-';
            }
        } else {
            shown = -shown;
        }
        break;
    case '%': {                                 /* a percentage of the first number, for + and - */
        int64_t x = current(), v;
        bool ok = op == '+' || op == '-' ? muldiv(acc, x, 100 * SCALE, &v) : muldiv(x, 1, 100, &v);
        if (!ok)
            error = true;
        shown = v;
        entering = false;
        break;
    }
    case '+': case '-': case '*': case '/': {
        int64_t x = current();
        if (op && entering) {
            if (!apply(acc, op, x, &acc))
                error = true;
            shown = acc;
        } else {
            acc = x;
        }
        op = c;
        entering = false;
        break;
    }
    case '=': {
        if (op) {
            int64_t x = current();
            if (!apply(acc, op, x, &shown))
                error = true;
            acc = shown;
            op = 0;
        } else {
            shown = current();
        }
        entering = false;
        break;
    }
    default:
        return;
    }
    redisplay();
}

static int key_of_char(char c)
{
    for (int k = 0; k < NKEYS; k++)
        if (keys[k].ch == c)
            return k;
    return -1;
}

/* A typed key shows on the keypad too, for a moment */
static void flash(int k)
{
    SetPort(win);
    draw_key(k, true);
    uint32_t t = TickCount();
    while (TickCount() - t < 5)
        ;
    Rect r;
    key_rect(k, &r);
    r.bottom += 2;
    RGBForeColor(&body);
    PaintRect(&r);
    draw_key(k, false);
}

static void track(Point p)
{
    int k;
    Rect r;
    for (k = 0; k < NKEYS; k++) {
        key_rect(k, &r);
        r.bottom += 2;
        if (PtInRect(p, &r))
            break;
    }
    if (k == NKEYS)
        return;
    bool in = true, was = false;
    while (true) {
        if (in != was) {
            RGBForeColor(&body);
            PaintRect(&r);
            draw_key(k, in);
            was = in;
        }
        if (!StillDown())
            break;
        Point m;
        GetMouse(&m);
        in = PtInRect(m, &r);
    }
    if (was) {
        RGBForeColor(&body);
        PaintRect(&r);
        draw_key(k, false);
    }
    if (in)
        press(keys[k].ch);
}

/* ---- the clipboard ---- */

static void copy(void)
{
    char s[24];
    if (error)
        return;
    if (entering)
        str_copy(s, entry[0] ? entry : "0");
    else
        format(shown, s);
    int32_t n = (int32_t)strlen(s);
    Ptr p = NewPtr(n);
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}

static void paste(void)
{
    Handle h = NewHandle(0);
    if (!h)
        return;
    uint32_t off;
    int32_t n = GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off);
    if (n > 0) {
        const char *s = (const char *)G(deref(h));
        press('c');
        bool any = false;
        for (int32_t i = 0; i < n && i < 40; i++) {
            char c = s[i];
            if (c == '-' && !any) {
                press('0');
                press('n');
            } else if ((c >= '0' && c <= '9') || c == '.') {
                press(c);
                any = true;
            } else if (c != ',' && c != ' ' && any) {
                break;
            }
        }
    }
    DisposeHandle(h);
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
        if (i == I_COPY)
            copy();
        else if (i == I_PASTE)
            paste();
        else if (i == I_CLEAR)
            press('c');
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
    RGBBackColor(&body);
    ShowWindow(win);
    SelectWindow(win);
    while (!quit) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 30, 0))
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
                if (w != FrontWindow()) {
                    SelectWindow(w);
                } else {
                    Point p = e.where;
                    SetPort(win);
                    GlobalToLocal(&p);
                    track(p);
                }
                break;
            }
            break;
        case keyDown:
        case autoKey: {
            char c = (char)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_command(MenuKey((int16_t)c));
                break;
            }
            if (c == '\r' || c == 3)
                c = '=';
            else if (c == 0x1b || c == 'C')
                c = 'c';
            else if (c == 'x' || c == 'X')
                c = '*';
            else if (c == 'N')
                c = 'n';
            int k = key_of_char(c);
            if (k >= 0 && e.what == keyDown)
                flash(k);
            press(c);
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
