#pragma once
/* Keyboard layouts: 'KCHR' resources and KeyTranslate (original
 * implementation from the description in Inside Macintosh: Text, "Keyboard
 * Resources"). The layouts themselves come from tools/kchr.py. */
#include "toolbox/mactypes.h"

/* KeyTranslate on a KCHR's bytes. keycode: virtual key code in bits 0-6,
 * bit 7 set for a key going up, the modifier byte (EventRecord.modifiers
 * >> 8) in bits 8-15. *state carries a pending dead key between calls
 * (start with 0). Returns the character in bits 0-7 and, when a dead key
 * was not followed by one of its completions, the accent to put before it
 * in bits 16-23; 0 for a dead key (nothing to type yet). */
uint32_t kchr_translate(const uint8_t *kchr, uint32_t len, uint16_t keycode, uint32_t *state);

/* The layout in use (its own copy of the resource). */
bool kbd_set_layout(int16_t id);       /* false if there is no such 'KCHR' */
int16_t kbd_layout(void);              /* -1 before any is set */
/* The setting "keyboard.layout" (a layout's name), else U.S. */
void kbd_load_setting(void);
/* Choose a layout by name and remember it in the settings. */
bool kbd_choose(const char *name);
/* The layouts there are, in resource order: their names and IDs. */
int kbd_layouts(char names[][32], int16_t *ids, int max);
const char *kbd_layout_name(void);
/* A key through the layout in use; as kchr_translate. Without a layout,
 * returns `fallback`. */
uint32_t kbd_key_cap(uint8_t vk, uint16_t modifiers);     /* Key Caps: no dead-key state */
uint32_t kbd_translate(uint8_t vk, uint16_t modifiers, bool up, uint8_t fallback);
