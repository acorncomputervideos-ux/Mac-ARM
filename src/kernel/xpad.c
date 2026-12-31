/*
 * Xbox controllers by USB cable, and the many that speak like one. They
 * are not HID: a "vendor's own" interface with a protocol of its own.
 * Original code; what the bytes mean was read in Linux's xpad.c.
 *
 *   class ff, 5d/01   Xbox 360 and "XInput": 20-byte reports, no greeting
 *   class ff, 47/d0   Xbox One and Series: says nothing until it is switched on
 *
 * Runs on the USB thread. Wireless receivers (5d/81) are not handled.
 */
#include "usb.h"
#include "drivers/xhci.h"
#include "gamepad.h"
#include "heap.h"
#include "kprintf.h"

#define MAX_XPAD 4
static struct xpad {
    struct usb_device *dev;
    struct usb_pipe in, out;
    int pad;
    bool one, greet, ack;
    uint8_t serial, ack_serial, strong, weak;   /* the last two: what its motors were told */
    struct pad_state s;
} *xpads[MAX_XPAD];

static int16_t le(const uint8_t *b) { return (int16_t)(b[0] | b[1] << 8); }
static int16_t across(const uint8_t *b) { return (int16_t)MAX(le(b), -32767); }
static int16_t upward(const uint8_t *b) { return (int16_t)-MAX(le(b), -32767); }      /* theirs goes up; ours down */
static void put(struct pad_state *s, int b, bool on) { s->buttons = (s->buttons & ~(1u << b)) | (uint32_t)on << b; }

bool xpad_decode(bool one, const uint8_t *r, int n, struct pad_state *s)
{
    static const uint8_t low[8] = { PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_START, PB_BACK, PB_L3, PB_R3 },        /* 360: byte 2 */
        high[8] = { PB_L1, PB_R1, PB_GUIDE, 0xff, PB_A, PB_B, PB_X, PB_Y },                                       /* and byte 3 */
        first[8] = { 0xff, 0xff, PB_START, PB_BACK, PB_A, PB_B, PB_X, PB_Y },                                    /* One: byte 4 */
        second[8] = { PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_L1, PB_R1, PB_L3, PB_R3 };                           /* and byte 5 */
    if (one && n >= 5 && r[0] == 0x07) {        /* the guide button comes by itself */
        put(s, PB_GUIDE, r[4] & 3);
        return true;
    }
    if (one ? n < 18 || r[0] != 0x20 : n < 14 || r[0] != 0)
        return false;
    const uint8_t *a = one ? first : low, *b = one ? second : high, *at = r + (one ? 4 : 2), *stick = r + (one ? 10 : 6);
    for (int i = 0; i < 8; i++) {
        if (a[i] != 0xff)
            put(s, a[i], at[0] >> i & 1);
        if (b[i] != 0xff)
            put(s, b[i], at[1] >> i & 1);
    }
    s->l2 = one ? (uint8_t)MIN((uint16_t)le(r + 6) >> 2, 255) : r[4];
    s->r2 = one ? (uint8_t)MIN((uint16_t)le(r + 8) >> 2, 255) : r[5];
    put(s, PB_L2, s->l2 > 100);
    put(s, PB_R2, s->r2 > 100);
    s->lx = across(stick);
    s->ly = upward(stick + 2);
    s->rx = across(stick + 4);
    s->ry = upward(stick + 6);
    return true;
}

static void complete(struct usb_pipe *p, int code, int actual)
{
    struct xpad *x = p->ctx;
    if (code != USB_CC_SUCCESS && code != USB_CC_SHORT) {
        kprintf("xpad: %s: transfer error %d, stopping\n", x->dev->name, code);
        return;
    }
    if (x->one && actual >= 4 && p->buf[0] == 0x07 && p->buf[1] == 0x30)        /* it wants to be told that we heard */
        x->ack = true, x->ack_serial = p->buf[2];
    if (x->one && actual >= 1 && p->buf[0] == 0x02)     /* it announces itself: once plugged in, or woken */
        x->greet = true;
    if (xpad_decode(x->one, p->buf, actual, &x->s))
        gamepad_input(x->pad, &x->s);
    xhci_submit(x->dev->hc, p);
}

static void sent(struct usb_pipe *p, int code, int actual) { (void)p, (void)code, (void)actual; }
static void tell(struct xpad *x, const uint8_t *b, int n, int serial)
{
    if (!x->out.buf)
        return;
    memcpy(x->out.buf, b, (size_t)n);
    if (x->one)
        x->out.buf[2] = serial < 0 ? x->serial++ : (uint8_t)serial;
    int r = xhci_bulk(x->dev->hc, &x->out, n, 100);
    if (r < 0)
        kprintf("xpad: %s: it would not hear %02x (%d)\n", x->dev->name, b[0], r);
}
static void greet(struct xpad *x)
{
    static const uint8_t on[] = { 5, 0x20, 0, 1, 0 }, s_on[] = { 5, 0x20, 0, 0x0f, 6 }, led[] = { 0x0a, 0x20, 0, 3, 0, 1, 0x14 }, agreed[] = { 6, 0x20, 0, 2, 1, 0 };
    const struct usb_device_desc *d = &x->dev->desc;
    tell(x, on, sizeof on, -1);
    if (d->idVendor == 0x045e && (d->idProduct == 0x02ea || d->idProduct == 0x0b00))
        tell(x, s_on, sizeof s_on, -1);
    tell(x, led, sizeof led, -1);
    tell(x, agreed, sizeof agreed, -1);
}

/* What it takes to make it shake: 8 bytes for a 360, 13 for a One, whose motors go from 0 to 127. */
int xpad_shake(bool one, uint8_t strong, uint8_t weak, uint8_t b[13])
{
    memset(b, 0, 13);
    if (one) {
        b[0] = 0x09, b[3] = 9, b[5] = 0x0f, b[8] = strong / 2, b[9] = weak / 2, b[10] = 0xff, b[12] = 0xff;
        return 13;
    }
    b[1] = 8, b[3] = strong, b[4] = weak;
    return 8;
}

int xpad_probe(struct usb_device *d, struct usb_interface *f)
{
    bool one = f->subclass == 0x47 && f->protocol == 0xd0 && f->number == 0;
    if (!one && !(f->subclass == 0x5d && f->protocol == 1))
        return E_NODEV;
    struct usb_endpoint *in = NULL, *out = NULL;
    for (int i = 0; i < f->nep; i++)
        if ((f->ep[i].attr & 3) == USB_EP_INTR)
            *(f->ep[i].addr & 0x80 ? &in : &out) = &f->ep[i];
    int slot = 0;
    while (slot < MAX_XPAD && xpads[slot])
        slot++;
    if (!in || (one && !out))
        return E_NODEV;
    struct xpad *x = slot < MAX_XPAD ? kzalloc(sizeof *x) : NULL;
    if (!x)
        return slot < MAX_XPAD ? E_NOMEM : E_NOSPC;
    x->dev = d;
    x->one = one;
    x->in.dev = x->out.dev = d;
    x->in.complete = complete;
    x->out.complete = sent;
    x->in.ctx = x->out.ctx = x;
    int r = x->pad = gamepad_add(d->product, d->desc.idVendor, d->desc.idProduct, true, false);
    if (r >= 0 && out && xhci_open_pipe(d->hc, &x->out, out) < 0 && one)
        r = E_IO;                               /* a 360 only loses its motors */
    if (r >= 0)
        r = xhci_open_pipe(d->hc, &x->in, in);
    if (r >= 0)
        r = xhci_submit(d->hc, &x->in);
    if (r < 0) {
        gamepad_remove(x->pad);
        kfree(x);
        return r;
    }
    xpads[slot] = x;
    if (one)
        greet(x);
    else {                                      /* some keep still until this is asked; most refuse it, and no harm done */
        uint8_t b[20];
        usb_control(d, USB_DIR_IN | 0x40 /* vendor's */ | USB_RCPT_IF, 1, 0x100, 0, b, sizeof b);
    }
    kprintf("xpad: %s: Xbox %s controller ready\n", d->name, one ? "One" : "360");
    return 0;
}

void xpad_poll(void)
{
    for (int i = 0; i < MAX_XPAD; i++) {
        struct xpad *x = xpads[i];
        if (!x || x->dev->gone)
            continue;
        if (x->ack) {
            static const uint8_t heard[13] = { 1, 0x20, 0, 9, 0, 7, 0x20, 2 };
            x->ack = false;
            tell(x, heard, sizeof heard, x->ack_serial);
        }
        if (x->greet) {
            x->greet = false;
            greet(x);
        }
        uint8_t strong, weak, b[13];
        gamepad_motors(x->pad, &strong, &weak);
        if (strong != x->strong || weak != x->weak) {
            x->strong = strong, x->weak = weak;
            tell(x, b, xpad_shake(x->one, strong, weak, b), -1);
        }
    }
}

void xpad_disconnect(struct usb_device *d)
{
    for (int i = 0; i < MAX_XPAD; i++)
        if (xpads[i] && xpads[i]->dev == d) {
            gamepad_remove(xpads[i]->pad);
            kfree(xpads[i]);
            xpads[i] = NULL;
        }
}
