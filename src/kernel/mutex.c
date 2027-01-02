#include "mutex.h"
#include "sched.h"
#include "panic.h"
#include "kprintf.h"

void mutex_lock(mutex_t *m)
{
    spin_lock(&m->lk);
    while (m->locked)
        sleep_on(m, &m->lk, 0);
    m->locked = true;
    struct thread *t = this_cpu()->current;
    m->owner = t ? t->id : 0;
    spin_unlock(&m->lk);
    for (unsigned i = 0; t && i < ARRAY_SIZE(t->held); i++)
        if (!t->held[i]) {
            t->held[i] = m;
            break;
        }
}

void mutex_unlock(mutex_t *m)
{
    struct thread *t = thread_current();
    for (unsigned i = 0; t && i < ARRAY_SIZE(t->held); i++)
        if (t->held[i] == m)
            t->held[i] = NULL;
    spin_lock(&m->lk);
    if (!m->locked)
        panic("mutex_unlock: %s not locked", m->lk.name);
    m->locked = false;
    m->owner = 0;
    spin_unlock(&m->lk);
    wakeup(m);
}

void mutex_drop_all(void)
{
    struct thread *t = thread_current();
    for (unsigned i = 0; t && i < ARRAY_SIZE(t->held); i++)
        if (t->held[i]) {
            mutex_t *m = t->held[i];
            kprintf("mutex: %s let go of for a program that ended\n", m->lk.name);
            mutex_unlock(m);
        }
}
