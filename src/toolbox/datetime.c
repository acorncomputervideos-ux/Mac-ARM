/*
 * Date and time utilities (original): see datetime.h.
 */
#include "toolbox/datetime.h"
#include "settings.h"
#include "kprintf.h"
#include "timer.h"

static uint32_t base_secs;            /* the Mac time at base_us */
static uint64_t base_us;
static bool is_set, h24;

/* 1 January 2026, 00:00: where an unset clock starts. */
#define DEFAULT_TIME 3850070400u

const char *const dt_month_names[12] = { "January", "February", "March", "April", "May", "June", "July",
                                         "August", "September", "October", "November", "December" };
const char *const dt_day_names[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

void GetDateTime(uint32_t *secs)
{
    if (!base_us && !base_secs) {
        base_secs = DEFAULT_TIME;
        base_us = timer_us();
    }
    *secs = base_secs + (uint32_t)((timer_us() - base_us) / 1000000);
}

void SetDateTime(uint32_t secs)
{
    base_secs = secs;
    base_us = timer_us();
    is_set = true;
}

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int month_days(int y, int m)
{
    static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && leap(y) ? 29 : d[m - 1];
}

void SecondsToDate(uint32_t secs, DateTimeRec *d)
{
    uint32_t days = secs / 86400, rem = secs % 86400;
    d->hour = (int16_t)(rem / 3600);
    d->minute = (int16_t)(rem / 60 % 60);
    d->second = (int16_t)(rem % 60);
    d->dayOfWeek = (int16_t)((days + 5) % 7 + 1);       /* 1 Jan 1904 was a Friday */
    int y = 1904;
    while (days >= (uint32_t)(leap(y) ? 366 : 365)) {
        days -= leap(y) ? 366 : 365;
        y++;
    }
    int m = 1;
    while (days >= (uint32_t)month_days(y, m)) {
        days -= (uint32_t)month_days(y, m);
        m++;
    }
    d->year = (int16_t)y;
    d->month = (int16_t)m;
    d->day = (int16_t)(days + 1);
}

void DateToSeconds(const DateTimeRec *d, uint32_t *secs)
{
    int y = d->year < 1904 ? 1904 : d->year > 2040 ? 2040 : d->year;
    int m = d->month < 1 ? 1 : d->month > 12 ? 12 : d->month;
    uint32_t days = 0;
    for (int i = 1904; i < y; i++)
        days += leap(i) ? 366 : 365;
    for (int i = 1; i < m; i++)
        days += (uint32_t)month_days(y, i);
    int dd = d->day < 1 ? 1 : d->day > month_days(y, m) ? month_days(y, m) : d->day;
    days += (uint32_t)(dd - 1);
    *secs = days * 86400u + (uint32_t)(d->hour * 3600 + d->minute * 60 + d->second);
}

bool dt_clock_set(void) { return is_set; }
bool dt_24h(void) { return h24; }

void dt_set_24h(bool on)
{
    h24 = on;
    settings_set("clock.24h", on ? "yes" : "no");
    settings_save();
}

static uint32_t parse_u32(const char *s)
{
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (uint32_t)(*s++ - '0');
    return v;
}

void dt_load(void)
{
    h24 = settings_get("clock.24h", "no")[0] == 'y';
    uint32_t t = parse_u32(settings_get("clock.time", "0"));
    if (t && !is_set) {
        SetDateTime(t);
        kprintf("clock: restored the time saved in settings\n");
    }
}

void dt_save(void)
{
    if (!is_set)
        return;
    uint32_t t;
    GetDateTime(&t);
    char b[16];
    ksnprintf(b, sizeof b, "%u", (unsigned)t);
    settings_set("clock.time", b);
    settings_save();
}

void dt_format_time(uint32_t t, bool secs, char *out, int cap)
{
    DateTimeRec d;
    SecondsToDate(t, &d);
    if (h24) {
        if (secs)
            ksnprintf(out, (size_t)cap, "%d:%02d:%02d", d.hour, d.minute, d.second);
        else
            ksnprintf(out, (size_t)cap, "%d:%02d", d.hour, d.minute);
        return;
    }
    int h = d.hour % 12 ? d.hour % 12 : 12;
    const char *ap = d.hour < 12 ? "AM" : "PM";
    if (secs)
        ksnprintf(out, (size_t)cap, "%d:%02d:%02d %s", h, d.minute, d.second, ap);
    else
        ksnprintf(out, (size_t)cap, "%d:%02d %s", h, d.minute, ap);
}

void dt_format_date(uint32_t t, char *out, int cap)
{
    DateTimeRec d;
    SecondsToDate(t, &d);
    ksnprintf(out, (size_t)cap, "%s, %d %s %d", dt_day_names[d.dayOfWeek - 1], d.day,
              dt_month_names[d.month - 1], d.year);
}
