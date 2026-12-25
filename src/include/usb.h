#pragma once
/* USB core: descriptors, devices and the host-controller-independent part
 * of the stack (enumeration, hubs, HID). Written from the USB 2.0
 * specification (chapters 9 and 11) and the HID 1.11 specification.
 *
 * The stack is single-threaded: everything runs from usb_host_poll(),
 * called every few milliseconds by one thread (no locks inside). */
#include "types.h"
#include "errors.h"

/* Port/device speeds: the xHCI default Protocol Speed IDs. */
enum { USB_FULL = 1, USB_LOW = 2, USB_HIGH = 3, USB_SUPER = 4 };

/* Standard requests */
#define USB_REQ_GET_STATUS     0
#define USB_REQ_CLEAR_FEATURE  1
#define USB_REQ_SET_FEATURE    3
#define USB_REQ_GET_DESCRIPTOR 6
#define USB_REQ_SET_CONFIG     9

/* bmRequestType */
#define USB_DIR_IN    0x80
#define USB_TYPE_STD  0x00
#define USB_TYPE_CLASS 0x20
#define USB_RCPT_DEV  0x00
#define USB_RCPT_IF   0x01
#define USB_RCPT_OTHER 0x03

/* Descriptor types */
#define USB_DT_DEVICE    1
#define USB_DT_CONFIG    2
#define USB_DT_STRING    3
#define USB_DT_INTERFACE 4
#define USB_DT_ENDPOINT  5
#define USB_DT_HID       0x21
#define USB_DT_REPORT    0x22
#define USB_DT_HUB       0x29
#define USB_DT_SS_HUB    0x2A

#define USB_CLASS_HID 3
#define USB_CLASS_MSC 8
#define USB_CLASS_HUB 9

#define USB_EP_BULK 2
#define USB_EP_INTR 3

struct usb_setup {
    uint8_t type, req;
    uint16_t value, index, length;
};

struct usb_device_desc {
    uint8_t bLength, bDescriptorType;
    uint16_t bcdUSB;
    uint8_t bDeviceClass, bDeviceSubClass, bDeviceProtocol, bMaxPacketSize0;
    uint16_t idVendor, idProduct, bcdDevice;
    uint8_t iManufacturer, iProduct, iSerialNumber, bNumConfigurations;
};

struct usb_endpoint {
    uint8_t addr;           /* bit 7: IN */
    uint8_t attr;           /* bits 1:0 transfer type (3 = interrupt) */
    uint16_t mps;
    uint8_t interval;
};

struct usb_interface {
    uint8_t number, cls, subclass, protocol;
    int nep;
    uint16_t report_len;            /* HID: how long its report descriptor is */
    struct usb_endpoint ep[4];
};

#define USB_MAX_IFACES 8
#define USB_MAX_CHILDREN 15

struct xhci;

struct usb_device {
    struct xhci *hc;
    void *hcpriv;                   /* host controller's per-device state */
    int slot;
    int speed;
    uint32_t route;                 /* xHCI route string (hub ports, 4 bits/tier) */
    int root_port;
    int depth;                      /* 0 = on a root port */
    struct usb_device *parent;
    int parent_port;
    int tt_slot, tt_port;           /* transaction translator for LS/FS behind a HS hub */
    bool tt_mtt;                    /* ...and that hub has one TT per port */
    uint16_t mps0;
    struct usb_device_desc desc;
    char name[24];                  /* "1-1.3" */
    char product[48];
    int nif;
    struct usb_interface ifs[USB_MAX_IFACES];
    /* hub state */
    bool is_hub;
    int nports;
    int hub_ttt;
    bool hub_mtt;
    uint32_t hub_power_ms;
    struct usb_device *child[USB_MAX_CHILDREN + 1];
    bool gone;
};

/* A pipe with one transfer in flight at a time: an interrupt IN pipe
 * (HID; completion through `complete`) or a bulk pipe (mass storage;
 * synchronous, through xhci_bulk). */
struct usb_pipe {
    struct usb_device *dev;
    int dci;                        /* xHCI device context index */
    void *ring;                     /* host controller transfer ring */
    uint8_t *buf;                   /* DMA buffer */
    int len;
    bool busy;
    void (*complete)(struct usb_pipe *p, int code, int actual);
    void *ctx;
    /* the last transfer's result (set before `complete` is called) */
    volatile bool done;
    int code, actual;
    /* listening (xhci_listen): several transfers wait at the device at once */
    uint8_t *many;                  /* USB_LISTEN buffers of 64 bytes */
    int next;                       /* the one that comes back next; 0 .. USB_LISTEN - 1 */
    bool listening;
};
#define USB_LISTEN 8

/* Completion codes passed to pipe callbacks (xHCI numbering). */
#define USB_CC_SUCCESS 1
#define USB_CC_STALL   6
#define USB_CC_SHORT   13

int usb_control(struct usb_device *d, uint8_t type, uint8_t req, uint16_t value,
                uint16_t index, void *data, uint16_t len);
const char *usb_speed_name(int speed);

/* Host side: start with an initialised controller, then poll regularly. */
void usb_host_start(struct xhci *x);
void usb_host_poll(void);
int  usb_device_count(void);
struct usb_device *usb_device_get(int i);

/* Class drivers (hid.c). Return 0 if they took the interface. */
int  hid_probe(struct usb_device *d, struct usb_interface *ifc);
void hid_disconnect(struct usb_device *d);
void hid_flush(void);               /* the motion of the reports just read, as one move */
void hid_poll(void);                /* key repeat, mouse event coalescing */
int  hid_keyboards(void);
int  hid_mice(void);
int  hid_char(uint8_t usage, uint8_t mods);   /* the U.S. character of a key, or -1 */

/* Xbox controllers (xpad.c): no HID, a protocol of their own. */
int  xpad_probe(struct usb_device *d, struct usb_interface *ifc);
void xpad_disconnect(struct usb_device *d);
void xpad_poll(void);
struct pad_state;
bool xpad_decode(bool one, const uint8_t *r, int n, struct pad_state *s);     /* into what was known before */

/* Mass storage (msc.c): Bulk-Only Transport, SCSI transparent command set. */
int  msc_probe(struct usb_device *d, struct usb_interface *ifc);
void msc_disconnect(struct usb_device *d);
int  msc_count(void);

/* The whole stack is guarded by one lock: usb_host_poll takes it, and so
 * does anything another thread calls (a mass storage read or write). */
void usb_lock(void);
void usb_unlock(void);

/* Where msc.c hands over a disk it has brought up or lost (storage.c in
 * the kernel; the test harness has its own). Called with the USB lock
 * held, from the USB thread: they must not do I/O on the disk themselves. */
struct blockdev;
void storage_usb_attach(struct blockdev *disk);
void storage_usb_detach(struct blockdev *disk);
