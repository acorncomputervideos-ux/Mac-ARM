#pragma once
#include "gfx/gfx.h"
/*
 * The clock on the desktop (1.8; docs/DESKTOP.md): the time and the date,
 * the weather outside if a town was named, and up to three cities of the
 * world. Under the icons and the windows; it can be dragged about.
 * desktop.clock = on / off, desktop.clock.at = "x y", desktop.clock.cities.
 */
enum { WIDGET_CITIES = 3, WIDGET_W = 236, WIDGET_H = 190 };
bool widget_on(void);
void widget_set_on(bool on);
rect_t widget_rect(void);                       /* empty when it is off */
void widget_move(int x, int y);                 /* kept on the screen; not saved */
void widget_save(void);
void widget_draw(void);                         /* straight to the screen, within the clip */
bool widget_idle(void);                         /* true: draw it again */
bool widget_city(int zone);                     /* it is one of them */
void widget_toggle_city(int zone);              /* the fourth takes the first one's place */
/* A line with round ends, r thick on either side (all in sixteenths of a pixel), in a picture WIDGET_W by WIDGET_H. */
void widget_stroke(uint32_t *to, int x0, int y0, int x1, int y1, int r, uint32_t c);
void widget_city_name(int zone, char *out, int cap);    /* "London" */
