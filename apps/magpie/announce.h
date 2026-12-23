#pragma once
/*
 * Asking trackers who else has a torrent (part of torrent.h): over HTTP
 * and HTTPS (BEP 3, 23) and UDP (BEP 15). Every tracker of a torrent is
 * asked, a few at a time. Original code.
 */
enum { ASKS = 4, A_FREE = 0, A_NAME, A_CONNECT, A_SEND, A_READ, A_UDP };
struct ask {
    int state, t, k, h, sent, n, hops, tries, event;    /* k: which tracker; h: the connection */
    bool tls, linked;                   /* linked: the UDP tracker has given us a connection id */
    uint32_t since, ip, tx;
    uint64_t link;
    char host[128], path[TT_URL * 2], url[TT_URL * 2];
    uint16_t port;
    uint8_t buf[32768];
};
static struct ask asks[ASKS];
enum { EV_NONE, EV_DONE, EV_START, EV_STOP };           /* as UDP trackers number them */

static bool url_split(struct ask *a, const char *u)     /* scheme://host[:port]/path */
{
    int def = 80, n = 0;
    a->tls = same_start(u, "https://");
    bool udp = same_start(u, "udp://");
    if (a->tls)
        def = 443;
    if (!a->tls && !udp && !same_start(u, "http://"))
        return false;
    u += udp ? 6 : a->tls ? 8 : 7;
    while (*u && *u != ':' && *u != '/' && *u != '?' && n < (int)sizeof a->host - 1)
        a->host[n++] = *u++;
    a->host[n] = 0;
    int port = 0;
    if (*u == ':')
        for (u++; *u >= '0' && *u <= '9' && port < 65536; u++)
            port = port * 10 + *u - '0';
    a->port = (uint16_t)(port ? port : def);
    if (!n || port > 65535 || (udp && !port) || (*u && *u != '/' && *u != '?'))
        return false;
    ksnprintf(a->path, sizeof a->path, "%s%s", *u == '/' ? "" : "/", u);
    for (char *p = a->path; *p; p++)
        if (*p == '#')
            *p-- = 0;
    a->state = A_NAME;
    a->h = udp ? -2 : -1;
    a->since = tt_now;
    a->n = a->sent = 0;
    return true;
}
static int64_t bytes_left(const struct torrent *t) { return t->m.files ? t->left : 1 << 14; }
static void ask_http(struct ask *a)             /* the request, in buf */
{
    const struct torrent *t = &tts[a->t];
    struct out o = { a->buf, 0, sizeof a->buf, false };
    static const char hex[] = "0123456789ABCDEF", *const event[4] = { "", "&event=completed", "&event=started", "&event=stopped" };
    char b[400];
    bool query = false;
    for (const char *p = a->path; *p; p++)
        query |= *p == '?';
    o_s(&o, "GET ");
    o_s(&o, a->path);
    if (!a->hops) {                             /* where it was sent on to, all this is in the address already */
        o_s(&o, query ? "&info_hash=" : "?info_hash=");
        for (int i = 0; i < 20; i++) {
            char e[3] = { '%', hex[t->hash[i] >> 4], hex[t->hash[i] & 15] };
            o_raw(&o, e, 3);
        }
        ksnprintf(b, sizeof b, "&peer_id=%s&port=%d&uploaded=%lld&downloaded=%lld&left=%lld&compact=1&numwant=%d&key=%08x%s", (const char *)tt_id, tt_port,
                  (long long)t->up, (long long)t->down, (long long)bytes_left(t), a->event == EV_STOP ? 0 : 80, get32(tt_id + 12), event[a->event]);
        o_s(&o, b);
    }
    ksnprintf(b, sizeof b, " HTTP/1.0\r\nHost: %s:%d\r\nUser-Agent: Magpie/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n", a->host, a->port);
    o_s(&o, b);
    a->n = o.n;
    a->sent = 0;
}
static void ask_close(struct ask *a)
{
    if (a->h >= 0) {
        if (a->tls)
            NetTLSClose(a->h);
        else
            NetTCPAbort(a->h);
    }
    a->h = -1;
}
static void ask_over(struct ask *a, const char *why, int interval)      /* why NULL: it answered */
{
    struct torrent *t = &tts[a->t];
    ask_close(a);
    a->state = A_FREE;
    if (a->k >= t->ntr)
        return;
    struct tracker *k = &t->tr[a->k];
    k->busy = false;
    ksnprintf(k->say, sizeof k->say, "%s", why ? why : "Working");
    if (a->event == EV_STOP) {
        k->begun = false;
        k->next = tt_now;
        return;
    }
    if (why) {
        k->fails = MIN(k->fails + 1, 6);
        k->next = tt_now + (uint32_t)((60 * SEC) << MIN(k->fails, 5));
        return;
    }
    k->fails = 0;
    k->begun = true;
    k->told_done |= a->event == EV_DONE || (a->event == EV_START && tt_done(t));
    k->next = tt_now + (uint32_t)lim(interval, 120, 7200) * SEC;
}
static void tracker_says(struct ask *a, const uint8_t *p, int n)        /* what an HTTP tracker sent */
{
    struct torrent *t = &tts[a->t];
    struct tracker *k = &t->tr[a->k];
    struct be d = be_whole(p, n), peers = be_get(d, "peers"), v = { NULL, NULL };
    const uint8_t *s;
    int m;
    int64_t x, every = 1800;
    char why[80];
    if (!be_is(d, 'd')) {
        ask_over(a, "It gave an answer that makes no sense", 0);
        return;
    }
    if (be_get_text(d, "failure reason", &s, &m)) {
        int i = 0;
        for (; i < MIN(m, 79); i++)
            why[i] = (char)(s[i] >= 32 && s[i] < 127 ? s[i] : ' ');
        why[i] = 0;
        ask_over(a, why, 0);
        return;
    }
    if (be_get_int(d, "interval", &x) && x > 0 && x < 100000)
        every = x;
    if (be_get_int(d, "min interval", &x) && x > every && x < 100000)
        every = x;
    if (be_get_int(d, "complete", &x))
        k->seeds = (int)lim(x, 0, 1000000);
    if (be_get_int(d, "incomplete", &x))
        k->peers = (int)lim(x, 0, 1000000);
    if (be_text(peers, &s, &m))
        peers_found(t, s, m);
    else if (be_is(peers, 'l'))
        while (be_next(peers, &v)) {            /* the old long way */
            char ip[20];
            uint32_t at;
            if (be_get_text(v, "ip", &s, &m) && m < 20 && be_get_int(v, "port", &x) && x > 0 && x < 65536) {
                memcpy(ip, s, (size_t)m);
                ip[m] = 0;
                if (NetParseAddress(ip, &at))
                    peer_found(t, at, (uint16_t)x);
            }
        }
    ask_over(a, NULL, (int)every);
}
static const char *head_line(const uint8_t *b, int n, const char *key, int *len)        /* a line of an HTTP answer's head */
{
    for (int i = 0; i + 1 < n; i++)
        if (b[i] == '\n' && same_start((const char *)b + i + 1, key)) {
            const char *s = (const char *)b + i + 1 + strlen(key);
            while (*s == ' ')
                s++;
            int k = 0;
            while (s[k] && s[k] != '\r' && s[k] != '\n')
                k++;
            *len = k;
            return s;
        }
    return NULL;
}
static int unchunk(uint8_t *b, int n)
{
    int at = 0, out = 0;
    for (;;) {
        int k = 0, any = 0;
        while (at < n && hex_of(b[at]) >= 0 && k < 1 << 20)
            k = k << 4 | hex_of(b[at++]), any = 1;
        while (at < n && b[at] != '\n')
            at++;
        at++;
        if (!any || !k || at + k > n)
            return out;
        memmove(b + out, b + at, (size_t)k);
        out += k;
        at += k + 2;
    }
}
static void http_over(struct ask *a)            /* it has all come */
{
    int h = 0, code = 0, m;
    a->buf[a->n] = 0;
    while (h + 3 < a->n && memcmp(a->buf + h, "\r\n\r\n", 4) && memcmp(a->buf + h, "\n\n", 2))
        h++;
    if (!same_start((const char *)a->buf, "http/1.") || h + 3 >= a->n) {
        ask_over(a, a->n ? "It gave an answer that makes no sense" : "It said nothing", 0);
        return;
    }
    for (int i = 9; i < 12; i++)
        code = code * 10 + (a->buf[i] >= '0' && a->buf[i] <= '9' ? a->buf[i] - '0' : 0);
    uint8_t *body = a->buf + h + (a->buf[h] == '\r' ? 4 : 2);
    int n = (int)(a->buf + a->n - body);
    const char *s;
    if (code >= 301 && code <= 308 && code != 304 && (s = head_line(a->buf, h + 1, "location:", &m)) && m < (int)sizeof a->url - 1 && a->hops < 4) {
        char u[sizeof a->url];
        memcpy(u, s, (size_t)m);
        u[m] = 0;
        ask_close(a);
        a->hops++;
        if (u[0] == '/')
            ksnprintf(a->url, sizeof a->url, "%s://%s:%d%s", a->tls ? "https" : "http", a->host, a->port, u);
        else
            ksnprintf(a->url, sizeof a->url, "%s", u);
        if (same_start(a->url, "udp") || !url_split(a, a->url))
            ask_over(a, "It sent us somewhere we can't go", 0);
        return;
    }
    if ((s = head_line(a->buf, h + 1, "transfer-encoding:", &m)) && same_start(s, "chunked"))
        n = unchunk(body, n);
    if (code != 200 && !(n && *body == 'd')) {
        char why[40];
        ksnprintf(why, sizeof why, "It answered with error %d", code);
        ask_over(a, why, 0);
        return;
    }
    tracker_says(a, body, n);
}
static void udp_ask(struct ask *a)              /* BEP 15 */
{
    const struct torrent *t = &tts[a->t];
    uint8_t b[98];
    memset(b, 0, sizeof b);
    a->tx = tt_random();
    a->since = tt_now;
    if (!a->linked) {
        put32(b, 0x417);
        put32(b + 4, 0x27101980);
        put32(b + 12, a->tx);
        NetUDPSend(tt_udp, a->ip, a->port, b, 16);
        return;
    }
    put32(b, (uint32_t)(a->link >> 32));
    put32(b + 4, (uint32_t)a->link);
    put32(b + 8, 1);
    put32(b + 12, a->tx);
    memcpy(b + 16, t->hash, 20);
    memcpy(b + 36, tt_id, 20);
    int64_t v[3] = { t->down, bytes_left(t), t->up };
    for (int i = 0; i < 3; i++) {
        put32(b + 56 + 8 * i, (uint32_t)(v[i] >> 32));
        put32(b + 60 + 8 * i, (uint32_t)v[i]);
    }
    put32(b + 80, (uint32_t)a->event);
    put32(b + 88, get32(tt_id + 12));
    put32(b + 92, a->event == EV_STOP ? 0 : 80);
    b[96] = (uint8_t)(tt_port >> 8);
    b[97] = (uint8_t)tt_port;
    NetUDPSend(tt_udp, a->ip, a->port, b, 98);
}
static bool udp_says(uint32_t ip, const uint8_t *p, int n)      /* true: it was a tracker's */
{
    for (int i = 0; i < ASKS; i++) {
        struct ask *a = &asks[i];
        if (a->state != A_UDP || a->ip != ip || n < 8 || get32(p + 4) != a->tx)
            continue;
        uint32_t act = get32(p);
        struct torrent *t = &tts[a->t];
        if (act == 0 && n >= 16 && !a->linked) {
            a->link = (uint64_t)get32(p + 8) << 32 | get32(p + 12);
            a->linked = true;
            a->tries = 0;
            udp_ask(a);
        } else if (act == 1 && n >= 20 && a->linked) {
            t->tr[a->k].peers = (int)MIN(get32(p + 12), 1000000u);
            t->tr[a->k].seeds = (int)MIN(get32(p + 16), 1000000u);
            peers_found(t, p + 20, n - 20);
            ask_over(a, NULL, (int)MIN(get32(p + 8), 100000u));
        } else if (act == 3) {
            char why[80];
            int k = 0;
            for (; k < MIN(n - 8, 79); k++)
                why[k] = (char)(p[8 + k] >= 32 && p[8 + k] < 127 ? p[8 + k] : ' ');
            why[k] = 0;
            ask_over(a, why, 0);
        }
        return true;
    }
    return false;
}

/* One name is looked up at a time. 0: ip is set; E_AGAIN: not yet. */
static int look_up(const char *name, uint32_t *ip)
{
    static char now[128];
    static uint32_t since;
    if (NetParseAddress(name, ip))
        return 0;
    if (strcmp(now, name)) {
        if (now[0] && tt_now - since < 8 * SEC)
            return E_AGAIN;
        ksnprintf(now, sizeof now, "%s", name);
        since = tt_now;
    }
    int r = NetLookup(name, ip);
    if (r == E_AGAIN && tt_now - since < 8 * SEC)
        return r;
    now[0] = 0;
    return r == E_AGAIN ? E_TIMEOUT : r;
}
static void ask_step(struct ask *a)
{
    uint32_t gone = tt_now - a->since;
    int r;
    if (!tts[a->t].state) {
        ask_close(a);
        a->state = A_FREE;
        return;
    }
    switch (a->state) {
    case A_NAME:
        if (a->tls) {
            if ((a->h = NetTLSConnect(a->host, a->port)) < 0) {
                ask_over(a, "It couldn't be reached", 0);
                break;
            }
            a->state = A_CONNECT;
            break;
        }
        r = look_up(a->host, &a->ip);
        if (r == E_AGAIN && gone < 20 * SEC)
            break;
        if (r) {
            ask_over(a, "No such address was found", 0);
        } else if (a->h == -2) {
            a->state = A_UDP;
            a->linked = false;
            a->tries = 0;
            udp_ask(a);
        } else if ((a->h = NetTCPConnect(a->ip, a->port)) < 0) {
            ask_over(a, "It couldn't be reached", 0);
        } else {
            a->state = A_CONNECT;
        }
        break;
    case A_CONNECT:
        r = a->tls ? NetTLSState(a->h) : NetTCPState(a->h);
        if (r == (a->tls ? 1 : (int)kNetEstablished)) {
            ask_http(a);
            a->state = A_SEND;
            a->since = tt_now;
        } else if (a->tls && r < 0) {
            char why[80];
            ksnprintf(why, sizeof why, "%s", NetTLSErrorText(r));
            ask_over(a, why, 0);
        } else if ((!a->tls && r == kNetClosed) || gone > 20 * SEC) {
            ask_over(a, "It couldn't be reached", 0);
        }
        break;
    case A_SEND:
        while (a->sent < a->n) {
            r = a->tls ? NetTLSSend(a->h, a->buf + a->sent, a->n - a->sent) : NetTCPSend(a->h, a->buf + a->sent, a->n - a->sent);
            if (r == E_AGAIN || r == 0)
                break;
            if (r < 0) {
                ask_over(a, "The connection was lost", 0);
                return;
            }
            a->sent += r;
        }
        if (a->sent == a->n) {
            a->state = A_READ;
            a->n = 0;
        } else if (gone > 20 * SEC) {
            ask_over(a, "It didn't answer", 0);
        }
        break;
    case A_READ:
        for (;;) {
            int room = (int)sizeof a->buf - 1 - a->n;
            r = !room ? 0 : a->tls ? NetTLSReceive(a->h, a->buf + a->n, room) : NetTCPReceive(a->h, a->buf + a->n, room);
            if (r > 0) {
                a->n += r;
                continue;
            }
            if (r != E_AGAIN) {
                http_over(a);
                return;
            }
            break;
        }
        if (gone > 30 * SEC)
            ask_over(a, "It didn't answer", 0);
        break;
    case A_UDP:
        if (gone > (uint32_t)(5 * SEC) << MIN(a->tries, 2)) {
            if (++a->tries > 3)
                ask_over(a, "It didn't answer", 0);
            else
                udp_ask(a);
        }
        break;
    }
}
static void ask_forget(int t)
{
    for (int i = 0; i < ASKS; i++)
        if (asks[i].state && asks[i].t == t) {
            ask_close(&asks[i]);
            asks[i].state = A_FREE;
        }
}
static bool announce_busy(void)
{
    for (int i = 0; i < ASKS; i++)
        if (asks[i].state)
            return true;
    for (int i = 0; i < TT_MOST; i++)
        for (int k = 0; k < tts[i].ntr && tts[i].announce_end; k++)
            if (tts[i].tr[k].begun)
                return true;
    return false;
}
static void announce_step(void)
{
    static int turn;
    for (int i = 0; i < ASKS; i++) {
        struct ask *a = &asks[i];
        if (a->state) {
            ask_step(a);
            continue;
        }
        for (int j = 0; j < TT_MOST * TT_TRACKERS && !a->state; j++) {
            int at = (turn + j) % (TT_MOST * TT_TRACKERS), ti = at / TT_TRACKERS, k = at % TT_TRACKERS;
            struct torrent *t = &tts[ti];
            if (k >= t->ntr || t->tr[k].busy)
                continue;
            struct tracker *r = &t->tr[k];
            bool bye = t->announce_end && r->begun;
            if (!bye && (t->announce_end || !due(r->next) || (t->state != T_RUN && t->state != T_META)))
                continue;
            a->t = ti;
            a->k = k;
            a->hops = 0;
            a->event = bye ? EV_STOP : !r->begun ? EV_START : tt_done(t) && !r->told_done ? EV_DONE : EV_NONE;
            r->busy = true;
            ksnprintf(r->say, sizeof r->say, "Asking...");
            turn = at + 1;
            if (!url_split(a, r->url) || (a->h == -2 && tt_udp < 0))
                ask_over(a, "Magpie can't use this kind of tracker", 0);
        }
    }
}
