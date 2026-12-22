#pragma once
/*
 * The calendar file and its dates (0.81; original): shared by the
 * Daybook program, the Finder (which shows the reminders) and the host
 * test. Days are counted from 1 January 1904, as in the Mac's clock.
 *
 * One event a line:
 *     2026-12-25 09:30 0060 yearly 0015 3 The words
 * date, time ("--:--": all day), minutes it lasts, how it repeats, minutes
 * before to remind (or "none"), colour, and its words to the line's end.
 */
#include "types.h"

enum { AG_ONCE, AG_DAILY, AG_WEEKLY, AG_MONTHLY, AG_YEARLY, AG_WEEKDAYS, AG_NREPEAT };
struct agenda_event {
    int32_t day;                        /* since 1 January 1904 */
    int16_t minute;                     /* of the day; -1: all day */
    int16_t length;
    int16_t repeat;
    int16_t remind;                     /* minutes before; -1: no */
    int16_t colour;                     /* 0 to 5 */
    char text[80];
};
static const char *const ag_repeat[AG_NREPEAT] = { "once", "daily", "weekly", "monthly", "yearly", "weekdays" };

static inline int32_t ag_day(int y, int m, int d)       /* the proleptic Gregorian calendar */
{
    y -= m <= 2;
    int32_t era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 695361;       /* 695361: 1 March 0 to 1 January 1904 */
}
static inline void ag_date(int32_t day, int *y, int *m, int *d)
{
    day += 695361;
    int32_t era = day / 146097, doe = day - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = yoe + era * 400 + (*m <= 2);
}
static inline int ag_weekday(int32_t day) { return (int)((day + 4) % 7); }     /* 0: Monday; 1 January 1904 was a Friday */
static inline int ag_month_days(int y, int m) { return (int)(m == 12 ? 31 : ag_day(y, m + 1, 1) - ag_day(y, m, 1)); }

/* Does it happen on this day? The 31st of a shorter month, and 29
 * February, fall on that month's last day. */
static inline bool ag_on(const struct agenda_event *e, int32_t day)
{
    if (day < e->day)
        return false;
    if (day == e->day)
        return true;
    int y0, m0, d0, y, m, d;
    switch (e->repeat) {
    case AG_DAILY:    return true;
    case AG_WEEKDAYS: return ag_weekday(day) < 5;
    case AG_WEEKLY:   return (day - e->day) % 7 == 0;
    case AG_MONTHLY:
    case AG_YEARLY:
        ag_date(e->day, &y0, &m0, &d0);
        ag_date(day, &y, &m, &d);
        return (e->repeat == AG_MONTHLY || m == m0) && d == MIN(d0, ag_month_days(y, m));
    }
    return false;
}

/* The next time after `from` and up to `to` (seconds since 1904) that its
 * reminder is due; 0: none. An all-day event reminds from 9 in the morning. */
static inline uint32_t ag_due(const struct agenda_event *e, uint32_t from, uint32_t to)
{
    if (e->remind < 0)
        return 0;
    uint32_t before = (uint32_t)e->remind * 60, at = (uint32_t)(e->minute < 0 ? 540 : e->minute) * 60;
    for (int32_t day = (int32_t)((from + before) / 86400); day <= (int32_t)((to + before) / 86400); day++) {
        uint32_t t = (uint32_t)day * 86400 + at - before;
        if (t > from && t <= to && ag_on(e, day))
            return t;
    }
    return 0;
}

static inline int ag_num(const char **p, const char *end, int digits)  /* -1: not that many digits */
{
    int v = 0;
    for (int i = 0; i < digits; i++, (*p)++) {
        if (*p >= end || **p < '0' || **p > '9')
            return -1;
        v = v * 10 + **p - '0';
    }
    return v;
}
static inline bool ag_ch(const char **p, const char *end, char c)
{
    if (*p >= end || **p != c)
        return false;
    ++*p;
    return true;
}

/* One line; false if it isn't an event. */
static inline bool ag_parse(const char *p, const char *end, struct agenda_event *e)
{
    int y = ag_num(&p, end, 4), m, d;
    if (y < 1904 || y > 2039 || !ag_ch(&p, end, '-') || (m = ag_num(&p, end, 2)) < 1 || m > 12 || !ag_ch(&p, end, '-') ||
        (d = ag_num(&p, end, 2)) < 1 || d > ag_month_days(y, m) || !ag_ch(&p, end, ' '))
        return false;
    e->day = ag_day(y, m, d);
    if (ag_ch(&p, end, '-')) {
        e->minute = -1;
        if (!ag_ch(&p, end, '-') || !ag_ch(&p, end, ':') || !ag_ch(&p, end, '-') || !ag_ch(&p, end, '-'))
            return false;
    } else {
        int h = ag_num(&p, end, 2), n;
        if (h < 0 || h > 23 || !ag_ch(&p, end, ':') || (n = ag_num(&p, end, 2)) < 0 || n > 59)
            return false;
        e->minute = (int16_t)(h * 60 + n);
    }
    int v;
    if (!ag_ch(&p, end, ' ') || (v = ag_num(&p, end, 4)) < 0 || !ag_ch(&p, end, ' '))
        return false;
    e->length = (int16_t)v;
    e->repeat = -1;
    for (int i = 0; i < AG_NREPEAT; i++) {
        int k = 0;
        while (ag_repeat[i][k] && p + k < end && p[k] == ag_repeat[i][k])
            k++;
        if (!ag_repeat[i][k] && p + k < end && p[k] == ' ') {
            e->repeat = (int16_t)i;
            p += k + 1;
            break;
        }
    }
    if (e->repeat < 0)
        return false;
    if (p < end && *p == 'n') {
        e->remind = -1;
        if (end - p < 4)
            return false;
        p += 4;
    } else if ((v = ag_num(&p, end, 4)) < 0) {
        return false;
    } else {
        e->remind = (int16_t)v;
    }
    if (!ag_ch(&p, end, ' ') || (v = ag_num(&p, end, 1)) < 0 || !ag_ch(&p, end, ' '))
        return false;
    e->colour = (int16_t)(v % 6);
    int n = 0;
    while (p < end && n < (int)sizeof e->text - 1)
        e->text[n++] = *p++;
    e->text[n] = 0;
    return true;
}

/* A whole file (lines end with CR or LF); how many events. */
static inline int ag_read(const char *s, uint32_t len, struct agenda_event *e, int max)
{
    const char *p = s, *all = s + len;
    int n = 0;
    while (p < all && n < max) {
        const char *q = p;
        while (q < all && *q != '\n' && *q != '\r')
            q++;
        if (ag_parse(p, q, &e[n]))
            n++;
        p = q + 1;
    }
    return n;
}
