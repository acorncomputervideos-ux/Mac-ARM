/*
 * Porter: the Drag Manager on the 68k (original). At the start it checks
 * Gestalt and the calls that need no mouse: a drag with a 'TEXT' flavour
 * and a promised one, the errors for a duplicate flavour, an unknown
 * drag, a duplicate handler and a handler that isn't there. Then the
 * crate in its window can be dragged into the Dock window, whose
 * handlers highlight it, note the tracking messages, and take the text
 * and the promised flavour (which Porter's send procedure gives only
 * then). A drop anywhere else isn't accepted. Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Gestalt.h>
#include <Drag.h>
#include <Memory.h>
#include <string.h>
#include <stdio.h>

#define P(s) ((ConstStr255Param)(s))
#define kDragMgrAttr 'drag'     /* gestaltDragMgrAttr; bit 0: present */

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kDrop = 1, kSetup = 4 };

static DialogPtr dlg;
static WindowPtr dock;
static Boolean quitting;
static Rect crate = { 16, 16, 56, 112 };

/* what the Dock's handlers saw */
static int messages[8];
static int nmessages;
static char received[64];
static long promised_calls;
static DragAttributes seen_attrs;
static int drops;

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

/* The promised flavour is given only when it is asked for */
static pascal OSErr send_data(FlavorType type, void *refCon, DragItemRef item, DragRef drag)
{
    promised_calls++;
    if (type != 'PRMS' || refCon != (void *)7)
        return badDragFlavorErr;
    return SetDragItemFlavorData(drag, item, type, "kept", 4, 0);
}

static pascal OSErr track(DragTrackingMessage msg, WindowRef w, void *refCon, DragRef drag)
{
    if (w != dock || refCon != (void *)1)
        return paramErr;
    if (nmessages < 8 && (nmessages == 0 || messages[nmessages - 1] != msg))
        messages[nmessages++] = msg;
    if (msg == kDragTrackingEnterWindow) {
        RgnHandle r = NewRgn();
        RectRgn(r, &w->portRect);
        ShowDragHilite(drag, r, true);
        DisposeRgn(r);
    } else if (msg == kDragTrackingLeaveWindow) {
        HideDragHilite(drag);
    }
    return noErr;
}

static pascal OSErr receive(WindowRef w, void *refCon, DragRef drag)
{
    UInt16 n = 0;
    DragItemRef item = 0;
    Size size = sizeof received - 1, psize = 0;
    char kept[8] = "";
    GetDragAttributes(drag, &seen_attrs);
    if (CountDragItems(drag, &n) || n != 1 || GetDragItemReferenceNumber(drag, 1, &item))
        return dragNotAcceptedErr;
    if (GetFlavorData(drag, item, 'TEXT', received, &size, 0))
        return dragNotAcceptedErr;
    received[size] = 0;
    psize = 4;
    if (GetFlavorData(drag, item, 'PRMS', kept, &psize, 0) || psize != 4 || memcmp(kept, "kept", 4))
        return dragNotAcceptedErr;
    drops++;
    return noErr;
}

static OSErr make_drag(DragRef *drag)
{
    OSErr e = NewDrag(drag);
    if (!e)
        e = AddDragItemFlavor(*drag, 1, 'TEXT', "Cargo", 5, 0);
    if (!e)
        e = AddDragItemFlavor(*drag, 1, 'PRMS', NULL, 0, 0);
    if (!e)
        e = SetDragSendProc(*drag, NewDragSendDataUPP(send_data), (void *)7);
    return e;
}

static void setup(void)
{
    char s[256];
    long resp = 0;
    OSErr g = Gestalt(kDragMgrAttr, &resp);
    DragRef drag;
    OSErr made = make_drag(&drag);
    OSErr dup = AddDragItemFlavor(drag, 1, 'TEXT', "x", 1, 0);
    UInt16 items = 0, flavors = 0;
    FlavorType second = 0;
    Size size = 0, part = 3;
    char buf[8] = "";
    CountDragItems(drag, &items);
    CountDragItemFlavors(drag, 1, &flavors);
    GetFlavorType(drag, 1, 2, &second);
    GetFlavorDataSize(drag, 1, 'TEXT', &size);
    OSErr got = GetFlavorData(drag, 1, 'TEXT', buf, &part, 2);
    OSErr baditem = GetDragItemReferenceNumber(drag, 2, &(DragItemRef){ 0 });
    DisposeDrag(drag);
    OSErr badref = CountDragItems(drag, &items);
    DragTrackingHandlerUPP t = NewDragTrackingHandlerUPP(track);
    DragReceiveHandlerUPP r = NewDragReceiveHandlerUPP(receive);
    OSErr inst = InstallTrackingHandler(t, dock, (void *)1);
    OSErr inst2 = InstallReceiveHandler(r, dock, (void *)2);
    OSErr twice = InstallTrackingHandler(t, dock, (void *)1);
    OSErr notthere = RemoveReceiveHandler(r, NULL);
    Boolean ok = !g && (resp & 1) && !made && dup == duplicateFlavorErr && items == 1 && flavors == 2 &&
                 second == 'PRMS' && size == 5 && !got && part == 3 && !memcmp(buf, "rgo", 3) &&
                 baditem == badDragItemErr && badref == badDragRefErr && !inst && !inst2 &&
                 twice == duplicateHandlerErr && notthere == handlerNotFoundErr && promised_calls == 0;
    snprintf(s, sizeof s, "Drag Manager %s; flavours %u, part \"%.3s\"; errors %d %d %d %d %d: %s",
             !g && (resp & 1) ? "present" : "missing", flavors, buf, dup, baditem, badref, twice, notthere,
             ok ? "all agree" : "MISMATCH");
    set_line(kSetup, s);
}

static void drag_crate(EventRecord *e)
{
    char s[256];
    DragRef drag;
    if (!WaitMouseMoved(e->where))
        return;
    if (make_drag(&drag))
        return;
    RgnHandle r = NewRgn();
    Rect g = crate;
    LocalToGlobal((Point *)&g.top);
    LocalToGlobal((Point *)&g.bottom);
    RectRgn(r, &g);
    SetDragItemBounds(drag, 1, &g);
    nmessages = 0;
    received[0] = 0;
    promised_calls = 0;
    int before = drops;
    OSErr res = TrackDrag(drag, e, r);
    DisposeRgn(r);
    DisposeDrag(drag);
    if (res == noErr) {
        Boolean ok = drops == before + 1 && !strcmp(received, "Cargo") && promised_calls == 1 && nmessages == 5 &&
                     messages[0] == kDragTrackingEnterHandler && messages[1] == kDragTrackingEnterWindow &&
                     messages[2] == kDragTrackingInWindow && messages[3] == kDragTrackingLeaveWindow &&
                     messages[4] == kDragTrackingLeaveHandler &&
                     (seen_attrs & (kDragInsideSenderApplication | kDragHasLeftSenderWindow)) ==
                         (kDragInsideSenderApplication | kDragHasLeftSenderWindow);
        snprintf(s, sizeof s, "Dropped \"%s\" in the Dock (%d messages, promise kept %ld time): %s",
                 received, nmessages, promised_calls, ok ? "all agree" : "MISMATCH");
    } else {
        snprintf(s, sizeof s, "Not accepted there (%d)", res);
    }
    set_line(kDrop, s);
    SetPort(dock);
    InvalRect(&dock->portRect);
    SetPort(dlg);
}

static void draw_dock(void)
{
    char s[64];
    SetPort(dock);
    EraseRect(&dock->portRect);
    MoveTo(16, 24);
    DrawString(P("\pDrop the crate here"));
    snprintf(s + 1, sizeof s - 1, "%d crate(s) so far", drops);
    s[0] = (char)strlen(s + 1);
    MoveTo(16, 44);
    DrawString((ConstStr255Param)s);
    SetPort(dlg);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kDrop, "Porter: the Drag Manager on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Porter"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    Rect db = { 200, 40, 320, 600 };
    dock = NewWindow(NULL, &db, P("\pDock"), true, noGrowDocProc, (WindowPtr)-1, false, 0);
    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    setup();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 10, NULL))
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
            if (part == inGoAway && w == dlg) {
                if (TrackGoAway(w, e.where))
                    quitting = true;
                continue;
            }
            if (part == inContent && w == dlg) {
                Point p = e.where;
                SetPort(dlg);
                GlobalToLocal(&p);
                if (PtInRect(p, &crate)) {
                    drag_crate(&e);
                    continue;
                }
            }
        }
        if (e.what == updateEvt && (WindowPtr)e.message == dock) {
            BeginUpdate(dock);
            draw_dock();
            EndUpdate(dock);
            continue;
        }
        if (IsDialogEvent(&e)) {
            DialogSelect(&e, &which, &item);
            if (e.what == updateEvt) {
                SetPort(dlg);
                PenSize(2, 2);
                FrameRect(&crate);
                PenNormal();
            }
        }
    }
    DisposeDialog(dlg);
    DisposeWindow(dock);
    return 0;
}
