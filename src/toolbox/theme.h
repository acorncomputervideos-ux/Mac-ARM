#pragma once
/*
 * Appearance themes (original; docs/APPEARANCE.md): the colours the
 * Window, Menu, Control and Dialog Managers and the shell draw their
 * platinum-style parts with. One theme is current; the Appearance
 * control panel chooses it and settings.txt keeps it (appearance.theme).
 * Black, white and the colours inside icons do not change.
 */
#include "types.h"

struct theme {
    const char *name;
    uint32_t plat;          /* menu bar, menus, window frames, buttons */
    uint32_t plat_lt;       /* lighter: bars at the foot of panels */
    uint32_t plat_dk;       /* the shaded edge of a bevel */
    uint32_t track;         /* a scroll bar's track; a pressed check box */
    uint32_t pressed;       /* a pressed button */
    uint32_t hilite;        /* the chosen menu item, selected icons and rows */
    uint32_t fill;          /* progress bars */
    uint32_t text_hilite;   /* selected text in TextEdit */
    const char *picture;    /* its desktop picture: ninefold/Desktop Pictures/<picture>.jpg */
};

extern struct theme ui_theme;            /* the current theme's colours */

int theme_count(void);
const struct theme *theme_at(int i);
int theme_index(void);                   /* the current theme */
bool theme_choose(const char *name);     /* false: no such theme (nothing changes) */

#define C_PLAT      (ui_theme.plat)
#define C_PLAT_LT   (ui_theme.plat_lt)
#define C_PLAT_DK   (ui_theme.plat_dk)
#define C_TRACK     (ui_theme.track)
#define C_PRESSED   (ui_theme.pressed)
#define C_HILITE    (ui_theme.hilite)
#define C_FILL      (ui_theme.fill)
