/*
 * Open Transport for PowerPC applications (docs/PPC.md). Included by
 * powerpc.inc. Original code, written from the published descriptions:
 * Inside Macintosh: Networking with Open Transport (1997), the X/Open
 * Transport Interface it follows, and the Open Transport sections of
 * Apple's Universal Interfaces documentation (the client-context calls of
 * Open Transport 1.3 and later). No Apple code, and no Apple headers: the
 * structures' layouts and the constants are from those books.
 *
 * What it is: the calls an application makes, answered by Ninefold's own
 * TCP/IP stack (src/net/net.c). Endpoints for "tcp" and "udp", and the
 * Internet services ("dnr") for names. It is not Open Transport's STREAMS
 * machinery: there are no modules, ports or configurations underneath,
 * and AppleTalk, serial endpoints and options (OTOptionManagement) are not
 * there.
 *
 * The libraries: an application imports these calls by name from
 * "OpenTransportLib", "OpenTptInternetLib" (Open Transport 1.1's), or
 * "OTClientLib", "OTClientUtilLib", "OTUtilityLib", "OTInetClientLib"
 * (1.3's, with the ...InContext calls). Ninefold answers every call from
 * any of them. Open Transport 1.1's applications open endpoints through
 * static glue that calls private entry points (InitOpenTransportPriv,
 * OTOpenEndpointPriv, OTAllocPriv...); those were never documented, so
 * Ninefold does not have them, and such an application doesn't start
 * (the Code Fragment Manager names the missing call).
 *
 * The modes, as in the book: a synchronous call waits for its work to be
 * done; an asynchronous one returns at once and the endpoint's notifier is
 * told later (T_BINDCOMPLETE, T_OPENCOMPLETE...). Blocking only matters to
 * the calls that wait for the network (OTSnd, OTRcv, OTConnect, OTListen,
 * OTRcvUData): in blocking mode they wait, in non-blocking mode they return
 * kOTNoDataErr or kOTFlowErr. Waiting gives the processor to the other
 * applications, as WaitNextEvent does.
 *
 * Notifiers: the events (T_DATA, T_CONNECT, T_ORDREL, T_DISCONNECT,
 * T_LISTEN, T_GODATA) and the completions are delivered between slices of
 * the application's code, never in the middle of an Open Transport call it
 * is making (as Open Transport defers them), and not while it is waiting in
 * WaitNextEvent: then at its next slice. Each event is delivered once,
 * until the condition clears (T_DATA again once all the data has been
 * read).
 */

enum {
    T_UNINIT = 0, T_UNBND = 1, T_IDLE = 2, T_OUTCON = 3, T_INCON = 4, T_DATAXFER = 5, T_OUTREL = 6, T_INREL = 7,
};
enum {
    T_LISTEN = 1, T_CONNECT = 2, T_DATA = 4, T_EXDATA = 8, T_DISCONNECT = 0x10, T_ERROR = 0x20, T_UDERR = 0x40,
    T_ORDREL = 0x80, T_GODATA = 0x100, T_PASSCON = 0x1000,
};
#define T_BINDCOMPLETE 0x20000001u
#define T_UNBINDCOMPLETE 0x20000002u
#define T_ACCEPTCOMPLETE 0x20000003u
#define T_DISCONNECTCOMPLETE 0x20000005u
#define T_OPENCOMPLETE 0x20000007u
#define T_GETPROTADDRCOMPLETE 0x20000008u
#define T_GETINFOCOMPLETE 0x2000000Au
#define kOTSyncIdleEvent 0x20000011u
#define T_DNRSTRINGTOADDRCOMPLETE 0x10000001u
enum {
    kOTNoError = 0, kOTBadAddressErr = -3150, kOTBadReferenceErr = -3153, kOTOutStateErr = -3155,
    kOTLookErr = -3158, kOTBufferOverflowErr = -3160, kOTFlowErr = -3161, kOTNoDataErr = -3162,
    kOTNoDisconnectErr = -3163, kOTNoReleaseErr = -3166, kOTNotSupportedErr = -3167, kOTNoStructureTypeErr = -3169,
    kOTBadNameErr = -3170, kOTAddressBusyErr = -3172, kOTBadSequenceErr = -3156, kOTNoUDErrErr = -3164,
    kOTStateChangeErr = -3168, kOTCanceledErr = -3180,
    kOTNotFoundErr = -3201, kOTOutOfMemoryErr = -3211,
};
enum { T_BIND = 1, T_OPTMGMT = 2, T_CALL = 3, T_DIS = 4, T_UNITDATA = 5, T_UDERROR = 6, T_INFO = 7, T_REPLYDATA = 8,
       T_REQUESTDATA = 9, T_UNITREQUEST = 10, T_UNITREPLY = 11 };
enum { T_ADDR = 1, T_OPT = 2, T_UDATA = 4 };
enum { T_MORE = 1 };
enum { AF_INET_ = 2, AF_DNS_ = 42 };
enum { T_COTS_ORD = 2, T_CLTS = 3 };
#define T_INFINITE 0xFFFFFFFFu
#define T_INVALID 0xFFFFFFFEu
#define kDefaultInternetServicesPath 0xFFFFFFFDu
#define OT_REF_MAGIC 0x4E664F54u                /* 'NfOT': an endpoint, or the Internet services */
#define OT_CFG_MAGIC 0x4E664366u                /* 'NfCf': a configuration */

#define OT_MAX 16
#define OT_BUF 4096
#define OT_QUEUE 8
enum { OTK_TCP = 1, OTK_UDP, OTK_DNR };

struct ot_ep {
    uint32_t ref;                       /* the EndpointRef the application has; 0: a free slot */
    uint8_t kind, state;
    bool async, blocking, idle_events;
    uint32_t notifier, context;         /* a routine (transition vector or UPP), its context */
    int h;                              /* the stack's TCP or UDP handle, -1 */
    uint16_t port;                      /* bound to */
    uint32_t qlen;                      /* > 0: a listener */
    struct { int h; uint32_t seq; bool shown; } pend[8];
    int npend;
    uint32_t next_seq;
    uint8_t buf[OT_BUF];                /* received, not yet read; a UDP endpoint's datagram */
    uint32_t blen, from_ip;
    uint16_t from_port;
    bool eof, flow, dis;                /* the other side's FIN; OTSnd was flow-controlled; disconnected */
    int dis_err;                        /* why: an E_ code */
    uint32_t peer_ip;
    uint16_t peer_port;
    char name[256];                     /* OTConnect to a DNS address, or the DNR's question */
    bool resolving;                     /* OTConnect: the name; the DNR: OTInetStringToAddress, async */
    uint32_t dnr_info;                  /* where the answer goes (an InetHostInfo) */
    uint32_t look, told;                /* events pending; those the notifier has been told of */
    struct { uint32_t code, cookie; int32_t result; } q[OT_QUEUE];
    int nq;
};

struct mac68k_ot {
    struct ot_ep ep[OT_MAX];
    bool delivering;
    uint16_t next_port;
    uint32_t hwaddr;                    /* the MAC address, for OTInetGetInterfaceInfo */
    uint64_t last_deliver;
    uint32_t opened, calls;             /* statistics */
};

static struct mac68k_ot *ot_of(struct mac68k_app *app)
{
    if (app->ot)
        return app->ot;
#ifdef HOST_TEST
    struct mac68k_ot *O = malloc(sizeof *O);
#else
    struct mac68k_ot *O = kmalloc(sizeof *O);
#endif
    if (!O)
        return NULL;
    memset(O, 0, sizeof *O);
    O->next_port = 49152;
    app->ot = O;
    return O;
}

static void ot_release(struct ot_ep *e)
{
    if (e->kind == OTK_TCP) {
        for (int i = 0; i < e->npend; i++)
            tcp_abort(e->pend[i].h);
        e->npend = 0;
        if (e->h >= 0) {
            if (e->qlen || e->state == T_OUTREL || e->state == T_IDLE)
                tcp_close(e->h);
            else
                tcp_abort(e->h);                /* closing a connected endpoint is a disconnect */
        }
    } else if (e->kind == OTK_UDP && e->h >= 0) {
        udp_close(e->h);
    }
    e->h = -1;
}

/* When the application is unloaded: its connections are closed. The
 * endpoint references were in its heap, which goes with it. */
static void ot_free(struct mac68k_app *app)
{
    struct mac68k_ot *O = app->ot;
    if (!O)
        return;
    for (int i = 0; i < OT_MAX; i++)
        if (O->ep[i].ref)
            ot_release(&O->ep[i]);
#ifndef HOST_TEST
    if (O->opened)
        kprintf("mac68k: Open Transport: %u endpoints opened, %u calls\n", O->opened, O->calls);
#endif
#ifdef HOST_TEST
    free(O);
#else
    kfree(O);
#endif
    app->ot = NULL;
}

static struct ot_ep *ot_ep_of(struct mac68k_app *app, uint32_t ref)
{
    struct mac68k_ot *O = app->ot;
    if (!O || !ref || !ok_range(ref, 8) || rd32(ref) != OT_REF_MAGIC)
        return NULL;
    uint32_t i = rd32(ref + 4);
    return i < OT_MAX && O->ep[i].ref == ref ? &O->ep[i] : NULL;
}

/* E_ codes as Open Transport's errors: kE...Err is -3199 - the BSD errno. */
static int ot_errno(int e)
{
    switch (e) {
    case E_CONNREFUSED: return 61;
    case E_CONNRESET: return 54;
    case E_TIMEOUT: return 60;
    case E_HOSTUNREACH: return 65;
    case E_NETDOWN: return 50;
    case E_NOTCONN: return 57;
    case E_NOMEM: return 12;
    case E_BUSY: return 48;             /* EADDRINUSE */
    case E_INVAL: return 22;
    default: return 5;                  /* EIO */
    }
}
static int32_t ot_err(int e)
{
    if (e >= 0)
        return 0;
    if (e == E_NOENT)
        return kOTBadNameErr;
    if (e == E_BUSY)
        return kOTAddressBusyErr;
    return -3199 - ot_errno(e);
}

static void ot_queue(struct ot_ep *e, uint32_t code, int32_t result, uint32_t cookie)
{
    if (!e->notifier || e->nq >= OT_QUEUE)
        return;
    e->q[e->nq].code = code;
    e->q[e->nq].result = result;
    e->q[e->nq].cookie = cookie;
    e->nq++;
}

static void ot_disconnected(struct ot_ep *e, int err)
{
    e->dis = true;
    e->dis_err = err;
    e->blen = 0;
    e->resolving = false;
    e->look = (e->look & ~(uint32_t)(T_DATA | T_CONNECT | T_ORDREL | T_GODATA)) | T_DISCONNECT;
}

/* Brings an endpoint up to date with the network: what has come, what
 * has happened. Never waits. */
static void ot_fill(struct mac68k_app *app, struct ot_ep *e)
{
    (void)app;
    if (e->kind == OTK_DNR) {
        if (e->resolving) {
            uint32_t ip = 0;
            int r = dns_lookup(e->name, &ip);
            if (r == E_AGAIN)
                return;
            e->resolving = false;
            if (r == 0 && ok_range(e->dnr_info, 256 + 40)) {
                memset(G(e->dnr_info), 0, 256 + 40);
                memcpy(G(e->dnr_info), e->name, strlen(e->name));
                wr32(e->dnr_info + 256, ip);
            }
            ot_queue(e, T_DNRSTRINGTOADDRCOMPLETE, ot_err(r), e->dnr_info);
        }
        return;
    }
    if (e->kind == OTK_UDP) {
        if (e->h >= 0 && e->blen == 0) {
            uint32_t ip;
            uint16_t port;
            int n = udp_recv(e->h, e->buf, OT_BUF, &ip, &port);
            if (n > 0)
                e->blen = (uint32_t)n, e->from_ip = ip, e->from_port = port;
        }
        e->look = e->blen ? e->look | T_DATA : e->look & ~(uint32_t)T_DATA;
        return;
    }
    if (e->dis)
        return;
    if (e->resolving) {                     /* OTConnect to a name */
        uint32_t ip = 0;
        int r = dns_lookup(e->name, &ip);
        if (r == E_AGAIN)
            return;
        e->resolving = false;
        if (r < 0) {
            ot_disconnected(e, r);
            return;
        }
        e->peer_ip = ip;
        e->h = tcp_connect(ip, e->peer_port);
        if (e->h < 0) {
            int err = e->h;
            e->h = -1;
            ot_disconnected(e, err);
            return;
        }
    }
    if (e->qlen && e->h >= 0) {             /* a listener: who is calling */
        while (e->npend < (int)e->qlen && e->npend < 8) {
            int c = tcp_accept(e->h);
            if (c < 0)
                break;
            e->pend[e->npend].h = c;
            e->pend[e->npend].seq = ++e->next_seq;
            e->pend[e->npend].shown = false;
            e->npend++;
        }
        bool any = false;
        for (int i = 0; i < e->npend; i++)
            any |= !e->pend[i].shown;
        e->look = any ? e->look | T_LISTEN : e->look & ~(uint32_t)T_LISTEN;
        return;
    }
    if (e->h < 0)
        return;
    enum tcp_state s = tcp_state(e->h);
    if (e->state == T_OUTCON && !(e->look & T_CONNECT)) {
        if (s == TCP_CLOSED) {
            int err = tcp_error(e->h);
            ot_disconnected(e, err ? err : E_CONNREFUSED);
            return;
        }
        if (s != TCP_SYN_SENT && s != TCP_SYN_RCVD) {
            tcp_peer(e->h, &e->peer_ip, &e->peer_port);
            e->look |= T_CONNECT;
        }
    }
    if (e->state == T_DATAXFER || e->state == T_OUTREL) {
        while (!e->eof && e->blen < OT_BUF) {
            int n = tcp_recv(e->h, e->buf + e->blen, OT_BUF - e->blen);
            if (n > 0) {
                e->blen += (uint32_t)n;
            } else if (n == 0) {
                e->eof = true;
                e->look |= T_ORDREL;
            } else {
                if (n != E_AGAIN || tcp_state(e->h) == TCP_CLOSED) {
                    int err = n != E_AGAIN ? n : tcp_error(e->h);
                    ot_disconnected(e, err ? err : E_CONNRESET);
                    return;
                }
                break;
            }
        }
        if (e->flow && tcp_unsent(e->h) == 0) {
            e->flow = false;
            e->look |= T_GODATA;
        }
    }
    e->look = e->blen ? e->look | T_DATA : e->look & ~(uint32_t)T_DATA;
}

static uint32_t call68k(struct mac68k_app *app, uint32_t proc, int resbytes, const uint32_t *args,
                        const uint8_t *sizes, int n);

/* A notifier: a PowerPC one through its transition vector; a 68k one is
 * a Pascal routine (as the book declares them), its four parameters
 * pushed in order and removed by it. */
static void ot_notify(struct mac68k_app *app, struct ot_ep *e, uint32_t code, int32_t result, uint32_t cookie)
{
    uint32_t args[4] = { e->context, code, (uint32_t)result, cookie };
    if (!app->ppc) {
        static const uint8_t sizes[4] = { 4, 4, 4, 4 };
        if (e->notifier && ok_range(e->notifier, 2))
            call68k(app, e->notifier, 0, args, sizes, 4);
        return;
    }
    uint32_t proc = th_proc(e->notifier);
    if (!proc)
        return;
    ppc_call(app, proc, args, 4);
}

/* Tells the notifiers what has happened: between slices of the
 * application's code, and in OTIdle. */
static void ot_deliver(struct mac68k_app *app, bool now)
{
    struct mac68k_ot *O = app->ot;
    if (!O || O->delivering || app->done)
        return;
    uint64_t t = em_hooks.now_us ? em_hooks.now_us() : 0;
    if (!now && t - O->last_deliver < 1000)
        return;
    O->last_deliver = t;
    O->delivering = true;
    for (int i = 0; i < OT_MAX && !app->done; i++) {
        struct ot_ep *e = &O->ep[i];
        if (!e->ref || !e->notifier)
            continue;
        ot_fill(app, e);
        while (e->nq && e->ref && !app->done) {
            uint32_t code = e->q[0].code, cookie = e->q[0].cookie;
            int32_t result = e->q[0].result;
            memmove(&e->q[0], &e->q[1], sizeof e->q[0] * (size_t)--e->nq);
            ot_notify(app, e, code, result, cookie);
        }
        e->told &= e->look;
        for (uint32_t bit = 1; bit <= T_GODATA && e->ref && !app->done; bit <<= 1) {
            if ((e->look & bit) && !(e->told & bit)) {
                e->told |= bit;
                ot_notify(app, e, bit, 0, 0);
            }
        }
    }
    O->delivering = false;
}

/* One turn of a wait: the network gets time, the other applications too.
 * false: stop waiting (the application is ending). */
static bool ot_sleep(struct mac68k_app *app, struct ot_ep *e, int turn)
{
    if (app->done)
        return false;
    if (e && e->idle_events && e->notifier && !e->async)
        ot_notify(app, e, kOTSyncIdleEvent, 0, 0);
#ifdef HOST_TEST
    (void)turn;
    return turn < 100000 && !app->done;     /* the test's network moves on as it is asked */
#else
    (void)turn;
    if (em_hooks.wait)
        em_hooks.wait(10000);
    mac68k_current = app;
    return !app->done;
#endif
}
#define OT_WAIT(app, e, cond)                                                                       \
    do {                                                                                            \
        for (int ot_turn_ = 0; ot_fill(app, e), !(cond) && e->ref; ot_turn_++)                     \
            if (!ot_sleep(app, e, ot_turn_))                                                        \
                break;                                                                              \
    } while (0)

/* the last (or first) c in s, or NULL: the kernel's C library has neither */
static char *ot_strchr(const char *s, char c, bool last)
{
    const char *at = NULL;
    for (; *s; s++)
        if (*s == c) {
            at = s;
            if (!last)
                break;
        }
    return (char *)at;
}

/* ---- the application's memory ---- */

static void ot_cstr(uint32_t a, char *out, size_t cap)
{
    size_t n = 0;
    while (a && n + 1 < cap && ok_range(a + (uint32_t)n, 1) && rd8(a + (uint32_t)n))
        out[n] = (char)rd8(a + (uint32_t)n), n++;
    out[n] = 0;
}

static void put32(uint32_t a, uint32_t v)
{
    if (a && ok_range(a, 4))
        wr32(a, v);
}

/* A TNetbuf {maxlen, len, buf}: what it holds, and filling it. */
static bool nb_get(uint32_t nb, uint32_t *buf, uint32_t *len)
{
    if (!nb || !ok_range(nb, 12))
        return false;
    *len = rd32(nb + 4);
    *buf = rd32(nb + 8);
    return *len == 0 || ok_range(*buf, *len);
}
static int32_t nb_put(uint32_t nb, const void *data, uint32_t n)
{
    if (!nb || !ok_range(nb, 12))
        return 0;
    uint32_t max = rd32(nb), buf = rd32(nb + 8);
    if (max == 0) {
        wr32(nb + 4, 0);
        return 0;                           /* it doesn't want it */
    }
    if (max < n || !ok_range(buf, n)) {
        wr32(nb + 4, 0);
        return kOTBufferOverflowErr;
    }
    memcpy(G(buf), data, n);
    wr32(nb + 4, n);
    return 0;
}
static int32_t nb_put_inet(uint32_t nb, uint32_t ip, uint16_t port)
{
    uint8_t a[16] = { 0, AF_INET_, (uint8_t)(port >> 8), (uint8_t)port,
                      (uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip };
    return nb_put(nb, a, 16);
}

static bool ot_parse_ip(const char *s, uint32_t *ip)
{
    uint32_t v = 0;
    for (int part = 0; part < 4; part++) {
        if (*s < '0' || *s > '9')
            return false;
        uint32_t n = 0;
        while (*s >= '0' && *s <= '9' && n <= 255)
            n = n * 10 + (uint32_t)(*s++ - '0');
        if (n > 255)
            return false;
        v = v << 8 | n;
        if (part < 3 && *s++ != '.')
            return false;
    }
    if (*s && *s != ':')
        return false;
    *ip = v;
    return true;
}
/* An address the application gave: an InetAddress, or a DNSAddress
 * ("host.name:port"). 1: an address, 2: a name to look up, 0: bad. */
static int ot_addr(uint32_t nb, uint32_t *ip, uint16_t *port, char *name, size_t cap)
{
    uint32_t buf, len;
    if (!nb_get(nb, &buf, &len) || len < 2)
        return 0;
    uint16_t type = rd16(buf);
    if (type == AF_INET_ && len >= 8) {
        *port = rd16(buf + 2);
        *ip = rd32(buf + 4);
        return 1;
    }
    if (type != AF_DNS_)
        return 0;
    size_t n = 0;
    for (uint32_t i = 2; i < len && n + 1 < cap && rd8(buf + i); i++)
        name[n++] = (char)rd8(buf + i);
    name[n] = 0;
    char *colon = ot_strchr(name, ':', true);
    *port = 0;
    if (colon) {
        *colon = 0;
        uint32_t p = 0;
        for (const char *c = colon + 1; *c >= '0' && *c <= '9'; c++)
            p = p * 10 + (uint32_t)(*c - '0');
        *port = (uint16_t)p;
    }
    if (!ot_parse_ip(name, ip))
        return 2;
    return 1;
}


/* ---- configurations and opening ---- */

static uint32_t ot_config(const char *path)
{
    /* "tcp", "udp", "dnr", or a path whose last part is one: "ip,tcp",
     * "tcp(NoDelay=1)" */
    char last[32];
    const char *p = ot_strchr(path, ',', true);
    p = p ? p + 1 : path;
    size_t n = 0;
    while (*p && *p != '(' && n + 1 < sizeof last) {
        char c = *p++;
        last[n++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    last[n] = 0;
    int kind = !strcmp(last, "tcp") ? OTK_TCP : !strcmp(last, "udp") ? OTK_UDP : !strcmp(last, "dnr") ? OTK_DNR : 0;
    if (!kind)
        return 0;
    Ptr c = NewPtrClear(8);
    if (c) {
        wr32(c, OT_CFG_MAGIC);
        wr32(c + 4, (uint32_t)kind);
    }
    return c;
}
static int ot_config_kind(uint32_t cfg)
{
    if (cfg == kDefaultInternetServicesPath)
        return OTK_DNR;
    if (!cfg || !ok_range(cfg, 8) || rd32(cfg) != OT_CFG_MAGIC)
        return 0;
    return (int)rd32(cfg + 4);
}
static void ot_config_free(uint32_t cfg)
{
    if (cfg != kDefaultInternetServicesPath && ot_config_kind(cfg)) {
        wr32(cfg, 0);
        DisposePtr(cfg);
    }
}

static void ot_info(uint32_t info, int kind)
{
    if (!info || !ok_range(info, 32))
        return;
    bool tcp = kind == OTK_TCP, dnr = kind == OTK_DNR;
    wr32(info + 0, dnr ? T_INVALID : 16);                   /* addr */
    wr32(info + 4, dnr ? T_INVALID : 512);                  /* options */
    wr32(info + 8, tcp ? 0 : dnr ? T_INVALID : 65507);      /* tsdu: 0, a stream */
    wr32(info + 12, T_INVALID);                             /* etsdu: no expedited data */
    wr32(info + 16, T_INVALID);                             /* connect: no data with it */
    wr32(info + 20, T_INVALID);                             /* discon */
    wr32(info + 24, tcp ? T_COTS_ORD : T_CLTS);             /* servtype */
    wr32(info + 28, 0);                                     /* flags */
}

/* Opens an endpoint (or the Internet services) for a configuration,
 * which it disposes of, as Open Transport does. 0, and *err. */
static uint32_t ot_open(struct mac68k_app *app, uint32_t cfg, uint32_t info, bool async, uint32_t notifier,
                        uint32_t context, bool dnr, int32_t *err)
{
    int kind = ot_config_kind(cfg);
    ot_config_free(cfg);
    struct mac68k_ot *O = ot_of(app);
    if (!O) {
        *err = kOTOutOfMemoryErr;
        return 0;
    }
    if (!kind || (kind == OTK_DNR) != dnr) {
        *err = kOTBadNameErr;
        return 0;
    }
    int i = 0;
    while (i < OT_MAX && O->ep[i].ref)
        i++;
    Ptr ref = i < OT_MAX ? NewPtrClear(8) : 0;
    if (!ref) {
        *err = kOTOutOfMemoryErr;
        return 0;
    }
    wr32(ref, OT_REF_MAGIC);
    wr32(ref + 4, (uint32_t)i);
    struct ot_ep *e = &O->ep[i];
    memset(e, 0, sizeof *e);
    e->ref = ref;
    e->kind = (uint8_t)kind;
    e->state = T_UNBND;
    e->h = -1;
    e->async = async;
    e->notifier = notifier;
    e->context = context;
    ot_info(info, kind);
    O->opened++;
    if (async)
        ot_queue(e, T_OPENCOMPLETE, 0, ref);
    *err = 0;
    return ref;
}

static void ot_close(struct mac68k_app *app, struct ot_ep *e)
{
    (void)app;
    ot_release(e);
    uint32_t ref = e->ref;
    e->ref = 0;
    wr32(ref, 0);
    DisposePtr(ref);
}

/* OTAlloc: a structure, and buffers in it for the fields asked for. */
static uint32_t ot_alloc(struct ot_ep *e, uint32_t type, uint32_t fields, int32_t *err)
{
    static const uint8_t size[] = { 0, 16, 24, 40, 20, 36, 28, 32 };
    if (type < T_BIND || type > T_INFO) {
        *err = kOTNoStructureTypeErr;
        return 0;
    }
    Ptr s = NewPtrClear(size[type]);
    if (!s) {
        *err = kOTOutOfMemoryErr;
        return 0;
    }
    *err = 0;
    if (type == T_INFO) {
        ot_info(s, e->kind);
        return s;
    }
    /* the netbufs each structure has, and how much each buffer holds */
    uint32_t addr = 16, udata = e->kind == OTK_UDP ? 65507 : 0;
    struct nbs { uint32_t off, field, max; } nb[3];
    int n = 0;
    switch (type) {
    case T_BIND: nb[n++] = (struct nbs){ 0, T_ADDR, addr }; break;
    case T_OPTMGMT: nb[n++] = (struct nbs){ 0, T_OPT, 512 }; break;
    case T_CALL:
        nb[n++] = (struct nbs){ 0, T_ADDR, addr };
        nb[n++] = (struct nbs){ 12, T_OPT, 512 };
        nb[n++] = (struct nbs){ 24, T_UDATA, 0 };
        break;
    case T_DIS: nb[n++] = (struct nbs){ 0, T_UDATA, 0 }; break;
    case T_UNITDATA:
        nb[n++] = (struct nbs){ 0, T_ADDR, addr };
        nb[n++] = (struct nbs){ 12, T_OPT, 512 };
        nb[n++] = (struct nbs){ 24, T_UDATA, udata };
        break;
    case T_UDERROR:
        nb[n++] = (struct nbs){ 0, T_ADDR, addr };
        nb[n++] = (struct nbs){ 12, T_OPT, 512 };
        break;
    }
    for (int i = 0; i < n; i++) {
        if (!(fields & nb[i].field) || !nb[i].max)
            continue;
        Ptr b = NewPtrClear((Size)nb[i].max);
        if (!b) {
            *err = kOTOutOfMemoryErr;
            continue;
        }
        wr32(s + nb[i].off, nb[i].max);
        wr32(s + nb[i].off + 8, b);
    }
    return s;
}

static int32_t ot_free_struct(uint32_t s, uint32_t type)
{
    static const uint8_t offs[][4] = { { 0 }, { 1, 0 }, { 1, 0 }, { 3, 0, 12, 24 }, { 1, 0 }, { 3, 0, 12, 24 },
                                       { 2, 0, 12 }, { 0 } };
    if (!s)
        return 0;
    if (type < T_BIND || type > T_INFO || !ok_range(s, 8))
        return kOTNoStructureTypeErr;
    for (int i = 0; i < offs[type][0]; i++) {
        uint32_t b = rd32(s + offs[type][1 + i] + 8);
        if (b && ok_range(b, 1))
            DisposePtr(b);
    }
    DisposePtr(s);
    return 0;
}

/* ---- the endpoint calls ---- */

static uint16_t ot_new_port(struct mac68k_ot *O)
{
    uint16_t p = O->next_port++;
    if (O->next_port < 49152)
        O->next_port = 49152;
    return p;
}

static int32_t ot_bind(struct mac68k_app *app, struct ot_ep *e, uint32_t req, uint32_t ret)
{
    if (e->kind == OTK_DNR)
        return kOTNotSupportedErr;
    if (e->state != T_UNBND)
        return kOTOutStateErr;
    uint32_t ip = 0;
    uint16_t port = 0;
    uint32_t qlen = 0;
    if (req && ok_range(req, 16)) {
        uint32_t buf, len;
        if (nb_get(req, &buf, &len) && len) {
            char name[8];
            if (ot_addr(req, &ip, &port, name, sizeof name) != 1)
                return kOTBadAddressErr;
        }
        qlen = rd32(req + 12);
    }
    if (!port)
        port = ot_new_port(app->ot);
    if (e->kind == OTK_UDP) {
        int h = udp_open(port);
        if (h < 0)
            return ot_err(h);
        e->h = h;
    } else if (qlen) {
        int h = tcp_listen(port);
        if (h < 0)
            return ot_err(h);
        e->h = h;
        e->qlen = qlen > 8 ? 8 : qlen;
    }
    e->port = port;
    e->state = T_IDLE;
    if (ret && ok_range(ret, 16)) {
        struct net_config c;
        net_get_config(&c);
        int32_t r = nb_put_inet(ret, c.ip, port);
        wr32(ret + 12, e->qlen);
        if (r)
            return r;
    }
    if (e->async)
        ot_queue(e, T_BINDCOMPLETE, 0, ret);
    return 0;
}

static int32_t ot_connect(struct mac68k_app *app, struct ot_ep *e, uint32_t snd, uint32_t rcv)
{
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->state == T_UNBND) {              /* Open Transport binds it, to any port */
        int32_t r = ot_bind(app, e, 0, 0);
        if (r)
            return r;
        e->nq = 0;
    }
    if (e->state != T_IDLE || e->qlen)
        return kOTOutStateErr;
    uint32_t ip = 0;
    uint16_t port = 0;
    int kind = ot_addr(snd, &ip, &port, e->name, sizeof e->name);
    if (!kind || !port)
        return kOTBadAddressErr;
    e->dis = false;
    e->eof = false;
    e->blen = 0;
    e->look = e->told = 0;
    e->peer_port = port;
    e->state = T_OUTCON;
    if (kind == 2) {
        e->resolving = true;
    } else {
        e->peer_ip = ip;
        e->h = tcp_connect(ip, port);
        if (e->h < 0) {
            int err = e->h;
            e->h = -1;
            ot_disconnected(e, err);
        }
    }
    if (e->async || !e->blocking)
        return kOTNoDataErr;                /* T_CONNECT will come; then OTRcvConnect */
    OT_WAIT(app, e, e->look & (T_CONNECT | T_DISCONNECT));
    if (!(e->look & T_CONNECT))
        return kOTLookErr;                  /* T_DISCONNECT: OTRcvDisconnect says why */
    e->look &= ~(uint32_t)T_CONNECT;
    e->state = T_DATAXFER;
    if (rcv && ok_range(rcv, 40))
        nb_put_inet(rcv, e->peer_ip, e->peer_port);
    return 0;
}

static int32_t ot_rcv_connect(struct mac68k_app *app, struct ot_ep *e, uint32_t call)
{
    if (e->state != T_OUTCON)
        return kOTOutStateErr;
    if (!e->async && e->blocking)
        OT_WAIT(app, e, e->look & (T_CONNECT | T_DISCONNECT));
    else
        ot_fill(app, e);
    if (e->look & T_DISCONNECT)
        return kOTLookErr;
    if (!(e->look & T_CONNECT))
        return kOTNoDataErr;
    e->look &= ~(uint32_t)T_CONNECT;
    e->state = T_DATAXFER;
    if (call && ok_range(call, 40))
        nb_put_inet(call, e->peer_ip, e->peer_port);
    return 0;
}

static int32_t ot_listen(struct mac68k_app *app, struct ot_ep *e, uint32_t call)
{
    if (e->kind != OTK_TCP || !e->qlen || (e->state != T_IDLE && e->state != T_INCON))
        return kOTOutStateErr;
    if (!e->async && e->blocking)
        OT_WAIT(app, e, e->look & T_LISTEN);
    else
        ot_fill(app, e);
    for (int i = 0; i < e->npend; i++) {
        if (e->pend[i].shown)
            continue;
        uint32_t ip = 0;
        uint16_t port = 0;
        tcp_peer(e->pend[i].h, &ip, &port);
        if (call && ok_range(call, 40)) {
            nb_put_inet(call, ip, port);
            wr32(call + 36, e->pend[i].seq);
        }
        e->pend[i].shown = true;
        e->state = T_INCON;
        ot_fill(app, e);
        return 0;
    }
    return kOTNoDataErr;
}

static int ot_pending(struct ot_ep *e, uint32_t call)
{
    uint32_t seq = call && ok_range(call, 40) ? rd32(call + 36) : 0;
    for (int i = 0; i < e->npend; i++)
        if (e->pend[i].shown && (e->pend[i].seq == seq || (!seq && e->npend == 1)))
            return i;
    return -1;
}

static void ot_unpend(struct ot_ep *e, int i)
{
    memmove(&e->pend[i], &e->pend[i + 1], sizeof e->pend[0] * (size_t)(e->npend - i - 1));
    e->npend--;
    bool shown = false;
    for (int k = 0; k < e->npend; k++)
        shown |= e->pend[k].shown;
    e->state = shown ? T_INCON : T_IDLE;
}

static int32_t ot_accept(struct mac68k_app *app, struct ot_ep *l, uint32_t worker, uint32_t call)
{
    if (l->state != T_INCON)
        return kOTOutStateErr;
    int i = ot_pending(l, call);
    if (i < 0)
        return kOTBadSequenceErr;
    struct ot_ep *w = ot_ep_of(app, worker);
    if (!w || w == l || w->kind != OTK_TCP)
        return w == l ? kOTNotSupportedErr : kOTBadReferenceErr;   /* accepting on the listener itself */
    if (w->state != T_UNBND && w->state != T_IDLE)
        return kOTOutStateErr;
    if (w->state == T_UNBND)
        w->port = l->port;
    w->h = l->pend[i].h;
    tcp_peer(w->h, &w->peer_ip, &w->peer_port);
    w->state = T_DATAXFER;
    w->dis = w->eof = w->flow = false;
    w->blen = 0;
    w->look = w->told = 0;
    ot_unpend(l, i);
    if (l->async)
        ot_queue(l, T_ACCEPTCOMPLETE, 0, worker);
    ot_queue(w, T_PASSCON, 0, l->ref);
    return 0;
}

static int32_t ot_snd(struct mac68k_app *app, struct ot_ep *e, uint32_t buf, uint32_t n)
{
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->dis)
        return kOTLookErr;
    if (e->state != T_DATAXFER && e->state != T_INREL)
        return kOTOutStateErr;
    if ((int32_t)n < 0 || (n && !ok_range(buf, n)))
        return kOTBadAddressErr;
    uint32_t sent = 0;
    bool wait = !e->async && e->blocking;
    for (int turn = 0; sent < n; turn++) {
        int r = tcp_send(e->h, G(buf + sent), n - sent);
        if (r > 0) {
            sent += (uint32_t)r;
            continue;
        }
        if (r != E_AGAIN) {
            ot_disconnected(e, r);
            return sent ? (int32_t)sent : kOTLookErr;
        }
        if (!wait)
            break;
        ot_fill(app, e);
        if (e->dis)
            return sent ? (int32_t)sent : kOTLookErr;
        if (!ot_sleep(app, e, turn))
            break;
    }
    if (sent < n)
        e->flow = true;
    return sent || !n ? (int32_t)sent : kOTFlowErr;
}

static int32_t ot_rcv(struct mac68k_app *app, struct ot_ep *e, uint32_t buf, uint32_t n, uint32_t flags)
{
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->state != T_DATAXFER && e->state != T_OUTREL)
        return e->dis ? kOTLookErr : kOTOutStateErr;
    if (!e->async && e->blocking)
        OT_WAIT(app, e, e->blen || e->eof || e->dis);
    else
        ot_fill(app, e);
    put32(flags, 0);
    if (!e->blen)
        return e->eof || e->dis ? kOTLookErr : kOTNoDataErr;
    if (n > e->blen)
        n = e->blen;
    if (n && !ok_range(buf, n))
        return kOTBadAddressErr;
    memcpy(G(buf), e->buf, n);
    memmove(e->buf, e->buf + n, e->blen - n);
    e->blen -= n;
    if (e->blen)
        put32(flags, T_MORE);
    ot_fill(app, e);                        /* more may have come */
    return (int32_t)n;
}

static int32_t ot_snd_udata(struct mac68k_app *app, struct ot_ep *e, uint32_t ud)
{
    (void)app;
    if (e->kind != OTK_UDP)
        return kOTNotSupportedErr;
    if (e->state != T_IDLE)
        return kOTOutStateErr;
    if (!ud || !ok_range(ud, 36))
        return kOTBadAddressErr;
    uint32_t ip;
    uint16_t port;
    char name[8];
    if (ot_addr(ud, &ip, &port, name, sizeof name) != 1)
        return kOTBadAddressErr;
    uint32_t buf, len;
    if (!nb_get(ud + 24, &buf, &len))
        return kOTBadAddressErr;
    int r = udp_send(e->h, ip, port, len ? G(buf) : (const void *)"", len);
    return r < 0 ? ot_err(r) : 0;
}

static int32_t ot_rcv_udata(struct mac68k_app *app, struct ot_ep *e, uint32_t ud, uint32_t flags)
{
    if (e->kind != OTK_UDP)
        return kOTNotSupportedErr;
    if (e->state != T_IDLE)
        return kOTOutStateErr;
    if (!e->async && e->blocking)
        OT_WAIT(app, e, e->blen);
    else
        ot_fill(app, e);
    put32(flags, 0);
    if (!e->blen)
        return kOTNoDataErr;
    if (!ud || !ok_range(ud, 36))
        return kOTBadAddressErr;
    nb_put_inet(ud, e->from_ip, e->from_port);
    if (ok_range(ud + 12, 12))
        wr32(ud + 16, 0);                   /* no options */
    uint32_t max = rd32(ud + 24), buf = rd32(ud + 32), n = e->blen < max ? e->blen : max;
    if (n && !ok_range(buf, n))
        return kOTBadAddressErr;
    memcpy(G(buf), e->buf, n);
    wr32(ud + 28, n);
    if (n < e->blen)
        put32(flags, T_MORE);               /* the rest of a datagram is lost: it didn't fit */
    e->blen = 0;
    ot_fill(app, e);
    return 0;
}

static int32_t ot_snd_release(struct ot_ep *e)
{
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->dis)
        return kOTLookErr;
    if (e->state == T_DATAXFER) {
        tcp_shutdown(e->h);
        e->state = T_OUTREL;
        return 0;
    }
    if (e->state == T_INREL) {              /* both have released: the connection is done */
        tcp_close(e->h);
        e->h = -1;
        e->state = T_IDLE;
        return 0;
    }
    return kOTOutStateErr;
}

static int32_t ot_rcv_release(struct mac68k_app *app, struct ot_ep *e)
{
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->state != T_DATAXFER && e->state != T_OUTREL)
        return kOTOutStateErr;
    ot_fill(app, e);
    if (e->dis || e->blen)
        return kOTLookErr;
    if (!e->eof || !(e->look & T_ORDREL))
        return kOTNoReleaseErr;
    e->look &= ~(uint32_t)T_ORDREL;
    if (e->state == T_OUTREL) {
        tcp_close(e->h);
        e->h = -1;
        e->state = T_IDLE;
    } else {
        e->state = T_INREL;
    }
    return 0;
}

static int32_t ot_snd_disconnect(struct mac68k_app *app, struct ot_ep *e, uint32_t call)
{
    (void)app;
    if (e->kind != OTK_TCP)
        return kOTNotSupportedErr;
    if (e->qlen) {                          /* turning a caller away */
        int i = ot_pending(e, call);
        if (i < 0)
            return kOTBadSequenceErr;
        tcp_abort(e->pend[i].h);
        ot_unpend(e, i);
    } else {
        if (e->state < T_OUTCON)
            return kOTOutStateErr;
        if (e->h >= 0)
            tcp_abort(e->h);
        e->h = -1;
        e->state = T_IDLE;
        e->dis = e->eof = e->resolving = false;
        e->blen = 0;
        e->look = e->told = 0;
    }
    if (e->async)
        ot_queue(e, T_DISCONNECTCOMPLETE, 0, call);
    return 0;
}

static int32_t ot_rcv_disconnect(struct mac68k_app *app, struct ot_ep *e, uint32_t discon)
{
    ot_fill(app, e);
    if (!e->dis)
        return kOTNoDisconnectErr;
    if (discon && ok_range(discon, 20)) {
        wr32(discon + 4, 0);                /* no data with it */
        wr32(discon + 12, (uint32_t)ot_errno(e->dis_err));      /* reason: the BSD errno */
        wr32(discon + 16, 0);
    }
    if (e->h >= 0)
        tcp_abort(e->h);
    e->h = -1;
    e->dis = e->eof = false;
    e->look = e->told = 0;
    e->state = T_IDLE;
    return 0;
}

static uint32_t ot_look(struct mac68k_app *app, struct ot_ep *e)
{
    ot_fill(app, e);
    static const uint32_t order[] = { T_DISCONNECT, T_LISTEN, T_CONNECT, T_DATA, T_GODATA, T_ORDREL };
    for (unsigned i = 0; i < sizeof order / sizeof order[0]; i++) {
        if (!(e->look & order[i]))
            continue;
        if (order[i] == T_GODATA)
            e->look &= ~(uint32_t)T_GODATA;
        if (order[i] == T_ORDREL && e->blen)
            continue;
        return order[i];
    }
    return 0;
}

static int32_t ot_prot_address(struct mac68k_app *app, struct ot_ep *e, uint32_t bound, uint32_t peer)
{
    struct net_config c;
    net_get_config(&c);
    ot_fill(app, e);
    if (bound && ok_range(bound, 16)) {
        if (e->state == T_UNBND)
            wr32(bound + 4, 0);
        else
            nb_put_inet(bound, c.ip, e->port);
        wr32(bound + 12, e->qlen);
    }
    if (peer && ok_range(peer, 16)) {
        if (e->state >= T_DATAXFER && e->kind == OTK_TCP)
            nb_put_inet(peer, e->peer_ip, e->peer_port);
        else
            wr32(peer + 4, 0);
    }
    if (e->async)
        ot_queue(e, T_GETPROTADDRCOMPLETE, 0, bound);
    return 0;
}

/* ---- the Internet services ---- */

static int32_t ot_string_to_address(struct mac68k_app *app, struct ot_ep *e, uint32_t name, uint32_t info)
{
    if (e->kind != OTK_DNR)
        return kOTNotSupportedErr;
    if (e->resolving)
        return kOTOutStateErr;              /* one question at a time */
    if (!info || !ok_range(info, 256 + 40))
        return kOTBadAddressErr;
    ot_cstr(name, e->name, sizeof e->name);
    char *colon = ot_strchr(e->name, ':', false);
    if (colon)
        *colon = 0;
    e->dnr_info = info;
    if (e->async) {
        e->resolving = true;
        return 0;
    }
    uint32_t ip = 0;
    int r;
    for (int turn = 0; (r = dns_lookup(e->name, &ip)) == E_AGAIN; turn++)
        if (!ot_sleep(app, e, turn))
            return kOTCanceledErr;
    if (r < 0)
        return ot_err(r);
    memset(G(info), 0, 256 + 40);
    memcpy(G(info), e->name, strlen(e->name));
    wr32(info + 256, ip);
    return 0;
}

static void ot_host_string(uint32_t ip, char *s)
{
    char *p = s;
    for (int i = 3; i >= 0; i--) {
        unsigned v = ip >> (8 * i) & 255;
        if (v >= 100)
            *p++ = (char)('0' + v / 100);
        if (v >= 10)
            *p++ = (char)('0' + v / 10 % 10);
        *p++ = (char)('0' + v % 10);
        if (i)
            *p++ = '.';
    }
    *p = 0;
}

static int32_t ot_interface_info(struct mac68k_ot *O, uint32_t info, uint32_t index)
{
    if (!info || !ok_range(info, 40))
        return kOTBadAddressErr;
    if (index != 0 || !net_ready())
        return kOTNotFoundErr;
    struct net_config c;
    net_get_config(&c);
    memset(G(info), 0, 40);
    wr32(info + 0, c.ip);
    wr32(info + 4, c.mask);
    wr32(info + 8, (c.ip & c.mask) | ~c.mask);         /* the broadcast address */
    wr32(info + 12, c.gw);
    wr32(info + 16, c.dns);
    wr16(info + 20, 3);                                 /* fVersion */
    if (!O->hwaddr)
        O->hwaddr = NewPtrClear(8);
    if (O->hwaddr) {
        memcpy(G(O->hwaddr), net_mac(), 6);
        wr16(info + 22, 6);
        wr32(info + 24, O->hwaddr);
    }
    wr32(info + 28, 1500);                              /* fIfMTU */
    return 0;
}

/* ---- the utilities ---- */

static uint64_t ot_now(void) { return em_hooks.now_us ? em_hooks.now_us() : 0; }
static uint64_t ot_stamp(uint32_t t) { return ok_range(t, 8) ? (uint64_t)rd32(t) << 32 | rd32(t + 4) : 0; }
static void ot_put_stamp(uint32_t t, uint64_t v)
{
    if (ok_range(t, 8))
        wr32(t, (uint32_t)(v >> 32)), wr32(t + 4, (uint32_t)v);
}

/* One call: k is its place in ot_names[]; r[3], r[4]... its parameters
 * (a PowerPC application's registers, or a 68k one's, read from its
 * stack by ot68_control). */
static uint32_t ot_call(struct mac68k_app *app, int k, const uint32_t *r)
{
    struct mac68k_ot *O = ot_of(app);
    if (!O)
        return (uint32_t)kOTOutOfMemoryErr;
    O->calls++;
    int32_t err = 0;
    struct ot_ep *e = NULL;
    /* the calls on an endpoint: r3 is it */
    if ((k >= OT_OTCloseProvider && k <= OT_OTGetProtAddress && k != OT_OTEnterNotifier && k != OT_OTLeaveNotifier)
        || k == OT_OTAlloc || k == OT_OTAllocInContext || k == OT_OTInetStringToAddress
        || k == OT_OTInetAddressToName) {
        e = ot_ep_of(app, r[3]);
        if (!e) {
            if (k == OT_OTIsSynchronous || k == OT_OTIsBlocking || k == OT_OTIsAckingSends || k == OT_OTRemoveNotifier)
                return 0;
            if (k == OT_OTAlloc || k == OT_OTAllocInContext) {
                put32(r[6], (uint32_t)kOTBadReferenceErr);
                return 0;
            }
            return (uint32_t)kOTBadReferenceErr;
        }
    }
    switch (k) {
    case OT_InitOpenTransport:
        return 0;
    case OT_InitOpenTransportInContext:              /* (OTInitializationFlags, OTClientContextPtr *) */
        put32(r[4], OT_REF_MAGIC);                  /* a client context: Ninefold has one per application */
        return 0;
    case OT_CloseOpenTransport:
    case OT_CloseOpenTransportInContext:
        for (int i = 0; i < OT_MAX; i++)
            if (O->ep[i].ref)
                ot_close(app, &O->ep[i]);
        return 0;
    case OT_OTCreateConfiguration: {                  /* (const char *path) */
        char path[128];
        ot_cstr(r[3], path, sizeof path);
        return ot_config(path);
    }
    case OT_OTCloneConfiguration: {
        int kind = ot_config_kind(r[3]);
        return kind == OTK_TCP ? ot_config("tcp") : kind == OTK_UDP ? ot_config("udp") : kind ? ot_config("dnr") : 0;
    }
    case OT_OTDestroyConfiguration:
        ot_config_free(r[3]);
        return 0;
    case OT_OTOpenEndpoint:                           /* (config, oflag, info, err *) */
    case OT_OTOpenEndpointInContext: {
        uint32_t ref = ot_open(app, r[3], r[5], false, 0, 0, false, &err);
        put32(r[6], (uint32_t)err);
        return ref;
    }
    case OT_OTAsyncOpenEndpoint:                      /* (config, oflag, info, notifier, context) */
    case OT_OTAsyncOpenEndpointInContext:
        if (!r[6])
            return (uint32_t)kOTBadReferenceErr;
        ot_open(app, r[3], r[5], true, r[6], r[7], false, &err);
        return (uint32_t)err;
    case OT_OTOpenInternetServices:                   /* (config, oflag, err *) */
    case OT_OTOpenInternetServicesInContext: {
        uint32_t ref = ot_open(app, r[3], 0, false, 0, 0, true, &err);
        put32(r[5], (uint32_t)err);
        return ref;
    }
    case OT_OTAsyncOpenInternetServices:              /* (config, oflag, notifier, context) */
    case OT_OTAsyncOpenInternetServicesInContext:
        if (!r[5])
            return (uint32_t)kOTBadReferenceErr;
        ot_open(app, r[3], 0, true, r[5], r[6], true, &err);
        return (uint32_t)err;
    case OT_OTCloseProvider:
        ot_close(app, e);
        return 0;
    case OT_OTSetSynchronous: e->async = false; return 0;
    case OT_OTSetAsynchronous: e->async = true; return 0;
    case OT_OTIsSynchronous: return !e->async;
    case OT_OTSetBlocking: e->blocking = true; return 0;
    case OT_OTSetNonBlocking: e->blocking = false; return 0;
    case OT_OTIsBlocking: return e->blocking;
    case OT_OTInstallNotifier:                        /* (ref, notifier, context) */
        if (e->notifier)
            return (uint32_t)kOTStateChangeErr;
        e->notifier = r[4];
        e->context = r[5];
        e->told = 0;
        return 0;
    case OT_OTRemoveNotifier:
        e->notifier = 0;
        e->nq = 0;
        return 0;
    case OT_OTUseSyncIdleEvents:                      /* (ref, Boolean) */
        e->idle_events = (r[4] & 0xff) != 0;
        return 0;
    case OT_OTAckSends:
    case OT_OTDontAckSends:
        return 0;                                   /* OTSnd copies the data anyway */
    case OT_OTIsAckingSends:
        return 0;
    case OT_OTEnterNotifier:
        return 1;
    case OT_OTLeaveNotifier:
        return 0;
    case OT_OTCancelSynchronousCalls:
        return 0;
    case OT_OTBind: return (uint32_t)ot_bind(app, e, r[4], r[5]);
    case OT_OTUnbind:
        if (e->state != T_IDLE)
            return (uint32_t)kOTOutStateErr;
        ot_release(e);
        e->qlen = 0;
        e->port = 0;
        e->state = T_UNBND;
        if (e->async)
            ot_queue(e, T_UNBINDCOMPLETE, 0, 0);
        return 0;
    case OT_OTConnect: return (uint32_t)ot_connect(app, e, r[4], r[5]);
    case OT_OTRcvConnect: return (uint32_t)ot_rcv_connect(app, e, r[4]);
    case OT_OTListen: return (uint32_t)ot_listen(app, e, r[4]);
    case OT_OTAccept: return (uint32_t)ot_accept(app, e, r[4], r[5]);
    case OT_OTSnd: return (uint32_t)ot_snd(app, e, r[4], r[5]);
    case OT_OTRcv: return (uint32_t)ot_rcv(app, e, r[4], r[5], r[6]);
    case OT_OTSndUData: return (uint32_t)ot_snd_udata(app, e, r[4]);
    case OT_OTRcvUData: return (uint32_t)ot_rcv_udata(app, e, r[4], r[5]);
    case OT_OTRcvUDErr: return (uint32_t)kOTNoUDErrErr;
    case OT_OTSndOrderlyDisconnect: return (uint32_t)ot_snd_release(e);
    case OT_OTRcvOrderlyDisconnect: return (uint32_t)ot_rcv_release(app, e);
    case OT_OTSndDisconnect: return (uint32_t)ot_snd_disconnect(app, e, r[4]);
    case OT_OTRcvDisconnect: return (uint32_t)ot_rcv_disconnect(app, e, r[4]);
    case OT_OTLook: return ot_look(app, e);
    case OT_OTGetEndpointState:
        ot_fill(app, e);
        return e->state;
    case OT_OTCountDataBytes:                         /* (ref, OTByteCount *) */
        ot_fill(app, e);
        put32(r[4], e->blen);
        return e->blen ? 0 : (uint32_t)kOTNoDataErr;
    case OT_OTGetEndpointInfo:
        ot_info(r[4], e->kind);
        if (e->async)
            ot_queue(e, T_GETINFOCOMPLETE, 0, r[4]);
        return 0;
    case OT_OTGetProtAddress: return (uint32_t)ot_prot_address(app, e, r[4], r[5]);
    case OT_OTAlloc:                                  /* (ref, structType, fields, err *) */
    case OT_OTAllocInContext: {
        uint32_t s = ot_alloc(e, r[4], r[5], &err);
        put32(r[6], (uint32_t)err);
        return s;
    }
    case OT_OTFree: return (uint32_t)ot_free_struct(r[3], r[4]);

    case OT_OTInetStringToAddress: return (uint32_t)ot_string_to_address(app, e, r[4], r[5]);
    case OT_OTInetAddressToName:
        return (uint32_t)kOTNotSupportedErr;       /* no reverse lookups in the stack */
    case OT_OTInetHostToString: {                     /* (InetHost, char *) */
        char s[16];
        ot_host_string(r[3], s);
        if (ok_range(r[4], 16))
            memcpy(G(r[4]), s, strlen(s) + 1);
        return 0;
    }
    case OT_OTInetStringToHost: {                     /* (const char *, InetHost *) */
        char s[64];
        uint32_t ip;
        ot_cstr(r[3], s, sizeof s);
        if (!ot_parse_ip(s, &ip))
            return (uint32_t)kOTBadNameErr;
        put32(r[4], ip);
        return 0;
    }
    case OT_OTInitInetAddress:                        /* (InetAddress *, InetPort, InetHost) */
        if (ok_range(r[3], 16)) {
            memset(G(r[3]), 0, 16);
            wr16(r[3], AF_INET_);
            wr16(r[3] + 2, (uint16_t)r[4]);
            wr32(r[3] + 4, r[5]);
        }
        return 0;
    case OT_OTInitDNSAddress: {                       /* (DNSAddress *, char *): its size */
        char s[256];
        ot_cstr(r[4], s, sizeof s);
        uint32_t n = (uint32_t)strlen(s);
        if (!ok_range(r[3], 2 + n + 1))
            return 0;
        wr16(r[3], AF_DNS_);
        memcpy(G(r[3] + 2), s, n + 1);
        return 2 + n + 1;
    }
    case OT_OTInetGetInterfaceInfo: return (uint32_t)ot_interface_info(O, r[3], r[4]);

    case OT_OTAllocMem:
    case OT_OTAllocMemInContext:
        return (int32_t)r[3] > 0 ? NewPtr((Size)r[3]) : 0;
    case OT_OTFreeMem:
        if (r[3] && ok_range(r[3], 1))
            DisposePtr(r[3]);
        return 0;
    case OT_OTMemcpy:                                 /* (dest, src, n) */
    case OT_OTMemmove:
        if ((int32_t)r[5] > 0 && ok_range(r[3], r[5]) && ok_range(r[4], r[5]))
            memmove(G(r[3]), G(r[4]), r[5]);
        return 0;
    case OT_OTMemset:                                 /* (mem, fill, n) */
        if ((int32_t)r[5] > 0 && ok_range(r[3], r[5]))
            memset(G(r[3]), (int)(r[4] & 0xff), r[5]);
        return 0;
    case OT_OTMemzero:                                /* (mem, n) */
        if ((int32_t)r[4] > 0 && ok_range(r[3], r[4]))
            memset(G(r[3]), 0, r[4]);
        return 0;
    case OT_OTMemcmp:                                 /* (a, b, n): true if they are the same */
        if ((int32_t)r[5] <= 0)
            return 1;
        return ok_range(r[3], r[5]) && ok_range(r[4], r[5]) && !memcmp(G(r[3]), G(r[4]), r[5]);
    case OT_OTStrCopy:                                /* (dest, src) */
    case OT_OTStrCat: {
        char s[1024];
        ot_cstr(r[4], s, sizeof s);
        uint32_t d = r[3];
        if (k == OT_OTStrCat)
            while (ok_range(d, 1) && rd8(d))
                d++;
        if (ok_range(d, (uint32_t)strlen(s) + 1))
            memcpy(G(d), s, strlen(s) + 1);
        return 0;
    }
    case OT_OTStrLength: {
        uint32_t n = 0;
        while (ok_range(r[3] + n, 1) && rd8(r[3] + n))
            n++;
        return n;
    }
    case OT_OTStrEqual: {
        uint32_t i = 0;
        for (;; i++) {
            if (!ok_range(r[3] + i, 1) || !ok_range(r[4] + i, 1))
                return 0;
            if (rd8(r[3] + i) != rd8(r[4] + i))
                return 0;
            if (!rd8(r[3] + i))
                return 1;
        }
    }
    case OT_OTGetTimeStamp:                           /* (OTTimeStamp *): it; microseconds here */
        ot_put_stamp(r[3], ot_now());
        return r[3];
    case OT_OTSubtractTimeStamps:                     /* (result *, a *, b *): a - b */
        ot_put_stamp(r[3], ot_stamp(r[4]) - ot_stamp(r[5]));
        return r[3];
    case OT_OTElapsedMilliseconds:
        return (uint32_t)((ot_now() - ot_stamp(r[3])) / 1000);
    case OT_OTElapsedMicroseconds:
        return (uint32_t)(ot_now() - ot_stamp(r[3]));
    case OT_OTTimeStampInMilliseconds:
        return (uint32_t)(ot_stamp(r[3]) / 1000);
    case OT_OTTimeStampInMicroseconds:
        return (uint32_t)ot_stamp(r[3]);
    case OT_OTAtomicAdd32:                            /* (SInt32 add, SInt32 *): the new value */
        if (!ok_range(r[4], 4))
            return 0;
        wr32(r[4], rd32(r[4]) + r[3]);
        return rd32(r[4]);
    case OT_OTAtomicAdd16:
        if (!ok_range(r[4], 2))
            return 0;
        wr16(r[4], (uint16_t)(rd16(r[4]) + r[3]));
        return (uint32_t)(int32_t)(int16_t)rd16(r[4]);
    case OT_OTAtomicAdd8:
        if (!ok_range(r[4], 1))
            return 0;
        wr8(r[4], (uint8_t)(rd8(r[4]) + r[3]));
        return (uint32_t)(int32_t)(int8_t)rd8(r[4]);
    case OT_OTLIFOEnqueue:                            /* (OTLIFO *, OTLink *) */
        if (ok_range(r[3], 4) && ok_range(r[4], 4)) {
            wr32(r[4], rd32(r[3]));
            wr32(r[3], r[4]);
        }
        return 0;
    case OT_OTLIFODequeue: {
        if (!ok_range(r[3], 4))
            return 0;
        uint32_t l = rd32(r[3]);
        if (l && ok_range(l, 4)) {
            wr32(r[3], rd32(l));
            wr32(l, 0);
        }
        return l;
    }
    case OT_OTLIFOStealList: {
        if (!ok_range(r[3], 4))
            return 0;
        uint32_t l = rd32(r[3]);
        wr32(r[3], 0);
        return l;
    }
    case OT_OTReverseList: {                          /* (OTLink *): the new first */
        uint32_t prev = 0, l = r[3];
        for (int n = 0; l && ok_range(l, 4) && n < 1000000; n++) {
            uint32_t next = rd32(l);
            wr32(l, prev);
            prev = l;
            l = next;
        }
        return prev;
    }
    case OT_OTIdle:
        ot_deliver(app, true);
        return 0;
    case OT_OTDelay: {                                /* (UInt32 seconds) */
        uint64_t end = ot_now() + (uint64_t)r[3] * 1000000;
        for (int turn = 0; ot_now() < end; turn++) {
            ot_deliver(app, false);
            if (!ot_sleep(app, NULL, turn))
                break;
        }
        return 0;
    }
    }
    return (uint32_t)kOTNotSupportedErr;
}

static uint32_t ot_native(struct mac68k_app *app, int k) { return ot_call(app, k, app->pcpu.gpr); }

/* ---- 68k applications ----
 * A 68k application has no Code Fragment Manager to import the calls
 * from. It links Ninefold's glue (sdk68k/otglue68k.c, tools/otglue.py),
 * which makes each call a _Control call to this driver: reference number
 * OT68_REFNUM, csCode 'Nf', csParam the call's name (a C string), then the
 * address of its parameters (eight long words, the first lowest: the glue
 * widens 16- and 8-bit ones, which the 68k's C passes in two bytes), then
 * a long word for the result. A wrong csCode is controlErr; a name
 * Ninefold doesn't have ends the application, naming it. */
#define OT68_REFNUM (-66)                       /* unit 65 */
#define OT68_CSCODE 0x4E66

static int ot68_find(uint32_t name)
{
    char s[48];
    uint32_t n = 0;
    while (n < sizeof s - 1 && ok_range(name + n, 1) && rd8(name + n))
        s[n] = (char)rd8(name + n), n++;
    s[n] = 0;
    for (int k = 0; k < OT_COUNT; k++)
        if (!strcmp(ot_names[k], s))
            return k;
    return -1;
}

static bool ot68_control(struct mac68k_app *app, uint32_t pb)
{
    struct m68k_cpu *c = &app->cpu;
    if (!ok_range(pb, 40) || (int16_t)rd16(pb + 24) != OT68_REFNUM)
        return false;
    if (rd16(pb + 26) != OT68_CSCODE) {
        wr16(pb + 16, (uint16_t)-17);           /* controlErr */
        c->d[0] = (uint32_t)-17;
        return true;
    }
    int k = ot68_find(rd32(pb + 28));
    if (k < 0) {
        char s[48] = "";
        for (uint32_t i = 0, a = rd32(pb + 28); i < sizeof s - 1 && ok_range(a + i, 1) && rd8(a + i); i++)
            s[i] = (char)rd8(a + i), s[i + 1] = 0;
        end_app(app, "it called Open Transport's %s, which Ninefold doesn't have", s);
        return true;
    }
    uint32_t r[11] = { 0 }, args = rd32(pb + 32);
    for (int i = 0; i < 8; i++)
        if (ok_range(args + 4u * (uint32_t)i, 4))
            r[3 + i] = rd32(args + 4u * (uint32_t)i);
    uint32_t res = ot_call(app, k, r);
    if (app->done)
        return true;
    wr32(pb + 36, res);
    wr16(pb + 16, 0);
    c->d[0] = 0;
    return true;
}
