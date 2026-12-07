/* Shared pieces of the (precursor) Window Manager used by desktop.c,
 * files.c and panel.c. One document window is open at a time. */
#pragma once
#include "gfx/gfx.h"

#define C_BLACK      0x000000
#define C_WHITE      0xffffff
#define C_PLAT       0xdddddd
#define C_PLAT_LT    0xeeeeee
#define C_PLAT_DK    0x999999
#define C_SHADOW     0x555555
#define C_HILITE     0x3355cc
#define C_DISABLED   0x9a9a9a
#define C_ERROR      0xcc2222

#define MENU_H   20
#define TITLE_H  19

enum win_kind { WIN_NONE, WIN_ABOUT, WIN_HELP, WIN_VOLUME, WIN_CPU, WIN_DEMO,
                WIN_FILES, WIN_TEXT, WIN_PICTURE, WIN_DESKSET, WIN_QD };

/* Frame, title bar and white content area of a window. */
void draw_window_frame(rect_t r, const char *title);
rect_t window_content(rect_t r);
/* Platinum push button; `def` draws the default-button ring. */
void draw_button(rect_t r, const char *label, bool def);
/* Draw `s` clipped to `maxw` pixels, ending in "..." if cut. */
void draw_text_clipped(int x, int y, const char *s, int maxw, color_t c);

/* files.c: file browser and viewers. Clicks return the window to show. */
void files_open(const char *path);            /* e.g. "/NINEBOOT" */
void files_draw(rect_t r);
enum win_kind files_click(rect_t r, int x, int y);
void files_new_folder(void);
const char *files_title(void);
void viewer_draw_text(rect_t r);
enum win_kind viewer_click_text(rect_t r, int x, int y);
void viewer_draw_picture(rect_t r);
enum win_kind viewer_click_picture(rect_t r, int x, int y);
void viewer_close(void);

/* panel.c: desktop appearance and the Desktop Settings control panel. */
void appearance_load(void);                  /* after the boot volume mounts */
void appearance_draw(rect_t r);              /* desktop background */
bool appearance_set_picture(const char *path, const char **msg);
void panel_draw(rect_t r);
bool panel_click(rect_t r, int x, int y);    /* true: desktop needs redraw */

/* qddemo.c: Special > QuickDraw Demo, drawn through QuickDraw. */
void qddemo_draw(rect_t r);
