/* BCM2711 RNG200 hardware random source (registers per the Linux
 * iproc-rng200 driver and the Raspberry Pi device tree). */
#include "board.h"
#include "errors.h"
#include "mmio.h"
#include "rng200.h"
#include "timer.h"

enum {
    RNG_BASE = 0x104000,
    RNG_CTRL = RNG_BASE + 0x00,
    RNG_SOFT_RESET = RNG_BASE + 0x04,
    RBG_SOFT_RESET = RNG_BASE + 0x08,
    RNG_INT_STATUS = RNG_BASE + 0x18,
    RNG_FIFO_DATA = RNG_BASE + 0x20,
    RNG_FIFO_COUNT = RNG_BASE + 0x24,
    RNG_ENABLE = 1u,
    RNG_CTRL_MASK = 0x1fffu,
    RNG_FAILURES = 0x80000020u, /* master lockout or NIST health test failed */
    RNG_FIFO_COUNT_MASK = 0xffu,
    RNG_TIMEOUT_US = 1000000u,
};

static bool available;
static bool failed;

void rng200_init(void)
{
    available = false;
    failed = false;
    if (board.soc != SOC_BCM2711)
        return;

    mmio_write(RNG_CTRL, mmio_read(RNG_CTRL) & ~RNG_CTRL_MASK);
    mmio_write(RNG_INT_STATUS, 0xffffffffu); /* clear latched interrupt status */
    mmio_write(RBG_SOFT_RESET, mmio_read(RBG_SOFT_RESET) | 1u);
    mmio_write(RNG_SOFT_RESET, mmio_read(RNG_SOFT_RESET) | 1u);
    mmio_write(RNG_SOFT_RESET, mmio_read(RNG_SOFT_RESET) & ~1u);
    mmio_write(RBG_SOFT_RESET, mmio_read(RBG_SOFT_RESET) & ~1u);
    mmio_write(RNG_CTRL, (mmio_read(RNG_CTRL) & ~RNG_CTRL_MASK) | RNG_ENABLE);
    dsb();
    available = true;
}

int rng200_read(void *out, size_t len)
{
    if ((!out && len) || len > 256)
        return E_INVAL;
    if (!len)
        return 0;
    if (!available)
        return E_NODEV;
    if (failed)
        return E_IO;

    uint8_t *dst = out;
    uint64_t deadline = timer_us() + RNG_TIMEOUT_US;
    while (len) {
        uint32_t status = mmio_read(RNG_INT_STATUS);
        if (status & RNG_FAILURES) {
            failed = true;
            return E_IO;
        }
        if (mmio_read(RNG_FIFO_COUNT) & RNG_FIFO_COUNT_MASK) {
            uint32_t word = mmio_read(RNG_FIFO_DATA);
            size_t n = len < sizeof word ? len : sizeof word;
            const uint8_t *src = (const uint8_t *)&word;
            for (size_t i = 0; i < n; i++)
                dst[i] = src[i];
            dst += n;
            len -= n;
            deadline = timer_us() + RNG_TIMEOUT_US;
        } else if (timer_us() >= deadline) {
            return E_AGAIN;
        } else {
            __asm__ volatile("yield");
        }
    }
    return 0;
}
