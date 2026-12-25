/*
 * xHCI host controller driver, written from the public xHCI 1.2
 * specification. Polled operation: command completions, transfer events
 * and port changes are read from the event ring by xhci_poll().
 *
 * All controller-visible structures (contexts, rings, buffers) come from
 * the non-cacheable DMA pool, so the only ordering needed is barriers
 * before doorbells. Registers are accessed 32 bits at a time; 64-bit
 * registers are written low half first.
 */
#include "xhci.h"
#include "dma.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"

/* ---- registers ---------------------------------------------------------- */
#define CAP_CAPLENGTH  0x00
#define CAP_HCSPARAMS1 0x04
#define CAP_HCSPARAMS2 0x08
#define CAP_HCCPARAMS1 0x10
#define CAP_DBOFF      0x14
#define CAP_RTSOFF     0x18

#define OP_USBCMD   0x00
#define OP_USBSTS   0x04
#define OP_PAGESIZE 0x08
#define OP_CRCR     0x18
#define OP_DCBAAP   0x30
#define OP_CONFIG   0x38
#define OP_PORTSC(n) (0x400 + 0x10 * ((n) - 1))

#define CMD_RS    (1u << 0)
#define CMD_HCRST (1u << 1)
#define STS_HCH   (1u << 0)
#define STS_CNR   (1u << 11)

#define PORT_CCS  (1u << 0)
#define PORT_PED  (1u << 1)
#define PORT_PR   (1u << 4)
#define PORT_PP   (1u << 9)
#define PORT_SPEED(v) (((v) >> 10) & 0xf)
#define PORT_CSC  (1u << 17)
#define PORT_PEC  (1u << 18)
#define PORT_WRC  (1u << 19)
#define PORT_OCC  (1u << 20)
#define PORT_PRC  (1u << 21)
#define PORT_PLC  (1u << 22)
#define PORT_CEC  (1u << 23)
#define PORT_CHANGES (PORT_CSC | PORT_PEC | PORT_WRC | PORT_OCC | PORT_PRC | PORT_PLC | PORT_CEC)
/* Bits that are safe to write back unchanged: PP, PIC, wake enables. */
#define PORT_KEEP (PORT_PP | (3u << 14) | (7u << 25))

/* Interrupter 0 (runtime base + 0x20) */
#define IR_IMAN   0x20
#define IR_IMOD   0x24
#define IR_ERSTSZ 0x28
#define IR_ERSTBA 0x30
#define IR_ERDP   0x38

/* ---- TRBs ------------------------------------------------------------------ */
struct trb {
    uint32_t p0, p1, status, ctrl;
};

enum {
    TRB_NORMAL = 1, TRB_SETUP = 2, TRB_DATA = 3, TRB_STATUS = 4, TRB_LINK = 6,
    TRB_ENABLE_SLOT = 9, TRB_DISABLE_SLOT = 10, TRB_ADDRESS_DEV = 11,
    TRB_CONFIG_EP = 12, TRB_EVAL_CTX = 13, TRB_RESET_EP = 14, TRB_STOP_EP = 15, TRB_SET_DEQ = 16,
    TRB_EV_TRANSFER = 32, TRB_EV_CMD = 33, TRB_EV_PORT = 34,
};
#define TRB_TYPE(t)  ((uint32_t)(t) << 10)
#define TRB_CYCLE    (1u << 0)
#define TRB_TC       (1u << 1)      /* link: toggle cycle */
#define TRB_ISP      (1u << 2)
#define TRB_IOC      (1u << 5)
#define TRB_IDT      (1u << 6)
#define TRB_DIR_IN   (1u << 16)

#define CC_SUCCESS 1
#define CC_STALL   6
#define CC_SHORT   13

#define RING_N 64                   /* TRBs per ring, the last is a link */
#define EVENT_N 256                 /* more than can be waiting on all the pipes that listen */

struct ring {
    volatile struct trb *trb;
    uint32_t idx, cycle;
    uint8_t *many;                  /* the buffers of a pipe that listens: they stay with the ring */
};

struct xslot {
    struct usb_device *dev;
    uint8_t *in, *out;              /* input and output device contexts */
    struct ring ep0;
    uint8_t *bounce;                /* control transfer data buffer */
    int max_dci;
    struct usb_pipe *pipe[32];
    /* control transfer completion */
    volatile bool ctl_done;
    uint32_t ctl_code, ctl_resid;
    uint64_t ctl_data_trb, ctl_status_trb;
};

struct xhci {
    uintptr_t base, op, rt, db;
    int max_slots, max_ports, csz;
    uint16_t version;
    char vstr[8];
    volatile uint64_t *dcbaa;
    struct ring cmd;
    volatile struct trb *ev;
    uint32_t ev_idx, ev_cycle;
    bool cmd_done;
    uint32_t cmd_code, cmd_slot;
    uint64_t cmd_trb;
    struct xslot *slots[XHCI_MAX_SLOTS + 1];
};

static inline uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }
static inline void wr(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
static void wr64(uintptr_t a, uint64_t v) { wr(a, (uint32_t)v); wr(a + 4, (uint32_t)(v >> 32)); }
static inline void dsb(void) { __asm__ volatile("dsb sy" ::: "memory"); }

static bool wait_reg(uintptr_t a, uint32_t mask, uint32_t want, uint32_t ms)
{
    uint64_t end = timer_us() + (uint64_t)ms * 1000;
    while ((rd(a) & mask) != want)
        if (timer_us() > end)
            return false;
    return true;
}

/* ---- rings ------------------------------------------------------------------ */
static int ring_init(struct ring *r)
{
    /* Extra page after the ring: some controllers (VL805) read ahead. */
    r->trb = dma_alloc(RING_N * sizeof(struct trb) + 4096, 64);
    if (!r->trb)
        return E_NOMEM;
    r->idx = 0;
    r->cycle = 1;
    volatile struct trb *l = &r->trb[RING_N - 1];
    l->p0 = (uint32_t)dma_addr(r->trb);
    l->p1 = (uint32_t)(dma_addr(r->trb) >> 32);
    l->ctrl = TRB_TYPE(TRB_LINK) | TRB_TC;          /* cycle bit set when used */
    return 0;
}

static uint64_t ring_enqueue_ptr(struct ring *r) { return dma_addr(&r->trb[r->idx]); }

static uint64_t ring_push(struct ring *r, uint32_t p0, uint32_t p1, uint32_t status, uint32_t ctrl)
{
    volatile struct trb *t = &r->trb[r->idx];
    t->p0 = p0;
    t->p1 = p1;
    t->status = status;
    __asm__ volatile("dmb oshst" ::: "memory");     /* fields before the cycle bit */
    t->ctrl = (ctrl & ~TRB_CYCLE) | r->cycle;
    uint64_t at = dma_addr(t);
    if (++r->idx == RING_N - 1) {
        volatile struct trb *l = &r->trb[RING_N - 1];
        l->ctrl = TRB_TYPE(TRB_LINK) | TRB_TC | r->cycle;
        r->idx = 0;
        r->cycle ^= 1;
    }
    return at;
}

/* ---- contexts ---------------------------------------------------------------- */
/* Input context: [0] control, [1] slot, [1 + dci] endpoints.
 * Output context: [0] slot, [dci] endpoints. */
static volatile uint32_t *in_ctx(struct xhci *x, struct xslot *s, int i)
{
    return (volatile uint32_t *)(s->in + i * x->csz);
}
static volatile uint32_t *out_ctx(struct xhci *x, struct xslot *s, int i)
{
    return (volatile uint32_t *)(s->out + i * x->csz);
}

static void in_reset(struct xhci *x, struct xslot *s, uint32_t add)
{
    for (int i = 0; i < 33 * x->csz; i++)
        s->in[i] = 0;
    in_ctx(x, s, 0)[1] = add;
    /* Start from the current slot context. */
    for (int i = 0; i < 8; i++)
        in_ctx(x, s, 1)[i] = out_ctx(x, s, 0)[i];
}

static void listen_push(struct usb_pipe *p, int i)
{
    uint64_t at = dma_addr(p->many + i * 64);
    ring_push(p->ring, (uint32_t)at, (uint32_t)(at >> 32), (uint32_t)p->len, TRB_TYPE(TRB_NORMAL) | TRB_IOC | TRB_ISP);
}

/* ---- events ------------------------------------------------------------------ */
void xhci_poll(struct xhci *x)
{
    bool any = false;
    for (;;) {
        volatile struct trb *e = &x->ev[x->ev_idx];
        uint32_t ctrl = e->ctrl;
        if ((ctrl & TRB_CYCLE) != x->ev_cycle)
            break;
        __asm__ volatile("dmb osh" ::: "memory");
        uint32_t type = (ctrl >> 10) & 0x3f, code = e->status >> 24;
        uint64_t ptr = e->p0 | (uint64_t)e->p1 << 32;
        if (type == TRB_EV_CMD) {
            if (ptr == x->cmd_trb) {
                x->cmd_code = code;
                x->cmd_slot = ctrl >> 24;
                x->cmd_done = true;
            }
        } else if (type == TRB_EV_TRANSFER) {
            uint32_t slot = ctrl >> 24, dci = (ctrl >> 16) & 0x1f, resid = e->status & 0xffffff;
            struct xslot *s = slot <= XHCI_MAX_SLOTS ? x->slots[slot] : NULL;
            if (s && dci == 1) {
                if (ptr == s->ctl_data_trb && code == CC_SHORT) {
                    s->ctl_resid = resid;           /* status stage still to come */
                } else if (ptr == s->ctl_status_trb || code != CC_SUCCESS) {
                    s->ctl_code = code;
                    s->ctl_done = true;
                }
            } else if (s && s->pipe[dci]) {
                struct usb_pipe *p = s->pipe[dci];
                if (p->listening) {                 /* they come back in the order they went */
                    int i = p->next, n = p->len - (int)MIN(resid, (uint32_t)p->len);
                    bool good = code == CC_SUCCESS || code == CC_SHORT;
                    p->buf = p->many + i * 64;
                    p->next = (i + 1) % USB_LISTEN;
                    p->listening = good;
                    p->complete(p, (int)code, n);
                    if (good) {
                        listen_push(p, i);
                        dsb();
                        wr(x->db + 4 * (uintptr_t)slot, dci);
                    }
                } else if (p->busy) {
                    p->busy = false;
                    p->code = (int)code;
                    p->actual = p->len - (int)MIN(resid, (uint32_t)p->len);
                    p->done = true;
                    if (p->complete)
                        p->complete(p, p->code, p->actual);
                }
            }
        }
        /* Port status change events: the core rescans ports by polling
         * PORTSC, so nothing to record here. */
        any = true;
        if (++x->ev_idx == EVENT_N) {
            x->ev_idx = 0;
            x->ev_cycle ^= 1;
        }
    }
    if (any)
        wr64(x->rt + IR_ERDP, dma_addr(&x->ev[x->ev_idx]) | 8);   /* 8: clear EHB */
    if (any)
        hid_flush();
}

static int command(struct xhci *x, uint32_t p0, uint32_t p1, uint32_t ctrl, uint32_t *slot)
{
    x->cmd_done = false;
    x->cmd_trb = ring_push(&x->cmd, p0, p1, 0, ctrl);
    dsb();
    wr(x->db, 0);
    uint64_t end = timer_us() + 1000000;
    while (!x->cmd_done) {
        xhci_poll(x);
        if (timer_us() > end) {
            kprintf("xhci: command %u timed out\n", (ctrl >> 10) & 0x3f);
            return E_TIMEOUT;
        }
    }
    if (slot)
        *slot = x->cmd_slot;
    if (x->cmd_code != CC_SUCCESS) {
        kprintf("xhci: command %u failed, completion code %u\n", (ctrl >> 10) & 0x3f, x->cmd_code);
        return E_IO;
    }
    return 0;
}

/* ---- init ---------------------------------------------------------------------- */
static void bios_handoff(struct xhci *x, uint32_t hcc1)
{
    uintptr_t off = (hcc1 >> 16) << 2;
    for (int n = 0; off && n < 32; n++) {
        uint32_t v = rd(x->base + off);
        if ((v & 0xff) == 1 && (v & (1u << 16))) {      /* USB legacy support, BIOS owned */
            wr(x->base + off, v | (1u << 24));
            if (!wait_reg(x->base + off, 1u << 16, 0, 1000))
                kprintf("xhci: firmware did not release the controller\n");
        }
        uint32_t next = (v >> 8) & 0xff;
        off = next ? off + next * 4 : 0;
    }
}

int xhci_init(struct xhci **out, uintptr_t mmio)
{
    struct xhci *x = kzalloc(sizeof *x);
    if (!x)
        return E_NOMEM;
    x->base = mmio;
    /* CAPLENGTH is a multiple of 4 from 0x20, HCIVERSION 0.9 to 1.x. Over
     * PCIe a chip that doesn't answer reads as 0xffffffff or 0xdeaddead:
     * wait a little for it (its firmware may still be loading), then give
     * up rather than use a nonsense offset. */
    uint32_t cap = 0;
    bool sane = false;
    for (int i = 0; i < 50 && !sane; i++) {
        cap = rd(mmio + CAP_CAPLENGTH);
        uint32_t len = cap & 0xff, ver = cap >> 16;
        sane = len >= 0x20 && len <= 0x80 && !(len & 3) && ver >= 0x0090 && ver < 0x0200;
        if (!sane)
            delay_us(10000);
    }
    if (!sane) {
        kprintf("xhci: no working controller at 0x%lx (read 0x%08x)\n", (uint64_t)mmio, cap);
        kfree(x);
        return E_NODEV;
    }
    x->op = mmio + (cap & 0xff);
    x->version = (uint16_t)(cap >> 16);
    ksnprintf(x->vstr, sizeof x->vstr, "%x.%02x", x->version >> 8, x->version & 0xff);
    uint32_t hcs1 = rd(mmio + CAP_HCSPARAMS1), hcs2 = rd(mmio + CAP_HCSPARAMS2);
    uint32_t hcc1 = rd(mmio + CAP_HCCPARAMS1);
    x->max_slots = MIN((int)(hcs1 & 0xff), XHCI_MAX_SLOTS);
    x->max_ports = (int)(hcs1 >> 24);
    x->csz = (hcc1 & 4) ? 64 : 32;
    uint32_t dboff = rd(mmio + CAP_DBOFF) & ~3u, rtsoff = rd(mmio + CAP_RTSOFF) & ~0x1fu;
    if (dboff >= 0x100000 || rtsoff >= 0x100000 || !x->max_ports) {   /* outside the 1 MB window */
        kprintf("xhci: nonsense registers (DBOFF 0x%x, RTSOFF 0x%x, %d ports)\n", dboff, rtsoff, x->max_ports);
        kfree(x);
        return E_NODEV;
    }
    x->db = mmio + dboff;
    x->rt = mmio + rtsoff;

    bios_handoff(x, hcc1);
    if (!wait_reg(x->op + OP_USBSTS, STS_CNR, 0, 1000))
        goto timeout;
    wr(x->op + OP_USBCMD, rd(x->op + OP_USBCMD) & ~CMD_RS);
    if (!wait_reg(x->op + OP_USBSTS, STS_HCH, STS_HCH, 100))
        goto timeout;
    wr(x->op + OP_USBCMD, CMD_HCRST);
    if (!wait_reg(x->op + OP_USBCMD, CMD_HCRST, 0, 1000) ||
        !wait_reg(x->op + OP_USBSTS, STS_CNR, 0, 1000))
        goto timeout;

    wr(x->op + OP_CONFIG, (uint32_t)x->max_slots);
    x->dcbaa = dma_alloc((size_t)(x->max_slots + 1) * 8, 64);
    if (!x->dcbaa)
        return E_NOMEM;
    uint32_t nscratch = ((hcs2 >> 27) & 0x1f) | (((hcs2 >> 21) & 0x1f) << 5);
    if (nscratch) {
        uint32_t page = (rd(x->op + OP_PAGESIZE) & 0xffff) << 12;
        volatile uint64_t *arr = dma_alloc(nscratch * 8, 64);
        if (!arr)
            return E_NOMEM;
        for (uint32_t i = 0; i < nscratch; i++) {
            void *pg = dma_alloc(page, page);
            if (!pg)
                return E_NOMEM;
            arr[i] = dma_addr(pg);
        }
        x->dcbaa[0] = dma_addr(arr);
    }
    wr64(x->op + OP_DCBAAP, dma_addr(x->dcbaa));

    if (ring_init(&x->cmd))
        return E_NOMEM;
    wr64(x->op + OP_CRCR, dma_addr(x->cmd.trb) | 1);

    x->ev = dma_alloc(EVENT_N * sizeof(struct trb), 64);
    volatile uint32_t *erst = dma_alloc(16, 64);
    if (!x->ev || !erst)
        return E_NOMEM;
    erst[0] = (uint32_t)dma_addr(x->ev);
    erst[1] = (uint32_t)(dma_addr(x->ev) >> 32);
    erst[2] = EVENT_N;
    x->ev_cycle = 1;
    wr(x->rt + IR_ERSTSZ, 1);
    wr64(x->rt + IR_ERDP, dma_addr(x->ev));
    wr64(x->rt + IR_ERSTBA, dma_addr(erst));
    wr(x->rt + IR_IMOD, 0);
    wr(x->rt + IR_IMAN, 1);                     /* clear IP; interrupts stay off */

    dsb();
    wr(x->op + OP_USBCMD, CMD_RS);
    if (!wait_reg(x->op + OP_USBSTS, STS_HCH, 0, 100))
        goto timeout;
    for (int p = 1; p <= x->max_ports; p++) {
        uint32_t v = rd(x->op + OP_PORTSC(p));
        if (!(v & PORT_PP))
            wr(x->op + OP_PORTSC(p), (v & PORT_KEEP) | PORT_PP);
    }
    delay_us(20000);
    kprintf("xhci: version %s, %d ports, %d slots, %d-byte contexts, %u scratchpad pages\n",
            x->vstr, x->max_ports, x->max_slots, x->csz, nscratch);
    *out = x;
    return 0;
timeout:
    kprintf("xhci: controller did not respond (USBSTS 0x%08x)\n", rd(x->op + OP_USBSTS));
    return E_TIMEOUT;
}

const char *xhci_version(struct xhci *x) { return x->vstr; }
int xhci_port_count(struct xhci *x) { return x->max_ports; }
uint32_t xhci_portsc(struct xhci *x, int port) { return rd(x->op + OP_PORTSC(port)); }

bool xhci_port_changed(struct xhci *x, int port)
{
    uint32_t v = rd(x->op + OP_PORTSC(port));
    if (!(v & PORT_CHANGES))
        return false;
    wr(x->op + OP_PORTSC(port), (v & PORT_KEEP) | (v & PORT_CHANGES));
    return (v & PORT_CSC) != 0;
}

int xhci_port_reset(struct xhci *x, int port)
{
    uintptr_t a = x->op + OP_PORTSC(port);
    uint32_t v = rd(a);
    if (!(v & PORT_CCS))
        return E_NODEV;
    if (!(v & PORT_PED)) {
        /* USB 2 ports need a reset to enable; USB 3 ports train by themselves. */
        wr(a, (v & PORT_KEEP) | PORT_PR);
        if (!wait_reg(a, PORT_PRC, PORT_PRC, 500))
            return E_TIMEOUT;
        v = rd(a);
        wr(a, (v & PORT_KEEP) | (v & PORT_CHANGES));
        delay_us(10000);                        /* reset recovery (USB 2.0 7.1.7.5) */
        v = rd(a);
        if (!(v & PORT_PED))
            return E_IO;
    }
    return (int)PORT_SPEED(v);
}

/* Rings of pipes on unplugged devices, kept for the next pipe (the DMA
 * pool never frees). */
static struct ring *spare_rings[16];
static int nspare;

/* ---- devices -------------------------------------------------------------------- */
static uint32_t ep0_ctx1(uint16_t mps)
{
    return (3u << 1) | (4u << 3) | ((uint32_t)mps << 16);     /* CErr 3, control */
}

int xhci_address_device(struct xhci *x, struct usb_device *d)
{
    uint32_t slot;
    int r = command(x, 0, 0, TRB_TYPE(TRB_ENABLE_SLOT), &slot);
    if (r)
        return r;
    if (slot < 1 || slot > (uint32_t)x->max_slots)
        return E_IO;
    struct xslot *s = kzalloc(sizeof *s);
    if (!s)
        return E_NOMEM;
    s->in = dma_alloc(33 * (size_t)x->csz, 64);
    s->out = dma_alloc(32 * (size_t)x->csz, 64);
    s->bounce = dma_alloc(1024, 64);
    if (!s->in || !s->out || !s->bounce || ring_init(&s->ep0))
        return E_NOMEM;
    s->dev = d;
    s->max_dci = 1;
    x->slots[slot] = s;
    x->dcbaa[slot] = dma_addr(s->out);
    d->slot = (int)slot;
    d->hcpriv = s;

    d->mps0 = d->speed == USB_SUPER ? 512 : d->speed == USB_HIGH ? 64 : 8;
    in_reset(x, s, 3);                          /* add slot + EP0 */
    volatile uint32_t *sc = in_ctx(x, s, 1), *ep = in_ctx(x, s, 2);
    sc[0] = (d->route & 0xfffff) | ((uint32_t)d->speed << 20) | (1u << 27) |
            (d->tt_slot && d->tt_mtt ? 1u << 25 : 0);
    sc[1] = (uint32_t)d->root_port << 16;
    sc[2] = (uint32_t)d->tt_slot | ((uint32_t)d->tt_port << 8);
    sc[3] = 0;
    ep[1] = ep0_ctx1(d->mps0);
    ep[2] = (uint32_t)dma_addr(s->ep0.trb) | 1;
    ep[3] = (uint32_t)(dma_addr(s->ep0.trb) >> 32);
    ep[4] = 8;
    return command(x, (uint32_t)dma_addr(s->in), (uint32_t)(dma_addr(s->in) >> 32),
                   TRB_TYPE(TRB_ADDRESS_DEV) | (slot << 24), NULL);
}

int xhci_set_mps0(struct xhci *x, struct usb_device *d, uint16_t mps)
{
    struct xslot *s = d->hcpriv;
    in_reset(x, s, 2);
    for (int i = 0; i < 8; i++)
        in_ctx(x, s, 2)[i] = out_ctx(x, s, 1)[i];
    in_ctx(x, s, 2)[0] &= ~7u;                  /* endpoint state is output-only */
    in_ctx(x, s, 2)[1] = ep0_ctx1(mps);
    int r = command(x, (uint32_t)dma_addr(s->in), (uint32_t)(dma_addr(s->in) >> 32),
                    TRB_TYPE(TRB_EVAL_CTX) | ((uint32_t)d->slot << 24), NULL);
    if (!r)
        d->mps0 = mps;
    return r;
}

int xhci_configure_hub(struct xhci *x, struct usb_device *d, int nports, int ttt, bool mtt)
{
    struct xslot *s = d->hcpriv;
    in_reset(x, s, 1);
    volatile uint32_t *sc = in_ctx(x, s, 1);
    sc[0] |= (1u << 26) | (mtt ? 1u << 25 : 0);
    sc[1] = (sc[1] & 0x00ffffff) | ((uint32_t)nports << 24);
    sc[2] = (sc[2] & ~(3u << 16)) | ((uint32_t)(ttt & 3) << 16);
    sc[3] = 0;
    return command(x, (uint32_t)dma_addr(s->in), (uint32_t)(dma_addr(s->in) >> 32),
                   TRB_TYPE(TRB_CONFIG_EP) | ((uint32_t)d->slot << 24), NULL);
}

void xhci_disable_device(struct xhci *x, struct usb_device *d)
{
    if (!d->slot)
        return;
    command(x, 0, 0, TRB_TYPE(TRB_DISABLE_SLOT) | ((uint32_t)d->slot << 24), NULL);
    struct xslot *s = d->hcpriv;
    for (int i = 2; s && i < 32; i++)
        if (s->pipe[i] && s->pipe[i]->ring && nspare < (int)(sizeof spare_rings / sizeof *spare_rings)) {
            spare_rings[nspare++] = s->pipe[i]->ring;
            s->pipe[i]->ring = NULL;
        }
    x->dcbaa[d->slot] = 0;
    x->slots[d->slot] = NULL;
    kfree(d->hcpriv);               /* its DMA memory stays in the pool */
    d->hcpriv = NULL;
    d->slot = 0;
}

/* After a STALL the endpoint halts: reset it and skip the failed TD. */
static void recover_ep(struct xhci *x, struct usb_device *d, int dci, struct ring *r)
{
    uint32_t sl = (uint32_t)d->slot << 24, ep = (uint32_t)dci << 16;
    command(x, 0, 0, TRB_TYPE(TRB_RESET_EP) | sl | ep, NULL);
    uint64_t deq = ring_enqueue_ptr(r) | r->cycle;
    command(x, (uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_DEQ) | sl | ep, NULL);
}

int xhci_control(struct xhci *x, struct usb_device *d, const struct usb_setup *su, void *data)
{
    struct xslot *s = d->hcpriv;
    if (!s)
        return E_NODEV;
    uint16_t len = su->length;
    bool in = su->type & USB_DIR_IN;
    if (len > 1024)
        return E_INVAL;
    for (int i = 0; i < len; i++)
        s->bounce[i] = in ? 0 : ((uint8_t *)data)[i];

    uint32_t trt = len ? (in ? 3 : 2) : 0;
    s->ctl_done = false;
    s->ctl_resid = 0;
    s->ctl_data_trb = 0;
    ring_push(&s->ep0, su->type | (uint32_t)su->req << 8 | (uint32_t)su->value << 16,
              su->index | (uint32_t)len << 16, 8,
              TRB_TYPE(TRB_SETUP) | TRB_IDT | (trt << 16));
    if (len)
        s->ctl_data_trb = ring_push(&s->ep0, (uint32_t)dma_addr(s->bounce),
                                    (uint32_t)(dma_addr(s->bounce) >> 32), len,
                                    TRB_TYPE(TRB_DATA) | (in ? TRB_DIR_IN | TRB_ISP : 0));
    s->ctl_status_trb = ring_push(&s->ep0, 0, 0, 0,
                                  TRB_TYPE(TRB_STATUS) | TRB_IOC | ((len && in) ? 0 : TRB_DIR_IN));
    dsb();
    wr(x->db + 4 * (uintptr_t)d->slot, 1);
    uint64_t end = timer_us() + 1000000;
    while (!s->ctl_done) {
        xhci_poll(x);
        if (timer_us() > end) {
            kprintf("xhci: slot %d: control request 0x%02x/%u timed out\n", d->slot, su->type, su->req);
            recover_ep(x, d, 1, &s->ep0);
            return E_TIMEOUT;
        }
    }
    if (s->ctl_code != CC_SUCCESS && s->ctl_code != CC_SHORT) {
        recover_ep(x, d, 1, &s->ep0);
        return s->ctl_code == CC_STALL ? E_PIPE : E_IO;
    }
    int got = len - (int)MIN(s->ctl_resid, (uint32_t)len);
    if (in)
        for (int i = 0; i < got; i++)
            ((uint8_t *)data)[i] = s->bounce[i];
    return got;
}

/* ---- interrupt pipes ----------------------------------------------------------- */
static uint32_t ep_interval(int speed, uint8_t bInterval)
{
    if (speed == USB_HIGH || speed == USB_SUPER)
        return (uint32_t)MAX(0, MIN(15, (int)bInterval - 1));
    /* LS/FS: bInterval in ms (frames); xHCI wants 2^n x 125 us. */
    uint32_t uf = (uint32_t)MAX(1, (int)bInterval) * 8, n = 0;
    while ((2u << n) <= uf)
        n++;
    return MAX(3u, MIN(10u, n));
}

static int open_ep(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *e, bool bulk);

int xhci_open_pipe(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *e)
{
    p->len = MIN((int)e->mps, 64);
    p->buf = dma_alloc(64, 64);
    if (!p->buf)
        return E_NOMEM;
    return open_ep(x, p, e, false);
}

int xhci_open_bulk(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *e)
{
    return open_ep(x, p, e, true);
}

static int open_ep(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *e, bool bulk)
{
    struct usb_device *d = p->dev;
    struct xslot *s = d->hcpriv;
    if (!s)
        return E_NODEV;
    int dci = (e->addr & 0xf) * 2 + ((e->addr & 0x80) ? 1 : 0);
    struct ring *r = nspare ? spare_rings[--nspare] : NULL;
    if (r) {
        volatile struct trb *t = r->trb;
        for (int i = 0; i < RING_N - 1; i++)
            t[i].ctrl = 0;
        t[RING_N - 1].ctrl = TRB_TYPE(TRB_LINK) | TRB_TC;
        r->idx = 0;
        r->cycle = 1;
    } else {
        r = kzalloc(sizeof *r);
        if (!r || ring_init(r))
            return E_NOMEM;
    }
    p->ring = r;
    p->dci = dci;
    if (dci > s->max_dci)
        s->max_dci = dci;

    in_reset(x, s, 1u | (1u << dci));
    volatile uint32_t *sc = in_ctx(x, s, 1), *ep = in_ctx(x, s, 1 + dci);
    sc[0] = (sc[0] & ~(0x1fu << 27)) | ((uint32_t)s->max_dci << 27);
    sc[3] = 0;
    if (bulk) {
        uint32_t type = (e->addr & 0x80) ? 6 : 2;   /* bulk IN / OUT */
        ep[0] = 0;
        ep[1] = (3u << 1) | (type << 3) | ((uint32_t)e->mps << 16);
        ep[4] = 3072;                               /* average TRB length; no ESIT payload */
    } else {
        uint32_t type = (e->addr & 0x80) ? 7 : 3;   /* interrupt IN / OUT */
        ep[0] = ep_interval(d->speed, e->interval) << 16;
        ep[1] = (3u << 1) | (type << 3) | ((uint32_t)e->mps << 16);
        ep[4] = e->mps | ((uint32_t)e->mps << 16);  /* avg TRB length, max ESIT payload */
    }
    ep[2] = (uint32_t)dma_addr(r->trb) | 1;
    ep[3] = (uint32_t)(dma_addr(r->trb) >> 32);
    int rc = command(x, (uint32_t)dma_addr(s->in), (uint32_t)(dma_addr(s->in) >> 32),
                     TRB_TYPE(TRB_CONFIG_EP) | ((uint32_t)d->slot << 24), NULL);
    if (!rc)
        s->pipe[dci] = p;
    return rc;
}

int xhci_submit(struct xhci *x, struct usb_pipe *p)
{
    struct xslot *s = p->dev->hcpriv;
    if (!s || p->busy)
        return s ? 0 : E_NODEV;
    p->busy = true;
    ring_push(p->ring, (uint32_t)dma_addr(p->buf), (uint32_t)(dma_addr(p->buf) >> 32),
              (uint32_t)p->len, TRB_TYPE(TRB_NORMAL) | TRB_IOC | TRB_ISP);
    dsb();
    wr(x->db + 4 * (uintptr_t)p->dev->slot, (uint32_t)p->dci);
    return 0;
}

int xhci_listen(struct xhci *x, struct usb_pipe *p)
{
    struct ring *r = p->ring;
    if (!p->dev->hcpriv || !r)
        return E_NODEV;
    if (!r->many && !(r->many = dma_alloc(64 * USB_LISTEN, 64)))
        return E_NOMEM;
    p->many = r->many;
    p->next = 0;
    p->listening = true;
    for (int i = 0; i < USB_LISTEN; i++)
        listen_push(p, i);
    dsb();
    wr(x->db + 4 * (uintptr_t)p->dev->slot, (uint32_t)p->dci);
    return 0;
}

int xhci_listen_again(struct xhci *x, struct usb_pipe *p)
{
    if (!p->dev->hcpriv || !p->ring)
        return E_NODEV;
    if (p->listening)
        return 0;
    recover_ep(x, p->dev, p->dci, p->ring);         /* past those that were still waiting */
    return xhci_listen(x, p);
}

/* ---- bulk transfers -------------------------------------------------------------- */
int xhci_bulk(struct xhci *x, struct usb_pipe *p, int len, uint32_t timeout_ms)
{
    struct xslot *s = p->dev->hcpriv;
    if (!s || !p->ring)
        return E_NODEV;
    if (len < 0 || len > 65536)
        return E_INVAL;
    bool in = p->dci & 1;
    p->len = len;
    p->done = false;
    p->busy = true;
    /* A zero-length transfer still needs a TRB; its length field is 0. */
    ring_push(p->ring, (uint32_t)dma_addr(p->buf), (uint32_t)(dma_addr(p->buf) >> 32),
              (uint32_t)(len & 0x1ffff), TRB_TYPE(TRB_NORMAL) | TRB_IOC | (in ? TRB_ISP : 0));
    dsb();
    wr(x->db + 4 * (uintptr_t)p->dev->slot, (uint32_t)p->dci);
    uint64_t end = timer_us() + (uint64_t)timeout_ms * 1000;
    while (!p->done) {
        xhci_poll(x);
        if (timer_us() > end) {
            /* Stop the endpoint and move its dequeue pointer past the
             * transfer, so the ring is clean for the next one. */
            uint32_t sl = (uint32_t)p->dev->slot << 24, ep = (uint32_t)p->dci << 16;
            command(x, 0, 0, TRB_TYPE(TRB_STOP_EP) | sl | ep, NULL);
            xhci_poll(x);
            p->busy = false;
            struct ring *r = p->ring;
            uint64_t deq = ring_enqueue_ptr(r) | r->cycle;
            command(x, (uint32_t)deq, (uint32_t)(deq >> 32), TRB_TYPE(TRB_SET_DEQ) | sl | ep, NULL);
            return E_TIMEOUT;
        }
    }
    if (p->code == CC_SUCCESS || p->code == CC_SHORT)
        return p->actual;
    recover_ep(x, p->dev, p->dci, p->ring);
    return p->code == CC_STALL ? E_PIPE : E_IO;
}
