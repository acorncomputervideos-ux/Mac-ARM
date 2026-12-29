/*
 * Flipside's engine: Soulseek (docs/FLIPSIDE.md). The server introduces
 * people and passes questions round; files go from one person straight to
 * another. It knows nothing of windows, and stands on so_alloc, so_free,
 * so_random, so_note (something worth showing happened), so_exists and
 * so_delete (files on the card), and the Net... and NFStore... calls.
 *
 * Nothing in Soulseek is in code, and nobody is who they say for certain.
 * So everything that arrives is measured before it is believed, no address
 * inside a home is ever called, no file is taken that wasn't asked for,
 * and only what was put in the shared list can be given: a name asked for
 * is looked up there, and never used as a path.
 */
#pragma once
#include "apps/flipside/wire.h"
#include "src/media/inflate.h"

enum { SO_NAME = 40, SO_CONNS = 60, SO_GETS = 400, SO_GIVES = 200, SO_FOUND = 5000, SO_WORDS = 4 << 20, SO_CHUNK = 64 << 10, SO_HELD = 28 << 20 };
enum { SEC60 = 60, SO_MAJOR = 177, SO_MINOR = 917 };   /* 177: programs of one's own (the protocol's notes) */

enum { SO_OFF, SO_LOOKUP, SO_CALLING, SO_SIGNING, SO_ON, SO_WAITING };
enum { N_STATE = 1, N_FOUND, N_GET, N_DONE, N_GIVE, N_WORD, N_SHELF, N_TROUBLE, N_WISH, N_ROOM, N_ROOMS, N_PERSON };
static void so_note(int what, int which);
static bool so_exists(const char *path);
static void so_delete(const char *path);

static int so_state;
static char so_why[160], so_greet[400];
static char so_me[SO_NAME], so_pass[64], so_host[80] = "server.slsknet.org";
static int so_port = 2242, so_mine = 2234;      /* the server's port; ours, for others to call */
static uint32_t so_now;
static int so_down_limit, so_up_limit;          /* bytes a second; 0: none */
static const char *so_folder = "/boot/Downloads/Soulseek";
static int64_t so_got_all, so_given_all;

static bool so_due(uint32_t when) { return (int32_t)(so_now - when) >= 0; }
static uint32_t so_token(void) { static uint32_t t; if (!t) t = so_random() & 0x3fffffff; return ++t ? t : ++t; }
static void trouble(const char *s)
{
    ksnprintf(so_why, sizeof so_why, "%s", s);
    so_note(N_TROUBLE, 0);
}

/* ---- what was found, and what is on somebody's shelf ---- */
struct found { uint32_t name, who; int64_t size; int32_t kbps, secs, rate, speed, queue; uint8_t bits, vbr, open, kind; };
struct list { struct found *f; int n, cap; char *text; int ntext, captext; bool more; };
static struct list so_shelf;                    /* one person's things */
/* A search and its answers. A wish is one that is asked again, for as long
 * as we are signed in, whenever the server says we may (2.0). */
enum { SO_HUNTS = 8, SO_WISH_MOST = 1000 };
struct hunt { char words[200]; uint32_t token; struct list l; int answers, fresh; bool wish; };
static struct hunt hunts[SO_HUNTS];
static int so_hunts, so_at;                     /* how many; the one looked at */
static char so_shelf_of[SO_NAME];
static int so_shelf_state;                      /* 0 none, 1 asked, 2 here, -1 it couldn't be had */
static uint32_t so_shelf_when;
static const char *said(const struct list *l, uint32_t at) { return l->text + at; }
static bool list_room(struct list *l, int text, int cap, int captext)
{
    if (l->n >= l->cap) {
        int want = MIN(MAX(l->cap * 2, 500), cap);
        struct found *f = want > l->cap ? so_alloc((size_t)want * sizeof *f) : NULL;
        if (!f)
            return false;
        if (l->n)
            memcpy(f, l->f, (size_t)l->n * sizeof *f);
        so_free(l->f);
        l->f = f;
        l->cap = want;
    }
    if (l->ntext + text > l->captext) {
        int want = MIN(MAX(l->captext * 2, l->ntext + text + 65536), captext);
        char *t = want >= l->ntext + text ? so_alloc((size_t)want) : NULL;
        if (!t)
            return false;
        if (l->ntext)
            memcpy(t, l->text, (size_t)l->ntext);
        so_free(l->text);
        l->text = t;
        l->captext = want;
    }
    return true;
}
static uint32_t list_say(struct list *l, const uint8_t *a, int na, const uint8_t *b, int nb)  /* a\b */
{
    uint32_t at = (uint32_t)l->ntext;
    if (na) {
        memcpy(l->text + l->ntext, a, (size_t)na);
        l->ntext += na;
        l->text[l->ntext++] = '\\';
    }
    memcpy(l->text + l->ntext, b, (size_t)nb);
    l->ntext += nb;
    for (int i = (int)at; i < l->ntext; i++)
        if (!l->text[i])                        /* it couldn't be asked for by name */
            l->text[i] = '?';
    l->text[l->ntext++] = 0;
    return at;
}
static void list_clear(struct list *l)
{
    so_free(l->f);
    so_free(l->text);
    memset(l, 0, sizeof *l);
}
/* One file of a list, in the form every list has. */
struct afile { const uint8_t *name; int n; int64_t size; int kbps, secs, rate, bits, vbr; };
static bool rd_file(struct rd *r, struct afile *f)
{
    int n;
    memset(f, 0, sizeof *f);
    rd_8(r);
    f->name = rd_bytes(r, &f->n);
    f->size = (int64_t)rd_64(r);
    rd_bytes(r, &n);
    uint32_t na = rd_32(r);
    for (uint32_t i = 0; i < na && !r->bad; i++) {
        uint32_t what = rd_32(r), v = rd_32(r);
        int k = (int)MIN(v, 0x7ffffff);
        if (what == 0) f->kbps = k;
        else if (what == 1) f->secs = k;
        else if (what == 2) f->vbr = k != 0;
        else if (what == 4) f->rate = k;
        else if (what == 5) f->bits = MIN(k, 255);
    }
    return !r->bad && f->n > 0 && f->n < 2000 && f->size >= 0;
}

/* ---- connections ---- */
enum { K_FREE, K_ASK, K_DIAL, K_GREET, K_OPEN };        /* asking where; calling; hearing who it is; talking */
struct conn {
    int state, tcp, type;                       /* 'P', 'F', 'D' */
    char user[SO_NAME];                         /* who they say they are, unless we called */
    uint32_t token, ip, since, heard;
    bool ours, reply;                           /* ours: we wanted it. reply: we call because they couldn't: say the token */
    bool asked_shelf, bye;
    uint8_t head[4];
    int nhead;
    uint8_t *msg;
    int need, got, cap;
    uint8_t *tx;
    int txat, txn, txcap;
    int get, give;                              /* + 1: which file it carries */
    uint8_t little[8];
    int nlittle;
    int level; char root[SO_NAME];              /* 'D' */
};
static struct conn conns[SO_CONNS];
static int64_t so_held;                         /* bytes waiting in all of them */

static void gave_way(struct conn *c);           /* what it was for must do without it */
static void conn_drop(struct conn *c)
{
    if (!c->state)
        return;
    if (c->tcp >= 0)
        NetTCPAbort(c->tcp);
    struct conn was = *c;
    so_free(c->msg);
    so_free(c->tx);
    so_held -= c->cap + c->txcap;
    memset(c, 0, sizeof *c);
    c->tcp = -1;
    gave_way(&was);
}
static struct conn *conn_new(int state, int tcp, int type, const char *user)
{
    int from = 0;
    struct conn *free = NULL;
    for (int i = 0; i < SO_CONNS; i++) {
        if (!conns[i].state) {
            if (!free)
                free = &conns[i];
        } else {
            from += !conns[i].ours;
        }
    }
    bool ours = state == K_ASK;
    if (!free || (!ours && from >= SO_CONNS - 16))      /* strangers can't take every place */
        return NULL;
    memset(free, 0, sizeof *free);
    free->state = state;
    free->tcp = tcp;
    free->type = type;
    free->ours = ours;
    free->since = free->heard = so_now;
    ksnprintf(free->user, SO_NAME, "%s", user);
    return free;
}
/* An address that is out in the world: a stranger's message mustn't make us
 * call the printer, the router, or ourselves. */
static bool so_public(uint32_t ip)
{
#ifdef SO_TEST_LOCAL
    if (ip >> 24 == 127)
        return true;
#endif
    int a = (int)(ip >> 24), b = (int)(ip >> 16 & 255);
    return a && a < 224 && a != 10 && a != 127 && !(a == 172 && b >= 16 && b < 32) && !(a == 192 && b == 168) && !(a == 169 && b == 254) && !(a == 100 && b >= 64 && b < 128);
}
static bool tx_room(struct conn *c, int n)
{
    if (c->txn + n <= c->txcap)
        return true;
    int want = MAX(c->txn + n, MAX(c->txcap * 2, 512));
    uint8_t *t = so_held + want > SO_HELD ? NULL : so_alloc((size_t)want);
    if (!t)
        return false;
    if (c->txn)
        memcpy(t, c->tx, (size_t)c->txn);
    so_free(c->tx);
    so_held += want - c->txcap;
    c->tx = t;
    c->txcap = want;
    return true;
}
static bool conn_send(struct conn *c, const void *b, int n)
{
    if (!c || !tx_room(c, n))
        return false;
    memcpy(c->tx + c->txn, b, (size_t)n);
    c->txn += n;
    return true;
}
static bool conn_first(struct conn *c, const void *b, int n)   /* before what is waiting already */
{
    if (!tx_room(c, n))
        return false;
    memmove(c->tx + n, c->tx, (size_t)c->txn);
    memcpy(c->tx, b, (size_t)n);
    c->txn += n;
    return true;
}
/* A message is built here, with its length in front, and copied from here. */
static uint8_t so_mb[6000];
static struct wr msg_begin(uint32_t code, bool small)
{
    struct wr w = { so_mb, 4, sizeof so_mb, false };
    if (small)
        wr_8(&w, (int)code);
    else
        wr_32(&w, code);
    return w;
}
static bool msg_send(struct conn *c, struct wr *w)
{
    if (w->over)
        return false;
    int n = w->n;
    w->n = 0;
    wr_32(w, (uint32_t)(n - 4));
    return conn_send(c, w->b, n);
}

/* ---- the server ---- */
static struct conn srv = { .tcp = -1 };
static uint32_t so_again, so_pinged;            /* when to try again */
static int so_tries, so_lookups;
static bool so_wanted;                          /* we mean to be on */
static void srv_1s(uint32_t code, const char *s) { struct wr w = msg_begin(code, false); wr_str(&w, s); msg_send(&srv, &w); }
static void srv_1n(uint32_t code, uint32_t v) { struct wr w = msg_begin(code, false); wr_32(&w, v); msg_send(&srv, &w); }
static void srv_1b(uint32_t code, bool v) { struct wr w = msg_begin(code, false); wr_8(&w, v); msg_send(&srv, &w); }

/* Somebody to talk to: the connection there is, or one begun. Both ways are
 * tried at once: we call them, and the server asks them to call us. */
static struct conn *so_link(const char *user, int type)
{
    for (int i = 0; i < SO_CONNS && type == 'P'; i++)
        if (conns[i].state && conns[i].state != K_GREET && conns[i].type == 'P' && !conns[i].bye && !strcmp(conns[i].user, user))
            return &conns[i];
    if (so_state != SO_ON)
        return NULL;
    struct conn *c = conn_new(K_ASK, -1, type, user);
    if (!c)
        return NULL;
    c->token = so_token();
    struct wr w = msg_begin(18, false);
    char t[2] = { (char)type, 0 };
    wr_32(&w, c->token);
    wr_str(&w, user);
    wr_str(&w, t);
    msg_send(&srv, &w);
    srv_1s(3, user);
    return c;
}
static void conn_dial(struct conn *c, uint32_t ip, int port)
{
    if (!so_public(ip) || port <= 0 || port > 65535 || c->tcp >= 0)
        return;
    c->tcp = NetTCPConnect(ip, (uint16_t)port);
    c->ip = ip;
    if (c->tcp >= 0)
        c->state = K_DIAL;
}
static void conn_opened(struct conn *c)         /* it is through: say who we are */
{
    struct wr w = msg_begin(c->reply ? 0 : 1, true);
    if (c->reply) {
        wr_32(&w, c->token);
    } else {
        char t[2] = { (char)c->type, 0 };
        wr_str(&w, so_me);
        wr_str(&w, t);
        wr_32(&w, 0);
    }
    int n = w.n;
    w.n = 0;
    wr_32(&w, (uint32_t)(n - 4));
    conn_first(c, w.b, n);
    c->state = K_OPEN;
    c->heard = so_now;
}

/* ---- what we want ---- */
enum { G_FREE, G_WAIT, G_ASKED, G_READY, G_MOVE, G_DONE, G_FAILED, G_PAUSED };
struct get {
    int state;
    char user[SO_NAME];
    char *path, *local;                         /* their name for it; ours, with its folders */
    int64_t size, got, sure;                    /* sure: written on the card */
    uint32_t token, when, asked;                /* when: to do the next thing */
    int place, tries, speed, second, store, busy, kind;
    int64_t tried_at;                           /* how much was here when it was last tried */
    bool odd, made;                             /* odd: it isn't what its name says. made: the file is ours */
    uint8_t *buf;                               /* what has come but isn't yet a whole chunk */
    int nbuf;
    uint8_t first[64];
    char why[80];
};
static struct get gets[SO_GETS];
static int so_get_slots = 3;
static void get_say(struct get *g, int state, const char *why)
{
    g->state = state;
    ksnprintf(g->why, sizeof g->why, "%s", why);
    so_note(state == G_DONE ? N_DONE : N_GET, (int)(g - gets));
}
static void get_unlink(struct get *g)           /* no connection carries it any more */
{
    for (int i = 0; i < SO_CONNS; i++)
        if (conns[i].state && conns[i].get == g - gets + 1) {
            conns[i].get = 0;
            conn_drop(&conns[i]);
        }
}
static void get_shut(struct get *g)
{
    if (g->store >= 0)
        NFStoreClose(g->store);
    so_free(g->buf);
    g->buf = NULL;
    g->store = -1;
    g->busy = g->nbuf = 0;
}
static char *so_copy(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = so_alloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}
static const char *get_local(const char *path)  /* a name on the card that nobody has yet */
{
    static char out[400];
    char file[130], dir[90], stem[130];
    const char *l = leaf(path), *d = path;
    int nd = 0;
    if (l > path) {                             /* the folder it was in, to keep an album together */
        const char *e = l - 1;
        d = e;
        while (d > path && d[-1] != '\\' && d[-1] != '/')
            d--;
        nd = (int)(e - d);
    }
    so_safe(file, sizeof file - 8, l, (int)strlen(l));
    if (nd > 0)
        so_safe(dir, sizeof dir, d, nd);
    ksnprintf(stem, sizeof stem, "%s", file);
    const char *e = ending(file);
    if (*e)
        stem[e - file - 1] = 0;
    for (int k = 1; k < 100; k++) {
        char num[12] = "";
        if (k > 1)
            ksnprintf(num, sizeof num, " (%d)", k);
        ksnprintf(out, sizeof out, "%s%s%s/%s%s%s%s", so_folder, nd > 0 ? "/" : "", nd > 0 ? dir : "", stem, num, *e ? "." : "", e);
        bool taken = so_exists(out);
        for (int i = 0; i < SO_GETS && !taken; i++)
            taken = gets[i].state && gets[i].local && same_text(gets[i].local, out);
        if (!taken)
            return out;
    }
    return NULL;
}
/* Fetch a file; -1 and why not. */
static int so_fetch(const char *user, const char *path, int64_t size, const char **why)
{
    int k = -1;
    for (int i = 0; i < SO_GETS; i++) {
        if (!gets[i].state) {
            if (k < 0)
                k = i;
        } else if (!strcmp(gets[i].user, user) && !strcmp(gets[i].path, path)) {
            *why = gets[i].state == G_DONE ? "That one has been fetched already." : "That one is on the list already.";
            return -1;
        }
    }
    if (k < 0) {
        *why = "The list is full: clear away those that are done.";
        return -1;
    }
    if (size <= 0 || size >= 0xffffffffll) {
        *why = size > 0 ? "It is too large for this card: a file may be up to 4 GB." : "There is nothing in that file.";
        return -1;
    }
    if (!strcmp(user, so_me)) {
        *why = "That one is yours.";
        return -1;
    }
    struct get *g = &gets[k];
    const char *local = get_local(path);
    memset(g, 0, sizeof *g);
    g->store = -1;
    g->path = so_copy(path);
    g->local = local ? so_copy(local) : NULL;
    if (!g->path || !g->local) {
        so_free(g->path);
        so_free(g->local);
        memset(g, 0, sizeof *g);
        *why = "There isn't enough memory.";
        return -1;
    }
    ksnprintf(g->user, SO_NAME, "%s", user);
    g->size = size;
    g->kind = kind_of(path);
    g->when = so_now;
    get_say(g, G_WAIT, "");
    return k;
}
static void so_get_remove(int i)
{
    struct get *g = &gets[i];
    if (!g->state)
        return;
    get_unlink(g);
    get_shut(g);
    if (g->state != G_DONE && g->made)          /* half a song is no use to anybody */
        so_delete(g->local);
    so_free(g->path);
    so_free(g->local);
    memset(g, 0, sizeof *g);
    so_note(N_GET, i);
}
static void so_get_pause(int i)
{
    struct get *g = &gets[i];
    if (!g->state || g->state == G_DONE || g->state == G_PAUSED)
        return;
    get_unlink(g);
    g->got = g->sure;
    get_shut(g);
    get_say(g, G_PAUSED, "");
}
static void so_get_resume(int i)
{
    struct get *g = &gets[i];
    if (g->state != G_PAUSED && g->state != G_FAILED)
        return;
    g->tries = 0;
    g->when = so_now;
    get_say(g, G_WAIT, "");
}
static void get_later(struct get *g, int secs, const char *why)
{
    get_unlink(g);
    g->got = g->sure;
    get_shut(g);
    g->token = 0;
    g->speed = 0;
    if (g->sure > g->tried_at)
        g->tries = 0;
    g->tried_at = g->sure;
    if (++g->tries > 12) {
        get_say(g, G_FAILED, why);
        return;
    }
    g->when = so_now + (uint32_t)(secs * SEC60);
    get_say(g, G_WAIT, why);
}
static void get_done(struct get *g)
{
    get_unlink(g);
    get_shut(g);
    g->odd = !looks_right(g->kind, g->first, (int)MIN(g->size, 64));
    g->speed = 0;
    so_got_all += g->size;
    get_say(g, G_DONE, g->odd ? "What is in it is not what its name says: take care" : "");
}
static void get_store(struct get *g)            /* room on the card, and the writes that are over */
{
    NFStoreResult r;
    if (g->store < 0) {
        int64_t room = NFStoreRoom(so_folder);
        if (room >= 0 && room < g->size - g->sure + (8 << 20) && !g->made) {
            get_unlink(g);
            get_say(g, G_FAILED, "There isn't room for it on the card");
            return;
        }
        g->store = NFStoreNew();
        if (g->store >= 0 && (NFStoreAddFile(g->store, g->local, (uint32_t)g->size, true) < 0 || NFStorePrepare(g->store, true, 1)))
            get_shut(g);
        if (g->store >= 0 && !(g->buf = so_alloc(SO_CHUNK)))
            get_shut(g);
        if (g->store >= 0) {
            g->busy = 1;
            g->made = true;
        }
        return;
    }
    while (NFStoreDone(g->store, &r, NULL, 0)) {
        g->busy--;
        if (r.error) {
            get_unlink(g);
            get_shut(g);
            get_say(g, G_FAILED, r.error == E_EXIST ? "Another file has its name now" : "The card couldn't be written to");
            return;
        }
        if (r.tag == 2)
            g->sure = MIN(g->sure + SO_CHUNK, g->got);
    }
    if (g->state == G_MOVE && g->sure >= g->size && g->got >= g->size)
        get_done(g);
}

static bool get_flush(struct get *g)             /* a chunk to the card; false: it is busy */
{
    int e = NFStoreWrite(g->store, g->got, g->buf, g->nbuf, NULL, 2);
    if (e)
        return false;
    if (!g->got)
        memcpy(g->first, g->buf, (size_t)MIN(g->nbuf, (int)sizeof g->first));
    g->got += g->nbuf;
    g->nbuf = 0;
    g->busy++;
    return true;
}

/* ---- what we share: nothing, until a folder is chosen ---- */
struct share { char *path; char *name; uint32_t size; };        /* where it is; what others call it */
static struct share *shares;
static int nshares, cap_shares, so_share_dirs;
static uint8_t *so_list;                        /* the whole of it, as others are sent it */
static int so_nlist;
static char *so_banned;                         /* phrases the server won't have in answers: words with a nought between */
static int so_nbanned;
enum { V_FREE, V_QUEUED, V_OFFERED, V_LINK, V_MOVE, V_LAST };
struct give {
    int state;
    char user[SO_NAME];
    int share;
    uint32_t token, when, order;
    int64_t sent;
    int store, busy, speed, second;
    int nbuf, at;
    uint8_t *buf;
};
static struct give gives[SO_GIVES];
static int so_give_slots = 2;
static void give_drop(struct give *v)
{
    int i = (int)(v - gives);
    for (int k = 0; k < SO_CONNS; k++)
        if (conns[k].state && conns[k].give == i + 1) {
            conns[k].give = 0;
            conn_drop(&conns[k]);
        }
    if (v->store >= 0)
        NFStoreClose(v->store);
    so_free(v->buf);
    memset(v, 0, sizeof *v);
    v->store = -1;
    so_note(N_GIVE, i);
}
static void so_share_none(void)
{
    for (int i = 0; i < SO_GIVES; i++)
        if (gives[i].state)
            give_drop(&gives[i]);
    for (int i = 0; i < nshares; i++) {
        so_free(shares[i].path);
        so_free(shares[i].name);
    }
    so_free(shares);
    so_free(so_list);
    shares = NULL;
    so_list = NULL;
    nshares = cap_shares = so_nlist = so_share_dirs = 0;
}
/* Files of a folder must come one after another. `name`: "Shared\Album\Song.mp3". */
static bool so_share_add(const char *path, const char *name, uint32_t size)
{
    if (nshares >= 20000)
        return false;
    if (nshares >= cap_shares) {
        int want = MAX(cap_shares * 2, 256);
        struct share *s = so_alloc((size_t)want * sizeof *s);
        if (!s)
            return false;
        if (nshares)
            memcpy(s, shares, (size_t)nshares * sizeof *s);
        so_free(shares);
        shares = s;
        cap_shares = want;
    }
    struct share s = { so_copy(path), so_copy(name), size };
    if (!s.path || !s.name) {
        so_free(s.path);
        so_free(s.name);
        return false;
    }
    shares[nshares++] = s;
    return true;
}
static int dir_len(const char *name) { int n = (int)(leaf(name) - name); return n ? n - 1 : 0; }
static bool same_dir(int a, int b)
{
    int n = dir_len(shares[a].name), i = 0;
    while (i < n && shares[a].name[i] == shares[b].name[i])
        i++;
    return i == n && n == dir_len(shares[b].name);
}
static void wr_file(struct wr *w, int i, bool whole)
{
    const char *n = whole ? shares[i].name : leaf(shares[i].name);
    wr_8(w, 1);
    wr_str(w, n);
    wr_64(w, shares[i].size);
    wr_str(w, ending(n));
    wr_32(w, 0);
}
/* The shares in folder `only` (or all of them), as code 5 and code 37 have them. */
static void wr_dirs(struct wr *w, const char *only)
{
    int count_at = w->n, dirs = 0;
    wr_32(w, 0);
    for (int i = 0; i < nshares && !w->over;) {
        int e = i;
        while (e < nshares && same_dir(i, e))
            e++;
        int nd = dir_len(shares[i].name);
        if (!only || same_bytes(only, (const uint8_t *)shares[i].name, nd)) {
            dirs++;
            wr_32(w, (uint32_t)nd);
            wr_raw(w, shares[i].name, nd);
            wr_32(w, (uint32_t)(e - i));
            for (int k = i; k < e; k++)
                wr_file(w, k, false);
        }
        i = e;
    }
    if (!w->over) {
        int end = w->n;
        w->n = count_at;
        wr_32(w, (uint32_t)dirs);
        w->n = end;
    }
    if (!only)
        so_share_dirs = dirs;
}
/* A message whose body is squeezed: its whole, with length and code. */
static uint8_t *squeezed(uint32_t code, const uint8_t *b, int n, int *len)
{
    uint8_t *work = so_alloc(DEFLATE_WORK), *out = so_alloc((size_t)DEFLATE_BOUND(n) + 8);
    size_t k = work && out ? deflate_zlib(b, (size_t)n, out + 8, (size_t)DEFLATE_BOUND(n), work) : 0;
    so_free(work);
    if (!k) {
        so_free(out);
        return NULL;
    }
    struct wr w = { out, 0, 8, false };
    wr_32(&w, (uint32_t)k + 4);
    wr_32(&w, code);
    *len = (int)k + 8;
    return out;
}
static void so_share_ready(void)                /* all have been added: make the list, tell the server */
{
    int64_t need = 64;
    for (int i = 0; i < nshares; i++)
        need += 2 * (int64_t)strlen(shares[i].name) + 60;
    so_free(so_list);
    so_list = NULL;
    so_nlist = 0;
    struct wr w = { so_alloc((size_t)need), 0, (int)need, false };
    if (w.b) {
        wr_dirs(&w, NULL);
        wr_32(&w, 0);
        wr_32(&w, 0);
        if (!w.over)
            so_list = squeezed(5, w.b, w.n, &so_nlist);
        so_free(w.b);
    }
    if (so_state == SO_ON) {
        struct wr m = msg_begin(35, false);
        wr_32(&m, (uint32_t)so_share_dirs);
        wr_32(&m, (uint32_t)nshares);
        msg_send(&srv, &m);
        srv_1b(71, nshares > 0);
    }
}
/* Do the words of a question all appear in a name? "-word": it mustn't. "*ord": the end of a word. */
static bool has_word(const char *s, const char *w, int n)
{
    for (; *s; s++) {
        int i = 0;
        while (i < n && s[i] && low((uint8_t)s[i]) == low((uint8_t)w[i]))
            i++;
        if (i == n)
            return true;
    }
    return n == 0;
}
static bool word_letter(int c) { return c >= 0x80 || (c >= '0' && c <= '9') || (low(c) >= 'a' && low(c) <= 'z'); }
static bool so_match(const char *name, const uint8_t *q, int nq)
{
    int words = 0;
    for (int i = 0; i < nq;) {
        while (i < nq && (q[i] == ' ' || q[i] == '\t'))
            i++;
        bool without = i < nq && q[i] == '-', any = false;
        while (i < nq && q[i] != ' ' && q[i] != '\t') {        /* a word may be several: AC/DC */
            int a = i;
            while (i < nq && word_letter(q[i]))
                i++;
            if (i > a) {
                any = true;
                bool has = has_word(name, (const char *)q + a, i - a);
                if (without ? has : !has)
                    return false;
            }
            if (i < nq && q[i] != ' ' && q[i] != '\t')
                i++;
        }
        words += any && !without;
    }
    for (int i = 0; i < so_nbanned; i += (int)strlen(so_banned + i) + 1)
        if (so_banned[i] && has_word(name, so_banned + i, (int)strlen(so_banned + i)))
            return false;
    return words > 0;
}
static bool so_ignored(const char *user);
static uint32_t so_answered;                    /* when, not to be made to call the whole world */
static void so_question(const char *user, uint32_t token, const uint8_t *q, int nq)
{
    int hits[50], n = 0, open = 0, waiting = 0;
    if (!nshares || nq < 2 || nq > 250 || !strcmp(user, so_me) || so_ignored(user) || !so_due(so_answered))
        return;
    for (int i = 0; i < nshares && n < 50; i++)
        if (so_match(shares[i].name, q, nq))
            hits[n++] = i;
    if (!n)
        return;
    for (int i = 0; i < SO_CONNS; i++)
        open += conns[i].state && conns[i].type == 'P';
    if (open > SO_CONNS / 2)
        return;
    int need = 200;
    for (int i = 0; i < n; i++)
        need += (int)strlen(shares[hits[i]].name) + 60;
    for (int i = 0; i < SO_GIVES; i++)
        waiting += gives[i].state != V_FREE;
    struct wr w = { so_alloc((size_t)need), 0, need, false };
    if (!w.b)
        return;
    wr_str(&w, so_me);
    wr_32(&w, token);
    wr_32(&w, (uint32_t)n);
    for (int i = 0; i < n; i++)
        wr_file(&w, hits[i], true);
    wr_8(&w, waiting < so_give_slots);
    wr_32(&w, 0);
    wr_32(&w, (uint32_t)waiting);
    wr_32(&w, 0);
    wr_32(&w, 0);
    int len;
    uint8_t *z = w.over ? NULL : squeezed(9, w.b, w.n, &len);
    so_free(w.b);
    if (z)
        conn_send(so_link(user, 'P'), z, len);
    so_free(z);
    so_answered = so_now + 6;                   /* ten a second at most */
}
static void peer_reason(struct conn *c, uint32_t code, const uint8_t *file, int n, const char *reason)
{
    struct wr w = msg_begin(code, false);
    wr_32(&w, (uint32_t)n);
    wr_raw(&w, file, n);
    wr_str(&w, reason);
    msg_send(c, &w);
}
static int share_find(const uint8_t *name, int n)
{
    for (int i = 0; i < nshares; i++)
        if (same_bytes(shares[i].name, name, n))
            return i;
    return -1;
}
/* They would like a file. NULL: it is in the queue. */
static const char *give_ask(const char *user, const uint8_t *name, int n)
{
    int i = share_find(name, n), mine = 0, k = -1;
    static uint32_t order;
    if (i < 0 || so_ignored(user))              /* the same words either way */
        return "File not shared.";
    for (int j = 0; j < SO_GIVES; j++) {
        if (!gives[j].state) {
            if (k < 0)
                k = j;
        } else if (!strcmp(gives[j].user, user)) {
            mine++;
            if (gives[j].share == i)
                return NULL;
        }
    }
    if (k < 0 || mine >= 50)
        return "Too many files";
    struct give *v = &gives[k];
    memset(v, 0, sizeof *v);
    v->store = -1;
    v->state = V_QUEUED;
    ksnprintf(v->user, SO_NAME, "%s", user);
    v->share = i;
    v->order = ++order;
    v->when = so_now;
    so_note(N_GIVE, k);
    return NULL;
}
static int give_place(const struct give *v)
{
    int n = 1;
    for (int i = 0; i < SO_GIVES; i++)
        n += gives[i].state == V_QUEUED && gives[i].order < v->order;
    return n;
}

/* ---- people ---- */
struct word { char who[SO_NAME]; char text[400]; uint32_t when; bool ours, late; };
static struct word so_words_kept[200];          /* what has been said, the oldest first */
static int so_nwords;
static char so_ignore[40][SO_NAME];
static int so_nignore;
static bool so_ignored(const char *user)
{
    for (int i = 0; i < so_nignore; i++)
        if (!strcmp(so_ignore[i], user))
            return true;
    return false;
}
static void word_keep(const char *who, const char *text, bool ours, uint32_t when)
{
    if (so_nwords == (int)(sizeof so_words_kept / sizeof so_words_kept[0]))
        memmove(so_words_kept, so_words_kept + 1, sizeof so_words_kept - sizeof so_words_kept[0]), so_nwords--;
    struct word *w = &so_words_kept[so_nwords++];
    ksnprintf(w->who, SO_NAME, "%s", who);
    so_show(w->text, sizeof w->text, text);
    w->ours = ours;
    w->when = when;
    so_note(N_WORD, so_nwords - 1);
}
static bool so_tell(const char *who, const char *text)
{
    if (so_state != SO_ON || !*text || !*who)
        return false;
    struct wr w = msg_begin(22, false);
    wr_str(&w, who);
    wr_str(&w, text);
    msg_send(&srv, &w);
    word_keep(who, text, true, 0);
    return true;
}

/* ---- friends, and what is known of people (2.0) ---- */
enum { SO_FRIENDS = 60, SO_ROOMS = 8, SO_CROWD = 1500, SO_SAID = 300, SO_LISTED = 1500, SO_ROOM = 25 };
struct person { char name[SO_NAME]; uint8_t state; int speed, files, dirs; };  /* state: 0 gone, 1 away, 2 here */
static struct person friends[SO_FRIENDS];
static int so_nfriends;
static bool so_away;
static char so_about[200];                      /* what we say of ourselves, UTF-8 */
static struct { char who[SO_NAME], text[1000]; int state, slots, queue; bool open; uint32_t when; } so_info;   /* state: 1 asked, 2 here, -1 no */
static struct person *friend_of(const char *who)
{
    for (int i = 0; i < so_nfriends; i++)
        if (!strcmp(friends[i].name, who))
            return &friends[i];
    return NULL;
}
static bool so_befriend(const char *who, bool on)
{
    struct person *f = friend_of(who);
    if (on && !f) {
        if (so_nfriends == SO_FRIENDS || !*who || !strcmp(who, so_me))
            return false;
        f = &friends[so_nfriends++];
        memset(f, 0, sizeof *f);
        ksnprintf(f->name, SO_NAME, "%s", who);
        if (so_state == SO_ON)
            srv_1s(5, who);
    } else if (!on && f) {
        memmove(f, f + 1, (size_t)(&friends[--so_nfriends] - f) * sizeof *f);
        if (so_state == SO_ON)
            srv_1s(6, who);
    }
    so_note(N_PERSON, 0);
    return true;
}
static void so_set_away(bool away)
{
    so_away = away;
    if (so_state == SO_ON)
        srv_1n(28, away ? 1 : 2);
}
static bool so_who(const char *user)            /* what do they say of themselves? */
{
    struct conn *c = so_link(user, 'P');
    struct wr w = msg_begin(15, false);
    memset(&so_info, 0, sizeof so_info);
    ksnprintf(so_info.who, SO_NAME, "%s", user);
    so_info.state = c && msg_send(c, &w) ? 1 : -1;
    so_info.when = so_now + 45 * SEC60;
    return so_info.state == 1;
}
static void got_info(struct conn *c, struct rd *r)
{
    int n;
    if (so_info.state != 1 || strcmp(so_info.who, c->user))
        return;
    const uint8_t *p = rd_bytes(r, &n);
    char t[1000];
    n = MIN(n, (int)sizeof t - 1);
    for (int i = 0; i < n; i++)
        t[i] = p[i] < 32 ? ' ' : (char)p[i];
    t[n] = 0;
    so_show(so_info.text, sizeof so_info.text, t);
    if (rd_8(r))
        rd_bytes(r, &n);                        /* a picture: not looked at */
    so_info.slots = (int)rd_most(r, 9999);
    so_info.queue = (int)rd_most(r, 99999);
    so_info.open = rd_8(r);
    so_info.state = 2;
    so_note(N_PERSON, 0);
}

/* ---- rooms (2.0) ---- */
struct saying { char who[SO_NAME]; char text[400]; uint32_t when; uint8_t kind; };     /* kind: 0 said, 1 ours, 2 came or went, 3 we are named */
struct room {
    char name[SO_ROOM];
    bool in;                                    /* the server has let us in */
    struct person *crowd;
    int people, unread, called;
    struct saying *say;                         /* the last SO_SAID: number n is at n % SO_SAID */
    uint32_t total;
};
static struct room rooms[SO_ROOMS];
static int so_nrooms;
static struct { char name[SO_ROOM]; int people; } so_listed[SO_LISTED];
static int so_nlisted;
static uint32_t (*so_clock)(void);              /* the hour, for showing */
static struct room *room_of(const char *name)
{
    for (int i = 0; i < so_nrooms; i++)
        if (!strcmp(rooms[i].name, name))
            return &rooms[i];
    return NULL;
}
static bool room_name_ok(const char *s)         /* as the server wants them */
{
    int n = (int)strlen(s);
    for (int i = 0; i < n; i++)
        if (s[i] < 32 || s[i] > 126 || (s[i] == ' ' && (!i || i == n - 1 || s[i + 1] == ' ')))
            return false;
    return n > 0 && n < SO_ROOM;
}
static void room_say(struct room *r, const char *who, const char *text, int kind)
{
    struct saying *s = &r->say[r->total++ % SO_SAID];
    ksnprintf(s->who, SO_NAME, "%s", who);
    so_show(s->text, sizeof s->text, text);
    s->kind = (uint8_t)kind;
    s->when = so_clock ? so_clock() : 0;
    if (kind == 0 || kind == 3)
        r->unread++;
    r->called += kind == 3;
    so_note(N_ROOM, (int)(r - rooms));
}
static struct room *so_enter(const char *name)
{
    struct room *r = room_of(name);
    if (!r) {
        if (so_nrooms == SO_ROOMS || !room_name_ok(name))
            return NULL;
        struct person *p = so_alloc(SO_CROWD * sizeof *p);
        struct saying *s = so_alloc(SO_SAID * sizeof *s);
        if (!p || !s) {
            so_free(p);
            so_free(s);
            return NULL;
        }
        r = &rooms[so_nrooms++];
        memset(r, 0, sizeof *r);
        ksnprintf(r->name, SO_ROOM, "%s", name);
        r->crowd = p;
        r->say = s;
    }
    if (so_state == SO_ON && !r->in) {
        struct wr w = msg_begin(14, false);
        wr_str(&w, r->name);
        wr_32(&w, 0);
        msg_send(&srv, &w);
    }
    so_note(N_ROOMS, 0);
    return r;
}
static void so_leave(int i)
{
    if (i < 0 || i >= so_nrooms)
        return;
    if (so_state == SO_ON)
        srv_1s(15, rooms[i].name);
    so_free(rooms[i].crowd);
    so_free(rooms[i].say);
    memmove(rooms + i, rooms + i + 1, (size_t)(--so_nrooms - i) * sizeof *rooms);
    memset(&rooms[so_nrooms], 0, sizeof *rooms);
    so_note(N_ROOMS, 0);
}
static bool so_room_tell(struct room *r, const char *text)
{
    if (so_state != SO_ON || !r->in || !*text)
        return false;
    struct wr w = msg_begin(13, false);
    wr_str(&w, r->name);
    wr_str(&w, text);
    return msg_send(&srv, &w);                  /* it comes back to us, and is shown then */
}
static bool names_me(const char *t)             /* our name in it, as a word */
{
    int n = (int)strlen(so_me);
    for (int i = 0; n && t[i]; i++) {
        int k = 0;
        while (k < n && low((uint8_t)t[i + k]) == low((uint8_t)so_me[k]))
            k++;
        if (k == n && (!i || !word_letter((uint8_t)t[i - 1])) && !word_letter((uint8_t)t[i + n]))
            return true;
    }
    return false;
}
static int crowd_find(const struct room *r, const char *who)
{
    for (int i = 0; i < r->people; i++)
        if (!strcmp(r->crowd[i].name, who))
            return i;
    return -1;
}
static int name_order(const char *a, const char *b)
{
    while (*a && low((uint8_t)*a) == low((uint8_t)*b))
        a++, b++;
    return low((uint8_t)*a) - low((uint8_t)*b);
}
static void crowd_sort(struct room *r)
{
    for (int gap = 1093; gap; gap /= 3)
        for (int i = gap; i < r->people; i++) {
            struct person x = r->crowd[i];
            int k = i;
            for (; k >= gap && name_order(r->crowd[k - gap].name, x.name) > 0; k -= gap)
                r->crowd[k] = r->crowd[k - gap];
            r->crowd[k] = x;
        }
}
static void rd_stats(struct rd *r, struct person *p)
{
    int speed = (int)rd_most(r, 0x7ffffff);
    rd_32(r);
    rd_32(r);
    int files = (int)rd_most(r, 0x7ffffff), dirs = (int)rd_most(r, 0x7ffffff);
    if (!r->bad && p)
        p->speed = speed, p->files = files, p->dirs = dirs;
}
static void got_room(struct rd *r)              /* we are in: who else is */
{
    char name[SO_ROOM * 2], who[SO_NAME];
    rd_name(r, name, sizeof name);
    struct room *m = room_of(name);
    if (r->bad)
        return;
    if (!m) {                                   /* one we have left meanwhile */
        srv_1s(15, name);
        return;
    }
    uint32_t n = rd_32(r);
    m->people = 0;
    for (uint32_t i = 0; i < n && !r->bad; i++) {
        rd_name(r, who, SO_NAME);
        if (!r->bad && i < SO_CROWD) {
            memset(&m->crowd[i], 0, sizeof m->crowd[i]);
            memcpy(m->crowd[i].name, who, SO_NAME);
            m->crowd[i].state = 2;
            m->people = (int)i + 1;
        }
    }
    uint32_t k = rd_32(r);
    for (uint32_t i = 0; i < k && !r->bad; i++) {
        uint32_t st = rd_32(r);
        if ((int)i < m->people && i < SO_CROWD)
            m->crowd[i].state = (uint8_t)MIN(st, 2);
    }
    k = rd_32(r);
    for (uint32_t i = 0; i < k && !r->bad; i++)
        rd_stats(r, i < SO_CROWD && (int)i < m->people ? &m->crowd[i] : NULL);
    crowd_sort(m);
    if (!m->in)
        room_say(m, "", "You are in the room.", 2);
    m->in = true;
    so_note(N_ROOMS, 0);
}
static void got_room_word(uint32_t code, struct rd *r)          /* 13 said, 16 came, 17 went */
{
    char name[SO_ROOM * 2], who[SO_NAME], t[400];
    rd_name(r, name, sizeof name);
    rd_name(r, who, SO_NAME);
    struct room *m = room_of(name);
    if (r->bad || !m || !m->in)
        return;
    if (code == 13) {
        int n;
        const uint8_t *s = rd_bytes(r, &n);
        if (r->bad || so_ignored(who))
            return;
        n = MIN(n, (int)sizeof t - 1);
        for (int i = 0; i < n; i++)
            t[i] = s[i] < 32 ? ' ' : (char)s[i];
        t[n] = 0;
        room_say(m, who, t, !strcmp(who, so_me) ? 1 : names_me(t) ? 3 : 0);
        return;
    }
    int i = crowd_find(m, who);
    if (code == 17 && i >= 0) {
        memmove(m->crowd + i, m->crowd + i + 1, (size_t)(--m->people - i) * sizeof *m->crowd);
    } else if (code == 16 && i < 0 && m->people < SO_CROWD) {
        struct person p = { .state = 0 };
        memcpy(p.name, who, SO_NAME);
        p.state = (uint8_t)rd_most(r, 2);
        rd_stats(r, &p);
        for (i = m->people++; i && name_order(m->crowd[i - 1].name, who) > 0; i--)
            m->crowd[i] = m->crowd[i - 1];
        m->crowd[i] = p;
    } else {
        return;
    }
    if (m->people < 60 && !so_ignored(who))     /* in a crowd nobody could read it */
        room_say(m, who, code == 16 ? "came in." : "left.", 2);
    so_note(N_ROOM, (int)(m - rooms));
}
static void got_rooms(struct rd *r)             /* all there are, the fullest first */
{
    uint32_t n = rd_32(r);
    static char name[SO_LISTED][SO_ROOM];
    char t[200];
    so_nlisted = 0;
    for (uint32_t i = 0; i < n && !r->bad; i++) {
        rd_name(r, t, sizeof t);
        if (i < SO_LISTED)
            ksnprintf(name[i], SO_ROOM, "%s", room_name_ok(t) ? t : "");
    }
    uint32_t k = rd_32(r);
    for (uint32_t i = 0; i < k && !r->bad; i++) {
        int people = (int)rd_most(r, 999999);
        if (r->bad || i >= n || i >= SO_LISTED || !name[i][0])
            continue;
        int at = so_nlisted++;
        for (; at && so_listed[at - 1].people < people; at--)
            so_listed[at] = so_listed[at - 1];
        memcpy(so_listed[at].name, name[i], SO_ROOM);
        so_listed[at].people = people;
    }
    so_note(N_ROOMS, 0);
}
static void person_is(const char *who, int st)  /* the server says so: in the rooms, among friends */
{
    for (int i = 0; i < so_nrooms; i++) {
        int k = crowd_find(&rooms[i], who);
        if (k >= 0 && st)
            rooms[i].crowd[k].state = (uint8_t)MIN(st, 2);
    }
    struct person *f = friend_of(who);
    if (f && f->state != MIN(st, 2)) {
        bool came = !f->state;
        f->state = (uint8_t)MIN(st, 2);
        so_note(N_PERSON, came ? (int)(f - friends) + 1 : 0);
    }
}
static void rooms_quiet(void)                   /* the line has gone */
{
    for (int i = 0; i < so_nrooms; i++)
        rooms[i].in = false, rooms[i].people = 0;
    for (int i = 0; i < so_nfriends; i++)
        friends[i].state = 0;
}

/* ---- searching ---- */
static uint32_t so_wish_every = 720 * SEC60, so_wish_when;      /* the server says how often a wish may be asked */
static int so_wish_turn;
static bool so_ask(struct hunt *h, uint32_t code)
{
    struct wr w = msg_begin(code, false);
    wr_32(&w, h->token);
    wr_str(&w, h->words);
    return msg_send(&srv, &w);
}
static void hunt_drop(int i)
{
    if (i < 0 || i >= so_hunts)
        return;
    list_clear(&hunts[i].l);
    memmove(hunts + i, hunts + i + 1, (size_t)(--so_hunts - i) * sizeof *hunts);
    memset(&hunts[so_hunts], 0, sizeof *hunts);
    if (so_at > i || so_at >= so_hunts)
        so_at = MAX(so_at - 1, 0);
}
/* A place for a search: a new one, or the oldest that isn't a wish; NULL: all are wishes. */
static struct hunt *hunt_new(const char *words, bool wish)
{
    if (so_hunts == SO_HUNTS) {
        int i = 0;
        while (i < so_hunts && hunts[i].wish)
            i++;
        if (i == so_hunts)
            return NULL;
        hunt_drop(i);
    }
    struct hunt *h = &hunts[so_hunts++];
    memset(h, 0, sizeof *h);
    ksnprintf(h->words, sizeof h->words, "%s", words);
    h->token = so_token();
    h->wish = wish;
    return h;
}
static bool so_search(const char *words)
{
    if (so_state != SO_ON || !*words)
        return false;
    struct hunt *h = NULL;
    for (int i = 0; i < so_hunts; i++)          /* asked before: its answers make way for new ones */
        if (same_text(hunts[i].words, words)) {
            h = &hunts[i];
            list_clear(&h->l);
            h->answers = h->fresh = 0;
            h->token = so_token();
        }
    if (!h && !(h = hunt_new(words, false)))
        return false;
    so_at = (int)(h - hunts);
    return so_ask(h, 26);
}
static void wishes_step(void)
{
    if (so_state != SO_ON || !so_due(so_wish_when))
        return;
    for (int k = 0; k < so_hunts; k++) {
        int i = (so_wish_turn + k) % so_hunts;
        if (hunts[i].wish) {
            so_ask(&hunts[i], 103);
            so_wish_turn = i + 1;
            break;
        }
    }
    so_wish_when = so_now + so_wish_every;
}
static bool so_browse(const char *user)
{
    struct conn *c = so_state == SO_ON ? so_link(user, 'P') : NULL;
    struct wr w = msg_begin(4, false);
    if (!c || !msg_send(c, &w))
        return false;
    list_clear(&so_shelf);
    c->asked_shelf = true;
    ksnprintf(so_shelf_of, SO_NAME, "%s", user);
    so_shelf_state = 1;
    so_shelf_when = so_now + 60 * SEC60;
    return true;
}
/* Unpack a squeezed body, whose size nobody says; never more than `most`. */
static uint8_t *unsqueezed(const uint8_t *b, int n, int most, int *len)
{
    for (int64_t cap = MAX((int64_t)n * 5, 4096);; cap *= 4) {
        cap = MIN(cap, most);
        uint8_t *out = so_alloc((size_t)cap);
        if (!out)
            return NULL;
        int64_t k = inflate_zlib(b, (size_t)n, out, (size_t)cap);
        if (k >= 0) {
            *len = (int)k;
            return out;
        }
        so_free(out);
        if (cap >= most || cap > (int64_t)n * 1100)     /* no such thing squeezes better: it is damaged */
            return NULL;
    }
}
static void got_answer(struct conn *c, const uint8_t *b, int n)
{
    int len;
    char who[SO_NAME];
    if (!so_hunts || so_ignored(c->user))
        return;
    uint8_t *u = unsqueezed(b, n, 4 << 20, &len);
    if (!u)
        return;
    struct rd r = { u, len, false };
    rd_name(&r, who, SO_NAME);
    uint32_t token = rd_32(&r), count = rd_32(&r);
    struct hunt *h = NULL;
    for (int i = 0; i < so_hunts; i++)
        if (hunts[i].token == token)
            h = &hunts[i];
    int most = h && h->wish ? SO_WISH_MOST : SO_FOUND;
    if (r.bad || !h || h->l.n >= most || strcmp(who, c->user)) {
        so_free(u);
        return;
    }
    struct list *l = &h->l;
    int first = l->n;
    uint32_t name = 0;
    for (uint32_t i = 0; i < count && i < 1000; i++) {
        struct afile f;
        if (!rd_file(&r, &f))
            break;
        if (h->wish) {                          /* it is asked again and again: what is known isn't news */
            bool known = false;
            for (int k = 0; k < first && !known; k++)
                known = l->f[k].size == f.size && same_bytes(said(l, l->f[k].name), f.name, f.n) && !strcmp(said(l, l->f[k].who), who);
            if (known)
                continue;
        }
        if (l->n >= most || !list_room(l, f.n + SO_NAME + 2, most, SO_WORDS)) {
            l->more = true;
            break;
        }
        if (l->n == first)
            name = list_say(l, NULL, 0, (const uint8_t *)who, (int)strlen(who));
        struct found *x = &l->f[l->n];
        *x = (struct found){ .who = name, .size = f.size, .kbps = f.kbps, .secs = f.secs, .rate = f.rate, .bits = (uint8_t)f.bits, .vbr = (uint8_t)f.vbr };
        x->name = list_say(l, NULL, 0, f.name, f.n);
        x->kind = (uint8_t)kind_of(said(l, x->name));
        l->n++;
    }
    int open = 0, speed = 0, queue = 0;
    if (!r.bad)
        open = rd_8(&r), speed = (int)rd_most(&r, 0x7ffffff), queue = (int)rd_most(&r, 0x7ffffff);
    for (int i = first; i < l->n; i++) {
        l->f[i].open = !r.bad && open;
        l->f[i].speed = speed;
        l->f[i].queue = queue;
    }
    if (l->n > first) {
        h->answers++;
        h->fresh += l->n - first;
        so_note(h->wish ? N_WISH : N_FOUND, (int)(h - hunts));
    }
    so_free(u);
}
static void got_dirs(struct rd *r, struct list *l)
{
    uint32_t dirs = rd_32(r);
    for (uint32_t d = 0; d < dirs && !r->bad; d++) {
        int nd;
        const uint8_t *dir = rd_bytes(r, &nd);
        uint32_t files = rd_32(r);
        for (uint32_t i = 0; i < files && !r->bad; i++) {
            struct afile f;
            if (!rd_file(r, &f))
                continue;
            if (nd > 1500 || !list_room(l, nd + f.n + 2, 60000, 16 << 20)) {
                l->more = true;
                return;
            }
            struct found *h = &l->f[l->n];
            *h = (struct found){ .size = f.size, .kbps = f.kbps, .secs = f.secs, .rate = f.rate, .bits = (uint8_t)f.bits, .vbr = (uint8_t)f.vbr };
            h->name = list_say(l, dir, nd, f.name, f.n);
            h->kind = (uint8_t)kind_of(said(l, h->name));
            l->n++;
        }
    }
}
static void got_shelf(struct conn *c, const uint8_t *b, int n)
{
    int len;
    if (!c->asked_shelf || strcmp(c->user, so_shelf_of) || so_shelf_state != 1)
        return;
    c->asked_shelf = false;
    uint8_t *u = unsqueezed(b, n, 20 << 20, &len);
    if (u) {
        struct rd r = { u, len, false };
        list_clear(&so_shelf);
        got_dirs(&r, &so_shelf);
        so_free(u);
    }
    so_shelf_state = u ? 2 : -1;
    so_note(N_SHELF, 0);
}
/* A whole folder of somebody's: asked for by name, and all that is in it fetched. */
static struct { uint32_t token; char user[SO_NAME]; char *dir; } so_wish[6];
static bool so_fetch_folder(const char *user, const char *path)
{
    int k = 0, n = dir_len(path);
    struct conn *c = n && n < 1500 ? so_link(user, 'P') : NULL;
    if (!c)
        return false;
    while (k < 5 && so_wish[k].token)
        k++;
    so_free(so_wish[k].dir);
    so_wish[k].dir = so_alloc((size_t)n + 1);
    so_wish[k].token = 0;
    if (!so_wish[k].dir)
        return false;
    memcpy(so_wish[k].dir, path, (size_t)n);
    so_wish[k].dir[n] = 0;
    so_wish[k].token = so_token();
    ksnprintf(so_wish[k].user, SO_NAME, "%s", user);
    struct wr w = msg_begin(36, false);
    wr_32(&w, so_wish[k].token);
    wr_str(&w, so_wish[k].dir);
    return msg_send(c, &w);
}
static void got_folder(struct conn *c, const uint8_t *b, int n)
{
    int len, k = 0;
    uint8_t *u = unsqueezed(b, n, 4 << 20, &len);
    if (!u)
        return;
    struct rd r = { u, len, false };
    uint32_t token = rd_32(&r);
    rd_bytes(&r, &n);
    while (k < 6 && !(so_wish[k].token && so_wish[k].token == token && !strcmp(so_wish[k].user, c->user)))
        k++;
    if (k < 6 && !r.bad) {
        struct list l = { 0 };
        int nd = (int)strlen(so_wish[k].dir), took = 0;
        got_dirs(&r, &l);
        for (int i = 0; i < l.n && took < 200; i++) {
            const char *why, *name = said(&l, l.f[i].name);
            if (l.f[i].kind != KIND_PROGRAM && same_bytes(so_wish[k].dir, (const uint8_t *)name, nd) && name[nd] == '\\')      /* in that folder, or one inside it */
                took += so_fetch(c->user, name, l.f[i].size, &why) >= 0;
        }
        list_clear(&l);
        so_wish[k].token = 0;
        so_free(so_wish[k].dir);
        so_wish[k].dir = NULL;
        if (!took)
            trouble("Nothing in that folder was still to be fetched.");
    }
    so_free(u);
}

/* ---- what other people say ---- */
static void got_offer(struct conn *c, struct rd *r)     /* "I am ready to send it": only if we asked them for it */
{
    uint32_t way = rd_32(r), token = rd_32(r);
    int n;
    const uint8_t *name = rd_bytes(r, &n);
    if (r->bad)
        return;
    struct wr w = msg_begin(41, false);
    wr_32(&w, token);
    if (way == 0) {                             /* the old way to ask us for one */
        const char *no = give_ask(c->user, name, n);
        wr_8(&w, 0);
        wr_str(&w, no ? no : "Queued");
        msg_send(c, &w);
        return;
    }
    int64_t size = (int64_t)rd_64(r);
    struct get *g = NULL;
    for (int i = 0; i < SO_GETS && !r->bad; i++)
        if ((gets[i].state >= G_WAIT && gets[i].state <= G_MOVE) && !strcmp(gets[i].user, c->user) && same_bytes(gets[i].path, name, n))
            g = &gets[i];
    int busy = 0;
    for (int i = 0; i < SO_GETS; i++)
        busy += &gets[i] != g && (gets[i].state == G_READY || gets[i].state == G_MOVE);
    const char *no = !g ? "Cancelled" : busy >= so_get_slots ? "Queued" : NULL;
    if (g && !no && g->state == G_MOVE) {        /* they have begun again */
        get_unlink(g);
        g->got = g->sure;
        get_shut(g);
    }
    if (g && !no && size != g->size) {
        if (g->sure || g->made || size <= 0 || size >= 0xffffffffll) {
            no = "Cancelled";
            get_say(g, G_FAILED, "It isn't the same file any more: remove it and look again");
        } else {
            g->size = size;
        }
    }
    wr_8(&w, !no);
    if (no) {
        wr_str(&w, no);
    } else {
        g->token = token;
        g->when = so_now + 60 * SEC60;
        get_say(g, G_READY, "");
    }
    msg_send(c, &w);
}
static void got_reply(struct conn *c, struct rd *r)     /* to our offer */
{
    uint32_t token = rd_32(r);
    bool yes = rd_8(r);
    for (int i = 0; i < SO_GIVES && !r->bad; i++) {
        struct give *v = &gives[i];
        if (v->state != V_OFFERED || v->token != token || strcmp(v->user, c->user))
            continue;
        struct conn *f = yes ? so_link(v->user, 'F') : NULL;
        if (!f) {
            give_drop(v);
            return;
        }
        f->give = i + 1;
        v->state = V_LINK;
        v->when = so_now + 60 * SEC60;
        so_note(N_GIVE, i);
    }
}
static struct get *get_of(struct conn *c, const uint8_t *name, int n)
{
    for (int i = 0; i < SO_GETS; i++)
        if (gets[i].state && gets[i].state < G_DONE && !strcmp(gets[i].user, c->user) && same_bytes(gets[i].path, name, n))
            return &gets[i];
    return NULL;
}
static void peer_says(struct conn *c, uint8_t *b, int size)
{
    struct rd r = { b, size, false };
    uint32_t code = rd_32(&r);
    int n;
    const uint8_t *name;
    if (r.bad)
        return;
    switch (code) {
    case 4:                                     /* what have you got? */
        if (so_list && !so_ignored(c->user) && !c->bye) {
            conn_send(c, so_list, so_nlist);
        } else {
            static const uint8_t none[12];
            int len;
            uint8_t *z = squeezed(5, none, 12, &len);
            if (z)
                conn_send(c, z, len);
            so_free(z);
        }
        break;
    case 5: got_shelf(c, r.p, r.n); break;
    case 9: got_answer(c, r.p, r.n); break;
    case 15: {
        int waiting = 0;
        for (int i = 0; i < SO_GIVES; i++)
            waiting += gives[i].state != V_FREE;
        struct wr w = msg_begin(16, false);
        wr_str(&w, so_about[0] ? so_about : "Flipside, on Ninefold OS.");
        wr_8(&w, 0);
        wr_32(&w, (uint32_t)so_give_slots);
        wr_32(&w, (uint32_t)waiting);
        wr_8(&w, nshares && waiting < so_give_slots);
        wr_32(&w, 0);
        msg_send(c, &w);
        break;
    }
    case 16: got_info(c, &r); break;
    case 36: {
        uint32_t token = rd_32(&r);
        char dir[600];
        rd_name(&r, dir, sizeof dir);
        if (r.bad || !nshares || so_ignored(c->user))
            break;
        struct wr w = { so_alloc(1 << 20), 0, 1 << 20, false };
        int len;
        if (!w.b)
            break;
        wr_32(&w, token);
        wr_str(&w, dir);
        wr_dirs(&w, dir);
        uint8_t *z = w.over ? NULL : squeezed(37, w.b, w.n, &len);
        if (z)
            conn_send(c, z, len);
        so_free(z);
        so_free(w.b);
        break;
    }
    case 37: got_folder(c, r.p, r.n); break;
    case 40: got_offer(c, &r); break;
    case 41: got_reply(c, &r); break;
    case 43: {
        name = rd_bytes(&r, &n);
        const char *no = r.bad ? NULL : give_ask(c->user, name, n);
        if (no && n < 4000)
            peer_reason(c, 50, name, n, no);
        break;
    }
    case 44: {
        name = rd_bytes(&r, &n);
        int place = (int)rd_most(&r, 0x7ffffff);
        struct get *g = r.bad ? NULL : get_of(c, name, n);
        if (g && g->state == G_ASKED) {
            g->place = place;
            so_note(N_GET, (int)(g - gets));
        }
        break;
    }
    case 46: case 50: {
        char why[60] = "They couldn't send it";
        name = rd_bytes(&r, &n);
        struct get *g = r.bad ? NULL : get_of(c, name, n);
        if (g && code == 50)
            rd_name(&r, why, sizeof why);
        if (!g || r.bad || (code == 46 && g->state == G_MOVE && g->got >= g->size))
            break;
        if (code == 46)
            get_later(g, 30, why);
        else if (same_text(why, "Queued"))
            break;
        else if (same_text(why, "Too many files") || same_text(why, "Too many megabytes") || same_text(why, "Pending shutdown."))
            get_later(g, 300, why);
        else {
            char s[80];
            so_show(s, sizeof s, same_text(why, "File not shared.") ? "They don't share it any more" : why);
            get_unlink(g);
            g->got = g->sure;
            get_shut(g);
            get_say(g, G_FAILED, s);
        }
        break;
    }
    case 51:
        name = rd_bytes(&r, &n);
        for (int i = 0; i < SO_GIVES && !r.bad; i++)
            if (gives[i].state == V_QUEUED && !strcmp(gives[i].user, c->user) && same_bytes(shares[gives[i].share].name, name, n)) {
                struct wr w = msg_begin(44, false);
                wr_32(&w, (uint32_t)n);
                wr_raw(&w, name, n);
                wr_32(&w, (uint32_t)give_place(&gives[i]));
                msg_send(c, &w);
            }
        break;
    }
}

/* ---- the search network: only when there is something to be found here ---- */
static int so_parent;                           /* + 1: which connection brings the questions */
static void parent_says(struct conn *c, const uint8_t *b, int size)
{
    struct rd r = { b, size, false };
    int code = rd_8(&r);
    if (code == 4)
        c->level = (int)rd_most(&r, 1000);
    else if (code == 5)
        rd_name(&r, c->root, SO_NAME);
    else if (code == 3) {
        char who[SO_NAME];
        int n;
        uint32_t id = rd_32(&r);
        rd_name(&r, who, SO_NAME);
        uint32_t token = rd_32(&r);
        const uint8_t *q = rd_bytes(&r, &n);
        if (r.bad || id != 49)
            return;
        if (!so_parent) {
            so_parent = (int)(c - conns) + 1;
            srv_1b(71, false);
            srv_1n(126, (uint32_t)c->level + 1);
            srv_1s(127, c->level && c->root[0] ? c->root : c->user);
            for (int i = 0; i < SO_CONNS; i++)
                if (conns[i].state && conns[i].type == 'D' && &conns[i] != c)
                    conn_drop(&conns[i]);
        }
        if (so_parent == c - conns + 1)
            so_question(who, token, q, n);
    }
}

/* ---- what the server says ---- */
static const char *refused(const char *why)
{
    return same_text(why, "INVALIDPASS") ? "That name belongs to somebody, and this isn't its password. (There is no way to have one sent again.)" :
           same_text(why, "INVALIDUSERNAME") ? "The server won't have that name: use up to 30 plain letters and figures." :
           same_text(why, "EMPTYPASSWORD") ? "A password is needed." :
           same_text(why, "SVRFULL") ? "The server is full just now." :
           same_text(why, "SVRPRIVATE") ? "The server isn't taking new people just now." :
           same_text(why, "INVALIDVERSION") ? "The server wants a newer program than this." : "The server said no.";
}
static void so_stop(const char *why);
static void signed_in(void)
{
    so_state = SO_ON;
    so_tries = 0;
    so_why[0] = 0;
    srv_1n(2, (uint32_t)so_mine);
    srv_1n(28, so_away ? 1 : 2);
    srv_1b(100, false);                         /* we pass no questions on */
    so_wish_when = so_now + 5 * SEC60;
    for (int i = 0; i < so_nfriends; i++)
        srv_1s(5, friends[i].name);
    for (int i = 0; i < so_nrooms; i++)
        so_enter(rooms[i].name);
    so_share_ready();
    so_pinged = so_now + 60 * SEC60;
    for (int i = 0; i < SO_GETS; i++)           /* tell us when they come and go */
        if (gets[i].state == G_WAIT || gets[i].state == G_ASKED)
            gets[i].when = so_now + (uint32_t)i * 6, gets[i].state = G_WAIT;
    so_note(N_STATE, 0);
}
static void server_says(const uint8_t *b, int size)
{
    struct rd r = { b, size, false };
    uint32_t code = rd_32(&r);
    char who[SO_NAME];
    if (so_state == SO_SIGNING && code != 1)
        return;
    switch (code) {
    case 1:
        if (so_state != SO_SIGNING)
            break;
        if (rd_8(&r)) {
            int n;
            const uint8_t *g = rd_bytes(&r, &n);
            char t[400];
            n = MIN(n, (int)sizeof t - 1);
            if (n)
                memcpy(t, g, (size_t)n);
            t[n] = 0;
            so_show(so_greet, sizeof so_greet, t);
            signed_in();
        } else {
            char why[60];
            rd_name(&r, why, sizeof why);
            so_stop(refused(why));
        }
        break;
    case 3: {
        rd_name(&r, who, SO_NAME);
        uint32_t ip = rd_32(&r), port = rd_32(&r);
        for (int i = 0; i < SO_CONNS && !r.bad; i++)
            if (conns[i].state == K_ASK && !conns[i].reply && conns[i].tcp < 0 && !conns[i].ip && !strcmp(conns[i].user, who)) {
                if (!ip) {                      /* they aren't there */
                    conn_drop(&conns[i]);
                    continue;
                }
                conns[i].ip = ip;
                conn_dial(&conns[i], ip, (int)MIN(port, 70000));
            }
        break;
    }
    case 18: {                                  /* somebody can't reach us: call them */
        char type[8];
        rd_name(&r, who, SO_NAME);
        rd_name(&r, type, sizeof type);
        uint32_t ip = rd_32(&r), port = rd_32(&r), token = rd_32(&r);
        if (r.bad || so_ignored(who) || (type[0] != 'P' && type[0] != 'F' && type[0] != 'D') || type[1] || type[0] == 'D')
            break;
        if (type[0] == 'F') {                   /* a file: only from someone who has said it is coming */
            bool ready = false;
            for (int i = 0; i < SO_GETS; i++)
                ready |= gets[i].state == G_READY && !strcmp(gets[i].user, who);
            if (!ready)
                break;
        }
        struct conn *c = conn_new(K_GREET, -1, type[0], who);
        if (!c)
            break;
        c->reply = true;
        c->token = token;
        conn_dial(c, ip, (int)MIN(port, 70000));
        if (c->tcp < 0)
            conn_drop(c);
        break;
    }
    case 7: {                                   /* somebody has come or gone */
        rd_name(&r, who, SO_NAME);
        uint32_t st = rd_32(&r);
        if (!r.bad)
            person_is(who, (int)MIN(st, 2));
        for (int i = 0; i < SO_GETS && !r.bad; i++)
            if (!strcmp(gets[i].user, who) && (gets[i].state == G_WAIT || gets[i].state == G_ASKED)) {
                if (st) {
                    if (gets[i].state == G_WAIT && gets[i].tries < 12)
                        gets[i].when = MIN(gets[i].when, so_now + 2 * SEC60);
                } else {
                    gets[i].state = G_WAIT;
                    gets[i].when = so_now + 1800 * SEC60;
                    get_say(&gets[i], G_WAIT, "They have gone; it goes on when they are back");
                }
            }
        break;
    }
    case 22: {
        uint32_t id = rd_32(&r), when = rd_32(&r);
        int n;
        char t[400];
        rd_name(&r, who, SO_NAME);
        const uint8_t *s = rd_bytes(&r, &n);
        if (r.bad)
            break;
        srv_1n(23, id);
        n = MIN(n, (int)sizeof t - 1);
        for (int i = 0; i < n; i++)
            t[i] = s[i] ? (char)s[i] : ' ';
        t[n] = 0;
        if (!so_ignored(who))
            word_keep(who, t, false, when);
        break;
    }
    case 26: {                                  /* a question for us alone */
        int n;
        rd_name(&r, who, SO_NAME);
        uint32_t token = rd_32(&r);
        const uint8_t *q = rd_bytes(&r, &n);
        if (!r.bad)
            so_question(who, token, q, n);
        break;
    }
    case 5: {                                   /* somebody we asked to be told of */
        rd_name(&r, who, SO_NAME);
        if (r.bad || !rd_8(&r))
            break;
        int st = (int)rd_most(&r, 2);
        rd_stats(&r, friend_of(who));
        if (!r.bad)
            person_is(who, st);
        break;
    }
    case 36: {
        struct person p = { .state = 0 };
        rd_name(&r, who, SO_NAME);
        rd_stats(&r, &p);
        if (r.bad)
            break;
        struct person *f = friend_of(who);
        if (f)
            f->speed = p.speed, f->files = p.files, f->dirs = p.dirs;
        for (int i = 0; i < so_nrooms; i++) {
            int k = crowd_find(&rooms[i], who);
            if (k >= 0)
                f = &rooms[i].crowd[k], f->speed = p.speed, f->files = p.files, f->dirs = p.dirs;
        }
        break;
    }
    case 13: case 16: case 17: got_room_word(code, &r); break;
    case 14: got_room(&r); break;
    case 64: got_rooms(&r); break;
    case 104: {
        uint32_t s = rd_32(&r);
        if (!r.bad)
            so_wish_every = MIN(MAX(s, 60), 7200) * SEC60;
        break;
    }
    case 41: so_stop("You have signed in somewhere else, so this has been signed out."); break;
    case 93:                                    /* a question from the top of the tree */
        if (rd_8(&r) == 3 && rd_32(&r) == 49) {
            int n;
            rd_name(&r, who, SO_NAME);
            uint32_t token = rd_32(&r);
            const uint8_t *q = rd_bytes(&r, &n);
            if (!r.bad)
                so_question(who, token, q, n);
        }
        break;
    case 102: {                                 /* those who could bring us questions */
        uint32_t n = rd_32(&r);
        int have = 0;
        for (int i = 0; i < SO_CONNS; i++)
            have += conns[i].state && conns[i].type == 'D';
        for (uint32_t i = 0; i < n && i < 10 && nshares && !so_parent && have < 3; i++) {
            rd_name(&r, who, SO_NAME);
            uint32_t ip = rd_32(&r), port = rd_32(&r);
            struct conn *c = r.bad ? NULL : conn_new(K_ASK, -1, 'D', who);
            if (!c)
                break;
            c->ip = ip;
            conn_dial(c, ip, (int)MIN(port, 70000));
            if (c->tcp < 0)
                conn_drop(c);
            else
                have++;
        }
        break;
    }
    case 130:
        if (so_parent)
            conn_drop(&conns[so_parent - 1]);
        break;
    case 160: {
        uint32_t n = rd_32(&r);
        so_free(so_banned);
        so_nbanned = 0;
        so_banned = so_alloc((size_t)r.n + 1);
        for (uint32_t i = 0; i < n && !r.bad && so_banned; i++) {
            int k;
            const uint8_t *p = rd_bytes(&r, &k);
            if (!p || !k)
                continue;
            for (int j = 0; j < k; j++)
                so_banned[so_nbanned++] = p[j] ? (char)p[j] : ' ';
            so_banned[so_nbanned++] = 0;        /* its length took four bytes: there is room */
        }
        break;
    }
    case 1001: {                                /* they can't call us either */
        uint32_t token = rd_32(&r);
        for (int i = 0; i < SO_CONNS && !r.bad; i++)
            if (conns[i].state == K_ASK && conns[i].ours && conns[i].token == token && token)
                conn_drop(&conns[i]);
        break;
    }
    }
}

/* ---- moving bytes ---- */
static int so_down_left = 1 << 30, so_up_left = 1 << 30;        /* of this second's share */
static int limit_of(const struct conn *c)       /* the longest message it may send */
{
    if (c == &srv)
        return 8 << 20;
    if (c->state == K_GREET)
        return 1000;
    if (c->type == 'D')
        return 10000;
    return c->asked_shelf ? 16 << 20 : 2 << 20;
}
static bool met(struct conn *c, const uint8_t *b, int n);
static void hear(struct conn *c, uint8_t *b, int n)
{
    if (c == &srv)
        server_says(b, n);
    else if (c->state == K_GREET) {
        if (!met(c, b, n))
            conn_drop(c);
    } else if (c->type == 'D')
        parent_says(c, b, n);
    else
        peer_says(c, b, n);
}
/* Messages: a length, then so much. Memory is taken as bytes arrive, not as they are promised. */
static bool conn_read(struct conn *c)
{
    for (int turns = 0; turns < 24; turns++) {
        if (c->nhead < 4) {
            int k = NetTCPReceive(c->tcp, c->head + c->nhead, 4 - c->nhead);
            if (k == E_AGAIN)
                return true;
            if (k <= 0)
                return false;
            c->heard = so_now;
            if ((c->nhead += k) < 4)
                continue;
            uint32_t n = le32(c->head);
            if (n > (uint32_t)limit_of(c) || !n)
                return false;
            c->need = (int)n;
            c->got = 0;
        }
        if (c->got == c->cap || !c->msg) {
            int want = MIN(c->need, MAX(c->cap * 2, 16384));
            if (want > c->cap) {
                uint8_t *m = so_held + want > SO_HELD ? NULL : so_alloc((size_t)want);
                if (!m)
                    return false;
                if (c->got)
                    memcpy(m, c->msg, (size_t)c->got);
                so_free(c->msg);
                so_held += want - c->cap;
                c->msg = m;
                c->cap = want;
            }
        }
        int k = NetTCPReceive(c->tcp, c->msg + c->got, MIN(c->need, c->cap) - c->got);
        if (k == E_AGAIN)
            return true;
        if (k <= 0)
            return false;
        c->heard = so_now;
        c->got += k;
        if (c->got < c->need)
            continue;
        uint8_t *m = c->msg;                    /* it is taken away while it is read: the connection may end meanwhile */
        int n = c->need, cap = c->cap, tcp = c->tcp;
        c->msg = NULL;
        c->cap = c->nhead = c->got = c->need = 0;
        hear(c, m, n);
        so_free(m);
        so_held -= cap;
        if (!c->state || c->tcp != tcp || (c != &srv && c->type == 'F'))
            return c->tcp == tcp || c->state == K_FREE;
    }
    return true;
}
static bool conn_write(struct conn *c)
{
    while (c->txat < c->txn) {
        int k = NetTCPSend(c->tcp, c->tx + c->txat, c->txn - c->txat);
        if (k == E_AGAIN || k == 0)
            return true;
        if (k < 0)
            return false;
        c->txat += k;
        c->heard = so_now;
    }
    c->txat = c->txn = 0;
    if (c->txcap > 65536) {
        so_free(c->tx);
        so_held -= c->txcap;
        c->tx = NULL;
        c->txcap = 0;
    }
    return true;
}
/* The first message of someone who calls: who they are, or the answer to our asking to be called. */
static bool met(struct conn *c, const uint8_t *b, int n)
{
    struct rd r = { b, n, false };
    int code = rd_8(&r);
    if (code == 0) {
        uint32_t token = rd_32(&r);
        for (int i = 0; i < SO_CONNS && !r.bad; i++) {
            struct conn *w = &conns[i];
            if (w == c || !w->ours || !w->token || w->token != token || (w->state != K_ASK && w->state != K_DIAL))
                continue;
            if (w->tcp >= 0)
                NetTCPAbort(w->tcp);
            w->tcp = c->tcp;                    /* the one that was wanted lives on, with this line */
            w->ip = c->ip;
            w->state = K_OPEN;
            w->heard = so_now;
            c->tcp = -1;
            c->give = c->get = 0;
            return false;
        }
        return false;
    }
    char type[8], who[SO_NAME];
    rd_name(&r, who, SO_NAME);
    rd_name(&r, type, sizeof type);
    if (code != 1 || r.bad || type[1] || !who[0] || !strcmp(who, so_me) || so_ignored(who) || (type[0] != 'P' && type[0] != 'F'))
        return false;
    memcpy(c->user, who, SO_NAME);
    c->type = type[0];
    c->state = K_OPEN;
    return true;
}
static bool file_in(struct conn *c)             /* a file coming to us */
{
    if (!c->get) {
        int k = NetTCPReceive(c->tcp, c->little + c->nlittle, 4 - c->nlittle);
        if (k == E_AGAIN)
            return true;
        if (k <= 0)
            return false;
        if ((c->nlittle += k) < 4)
            return true;
        uint32_t token = le32(c->little);
        for (int i = 0; i < SO_GETS && !c->get; i++)
            if (gets[i].state == G_READY && gets[i].token == token && !strcmp(gets[i].user, c->user))
                c->get = i + 1;
        if (!c->get)
            return false;
        c->nlittle = 0;
        c->heard = so_now;
    }
    struct get *g = &gets[c->get - 1];
    if (g->state == G_READY) {                  /* where to begin, once the card is ready */
        get_store(g);
        if (!c->state || g->state != G_READY || g->store < 0 || g->busy)
            return true;
        g->sure -= g->sure % SO_CHUNK;
        g->got = g->sure;
        uint8_t at[8];
        struct wr w = { at, 0, 8, false };
        wr_64(&w, (uint64_t)g->got);
        if (!conn_send(c, at, 8))
            return false;
        get_say(g, G_MOVE, "");
        return true;
    }
    get_store(g);
    if (!c->state || g->state != G_MOVE)
        return true;                            /* it is over, and the line with it */
    for (int turns = 0; turns < 8 && g->got + g->nbuf < g->size && so_down_left > 0; turns++) {
        int want = (int)MIN((int64_t)(SO_CHUNK - g->nbuf), g->size - g->got - g->nbuf);
        if (want > 0) {
            int k = NetTCPReceive(c->tcp, g->buf + g->nbuf, want);
            if (k == E_AGAIN)
                break;
            if (k <= 0)
                return false;
            c->heard = so_now;
            g->nbuf += k;
            g->second += k;
            so_down_left -= k;
        }
        if (g->nbuf == SO_CHUNK && !get_flush(g))
            break;
    }
    if (g->got + g->nbuf >= g->size && g->nbuf)
        get_flush(g);
    return true;
}
static bool file_out(struct conn *c)            /* a file of ours, going */
{
    struct give *v = &gives[c->give - 1];
    if (v->state == V_LINK && !c->level) {
        uint8_t t[4];
        struct wr w = { t, 0, 4, false };
        wr_32(&w, v->token);
        c->level = 1;
        return conn_send(c, t, 4);
    }
    if (v->state == V_LINK) {                   /* they say where to begin */
        int k = NetTCPReceive(c->tcp, c->little + c->nlittle, 8 - c->nlittle);
        if (k == E_AGAIN)
            return true;
        if (k <= 0)
            return false;
        if ((c->nlittle += k) < 8)
            return true;
        uint64_t at = le32(c->little) | (uint64_t)le32(c->little + 4) << 32;
        const struct share *s = &shares[v->share];
        if (at > s->size)
            return false;
        v->sent = (int64_t)at;
        v->buf = so_alloc(SO_CHUNK);
        v->store = NFStoreNew();
        if (!v->buf || v->store < 0 || NFStoreAddFile(v->store, s->path, s->size, true) < 0 || NFStorePrepare(v->store, false, 1))
            return false;
        v->busy = 1;
        v->state = V_MOVE;
        c->heard = so_now;
        so_note(N_GIVE, c->give - 1);
        return true;
    }
    NFStoreResult r;
    int64_t size = shares[v->share].size;
    while (v->store >= 0 && !v->nbuf && NFStoreDone(v->store, &r, v->buf, SO_CHUNK)) {
        v->busy--;
        if (r.error)
            return false;                       /* the file has gone, or changed */
        if (r.tag == 3) {
            v->nbuf = r.len;
            v->at = 0;
        }
    }
    while (v->at < v->nbuf && so_up_left > 0) {
        int k = NetTCPSend(c->tcp, v->buf + v->at, v->nbuf - v->at);
        if (k == E_AGAIN || k == 0)
            break;
        if (k < 0)
            return false;
        v->at += k;
        v->sent += k;
        v->second += k;
        so_up_left -= k;
        so_given_all += k;
        c->heard = so_now;
    }
    if (v->nbuf && v->at == v->nbuf)
        v->nbuf = v->at = 0;
    if (!v->busy && !v->nbuf && v->sent < size && !NFStoreRead(v->store, v->sent, (int)MIN((int64_t)SO_CHUNK, size - v->sent), 3))
        v->busy = 1;
    if (v->sent >= size) {                      /* it is for them to hang up */
        uint8_t b[64];
        int k = NetTCPReceive(c->tcp, b, sizeof b);
        return k > 0 || k == E_AGAIN;
    }
    return true;
}
static void gave_way(struct conn *was)
{
    if (was == &srv)
        return;
    if (was->get) {
        struct get *g = &gets[was->get - 1];
        if (g->state == G_READY || g->state == G_MOVE)
            get_later(g, 20, "The line was cut");
    }
    if (was->give && gives[was->give - 1].state)
        give_drop(&gives[was->give - 1]);
    if (was->asked_shelf && so_shelf_state == 1 && !strcmp(so_shelf_of, was->user)) {
        so_shelf_state = -1;
        so_note(N_SHELF, 0);
    }
    if (was->type == 'P' && was->state != K_OPEN && was->ours) {
        for (int i = 0; i < SO_GETS; i++)       /* what was asked of them never reached them */
            if (gets[i].state == G_ASKED && !strcmp(gets[i].user, was->user))
                get_later(&gets[i], 240, "They can't be reached just now");
        for (int i = 0; i < 6; i++)
            if (so_wish[i].token && !strcmp(so_wish[i].user, was->user)) {
                so_wish[i].token = 0;
                trouble("They can't be reached just now, so their folder couldn't be had.");
            }
    }
    if (was->type == 'D' && so_parent && !conns[so_parent - 1].state) {
        so_parent = 0;
        if (so_state == SO_ON)
            srv_1b(71, nshares > 0);
    }
}

/* ---- being on ---- */
static void srv_shut(void)
{
    rooms_quiet();
    if (srv.tcp >= 0)
        NetTCPAbort(srv.tcp);
    so_free(srv.msg);
    so_free(srv.tx);
    so_held -= srv.cap + srv.txcap;
    memset(&srv, 0, sizeof srv);
    srv.tcp = -1;
}
static void srv_lost(const char *why)
{
    srv_shut();
    int secs = MIN(30 << MIN(so_tries, 6), 1800);       /* so as not to be a nuisance */
    so_tries++;
    so_again = so_now + (uint32_t)(secs * SEC60);
    so_state = SO_WAITING;
    ksnprintf(so_why, sizeof so_why, "%s", why);
    so_note(N_STATE, 0);
}
static void so_begin(const char *name, const char *pass)
{
    if (so_state != SO_OFF)
        so_stop("");
    ksnprintf(so_me, sizeof so_me, "%s", name);
    ksnprintf(so_pass, sizeof so_pass, "%s", pass);
    so_now = TickCount();
    so_wanted = true;
    so_state = SO_WAITING;
    so_tries = 0;
    so_again = so_now;
    so_why[0] = 0;
    so_note(N_STATE, 0);
}
static void so_stop(const char *why)
{
    so_wanted = false;
    so_state = SO_OFF;
    for (int i = 0; i < SO_CONNS; i++) {
        if (conns[i].get) {
            struct get *g = &gets[conns[i].get - 1];
            conns[i].get = 0;
            g->got = g->sure;
            get_shut(g);
            get_say(g, G_WAIT, "");
        }
        conn_drop(&conns[i]);
    }
    for (int i = 0; i < SO_GIVES; i++)
        if (gives[i].state)
            give_drop(&gives[i]);
    for (int i = 0; i < SO_GETS; i++)
        if (gets[i].state == G_ASKED || gets[i].state == G_READY || gets[i].state == G_WAIT) {
            gets[i].state = G_WAIT;
            gets[i].tries = 0;
            gets[i].when = so_now;
        }
    srv_shut();
    so_parent = 0;
    if (so_shelf_state == 1)
        so_shelf_state = -1;
    ksnprintf(so_why, sizeof so_why, "%s", why);
    so_note(N_STATE, 0);
}
static void server_step(void)
{
    static uint32_t ip;
    if (so_state == SO_WAITING && so_wanted && so_due(so_again)) {
        so_state = SO_LOOKUP;
        so_lookups = 0;
        so_pinged = so_now + 20 * SEC60;
        so_note(N_STATE, 0);
    }
    if (so_state == SO_LOOKUP) {
        int e = NetParseAddress(so_host, &ip) ? 0 : NetLookup(so_host, &ip);
        if (e == E_AGAIN && !so_due(so_pinged))
            return;
        if (e || (srv.tcp = NetTCPConnect(ip, (uint16_t)so_port)) < 0) {
            srv_lost("The server couldn't be found");
            return;
        }
        srv.state = K_DIAL;
        srv.since = so_now;
        so_state = SO_CALLING;
        so_note(N_STATE, 0);
    }
    if (so_state == SO_CALLING) {
        int s = NetTCPState(srv.tcp);
        if (s == kNetEstablished) {
            char both[SO_NAME + 64], hex[33];
            uint8_t h[16];
            ksnprintf(both, sizeof both, "%s%s", so_me, so_pass);
            md5((const uint8_t *)both, (int)strlen(both), h);
            for (int i = 0; i < 16; i++)
                ksnprintf(hex + i * 2, 3, "%02x", h[i]);
            struct wr w = msg_begin(1, false);
            wr_str(&w, so_me);
            wr_str(&w, so_pass);
            wr_32(&w, SO_MAJOR);
            wr_str(&w, hex);
            wr_32(&w, SO_MINOR);
            srv.state = K_OPEN;
            srv.since = so_now;
            so_state = SO_SIGNING;
            msg_send(&srv, &w);
            memset(so_mb, 0, sizeof so_mb);     /* the password doesn't lie about */
            memset(both, 0, sizeof both);
            so_note(N_STATE, 0);
        } else if (s == kNetClosed || so_now - srv.since > 20 * SEC60) {
            srv_lost("The server doesn't answer");
        }
        return;
    }
    if (so_state != SO_SIGNING && so_state != SO_ON)
        return;
    if (!conn_read(&srv) || (srv.state && !conn_write(&srv))) {
        if (so_state == SO_SIGNING || so_state == SO_ON)
            srv_lost(so_state == SO_SIGNING ? "The server hung up without a word" : "The server hung up");
        return;
    }
    if (so_state == SO_SIGNING && so_now - srv.since > 30 * SEC60) {
        srv_lost("The server doesn't answer");
        return;
    }
    if (so_state == SO_ON && so_due(so_pinged)) {
        so_pinged = so_now + 120 * SEC60;
        struct wr w = msg_begin(32, false);
        msg_send(&srv, &w);
    }
}
static void conn_step(struct conn *c)
{
    if (c->state == K_DIAL) {
        int s = NetTCPState(c->tcp);
        if (s == kNetEstablished) {
            conn_opened(c);
        } else if (s == kNetClosed || so_now - c->since > (c->ours ? 40 : 15) * SEC60) {
            NetTCPAbort(c->tcp);
            c->tcp = -1;
            if (c->reply) {
                struct wr w = msg_begin(1001, false);
                wr_32(&w, c->token);
                wr_str(&w, c->user);
                if (so_state == SO_ON)
                    msg_send(&srv, &w);
                conn_drop(c);
            } else if (c->type == 'D') {
                conn_drop(c);
            } else {
                c->state = K_ASK;               /* they may still reach us */
            }
        }
        return;
    }
    if (c->state == K_ASK) {
        if (so_now - c->since > 40 * SEC60)
            conn_drop(c);
        return;
    }
    bool ok = true;
    if (c->state == K_GREET || c->type != 'F')
        ok = conn_read(c);
    if (ok && c->state == K_OPEN && c->type == 'F')
        ok = c->give ? file_out(c) : file_in(c);
    if (ok && c->state)
        ok = conn_write(c);
    if (c->state && ok) {
        uint32_t quiet = so_now - c->heard, most = c->state == K_GREET ? 20 : c->type == 'F' ? 90 : c->type == 'D' ? 300 : c->asked_shelf ? 60 : 45;
        ok = quiet < most * SEC60;
    }
    if (!ok)
        conn_drop(c);
}
static void gets_step(void)                     /* each second */
{
    int calling = 0;
    for (int i = 0; i < SO_CONNS; i++)
        calling += conns[i].ours && (conns[i].state == K_ASK || conns[i].state == K_DIAL);
    for (int i = 0; i < SO_GETS; i++) {
        struct get *g = &gets[i];
        if (g->state == G_READY || g->state == G_MOVE) {
            g->speed = g->state == G_MOVE ? g->speed + (g->second - g->speed) / 4 : 0;
            g->second = 0;
        }
        if (g->state == G_READY && so_due(g->when)) {
            get_later(g, 30, "They didn't send it");
        } else if (so_state == SO_ON && g->state == G_WAIT && so_due(g->when) && calling < 8) {
            struct conn *c = so_link(g->user, 'P');
            if (!c)
                continue;
            calling += c->state == K_ASK && !c->ip;
            srv_1s(5, g->user);
            struct wr w = msg_begin(43, false);
            wr_str(&w, g->path);
            if (!msg_send(c, &w))
                continue;
            g->place = 0;
            g->asked = so_now;
            g->when = so_now + 600 * SEC60;
            get_say(g, G_ASKED, "");
        } else if (so_state == SO_ON && g->state == G_ASKED && so_due(g->when)) {
            g->state = G_WAIT;                  /* ask again: they may have forgotten */
            g->when = so_now;
        } else if (so_state == SO_ON && g->state == G_ASKED && so_now - g->asked > 60 * SEC60) {
            g->asked = so_now;
            for (int k = 0; k < SO_CONNS; k++)
                if (conns[k].state == K_OPEN && conns[k].type == 'P' && !strcmp(conns[k].user, g->user)) {
                    struct wr w = msg_begin(51, false);
                    wr_str(&w, g->path);
                    msg_send(&conns[k], &w);
                    break;
                }
        }
    }
}
static void gives_step(void)
{
    int busy = 0;
    struct give *next = NULL;
    bool next_pal = false;
    for (int i = 0; i < SO_GIVES; i++) {
        struct give *v = &gives[i];
        if (!v->state)
            continue;
        if (v->state == V_MOVE) {
            v->speed += (v->second - v->speed) / 4;
            v->second = 0;
        }
        if ((v->state == V_OFFERED || v->state == V_LINK) && so_due(v->when)) {
            give_drop(v);
            continue;
        }
        busy += v->state > V_QUEUED;
        bool pal = friend_of(v->user) != NULL;
        if (v->state != V_QUEUED || (next && (next_pal != pal ? next_pal : next->order < v->order)))
            continue;                           /* friends first, then as they came */
        bool already = false;
        for (int k = 0; k < SO_GIVES; k++)
            already |= gives[k].state > V_QUEUED && !strcmp(gives[k].user, v->user);
        if (!already)
            next = v, next_pal = pal;
    }
    if (!next || busy >= so_give_slots || so_state != SO_ON)
        return;
    struct conn *c = so_link(next->user, 'P');
    if (!c)
        return;
    next->token = so_token();
    struct wr w = msg_begin(40, false);
    wr_32(&w, 1);
    wr_32(&w, next->token);
    wr_str(&w, shares[next->share].name);
    wr_64(&w, shares[next->share].size);
    if (!msg_send(c, &w))
        return;
    next->state = V_OFFERED;
    next->when = so_now + 60 * SEC60;
    so_note(N_GIVE, (int)(next - gives));
}
static int so_listener = -1;
static void so_step(void)
{
    static uint32_t second;
    int h;
    so_now = TickCount();
    if (so_now - second >= SEC60) {
        second = so_now;
        so_down_left = so_down_limit ? so_down_limit : 1 << 30;
        so_up_left = so_up_limit ? so_up_limit : 1 << 30;
        gets_step();
        gives_step();
        wishes_step();
        if (so_info.state == 1 && so_due(so_info.when)) {
            so_info.state = -1;
            so_note(N_PERSON, 0);
        }
        if (so_shelf_state == 1 && so_due(so_shelf_when)) {
            so_shelf_state = -1;
            so_note(N_SHELF, 0);
        }
    }
    server_step();
    while (so_listener >= 0 && (h = NetTCPAccept(so_listener)) >= 0) {
        uint32_t ip = 0;
        uint16_t port = 0;
        int same = 0;
        NetTCPPeer(h, &ip, &port);
        for (int i = 0; i < SO_CONNS; i++)
            same += conns[i].state && conns[i].ip == ip;
        struct conn *c = so_state != SO_ON || same >= 12 ? NULL : conn_new(K_GREET, h, 'P', "");
        if (!c)
            NetTCPAbort(h);
        else
            c->ip = ip;
    }
    for (int i = 0; i < SO_CONNS; i++)
        if (conns[i].state)
            conn_step(&conns[i]);
}
static void so_ears(bool open)                  /* whether others may call us */
{
    if (so_listener >= 0)
        NetTCPClose(so_listener);
    so_listener = open ? NetTCPListen((uint16_t)so_mine) : -1;
}
static void so_hush(const char *user)           /* hear no more of somebody */
{
    if (so_ignored(user) || so_nignore == 40)
        return;
    ksnprintf(so_ignore[so_nignore++], SO_NAME, "%s", user);
    for (int i = 0; i < SO_GIVES; i++)
        if (gives[i].state && !strcmp(gives[i].user, user))
            give_drop(&gives[i]);
    for (int i = 0; i < SO_CONNS; i++)
        if (conns[i].state && !strcmp(conns[i].user, user))
            conn_drop(&conns[i]);
}

/* ---- the list, kept from one day to the next ---- */
static int so_save(uint8_t *b, int cap)
{
    struct wr w = { b, 0, cap, false };
    int n = 0;
    wr_32(&w, 0x4e664631);
    wr_32(&w, 0);
    for (int i = 0; i < SO_GETS; i++) {
        const struct get *g = &gets[i];
        if (!g->state)
            continue;
        n++;
        wr_8(&w, g->state == G_DONE || g->state == G_FAILED || g->state == G_PAUSED ? g->state : G_WAIT);
        wr_8(&w, g->made | g->odd << 1);
        wr_str(&w, g->user);
        wr_str(&w, g->path);
        wr_str(&w, g->local);
        wr_64(&w, (uint64_t)g->size);
        wr_64(&w, (uint64_t)g->sure);
        wr_raw(&w, g->first, 64);
        wr_str(&w, g->why);
    }
    if (w.over)
        return 0;
    int end = w.n;
    w.n = 4;
    wr_32(&w, (uint32_t)n);
    return end;
}
static void so_load(const uint8_t *b, int size)
{
    struct rd r = { b, size, false };
    if (rd_32(&r) != 0x4e664631)
        return;
    uint32_t n = rd_32(&r);
    int nf = (int)strlen(so_folder);
    for (uint32_t i = 0; i < n && i < SO_GETS; i++) {
        struct get *g = &gets[i];
        char path[2000], local[400];
        int state = rd_8(&r), flags = rd_8(&r);
        memset(g, 0, sizeof *g);
        g->store = -1;
        rd_name(&r, g->user, SO_NAME);
        int k;
        const uint8_t *p = rd_bytes(&r, &k);    /* as it came: it must be asked for with the same bytes */
        if (!p || k >= (int)sizeof path)
            break;
        memcpy(path, p, (size_t)k);
        path[k] = 0;
        rd_name(&r, local, sizeof local);
        g->size = (int64_t)rd_64(&r);
        g->sure = (int64_t)rd_64(&r);
        const uint8_t *first = rd_take(&r, 64);
        rd_name(&r, g->why, sizeof g->why);
        bool up = false;
        for (k = 0; local[k]; k++)
            up |= local[k] == '/' && (local[k + 1] == '.' || local[k + 1] == '/');
        for (k = 0; k < nf && local[k] == so_folder[k]; k++)
            ;
        if (r.bad || k < nf || local[nf] != '/' || up || (state != G_WAIT && state != G_DONE && state != G_FAILED && state != G_PAUSED) || g->size <= 0 || g->size > 0xffffffffll ||
            g->sure < 0 || g->sure > g->size) {
            memset(g, 0, sizeof *g);
            break;
        }
        memcpy(g->first, first, 64);
        g->path = so_copy(path);
        g->local = so_copy(local);
        if (!g->path || !g->local) {
            so_free(g->path);
            so_free(g->local);
            memset(g, 0, sizeof *g);
            break;
        }
        g->got = g->tried_at = g->sure;
        g->made = flags & 1;
        g->odd = flags >> 1 & 1;
        g->kind = kind_of(path);
        g->state = state;
        if (g->state != G_DONE && g->made && !so_exists(local))
            g->made = false, g->got = g->sure = 0;      /* somebody has thrown it away */
    }
}
static void so_end(void)
{
    so_stop("");
    so_ears(false);
    so_share_none();
    for (int i = 0; i < SO_GETS; i++)
        if (gets[i].state) {
            get_shut(&gets[i]);
            so_free(gets[i].path);
            so_free(gets[i].local);
            gets[i].state = G_FREE;
        }
    for (int i = 0; i < 6; i++) {
        so_free(so_wish[i].dir);
        so_wish[i].dir = NULL;
        so_wish[i].token = 0;
    }
    so_free(so_banned);
    so_banned = NULL;
    so_nbanned = 0;
    while (so_hunts)
        hunt_drop(0);
    while (so_nrooms)
        so_leave(0);
    so_nfriends = so_nlisted = 0;
    list_clear(&so_shelf);
    memset(so_pass, 0, sizeof so_pass);
}
