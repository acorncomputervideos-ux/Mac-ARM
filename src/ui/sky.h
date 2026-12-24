#pragma once
#include "types.h"
/*
 * The Living Desktop's picture (1.4; docs/DESKTOP.md): ribbons of colour
 * over a glow of others, painted by the computer for the time, the day of
 * the year and the weather. Original code; whole numbers only; no picture
 * is stored. Nothing here knows of the screen: tests/host/test_sky.c
 * paints it too.
 */
enum { SKY_CLEAR, SKY_FAIR, SKY_CLOUDY, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_THUNDER, SKY_KINDS };
struct sky_when {
    int minute;                 /* of the day by the sun: 720 is when it is highest */
    int yday;                   /* 0 to 365 */
    int lat;                    /* degrees north, -90 to 90 */
    int kind;                   /* SKY_ */
    uint32_t drift;             /* how far the ribbons have moved: 65536 is once round */
};
struct sky;
struct sky *sky_new(int w, int h);              /* NULL: no memory */
void sky_free(struct sky *s);
void sky_begin(struct sky *s, const struct sky_when *t);
/* Paints up to n rows more into px (w x h, 0x00RRGGBB); true when it is all there. */
bool sky_more(struct sky *s, uint32_t *px, int n);
int sky_sun(int minute, int yday, int lat);     /* the sine of its height, times 4096 */
