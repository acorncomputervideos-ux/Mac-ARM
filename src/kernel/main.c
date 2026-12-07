/*
 * Ninefold kernel entry.
 *
 * Boot flow: start.S (EL2->EL1, stack, BSS) -> kernel_main:
 *   SoC detection -> UART -> mailbox queries -> memory map (DTB) ->
 *   MMU + caches -> page allocator -> heap -> self-test ->
 *   framebuffer -> back buffer -> desktop.
 */
#include "board.h"
#include "fb.h"
#include "heap.h"
#include "kprintf.h"
#include "memmap.h"
#include "memtest.h"
#include "mmu.h"
#include "panic.h"
#include "pmm.h"
#include "timer.h"
#include "uart.h"
#include "gfx/gfx.h"
#include "ui/desktop.h"

extern char __kernel_start[], __kernel_end[];

void kernel_main(uint64_t dtb, uint64_t boot_el)
{
    board_early_init();
    uart_init();

    kprintf("\n\nNinefold 0.2 (milestone 1) - bare-metal AArch64\n");
    kprintf("kernel %p..%p, DTB pointer 0x%lx, entered at EL%u\n",
            __kernel_start, __kernel_end, dtb, (unsigned)boot_el);

    board_query();
    kprintf("board: %s (rev 0x%06x), %s @ %u MHz, %u MB RAM\n",
            board.model, board.revision, board.cpu_name,
            board.arm_clock_hz / 1000000, board.ram_mb);
    kprintf("mailbox: ARM 0x%08x+%u MB, GPU 0x%08x+%u MB, timer %lu Hz\n",
            board.arm_mem_base, board.arm_mem_size >> 20,
            board.vc_mem_base, board.vc_mem_size >> 20, timer_freq());

    memmap_init(dtb);
    mmu_init();
    pmm_init();
    heap_init();
    if (!memtest_run())
        panic("memory self-test failed");

    if (!fb_init(FB_WIDTH, FB_HEIGHT))
        panic("no framebuffer - check config.txt and the HDMI cable");
    if (strcmp(mmu_attr_name((uintptr_t)fb.pixels), "normal-NC") != 0) {
        kprintf("fb: outside GPU memory region, remapping as non-cacheable\n");
        mmu_map_noncacheable((uintptr_t)fb.pixels, fb.size);
    }
    if (!gfx_init_screen())
        kprintf("gfx: no memory for back buffer, drawing directly\n");
    kprintf("gfx: back buffer %p, heap in use %lu KB, %lu MB free\n", screen.px,
            (uint64_t)(heap_bytes_in_use() >> 10), (uint64_t)(pmm_free_pages() >> 8));

    desktop_init(boot_el);
    desktop_run();
}
