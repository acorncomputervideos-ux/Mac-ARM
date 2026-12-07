#pragma once
/*
 * Date and time utilities - clean-room, after Inside Macintosh: Operating
 * System Utilities, chapter 4. Times are seconds since midnight,
 * 1 January 1904, local time, as on Mac OS.
 *
 * The Pi has no battery-backed clock. Ninefold keeps the time the user set
 * in the Date & Time panel, and saves it in settings.txt ("clock.time")
 * when it is set and before a restart or shut down, so the clock starts
 * again from there (like Linux's fake-hwclock). Network time comes with
 * the network (milestone 11).
 */
#include "toolbox/mactypes.h"

typedef struct {
    int16_t year, month, day, hour, minute, second, dayOfWeek;   /* dayOfWeek: 1 = Sunday */
} DateTimeRec;

void GetDateTime(uint32_t *secs);
void SetDateTime(uint32_t secs);
void SecondsToDate(uint32_t secs, DateTimeRec *d);
void DateToSeconds(const DateTimeRec *d, uint32_t *secs);

/* ---- native ---- */
bool dt_clock_set(void);              /* false until the user (or settings) set the time */
void dt_load(void);                   /* after settings_load: restore the saved time */
void dt_save(void);                   /* remember the current time in settings.txt */
bool dt_24h(void);                    /* the Date & Time panel's 24-hour option */
void dt_set_24h(bool on);
/* "3:07 PM" / "15:07" (with seconds if `secs`), "Monday, 7 December 2026". */
void dt_format_time(uint32_t t, bool secs, char *out, int cap);
void dt_format_date(uint32_t t, char *out, int cap);
extern const char *const dt_month_names[12];
extern const char *const dt_day_names[7];
