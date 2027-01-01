#pragma once
/*
 * Game controllers (docs/CONTROLLERS.md). A driver (hid.c, xpad.c) says
 * what is pressed; here that becomes what every program knows already: keys
 * and the pointer, by a map for the program in front. Nothing in a game
 * has to know that there is a controller.
 */
#include "types.h"

/* The controls, by where they are (as on an Xbox controller), not by what a maker prints on them. */
enum {
    PB_A, PB_B, PB_X, PB_Y,                     /* lower, right, left, upper */
    PB_L1, PB_R1, PB_L2, PB_R2, PB_BACK, PB_START, PB_L3, PB_R3,
    PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_GUIDE,
    PB_REAL,                                    /* so many buttons; then the sticks, as buttons */
    PB_LUP = PB_REAL, PB_LDOWN, PB_LLEFT, PB_LRIGHT, PB_RUP, PB_RDOWN, PB_RLEFT, PB_RRIGHT,
    PB_ALL
};
#define PADS 4

/* What is pressed. The sticks: -32767 to 32767, right and down are above 0. */
struct pad_state { uint32_t buttons; int16_t lx, ly, rx, ry; uint8_t l2, r2; };

/* What a HID controller says, before anybody knows which button is which. */
struct pad_raw {
    uint32_t buttons;                           /* bit n: its button n + 1 */
    int32_t axis[8];                            /* X Y Z Rx Ry Rz, brake, accelerator; as the sticks above */
    uint8_t axes;                               /* which of those it has */
    uint8_t hat;                                /* PH_ bits */
};
enum { PH_UP = 1, PH_DOWN = 2, PH_LEFT = 4, PH_RIGHT = 8 };

/* Which of its buttons is which: 1 on, 0 for none. */
struct pad_teach { uint16_t vendor, product; uint8_t button[PB_REAL]; };
#define PAD_TAUGHT 16

/* What a control does: a key (its HID usage, 4 to 0xe7), or: */
enum { PA_NONE, PA_CLICK = 0xf0, PA_RIGHT_CLICK, PA_WHEEL_UP, PA_WHEEL_DOWN, PA_POINTER };
/* PA_POINTER stands in a stick's UP place: that stick moves the pointer. */
struct pad_map { uint8_t act[2][PB_ALL]; };     /* the first controller's, and the second's; others are as the first */

struct pad_info {
    bool here, taught, standard;                /* standard: its buttons are known, there is nothing to teach */
    char name[48];
    uint16_t vendor, product;
    struct pad_state now;
    uint32_t raw;                               /* its own buttons, to teach by */
};

/* ---- drivers ---- */
int gamepad_add(const char *name, uint16_t vendor, uint16_t product, bool standard, bool joystick);  /* its number, or below 0 */
void gamepad_remove(int pad);
void gamepad_input(int pad, const struct pad_state *s);         /* a standard one */
void gamepad_input_raw(int pad, const struct pad_raw *r);
void gamepad_tick(uint64_t now_us);             /* often: the pointer, the wheel, keys that repeat */

/* What its two motors should be doing now, 0 to 255: the heavy one and the light one. The driver tells it when that changes. */
void gamepad_motors(int pad, uint8_t *strong, uint8_t *weak);
/* The sticks of the one that was used last: left x and y, right x and y, as in pad_state. A stick that has
 * been given something other than keys (the pointer, or nothing) is at 0. False: it was the keyboard. */
bool gamepad_sticks(int16_t stick[4]);
void gamepad_typed(void);                       /* somebody used the keyboard */

/* ---- the desktop ---- */
/* Shake the controller that was used last, 0 to 255 each, for so many milliseconds (at most 2000). */
void gamepad_rumble(int strong, int weak, int ms);
/* What was used last: 0 the keyboard, 1 a controller, 2 one with a cross, a circle, a square and a triangle on it. */
int gamepad_last(void);
void gamepad_use(const struct pad_map *m);      /* for the program in front; NULL: controllers do nothing */
bool gamepad_home(void);                        /* Home, or Back and Start held together, since the last call: the Games Room's (2.0) */
void gamepad_hold(bool held);                   /* the panel listens, and nobody else */
void gamepad_speed(int percent);                /* the pointer's: 100 is usual */
void gamepad_teach(const struct pad_teach *t, int n);
void gamepad_get(struct pad_info info[PADS]);
uint32_t gamepad_news(void);                    /* goes up when a controller comes or goes */
