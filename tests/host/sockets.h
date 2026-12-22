#pragma once
/* The Net... calls programs use, over this machine's sockets and with
 * Ninefold's own TLS, one connection at a time (for test_wire.c and
 * test_fetch.c). A name may be "localhost"; a secure connection goes to
 * this machine whatever the name, on claude_port if the port is 443. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "tls.h"
#include "errors.h"
#define ksnprintf snprintf
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

typedef struct NetInfo { bool ready; } NetInfo;
enum { kNetClosed = 0, kNetSynSent = 2, kNetEstablished = 4 };
static struct tls *t;
static uint16_t claude_port;
static int64_t now;
static int fd = -1, opened, shut;
static uint32_t TickCount(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    static uint32_t calls = 1;             /* any two looks at the clock may straddle a tick, either way */
    return (uint32_t)(ts.tv_sec * 60 + ts.tv_nsec / 16666667) + ((calls = calls * 1103515245 + 12345) >> 16 & 1);
}
static inline void NetGetInfo(NetInfo *i) { i->ready = true; }
static bool NetParseAddress(const char *s, uint32_t *ip) { return inet_pton(AF_INET, s, ip) == 1 ? (*ip = ntohl(*ip), true) : false; }
static int NetLookup(const char *s, uint32_t *ip) { return strcmp(s, "localhost") ? E_NOENT : (*ip = INADDR_LOOPBACK, 0); }
static int NetTCPConnect(uint32_t ip, uint16_t port)
{
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(ip) };
    fd = socket(AF_INET, SOCK_STREAM, 0);
    fcntl(fd, F_SETFL, O_NONBLOCK);
    connect(fd, (struct sockaddr *)&to, sizeof to);
    opened++;
    return 3;
}
static int NetTCPState(int h)
{
    (void)h;
    static int e, whose;                /* asking takes the error away: keep it */
    if (whose != opened)
        e = 0, whose = opened;
    int now_e = 0;
    socklen_t n = sizeof now_e;
    struct sockaddr_in who;
    socklen_t m = sizeof who;
    getsockopt(fd, SOL_SOCKET, SO_ERROR, &now_e, &n);
    e = e ? e : now_e;
    return e ? kNetClosed : getpeername(fd, (struct sockaddr *)&who, &m) ? kNetSynSent : kNetEstablished;
}
static int NetTCPSend(int h, const void *d, int n)
{
    (void)h;
    ssize_t k = send(fd, d, (size_t)MIN(n, 1000), MSG_NOSIGNAL);       /* a little at a time, as the real one */
    return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET;
}
static int NetTCPReceive(int h, void *b, int cap)
{
    (void)h;
    ssize_t k = recv(fd, b, (size_t)cap, 0);
    return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET;
}
static void NetTCPAbort(int h) { (void)h; close(fd); fd = -1; shut++; }
static inline int NetTCPClose(int h) { NetTCPAbort(h); return 0; }
static int turn(void)                   /* as secure.c's work() */
{
    const uint8_t *p;
    uint8_t b[2048];
    size_t n;
    int k;
    if (NetTCPState(0) != kNetEstablished)
        return NetTCPState(0) == kNetClosed ? E_CONNREFUSED : 0;
    for (int i = 0; i < 8; i++) {
        while ((n = tls_out(t, &p)) != 0 && (k = NetTCPSend(0, p, (int)n)) > 0)
            tls_sent(t, (size_t)k);
        k = NetTCPReceive(0, b, (int)MIN(sizeof b, tls_room(t)));
        if (k > 0)
            tls_feed(t, b, (size_t)k);
        if (tls_error(t))
            return tls_error(t);
        if (tls_ended(t))
            return 2;
        if (k != E_AGAIN && k <= 0)
            return E_CONNRESET;
    }
    return tls_ready(t) ? 1 : 0;
}
static int NetTLSConnect(const char *host, uint16_t port)
{
    uint8_t r[64];
    FILE *f = fopen("/dev/urandom", "rb");
    if (fread(r, 1, 64, f) != 64)
        return E_IO;
    fclose(f);
    t = tls_new(host, now, r);
    return NetTCPConnect(INADDR_LOOPBACK, port == 443 || (port == 465 && claude_port) ? claude_port : port);
}
static inline int NetTLSStart(int c, const char *host)
{
    uint8_t r[64];
    FILE *f = fopen("/dev/urandom", "rb");
    if (fread(r, 1, 64, f) != 64)
        return E_IO;
    fclose(f);
    t = tls_new(host, now, r);
    return c;
}
static int NetTLSState(int h) { (void)h; return turn(); }
static int NetTLSSend(int h, const void *d, int n) { (void)h; int e = turn(), k = e < 0 ? e : tls_write(t, d, (size_t)n); return k ? k : E_AGAIN; }
static int NetTLSReceive(int h, void *b, int cap)
{
    (void)h;
    int e = turn(), k = tls_read(t, b, (size_t)cap);
    return k ? k : e < 0 ? e : e == 2 ? 0 : E_AGAIN;
}
static int NetTLSClose(int h) { tls_free(t); t = NULL; NetTCPAbort(h); return 0; }
static const char *NetTLSErrorText(int e) { return e <= -200 ? tls_error_text(e) : "The connection did not work."; }
