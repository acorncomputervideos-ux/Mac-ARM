/*
 * Kernel heap. Small objects (<= 2 KiB incl. header) come from per-size-class
 * slabs carved out of single pages; larger ones get whole pages. Every block
 * has a 16-byte header so kfree() needs no size and can detect misuse.
 *
 * This is the *kernel* allocator. The Mac Memory Manager (zones, handles,
 * master pointers, purging) is a separate component built on top of it in
 * milestone 6.
 */
#include "heap.h"
#include "pmm.h"
#include "panic.h"
#include "kprintf.h"
#include "spinlock.h"

static spinlock_t heap_lock = SPINLOCK_INIT("heap");

#define HDR_SIZE    16
#define MAGIC_USED  0x4b4d414c   /* 'KMAL' */
#define MAGIC_FREE  0x46524545   /* 'FREE' */
#define CLASS_LARGE 0xff
#define NCLASSES    7            /* 32, 64, ... 2048 bytes per chunk */

struct hdr {
    uint32_t magic;
    uint32_t cls;
    uint64_t pages;              /* large blocks only */
};

struct free_chunk { struct free_chunk *next; };

static struct free_chunk *free_list[NCLASSES];
static size_t in_use;

static size_t class_size(int c) { return 32ul << c; }

static int size_class(size_t total)
{
    for (int c = 0; c < NCLASSES; c++)
        if (total <= class_size(c))
            return c;
    return -1;
}

static bool refill(int c)
{
    uint64_t page = pmm_alloc(1);
    if (!page)
        return false;
    size_t sz = class_size(c);
    for (size_t off = 0; off + sz <= PAGE_SIZE; off += sz) {
        struct hdr *h = (struct hdr *)(uintptr_t)(page + off);
        h->magic = MAGIC_FREE;
        h->cls = (uint32_t)c;
        struct free_chunk *fc = (struct free_chunk *)((uint8_t *)h + HDR_SIZE);
        fc->next = free_list[c];
        free_list[c] = fc;
    }
    return true;
}

void heap_init(void)
{
    for (int c = 0; c < NCLASSES; c++)
        free_list[c] = NULL;
    in_use = 0;
}

void *kmalloc(size_t n)
{
    size_t total = n + HDR_SIZE;
    int c = size_class(total);
    struct hdr *h;

    if (c >= 0) {
        spin_lock(&heap_lock);
        if (!free_list[c] && !refill(c)) {
            spin_unlock(&heap_lock);
            return NULL;
        }
        struct free_chunk *fc = free_list[c];
        free_list[c] = fc->next;
        h = (struct hdr *)((uint8_t *)fc - HDR_SIZE);
        if (h->magic != MAGIC_FREE)
            panic("kmalloc: heap corruption at %p", (void *)h);
        __atomic_fetch_add(&in_use, class_size(c), __ATOMIC_RELAXED);
        h->magic = MAGIC_USED;
        spin_unlock(&heap_lock);
        return (uint8_t *)h + HDR_SIZE;
    } else {
        size_t pages = (total + PAGE_SIZE - 1) / PAGE_SIZE;
        uint64_t phys = pmm_alloc(pages);
        if (!phys)
            return NULL;
        h = (struct hdr *)(uintptr_t)phys;
        h->cls = CLASS_LARGE;
        h->pages = pages;
        __atomic_fetch_add(&in_use, pages * PAGE_SIZE, __ATOMIC_RELAXED);
    }
    h->magic = MAGIC_USED;
    return (uint8_t *)h + HDR_SIZE;
}

void *kzalloc(size_t n)
{
    void *p = kmalloc(n);
    if (p)
        memset(p, 0, n);
    return p;
}

void kfree(void *p)
{
    if (!p)
        return;
    struct hdr *h = (struct hdr *)((uint8_t *)p - HDR_SIZE);
    if (h->magic == MAGIC_FREE)
        panic("kfree: double free of %p", p);
    if (h->magic != MAGIC_USED)
        panic("kfree: bad pointer %p", p);

    if (h->cls == CLASS_LARGE) {
        __atomic_fetch_sub(&in_use, h->pages * PAGE_SIZE, __ATOMIC_RELAXED);
        h->magic = MAGIC_FREE;
        pmm_free((uintptr_t)h, h->pages);
        return;
    }
    if (h->cls >= NCLASSES)
        panic("kfree: corrupt header at %p", (void *)h);
    spin_lock(&heap_lock);
    h->magic = MAGIC_FREE;
    __atomic_fetch_sub(&in_use, class_size((int)h->cls), __ATOMIC_RELAXED);
    struct free_chunk *fc = p;
    fc->next = free_list[h->cls];
    free_list[h->cls] = fc;
    spin_unlock(&heap_lock);
}

size_t heap_bytes_in_use(void) { return __atomic_load_n(&in_use, __ATOMIC_RELAXED); }
