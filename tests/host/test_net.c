/* Host unit test for src/net/net.c, built with AddressSanitizer and
 * UBSan:
 *
 *   test_net
 *
 * A scripted peer: DHCP (offer, ack, the address), ARP both ways, ping
 * both ways, UDP, a TCP handshake to a listener with data both ways and
 * an orderly close, out-of-order data put back in order, a reset for a
 * closed port. Then a fuzz run: random and mutated frames (valid
 * checksums, random fields) must not crash or corrupt anything. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "net.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
static bool quiet;
int kprintf(const char *fmt, ...)
{
    if (quiet)
        return 0;
    va_list ap;
    va_start(ap, fmt);
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
}
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us = 1000000;
static uint64_t now(void) { return clock_us; }

/* frames the stack sends */
static uint8_t out[64][1600];
static size_t outlen[64];
static int nout;
static int tx(struct netif *n, const void *f, size_t len)
{
    (void)n;
    if (len > 1518) {
        printf("FAIL: frame of %zu bytes\n", len);
        fails++;
    }
    if (nout < 64) {
        memcpy(out[nout], f, len);
        outlen[nout++] = len;
    }
    return 0;
}
static struct netif nif = { "test0", { 0x02, 0, 0, 0, 0, 1 }, 1500, tx, NULL, NULL };
static const uint8_t peer_mac[6] = { 0x02, 0, 0, 0, 0, 2 };
#define OUR_IP  0xc0a80164      /* 192.168.1.100 */
#define PEER_IP 0xc0a80101      /* 192.168.1.1: router, DHCP and DNS */

static uint16_t g16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static uint32_t sum(uint32_t s, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i + 1 < n; i += 2)
        s += g16(p + i);
    if (n & 1)
        s += (uint32_t)p[n - 1] << 8;
    return s;
}
static uint16_t fold(uint32_t s)
{
    while (s >> 16)
        s = (s & 0xffff) + (s >> 16);
    return (uint16_t)~s;
}

/* An IPv4 frame from the peer with a transport payload; fixes checksums. */
static size_t ip_frame(uint8_t *f, uint32_t src, uint32_t dst, uint8_t proto, const uint8_t *pl, size_t n,
                       const uint8_t *dmac)
{
    memcpy(f, dmac, 6);
    memcpy(f + 6, peer_mac, 6);
    p16(f + 12, 0x0800);
    uint8_t *h = f + 14;
    memset(h, 0, 20);
    h[0] = 0x45;
    p16(h + 2, (uint32_t)(20 + n));
    h[8] = 64;
    h[9] = proto;
    p32(h + 12, src);
    p32(h + 16, dst);
    p16(h + 10, fold(sum(0, h, 20)));
    memcpy(h + 20, pl, n);
    uint8_t *t = h + 20;
    uint8_t ph[12];
    p32(ph, src);
    p32(ph + 4, dst);
    ph[8] = 0;
    ph[9] = proto;
    p16(ph + 10, (uint32_t)n);
    if (proto == 6) {
        p16(t + 16, 0);
        p16(t + 16, fold(sum(sum(0, ph, 12), t, n)));
    } else if (proto == 17) {
        p16(t + 6, 0);
        p16(t + 6, fold(sum(sum(0, ph, 12), t, n)));
    } else if (proto == 1) {
        p16(t + 2, 0);
        p16(t + 2, fold(sum(0, t, n)));
    }
    return 14 + 20 + n;
}

static size_t tcp_frame(uint8_t *f, uint16_t sport, uint16_t dport, uint32_t seq, uint32_t ack, uint8_t flags,
                        const void *data, size_t n)
{
    uint8_t t[1500];
    memset(t, 0, 20);
    p16(t, sport);
    p16(t + 2, dport);
    p32(t + 4, seq);
    p32(t + 8, ack);
    t[12] = 5 << 4;
    t[13] = flags;
    p16(t + 14, 8192);
    if (n)
        memcpy(t + 20, data, n);
    return ip_frame(f, PEER_IP, OUR_IP, 6, t, 20 + n, nif.mac);
}

/* the last TCP segment the stack sent: fields */
struct seg { uint32_t seq, ack; uint8_t flags; size_t dlen; const uint8_t *data; uint16_t wnd; };
static bool last_tcp(struct seg *s)
{
    for (int i = nout - 1; i >= 0; i--) {
        uint8_t *f = out[i];
        if (g16(f + 12) != 0x0800 || f[23] != 6)
            continue;
        uint8_t *h = f + 14, *t = h + 20;
        size_t tot = g16(h + 2), hl = (size_t)(t[12] >> 4) * 4;
        s->seq = g32(t + 4);
        s->ack = g32(t + 8);
        s->flags = t[13];
        s->wnd = g16(t + 14);
        s->dlen = tot - 20 - hl;
        s->data = t + hl;
        /* the checksums are right */
        uint8_t ph[12];
        memcpy(ph, h + 12, 8);
        ph[8] = 0;
        ph[9] = 6;
        p16(ph + 10, (uint32_t)(tot - 20));
        CHECK(fold(sum(0, h, 20)) == 0, "IP checksum");
        CHECK(fold(sum(sum(0, ph, 12), t, tot - 20)) == 0, "TCP checksum");
        return true;
    }
    return false;
}

static void dhcp_reply(int type, uint32_t xid)
{
    uint8_t m[300];
    memset(m, 0, sizeof m);
    m[0] = 2;
    m[1] = 1;
    m[2] = 6;
    p32(m + 4, xid);
    p32(m + 16, OUR_IP);
    memcpy(m + 28, nif.mac, 6);
    p32(m + 236, 0x63825363);
    uint8_t *o = m + 240;
    *o++ = 53; *o++ = 1; *o++ = (uint8_t)type;
    *o++ = 54; *o++ = 4; p32(o, PEER_IP); o += 4;
    *o++ = 1; *o++ = 4; p32(o, 0xffffff00); o += 4;
    *o++ = 3; *o++ = 4; p32(o, PEER_IP); o += 4;
    *o++ = 6; *o++ = 4; p32(o, PEER_IP); o += 4;
    *o++ = 51; *o++ = 4; p32(o, 3600); o += 4;
    *o++ = 255;
    uint8_t u[8 + 300];
    p16(u, 67);
    p16(u + 2, 68);
    p16(u + 4, sizeof u);
    memcpy(u + 8, m, sizeof m);
    uint8_t f[1600];
    static const uint8_t bc[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    size_t n = ip_frame(f, PEER_IP, 0xffffffff, 17, u, sizeof u, bc);
    net_input(f, n);
}

static uint32_t last_dhcp_xid(int *type)
{
    for (int i = nout - 1; i >= 0; i--) {
        uint8_t *f = out[i];
        if (g16(f + 12) == 0x0800 && f[23] == 17 && g16(f + 14 + 20 + 2) == 67) {
            uint8_t *m = f + 14 + 28;
            *type = m[242];
            return g32(m + 4);
        }
    }
    *type = 0;
    return 0;
}

static void test_scripted(void)
{
    net_platform.now_us = now;
    net_attach(&nif);
    net_poll();
    int type;
    uint32_t xid = last_dhcp_xid(&type);
    CHECK(type == 1, "DHCP DISCOVER first (%d)", type);
    nout = 0;
    dhcp_reply(2, xid);                         /* OFFER */
    xid = last_dhcp_xid(&type);
    CHECK(type == 3, "REQUEST after the offer (%d)", type);
    dhcp_reply(5, xid);                         /* ACK */
    struct net_config c;
    net_get_config(&c);
    CHECK(net_ready() && c.ip == OUR_IP && c.gw == PEER_IP && c.mask == 0xffffff00 && c.dns == PEER_IP,
          "DHCP config");

    /* ARP: the peer asks for us */
    uint8_t f[1600];
    memset(f, 0xff, 6);
    memcpy(f + 6, peer_mac, 6);
    p16(f + 12, 0x0806);
    uint8_t *a = f + 14;
    p16(a, 1); p16(a + 2, 0x0800); a[4] = 6; a[5] = 4; p16(a + 6, 1);
    memcpy(a + 8, peer_mac, 6);
    p32(a + 14, PEER_IP);
    memset(a + 18, 0, 6);
    p32(a + 24, OUR_IP);
    nout = 0;
    net_input(f, 60);
    CHECK(nout == 1 && g16(out[0] + 12) == 0x0806 && g16(out[0] + 20) == 2 && !memcmp(out[0], peer_mac, 6)
          && g32(out[0] + 28) == OUR_IP, "ARP reply");

    /* ping from the peer */
    uint8_t icmp[40] = { 8, 0, 0, 0, 0x12, 0x34, 0, 1 };
    memcpy(icmp + 8, "abcdefghijklmnopqrstuvwxyz012345", 32);
    nout = 0;
    net_input(f, ip_frame(f, PEER_IP, OUR_IP, 1, icmp, 40, nif.mac));
    CHECK(nout == 1 && out[0][23] == 1 && out[0][34] == 0 && !memcmp(out[0] + 42, icmp + 8, 32)
          && fold(sum(0, out[0] + 34, 40)) == 0, "echo reply");

    /* we ping the peer (its MAC is known from the ARP) */
    nout = 0;
    CHECK(net_ping(PEER_IP, 7) == 0 && nout == 1 && out[0][34] == 8, "echo request");
    uint8_t rep[40];
    memcpy(rep, out[0] + 34, 40);
    rep[0] = 0;
    clock_us += 1500;
    net_input(f, ip_frame(f, PEER_IP, OUR_IP, 1, rep, 40, nif.mac));
    uint32_t rtt = 0;
    CHECK(net_ping_reply(7, &rtt) == 0 && rtt == 1500, "ping answered in %u us", rtt);

    /* UDP to a socket */
    int u = udp_open(5000);
    uint8_t ud[8 + 5];
    p16(ud, 9999); p16(ud + 2, 5000); p16(ud + 4, sizeof ud); p16(ud + 6, 0);
    memcpy(ud + 8, "hello", 5);
    net_input(f, ip_frame(f, PEER_IP, OUR_IP, 17, ud, sizeof ud, nif.mac));
    char buf[64];
    uint32_t sip;
    uint16_t sport;
    int r = udp_recv(u, buf, sizeof buf, &sip, &sport);
    CHECK(r == 5 && !memcmp(buf, "hello", 5) && sip == PEER_IP && sport == 9999, "UDP received (%d)", r);
    CHECK(udp_recv(u, buf, sizeof buf, NULL, NULL) == E_AGAIN, "UDP: nothing more");
    p16(ud + 6, 0x1234);                        /* a bad checksum is dropped */
    uint8_t *ip = f + 14;
    size_t n = ip_frame(f, PEER_IP, OUR_IP, 17, ud, sizeof ud, nif.mac);
    ip[20 + 6] ^= 0x55;
    net_input(f, n);
    CHECK(udp_recv(u, buf, sizeof buf, NULL, NULL) == E_AGAIN, "UDP: bad checksum dropped");
    udp_close(u);

    /* TCP: a closed port answers RST */
    nout = 0;
    net_input(f, tcp_frame(f, 40000, 81, 1000, 0, 0x02, NULL, 0));
    struct seg s;
    CHECK(last_tcp(&s) && (s.flags & 0x04) && s.ack == 1001, "RST for a closed port");

    /* TCP: listen, handshake */
    int l = tcp_listen(80);
    nout = 0;
    net_input(f, tcp_frame(f, 40001, 80, 5000, 0, 0x02, NULL, 0));
    CHECK(last_tcp(&s) && s.flags == 0x12 && s.ack == 5001, "SYN-ACK");
    uint32_t iss = s.seq;
    CHECK(tcp_accept(l) == E_AGAIN, "not accepted before the handshake ends");
    net_input(f, tcp_frame(f, 40001, 80, 5001, iss + 1, 0x10, NULL, 0));
    int h = tcp_accept(l);
    CHECK(h >= 0 && tcp_state(h) == TCP_ESTABLISHED, "accepted");

    /* data from the peer, with a segment out of order */
    nout = 0;
    net_input(f, tcp_frame(f, 40001, 80, 5001 + 5, iss + 1, 0x18, "world", 5));
    CHECK(last_tcp(&s) && s.ack == 5001, "out of order: ACK for the gap");
    CHECK(tcp_recv(h, buf, sizeof buf) == E_AGAIN, "nothing in order yet");
    net_input(f, tcp_frame(f, 40001, 80, 5001, iss + 1, 0x18, "hello", 5));
    CHECK(last_tcp(&s) && s.ack == 5011, "gap filled: ACK both (%u)", s.ack - 5001);
    r = tcp_recv(h, buf, sizeof buf);
    CHECK(r == 10 && !memcmp(buf, "helloworld", 10), "in order: %d", r);

    /* a duplicate is acknowledged and dropped */
    nout = 0;
    net_input(f, tcp_frame(f, 40001, 80, 5001, iss + 1, 0x18, "hello", 5));
    CHECK(last_tcp(&s) && s.ack == 5011 && tcp_recv(h, buf, sizeof buf) == E_AGAIN, "duplicate");

    /* data to the peer */
    nout = 0;
    CHECK(tcp_send(h, "reply", 5) == 5, "send");
    CHECK(last_tcp(&s) && s.dlen == 5 && !memcmp(s.data, "reply", 5) && s.seq == iss + 1, "data out");
    net_input(f, tcp_frame(f, 40001, 80, 5011, iss + 6, 0x10, NULL, 0));
    CHECK(tcp_unsent(h) == 0, "acknowledged");

    /* retransmission when the ACK does not come */
    nout = 0;
    tcp_send(h, "again", 5);
    int before = nout;
    clock_us += 3000000;
    net_poll();
    CHECK(nout > before && last_tcp(&s) && s.seq == iss + 6 && s.dlen == 5, "retransmitted");
    net_input(f, tcp_frame(f, 40001, 80, 5011, iss + 11, 0x10, NULL, 0));

    /* the peer closes; we close */
    net_input(f, tcp_frame(f, 40001, 80, 5011, iss + 11, 0x11, NULL, 0));
    CHECK(tcp_state(h) == TCP_CLOSE_WAIT && tcp_recv(h, buf, sizeof buf) == 0, "peer's FIN: end of data");
    nout = 0;
    tcp_close(h);
    CHECK(last_tcp(&s) && (s.flags & 0x01) && s.seq == iss + 11, "our FIN");
    net_input(f, tcp_frame(f, 40001, 80, 5012, iss + 12, 0x10, NULL, 0));
    CHECK(tcp_state(h) == TCP_CLOSED, "closed");

    /* RST tears down a connection */
    net_input(f, tcp_frame(f, 40002, 80, 9000, 0, 0x02, NULL, 0));
    last_tcp(&s);
    net_input(f, tcp_frame(f, 40002, 80, 9001, s.seq + 1, 0x10, NULL, 0));
    h = tcp_accept(l);
    net_input(f, tcp_frame(f, 40002, 80, 9001, s.seq + 1, 0x04, NULL, 0));
    CHECK(tcp_state(h) == TCP_CLOSED && tcp_error(h) == E_CONNRESET && tcp_recv(h, buf, 1) == E_CONNRESET,
          "reset");
    tcp_close(h);

    /* a half close: our FIN goes out, and data still comes in */
    net_input(f, tcp_frame(f, 40003, 80, 7000, 0, 0x02, NULL, 0));
    last_tcp(&s);
    iss = s.seq;
    net_input(f, tcp_frame(f, 40003, 80, 7001, iss + 1, 0x10, NULL, 0));
    h = tcp_accept(l);
    nout = 0;
    CHECK(h >= 0 && tcp_shutdown(h) == 0 && last_tcp(&s) && (s.flags & 0x01) && tcp_state(h) == TCP_FIN_WAIT_1,
          "half close: our FIN");
    net_input(f, tcp_frame(f, 40003, 80, 7001, iss + 2, 0x18, "late", 4));
    r = tcp_recv(h, buf, sizeof buf);
    CHECK(r == 4 && !memcmp(buf, "late", 4) && tcp_state(h) == TCP_FIN_WAIT_2, "half close: still receiving (%d)", r);
    net_input(f, tcp_frame(f, 40003, 80, 7005, iss + 2, 0x11, NULL, 0));
    CHECK(tcp_recv(h, buf, sizeof buf) == 0, "half close: then the peer's FIN");
    tcp_close(h);
    tcp_close(l);

    /* DNS: a lookup goes out to the DHCP-given server */
    nout = 0;
    uint32_t got;
    CHECK(dns_lookup("example.test", &got) == E_AGAIN && nout == 1 && g16(out[0] + 36) == 53, "DNS query");
    CHECK(dns_lookup("10.9.8.7", &got) == 0 && got == 0x0a090807, "dotted address");
}

/* Random frames, and valid ones with random fields. */
static uint32_t rs = 12345;
static uint32_t rnd(void)
{
    rs = rs * 1103515245u + 12345u;
    return rs >> 8;
}

static void test_fuzz(void)
{
    quiet = true;
    int l = tcp_listen(80);
    int u = udp_open(53);
    (void)u;
    uint8_t f[1600], pl[1500];
    for (int it = 0; it < 300000; it++) {
        size_t n;
        int kind = (int)(rnd() % 6);
        size_t pn = rnd() % 200;
        for (size_t i = 0; i < pn; i++)
            pl[i] = (uint8_t)rnd();
        switch (kind) {
        case 0:                                 /* pure noise */
            n = rnd() % 1600;
            for (size_t i = 0; i < n; i++)
                f[i] = (uint8_t)rnd();
            if (rnd() & 1)
                memcpy(f, nif.mac, 6);
            break;
        case 1:                                 /* a TCP header with random fields */
            if (pn < 20) pn = 20;
            pl[12] = (uint8_t)((rnd() % 16) << 4);
            p16(pl + 2, rnd() & 1 ? 80 : rnd());
            n = ip_frame(f, PEER_IP, OUR_IP, 6, pl, pn, nif.mac);
            break;
        case 2:                                 /* UDP, sometimes DHCP or DNS ports */
            if (pn < 8) pn = 8;
            p16(pl, rnd() % 3 == 0 ? 67 : rnd() % 2 ? 53 : rnd());
            p16(pl + 2, rnd() % 3 == 0 ? 68 : rnd());
            if (rnd() & 1)
                p16(pl + 4, (uint32_t)pn);
            n = ip_frame(f, PEER_IP, rnd() & 1 ? OUR_IP : 0xffffffff, 17, pl, pn, nif.mac);
            break;
        case 3:                                 /* ICMP */
            n = ip_frame(f, PEER_IP, OUR_IP, 1, pl, pn, nif.mac);
            break;
        case 4:                                 /* ARP with random fields */
            memcpy(f, nif.mac, 6);
            p16(f + 12, 0x0806);
            for (int i = 14; i < 60; i++)
                f[i] = (uint8_t)rnd();
            if (rnd() & 1) { p16(f + 14, 1); p16(f + 16, 0x0800); f[18] = 6; f[19] = 4; }
            n = 14 + rnd() % 46;
            break;
        default: {                              /* a valid frame, then one byte changed */
            n = tcp_frame(f, (uint16_t)(40000 + rnd() % 4), 80, rnd(), rnd(), (uint8_t)rnd(), pl, pn % 100);
            f[rnd() % n] ^= (uint8_t)(1u << (rnd() % 8));
            break;
        }
        }
        nout = 0;
        net_input(f, n);
        if (it % 64 == 0) {
            clock_us += rnd() % 3000000;
            net_poll();
        }
        if (it % 1000 == 0) {
            int h;
            while ((h = tcp_accept(l)) >= 0)
                tcp_abort(h);
        }
    }
    quiet = false;
    struct net_stats st;
    net_get_stats(&st);
    printf("  fuzz: %u frames, %u bad, %u dropped, %u resets\n", st.rx_frames, st.rx_bad, st.rx_dropped,
           st.tcp_resets);
}

int main(void)
{
    test_scripted();
    test_fuzz();
    printf(fails ? "net: %d check(s) FAILED\n" : "net: all checks passed\n", fails);
    return fails != 0;
}
