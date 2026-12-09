/*
 * Toolbox Utilities (8e): Munger, string handles and the calendar.
 * Original code, written from Inside Macintosh; see utils.h.
 */
#include "toolbox/utils.h"
#include "kprintf.h"

int32_t Munger(Handle h, int32_t offset, Ptr ptr1, int32_t len1, Ptr ptr2, int32_t len2)
{
    if (!h || !deref(h) || offset < 0)
        return -1;
    int32_t size = (int32_t)GetHandleSize(h);
    if (offset > size)
        return -1;
    int32_t at, n;                              /* the target: n bytes at `at` */
    if (len1 < 0) {
        at = offset;
        n = size - offset;
    } else if (!ptr1) {
        at = offset;
        n = len1 < size - offset ? len1 : size - offset;
    } else {
        at = -1;
        n = len1;
        const uint8_t *d = G(deref(h)), *k = G(ptr1);
        for (int32_t i = offset; i + len1 <= size; i++)
            if (!memcmp(d + i, k, (size_t)len1)) {
                at = i;
                break;
            }
        if (at < 0)
            return -1;
    }
    if (!ptr2)
        return at;
    if (len2 < 0)
        len2 = 0;
    int32_t ns = size - n + len2;
    if (len2 > n) {                             /* grow first, then open the gap */
        SetHandleSize(h, ns);
        if (MemError())
            return -1;
        uint8_t *d = G(deref(h));
        memmove(d + at + len2, d + at + n, (size_t)(size - at - n));
    } else if (len2 < n) {
        uint8_t *d = G(deref(h));
        memmove(d + at + len2, d + at + n, (size_t)(size - at - n));
        SetHandleSize(h, ns);
    }
    if (len2)
        memmove(G(deref(h)) + at, G(ptr2), (size_t)len2);
    return at + len2;
}

Handle NewString(const uint8_t *s)
{
    Handle h = NewHandle((Size)s[0] + 1);
    if (h)
        memcpy(G(deref(h)), s, (size_t)s[0] + 1);
    return h;
}

void SetString(Handle h, const uint8_t *s)
{
    if (!h)
        return;
    SetHandleSize(h, (Size)s[0] + 1);
    if (!MemError())
        memcpy(G(deref(h)), s, (size_t)s[0] + 1);
}

/* Days from 1 January 1904 to a date in the proleptic Gregorian calendar
 * (any day count works; the Mac's clock covers 1904-2040). */
static int64_t days_from_civil(int64_t y, int m, int d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468 + 24107;       /* 1970-01-01 is day 24107 since 1904 */
}

static uint32_t (*time_source)(void);
static void (*time_setter)(uint32_t);

void SetDateTimeSource(uint32_t (*get)(void), void (*set)(uint32_t))
{
    time_source = get;
    time_setter = set;
}

void SetDateTime(uint32_t secs)
{
    if (time_setter)
        time_setter(secs);
}

void GetDateTime(uint32_t *secs)
{
    *secs = time_source ? time_source() : (uint32_t)(122u * 365u + 30u) * 86400u;   /* 1 January 2026 */
}

void SecondsToDate(uint32_t secs, DateTimeRec *r)
{
    int64_t days = secs / 86400, rem = secs % 86400;
    int64_t z = days - 24107 + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    int d = (int)(doy - (153 * mp + 2) / 5 + 1);
    int m = (int)(mp < 10 ? mp + 3 : mp - 9);
    r->year = (int16_t)(yoe + era * 400 + (m <= 2));
    r->month = (int16_t)m;
    r->day = (int16_t)d;
    r->hour = (int16_t)(rem / 3600);
    r->minute = (int16_t)(rem / 60 % 60);
    r->second = (int16_t)(rem % 60);
    r->dayOfWeek = (int16_t)((days + 5) % 7 + 1);     /* 1 January 1904 was a Friday */
}

/* As on the Mac, fields out of range carry over (month 13 is next January). */
uint32_t DateToSeconds(const DateTimeRec *r)
{
    int64_t y = r->year, m = r->month - 1;
    y += m >= 0 ? m / 12 : (m - 11) / 12;
    m = ((m % 12) + 12) % 12;
    int64_t days = days_from_civil(y, (int)m + 1, 1) + r->day - 1;
    return (uint32_t)(days * 86400 + (int64_t)r->hour * 3600 + (int64_t)r->minute * 60 + r->second);
}

/* ---- mathematical utilities ---- */
int16_t HiWord(int32_t x) { return (int16_t)((uint32_t)x >> 16); }
int16_t LoWord(int32_t x) { return (int16_t)(uint32_t)x; }

static int32_t fixed_sat(int64_t v)
{
    return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : (int32_t)v;
}

int32_t FixRatio(int16_t numer, int16_t denom)
{
    if (!denom)
        return numer < 0 ? INT32_MIN : INT32_MAX;
    return fixed_sat(((int64_t)numer << 16) / denom);
}

int32_t FixMul(int32_t a, int32_t b)
{
    int64_t p = (int64_t)a * b;
    return fixed_sat(p >= 0 ? (p + 0x8000) >> 16 : -((-p + 0x8000) >> 16));
}

int16_t FixRound(int32_t x)
{
    int64_t v = x;
    return (int16_t)(v >= 0 ? (v + 0x8000) >> 16 : -((-v + 0x8000) >> 16));
}
