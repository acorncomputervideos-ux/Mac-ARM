#include "events.h"
#include "sched.h"
#include "timer.h"

#define QLEN 64
static struct event q[QLEN];
static unsigned head, tail;            /* head: next to read */
static spinlock_t evq_lock = SPINLOCK_INIT("events");

/* Command-Option-Escape is noticed as it comes in: the program that should
 * read events may be the one that is stuck. (On the serial console,
 * Control-\\.) */
static volatile uint64_t force_at;
uint64_t events_force_quit_at(void) { return force_at; }
void events_force_quit_taken(void) { force_at = 0; }

static bool is_force_key(uint16_t what, uint32_t m)
{
    return what == EV_KEY_DOWN && !(m & KEY_REPEAT) &&
           ((((m >> 8) & 0xff) == 0x29 && ((m >> 16) & MOD_CMD) && ((m >> 16) & MOD_OPTION)) || (m & 0xffff) == 0x1c);
}

bool event_post(uint16_t what, uint32_t message)
{
    if (is_force_key(what, message) && !force_at)
        force_at = timer_us();
    bool room;
    spin_lock(&evq_lock);
    if ((room = tail - head < QLEN)) {          /* drop events when full, like the Mac */
        struct event *e = &q[tail % QLEN];
        e->what = what;
        e->message = message;
        e->when_us = timer_us();
        tail++;
    }
    spin_unlock(&evq_lock);
    wakeup(&q);
    return room;
}

bool event_post_move(int dx, int dy)
{
    spin_lock(&evq_lock);
    if (tail != head && q[(tail - 1) % QLEN].what == EV_MOUSE_MOVED) {
        struct event *e = &q[(tail - 1) % QLEN];
        int x = (int16_t)(e->message & 0xffff) + dx, y = (int16_t)(e->message >> 16) + dy;
        if (x == (int16_t)x && y == (int16_t)y) {
            e->message = (uint16_t)x | (uint32_t)(uint16_t)y << 16;
            spin_unlock(&evq_lock);
            return false;
        }
    }
    spin_unlock(&evq_lock);
    return event_post(EV_MOUSE_MOVED, (uint16_t)dx | (uint32_t)(uint16_t)dy << 16);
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
