#pragma once
#include "types.h"

/*
 * The wall clock, in Mac seconds (since midnight, 1 January 1904, local
 * time; there are no time zones). The Raspberry Pi 400 has no battery-
 * backed clock, so Ninefold keeps the time itself: see src/kernel/clock.c.
 */
enum clock_state {
    CLOCK_GUESS,        /* never set: counting from the time the kernel was built */
    CLOCK_RESUMED,      /* carried on from the last saved time; may be behind */
    CLOCK_SET,          /* set in Date & Time since the last start */
};

uint32_t clock_now(void);
void clock_set(uint32_t secs);              /* and save it */
enum clock_state clock_state(void);
void clock_load(void);                      /* after settings_load() */
void clock_save(void);                      /* now (Restart, Shut Down) */
void clock_idle(void);                      /* call often: saves every 15 minutes */
void clock_dos(uint16_t *date, uint16_t *time);  /* FAT date and time */

/* "clock.24h" and "clock.menubar" in settings.txt */
bool clock_24h(void);
bool clock_in_menubar(void);
void clock_set_options(bool h24, bool menubar);
