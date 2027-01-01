#pragma once
/*
 * The arithmetic of secure connections (src/net/crypto.c; docs/TLS.md),
 * written from the standards: SHA-256/384/512 (FIPS 180-4), HMAC (RFC
 * 2104), HKDF (RFC 5869), ChaCha20-Poly1305 (RFC 8439), AES-128-GCM (FIPS
 * 197, SP 800-38D), X25519 (RFC 7748), RSA PKCS #1 v1.5 and PSS checking
 * (RFC 8017), ECDSA checking on P-256 and P-384 (FIPS 186-4), and the
 * key exchange on P-256 (SP 800-56A).
 *
 * No state of its own and no memory taken: everything is the caller's.
 * What handles secrets runs in time that does not depend on them, except
 * AES's table (docs/TLS.md).
 */
#include "types.h"

struct sha2 {
    uint64_t h[8], len;
    uint8_t buf[128];
    uint32_t n;
    int bits;                           /* 256, 384 or 512 */
};
void sha2_init(struct sha2 *s, int bits);
void sha2_add(struct sha2 *s, const void *data, size_t n);
int  sha2_end(struct sha2 *s, uint8_t *out);            /* the digest's length: 32, 48 or 64 */
int  sha2(int bits, const void *data, size_t n, uint8_t *out);

void hmac_sha256(const uint8_t *key, size_t nkey, const void *data, size_t n, uint8_t out[32]);
void hkdf_expand(const uint8_t key[32], const void *info, size_t ninfo, uint8_t *out, size_t n);     /* n up to 64 */

/* Sealing: `data` in place; the tag follows. Opening: false (and data left
 * scrambled) if the tag is wrong. */
enum { AEAD_CHACHA, AEAD_AES128 };
struct aead {
    int kind;
    uint8_t key[32];
    uint8_t round[11][16];              /* AES: the round keys */
    uint64_t hh, hl;                    /* GCM's H */
};
void aead_key(struct aead *a, int kind, const uint8_t *key);
void aead_seal(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, uint8_t *data, size_t n, uint8_t tag[16]);
bool aead_open(const struct aead *a, const uint8_t nonce[12], const void *ad, size_t nad, uint8_t *data, size_t n, const uint8_t tag[16]);

/* out = k * u; false if the result is zero (a bad u). u NULL: the base point. */
bool x25519(uint8_t out[32], const uint8_t k[32], const uint8_t *u);

/* The same on P-256. Points are 4,X,Y. k: any 32 bytes, big-endian. False if
 * the point is not on the curve, or the result is nowhere. */
bool p256(uint8_t out[65], const uint8_t k[32], const uint8_t *point);

/* Signatures over a digest of `bits`. RSA: big-endian modulus of up to
 * 4096 bits. ECDSA: point is 4,X,Y; the signature is DER. */
bool rsa_check_pkcs1(const uint8_t *mod, size_t nmod, uint32_t e, int bits, const uint8_t *digest, const uint8_t *sig, size_t nsig);
bool rsa_check_pss(const uint8_t *mod, size_t nmod, uint32_t e, int bits, const uint8_t *digest, const uint8_t *sig, size_t nsig);
bool ecdsa_check(int curve /* 256 or 384 */, const uint8_t *point, size_t npoint, const uint8_t *digest, size_t ndigest, const uint8_t *sig, size_t nsig);

void crypto_wipe(void *p, size_t n);
