/*
 * Host test for the PEF loader (src/ppc/pef.c). Builds containers in
 * memory, from the layout in "Mac OS Runtime Architectures" chapter 8,
 * that use every relocation instruction and every pattern-data opcode,
 * and checks what the loader makes of them against values worked out by
 * hand. Then damaged containers: missing imports, relocations that point
 * outside their section, and random corruption (under ASan, nothing may
 * go wrong, and no memory may be left behind).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ppc/pef.h"
#include "toolbox/memory.h"

static int failures;
#define CHECK(c, msg) do { if (!(c)) { failures++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

/* ---- a container builder ---- */
static uint8_t buf[8192];
static uint32_t blen;
static void put8(uint32_t at, uint8_t v) { buf[at] = v; }
static void put16(uint32_t at, uint16_t v) { buf[at] = (uint8_t)(v >> 8); buf[at + 1] = (uint8_t)v; }
static void put32(uint32_t at, uint32_t v) { put16(at, (uint16_t)(v >> 16)); put16(at + 2, (uint16_t)v); }

#define ALPHA 0x11110000u
#define GAMMA 0x33330000u

/* the relocations for section 2, and what each word should get */
static const uint16_t relocs[] = {
    0x0042,             /* BySectDWithSkip: skip 1, 2 words += D          w1 w2 */
    0x4001,             /* BySectC run 2                                   w3 w4 */
    0x4400,             /* TVector12 x1: +C, +D, skip                       w5 w6 (w7) */
    0x4600,             /* TVector8 x1: +C, +D                              w8 w9 */
    0x4800,             /* VTable8 x1: +D, skip                             w10 (w11) */
    0x4A01,             /* ImportRun x2: alpha, beta (weak, missing: 0)     w12 w13 */
    0x6002,             /* SmByImport 2: gamma                              w14 */
    0x6202,             /* SmSetSectC 2 */
    0x4000,             /* BySectC run 1: += section 2                      w15 */
    0x6400,             /* SmSetSectD 0 */
    0x4200,             /* BySectD run 1: += section 0                      w16 */
    0x6601,             /* SmBySection 1                                    w17 */
    0x8007,             /* IncrPosition 8 bytes                             (w18 w19) */
    0x4200,             /* BySectD run 1: section 0                         w20 */
    0x9001,             /* SmRepeat: the last 1 instruction, 2 more times   w21 w22 */
    0xA000, 0x0080,     /* SetPosition 0x80                                 -> w32 */
    0xA400, 0x0000,     /* LgByImport 0: alpha                              w32 */
    0x4A00,             /* ImportRun x1: import 1 (beta: 0)                 w33 */
    0xB400, 0x0002,     /* LgSetOrBySection BySection 2                     w34 */
    0xB480, 0x0001,     /* LgSetOrBySection SetSectD 1 */
    0x4200,             /* BySectD run 1: section 1                         w35 */
    0xB000, 0x0003,     /* LgRepeat: the last 1 instruction, 3 times        w36 w37 w38 */
};

/* the pattern data for section 1, and what it unpacks to */
static const uint8_t pattern[] = {
    0x03,                                   /* Zero 3 */
    0x24, 0xAA, 0xBB, 0xCC, 0xDD,           /* BlockCopy 4 */
    0x42, 0x02, 0x11, 0x22,                 /* RepeatedBlock 2 bytes, 2 more times */
    0x61, 0x02, 0x02, 0xEE, 0x01, 0x02, 0x03, 0x04, /* Interleave with copy: common 1, custom 2, 2 */
    0x82, 0x01, 0x02, 0x5A, 0x5B,           /* Interleave with zero: common 2, custom 1, 2 */
    0x00, 0x81, 0x48,                       /* Zero 200 (a two-byte argument) */
    0x20, 0x03, 0x07, 0x08, 0x09,           /* BlockCopy 3 (count as an argument) */
};
static uint8_t unpacked[231];

static void make_unpacked(void)
{
    uint8_t *u = unpacked;
    memset(u, 0, sizeof unpacked);
    u += 3;
    memcpy(u, "\xAA\xBB\xCC\xDD", 4); u += 4;
    memcpy(u, "\x11\x22\x11\x22\x11\x22", 6); u += 6;
    memcpy(u, "\xEE\x01\x02\xEE\x03\x04\xEE", 7); u += 7;
    memcpy(u, "\x00\x00\x5A\x00\x00\x5B\x00\x00", 8); u += 8;
    u += 200;
    memcpy(u, "\x07\x08\x09", 3); u += 3;
    if (u - unpacked != (int)sizeof unpacked)
        abort();
}

/* Build the test container: code (64 bytes), pattern data (231 bytes
 * unpacked, 300 in memory), data (256 bytes, word i = 0x100 * i) and
 * the loader. strong: gamma is imported strongly from a library that
 * the resolver doesn't know (for the failure test). */
static void build(bool missing_strong, bool bad_reloc)
{
    memset(buf, 0, sizeof buf);
    const uint32_t nsect = 4, hdr = 40 + 28 * nsect;
    uint32_t code_off = hdr, code_len = 64;
    uint32_t pat_off = code_off + code_len, pat_len = sizeof pattern;
    uint32_t data_off = (pat_off + pat_len + 3) & ~3u, data_len = 256;
    uint32_t ld_off = data_off + data_len;

    put32(0, 0x4A6F7921); put32(4, 0x70656666); put32(8, 0x70777063); put32(12, 1);
    put16(32, (uint16_t)nsect); put16(34, 3);
    struct { uint32_t total, unp, len, off; uint8_t kind, align; } s[4] = {
        { 64, 64, code_len, code_off, 0, 4 },
        { 300, 231, pat_len, pat_off, 2, 3 },
        { 256, 256, data_len, data_off, 1, 4 },
        { 0, 0, 0, ld_off, 4, 0 },
    };
    for (uint32_t i = 0; i < nsect; i++) {
        uint32_t h = 40 + 28 * i;
        put32(h, 0xFFFFFFFF);
        put32(h + 8, s[i].total); put32(h + 12, s[i].unp);
        put32(h + 16, s[i].len); put32(h + 20, s[i].off);
        put8(h + 24, s[i].kind); put8(h + 25, 1); put8(h + 26, s[i].align);
    }
    for (uint32_t i = 0; i < code_len; i += 4)
        put32(code_off + i, 0x60000000);            /* nop */
    memcpy(buf + pat_off, pattern, pat_len);
    for (uint32_t i = 0; i < 64; i++)
        put32(data_off + 4 * i, 0x100 * i);

    /* the loader section */
    uint32_t L = ld_off;
    uint32_t libs = L + 56, syms = libs + 2 * 24, rhdr = syms + 3 * 4;
    uint32_t rins = rhdr + 12, strs = rins + (uint32_t)sizeof relocs;
    strs = (strs + 3) & ~3u;
    /* strings */
    const char *names[] = { "LibA", "alpha", "beta", "LibB", "gamma", "__start", "absval" };
    uint32_t soff[7], p = 0;
    for (int i = 0; i < 7; i++) {
        soff[i] = p;
        size_t n = strlen(names[i]);
        memcpy(buf + strs + p, names[i], n + 1);
        p += (uint32_t)n + 1;
    }
    uint32_t hash = (strs + p + 3) & ~3u;
    uint32_t keys = hash + 4, table = keys + 2 * 4, end = table + 2 * 10;

    put32(L + 0, 2); put32(L + 4, 0xF0);                     /* main: section 2, offset 0xF0 */
    put32(L + 8, 0xFFFFFFFF); put32(L + 16, 0xFFFFFFFF);     /* no init, no term */
    put32(L + 24, 2); put32(L + 28, 3); put32(L + 32, 1);
    put32(L + 36, rins - L); put32(L + 40, strs - L); put32(L + 44, hash - L);
    put32(L + 48, 0); put32(L + 52, 2);
    /* LibA: alpha (TVect), beta (data, weak); LibB: gamma (TVect) */
    put32(libs, soff[0]); put32(libs + 12, 2); put32(libs + 16, 0);
    put32(libs + 24, soff[3]); put32(libs + 24 + 12, 1); put32(libs + 24 + 16, 2);
    put32(syms, (uint32_t)PEF_TVECT_SYMBOL << 24 | soff[1]);
    put32(syms + 4, (uint32_t)(0x80 | PEF_DATA_SYMBOL) << 24 | soff[2]);
    put32(syms + 8, (uint32_t)PEF_TVECT_SYMBOL << 24 | soff[4]);
    if (missing_strong)
        put32(syms + 4, (uint32_t)PEF_DATA_SYMBOL << 24 | soff[2]);
    /* relocations: section 2 */
    put16(rhdr, 2); put32(rhdr + 4, sizeof relocs / 2); put32(rhdr + 8, 0);
    for (unsigned i = 0; i < sizeof relocs / 2; i++)
        put16(rins + 2 * i, relocs[i]);
    if (bad_reloc)
        put16(rins + 2 * 16, 0x0400);               /* SetPosition 0x0400: past the section's end */
    /* exports: __start (TVect, section 2 + 0xF0), absval (absolute) */
    put32(hash, 2 << 18);                           /* one chain of 2 entries */
    put32(keys, 7u << 16); put32(keys + 4, 6u << 16);
    put32(table, (uint32_t)PEF_TVECT_SYMBOL << 24 | soff[5]); put32(table + 4, 0xF0); put16(table + 8, 2);
    put32(table + 10, (uint32_t)PEF_DATA_SYMBOL << 24 | soff[6]); put32(table + 14, 0x1234);
    put16(table + 18, 0xFFFE);
    put32(40 + 28 * 3 + 16, end - L);               /* the loader section's length */
    blen = end;
}

/* ---- the resolver ---- */
static int resolved;
static bool resolver(void *ctx, const char *lib, const char *sym, int cls, uint32_t *addr)
{
    (void)ctx;
    resolved++;
    if (!strcmp(lib, "LibA") && !strcmp(sym, "alpha") && cls == PEF_TVECT_SYMBOL) {
        *addr = ALPHA;
        return true;
    }
    if (!strcmp(lib, "LibB") && !strcmp(sym, "gamma") && cls == PEF_TVECT_SYMBOL) {
        *addr = GAMMA;
        return true;
    }
    *addr = 0xDEADBEEF;                             /* must not be used */
    return false;
}

static void good(void)
{
    build(false, false);
    struct pef_fragment f;
    char why[160] = "";
    long before = FreeMem();
    CHECK(pef_is_container(buf, blen), "it is a PEF container");
    int r = pef_load(&f, buf, blen, resolver, NULL, why, sizeof why);
    if (r)
        printf("  load: %s\n", why);
    CHECK(r == 0, "the container loads");
    if (r)
        return;
    CHECK(f.nsect == 4 && f.addr[0] && f.addr[1] && f.addr[2] && !f.addr[3], "three sections instantiated");
    CHECK((f.addr[0] & 15) == 0 && (f.addr[2] & 15) == 0 && (f.addr[1] & 7) == 0, "sections aligned as asked");
    CHECK(f.nimports == 3 && resolved == 3, "three imports looked up");
    uint32_t C = f.addr[0], D = f.addr[1], S2 = f.addr[2];
    CHECK(f.main == S2 + 0xF0 && !f.init && !f.term, "the entry points");

    /* code copied */
    CHECK(rd32(C) == 0x60000000 && rd32(C + 60) == 0x60000000, "code copied");
    /* pattern data */
    CHECK(!memcmp(G(D), unpacked, sizeof unpacked), "pattern data unpacked");
    bool zero = true;
    for (uint32_t i = sizeof unpacked; i < 300; i++)
        zero &= rd8(D + i) == 0;
    CHECK(zero, "the rest of the pattern section is zero");

    /* relocations: word i started as 0x100 * i */
    uint32_t want[64];
    for (uint32_t i = 0; i < 64; i++)
        want[i] = 0x100 * i;
    want[1] += D; want[2] += D;
    want[3] += C; want[4] += C;
    want[5] += C; want[6] += D;
    want[8] += C; want[9] += D;
    want[10] += D;
    want[12] += ALPHA; want[13] += 0;
    want[14] += GAMMA;
    want[15] += S2;
    want[16] += C;
    want[17] += D;
    want[20] += C; want[21] += C; want[22] += C;
    want[32] += ALPHA;
    want[33] += 0;
    want[34] += S2;
    want[35] += D; want[36] += D; want[37] += D; want[38] += D;
    int bad = 0;
    for (uint32_t i = 0; i < 64; i++)
        if (rd32(S2 + 4 * i) != want[i]) {
            if (bad++ < 5)
                printf("  word %u: %08x, want %08x\n", i, rd32(S2 + 4 * i), want[i]);
        }
    CHECK(!bad, "every relocated word as worked out by hand");

    uint32_t a = 0;
    int cls = -1;
    CHECK(pef_find_export(&f, "__start", &a, &cls) && a == S2 + 0xF0 && cls == PEF_TVECT_SYMBOL, "export __start");
    CHECK(pef_find_export(&f, "absval", &a, &cls) && a == 0x1234 && cls == PEF_DATA_SYMBOL, "export absval");
    CHECK(!pef_find_export(&f, "absva", &a, &cls) && !pef_find_export(&f, "nothing", &a, &cls), "no such export");
    /* the exports by index (CountSymbols, GetIndSymbol) */
    char nm[8];
    bool both = pef_export_count(&f) == 2;
    for (uint32_t i = 0; both && i < 2; i++)
        both = pef_export_at(&f, i, nm, sizeof nm, &a, &cls) &&
               (strcmp(nm, "__start") ? !strcmp(nm, "absval") && a == 0x1234 : a == S2 + 0xF0);
    CHECK(both && !pef_export_at(&f, 2, nm, sizeof nm, &a, &cls), "the exports by index");
    CHECK(pef_export_at(&f, 0, nm, 4, &a, &cls) && strlen(nm) == 3, "an export's name cut to fit");
    /* the libraries it imports, from the container alone */
    struct pef_library libs[2];
    int n = pef_imported_libraries(buf, blen, libs, 1);
    CHECK(n == 2 && !strcmp(libs[0].name, "LibA") && !libs[0].weak, "the imported libraries");
    n = pef_imported_libraries(buf, blen, libs, 2);
    CHECK(n == 2 && !strcmp(libs[1].name, "LibB") && !libs[1].old_imp && !libs[1].current, "...both of them");
    CHECK(pef_imported_libraries(buf, 100, libs, 2) == -1, "...not from a truncated container");
    pef_unload(&f);
    CHECK(FreeMem() == before, "unload gives back every block");
}

static void failures_clean(void)
{
    struct pef_fragment f;
    char why[160];
    long before = FreeMem();

    build(true, false);
    CHECK(pef_load(&f, buf, blen, resolver, NULL, why, sizeof why) == -1, "a missing strong import stops the load");
    CHECK(strstr(why, "beta (from LibA)") != NULL, "...and names it");
    CHECK(FreeMem() == before, "...leaving nothing behind");

    build(false, true);
    CHECK(pef_load(&f, buf, blen, resolver, NULL, why, sizeof why) == -1, "a relocation past the section stops the load");
    CHECK(strstr(why, "damaged") != NULL, "...as damage");
    CHECK(FreeMem() == before, "...leaving nothing behind");

    /* MakePEF writes a library without a main as section 1, offset -1 */
    build(false, false);
    uint32_t L = (uint32_t)buf[40 + 28 * 3 + 20] << 24 | (uint32_t)buf[40 + 28 * 3 + 21] << 16 |
                 (uint32_t)buf[40 + 28 * 3 + 22] << 8 | buf[40 + 28 * 3 + 23];
    put32(L, 1); put32(L + 4, 0xFFFFFFFF);
    CHECK(pef_load(&f, buf, blen, resolver, NULL, why, sizeof why) == 0 && !f.main, "a main at offset -1 is none");
    pef_unload(&f);
    put32(L + 4, 0x7FFFFFF0);
    CHECK(pef_load(&f, buf, blen, resolver, NULL, why, sizeof why) == -1, "a main past its section is damage");
    CHECK(FreeMem() == before, "...leaving nothing behind");

    build(false, false);
    CHECK(pef_load(&f, buf, 39, resolver, NULL, why, sizeof why) == -1, "a truncated header");
    buf[8] = 'x';
    CHECK(!pef_is_container(buf, blen), "not for the PowerPC");
    CHECK(FreeMem() == before, "nothing left behind");
}

static void fuzz(void)
{
    long before = FreeMem();
    int loaded = 0;
    srand(1234);
    for (int n = 0; n < 4000; n++) {
        build(false, false);
        int flips = 1 + rand() % 6;
        for (int k = 0; k < flips; k++) {
            uint32_t at = (uint32_t)rand() % blen;
            buf[at] = (uint8_t)(rand() % 3 == 0 ? (unsigned)rand() : buf[at] ^ (1u << (rand() % 8)));
        }
        uint32_t len = rand() % 8 == 0 ? (uint32_t)rand() % blen : blen;
        struct pef_fragment f;
        char why[160];
        if (pef_load(&f, buf, len, resolver, NULL, why, sizeof why) == 0) {
            loaded++;
            uint32_t a;
            pef_find_export(&f, "__start", &a, NULL);
            pef_unload(&f);
        }
    }
    CHECK(FreeMem() == before, "after 4000 damaged containers, no memory left behind");
    CHECK(guest_faults == 0, "no access outside guest memory");
    printf("pef: fuzz: %d of 4000 damaged containers still loaded\n", loaded);
}

int main(void)
{
    uint32_t size = 16u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 64);
    make_unpacked();
    good();
    failures_clean();
    fuzz();
    if (failures) {
        printf("pef: %d failures\n", failures);
        return 1;
    }
    printf("pef: all checks passed\n");
    return 0;
}
