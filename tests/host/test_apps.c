#define _POSIX_C_SOURCE 200809L
/* Host tests for the built-in applications' logic (original): the
 * Calculator's decimal arithmetic and the Date & Time conversions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "apps/decimal.h"
#include "toolbox/datetime.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* Kernel services that datetime.c and decimal.c use. */
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}
int kprintf(const char *fmt, ...) { (void)fmt; return 0; }
static uint64_t now_us;
uint64_t timer_us(void) { return now_us; }
static char saved[64];
const char *settings_get(const char *key, const char *def)
{
    return strcmp(key, "clock.time") == 0 && saved[0] ? saved : def;
}
void settings_set(const char *key, const char *value)
{
    if (strcmp(key, "clock.time") == 0)
        snprintf(saved, sizeof saved, "%s", value);
}
int settings_save(void) { return 0; }

static const char *calc(const char *a, char op, const char *b)
{
    static char out[40];
    struct dec x = dec_parse(a), y = dec_parse(b), r = { 0, 0 };
    bool err = false;
    switch (op) {
    case '+': r = dec_add(x, y); break;
    case '-': r = dec_add(x, dec_neg(y)); break;
    case '*': r = dec_mul(x, y); break;
    case '/': r = dec_div(x, y, &err); break;
    }
    if (err)
        return "Error";
    dec_format(r, out, sizeof out);
    return out;
}

#define CALC(a, op, b, want) do { const char *got = calc(a, op, b); \
    if (strcmp(got, want)) { printf("  FAIL %s %c %s = %s, want %s\n", a, op, b, got, want); fails++; } } while (0)

static void test_decimal(void)
{
    puts("Calculator arithmetic:");
    CALC("0.1", '+', "0.2", "0.3");
    CALC("1", '-', "0.9", "0.1");
    CALC("2", '-', "5", "-3");
    CALC("12", '*', "12", "144");
    CALC("1", '/', "3", "0.333333333333");
    CALC("2", '/', "3", "0.666666666667");
    CALC("10", '/', "4", "2.5");
    CALC("1", '/', "0", "Error");
    CALC("0", '*', "5", "0");
    CALC("999999999999", '+', "1", "1e12");
    CALC("123456789", '*', "1000", "123456789000");
    CALC("123456789012", '*', "1000", "1.23456789012e14");
    CALC("0.000001", '/', "1000", "1e-9");
    CALC("0.001", '*', "0.001", "0.000001");
    CALC("-1.5", '*', "-2", "3");
    CALC("100000000000000000000", '/', "10", "1e19");
    CALC("7", '/', "7", "1");
    CALC("0.5", '+', "0.5", "1");
    CALC("3.14159", '-', "3", "0.14159");
    /* many additions of a tenth stay exact */
    struct dec s = { 0, 0 }, t = dec_parse("0.1");
    for (int i = 0; i < 1000; i++)
        s = dec_add(s, t);
    char o[40];
    dec_format(s, o, sizeof o);
    CHECK(strcmp(o, "100") == 0);
}

static void test_dates(void)
{
    puts("Date & Time:");
    DateTimeRec d;
    SecondsToDate(0, &d);
    CHECK(d.year == 1904 && d.month == 1 && d.day == 1 && d.hour == 0 && d.dayOfWeek == 6);   /* a Friday */
    /* Against the C library, every few days from 1904 to 2039 */
    for (uint32_t secs = 0; secs < 0xfff00000u; secs += 86400u * 3 + 3671) {
        time_t unix = (time_t)secs - 2082844800;          /* 1904 -> 1970 */
        struct tm tm;
        gmtime_r(&unix, &tm);
        SecondsToDate(secs, &d);
        if (d.year != tm.tm_year + 1900 || d.month != tm.tm_mon + 1 || d.day != tm.tm_mday ||
            d.hour != tm.tm_hour || d.minute != tm.tm_min || d.second != tm.tm_sec ||
            d.dayOfWeek != tm.tm_wday + 1) {
            printf("  FAIL SecondsToDate(%u)\n", secs);
            fails++;
            break;
        }
        uint32_t back;
        DateToSeconds(&d, &back);
        if (back != secs) {
            printf("  FAIL DateToSeconds round trip %u -> %u\n", secs, back);
            fails++;
            break;
        }
    }
    /* Setting the clock, and getting it back after a restart */
    now_us = 5000000;
    SetDateTime(3880000000u);
    now_us += 61000000;
    uint32_t t;
    GetDateTime(&t);
    CHECK(t == 3880000061u);
    dt_save();
    CHECK(strcmp(saved, "3880000061") == 0);
    char s[40];
    dt_format_date(3880000061u, s, sizeof s);
    printf("  3880000061 is %s\n", s);
    CHECK(strstr(s, "2026") != NULL);
    d = (DateTimeRec){ 2026, 2, 31, 25, 0, 0, 0 };      /* the day is clamped to the month */
    DateToSeconds(&d, &t);
    SecondsToDate(t, &d);
    CHECK(d.month == 3 && d.day == 1 && d.hour == 1);  /* 28 Feb, 25:00 is 1 Mar, 01:00 */
}

int main(void)
{
    test_decimal();
    test_dates();
    if (fails) {
        printf("apps: %d check(s) FAILED\n", fails);
        return 1;
    }
    puts("apps: all checks passed");
    return 0;
}
