#pragma once
/*
 * Pocket Post's small web server, for a phone's browser (original code;
 * docs/POCKETPOST.md). One page, and what it asks for:
 *
 *   GET  /KEY              the page
 *   GET  /KEY/icon.png     its picture on a phone's Home Screen
 *   GET  /KEY/list?N       what has been sent either way, as soon as it isn't change number N any more
 *   GET  /KEY/get/ID       something sent from this computer
 *   POST /KEY/text         words, in UTF-8
 *   POST /KEY/file?NAME    a file's bytes
 *
 * KEY is the ten letters in the square code. Without them, or from outside
 * the house, there is nothing here. The program gives pp_... below.
 */
enum { PP_CONNS = 8, PP_REQ = 3000, PP_BUF = 32768, PP_TEXT = 4000, PP_ITEMS = 60, PP_KEY = 10, PP_SLICE = 393216 };
enum { PP_WORDS = 1, PP_FILE, PP_PICTURE };
struct pp_item {
    uint32_t id, when, size;
    uint8_t kind, mine, got, gone;      /* mine: from this computer; got: the phone has fetched it; gone: the file isn't there now */
    char name[64];                      /* in Mac Roman, as the file's is */
    FSSpec spec;
    char text[PP_TEXT + 1];             /* UTF-8 */
};
static struct pp_item *pp_item;         /* PP_ITEMS of them, the oldest first */
static int pp_n;
static uint32_t pp_next = 1, pp_change = 1;
static char pp_key[PP_KEY + 1];
static char pp_who[64] = "Ninefold";    /* whose computer, UTF-8 */
static const uint8_t *pp_page, *pp_icon;
static int pp_npage, pp_nicon;

/* ---- from the program ---- */
static void pp_news(struct pp_item *it);                        /* this has come */
static bool pp_coming(const char *name, uint32_t size, FSSpec *part);   /* an empty file to put it in; name in UTF-8 */
static bool pp_landed(const char *name, const FSSpec *part, struct pp_item *it);        /* all there: its own name, and it->name, spec, kind */
static bool pp_near(int sock);                                  /* it is a neighbour */

enum { PC_FREE, PC_READ, PC_TEXT, PC_FILE, PC_WAIT, PC_SEND, PC_END };
struct pp_conn {
    int state, sock, n;                 /* n: of the request */
    uint32_t t0, seen;                  /* ticks: asked, and last moved */
    uint32_t left, size;                /* of the body, or of the file going */
    uint32_t since, item;               /* the change it knows; the item it fetches */
    int16_t file;
    bool open, head;
    FSSpec part;
    char name[200];
    const uint8_t *fixed;               /* the page or the icon, after what is in buf */
    int nfixed, nbuf, at;
    char req[PP_REQ + 1];
    uint8_t *buf;
};
static struct pp_conn pc[PP_CONNS];
static int pp_listener = -1, pp_port;
static uint32_t pp_seen;                /* when a phone last asked: ticks, or 0 */
static char pp_phone[24];               /* "iPhone", "Android phone" ... */

static struct pp_item *pp_add(int kind, bool mine)
{
    if (pp_n == PP_ITEMS)
        memmove(pp_item, pp_item + 1, sizeof *pp_item * --pp_n);
    struct pp_item *it = &pp_item[pp_n++];
    memset(it, 0, sizeof *it);
    it->id = pp_next++, it->when = NFClockNow(), it->kind = (uint8_t)kind, it->mine = mine;
    pp_change++;
    return it;
}
static struct pp_item *pp_find(uint32_t id)
{
    for (int i = 0; i < pp_n; i++)
        if (pp_item[i].id == id)
            return &pp_item[i];
    return NULL;
}

/* ---- small things ---- */
static bool pp_begins(const char *s, const char *with)
{
    while (*with)
        if (*s++ != *with++)
            return false;
    return true;
}
static int pp_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static const char *pp_header(const char *req, const char *name)       /* what follows "name:", or NULL */
{
    for (const char *p = req; *p; p++) {
        if (*p != '\n')
            continue;
        const char *a = p + 1, *b = name;
        while (*b && pp_low(*a) == *b)
            a++, b++;
        if (*b || *a != ':')
            continue;
        a++;
        while (*a == ' ' || *a == '\t')
            a++;
        return a;
    }
    return NULL;
}
static bool pp_has(const char *s, const char *word)    /* before the line's end */
{
    for (; *s && *s != '\r' && *s != '\n'; s++)
        if (pp_begins(s, word))
            return true;
    return false;
}
static int pp_hex(int c) { return c >= '0' && c <= '9' ? c - '0' : pp_low(c) >= 'a' && pp_low(c) <= 'f' ? pp_low(c) - 'a' + 10 : -1; }
static bool pp_plain(const char *s, const char *end, char *out, int cap)       /* %20 and so on undone */
{
    int n = 0;
    while (s < end) {
        int c = (uint8_t)*s++;
        if (c == '%') {
            int a = s + 1 < end ? pp_hex(s[0]) : -1, b = s + 1 < end ? pp_hex(s[1]) : -1;
            if (a < 0 || b < 0)
                return false;
            c = a << 4 | b, s += 2;
        }
        if (!c)
            return false;
        if (n + 1 < cap)
            out[n++] = (char)c;
    }
    while (n && ((uint8_t)out[n - 1] & 0xc0) == 0x80 && n + 1 >= cap)   /* not half a letter at the end */
        n--;
    out[n] = 0;
    return true;
}
/* Only whole letters of UTF-8, and no codes but the ends of lines. */
static int pp_clean(char *s, int n)
{
    int k = 0;
    for (int i = 0; i < n;) {
        uint8_t c = (uint8_t)s[i];
        int m = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
        bool ok = m && i + m <= n;
        for (int j = 1; ok && j < m; j++)
            ok = ((uint8_t)s[i + j] & 0xc0) == 0x80;
        if (!ok) {
            i++;
            continue;
        }
        if (m > 1 || (c >= 32 && c != 127) || c == '\n' || c == '\t')
            for (int j = 0; j < m; j++)
                s[k++] = s[i + j];
        i += m;
    }
    s[k] = 0;
    return k;
}

/* ---- answers ---- */
static void pp_end(struct pp_conn *c, bool rudely)
{
    if (c->state == PC_FREE)
        return;
    if (c->open) {
        FSClose(c->file);
        if (c->part.name[0])
            FSpDelete(&c->part);        /* half of something */
    }
    if (rudely)
        NetTCPAbort(c->sock);
    else
        NetTCPClose(c->sock);
    uint8_t *buf = c->buf;
    memset(c, 0, sizeof *c);
    c->buf = buf;
}
static void pp_head(struct pp_conn *c, const char *status, const char *type, uint32_t len, const char *more)
{
    c->nbuf = ksnprintf((char *)c->buf, PP_BUF,
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nConnection: close\r\nCache-Control: no-store\r\n"
        "Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
        "Content-Security-Policy: default-src 'none'; img-src 'self' data: blob:; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; form-action 'none'; base-uri 'none'\r\n"
        "%s\r\n", status, type, len, more);
    c->at = 0, c->nfixed = 0, c->state = PC_SEND;
}
static void pp_say(struct pp_conn *c, const char *status, const char *words)
{
    char t[700];
    int n = ksnprintf(t, sizeof t, "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width\"><title>Pocket Post</title>"
                      "<body style=\"font:18px -apple-system,system-ui,sans-serif;max-width:22em;margin:18vh auto;padding:0 1.4em;color:#26283c;background:#f1f2fa\"><h2>Pocket Post</h2><p>%s</p>", words);
    pp_head(c, status, "text/html; charset=utf-8", (uint32_t)n, "");
    if (!c->head)
        memcpy(c->buf + c->nbuf, t, (size_t)n), c->nbuf += n;
}
static void pp_fixed(struct pp_conn *c, const char *type, const uint8_t *p, int n)
{
    pp_head(c, "200 OK", type, (uint32_t)n, "");
    if (!c->head)
        c->fixed = p, c->nfixed = n;
}
static int pp_json(char *to, int at, int cap, const char *s)   /* what goes between the quotes */
{
    for (; *s && at < cap - 8; s++) {
        uint8_t ch = (uint8_t)*s;
        if (ch == '"' || ch == '\\')
            to[at++] = '\\', to[at++] = (char)ch;
        else if (ch < 32 || ch == '<')
            at += ksnprintf(to + at, 8, "\\u%04x", ch);
        else
            to[at++] = (char)ch;
    }
    return at;
}
/* The newest first, as many as there is room for. */
static void pp_list(struct pp_conn *c)
{
    enum { HEAD = 1400 };
    char *t = (char *)c->buf + HEAD, name[200];
    int cap = PP_BUF - HEAD, n = ksnprintf(t, (size_t)cap, "{\"change\":%u,\"who\":\"", pp_change);
    n = pp_json(t, n, cap - 100, pp_who);
    n += ksnprintf(t + n, (size_t)(cap - n), "\",\"items\":[");
    for (int i = pp_n - 1, first = 1; i >= 0; i--) {
        const struct pp_item *it = &pp_item[i];
        int need = 300 + (int)strlen(it->text) * 2;
        if (n + need > cap - 400) {     /* long words full of quotation marks could still be longer: pp_json stops in time */
            if (n + 700 > cap)
                break;
            if (it->kind == PP_WORDS)
                continue;
        }
        struct when w = when_of(it->when);
        macroman_to_utf8((const uint8_t *)it->name, (int)strlen(it->name), name, sizeof name);
        n += ksnprintf(t + n, (size_t)(cap - n), "%s{\"id\":%u,\"mine\":%d,\"kind\":%d,\"size\":%u,\"gone\":%d,\"at\":\"%d:%02d\",\"name\":\"", first ? "" : ",", it->id, it->mine, it->kind, it->size, it->gone, w.hour, w.minute);
        n = pp_json(t, n, cap - 200, name);
        n += ksnprintf(t + n, (size_t)(cap - n), "\",\"text\":\"");
        n = pp_json(t, n, cap - 100, it->text);
        n += ksnprintf(t + n, (size_t)(cap - n), "\"}");
        first = 0;
    }
    n += ksnprintf(t + n, (size_t)(cap - n), "]}");
    pp_head(c, "200 OK", "application/json", (uint32_t)n, "");
    memmove(c->buf + c->nbuf, t, (size_t)n), c->nbuf += c->head ? 0 : n;
}
static const char *pp_type(const char *name, bool *shows)      /* shows: a browser may show it where it is, and no harm can be in it */
{
    static const struct { const char *ext, *type; bool shows; } k[] = {
        { ".jpg", "image/jpeg", true }, { ".jpeg", "image/jpeg", true }, { ".png", "image/png", true }, { ".gif", "image/gif", true }, { ".webp", "image/webp", true }, { ".bmp", "image/bmp", true },
        { ".txt", "text/plain; charset=utf-8", false }, { ".pdf", "application/pdf", false }, { ".mp3", "audio/mpeg", false }, { ".m4a", "audio/mp4", false }, { ".wav", "audio/wav", false },
        { ".mp4", "video/mp4", false }, { ".mov", "video/quicktime", false }, { ".zip", "application/zip", false },
    };
    int n = (int)strlen(name);
    for (int i = 0; i < (int)(sizeof k / sizeof k[0]); i++) {
        int m = (int)strlen(k[i].ext), j = 0;
        while (n > m && j < m && pp_low(name[n - m + j]) == k[i].ext[j])
            j++;
        if (j == m) {
            *shows = k[i].shows;
            return k[i].type;
        }
    }
    *shows = false;
    return "application/octet-stream";
}
static void pp_get(struct pp_conn *c, uint32_t id, bool keep)
{
    struct pp_item *it = pp_find(id);
    int32_t size = 0;
    char more[700], name[200];
    bool shows;
    if (!it || !it->mine || it->kind == PP_WORDS) {
        pp_say(c, "404 Not Found", "That isn't here any more.");
        return;
    }
    if (FSpOpenDF(&it->spec, fsRdPerm, &c->file) || GetEOF(c->file, &size) || size < 0) {
        it->gone = 1, pp_change++;
        pp_say(c, "404 Not Found", "That file has been moved or thrown away since.");
        return;
    }
    const char *type = pp_type(it->name, &shows);
    macroman_to_utf8((const uint8_t *)it->name, (int)strlen(it->name), name, sizeof name);
    memcpy(c->name, name, sizeof name);
    int n = ksnprintf(more, sizeof more, "Content-Disposition: %s; filename*=UTF-8''", shows && !keep ? "inline" : "attachment");
    for (const char *p = name; *p && n < (int)sizeof more - 12; p++) {
        int ch = (uint8_t)*p;
        if ((pp_low(ch) >= 'a' && pp_low(ch) <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_')
            more[n++] = (char)ch;
        else
            n += ksnprintf(more + n, 4, "%%%02X", ch);
    }
    ksnprintf(more + n, sizeof more - (size_t)n, "\r\n");
    pp_head(c, "200 OK", type, (uint32_t)size, more);
    if (c->head) {
        FSClose(c->file);
        return;
    }
    c->open = true, c->part.name[0] = 0, c->left = c->size = (uint32_t)size, c->item = id;
}

/* ---- what was asked ---- */
static void pp_file_done(struct pp_conn *c)
{
    struct pp_item it;
    FSClose(c->file), c->open = false;
    memset(&it, 0, sizeof it);
    if (!pp_landed(c->name, &c->part, &it)) {
        FSpDelete(&c->part);
        pp_say(c, "500 Oh Dear", "It couldn't be kept.");
        return;
    }
    struct pp_item *to = pp_add(it.kind, false);
    it.id = to->id, it.when = to->when, it.size = c->size;
    *to = it;
    pp_news(to);
    pp_head(c, "200 OK", "text/plain", 2, "");
    memcpy(c->buf + c->nbuf, "ok", 2), c->nbuf += 2;
}
static void pp_body(struct pp_conn *c, const uint8_t *p, int n)        /* some of it has come */
{
    n = (int)((uint32_t)n < c->left ? (uint32_t)n : c->left);
    if (c->state == PC_TEXT) {
        memcpy(c->buf + c->n, p, (size_t)n), c->n += n, c->left -= (uint32_t)n;
        if (c->left)
            return;
        c->n = pp_clean((char *)c->buf, c->n);
        if (c->n) {
            struct pp_item *it = pp_add(PP_WORDS, false);
            memcpy(it->text, c->buf, (size_t)c->n + 1);
            pp_news(it);
        }
        pp_head(c, "200 OK", "text/plain", 2, "");
        memcpy(c->buf + c->nbuf, "ok", 2), c->nbuf += 2;
        return;
    }
    int32_t k = n;
    if (n && (FSWrite(c->file, &k, p) || k != n)) {
        FSClose(c->file), c->open = false, FSpDelete(&c->part);
        pp_say(c, "507 Full", "The disk is full.");
        return;
    }
    c->left -= (uint32_t)n;
    if (!c->left)
        pp_file_done(c);
}
static void pp_answer(struct pp_conn *c, int body)     /* the request's head is all there, and ends at `body` */
{
    char *p = c->req;
    int extra = c->n - body;
    c->req[body - 1] = 0;
    bool get = pp_begins(p, "GET "), post = pp_begins(p, "POST ");
    c->head = pp_begins(p, "HEAD ");
    if (!get && !post && !c->head) {
        pp_say(c, "405 Not That", "That isn't something this page does.");
        return;
    }
    p += get ? 4 : 5;
    char *end = p;
    while (*end && *end != ' ' && *end != '\r' && *end != '\n')
        end++;
    /* the key, compared without hurrying where it goes wrong */
    unsigned wrong = *p != '/' || end - p < 1 + PP_KEY || !pp_key[0];
    for (int i = 0; !wrong && i < PP_KEY; i++)
        wrong |= (unsigned)(pp_low(p[1 + i]) ^ pp_key[i]) << 1;
    const char *q = p + 1 + PP_KEY;
    if (wrong || (q < end && *q != '/' && *q != '?')) {
        pp_say(c, "404 Not Found", "Point your phone's camera at the square in Pocket Post's window on your Ninefold, and it will bring you to the right page.");
        return;
    }
    const char *agent = pp_header(c->req, "user-agent");
    ksnprintf(pp_phone, sizeof pp_phone, "%s", !agent ? "phone" : pp_has(agent, "iPhone") ? "iPhone" : pp_has(agent, "iPad") ? "iPad" : pp_has(agent, "Android") ? "Android phone" : pp_has(agent, "Macintosh") || pp_has(agent, "Windows") || pp_has(agent, "Linux") ? "computer" : "phone");
    pp_seen = TickCount() | 1;
    if (q < end && *q == '/')
        q++;
    if (post) {
        const char *len = pp_header(c->req, "content-length");
        uint64_t n = 0;
        int digits = 0;
        for (; len && *len >= '0' && *len <= '9' && digits < 12; len++, digits++)
            n = n * 10 + (uint64_t)(*len - '0');
        if (!digits) {
            pp_say(c, "411 How Long", "It didn't say how long it was.");
            return;
        }
        static uint8_t first[PP_REQ + 1];
        memcpy(first, c->req + body, (size_t)extra);
        if (pp_begins(q, "text")) {
            if (n > PP_TEXT) {
                pp_say(c, "413 Too Long", "That is too many words for one note.");
                return;
            }
            c->n = 0, c->left = (uint32_t)n, c->state = PC_TEXT;
        } else if (pp_begins(q, "file?")) {
            uint32_t big = n >= 0x7fff0000u ? 0xffffffffu : (uint32_t)n;
            if (!pp_plain(q + 5, end, c->name, sizeof c->name) || !c->name[0])
                ksnprintf(c->name, sizeof c->name, "From My Phone");
            c->name[pp_clean(c->name, (int)strlen(c->name))] = 0;
            if (big == 0xffffffffu || !pp_coming(c->name, big, &c->part) || FSpOpenDF(&c->part, fsRdWrPerm, &c->file)) {
                c->part.name[0] = 0;
                pp_say(c, "507 Full", "There isn't room for it on the disk.");
                return;
            }
            c->open = true, c->size = c->left = (uint32_t)n, c->state = PC_FILE;
        } else {
            pp_say(c, "404 Not Found", "There is nothing of that name.");
            return;
        }
        pp_body(c, first, extra);
        return;
    }
    if (q >= end || *q == '?') {
        pp_fixed(c, "text/html; charset=utf-8", pp_page, pp_npage);
    } else if (pp_begins(q, "icon.png")) {
        pp_fixed(c, "image/png", pp_icon, pp_nicon);
    } else if (pp_begins(q, "list")) {
        uint32_t n = 0;
        for (q += 4 + (q[4] == '?'); *q >= '0' && *q <= '9'; q++)
            n = n * 10 + (uint32_t)(*q - '0');
        c->since = n, c->state = PC_WAIT, c->t0 = TickCount();
    } else if (pp_begins(q, "get/")) {
        uint32_t n = 0;
        for (q += 4; *q >= '0' && *q <= '9'; q++)
            n = n * 10 + (uint32_t)(*q - '0');
        pp_get(c, n, *q == '?');
    } else {
        pp_say(c, "404 Not Found", "There is nothing of that name.");
    }
}

/* ---- often ---- */
static void pp_send(struct pp_conn *c, uint32_t now)
{
    int sent = 0;
    while (sent < PP_SLICE) {
        const uint8_t *p = c->buf + c->at;
        int n = c->nbuf - c->at;
        if (!n && c->nfixed) {
            p = c->fixed, n = c->nfixed;
        } else if (!n && c->open) {
            int32_t k = (int32_t)(c->left < PP_BUF ? c->left : PP_BUF);
            OSErr e = k ? FSRead(c->file, &k, c->buf) : eofErr;
            if (!c->left) {
                FSClose(c->file), c->open = false;
                struct pp_item *it = pp_find(c->item);
                if (it && !it->got)
                    it->got = 1, pp_change++;
                continue;
            }
            if ((e && e != eofErr) || k <= 0) {
                pp_end(c, true);        /* it got shorter meanwhile: the phone must not think that is all */
                return;
            }
            c->left -= (uint32_t)k, c->nbuf = k, c->at = 0;
            continue;
        }
        if (!n) {
            pp_end(c, false);
            return;
        }
        int k = NetTCPSend(c->sock, p, n);
        if (k == -11 || !k)
            return;
        if (k < 0) {
            pp_end(c, true);
            return;
        }
        if (c->at < c->nbuf)
            c->at += k;
        else
            c->fixed += k, c->nfixed -= k;
        sent += k, c->seen = now;
    }
}
static void pp_serve(struct pp_conn *c, uint32_t now)
{
    static uint8_t in[PP_BUF];
    if (c->state == PC_READ) {
        int k = NetTCPReceive(c->sock, c->req + c->n, PP_REQ - c->n);
        if (k > 0) {
            int from = c->n > 3 ? c->n - 3 : 0;
            c->n += k, c->seen = now, c->req[c->n] = 0;
            for (int i = from; i + 4 <= c->n; i++)
                if (!memcmp(c->req + i, "\r\n\r\n", 4)) {
                    pp_answer(c, i + 4);
                    break;
                }
            if (c->state == PC_READ && c->n >= PP_REQ)
                pp_say(c, "431 Too Much", "That was a very long question.");
        } else if (k != -11) {
            pp_end(c, true);
            return;
        }
    }
    for (int all = 0; (c->state == PC_TEXT || c->state == PC_FILE) && all < PP_SLICE;) {
        int k = NetTCPReceive(c->sock, in, c->left < PP_BUF ? (int)c->left : PP_BUF);
        if (k == -11)
            break;
        if (k <= 0) {
            pp_end(c, true);
            return;
        }
        c->seen = now, all += k, pp_seen = now | 1;
        pp_body(c, in, k);
    }
    if (c->state == PC_WAIT) {
        uint8_t b;
        if (NetTCPReceive(c->sock, &b, 1) != -11) {     /* gone to sleep in a pocket */
            pp_end(c, true);
            return;
        }
        pp_seen = now | 1, c->seen = now;
        if (c->since != pp_change || now - c->t0 > 20 * 60)
            pp_list(c);
    }
    if (c->state == PC_SEND)
        pp_send(c, now);
    if (c->state != PC_FREE && now - c->seen > (c->state == PC_READ && !c->n ? 6u : 45u) * 60)     /* a browser keeps one ready, and may never use it */
        pp_end(c, true);
}
static void pp_close(void)
{
    for (int i = 0; i < PP_CONNS; i++)
        pp_end(&pc[i], true);
    if (pp_listener >= 0)
        NetTCPClose(pp_listener);
    pp_listener = -1;
}
static void pp_tick(bool can)
{
    uint32_t now = TickCount();
    if (!can) {
        if (pp_listener >= 0)
            pp_close();
        return;
    }
    if (pp_listener < 0) {
        static uint32_t tried;
        if (tried && now - tried < 60)
            return;
        tried = now | 1;
        for (int k = 0; k < 6 && pp_listener < 0; k++)
            pp_listener = NetTCPListen((uint16_t)(pp_port = 8090 + k));
        pp_change++;
        return;
    }
    for (int i = 0; i < PP_CONNS; i++) {
        struct pp_conn *c = &pc[i];
        if (c->state == PC_FREE) {
            int s = NetTCPAccept(pp_listener);
            if (s < 0)
                continue;
            if (!pp_near(s)) {
                NetTCPAbort(s);
                continue;
            }
            c->sock = s, c->state = PC_READ, c->seen = now;
        }
        pp_serve(c, now);
    }
}
/* What is on its way: how much of it has come, and its whole size; 0: nothing. */
static uint32_t pp_busy(uint32_t *done, const char **name, bool *to_phone)
{
    for (int i = 0; i < PP_CONNS; i++)
        if (pc[i].open && pc[i].size) {
            *done = pc[i].size - pc[i].left, *to_phone = !pc[i].part.name[0], *name = pc[i].name;
            return pc[i].size;
        }
    return 0;
}
static bool pp_here(void) { return pp_seen && TickCount() - pp_seen < 8 * 60; }
