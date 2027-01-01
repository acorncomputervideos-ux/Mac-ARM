#pragma once
/*
 * Secure connections: a TLS 1.3 client (RFC 8446), which makes do with TLS
 * 1.2 (RFC 5246) where the server has nothing newer, with its checking of
 * certificates (RFC 5280), in src/net/tls.c; docs/TLS.md. It does no
 * networking: bytes from the other side go in, bytes for it come out.
 *
 *     struct tls *t = tls_new("example.org", now, random);
 *     tls_out(t, &p)  -> n bytes to send; tls_sent(t, n) when they went
 *     tls_feed(t, data, n)      what came; 0 or a T_ error
 *     tls_ready(t)              the handshake is done and the name is proven
 *     tls_write(t, data, n)     bytes taken; tls_read(t, buf, cap) bytes got
 *
 * Any error is final. Only X25519 and P-256, ChaCha20-Poly1305 and
 * AES-128-GCM; no session is resumed; certificates are not looked up in
 * revocation lists.
 */
#include "types.h"

enum tls_error {
    T_OK = 0, T_MEMORY = -200, T_PROTOCOL = -201,       /* not TLS, or broken */
    T_VERSION = -202,                   /* the server has nothing in common with us (TLS 1.1, or no cipher of ours) */
    T_REFUSED = -203,                   /* it sent an alert */
    T_TAMPERED = -204,                  /* a seal was broken */
    T_UNTRUSTED = -205,                 /* no root we know vouches for it */
    T_NAME = -206,                      /* a good certificate, for somebody else */
    T_DATE = -207,                      /* out of date, or our clock is wrong */
    T_CERT = -208,                      /* a bad signature, or a certificate that makes no sense */
};
const char *tls_error_text(int e);      /* a sentence for people */

struct tls;
/* now: seconds since 1970 (UTC); random: 64 bytes nobody can guess. */
struct tls *tls_new(const char *host, int64_t now, const uint8_t random[64]);
void tls_free(struct tls *t);
int  tls_feed(struct tls *t, const uint8_t *data, size_t n);
size_t tls_out(struct tls *t, const uint8_t **p);
void tls_sent(struct tls *t, size_t n);
bool tls_ready(const struct tls *t);
int  tls_version(const struct tls *t);  /* 13 or 12; 0: not known yet */
int  tls_error(const struct tls *t);
bool tls_ended(const struct tls *t);    /* the other side said goodbye, properly */
size_t tls_unread(const struct tls *t);
size_t tls_room(const struct tls *t);   /* the most tls_feed will take now without losing any */
int  tls_write(struct tls *t, const void *data, size_t n);
int  tls_read(struct tls *t, void *buf, size_t cap);
void tls_goodbye(struct tls *t);

/* The certificates trusted from the start: src/net/roots.c, made by
 * tools/mkroots.py. Each: the subject's SHA-256, a kind, and the key. */
extern const uint8_t tls_roots[];
extern const uint32_t tls_roots_size;
extern const uint8_t *tls_extra_roots;  /* one more list, for tests; or NULL */
extern uint32_t tls_extra_roots_size;
