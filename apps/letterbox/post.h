#pragma once
/*
 * Letterbox: the talk with the mail servers (0.89; original code;
 * docs/LETTERBOX.md). Letters are read with IMAP (RFC 3501, with MOVE,
 * RFC 6851, and UIDPLUS, RFC 4315, where there) and sent with SMTP
 * (RFC 5321, 4954, 3207). A step at a time, so that nothing else waits.
 * The password goes only down a line that is already secure: there is no
 * way to turn that off.
 *
 * It uses only the Net... calls and TickCount: tests/host/test_post.c
 * runs it on a PC against pretend servers. What comes of it goes to
 * im_news, im_letter, im_failed and sm_over, which the includer has.
 */
#include "apps/letterbox/mime.h"

enum { PO_IN = 3700000, PO_OUT = 3700000, PO_FETCH = 3500000, IM_MAX = 1000, IM_PAGE = 50, IM_FOLDERS = 60, IM_JOBS = 48 };

/* ---- the lists ---- */
enum { FO_PLAIN, FO_INBOX, FO_DRAFTS, FO_SENT, FO_ARCHIVE, FO_JUNK, FO_TRASH, FO_ALL };        /* what a folder is for */
struct im_folder { char wire[160], name[64]; int kind; };              /* as the server writes it, and as we do */
struct im_head { uint32_t uid; int seq, size; bool seen, starred, answered; int64_t date; char from[64], addr[120], to[64], subject[160]; };
static struct im_folder im_folder[IM_FOLDERS];
static struct im_head im_head[IM_MAX];         /* in the server's order: oldest first */
static int im_folders, im_heads;

static void im_news(int n);                    /* n letters came that haven't been read */
static void im_letter(uint32_t uid, const char *msg, int n, bool cut);
static void im_failed(const char *why);
static void sm_over(const char *why);          /* NULL: it was sent */

/* ---- a line to a server ---- */
struct po_line { int c; bool tls; uint32_t since; };
static int po_write(struct po_line *l, const void *p, int n)           /* bytes, 0 for not yet, or an error */
{
    int k = l->tls ? NetTLSSend(l->c, p, n) : NetTCPSend(l->c, p, n);
    return k == E_AGAIN ? 0 : k;
}
static int po_read(struct po_line *l, void *p, int n)                  /* the same; -1: over */
{
    int k = l->tls ? NetTLSReceive(l->c, p, n) : NetTCPReceive(l->c, p, n);
    return k == E_AGAIN ? 0 : k == 0 ? -1 : k;
}
static void po_hang_up(struct po_line *l)
{
    if (l->c >= 0) {
        if (l->tls)
            NetTLSClose(l->c);
        else
            NetTCPAbort(l->c);
    }
    l->c = -1;
}
static bool po_late(const struct po_line *l, int seconds) { return (int32_t)(TickCount() - l->since) > seconds * 60; }
/* "imap.example.org:993" in two */
static void po_host(const char *s, char *host, int cap, uint16_t *port, int usual)
{
    int k = 0, v = 0;
    while (s[k] && s[k] != ':' && k < cap - 1)
        host[k] = s[k], k++;
    host[k] = 0;
    if (s[k] == ':')
        while (s[++k] >= '0' && s[k] <= '9')
            v = MIN(v * 10 + s[k] - '0', 65535);
    *port = (uint16_t)(v ? v : usual);
}
static int po_plain(char *o, int cap, const char *user, const char *pass)      /* \0user\0pass in base64 */
{
    uint8_t t[600];
    int k = 0;
    t[k++] = 0;
    k += ml_to_utf8((char *)t + k, 250, user, (int)strlen(user));
    t[k++] = 0;
    k += ml_to_utf8((char *)t + k, 250, pass, (int)strlen(pass));
    int n = ml_base64(o, cap, t, k, false);
    memset(t, 0, sizeof t);
    return n;
}
static char po_why[300];
static const char *po_say(const char *what, const char *s, int n)      /* with the server's own words */
{
    char t[180];
    while (n && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' '))
        n--;
    int k = ml_roman(t, 170, (const uint8_t *)s, MIN(n, 160), CS_UTF8);
    for (int i = 0; i < k; i++)
        if ((uint8_t)t[i] < 32)
            t[i] = ' ';
    t[k] = 0;
    ksnprintf(po_why, sizeof po_why, k ? "%s The server said: %s" : "%s", what, t);
    return po_why;
}

/* ---- reading: IMAP ---- */
enum { J_NONE, J_CAPS, J_LOGIN, J_LIST, J_SELECT, J_HEADS, J_BODY, J_STORE, J_COPY, J_MOVE, J_KILL, J_EXPUNGE, J_APPEND, J_NOOP };
enum { IM_OFF, IM_JOIN, IM_HELLO, IM_SIGN, IM_READY };
struct im_job { int kind, folder, a, b; uint32_t uid; const char *data; const char *what; };
static struct {
    struct po_line l;
    int step, tag, in, scan;            /* bytes in im_in, and how far it has been looked through */
    int skip;                           /* bytes of a literal still to pass over */
    struct im_job now, job[IM_JOBS];    /* the one being answered, and those to come */
    int jobs;
    char out[1200];
    int nout, sent;
    const char *more;                   /* to be sent when the server says "+" */
    int nmore, more_sent;
    bool go, plain, move, uidplus;      /* go: it has said so */
    int want, selected;                 /* folders: the one to show, the one the server has open; -1 none */
    int exists, known, low;             /* letters there; the last and first of which we have the heads */
    bool first;                         /* these are the first heads of a folder */
    char user[128], pass[128];
    char auth[900];
} im = { .l = { .c = -1 }, .want = -1, .selected = -1 };
static char im_in[PO_IN], po_out[PO_OUT];

static void im_off(void)
{
    po_hang_up(&im.l);
    memset(im.pass, 0, sizeof im.pass);
    memset(im.auth, 0, sizeof im.auth);
    memset(im.out, 0, sizeof im.out);
    im.step = IM_OFF;
    im.jobs = im.in = im.scan = im.skip = im.nout = im.nmore = 0;
    im.more = NULL;
    im.now.kind = J_NONE;
    im.selected = -1;
}
static void im_stop(const char *why)
{
    im_off();
    im_failed(why);
}
static bool im_busy(void) { return im.step != IM_OFF && (im.step != IM_READY || im.jobs || (im.now.kind && im.now.kind != J_NOOP)); }
static bool im_add(struct im_job j, bool next)
{
    if (im.jobs == IM_JOBS)
        return false;
    if (next) {
        memmove(im.job + 1, im.job, (size_t)im.jobs * sizeof *im.job);
        im.job[0] = j;
    } else {
        im.job[im.jobs] = j;
    }
    im.jobs++;
    return true;
}
static struct im_head *im_find(uint32_t uid)
{
    for (int i = 0; i < im_heads; i++)
        if (im_head[i].uid == uid)
            return &im_head[i];
    return NULL;
}
static void im_drop(int i)
{
    im_heads--;
    memmove(im_head + i, im_head + i + 1, (size_t)(im_heads - i) * sizeof *im_head);
}
static void im_begin(const char *server, const char *user, const char *pass)
{
    char host[128];
    uint16_t port;
    im_off();
    im.want = -1;
    im_heads = im_folders = 0;
    im.plain = im.move = im.uidplus = false;
    ksnprintf(im.user, sizeof im.user, "%s", user);
    ksnprintf(im.pass, sizeof im.pass, "%s", pass);
    po_host(server, host, sizeof host, &port, 993);
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        im_stop("This computer is not connected to a network. See the Network control panel.");
        return;
    }
    im.l.tls = true;
    im.l.since = TickCount();
    im.l.c = NetTLSConnect(host, port);
    if (im.l.c < 0)
        im_stop(NetTLSErrorText(im.l.c));
    else
        im.step = IM_JOIN;
}

/* What the user asks for */
static void im_open(int folder)
{
    if (folder < 0 || folder >= im_folders)
        return;
    im.want = folder;
    im_heads = 0;
    im.exists = im.known = im.low = 0;
    im_add((struct im_job){ .kind = J_SELECT, .folder = folder }, false);
}
static bool im_older(void)              /* fifty more; false: that is all */
{
    if (im.selected != im.want || im.low <= 1 || im_heads + IM_PAGE > IM_MAX)
        return false;
    for (int i = 0; i < im.jobs; i++)
        if (im.job[i].kind == J_HEADS)
            return true;
    return im.now.kind == J_HEADS || im_add((struct im_job){ .kind = J_HEADS, .a = MAX(im.low - IM_PAGE, 1), .b = im.low - 1 }, false);
}
static void im_fetch(uint32_t uid)      /* a letter not yet asked for goes before one no longer wanted */
{
    for (int i = im.jobs - 1; i >= 0; i--)
        if (im.job[i].kind == J_BODY) {
            im.jobs--;
            memmove(im.job + i, im.job + i + 1, (size_t)(im.jobs - i) * sizeof *im.job);
        }
    im_add((struct im_job){ .kind = J_BODY, .uid = uid, .folder = im.want }, false);
}
static void im_mark(uint32_t uid, const char *what)            /* "+FLAGS.SILENT (\\Seen)" */
{
    struct im_head *h = im_find(uid);
    if (h && ml_is(what + 14, "(\\Seen)"))
        h->seen = *what == '+';
    else if (h && ml_is(what + 14, "(\\Flagged)"))
        h->starred = *what == '+';
    else if (h && ml_is(what + 14, "(\\Answered)"))
        h->answered = *what == '+';
    im_add((struct im_job){ .kind = J_STORE, .uid = uid, .what = what, .folder = im.want }, false);
}
static void im_put(uint32_t uid, int folder)                   /* moved there; -1: gone for good */
{
    struct im_job j = { .kind = folder < 0 ? J_KILL : im.move ? J_MOVE : J_COPY, .uid = uid, .a = folder, .folder = im.want };
    if (im_add(j, false))
        for (int i = 0; i < im_heads; i++)
            if (im_head[i].uid == uid) {
                im_drop(i);
                break;
            }
}
static bool im_keep(int folder, const char *msg, int n)        /* a copy of what was sent */
{
    return im.step == IM_READY && im_add((struct im_job){ .kind = J_APPEND, .folder = folder, .data = msg, .a = n }, false);
}

/* ---- what the server says ---- */
static bool im_word(const char *s, int n, const char *w)       /* the word is in the list s */
{
    int k = (int)strlen(w);
    for (int i = 0; i + k <= n; i++)
        if (ml_same(s + i, w, k) && (i == 0 || s[i - 1] == ' ' || s[i - 1] == '(' || s[i - 1] == '[') &&
            (i + k == n || s[i + k] == ' ' || s[i + k] == ')' || s[i + k] == ']' || s[i + k] == '\r'))
            return true;
    return false;
}
/* A value at s[*i]: (a list), "a string", {a literal} or a word. */
static void im_value(const char *s, int n, int *i, int *from, int *len)
{
    int j = *i;
    *from = j;
    *len = 0;
    if (j >= n)
        return;
    if (s[j] == '"') {
        *from = ++j;
        while (j < n && s[j] != '"')
            j += s[j] == '\\' ? 2 : 1;
        j = MIN(j, n);
        *len = j - *from;
        *i = MIN(j + 1, n);
    } else if (s[j] == '{') {
        int64_t v = 0;
        while (++j < n && s[j] >= '0' && s[j] <= '9')
            v = MIN(v * 10 + s[j] - '0', 1000000000);
        while (j < n && s[j] != '\n')
            j++;
        j = MIN(j + 1, n);
        *from = j;
        *len = (int)MIN(v, n - j);
        *i = j + *len;
    } else if (s[j] == '(') {
        int deep = 0;
        for (; j < n; ) {
            if (s[j] == '(')
                deep++, j++;
            else if (s[j] == ')') {
                j++;
                if (!--deep)
                    break;
            } else if (s[j] == '"' || s[j] == '{') {
                int a, b, k = j;
                im_value(s, n, &k, &a, &b);
                j = MAX(k, j + 1);
            } else
                j++;
        }
        *len = j - *from;
        *i = j;
    } else {
        while (j < n && s[j] != ' ' && s[j] != ')' && s[j] != '\r')
            j++;
        *len = j - *from;
        *i = j;
    }
}
static int im_number(const char *s, int n, int *i)
{
    int64_t v = 0;
    while (*i < n && s[*i] == ' ')
        ++*i;
    while (*i < n && s[*i] >= '0' && s[*i] <= '9') {
        v = MIN(v * 10 + s[*i] - '0', 0x7fffffff);
        ++*i;
    }
    return (int)v;
}
/* Folder names are in a UTF-7 of their own (RFC 3501, 5.1.3). */
static void im_folder_name(const char *s, char *o, int cap)
{
    int k = 0;
    for (int i = 0; s[i] && k + 5 < cap; i++) {
        if (s[i] != '&') {
            o[k++] = s[i];
            continue;
        }
        if (s[i + 1] == '-') {
            o[k++] = '&';
            i++;
            continue;
        }
        uint32_t v = 0, high = 0;
        int bits = 0;
        for (i++; s[i] && s[i] != '-'; i++) {
            int c = s[i] == ',' ? 63 : ml_b64(s[i]);
            if (c < 0)
                break;
            v = v << 6 | (uint32_t)c;
            if ((bits += 6) >= 16) {
                bits -= 16;
                uint32_t u = v >> bits & 0xffff;
                if (u >= 0xd800 && u < 0xdc00)
                    high = u;
                else if (k + 5 < cap) {
                    k += tk_put_roman(o + k, high ? 0x10000 + ((high & 1023) << 10 | (u & 1023)) : u);
                    high = 0;
                }
            }
        }
        if (!s[i])
            break;
    }
    o[k] = 0;
}
static void im_on_list(const char *s, int n)                   /* (\HasNoChildren \Sent) "/" "Sent" */
{
    int i = 0, a, b, fa, fb;
    im_value(s, n, &i, &fa, &fb);
    while (i < n && s[i] == ' ')
        i++;
    im_value(s, n, &i, &a, &b);
    char sep = b == 1 ? s[a] : 0;
    while (i < n && s[i] == ' ')
        i++;
    im_value(s, n, &i, &a, &b);
    if (!b || b >= (int)sizeof im_folder[0].wire || im_word(s + fa, fb, "\\Noselect") || im_word(s + fa, fb, "\\NonExistent") || im_folders == IM_FOLDERS)
        return;
    struct im_folder *f = &im_folder[im_folders];
    char t[160];
    int k = 0;
    for (int j = 0; j < b; j++) {
        uint8_t c = (uint8_t)s[a + j];
        if (c < 32 || c == 127)
            return;
        if (c == '\\' && j + 1 < b)
            c = (uint8_t)s[a + ++j];
        f->wire[k++] = (char)c;
    }
    f->wire[k] = 0;
    im_folder_name(f->wire, t, sizeof t);
    char *leaf = t;                     /* "[Gmail]/Sent Mail" is Sent Mail; other folders keep where they are */
    if ((ml_begins(t, "[Gmail]") || ml_begins(t, "[Google Mail]") || ml_begins(t, "INBOX")) && sep)
        for (char *p = t; *p; p++)
            if (*p == sep) {
                leaf = p + 1;
                break;
            }
    ml_copy(f->name, sizeof f->name, leaf, 63);
    static const struct { char flag[12]; int kind; } use[] = { { "\\Drafts", FO_DRAFTS }, { "\\Sent", FO_SENT }, { "\\Archive", FO_ARCHIVE }, { "\\Junk", FO_JUNK }, { "\\Trash", FO_TRASH }, { "\\All", FO_ALL } };
    static const struct { char name[18]; int kind; } usual[] = { { "Drafts", FO_DRAFTS }, { "Draft", FO_DRAFTS }, { "Sent", FO_SENT }, { "Sent Messages", FO_SENT }, { "Sent Items", FO_SENT }, { "Sent Mail", FO_SENT },
        { "Archive", FO_ARCHIVE }, { "Junk", FO_JUNK }, { "Spam", FO_JUNK }, { "Bulk", FO_JUNK }, { "Junk E-mail", FO_JUNK }, { "Trash", FO_TRASH }, { "Bin", FO_TRASH }, { "Deleted Messages", FO_TRASH }, { "Deleted Items", FO_TRASH } };
    f->kind = FO_PLAIN;
    bool told = false;
    if (ml_is(f->wire, "INBOX")) {
        f->kind = FO_INBOX;
        ksnprintf(f->name, sizeof f->name, "Inbox");
    }
    for (int j = 0; !f->kind && j < 6; j++)
        if (im_word(s + fa, fb, use[j].flag))
            f->kind = use[j].kind, told = true;
    for (int j = 0; !f->kind && j < 15; j++)
        if (ml_is(leaf, usual[j].name))
            f->kind = usual[j].kind;
    for (int j = 0; f->kind && j < im_folders; j++)            /* one of each: the one the server points out */
        if (im_folder[j].kind == f->kind) {
            if (told)
                im_folder[j].kind = FO_PLAIN;
            else
                f->kind = FO_PLAIN;
        }
    im_folders++;
}
static void im_sort_folders(void)       /* the useful ones on top, the rest by name */
{
    for (int i = 1; i < im_folders; i++)
        for (int j = i; j > 0; j--) {
            struct im_folder *a = &im_folder[j - 1], *b = &im_folder[j], t;
            int ka = a->kind ? a->kind : 99, kb = b->kind ? b->kind : 99, d = ka - kb;
            for (int k = 0; !d && k < (int)sizeof a->name; k++) {
                d = ml_lower((uint8_t)a->name[k]) - ml_lower((uint8_t)b->name[k]);
                if (!a->name[k])
                    break;
            }
            if (d <= 0)
                break;
            t = *a, *a = *b, *b = t;
        }
}
static int im_kind(int kind)            /* the folder for that; -1: none */
{
    for (int i = 0; i < im_folders; i++)
        if (im_folder[i].kind == kind)
            return i;
    return -1;
}
static int im_fresh;                    /* unread ones among the heads now coming */
static void im_on_fetch(int seq, const char *s, int n)         /* (UID 7 FLAGS (\Seen) BODY[...] {99}...) */
{
    uint32_t uid = 0;
    int i = 1, size = -1, flags = -1, nflags = 0, head = -1, nhead = 0, body = -1, nbody = 0;
    while (i < n && s[i] != ')') {
        while (i < n && s[i] == ' ')
            i++;
        int a = i, from, len;
        while (i < n && s[i] != ' ' && s[i] != ')') {
            if (s[i] == '[')
                while (i < n && s[i] != ']')
                    i++;
            i++;
        }
        i = MIN(i, n);
        int k = i - a;
        while (i < n && s[i] == ' ')
            i++;
        im_value(s, n, &i, &from, &len);
        if (k == 3 && ml_same(s + a, "UID", 3))
            uid = (uint32_t)im_number(s, n, &(int){ from });
        else if (k == 5 && ml_same(s + a, "FLAGS", 5))
            flags = from, nflags = len;
        else if (k == 11 && ml_same(s + a, "RFC822.SIZE", 11))
            size = im_number(s, n, &(int){ from });
        else if (k > 5 && ml_same(s + a, "BODY[", 5)) {
            if (s[a + 5] == ']')
                body = from, nbody = len;
            else
                head = from, nhead = len;
        } else if (!k)
            break;
    }
    if (im.selected != im.want)
        return;                         /* of a folder no longer looked at */
    if (body >= 0 && uid) {
        struct im_head *h = im_find(uid);
        if (h)
            h->seen = true;
        im_letter(uid, s + body, nbody, nbody >= PO_FETCH);
    }
    struct im_head *h = NULL;
    for (int j = 0; j < im_heads; j++)
        if (im_head[j].seq == seq && (!uid || im_head[j].uid == uid))
            h = &im_head[j];
    if (!h && head >= 0 && uid && im_heads < IM_MAX && !im_find(uid)) {
        int j = im_heads;
        while (j > 0 && im_head[j - 1].seq > seq)
            j--;
        memmove(im_head + j + 1, im_head + j, (size_t)(im_heads - j) * sizeof *im_head);
        im_heads++;
        h = &im_head[j];
        memset(h, 0, sizeof *h);
        h->uid = uid;
        h->seq = seq;
        h->size = size;
        char t[1000];
        int at = 0;
        ml_header(s + head, nhead, "From", t, sizeof t);
        ml_person(t, &at, h->from, sizeof h->from, h->addr, sizeof h->addr);
        if (!h->from[0])
            ml_copy(h->from, sizeof h->from, h->addr, 63);
        char addr[120];
        ml_header(s + head, nhead, "To", t, sizeof t);
        at = addr[0] = 0;
        ml_person(t, &at, h->to, sizeof h->to, addr, sizeof addr);
        if (!h->to[0])
            ml_copy(h->to, sizeof h->to, addr, 63);
        ml_header(s + head, nhead, "Subject", t, sizeof t);
        ml_words(t, h->subject, sizeof h->subject);
        ml_header(s + head, nhead, "Date", t, sizeof t);
        h->date = ml_date(t);
        im_fresh += flags >= 0 && !im_word(s + flags, nflags, "\\Seen");
    }
    if (h && flags >= 0) {
        h->seen = im_word(s + flags, nflags, "\\Seen");
        h->starred = im_word(s + flags, nflags, "\\Flagged");
        h->answered = im_word(s + flags, nflags, "\\Answered");
        if (im_word(s + flags, nflags, "\\Deleted"))
            im_drop((int)(h - im_head));
    }
}
static void im_on_caps(const char *s, int n)
{
    im.plain = im_word(s, n, "AUTH=PLAIN");
    im.move = im_word(s, n, "MOVE");
    im.uidplus = im_word(s, n, "UIDPLUS");
}
static void im_send(const char *text)   /* a command, its tag in front */
{
    im.nout = ksnprintf(im.out, sizeof im.out, "L%d %s\r\n", ++im.tag, text);
    im.sent = 0;
    im.go = false;
    im.l.since = TickCount();
}
static void im_quote(char *o, int cap, const char *s)
{
    int k = 0;
    o[k++] = '"';
    for (; *s && k + 3 < cap; s++) {
        if (*s == '"' || *s == '\\')
            o[k++] = '\\';
        o[k++] = *s;
    }
    o[k++] = '"';
    o[k] = 0;
}
static void im_start(struct im_job j)
{
    char t[1100], q[400];
    im.now = j;
    im.more = NULL;
    bool here = im.selected == im.want && im.selected >= 0;
    switch (j.kind) {
    case J_CAPS: im_send("CAPABILITY"); return;
    case J_LOGIN:
        if (im.plain) {
            int n = po_plain(im.auth, sizeof im.auth - 2, im.user, im.pass);
            im.auth[n++] = '\r', im.auth[n++] = '\n';
            im.more = im.auth;
            im.nmore = n;
            im.more_sent = 0;
            im_send("AUTHENTICATE PLAIN");
        } else {
            char u[270], p[270];
            im_quote(u, sizeof u, im.user);
            im_quote(p, sizeof p, im.pass);
            ksnprintf(t, sizeof t, "LOGIN %s %s", u, p);
            im_send(t);
            memset(t, 0, sizeof t);
            memset(p, 0, sizeof p);
        }
        return;
    case J_LIST: im_send("LIST \"\" \"*\""); return;
    case J_SELECT:
        if (j.folder != im.want)
            break;
        im.selected = -1;
        im.exists = 0;
        im_quote(q, sizeof q, im_folder[j.folder].wire);
        ksnprintf(t, sizeof t, "SELECT %s", q);
        im_send(t);
        return;
    case J_HEADS:
        if (!here || j.a > j.b || j.a < 1)
            break;
        im_fresh = 0;
        ksnprintf(t, sizeof t, "FETCH %d:%d (UID FLAGS RFC822.SIZE BODY.PEEK[HEADER.FIELDS (FROM TO SUBJECT DATE)])", j.a, j.b);
        im_send(t);
        return;
    case J_BODY:
        if (!here || j.folder != im.selected)
            break;
        ksnprintf(t, sizeof t, "UID FETCH %u (UID BODY[]<0.%d>)", (unsigned)j.uid, PO_FETCH);
        im_send(t);
        return;
    case J_STORE: case J_KILL: case J_EXPUNGE: case J_COPY: case J_MOVE:
        if (j.folder != im.selected)
            break;
        if (j.kind == J_STORE)
            ksnprintf(t, sizeof t, "UID STORE %u %s", (unsigned)j.uid, j.what);
        else if (j.kind == J_KILL)
            ksnprintf(t, sizeof t, "UID STORE %u +FLAGS.SILENT (\\Deleted \\Seen)", (unsigned)j.uid);
        else if (j.kind == J_EXPUNGE)
            ksnprintf(t, sizeof t, "UID EXPUNGE %u", (unsigned)j.uid);
        else {
            im_quote(q, sizeof q, im_folder[j.a].wire);
            ksnprintf(t, sizeof t, "UID %s %u %s", j.kind == J_MOVE ? "MOVE" : "COPY", (unsigned)j.uid, q);
        }
        im_send(t);
        return;
    case J_APPEND:
        im_quote(q, sizeof q, im_folder[j.folder].wire);
        ksnprintf(t, sizeof t, "APPEND %s (\\Seen) {%d}", q, j.a);
        im.more = j.data;
        im.nmore = j.a;
        im.more_sent = 0;
        im_send(t);
        return;
    case J_NOOP: im_send("NOOP"); return;
    }
    im.now.kind = J_NONE;               /* no longer wanted */
}
static void im_done(bool ok, const char *s, int n)             /* the command has been answered */
{
    struct im_job j = im.now;
    im.now.kind = J_NONE;
    im.more = NULL;
    switch (j.kind) {
    case J_CAPS:
        im_add((struct im_job){ .kind = J_LOGIN }, true);
        break;
    case J_LOGIN:
        memset(im.auth, 0, sizeof im.auth);
        memset(im.out, 0, sizeof im.out);
        memset(im.pass, 0, sizeof im.pass);
        if (!ok) {
            im_stop(po_say("The mail server did not take the name and password.", s, n));
            return;
        }
        im_add((struct im_job){ .kind = J_LIST }, false);
        break;
    case J_LIST:
        im_sort_folders();
        if (!im_folders) {
            im_stop("The mail server has no folders to show.");
            return;
        }
        im.step = IM_READY;
        im_open(MAX(im_kind(FO_INBOX), 0));
        break;
    case J_SELECT:
        if (!ok) {
            im_failed(po_say("That folder could not be opened.", s, n));
            break;
        }
        if (j.folder != im.want)
            break;
        im.selected = j.folder;
        im.known = MAX(im.exists - IM_PAGE, 0);
        im.low = im.known + 1;
        im.first = true;
        break;
    case J_HEADS:
        if (im.selected == im.want) {
            if (im_fresh && !im.first && j.a > im.low && im_folder[im.want].kind == FO_INBOX)
                im_news(im_fresh);
            if (j.a < im.low)
                im.low = j.a;
            im.first = false;
        }
        break;
    case J_BODY:
        if (!ok)
            im_failed(po_say("That letter could not be fetched.", s, n));
        break;
    case J_COPY:
        if (ok)
            im_add((struct im_job){ .kind = J_KILL, .uid = j.uid, .folder = j.folder }, true);
        /* fall through */
    case J_MOVE:
        if (!ok)
            im_failed(po_say("The letter could not be moved.", s, n));
        break;
    case J_KILL:                        /* only this one: a plain EXPUNGE would take others' too */
        if (ok && im.uidplus)
            im_add((struct im_job){ .kind = J_EXPUNGE, .uid = j.uid, .folder = j.folder }, true);
        break;
    case J_APPEND:
        if (!ok)
            im_failed(po_say("It was sent, but no copy could be kept.", s, n));
        break;
    }
    if (im.step == IM_READY && im.selected == im.want && im.selected >= 0 && im.exists > im.known) {
        struct im_job h = { .kind = J_HEADS, .a = im.known + 1, .b = im.exists };
        im.known = im.exists;
        im_add(h, true);
    }
}
static void im_reply(const char *s, int n)                     /* one whole answer, with its line end */
{
    if (im.step == IM_HELLO) {
        if (n >= 4 && ml_same(s, "* OK", 4)) {
            im.step = IM_SIGN;
            im_add((struct im_job){ .kind = J_CAPS }, false);
        } else
            im_stop(po_say("The mail server turned us away.", s, n));
        return;
    }
    if (s[0] == '+') {
        im.go = true;
        if (im.now.kind == J_LOGIN && im.more_sent) {          /* it wants to say why not: let it */
            im.more = "\r\n";
            im.nmore = 2;
            im.more_sent = 0;
        }
        return;
    }
    if (s[0] == '*' && n > 2) {
        int i = 2, num = -1;
        if (s[2] >= '0' && s[2] <= '9')
            num = im_number(s, n, &i);
        while (i < n && s[i] == ' ')
            i++;
        const char *w = s + i;
        int left = n - i;
        if (left > 6 && ml_same(w, "FETCH ", 6) && num > 0)
            im_on_fetch(num, w + 6, left - 6);
        else if (left > 5 && ml_same(w, "LIST ", 5) && im.now.kind == J_LIST)
            im_on_list(w + 5, left - 5);
        else if (left >= 6 && ml_same(w, "EXISTS", 6) && num >= 0)
            im.exists = num;
        else if (left >= 7 && ml_same(w, "EXPUNGE", 7) && num > 0) {
            im.exists = MAX(im.exists - 1, 0);
            im.known -= num <= im.known;
            im.low -= num < im.low;
            if (im.selected != im.want)
                return;
            for (int j = im_heads - 1; j >= 0; j--)
                if (im_head[j].seq == num)
                    im_drop(j);
                else if (im_head[j].seq > num)
                    im_head[j].seq--;
        } else if (left > 10 && ml_same(w, "CAPABILITY", 10))
            im_on_caps(w, left);
        else if (left > 3 && ml_same(w, "BYE", 3) && im.now.kind != J_LOGIN)
            im_stop(po_say("The mail server ended the talk.", w + 3, left - 3));
        return;
    }
    int i = 1;
    if (s[0] == 'L' && im.now.kind && im_number(s, n, &i) == im.tag) {
        while (i < n && s[i] == ' ')
            i++;
        bool ok = n - i >= 2 && ml_same(s + i, "OK", 2);
        int cap = i;
        while (cap + 12 < n && !ml_same(s + cap, "[CAPABILITY ", 12))
            cap++;
        if (ok && im.now.kind == J_LOGIN && cap + 12 < n)
            im_on_caps(s + cap, n - cap);
        while (i < n && s[i] != ' ')
            i++;
        im_done(ok, s + MIN(i + 1, n), n - MIN(i + 1, n));
    }
}
static void im_step(void)
{
    if (im.step == IM_OFF)
        return;
    if (im.step == IM_JOIN) {
        int s = NetTLSState(im.l.c);
        if (s < 0)
            im_stop(NetTLSErrorText(s));
        else if (s)
            im.step = IM_HELLO;
        else if (po_late(&im.l, 60))
            im_stop("The mail server did not answer.");
        return;
    }
    if (im.step != IM_HELLO && !im.now.kind) {
        if (im.jobs) {
            struct im_job j = im.job[0];
            im.jobs--;
            memmove(im.job, im.job + 1, (size_t)im.jobs * sizeof *im.job);
            im_start(j);
        } else if (im.step == IM_READY && po_late(&im.l, 60)) {
            im_start((struct im_job){ .kind = J_NOOP });        /* anything new? */
        }
    }
    while (im.sent < im.nout) {
        int k = po_write(&im.l, im.out + im.sent, im.nout - im.sent);
        if (k < 0) {
            im_stop(NetTLSErrorText(k));
            return;
        }
        if (!k)
            break;
        im.sent += k;
        im.l.since = TickCount();
    }
    for (int turn = 0; im.go && im.more && im.sent == im.nout && turn < 16; turn++) {
        bool end = im.more_sent >= im.nmore;
        if (end && im.now.kind != J_APPEND)
            break;
        if (im.more_sent >= im.nmore + 2)
            break;
        int k = end ? po_write(&im.l, &"\r\n"[im.more_sent - im.nmore], im.nmore + 2 - im.more_sent) : po_write(&im.l, im.more + im.more_sent, MIN(im.nmore - im.more_sent, 8192));
        if (k < 0) {
            im_stop(NetTLSErrorText(k));
            return;
        }
        if (!k)
            break;
        im.more_sent += k;
        im.l.since = TickCount();
    }
    for (int turn = 0; turn < 24; turn++) {
        int k = im.in < PO_IN ? po_read(&im.l, im_in + im.in, MIN(PO_IN - im.in, 16384)) : 0;
        if (k < 0) {
            im_stop(k == -1 ? "The mail server hung up." : NetTLSErrorText(k));
            return;
        }
        if (k)
            im.l.since = TickCount();
        im.in += k;
        int start = 0;
        for (;;) {                      /* whole answers: lines, and the literals that lines end in */
            if (im.skip) {
                int m = MIN(im.skip, im.in - im.scan);
                im.skip -= m;
                im.scan += m;
                if (im.skip)
                    break;
            }
            while (im.scan < im.in && im_in[im.scan] != '\n')
                im.scan++;
            if (im.scan == im.in)
                break;
            im.scan++;
            int e = im.scan - 2, v = 0, ten = 1;
            if (e > start && im_in[e] == '\r')
                e--;
            if (e > start && im_in[e] == '}' && im_in[e - 1] >= '0' && im_in[e - 1] <= '9') {
                int d = e - 1;
                for (; d > start && im_in[d] >= '0' && im_in[d] <= '9' && ten <= 100000000; d--, ten *= 10)
                    v += (im_in[d] - '0') * ten;
                if (im_in[d] == '{') {
                    if (v > PO_IN - 65536) {
                        im_stop("The mail server sent more than fits.");
                        return;
                    }
                    im.skip = v;
                    continue;
                }
            }
            int n = im.scan - start, was = im.in;
            im_reply(im_in + start, n);
            if (im.step == IM_OFF || im.in != was)
                return;
            start = im.scan;
        }
        if (start) {
            im.in -= start;
            im.scan -= start;
            memmove(im_in, im_in + start, (size_t)im.in);
        } else if (im.in == PO_IN) {
            im_stop("The mail server sent more than fits.");
            return;
        }
        if (!k)
            break;
    }
    if ((im.now.kind || im.step == IM_HELLO) && po_late(&im.l, 60))
        im_stop("The mail server stopped answering.");
}

/* ---- sending: SMTP ---- */
enum { SM_OFF, SM_LOOK, SM_TCP, SM_TLS, SM_TALK, SM_BODY };
enum { SA_HELLO, SA_EHLO, SA_START, SA_AUTH, SA_USER, SA_PASS, SA_FROM, SA_TO, SA_DATA, SA_END };
static struct {
    struct po_line l;
    int step, ask;
    char host[128], in[4096], out[1000], user[128], pass[128], from[210], people[4000], to[210];
    uint16_t port;
    int nin, nout, sent, at, n;         /* at: in people; n: the letter's length */
    bool plain, login, start;
} sm = { .l = { .c = -1 } };

static void sm_off(void)
{
    po_hang_up(&sm.l);
    memset(sm.pass, 0, sizeof sm.pass);
    memset(sm.out, 0, sizeof sm.out);
    sm.step = SM_OFF;
}
static void sm_stop(const char *why)
{
    sm_off();
    sm_over(why);
}
/* The letter is in po_out, n bytes; people: everyone it goes to. */
static void sm_begin(const char *server, const char *user, const char *pass, const char *from, const char *people, int n)
{
    sm_off();
    po_host(server, sm.host, sizeof sm.host, &sm.port, 465);
    ksnprintf(sm.user, sizeof sm.user, "%s", user);
    ksnprintf(sm.pass, sizeof sm.pass, "%s", pass);
    ksnprintf(sm.from, sizeof sm.from, "%s", from);
    ksnprintf(sm.people, sizeof sm.people, "%s", people);
    sm.nin = sm.nout = sm.sent = sm.at = 0;
    sm.n = n;
    sm.ask = SA_HELLO;
    sm.l.since = TickCount();
    sm.start = sm.port != 465;
    sm.l.tls = !sm.start;
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        sm_stop("This computer is not connected to a network. See the Network control panel.");
        return;
    }
    if (sm.start) {
        sm.step = SM_LOOK;
        return;
    }
    sm.l.c = NetTLSConnect(sm.host, sm.port);
    if (sm.l.c < 0)
        sm_stop(NetTLSErrorText(sm.l.c));
    else
        sm.step = SM_TLS;
}
static void sm_say(int ask, const char *s)
{
    sm.ask = ask;
    sm.nout = ksnprintf(sm.out, sizeof sm.out, "%s\r\n", s);
    sm.sent = 0;
    sm.l.since = TickCount();
}
static bool sm_next(void)               /* the next one it goes to */
{
    char name[100], t[240];
    while (ml_person_raw(sm.people, &sm.at, name, sizeof name, sm.to, sizeof sm.to))
        if (ml_address_ok(sm.to)) {
            ksnprintf(t, sizeof t, "RCPT TO:<%s>", sm.to);
            sm_say(SA_TO, t);
            return true;
        }
    return false;
}
static void sm_reply(int code, const char *s, int n)           /* s: all its lines */
{
    char t[900];
    bool good = code / 100 == 2;
    const char *last = s;               /* what it says is on the last line, after the number */
    for (int i = 0; i + 1 < n; i++)
        if (s[i] == '\n')
            last = s + i + 1;
    int nl = n - (int)(last - s);
    last += MIN(4, nl);
    nl -= MIN(4, nl);
    switch (sm.ask) {
    case SA_HELLO:
        if (!good)
            break;
        sm_say(SA_EHLO, "EHLO [127.0.0.1]");
        return;
    case SA_EHLO:
        if (!good)
            break;
        if (!sm.l.tls) {
            bool has = false;
            for (int i = 4; i + 8 <= n; i++)
                has = has || (ml_same(s + i, "STARTTLS", 8) && (s[i - 1] == ' ' || s[i - 1] == '-'));
            if (!has) {
                sm_stop("The mail server does not offer a secure line, so the password was not sent.");
                return;
            }
            sm_say(SA_START, "STARTTLS");
            return;
        }
        sm.plain = sm.login = false;
        for (int i = 4; i + 5 < n; i++)
            if (s[i - 4] >= '0' && s[i - 4] <= '9' && ml_same(s + i, "AUTH", 4) && (s[i + 4] == ' ' || s[i + 4] == '=')) {
                int e = i;
                while (e < n && s[e] != '\n')
                    e++;
                sm.plain = im_word(s + i, e - i, "PLAIN");
                sm.login = im_word(s + i, e - i, "LOGIN");
                break;
            }
        if (!sm.plain && !sm.login) {
            sm_stop("The mail server has no way of signing in that Letterbox knows.");
            return;
        }
        if (sm.plain) {
            ksnprintf(t, sizeof t, "AUTH PLAIN ");
            po_plain(t + 11, sizeof t - 11, sm.user, sm.pass);
            sm_say(SA_AUTH, t);
            memset(t, 0, sizeof t);
        } else
            sm_say(SA_USER, "AUTH LOGIN");
        return;
    case SA_START:
        if (!good)
            break;
        if (sm.nin != n) {              /* words slipped in before the line was secure */
            sm_stop("Something is wrong with the mail server's line, so the password was not sent.");
            return;
        }
        {
            int c = NetTLSStart(sm.l.c, sm.host);
            if (c < 0) {
                sm_stop(NetTLSErrorText(c));
                return;
            }
            sm.l.c = c;
            sm.l.tls = true;
            sm.l.since = TickCount();
            sm.step = SM_TLS;
            sm.ask = SA_START;
        }
        return;
    case SA_USER: case SA_PASS: {
        if (code != 334)
            break;
        char u[260];
        int k = ml_to_utf8(u, sizeof u, sm.ask == SA_USER ? sm.user : sm.pass, (int)strlen(sm.ask == SA_USER ? sm.user : sm.pass));
        ml_base64(t, sizeof t, (uint8_t *)u, k, false);
        sm_say(sm.ask == SA_USER ? SA_PASS : SA_AUTH, t);
        memset(t, 0, sizeof t);
        memset(u, 0, sizeof u);
        return;
    }
    case SA_AUTH:
        memset(sm.pass, 0, sizeof sm.pass);
        memset(sm.out, 0, sizeof sm.out);
        if (!good) {
            sm_stop(po_say("The mail server did not take the name and password.", last, nl));
            return;
        }
        ksnprintf(t, sizeof t, "MAIL FROM:<%s>", sm.from);
        sm_say(SA_FROM, t);
        return;
    case SA_FROM: case SA_TO:
        if (!good) {
            if (sm.ask == SA_TO) {
                ksnprintf(t, sizeof t, "It was not sent to anyone, because %s was refused.", sm.to);
                sm_stop(po_say(t, last, nl));
                return;
            }
            break;
        }
        if (!sm_next())
            sm_say(SA_DATA, "DATA");
        return;
    case SA_DATA:
        if (code != 354)
            break;
        sm.step = SM_BODY;
        sm.sent = 0;
        sm.l.since = TickCount();
        return;
    case SA_END:
        if (!good)
            break;
        po_write(&sm.l, "QUIT\r\n", 6);
        sm_stop(NULL);
        return;
    }
    sm_stop(po_say("The mail server would not send it.", last, nl));
}
static void sm_step(void)
{
    static const char end[] = "\r\n.\r\n";
    uint32_t ip;
    int e;
    switch (sm.step) {
    case SM_OFF:
        return;
    case SM_LOOK:
        e = NetParseAddress(sm.host, &ip) ? 0 : NetLookup(sm.host, &ip);
        if (e == E_AGAIN && !po_late(&sm.l, 20))
            return;
        if (e || (sm.l.c = NetTCPConnect(ip, sm.port)) < 0) {
            sm.l.c = -1;
            sm_stop("The outgoing mail server could not be found.");
            return;
        }
        sm.step = SM_TCP;
        return;
    case SM_TCP:
        e = NetTCPState(sm.l.c);
        if (e == kNetEstablished)
            sm.step = SM_TALK;
        else if (e == kNetClosed || po_late(&sm.l, 30))
            sm_stop("The outgoing mail server did not answer.");
        return;
    case SM_TLS:
        e = NetTLSState(sm.l.c);
        if (e < 0)
            sm_stop(NetTLSErrorText(e));
        else if (e) {
            sm.step = SM_TALK;
            sm.nin = 0;
            if (sm.ask == SA_START)     /* the hello again, now that nobody else hears */
                sm_say(SA_EHLO, "EHLO [127.0.0.1]");
        } else if (po_late(&sm.l, 45))
            sm_stop("The outgoing mail server did not answer.");
        return;
    case SM_BODY:
        for (int turn = 0; turn < 16; turn++) {
            int whole = sm.n + 5, k;    /* the letter ends its last line itself, so only ".\r\n" is due then */
            int skip = sm.n >= 2 && po_out[sm.n - 1] == '\n' ? 2 : 0;
            whole -= skip;
            k = sm.sent < sm.n ? po_write(&sm.l, po_out + sm.sent, MIN(sm.n - sm.sent, 8192)) : po_write(&sm.l, end + skip + sm.sent - sm.n, whole - sm.sent);
            if (k < 0) {
                sm_stop("The connection broke while the letter was being sent.");
                return;
            }
            if (!k)
                break;
            sm.sent += k;
            sm.l.since = TickCount();
            if (sm.sent == whole) {
                sm.step = SM_TALK;
                sm.ask = SA_END;
                sm.nout = sm.sent = 0;
                return;
            }
        }
        if (po_late(&sm.l, 60))
            sm_stop("The letter could not be sent.");
        return;
    case SM_TALK:
        while (sm.sent < sm.nout) {
            int k = po_write(&sm.l, sm.out + sm.sent, sm.nout - sm.sent);
            if (k < 0) {
                sm_stop("The outgoing mail server hung up.");
                return;
            }
            if (!k)
                return;
            sm.sent += k;
        }
        for (;;) {
            int k = po_read(&sm.l, sm.in + sm.nin, (int)sizeof sm.in - sm.nin), done = 0, line = 0;
            if (k > 0)
                sm.nin += k;
            for (int i = 0; i < sm.nin && !done; i++)
                if (sm.in[i] == '\n') {
                    if (i - line >= 3 && sm.in[line + 3] != '-')
                        done = i + 1;
                    line = i + 1;
                }
            if (done) {
                int code = 0;
                int from = done - 1;
                while (from > 0 && sm.in[from - 1] != '\n')
                    from--;
                for (int i = 0; i < 3; i++)
                    code = code * 10 + (sm.in[from + i] >= '0' && sm.in[from + i] <= '9' ? sm.in[from + i] - '0' : 0);
                sm_reply(code, sm.in, done);
                if (sm.step == SM_OFF)
                    return;
                sm.nin = MAX(sm.nin - done, 0);
                memmove(sm.in, sm.in + done, (size_t)sm.nin);
                return;
            }
            if (k < 0 || sm.nin == (int)sizeof sm.in) {
                sm_stop("The outgoing mail server hung up.");
                return;
            }
            if (!k)
                break;
        }
        if (po_late(&sm.l, sm.ask == SA_END ? 180 : 60))
            sm_stop("The outgoing mail server stopped answering.");
        return;
    }
}
