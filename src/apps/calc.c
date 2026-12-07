/*
 * Calculator (original): a four-function desk calculator.
 *
 * The kernel is built without floating point (-mgeneral-regs-only), so
 * numbers are decimal: a 64-bit mantissa and a power of ten, with 128-bit
 * intermediate products. That also means 0.1 + 0.2 is exactly 0.3.
 * Results show up to 12 significant digits.
 *
 * Keys: digits, . + - * x / = Return Enter, % , Backspace, Escape or C to
 * clear. Edit > Copy copies the display; Paste enters a number.
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/textedit.h"
#include "toolbox/memory.h"
#include "toolbox/dialogs.h"
#include "kprintf.h"
#include "timer.h"

#include "apps/decimal.h"

#define DIGITS DEC_DIGITS

static struct dec acc;                     /* the left operand */
static char entry[DIGITS + 3];             /* what is being typed, or "" */
static struct dec shown;                   /* what the display shows when not typing */
static char op;                            /* pending + - * /, or 0 */
static bool error, fresh = true;

/* ---- The calculator ------------------------------------------------------- */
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

static void press(char k)
{
    if (k == 'C') {
        acc = shown = (struct dec){ 0, 0 };
        entry[0] = 0;
        op = 0;
        error = false;
        fresh = true;
        return;
    }
    if (error)
        return;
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
        apply();
        op = 0;
        fresh = true;
    } else {                                /* + - * / */
        if (entry[0] || !op)
            apply();
        op = k;
        fresh = true;
    }
}

/* ---- Window ------------------------------------------------------------------ */
#define BW 44
#define BH 30
#define GAP 6
#define PAD 10
#define DISP_H 38

static const char keys[5][4] = {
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
    case 'n': return "\xb1";                /* plus-minus (Mac Roman) */
    case '/': return "\xd6";                /* divide */
    case '*': return "x";
    case 'C': return "C";
    default:  s[0] = k; s[1] = 0; return s;
    }
}

static Rect key_rect(int row, int col)
{
    int l = PAD + col * (BW + GAP), t = PAD + DISP_H + PAD + row * (BH + GAP);
    int w = (row == 4 && col == 0) ? 2 * BW + GAP : BW;
    return app_rect(l, t, l + w, t + BH);
}

static bool find_key(Point p, int *row, int *col)
{
    for (int r = 0; r < 5; r++)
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
    bool opk = k == '/' || k == '*' || k == '-' || k == '+' || k == '=';
    app_rgb(down ? 0x777777 : k == 'C' ? 0xe6b8a8 : opk ? 0xb8c6e6 : 0xe4e4e4);
    PaintRoundRect(&b, 8, 8);
    app_rgb(0x333333);
    FrameRoundRect(&b, 8, 8);
    app_rgb(down ? 0xffffff : 0x000000);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    app_text_centered(&b, b.top + 19, label(k));
    TextFace(normal);
    app_rgb(0x000000);
}

static void draw_display(void)
{
    Rect d = app_rect(PAD, PAD, PAD + 4 * BW + 3 * GAP, PAD + DISP_H);
    app_rgb(0xe8f0dc);
    PaintRect(&d);
    app_rgb(0x000000);
    FrameRect(&d);
    char s[40];
    if (error)
        ksnprintf(s, sizeof s, "Error");
    else if (entry[0])
        ksnprintf(s, sizeof s, "%s", entry);
    else
        dec_format(shown, s, sizeof s);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    app_text(d.right - 8 - app_text_width(s), d.top + 25, s);
    TextFace(normal);
    if (op) {
        TextSize(9);
        app_rgb(0x666666);
        app_text(d.left + 6, d.top + 14, label(op));
        app_rgb(0x000000);
    }
}

static void calc_draw(WindowPtr w)
{
    Rect r;
    GetPortRect(&r);
    app_rgb(0xdddddd);
    PaintRect(&r);
    app_rgb(0x000000);
    draw_display();
    for (int row = 0; row < 5; row++)
        for (int c = 0; c < 4; c++)
            draw_key(row, c, false);
}

static void redraw_display(void)
{
    draw_display();
}

static void calc_click(WindowPtr w, Point p, const EventRecord *e)
{
    int r, c;
    if (!find_key(p, &r, &c))
        return;
    bool in = true;
    draw_key(r, c, true);
    while (StillDown()) {                    /* track like a button */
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
        redraw_display();
    }
}

static bool calc_key(WindowPtr w, const EventRecord *e)
{
    char k = (char)(e->message & charCodeMask);
    switch (k) {
    case 'x': case 'X': k = '*'; break;
    case '\r': case 0x03: k = '='; break;
    case 0x1b: case 'c': case 'C': k = 'C'; break;
    case 0x08: case 0x7f: k = '\b'; break;
    default: break;
    }
    if (!((k >= '0' && k <= '9') || k == '.' || k == '+' || k == '-' || k == '*' || k == '/' ||
          k == '=' || k == '%' || k == 'C' || k == '\b'))
        return false;
    for (int r = 0; r < 5; r++)                 /* flash the key */
        for (int c = 0; c < 4; c++)
            if (keys[r][c] == k) {
                draw_key(r, c, true);
                delay_us(60000);
                draw_key(r, c, false);
            }
    press(k);
    redraw_display();
    return true;
}

static bool calc_can_edit(WindowPtr w, int cmd)
{
    return cmd == EDIT_COPY || cmd == EDIT_PASTE || cmd == EDIT_CLEAR;
}

static void calc_edit(WindowPtr w, int cmd)
{
    char s[40];
    if (cmd == EDIT_COPY) {
        if (error)
            return;
        if (entry[0])
            ksnprintf(s, sizeof s, "%s", entry);
        else
            dec_format(shown, s, sizeof s);
        te_set_scrap(s, (int32_t)strlen(s));
    } else if (cmd == EDIT_CLEAR) {
        press('C');
    } else if (cmd == EDIT_PASTE) {
        Handle h = TEScrapHandle();
        if (!h)
            return;
        int n = (int)GetHandleSize(h);
        const char *t = G(rd32(h));
        fresh = true;
        for (int i = 0; i < n && i < 40; i++)
            if ((t[i] >= '0' && t[i] <= '9') || t[i] == '.')
                press(t[i]);
    }
    redraw_display();
}

const struct app app_calculator = {
    .name = "Calculator", .width = 2 * PAD + 4 * BW + 3 * GAP,
    .left = 700, .top = 60,
    .height = PAD + DISP_H + PAD + 5 * BH + 4 * GAP + PAD,
    .draw = calc_draw, .click = calc_click, .key = calc_key,
    .edit = calc_edit, .can_edit = calc_can_edit,
};
