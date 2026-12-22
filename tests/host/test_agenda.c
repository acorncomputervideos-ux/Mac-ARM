/* The calendar's dates, file and reminders (src/toolbox/agenda.h; original). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "toolbox/agenda.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static struct agenda_event ev(const char *s)
{
    struct agenda_event e;
    memset(&e, 0, sizeof e);
    CHECK(ag_parse(s, s + strlen(s), &e), "parse: %s", s);
    return e;
}
static uint32_t at(int y, int m, int d, int h, int n) { return (uint32_t)ag_day(y, m, d) * 86400 + (uint32_t)(h * 60 + n) * 60; }

int main(void)
{
    /* every day, against gmtime: 1 January 1904 is 24107 days before 1970 */
    int32_t last = ag_day(2039, 12, 31);
    for (int32_t day = 0; day <= last; day++) {
        time_t t = ((time_t)day - 24107) * 86400;
        struct tm *g = gmtime(&t);
        int y, m, d;
        ag_date(day, &y, &m, &d);
        if (y != g->tm_year + 1900 || m != g->tm_mon + 1 || d != g->tm_mday || ag_day(y, m, d) != day ||
            ag_weekday(day) != (g->tm_wday + 6) % 7) {
            CHECK(0, "day %d: %d-%d-%d", day, y, m, d);
            break;
        }
    }
    CHECK(ag_month_days(2000, 2) == 29 && ag_month_days(2023, 2) == 28 && ag_month_days(2024, 12) == 31, "lengths of months");

    struct agenda_event e = ev("2026-01-31 09:30 0060 monthly 0015 3 Pay the milkman");
    CHECK(e.minute == 570 && e.length == 60 && e.repeat == AG_MONTHLY && e.remind == 15 && e.colour == 3 && !strcmp(e.text, "Pay the milkman"), "fields");
    CHECK(ag_on(&e, ag_day(2026, 2, 28)) && !ag_on(&e, ag_day(2026, 2, 27)) && ag_on(&e, ag_day(2026, 3, 31)) &&
          !ag_on(&e, ag_day(2026, 3, 28)) && !ag_on(&e, ag_day(2025, 12, 31)), "the 31st of each month");
    e = ev("2024-02-29 --:-- 0000 yearly none 0 Leap day");
    CHECK(e.minute == -1 && e.remind == -1 && ag_on(&e, ag_day(2025, 2, 28)) && ag_on(&e, ag_day(2028, 2, 29)) && !ag_on(&e, ag_day(2028, 2, 28)), "leap day");
    e = ev("2026-12-21 08:00 0030 weekdays 0000 1 Bus");            /* a Monday */
    CHECK(ag_on(&e, ag_day(2026, 12, 25)) && !ag_on(&e, ag_day(2026, 12, 26)) && ag_on(&e, ag_day(2026, 12, 28)), "weekdays");
    CHECK(ag_due(&e, at(2026, 12, 25, 7, 59), at(2026, 12, 25, 8, 0)) == at(2026, 12, 25, 8, 0), "due on the minute");
    CHECK(!ag_due(&e, at(2026, 12, 25, 8, 0), at(2026, 12, 25, 8, 1)), "and only once");
    CHECK(!ag_due(&e, at(2026, 12, 26, 7, 0), at(2026, 12, 26, 9, 0)), "not at the weekend");
    e = ev("2026-12-25 00:05 0030 once 0015 1 Father Christmas");       /* the reminder is the day before */
    CHECK(ag_due(&e, at(2026, 12, 24, 23, 49), at(2026, 12, 24, 23, 51)) == at(2026, 12, 24, 23, 50), "due before midnight");
    e = ev("2026-12-25 --:-- 0000 once 1440 1 Christmas");
    CHECK(ag_due(&e, at(2026, 12, 24, 8, 59), at(2026, 12, 24, 9, 0)) != 0, "all day: nine the morning before");

    static const char *const bad[] = { "", "2026-13-01 09:30 0060 once none 0 x", "2026-02-30 09:30 0060 once none 0 x", "2026-02-20 24:30 0060 once none 0 x",
                                       "2026-02-20 09:30 0060 never none 0 x", "2026-02-20 09:30 0060 once no", "2026-02-20", "hello" };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(!ag_parse(bad[i], bad[i] + strlen(bad[i]), &e), "taken: %s", bad[i]);
    const char *file = "# mine\r2026-01-01 --:-- 0000 yearly none 0 New Year\n\n2026-01-02 10:00 0010 once none 9 Tea";
    static struct agenda_event list[8];
    CHECK(ag_read(file, (uint32_t)strlen(file), list, 8) == 2 && !strcmp(list[1].text, "Tea") && list[1].colour == 3, "a file");
    CHECK(ag_read(file, (uint32_t)strlen(file), list, 1) == 1, "no more than there is room for");
    /* damaged lines, in buffers of just their size */
    srand(3);
    const char *line = "2026-12-21 08:00 0030 weekdays 0000 1 The bus to town";
    for (int i = 0; i < 200000; i++) {
        size_t n = (size_t)rand() % (strlen(line) + 1);
        char *b = malloc(n + 1);
        memcpy(b, line, n);
        for (int k = rand() % 3; k > 0 && n; k--)
            b[(size_t)rand() % n] = (char)rand();
        if (ag_parse(b, b + n, &e))
            ag_due(&e, 3000000000u, 3000090000u);
        free(b);
    }
    printf("agenda: %s\n", fails ? "FAILED" : "all checks passed");
    return fails != 0;
}
