/* HTTPS transport for the Web Browser, using BearSSL's TLS 1.2 client. */
#include "ninefold.h"
#include "bearssl.h"
#include "errors.h"

#include "trust_anchors.inc"

static br_ssl_client_context client;
static br_x509_minimal_context x509;
static unsigned char io_buffer[BR_SSL_BUFSIZE_BIDI];
static bool tls_active;

static int tls_pump(int conn)
{
    for (int rounds = 0; rounds < 32; rounds++) {
        unsigned state = br_ssl_engine_current_state(&client.eng);
        if (state & BR_SSL_CLOSED)
            return br_ssl_engine_last_error(&client.eng) ? -1 : 1;
        if (state & BR_SSL_SENDREC) {
            size_t n;
            unsigned char *p = br_ssl_engine_sendrec_buf(&client.eng, &n);
            int k = NetTCPSend(conn, p, (int)n);
            if (k == E_AGAIN || k == 0)
                return 0;
            if (k < 0)
                return -1;
            br_ssl_engine_sendrec_ack(&client.eng, (size_t)k);
            continue;
        }
        if (state & BR_SSL_RECVREC) {
            size_t n;
            unsigned char *p = br_ssl_engine_recvrec_buf(&client.eng, &n);
            int k = NetTCPReceive(conn, p, (int)n);
            if (k == E_AGAIN)
                return 0;
            if (k <= 0)
                return -1;
            br_ssl_engine_recvrec_ack(&client.eng, (size_t)k);
            continue;
        }
        return 1;
    }
    return 1;
}

/* Clock UI stores local Mac seconds. Certificate checks use UTC; Ninefold
 * currently has no timezone setting, so users must set Date & Time to UTC. */
static void tls_set_validation_time(void)
{
    uint32_t mac = NetGetTime();
    uint32_t days = 695420u + mac / 86400u;
    uint32_t secs = mac % 86400u;
    br_x509_minimal_set_time(&x509, days, secs);
}

int browser_tls_start(const char *host)
{
    unsigned char entropy[32];
    tls_active = false;
    if (!host || !*host || !NetClockIsSet())
        return -1;
    if (NetGetRandom(entropy, sizeof entropy) != 0)
        return -1;

    br_ssl_client_init_full(&client, &x509, TAs, TAs_NUM);
    br_ssl_engine_set_versions(&client.eng, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_buffer(&client.eng, io_buffer, sizeof io_buffer, 1);
    tls_set_validation_time();
    br_ssl_engine_inject_entropy(&client.eng, entropy, sizeof entropy);
    memset(entropy, 0, sizeof entropy);
    if (!br_ssl_client_reset(&client, host, 0))
        return -1;
    tls_active = true;
    return 0;
}

int browser_tls_handshake(int conn)
{
    if (!tls_active)
        return -1;
    int p = tls_pump(conn);
    unsigned state = br_ssl_engine_current_state(&client.eng);
    if (state & BR_SSL_CLOSED)
        return -1;
    if (state & (BR_SSL_SENDAPP | BR_SSL_RECVAPP))
        return 1;
    return p < 0 ? -1 : 0;
}

int browser_tls_send(int conn, const void *data, int len)
{
    if (!tls_active || len < 0 || (len && !data))
        return -1;
    if (tls_pump(conn) < 0)
        return -1;
    size_t cap;
    unsigned char *p = br_ssl_engine_sendapp_buf(&client.eng, &cap);
    if (!p || !cap)
        return E_AGAIN;
    size_t n = (size_t)len < cap ? (size_t)len : cap;
    memcpy(p, data, n);
    if (n)
        br_ssl_engine_sendapp_ack(&client.eng, n);
    (void)tls_pump(conn);
    return (int)n;
}

int browser_tls_receive(int conn, void *data, int cap)
{
    if (!tls_active || cap < 0 || (cap && !data))
        return -1;
    if (tls_pump(conn) < 0)
        return -1;
    unsigned state = br_ssl_engine_current_state(&client.eng);
    if (state & BR_SSL_CLOSED)
        return br_ssl_engine_last_error(&client.eng) ? -1 : 0;
    size_t n;
    unsigned char *p = br_ssl_engine_recvapp_buf(&client.eng, &n);
    if (!p || !n)
        return E_AGAIN;
    if (n > (size_t)cap)
        n = (size_t)cap;
    memcpy(data, p, n);
    br_ssl_engine_recvapp_ack(&client.eng, n);
    return (int)n;
}

void browser_tls_close(void)
{
    tls_active = false;
}
