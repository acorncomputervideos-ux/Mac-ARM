#pragma once
/*
 * Ninefold Navigator - fetching (0.83; original code): one thing from a web
 * server, a step at a time, so that nothing else waits. Pages, pictures
 * and saved files each have their own struct fetch, and several go on at
 * once. It uses only the Net... calls and TickCount: tests/host/
 * test_fetch.c runs it on a PC against a real HTTP server.
 *
 * What comes goes to the owner: `headed` once, when the server has said
 * what it is; `take` for each piece of the body (chunked coding undone);
 * then the state is F_DONE, or F_FAILED with `title` and `why` for people.
 */
enum { F_IDLE, F_LOOK, F_JOIN, F_SEND, F_HEAD, F_BODY, F_DONE, F_FAILED };
#define F_BUSY(f) ((f)->state >= F_LOOK && (f)->state <= F_BODY)
#define FETCH_HEAD_MAX 24576
#define FETCH_POST_MAX 32768
#define FETCH_COOKIES 6000

static int64_t fetch_now(void);         /* seconds since 1970, from the includer */

struct fetch {
    int state;
    char url[BW_URL_MAX];               /* where it is now (redirections followed) */
    struct bw_url u;
    struct bw_http h;                   /* after `headed` */
    bool (*headed)(struct fetch *f);    /* false: not wanted: it stops */
    bool (*take)(struct fetch *f, const char *d, int n);        /* false: enough, thank you */
    void *owner;
    uint32_t got;                       /* bytes of the body so far */
    bool cut;                           /* it ended before all of it had come */
    char title[64], why[200];
    char from[128];                     /* the host whose page asked for it; "": the person did */
    bool part;                          /* a part of that page: a picture, a style sheet */
    bool secret;                        /* for a private tab: its cookies are others */
    bool fresh;                         /* past what servers on the way have kept */
    /* its own */
    const char *accept;
    const char *post_type;              /* NULL: a form's */
    const char *extra;                  /* more lines for the head, each with its CR LF, or NULL */
    const char *method;                 /* NULL: GET, or POST. Else its own, and `extra` says what its body is */
    const char *body;                   /* what goes with it, if not `post`: it stays there till the end */
    int body_n;
    int conn, redirects, req_n, req_sent, body_sent, head_n;
    bool tls, is_post;
    uint32_t ip, since;
    struct bw_chunks chunks;
    char post[FETCH_POST_MAX];
    char req[BW_URL_MAX + FETCH_COOKIES + 9000];
    char head[FETCH_HEAD_MAX];
};

/* Who is asking: its own name, and that it reads today's HTML. ("Mozilla/4.0",
 * as it said before, had sites send pages meant for browsers of 1998.) */
#ifndef BROWSER_AGENT
#define BROWSER_AGENT "Mozilla/5.0 (Ninefold; ARM64) NinefoldNavigator/4.0"
#endif

static void fetch_hang_up(struct fetch *f)
{
    if (f->conn >= 0) {
        if (f->tls)
            NetTLSClose(f->conn);
        else if (f->state == F_BODY)
            NetTCPClose(f->conn);
        else
            NetTCPAbort(f->conn);
    }
    f->conn = -1;
}

static void fetch_stop(struct fetch *f)
{
    if (F_BUSY(f))
        fetch_hang_up(f);
    f->state = F_IDLE;
}

static void fetch_fail(struct fetch *f, const char *title, const char *why)
{
    fetch_hang_up(f);
    f->state = F_FAILED;
    ksnprintf(f->title, sizeof f->title, "%s", title);
    ksnprintf(f->why, sizeof f->why, "%s", why);
}

/* May this server be sent its cookies, and leave some? The parts of a page
 * that come from another site may not: they would tell it who reads what. */
static bool fetch_cookies(const struct fetch *f) { return !f->part || same_site(f->u.host, f->from); }

/* The cookies in the head of a reply. */
static void fetch_keep_cookies(struct fetch *f, int head_len)
{
    for_secret = f->secret;
    for (int i = 0; i < head_len && fetch_cookies(f);) {
        int e = i;
        while (e < head_len && f->head[e] != '\n')
            e++;
        int end = e > i && f->head[e - 1] == '\r' ? e - 1 : e;
        if (bw_starts(f->head + i, (size_t)(end - i), "set-cookie:"))
            cookie_set(&f->u, f->head + i + 11, end - i - 11, fetch_now());
        i = e + 1;
    }
}

/* The address in f->url: ask for it. */
static void fetch_ask(struct fetch *f)
{
    f->conn = -1;
    f->head_n = f->req_sent = f->body_sent = 0;
    f->got = 0;
    f->cut = false;
    memset(&f->chunks, 0, sizeof f->chunks);
    f->since = TickCount();
    if (!bw_url_parse(f->url, &f->u) || !(bw_eq(f->u.scheme, "http") || bw_eq(f->u.scheme, "https")) || !f->u.host[0]) {
        fetch_fail(f, "That address doesn't work", "The browser reads http:// and https:// addresses.");
        return;
    }
    f->u.frag[0] = 0;
    f->tls = bw_eq(f->u.scheme, "https");
    char host[160], len[32] = "";
    if (f->u.port)
        ksnprintf(host, sizeof host, "%s:%d", f->u.host, f->u.port);
    else
        ksnprintf(host, sizeof host, "%s", f->u.host);
    const char *own = f->method;
    bool form = f->is_post && !own, has_body = f->is_post || (own && (f->body_n || bw_eq(own, "POST") || bw_eq(own, "PUT") || bw_eq(own, "PATCH")));
    if (f->is_post && !f->body)
        f->body = f->post, f->body_n = (int)strlen(f->post);
    if (has_body)
        ksnprintf(len, sizeof len, "Content-Length: %d\r\n", f->body_n);
    static char mine[FETCH_COOKIES];
    bool cross = f->from[0] && !same_site(f->u.host, f->from);
    mine[0] = 0;
    for_secret = f->secret;
    if (fetch_cookies(f) && !(cross && has_body))     /* (no site sends another's forms in someone's name) */
        cookies_for(&f->u, cross, fetch_now(), mine, sizeof mine);
    f->req_n = ksnprintf(f->req, sizeof f->req,
                         "%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: " BROWSER_AGENT "\r\n%s%s%s"
                         "Accept-Encoding: identity\r\nConnection: close\r\n%s%s%s%s%s%s%s%s%s\r\n",
                         own ? own : f->is_post ? "POST" : "GET", f->u.path, host, f->accept ? "Accept: " : "", f->accept ? f->accept : "", f->accept ? "\r\n" : "",
                         f->extra ? f->extra : "", form ? "Content-Type: " : "", form ? f->post_type ? f->post_type : "application/x-www-form-urlencoded" : "",
                         form ? "\r\n" : "", len, mine[0] ? "Cookie: " : "", mine, mine[0] ? "\r\n" : "", f->fresh ? "Cache-Control: no-cache\r\n" : "");
    if (!has_body)
        f->body_n = 0;
    if (f->req_n >= (int)sizeof f->req) {
        fetch_fail(f, "That address is too long", "The browser can't send it whole.");
        return;
    }
    if (f->tls) {
        f->conn = NetTLSConnect(f->u.host, (uint16_t)(f->u.port ? f->u.port : 443));
        if (f->conn < 0)
            fetch_fail(f, "Can't make a secure connection", NetTLSErrorText(f->conn));
        else
            f->state = F_JOIN;
        return;
    }
    f->state = F_LOOK;
}

/* post: what a form sends, or NULL. fetch_ask(f) sends it off; from, part
 * and fresh can be set before that. */
static void fetch_ready(struct fetch *f, const char *url, const char *post, const char *accept)
{
    fetch_stop(f);
    ksnprintf(f->url, sizeof f->url, "%s", url);
    f->accept = accept;
    f->post_type = f->extra = f->method = f->body = NULL;
    f->body_n = 0;
    f->part = f->fresh = f->secret = false;
    f->from[0] = 0;
    f->redirects = 0;
    f->is_post = post != NULL;
    ksnprintf(f->post, sizeof f->post, "%s", post ? post : "");
    f->title[0] = f->why[0] = 0;
}

/* A piece of the body, as it came. false: that was all. */
static bool fetch_body(struct fetch *f, char *d, int n)
{
    if (f->h.chunked)
        n = (int)bw_chunk_feed(&f->chunks, d, (size_t)n);
    else if (f->h.length >= 0 && (long)f->got + n > f->h.length)
        n = (int)(f->h.length - (long)f->got);
    f->got += (uint32_t)n;
    if (n > 0 && !f->take(f, d, n)) {
        f->cut = true;
        return false;
    }
    return f->h.chunked ? !f->chunks.done : f->h.length < 0 || (long)f->got < f->h.length;
}

/* The head has come, all head_len bytes of it. false: nothing more to do now. */
static bool fetch_headed(struct fetch *f, int head_len)
{
    if (f->h.status >= 100 && f->h.status < 200) {      /* "carry on": the real one follows */
        f->head_n -= head_len;
        memmove(f->head, f->head + head_len, (size_t)f->head_n);
        return f->head_n > 0;
    }
    fetch_keep_cookies(f, head_len);
    if (f->h.status >= 300 && f->h.status < 400 && f->h.too_far) {
        fetch_fail(f, "That address is too long", "The server sends the browser to one that it can't read whole.");
        return false;
    }
    if (f->h.status >= 300 && f->h.status < 400 && f->h.status != 304 && f->h.location[0]) {
        fetch_hang_up(f);
        if (++f->redirects > 8) {
            fetch_fail(f, "Too many redirections", "The server sent the browser round in circles.");
            return false;
        }
        static char next[BW_URL_MAX];
        bw_url_resolve(f->url, f->h.location, next, sizeof next);
        ksnprintf(f->url, sizeof f->url, "%s", next);
        if (f->h.status != 307 && f->h.status != 308 && (!f->method || f->h.status == 303 || bw_eq(f->method, "POST"))) {
            f->is_post = false;
            f->method = f->body = NULL;
            f->body_n = 0;
        }
        fetch_ask(f);
        return false;
    }
    f->state = F_BODY;
    if (!f->headed(f)) {
        fetch_stop(f);
        return false;
    }
    f->since = TickCount();                     /* (it may have asked someone where to put it) */
    bool more = f->h.status != 204 && f->h.status != 304 && (f->h.chunked || f->h.length != 0);
    if (more && f->head_n > head_len)
        more = fetch_body(f, f->head + head_len, f->head_n - head_len);
    if (!more) {
        fetch_hang_up(f);
        f->state = F_DONE;
    }
    return more;
}

/* Ticks since something last happened. `now` may be a little older than
 * that: below nothing, not four billion. */
static int32_t fetch_waited(const struct fetch *f, uint32_t now) { return (int32_t)(now - f->since); }

/* Call it every time round the event loop while F_BUSY. */
static void fetch_step(struct fetch *f)
{
    static char buf[8192];
    uint32_t now = TickCount();
    if (f->state == F_LOOK) {
        int e = NetParseAddress(f->u.host, &f->ip) ? 0 : NetLookup(f->u.host, &f->ip);
        if (e == E_AGAIN) {
            if (fetch_waited(f, now) > 15 * 60)
                fetch_fail(f, "No answer from the name server", "Looking up the server's address took too long.");
            return;
        }
        if (e < 0) {
            char d[200];
            ksnprintf(d, sizeof d, "There is no server called \"%s\", or the name server couldn't be reached.", f->u.host);
            fetch_fail(f, "Can't find the server", d);
            return;
        }
        f->conn = NetTCPConnect(f->ip, (uint16_t)(f->u.port ? f->u.port : 80));
        if (f->conn < 0) {
            fetch_fail(f, "Can't connect", "The network refused to open a connection.");
            return;
        }
        f->state = F_JOIN;
        f->since = now;
    }
    if (f->state == F_JOIN) {
        int st = f->tls ? NetTLSState(f->conn) : NetTCPState(f->conn);
        if (f->tls && st < 0) {
            fetch_fail(f, "Can't make a secure connection", NetTLSErrorText(st));
            return;
        }
        if (!f->tls && (st == kNetClosed || fetch_waited(f, now) > 20 * 60)) {
            fetch_fail(f, "Can't connect to the server", "It didn't accept the connection (it may be down, or not serve the web).");
            return;
        }
        if (f->tls ? !st : st != kNetEstablished) {
            if (fetch_waited(f, now) > 45 * 60)
                fetch_fail(f, "Can't connect to the server", "It took too long to answer.");
            return;
        }
        f->state = F_SEND;
        f->since = now;
    }
    if (f->state == F_SEND) {
        while (f->req_sent < f->req_n || f->body_sent < f->body_n) {
            bool first = f->req_sent < f->req_n;
            const char *p = first ? f->req + f->req_sent : f->body + f->body_sent;
            int left = first ? f->req_n - f->req_sent : f->body_n - f->body_sent;
            int k = f->tls ? NetTLSSend(f->conn, p, left) : NetTCPSend(f->conn, p, left);
            if (k == E_AGAIN || k == 0) {
                if (fetch_waited(f, now) > 30 * 60)
                    fetch_fail(f, "The connection failed", "The request couldn't be sent.");
                return;
            }
            if (k < 0) {
                fetch_fail(f, "The connection failed", "The request couldn't be sent.");
                return;
            }
            *(first ? &f->req_sent : &f->body_sent) += k;
            f->since = now;
        }
        f->state = F_HEAD;
    }
    for (int turn = 0; turn < 16 && (f->state == F_HEAD || f->state == F_BODY); turn++) {
        bool head = f->state == F_HEAD;
        char *to = head ? f->head + f->head_n : buf;
        int room = head ? FETCH_HEAD_MAX - f->head_n : (int)sizeof buf;
        int k = f->tls ? NetTLSReceive(f->conn, to, room) : NetTCPReceive(f->conn, to, room);
        if (k == E_AGAIN)
            break;
        if (k <= 0) {                           /* it has hung up */
            if (head && k < 0 && f->tls) {
                fetch_fail(f, "The secure connection was broken", NetTLSErrorText(k));
            } else if (head) {
                fetch_fail(f, "The server sent nothing back", "The connection closed without a proper reply.");
            } else if (k < 0 && f->tls && k != E_CONNRESET) {   /* meddled with */
                fetch_fail(f, "The secure connection was broken", NetTLSErrorText(k));
            } else {                            /* its way of saying "that's all", unless more was promised */
                f->cut = f->h.chunked ? !f->chunks.done : f->h.length >= 0 ? (long)f->got < f->h.length : k < 0;
                fetch_hang_up(f);
                f->state = F_DONE;
            }
            return;
        }
        f->since = now;
        if (!head) {
            if (!fetch_body(f, buf, k)) {
                fetch_hang_up(f);
                f->state = F_DONE;
                return;
            }
            continue;
        }
        f->head_n += k;
        int n;
        while (f->state == F_HEAD && (n = bw_http_head(f->head, (size_t)f->head_n, &f->h)) != 0) {
            if (n < 0) {
                fetch_fail(f, "That isn't a web server", "It answered in a way the browser doesn't understand.");
                return;
            }
            if (!fetch_headed(f, n))
                break;
        }
        if (f->state == F_HEAD && f->head_n >= FETCH_HEAD_MAX) {
            fetch_fail(f, "That isn't a web server", "Its reply began with far too much.");
            return;
        }
    }
    if ((f->state == F_HEAD || f->state == F_BODY) && fetch_waited(f, now) > 30 * 60) {
        if (f->state == F_HEAD) {
            fetch_fail(f, "The server didn't answer", "Nothing came back for 30 seconds.");
        } else {
            f->cut = true;
            fetch_hang_up(f);
            f->state = F_DONE;
        }
    }
}
