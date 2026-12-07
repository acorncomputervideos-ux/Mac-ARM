#pragma once
#include "types.h"

/* Kernel event queue, modelled on the classic Event Manager's queue.
 * Interrupt handlers post; the desktop (later: the Toolbox) consumes. */
enum event_what {
    EV_NULL = 0,
    EV_MOUSE_DOWN = 1,     /* message: button number (1 = primary)     */
    EV_MOUSE_UP = 2,
    EV_KEY_DOWN = 3,       /* message: char code | key code << 8 | modifiers << 16 */
    EV_DISK = 7,           /* message: 0 = volume ready, <0 = error    */
    EV_APP = 15,           /* message: application-defined (app4Evt)   */
    EV_MOUSE_MOVED = 16,   /* message: dx (low 16 bits), dy (high), signed */
};

struct event {
    uint16_t what;
    uint32_t message;
    uint64_t when_us;
};

void event_post(uint16_t what, uint32_t message);   /* IRQ-safe */
/* Wait for an event until timer_us() reaches deadline_us. */
bool event_wait(struct event *e, uint64_t deadline_us);

/* Character codes for non-printing keys (as on classic Mac keyboards). */
#define KEY_HOME   0x01
#define KEY_END    0x04
#define KEY_BACKSPACE 0x08
#define KEY_TAB    0x09
#define KEY_PAGEUP 0x0B
#define KEY_PAGEDN 0x0C
#define KEY_RETURN 0x0D
#define KEY_ESC    0x1B
#define KEY_LEFT   0x1C
#define KEY_RIGHT  0x1D
#define KEY_UP     0x1E
#define KEY_DOWN   0x1F
#define KEY_DELETE 0x7F

/* Modifier bits in a key event's message >> 16 (USB HID order). */
#define MOD_CTRL   0x11
#define MOD_SHIFT  0x22
#define MOD_OPTION 0x44      /* Alt */
#define MOD_CMD    0x88      /* GUI / Windows / Pi key */
