/* Allocator and RAM self-test, run at boot and from Special > Memory Test. */
#include "memtest.h"
#include "heap.h"
#include "pmm.h"
#include "kprintf.h"
#include "timer.h"

static uint64_t rng = 0x9e3779b97f4a7c15ull;
static uint64_t rnd(void)
{
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return rng;
}

static bool test_pages(int count, size_t pages_each)
{
    uint64_t blocks[64];
    count = MIN(count, 64);
    for (int i = 0; i < count; i++) {
        blocks[i] = pmm_alloc(pages_each);
        if (!blocks[i]) {
            kprintf("memtest: pmm_alloc(%lu) failed\n", (uint64_t)pages_each);
            return false;
        }
        uint64_t *w = (uint64_t *)(uintptr_t)blocks[i];
        for (size_t k = 0; k < pages_each * PAGE_SIZE / 8; k++)
            w[k] = blocks[i] ^ (k * 0x0101010101010101ull);
    }
    bool ok = true;
    for (int i = 0; i < count; i++) {
        uint64_t *w = (uint64_t *)(uintptr_t)blocks[i];
        for (size_t k = 0; k < pages_each * PAGE_SIZE / 8; k++)
            if (w[k] != (blocks[i] ^ (k * 0x0101010101010101ull))) {
                kprintf("memtest: mismatch at %lx\n", blocks[i] + k * 8);
                ok = false;
                break;
            }
        pmm_free(blocks[i], pages_each);
    }
    return ok;
}

static bool test_heap(int rounds)
{
    enum { N = 256 };
    static uint8_t *ptr[N];
    static size_t len[N];
    bool ok = true;

    for (int r = 0; r < rounds; r++) {
        int i = (int)(rnd() % N);
        if (ptr[i]) {
            for (size_t k = 0; k < len[i]; k++)
                if (ptr[i][k] != (uint8_t)(i + k)) {
                    kprintf("memtest: heap block %d corrupted\n", i);
                    ok = false;
                    break;
                }
            kfree(ptr[i]);
            ptr[i] = NULL;
        } else {
            len[i] = (rnd() & 7) == 0 ? (size_t)(rnd() % 20000) : (size_t)(rnd() % 600);
            ptr[i] = kmalloc(len[i]);
            if (!ptr[i]) {
                kprintf("memtest: kmalloc(%lu) failed\n", (uint64_t)len[i]);
                return false;
            }
            for (size_t k = 0; k < len[i]; k++)
                ptr[i][k] = (uint8_t)(i + k);
        }
    }
    for (int i = 0; i < N; i++) {
        kfree(ptr[i]);
        ptr[i] = NULL;
    }
    return ok;
}

bool memtest_run(void)
{
    uint64_t t0 = timer_us();
    size_t free0 = pmm_free_pages();
    size_t heap0 = heap_bytes_in_use();

    bool ok = test_pages(64, 1) && test_pages(16, 64) && test_heap(20000);
    /* Slab pages stay with the heap after the test (so free pages may
     * drop a little); every byte handed out must have been returned. */
    if (heap_bytes_in_use() != heap0) {
        kprintf("memtest: heap leak (%lu bytes)\n", (uint64_t)(heap_bytes_in_use() - heap0));
        ok = false;
    }

    kprintf("memtest: %s in %lu ms (free pages %lu -> %lu)\n", ok ? "PASSED" : "FAILED",
            (timer_us() - t0) / 1000, (uint64_t)free0, (uint64_t)pmm_free_pages());
    return ok;
}
