#pragma once
/*
 * Appearance themes (original; docs/APPEARANCE.md): the colours the
 * Window, Menu, Control and Dialog Managers and the shell draw their
 * platinum-style parts with. One theme is current; the Appearance
 * control panel chooses it and settings.txt keeps it (appearance.theme).
 * Black, white and the colours inside icons do not change.
 */
#include "types.h"

/* How the parts are shaped (0.90), beside what colours they have. Every
 * drawing here is Ninefold's own. */
enum theme_look {
    LOOK_PLATINUM,          /* raised grey, wide window borders */
    LOOK_SEVEN,             /* flat white menus and buttons, thin lines, pinstriped titles */
    LOOK_MONO,              /* the same with nothing but black and white */
    LOOK_JELLY,             /* glassy, rounded, shaded */
    LOOK_SLAB,              /* a workstation: heavy square edges, black titles */
    LOOK_DRESS,             /* dressed (1.2): title bars of a cloth of their own, soft buttons; struct dress says how */
};

/* What the title bars of a dressed theme are made of */
enum theme_cloth { CLOTH_PLAIN, CLOTH_FANS, CLOTH_SCAN, CLOTH_GRAIN, CLOTH_BARS, CLOTH_PETALS, CLOTH_STARS, CLOTH_CANE };

struct shade { uint32_t top, foot; };
struct dress {
    enum theme_cloth cloth;
    struct shade title;     /* the bar itself, */
    uint32_t motif;         /* what is drawn on it, */
    uint32_t ink;           /* its words, */
    uint32_t plate;         /* what they stand on (THEME_NONE: nothing) */
    uint32_t line, trim;    /* round the window; under its title */
    struct shade bar;       /* the menu bar */
    uint32_t bar_ink;
    struct shade chosen;    /* the menu item under the pointer */
    struct shade button, first;                 /* buttons, and the default one */
    uint32_t first_ink;
    struct shade thumb;     /* the scroll bar's */
    struct shade box;       /* the window's own little buttons */
    uint32_t box_ink;
    int round;              /* how round the windows' upper corners and the buttons are */
    bool ears;              /* a cat's, on top of the window */
    struct shade desk;      /* the desktop in Appearance's small picture */
};
#define THEME_NONE 0xffffffffu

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
    const char *picture;    /* its desktop picture: ninefold/Desktop Pictures/<picture>.jpg; "=RRGGBB" a colour with the dotted pattern, "#RRGGBB" with the fine checks */
    enum theme_look look;
    const struct dress *dress;                  /* LOOK_DRESS only */
};

extern struct theme ui_theme;            /* the current theme's colours */

int theme_count(void);
const struct theme *theme_at(int i);
int theme_index(void);                   /* the current theme */
bool theme_choose(const char *name);     /* false: no such theme (nothing changes) */

#define LOOK        (ui_theme.look)
/* no raised edges: a line round a thing is all there is */
static inline bool theme_flat(void) { return LOOK == LOOK_SEVEN || LOOK == LOOK_MONO || LOOK == LOOK_JELLY || LOOK == LOOK_DRESS; }
static inline uint32_t theme_mix(uint32_t a, uint32_t b, int t)        /* t: 0 is a, 256 is b */
{
    uint32_t v = 0;
    for (int s = 0; s < 24; s += 8)
        v |= (uint32_t)((int)(a >> s & 255) + ((int)(b >> s & 255) - (int)(a >> s & 255)) * t / 256) << s;
    return v;
}
/* Glass, line y of h: light above, the colour itself below the middle,
 * lighter again at the foot. */
static inline uint32_t theme_glass(uint32_t base, int y, int h)
{
    int t = h > 1 ? y * 256 / (h - 1) : 0;
    return t < 120 ? theme_mix(0xffffff, base, 60 + t * 90 / 120) : theme_mix(base, 0xffffff, (t - 120) * 110 / 136);
}
/* How far line y of a box h high is in from its side, for corners of radius r. */
static inline int theme_round(int y, int h, int r)
{
    int d = y < r ? r - y : y >= h - r ? y - (h - 1 - r) : 0, x = 0;
    if (d <= 0)
        return 0;
    while (x < r && (2 * (r - x) - 1) * (2 * (r - x) - 1) + (2 * d - 1) * (2 * d - 1) > 4 * r * r)
        x++;
    return x;
}

/* A round-cornered glassy box with a line round it, drawn with the
 * caller's own fill(left, top, right, bottom, colour). */
static inline void theme_glass_box(void (*fill)(int, int, int, int, uint32_t), int l, int t, int r, int b, int radius, uint32_t base, uint32_t line)
{
    int h = b - t;
    for (int y = 0; y < h; y++) {
        int out = theme_round(y, h, radius), in = out + 1;
        if (y && theme_round(y - 1, h, radius) > in)
            in = theme_round(y - 1, h, radius);
        if (y < h - 1 && theme_round(y + 1, h, radius) > in)
            in = theme_round(y + 1, h, radius);
        fill(l + out, t + y, r - out, t + y + 1, line);
        if (y && y < h - 1)
            fill(l + in, t + y, r - in, t + y + 1, theme_glass(base, y - 1, h - 2));
    }
}

/* Dressed themes */
#define DRESS       (ui_theme.dress)
#define BAR_INK     (LOOK == LOOK_DRESS ? DRESS->bar_ink : 0x000000u)
uint32_t theme_bar(int y, int h);        /* line y of the menu bar, h high, in any theme that shades it */
/* the pixel x, y of a title bar h high made of t's cloth */
uint32_t theme_cloth_at(const struct dress *d, int x, int y, int h);
static inline uint32_t theme_shade(struct shade s, int y, int h) { return theme_mix(s.top, s.foot, h > 1 ? y * 256 / (h - 1) : 0); }
/* a round-cornered box shaded from its top to its foot, in a line */
static inline void theme_soft_box(void (*fill)(int, int, int, int, uint32_t), int l, int t, int r, int b, int radius, struct shade s, uint32_t line)
{
    int h = b - t;
    for (int y = 0; y < h; y++) {
        int out = theme_round(y, h, radius), in = out + 1;
        if (y && theme_round(y - 1, h, radius) > in)
            in = theme_round(y - 1, h, radius);
        if (y < h - 1 && theme_round(y + 1, h, radius) > in)
            in = theme_round(y + 1, h, radius);
        fill(l + out, t + y, r - out, t + y + 1, line);
        if (y && y < h - 1 && in < r - l - in)
            fill(l + in, t + y, r - in, t + y + 1, theme_shade(s, y - 1, h - 2));
    }
}
static inline struct shade theme_flatshade(uint32_t c) { return (struct shade){ c, c }; }

#define C_PLAT      (ui_theme.plat)
#define C_PLAT_LT   (ui_theme.plat_lt)
#define C_PLAT_DK   (ui_theme.plat_dk)
#define C_TRACK     (ui_theme.track)
#define C_PRESSED   (ui_theme.pressed)
#define C_HILITE    (ui_theme.hilite)
#define C_FILL      (ui_theme.fill)
#define C_DISABLED  (LOOK == LOOK_SLAB ? 0x6c7078u : 0x9a9a9au)     /* the words of what cannot be used now */
