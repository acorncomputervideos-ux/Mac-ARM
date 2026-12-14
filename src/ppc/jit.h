#pragma once
/*
 * A PowerPC to AArch64 translator for the interpreter in src/ppc/ppc.c
 * (milestone 10; original code, docs/PPC.md).
 *
 * It translates a block of PowerPC instructions at a time, up to a branch,
 * into AArch64 code, and runs that in place of the interpreter. It
 * translates the instructions programs spend their time in: integer
 * arithmetic and logic, rotates and shifts, compares and the condition
 * register, loads and stores (byte, halfword, word, multiple, and
 * floating-point doubles), LR, CTR and XER, and branches. Anything else
 * (floating-point arithmetic, traps, sc, lwarx/stwcx., string
 * instructions ...) ends the block, and the interpreter runs that one
 * instruction. A load or store outside memory also goes back to the
 * interpreter, which then raises the exception exactly as it would have.
 * So the processor's state after every block is the interpreter's.
 *
 * Plain C apart from the cache maintenance; the code it makes is AArch64,
 * so it only runs on AArch64 (the kernel, and the host test under
 * qemu-aarch64).
 */
#include <stddef.h>
#include <stdint.h>

#include "ppc/ppc.h"

#define PPC_JIT_ENTRIES 16384           /* the block table, a power of two */

struct ppc_jit {
    uint32_t *code;                     /* executable memory */
    uint32_t code_words, used;
    uint32_t icbi_seen;
    struct { uint32_t pc, off; } table[PPC_JIT_ENTRIES];   /* off: code index + 1, 0 if empty */
    /* statistics */
    uint64_t blocks, flushes, fallbacks, links;
};

/* Set up `jit` with `code_bytes` of executable memory at `code`, and make
 * cpu use it. cpu->mem and cpu->mem_size must be set. */
void ppc_jit_init(struct ppc_jit *jit, struct ppc_cpu *cpu, void *code, size_t code_bytes);
/* Forget every translation (new code was loaded). */
void ppc_jit_flush(struct ppc_jit *jit);
/* ppc_run's replacement (cpu->fast_run). */
uint64_t ppc_jit_run(struct ppc_cpu *cpu, uint64_t n);
