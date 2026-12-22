#pragma once
/*
 * SDIO: the bus between the Pi 4 / Pi 400 and its Wi-Fi chip.
 *
 * The chip driver (src/drivers/cyw43.c) talks to the card only through
 * struct sdio_bus, so the host tests can put a simulated chip behind it.
 * src/drivers/sdio.c is the real one: the Arasan SDHCI controller at
 * 0x7E300000 (bus address), wired to GPIO 34-39 on the Pi 4 and Pi 400.
 *
 * Written from the SD Host Controller Simplified Specification and the
 * SDIO Simplified Specification (sdcard.org). NOT TESTED ON HARDWARE.
 */
#include "types.h"

struct sdio_bus {
    /* CMD52: one byte. Returns 0 or an E_ code; *out gets the byte read
     * (for a write, the byte the card read back). */
    int (*cmd52)(struct sdio_bus *b, int fn, uint32_t addr, bool write, uint8_t in, uint8_t *out);
    /* CMD53: `len` bytes, a multiple of 4. Whole blocks of `blksz` go
     * in block mode, the rest in byte mode. `incr`: incrementing address
     * (else a FIFO at a fixed address). */
    int (*cmd53)(struct sdio_bus *b, int fn, uint32_t addr, bool write, bool incr,
                 void *buf, size_t len, uint16_t blksz);
    void *priv;
};

/* CCCR (function 0) registers */
#define SDIO_CCCR_IOEX      0x02
#define SDIO_CCCR_IORX      0x03
#define SDIO_CCCR_IENX      0x04
#define SDIO_CCCR_INTX      0x05
#define SDIO_CCCR_ABORT     0x06
#define SDIO_CCCR_IF        0x07        /* bus interface control */
#define  SDIO_IF_4BIT       0x02
#define  SDIO_IF_CD_DISABLE 0x80
#define SDIO_CCCR_BLKSIZE   0x10
#define SDIO_CCCR_SPEED     0x13
#define SDIO_FBR_BLKSIZE(fn) (0x100 * (fn) + 0x10)

/* The Pi's controller: powers the chip (WL_ON) and brings the card up.
 * Attempt 0: 4-bit, 25 MHz; 1: 4-bit, 10 MHz, longer power cycle; 2:
 * 1-bit, 5 MHz, longer still. 0 or an E_ code. */
int sdio_host_init(struct sdio_bus **out, int attempt);
