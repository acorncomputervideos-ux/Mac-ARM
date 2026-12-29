#pragma once
#include "gfx/gfx.h"
/*
 * What Edwin says (1.8.3; docs/DESKTOP.md): a line that suits what is going
 * on, or does not, in a bubble over his head. The words and the bubble only;
 * when he speaks is pet.c's business.
 */
enum say { SAY_ANY, SAY_CLICK, SAY_FED, SAY_BOWLED, SAY_STROKED, SAY_POST, SAY_HUSHED, SAY_BACK, SAY_CROSS, SAY_FURIOUS, SAY_ASLEEP, SAY_ZOOMED, SAY_SHOVED, SAY_WHYS };
struct say_about { const char *app; int hour, bin; bool xmas; int sky; };         /* the program in front or NULL, 0 to 23 or -1, what the Bin holds, SKY_ of weather.h or -1 */
const char *petsay_line(enum say why, const struct say_about *a, uint32_t (*rnd)(void));
const char *petsay_more(void);          /* what comes next, if that was the first line of something longer; or NULL */
void petsay_drop(void);                 /* he has been interrupted */
int petsay_begin(const char *text);     /* how many letters there are to show */
void petsay_at(int x, int top, int letters);    /* over his head there, so many letters of it so far */
void petsay_end(void);
