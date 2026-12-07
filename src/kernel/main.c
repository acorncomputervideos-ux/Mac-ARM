/*
 * Ninefold kernel entry (milestone 0).
 *
 * Boot flow: start.S (EL2->EL1, stack, BSS) -> kernel_main ->
 *   board detection -> UART -> mailbox queries -> framebuffer -> desktop.
 */
#include "board.h"
#include "fb.h"
#include "kprintf.h"
#include "timer.h"
#include "uart.h"
#include "gfx/gfx.h"
#include "ui/desktop.h"

extern char __kernel_start[], __kernel_end[];

void kernel_main(uint64_t dtb, uint64_t boot_el)
{
    board_early_init();
    uart_init();

    kprintf("\n\nNinefold 0.1 (milestone 0) - bare-metal AArch64\n");
    kprintf("kernel %p..%p, DTB at 0x%lx, entered at EL%u\n",
            __kernel_start, __kernel_end, dtb, (unsigned)boot_el);

    board_query();
    kprintf("board: %s (rev 0x%06x), %s @ %u MHz, %u MB RAM\n",
            board.model, board.revision, board.cpu_name,
            board.arm_clock_hz / 1000000, board.ram_mb);
    kprintf("mem: ARM 0x%08x+%u MB, VC 0x%08x+%u MB, timer %lu Hz\n",
            board.arm_mem_base, board.arm_mem_size >> 20,
            board.vc_mem_base, board.vc_mem_size >> 20, timer_freq());

    if (!fb_init(FB_WIDTH, FB_HEIGHT)) {
        kprintf("FATAL: no framebuffer. Check config.txt and the HDMI cable.\n");
        for (;;)
            __asm__ volatile("wfe");
    }
    gfx_init_screen();
    desktop_init(boot_el);
    desktop_run();
}
