#pragma once
/*
 * One game on two Ninefolds (2.0; original code; docs/FENCE.md). Both play
 * the same game from the same seed, and all that is sent is what each one's
 * hands did, sixtieth by sixtieth: a step is taken only when both sides'
 * hands for it are known. What I do counts TW_LATE steps later, on both, so
 * there is time for it to arrive.
 *
 * Over the Fence has asked both people, made a key that only the two
 * computers have, and left a note of it for the game. The game:
 *
 *   in its start:   if (tw_begin()) { its choices, the same on both; its dice from tw.seed }
 *   in its tick:    instead of a step:  while (n-- > 0 && tw_step(mine, &in0, &in1, sum)) game_step(in0, in1);
 *                   once a tick, even for no step: tw_idle()
 *   and it draws tw_words() if that isn't NULL.
 *
 * tw.side is 0 for who asked. A hand is 16 bits. `sum` is a number made
 * of the game's state: if they ever differ the two games are not the same
 * any more, and it is better to stop than to go on.
 */
#include "src/include/crypto.h"
#ifndef TW_CRYPTO_ELSEWHERE
#define be32 crypto_be32                /* (the Toolbox has one of that name) */
#include "src/net/crypto.c"
#undef be32
#endif
#define TW_MAGIC 0x4e66546fu
enum { TW_PORT = 5411, TW_LATE = 5, TW_KEPT = 64, TW_VERSION = 1 };
struct tw_note {
    uint32_t magic, ip, seed;
    uint16_t version, side;
    uint8_t key[32];
    char me[32], them[32];
};
enum { TW_ALONE, TW_WAITING, TW_PLAYING, TW_OVER };
static struct {
    int state, side, sock;
    uint32_t ip, seed;
    char me[32], them[32];
    struct aead out, in;
    uint64_t packets, seen;             /* the last of theirs */
    uint32_t at;                        /* the next step to take */
    uint32_t mine_to, theirs_to;        /* hands known for the steps before these */
    uint32_t they_have;                 /* mine, that they say they have: all before this */
    uint16_t mine[TW_KEPT], theirs[TW_KEPT];
    uint32_t sum_at, sum, their_sum_at, their_sum;
    uint32_t heard, sent, begun;
    const char *why;                    /* it is over */
} tw;

static void tw_nonce(uint8_t n[12], uint64_t k)
{
    memset(n, 0, 12);
    for (int i = 0; i < 8; i++)
        n[11 - i] = (uint8_t)(k >> i * 8);
}
static void tw_p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static uint32_t tw_g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void tw_begin_with(const struct tw_note *n)
{
    uint8_t k[32];
    memset(&tw, 0, sizeof tw);
    tw.side = n->side & 1, tw.ip = n->ip, tw.seed = n->seed;
    memcpy(tw.me, n->me, 31), memcpy(tw.them, n->them, 31);
    for (int s = 0; s < 2; s++) {
        hkdf_expand(n->key, s ? "answerer" : "asker", s ? 8 : 5, k, 32);
        aead_key(s == tw.side ? &tw.out : &tw.in, AEAD_CHACHA, k);
    }
    crypto_wipe(k, sizeof k);
    tw.mine_to = tw.theirs_to = TW_LATE;       /* nobody's hands do anything in the first few */
    tw.begun = tw.heard = TickCount();
    tw.sum_at = tw.their_sum_at = 0xffffffffu;
    tw.sock = NetUDPOpen(TW_PORT);
    tw.state = tw.sock < 0 ? TW_OVER : TW_WAITING;
    if (tw.sock < 0)
        tw.why = "The network is not there";
}
static bool tw_asked(void) { return (tw.state == TW_ALONE || tw.state == TW_OVER) && NFTakeLeft(NULL, 0) > 0; }      /* while it is open: is there a note? */
static bool tw_begin(void)
{
    struct tw_note n;
    bool ok = NFTakeLeft(&n, sizeof n) == sizeof n && n.magic == TW_MAGIC && n.version == TW_VERSION;
    if (ok)
        tw_begin_with(&n);
    crypto_wipe(&n, sizeof n);
    return ok;
}
/* number 8 (not sealed), then sealed: kind, which step is next here (4), all of theirs before this is here (4),
 * a sum's step and sum (8), my hands from (4), how many (1), them (2 each) */
static void tw_send(int kind)
{
    uint8_t p[8 + 26 + TW_KEPT * 2 + 16], nonce[12];
    uint32_t from = tw.they_have;
    int n = (int)MIN(tw.mine_to - from, (uint32_t)TW_KEPT);
    uint64_t k = ++tw.packets;
    for (int i = 0; i < 8; i++)
        p[i] = (uint8_t)(k >> (56 - i * 8));
    p[8] = (uint8_t)kind, tw_p32(p + 9, tw.at), tw_p32(p + 13, tw.theirs_to), tw_p32(p + 17, tw.sum_at), tw_p32(p + 21, tw.sum), tw_p32(p + 25, from), p[29] = (uint8_t)n;
    for (int i = 0; i < n; i++)
        p[30 + i * 2] = (uint8_t)(tw.mine[(from + (uint32_t)i) % TW_KEPT] >> 8), p[31 + i * 2] = (uint8_t)tw.mine[(from + (uint32_t)i) % TW_KEPT];
    tw_nonce(nonce, k);
    aead_seal(&tw.out, nonce, p, 8, p + 8, (size_t)(22 + n * 2), p + 30 + n * 2);
    NetUDPSend(tw.sock, tw.ip, TW_PORT, p, 30 + n * 2 + 16);
    tw.sent = TickCount();
}
static void tw_stop(const char *why)
{
    if (tw.state == TW_ALONE || tw.state == TW_OVER)
        return;
    tw.state = TW_OVER, tw.why = why;
    for (int i = 0; i < 3; i++)
        tw_send(2);
    NetUDPClose(tw.sock);
}
static void tw_leave(void) { tw_stop("You have left the game"); }
static void tw_heard(uint8_t *p, int n)
{
    uint8_t nonce[12];
    uint64_t k = 0;
    if (n < 46 || n > 8 + 22 + TW_KEPT * 2 + 16)
        return;
    for (int i = 0; i < 8; i++)
        k = k << 8 | p[i];
    tw_nonce(nonce, k);
    if (k <= tw.seen || !aead_open(&tw.in, nonce, p, 8, p + 8, (size_t)n - 24, p + n - 16))
        return;                         /* an old one, one again, or nobody we know */
    tw.seen = k, tw.heard = TickCount();
    int many = p[29];
    if (n != 30 + many * 2 + 16)
        return;
    if (p[8] == 2) {
        tw.state = TW_OVER, tw.why = "They have left the game";
        NetUDPClose(tw.sock);
        return;
    }
    if (tw.state == TW_WAITING)
        tw.state = TW_PLAYING;
    uint32_t have = tw_g32(p + 13), from = tw_g32(p + 25);
    if (have > tw.they_have && have <= tw.mine_to)
        tw.they_have = have;
    for (int i = 0; i < many; i++) {
        uint32_t s = from + (uint32_t)i;
        if (s == tw.theirs_to && s < tw.at + TW_KEPT)
            tw.theirs[s % TW_KEPT] = (uint16_t)(p[30 + i * 2] << 8 | p[31 + i * 2]), tw.theirs_to++;
    }
    tw.their_sum_at = tw_g32(p + 17), tw.their_sum = tw_g32(p + 21);
    if (tw.their_sum_at == tw.sum_at && tw.sum_at != 0xffffffffu && tw.their_sum != tw.sum)
        tw_stop("The two games no longer agree");
}
/* Once a tick: what has come is taken in, and what they haven't got is said again. */
static void tw_idle(void)
{
    static uint8_t p[1500];
    uint32_t ip, now;
    uint16_t port;
    int n;
    if (tw.state == TW_ALONE || tw.state == TW_OVER)
        return;
    for (int i = 0; i < 24 && tw.state != TW_OVER && (n = NetUDPReceive(tw.sock, p, sizeof p, &ip, &port)) > 0; i++)
        if (ip == tw.ip)
            tw_heard(p, n);
    if (tw.state == TW_OVER)
        return;
    now = TickCount();                  /* (after what was heard, never before it) */
    if (now - tw.heard > (tw.state == TW_WAITING ? 3600u : 900u))
        tw_stop(tw.state == TW_WAITING ? "They did not come" : "They can't be reached any more");
    else if (now != tw.sent && (tw.they_have < tw.mine_to || now - tw.sent > 6))
        tw_send(1);
}
/* One step, if it can be taken: what my hands do now, and both hands for this step, the asker's first. */
static bool tw_step(uint16_t mine, uint16_t *in0, uint16_t *in1, uint32_t sum)
{
    if (tw.state != TW_PLAYING || tw.theirs_to <= tw.at || tw.mine_to - tw.they_have >= TW_KEPT - 1)
        return false;
    if (tw.at % 64 == 0) {
        tw.sum_at = tw.at, tw.sum = sum;
        if (tw.their_sum_at == tw.at && tw.their_sum != sum) {
            tw_stop("The two games no longer agree");
            return false;
        }
    }
    uint16_t a = tw.mine[tw.at % TW_KEPT], b = tw.theirs[tw.at % TW_KEPT];
    *in0 = tw.side ? b : a, *in1 = tw.side ? a : b;
    tw.at++;
    tw.mine[tw.mine_to % TW_KEPT] = mine, tw.mine_to++;
    return true;
}
static bool tw_on(void) { return tw.state != TW_ALONE; }
/* What to say over the game, or NULL. */
static const char *tw_words(void)
{
    static char t[64];
    uint32_t quiet = TickCount() - tw.heard;
    if (tw.state == TW_OVER)
        return tw.why;
    if (tw.state == TW_WAITING)
        ksnprintf(t, sizeof t, "Waiting for %s", tw.them);
    else if (tw.state == TW_PLAYING && quiet > 60)
        ksnprintf(t, sizeof t, "%s has gone quiet", tw.them);
    else
        return NULL;
    return t;
}
static uint32_t tw_sum(uint32_t h, const void *p, int n)       /* of a part of the state */
{
    for (const uint8_t *b = p; n-- > 0; b++)
        h = (h ^ *b) * 16777619u;
    return h;
}
