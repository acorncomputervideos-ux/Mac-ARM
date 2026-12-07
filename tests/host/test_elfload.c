/* Host test of the native application loader (src/kernel/elfload.c),
 * original code. It loads a real application built by sdk/app.mk, checks
 * every relocation against llvm-readelf's view of the file (the addends
 * are read independently here), then damages copies of the file in the
 * ways the loader must refuse.
 *
 *     test_elfload APP.elf
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "elfload.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static uint8_t *file;
static size_t flen;
static int allocs;

static void *count_alloc(size_t n) { allocs++; return malloc(n); }
static void *no_alloc(size_t n) { (void)n; return NULL; }

static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t rd16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static void wr64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }
static void wr32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void wr16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }

/* The section named `name` (via the section headers, which the loader
 * never reads): its file offset and size. */
static int section(const char *name, uint64_t *off, uint64_t *size, uint64_t *addr)
{
    uint64_t shoff = rd64(file + 40);
    uint16_t shentsize = rd16(file + 58), shnum = rd16(file + 60), shstrndx = rd16(file + 62);
    const uint8_t *strs = file + rd64(file + shoff + (uint64_t)shstrndx * shentsize + 24);
    for (int i = 0; i < shnum; i++) {
        const uint8_t *sh = file + shoff + (uint64_t)i * shentsize;
        if (strcmp((const char *)strs + rd32(sh), name) == 0) {
            *addr = rd64(sh + 16);
            *off = rd64(sh + 24);
            *size = rd64(sh + 32);
            return 1;
        }
    }
    return 0;
}

/* Load a damaged copy: `damage` edits it; the loader must refuse it. */
static int refused(void (*damage)(uint8_t *, size_t *), const char *expect)
{
    uint8_t *c = malloc(flen);
    size_t n = flen;
    memcpy(c, file, flen);
    damage(c, &n);
    struct elf_image img;
    char why[96] = "";
    int r = elf_load(c, n, malloc, &img, why, sizeof why);
    if (img.mem)
        free(img.mem);
    free(c);
    if (r == 0 || !strstr(why, expect)) {
        printf("  expected \"%s\", got %d \"%s\"\n", expect, r, why);
        return 0;
    }
    return 1;
}

static void truncate_header(uint8_t *f, size_t *n) { (void)f; *n = 40; }
static void bad_magic(uint8_t *f, size_t *n) { (void)n; f[1] = 'X'; }
static void wrong_machine(uint8_t *f, size_t *n) { (void)n; wr16(f + 18, 62); }   /* x86-64 */
static void big_endian(uint8_t *f, size_t *n) { (void)n; f[5] = 2; }
static void fixed_address(uint8_t *f, size_t *n) { (void)n; wr16(f + 16, 2); }    /* ET_EXEC */
static void phdrs_past_end(uint8_t *f, size_t *n) { (void)n; wr64(f + 32, (uint64_t)*n - 8); }

static uint8_t *phdr(uint8_t *f, uint32_t type)
{
    for (int i = 0; i < rd16(f + 56); i++) {
        uint8_t *ph = f + rd64(f + 32) + 56u * (unsigned)i;
        if (rd32(ph) == type)
            return ph;
    }
    return NULL;
}
static uint8_t *last_load(uint8_t *f)
{
    uint8_t *last = NULL;
    for (int i = 0; i < rd16(f + 56); i++) {
        uint8_t *ph = f + rd64(f + 32) + 56u * (unsigned)i;
        if (rd32(ph) == 1)
            last = ph;
    }
    return last;
}
static void interp(uint8_t *f, size_t *n) { (void)n; wr32(phdr(f, 6), 3); }      /* PHDR -> INTERP */
static void segment_past_end(uint8_t *f, size_t *n) { wr64(last_load(f) + 32, (uint64_t)*n); }
static void huge_segment(uint8_t *f, size_t *n) { (void)n; wr64(last_load(f) + 40, 64u << 20); }
static void entry_outside(uint8_t *f, size_t *n) { (void)n; wr64(f + 24, 32u << 20); }

/* the dynamic section and the relocations, in the file */
static uint8_t *dyn_tag(uint8_t *f, uint64_t tag)
{
    uint8_t *d = phdr(f, 2);
    uint8_t *p = f + rd64(d + 8);
    for (; rd64(p) != 0; p += 16)
        if (rd64(p) == tag)
            return p;
    return NULL;
}
static uint8_t *first_rela(uint8_t *f)
{
    uint64_t off, size, addr;
    (void)f;
    section(".rela.dyn", &off, &size, &addr);
    return f + off;
}
static void needs_library(uint8_t *f, size_t *n) { (void)n; wr64(dyn_tag(f, 21), 1); }     /* DEBUG -> NEEDED */
static void uses_relr(uint8_t *f, size_t *n) { (void)n; wr64(dyn_tag(f, 9), 36); }        /* RELAENT -> RELR */
static void needs_symbol(uint8_t *f, size_t *n) { (void)n; wr64(first_rela(f) + 8, (1ull << 32) | 257); }
static void reloc_outside(uint8_t *f, size_t *n) { (void)n; wr64(first_rela(f), 32u << 20); }
static void relocs_outside(uint8_t *f, size_t *n) { (void)n; wr64(dyn_tag(f, 8) + 8, 1u << 30); }

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_elfload APP.elf\n"); return 2; }
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 2; }
    fseek(fp, 0, SEEK_END);
    flen = (size_t)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    file = malloc(flen);
    if (fread(file, 1, flen, fp) != flen) { perror("read"); return 2; }
    fclose(fp);

    /* the real thing */
    struct elf_image img;
    char why[96] = "";
    CHECK(elf_load(file, flen, count_alloc, &img, why, sizeof why) == 0);
    CHECK(allocs == 1 && img.mem && ((uintptr_t)img.base & 4095) == 0);
    CHECK(img.base >= (uint8_t *)img.mem && img.base < (uint8_t *)img.mem + 4096);
    CHECK(img.size % 4096 == 0 && img.entry > (uintptr_t)img.base && img.entry < (uintptr_t)img.base + img.size);
    CHECK(img.entry - (uintptr_t)img.base == rd64(file + 24));

    /* .text arrived intact */
    uint64_t off, size, addr;
    CHECK(section(".text", &off, &size, &addr));
    CHECK(memcmp(img.base + addr, file + off, (size_t)size) == 0);
    /* .bss is zero */
    if (section(".bss", &off, &size, &addr))
        for (uint64_t i = 0; i < size; i++)
            if (img.base[addr + i]) { CHECK(!"bss zeroed"); break; }

    /* every relocation: the word at its place is base + its addend */
    CHECK(section(".rela.dyn", &off, &size, &addr));
    int n = 0;
    for (uint64_t o = 0; o + 24 <= size; o += 24) {
        const uint8_t *r = file + off + o;
        CHECK((uint32_t)rd64(r + 8) == 1027);
        CHECK(rd64(img.base + rd64(r)) == (uint64_t)(uintptr_t)img.base + rd64(r + 16));
        n++;
    }
    CHECK(n > 0 && img.relocs == n);
    printf("elfload: %s: %zu KB image, %d relocations, entry at +%#lx\n", argv[1], img.size >> 10, n,
           (unsigned long)(img.entry - (uintptr_t)img.base));
    free(img.mem);

    /* out of memory: refused, nothing to free */
    CHECK(elf_load(file, flen, no_alloc, &img, why, sizeof why) == -1 && !img.mem && strstr(why, "memory"));

    /* damaged and unsuitable files */
    CHECK(refused(truncate_header, "no ELF header"));
    CHECK(refused(bad_magic, "no ELF header"));
    CHECK(refused(wrong_machine, "AArch64"));
    CHECK(refused(big_endian, "AArch64"));
    CHECK(refused(fixed_address, "position-independent"));
    CHECK(refused(phdrs_past_end, "program headers"));
    CHECK(refused(interp, "dynamic linker"));
    CHECK(refused(segment_past_end, "damaged segment"));
    CHECK(refused(huge_segment, "damaged segment"));
    CHECK(refused(entry_outside, "entry point"));
    CHECK(refused(needs_library, "shared library"));
    CHECK(refused(uses_relr, "relocation format"));
    CHECK(refused(needs_symbol, "symbol"));
    CHECK(refused(reloc_outside, "damaged relocation"));
    CHECK(refused(relocs_outside, "damaged relocations"));

    free(file);
    if (fails) {
        printf("elfload: %d check(s) FAILED\n", fails);
        return 1;
    }
    printf("elfload: all checks passed\n");
    return 0;
}
