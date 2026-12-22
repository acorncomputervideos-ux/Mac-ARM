/*
 * Networking for native applications (see nfnet.h): the kernel's stack
 * (src/net/net.c), with each connection and port tied to the program
 * that opened it. A program can only use its own: a handle that is not
 * its own is refused with E_INVAL, so one program cannot read or close
 * another's connection by guessing a number.
 */
#include "toolbox/nfnet.h"
#include "toolbox/process.h"
#include "errors.h"
#include "net.h"
#include "nethost.h"
#include "kprintf.h"
#include "secure.h"

#define SLOTS 64
static uint32_t tcp_owner[SLOTS], udp_owner[SLOTS], tls_owner[SLOTS];   /* 0: free */

static uint32_t me(void) { return (uint32_t)proc_current() + 1; }
static bool mine(const uint32_t *own, int h) { return h >= 0 && h < SLOTS && own[h] == me(); }
static int take(uint32_t *own, int h)
{
    if (h >= 0 && h < SLOTS)
        own[h] = me();
    return h;
}

void NetGetInfo(NetInfo *info)
{
    if (!info)
        return;
    memset(info, 0, sizeof *info);
    struct net_config c;
    net_get_config(&c);
    info->ready = net_ready();
    info->dhcp = c.dhcp;
    info->ip = c.ip;
    info->mask = c.mask;
    info->router = c.gw;
    info->dns = c.dns;
    const uint8_t *mac = net_mac();
    if (mac)
        memcpy(info->mac, mac, 6);
    ksnprintf(info->status, sizeof info->status, "%s", net_status);
}

bool NetParseAddress(const char *s, uint32_t *ip) { return s && ip && net_parse_ip(s, ip); }
void NetFormatAddress(uint32_t ip, char *out, int cap) { if (out && cap > 0) net_format_ip(ip, out, (size_t)cap); }
int NetLookup(const char *name, uint32_t *ip) { return name && ip ? dns_lookup(name, ip) : E_INVAL; }
int NetPing(uint32_t ip, uint16_t seq) { return net_ping(ip, seq); }
int NetPingReply(uint16_t seq, uint32_t *rtt) { return net_ping_reply(seq, rtt); }

int NetTCPConnect(uint32_t ip, uint16_t port)
{
    int h = tcp_connect(ip, port);
    return h < 0 ? h : take(tcp_owner, h);
}

int NetTCPListen(uint16_t port)
{
    int h = tcp_listen(port);
    return h < 0 ? h : take(tcp_owner, h);
}

int NetTCPAccept(int l)
{
    if (!mine(tcp_owner, l))
        return E_INVAL;
    int h = tcp_accept(l);
    return h < 0 ? h : take(tcp_owner, h);
}

int NetTCPSend(int c, const void *d, int n)
{
    if (!mine(tcp_owner, c) || n < 0 || (n && !d))
        return E_INVAL;
    return tcp_send(c, d, (size_t)n);
}

int NetTCPReceive(int c, void *b, int cap)
{
    if (!mine(tcp_owner, c) || cap < 0 || (cap && !b))
        return E_INVAL;
    return tcp_recv(c, b, (size_t)cap);
}

int NetTCPState(int c) { return mine(tcp_owner, c) ? (int)tcp_state(c) : kNetClosed; }

int NetTCPClose(int c)
{
    if (!mine(tcp_owner, c))
        return E_INVAL;
    tcp_owner[c] = 0;
    return tcp_close(c);
}

void NetTCPAbort(int c)
{
    if (!mine(tcp_owner, c))
        return;
    tcp_owner[c] = 0;
    tcp_abort(c);
}

bool NetTCPPeer(int c, uint32_t *ip, uint16_t *port) { return mine(tcp_owner, c) && tcp_peer(c, ip, port); }

int NetUDPOpen(uint16_t port)
{
    int h = udp_open(port);
    return h < 0 ? h : take(udp_owner, h);
}

int NetUDPSend(int u, uint32_t ip, uint16_t port, const void *d, int n)
{
    if (!mine(udp_owner, u) || n < 0 || (n && !d))
        return E_INVAL;
    return udp_send(u, ip, port, d, (size_t)n);
}

int NetUDPReceive(int u, void *b, int cap, uint32_t *ip, uint16_t *port)
{
    if (!mine(udp_owner, u) || cap < 0 || (cap && !b))
        return E_INVAL;
    return udp_recv(u, b, (size_t)cap, ip, port);
}

void NetUDPClose(int u)
{
    if (!mine(udp_owner, u))
        return;
    udp_owner[u] = 0;
    udp_close(u);
}

int NetTLSConnect(const char *host, uint16_t port)
{
    int h = secure_connect(host, port);
    return h < 0 ? h : take(tls_owner, h);
}
int NetTLSStart(int c, const char *host)
{
    if (!mine(tcp_owner, c))
        return E_INVAL;
    int h = secure_start(c, host);
    if (h < 0)
        return h;
    tcp_owner[c] = 0;
    return take(tls_owner, h);
}
int NetTLSState(int t) { return mine(tls_owner, t) ? secure_state(t) : E_INVAL; }
int NetTLSSend(int t, const void *d, int n) { return !mine(tls_owner, t) || n < 0 || (n && !d) ? E_INVAL : secure_send(t, d, (size_t)n); }
int NetTLSReceive(int t, void *b, int cap) { return !mine(tls_owner, t) || cap < 1 || !b ? E_INVAL : secure_receive(t, b, (size_t)cap); }
int NetTLSClose(int t)
{
    if (!mine(tls_owner, t))
        return E_INVAL;
    tls_owner[t] = 0;
    secure_close(t);
    return 0;
}
const char *NetTLSErrorText(int e) { return secure_error_text(e); }

void nfnet_owner_ended(uint32_t owner)
{
    for (int h = 0; h < SLOTS; h++) {
        if (tls_owner[h] == owner) {
            tls_owner[h] = 0;
            secure_close(h);
        }
        if (tcp_owner[h] == owner) {
            tcp_owner[h] = 0;
            tcp_abort(h);
        }
        if (udp_owner[h] == owner) {
            udp_owner[h] = 0;
            udp_close(h);
        }
    }
}
