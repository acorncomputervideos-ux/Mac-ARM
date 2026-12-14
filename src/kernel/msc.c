/*
 * USB mass storage: Bulk-Only Transport (USB Mass Storage Class, Bulk-Only
 * Transport, rev. 1.0) carrying SCSI commands from the SCSI Primary and
 * Block Commands (SPC, SBC) that USB sticks and card readers answer:
 * INQUIRY, TEST UNIT READY, REQUEST SENSE, READ CAPACITY (10 and 16),
 * MODE SENSE (6), READ / WRITE (10 and 16), SYNCHRONIZE CACHE and
 * START STOP UNIT. Written from those public specifications.
 *
 * Each disk becomes a block device ("usb0", "usb1", ...) that storage.c
 * scans for partitions and mounts. Reads and writes come from other
 * threads: they take the USB lock for each 64 KB command, so keyboard and
 * mouse input keeps flowing during a long copy.
 */
#include "usb.h"
#include "blockdev.h"
#include "drivers/xhci.h"
#include "dma.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"

#define MAX_MSC   4
#define CHUNK     65536                 /* bytes per command: one TRB */
#define CBW_SIG   0x43425355u           /* "USBC" */
#define CSW_SIG   0x53425355u           /* "USBS" */

#define BOT_RESET   0xff                /* class requests to the interface */
#define BOT_MAX_LUN 0xfe
#define FEATURE_ENDPOINT_HALT 0

struct msc {
    struct blockdev bd;
    struct usb_device *dev;
    int iface;
    struct usb_pipe in, out;
    uint8_t *data;                      /* CHUNK bytes, 64 KB aligned */
    uint8_t *cmd;                       /* CBW and CSW */
    uint32_t tag;
    bool gone;
    bool dead;                          /* brought up without success: not a disk */
    bool big;                           /* more than 2^32 blocks: READ/WRITE (16) */
    char vendor[9], product[17];
};

static struct msc *mscs[MAX_MSC];
static int nmsc, next_no;
/* DMA buffers of unplugged disks (the DMA pool never frees). */
static uint8_t *spare_data[MAX_MSC], *spare_cmd[MAX_MSC];
static int nspare;

int msc_count(void)
{
    int n = 0;
    for (int i = 0; i < nmsc; i++)
        n += !mscs[i]->gone && !mscs[i]->dead;
    return n;
}

static void put32le(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t get32le(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t get32be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32be(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static int clear_halt(struct msc *m, struct usb_pipe *p, const struct usb_endpoint *e)
{
    (void)p;
    return usb_control(m->dev, USB_TYPE_STD | 0x02, USB_REQ_CLEAR_FEATURE, FEATURE_ENDPOINT_HALT,
                       e->addr, NULL, 0);
}

static struct usb_endpoint ep_in_of(struct msc *m)
{
    struct usb_endpoint e = { 0 };
    e.addr = (uint8_t)(0x80 | (m->in.dci / 2));
    return e;
}

static struct usb_endpoint ep_out_of(struct msc *m)
{
    struct usb_endpoint e = { 0 };
    e.addr = (uint8_t)(m->out.dci / 2);
    return e;
}

/* Reset recovery (BOT 5.3.4): a Bulk-Only Mass Storage Reset, then clear
 * both endpoints' halts. */
static void reset_recovery(struct msc *m)
{
    kprintf("msc: %s: reset recovery\n", m->bd.name);
    usb_control(m->dev, USB_TYPE_CLASS | USB_RCPT_IF, BOT_RESET, 0, (uint16_t)m->iface, NULL, 0);
    struct usb_endpoint i = ep_in_of(m), o = ep_out_of(m);
    clear_halt(m, &m->in, &i);
    clear_halt(m, &m->out, &o);
}

static int bulk(struct msc *m, struct usb_pipe *p, uint8_t *buf, int len, uint32_t ms)
{
    p->buf = buf;
    return xhci_bulk(m->dev->hc, p, len, ms);
}

/* One SCSI command: CBW, data (in or out, len bytes in m->data), CSW.
 * Returns 0, 1 if the device reported the command failed (read its sense
 * data), or a negative error. *got is the data actually moved. */
static int scsi(struct msc *m, const uint8_t *cdb, int cdb_len, bool in, int len, int *got, uint32_t ms)
{
    if (m->gone || !m->dev || m->dev->gone)
        return E_NODEV;
    uint8_t *c = m->cmd;
    memset(c, 0, 31);
    put32le(c, CBW_SIG);
    put32le(c + 4, ++m->tag);
    put32le(c + 8, (uint32_t)len);
    c[12] = in ? 0x80 : 0;
    c[13] = 0;                                  /* LUN 0 */
    c[14] = (uint8_t)cdb_len;
    memcpy(c + 15, cdb, (size_t)cdb_len);
    int r = bulk(m, &m->out, c, 31, 2000);
    if (r != 31) {
        if (r == E_NODEV)
            return r;
        reset_recovery(m);
        return r < 0 ? r : E_IO;
    }
    int moved = 0;
    if (len) {
        r = bulk(m, in ? &m->in : &m->out, m->data, len, ms);
        if (r == E_PIPE) {
            struct usb_endpoint e = in ? ep_in_of(m) : ep_out_of(m);
            clear_halt(m, in ? &m->in : &m->out, &e);
        } else if (r < 0) {
            reset_recovery(m);
            return r;
        } else {
            moved = r;
        }
    }
    /* The status; a stall here is cleared and the status read once more. */
    for (int tries = 0;; tries++) {
        r = bulk(m, &m->in, c, 13, 2000);
        if (r == E_PIPE && tries == 0) {
            struct usb_endpoint e = ep_in_of(m);
            clear_halt(m, &m->in, &e);
            continue;
        }
        break;
    }
    if (r != 13 || get32le(c) != CSW_SIG || get32le(c + 4) != m->tag || c[12] > 1) {
        if (r != E_NODEV)
            reset_recovery(m);
        return r < 0 ? r : E_IO;
    }
    if (got)
        *got = moved;
    return c[12];                               /* 0 passed, 1 failed */
}

/* REQUEST SENSE: sense key << 16 | ASC << 8 | ASCQ, or a negative error. */
static int sense(struct msc *m)
{
    uint8_t cdb[6] = { 0x03, 0, 0, 0, 18, 0 };
    int got = 0;
    int r = scsi(m, cdb, 6, true, 18, &got, 2000);
    if (r)
        return r < 0 ? r : E_IO;
    if (got < 14)
        return 0;
    return (m->data[2] & 0xf) << 16 | m->data[12] << 8 | m->data[13];
}

/* ---- block device ----------------------------------------------------------------- */
static int rw(struct blockdev *bd, uint64_t lba, uint32_t count, void *buf, bool write)
{
    struct msc *m = bd->priv;
    uint8_t *p = buf;
    while (count) {
        uint32_t n = MIN(count, (uint32_t)(CHUNK / BLOCK_SIZE));
        uint8_t cdb[16] = { 0 };
        int clen;
        if (m->big) {
            cdb[0] = write ? 0x8a : 0x88;       /* WRITE (16) / READ (16) */
            put32be(cdb + 2, (uint32_t)(lba >> 32));
            put32be(cdb + 6, (uint32_t)lba);
            put32be(cdb + 10, n);
            clen = 16;
        } else {
            cdb[0] = write ? 0x2a : 0x28;       /* WRITE (10) / READ (10) */
            put32be(cdb + 2, (uint32_t)lba);
            cdb[7] = (uint8_t)(n >> 8);
            cdb[8] = (uint8_t)n;
            clen = 10;
        }
        int r = E_IO, got = 0;
        usb_lock();
        for (int tries = 0; tries < 3; tries++) {
            if (write)
                memcpy(m->data, p, n * BLOCK_SIZE);
            r = scsi(m, cdb, clen, !write, (int)(n * BLOCK_SIZE), &got, 10000);
            if (r == 0 && got == (int)(n * BLOCK_SIZE)) {
                if (!write)
                    memcpy(p, m->data, n * BLOCK_SIZE);
                break;
            }
            if (r == E_NODEV)
                break;
            if (r == 1) {
                int s = sense(m);
                kprintf("msc: %s: %s of %u blocks at %lu failed, sense %06x\n", bd->name,
                        write ? "write" : "read", n, lba, s);
                if ((s >> 16) == 7) {           /* data protect: write-protected */
                    r = E_RDONLY;
                    break;
                }
            }
            r = r == 0 ? E_IO : r < 0 ? r : E_IO;
        }
        usb_unlock();
        if (r)
            return r;
        lba += n;
        count -= n;
        p += n * BLOCK_SIZE;
    }
    return 0;
}

static int msc_read(struct blockdev *bd, uint64_t lba, uint32_t count, void *buf)
{
    return rw(bd, lba, count, buf, false);
}

static int msc_write(struct blockdev *bd, uint64_t lba, uint32_t count, const void *buf)
{
    return rw(bd, lba, count, (void *)buf, true);
}

/* Before the user pulls it out: flush the device's write cache and, for
 * drives that have a mechanism, unload the medium. */
static void msc_eject(struct blockdev *bd)
{
    struct msc *m = bd->priv;
    usb_lock();
    if (!m->gone) {
        uint8_t sync[10] = { 0x35 };
        if (scsi(m, sync, 10, false, 0, NULL, 10000) == 1)
            sense(m);
        uint8_t stop[6] = { 0x1b, 0, 0, 0, 0x02, 0 };   /* START STOP UNIT: LoEj, stop */
        if (scsi(m, stop, 6, false, 0, NULL, 5000) == 1)
            sense(m);
    }
    usb_unlock();
}

static void spare(struct msc *m);

/* After storage.c has let go of it (unplugged and unmounted). */
static void msc_release(struct blockdev *bd)
{
    struct msc *m = bd->priv;
    usb_lock();
    for (int i = 0; i < nmsc; i++)
        if (mscs[i] == m) {
            mscs[i] = mscs[--nmsc];
            break;
        }
    spare(m);
    usb_unlock();
    kfree(m);
}

/* ---- bring-up --------------------------------------------------------------------- */
static void copy_trim(char *out, const uint8_t *in, int n)
{
    int k = 0;
    for (int i = 0; i < n; i++)
        out[k++] = in[i] >= 0x20 && in[i] < 0x7f ? (char)in[i] : ' ';
    while (k && out[k - 1] == ' ')
        k--;
    out[k] = 0;
}

static int bring_up(struct msc *m)
{
    int got = 0, r;
    uint8_t inq[6] = { 0x12, 0, 0, 0, 36, 0 };
    if ((r = scsi(m, inq, 6, true, 36, &got, 2000)) != 0 || got < 32)
        return r < 0 ? r : E_IO;
    int type = m->data[0] & 0x1f;
    copy_trim(m->vendor, m->data + 8, 8);
    copy_trim(m->product, m->data + 16, 16);
    if (type != 0 && type != 0x0e) {            /* direct access / simplified direct access */
        kprintf("msc: %s: \"%s %s\" is SCSI device type %d (5 = CD/DVD), not a disk: not used\n",
                m->bd.name, m->vendor, m->product, type);
        return E_NODEV;
    }
    /* Wait for the medium: a card reader with no card says "not ready,
     * medium not present"; a fresh device first reports "unit attention". */
    uint64_t end = timer_us() + 5000000;
    for (;;) {
        uint8_t tur[6] = { 0 };
        r = scsi(m, tur, 6, false, 0, NULL, 2000);
        if (r == 0)
            break;
        if (r < 0)
            return r;
        int s = sense(m);
        if (s < 0)
            return s;
        if ((s >> 16) == 2 && ((s >> 8) & 0xff) == 0x3a) {
            kprintf("msc: %s: \"%s %s\": no medium\n", m->bd.name, m->vendor, m->product);
            return E_NOMEDIUM;
        }
        if (timer_us() > end) {
            kprintf("msc: %s: not ready (sense %06x)\n", m->bd.name, s);
            return E_TIMEOUT;
        }
        delay_us(100000);
    }
    uint8_t cap[10] = { 0x25 };
    if ((r = scsi(m, cap, 10, true, 8, &got, 2000)) != 0 || got < 8)
        return r < 0 ? r : E_IO;
    uint64_t blocks = (uint64_t)get32be(m->data) + 1;
    uint32_t bsize = get32be(m->data + 4);
    if (blocks == 0x100000000ull) {             /* READ CAPACITY (16) */
        uint8_t c16[16] = { 0x9e, 0x10 };
        c16[13] = 32;
        if ((r = scsi(m, c16, 16, true, 32, &got, 2000)) != 0 || got < 12)
            return r < 0 ? r : E_IO;
        blocks = ((uint64_t)get32be(m->data) << 32 | get32be(m->data + 4)) + 1;
        bsize = get32be(m->data + 8);
        m->big = true;
    }
    if (bsize != BLOCK_SIZE) {
        kprintf("msc: %s: %u-byte sectors are not supported (only 512)\n", m->bd.name, bsize);
        return E_NODEV;
    }
    m->bd.nblocks = blocks;
    /* MODE SENSE (6), all pages: the write-protect bit. Some devices stall
     * it; then the disk is taken as writable (the FAT layer still only
     * writes where ninefold/allow-writes exists). */
    uint8_t ms[6] = { 0x1a, 0, 0x3f, 0, 192, 0 };
    bool wp = false;
    r = scsi(m, ms, 6, true, 192, &got, 2000);
    if (r == 0 && got >= 4)
        wp = (m->data[2] & 0x80) != 0;
    else if (r == 1)
        sense(m);
    m->bd.writable = !wp;
    kprintf("msc: %s: \"%s %s\", %lu MB, %s\n", m->bd.name, m->vendor, m->product,
            blocks >> 11, wp ? "write-protected" : "writable");
    return 0;
}

int msc_probe(struct usb_device *d, struct usb_interface *ifc)
{
    if (ifc->subclass != 0x06 || ifc->protocol != 0x50)  /* SCSI transparent, Bulk-Only */
        return E_NODEV;
    if (nmsc >= MAX_MSC)
        return E_NOSPC;
    struct usb_endpoint *ein = NULL, *eout = NULL;
    for (int i = 0; i < ifc->nep; i++)
        if ((ifc->ep[i].attr & 3) == USB_EP_BULK) {
            if (ifc->ep[i].addr & 0x80)
                ein = ein ? ein : &ifc->ep[i];
            else
                eout = eout ? eout : &ifc->ep[i];
        }
    if (!ein || !eout)
        return E_NODEV;
    struct msc *m = kzalloc(sizeof *m);
    if (!m)
        return E_NOMEM;
    if (nspare) {
        m->data = spare_data[--nspare];
        m->cmd = spare_cmd[nspare];
    } else {
        m->data = dma_alloc(CHUNK, CHUNK);
        m->cmd = dma_alloc(64, 64);
    }
    if (!m->data || !m->cmd) {
        kfree(m);
        return E_NOMEM;
    }
    m->dev = d;
    m->iface = ifc->number;
    m->in.dev = m->out.dev = d;
    ksnprintf(m->bd.name, sizeof m->bd.name, "usb%d", next_no++);
    m->bd.read = msc_read;
    m->bd.write = msc_write;
    m->bd.eject = msc_eject;
    m->bd.release = msc_release;
    m->bd.removable = true;
    m->bd.priv = m;
    m->bd.lock = (mutex_t)MUTEX_INIT("usbdisk");
    int r = xhci_open_bulk(d->hc, &m->in, ein);
    if (!r)
        r = xhci_open_bulk(d->hc, &m->out, eout);
    uint8_t luns = 0;
    if (!r && usb_control(d, USB_DIR_IN | USB_TYPE_CLASS | USB_RCPT_IF, BOT_MAX_LUN, 0,
                          (uint16_t)m->iface, &luns, 1) == 1 && luns)
        kprintf("msc: %s: %d units; only the first is used\n", m->bd.name, luns + 1);
    if (!r)
        r = bring_up(m);
    mscs[nmsc++] = m;
    if (r) {
        /* Kept until unplugged: the controller still knows its pipes. A
         * disk that cannot be used is still "taken"; no other driver wants it. */
        m->dead = true;
        return r == E_NOMEDIUM || r == E_NODEV ? 0 : r;
    }
    storage_usb_attach(&m->bd);
    return 0;
}

static void spare(struct msc *m)
{
    if (nspare < MAX_MSC) {
        spare_data[nspare] = m->data;
        spare_cmd[nspare++] = m->cmd;
    }
}

void msc_disconnect(struct usb_device *d)
{
    for (int i = 0; i < nmsc; i++) {
        struct msc *m = mscs[i];
        if (m->dev == d && m->dead) {
            mscs[i--] = mscs[--nmsc];
            spare(m);
            kfree(m);
        } else if (m->dev == d && !m->gone) {
            m->gone = true;
            m->dev = NULL;
            m->bd.gone = true;
            kprintf("msc: %s: \"%s %s\" removed\n", m->bd.name, m->vendor, m->product);
            storage_usb_detach(&m->bd);     /* storage.c releases it when unmounted */
        }
    }
}
