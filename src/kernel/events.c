#include "events.h"
#include "sched.h"
#include "timer.h"

#define QLEN 64
static struct event q[QLEN];
static unsigned head, tail;            /* head: next to read */
static spinlock_t evq_lock = SPINLOCK_INIT("events");

void event_post(uint16_t what, uint32_t message)
{
    spin_lock(&evq_lock);
    if (tail - head < QLEN) {          /* drop events when full, like the Mac */
        struct event *e = &q[tail % QLEN];
        e->what = what;
        e->message = message;
        e->when_us = timer_us();
        tail++;
    }
    spin_unlock(&evq_lock);
    wakeup(&q);
}

bool event_wait(struct event *e, uint64_t deadline_us)
{
    spin_lock(&evq_lock);
    while (head == tail) {
        if (timer_us() >= deadline_us) {
            spin_unlock(&evq_lock);
            return false;
        }
        sleep_on(&q, &evq_lock, deadline_us);
    }
    *e = q[head % QLEN];
    head++;
    spin_unlock(&evq_lock);
    return true;
}
