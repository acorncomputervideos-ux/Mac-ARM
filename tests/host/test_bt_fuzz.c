/* Bluetooth in bad company (src/bluetooth/bt.c): nonsense from the chip and
 * from the air, some of it nearly right, for the sanitizers to watch. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../src/bluetooth/bt.c"

static uint64_t clock_us;
static uint8_t q[1 << 16];
static size_t qn, qat;
static long states[8];
int kprintf(const char *f, ...) { (void)f; return 0; }
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static uint32_t seed = 1;
static uint32_t rnd(uint32_t n) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return seed % n; }
static uint64_t f_now(void) { return clock_us += 20; }
static void f_sleep(int ms) { clock_us += (uint64_t)ms * 1000; }
static void f_speed(uint32_t b) { (void)b; }
static void f_mix(int16_t *p, uint32_t n) { for (uint32_t i = 0; i < 2 * n; i++) p[i] = (int16_t)rnd(65536); }
static size_t f_receive(uint8_t *p, size_t cap)
{
    size_t some = 1 + rnd(400), n = MIN(cap, MIN(qn - qat, some));
    memcpy(p, q + qat, n);
    if ((qat += n) == qn)
        qat = qn = 0;
    return n;
}
static void put(const void *p, size_t n) { if (qn + n <= sizeof q) memcpy(q + qn, p, n), qn += n; }
static void ev(int code, const uint8_t *p, int n) { uint8_t h[3] = { 4, (uint8_t)code, (uint8_t)n }; put(h, 3); put(p, (size_t)n); }
static const uint8_t EAR[6] = { 1, 2, 3, 4, 5, 6 };

static void to_us(int handle, int cid, const uint8_t *p, int n)
{
    uint8_t b[1100];
    b[0] = 2;
    w16(b + 1, (uint32_t)handle | 0x2000);
    w16(b + 3, (uint32_t)n + 4);
    w16(w16(b + 5, (uint32_t)n), (uint32_t)cid);
    memcpy(b + 9, p, (size_t)n);
    put(b, 9 + (size_t)n);
}

/* The other side: mostly helpful, with a slip now and then. */
static int slip;
static void f_send(const uint8_t *p, size_t n)
{
    if (rnd(1000) < (uint32_t)slip)
        return;                                 /* lost */
    uint8_t b[300] = { 0 };
    if (p[0] == 1) {
        int op = (int)le16(p + 1);
        b[0] = 0, b[1] = 1, memcpy(b + 2, p + 1, 2);
        if (op == 0x0401 || op == 0x0405 || op == 0x0411 || op == 0x0413 || op == 0x0419 || op == 0x0406 || op == 0x0409) {
            ev(0x0f, b, 4);
        } else {
            b[0] = 1, memcpy(b + 1, p + 1, 2), b[3] = 0;
            if (op == 0x1005)
                memcpy(b + 4, "\xfd\x03\x40\x08\x00\x08\x00", 7);
            ev(0x0e, b, 4 + 8);
        }
        memset(b, 0, sizeof b);
        if (op == 0x0405 || op == 0x0409)
            b[1] = 11, memcpy(b + 3, p + 4, 6), b[9] = 1, ev(3, b, 11);
        if (op == 0x0411)
            b[1] = 11, ev(6, b, 3);
        if (op == 0x0413)
            b[1] = 11, b[3] = 1, ev(8, b, 4);
        if (op == 0x0406)
            b[1] = 11, b[3] = 0x16, ev(5, b, 4);
        return;
    }
    b[0] = 1, b[1] = 11, b[3] = 1;
    ev(0x13, b, 5);
    if (n < 9 || (le16(p + 1) >> 12 & 3) == 1)
        return;
    int cid = (int)le16(p + 7);
    const uint8_t *d = p + 9;
    int k = (int)n - 9;
    if (cid == 1 && k >= 4) {                   /* channels: 0x70 + ours, for theirs */
        uint8_t r[64] = { 0 };
        r[1] = d[1];
        if (d[0] == 2)
            r[0] = 3, r[2] = 8, r[4] = (uint8_t)(d[6] + 0x30), memcpy(r + 6, d + 6, 2), to_us(11, 1, r, 12);
        if (d[0] == 4) {
            int ours = d[4] - 0x30;
            r[0] = 5, r[2] = 6, r[4] = (uint8_t)ours, to_us(11, 1, r, 10);
            r[0] = 4, r[1] = 77, r[2] = 8, r[6] = 0, r[8] = 1, r[9] = 2, r[10] = 0xf2, r[11] = 3, to_us(11, 1, r, 12);
        }
    } else if (cid > 0x70 - 1 && k >= 2 && !(d[0] & 3) && d[0] != 0x80) {
        uint8_t r[32] = { (uint8_t)(d[0] | 2), d[1], 0 };
        int m = 2;
        if (d[1] == 1)
            r[2] = 1 << 2, r[3] = 8, m = 4;
        if (d[1] == 2)
            memcpy(r + 2, "\1\0\7\6\0\0\xff\xff\2\65", 10), m = 12;
        to_us(11, cid - 0x30, r, m);
    }
}

int main(void)
{
    bt_platform = (struct bt_platform){ f_send, f_receive, f_now, f_sleep, f_speed, f_mix, NULL, NULL };
    long packets = 0, played = 0, starts = 0;
    for (int run = 0; run < 160; run++) {
        seed = 1 + (uint32_t)run * 7919;
        memset(&bt, 0, sizeof bt), memset(links, 0, sizeof links), memset(chans, 0, sizeof chans), memset(&a2, 0, sizeof a2);
        qn = qat = 0, name_for = -1, slip = 0;
        if (!bt_start(EAR, "x", 115200))
            return printf("it does not start\n"), 1;
        starts++;
        slip = run % 4 ? (int)rnd(60) : 0;
        bt_connect(EAR);
        for (int step = 0; step < 1500; step++) {
            clock_us += rnd(8000);
            bt_poll();
            states[bt.state]++;
            if (step < 60 || !(run % 4) || rnd(4))
                continue;
            uint8_t b[1100];
            int n = 0;
            switch (rnd(8)) {
            case 0:                             /* an event of any kind */
                n = (int)rnd(256);
                for (int i = 0; i < n; i++) b[i] = (uint8_t)(rnd(3) ? rnd(12) : rnd(256));
                if (rnd(2) && n > 8) memcpy(b + rnd(3), EAR, 6);
                ev((int)rnd(0x40), b, n);
                break;
            case 1:                             /* no packet at all */
                n = 1 + (int)rnd(40);
                for (int i = 0; i < n; i++) b[i] = (uint8_t)rnd(256);
                put(b, (size_t)n);
                break;
            case 2:                             /* about channels */
                n = 4 + (int)rnd(20);
                for (int i = 0; i < n; i++) b[i] = (uint8_t)(rnd(2) ? rnd(4) : rnd(3) ? 0x40 + rnd(14) : rnd(256));
                b[0] = (uint8_t)(1 + rnd(12)), b[2] = (uint8_t)(rnd(4) ? n - 4 : (int)rnd(256)), b[3] = 0;
                if (b[0] == 2 && n >= 8) b[4] = (uint8_t)"\1\x17\x19\7"[rnd(4)], b[5] = 0;
                to_us(11, 1, b, n);
                break;
            case 3: case 4: case 5:             /* on a channel */
                n = (int)rnd(rnd(5) ? 24 : 900);
                for (int i = 0; i < n; i++) b[i] = (uint8_t)(rnd(2) ? rnd(16) : rnd(256));
                if (n > 1 && rnd(2)) b[0] = (uint8_t)(rnd(16) << 4 | (rnd(3) ? 0 : 2)), b[1] = (uint8_t)(1 + rnd(14));
                to_us(11, 0x40 + (int)rnd(CHANS), b, n);
                break;
            case 6:                             /* a packet that says it is another length */
                n = (int)rnd(60);
                for (int i = 0; i < n; i++) b[i] = (uint8_t)rnd(256);
                { uint8_t h[9] = { 2, 11, (uint8_t)(rnd(4) << 4), (uint8_t)(n + 4), 0, (uint8_t)rnd(80), (uint8_t)rnd(5), (uint8_t)rnd(80), 0 }; put(h, 9); put(b, (size_t)n); }
                break;
            case 7:                             /* the person changes their mind */
                switch (rnd(12)) {
                case 0: bt_disconnect(); break;
                case 1: bt_forget(EAR); break;
                case 2: bt_search(rnd(2)); break;
                default: bt_connect(EAR);
                }
            }
            packets++;
        }
        played += bt.sent > 0;
        if (!(run % 4) && bt.state != BT_PLAYING)
            return printf("run %d: undisturbed, it does not play (state %d, %s)\n", run, bt.state, bt.failure), 1;
    }
    printf("test_bt_fuzz: %ld strange packets, it played in %ld of %ld runs; states", packets, played, starts);
    for (int i = 0; i < 7; i++) printf(" %ld", states[i]);
    printf("\nok\n");
    return 0;
}
