/* Network stack test on QEMU virt: the real src/net/net.c over virtio-net
 * and QEMU's user-mode network (slirp), against servers run.py starts on
 * the host (reached as 10.0.2.2). Prints NET-* lines for run.py. */
#include "types.h"
#include "kprintf.h"
#include "timer.h"
#include "net.h"
#include "rng.h"
#include "secure.h"
#include "tls.h"

struct netif *virtio_net_start(void);
int virtio_net_poll(void);

#define PL011 0x09000000ul
static int uart_getc(void)
{
    if (*(volatile uint32_t *)(PL011 + 0x18) & (1 << 4))
        return -1;
    return (int)(*(volatile uint32_t *)PL011 & 0xff);
}

/* Loss: while `lossy`, one frame in 8 each way is dropped (a fixed
 * pseudo-random pattern), to exercise retransmission. */
static bool lossy;
static uint32_t lfsr = 0xace1;
static bool drop(void)
{
    lfsr = lfsr * 1103515245u + 12345u;
    return lossy && (lfsr >> 16) % 8 == 0;
}
static bool tracing;
static void trace(const char *dir, const uint8_t *f, size_t len, bool dropped)
{
    if (!tracing || len < 54 || f[12] != 8 || f[13] != 0 || f[23] != 6)
        return;
    const uint8_t *t = f + 14 + (f[14] & 15) * 4;
    size_t iplen = (size_t)(f[16] << 8 | f[17]), hl = (size_t)(t[12] >> 4) * 4;
    size_t dl = iplen - (size_t)(f[14] & 15) * 4 - hl;
    uint32_t seq = (uint32_t)t[4] << 24 | (uint32_t)t[5] << 16 | (uint32_t)t[6] << 8 | t[7];
    uint32_t ack = (uint32_t)t[8] << 24 | (uint32_t)t[9] << 16 | (uint32_t)t[10] << 8 | t[11];
    kprintf("NET-TRACE %lu %s%s seq %u ack %u len %u win %u flags %02x\n", (unsigned long)(timer_us() / 1000), dir, dropped ? " DROP" : "", seq, ack,
            (unsigned)dl, (unsigned)(t[14] << 8 | t[15]), t[13]);
}
static int (*real_transmit)(struct netif *, const void *, size_t);
static int lossy_transmit(struct netif *n, const void *f, size_t len)
{
    bool d = drop();
    trace("out", f, len, d);
    return d ? 0 : real_transmit(n, f, len);
}
int virtio_net_drop_rx(const uint8_t *f, size_t len)
{
    bool d = drop();
    trace("in ", f, len, d);
    return d;
}

static void pump(void)
{
    virtio_net_poll();
    net_poll();
}

/* Wait up to ms for fn to stop returning E_AGAIN, polling the network. */
#define WAIT_FOR(expr, ms) ({ int _r; uint64_t _end = timer_us() + (uint64_t)(ms) * 1000; \
    while ((_r = (expr)) == E_AGAIN && timer_us() < _end) pump(); _r; })

static uint64_t now(void) { return timer_us(); }

static uint32_t host_ip = 0x0a000202;    /* 10.0.2.2: the host, through slirp */
static unsigned ports[8];

static void read_ports(void)
{
    char line[128];
    int n = 0;
    kprintf("NET-PORTS?\n");
    for (;;) {
        int c = uart_getc();
        if (c < 0) {
            delay_us(1000);
            continue;
        }
        if (c == '\n' || c == '\r') {
            if (n)
                break;
            continue;
        }
        if (n < (int)sizeof line - 1)
            line[n++] = (char)c;
    }
    line[n] = 0;
    const char *s = line;
    for (int i = 0; i < 8 && *s; i++) {
        while (*s == ' ')
            s++;
        unsigned v = 0;
        while (*s >= '0' && *s <= '9')
            v = v * 10 + (unsigned)(*s++ - '0');
        ports[i] = v;
    }
}
enum { P_ECHO, P_UDP, P_DNS, P_SINK, P_SOURCE, P_CLOSED, P_TLS, P_TIME };

static uint8_t pattern(size_t i) { return (uint8_t)(i * 7 + (i >> 8) * 13); }

static bool tcp_echo_test(size_t total)
{
    int h = tcp_connect(host_ip, (uint16_t)ports[P_ECHO]);
    if (h < 0)
        return false;
    uint64_t end = now() + 10000000;
    while (tcp_state(h) == TCP_SYN_SENT && now() < end)
        pump();
    if (tcp_state(h) != TCP_ESTABLISHED) {
        kprintf("NET-TCP-ECHO connect failed: %s %d\n", tcp_state_name(tcp_state(h)), tcp_error(h));
        return false;
    }
    size_t sent = 0, got = 0;
    uint8_t buf[2048];
    uint64_t t0 = now();
    end = now() + 90000000;
    while (got < total && now() < end) {
        if (sent < total) {
            uint8_t chunk[1000];
            size_t n = total - sent < sizeof chunk ? total - sent : sizeof chunk;
            for (size_t i = 0; i < n; i++)
                chunk[i] = pattern(sent + i);
            int r = tcp_send(h, chunk, n);
            if (r > 0)
                sent += (size_t)r;
            else if (r != E_AGAIN) {
                kprintf("NET-TCP-ECHO send error %d\n", r);
                return false;
            }
        }
        int r = tcp_recv(h, buf, sizeof buf);
        if (r > 0) {
            for (int i = 0; i < r; i++)
                if (buf[i] != pattern(got + (size_t)i)) {
                    kprintf("NET-TCP-ECHO mismatch at %lu\n", (unsigned long)(got + (size_t)i));
                    return false;
                }
            got += (size_t)r;
        } else if (r != E_AGAIN) {
            kprintf("NET-TCP-ECHO recv %d after %lu\n", r, (unsigned long)got);
            return false;
        }
        pump();
    }
    uint64_t us = now() - t0;
    if (got < total) {
        kprintf("NET-TCP-ECHO stalled: sent %lu got %lu\n", (unsigned long)sent, (unsigned long)got);
        tcp_debug(h);
    }
    tcp_close(h);
    for (int i = 0; i < 200; i++)
        pump();
    kprintf("NET-TCP-ECHO %lu bytes both ways in %lu ms\n", (unsigned long)got, (unsigned long)(us / 1000));
    return got == total;
}

/* For the secure test only: a real Ninefold takes these from the hardware
 * and the clock; this one is told lies about the date so that the time
 * server's answer is seen to matter. */
int64_t clock_utc(void) { return 0; }
bool rng_bytes(void *out, size_t n)
{
    uint8_t *p = out;
    while (n--) {
        lfsr = lfsr * 1103515245u + 12345u + (uint32_t)timer_us();
        *p++ = (uint8_t)(lfsr >> 16);
    }
    return true;
}
static uint8_t root[600];
static uint32_t read_root(void)         /* the test's own authority, in hex */
{
    uint32_t n = 0;
    kprintf("NET-ROOT?\n");
    for (;;) {
        int c = uart_getc();
        if (c < 0)
            continue;
        if (c == '\n') {
            if (n)
                break;
            continue;
        }
        int v = c <= '9' ? c - '0' : c - 'a' + 10;
        root[n / 2] = (uint8_t)(root[n / 2] << 4 | v);
        n++;
    }
    return n / 2;
}
static void secure_page(const char *host, unsigned port, const char *ask)
{
    static uint8_t buf[4096];
    uint64_t t0 = now(), open = 0, end = t0 + 60000000;
    int h = secure_connect(host, (uint16_t)port), r = E_AGAIN;
    size_t got = 0;
    uint32_t sum = 2166136261u;
    bool asked = false;
    while (h >= 0 && now() < end) {
        if (!asked && secure_state(h) == 1) {
            open = now() - t0;
            asked = secure_send(h, ask, strlen(ask)) == (int)strlen(ask);
        }
        r = secure_receive(h, buf, sizeof buf);
        for (int i = 0; i < r; i++)
            sum = (sum ^ buf[i]) * 16777619u;
        if (r > 0)
            got += (size_t)r;
        else if (r != E_AGAIN)
            break;
        pump();
    }
    kprintf("NET-SECURE %s %d bytes %lu sum %08x open %lu us all %lu ms: %s\n", host, r, (unsigned long)got, sum, (unsigned long)open, (unsigned long)((now() - t0) / 1000),
            r < 0 ? secure_error_text(r) : "ok");
    secure_close(h);
}

int main(void)
{
    kprintf("net-virt: starting\n");
    struct netif *nif = virtio_net_start();
    if (!nif) {
        kprintf("NET-FAIL no virtio-net\n");
        return 0;
    }
    net_platform.now_us = timer_us;
    real_transmit = nif->transmit;
    nif->transmit = lossy_transmit;
    read_ports();
    net_attach(nif);

    /* DHCP */
    uint64_t end = now() + 20000000;
    while (!net_ready() && now() < end)
        pump();
    struct net_config c;
    net_get_config(&c);
    char a[16], g[16], d[16];
    net_format_ip(c.ip, a, sizeof a);
    net_format_ip(c.gw, g, sizeof g);
    net_format_ip(c.dns, d, sizeof d);
    kprintf("NET-DHCP %s gw %s dns %s mask %08x lease %u\n", a, g, d, c.mask, c.lease_s);

    /* ping the gateway */
    net_ping(c.gw, 1);
    uint32_t rtt = 0;
    int r = WAIT_FOR(net_ping_reply(1, &rtt), 3000);
    kprintf("NET-PING %s %u us\n", r == 0 ? "ok" : "none", rtt);

    /* UDP echo */
    int u = udp_open(0);
    udp_send(u, host_ip, (uint16_t)ports[P_UDP], "ninefold udp", 12);
    char ub[64] = { 0 };
    uint32_t fip = 0;
    uint16_t fport = 0;
    r = WAIT_FOR(udp_recv(u, ub, sizeof ub - 1, &fip, &fport), 3000);
    kprintf("NET-UDP %d \"%s\" from port %s\n", r, r > 0 ? ub : "", fport == ports[P_UDP] ? "ok" : "wrong");
    udp_close(u);

    /* DNS, through run.py's server */
    net_set_static(c.ip, c.mask, c.gw, host_ip);
    net_dns_port = (uint16_t)ports[P_DNS];
    uint32_t ip = 0;
    r = WAIT_FOR(dns_lookup("ninefold.test", &ip), 8000);
    net_format_ip(ip, a, sizeof a);
    kprintf("NET-DNS ninefold.test %d %s\n", r, a);
    r = WAIT_FOR(dns_lookup("NineFold.Test", &ip), 100);
    kprintf("NET-DNS-CACHED %d\n", r);
    r = WAIT_FOR(dns_lookup("www.cname.test", &ip), 8000);
    net_format_ip(ip, a, sizeof a);
    kprintf("NET-DNS www.cname.test %d %s\n", r, a);
    r = WAIT_FOR(dns_lookup("nosuch.test", &ip), 8000);
    kprintf("NET-DNS nosuch.test %d\n", r);

    /* TCP: echo, both directions at once */
    kprintf("NET-TCP-ECHO-RESULT %s\n", tcp_echo_test(300000) ? "ok" : "FAILED");
    lossy = true;
    struct net_stats st0;
    net_get_stats(&st0);
    kprintf("NET-TCP-LOSSY-RESULT %s\n", tcp_echo_test(100000) ? "ok" : "FAILED");
    lossy = false;
    struct net_stats st1;
    net_get_stats(&st1);
    kprintf("NET-LOSSY-RETRANSMITS %u\n", st1.tcp_retransmits - st0.tcp_retransmits);

    /* TCP: refused */
    int h = tcp_connect(host_ip, (uint16_t)ports[P_CLOSED]);
    end = now() + 10000000;
    while (tcp_state(h) == TCP_SYN_SENT && now() < end)
        pump();
    kprintf("NET-TCP-REFUSED %s %d\n", tcp_state_name(tcp_state(h)), tcp_error(h));
    tcp_close(h);

    /* TCP: download 2 MB from the host */
    h = tcp_connect(host_ip, (uint16_t)ports[P_SOURCE]);
    size_t got = 0;
    uint32_t sum = 2166136261u;
    uint64_t t0 = now();
    end = now() + 60000000;
    static uint8_t big[4096];
    for (;;) {
        r = tcp_recv(h, big, sizeof big);
        if (r > 0) {
            for (int i = 0; i < r; i++)
                sum = (sum ^ big[i]) * 16777619u;
            got += (size_t)r;
        } else if (r == 0 || (r != E_AGAIN && r < 0) || now() > end)
            break;
        pump();
    }
    kprintf("NET-DOWNLOAD %lu bytes sum %08x in %lu ms (%d)\n", (unsigned long)got, sum,
            (unsigned long)((now() - t0) / 1000), r);
    tcp_close(h);

    /* TCP: upload 1 MB to the host, which reports what it got */
    h = tcp_connect(host_ip, (uint16_t)ports[P_SINK]);
    while (tcp_state(h) == TCP_SYN_SENT)
        pump();
    size_t sent = 0;
    sum = 2166136261u;
    end = now() + 60000000;
    while (sent < 1048576 && now() < end) {
        uint8_t chunk[1460];
        for (size_t i = 0; i < sizeof chunk; i++)
            chunk[i] = pattern(sent + i);
        r = tcp_send(h, chunk, sizeof chunk < 1048576 - sent ? sizeof chunk : 1048576 - sent);
        if (r > 0) {
            for (int i = 0; i < r; i++)
                sum = (sum ^ chunk[i]) * 16777619u;
            sent += (size_t)r;
        }
        pump();
    }
    tcp_close(h);
    while (tcp_unsent(h) && now() < end)
        pump();
    kprintf("NET-UPLOAD %lu bytes sum %08x\n", (unsigned long)sent, sum);

    /* secure: a good server, the same losing frames, and three to refuse */
    tls_extra_roots_size = read_root();
    tls_extra_roots = root;
    secure_time_server = "time.test";
    secure_time_port = (uint16_t)ports[P_TIME];
    secure_page("secure.test", ports[P_TLS], "big\n");
    lossy = true;
    secure_page("secure.test", ports[P_TLS], "small\n");
    lossy = false;
    secure_page("other.test", ports[P_TLS], "");
    secure_page("secure.test", ports[P_ECHO], "");
    secure_page("nosuch.test", 443, "");

    /* the clock's question: a second answer from the same server */
    int64_t before = secure_utc();
    for (end = now() + 6000000; !(r = secure_ask_time()) && now() < end;)
        pump();
    int64_t gap = secure_utc() - before;
    kprintf("NET-CLOCK %s\n", r == 1 && before && gap >= -1 && gap <= 8 ? "ok" : "FAILED");

    /* TCP server: run.py connects through a host forward to port 8080 */
    int l = tcp_listen(8080);
    kprintf("NET-LISTENING 8080\n");
    int served = 0;
    end = now() + 30000000;
    while (served < 2 && now() < end) {
        int s = tcp_accept(l);
        if (s >= 0) {
            char line[256];
            int n = 0;
            uint64_t e2 = now() + 10000000;
            for (;;) {
                r = tcp_recv(s, line + n, sizeof line - 1 - (size_t)n);
                if (r > 0)
                    n += r;
                if (r == 0 || (r < 0 && r != E_AGAIN) || (n && line[n - 1] == '\n') || now() > e2)
                    break;
                pump();
            }
            for (int i = 0; i < n; i++)
                if (line[i] >= 'a' && line[i] <= 'z')
                    line[i] = (char)(line[i] - 32);
            tcp_send(s, line, (size_t)n);
            tcp_close(s);
            served++;
            kprintf("NET-SERVED %d\n", served);
        }
        pump();
    }
    for (int i = 0; i < 2000; i++)
        pump();
    struct net_stats st;
    net_get_stats(&st);
    kprintf("NET-STATS rx %u tx %u dropped %u bad %u retransmits %u resets %u\n", st.rx_frames, st.tx_frames,
            st.rx_dropped, st.rx_bad, st.tcp_retransmits, st.tcp_resets);
    kprintf("NET-DONE\n");
    for (;;)
        pump();
}
