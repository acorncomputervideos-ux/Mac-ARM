#pragma once
/*
 * Magpie's engine: torrents fetched from many people at once and shared
 * with them (BitTorrent: BEP 3, 5, 6881; magnet links, BEP 9, 10; peers
 * telling of peers, BEP 11; docs/MAGPIE.md). Original code, from the
 * published descriptions. tt_step does a little of everything and returns
 * at once; nobody outside is trusted. The same code runs in tests/host/
 * test_torrent.c.
 *
 * The program gives: tt_alloc, tt_free, tt_random, tt_note (something
 * worth saving or showing happened), and the Net... and NFStore... calls.
 */
#include "meta.h"

enum { TT_MOST = 8, TT_CONNS = 28, TT_CANDS = 300, TT_WORKS = 64, TT_RX = 33000, TT_TX = 40000, TT_PIPE = 32, TT_WANTED = 64, TT_READS = 24,
       TT_BUDGET = 24 << 20, SEC = 60 };
enum { T_NONE, T_META, T_PREP, T_CHECK, T_RUN, T_PAUSED, T_ERROR };
enum { N_SAVE = 1, N_INFO, N_DONE };    /* tt_note: its state changed; its info has come; all of it is here */

struct tracker { char url[TT_URL]; uint32_t next; int fails, seeds, peers; bool begun, told_done, busy; char say[80]; };
struct cand { uint32_t ip, next; uint16_t port; uint8_t fails; bool busy; };
struct torrent {
    int state;
    uint8_t hash[20];
    struct meta m;
    char base[TT_NAME + 8];             /* its file or folder in tt_folder: the name, or with a number */
    uint8_t *info;
    int ninfo;
    uint8_t *have, *want, *whole, *check;       /* bits: here; needed; all its files are wanted, so it can be shared; to be looked at */
    uint16_t *avail;                    /* how many of the peers have each */
    int nhave, nwant, nwhole;           /* nwant: wanted and not here yet */
    int64_t left, up, down, wasted;
    int store, checking, checkat, checked;
    bool prepared, was_done, announce_end;
    uint32_t leaving;                   /* removed: it goes when the trackers know, or at this time */
    int asks;                           /* of the store, to make its files: only the last one matters */
    const char *why;                    /* T_ERROR */
    struct tracker *tr;
    int ntr;
    struct cand *cand;
    int ncand;
    uint32_t dht_next, added;
    int rdown, rup, cdown, cup;         /* bytes a second, smoothed; and in this one */
    /* the info of a magnet link, on its way */
    uint8_t *mget;
    int mlen, mparts, mgot;
    uint32_t mfrom;                     /* who gave parts of it */
    uint8_t mstate[TT_INFO_MAX / TT_BLOCK + 1];
};
struct conn {
    int state;                          /* 0: free; C_... */
    int tcp, t;
    uint32_t gen, since, heard, spoke, ip, tick;
    uint16_t port, listens;             /* listens: the port it takes connections on, if known */
    int cand;                           /* 1 + its place in the candidates; 0: it came to us */
    char id[21], client[32];
    bool choking, choked, interested, interesting, ext, bits_sent, seed, optimistic;
    int npieces;                        /* how many it has */
    uint8_t bits[TT_PIECES / 8];
    uint8_t rx[TT_RX];
    int rxn;
    uint8_t tx[TT_TX];
    int txn, reserved;
    struct { uint8_t w; uint16_t block; uint32_t when; } pipe[TT_PIPE];
    int npipe;
    struct { int32_t piece, begin, len; } asked[TT_WANTED];
    int nasked;
    int msize, mfails;                  /* how large it says the info is */
    int xmeta, xpex, mpart;             /* its numbers for the extensions; which part of the info it was asked for, or -1 */
    uint32_t mwhen, pexed;
    uint32_t told[50];
    int ntold;
    int rdown, rup, cdown, cup;
    int64_t down, up, junk;             /* junk: what nobody asked it for */
};
enum { C_FREE, C_CONNECT, C_GREET, C_OPEN };
enum { W_FREE, W_FETCH, W_FULL, W_WRITING };
struct work { int state, t, piece, len, nblocks, got; uint8_t *buf, *st; uint32_t from, touched; bool mixed, stale; };   /* st: a block: 255 here, or how many were asked */

static struct torrent tts[TT_MOST];
static struct conn conns[TT_CONNS];
static struct work works[TT_WORKS];
static struct { bool used; int c, t; uint32_t gen; int piece, begin, len; } reads[TT_READS];
static struct { uint32_t ip; int bad; } blame[64];
static char tt_folder[200] = "/boot/Downloads";
static uint8_t tt_id[21];
static int tt_listener = -1, tt_udp = -1, tt_port, tt_budget;
static int tt_limit_down, tt_limit_up, tt_bucket_down, tt_bucket_up;    /* bytes a second; 0: no limit */
static int tt_ratio = 200;              /* stop sharing at this many per cent of the size; 0: never */
static bool tt_use_dht = true, tt_local;        /* tt_local: this machine's own addresses will do (the tests) */
static uint32_t tt_now, tt_ip;
static uint32_t tt_random(void);
static void tt_note(int t, int what);
static void tt_rest(void);              /* a moment for others, while tt_end waits */
static void dht_heard(uint32_t ip, uint16_t port);
static void ask_forget(int t);

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32(uint8_t *p, uint32_t x) { p[0] = (uint8_t)(x >> 24); p[1] = (uint8_t)(x >> 16); p[2] = (uint8_t)(x >> 8); p[3] = (uint8_t)x; }
static bool bit(const uint8_t *b, int i) { return b[i >> 3] >> (7 - (i & 7)) & 1; }
static void bit_on(uint8_t *b, int i) { b[i >> 3] |= (uint8_t)(0x80 >> (i & 7)); }
static void bit_off(uint8_t *b, int i) { b[i >> 3] &= (uint8_t)~(0x80 >> (i & 7)); }
static bool due(uint32_t t) { return (int32_t)(tt_now - t) >= 0; }
static int piece_len(const struct torrent *t, int p) { return p == t->m.npieces - 1 ? (int)(t->m.size - (int64_t)p * t->m.piece) : t->m.piece; }
static bool tt_done(const struct torrent *t) { return t->m.files && !t->nwant; }
static int64_t tt_wanted(const struct torrent *t)
{
    int64_t n = 0;
    for (int i = 0; i < t->m.nfiles; i++)
        n += t->m.files[i].want ? t->m.files[i].size : 0;
    return n;
}

/* Text being made, in bencoding mostly. */
struct out { uint8_t *p; int n, cap; bool over; };
static void o_raw(struct out *o, const void *s, int n)
{
    if (n < 0 || o->n + n > o->cap) {
        o->over = true;
        return;
    }
    memcpy(o->p + o->n, s, (size_t)n);
    o->n += n;
}
static void o_s(struct out *o, const char *s) { o_raw(o, s, (int)strlen(s)); }
static void o_num(struct out *o, int64_t v)
{
    char b[24];
    ksnprintf(b, sizeof b, "%lld", (long long)v);
    o_s(o, b);
}
static void o_int(struct out *o, int64_t v) { o_s(o, "i"); o_num(o, v); o_s(o, "e"); }
static void o_bytes(struct out *o, const void *s, int n) { o_num(o, n); o_s(o, ":"); o_raw(o, s, n); }
static void o_str(struct out *o, const char *s) { o_bytes(o, s, (int)strlen(s)); }

/* ---- people who may have it ---- */
static bool ip_ok(uint32_t ip, uint16_t port)
{
    if (!port || (ip == tt_ip && port == tt_port))
        return false;
    if (tt_local)
        return ip != 0;
    return ip >> 24 && ip >> 24 != 127 && ip >> 28 < 14 && ip >> 16 != 0xa9fe && (ip & 255) != 255;
}
static int blamed(uint32_t ip)
{
    for (int i = 0; i < 64; i++)
        if (blame[i].bad && blame[i].ip == ip)
            return blame[i].bad;
    return 0;
}
static void blame_add(uint32_t ip, int by)
{
    int at = -1;
    for (int i = 0; i < 64; i++)
        if (blame[i].bad && blame[i].ip == ip)
            at = i;
    if (at < 0 && by < 0)
        return;
    if (at < 0) {
        at = (int)(tt_random() % 64);
        for (int i = 0; i < 64; i++)
            if (!blame[i].bad)
                at = i;
        blame[at].ip = ip;
        blame[at].bad = 0;
    }
    blame[at].bad = MAX(blame[at].bad + by, 0);
}
static void peer_found(struct torrent *t, uint32_t ip, uint16_t port)
{
    if (!ip_ok(ip, port) || !t->cand)
        return;
    int at = -1;
    for (int i = 0; i < t->ncand; i++)
        if (t->cand[i].ip == ip && t->cand[i].port == port)
            return;
    if (t->ncand < TT_CANDS) {
        at = t->ncand++;
    } else {
        for (int i = 0; i < TT_CANDS; i++)
            if (!t->cand[i].busy && t->cand[i].fails && (at < 0 || t->cand[i].fails > t->cand[at].fails))
                at = i;
        if (at < 0)
            return;
    }
    t->cand[at] = (struct cand){ ip, tt_now, port, 0, false };
}
static void peers_found(struct torrent *t, const uint8_t *s, int n)     /* six bytes each */
{
    for (; n >= 6; s += 6, n -= 6)
        peer_found(t, get32(s), (uint16_t)(s[4] << 8 | s[5]));
}

/* ---- pieces on their way ---- */
static void unask(struct conn *c, int i)        /* the i-th thing it was asked for is no longer expected */
{
    struct work *w = &works[c->pipe[i].w];
    uint8_t *st = &w->st[c->pipe[i].block];
    if (*st && *st != 255)
        (*st)--;
    c->pipe[i] = c->pipe[--c->npipe];
}
static void work_free(struct work *w)
{
    int k = (int)(w - works);
    if (w->state == W_FETCH)
        for (int c = 0; c < TT_CONNS; c++)
            for (int i = conns[c].state ? conns[c].npipe - 1 : -1; i >= 0; i--)
                if (conns[c].pipe[i].w == k)
                    unask(&conns[c], i);
    if (w->buf) {
        tt_budget -= w->len;
        tt_free(w->buf);
    }
    memset(w, 0, sizeof *w);
}

/* ---- connections ---- */
static void hang_up(struct conn *c)
{
    struct torrent *t = &tts[MAX(c->t, 0)];
    int me = (int)(c - conns);
    if (c->state == C_FREE)
        return;
    if (c->t < 0) {                     /* it never said what it came for */
        NetTCPAbort(c->tcp);
        c->state = C_FREE;
        c->gen++;
        return;
    }
    while (c->npipe)
        unask(c, c->npipe - 1);
    if (c->mpart >= 0 && t->mget && t->mstate[c->mpart] == 1)
        t->mstate[c->mpart] = 0;
    if (c->state == C_OPEN && t->avail && t->m.npieces)
        for (int i = 0; i < t->m.npieces; i++)
            t->avail[i] = (uint16_t)(t->avail[i] - (bit(c->bits, i) && t->avail[i]));
    for (int i = 0; i < TT_WORKS; i++)
        if (works[i].state && works[i].from >> me & 1) {
            works[i].from &= ~(1u << me);
            works[i].mixed = true;
        }
    if (c->cand && t->cand) {
        struct cand *k = &t->cand[c->cand - 1];
        k->busy = false;
        k->fails = (uint8_t)(c->state == C_OPEN ? 0 : MIN(k->fails + 1, 10));
        k->next = tt_now + (uint32_t)(c->state == C_OPEN ? 120 * SEC : (60 * SEC) << MIN((int)k->fails, 6));
    }
    NetTCPAbort(c->tcp);
    uint32_t gen = c->gen + 1;
    c->state = C_FREE;
    c->gen = gen;
}
static struct conn *conn_new(int tcp, int t, uint32_t ip, uint16_t port)
{
    for (int i = 0; i < TT_CONNS; i++) {
        struct conn *c = &conns[i];
        if (c->state)
            continue;
        uint32_t gen = c->gen;
        memset(c, 0, sizeof *c);
        c->gen = gen;
        c->tcp = tcp;
        c->t = t;
        c->ip = ip;
        c->port = port;
        c->since = c->heard = c->spoke = tt_now;
        c->choking = c->choked = true;
        c->mpart = -1;
        return c;
    }
    return NULL;
}
static void send_raw(struct conn *c, const void *p, int n)
{
    if (c->state && c->txn + n > TT_TX) {
        hang_up(c);                        /* it takes nothing in */
        return;
    }
    memcpy(c->tx + c->txn, p, (size_t)n);
    c->txn += n;
}
static void send_msg(struct conn *c, int id, const uint32_t *arg, int nargs)
{
    uint8_t b[20];
    put32(b, (uint32_t)(1 + 4 * nargs));
    b[4] = (uint8_t)id;
    for (int i = 0; i < nargs; i++)
        put32(b + 5 + 4 * i, arg[i]);
    send_raw(c, b, 5 + 4 * nargs);
}
static void send_block(struct conn *c, int id, const uint8_t *head, int nh, const uint8_t *data, int n)
{
    uint8_t b[5];
    if (c->txn + 5 + nh + n > TT_TX) {
        hang_up(c);
        return;
    }
    put32(b, (uint32_t)(1 + nh + n));
    b[4] = (uint8_t)id;
    send_raw(c, b, 5);
    send_raw(c, head, nh);
    send_raw(c, data, n);
}
static void greet(struct conn *c)
{
    uint8_t b[68] = "\023BitTorrent protocol";
    b[20 + 5] = 0x10;
    b[20 + 7] = tt_use_dht ? 1 : 0;
    memcpy(b + 28, tts[c->t].hash, 20);
    memcpy(b + 48, tt_id, 20);
    send_raw(c, b, 68);
}
static void send_ext(struct conn *c, int id, const uint8_t *p, int n)
{
    uint8_t k = (uint8_t)id;
    send_block(c, 20, &k, 1, p, n);
}
static void send_bits(struct conn *c)
{
    static uint8_t b[TT_PIECES / 8];
    struct torrent *t = &tts[c->t];
    int n = (t->m.npieces + 7) / 8, any = 0;
    for (int i = 0; i < n; i++)
        any |= b[i] = t->have[i] & t->whole[i];
    c->bits_sent = true;
    if (any)
        send_block(c, 5, b, n, b, 0);
}
static void begin(struct conn *c)               /* it has greeted us */
{
    struct torrent *t = &tts[c->t];
    uint8_t b[200];
    struct out o = { b, 0, sizeof b, false };
    c->state = C_OPEN;
    c->since = tt_now;
    if (c->ext) {
        o_s(&o, "d1:md11:ut_metadatai2e");
        if (!t->m.priv)
            o_s(&o, "6:ut_pexi1e");
        o_s(&o, "e");
        if (t->info) {
            o_s(&o, "13:metadata_size");
            o_int(&o, t->ninfo);
        }
        o_s(&o, "1:p");
        o_int(&o, tt_port);
        o_s(&o, "4:reqqi64e1:v");
        o_str(&o, "Magpie 1.0");
        o_s(&o, "e");
    }
    if (t->state == T_RUN)
        send_bits(c);                           /* it must come before anything else */
    if (c->state && c->ext)
        send_ext(c, 0, b, o.n);
}
static void set_interest(struct conn *c)
{
    struct torrent *t = &tts[c->t];
    bool want = false;
    if (t->state == T_RUN && t->nwant)
        for (int i = 0, n = (t->m.npieces + 7) / 8; i < n && !want; i++)
            want = c->bits[i] & t->want[i] & ~t->have[i];
    if (want != c->interesting)
        send_msg(c, want ? 2 : 3, NULL, 0);
    c->interesting = want;
}
static void count_bits(struct conn *c, bool add)        /* what it has, once we know how many there are */
{
    struct torrent *t = &tts[c->t];
    c->npieces = 0;
    for (int i = 0; i < t->m.npieces; i++)
        if (bit(c->bits, i)) {
            c->npieces++;
            t->avail[i] = (uint16_t)(t->avail[i] + add);
        }
    c->seed = c->npieces == t->m.npieces;
}

/* ---- a torrent's own states ---- */
static void tt_fail(struct torrent *t, const char *why)
{
    int i = (int)(t - tts);
    for (int c = 0; c < TT_CONNS; c++)
        if (conns[c].state && conns[c].t == i)
            hang_up(&conns[c]);
    for (int w = 0; w < TT_WORKS; w++)
        if (works[w].state && works[w].state != W_WRITING && works[w].t == i)
            work_free(&works[w]);
    t->state = T_ERROR;
    t->why = why;
    tt_note(i, N_SAVE);
}
static int file_at(const struct meta *m, int64_t at)
{
    int lo = 0, hi = m->nfiles;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (m->files[mid].at <= at)
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}
static void count_all(struct torrent *t)        /* everything that follows from `have` and the files wanted */
{
    int n = (t->m.npieces + 7) / 8;
    memset(t->want, 0, (size_t)n);
    memset(t->whole, 0xff, (size_t)n);
    t->nhave = t->nwant = t->nwhole = 0;
    t->left = 0;
    for (int i = 0; i < t->m.nfiles; i++) {
        struct tfile *f = &t->m.files[i];
        f->got = 0;
        if (!f->size || !f->path)
            continue;
        int a = (int)(f->at / t->m.piece), b = (int)((f->at + f->size - 1) / t->m.piece);
        for (int p = a; p <= b; p++) {
            if (f->want)
                bit_on(t->want, p);
            else
                bit_off(t->whole, p);
            int64_t s = MAX(f->at, (int64_t)p * t->m.piece), e = MIN(f->at + f->size, (int64_t)(p + 1) * t->m.piece);
            f->got += bit(t->have, p) && f->want ? e - s : 0;
        }
    }
    for (int p = 0; p < t->m.npieces; p++) {
        bool h = bit(t->have, p);
        t->nhave += h;
        t->nwhole += h && bit(t->whole, p);
        if (!h && bit(t->want, p)) {
            t->nwant++;
            t->left += piece_len(t, p);
        }
    }
}
static void set_have(struct torrent *t, int p)
{
    if (bit(t->have, p))
        return;
    bit_on(t->have, p);
    t->nhave++;
    t->nwhole += bit(t->whole, p);
    if (bit(t->want, p)) {
        t->nwant--;
        t->left -= piece_len(t, p);
    }
    int64_t s = (int64_t)p * t->m.piece, e = s + piece_len(t, p);
    for (int i = file_at(&t->m, s); i < t->m.nfiles && t->m.files[i].at < e; i++) {
        struct tfile *f = &t->m.files[i];
        int64_t a = MAX(s, f->at), b = MIN(e, f->at + f->size);
        f->got += b > a && f->want ? b - a : 0;
    }
}
static void make_files(struct torrent *t)          /* its files are made, or found */
{
    int64_t need = 0, room = NFStoreRoom(tt_folder);
    for (int i = 0; i < t->m.nfiles; i++)
        need += t->m.files[i].want && !t->m.files[i].made ? t->m.files[i].size : 0;
    if (need && room >= 0 && need + (16 << 20) > room) {
        tt_fail(t, "There isn't enough room on the card for it. Choose fewer files, or make room, and resume.");
        return;
    }
    if (t->store < 0) {
        t->store = NFStoreNew();
        char path[700];
        for (int i = 0; i < t->m.nfiles && t->store >= 0; i++) {
            const struct tfile *f = &t->m.files[i];
            if (t->m.one)
                ksnprintf(path, sizeof path, "%s/%s", tt_folder, t->base);
            else if (f->path)
                ksnprintf(path, sizeof path, "%s/%s/%s", tt_folder, t->base, f->path);
            if (NFStoreAddFile(t->store, f->path ? path : NULL, f->size, f->want) < 0) {
                NFStoreClose(t->store);
                t->store = -1;
            }
        }
        if (t->store < 0) {
            tt_fail(t, "There isn't enough memory for it.");
            return;
        }
    }
    for (int i = 0; i < t->m.nfiles; i++)
        if (t->m.files[i].path)
            NFStoreWantFile(t->store, i, t->m.files[i].want);
    bool make = false;
    for (int i = 0; i < t->m.nfiles; i++)
        make |= t->m.files[i].want && !t->m.files[i].made;
    t->state = T_PREP;
    t->asks = (t->asks + 1) & 0xffff;
    t->prepared = NFStorePrepare(t->store, make, make | t->asks << 1) == 0;    /* if not, it is tried again */
}
static void start_run(struct torrent *t)
{
    t->state = T_RUN;
    t->was_done = tt_done(t);
    for (int c = 0; c < TT_CONNS; c++) {
        struct conn *k = &conns[c];
        if (!k->state || &tts[k->t] != t)
            continue;
        if (!k->bits_sent && t->nwhole) {
            hang_up(k);                            /* too late to say what we have: it is met again */
            continue;
        }
        if (k->state == C_OPEN) {
            k->bits_sent = true;
            set_interest(k);
        }
    }
    tt_note((int)(t - tts), N_SAVE);
}
static const char *set_info(struct torrent *t, uint8_t *info, int n)    /* it is the torrent's from now on */
{
    const char *why = meta_read(&t->m, info, n);
    size_t b = why ? 0 : (size_t)(t->m.npieces + 7) / 8;
    uint8_t *bits = why ? NULL : tt_alloc(b * 4);
    if (!why) {
        t->avail = tt_alloc(sizeof *t->avail * (size_t)t->m.npieces);
        if (!bits || !t->avail)
            why = "There isn't enough memory for it.";
    }
    if (why) {
        meta_free(&t->m);
        tt_free(bits);
        tt_free(t->avail);
        t->avail = NULL;
        memset(&t->m, 0, sizeof t->m);
        return why;
    }
    memset(bits, 0, b * 4);
    memset(t->avail, 0, sizeof *t->avail * (size_t)t->m.npieces);
    t->have = bits;
    t->want = bits + b;
    t->whole = bits + 2 * b;
    t->check = bits + 3 * b;
    t->info = info;
    t->ninfo = n;
    if (!t->base[0] || !t->m.one || strcmp(t->base, t->m.name))
        ksnprintf(t->base, sizeof t->base, "%s", t->m.name);
    count_all(t);
    return NULL;
}
static void tt_clear(struct torrent *t)
{
    int me = (int)(t - tts);
    ask_forget(me);
    for (int c = 0; c < TT_CONNS; c++)
        if (conns[c].state && conns[c].t == me)
            hang_up(&conns[c]);
    for (int w = 0; w < TT_WORKS; w++)
        if (works[w].state && works[w].t == me)
            work_free(&works[w]);
    for (int i = 0; i < TT_READS; i++)
        if (reads[i].used && reads[i].t == me)
            reads[i].used = false;
    if (t->store >= 0)
        NFStoreClose(t->store);
    meta_free(&t->m);
    tt_free(t->info);
    tt_free(t->have);
    tt_free(t->avail);
    tt_free(t->tr);
    tt_free(t->cand);
    tt_free(t->mget);
    memset(t, 0, sizeof *t);
}
static struct torrent *tt_new(const uint8_t *hash, const char **why)
{
    struct torrent *t = NULL;
    for (int i = TT_MOST - 1; i >= 0; i--) {
        if (tts[i].leaving && !memcmp(tts[i].hash, hash, 20))
            tt_clear(&tts[i]);
        if (tts[i].state && !memcmp(tts[i].hash, hash, 20)) {
            *why = "That torrent is in the list already.";
            return NULL;
        }
        if (!tts[i].state)
            t = &tts[i];
    }
    if (!t) {
        *why = "Magpie looks after eight torrents at a time. Remove one first (what it fetched can stay).";
        return NULL;
    }
    memset(t, 0, sizeof *t);
    t->store = -1;
    t->tr = tt_alloc(sizeof *t->tr * TT_TRACKERS);
    t->cand = tt_alloc(sizeof *t->cand * TT_CANDS);
    if (!t->tr || !t->cand) {
        tt_free(t->tr);
        tt_free(t->cand);
        memset(t, 0, sizeof *t);
        *why = "There isn't enough memory for it.";
        return NULL;
    }
    memset(t->tr, 0, sizeof *t->tr * TT_TRACKERS);
    memcpy(t->hash, hash, 20);
    t->added = t->dht_next = tt_now;
    return t;
}
static void add_tracker(struct torrent *t, const uint8_t *s, int n)
{
    if (n < 8 || n >= TT_URL || t->ntr >= TT_TRACKERS)
        return;
    char u[TT_URL];
    memcpy(u, s, (size_t)n);
    u[n] = 0;
    for (int i = 0; i < n; i++)
        if (u[i] <= ' ' || u[i] == 127)
            return;
    if (!same_start(u, "http://") && !same_start(u, "https://") && !same_start(u, "udp://"))
        return;
    for (int i = 0; i < t->ntr; i++)
        if (!strcmp(t->tr[i].url, u))
            return;
    struct tracker *k = &t->tr[t->ntr++];
    memcpy(k->url, u, (size_t)n + 1);
    k->next = tt_now;
    k->seeds = k->peers = -1;
}

/* A .torrent file: the torrent's number, or -1 and why. */
static int tt_add_file(const uint8_t *b, int n, const char **why)
{
    struct be d = be_whole(b, n), info = be_get(d, "info"), tier = { NULL, NULL };
    const uint8_t *s;
    int k;
    uint8_t hash[20];
    if (!be_is(info, 'd') || info.e - info.p > TT_INFO_MAX) {
        *why = "That isn't a torrent, or it is damaged.";
        return -1;
    }
    NFSHA1(info.p, (int32_t)(info.e - info.p), hash);
    struct torrent *t = tt_new(hash, why);
    if (!t)
        return -1;
    int ni = (int)(info.e - info.p);
    uint8_t *copy = tt_alloc((size_t)ni);
    *why = "There isn't enough memory for it.";
    if (copy)
        memcpy(copy, info.p, (size_t)ni);
    if (!copy || (*why = set_info(t, copy, ni))) {
        tt_free(copy);
        tt_clear(t);
        return -1;
    }
    if (be_get_text(d, "announce", &s, &k))
        add_tracker(t, s, k);
    while (be_next(be_get(d, "announce-list"), &tier)) {
        struct be u = { NULL, NULL };
        while (be_next(tier, &u))
            if (be_text(u, &s, &k))
                add_tracker(t, s, k);
    }
    make_files(t);
    tt_note((int)(t - tts), N_INFO);
    return (int)(t - tts);
}
static int tt_add_magnet(const char *text, const char **why)
{
    static struct link l;
    if ((*why = magnet_read(&l, text)))
        return -1;
    struct torrent *t = tt_new(l.hash, why);
    if (!t)
        return -1;
    ksnprintf(t->base, sizeof t->base, "%s", l.name[0] ? l.name : "A torrent");
    for (int i = 0; i < l.ntr; i++)
        add_tracker(t, (const uint8_t *)l.tr[i], (int)strlen(l.tr[i]));
    for (int i = 0; i < l.npeer; i++) {
        char *c = l.peer[i];
        uint32_t ip;
        int port = 0;
        while (*c && *c != ':')
            c++;
        if (*c == ':') {
            *c++ = 0;
            while (*c >= '0' && *c <= '9' && port < 65536)
                port = port * 10 + *c++ - '0';
            if (NetParseAddress(l.peer[i], &ip) && port < 65536)
                peer_found(t, ip, (uint16_t)port);
        }
    }
    t->state = T_META;
    tt_note((int)(t - tts), N_SAVE);
    return (int)(t - tts);
}
static void tt_want(int i, int file, bool on)
{
    struct torrent *t = &tts[i];
    if (!t->m.files || file < 0 || file >= t->m.nfiles || !t->m.files[file].path || t->m.files[file].want == on)
        return;
    struct tfile *f = &t->m.files[file];
    f->want = on;
    if (on && f->size)                          /* what came of it before was thrown away; what is on the card is looked at */
        for (int p = (int)(f->at / t->m.piece); p <= (int)((f->at + f->size - 1) / t->m.piece); p++) {
            bit_off(t->have, p);
            if (f->made)
                bit_on(t->check, p);
        }
    count_all(t);
    for (int w = 0; w < TT_WORKS; w++)
        if (works[w].state == W_WRITING && works[w].t == i)
            works[w].stale = true;              /* it may be without the part that is wanted now */
        else if (works[w].state && works[w].t == i)
            work_free(&works[w]);
    if (t->state == T_RUN || t->state == T_CHECK || t->state == T_PREP)
        make_files(t);
    tt_note(i, N_SAVE);
}
static void tt_pause(int i)
{
    struct torrent *t = &tts[i];
    if (!t->state || t->state == T_PAUSED || t->state == T_ERROR)
        return;
    tt_fail(t, NULL);
    t->state = T_PAUSED;
    t->announce_end = true;
    tt_note(i, N_SAVE);
}
static void tt_resume(int i)
{
    struct torrent *t = &tts[i];
    if (t->state != T_PAUSED && t->state != T_ERROR)
        return;
    bool lost = t->state == T_ERROR;
    t->why = NULL;
    t->announce_end = false;
    for (int k = 0; k < t->ntr; k++)
        t->tr[k].next = tt_now;
    t->dht_next = tt_now;
    if (!t->m.files) {
        t->state = T_META;
    } else {
        if (lost)                               /* files may have been taken away: they are made again, and looked at */
            for (int f = 0; f < t->m.nfiles; f++)
                t->m.files[f].made = false;
        make_files(t);
    }
    tt_note(i, N_SAVE);
}
static void tt_remove(int i)                    /* from the list: what it fetched stays on the card */
{
    if (!tts[i].state)
        return;
    tt_pause(i);
    tts[i].state = T_PAUSED;
    tts[i].announce_end = true;
    tts[i].leaving = tt_now + 5 * SEC;
    tts[i].leaving += !tts[i].leaving;
}
static void tt_check_all(int i)                 /* look at every piece again */
{
    struct torrent *t = &tts[i];
    if (!t->m.files || (t->state != T_RUN && t->state != T_PAUSED && t->state != T_ERROR))
        return;
    int s = t->state;
    tt_pause(i);
    memset(t->have, 0, (size_t)(t->m.npieces + 7) / 8);
    memset(t->check, 0xff, (size_t)(t->m.npieces + 7) / 8);
    count_all(t);
    t->state = s == T_ERROR ? s : T_PAUSED;
    tt_resume(i);
}

/* ---- saving: what there is, and what is wanted ---- */
static int tt_save(int i, uint8_t *b, int cap)          /* bytes; 0: it doesn't fit */
{
    struct torrent *t = &tts[i];
    struct out o = { b, 0, cap, false };
    o_s(&o, "d4:base");
    o_str(&o, t->base);
    o_s(&o, "4:down");
    o_int(&o, t->down);
    if (t->m.files) {
        o_s(&o, "5:files");
        o_num(&o, t->m.nfiles);
        o_s(&o, ":");
        for (int f = 0; f < t->m.nfiles; f++) {
            char c = (char)('0' + t->m.files[f].want + 2 * t->m.files[f].made);
            o_raw(&o, &c, 1);
        }
    }
    o_s(&o, "4:hash");
    o_bytes(&o, t->hash, 20);
    if (t->m.files) {
        o_s(&o, "4:have");
        o_bytes(&o, t->have, (t->m.npieces + 7) / 8);
        o_s(&o, "4:look");
        o_bytes(&o, t->check, (t->m.npieces + 7) / 8);  /* still to be looked at */
    }
    o_s(&o, "6:paused");
    o_int(&o, t->state == T_PAUSED);
    o_s(&o, "8:trackersl");
    for (int k = 0; k < t->ntr; k++)
        o_str(&o, t->tr[k].url);
    o_s(&o, "e2:up");
    o_int(&o, t->up);
    o_s(&o, "e");
    return o.over ? 0 : o.n;
}
static int tt_load(const uint8_t *b, int n, const uint8_t *info, int ni, const char **why)
{
    struct be d = be_whole(b, n), u = { NULL, NULL };
    const uint8_t *s, *h;
    uint8_t hash[20];
    int k;
    int64_t v = 0, paused = 0;
    bool look = false;
    *why = "Its notes are damaged.";
    if (!be_get_text(d, "hash", &h, &k) || k != 20)
        return -1;
    struct torrent *t = tt_new(h, why);
    if (!t)
        return -1;
    if (be_get_text(d, "base", &s, &k))
        safe_name(t->base, TT_NAME, s, k);
    while (be_next(be_get(d, "trackers"), &u))
        if (be_text(u, &s, &k))
            add_tracker(t, s, k);
    if (be_get_int(d, "up", &v))
        t->up = MAX(v, 0);
    if (be_get_int(d, "down", &v))
        t->down = MAX(v, 0);
    be_get_int(d, "paused", &paused);
    if (ni > 0) {
        char base[sizeof t->base];
        memcpy(base, t->base, sizeof base);
        NFSHA1(info, ni, hash);
        uint8_t *copy = memcmp(hash, h, 20) ? NULL : tt_alloc((size_t)ni);
        if (copy)
            memcpy(copy, info, (size_t)ni);
        *why = "Its notes are damaged.";
        if (!copy || (*why = set_info(t, copy, ni))) {
            tt_free(copy);
            tt_clear(t);
            return -1;
        }
        if (base[0])
            memcpy(t->base, base, sizeof base);
        if (be_get_text(d, "files", &s, &k) && k == t->m.nfiles)
            for (int f = 0; f < k; f++)
                if (t->m.files[f].path) {
                    t->m.files[f].want = s[f] & 1;
                    t->m.files[f].made = s[f] >> 1 & 1;
                }
        int nb = (t->m.npieces + 7) / 8;
        if (be_get_text(d, "have", &s, &k) && k == nb) {
            memcpy(t->have, s, (size_t)nb);
            if (t->m.npieces & 7)
                t->have[nb - 1] &= (uint8_t)(0xff00 >> (t->m.npieces & 7));
        } else {
            look = true;
        }
        if (be_get_text(d, "look", &s, &k) && k == nb)
            memcpy(t->check, s, (size_t)nb);
        else
            look = true;
        for (int p = 0; p < nb; p++)
            t->have[p] &= (uint8_t)~t->check[p];
        if (look) {
            memset(t->have, 0, (size_t)nb);
            memset(t->check, 0xff, (size_t)nb);
        }
        count_all(t);
    }
    t->state = paused ? T_PAUSED : ni > 0 ? T_PREP : T_META;
    if (t->state == T_PREP)
        make_files(t);
    *why = NULL;
    return (int)(t - tts);
}

/* ---- the info of a magnet link, from the peers (BEP 9) ---- */
static void info_ask(struct conn *c)
{
    struct torrent *t = &tts[c->t];
    if (t->state != T_META || !c->xmeta || !c->msize || c->mpart >= 0 || !due(c->mwhen))
        return;
    if (!t->mget && (t->mget = tt_alloc((size_t)c->msize))) {
        t->mlen = c->msize;
        t->mparts = (t->mlen + TT_BLOCK - 1) / TT_BLOCK;
        t->mgot = 0;
        t->mfrom = 0;
        memset(t->mstate, 0, sizeof t->mstate);
    }
    if (!t->mget || t->mlen != c->msize)
        return;
    int p = 0;
    while (p < t->mparts && t->mstate[p])
        p++;
    if (p == t->mparts)
        return;
    uint8_t b[64];
    struct out o = { b, 0, sizeof b, false };
    o_s(&o, "d8:msg_typei0e5:piece");
    o_int(&o, p);
    o_s(&o, "e");
    t->mstate[p] = 1;
    c->mpart = p;
    c->mwhen = tt_now + 20 * SEC;
    send_ext(c, c->xmeta, b, o.n);
}
static void info_again(struct torrent *t)       /* begin at the beginning */
{
    tt_free(t->mget);
    t->mget = NULL;
    for (int i = 0; i < TT_CONNS; i++)
        if (conns[i].state && &tts[conns[i].t] == t)
            conns[i].mpart = -1;
}
static void info_part(struct conn *c, int p, const uint8_t *s, int n)
{
    struct torrent *t = &tts[c->t];
    if (t->state != T_META || !t->mget || c->mpart != p)
        return;
    c->mpart = -1;
    c->mwhen = tt_now;
    int want = MIN(TT_BLOCK, t->mlen - p * TT_BLOCK);
    if (n != want) {
        t->mstate[p] = 0;
        hang_up(c);
        return;
    }
    if (t->mstate[p] != 2)
        t->mgot++;
    t->mstate[p] = 2;
    memcpy(t->mget + p * TT_BLOCK, s, (size_t)n);
    t->mfrom |= 1u << (c - conns);
    if (t->mgot < t->mparts) {
        info_ask(c);
        return;
    }
    uint8_t h[20];
    NFSHA1(t->mget, t->mlen, h);
    if (memcmp(h, t->hash, 20)) {               /* someone lied; if it was only one, we know who */
        bool one = __builtin_popcount(t->mfrom) == 1;
        uint32_t from = t->mfrom;
        info_again(t);
        for (int i = 0; i < TT_CONNS; i++)
            if (from >> i & 1 && conns[i].state && &tts[conns[i].t] == t) {
                blame_add(conns[i].ip, one ? 9 : 3);
                if (blamed(conns[i].ip) >= 6)
                    hang_up(&conns[i]);
            }
        return;
    }
    uint8_t *info = t->mget;
    int len = t->mlen;
    t->mget = NULL;
    const char *why = set_info(t, info, len);
    if (why) {
        tt_free(info);
        tt_fail(t, why);
        return;
    }
    for (int i = 0; i < TT_CONNS; i++) {
        struct conn *k = &conns[i];
        if (!k->state || &tts[k->t] != t)
            continue;
        for (int b = t->m.npieces; b < TT_PIECES && k->state; b++)
            if (!(b & 7) && !k->bits[b >> 3])
                b += 7;
            else if (bit(k->bits, b))
                hang_up(k);                        /* it has pieces there aren't */
        if (k->state == C_OPEN)
            count_bits(k, true);
    }
    tt_note((int)(t - tts), N_INFO);
    make_files(t);
}
static void ext_msg(struct conn *c, const uint8_t *p, int n)
{
    struct torrent *t = &tts[c->t];
    int id = n > 0 ? p[0] : -1;
    if (n < 2)
        return;
    struct be d = be_whole(p + 1, n - 1);
    const uint8_t *s;
    int k;
    int64_t v;
    if (!be_is(d, 'd'))
        return;
    if (id == 0) {
        struct be m = be_get(d, "m");
        if (be_get_int(m, "ut_metadata", &v))
            c->xmeta = v > 0 && v < 256 ? (int)v : 0;
        if (be_get_int(m, "ut_pex", &v))
            c->xpex = v > 0 && v < 256 ? (int)v : 0;
        if (be_get_int(d, "p", &v) && v > 0 && v < 65536)
            c->listens = (uint16_t)v;
        if (be_get_text(d, "v", &s, &k)) {
            int i = 0;
            for (; i < MIN(k, 31); i++)
                c->client[i] = (char)(s[i] >= 32 && s[i] < 127 ? s[i] : '?');
            c->client[i] = 0;
        }
        if (be_get_int(d, "metadata_size", &v) && v > 0 && v <= TT_INFO_MAX && !c->msize)
            c->msize = (int)v;
        c->mwhen = c->mpart >= 0 ? c->mwhen : tt_now;
        info_ask(c);
    } else if (id == 1 && !t->m.priv) {
        if (be_get_text(d, "added", &s, &k))
            peers_found(t, s, MIN(k, 300));
    } else if (id == 2) {
        int64_t type = -1, piece = -1;
        be_get_int(d, "msg_type", &type);
        be_get_int(d, "piece", &piece);
        if (type == 1) {
            if (piece >= 0 && piece < TT_INFO_MAX / TT_BLOCK)
                info_part(c, (int)piece, d.e, (int)(p + n - d.e));
        } else if (type == 2) {
            if (c->mpart >= 0 && t->mget && t->mstate[c->mpart] == 1)
                t->mstate[c->mpart] = 0;
            c->mpart = -1;
            c->mwhen = tt_now + 60 * SEC;
            c->msize = ++c->mfails >= 3 ? 0 : c->msize;
        } else if (type == 0 && c->xmeta) {
            uint8_t b[96];
            struct out o = { b, 0, sizeof b, false };
            int64_t at = piece * TT_BLOCK;
            bool ok = t->info && piece >= 0 && piece < TT_INFO_MAX / TT_BLOCK && at < t->ninfo && c->txn + c->reserved + TT_BLOCK + 200 < TT_TX;
            o_s(&o, ok ? "d8:msg_typei1e5:piece" : "d8:msg_typei2e5:piece");
            o_int(&o, piece);
            if (ok) {
                o_s(&o, "10:total_size");
                o_int(&o, t->ninfo);
            }
            o_s(&o, "e");
            uint8_t head[100];
            head[0] = (uint8_t)c->xmeta;
            memcpy(head + 1, b, (size_t)o.n);
            send_block(c, 20, head, o.n + 1, ok ? t->info + at : b, ok ? (int)MIN((int64_t)TT_BLOCK, t->ninfo - at) : 0);
        }
    }
}
static void pex(struct conn *c)                 /* tell it of others we know (BEP 11) */
{
    struct torrent *t = &tts[c->t];
    uint8_t b[400], six[6 * 25];
    struct out o = { b, 0, sizeof b, false };
    int n = 0;
    c->pexed = tt_now + 65 * SEC;
    if (!c->xpex || t->m.priv || !t->info)
        return;
    for (int i = 0; i < TT_CONNS && n < 25; i++) {
        const struct conn *k = &conns[i];
        uint16_t port = k->cand ? k->port : k->listens;
        bool told = false;
        if (k == c || k->state != C_OPEN || k->t != c->t || !port || k->ip == c->ip)
            continue;
        for (int j = 0; j < MIN(c->ntold, 50); j++)
            told |= c->told[j] == (k->ip ^ port);
        if (told)
            continue;
        c->told[c->ntold++ % 50] = k->ip ^ port;
        put32(six + 6 * n, k->ip);
        six[6 * n + 4] = (uint8_t)(port >> 8);
        six[6 * n + 5] = (uint8_t)port;
        n++;
    }
    if (!n)
        return;
    static const uint8_t flags[25];
    o_s(&o, "d5:added");
    o_bytes(&o, six, 6 * n);
    o_s(&o, "7:added.f");
    o_bytes(&o, flags, n);
    o_s(&o, "7:dropped0:e");
    send_ext(c, c->xpex, b, o.n);
}

/* ---- which piece next ---- */
static int blocks_of(int len) { return (len + TT_BLOCK - 1) / TT_BLOCK; }
static struct work *work_new(int ti, int piece)
{
    struct torrent *t = &tts[ti];
    int len = piece_len(t, piece), nb = blocks_of(len);
    if (tt_budget + len > TT_BUDGET)
        return NULL;
    for (int i = 0; i < TT_WORKS; i++) {
        struct work *w = &works[i];
        if (w->state)
            continue;
        uint8_t *b = tt_alloc((size_t)(len + nb));
        if (!b)
            return NULL;
        memset(b + len, 0, (size_t)nb);
        *w = (struct work){ W_FETCH, ti, piece, len, nb, 0, b, b + len, 0, tt_now, false, false };
        tt_budget += len;
        return w;
    }
    return NULL;
}
static bool ask_for(struct conn *c, struct work *w, int block)
{
    uint32_t a[3] = { (uint32_t)w->piece, (uint32_t)(block * TT_BLOCK), (uint32_t)MIN(TT_BLOCK, w->len - block * TT_BLOCK) };
    w->st[block]++;
    c->pipe[c->npipe].w = (uint8_t)(w - works);
    c->pipe[c->npipe].block = (uint16_t)block;
    c->pipe[c->npipe++].when = tt_now;
    send_msg(c, 6, a, 3);
    return c->state != C_FREE;
}
static bool ask_next(struct conn *c)            /* one more block from it; false: there is nothing to ask */
{
    struct torrent *t = &tts[c->t];
    static uint8_t busy[TT_PIECES / 8];
    int nb = (t->m.npieces + 7) / 8, best = -1, n = 0;
    struct work *stuck = NULL;
    for (int i = 0; i < TT_WORKS; i++) {        /* first, finish what was begun */
        struct work *w = &works[i];
        if (w->state != W_FETCH || w->t != c->t)
            continue;
        int asked = 0;
        for (int b = 0; b < w->nblocks; b++) {
            if (!w->st[b] && bit(c->bits, w->piece))
                return ask_for(c, w, b);
            asked += w->st[b] && w->st[b] != 255;
        }
        if (!asked && tt_now - w->touched > 30 * SEC && (!stuck || w->got < stuck->got))
            stuck = w;
    }
    memset(busy, 0, (size_t)nb);
    for (int i = 0; i < TT_WORKS; i++)
        if (works[i].state && works[i].t == c->t)
            bit_on(busy, works[i].piece);
    bool more = false;
    for (int k = 0; k < nb; k++) {              /* then one that few have; at first, any, to have something to give */
        uint8_t m = t->want[k] & (uint8_t)~t->have[k] & (uint8_t)~busy[k];
        more |= m != 0;
        for (m &= c->bits[k]; m;) {
            int p = k * 8 + __builtin_clz((uint32_t)m) - 24;
            m &= (uint8_t)~(0x80 >> (p & 7));
            if (best >= 0 && t->nhave >= 4 && t->avail[p] > t->avail[best])
                continue;
            n = best >= 0 && t->nhave >= 4 && t->avail[p] < t->avail[best] ? 1 : n + 1;
            if (tt_random() % (uint32_t)n == 0)
                best = p;
        }
    }
    if (best >= 0) {
        struct work *w = work_new(c->t, best);
        if (!w && stuck) {                      /* no memory: give up one nobody here can finish */
            work_free(stuck);
            w = work_new(c->t, best);
        }
        return w && ask_for(c, w, 0);
    }
    if (more)
        return false;
    for (int i = 0; i < TT_WORKS; i++) {        /* the end: the last few blocks are asked of several */
        struct work *w = &works[i];
        if (w->state != W_FETCH || w->t != c->t || !bit(c->bits, w->piece))
            continue;
        for (int b = 0; b < w->nblocks; b++) {
            bool mine = w->st[b] >= 3;          /* here, or asked of enough */
            for (int j = 0; j < c->npipe && !mine; j++)
                mine = c->pipe[j].w == i && c->pipe[j].block == b;
            if (!mine)
                return ask_for(c, w, b);
        }
    }
    return false;
}
static void work_write(struct work *w)
{
    struct torrent *t = &tts[w->t];
    if (NFStoreWrite(t->store, (int64_t)w->piece * t->m.piece, w->buf, w->len, t->m.sha + 20 * w->piece, 1 << 24 | (int)(w - works)) != 0)
        return;                                 /* later, then */
    tt_free(w->buf);
    w->buf = w->st = NULL;
    tt_budget -= w->len;
    w->state = W_WRITING;
}
static void block_in(struct conn *c, int piece, int begin, const uint8_t *s, int n)
{
    struct torrent *t = &tts[c->t];
    c->cdown += n;
    t->cdown += n;
    t->down += n;
    int i = 0;
    for (; i < c->npipe; i++) {
        const struct work *w = &works[c->pipe[i].w];
        if (w->piece == piece && c->pipe[i].block * TT_BLOCK == begin && n == MIN(TT_BLOCK, w->len - begin))
            break;
    }
    if (i == c->npipe) {
        t->wasted += n;                         /* it wasn't asked for, or not any more: a little of that is only to be expected */
        c->junk += n;
        if (c->junk > (1 << 20) + c->down / 4) {
            blame_add(c->ip, 9);
            hang_up(c);
        }
        return;
    }
    c->down += n;
    int k = c->pipe[i].w, b = c->pipe[i].block;
    struct work *w = &works[k];
    c->pipe[i] = c->pipe[--c->npipe];
    memcpy(w->buf + begin, s, (size_t)n);
    w->st[b] = 255;
    w->got++;
    w->touched = tt_now;
    w->from |= 1u << (c - conns);
    for (int j = 0; j < TT_CONNS; j++)          /* the others needn't, now */
        for (int m = conns[j].state ? conns[j].npipe - 1 : -1; m >= 0; m--)
            if (conns[j].pipe[m].w == k && conns[j].pipe[m].block == b) {
                uint32_t a[3] = { (uint32_t)piece, (uint32_t)begin, (uint32_t)n };
                conns[j].pipe[m] = conns[j].pipe[--conns[j].npipe];
                send_msg(&conns[j], 8, a, 3);
                break;
            }
    if (w->got == w->nblocks) {
        w->state = W_FULL;
        work_write(w);
    }
}

/* ---- what the others say ---- */
static void message(struct conn *c, int id, const uint8_t *p, int n)
{
    struct torrent *t = &tts[c->t];
    int np = t->m.npieces;
    switch (id) {
    case 0:
        c->choking = true;
        while (c->npipe)
            unask(c, c->npipe - 1);
        break;
    case 1:
        c->choking = false;
        break;
    case 2:
    case 3:
        c->interested = id == 2;
        break;
    case 4: {
        uint32_t k = n == 4 ? get32(p) : TT_PIECES;
        if (k >= (uint32_t)(np ? np : TT_PIECES)) {
            hang_up(c);
            break;
        }
        if (bit(c->bits, (int)k))
            break;
        bit_on(c->bits, (int)k);
        if (np) {
            t->avail[k]++;
            c->seed = ++c->npieces == np;
            if (!c->interesting && t->state == T_RUN && bit(t->want, (int)k) && !bit(t->have, (int)k)) {
                c->interesting = true;
                send_msg(c, 2, NULL, 0);
            }
        }
        break;
    }
    case 5:
        if ((np && (n != (np + 7) / 8 || (np & 7 && p[n - 1] & 0xff >> (np & 7)))) || n > TT_PIECES / 8 || c->npieces) {
            hang_up(c);
            break;
        }
        for (int i = 0; i < np; i++)
            t->avail[i] = (uint16_t)(t->avail[i] - (bit(c->bits, i) && t->avail[i]));
        memset(c->bits, 0, sizeof c->bits);
        memcpy(c->bits, p, (size_t)n);
        if (np)
            count_bits(c, true);
        set_interest(c);
        break;
    case 6:
        if (n == 12 && !c->choked && c->nasked < TT_WANTED && t->state == T_RUN) {
            uint32_t a = get32(p), b = get32(p + 4), l = get32(p + 8);
            if (a >= (uint32_t)np || !l || l > TT_BLOCK || b > (uint32_t)piece_len(t, (int)a) - 1 || b + l > (uint32_t)piece_len(t, (int)a)) {
                hang_up(c);
                break;
            }
            if (bit(t->have, (int)a) && bit(t->whole, (int)a)) {
                c->asked[c->nasked].piece = (int)a;
                c->asked[c->nasked].begin = (int)b;
                c->asked[c->nasked++].len = (int)l;
            }
        }
        break;
    case 7:
        if (n > 8 && get32(p) < TT_PIECES && get32(p + 4) < 1u << 25)
            block_in(c, (int)get32(p), (int)get32(p + 4), p + 8, n - 8);
        break;
    case 8:
        for (int i = 0; i < c->nasked && n == 12; i++)
            if (c->asked[i].piece == (int)get32(p) && c->asked[i].begin == (int)get32(p + 4)) {
                memmove(&c->asked[i], &c->asked[i + 1], sizeof c->asked[0] * (size_t)(--c->nasked - i));
                break;
            }
        break;
    case 9:
        if (n == 2 && !t->m.priv)
            dht_heard(c->ip, (uint16_t)(p[0] << 8 | p[1]));
        break;
    case 20:
        if (c->ext)
            ext_msg(c, p, n);
        break;
    }
}
static bool hello(struct conn *c)               /* the 68 bytes that begin a connection */
{
    const uint8_t *p = c->rx;
    if (memcmp(p, "\023BitTorrent protocol", 20))
        return false;
    if (c->t < 0) {                             /* it came to us: for which torrent? */
        for (int i = 0; i < TT_MOST; i++)
            if ((tts[i].state == T_RUN || tts[i].state == T_META) && !memcmp(tts[i].hash, p + 28, 20))
                c->t = i;
        if (c->t < 0)
            return false;
        greet(c);
    } else if (memcmp(tts[c->t].hash, p + 28, 20)) {
        return false;
    }
    if (!memcmp(p + 48, tt_id, 20)) {           /* it is us */
        if (c->cand)
            tts[c->t].cand[c->cand - 1].fails = 9;
        return false;
    }
    memcpy(c->id, p + 48, 20);
    for (int i = 0; i < TT_CONNS; i++)
        if (&conns[i] != c && conns[i].state == C_OPEN && conns[i].t == c->t && !memcmp(conns[i].id, c->id, 20)) {
            /* We have it already. If each rang the other at once, both must
             * keep the same call, or both are lost: that of the greater id. */
            bool ours = memcmp(tt_id, c->id, 20) > 0;
            if (!c->cand == !conns[i].cand || !c->cand == ours)
                return false;
            hang_up(&conns[i]);
        }
    c->ext = p[20 + 5] & 0x10;
    if (p[20 + 7] & 1 && tt_use_dht && tt_udp >= 0) {
        uint8_t b[7] = { 0, 0, 0, 3, 9, (uint8_t)(tt_port >> 8), (uint8_t)tt_port };
        begin(c);
        send_raw(c, b, 7);
    } else {
        begin(c);
    }
    return c->state != C_FREE;
}
static void listen_to(struct conn *c)
{
    for (int turns = 0; turns < 6 && c->state; turns++) {
        if (tt_limit_down && tt_bucket_down <= 0)
            return;
        int k = NetTCPReceive(c->tcp, c->rx + c->rxn, TT_RX - c->rxn);
        if (k == E_AGAIN)
            return;
        if (k <= 0) {
            hang_up(c);
            return;
        }
        c->rxn += k;
        c->heard = tt_now;
        if (tt_limit_down)
            tt_bucket_down -= k;
        int at = 0;
        if (c->state == C_GREET) {
            if (c->rxn < 68)
                continue;
            if (!hello(c)) {
                hang_up(c);
                return;
            }
            at = 68;
        }
        while (c->state == C_OPEN && c->rxn - at >= 4) {
            uint32_t n = get32(c->rx + at);
            if (n > TT_RX - 4) {
                hang_up(c);
                return;
            }
            if ((uint32_t)(c->rxn - at) < 4 + n)
                break;
            if (n)
                message(c, c->rx[at + 4], c->rx + at + 5, (int)n - 1);
            at += 4 + (int)n;
        }
        if (!c->state)
            return;
        memmove(c->rx, c->rx + at, (size_t)(c->rxn - at));
        c->rxn -= at;
    }
}
static void talk_to(struct conn *c)
{
    struct torrent *t = &tts[c->t];
    if (c->state == C_OPEN) {
        while (c->state && t->state == T_RUN && !c->choking && c->interesting && c->npipe < lim(c->rdown / 8192, 6, TT_PIPE))
            if (!ask_next(c))
                break;
        while (c->state && c->nasked && !c->choked && c->txn + c->reserved + TT_BLOCK + 4096 < TT_TX && (!tt_limit_up || tt_bucket_up > 0)) {
            int i = 0;
            while (i < TT_READS && reads[i].used)
                i++;
            if (i == TT_READS ||
                NFStoreRead(t->store, (int64_t)c->asked[0].piece * t->m.piece + c->asked[0].begin, c->asked[0].len, 2 << 24 | i))
                break;
            reads[i].used = true;
            reads[i].c = (int)(c - conns);
            reads[i].t = c->t;
            reads[i].gen = c->gen;
            reads[i].piece = c->asked[0].piece;
            reads[i].begin = c->asked[0].begin;
            reads[i].len = c->asked[0].len;
            c->reserved += c->asked[0].len + 13;
            tt_bucket_up -= tt_limit_up ? c->asked[0].len : 0;
            memmove(&c->asked[0], &c->asked[1], sizeof c->asked[0] * (size_t)--c->nasked);
        }
        if (c->state && tt_now - c->spoke > 110 * SEC && !c->txn)
            send_raw(c, "\0\0\0", 4);
    }
    int at = 0;
    while (c->state && at < c->txn) {
        int k = NetTCPSend(c->tcp, c->tx + at, c->txn - at);
        if (k == E_AGAIN || k == 0)
            break;
        if (k < 0) {
            hang_up(c);
            return;
        }
        at += k;
        c->spoke = tt_now;
    }
    if (at && c->state) {
        memmove(c->tx, c->tx + at, (size_t)(c->txn - at));
        c->txn -= at;
    }
}

/* ---- the card ---- */
static void piece_over(struct work *w, int error)
{
    struct torrent *t = &tts[w->t];
    int p = w->piece, many = __builtin_popcount(w->from) + w->mixed;
    uint32_t from = w->from;
    bool stale = w->stale;
    work_free(w);
    if (error == E_BADFS) {                     /* not what it should be: some of them sent rubbish */
        t->wasted += piece_len(t, p);
        for (int i = 0; i < TT_CONNS; i++)
            if (from >> i & 1 && conns[i].state) {
                blame_add(conns[i].ip, many == 1 ? 9 : 2);
                if (blamed(conns[i].ip) >= 6)
                    hang_up(&conns[i]);
            }
        return;
    }
    if (error) {
        if (t->state != T_PAUSED && t->state != T_ERROR)
            tt_fail(t, error == E_NOENT || error == E_RANGE ? "Its files have been moved or changed. Resume makes them again."
                                                            : "The card couldn't be written to.");
        return;
    }
    for (int i = 0; i < TT_CONNS; i++)
        if (from >> i & 1 && conns[i].state)
            blame_add(conns[i].ip, -1);
    if (stale || bit(t->have, p))
        return;
    set_have(t, p);
    uint32_t a = (uint32_t)p;
    for (int i = 0; i < TT_CONNS; i++) {
        struct conn *c = &conns[i];
        if (c->state != C_OPEN || &tts[c->t] != t)
            continue;
        if (bit(t->whole, p) && c->bits_sent && !bit(c->bits, p))
            send_msg(c, 4, &a, 1);
        if (c->state && c->interesting && !bit(c->bits, p))
            continue;
        if (c->state && c->interesting)
            set_interest(c);
    }
    if (tt_done(t) && !t->was_done) {
        t->was_done = true;
        for (int k = 0; k < t->ntr; k++)
            if (t->tr[k].begun && !t->tr[k].told_done)
                t->tr[k].next = tt_now;
        tt_note((int)(t - tts), N_DONE);
    }
}
static void next_check(struct torrent *t)
{
    while (t->checking < 3 && t->checkat < t->m.npieces) {
        int p = t->checkat;
        if (bit(t->check, p) && NFStoreHash(t->store, (int64_t)p * t->m.piece, piece_len(t, p), 3 << 24 | p))
            return;
        t->checking += bit(t->check, p);
        t->checkat++;
    }
    if (!t->checking && t->checkat == t->m.npieces) {
        memset(t->check, 0, (size_t)(t->m.npieces + 7) / 8);
        start_run(t);
    }
}
static void prepared(struct torrent *t, const NFStoreResult *r)
{
    int i = (int)(t - tts);
    if (t->state != T_PREP)
        return;
    if (r->error == E_EXIST && t->nhave == 0 && r->tag & 1) {       /* something else has its name: take another */
        char *end = t->m.name + strlen(t->m.name), name[TT_NAME];
        static uint8_t tries[TT_MOST];
        tries[i] = (uint8_t)(strcmp(t->base, t->m.name) ? tries[i] + 1 : 2);
        if (t->m.one)
            for (char *q = t->m.name; *q; q++)
                if (*q == '.' && q > t->m.name)
                    end = q;
        memcpy(name, t->m.name, (size_t)(end - t->m.name));
        name[end - t->m.name] = 0;
        ksnprintf(t->base, sizeof t->base, "%s %d%s", name, tries[i], end);
        for (int w = 0; w < TT_WORKS; w++)
            if (works[w].state && works[w].t == i)
                work_free(&works[w]);
        NFStoreClose(t->store);
        t->store = -1;
        if (tries[i] < 40)
            make_files(t);
        else
            tt_fail(t, "There are too many files of that name.");
        return;
    }
    if (r->error) {
        tt_fail(t, r->error == E_NOSPC    ? "There isn't enough room on the card for it. Choose fewer files, or make room, and resume."
                   : r->error == E_EXIST ? "Something else on the card has the name of one of its files."
                   : r->error == E_NOENT || r->error == E_RANGE
                       ? "Its files have been moved or changed. Resume makes them again."
                   : r->error == E_RDONLY ? "The card can't be written to."
                                          : "Its files couldn't be made.");
        return;
    }
                                                /* some were made: whatever was there before is looked at */
    for (int f = 0; f < t->m.nfiles; f++) {
        struct tfile *k = &t->m.files[f];
        if (!k->want)
            continue;
        if (!k->made && k->size && r->there)
            for (int p = (int)(k->at / t->m.piece); p <= (int)((k->at + k->size - 1) / t->m.piece); p++)
                bit_on(t->check, p);
        if (!k->made && k->size && !r->there)
            for (int p = (int)(k->at / t->m.piece); p <= (int)((k->at + k->size - 1) / t->m.piece); p++)
                bit_off(t->have, p);
        k->made = true;
    }
    for (int p = 0; p < t->m.npieces; p++)
        if (bit(t->check, p))
            bit_off(t->have, p);
    count_all(t);
    t->checking = t->checkat = t->checked = 0;
    t->state = T_CHECK;
    next_check(t);
}
static void card(struct torrent *t)
{
    static uint8_t b[TT_BLOCK];
    NFStoreResult r;
    if (t->store < 0)
        return;
    if (t->state == T_PREP && !t->prepared)
        make_files(t);
    while (t->store >= 0 && NFStoreDone(t->store, &r, b, sizeof b)) {
        int k = r.tag & 0xffffff;
        switch (r.tag >> 24) {
        case 0:
            if (k >> 1 == t->asks)
                prepared(t, &r);
            break;
        case 1:
            if (works[k].state == W_WRITING && &tts[works[k].t] == t)
                piece_over(&works[k], r.error);
            break;
        case 2: {
            struct conn *c = &conns[reads[k].c];
            if (!reads[k].used)
                break;
            reads[k].used = false;
            if (c->state != C_OPEN || c->gen != reads[k].gen)
                break;
            c->reserved -= reads[k].len + 13;
            if (r.error || t->state != T_RUN || c->choked)
                break;
            uint8_t h[8];
            put32(h, (uint32_t)reads[k].piece);
            put32(h + 4, (uint32_t)reads[k].begin);
            send_block(c, 7, h, 8, b, reads[k].len);
            c->cup += reads[k].len;
            c->up += reads[k].len;
            t->cup += reads[k].len;
            t->up += reads[k].len;
            break;
        }
        case 3:
            if (t->state != T_CHECK)
                break;
            t->checking--;
            t->checked++;
            bit_off(t->check, k);
            if (!r.error && !memcmp(r.sha1, t->m.sha + 20 * k, 20))
                set_have(t, k);
            break;
        }
    }
    if (t->state == T_CHECK)
        next_check(t);
}

/* ---- now and then ---- */
static void choose(int ti, bool again)                  /* who may take from us: the three that give most, and one by luck */
{
    struct torrent *t = &tts[ti];
    bool done = tt_done(t);
    bool pick[TT_CONNS] = { false };
    for (int k = 0; k < 3; k++) {
        int best = -1;
        for (int i = 0; i < TT_CONNS; i++) {
            const struct conn *c = &conns[i];
            if (c->state != C_OPEN || c->t != ti || !c->interested || pick[i] || c->optimistic)
                continue;
            int rate = done ? c->rup : c->rdown, top = best < 0 ? -1 : done ? conns[best].rup : conns[best].rdown;
            if (rate > top)
                best = i;
        }
        if (best >= 0)
            pick[best] = true;
    }
    int luck = -1, n = 0, had = -1;
    for (int i = 0; i < TT_CONNS; i++)
        if (conns[i].state == C_OPEN && conns[i].t == ti && conns[i].interested && !pick[i]) {
            if (conns[i].optimistic)
                had = i;
            if (tt_random() % (uint32_t)++n == 0)
                luck = i;
        }
    if (had >= 0 && !again)
        luck = had;
    for (int i = 0; i < TT_CONNS; i++) {
        struct conn *c = &conns[i];
        if (c->state != C_OPEN || c->t != ti)
            continue;
        bool open = pick[i] || i == luck;
        c->optimistic = i == luck;
        if (open == c->choked) {
            c->choked = !open;
            if (c->choked)
                c->nasked = 0;
            send_msg(c, open ? 1 : 0, NULL, 0);
        }
    }
}
static int conns_of(int ti)
{
    int n = 0;
    for (int i = 0; i < TT_CONNS; i++)
        n += conns[i].state && conns[i].t == ti;
    return n;
}
static void meet(void)                          /* call on one more */
{
    static int turn;
    int half = 0, all = 0, live = 0;
    for (int i = 0; i < TT_CONNS; i++) {
        half += conns[i].state == C_CONNECT;
        all += conns[i].state != C_FREE;
    }
    for (int i = 0; i < TT_MOST; i++)
        live += tts[i].state == T_RUN || tts[i].state == T_META;
    if (half >= 6 || all >= TT_CONNS - 3 || !live)
        return;
    for (int k = 0; k < TT_MOST; k++) {
        int ti = (turn + k) % TT_MOST;
        struct torrent *t = &tts[ti];
        if ((t->state != T_RUN && t->state != T_META) || conns_of(ti) >= (tt_done(t) ? 6 : MAX((TT_CONNS - 3) / live, 6)))
            continue;
        for (int i = 0, from = t->ncand ? (int)(tt_random() % (uint32_t)t->ncand) : 0; i < t->ncand; i++) {
            struct cand *p = &t->cand[(from + i) % t->ncand];
            if (p->busy || p->fails >= 5 || !due(p->next) || blamed(p->ip) >= 6)
                continue;
            int h = NetTCPConnect(p->ip, p->port);
            if (h < 0)
                return;
            struct conn *c = conn_new(h, ti, p->ip, p->port);
            if (!c) {
                NetTCPAbort(h);
                return;
            }
            c->state = C_CONNECT;
            c->cand = (from + i) % t->ncand + 1;
            p->busy = true;
            turn = ti + 1;
            return;
        }
    }
}
static void welcome(void)
{
    int h;
    while (tt_listener >= 0 && (h = NetTCPAccept(tt_listener)) >= 0) {
        uint32_t ip = 0;
        uint16_t port = 0;
        NetTCPPeer(h, &ip, &port);
        struct conn *c = blamed(ip) >= 6 ? NULL : conn_new(h, -1, ip, port);
        if (!c) {
            NetTCPAbort(h);
            continue;
        }
        c->state = C_GREET;
    }
}
static void each(struct conn *c)
{
    if (c->state == C_CONNECT) {
        int s = NetTCPState(c->tcp);
        if (s == kNetEstablished) {
            c->state = C_GREET;
            c->since = tt_now;
            greet(c);
        } else if (s == kNetClosed || tt_now - c->since > 12 * SEC) {
            hang_up(c);
        }
        return;
    }
    listen_to(c);
    if (c->state == C_GREET && tt_now - c->since > 20 * SEC)
        hang_up(c);
    if (c->state && c->t >= 0)
        talk_to(c);
}
static void second(void)
{
    static int n;
    n++;
    if (tt_limit_down)
        tt_bucket_down = MIN(tt_bucket_down + tt_limit_down, tt_limit_down);
    if (tt_limit_up)
        tt_bucket_up = MIN(tt_bucket_up + tt_limit_up, tt_limit_up);
    for (int i = 0; i < TT_CONNS; i++) {
        struct conn *c = &conns[i];
        if (c->state != C_OPEN)
            continue;
        struct torrent *t = &tts[c->t];
        c->rdown += (c->cdown - c->rdown) / 4;
        c->rup += (c->cup - c->rup) / 4;
        c->cdown = c->cup = 0;
        for (int k = c->npipe - 1; k >= 0; k--)         /* slow ones: the block may be asked of someone else */
            if (tt_now - c->pipe[k].when > 45 * SEC && tt_now - c->heard > 20 * SEC)
                unask(c, k);
        if (c->mpart >= 0 && due(c->mwhen)) {
            if (t->mget && t->mstate[c->mpart] == 1)
                t->mstate[c->mpart] = 0;
            c->mpart = -1;
            c->mwhen = tt_now + 30 * SEC;
            c->msize = ++c->mfails >= 3 ? 0 : c->msize;
        }
        if (tt_now - c->heard > 180 * SEC || (t->state == T_RUN && tt_done(t) && c->seed) || (t->state != T_RUN && t->state != T_META && t->state != T_PREP && t->state != T_CHECK)) {
            hang_up(c);
            continue;
        }
        info_ask(c);
        if (c->state && !c->pexed)
            c->pexed = tt_now + 10 * SEC;
        else if (c->state && due(c->pexed))
            pex(c);
    }
    for (int i = 0; i < TT_MOST; i++) {
        struct torrent *t = &tts[i];
        t->rdown += (t->cdown - t->rdown) / 4;
        t->rup += (t->cup - t->rup) / 4;
        t->cdown = t->cup = 0;
        if (t->state == T_META && t->mget) {            /* is there still anyone who says it is that long? */
            bool any = false;
            for (int k = 0; k < TT_CONNS; k++)
                any |= conns[k].state == C_OPEN && conns[k].t == i && conns[k].msize == t->mlen;
            if (!any)
                info_again(t);
        }
        if (t->state != T_RUN)
            continue;
        if (n % 10 == i % 10 || n % 10 == (i + 5) % 10)
            choose(i, n % 30 < 5);
        int64_t size = tt_wanted(t);
        if (tt_ratio && tt_done(t) && size && t->up * 100 >= size * tt_ratio && t->down >= size / 2)
            tt_pause(i);                        /* it has given back what was agreed */
    }
}

#include "announce.h"
#include "dht.h"

static void tt_step(void)
{
    static uint32_t last;
    tt_now = TickCount();
    welcome();
    net_words();
    for (int i = 0; i < TT_CONNS; i++)
        if (conns[i].state)
            each(&conns[i]);
    for (int i = 0; i < TT_MOST; i++)
        if (tts[i].state) {
            card(&tts[i]);
            bool told = true;
            for (int k = 0; k < tts[i].ntr; k++)
                told &= !tts[i].tr[k].begun && !tts[i].tr[k].busy;
            if (tts[i].leaving && (told || due(tts[i].leaving)))
                tt_clear(&tts[i]);
        }
    for (int i = 0; i < TT_WORKS; i++)
        if (works[i].state == W_FULL)
            work_write(&works[i]);
    meet();
    announce_step();
    if (tt_use_dht)
        dht_step();
    if (tt_now - last >= SEC) {
        last = tt_now - last > 5 * SEC ? tt_now : last + SEC;
        second();
    }
}
static void tt_begin(int port)                  /* listen on this port, or one of the next few */
{
    static const char me[] = "-MP1000-";
    tt_now = TickCount();
    if (!tt_id[0]) {
        memcpy(tt_id, me, 8);
        for (int i = 8; i < 20; i++)
            tt_id[i] = (uint8_t)"0123456789abcdefghijklmnopqrstuvwxyz"[tt_random() % 36];
    }
    for (int i = 0; i < 9 && tt_listener < 0; i++) {
        tt_port = port + i;
        tt_listener = NetTCPListen((uint16_t)tt_port);
    }
    tt_udp = NetUDPOpen((uint16_t)tt_port);
}
static void tt_end(void)                        /* say goodbye, and close everything */
{
    uint32_t t0 = TickCount();
    for (int i = 0; i < TT_MOST; i++)
        if (tts[i].state == T_RUN || tts[i].state == T_META)
            tts[i].announce_end = true;
    for (int c = 0; c < TT_CONNS; c++)
        hang_up(&conns[c]);
    do {
        tt_now = TickCount();
        net_words();
        announce_step();
        tt_rest();
    } while (announce_busy() && TickCount() - t0 < 3 * SEC);
    for (int i = 0; i < TT_MOST; i++)
        if (tts[i].state)
            tt_clear(&tts[i]);
    if (tt_udp >= 0)
        NetUDPClose(tt_udp);
    if (tt_listener >= 0)
        NetTCPClose(tt_listener);
    tt_udp = tt_listener = -1;
}
