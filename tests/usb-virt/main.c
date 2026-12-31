/* USB stack test on QEMU virt: find the qemu-xhci PCI device through the
 * generic ECAM host bridge, map its registers, run the real xHCI driver,
 * USB core and HID code, and print every event for run.py to check. */
#include "types.h"
#include "kprintf.h"
#include "timer.h"
#include "usb.h"
#include "blockdev.h"
#include "gamepad.h"
#include "drivers/xhci.h"

#define ECAM     0x3f000000ul    /* virt, highmem=off */
#define MMIO_WIN 0x10000000ul

static volatile uint32_t *cfg(int dev, int reg)
{
    return (volatile uint32_t *)(ECAM + ((uintptr_t)dev << 15) + (uintptr_t)reg);
}

/* Mass storage: run.py's disk image has "NF-BLOCK <n>" at the start of
 * every 512-byte block. */
static struct blockdev *disk, *untested;

void storage_usb_attach(struct blockdev *d)
{
    kprintf("MSC-ATTACH %s %lu %s\n", d->name, d->nblocks, d->writable ? "rw" : "ro");
    disk = untested = d;
}

void storage_usb_detach(struct blockdev *d)
{
    kprintf("MSC-DETACH %s\n", d->name);
    if (disk == d)
        disk = NULL;
    uint8_t b[512];
    kprintf("MSC-AFTER-GONE %d\n", d->read(d, 0, 1, b));
    d->release(d);
}

static uint64_t tag_of(const uint8_t *b)
{
    if (memcmp(b, "NF-BLOCK ", 9))
        return ~0ull;
    uint64_t n = 0;
    for (int i = 9; b[i] >= '0' && b[i] <= '9'; i++)
        n = n * 10 + (uint64_t)(b[i] - '0');
    return n;
}

static void test_disk(struct blockdev *d)
{
    static uint8_t buf[300 * 512];
    int bad = 0;
    uint64_t last = d->nblocks - 1, probes[] = { 0, 1, 127, 128, last };
    for (int i = 0; i < 5; i++) {
        int r = d->read(d, probes[i], 1, buf);
        if (r || tag_of(buf) != probes[i]) {
            kprintf("MSC read of block %lu: %d, tag %lu\n", probes[i], r, tag_of(buf));
            bad++;
        }
    }
    /* 300 blocks: three commands (128 + 128 + 44) */
    int r = d->read(d, 1000, 300, buf);
    for (int i = 0; !r && i < 300; i++)
        if (tag_of(buf + i * 512) != 1000u + (uint64_t)i)
            bad++;
    kprintf("MSC-READ %s %s\n", d->name, r || bad ? "FAILED" : "ok");
    memset(buf, 0, 512);
    memcpy(buf, "NF-WRITTEN by usb-virt", 22);
    r = d->write(d, 5, 1, buf);
    if (r) {
        kprintf("MSC-WRITE %s refused %d\n", d->name, r);
        return;
    }
    memset(buf, 0, 512);
    r = d->read(d, 5, 1, buf);
    kprintf("MSC-WRITE %s %s\n", d->name, !r && !memcmp(buf, "NF-WRITTEN", 10) ? "ok" : "FAILED");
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
    static struct pad_map map;                  /* A Space, B click, the pad WASD, the left stick the pointer; the second one's A is 2 */
    map.act[0][PB_A] = 0x2c, map.act[0][PB_B] = PA_CLICK, map.act[0][PB_GUIDE] = 0x29, map.act[0][PB_LUP] = PA_POINTER;
    map.act[0][PB_UP] = 0x1a, map.act[0][PB_DOWN] = 0x16, map.act[0][PB_LEFT] = 0x04, map.act[0][PB_RIGHT] = 0x07;
    map.act[1][PB_A] = 0x1f;
    gamepad_use(&map);
    usb_host_start(x);
    kprintf("USB-READY\n");
    for (;;) {
        usb_host_poll();
        static bool shook;                      /* down on the direction pad: shake a little */
        struct pad_info pads[PADS];
        bool now = false;
        gamepad_get(pads);
        for (int i = 0; i < PADS; i++)
            now |= pads[i].here && pads[i].now.buttons >> PB_DOWN & 1;
        if (now && !shook)
            gamepad_rumble(200, 100, 120);
        shook = now;
        if (untested) {
            struct blockdev *d = untested;
            untested = NULL;
            test_disk(d);
        }
        delay_us(2000);
    }
}
