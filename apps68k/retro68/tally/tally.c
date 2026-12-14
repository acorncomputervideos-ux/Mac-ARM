/*
 * Tally - a small PowerPC application, original, written for Ninefold to
 * try its StdCLib: the C library a program built with Apple's MPW tools
 * imports from the shared library "StdCLib". Tally is built with Retro68
 * but linked against a stand-in StdCLib (stdclib_stub.c), so every C
 * library call it makes is such an import, and Ninefold's own StdCLib
 * (src/ppc/stdclib.c) answers it. PowerPC only.
 *
 * The window shows seven lines:
 *   1. sprintf with %f, %e, %#x and %06d;
 *   2. a file: five lines written with fprintf, read back with fgets and
 *      sscanf, summed, and the total formatted with %g;
 *   3. qsort and bsearch, which call back into Tally's comparison;
 *   4. fopen of a file that isn't there: errno and strerror;
 *   5. today's date: time, localtime and strftime;
 *   6. the low-memory accessors from InterfaceLib (lowmem.c);
 *   7. the Thread Manager, from ThreadsLib (threads.c).
 * Each line also goes to the console (Ninefold's serial log) with printf.
 * Again (or Return) works them out afresh; File > Quit or Command-Q quits.
 * Lines in files end with '\r', the Mac's line end (MPW's '\n').
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <ToolUtils.h>

#include "stdc.h"

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kFormat = 2, kFile = 3, kSort = 4, kErrno = 5, kDate = 6, kLowMem = 8, kThreads = 9 };

void tally_lowmem(char *s, short mbar);
void tally_threads(char *s);

static DialogPtr dlg;
static Boolean quitting;
static int runs;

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
    printf("%s\n", c);
}

static int by_value(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}

/* volatile, so that the compiler can't work them out itself */
static volatile double pi = 3.14159265358979, e_ = 2.718281828459045;

static void calculate(void)
{
    char s[256], line[80];
    runs++;

    sprintf(s, "sprintf: %.5f | %.3e | %#x | %06d", pi, e_, 42, -42);
    set_line(kFormat, s);

    FILE *f = fopen("Tally Notes", "w");
    if (!f) {
        sprintf(s, "File: fopen for writing failed, errno %d", errno);
    } else {
        for (int i = 1; i <= 5; i++)
            fprintf(f, "%d %g\r", i, i * 1.25);
        fclose(f);
        f = fopen("Tally Notes", "r");
        int lines = 0;
        double sum = 0;
        while (f && fgets(line, sizeof line, f)) {
            int n;
            double v;
            if (sscanf(line, "%d %lf", &n, &v) == 2) {
                lines++;
                sum += v;
            }
        }
        long size = 0;
        if (f) {
            fseek(f, 0, 2);
            size = ftell(f);
            fclose(f);
        }
        sprintf(s, "File: %d lines (%ld bytes) read back, sum %g, strtod %g", lines, size, sum,
                strtod("  1.5e3 rest", NULL));
    }
    set_line(kFile, s);

    static const int start[] = { 42, 7, 19, 3, 88, 1 };
    int *v = malloc(sizeof start);
    memcpy(v, start, sizeof start);
    qsort(v, 6, sizeof v[0], by_value);
    int key = 19, *at = bsearch(&key, v, 6, sizeof v[0], by_value);
    sprintf(s, "qsort: %d %d %d %d %d %d; bsearch finds 19 at %d", v[0], v[1], v[2], v[3], v[4], v[5],
            at ? (int)(at - v) : -1);
    free(v);
    set_line(kSort, s);

    errno = 0;
    f = fopen("No Such File", "r");
    sprintf(s, "Missing file: %s, errno %d (%s)", f ? "opened?" : "NULL", errno, strerror(errno));
    set_line(kErrno, s);

    time_t now = time(NULL);
    strcpy(s, "Today: ");
    strftime(s + strlen(s), 100, "%A %d %B %Y", localtime(&now));
    sprintf(s + strlen(s), " (run %d)", runs);
    set_line(kDate, s);

    tally_lowmem(s, GetMBarHeight());
    set_line(kLowMem, s);

    tally_threads(s);
    set_line(kThreads, s);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kFormat, "Tally: the C library (StdCLib) on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Tally"));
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
    remove("Tally Notes");
    return 0;
}
