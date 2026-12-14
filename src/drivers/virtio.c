/* virtio-mmio version 2 with split virtqueues; see virtio.h. */
#include "drivers/virtio.h"
#include "dma.h"
#include "heap.h"
#include "kprintf.h"

#define VIRT_MMIO_BASE 0x0a000000ul
#define VIRT_MMIO_STRIDE 0x200
#define VIRT_MMIO_COUNT 32

enum {
    R_MAGIC = 0x000, R_VERSION = 0x004, R_DEVICE = 0x008, R_DEV_FEAT = 0x010, R_DEV_FEAT_SEL = 0x014,
    R_DRV_FEAT = 0x020, R_DRV_FEAT_SEL = 0x024, R_QSEL = 0x030, R_QMAX = 0x034, R_QNUM = 0x038,
    R_QREADY = 0x044, R_QNOTIFY = 0x050, R_INT_STATUS = 0x060, R_INT_ACK = 0x064, R_STATUS = 0x070,
    R_QDESC = 0x080, R_QAVAIL = 0x090, R_QUSED = 0x0a0, R_CONFIG = 0x100,
};
enum { S_ACK = 1, S_DRIVER = 2, S_DRIVER_OK = 4, S_FEATURES_OK = 8 };

static uint32_t rd(struct virtio_dev *d, int r) { return *(volatile uint32_t *)(d->base + r); }
static void wr(struct virtio_dev *d, int r, uint32_t v) { *(volatile uint32_t *)(d->base + r) = v; }

static void barrier(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }

bool virtio_find(uint32_t id, struct virtio_dev *d)
{
    for (int i = 0; i < VIRT_MMIO_COUNT; i++) {
        volatile uint8_t *b = (volatile uint8_t *)(VIRT_MMIO_BASE + (uintptr_t)i * VIRT_MMIO_STRIDE);
        if (*(volatile uint32_t *)b != 0x74726976)          /* "virt" */
            continue;
        if (*(volatile uint32_t *)(b + R_DEVICE) != id)
            continue;
        memset(d, 0, sizeof *d);
        d->base = b;
        d->device_id = id;
        if (rd(d, R_VERSION) != 2) {
            kprintf("virtio: device %u at slot %d is legacy (use -global virtio-mmio.force-legacy=false)\n", id, i);
            return false;
        }
        return true;
    }
    return false;
}

volatile uint8_t *virtio_config(struct virtio_dev *d) { return d->base + R_CONFIG; }

static void set64(struct virtio_dev *d, int r, uint64_t v)
{
    wr(d, r, (uint32_t)v);
    wr(d, r + 4, (uint32_t)(v >> 32));
}

bool virtio_start(struct virtio_dev *d, uint64_t want, int nq, uint16_t qsize)
{
    wr(d, R_STATUS, 0);
    while (rd(d, R_STATUS))
        ;
    wr(d, R_STATUS, S_ACK);
    wr(d, R_STATUS, S_ACK | S_DRIVER);
    wr(d, R_DEV_FEAT_SEL, 0);
    uint64_t have = rd(d, R_DEV_FEAT);
    wr(d, R_DEV_FEAT_SEL, 1);
    have |= (uint64_t)rd(d, R_DEV_FEAT) << 32;
    uint64_t use = have & want;
    if (!(use >> 32 & 1)) {
        kprintf("virtio: device %u lacks VERSION_1\n", d->device_id);
        return false;
    }
    wr(d, R_DRV_FEAT_SEL, 0);
    wr(d, R_DRV_FEAT, (uint32_t)use);
    wr(d, R_DRV_FEAT_SEL, 1);
    wr(d, R_DRV_FEAT, (uint32_t)(use >> 32));
    wr(d, R_STATUS, S_ACK | S_DRIVER | S_FEATURES_OK);
    if (!(rd(d, R_STATUS) & S_FEATURES_OK))
        return false;
    for (int i = 0; i < nq; i++) {
        wr(d, R_QSEL, (uint32_t)i);
        uint32_t max = rd(d, R_QMAX);
        uint16_t n = qsize <= max ? qsize : (uint16_t)max;
        if (!n)
            return false;
        struct virtq *q = &d->q[i];
        q->size = n;
        q->desc = dma_alloc(sizeof *q->desc * n, 16);
        q->avail = dma_alloc(4 + 2u * n + 2, 2);
        q->used = dma_alloc(4 + 8u * n + 2, 4);
        q->cookie = kzalloc(sizeof(void *) * n);
        if (!q->desc || !q->avail || !q->used || !q->cookie)
            return false;
        for (uint16_t k = 0; k < n; k++)
            q->desc[k].next = (uint16_t)(k + 1);
        q->free_head = 0;
        q->nfree = n;
        wr(d, R_QNUM, n);
        set64(d, R_QDESC, (uintptr_t)q->desc);
        set64(d, R_QAVAIL, (uintptr_t)q->avail);
        set64(d, R_QUSED, (uintptr_t)q->used);
        wr(d, R_QREADY, 1);
    }
    wr(d, R_STATUS, S_ACK | S_DRIVER | S_FEATURES_OK | S_DRIVER_OK);
    return true;
}

int virtq_add(struct virtio_dev *d, int qi, void *const *bufs, const uint32_t *lens, int nout, int nin,
              void *cookie)
{
    struct virtq *q = &d->q[qi];
    int n = nout + nin;
    if (n < 1 || q->nfree < n)
        return -1;
    uint16_t head = q->free_head, idx = head, last = head;
    for (int i = 0; i < n; i++) {
        struct virtq_desc *x = &q->desc[idx];
        x->addr = (uintptr_t)bufs[i];
        x->len = lens[i];
        x->flags = (uint16_t)((i >= nout ? VIRTQ_DESC_F_WRITE : 0) | (i + 1 < n ? VIRTQ_DESC_F_NEXT : 0));
        last = idx;
        idx = x->next;
    }
    q->free_head = q->desc[last].next;
    q->nfree = (uint16_t)(q->nfree - n);
    q->cookie[head] = cookie;
    uint16_t ai = q->avail[1];
    q->avail[2 + ai % q->size] = head;
    barrier();
    q->avail[1] = (uint16_t)(ai + 1);
    barrier();
    return 0;
}

void virtq_kick(struct virtio_dev *d, int qi)
{
    barrier();
    wr(d, R_QNOTIFY, (uint32_t)qi);
}

void *virtq_get(struct virtio_dev *d, int qi, uint32_t *len)
{
    struct virtq *q = &d->q[qi];
    barrier();
    uint16_t uidx = *(volatile uint16_t *)(q->used + 2);
    if (uidx == q->last_used)
        return NULL;
    volatile uint8_t *e = q->used + 4 + 8u * (q->last_used % q->size);
    uint32_t id = *(volatile uint32_t *)e;
    if (len)
        *len = *(volatile uint32_t *)(e + 4);
    q->last_used++;
    void *c = q->cookie[id];
    /* free the chain */
    uint16_t idx = (uint16_t)id, n = 1;
    while (q->desc[idx].flags & VIRTQ_DESC_F_NEXT) {
        idx = q->desc[idx].next;
        n++;
    }
    q->desc[idx].next = q->free_head;
    q->free_head = (uint16_t)id;
    q->nfree = (uint16_t)(q->nfree + n);
    wr(d, R_INT_ACK, rd(d, R_INT_STATUS));
    return c;
}
