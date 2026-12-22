/*
 * The hardware random number generators: the BCM2711's RNG200 (Pi 4 and
 * 400) and the older one of the BCM2835 to 2837 (Pi 3, and QEMU). The
 * registers are as Linux's drivers/char/hw_random/iproc-rng200.c and
 * bcm2835-rng.c describe them (read for facts only). What the hardware
 * gives goes through SHA-256 with the clock and all that came before, so
 * that a weak run of bits is not handed on as it is.
 */
#include "rng.h"
#include "board.h"
#include "crypto.h"
#include "mmio.h"
#include "timer.h"
#include "kprintf.h"

#define RNG             0x104000
/* RNG200 */
#define R2_CTRL         (RNG + 0x00)
#define R2_BITS         (RNG + 0x0c)    /* bits made since the start */
#define R2_WARMUP       (RNG + 0x10)
#define R2_DATA         (RNG + 0x20)
#define R2_COUNT        (RNG + 0x24)
#define R2_ON           0x1fff
/* the older one */
#define R1_CTRL         (RNG + 0x00)
#define R1_STATUS       (RNG + 0x04)    /* words ready in the top byte */
#define R1_DATA         (RNG + 0x08)
#define R1_WARMUP       0x40000

static bool word(uint32_t *w)           /* one word from the hardware, within a tenth of a second */
{
    static bool started;
    bool r2 = board.soc == SOC_BCM2711;
    if (!started) {
        started = true;
        if (r2 && !(mmio_read(R2_CTRL) & R2_ON)) {
            mmio_write(R2_WARMUP, 0x40000);
            mmio_write(R2_COUNT, 2 << 8);
            mmio_write(R2_CTRL, 3 << 13 | R2_ON);
        } else if (!r2 && !(mmio_read(R1_CTRL) & 1)) {
            mmio_write(R1_STATUS, R1_WARMUP);
            mmio_write(R1_CTRL, 1);
        }
    }
    uint64_t end = timer_us() + 100000;
    do {
        if (r2 ? mmio_read(R2_BITS) > 16 && (mmio_read(R2_COUNT) & 0xff) : mmio_read(R1_STATUS) >> 24) {
            *w = mmio_read(r2 ? R2_DATA : R1_DATA);
            return true;
        }
    } while (timer_us() < end);
    return false;
}

bool rng_bytes(void *out, size_t n)
{
    static uint8_t pool[32];
    static bool good = true;
    uint8_t *p = out, block[32];
    while (n) {
        struct sha2 s;
        uint32_t w[12], same = 0;       /* 384 bits of noise for 256 of secret */
        for (int i = 0; i < 12 && good; i++) {
            good = word(&w[i]);
            same += i && w[i] == w[0];
        }
        if (!good || same == 11) {      /* silent, or stuck */
            good = false;
            memset(out, 0, (size_t)(p - (uint8_t *)out) + n);
            return false;
        }
        uint64_t t = timer_us();
        sha2_init(&s, 256);
        sha2_add(&s, pool, 32);
        sha2_add(&s, w, sizeof w);
        sha2_add(&s, &t, sizeof t);
        sha2_end(&s, pool);
        hmac_sha256(pool, 32, "out", 3, block);         /* what is kept can't be told from what is given */
        size_t k = MIN(n, sizeof block);
        memcpy(p, block, k);
        p += k;
        n -= k;
        crypto_wipe(w, sizeof w);
    }
    crypto_wipe(block, sizeof block);
    return true;
}
