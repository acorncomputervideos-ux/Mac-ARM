#include "mutex.h"
#include "sched.h"
#include "panic.h"

void mutex_lock(mutex_t *m)
{
    spin_lock(&m->lk);
    while (m->locked)
        sleep_on(m, &m->lk, 0);
    m->locked = true;
    struct thread *t = this_cpu()->current;
    m->owner = t ? t->id : 0;
    spin_unlock(&m->lk);
}

void mutex_unlock(mutex_t *m)
{
    spin_lock(&m->lk);
    if (!m->locked)
        panic("mutex_unlock: %s not locked", m->lk.name);
    m->locked = false;
    m->owner = 0;
    spin_unlock(&m->lk);
    wakeup(m);
}
