/*
 * MacTCP's driver, ".IPP", for 68k applications (and PowerPC ones that
 * reach it through the same Device Manager calls). Included by
 * dispatch.c. Original code: the driver's interface is taken from the
 * Multiversal Interfaces' MacTCP definitions (MacTCP.yaml, written from
 * the MacTCP Programmer's Guide and checked against Apple's interfaces),
 * which give the parameter blocks, the csCodes, the result codes, the
 * notification events and the connection states. No Apple code.
 *
 * It is not MacTCP: the calls are answered by Ninefold's own TCP/IP stack
 * (src/net/net.c), as Open Transport's are for PowerPC applications.
 *
 * What there is: PBOpen of ".IPP" (a driver reference number, the same
 * every time); ipctlGetAddr; TCP streams (TCPCreate, TCPPassiveOpen,
 * TCPActiveOpen, TCPSend, TCPRcv, TCPNoCopyRcv, TCPRcvBfrReturn,
 * TCPClose, TCPAbort, TCPStatus, TCPRelease), synchronous or
 * asynchronous (PBControlAsync: ioResult is 1 until the call is done,
 * then the result, and the completion routine is called with A0 the
 * parameter block and D0 the result), and the notification routine
 * (ASR) for TCPDataArrival, TCPClosing and TCPTerminate.
 *
 * UDP (since 0.64): UDPCreate, UDPRead, UDPBfrReturn, UDPWrite and
 * UDPRelease, and the notification routine for UDPDataArrival. Those
 * sources number UDP's calls (20 to 29) but leave its parameter blocks
 * out; their fields, as used here, were checked against the MacTCP.h
 * Apple published (see sdk68k/include/MacTCP.h, which declares them).
 * What the calls do beyond that is Ninefold's reading, given in
 * docs/MAC68K.md: UDPRead's timeOut is in seconds and 0 waits for ever;
 * it lends one datagram at a time from the stream's buffer, in order,
 * until UDPBfrReturn gives it back; a datagram longer than the whole
 * buffer is cut to fit; there is no minimum buffer size.
 *
 * The name resolver (since 0.65): applications' resolver glue (dnr.c)
 * loads a 'dnrp' code resource and calls it as a C function with a
 * selector. Ninefold's System resources have one of its own
 * (tools/mksystem.py): it passes its caller's stack here, in a _Control
 * with Ninefold's csCode NF_DNR (below), and the answer comes back in
 * D0. The selectors and hostInfo's layout are those of the interfaces
 * dnr.c is used with; the behaviour is described in docs/MAC68K.md.
 *
 * What there isn't, because those sources leave it out: UDPMaxMTUSize,
 * UDPStatus and the multiport calls (27 to 29); TCPGlobalInfo
 * and TCPExtendedStat (their result blocks aren't either). Those calls
 * return controlErr. The TCPTerminate reason is given as 0: the table
 * of reasons isn't in the source. ICMP reports are not delivered.
 *
 * Asynchronous calls finish, and ASRs run, between slices of the
 * application's code: not at interrupt time.
 */

#ifdef HOST_TEST
#include <stdio.h>
#include <stdlib.h>
#endif

#define MACTCP_REFNUM (-65)                     /* unit 64 */
#define MACTCP_MAX 64                           /* streams a program can make (0.72: 16 was too few for PeerTalk) */
#define MACTCP_BUF 8192
#define MACTCP_PEND 32
#define MACTCP_MAGIC 0x4E665453u                /* 'NfTS': a stream */
#define MACTCP_UDP_MAX 1472                     /* the stack sends a datagram in one Ethernet frame */

enum {
    ipctlGetAddr_ = 15, UDPCreate_ = 20, UDPRead_ = 21, UDPBfrReturn_ = 22, UDPWrite_ = 23, UDPRelease_ = 24,
    TCPCreate_ = 30, TCPPassiveOpen_ = 31, TCPActiveOpen_ = 32, TCPSend_ = 34,
    TCPNoCopyRcv_ = 35, TCPRcvBfrReturn_ = 36, TCPRcv_ = 37, TCPClose_ = 38, TCPAbort_ = 39, TCPStatus_ = 40,
    TCPExtendedStat_ = 41, TCPRelease_ = 42, TCPGlobalInfo_ = 43,
};
enum {
    mtInProgress = 1, mtConnectionClosing = -23005, mtInvalidLength = -23006, mtConnectionExists = -23007,
    mtConnectionDoesntExist = -23008, mtInsufficientResources = -23009, mtInvalidStreamPtr = -23010,
    mtStreamAlreadyOpen = -23011, mtConnectionTerminated = -23012, mtInvalidBufPtr = -23013, mtInvalidRDS = -23014,
    mtOpenFailed = -23015, mtCommandTimeout = -23016, mtDuplicateSocket = -23017,
    mtControlErr = -17, mtBadUnitErr = -21,
};
enum { TCPClosing_ = 1, TCPTerminate_ = 3, TCPDataArrival_ = 4 };
enum { UDPDataArrival_ = 1 };
/* the resolver: Ninefold's csCode for its 'dnrp' code, the selectors,
 * the results, and struct hostInfo (rtnCode, cname[255], a filler byte,
 * addr[4]: 276 bytes) */
#define NF_DNR 0x4E44
enum { dnrOpen = 1, dnrClose = 2, dnrStrToAddr = 3, dnrAddrToStr = 4 };
enum {
    dnrNameSyntaxErr = -23041, dnrCacheFault = -23042, dnrNoResultProc = -23043, dnrNoNameServer = -23044,
    dnrAuthNameErr = -23045, dnrNoAnsErr = -23046, dnrErr = -23047, dnrOutOfMemory = -23048,
};
#define HI_CNAME 4
#define HI_ADDR 260
#define HI_SIZE 276
#define DNR_PEND 8
/* the parameter block: the header, then csParam at 32 */
#define MT_COMPLETION 12
#define MT_RESULT 16
#define MT_CSCODE 26
#define MT_STREAM 28
#define MT_CS 32

struct mt_stream {
    uint32_t ptr;                       /* the StreamPtr the application has; 0: a free slot */
    uint32_t rcvbuf, rcvlen;            /* its receive buffer: TCPNoCopyRcv lends parts of it */
    uint32_t asr, user;                 /* the notification routine, its userDataPtr */
    int h, listen;                      /* the stack's connection, and listener (a passive open); -1 */
    uint32_t rip;
    uint16_t rport, lport;
    bool open;                          /* a connection is open, or being opened */
    bool connected, eof, closed_sent, terminated;
    int err;                            /* why it ended: an E_ code */
    uint8_t buf[MACTCP_BUF];            /* received, not yet given to the application */
    uint32_t blen;
    uint32_t lent, lends;               /* TCPNoCopyRcv: bytes of rcvbuf lent, buffers out */
    bool told_data, told_closing, told_term;
    bool udp;                           /* a UDP stream: h is the stack's socket */
    bool dgram;                         /* a datagram is waiting in buf (blen bytes, from rip:rport) */
};

struct mac68k_tcp {
    struct mt_stream s[MACTCP_MAX];
    struct { uint32_t pb; uint64_t deadline; } pend[MACTCP_PEND];   /* asynchronous calls not yet done */
    int npend;
    bool polling;
    struct { uint32_t pb, done; } sent[MACTCP_PEND];    /* TCPSend: how much of each has gone */
    uint16_t next_port;
    uint64_t last_poll;
    unsigned skipped;
    uint32_t calls, streams;
    struct { uint32_t info, proc, user; char name[64]; } dnr[DNR_PEND];
    bool in_call;                       /* telling what happened at the end of a call to the driver */    /* StrToAddr still asking */
};

static struct mac68k_tcp *mt_of(struct mac68k_app *app)
{
    if (app->tcp)
        return app->tcp;
#ifdef HOST_TEST
    struct mac68k_tcp *T = malloc(sizeof *T);
#else
    struct mac68k_tcp *T = kmalloc(sizeof *T);
#endif
    if (!T)
        return NULL;
    memset(T, 0, sizeof *T);
    for (int i = 0; i < MACTCP_MAX; i++)
        T->s[i].h = T->s[i].listen = -1;
    T->next_port = 49152;
    app->tcp = T;
    return T;
}

static void mt_drop(struct mt_stream *s)
{
    if (s->udp) {
        if (s->h >= 0)
            udp_close(s->h);
        s->h = -1;
        s->dgram = false;
        return;
    }
    if (s->listen >= 0)
        tcp_close(s->listen);
    if (s->h >= 0)
        tcp_abort(s->h);
    s->h = s->listen = -1;
    s->open = s->connected = false;
}

/* When the application is unloaded: its connections are closed. */
static void mt_free(struct mac68k_app *app)
{
    struct mac68k_tcp *T = app->tcp;
    if (!T)
        return;
    for (int i = 0; i < MACTCP_MAX; i++)
        if (T->s[i].ptr)
            mt_drop(&T->s[i]);
#ifndef HOST_TEST
    if (T->streams)
        kprintf("mac68k: MacTCP: %u streams, %u calls\n", T->streams, T->calls);
    kfree(T);
#else
    free(T);
#endif
    app->tcp = NULL;
}

static struct mt_stream *mt_stream_of(struct mac68k_tcp *T, uint32_t ptr)
{
    if (!T || !ptr || !ok_range(ptr, 8) || rd32(ptr) != MACTCP_MAGIC)
        return NULL;
    uint32_t i = rd32(ptr + 4);
    return i < MACTCP_MAX && T->s[i].ptr == ptr ? &T->s[i] : NULL;
}

/* MacTCP's connection states are the stack's, numbered in twos. */
static uint8_t mt_state(struct mt_stream *s)
{
    if (s->listen >= 0)
        return 2;                                   /* listen */
    if (s->h < 0)
        return 0;
    static const uint8_t m[] = { 0, 2, 6, 4, 8, 10, 12, 14, 16, 18, 20 };
    enum tcp_state t = tcp_state(s->h);
    return (unsigned)t < sizeof m ? m[t] : 0;
}

/* Brings a stream up to date with the network. */
static void mt_fill(struct mt_stream *s)
{
    if (s->udp) {                                   /* the next datagram, if none is waiting */
        if (s->h >= 0 && !s->dgram) {
            int n = udp_recv(s->h, s->buf, MACTCP_BUF, &s->rip, &s->rport);
            if (n >= 0) {
                s->blen = (uint32_t)n;
                s->dgram = true;
            }
        }
        return;
    }
    if (s->listen >= 0) {                           /* a passive open: someone calling? */
        int c = tcp_accept(s->listen);
        if (c >= 0) {
            tcp_close(s->listen);
            s->listen = -1;
            s->h = c;
            s->connected = true;
            tcp_peer(c, &s->rip, &s->rport);
        }
        return;
    }
    if (s->h < 0 || s->terminated)
        return;
    enum tcp_state t = tcp_state(s->h);
    if (!s->connected) {
        if (t == TCP_CLOSED) {
            s->err = tcp_error(s->h) ? tcp_error(s->h) : E_CONNREFUSED;
            s->terminated = true;
            return;
        }
        if (t == TCP_SYN_SENT || t == TCP_SYN_RCVD)
            return;
        s->connected = true;
        tcp_peer(s->h, &s->rip, &s->rport);
    }
    while (!s->eof && s->blen < MACTCP_BUF) {
        int n = tcp_recv(s->h, s->buf + s->blen, MACTCP_BUF - s->blen);
        if (n > 0) {
            s->blen += (uint32_t)n;
        } else if (n == 0) {
            s->eof = true;
        } else {
            if (n != E_AGAIN || tcp_state(s->h) == TCP_CLOSED) {
                s->err = n != E_AGAIN ? n : tcp_error(s->h);
                s->terminated = true;
            }
            break;
        }
    }
    if (s->eof && s->closed_sent && !s->blen && tcp_state(s->h) == TCP_CLOSED)
        s->terminated = true;                       /* both sides have closed */
}

/* ---- the parameter blocks ---- */

static uint32_t *mt_progress(struct mac68k_tcp *T, uint32_t pb)
{
    for (int i = 0; i < MACTCP_PEND; i++)
        if (T->sent[i].pb == pb)
            return &T->sent[i].done;
    for (int i = 0; i < MACTCP_PEND; i++)
        if (!T->sent[i].pb) {
            T->sent[i].pb = pb;
            T->sent[i].done = 0;
            return &T->sent[i].done;
        }
    return NULL;
}
static void mt_progress_end(struct mac68k_tcp *T, uint32_t pb)
{
    for (int i = 0; i < MACTCP_PEND; i++)
        if (T->sent[i].pb == pb)
            T->sent[i].pb = 0;
}

static uint32_t mt_cs32(uint32_t pb, uint32_t off) { return rd32(pb + MT_CS + off); }
static uint16_t mt_cs16(uint32_t pb, uint32_t off) { return rd16(pb + MT_CS + off); }

/* Tries to do the call; true when it is done, with *res its result. */
static bool mt_try(struct mac68k_app *app, struct mac68k_tcp *T, uint32_t pb, int16_t *res)
{
    (void)app;
    int16_t cs = (int16_t)rd16(pb + MT_CSCODE);
    struct mt_stream *s = mt_stream_of(T, rd32(pb + MT_STREAM));
    if (!s || s->udp != (cs >= UDPCreate_ && cs <= UDPRelease_)) {
        *res = mtInvalidStreamPtr;
        return true;
    }
    mt_fill(s);
    switch (cs) {
    case UDPRead_: {
        if (s->h < 0) {
            *res = mtConnectionDoesntExist;
            return true;
        }
        if (!s->dgram)
            return false;
        /* lent from the stream's buffer, after what is already out; all
         * of it if nothing is out (cut to fit if it is longer) */
        uint32_t room = s->rcvlen > s->lent ? s->rcvlen - s->lent : 0, n = s->blen;
        if (n > room) {
            if (s->lends)
                return false;                       /* wait for buffers back */
            n = s->rcvlen;
        }
        if (n > 0xFFFF)
            n = 0xFFFF;
        uint32_t at = s->rcvbuf + s->lent;
        memcpy(G(at), s->buf, n);
        s->lent += n;
        s->lends++;
        s->dgram = false;
        s->told_data = false;                       /* the next arrival is news */
        wr32(pb + MT_CS + 2, s->rip);               /* remoteHost */
        wr16(pb + MT_CS + 6, s->rport);             /* remotePort */
        wr32(pb + MT_CS + 8, at);                   /* rcvBuff */
        wr16(pb + MT_CS + 12, (uint16_t)n);         /* rcvBuffLen */
        wr16(pb + MT_CS + 14, 0);                   /* secondTimeStamp */
        *res = 0;
        return true;
    }
    case TCPPassiveOpen_:
    case TCPActiveOpen_:
        if (s->terminated) {
            *res = mtOpenFailed;
            s->open = false;
            return true;
        }
        if (!s->connected)
            return false;
        {
            struct net_config c;
            net_get_config(&c);
            wr32(pb + MT_CS + 4, s->rip);           /* remoteHost */
            wr16(pb + MT_CS + 8, s->rport);         /* remotePort */
            wr32(pb + MT_CS + 10, c.ip);            /* localHost */
            wr16(pb + MT_CS + 14, s->lport);        /* localPort */
        }
        *res = 0;
        return true;
    case TCPSend_: {
        if (s->terminated) {
            *res = mtConnectionTerminated;
            return true;
        }
        if (!s->connected) {
            *res = mtConnectionDoesntExist;
            return true;
        }
        if (s->closed_sent) {
            *res = mtConnectionClosing;
            return true;
        }
        /* the write data structure: (length, pointer) pairs to a zero
         * length. How much of it has gone is kept here, not in it: the
         * application may use the same one again. */
        uint32_t *done = mt_progress(T, pb);
        if (!done) {
            *res = mtInsufficientResources;
            return true;
        }
        uint32_t wds = mt_cs32(pb, 6), skip = *done;
        for (int i = 0; i < 64; i++, wds += 6) {
            if (!ok_range(wds, 6)) {
                mt_progress_end(T, pb);
                *res = mtInvalidRDS;
                return true;
            }
            uint32_t len = rd16(wds), at = rd32(wds + 2);
            if (!len) {
                mt_progress_end(T, pb);
                *res = 0;
                return true;
            }
            if (!ok_range(at, len)) {
                mt_progress_end(T, pb);
                *res = mtInvalidBufPtr;
                return true;
            }
            if (skip >= len) {
                skip -= len;
                continue;
            }
            while (skip < len) {
                int r = tcp_send(s->h, G(at + skip), len - skip);
                if (r == E_AGAIN)
                    return false;
                if (r <= 0) {
                    mt_progress_end(T, pb);
                    s->err = r;
                    s->terminated = true;
                    *res = mtConnectionTerminated;
                    return true;
                }
                skip += (uint32_t)r;
                *done += (uint32_t)r;
            }
            skip = 0;
        }
        mt_progress_end(T, pb);
        *res = mtInvalidRDS;
        return true;
    }
    case TCPRcv_:
    case TCPNoCopyRcv_: {
        if (!s->blen) {
            if (s->terminated)
                *res = mtConnectionTerminated;
            else if (s->eof)
                *res = mtConnectionClosing;
            else if (!s->connected && s->listen < 0 && s->h < 0)
                *res = mtConnectionDoesntExist;
            else
                return false;
            return true;
        }
        wr8(pb + MT_CS + 1, 0);                     /* markFlag */
        wr8(pb + MT_CS + 2, 0);                     /* urgentFlag */
        if (cs == TCPRcv_) {
            uint32_t buf = mt_cs32(pb, 4), cap = mt_cs16(pb, 8), n = s->blen < cap ? s->blen : cap;
            if (!n || !ok_range(buf, n)) {
                *res = !n ? mtInvalidLength : mtInvalidBufPtr;
                return true;
            }
            memcpy(G(buf), s->buf, n);
            memmove(s->buf, s->buf + n, s->blen - n);
            s->blen -= n;
            wr16(pb + MT_CS + 8, (uint16_t)n);
        } else {
            /* lends a part of the stream's receive buffer: one entry,
             * and a zero length after it if there is room */
            uint32_t rds = mt_cs32(pb, 10), slots = mt_cs16(pb, 14);
            if (!slots || !ok_range(rds, 6 * slots)) {
                *res = mtInvalidRDS;
                return true;
            }
            uint32_t room = s->rcvlen > s->lent ? s->rcvlen - s->lent : 0, n = s->blen < room ? s->blen : room;
            if (n > 0xFFFF)
                n = 0xFFFF;
            if (!n)
                return false;                       /* everything is lent: wait for it back */
            uint32_t at = s->rcvbuf + s->lent;
            memcpy(G(at), s->buf, n);
            memmove(s->buf, s->buf + n, s->blen - n);
            s->blen -= n;
            s->lent += n;
            s->lends++;
            wr16(rds, (uint16_t)n);
            wr32(rds + 2, at);
            if (slots > 1)
                wr16(rds + 6, 0), wr32(rds + 8, 0);
        }
        if (!s->blen)
            s->told_data = false;                   /* the next arrival is news */
        *res = 0;
        return true;
    }
    }
    *res = mtControlErr;
    return true;
}

/* The completion of an asynchronous call: ioResult, then its routine. */
static void mt_complete(struct mac68k_app *app, uint32_t pb, int16_t res)
{
    wr16(pb + MT_RESULT, (uint16_t)res);
#ifdef HOST_TEST
#endif
    uint32_t proc = rd32(pb + MT_COMPLETION);
    if (proc && ok_range(proc, 2)) {
        /* A0 and D0 for routines written to the Device Manager's
         * convention; the block is also pushed on the stack, for routines
         * declared in C as taking it (the TCPIOCompletionProcPtr of
         * Apple's later MacTCP.h). Either kind ignores the other, and the
         * stack is put back afterwards. */
        struct regs68 r;
        memcpy(r.r, app->cpu.d, 32);
        memcpy(r.r + 8, app->cpu.a, 32);
        r.r[8] = pb, r.r[0] = (uint32_t)(int32_t)res;
        uint32_t arg = pb;
        uint8_t size = 4;
        call68k_with(app, proc, 0, &arg, &size, 1, &r);
    }
}

static void mt_asr(struct mac68k_app *app, struct mt_stream *s, uint16_t event)
{
    if (!s->asr || !ok_range(s->asr, 2))
        return;
    if (s->udp) {                               /* UDP's has no terminReason */
        uint32_t args[4] = { s->ptr, event, s->user, 0 };
        static const uint8_t sizes[4] = { 4, 2, 4, 4 };
        call68k(app, s->asr, 0, args, sizes, 4);
        return;
    }
    uint32_t args[5] = { s->ptr, event, s->user, 0, 0 };   /* terminReason 0; no ICMP report */
    static const uint8_t sizes[5] = { 4, 2, 4, 2, 4 };
    call68k(app, s->asr, 0, args, sizes, 5);
}

/* ---- the name resolver ---- */

static int16_t dnr_result(int r)
{
    return r == 0 ? 0 : r == E_NOENT ? dnrAuthNameErr : r == E_TIMEOUT ? dnrNoAnsErr
         : r == E_NETDOWN ? dnrNoNameServer : r == E_INVAL ? dnrNameSyntaxErr : dnrErr;
}

/* a hostInfo filled in: the result, the name, the address */
static void dnr_fill(uint32_t info, const char *name, int16_t res, uint32_t ip)
{
    memset(G(info), 0, HI_SIZE);
    wr32(info, (uint32_t)(int32_t)res);
    size_t n = strlen(name);
    if (n > 254)
        n = 254;
    memcpy(G(info + HI_CNAME), name, n);
    if (!res)
        wr32(info + HI_ADDR, ip);
}

/* StrToAddr's answers that came: the result routine, a Pascal routine
 * (hostInfo *, userDataPtr), is called with each */
static void dnr_poll(struct mac68k_app *app, struct mac68k_tcp *T)
{
    if (T->in_call)
        return;                                 /* not as a call returns: StrToAddr returns before its answer */
    for (int i = 0; i < DNR_PEND && !app->done; i++) {
        if (!T->dnr[i].info)
            continue;
        uint32_t ip = 0;
        int r = dns_lookup(T->dnr[i].name, &ip);
        if (r == E_AGAIN)
            continue;
        uint32_t info = T->dnr[i].info, args[2] = { info, T->dnr[i].user };
        uint32_t proc = T->dnr[i].proc;
        if (ok_range(info, HI_SIZE))
            dnr_fill(info, T->dnr[i].name, dnr_result(r), ip);
        T->dnr[i].info = 0;
        static const uint8_t sizes[2] = { 4, 4 };
        if (ok_range(proc, 2))
            call68k(app, proc, 0, args, sizes, 2);
    }
}

/* a call to the 'dnrp' code: a is its stack (the return address, then
 * the selector and the arguments, as C passes them) */
static int16_t dnr_call(struct mac68k_app *app, struct mac68k_tcp *T, uint32_t a)
{
    (void)app;
    if (!ok_range(a, 24))
        return dnrErr;
    uint32_t sel = rd32(a + 4);
    switch (sel) {
    case dnrOpen:                               /* (selector, hosts file name): Ninefold has no hosts file */
        return 0;
    case dnrClose:                              /* answers still to come are not given */
        memset(T->dnr, 0, sizeof T->dnr);
        return 0;
    case dnrAddrToStr: {                        /* (selector, address, char *): dotted, NUL-ended */
        uint32_t ip = rd32(a + 8), out = rd32(a + 12);
        char buf[16];
        int k = 0;
        for (int part = 3; part >= 0; part--) {
            unsigned v = ip >> (8 * part) & 255;
            if (v >= 100)
                buf[k++] = (char)('0' + v / 100);
            if (v >= 10)
                buf[k++] = (char)('0' + v / 10 % 10);
            buf[k++] = (char)('0' + v % 10);
            if (part)
                buf[k++] = '.';
        }
        buf[k] = 0;
        if (!ok_range(out, strlen(buf) + 1))
            return dnrErr;
        memcpy(G(out), buf, strlen(buf) + 1);
        return 0;
    }
    case dnrStrToAddr: {                        /* (selector, name, hostInfo *, result routine, user data) */
        uint32_t name = rd32(a + 8), info = rd32(a + 12), proc = rd32(a + 16), user = rd32(a + 20);
        if (!ok_range(info, HI_SIZE))
            return dnrErr;
        char nm[256];
        int n = 0;
        while (n < 255 && ok_range(name + (uint32_t)n, 1) && rd8(name + (uint32_t)n))
            nm[n] = (char)rd8(name + (uint32_t)n), n++;
        nm[n] = 0;
        while (n > 0 && nm[n - 1] == '.')
            nm[--n] = 0;                        /* "host.example.com." names the same host */
        if (n == 0 || n >= 64) {
            dnr_fill(info, nm, dnrNameSyntaxErr, 0);
            return dnrNameSyntaxErr;
        }
        uint32_t ip = 0;
        int r = dns_lookup(nm, &ip);
        if (r != E_AGAIN) {                     /* known at once: no result routine */
            dnr_fill(info, nm, dnr_result(r), ip);
            return dnr_result(r);
        }
        if (!proc)
            return dnrNoResultProc;
        int i = 0;
        while (i < DNR_PEND && T->dnr[i].info)
            i++;
        if (i == DNR_PEND)
            return dnrOutOfMemory;
        T->dnr[i].info = info, T->dnr[i].proc = proc, T->dnr[i].user = user;
        memcpy(T->dnr[i].name, nm, (size_t)n + 1);
        dnr_fill(info, nm, dnrCacheFault, 0);
        return dnrCacheFault;                   /* asking: the result routine is called with the answer */
    }
    default:                                    /* EnumCache, AddrToName, HInfo, MXInfo */
        return dnrErr;
    }
}

/* The ASRs: data come with no receive waiting for them, the other side
 * closing, the connection ended. MacTCP called them at interrupt time,
 * as things happened; here it is between slices, and at the end of each
 * call to the driver, so that an application hears of a close before
 * the call that tells it the same. */
static void mt_notify(struct mac68k_app *app, struct mac68k_tcp *T)
{
    dnr_poll(app, T);
    for (int i = 0; i < MACTCP_MAX && !app->done; i++) {
        struct mt_stream *s = &T->s[i];
        if (!s->ptr || !s->asr)
            continue;
        mt_fill(s);
        if (s->udp) {
            if (s->dgram && !s->told_data) {
                s->told_data = true;
                mt_asr(app, s, UDPDataArrival_);
            }
            continue;
        }
        if (s->blen && !s->told_data) {
            s->told_data = true;
            mt_asr(app, s, TCPDataArrival_);
        }
        if (s->eof && !s->told_closing && s->ptr) {
            s->told_closing = true;
            mt_asr(app, s, TCPClosing_);
        }
        if (s->terminated && !s->told_term && s->ptr) {
            s->told_term = true;
            mt_asr(app, s, TCPTerminate_);
        }
    }
}

/* Between slices: asynchronous calls that can finish, and the ASRs. */
static void mt_poll(struct mac68k_app *app, bool now)
{
    struct mac68k_tcp *T = app->tcp;
    if (!T || T->polling || app->done || app->depth)
        return;
    uint64_t t = em_hooks.now_us ? em_hooks.now_us() : 0;
    if (!now && t - T->last_poll < 1000 && ++T->skipped < 64)
        return;                                 /* at most every millisecond, or 64 turns if the clock is still */
    T->last_poll = t;
    T->skipped = 0;
    T->polling = true;
    mt_notify(app, T);                          /* what happened since: before the calls that tell the same */
    for (int i = 0; i < T->npend && !app->done;) {
        uint32_t pb = T->pend[i].pb;
        int16_t res;
        bool done = mt_try(app, T, pb, &res);
        if (!done && T->pend[i].deadline && t >= T->pend[i].deadline)
            done = true, res = mtCommandTimeout;
        if (!done) {
            i++;
            continue;
        }
        memmove(&T->pend[i], &T->pend[i + 1], sizeof T->pend[0] * (size_t)(T->npend - i - 1));
        T->npend--;
        mt_complete(app, pb, res);
    }
    mt_notify(app, T);
    T->polling = false;
}

/* One turn of a synchronous call's wait. */
static bool mt_sleep(struct mac68k_app *app, int turn)
{
    if (app->done)
        return false;
#ifdef HOST_TEST
    return turn < 100000;                       /* the test's network moves on as it is asked */
#else
    (void)turn;
    if (em_hooks.wait)
        em_hooks.wait(10000);
    mac68k_current = app;
    return !app->done;
#endif
}

/* A stream takes a new connection once its last one is over: ended, or
 * closed by both sides. */
static bool mt_busy(struct mt_stream *s)
{
    mt_fill(s);
    if (!s->open || s->terminated)
        return false;
    if (s->closed_sent && s->eof && !s->blen) {
        if (s->h >= 0)
            tcp_close(s->h);                    /* done with: the stack finishes it */
        s->h = -1;
        return false;
    }
    return true;
}

static int16_t mt_start(struct mac68k_app *app, struct mac68k_tcp *T, struct mt_stream *s, uint32_t pb, int16_t cs)
{
    (void)app;
    switch (cs) {
    case TCPPassiveOpen_: {
        if (mt_busy(s))
            return mtConnectionExists;
        uint16_t port = mt_cs16(pb, 14);
        if (!port)
            port = T->next_port++;
        int l = tcp_listen(port);
        if (l < 0)
            return l == E_BUSY ? mtDuplicateSocket : mtInsufficientResources;
        mt_drop(s);
        s->listen = l;
        s->lport = port;
        s->open = true;
        s->connected = s->eof = s->closed_sent = s->terminated = false;
        s->told_data = s->told_closing = s->told_term = false;
        s->blen = 0;
        wr16(pb + MT_CS + 14, port);
        return mtInProgress;
    }
    case TCPActiveOpen_: {
        if (mt_busy(s))
            return mtConnectionExists;
        uint32_t ip = mt_cs32(pb, 4);
        uint16_t port = mt_cs16(pb, 8);
        if (!ip || !port)
            return mtOpenFailed;
        mt_drop(s);
        s->open = true;
        s->connected = s->eof = s->closed_sent = s->terminated = false;
        s->told_data = s->told_closing = s->told_term = false;
        s->blen = 0;
        s->rip = ip;
        s->rport = port;
        s->lport = T->next_port++;
        s->h = tcp_connect(ip, port);
        if (s->h < 0) {
            s->err = s->h;
            s->h = -1;
            s->terminated = true;
        }
        return mtInProgress;
    }
    case TCPSend_: case TCPRcv_: case TCPNoCopyRcv_: case UDPRead_:
        return mtInProgress;
    }
    return mtControlErr;
}

/* A Control call on the driver: the result, or mtInProgress for a call
 * that must wait (which the caller queues or waits for). */
static int16_t mt_control(struct mac68k_app *app, struct mac68k_tcp *T, uint32_t pb)
{
    int16_t cs = (int16_t)rd16(pb + MT_CSCODE);
    if (cs == ipctlGetAddr_) {
        struct net_config c;
        net_get_config(&c);
        wr32(pb + 28, net_ready() ? c.ip : 0);
        wr32(pb + 32, net_ready() ? c.mask : 0);
        return 0;
    }
    if (cs == NF_DNR)
        return dnr_call(app, T, rd32(pb + 28));
    bool udp = cs >= UDPCreate_ && cs <= UDPRelease_;
    if (!udp && (cs < TCPCreate_ || cs > TCPGlobalInfo_ || cs == TCPExtendedStat_ || cs == TCPGlobalInfo_))
        return mtControlErr;                    /* what the sources don't describe */
    if (!ok_range(pb, 102))
        return mtInvalidBufPtr;
    if (cs == UDPCreate_) {
        uint32_t buf = mt_cs32(pb, 0), len = mt_cs32(pb, 4);
        if (!buf || !len || !ok_range(buf, len))
            return mtInvalidBufPtr;
        int i = 0;
        while (i < MACTCP_MAX && T->s[i].ptr)
            i++;
        if (i == MACTCP_MAX)
            return mtInsufficientResources;
        uint16_t port = mt_cs16(pb, 12);
        if (!port)
            port = T->next_port++;
        int h = udp_open(port);
        if (h < 0)
            return h == E_BUSY ? mtDuplicateSocket : mtInsufficientResources;
        Ptr p = NewPtrClear(8);
        if (!p) {
            udp_close(h);
            return mtInsufficientResources;
        }
        wr32(p, MACTCP_MAGIC);
        wr32(p + 4, (uint32_t)i);
        struct mt_stream *s = &T->s[i];
        memset(s, 0, sizeof *s);
        s->ptr = p;
        s->udp = true;
        s->h = h;
        s->listen = -1;
        s->lport = port;
        s->rcvbuf = buf;
        s->rcvlen = len;
        s->asr = mt_cs32(pb, 8);
        s->user = mt_cs32(pb, 14);
        wr16(pb + MT_CS + 12, port);            /* localPort */
        wr32(pb + MT_STREAM, p);
        T->streams++;
        return 0;
    }
    if (cs == TCPCreate_) {
        uint32_t buf = mt_cs32(pb, 0), len = mt_cs32(pb, 4);
        if (!buf || !ok_range(buf, len))
            return mtInvalidBufPtr;
        if (len < 4096)
            return mtInvalidLength;             /* MacTCP asks for at least 4K */
        int i = 0;
        while (i < MACTCP_MAX && T->s[i].ptr)
            i++;
        Ptr p = i < MACTCP_MAX ? NewPtrClear(8) : 0;
        if (!p)
            return mtInsufficientResources;
        wr32(p, MACTCP_MAGIC);
        wr32(p + 4, (uint32_t)i);
        struct mt_stream *s = &T->s[i];
        memset(s, 0, sizeof *s);
        s->ptr = p;
        s->h = s->listen = -1;
        s->rcvbuf = buf;
        s->rcvlen = len;
        s->asr = mt_cs32(pb, 8);
        s->user = mt_cs32(pb, 12);
        wr32(pb + MT_STREAM, p);
        T->streams++;
        return 0;
    }
    struct mt_stream *s = mt_stream_of(T, rd32(pb + MT_STREAM));
    if (!s || s->udp != udp)
        return mtInvalidStreamPtr;              /* none, or a TCP call on a UDP stream (or the other way) */
    switch (cs) {
    case UDPWrite_: {
        /* the datagram, gathered from the write data structure */
        static uint8_t out[MACTCP_UDP_MAX];
        uint32_t ip = mt_cs32(pb, 2), wds = mt_cs32(pb, 8), n = 0;
        uint16_t port = mt_cs16(pb, 6);
        if (!ip || !port)
            return mtInvalidBufPtr;
        for (int i = 0;; i++, wds += 6) {
            if (i == 64 || !ok_range(wds, 6))
                return mtInvalidRDS;
            uint32_t len = rd16(wds), at = rd32(wds + 2);
            if (!len)
                break;
            if (!ok_range(at, len))
                return mtInvalidBufPtr;
            if (n + len > MACTCP_UDP_MAX)
                return mtInvalidLength;
            memcpy(out + n, G(at), len);
            n += len;
        }
        int r = udp_send(s->h, ip, port, out, n);
        return r < 0 ? mtInsufficientResources : 0;
    }
    case UDPBfrReturn_:
        if (s->lends)
            s->lends--;
        if (!s->lends)
            s->lent = 0;                        /* all back: lend from the start again */
        return 0;
    case TCPRcvBfrReturn_: {
        uint32_t rds = mt_cs32(pb, 10);
        for (int i = 0; i < 64 && ok_range(rds, 6) && rd16(rds); i++, rds += 6)
            if (s->lends)
                s->lends--;
        if (!s->lends)
            s->lent = 0;                        /* all back: lend from the start again */
        return 0;
    }
    case TCPClose_:
        mt_fill(s);
        if (s->terminated)
            return mtConnectionTerminated;
        if (!s->connected)
            return mtConnectionDoesntExist;
        if (s->closed_sent)
            return mtConnectionClosing;
        tcp_shutdown(s->h);                     /* a half close: it can still receive */
        s->closed_sent = true;
        return 0;
    case TCPAbort_:
        if (!s->open)
            return mtConnectionDoesntExist;
        mt_drop(s);
        s->blen = 0;
        return 0;
    case TCPStatus_: {
        mt_fill(s);
        if (!s->open || s->terminated)
            return mtConnectionDoesntExist;
        struct net_config c;
        net_get_config(&c);
        memset(G(pb + MT_CS), 0, 70);
        wr32(pb + MT_CS + 6, s->rip);
        wr16(pb + MT_CS + 10, s->rport);
        wr32(pb + MT_CS + 12, c.ip);
        wr16(pb + MT_CS + 16, s->lport);
        wr8(pb + MT_CS + 20, mt_state(s));
        wr16(pb + MT_CS + 22, 8192);            /* sendWindow */
        wr16(pb + MT_CS + 24, (uint16_t)(MACTCP_BUF - s->blen));
        wr16(pb + MT_CS + 26, s->h >= 0 ? (uint16_t)tcp_unsent(s->h) : 0);
        wr16(pb + MT_CS + 28, (uint16_t)s->blen);
        wr32(pb + MT_CS + 58, 1460);            /* sendMaxSegSize */
        return 0;
    }
    case TCPRelease_:
    case UDPRelease_: {                         /* the buffer comes back where it was given */
        mt_drop(s);
        /* the calls still waiting on it end */
        for (int i = 0; i < T->npend;) {
            if (rd32(T->pend[i].pb + MT_STREAM) != s->ptr) {
                i++;
                continue;
            }
            uint32_t p = T->pend[i].pb;
            memmove(&T->pend[i], &T->pend[i + 1], sizeof T->pend[0] * (size_t)(T->npend - i - 1));
            T->npend--;
            mt_complete(app, p, mtConnectionTerminated);
        }
        wr32(pb + MT_CS + 0, s->rcvbuf);
        wr32(pb + MT_CS + 4, s->rcvlen);
        uint32_t p = s->ptr;
        s->ptr = 0;
        wr32(p, 0);
        DisposePtr(p);
        return 0;
    }
    }
    int16_t r = mt_start(app, T, s, pb, cs);
    if (r != mtInProgress)
        return r;
    int16_t res;
    if (mt_try(app, T, pb, &res))
        return res;
    return mtInProgress;
}

/* the driver's part of _Open, _Close and _Control: true if it was the driver's */
static bool mt_trap(struct mac68k_app *app, uint16_t w, uint32_t pb)
{
    struct m68k_cpu *c = &app->cpu;
    uint16_t n = w & 0xff;
    bool async = (w & 0x400) != 0;
    if (n == 0x00) {                            /* _Open: is it ".IPP"? */
        uint32_t name = ok_range(pb, 28) ? rd32(pb + 18) : 0;
        if (!name || !ok_range(name, 5) || rd8(name) != 4 || memcmp(G(name + 1), ".IPP", 4))
            return false;
        wr16(pb + 24, (uint16_t)MACTCP_REFNUM);
        wr16(pb + MT_RESULT, 0);
        set_d0(c, 0);
        return true;
    }
    if (!ok_range(pb, 28) || (int16_t)rd16(pb + 24) != MACTCP_REFNUM) {
        if (n == 0x04) {                        /* _Control on a driver Ninefold doesn't have */
            wr16(pb + MT_RESULT, (uint16_t)mtBadUnitErr);
            set_d0(c, mtBadUnitErr);
            return true;
        }
        return false;
    }
    if (n == 0x01) {                            /* _Close: it stays open for the others */
        wr16(pb + MT_RESULT, 0);
        set_d0(c, 0);
        return true;
    }
    if (n != 0x04)
        return false;
    struct mac68k_tcp *T = mt_of(app);
    if (!T) {
        set_d0(c, mtInsufficientResources);
        return true;
    }
    T->calls++;
    int16_t r = mt_control(app, T, pb);
    if (r == mtInProgress) {
        /* commandTimeoutValue (seconds, 0: none) for TCP's receives;
         * UDPRead's timeOut, a word of seconds (0: none) */
        int16_t cs = (int16_t)rd16(pb + MT_CSCODE);
        uint32_t secs = cs == TCPRcv_ || cs == TCPNoCopyRcv_ ? rd8(pb + MT_CS) : cs == UDPRead_ ? rd16(pb + MT_CS) : 0;
        uint64_t now = em_hooks.now_us ? em_hooks.now_us() : 0;
        uint64_t deadline = secs ? now + (uint64_t)secs * 1000000 : 0;
        if (async) {
            if (T->npend >= MACTCP_PEND) {
                r = mtInsufficientResources;
            } else {
                T->pend[T->npend].pb = pb;
                T->pend[T->npend].deadline = deadline;
                T->npend++;
                wr16(pb + MT_RESULT, mtInProgress);
                set_d0(c, 0);
                return true;
            }
        } else {
            for (int turn = 0;; turn++) {
                int16_t res;
                if (mt_try(app, T, pb, &res)) {
                    r = res;
                    break;
                }
                now = em_hooks.now_us ? em_hooks.now_us() : 0;
                if (deadline && now >= deadline) {
                    r = mtCommandTimeout;
                    break;
                }
                if (!mt_sleep(app, turn)) {
                    r = mtCommandTimeout;
                    break;
                }
            }
        }
    }
    if (async) {
        mt_complete(app, pb, r);
        set_d0(c, 0);
    } else {
        wr16(pb + MT_RESULT, (uint16_t)r);
        set_d0(c, r);
    }
    if (!T->polling && !app->depth && app->tcp == T) {
        T->polling = true;
        T->in_call = true;
        mt_notify(app, T);
        T->in_call = false;
        T->polling = false;
    }
    return true;
}
