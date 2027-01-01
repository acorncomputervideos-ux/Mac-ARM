#pragma once
#include "types.h"
#include "gfx/gfx.h"

/*
 * The screen saver and Sleep (0.72; docs/DESKTOP.md). Both take over the
 * whole screen from the desktop thread until the mouse moves, a button
 * is pressed or a key is typed; programs wait meanwhile. The screen is
 * put back as it was.
 */
void saver_run(bool sleep);     /* sleep: a dark screen; else the chosen saver */
enum { SAVER_STARS, SAVER_FISH, SAVER_MELT, SAVER_EDWIN, SAVER_ANY, SAVER_KINDS };
const char *saver_name(int kind);
int saver_minutes(void);        /* until it starts; 0: never */
void saver_set_minutes(int m);
void saver_picture(int kind, uint32_t *px, int w, int h);      /* a small one, for the panel */
int saver_kind(void);
void saver_choose(int kind);    /* and remember it */
bool saver_idle(void);          /* call often: starts the saver after "desktop.saver" minutes; true when it has ended */

/* edwinsaver.c: Edwin on the rooftops, in memory of that size. */
#include "types.h"
size_t edwinsaver_size(void);
void edwinsaver_start(void *mem, uint32_t seed);
void edwinsaver_step(void);
void edwinsaver_picture(void *mem, uint32_t *out, int w, int h);

/* saverpanel.c: the control panel */
void saverpanel_draw(rect_t r);
int saverpanel_click(rect_t r, int x, int y);   /* 1: draw again; 2: show the saver */
int saverpanel_key(int ch);
rect_t saverpanel_when(rect_t r);               /* the pop-up menu, its choices and the one it has */
const char *const *saverpanel_times(int *n, int *now);
void saverpanel_set_time(int i);
