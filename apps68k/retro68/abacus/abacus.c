/*
 * Abacus - a small PowerPC application, original, written for Ninefold
 * to try its Code Fragment Manager with a real compiler: Retro68 and its
 * open Multiversal Interfaces. PowerPC only.
 *
 * The window shows five lines, each worked out a different way:
 *   1. calls into AbacusLib, a shared library of its own that it imports,
 *      so the Code Fragment Manager loads it when Abacus starts;
 *   2. sqrt and sin, imported from MathLib;
 *   3. a call into AbacusLib that uses MathLib itself (pow);
 *   4. AbacusLib again, found by name at run time: GetSharedLibrary,
 *      CountSymbols and FindSymbol. It is the same copy, so its count of
 *      calls includes the ones above, and its name is the one its init
 *      routine was given;
 *   5. GetSharedLibrary asked for a library that isn't there.
 * Again (or Return) works them out afresh; File > Quit or Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <ToolUtils.h>
#include <math.h>
#include <string.h>

#include "abacuslib.h"

#define P(s) ((ConstStr255Param)(s))

/* The Multiversal Interfaces declare the Code Fragment Manager in
 * Multiverse.h, with its older names (ConnectionID, SymClass, kPowerPCArch,
 * kReferenceCFrag) and no symbol classes: a transition vector is class 2. */
enum { kTVectorSymbol = 2 };

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kStatic = 2, kMath = 3, kChain = 4, kDynamic = 5, kMissing = 6 };

static DialogPtr dlg;
static Boolean quitting;

/* ---- text ---- */
static void cat(char *s, const char *t)
{
    size_t n = strlen(s), m = strlen(t);
    if (n + m > 250)
        m = 250 - n;
    memcpy(s + n, t, m);
    s[n + m] = 0;
}

static void num(char *s, long v)
{
    char t[16];
    int n = 0;
    unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
    do {
        t[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    if (v < 0)
        t[n++] = '-';
    char r[16];
    for (int i = 0; i < n; i++)
        r[i] = t[n - 1 - i];
    r[n] = 0;
    cat(s, r);
}

/* v in fixed point with places decimals (0 <= v < 2^31 / 10^places) */
static void fixed(char *s, double v, int places)
{
    long scale = 1;
    for (int i = 0; i < places; i++)
        scale *= 10;
    long n = (long)(v * (double)scale + 0.5);
    num(s, n / scale);
    if (places) {
        char f[12];
        long frac = n % scale;
        for (int i = places - 1; i >= 0; i--, frac /= 10)
            f[i] = (char)('0' + frac % 10);
        f[places] = 0;
        cat(s, ".");
        cat(s, f);
    }
}

static void set_line(short item, const char *c)
{
    short type;
    Handle h;
    Rect box;
    Str255 p;
    size_t n = strlen(c);
    p[0] = (unsigned char)n;
    memcpy(p + 1, c, n);
    GetDialogItem(dlg, item, &type, &h, &box);
    SetDialogItemText(h, p);
}

/* ---- the sums ---- */
typedef long (*LongFn)(void);

/* volatile, so that the compiler can't work sqrt(2) and sin out itself */
static volatile double two = 2.0, thirty_degrees = 3.14159265358979323846 / 6.0;

static void calculate(void)
{
    char s[256];

    s[0] = 0;
    cat(s, "AbacusLib: gcd(1071, 462) = ");
    num(s, abacus_gcd(1071, 462));
    cat(s, ", 12! = ");
    num(s, (long)abacus_factorial(12));
    set_line(kStatic, s);

    s[0] = 0;
    cat(s, "MathLib: sqrt(2) = ");
    fixed(s, sqrt(two), 6);
    cat(s, ", sin(30\xA1) = ");
    fixed(s, sin(thirty_degrees), 6);
    set_line(kMath, s);

    s[0] = 0;
    cat(s, "1000 saved at 5% for 10 years: ");
    fixed(s, abacus_grow(1000.0, 0.05, 10), 2);
    set_line(kChain, s);

    ConnectionID conn = 0;
    Ptr main_addr = 0, sym = 0;
    Str255 err;
    SymClass cls;
    long count = 0;
    OSErr e = GetSharedLibrary(P("\pAbacusLib"), kPowerPCArch, kReferenceCFrag, &conn, &main_addr, err);
    s[0] = 0;
    if (e) {
        cat(s, "GetSharedLibrary(AbacusLib) failed: ");
        num(s, e);
    } else {
        cat(s, "Found by name: ");
        cat(s, abacus_name());          /* as its init routine was told */
        cat(s, " ");
        if (FindSymbol(conn, P("\pabacus_version"), &sym, &cls) == noErr && cls == kTVectorSymbol) {
            long v = ((LongFn)sym)();
            num(s, v >> 8);
            cat(s, ".");
            num(s, v & 0xff);
        } else {
            cat(s, "(no version)");
        }
        CountSymbols(conn, &count);
        cat(s, ", ");
        num(s, count);
        cat(s, " symbols, ");
        if (FindSymbol(conn, P("\pabacus_calls"), &sym, &cls) == noErr)
            num(s, ((LongFn)sym)());
        else
            cat(s, "?");
        cat(s, " calls");
        CloseConnection(&conn);
    }
    set_line(kDynamic, s);

    e = GetSharedLibrary(P("\pNoSuchLib"), kPowerPCArch, kReferenceCFrag, &conn, &main_addr, err);
    s[0] = 0;
    cat(s, "Asked for NoSuchLib: error ");
    num(s, e);
    set_line(kMissing, s);
}

/* ---- events ---- */
static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kStatic, "Abacus: shared libraries on Ninefold, built with Retro68.");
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
    AppendMenu(apple, P("\pAbout Abacus"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    calculate();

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
            if (ch == '\r' || ch == 3) {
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
            if (DialogSelect(&e, &which, &item) && which == dlg && item == kAgain)
                calculate();
        } else if (e.what == updateEvt) {
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    DisposeDialog(dlg);
    return 0;
}
