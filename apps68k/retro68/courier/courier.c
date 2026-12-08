/*
 * Courier - a small classic Mac application, original, written for
 * Ninefold to try its Apple Event Manager with a real compiler: Retro68
 * and its open Multiversal Interfaces.
 *
 * It is high-level-event aware ('SIZE' resource), installs handlers for
 * the four required Apple events and shows what it gets: Open
 * Application or Open Documents first (with the documents' names), Open
 * Documents again for a document opened in the Finder while it runs. It
 * sends itself a 'ping' with a number and waits for the reply, and an
 * event it has no handler for, to see the error come back in the reply.
 * File > Quit sends it a Quit Application event, which its quit handler
 * answers by quitting. Since 8k other applications send it events too:
 * Telegraph pings it, sends it notes ('NfCo'/'note', shown with the name
 * of the process that sent them) and asks it to quit.
 */
#include <Multiverse.h>

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kGestalt = 1, kFirst, kHandlers, kPing, kUnhandled, kLater };
enum { kCourierClass = 'NfCo', kPing_ = 'ping', kNote = 'note', kNobody = 'nobd', keyNumber = 'numb' };

static DialogPtr dlg;
static Boolean quitting;
static int events;                              /* how many it has handled */

/* ---- text ---- */
static void pcat(Str255 s, const char *c)
{
    while (*c && s[0] < 255)
        s[++s[0]] = (unsigned char)*c++;
}
static void pcatp(Str255 s, const unsigned char *p)
{
    for (int i = 1; i <= p[0] && s[0] < 255; i++)
        s[++s[0]] = p[i];
}
static void pcat_int(Str255 s, long v)
{
    char d[12], buf[14];
    int k = 0, n = 0;
    if (v < 0) {
        buf[n++] = '-';
        v = -v;
    }
    do {
        d[k++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (k)
        buf[n++] = d[--k];
    buf[n] = 0;
    pcat(s, buf);
}

static void set_line(short item, const unsigned char *s)
{
    short type;
    Handle h;
    Rect r;
    GetDialogItem(dlg, item, &type, &h, &r);
    SetDialogItemText(h, s);
}

/* Inside Macintosh's check: every required parameter was read. */
static OSErr got_required(const AppleEvent *evt)
{
    DescType type;
    Size size;
    OSErr e = AEGetAttributePtr((AppleEvent *)evt, keyMissedKeywordAttr, typeWildCard, &type, NULL, 0, &size);
    if (e == errAEDescNotFound)
        return noErr;
    return e == noErr ? errAEParamMissed : e;
}

/* ---- the required events ---- */
static pascal OSErr open_app(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)reply;
    OSErr e = got_required(evt);
    if (e)
        return e;
    Str255 s = { 0 };
    pcat(s, "Open Application (refcon ");
    pcat_int(s, refcon);
    pcat(s, ")");
    set_line(events++ ? kLater : kFirst, s);
    return noErr;
}

static pascal OSErr open_docs(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    long n = 0;
    OSErr e = AEGetParamDesc((AppleEvent *)evt, keyDirectObject, typeAEList, &docs);
    if (e)
        return e;
    if ((e = got_required(evt)) != noErr) {
        AEDisposeDesc(&docs);
        return e;
    }
    AECountItems(&docs, &n);
    Str255 s = { 0 };
    pcat(s, "Open Documents: ");
    for (long i = 1; i <= n; i++) {
        FSSpec spec;
        AEKeyword key;
        DescType type;
        Size size;
        if (AEGetNthPtr(&docs, i, typeFSS, &key, &type, (Ptr)&spec, sizeof spec, &size) == noErr) {
            if (i > 1)
                pcat(s, ", ");
            pcatp(s, spec.name);
        }
    }
    pcat(s, " (");
    pcat_int(s, n);
    pcat(s, n == 1 ? " document)" : " documents)");
    AEDisposeDesc(&docs);
    set_line(events++ ? kLater : kFirst, s);
    return noErr;
}

static pascal OSErr print_docs(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)evt, (void)reply, (void)refcon;
    return errAEEventNotHandled;                /* Courier doesn't print */
}

static pascal OSErr quit_app(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)reply, (void)refcon;
    OSErr e = got_required(evt);
    if (!e)
        quitting = true;
    return e;
}

/* ---- events it sends itself ---- */
static pascal OSErr ping(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)refcon;
    long v = 0;
    DescType type;
    Size size;
    OSErr e = AEGetParamPtr((AppleEvent *)evt, keyNumber, typeSInt32, &type, (Ptr)&v, sizeof v, &size);
    if (e)
        return e;
    if ((e = got_required(evt)) != noErr)
        return e;
    v += 1;
    AEPutParamPtr(reply, keyDirectObject, typeSInt32, &v, sizeof v);
    AEPutParamPtr(reply, 'word', typeChar, "pong", 4);
    return noErr;
}

/* A note from another application: its text, and who sent it (the
 * event's address attribute is the sender's process serial number). */
static pascal OSErr note(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)reply, (void)refcon;
    char text[64] = { 0 };
    DescType type;
    Size size = 0;
    ProcessSerialNumber from;
    OSErr e = AEGetParamPtr((AppleEvent *)evt, keyDirectObject, typeChar, &type, (Ptr)text, sizeof text - 1, &size);
    if (e)
        return e;
    Str255 s = { 0 }, name = { 0 };
    pcat(s, "Note");
    if (AEGetAttributePtr((AppleEvent *)evt, keyAddressAttr, typeProcessSerialNumber, &type, (Ptr)&from,
                          sizeof from, &size) == noErr) {
        ProcessInfoRec info;
        info.processInfoLength = sizeof info;
        info.processName = name;
        info.processAppSpec = NULL;
        if (GetProcessInformation(&from, &info) == noErr) {
            pcat(s, " from ");
            pcatp(s, name);
        }
    }
    pcat(s, ": ");
    pcat(s, text);
    set_line(events++ ? kLater : kFirst, s);
    return noErr;
}

static OSErr to_self(AEEventClass cls, AEEventID id, AppleEvent *evt)
{
    ProcessSerialNumber me = { 0, kCurrentProcess };
    AEAddressDesc addr;
    OSErr e = AECreateDesc(typeProcessSerialNumber, &me, sizeof me, &addr);
    if (e)
        return e;
    e = AECreateAppleEvent(cls, id, &addr, kAutoGenerateReturnID, kAnyTransactionID, evt);
    AEDisposeDesc(&addr);
    return e;
}

static void try_ping(void)
{
    AppleEvent evt, reply;
    Str255 s = { 0 };
    long v = 41, back = 0;
    char word[8] = { 0 };
    DescType type;
    Size size = 0, wsize = 0;
    OSErr e = to_self(kCourierClass, kPing_, &evt);
    if (!e)
        e = AEPutParamPtr(&evt, keyNumber, typeSInt32, &v, sizeof v);
    if (!e)
        e = AESend(&evt, &reply, kAEWaitReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
    if (!e) {
        e = AEGetParamPtr(&reply, keyDirectObject, typeSInt32, &type, (Ptr)&back, sizeof back, &size);
        AEGetParamPtr(&reply, 'word', typeChar, &type, (Ptr)word, sizeof word - 1, &wsize);
        AEDisposeDesc(&reply);
    }
    AEDisposeDesc(&evt);
    pcat(s, "Ping 41: ");
    if (e) {
        pcat(s, "error ");
        pcat_int(s, e);
    } else {
        pcat(s, word);
        pcat(s, " ");
        pcat_int(s, back);
    }
    set_line(kPing, s);
}

static void try_unhandled(void)
{
    AppleEvent evt, reply;
    Str255 s = { 0 };
    short err = 0;
    DescType type;
    Size size;
    OSErr e = to_self(kCourierClass, kNobody, &evt);
    if (!e)
        e = AESend(&evt, &reply, kAEWaitReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
    if (!e) {
        AEGetParamPtr(&reply, keyErrorNumber, typeSInt16, &type, (Ptr)&err, sizeof err, &size);
        AEDisposeDesc(&reply);
    }
    AEDisposeDesc(&evt);
    pcat(s, "An event with no handler: AESend ");
    pcat_int(s, e);
    pcat(s, ", the reply's error ");
    pcat_int(s, err);
    set_line(kUnhandled, s);
}

static void send_quit(void)
{
    AppleEvent evt, reply;
    if (to_self(kCoreEventClass, kAEQuitApplication, &evt) == noErr) {
        AESend(&evt, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
        AEDisposeDesc(&evt);
    }
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kFileMenu && item == kQuitItem)
        send_quit();                            /* the quit handler quits */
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
    AppendMenu(apple, P("\pAbout Courier"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);

    long resp = 0;
    Str255 s = { 0 };
    pcat(s, Gestalt(gestaltAppleEventsAttr, &resp) == noErr && (resp & 1) ? "Gestalt: Apple events are there"
                                                                          : "Gestalt: no Apple events");
    set_line(kGestalt, s);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerUPP(open_app), 7, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(open_docs), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments, NewAEEventHandlerUPP(print_docs), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(quit_app), 0, false);
    AEInstallEventHandler(kCourierClass, kPing_, NewAEEventHandlerUPP(ping), 0, false);
    AEInstallEventHandler(kCourierClass, kNote, NewAEEventHandlerUPP(note), 0, false);
    AEEventHandlerUPP h = NULL;
    long refcon = 0;
    s[0] = 0;
    pcat(s, AEGetEventHandler(kCoreEventClass, kAEOpenApplication, &h, &refcon, false) == noErr &&
                    h == NewAEEventHandlerUPP(open_app) && refcon == 7
                ? "Handlers: 6 installed, oapp's found again"
                : "Handlers: oapp's not found");
    if (AEGetEventHandler(kCoreEventClass, 'none', &h, &refcon, false) == errAEHandlerNotFound)
        pcat(s, ", none for 'none'");
    set_line(kHandlers, s);
    try_ping();
    try_unhandled();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        if (e.what == kHighLevelEvent) {
            AEProcessAppleEvent(&e);
            continue;
        }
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
            if (part == inGoAway && w == dlg) {
                if (TrackGoAway(w, e.where))
                    send_quit();
                continue;
            }
            if (part == inDrag) {
                DragWindow(w, e.where, &qd.screenBits.bounds);
                continue;
            }
        }
        if (IsDialogEvent(&e))
            DialogSelect(&e, &which, &item);
    }
    return 0;
}
