/* Native application loader (see elfload.h). Original code. */
#include "elfload.h"

#ifdef HOST_TEST
#include <string.h>
#include <stdio.h>
#define SAY(...) snprintf(why, (size_t)why_cap, __VA_ARGS__)
#else
#include "kprintf.h"
#define SAY(...) ksnprintf(why, (size_t)why_cap, __VA_ARGS__)
#endif

enum { ET_DYN = 3, EM_AARCH64 = 183, PT_LOAD = 1, PT_DYNAMIC = 2, PT_INTERP = 3 };
enum { DT_NULL = 0, DT_NEEDED = 1, DT_RELA = 7, DT_RELASZ = 8, DT_RELAENT = 9, DT_REL = 17, DT_RELR = 36 };
enum { R_AARCH64_NONE = 0, R_AARCH64_RELATIVE = 1027 };
#define PAGE 4096u

/* Little-endian reads that need no alignment. */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | (uint32_t)le16(p + 2) << 16; }
static uint64_t le64(const uint8_t *p) { return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32; }
static void put64(uint8_t *p, uint64_t v)
{
    for (int i = 0; i < 8; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

int elf_load(const uint8_t *f, size_t len, void *(*alloc)(size_t), struct elf_image *out, char *why,
             int why_cap)
{
    memset(out, 0, sizeof *out);
    if (len < 64 || f[0] != 0x7f || f[1] != 'E' || f[2] != 'L' || f[3] != 'F')
        return SAY("not a program (no ELF header)"), -1;
    if (f[4] != 2 || f[5] != 1 || le16(f + 18) != EM_AARCH64)
        return SAY("not a 64-bit AArch64 program"), -1;
    if (le16(f + 16) != ET_DYN)
        return SAY("not position-independent (build it with sdk/app.mk)"), -1;
    uint64_t phoff = le64(f + 32), entry = le64(f + 24);
    uint16_t phentsize = le16(f + 54), phnum = le16(f + 56);
    if (phentsize != 56 || phnum == 0 || phoff > len || (uint64_t)phnum * 56 > len - phoff)
        return SAY("damaged (program headers)"), -1;

    /* the span of the loadable segments */
    uint64_t lo = UINT64_MAX, hi = 0;
    const uint8_t *dyn = NULL;
    for (int i = 0; i < phnum; i++) {
        const uint8_t *ph = f + phoff + 56u * (unsigned)i;
        uint32_t type = le32(ph);
        uint64_t off = le64(ph + 8), va = le64(ph + 16), fsz = le64(ph + 32), msz = le64(ph + 40);
        if (type == PT_INTERP)
            return SAY("needs a dynamic linker"), -1;
        if (type == PT_DYNAMIC)
            dyn = ph;
        if (type != PT_LOAD)
            continue;
        if (fsz <= msz && msz > ELF_MAX_IMAGE)
            return SAY("too big"), -1;
        if (fsz > msz || off > len || fsz > len - off || va > ELF_MAX_IMAGE)
            return SAY("damaged (segment)"), -1;
        if (va < lo)
            lo = va;
        if (va + msz > hi)
            hi = va + msz;
    }
    if (hi == 0)
        return SAY("nothing to load"), -1;
    if (lo != 0)
        return SAY("its first segment is not at address 0"), -1;
    size_t size = (size_t)((hi + PAGE - 1) & ~(uint64_t)(PAGE - 1));
    if (size > ELF_MAX_IMAGE)
        return SAY("too big (over %u MB)", ELF_MAX_IMAGE >> 20), -1;
    if (entry >= size)
        return SAY("its entry point is outside it"), -1;

    uint8_t *mem = alloc(size + PAGE);
    if (!mem)
        return SAY("not enough memory (%u KB)", (unsigned)(size >> 10)), -1;
    uint8_t *base = (uint8_t *)(((uintptr_t)mem + PAGE - 1) & ~(uintptr_t)(PAGE - 1));
    memset(base, 0, size);
    for (int i = 0; i < phnum; i++) {
        const uint8_t *ph = f + phoff + 56u * (unsigned)i;
        if (le32(ph) == PT_LOAD)
            memcpy(base + le64(ph + 16), f + le64(ph + 8), (size_t)le64(ph + 32));
    }
    out->mem = mem;
    out->base = base;
    out->size = size;
    out->entry = (uintptr_t)base + (uintptr_t)entry;

    /* relocations: only R_AARCH64_RELATIVE (base + addend) */
    if (dyn) {
        uint64_t dva = le64(dyn + 16), dsz = le64(dyn + 40);
        if (dva > size || dsz > size - dva)
            return SAY("damaged (dynamic section)"), -1;
        uint64_t rela = 0, relasz = 0, relaent = 24;
        for (uint64_t o = 0; o + 16 <= dsz; o += 16) {
            uint64_t tag = le64(base + dva + o), val = le64(base + dva + o + 8);
            if (tag == DT_NULL)
                break;
            if (tag == DT_RELA)
                rela = val;
            else if (tag == DT_RELASZ)
                relasz = val;
            else if (tag == DT_RELAENT)
                relaent = val;
            else if (tag == DT_NEEDED)
                return SAY("needs a shared library"), -1;
            else if (tag == DT_REL || tag == DT_RELR)
                return SAY("uses a relocation format Ninefold does not read"), -1;
        }
        if (relaent != 24 || rela > size || relasz > size - rela)
            return SAY("damaged (relocations)"), -1;
        for (uint64_t o = 0; o + 24 <= relasz; o += 24) {
            const uint8_t *r = base + rela + o;
            uint64_t where = le64(r), info = le64(r + 8), addend = le64(r + 16);
            uint32_t type = (uint32_t)info;
            if (type == R_AARCH64_NONE)
                continue;
            if (type != R_AARCH64_RELATIVE || (info >> 32) != 0)
                return SAY("needs a symbol from elsewhere (relocation %u)", type), -1;
            if (where > size - 8 || addend > size)
                return SAY("damaged relocation"), -1;
            put64(base + where, (uint64_t)(uintptr_t)base + addend);
            out->relocs++;
        }
    }
    return 0;
}
