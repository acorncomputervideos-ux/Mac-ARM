#pragma once
/* A day and a time, from seconds since 1 January 1904 (original code). */
struct when { int year, month, day, hour, minute, second, weekday; };  /* month from 1; weekday from 0, Sunday */
static struct when when_of(uint32_t t)
{
    uint32_t z = t / 86400 + 695361, s = t % 86400, era = z / 146097, doe = z - era * 146097;
    uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint32_t mp = (5 * doy + 2) / 153, m = mp < 10 ? mp + 3 : mp - 9;
    struct when w = { .year = (int)(yoe + era * 400 + (m < 3)), .month = (int)m, .day = (int)(doy - (153 * mp + 2) / 5 + 1),
                      .hour = (int)(s / 3600), .minute = (int)(s / 60 % 60), .second = (int)(s % 60), .weekday = (int)((t / 86400 + 5) % 7) };
    return w;
}
static const char *const when_months[] = { "", "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *const when_days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
