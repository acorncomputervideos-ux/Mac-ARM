/*
 * src/net/crypto.c and tls.c on this machine; tests/host/test_tls.py runs it:
 *   test_tls vectors FILE          "op expected arg arg..." a line, in hex
 *   test_tls get PORT NAME TIME ROOTS STEP BYTES
 *                                  a page from 127.0.0.1, STEP bytes at a time;
 *                                  sends BYTES first (0: a small request)
 *   test_tls fuzz ROUNDS CERT...   damaged certificates and conversations
 */
#include <arpa/inet.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "src/net/tls.c"
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static size_t unhex(const char *s, uint8_t *out)
{
    size_t n = 0;
    unsigned v;
    if (*s == '-')
        return 0;
    for (; s[0] && s[1] && sscanf(s, "%2x", &v) == 1; s += 2)
        out[n++] = (uint8_t)v;
    return n;
}
static int vectors(const char *path)
{
    static char line[200000];
    static uint8_t a[8][40000], out[40000];
    size_t n[8];
    int bad = 0, count = 0;
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f)) {
        char *op = strtok(line, " \n"), *w;
        int k = 0;
        while ((w = strtok(NULL, " \n")) && k < 8)
            n[k] = unhex(w, a[k]), k++;
        size_t got = 0;                 /* a[0] is what is expected */
        if (!strncmp(op, "sha", 3)) {
            got = (size_t)sha2(atoi(op + 3), a[1], n[1], out);
        } else if (!strcmp(op, "hmac")) {
            hmac_sha256(a[1], n[1], a[2], n[2], out), got = 32;
        } else if (!strcmp(op, "hkdf")) {
            hkdf_expand(a[1], a[2], n[2], out, n[0]), got = n[0];
        } else if (!strcmp(op, "x25519")) {
            bool ok = x25519(out, a[1], n[2] ? a[2] : NULL);
            got = ok || n[0] ? 32 : 0;
        } else if (!strcmp(op, "p256")) {
            got = p256(out, a[1], n[2] ? a[2] : NULL) ? 65 : 0;
        } else if (!strcmp(op, "chacha") || !strcmp(op, "aes")) {
            struct aead k;
            aead_key(&k, *op == 'c' ? AEAD_CHACHA : AEAD_AES128, a[1]);
            memcpy(out, a[4], n[4]);
            aead_seal(&k, a[2], a[3], n[3], out, n[4], out + n[4]);
            got = n[4] + 16;
            uint8_t back[40000];
            memcpy(back, out, got);
            if (!aead_open(&k, a[2], a[3], n[3], back, n[4], back + n[4]) || memcmp(back, a[4], n[4]))
                got = 0;
            back[(size_t)count % (n[4] + 16)] ^= 1;
            if (got && aead_open(&k, a[2], a[3], n[3], back, n[4], back + n[4]))
                got = 0;                /* a changed one must not open */
        } else {                        /* signatures: bits key digest sig [e] */
            bool ok;
            int bits = (int)n[3] * 8;
            if (!strcmp(op, "pkcs1"))
                ok = rsa_check_pkcs1(a[2], n[2], 65537, bits, a[3], a[4], n[4]);
            else if (!strcmp(op, "pss"))
                ok = rsa_check_pss(a[2], n[2], 65537, bits, a[3], a[4], n[4]);
            else
                ok = ecdsa_check(n[2] == 65 ? 256 : 384, a[2], n[2], a[3], n[3], a[4], n[4]);
            out[0] = ok;
            got = 1;
        }
        count++;
        if ((got != n[0] || memcmp(out, a[0], got)) && ++bad < 10)
            printf("  vector %d (%s) is wrong\n", count, op);
    }
    printf("  %d vectors, %d wrong\n", count, bad);
    return bad || !count;
}

static uint8_t *load(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = (size_t)ftell(f);
    rewind(f);
    uint8_t *p = malloc(*n + 1);
    *n = fread(p, 1, *n, f);
    fclose(f);
    return p;
}

static int get(char **v)
{
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(v[0])), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    int s = socket(AF_INET, SOCK_STREAM, 0), e = 0;
    size_t step = (size_t)atoi(v[4]), more = (size_t)atoi(v[5]), nroots = 0;
    struct timeval wait = { 5, 0 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    if (connect(s, (struct sockaddr *)&to, sizeof to))
        return perror("connect"), 9;
    uint8_t rnd[64], buf[20000];
    FILE *f = fopen("/dev/urandom", "rb");
    if (fread(rnd, 1, 64, f) != 64)
        return 9;
    fclose(f);
    tls_extra_roots = load(v[3], &nroots);
    tls_extra_roots_size = (uint32_t)nroots;
    struct tls *t = tls_new(v[1], atoll(v[2]), rnd);
    char req[200];
    size_t sent = 0, total = 0, want = (size_t)snprintf(req, sizeof req, "GET / HTTP/1.0\r\nX-Length: %zu\r\n\r\n", more);
    unsigned sum = 0, out = 0;
    uint8_t *body = calloc(1, more + 1);
    for (;;) {
        const uint8_t *p;
        size_t n;
        if (tls_ready(t) && sent < want + more) {
            int k = sent < want ? tls_write(t, req + sent, want - sent) : tls_write(t, body, want + more - sent);
            sent += (size_t)k;
        }
        while ((n = tls_out(t, &p)) != 0) {
            ssize_t k = send(s, p, n, MSG_NOSIGNAL);
            if (k <= 0)
                break;
            tls_sent(t, (size_t)k);
            out += (unsigned)k;
        }
        if ((e = tls_error(t)) != 0)
            break;
        int r;
        while ((r = tls_read(t, buf, 7001)) > 0)
            for (int i = 0; i < r; i++, total++)
                sum = sum * 31 + buf[i];
        if ((e = tls_error(t)) != 0 || tls_ended(t))
            break;
        size_t room = MIN(tls_room(t), MIN(step, sizeof buf));
        if (tls_ready(t) && sent < want + more)
            continue;
        ssize_t k = recv(s, buf, room, 0);
        if (k <= 0) {
            e = tls_ready(t) ? 1 : 2;   /* cut off, without a goodbye */
            break;
        }
        tls_feed(t, buf, (size_t)k);
    }
    printf("%d %zu %u %d %04x %d %s\n", e, total, sum, tls_version(t), t->suite, t->group, e < -1 ? tls_error_text(e) : "");
    tls_goodbye(t);
    tls_free(t);
    free(body);
    free((void *)tls_extra_roots);
    close(s);
    return 0;
}

static int fuzz(int rounds, char **files, int n)
{
    uint8_t *cert[16], rnd[64] = { 5 };
    size_t len[16];
    int kept = 0;
    n = MIN(n, 16);
    for (int i = 0; i < n; i++)
        cert[i] = load(files[i], &len[i]);
    srand(7);
    for (int r = 0; r < rounds; r++) {
        int i = rand() % n;
        size_t l = len[i];
        uint8_t *p = malloc(l + 1);
        memcpy(p, cert[i], l);
        for (int k = rand() % 6; k >= 0; k--)
            p[(size_t)rand() % l] = (uint8_t)(rand() % 3 ? rand() : p[(size_t)rand() % l] ^ 1 << rand() % 8);
        if (rand() % 5 == 0)
            l = (size_t)rand() % l;
        uint8_t *q = malloc(l ? l : 1); /* its own block, so that a step beyond the end is seen */
        memcpy(q, p, l);
        struct cert c;
        if (parse_cert(q, l, &c)) {
            kept++;
            cert_names(&c, "www.example.org");
            allowed_name(&c, "www.example.org");
            if (r % 40 == 0)
                signed_by(&c, &c.key);
        }
        struct der raw[2] = { { q, q + l }, { cert[(i + 1) % n], cert[(i + 1) % n] + len[(i + 1) % n] } };
        struct key k;
        if (r % 40 == 0 && check_chain(raw, 2, "www.example.org", 1700000000, &k) == T_OK)
            return printf("  a damaged certificate was believed\n"), 1;
        free(p);
        free(q);
        if (r % 20 == 0) {              /* a server that talks nonsense */
            struct tls *t = tls_new("www.example.org", 1700000000, rnd);
            uint8_t junk[600];
            t->state = rand() % 6;      /* wherever the talk has got to */
            if (rand() % 2) {
                t->old = true;
                t->state = S_OPEN + rand() % 6;
                t->suite = rand() % 2 ? 0xc02f : 0xcca9;
                t->group = rand() % 2 ? 0x17 : 0x1d;
            }
            for (int j = 0; j < 8 && !tls_error(t); j++) {
                size_t m = 5 + (size_t)rand() % 500;
                for (size_t b = 0; b < m; b++)
                    junk[b] = (uint8_t)rand();
                junk[0] = (uint8_t)(rand() % 8 ? 22 : 20 + rand() % 5);
                junk[1] = 3;
                junk[3] = (uint8_t)((m - 5) >> 8);
                junk[4] = (uint8_t)(m - 5);
                static const uint8_t type[] = { 2, 8, 11, 15, 20, 4, 24, 13, 12, 14 };
                if (m > 60) {
                    junk[5] = type[rand() % 10];
                    junk[6] = 0;
                    junk[7] = (uint8_t)((m - 9) >> 8);
                    junk[8] = (uint8_t)(m - 9);
                    junk[9] = junk[10] = 3;
                    if (junk[5] == 12 && rand() % 2)
                        junk[10] = 0, junk[11] = 0x1d, junk[12] = 32;
                }
                tls_feed(t, junk, m);
                uint8_t sink[100];
                tls_read(t, sink, sizeof sink);
            }
            tls_free(t);
        }
    }
    for (int i = 0; i < n; i++)
        free(cert[i]);
    printf("  %d damaged certificates and %d nonsense conversations did no harm (%d could still be read)\n", rounds, rounds / 20, kept);
    return 0;
}

static int roots(void)                  /* the list itself makes sense */
{
    int n = 0;
    for (const uint8_t *p = tls_roots; p < tls_roots + tls_roots_size; n++) {
        size_t k = (size_t)(p[33] << 8 | p[34]);
        if (p[32] < 1 || p[32] > 3 || (p[32] == 1 ? k < 256 || k > 512 || !(p[34 + k] & 1) : k != (p[32] == 2 ? 65u : 97u) || p[35] != 4))
            return printf("  root %d is odd\n", n), 1;
        p += 35 + k;
    }
    return printf("  %d roots\n", n), 0;
}
/* every certificate of a file, signed by itself: real ones, by real authorities */
static int selves(char **files, int n)
{
    int good = 0, old = 0, bad = 0;
    for (int i = 0; i < n; i++) {
        size_t l;
        uint8_t *p = load(files[i], &l);
        struct cert c;
        struct key k;
        if (!parse_cert(p, l, &c) || !c.ca || !der_same(&c.issuer, &c.subject))
            printf("  %s can't be read\n", files[i]), bad++;
        else if (!root_key(&c.subject, 0, &k))
            old++;
        else if (signed_by(&c, &c.key))
            good++;
        else {
            struct der alg = c.sigalg, oid;
            der_want(&alg, 6, &oid);
            if (IS(oid, "\x2a\x86\x48\x86\xf7\x0d\x01\x01\x05"))
                old++;                  /* SHA-1: refused, as it should be */
            else
                printf("  %s: its signature was not accepted\n", files[i]), bad++;
        }
        free(p);
    }
    printf("  real authorities' certificates: %d signatures checked, %d too old to check, %d wrong\n", good, old, bad);
    return bad || good < 50;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "vectors"))
        return vectors(argv[2]);
    if (argc > 7 && !strcmp(argv[1], "get"))
        return get(argv + 2);
    if (argc > 3 && !strcmp(argv[1], "fuzz"))
        return fuzz(atoi(argv[2]), argv + 3, argc - 3);
    if (argc > 2 && !strcmp(argv[1], "selves"))
        return selves(argv + 2, argc - 2);
    if (argc == 2 && !strcmp(argv[1], "roots"))
        return roots();
    return 2;
}
