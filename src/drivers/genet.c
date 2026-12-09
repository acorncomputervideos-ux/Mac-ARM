/*
 * BCM2711 GENET v5 Ethernet (Pi 4, Pi 400) with its BCM54213PE PHY,
 * polled, for the network stack. NOT YET TESTED ON HARDWARE: QEMU has no
 * model of GENET.
 *
 * Broadcom publishes no manual for GENET. The register offsets, bits and
 * the order of the steps below were taken from reading the GPL Linux
 * drivers (drivers/net/ethernet/broadcom/genet/, drivers/net/phy/
 * broadcom.c) and the GPL U-Boot driver (drivers/net/bcmgenet.c); no code
 * was copied. The offsets, ring set-up, transmit flags and PHY delay
 * bits were then checked line by line against U-Boot's bcmgenet.c and
 * Linux's bcmgenet.h, brcmphy.h, broadcom.c and bcm-phy-lib.c (v6.6).
 * The PHY registers 0-10 are the standard IEEE 802.3 clause 22 ones.
 *
 * Only the default queue (ring 16) is used, as U-Boot does: receive and
 * transmit each have 256 descriptors of 12 bytes inside the controller,
 * and the hardware's 16-bit producer and consumer counters (which cannot
 * be reset) pick the descriptor (counter mod 256). Receive
 * buffers start with 2 bytes of padding (RBUF_ALIGN_2B); there is no
 * 64-byte status block. The MAC is put in promiscuous mode and the stack
 * keeps the frames meant for it.
 */
#include "drivers/genet.h"
#include "dma.h"
#include "kprintf.h"
#include "mbox.h"
#include "timer.h"

#define GENET_BASE 0xFD580000ul

/* blocks */
#define SYS      0x0000
#define EXT      0x0080
#define INTRL2_0 0x0200
#define INTRL2_1 0x0240
#define RBUF     0x0300
#define UMAC     0x0800
#define RDMA     0x2000
#define TDMA     0x4000

#define SYS_REV_CTRL        (SYS + 0x00)
#define SYS_PORT_CTRL       (SYS + 0x04)
#define  PORT_MODE_EXT_GPHY 3
#define SYS_RBUF_FLUSH_CTRL (SYS + 0x08)
#define SYS_TBUF_FLUSH_CTRL (SYS + 0x0c)
#define EXT_RGMII_OOB_CTRL  (EXT + 0x0c)
#define  RGMII_LINK         (1u << 4)
#define  OOB_DISABLE        (1u << 5)
#define  RGMII_MODE_EN      (1u << 6)
#define  ID_MODE_DIS        (1u << 16)
#define INTRL2_CPU_CLEAR    0x08
#define INTRL2_CPU_MASK_SET 0x10
#define RBUF_CTRL           (RBUF + 0x00)
#define  RBUF_64B_EN        (1u << 0)
#define  RBUF_ALIGN_2B      (1u << 1)
#define RBUF_TBUF_SIZE_CTRL (RBUF + 0xb4)
#define UMAC_CMD            (UMAC + 0x008)
#define  CMD_TX_EN          (1u << 0)
#define  CMD_RX_EN          (1u << 1)
#define  CMD_SPEED_SHIFT    2
#define  CMD_SPEED_MASK     (3u << 2)
#define  CMD_PROMISC        (1u << 4)
#define  CMD_HD_EN          (1u << 10)
#define  CMD_SW_RESET       (1u << 13)
#define  CMD_LCL_LOOP_EN    (1u << 15)
#define UMAC_MAC0           (UMAC + 0x00c)
#define UMAC_MAC1           (UMAC + 0x010)
#define UMAC_MAX_FRAME_LEN  (UMAC + 0x014)
#define UMAC_TX_FLUSH       (UMAC + 0x334)
#define UMAC_MIB_CTRL       (UMAC + 0x580)
#define  MIB_RESET_RX       (1u << 0)
#define  MIB_RESET_RUNT     (1u << 1)
#define  MIB_RESET_TX       (1u << 2)
#define UMAC_MDIO_CMD       (UMAC + 0x614)
#define  MDIO_START_BUSY    (1u << 29)
#define  MDIO_READ_FAIL     (1u << 28)
#define  MDIO_RD            (2u << 26)
#define  MDIO_WR            (1u << 26)
#define  MDIO_PMD_SHIFT     21
#define  MDIO_REG_SHIFT     16
#define UMAC_MDF_CTRL       (UMAC + 0x650)

/* DMA: 256 descriptors of 12 bytes, then 17 rings of registers (0x40
 * each), then the DMA control registers. */
#define DESCS        256
#define DESC_SIZE    12
#define RING_REGS    (DESCS * DESC_SIZE)            /* 0xc00 */
#define RING         16                             /* the default queue */
#define RING_OFF     (RING_REGS + RING * 0x40)      /* 0x1000 */
#define DMA_CTRL_OFF (RING_REGS + 17 * 0x40)        /* 0x1040 */
#define DMA_RING_CFG     0x00
#define DMA_CTRL         0x04
#define  DMA_EN          (1u << 0)
#define  DMA_RING_EN     (1u << (RING + 1))
#define DMA_STATUS       0x08
#define  DMA_DISABLED    (1u << 0)
#define DMA_SCB_BURST_SIZE 0x0c
/* ring registers (receive / transmit names where they differ) */
#define RDMA_WRITE_PTR   0x00
#define TDMA_READ_PTR    0x00
#define RDMA_PROD_INDEX  0x08
#define TDMA_CONS_INDEX  0x08
#define RDMA_CONS_INDEX  0x0c
#define TDMA_PROD_INDEX  0x0c
#define DMA_RING_BUF_SIZE 0x10
#define DMA_START_ADDR   0x14
#define DMA_END_ADDR     0x1c
#define DMA_MBUF_DONE_THRESH 0x24
#define RDMA_XON_XOFF_THRESH 0x28
#define TDMA_FLOW_PERIOD 0x28
#define RDMA_READ_PTR    0x2c
#define TDMA_WRITE_PTR   0x2c

/* descriptor status */
#define DMA_OWN          0x8000
#define DMA_EOP          0x4000
#define DMA_SOP          0x2000
#define DMA_TX_APPEND_CRC 0x0040
#define DMA_TX_QTAG      (0x3fu << 7)
#define DMA_RX_ERRORS    0x001f                     /* overrun, CRC, length, ... */

#define RX_DESCS   DESCS
#define TX_DESCS   DESCS
#define TX_BUFS    32                               /* frames in flight */
#define BUF_LEN    2048
#define RX_PAD     2

static inline uint32_t rd(uint32_t off) { return *(volatile uint32_t *)(GENET_BASE + off); }
static inline void wr(uint32_t off, uint32_t v) { *(volatile uint32_t *)(GENET_BASE + off) = v; }

static uint8_t *rxbuf[RX_DESCS], *txbuf[TX_BUFS];
static uint32_t rx_cons, tx_prod;
static int phy_addr = 1;
static struct netif gnif;
static struct genet_link link;

/* The descriptor memory is inside the controller, in each DMA block. */
static uint32_t rx_desc(int i) { return RDMA + (uint32_t)(i * DESC_SIZE); }
static uint32_t tx_desc(int i) { return TDMA + (uint32_t)(i * DESC_SIZE); }

/* ---- MDIO and the PHY ---------------------------------------------------- */
static int mdio_read(int reg)
{
    wr(UMAC_MDIO_CMD, MDIO_RD | (uint32_t)phy_addr << MDIO_PMD_SHIFT | (uint32_t)reg << MDIO_REG_SHIFT);
    wr(UMAC_MDIO_CMD, rd(UMAC_MDIO_CMD) | MDIO_START_BUSY);
    uint64_t end = timer_us() + 10000;
    uint32_t v;
    while ((v = rd(UMAC_MDIO_CMD)) & MDIO_START_BUSY)
        if (timer_us() > end)
            return -1;
    return v & MDIO_READ_FAIL ? -1 : (int)(v & 0xffff);
}

static void mdio_write(int reg, uint16_t val)
{
    wr(UMAC_MDIO_CMD, MDIO_WR | (uint32_t)phy_addr << MDIO_PMD_SHIFT | (uint32_t)reg << MDIO_REG_SHIFT | val);
    wr(UMAC_MDIO_CMD, rd(UMAC_MDIO_CMD) | MDIO_START_BUSY);
    uint64_t end = timer_us() + 10000;
    while (rd(UMAC_MDIO_CMD) & MDIO_START_BUSY)
        if (timer_us() > end)
            return;
}

enum { MII_BMCR = 0, MII_BMSR = 1, MII_PHYID1 = 2, MII_PHYID2 = 3, MII_ADVERTISE = 4, MII_LPA = 5,
       MII_CTRL1000 = 9, MII_STAT1000 = 10, BCM_AUX_CTL = 0x18, BCM_SHADOW_1C = 0x1c };

/* RGMII delays for "rgmii-rxid" (the Pi 4's device tree): the PHY delays
 * the receive clock and not the transmit clock. Broadcom's shadow
 * registers: auxiliary control "misc" (7) bit 8 skews RXC; shadow 0x1c
 * page 3 bit 9 delays GTXCLK. */
static void phy_rgmii_delays(void)
{
    mdio_write(BCM_AUX_CTL, 7u << 12 | 7);          /* select "misc" for reading */
    int misc = mdio_read(BCM_AUX_CTL);
    if (misc >= 0)
        mdio_write(BCM_AUX_CTL, (uint16_t)(0x8000 | (misc & ~7 & 0x7ff8) | 0x0100 | 7));   /* write-enable, RXC skew */
    mdio_write(BCM_SHADOW_1C, 3u << 10);
    int clk = mdio_read(BCM_SHADOW_1C);
    if (clk >= 0)
        mdio_write(BCM_SHADOW_1C, (uint16_t)(0x8000 | 3u << 10 | (clk & 0x3ff & ~0x200)));   /* no GTXCLK delay */
}

static bool phy_find(void)
{
    for (int a = 1; a < 33; a++) {
        phy_addr = a & 31;                          /* 1 first (the Pi's), then the rest */
        int id1 = mdio_read(MII_PHYID1), id2 = mdio_read(MII_PHYID2);
        if (id1 > 0 && id1 != 0xffff && id2 >= 0) {
            kprintf("genet: PHY at %d, id %04x:%04x\n", phy_addr, id1, id2);
            return true;
        }
    }
    return false;
}

static void phy_start(void)
{
    mdio_write(MII_BMCR, 0x8000);                   /* reset */
    uint64_t end = timer_us() + 500000;
    while ((mdio_read(MII_BMCR) & 0x8000) && timer_us() < end)
        delay_us(1000);
    phy_rgmii_delays();
    mdio_write(MII_ADVERTISE, 0x01e1 | 0x0400);     /* 10/100 half and full, pause */
    mdio_write(MII_CTRL1000, 0x0300);               /* 1000 half and full */
    mdio_write(MII_BMCR, 0x1000 | 0x0200);          /* autonegotiate, restart */
}

/* ---- the MAC ------------------------------------------------------------- */
static void dma_stop(void)
{
    wr(RDMA + DMA_CTRL_OFF + DMA_CTRL, rd(RDMA + DMA_CTRL_OFF + DMA_CTRL) & ~DMA_EN);
    wr(TDMA + DMA_CTRL_OFF + DMA_CTRL, rd(TDMA + DMA_CTRL_OFF + DMA_CTRL) & ~DMA_EN);
    wr(UMAC_TX_FLUSH, 1);
    delay_us(10);
    wr(UMAC_TX_FLUSH, 0);
}

static void rings_start(void)
{
    uint32_t r = RDMA + RING_OFF, t = TDMA + RING_OFF;

    /* receive */
    wr(RDMA + DMA_CTRL_OFF + DMA_SCB_BURST_SIZE, 8);
    wr(r + DMA_START_ADDR, 0);
    wr(r + RDMA_READ_PTR, 0);
    wr(r + RDMA_WRITE_PTR, 0);
    wr(r + DMA_END_ADDR, RX_DESCS * DESC_SIZE / 4 - 1);
    rx_cons = rd(r + RDMA_PROD_INDEX) & 0xffff;    /* the counter cannot be reset */
    wr(r + RDMA_CONS_INDEX, rx_cons);
    wr(r + DMA_RING_BUF_SIZE, (uint32_t)RX_DESCS << 16 | BUF_LEN);
    wr(r + RDMA_XON_XOFF_THRESH, 5u << 16 | (RX_DESCS >> 4));
    wr(RDMA + DMA_CTRL_OFF + DMA_RING_CFG, 1u << RING);
    for (int i = 0; i < RX_DESCS; i++) {           /* every descriptor owns a buffer */
        uint64_t a = dma_addr(rxbuf[i]);
        wr(rx_desc(i) + 4, (uint32_t)a);
        wr(rx_desc(i) + 8, (uint32_t)(a >> 32));
        wr(rx_desc(i) + 0, (uint32_t)BUF_LEN << 16 | DMA_OWN);
    }

    /* transmit */
    wr(TDMA + DMA_CTRL_OFF + DMA_SCB_BURST_SIZE, 8);
    wr(t + DMA_START_ADDR, 0);
    wr(t + TDMA_READ_PTR, 0);
    wr(t + TDMA_WRITE_PTR, 0);
    wr(t + DMA_END_ADDR, TX_DESCS * DESC_SIZE / 4 - 1);
    tx_prod = rd(t + TDMA_CONS_INDEX) & 0xffff;
    wr(t + TDMA_PROD_INDEX, tx_prod);
    wr(t + DMA_MBUF_DONE_THRESH, 1);
    wr(t + TDMA_FLOW_PERIOD, 0);
    wr(t + DMA_RING_BUF_SIZE, (uint32_t)TX_DESCS << 16 | BUF_LEN);
    wr(TDMA + DMA_CTRL_OFF + DMA_RING_CFG, 1u << RING);

    wr(TDMA + DMA_CTRL_OFF + DMA_CTRL, DMA_EN | DMA_RING_EN);
    wr(RDMA + DMA_CTRL_OFF + DMA_CTRL, rd(RDMA + DMA_CTRL_OFF + DMA_CTRL) | DMA_EN | DMA_RING_EN);
}

static int g_transmit(struct netif *n, const void *frame, size_t len)
{
    (void)n;
    if (!link.up)
        return E_NETDOWN;
    if (len > BUF_LEN)
        return E_RANGE;
    uint32_t t = TDMA + RING_OFF;
    uint32_t cons = rd(t + TDMA_CONS_INDEX) & 0xffff;
    if (((tx_prod - cons) & 0xffff) >= TX_BUFS)
        return E_BUSY;                              /* all in flight */
    int i = (int)(tx_prod % TX_DESCS);
    uint8_t *buf = txbuf[tx_prod % TX_BUFS];
    memcpy(buf, frame, len);
    uint64_t a = dma_addr(buf);
    wr(tx_desc(i) + 4, (uint32_t)a);
    wr(tx_desc(i) + 8, (uint32_t)(a >> 32));
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    wr(tx_desc(i) + 0, (uint32_t)len << 16 | DMA_TX_QTAG | DMA_TX_APPEND_CRC | DMA_SOP | DMA_EOP);
    tx_prod = (tx_prod + 1) & 0xffff;
    __asm__ volatile("dsb sy" ::: "memory");
    wr(t + TDMA_PROD_INDEX, tx_prod);
    return 0;
}

int genet_poll(void)
{
    uint32_t r = RDMA + RING_OFF;
    uint32_t prod = rd(r + RDMA_PROD_INDEX) & 0xffff;
    int n = 0;
    while (rx_cons != prod && n < 64) {
        int i = (int)(rx_cons % RX_DESCS);
        uint32_t ls = rd(rx_desc(i));
        uint32_t len = ls >> 16 & 0xfff;
        if ((ls & (DMA_SOP | DMA_EOP)) == (DMA_SOP | DMA_EOP) && !(ls & DMA_RX_ERRORS) && len > RX_PAD + 14
            && len <= BUF_LEN)
            net_input(rxbuf[i] + RX_PAD, len - RX_PAD);
        rx_cons = (rx_cons + 1) & 0xffff;
        wr(r + RDMA_CONS_INDEX, rx_cons);
        n++;
    }
    return n;
}

/* Read the PHY; tell the MAC the speed and duplex when the link changes. */
bool genet_check_link(struct genet_link *out)
{
    mdio_read(MII_BMSR);                            /* link status latches low */
    int bmsr = mdio_read(MII_BMSR);
    bool up = bmsr >= 0 && (bmsr & 0x0004) && (bmsr & 0x0020);   /* link, autonegotiation complete */
    bool changed = up != link.up;
    if (up && changed) {
        int c1000 = mdio_read(MII_CTRL1000), s1000 = mdio_read(MII_STAT1000);
        int adv = mdio_read(MII_ADVERTISE), lpa = mdio_read(MII_LPA);
        int common = adv & lpa;
        int speed = 10;
        bool full = false;
        if (c1000 >= 0 && s1000 >= 0 && (c1000 & s1000 >> 2 & 0x0300)) {
            speed = 1000;
            full = (c1000 & s1000 >> 2) & 0x0200;
        } else if (common & 0x0180) {
            speed = 100;
            full = common & 0x0100;
        } else
            full = common & 0x0040;
        link.speed = speed;
        link.full_duplex = full;
        uint32_t oob = rd(EXT_RGMII_OOB_CTRL);
        wr(EXT_RGMII_OOB_CTRL, (oob & ~OOB_DISABLE) | RGMII_LINK | RGMII_MODE_EN | ID_MODE_DIS);
        uint32_t cmd = rd(UMAC_CMD) & ~(CMD_SPEED_MASK | CMD_HD_EN);
        cmd |= (uint32_t)(speed == 1000 ? 2 : speed == 100 ? 1 : 0) << CMD_SPEED_SHIFT;
        if (!full)
            cmd |= CMD_HD_EN;
        wr(UMAC_CMD, cmd | CMD_TX_EN | CMD_RX_EN);
        kprintf("genet: link up, %d Mb/s %s duplex\n", speed, full ? "full" : "half");
    } else if (changed) {
        wr(UMAC_CMD, rd(UMAC_CMD) & ~(CMD_TX_EN | CMD_RX_EN));
        kprintf("genet: link down\n");
    }
    link.up = up;
    if (out)
        *out = link;
    return changed;
}

struct netif *genet_init(void)
{
    uint32_t rev = rd(SYS_REV_CTRL);
    int major = (int)(rev >> 24 & 15);
    if (major != 6) {                               /* GENET v5 reports 6 */
        kprintf("genet: unexpected revision %08x\n", rev);
        return NULL;
    }
    /* the board's MAC address, from the firmware */
    uint32_t m0 = 0, m1 = 0;
    if (!mbox_tag(TAG_GET_MAC_ADDRESS, &m0, &m1, 0)) {
        kprintf("genet: no MAC address from the firmware\n");
        return NULL;
    }
    for (int i = 0; i < 4; i++)
        gnif.mac[i] = (uint8_t)(m0 >> (8 * i));
    gnif.mac[4] = (uint8_t)m1;
    gnif.mac[5] = (uint8_t)(m1 >> 8);

    for (int i = 0; i < RX_DESCS; i++)
        if (!(rxbuf[i] = dma_alloc(BUF_LEN, 64)))
            return NULL;
    for (int i = 0; i < TX_BUFS; i++)
        if (!(txbuf[i] = dma_alloc(BUF_LEN, 64)))
            return NULL;

    /* reset the UniMAC and its buffers */
    wr(SYS_RBUF_FLUSH_CTRL, rd(SYS_RBUF_FLUSH_CTRL) | 2);
    delay_us(10);
    wr(SYS_RBUF_FLUSH_CTRL, rd(SYS_RBUF_FLUSH_CTRL) & ~2u);
    delay_us(10);
    wr(UMAC_CMD, 0);
    wr(UMAC_CMD, CMD_SW_RESET | CMD_LCL_LOOP_EN);
    delay_us(2);
    wr(UMAC_CMD, 0);
    wr(UMAC_MIB_CTRL, MIB_RESET_RX | MIB_RESET_TX | MIB_RESET_RUNT);
    wr(UMAC_MIB_CTRL, 0);
    wr(UMAC_MAX_FRAME_LEN, 1536);
    wr(RBUF_CTRL, (rd(RBUF_CTRL) & ~RBUF_64B_EN) | RBUF_ALIGN_2B);
    wr(RBUF_TBUF_SIZE_CTRL, 1);
    /* interrupts off: everything is polled */
    wr(INTRL2_0 + INTRL2_CPU_MASK_SET, 0xffffffff);
    wr(INTRL2_0 + INTRL2_CPU_CLEAR, 0xffffffff);
    wr(INTRL2_1 + INTRL2_CPU_MASK_SET, 0xffffffff);
    wr(INTRL2_1 + INTRL2_CPU_CLEAR, 0xffffffff);

    wr(UMAC_MAC0, (uint32_t)gnif.mac[0] << 24 | (uint32_t)gnif.mac[1] << 16 | (uint32_t)gnif.mac[2] << 8 | gnif.mac[3]);
    wr(UMAC_MAC1, (uint32_t)gnif.mac[4] << 8 | gnif.mac[5]);

    /* RGMII to the external PHY. "rgmii-rxid": the PHY delays the receive
     * clock and the MAC's own delay mode is off (ID_MODE_DIS, set when the
     * link comes up, as U-Boot does). */
    wr(SYS_PORT_CTRL, PORT_MODE_EXT_GPHY);

    dma_stop();
    rings_start();

    if (!phy_find()) {
        kprintf("genet: no PHY answers on MDIO\n");
        return NULL;
    }
    phy_start();
    wr(UMAC_CMD, rd(UMAC_CMD) | CMD_PROMISC);      /* transmit and receive start with the link */

    gnif.name = "eth0";
    gnif.mtu = 1500;
    gnif.transmit = g_transmit;
    kprintf("genet: GENET v5 (rev %08x), MAC %02x:%02x:%02x:%02x:%02x:%02x\n", rev, gnif.mac[0], gnif.mac[1],
            gnif.mac[2], gnif.mac[3], gnif.mac[4], gnif.mac[5]);
    return &gnif;
}
