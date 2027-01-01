#pragma once
#include "gfx/gfx.h"
/*
 * Edwin, the desktop cat (0.94; docs/DESKTOP.md): black, with a white spot
 * under his neck. He walks along the tops of windows and the bottom of the
 * screen, jumps between them, washes, stretches, runs after the pointer now
 * and then, purrs when it strokes him, flops over when it bowls into him,
 * and naps on the Bin. Since 1.4 he likes the front window best, bats at the
 * pointer when it is held near him, sleeps at night, rides a window that
 * is dragged gently, and brings the post: a click on him then opens it.
 * Since 1.8.3 he talks (petsay.h), which nobody asked for.
 * Drawn over the windows, never in them, and clicks go through him. "desktop.pet = off" sends him home. tools/edwin.py draws him.
 */
bool pet_on(void);
void pet_set_on(bool on);
void pet_feed(void);                    /* a fish: he comes for it from anywhere */
uint32_t pet_fed(void);                 /* when he last had a fish, seconds since 1904 (kept in "desktop.pet.fed"); 0: never */
int pet_today(int *fish);               /* kCat...: what he is up to; how many fish he has had */
void pet_idle(rect_t bin);              /* call often, from the Finder; bin: the Bin's icon */
void pet_post(int letters, const char *app);    /* that many have come: he brings them; app: what opens them */
bool pet_wants(char *app, int cap);     /* he was clicked while he had the post: open this */
bool pet_talks(void);
void pet_set_talks(bool on);           /* "desktop.petsay": he says things, now and then (1.8.3) */
void pet_hide(void);                    /* until the next pet_idle */
/* A picture of him, PET_W by PET_H, 0 where there is none of him; n: which of its steps. */
enum { PET_WALK, PET_RUN, PET_SIT, PET_BLINK, PET_WASH, PET_STRETCH, PET_LEAP, PET_DROP, PET_NAP };
enum { PET_W = 64, PET_H = 44 };
void pet_picture(int what, int n, bool flip, uint32_t *px);
