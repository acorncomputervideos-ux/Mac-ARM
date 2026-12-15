/*
 * Metronome: the Time Manager and vertical retrace (VBL) tasks on the
 * 68k (original). It starts a task that runs every 10 ms and primes
 * itself again (an InsXTime task, so its rate doesn't drift), a one-shot
 * task with no routine, a long one it takes out early, and a VBL task
 * that runs every tick; it waits a second and a half, then checks what
 * it saw against the clock. Return or Again runs it again; Command-Q
 * quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Timer.h>
#include <OSUtils.h>
#include <string.h>
#include <stdio.h>

#define P(s) ((ConstStr255Param)(s))
#define TASK_ACTIVE 0x8000      /* qType's high bit while a task waits */
#define BEATS 100

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kResult = 2 };

static DialogPtr dlg;
static Boolean quitting;

static TMTask beat, once, longer;
static VBLTask vbl;
static volatile long beats, vbls, beat_done_tick;
static volatile Boolean beat_task_ok, vbl_task_ok;

/* Time Manager tasks get their task in A1 */
static pascal void beat_proc(void)
{
    TMTask *t;
    asm volatile("move.l %%a1, %0" : "=g"(t));
    beat_task_ok = t == &beat;
    if (++beats < BEATS)
        PrimeTime((QElemPtr)t, -10000);         /* 10 ms, in microseconds */
    else
        beat_done_tick = TickCount();
}

/* VBL tasks get theirs in A0, and run again only if they set vblCount */
static pascal void vbl_proc(void)
{
    VBLTask *t;
    asm volatile("move.l %%a0, %0" : "=g"(t));
    vbl_task_ok = t == &vbl;
    vbls++;
    t->vblCount = 1;
}

static void set_line(short item, const char *c)
{
    short type;
    Handle h;
    Rect box;
    Str255 p;
    size_t n = strlen(c);
    if (n > 255)
        n = 255;
    p[0] = (unsigned char)n;
    memcpy(p + 1, c, n);
    GetDialogItem(dlg, item, &type, &h, &box);
    SetDialogItemText(h, p);
}

static void run(void)
{
    char s[256];
    VBLTask bad;
    memset(&bad, 0, sizeof bad);
    bad.qType = 0;
    OSErr type_err = VInstall(&bad);            /* not vType: vTypErr */
    OSErr remove_err = VRemove(&vbl);           /* not installed: qErr */

    beats = vbls = 0;
    beat_done_tick = 0;
    memset(&beat, 0, sizeof beat);
    beat.tmAddr = (ProcPtr)beat_proc;
    InsXTime((QElemPtr)&beat);
    memset(&once, 0, sizeof once);
    InsTime((QElemPtr)&once);
    memset(&longer, 0, sizeof longer);
    InsTime((QElemPtr)&longer);
    memset(&vbl, 0, sizeof vbl);
    vbl.qType = vType;
    vbl.vblAddr = (ProcPtr)vbl_proc;
    vbl.vblCount = 1;

    long start = TickCount();
    OSErr vbl_err = VInstall(&vbl);
    PrimeTime((QElemPtr)&beat, -10000);
    PrimeTime((QElemPtr)&once, 50);
    PrimeTime((QElemPtr)&longer, 5000);
    Boolean once_waiting = (once.qType & TASK_ACTIVE) != 0;
    while (TickCount() - start < 90) {          /* a second and a half */
        EventRecord e;
        WaitNextEvent(0, &e, 1, NULL);
    }
    VRemove(&vbl);
    long ticks = TickCount() - start, seen = vbls;
    Boolean once_done = once_waiting && !(once.qType & TASK_ACTIVE);
    RmvTime((QElemPtr)&longer);
    long left = longer.tmCount;                 /* milliseconds left of 5000 */
    RmvTime((QElemPtr)&once);
    RmvTime((QElemPtr)&beat);
    long beat_ticks = beat_done_tick - start;

    Boolean ok = type_err == vTypErr && remove_err == qErr && vbl_err == noErr &&
                 beats == BEATS && beat_ticks >= 57 && beat_ticks <= 63 && beat_task_ok &&
                 seen >= ticks - 4 && seen <= ticks + 1 && vbl_task_ok &&
                 once_done && left > 3400 && left <= 3600 + 100;
    snprintf(s, sizeof s, "Time: %ld beats of 10 ms in %ld ticks; %ld VBLs in %ld ticks; one-shot %s; "
             "%ld ms left; errors %d %d: %s",
             (long)beats, beat_ticks, seen, ticks, once_done ? "done" : "not done", left, type_err, remove_err,
             ok ? "all agree" : "MISMATCH");
    set_line(kResult, s);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kResult, "Metronome: the Time Manager on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Metronome"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    run();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 10, NULL))
            continue;
        if (e.what == keyDown) {
            char ch = (char)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_menu(MenuKey(ch));
                continue;
            }
            if (ch == '\r' || ch == 3) {
                run();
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
                run();
        } else if (e.what == updateEvt) {
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    DisposeDialog(dlg);
    return 0;
}
