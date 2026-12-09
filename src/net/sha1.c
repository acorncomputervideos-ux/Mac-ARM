/*
 * SHA-1, HMAC-SHA1 and PBKDF2-HMAC-SHA1, written from FIPS 180-4,
 * RFC 2104 and RFC 8018. Used for the WPA2 passphrase (IEEE 802.11i).
 */
#include "sha1.h"
#include "kprintf.h"

static inline uint32_t rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

static void block(struct sha1 *s, const uint8_t *p)
{
    uint32_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 |
               (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 80; i++)
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d);           k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                    k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d);  k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d;                    k = 0xCA62C1D6; }
        uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}

void sha1_init(struct sha1 *s)
{
    s->h[0] = 0x67452301; s->h[1] = 0xEFCDAB89; s->h[2] = 0x98BADCFE;
    s->h[3] = 0x10325476; s->h[4] = 0xC3D2E1F0;
    s->len = 0;
    s->n = 0;
}

void sha1_update(struct sha1 *s, const void *data, size_t n)
{
    const uint8_t *p = data;
    s->len += n;
    while (n) {
        size_t k = MIN(n, 64 - s->n);
        memcpy(s->buf + s->n, p, k);
        s->n += k; p += k; n -= k;
        if (s->n == 64) {
            block(s, s->buf);
            s->n = 0;
        }
    }
}

void sha1_final(struct sha1 *s, uint8_t out[20])
{
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80;
    sha1_update(s, &pad, 1);
    pad = 0;
    while (s->n != 56)
        sha1_update(s, &pad, 1);
    uint8_t l[8];
    for (int i = 0; i < 8; i++)
        l[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha1_update(s, l, 8);
    for (int i = 0; i < 5; i++) {
        out[4 * i] = (uint8_t)(s->h[i] >> 24);
        out[4 * i + 1] = (uint8_t)(s->h[i] >> 16);
        out[4 * i + 2] = (uint8_t)(s->h[i] >> 8);
        out[4 * i + 3] = (uint8_t)s->h[i];
    }
}

void sha1(const void *data, size_t n, uint8_t out[20])
{
    struct sha1 s;
    sha1_init(&s);
    sha1_update(&s, data, n);
    sha1_final(&s, out);
}

void hmac_sha1(const void *key, size_t klen, const void *msg, size_t mlen, uint8_t out[20])
{
    uint8_t k[64] = {0}, pad[64], inner[20];
    if (klen > 64)
        sha1(key, klen, k);
    else
        memcpy(k, key, klen);
    struct sha1 s;
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
    sha1_init(&s);
    sha1_update(&s, pad, 64);
    sha1_update(&s, msg, mlen);
    sha1_final(&s, inner);
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5C;
    sha1_init(&s);
    sha1_update(&s, pad, 64);
    sha1_update(&s, inner, 20);
    sha1_final(&s, out);
}

void pbkdf2_sha1(const void *pass, size_t plen, const void *salt, size_t slen,
                 uint32_t iterations, uint8_t *out, size_t outlen)
{
    uint8_t msg[64 + 4], u[20], t[20];
    if (slen > 64)
        slen = 64;
    memcpy(msg, salt, slen);
    for (uint32_t blk = 1; outlen; blk++) {
        msg[slen] = (uint8_t)(blk >> 24); msg[slen + 1] = (uint8_t)(blk >> 16);
        msg[slen + 2] = (uint8_t)(blk >> 8); msg[slen + 3] = (uint8_t)blk;
        hmac_sha1(pass, plen, msg, slen + 4, u);
        memcpy(t, u, 20);
        for (uint32_t i = 1; i < iterations; i++) {
            hmac_sha1(pass, plen, u, 20, u);
            for (int j = 0; j < 20; j++) t[j] ^= u[j];
        }
        size_t k = MIN(outlen, (size_t)20);
        memcpy(out, t, k);
        out += k; outlen -= k;
    }
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool wpa_psk(const char *pass, const uint8_t *ssid, size_t ssid_len, uint8_t pmk[32])
{
    size_t n = strlen(pass);
    if (n == 64) {
        for (int i = 0; i < 32; i++) {
            int hi = hexval(pass[2 * i]), lo = hexval(pass[2 * i + 1]);
            if (hi < 0 || lo < 0)
                return false;
            pmk[i] = (uint8_t)(hi << 4 | lo);
        }
        return true;
    }
    if (n < 8 || n > 63)
        return false;
    pbkdf2_sha1(pass, n, ssid, ssid_len, 4096, pmk, 32);
    return true;
}
