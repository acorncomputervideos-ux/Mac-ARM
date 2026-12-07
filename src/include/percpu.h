#pragma once
#include "types.h"
#include "mmio.h"

#define MAX_CPUS 4

/* Callee-saved register context for kernel thread switches. */
struct context {
    uint64_t x19, x20, x21, x22, x23, x24, x25, x26, x27, x28;
    uint64_t fp, lr, sp;
};

struct thread;

struct cpu {
    int id;
    bool online;
    struct thread *current;     /* NULL while in the scheduler / idle  */
    struct context sched_ctx;   /* scheduler loop context               */
    int noff;                   /* push_off() nesting depth             */
    bool intena;                /* IRQs enabled before first push_off() */
    bool need_resched;
    int slice;                  /* ticks left for the current thread    */
    /* statistics, updated by the timer tick */
    uint64_t ticks, idle_ticks;
    uint64_t prev_ticks, prev_idle;
    uint32_t load_pct;          /* busy % over the last second          */
    uint64_t irqs;
};

extern struct cpu cpus[MAX_CPUS];

static inline int cpu_id(void) { return (int)(READ_SYSREG(mpidr_el1) & 0xff); }

static inline struct cpu *this_cpu(void)
{
    return (struct cpu *)READ_SYSREG(tpidr_el1);
}

static inline void percpu_init(int id)
{
    cpus[id].id = id;
    __asm__ volatile("msr tpidr_el1, %0" :: "r"(&cpus[id]));
}

static inline void irq_on(void)  { __asm__ volatile("msr daifclr, #2" ::: "memory"); }
static inline void irq_off(void) { __asm__ volatile("msr daifset, #2" ::: "memory"); }
static inline bool irq_is_on(void) { return !(READ_SYSREG(daif) & (1 << 7)); }

int cpus_online(void);
