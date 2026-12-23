/*
 * Secure connections over the network stack: see secure.h and docs/TLS.md.
 * The date comes from a time server (SNTP, RFC 4330), since a Raspberry
 * Pi has no clock that runs while it is off and certificates have dates.
 */
#include "secure.h"
#include "clock.h"
#include "heap.h"
#include "kprintf.h"
#include "net.h"
#include "rng.h"
#include "timer.h"
#include "tls.h"

const char *secure_time_server = "pool.ntp.org";
uint16_t secure_time_port = 123;

/* ---- the date ---- */
#define UNIX_FROM_1900 2208988800u
static int64_t utc_at_start;            /* seconds since 1970 when timer_us() was 0; 0: not known yet */
static struct { int udp; uint8_t mark[8]; uint64_t asked, give_up; bool failed; } sntp = { .udp = -1 };

static int ask_time(void)               /* 1: known; 0: still asking; -1: no answer */
{
    if (!sntp.give_up)
        sntp.give_up = timer_us() + 4000000;
    uint32_t ip;
    int e = sntp.failed ? E_TIMEOUT : dns_lookup(secure_time_server, &ip);
    if (!e && sntp.udp < 0 && (sntp.udp = udp_open(0)) < 0)
        e = sntp.udp;
    if (!e) {
        uint8_t p[80] = { 0x23 };       /* version 4, a client */
        if (!sntp.asked || timer_us() - sntp.asked > 1000000) {
            sntp.asked = timer_us();
            if (!rng_bytes(sntp.mark, 8))
                memcpy(sntp.mark, &sntp.asked, 8);
            memcpy(p + 40, sntp.mark, 8);               /* our "time": only we know it, so an answer must have it */
            udp_send(sntp.udp, ip, secure_time_port, p, 48);
        }
        uint32_t from;
        uint16_t port;
        int n;
        while ((n = udp_recv(sntp.udp, p, sizeof p, &from, &port)) >= 0) {
            uint32_t secs = (uint32_t)p[40] << 24 | (uint32_t)p[41] << 16 | (uint32_t)p[42] << 8 | p[43];
            if (n < 48 || from != ip || (p[0] & 7) != 4 || !p[1] || p[1] > 15 || memcmp(p + 24, sntp.mark, 8) || !secs)
                continue;
            int64_t t = (int64_t)secs - UNIX_FROM_1900;
            if (t < 1700000000)
                t += 1ll << 32;         /* after 2036 the count starts again */
            utc_at_start = t - (int64_t)(timer_us() / 1000000);
            udp_close(sntp.udp);
            sntp.udp = -1;
            sntp.give_up = sntp.asked = 0;
            return 1;
        }
        e = E_AGAIN;
    }
    if (e == E_AGAIN && timer_us() < sntp.give_up)
        return 0;
    if (sntp.udp >= 0)
        udp_close(sntp.udp);
    sntp.udp = -1;
    sntp.give_up = sntp.asked = 0;      /* ask again for the next connection */
    return -1;
}

static bool utc_now(int64_t *now)       /* false: still asking */
{
    if (!utc_at_start) {
        int r = ask_time();
        if (!r)
            return false;
        if (r < 0) {
            *now = clock_utc();
            return true;
        }
    }
    *now = utc_at_start + (int64_t)(timer_us() / 1000000);
    return true;
}

int secure_ask_time(void) { return ask_time(); }

/* ---- connections ---- */
enum { C_FREE, C_NAME, C_TCP, C_TLS };
static struct conn { int step, tcp, error; uint16_t port; bool closing; uint64_t since; struct tls *tls; char host[256]; } conns[SECURE_MAX];

static int stop(struct conn *c, int e)
{
    if (!c->error)
        c->error = e;
    if (c->tcp >= 0) {
        if (c->tls && tls_ready(c->tls))
            tcp_close(c->tcp);
        else
            tcp_abort(c->tcp);
    }
    c->tcp = -1;
    return c->error;
}

static void work(struct conn *c)
{
    if (c->step == C_FREE || c->error)
        return;
    if (c->step == C_NAME) {
        uint32_t ip;
        int64_t now;
        int e = c->tcp >= 0 ? 0 : dns_lookup(c->host, &ip);     /* secure_start: it is there already */
        if (e && e != E_AGAIN) {
            stop(c, e);
            return;
        }
        if (!utc_now(&now) || e)
            return;
        if (c->tcp < 0)
            c->tcp = tcp_connect(ip, c->port);
        if (c->tcp < 0) {
            stop(c, c->tcp);
            return;
        }
        uint8_t secret[64];
        if (!rng_bytes(secret, sizeof secret)) {
            stop(c, E_IO);
            return;
        }
        c->tls = tls_new(c->host, now, secret);
        memset(secret, 0, sizeof secret);
        if (!c->tls) {
            stop(c, T_MEMORY);
            return;
        }
        c->step = C_TCP;
    }
    enum tcp_state s = tcp_state(c->tcp);
    if (c->step == C_TCP) {
        if (s == TCP_ESTABLISHED || s == TCP_CLOSE_WAIT)
            c->step = C_TLS;
        else if (s == TCP_CLOSED)
            stop(c, tcp_error(c->tcp) ? tcp_error(c->tcp) : E_CONNREFUSED);
        else if (timer_us() - c->since > 30000000)
            stop(c, E_TIMEOUT);
        if (c->step == C_TCP)
            return;
    }
    if (!tls_ready(c->tls) && timer_us() - c->since > 40000000) {
        stop(c, E_TIMEOUT);
        return;
    }
    for (int turn = 0; turn < 16; turn++) {
        const uint8_t *p;
        uint8_t buf[2048];
        size_t n;
        bool moved = false;
        while ((n = tls_out(c->tls, &p)) != 0) {
            int k = tcp_send(c->tcp, p, n);
            if (k <= 0)
                break;
            tls_sent(c->tls, (size_t)k);
            moved = true;
        }
        n = MIN(tls_room(c->tls), sizeof buf);
        int k = n && tls_unread(c->tls) < 16384 ? tcp_recv(c->tcp, buf, n) : E_AGAIN;
        if (k > 0) {
            tls_feed(c->tls, buf, (size_t)k);
            moved = true;
        }
        if (tls_error(c->tls)) {
            while ((n = tls_out(c->tls, &p)) != 0 && (k = tcp_send(c->tcp, p, n)) > 0)
                tls_sent(c->tls, (size_t)k);            /* say why */
            stop(c, tls_error(c->tls));
            return;
        }
        if (tls_ended(c->tls))
            return;
        if (k == 0 || (k < 0 && k != E_AGAIN)) {
            stop(c, E_CONNRESET);       /* cut off: what was read may not be all there was */
            return;
        }
        if (!moved)
            return;
    }
}

static struct conn *get(int h) { return h >= 0 && h < SECURE_MAX && conns[h].step ? &conns[h] : NULL; }
int secure_connect(const char *host, uint16_t port)
{
    if (!host || !*host || strlen(host) > 253)
        return E_INVAL;
    if (!net_ready())
        return E_NETDOWN;
    for (int i = 0; i < SECURE_MAX; i++)
        if (!conns[i].step) {
            conns[i] = (struct conn){ .step = C_NAME, .tcp = -1, .port = port, .since = timer_us() };
            ksnprintf(conns[i].host, sizeof conns[i].host, "%s", host);
            work(&conns[i]);
            return i;
        }
    return E_NOMEM;
}
int secure_start(int tcp, const char *host)
{
    if (!host || !*host || strlen(host) > 253 || tcp < 0)
        return E_INVAL;
    for (int i = 0; i < SECURE_MAX; i++)
        if (!conns[i].step) {
            conns[i] = (struct conn){ .step = C_NAME, .tcp = tcp, .since = timer_us() };
            ksnprintf(conns[i].host, sizeof conns[i].host, "%s", host);
            work(&conns[i]);
            return i;
        }
    return E_NOMEM;
}
int64_t secure_utc(void) { return utc_at_start ? utc_at_start + (int64_t)(timer_us() / 1000000) : 0; }
int secure_state(int h)
{
    struct conn *c = get(h);
    if (!c)
        return E_NOTCONN;
    work(c);
    return c->error ? c->error : c->step != C_TLS || !tls_ready(c->tls) ? 0 : tls_ended(c->tls) ? 2 : 1;
}
int secure_send(int h, const void *data, size_t n)
{
    struct conn *c = get(h);
    if (!c)
        return E_NOTCONN;
    work(c);
    if (c->error)
        return c->error;
    if (c->step != C_TLS || !tls_ready(c->tls))
        return E_AGAIN;
    int k = tls_write(c->tls, data, n);
    work(c);
    return k ? k : n ? E_AGAIN : 0;
}
int secure_receive(int h, void *buf, size_t cap)
{
    struct conn *c = get(h);
    if (!c)
        return E_NOTCONN;
    work(c);
    int k = c->tls ? tls_read(c->tls, buf, cap) : 0;    /* what came before an error is still good */
    return k ? k : c->error ? c->error : c->step == C_TLS && tls_ended(c->tls) ? 0 : E_AGAIN;
}
void secure_close(int h)
{
    struct conn *c = get(h);
    if (!c)
        return;
    if (c->tls && !c->error) {
        const uint8_t *p;
        size_t n;
        int k;
        tls_goodbye(c->tls);
        while ((n = tls_out(c->tls, &p)) != 0 && (k = tcp_send(c->tcp, p, n)) > 0)
            tls_sent(c->tls, (size_t)k);
    }
    stop(c, E_NOTCONN);
    tls_free(c->tls);
    memset(c, 0, sizeof *c);
}
const char *secure_error_text(int e)
{
    if (e <= T_MEMORY)
        return tls_error_text(e);
    switch (e) {
    case E_NETDOWN: return "This computer is not connected to a network.";
    case E_NOENT: return "There is no computer of that name.";
    case E_TIMEOUT: return "There was no answer.";
    case E_CONNREFUSED: return "The other computer refused the connection.";
    case E_CONNRESET: return "The connection was cut off.";
    case E_HOSTUNREACH: return "The other computer could not be reached.";
    case E_IO: return "This computer's random number generator is not working, so nothing could be kept secret.";
    case E_NOMEM: return "Too many secure connections are open.";
    default: return "The connection did not work.";
    }
}
