/*
 * Ninefold's TCP/IP stack: Ethernet II, ARP, IPv4 (no fragments), ICMP
 * echo, UDP, TCP, a DHCP client and a DNS resolver. Original code, written
 * from the RFCs (791 IP, 792 ICMP, 768 UDP, 793/1122/6298/5681 TCP, 826
 * ARP, 2131/2132 DHCP, 1035 DNS); see docs/NETWORK.md.
 *
 * One interface, polled (net_input, net_poll), one lock around every
 * public call. Handles are small integers into fixed tables.
 */
#include "net.h"
#include "heap.h"
#include "kprintf.h"

struct net_platform net_platform;

#define NOW()   (net_platform.now_us ? net_platform.now_us() : 0)
#define LOCK()   do { if (net_platform.lock) net_platform.lock(); } while (0)
#define UNLOCK() do { if (net_platform.unlock) net_platform.unlock(); } while (0)

/* ---- byte order ---------------------------------------------------------- */
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static uint32_t csum_add(uint32_t sum, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i + 1 < n; i += 2)
        sum += get16(p + i);
    if (n & 1)
        sum += (uint32_t)p[n - 1] << 8;
    return sum;
}
static uint16_t csum_fold(uint32_t sum)
{
    while (sum >> 16)
        sum = (sum & 0xffff) + (sum >> 16);
    return (uint16_t)~sum;
}
static uint32_t pseudo(uint32_t src, uint32_t dst, uint8_t proto, uint16_t len)
{
    uint8_t ph[12];
    put32(ph, src);
    put32(ph + 4, dst);
    ph[8] = 0;
    ph[9] = proto;
    put16(ph + 10, len);
    return csum_add(0, ph, 12);
}

/* A cheap random source: the clock, stirred. */
static uint32_t rnd_state = 0x9e3779b9;
static uint32_t rnd(void)
{
    rnd_state ^= (uint32_t)NOW() * 2654435761u;
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return rnd_state;
}

/* ---- state --------------------------------------------------------------- */
#define ETH_HDR 14
#define IP_HDR  20
#define FRAME_MAX 1518

static struct netif *nif;
static struct net_config cfg;
static struct net_stats stats;
static uint32_t received_bytes, sent_bytes;
void net_traffic(uint32_t *received, uint32_t *sent) { *received = received_bytes; *sent = sent_bytes; }
static bool manual;                 /* set by hand: no DHCP */
static uint16_t ip_id;
static uint8_t txbuf[FRAME_MAX];

static const uint8_t bcast_mac[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

#define PROTO_ICMP 1
#define PROTO_TCP  6
#define PROTO_UDP  17

/* ---- ARP ----------------------------------------------------------------- */
#define ARP_SLOTS 16
#define ARP_TTL_US (300ull * 1000000)
struct arp_entry {
    uint32_t ip;
    uint8_t mac[6];
    bool valid;
    uint64_t when;              /* learned, or last asked */
    int tries;
    uint8_t *pending;           /* one frame waiting for the answer */
    size_t pending_len;
};
static struct arp_entry arp[ARP_SLOTS];

static int eth_send(const uint8_t *dst, uint16_t type, uint8_t *frame, size_t payload)
{
    if (!nif)
        return E_NETDOWN;
    memcpy(frame, dst, 6);
    memcpy(frame + 6, nif->mac, 6);
    put16(frame + 12, type);
    size_t len = ETH_HDR + payload;
    if (len < 60) {
        memset(frame + len, 0, 60 - len);
        len = 60;
    }
    stats.tx_frames++;
    sent_bytes += (uint32_t)len;
    return nif->transmit(nif, frame, len);
}

static void arp_send(uint16_t op, const uint8_t *tmac, uint32_t tip, const uint8_t *dst)
{
    uint8_t f[64];
    uint8_t *a = f + ETH_HDR;
    put16(a, 1);                    /* Ethernet */
    put16(a + 2, 0x0800);           /* IPv4 */
    a[4] = 6;
    a[5] = 4;
    put16(a + 6, op);
    memcpy(a + 8, nif->mac, 6);
    put32(a + 14, cfg.ip);
    memcpy(a + 18, tmac, 6);
    put32(a + 24, tip);
    if (op == 1)
        stats.arp_requests++;
    eth_send(dst, 0x0806, f, 28);
}

static struct arp_entry *arp_find(uint32_t ip)
{
    for (int i = 0; i < ARP_SLOTS; i++)
        if (arp[i].ip == ip && (arp[i].valid || arp[i].pending || arp[i].tries))
            return &arp[i];
    return NULL;
}

static struct arp_entry *arp_slot(uint32_t ip)
{
    struct arp_entry *e = arp_find(ip);
    if (e)
        return e;
    struct arp_entry *old = &arp[0];
    for (int i = 0; i < ARP_SLOTS; i++) {
        if (!arp[i].valid && !arp[i].pending && !arp[i].tries) {
            old = &arp[i];
            break;
        }
        if (arp[i].when < old->when)
            old = &arp[i];
    }
    kfree(old->pending);
    memset(old, 0, sizeof *old);
    old->ip = ip;
    return old;
}

static void arp_learn(uint32_t ip, const uint8_t *mac, bool create)
{
    struct arp_entry *e = arp_find(ip);
    if (!e && !create)
        return;
    if (!e)
        e = arp_slot(ip);
    memcpy(e->mac, mac, 6);
    e->valid = true;
    e->when = NOW();
    e->tries = 0;
    if (e->pending) {                       /* send what was waiting */
        memcpy(e->pending, mac, 6);
        stats.tx_frames++;
        sent_bytes += (uint32_t)e->pending_len;
        nif->transmit(nif, e->pending, e->pending_len);
        kfree(e->pending);
        e->pending = NULL;
    }
}

static void arp_input(const uint8_t *a, size_t len)
{
    if (len < 28 || get16(a) != 1 || get16(a + 2) != 0x0800 || a[4] != 6 || a[5] != 4)
        return;
    uint16_t op = get16(a + 6);
    uint32_t sip = get32(a + 14), tip = get32(a + 24);
    if (!cfg.ip || !sip)
        return;
    bool for_us = tip == cfg.ip;
    arp_learn(sip, a + 8, for_us);
    if (op == 1 && for_us)
        arp_send(2, a + 8, sip, a + 8);
}

/* Send an IP packet (in frame, from offset ETH_HDR) to the next hop. */
static int ip_route_send(uint32_t dst, uint8_t *frame, size_t iplen)
{
    if (dst == 0xffffffff || (cfg.mask && (dst | cfg.mask) == 0xffffffff))
        return eth_send(bcast_mac, 0x0800, frame, iplen);
    if (dst >> 28 == 14) {                  /* to a group, on this network only (printers listen to 224.0.0.251) */
        const uint8_t group[6] = { 1, 0, 0x5e, (uint8_t)(dst >> 16 & 0x7f), (uint8_t)(dst >> 8), (uint8_t)dst };
        return eth_send(group, 0x0800, frame, iplen);
    }
    uint32_t hop = dst;
    if (cfg.mask && (dst & cfg.mask) != (cfg.ip & cfg.mask)) {
        if (!cfg.gw)
            return E_HOSTUNREACH;
        hop = cfg.gw;
    }
    struct arp_entry *e = arp_find(hop);
    if (e && e->valid && NOW() - e->when < ARP_TTL_US)
        return eth_send(e->mac, 0x0800, frame, iplen);
    e = arp_slot(hop);
    /* keep the frame (only the newest) until the answer comes */
    size_t flen = ETH_HDR + iplen < 60 ? 60 : ETH_HDR + iplen;
    uint8_t *copy = kmalloc(flen);
    if (copy) {
        memset(copy, 0, flen);
        memcpy(copy, frame, ETH_HDR + iplen);
        memcpy(copy + 6, nif->mac, 6);
        put16(copy + 12, 0x0800);
        kfree(e->pending);
        e->pending = copy;
        e->pending_len = flen;
    }
    if (!e->tries || NOW() - e->when > 1000000) {
        e->tries++;
        e->when = NOW();
        static const uint8_t zero[6];
        arp_send(1, zero, hop, bcast_mac);
    }
    return 0;
}

static void arp_timers(void)
{
    uint64_t now = NOW();
    for (int i = 0; i < ARP_SLOTS; i++) {
        struct arp_entry *e = &arp[i];
        if (e->valid || !e->tries || now - e->when < 1000000)
            continue;
        if (e->tries >= 3) {                /* no answer: give up */
            kfree(e->pending);
            memset(e, 0, sizeof *e);
            continue;
        }
        e->tries++;
        e->when = now;
        static const uint8_t zero[6];
        arp_send(1, zero, e->ip, bcast_mac);
    }
}

/* ---- IPv4 ---------------------------------------------------------------- */
/* Build the IP header in frame + ETH_HDR for a payload already at
 * frame + ETH_HDR + IP_HDR, and send it. */
static int ip_send(uint32_t src, uint32_t dst, uint8_t proto, uint8_t *frame, size_t plen)
{
    if (!nif)
        return E_NETDOWN;
    uint8_t *h = frame + ETH_HDR;
    h[0] = 0x45;
    h[1] = 0;
    put16(h + 2, (uint16_t)(IP_HDR + plen));
    put16(h + 4, ip_id++);
    put16(h + 6, proto == PROTO_TCP ? 0x4000 : 0);      /* DF for TCP */
    h[8] = 64;
    h[9] = proto;
    put16(h + 10, 0);
    put32(h + 12, src);
    put32(h + 16, dst);
    put16(h + 10, csum_fold(csum_add(0, h, IP_HDR)));
    return ip_route_send(dst, frame, IP_HDR + plen);
}

static void icmp_input(uint32_t src, const uint8_t *p, size_t len);
static void udp_input(uint32_t src, uint32_t dst, const uint8_t *p, size_t len);
static void tcp_input(uint32_t src, uint32_t dst, const uint8_t *p, size_t len);

static void ip_input(const uint8_t *h, size_t len)
{
    if (len < IP_HDR || (h[0] >> 4) != 4) {
        stats.rx_bad++;
        return;
    }
    size_t ihl = (size_t)(h[0] & 15) * 4, tot = get16(h + 2);
    if (ihl < IP_HDR || tot < ihl || tot > len || csum_fold(csum_add(0, h, ihl))) {
        stats.rx_bad++;
        return;
    }
    if (get16(h + 6) & 0x3fff) {            /* a fragment: not reassembled */
        stats.rx_dropped++;
        return;
    }
    uint32_t src = get32(h + 12), dst = get32(h + 16);
    bool bcast = dst == 0xffffffff || (cfg.mask && (dst | cfg.mask) == 0xffffffff);
    bool mine = cfg.ip && dst == cfg.ip;
    const uint8_t *p = h + ihl;
    size_t plen = tot - ihl;
    /* before an address: only DHCP's replies (UDP to port 68) */
    if (!mine && !bcast && !(h[9] == PROTO_UDP && plen >= 8 && get16(p + 2) == 68)) {
        stats.rx_dropped++;
        return;
    }
    switch (h[9]) {
    case PROTO_ICMP: if (mine) icmp_input(src, p, plen); break;
    case PROTO_UDP:  udp_input(src, dst, p, plen); break;
    case PROTO_TCP:  if (mine) tcp_input(src, dst, p, plen); break;
    default:         stats.rx_dropped++; break;
    }
}

void net_input(const void *frame, size_t len)
{
    LOCK();
    const uint8_t *f = frame;
    stats.rx_frames++;
    received_bytes += (uint32_t)len;
    if (!nif || len < ETH_HDR) {
        UNLOCK();
        return;
    }
    if (memcmp(f, nif->mac, 6) && memcmp(f, bcast_mac, 6)) {
        stats.rx_dropped++;             /* not ours (nor are groups' joined: their answers come to us alone) */
        UNLOCK();
        return;
    }
    uint16_t type = get16(f + 12);
    if (type == 0x0806)
        arp_input(f + ETH_HDR, len - ETH_HDR);
    else if (type == 0x0800)
        ip_input(f + ETH_HDR, len - ETH_HDR);
    else
        stats.rx_dropped++;
    UNLOCK();
}

/* ---- ICMP echo ----------------------------------------------------------- */
#define PINGS 8
struct ping { uint16_t seq; uint32_t ip; uint64_t sent; uint32_t rtt; bool used, answered; };
static struct ping pings[PINGS];
static uint16_t ping_ident = 0x4e46;        /* "NF" */

static void icmp_input(uint32_t src, const uint8_t *p, size_t len)
{
    if (len < 8 || csum_fold(csum_add(0, p, len)))
        return;
    if (p[0] == 8) {                        /* echo request: reply with the same data */
        if (len > (size_t)nif->mtu - IP_HDR)
            return;
        uint8_t *r = txbuf + ETH_HDR + IP_HDR;
        memcpy(r, p, len);
        r[0] = 0;
        put16(r + 2, 0);
        put16(r + 2, csum_fold(csum_add(0, r, len)));
        ip_send(cfg.ip, src, PROTO_ICMP, txbuf, len);
    } else if (p[0] == 0 && get16(p + 4) == ping_ident) {
        uint16_t seq = get16(p + 6);
        for (int i = 0; i < PINGS; i++)
            if (pings[i].used && pings[i].seq == seq && pings[i].ip == src && !pings[i].answered) {
                pings[i].answered = true;
                pings[i].rtt = (uint32_t)(NOW() - pings[i].sent);
            }
    }
}

int net_ping(uint32_t ip, uint16_t seq)
{
    LOCK();
    if (!cfg.ip) {
        UNLOCK();
        return E_NETDOWN;
    }
    int slot = seq % PINGS;
    pings[slot] = (struct ping){ seq, ip, NOW(), 0, true, false };
    uint8_t *p = txbuf + ETH_HDR + IP_HDR;
    p[0] = 8;
    p[1] = 0;
    put16(p + 2, 0);
    put16(p + 4, ping_ident);
    put16(p + 6, seq);
    for (int i = 0; i < 32; i++)
        p[8 + i] = (uint8_t)('a' + i % 23);     /* the usual filler */
    put16(p + 2, csum_fold(csum_add(0, p, 40)));
    int r = ip_send(cfg.ip, ip, PROTO_ICMP, txbuf, 40);
    UNLOCK();
    return r < 0 ? r : 0;
}

int net_ping_reply(uint16_t seq, uint32_t *rtt_us)
{
    LOCK();
    int slot = seq % PINGS, r = E_AGAIN;
    if (!pings[slot].used || pings[slot].seq != seq)
        r = E_INVAL;
    else if (pings[slot].answered) {
        if (rtt_us)
            *rtt_us = pings[slot].rtt;
        r = 0;
    }
    UNLOCK();
    return r;
}

/* ---- UDP ----------------------------------------------------------------- */
#define UDP_SOCKS 8
#define UDP_QUEUE 24
#define UDP_MAX 1472
struct udp_dgram { uint32_t ip; uint16_t port, len; uint8_t data[UDP_MAX]; };
struct udp_sock {
    bool used, internal;
    uint16_t port;
    struct udp_dgram *q;        /* UDP_QUEUE of them */
    int head, count;
};
static struct udp_sock udps[UDP_SOCKS];
static uint16_t next_port = 49152;

static uint16_t ephemeral(void)
{
    if (next_port < 49152)
        next_port = 49152;
    return next_port++;
}

static void dhcp_input(const uint8_t *p, size_t len);
static void dns_input(uint32_t src, const uint8_t *p, size_t len);
#define DHCP_CLIENT 68
static uint16_t dns_port;
uint16_t net_dns_port = 53;

static void udp_input(uint32_t src, uint32_t dst, const uint8_t *p, size_t len)
{
    if (len < 8)
        return;
    size_t ulen = get16(p + 4);
    if (ulen < 8 || ulen > len) {
        stats.rx_bad++;
        return;
    }
    if (get16(p + 6) && csum_fold(csum_add(pseudo(src, dst, PROTO_UDP, (uint16_t)ulen), p, ulen))) {
        stats.rx_bad++;
        return;
    }
    uint16_t sport = get16(p), dport = get16(p + 2);
    if (dport == DHCP_CLIENT && sport == 67) {
        dhcp_input(p + 8, ulen - 8);
        return;
    }
    if (dns_port && dport == dns_port && sport == net_dns_port) {
        dns_input(src, p + 8, ulen - 8);
        return;
    }
    for (int i = 0; i < UDP_SOCKS; i++) {
        struct udp_sock *u = &udps[i];
        if (!u->used || u->port != dport)
            continue;
        if (u->count == UDP_QUEUE || ulen - 8 > UDP_MAX) {
            stats.rx_dropped++;
            return;
        }
        struct udp_dgram *d = &u->q[(u->head + u->count) % UDP_QUEUE];
        d->ip = src;
        d->port = sport;
        d->len = (uint16_t)(ulen - 8);
        memcpy(d->data, p + 8, ulen - 8);
        u->count++;
        return;
    }
    stats.rx_dropped++;
}

static int udp_out(uint32_t src, uint16_t sport, uint32_t dst, uint16_t dport, const void *data, size_t n)
{
    if (n > UDP_MAX)
        return E_RANGE;
    uint8_t *p = txbuf + ETH_HDR + IP_HDR;
    put16(p, sport);
    put16(p + 2, dport);
    put16(p + 4, (uint16_t)(8 + n));
    put16(p + 6, 0);
    memcpy(p + 8, data, n);
    uint16_t c = csum_fold(csum_add(pseudo(src, dst, PROTO_UDP, (uint16_t)(8 + n)), p, 8 + n));
    put16(p + 6, c ? c : 0xffff);
    return ip_send(src, dst, PROTO_UDP, txbuf, 8 + n);
}

int udp_open(uint16_t port)
{
    LOCK();
    int r = E_NOMEM;
    for (int i = 0; i < UDP_SOCKS; i++)
        if (udps[i].used && port && udps[i].port == port) {
            UNLOCK();
            return E_BUSY;
        }
    for (int i = 0; i < UDP_SOCKS; i++)
        if (!udps[i].used) {
            struct udp_dgram *q = kmalloc(sizeof *q * UDP_QUEUE);
            if (!q)
                break;
            udps[i] = (struct udp_sock){ true, false, port ? port : ephemeral(), q, 0, 0 };
            r = i;
            break;
        }
    UNLOCK();
    return r;
}

static struct udp_sock *udp_get(int h)
{
    return h >= 0 && h < UDP_SOCKS && udps[h].used ? &udps[h] : NULL;
}

int udp_send(int h, uint32_t ip, uint16_t port, const void *data, size_t n)
{
    LOCK();
    struct udp_sock *u = udp_get(h);
    int r = !u ? E_INVAL : !cfg.ip ? E_NETDOWN : udp_out(cfg.ip, u->port, ip, port, data, n);
    UNLOCK();
    return r < 0 ? r : (int)n;
}

int udp_recv(int h, void *buf, size_t cap, uint32_t *ip, uint16_t *port)
{
    LOCK();
    struct udp_sock *u = udp_get(h);
    int r;
    if (!u)
        r = E_INVAL;
    else if (!u->count)
        r = E_AGAIN;
    else {
        struct udp_dgram *d = &u->q[u->head];
        size_t n = d->len < cap ? d->len : cap;
        memcpy(buf, d->data, n);
        if (ip) *ip = d->ip;
        if (port) *port = d->port;
        u->head = (u->head + 1) % UDP_QUEUE;
        u->count--;
        r = (int)n;
    }
    UNLOCK();
    return r;
}

void udp_close(int h)
{
    LOCK();
    struct udp_sock *u = udp_get(h);
    if (u) {
        kfree(u->q);
        memset(u, 0, sizeof *u);
    }
    UNLOCK();
}

/* ---- DHCP (RFC 2131) ----------------------------------------------------- */
enum { DH_OFF, DH_INIT, DH_SELECTING, DH_REQUESTING, DH_BOUND, DH_RENEWING, DH_REBINDING };
static int dh_state;
static uint32_t dh_xid, dh_offer, dh_server;
static uint64_t dh_next, dh_t1, dh_t2, dh_end, dh_start;
static int dh_tries;

static void dhcp_send(int type)
{
    uint8_t m[300];
    memset(m, 0, sizeof m);
    m[0] = 1;                           /* BOOTREQUEST */
    m[1] = 1;
    m[2] = 6;
    put32(m + 4, dh_xid);
    put16(m + 8, (uint16_t)((NOW() - dh_start) / 1000000));
    bool renewing = dh_state == DH_RENEWING || dh_state == DH_REBINDING;
    if (renewing)
        put32(m + 12, cfg.ip);          /* ciaddr */
    else
        put16(m + 10, 0x8000);          /* broadcast the reply: we have no address */
    memcpy(m + 28, nif->mac, 6);
    put32(m + 236, 0x63825363);         /* magic cookie */
    uint8_t *o = m + 240;
    *o++ = 53; *o++ = 1; *o++ = (uint8_t)type;
    *o++ = 61; *o++ = 7; *o++ = 1; memcpy(o, nif->mac, 6); o += 6;
    if (type == 3 && !renewing) {       /* REQUEST after an OFFER */
        *o++ = 50; *o++ = 4; put32(o, dh_offer); o += 4;
        *o++ = 54; *o++ = 4; put32(o, dh_server); o += 4;
    }
    *o++ = 12; *o++ = 8; memcpy(o, "ninefold", 8); o += 8;
    *o++ = 55; *o++ = 4; *o++ = 1; *o++ = 3; *o++ = 6; *o++ = 51;
    *o++ = 255;
    uint32_t src = renewing ? cfg.ip : 0, dst = dh_state == DH_RENEWING ? dh_server : 0xffffffff;
    udp_out(src, DHCP_CLIENT, dst, 67, m, sizeof m);
}

static void dhcp_restart(void)
{
    if (!manual)
        cfg = (struct net_config){ 0 };
    dh_state = DH_INIT;
    dh_next = NOW();
    dh_tries = 0;
}

static uint64_t backoff(int tries)
{
    int s = tries < 4 ? 2 << tries : 32;    /* 2, 4, 8, 16, 32 s */
    return (uint64_t)s * 1000000;
}

static void dhcp_timers(void)
{
    uint64_t now = NOW();
    switch (dh_state) {
    case DH_INIT:
        if (now < dh_next)
            return;
        dh_xid = rnd();
        dh_start = now;
        dh_state = DH_SELECTING;
        dh_tries = 0;
        dhcp_send(1);                       /* DISCOVER */
        dh_next = now + backoff(0);
        return;
    case DH_SELECTING:
    case DH_REQUESTING:
        if (now < dh_next)
            return;
        if (++dh_tries > 4) {               /* start over */
            dh_state = DH_INIT;
            dh_next = now + 4000000;
            return;
        }
        dhcp_send(dh_state == DH_SELECTING ? 1 : 3);
        dh_next = now + backoff(dh_tries);
        return;
    case DH_BOUND:
        if (now >= dh_t1) {
            dh_state = DH_RENEWING;
            dh_xid = rnd();
            dhcp_send(3);
            dh_next = now + 60000000;
        }
        return;
    case DH_RENEWING:
    case DH_REBINDING:
        if (now >= dh_end) {
            kprintf("net: DHCP lease ran out\n");
            dhcp_restart();
            return;
        }
        if (dh_state == DH_RENEWING && now >= dh_t2)
            dh_state = DH_REBINDING;
        if (now >= dh_next) {
            dhcp_send(3);
            dh_next = now + 60000000;
        }
        return;
    }
}

static void dhcp_input(const uint8_t *m, size_t len)
{
    if (dh_state == DH_OFF || dh_state == DH_BOUND || len < 240 || m[0] != 2 || get32(m + 4) != dh_xid
        || memcmp(m + 28, nif->mac, 6) || get32(m + 236) != 0x63825363)
        return;
    int type = 0;
    uint32_t mask = 0, gw = 0, dns = 0, server = 0, lease = 0, t1 = 0, t2 = 0;
    for (size_t i = 240; i < len;) {
        uint8_t code = m[i];
        if (code == 255)
            break;
        if (code == 0) {
            i++;
            continue;
        }
        if (i + 2 > len || i + 2 + m[i + 1] > len)
            break;
        const uint8_t *v = m + i + 2;
        uint8_t n = m[i + 1];
        switch (code) {
        case 53: if (n >= 1) type = v[0]; break;
        case 1:  if (n >= 4) mask = get32(v); break;
        case 3:  if (n >= 4) gw = get32(v); break;
        case 6:  if (n >= 4) dns = get32(v); break;
        case 54: if (n >= 4) server = get32(v); break;
        case 51: if (n >= 4) lease = get32(v); break;
        case 58: if (n >= 4) t1 = get32(v); break;
        case 59: if (n >= 4) t2 = get32(v); break;
        }
        i += 2 + n;
    }
    uint32_t yi = get32(m + 16);
    uint64_t now = NOW();
    if (type == 2 && dh_state == DH_SELECTING && yi) {            /* OFFER */
        dh_offer = yi;
        dh_server = server;
        dh_state = DH_REQUESTING;
        dh_tries = 0;
        dhcp_send(3);
        dh_next = now + backoff(0);
    } else if (type == 5 && yi) {                                 /* ACK */
        if (!lease)
            lease = 86400;
        bool was = cfg.ip == yi;
        cfg.ip = yi;
        cfg.mask = mask ? mask : 0xffffff00;
        cfg.gw = gw;
        cfg.dns = dns;
        cfg.dhcp = true;
        cfg.server = dh_server = server ? server : dh_server;
        cfg.lease_s = lease;
        dh_state = DH_BOUND;
        uint64_t l = (uint64_t)lease * 1000000;
        dh_end = now + l;
        dh_t1 = now + (t1 ? (uint64_t)t1 * 1000000 : l / 2);
        dh_t2 = now + (t2 ? (uint64_t)t2 * 1000000 : l / 8 * 7);
        if (!was) {
            char a[16], g[16], d[16];
            net_format_ip(cfg.ip, a, sizeof a);
            net_format_ip(cfg.gw, g, sizeof g);
            net_format_ip(cfg.dns, d, sizeof d);
            kprintf("net: %s: address %s from DHCP, router %s, DNS %s, lease %us\n",
                    nif->name, a, g, d, lease);
        }
    } else if (type == 6) {                                       /* NAK */
        kprintf("net: DHCP refused; asking again\n");
        dhcp_restart();
    }
}

/* ---- DNS (RFC 1035) ------------------------------------------------------ */
#define DNS_CACHE 16
#define DNS_PENDING 4
static struct { char name[64]; uint32_t ip; uint64_t expires; bool negative; } dcache[DNS_CACHE];
static struct { char name[64]; uint16_t id; uint64_t next; int tries; bool used; } dq[DNS_PENDING];

static bool name_eq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y)
            return false;
    }
    return !*a && !*b;
}

static void dns_query_send(int i)
{
    uint8_t m[300];
    memset(m, 0, 12);
    put16(m, dq[i].id);
    put16(m + 2, 0x0100);                   /* recursion desired */
    put16(m + 4, 1);
    size_t o = 12;
    const char *s = dq[i].name;
    while (*s) {
        const char *dot = s;
        while (*dot && *dot != '.')
            dot++;
        size_t n = (size_t)(dot - s);
        if (n == 0 || n > 63 || o + n + 6 > sizeof m)
            break;
        m[o++] = (uint8_t)n;
        memcpy(m + o, s, n);
        o += n;
        s = *dot ? dot + 1 : dot;
    }
    m[o++] = 0;
    put16(m + o, 1);                        /* A */
    put16(m + o + 2, 1);                    /* IN */
    o += 4;
    if (!dns_port)
        dns_port = ephemeral();
    udp_out(cfg.ip, dns_port, cfg.dns, net_dns_port, m, o);
    dq[i].next = NOW() + 2000000;
    dq[i].tries++;
}

static void dns_remember(const char *name, uint32_t ip, uint32_t ttl, bool negative)
{
    int slot = 0;
    for (int i = 0; i < DNS_CACHE; i++) {
        if (name_eq(dcache[i].name, name)) {
            slot = i;
            break;
        }
        if (dcache[i].expires < dcache[slot].expires)
            slot = i;
    }
    if (ttl < 10)
        ttl = 10;
    if (ttl > 86400)
        ttl = 86400;
    ksnprintf(dcache[slot].name, sizeof dcache[slot].name, "%s", name);
    dcache[slot].ip = ip;
    dcache[slot].negative = negative;
    dcache[slot].expires = NOW() + (uint64_t)ttl * 1000000;
}

/* Skip a (possibly compressed) name; returns the offset after it, or 0. */
static size_t skip_name(const uint8_t *m, size_t len, size_t o)
{
    while (o < len) {
        uint8_t n = m[o];
        if (n == 0)
            return o + 1;
        if ((n & 0xc0) == 0xc0)
            return o + 2 <= len ? o + 2 : 0;
        if (n & 0xc0)
            return 0;
        o += 1 + n;
    }
    return 0;
}

static void dns_input(uint32_t src, const uint8_t *m, size_t len)
{
    if (len < 12 || src != cfg.dns || !(get16(m + 2) & 0x8000))
        return;
    uint16_t id = get16(m);
    int i;
    for (i = 0; i < DNS_PENDING; i++)
        if (dq[i].used && dq[i].id == id)
            break;
    if (i == DNS_PENDING)
        return;
    int rcode = get16(m + 2) & 15;
    uint16_t qd = get16(m + 4), an = get16(m + 6);
    size_t o = 12;
    for (int q = 0; q < qd && o; q++) {
        o = skip_name(m, len, o);
        o = o && o + 4 <= len ? o + 4 : 0;
    }
    uint32_t ip = 0, ttl = 300;
    for (int a = 0; a < an && o && !ip; a++) {
        o = skip_name(m, len, o);
        if (!o || o + 10 > len)
            break;
        uint16_t type = get16(m + o), cls = get16(m + o + 2), rdlen = get16(m + o + 8);
        uint32_t t = get32(m + o + 4);
        if (o + 10 + rdlen > len)
            break;
        if (type == 1 && cls == 1 && rdlen == 4) {      /* CNAMEs come first; take the first A */
            ip = get32(m + o + 10);
            ttl = t;
        }
        o += 10 + rdlen;
    }
    if (ip)
        dns_remember(dq[i].name, ip, ttl, false);
    else if (rcode == 3 || rcode == 0)
        dns_remember(dq[i].name, 0, 60, true);          /* no such name (or no address) */
    else
        return;                                         /* server failure: let it retry */
    dq[i].used = false;
}

static void dns_timers(void)
{
    uint64_t now = NOW();
    for (int i = 0; i < DNS_PENDING; i++) {
        if (!dq[i].used || now < dq[i].next)
            continue;
        if (dq[i].tries >= 4)
            dq[i].used = false;             /* dns_lookup reports the time-out */
        else
            dns_query_send(i);
    }
}

bool net_parse_ip(const char *s, uint32_t *ip)
{
    uint32_t v = 0;
    for (int part = 0; part < 4; part++) {
        if (*s < '0' || *s > '9')
            return false;
        uint32_t n = 0;
        int digits = 0;
        while (*s >= '0' && *s <= '9' && digits < 4) {
            n = n * 10 + (uint32_t)(*s++ - '0');
            digits++;
        }
        if (n > 255 || digits > 3)
            return false;
        v = v << 8 | n;
        if (part < 3 && *s++ != '.')
            return false;
    }
    if (*s)
        return false;
    *ip = v;
    return true;
}

void net_format_ip(uint32_t ip, char *buf, size_t n)
{
    ksnprintf(buf, n, "%u.%u.%u.%u", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255);
}

int dns_lookup(const char *name, uint32_t *ip)
{
    if (net_parse_ip(name, ip))
        return 0;
    if (!name[0] || strlen(name) >= 64)
        return E_INVAL;
    LOCK();
    int r;
    uint64_t now = NOW();
    for (int i = 0; i < DNS_CACHE; i++)
        if (dcache[i].name[0] && dcache[i].expires > now && name_eq(dcache[i].name, name)) {
            r = dcache[i].negative ? E_NOENT : 0;
            if (!r)
                *ip = dcache[i].ip;
            /* a pending query for it is finished */
            for (int j = 0; j < DNS_PENDING; j++)
                if (dq[j].used && name_eq(dq[j].name, name))
                    dq[j].used = false;
            UNLOCK();
            return r;
        }
    for (int i = 0; i < DNS_PENDING; i++)
        if (name_eq(dq[i].name, name)) {
            if (dq[i].used) {
                UNLOCK();
                return E_AGAIN;
            }
            if (dq[i].tries) {                  /* asked and gave up */
                dq[i].tries = 0;
                dq[i].name[0] = 0;
                UNLOCK();
                return E_TIMEOUT;
            }
        }
    if (!cfg.ip || !cfg.dns) {
        UNLOCK();
        return E_NETDOWN;
    }
    int slot = -1;
    for (int i = 0; i < DNS_PENDING && slot < 0; i++)
        if (!dq[i].used)
            slot = i;
    if (slot < 0) {
        UNLOCK();
        return E_AGAIN;                         /* all busy: ask again later */
    }
    ksnprintf(dq[slot].name, sizeof dq[slot].name, "%s", name);
    dq[slot].id = (uint16_t)rnd();
    dq[slot].tries = 0;
    dq[slot].used = true;
    dns_query_send(slot);
    UNLOCK();
    return E_AGAIN;
}

/* ---- TCP (RFC 793, 1122, 6298, 5681) ------------------------------------- */
#define TCBS 48
#define TCP_BUF 16384
#define TCP_MSL_US (2ull * 1000000)          /* TIME-WAIT lasts 2 MSL = 4 s */
#define RTO_MIN (200ull * 1000)
#define RTO_MAX (60ull * 1000000)
#define TCP_RETRIES 8
#define BACKLOG 8

enum { F_FIN = 1, F_SYN = 2, F_RST = 4, F_PSH = 8, F_ACK = 16 };

struct tcb {
    bool used, user_closed;
    enum tcp_state state;
    int error;
    uint16_t lport, rport;
    uint32_t rip;
    /* send */
    uint32_t iss, snd_una, snd_nxt, snd_wnd, snd_max;
    uint8_t *sbuf;                  /* bytes from snd_una on */
    size_t slen;                    /* bytes in sbuf */
    bool fin_queued, fin_sent;
    uint16_t mss;
    uint32_t cwnd, ssthresh;
    /* receive */
    uint32_t irs, rcv_nxt;
    uint8_t *rbuf;
    size_t rhead, rlen;
    bool eof;
    uint32_t adv_wnd;               /* the window we last advertised */
    /* data that came after a gap, already in rbuf past rlen: its ranges */
    struct { uint32_t start, end; } ooo[4];
    int nooo;
    /* timers */
    uint64_t rto, rto_at, tw_until, rtt_start;
    uint32_t rtt_seq;
    bool timing;
    int64_t srtt, rttvar;
    int retries;
    int dupacks;
    /* listening */
    int parent;
    int backlog[BACKLOG];
    int nbacklog;
};
static struct tcb tcbs[TCBS];

#define SEQ_LT(a, b)  ((int32_t)((a) - (b)) < 0)
#define SEQ_LEQ(a, b) ((int32_t)((a) - (b)) <= 0)

static const char *const state_names[] = { "CLOSED", "LISTEN", "SYN-SENT", "SYN-RECEIVED", "ESTABLISHED",
    "FIN-WAIT-1", "FIN-WAIT-2", "CLOSE-WAIT", "CLOSING", "LAST-ACK", "TIME-WAIT" };
const char *tcp_state_name(enum tcp_state s) { return (unsigned)s < 11 ? state_names[s] : "?"; }

static size_t rwin(struct tcb *t) { return TCP_BUF - t->rlen; }

static void tcp_segment(uint32_t src, uint32_t dst, uint16_t sport, uint16_t dport, uint32_t seq,
                        uint32_t ack, uint8_t flags, uint16_t wnd, const uint8_t *opt, size_t olen,
                        const uint8_t *data1, size_t n1, const uint8_t *data2, size_t n2)
{
    uint8_t *p = txbuf + ETH_HDR + IP_HDR;
    size_t hl = 20 + olen;
    put16(p, sport);
    put16(p + 2, dport);
    put32(p + 4, seq);
    put32(p + 8, ack);
    p[12] = (uint8_t)(hl / 4 << 4);
    p[13] = flags;
    put16(p + 14, wnd);
    put16(p + 16, 0);
    put16(p + 18, 0);
    if (olen)
        memcpy(p + 20, opt, olen);
    if (n1)
        memcpy(p + hl, data1, n1);
    if (n2)
        memcpy(p + hl + n1, data2, n2);
    size_t len = hl + n1 + n2;
    put16(p + 16, csum_fold(csum_add(pseudo(src, dst, PROTO_TCP, (uint16_t)len), p, len)));
    ip_send(src, dst, PROTO_TCP, txbuf, len);
}

static void tcp_send_rst(uint32_t to, uint16_t sport, uint16_t dport, uint32_t seq, uint32_t ack, bool with_ack)
{
    stats.tcp_resets++;
    tcp_segment(cfg.ip, to, sport, dport, seq, ack, (uint8_t)(F_RST | (with_ack ? F_ACK : 0)), 0, NULL, 0,
                NULL, 0, NULL, 0);
}

static void send_ctl(struct tcb *t, uint32_t seq, uint8_t flags)
{
    uint8_t opt[4];
    size_t olen = 0;
    if (flags & F_SYN) {
        opt[0] = 2;
        opt[1] = 4;
        put16(opt + 2, (uint16_t)(nif ? nif->mtu - 40 : 1460));
        olen = 4;
    }
    t->adv_wnd = (uint32_t)rwin(t);
    tcp_segment(cfg.ip, t->rip, t->lport, t->rport, seq, t->rcv_nxt, flags, (uint16_t)t->adv_wnd, opt, olen,
                NULL, 0, NULL, 0);
}

static void send_ack(struct tcb *t) { send_ctl(t, t->snd_nxt, F_ACK); }

static void arm_rto(struct tcb *t) { t->rto_at = NOW() + t->rto; }

/* Send what the windows allow: new data, then the FIN. */
static void tcp_output(struct tcb *t)
{
    if (t->state != TCP_ESTABLISHED && t->state != TCP_CLOSE_WAIT && t->state != TCP_FIN_WAIT_1
        && t->state != TCP_CLOSING && t->state != TCP_LAST_ACK)
        return;
    for (;;) {
        uint32_t sent = t->snd_nxt - t->snd_una;            /* includes a sent FIN */
        size_t data_sent = sent > t->slen ? t->slen : sent;
        size_t unsent = t->slen - data_sent;
        uint32_t wnd = t->snd_wnd < t->cwnd ? t->snd_wnd : t->cwnd;
        if (t->fin_sent && t->snd_nxt == t->snd_max)
            return;
        if (unsent) {
            if (sent >= wnd) {
                if (!t->snd_wnd && !t->rto_at)              /* zero window: probe later */
                    arm_rto(t);
                return;
            }
            size_t n = unsent;
            if (n > t->mss) n = t->mss;
            if (n > wnd - sent) n = wnd - sent;
            if (n < unsent && n < t->mss && sent)           /* Nagle-ish: wait for a full segment */
                return;
            size_t off = data_sent, first = n;
            /* sbuf is linear from snd_una */
            uint8_t flags = F_ACK | (n == unsent ? F_PSH : 0);
            t->adv_wnd = (uint32_t)rwin(t);
            tcp_segment(cfg.ip, t->rip, t->lport, t->rport, t->snd_nxt, t->rcv_nxt, flags, (uint16_t)t->adv_wnd,
                        NULL, 0, t->sbuf + off, first, NULL, 0);
            if (!t->timing) {
                t->timing = true;
                t->rtt_seq = t->snd_nxt;
                t->rtt_start = NOW();
            }
            t->snd_nxt += (uint32_t)n;
            if (SEQ_LT(t->snd_max, t->snd_nxt))
                t->snd_max = t->snd_nxt;
            if (!t->rto_at)
                arm_rto(t);
            continue;
        }
        if (t->fin_queued && (!t->fin_sent || t->snd_nxt != t->snd_max)) {
            send_ctl(t, t->snd_nxt, F_FIN | F_ACK);
            t->fin_sent = true;
            t->snd_nxt++;
            if (SEQ_LT(t->snd_max, t->snd_nxt))
                t->snd_max = t->snd_nxt;
            if (!t->rto_at)
                arm_rto(t);
        }
        return;
    }
}

static void tcb_free(struct tcb *t)
{
    kfree(t->sbuf);
    kfree(t->rbuf);
    memset(t, 0, sizeof *t);
}

/* The connection is over: free it if the user is done with it, else keep
 * it (CLOSED, with its error) until tcp_close. */
static void tcb_closed(struct tcb *t, int err)
{
    t->state = TCP_CLOSED;
    if (err && !t->error)
        t->error = err;
    t->rto_at = 0;
    if (t->user_closed)
        tcb_free(t);
}

static struct tcb *tcb_new(void)
{
    for (int i = 0; i < TCBS; i++)
        if (!tcbs[i].used) {
            struct tcb *t = &tcbs[i];
            memset(t, 0, sizeof *t);
            t->sbuf = kmalloc(TCP_BUF);
            t->rbuf = kmalloc(TCP_BUF);
            if (!t->sbuf || !t->rbuf) {
                kfree(t->sbuf);
                kfree(t->rbuf);
                t->sbuf = t->rbuf = NULL;
                return NULL;
            }
            t->used = true;
            t->parent = -1;
            t->mss = 536;
            t->rto = 1000000;
            t->iss = rnd();
            t->snd_una = t->snd_nxt = t->snd_max = t->iss;
            return t;
        }
    return NULL;
}

static void rtt_sample(struct tcb *t, uint64_t r)
{
    if (!t->srtt) {
        t->srtt = (int64_t)r;
        t->rttvar = (int64_t)r / 2;
    } else {
        int64_t d = t->srtt - (int64_t)r;
        t->rttvar = (3 * t->rttvar + (d < 0 ? -d : d)) / 4;
        t->srtt = (7 * t->srtt + (int64_t)r) / 8;
    }
    uint64_t rto = (uint64_t)(t->srtt + 4 * t->rttvar);
    t->rto = rto < RTO_MIN ? RTO_MIN : rto > RTO_MAX ? RTO_MAX : rto;
}

static void parse_opts(struct tcb *t, const uint8_t *o, size_t n)
{
    for (size_t i = 0; i < n;) {
        if (o[i] == 0)
            break;
        if (o[i] == 1) {
            i++;
            continue;
        }
        if (i + 1 >= n || o[i + 1] < 2 || i + o[i + 1] > n)
            break;
        if (o[i] == 2 && o[i + 1] == 4) {
            uint16_t m = get16(o + i + 2);
            t->mss = m < 64 ? 64 : m > (nif ? nif->mtu - 40 : 1460) ? (uint16_t)(nif ? nif->mtu - 40 : 1460) : m;
        }
        i += o[i + 1];
    }
}

static void established(struct tcb *t)
{
    t->state = TCP_ESTABLISHED;
    t->cwnd = 4u * t->mss;          /* RFC 6928's initial window, smaller */
    t->ssthresh = 65535;
}

static void tcp_input(uint32_t src, uint32_t dst, const uint8_t *p, size_t len)
{
    if (len < 20)
        return;
    size_t hl = (size_t)(p[12] >> 4) * 4;
    if (hl < 20 || hl > len || csum_fold(csum_add(pseudo(src, dst, PROTO_TCP, (uint16_t)len), p, len))) {
        stats.rx_bad++;
        return;
    }
    uint16_t sport = get16(p), dport = get16(p + 2);
    uint32_t seq = get32(p + 4), ack = get32(p + 8);
    uint8_t flags = p[13];
    uint16_t wnd = get16(p + 14);
    const uint8_t *data = p + hl;
    size_t dlen = len - hl;

    struct tcb *t = NULL, *lis = NULL;
    for (int i = 0; i < TCBS; i++) {
        struct tcb *c = &tcbs[i];
        if (!c->used || c->lport != dport)
            continue;
        if (c->state == TCP_LISTEN)
            lis = c;
        else if (c->state != TCP_CLOSED && c->rip == src && c->rport == sport)
            t = c;
    }
    if (!t && lis && (flags & (F_SYN | F_ACK | F_RST)) == F_SYN) {      /* a new connection */
        if (lis->nbacklog == BACKLOG || !(t = tcb_new()))
            return;                                 /* full: the peer will retry */
        t->lport = dport;
        t->rport = sport;
        t->rip = src;
        t->irs = seq;
        t->rcv_nxt = seq + 1;
        t->snd_wnd = wnd;
        t->parent = (int)(lis - tcbs);
        parse_opts(t, p + 20, hl - 20);
        t->state = TCP_SYN_RCVD;
        send_ctl(t, t->iss, F_SYN | F_ACK);
        t->snd_nxt = t->snd_max = t->iss + 1;
        arm_rto(t);
        return;
    }
    if (!t) {                                       /* nobody: reset (RFC 793 p. 65) */
        if (flags & F_RST)
            return;
        if (flags & F_ACK)
            tcp_send_rst(src, dport, sport, ack, 0, false);
        else
            tcp_send_rst(src, dport, sport, 0, seq + (uint32_t)dlen + ((flags & F_SYN) ? 1 : 0) + ((flags & F_FIN) ? 1 : 0), true);
        return;
    }

    if (t->state == TCP_SYN_SENT) {
        if ((flags & F_ACK) && (SEQ_LEQ(ack, t->iss) || SEQ_LT(t->snd_max, ack))) {
            if (!(flags & F_RST))
                tcp_send_rst(src, dport, sport, ack, 0, false);
            return;
        }
        if (flags & F_RST) {
            if (flags & F_ACK)
                tcb_closed(t, E_CONNREFUSED);
            return;
        }
        if (!(flags & F_SYN))
            return;
        t->irs = seq;
        t->rcv_nxt = seq + 1;
        parse_opts(t, p + 20, hl - 20);
        if (flags & F_ACK) {
            t->snd_una = ack;
            t->snd_wnd = wnd;
            t->rto_at = 0;
            t->retries = 0;
            established(t);
            if (t->timing) {
                rtt_sample(t, NOW() - t->rtt_start);
                t->timing = false;
            }
            send_ack(t);
            tcp_output(t);
        } else {                                    /* simultaneous open */
            t->state = TCP_SYN_RCVD;
            send_ctl(t, t->iss, F_SYN | F_ACK);
        }
        return;
    }

    /* the sequence check (RFC 793 p. 69), simplified: segments that start
     * in the window, or are an exact duplicate of what came before */
    uint32_t seglen = (uint32_t)dlen + ((flags & F_SYN) ? 1 : 0) + ((flags & F_FIN) ? 1 : 0);
    uint32_t window = (uint32_t)rwin(t);
    bool acceptable = seglen == 0
        ? (window == 0 ? seq == t->rcv_nxt : SEQ_LEQ(t->rcv_nxt, seq) && SEQ_LT(seq, t->rcv_nxt + window))
          || seq == t->rcv_nxt
        : (window > 0 && ((SEQ_LEQ(t->rcv_nxt, seq) && SEQ_LT(seq, t->rcv_nxt + window))
                          || (SEQ_LT(seq, t->rcv_nxt) && SEQ_LT(t->rcv_nxt, seq + seglen))));
    if (!acceptable) {
        if (!(flags & F_RST))
            send_ack(t);
        return;
    }
    if (flags & F_RST) {
        if (t->state == TCP_SYN_RCVD && t->parent >= 0)
            tcb_free(t);                            /* a half-open from LISTEN: forget it */
        else
            tcb_closed(t, t->state == TCP_SYN_RCVD ? E_CONNREFUSED : E_CONNRESET);
        return;
    }
    if (flags & F_SYN) {                            /* a SYN in the window: reset (RFC 793) */
        tcp_send_rst(src, dport, sport, t->snd_nxt, 0, false);
        tcb_closed(t, E_CONNRESET);
        return;
    }
    if (!(flags & F_ACK))
        return;

    /* ACK */
    if (t->state == TCP_SYN_RCVD) {
        if (SEQ_LT(ack, t->snd_una) || SEQ_LT(t->snd_max, ack)) {
            tcp_send_rst(src, dport, sport, ack, 0, false);
            return;
        }
        established(t);
        t->snd_wnd = wnd;
        if (t->parent >= 0) {
            struct tcb *l = &tcbs[t->parent];
            if (l->used && l->state == TCP_LISTEN && l->nbacklog < BACKLOG)
                l->backlog[l->nbacklog++] = (int)(t - tcbs);
            else {
                tcp_send_rst(src, dport, sport, ack, 0, false);
                tcb_free(t);
                return;
            }
        }
    }
    bool dup = ack == t->snd_una && !dlen && !(flags & F_FIN) && t->snd_una != t->snd_max && wnd == t->snd_wnd
               && t->slen;
    if (SEQ_LT(t->snd_una, ack) && SEQ_LEQ(ack, t->snd_max)) {
        uint32_t acked = ack - t->snd_una;
        uint32_t data_acked = acked;
        if (t->fin_sent && ack == t->snd_max)
            data_acked--;                           /* the FIN's sequence number */
        if (data_acked > t->slen)
            data_acked = (uint32_t)t->slen;
        memmove(t->sbuf, t->sbuf + data_acked, t->slen - data_acked);
        t->slen -= data_acked;
        t->snd_una = ack;
        if (SEQ_LT(t->snd_nxt, ack))
            t->snd_nxt = ack;
        if (t->timing && SEQ_LT(t->rtt_seq, ack)) {
            rtt_sample(t, NOW() - t->rtt_start);
            t->timing = false;
        }
        t->retries = 0;
        t->rto_at = t->snd_una == t->snd_max ? 0 : NOW() + t->rto;
        /* slow start, then congestion avoidance */
        if (t->cwnd < t->ssthresh)
            t->cwnd += t->mss;
        else
            t->cwnd += (uint32_t)t->mss * t->mss / (t->cwnd ? t->cwnd : 1) + 1;
        if (t->cwnd > 65535 * 4)
            t->cwnd = 65535 * 4;
    }
    /* fast retransmit (RFC 5681): the third duplicate ACK resends the
     * first unacknowledged segment */
    if (dup) {
        if (++t->dupacks == 3) {
            uint32_t flight = t->snd_max - t->snd_una;
            t->ssthresh = flight / 2 > 2u * t->mss ? flight / 2 : 2u * t->mss;
            t->cwnd = t->ssthresh;
            size_t n = t->slen < t->mss ? t->slen : t->mss;
            stats.tcp_retransmits++;
            t->timing = false;
            t->adv_wnd = (uint32_t)rwin(t);
            tcp_segment(cfg.ip, t->rip, t->lport, t->rport, t->snd_una, t->rcv_nxt, F_ACK, (uint16_t)t->adv_wnd,
                        NULL, 0, t->sbuf, n, NULL, 0);
            arm_rto(t);
        }
    } else
        t->dupacks = 0;
    if (SEQ_LEQ(t->snd_una, ack))
        t->snd_wnd = wnd;
    bool fin_acked = t->fin_sent && t->snd_una == t->snd_max;
    switch (t->state) {
    case TCP_FIN_WAIT_1: if (fin_acked) t->state = TCP_FIN_WAIT_2; break;
    case TCP_CLOSING:
        if (fin_acked) {
            t->state = TCP_TIME_WAIT;
            t->tw_until = NOW() + 2 * TCP_MSL_US;
        }
        break;
    case TCP_LAST_ACK:
        if (fin_acked) {
            tcb_closed(t, 0);
            return;
        }
        break;
    default: break;
    }

    /* data */
    bool ack_now = false;
    if (dlen && (t->state == TCP_ESTABLISHED || t->state == TCP_FIN_WAIT_1 || t->state == TCP_FIN_WAIT_2)) {
        size_t skip = SEQ_LT(seq, t->rcv_nxt) ? t->rcv_nxt - seq : 0;   /* already had these */
        if (skip < dlen && seq + (uint32_t)skip == t->rcv_nxt) {
            size_t n = dlen - skip;
            if (n > rwin(t))
                n = rwin(t);
            for (size_t i = 0; i < n; i++)
                t->rbuf[(t->rhead + t->rlen + i) % TCP_BUF] = data[skip + i];
            t->rlen += n;
            t->rcv_nxt += (uint32_t)n;
            if (n < dlen - skip)
                flags &= (uint8_t)~F_FIN;           /* the FIN is beyond what we kept */
            /* the gap may be filled: take what came early */
            for (bool more = true; more;) {
                more = false;
                for (int i = 0; i < t->nooo; i++) {
                    if (SEQ_LT(t->rcv_nxt, t->ooo[i].start))
                        continue;
                    if (SEQ_LT(t->rcv_nxt, t->ooo[i].end)) {
                        uint32_t add = t->ooo[i].end - t->rcv_nxt;
                        t->rlen += add;
                        t->rcv_nxt += add;
                    }
                    t->ooo[i] = t->ooo[--t->nooo];
                    more = true;
                    break;
                }
            }
        } else if (skip == 0) {
            /* after a gap: keep it in its place in rbuf, if it fits the window */
            uint32_t off = seq - t->rcv_nxt;
            size_t win = rwin(t), n = dlen;
            if (off < win) {
                if (off + n > win)
                    n = win - off;
                for (size_t i = 0; i < n; i++)
                    t->rbuf[(t->rhead + t->rlen + off + i) % TCP_BUF] = data[i];
                uint32_t a = seq, b = seq + (uint32_t)n;
                for (int i = 0; i < t->nooo;) {         /* merge with overlapping ranges */
                    if (SEQ_LEQ(t->ooo[i].start, b) && SEQ_LEQ(a, t->ooo[i].end)) {
                        if (SEQ_LT(t->ooo[i].start, a)) a = t->ooo[i].start;
                        if (SEQ_LT(b, t->ooo[i].end)) b = t->ooo[i].end;
                        t->ooo[i] = t->ooo[--t->nooo];
                    } else
                        i++;
                }
                if (t->nooo < 4) {
                    t->ooo[t->nooo].start = a;
                    t->ooo[t->nooo].end = b;
                    t->nooo++;
                }
            }
            flags &= (uint8_t)~F_FIN;               /* a FIN after a gap comes again */
        } else
            flags &= (uint8_t)~F_FIN;
        ack_now = true;
    }
    if ((flags & F_FIN) && seq + (uint32_t)dlen == t->rcv_nxt) {
        t->rcv_nxt++;
        t->eof = true;
        ack_now = true;
        switch (t->state) {
        case TCP_SYN_RCVD:
        case TCP_ESTABLISHED: t->state = TCP_CLOSE_WAIT; break;
        case TCP_FIN_WAIT_1:
            if (fin_acked) {
                t->state = TCP_TIME_WAIT;
                t->tw_until = NOW() + 2 * TCP_MSL_US;
            } else
                t->state = TCP_CLOSING;
            break;
        case TCP_FIN_WAIT_2:
            t->state = TCP_TIME_WAIT;
            t->tw_until = NOW() + 2 * TCP_MSL_US;
            break;
        default: break;
        }
    }
    if (ack_now)
        send_ack(t);
    tcp_output(t);
}

static void tcp_timers(void)
{
    uint64_t now = NOW();
    for (int i = 0; i < TCBS; i++) {
        struct tcb *t = &tcbs[i];
        if (!t->used)
            continue;
        if (t->state == TCP_TIME_WAIT) {
            if (now >= t->tw_until)
                tcb_closed(t, 0);
            continue;
        }
        if (!t->rto_at || now < t->rto_at)
            continue;
        if (++t->retries > TCP_RETRIES) {
            kprintf("net: TCP to port %u: no answer, giving up\n", t->rport);
            tcp_send_rst(t->rip, t->lport, t->rport, t->snd_nxt, 0, false);
            if (t->state == TCP_SYN_RCVD && t->parent >= 0)
                tcb_free(t);
            else
                tcb_closed(t, t->state == TCP_SYN_SENT ? E_HOSTUNREACH : E_TIMEOUT);
            continue;
        }
        stats.tcp_retransmits++;
        t->timing = false;                          /* Karn: no samples from retransmissions */
        t->rto = t->rto * 2 > RTO_MAX ? RTO_MAX : t->rto * 2;
        t->ssthresh = (t->snd_nxt - t->snd_una) / 2 > 2u * t->mss ? (t->snd_nxt - t->snd_una) / 2 : 2u * t->mss;
        t->cwnd = t->mss;
        arm_rto(t);
        if (t->state == TCP_SYN_SENT) {
            send_ctl(t, t->iss, F_SYN);
            continue;
        }
        if (t->state == TCP_SYN_RCVD) {
            send_ctl(t, t->iss, F_SYN | F_ACK);
            continue;
        }
        if (!t->snd_wnd && t->slen && t->snd_una == t->snd_nxt) {  /* zero-window probe */
            t->adv_wnd = (uint32_t)rwin(t);
            tcp_segment(cfg.ip, t->rip, t->lport, t->rport, t->snd_una, t->rcv_nxt, F_ACK, (uint16_t)t->adv_wnd,
                        NULL, 0, t->sbuf, 1, NULL, 0);
            continue;
        }
        /* go back to the first unacknowledged byte */
        t->snd_nxt = t->snd_una;
        if (t->fin_sent && t->slen == 0) {
            send_ctl(t, t->snd_nxt, F_FIN | F_ACK);
            t->snd_nxt++;
            continue;
        }
        t->fin_sent = false;                        /* tcp_output sends it again after the data */
        tcp_output(t);
    }
}

static struct tcb *tcb_get(int h)
{
    return h >= 0 && h < TCBS && tcbs[h].used && !tcbs[h].user_closed ? &tcbs[h] : NULL;
}

int tcp_connect(uint32_t ip, uint16_t port)
{
    LOCK();
    if (!cfg.ip) {
        UNLOCK();
        return E_NETDOWN;
    }
    struct tcb *t = tcb_new();
    if (!t) {
        UNLOCK();
        return E_NOMEM;
    }
    t->lport = ephemeral();
    t->rport = port;
    t->rip = ip;
    t->state = TCP_SYN_SENT;
    t->snd_wnd = 1;
    send_ctl(t, t->iss, F_SYN);
    t->snd_nxt = t->snd_max = t->iss + 1;
    t->timing = true;
    t->rtt_seq = t->iss;
    t->rtt_start = NOW();
    arm_rto(t);
    int h = (int)(t - tcbs);
    UNLOCK();
    return h;
}

int tcp_listen(uint16_t port)
{
    LOCK();
    for (int i = 0; i < TCBS; i++)
        if (tcbs[i].used && tcbs[i].state == TCP_LISTEN && tcbs[i].lport == port) {
            UNLOCK();
            return E_BUSY;
        }
    struct tcb *t = tcb_new();
    if (!t) {
        UNLOCK();
        return E_NOMEM;
    }
    t->lport = port;
    t->state = TCP_LISTEN;
    int h = (int)(t - tcbs);
    UNLOCK();
    return h;
}

int tcp_accept(int listener)
{
    LOCK();
    struct tcb *l = tcb_get(listener);
    int r;
    if (!l || l->state != TCP_LISTEN)
        r = E_INVAL;
    else if (!l->nbacklog)
        r = E_AGAIN;
    else {
        r = l->backlog[0];
        memmove(l->backlog, l->backlog + 1, sizeof l->backlog[0] * (size_t)--l->nbacklog);
        tcbs[r].parent = -1;
    }
    UNLOCK();
    return r;
}

int tcp_send(int h, const void *data, size_t n)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    int r;
    if (!t)
        r = E_INVAL;
    else if (t->state == TCP_SYN_SENT || t->state == TCP_SYN_RCVD)
        r = E_AGAIN;
    else if (t->state != TCP_ESTABLISHED && t->state != TCP_CLOSE_WAIT)
        r = t->error ? t->error : E_NOTCONN;
    else if (t->fin_queued)
        r = E_PIPE;
    else {
        size_t room = TCP_BUF - t->slen;
        if (n > room)
            n = room;
        if (!n)
            r = E_AGAIN;
        else {
            memcpy(t->sbuf + t->slen, data, n);
            t->slen += n;
            tcp_output(t);
            r = (int)n;
        }
    }
    UNLOCK();
    return r;
}

int tcp_recv(int h, void *buf, size_t cap)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    int r;
    if (!t)
        r = E_INVAL;
    else if (t->rlen) {
        size_t n = t->rlen < cap ? t->rlen : cap;
        uint8_t *b = buf;
        for (size_t i = 0; i < n; i++)
            b[i] = t->rbuf[(t->rhead + i) % TCP_BUF];
        t->rhead = (t->rhead + n) % TCP_BUF;
        t->rlen -= n;
        /* tell the peer the window opened, if it had nearly closed */
        if (t->state != TCP_CLOSED && t->adv_wnd < TCP_BUF / 4 && rwin(t) >= TCP_BUF / 2)
            send_ack(t);
        r = (int)n;
    } else if (t->eof)
        r = 0;
    else if (t->state == TCP_CLOSED)
        r = t->error ? t->error : 0;
    else
        r = E_AGAIN;
    UNLOCK();
    return r;
}

/* send our FIN (after what is queued) */
static void fin(struct tcb *t)
{
    switch (t->state) {
    case TCP_SYN_RCVD:
    case TCP_ESTABLISHED:
        t->fin_queued = true;
        t->state = TCP_FIN_WAIT_1;
        tcp_output(t);
        break;
    case TCP_CLOSE_WAIT:
        t->fin_queued = true;
        t->state = TCP_LAST_ACK;
        tcp_output(t);
        break;
    default:
        break;
    }
}

int tcp_close(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    if (!t) {
        UNLOCK();
        return E_INVAL;
    }
    t->user_closed = true;
    switch (t->state) {
    case TCP_LISTEN:
        for (int i = 0; i < t->nbacklog; i++) {     /* connections never accepted */
            struct tcb *c = &tcbs[t->backlog[i]];
            tcp_send_rst(c->rip, c->lport, c->rport, c->snd_nxt, 0, false);
            tcb_free(c);
        }
        for (int i = 0; i < TCBS; i++)              /* and half-open ones */
            if (tcbs[i].used && tcbs[i].parent == h && tcbs[i].state == TCP_SYN_RCVD)
                tcb_free(&tcbs[i]);
        tcb_free(t);
        break;
    case TCP_CLOSED:
        tcb_free(t);
        break;
    case TCP_SYN_SENT:
        tcb_free(t);
        break;
    default:
        fin(t);
        break;
    }
    UNLOCK();
    return 0;
}

int tcp_shutdown(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    if (!t) {
        UNLOCK();
        return E_INVAL;
    }
    fin(t);
    UNLOCK();
    return 0;
}

void tcp_abort(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    if (t) {
        if (t->state != TCP_CLOSED && t->state != TCP_LISTEN && t->state != TCP_TIME_WAIT)
            tcp_send_rst(t->rip, t->lport, t->rport, t->snd_nxt, 0, false);
        t->user_closed = true;
        UNLOCK();
        tcp_close(h);                       /* frees listeners' children too */
        LOCK();
        if (tcbs[h].used && tcbs[h].user_closed)
            tcb_free(&tcbs[h]);
    }
    UNLOCK();
}

enum tcp_state tcp_state(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    enum tcp_state s = t ? t->state : TCP_CLOSED;
    UNLOCK();
    return s;
}

int tcp_error(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    int e = t ? t->error : E_INVAL;
    UNLOCK();
    return e;
}

size_t tcp_unsent(int h)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    size_t n = t ? t->slen + (t->fin_queued && t->snd_una != t->snd_max ? 1 : 0) : 0;
    UNLOCK();
    return n;
}

void tcp_debug(int h)
{
    LOCK();
    struct tcb *t = h >= 0 && h < TCBS ? &tcbs[h] : NULL;
    if (t && t->used)
        kprintf("net: tcp %d: %s una %u nxt %u max %u slen %u fin %d/%d wnd %u cwnd %u | rcv_nxt %u rlen %u eof %d | "
                "rto %lu ms at %ld ms retries %d\n", h, tcp_state_name(t->state), t->snd_una - t->iss,
                t->snd_nxt - t->iss, t->snd_max - t->iss, (unsigned)t->slen, t->fin_queued, t->fin_sent, t->snd_wnd,
                t->cwnd, t->rcv_nxt - t->irs, (unsigned)t->rlen, t->eof, (unsigned long)(t->rto / 1000),
                t->rto_at ? (long)((int64_t)(t->rto_at - NOW()) / 1000) : -1L, t->retries);
    UNLOCK();
}

bool tcp_peer(int h, uint32_t *ip, uint16_t *port)
{
    LOCK();
    struct tcb *t = tcb_get(h);
    if (t) {
        if (ip) *ip = t->rip;
        if (port) *port = t->rport;
    }
    UNLOCK();
    return t != NULL;
}

/* ---- the interface ------------------------------------------------------- */
void net_attach(struct netif *n)
{
    LOCK();
    nif = n;
    if (!nif->mtu)
        nif->mtu = 1500;
    rnd_state ^= (uint32_t)n->mac[2] << 24 | (uint32_t)n->mac[3] << 16 | (uint32_t)n->mac[4] << 8 | n->mac[5];
    next_port = (uint16_t)(49152 + rnd() % 10000);
    ip_id = (uint16_t)rnd();
    if (!manual)
        dhcp_restart();
    kprintf("net: %s: %02x:%02x:%02x:%02x:%02x:%02x%s\n", n->name, n->mac[0], n->mac[1], n->mac[2],
            n->mac[3], n->mac[4], n->mac[5], manual ? "" : ", asking DHCP for an address");
    UNLOCK();
}

void net_detach(void)
{
    LOCK();
    for (int i = 0; i < TCBS; i++)
        if (tcbs[i].used && tcbs[i].state != TCP_LISTEN && tcbs[i].state != TCP_CLOSED)
            tcb_closed(&tcbs[i], E_NETDOWN);
    for (int i = 0; i < ARP_SLOTS; i++)
        kfree(arp[i].pending);
    memset(arp, 0, sizeof arp);
    nif = NULL;
    dh_state = DH_OFF;
    if (!manual)
        cfg = (struct net_config){ 0 };
    UNLOCK();
}

bool net_attached(void) { return nif != NULL; }

void net_poll(void)
{
    LOCK();
    if (nif) {
        if (dh_state != DH_OFF)
            dhcp_timers();
        arp_timers();
        dns_timers();
        tcp_timers();
    }
    UNLOCK();
}

bool net_ready(void) { return nif && cfg.ip; }

void net_get_config(struct net_config *c)
{
    LOCK();
    *c = cfg;
    if (cfg.dhcp && dh_state >= DH_BOUND) {
        uint64_t now = NOW();
        c->lease_s = dh_end > now ? (uint32_t)((dh_end - now) / 1000000) : 0;
    }
    UNLOCK();
}

void net_get_stats(struct net_stats *s)
{
    LOCK();
    *s = stats;
    UNLOCK();
}

const uint8_t *net_mac(void) { return nif ? nif->mac : NULL; }

void net_set_static(uint32_t ip, uint32_t mask, uint32_t gw, uint32_t dns)
{
    LOCK();
    manual = true;
    dh_state = DH_OFF;
    cfg = (struct net_config){ .ip = ip, .mask = mask, .gw = gw, .dns = dns };
    memset(arp, 0, sizeof arp);
    UNLOCK();
}

void net_use_dhcp(void)
{
    LOCK();
    manual = false;
    if (nif)
        dhcp_restart();
    UNLOCK();
}
