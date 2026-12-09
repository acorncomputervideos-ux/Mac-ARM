/*
 * Host test for the PowerPC interpreter (src/ppc, docs/PPC.md).
 *
 * Hand-written checks of the parts that are easy to get wrong, then, for
 * each vectors file given on the command line (made by
 * tools/ppc_oracle.py with Unicorn), one instruction per record from the
 * recorded state, compared with what Unicorn did: every register, the
 * bytes stored, or the exception taken.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppc/ppc.h"

#define MEM_SIZE 0x100000u
#define CODE 0x80000u

static uint8_t *mem, *image;
static int failures;

/* bytes written by the instruction, for the vectors */
static uint32_t wlog[4096];
static int nwlog;

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

/* ---- the bus: 1 MB at 0, anything else a bus error ---- */

static struct ppc_cpu *bus_cpu;

static void need(uint32_t a, uint32_t n, bool write)
{
    if (a >= MEM_SIZE || MEM_SIZE - a < n)
        ppc_bus_error(bus_cpu, a, write);
}

static void logw(uint32_t a, int n)
{
    for (int k = 0; k < n && nwlog < 4096; k++)
        wlog[nwlog++] = a + k;
}

static uint8_t r8(void *c, uint32_t a) { (void)c; need(a, 1, false); return mem[a]; }
static uint16_t r16(void *c, uint32_t a) { (void)c; need(a, 2, false); return (uint16_t)(mem[a] << 8 | mem[a + 1]); }
static uint32_t r32(void *c, uint32_t a)
{
    (void)c; need(a, 4, false);
    return (uint32_t)mem[a] << 24 | mem[a + 1] << 16 | mem[a + 2] << 8 | mem[a + 3];
}
static void w8(void *c, uint32_t a, uint8_t v) { (void)c; need(a, 1, true); mem[a] = v; logw(a, 1); }
static void w16(void *c, uint32_t a, uint16_t v)
{
    (void)c; need(a, 2, true); mem[a] = (uint8_t)(v >> 8); mem[a + 1] = (uint8_t)v; logw(a, 2);
}
static void w32(void *c, uint32_t a, uint32_t v)
{
    (void)c; need(a, 4, true);
    mem[a] = (uint8_t)(v >> 24); mem[a + 1] = (uint8_t)(v >> 16); mem[a + 2] = (uint8_t)(v >> 8); mem[a + 3] = (uint8_t)v;
    logw(a, 4);
}

static const struct ppc_bus bus = { NULL, r8, r16, r32, w8, w16, w32 };

static void put32(uint32_t a, uint32_t v)
{
    mem[a] = (uint8_t)(v >> 24); mem[a + 1] = (uint8_t)(v >> 16); mem[a + 2] = (uint8_t)(v >> 8); mem[a + 3] = (uint8_t)v;
}

/* ---- hand-written checks ---- */

static struct ppc_cpu cpu;

/* run one instruction at CODE */
static int one(uint32_t insn)
{
    put32(CODE, insn);
    cpu.pc = CODE;
    return ppc_step(&cpu);
}

/* run a little program from CODE until pc reaches `end` */
static int prog(const uint32_t *words, int n, int max_steps)
{
    for (int k = 0; k < n; k++)
        put32(CODE + 4 * k, words[k]);
    cpu.pc = CODE;
    int steps = 0;
    while (cpu.pc != CODE + 4u * n && steps++ < max_steps) {
        int v = ppc_step(&cpu);
        if (v)
            return v;
    }
    return 0;
}

static void reset(void)
{
    ppc_init(&cpu, &bus);
    bus_cpu = &cpu;
    memset(mem, 0, MEM_SIZE);
}

static void hand_tests(void)
{
    reset();

    /* addi/add. with CR0 */
    cpu.gpr[3] = 5; cpu.gpr[4] = 0xFFFFFFFA;
    check(one(0x38630001) == 0 && cpu.gpr[3] == 6, "addi");
    check(one(0x7C632215) == 0 && cpu.gpr[3] == 0 && cpu.cr >> 28 == PPC_CR_EQ, "add. sets CR0 EQ");

    /* addo.: overflow sets OV and SO, and CR0[SO] */
    cpu.xer = 0; cpu.gpr[3] = 0x7FFFFFFF; cpu.gpr[4] = 1;
    one(0x7C632615);                                    /* addo. r3,r3,r4 */
    check(cpu.gpr[3] == 0x80000000 && (cpu.xer & (PPC_XER_OV | PPC_XER_SO)) == (PPC_XER_OV | PPC_XER_SO),
          "addo. overflow");
    check(cpu.cr >> 28 == (PPC_CR_LT | PPC_CR_SO), "addo. CR0 LT|SO");
    /* SO sticks; OV clears on the next addo */
    cpu.gpr[3] = 1;
    one(0x7C632614);                                    /* addo r3,r3,r4 */
    check((cpu.xer & PPC_XER_OV) == 0 && (cpu.xer & PPC_XER_SO), "SO is sticky");

    /* carries: addc/adde chain a 64-bit add */
    cpu.xer = 0;
    cpu.gpr[3] = 0xFFFFFFFF; cpu.gpr[4] = 1;            /* low words */
    cpu.gpr[5] = 1; cpu.gpr[6] = 2;                     /* high words */
    uint32_t add64[] = { 0x7C632014, 0x7CA53114 };      /* addc r3,r3,r4 ; adde r5,r5,r6 */
    prog(add64, 2, 10);
    check(cpu.gpr[3] == 0 && cpu.gpr[5] == 4 && !(cpu.xer & PPC_XER_CA), "addc/adde");

    /* subfic and subfe borrow */
    cpu.gpr[3] = 5;
    one(0x20630003);                                    /* subfic r3,r3,3: 3 - 5 */
    check(cpu.gpr[3] == 0xFFFFFFFE && !(cpu.xer & PPC_XER_CA), "subfic borrow");

    /* divide: divw by zero sets OV under OE */
    cpu.xer = 0; cpu.gpr[3] = 7; cpu.gpr[4] = 0;
    one(0x7C6327D6);                                    /* divwo r3,r3,r4 */
    check((cpu.xer & PPC_XER_OV) != 0, "divwo by zero sets OV");
    cpu.xer = 0; cpu.gpr[3] = (uint32_t)-7; cpu.gpr[4] = 2;
    one(0x7C6323D6);                                    /* divw r3,r3,r4 */
    check(cpu.gpr[3] == (uint32_t)-3, "divw truncates toward zero");

    /* rotate and mask */
    cpu.gpr[4] = 0x12345678;
    one(0x5483463E);                                    /* rlwinm r3,r4,8,24,31 */
    check(cpu.gpr[3] == 0x12, "rlwinm extract byte");
    cpu.gpr[3] = 0xFFFFFFFF;
    one(0x5083060E);                                    /* rlwimi r3,r4,0,24,7 (wrapping mask) */
    check(cpu.gpr[3] == 0x12FFFF78, "rlwimi with a wrapping mask");

    /* sraw: shift of 32 or more gives the sign, and CA */
    cpu.gpr[4] = 0x80000001; cpu.gpr[5] = 40;
    one(0x7C832E30);                                    /* sraw r3,r4,r5 */
    check(cpu.gpr[3] == 0xFFFFFFFF && (cpu.xer & PPC_XER_CA), "sraw by 40");
    one(0x7C830E70);                                    /* srawi r3,r4,1 */
    check(cpu.gpr[3] == 0xC0000000 && (cpu.xer & PPC_XER_CA), "srawi CA from a lost 1");

    /* a loop: mtctr / bdnz */
    cpu.gpr[3] = 0; cpu.gpr[4] = 10;
    uint32_t loop[] = { 0x7C8903A6, 0x38630002, 0x4200FFFC };   /* mtctr r4 ; addi r3,r3,2 ; bdnz -4 */
    prog(loop, 3, 100);
    check(cpu.gpr[3] == 20 && cpu.ctr == 0, "bdnz loop");

    /* bl / blr */
    uint32_t call[] = { 0x48000009, 0x48000010, 0x38600063, 0x4E800020, 0, 0 };  /* bl +8 ; b +16 ; li r3,99 ; blr */
    cpu.gpr[3] = 0;
    prog(call, 6, 10);
    check(cpu.gpr[3] == 99 && cpu.lr == CODE + 4, "bl/blr");

    /* loads and stores */
    cpu.gpr[4] = 0x1000; cpu.gpr[5] = 0xA1B2C3D4;
    one(0x90A40004);                                    /* stw r5,4(r4) */
    check(mem[0x1004] == 0xA1 && mem[0x1007] == 0xD4, "stw big-endian");
    one(0xA8640006);                                    /* lha r3,6(r4) */
    check(cpu.gpr[3] == 0xFFFFC3D4, "lha sign-extends");
    cpu.gpr[6] = 4;
    one(0x7C64342C);                                    /* lwbrx r3,r4,r6 */
    check(cpu.gpr[3] == 0xD4C3B2A1, "lwbrx");
    one(0x84640004);                                    /* lwzu r3,4(r4) */
    check(cpu.gpr[3] == 0xA1B2C3D4 && cpu.gpr[4] == 0x1004, "lwzu updates rA");

    /* stmw / lmw */
    for (int k = 29; k < 32; k++) cpu.gpr[k] = 0x100 * k;
    cpu.gpr[4] = 0x2000;
    one(0xBFA40000);                                    /* stmw r29,0(r4) */
    for (int k = 29; k < 32; k++) cpu.gpr[k] = 0;
    one(0xBBA40000);                                    /* lmw r29,0(r4) */
    check(cpu.gpr[29] == 0x1D00 && cpu.gpr[31] == 0x1F00, "stmw/lmw");

    /* lswi of 6 bytes: two registers, the second padded with zeros */
    memcpy(mem + 0x3000, "abcdef", 6);
    cpu.gpr[4] = 0x3000;
    one(0x7CE434AA);                                    /* lswi r7,r4,6 */
    check(cpu.gpr[7] == 0x61626364 && cpu.gpr[8] == 0x65660000, "lswi");

    /* lwarx / stwcx. */
    cpu.gpr[4] = 0x4000; put32(0x4000, 5); cpu.gpr[5] = 9;
    one(0x7C602028);                                    /* lwarx r3,0,r4 */
    one(0x7CA0212D);                                    /* stwcx. r5,0,r4 */
    check(mem[0x4003] == 9 && (cpu.cr >> 28 & PPC_CR_EQ), "stwcx. after lwarx stores");
    cpu.gpr[5] = 11;
    one(0x7CA0212D);
    check(mem[0x4003] == 9 && !(cpu.cr >> 28 & PPC_CR_EQ), "stwcx. without a reservation fails");
    cpu.gpr[4] = 0x4002;
    check(one(0x7C602028) == PPC_EXC_ALIGNMENT && cpu.ex.dar == 0x4002, "lwarx misaligned");

    /* dcbz clears its 32-byte block */
    memset(mem + 0x5000, 0xEE, 64);
    cpu.gpr[4] = 0x5011;
    one(0x7C0027EC);                                    /* dcbz 0,r4 */
    check(mem[0x4FFF] == 0 && mem[0x5000] == 0 && mem[0x501F] == 0 && mem[0x5020] == 0xEE, "dcbz");

    /* CR: mcrf, crxor, mfcr/mtcrf */
    cpu.cr = 0x80000000;
    one(0x4F800000);                                    /* mcrf cr7,cr0 */
    check(cpu.cr == 0x80000008, "mcrf");
    one(0x4C421182);                                    /* crclr 2 (crxor 2,2,2) */
    cpu.gpr[3] = 0x12345678;
    one(0x7C6FF120);                                    /* mtcrf 0xFF,r3 (mtcr) */
    check(cpu.cr == 0x12345678, "mtcr");
    one(0x7C800026);                                    /* mfcr r4 */
    check(cpu.gpr[4] == 0x12345678, "mfcr");

    /* XER: mcrxr moves SO/OV/CA to a CR field */
    cpu.gpr[3] = 0xE000007F;
    one(0x7C6103A6);                                    /* mtxer r3 */
    check(cpu.xer == 0xE000007F, "mtxer");
    one(0x7F800400);                                    /* mcrxr cr7 */
    check((cpu.cr & 0xF) == 0xE && cpu.xer == 0x7F, "mcrxr");

    /* exceptions: the registers are left alone, pc at the instruction */
    cpu.gpr[3] = 1;
    check(one(0x0C830001) == PPC_EXC_PROGRAM && cpu.ex.srr1 == PPC_PROGRAM_TRAP && cpu.pc == CODE,
          "twi trap");                                  /* tweqi r3,1 */
    check(one(0x7C6000A6) == PPC_EXC_PROGRAM && cpu.ex.srr1 == PPC_PROGRAM_PRIVILEGED, "mfmsr privileged");
    check(one(0) == PPC_EXC_PROGRAM && cpu.ex.srr1 == PPC_PROGRAM_ILLEGAL, "illegal");
    check(one(0x44000002) == PPC_EXC_SYSCALL && cpu.pc == CODE + 4, "sc");
    check(one(0xFC20182C) == PPC_EXC_PROGRAM && cpu.ex.srr1 == PPC_PROGRAM_ILLEGAL, "fsqrt: not on a 750");
    cpu.gpr[4] = 0x200000;
    check(one(0x80640000) == PPC_EXC_DSI && cpu.ex.dar == 0x200000 && cpu.gpr[3] == 1, "load fault");
    check(one(0x49000000) == 0 && cpu.pc == CODE + 0x01000000, "branch out of memory");
    check(ppc_step(&cpu) == PPC_EXC_ISI && cpu.pc == CODE + 0x01000000, "fetch fault");

    /* mftb counts instructions without a timebase callback */
    uint64_t n = cpu.instructions;
    one(0x7C6C42E6);                                    /* mftb r3 */
    check(cpu.gpr[3] == (uint32_t)n, "mftb");
}

/* ---- floating point: the basics, and where the architecture and QEMU differ ---- */

static uint64_t D(double d) { uint64_t v; memcpy(&v, &d, 8); return v; }

/* A-form: op frD,frA,frC,frB (xo in bits 1-5) */
static uint32_t fa(int op, int xo, int d, int a, int b, int c, int rc)
{
    return (uint32_t)op << 26 | d << 21 | a << 16 | b << 11 | c << 6 | xo << 1 | rc;
}

static uint32_t fx(int xo, int d, int a, int b, int rc)
{
    return 63u << 26 | d << 21 | a << 16 | b << 11 | xo << 1 | rc;
}

static void fp_tests(void)
{
    reset();

    /* fadd, fdiv: results, FI, FPRF */
    cpu.fpr[2] = D(1.0); cpu.fpr[3] = D(2.0);
    one(fa(63, 21, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(3.0) && !(cpu.fpscr & 0x00020000) && (cpu.fpscr >> 12 & 0x1F) == 0x04, "fadd 1+2");
    cpu.fpr[3] = D(3.0);
    one(fa(63, 18, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(1.0 / 3.0) && (cpu.fpscr & 0x82020000) == 0x82020000, "fdiv 1/3: XX, FX, FI");

    /* fmadd rounds once: (1 + 2^-30)^2 - 1 keeps the 2^-60 term */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(1.0 + 0x1p-30); cpu.fpr[3] = D(-1.0);
    one(fa(63, 29, 1, 2, 3, 2, 0));                     /* fmadd f1,f2,f2,f3 */
    check(cpu.fpr[1] == D(0x1p-29 + 0x1p-60), "fmadd single rounding");

    /* fnmadd rounds, then negates: in round-toward-+inf, -(1 + 2^-60 rounded up) */
    cpu.fpscr = 2;
    cpu.fpr[2] = D(1.0); cpu.fpr[4] = D(1.0); cpu.fpr[3] = D(0x1p-60);
    one(fa(63, 31, 1, 2, 3, 4, 0));                     /* fnmadd f1,f2,f4,f3 */
    check(cpu.fpr[1] == D(-(1.0 + 0x1p-52)), "fnmadd rounds before negating");

    /* single precision: fadds rounds to single; a single denormal is classed as one */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(1.0); cpu.fpr[3] = D(0x1p-30);
    one(fa(59, 21, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(1.0) && (cpu.fpscr & 0x00020000), "fadds rounds to single");
    cpu.fpr[2] = D(0x1p-130); cpu.fpr[3] = D(0x1p-131);
    one(fa(59, 21, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(0x1p-130 + 0x1p-131) && (cpu.fpscr >> 12 & 0x1F) == 0x14, "fadds single denormal class");

    /* invalid: inf - inf gives the default NaN, VXISI, VX, FX */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(__builtin_inf()); cpu.fpr[3] = D(__builtin_inf());
    one(fa(63, 20, 1, 2, 3, 0, 1));                     /* fsub. */
    check(cpu.fpr[1] == 0x7FF8000000000000ull && (cpu.fpscr & 0xA0800000) == 0xA0800000 &&
          (cpu.cr >> 24 & 0xF) == 0xA, "fsub. inf-inf");
    /* FX is set only when an exception bit goes from 0 to 1 */
    cpu.fpscr &= ~0x80000000u;
    one(fa(63, 20, 1, 2, 3, 0, 0));
    check(!(cpu.fpscr & 0x80000000u), "FX: no new exception, no FX");
    /* an enabled invalid operation leaves the target alone */
    cpu.fpscr = 0x80;                                   /* VE */
    cpu.fpr[1] = D(5.0);
    one(fa(63, 20, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(5.0) && (cpu.fpscr & 0x40000000), "VE: target kept, FEX");
    /* zero divide */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(1.0); cpu.fpr[3] = D(0.0);
    one(fa(63, 18, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(__builtin_inf()) && (cpu.fpscr & 0x04000000), "fdiv by zero: ZX, inf");
    cpu.fpscr = 0;
    one(fa(59, 24, 1, 0, 3, 0, 0));                     /* fres f1,f3 (zero) */
    check(cpu.fpr[1] == D(__builtin_inf()) && (cpu.fpscr & 0x04000000), "fres of zero: ZX");

    /* overflow and underflow, plain and enabled (the exponent-adjusted result) */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(0x1p1000); cpu.fpr[3] = D(0x1p100);
    one(fa(63, 25, 1, 2, 0, 3, 0));                     /* fmul */
    check(cpu.fpr[1] == D(__builtin_inf()) && (cpu.fpscr & 0x12000000) == 0x12000000, "overflow");
    cpu.fpscr = 0x40;                                   /* OE */
    one(fa(63, 25, 1, 2, 0, 3, 0));
    check(cpu.fpr[1] == D(0x1p-436) && (cpu.fpscr & 0x50000000) == 0x50000000, "OE: adjusted result");
    cpu.fpscr = 0;
    cpu.fpr[2] = D(0x1p-1000); cpu.fpr[3] = D(0x1p-60);
    one(fa(63, 25, 1, 2, 0, 3, 0));
    check(cpu.fpr[1] == D(0x1p-1060) && !(cpu.fpscr & 0x08000000), "exact denormal: no UX");
    cpu.fpr[3] = D(0x1p-60 * 3);
    one(fa(63, 25, 1, 2, 0, 3, 0));
    check(cpu.fpr[1] == D(0x1p-1060 * 3) && !(cpu.fpscr & 0x08000000), "exact denormal: no UX (2)");
    cpu.fpr[2] = D(1.0 / 3.0); cpu.fpr[3] = D(0x1p-1060);
    one(fa(63, 25, 1, 2, 0, 3, 0));
    check((cpu.fpscr & 0x0A000000) == 0x0A000000, "inexact denormal: UX, XX");

    /* a single-precision denormal has fewer bits: 2^-140 + 2^-160 loses the 2^-160 */
    cpu.fpscr = 0;
    cpu.fpr[2] = D(0x1p-140); cpu.fpr[3] = D(0x1p-160);
    one(fa(59, 21, 1, 2, 3, 0, 0));
    check(cpu.fpr[1] == D(0x1p-140) && (cpu.fpscr & 0x0A000000) == 0x0A000000, "fadds denormalizes: UX, XX");
    /* UE enabled: an exact tiny result still underflows, exponent-adjusted */
    cpu.fpscr = 0x20;
    cpu.fpr[2] = D(0x1p-1000); cpu.fpr[3] = D(0x1p-60);
    one(fa(63, 25, 1, 2, 0, 3, 0));
    check(cpu.fpr[1] == D(0x1p476) && (cpu.fpscr & 0x48000000) == 0x48000000 && !(cpu.fpscr & 0x02000000),
          "UE: exact tiny result adjusted, UX");
    /* fmadd: SNaN times infinity plus infinity is only VXSNAN */
    cpu.fpscr = 0;
    cpu.fpr[2] = 0x7FF0000000000001ull; cpu.fpr[3] = D(__builtin_inf()); cpu.fpr[4] = D(-__builtin_inf());
    one(fa(63, 29, 1, 2, 4, 3, 0));
    check(cpu.fpr[1] == 0x7FF8000000000001ull && (cpu.fpscr & 0x01F80000) == 0x01000000, "fmadd SNaN*inf-inf");

    /* conversions */
    cpu.fpscr = 0;
    cpu.fpr[3] = D(-5.5);
    one(fx(14, 1, 0, 3, 0));                            /* fctiw: to nearest even */
    check((uint32_t)cpu.fpr[1] == (uint32_t)-6, "fctiw -5.5");
    one(fx(15, 1, 0, 3, 0));                            /* fctiwz */
    check((uint32_t)cpu.fpr[1] == (uint32_t)-5, "fctiwz -5.5");
    cpu.fpr[3] = D(1e30);
    one(fx(14, 1, 0, 3, 0));
    check((uint32_t)cpu.fpr[1] == 0x7FFFFFFF && (cpu.fpscr & 0x100), "fctiw of a large positive number");
    cpu.fpr[3] = D(1.0 + 0x1p-30);
    one(fx(12, 1, 0, 3, 0));                            /* frsp */
    check(cpu.fpr[1] == D(1.0) && (cpu.fpscr & 0x00020000), "frsp");

    /* loads and stores of singles */
    put32(0x6000, 0x3FC00000);                          /* 1.5f */
    cpu.gpr[4] = 0x6000;
    one(0xC0240000);                                    /* lfs f1,0(r4) */
    check(cpu.fpr[1] == D(1.5), "lfs");
    put32(0x6000, 0x00000001);                          /* the smallest single denormal */
    one(0xC0240000);
    check(cpu.fpr[1] == D(0x1p-149), "lfs denormal");
    cpu.fpr[1] = D(0x1p-140);
    one(0xD0240004);                                    /* stfs f1,4(r4) */
    check(mem[0x6004] == 0 && mem[0x6006] == 0x02 && mem[0x6007] == 0, "stfs denormalizes");
    cpu.fpr[1] = D(2.5);
    one(0xD8240008);                                    /* stfd f1,8(r4) */
    check(mem[0x6008] == 0x40 && mem[0x6009] == 0x04 && mem[0x600F] == 0, "stfd");

    /* compares: fcmpo of a NaN sets VXVC, FPCC unordered; FI and C stay */
    cpu.fpscr = 0x00030000;                             /* FI, C */
    cpu.fpr[2] = 0x7FF8000000000000ull; cpu.fpr[3] = D(1.0);
    one(fx(32, 7 << 2, 2, 3, 0));                       /* fcmpo cr7,f2,f3 */
    check((cpu.cr & 0xF) == 1 && (cpu.fpscr & 0x00080000) && (cpu.fpscr & 0x00031000) == 0x00031000,
          "fcmpo unordered");
    cpu.fpr[2] = D(-0.0); cpu.fpr[3] = D(0.0);
    one(fx(0, 6 << 2, 2, 3, 0));                        /* fcmpu cr6,f2,f3 */
    check((cpu.cr >> 4 & 0xF) == 2, "fcmpu -0 == +0");

    /* fsel, fabs, fneg, mffs, mtfsfi, mtfsb1 */
    cpu.fpr[2] = D(-0.0); cpu.fpr[3] = D(7.0); cpu.fpr[4] = D(9.0);
    one(fa(63, 23, 1, 2, 3, 4, 0));                     /* fsel f1,f2,f4,f3 */
    check(cpu.fpr[1] == D(9.0), "fsel takes -0 as >= 0");
    one(fx(264, 1, 0, 2, 0));
    check(cpu.fpr[1] == D(0.0), "fabs");
    cpu.fpscr = 0x12345678;
    one(fx(583, 1, 0, 0, 0));
    check(cpu.fpr[1] == 0x12345678, "mffs");
    cpu.fpscr = 0;
    one(63u << 26 | 3 << 23 | 0xB << 12 | 134 << 1);    /* mtfsfi 3,0xB: VXVC, FI, C */
    check(cpu.fpscr == 0x200B0000, "mtfsfi sets FI; VX follows");
    cpu.fpscr = 0;
    one(fx(38, 3, 0, 0, 0));                            /* mtfsb1 OX */
    check(cpu.fpscr == 0x90000000, "mtfsb1 OX sets FX");
}

/* ---- the vectors ---- */

static const char *const reg_names[37] = {
    "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
    "r16", "r17", "r18", "r19", "r20", "r21", "r22", "r23", "r24", "r25", "r26", "r27", "r28", "r29", "r30", "r31",
    "cr", "xer", "lr", "ctr", "pc",
};

/* Unicorn's interrupt number for each of our exceptions */
static int unicorn_intr(const struct ppc_cpu *c)
{
    switch (c->ex.vector) {
    case PPC_EXC_ALIGNMENT: return 5;
    case PPC_EXC_PROGRAM: return c->ex.srr1 == PPC_PROGRAM_ILLEGAL ? 96 : 6;
    case PPC_EXC_SYSCALL: return 8;
    default: return -1;
    }
}

static uint32_t rd32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void make_image(void)
{
    uint32_t v = 1;
    for (uint32_t k = 0; k < MEM_SIZE; k++) {
        v ^= v << 13; v ^= v >> 17; v ^= v << 5;
        image[k] = (uint8_t)v;
    }
}

static int replay(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("%s: cannot open\n", path); return 1; }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)len);
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) { fclose(f); return 1; }
    fclose(f);
    if (len < 12 || memcmp(buf, "PPCV", 4) || rd32le(buf + 4) != 2) {
        printf("%s: not a vectors file\n", path);
        return 1;
    }

    make_image();
    memcpy(mem, image, MEM_SIZE);
    uint32_t count = rd32le(buf + 8);
    const uint8_t *p = buf + 12;
    int bad = 0, ran = 0, skipped = 0;
    for (uint32_t n = 0; n < count; n++) {
        /* a record: status, interrupt, writes, instruction, flags, FPSCR bits not compared;
         * then the state before (GPRs, CR, XER, LR, CTR, FPSCR, FPRs) and after (the same
         * with PC after CTR), then the bytes written */
        int status = p[0], intr = p[1], nw = p[2] | p[3] << 8;
        uint32_t insn = rd32le(p + 4), flags = rd32le(p + 8), ignore = rd32le(p + 12), in[36], want[37];
        for (int k = 0; k < 36; k++) in[k] = rd32le(p + 16 + 4 * k);
        uint32_t fpscr_in = rd32le(p + 160), fpscr_want = rd32le(p + 568);
        uint64_t fin[32], fwant[32];
        for (int k = 0; k < 32; k++) {
            fin[k] = rd32le(p + 164 + 8 * k) | (uint64_t)rd32le(p + 168 + 8 * k) << 32;
            fwant[k] = rd32le(p + 572 + 8 * k) | (uint64_t)rd32le(p + 576 + 8 * k) << 32;
        }
        for (int k = 0; k < 37; k++) want[k] = rd32le(p + 420 + 4 * k);
        const uint8_t *wr = p + 828;
        p = wr + 5 * nw;
        if (status >= 2) { skipped++; continue; }

        ppc_init(&cpu, &bus);
        memcpy(cpu.gpr, in, sizeof cpu.gpr);
        cpu.cr = in[32]; cpu.xer = in[33]; cpu.lr = in[34]; cpu.ctr = in[35];
        cpu.fpscr = fpscr_in;
        memcpy(cpu.fpr, fin, sizeof cpu.fpr);
        put32(CODE, insn);
        nwlog = 0;
        cpu.pc = CODE;
        int v = ppc_step(&cpu);
        ran++;

        char why[200] = "";
        uint32_t got[37];
        memcpy(got, cpu.gpr, sizeof cpu.gpr);
        got[32] = cpu.cr; got[33] = cpu.xer; got[34] = cpu.lr; got[35] = cpu.ctr; got[36] = cpu.pc;
        if (status == 1) {
            if (!v || unicorn_intr(&cpu) != intr)
                snprintf(why, sizeof why, "exception %#x (srr1 %#x), Unicorn's interrupt %d", v, cpu.ex.srr1, intr);
            else
                got[36] = want[36] = 0;     /* Unicorn's pc after an interrupt means nothing */
        } else if (v)
            snprintf(why, sizeof why, "exception %#x (srr1 %#x), none expected", v, cpu.ex.srr1);
        if (ignore & 0x80000000u) {         /* FX not compared: nor its copy in CR1 */
            got[32] &= ~0x08000000u;
            want[32] &= ~0x08000000u;
        }
        for (int k = 0; k < 37 && !why[0]; k++)
            if (got[k] != want[k])
                snprintf(why, sizeof why, "%s = %08x, expected %08x", reg_names[k], got[k], want[k]);
        if (!why[0] && (cpu.fpscr & ~ignore) != (fpscr_want & ~ignore))
            snprintf(why, sizeof why, "fpscr = %08x, expected %08x (in %08x)", cpu.fpscr, fpscr_want, fpscr_in);
        for (int k = 0; k < 32 && !why[0]; k++) {
            uint64_t m = flags & 1 ? 0xFFFFFFFFu : ~0ull;
            if ((cpu.fpr[k] & m) != (fwant[k] & m))
                snprintf(why, sizeof why, "f%d = %016llx, expected %016llx (in %016llx, fpscr %08x)", k,
                         (unsigned long long)cpu.fpr[k], (unsigned long long)fwant[k], (unsigned long long)fin[k],
                         fpscr_in);
        }
        /* stores: every byte expected, and nothing else */
        for (int k = 0; k < nw && !why[0]; k++) {
            uint32_t a = rd32le(wr + 5 * k);
            if (mem[a] != wr[5 * k + 4])
                snprintf(why, sizeof why, "byte at %06x = %02x, expected %02x", a, mem[a], wr[5 * k + 4]);
        }
        for (int k = 0; k < nwlog && !why[0]; k++) {
            uint32_t a = wlog[k];
            bool listed = false;
            for (int j = 0; j < nw && !listed; j++)
                listed = rd32le(wr + 5 * j) == a;
            if (!listed && (a < CODE || a >= CODE + 4) && mem[a] != image[a])   /* the oracle leaves out the instruction's bytes */
                snprintf(why, sizeof why, "stored to %06x, Unicorn did not", a);
        }
        if (why[0] && bad++ < 40)
            printf("  %08x: %s\n", insn, why);

        for (int k = 0; k < nwlog; k++)
            mem[wlog[k]] = image[wlog[k]];
        for (int k = 0; k < nw; k++) {
            uint32_t a = rd32le(wr + 5 * k);
            mem[a] = image[a];
        }
        memcpy(mem + CODE, image + CODE, 4);
    }
    free(buf);
    printf("%s: %d instructions replayed, %d failed (%d skipped or undefined)\n", path, ran, bad, skipped);
    return bad != 0;
}

int main(int argc, char **argv)
{
    mem = malloc(MEM_SIZE);
    image = malloc(MEM_SIZE);
    hand_tests();
    fp_tests();
    int rc = failures != 0;
    printf("test_ppc: %d hand-written failures\n", failures);
    for (int k = 1; k < argc; k++)
        rc |= replay(argv[k]);
    return rc;
}
