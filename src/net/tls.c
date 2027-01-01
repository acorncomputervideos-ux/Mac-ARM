/*
 * A TLS 1.3 and 1.2 client and its certificate checks: see tls.h and
 * docs/TLS.md. Original code, from RFC 8446, RFC 5246, RFC 5288, RFC 7627,
 * RFC 7905, RFC 8422, RFC 5280, RFC 6125 and X.690.
 */
#include "tls.h"
#include "crypto.h"
#include "heap.h"
#include "kprintf.h"

const uint8_t *tls_extra_roots;
uint32_t tls_extra_roots_size;

const char *tls_error_text(int e)
{
    switch (e) {
    case T_OK: return "There was no error.";
    case T_MEMORY: return "There was not enough memory for a secure connection.";
    case T_VERSION: return "The server only offers old kinds of secure connection, which are not safe any more.";
    case T_REFUSED: return "The server refused the secure connection.";
    case T_TAMPERED: return "The connection was closed because what arrived had been altered on the way.";
    case T_UNTRUSTED: return "The server's certificate does not come from anybody Ninefold trusts.";
    case T_NAME: return "The server's certificate is for a different name.";
    case T_DATE: return "The server's certificate is out of date, or this computer's clock is wrong.";
    case T_CERT: return "The server's certificate is not valid.";
    default: return "The server did not answer as a secure server should.";
    }
}

/* ---- DER ---- */
struct der { const uint8_t *p, *end; };
/* The next item: its tag, with `in` its contents and `all` the whole; -1: none, or broken. */
static int der_next(struct der *d, struct der *in, struct der *all)
{
    const uint8_t *p = d->p;
    if (d->end - p < 2)
        return -1;
    int tag = *p++;
    size_t n = *p++;
    if (n & 0x80) {
        int k = (int)(n & 0x7f);
        if (k < 1 || k > 3 || d->end - p < k)
            return -1;
        n = 0;
        while (k--)
            n = n << 8 | *p++;
    }
    if ((size_t)(d->end - p) < n)
        return -1;
    if (in)
        *in = (struct der){ p, p + n };
    if (all)
        *all = (struct der){ d->p, p + n };
    d->p = p + n;
    return tag;
}
static bool der_want(struct der *d, int tag, struct der *in) { return der_next(d, in, NULL) == tag; }
static size_t der_len(const struct der *d) { return (size_t)(d->end - d->p); }
static bool der_is(const struct der *d, const char *bytes, size_t n) { return der_len(d) == n && !memcmp(d->p, bytes, n); }
static bool der_same(const struct der *a, const struct der *b) { return der_len(a) == der_len(b) && !memcmp(a->p, b->p, der_len(a)); }
#define IS(d, s) der_is(&(d), s, sizeof s - 1)

/* ---- certificates ---- */
enum { K_RSA = 1, K_P256, K_P384 };
struct key { int kind; const uint8_t *p; size_t n; uint32_t e; };       /* RSA: the modulus; else the point */
struct cert {
    struct der tbs, issuer, subject, sigalg, sig, names, limits;
    struct key key;
    int64_t from, to;
    bool ca, has_usage, may_sign, bad;  /* bad: it asks for something we don't know and must */
    int path;                           /* certificates allowed below it, or -1 */
};

static bool der_time(struct der *d, int64_t *out)
{
    struct der in;
    int tag = der_next(d, &in, NULL), v[6], at = 0;
    if ((tag != 0x17 || der_len(&in) != 13) && (tag != 0x18 || der_len(&in) != 15))
        return false;
    const uint8_t *p = in.p;
    int year = 0;
    for (int i = 0; i < (tag == 0x18 ? 4 : 2); i++, p++) {
        if (*p < '0' || *p > '9')
            return false;
        year = year * 10 + *p - '0';
    }
    if (tag == 0x17)
        year += year < 50 ? 2000 : 1900;
    for (; at < 5; at++, p += 2) {
        if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9')
            return false;
        v[at] = (p[0] - '0') * 10 + p[1] - '0';
    }
    if (*p != 'Z' || v[0] < 1 || v[0] > 12)
        return false;
    int y = year - (v[0] <= 2), m = v[0] + (v[0] <= 2 ? 9 : -3);        /* days from the civil date, March first */
    int64_t days = (int64_t)y * 365 + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + v[1] - 1 - 719468;
    *out = days * 86400 + v[2] * 3600 + v[3] * 60 + v[4];
    return true;
}

static bool parse_key(struct der *spki, struct key *k)
{
    struct der seq, alg, oid, bits, num;
    if (!der_want(spki, 0x30, &seq) || !der_want(&seq, 0x30, &alg) || !der_want(&alg, 6, &oid) || !der_want(&seq, 3, &bits) || der_len(&bits) < 2 || *bits.p++)
        return false;
    if (IS(oid, "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x01")) {
        if (!der_want(&bits, 0x30, &seq) || !der_want(&seq, 2, &num) || !der_len(&num))
            return false;
        k->kind = K_RSA;
        while (num.p < num.end && !*num.p)
            num.p++;
        k->p = num.p;
        k->n = der_len(&num);
        if (!der_want(&seq, 2, &num) || der_len(&num) < 1 || der_len(&num) > 4 || (num.p[0] & 0x80))
            return false;
        for (k->e = 0; num.p < num.end; num.p++)
            k->e = k->e << 8 | *num.p;
        return true;
    }
    if (!IS(oid, "\x2a\x86\x48\xce\x3d\x02\x01") || !der_want(&alg, 6, &oid))
        return false;
    k->kind = IS(oid, "\x2a\x86\x48\xce\x3d\x03\x01\x07") ? K_P256 : IS(oid, "\x2b\x81\x04\x00\x22") ? K_P384 : 0;
    k->p = bits.p;
    k->n = der_len(&bits);
    return k->kind != 0;
}

static bool parse_cert(const uint8_t *p, size_t n, struct cert *c)
{
    struct der d = { p, p + n }, body, tbs, in, all, val;
    memset(c, 0, sizeof *c);
    c->path = -1;
    if (!der_want(&d, 0x30, &body) || d.p != d.end || der_next(&body, &tbs, &c->tbs) != 0x30 || der_next(&body, &c->sigalg, NULL) != 0x30 ||
        !der_want(&body, 3, &c->sig) || der_len(&c->sig) < 2 || *c->sig.p++)
        return false;
    if (tbs.p < tbs.end && *tbs.p == 0xa0)              /* the version */
        der_next(&tbs, NULL, NULL);
    if (!der_want(&tbs, 2, &in) || !der_want(&tbs, 0x30, &in) || der_len(&in) != der_len(&c->sigalg) || memcmp(in.p, c->sigalg.p, der_len(&in)))
        return false;                                   /* the serial number; the signature's kind, said twice */
    if (der_next(&tbs, NULL, &c->issuer) != 0x30 || !der_want(&tbs, 0x30, &in) || !der_time(&in, &c->from) || !der_time(&in, &c->to) ||
        der_next(&tbs, NULL, &c->subject) != 0x30 || !parse_key(&tbs, &c->key))
        return false;
    int tag;
    while ((tag = der_next(&tbs, &in, &all)) > 0 && tag != 0xa3)
        ;
    if (tag != 0xa3)
        return true;                                    /* no extensions: no names, and no CA */
    struct der list, ext, oid;
    if (!der_want(&in, 0x30, &list))
        return false;
    while (list.p < list.end) {
        bool critical = false;
        if (!der_want(&list, 0x30, &ext) || !der_want(&ext, 6, &oid))
            return false;
        if (ext.p < ext.end && *ext.p == 1) {
            if (!der_want(&ext, 1, &val) || der_len(&val) != 1)
                return false;
            critical = *val.p;
        }
        if (!der_want(&ext, 4, &val))
            return false;
        if (IS(oid, "\x55\x1d\x13")) {                  /* basic constraints */
            if (!der_want(&val, 0x30, &in))
                return false;
            if (in.p < in.end && *in.p == 1) {
                if (!der_want(&in, 1, &all) || der_len(&all) != 1)
                    return false;
                c->ca = *all.p;
            }
            if (in.p < in.end) {
                if (!der_want(&in, 2, &all) || der_len(&all) != 1)
                    return false;
                c->path = *all.p;
            }
        } else if (IS(oid, "\x55\x1d\x0f")) {           /* key usage */
            if (!der_want(&val, 3, &in) || der_len(&in) < 2)
                return false;
            c->has_usage = true;
            c->may_sign = in.p[1] & 0x04;
        } else if (IS(oid, "\x55\x1d\x11")) {           /* its names */
            if (!der_want(&val, 0x30, &c->names))
                return false;
        } else if (IS(oid, "\x55\x1d\x1e")) {           /* the names it may vouch for */
            if (!der_want(&val, 0x30, &c->limits))
                return false;
        } else if (IS(oid, "\x55\x1d\x25")) {           /* what for: servers, or anything */
            bool web = false;
            if (!der_want(&val, 0x30, &in))
                return false;
            while (in.p < in.end) {
                if (!der_want(&in, 6, &all))
                    return false;
                web = web || IS(all, "\x2b\x06\x01\x05\x05\x07\x03\x01") || IS(all, "\x55\x1d\x25\x00");
            }
            if (!web)
                c->bad = true;
        } else if (critical && !IS(oid, "\x55\x1d\x20")) {      /* (policies say nothing we would act on) */
            c->bad = true;
        }
    }
    return true;
}

static bool check_sig(const struct key *k, int bits, bool pss, const uint8_t *digest, const uint8_t *sig, size_t n)
{
    if (k->kind == K_RSA)
        return (pss ? rsa_check_pss : rsa_check_pkcs1)(k->p, k->n, k->e, bits, digest, sig, n);
    return ecdsa_check(k->kind == K_P256 ? 256 : 384, k->p, k->n, digest, (size_t)bits / 8, sig, n);
}
static bool signed_by(const struct cert *c, const struct key *k)
{
    struct der alg = c->sigalg, oid;
    if (!der_want(&alg, 6, &oid))
        return false;
    int bits = 0;
    bool rsa = true;
    if (IS(oid, "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x0b")) bits = 256;
    else if (IS(oid, "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x0c")) bits = 384;
    else if (IS(oid, "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x0d")) bits = 512;
    else if (IS(oid, "\x2a\x86\x48\xce\x3d\x04\x03\x02")) bits = 256, rsa = false;
    else if (IS(oid, "\x2a\x86\x48\xce\x3d\x04\x03\x03")) bits = 384, rsa = false;
    else if (IS(oid, "\x2a\x86\x48\xce\x3d\x04\x03\x04")) bits = 512, rsa = false;
    if (!bits || rsa != (k->kind == K_RSA))
        return false;                   /* SHA-1 and older are not believed */
    uint8_t digest[64];
    sha2(bits, c->tbs.p, der_len(&c->tbs), digest);
    return check_sig(k, bits, false, digest, c->sig.p, der_len(&c->sig));
}

/* A name in a certificate against the host's: "*.example.org" stands for one label. */
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool name_is(const struct der *pattern, const char *host)
{
    const uint8_t *p = pattern->p;
    size_t n = der_len(pattern), h = strlen(host);
    if (n > 2 && p[0] == '*' && p[1] == '.') {
        size_t dots = 0;
        for (size_t i = 2; i < n; i++)
            dots += p[i] == '.';
        while (*host && *host != '.')
            host++, h--;
        p++;
        n--;
        if (!dots || !*host)
            return false;
    }
    if (n != h || !n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (lower(p[i]) != lower(host[i]) || !p[i])
            return false;
    return true;
}
static bool cert_names(const struct cert *c, const char *host)
{
    struct der names = c->names, one;
    int tag;
    while ((tag = der_next(&names, &one, NULL)) > 0)
        if (tag == 0x82 && name_is(&one, host))
            return true;
    return false;
}
static bool within(const struct der *base, const char *host)            /* host is base, or under it */
{
    size_t n = der_len(base), h = strlen(host);
    const uint8_t *p = base->p;
    if (n && *p == '.')
        p++, n--;
    if (!n)
        return true;
    if (h < n || (h > n && host[h - n - 1] != '.'))
        return false;
    for (size_t i = 0; i < n; i++)
        if (lower(p[i]) != lower(host[h - n + i]))
            return false;
    return true;
}
static bool allowed_name(const struct cert *c, const char *host)
{
    struct der lim = c->limits, group, tree, base;
    int tag;
    while ((tag = der_next(&lim, &group, NULL)) > 0) {
        bool some = false, ok = false;
        while (der_want(&group, 0x30, &tree)) {
            if (der_next(&tree, &base, NULL) != 0x82)
                continue;
            some = true;
            ok = ok || within(&base, host);
        }
        if (some && (tag == 0xa0 ? !ok : ok))
            return false;
    }
    return true;
}

static bool root_key(const struct der *subject, int nth, struct key *k)         /* the nth root of that name */
{
    uint8_t h[32];
    sha2(256, subject->p, der_len(subject), h);
    for (int pass = 0; pass < 2; pass++) {
        const uint8_t *p = pass ? tls_extra_roots : tls_roots, *end = p + (pass ? tls_extra_roots_size : tls_roots_size);
        while (p && p < end) {
            size_t n = (size_t)(p[33] << 8 | p[34]);
            if (!memcmp(p, h, 32) && !nth--) {
                k->kind = p[32];
                k->e = 65537;
                k->p = p + 35;
                k->n = n;
                return true;
            }
            p += 35 + n;
        }
    }
    return false;
}

enum { CHAIN = 10 };
/* The server's certificates, its own first; 0 or an error. leaf: its key. */
static int check_chain(const struct der *raw, int n, const char *host, int64_t now, struct key *leaf)
{
    struct cert *c = kmalloc(sizeof *c * CHAIN);
    bool used[CHAIN] = { true }, ok[CHAIN];
    int e = T_UNTRUSTED;
    if (!c)
        return T_MEMORY;
    for (int i = 0; i < n; i++)
        ok[i] = parse_cert(raw[i].p, der_len(&raw[i]), &c[i]) && !c[i].bad;
    if (!n || !ok[0]) {
        e = T_CERT;
        goto done;
    }
    if (!cert_names(&c[0], host)) {
        e = T_NAME;
        goto done;
    }
    *leaf = c[0].key;
    int at = 0;
    for (int depth = 0; depth < CHAIN; depth++) {       /* depth: the CAs so far */
        if (now < c[at].from || now > c[at].to) {
            e = T_DATE;
            goto done;
        }
        struct key k;
        for (int nth = 0; root_key(&c[at].issuer, nth, &k); nth++)
            if (signed_by(&c[at], &k)) {
                e = T_OK;
                goto done;
            }
        int next = -1;
        for (int i = 1; i < n && next < 0; i++)
            if (!used[i] && ok[i] && c[i].ca && (!c[i].has_usage || c[i].may_sign) && (c[i].path < 0 || c[i].path >= depth) &&
                der_same(&c[i].subject, &c[at].issuer) && allowed_name(&c[i], host) && signed_by(&c[at], &c[i].key))
                next = i;
        if (next < 0)
            goto done;
        used[next] = true;
        at = next;
    }
done:
    kfree(c);
    return e;
}

/* ---- the connection ---- */
enum { RECORD = 16384, IN = RECORD + 256 + 5, HS = 65536, OUT = 40000 };
enum { S_HELLO, S_EXTENSIONS, S_CERT, S_VERIFY, S_FINISHED, S_OPEN,
       S2_CERT, S2_KEY, S2_DONE, S2_CHANGE, S2_FINISHED };      /* TLS 1.2's own; S2_CHANGE: its keys come next */
struct side { struct aead a; uint8_t secret[32], iv[12]; uint64_t seq; bool on; };
struct tls {
    char host[256];
    int64_t now;
    int state, error;
    bool ended, asked, said_goodbye;    /* asked: it wants a certificate from us, and gets an empty one */
    uint8_t priv[32], priv256[32], session[32], master[48], client_hs[32];      /* (TLS 1.2's master is the long one) */
    bool old, extended;                 /* TLS 1.2; its master secret covers the whole talk (RFC 7627) */
    uint8_t hello[64];                  /* both sides' random bytes: ours, then the server's */
    uint8_t share[65];                  /* TLS 1.2: the server's half of the key */
    int group;                          /* which exchange: 0x1d X25519, 0x17 P-256 */
    int suite;
    struct sha2 script;                 /* everything said in the handshake */
    struct side rx, tx;
    struct key key;                     /* the server's (points into cert_copy) */
    uint8_t *cert_copy;
    uint8_t *hs;                        /* handshake messages coming together */
    size_t nhs;
    size_t nin, nout, out_at, nplain, plain_at;
    uint8_t in[IN], plain[RECORD * 2], out[OUT];
};

static int fail(struct tls *t, int e)
{
    if (!t->error)
        t->error = e;
    return t->error;
}
static void expand(const uint8_t secret[32], const char *label, const uint8_t *ctx, size_t nctx, uint8_t *out, size_t n)
{
    uint8_t info[80];
    size_t l = strlen(label), k = 0;
    info[k++] = 0;
    info[k++] = (uint8_t)n;
    info[k++] = (uint8_t)(6 + l);
    memcpy(info + k, "tls13 ", 6);
    memcpy(info + k + 6, label, l);
    k += 6 + l;
    info[k++] = (uint8_t)nctx;
    memcpy(info + k, ctx, nctx);
    hkdf_expand(secret, info, k + nctx, out, n);
}
static void so_far(const struct tls *t, uint8_t out[32])
{
    struct sha2 s = t->script;
    sha2_end(&s, out);
}
static void set_side(struct tls *t, struct side *s, const uint8_t secret[32])
{
    uint8_t key[32];
    memmove(s->secret, secret, 32);
    expand(s->secret, "key", (const uint8_t *)"", 0, key, t->suite == 0x1303 ? 32 : 16);
    expand(s->secret, "iv", (const uint8_t *)"", 0, s->iv, 12);
    aead_key(&s->a, t->suite == 0x1303 ? AEAD_CHACHA : AEAD_AES128, key);
    s->seq = 0;
    s->on = true;
    crypto_wipe(key, sizeof key);
}
static void nonce_of(struct side *s, uint8_t n[12])
{
    memcpy(n, s->iv, 12);
    for (int i = 0; i < 8; i++)
        n[11 - i] ^= (uint8_t)(s->seq >> (8 * i));
    s->seq++;
}

/* TLS 1.2: a record's nonce, and what is sealed with it but not sent. AES
 * sends the nonce's last 8 bytes along; here they are the count. */
static void old_head(struct side *s, uint8_t nonce[12], uint8_t ad[13], int type, size_t n)
{
    for (int i = 0; i < 8; i++)
        ad[7 - i] = (uint8_t)(s->seq >> (8 * i));
    ad[8] = (uint8_t)type;
    ad[9] = ad[10] = 3;
    ad[11] = (uint8_t)(n >> 8);
    ad[12] = (uint8_t)n;
    if (s->a.kind == AEAD_AES128) {
        memcpy(nonce, s->iv, 4);
        memcpy(nonce + 4, ad, 8);
        s->seq++;
    } else {
        nonce_of(s, nonce);
    }
}

static bool put_record(struct tls *t, int type, const void *data, size_t n)     /* n <= RECORD */
{
    size_t lead = t->tx.on && t->old && t->tx.a.kind == AEAD_AES128 ? 8 : 0, body = n + (t->tx.on ? t->old ? 16 + lead : 17 : 0);
    if (t->out_at && t->nout + 5 + body > OUT) {
        memmove(t->out, t->out + t->out_at, t->nout - t->out_at);
        t->nout -= t->out_at;
        t->out_at = 0;
    }
    if (t->nout + 5 + body > OUT)
        return false;
    uint8_t *p = t->out + t->nout;
    p[0] = (uint8_t)(t->tx.on && !t->old ? 23 : type);
    p[1] = 3;
    p[2] = 3;
    p[3] = (uint8_t)(body >> 8);
    p[4] = (uint8_t)body;
    memcpy(p + 5 + lead, data, n);
    if (t->tx.on && t->old) {
        uint8_t nonce[12], ad[13];
        old_head(&t->tx, nonce, ad, type, n);
        memcpy(p + 5, nonce + 4, lead);
        aead_seal(&t->tx.a, nonce, ad, 13, p + 5 + lead, n, p + 5 + lead + n);
    } else if (t->tx.on) {
        uint8_t nonce[12];
        p[5 + n] = (uint8_t)type;
        nonce_of(&t->tx, nonce);
        aead_seal(&t->tx.a, nonce, p, 5, p + 5, n + 1, p + 5 + n + 1);
    }
    t->nout += 5 + body;
    return true;
}
static void alert(struct tls *t, int level, int what)
{
    uint8_t a[2] = { (uint8_t)level, (uint8_t)what };
    put_record(t, 21, a, 2);
}

static uint8_t *w16(uint8_t *p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; return p + 2; }
struct tls *tls_new(const char *host, int64_t now, const uint8_t random[64])
{
    size_t h = strlen(host);
    if (!h || h > 253)
        return NULL;
    struct tls *t = kmalloc(sizeof *t);
    if (!t)
        return NULL;
    memset(t, 0, sizeof *t);
    if (!(t->hs = kmalloc(HS))) {
        kfree(t);
        return NULL;
    }
    memcpy(t->host, host, h);
    t->now = now;
    memcpy(t->priv, random, 32);
    hmac_sha256((const uint8_t *)"p256", 4, random, 32, t->priv256);
    sha2_init(&t->script, 256);
    uint8_t m[900], pub[65], *p = m + 4, *ext;
    /* what goes out in the open comes from the random bytes through a hash, never as they are */
    p = w16(p, 0x0303);
    hmac_sha256((const uint8_t *)"hello", 5, random + 32, 32, p);
    memcpy(t->hello, p, 32);
    p += 32;
    *p++ = 32;
    hmac_sha256((const uint8_t *)"session", 7, random + 32, 32, t->session);
    memcpy(p, t->session, 32);
    p += 32;
    static const uint16_t suites[] = { 0x1303, 0x1301, 0xcca9, 0xcca8, 0xc02b, 0xc02f };        /* (the last four are TLS 1.2's) */
    p = w16(p, (int)sizeof suites);
    for (size_t i = 0; i < sizeof suites / 2; i++)
        p = w16(p, suites[i]);
    *p++ = 1;
    *p++ = 0;
    ext = p;
    p += 2;
    p = w16(p, 0), p = w16(p, (int)h + 5), p = w16(p, (int)h + 3), *p++ = 0, p = w16(p, (int)h);        /* the server's name */
    memcpy(p, host, h);
    p += h;
    p = w16(p, 43), p = w16(p, 5), *p++ = 4, p = w16(p, 0x0304), p = w16(p, 0x0303);    /* TLS 1.3, or 1.2 */
    p = w16(p, 10), p = w16(p, 6), p = w16(p, 4), p = w16(p, 0x1d), p = w16(p, 0x17);   /* X25519, P-256 */
    p = w16(p, 11), p = w16(p, 2), *p++ = 1, *p++ = 0;                  /* for 1.2: points written in full, */
    p = w16(p, 23), p = w16(p, 0);                                      /* the better master secret, */
    p = w16(p, 0xff01), p = w16(p, 1), *p++ = 0;                        /* and no second handshake */
    static const uint16_t algs[] = { 0x0403, 0x0503, 0x0804, 0x0805, 0x0806, 0x0401, 0x0501, 0x0601 };
    p = w16(p, 13), p = w16(p, 2 + (int)sizeof algs), p = w16(p, (int)sizeof algs);
    for (size_t i = 0; i < sizeof algs / 2; i++)
        p = w16(p, algs[i]);
    static const char alpn[] = "\x00\x10\x00\x0b\x00\x09\x08http/1.1";
    memcpy(p, alpn, sizeof alpn - 1);
    p += sizeof alpn - 1;
    x25519(pub, t->priv, NULL);
    p = w16(p, 51), p = w16(p, 107), p = w16(p, 105), p = w16(p, 0x1d), p = w16(p, 32);
    memcpy(p, pub, 32);
    p += 32;
    p256(pub, t->priv256, NULL);
    p = w16(p, 0x17), p = w16(p, 65);
    memcpy(p, pub, 65);
    p += 65;
    if (p - m > 255 && p - m < 512) {   /* some old machines on the way choke on these lengths (RFC 7685) */
        int pad = MAX(512 - (int)(p - m) - 4, 1);
        p = w16(p, 21), p = w16(p, pad);
        memset(p, 0, (size_t)pad);
        p += pad;
    }
    w16(ext, (int)(p - ext - 2));
    size_t n = (size_t)(p - m);
    m[0] = 1;
    m[1] = 0;
    w16(m + 2, (int)n - 4);
    sha2_add(&t->script, m, n);
    put_record(t, 22, m, n);
    t->out[2] = 1;                      /* the first record says 1.0, for old machines on the way */
    return t;
}
void tls_free(struct tls *t)
{
    if (!t)
        return;
    if (t->cert_copy)
        kfree(t->cert_copy);
    kfree(t->hs);
    crypto_wipe(t, sizeof *t);
    kfree(t);
}

/* ---- the handshake ---- */
/* The secret only the two of us can know, from the server's half. Ours is used up. */
static bool agree(struct tls *t, const uint8_t *share, uint8_t common[32])
{
    uint8_t point[65];
    bool ok;
    if (t->group == 0x17) {
        ok = p256(point, t->priv256, share);
        memcpy(common, point + 1, 32);
    } else {
        ok = x25519(common, t->priv, share);
    }
    crypto_wipe(point, sizeof point);
    crypto_wipe(t->priv, 32);
    crypto_wipe(t->priv256, 32);
    return ok;
}
static int on_hello(struct tls *t, const uint8_t *p, size_t n)
{
    static const uint8_t retry[32] = { 0xcf, 0x21, 0xad, 0x74, 0xe5, 0x9a, 0x61, 0x11, 0xbe, 0x1d, 0x8c, 0x02, 0x1e, 0x65, 0xb8, 0x91,
                                       0xc2, 0xa2, 0x11, 0x16, 0x7a, 0xbb, 0x8c, 0x5e, 0x07, 0x9e, 0x09, 0xe2, 0xc8, 0xa8, 0x33, 0x9c };
    const uint8_t *end = p + n, *share = NULL;
    bool v13 = false;
    if (n >= 2 && p[0] == 3 && p[1] < 3)
        return fail(t, T_VERSION);      /* TLS 1.1 and older are not safe any more */
    if (n < 38 || p[0] != 3 || p[1] != 3)
        return fail(t, T_PROTOCOL);
    memcpy(t->hello + 32, p + 2, 32);
    if (!memcmp(p + 2, retry, 32))
        return fail(t, T_VERSION);      /* it wants a key exchange that we have not got */
    size_t sid = p[34];
    p += 35;
    if ((size_t)(end - p) < sid + 3)
        return fail(t, T_PROTOCOL);
    bool echoed = sid == 32 && !memcmp(p, t->session, 32);
    p += sid;
    t->suite = p[0] << 8 | p[1];
    if (p[2])
        return fail(t, T_PROTOCOL);
    p += 3;
    if (end - p >= 2) {
        if (end - p - 2 != (p[0] << 8 | p[1]))
            return fail(t, T_PROTOCOL);
        p += 2;
        while (end - p >= 4) {
            int type = p[0] << 8 | p[1], len = p[2] << 8 | p[3];
            p += 4;
            if (end - p < len)
                return fail(t, T_PROTOCOL);
            if (type == 43 && len == 2)
                v13 = p[0] == 3 && p[1] == 4;
            if (type == 51 && ((len == 36 && p[0] == 0 && p[1] == 0x1d && p[2] == 0 && p[3] == 32) ||
                               (len == 69 && p[0] == 0 && p[1] == 0x17 && p[2] == 0 && p[3] == 65)))
                share = p + 4, t->group = p[1];
            if (type == 23 && !len)
                t->extended = true;
            if (type == 0xff01 && (len != 1 || p[0]))
                return fail(t, T_PROTOCOL);     /* it thinks that we have met */
            p += len;
        }
    }
    if (!v13) {
        /* A server that has TLS 1.3 says so in its random bytes when it uses
         * 1.2: then somebody on the way took 1.3 out of our offer. */
        if (!memcmp(t->hello + 56, "DOWNGRD", 7) && t->hello[63] <= 1)
            return fail(t, T_TAMPERED);
        if (t->suite != 0xcca9 && t->suite != 0xcca8 && t->suite != 0xc02b && t->suite != 0xc02f)
            return fail(t, T_VERSION);
        t->old = true;
        t->state = S2_CERT;
        return 0;
    }
    if (!echoed || !share || (t->suite != 0x1301 && t->suite != 0x1303))
        return fail(t, T_PROTOCOL);
    uint8_t common[32], zero[32] = { 0 }, early[32], derived[32], hs[32], none[32], hash[32], secret[32];
    if (!agree(t, share, common))
        return fail(t, T_PROTOCOL);
    sha2(256, "", 0, none);
    hmac_sha256(zero, 32, zero, 32, early);
    expand(early, "derived", none, 32, derived, 32);
    hmac_sha256(derived, 32, common, 32, hs);
    so_far(t, hash);
    expand(hs, "c hs traffic", hash, 32, t->client_hs, 32);
    expand(hs, "s hs traffic", hash, 32, secret, 32);
    set_side(t, &t->rx, secret);
    expand(hs, "derived", none, 32, derived, 32);
    hmac_sha256(derived, 32, zero, 32, t->master);      /* (its first 32 bytes) */
    crypto_wipe(common, 32);
    crypto_wipe(hs, 32);
    crypto_wipe(secret, 32);
    t->state = S_EXTENSIONS;
    return 0;
}

static int on_cert(struct tls *t, const uint8_t *p, size_t n)
{
    struct der raw[CHAIN];
    int k = 0;
    if (!(t->cert_copy = kmalloc(n + 1)))
        return fail(t, T_MEMORY);
    memcpy(t->cert_copy, p, n);
    p = t->cert_copy;
    const uint8_t *end = p + n;
    size_t lead = t->old ? 3 : 4, more = t->old ? 0 : 2;                /* (TLS 1.3 adds a few things) */
    if (n < lead || (!t->old && p[0]) || (size_t)(p[lead - 3] << 16 | p[lead - 2] << 8 | p[lead - 1]) != n - lead)
        return fail(t, T_PROTOCOL);
    p += lead;
    while (p < end) {
        if (end - p < 3)
            return fail(t, T_PROTOCOL);
        size_t len = (size_t)(p[0] << 16 | p[1] << 8 | p[2]);
        p += 3;
        if ((size_t)(end - p) < len + more)
            return fail(t, T_PROTOCOL);
        if (k < CHAIN)
            raw[k++] = (struct der){ p, p + len };
        p += len;
        if (t->old)
            continue;
        size_t ext = (size_t)(p[0] << 8 | p[1]);
        p += 2;
        if ((size_t)(end - p) < ext)
            return fail(t, T_PROTOCOL);
        p += ext;
    }
    int e = check_chain(raw, k, t->host, t->now, &t->key);
    if (e)
        return fail(t, e);
    if (t->old && ((t->suite & 0xff) == 0xa9 || (t->suite & 0xff) == 0x2b) == (t->key.kind == K_RSA))
        return fail(t, T_CERT);         /* another kind of key than was agreed */
    t->state = t->old ? S2_KEY : S_VERIFY;
    return 0;
}

/* ---- TLS 1.2's own ---- */
static void hmac_2(const uint8_t *key, size_t nkey, const uint8_t *a, size_t na, const uint8_t *b, size_t nb, uint8_t out[32])
{
    uint8_t m[32 + 32 + 64];
    memcpy(m, a, na);
    memcpy(m + na, b, nb);
    hmac_sha256(key, nkey, m, na + nb, out);
    crypto_wipe(m, sizeof m);
}
/* RFC 5246, section 5. The seed is up to 64 bytes, the label up to 22. */
static void old_expand(const uint8_t *key, size_t nkey, const char *label, const uint8_t *seed, size_t nseed, uint8_t *out, size_t n)
{
    uint8_t s[96], a[32], b[32];
    size_t l = strlen(label);
    memcpy(s, label, l);
    memcpy(s + l, seed, nseed);
    hmac_sha256(key, nkey, s, l + nseed, a);
    while (n) {
        size_t k = MIN(n, (size_t)32);
        hmac_2(key, nkey, a, 32, s, l + nseed, b);
        memcpy(out, b, k);
        out += k;
        n -= k;
        hmac_sha256(key, nkey, a, 32, a);
    }
    crypto_wipe(a, 32);
    crypto_wipe(b, 32);
}
static int on_key(struct tls *t, const uint8_t *p, size_t n)            /* the server's half, signed */
{
    if (n < 4 || p[0] != 3 || p[1] || (p[2] != 0x1d && p[2] != 0x17) || p[3] != (p[2] == 0x17 ? 65 : 32))
        return fail(t, T_PROTOCOL);
    size_t k = 4 + (size_t)p[3];
    if (n < k + 4 || (size_t)(p[k + 2] << 8 | p[k + 3]) != n - k - 4)
        return fail(t, T_PROTOCOL);
    t->group = p[2];
    memcpy(t->share, p + 4, p[3]);
    int alg = p[k] << 8 | p[k + 1], bits;
    bool rsa = true, pss = false;
    switch (alg) {
    case 0x0403: rsa = false; bits = 256; break;        /* (in 1.2 the curve may be either) */
    case 0x0503: rsa = false; bits = 384; break;
    case 0x0401: bits = 256; break;
    case 0x0501: bits = 384; break;
    case 0x0601: bits = 512; break;
    case 0x0804: pss = true; bits = 256; break;
    case 0x0805: pss = true; bits = 384; break;
    case 0x0806: pss = true; bits = 512; break;
    default: return fail(t, T_PROTOCOL);
    }
    if (rsa != (t->key.kind == K_RSA))
        return fail(t, T_CERT);
    struct sha2 s;
    uint8_t digest[64];
    sha2_init(&s, bits);
    sha2_add(&s, t->hello, 64);
    sha2_add(&s, p, k);
    sha2_end(&s, digest);
    if (!check_sig(&t->key, bits, pss, digest, p + k + 4, n - k - 4))
        return fail(t, T_CERT);
    t->state = S2_DONE;
    return 0;
}
static int on_done(struct tls *t, size_t n)             /* it has said its piece: our half, and the keys */
{
    uint8_t common[32], keys[88], m[4 + 1 + 65] = { 16, 0, 0 }, hash[32], pub[65];
    if (n)
        return fail(t, T_PROTOCOL);
    size_t len = t->group == 0x17 ? 65 : 32;
    if (len == 65)
        p256(pub, t->priv256, NULL);
    else
        x25519(pub, t->priv, NULL);
    if (!agree(t, t->share, common))
        return fail(t, T_PROTOCOL);
    if (t->asked) {
        static const uint8_t empty[7] = { 11, 0, 0, 3, 0, 0, 0 };
        sha2_add(&t->script, empty, 7);
        put_record(t, 22, empty, 7);
    }
    m[3] = (uint8_t)(len + 1);
    m[4] = (uint8_t)len;
    memcpy(m + 5, pub, len);
    sha2_add(&t->script, m, 5 + len);
    put_record(t, 22, m, 5 + len);
    so_far(t, hash);
    if (t->extended)
        old_expand(common, 32, "extended master secret", hash, 32, t->master, 48);
    else
        old_expand(common, 32, "master secret", t->hello, 64, t->master, 48);
    uint8_t seed[64];
    memcpy(seed, t->hello + 32, 32);
    memcpy(seed + 32, t->hello, 32);
    old_expand(t->master, 48, "key expansion", seed, 64, keys, sizeof keys);
    bool aes = (t->suite & 0xff00) == 0xc000;
    size_t k = aes ? 16 : 32, v = aes ? 4 : 12;
    aead_key(&t->tx.a, aes ? AEAD_AES128 : AEAD_CHACHA, keys);
    aead_key(&t->rx.a, aes ? AEAD_AES128 : AEAD_CHACHA, keys + k);
    memcpy(t->tx.iv, keys + 2 * k, v);
    memcpy(t->rx.iv, keys + 2 * k + v, v);
    t->tx.seq = t->rx.seq = 0;
    uint8_t ccs = 1, ours[16] = { 20, 0, 0, 12 };
    put_record(t, 20, &ccs, 1);
    t->tx.on = true;
    old_expand(t->master, 48, "client finished", hash, 32, ours + 4, 12);
    sha2_add(&t->script, ours, 16);
    put_record(t, 22, ours, 16);
    crypto_wipe(common, sizeof common);
    crypto_wipe(keys, sizeof keys);
    t->state = S2_CHANGE;
    return 0;
}
static int old_finished(struct tls *t, const uint8_t *m, size_t n)
{
    uint8_t hash[32], want[12], d = 0;
    so_far(t, hash);
    old_expand(t->master, 48, "server finished", hash, 32, want, 12);
    for (int i = 0; n == 16 && i < 12; i++)
        d |= want[i] ^ m[4 + i];
    if (n != 16 || d)
        return fail(t, T_TAMPERED);
    crypto_wipe(t->master, sizeof t->master);
    t->state = S_OPEN;
    return 0;
}

static int on_verify(struct tls *t, const uint8_t *p, size_t n)
{
    if (n < 4 || (size_t)(p[2] << 8 | p[3]) != n - 4)
        return fail(t, T_PROTOCOL);
    int alg = p[0] << 8 | p[1], kind = K_RSA, bits = 256;
    switch (alg) {
    case 0x0403: kind = K_P256; break;
    case 0x0503: kind = K_P384; bits = 384; break;
    case 0x0804: break;
    case 0x0805: bits = 384; break;
    case 0x0806: bits = 512; break;
    default: return fail(t, T_PROTOCOL);
    }
    if (kind != t->key.kind)
        return fail(t, T_CERT);
    static const char what[] = "TLS 1.3, server CertificateVerify";     /* and its zero */
    uint8_t m[64 + sizeof what + 32], digest[64];
    memset(m, ' ', 64);
    memcpy(m + 64, what, sizeof what);
    so_far(t, m + 64 + sizeof what);
    sha2(bits, m, sizeof m, digest);
    if (!check_sig(&t->key, bits, true, digest, p + 4, n - 4))
        return fail(t, T_CERT);
    t->state = S_FINISHED;
    return 0;
}

static void finish_with(const uint8_t secret[32], const uint8_t hash[32], uint8_t out[32])
{
    uint8_t k[32];
    expand(secret, "finished", (const uint8_t *)"", 0, k, 32);
    hmac_sha256(k, 32, hash, 32, out);
    crypto_wipe(k, 32);
}
static int on_finished(struct tls *t, const uint8_t *m, size_t n)       /* m: the whole message */
{
    uint8_t hash[32], want[32], ours[36] = { 20, 0, 0, 32 }, server[32], client[32];
    so_far(t, hash);
    finish_with(t->rx.secret, hash, want);
    uint8_t d = 0;
    for (int i = 0; n == 36 && i < 32; i++)
        d |= want[i] ^ m[4 + i];
    if (n != 36 || d)
        return fail(t, T_TAMPERED);
    sha2_add(&t->script, m, n);
    so_far(t, hash);
    expand(t->master, "c ap traffic", hash, 32, client, 32);
    expand(t->master, "s ap traffic", hash, 32, server, 32);
    uint8_t ccs = 1;
    put_record(t, 20, &ccs, 1);         /* means nothing; some machines on the way expect it */
    set_side(t, &t->tx, t->client_hs);
    if (t->asked) {
        static const uint8_t empty[8] = { 11, 0, 0, 4, 0, 0, 0, 0 };
        sha2_add(&t->script, empty, 8);
        put_record(t, 22, empty, 8);
        so_far(t, hash);
    }
    finish_with(t->client_hs, hash, ours + 4);
    put_record(t, 22, ours, 36);
    set_side(t, &t->tx, client);
    set_side(t, &t->rx, server);
    crypto_wipe(client, 32);
    crypto_wipe(server, 32);
    crypto_wipe(t->client_hs, 32);
    crypto_wipe(t->master, 32);
    t->state = S_OPEN;
    return 0;
}

static int on_message(struct tls *t, const uint8_t *m, size_t n, bool last)     /* last: nothing follows it in hand */
{
    static const uint8_t want[] = { 2, 8, 11, 15, 20, 0xff, 11, 12, 14, 0xff, 20 };
    int type = m[0], e = 0;
    if (t->old) {
        if (type == 0 && n == 4)
            return 0;                   /* it would like to begin again: no */
        if (type == 13 && t->state == S2_DONE && !t->asked) {
            t->asked = true;
            sha2_add(&t->script, m, n);
            return 0;
        }
        if (type != want[t->state] || (t->state >= S2_DONE && !last))
            return fail(t, T_PROTOCOL);
        if (type != 20)
            sha2_add(&t->script, m, n);
        return type == 11 ? on_cert(t, m + 4, n - 4) : type == 12 ? on_key(t, m + 4, n - 4) : type == 14 ? on_done(t, n - 4) : old_finished(t, m, n);
    }
    if (t->state == S_OPEN) {
        if (type == 4)
            return 0;                   /* a ticket for next time: not used */
        if (type != 24 || n != 5 || m[4] > 1 || !last)
            return fail(t, T_PROTOCOL);
        uint8_t next[32];
        if (m[4]) {                     /* new keys, both ways */
            static const uint8_t update[5] = { 24, 0, 0, 1, 0 };
            if (!put_record(t, 22, update, 5))
                return fail(t, T_PROTOCOL);
            expand(t->tx.secret, "traffic upd", (const uint8_t *)"", 0, next, 32);
            set_side(t, &t->tx, next);
        }
        expand(t->rx.secret, "traffic upd", (const uint8_t *)"", 0, next, 32);
        set_side(t, &t->rx, next);
        crypto_wipe(next, 32);
        return 0;
    }
    if (type == 13 && t->state == S_CERT && !t->asked) {
        if (n < 5 || m[4])
            return fail(t, T_PROTOCOL);
        t->asked = true;
        sha2_add(&t->script, m, n);
        return 0;
    }
    if (type != want[t->state] || (t->state == S_FINISHED && !last))
        return fail(t, T_PROTOCOL);     /* (the keys change here: nothing may be left over) */
    if (type == 2 || type == 11)
        sha2_add(&t->script, m, n);
    if (type == 2) {
        e = on_hello(t, m + 4, n - 4);
        if (!e && !t->old && !last)
            e = fail(t, T_PROTOCOL);
    } else if (type == 8) {
        sha2_add(&t->script, m, n);
        t->state = S_CERT;
    } else if (type == 11)
        e = on_cert(t, m + 4, n - 4);
    else if (type == 15) {
        e = on_verify(t, m + 4, n - 4);
        sha2_add(&t->script, m, n);
    } else
        e = on_finished(t, m, n);
    return e;
}

static int on_record(struct tls *t, uint8_t *r, size_t n)               /* n: with its 5 bytes of head */
{
    int type = r[0];
    uint8_t *p = r + 5;
    n -= 5;
    if (t->old && r[2] != 3)
        return fail(t, T_PROTOCOL);
    if (type == 20 && t->old) {         /* from here on it uses the keys: only now, and never again */
        if (t->state != S2_CHANGE || t->rx.on || t->nhs || n != 1 || p[0] != 1)
            return fail(t, T_PROTOCOL);
        t->rx.on = true;
        t->state = S2_FINISHED;
        return 0;
    }
    if (type == 20)                     /* ChangeCipherSpec, which means nothing now */
        return t->state != S_OPEN && n == 1 && p[0] == 1 ? 0 : fail(t, T_PROTOCOL);
    if (t->rx.on && t->old) {
        uint8_t nonce[12], ad[13];
        size_t lead = t->rx.a.kind == AEAD_AES128 ? 8 : 0;
        if (n < lead + 16)
            return fail(t, T_PROTOCOL);
        n -= lead + 16;
        old_head(&t->rx, nonce, ad, type, n);
        memcpy(nonce + 12 - lead, p, lead);             /* (the server may count as it likes) */
        p += lead;
        if (!aead_open(&t->rx.a, nonce, ad, 13, p, n, p + n))
            return fail(t, T_TAMPERED);
    } else if (t->rx.on) {
        uint8_t nonce[12];
        if (type == 21 && t->state != S_OPEN && n == 2)
            return fail(t, T_REFUSED);  /* it gave up before it had our keys */
        if (type != 23 || n < 17)
            return fail(t, T_PROTOCOL);
        n -= 16;
        nonce_of(&t->rx, nonce);
        if (!aead_open(&t->rx.a, nonce, r, 5, p, n, p + n))
            return fail(t, T_TAMPERED);
        while (n && !p[n - 1])
            n--;
        if (!n)
            return fail(t, T_PROTOCOL);
        type = p[--n];
    }
    if (n > RECORD)
        return fail(t, T_PROTOCOL);
    if (type == 21) {
        if (n != 2)
            return fail(t, T_PROTOCOL);
        if (p[1] == 0 && t->state == S_OPEN) {
            t->ended = true;
            return 0;
        }
        if (p[1] == 90 || (p[0] == 1 && p[1] == 112 && !t->rx.on))
            return 0;                   /* (old servers mutter that they don't know the name, and go on) */
        return fail(t, p[1] == 70 || p[1] == 40 || p[1] == 71 ? T_VERSION : T_REFUSED);
    }
    if (type == 23) {
        if (t->state != S_OPEN || t->nhs)
            return fail(t, T_PROTOCOL);
        memcpy(t->plain + t->nplain, p, n);             /* tls_feed left room */
        t->nplain += n;
        return 0;
    }
    if (type != 22 || !n || t->nhs + n > HS)
        return fail(t, T_PROTOCOL);
    memcpy(t->hs + t->nhs, p, n);
    t->nhs += n;
    size_t at = 0;
    while (t->nhs - at >= 4) {
        size_t len = 4 + (size_t)(t->hs[at + 1] << 16 | t->hs[at + 2] << 8 | t->hs[at + 3]);
        if (len > HS)
            return fail(t, T_PROTOCOL);
        if (t->nhs - at < len)
            break;
        int e = on_message(t, t->hs + at, len, t->nhs - at == len);
        if (e)
            return e;
        at += len;
    }
    memmove(t->hs, t->hs + at, t->nhs - at);
    t->nhs -= at;
    return 0;
}

static bool plain_room(struct tls *t)
{
    if (t->plain_at) {
        memmove(t->plain, t->plain + t->plain_at, t->nplain - t->plain_at);
        t->nplain -= t->plain_at;
        t->plain_at = 0;
    }
    return t->nplain <= RECORD;
}
static int pump(struct tls *t)
{
    size_t at = 0;
    while (!t->error && !t->ended && t->nin - at >= 5) {
        size_t n = 5 + (size_t)(t->in[at + 3] << 8 | t->in[at + 4]);
        if (n > IN || t->in[at + 1] != 3) {
            fail(t, T_PROTOCOL);
            break;
        }
        if (t->nin - at < n || !plain_room(t))
            break;
        on_record(t, t->in + at, n);
        at += n;
    }
    memmove(t->in, t->in + at, t->nin - at);
    t->nin -= at;
    if (t->error && !t->said_goodbye) {
        t->said_goodbye = true;
        static const uint8_t code[] = { 80, 80, 10, 70, 80, 20, 48, 42, 45, 42 };
        if (t->error != T_REFUSED)
            alert(t, 2, code[MIN(-200 - t->error + 1, 9)]);
    }
    return t->error;
}
size_t tls_room(const struct tls *t) { return t->error || t->ended ? 0 : IN - t->nin; }
int tls_feed(struct tls *t, const uint8_t *data, size_t n)
{
    while (n && !t->error && !t->ended) {
        size_t k = MIN(n, IN - t->nin);
        if (!k)
            return fail(t, T_PROTOCOL);                 /* more than tls_room said */
        memcpy(t->in + t->nin, data, k);
        t->nin += k;
        data += k;
        n -= k;
        pump(t);
    }
    return t->error;
}
size_t tls_out(struct tls *t, const uint8_t **p)
{
    *p = t->out + t->out_at;
    return t->nout - t->out_at;
}
void tls_sent(struct tls *t, size_t n)
{
    t->out_at += n;
    if (t->out_at >= t->nout)
        t->out_at = t->nout = 0;
}
bool tls_ready(const struct tls *t) { return t->state == S_OPEN && !t->error; }
int tls_version(const struct tls *t) { return t->state == S_HELLO ? 0 : t->old ? 12 : 13; }
int tls_error(const struct tls *t) { return t->error; }
bool tls_ended(const struct tls *t) { return t->ended; }
size_t tls_unread(const struct tls *t) { return t->nplain - t->plain_at; }
int tls_write(struct tls *t, const void *data, size_t n)
{
    if (t->error)
        return t->error;
    size_t done = 0;
    while (t->state == S_OPEN && !t->said_goodbye && done < n) {
        size_t k = MIN(n - done, (size_t)RECORD);
        if (!put_record(t, 23, (const uint8_t *)data + done, k))
            break;
        done += k;
    }
    return (int)done;
}
int tls_read(struct tls *t, void *buf, size_t cap)
{
    size_t n = MIN(cap, t->nplain - t->plain_at);
    memcpy(buf, t->plain + t->plain_at, n);
    t->plain_at += n;
    if (n && !t->error)
        pump(t);                        /* what was waiting for room */
    return (int)n;
}
void tls_goodbye(struct tls *t)
{
    if (t->state == S_OPEN && !t->said_goodbye && !t->error)
        alert(t, 1, 0);
    t->said_goodbye = true;
}
