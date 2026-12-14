#pragma once
/*
 * A 32-bit PowerPC user-mode integer interpreter (original code;
 * docs/PPC.md).
 *
 * Written from the published architecture books: "PowerPC Microprocessor
 * Family: The Programming Environments for 32-Bit Microprocessors" (IBM and
 * Motorola) and the PowerPC 750 user's manual. It runs what an application
 * runs in user state on a 750 (G3): the integer instructions, branches,
 * condition register, loads and stores (byte-reversed, multiple, string,
 * lwarx/stwcx.), the user SPRs (XER, LR, CTR) and the time base. There is
 * no supervisor state, MMU or exception vector table: an exception stops
 * the instruction and is reported to the caller (ppc_step's return value,
 * cpu->ex), which plays the part of the operating system.
 *
 * Floating point (src/ppc/fpu.inc) is IEEE arithmetic done in integers,
 * with the FPSCR; floating-point exceptions never trap (MSR[FE0,FE1] are
 * zero, as Mac OS runs programs). There is no AltiVec, and no fsqrt:
 * their instructions are illegal, as on a 750.
 *
 * Plain C with no kernel dependencies, so the host tests run this very
 * file. Memory is reached through the callbacks in struct ppc_bus, which
 * deal in big-endian values and must accept any alignment (the 750 does
 * misaligned loads and stores itself, apart from lwarx and stwcx.).
 */
#include <stdbool.h>
#include <stdint.h>

#ifdef HOST_TEST
#include <setjmp.h>
typedef jmp_buf ppc_jmp;
#define ppc_setjmp(b) setjmp(b)
#define ppc_longjmp(b) longjmp(b, 1)
#else
/* the 68k interpreter's (src/arch/aarch64/m68k_jmp.S): x19-x30 and sp */
typedef uint64_t ppc_jmp[13];
int m68k_setjmp(uint64_t *b) __attribute__((returns_twice));
void m68k_longjmp(uint64_t *b) __attribute__((noreturn));
#define ppc_setjmp(b) m68k_setjmp(b)
#define ppc_longjmp(b) m68k_longjmp(b)
#endif

/* Exceptions, by their vector offset. */
enum {
    PPC_EXC_NONE = 0,
    PPC_EXC_DSI = 0x300,            /* a load or store the bus refused (ex.dar) */
    PPC_EXC_ISI = 0x400,            /* an instruction fetch the bus refused */
    PPC_EXC_ALIGNMENT = 0x600,      /* lwarx or stwcx. not on a word (ex.dar) */
    PPC_EXC_PROGRAM = 0x700,        /* ex.srr1 says why: PPC_PROGRAM_* */
    PPC_EXC_SYSCALL = 0xC00,        /* sc; ex.srr0 is the next instruction */
};

/* SRR1 bits of a program exception */
enum {
    PPC_PROGRAM_FP = 0x00100000,
    PPC_PROGRAM_ILLEGAL = 0x00080000,
    PPC_PROGRAM_PRIVILEGED = 0x00040000,
    PPC_PROGRAM_TRAP = 0x00020000,
};

enum {
    PPC_XER_SO = 0x80000000, PPC_XER_OV = 0x40000000, PPC_XER_CA = 0x20000000,
    PPC_XER_COUNT = 0x0000007F,     /* the byte count of lswx and stswx */
};

/* The bits of a CR field */
enum { PPC_CR_LT = 8, PPC_CR_GT = 4, PPC_CR_EQ = 2, PPC_CR_SO = 1 };

struct ppc_cpu;

struct ppc_bus {
    void *ctx;
    uint8_t (*read8)(void *ctx, uint32_t addr);
    uint16_t (*read16)(void *ctx, uint32_t addr);
    uint32_t (*read32)(void *ctx, uint32_t addr);    /* instruction fetches too */
    void (*write8)(void *ctx, uint32_t addr, uint8_t v);
    void (*write16)(void *ctx, uint32_t addr, uint16_t v);
    void (*write32)(void *ctx, uint32_t addr, uint32_t v);
};

struct ppc_cpu {
    /* the user programming model */
    uint32_t gpr[32];
    uint32_t cr;                /* CR0 in the top four bits */
    uint32_t xer;
    uint32_t lr, ctr;
    uint32_t pc;
    uint64_t fpr[32];           /* IEEE doubles, as bits */
    uint32_t fpscr;

    struct ppc_bus bus;

    /* The time base (mftb). NULL: it counts instructions. */
    uint64_t (*timebase)(struct ppc_cpu *cpu);

    /* the lwarx reservation */
    bool reserved;
    uint32_t reserve_addr;

    /* the instruction being run */
    uint32_t insn_pc, ir;
    bool fetching;

    /* The exception the last instruction raised. Nothing of the
     * instruction is done (bar the registers lmw or lswi had loaded
     * before a fault); pc is srr0. */
    struct { int vector; uint32_t srr0, srr1, dar; } ex;

    uint64_t instructions;      /* executed, a statistic */
    ppc_jmp abort;              /* bus errors end the instruction */

    /* For the translator (src/ppc/jit.c): memory the bus reaches directly,
     * guest address a at mem[a] for a < mem_size, and the JIT itself.
     * With fast_run set, ppc_run hands over to it. icbi counts the icbi
     * instructions run, so that the JIT forgets code that changed. */
    uint8_t *mem;
    uint32_t mem_size;
    uint32_t icbi;
    struct ppc_jit *jit;
    uint64_t (*fast_run)(struct ppc_cpu *cpu, uint64_t n);
    uint64_t jit_limit;         /* translated code goes from block to block until this count */
    uintptr_t jit_link;         /* the exit the last block left by, to be linked to the next */
};

void ppc_init(struct ppc_cpu *cpu, const struct ppc_bus *bus);
/* Run one instruction. Returns the exception it raised (PPC_EXC_*), or 0. */
int ppc_step(struct ppc_cpu *cpu);
/* Run until `n` instructions have gone or one raises an exception
 * (cpu->ex.vector). Returns how many completed. */
uint64_t ppc_run(struct ppc_cpu *cpu, uint64_t n);

/* For the translator: one valid floating-point instruction that does not
 * touch memory, and lfs's and stfs's conversions. */
void ppc_fp_exec(struct ppc_cpu *cpu, uint32_t insn);
uint64_t ppc_single_to_double(uint32_t f);
uint32_t ppc_double_to_single(uint64_t d);

/* From a bus callback: the access failed (a DSI, or an ISI for a fetch).
 * Does not return. */
void ppc_bus_error(struct ppc_cpu *cpu, uint32_t addr, bool write) __attribute__((noreturn));
