#include "dma.h"
#include "kprintf.h"
#include "mmu.h"
#include "pmm.h"
#include "spinlock.h"

#define POOL_SIZE (2u << 20)            /* one 2 MiB block */

static uint8_t *pool;
static size_t used;
static spinlock_t lock = SPINLOCK_INIT("dma");

void dma_init(void)
{
    /* 4 MiB below 1 GB, then the 2 MiB-aligned half inside it. */
    uint64_t p = pmm_alloc_below((2 * POOL_SIZE) / 4096, 1ull << 30);
    if (!p) {
        kprintf("dma: no memory for the DMA pool\n");
        return;
    }
    uint64_t a = (p + POOL_SIZE - 1) & ~(uint64_t)(POOL_SIZE - 1);
    if (a > p)
        pmm_free(p, (a - p) / 4096);
    if (a + POOL_SIZE < p + 2 * POOL_SIZE)
        pmm_free(a + POOL_SIZE, (p + 2 * POOL_SIZE - a - POOL_SIZE) / 4096);
    mmu_map_noncacheable(a, POOL_SIZE);
    pool = (uint8_t *)(uintptr_t)a;
    memset(pool, 0, POOL_SIZE);
    kprintf("dma: %u KB non-cacheable pool at 0x%lx\n", POOL_SIZE >> 10, a);
}

void *dma_alloc(size_t size, size_t align)
{
    if (!pool)
        return NULL;
    spin_lock(&lock);
    size_t off = (used + align - 1) & ~(align - 1);
    void *r = NULL;
    if (off + size <= POOL_SIZE) {
        r = pool + off;
        used = off + size;
    }
    spin_unlock(&lock);
    if (r)
        memset(r, 0, size);
    return r;
}

size_t dma_used(void) { return used; }
