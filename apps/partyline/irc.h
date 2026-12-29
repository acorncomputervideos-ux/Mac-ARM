#pragma once
/*
 * The IRC side of Party Line (original code, from RFC 1459, RFC 2812 and
 * the IRCv3 specifications; docs/PARTYLINE.md): networks, the rooms in
 * them, who is there and what was said. No windows in here, so that the
 * tests can run it (tests/host/test_party.c).
 *
 * Names of rooms and people are kept as the server writes them (UTF-8);
 * what was said is kept in Mac Roman, with the codes for bold and colours.
 */
#include "apps/letterbox/mime.h"

enum { IR_NETS = 6, IR_ROOMS = 40, IR_LINES = 500, IR_TEXT = 540, IR_PEOPLE = 4000, IR_NICK = 40, IR_NAME = 64, IR_LIST = 5000, IR_PALS = 40 };
enum { IR_OFF, IR_LOOK, IR_TCP, IR_TLS, IR_HELLO, IR_ON, IR_WAIT };             /* a network's state */
enum { R_SERVER, R_CHANNEL, R_PERSON };
enum { K_SAY, K_ACTION, K_NOTICE, K_INFO, K_COME, K_ERROR, K_DAY };             /* K_COME: joins, leaves, new names; K_DAY: a new day begins */
enum { F_MINE = 1, F_CALLED = 2, F_OLD = 4, F_QUIET = 8 };                      /* F_OLD: from the card; F_QUIET: came or went without having said a thing */

struct ir_conf {                        /* what is typed for a network, and kept */
    char name[32], host[96], nick[IR_NICK], account[64], pass[128], server_pass[128], real[64], join[400], run[300];
    int32_t used, tls, at_start, keep;  /* keep: the passwords, on the card */
};
struct ir_line { uint32_t when; uint8_t kind, flags; int16_t rows; char who[IR_NICK], text[IR_TEXT]; };
struct ir_person { char nick[IR_NICK]; uint8_t modes; bool away; uint32_t spoke; };             /* modes: bit 0 for the highest rank; spoke: ticks */
struct ir_pal { char nick[IR_NICK]; uint8_t here, known; };                     /* a friend; a bit for each network */
struct ir_room {
    int net, kind;
    char name[IR_NAME], shown[IR_NAME], key[32], topic[IR_TEXT], modes[32];
    bool joined, naming, quiet;         /* quiet: nobody's calling rings here */
    int unread, called;
    uint32_t total, seen;               /* lines so far; how many when it was last left */
    int people;
    struct ir_person *who;              /* by rank, then name */
    struct ir_line line[IR_LINES];      /* line n is at n % IR_LINES */
};
struct ir_net {
    struct ir_conf set;
    int state, tries;
    bool secure, want, given, sasl, tried_nick, listing;
    char host[96], nick[IR_NICK], title[48];
    uint16_t port;
    int c;                              /* the connection */
    uint32_t since, heard, asked, owed, again;          /* ticks: this state's start; the last word; our PING; for flooding; when to try again */
    int lag;                            /* ticks, -1: not known */
    char prefix_mode[9], prefix_sign[9], types[9], chanmodes[4][48];
    bool ascii, elist, away;
    char in[9000];                      /* a line with tags is up to 8191 + 512 */
    int in_n;
    bool too_long;
    char wire[520], out[24000];         /* the line on its way, and those waiting */
    int wire_n, wire_at, out_n;
    uint32_t ctcp;                      /* when we last answered a CTCP */
    int monitor;                        /* the server tells us about friends itself */
    int pal_a, pal_b;                   /* else: the friends we have just asked for */
    uint32_t pal_when;
    bool timed;                         /* the server writes times; ahead: our clock's hours from its */
    int32_t ahead;
};
struct ir_msg { char *from, *user, *host, *cmd, *p[16]; int n; uint32_t time; };
struct ir_listed { char name[IR_NAME], topic[120]; int users; };

static struct ir_net ir_net[IR_NETS];
static struct ir_room *ir_room[IR_ROOMS];
static int ir_rooms;
static struct ir_listed ir_list[IR_LIST];
static int ir_listed, ir_list_net = -1, ir_list_least;
static char ir_words[200], ir_ignored[600];    /* words that call us; masks of people not to hear: "nick nick!*@* ..." */
static struct ir_pal ir_pal[IR_PALS];
static int ir_pals;
static char ir_aliases[1500];                   /* commands of one's own: "name words\n" */
static uint32_t ir_kept;                        /* goes up when something to be kept on the card has changed */
static uint32_t ir_sent;                        /* when what we are reading was said, by our clock; 0: now */
static uint32_t ir_changes;                     /* goes up whenever there is something new to draw */

static void *ir_alloc(size_t n);                /* zeroed, or NULL */
static void ir_free(void *p);
static uint32_t ir_clock(void);                 /* seconds of the day, or of any day: only for showing */
static void ir_called(struct ir_room *r, const struct ir_line *l);      /* somebody wants us */
static void ir_gone(struct ir_room *r);         /* is about to be thrown away */
static void ir_arrived(struct ir_room *r);      /* a room we asked for is there */
static void ir_opened(struct ir_room *r);       /* has just been made: what was said last time can go in */
static void ir_friend(struct ir_net *n, const struct ir_pal *p, bool first);    /* has come or gone; first: that is how we found it */

/* ---- small things ---- */
static bool ir_late(uint32_t since, int seconds) { return (int32_t)(TickCount() - since) > seconds * 60; }
static void ir_cpy(char *o, int cap, const char *s) { ml_copy(o, cap, s, (int)strlen(s)); }
static void ir_cat(char *o, int cap, const char *s) { int n = (int)strlen(o); ir_cpy(o + n, cap - n, s); }
static int ir_fold(const struct ir_net *n, int c)
{
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (!n->ascii)
        return c == '[' ? '{' : c == ']' ? '}' : c == '\\' ? '|' : c == '~' ? '^' : c;
    return c;
}
static int ir_cmp(const struct ir_net *n, const char *a, const char *b)         /* names, big or small alike */
{
    for (;; a++, b++) {
        int x = ir_fold(n, (uint8_t)*a), y = ir_fold(n, (uint8_t)*b);
        if (x != y || !x)
            return x - y;
    }
}
static bool ir_has(const char *set, int c)
{
    for (; *set; set++)
        if (*set == c)
            return true;
    return false;
}
static int ir_bits(int v) { int b = 0; while (b < 8 && !(v >> b & 1)) b++; return b; }   /* the lowest set bit; 8: none */
/* "a word" of s, up to a blank; what follows */
static const char *ir_word(const char *s, char *o, int cap)
{
    int n = 0;
    while (*s == ' ')
        s++;
    while (s[n] && s[n] != ' ')
        n++;
    ml_copy(o, cap, s, n);
    s += n;
    while (*s == ' ')
        s++;
    return s;
}
/* UTF-8 as we show it; the codes for looks stay */
static void ir_show(char *o, int cap, const char *s)
{
    int k = 0, n = (int)strlen(s);
    for (int i = 0; i < n && k + 5 < cap;) {
        uint8_t c = (uint8_t)s[i];
        if (c < 32 || c == 127) {
            i++;
            if (c == 2 || c == 3 || c == 4 || c == 15 || c == 17 || c == 22 || c == 29 || c == 30 || c == 31)
                o[k++] = (char)c;
            else if (c == '\t')
                o[k++] = ' ';
        } else if (c < 128)
            o[k++] = s[i++];
        else {
            uint32_t v = ml_utf8((const uint8_t *)s, n, &i);
            if (v != 0xad && v != 0xfeff && v != 0x34f && (v < 0x80 || v >= 0xa0))
                k += tk_put_roman(o + k, v == 0xa0 ? ' ' : v);
        }
    }
    o[k] = 0;
}
/* How long a code for looks is, at s: 0 if it isn't one. fg and bg: -1 as before, -2 back to usual */
static int ir_code(const char *s, int *fg, int *bg)
{
    int c = (uint8_t)*s, k = 1;
    *fg = *bg = -1;
    if (c == 4) {                       /* a colour in hexadecimal: taken out, not shown */
        while (k < 7 && ml_hex(s[k]) >= 0)
            k++;
        return k == 7 ? 7 : 1;
    }
    if (c != 3)
        return c && c < 32;
    if (s[k] < '0' || s[k] > '9')
        return *fg = *bg = -2, 1;
    *fg = s[k++] - '0';
    if (s[k] >= '0' && s[k] <= '9')
        *fg = *fg * 10 + s[k++] - '0';
    if (s[k] == ',' && s[k + 1] >= '0' && s[k + 1] <= '9') {
        k++;
        *bg = s[k++] - '0';
        if (s[k] >= '0' && s[k] <= '9')
            *bg = *bg * 10 + s[k++] - '0';
    }
    return k;
}
static void ir_plain(char *o, int cap, const char *s)          /* without the codes */
{
    int k = 0, a, b;
    while (*s && k < cap - 1) {
        int c = ir_code(s, &a, &b);
        if (c)
            s += c;
        else
            o[k++] = *s++;
    }
    o[k] = 0;
}
static bool ir_glob(const struct ir_net *n, const char *m, const char *s)       /* '*' and '?' */
{
    const char *star = NULL, *back = NULL;
    while (*s) {
        if (*m == '*')
            star = m++, back = s;
        else if (*m && (*m == '?' || ir_fold(n, (uint8_t)*m) == ir_fold(n, (uint8_t)*s)))
            m++, s++;
        else if (star)
            m = star + 1, s = ++back;
        else
            return false;
    }
    while (*m == '*')
        m++;
    return !*m;
}
static bool ir_letter(int c) { c &= 255; return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c >= 128; }
static bool ir_mentions(const char *text, const char *word)    /* as a whole word */
{
    int n = (int)strlen(word);
    if (!n)
        return false;
    for (const char *p = text; *p; p++)
        if (ml_begins(p, word) && (p == text || !ir_letter(p[-1])) && !ir_letter(p[n]))
            return true;
    return false;
}

/* ---- rooms ---- */
static struct ir_line *ir_add(struct ir_room *r, uint32_t when, int kind, int flags, const char *who, const char *text)   /* in Mac Roman */
{
    struct ir_line *l = &r->line[r->total++ % IR_LINES];
    l->when = when;
    l->kind = (uint8_t)kind;
    l->flags = (uint8_t)flags;
    l->rows = 0;
    ir_cpy(l->who, sizeof l->who, who);
    ir_cpy(l->text, sizeof l->text, text);
    ir_changes++;
    return l;
}
static void ir_day_words(char *o, int cap, uint32_t t)         /* seconds since 1904, which began on a Friday */
{
    static const char *const day[] = { "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday" };
    static const char *const month[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    static const uint8_t len[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int d = (int)(t / 86400), w = d % 7, y = 1904, m = 0;
    for (; d >= 365 + !(y % 4); y++)    /* (this clock ends in 2040) */
        d -= 365 + !(y % 4);
    for (int k; d >= (k = len[m] + (m == 1 && !(y % 4))); m++)
        d -= k;
    ksnprintf(o, (size_t)cap, "%s %d %s %d", day[w], d + 1, month[m], y);
}
static void ir_put(struct ir_room *r, int kind, int flags, const char *who, const char *text)  /* in Mac Roman */
{
    char t[60];
    if (!r)
        return;
    uint32_t when = ir_sent ? ir_sent : ir_clock(), last = r->total ? r->line[(r->total - 1) % IR_LINES].when : 0;
    if (last && when / 86400 > last / 86400) {
        ir_day_words(t, sizeof t, when);
        ir_add(r, when, K_DAY, 0, "", t);
    }
    ir_show(t, sizeof t, who);
    struct ir_line *l = ir_add(r, when, kind, flags, t, text);
    if (!(flags & F_MINE) && (kind == K_SAY || kind == K_ACTION || (kind == K_NOTICE && r->kind != R_SERVER)))
        r->unread++;
    if (flags & F_CALLED && !r->quiet) {
        r->called++;
        ir_called(r, l);
    }
}
static int ir_hush;                             /* a flag for the next ir_say */
static void ir_say(struct ir_room *r, int kind, const char *f, ...)
{
    char t[IR_TEXT];
    va_list a;
    va_start(a, f);
    kvsnprintf(t, sizeof t, f, a);
    va_end(a);
    ir_put(r, kind, ir_hush, "", t);
    ir_hush = 0;
}
static struct ir_room *ir_find(const struct ir_net *n, const char *name)
{
    for (int i = 0; i < ir_rooms; i++)
        if (&ir_net[ir_room[i]->net] == n && ir_room[i]->kind != R_SERVER && !ir_cmp(n, ir_room[i]->name, name))
            return ir_room[i];
    return NULL;
}
static struct ir_room *ir_server(const struct ir_net *n)
{
    for (int i = 0; i < ir_rooms; i++)
        if (&ir_net[ir_room[i]->net] == n && ir_room[i]->kind == R_SERVER)
            return ir_room[i];
    return NULL;
}
static bool ir_is_channel(const struct ir_net *n, const char *s) { return *s && ir_has(n->types[0] ? n->types : "#&", *s); }
static struct ir_room *ir_open(struct ir_net *n, int kind, const char *name)    /* there already, or new; NULL: no room for it */
{
    struct ir_room *r = kind == R_SERVER ? ir_server(n) : ir_find(n, name);
    if (r)
        return r;
    if (ir_rooms == IR_ROOMS || !(r = ir_alloc(sizeof *r)))
        return NULL;
    if (kind == R_CHANNEL && !(r->who = ir_alloc(IR_PEOPLE * sizeof *r->who))) {
        ir_free(r);
        return NULL;
    }
    r->net = (int)(n - ir_net);
    r->kind = kind;
    ir_cpy(r->name, sizeof r->name, name);
    ir_show(r->shown, sizeof r->shown, name);
    int at = ir_rooms;                  /* by network; the server, rooms, people; as they came */
    while (at && (ir_room[at - 1]->net > r->net || (ir_room[at - 1]->net == r->net && ir_room[at - 1]->kind > kind)))
        ir_room[at] = ir_room[at - 1], at--;
    ir_room[at] = r;
    ir_rooms++;
    ir_changes++;
    if (kind != R_SERVER)
        ir_opened(r);
    return r;
}
static void ir_shut(struct ir_room *r)
{
    ir_gone(r);
    for (int i = 0; i < ir_rooms; i++)
        if (ir_room[i] == r) {
            memmove(ir_room + i, ir_room + i + 1, (size_t)(ir_rooms - i - 1) * sizeof *ir_room);
            ir_rooms--;
            break;
        }
    ir_free(r->who);
    ir_free(r);
    ir_changes++;
}

/* ---- people ---- */
static int ir_person(const struct ir_room *r, const char *nick)
{
    for (int i = 0; i < r->people; i++)
        if (!ir_cmp(&ir_net[r->net], r->who[i].nick, nick))
            return i;
    return -1;
}
static int ir_order(const struct ir_room *r, const struct ir_person *a, const struct ir_person *b)
{
    int d = ir_bits(a->modes) - ir_bits(b->modes);
    return d ? d : ir_cmp(&ir_net[r->net], a->nick, b->nick);
}
static void ir_enter(struct ir_room *r, struct ir_person p)
{
    if (r->people == IR_PEOPLE)
        return;
    int lo = 0, hi = r->people;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (ir_order(r, &r->who[m], &p) < 0)
            lo = m + 1;
        else
            hi = m;
    }
    memmove(r->who + lo + 1, r->who + lo, (size_t)(r->people - lo) * sizeof p);
    r->who[lo] = p;
    r->people++;
    ir_changes++;
}
static struct ir_person ir_leave(struct ir_room *r, int i)
{
    struct ir_person p = r->who[i];
    memmove(r->who + i, r->who + i + 1, (size_t)(r->people - i - 1) * sizeof p);
    r->people--;
    ir_changes++;
    return p;
}
static int ir_sign(const struct ir_net *n, int modes)          /* '@', '+' ...; 0: none */
{
    int b = ir_bits(modes);
    return b < (int)strlen(n->prefix_sign) ? n->prefix_sign[b] : 0;
}

static int ir_pal_at(const struct ir_net *n, const char *nick)         /* -1: not a friend */
{
    for (int i = 0; i < ir_pals; i++)
        if (!ir_cmp(n, ir_pal[i].nick, nick))
            return i;
    return -1;
}
static int ir_talker(const struct ir_room *r, int i)           /* the flag for a line about who[i]'s coming or going */
{
    if (i >= 0 && ((r->who[i].spoke && !ir_late(r->who[i].spoke, 1800)) || ir_pal_at(&ir_net[r->net], r->who[i].nick) >= 0))
        return 0;
    return F_QUIET;
}

/* ---- sending ---- */
static void ir_queue(struct ir_net *n, const char *s, bool first)      /* a line, without its end */
{
    char t[516];
    int k = 0;
    for (; *s && k < 510; s++)          /* 512 with the end: the most a server takes */
        t[k++] = *s == '\r' || *s == '\n' ? ' ' : *s;
    if (n->state < IR_HELLO || n->state == IR_WAIT || !k)
        return;
    while (*s && k && (t[k - 1] & 0x80) && (*s & 0xc0) == 0x80)        /* not half a letter */
        if ((t[--k] & 0xc0) == 0xc0)
            break;
    t[k++] = '\r', t[k++] = '\n';
    if (n->out_n + k > (int)sizeof n->out)
        return;
    if (first) {
        memmove(n->out + k, n->out, (size_t)n->out_n);
        memcpy(n->out, t, (size_t)k);
    } else
        memcpy(n->out + n->out_n, t, (size_t)k);
    n->out_n += k;
}
static void ir_send(struct ir_net *n, const char *f, ...)
{
    char t[900];
    va_list a;
    va_start(a, f);
    kvsnprintf(t, sizeof t, f, a);
    va_end(a);
    ir_queue(n, t, false);
}
/* Something typed (Mac Roman) to a room or a person, in as many lines as it takes. */
static void ir_talk(struct ir_net *n, const char *to, const char *text, int kind)
{
    static char u[8000];
    char t[460], show[IR_TEXT];
    int len = ml_to_utf8(u, sizeof u - 1, text, (int)strlen(text)), most = 400 - (int)strlen(to);
    struct ir_room *r = ir_find(n, to);
    u[len] = 0;
    for (int at = 0; at < len;) {
        int k = MIN(len - at, most);
        if (k < len - at) {
            int b = k;
            while (b > most / 2 && u[at + b] != ' ')
                b--;
            if (u[at + b] == ' ')
                k = b;
            else
                while (k > 1 && (u[at + k] & 0xc0) == 0x80)
                    k--;
        }
        ml_copy(t, sizeof t, u + at, k);
        at += k;
        while (u[at] == ' ')
            at++;
        if (kind == K_ACTION)
            ir_send(n, "PRIVMSG %s :\001ACTION %s\001", to, t);
        else
            ir_send(n, "%s %s :%s", kind == K_NOTICE ? "NOTICE" : "PRIVMSG", to, t);
        ir_show(show, sizeof show, t);
        ir_put(r ? r : ir_server(n), kind, F_MINE, n->nick, show);
    }
}

/* ---- friends ---- */
static void ir_pal_is(struct ir_net *n, int i, bool on)
{
    uint8_t bit = (uint8_t)(1 << (n - ir_net));
    struct ir_pal *p = &ir_pal[i];
    bool first = !(p->known & bit), was = (p->here & bit) != 0;
    char w[60];
    p->known |= bit;
    if (was == on)
        return;
    p->here = (uint8_t)(on ? p->here | bit : p->here & ~bit);
    ir_show(w, sizeof w, p->nick);
    ir_say(ir_server(n), K_INFO, on ? "%s is here." : "%s has gone.", w);
    struct ir_room *r = ir_find(n, p->nick);
    if (r)
        ir_say(r, K_INFO, on ? "%s is here." : "%s has gone.", w);
    ir_friend(n, p, first);
    ir_changes++;
}
static void ir_pals_ask(struct ir_net *n, const char *cmd, int a)      /* as many as go in a line, from one on */
{
    char t[460];
    int i = a;
    ksnprintf(t, sizeof t, "%s", cmd);
    for (; i < ir_pals && strlen(t) + strlen(ir_pal[i].nick) + 2 < 430; i++) {
        if (i > a)
            ir_cat(t, sizeof t, n->monitor ? "," : " ");
        ir_cat(t, sizeof t, ir_pal[i].nick);
    }
    n->pal_a = a, n->pal_b = i;
    n->pal_when = TickCount();
    if (i > a)
        ir_queue(n, t, false);
}
static void ir_pals_begin(struct ir_net *n)
{
    n->pal_a = n->pal_b = 0;
    if (!n->monitor)
        ir_pals_ask(n, "ISON ", 0);
    else
        for (int i = 0; i < ir_pals; i = n->pal_b)
            ir_pals_ask(n, "MONITOR + ", i);
}
static bool ir_befriend(const char *nick, bool on)              /* false: there is no space, or no such friend */
{
    int i = 0;
    while (i < ir_pals && ir_cmp(&ir_net[0], ir_pal[i].nick, nick))
        i++;
    if (on == (i < ir_pals))
        return on;
    if (on && (ir_pals == IR_PALS || !nick[0]))
        return false;
    for (int k = 0; k < IR_NETS; k++) {
        struct ir_net *n = &ir_net[k];
        if (n->state == IR_ON && n->given && n->monitor)
            ir_send(n, "MONITOR %c %s", on ? '+' : '-', nick);
        n->pal_a = n->pal_b = 0;
        n->pal_when = TickCount() - 3600;       /* ask again soon */
    }
    if (on) {
        memset(&ir_pal[ir_pals], 0, sizeof ir_pal[0]);
        ir_cpy(ir_pal[ir_pals++].nick, IR_NICK, nick);
    } else {
        memmove(ir_pal + i, ir_pal + i + 1, (size_t)(ir_pals - i - 1) * sizeof ir_pal[0]);
        ir_pals--;
    }
    ir_kept++;
    ir_changes++;
    return true;
}

/* ---- coming and going ---- */
static void ir_usual(struct ir_net *n)          /* until the server says otherwise */
{
    ir_cpy(n->prefix_mode, 9, "ov");
    ir_cpy(n->prefix_sign, 9, "@+");
    ir_cpy(n->types, 9, "#&");
    static const char *const m[4] = { "beI", "k", "l", "imnpst" };
    for (int i = 0; i < 4; i++)
        ir_cpy(n->chanmodes[i], 48, m[i]);
    n->ascii = n->elist = n->timed = false;
    n->monitor = 0;
}
static void ir_hang_up(struct ir_net *n)
{
    if (n->c >= 0) {
        if (n->secure)
            NetTLSClose(n->c);
        else
            NetTCPAbort(n->c);
    }
    n->c = -1;
    n->in_n = n->out_n = n->wire_n = n->wire_at = 0;
    n->too_long = n->given = n->sasl = n->listing = n->away = false;
    n->asked = 0;
    n->lag = -1;
    n->pal_a = n->pal_b = 0;
    for (int i = 0; i < ir_pals; i++) {
        ir_pal[i].here &= (uint8_t)~(1 << (n - ir_net));
        ir_pal[i].known &= (uint8_t)~(1 << (n - ir_net));
    }
    for (int i = 0; i < ir_rooms; i++)
        if (&ir_net[ir_room[i]->net] == n) {
            if (ir_room[i]->kind == R_CHANNEL && ir_room[i]->people)
                ir_say(ir_room[i], K_COME, "Not connected.");
            ir_room[i]->people = 0;
            ir_room[i]->naming = false;
        }
    ir_changes++;
}
static void ir_lost(struct ir_net *n, const char *why)
{
    static const uint8_t wait[] = { 5, 15, 30, 60, 120, 240 };
    bool was_on = n->state == IR_ON;
    ir_hang_up(n);
    if (was_on)
        n->tries = 0;
    int s = wait[MIN(n->tries, 5)];
    n->tries++;
    n->state = n->want ? IR_WAIT : IR_OFF;
    n->again = TickCount() + (uint32_t)s * 60;
    if (n->want)
        ir_say(ir_server(n), K_ERROR, "%s Trying again in %d seconds.", why, s);
    else
        ir_say(ir_server(n), K_ERROR, "%s", why);
}
static void ir_state(struct ir_net *n, int s) { n->state = s; n->since = TickCount(); ir_changes++; }
static void ir_connect(struct ir_net *n)
{
    int k = 0, v = 0;
    const char *s = n->set.host;
    ir_hang_up(n);
    ir_usual(n);
    n->secure = n->set.tls != 0;
    while (s[k] && s[k] != ':' && k < 95)
        n->host[k] = s[k], k++;
    n->host[k] = 0;
    if (s[k] == ':')
        while (s[++k] >= '0' && s[k] <= '9')
            v = MIN(v * 10 + s[k] - '0', 65535);
    n->port = (uint16_t)(v ? v : n->secure ? 6697 : 6667);
    ir_cpy(n->nick, sizeof n->nick, n->set.nick);
    ir_cpy(n->title, sizeof n->title, n->set.name);
    n->want = true;
    n->tried_nick = false;
    n->heard = n->owed = TickCount();
    ir_say(ir_server(n), K_INFO, "Connecting to %s\xc9", n->host);
    if (n->secure) {
        n->c = NetTLSConnect(n->host, n->port);
        if (n->c < 0) {
            ir_lost(n, NetTLSErrorText(n->c));
            return;
        }
        ir_state(n, IR_TLS);
    } else
        ir_state(n, IR_LOOK);
}
static void ir_quit(struct ir_net *n, const char *why)         /* now, by our own wish */
{
    if (n->state == IR_ON && n->wire_at == n->wire_n) {        /* politely, if the line is free */
        char t[300];
        ksnprintf(t, sizeof t, "QUIT :%s\r\n", why);
        if (n->secure)
            NetTLSSend(n->c, t, (int)strlen(t));
        else
            NetTCPSend(n->c, t, (int)strlen(t));
    }
    bool was = n->state != IR_OFF;
    n->want = false;
    ir_hang_up(n);
    ir_state(n, IR_OFF);
    n->tries = 0;
    if (was)
        ir_say(ir_server(n), K_INFO, "Disconnected.");
}
static void ir_hello(struct ir_net *n)          /* the line is open */
{
    char real[130];
    ir_state(n, IR_HELLO);
    n->heard = TickCount();
    ir_send(n, "CAP LS 302");
    if (n->set.server_pass[0])
        ir_send(n, "PASS :%s", n->set.server_pass);
    ir_send(n, "NICK %s", n->nick);
    int k = ml_to_utf8(real, sizeof real - 1, n->set.real, (int)strlen(n->set.real));
    real[k] = 0;
    ir_send(n, "USER ninefold 0 * :%s", k ? real : n->nick);
}
static void ir_sasl(struct ir_net *n)           /* the account's name and password, sealed by the line */
{
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint8_t t[400];
    char o[600];
    const char *a = n->set.account[0] ? n->set.account : n->set.nick;
    int k = 0, m = 0;
    t[k++] = 0;
    k += ml_to_utf8((char *)t + k, 190, a, (int)strlen(a));
    t[k++] = 0;
    k += ml_to_utf8((char *)t + k, 200, n->set.pass, (int)strlen(n->set.pass));
    for (int i = 0; i < k; i += 3) {
        uint32_t v = (uint32_t)t[i] << 16 | (i + 1 < k ? t[i + 1] << 8 : 0) | (i + 2 < k ? t[i + 2] : 0);
        o[m++] = b64[v >> 18], o[m++] = b64[v >> 12 & 63];
        o[m++] = i + 1 < k ? b64[v >> 6 & 63] : '=', o[m++] = i + 2 < k ? b64[v & 63] : '=';
    }
    o[m] = 0;
    for (int i = 0; i <= m; i += 400) { /* in pieces of 400; a last one that is full is followed by "+" */
        char p[401];
        ml_copy(p, sizeof p, o + i, 400);
        ir_send(n, "AUTHENTICATE %s", p[0] ? p : "+");
        if (i + 400 > m)
            break;
    }
    memset(t, 0, sizeof t);
    memset(o, 0, sizeof o);
}
static void ir_join(struct ir_net *n, const char *names)       /* "#a,#b key"; rooms open when the server lets us in */
{
    ir_send(n, "JOIN %s", names);
}
static void ir_settled(struct ir_net *n)        /* the server has said who it is: now our own wishes */
{
    char t[460] = "";
    int i = 0;
    const char *s = n->set.run;
    n->tries = 0;
    if (n->set.pass[0] && !n->sasl) {
        if (n->secure)
            ir_send(n, "PRIVMSG NickServ :IDENTIFY %s %s", n->set.account[0] ? n->set.account : n->set.nick, n->set.pass);
        else
            ir_say(ir_server(n), K_ERROR, "The password was not sent, because this line isn't secure.");
    }
    while (*s) {                        /* the commands, with ';' between them */
        char c[300];
        int k = 0;
        while (s[k] && s[k] != ';')
            k++;
        ml_copy(c, sizeof c, s, k);
        s += k + (s[k] == ';');
        for (k = 0; c[k] == ' ' || c[k] == '/'; k++)
            ;
        if (c[k]) {
            char u[600];
            u[ml_to_utf8(u, sizeof u - 1, c + k, (int)strlen(c + k))] = 0;
            ir_send(n, "%s", u);
        }
    }
    for (s = n->set.join; *s;) {        /* a room at a time, for each may have a key: "#a, #b key" */
        char c[120], name[IR_NAME], key[32], u[200];
        int k = 0;
        while (s[k] && s[k] != ',')
            k++;
        ml_copy(c, sizeof c, s, k);
        s += k + (s[k] == ',');
        u[ml_to_utf8(u, sizeof u - 1, c, (int)strlen(c))] = 0;
        ir_word(ir_word(u, name, sizeof name), key, sizeof key);
        if (!name[0] || (ir_find(n, name) && ir_find(n, name)->kind == R_CHANNEL))
            continue;
        if (key[0])
            ir_send(n, "JOIN %s %s", name, key);
        else {
            if (strlen(t) + strlen(name) + 2 > sizeof t)
                ir_join(n, t), t[0] = 0;
            if (t[0])
                ir_cat(t, sizeof t, ",");
            ir_cat(t, sizeof t, name);
        }
    }
    for (; i < ir_rooms; i++) {         /* where we were when the line went */
        struct ir_room *r = ir_room[i];
        if (&ir_net[r->net] != n || r->kind != R_CHANNEL || !r->joined)
            continue;
        if (r->key[0]) {
            ir_send(n, "JOIN %s %s", r->name, r->key);
            continue;
        }
        if (strlen(t) + strlen(r->name) + 2 > sizeof t)
            ir_join(n, t), t[0] = 0;
        if (t[0])
            ir_cat(t, sizeof t, ",");
        ir_cat(t, sizeof t, r->name);
    }
    if (t[0])
        ir_join(n, t);
    ir_pals_begin(n);
}

/* ---- what the server says ---- */
static uint32_t ir_tag_time(const char *s)      /* "2026-12-29T16:40:05.000Z", as seconds since 1904; 0: it isn't one */
{
    static const uint8_t len[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    static const char form[] = "dddd-dd-ddTdd:dd:dd";
    int v[6] = { 0 }, k = 0;
    for (int i = 0; form[i]; i++)
        if (form[i] != 'd') {
            if (s[i] != form[i])
                return 0;
            k++;
        } else if (s[i] < '0' || s[i] > '9')
            return 0;
        else
            v[k] = v[k] * 10 + s[i] - '0';
    if (v[0] < 1904 || v[0] > 2039 || v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > 31 || v[3] > 23 || v[4] > 59 || v[5] > 60)
        return 0;
    uint32_t d = (uint32_t)((v[0] - 1904) * 365 + (v[0] - 1901) / 4 + v[2] - 1);
    for (int m = 1; m < v[1]; m++)
        d += (uint32_t)(len[m - 1] + (m == 2 && !(v[0] % 4)));
    return d * 86400 + (uint32_t)(v[3] * 3600 + v[4] * 60 + v[5]);
}
static bool ir_split(char *s, struct ir_msg *m)
{
    static char none[1];
    memset(m, 0, sizeof *m);
    m->from = m->user = m->host = none;
    for (int i = 0; i < 16; i++)
        m->p[i] = none;
    if (*s == '@') {                    /* tags: only the time is for us */
        for (char *t = s; *s && *s != ' '; s++)
            if ((s == t || *s == ';') && ml_begins(s + 1, "time="))
                m->time = ir_tag_time(s + 6);
        while (*s == ' ')
            s++;
    }
    if (*s == ':') {
        m->from = ++s;
        while (*s && *s != ' ') {
            if (*s == '!' && !*m->user && !*m->host)
                *s = 0, m->user = s + 1;
            else if (*s == '@' && !*m->host)
                *s = 0, m->host = s + 1;
            s++;
        }
        while (*s == ' ')
            *s++ = 0;
    }
    if (!*s)
        return false;
    m->cmd = s;
    while (*s && *s != ' ')
        s++;
    while (*s) {
        while (*s == ' ')
            *s++ = 0;
        if (!*s || m->n == 15)
            break;
        if (*s == ':') {
            m->p[m->n++] = s + 1;
            break;
        }
        m->p[m->n++] = s;
        if (m->n == 15)
            break;
        while (*s && *s != ' ')
            s++;
    }
    return true;
}
static bool ir_ignoring(const struct ir_net *n, const struct ir_msg *m)
{
    char mask[100], who[300];
    const char *s = ir_ignored;
    ksnprintf(who, sizeof who, "%s!%s@%s", m->from, m->user, m->host);
    while (*s) {
        s = ir_word(s, mask, sizeof mask);
        bool whole = ir_has(mask, '!') || ir_has(mask, '@');
        if (mask[0] && ir_glob(n, mask, whole ? who : m->from))
            return true;
    }
    return false;
}
static bool ir_calls(const struct ir_net *n, const char *text)
{
    char nick[IR_NICK], w[60];
    const char *s = ir_words;
    ir_show(nick, sizeof nick, n->nick);
    if (ir_mentions(text, nick))
        return true;
    while (*s) {                        /* "word, two words" */
        int k = 0, a = 0;
        while (s[k] && s[k] != ',')
            k++;
        while (a < k && s[a] == ' ')
            a++;
        int e = k;
        while (e > a && s[e - 1] == ' ')
            e--;
        ml_copy(w, sizeof w, s + a, e - a);
        if (ir_mentions(text, w))
            return true;
        s += k + (s[k] == ',');
    }
    return false;
}
static struct ir_room *ir_asked_in[IR_NETS];    /* where a question was typed: its answer goes there */
static struct ir_room *ir_answer(struct ir_net *n)
{
    struct ir_room *r = ir_asked_in[n - ir_net];
    for (int i = 0; i < ir_rooms; i++)
        if (ir_room[i] == r && &ir_net[r->net] == n)
            return r;
    return ir_server(n);
}
static void ir_isupport(struct ir_net *n, const char *s)
{
    if (ml_begins(s, "PREFIX=(")) {
        const char *a = s + 8, *b = a;
        while (*b && *b != ')')
            b++;
        int k = (int)MIN(b - a, 8);
        if (*b && (int)strlen(b + 1) >= k) {
            ml_copy(n->prefix_mode, 9, a, k);
            ml_copy(n->prefix_sign, 9, b + 1, k);
        }
    } else if (ml_begins(s, "CHANTYPES="))
        ir_cpy(n->types, 9, s + 10);
    else if (ml_begins(s, "CASEMAPPING="))
        n->ascii = ml_is(s + 12, "ascii");
    else if (ml_begins(s, "NETWORK="))
        ir_cpy(n->title, sizeof n->title, s + 8);
    else if (ml_is(s, "MONITOR") || ml_begins(s, "MONITOR="))
        n->monitor = 1;
    else if (ml_begins(s, "ELIST="))
        n->elist = ir_has(s + 6, 'U') || ir_has(s + 6, 'u');
    else if (ml_begins(s, "CHANMODES=")) {
        s += 10;
        for (int i = 0; i < 4; i++) {
            int k = 0;
            while (s[k] && s[k] != ',')
                k++;
            ml_copy(n->chanmodes[i], 48, s, k);
            s += k + (s[k] == ',');
        }
    }
}
static void ir_cap(struct ir_net *n, struct ir_msg *m)
{
    const char *sub = m->p[1], *list = m->p[m->n - 1];
    bool more = m->n > 3 && !strcmp(m->p[2], "*");
    if (n->state != IR_HELLO)
        return;
    if (ml_is(sub, "LS")) {
        char w[200];
        const char *s = list;
        while (*s) {
            s = ir_word(s, w, sizeof w);
            if (ml_is(w, "multi-prefix") || ml_is(w, "away-notify") || ml_is(w, "server-time") || ml_is(w, "chghost"))
                ir_send(n, "CAP REQ :%s", w);
            else if ((ml_is(w, "sasl") || ml_begins(w, "sasl=")) && n->set.pass[0] && n->secure) {
                ir_send(n, "CAP REQ :sasl");
                n->sasl = true;         /* CAP END waits for it */
            }
        }
        if (!more && !n->sasl)
            ir_send(n, "CAP END");
    } else if (ml_is(sub, "ACK") && n->sasl && ml_begins(list, "sasl"))
        ir_send(n, "AUTHENTICATE PLAIN");
    else if (ml_is(sub, "NAK") && n->sasl && ml_begins(list, "sasl")) {
        n->sasl = false;
        ir_send(n, "CAP END");
    }
}
static void ir_names(struct ir_net *n, struct ir_room *r, const char *s)
{
    char w[300];
    while (*s) {
        struct ir_person p = { 0 };
        s = ir_word(s, w, sizeof w);
        int k = 0;
        for (; w[k]; k++) {
            int b = 0;
            while (n->prefix_sign[b] && n->prefix_sign[b] != w[k])
                b++;
            if (!n->prefix_sign[b])
                break;
            p.modes |= (uint8_t)(1 << b);
        }
        for (int i = k; w[i]; i++)      /* some servers add the address */
            if (w[i] == '!')
                w[i] = 0;
        ir_cpy(p.nick, sizeof p.nick, w + k);
        if (!p.nick[0])
            continue;
        int at = r->naming ? -1 : ir_person(r, p.nick);
        if (at >= 0)
            ir_leave(r, at);
        ir_enter(r, p);
    }
}
static void ir_modes(struct ir_net *n, struct ir_room *r, struct ir_msg *m, int at, bool quiet)
{
    bool on = true;
    const char *s = m->p[at++];
    if (quiet)
        r->modes[0] = 0;
    for (; *s; s++) {
        if (*s == '+' || *s == '-') {
            on = *s == '+';
            continue;
        }
        int b = 0;
        while (n->prefix_mode[b] && n->prefix_mode[b] != *s)
            b++;
        if (n->prefix_mode[b]) {
            int i = at < m->n ? ir_person(r, m->p[at]) : -1;
            at++;
            if (i >= 0) {
                struct ir_person p = ir_leave(r, i);
                p.modes = (uint8_t)(on ? p.modes | 1 << b : p.modes & ~(1 << b));
                ir_enter(r, p);
            }
            continue;
        }
        if (ir_has(n->chanmodes[0], *s)) {      /* a list, of bans for one */
            at++;
            continue;
        }
        if (ir_has(n->chanmodes[1], *s) || (on && ir_has(n->chanmodes[2], *s))) {
            if (*s == 'k')
                ir_cpy(r->key, sizeof r->key, on && at < m->n && strcmp(m->p[at], "*") ? m->p[at] : "");
            at++;
        }
        int k = 0, len = (int)strlen(r->modes);
        while (k < len && r->modes[k] != *s)
            k++;
        if (on && k == len && len < (int)sizeof r->modes - 1)
            r->modes[len] = *s, r->modes[len + 1] = 0;
        else if (!on && k < len)
            memmove(r->modes + k, r->modes + k + 1, (size_t)(len - k));
    }
    ir_changes++;
}
static void ir_ctcp(struct ir_net *n, struct ir_msg *m, char *s)       /* s: between the \001s */
{
    char what[20], show[60];
    const char *rest = ir_word(s, what, sizeof what);
    ir_show(show, sizeof show, m->from);
    if (n->ctcp && !ir_late(n->ctcp, 2))
        return;                         /* nobody makes us flood the server */
    n->ctcp = TickCount();
    if (ml_is(what, "VERSION"))
        ir_send(n, "NOTICE %s :\001VERSION Party Line 2.0 for Ninefold\001", m->from);
    else if (ml_is(what, "PING"))
        ir_send(n, "NOTICE %s :\001PING %s\001", m->from, rest);
    else if (ml_is(what, "CLIENTINFO"))
        ir_send(n, "NOTICE %s :\001CLIENTINFO ACTION CLIENTINFO PING VERSION\001", m->from);
    else {
        if (ml_is(what, "DCC"))
            ir_say(ir_server(n), K_INFO, "%s offered a direct connection. Party Line doesn't take those.", show);
        return;
    }
    ir_say(ir_server(n), K_INFO, "%s asked for our %s.", show, ml_is(what, "PING") ? "time to answer" : ml_is(what, "VERSION") ? "program's name" : "abilities");
}
static void ir_heard(struct ir_net *n, struct ir_msg *m, bool notice)
{
    static char t[IR_TEXT], plain[IR_TEXT];
    const char *to = m->p[0];
    char *s = m->p[1];
    int kind = notice ? K_NOTICE : K_SAY, len = (int)strlen(s);
    bool mine = !ir_cmp(n, m->from, n->nick), server = !*m->user;
    if (!mine && !server && ir_ignoring(n, m))
        return;
    if (s[0] == 1) {
        if (len > 1 && s[len - 1] == 1)
            s[len - 1] = 0;
        s++;
        if (ml_begins(s, "ACTION") && (s[6] == ' ' || !s[6]))
            s += s[6] ? 7 : 6, kind = K_ACTION;
        else if (!notice) {
            if (!mine)
                ir_ctcp(n, m, s);
            return;
        } else {
            char w[20], who[60];
            const char *rest = ir_word(s, w, sizeof w);
            ir_show(who, sizeof who, m->from);
            ir_show(t, sizeof t, rest);
            if (ml_is(w, "PING")) {
                uint32_t v = 0;
                while (*rest >= '0' && *rest <= '9')
                    v = v * 10 + (uint32_t)(*rest++ - '0');
                uint32_t d = TickCount() - v;
                if (d < 60 * 600)
                    ir_say(ir_answer(n), K_INFO, "%s answered in %d.%d seconds.", who, (int)(d / 60), (int)(d % 60 / 6));
            } else
                ir_say(ir_answer(n), K_INFO, "%s's %s: %s", who, w, t);
            return;
        }
    }
    while (*to && *to != '#' && ir_has(n->prefix_sign, *to) && ir_is_channel(n, to + 1))
        to++;                           /* "@#room": to its operators */
    struct ir_room *r;
    bool room = ir_is_channel(n, to);
    ir_show(t, sizeof t, s);
    if (room) {
        if (!(r = ir_find(n, to)))
            r = ir_server(n);
        else if (r->kind == R_CHANNEL) {
            int i = ir_person(r, m->from);
            if (i >= 0)
                r->who[i].spoke = TickCount() | 1;
        }
    } else if (server || n->state != IR_ON)
        r = ir_server(n);
    else {
        r = ir_find(n, mine ? to : m->from);
        if (!r && notice)
            r = ml_is(m->from, "NickServ") || ml_is(m->from, "ChanServ") || ml_is(m->from, "SaslServ") ? ir_server(n) : ir_answer(n);
        else if (!r)
            r = ir_open(n, R_PERSON, m->from);
    }
    int flags = mine ? F_MINE : 0;
    ir_plain(plain, sizeof plain, t);
    if (!mine && !server && ((!room && !notice) || (kind != K_NOTICE && ir_calls(n, plain))))
        flags |= F_CALLED;
    ir_put(r ? r : ir_server(n), kind, flags, m->from, t);
}
static void ir_rest(char *o, int cap, struct ir_msg *m, int from)       /* the parameters from one on, shown */
{
    char t[900] = "";
    for (int i = from; i < m->n; i++) {
        if (i > from)
            ir_cat(t, sizeof t, " ");
        ir_cat(t, sizeof t, m->p[i]);
    }
    ir_show(o, cap, t);
}
static void ir_time_words(char *o, int cap, int s)
{
    if (s < 60)
        ksnprintf(o, (size_t)cap, "%d second%s", s, s == 1 ? "" : "s");
    else if (s < 3600)
        ksnprintf(o, (size_t)cap, "%d minute%s", s / 60, s / 60 == 1 ? "" : "s");
    else if (s < 86400)
        ksnprintf(o, (size_t)cap, "%d h %d min", s / 3600, s / 60 % 60);
    else
        ksnprintf(o, (size_t)cap, "%d day%s %d h", s / 86400, s / 86400 == 1 ? "" : "s", s / 3600 % 24);
}
static int ir_num(const char *s) { int v = 0; for (; *s >= '0' && *s <= '9'; s++) v = v > 200000000 ? v : v * 10 + *s - '0'; return v; }
static void ir_list_add(const char *name, int users, const char *topic)
{
    int at = ir_listed;
    if (ir_listed == IR_LIST) {         /* full: the smallest goes */
        if (users <= ir_list_least)
            return;
        int least = users;
        at = 0;
        for (int i = 0; i < ir_listed; i++)
            if (ir_list[i].users < ir_list[at].users)
                at = i;
        ir_list_least = MIN(least, ir_list[at].users);
    } else
        ir_listed++;
    char t[IR_TEXT];
    ir_cpy(ir_list[at].name, IR_NAME, name);
    ir_show(t, sizeof t, topic);
    ir_plain(ir_list[at].topic, sizeof ir_list[at].topic, t);
    ir_list[at].users = users;
}
static void ir_list_sort(void)                  /* the fullest first */
{
    static struct ir_listed x;
    for (int gap = 3280; gap; gap /= 3)
        for (int i = gap; i < ir_listed; i++) {
            x = ir_list[i];
            int k = i;
            for (; k >= gap && ir_list[k - gap].users < x.users; k -= gap)
                ir_list[k] = ir_list[k - gap];
            ir_list[k] = x;
        }
}
static bool ir_new_nick(struct ir_net *n)       /* the one we wanted is taken */
{
    int k = (int)strlen(n->nick);
    if (n->state == IR_ON)
        return false;
    if (k + 1 < IR_NICK && k < 28 && !n->tried_nick)
        n->nick[k] = '_', n->nick[k + 1] = 0;
    else if (k)                         /* or another end to it */
        n->nick[k - 1] = (char)('0' + TickCount() % 10);
    n->tried_nick = k >= 9 ? true : n->tried_nick;
    ir_send(n, "NICK %s", n->nick);
    return true;
}
static void ir_numeric(struct ir_net *n, struct ir_msg *m, int v)
{
    static char t[IR_TEXT], a[IR_TEXT];
    struct ir_room *sv = ir_server(n), *r = m->n > 1 ? ir_find(n, m->p[1]) : NULL, *q = ir_answer(n);
    char who[80];
    ir_show(who, sizeof who, m->p[1]);
    switch (v) {
    case 1:
        if (m->p[0][0] && strcmp(m->p[0], "*"))
            ir_cpy(n->nick, sizeof n->nick, m->p[0]);
        ir_state(n, IR_ON);
        if (m->time && ir_clock()) {    /* this was said just now: so many quarters of an hour are we from the server's time */
            int32_t d = (int32_t)(ir_clock() - m->time);
            n->ahead = (d + (d < 0 ? -450 : 450)) / 900 * 900;
            n->timed = true;
        }
        ir_rest(t, sizeof t, m, 1);
        ir_say(sv, K_INFO, "%s", t);
        return;
    case 5:
        for (int i = 1; i < m->n - 1; i++)
            ir_isupport(n, m->p[i]);
        return;
    case 376: case 422:                 /* the end of the greeting, or there is none */
        if (!n->given)
            n->given = true, ir_settled(n);
        return;
    case 372:
        ir_show(t, sizeof t, m->p[m->n - 1]);
        ir_say(sv, K_INFO, "%s", t[0] == '-' && t[1] == ' ' ? t + 2 : t);
        return;
    case 375: case 4: return;
    case 321: ir_listed = 0; ir_list_least = 0; ir_list_net = (int)(n - ir_net); return;
    case 322:
        ir_list_add(m->p[1], ir_num(m->p[2]), m->p[3]);
        if (ir_listed % 100 == 0)
            ir_changes++;
        return;
    case 323: n->listing = false; ir_list_sort(); ir_changes++; return;
    case 324:
        if (r)
            ir_modes(n, r, m, 2, true);
        return;
    case 329: return;
    case 331: case 332:
        if (r)
            ir_show(r->topic, sizeof r->topic, v == 332 ? m->p[2] : ""), ir_changes++;
        return;
    case 333: return;
    case 341: ir_say(r ? r : q, K_INFO, "%s has been invited.", who); return;
    case 353:
        r = ir_find(n, m->p[2]);
        if (r && r->kind == R_CHANNEL) {
            if (!r->naming)
                r->people = 0, r->naming = true;
            ir_names(n, r, m->p[3]);
        } else {
            ir_rest(t, sizeof t, m, 2);
            ir_say(q, K_INFO, "%s", t);
        }
        return;
    case 366:
        if (r)
            r->naming = false, ir_changes++;
        return;
    case 303: {                         /* of the friends we asked for, those who are here */
        if (n->pal_a == n->pal_b)
            break;
        int a = n->pal_a, b = MIN(n->pal_b, ir_pals);
        uint64_t here = 0;
        for (const char *s = m->p[m->n - 1]; m->n > 1 && *s;) {
            char w[100];
            s = ir_word(s, w, sizeof w);
            int i = ir_pal_at(n, w);
            here |= i >= 0 ? 1ull << i : 0;
        }
        for (int i = a; i < b; i++)
            ir_pal_is(n, i, here >> i & 1);
        n->pal_a = n->pal_b = 0;
        if (b < ir_pals)
            ir_pals_ask(n, "ISON ", b);
        return;
    }
    case 730: case 731:                 /* friends came, or went: "nick!user@host,nick" */
        for (char *s = m->p[1]; *s;) {
            char w[IR_NICK];
            int k = 0;
            while (s[k] && s[k] != ',' && s[k] != '!')
                k++;
            ml_copy(w, sizeof w, s, k);
            int i = ir_pal_at(n, w);
            if (i >= 0)
                ir_pal_is(n, i, v == 730);
            for (s += k; *s && *s++ != ',';)
                ;
        }
        return;
    case 311: case 314:
        ir_show(t, sizeof t, m->p[5]);
        ir_say(q, K_INFO, "\002%s\002 %s %s@%s (%s)", who, v == 311 ? "is" : "was", m->p[2], m->p[3], t);
        return;
    case 312: ir_show(t, sizeof t, m->p[3]); ir_say(q, K_INFO, "%s: on %s (%s)", who, m->p[2], t); return;
    case 317:
        ir_time_words(a, sizeof a, ir_num(m->p[2]));
        ir_say(q, K_INFO, "%s: quiet for %s", who, a);
        return;
    case 319: ir_show(t, sizeof t, m->p[2]); ir_say(q, K_INFO, "%s: in %s", who, t); return;
    case 330: ir_show(t, sizeof t, m->p[2]); ir_say(q, K_INFO, "%s: signed in as %s", who, t); return;
    case 318: case 369: case 315: case 368: case 349: case 347: return;
    case 301: ir_show(t, sizeof t, m->p[2]); ir_say(r ? r : q, K_INFO, "%s is away: %s", who, t); return;
    case 305: n->away = false; ir_say(q, K_INFO, "You are back."); return;
    case 306: n->away = true; ir_say(q, K_INFO, "You are marked as away."); return;
    case 367: ir_say(r ? r : q, K_INFO, "Banned: %s", m->p[2]); return;
    case 432:
        if (n->state == IR_ON) {
            ir_say(q, K_ERROR, "This network doesn't allow that name.");
            return;
        }
        n->want = false;
        ir_lost(n, "This network doesn't allow that nickname. Choose another in the network's settings.");
        return;
    case 433: case 436: case 437:
        if (ir_is_channel(n, m->p[1]))
            break;
        if (!ir_new_nick(n))
            ir_say(q, K_ERROR, "Somebody is using the name %s.", who);
        else
            ir_say(sv, K_INFO, "Somebody is using the name %s. Trying %s.", who, n->nick);
        return;
    case 451:
        return;                         /* before we have said who we are: to be expected */
    case 464:
        n->want = false;
        ir_say(sv, K_ERROR, "The server wants a password, or another one.");
        return;
    case 465:
        n->want = false;
        ir_rest(t, sizeof t, m, 1);
        ir_say(sv, K_ERROR, "This server doesn't let us in: %s", t);
        return;
    case 403: ir_say(q, K_ERROR, "There is no %s here.", who); return;
    case 401: ir_say(r ? r : q, K_ERROR, "Nobody here is called %s.", who); return;
    case 404: ir_rest(t, sizeof t, m, 2); ir_say(r ? r : q, K_ERROR, "That was not sent to %s: %s", who, t); return;
    case 405: ir_say(q, K_ERROR, "You are in as many rooms as this network allows."); return;
    case 442: ir_say(r ? r : q, K_ERROR, "You aren't in %s.", who); return;
    case 471: case 473: case 474: case 475: case 477: case 489: case 520:
        if (r)
            r->joined = false;
        if (v == 477 || v == 489 || v == 520)
            ir_rest(t, sizeof t, m, 2);
        ir_say(r ? r : q, K_ERROR, "%s: %s", who, v == 471 ? "the room is full." : v == 473 ? "only for those who are invited." : v == 474 ? "you are banned from there." :
               v == 475 ? "it needs a key. Type /join, the room's name and the key." : t);
        return;
    case 482: ir_say(r ? r : q, K_ERROR, "Only an operator of %s can do that.", who); return;
    case 900:
        ir_show(a, sizeof a, m->p[2]);
        ir_say(sv, K_INFO, "Signed in as %s.", a);
        return;
    case 903:
        if (n->state == IR_HELLO)
            ir_send(n, "CAP END");
        return;
    case 902: case 904: case 905: case 906: case 907:
        if (n->state == IR_HELLO) {
            ir_say(sv, K_ERROR, "The account's name or password is wrong. Going on without it.");
            ir_send(n, "CAP END");
        }
        return;
    case 908: return;
    case 671: ir_say(q, K_INFO, "%s: on a secure line", who); return;
    }
    ir_rest(t, sizeof t, m, 1);
    if (t[0])
        ir_say(v >= 400 && v < 600 ? q : v < 300 ? sv : q, v >= 400 && v < 600 ? K_ERROR : K_INFO, "%s", t);
}
static void ir_line(struct ir_net *n, char *s)
{
    struct ir_msg m;
    static char t[IR_TEXT];
    char who[80], x[80];
    if (!ir_split(s, &m))
        return;
    ir_sent = m.time && n->timed && m.time + (uint32_t)n->ahead <= ir_clock() ? m.time + (uint32_t)n->ahead : 0;
    const char *c = m.cmd;
    struct ir_room *r = m.n ? ir_find(n, m.p[0]) : NULL, *sv = ir_server(n);
    bool mine = *m.from && !ir_cmp(n, m.from, n->nick);
    ir_show(who, sizeof who, m.from);
    if (c[0] >= '0' && c[0] <= '9' && strlen(c) == 3) {
        ir_numeric(n, &m, ir_num(c));
    } else if (ml_is(c, "PING")) {
        char p[520];
        ksnprintf(p, sizeof p, "PONG :%s", m.p[m.n > 1 ? 1 : 0]);
        if (m.n > 1)
            ksnprintf(p, sizeof p, "PONG %s :%s", m.p[1], m.p[0]);
        ir_queue(n, p, true);
    } else if (ml_is(c, "PONG")) {
        if (n->asked)
            n->lag = (int)(TickCount() - n->asked), n->asked = 0, ir_changes++;
    } else if (ml_is(c, "PRIVMSG") || ml_is(c, "NOTICE")) {
        if (m.n > 1)
            ir_heard(n, &m, ml_is(c, "NOTICE"));
    } else if (ml_is(c, "CAP")) {
        if (m.n > 1)
            ir_cap(n, &m);
    } else if (ml_is(c, "AUTHENTICATE")) {
        if (!strcmp(m.p[0], "+") && n->sasl && n->state == IR_HELLO)
            ir_sasl(n);
    } else if (ml_is(c, "JOIN")) {
        if (!m.p[0][0])
            return;
        if (mine) {
            bool fresh = !r;
            r = ir_open(n, R_CHANNEL, m.p[0]);
            if (!r || r->kind != R_CHANNEL) {
                ir_say(sv, K_ERROR, "There is no space for another room. Close one first.");
                ir_send(n, "PART %s", m.p[0]);
                return;
            }
            r->joined = true;
            r->people = 0;
            r->naming = false;
            ir_say(r, K_COME, fresh ? "You are in %s." : "You are back in %s.", r->shown);
            ir_send(n, "MODE %s", r->name);
            ir_arrived(r);
        } else if (r && r->kind == R_CHANNEL && ir_person(r, m.from) < 0) {
            struct ir_person p = { 0 };
            ir_cpy(p.nick, sizeof p.nick, m.from);
            ir_enter(r, p);
            ir_hush = ir_talker(r, ir_person(r, m.from));
            ir_say(r, K_COME, "%s came in.", who);
        }
    } else if (ml_is(c, "PART")) {
        if (!r || r->kind != R_CHANNEL)
            return;
        if (mine) {
            r->joined = false;
            r->people = 0;
            ir_say(r, K_COME, "You left %s.", r->shown);
            return;
        }
        int i = ir_person(r, m.from), hush = ir_talker(r, i);
        if (i >= 0)
            ir_leave(r, i);
        ir_show(t, sizeof t, m.p[1]);
        ir_hush = hush;
        ir_say(r, K_COME, t[0] ? "%s left (%s)." : "%s left.", who, t);
    } else if (ml_is(c, "QUIT")) {
        ir_show(t, sizeof t, m.p[0]);
        for (int i = 0; i < ir_rooms; i++) {
            r = ir_room[i];
            if (&ir_net[r->net] != n)
                continue;
            int at = r->kind == R_CHANNEL ? ir_person(r, m.from) : -1, hush = at >= 0 ? ir_talker(r, at) : 0;
            if (at >= 0)
                ir_leave(r, at);
            ir_hush = at >= 0 ? hush : 0;
            if (at >= 0 || (r->kind == R_PERSON && !ir_cmp(n, r->name, m.from)))
                ir_say(r, K_COME, t[0] ? "%s hung up (%s)." : "%s hung up.", who, t);
        }
    } else if (ml_is(c, "KICK")) {
        if (!r || r->kind != R_CHANNEL)
            return;
        ir_show(x, sizeof x, m.p[1]);
        ir_show(t, sizeof t, m.p[2]);
        if (!ir_cmp(n, m.p[1], n->nick)) {
            r->joined = false;
            r->people = 0;
            ir_say(r, K_ERROR, t[0] ? "%s put you out (%s)." : "%s put you out.", who, t);
            return;
        }
        int i = ir_person(r, m.p[1]);
        if (i >= 0)
            ir_leave(r, i);
        ir_say(r, K_COME, t[0] ? "%s put %s out (%s)." : "%s put %s out.", who, x, t);
    } else if (ml_is(c, "NICK")) {
        if (!m.p[0][0])
            return;
        ir_show(x, sizeof x, m.p[0]);
        for (int i = 0; i < ir_rooms; i++) {
            r = ir_room[i];
            if (&ir_net[r->net] != n)
                continue;
            int at = r->kind == R_CHANNEL ? ir_person(r, m.from) : -1, hush = at >= 0 && !mine ? ir_talker(r, at) : 0;
            if (at >= 0) {
                struct ir_person p = ir_leave(r, at);
                ir_cpy(p.nick, sizeof p.nick, m.p[0]);
                ir_enter(r, p);
            }
            if (r->kind == R_PERSON && !ir_cmp(n, r->name, m.from) && (!ir_find(n, m.p[0]) || ir_find(n, m.p[0]) == r)) {
                ir_cpy(r->name, sizeof r->name, m.p[0]);
                ir_show(r->shown, sizeof r->shown, m.p[0]);
                at = 0;
            }
            ir_hush = hush;
            if (at >= 0 && !mine)
                ir_say(r, K_COME, "%s is now called %s.", who, x);
            else if (mine && (at >= 0 || r->kind == R_SERVER))
                ir_say(r, K_COME, "You are now called %s.", x);
            ir_hush = 0;
        }
        if (mine)
            ir_cpy(n->nick, sizeof n->nick, m.p[0]);
    } else if (ml_is(c, "TOPIC")) {
        if (!r)
            return;
        ir_show(r->topic, sizeof r->topic, m.p[1]);
        ir_say(r, K_INFO, r->topic[0] ? "%s changed the topic to: %s" : "%s took the topic away.", who, r->topic);
    } else if (ml_is(c, "MODE")) {
        ir_rest(t, sizeof t, &m, 1);
        if (r && r->kind == R_CHANNEL) {
            ir_modes(n, r, &m, 1, false);
            ir_say(r, K_COME, "%s set %s.", who, t);
        }
    } else if (ml_is(c, "INVITE")) {
        ir_show(x, sizeof x, m.p[1]);
        if (!ir_ignoring(n, &m))
            ir_say(ir_answer(n), K_INFO, "%s invites you to %s. Click on its name to go there.", who, x);
    } else if (ml_is(c, "AWAY")) {
        for (int i = 0; i < ir_rooms; i++)
            if (&ir_net[ir_room[i]->net] == n && ir_room[i]->kind == R_CHANNEL) {
                int at = ir_person(ir_room[i], m.from);
                if (at >= 0)
                    ir_room[i]->who[at].away = m.p[0][0] != 0, ir_changes++;
            }
    } else if (ml_is(c, "ERROR")) {
        ir_show(t, sizeof t, m.p[0]);
        ir_say(sv, K_ERROR, "%s", t);
    } else if (ml_is(c, "WALLOPS")) {
        ir_show(t, sizeof t, m.p[0]);
        ir_put(sv, K_NOTICE, 0, m.from, t);
    }
}

/* ---- a little of everything, often ---- */
static bool ir_pump(struct ir_net *n)           /* what waits goes out; false: the line is gone */
{
    for (;;) {
        if (n->wire_at == n->wire_n) {
            uint32_t now = TickCount();
            if (!n->out_n)
                return true;
            if ((int32_t)(n->owed - now) < 0)
                n->owed = now;
            if (n->state == IR_ON && n->owed - now > 10 * 60)
                return true;            /* two seconds a line, ten ahead at the most: RFC 1459, 8.10 */
            int k = 0;
            while (n->out[k++] != '\n')
                ;
            memcpy(n->wire, n->out, (size_t)k);
            n->out_n -= k;
            memmove(n->out, n->out + k, (size_t)n->out_n);
            n->wire_n = k, n->wire_at = 0;
            n->owed += 2 * 60;
        }
        int k = n->secure ? NetTLSSend(n->c, n->wire + n->wire_at, n->wire_n - n->wire_at) : NetTCPSend(n->c, n->wire + n->wire_at, n->wire_n - n->wire_at);
        if (k == E_AGAIN || k == 0)
            return true;
        if (k < 0)
            return false;
        n->wire_at += k;
    }
}
static void ir_take(struct ir_net *n, const char *b, int k)            /* bytes from the server */
{
    for (int i = 0; i < k; i++) {
        if (b[i] == '\n' || b[i] == '\r') {
            n->in[n->in_n] = 0;
            int len = n->in_n;
            bool whole = !n->too_long;
            n->in_n = 0;
            n->too_long = false;
            if (len && whole)
                ir_line(n, n->in);
            ir_sent = 0, ir_hush = 0;
            if (n->state != IR_HELLO && n->state != IR_ON)
                return;                 /* that was the end of it */
        } else if (n->in_n < (int)sizeof n->in - 1) {
            if (b[i])
                n->in[n->in_n++] = b[i];
        } else
            n->too_long = true;
    }
}
static void ir_step_net(struct ir_net *n)
{
    static char b[4096];
    uint32_t ip;
    int e;
    switch (n->state) {
    case IR_WAIT:
        if ((int32_t)(TickCount() - n->again) >= 0)
            ir_connect(n);
        break;
    case IR_LOOK:
        e = NetParseAddress(n->host, &ip) ? 0 : NetLookup(n->host, &ip);
        if (e == E_AGAIN) {
            if (ir_late(n->since, 30))
                ir_lost(n, "The server's name can't be looked up.");
        } else if (e)
            ir_lost(n, "There is no server of that name, or no network.");
        else if ((n->c = NetTCPConnect(ip, n->port)) < 0)
            ir_lost(n, "The network isn't ready.");
        else
            ir_state(n, IR_TCP);
        break;
    case IR_TCP:
        e = NetTCPState(n->c);
        if (e == kNetEstablished)
            ir_hello(n);
        else if (e == kNetClosed || ir_late(n->since, 30))
            ir_lost(n, "The server doesn't answer.");
        break;
    case IR_TLS:
        e = NetTLSState(n->c);
        if (e == 1)
            ir_hello(n);
        else if (e < 0 || e == 2)
            ir_lost(n, e < 0 ? NetTLSErrorText(e) : "The server hung up.");
        else if (ir_late(n->since, 45))
            ir_lost(n, "The server doesn't answer.");
        break;
    case IR_HELLO:
    case IR_ON:
        if (!ir_pump(n)) {
            ir_lost(n, "The line to the server went.");
            break;
        }
        for (int i = 0; i < 8; i++) {   /* some, then the others' turn */
            e = n->secure ? NetTLSReceive(n->c, b, sizeof b) : NetTCPReceive(n->c, b, sizeof b);
            if (e == E_AGAIN)
                break;
            if (e <= 0) {
                ir_lost(n, e ? "The line to the server went." : "The server hung up.");
                return;
            }
            n->heard = TickCount();
            ir_take(n, b, e);
            if (n->state != IR_HELLO && n->state != IR_ON)
                return;
        }
        if (n->state == IR_HELLO && ir_late(n->since, 90))
            ir_lost(n, "The server doesn't let us in.");
        else if (n->state == IR_ON && !n->asked && ir_late(n->since, 60)) {
            n->since = n->asked = TickCount();                  /* how long an answer takes, each minute */
            n->asked += !n->asked;
            ir_queue(n, "PING :party-line", true);
        } else if (n->state == IR_ON && ir_late(n->heard, 150))
            ir_lost(n, "The server went quiet.");
        else if (n->state == IR_ON && n->given && !n->monitor && ir_pals && ir_late(n->pal_when, 60))
            ir_pals_ask(n, "ISON ", 0);
        break;
    }
}
static void ir_step(void)
{
    for (int i = 0; i < IR_NETS; i++)
        if (ir_net[i].set.used)
            ir_step_net(&ir_net[i]);
}

/* ---- what is typed ---- */
static const struct { char name[10]; int id; char args[30], what[74]; } ir_cmds[] = {
    { "join", 1, "#room key", "go into a room" }, { "part", 2, "why", "leave this room, but keep what was said" },
    { "close", 3, "", "leave this room and take it off the list" }, { "msg", 4, "nick words", "say something to one person" },
    { "query", 5, "nick", "open a private talk" }, { "me", 6, "does something", "say what you are doing" },
    { "nick", 7, "name", "change your name" }, { "topic", 8, "words", "see the topic, or change it" },
    { "whois", 9, "nick", "who somebody is" }, { "whowas", 10, "nick", "who somebody was" },
    { "away", 11, "why", "say that you are away; on its own, that you are back" }, { "list", 12, "", "all the rooms of this network" },
    { "names", 13, "", "who is in this room" }, { "invite", 14, "nick #room", "ask somebody in" },
    { "kick", 15, "nick why", "put somebody out" }, { "ban", 16, "nick", "keep somebody out; on its own, the list" },
    { "unban", 17, "mask", "let them in again" }, { "op", 18, "nick", "make somebody an operator" }, { "deop", 19, "nick", "take that back" },
    { "voice", 20, "nick", "let somebody speak in a quiet room" }, { "devoice", 21, "nick", "take that back" },
    { "mode", 22, "modes", "see or change a room's modes" }, { "notice", 23, "nick words", "a notice" },
    { "ping", 24, "nick", "how long somebody's answer takes" }, { "ctcp", 25, "nick what", "ask somebody's program something" },
    { "ignore", 26, "nick or mask", "don't hear somebody; on its own, the list" }, { "unignore", 27, "nick or mask", "hear them again" },
    { "ns", 28, "words", "say something to NickServ" }, { "cs", 29, "words", "say something to ChanServ" },
    { "clear", 30, "", "forget what was said in this room" }, { "quit", 31, "why", "disconnect from this network" },
    { "connect", 32, "", "connect to this network again" }, { "raw", 33, "words", "exactly this to the server" },
    { "friend", 36, "nick", "be told when somebody comes; on its own, the list" }, { "unfriend", 37, "nick", "no more of that" },
    { "mute", 38, "", "nobody's calling rings in this room; again: it does" }, { "cycle", 39, "", "leave this room and come straight back" },
    { "say", 35, "words", "say this, even if it begins with /" }, { "ame", 40, "does something", "say what you are doing, in all this network's rooms" },
    { "amsg", 41, "words", "say something in all this network's rooms" }, { "time", 46, "nick", "what time it is where somebody is" },
    { "alias", 42, "name words", "a command of your own: $1 to $9 and $* are what follows it" }, { "unalias", 43, "name", "take it away" },
    { "roll", 45, "2d6", "throw dice, for all to see" }, { "haddock", 44, "nick", "what it says" }, { "knock", 47, "#room", "ask to be let into a room" },
    { "help", 34, "", "this list" }, { "j", 1, "", "" }, { "leave", 2, "", "" }, { "q", 5, "", "" }, { "w", 9, "", "" }, { "quote", 33, "", "" }, { "back", 11, "", "" },
    { "n", 13, "", "" }, { "k", 15, "", "" }, { "reconnect", 32, "", "" }, { "m", 4, "", "" }, { "bye", 31, "", "" },
};
static void ir_ignore(const char *mask, bool on)
{
    char w[100], keep[sizeof ir_ignored] = "";
    const char *s = ir_ignored;
    while (*s) {
        s = ir_word(s, w, sizeof w);
        if (ml_is(w, mask))
            continue;
        if (keep[0])
            ir_cat(keep, sizeof keep, " ");
        ir_cat(keep, sizeof keep, w);
    }
    if (on && strlen(keep) + strlen(mask) + 2 < sizeof keep) {
        if (keep[0])
            ir_cat(keep, sizeof keep, " ");
        ir_cat(keep, sizeof keep, mask);
    }
    ir_cpy(ir_ignored, sizeof ir_ignored, keep);
}
static void ir_list_ask(struct ir_net *n)
{
    if (n->state != IR_ON || n->listing)
        return;
    ir_listed = ir_list_least = 0;
    ir_list_net = (int)(n - ir_net);
    n->listing = true;
    ir_send(n, n->elist ? "LIST >4" : "LIST");
}
static const char *ir_alias(const char *name)   /* its words, up to a line's end; NULL: there is none */
{
    for (const char *s = ir_aliases; *s;) {
        char w[40];
        const char *t = ir_word(s, w, sizeof w);
        if (ml_is(w, name))
            return t;
        while (*s && *s++ != '\n')
            ;
    }
    return NULL;
}
static bool ir_set_alias(const char *name, const char *words)   /* words empty: gone; false: no space */
{
    static char keep[sizeof ir_aliases];
    keep[0] = 0;
    for (const char *s = ir_aliases; *s;) {
        char w[40], l[500];
        int k = 0;
        while (s[k] && s[k] != '\n')
            k++;
        ml_copy(l, sizeof l, s, k);
        s += k + (s[k] == '\n');
        ir_word(l, w, sizeof w);
        if (!ml_is(w, name))
            ir_cat(keep, sizeof keep, l), ir_cat(keep, sizeof keep, "\n");
    }
    if (strlen(keep) + strlen(name) + strlen(words) + 3 > sizeof keep || strlen(words) > 440)
        return false;
    if (words[0])
        ksnprintf(keep + strlen(keep), sizeof keep - strlen(keep), "%s %s\n", name, words);
    ir_cpy(ir_aliases, sizeof ir_aliases, keep);
    ir_kept++;
    return true;
}
static void ir_expand(char *o, int cap, const char *words, const char *rest)
{
    int k = 0;
    for (; *words && *words != '\n' && k < cap - 1; words++) {
        if (words[0] != '$' || (words[1] != '*' && (words[1] < '1' || words[1] > '9'))) {
            o[k++] = *words;
            continue;
        }
        char w[300];
        const char *s = rest;
        w[0] = 0;
        if (*++words == '*')
            ir_cpy(w, sizeof w, rest);
        else
            for (int i = *words - '0'; i; i--)
                s = ir_word(s, w, sizeof w);
        ir_cpy(o + k, cap - k, w);
        k += (int)strlen(o + k);
    }
    o[k] = 0;
}
static int ir_dice(int sides)
{
    static uint32_t x;
    x ^= TickCount() * 2654435761u + ir_changes + 1;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return (int)((x >> 8) % (uint32_t)sides) + 1;
}
/* A line typed in a room, in Mac Roman. Returns a room to go to, or NULL; *list: show the list of rooms */
static struct ir_room *ir_typed(struct ir_room *r, const char *s, bool *list)
{
    static char u[1700];
    char name[40], a[120], b[120];
    struct ir_net *n = &ir_net[r->net];
    bool on = n->state == IR_ON;
    *list = false;
    if (s[0] != '/' || s[1] == '/') {
        s += s[0] == '/';
        if (!s[0])
            return NULL;
        if (!on)
            ir_say(r, K_ERROR, "Not connected, so nobody would hear that. Type /connect.");
        else if (r->kind == R_SERVER)
            ir_say(r, K_ERROR, "Nobody listens here. Join a room first: /join #room, or Room List.");
        else if (r->kind == R_CHANNEL && !r->joined)
            ir_say(r, K_ERROR, "You aren't in this room any more. Type /join to go back.");
        else
            ir_talk(n, r->name, s, K_SAY);
        return NULL;
    }
    const char *rest = ir_word(s + 1, name, sizeof name);
    int id = 0;
    for (unsigned i = 0; i < ARRAY_SIZE(ir_cmds) && !id; i++)
        if (ml_is(name, ir_cmds[i].name))
            id = ir_cmds[i].id;
    if (!id && ir_alias(name)) {
        static int deep;
        char t[1000];
        if (deep > 3) {
            ir_say(r, K_ERROR, "/%s goes round in circles.", name);
            return NULL;
        }
        deep++;
        ir_expand(t, sizeof t, ir_alias(name), rest);
        struct ir_room *q = ir_typed(r, t, list);
        deep--;
        return q;
    }
    if (!id) {
        ir_say(r, K_ERROR, "There is no /%s here. /help lists what there is; /raw sends words as they are.", name);
        return NULL;
    }
    u[ml_to_utf8(u, sizeof u - 1, rest, (int)strlen(rest))] = 0;
    const char *more = ir_word(u, a, sizeof a), *after = ir_word(more, b, sizeof b);
    bool room = r->kind == R_CHANNEL;
    ir_asked_in[r->net] = r;
    switch (id) {                       /* those that need no connection */
    case 34:
        for (unsigned i = 0; i < ARRAY_SIZE(ir_cmds); i++)
            if (ir_cmds[i].what[0])
                ir_say(r, K_INFO, ir_cmds[i].args[0] ? "\002/%s\002 \035%s\035 - %s" : "\002/%s\002%s - %s", ir_cmds[i].name, ir_cmds[i].args, ir_cmds[i].what);
        return NULL;
    case 30: r->total = r->seen = 0; r->unread = r->called = 0; ir_changes++; return NULL;
    case 32: ir_connect(n); return NULL;
    case 31: ir_quit(n, u[0] ? u : "Party Line, on Ninefold"); return NULL;
    case 26: case 27:
        if (a[0])
            ir_ignore(a, id == 26), ir_show(b, sizeof b, a), ir_say(r, K_INFO, id == 26 ? "You won't hear %s." : "You will hear %s again.", b);
        else
            ir_say(r, K_INFO, ir_ignored[0] ? "Not heard: %s" : "You hear everybody.", ir_ignored);
        return NULL;
    case 36: case 37:
        if (!a[0]) {
            char t[IR_TEXT] = "";
            for (int i = 0; i < ir_pals; i++) {
                ir_show(b, sizeof b, ir_pal[i].nick);
                ir_cat(t, sizeof t, b), ir_cat(t, sizeof t, ir_pal[i].here ? " (here)  " : "  ");
            }
            ir_say(r, K_INFO, ir_pals ? "Your friends: %s" : "No friends yet: /friend and a name. You are told when they come.", t);
        } else {
            char w[IR_NICK];
            ir_cpy(w, sizeof w, a);
            ir_show(b, sizeof b, w);
            bool ok = ir_befriend(w, id == 36);
            ir_say(r, ok ? K_INFO : K_ERROR, !ok ? id == 36 ? "There is no space for %s: forty friends are the most." : "%s isn't in the list." :
                   id == 36 ? "You will be told when %s comes." : "You won't be told about %s any more.", b);
        }
        return NULL;
    case 38:
        r->quiet = !r->quiet;
        ir_kept++;
        ir_say(r, K_INFO, r->quiet ? "It is quiet here now: nobody's calling rings." : "You will hear it again when somebody calls you here.");
        return NULL;
    case 42: case 43: {
        if (!a[0]) {
            for (const char *s = ir_aliases; *s;) {
                char w[40], l[500];
                int k = 0;
                while (s[k] && s[k] != '\n')
                    k++;
                ml_copy(l, sizeof l, s, k);
                s += k + (s[k] == '\n');
                const char *t = ir_word(l, w, sizeof w);
                ir_say(r, K_INFO, "\002/%s\002: %s", w, t);
            }
            if (!ir_aliases[0])
                ir_say(r, K_INFO, "None yet. For example: /alias hug /me gives $1 a hug");
            return NULL;
        }
        char w[40];
        const char *words = ir_word(rest, w, sizeof w), *plain = w[0] == '/' ? w + 1 : w;
        bool ours = false;
        for (unsigned i = 0; i < ARRAY_SIZE(ir_cmds); i++)
            ours = ours || ml_is(ir_cmds[i].name, plain);
        if (!plain[0] || (id == 42 && ours)) {
            ir_say(r, K_ERROR, "/%s is a command already.", plain);
            return NULL;
        }
        if (id == 42 && !words[0])
            break;
        ir_say(r, K_INFO, !ir_set_alias(plain, id == 42 ? words : "") ? "There is no space for /%s." : id == 42 ? "/%s is yours." : "/%s is gone.", plain);
        return NULL;
    }
    case 3:
        if (r->kind == R_SERVER)
            return NULL;
        if (room && r->joined && on)
            ir_send(n, "PART %s", r->name);
        ir_shut(r);
        return NULL;
    }
    if (!on) {
        ir_say(r, K_ERROR, "Not connected. Type /connect.");
        return NULL;
    }
    switch (id) {
    case 1: {
        if (!a[0]) {
            if (room)
                ir_send(n, r->key[0] ? "JOIN %s %s" : "JOIN %s", r->name, r->key);
            return NULL;
        }
        char t[130];
        ksnprintf(t, sizeof t, "%s%s", ir_is_channel(n, a) ? "" : "#", a);
        struct ir_room *q = ir_find(n, t);
        if (q && q->joined)
            return q;
        ir_send(n, b[0] ? "JOIN %s %s" : "JOIN %s", t, b);
        return NULL;
    }
    case 2: {
        bool named = ir_is_channel(n, a);
        if (named || room)
            ir_send(n, "PART %s :%s", named ? a : r->name, named ? more : u);
        return NULL;
    }
    case 4: case 23: case 28: case 29: {
        const char *to = id == 28 ? "NickServ" : id == 29 ? "ChanServ" : a, *words = rest;
        if (id < 28) {
            char skip[120];
            words = ir_word(rest, skip, sizeof skip);
        }
        if (!to[0] || !words[0])
            break;
        if (id == 4 && !ir_is_channel(n, to)) {
            struct ir_room *q = ir_open(n, R_PERSON, to);
            ir_talk(n, to, words, K_SAY);
            return q;
        }
        if (id >= 28) {                 /* there may be a password in it: not shown, not kept */
            ir_send(n, "PRIVMSG %s :%s", to, u);
            ir_say(ir_server(n), K_INFO, "To %s: %s", to, ml_begins(words, "help") || ml_begins(words, "info") ? words : "(sent)");
        } else
            ir_talk(n, to, words, id == 23 ? K_NOTICE : K_SAY);
        return NULL;
    }
    case 5:
        if (!a[0] || ir_is_channel(n, a))
            break;
        return ir_open(n, R_PERSON, a);
    case 6:
        if (r->kind == R_SERVER || !rest[0])
            break;
        ir_talk(n, r->name, rest, K_ACTION);
        return NULL;
    case 7: if (!a[0]) break; ir_send(n, "NICK %s", a); return NULL;
    case 8:
        if (!room)
            break;
        if (u[0])
            ir_send(n, "TOPIC %s :%s", r->name, u);
        else
            ir_say(r, K_INFO, r->topic[0] ? "The topic is: %s" : "There is no topic.", r->topic);
        return NULL;
    case 9: case 10: {
        const char *w = a[0] ? a : r->kind == R_PERSON ? r->name : n->nick;
        ir_send(n, id == 9 ? "WHOIS %s %s" : "WHOWAS %s", w, w);
        return NULL;
    }
    case 11: ir_send(n, u[0] ? "AWAY :%s" : "AWAY", u); return NULL;
    case 12: *list = true; ir_list_ask(n); return NULL;
    case 13: {
        if (!room)
            break;
        char t[IR_TEXT] = "";
        ir_say(r, K_INFO, "%d %s here:", r->people, r->people == 1 ? "person" : "people");
        for (int i = 0; i < r->people; i++) {
            char w[60], g[2] = { (char)ir_sign(n, r->who[i].modes), 0 };
            ir_show(w, sizeof w, r->who[i].nick);
            if (strlen(t) + strlen(w) > 400)
                ir_say(r, K_INFO, "%s", t), t[0] = 0;
            ir_cat(t, sizeof t, g);
            ir_cat(t, sizeof t, w);
            ir_cat(t, sizeof t, "  ");
        }
        ir_say(r, K_INFO, "%s", t);
        return NULL;
    }
    case 14:
        if (!a[0] || (!b[0] && !room))
            break;
        ir_send(n, "INVITE %s %s", a, b[0] ? b : r->name);
        return NULL;
    case 15:
        if (!room || !a[0])
            break;
        ir_send(n, "KICK %s %s :%s", r->name, a, more);
        return NULL;
    case 16: case 17:
        if (!room)
            break;
        if (!a[0])
            ir_send(n, "MODE %s +b", r->name);
        else
            ir_send(n, ir_has(a, '!') || ir_has(a, '@') || ir_has(a, '*') || a[0] == '$' ? "MODE %s %cb %s" : "MODE %s %cb %s!*@*", r->name, id == 16 ? '+' : '-', a);
        return NULL;
    case 18: case 19: case 20: case 21:
        if (!room || !a[0])
            break;
        ir_send(n, "MODE %s %c%c %s", r->name, id & 1 ? '-' : '+', id < 20 ? 'o' : 'v', a);
        return NULL;
    case 22:
        if (a[0] != '+' && a[0] != '-' && (ir_is_channel(n, a) || !ir_cmp(n, a, n->nick) || !room))
            ir_send(n, "MODE %s", a[0] ? u : n->nick);
        else if (a[0] && !room)
            ir_send(n, "MODE %s %s", n->nick, u);
        else if (a[0])
            ir_send(n, "MODE %s %s", r->name, u);
        else
            ir_say(r, K_INFO, r->modes[0] ? "This room's modes: +%s" : "This room has no modes.", r->modes);
        return NULL;
    case 35:
        if (r->kind == R_SERVER || !rest[0])
            break;
        ir_talk(n, r->name, rest, K_SAY);
        return NULL;
    case 39:
        if (!room)
            break;
        if (r->joined)
            ir_send(n, "PART %s", r->name);
        ir_send(n, r->key[0] ? "JOIN %s %s" : "JOIN %s", r->name, r->key);
        return NULL;
    case 40: case 41:
        if (!rest[0])
            break;
        for (int i = 0; i < ir_rooms; i++)
            if (&ir_net[ir_room[i]->net] == n && ir_room[i]->kind == R_CHANNEL && ir_room[i]->joined)
                ir_talk(n, ir_room[i]->name, rest, id == 40 ? K_ACTION : K_SAY);
        return NULL;
    case 44: {
        char t[200], w[80];
        ir_word(rest, w, sizeof w);
        if (r->kind == R_SERVER || !w[0])
            break;
        ksnprintf(t, sizeof t, "slaps %s about the face with a damp haddock", w);
        ir_talk(n, r->name, t, K_ACTION);
        return NULL;
    }
    case 45: {
        char t[300];
        int dice = 0, sides = 0, sum = 0;
        const char *s = a;
        for (; *s >= '0' && *s <= '9'; s++)
            dice = MIN(dice * 10 + *s - '0', 1000);
        if (*s == 'd' || *s == 'D')
            sides = ir_num(s + 1);
        if (!a[0])
            dice = 1, sides = 6;
        if (r->kind == R_SERVER || dice < 1 || dice > 20 || sides < 2 || sides > 1000)
            break;
        ksnprintf(t, sizeof t, "rolls %dd%d:", dice, sides);
        for (int i = 0; i < dice; i++) {
            int v = ir_dice(sides);
            sum += v;
            ksnprintf(t + strlen(t), sizeof t - strlen(t), i ? " + %d" : " %d", v);
        }
        if (dice > 1)
            ksnprintf(t + strlen(t), sizeof t - strlen(t), " = %d", sum);
        ir_talk(n, r->name, t, K_ACTION);
        return NULL;
    }
    case 46: if (!a[0]) break; ir_send(n, "PRIVMSG %s :\001TIME\001", a); return NULL;
    case 47: if (!a[0]) break; ir_send(n, "KNOCK %s :%s", a, more[0] ? more : "Please may I come in?"); return NULL;
    case 24: if (!a[0]) break; ir_send(n, "PRIVMSG %s :\001PING %u\001", a, TickCount()); return NULL;
    case 25:
        if (!a[0] || !b[0])
            break;
        for (char *p = b; *p; p++)
            *p = *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p;
        if (after[0])
            ir_send(n, "PRIVMSG %s :\001%s %s\001", a, b, after);
        else
            ir_send(n, "PRIVMSG %s :\001%s\001", a, b);
        return NULL;
    case 33: if (u[0]) ir_send(n, "%s", u); return NULL;
    }
    for (unsigned i = 0; i < ARRAY_SIZE(ir_cmds); i++)
        if (ir_cmds[i].id == id) {
            ir_say(r, K_ERROR, "It goes like this%s: /%s %s", room ? "" : ", in a room", ir_cmds[i].name, ir_cmds[i].args);
            break;
        }
    return NULL;
}
