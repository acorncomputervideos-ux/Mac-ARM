#pragma once
/* BCM2711 PCIe root complex (Pi 4 / Pi 400). The only device behind it on
 * these boards is the VIA VL805 USB 3.0 xHCI controller at bus 1. */
#include "types.h"

#define PCIE_CPU_WINDOW 0x600000000ull   /* ARM address of the outbound window */
#define PCIE_BUS_WINDOW 0xf8000000u      /* ...and the PCI address it maps to  */

int  pcie_init(void);                    /* reset, link up, outbound/inbound windows */
uint32_t pcie_cfg_read(int bus, int dev, int fn, int reg);
void pcie_cfg_write(int bus, int dev, int fn, int reg, uint32_t v);

/* Find the xHCI controller on bus 1, give it BAR0 = start of the window and
 * enable memory decoding and bus mastering. Returns its ARM address, or 0. */
uintptr_t pcie_enable_xhci(void);
