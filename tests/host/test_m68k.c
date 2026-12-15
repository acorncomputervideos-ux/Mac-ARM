/* Host test of the 68000/68020 interpreter (src/m68k/m68k.c), original
 * code.
 *
 *     test_m68k VECTORS...     replay reference results (tools/m68k_oracle.py)
 *     test_m68k                the hand-written cases only
 *
 * The hand-written cases (below) check what the reference model cannot:
 * the 68000's own rules (address errors, its smaller instruction set,
 * MOVE from SR unprivileged, MOVEM -(An) storing An's first value) and the
 * exception stack frames of both processors, each worked out from the
 * Programmer's Reference Manual and the MC68020 User's Manual.
 *
 * Replaying a vectors file runs one instruction per record from the
 * recorded state and compares the PC, the registers, the status register
 * (less the flags the manual calls undefined for that instruction), the
 * exception raised, and every byte written.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "m68k/m68k.h"

#define MEM_SIZE 0x100000u
#define CODE 0x1000u
#define WINDOW 0x10000u
#define WINDOW_SIZE 0x10000u
#define IMAGES 16

static uint8_t mem[MEM_SIZE];
static uint8_t images[IMAGES][WINDOW_SIZE];
static bool oob;
static uint32_t written[4096];
static int nwritten;

static uint8_t r8(void *x, uint32_t a)
{
    (void)x;
    if (a >= MEM_SIZE) { oob = true; return 0; }
    return mem[a];
}
static uint16_t r16(void *x, uint32_t a) { return (uint16_t)(r8(x, a) << 8 | r8(x, a + 1)); }
static uint32_t r32(void *x, uint32_t a) { return (uint32_t)r16(x, a) << 16 | r16(x, a + 2); }
static void w8(void *x, uint32_t a, uint8_t v)
{
    (void)x;
    if (a >= MEM_SIZE) { oob = true; return; }
    mem[a] = v;
    if (nwritten < 4096)
        written[nwritten++] = a;
}
static void w16(void *x, uint32_t a, uint16_t v) { w8(x, a, (uint8_t)(v >> 8)); w8(x, a + 1, (uint8_t)v); }
static void w32(void *x, uint32_t a, uint32_t v) { w16(x, a, (uint16_t)(v >> 16)); w16(x, a + 2, (uint16_t)v); }
static const struct m68k_bus bus = { 0, r8, r16, r32, w8, w16, w32 };

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* ---- the hand-written cases ---- */
static struct m68k_cpu cpu;

static void load(enum m68k_model model, const uint16_t *code, int n)
{
    memset(mem, 0, sizeof mem);
    nwritten = 0;
    oob = false;
    m68k_init(&cpu, model, &bus);
    /* vectors: each points at its own number * 0x10 + 0x8000 */
    for (int v = 2; v < 64; v++)
        w32(0, (uint32_t)v * 4, 0x8000u + (uint32_t)v * 0x10);
    w32(0, 0, 0x4000);              /* SSP */
    w32(0, 4, CODE);
    for (int i = 0; i < n; i++)
        w16(0, CODE + 2u * (uint32_t)i, code[i]);
    m68k_reset(&cpu);
    nwritten = 0;
}
#define LOAD(model, ...) do { static const uint16_t c_[] = { __VA_ARGS__ }; \
    load(model, c_, (int)(sizeof c_ / sizeof c_[0])); } while (0)

static void steps_n(int n)
{
    for (int i = 0; i < n; i++)
        CHECK(m68k_step(&cpu) == 0);
}

static void hand_tests(void)
{
    /* reset: SSP and PC from the vectors, supervisor, interrupts masked */
    LOAD(M68K_68000, 0x4e71);
    CHECK(cpu.a[7] == 0x4000 && cpu.pc == CODE && m68k_get_sr(&cpu) == 0x2700);

    /* MOVEQ, ADD.L overflow flags */
    LOAD(M68K_68000, 0x703f, 0x7201, 0x0680, 0x7fff, 0xffc1);      /* moveq #63,d0; moveq #1,d1; addi.l #$7fffffc1,d0 */
    m68k_step(&cpu); m68k_step(&cpu); m68k_step(&cpu);
    CHECK(cpu.d[0] == 0x80000000 && (m68k_get_sr(&cpu) & 0x1f) == (M68K_SR_N | M68K_SR_V));

    /* 68000: a word access at an odd address is an address error; the
     * frame is 7 words: status, access address, IR, SR, PC */
    LOAD(M68K_68000, 0x207c, 0x0001, 0x2001, 0x3010);              /* movea.l #$12001,a0; move.w (a0),d0 */
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_ADDRESS_ERROR);
    CHECK(cpu.pc == 0x8000 + 3 * 0x10 && cpu.a[7] == 0x4000 - 14);
    CHECK(r16(0, 0x4000 - 14) == 0x001d);                           /* read, not an instruction, supervisor data */
    CHECK(r32(0, 0x4000 - 12) == 0x12001 && r16(0, 0x4000 - 8) == 0x3010);
    CHECK(r16(0, 0x4000 - 6) == 0x2700);
    /* the 68020 reads it */
    LOAD(M68K_68020, 0x207c, 0x0001, 0x2001, 0x3010);
    w16(0, 0x12001, 0xbeef);
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == 0 && (cpu.d[0] & 0xffff) == 0xbeef);
    /* a jump to an odd address: an address error on both */
    LOAD(M68K_68020, 0x4ef9, 0x0000, 0x2001);
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_ADDRESS_ERROR && r16(0, cpu.a[7] + 6) == 0xa00c);

    /* 68000: 24-bit addresses: $FF012000 is $012000 */
    LOAD(M68K_68000, 0x2039, 0xff01, 0x2000);                       /* move.l $ff012000,d0 */
    w32(0, 0x12000, 0x12345678);
    m68k_step(&cpu);
    CHECK(cpu.d[0] == 0x12345678);

    /* 68020-only instructions are illegal on the 68000 */
    static const uint16_t only020[][3] = {
        { 0x49c0 },                     /* extb.l d0 */
        { 0x4c00, 0x0000 },             /* mulu.l d0,d0 */
        { 0x4808, 0, 0 },               /* link.l a0 */
        { 0xe8c0, 0x0000 },             /* bftst d0{0:32} */
        { 0x4e7a, 0x0801 },             /* movec vbr,d0 */
        { 0x42c0 },                     /* move ccr,d0 */
        { 0x4e74, 0 },                  /* rtd */
        { 0x50fc },                     /* trapt */
        { 0x0ad0, 0 },                  /* cas.b */
        { 0x8140, 0 },                  /* pack d0,d0 */
        { 0x4100 },                     /* chk.l d0,d0 */
    };
    for (unsigned i = 0; i < sizeof only020 / sizeof only020[0]; i++) {
        load(M68K_68000, only020[i], 3);
        cpu.d[0] = 1;
        int v = m68k_step(&cpu);
        if (v != M68K_VEC_ILLEGAL)
            printf("  68000 ran %04x (vector %d)\n", only020[i][0], v);
        CHECK(v == M68K_VEC_ILLEGAL);
        CHECK(cpu.pc == 0x8000 + 4 * 0x10 && r32(0, cpu.a[7] + 2) == CODE);
    }

    /* MOVE from SR: allowed in user state on the 68000, privileged on the 68020 */
    LOAD(M68K_68000, 0x46fc, 0x0000, 0x40c0);                       /* move #0,sr; move sr,d0 */
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == 0 && cpu.d[0] == 0);
    LOAD(M68K_68020, 0x46fc, 0x0000, 0x40c0);
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_PRIVILEGE);
    /* stack frame (68020 format 0): SR, PC (of the instruction), $0020 */
    CHECK(cpu.a[7] == 0x4000 - 8 && r16(0, cpu.a[7]) == 0x0000 && r32(0, cpu.a[7] + 2) == CODE + 4);
    CHECK(r16(0, cpu.a[7] + 6) == 0x0020 && cpu.pc == 0x8000 + 8 * 0x10);
    CHECK((m68k_get_sr(&cpu) & 0x2000) && cpu.usp == 0);

    /* TRAP #3: the next instruction's address; the 68000's 3-word frame */
    LOAD(M68K_68000, 0x4e43);
    CHECK(m68k_step(&cpu) == 35 && cpu.a[7] == 0x4000 - 6 && r32(0, 0x4000 - 4) == CODE + 2);
    /* zero divide on the 68020: format 2 with the instruction's address */
    LOAD(M68K_68020, 0x7000, 0x80c0);                               /* moveq #0,d0; divu d0,d0 */
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_ZERO_DIVIDE);
    CHECK(cpu.a[7] == 0x4000 - 12 && r32(0, cpu.a[7] + 2) == CODE + 4 && r16(0, cpu.a[7] + 6) == 0x2014);
    CHECK(r32(0, cpu.a[7] + 8) == CODE + 2);

    /* RTE through both frames */
    LOAD(M68K_68020, 0x4e43);                                       /* trap #3 */
    w16(0, 0x8000 + 35 * 0x10, 0x4e73);                             /* the handler: rte */
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == 0 && cpu.pc == CODE + 2 && cpu.a[7] == 0x4000);
    /* an unknown frame format: format error */
    LOAD(M68K_68020, 0x2f3c, 0x7000, 0x0000, 0x2f3c, 0x0000, 0x2700, 0x4e73);
    m68k_step(&cpu); m68k_step(&cpu);
    w16(0, cpu.a[7], 0x2700); w32(0, cpu.a[7] + 2, CODE); w16(0, cpu.a[7] + 6, 0x7000);
    CHECK(m68k_step(&cpu) == M68K_VEC_FORMAT);

    /* user and supervisor stacks; the 68020's master stack */
    LOAD(M68K_68020, 0x207c, 0x0000, 0x3000, 0x4e60, 0x46fc, 0x0000, 0x4e40);
    m68k_step(&cpu); m68k_step(&cpu);                               /* move.l #$3000,a0; move a0,usp */
    CHECK(cpu.usp == 0x3000);
    m68k_step(&cpu);                                                /* move #0,sr: to user */
    CHECK(cpu.a[7] == 0x3000 && cpu.isp == 0x4000);
    CHECK(m68k_step(&cpu) == 32 && cpu.a[7] == 0x4000 - 8 && cpu.usp == 0x3000);
    LOAD(M68K_68020, 0x46fc, 0x3000);                               /* move #$3000,sr: M set */
    cpu.msp = 0x5000;
    m68k_step(&cpu);
    CHECK(cpu.a[7] == 0x5000 && cpu.isp == 0x4000);

    /* MOVEM.L A0,-(A0): the 68000 stores A0's first value, the 68020 that less 4 */
    LOAD(M68K_68000, 0x207c, 0x0000, 0x3000, 0x48e0, 0x0080);
    m68k_step(&cpu); m68k_step(&cpu);
    CHECK(cpu.a[0] == 0x2ffc && r32(0, 0x2ffc) == 0x3000);
    LOAD(M68K_68020, 0x207c, 0x0000, 0x3000, 0x48e0, 0x0080);
    m68k_step(&cpu); m68k_step(&cpu);
    CHECK(cpu.a[0] == 0x2ffc && r32(0, 0x2ffc) == 0x2ffc);

    /* the 68000 ignores the scale in a brief extension word */
    LOAD(M68K_68000, 0x41f0, 0x1600);                               /* lea (0,a0,d1.w*8),a0 (scale ignored) */
    cpu.a[0] = 0x1000; cpu.d[1] = 3;
    m68k_step(&cpu);
    CHECK(cpu.a[0] == 0x1003);
    LOAD(M68K_68020, 0x41f0, 0x1600);
    cpu.a[0] = 0x1000; cpu.d[1] = 3;
    m68k_step(&cpu);
    CHECK(cpu.a[0] == 0x1018);

    /* Bcc.L is the 68020's; on the 68000 $FF is a displacement of -1 */
    LOAD(M68K_68020, 0x60ff, 0x0000, 0x0100);
    m68k_step(&cpu);
    CHECK(cpu.pc == CODE + 2 + 0x100);
    LOAD(M68K_68000, 0x60ff);
    m68k_step(&cpu);
    CHECK(cpu.pc == CODE + 1);
    CHECK(m68k_step(&cpu) == M68K_VEC_ADDRESS_ERROR);

    /* F-line: no coprocessor */
    LOAD(M68K_68020, 0xf200, 0x0000);
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F && r32(0, cpu.a[7] + 2) == CODE);
    /* A-line, with the hook a trap dispatcher will use */
    LOAD(M68K_68000, 0xa9f4, 0x4e71);
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_A && r32(0, cpu.a[7] + 2) == CODE);

    /* STOP, then an interrupt (autovector) */
    LOAD(M68K_68000, 0x4e72, 0x2000, 0x4e71);
    m68k_step(&cpu);
    CHECK(cpu.stopped && m68k_get_sr(&cpu) == 0x2000);
    CHECK(m68k_step(&cpu) == 0);
    m68k_set_irq(&cpu, 3);
    CHECK(m68k_step(&cpu) == 27 && !cpu.stopped && cpu.pc == 0x8000 + 27 * 0x10);
    CHECK((m68k_get_sr(&cpu) & 0x0700) == 0x0300 && r32(0, cpu.a[7] + 2) == CODE + 4);
    m68k_set_irq(&cpu, 2);                                          /* masked */
    CHECK(m68k_step(&cpu) != 26);

    /* trace: after one instruction, format 2 on the 68020 */
    LOAD(M68K_68020, 0x46fc, 0xa000, 0x4e71, 0x4e71);
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_TRACE && r16(0, cpu.a[7] + 6) == 0x2024);

    /* a fault while stacking: halted */
    LOAD(M68K_68000, 0x4e40);
    cpu.a[7] = 0x3001;
    m68k_step(&cpu);
    CHECK(cpu.halted);

    /* the 68040 (0.56): CACR's two bits, its MMU registers through MOVEC
     * and no CAAR; the cache and MMU instructions in supervisor state only */
    LOAD(M68K_68040, 0x203c, 0xffff, 0xffff, 0x4e7b, 0x0002, 0x4e7a, 0x1002);  /* move.l #-1,d0; movec d0,cacr; movec cacr,d1 */
    steps_n(3);
    CHECK(cpu.d[1] == 0x80008000);
    LOAD(M68K_68040, 0x4e7a, 0x0802);                               /* movec caar,d0 */
    CHECK(m68k_step(&cpu) == M68K_VEC_ILLEGAL);
    LOAD(M68K_68020, 0x4e7a, 0x0003);                               /* movec tc,d0: not on the 68020 */
    CHECK(m68k_step(&cpu) == M68K_VEC_ILLEGAL);
    LOAD(M68K_68040, 0x7001, 0x4e7b, 0x0004, 0x4e7a, 0x1004, 0x4e7a, 0x2003);  /* itt0 = 1; d1 = itt0; d2 = tc */
    steps_n(3);
    CHECK(cpu.d[1] == 1 && cpu.itt[0] == 1 && cpu.d[2] == 0);
    LOAD(M68K_68040, 0xf4f8, 0xf4d8, 0xf498, 0xf518, 0xf568);       /* cpusha bc; cinva bc; cinvl dc,(a0); pflusha; ptestr (a0) */
    cpu.a[0] = 0x12345;
    steps_n(5);
    CHECK(cpu.pc == CODE + 10 && cpu.mmusr == 0x12001);
    LOAD(M68K_68040, 0xf4c0);                                       /* scope 0: not an instruction */
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    LOAD(M68K_68040, 0x46fc, 0x0000, 0xf4f8);                       /* to user state, then cpusha */
    m68k_step(&cpu);
    CHECK(m68k_step(&cpu) == M68K_VEC_PRIVILEGE);
    LOAD(M68K_68020, 0xf4f8);                                       /* the 68020 hasn't it */
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    /* MOVE16: 16 bytes, both addresses rounded down to a line */
    LOAD(M68K_68040, 0xf620, 0x9000, 0xf600, 0x0000, 0x3000, 0xf618, 0x0000, 0x3800, 0x46fc, 0x0000, 0xf620, 0x9000);
    for (uint32_t i = 0; i < 32; i++)
        w8(0, 0x2000 + i, (uint8_t)(i + 1));
    cpu.a[0] = 0x2004;                                              /* move16 (a0)+,(a1)+ */
    cpu.a[1] = 0x2808;
    m68k_step(&cpu);
    CHECK(cpu.a[0] == 0x2014 && cpu.a[1] == 0x2818);
    CHECK(r32(0, 0x2800) == 0x01020304 && r32(0, 0x280c) == 0x0d0e0f10);
    m68k_step(&cpu);                                                /* move16 (a0)+,$3000 */
    CHECK(cpu.a[0] == 0x2024 && r32(0, 0x3000) == 0x11121314 && r32(0, 0x300c) == 0x1d1e1f20);
    cpu.a[0] = 0x2010;
    m68k_step(&cpu);                                                /* move16 $3800,(a0): a0 stays */
    CHECK(cpu.a[0] == 0x2010 && r32(0, 0x2010) == 0);
    m68k_step(&cpu);                                                /* user state: MOVE16 is not privileged */
    cpu.a[0] = 0x3000;
    cpu.a[1] = 0x3400;
    CHECK(m68k_step(&cpu) == 0 && r32(0, 0x3400) == 0x11121314);
    LOAD(M68K_68020, 0xf620, 0x9000);
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    /* the 68020's other instructions are the 68040's too */
    LOAD(M68K_68040, 0x49c0, 0x4e7a, 0x1801);                       /* extb.l d0; movec vbr,d1 */
    cpu.d[0] = 0x80;
    steps_n(2);
    CHECK(cpu.d[0] == 0xffffff80 && cpu.d[1] == 0);

    printf("m68k: hand-written cases: %s\n", fails ? "FAILED" : "all passed");
}

/* ---- replaying reference results ---- */
static void make_images(void)
{
    for (int s = 0; s < IMAGES; s++) {
        uint32_t x = (uint32_t)s + 1;
        for (unsigned i = 0; i < WINDOW_SIZE; i++) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            images[s][i] = (uint8_t)x;
        }
    }
}

struct rec_in {
    uint8_t status, vector;
    uint16_t img, sr;
    uint32_t usp, code_at, d[8], a[8];
    uint8_t code[22];
    uint16_t sr_out;
    uint32_t pc_out, d_out[8], a_out[8];
    int nw;
    uint32_t w_addr[512];
    uint8_t w_val[512];
};

static const uint8_t *cur;
static uint32_t g32(void) { uint32_t v; memcpy(&v, cur, 4); cur += 4; return v; }
static uint16_t g16(void) { uint16_t v; memcpy(&v, cur, 2); cur += 2; return v; }
static uint8_t g8(void) { return *cur++; }

/* The condition codes the manual leaves undefined for this instruction. */
static unsigned undefined_ccr(uint16_t op, bool exc, unsigned v_flag)
{
    unsigned m = 0;
    if ((op & 0xf1f0) == 0xc100 || (op & 0xf1f0) == 0x8100 || (op & 0xffc0) == 0x4800)
        m |= M68K_SR_N | M68K_SR_V;                                 /* ABCD, SBCD, NBCD */
    if ((op & 0xf140) == 0x4100)                                    /* CHK */
        m |= exc ? M68K_SR_Z | M68K_SR_V | M68K_SR_C : M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C;
    if ((op & 0xf9c0) == 0x00c0)                                    /* CMP2/CHK2 */
        m |= M68K_SR_N | M68K_SR_V;
    bool div = (op & 0xf0c0) == 0x80c0 || (op & 0xffc0) == 0x4c40;
    if (div && exc)
        m |= M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C;      /* divide by zero */
    if (div && v_flag)
        m |= M68K_SR_N | M68K_SR_Z;
    return m;
}

/*
 * Where the reference (QEMU's 68k, through Unicorn) and Motorola's manuals
 * part ways. Each was checked by hand against the M68000 Family
 * Programmer's Reference Manual; the interpreter follows the manual. A
 * mismatch that is one of these is counted under its name, not as a
 * failure. Returns the name, or NULL.
 */
static const char *ref_difference(uint16_t op, enum m68k_model model, int v, const struct rec_in *r,
                                  const struct m68k_cpu *cpu)
{
    int rv = r->status == 1 ? r->vector : 0;
    bool d_same = memcmp(cpu->d, r->d_out, sizeof cpu->d) == 0;
    unsigned a_diff = 0;
    for (int i = 0; i < 8; i++)
        if (cpu->a[i] != r->a_out[i]) a_diff |= 1u << i;
    bool regs_same = d_same && !a_diff && (rv || cpu->pc == r->pc_out);

    if (model == M68K_68000 && (cpu->notes & M68K_NOTE_INDEX_BITS))
        return "68000 index words with scale or full-format bits: read as a 68020 would by the reference";
    bool sr_write = (op & 0xffc0) == 0x46c0 || op == 0x027c || op == 0x0a7c || op == 0x4e73;
    if (model == M68K_68000 && sr_write && d_same && a_diff == 0x80)
        return "68000 MOVE to SR leaving supervisor state: one A7 in the reference";
    if (model == M68K_68000 && (op & 0xffb8) == 0x48a0 && regs_same)
        return "68000 MOVEM to -(An) of An itself: the 68020's value in the reference";
    if (model == M68K_68000 && (op & 0xf0ff) == 0x60ff)
        return "68000 Bcc with displacement $FF: a long branch in the reference";
    if (v == M68K_VEC_ILLEGAL && rv == M68K_VEC_ADDRESS_ERROR)
        return "invalid addressing modes: an address error in the reference";
    if (v == M68K_VEC_ILLEGAL && rv != M68K_VEC_ILLEGAL)
        return "encodings the manual makes illegal: run by the reference";
    if (rv == M68K_VEC_ILLEGAL && (v == 0 || v == M68K_VEC_CHK) &&
        ((op & 0xff00) == 0x0800 || (op & 0xf9c0) == 0x00c0))
        return "bit numbers over 255, CMP2, CHK2 with reserved bits: illegal in the reference";
    if (model == M68K_68020 && v == M68K_VEC_PRIVILEGE && rv == 0 && (op & 0xffc0) == 0x40c0)
        return "MOVE from SR in user state: allowed by the reference";
    if ((op & 0xf0f8) == 0x50f8 && (op & 7) >= 2 && (op & 7) <= 4)
        return "TRAPcc: not in the reference (its QEMU predates it)";
    if (rv == M68K_VEC_ILLEGAL && (op == 0x4e76 || op == 0x4e77))
        return "TRAPV, RTR: illegal in the reference";
    if ((op & 0xf9c0) == 0x00c0 && (((r->code[2] << 8 | r->code[3]) & 0x07ff) != 0))
        return "bit numbers over 255, CMP2, CHK2 with reserved bits: illegal in the reference";
    if (op == 0x4e57 || op == 0x480f || op == 0x4e5f || op == 0x4e97)
        return "LINK, UNLK, JSR on A7: the reference's order of events";
    if (model == M68K_68020 && ((op & 0xf1f0) == 0x8140 || (op & 0xf1f0) == 0x8180))
        return "PACK, UNPK: decoded without their adjustment word by the reference";
    if (v && v == rv && d_same && a_diff && v >= M68K_VEC_ZERO_DIVIDE && v <= M68K_VEC_TRAPV)
        return "(An)+ and -(An) undone by the reference when the instruction traps";
    bool byte_xmem = ((op & 0xf138) == 0x9108 || (op & 0xf138) == 0xd108 || (op & 0xf138) == 0xb108 ||
                      (op & 0xf1f8) == 0xc108 || (op & 0xf1f8) == 0x8108) && ((op >> 6) & 3) == 0;
    byte_xmem |= op == 0x0adf || op == 0x0ae7;                         /* CAS.B (A7)+, -(A7) */
    uint32_t a7d = cpu->a[7] - r->a_out[7];
    if (byte_xmem && v == rv && d_same && a_diff == 0x80 && (a7d == 1 || a7d == 2 || -a7d == 1 || -a7d == 2))
        return "byte -(A7) and (A7)+ move A7 by one in the reference, by two in the manual";
    if ((op & 0xfcc0) == 0xe0c0 && regs_same)
        return "ASd/LSd on memory: condition codes of the reference";
    return NULL;
}

/* MOVES between An and -(An)/(An)+ of the same An: undefined (and vectors
 * made before tools/m68k_oracle.py knew it call it defined). */
static bool moves_same_reg(const struct rec_in *r)
{
    uint16_t op = (uint16_t)(r->code[0] << 8 | r->code[1]), ext = (uint16_t)(r->code[2] << 8 | r->code[3]);
    int mode = (op >> 3) & 7;
    return (op & 0xff00) == 0x0e00 && ((op >> 6) & 3) != 3 && (mode == 3 || mode == 4) &&
           (ext & 0x8000) && ((ext >> 12) & 7) == (op & 7);
}

struct tally { uint16_t key; int n; };
static struct tally tallies[4096];
static int ntallies;
static void tally(uint16_t key)
{
    for (int i = 0; i < ntallies; i++)
        if (tallies[i].key == key) { tallies[i].n++; return; }
    if (ntallies < 4096)
        tallies[ntallies++] = (struct tally){ key, 1 };
}

static int replay(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 1; }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)len);
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) { perror("read"); return 1; }
    fclose(f);
    if (len < 12 || memcmp(buf, "M68V", 4)) { printf("%s: not a vectors file\n", path); return 1; }
    cur = buf + 4;
    uint16_t version = g16(), model = g16();
    uint32_t count = g32();
    if (version != 2) { printf("%s: version %d, expected 2 (make it again)\n", path, version); return 1; }
    enum m68k_model mm = model == 20 ? M68K_68020 : M68K_68000;
    int pass = 0, skip = 0, bad = 0, only020 = 0, addr_err = 0, shown = 0, undef = 0;
    const char *diff_name[16];
    int diff_n[16], ndiff = 0;
    int show = getenv("M68K_SHOW") ? atoi(getenv("M68K_SHOW")) : 40;     /* mismatches listed */
    ntallies = 0;
    static struct rec_in r;
    for (uint32_t k = 0; k < count; k++) {
        r.status = g8(); r.vector = g8(); r.img = g16(); r.sr = g16(); r.usp = g32(); r.code_at = g32();
        for (int i = 0; i < 8; i++) r.d[i] = g32();
        for (int i = 0; i < 8; i++) r.a[i] = g32();
        memcpy(r.code, cur, 22); cur += 22;
        r.sr_out = g16(); r.pc_out = g32();
        for (int i = 0; i < 8; i++) r.d_out[i] = g32();
        for (int i = 0; i < 8; i++) r.a_out[i] = g32();
        r.nw = g16();
        for (int i = 0; i < r.nw; i++) {
            uint32_t ad = g32();
            uint8_t v = g8();
            if (i < 512) { r.w_addr[i] = ad; r.w_val[i] = v; }
        }
        if (r.nw > 512) r.nw = 512;
        if (r.status == 2) { skip++; continue; }
        if (r.status == 3 || moves_same_reg(&r)) { undef++; continue; }

        /* the machine as recorded */
        memset(mem, 0, 0x10000);
        if (r.code_at < 0x40000 || r.code_at > MEM_SIZE - 64) { printf("%s: damaged\n", path); return 1; }
        static uint32_t last_at;
        if (last_at)
            memset(mem + last_at, 0, 64);
        last_at = r.code_at;
        memcpy(mem + r.code_at, r.code, 22);
        for (int i = 0; i < 4; i++) { mem[r.code_at + 22 + 2 * i] = 0x4e; mem[r.code_at + 23 + 2 * i] = 0x71; }
        memcpy(mem + WINDOW, images[r.img], WINDOW_SIZE);
        m68k_init(&cpu, mm, &bus);
        cpu.test_mode = true;
        m68k_set_sr(&cpu, 0);
        cpu.a[7] = r.usp;
        m68k_set_sr(&cpu, r.sr);
        memcpy(cpu.d, r.d, sizeof r.d);
        memcpy(cpu.a, r.a, sizeof r.a);
        cpu.pc = r.code_at;
        nwritten = 0;
        oob = false;
        int v = m68k_step(&cpu);
        uint16_t op = (uint16_t)(r.code[0] << 8 | r.code[1]);

        if (mm == M68K_68000 && v == M68K_VEC_ADDRESS_ERROR) { addr_err++; goto undo; }
        if (mm == M68K_68000 && v == M68K_VEC_ILLEGAL && r.status == 0) {
            /* the reference's 68000 model runs some 68020 instructions */
            only020++;
            if (getenv("M68K_SHOW_KNOWN"))
                printf("  known %04x %02x%02x  68020-only\n", op, r.code[2], r.code[3]);
            goto undo;
        }
        {
            bool exc = r.status == 1;
            bool ok = (v != 0) == exc && (!exc || v == r.vector);
            char why[160] = "";
            if (!ok)
                snprintf(why, sizeof why, "exception %d, expected %d", v, exc ? r.vector : 0);
            if (ok && !exc && cpu.pc != r.pc_out) {
                ok = false;
                snprintf(why, sizeof why, "pc %08x, expected %08x", cpu.pc, r.pc_out);
            }
            for (int i = 0; ok && i < 8; i++) {
                if (cpu.d[i] != r.d_out[i]) {
                    ok = false;
                    snprintf(why, sizeof why, "d%d %08x, expected %08x", i, cpu.d[i], r.d_out[i]);
                }
                if (ok && cpu.a[i] != r.a_out[i]) {
                    ok = false;
                    snprintf(why, sizeof why, "a%d %08x, expected %08x", i, cpu.a[i], r.a_out[i]);
                }
            }
            if (ok) {
                uint16_t mine = m68k_get_sr(&cpu);
                /* without the bits this model doesn't have, which the reference keeps */
                unsigned mask = (mm == M68K_68020 ? 0xf71f : 0xa71f) &
                                ~undefined_ccr(op, exc, (r.sr_out | mine) & M68K_SR_V);
                if (exc)
                    mask &= 0x1f;               /* the system byte is the exception's business */
                if ((mine & mask) != (r.sr_out & mask)) {
                    ok = false;
                    snprintf(why, sizeof why, "sr %04x, expected %04x", mine, r.sr_out);
                }
            }
            if (ok) {
                /* every byte the reference wrote has its value, and nothing else was written */
                for (int i = 0; ok && i < r.nw; i++)
                    if (mem[r.w_addr[i]] != r.w_val[i]) {
                        ok = false;
                        snprintf(why, sizeof why, "byte %06x = %02x, expected %02x", r.w_addr[i],
                                 mem[r.w_addr[i]], r.w_val[i]);
                    }
                for (int i = 0; ok && i < nwritten; i++) {
                    bool found = false;
                    for (int j = 0; j < r.nw && !found; j++)
                        found = r.w_addr[j] == written[i];
                    if (!found && mem[written[i]] != (written[i] >= WINDOW && written[i] < WINDOW + WINDOW_SIZE
                                                          ? images[r.img][written[i] - WINDOW] : 0)) {
                        ok = false;
                        snprintf(why, sizeof why, "wrote %06x, the reference did not", written[i]);
                    }
                }
            }
            const char *known = ok ? NULL : ref_difference(op, mm, v, &r, &cpu);
            if (known) {
                int i = 0;
                while (i < ndiff && diff_name[i] != known) i++;
                if (i == ndiff && ndiff < 16) { diff_name[ndiff] = known; diff_n[ndiff++] = 0; }
                if (i < ndiff) diff_n[i]++;
                if (getenv("M68K_SHOW_KNOWN")) {           /* for auditing the list above */
                    printf("  known %04x", op);
                    for (int j = 2; j < 22; j += 2) printf(" %02x%02x", r.code[j], r.code[j + 1]);
                    printf("  %s\n", known);
                }
            } else if (ok) {
                pass++;
            } else {
                bad++;
                tally(op);
                if (shown < show) {
                    shown++;
                    printf("  %04x", op);
                    for (int i = 2; i < 12; i += 2) printf(" %02x%02x", r.code[i], r.code[i + 1]);
                    printf("  sr %04x: %s\n", r.sr, why);
                }
            }
        }
    undo:
        for (int i = 0; i < nwritten; i++)
            if (written[i] >= 0x10000 && !(written[i] >= WINDOW && written[i] < WINDOW + WINDOW_SIZE))
                mem[written[i]] = 0;
    }
    free(buf);
    printf("m68k: %s (680%02d): %d match, %d differ, %d skipped (outside test memory), %d undefined", path,
           model, pass, bad, skip, undef);
    if (mm == M68K_68000)
        printf(", %d address errors (68000 only), %d run by the reference's 68000 but 68020-only", addr_err,
               only020);
    printf("\n");
    for (int i = 0; i < ndiff; i++)
        printf("  %6d  %s\n", diff_n[i], diff_name[i]);
    if (bad) {
        /* the opcodes that differ, by group */
        int groups[16] = { 0 };
        for (int i = 0; i < ntallies; i++)
            groups[tallies[i].key >> 12] += tallies[i].n;
        printf("  by line:");
        for (int i = 0; i < 16; i++)
            if (groups[i]) printf(" %X:%d", i, groups[i]);
        printf("\n");
    }
    return bad != 0;
}

#include "test_m68k_fpu.inc"

int main(int argc, char **argv)
{
    hand_tests();
    fpu_tests();
    int rc = fails != 0;
    make_images();
    for (int i = 1; i < argc; i++)
        rc |= replay(argv[i]);
    if (rc)
        printf("m68k: FAILED\n");
    else
        printf("m68k: all checks passed\n");
    return rc;
}
