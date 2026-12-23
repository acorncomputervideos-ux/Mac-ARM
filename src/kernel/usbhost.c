/*
 * Kernel side of USB: bring up the Pi 4 / Pi 400 PCIe link, hand the VL805
 * a firmware reset, start the xHCI driver and run the (single-threaded) USB
 * stack from one thread pinned to core 0.
 *
 * The Pi 3 (and QEMU raspi3b) has a DWC2 OTG controller instead of xHCI;
 * there is no driver for it, so USB is simply unavailable there.
 */
#include "usbhost.h"
#include "board.h"
#include "dma.h"
#include "kprintf.h"
#include "mbox.h"
#include "sched.h"
#include "usb.h"
#include "drivers/pcie.h"
#include "drivers/xhci.h"

const char *usb_status = "starting";

static void usb_thread(void *arg)
{
    (void)arg;
    if (board.soc != SOC_BCM2711) {
        kprintf("usb: this board has a DWC2 controller (Pi 3), which has no driver; "
                "use the serial console\n");
        usb_status = "not supported on this board";
        thread_exit();
    }
    if (pcie_init()) {
        usb_status = "PCIe link failed";
        thread_exit();
    }
    if (!pcie_find_xhci()) {
        usb_status = "no USB controller";
        thread_exit();
    }
    /* The VL805 is reset by PCIe PERST#; the firmware must then reload its
     * microcode (from the EEPROM, or on the Pi 400 and later Pi 4s from the
     * boot EEPROM's copy) before the xHCI registers work. As Linux does, ask
     * first and set the chip up afterwards: the load resets the chip, which
     * clears its BAR and command register. The argument is the device's
     * PCI address, 01:00.0. The chip shows its firmware version at 0x50. */
    uint32_t a = 1u << 20, b = 0;
    if (!mbox_tag(TAG_NOTIFY_XHCI_RESET, &a, &b, 1))
        kprintf("usb: firmware did not acknowledge the VL805 reset (old firmware?)\n");
    uint32_t ver = 0;
    for (int i = 0; i < 500 && !ver; i++) {         /* a second or two */
        thread_sleep_ms(1);
        ver = pcie_cfg_read(1, 0, 0, 0x50);
    }
    kprintf("usb: VL805 firmware version %08x\n", ver);
    uintptr_t regs = pcie_enable_xhci();
    if (!regs) {
        usb_status = "USB controller did not start";
        thread_exit();
    }
    struct xhci *x;
    int r = xhci_init(&x, regs);
    if (r) {
        kprintf("usb: xHCI start failed (%d)\n", r);
        usb_status = "controller failed to start";
        thread_exit();
    }
    usb_host_start(x);
    usb_status = "running";
    for (;;) {
        usb_host_poll();
        thread_sleep_ms(1);                 /* until the next tick (HZ): soon enough for any mouse */
    }
}

void usb_start(void)
{
    struct thread *t = thread_create("usb", usb_thread, NULL, 0);
    if (t)
        thread_urgent(t);
    else
        kprintf("usb: cannot create thread\n");
}
