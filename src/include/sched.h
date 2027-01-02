#pragma once
#include "percpu.h"
#include "spinlock.h"

#define MAX_THREADS   32
#define THREAD_STACK  (16 * 1024)
#define HZ            500            /* timer tick rate per core */
#define TIME_SLICE    10             /* ticks before preemption  */

enum thread_state { T_UNUSED, T_RUNNABLE, T_RUNNING, T_SLEEPING, T_ZOMBIE };

struct thread {
    enum thread_state state;
    char name[16];
    int id;
    int affinity;                  /* -1: any core, else core number   */
    bool doomed;                   /* to end at its next pause: see thread_doom */
    bool urgent;                   /* goes before the others (the USB thread: the pointer) */
    int cpu;                       /* core it last ran on              */
    struct context ctx;
    void *stack;
    const void *chan;              /* wait channel while T_SLEEPING    */
    uint64_t wake_at_us;           /* timeout while sleeping (0: none) */
    uint64_t run_ticks;            /* ticks spent running              */
    void *held[4];                 /* mutexes it has (mutex.c)         */
};

void sched_init(void);
void scheduler(void) __attribute__((noreturn));   /* per-core loop */
void sched_tick(void);                            /* from timer IRQ */

struct thread *thread_create(const char *name, void (*fn)(void *), void *arg, int affinity);
struct thread *thread_create_sized(const char *name, void (*fn)(void *), void *arg, int affinity, size_t stack);
/* End another thread the next time the clock interrupts it: only for one that
 * runs a program's code and holds nothing of the kernel's (nfhelp.c). */
void thread_doom(struct thread *t);
bool thread_gone(const struct thread *t);
void thread_urgent(struct thread *t);
struct thread *thread_current(void);
void thread_yield(void);
void thread_exit(void) __attribute__((noreturn));
void thread_sleep_ms(uint64_t ms);

/* Sleep on `chan`, atomically releasing `lk` (re-acquired on return).
 * wake_at_us = 0 means no timeout. */
void sleep_on(const void *chan, spinlock_t *lk, uint64_t wake_at_us);
void wakeup(const void *chan);

/* Snapshot of the thread table for the CPU Monitor. */
int thread_snapshot(struct thread *out, int max);
