/* Shared drawing helpers for the shell's window contents (desktop.c,
 * files.c, panel.c). The windows themselves belong to the Window Manager
 * (src/toolbox/windows.c); these functions draw only inside a window's
 * content area. A content function gets the window's outer rectangle `r`
 * (content outset by 6 px, and 21 px at the top) and draws inside
 * window_content(r), clipped by the caller to what needs updating. */
#pragma once
#include "gfx/gfx.h"
#include "toolbox/theme.h"

#define C_BLACK      0x000000
#define C_WHITE      0xffffff
#define C_SHADOW     0x555555
#define C_ERROR      0xcc2222

#define MENU_H   20
#define TITLE_H  19

enum win_kind { WIN_NONE, WIN_ABOUT, WIN_HELP, WIN_VOLUME, WIN_CPU, WIN_DEMO,
                WIN_FILES, WIN_TEXT, WIN_PICTURE, WIN_DESKSET, WIN_QD,
                WIN_KEYBOARD, WIN_DATETIME, WIN_APPEARANCE, WIN_SOUND, WIN_NETWORK,
                WIN_WIFI, WIN_LAUNCHER, WIN_CHOOSER, WIN_DRAWER, WIN_SHARING, WIN_FORCE,
                WIN_UPDATE, WIN_SAVER, WIN_BLUETOOTH, WIN_PADS, WIN_FOUND, WIN_ANYTHING, WIN_LAST = WIN_ANYTHING };

/* Erase a window's content area to white (the title is the Window
 * Manager's: see SetWTitle). */
void draw_window_frame(rect_t r, const char *title);
void draw_panel_frame(rect_t r, const char *title);   /* the same, in the grey of a control panel */
rect_t window_content(rect_t r);

struct icon32;
/* files.c: file browser and viewers. Clicks return the window to show
 * (viewer_click_picture: WIN_DESKSET when the desktop picture changed). */
void files_open(const char *path);            /* e.g. "/NINEBOOT" */
void files_reread(void);                     /* the same folder again, from the card */
void files_draw(rect_t r);
/* A click selects; a double-click (within GetDblTime of the last, on the
 * same item) opens. Returns the window to show (WIN_TEXT for a text file). */
enum win_kind files_click(rect_t r, int x, int y, uint32_t when);
enum win_kind files_open_selection(void);      /* File > Open */
enum win_kind files_peek(void);                /* the space bar (0.94): the viewer to show, or WIN_NONE */
int files_open_path(const char *path, enum win_kind *kind);   /* as a double-click (Apple events, 8k) */
enum files_view { FILES_ICONS, FILES_LIST };
enum files_sort { SORT_NAME, SORT_DATE, SORT_SIZE, SORT_KIND };   /* saved in settings.txt */
enum files_sort files_get_sort(void);
void files_set_sort(enum files_sort by);
void files_arrange(enum files_sort by);          /* and every icon into line */
/* Keys (R1d): an arrow (0 left, 1 right, 2 up, 3 down) moves the
 * selection; typed letters select the first item whose name starts
 * with them, or the one after; Command-Up opens the enclosing folder. */
void files_arrow(rect_t r, int dir);
void files_type(rect_t r, char c, uint32_t when);
bool files_typing(uint32_t when);        /* a name is being typed: a space belongs to it */
bool files_enclosing(void);
enum files_view files_get_view(void);
void files_set_view(enum files_view v);        /* saved in settings.txt */
int files_new_folder(const char *name);       /* 0 or a vfs error */
/* Scrolling, by rows (files) or lines (text): the shell's scroll bars. */
rect_t files_scroll_rect(rect_t r);
void files_scroll_info(rect_t r, int *top, int *max_top, int *page);
void files_set_top(int top);
rect_t viewer_scroll_rect(rect_t r);
void viewer_scroll_info(rect_t r, int *top, int *max_top, int *page);
void viewer_set_line(int line);
const char *files_title(void);
/* The desktop database learned something: true if the window's icons changed. */
bool files_desktop_changed(void);
/* After a click on an item: may it be dragged (the selection, under the
 * mouse)? Then files_drag follows the mouse (dx, dy: local to global),
 * moving the icon or, dropped on a folder, the file. */
bool files_can_drag(rect_t r, int x, int y);
enum win_kind files_drag(rect_t r, int x, int y, int dx, int dy);
void files_clean_up(rect_t r);
/* Drops from programs (0.62): the folder at (x, y) in the window - a
 * folder's or volume's icon, else the window's own folder - or false;
 * the files at these paths moved (or, from another volume, copied) into
 * dir; and text saved there as a text clipping (a 'TEXT' document) named
 * `name` ("Clipping" if empty). */
bool files_folder_at(rect_t r, int x, int y, char *dir, int cap);
bool files_help_at(rect_t r, int x, int y, char *out, int cap);  /* balloon text */
bool files_drop_box(rect_t r, int x, int y, rect_t *box);
void files_take(rect_t r, const char *dir, char (*paths)[256], int n);
void files_clipping(const char *dir, const uint8_t *text, uint32_t len, const char *name);
/* What a drop at global (gx, gy) lands on: the desktop's card or Bin
 * icon (not covered by a window), or nothing. */
enum { DROP_NONE, DROP_VOLUME, DROP_BIN, DROP_DESKTOP, DROP_DRAWER };   /* _DRAWER (0.86): the bottom edge */
/* Items on the desktop are kept in this folder at the top of the boot
 * card, as a Mac's Finder keeps them in its Desktop Folder (0.69). */
#define DESKTOP_FOLDER "Desktop Folder"
/* What a drag ends on at (gx, gy): a volume's desktop icon (its top
 * folder in dir), the Bin, the desktop itself or a folder on it
 * (DROP_DESKTOP: the folder in dir), or nothing. */
int desktop_drop_target(int gx, int gy, char *dir, int cap);

/* Alerts the Files window puts up ('ALRT' resources in tools/mkrom.py). */
#define FINDER_ID (-16300)       /* the Finder's alerts and dialogs (tools/mkrom.py) */
enum { ALRT_REPLACE = FINDER_ID + 3, ALRT_EMPTY_BIN = FINDER_ID + 4 };

/* The Bin: a hidden ".Bin" folder on each writable FAT volume. */
int files_bin_count(void);                /* items in all the Bins */
void files_bin_changed(void);             /* count again (volumes came or went) */
bool files_showing_bin(void);
void files_volumes_changed(void);
void files_open_bin(void);                /* the boot card's Bin, in the Files window */
void files_move_to_bin(void);             /* the selection */
void files_bin_paths(char (*paths)[256], int n);   /* these files, from a program's drag (0.68) */
struct vfs_dirent;
bool files_icon_for(const char *path, const struct vfs_dirent *d, struct icon32 *out);  /* the desktop's items */
/* Where a name too wide for `w` breaks in two: where the second line begins (0: it fits), and the first line. */
int files_name_break(const char *name, char *first, int cap, int w);
const char *files_shown_name(const struct vfs_dirent *d);   /* a name as the Finder shows it: no ".hqx", ".bin", ".as" */
void files_put_away(void);                /* the selection in a Bin: back where it came from */
int files_empty_bin(void);                /* 0 or the first error */
bool files_selected_box(rect_t r, rect_t *box);    /* the selected icon, in the window */
bool files_has_selection(void);           /* one or more items (R1d: any number) */
void files_select_all(void);              /* Edit > Select All */
/* Dragging a selection rectangle from an empty place: begin (false if
 * (x, y) is on an item), follow the mouse (extend: Shift held), end. */
bool files_marquee_begin(rect_t r, int x, int y);
void files_marquee_to(rect_t r, int x, int y, bool extend);
void files_marquee_end(void);
void files_click_up(void);                /* the mouse came up without a drag */
void files_duplicate(rect_t r);           /* File > Duplicate */
/* Edit > Cut, Copy, Paste of items in a Files window (0.72) */
void files_copy_items(bool cut);
void files_paste(rect_t r);
bool files_can_paste(void);
const char *files_undo_name(void);         /* Edit > Undo (0.86): "Undo Move", or NULL */
bool files_changed_outside(void);          /* sharing put something in the shown folder: read it again */
void files_undo(void);                     /* undo, or redo what was undone */
bool files_take_alert(char *out, int cap, bool *mild);   /* what went wrong, once: to be put in an alert */
bool files_info_set(const char *path);     /* Get Info: the item it is about */
bool files_info_selection(void);
const char *files_info_title(void);
void files_info_draw(rect_t r);
int files_selection_label(void);           /* Label menu (0.72): 0-7, -1 mixed/none */
void files_set_label(int lab);
void files_make_alias(void);
void files_recent_setup(void);
void files_recent_clear(void);
int files_write_alias(const char *at, const char *target);
/* launcher.c: the Launcher window (0.72; docs/DESKTOP.md) */
void launcher_setup(void);                 /* start-up: its folder, made if missing */
void launcher_rescan(void);
void launcher_draw(rect_t r);
int launcher_hit(rect_t r, int x, int y);  /* a button, or -1 */
void launcher_press(int i);                /* drawn pressed (-1: none) */
const char *launcher_path(int i);
const char *launcher_name(int i);          /* NULL: no more */
bool files_took_folder(void);
void files_set_spring_shown(void (*fn)(void));   /* redraws the Files window during a drag */             /* did the last files_open_path show a folder? (clears) */            /* Recent Items (0.72): its folder and Indigo menu alias */              /* File > Make Alias (0.72; docs/DESKTOP.md) */
/* File > Find (text) and Find Again (NULL): show the next item whose name
 * holds the text, in its folder; false if there is none */
bool files_find(rect_t r, const char *text);
const char *files_find_text(void);
void files_find_all(const char *text, bool (*each)(const char *path));
bool files_about(const char *path, struct icon32 *icon, char *kind, size_t cap);
void files_show(rect_t r, const char *path);

/* anypanel.c: Find Anything (2.0). key and click: 1 draw again, 2 open the one chosen, 3 show where it is, 4 close */
enum { ANY_DO_SLEEP = 1, ANY_DO_RESTART, ANY_DO_SHUTDOWN, ANY_DO_BIN, ANY_DO_FOLDER, ANY_DO_ABOUT, ANY_DO_HELP, ANY_DO_RESCUE, ANY_DO_REPORTS };
struct any_hit;
void anypanel_opening(void);
bool anypanel_changed(void);
const struct any_hit *anypanel_chosen(void);
const char *anypanel_text(void);
void anypanel_draw(rect_t r);
int anypanel_key(int ch, bool command);
int anypanel_click(rect_t r, int x, int y);
bool anypanel_wheel(int by);
/* findpanel.c: what Find found (1.8). click and key: 1 draw it again, 2 open the one chosen, 3 show it in its folder */
int findpanel_look(const char *text);
const char *findpanel_path(void);
void findpanel_draw(rect_t r);
int findpanel_click(rect_t r, int x, int y, bool twice);
int findpanel_key(int ch);
bool findpanel_wheel(int by);
bool files_is_alias(const struct vfs_dirent *d);
bool files_alias_target(const char *path, char *out, int cap);

/* Renaming in place (the Files window's port must be the current port for
 * the key, click and idle calls). */
bool files_renaming(void);
bool files_rename_begin(void);            /* Return: start, or finish */
void files_rename_end(bool keep);
bool files_rename_key(uint8_t c);         /* true: redraw */
bool files_rename_click(int x, int y, bool shift);
bool files_rename_idle(uint32_t now);           /* View > Clean Up */
void viewer_draw_text(rect_t r);
void viewer_draw_picture(rect_t r);
enum win_kind viewer_click_picture(rect_t r, int x, int y);
void viewer_close(void);
const char *viewer_title(void);              /* leaf name of the open file */

/* panel.c: desktop appearance and the Desktop Settings control panel. */
void appearance_load(void);
void appearance_load_picture(void);                  /* after the boot volume mounts */
void appearance_draw(rect_t r);              /* desktop background */
bool appearance_set_picture(const char *path, const char **msg);
#define DESKTOP_PICTURES "ninefold/Desktop Pictures"   /* on the boot volume */
bool appearance_theme_picture(const char *name);  /* <DESKTOP_PICTURES>/<name>.jpg; true: changed */
void appearance_theme_picture_now(const char *name);  /* the same, and settings.txt is left alone */
void appearance_bar(int x, int w);            /* the menu bar as it is without anything on it */
void appearance_glass(void);                 /* qd_glass for the look, if it has changed */
const char *appearance_picture(void);             /* the picture shown, or "" */
#define PANEL_MODES 5                              /* none, tile, centre, fill, living */
void appearance_small(bool living, uint32_t *px, int w, int h);  /* what the Living Desktop, or the pattern, looks like now */
bool appearance_living(void);                     /* the Living Desktop is on (1.4) */
rect_t panel_weather_rect(rect_t r);              /* its Weather button */
void panel_draw(rect_t r);
bool panel_click(rect_t r, int x, int y);    /* true: desktop needs redraw */
/* The picture-mode radio buttons (controls made by the shell). */
rect_t panel_size_rect(rect_t r);            /* the screen size's pop-up menu */
int panel_sizes(void);
int panel_size(void);
const char *panel_size_name(int i, char *b, int cap);
void panel_set_size(int i);
/* The refresh rate: the signal to the display (1.7.2). A new one is on trial at the next start. */
rect_t panel_rate_rect(rect_t r);
int panel_rates(void);
int panel_rate(void);                       /* -1: something else */
const char *panel_rate_name(int i, char *b, int cap);
void panel_set_rate(int i);
enum { TRIAL_NONE, TRIAL_ASK, TRIAL_BACK };
int panel_trial(void);                      /* at start-up. TRIAL_BACK: nobody saw it, it was put back; restart */
bool panel_trial_over(bool keep);           /* false: put back; restart */
rect_t panel_radio_rect(rect_t r, int i);
const char *panel_mode_label(int i);
int panel_mode(void);
bool panel_mode_enabled(int i);
bool panel_set_mode(int i);                  /* true: changed (desktop needs redraw) */

/* ctlpanels.c: the Keyboard and Date & Time control panels. */
void kbdpanel_draw(rect_t r);
bool kbdpanel_click(rect_t r, int x, int y);         /* true: redraw */
bool kbdpanel_key(uint8_t ch);                       /* true: redraw */
void datepanel_draw(rect_t r);
bool datepanel_click(rect_t r, int x, int y, bool *redraw);   /* true: the menu bar changed */
bool datepanel_key(uint8_t ch, uint8_t code, bool *menubar);  /* true: redraw */
rect_t datepanel_zone(rect_t r);                    /* the time zone pop-up */
bool datepanel_live(void);                           /* showing the running clock */
void soundpanel_chime(void);                         /* the start-up chime (1.8), unless it is off */
void appearpanel_draw(rect_t r);
bool appearpanel_idle(void);                         /* one more picture was made small: draw it again */
bool appearpanel_click(rect_t r, int x, int y);      /* true: everything needs redrawing */
void soundpanel_draw(rect_t r);
int soundpanel_volume(void);               /* percent (0.72: the Control Strip) */
void soundpanel_set_volume(int pct);
void appearpanel_choose(int theme);
bool appearpanel_sun(void);                          /* Porcelain by day, Nocturne by night: true: it changed */
const uint32_t *appearpanel_view(int i);        /* 88 x 60 */
rect_t appearpanel_font_rect(rect_t r);              /* its pop-up menu */
void appearpanel_font(int i);
void forcequit_opening(void);              /* Force Quit (0.994) */
void forcequit_draw(rect_t r);
bool forcequit_click(rect_t r, int x, int y);
bool forcequit_key(int ch);
bool forcequit_changed(void);
void chooser_draw(rect_t r);               /* the Chooser (0.72): paper and where PDFs go */
bool chooser_click(rect_t r, int x, int y);
bool soundpanel_click(rect_t r, int x, int y);       /* true: redraw */
void sharing_load(void);                             /* settings to the server (0.86) */
void sharepanel_draw(rect_t r);
bool sharepanel_click(rect_t r, int x, int y);
bool sharepanel_changed(void);
void sharepanel_toggle(void);                        /* on or off (0.991: the Control Strip) */
bool kbdpanel_choose(const char *layout);            /* true: chosen and saved */
void netpanel_draw(rect_t r);
rect_t netpanel_how_rect(rect_t r);                  /* its pop-up menu */
bool netpanel_manual(void);
void netpanel_set_manual(bool on);
bool netpanel_click(rect_t r, int x, int y);         /* true: redraw */
bool netpanel_key(uint8_t ch);                       /* true: redraw */
bool netpanel_changed(void);                         /* what it shows changed */
/* What the control panels share. */
void panel_slider(rect_t s, int value, bool enabled);        /* value 0 to 100 */
int panel_slider_value(rect_t s, int x);
void panel_status(rect_t c, const char *msg, bool err);      /* the line at the foot */
void btpanel_draw(rect_t r);
bool btpanel_click(rect_t r, int x, int y, bool twice);
bool btpanel_key(uint8_t ch);
bool btpanel_changed(void);
bool btpanel_offer(char *t, size_t n);               /* the Control Strip's line about it, if there is one */
void btpanel_offered(void);                          /* and what that does */
void wifipanel_draw(rect_t r);
bool wifipanel_click(rect_t r, int x, int y);        /* true: redraw */
bool wifipanel_key(uint8_t ch);                      /* true: redraw */
bool wifipanel_changed(void);                        /* what it shows changed */
void prefs_load(void);                               /* theme, text, sound from settings.txt */
/* desktop.c: the time as the menu bar shows it ("Wed 2:05 PM" or "14:05"). */
void clock_text(uint32_t secs, char *buf, size_t n, bool weekday);

/* qddemo.c: Special > QuickDraw Demo, drawn through QuickDraw into the
 * current port (the demo window, during its update). */
void qddemo_draw(void);

/* updatepanel.c: Software Update. The last two are for the desktop to do, after asking. */
enum update_act { UPDATE_ACT_NONE, UPDATE_ACT_DRAW, UPDATE_ACT_RESTART, UPDATE_ACT_SWITCH };
void updatepanel_opening(void);
bool updatepanel_changed(void);
void updatepanel_draw(rect_t r);
enum update_act updatepanel_click(rect_t r, int x, int y);
enum update_act updatepanel_key(int ch);

/* switcher.c: what is open, in a row, while Command and Tab say so (2.3) */
void switcher_idle(void);
bool switcher_on(void);
