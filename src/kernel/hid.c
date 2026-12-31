/*
 * USB HID keyboards and mice, turned into kernel events: EV_KEY_DOWN with
 * Mac-style character codes, EV_MOUSE_DOWN/UP, EV_MOUSE_MOVED, EV_WHEEL and
 * EV_SPECIAL (the power, sleep and volume keys).
 *
 * Keyboards speak the boot protocol (HID 1.11, appendix B). Mice are asked
 * for their own reports, which have the wheel in them (hidreport.c), and
 * speak the boot protocol if those can't be made out. The interface beside
 * a keyboard's that has its power and volume keys is read the same way.
 *
 * The character in each key event is the U.S. one; the Toolbox turns the
 * key (its HID usage) into the character of the chosen layout, through a
 * 'KCHR' resource (toolbox/kchr.c). Caps Lock travels as KEY_CAPS.
 */
#include "usb.h"
#include "drivers/xhci.h"
#include "events.h"
#include "heap.h"
#include "gamepad.h"
#include "hidreport.h"
#include "kprintf.h"
#include "timer.h"

#define HID_SET_REPORT   0x09
#define HID_SET_IDLE     0x0A
#define HID_SET_PROTOCOL 0x0B

#define REPEAT_DELAY_US 500000
#define REPEAT_RATE_US  40000
#define MAX_HID 8

struct hid {
    struct usb_device *dev;
    struct usb_pipe pipe;
    int iface;
    uint8_t ep;                                 /* its endpoint's address */
    int fails;                                  /* errors since the last report that came */
    uint64_t again_at;                          /* when to listen again after one, or 0 */
    bool keyboard, mouse;
    struct hid_layout *own;                     /* its reports are its own, not the boot protocol's */
    uint8_t held;                               /* HK_ bits: special keys down */
    uint8_t prev[8];
    /* keyboard */
    bool caps;
    bool led_pending;
    uint8_t repeat_key;
    uint32_t repeat_msg;
    uint64_t repeat_at;
    /* mouse */
    uint8_t buttons;
    /* game controller */
    int pad;                                    /* its number, or below 0 */
    struct pad_raw raw;
    struct usb_pipe out;                        /* one of Sony's: where its motors are told */
    enum { SHAKES_NOT, SHAKES_4, SHAKES_5, SHAKES_5_NEW } shakes;
    uint8_t strong, weak;
};

static struct hid *hids[MAX_HID];
static int nkbd, nmouse;

int hid_keyboards(void) { return nkbd; }
int hid_mice(void) { return nmouse; }

/* ---- keyboard --------------------------------------------------------------- */
/* HID usages 0x04..0x38 -> US characters, unshifted and shifted. */
static const char plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\x1b\b\t -=[]\\#;'`,./";
static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\x1b\b\t _+{}|~:\"~<>?";

static int usage_char(uint8_t u, uint8_t mods, bool caps)
{
    bool shift = mods & MOD_SHIFT;
    if (u >= 0x04 && u <= 0x38) {
        int i = u - 0x04;
        bool letter = u <= 0x1d;
        int c = (unsigned char)((shift ^ (letter && caps)) ? shifted[i] : plain[i]);
        if ((mods & MOD_CTRL) && letter)
            c &= 0x1f;
        return c;
    }
    switch (u) {
    case 0x4a: return KEY_HOME;
    case 0x4b: return KEY_PAGEUP;
    case 0x4c: return KEY_DELETE;
    case 0x4d: return KEY_END;
    case 0x4e: return KEY_PAGEDN;
    case 0x4f: return KEY_RIGHT;
    case 0x50: return KEY_LEFT;
    case 0x51: return KEY_DOWN;
    case 0x52: return KEY_UP;
    case 0x58: return KEY_RETURN;              /* keypad Enter */
    case 0x64: return shift ? '|' : '\\';      /* the ISO key left of Z */
    default:   return -1;
    }
}

int hid_char(uint8_t usage, uint8_t mods) { return usage_char(usage, mods, false); }

static bool in_report(const uint8_t *r, uint8_t u)
{
    for (int i = 2; i < 8; i++)
        if (r[i] == u)
            return true;
    return false;
}

static void keyboard_report(struct hid *h, const uint8_t *r, int n)
{
    if (n < 3)
        return;
    uint8_t rep[8] = { 0 };
    for (int i = 0; i < n && i < 8; i++)
        rep[i] = r[i];
    if (rep[2] == 0x01)                         /* phantom state: too many keys */
        return;
    uint8_t mods = rep[0];
    gamepad_typed();
    for (int i = 2; i < 8; i++) {
        uint8_t u = rep[i];
        if (u < 4 || in_report(h->prev, u))
            continue;
        if (u == 0x66) {                        /* Power */
            event_post(EV_SPECIAL, HK_POWER);
            continue;
        }
        if (u >= 0x7f && u <= 0x81) {           /* Mute, Volume Up, Volume Down */
            event_post(EV_SPECIAL, u == 0x7f ? HK_MUTE : u == 0x80 ? HK_LOUDER : HK_SOFTER);
            continue;
        }
        if (u == 0x39) {                        /* Caps Lock */
            h->caps = !h->caps;
            h->led_pending = true;
            continue;
        }
        int c = usage_char(u, mods, h->caps);
        if (c < 0)
            continue;
        uint32_t msg = (uint32_t)c | (uint32_t)u << 8 | (uint32_t)mods << 16 | (h->caps ? KEY_CAPS : 0);
        event_post(EV_KEY_DOWN, msg);
        h->repeat_key = u;
        h->repeat_msg = msg;
        h->repeat_at = timer_us() + REPEAT_DELAY_US;
    }
    for (int i = 2; i < 8; i++) {               /* releases */
        uint8_t u = h->prev[i];
        if (u >= 4 && u != 0x39 && !in_report(rep, u)) {
            int c = usage_char(u, mods, h->caps);
            if (c >= 0)
                event_post(EV_KEY_UP, (uint32_t)c | (uint32_t)u << 8 | (uint32_t)mods << 16 |
                                      (h->caps ? KEY_CAPS : 0));
        }
    }
    if (mods != h->prev[0])
        event_post(EV_MODIFIERS, mods);
    if (h->repeat_key && !in_report(rep, h->repeat_key))
        h->repeat_key = 0;
    for (int i = 0; i < 8; i++)
        h->prev[i] = rep[i];
}

/* The pointer itself moves here and now, whatever the programs are doing
 * (eventsrc.c); the event tells them. */
static int gone_x, gone_y;                      /* read, and not shown yet */
static void moved(int dx, int dy)
{
    gone_x += dx;
    gone_y += dy;
}

/* How evenly the reports come while the mouse moves, for log.txt: a
 * wireless one with a bad signal has long waits that are not ours. */
static struct { uint64_t last, polled; int n, late, told; uint32_t longest, ours, sum; } pace;
static void pace_note(uint64_t now)
{
    uint64_t gap = now - pace.last;
    pace.last = now;
    if (gap > 150000 || pace.told >= 4)         /* it was at rest */
        return;
    pace.n++;
    pace.sum += (uint32_t)gap;
    pace.late += gap > 30000;
    pace.longest = MAX(pace.longest, (uint32_t)gap);
    if (pace.n < 2000)
        return;
    kprintf("mouse: moving, it is heard from every %u.%u ms; %d of %d waits were over 30 ms, the longest %u ms. "
            "Ninefold was away for %u ms at most\n", pace.sum / 2000 / 1000, pace.sum / 2000 / 100 % 10, pace.late, pace.n,
            pace.longest / 1000, pace.ours / 1000);
    pace.n = pace.late = 0;
    pace.sum = pace.longest = pace.ours = 0;
    pace.told++;
}

/* All that was read at one time is one move. By itself each report would
 * seem to have come a moment after the one before, from a very quick hand. */
void hid_flush(void)
{
    int dx = gone_x, dy = gone_y;
    if (!dx && !dy)
        return;
    gone_x = gone_y = 0;
    pace_note(timer_us());
    pointer_moved(&dx, &dy);
    if (!event_post_move(dx, dy))
        pointer_unmoved();
}

/* ---- mouse ------------------------------------------------------------------- */
static void buttons_are(struct hid *h, uint8_t b)
{
    if (b != h->buttons)
        hid_flush();                            /* a click lands where the user sees it */
    for (int i = 0; i < 3; i++) {
        uint8_t m = (uint8_t)(1u << i);
        if ((b & m) != (h->buttons & m))
            event_post((b & m) ? EV_MOUSE_DOWN : EV_MOUSE_UP, (uint32_t)i + 1);
    }
    h->buttons = b;
}

static void mouse_report(struct hid *h, const uint8_t *r, int n)
{
    if (n < 3)
        return;
    moved((int8_t)r[1], (int8_t)r[2]);
    buttons_are(h, r[0] & 7);
}

/* A report in the device's own form. */
static void own_report(struct hid *h, const uint8_t *r, int n)
{
    if (h->pad >= 0) {
        if (hid_pad_apply(h->own, r, n, &h->raw))
            gamepad_input_raw(h->pad, &h->raw);
        return;
    }
    struct hid_seen s;
    hid_layout_apply(h->own, r, n, &s);
    moved(s.dx, s.dy);
    if (s.has_buttons)
        buttons_are(h, s.buttons);
    if (s.wheel)
        event_post(EV_WHEEL, (uint32_t)s.wheel);
    if (s.has_keys) {
        for (int k = HK_POWER; k <= HK_MUTE; k++)
            if ((s.keys & ~h->held) >> k & 1)
                event_post(EV_SPECIAL, (uint32_t)k);
        h->held = s.keys;
    }
}

/* ---- transfers -------------------------------------------------------------------- */
static void complete(struct usb_pipe *p, int code, int actual)
{
    struct hid *h = p->ctx;
    if (code != USB_CC_SUCCESS && code != USB_CC_SHORT) {
        if (!h->fails)
            kprintf("hid: %s: transfer error %d\n", h->dev->name, code);
        h->again_at = timer_us() + (uint64_t)MIN(h->fails * 50, 500) * 1000;     /* the first time, at once */
        h->fails++;
        return;                                 /* hid_poll listens again */
    }
    h->fails = 0;
    if (h->own)
        own_report(h, p->buf, actual);
    else if (h->keyboard)
        keyboard_report(h, p->buf, actual);
    else
        mouse_report(h, p->buf, actual);
}

/* What the device's own reports hold, if it is anything of use. */
static struct hid_layout *own_layout(struct usb_device *d, struct usb_interface *f)
{
    int len = f->report_len ? MIN((int)f->report_len, 1024) : 0;
    if (!len)
        return NULL;
    uint8_t *b = kzalloc((size_t)len);
    struct hid_layout *l = kzalloc(sizeof *l);
    int r = b && l ? usb_control(d, USB_DIR_IN | USB_TYPE_STD | USB_RCPT_IF, USB_REQ_GET_DESCRIPTOR,
                                 USB_DT_REPORT << 8, f->number, b, (uint16_t)len) : E_NOMEM;
    if (r > 0)
        hid_layout_read(l, b, r);
    kfree(b);
    if (r <= 0 || !(l->mouse || l->keys || l->pad)) {
        kfree(l);
        return NULL;
    }
    return l;
}

/* ---- the motors of two of Sony's (what the bytes mean was read in Linux's hid-playstation.c) ---- */
static void out_done(struct usb_pipe *p, int code, int actual) { (void)p, (void)code, (void)actual; }
static void shakes(struct hid *h, struct usb_interface *f)
{
    const struct usb_device_desc *d = &h->dev->desc;
    bool four = d->idProduct == 0x05c4 || d->idProduct == 0x09cc || d->idProduct == 0x0ba0, five = d->idProduct == 0x0ce6, edge = d->idProduct == 0x0df2;
    if (d->idVendor != 0x054c || !(four || five || edge))
        return;
    for (int i = 0; i < f->nep; i++)
        if (!(f->ep[i].addr & 0x80) && (f->ep[i].attr & 3) == 3) {
            h->out.dev = h->dev;
            h->out.complete = out_done;
            h->out.ctx = h;
            if (xhci_open_pipe(h->dev->hc, &h->out, &f->ep[i]) < 0)
                h->out.buf = NULL;
            break;
        }
    h->shakes = four ? SHAKES_4 : edge ? SHAKES_5_NEW : SHAKES_5;
    if (five) {                                 /* its newer firmware wants asking another way */
        uint8_t b[64] = { 0 };
        int r = usb_control(h->dev, USB_DIR_IN | USB_TYPE_CLASS | USB_RCPT_IF, 1 /* GET_REPORT */, 0x0320, f->number, b, sizeof b);
        if (r >= 46 && (b[44] | b[45] << 8) >= 0x0215)
            h->shakes = SHAKES_5_NEW;
    }
}
int hid_shake(int kind, uint8_t strong, uint8_t weak, uint8_t b[63])
{
    memset(b, 0, 63);
    if (kind == SHAKES_4) {
        b[0] = 5, b[1] = 1, b[4] = weak, b[5] = strong;
        return 32;
    }
    b[0] = 2, b[1] = kind == SHAKES_5 ? 3 : 2, b[3] = weak, b[4] = strong, b[39] = kind == SHAKES_5 ? 0 : 4;
    return 63;
}
static void shake(struct hid *h)
{
    uint8_t strong, weak, b[63];
    gamepad_motors(h->pad, &strong, &weak);
    if (!h->shakes || (strong == h->strong && weak == h->weak))
        return;
    h->strong = strong, h->weak = weak;
    int n = hid_shake(h->shakes, strong, weak, b);
    if (h->out.buf) {
        memcpy(h->out.buf, b, (size_t)n);
        xhci_bulk(h->dev->hc, &h->out, n, 100);
    } else {
        usb_control(h->dev, USB_TYPE_CLASS | USB_RCPT_IF, HID_SET_REPORT, (uint16_t)(0x0200 | b[0]), h->iface, b, (uint16_t)n);
    }
}

int hid_probe(struct usb_device *d, struct usb_interface *f)
{
    bool boot = f->subclass == 1 && (f->protocol == 1 || f->protocol == 2);
    struct hid_layout *own = boot && f->protocol == 1 ? NULL : own_layout(d, f);
    if (own && boot && !own->mouse) {
        kfree(own);
        own = NULL;
    }
    if (!boot && !own)
        return E_NODEV;
    struct usb_endpoint *in = NULL;
    for (int i = 0; i < f->nep; i++)
        if ((f->ep[i].addr & 0x80) && (f->ep[i].attr & 3) == 3)
            in = &f->ep[i];
    if (!in) {
        kfree(own);
        return E_NODEV;
    }
    int slot = -1;
    for (int i = 0; i < MAX_HID; i++)
        if (!hids[i]) {
            slot = i;
            break;
        }
    if (slot < 0) {
        kfree(own);
        return E_NOSPC;
    }
    struct hid *h = kzalloc(sizeof *h);
    if (!h) {
        kfree(own);
        return E_NOMEM;
    }
    h->dev = d;
    h->iface = f->number;
    h->ep = in->addr;
    h->pad = -1;
    h->own = own;
    h->keyboard = boot && f->protocol == 1;
    h->mouse = own ? own->mouse : !h->keyboard;

    uint8_t rt = USB_TYPE_CLASS | USB_RCPT_IF;
    int r = !boot ? 0 : usb_control(d, rt, HID_SET_PROTOCOL, own ? 1 : 0, f->number, NULL, 0);   /* 0 = boot, 1 = its own */
    if (r < 0)
        kprintf("hid: %s: SET_PROTOCOL failed (%d), trying anyway\n", d->name, r);
    /* Idle rate 0: report only on change (a STALL here is allowed). */
    usb_control(d, rt, HID_SET_IDLE, 0, f->number, NULL, 0);

    h->pipe.dev = d;
    h->pipe.complete = complete;
    h->pipe.ctx = h;
    if (own && own->pad && (h->pad = gamepad_add(d->product, d->desc.idVendor, d->desc.idProduct, false, own->joystick)) < 0) {
        r = h->pad;                             /* there are four already */
        kfree(own);
        kfree(h);
        return r;
    }
    if ((r = xhci_open_pipe(d->hc, &h->pipe, in)) || (r = xhci_listen(d->hc, &h->pipe))) {
        gamepad_remove(h->pad);
        kfree(own);
        kfree(h);
        return r;
    }
    if (h->keyboard) {
        h->led_pending = true;                  /* all LEDs off */
        nkbd++;
    } else if (h->mouse) {
        nmouse++;
    }
    if (h->pad >= 0)
        shakes(h, f);
    hids[slot] = h;
    kprintf("hid: %s: %s ready (endpoint 0x%02x, every %d ms)\n", d->name,
            h->keyboard ? "keyboard" : h->mouse ? "mouse" : h->pad >= 0 ? "game controller" : "special keys", in->addr, in->interval);
    if (h->mouse && own)
        for (int i = 0; i < own->n; i++)
            if (own->f[i].what == HF_WHEEL) {
                kprintf("hid: %s: it has a wheel\n", d->name);
                break;
            }
    return 0;
}

void hid_disconnect(struct usb_device *d)
{
    for (int i = 0; i < MAX_HID; i++)
        if (hids[i] && hids[i]->dev == d) {
            if (hids[i]->keyboard)
                nkbd--;
            else if (hids[i]->mouse)
                nmouse--;
            gamepad_remove(hids[i]->pad);
            kfree(hids[i]->own);
            kfree(hids[i]);
            hids[i] = NULL;
        }
}

void hid_poll(void)
{
    uint64_t now = timer_us();
    if (pace.polled && now - pace.last < 150000)
        pace.ours = MAX(pace.ours, (uint32_t)(now - pace.polled));
    pace.polled = now;
    gamepad_tick(now);
    for (int i = 0; i < MAX_HID; i++) {
        struct hid *h = hids[i];
        if (h && h->again_at && now >= h->again_at) {
            h->again_at = 0;
            usb_control(h->dev, USB_TYPE_STD | 0x02, USB_REQ_CLEAR_FEATURE, 0, h->ep, NULL, 0);     /* ENDPOINT_HALT */
            xhci_listen_again(h->dev->hc, &h->pipe);
        }
        if (h && h->pad >= 0 && !h->dev->gone)
            shake(h);
        if (!h || !h->keyboard)
            continue;
        if (h->led_pending) {
            uint8_t led = h->caps ? 2 : 0;      /* bit 1: Caps Lock */
            h->led_pending = false;
            usb_control(h->dev, USB_TYPE_CLASS | USB_RCPT_IF, HID_SET_REPORT, 0x0200,
                        (uint16_t)h->iface, &led, 1);
        }
        if (h->repeat_key && now >= h->repeat_at) {
            event_post(EV_KEY_DOWN, h->repeat_msg | KEY_REPEAT);
            h->repeat_at = now + REPEAT_RATE_US;
        }
    }
}
