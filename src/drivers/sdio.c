/*
 * SDIO host for the Wi-Fi chip of the Raspberry Pi 4 and Pi 400.
 *
 * The chip (CYW43455 on the Pi 4, CYW43456 on the Pi 400) sits on the
 * BCM2711's Arasan SDHCI controller ("EMMC", bus address 0x7E300000; the
 * SD card slot uses the other controller, EMMC2). Facts from the
 * Raspberry Pi device trees (bcm2711-rpi-4-b.dts, bcm2711-rpi-ds.dtsi):
 *
 *   - GPIO 34-39 in alternate function 3 carry CLK, CMD and DAT0-3;
 *     CMD and DAT have pull-ups, CLK none.
 *   - the chip's power line WL_ON is line 1 of the firmware's GPIO
 *     expander (GPIO 129 to the mailbox), active high.
 *
 * Protocol from the SD Host Controller Simplified Specification and the
 * SDIO Simplified Specification: CMD5 (IO_SEND_OP_COND), CMD3, CMD7,
 * CMD52 (IO_RW_DIRECT) and CMD53 (IO_RW_EXTENDED). PIO and polling, as
 * the SD card driver (sdhci.c) does; 32-bit register accesses only.
 *
 * NOT TESTED ON HARDWARE: written without a Pi 4 or Pi 400 to try it on,
 * and QEMU does not model this controller with an SDIO card.
 */
#include "sdio.h"
#include "board.h"
#include "errors.h"
#include "kprintf.h"
#include "mbox.h"
#include "mmio.h"
#include "timer.h"

#define ARG2        0x00
#define BLKSIZECNT  0x04
#define ARG1        0x08
#define CMDTM       0x0C
#define RESP0       0x10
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

#define ST_CMD_INHIBIT  (1u << 0)
#define ST_DAT_INHIBIT  (1u << 1)

#define C0_DATA_4BIT    (1u << 1)
#define C0_POWER_33V    (0xFu << 8)

#define C1_CLK_INTLEN   (1u << 0)
#define C1_CLK_STABLE   (1u << 1)
#define C1_CLK_EN       (1u << 2)
#define C1_TOUNIT_MAX   (0xEu << 16)
#define C1_SRST_HC      (1u << 24)
#define C1_SRST_CMD     (1u << 25)
#define C1_SRST_DATA    (1u << 26)

#define INT_CMD_DONE    (1u << 0)
#define INT_DATA_DONE   (1u << 1)
#define INT_WRITE_RDY   (1u << 4)
#define INT_READ_RDY    (1u << 5)
#define INT_CARD        (1u << 8)
#define INT_CMD_TIMEOUT (1u << 16)
#define INT_ERROR_MASK  0xFFFF8000u

#define TM_BLKCNT_EN    (1u << 1)
#define TM_DAT_READ     (1u << 4)
#define TM_MULTI_BLOCK  (1u << 5)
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
#define R4   (CMD_RSP_48)                       /* no CRC, no index */
#define R5   (CMD_RSP_48 | CMD_CRC_CHK | CMD_IDX_CHK)
#define R6   (CMD_RSP_48 | CMD_CRC_CHK | CMD_IDX_CHK)

/* R5 flags (bits 15-8 of the response): COM_CRC_ERROR, ILLEGAL_COMMAND,
 * ERROR, FUNCTION_NUMBER, OUT_OF_RANGE */
#define R5_ERRORS       0xCB00u

#define GPFSEL3         0x20000C
#define GPIO_PUP2       0x2000EC        /* BCM2711 pull control, GPIO 32-47 */
#define TAG_SET_GPIO_STATE 0x00038041
#define EXPGPIO_WL_ON   (128 + 1)
#define CLOCK_EMMC      1

static uintptr_t base;
static uint32_t base_hz;
static uint8_t host_version;
static struct sdio_bus bus;

static inline uint32_t rd(uint32_t r) { return *(volatile uint32_t *)(base + r); }
static inline void wr(uint32_t r, uint32_t v) { *(volatile uint32_t *)(base + r) = v; }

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

/* The first few bus errors go to the log, to show what went wrong on a
 * machine this was not tried on. */
static int logged;
static void log_error(const char *what, uint32_t v)
{
    if (logged < 12) {
        logged++;
        kprintf("sdio: %s %08x\n", what, v);
    }
}

static int wait_int(uint32_t flags, uint64_t us)
{
    uint64_t end = timer_us() + us;
    for (;;) {
        uint32_t s = rd(INTERRUPT);
        if (s & INT_ERROR_MASK) {
            log_error("error, interrupt status", s);
            wr(INTERRUPT, s & INT_ERROR_MASK);
            reset_lines(C1_SRST_CMD | C1_SRST_DATA);
            return (s & INT_CMD_TIMEOUT) ? E_TIMEOUT : E_IO;
        }
        if (s & flags) {
            wr(INTERRUPT, s & flags);
            return 0;
        }
        if (timer_us() > end) {
            log_error("timed out waiting for", flags);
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
    wr(INTERRUPT, 0xFFFFFFFF & ~INT_CARD);
    wr(ARG1, arg);
    wr(CMDTM, CMD_INDEX(idx) | flags | tm);
    int r = wait_int(INT_CMD_DONE, 500000);
    if (r == 0 && (flags & CMD_RSP_48_BUSY) == CMD_RSP_48_BUSY && !(flags & CMD_DATA))
        r = wait_int(INT_DATA_DONE, 500000);
    return r;
}

static int set_clock(uint32_t hz)
{
    uint32_t c1 = rd(CONTROL1);
    wr(CONTROL1, c1 & ~C1_CLK_EN);
    uint32_t div;
    if (host_version >= 2) {
        div = (base_hz + 2 * hz - 1) / (2 * hz);
        if (div > 0x3FF) div = 0x3FF;
    } else {
        div = 1;
        while (div < 0x80 && base_hz / (2 * div) > hz)
            div <<= 1;
    }
    uint32_t field = ((div & 0xFF) << 8) | (((div >> 8) & 3) << 6);
    c1 = (c1 & ~0xFFC0u & ~(0xFu << 16)) | field | C1_TOUNIT_MAX | C1_CLK_INTLEN;
    wr(CONTROL1, c1);
    if (!wait_reg(CONTROL1, C1_CLK_STABLE, C1_CLK_STABLE, 100000))
        return E_TIMEOUT;
    wr(CONTROL1, c1 | C1_CLK_EN);
    delay_us(2000);
    return 0;
}

static int cmd52(struct sdio_bus *b, int fn, uint32_t addr, bool write, uint8_t in, uint8_t *out)
{
    (void)b;
    uint32_t arg = (write ? 0x80000000u : 0) | ((uint32_t)fn << 28) |
                   (write && out ? 0x08000000u : 0) | ((addr & 0x1FFFF) << 9) | in;
    int r = send_cmd(52, R5, arg, 0);
    if (r)
        return r;
    uint32_t resp = rd(RESP0);
    if (resp & R5_ERRORS) {
        log_error("CMD52 response flags", resp);
        return E_IO;
    }
    if (out)
        *out = (uint8_t)resp;
    return 0;
}

/* One CMD53: `blocks` blocks of `bsz` bytes (byte mode when blocks == 0:
 * one transfer of bsz bytes). */
static int cmd53_one(int fn, uint32_t addr, bool write, bool incr, uint32_t *p,
                     uint32_t bsz, uint32_t blocks)
{
    bool block_mode = blocks > 0;
    uint32_t n = block_mode ? blocks : 1;
    uint32_t arg = (write ? 0x80000000u : 0) | ((uint32_t)fn << 28) |
                   (block_mode ? 0x08000000u : 0) | (incr ? 0x04000000u : 0) |
                   ((addr & 0x1FFFF) << 9) | (block_mode ? blocks : (bsz == 512 ? 0 : bsz));
    uint32_t tm = TM_BLKCNT_EN | (n > 1 ? TM_MULTI_BLOCK : 0) | (write ? 0 : TM_DAT_READ);
    wr(BLKSIZECNT, (n << 16) | bsz);
    int r = send_cmd(53, R5 | CMD_DATA, arg, tm);
    if (r)
        return r;
    if (rd(RESP0) & R5_ERRORS) {
        log_error("CMD53 response flags", rd(RESP0));
        return E_IO;
    }
    for (uint32_t b = 0; b < n; b++) {
        r = wait_int(write ? INT_WRITE_RDY : INT_READ_RDY, 500000);
        if (r)
            return r;
        for (uint32_t i = 0; i < bsz / 4; i++) {
            if (write)
                wr(DATA, *p++);
            else
                *p++ = rd(DATA);
        }
    }
    return wait_int(INT_DATA_DONE, 500000);
}

static int cmd53(struct sdio_bus *b, int fn, uint32_t addr, bool write, bool incr,
                 void *buf, size_t len, uint16_t blksz)
{
    (void)b;
    uint32_t *p = buf;
    if (len & 3)
        return E_INVAL;
    while (len) {
        uint32_t blocks = blksz ? (uint32_t)(len / blksz) : 0;
        if (blocks > 511)
            blocks = 511;
        int r;
        uint32_t done;
        if (blocks) {
            r = cmd53_one(fn, addr, write, incr, p, blksz, blocks);
            done = blocks * blksz;
        } else {
            done = (uint32_t)MIN(len, (size_t)512);
            r = cmd53_one(fn, addr, write, incr, p, done, 0);
        }
        if (r)
            return r;
        p += done / 4;
        len -= done;
        if (incr)
            addr += done;
    }
    return 0;
}

static void route_pins(void)
{
    uint32_t f = mmio_read(GPFSEL3);
    for (int pin = 34; pin <= 39; pin++)
        f = (f & ~(7u << ((pin - 30) * 3))) | (7u << ((pin - 30) * 3));    /* ALT3 */
    mmio_write(GPFSEL3, f);
    uint32_t pup = mmio_read(GPIO_PUP2);
    for (int pin = 34; pin <= 39; pin++) {
        int sh = (pin - 32) * 2;
        pup = (pup & ~(3u << sh)) | ((pin == 34 ? 0u : 1u) << sh);         /* 01: pull up */
    }
    mmio_write(GPIO_PUP2, pup);
}

static bool wl_on(bool on)
{
    uint32_t gpio = EXPGPIO_WL_ON, state = on;
    return mbox_tag(TAG_SET_GPIO_STATE, &gpio, &state, 2);
}

int sdio_host_init(struct sdio_bus **out, int attempt)
{
    if (board.soc != SOC_BCM2711)
        return E_NODEV;
    /* Later attempts are gentler: longer power-off and settling, a slower
     * clock and, last, a one-bit bus. */
    static const struct { uint32_t off_us, on_us, hz; bool wide; } tries[] = {
        { 20000, 150000, 25000000, true },
        { 200000, 400000, 10000000, true },
        { 500000, 800000, 5000000, false },
    };
    if (attempt < 0)
        attempt = 0;
    if (attempt > 2)
        attempt = 2;
    uint32_t off_us = tries[attempt].off_us, on_us = tries[attempt].on_us, hz_run = tries[attempt].hz;
    bool wide = tries[attempt].wide;
    base = mmio_base + 0x300000;
    route_pins();

    /* Power-cycle the chip so it starts from reset. */
    if (!wl_on(false))
        kprintf("sdio: cannot set WL_ON (firmware GPIO expander)\n");
    delay_us(off_us);
    wl_on(true);
    delay_us(on_us);

    host_version = (uint8_t)((rd(SLOTISR_VER) >> 16) & 0xFF);
    wr(CONTROL2, 0);
    wr(CONTROL1, C1_SRST_HC);
    if (!wait_reg(CONTROL1, C1_SRST_HC, 0, 100000))
        return E_TIMEOUT;
    wr(CONTROL0, C0_POWER_33V);
    wr(IRPT_EN, 0);
    wr(IRPT_MASK, 0xFFFFFFFF);
    wr(INTERRUPT, 0xFFFFFFFF);

    uint32_t a = CLOCK_EMMC, hz = 0;
    if (mbox_tag(TAG_GET_CLOCK_RATE, &a, &hz, 1) && hz)
        base_hz = hz;
    else {
        uint32_t mhz = (rd(CAPS0) >> 8) & 0xFF;
        base_hz = mhz ? mhz * 1000000 : 50000000;
    }
    kprintf("sdio: host version %u, CAPS0 %08x, base clock %u Hz (%s)\n", host_version, rd(CAPS0),
            base_hz, hz ? "firmware" : "capabilities");
    int r = set_clock(400000);
    if (r)
        return r;

    /* Identification: CMD0, then CMD5 until the card reports ready. */
    send_cmd(0, CMD_RSP_NONE, 0, 0);
    if ((r = send_cmd(5, R4, 0, 0))) {
        kprintf("sdio: no answer to CMD5 (%d): the chip is not powered or not on GPIO 34-39\n", r);
        return r == E_TIMEOUT ? E_NOMEDIUM : r;
    }
    uint32_t ocr = rd(RESP0) & 0x00FFFFFF;
    uint64_t end = timer_us() + 1000000;
    for (;;) {
        if ((r = send_cmd(5, R4, ocr ? ocr : 0x00FF8000, 0)))
            return r;
        if (rd(RESP0) & 0x80000000u)
            break;
        if (timer_us() > end)
            return E_TIMEOUT;
        delay_us(10000);
    }
    if ((r = send_cmd(3, R6, 0, 0)))
        return r;
    uint32_t rca = rd(RESP0) >> 16;
    if ((r = send_cmd(7, R1b, rca << 16, 0)))
        return r;

    /* 4-bit bus (and the DAT3 card-detect pull-up off), then 25 MHz. */
    uint8_t v = 0;
    if ((r = cmd52(&bus, 0, SDIO_CCCR_IF, false, 0, &v)))
        return r;
    if ((r = cmd52(&bus, 0, SDIO_CCCR_IF, true,
                   (uint8_t)((v & ~3) | (wide ? SDIO_IF_4BIT : 0) | SDIO_IF_CD_DISABLE), NULL)))
        return r;
    if (wide)
        wr(CONTROL0, rd(CONTROL0) | C0_DATA_4BIT);
    else
        wr(CONTROL0, rd(CONTROL0) & ~C0_DATA_4BIT);
    if ((r = set_clock(hz_run)))
        return r;

    kprintf("sdio: card ready (RCA %x, OCR %06x, %s bus at %u MHz, base clock %u MHz, attempt %d)\n", rca, ocr,
            wide ? "4-bit" : "1-bit", hz_run / 1000000, base_hz / 1000000, attempt + 1);
    bus.cmd52 = cmd52;
    bus.cmd53 = cmd53;
    *out = &bus;
    return 0;
}
