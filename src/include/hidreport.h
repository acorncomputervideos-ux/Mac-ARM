#pragma once
/*
 * HID report descriptors (HID 1.11, chapter 6.2.2): where in a device's
 * reports the things Ninefold understands are. A mouse's boot protocol
 * has no wheel, and the power and volume keys of a keyboard are not in
 * its boot report at all; both are found this way.
 */
#include "types.h"

enum hid_what {
    HF_BUTTON,                      /* arg: 1 to 3 */
    HF_X, HF_Y, HF_WHEEL,           /* relative */
    HF_KEY,                         /* one bit; arg: HK_* */
    HF_KEYS,                        /* an array: usages from `usage` on, page in arg */
    /* a game controller's (gamepad.h): */
    HF_PAD_BUTTON,                  /* arg: 1 to 32 */
    HF_AXIS,                        /* arg: which of pad_raw's; least and `usage`: its ends */
    HF_HAT,                         /* least and `usage`: its ends, 4 or 8 places, clockwise from the top */
    HF_HAT_BIT,                     /* arg: PH_* */
};
enum { HK_NONE, HK_POWER, HK_SLEEP, HK_LOUDER, HK_SOFTER, HK_MUTE };

struct hid_field {
    uint8_t what, arg, id;          /* id: the report's, 0: they have none */
    uint8_t size;                   /* bits, 1 to 32 */
    uint16_t bit;                   /* from the report's start, after its id */
    uint16_t count;                 /* HF_KEYS: how many */
    uint32_t usage;                 /* HF_KEYS: the usage logical minimum stands for */
    int32_t least;                  /* HF_KEYS: logical minimum */
};
#define HID_FIELDS 56

struct hid_layout {
    int n;
    bool ids, mouse, keys;          /* reports begin with an id; X and Y; any keys of the above */
    bool pad, joystick;             /* it is a game controller, and calls itself a joystick */
    struct hid_field f[HID_FIELDS];
};

/* Reads a report descriptor; whatever is wrong in it, what was found up to there counts. */
void hid_layout_read(struct hid_layout *l, const uint8_t *d, int len);
/* The key a usage of page 1 (system control) or 0x0c (consumer) is, or HK_NONE. */
int hid_key_of(uint32_t page, uint32_t usage);

struct hid_seen {
    bool has_buttons, has_keys;     /* the report says something about them */
    uint8_t buttons;                /* bits 0 to 2 */
    uint8_t keys;                   /* bit HK_x: it is down */
    int32_t dx, dy, wheel;
};
void hid_layout_apply(const struct hid_layout *l, const uint8_t *r, int len, struct hid_seen *s);
/* A game controller's report, into what was known before; false: it says nothing of that. */
struct pad_raw;
bool hid_pad_apply(const struct hid_layout *l, const uint8_t *r, int len, struct pad_raw *p);
