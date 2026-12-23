/* Time zones against the C library's (the IANA database): every hour of
 * 2026 to 2037, and every minute around it where the answer changes. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include "timezone.h"

int main(void)
{
    struct stat st;
    if (stat("/usr/share/zoneinfo/Europe/London", &st)) {
        puts("test_timezone: no time zone database here; skipped");
        return 0;
    }
    int bad = 0, changes = 0;
    for (int z = 0; z < zone_count(); z++) {
        setenv("TZ", zone_iana(z), 1);
        tzset();
        int was = -1;
        for (int64_t t = 1767225600; t < 2145916800 && bad < 20; t += 1800) {
            time_t tt = (time_t)t;
            struct tm tm;
            localtime_r(&tt, &tm);
            int got = zone_offset(z, t);
            if (got != tm.tm_gmtoff || zone_summer(z, t) != (tm.tm_isdst > 0)) {
                printf("%s at %lld: %d, should be %ld\n", zone_iana(z), (long long)t, got, tm.tm_gmtoff);
                bad++;
                break;
            }
            if (was != -1 && got != was)
                for (int64_t s = t - 1800; s <= t; s++, changes++) {
                    tt = (time_t)s;
                    localtime_r(&tt, &tm);
                    if (zone_offset(z, s) != tm.tm_gmtoff)
                        bad++;
                }
            was = got;
        }
        if (zone_find(zone_id(z)) != z)
            bad++, printf("%s: not found by its name\n", zone_id(z));
    }
    printf("test_timezone: %d zones, %s\n", zone_count(), bad ? "FAILED" : "all right");
    return bad != 0 || !changes;
}
