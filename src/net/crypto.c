/*
 * The arithmetic of secure connections: see crypto.h and docs/TLS.md.
 * Original code, from the standards named there. tests/host/test_tls.c
 * sets it against OpenSSL.
 */
#include "crypto.h"
#include "kprintf.h"

typedef unsigned __int128 u128;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static void put_be32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i)); }
static void put_be64(uint8_t *p, uint64_t v) { put_be32(p, (uint32_t)(v >> 32)); put_be32(p + 4, (uint32_t)v); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static void put_le32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }

void crypto_wipe(void *p, size_t n)
{
    volatile uint8_t *q = p;
    while (n--)
        *q++ = 0;
}
static bool same(const uint8_t *a, const uint8_t *b, size_t n)          /* in even time */
{
    uint8_t d = 0;
    while (n--)
        d |= *a++ ^ *b++;
    return !d;
}

/* ---- SHA-2: SHA-256's constants are the top halves of SHA-512's ---- */
static const uint64_t K[80] = {
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc, 0x3956c25bf348b538, 0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118,
    0xd807aa98a3030242, 0x12835b0145706fbe, 0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2, 0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235, 0xc19bf174cf692694,
    0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65, 0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5,
    0x983e5152ee66dfab, 0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725, 0x06ca6351e003826f, 0x142929670a0e6e70,
    0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed, 0x53380d139d95b3df, 0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218, 0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8,
    0x19a4c116b8d2d0c8, 0x1e376c085141ab53, 0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373, 0x682e6ff3d6b2b8a3,
    0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec, 0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b,
    0xca273eceea26619c, 0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba, 0x0a637dc5a2c898a6, 0x113f9804bef90dae, 0x1b710b35131c471b,
    0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc, 0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817,
};
void sha2_init(struct sha2 *s, int bits)
{
    static const uint64_t start[3][8] = {
        { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 },
        { 0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17, 0x152fecd8f70e5939, 0x67332667ffc00b31, 0x8eb44a8768581511, 0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4 },
        { 0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1, 0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179 },
    };
    memcpy(s->h, start[bits == 256 ? 0 : bits == 384 ? 1 : 2], sizeof s->h);
    s->len = s->n = 0;
    s->bits = bits;
}
#define R32(x, n) ((uint32_t)(x) >> (n) | (uint32_t)(x) << (32 - (n)))
#define R64(x, n) ((x) >> (n) | (x) << (64 - (n)))
static void sha_block(struct sha2 *s, const uint8_t *p)
{
    if (s->bits == 256) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++)
            w[i] = be32(p + 4 * i);
        for (int i = 16; i < 64; i++)
            w[i] = (R32(w[i - 2], 17) ^ R32(w[i - 2], 19) ^ w[i - 2] >> 10) + w[i - 7] + (R32(w[i - 15], 7) ^ R32(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 16];
        for (int i = 0; i < 8; i++)
            v[i] = (uint32_t)s->h[i];
        for (int i = 0; i < 64; i++) {
            uint32_t t1 = v[7] + (R32(v[4], 6) ^ R32(v[4], 11) ^ R32(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + (uint32_t)(K[i] >> 32) + w[i];
            uint32_t t2 = (R32(v[0], 2) ^ R32(v[0], 13) ^ R32(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int k = 7; k; k--)
                v[k] = v[k - 1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; i++)
            s->h[i] = (uint32_t)(s->h[i] + v[i]);
        return;
    }
    uint64_t w[80], v[8];
    for (int i = 0; i < 16; i++)
        w[i] = be64(p + 8 * i);
    for (int i = 16; i < 80; i++)
        w[i] = (R64(w[i - 2], 19) ^ R64(w[i - 2], 61) ^ w[i - 2] >> 6) + w[i - 7] + (R64(w[i - 15], 1) ^ R64(w[i - 15], 8) ^ w[i - 15] >> 7) + w[i - 16];
    memcpy(v, s->h, sizeof v);
    for (int i = 0; i < 80; i++) {
        uint64_t t1 = v[7] + (R64(v[4], 14) ^ R64(v[4], 18) ^ R64(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint64_t t2 = (R64(v[0], 28) ^ R64(v[0], 34) ^ R64(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        for (int k = 7; k; k--)
            v[k] = v[k - 1];
        v[4] += t1;
        v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++)
        s->h[i] += v[i];
}
void sha2_add(struct sha2 *s, const void *data, size_t n)
{
    const uint8_t *p = data;
    uint32_t size = s->bits == 256 ? 64 : 128;
    s->len += n;
    while (n) {
        uint32_t k = size - s->n;
        if (k > n)
            k = (uint32_t)n;
        memcpy(s->buf + s->n, p, k);
        s->n += k;
        p += k;
        n -= k;
        if (s->n == size) {
            sha_block(s, s->buf);
            s->n = 0;
        }
    }
}
int sha2_end(struct sha2 *s, uint8_t *out)
{
    uint32_t size = s->bits == 256 ? 64 : 128;
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80;
    sha2_add(s, &pad, 1);
    pad = 0;
    uint32_t tail = size / 8;           /* the length's place: 8 or 16 bytes */
    while (s->n != size - tail)
        sha2_add(s, &pad, 1);
    uint8_t end[16] = { 0 };
    put_be64(end + tail - 8, bits);     /* (a length of 2^64 bits or more does not happen here) */
    sha2_add(s, end, tail);
    int n = s->bits / 8;
    for (int i = 0; i < n; i++)
        out[i] = s->bits == 256 ? (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4))) : (uint8_t)(s->h[i / 8] >> (56 - 8 * (i % 8)));
    return n;
}
int sha2(int bits, const void *data, size_t n, uint8_t *out)
{
    struct sha2 s;
    sha2_init(&s, bits);
    sha2_add(&s, data, n);
    return sha2_end(&s, out);
}

static void hmac2(const uint8_t *key, size_t nkey, const void *a, size_t na, const void *b, size_t nb, uint8_t out[32])
{
    uint8_t k[64] = { 0 };
    struct sha2 s;
    if (nkey > 64)
        sha2(256, key, nkey, k);
    else
        memcpy(k, key, nkey);
    for (int i = 0; i < 64; i++)
        k[i] ^= 0x36;
    sha2_init(&s, 256);
    sha2_add(&s, k, 64);
    sha2_add(&s, a, na);
    sha2_add(&s, b, nb);
    sha2_end(&s, out);
    for (int i = 0; i < 64; i++)
        k[i] ^= 0x36 ^ 0x5c;
    sha2_init(&s, 256);
    sha2_add(&s, k, 64);
    sha2_add(&s, out, 32);
    sha2_end(&s, out);
    crypto_wipe(k, sizeof k);
    crypto_wipe(&s, sizeof s);
}
void hmac_sha256(const uint8_t *key, size_t nkey, const void *data, size_t n, uint8_t out[32]) { hmac2(key, nkey, data, n, "", 0, out); }
void hkdf_expand(const uint8_t key[32], const void *info, size_t ninfo, uint8_t *out, size_t n)
{
    uint8_t t[32], buf[32 + 256 + 1];
    size_t have = 0;
    for (uint8_t i = 1; n && i < 3; i++) {
        memcpy(buf, t, have);
        size_t k = MIN(ninfo, (size_t)256);
        memcpy(buf + have, info, k);
        buf[have + k] = i;
        hmac_sha256(key, 32, buf, have + k + 1, t);
        have = 32;
        k = MIN(n, (size_t)32);
        memcpy(out, t, k);
        out += k;
        n -= k;
    }
    crypto_wipe(t, sizeof t);
    crypto_wipe(buf, sizeof buf);
}

/* ---- ChaCha20 and Poly1305 ---- */
static uint32_t rol(uint32_t x, int n) { return x << n | x >> (32 - n); }
#define QR(a, b, c, d) (a += b, d = rol(d ^ a, 16), c += d, b = rol(b ^ c, 12), a += b, d = rol(d ^ a, 8), c += d, b = rol(b ^ c, 7))
static void chacha_block(const uint8_t key[32], uint32_t count, const uint8_t nonce[12], uint8_t out[64])
{
    uint32_t s[16] = { 0x61707865, 0x3320646e, 0x79622d32, 0x6b206574 }, x[16];
    for (int i = 0; i < 8; i++)
        s[4 + i] = le32(key + 4 * i);
    s[12] = count;
    for (int i = 0; i < 3; i++)
        s[13 + i] = le32(nonce + 4 * i);
    memcpy(x, s, sizeof x);
    for (int i = 0; i < 10; i++) {
        QR(x[0], x[4], x[8], x[12]);
        QR(x[1], x[5], x[9], x[13]);
        QR(x[2], x[6], x[10], x[14]);
        QR(x[3], x[7], x[11], x[15]);
        QR(x[0], x[5], x[10], x[15]);
        QR(x[1], x[6], x[11], x[12]);
        QR(x[2], x[7], x[8], x[13]);
        QR(x[3], x[4], x[9], x[14]);
    }
    for (int i = 0; i < 16; i++)
        put_le32(out + 4 * i, x[i] + s[i]);
}
struct poly { uint32_t r[5], h[5], pad[4]; };
static void poly_blocks(struct poly *p, const uint8_t *m, size_t n)     /* padded with zeros to 16, as RFC 8439 wants */
{
    for (size_t at = 0; at < n; at += 16) {
        uint8_t b[17] = { 0 };
        memcpy(b, m + at, MIN(n - at, (size_t)16));
        b[16] = 1;
        uint32_t *h = p->h, *r = p->r;
        h[0] += le32(b) & 0x3ffffff;
        h[1] += le32(b + 3) >> 2 & 0x3ffffff;
        h[2] += le32(b + 6) >> 4 & 0x3ffffff;
        h[3] += le32(b + 9) >> 6 & 0x3ffffff;
        h[4] += le32(b + 12) >> 8 | (uint32_t)b[16] << 24;
        uint64_t d[5];
        for (int i = 0; i < 5; i++) {
            d[i] = 0;
            for (int j = 0; j < 5; j++)
                d[i] += (uint64_t)h[j] * (j <= i ? r[i - j] : 5 * r[5 + i - j]);
        }
        uint64_t c = 0;
        for (int i = 0; i < 5; i++) {
            d[i] += c;
            h[i] = (uint32_t)d[i] & 0x3ffffff;
            c = d[i] >> 26;
        }
        h[0] += (uint32_t)(c * 5);
        h[1] += h[0] >> 26;
        h[0] &= 0x3ffffff;
    }
}
static void poly_tag(const uint8_t key[32], const void *ad, size_t nad, const uint8_t *data, size_t n, uint8_t tag[16])
{
    struct poly p = { 0 };
    p.r[0] = le32(key) & 0x3ffffff;
    p.r[1] = le32(key + 3) >> 2 & 0x3ffff03;
    p.r[2] = le32(key + 6) >> 4 & 0x3ffc0ff;
    p.r[3] = le32(key + 9) >> 6 & 0x3f03fff;
    p.r[4] = le32(key + 12) >> 8 & 0x00fffff;
    poly_blocks(&p, ad, nad);
    poly_blocks(&p, data, n);
    uint8_t len[16] = { 0 };
    put_le32(len, (uint32_t)nad);
    put_le32(len + 8, (uint32_t)n);
    poly_blocks(&p, len, 16);
    uint32_t *h = p.h, c = 0, g[5];
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 5; i++) {
            h[i] += c;
            c = h[i] >> 26;
            h[i] &= 0x3ffffff;
        }
        c *= 5;
    }
    h[0] += c;
    c = 5;                              /* h - (2^130 - 5), kept if it is not negative */
    for (int i = 0; i < 5; i++) {
        g[i] = h[i] + c;
        c = g[i] >> 26;
        g[i] &= 0x3ffffff;
    }
    uint32_t keep = 0 - c;              /* all ones: h was too big */
    for (int i = 0; i < 5; i++)
        h[i] = (h[i] & ~keep) | (g[i] & keep);
    uint32_t w[4] = { h[0] | h[1] << 26, h[1] >> 6 | h[2] << 20, h[2] >> 12 | h[3] << 14, h[3] >> 18 | h[4] << 8 };
    uint64_t f = 0;
    for (int i = 0; i < 4; i++) {
        f += (uint64_t)w[i] + le32(key + 16 + 4 * i);
        put_le32(tag + 4 * i, (uint32_t)f);
        f >>= 32;
    }
    crypto_wipe(&p, sizeof p);
}

/* ---- AES-128 and GCM ---- */
static uint8_t sbox[256];
static uint8_t xt(uint8_t x) { return (uint8_t)(x << 1 ^ (x >> 7) * 0x1b); }
static void make_sbox(void)
{
    uint8_t p = 1, q = 1;               /* p runs through the field by 3, q by its inverse */
    do {
        p = (uint8_t)(p ^ xt(p));
        q ^= (uint8_t)(q << 1);
        q ^= (uint8_t)(q << 2);
        q ^= (uint8_t)(q << 4);
        if (q & 0x80)
            q ^= 0x09;
        uint8_t x = (uint8_t)(q ^ (q << 1 | q >> 7) ^ (q << 2 | q >> 6) ^ (q << 3 | q >> 5) ^ (q << 4 | q >> 4));
        sbox[p] = x ^ 0x63;
    } while (p != 1);
    sbox[0] = 0x63;
}
static void aes_block(const struct aead *a, const uint8_t in[16], uint8_t out[16])
{
    uint8_t s[16], t[16];
    for (int i = 0; i < 16; i++)
        s[i] = in[i] ^ a->round[0][i];
    for (int r = 1; r <= 10; r++) {
        for (int i = 0; i < 16; i++)    /* bytes swapped, rows turned */
            t[i] = sbox[s[(i + 4 * (i % 4)) % 16]];
        for (int c = 0; c < 16 && r < 10; c += 4) {
            uint8_t all = t[c] ^ t[c + 1] ^ t[c + 2] ^ t[c + 3], first = t[c];
            for (int i = 0; i < 4; i++) {
                uint8_t next = i == 3 ? first : t[c + i + 1];
                t[c + i] ^= all ^ xt(t[c + i] ^ next);
            }
        }
        for (int i = 0; i < 16; i++)
            s[i] = t[i] ^ a->round[r][i];
    }
    memcpy(out, s, 16);
}
static void ghash(const struct aead *a, uint64_t y[2], const uint8_t *p, size_t n)
{
    for (size_t at = 0; at < n; at += 16) {
        uint8_t b[16] = { 0 };
        memcpy(b, p + at, MIN(n - at, (size_t)16));
        uint64_t xh = y[0] ^ be64(b), xl = y[1] ^ be64(b + 8), vh = a->hh, vl = a->hl, zh = 0, zl = 0;
        for (int i = 0; i < 128; i++) {
            uint64_t bit = 0 - (i < 64 ? xh >> (63 - i) & 1 : xl >> (127 - i) & 1);
            zh ^= vh & bit;
            zl ^= vl & bit;
            uint64_t low = 0 - (vl & 1);
            vl = vl >> 1 | vh << 63;
            vh = vh >> 1 ^ (low & 0xe100000000000000);
        }
        y[0] = zh;
        y[1] = zl;
    }
}
static void gcm_tag(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, const uint8_t *data, size_t n, uint8_t tag[16])
{
    uint64_t y[2] = { 0, 0 };
    uint8_t b[16];
    ghash(a, y, ad, nad);
    ghash(a, y, data, n);
    put_be64(b, (uint64_t)nad * 8);
    put_be64(b + 8, (uint64_t)n * 8);
    ghash(a, y, b, 16);
    memcpy(b, nonce, 12);
    put_be32(b + 12, 1);
    aes_block(a, b, b);
    put_be64(tag, y[0]);
    put_be64(tag + 8, y[1]);
    for (int i = 0; i < 16; i++)
        tag[i] ^= b[i];
}

void aead_key(struct aead *a, int kind, const uint8_t *key)
{
    memset(a, 0, sizeof *a);
    a->kind = kind;
    memcpy(a->key, key, kind == AEAD_CHACHA ? 32 : 16);
    if (kind == AEAD_CHACHA)
        return;
    if (!sbox[0])
        make_sbox();
    uint8_t *w = a->round[0], rc = 1;
    memcpy(w, key, 16);
    for (int i = 16; i < 176; i += 4) {
        uint8_t t[4];
        memcpy(t, w + i - 4, 4);
        if (i % 16 == 0) {
            uint8_t first = t[0];
            t[0] = sbox[t[1]] ^ rc;
            t[1] = sbox[t[2]];
            t[2] = sbox[t[3]];
            t[3] = sbox[first];
            rc = xt(rc);
        }
        for (int k = 0; k < 4; k++)
            w[i + k] = w[i + k - 16] ^ t[k];
    }
    uint8_t h[16] = { 0 };
    aes_block(a, h, h);
    a->hh = be64(h);
    a->hl = be64(h + 8);
}
static void stream(const struct aead *a, const uint8_t nonce[12], uint8_t *data, size_t n)
{
    uint8_t ks[64], ctr[16];
    size_t step = a->kind == AEAD_CHACHA ? 64 : 16;
    memcpy(ctr, nonce, 12);
    for (size_t at = 0; at < n; at += step) {
        if (step == 64) {
            chacha_block(a->key, (uint32_t)(1 + at / 64), nonce, ks);
        } else {
            put_be32(ctr + 12, (uint32_t)(2 + at / 16));
            aes_block(a, ctr, ks);
        }
        for (size_t i = 0; i < step && at + i < n; i++)
            data[at + i] ^= ks[i];
    }
    crypto_wipe(ks, sizeof ks);
}
static void tag_of(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, const uint8_t *data, size_t n, uint8_t tag[16])
{
    if (a->kind == AEAD_CHACHA) {
        uint8_t k[64];
        chacha_block(a->key, 0, nonce, k);
        poly_tag(k, ad, nad, data, n, tag);
        crypto_wipe(k, sizeof k);
    } else {
        gcm_tag(a, nonce, ad, nad, data, n, tag);
    }
}
void aead_seal(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, uint8_t *data, size_t n, uint8_t tag[16])
{
    stream(a, nonce, data, n);
    tag_of(a, nonce, ad, nad, data, n, tag);
}
bool aead_open(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, uint8_t *data, size_t n, const uint8_t tag[16])
{
    uint8_t want[16];
    tag_of(a, nonce, ad, nad, data, n, want);
    if (!same(want, tag, 16))
        return false;
    stream(a, nonce, data, n);
    return true;
}

/* ---- X25519: numbers mod 2^255 - 19 in five parts of 51 bits ---- */
typedef uint64_t fe[5];
#define M51 0x7ffffffffffffull
static void fe_carry(fe r, u128 t[5])
{
    uint64_t c = 0;
    for (int i = 0; i < 5; i++) {
        t[i] += c;
        r[i] = (uint64_t)t[i] & M51;
        c = (uint64_t)(t[i] >> 51);
    }
    r[0] += c * 19;
    r[1] += r[0] >> 51;
    r[0] &= M51;
}
static void fe_mul(fe r, const fe a, const fe b)
{
    u128 t[5];
    for (int i = 0; i < 5; i++) {
        t[i] = 0;
        for (int j = 0; j < 5; j++)
            t[i] += (u128)a[j] * (j <= i ? b[i - j] : 19 * b[5 + i - j]);
    }
    fe_carry(r, t);
}
static void fe_add(fe r, const fe a, const fe b) { for (int i = 0; i < 5; i++) r[i] = a[i] + b[i]; }
static void fe_sub(fe r, const fe a, const fe b)        /* + 2p, so that nothing is negative */
{
    u128 t[5];
    for (int i = 0; i < 5; i++)
        t[i] = a[i] + (i ? 0xffffffffffffeull : 0xfffffffffffdaull) * 2 - b[i];
    fe_carry(r, t);
}
static void fe_swap(fe a, fe b, uint64_t yes)
{
    for (int i = 0; i < 5; i++) {
        uint64_t d = (a[i] ^ b[i]) & (0 - yes);
        a[i] ^= d;
        b[i] ^= d;
    }
}
bool x25519(uint8_t out[32], const uint8_t k[32], const uint8_t *u)
{
    uint8_t e[32], ub[32] = { 9 };
    memcpy(e, k, 32);
    e[0] &= 248;
    e[31] = (e[31] & 127) | 64;
    if (u)
        memcpy(ub, u, 32);
    ub[31] &= 127;
    fe x1, x2 = { 1 }, z2 = { 0 }, x3, z3 = { 1 }, a, b, aa, bb, c, d, da, cb, t;
    for (int i = 0; i < 5; i++) {
        int bit = 51 * i, at = MIN(bit / 8, 24);
        uint64_t w = (uint64_t)le32(ub + at + 4) << 32 | le32(ub + at);
        x1[i] = w >> (bit - 8 * at) & M51;
    }
    memcpy(x3, x1, sizeof x3);
    uint64_t swap = 0;
    for (int i = 254; i >= 0; i--) {
        uint64_t bit = e[i / 8] >> (i % 8) & 1;
        fe_swap(x2, x3, swap ^ bit);
        fe_swap(z2, z3, swap ^ bit);
        swap = bit;
        fe_add(a, x2, z2);
        fe_sub(b, x2, z2);
        fe_add(c, x3, z3);
        fe_sub(d, x3, z3);
        fe_mul(da, d, a);
        fe_mul(cb, c, b);
        fe_mul(aa, a, a);
        fe_mul(bb, b, b);
        fe_add(t, da, cb);
        fe_mul(x3, t, t);
        fe_sub(t, da, cb);
        fe_mul(t, t, t);
        fe_mul(z3, t, x1);
        fe_mul(x2, aa, bb);
        fe_sub(t, aa, bb);
        fe small = { 121665 };
        fe_mul(z2, t, small);
        fe_add(z2, z2, aa);
        fe_mul(z2, z2, t);
    }
    fe_swap(x2, x3, swap);
    fe_swap(z2, z3, swap);
    fe inv = { 1 };                     /* z^(p - 2): every bit set but 2 and 4 */
    for (int i = 254; i >= 0; i--) {
        fe_mul(inv, inv, inv);
        if (i != 2 && i != 4)
            fe_mul(inv, inv, z2);
    }
    fe_mul(x2, x2, inv);
    uint64_t q = (x2[0] + 19) >> 51;    /* down to the smallest form */
    for (int i = 1; i < 5; i++)
        q = (x2[i] + q) >> 51;
    x2[0] += 19 * q;
    for (int i = 0; i < 5; i++) {
        if (i < 4)
            x2[i + 1] += x2[i] >> 51;
        x2[i] &= M51;
    }
    memset(out, 0, 32);
    for (int i = 0; i < 255; i++)
        out[i / 8] |= (uint8_t)((x2[i / 51] >> (i % 51) & 1) << (i % 8));
    uint8_t any = 0;
    for (int i = 0; i < 32; i++)
        any |= out[i];
    crypto_wipe(e, sizeof e);
    crypto_wipe(x2, sizeof x2);
    crypto_wipe(z2, sizeof z2);
    crypto_wipe(x3, sizeof x3);
    crypto_wipe(z3, sizeof z3);
    return any;
}

/* ---- big numbers for checking signatures (nothing secret): Montgomery ---- */
enum { LIMBS = 64 };                    /* 4096 bits */
struct mod { int n; uint64_t m[LIMBS], rr[LIMBS], inv; };       /* rr: R^2 mod m; inv: -1/m mod 2^64 */

static int big_cmp(const uint64_t *a, const uint64_t *b, int n)
{
    while (n--)
        if (a[n] != b[n])
            return a[n] > b[n] ? 1 : -1;
    return 0;
}
static uint64_t big_sub(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
    uint64_t borrow = 0;
    for (int i = 0; i < n; i++) {
        u128 t = (u128)a[i] - b[i] - borrow;
        r[i] = (uint64_t)t;
        borrow = (uint64_t)(t >> 64) & 1;
    }
    return borrow;
}
static uint64_t big_add(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
    uint64_t carry = 0;
    for (int i = 0; i < n; i++) {
        u128 t = (u128)a[i] + b[i] + carry;
        r[i] = (uint64_t)t;
        carry = (uint64_t)(t >> 64);
    }
    return carry;
}
static bool big_zero(const uint64_t *a, int n) { while (n--) if (a[n]) return false; return true; }
static bool big_load(uint64_t *r, int n, const uint8_t *p, size_t len)          /* big-endian; false: too big */
{
    while (len && !*p)
        p++, len--;
    if (len > (size_t)n * 8)
        return false;
    memset(r, 0, (size_t)n * 8);
    for (size_t i = 0; i < len; i++)
        r[i / 8] |= (uint64_t)p[len - 1 - i] << (8 * (i % 8));
    return true;
}
static void mod_add(const struct mod *m, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
    if (big_add(r, a, b, m->n) || big_cmp(r, m->m, m->n) >= 0)
        big_sub(r, r, m->m, m->n);
}
static void mod_sub(const struct mod *m, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
    if (big_sub(r, a, b, m->n))
        big_add(r, r, m->m, m->n);
}
static void mod_mul(const struct mod *m, uint64_t *r, const uint64_t *a, const uint64_t *b)     /* a b / R */
{
    uint64_t t[LIMBS + 2];
    int n = m->n;
    memset(t, 0, (size_t)(n + 2) * 8);
    for (int i = 0; i < n; i++) {
        uint64_t c = 0;
        for (int j = 0; j < n; j++) {
            u128 x = (u128)a[j] * b[i] + t[j] + c;
            t[j] = (uint64_t)x;
            c = (uint64_t)(x >> 64);
        }
        u128 x = (u128)t[n] + c;
        t[n] = (uint64_t)x;
        t[n + 1] = (uint64_t)(x >> 64);
        uint64_t q = t[0] * m->inv;
        x = (u128)q * m->m[0] + t[0];
        c = (uint64_t)(x >> 64);
        for (int j = 1; j < n; j++) {
            x = (u128)q * m->m[j] + t[j] + c;
            t[j - 1] = (uint64_t)x;
            c = (uint64_t)(x >> 64);
        }
        x = (u128)t[n] + c;
        t[n - 1] = (uint64_t)x;
        t[n] = t[n + 1] + (uint64_t)(x >> 64);
    }
    if (t[n] || big_cmp(t, m->m, n) >= 0)
        big_sub(r, t, m->m, n);
    else
        memcpy(r, t, (size_t)n * 8);
}
static bool mod_init(struct mod *m)                     /* n and m set; m odd */
{
    int n = m->n;
    if (!(m->m[0] & 1) || !m->m[n - 1])
        return false;
    uint64_t x = 1;
    for (int i = 0; i < 6; i++)
        x *= 2 - m->m[0] * x;
    m->inv = 0 - x;
    uint64_t *r = m->rr;                /* 1, doubled 2 * 64 n times */
    memset(r, 0, (size_t)n * 8);
    r[0] = 1;
    for (int i = 0; i < 128 * n; i++)
        mod_add(m, r, r, r);
    return true;
}
static void mod_in(const struct mod *m, uint64_t *r, const uint64_t *a) { mod_mul(m, r, a, m->rr); }
static void mod_out(const struct mod *m, uint64_t *r, const uint64_t *a)
{
    uint64_t one[LIMBS] = { 1 };
    mod_mul(m, r, a, one);
}
static void mod_pow(const struct mod *m, uint64_t *r, const uint64_t *a, const uint64_t *e, int bits)   /* all in Montgomery's form */
{
    uint64_t x[LIMBS], one[LIMBS] = { 1 };
    mod_in(m, x, one);
    for (int i = bits - 1; i >= 0; i--) {
        mod_mul(m, x, x, x);
        if (e[i / 64] >> (i % 64) & 1)
            mod_mul(m, x, x, a);
    }
    memcpy(r, x, (size_t)m->n * 8);
}

/* sig^e mod n, as nmod bytes */
static bool rsa_open(const uint8_t *mod, size_t nmod, uint32_t e, const uint8_t *sig, size_t nsig, uint8_t *out)
{
    struct mod m;
    uint64_t s[LIMBS], ee[1] = { e };
    while (nmod && !*mod)
        mod++, nmod--;
    if (nmod < 128 || nmod > LIMBS * 8 || nsig != nmod || e < 3 || !(e & 1))
        return false;
    m.n = (int)((nmod + 7) / 8);
    if (!big_load(m.m, m.n, mod, nmod) || !mod_init(&m) || !big_load(s, m.n, sig, nsig) || big_cmp(s, m.m, m.n) >= 0)
        return false;
    mod_in(&m, s, s);
    mod_pow(&m, s, s, ee, 32);
    mod_out(&m, s, s);
    for (size_t i = 0; i < nmod; i++)
        out[nmod - 1 - i] = (uint8_t)(s[i / 8] >> (8 * (i % 8)));
    return true;
}
static size_t real_size(const uint8_t *mod, size_t n) { while (n && !*mod) mod++, n--; return n; }

bool rsa_check_pkcs1(const uint8_t *mod, size_t nmod, uint32_t e, int bits, const uint8_t *digest, const uint8_t *sig, size_t nsig)
{
    static const uint8_t head[19] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
    uint8_t em[LIMBS * 8], want[LIMBS * 8];
    size_t k = real_size(mod, nmod), h = (size_t)bits / 8;
    if (!rsa_open(mod, nmod, e, sig, nsig, em))
        return false;
    memset(want, 0xff, k);
    want[0] = 0;
    want[1] = 1;
    uint8_t *p = want + k - h - 19;
    p[-1] = 0;
    memcpy(p, head, 19);
    p[1] = (uint8_t)(17 + h);
    p[14] = bits == 256 ? 1 : bits == 384 ? 2 : 3;
    p[18] = (uint8_t)h;
    memcpy(p + 19, digest, h);
    return memcmp(em, want, k) == 0;    /* the whole of it, so there is nothing to forge between */
}

bool rsa_check_pss(const uint8_t *mod, size_t nmod, uint32_t e, int bits, const uint8_t *digest, const uint8_t *sig, size_t nsig)
{
    uint8_t em[LIMBS * 8], t[64], c[4];
    size_t k = real_size(mod, nmod), h = (size_t)bits / 8;
    if (!rsa_open(mod, nmod, e, sig, nsig, em))
        return false;
    int top = 0;                        /* the bits of the modulus's first byte, less one */
    for (uint8_t b = mod[nmod - k]; b > 1; b >>= 1)
        top++;
    uint8_t *m = em;
    size_t len = k;
    if (!top) {                         /* the message is a byte shorter */
        if (*m++)
            return false;
        len--;
        top = 8;
    }
    if (len < 2 * h + 2 || m[len - 1] != 0xbc || (top < 8 && m[0] >> top))
        return false;
    size_t db = len - h - 1;
    const uint8_t *hash = m + db;
    struct sha2 s;
    for (size_t at = 0, i = 0; at < db; i++) {          /* MGF1 */
        put_be32(c, (uint32_t)i);
        sha2_init(&s, bits);
        sha2_add(&s, hash, h);
        sha2_add(&s, c, 4);
        sha2_end(&s, t);
        for (size_t j = 0; j < h && at < db; j++)
            m[at++] ^= t[j];
    }
    if (top < 8)
        m[0] &= (uint8_t)((1 << top) - 1);
    size_t salt = db - h;               /* TLS and certificates: a salt as long as the digest */
    for (size_t i = 0; i < salt - 1; i++)
        if (m[i])
            return false;
    if (m[salt - 1] != 1)
        return false;
    uint8_t zero[8] = { 0 };
    sha2_init(&s, bits);
    sha2_add(&s, zero, 8);
    sha2_add(&s, digest, h);
    sha2_add(&s, m + salt, h);
    sha2_end(&s, t);
    return memcmp(t, hash, h) == 0;
}

/* ---- ECDSA ---- */
struct curve { int n; const char *p, *order, *b, *gx, *gy; };
static const struct curve curves[2] = {
    { 4, "ffffffff00000001000000000000000000000000ffffffffffffffffffffffff", "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551",
      "5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b", "6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296",
      "4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5" },
    { 6, "fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffeffffffff0000000000000000ffffffff",
      "ffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973",
      "b3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875ac656398d8a2ed19d2a85c8edd3ec2aef",
      "aa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a385502f25dbf55296c3a545e3872760ab7",
      "3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c00a60b1ce1d7e819d7a431d7c90ea0e5f" },
};
typedef uint64_t num[LIMBS / 8];        /* up to 512 bits */
struct point { num x, y, z; };          /* Jacobian, Montgomery's form; z 0: nowhere */

static void hex(uint64_t *r, int n, const char *s)
{
    memset(r, 0, (size_t)n * 8);
    int len = n * 16;
    for (int i = 0; i < len; i++) {
        int c = s[len - 1 - i];
        r[i / 16] |= (uint64_t)(c <= '9' ? c - '0' : c - 'a' + 10) << (4 * (i % 16));
    }
}
static void small_mod(struct mod *m, int n, const char *s)
{
    m->n = n;
    hex(m->m, n, s);
    mod_init(m);
}
static void pt_double(const struct mod *m, struct point *r, const struct point *p)              /* a = -3 */
{
    num d, g, b, a, t, u;
    int n = m->n;
    if (big_zero(p->z, n)) {
        *r = *p;
        return;
    }
    mod_mul(m, d, p->z, p->z);
    mod_mul(m, g, p->y, p->y);
    mod_mul(m, b, p->x, g);
    mod_sub(m, t, p->x, d);
    mod_add(m, u, p->x, d);
    mod_mul(m, t, t, u);
    mod_add(m, a, t, t);
    mod_add(m, a, a, t);                /* 3 (x - d)(x + d) */
    mod_add(m, t, p->y, p->z);
    mod_mul(m, t, t, t);
    mod_sub(m, t, t, g);
    mod_sub(m, r->z, t, d);
    mod_add(m, b, b, b);
    mod_add(m, b, b, b);                /* 4 b */
    mod_mul(m, t, a, a);
    mod_sub(m, t, t, b);
    mod_sub(m, r->x, t, b);
    mod_sub(m, t, b, r->x);
    mod_mul(m, t, a, t);
    mod_mul(m, g, g, g);
    for (int i = 0; i < 3; i++)
        mod_add(m, g, g, g);
    mod_sub(m, r->y, t, g);
}
static void pt_add(const struct mod *m, struct point *r, const struct point *p, const struct point *q)
{
    num z1, z2, u1, u2, s1, s2, h, hh, hhh, v, t, rr;
    int n = m->n;
    if (big_zero(p->z, n)) {
        *r = *q;
        return;
    }
    if (big_zero(q->z, n)) {
        *r = *p;
        return;
    }
    mod_mul(m, z1, p->z, p->z);
    mod_mul(m, z2, q->z, q->z);
    mod_mul(m, u1, p->x, z2);
    mod_mul(m, u2, q->x, z1);
    mod_mul(m, t, q->z, z2);
    mod_mul(m, s1, p->y, t);
    mod_mul(m, t, p->z, z1);
    mod_mul(m, s2, q->y, t);
    mod_sub(m, h, u2, u1);
    mod_sub(m, rr, s2, s1);
    if (big_zero(h, n)) {
        if (big_zero(rr, n)) {
            pt_double(m, r, p);
        } else {
            memset(r, 0, sizeof *r);
        }
        return;
    }
    mod_mul(m, t, p->z, q->z);
    mod_mul(m, hh, h, h);
    mod_mul(m, hhh, h, hh);
    mod_mul(m, v, u1, hh);
    mod_mul(m, r->z, t, h);
    mod_mul(m, t, rr, rr);
    mod_sub(m, t, t, hhh);
    mod_sub(m, t, t, v);
    mod_sub(m, r->x, t, v);
    mod_sub(m, t, v, r->x);
    mod_mul(m, t, t, rr);
    mod_mul(m, s1, s1, hhh);
    mod_sub(m, r->y, t, s1);
}
static const uint8_t *der_int(const uint8_t *p, const uint8_t *end, const uint8_t **v, size_t *n)
{
    if (end - p < 2 || p[0] != 2 || p[1] >= 0x80 || !p[1] || p + 2 + p[1] > end || (p[2] & 0x80))
        return NULL;
    *v = p + 2;
    *n = p[1];
    return p + 2 + p[1];
}
bool ecdsa_check(int curve, const uint8_t *point, size_t npoint, const uint8_t *digest, size_t ndigest, const uint8_t *sig, size_t nsig)
{
    const struct curve *c = &curves[curve == 384];
    int n = c->n;
    size_t bytes = (size_t)n * 8;
    static const uint8_t none[1];
    const uint8_t *rp = none, *sp = none, *end = sig + nsig, *p;
    size_t rn = 0, sn = 0;
    if ((curve != 256 && curve != 384) || npoint != 1 + 2 * bytes || point[0] != 4)
        return false;
    if (nsig < 8 || nsig > 129 || sig[0] != 0x30 || sig[1] != nsig - 2)
        return false;
    if (!(p = der_int(sig + 2, end, &rp, &rn)) || der_int(p, end, &sp, &sn) != end)
        return false;
    struct mod m, o;
    num r, s, e = { 0 }, u1, u2, t;
    small_mod(&m, n, c->p);
    small_mod(&o, n, c->order);
    if (!big_load(r, n, rp, rn) || !big_load(s, n, sp, sn) || big_zero(r, n) || big_zero(s, n) || big_cmp(r, o.m, n) >= 0 || big_cmp(s, o.m, n) >= 0)
        return false;
    struct point q, g, both, sum;
    if (!big_load(q.x, n, point + 1, bytes) || !big_load(q.y, n, point + 1 + bytes, bytes) || big_cmp(q.x, m.m, n) >= 0 || big_cmp(q.y, m.m, n) >= 0)
        return false;
    num one = { 1 }, left, right, b;
    mod_in(&m, q.x, q.x);
    mod_in(&m, q.y, q.y);
    mod_in(&m, q.z, one);
    mod_mul(&m, left, q.y, q.y);        /* is it on the curve? y^2 = x^3 - 3x + b */
    mod_mul(&m, right, q.x, q.x);
    mod_mul(&m, right, right, q.x);
    for (int i = 0; i < 3; i++)
        mod_sub(&m, right, right, q.x);
    hex(b, n, c->b);
    mod_in(&m, b, b);
    mod_add(&m, right, right, b);
    if (big_cmp(left, right, n))
        return false;
    hex(g.x, n, c->gx);
    hex(g.y, n, c->gy);
    mod_in(&m, g.x, g.x);
    mod_in(&m, g.y, g.y);
    mod_in(&m, g.z, one);
    big_load(e, n, digest, MIN(ndigest, bytes));        /* the digest's first bits */
    if (big_cmp(e, o.m, n) >= 0)
        big_sub(e, e, o.m, n);
    num two = { 2 }, ex;
    big_sub(ex, o.m, two, n);
    mod_in(&o, s, s);
    mod_pow(&o, s, s, ex, 64 * n);      /* 1/s */
    mod_mul(&o, u1, e, s);              /* (an ordinary number times a Montgomery one: ordinary) */
    mod_mul(&o, u2, r, s);
    pt_add(&m, &both, &g, &q);
    memset(&sum, 0, sizeof sum);
    for (int i = 64 * n - 1; i >= 0; i--) {
        pt_double(&m, &sum, &sum);
        int k = (int)(u1[i / 64] >> (i % 64) & 1) | (int)(u2[i / 64] >> (i % 64) & 1) << 1;
        if (k)
            pt_add(&m, &sum, &sum, k == 1 ? &g : k == 2 ? &q : &both);
    }
    if (big_zero(sum.z, n))
        return false;
    /* x = X / Z^2: compare r Z^2 with X, and (r + order) Z^2 if that is below p */
    num zz;
    mod_mul(&m, zz, sum.z, sum.z);
    mod_in(&m, t, r);
    mod_mul(&m, t, t, zz);
    if (!big_cmp(t, sum.x, n))
        return true;
    if (big_add(t, r, o.m, n) || big_cmp(t, m.m, n) >= 0)
        return false;
    mod_in(&m, t, t);
    mod_mul(&m, t, t, zz);
    return !big_cmp(t, sum.x, n);
}

/* ---- the key exchange on P-256: this one handles a secret ----
 * Every step is the same whatever the key. The sums are the complete ones of
 * Renes, Costello and Batina (2015, algorithm 4), which have no special
 * cases: points are X : Y : Z, and nowhere is 0 : 1 : 0. */
typedef uint64_t n256[4];
struct spot { n256 x, y, z; };

static void s_pick(n256 r, const n256 a, const n256 b, uint64_t yes)            /* yes (all ones): a; 0: b */
{
    for (int i = 0; i < 4; i++)
        r[i] = (a[i] & yes) | (b[i] & ~yes);
}
static void s_trim(const struct mod *m, n256 r, const n256 t, uint64_t top)     /* t, or t - p if it is not below */
{
    n256 u;
    uint64_t borrow = big_sub(u, t, m->m, 4);
    s_pick(r, u, t, 0 - (top | (borrow ^ 1)));
}
static void s_add(const struct mod *m, n256 r, const n256 a, const n256 b)
{
    n256 t;
    uint64_t top = big_add(t, a, b, 4);
    s_trim(m, r, t, top);
}
static void s_sub(const struct mod *m, n256 r, const n256 a, const n256 b)
{
    n256 t, p;
    uint64_t low = 0 - big_sub(t, a, b, 4);
    for (int i = 0; i < 4; i++)
        p[i] = m->m[i] & low;
    big_add(r, t, p, 4);
}
static void s_mul(const struct mod *m, n256 r, const n256 a, const n256 b)
{
    uint64_t t[6] = { 0 };
    for (int i = 0; i < 4; i++) {
        u128 x;
        uint64_t c = 0;
        for (int j = 0; j < 4; j++) {
            x = (u128)a[j] * b[i] + t[j] + c;
            t[j] = (uint64_t)x;
            c = (uint64_t)(x >> 64);
        }
        x = (u128)t[4] + c;
        t[4] = (uint64_t)x;
        t[5] = (uint64_t)(x >> 64);
        uint64_t q = t[0] * m->inv;
        x = (u128)q * m->m[0] + t[0];
        c = (uint64_t)(x >> 64);
        for (int j = 1; j < 4; j++) {
            x = (u128)q * m->m[j] + t[j] + c;
            t[j - 1] = (uint64_t)x;
            c = (uint64_t)(x >> 64);
        }
        x = (u128)t[4] + c;
        t[3] = (uint64_t)x;
        t[4] = t[5] + (uint64_t)(x >> 64);
    }
    s_trim(m, r, t, t[4]);
}
static void s_sum(const struct mod *m, const n256 b, struct spot *r, const struct spot *p, const struct spot *q)
{
    n256 t0, t1, t2, t3, t4, x, y, z;
    s_mul(m, t0, p->x, q->x);
    s_mul(m, t1, p->y, q->y);
    s_mul(m, t2, p->z, q->z);
    s_add(m, t3, p->x, p->y);
    s_add(m, t4, q->x, q->y);
    s_mul(m, t3, t3, t4);
    s_add(m, t4, t0, t1);
    s_sub(m, t3, t3, t4);
    s_add(m, t4, p->y, p->z);
    s_add(m, x, q->y, q->z);
    s_mul(m, t4, t4, x);
    s_add(m, x, t1, t2);
    s_sub(m, t4, t4, x);
    s_add(m, x, p->x, p->z);
    s_add(m, y, q->x, q->z);
    s_mul(m, x, x, y);
    s_add(m, y, t0, t2);
    s_sub(m, y, x, y);
    s_mul(m, z, b, t2);
    s_sub(m, x, y, z);
    s_add(m, z, x, x);
    s_add(m, x, x, z);
    s_sub(m, z, t1, x);
    s_add(m, x, t1, x);
    s_mul(m, y, b, y);
    s_add(m, t1, t2, t2);
    s_add(m, t2, t1, t2);
    s_sub(m, y, y, t2);
    s_sub(m, y, y, t0);
    s_add(m, t1, y, y);
    s_add(m, y, t1, y);
    s_add(m, t1, t0, t0);
    s_add(m, t0, t1, t0);
    s_sub(m, t0, t0, t2);
    s_mul(m, t1, t4, y);
    s_mul(m, t2, t0, y);
    s_mul(m, y, x, z);
    s_add(m, r->y, y, t2);
    s_mul(m, x, t3, x);
    s_sub(m, r->x, x, t1);
    s_mul(m, z, t4, z);
    s_mul(m, t1, t3, t0);
    s_add(m, r->z, z, t1);
}
bool p256(uint8_t out[65], const uint8_t k[32], const uint8_t *point)
{
    struct mod m;
    struct spot g, sum, more;
    n256 b, one = { 1 }, left, right, inv, e;
    const struct curve *c = &curves[0];
    small_mod(&m, 4, c->p);
    hex(b, 4, c->b);
    s_mul(&m, b, b, m.rr);
    if (point) {
        if (point[0] != 4 || !big_load(g.x, 4, point + 1, 32) || !big_load(g.y, 4, point + 33, 32) || big_cmp(g.x, m.m, 4) >= 0 || big_cmp(g.y, m.m, 4) >= 0)
            return false;
    } else {
        hex(g.x, 4, c->gx);
        hex(g.y, 4, c->gy);
    }
    s_mul(&m, g.x, g.x, m.rr);
    s_mul(&m, g.y, g.y, m.rr);
    s_mul(&m, g.z, one, m.rr);
    s_mul(&m, left, g.y, g.y);          /* is it on the curve? */
    s_mul(&m, right, g.x, g.x);
    s_mul(&m, right, right, g.x);
    for (int i = 0; i < 3; i++)
        s_sub(&m, right, right, g.x);
    s_add(&m, right, right, b);
    if (big_cmp(left, right, 4))
        return false;
    memset(&sum, 0, sizeof sum);
    memcpy(sum.y, g.z, sizeof sum.y);
    for (int i = 0; i < 256; i++) {
        uint64_t bit = 0 - (uint64_t)(k[i / 8] >> (7 - i % 8) & 1);
        s_sum(&m, b, &sum, &sum, &sum);
        s_sum(&m, b, &more, &sum, &g);
        s_pick(sum.x, more.x, sum.x, bit);
        s_pick(sum.y, more.y, sum.y, bit);
        s_pick(sum.z, more.z, sum.z, bit);
    }
    bool somewhere = !big_zero(sum.z, 4);
    n256 two = { 2 };
    big_sub(e, m.m, two, 4);            /* 1/z is z^(p - 2) */
    memcpy(inv, g.z, sizeof inv);
    for (int i = 255; i >= 0; i--) {
        s_mul(&m, inv, inv, inv);
        if (e[i / 64] >> (i % 64) & 1)
            s_mul(&m, inv, inv, sum.z);
    }
    s_mul(&m, sum.x, sum.x, inv);
    s_mul(&m, sum.y, sum.y, inv);
    s_mul(&m, sum.x, sum.x, one);
    s_mul(&m, sum.y, sum.y, one);
    out[0] = 4;
    for (int i = 0; i < 4; i++) {
        put_be64(out + 1 + 8 * i, sum.x[3 - i]);
        put_be64(out + 33 + 8 * i, sum.y[3 - i]);
    }
    crypto_wipe(&sum, sizeof sum);
    crypto_wipe(&more, sizeof more);
    crypto_wipe(inv, sizeof inv);
    return somewhere;
}
