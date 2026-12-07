#pragma once
#include "types.h"

/* Kernel event queue, modelled on the classic Event Manager's queue.
 * Interrupt handlers post; the desktop (later: the Toolbox) consumes. */
enum event_what {
    EV_NULL = 0,
    EV_KEY_DOWN = 3,       /* message: character code (as in keyDown)  */
    EV_DISK = 7,           /* message: 0 = volume ready, <0 = error    */
    EV_APP = 15,           /* message: application-defined (app4Evt)   */
};

struct event {
    uint16_t what;
    uint32_t message;
    uint64_t when_us;
};

void event_post(uint16_t what, uint32_t message);   /* IRQ-safe */
/* Wait for an event until timer_us() reaches deadline_us. */
bool event_wait(struct event *e, uint64_t deadline_us);
