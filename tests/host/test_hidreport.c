/* HID report descriptors (src/kernel/hidreport.c): an ordinary wheel
 * mouse, a receiver's 12-bit mouse with report ids, a keyboard's power and
 * volume keys as bits and as arrays, and nonsense. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hidreport.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

/* 3 buttons, 5 bits of padding, X, Y and wheel, 8 bits each (no report id) */
static const uint8_t plain[] = {
    5, 1, 9, 2, 0xa1, 1, 9, 1, 0xa1, 0, 5, 9, 0x19, 1, 0x29, 3, 0x15, 0, 0x25, 1, 0x95, 3, 0x75, 1, 0x81, 2, 0x95, 1, 0x75, 5,
    0x81, 1, 5, 1, 9, 0x30, 9, 0x31, 9, 0x38, 0x15, 0x81, 0x25, 0x7f, 0x75, 8, 0x95, 3, 0x81, 6, 0xc0, 0xc0,
};
/* id 2: 16 buttons, X and Y in 12 bits, wheel; id 3: consumer array of 16 bits; id 4: system control array of 2 bits */
static const uint8_t receiver[] = {
    5, 1, 9, 2, 0xa1, 1, 0x85, 2, 9, 1, 0xa1, 0, 5, 9, 0x19, 1, 0x29, 16, 0x15, 0, 0x25, 1, 0x95, 16, 0x75, 1, 0x81, 2,
    5, 1, 0x16, 1, 0xf8, 0x26, 0xff, 7, 0x75, 12, 0x95, 2, 9, 0x30, 9, 0x31, 0x81, 6, 0x15, 0x81, 0x25, 0x7f, 0x75, 8, 0x95, 1,
    9, 0x38, 0x81, 6, 5, 12, 0x0a, 0x38, 2, 0x95, 1, 0x81, 6, 0xc0, 0xc0,
    5, 12, 9, 1, 0xa1, 1, 0x85, 3, 0x75, 16, 0x95, 2, 0x15, 1, 0x26, 0x8c, 2, 0x19, 1, 0x2a, 0x8c, 2, 0x81, 0, 0xc0,
    5, 1, 9, 0x80, 0xa1, 1, 0x85, 4, 0x75, 2, 0x95, 1, 0x15, 1, 0x25, 3, 9, 0x82, 9, 0x81, 9, 0x83, 0x81, 0x60, 0x75, 6, 0x81, 3, 0xc0,
};
/* the keys as single bits */
static const uint8_t keys[] = {
    5, 1, 9, 0x80, 0xa1, 1, 0x85, 1, 0x19, 0x81, 0x29, 0x83, 0x15, 0, 0x25, 1, 0x75, 1, 0x95, 3, 0x81, 2, 0x95, 5, 0x81, 1, 0xc0,
    5, 12, 9, 1, 0xa1, 1, 0x85, 2, 0x15, 0, 0x25, 1, 9, 0xe9, 9, 0xea, 9, 0xe2, 9, 0xcd, 0x75, 1, 0x95, 4, 0x81, 2, 0x95, 4, 0x81, 1, 0xc0,
};
static struct hid_seen see(const struct hid_layout *l, const uint8_t *r, int n) { struct hid_seen s; hid_layout_apply(l, r, n, &s); return s; }
#define SEE(l, ...) see(l, (const uint8_t[]){ __VA_ARGS__ }, (int)sizeof((const uint8_t[]){ __VA_ARGS__ }))

int main(void)
{
    static struct hid_layout l;
    hid_layout_read(&l, plain, sizeof plain);
    CHECK(l.mouse && !l.ids && !l.keys && l.n == 6, "plain: %d fields", l.n);
    struct hid_seen s = SEE(&l, 5, 0xfe, 7, 0xff);
    CHECK(s.buttons == 5 && s.dx == -2 && s.dy == 7 && s.wheel == -1, "plain: %d %d %d %d", s.buttons, s.dx, s.dy, s.wheel);
    s = SEE(&l, 1, 2, 3);
    CHECK(s.buttons == 1 && s.dy == 3 && !s.wheel, "a short report");

    hid_layout_read(&l, receiver, sizeof receiver);
    CHECK(l.mouse && l.ids && l.keys, "receiver");
    s = SEE(&l, 2, 2, 0, 0xff, 0x2f, 0x00, 1, 0);      /* x = -1 (0xfff), y = 2 */
    CHECK(s.has_buttons && s.buttons == 2 && s.dx == -1 && s.dy == 2 && s.wheel == 1 && !s.has_keys, "receiver: %d %d %d %d", s.buttons, s.dx, s.dy, s.wheel);
    s = SEE(&l, 3, 0xe9, 0, 0, 0);
    CHECK(!s.has_buttons && s.has_keys && s.keys == 1 << HK_LOUDER, "louder: %x", s.keys);
    s = SEE(&l, 3, 0xe2, 0, 0xea, 0);
    CHECK(s.keys == (1 << HK_MUTE | 1 << HK_SOFTER), "two at once: %x", s.keys);
    s = SEE(&l, 3, 0, 0, 0, 0);
    CHECK(s.has_keys && !s.keys, "let go");
    s = SEE(&l, 4, 2);
    CHECK(s.keys == 1 << HK_POWER, "power, listed out of order: %x", s.keys);
    s = SEE(&l, 4, 1);
    CHECK(s.keys == 1 << HK_SLEEP, "sleep: %x", s.keys);
    s = SEE(&l, 4, 0);
    CHECK(s.has_keys && !s.keys, "let go: %x", s.keys);
    s = SEE(&l, 9, 1, 2, 3);
    CHECK(!s.has_keys && !s.has_buttons && !s.dx, "an unknown report");

    hid_layout_read(&l, keys, sizeof keys);
    CHECK(!l.mouse && l.keys, "keys");
    CHECK(SEE(&l, 1, 1).keys == 1 << HK_POWER && SEE(&l, 1, 2).keys == 1 << HK_SLEEP, "bits");
    CHECK(SEE(&l, 2, 5).keys == (1 << HK_LOUDER | 1 << HK_MUTE), "bits, consumer");

    srand(5);
    for (int i = 0; i < 200000; i++) {                  /* damaged and random ones: no harm (built with the sanitizers) */
        uint8_t d[160], r[64];
        int n = rand() % 160, m = rand() % 64;
        const uint8_t *from = i % 3 == 0 ? receiver : i % 3 == 1 ? keys : plain;
        int have = i % 3 == 0 ? (int)sizeof receiver : i % 3 == 1 ? (int)sizeof keys : (int)sizeof plain;
        for (int k = 0; k < n; k++)
            d[k] = i % 5 && k < have && rand() % 12 ? from[k] : (uint8_t)rand();
        for (int k = 0; k < m; k++)
            r[k] = (uint8_t)rand();
        uint8_t *dd = malloc((size_t)n + 1), *rr = malloc((size_t)m + 1);
        memcpy(dd, d, (size_t)n), memcpy(rr, r, (size_t)m);
        hid_layout_read(&l, n ? dd : dd, n);
        see(&l, rr, m);
        free(dd), free(rr);
    }
    puts(bad ? "hidreport: FAILED" : "hidreport: all checks passed");
    return bad != 0;
}
