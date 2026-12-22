/* File sharing on QEMU virt (original code): src/net/share.c over the real
 * TCP/IP stack and FAT, with the card image QEMU put in memory at
 * 0x44000000. tests/host/test_share.py starts it and is the visitor. */
#include "types.h"
#include "blockdev.h"
#include "cache.h"
#include "kprintf.h"
#include "net.h"
#include "rng.h"
#include "share.h"
#include "timer.h"
#include "vfs.h"

struct netif *virtio_net_start(void);
int virtio_net_poll(void);
int virtio_net_drop_rx(const uint8_t *f, size_t len) { (void)f; (void)len; return 0; }

/* A heap that gives back: blocks of 32 bytes to 4 MB, by powers of two. */
struct blk { struct blk *next; uint64_t k; };
static struct blk *spare[24];
static uint8_t *top = (uint8_t *)0x48000000;
void *kmalloc(size_t n)
{
    unsigned k = 1;
    while ((16ul << k) < n + sizeof(struct blk))
        k++;
    if (k >= 24)
        return NULL;
    struct blk *b = spare[k];
    if (b) {
        spare[k] = b->next;
    } else {
        if (top + (16ul << k) > (uint8_t *)0x50000000)
            return NULL;
        b = (struct blk *)top;
        top += 16ul << k;
    }
    b->k = k;
    return b + 1;
}
void *kzalloc(size_t n) { void *p = kmalloc(n); if (p) memset(p, 0, n); return p; }
void kfree(void *p)
{
    if (!p)
        return;
    struct blk *b = (struct blk *)p - 1;
    b->next = spare[b->k];
    spare[b->k] = b;
}

#define CARD ((uint8_t *)0x44000000)
int blk_read(struct blockdev *d, uint64_t lba, uint32_t n, void *b) { memcpy(b, CARD + (d->offset + lba) * 512, n * 512ul); return 0; }
int blk_write(struct blockdev *d, uint64_t lba, uint32_t n, const void *b) { memcpy(CARD + (d->offset + lba) * 512, b, n * 512ul); return 0; }
struct blockdev *blockdev_root(struct blockdev *d) { return d; }
struct blockdev *blockdev_get(int i) { (void)i; return NULL; }
int blockdev_count(void) { return 0; }
void blockdev_unregister(struct blockdev *d) { (void)d; }
struct blockdev *blockdev_partition(struct blockdev *d, const char *n, uint64_t f, uint64_t c) { (void)d; (void)n; (void)f; (void)c; return NULL; }
void bcache_forget(struct blockdev *d) { (void)d; }
bool rng_bytes(void *out, size_t n)
{
    for (size_t i = 0; i < n; i++)      /* a test's: anyone could guess these */
        ((uint8_t *)out)[i] = (uint8_t)(timer_us() * 167 >> 3);
    return true;
}

int main(void)
{
    static struct blockdev part = { .name = "p1", .writable = true };
    part.offset = CARD[454] | (uint32_t)CARD[455] << 8 | (uint32_t)CARD[456] << 16;
    part.nblocks = CARD[458] | (uint32_t)CARD[459] << 8 | (uint32_t)CARD[460] << 16;
    if (vfs_mount_fat(&part) < 0) {
        kprintf("no card\n");
        return 0;
    }
    net_platform.now_us = timer_us;
    struct netif *nif = virtio_net_start();
    if (!nif) {
        kprintf("no virtio-net\n");
        return 0;
    }
    net_attach(nif);
    share_configure(true, "fern-1234-lark");
    for (;;) {
        virtio_net_poll();
        net_poll();
        share_poll();
    }
}
