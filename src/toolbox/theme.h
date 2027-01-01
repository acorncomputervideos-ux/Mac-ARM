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
    LOOK_GLASS,             /* gel and glass over fine stripes, everything round and soft (1.3) */
    LOOK_SLAB,              /* a workstation: heavy square edges, black titles */
    LOOK_DRESS,             /* dressed (1.2): Glass, with title bars of a cloth of their own; struct dress says how */
    LOOK_PORCELAIN,         /* clean and quiet: soft shades, round corners, one strong colour (2.0); night: the same after dark */
};

/* What the title bars of a dressed theme are made of */
enum theme_cloth { CLOTH_SATIN, CLOTH_DECO, CLOTH_NEON, CLOTH_GRAIN, CLOTH_STRIPES, CLOTH_PETALS, CLOTH_RIBBON };

struct shade { uint32_t top, foot; };
struct dress {
    enum theme_cloth cloth;
    struct shade title;     /* the bar itself, */
    uint32_t motif;         /* what is drawn on it, */
    uint32_t ink;           /* its words, */
    uint32_t line, trim;    /* round the window; under its title */
    struct shade bar;       /* the menu bar */
    uint32_t bar_ink;
    struct shade chosen;    /* the menu item under the pointer */
    uint32_t gel;           /* the default button, ticks, the scroll bar's thumb */
    uint32_t bead;          /* the window's own little buttons */
    bool ears;              /* a cat's, on top of the window */
};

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
    bool night;                                 /* seen the other way round: qd_night */
};

#define THEME_GLASS_BLUE 0x2f6fd4        /* what is chosen in Glass itself, whose window buttons differ in colour */
extern struct theme ui_theme;            /* the current theme's colours */

int theme_count(void);
const struct theme *theme_at(int i);
int theme_index(void);                   /* the current theme */
bool theme_choose(const char *name);     /* false: no such theme (nothing changes) */

#define LOOK        (ui_theme.look)
/* no raised edges: a line round a thing is all there is */
static inline bool theme_flat(void) { return LOOK == LOOK_SEVEN || LOOK == LOOK_MONO || LOOK == LOOK_GLASS || LOOK == LOOK_DRESS || LOOK == LOOK_PORCELAIN; }
static inline uint32_t theme_mix(uint32_t a, uint32_t b, int t)        /* t: 0 is a, 256 is b */
{
    uint32_t v = 0;
    for (int s = 0; s < 24; s += 8)
        v |= (uint32_t)((int)(a >> s & 255) + ((int)(b >> s & 255) - (int)(a >> s & 255)) * t / 256) << s;
    return v;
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

/* Dressed themes */
static inline struct shade theme_flatshade(uint32_t c) { return (struct shade){ c, c }; }
#define DRESS       (ui_theme.dress)
/* how round the upper corners of a window are */
#define WINDOW_ROUND (PORCELAIN ? 10 : ROUNDED ? 8 : 0)
/* gel: coloured, and clear; the lines round them; the words on them */
#define ROUNDED     (LOOK == LOOK_GLASS || LOOK == LOOK_DRESS || LOOK == LOOK_PORCELAIN)
#define PORCELAIN   (LOOK == LOOK_PORCELAIN)
#define NIGHT       (ui_theme.night)
#define GLASS_TINT  (NIGHT ? 0x1c1446u : 0xffffffu)     /* frosted glass's own colour, and how much of it */
#define GLASS_MORE  (NIGHT ? 176 : 196)
#define GEL         (DRESS ? DRESS->gel : C_FILL)
#define GEL_DEEP    theme_mix(GEL, 0x000000, PORCELAIN ? 60 : 116)
#define GEL_INK     (PORCELAIN ? 0xffffffu : theme_mix(GEL, 0x000000, 206))
#define GEL_WORDS   (PORCELAIN ? 0xffffffu : 0x000000u)     /* on the default button */
#define GEL_CLEAR   (PORCELAIN ? THEME_CLEAR : theme_mix(C_PLAT, 0x9aa0b0, 50))
#define THEME_CLEAR 0xfdfdff                            /* Porcelain's plain buttons: theme_box shades them */
#define GEL_LINE    (PORCELAIN ? 0xc2c4d8u : theme_mix(0x82868e, C_PLAT_DK, 90))
#define GEL_FAINT   theme_mix(C_PLAT_DK, C_PLAT, 130)   /* what cannot be used now */
#define BAR_INK     (NIGHT ? 0xf4f2ffu : LOOK == LOOK_DRESS ? DRESS->bar_ink : 0x000000u)
uint32_t theme_bar(int y, int h);        /* line y of the menu bar, h high, in any theme that shades it */
/* the pixel x, y of a title bar w x h made of d's cloth, with words between tl and tr */
uint32_t theme_cloth_at(const struct dress *d, int x, int y, int w, int h, int tl, int tr);
static inline bool theme_dark(uint32_t c) { return (c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255) < 1280; }
static inline uint32_t theme_shade(struct shade s, int y, int h) { return theme_mix(s.top, s.foot, h > 1 ? y * 256 / (h - 1) : 0); }

/* Smooth shapes (1.3), drawn into the current port. A round-cornered box
 * shaded from top to foot in a line: gloss (of 256) lightens its first
 * row (GLASS: it is made of coloured glass, s.top, instead); lifted: its last row is a
 * hint of a shadow. */
#define GLASS (-1)
#define GLASS_ACROSS (-2)               /* the same, lit from the left: for what stands upright */
int theme_cover(int x, int y, int w, int h, int r);
void theme_box(int l, int t, int r, int b, int radius, struct shade s, uint32_t line, int gloss, bool lifted);
enum theme_mark { MARK_CLOSE, MARK_LESS, MARK_MORE, MARK_UP, MARK_DOWN, MARK_LEFT, MARK_RIGHT, MARK_CHECK, MARK_DOT };
void theme_bead(int x0, int y0, uint32_t rgb, bool lit);              /* Porcelain's window buttons, 13 x 13 */
void theme_glass(int l, int t, int r, int b);                         /* qd_glass as it is, by day (the menu bar) */
void theme_sheen(int l, int t, int r, int b, bool lit);               /* light on glass, at night */
void theme_mark(enum theme_mark m, int x0, int y0, uint32_t rgb);

/* Windows and menus have soft shadows where the screen can show them
 * (src/ui/shadows.c); the two oldest looks keep their hard ones. */
static inline bool theme_soft(void) { return LOOK != LOOK_SEVEN && LOOK != LOOK_MONO; }

#define C_PLAT      (ui_theme.plat)
#define C_PLAT_LT   (ui_theme.plat_lt)
#define C_PLAT_DK   (ui_theme.plat_dk)
#define C_TRACK     (ui_theme.track)
#define C_PRESSED   (ui_theme.pressed)
#define C_HILITE    (ui_theme.hilite)
#define C_FILL      (ui_theme.fill)
#define C_DISABLED  (LOOK == LOOK_SLAB ? 0x6c7078u : 0x9a9a9au)     /* the words of what cannot be used now */
