#pragma once
/*
 * The shell's drawing kit: the few primitives its window contents use,
 * drawn with QuickDraw into the current port, in the port's local
 * coordinates. QuickDraw clips everything to the port's visible and clip
 * regions, so a window draws correctly whatever covers it.
 *
 * The calls keep the conventions of the old screen renderer (gfx), so
 * the layouts carried over unchanged: rectangles are rect_t (x, y, w, h),
 * colours 0xRRGGBB, and text is placed by the top of its line, with the
 * baseline GFX_BASELINE pixels below, whatever the font.
 */
#include "gfx/gfx.h"

enum ui_face { UI_FACE_SYSTEM, UI_FACE_MONO };

void ui_fill(rect_t r, color_t c);
void ui_frame(rect_t r, color_t c);
void ui_hline(int x, int y, int w, color_t c);
void ui_vline(int x, int y, int h, color_t c);
void ui_bevel(rect_t r, color_t light, color_t dark);   /* light top/left, dark bottom/right */

enum ui_face ui_select_face(enum ui_face f);             /* returns the previous face */
int ui_text(int x, int y, const char *s, color_t c);     /* returns the advance width */
int ui_text_width(const char *s);
int ui_font_height(void);                                /* ascent + descent */
int ui_text_font(int x, int y, const char *s, color_t c, int16_t family, uint8_t style);  /* in that font, 12 pt */
void ui_text_clipped(int x, int y, const char *s, int maxw, color_t c);   /* "..." if too wide */

/* Images that live in kernel memory: 0xRRGGBB pixels, and the shell's
 * character-art icons (struct pixmap, transparent where '.'). */
void ui_blit(int x, int y, int w, int h, const uint32_t *src, int stride);
/* The same, transparent where a pixel's top byte is non-zero (icons). */
void ui_blit_keyed(int x, int y, int w, int h, const uint32_t *src, int stride);
void ui_pixmap(int x, int y, const struct pixmap *pm);

void ui_button(rect_t r, const char *label, bool def);  /* a drawn (inert) push button */
void ui_rule(int x, int y, int w);                       /* a groove across a panel */
#define C_LINE (ROUNDED ? GEL_LINE : 0x000000u)           /* round lists and wells */
void ui_chosen(rect_t r);                                /* behind the name of a chosen icon */
bool ui_gel_meter(rect_t r, int fill, color_t c);        /* a glass tube, fill pixels of it full; false: this look has none */
void ui_popup(rect_t r, const char *choice);             /* a drawn pop-up menu, closed */
void ui_button_off(rect_t r, const char *label);         /* one that can't be pressed now */
void ui_group(rect_t r, const char *title);              /* a grooved box, its title in the top edge */
void ui_well(rect_t r, bool on, bool focus);             /* a sunken box to type in, or for a list */
void ui_lamp(int x, int y, color_t c);                   /* a round light, 11 x 11 */
void ui_waves(int x, int y, int lit, color_t c);         /* Wi-Fi: a dot and three arcs, 32 x 32; lit 0..4 of them */
