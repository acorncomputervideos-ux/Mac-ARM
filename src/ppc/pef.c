/*
 * The PEF loader (see pef.h, docs/PPC.md). Original code, written from
 * Apple's published description of the format ("Mac OS Runtime
 * Architectures", chapter 8). All values in a container are big-endian.
 *
 *   container header      40 bytes: 'Joy!' 'peff' 'pwpc', version 1, ...,
 *                         section count, instantiated section count
 *   section headers       28 bytes each
 *   section names, then the sections' contents
 *
 * The loader section holds a 56-byte header (entry points, import and
 * relocation counts, where the strings and the export hash are), the
 * imported libraries (24 bytes each), the imported symbols (a word each:
 * class in the top byte, name offset below), a 12-byte relocation header
 * per section that has relocations, the relocation instructions (16-bit
 * words), the strings, and the export hash table, key table and symbol
 * table.
 */
#include "ppc/pef.h"
#include "toolbox/memory.h"

#ifdef HOST_TEST
#include <stdio.h>
#include <string.h>
#define ksnprintf snprintf
#define kprintf(...) ((void)0)   /* the fuzz test loads thousands of damaged containers */
#else
#include "kprintf.h"
#endif

enum {
    SECT_CODE = 0, SECT_DATA = 1, SECT_PATTERN = 2, SECT_CONST = 3, SECT_LOADER = 4,
    SECT_DEBUG = 5, SECT_EXECDATA = 6, SECT_EXCEPTION = 7, SECT_TRACEBACK = 8,
};

#define MAX_IMPORTS 8192
#define MAX_SECTION (64u << 20)

bool pef_is_container(const uint8_t *d, uint32_t len)
{
    return len >= 40 && be32(d) == FOUR_CC('J', 'o', 'y', '!') && be32(d + 4) == FOUR_CC('p', 'e', 'f', 'f') &&
           be32(d + 8) == FOUR_CC('p', 'w', 'p', 'c');
}

/* ---- pattern-initialized data ---- */

/* An argument: 7 bits a byte, most significant first, the top bit set on
 * every byte but the last. */
static bool pat_arg(const uint8_t *p, uint32_t n, uint32_t *i, uint32_t *v)
{
    uint32_t x = 0;
    for (int k = 0; k < 5; k++) {
        if (*i >= n)
            return false;
        uint8_t b = p[(*i)++];
        x = x << 7 | (b & 0x7f);
        if (!(b & 0x80)) {
            *v = x;
            return true;
        }
    }
    return false;
}

/* Expand `n` bytes of pattern data into guest memory at `out`, which has
 * room for `cap` bytes. false if the data is broken. */
static bool unpack(const uint8_t *p, uint32_t n, uint32_t out, uint32_t cap)
{
    uint32_t i = 0, o = 0;
#define ROOM(k) do { if ((uint64_t)o + (k) > cap) return false; } while (0)
#define RAW(k) do { if ((uint64_t)i + (k) > n) return false; } while (0)
    while (i < n) {
        uint8_t op = p[i++];
        uint32_t count = op & 0x1f, a1 = 0, a2 = 0;
        if (!count && !pat_arg(p, n, &i, &count))
            return false;
        switch (op >> 5) {
        case 0:                                     /* Zero */
            ROOM(count);
            memset(Gn(out + o, count ? count : 1), 0, count);
            o += count;
            break;
        case 1:                                     /* BlockCopy */
            ROOM(count);
            RAW(count);
            memcpy(Gn(out + o, count ? count : 1), p + i, count);
            o += count;
            i += count;
            break;
        case 2:                                     /* RepeatedBlock: count bytes, written repeat+1 times */
            if (!pat_arg(p, n, &i, &a1))
                return false;
            RAW(count);
            for (uint64_t r = 0; r <= a1; r++) {
                ROOM(count);
                memcpy(Gn(out + o, count ? count : 1), p + i, count);
                o += count;
            }
            i += count;
            break;
        case 3:                                     /* InterleaveRepeatBlockWithBlockCopy */
        case 4: {                                   /* InterleaveRepeatBlockWithZero */
            if (!pat_arg(p, n, &i, &a1) || !pat_arg(p, n, &i, &a2))
                return false;
            uint32_t common = count, custom = a1, repeat = a2;
            const uint8_t *cdata = p + i;
            if (op >> 5 == 3) {
                RAW(common);
                i += common;
            }
            for (uint32_t r = 0; r <= repeat; r++) {
                ROOM(common);
                if (op >> 5 == 3)
                    memcpy(Gn(out + o, common ? common : 1), cdata, common);
                else
                    memset(Gn(out + o, common ? common : 1), 0, common);
                o += common;
                if (r == repeat)
                    break;
                RAW(custom);
                ROOM(custom);
                memcpy(Gn(out + o, custom ? custom : 1), p + i, custom);
                o += custom;
                i += custom;
            }
            break;
        }
        default:
            return false;
        }
    }
    return true;
#undef ROOM
#undef RAW
}

/* ---- relocations ---- */

struct reloc {
    struct pef_fragment *f;
    const uint8_t *ins;             /* the instructions (16-bit words) */
    uint32_t nins;
    uint32_t base, end;             /* the section being relocated */
    uint32_t addr;                  /* relocAddress */
    uint32_t import;                /* importIndex */
    uint32_t sect_c, sect_d;        /* sectionC, sectionD */
    const uint32_t *imports;
    uint32_t nimports;
    int depth;
    const char *bad;
};

static bool add_word(struct reloc *r, uint32_t v)
{
    if (r->addr < r->base || r->addr > r->end - 4 || r->addr + 4 > r->end) {
        r->bad = "a relocation outside its section";
        return false;
    }
    wr32(r->addr, rd32(r->addr) + v);
    r->addr += 4;
    return true;
}

static bool sect_addr(struct reloc *r, uint32_t i, uint32_t *a)
{
    if (i >= (uint32_t)r->f->nsect || !r->f->addr[i]) {
        r->bad = "a relocation naming a section that isn't loaded";
        return false;
    }
    *a = r->f->addr[i];
    return true;
}

static bool import_addr(struct reloc *r, uint32_t i, uint32_t *a)
{
    if (i >= r->nimports) {
        r->bad = "a relocation naming an import that isn't there";
        return false;
    }
    *a = r->imports[i];
    return true;
}

/* Run the instructions in words [from, to). */
static bool run_relocs(struct reloc *r, uint32_t from, uint32_t to)
{
    if (++r->depth > 4) {
        r->bad = "relocation repeats nested too deep";
        return false;
    }
    uint32_t pc = from;
    while (pc < to) {
        uint32_t at = pc;
        uint16_t w = be16(r->ins + 2 * pc++);
        uint32_t w2 = 0;
        if ((w >> 12) == 0xA || (w >> 12) == 0xB) {        /* the two-word forms */
            if (pc >= to) {
                r->bad = "a relocation instruction cut short";
                return false;
            }
            w2 = be16(r->ins + 2 * pc++);
        }
        r->f->nrelocs++;
        uint32_t a;
        if ((w >> 14) == 0) {                               /* RelocBySectDWithSkip */
            r->addr += 4 * ((w >> 6) & 0xff);
            for (uint32_t k = 0; k < (w & 0x3fu); k++)
                if (!add_word(r, r->sect_d))
                    return false;
        } else if ((w >> 13) == 2) {                        /* the run group */
            uint32_t run = (w & 0x1ffu) + 1;
            switch ((w >> 9) & 0xf) {
            case 0:                                         /* RelocBySectC */
                for (uint32_t k = 0; k < run; k++)
                    if (!add_word(r, r->sect_c))
                        return false;
                break;
            case 1:                                         /* RelocBySectD */
                for (uint32_t k = 0; k < run; k++)
                    if (!add_word(r, r->sect_d))
                        return false;
                break;
            case 2:                                         /* RelocTVector12 */
            case 3:                                         /* RelocTVector8 */
                for (uint32_t k = 0; k < run; k++) {
                    if (!add_word(r, r->sect_c) || !add_word(r, r->sect_d))
                        return false;
                    if (((w >> 9) & 0xf) == 2)
                        r->addr += 4;
                }
                break;
            case 4:                                         /* RelocVTable8 */
                for (uint32_t k = 0; k < run; k++) {
                    if (!add_word(r, r->sect_d))
                        return false;
                    r->addr += 4;
                }
                break;
            case 5:                                         /* RelocImportRun */
                for (uint32_t k = 0; k < run; k++) {
                    if (!import_addr(r, r->import, &a) || !add_word(r, a))
                        return false;
                    r->import++;
                }
                break;
            default:
                r->bad = "a relocation instruction Ninefold doesn't know";
                return false;
            }
        } else if ((w >> 13) == 3) {                        /* the small index group */
            uint32_t idx = w & 0x1ffu;
            switch ((w >> 9) & 0xf) {
            case 0:                                         /* RelocSmByImport */
                if (!import_addr(r, idx, &a) || !add_word(r, a))
                    return false;
                r->import = idx + 1;
                break;
            case 1:                                         /* RelocSmSetSectC */
                if (!sect_addr(r, idx, &r->sect_c))
                    return false;
                break;
            case 2:                                         /* RelocSmSetSectD */
                if (!sect_addr(r, idx, &r->sect_d))
                    return false;
                break;
            case 3:                                         /* RelocSmBySection */
                if (!sect_addr(r, idx, &a) || !add_word(r, a))
                    return false;
                break;
            default:
                r->bad = "a relocation instruction Ninefold doesn't know";
                return false;
            }
        } else if ((w >> 12) == 8) {                        /* RelocIncrPosition */
            r->addr += (w & 0xfffu) + 1;
        } else if ((w >> 12) == 9) {                        /* RelocSmRepeat */
            uint32_t block = ((w >> 8) & 0xfu) + 1, times = (w & 0xffu) + 1;
            if (block > at - from) {
                r->bad = "a relocation repeat with nothing before it";
                return false;
            }
            for (uint32_t k = 0; k < times; k++)
                if (!run_relocs(r, at - block, at))
                    return false;
        } else if ((w >> 10) == 0x28) {                     /* RelocSetPosition */
            r->addr = r->base + ((uint32_t)(w & 0x3ff) << 16 | w2);
        } else if ((w >> 10) == 0x29) {                     /* RelocLgByImport */
            uint32_t idx = (uint32_t)(w & 0x3ff) << 16 | w2;
            if (!import_addr(r, idx, &a) || !add_word(r, a))
                return false;
            r->import = idx + 1;
        } else if ((w >> 10) == 0x2c) {                     /* RelocLgRepeat */
            uint32_t block = ((w >> 6) & 0xfu) + 1, times = (uint32_t)(w & 0x3f) << 16 | w2;
            if (block > at - from) {
                r->bad = "a relocation repeat with nothing before it";
                return false;
            }
            if (times > 1u << 20) {
                r->bad = "a relocation repeat too long";
                return false;
            }
            for (uint32_t k = 0; k < times; k++)
                if (!run_relocs(r, at - block, at))
                    return false;
        } else if ((w >> 10) == 0x2d) {                     /* RelocLgSetOrBySection */
            uint32_t idx = (uint32_t)(w & 0x3f) << 16 | w2;
            switch ((w >> 6) & 0xf) {
            case 0:
                if (!sect_addr(r, idx, &a) || !add_word(r, a))
                    return false;
                break;
            case 1:
                if (!sect_addr(r, idx, &r->sect_c))
                    return false;
                break;
            case 2:
                if (!sect_addr(r, idx, &r->sect_d))
                    return false;
                break;
            default:
                r->bad = "a relocation instruction Ninefold doesn't know";
                return false;
            }
        } else {
            r->bad = "a relocation instruction Ninefold doesn't know";
            return false;
        }
    }
    r->depth--;
    return true;
}

/* ---- loading ---- */

/* A NUL-terminated string at `off` in the loader strings, or NULL. */
static const char *lstr(const uint8_t *ld, uint32_t ldlen, uint32_t strings, uint32_t off)
{
    if (strings > ldlen || off >= ldlen - strings)
        return NULL;
    const char *s = (const char *)ld + strings + off;
    for (uint32_t i = 0; i < ldlen - strings - off; i++)
        if (!s[i])
            return s;
    return NULL;                        /* no NUL before the end of the section */
}

static int fail(struct pef_fragment *f, char *why, int cap, const char *fmt, const char *arg)
{
    ksnprintf(why, (size_t)cap, fmt, arg);
    pef_unload(f);
    return -1;
}

static bool entry(struct pef_fragment *f, int32_t sect, uint32_t off, uint32_t *out)
{
    *out = 0;
    /* none: section -1, or (as Retro68's MakePEF writes for a library
     * without a main) a section with offset -1 */
    if (sect == -1 || off == 0xffffffffu)
        return true;
    if (sect < 0 || sect >= f->nsect || !f->addr[sect] || off > f->size[sect] || f->size[sect] - off < 8)
        return false;
    *out = f->addr[sect] + off;
    return true;
}

int pef_load(struct pef_fragment *f, const uint8_t *d, uint32_t len,
             pef_resolver resolve, void *ctx, char *why, int cap)
{
    memset(f, 0, sizeof *f);
    if (!pef_is_container(d, len))
        return fail(f, why, cap, "its code is not a PowerPC PEF container%s", "");
    if (be32(d + 12) != 1)
        return fail(f, why, cap, "its code is in a PEF version Ninefold doesn't know%s", "");
    uint32_t nsect = be16(d + 32), ninst = be16(d + 34);
    if (nsect > PEF_MAX_SECTIONS || ninst > nsect || 40 + 28 * nsect > len)
        return fail(f, why, cap, "its code has more sections than Ninefold can load%s", "");
    f->nsect = (int)nsect;

    /* the sections */
    const uint8_t *ld = NULL;
    uint32_t ldlen = 0;
    for (uint32_t s = 0; s < nsect; s++) {
        const uint8_t *h = d + 40 + 28 * s;
        uint32_t total = be32(h + 8), unpacked = be32(h + 12), clen = be32(h + 16), coff = be32(h + 20);
        uint8_t kind = h[24], align = h[26];
        f->kind[s] = kind;
        if (coff > len || clen > len - coff)
            return fail(f, why, cap, "its code is damaged (a section runs past the end)%s", "");
        if (kind == SECT_LOADER) {
            ld = d + coff;
            ldlen = clen;
            continue;
        }
        if (s >= ninst)
            continue;
        if (kind != SECT_CODE && kind != SECT_DATA && kind != SECT_PATTERN && kind != SECT_CONST &&
            kind != SECT_EXECDATA)
            continue;
        if (total > MAX_SECTION || unpacked > total || (kind != SECT_PATTERN && clen > unpacked) || align > 12)
            return fail(f, why, cap, "its code has a section Ninefold can't load%s", "");
        uint32_t al = 1u << (align < 3 ? 3 : align);
        Ptr b = NewPtrClear((Size)(total + al));
        if (!b)
            return fail(f, why, cap, "there is not enough memory for its code%s", "");
        f->block[s] = b;
        f->addr[s] = (b + al - 1) & ~(al - 1);
        f->size[s] = total;
        if (kind == SECT_PATTERN) {
            if (!unpack(d + coff, clen, f->addr[s], unpacked))
                return fail(f, why, cap, "its code is damaged (its initialized data doesn't unpack)%s", "");
        } else if (clen) {
            memcpy(Gn(f->addr[s], clen), d + coff, clen);
        }
    }
    if (!ld || ldlen < 56)
        return fail(f, why, cap, "its code has no loader section%s", "");

    /* the loader header */
    int32_t main_s = (int32_t)be32(ld), init_s = (int32_t)be32(ld + 8), term_s = (int32_t)be32(ld + 16);
    uint32_t main_o = be32(ld + 4), init_o = be32(ld + 12), term_o = be32(ld + 20);
    uint32_t nlibs = be32(ld + 24), nsyms = be32(ld + 28), nrel = be32(ld + 32);
    uint32_t rel_ins = be32(ld + 36), strings = be32(ld + 40);
    if (nlibs > 256 || nsyms > MAX_IMPORTS || nrel > nsect ||
        (uint64_t)56 + 24ull * nlibs + 4ull * nsyms + 12ull * nrel > ldlen || rel_ins > ldlen || strings > ldlen)
        return fail(f, why, cap, "its code is damaged (its loader section doesn't add up)%s", "");
    if (!entry(f, main_s, main_o, &f->main) || !entry(f, init_s, init_o, &f->init) ||
        !entry(f, term_s, term_o, &f->term))
        return fail(f, why, cap, "its code is damaged (an entry point is outside its sections)%s", "");

    /* the imports, library by library (loads happen one at a time) */
    static uint32_t imp[MAX_IMPORTS];
    static char missing[96];
    int nmissing = 0;
    const uint8_t *syms = ld + 56 + 24 * nlibs;
    for (uint32_t k = 0; k < nsyms; k++)
        imp[k] = 0;
    for (uint32_t l = 0; l < nlibs; l++) {
        const uint8_t *lib = ld + 56 + 24 * l;
        uint32_t count = be32(lib + 12), first = be32(lib + 16);
        bool weak_lib = lib[20] & 0x40;
        const char *lname = lstr(ld, ldlen, strings, be32(lib));
        if (!lname || first > nsyms || count > nsyms - first)
            return fail(f, why, cap, "its code is damaged (an imported library doesn't add up)%s", "");
        for (uint32_t k = first; k < first + count; k++) {
            uint32_t w = be32(syms + 4 * k);
            const char *sname = lstr(ld, ldlen, strings, w & 0xffffff);
            int cls = (w >> 24) & 0x0f;
            bool weak = weak_lib || (w >> 24) & 0x80;
            if (!sname)
                return fail(f, why, cap, "its code is damaged (an imported name doesn't add up)%s", "");
            if (!resolve(ctx, lname, sname, cls, &imp[k])) {
                imp[k] = 0;                         /* a weak import that is missing */
                if (!weak) {                        /* every one is named in the log; the first in the message */
                    kprintf("pef: missing %s (from %s)\n", sname, lname);
                    if (!nmissing++)
                        ksnprintf(missing, sizeof missing, "%s (from %s)", sname, lname);
                }
            }
            f->nimports++;
        }
    }
    if (nmissing == 1)
        return fail(f, why, cap, "it needs %s, which Ninefold doesn't have", missing);
    if (nmissing) {
        static char what[140];
        ksnprintf(what, sizeof what, "%s and %d more calls", missing, nmissing - 1);
        return fail(f, why, cap, "it needs %s, which Ninefold doesn't have", what);
    }

    /* the relocations, section by section */
    for (uint32_t i = 0; i < nrel; i++) {
        const uint8_t *rh = ld + 56 + 24 * nlibs + 4 * nsyms + 12 * i;
        uint32_t s = be16(rh), count = be32(rh + 4), first = be32(rh + 8);
        if (s >= nsect || !f->addr[s] || (uint64_t)rel_ins + first + 2ull * count > ldlen)
            return fail(f, why, cap, "its code is damaged (its relocations don't add up)%s", "");
        struct reloc r = {
            .f = f, .ins = ld + rel_ins + first, .nins = count,
            .base = f->addr[s], .end = f->addr[s] + f->size[s], .addr = f->addr[s],
            .sect_c = nsect > 0 ? f->addr[0] : 0, .sect_d = nsect > 1 ? f->addr[1] : 0,
            .imports = imp, .nimports = nsyms,
        };
        if (!run_relocs(&r, 0, count))
            return fail(f, why, cap, "its code is damaged (%s)", r.bad);
    }

    /* keep the loader section for export lookups */
    f->loader = NewPtr((Size)ldlen);
    if (!f->loader)
        return fail(f, why, cap, "there is not enough memory for its code%s", "");
    memcpy(Gn(f->loader, ldlen), ld, ldlen);
    f->loader_len = ldlen;
    return 0;
}

bool pef_find_export(const struct pef_fragment *f, const char *name, uint32_t *addr, int *cls)
{
    if (!f->loader || f->loader_len < 56)
        return false;
    const uint8_t *ld = Gn(f->loader, f->loader_len);
    uint32_t len = f->loader_len;
    uint32_t strings = be32(ld + 40), hash = be32(ld + 44), power = be32(ld + 48), n = be32(ld + 52);
    if (power > 16 || n > 65536)
        return false;
    uint64_t keys = hash + 4ull * (1u << power), table = keys + 4ull * n;
    if (table + 10ull * n > len || strings > len)
        return false;
    size_t nl = strlen(name);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t key = be32(ld + keys + 4 * i);
        const uint8_t *e = ld + table + 10 * i;
        uint32_t off = be32(e) & 0xffffff;
        if ((key >> 16) != nl || off > len - strings || nl > len - strings - off)
            continue;
        if (memcmp(ld + strings + off, name, nl))
            continue;
        int16_t sect = (int16_t)be16(e + 8);
        uint32_t v = be32(e + 4);
        if (sect == -2)
            *addr = v;
        else if (sect >= 0 && sect < f->nsect && f->addr[sect] && v < f->size[sect])
            *addr = f->addr[sect] + v;
        else
            return false;
        if (cls)
            *cls = e[0] & 0x0f;
        return true;
    }
    return false;
}

/* The export table, if the kept loader section holds a sound one. */
static bool exports(const struct pef_fragment *f, const uint8_t **ld, uint32_t *strings, uint64_t *keys,
                    uint64_t *table, uint32_t *n)
{
    if (!f->loader || f->loader_len < 56)
        return false;
    *ld = Gn(f->loader, f->loader_len);
    uint32_t len = f->loader_len, hash = be32(*ld + 44), power = be32(*ld + 48);
    *strings = be32(*ld + 40);
    *n = be32(*ld + 52);
    if (power > 16 || *n > 65536 || *strings > len)
        return false;
    *keys = hash + 4ull * (1u << power);
    *table = *keys + 4ull * *n;
    return *table + 10ull * *n <= len;
}

uint32_t pef_export_count(const struct pef_fragment *f)
{
    const uint8_t *ld;
    uint32_t strings, n;
    uint64_t keys, table;
    return exports(f, &ld, &strings, &keys, &table, &n) ? n : 0;
}

bool pef_export_at(const struct pef_fragment *f, uint32_t i, char *name, int cap, uint32_t *addr, int *cls)
{
    const uint8_t *ld;
    uint32_t strings, n, len = f->loader_len;
    uint64_t keys, table;
    if (!exports(f, &ld, &strings, &keys, &table, &n) || i >= n || cap < 1)
        return false;
    uint32_t nl = be32(ld + keys + 4 * i) >> 16;
    const uint8_t *e = ld + table + 10 * i;
    uint32_t off = be32(e) & 0xffffff;
    if (off > len - strings || nl > len - strings - off)
        return false;
    int16_t sect = (int16_t)be16(e + 8);
    uint32_t v = be32(e + 4);
    if (sect == -2)
        *addr = v;
    else if (sect >= 0 && sect < f->nsect && f->addr[sect] && v < f->size[sect])
        *addr = f->addr[sect] + v;
    else
        return false;
    uint32_t k = nl < (uint32_t)cap - 1 ? nl : (uint32_t)cap - 1;
    memcpy(name, ld + strings + off, k);
    name[k] = 0;
    if (cls)
        *cls = e[0] & 0x0f;
    return true;
}

int pef_imported_libraries(const uint8_t *d, uint32_t len, struct pef_library *out, int max)
{
    if (!pef_is_container(d, len))
        return -1;
    uint32_t nsect = be16(d + 32);
    if (nsect > PEF_MAX_SECTIONS || 40 + 28 * nsect > len)
        return -1;
    const uint8_t *ld = NULL;
    uint32_t ldlen = 0;
    for (uint32_t s = 0; s < nsect; s++) {
        const uint8_t *h = d + 40 + 28 * s;
        uint32_t clen = be32(h + 16), coff = be32(h + 20);
        if (h[24] == SECT_LOADER && coff <= len && clen <= len - coff) {
            ld = d + coff;
            ldlen = clen;
        }
    }
    if (!ld || ldlen < 56)
        return -1;
    uint32_t nlibs = be32(ld + 24), strings = be32(ld + 40);
    if (nlibs > 256 || 56ull + 24ull * nlibs > ldlen)
        return -1;
    for (uint32_t l = 0; l < nlibs; l++) {
        const uint8_t *lib = ld + 56 + 24 * l;
        const char *name = lstr(ld, ldlen, strings, be32(lib));
        if (!name)
            return -1;
        if ((int)l >= max)
            continue;
        size_t k = strlen(name);
        if (k > sizeof out[l].name - 1)
            k = sizeof out[l].name - 1;
        memcpy(out[l].name, name, k);
        out[l].name[k] = 0;
        out[l].old_imp = be32(lib + 4);
        out[l].current = be32(lib + 8);
        out[l].weak = lib[20] & 0x40;
    }
    return (int)nlibs;
}

void pef_unload(struct pef_fragment *f)
{
    for (int s = 0; s < PEF_MAX_SECTIONS; s++)
        if (f->block[s])
            DisposePtr(f->block[s]);
    if (f->loader)
        DisposePtr(f->loader);
    memset(f, 0, sizeof *f);
}
