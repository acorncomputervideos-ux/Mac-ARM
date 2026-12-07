/* Physical page allocator: one bit per 4 KiB page up to MAX_PHYS.
 * Simple first-fit with a moving hint. Not yet SMP-safe (milestone 2). */
#include "pmm.h"
#include "board.h"
#include "kprintf.h"
#include "panic.h"
#include "spinlock.h"

static spinlock_t pmm_lock = SPINLOCK_INIT("pmm");

#define NPAGES (MAX_PHYS / PAGE_SIZE)
static uint64_t bitmap[NPAGES / 64];       /* 1 = used / not RAM */
static size_t free_pages, total_pages, hint;

extern char __kernel_start[], __kernel_end[];

static inline bool used(size_t p)  { return bitmap[p >> 6] & (1ull << (p & 63)); }
static inline void set(size_t p)   { bitmap[p >> 6] |= 1ull << (p & 63); }
static inline void clear(size_t p) { bitmap[p >> 6] &= ~(1ull << (p & 63)); }

static void mark(uint64_t base, uint64_t size, bool use)
{
    uint64_t first = base >> PAGE_SHIFT;
    uint64_t last = (base + size + PAGE_SIZE - 1) >> PAGE_SHIFT;
    if (!use) {                      /* only whole pages become free */
        first = (base + PAGE_SIZE - 1) >> PAGE_SHIFT;
        last = (base + size) >> PAGE_SHIFT;
    }
    for (uint64_t p = first; p < last && p < NPAGES; p++) {
        if (use && !used(p)) { set(p); free_pages--; }
        else if (!use && used(p)) { clear(p); free_pages++; }
    }
}

void pmm_reserve(uint64_t base, uint64_t size)
{
    spin_lock(&pmm_lock);
    mark(base, size, true);
    spin_unlock(&pmm_lock);
}

void pmm_init(void)
{
    for (size_t i = 0; i < ARRAY_SIZE(bitmap); i++)
        bitmap[i] = ~0ull;
    free_pages = 0;

    for (int i = 0; i < memmap.nram; i++)
        mark(memmap.ram[i].base, memmap.ram[i].size, false);
    total_pages = free_pages;

    pmm_reserve(0, 0x80000);                            /* spin table, armstub, low RAM */
    pmm_reserve((uintptr_t)__kernel_start, (uintptr_t)__kernel_end - (uintptr_t)__kernel_start);
    if (memmap.dtb_size)
        pmm_reserve(memmap.dtb_base, memmap.dtb_size);
    for (int i = 0; i < memmap.nreserved; i++)
        pmm_reserve(memmap.reserved[i].base, memmap.reserved[i].size);
    if (board.vc_mem_size)
        pmm_reserve(board.vc_mem_base, board.vc_mem_size);

    hint = 0;
    kprintf("pmm: %lu MB managed, %lu MB free\n",
            (uint64_t)(total_pages >> 8), (uint64_t)(free_pages >> 8));
}

static uint64_t alloc_locked(size_t n, uint64_t limit);

uint64_t pmm_alloc_below(size_t n, uint64_t limit)
{
    spin_lock(&pmm_lock);
    uint64_t r = alloc_locked(n, limit);
    spin_unlock(&pmm_lock);
    return r;
}

static uint64_t alloc_locked(size_t n, uint64_t limit)
{
    size_t maxp = MIN((size_t)(limit >> PAGE_SHIFT), (size_t)NPAGES);
    if (!n || n > free_pages)
        return 0;
    for (int pass = 0; pass < 2; pass++) {
        size_t p = pass ? 0 : hint, run = 0, start = 0;
        size_t stop = pass ? MIN(hint + n, maxp) : maxp;
        for (; p < stop; p++) {
            if (!(p & 63) && bitmap[p >> 6] == ~0ull) {   /* skip full words */
                run = 0;
                p += 63;
                continue;
            }
            if (used(p)) {
                run = 0;
                continue;
            }
            if (!run++)
                start = p;
            if (run == n) {
                for (size_t q = start; q < start + n; q++)
                    set(q);
                free_pages -= n;
                hint = start + n;
                return (uint64_t)start << PAGE_SHIFT;
            }
        }
    }
    return 0;
}

uint64_t pmm_alloc(size_t n) { return pmm_alloc_below(n, MAX_PHYS); }

void pmm_free(uint64_t phys, size_t n)
{
    size_t p = phys >> PAGE_SHIFT;
    if (phys & (PAGE_SIZE - 1))
        panic("pmm_free: unaligned address %lx", phys);
    spin_lock(&pmm_lock);
    for (size_t q = p; q < p + n; q++) {
        if (q >= NPAGES || !used(q))
            panic("pmm_free: page %lx not allocated", (uint64_t)q << PAGE_SHIFT);
        clear(q);
    }
    free_pages += n;
    if (p < hint)
        hint = p;
    spin_unlock(&pmm_lock);
}

size_t pmm_free_pages(void)  { return free_pages; }
size_t pmm_total_pages(void) { return total_pages; }
