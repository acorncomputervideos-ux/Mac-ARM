/*
 * Relay - a small 68k application, original, written for Ninefold to try
 * its MacTCP driver (src/mac68k/mactcp.inc). It uses MacTCP the way a
 * program of the early 1990s did: PBOpen of ".IPP", then PBControl calls
 * with TCP parameter blocks, synchronous and asynchronous, with a
 * notification routine (ASR). The interface is the Multiversal
 * Interfaces' MacTCP definitions, which Retro68 includes.
 *
 * The window has an address to talk to ("host:port", numbers only: MacTCP's
 * name resolver isn't there) and shows:
 *   1. the driver, and this machine's address: ipctlGetAddr;
 *   2. a client, synchronous: TCPActiveOpen, TCPSend of a HEAD request,
 *      TCPStatus while the reply comes, TCPRcv until connectionClosing,
 *      TCPClose, TCPRelease;
 *   3. the same asynchronously, finished by the event loop: the calls
 *      return at once and ioResult says when each is done; the data comes
 *      with TCPNoCopyRcv, in buffers lent from the stream's own, given back
 *      with TCPRcvBfrReturn; the ASR counts what it is told;
 *   4. a server on port 7007: TCPPassiveOpen, asynchronous; it echoes what
 *      a caller sends, and closes when the caller does;
 *   5. errors: a connection refused (port 81 at the address's machine),
 *      UDPCreate without a buffer, and a stream that isn't one;
 *   6. UDP (since 0.64): a name asked of the DNS server at the address's
 *      machine (its .1, where routers and their DNS usually are) with
 *      UDPCreate, UDPWrite, UDPRead, UDPBfrReturn and UDPRelease; the
 *      notification routine counts UDPDataArrival;
 *   7. the name resolver (since 0.65): it loads the 'dnrp' code from the
 *      System resources as Apple's resolver glue (dnr.c) does, and calls
 *      it with the resolver's selectors: OPENRESOLVER, STRTOADDR for a
 *      name that takes a moment (answered through the result routine),
 *      an address written as a name and a name that doesn't exist (both
 *      answered at once), ADDRTOSTR and CLOSERESOLVER.
 * Connect (or Return) does 1-3, 5, 6 and 7 again with the address as it is.
 *
 * The asynchronous calls have a completion routine too. MacTCP calls it
 * as the Device Manager does, with the parameter block in A0: on the 68k
 * that needs a few instructions of assembly language, and built for the
 * PowerPC (0.56) it is a routine descriptor whose procInfo says
 * "register-based, one 4-byte parameter in A0" ($9802), so Mixed Mode
 * takes A0 to the PowerPC routine's first argument.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <ToolUtils.h>
#include <Devices.h>
#include <MacTCP.h>                     /* Ninefold's (sdk68k/include): the Multiversal Interfaces' TCP, and UDP */
#include <AddressXlation.h>             /* Ninefold's (sdk68k/include): the name resolver's declarations */
#include <Resources.h>
#include <string.h>

#define P(s) ((ConstStr255Param)(s))
enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kConnect = 1, kAddress = 2, kDriver = 3, kSync = 4, kAsync = 5, kServer = 6, kErrors = 7, kUDP = 10, kResolver = 11 };

static DialogPtr dlg;
static TCPiopb *completed_pbs[8];
static int ncompleted;

/* ---- the completion routine ---- */
/* called with the finished parameter block; it only notes it */
void relay_completion(TCPiopb *pb);
void relay_completion(TCPiopb *pb)
{
    if (ncompleted < 8 && pb->ioResult <= 0)    /* the result is in before it is called */
        completed_pbs[ncompleted] = pb;
    ncompleted++;
}
#if defined(__m68k__)
/* the 68k entry: the parameter block arrives in A0 */
void relay_completion68k(void);
__asm__(".text\n"
        "    .even\n"
        "    .globl relay_completion68k\n"
        "relay_completion68k:\n"
        "    move.l %a0,-(%sp)\n"
        "    jsr relay_completion\n"
        "    addq.l #4,%sp\n"
        "    rts\n");
static UniversalProcPtr completion_upp(void) { return (UniversalProcPtr)relay_completion68k; }
#else
static UniversalProcPtr completion_upp(void)
{
    static UniversalProcPtr upp;
    if (!upp)                                   /* kRegisterBased, one 4-byte parameter in A0 */
        upp = NewRoutineDescriptor((ProcPtr)relay_completion, 0x00009802, kPowerPCISA);
    return upp;
}
#endif

static Boolean quitting;
static short ipp;                               /* the driver's reference number */
static ip_addr my_addr;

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
static void cat_ip(char *s, ip_addr a)
{
    for (int i = 3; i >= 0; i--) {
        cat_num(s, (long)(a >> (8 * i) & 255));
        if (i)
            cat(s, ".");
    }
}
static void cat_line(char *s, const char *buf, long n)
{
    char *d = s + strlen(s);
    for (long i = 0; i < n && i < 60 && buf[i] != '\r' && buf[i] != '\n'; i++)
        *d++ = buf[i];
    *d = 0;
}

/* "a.b.c.d:port" from the dialog */
static Boolean target(ip_addr *ip, tcp_port *port)
{
    short type;
    Handle h;
    Rect box;
    Str255 t;
    GetDialogItem(dlg, kAddress, &type, &h, &box);
    GetDialogItemText(h, t);
    unsigned long v = 0, part = 0, p = 0;
    int dots = 0, i = 1;
    for (; i <= t[0] && t[i] != ':'; i++) {
        if (t[i] == '.') {
            v = v << 8 | part, part = 0, dots++;
        } else if (t[i] >= '0' && t[i] <= '9') {
            part = part * 10 + (unsigned long)(t[i] - '0');
        } else {
            return false;
        }
    }
    v = v << 8 | part;
    for (i++; i <= t[0] && t[i] >= '0' && t[i] <= '9'; i++)
        p = p * 10 + (unsigned long)(t[i] - '0');
    if (dots != 3 || !p || p > 65535)
        return false;
    *ip = v;
    *port = (tcp_port)p;
    return true;
}

static const char request[] = "HEAD / HTTP/1.0\r\nUser-Agent: Relay\r\n\r\n";

/* ---- a stream ---- */

static OSErr control(TCPiopb *pb, short cs, StreamPtr s)
{
    pb->ioCRefNum = ipp;
    pb->csCode = cs;
    pb->tcpStream = s;
    pb->ioCompletion = NULL;
    return PBControlSync((ParmBlkPtr)pb);
}
static OSErr control_async(TCPiopb *pb, short cs, StreamPtr s)
{
    pb->ioCRefNum = ipp;
    pb->csCode = cs;
    pb->tcpStream = s;
    pb->ioCompletion = (ProcPtr)completion_upp();
    return PBControlAsync((ParmBlkPtr)pb);
}
static StreamPtr create(Ptr buf, long len, TCPNotifyUPP asr, Ptr user, OSErr *err)
{
    TCPiopb pb;
    memset(&pb, 0, sizeof pb);
    pb.csParam.create.rcvBuff = buf;
    pb.csParam.create.rcvBuffLen = len;
    pb.csParam.create.notifyProc = asr;
    pb.csParam.create.userDataPtr = user;
    *err = control(&pb, TCPCreate, NULL);
    return *err ? NULL : pb.tcpStream;
}
static void release(StreamPtr s)
{
    TCPiopb pb;
    memset(&pb, 0, sizeof pb);
    control(&pb, TCPRelease, s);
}

/* ---- 1: the driver ---- */

static void driver(void)
{
    char s[256] = "MacTCP: ";
    if (!ipp) {
        ParamBlockRec pb;
        memset(&pb, 0, sizeof pb);
        pb.ioParam.ioNamePtr = (StringPtr) "\p.IPP";
        OSErr err = PBOpenSync(&pb);
        if (err) {
            cat(s, "PBOpen(.IPP) failed: ");
            cat_num(s, err);
            set_line(kDriver, s);
            return;
        }
        ipp = pb.ioParam.ioRefNum;
    }
    GetAddrParamBlock ga;
    memset(&ga, 0, sizeof ga);
    ga.ioCRefNum = ipp;
    ga.csCode = ipctlGetAddr;
    OSErr err = PBControlSync((ParmBlkPtr)&ga);
    my_addr = ga.ourAddress;
    cat(s, "driver ");
    cat_num(s, ipp);
    if (err) {
        cat(s, ", ipctlGetAddr: ");
        cat_num(s, err);
    } else {
        cat(s, ", this machine ");
        cat_ip(s, ga.ourAddress);
        cat(s, ", mask ");
        cat_ip(s, ga.ourNetMask);
    }
    set_line(kDriver, s);
}

/* ---- 2: a client, synchronous ---- */

static char sync_buf[8192];

static void client_sync(void)
{
    char s[256] = "Client (sync): ";
    ip_addr ip;
    tcp_port port;
    OSErr err;
    if (!ipp || !target(&ip, &port)) {
        set_line(kSync, ipp ? "Client (sync): the address should be like 10.0.0.80:80" : "Client (sync): no driver");
        return;
    }
    StreamPtr st = create(sync_buf, sizeof sync_buf, NULL, NULL, &err);
    if (!st) {
        cat(s, "TCPCreate failed: ");
        cat_num(s, err);
        set_line(kSync, s);
        return;
    }
    TCPiopb pb;
    memset(&pb, 0, sizeof pb);
    pb.csParam.open.remoteHost = ip;
    pb.csParam.open.remotePort = port;
    err = control(&pb, TCPActiveOpen, st);
    if (err) {
        cat(s, "TCPActiveOpen: ");
        cat_num(s, err);
        release(st);
        set_line(kSync, s);
        return;
    }
    wdsEntry wds[3];
    wds[0].length = 16;                         /* in two parts, as a gather list */
    wds[0].ptr = (Ptr)request;
    wds[1].length = sizeof request - 1 - 16;
    wds[1].ptr = (Ptr)request + 16;
    wds[2].length = 0;
    memset(&pb, 0, sizeof pb);
    pb.csParam.send.wdsPtr = (Ptr)wds;
    err = control(&pb, TCPSend, st);
    memset(&pb, 0, sizeof pb);
    OSErr st_err = control(&pb, TCPStatus, st);
    int state = st_err ? -1 : pb.csParam.status.connectionState;
    static char reply[2048];
    long got = 0;
    while (!err) {
        memset(&pb, 0, sizeof pb);
        pb.csParam.receive.commandTimeoutValue = 10;
        pb.csParam.receive.rcvBuff = reply + got;
        pb.csParam.receive.rcvBuffLen = (unsigned short)(sizeof reply - 1 - got);
        err = control(&pb, TCPRcv, st);
        if (!err)
            got += pb.csParam.receive.rcvBuffLen;
    }
    OSErr rcv_err = err;
    memset(&pb, 0, sizeof pb);
    OSErr close_err = control(&pb, TCPClose, st);
    release(st);
    cat_line(s, reply, got);
    cat(s, " (");
    cat_num(s, got);
    cat(s, " bytes; state ");
    cat_num(s, state);
    cat(s, " while open; then ");
    cat_num(s, rcv_err);
    cat(s, rcv_err == connectionClosing ? " (closing), closed " : ", closed ");
    cat_num(s, close_err);
    cat(s, ")");
    set_line(kSync, s);
}

/* ---- 3: a client, asynchronous ---- */

static struct {
    StreamPtr st;
    int step;                                   /* 0 idle, 1 opening, 2 sending, 3 receiving, 4 done */
    TCPiopb pb;
    wdsEntry wds[2];
    rdsEntry rds[7];
    char got[512];
    long len, buffers;
    int arrivals, closings, terminates;
    OSErr err;
} as;
static char async_buf[8192];

static pascal void async_asr(StreamPtr s, unsigned short event, Ptr user, unsigned short reason, ICMPReport *icmp)
{
    (void)s, (void)user, (void)reason, (void)icmp;
    if (event == TCPDataArrival)
        as.arrivals++;
    else if (event == TCPClosing)
        as.closings++;
    else if (event == TCPTerminate)
        as.terminates++;
}

static void client_async_start(void)
{
    ip_addr ip;
    tcp_port port;
    OSErr err;
    if (as.step && as.step < 4) {
        set_line(kAsync, "Async: still going");
        return;
    }
    if (as.st)
        release(as.st);
    memset(&as, 0, sizeof as);
    if (!ipp || !target(&ip, &port)) {
        set_line(kAsync, "Async: no address");
        return;
    }
    as.st = create(async_buf, sizeof async_buf, NewTCPNotifyUPP(async_asr), NULL, &err);
    if (!as.st) {
        as.err = err;
        as.step = 4;
        return;
    }
    ncompleted = 0;
    as.pb.csParam.open.remoteHost = ip;
    as.pb.csParam.open.remotePort = port;
    as.err = control_async(&as.pb, TCPActiveOpen, as.st);
    as.step = as.err ? 4 : 1;
    set_line(kAsync, "Async: opening...");
}

/* the event loop: each step starts when the last one's ioResult is in */
static void client_async_poll(void)
{
    if (!as.step || as.step == 4 || as.pb.ioResult > 0)
        return;
    OSErr r = as.pb.ioResult;
    if (as.step == 1) {
        if (r) {
            as.err = r, as.step = 4;
        } else {
            as.wds[0].length = sizeof request - 1;
            as.wds[0].ptr = (Ptr)request;
            as.wds[1].length = 0;
            memset(&as.pb, 0, sizeof as.pb);
            as.pb.csParam.send.wdsPtr = (Ptr)as.wds;
            control_async(&as.pb, TCPSend, as.st);
            as.step = 2;
        }
    } else if (as.step == 2 || as.step == 3) {
        if (as.step == 3 && !r) {
            /* the lent buffers: copy them, then give them back */
            for (int i = 0; i < 6 && as.rds[i].length; i++) {
                long n = as.rds[i].length;
                if (as.len + n > (long)sizeof as.got - 1)
                    n = (long)sizeof as.got - 1 - as.len;
                memcpy(as.got + as.len, as.rds[i].ptr, n);
                as.len += n;
                as.buffers++;
            }
            TCPiopb ret;
            memset(&ret, 0, sizeof ret);
            ret.csParam.receive.rdsPtr = (Ptr)as.rds;
            control(&ret, TCPRcvBfrReturn, as.st);
        } else if (r) {
            as.err = r;                         /* connectionClosing: all of it has come */
            as.step = 4;
        }
        if (as.step != 4) {               /* the next receive */
            memset(&as.pb, 0, sizeof as.pb);
            memset(as.rds, 0, sizeof as.rds);
            as.pb.csParam.receive.commandTimeoutValue = 10;
            as.pb.csParam.receive.rdsPtr = (Ptr)as.rds;
            as.pb.csParam.receive.rdsLength = 6;
            control_async(&as.pb, TCPNoCopyRcv, as.st);
            as.step = 3;
        }
    }
    if (as.step != 4)
        return;
    char s[256] = "Async: ";
    cat_line(s, as.got, as.len);
    cat(s, " (");
    cat_num(s, as.len);
    cat(s, " bytes in ");
    cat_num(s, as.buffers);
    cat(s, " lent buffers; ended ");
    cat_num(s, as.err);
    cat(s, "; ASR: ");
    cat_num(s, as.arrivals);
    cat(s, as.arrivals == 1 ? " arrival, " : " arrivals, ");
    cat_num(s, as.closings);
    cat(s, " closing; ");
    int mine = 0;
    for (int i = 0; i < ncompleted && i < 8; i++)
        mine += completed_pbs[i] == &as.pb;
    cat_num(s, mine);
    cat(s, mine == 1 ? " completion)" : " completions)");
    TCPiopb pb;
    memset(&pb, 0, sizeof pb);
    control(&pb, TCPClose, as.st);
    set_line(kAsync, s);
}

/* ---- 4: a server ---- */

static struct {
    StreamPtr st;
    TCPiopb pb;                                 /* the passive open, then the receives */
    int step;                                   /* 1 listening, 2 connected */
    long callers;
    char said[40];
    Boolean changed;
    OSErr err;
    rdsEntry rds[3];
    wdsEntry wds[4];
} sv;
static char server_buf[8192];

static void server_listen(void)
{
    memset(&sv.pb, 0, sizeof sv.pb);
    sv.pb.csParam.open.localPort = 7007;
    sv.err = control_async(&sv.pb, TCPPassiveOpen, sv.st);
    sv.step = 1;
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
    OSErr err;
    sv.st = ipp ? create(server_buf, sizeof server_buf, NULL, NULL, &err) : NULL;
    if (!sv.st) {
        sv.err = ipp ? err : notOpenErr;
        server_line();
        return;
    }
    server_listen();
    server_line();
}

static void server_poll(void)
{
    if (!sv.st || sv.err || sv.pb.ioResult > 0)
        return;
    OSErr r = sv.pb.ioResult;
    if (sv.step == 1 && r) {
        sv.err = r;
        server_line();
        return;
    }
    if (sv.step == 2) {
        if (r) {                                /* the caller closed: so does the server, and listens again */
            TCPiopb pb;
            memset(&pb, 0, sizeof pb);
            control(&pb, TCPClose, sv.st);
            sv.callers++;
            server_line();
            server_listen();
            return;
        }
        /* echo what came, straight from the lent buffers */
        int n = 0;
        for (; n < 2 && sv.rds[n].length; n++) {
            sv.wds[n].length = sv.rds[n].length;
            sv.wds[n].ptr = sv.rds[n].ptr;
        }
        sv.wds[n].length = 0;
        TCPiopb pb;
        memset(&pb, 0, sizeof pb);
        pb.csParam.send.wdsPtr = (Ptr)sv.wds;
        control(&pb, TCPSend, sv.st);
        long k = 0;
        while (k < sv.rds[0].length && k < (long)sizeof sv.said - 1 && sv.rds[0].ptr[k] != '\r' &&
               sv.rds[0].ptr[k] != '\n')
            k++;
        memcpy(sv.said, sv.rds[0].ptr, k);
        sv.said[k] = 0;
        memset(&pb, 0, sizeof pb);
        pb.csParam.receive.rdsPtr = (Ptr)sv.rds;
        control(&pb, TCPRcvBfrReturn, sv.st);
    }
    memset(&sv.pb, 0, sizeof sv.pb);
    memset(sv.rds, 0, sizeof sv.rds);
    sv.pb.csParam.receive.rdsPtr = (Ptr)sv.rds;
    sv.pb.csParam.receive.rdsLength = 2;
    control_async(&sv.pb, TCPNoCopyRcv, sv.st);
    sv.step = 2;
}

/* ---- 5: errors ---- */

static char err_buf[8192];

static void errors(void)
{
    char s[256] = "Errors: ";
    ip_addr ip;
    tcp_port port;
    OSErr err;
    if (!ipp || !target(&ip, &port)) {
        set_line(kErrors, "Errors: no driver or no address");
        return;
    }
    StreamPtr st = create(err_buf, sizeof err_buf, NULL, NULL, &err);
    TCPiopb pb;
    memset(&pb, 0, sizeof pb);
    pb.csParam.open.remoteHost = (ip & 0xFFFFFF00u) | 1;     /* the router, as such addresses usually are */
    pb.csParam.open.remotePort = 81;
    err = st ? control(&pb, TCPActiveOpen, st) : err;
    cat(s, "port 81 at ");
    cat_ip(s, pb.csParam.open.remoteHost);
    cat(s, ": ");
    cat_num(s, err);
    cat(s, err == openFailed ? " (openFailed)" : "");
    if (st)
        release(st);
    UDPiopb upb;
    memset(&upb, 0, sizeof upb);
    upb.ioCRefNum = ipp;
    upb.csCode = UDPCreate;                     /* no receive buffer */
    err = PBControlSync((ParmBlkPtr)&upb);
    cat(s, "; UDP with no buffer: ");
    cat_num(s, err);
    memset(&pb, 0, sizeof pb);
    err = control(&pb, TCPStatus, (StreamPtr)err_buf);
    cat(s, "; a bad stream: ");
    cat_num(s, err);
    set_line(kErrors, s);
}

/* ---- 6: UDP ---- */

static char udp_buf[2048];
static int udp_arrivals;

static pascal void udp_asr(StreamPtr s, unsigned short event, Ptr user, ICMPReport *icmp)
{
    (void)s, (void)user, (void)icmp;
    if (event == UDPDataArrival)
        udp_arrivals++;
}

static OSErr udp_call(UDPiopb *pb, short cs, StreamPtr s)
{
    pb->ioCRefNum = ipp;
    pb->csCode = cs;
    pb->udpStream = s;
    pb->ioCompletion = NULL;
    return PBControlSync((ParmBlkPtr)pb);
}

static void udp(void)
{
    static const char name[] = "relay.ninefold";
    char s[256] = "UDP: ";
    ip_addr ip, dns;
    tcp_port port;
    if (!ipp || !target(&ip, &port)) {
        set_line(kUDP, "UDP: no driver or no address");
        return;
    }
    dns = (ip & 0xFFFFFF00u) | 1;
    UDPiopb pb;
    memset(&pb, 0, sizeof pb);
    pb.csParam.create.rcvBuff = udp_buf;
    pb.csParam.create.rcvBuffLen = sizeof udp_buf;
    pb.csParam.create.notifyProc = NewUDPNotifyUPP(udp_asr);
    OSErr err = udp_call(&pb, UDPCreate, NULL);
    if (err) {
        cat(s, "UDPCreate ");
        cat_num(s, err);
        set_line(kUDP, s);
        return;
    }
    StreamPtr st = pb.udpStream;
    cat(s, "port ");
    cat_num(s, pb.csParam.create.localPort);
    /* a DNS question (RFC 1035): an A record for the name */
    unsigned char q[64];
    int n = 0;
    static const unsigned char head[12] = { 0x4E, 0x46, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0 };
    memcpy(q, head, 12);
    n = 12;
    for (const char *l = name; *l;) {
        const char *e = l;
        while (*e && *e != '.')
            e++;
        q[n++] = (unsigned char)(e - l);
        memcpy(q + n, l, (size_t)(e - l));
        n += (int)(e - l);
        l = *e ? e + 1 : e;
    }
    q[n++] = 0;
    q[n++] = 0, q[n++] = 1, q[n++] = 0, q[n++] = 1;
    wdsEntry wds[2] = { { (unsigned short)n, (Ptr)q }, { 0, NULL } };
    unsigned arrivals = udp_arrivals;
    memset(&pb, 0, sizeof pb);
    pb.csParam.send.remoteHost = dns;
    pb.csParam.send.remotePort = 53;
    pb.csParam.send.wdsPtr = (Ptr)wds;
    err = udp_call(&pb, UDPWrite, st);
    cat(s, " asked ");
    cat_ip(s, dns);
    cat(s, ":53 for ");
    cat(s, name);
    if (err) {
        cat(s, ": UDPWrite ");
        cat_num(s, err);
    } else {
        /* the notification routine hears of the answer before it is read */
        for (long i = 0; i < 5000 && udp_arrivals == arrivals; i++)
            SystemTask();
        memset(&pb, 0, sizeof pb);
        pb.csParam.receive.timeOut = 5;
        err = udp_call(&pb, UDPRead, st);
        if (err) {
            cat(s, ": UDPRead ");
            cat_num(s, err);
        } else {
            const unsigned char *a = (const unsigned char *)pb.csParam.receive.rcvBuff;
            unsigned short len = pb.csParam.receive.rcvBuffLen;
            cat(s, ", ");
            cat_ip(s, pb.csParam.receive.remoteHost);
            cat(s, " answered ");
            if (len >= n + 16 && a[0] == 0x4E && a[1] == 0x46 && (a[3] & 15) == 0 && a[7] >= 1)
                cat_ip(s, (ip_addr)a[len - 4] << 24 | (ip_addr)a[len - 3] << 16 | (ip_addr)a[len - 2] << 8 | a[len - 1]);
            else
                cat(s, "something else");
            cat(s, " (");
            cat_num(s, len);
            cat(s, " bytes, ");
            cat(s, pb.csParam.receive.rcvBuff >= udp_buf && pb.csParam.receive.rcvBuff < udp_buf + sizeof udp_buf
                       ? "in the stream's buffer)" : "elsewhere)");
            Ptr back = pb.csParam.receive.rcvBuff;
            memset(&pb, 0, sizeof pb);
            pb.csParam.receive.rcvBuff = back;
            err = udp_call(&pb, UDPBfrReturn, st);
            if (err) {
                cat(s, "; UDPBfrReturn ");
                cat_num(s, err);
            }
        }
    }
    cat(s, "; ASR ");
    cat_num(s, (long)(udp_arrivals - arrivals));
    memset(&pb, 0, sizeof pb);
    err = udp_call(&pb, UDPRelease, st);
    cat(s, err ? "; UDPRelease failed" : pb.csParam.create.rcvBuff == udp_buf ? "; released" : "; released, buffer?");
    set_line(kUDP, s);
}

/* ---- 7: the name resolver ---- */

static Handle dnr_code;

/* the 'dnrp' code is called as C calls a function: the selector, then
 * the arguments; from the PowerPC, through Mixed Mode with a procInfo
 * that says so (C, a 2-byte result, n 4-byte arguments) */
static OSErr dnr_call(long sel, long a, long b, long c, long d, int n)
{
#if defined(__m68k__)
    typedef OSErr (*dnr_fn)(long, long, long, long, long);
    (void)n;
    return ((dnr_fn)*dnr_code)(sel, a, b, c, d);
#else
    ProcInfoType info = 1 | 2 << 4;             /* kCStackBased, a 2-byte result */
    for (int i = 0; i <= n; i++)
        info |= 3UL << (6 + 2 * i);             /* the selector and n arguments, 4 bytes each */
    return (OSErr)CallUniversalProc((UniversalProcPtr)*dnr_code, info, sel, a, b, c, d);
#endif
}

static int dnr_answers;
static pascal void dnr_result(struct hostInfo *h, Ptr user)
{
    (void)h;
    if (user == (Ptr)&dnr_answers)
        dnr_answers++;
}

static void resolver(void)
{
    char s[256] = "Resolver: ";
    dnr_code = GetIndResource('dnrp', 1);
    if (!dnr_code) {
        set_line(kResolver, "Resolver: no 'dnrp' code");
        return;
    }
    DetachResource(dnr_code);
    HLock(dnr_code);
    OSErr err = dnr_call(OPENRESOLVER, 0, 0, 0, 0, 1);
    if (err) {
        cat(s, "OPENRESOLVER ");
        cat_num(s, err);
    } else {
        static struct hostInfo info;
        static ResultUPP upp;
        if (!upp)
            upp = NewResultUPP(dnr_result);
        int before = dnr_answers;
        memset(&info, 0, sizeof info);
        err = dnr_call(STRTOADDR, (long)"example.com", (long)&info, (long)upp, (long)&dnr_answers, 4);
        cat(s, "example.com: ");
        if (err == cacheFault) {
            cat(s, "cacheFault, ");
            for (long i = 0; i < 5000 && dnr_answers == before; i++)
                SystemTask();
            cat(s, "then ");
        }
        if (info.rtnCode == noErr) {
            cat_ip(s, info.addr[0]);
            cat(s, " as ");
            cat(s, info.cname);
        } else {
            cat_num(s, info.rtnCode);
        }
        cat(s, " (result routine ");
        cat_num(s, dnr_answers - before);
        cat(s, "); ");
        before = dnr_answers;
        memset(&info, 0, sizeof info);
        err = dnr_call(STRTOADDR, (long)"10.0.0.1", (long)&info, (long)upp, (long)&dnr_answers, 4);
        cat(s, "10.0.0.1: ");
        if (err == noErr && info.rtnCode == noErr)
            cat_ip(s, info.addr[0]);
        else
            cat_num(s, err);
        err = dnr_call(STRTOADDR, (long)"nowhere.invalid", (long)&info, (long)upp, (long)&dnr_answers, 4);
        cat(s, "; nowhere.invalid: ");
        cat_num(s, err);
        cat(s, dnr_answers == before ? " (both at once)" : " (a result routine call?)");
        char str[16];
        memset(str, 0, sizeof str);
        dnr_call(ADDRTOSTR, (long)0x0A000050, (long)str, 0, 0, 2);
        cat(s, "; ADDRTOSTR \"");
        cat(s, str);
        cat(s, "\"");
        err = dnr_call(CLOSERESOLVER, 0, 0, 0, 0, 0);
        cat(s, err ? "; CLOSERESOLVER failed" : "; closed");
    }
    HUnlock(dnr_code);
    DisposeHandle(dnr_code);
    dnr_code = NULL;
    set_line(kResolver, s);
}

static void run_all(void)
{
    driver();
    client_sync();
    client_async_start();
    errors();
    udp();
    resolver();
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu)
        set_line(kDriver, "Relay: MacTCP on Ninefold.");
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
    AppendMenu(apple, P("\pAbout Relay"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();
    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    run_all();
    server_start();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        client_async_poll();
        if (sv.changed)
            sv.changed = false, server_line();
        server_poll();
        if (!WaitNextEvent(everyEvent, &e, 10, NULL))
            continue;
        if (e.what == keyDown) {
            char ch = (char)(e.message & charCodeMask);
            if (e.modifiers & cmdKey) {
                do_menu(MenuKey(ch));
                continue;
            }
            if (ch == '\r' || ch == 3) {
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
            if (DialogSelect(&e, &which, &item) && which == dlg && item == kConnect)
                run_all();
        } else if (e.what == updateEvt) {
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
    if (as.st)
        release(as.st);
    if (sv.st)
        release(sv.st);
    DisposeDialog(dlg);
    return 0;
}
