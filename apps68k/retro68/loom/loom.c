/*
 * Loom: the Thread Manager on the 68k (original). It runs Tally's thread
 * checks (../tally/threads.c): two threads taking turns with the
 * application's own and keeping their registers across yields, a
 * suspended one woken that disposes of itself, a thread pool,
 * terminators, a switcher, stack space and a callback on a thread's own
 * stack. The calls come from Ninefold's glue (sdk68k/threadsglue68k.c).
 * Return or Again runs them again; Command-Q quits.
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

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kThreads = 2 };

void tally_threads(char *s);

static DialogPtr dlg;
static Boolean quitting;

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
    tally_threads(s);
    set_line(kThreads, s);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kThreads, "Loom: the Thread Manager on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Loom"));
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
