/* VideoCore mailbox (property channel).
 *
 * The buffer lives in cacheable RAM, so it is cleaned to memory before the
 * GPU reads it and invalidated before the ARM reads the reply. It is passed
 * as a GPU bus address through the 0xC0000000 alias (uncached, maps to ARM
 * physical 0..1 GiB on both BCM2837 and BCM2711). */
#include "mbox.h"
#include "mmio.h"
#include "cache.h"

#define GPU_UNCACHED_ALIAS 0xC0000000u

#define MBOX_BASE   0x0000B880
#define MBOX_READ   (MBOX_BASE + 0x00)
#define MBOX_STATUS (MBOX_BASE + 0x18)
#define MBOX_WRITE  (MBOX_BASE + 0x20)
#define MBOX_FULL   0x80000000
#define MBOX_EMPTY  0x40000000

/* 64-byte aligned and sized: occupies whole cache lines, shares none. */
volatile uint32_t mbox[64] __attribute__((aligned(64)));

bool mbox_call(uint8_t ch)
{
    uint32_t msg = ((uint32_t)(uintptr_t)mbox | GPU_UNCACHED_ALIAS) | (ch & 0xF);

    dcache_clean_invalidate_range((uintptr_t)mbox, sizeof(mbox));
    while (mmio_read(MBOX_STATUS) & MBOX_FULL)
        ;
    mmio_write(MBOX_WRITE, msg);

    for (;;) {
        while (mmio_read(MBOX_STATUS) & MBOX_EMPTY)
            ;
        if (mmio_read(MBOX_READ) == msg) {
            dcache_invalidate_range((uintptr_t)mbox, sizeof(mbox));
            return mbox[1] == MBOX_RESPONSE;
        }
    }
}

bool mbox_tag(uint32_t tag, uint32_t *v0, uint32_t *v1, int nin)
{
    mbox[0] = 8 * 4;
    mbox[1] = MBOX_REQUEST;
    mbox[2] = tag;
    mbox[3] = 8;              /* value buffer size */
    mbox[4] = 0;              /* request */
    mbox[5] = nin > 0 ? *v0 : 0;
    mbox[6] = nin > 1 ? *v1 : 0;
    mbox[7] = MBOX_TAG_LAST;
    if (!mbox_call(MBOX_CH_PROP))
        return false;
    *v0 = mbox[5];
    *v1 = mbox[6];
    return true;
}
