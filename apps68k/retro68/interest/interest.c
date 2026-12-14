/*
 * Interest - a small classic Mac application, original, written for
 * Ninefold to try its SANE (the Standard Apple Numerics Environment)
 * with a real compiler: Retro68 and its open Multiversal Interfaces, and
 * the few package calls in saneglue.h.
 *
 * A window asks for a loan's amount, its yearly rate and its length in
 * years, and works out the monthly payment, what is paid in all, the
 * interest, and what the same amount would grow to, saved at that rate
 * for as long. Every step is SANE's 80-bit arithmetic: the text goes to
 * decimal records (Pack7), to extended (FP68K), through the annuity and
 * compound functions (Elems68K), and back to text in the fixed style.
 * Click Calculate or press Return; File > Quit or Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <ToolUtils.h>
#include <string.h>

#include "saneglue.h"

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum {
    kCalculate = 1, kAmount = 3, kRate = 5, kYears = 7,
    kPayment = 8, kTotal = 9, kInterest = 10, kGrows = 11,
};

static DialogPtr dlg;
static Boolean quitting;

/* ---- Pascal strings ---- */
static void pcat(Str255 s, const char *c)
{
    size_t n = strlen(c);
    if (n > 255u - s[0])
        n = 255u - s[0];
    memcpy(s + 1 + s[0], c, n);
    s[0] = (unsigned char)(s[0] + n);
}

static void pcatp(Str255 s, ConstStr255Param p)
{
    if (p[0] > 255u - s[0])
        return;
    memcpy(s + 1 + s[0], p + 1, p[0]);
    s[0] = (unsigned char)(s[0] + p[0]);
}

static Handle item_handle(short item)
{
    short type;
    Handle h;
    Rect box;
    GetDialogItem(dlg, item, &type, &h, &box);
    return h;
}

static void set_line(short item, const char *label, ConstStr255Param value)
{
    Str255 s = { 0 };
    pcat(s, label);
    if (value)
        pcatp(s, value);
    SetDialogItemText(item_handle(item), s);
}

/* ---- numbers ---- */
/* An edit field's text as an extended number: false unless all of it was one. */
static Boolean field(short item, SaneExt *x)
{
    Str255 s;
    GetDialogItemText(item_handle(item), s);
    while (s[0] && s[s[0]] == ' ')
        s[0]--;                                 /* trailing spaces are fine */
    short index = 1;
    SaneDecimal d;
    Boolean valid;
    sane_pstr2dec(s, &index, &d, &valid);
    if (!s[0] || index <= s[0] || d.sig[1] == 'N')
        return false;
    sane_fp2(&d, x, fpDec2Bin | fmtExt);
    return true;
}

/* x with two digits after the point */
static void money(const SaneExt *x, Str255 out)
{
    SaneDecForm form = { 1, 0, 2 };
    SaneDecimal d;
    sane_fp3(&form, x, &d, fpBin2Dec | fmtExt);
    sane_dec2str(0x01000002L, &d, out);
}

static void calculate(void)
{
    SaneExt amount, rate, years;
    if (!field(kAmount, &amount) || !field(kRate, &rate) || !field(kYears, &years)) {
        set_line(kPayment, "Please type a number in each box.", NULL);
        set_line(kTotal, "", NULL);
        set_line(kInterest, "", NULL);
        set_line(kGrows, "", NULL);
        return;
    }
    /* r: the monthly rate, a fraction; n: the number of months */
    short twelve = 12, twelve_hundred = 1200;
    SaneExt r = rate, n = years;
    sane_fp2(&twelve_hundred, &r, fpDiv | fmtInt);
    sane_fp2(&twelve, &n, fpMul | fmtInt);

    /* payment = amount / annuity(r, n), annuity = (1 - (1 + r)^-n) / r */
    SaneExt ann, pay = amount, total, interest, comp, grows = amount;
    sane_elems3(&n, &r, &ann, elAnnuity);
    sane_fp2(&ann, &pay, fpDiv | fmtExt);
    total = pay;
    sane_fp2(&n, &total, fpMul | fmtExt);
    interest = total;
    sane_fp2(&amount, &interest, fpSub | fmtExt);
    sane_elems3(&n, &r, &comp, elCompound);    /* (1 + r)^n */
    sane_fp2(&comp, &grows, fpMul | fmtExt);

    Str255 v;
    money(&pay, v);
    set_line(kPayment, "Monthly payment: ", v);
    money(&total, v);
    set_line(kTotal, "Paid in all: ", v);
    money(&interest, v);
    set_line(kInterest, "Of which interest: ", v);
    money(&grows, v);
    set_line(kGrows, "Saved instead, it grows to: ", v);
}

/* ---- events ---- */
static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kPayment, "Interest: SANE on Ninefold, built with Retro68.", NULL);
    else if (menu == kFileMenu && item == kQuitItem)
        quitting = true;
    HiliteMenu(0);
}

int main(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();

    MenuHandle apple = NewMenu(kAppleMenu, P("\p\x14"));
    AppendMenu(apple, P("\pAbout Interest"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    calculate();
    SelectDialogItemText(dlg, kAmount, 0, 32767);

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        if (e.what == keyDown) {
            char ch = (char)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_menu(MenuKey(ch));
                continue;
            }
            if (ch == '\r' || ch == 3) {        /* Return or Enter */
                calculate();
                continue;
            }
        }
        if (e.what == mouseDown) {
            short part = FindWindow(e.where, &w);
            if (part == inMenuBar) {
                do_menu(MenuSelect(e.where));
                continue;
            }
            if (part == inDrag) {
                DragWindow(w, e.where, &qd.screenBits.bounds);
                continue;
            }
            if (part == inGoAway) {
                if (TrackGoAway(w, e.where))
                    quitting = true;
                continue;
            }
        }
        if (IsDialogEvent(&e)) {
            if (DialogSelect(&e, &which, &item) && which == dlg && item == kCalculate)
                calculate();
        } else if (e.what == updateEvt) {       /* not ours to draw: clear it all the same */
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    DisposeDialog(dlg);
    return 0;
}
