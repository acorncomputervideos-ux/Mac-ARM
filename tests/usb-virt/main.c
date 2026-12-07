/* USB stack test on QEMU virt: find the qemu-xhci PCI device through the
 * generic ECAM host bridge, map its registers, run the real xHCI driver,
 * USB core and HID code, and print every event for run.py to check. */
#include "types.h"
#include "kprintf.h"
#include "timer.h"
#include "usb.h"
#include "drivers/xhci.h"

#define ECAM     0x3f000000ul    /* virt, highmem=off */
#define MMIO_WIN 0x10000000ul

static volatile uint32_t *cfg(int dev, int reg)
{
    return (volatile uint32_t *)(ECAM + ((uintptr_t)dev << 15) + (uintptr_t)reg);
}

int main(void)
{
    kprintf("\nusb-virt test harness\n");
    int found = -1;
    for (int dev = 0; dev < 32; dev++) {
        uint32_t id = *cfg(dev, 0);
        if (id == 0xffffffff)
            continue;
        uint32_t cls = *cfg(dev, 8) >> 8;
        kprintf("pci 00:%02x.0 %04x:%04x class %06x\n", dev, id & 0xffff, id >> 16, cls);
        if (cls == 0x0c0330)
            found = dev;
    }
    if (found < 0) {
        kprintf("no xHCI controller\n");
        return 1;
    }
    *cfg(found, 0x10) = (uint32_t)MMIO_WIN;     /* BAR0 (64-bit) */
    *cfg(found, 0x14) = 0;
    *cfg(found, 0x04) |= 0x6;                   /* memory space + bus master */

    struct xhci *x;
    if (xhci_init(&x, MMIO_WIN)) {
        kprintf("xhci init failed\n");
        return 1;
    }
    usb_host_start(x);
    kprintf("USB-READY\n");
    for (;;) {
        usb_host_poll();
        delay_us(2000);
    }
}
