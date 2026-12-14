#pragma once
/* BCM2711 PCIe root complex (Pi 4 / Pi 400). The only device behind it on
 * these boards is the VIA VL805 USB 3.0 xHCI controller at bus 1. */
#include "types.h"

#define PCIE_CPU_WINDOW 0x600000000ull   /* ARM address of the outbound window */
#define PCIE_BUS_WINDOW 0xf8000000u      /* ...and the PCI address it maps to  */

int  pcie_init(void);                    /* reset, link up, outbound/inbound windows */
uint32_t pcie_cfg_read(int bus, int dev, int fn, int reg);
void pcie_cfg_write(int bus, int dev, int fn, int reg, uint32_t v);

/* Is the xHCI controller at 01:00.0? Logs what is there. */
bool pcie_find_xhci(void);
/* Give it BAR0 = start of the window and enable memory decoding and bus
 * mastering, then read them back. Call it after the firmware has loaded
 * the VL805's microcode (that resets the chip, clearing them). Returns its
 * ARM address, or 0. */
uintptr_t pcie_enable_xhci(void);
