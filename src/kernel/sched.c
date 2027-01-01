/*
 * Kernel threads and the per-core scheduler (xv6-style design).
 *
 * Each core runs scheduler() on its boot stack. It picks a runnable thread
 * and context_switch()es to it while holding sched_lock; the thread
 * releases the lock. To give up the CPU a thread takes sched_lock and
 * switches back to its core's scheduler context (sched()).
 *
 * Preemption: the timer tick sets need_resched when the time slice runs
 * out, and irq_handle() calls thread_yield() after EOI. The interrupted
 * register frame stays on the thread's own stack.
 *
 * Classic Mac applications are cooperatively scheduled among themselves;
 * that policy lives in the future Process Manager, on top of one of these
 * kernel threads. This layer is for the kernel, drivers and helpers.
 */
#include "sched.h"
#include "heap.h"
#include "irq.h"
#include "kprintf.h"
#include "panic.h"
#include "timer.h"

extern void context_switch(struct context *old, struct context *new);
extern void thread_trampoline(void);

static spinlock_t sched_lock = SPINLOCK_INIT("sched");
static struct thread threads[MAX_THREADS];
static int next_id = 1;
static int rr_next;

void sched_init(void)
{
    for (int i = 0; i < MAX_THREADS; i++)
        threads[i].state = T_UNUSED;
}

struct thread *thread_current(void)
{
    push_off();
    struct thread *t = this_cpu()->current;
    pop_off();
    return t;
}

static void kick_idle_cores(int except)
{
    for (int i = 0; i < MAX_CPUS; i++)
        if (i != except && cpus[i].online && !cpus[i].current)
            ipi_send(i);
}

struct thread *thread_create(const char *name, void (*fn)(void *), void *arg, int affinity)
{
    return thread_create_sized(name, fn, arg, affinity, THREAD_STACK);
}

struct thread *thread_create_sized(const char *name, void (*fn)(void *), void *arg, int affinity, size_t size)
{
    void *stack = kmalloc(size);
    if (!stack)
        return NULL;

    spin_lock(&sched_lock);
    struct thread *t = NULL;
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].state == T_UNUSED) {
            t = &threads[i];
            break;
        }
    if (!t) {
        spin_unlock(&sched_lock);
        kfree(stack);
        return NULL;
    }
    memset(t, 0, sizeof *t);
    int k = 0;
    for (; name[k] && k < (int)sizeof t->name - 1; k++)
        t->name[k] = name[k];
    t->name[k] = 0;
    t->id = next_id++;
    t->affinity = affinity;
    t->cpu = -1;
    t->stack = stack;
    t->ctx.sp = ((uintptr_t)stack + size) & ~15ul;
    t->ctx.lr = (uintptr_t)thread_trampoline;
    t->ctx.x19 = (uintptr_t)fn;
    t->ctx.x20 = (uintptr_t)arg;
    t->state = T_RUNNABLE;
    int me = this_cpu()->id;
    spin_unlock(&sched_lock);

    kick_idle_cores(me);
    return t;
}

/* First code a new thread runs (via thread_trampoline). */
void thread_entry(void (*fn)(void *), void *arg)
{
    spin_unlock(&sched_lock);     /* held by scheduler() across the switch */
    fn(arg);
    thread_exit();
}

/* Switch to this core's scheduler. Caller holds sched_lock only. */
static void sched(void)
{
    struct cpu *c = this_cpu();
    struct thread *t = c->current;
    if (!spin_holding(&sched_lock) || c->noff != 1)
        panic("sched: bad lock state (noff %d)", c->noff);
    if (t->state == T_RUNNING)
        panic("sched: thread still running");
    bool intena = c->intena;
    context_switch(&t->ctx, &c->sched_ctx);
    this_cpu()->intena = intena;  /* may now be a different core */
}

void thread_yield(void)
{
    spin_lock(&sched_lock);
    struct thread *t = this_cpu()->current;
    t->state = t->doomed ? T_ZOMBIE : T_RUNNABLE;
    sched();
    spin_unlock(&sched_lock);
}

void thread_doom(struct thread *t) { t->doomed = true; }
bool thread_gone(const struct thread *t) { return t->state == T_UNUSED || !t->doomed; }

void thread_exit(void)
{
    spin_lock(&sched_lock);
    this_cpu()->current->state = T_ZOMBIE;
    sched();
    panic("zombie thread resumed");
}

void sleep_on(const void *chan, spinlock_t *lk, uint64_t wake_at_us)
{
    struct thread *t = this_cpu()->current;
    if (lk != &sched_lock) {
        spin_lock(&sched_lock);
        if (lk)
            spin_unlock(lk);
    }
    t->chan = chan;
    t->wake_at_us = wake_at_us;
    t->state = T_SLEEPING;
    sched();
    t->chan = NULL;
    t->wake_at_us = 0;
    if (lk != &sched_lock) {
        spin_unlock(&sched_lock);
        if (lk)
            spin_lock(lk);
    }
}

void wakeup(const void *chan)
{
    bool woke = false;
    spin_lock(&sched_lock);
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].state == T_SLEEPING && threads[i].chan == chan) {
            threads[i].state = T_RUNNABLE;
            woke = true;
        }
    int me = this_cpu()->id;
    spin_unlock(&sched_lock);
    if (woke)
        kick_idle_cores(me);
}

void thread_sleep_ms(uint64_t ms)
{
    static const char sleep_chan;
    spin_lock(&sched_lock);
    sleep_on(&sleep_chan, &sched_lock, timer_us() + ms * 1000);
    spin_unlock(&sched_lock);
}

/* Timer tick on every core (IRQ context). */
void sched_tick(void)
{
    struct cpu *c = this_cpu();
    c->ticks++;
    if (c->current) {
        c->current->run_ticks++;
        if (--c->slice <= 0)
            c->need_resched = true;
    } else {
        c->idle_ticks++;
    }

    /* Once per second: load figures. */
    if (c->ticks - c->prev_ticks >= HZ) {
        uint64_t dt = c->ticks - c->prev_ticks, di = c->idle_ticks - c->prev_idle;
        c->load_pct = (uint32_t)(100 - di * 100 / dt);
        c->prev_ticks = c->ticks;
        c->prev_idle = c->idle_ticks;
    }

    /* Core 0 wakes sleepers whose timeout has expired. */
    if (c->id == 0) {
        uint64_t now = timer_us();
        bool woke = false;
        spin_lock(&sched_lock);
        for (int i = 0; i < MAX_THREADS; i++)
            if (threads[i].state == T_SLEEPING && threads[i].wake_at_us &&
                threads[i].wake_at_us <= now) {
                threads[i].state = T_RUNNABLE;
                woke = true;
            }
        spin_unlock(&sched_lock);
        if (woke) {
            c->need_resched = true;             /* the USB thread, say: it lives on this core */
            kick_idle_cores(0);
        }
    }
}

void thread_urgent(struct thread *t) { t->urgent = true; }

static struct thread *pick(int core)
{
    for (int k = 0; k < MAX_THREADS; k++) {
        struct thread *t = &threads[k];
        if (t->urgent && t->state == T_RUNNABLE && (t->affinity < 0 || t->affinity == core))
            return t;
    }
    for (int k = 0; k < MAX_THREADS; k++) {
        struct thread *t = &threads[(rr_next + k) % MAX_THREADS];
        if (t->state == T_RUNNABLE && (t->affinity < 0 || t->affinity == core)) {
            rr_next = (int)(t - threads + 1) % MAX_THREADS;
            return t;
        }
    }
    return NULL;
}

void scheduler(void)
{
    struct cpu *c = this_cpu();
    c->current = NULL;
    for (;;) {
        irq_on();                       /* let pending IRQs in between picks */
        spin_lock(&sched_lock);
        struct thread *t = pick(c->id);
        if (t) {
            t->state = T_RUNNING;
            t->cpu = c->id;
            c->current = t;
            c->slice = TIME_SLICE;
            context_switch(&c->sched_ctx, &t->ctx);
            c->current = NULL;
            if (t->state == T_ZOMBIE) {
                kfree(t->stack);
                t->stack = NULL;
                t->state = T_UNUSED;
            }
            spin_unlock(&sched_lock);
        } else {
            spin_unlock(&sched_lock);
            __asm__ volatile("wfi");
        }
    }
}

int thread_snapshot(struct thread *out, int max)
{
    int n = 0;
    spin_lock(&sched_lock);
    for (int i = 0; i < MAX_THREADS && n < max; i++)
        if (threads[i].state != T_UNUSED)
            out[n++] = threads[i];
    spin_unlock(&sched_lock);
    return n;
}
