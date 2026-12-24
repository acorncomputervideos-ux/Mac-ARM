/*
 * USB core: device enumeration, configuration, the hub class driver and
 * hot-plug, on top of the xHCI driver. From the USB 2.0 specification,
 * chapter 9 (device framework) and chapter 11 (hubs).
 */
#include "usb.h"
#include "drivers/xhci.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"
#include "mutex.h"

#define MAX_DEVICES 32
#define RESCAN_US   250000          /* hub/root port re-check interval */

static struct xhci *hc;
static struct usb_device *roots[XHCI_MAX_SLOTS + 1];   /* by root port */
static struct usb_device *devs[MAX_DEVICES];
static int ndevs;
static uint64_t next_scan;
static mutex_t lock = MUTEX_INIT("usb");

void usb_lock(void) { mutex_lock(&lock); }
void usb_unlock(void) { mutex_unlock(&lock); }

/* Hub class requests and features (USB 2.0 11.24) */
#define HUB_PORT_CONNECTION   0
#define HUB_PORT_RESET        4
#define HUB_PORT_POWER        8
#define HUB_C_PORT_CONNECTION 16
#define HUB_C_PORT_ENABLE     17
#define HUB_C_PORT_RESET      20
#define HUB_PS_CONNECTION (1u << 0)
#define HUB_PS_ENABLE     (1u << 1)
#define HUB_PS_LOW_SPEED  (1u << 9)
#define HUB_PS_HIGH_SPEED (1u << 10)

static int enumerate(struct usb_device *parent, int port, int speed, int root_port);
static void remove_device(struct usb_device *d);

const char *usb_speed_name(int s)
{
    switch (s) {
    case USB_LOW:   return "low-speed";
    case USB_FULL:  return "full-speed";
    case USB_HIGH:  return "high-speed";
    case USB_SUPER: return "SuperSpeed";
    default:        return "unknown-speed";
    }
}

int usb_control(struct usb_device *d, uint8_t type, uint8_t req, uint16_t value,
                uint16_t index, void *data, uint16_t len)
{
    struct usb_setup s = { type, req, value, index, len };
    return xhci_control(d->hc, d, &s, data);
}

int usb_device_count(void) { return ndevs; }
struct usb_device *usb_device_get(int i) { return i >= 0 && i < ndevs ? devs[i] : NULL; }

/* ---- descriptors ----------------------------------------------------------- */
static int get_desc(struct usb_device *d, uint8_t type, uint8_t idx, uint16_t lang, void *buf, uint16_t len)
{
    return usb_control(d, USB_DIR_IN | USB_TYPE_STD | USB_RCPT_DEV, USB_REQ_GET_DESCRIPTOR,
                       (uint16_t)(type << 8 | idx), lang, buf, len);
}

static void get_string(struct usb_device *d, uint8_t idx, char *out, int max)
{
    uint8_t b[128];
    out[0] = 0;
    if (!idx)
        return;
    int n = get_desc(d, USB_DT_STRING, idx, 0x0409, b, sizeof b);
    if (n < 2)
        return;
    n = MIN(n, (int)b[0]);
    int k = 0;
    for (int i = 2; i + 1 < n && k < max - 1; i += 2) {
        uint16_t c = (uint16_t)(b[i] | b[i + 1] << 8);
        out[k++] = c >= 0x20 && c < 0x7f ? (char)c : '?';
    }
    while (k > 0 && out[k - 1] == ' ')
        k--;
    out[k] = 0;
}

static void parse_config(struct usb_device *d, const uint8_t *b, int len)
{
    struct usb_interface *cur = NULL;
    d->nif = 0;
    for (int i = 0; i + 2 <= len && b[i] >= 2; i += b[i]) {
        if (b[i + 1] == USB_DT_INTERFACE && i + 9 <= len) {
            cur = NULL;
            if (b[i + 3] != 0)              /* alternate settings: only 0 */
                continue;
            if (d->nif < USB_MAX_IFACES) {
                cur = &d->ifs[d->nif++];
                cur->number = b[i + 2];
                cur->cls = b[i + 5];
                cur->subclass = b[i + 6];
                cur->protocol = b[i + 7];
                cur->nep = 0;
                cur->report_len = 0;
            }
        } else if (b[i + 1] == USB_DT_HID && i + 9 <= len && cur && b[i + 6] == USB_DT_REPORT) {
            cur->report_len = (uint16_t)(b[i + 7] | b[i + 8] << 8);
        } else if (b[i + 1] == USB_DT_ENDPOINT && i + 7 <= len && cur && cur->nep < 4) {
            struct usb_endpoint *e = &cur->ep[cur->nep++];
            e->addr = b[i + 2];
            e->attr = b[i + 3];
            e->mps = (uint16_t)((b[i + 4] | b[i + 5] << 8) & 0x7ff);
            e->interval = b[i + 6];
        }
    }
}

/* ---- hubs --------------------------------------------------------------------- */
static int hub_req(struct usb_device *h, uint8_t req, uint16_t feature, uint16_t port)
{
    return usb_control(h, USB_TYPE_CLASS | USB_RCPT_OTHER, req, feature, port, NULL, 0);
}

static int hub_status(struct usb_device *h, int port, uint16_t *status, uint16_t *change)
{
    uint8_t b[4];
    int r = usb_control(h, USB_DIR_IN | USB_TYPE_CLASS | USB_RCPT_OTHER, USB_REQ_GET_STATUS,
                        0, (uint16_t)port, b, 4);
    if (r < 4)
        return r < 0 ? r : E_IO;
    *status = (uint16_t)(b[0] | b[1] << 8);
    *change = (uint16_t)(b[2] | b[3] << 8);
    return 0;
}

static void hub_port_check(struct usb_device *h, int port)
{
    uint16_t st, ch;
    if (hub_status(h, port, &st, &ch))
        return;
    if (ch & 1)
        hub_req(h, USB_REQ_CLEAR_FEATURE, HUB_C_PORT_CONNECTION, (uint16_t)port);
    if (ch & 2)
        hub_req(h, USB_REQ_CLEAR_FEATURE, HUB_C_PORT_ENABLE, (uint16_t)port);
    struct usb_device *c = h->child[port];
    if (c && (!(st & HUB_PS_CONNECTION) || (ch & 1))) {
        remove_device(c);
        h->child[port] = NULL;
        c = NULL;
    }
    if (c || !(st & HUB_PS_CONNECTION))
        return;

    delay_us(100000);                           /* debounce (USB 2.0 7.1.7.3) */
    hub_req(h, USB_REQ_SET_FEATURE, HUB_PORT_RESET, (uint16_t)port);
    uint64_t end = timer_us() + 500000;
    do {
        delay_us(10000);
        if (hub_status(h, port, &st, &ch))
            return;
    } while (!(ch & (1u << 4)) && timer_us() < end);
    hub_req(h, USB_REQ_CLEAR_FEATURE, HUB_C_PORT_RESET, (uint16_t)port);
    if (!(st & HUB_PS_ENABLE)) {
        kprintf("usb: %s port %d: reset failed (status 0x%04x)\n", h->name, port, st);
        return;
    }
    delay_us(10000);                            /* reset recovery */
    int speed = (st & HUB_PS_LOW_SPEED) ? USB_LOW : (st & HUB_PS_HIGH_SPEED) ? USB_HIGH : USB_FULL;
    if (h->speed == USB_SUPER)
        speed = USB_SUPER;
    enumerate(h, port, speed, h->root_port);
}

static int hub_probe(struct usb_device *h)
{
    uint8_t b[16];
    int ss = h->speed == USB_SUPER;
    int n = usb_control(h, USB_DIR_IN | USB_TYPE_CLASS | USB_RCPT_DEV, USB_REQ_GET_DESCRIPTOR,
                        (uint16_t)((ss ? USB_DT_SS_HUB : USB_DT_HUB) << 8), 0, b, sizeof b);
    if (n < 7)
        return n < 0 ? n : E_IO;
    h->is_hub = true;
    h->nports = MIN((int)b[2], USB_MAX_CHILDREN);
    uint16_t chars = (uint16_t)(b[3] | b[4] << 8);
    h->hub_ttt = (chars >> 5) & 3;
    h->hub_power_ms = (uint32_t)b[5] * 2;
    bool mtt = h->speed == USB_HIGH && h->desc.bDeviceProtocol == 2;
    h->hub_mtt = mtt;
    int r = xhci_configure_hub(h->hc, h, h->nports, h->hub_ttt, mtt);
    if (r)
        return r;
    kprintf("usb: %s: hub with %d ports%s\n", h->name, h->nports, mtt ? ", multi-TT" : "");
    for (int p = 1; p <= h->nports; p++)
        hub_req(h, USB_REQ_SET_FEATURE, HUB_PORT_POWER, (uint16_t)p);
    delay_us((h->hub_power_ms + 20) * 1000);
    for (int p = 1; p <= h->nports; p++)
        hub_port_check(h, p);
    return 0;
}

/* ---- enumeration ---------------------------------------------------------------- */
static int enumerate(struct usb_device *parent, int port, int speed, int root_port)
{
    if (ndevs >= MAX_DEVICES)
        return E_NOSPC;
    struct usb_device *d = kzalloc(sizeof *d);
    if (!d)
        return E_NOMEM;
    d->hc = hc;
    d->speed = speed;
    d->root_port = root_port;
    d->parent = parent;
    d->parent_port = port;
    if (parent) {
        d->depth = parent->depth + 1;
        d->route = parent->route | ((uint32_t)MIN(port, 15) << (4 * parent->depth));
        if ((speed == USB_LOW || speed == USB_FULL) && parent->speed == USB_HIGH) {
            d->tt_slot = parent->slot;          /* this hub translates for us */
            d->tt_port = port;
            d->tt_mtt = parent->hub_mtt;
        } else {
            d->tt_slot = parent->tt_slot;
            d->tt_port = parent->tt_port;
            d->tt_mtt = parent->tt_mtt;
        }
        ksnprintf(d->name, sizeof d->name, "%s.%d", parent->name, port);
    } else {
        ksnprintf(d->name, sizeof d->name, "1-%d", root_port);
    }

    int r = xhci_address_device(hc, d);
    if (r)
        goto fail;
    /* First 8 bytes tell us the real EP0 packet size. */
    uint8_t buf[512];
    r = get_desc(d, USB_DT_DEVICE, 0, 0, buf, 8);
    if (r < 8)
        goto fail_io;
    uint16_t mps = speed == USB_SUPER ? (uint16_t)(1u << buf[7]) : buf[7];
    if (mps != d->mps0 && mps >= 8 && (r = xhci_set_mps0(hc, d, mps)))
        goto fail;
    if ((r = get_desc(d, USB_DT_DEVICE, 0, 0, &d->desc, 18)) < 18)
        goto fail_io;
    get_string(d, d->desc.iProduct, d->product, sizeof d->product);
    if (!d->product[0])
        get_string(d, d->desc.iManufacturer, d->product, sizeof d->product);

    r = get_desc(d, USB_DT_CONFIG, 0, 0, buf, 9);
    if (r < 9)
        goto fail_io;
    int total = MIN((int)(buf[2] | buf[3] << 8), (int)sizeof buf);
    if ((r = get_desc(d, USB_DT_CONFIG, 0, 0, buf, (uint16_t)total)) < 9)
        goto fail_io;
    parse_config(d, buf, r);
    if ((r = usb_control(d, USB_TYPE_STD | USB_RCPT_DEV, USB_REQ_SET_CONFIG, buf[5], 0, NULL, 0)) < 0)
        goto fail;

    kprintf("usb: %s: %04x:%04x \"%s\" %s, USB %x.%02x, %d interface(s)\n", d->name,
            d->desc.idVendor, d->desc.idProduct, d->product, usb_speed_name(speed),
            d->desc.bcdUSB >> 8, d->desc.bcdUSB & 0xff, d->nif);
    devs[ndevs++] = d;
    if (parent)
        parent->child[port] = d;
    else
        roots[root_port] = d;

    for (int i = 0; i < d->nif; i++) {
        struct usb_interface *f = &d->ifs[i];
        if (f->cls == USB_CLASS_HUB) {
            if (hub_probe(d))
                kprintf("usb: %s: hub set-up failed\n", d->name);
        } else if (f->cls == USB_CLASS_MSC) {
            if (msc_probe(d, f))
                kprintf("usb: %s if%d: mass storage subclass 0x%02x protocol 0x%02x: not used\n",
                        d->name, f->number, f->subclass, f->protocol);
        } else if (f->cls == USB_CLASS_HID) {
            if (hid_probe(d, f))
                kprintf("usb: %s if%d: HID subclass %d protocol %d: nothing Ninefold uses\n",
                        d->name, f->number, f->subclass, f->protocol);
        } else if (f->cls == 0xff && !xpad_probe(d, f)) {
            ;                                   /* an Xbox controller: xpad.c */
        } else {
            kprintf("usb: %s if%d: class 0x%02x: no driver yet\n", d->name, f->number, f->cls);
        }
    }
    return 0;
fail_io:
    if (r >= 0)
        r = E_IO;
fail:
    kprintf("usb: %s: enumeration failed (%d)\n", d->name, r);
    xhci_disable_device(hc, d);
    kfree(d);
    return r;
}

static void remove_device(struct usb_device *d)
{
    if (d->is_hub)
        for (int p = 1; p <= d->nports; p++)
            if (d->child[p]) {
                remove_device(d->child[p]);
                d->child[p] = NULL;
            }
    kprintf("usb: %s: \"%s\" disconnected\n", d->name, d->product);
    d->gone = true;
    xhci_disable_device(hc, d);         /* first: it takes back the pipes' rings */
    hid_disconnect(d);
    xpad_disconnect(d);
    msc_disconnect(d);
    for (int i = 0; i < ndevs; i++)
        if (devs[i] == d) {
            devs[i] = devs[--ndevs];
            break;
        }
    kfree(d);
}

/* ---- root ports and polling ----------------------------------------------------- */
static void root_port_check(int port)
{
    bool changed = xhci_port_changed(hc, port);
    uint32_t v = xhci_portsc(hc, port);
    struct usb_device *d = roots[port];
    if (d && (!(v & 1) || changed)) {
        remove_device(d);
        roots[port] = NULL;
        d = NULL;
    }
    if (d || !(v & 1))
        return;
    delay_us(100000);                           /* debounce */
    int speed = xhci_port_reset(hc, port);
    xhci_port_changed(hc, port);                /* clear what the reset set */
    if (speed <= 0) {
        kprintf("usb: root port %d: reset failed (%d)\n", port, speed);
        return;
    }
    enumerate(NULL, port, speed, port);
}

static void scan_all(void)
{
    for (int p = 1; p <= xhci_port_count(hc) && p <= XHCI_MAX_SLOTS; p++)
        root_port_check(p);
    /* Hubs: walk a snapshot, since checks can add or remove devices. */
    struct usb_device *hubs[MAX_DEVICES];
    int nh = 0;
    for (int i = 0; i < ndevs; i++)
        if (devs[i]->is_hub)
            hubs[nh++] = devs[i];
    for (int i = 0; i < nh; i++) {
        bool alive = false;
        for (int k = 0; k < ndevs; k++)
            alive |= devs[k] == hubs[i];
        for (int p = 1; alive && p <= hubs[i]->nports; p++)
            hub_port_check(hubs[i], p);
    }
}

void usb_host_start(struct xhci *x)
{
    usb_lock();
    hc = x;
    for (int p = 1; p <= xhci_port_count(hc) && p <= XHCI_MAX_SLOTS; p++)
        root_port_check(p);
    next_scan = timer_us() + RESCAN_US;
    kprintf("usb: %d device(s), %d keyboard(s), %d mouse/mice, %d disk(s)\n", ndevs, hid_keyboards(),
            hid_mice(), msc_count());
    usb_unlock();
}

void usb_host_poll(void)
{
    if (!hc)
        return;
    usb_lock();
    xhci_poll(hc);
    hid_poll();
    xpad_poll();
    if (timer_us() >= next_scan) {
        scan_all();
        next_scan = timer_us() + RESCAN_US;
    }
    usb_unlock();
}
