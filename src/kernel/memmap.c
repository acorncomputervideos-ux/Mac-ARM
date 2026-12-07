/* Discover usable RAM: device tree first, mailbox/revision code as fallback. */
#include "memmap.h"
#include "board.h"
#include "kprintf.h"

struct memmap memmap;

static void add_ram(uint64_t base, uint64_t size)
{
    if (size && memmap.nram < MAX_REGIONS) {
        memmap.ram[memmap.nram].base = base;
        memmap.ram[memmap.nram].size = size;
        memmap.nram++;
    }
}

uint64_t memmap_total_ram(void)
{
    uint64_t t = 0;
    for (int i = 0; i < memmap.nram; i++)
        t += memmap.ram[i].size;
    return t;
}

void memmap_init(uint64_t dtb)
{
    const void *fdt = (const void *)(uintptr_t)dtb;

    /* The DTB must lie in low RAM; anything else is not a DTB pointer. */
    if (dtb && dtb < (1ull << 30) && fdt_valid(fdt)) {
        memmap.dtb_base = dtb;
        memmap.dtb_size = fdt_totalsize(fdt);
        memmap.nram = fdt_memory(fdt, memmap.ram, MAX_REGIONS);
        memmap.nreserved = fdt_memreserve(fdt, memmap.reserved, MAX_REGIONS);
        memmap.from_dtb = memmap.nram > 0;
    }

    if (!memmap.from_dtb) {
        /* Fallback. Low region from the mailbox; on BCM2711 the remaining
         * RAM sits at 1 GiB..4 GiB (minus the peripheral window at
         * 0xFC000000) and above 4 GiB on 8 GB boards. */
        memmap.nram = 0;
        add_ram(board.arm_mem_base, board.arm_mem_size);
        uint64_t total = (uint64_t)board.ram_mb << 20;
        if (board.soc == SOC_BCM2711 && total > (1ull << 30)) {
            uint64_t top = MIN(total, 0xFC000000ull);
            add_ram(1ull << 30, top - (1ull << 30));
            if (total > (4ull << 30))
                add_ram(4ull << 30, total - (4ull << 30));
        }
    }

    kprintf("memmap: %s, %d RAM region(s):\n", memmap.from_dtb ? "from device tree" : "from mailbox (no DTB)", memmap.nram);
    for (int i = 0; i < memmap.nram; i++)
        kprintf("  RAM %010lx - %010lx  (%lu MB)\n", memmap.ram[i].base,
                memmap.ram[i].base + memmap.ram[i].size - 1, memmap.ram[i].size >> 20);
    for (int i = 0; i < memmap.nreserved; i++)
        kprintf("  reserved %010lx + %lx\n", memmap.reserved[i].base, memmap.reserved[i].size);
    if (memmap.dtb_size)
        kprintf("  DTB %010lx + %lx\n", memmap.dtb_base, memmap.dtb_size);
}
