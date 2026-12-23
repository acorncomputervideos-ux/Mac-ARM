#pragma once
/*
 * WPA2-Personal's key exchange, from the side of the computer that joins
 * (IEEE 802.11 12.7.6 and 12.7.7: the 4-way and group key handshakes),
 * for Wi-Fi firmware that leaves it to the host. Key frames in, answers
 * and keys out; nothing here knows the chip. Original code.
 */
#include "types.h"

#define ETHERTYPE_EAPOL 0x888E

struct wpa_sup {
    uint8_t pmk[32], own[6], ap[6];
    uint8_t ie[32], ie_len;             /* the RSN element the association request had */
    uint8_t anonce[32], snonce[32], replay[8];
    uint8_t kck[16], kek[16], tk[16];
    bool have_ptk, seen_mic, installed, have_snonce;
    uint8_t gtk[32], gtk_len, gtk_id, gtk_rsc[8];
    int m1, m3;                         /* how many came, for the log */
};

enum {                                  /* what wpa_input asks for, in this order: */
    WPA_REPLY = 1,                      /* send the reply */
    WPA_SET_PAIR = 2,                   /* then set tk as the pairwise key for ap */
    WPA_SET_GROUP = 4,                  /* set gtk as group key gtk_id */
    WPA_OPEN = 8,                       /* the exchange is complete: data may flow */
};

/* group: the network's group cipher suite type, 4 (CCMP) or 2 (TKIP). */
void wpa_begin(struct wpa_sup *s, const uint8_t pmk[32], const uint8_t own[6], int group);
/* An EAPOL frame (after the Ethernet header) from `from`. The answer goes
 * into reply (EAPOL again; up to 160 bytes). Returns WPA_ bits. */
int wpa_input(struct wpa_sup *s, const uint8_t *p, size_t n, const uint8_t from[6], uint8_t *reply, size_t *nreply);

/* for the tests */
void wpa_prf(const uint8_t *key, size_t nkey, const char *label, const uint8_t *data, size_t n, uint8_t *out, size_t nout);
bool wpa_unwrap(const uint8_t kek[16], const uint8_t *in, size_t n, uint8_t *out);     /* out: n - 8 bytes */
