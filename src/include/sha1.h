#pragma once
/*
 * SHA-1 (FIPS 180-4), HMAC-SHA1 (RFC 2104) and PBKDF2-HMAC-SHA1
 * (RFC 8018), for turning a Wi-Fi passphrase into the WPA2 key:
 * PMK = PBKDF2(passphrase, SSID, 4096, 32) (IEEE 802.11i).
 */
#include "types.h"

struct sha1 {
    uint32_t h[5];
    uint64_t len;
    uint8_t buf[64];
    size_t n;
};

void sha1_init(struct sha1 *s);
void sha1_update(struct sha1 *s, const void *data, size_t n);
void sha1_final(struct sha1 *s, uint8_t out[20]);
void sha1(const void *data, size_t n, uint8_t out[20]);
void hmac_sha1(const void *key, size_t klen, const void *msg, size_t mlen, uint8_t out[20]);
void pbkdf2_sha1(const void *pass, size_t plen, const void *salt, size_t slen,
                 uint32_t iterations, uint8_t *out, size_t outlen);
/* The WPA2 pre-shared key for a passphrase (8-63 characters) or a
 * 64-digit hex key. False if neither. */
bool wpa_psk(const char *pass, const uint8_t *ssid, size_t ssid_len, uint8_t pmk[32]);
