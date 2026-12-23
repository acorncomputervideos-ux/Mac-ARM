/*
 * WPA2-Personal's 4-way and group key handshakes for the joining side:
 * see wpa.h. AES here only unwraps the group key (RFC 3394), once per
 * exchange, so it is written to be short. Original code.
 */
#include "wpa.h"
#include "sha1.h"
#include "rng.h"
#include "kprintf.h"

/* ---- AES-128, decrypting ---- */
static uint8_t sbox[256], unsbox[256];

static uint8_t mul(uint8_t a, uint8_t b)
{
    uint8_t r = 0;
    for (; b; b >>= 1) {
        if (b & 1)
            r ^= a;
        a = (uint8_t)(a << 1 ^ (a & 0x80 ? 0x1b : 0));
    }
    return r;
}

static void tables(void)
{
    if (sbox[0])
        return;
    uint8_t p = 1, q = 1;
    do {                                        /* p runs through the field, q is its inverse */
        p = mul(p, 3);
        q = mul(q, 0xf6);
        uint8_t x = q;
        for (int i = 1; i < 5; i++)
            x ^= (uint8_t)(q << i | q >> (8 - i));
        sbox[p] = x ^ 0x63;
        unsbox[x ^ 0x63] = p;
    } while (p != 1);
    sbox[0] = 0x63;
    unsbox[0x63] = 0;
}

static void expand(const uint8_t key[16], uint8_t w[176])
{
    tables();
    memcpy(w, key, 16);
    uint8_t rc = 1;
    for (int i = 16; i < 176; i += 4) {
        uint8_t t[4] = { w[i - 4], w[i - 3], w[i - 2], w[i - 1] };
        if (i % 16 == 0) {
            uint8_t f = t[0];
            t[0] = sbox[t[1]] ^ rc;
            t[1] = sbox[t[2]];
            t[2] = sbox[t[3]];
            t[3] = sbox[f];
            rc = mul(rc, 2);
        }
        for (int k = 0; k < 4; k++)
            w[i + k] = w[i - 16 + k] ^ t[k];
    }
}

static void decrypt(const uint8_t w[176], uint8_t s[16])
{
    for (int i = 0; i < 16; i++)
        s[i] ^= w[160 + i];
    for (int r = 9; r >= 0; r--) {
        uint8_t t[16];
        for (int i = 0; i < 16; i++)            /* rows back, bytes back */
            t[(i + 4 * (i % 4)) % 16] = unsbox[s[i]];
        for (int i = 0; i < 16; i++)
            s[i] = t[i] ^ w[r * 16 + i];
        for (int c = 0; r && c < 16; c += 4) {
            uint8_t a = s[c], b = s[c + 1], d = s[c + 2], e = s[c + 3];
            s[c]     = mul(a, 14) ^ mul(b, 11) ^ mul(d, 13) ^ mul(e, 9);
            s[c + 1] = mul(a, 9) ^ mul(b, 14) ^ mul(d, 11) ^ mul(e, 13);
            s[c + 2] = mul(a, 13) ^ mul(b, 9) ^ mul(d, 14) ^ mul(e, 11);
            s[c + 3] = mul(a, 11) ^ mul(b, 13) ^ mul(d, 9) ^ mul(e, 14);
        }
    }
}

bool wpa_unwrap(const uint8_t kek[16], const uint8_t *in, size_t n, uint8_t *out)
{
    if (n < 24 || n % 8)
        return false;
    uint8_t w[176], a[8], b[16];
    expand(kek, w);
    int blocks = (int)(n / 8) - 1;
    memcpy(a, in, 8);
    memmove(out, in + 8, n - 8);
    for (int j = 5; j >= 0; j--)
        for (int i = blocks; i >= 1; i--) {
            uint32_t t = (uint32_t)(blocks * j + i);
            memcpy(b, a, 8);
            for (int k = 0; k < 4; k++)
                b[7 - k] ^= (uint8_t)(t >> (8 * k));
            memcpy(b + 8, out + 8 * (i - 1), 8);
            decrypt(w, b);
            memcpy(a, b, 8);
            memcpy(out + 8 * (i - 1), b + 8, 8);
        }
    for (int k = 0; k < 8; k++)
        if (a[k] != 0xA6)
            return false;
    return true;
}

/* ---- keys ---- */
void wpa_prf(const uint8_t *key, size_t nkey, const char *label, const uint8_t *data, size_t n, uint8_t *out, size_t nout)
{
    uint8_t m[128], h[20];
    size_t l = strlen(label);
    if (l + 1 + n + 1 > sizeof m)
        return;
    memcpy(m, label, l + 1);                    /* with its zero */
    memcpy(m + l + 1, data, n);
    for (uint8_t c = 0; nout; c++) {
        m[l + 1 + n] = c;
        hmac_sha1(key, nkey, m, l + 2 + n, h);
        size_t k = nout < 20 ? nout : 20;
        memcpy(out, h, k);
        out += k;
        nout -= k;
    }
}

static void make_ptk(struct wpa_sup *s)
{
    uint8_t d[76], ptk[48];
    bool ap_low = memcmp(s->ap, s->own, 6) < 0, an_low = memcmp(s->anonce, s->snonce, 32) < 0;
    memcpy(d, ap_low ? s->ap : s->own, 6);
    memcpy(d + 6, ap_low ? s->own : s->ap, 6);
    memcpy(d + 12, an_low ? s->anonce : s->snonce, 32);
    memcpy(d + 44, an_low ? s->snonce : s->anonce, 32);
    wpa_prf(s->pmk, 32, "Pairwise key expansion", d, sizeof d, ptk, sizeof ptk);
    memcpy(s->kck, ptk, 16);
    memcpy(s->kek, ptk + 16, 16);
    memcpy(s->tk, ptk + 32, 16);
    s->have_ptk = true;
}

void wpa_begin(struct wpa_sup *s, const uint8_t pmk[32], const uint8_t own[6], int group)
{
    memset(s, 0, sizeof *s);
    memcpy(s->pmk, pmk, 32);
    memcpy(s->own, own, 6);
    static const uint8_t ie[22] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4,  /* version 1, group cipher */
                                    1, 0, 0x00, 0x0F, 0xAC, 4,          /* pairwise: CCMP */
                                    1, 0, 0x00, 0x0F, 0xAC, 2,          /* a password (PSK) */
                                    0, 0 };
    memcpy(s->ie, ie, sizeof ie);
    s->ie[7] = (uint8_t)(group == 2 ? 2 : 4);
    s->ie_len = sizeof ie;
}

/* ---- key frames ----
 * EAPOL: version, type (3: key), length; then the descriptor: type (2:
 * RSN), information, key length, replay counter (at 9), nonce (17), IV
 * (49), receive counter (65), 8 reserved, MIC (81), data length (97),
 * data (99). */
enum { K_PAIR = 0x0008, K_ACK = 0x0080, K_MIC = 0x0100, K_SECURE = 0x0200, K_ERROR = 0x0400, K_REQUEST = 0x0800,
       K_ENCRYPTED = 0x1000 };
#define KEY_FRAME 99

static uint16_t be(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static bool mic_ok(const struct wpa_sup *s, const uint8_t *p, size_t n)
{
    static uint8_t copy[1024];
    uint8_t h[20], diff = 0;
    if (n > sizeof copy)
        return false;
    memcpy(copy, p, n);
    memset(copy + 81, 0, 16);
    hmac_sha1(s->kck, 16, copy, n, h);
    for (int i = 0; i < 16; i++)
        diff |= h[i] ^ p[81 + i];
    return !diff;
}

static size_t answer(const struct wpa_sup *s, const uint8_t *p, uint16_t info, const uint8_t *nonce, const uint8_t *data,
                     size_t ndata, uint8_t *r)
{
    uint8_t h[20];
    size_t n = KEY_FRAME + ndata;
    memset(r, 0, KEY_FRAME);
    r[0] = 1;                                   /* 802.1X-2001, which every access point takes */
    r[1] = 3;
    r[2] = (uint8_t)((n - 4) >> 8);
    r[3] = (uint8_t)(n - 4);
    r[4] = 2;
    r[5] = (uint8_t)(info >> 8);
    r[6] = (uint8_t)info;
    memcpy(r + 9, p + 9, 8);
    if (nonce)
        memcpy(r + 17, nonce, 32);
    r[97] = (uint8_t)(ndata >> 8);
    r[98] = (uint8_t)ndata;
    if (ndata)
        memcpy(r + KEY_FRAME, data, ndata);
    hmac_sha1(s->kck, 16, r, n, h);
    memcpy(r + 81, h, 16);
    return n;
}

/* The group key among the decrypted key data. True if it is a new one. */
static bool find_gtk(struct wpa_sup *s, const uint8_t *d, size_t n, const uint8_t *rsc, bool *found)
{
    *found = false;
    for (size_t o = 0; o + 2 <= n && d[o + 1] && o + 2 + d[o + 1] <= n; o += 2 + (size_t)d[o + 1]) {
        const uint8_t *e = d + o;
        if (e[0] != 0xDD || e[1] < 6 + 16 || e[2] != 0x00 || e[3] != 0x0F || e[4] != 0xAC || e[5] != 1)
            continue;
        size_t l = (size_t)e[1] - 6;
        if (l != 16 && l != 32)
            continue;
        *found = true;
        uint8_t id = e[6] & 3;
        if (s->gtk_len == l && s->gtk_id == id && !memcmp(s->gtk, e + 8, l))
            return false;                       /* the one in use: setting it again would restart its counters */
        memcpy(s->gtk, e + 8, l);
        s->gtk_len = (uint8_t)l;
        s->gtk_id = id;
        memcpy(s->gtk_rsc, rsc, 8);
        return true;
    }
    return false;
}

int wpa_input(struct wpa_sup *s, const uint8_t *p, size_t n, const uint8_t from[6], uint8_t *reply, size_t *nreply)
{
    static uint8_t plain[512];
    *nreply = 0;
    if (n < KEY_FRAME || p[1] != 3 || p[4] != 2)
        return 0;
    size_t len = 4 + (size_t)be(p + 2), nd = be(p + 97);
    if (len > n || KEY_FRAME + nd > len)
        return 0;
    uint16_t info = be(p + 5), ver = info & 7;
    if (ver != 2 || !(info & K_ACK) || (info & (K_ERROR | K_REQUEST)))
        return 0;                               /* 2: HMAC-SHA1 and AES, what CCMP with a password uses */

    if ((info & K_PAIR) && !(info & K_MIC)) {   /* message 1: its nonce */
        if (!s->have_snonce) {
            if (!rng_bytes(s->snonce, 32))
                return 0;
            s->have_snonce = true;
        }
        s->m1++;
        if (!s->have_ptk || memcmp(s->ap, from, 6) || memcmp(s->anonce, p + 17, 32)) {
            memcpy(s->ap, from, 6);
            memcpy(s->anonce, p + 17, 32);
            make_ptk(s);
            s->installed = false;
        }
        *nreply = answer(s, p, (uint16_t)(ver | K_PAIR | K_MIC), s->snonce, s->ie, s->ie_len, reply);
        return WPA_REPLY;
    }
    if (!(info & K_MIC) || !s->have_ptk || memcmp(s->ap, from, 6) || !mic_ok(s, p, len))
        return 0;
    if (s->seen_mic && memcmp(p + 9, s->replay, 8) <= 0)
        return 0;                               /* an old one again */
    if (!(info & K_ENCRYPTED) || nd > sizeof plain || !wpa_unwrap(s->kek, p + KEY_FRAME, nd, plain))
        return 0;
    if ((info & K_PAIR) && memcmp(p + 17, s->anonce, 32))
        return 0;
    if (!(info & K_PAIR) && !s->installed)
        return 0;
    bool found, fresh = find_gtk(s, plain, nd - 8, p + 65, &found);
    memset(plain, 0, sizeof plain);
    if (!found)
        return 0;
    memcpy(s->replay, p + 9, 8);
    s->seen_mic = true;
    int what = WPA_REPLY | (fresh ? WPA_SET_GROUP : 0);
    if (info & K_PAIR) {                        /* message 3: the keys may be used */
        s->m3++;
        *nreply = answer(s, p, (uint16_t)(ver | K_PAIR | K_MIC | K_SECURE), NULL, NULL, 0, reply);
        if (!s->installed)
            what |= WPA_SET_PAIR | WPA_OPEN;
        s->installed = true;
    } else {
        *nreply = answer(s, p, (uint16_t)(ver | K_MIC | K_SECURE), NULL, NULL, 0, reply);
    }
    return what;
}
