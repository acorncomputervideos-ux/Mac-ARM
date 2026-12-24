/* Minimal flattened device tree (DTB) reader: just enough to find RAM.
 * Format: Devicetree Specification v0.4, chapter 5. All values big-endian. */
#include "memmap.h"

#define FDT_MAGIC      0xd00dfeed
#define FDT_BEGIN_NODE 1
#define FDT_END_NODE   2
#define FDT_PROP       3
#define FDT_NOP        4
#define FDT_END        9

static uint32_t be32(const void *p)
{
    const uint8_t *b = p;
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
}

static uint64_t be_cells(const uint8_t *p, int cells)
{
    uint64_t v = 0;
    for (int i = 0; i < cells; i++)
        v = (v << 32) | be32(p + 4 * i);
    return v;
}

static bool str_eq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static bool is_memory_node(const char *name)
{
    const char *m = "memory";
    while (*m && *name == *m) { name++; m++; }
    return !*m && (*name == 0 || *name == '@');
}

bool fdt_valid(const void *fdt)
{
    return fdt && be32(fdt) == FDT_MAGIC;
}

uint32_t fdt_totalsize(const void *fdt)
{
    return be32((const uint8_t *)fdt + 4);
}

int fdt_memory(const void *fdt, struct mem_region *out, int max)
{
    const uint8_t *base = fdt;
    const uint8_t *p = base + be32(base + 8);            /* off_dt_struct  */
    const char *strings = (const char *)base + be32(base + 12);
    const uint8_t *end = base + fdt_totalsize(fdt);
    int depth = 0, n = 0;
    int addr_cells = 2, size_cells = 1;                   /* root defaults */
    bool in_memory = false;

    while (p < end) {
        uint32_t tok = be32(p);
        p += 4;
        switch (tok) {
        case FDT_BEGIN_NODE: {
            const char *name = (const char *)p;
            depth++;
            in_memory = depth == 2 && is_memory_node(name);
            while (*p) p++;
            p = (const uint8_t *)(((uintptr_t)p + 4) & ~3ul);
            break;
        }
        case FDT_END_NODE:
            depth--;
            in_memory = false;
            break;
        case FDT_PROP: {
            uint32_t len = be32(p), nameoff = be32(p + 4);
            const uint8_t *val = p + 8;
            const char *pname = strings + nameoff;
            if (depth == 1 && str_eq(pname, "#address-cells"))
                addr_cells = (int)be32(val);
            else if (depth == 1 && str_eq(pname, "#size-cells"))
                size_cells = (int)be32(val);
            else if (in_memory && str_eq(pname, "reg")) {
                uint32_t stride = 4u * (uint32_t)(addr_cells + size_cells);
                for (uint32_t off = 0; off + stride <= len && n < max; off += stride) {
                    out[n].base = be_cells(val + off, addr_cells);
                    out[n].size = be_cells(val + off + 4 * addr_cells, size_cells);
                    if (out[n].size)
                        n++;
                }
            }
            p = val + ((len + 3) & ~3u);
            break;
        }
        case FDT_NOP:
            break;
        case FDT_END:
        default:
            return n;
        }
    }
    return n;
}

const uint8_t *fdt_property(const void *fdt, const char *name, uint32_t *len)
{
    const uint8_t *base = fdt, *p = base + be32(base + 8), *end = base + fdt_totalsize(fdt);
    const char *strings = (const char *)base + be32(base + 12);
    while (p + 4 <= end) {
        uint32_t tok = be32(p);
        p += 4;
        if (tok == FDT_BEGIN_NODE) {
            while (p < end && *p) p++;
            p = (const uint8_t *)(((uintptr_t)p + 4) & ~3ul);
        } else if (tok == FDT_PROP && p + 8 <= end) {
            *len = be32(p);
            if (*len > (size_t)(end - p) - 8)
                return NULL;
            if (str_eq(strings + be32(p + 4), name))
                return p + 8;
            p += 8 + ((*len + 3) & ~3u);
        } else if (tok != FDT_NOP && tok != FDT_END_NODE) {
            return NULL;
        }
    }
    return NULL;
}

int fdt_memreserve(const void *fdt, struct mem_region *out, int max)
{
    const uint8_t *p = (const uint8_t *)fdt + be32((const uint8_t *)fdt + 16);
    int n = 0;
    for (;;) {
        uint64_t a = be_cells(p, 2), s = be_cells(p + 8, 2);
        p += 16;
        if (!a && !s)
            break;
        if (n < max) {
            out[n].base = a;
            out[n].size = s;
            n++;
        }
    }
    return n;
}
