#pragma once
/*
 * Secure connections over the network stack (src/net/secure.c): TLS
 * (tls.h) on TCP (net.h), with the name looked up and the date asked for
 * first. Like net.h, nothing here waits: call again later on E_AGAIN.
 */
#include "types.h"

enum { SECURE_MAX = 8 };
int  secure_connect(const char *host, uint16_t port);   /* a handle, or an error */
/* Make a TCP connection that is open and has agreed to it (STARTTLS)
 * secure. On success the connection is this one's from then on. */
int  secure_start(int tcp, const char *host);
/* 0: still being made; 1: open; 2: ended properly; negative: a T_ error (tls.h) or an E_ one */
int  secure_state(int h);
int  secure_send(int h, const void *data, size_t n);    /* bytes taken, E_AGAIN or an error */
int  secure_receive(int h, void *buf, size_t cap);      /* bytes; 0: ended properly; E_AGAIN; an error */
void secure_close(int h);
const char *secure_error_text(int e);

/* The time in UTC, seconds since 1970, from a time server; else from the
 * clock on this computer. The clock itself is not touched. */
extern const char *secure_time_server;                  /* "pool.ntp.org" */
extern uint16_t secure_time_port;                       /* 123 */
/* Asks the time server, even if the time is known already: call again until
 * it is not 0. 1: secure_utc() is fresh; -1: no answer. */
int secure_ask_time(void);
int64_t secure_utc(void);                               /* 0: no time server has told us yet */
