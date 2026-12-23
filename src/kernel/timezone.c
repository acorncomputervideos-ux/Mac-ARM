/*
 * Time zones: see timezone.h. Facts (offsets and the dates the clocks
 * change) are those in force in 2026; the code is clean-room.
 */
#include "timezone.h"
#include "kprintf.h"

enum rule {
    NONE,
    EU,             /* last Sunday of March to last Sunday of October, 01:00 UTC everywhere */
    US,             /* second Sunday of March to first Sunday of November, 02:00 local */
    AU,             /* first Sunday of October to first Sunday of April, 02:00 standard time */
    NZ,             /* last Sunday of September to first Sunday of April, 02:00 standard time */
};

static const struct zone { const char *id, *iana, *name; int16_t min; uint8_t rule; } zones[] = {
    { "honolulu",  "Pacific/Honolulu",    "Honolulu", -600, NONE },
    { "anchorage", "America/Anchorage",   "Anchorage", -540, US },
    { "losangeles","America/Los_Angeles", "Los Angeles, San Francisco", -480, US },
    { "denver",    "America/Denver",      "Denver", -420, US },
    { "phoenix",   "America/Phoenix",     "Phoenix", -420, NONE },
    { "chicago",   "America/Chicago",     "Chicago, Dallas", -360, US },
    { "newyork",   "America/New_York",    "New York, Toronto", -300, US },
    { "halifax",   "America/Halifax",     "Halifax", -240, US },
    { "stjohns",   "America/St_Johns",    "St John's", -210, US },
    { "saopaulo",  "America/Sao_Paulo",   "S\x8bo Paulo, Buenos Aires", -180, NONE },
    { "azores",    "Atlantic/Azores",     "Azores", -60, EU },
    { "reykjavik", "Atlantic/Reykjavik",  "Reykjav\x92k, Accra", 0, NONE },
    { "london",    "Europe/London",       "London, Dublin, Lisbon", 0, EU },
    { "paris",     "Europe/Paris",        "Paris, Berlin, Rome, Madrid", 60, EU },
    { "lagos",     "Africa/Lagos",        "Lagos", 60, NONE },
    { "athens",    "Europe/Athens",       "Athens, Helsinki, Kyiv", 120, EU },
    { "johannesburg", "Africa/Johannesburg", "Johannesburg", 120, NONE },
    { "istanbul",  "Europe/Istanbul",     "Istanbul, Moscow, Nairobi", 180, NONE },
    { "dubai",     "Asia/Dubai",          "Dubai", 240, NONE },
    { "karachi",   "Asia/Karachi",        "Karachi", 300, NONE },
    { "delhi",     "Asia/Kolkata",        "Delhi, Mumbai", 330, NONE },
    { "kathmandu", "Asia/Kathmandu",      "Kathmandu", 345, NONE },
    { "dhaka",     "Asia/Dhaka",          "Dhaka", 360, NONE },
    { "bangkok",   "Asia/Bangkok",        "Bangkok, Hanoi, Jakarta", 420, NONE },
    { "singapore", "Asia/Singapore",      "Singapore, Hong Kong, Beijing", 480, NONE },
    { "perth",     "Australia/Perth",     "Perth", 480, NONE },
    { "tokyo",     "Asia/Tokyo",          "Tokyo, Seoul", 540, NONE },
    { "adelaide",  "Australia/Adelaide",  "Adelaide", 570, AU },
    { "darwin",    "Australia/Darwin",    "Darwin", 570, NONE },
    { "brisbane",  "Australia/Brisbane",  "Brisbane", 600, NONE },
    { "sydney",    "Australia/Sydney",    "Sydney, Melbourne", 600, AU },
    { "auckland",  "Pacific/Auckland",    "Auckland", 720, NZ },
};
#define NZONES ((int)(sizeof zones / sizeof zones[0]))

int zone_count(void) { return NZONES; }
const char *zone_name(int z) { return zones[z].name; }
const char *zone_id(int z) { return zones[z].id; }
const char *zone_iana(int z) { return zones[z].iana; }

int zone_find(const char *id)
{
    for (int i = 0; i < NZONES; i++)
        if (!strcmp(zones[i].id, id))
            return i;
    return -1;
}

/* Days since 1970 of a date in the Gregorian calendar. */
static int64_t days(int y, int m, int d)
{
    y -= m <= 2;
    int64_t era = y / 400;
    int yoe = y - (int)era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

static int weekday(int64_t day) { return (int)((day + 4) % 7); }        /* 0: Sunday; after 1970 */

static int64_t first_sunday(int y, int m, int from)     /* on or after that day of the month */
{
    int64_t d = days(y, m, from);
    return d + (7 - weekday(d)) % 7;
}

static int year_of(int64_t t)
{
    int64_t d = t / 86400;
    int y = 1970 + (int)(d / 366);
    while (days(y + 1, 1, 1) <= d)
        y++;
    return y;
}

bool zone_summer(int z, int64_t utc)
{
    const struct zone *k = &zones[z];
    int64_t std = utc + k->min * 60;                    /* local standard time */
    int y = year_of(k->rule == EU ? utc : std);
    switch (k->rule) {
    case EU:
        return utc >= first_sunday(y, 3, 25) * 86400 + 3600 && utc < first_sunday(y, 10, 25) * 86400 + 3600;
    case US:                                            /* back at 02:00 daylight time: 01:00 standard */
        return std >= first_sunday(y, 3, 8) * 86400 + 7200 && std < first_sunday(y, 11, 1) * 86400 + 3600;
    case AU:
        return std < first_sunday(y, 4, 1) * 86400 + 7200 || std >= first_sunday(y, 10, 1) * 86400 + 7200;
    case NZ:
        return std < first_sunday(y, 4, 1) * 86400 + 7200 || std >= first_sunday(y, 9, 24) * 86400 + 7200;
    }
    return false;
}

int zone_offset(int z, int64_t utc) { return zones[z].min * 60 + (zone_summer(z, utc) ? 3600 : 0); }
