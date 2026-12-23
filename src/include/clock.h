#pragma once
#include "types.h"

/*
 * The wall clock, in Mac seconds (since midnight, 1 January 1904, local
 * time). The Raspberry Pi 400 has no battery-backed clock, so Ninefold
 * keeps the time itself and asks a time server when there is a network:
 * see src/kernel/clock.c.
 */
enum clock_state {
    CLOCK_GUESS,        /* never set: counting from the time the kernel was built */
    CLOCK_RESUMED,      /* carried on from the last saved time; may be behind */
    CLOCK_SET,          /* set in Date & Time since the last start */
    CLOCK_NETWORK,      /* set by the time server */
};

uint32_t clock_now(void);
void clock_set(uint32_t secs);              /* and save it */
enum clock_state clock_state(void);
void clock_load(void);                      /* after settings_load() */
void clock_save(void);                      /* now (Restart, Shut Down) */
void clock_idle(void);                      /* call often: saves every 15 minutes */
void clock_dos(uint16_t *date, uint16_t *time);  /* FAT date and time */

int64_t clock_utc(void);                    /* seconds since 1970, by the time server or this clock and its zone */

/* Setting it over the internet: "clock.network" (yes) and "clock.zone" (see timezone.h) */
enum clock_net { CLOCK_NET_OFF, CLOCK_NET_NO_NETWORK, CLOCK_NET_ASKING, CLOCK_NET_OK, CLOCK_NET_NO_ANSWER };
enum clock_net clock_net_state(void);
uint32_t clock_net_when(void);              /* when it last answered, 0: not since the start */
void clock_net_ask(void);                   /* now, please */
bool clock_network(void);
void clock_set_network(bool on);
int clock_zone(void);
void clock_set_zone(int zone);

/* "clock.24h" and "clock.menubar" in settings.txt */
bool clock_24h(void);
bool clock_in_menubar(void);
void clock_set_options(bool h24, bool menubar);
