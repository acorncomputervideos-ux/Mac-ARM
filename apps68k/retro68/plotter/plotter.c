/*
 * Plotter - a small classic Mac application, original, written for
 * Ninefold to try its 68881/68882 coprocessor with a real compiler:
 * Retro68 and its open Multiversal Interfaces, built with -m68020 -m68881,
 * so every floating-point operation below is a coprocessor instruction.
 *
 * A window shows a few values worked out by the coprocessor (a square
 * root, pi from its constant ROM, a sine and a cosine, e), and a
 * Mandelbrot set plotted in 80-bit extended arithmetic, with how many of
 * the plot's points are in it. File > Quit or Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <ToolUtils.h>

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kSqrt = 1, kPi = 2, kTrig = 3, kE = 4, kCount = 5, kPlot = 6 };
enum { W = 96, H = 64, MAXIT = 64 };

static DialogPtr dlg;
static Boolean quitting;
static unsigned char inside[H][W];

/* ---- the coprocessor's own instructions ---- */
static long double fpu_pi(void) { long double r; __asm__("fmovecr.x #0,%0" : "=f"(r)); return r; }
static long double fpu_sin(long double x) { long double r; __asm__("fsin.x %1,%0" : "=f"(r) : "f"(x)); return r; }
static long double fpu_cos(long double x) { long double r; __asm__("fcos.x %1,%0" : "=f"(r) : "f"(x)); return r; }
static long double fpu_etox(long double x) { long double r; __asm__("fetox.x %1,%0" : "=f"(r) : "f"(x)); return r; }
static long double fpu_sqrt(long double x) { long double r; __asm__("fsqrt.x %1,%0" : "=f"(r) : "f"(x)); return r; }

/* ---- text ---- */
static void pcat(Str255 s, const char *c)
{
    while (*c && s[0] < 255)
        s[++s[0]] = (unsigned char)*c++;
}

/* x with twelve digits after the point */
static void pcat_num(Str255 s, long double x)
{
    char buf[40];
    int n = 0;
    if (x < 0) {
        buf[n++] = '-';
        x = -x;
    }
    x += 0.5e-12L;                              /* rounded, not cut */
    long ip = (long)x;
    long double frac = x - (long double)ip;
    char digits[12];
    int k = 0;
    do {
        digits[k++] = (char)('0' + ip % 10);
        ip /= 10;
    } while (ip && k < 11);
    while (k)
        buf[n++] = digits[--k];
    buf[n++] = '.';
    for (int i = 0; i < 12; i++) {
        frac *= 10;
        int d = (int)frac;
        buf[n++] = (char)('0' + d);
        frac -= d;
    }
    buf[n] = 0;
    pcat(s, buf);
}

static void pcat_int(Str255 s, long v)
{
    char d[12];
    int k = 0;
    do {
        d[k++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    char buf[13];
    int n = 0;
    while (k)
        buf[n++] = d[--k];
    buf[n] = 0;
    pcat(s, buf);
}

static Handle item_handle(short item, Rect *box)
{
    short type;
    Handle h;
    Rect r;
    GetDialogItem(dlg, item, &type, &h, box ? box : &r);
    return h;
}

static void set_line(short item, const char *label, int fmt, long double x)
{
    Str255 s = { 0 };
    pcat(s, label);
    if (fmt == 1)
        pcat_num(s, x);
    else if (fmt == 2)
        pcat_int(s, (long)x);
    SetDialogItemText(item_handle(item, NULL), s);
}

/* ---- the plot: c = cx + i cy over [-2.2, 0.8] x [-1, 1] ----
 * In extended precision, or in PLOTTER_REAL: the test build for the
 * 68040 (-m68040 -DPLOTTER_REAL=double) works in double, which the
 * compiler does with the 68040's FDADD, FDSUB and FDMUL. */
#ifndef PLOTTER_REAL
#define PLOTTER_REAL long double
#endif
typedef PLOTTER_REAL real;

static long plot(void)
{
    long count = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            real cx = (real)-2.2L + x * ((real)3.0L / W), cy = (real)1.0L - y * ((real)2.0L / H);
            real zx = 0, zy = 0;
            int i = 0;
            while (i < MAXIT && zx * zx + zy * zy <= 4) {
                real t = zx * zx - zy * zy + cx;
                zy = 2 * zx * zy + cy;
                zx = t;
                i++;
            }
            inside[y][x] = i == MAXIT;
            count += i == MAXIT;
        }
    return count;
}

static void draw_plot(void)
{
    Rect box;
    item_handle(kPlot, &box);
    EraseRect(&box);
    FrameRect(&box);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (inside[y][x]) {
                Rect r = { (short)(box.top + 2 * y), (short)(box.left + 2 * x),
                           (short)(box.top + 2 * y + 2), (short)(box.left + 2 * x + 2) };
                PaintRect(&r);
            }
}

static void work_out(void)
{
    set_line(kSqrt, "Square root of 2: ", 1, fpu_sqrt(2));
    set_line(kPi, "Pi, from the constant ROM: ", 1, fpu_pi());
    set_line(kTrig, "sin 1 + cos 1: ", 1, fpu_sin(1) + fpu_cos(1));
    set_line(kE, "e: ", 1, fpu_etox(1));
    set_line(kCount, "Points in the Mandelbrot set: ", 2, (long double)plot());
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kFileMenu && item == kQuitItem)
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
    AppendMenu(apple, P("\pAbout Plotter"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    work_out();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        if (e.what == keyDown && (e.modifiers & cmdKey)) {
            do_menu(MenuKey((char)(e.message & charCodeMask)));
            continue;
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
        if (e.what == updateEvt && (WindowPtr)e.message == dlg) {
            BeginUpdate(dlg);
            DrawDialog(dlg);
            draw_plot();
            EndUpdate(dlg);
        } else if (IsDialogEvent(&e)) {
            DialogSelect(&e, &which, &item);
        } else if (e.what == updateEvt) {       /* not ours to draw: clear it all the same */
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    DisposeDialog(dlg);
    return 0;
}
