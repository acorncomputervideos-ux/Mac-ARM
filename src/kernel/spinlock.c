#include "spinlock.h"
#include "panic.h"

struct cpu cpus[MAX_CPUS];

void push_off(void)
{
    bool was_on = irq_is_on();
    irq_off();
    struct cpu *c = this_cpu();
    if (c->noff == 0)
        c->intena = was_on;
    c->noff++;
}

void pop_off(void)
{
    struct cpu *c = this_cpu();
    if (irq_is_on())
        panic("pop_off: interrupts enabled");
    if (c->noff < 1)
        panic("pop_off: unbalanced");
    c->noff--;
    if (c->noff == 0 && c->intena)
        irq_on();
}

bool spin_holding(spinlock_t *l)
{
    return l->locked && l->cpu == this_cpu()->id;
}

void spin_lock(spinlock_t *l)
{
    push_off();
    if (spin_holding(l))
        panic("spin_lock: %s already held by this core", l->name);
    while (__atomic_exchange_n(&l->locked, 1, __ATOMIC_ACQUIRE))
        while (__atomic_load_n(&l->locked, __ATOMIC_RELAXED))
            __asm__ volatile("yield");
    l->cpu = this_cpu()->id;
}

void spin_unlock(spinlock_t *l)
{
    if (!spin_holding(l))
        panic("spin_unlock: %s not held", l->name);
    l->cpu = -1;
    __atomic_store_n(&l->locked, 0, __ATOMIC_RELEASE);
    pop_off();
}

int cpus_online(void)
{
    int n = 0;
    for (int i = 0; i < MAX_CPUS; i++)
        n += cpus[i].online;
    return n;
}
