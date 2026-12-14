/*
 * A 32-bit PowerPC user-mode integer interpreter (original code;
 * src/ppc/ppc.h, docs/PPC.md).
 *
 * Bits are numbered as the architecture books number them where it helps
 * (bit 0 is the most significant), fields are taken out of the
 * instruction word with shifts.
 */
#include "ppc/ppc.h"

#include <stddef.h>

/* ---- instruction fields ---- */

#define OPCD(i)  ((i) >> 26)
#define RD(i)    (((i) >> 21) & 31)        /* also rS, BO, TO, crbD */
#define RA(i)    (((i) >> 16) & 31)        /* also BI, crbA */
#define RB(i)    (((i) >> 11) & 31)        /* also SH, NB, crbB */
#define MB(i)    (((i) >> 6) & 31)
#define ME(i)    (((i) >> 1) & 31)
#define XO(i)    (((i) >> 1) & 0x3FF)
#define RC(i)    ((i) & 1)
#define OE(i)    (((i) >> 10) & 1)
#define SIMM(i)  ((uint32_t)(int32_t)(int16_t)(i))
#define UIMM(i)  ((i) & 0xFFFF)
#define CRFD(i)  (((i) >> 23) & 7)
#define CRFS(i)  (((i) >> 18) & 7)

/* ---- exceptions ---- */

static void __attribute__((noreturn)) raise_ex(struct ppc_cpu *cpu, int vector, uint32_t srr1, uint32_t dar)
{
    cpu->ex.vector = vector;
    cpu->ex.srr0 = vector == PPC_EXC_SYSCALL ? cpu->insn_pc + 4 : cpu->insn_pc;
    cpu->ex.srr1 = srr1;
    cpu->ex.dar = dar;
    ppc_longjmp(cpu->abort);
}

static void __attribute__((noreturn)) illegal(struct ppc_cpu *cpu)
{
    raise_ex(cpu, PPC_EXC_PROGRAM, PPC_PROGRAM_ILLEGAL, 0);
}

static void __attribute__((noreturn)) privileged(struct ppc_cpu *cpu)
{
    raise_ex(cpu, PPC_EXC_PROGRAM, PPC_PROGRAM_PRIVILEGED, 0);
}

void ppc_bus_error(struct ppc_cpu *cpu, uint32_t addr, bool write)
{
    (void)write;
    if (cpu->fetching)
        raise_ex(cpu, PPC_EXC_ISI, 0x40000000, 0);
    raise_ex(cpu, PPC_EXC_DSI, 0, addr);
}

/* ---- memory ---- */

static uint32_t rd8(struct ppc_cpu *cpu, uint32_t a) { return cpu->bus.read8(cpu->bus.ctx, a); }
static uint32_t rd16(struct ppc_cpu *cpu, uint32_t a) { return cpu->bus.read16(cpu->bus.ctx, a); }
static uint32_t rd32(struct ppc_cpu *cpu, uint32_t a) { return cpu->bus.read32(cpu->bus.ctx, a); }
static void wr8(struct ppc_cpu *cpu, uint32_t a, uint32_t v) { cpu->bus.write8(cpu->bus.ctx, a, (uint8_t)v); }
static void wr16(struct ppc_cpu *cpu, uint32_t a, uint32_t v) { cpu->bus.write16(cpu->bus.ctx, a, (uint16_t)v); }
static void wr32(struct ppc_cpu *cpu, uint32_t a, uint32_t v) { cpu->bus.write32(cpu->bus.ctx, a, v); }

static uint32_t bswap16(uint32_t v) { return (v >> 8 & 0xFF) | (v & 0xFF) << 8; }
static uint32_t bswap32(uint32_t v)
{
    return v >> 24 | (v >> 8 & 0xFF00) | (v & 0xFF00) << 8 | v << 24;
}

/* ---- condition register and XER ---- */

static void set_crf(struct ppc_cpu *cpu, int field, uint32_t bits)
{
    int sh = 28 - 4 * field;
    cpu->cr = (cpu->cr & ~(0xFu << sh)) | (bits & 0xF) << sh;
}

static uint32_t so_bit(const struct ppc_cpu *cpu) { return cpu->xer >> 31; }

static uint32_t compare_signed(struct ppc_cpu *cpu, int32_t a, int32_t b)
{
    return (a < b ? PPC_CR_LT : a > b ? PPC_CR_GT : PPC_CR_EQ) | so_bit(cpu);
}

static uint32_t compare_unsigned(struct ppc_cpu *cpu, uint32_t a, uint32_t b)
{
    return (a < b ? PPC_CR_LT : a > b ? PPC_CR_GT : PPC_CR_EQ) | so_bit(cpu);
}

/* the Rc=1 record: CR0 from the result, against zero */
static void record(struct ppc_cpu *cpu, uint32_t r)
{
    set_crf(cpu, 0, compare_signed(cpu, (int32_t)r, 0));
}

static void set_ca(struct ppc_cpu *cpu, bool ca)
{
    cpu->xer = ca ? cpu->xer | PPC_XER_CA : cpu->xer & ~PPC_XER_CA;
}

static void set_ov(struct ppc_cpu *cpu, bool ov)
{
    cpu->xer = ov ? cpu->xer | PPC_XER_OV | PPC_XER_SO : cpu->xer & ~PPC_XER_OV;
}

static bool crbit(const struct ppc_cpu *cpu, int n) { return cpu->cr >> (31 - n) & 1; }

/* ---- integer helpers ---- */

static uint32_t rot(uint32_t v, int n) { n &= 31; return n ? v << n | v >> (32 - n) : v; }

static uint32_t mask(int mb, int me)
{
    uint32_t m1 = 0xFFFFFFFFu >> mb;
    uint32_t m2 = me == 31 ? 0 : 0xFFFFFFFFu >> (me + 1);
    return mb <= me ? m1 & ~m2 : m1 | ~m2;
}

/* x + y + c, with the carry out and signed overflow */
static uint32_t add3(uint32_t x, uint32_t y, uint32_t c, bool *ca, bool *ov)
{
    uint64_t s = (uint64_t)x + y + c;
    uint32_t r = (uint32_t)s;
    *ca = s >> 32;
    *ov = ((x ^ r) & (y ^ r)) >> 31;
    return r;
}

static uint32_t ra0(const struct ppc_cpu *cpu, uint32_t i)
{
    return RA(i) ? cpu->gpr[RA(i)] : 0;
}

static bool trap_test(uint32_t to, uint32_t a, uint32_t b)
{
    return ((to & 0x10) && (int32_t)a < (int32_t)b) || ((to & 0x08) && (int32_t)a > (int32_t)b) ||
           ((to & 0x04) && a == b) || ((to & 0x02) && a < b) || ((to & 0x01) && a > b);
}

static void trap(struct ppc_cpu *cpu, uint32_t to, uint32_t a, uint32_t b)
{
    if (trap_test(to, a, b))
        raise_ex(cpu, PPC_EXC_PROGRAM, PPC_PROGRAM_TRAP, 0);
}

/* ---- branches ---- */

/* BO's two conditions, decrementing CTR as BO says */
static bool branch_taken(struct ppc_cpu *cpu, uint32_t bo, uint32_t bi)
{
    bool ctr_ok = true, cond_ok = true;
    if (!(bo & 4)) {
        cpu->ctr--;
        ctr_ok = (cpu->ctr != 0) != ((bo & 2) != 0);
    }
    if (!(bo & 0x10))
        cond_ok = crbit(cpu, (int)bi) == ((bo >> 3) & 1);
    return ctr_ok && cond_ok;
}

#include "fpu.inc"

/* ---- the instruction groups ---- */

static void op_cr_logical(struct ppc_cpu *cpu, uint32_t i, int xo)
{
    bool a = crbit(cpu, RA(i)), b = crbit(cpu, RB(i)), r;
    switch (xo) {
    case 257: r = a && b; break;            /* crand */
    case 129: r = a && !b; break;           /* crandc */
    case 289: r = a == b; break;            /* creqv */
    case 225: r = !(a && b); break;         /* crnand */
    case 33:  r = !(a || b); break;         /* crnor */
    case 449: r = a || b; break;            /* cror */
    case 417: r = a || !b; break;           /* crorc */
    case 193: r = a != b; break;            /* crxor */
    default: illegal(cpu);
    }
    uint32_t bit = 0x80000000u >> RD(i);
    cpu->cr = r ? cpu->cr | bit : cpu->cr & ~bit;
}

static void op19(struct ppc_cpu *cpu, uint32_t i)
{
    int xo = XO(i);
    switch (xo) {
    case 0:                                 /* mcrf */
        set_crf(cpu, CRFD(i), cpu->cr >> (28 - 4 * CRFS(i)));
        break;
    case 16: {                              /* bclr */
        uint32_t target = cpu->lr & ~3u;
        if (branch_taken(cpu, RD(i), RA(i)))
            cpu->pc = target;
        if (RC(i))
            cpu->lr = cpu->insn_pc + 4;
        break;
    }
    case 528:                               /* bcctr */
        if (!(RD(i) & 4))
            illegal(cpu);                   /* an invalid form: CTR is the target */
        if (branch_taken(cpu, RD(i), RA(i)))
            cpu->pc = cpu->ctr & ~3u;
        if (RC(i))
            cpu->lr = cpu->insn_pc + 4;
        break;
    case 150:                               /* isync */
        break;
    case 50:                                /* rfi */
        privileged(cpu);
    default:
        op_cr_logical(cpu, i, xo);
    }
}

/* XO-form arithmetic: 31 with a 9-bit extended opcode, OE and Rc */
static bool op31_arith(struct ppc_cpu *cpu, uint32_t i)
{
    uint32_t a = cpu->gpr[RA(i)], b = cpu->gpr[RB(i)], r;
    uint32_t ca_in = cpu->xer >> 29 & 1;
    bool ca = false, ov = false, sets_ca = true;
    switch ((i >> 1) & 0x1FF) {
    case 266: r = add3(a, b, 0, &ca, &ov); sets_ca = false; break;      /* add */
    case 10:  r = add3(a, b, 0, &ca, &ov); break;                       /* addc */
    case 138: r = add3(a, b, ca_in, &ca, &ov); break;                   /* adde */
    case 234: r = add3(a, 0xFFFFFFFF, ca_in, &ca, &ov); break;          /* addme */
    case 202: r = add3(a, 0, ca_in, &ca, &ov); break;                   /* addze */
    case 40:  r = add3(~a, b, 1, &ca, &ov); sets_ca = false; break;     /* subf */
    case 8:   r = add3(~a, b, 1, &ca, &ov); break;                      /* subfc */
    case 136: r = add3(~a, b, ca_in, &ca, &ov); break;                  /* subfe */
    case 232: r = add3(~a, 0xFFFFFFFF, ca_in, &ca, &ov); break;         /* subfme */
    case 200: r = add3(~a, 0, ca_in, &ca, &ov); break;                  /* subfze */
    case 104:                                                           /* neg */
        r = -a; ov = a == 0x80000000u; sets_ca = false; break;
    case 235: {                                                         /* mullw */
        int64_t p = (int64_t)(int32_t)a * (int32_t)b;
        r = (uint32_t)p; ov = p != (int32_t)p; sets_ca = false; break;
    }
    case 75:                                                            /* mulhw */
        r = (uint32_t)((uint64_t)((int64_t)(int32_t)a * (int32_t)b) >> 32); sets_ca = false; break;
    case 11:                                                            /* mulhwu */
        r = (uint32_t)(((uint64_t)a * b) >> 32); sets_ca = false; break;
    case 491:                                                           /* divw */
        if (b == 0 || (a == 0x80000000u && b == 0xFFFFFFFFu)) {
            /* undefined; the 750 leaves -1 or 0 by the dividend's sign */
            r = (int32_t)a < 0 && b == 0 ? 0xFFFFFFFFu : 0;
            ov = true;
        } else
            r = (uint32_t)((int32_t)a / (int32_t)b);
        sets_ca = false;
        break;
    case 459:                                                           /* divwu */
        if (b == 0) { r = 0; ov = true; } else r = a / b;
        sets_ca = false;
        break;
    default:
        return false;
    }
    if (sets_ca)
        set_ca(cpu, ca);
    if (OE(i))
        set_ov(cpu, ov);
    cpu->gpr[RD(i)] = r;
    if (RC(i))
        record(cpu, r);
    return true;
}

static uint32_t spr_number(uint32_t i) { return RA(i) | RB(i) << 5; }

static uint64_t timebase(struct ppc_cpu *cpu)
{
    return cpu->timebase ? cpu->timebase(cpu) : cpu->instructions;
}

/* how many registers lswi/lswx/stswi/stswx move n bytes through */
static void load_string(struct ppc_cpu *cpu, int rd, uint32_t ea, uint32_t n)
{
    int r = (rd - 1) & 31;
    for (uint32_t k = 0; k < n; k++) {
        if (!(k & 3)) {
            r = (r + 1) & 31;
            cpu->gpr[r] = 0;
        }
        cpu->gpr[r] |= rd8(cpu, ea + k) << (24 - 8 * (k & 3));
    }
}

static void store_string(struct ppc_cpu *cpu, int rs, uint32_t ea, uint32_t n)
{
    int r = (rs - 1) & 31;
    for (uint32_t k = 0; k < n; k++) {
        if (!(k & 3))
            r = (r + 1) & 31;
        wr8(cpu, ea + k, cpu->gpr[r] >> (24 - 8 * (k & 3)));
    }
}

static void op31(struct ppc_cpu *cpu, uint32_t i)
{
    if (op31_arith(cpu, i))
        return;

    uint32_t *g = cpu->gpr;
    int rd = RD(i), ra = RA(i), rb = RB(i);
    uint32_t s = g[rd], b = g[rb], r;
    uint32_t ea = ra0(cpu, i) + b;          /* the indexed forms */

    switch (XO(i)) {
    /* compares and traps */
    case 0:                                 /* cmp */
        if (i & 0x00200000) illegal(cpu);
        set_crf(cpu, CRFD(i), compare_signed(cpu, (int32_t)g[ra], (int32_t)b));
        return;
    case 32:                                /* cmpl */
        if (i & 0x00200000) illegal(cpu);
        set_crf(cpu, CRFD(i), compare_unsigned(cpu, g[ra], b));
        return;
    case 4:                                 /* tw */
        trap(cpu, rd, g[ra], b);
        return;

    /* logical, shifts */
    case 28:  r = s & b; break;             /* and */
    case 60:  r = s & ~b; break;            /* andc */
    case 444: r = s | b; break;             /* or */
    case 412: r = s | ~b; break;            /* orc */
    case 316: r = s ^ b; break;             /* xor */
    case 476: r = ~(s & b); break;          /* nand */
    case 124: r = ~(s | b); break;          /* nor */
    case 284: r = ~(s ^ b); break;          /* eqv */
    case 26:                                /* cntlzw */
        r = 0;
        while (r < 32 && !(s & (0x80000000u >> r)))
            r++;
        break;
    case 954: r = (uint32_t)(int32_t)(int8_t)s; break;     /* extsb */
    case 922: r = (uint32_t)(int32_t)(int16_t)s; break;    /* extsh */
    case 24:  r = b & 0x20 ? 0 : s << (b & 31); break;     /* slw */
    case 536: r = b & 0x20 ? 0 : s >> (b & 31); break;     /* srw */
    case 792:                               /* sraw */
    case 824: {                             /* srawi */
        int sh = XO(i) == 824 ? rb : (int)(b & 0x3F);
        if (sh > 31) {
            r = (int32_t)s < 0 ? 0xFFFFFFFFu : 0;
            set_ca(cpu, (int32_t)s < 0);
        } else {
            r = (uint32_t)((int32_t)s >> sh);
            set_ca(cpu, (int32_t)s < 0 && sh && (s & ((1u << sh) - 1)));
        }
        break;
    }

    /* condition register, SPRs */
    case 19:                                /* mfcr */
        g[rd] = cpu->cr;
        return;
    case 144: {                             /* mtcrf */
        uint32_t crm = (i >> 12) & 0xFF, m = 0;
        for (int f = 0; f < 8; f++)
            if (crm & (0x80 >> f))
                m |= 0xF0000000u >> (4 * f);
        cpu->cr = (cpu->cr & ~m) | (s & m);
        return;
    }
    case 512:                               /* mcrxr */
        set_crf(cpu, CRFD(i), cpu->xer >> 28);
        cpu->xer &= ~(PPC_XER_SO | PPC_XER_OV | PPC_XER_CA);
        return;
    case 339:                               /* mfspr */
        switch (spr_number(i)) {
        case 1: g[rd] = cpu->xer; return;
        case 8: g[rd] = cpu->lr; return;
        case 9: g[rd] = cpu->ctr; return;
        }
        if (spr_number(i) & 0x10) privileged(cpu);
        illegal(cpu);
    case 467:                               /* mtspr */
        switch (spr_number(i)) {
        case 1: cpu->xer = s & ~0x000C0000u; return;   /* reserved bits kept, as QEMU keeps them */
        case 8: cpu->lr = s; return;
        case 9: cpu->ctr = s; return;
        }
        if (spr_number(i) & 0x10) privileged(cpu);
        illegal(cpu);
    case 371:                               /* mftb */
        switch (spr_number(i)) {
        case 268: g[rd] = (uint32_t)timebase(cpu); return;
        case 269: g[rd] = (uint32_t)(timebase(cpu) >> 32); return;
        }
        illegal(cpu);

    /* loads and stores, indexed */
    case 23:  g[rd] = rd32(cpu, ea); return;                        /* lwzx */
    case 87:  g[rd] = rd8(cpu, ea); return;                         /* lbzx */
    case 279: g[rd] = rd16(cpu, ea); return;                        /* lhzx */
    case 343: g[rd] = (uint32_t)(int32_t)(int16_t)rd16(cpu, ea); return;   /* lhax */
    case 534: g[rd] = bswap32(rd32(cpu, ea)); return;               /* lwbrx */
    case 790: g[rd] = bswap16(rd16(cpu, ea)); return;               /* lhbrx */
    case 55:  ea = g[ra] + b; r = rd32(cpu, ea); g[rd] = r; g[ra] = ea; return;  /* lwzux */
    case 119: ea = g[ra] + b; r = rd8(cpu, ea); g[rd] = r; g[ra] = ea; return;   /* lbzux */
    case 311: ea = g[ra] + b; r = rd16(cpu, ea); g[rd] = r; g[ra] = ea; return;  /* lhzux */
    case 375:                                                       /* lhaux */
        ea = g[ra] + b; r = (uint32_t)(int32_t)(int16_t)rd16(cpu, ea); g[rd] = r; g[ra] = ea; return;
    case 151: wr32(cpu, ea, s); return;                             /* stwx */
    case 215: wr8(cpu, ea, s); return;                              /* stbx */
    case 407: wr16(cpu, ea, s); return;                             /* sthx */
    case 662: wr32(cpu, ea, bswap32(s)); return;                    /* stwbrx */
    case 918: wr16(cpu, ea, bswap16(s)); return;                    /* sthbrx */
    case 183: ea = g[ra] + b; wr32(cpu, ea, s); g[ra] = ea; return; /* stwux */
    case 247: ea = g[ra] + b; wr8(cpu, ea, s); g[ra] = ea; return;  /* stbux */
    case 439: ea = g[ra] + b; wr16(cpu, ea, s); g[ra] = ea; return; /* sthux */
    case 20:                                                        /* lwarx */
        if (ea & 3) raise_ex(cpu, PPC_EXC_ALIGNMENT, 0, ea);
        g[rd] = rd32(cpu, ea);
        cpu->reserved = true;
        cpu->reserve_addr = ea;
        return;
    case 150: {                                                     /* stwcx. */
        if (ea & 3) raise_ex(cpu, PPC_EXC_ALIGNMENT, 0, ea);
        bool ok = cpu->reserved && cpu->reserve_addr == ea;
        if (ok)
            wr32(cpu, ea, s);
        cpu->reserved = false;
        set_crf(cpu, 0, (ok ? PPC_CR_EQ : 0) | so_bit(cpu));
        return;
    }
    case 597:                                                       /* lswi */
        load_string(cpu, rd, ra0(cpu, i), rb ? (uint32_t)rb : 32);
        return;
    case 533:                                                       /* lswx */
        load_string(cpu, rd, ea, cpu->xer & PPC_XER_COUNT);
        return;
    case 725:                                                       /* stswi */
        store_string(cpu, rd, ra0(cpu, i), rb ? (uint32_t)rb : 32);
        return;
    case 661:                                                       /* stswx */
        store_string(cpu, rd, ea, cpu->xer & PPC_XER_COUNT);
        return;

    /* caches and ordering */
    case 1014:                                                      /* dcbz */
        ea &= ~31u;
        for (int k = 0; k < 32; k += 4)
            wr32(cpu, ea + k, 0);
        return;
    case 982:                                                       /* icbi */
        cpu->icbi++;
        return;
    case 54: case 86: case 246: case 278:                           /* dcbst dcbf dcbtst dcbt */
    case 758:                                                       /* dcba */
    case 598: case 854:                                             /* sync eieio */
        return;

    /* floating point, indexed */
    case 535: fp_load_single(cpu, rd, ea); return;                                  /* lfsx */
    case 599: fp_load_double(cpu, rd, ea); return;                                  /* lfdx */
    case 663: fp_store_single(cpu, rd, ea); return;                                 /* stfsx */
    case 727: fp_store_double(cpu, rd, ea); return;                                 /* stfdx */
    case 567: ea = g[ra] + b; fp_load_single(cpu, rd, ea); g[ra] = ea; return;      /* lfsux */
    case 631: ea = g[ra] + b; fp_load_double(cpu, rd, ea); g[ra] = ea; return;      /* lfdux */
    case 695: ea = g[ra] + b; fp_store_single(cpu, rd, ea); g[ra] = ea; return;     /* stfsux */
    case 759: ea = g[ra] + b; fp_store_double(cpu, rd, ea); g[ra] = ea; return;     /* stfdux */
    case 983: wr32(cpu, ea, (uint32_t)cpu->fpr[rd]); return;                        /* stfiwx */

    /* supervisor only */
    case 83: case 146: case 210: case 242: case 306: case 370: case 470: case 566: case 595: case 659:
        privileged(cpu);
    default:
        illegal(cpu);
    }

    /* the logical and shift group writes rA and records */
    g[ra] = r;
    if (RC(i))
        record(cpu, r);
}

static void execute(struct ppc_cpu *cpu, uint32_t i)
{
    uint32_t *g = cpu->gpr;
    int rd = RD(i), ra = RA(i);
    uint32_t a = g[ra], simm = SIMM(i), uimm = UIMM(i), ea, r;
    bool ca, ov;

    switch (OPCD(i)) {
    case 3:  trap(cpu, rd, a, simm); return;                        /* twi */
    case 7:  g[rd] = (uint32_t)((int32_t)a * (int32_t)simm); return; /* mulli */
    case 8:  g[rd] = add3(~a, simm, 1, &ca, &ov); set_ca(cpu, ca); return;   /* subfic */
    case 10:                                                        /* cmpli */
        if (i & 0x00200000) illegal(cpu);
        set_crf(cpu, CRFD(i), compare_unsigned(cpu, a, uimm));
        return;
    case 11:                                                        /* cmpi */
        if (i & 0x00200000) illegal(cpu);
        set_crf(cpu, CRFD(i), compare_signed(cpu, (int32_t)a, (int32_t)simm));
        return;
    case 12:                                                        /* addic */
    case 13:                                                        /* addic. */
        r = add3(a, simm, 0, &ca, &ov);
        g[rd] = r;
        set_ca(cpu, ca);
        if (OPCD(i) == 13)
            record(cpu, r);
        return;
    case 14: g[rd] = ra0(cpu, i) + simm; return;                    /* addi */
    case 15: g[rd] = ra0(cpu, i) + (uimm << 16); return;            /* addis */
    case 16: {                                                      /* bc */
        uint32_t target = (uint32_t)(int32_t)(int16_t)(i & 0xFFFC) + (i & 2 ? 0 : cpu->insn_pc);
        if (branch_taken(cpu, rd, ra))
            cpu->pc = target;
        if (i & 1)
            cpu->lr = cpu->insn_pc + 4;
        return;
    }
    case 17:                                                        /* sc */
        if (!(i & 2)) illegal(cpu);
        raise_ex(cpu, PPC_EXC_SYSCALL, 0, 0);
    case 18: {                                                      /* b */
        uint32_t li = (uint32_t)((int32_t)(i << 6) >> 6) & ~3u;
        cpu->pc = li + (i & 2 ? 0 : cpu->insn_pc);
        if (i & 1)
            cpu->lr = cpu->insn_pc + 4;
        return;
    }
    case 19: op19(cpu, i); return;
    case 20:                                                        /* rlwimi */
    case 21: {                                                      /* rlwinm */
        uint32_t m = mask(MB(i), ME(i));
        r = rot(g[rd], RB(i)) & m;
        if (OPCD(i) == 20)
            r |= a & ~m;
        g[ra] = r;
        if (RC(i)) record(cpu, r);
        return;
    }
    case 23:                                                        /* rlwnm */
        r = rot(g[rd], g[RB(i)] & 31) & mask(MB(i), ME(i));
        g[ra] = r;
        if (RC(i)) record(cpu, r);
        return;
    case 24: g[ra] = g[rd] | uimm; return;                          /* ori */
    case 25: g[ra] = g[rd] | uimm << 16; return;                    /* oris */
    case 26: g[ra] = g[rd] ^ uimm; return;                          /* xori */
    case 27: g[ra] = g[rd] ^ uimm << 16; return;                    /* xoris */
    case 28: r = g[rd] & uimm; g[ra] = r; record(cpu, r); return;   /* andi. */
    case 29: r = g[rd] & uimm << 16; g[ra] = r; record(cpu, r); return;    /* andis. */
    case 31: op31(cpu, i); return;

    /* loads and stores, displacement */
    case 32: g[rd] = rd32(cpu, ra0(cpu, i) + simm); return;         /* lwz */
    case 34: g[rd] = rd8(cpu, ra0(cpu, i) + simm); return;          /* lbz */
    case 40: g[rd] = rd16(cpu, ra0(cpu, i) + simm); return;         /* lhz */
    case 42: g[rd] = (uint32_t)(int32_t)(int16_t)rd16(cpu, ra0(cpu, i) + simm); return;  /* lha */
    case 33: ea = a + simm; r = rd32(cpu, ea); g[rd] = r; g[ra] = ea; return;     /* lwzu */
    case 35: ea = a + simm; r = rd8(cpu, ea); g[rd] = r; g[ra] = ea; return;      /* lbzu */
    case 41: ea = a + simm; r = rd16(cpu, ea); g[rd] = r; g[ra] = ea; return;     /* lhzu */
    case 43:                                                        /* lhau */
        ea = a + simm; r = (uint32_t)(int32_t)(int16_t)rd16(cpu, ea); g[rd] = r; g[ra] = ea; return;
    case 36: wr32(cpu, ra0(cpu, i) + simm, g[rd]); return;          /* stw */
    case 38: wr8(cpu, ra0(cpu, i) + simm, g[rd]); return;           /* stb */
    case 44: wr16(cpu, ra0(cpu, i) + simm, g[rd]); return;          /* sth */
    case 37: ea = a + simm; wr32(cpu, ea, g[rd]); g[ra] = ea; return;     /* stwu */
    case 39: ea = a + simm; wr8(cpu, ea, g[rd]); g[ra] = ea; return;      /* stbu */
    case 45: ea = a + simm; wr16(cpu, ea, g[rd]); g[ra] = ea; return;     /* sthu */
    case 46:                                                        /* lmw */
        ea = ra0(cpu, i) + simm;
        for (int k = rd; k < 32; k++, ea += 4)
            g[k] = rd32(cpu, ea);
        return;
    case 47:                                                        /* stmw */
        ea = ra0(cpu, i) + simm;
        for (int k = rd; k < 32; k++, ea += 4)
            wr32(cpu, ea, g[k]);
        return;

    /* floating point */
    case 48: fp_load_single(cpu, rd, ra0(cpu, i) + simm); return;                   /* lfs */
    case 50: fp_load_double(cpu, rd, ra0(cpu, i) + simm); return;                   /* lfd */
    case 52: fp_store_single(cpu, rd, ra0(cpu, i) + simm); return;                  /* stfs */
    case 54: fp_store_double(cpu, rd, ra0(cpu, i) + simm); return;                  /* stfd */
    case 49: ea = a + simm; fp_load_single(cpu, rd, ea); g[ra] = ea; return;        /* lfsu */
    case 51: ea = a + simm; fp_load_double(cpu, rd, ea); g[ra] = ea; return;        /* lfdu */
    case 53: ea = a + simm; fp_store_single(cpu, rd, ea); g[ra] = ea; return;       /* stfsu */
    case 55: ea = a + simm; fp_store_double(cpu, rd, ea); g[ra] = ea; return;       /* stfdu */
    case 59:
        if (!(i & 0x20) || !fp_arith(cpu, i, true))
            illegal(cpu);
        return;
    case 63: fp_op63(cpu, i); return;
    default:
        illegal(cpu);
    }
}

/* ---- for the translator (src/ppc/jit.c) ---- */

/* One floating-point instruction the translator has checked is valid:
 * arithmetic, compares, moves, conversions and the FPSCR instructions,
 * none of which touch memory or raise an exception. */
void ppc_fp_exec(struct ppc_cpu *cpu, uint32_t i) { execute(cpu, i); }
uint64_t ppc_single_to_double(uint32_t f) { return single_to_double(f); }
uint32_t ppc_double_to_single(uint64_t d) { return double_to_single(d); }

/* ---- running ---- */

void ppc_init(struct ppc_cpu *cpu, const struct ppc_bus *bus)
{
    *cpu = (struct ppc_cpu){ .bus = *bus };
}

int ppc_step(struct ppc_cpu *cpu)
{
    cpu->ex.vector = 0;
    cpu->insn_pc = cpu->pc;
    if (ppc_setjmp(cpu->abort)) {
        cpu->fetching = false;
        cpu->pc = cpu->ex.srr0;
        return cpu->ex.vector;
    }
    cpu->fetching = true;
    if (cpu->pc & 3)
        raise_ex(cpu, PPC_EXC_ISI, 0x08000000, 0);
    cpu->ir = rd32(cpu, cpu->pc);
    cpu->fetching = false;
    cpu->pc += 4;
    execute(cpu, cpu->ir);
    cpu->instructions++;
    return 0;
}

uint64_t ppc_run(struct ppc_cpu *cpu, uint64_t n)
{
    if (cpu->fast_run)
        return cpu->fast_run(cpu, n);
    uint64_t done = 0;
    while (done < n) {
        if (ppc_step(cpu))
            break;
        done++;
    }
    return done;
}
