/*
 * Telegraph - a small classic Mac application, original, written for
 * Ninefold to try Apple events between applications (milestone 8k) with
 * a real compiler: Retro68 and its open Multiversal Interfaces.
 *
 * Its buttons send Apple events to Courier (the other sample, found by
 * its signature, 'NfCo') and to the Finder ('MACS'):
 *   Ping Courier   'NfCo'/'ping' with the number 41, waiting for the reply
 *                  (kAEWaitReply), which holds 42 and the word "pong";
 *   Send a Note    'NfCo'/'note' with some text, no reply wanted;
 *   Open Letter    Open Documents to the Finder, with an FSSpec for the
 *                  letter on the sample card: the Finder opens it in
 *                  Courier (and starts Courier if it isn't running);
 *   Quit Courier   Quit Application to Courier, waiting for its answer.
 * The first line says whether Courier is running, from the Process
 * Manager's list of processes.
 */
#include <Multiverse.h>

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 200, kFileMenu = 201, kQuitItem = 1 };    /* not Courier's: the host test shares a menu bar */
enum { kPingBtn = 1, kNoteBtn, kOpenBtn, kQuitBtn, kStatus, kPingLine, kNoteLine, kOpenLine, kQuitLine };
enum { kCourier = 'NfCo', kFinder = 'MACS', kPing_ = 'ping', kNote = 'note', keyNumber = 'numb' };
enum { kWait = 5 * 60 };                        /* five seconds for a reply */

static DialogPtr dlg;
static Boolean quitting;
static int running = -1;                        /* what the status line says now */

/* ---- text ---- */
static void pcat(Str255 s, const char *c)
{
    while (*c && s[0] < 255)
        s[++s[0]] = (unsigned char)*c++;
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

static void error_line(short item, const char *what, OSErr e)
{
    Str255 s = { 0 };
    pcat(s, what);
    pcat(s, "error ");
    pcat_int(s, e);
    if (e == procNotFound)
        pcat(s, " (it isn't running)");
    set_line(item, s);
}

/* ---- Courier, by the Process Manager ---- */
static Boolean courier_running(void)
{
    ProcessSerialNumber psn = { 0, kNoProcess };
    while (GetNextProcess(&psn) == noErr) {
        ProcessInfoRec info;
        FSSpec spec;
        Str255 name;
        info.processInfoLength = sizeof info;
        info.processName = name;
        info.processAppSpec = &spec;
        if (GetProcessInformation(&psn, &info) == noErr && info.processSignature == kCourier)
            return true;
    }
    return false;
}

static void show_status(void)
{
    int now = courier_running();
    if (now == running)
        return;
    running = now;
    Str255 s = { 0 };
    pcat(s, now ? "Courier is running" : "Courier isn't running");
    set_line(kStatus, s);
}

/* ---- sending ---- */
static OSErr make_event(AEEventClass cls, AEEventID id, OSType to, AppleEvent *evt)
{
    AEAddressDesc addr;
    OSErr e = AECreateDesc(typeApplSignature, &to, sizeof to, &addr);
    if (e)
        return e;
    e = AECreateAppleEvent(cls, id, &addr, kAutoGenerateReturnID, kAnyTransactionID, evt);
    AEDisposeDesc(&addr);
    return e;
}

/* Send and wait: noErr, or AESend's error, or the error in the reply. */
static OSErr send_and_wait(AppleEvent *evt, AppleEvent *reply)
{
    OSErr e = AESend(evt, reply, kAEWaitReply, kAENormalPriority, kWait, NULL, NULL);
    if (e)
        return e;
    short err = 0;
    DescType type;
    Size size;
    if (AEGetParamPtr(reply, keyErrorNumber, typeSInt16, &type, (Ptr)&err, sizeof err, &size) == noErr && err) {
        AEDisposeDesc(reply);
        return err;
    }
    return noErr;
}

static void do_ping(void)
{
    AppleEvent evt, reply;
    long v = 41, back = 0;
    char word[8] = { 0 };
    DescType type;
    Size size;
    OSErr e = make_event(kCourier, kPing_, kCourier, &evt);
    if (e) {
        error_line(kPingLine, "Ping: ", e);
        return;
    }
    e = AEPutParamPtr(&evt, keyNumber, typeSInt32, &v, sizeof v);
    if (!e)
        e = send_and_wait(&evt, &reply);
    AEDisposeDesc(&evt);
    if (e) {
        error_line(kPingLine, "Ping 41: ", e);
        return;
    }
    AEGetParamPtr(&reply, keyDirectObject, typeSInt32, &type, (Ptr)&back, sizeof back, &size);
    AEGetParamPtr(&reply, 'word', typeChar, &type, (Ptr)word, sizeof word - 1, &size);
    AEDisposeDesc(&reply);
    Str255 s = { 0 };
    pcat(s, "Ping 41: Courier answered ");
    pcat_int(s, back);
    pcat(s, " and \"");
    pcat(s, word);
    pcat(s, "\"");
    set_line(kPingLine, s);
}

static void do_note(void)
{
    static const char text[] = "Hello from Telegraph";
    AppleEvent evt, reply;
    OSErr e = make_event(kCourier, kNote, kCourier, &evt);
    if (!e) {
        e = AEPutParamPtr(&evt, keyDirectObject, typeChar, text, sizeof text - 1);
        if (!e)
            e = AESend(&evt, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
        AEDisposeDesc(&evt);
    }
    if (e) {
        error_line(kNoteLine, "Note: ", e);
        return;
    }
    Str255 s = { 0 };
    pcat(s, "Note: sent \"");
    pcat(s, text);
    pcat(s, "\", no reply wanted");
    set_line(kNoteLine, s);
}

static void do_open(void)
{
    AppleEvent evt, reply;
    AEDescList docs;
    FSSpec spec;
    OSErr e = FSMakeFSSpec(0, 0, P("\pNINEBOOT:Mac Documents:Letter for Courier"), &spec);
    if (e) {
        error_line(kOpenLine, "The letter: ", e);
        return;
    }
    e = make_event(kCoreEventClass, kAEOpenDocuments, kFinder, &evt);
    if (e) {
        error_line(kOpenLine, "Finder: ", e);
        return;
    }
    e = AECreateList(NULL, 0, false, &docs);
    if (!e) {
        e = AEPutPtr(&docs, 0, typeFSS, &spec, sizeof spec);
        if (!e)
            e = AEPutParamDesc(&evt, keyDirectObject, &docs);
        AEDisposeDesc(&docs);
    }
    if (!e)
        e = send_and_wait(&evt, &reply);
    AEDisposeDesc(&evt);
    if (e) {
        error_line(kOpenLine, "Finder: ", e);
        return;
    }
    AEDisposeDesc(&reply);
    Str255 s = { 0 };
    pcat(s, "Finder: it opened \"Letter for Courier\"");
    set_line(kOpenLine, s);
}

static void do_quit_courier(void)
{
    AppleEvent evt, reply;
    OSErr e = make_event(kCoreEventClass, kAEQuitApplication, kCourier, &evt);
    if (!e) {
        e = send_and_wait(&evt, &reply);
        AEDisposeDesc(&evt);
    }
    if (e) {
        error_line(kQuitLine, "Quit: ", e);
        return;
    }
    AEDisposeDesc(&reply);
    Str255 s = { 0 };
    pcat(s, "Quit: Courier agreed to quit");
    set_line(kQuitLine, s);
}

/* ---- its own required events ---- */
static pascal OSErr open_app(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)evt, (void)reply, (void)refcon;
    return noErr;
}

static pascal OSErr quit_app(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)evt, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

static void do_menu(long choice)
{
    if ((short)(choice >> 16) == kFileMenu && (short)choice == kQuitItem)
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
    AppendMenu(apple, P("\pAbout Telegraph"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerUPP(open_app), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(quit_app), 0, false);
    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    show_status();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL)) {
            show_status();
            continue;
        }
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
                    quitting = true;
                continue;
            }
            if (part == inDrag) {
                DragWindow(w, e.where, &qd.screenBits.bounds);
                continue;
            }
        }
        if (IsDialogEvent(&e) && DialogSelect(&e, &which, &item) && which == dlg) {
            switch (item) {
            case kPingBtn: do_ping(); break;
            case kNoteBtn: do_note(); break;
            case kOpenBtn: do_open(); break;
            case kQuitBtn: do_quit_courier(); break;
            }
            show_status();
        }
    }
    return 0;
}
