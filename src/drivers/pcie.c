/*
 * BCM2711 PCIe root complex bring-up.
 *
 * Broadcom has published no programming manual for this block. The register
 * offsets and the order of the steps below are facts taken from reading the
 * GPL Linux driver (drivers/pci/controller/pcie-brcmstb.c) and the
 * GPL Circle bare-metal library (lib/bcmpciehostbridge.cpp); no code was
 * copied from either. It works on a real Pi 400 since 0.49.1, which set up
 * the VL805 only after the firmware has loaded its microcode (docs/USB.md).
 *
 * Address plan:
 *   outbound: ARM 0x6_0000_0000 (64 MB) -> PCI 0xf800_0000 (VL805 registers)
 *   inbound:  PCI 0..4 GB -> ARM 0..4 GB (DMA addresses == physical; the
 *             USB DMA pool lies below 1 GB, well inside it)
 */
#include "pcie.h"
#include "kprintf.h"
#include "timer.h"
#include "errors.h"

#define PCIE_BASE 0xFD500000ul

#define RC_CFG_VENDOR_SPECIFIC_REG1 0x0188
#define RC_CFG_PRIV1_ID_VAL3        0x043c
#define MISC_CTRL                   0x4008
#define  MISC_CTRL_SCB_ACCESS_EN    0x00001000
#define  MISC_CTRL_CFG_READ_UR_MODE 0x00002000
#define  MISC_CTRL_MAX_BURST_MASK   0x00300000
#define  MISC_CTRL_SCB0_SIZE_SHIFT  27
#define MISC_CPU_2_PCIE_WIN0_LO     0x400c
#define MISC_CPU_2_PCIE_WIN0_HI     0x4010
#define MISC_RC_BAR1_CONFIG_LO      0x402c
#define MISC_RC_BAR2_CONFIG_LO      0x4034
#define MISC_RC_BAR2_CONFIG_HI      0x4038
#define MISC_RC_BAR3_CONFIG_LO      0x403c
#define MISC_PCIE_STATUS            0x4068
#define  STATUS_PHYLINKUP           0x10
#define  STATUS_DL_ACTIVE           0x20
#define  STATUS_PORT_RC             0x80
#define MISC_WIN0_BASE_LIMIT        0x4070
#define MISC_WIN0_BASE_HI           0x4080
#define MISC_WIN0_LIMIT_HI          0x4084
#define MISC_HARD_DEBUG             0x4204
#define  HARD_DEBUG_CLKREQ_ENABLE   0x00000002
#define  HARD_DEBUG_SERDES_IDDQ     0x08000000
#define INTR2_CPU_BASE              0x4300
#define EXT_CFG_DATA                0x8000
#define EXT_CFG_INDEX               0x9000
#define RGR1_SW_INIT_1              0x9210
#define  SW_INIT_PERST              0x1
#define  SW_INIT_INIT               0x2

#define WINDOW_SIZE (64u << 20)

static inline uint32_t rd(uint32_t off) { return *(volatile uint32_t *)(PCIE_BASE + off); }
static inline void wr(uint32_t off, uint32_t v) { *(volatile uint32_t *)(PCIE_BASE + off) = v; }
static inline void rmw(uint32_t off, uint32_t clr, uint32_t set) { wr(off, (rd(off) & ~clr) | set); }

static bool link_up;

static volatile uint32_t *cfg_addr(int bus, int dev, int fn, int reg)
{
    reg &= 0xffc;
    if (bus == 0)                                /* the root port itself */
        return dev || fn ? NULL : (volatile uint32_t *)(PCIE_BASE + reg);
    if (!link_up)
        return NULL;
    wr(EXT_CFG_INDEX, (uint32_t)bus << 20 | (uint32_t)dev << 15 | (uint32_t)fn << 12);
    return (volatile uint32_t *)(PCIE_BASE + EXT_CFG_DATA + reg);
}

uint32_t pcie_cfg_read(int bus, int dev, int fn, int reg)
{
    volatile uint32_t *a = cfg_addr(bus, dev, fn, reg);
    return a ? *a : 0xffffffff;
}

void pcie_cfg_write(int bus, int dev, int fn, int reg, uint32_t v)
{
    volatile uint32_t *a = cfg_addr(bus, dev, fn, reg);
    if (a)
        *a = v;
}

int pcie_init(void)
{
    /* Hold the bridge and the endpoint (PERST#) in reset, power up the SerDes. */
    rmw(RGR1_SW_INIT_1, 0, SW_INIT_INIT | SW_INIT_PERST);
    delay_us(200);
    rmw(RGR1_SW_INIT_1, SW_INIT_INIT, 0);
    rmw(MISC_HARD_DEBUG, HARD_DEBUG_SERDES_IDDQ, 0);
    delay_us(200);

    /* SCB (system bus) access, unsupported requests read as all-ones,
     * 128-byte bursts, 4 GB inbound window (size code 17 = 2^(17+15)). */
    rmw(MISC_CTRL, MISC_CTRL_MAX_BURST_MASK | 0x1fu << MISC_CTRL_SCB0_SIZE_SHIFT,
        MISC_CTRL_SCB_ACCESS_EN | MISC_CTRL_CFG_READ_UR_MODE | 17u << MISC_CTRL_SCB0_SIZE_SHIFT);

    /* Inbound: PCI 0..4 GB -> ARM 0..4 GB through RC BAR2; BAR1/BAR3 off. */
    wr(MISC_RC_BAR2_CONFIG_LO, 0x11);            /* offset 0, size code 0x11 = 4 GB */
    wr(MISC_RC_BAR2_CONFIG_HI, 0);
    rmw(MISC_RC_BAR1_CONFIG_LO, 0x1f, 0);
    rmw(MISC_RC_BAR3_CONFIG_LO, 0x1f, 0);

    /* No PCIe interrupts yet: mask and clear them all. */
    wr(INTR2_CPU_BASE + 0x08, 0xffffffff);       /* CLR */
    wr(INTR2_CPU_BASE + 0x10, 0xffffffff);       /* MASK_SET */

    /* Release PERST# and wait for the link (the spec wants >= 100 ms). */
    rmw(RGR1_SW_INIT_1, SW_INIT_PERST, 0);
    delay_us(100000);
    uint32_t st = 0;
    for (int i = 0; i < 100; i++) {
        st = rd(MISC_PCIE_STATUS);
        if ((st & (STATUS_PHYLINKUP | STATUS_DL_ACTIVE)) == (STATUS_PHYLINKUP | STATUS_DL_ACTIVE))
            break;
        delay_us(1000);
    }
    if ((st & (STATUS_PHYLINKUP | STATUS_DL_ACTIVE)) != (STATUS_PHYLINKUP | STATUS_DL_ACTIVE)) {
        kprintf("pcie: link down (status 0x%08x)\n", st);
        return E_TIMEOUT;
    }
    if (!(st & STATUS_PORT_RC)) {
        kprintf("pcie: controller is not in root complex mode (status 0x%08x)\n", st);
        return E_NODEV;
    }

    /* Outbound window: ARM 0x6_0000_0000 -> PCI 0xf800_0000, 64 MB. */
    uint64_t cpu = PCIE_CPU_WINDOW;
    uint32_t base_mb = (uint32_t)(cpu >> 20), limit_mb = (uint32_t)((cpu + WINDOW_SIZE - 1) >> 20);
    wr(MISC_CPU_2_PCIE_WIN0_LO, PCIE_BUS_WINDOW);
    wr(MISC_CPU_2_PCIE_WIN0_HI, 0);
    wr(MISC_WIN0_BASE_LIMIT, (base_mb & 0xfff) << 4 | (limit_mb & 0xfff) << 20);
    wr(MISC_WIN0_BASE_HI, base_mb >> 12);
    wr(MISC_WIN0_LIMIT_HI, limit_mb >> 12);

    /* Present the root port as a PCI-PCI bridge; little-endian on the bus. */
    rmw(RC_CFG_PRIV1_ID_VAL3, 0xffffff, 0x060400);
    rmw(RC_CFG_VENDOR_SPECIFIC_REG1, 0xc, 0);

    link_up = true;
    uint32_t lnk = rd(0x00ac + 0x10) >> 16;      /* PCIe cap Link Status (cap at 0xac) */
    kprintf("pcie: link up, gen %u x%u\n", lnk & 0xf, (lnk >> 4) & 0x3f);

    /* Root bridge: bus 0 -> 1, forward the memory window, enable it. */
    pcie_cfg_write(0, 0, 0, 0x18, 0x00010100);   /* subordinate 1, secondary 1, primary 0 */
    uint32_t w = PCIE_BUS_WINDOW >> 16;
    pcie_cfg_write(0, 0, 0, 0x20, w | w << 16);  /* memory base/limit: 0xf800_0000..0xf80f_ffff */
    pcie_cfg_write(0, 0, 0, 0x24, 0x0000fff0);   /* prefetchable window off */
    pcie_cfg_write(0, 0, 0, 0x04, pcie_cfg_read(0, 0, 0, 0x04) | 0x0146); /* MEM|MASTER|PARITY|SERR */
    return 0;
}

bool pcie_find_xhci(void)
{
    uint32_t id = pcie_cfg_read(1, 0, 0, 0x00);
    uint32_t cls = pcie_cfg_read(1, 0, 0, 0x08) >> 8;
    if (id == 0xffffffff || id == 0) {
        kprintf("pcie: nothing at 01:00.0\n");
        return false;
    }
    kprintf("pcie: 01:00.0 %04x:%04x class %06x%s\n", id & 0xffff, id >> 16, cls,
            id == 0x34831106 ? " (VIA VL805)" : "");
    if (cls != 0x0c0330) {
        kprintf("pcie: 01:00.0 is not an xHCI controller\n");
        return false;
    }
    return true;
}

uintptr_t pcie_enable_xhci(void)
{
    pcie_cfg_write(1, 0, 0, 0x10, PCIE_BUS_WINDOW);   /* BAR0, 64-bit */
    pcie_cfg_write(1, 0, 0, 0x14, 0);
    pcie_cfg_write(1, 0, 0, 0x04, pcie_cfg_read(1, 0, 0, 0x04) | 0x0006);   /* MEM | MASTER */
    uint32_t bar = pcie_cfg_read(1, 0, 0, 0x10), cmd = pcie_cfg_read(1, 0, 0, 0x04);
    kprintf("pcie: 01:00.0 BAR0 0x%08x, command 0x%04x\n", bar, cmd & 0xffff);
    if ((bar & ~0xfu) != PCIE_BUS_WINDOW || !(cmd & 2)) {
        kprintf("pcie: 01:00.0 did not take its address\n");
        return 0;
    }
    return (uintptr_t)PCIE_CPU_WINDOW;
}
