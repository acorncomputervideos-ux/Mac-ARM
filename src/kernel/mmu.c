/*
 * Identity-mapped page tables, 4 KiB granule, 39-bit VA (3 levels).
 *
 *   L1: 512 x 1 GiB entries.  Entries 0-3 point to L2 tables (2 MiB
 *       blocks) so the first 4 GiB can mix RAM, GPU memory and MMIO.
 *       Higher entries are 1 GiB blocks (RAM above 4 GiB, PCIe window).
 *
 * Memory types (MAIR_EL1):
 *   0 Device-nGnRnE      peripherals (never executable)
 *   1 Normal WB RA/WA    RAM
 *   2 Normal NC          GPU memory incl. framebuffer (never executable)
 */
#include "mmu.h"
#include "board.h"
#include "cache.h"
#include "memmap.h"
#include "kprintf.h"
#include "mmio.h"

#define ATTR_DEVICE 0
#define ATTR_NORMAL 1
#define ATTR_NC     2

#define MAIR_VALUE ((0x00ull << (8 * ATTR_DEVICE)) | \
                    (0xffull << (8 * ATTR_NORMAL)) | \
                    (0x44ull << (8 * ATTR_NC)))

#define PTE_VALID    (1ull << 0)
#define PTE_TABLE    (1ull << 1)          /* at L1/L2: table descriptor */
#define PTE_ATTR(i)  ((uint64_t)(i) << 2)
#define PTE_SH_INNER (3ull << 8)
#define PTE_AF       (1ull << 10)
#define PTE_PXN      (1ull << 53)
#define PTE_UXN      (1ull << 54)

#define BLOCK_2M     (2ull << 20)
#define BLOCK_1G     (1ull << 30)

static uint64_t l1[512]    __attribute__((aligned(4096)));
static uint64_t l2[4][512] __attribute__((aligned(4096)));
static bool enabled;

static bool overlaps(uint64_t a, uint64_t as, uint64_t b, uint64_t bs)
{
    return a < b + bs && b < a + as;
}

static bool is_device(uint64_t a, uint64_t size)
{
    if (board.soc == SOC_BCM2711)
        return overlaps(a, size, 0xFC000000ull, 0x04000000ull) ||   /* SoC + ARM local + GIC */
               overlaps(a, size, 0x600000000ull, BLOCK_1G);        /* PCIe outbound window  */
    return overlaps(a, size, 0x3F000000ull, 0x01000000ull) ||       /* SoC peripherals       */
           overlaps(a, size, 0x40000000ull, BLOCK_2M);              /* ARM local peripherals */
}

static bool is_ram(uint64_t a, uint64_t size)
{
    for (int i = 0; i < memmap.nram; i++)
        if (overlaps(a, size, memmap.ram[i].base, memmap.ram[i].size))
            return true;
    return false;
}

static uint64_t block_desc(uint64_t a, uint64_t size)
{
    if (is_device(a, size))
        return a | PTE_VALID | PTE_ATTR(ATTR_DEVICE) | PTE_AF | PTE_PXN | PTE_UXN;
    if (board.vc_mem_size && overlaps(a, size, board.vc_mem_base, board.vc_mem_size))
        return a | PTE_VALID | PTE_ATTR(ATTR_NC) | PTE_SH_INNER | PTE_AF | PTE_PXN | PTE_UXN;
    if (is_ram(a, size))
        return a | PTE_VALID | PTE_ATTR(ATTR_NORMAL) | PTE_SH_INNER | PTE_AF;
    return 0;                       /* unmapped: any access faults */
}

void mmu_init(void)
{
    for (int g = 0; g < 512; g++) {
        uint64_t a = (uint64_t)g * BLOCK_1G;
        if (g < 4) {
            for (int i = 0; i < 512; i++)
                l2[g][i] = block_desc(a + (uint64_t)i * BLOCK_2M, BLOCK_2M);
            l1[g] = (uint64_t)(uintptr_t)l2[g] | PTE_VALID | PTE_TABLE;
        } else {
            l1[g] = block_desc(a, BLOCK_1G);
        }
    }

    /* Physical address size from ID_AA64MMFR0_EL1.PARange, capped at 48 bits. */
    uint64_t parange = READ_SYSREG(id_aa64mmfr0_el1) & 0xf;
    if (parange > 5)
        parange = 5;

    uint64_t tcr = (25ull << 0)     /* T0SZ: 39-bit VA            */
                 | (1ull << 8)      /* IRGN0: WB RA/WA            */
                 | (1ull << 10)     /* ORGN0: WB RA/WA            */
                 | (3ull << 12)     /* SH0: inner shareable       */
                 | (0ull << 14)     /* TG0: 4 KiB                 */
                 | (1ull << 23)     /* EPD1: no TTBR1 walks       */
                 | (parange << 32); /* IPS                        */

    /* Caches were off: discard any stale lines before turning them on. */
    dcache_invalidate_all();
    __asm__ volatile("dsb sy; isb" ::: "memory");
    mmu_enable((uint64_t)(uintptr_t)l1, tcr, MAIR_VALUE);
    enabled = true;

    kprintf("mmu: on, 39-bit VA, PA range %u, D+I caches enabled\n", (unsigned)parange);
}

bool mmu_enabled(void) { return enabled; }

/* Remap [base, base+size) as Normal non-cacheable (2 MiB granularity). */
void mmu_map_noncacheable(uint64_t base, uint64_t size)
{
    uint64_t a = base & ~(BLOCK_2M - 1);
    dcache_clean_invalidate_range(base, size);
    for (; a < base + size && a < (4ull << 30); a += BLOCK_2M) {
        uint64_t *e = &l2[a >> 30][(a >> 21) & 511];
        *e = a | PTE_VALID | PTE_ATTR(ATTR_NC) | PTE_SH_INNER | PTE_AF | PTE_PXN | PTE_UXN;
    }
    tlb_invalidate_all();
}

const char *mmu_attr_name(uint64_t a)
{
    uint64_t e = a < (4ull << 30) ? l2[a >> 30][(a >> 21) & 511] : l1[(a >> 30) & 511];
    if (!(e & PTE_VALID))
        return "unmapped";
    switch ((e >> 2) & 7) {
    case ATTR_DEVICE: return "device";
    case ATTR_NORMAL: return "normal-WB";
    case ATTR_NC:     return "normal-NC";
    default:          return "?";
    }
}
