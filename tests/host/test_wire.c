/*
 * apps/tincans/wire.h over this machine's sockets, with Ninefold's own TLS:
 *   test_wire SERVICE HOST:PORT MODEL ROOTS NOW   (test_wire.py runs it)
 * For Claude the name is still api.anthropic.com, at 127.0.0.1:PORT.
 */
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
    return (uint32_t)(ts.tv_sec * 60 + ts.tv_nsec / 16666667);
}
static void NetGetInfo(NetInfo *i) { i->ready = true; }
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
    static int e;                       /* asking takes the error away: keep it */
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
    if (port != 443 || fread(r, 1, 64, f) != 64)
        return E_IO;
    fclose(f);
    t = tls_new(host, now, r);
    return NetTCPConnect(INADDR_LOOPBACK, claude_port);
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

enum { FR_SAY = 400 };
static char all[100000];
static int nall;
static bool over;
static void wire_words(const char *s, int n) { memcpy(all + nall, s, (size_t)n); nall += n; }
static void wire_failed(const char *why);
static void wire_over(void);
#include "apps/tincans/wire.h"
static void wire_failed(const char *why) { hang_up(); over = true; printf("F|%.*s|%s", nall, all, why); }
static void wire_over(void)
{
    static char say[TK_SAY];
    char why[320];
    int n = tk_end(&in, say, sizeof say);
    wire_words(say, n);
    tk_explain(&in, why, sizeof why);
    printf("%d|%.*s|%s", in.state, nall, all, why);
    hang_up();
    over = true;
}

int main(int argc, char **argv)
{
    static uint8_t roots[4096];
    static char chat[60000];
    if (argc < 6)
        return 2;
    FILE *f = fopen(argv[4], "rb");
    tls_extra_roots = roots;
    tls_extra_roots_size = f ? (uint32_t)fread(roots, 1, sizeof roots, f) : 0;
    if (f)
        fclose(f);
    now = atoll(argv[5]);
    int service = atoi(argv[1]), n = (int)fread(chat, 1, sizeof chat, stdin);
    if (service == TK_CLAUDE)
        claude_port = (uint16_t)atoi(strchr(argv[2], ':') + 1);
    struct tk_ask a = { service, service == TK_CLAUDE ? "api.anthropic.com" : argv[2], argv[3], "sk-secret", "You are a test.", chat, n };
    wire_begin(&a);
    uint32_t t0 = TickCount();
    while (!over && TickCount() - t0 < 20 * 60) {
        wire_step();
        usleep(300);
    }
    for (size_t i = 0; i + 9 <= sizeof request; i++)
        if (!memcmp(request + i, "sk-secret", 9))
            return printf(" the key is still in memory"), 1;
    return !over || opened != shut || net.step != N_IDLE;
}
