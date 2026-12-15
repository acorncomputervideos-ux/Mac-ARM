/*
 * Wire - a small PowerPC application, original, written for Ninefold to
 * try its Open Transport (src/mac68k/opentransport.inc). It uses Open
 * Transport the way the book shows (Inside Macintosh: Networking with
 * Open Transport): synchronous and asynchronous endpoints, notifiers, the
 * Internet services. PowerPC only.
 *
 * The window shows eight lines:
 *   1. the interface: OTInetGetInterfaceInfo;
 *   2. a name looked up: OTInetStringToAddress, synchronous;
 *   3. TCP, synchronous and blocking: HEAD / of the web server at that
 *      name, the reply's first line, and an orderly release both ways;
 *   4. TCP again, asynchronous, a notifier doing all of it: open, bind,
 *      connect (to a DNS address, "name:80"), send, receive, release.
 *      It finishes while the event loop runs;
 *   5. UDP: Wire asks the DNS server itself, a datagram it builds;
 *   6. a server: a listener on port 7007 whose notifier accepts callers
 *      on a worker endpoint, which echoes what they send;
 *   7. the utilities: memory, strings, lists, atomic adds, time stamps;
 *   8. errors: a name that isn't there, and a connection refused.
 * Again (or Return) does 1-5, 7 and 8 afresh; File > Quit or Command-Q
 * quits. The web server is example.com, a name kept for examples.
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
#include "ot.h"

#define P(s) ((ConstStr255Param)(s))
#define HOST "example.com"

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kAgain = 1, kIface = 2, kDNS = 3, kSync = 4, kAsync = 5, kUDP = 6, kServer = 7, kUtil = 8, kErrors = 9 };

static DialogPtr dlg;
static Boolean quitting;
static InetInterfaceInfo iface;
static Boolean have_iface;

/* ---- text ---- */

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

static void cat(char *s, const char *t) { strcat(s, t); }
static void cat_num(char *s, long v)
{
    char b[16];
    int n = 0;
    unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v;
    do
        b[n++] = (char)('0' + u % 10);
    while (u /= 10);
    s += strlen(s);
    if (v < 0)
        *s++ = '-';
    while (n)
        *s++ = b[--n];
    *s = 0;
}
static void cat_ip(char *s, InetHost ip)
{
    char b[20];
    OTInetHostToString(ip, b);
    cat(s, b);
}
/* the first line of what came, as far as the end of line */
static void cat_line(char *s, const char *buf, long n)
{
    char *d = s + strlen(s);
    for (long i = 0; i < n && i < 60 && buf[i] != '\r' && buf[i] != '\n'; i++)
        *d++ = buf[i];
    *d = 0;
}

static const char request[] = "HEAD / HTTP/1.0\r\nHost: " HOST "\r\nUser-Agent: Wire\r\n\r\n";

/* ---- 1, 2: the interface and a name ---- */

static InetHost web;

static void interface_and_name(void)
{
    char s[256] = "Interface: ";
    OSStatus err = OTInetGetInterfaceInfo(&iface, 0);
    have_iface = err == kOTNoError;
    if (have_iface) {
        cat_ip(s, iface.fAddress);
        cat(s, ", mask ");
        cat_ip(s, iface.fNetmask);
        cat(s, ", router ");
        cat_ip(s, iface.fDefaultGatewayAddr);
        cat(s, ", DNS ");
        cat_ip(s, iface.fDNSAddr);
        cat(s, ", MTU ");
        cat_num(s, (long)iface.fIfMTU);
    } else {
        cat(s, "none (error ");
        cat_num(s, err);
        cat(s, ")");
    }
    set_line(kIface, s);

    strcpy(s, "DNS: " HOST " ");
    web = 0;
    InetSvcRef svc = OTOpenInternetServicesInContext(kDefaultInternetServicesPath, 0, &err, NULL);
    if (!svc) {
        cat(s, "- OTOpenInternetServices failed: ");
        cat_num(s, err);
    } else {
        static InetHostInfo info;
        err = OTInetStringToAddress(svc, HOST, &info);
        if (err) {
            cat(s, "not found: error ");
            cat_num(s, err);
        } else {
            web = info.addrs[0];
            cat(s, "is ");
            cat_ip(s, web);
        }
        OTCloseProvider(svc);
    }
    set_line(kDNS, s);
}

/* ---- 3: TCP, synchronous and blocking ---- */

static void tcp_sync(void)
{
    char s[256] = "TCP (sync): ";
    OSStatus err;
    if (!web) {
        set_line(kSync, "TCP (sync): no address to connect to");
        return;
    }
    TEndpointInfo info;
    EndpointRef ep = OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, &info, &err, NULL);
    if (!ep) {
        cat(s, "OTOpenEndpoint failed: ");
        cat_num(s, err);
        set_line(kSync, s);
        return;
    }
    OTSetSynchronous(ep);
    OTSetBlocking(ep);
    err = OTBind(ep, NULL, NULL);
    InetAddress to;
    OTInitInetAddress(&to, 80, web);
    TCall call;
    OTMemzero(&call, sizeof call);
    call.addr.buf = (UInt8 *)&to;
    call.addr.len = sizeof to;
    if (!err)
        err = OTConnect(ep, &call, NULL);
    if (err) {
        cat(s, "connect failed: ");
        cat_num(s, err);
        if (err == kOTLookErr && OTLook(ep) == T_DISCONNECT) {
            TDiscon d;
            OTMemzero(&d, sizeof d);
            OTRcvDisconnect(ep, &d);
            cat(s, ", T_DISCONNECT, reason ");
            cat_num(s, d.reason);
        }
        OTCloseProvider(ep);
        set_line(kSync, s);
        return;
    }
    OTSnd(ep, (void *)request, sizeof request - 1, 0);
    static char buf[2048];
    long got = 0;
    for (;;) {
        UInt32 flags;
        OTResult n = OTRcv(ep, buf + got, sizeof buf - 1 - got, &flags);
        if (n > 0) {
            got += n;
            if (got < (long)sizeof buf - 1)
                continue;
        }
        break;                                  /* kOTLookErr: T_ORDREL (or T_DISCONNECT) */
    }
    OTResult ev = OTLook(ep);
    if (ev == T_ORDREL) {
        OTRcvOrderlyDisconnect(ep);
        OTSndOrderlyDisconnect(ep);
    }
    cat_line(s, buf, got);
    cat(s, " (");
    cat_num(s, got);
    cat(s, ev == T_ORDREL ? " bytes, released: state " : " bytes, then event ");
    cat_num(s, ev == T_ORDREL ? OTGetEndpointState(ep) : ev);
    cat(s, ")");
    OTCloseProvider(ep);
    set_line(kSync, s);
}

/* ---- 4: TCP, asynchronous, a notifier doing it all ---- */

static struct {
    EndpointRef ep;
    char events[64];
    char buf[512];
    long got;
    Boolean done, shown;
    OSStatus err;
} as;

static void note(const char *what)
{
    if (strlen(as.events) + strlen(what) + 2 < sizeof as.events) {
        if (as.events[0])
            strcat(as.events, ", ");
        strcat(as.events, what);
    }
}

static DNSAddress as_to;
static TCall as_call;

static pascal void async_notifier(void *context, OTEventCode code, OTResult result, void *cookie)
{
    (void)context;
    if (as.done)
        return;
    if (result && code != T_DATA) {
        as.err = result;
        as.done = true;
        return;
    }
    switch (code) {
    case T_OPENCOMPLETE:
        note("open");
        as.ep = cookie;
        OTBind(as.ep, NULL, NULL);              /* asynchronous: T_BINDCOMPLETE */
        break;
    case T_BINDCOMPLETE:
        note("bind");
        OTMemzero(&as_call, sizeof as_call);
        as_call.addr.buf = (UInt8 *)&as_to;
        as_call.addr.len = OTInitDNSAddress(&as_to, HOST ":80");
        OTConnect(as.ep, &as_call, NULL);       /* kOTNoDataErr: T_CONNECT will come */
        break;
    case T_CONNECT:
        note("connect");
        OTRcvConnect(as.ep, NULL);
        OTSnd(as.ep, (void *)request, sizeof request - 1, 0);
        break;
    case T_DATA: {
        UInt32 flags;
        OTResult n;
        if (!strstr(as.events, "data"))
            note("data");
        while ((n = OTRcv(as.ep, as.buf + as.got, sizeof as.buf - 1 - as.got, &flags)) > 0)
            as.got += n;
        break;
    }
    case T_ORDREL:
        note("release");
        OTRcvOrderlyDisconnect(as.ep);
        OTSndOrderlyDisconnect(as.ep);
        as.done = true;
        break;
    case T_DISCONNECT:
        note("disconnect");
        OTRcvDisconnect(as.ep, NULL);
        as.err = kOTLookErr;
        as.done = true;
        break;
    }
}

static void tcp_async_start(void)
{
    if (as.ep && !as.done) {
        set_line(kAsync, "Async: still going");
        return;
    }
    if (as.ep)
        OTCloseProvider(as.ep);
    memset(&as, 0, sizeof as);
    set_line(kAsync, "Async: started...");
    OSStatus err = OTAsyncOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, async_notifier, NULL, NULL);
    if (err) {
        as.err = err;
        as.done = true;
    }
}

/* the event loop: when the notifier has finished, show what it did */
static void tcp_async_poll(void)
{
    if (!as.done || as.shown)
        return;
    as.shown = true;
    char s[256] = "Async: ";
    cat(s, as.events);
    if (as.err) {
        cat(s, as.events[0] ? "; error " : "error ");
        cat_num(s, as.err);
    } else {
        cat(s, ": ");
        cat_line(s, as.buf, as.got);
    }
    set_line(kAsync, s);
}

/* ---- 5: UDP: a DNS question, by hand ---- */

static void udp_dns(void)
{
    char s[256] = "UDP: ";
    OSStatus err;
    if (!have_iface || !iface.fDNSAddr) {
        set_line(kUDP, "UDP: no DNS server to ask");
        return;
    }
    EndpointRef ep = OTOpenEndpointInContext(OTCreateConfiguration("udp"), 0, NULL, &err, NULL);
    if (!ep) {
        cat(s, "OTOpenEndpoint failed: ");
        cat_num(s, err);
        set_line(kUDP, s);
        return;
    }
    OTSetNonBlocking(ep);
    err = OTBind(ep, NULL, NULL);
    /* the question: id 0x5749 ('WI'), recursion wanted, one question */
    static UInt8 q[64];
    static const UInt8 head[12] = { 0x57, 0x49, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0 };
    int n = 12;
    OTMemcpy(q, head, 12);
    const char *name = HOST;
    while (*name) {
        const char *dot = strchr(name, '.');
        int len = dot ? (int)(dot - name) : (int)strlen(name);
        q[n++] = (UInt8)len;
        OTMemcpy(q + n, name, len);
        n += len;
        name += len + (dot != NULL);
    }
    q[n++] = 0;
    q[n++] = 0, q[n++] = 1;                     /* type A */
    q[n++] = 0, q[n++] = 1;                     /* class IN */
    InetAddress to;
    OTInitInetAddress(&to, 53, iface.fDNSAddr);
    TUnitData ud;
    OTMemzero(&ud, sizeof ud);
    ud.addr.buf = (UInt8 *)&to;
    ud.addr.len = sizeof to;
    ud.udata.buf = q;
    ud.udata.len = n;
    if (!err)
        err = OTSndUData(ep, &ud);
    static UInt8 r[512];
    InetAddress from;
    OTMemzero(&ud, sizeof ud);
    ud.addr.buf = (UInt8 *)&from;
    ud.addr.maxlen = sizeof from;
    ud.udata.buf = r;
    ud.udata.maxlen = sizeof r;
    OTTimeStamp start;
    OTGetTimeStamp(&start);
    for (long tries = 0; !err; tries++) {
        UInt32 flags;
        err = OTRcvUData(ep, &ud, &flags);
        if (err != kOTNoDataErr)
            break;
        if (OTElapsedMilliseconds(&start) > 3000 || tries > 200000)
            break;                              /* no answer */
        OTIdle();
        err = 0;
    }
    OTCloseProvider(ep);
    if (err) {
        cat(s, err == kOTNoDataErr ? "no answer from " : "error ");
        if (err == kOTNoDataErr)
            cat_ip(s, iface.fDNSAddr);
        else
            cat_num(s, err);
        set_line(kUDP, s);
        return;
    }
    /* the answer: past the question, the first A record */
    long len = ud.udata.len, at = n, answers = r[6] << 8 | r[7];
    InetHost found = 0;
    for (long i = 0; i < answers && at + 12 <= len; i++) {
        if ((r[at] & 0xc0) == 0xc0)
            at += 2;
        else {
            while (at < len && r[at])
                at += r[at] + 1;
            at++;
        }
        int type = r[at] << 8 | r[at + 1], rdlen = r[at + 8] << 8 | r[at + 9];
        at += 10;
        if (type == 1 && rdlen == 4 && at + 4 <= len) {
            found = (InetHost)r[at] << 24 | (InetHost)r[at + 1] << 16 | r[at + 2] << 8 | r[at + 3];
            break;
        }
        at += rdlen;
    }
    cat(s, "asked ");
    cat_ip(s, from.fHost);
    cat(s, " port ");
    cat_num(s, from.fPort);
    cat(s, " myself: " HOST " is ");
    if (found)
        cat_ip(s, found);
    else
        cat(s, "?");
    cat(s, " (");
    cat_num(s, len);
    cat(s, " bytes)");
    set_line(kUDP, s);
}

/* ---- 6: a server: a listener, and a worker that echoes ---- */

static struct {
    EndpointRef listener, worker;
    long callers;
    char said[40];
    Boolean changed;
    OSStatus err;
} sv;
static TCall sv_call;
static InetAddress sv_peer;

static pascal void worker_notifier(void *context, OTEventCode code, OTResult result, void *cookie)
{
    (void)context, (void)result, (void)cookie;
    char buf[256];
    UInt32 flags;
    OTResult n;
    switch (code) {
    case T_DATA:
        while ((n = OTRcv(sv.worker, buf, sizeof buf, &flags)) > 0) {
            OTSnd(sv.worker, buf, n, 0);
            long k = n < (long)sizeof sv.said - 1 ? n : (long)sizeof sv.said - 1;
            long i = 0;
            while (i < k && buf[i] != '\r' && buf[i] != '\n')
                i++;
            OTMemcpy(sv.said, buf, i);
            sv.said[i] = 0;
        }
        break;
    case T_ORDREL:
        OTRcvOrderlyDisconnect(sv.worker);
        OTSndOrderlyDisconnect(sv.worker);      /* back to T_IDLE: ready for the next caller */
        sv.callers++;
        sv.changed = true;
        break;
    case T_DISCONNECT:
        OTRcvDisconnect(sv.worker, NULL);
        sv.changed = true;
        break;
    }
}

static pascal void listener_notifier(void *context, OTEventCode code, OTResult result, void *cookie)
{
    (void)context, (void)result, (void)cookie;
    if (code != T_LISTEN)
        return;
    OTMemzero(&sv_call, sizeof sv_call);
    sv_call.addr.buf = (UInt8 *)&sv_peer;
    sv_call.addr.maxlen = sizeof sv_peer;
    if (OTListen(sv.listener, &sv_call) != kOTNoError)
        return;
    if (OTGetEndpointState(sv.worker) != T_IDLE && OTGetEndpointState(sv.worker) != T_UNBND)
        return;                                 /* busy: it waits (Open Transport would queue it) */
    OTAccept(sv.listener, sv.worker, &sv_call);
}

static void server_line(void)
{
    char s[256] = "Server: ";
    if (sv.err) {
        cat(s, "error ");
        cat_num(s, sv.err);
    } else {
        cat(s, "listening on port 7007, ");
        cat_num(s, sv.callers);
        cat(s, sv.callers == 1 ? " caller" : " callers");
        if (sv.said[0]) {
            cat(s, ", the last said \"");
            cat(s, sv.said);
            cat(s, "\"");
        }
    }
    set_line(kServer, s);
}

static void server_start(void)
{
    OSStatus err;
    sv.listener = OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, &err, NULL);
    if (sv.listener)
        sv.worker = OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, &err, NULL);
    if (!sv.worker) {
        sv.err = err;
        server_line();
        return;
    }
    InetAddress at;
    OTInitInetAddress(&at, 7007, 0);
    TBind req;
    OTMemzero(&req, sizeof req);
    req.addr.buf = (UInt8 *)&at;
    req.addr.len = sizeof at;
    req.qlen = 4;
    err = OTBind(sv.listener, &req, NULL);
    if (!err)
        err = OTInstallNotifier(sv.listener, listener_notifier, NULL);
    if (!err)
        err = OTInstallNotifier(sv.worker, worker_notifier, NULL);
    sv.err = err;
    server_line();
}

/* ---- 7: the utilities ---- */

static void utilities(void)
{
    int ok = 0, all = 0;
    char a[32], b[32];
    all++, OTStrCopy(a, "Open"), OTStrCat(a, " Transport"), ok += OTStrEqual(a, "Open Transport");
    all++, ok += OTStrLength(a) == 14;
    all++, OTMemcpy(b, a, 15), ok += OTMemcmp(a, b, 15) && !OTMemcmp(a, "Open Tran", 10);
    all++, OTMemzero(b, 8), ok += b[0] == 0 && b[7] == 0 && b[8] == 'n';
    static SInt32 count = 40;
    all++, ok += OTAtomicAdd32(2, &count) == 42 && count == 42;
    static OTLink links[3];
    OTLIFO list = { NULL };
    OTLIFOEnqueue(&list, &links[0]);
    OTLIFOEnqueue(&list, &links[1]);
    OTLIFOEnqueue(&list, &links[2]);
    all++, ok += OTLIFODequeue(&list) == &links[2];
    OTLink *rest = OTLIFOStealList(&list);
    all++, ok += rest == &links[1] && list.fHead == NULL;
    all++, ok += OTReverseList(rest) == &links[0] && links[0].fNext == &links[1];
    InetHost h;
    all++, ok += OTInetStringToHost("192.168.1.20", &h) == kOTNoError && h == 0xC0A80114;
    OTTimeStamp t;
    OTGetTimeStamp(&t);
    all++, ok += OTElapsedMilliseconds(&t) < 1000;
    char s[128] = "Utilities: strings, memory, LIFO lists, atomic add, addresses, time: ";
    cat_num(s, ok);
    cat(s, " of ");
    cat_num(s, all);
    cat(s, ok == all ? " agree" : " right");
    set_line(kUtil, s);
}

/* ---- 8: errors ---- */

static EndpointRef refused;
static char errors[200];

static void errors_start(void)
{
    OSStatus err;
    strcpy(errors, "Errors: nowhere.invalid ");
    InetSvcRef svc = OTOpenInternetServicesInContext(kDefaultInternetServicesPath, 0, &err, NULL);
    if (svc) {
        static InetHostInfo info;
        err = OTInetStringToAddress(svc, "nowhere.invalid", &info);
        OTCloseProvider(svc);
    }
    cat_num(errors, err);
    cat(errors, err == kOTBadNameErr ? " (kOTBadNameErr)" : "");
    /* port 81 at the router: asynchronous-style polling, not blocking */
    if (refused)
        OTCloseProvider(refused);
    refused = NULL;
    if (!have_iface || !iface.fDefaultGatewayAddr) {
        set_line(kErrors, errors);
        return;
    }
    refused = OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, &err, NULL);
    InetAddress to;
    OTInitInetAddress(&to, 81, iface.fDefaultGatewayAddr);
    TCall call;
    OTMemzero(&call, sizeof call);
    call.addr.buf = (UInt8 *)&to;
    call.addr.len = sizeof to;
    if (refused) {
        OTSetAsynchronous(refused);         /* so OTConnect returns at once, kOTNoDataErr */
        err = OTConnect(refused, &call, NULL);
    }
    cat(errors, "; router port 81: ");
    char s[256];
    strcpy(s, errors);
    cat(s, err == kOTNoDataErr ? "asking..." : "?");
    set_line(kErrors, s);
}

static void errors_poll(void)
{
    if (!refused)
        return;
    OTResult ev = OTLook(refused);
    if (!ev)
        return;
    char s[256];
    strcpy(s, errors);
    if (ev == T_DISCONNECT) {
        TDiscon d;
        OTMemzero(&d, sizeof d);
        OTRcvDisconnect(refused, &d);
        cat(s, "T_DISCONNECT, reason ");
        cat_num(s, d.reason);
        cat(s, d.reason == 61 ? " (refused)" : "");
    } else if (ev == T_CONNECT) {
        cat(s, "it answered (T_CONNECT)");
    } else {
        cat(s, "event ");
        cat_num(s, ev);
    }
    OTCloseProvider(refused);
    refused = NULL;
    set_line(kErrors, s);
}

static void run_all(void)
{
    interface_and_name();
    tcp_sync();
    tcp_async_start();
    udp_dns();
    utilities();
    errors_start();
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kUtil, "Wire: Open Transport on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Wire"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    OSStatus err = InitOpenTransportInContext(kInitOTForApplicationMask, NULL);
    if (err) {
        set_line(kIface, "Open Transport isn't there.");
    } else {
        run_all();
        server_start();
    }

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        tcp_async_poll();
        errors_poll();
        if (sv.changed) {
            sv.changed = false;
            server_line();
        }
        if (!WaitNextEvent(everyEvent, &e, 10, NULL))
            continue;
        if (e.what == keyDown) {
            char ch = (char)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_menu(MenuKey(ch));
                continue;
            }
            if ((ch == '\r' || ch == 3) && !err) {
                run_all();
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
            if (DialogSelect(&e, &which, &item) && which == dlg && item == kAgain && !err)
                run_all();
        } else if (e.what == updateEvt) {
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    DisposeDialog(dlg);
    if (!err)
        CloseOpenTransportInContext(NULL);
    return 0;
}
