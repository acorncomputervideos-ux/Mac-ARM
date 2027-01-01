#pragma once
/*
 * A line between two Ninefolds that nobody else can listen to (2.0;
 * original code; docs/FENCE.md). Made of src/net/crypto.c's parts, in the
 * way the Noise Protocol's XX pattern and ZRTP's short words are:
 *
 *   asker -> answerer   "NF2N", version, the asker's own key, a promise (the hash of its once-only key)
 *   answerer -> asker   its own key, its once-only key
 *   asker -> answerer   its once-only key, which must be the promised one
 *
 * Three x25519 agreements (once-only with once-only, and each one's own with
 * the other's once-only) give a key for each direction; everything after is
 * sealed with ChaCha20-Poly1305, numbered, so that nothing can be read,
 * changed, left out or said twice. Three words come of it all. If they are
 * the same on both screens nobody is in the middle: the promise means that
 * somebody there has one guess in 262,144.
 *
 * Every piece on the wire: its length (two bytes), then it.
 */
enum { LK_DATA = 4096, LK_PIECE = LK_DATA + 1 + 16, LK_OUT = 4 * (LK_PIECE + 2), LK_KNOCKS = 600, LK_SILENT = 1500, LK_PING = 300 };
enum { LK_OFF, LK_CALLING, LK_PROMISED, LK_ANSWERING, LK_ANSWERED, LK_OPEN };
struct lk {
    int step, sock;
    bool asker;
    uint32_t born, heard, spoke;        /* ticks */
    uint8_t once[32], once_pub[32], them[32], promise[32];
    struct sha2 all;                    /* of every word of the greeting */
    struct aead out, in;
    uint64_t nout, nin;
    uint8_t words;                      /* hello has been said here */
    uint8_t word[3];
    int nrx, ntx;
    uint8_t rx[LK_PIECE + 2], tx[LK_OUT];
};
static uint8_t lk_secret[32], lk_me[32];        /* this computer's own key, and its public half */

static const char lk_word[64][9] = {
    "Anchor", "Apple", "Badger", "Banjo", "Basket", "Biscuit", "Button", "Candle", "Carrot", "Castle", "Cheese", "Cherry", "Comet", "Cushion", "Dragon", "Drum",
    "Falcon", "Feather", "Fiddle", "Garden", "Ginger", "Goose", "Hammer", "Harbour", "Hedgehog", "Igloo", "Island", "Jacket", "Jelly", "Kettle", "Kipper", "Ladder",
    "Lemon", "Lighter", "Marble", "Mitten", "Monkey", "Muffin", "Needle", "Noodle", "Oyster", "Pancake", "Parrot", "Pepper", "Piano", "Pickle", "Puffin", "Pumpkin",
    "Rabbit", "Ribbon", "Rocket", "Saddle", "Scarf", "Spoon", "Squirrel", "Teapot", "Thistle", "Tiger", "Tractor", "Trumpet", "Umbrella", "Violin", "Walrus", "Whistle",
};
static void lk_words(const struct lk *l, char *t, int cap) { ksnprintf(t, (size_t)cap, "%s  %s  %s", lk_word[l->word[0]], lk_word[l->word[1]], lk_word[l->word[2]]); }

static void lk_end(struct lk *l)
{
    if (l->step != LK_OFF)
        NetTCPAbort(l->sock);
    crypto_wipe(l, sizeof *l);
    l->step = LK_OFF;
}
static void lk_close(struct lk *l)      /* what has been said still goes */
{
    if (l->step == LK_OFF)
        return;
    if (l->ntx)
        NetTCPSend(l->sock, l->tx, l->ntx);
    NetTCPClose(l->sock);
    crypto_wipe(l, sizeof *l);
    l->step = LK_OFF;
}
static bool lk_put(struct lk *l, const uint8_t *p, int n)
{
    if (l->ntx + n + 2 > LK_OUT)
        return false;
    l->tx[l->ntx] = (uint8_t)(n >> 8), l->tx[l->ntx + 1] = (uint8_t)n;
    memcpy(l->tx + l->ntx + 2, p, (size_t)n);
    l->ntx += n + 2;
    return true;
}
static bool lk_once(struct lk *l) { return NFRandomBytes(l->once, 32) && x25519(l->once_pub, l->once, NULL); }
static bool lk_call(struct lk *l, uint32_t ip, uint16_t port, uint32_t now)
{
    memset(l, 0, sizeof *l);
    if (!lk_once(l) || (l->sock = NetTCPConnect(ip, port)) < 0)
        return false;
    l->step = LK_CALLING, l->asker = true, l->born = l->heard = l->spoke = now;
    return true;
}
static bool lk_answer(struct lk *l, int sock, uint32_t now)
{
    memset(l, 0, sizeof *l);
    l->sock = sock;
    if (!lk_once(l)) {
        NetTCPAbort(sock);
        return false;
    }
    l->step = LK_ANSWERING, l->born = l->heard = l->spoke = now;
    return true;
}
static bool lk_agree(struct lk *l, const uint8_t their_once[32])
{
    uint8_t h[32], k[96], prk[32], out[32];
    sha2_end(&l->all, h);
    bool ok = x25519(k, l->once, their_once);
    ok &= x25519(k + 32, l->asker ? lk_secret : l->once, l->asker ? their_once : l->them);      /* the asker's own, the answerer's once-only */
    ok &= x25519(k + 64, l->asker ? l->once : lk_secret, l->asker ? l->them : their_once);
    hmac_sha256(h, 32, k, sizeof k, prk);
    hkdf_expand(prk, "asker", 5, out, 32), aead_key(l->asker ? &l->out : &l->in, AEAD_CHACHA, out);
    hkdf_expand(prk, "answerer", 8, out, 32), aead_key(l->asker ? &l->in : &l->out, AEAD_CHACHA, out);
    hkdf_expand(h, "words", 5, out, 32);
    for (int i = 0; i < 3; i++)
        l->word[i] = out[i] & 63;
    crypto_wipe(k, sizeof k), crypto_wipe(prk, sizeof prk), crypto_wipe(out, sizeof out), crypto_wipe(l->once, sizeof l->once);
    l->step = LK_OPEN;
    return ok;
}
static void lk_nonce(uint8_t n[12], uint64_t k)
{
    memset(n, 0, 12);
    for (int i = 0; i < 8; i++)
        n[11 - i] = (uint8_t)(k >> i * 8);
}
/* Something to say: false if there is no room for it just now. */
static bool lk_say(struct lk *l, int kind, const void *data, int n)
{
    if (l->step != LK_OPEN || n < 0 || n > LK_DATA || l->ntx + n + 1 + 16 + 2 > LK_OUT)
        return false;
    uint8_t *p = l->tx + l->ntx, nonce[12];
    int all = n + 1 + 16;
    p[0] = (uint8_t)(all >> 8), p[1] = (uint8_t)all, p[2] = (uint8_t)kind;
    if (n)
        memcpy(p + 3, data, (size_t)n);
    lk_nonce(nonce, l->nout++);
    aead_seal(&l->out, nonce, p, 2, p + 2, (size_t)n + 1, p + 3 + n);
    l->ntx += all + 2;
    return true;
}
static bool lk_greeting(struct lk *l, const uint8_t *p, int n)   /* a piece of it; false: that was no Ninefold */
{
    uint8_t m[72];
    switch (l->step) {
    case LK_ANSWERING:
        if (n != 69 || memcmp(p, "NF2N\1", 5) || !memcmp(p + 5, lk_me, 32))
            return false;
        memcpy(l->them, p + 5, 32), memcpy(l->promise, p + 37, 32);
        sha2_init(&l->all, 256), sha2_add(&l->all, p, 69);
        memcpy(m, lk_me, 32), memcpy(m + 32, l->once_pub, 32);
        sha2_add(&l->all, m, 64);
        l->step = LK_ANSWERED;
        return lk_put(l, m, 64);
    case LK_PROMISED:
        if (n != 64 || !memcmp(p, lk_me, 32))
            return false;
        memcpy(l->them, p, 32);
        sha2_add(&l->all, p, 64), sha2_add(&l->all, l->once_pub, 32);
        return lk_put(l, l->once_pub, 32) && lk_agree(l, p + 32);
    case LK_ANSWERED:
        if (n != 32)
            return false;
        sha2(256, p, 32, m);
        if (memcmp(m, l->promise, 32))
            return false;
        sha2_add(&l->all, p, 32);
        return lk_agree(l, p);
    }
    return false;
}
/* Often. -1: the line has gone; 0: nothing said; else what was said (from 1): its words in `data`, *n of them. */
static int lk_hear(struct lk *l, uint8_t data[LK_DATA], int *n, uint32_t now)
{
    if (l->step == LK_OFF)
        return -1;
    int s = NetTCPState(l->sock);
    if (l->step == LK_CALLING) {
        if (s == kNetEstablished) {
            uint8_t m[69] = "NF2N\1";
            memcpy(m + 5, lk_me, 32), sha2(256, l->once_pub, 32, m + 37);
            sha2_init(&l->all, 256), sha2_add(&l->all, m, 69);
            lk_put(l, m, 69);
            l->step = LK_PROMISED;
        } else if (s <= kNetListen) {
            return -1;
        }
    }
    if (l->step != LK_OPEN ? now - l->born > LK_KNOCKS : now - l->heard > LK_SILENT)
        return -1;
    if (l->step == LK_OPEN && now - l->spoke > LK_PING && !l->ntx)
        lk_say(l, 255, NULL, 0), l->spoke = now;
    if (l->ntx && l->step != LK_CALLING) {
        int k = NetTCPSend(l->sock, l->tx, l->ntx);
        if (k > 0)
            l->ntx -= k, memmove(l->tx, l->tx + k, (size_t)l->ntx), l->spoke = now;
        else if (k < 0 && k != -11)
            return -1;
    }
    for (;;) {
        int want = l->nrx < 2 ? 2 : 2 + (l->rx[0] << 8 | l->rx[1]);
        if (want > (int)sizeof l->rx || (l->nrx >= 2 && want < 2 + (l->step == LK_OPEN ? 17 : 1)))
            return -1;
        if (l->nrx < want) {
            if (l->step == LK_CALLING)
                return 0;
            int k = NetTCPReceive(l->sock, l->rx + l->nrx, want - l->nrx);
            if (k == -11)
                return 0;
            if (k <= 0)
                return -1;
            l->nrx += k, l->heard = now;
            continue;
        }
        l->nrx = 0;
        int got = want - 2;
        if (l->step != LK_OPEN) {
            if (!lk_greeting(l, l->rx + 2, got))
                return -1;
            continue;
        }
        uint8_t nonce[12];
        lk_nonce(nonce, l->nin);
        if (!aead_open(&l->in, nonce, l->rx, 2, l->rx + 2, (size_t)got - 16, l->rx + 2 + got - 16))
            return -1;
        l->nin++;
        int kind = l->rx[2];
        if (!kind || kind == 255)
            continue;
        *n = got - 17;
        memcpy(data, l->rx + 3, (size_t)*n);
        return kind;
    }
}
