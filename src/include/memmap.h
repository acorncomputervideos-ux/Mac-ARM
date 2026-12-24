#pragma once
#include "types.h"

#define PAGE_SIZE   4096ul
#define PAGE_SHIFT  12
#define MAX_PHYS    (8ull << 30)      /* allocator covers up to 8 GiB */
#define MAX_REGIONS 8

struct mem_region { uint64_t base, size; };

/* Usable RAM as reported by the device tree (or derived from the mailbox). */
struct memmap {
    struct mem_region ram[MAX_REGIONS];
    int nram;
    struct mem_region reserved[MAX_REGIONS];   /* DTB /memreserve/ etc. */
    int nreserved;
    bool from_dtb;
    uint64_t dtb_base, dtb_size;
};

extern struct memmap memmap;

/* Fill memmap from the DTB at `dtb`, falling back to mailbox data. */
void memmap_init(uint64_t dtb);
uint64_t memmap_total_ram(void);

/* fdt.c */
bool fdt_valid(const void *fdt);
uint32_t fdt_totalsize(const void *fdt);
int fdt_memory(const void *fdt, struct mem_region *out, int max);
/* The first property of that name anywhere in the tree, or NULL. */
const uint8_t *fdt_property(const void *fdt, const char *name, uint32_t *len);
int fdt_memreserve(const void *fdt, struct mem_region *out, int max);
