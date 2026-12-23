#pragma once
/*
 * Finding people without a tracker (part of torrent.h): the distributed
 * hash table (BEP 5). Every node knows of some others; asking those whose
 * numbers are nearest to a torrent's leads, step by step, to the ones who
 * keep the list of its people. We ask and add ourselves to the lists, but
 * don't keep any for others, and say so ("ro", BEP 43). Original code.
 */
enum { NODES = 160, NEAR = 64, QUERIES = 12 };
struct node { uint8_t id[20]; uint32_t ip, seen; uint16_t port; uint8_t fails; };
static struct node nodes[NODES];
static int nnodes;
struct near { uint8_t id[20], token[40]; uint32_t ip; uint16_t port; uint8_t ntoken, state; };  /* state: 0 new, 1 asked, 2 answered, 3 silent */
static struct { bool on; int t, n, asked, router; uint8_t hash[20]; struct near c[NEAR]; } seek;
static struct { bool used; uint8_t tid[2]; uint32_t ip, when; uint16_t port; } queries[QUERIES];
static uint8_t dht_id[20];
static int dht_found;

static int nearer(const uint8_t *a, const uint8_t *b, const uint8_t *to)       /* < 0: a is */
{
    for (int i = 0; i < 20; i++)
        if (a[i] != b[i])
            return (a[i] ^ to[i]) - (b[i] ^ to[i]);
    return 0;
}
static void node_seen(const uint8_t *id, uint32_t ip, uint16_t port)   /* it has answered */
{
    int at = -1;
    if (!ip_ok(ip, port))
        return;
    for (int i = 0; i < nnodes; i++)
        if (nodes[i].ip == ip && nodes[i].port == port)
            at = i;
    if (at < 0 && nnodes < NODES)
        at = nnodes++;
    if (at < 0) {
        at = 0;
        for (int i = 1; i < NODES; i++)         /* in place of a silent one, or the one not heard of for longest */
            if (nodes[i].fails > nodes[at].fails || (nodes[i].fails == nodes[at].fails && (int32_t)(nodes[i].seen - nodes[at].seen) < 0))
                at = i;
    }
    memcpy(nodes[at].id, id, 20);
    nodes[at].ip = ip;
    nodes[at].port = port;
    nodes[at].seen = tt_now;
    nodes[at].fails = 0;
}
static void near_add(const uint8_t *id, uint32_t ip, uint16_t port)
{
    if (!ip_ok(ip, port) || !memcmp(id, dht_id, 20))
        return;
    for (int i = 0; i < seek.n; i++)
        if ((seek.c[i].ip == ip && seek.c[i].port == port) || (!memcmp(seek.c[i].id, id, 20) && seek.c[i].state))
            return;
    int at = seek.n;
    while (at > 0 && nearer(id, seek.c[at - 1].id, seek.hash) < 0)
        at--;
    if (at >= NEAR)
        return;
    seek.n = MIN(seek.n + 1, NEAR);
    memmove(&seek.c[at + 1], &seek.c[at], sizeof seek.c[0] * (size_t)(seek.n - 1 - at));
    memset(&seek.c[at], 0, sizeof seek.c[at]);
    memcpy(seek.c[at].id, id, 20);
    seek.c[at].ip = ip;
    seek.c[at].port = port;
}
static bool dht_ask(uint32_t ip, uint16_t port, const char *what, const struct near *tell)      /* tell: announce_peer, with its token */
{
    int q = 0;
    while (q < QUERIES && queries[q].used)
        q++;
    if (q == QUERIES)
        return false;
    uint8_t b[300];
    struct out o = { b, 0, sizeof b, false };
    uint32_t r = tt_random();
    queries[q].used = true;
    queries[q].tid[0] = (uint8_t)q;
    queries[q].tid[1] = (uint8_t)r;
    queries[q].ip = ip;
    queries[q].port = port;
    queries[q].when = tt_now;
    o_s(&o, "d1:ad2:id20:");
    o_raw(&o, dht_id, 20);
    if (tell)
        o_s(&o, "12:implied_porti0e");
    o_s(&o, "9:info_hash20:");
    o_raw(&o, seek.hash, 20);
    if (tell) {
        o_s(&o, "4:port");
        o_int(&o, tt_port);
        o_s(&o, "5:token");
        o_bytes(&o, tell->token, tell->ntoken);
    }
    o_s(&o, "e1:q");
    o_str(&o, what);
    o_s(&o, "2:roi1e1:t");
    o_bytes(&o, queries[q].tid, 2);
    o_s(&o, "1:y1:qe");
    NetUDPSend(tt_udp, ip, port, b, o.n);
    return true;
}
static void dht_heard(uint32_t ip, uint16_t port)       /* someone we are connected to is a node too */
{
    if (seek.on && seek.asked < 8) {
        uint8_t far[20];
        for (int i = 0; i < 20; i++)
            far[i] = (uint8_t)~seek.hash[i];
        near_add(far, ip, port);
    }
    if (nnodes < 20) {
        uint8_t id[20];
        for (int i = 0; i < 20; i++)
            id[i] = (uint8_t)tt_random();
        node_seen(id, ip, port);
    }
}
static void dht_says(uint32_t ip, uint16_t port, const uint8_t *p, int n)
{
    struct be d = be_whole(p, n), r = be_get(d, "r"), v = { NULL, NULL };
    const uint8_t *s;
    int k;
    if (!be_get_text(d, "t", &s, &k) || k != 2 || s[0] >= QUERIES)
        return;
    if (!queries[s[0]].used || queries[s[0]].tid[1] != s[1] || queries[s[0]].ip != ip || queries[s[0]].port != port)
        return;                                 /* not an answer to anything */
    queries[s[0]].used = false;
    if (!be_get_text(r, "id", &s, &k) || k != 20)
        return;
    node_seen(s, ip, port);
    if (!seek.on)
        return;
    struct near *c = NULL;
    for (int i = 0; i < seek.n; i++)
        if (seek.c[i].ip == ip && seek.c[i].port == port)
            c = &seek.c[i];
    if (c && c->state != 2) {
        struct near me = *c;                    /* its number may not be what we were told: put it where it belongs */
        memmove(c, c + 1, sizeof *c * (size_t)(&seek.c[seek.n] - c - 1));
        seek.n--;
        near_add(s, me.ip, me.port);
        c = NULL;
        for (int i = 0; i < seek.n; i++)
            if (seek.c[i].ip == ip && seek.c[i].port == port)
                c = &seek.c[i];
        if (c)
            c->state = 2;
    }
    if (c && be_get_text(r, "token", &s, &k) && k > 0 && k <= (int)sizeof c->token) {
        memcpy(c->token, s, (size_t)k);
        c->ntoken = (uint8_t)k;
    }
    while (be_next(be_get(r, "values"), &v))
        if (be_text(v, &s, &k) && k == 6 && tts[seek.t].state) {
            peers_found(&tts[seek.t], s, 6);
            dht_found++;
        }
    if (be_get_text(r, "nodes", &s, &k))
        for (; k >= 26; s += 26, k -= 26)
            near_add(s, get32(s + 20), (uint16_t)(s[24] << 8 | s[25]));
}
static void net_words(void)                     /* what has come by UDP */
{
    static uint8_t b[1500];
    uint32_t ip;
    uint16_t port;
    int n;
    for (int i = 0; i < 40 && tt_udp >= 0 && (n = NetUDPReceive(tt_udp, b, sizeof b, &ip, &port)) >= 0; i++)
        if (n > 0 && b[0] == 'd')
            dht_says(ip, port, b, n);
        else
            udp_says(ip, b, n);
}
static void dht_step(void)
{
    static const struct { const char *name; uint16_t port; } routers[3] = {
        { "router.bittorrent.com", 6881 }, { "dht.transmissionbt.com", 6881 }, { "dht.libtorrent.org", 25401 } };
    static uint32_t paced;
    if (tt_udp < 0)
        return;
    if (!dht_id[0] && !dht_id[1])
        for (int i = 0; i < 20; i++)
            dht_id[i] = (uint8_t)(tt_random() >> 8);
    int waiting = 0;
    for (int q = 0; q < QUERIES; q++) {
        if (queries[q].used && tt_now - queries[q].when > 4 * SEC) {
            queries[q].used = false;
            for (int i = 0; i < nnodes; i++)
                if (nodes[i].ip == queries[q].ip && nodes[i].port == queries[q].port && ++nodes[i].fails > 3)
                    nodes[i] = nodes[--nnodes];
            for (int i = 0; i < seek.n; i++)
                if (seek.c[i].ip == queries[q].ip && seek.c[i].port == queries[q].port && seek.c[i].state == 1)
                    seek.c[i].state = 3;
        }
        waiting += queries[q].used;
    }
    if (!seek.on) {
        int t = -1;
        for (int i = 0; i < TT_MOST; i++)
            if ((tts[i].state == T_RUN || tts[i].state == T_META) && !tts[i].m.priv && due(tts[i].dht_next) && (t < 0 || tts[i].state == T_META))
                t = i;
        if (t < 0)
            return;
        memset(&seek, 0, sizeof seek);
        seek.on = true;
        seek.t = t;
        memcpy(seek.hash, tts[t].hash, 20);
        for (int i = 0; i < nnodes; i++)
            near_add(nodes[i].id, nodes[i].ip, nodes[i].port);
        seek.router = seek.n >= 8 || tt_local ? 3 : 0;
        dht_found = 0;
    }
    struct torrent *t = &tts[seek.t];
    if ((t->state != T_RUN && t->state != T_META) || memcmp(t->hash, seek.hash, 20)) {
        seek.on = false;
        return;
    }
    if (seek.router < 3) {                      /* we know hardly anyone: begin with those everyone begins with */
        uint32_t ip;
        int r = look_up(routers[seek.router].name, &ip);
        if (r != E_AGAIN) {
            uint8_t far[20];
            for (int i = 0; i < 20; i++)
                far[i] = (uint8_t)~seek.hash[i];
            far[19] ^= (uint8_t)seek.router;
            if (!r)
                near_add(far, ip, routers[seek.router].port);
            seek.router++;
        }
    }
    int good = 0;
    bool asking = false;
    for (int i = 0; i < seek.n && good < 8 && seek.asked < 120; i++) {
        struct near *c = &seek.c[i];
        good += c->state == 2;
        asking |= c->state == 1;
        if (c->state || waiting >= 6 || (seek.asked >= 4 && tt_now - paced < 2))
            continue;
        if (dht_ask(c->ip, c->port, "get_peers", NULL)) {
            c->state = 1;
            asking = true;
            seek.asked++;
            waiting++;
            paced = tt_now;
        }
    }
    for (int i = 0; i < seek.n && good < 8 && seek.asked < 120; i++)
        asking |= !seek.c[i].state;
    if (asking || seek.router < 3)
        return;
    int told = 0;                               /* the nearest have answered: they are told that we have it too */
    for (int i = 0; i < seek.n && told < 8; i++)
        if (seek.c[i].state == 2 && seek.c[i].ntoken && t->state == T_RUN)
            told += dht_ask(seek.c[i].ip, seek.c[i].port, "announce_peer", &seek.c[i]);
    seek.on = false;
    t->dht_next = tt_now + (uint32_t)(good == 0 ? 60 : t->ncand < 10 && !tt_done(t) ? 5 * 60 : 15 * 60) * SEC;
}
