/*
 * Herald: the Notification Manager on the 68k (original). It checks the
 * errors NMInstall and NMRemove give, then posts a request with a mark in
 * the Application menu, a small icon, the alert sound and a line of text,
 * and waits for its response routine (on Ninefold, after the alert it
 * shows is dismissed); it takes the request out, and posts another whose
 * response is -1, which the Notification Manager takes out itself.
 * Return or Again runs it again; Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <OSUtils.h>
#include <Memory.h>
#include <string.h>
#include <stdio.h>

#define P(s) ((ConstStr255Param)(s))
#define nmType 8                /* Inside Macintosh: Processes, chapter 5 */
#define nmTypErr (-299)

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kResult = 2 };

static DialogPtr dlg;
static Boolean quitting;

static NMRec req, req2;
static volatile long responses;
static volatile Boolean resp_ok;

/* The response routine gets the request */
static pascal void respond(NMRecPtr r)
{
    resp_ok = r == &req && r->nmRefCon == 42;
    responses++;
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

static void wait_ticks(long n)
{
    long start = TickCount();
    while (TickCount() - start < n) {
        EventRecord e;
        WaitNextEvent(0, &e, 1, NULL);
    }
}

static void run(void)
{
    char s[256];
    static Handle icon;
    NMRec bad;
    memset(&bad, 0, sizeof bad);
    OSErr type_err = NMInstall(&bad);           /* qType not nmType: nmTypErr */
    memset(&req, 0, sizeof req);
    req.qType = nmType;
    OSErr remove_err = NMRemove(&req);          /* not installed: qErr */

    if (!icon) {                                /* a small icon: a diamond */
        icon = NewHandleClear(32);
        for (int y = 0; y < 16; y++) {
            int w = y < 8 ? y : 15 - y;
            unsigned short row = (unsigned short)(((1u << (9 + w)) - 1) & ~((1u << (7 - w)) - 1));
            (*icon)[y * 2] = (char)(row >> 8);
            (*icon)[y * 2 + 1] = (char)row;
        }
    }
    responses = 0;
    resp_ok = false;
    req.nmMark = 1;
    req.nmIcon = icon;
    req.nmSound = (Handle)-1;
    req.nmStr = (StringPtr)"\pHerald has something to tell you.";
    req.nmResp = (ProcPtr)respond;
    req.nmRefCon = 42;
    OSErr install_err = NMInstall(&req);
    long start = TickCount();
    while (!responses && TickCount() - start < 3600) {   /* until the alert is dismissed */
        EventRecord e;
        WaitNextEvent(0, &e, 1, NULL);
    }
    wait_ticks(10);                             /* only once */
    long got = responses;
    OSErr removed = NMRemove(&req), again = NMRemove(&req);

    memset(&req2, 0, sizeof req2);
    req2.qType = nmType;
    req2.nmResp = (ProcPtr)-1;                  /* the Notification Manager takes it out */
    OSErr install2 = NMInstall(&req2);
    wait_ticks(10);
    OSErr gone = NMRemove(&req2);

    Boolean ok = type_err == nmTypErr && remove_err == qErr && install_err == noErr && got == 1 && resp_ok &&
                 removed == noErr && again == qErr && install2 == noErr && gone == qErr;
    snprintf(s, sizeof s, "Notification: response %ld time(s)%s; removed %d, again %d; "
             "response -1 took it out (%d); errors %d %d: %s",
             got, resp_ok ? " with the request" : "", removed, again, gone, type_err, remove_err,
             ok ? "all agree" : "MISMATCH");
    set_line(kResult, s);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kResult, "Herald: the Notification Manager on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Herald"));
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
