/*
 * Porter: the Drag Manager on the 68k (original). At the start it checks
 * Gestalt and the calls that need no mouse: a drag with a 'TEXT' flavour
 * and a promised one, the errors for a duplicate flavour, an unknown
 * drag, a duplicate handler and a handler that isn't there. Then the
 * crate in its window can be dragged into the Dock window, whose
 * handlers highlight it, note the tracking messages, and take the text
 * and the promised flavour (which Porter's send procedure gives only
 * then). A drop anywhere else isn't accepted. Command-Q quits.
 *
 * Between programs (0.62): another Porter's crate dropped in this Dock
 * is taken the same way (its send procedure runs in the other Porter);
 * a file dragged from the Finder into the Dock is taken by its
 * flavorTypeHFS flavour; and the crate dropped on the Finder leaves its
 * text as a clipping (named by its 'clnm' flavour) and a manifest, a
 * file it promised with flavorTypePromiseHFS and makes, when the Finder
 * asks, in the folder GetDropLocation gives.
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
#include <Files.h>
#include <AppleEvents.h>
#include <TextUtils.h>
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
static long manifests;
static char took[128];          /* what this Porter took from another program or the Finder */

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
/* The manifest: made in the folder the crate was dropped in */
static OSErr make_manifest(DragRef drag, DragItemRef item)
{
    AEDesc loc;
    FSSpec folder, f;
    CInfoPBRec pb;
    long n = 15;
    short ref;
    if (GetDropLocation(drag, &loc) || loc.descriptorType != 'fss ' || !loc.dataHandle)
        return dragNotAcceptedErr;
    folder = **(FSSpec **)loc.dataHandle;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = folder.name;
    pb.dirInfo.ioVRefNum = folder.vRefNum;
    pb.dirInfo.ioDrDirID = folder.parID;
    if (PBGetCatInfoSync(&pb) || !(pb.dirInfo.ioFlAttrib & 0x10))
        return dirNFErr;
    OSErr e = FSMakeFSSpec(folder.vRefNum, pb.dirInfo.ioDrDirID, P("\pCrate manifest"), &f);
    if (e && e != fnfErr)
        return e;
    e = FSpCreate(&f, 'NfPt', 'TEXT', smSystemScript);
    if (e && e != dupFNErr)
        return e;
    if ((e = FSpOpenDF(&f, fsRdWrPerm, &ref)) != noErr)
        return e;
    e = FSWrite(ref, &n, "1 crate: Cargo\r");
    SetEOF(ref, 15);
    FSClose(ref);
    if (e)
        return e;
    manifests++;
    return SetDragItemFlavorData(drag, item, 'Mnfs', &f, sizeof f, 0);
}

static pascal OSErr send_data(FlavorType type, void *refCon, DragItemRef item, DragRef drag)
{
    promised_calls++;
    if (refCon != (void *)7)
        return badDragFlavorErr;
    if (type == 'Mnfs')
        return make_manifest(drag, item);
    if (type != 'PRMS')
        return badDragFlavorErr;
    return SetDragItemFlavorData(drag, item, type, "kept", 4, 0);
}

static pascal OSErr track(DragTrackingMessage msg, WindowRef w, void *refCon, DragRef drag)
{
    if (w != dock || refCon != (void *)1)
        return paramErr;
    if (msg == kDragTrackingEnterHandler)       /* a new drag: count afresh */
        nmessages = 0;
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

/* what this Porter took from elsewhere: its line, and the Dock's count */
static void show_took(void)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(dlg);
    set_line(kDrop, took);
    SetPort(dock);
    InvalRect(&dock->portRect);
    SetPort(save);
}

static Boolean five_messages(void)
{
    return nmessages == 5 && messages[0] == kDragTrackingEnterHandler && messages[1] == kDragTrackingEnterWindow &&
           messages[2] == kDragTrackingInWindow && messages[3] == kDragTrackingLeaveWindow &&
           messages[4] == kDragTrackingLeaveHandler;
}

static pascal OSErr receive(WindowRef w, void *refCon, DragRef drag)
{
    UInt16 n = 0;
    DragItemRef item = 0;
    Size size = sizeof received - 1, psize = 0;
    char kept[8] = "";
    HFSFlavor hf;
    FlavorFlags ff;
    GetDragAttributes(drag, &seen_attrs);
    if (CountDragItems(drag, &n) || n < 1 || GetDragItemReferenceNumber(drag, 1, &item))
        return dragNotAcceptedErr;
    if (!GetFlavorFlags(drag, item, flavorTypeHFS, &ff)) {      /* a file, from the Finder */
        size = sizeof hf;
        if (GetFlavorData(drag, item, flavorTypeHFS, &hf, &size, 0) || size != sizeof hf)
            return dragNotAcceptedErr;
        snprintf(took, sizeof took, "Took \"%.*s\" (%.4s) from the Finder (%d messages): %s",
                 hf.fileSpec.name[0], (char *)hf.fileSpec.name + 1, (char *)&hf.fileType, nmessages,
                 five_messages() && !(seen_attrs & kDragInsideSenderApplication) ? "all agree" : "MISMATCH");
        drops++;
        show_took();
        return noErr;
    }
    if (GetFlavorData(drag, item, 'TEXT', received, &size, 0))
        return dragNotAcceptedErr;
    received[size] = 0;
    psize = 4;
    if (GetFlavorData(drag, item, 'PRMS', kept, &psize, 0) || psize != 4 || memcmp(kept, "kept", 4))
        return dragNotAcceptedErr;
    if (!(seen_attrs & kDragInsideSenderApplication))           /* another Porter's crate */
        snprintf(took, sizeof took, "Took \"%s\" from another program (%d messages): %s", received, nmessages,
                 five_messages() && (seen_attrs & kDragHasLeftSenderWindow) ? "all agree" : "MISMATCH");
    drops++;
    if (!(seen_attrs & kDragInsideSenderApplication))
        show_took();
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

/* For the Finder: a name for the text's clipping, and the manifest it promises */
static OSErr add_for_finder(DragRef drag)
{
    PromiseHFSFlavor ph = { 'TEXT', 'NfPt', 0, 'Mnfs' };
    OSErr e = AddDragItemFlavor(drag, 1, 'clnm', "\x0b" "Crate cargo", 12, 0);
    if (!e)
        e = AddDragItemFlavor(drag, 2, flavorTypePromiseHFS, &ph, sizeof ph, 0);
    if (!e)
        e = AddDragItemFlavor(drag, 2, 'Mnfs', NULL, 0, 0);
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
    if (make_drag(&drag) || add_for_finder(drag))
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
    long made = manifests;
    OSErr res = TrackDrag(drag, e, r);
    AEDesc loc = { 0, 0 };
    GetDropLocation(drag, &loc);
    DisposeRgn(r);
    if (res == noErr && drops == before + 1) {
        Boolean ok = !strcmp(received, "Cargo") && promised_calls == 1 && five_messages() &&
                     (seen_attrs & (kDragInsideSenderApplication | kDragHasLeftSenderWindow)) ==
                         (kDragInsideSenderApplication | kDragHasLeftSenderWindow);
        snprintf(s, sizeof s, "Dropped \"%s\" in the Dock (%d messages, promise kept %ld time): %s",
                 received, nmessages, promised_calls, ok ? "all agree" : "MISMATCH");
    } else if (res == noErr && loc.descriptorType == 'fss ') {
        FSSpec folder = **(FSSpec **)loc.dataHandle;
        snprintf(s, sizeof s, "Left with the Finder in \"%.*s\" (manifest made %ld time): %s", folder.name[0],
                 (char *)folder.name + 1, manifests - made, manifests == made + 1 ? "all agree" : "MISMATCH");
    } else if (res == noErr) {
        snprintf(s, sizeof s, "Delivered to another program (promise kept %ld time): %s", promised_calls,
                 promised_calls == 1 && drops == before ? "all agree" : "MISMATCH");
    } else {
        snprintf(s, sizeof s, "Not accepted there (%d)", res);
    }
    DisposeDrag(drag);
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
