#pragma once
#include "spinlock.h"

/* Sleeping lock for long operations (disk I/O). Threads only - never take
 * a mutex in interrupt context or while holding a spinlock. */
typedef struct {
    spinlock_t lk;
    bool locked;
    int owner;          /* thread id */
} mutex_t;

#define MUTEX_INIT(n) { SPINLOCK_INIT(n), false, 0 }

void mutex_lock(mutex_t *m);
void mutex_unlock(mutex_t *m);
/* Every one the running thread has: a program ended in the middle of a
 * call, and whoever wants them next would wait for ever (2.3). */
void mutex_drop_all(void);
