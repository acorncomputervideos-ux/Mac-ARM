#pragma once
/*
 * Ninefold's built-in applications (original).
 *
 * Until the Process Manager and the 68k/PowerPC engines arrive (milestones
 * 8 and 9), Ninefold's own programs are native C that runs inside the
 * desktop shell, much as desk accessories ran inside the current
 * application on a classic Mac. Each one is a `struct app`: a name for the
 * Apple menu, a window, and a few hooks that the shell calls from its
 * event loop. Apps use the Toolbox exactly as a Mac application would
 * (QuickDraw, TextEdit, the Control and Dialog Managers), so moving them
 * to separate application files later is mostly packaging.
 *
 * The shell (src/ui/desktop.c) owns the event loop and calls:
 *
 *   open      once, when the window is first made (make controls, TE ...)
 *   draw      on an update event; the port is the window's, in local
 *             coordinates, already clipped. Draw everything; the shell
 *             draws the window's controls afterwards.
 *   click     a mouse-down in the content of the front window; the app
 *             finds and tracks its own controls (app_track helps)
 *   key       a key with no command key (cmd-keys go to the menus)
 *   activate  the window came to the front or went behind
 *   idle      every pass of the event loop while the window is open
 *   resized   after zoom or grow: move controls to fit
 *   close     the close box or File > Close; return false to cancel
 *   command   an item of the app's own menu (menu_title/menu_items),
 *             which the shell shows while the app's window is in front
 *   adjust    enable/disable/check items of that menu before it shows
 *   edit      Edit menu: EDIT_UNDO..EDIT_SELECT_ALL; can_edit says
 *             which commands are available now
 *
 * Every hook is optional. All hooks run on the desktop thread with the
 * current port set to the app's window.
 */
#include "toolbox/windows.h"
#include "toolbox/eventmgr.h"
#include "toolbox/menus.h"
#include "toolbox/controls.h"

enum app_flags {
    APP_GROW = 1,           /* the window has a size box */
    APP_PANEL = 2,          /* a control panel: listed with Desktop Settings */
    APP_FAST_IDLE = 8,      /* wants idle ~20 times a second (caret, animation) */
    APP_SCROLLBARS = 16,    /* has scroll bars: the size box draws their edges too */
};

enum edit_cmd { EDIT_UNDO = 1, EDIT_CUT = 3, EDIT_COPY, EDIT_PASTE, EDIT_CLEAR, EDIT_SELECT_ALL };

struct app {
    const char *name;               /* Apple menu item and window title */
    int16_t width, height;          /* content size of a new window */
    int16_t min_w, min_h;           /* smallest size (APP_GROW) */
    int16_t left, top;              /* where the window first opens (0, 0: cascade) */
    uint32_t flags;
    const char *menu_title;         /* the app's own menu, or NULL */
    const char *menu_items;         /* AppendMenu syntax, e.g. "New/N;Open…;(-;Save/S" */

    void (*open)(WindowPtr w);
    void (*draw)(WindowPtr w);
    void (*click)(WindowPtr w, Point local, const EventRecord *e);
    bool (*key)(WindowPtr w, const EventRecord *e);
    void (*activate)(WindowPtr w, bool active);
    void (*idle)(WindowPtr w);
    void (*resized)(WindowPtr w);
    bool (*close)(WindowPtr w);
    void (*command)(WindowPtr w, int item);
    void (*adjust)(WindowPtr w, MenuHandle m);
    void (*edit)(WindowPtr w, int cmd);
    bool (*can_edit)(WindowPtr w, int cmd);
};

/* ---- The app list (apps.c) ------------------------------------------------ */
extern const struct app app_editor, app_calculator, app_clock, app_notepad, app_paint,
    app_datetime, app_mouse, app_keyboard, app_console;

/* Shell glue, called by desktop.c. */
void apps_init(MenuHandle apple);             /* append the apps to the Apple menu */
bool apps_menu_item(int item);                /* an Apple menu item: true if it was an app */
const struct app *app_of(WindowPtr w);        /* NULL: not an app window */
void app_open(const struct app *a);           /* make or show its window, bring it to the front */
WindowPtr app_window(const struct app *a);    /* NULL until opened */
void apps_update(WindowPtr w);
void apps_click(WindowPtr w, const EventRecord *e);
bool apps_key(WindowPtr w, const EventRecord *e);
void apps_activate(WindowPtr w, bool active);
void apps_grow(WindowPtr w, Point where);
void apps_zoomed(WindowPtr w);
bool apps_close(WindowPtr w);                 /* true: the window was closed */
void apps_idle(void);
uint32_t apps_sleep_ticks(void);              /* how long the event loop may sleep */
void apps_sync_menu(void);                    /* show the front app's menu */
bool apps_menu_command(int menu_id, int item);/* true: it was the app's menu */
void apps_adjust_edit(MenuHandle edit);       /* enable the Edit items the front app supports */
bool apps_edit(int item);                     /* true: the front app handled it */
/* After the boot volume mounted: apps read their settings. */
void apps_settings_loaded(void);
/* Before restart or shut down: every app may save; false: cancelled. */
bool apps_quit_all(void);

/* Files: double-clicked text and pictures can open in the editor and in Paint. */
bool editor_open_file(const char *path);      /* false: too big or unreadable */
bool paint_open_file(const char *path);

/* Background work and settings of particular apps. */
void clock_tick(void);                        /* rings the alarm, window open or not */
void clock_settings_loaded(void);
void panels_settings_loaded(void);            /* applies the Mouse and Keyboard settings */

/* ---- Helpers for apps (apphelp.c) ---------------------------------------- */
#define APP_MENU_ID 140                       /* the front app's menu */

void app_inval(WindowPtr w);                  /* redraw the whole content later */
void app_set_title(WindowPtr w, const char *s);
void app_port_rect(WindowPtr w, Rect *r);     /* content in local coordinates */
void app_rgb(uint32_t rrggbb);                /* RGBForeColor from 0xRRGGBB */
void app_rgb_back(uint32_t rrggbb);
Rect app_rect(int l, int t, int r, int b);
void app_text(int h, int v, const char *s);   /* MoveTo + draw, baseline at v */
int app_text_width(const char *s);
void app_text_centered(const Rect *r, int v, const char *s);
void app_bevel(const Rect *r, bool raised);   /* a Platinum bevel just inside r */
/* Save As: ask for a file name ("untitled" to start with). False: cancelled. */
bool app_ask_name(const char *prompt, const char *initial, char *out, int cap);
/* "Save changes to "x" before closing?": 1 save, 2 don't save, 0 cancel. */
int app_ask_save(const char *doc);
void app_alert(const char *msg);              /* a stop alert */
void app_note(const char *msg);               /* a note alert */
/* Where new documents go: /<boot volume>/Documents (made when needed).
 * Writes the folder path to `out`; false if there is no writable volume. */
bool app_documents_folder(char *out, int cap);
const char *app_leaf(const char *path);       /* the name after the last '/' */
/* A click at `local`: the control it hit, once tracked to a release inside
 * it (NULL: none, or released outside). `action` as for TrackControl. */
ControlHandle app_track(WindowPtr w, Point local, ControlActionProcPtr action);
