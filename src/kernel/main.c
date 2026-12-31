/*
 * Ninefold kernel entry.
 *
 * Boot flow on core 0: start.S (EL2->EL1, stack, BSS) -> kernel_main:
 *   per-core data -> SoC detection -> UART -> mailbox -> memory map (DTB) ->
 *   MMU + caches -> page allocator -> heap -> self-tests ->
 *   interrupt controller + timer tick -> framebuffer -> back buffer ->
 *   DMA pool -> UART interrupts -> cores 1-3 -> desktop, storage and USB
 *   threads -> scheduler.
 */
#include "loader.h"
#include "board.h"
#include "dma.h"
#include "fb.h"
#include "heap.h"
#include "irq.h"
#include "kprintf.h"
#include "memmap.h"
#include "memtest.h"
#include "mmu.h"
#include "panic.h"
#include "percpu.h"
#include "pmm.h"
#include "sched.h"
#include "smp.h"
#include "storage.h"
#include "timer.h"
#include "uart.h"
#include "usbhost.h"
#include "share.h"
#include "backup.h"
#include "nethost.h"
#include "audiohost.h"
#include "bthost.h"
#include "m68k/selftest.h"
#include "ppc/selftest.h"
#include "toolbox/toolbox.h"
#include "gfx/gfx.h"
#include "ui/bootscreen.h"
#include "drivers/v3d.h"
#include "ui/desktop.h"
#include "version.h"
#include "vfs.h"

/* Save what the kernel has printed to ninefold/log.txt on the card, once
 * start-up (Wi-Fi included) has had time to finish and again a minute
 * later, so a machine with no serial cable can still show how it went. */
static void save_log(void)
{
    char *buf = kmalloc(65536);
    if (!buf)
        return;
    /* A summary first, so the answer is in the first lines (and the
     * whole log after it). */
    static struct wifi_status ws;
    wifi_get_status(&ws);
    int h = ksnprintf(buf, 2048,
                      "Ninefold %s hardware summary (send this file if something doesn't work)\n"
                      "  Board:    %s, rev %x, %u MB, firmware %x\n"
                      "  Wi-Fi:    %s%s%s\n"
                      "  Network:  %s\n"
                      "  Sound:    %s\n"
                      "  3D:       %s\n"
                      "  USB:      %s\n"
                      "  Uptime:   %u s\n"
                      "----------------------------------------------------------------\n",
                      NINEFOLD_VERSION, board.model ? board.model : "?", board.revision, board.ram_mb,
                      board.fw_revision,
                      ws.present ? "running, " : (ws.note[0] ? ws.note : "not started"),
                      ws.present ? ws.chip : "", ws.present && ws.ssid[0] ? " (joined or joining a network)" : "",
                      net_status ? net_status : "?", audio_status ? audio_status : "?", v3d_status,
                      usb_status ? usb_status : "?", (unsigned)(timer_us() / 1000000));
    if (h < 0 || h > 2047)
        h = 0;
    size_t n = (size_t)h + klog_copy(buf + h, 65536 - (size_t)h);
    int r = vfs_write_file("/boot/ninefold/log.txt", buf, (uint32_t)n);
    kfree(buf);
    if (r)
        kprintf("log: not saved to the card (%d)\n", r);
}

/* The 3D chip is tried out once the card is there. Before that the card
 * gets a note, so that if the trial stops the machine, the next start
 * leaves the chip alone; a newer Ninefold tries again. */
#define TRIAL "/boot/ninefold/3d.txt"
static void v3d_thread(void *arg)
{
    (void)arg;
    if (board.soc == SOC_BCM2711) {
        while (storage.state == STORAGE_PROBING)
            thread_sleep_ms(200);
        thread_sleep_ms(3000);              /* the desktop first */
        static const char trying[] = "Trying the 3D chip, Ninefold " NINEFOLD_VERSION ". If this stays here, the trial stopped the machine; "
                                     "delete this file to have it tried again.\n";
        void *old = NULL;
        uint32_t len = 0;
        bool stopped = !vfs_read_file(TRIAL, &old, &len, 1024) && len == sizeof trying - 1 && !memcmp(old, trying, len);
        if (old)
            kfree(old);
        if (stopped) {
            v3d_status = "by the processor (trying the 3D chip stopped the last start; delete ninefold/3d.txt to try again)";
            kprintf("3d: %s\n", v3d_status);
            thread_exit();
        }
        vfs_write_file(TRIAL, trying, sizeof trying - 1);
        v3d_start();
        char s[200];
        int n = ksnprintf(s, sizeof s, "Ninefold " NINEFOLD_VERSION " draws 3D %s.\n", v3d_status);
        vfs_write_file(TRIAL, s, (uint32_t)MIN(n, (int)sizeof s - 1));
    } else {
        v3d_start();
    }
    thread_exit();
}

static void log_thread(void *arg)
{
    (void)arg;
    while (storage.state == STORAGE_PROBING)
        thread_sleep_ms(500);
    if (storage.state == STORAGE_READY) {
        thread_sleep_ms(25000);
        save_log();
        thread_sleep_ms(60000);
        save_log();
        /* and whenever joining a Wi-Fi network went well or badly, and
         * once after ten minutes */
        unsigned news = wifi_news();
        for (int i = 0, saves = 0; saves < 20; i++) {
            thread_sleep_ms(3000);
            if (wifi_news() != news || i == 200) {
                news = wifi_news();
                thread_sleep_ms(4000);          /* the network's address, too */
                save_log();
                saves++;
            }
        }
    }
    thread_exit();
}

extern char __kernel_start[], __kernel_end[];

static void ipi_handler(void *arg)
{
    /* Nothing to do: the IPI just wakes an idle core out of WFI so its
     * scheduler loop looks for runnable threads again. */
    (void)arg;
}

void kernel_main(uint64_t dtb, uint64_t boot_el)
{
    percpu_init(0);
    board_early_init();
    uart_init();
    loader_run(dtb);         /* returns unless a new kernel arrives on serial */

    kprintf("\n\nNinefold " NINEFOLD_VERSION " (milestone " NINEFOLD_MILESTONE ") - bare-metal AArch64\n");
    kprintf("kernel %p..%p, DTB pointer 0x%lx, entered at EL%u\n",
            __kernel_start, __kernel_end, dtb, (unsigned)boot_el);

    board_query();
    kprintf("board: %s (rev 0x%06x), %s @ %u MHz, %u MB RAM\n",
            board.model, board.revision, board.cpu_name,
            board.arm_clock_hz / 1000000, board.ram_mb);
    kprintf("mailbox: ARM 0x%08x+%u MB, GPU 0x%08x+%u MB, timer %lu Hz\n",
            board.arm_mem_base, board.arm_mem_size >> 20,
            board.vc_mem_base, board.vc_mem_size >> 20, timer_freq());

    v3d_clock_on();

    memmap_init(dtb);
    mmu_init();
    pmm_init();
    heap_init();
    if (!memtest_run())
        panic("memory self-test failed");
    m68k_selftest();
    ppc_selftest();
    toolbox_init();

    sched_init();
    irq_init();
    irq_init_cpu();
    timer_irq_init();
    irq_register(IRQ_IPI, ipi_handler, NULL);
    timer_tick_start();
    cpus[0].online = true;
    kprintf("irq: %s, %u Hz tick on core 0\n", irq_controller_name(), HZ);

    if (!fb_init(FB_WIDTH, FB_HEIGHT))
        panic("no framebuffer - check config.txt and the HDMI cable");
    if (strcmp(mmu_attr_name((uintptr_t)fb.pixels), "normal-NC") != 0) {
        kprintf("fb: outside GPU memory region, remapping as non-cacheable\n");
        mmu_map_noncacheable((uintptr_t)fb.pixels, fb.size);
    }
    if (!gfx_init_screen(toolbox_screen_buffer(fb.width * fb.height * 4)))
        kprintf("gfx: no memory for back buffer, drawing directly\n");
    bootscreen_begin();

    dma_init();
    uart_irq_init();
    bootscreen_step(20, "Starting the processors...");
    kprintf("smp: %d cores online\n", smp_start());
    bootscreen_part(BOOT_PART_CPU);
    bootscreen_step(35, "Starting USB and storage...");

    audio_start();                       /* the Sound Manager's hooks, before anything can beep */
    bootscreen_part(BOOT_PART_SOUND);
    if (!thread_create("desktop", desktop_thread, (void *)(uintptr_t)boot_el, 0))
        panic("cannot create desktop thread");
    storage_start();
    usb_start();
    bootscreen_part(BOOT_PART_USB);
    net_start();
    share_start();
    backup_start();
    bluetooth_start();
    bootscreen_part(BOOT_PART_NETWORK);
    thread_create("log", log_thread, NULL, -1);
    thread_create("3d", v3d_thread, NULL, 0);
    scheduler();
}
