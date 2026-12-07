#pragma once
#include "percpu.h"

/* Spinlocks mask IRQs on the local core while held (xv6-style
 * push_off/pop_off nesting), so an IRQ handler can never deadlock against
 * the code it interrupted. Requires MMU + caches on (exclusive accesses). */
typedef struct {
    volatile uint32_t locked;
    int cpu;
    const char *name;
} spinlock_t;

#define SPINLOCK_INIT(n) { 0, -1, n }

void push_off(void);
void pop_off(void);
void spin_lock(spinlock_t *l);
void spin_unlock(spinlock_t *l);
bool spin_holding(spinlock_t *l);
