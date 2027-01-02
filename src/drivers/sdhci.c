/*
 * SD card driver for SD Host Controller (SDHCI) compatible hosts.
 *
 *   BCM2711 (Pi 4 / Pi 400): EMMC2 at 0xFE340000, wired to the SD slot.
 *   BCM2837 (QEMU raspi3b):  Arasan "EMMC" at 0x3F300000 (GPIO 48-53 ALT3).
 *
 * Written from the SD Physical Layer Simplified Specification and the SD
 * Host Controller Simplified Specification (both public, sdcard.org).
 *
 * 3.3 V, 4-bit bus, PIO data transfers with polling, single/multi-block
 * read and write. Since 2.3 a card that knows High Speed (50 MHz; all but
 * the oldest do) is asked for it, and goes back to 25 MHz by itself if that
 * doesn't read true. DMA (ADMA2) and interrupts are not used.
 * Only 32-bit register accesses are used: the BCM2835-family hosts don't
 * handle 8/16-bit writes reliably.
 */
#include "sdhci.h"
#include "board.h"
#include "heap.h"
#include "kprintf.h"
#include "mbox.h"
#include "mmio.h"
#include "sched.h"
#include "timer.h"

/* Registers */
#define ARG2        0x00
#define BLKSIZECNT  0x04
#define ARG1        0x08
#define CMDTM       0x0C
#define RESP0       0x10
#define RESP1       0x14
#define RESP2       0x18
#define RESP3       0x1C
#define DATA        0x20
#define STATUS      0x24
#define CONTROL0    0x28
#define CONTROL1    0x2C
#define INTERRUPT   0x30
#define IRPT_MASK   0x34
#define IRPT_EN     0x38
#define CONTROL2    0x3C
#define CAPS0       0x40
#define SLOTISR_VER 0xFC

/* STATUS (present state) */
#define ST_CMD_INHIBIT  (1u << 0)
#define ST_DAT_INHIBIT  (1u << 1)

/* CONTROL0 */
#define C0_DATA_4BIT    (1u << 1)
#define C0_HIGH_SPEED   (1u << 2)
#define C0_POWER_33V    (0xFu << 8)    /* bus power on, 3.3 V */

/* CONTROL1 */
#define C1_CLK_INTLEN   (1u << 0)
#define C1_CLK_STABLE   (1u << 1)
#define C1_CLK_EN       (1u << 2)
#define C1_TOUNIT_MAX   (0xEu << 16)
#define C1_SRST_HC      (1u << 24)
#define C1_SRST_CMD     (1u << 25)
#define C1_SRST_DATA    (1u << 26)

/* INTERRUPT */
#define INT_CMD_DONE    (1u << 0)
#define INT_DATA_DONE   (1u << 1)
#define INT_WRITE_RDY   (1u << 4)
#define INT_READ_RDY    (1u << 5)
#define INT_ERR         (1u << 15)
#define INT_CMD_TIMEOUT (1u << 16)
#define INT_ERROR_MASK  0xFFFF8000u

/* CMDTM: transfer mode (low half) */
#define TM_BLKCNT_EN    (1u << 1)
#define TM_AUTO_CMD12   (1u << 2)
#define TM_DAT_READ     (1u << 4)
#define TM_MULTI_BLOCK  (1u << 5)
/* CMDTM: command (high half) */
#define CMD_RSP_NONE    (0u << 16)
#define CMD_RSP_136     (1u << 16)
#define CMD_RSP_48      (2u << 16)
#define CMD_RSP_48_BUSY (3u << 16)
#define CMD_CRC_CHK     (1u << 19)
#define CMD_IDX_CHK     (1u << 20)
#define CMD_DATA        (1u << 21)
#define CMD_INDEX(n)    ((uint32_t)(n) << 24)

#define R1   (CMD_RSP_48 | CMD_CRC_CHK | CMD_IDX_CHK)
#define R1b  (CMD_RSP_48_BUSY | CMD_CRC_CHK | CMD_IDX_CHK)
#define R2   (CMD_RSP_136 | CMD_CRC_CHK)
#define R3   (CMD_RSP_48)
#define R6   (CMD_RSP_48 | CMD_CRC_CHK | CMD_IDX_CHK)
#define R7   (CMD_RSP_48 | CMD_CRC_CHK | CMD_IDX_CHK)

struct sd_card_info sd_info;
static uintptr_t base;
static struct blockdev sd_dev;

static inline uint32_t rd(uint32_t r) { return *(volatile uint32_t *)(base + r); }
static inline void wr(uint32_t r, uint32_t v) { *(volatile uint32_t *)(base + r) = v; }

/* Wait until (reg & mask) == want, up to `us` microseconds. */
static bool wait_reg(uint32_t reg, uint32_t mask, uint32_t want, uint64_t us)
{
    uint64_t end = timer_us() + us;
    while ((rd(reg) & mask) != want)
        if (timer_us() > end)
            return false;
    return true;
}

static void reset_lines(uint32_t bits)
{
    wr(CONTROL1, rd(CONTROL1) | bits);
    wait_reg(CONTROL1, bits, 0, 100000);
}

/* Wait for any of `flags`, or an error. Returns 0 or a negative error. */
static int wait_int(uint32_t flags, uint64_t us)
{
    uint64_t end = timer_us() + us;
    for (;;) {
        uint32_t s = rd(INTERRUPT);
        if (s & INT_ERROR_MASK) {
            wr(INTERRUPT, s & INT_ERROR_MASK);
            reset_lines(C1_SRST_CMD | C1_SRST_DATA);
            return (s & INT_CMD_TIMEOUT) ? E_TIMEOUT : E_IO;
        }
        if (s & flags) {
            wr(INTERRUPT, s & flags);
            return 0;
        }
        if (timer_us() > end && !(rd(INTERRUPT) & (flags | INT_ERROR_MASK))) {     /* (this thread may have been the one kept waiting) */
            reset_lines(C1_SRST_CMD | C1_SRST_DATA);
            return E_TIMEOUT;
        }
    }
}

static int send_cmd(uint32_t idx, uint32_t flags, uint32_t arg, uint32_t tm)
{
    uint32_t inhibit = ST_CMD_INHIBIT | ((flags & (CMD_DATA | CMD_RSP_48_BUSY)) ? ST_DAT_INHIBIT : 0);
    if (!wait_reg(STATUS, inhibit, 0, 100000))
        return E_TIMEOUT;
    wr(INTERRUPT, 0xFFFFFFFF);
    wr(ARG1, arg);
    wr(CMDTM, CMD_INDEX(idx) | flags | tm);
    int r = wait_int(INT_CMD_DONE, 500000);
    if (r == 0 && (flags & CMD_RSP_48_BUSY) == CMD_RSP_48_BUSY && !(flags & CMD_DATA))
        r = wait_int(INT_DATA_DONE, 500000);   /* R1b: card busy on DAT0 */
    return r;
}

static int app_cmd(uint32_t idx, uint32_t flags, uint32_t arg)
{
    int r = send_cmd(55, R1, sd_info.rca << 16, 0);
    return r ? r : send_cmd(idx, flags, arg, 0);
}

static int set_clock(uint32_t hz)
{
    uint32_t c1 = rd(CONTROL1);
    wr(CONTROL1, c1 & ~C1_CLK_EN);
    uint32_t div;     /* SDCLK = base / (2 * div), div 0 = base */
    if (sd_info.host_version >= 2) {              /* SDHCI 3.0: 10-bit divider */
        div = sd_info.base_clock_hz <= hz ? 0 : (sd_info.base_clock_hz + 2 * hz - 1) / (2 * hz);
        if (div > 0x3FF) div = 0x3FF;
    } else {                                      /* SDHCI 1/2: power of two */
        div = 1;
        while (div < 0x80 && sd_info.base_clock_hz / (2 * div) > hz)
            div <<= 1;
    }
    uint32_t field = ((div & 0xFF) << 8) | (((div >> 8) & 3) << 6);
    c1 = (c1 & ~0xFFC0u & ~(0xFu << 16)) | field | C1_TOUNIT_MAX | C1_CLK_INTLEN;
    wr(CONTROL1, c1);
    if (!wait_reg(CONTROL1, C1_CLK_STABLE, C1_CLK_STABLE, 100000))
        return E_TIMEOUT;
    wr(CONTROL1, c1 | C1_CLK_EN);
    delay_us(2000);
    sd_info.clock_hz = div ? sd_info.base_clock_hz / (2 * div) : sd_info.base_clock_hz;
    return 0;
}

/* R2 responses arrive without their CRC byte: shift into CID/CSD layout. */
static void read_r2(uint32_t out[4])
{
    uint32_t r0 = rd(RESP0), r1 = rd(RESP1), r2 = rd(RESP2), r3 = rd(RESP3);
    out[3] = (r3 << 8) | (r2 >> 24);   /* bits 127..96 */
    out[2] = (r2 << 8) | (r1 >> 24);
    out[1] = (r1 << 8) | (r0 >> 24);
    out[0] = (r0 << 8);                /* bits 31..0 (CRC position) */
}

/* Extract bits [hi:lo] of a 128-bit register stored as out[0]=bits 31..0. */
static uint32_t bits128(const uint32_t r[4], int hi, int lo)
{
    uint32_t v = 0;
    for (int b = hi; b >= lo; b--)
        v = (v << 1) | ((r[b / 32] >> (b % 32)) & 1);
    return v;
}

/* ---- High Speed (2.3; SD Physical Layer spec 4.3.10, Switch Function) ---- */
static bool high_speed;

/* CMD6: 64 bytes of status come back on the data lines. set: change over;
 * otherwise only ask. fn: of group 1, 0 default speed, 1 high speed. */
static int switch_fn(bool set, uint32_t fn, uint8_t out[64])
{
    wr(BLKSIZECNT, 1u << 16 | 64);
    int r = send_cmd(6, R1 | CMD_DATA, (set ? 0x80000000u : 0) | 0x00FFFFF0u | fn, TM_DAT_READ);
    if (!r)
        r = wait_int(INT_READ_RDY, 500000);
    for (int i = 0; !r && i < 16; i++) {
        uint32_t w = rd(DATA);
        memcpy(out + i * 4, &w, 4);
    }
    return r ? r : wait_int(INT_DATA_DONE, 500000);
}

static void slow_down(void)             /* to the 25 MHz that every card has */
{
    uint8_t st[64];
    high_speed = false;
    wr(CONTROL0, rd(CONTROL0) & ~C0_HIGH_SPEED);
    set_clock(25000000);
    switch_fn(true, 0, st);
}

static int xfer(uint64_t lba, uint32_t count, void *buf, bool write)
{
    uint32_t *p = buf;
    uint32_t addr = sd_info.sdhc ? (uint32_t)lba : (uint32_t)(lba * BLOCK_SIZE);
    bool multi = count > 1;
    uint32_t tm = TM_BLKCNT_EN | (multi ? TM_MULTI_BLOCK | TM_AUTO_CMD12 : 0) |
                  (write ? 0 : TM_DAT_READ);
    uint32_t idx = write ? (multi ? 25 : 24) : (multi ? 18 : 17);

    wr(BLKSIZECNT, (count << 16) | BLOCK_SIZE);
    int r = send_cmd(idx, R1 | CMD_DATA, addr, tm);
    if (r)
        return r;
    for (uint32_t b = 0; b < count; b++) {
        r = wait_int(write ? INT_WRITE_RDY : INT_READ_RDY, 500000);
        if (r)
            return r;
        if (write)
            for (int i = 0; i < BLOCK_SIZE / 4; i++) wr(DATA, *p++);
        else
            for (int i = 0; i < BLOCK_SIZE / 4; i++) *p++ = rd(DATA);
    }
    return wait_int(INT_DATA_DONE, write ? 2000000 : 500000);
}

#define MAX_XFER 256      /* blocks per command (128 KiB) */

/* One hiccup on the bus is no reason to fail a program's read: up to
 * three goes. After a failure the card may still be sending or waiting
 * for blocks, so it is told to stop first (it complains if it wasn't). */
static int xfer_surely(uint64_t lba, uint32_t count, void *buf, bool write)
{
    int r = 0;
    for (int go = 0; go < 3; go++) {
        r = xfer(lba, count, buf, write);
        if (!r)
            return 0;
        kprintf("sd: %s of block %u failed (%d)%s\n", write ? "write" : "read", (unsigned)lba, r, go < 2 ? ", trying again" : "");
        send_cmd(12, R1b, 0, 0);
        reset_lines(C1_SRST_CMD | C1_SRST_DATA);
        delay_us(1000);
        if (high_speed) {
            slow_down();
            kprintf("sd: at 25 MHz from now on\n");
        }
    }
    return r;
}

/* Ask for it, and see that the card's first blocks read the same as they
 * did, several times over. */
static void speed_up(void)
{
    enum { N = 64, TIMES = 6 };
    uint8_t st[64];
    if (bits128(sd_info.csd, 127, 126) > 1 || !(bits128(sd_info.csd, 95, 84) & 1 << 10) || sd_info.blocks < N || sd_info.bus_width != 4)
        return;                         /* (command class 10 is the one with CMD6) */
    if (switch_fn(false, 1, st)) {
        reset_lines(C1_SRST_CMD | C1_SRST_DATA);
        return;
    }
    if (!(st[13] & 2) || (st[16] & 15) != 1)        /* group 1: knows function 1, and would change to it */
        return;
    uint8_t *was = kmalloc(N * BLOCK_SIZE), *now = kmalloc(N * BLOCK_SIZE);
    bool ok = was && now && !xfer(0, N, was, false) && !switch_fn(true, 1, st) && (st[16] & 15) == 1;
    if (ok) {
        delay_us(1000);
        wr(CONTROL0, rd(CONTROL0) | C0_HIGH_SPEED);
        high_speed = true;
        ok = !set_clock(50000000);
        for (int i = 0; ok && i < TIMES; i++)
            ok = !xfer(0, N, now, false) && !memcmp(was, now, N * BLOCK_SIZE);
        if (!ok) {
            kprintf("sd: does not read true at 50 MHz; at 25 as before\n");
            reset_lines(C1_SRST_CMD | C1_SRST_DATA);
            send_cmd(12, R1b, 0, 0);
            reset_lines(C1_SRST_CMD | C1_SRST_DATA);
            slow_down();
        }
    }
    kfree(was);
    kfree(now);
}

static int sd_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    (void)d;
    uint8_t *p = buf;
    while (count) {
        uint32_t n = MIN(count, (uint32_t)MAX_XFER);
        int r = xfer_surely(lba, n, p, false);
        if (r)
            return r;
        lba += n; count -= n; p += n * BLOCK_SIZE;
    }
    return 0;
}

static int sd_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    (void)d;
    const uint8_t *p = buf;
    while (count) {
        uint32_t n = MIN(count, (uint32_t)MAX_XFER);
        int r = xfer_surely(lba, n, (void *)p, true);
        if (r)
            return r;
        lba += n; count -= n; p += n * BLOCK_SIZE;
    }
    return 0;
}

static void route_gpio_bcm2837(void)
{
    /* GPIO 48-53 -> ALT3 (Arasan EMMC). GPFSEL4: 48,49; GPFSEL5: 50-53. */
    uint32_t f4 = mmio_read(0x200010), f5 = mmio_read(0x200014);
    f4 = (f4 & ~((7u << 24) | (7u << 27))) | (7u << 24) | (7u << 27);
    for (int i = 0; i < 4; i++)
        f5 = (f5 & ~(7u << (3 * i))) | (7u << (3 * i));
    mmio_write(0x200010, f4);
    mmio_write(0x200014, f5);
}

static uint32_t base_clock(void)
{
    uint32_t id = board.soc == SOC_BCM2711 ? 12 : 1;   /* EMMC2 / EMMC clock */
    uint32_t a = id, b = 0;
    if (mbox_tag(TAG_GET_CLOCK_RATE, &a, &b, 1) && b)
        return b;
    uint32_t mhz = (rd(CAPS0) >> 8) & 0xFF;            /* capabilities fallback */
    return mhz ? mhz * 1000000 : 50000000;
}

int sdhci_init(struct blockdev **out)
{
    if (board.soc == SOC_BCM2711) {
        base = mmio_base + 0x340000;
        sd_info.controller = "EMMC2 (SDHCI)";
    } else {
        base = mmio_base + 0x300000;
        sd_info.controller = "Arasan EMMC (SDHCI)";
        route_gpio_bcm2837();
    }
    sd_info.host_version = (uint8_t)((rd(SLOTISR_VER) >> 16) & 0xFF);

    /* Reset the host controller completely. */
    wr(CONTROL2, 0);
    wr(CONTROL1, C1_SRST_HC);
    if (!wait_reg(CONTROL1, C1_SRST_HC, 0, 100000))
        return E_TIMEOUT;
    if (board.soc == SOC_BCM2711)
        wr(CONTROL0, C0_POWER_33V);
    wr(IRPT_EN, 0);                 /* polled: no interrupt signalling */
    wr(IRPT_MASK, 0xFFFFFFFF);      /* ...but report every status bit */
    wr(INTERRUPT, 0xFFFFFFFF);

    sd_info.base_clock_hz = base_clock();
    int r = set_clock(400000);
    if (r)
        return r;

    /* Identification (SD Physical Layer spec, figure 4-2). */
    send_cmd(0, CMD_RSP_NONE, 0, 0);                        /* GO_IDLE */
    bool v2 = send_cmd(8, R7, 0x1AA, 0) == 0 && (rd(RESP0) & 0xFFF) == 0x1AA;

    uint64_t end = timer_us() + 1000000;
    uint32_t ocr;
    for (;;) {
        r = app_cmd(41, R3, 0x00FF8000 | (v2 ? 0x40000000 : 0));   /* HCS if v2 */
        if (r == E_TIMEOUT && timer_us() < end)
            continue;
        if (r)
            return r == E_TIMEOUT ? E_NOMEDIUM : r;
        ocr = rd(RESP0);
        if (ocr & 0x80000000)
            break;
        if (timer_us() > end)
            return E_TIMEOUT;
        delay_us(10000);
    }
    sd_info.sdhc = (ocr & 0x40000000) != 0;

    if ((r = send_cmd(2, R2, 0, 0)))                        /* ALL_SEND_CID */
        return r;
    read_r2(sd_info.cid);
    if ((r = send_cmd(3, R6, 0, 0)))                        /* SEND_RELATIVE_ADDR */
        return r;
    sd_info.rca = rd(RESP0) >> 16;
    if ((r = send_cmd(9, R2, sd_info.rca << 16, 0)))        /* SEND_CSD */
        return r;
    read_r2(sd_info.csd);

    /* Capacity from the CSD. */
    if (bits128(sd_info.csd, 127, 126) == 1) {              /* CSD v2 (SDHC/XC) */
        uint64_t c_size = bits128(sd_info.csd, 69, 48);
        sd_info.blocks = (c_size + 1) * 1024;
    } else {                                                /* CSD v1 */
        uint32_t read_bl_len = bits128(sd_info.csd, 83, 80);
        uint32_t c_size = bits128(sd_info.csd, 73, 62);
        uint32_t mult = bits128(sd_info.csd, 49, 47);
        sd_info.blocks = ((uint64_t)(c_size + 1) << (mult + 2)) << read_bl_len >> 9;
    }

    /* CID fields */
    sd_info.manufacturer = (uint8_t)bits128(sd_info.cid, 127, 120);
    for (int i = 0; i < 5; i++)
        sd_info.product[i] = (char)bits128(sd_info.cid, 103 - 8 * i, 96 - 8 * i);
    sd_info.product[5] = 0;
    sd_info.serial = bits128(sd_info.cid, 55, 24);
    sd_info.mfg_year = (uint16_t)(2000 + bits128(sd_info.cid, 19, 12));
    sd_info.mfg_month = (uint8_t)bits128(sd_info.cid, 11, 8);

    if ((r = send_cmd(7, R1b, sd_info.rca << 16, 0)))       /* SELECT_CARD */
        return r;
    if ((r = set_clock(25000000)))
        return r;
    if ((r = app_cmd(6, R1, 2)) == 0) {                     /* 4-bit bus */
        wr(CONTROL0, rd(CONTROL0) | C0_DATA_4BIT);
        sd_info.bus_width = 4;
    } else {
        sd_info.bus_width = 1;
    }
    if ((r = send_cmd(16, R1, BLOCK_SIZE, 0)))              /* SET_BLOCKLEN */
        return r;
    speed_up();

    sd_info.present = true;
    memcpy(sd_dev.name, "sd0", 4);
    sd_dev.nblocks = sd_info.blocks;
    sd_dev.writable = true;      /* partitions stay read-only unless opted in */
    sd_dev.read = sd_read;
    sd_dev.write = sd_write;
    sd_dev.lock = (mutex_t)MUTEX_INIT("sd0");
    blockdev_register(&sd_dev);
    *out = &sd_dev;
    return 0;
}
