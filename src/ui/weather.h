#pragma once
#include "types.h"
/*
 * The weather outside, for the Living Desktop (1.4; docs/DESKTOP.md). Off
 * until a town is given in Desktop Settings. Then the town's name goes to
 * geocoding-api.open-meteo.com once, and its place (to a tenth of a degree)
 * to api.open-meteo.com every half hour, both over TLS; nothing else does.
 */
void weather_load(void);                        /* after settings_load() */
const char *weather_town(void);                 /* "" : off */
void weather_set_town(const char *name);        /* "": off, and forget the place */
bool weather_place(int *lat10, int *lon10);     /* tenths of a degree north and east; false: not known */
int weather_kind(void);                         /* SKY_, or -1: not known */
const char *weather_now(int *celsius10);        /* "rain"; only when weather_kind() is known */
const char *weather_text(void);                 /* "Dunfermline: rain, 8°C" or what is the matter */
void weather_idle(void);                        /* call often */
bool weather_changed(void);                     /* since the last call */
/* What the answers say (tests/host/test_sky.c). */
bool weather_find_place(const char *json, const char *zone, int *lat10, int *lon10, char *name, int cap);
bool weather_find_now(const char *json, int *code, int *celsius10);
int weather_sky(int code);                      /* a WMO weather code as a SKY_ */
const char *weather_word(int code);
