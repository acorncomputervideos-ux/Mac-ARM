#pragma once
/*
 * A 68k to AArch64 translator for the interpreter in src/m68k/m68k.c
 * (original code, docs/M68K.md).
 *
 * Like the PowerPC translator (src/ppc/jit.c), it translates a block of
 * 68020 instructions at a time, up to a branch, into AArch64 code and runs
 * that in place of the interpreter: moves, arithmetic and logic, compares,
 * immediates, quick forms, single bits, shifts and rotates by a constant,
 * MOVEM, LEA, PEA, LINK, UNLK, the 16-bit multiplies and divides, Scc,
 * DBcc and every branch, jump, call and return. Anything else (traps,
 * the A-line Toolbox calls, the FPU, the status register, BCD, bit
 * fields ...) ends the block, and the interpreter runs that one
 * instruction; so does a memory access outside guest memory, which the
 * interpreter then raises exactly as it would have. The processor's state
 * after every block is the interpreter's.
 *
 * 68k programs change code in memory without telling the processor (the
 * Segment Loader rewrites jump table entries; code is loaded into memory
 * that held other code), so each block keeps a copy of the 68k code it
 * was made from, and checks a generation number when it is entered. The
 * generation moves on when memory holding translated code is written (a
 * byte map of guest memory, one byte per 16 bytes, says where translated
 * code is) and after every trap, where the Toolbox may have written
 * anything; a block whose generation is old is compared with its copy,
 * and translated again only if its code has changed.
 *
 * The code it makes is AArch64, so it only runs on AArch64 (the kernel,
 * and the host test under qemu-aarch64).
 */
#include <stddef.h>
#include <stdint.h>

#include "m68k/m68k.h"

#define M68K_JIT_ENTRIES 16384          /* the block table, a power of two */
#define M68K_JIT_LINE    16             /* bytes of guest memory per code-map byte */

struct m68k_jit {
    uint32_t *code;                     /* executable memory */
    uint32_t code_words, used;
    uint8_t *src;                       /* copies of the 68k code of each block */
    uint32_t src_bytes, src_used;
    uint8_t *map;                       /* the code map: nonzero where translated code is */
    uint8_t *mem;                       /* guest memory */
    uint32_t mem_size;
    uint32_t epoch;                     /* the current generation, never 0 */
    uint32_t stops[4];                  /* stop_pc values seen: never translated */
    int nstops;
    struct { uint32_t pc, off, src, len; } table[M68K_JIT_ENTRIES];    /* off: code index + 1, 0 if empty */
    /* statistics */
    uint64_t blocks, flushes, fallbacks, links, checks, changed;
    uint64_t fallback_lines[16];        /* instructions interpreted, by their first four bits */
};

/* Bytes needed for the code map of `mem_size` bytes of guest memory. */
#define M68K_JIT_MAP_BYTES(mem_size) ((mem_size) / M68K_JIT_LINE + 1)

/* Set up `jit`: guest memory, executable memory for the code, the code
 * map (M68K_JIT_MAP_BYTES) and room for the copies of the 68k code. */
void m68k_jit_init(struct m68k_jit *jit, uint8_t *mem, uint32_t mem_size, void *code, size_t code_bytes,
                   uint8_t *map, uint8_t *src, size_t src_bytes);
/* Forget every translation. */
void m68k_jit_flush(struct m68k_jit *jit);
/* Guest memory [addr, addr + n) was written by the interpreter's bus or
 * by native code: if translated code is there, blocks are checked again. */
void m68k_jit_written(struct m68k_jit *jit, uint32_t addr, uint32_t n);
/* Anything may have changed (a trap ran, or another program): every block
 * is checked again before it runs. */
void m68k_jit_changed(struct m68k_jit *jit);
/* Run cpu (a 68020, in no trace mode) for about n instructions, as
 * m68k_run does, translating as it goes; stops early at stop_pc (if not
 * 0), when an instruction raises an exception in test mode, or when the
 * processor halts or stops. Returns the instructions run. */
uint64_t m68k_jit_run(struct m68k_jit *jit, struct m68k_cpu *cpu, uint64_t n, uint32_t stop_pc);
