/* Stand-ins for the kernel services the USB stack uses, on QEMU "virt"
 * with the MMU off (all RAM accesses uncached, so DMA is coherent). */
#include "types.h"
#include "dma.h"
#include "events.h"
#include "heap.h"
#include "kprintf.h"
#include "spinlock.h"
#include "timer.h"
#include "uart.h"

#define PL011 0x09000000ul

void uart_putc(char c)
{
    if (c == '\n')
        uart_putc('\r');
    while (*(volatile uint32_t *)(PL011 + 0x18) & (1 << 5))
        ;
    *(volatile uint32_t *)PL011 = (uint8_t)c;
}

bool mmu_enabled(void) { return false; }
void spin_lock(spinlock_t *l) { (void)l; }
void spin_unlock(spinlock_t *l) { (void)l; }

uint64_t timer_us(void)
{
    uint64_t c, f;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(c));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    return c / (f / 1000000);
}

void delay_us(uint64_t us)
{
    /* "yield" lets QEMU's TCG leave the CPU loop; without it, QEMU's
     * main loop (monitor, serial, device_add) can stall behind a guest
     * that busy-waits forever. */
    uint64_t end = timer_us() + us;
    while (timer_us() < end)
        __asm__ volatile("yield");
}

/* Bump allocators: plenty for a test run. */
static uint8_t heap[4 << 20] __attribute__((aligned(16)));
static size_t heap_used;
__attribute__((weak)) void *kmalloc(size_t n)
{
    n = (n + 15) & ~(size_t)15;
    if (heap_used + n > sizeof heap)
        return NULL;
    void *p = heap + heap_used;
    heap_used += n;
    return p;
}
__attribute__((weak)) void *kzalloc(size_t n)
{
    void *p = kmalloc(n);
    if (p)
        memset(p, 0, n);
    return p;
}
__attribute__((weak)) void kfree(void *p) { (void)p; }

static uint8_t dma_pool[2 << 20] __attribute__((aligned(4096)));
static size_t dma_off;
void *dma_alloc(size_t size, size_t align)
{
    size_t off = (dma_off + align - 1) & ~(align - 1);
    if (off + size > sizeof dma_pool)
        return NULL;
    dma_off = off + size;
    memset(dma_pool + off, 0, size);
    return dma_pool + off;
}

bool event_post(uint16_t what, uint32_t message)
{
    kprintf("EV %u %08x\n", what, message);
    return true;
}
bool event_post_move(int dx, int dy) { return event_post(EV_MOUSE_MOVED, (uint16_t)dx | (uint32_t)(uint16_t)dy << 16); }
void pointer_moved(int *dx, int *dy) { (void)dx; (void)dy; }        /* no speed-up: the test adds up counts */
void pointer_unmoved(void) { }
void pointer_led(int dx, int dy) { (void)dx; (void)dy; }

void harness_fault(uint64_t kind, uint64_t esr, uint64_t elr, uint64_t far)
{
    kprintf("EXCEPTION kind %lu ESR 0x%lx ELR 0x%lx FAR 0x%lx\n", kind, esr, elr, far);
    for (;;)
        __asm__ volatile("wfe");
}

/* Single-threaded: the USB lock and block device locks are no-ops. */
#include "mutex.h"
void mutex_lock(mutex_t *m) { (void)m; }
void mutex_unlock(mutex_t *m) { (void)m; }
