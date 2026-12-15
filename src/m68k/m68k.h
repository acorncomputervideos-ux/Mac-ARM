#pragma once
/*
 * A 68000 / 68020 integer interpreter (original code; docs/M68K.md).
 *
 * Written from Motorola's published documentation: the M68000 Family
 * Programmer's Reference Manual and the MC68020 User's Manual. It runs
 * the integer instruction sets of the 68000 and the 68020 (all addressing
 * modes, supervisor state, exceptions and their stack frames). There is
 * MMU. A 68020 can have a 68881/68882 floating-point coprocessor
 * (has_fpu, src/m68k/fpu.inc, docs/M68K.md); without one, F-line
 * instructions take the F-line exception.
 *
 * Plain C with no kernel dependencies, so the host tests run this very
 * file. Memory is reached through the callbacks in struct m68k_bus; the
 * CPU is big-endian, the callbacks deal in values.
 */
#include <stdbool.h>
#include <stdint.h>

#include "sane/xf.h"

#ifdef HOST_TEST
#include <setjmp.h>
typedef jmp_buf m68k_jmp;
#define m68k_setjmp(b) setjmp(b)
#define m68k_longjmp(b) longjmp(b, 1)
#else
typedef uint64_t m68k_jmp[13];             /* x19-x30, sp */
int m68k_setjmp(m68k_jmp b) __attribute__((returns_twice));
void m68k_longjmp(m68k_jmp b) __attribute__((noreturn));
#endif

/* in order: a later model has what an earlier one has (but the 68040
 * drops CAAR, and its FPU adds instructions; see docs/M68K.md) */
enum m68k_model { M68K_68000, M68K_68020, M68K_68040 };

/* Exception vector numbers. */
enum {
    M68K_VEC_RESET_SSP = 0, M68K_VEC_RESET_PC = 1, M68K_VEC_BUS_ERROR = 2, M68K_VEC_ADDRESS_ERROR = 3,
    M68K_VEC_ILLEGAL = 4, M68K_VEC_ZERO_DIVIDE = 5, M68K_VEC_CHK = 6, M68K_VEC_TRAPV = 7,
    M68K_VEC_PRIVILEGE = 8, M68K_VEC_TRACE = 9, M68K_VEC_LINE_A = 10, M68K_VEC_LINE_F = 11,
    M68K_VEC_FORMAT = 14, M68K_VEC_SPURIOUS = 24, M68K_VEC_AUTOVECTOR = 24, M68K_VEC_TRAP = 32,
};

/* Status register bits. */
enum {
    M68K_SR_C = 0x0001, M68K_SR_V = 0x0002, M68K_SR_Z = 0x0004, M68K_SR_N = 0x0008, M68K_SR_X = 0x0010,
    M68K_SR_I = 0x0700, M68K_SR_M = 0x1000, M68K_SR_S = 0x2000, M68K_SR_T0 = 0x4000, M68K_SR_T1 = 0x8000,
};

/* cpu->notes */
enum {
    M68K_NOTE_INDEX_BITS = 1,   /* a 68000 met an index word with the 68020's scale or full-format
                                 * bits, which it ignores (68020 code, most likely) */
};

struct m68k_cpu;

struct m68k_bus {
    void *ctx;
    uint8_t (*read8)(void *ctx, uint32_t addr);
    uint16_t (*read16)(void *ctx, uint32_t addr);     /* addr even on the 68000 */
    uint32_t (*read32)(void *ctx, uint32_t addr);
    void (*write8)(void *ctx, uint32_t addr, uint8_t v);
    void (*write16)(void *ctx, uint32_t addr, uint16_t v);
    void (*write32)(void *ctx, uint32_t addr, uint32_t v);
};

struct m68k_cpu {
    /* the programmer's model */
    uint32_t d[8];
    uint32_t a[8];              /* a[7]: the active stack pointer */
    uint32_t pc;
    uint16_t sr;                /* system byte; the CCR bits are kept below */
    uint8_t x, n, z, v, c;      /* condition codes, 0 or 1 */
    uint32_t usp, isp, msp;     /* stack pointers not in a[7] (the active one is stale) */
    uint32_t vbr, sfc, dfc, cacr, caar;
    /* the 68040's MMU registers: kept for MOVEC, never used to translate
     * (Ninefold's memory is flat) */
    uint32_t tc, itt[2], dtt[2], mmusr, urp, srp;

    /* the 68881/68882 floating-point coprocessor (68020 only, when has_fpu) */
    bool has_fpu;
    xf fp[8];                   /* FP0-FP7, extended precision values */
    uint32_t fpcr, fpsr, fpiar;

    enum m68k_model model;
    uint32_t addr_mask;         /* 0x00ffffff on the 68000, all 32 bits on the 68020 and 68040 */
    struct m68k_bus bus;

    /* the instruction being run */
    uint32_t insn_pc;
    uint16_t ir;

    bool stopped;               /* STOP: waiting for an interrupt */
    bool halted;                /* double fault */
    int irq_level;              /* 0-7, set with m68k_set_irq */

    /* Called for an exception (any but reset) before it is taken. Return
     * true when the handler dealt with it (the A-line trap dispatcher,
     * src/mac68k): the CPU then goes on at cpu->pc, with no frame pushed.
     * The instruction is at insn_pc, its first word in ir; for a bus or
     * address error, ex.fault_addr is the address. */
    bool (*on_exception)(struct m68k_cpu *cpu, int vector);

    /* Tests: take no exception, only remember it (last_vector) and stop
     * the instruction; the registers are left as they were when it was
     * raised. */
    bool test_mode;
    int last_vector;

    /* the exception an instruction raised, for m68k_step (internal) */
    struct { int vector, kind; uint32_t pc, fault_addr; uint16_t fault_info; } ex;

    /* Things worth knowing about what ran, M68K_NOTE_* bits; the CPU
     * only sets them. */
    uint32_t notes;

    /* For the translator (src/m68k/jit.c): the code generation translated
     * blocks must match to run, the count they run up to, and the exit
     * the last block left by (to be linked to the next) */
    uint32_t jit_epoch;
    uint64_t jit_limit;
    uintptr_t jit_link;

    uint64_t instructions;      /* executed, a statistic */
    m68k_jmp abort;             /* bus and address errors end the instruction */
};

void m68k_init(struct m68k_cpu *cpu, enum m68k_model model, const struct m68k_bus *bus);
/* Power-on reset: supervisor state, interrupts masked, SSP and PC from vectors 0 and 1. */
void m68k_reset(struct m68k_cpu *cpu);
/* Run one instruction (or take one pending interrupt). Returns the
 * exception vector it raised, or 0. */
int m68k_step(struct m68k_cpu *cpu);
/* Run until `n` instructions have gone or the CPU stops or halts. */
uint64_t m68k_run(struct m68k_cpu *cpu, uint64_t n);
void m68k_set_irq(struct m68k_cpu *cpu, int level);

uint16_t m68k_get_sr(const struct m68k_cpu *cpu);
void m68k_set_sr(struct m68k_cpu *cpu, uint16_t sr);     /* switches stacks as the CPU does */
/* The stack pointers whatever the mode: USP, and ISP/MSP (SSP on the 68000). */
uint32_t m68k_get_usp(const struct m68k_cpu *cpu);
uint32_t m68k_get_ssp(const struct m68k_cpu *cpu);

/* From a bus callback: the access failed (a bus error). Does not return. */
void m68k_bus_error(struct m68k_cpu *cpu, uint32_t addr, bool write) __attribute__((noreturn));
