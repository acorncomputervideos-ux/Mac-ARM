#pragma once
#include "types.h"

/*
 * Time zones with their daylight saving rules (1.0): cities, minutes east
 * of Greenwich and one of the handful of rules below. All times are in
 * seconds since 1970. No C library; tests/host/test_timezone.c checks
 * every zone against the IANA database.
 */
int zone_count(void);
const char *zone_name(int z);               /* "London, Dublin, Lisbon" */
const char *zone_id(int z);                 /* "london": kept in settings.txt */
const char *zone_iana(int z);               /* "Europe/London" */
int zone_find(const char *id);              /* -1: no such zone */
int zone_offset(int z, int64_t utc);        /* seconds to add to get local time */
bool zone_summer(int z, int64_t utc);       /* daylight saving is on */
