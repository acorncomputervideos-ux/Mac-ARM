/* Host unit test for src/kernel/fdt.c: parses a DTB with the Pi 400's
 * memory layout (two RAM ranges, 2 address cells, 1 size cell). */
#include <stdio.h>
#include <stdlib.h>
#include "memmap.h"

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s file.dtb\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    static unsigned char buf[65536] __attribute__((aligned(8)));
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);

    int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s\n", #c); fails++; } } while (0)
    CHECK(fdt_valid(buf));
    CHECK(fdt_totalsize(buf) == n);

    struct mem_region r[8];
    int nr = fdt_memory(buf, r, 8);
    CHECK(nr == 2);
    CHECK(r[0].base == 0x0 && r[0].size == 0x3b400000);
    CHECK(r[1].base == 0x40000000 && r[1].size == 0xbc000000);

    int nres = fdt_memreserve(buf, r, 8);
    CHECK(nres == 1 && r[0].base == 0 && r[0].size == 0x1000);

    printf(fails ? "fdt: %d failure(s)\n" : "fdt: all tests passed\n", fails);
    return fails != 0;
}
