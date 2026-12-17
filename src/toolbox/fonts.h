#pragma once
/*
 * Font Manager: font families ('FOND') and bitmapped fonts ('NFNT') from
 * the resource chain, and a text renderer for them.
 *
 * Original implementation from the resource formats in "Inside Macintosh:
 * Text", chapter 4. Strings are Mac OS Roman bytes.
 */
#include "toolbox/resource.h"

/* Family numbers (classic values; see tools/mksystem.py for our fonts). */
enum { systemFont = 0, applFont = 1, kFontSans = 3, kFontMono = 4 };

/* Style bits */
enum { normal = 0, bold = 1, italic = 2, underline = 4, outline = 8, shadow = 16, condense = 32, extend = 64 };

void GetFontName(int16_t familyID, uint8_t *name);          /* name: Str255; empty if none */
void GetFNum(const uint8_t *name, int16_t *familyID);        /* 0 if not found */
bool RealFont(int16_t familyID, int16_t size);               /* a strike exists at exactly this size */

/* A resolved font: one NFNT strike (and its 'NGRY' greymap, if the strike
 * has one) plus the style bits drawn synthetically. */
struct fm_font {
    Handle nfnt;
    Handle grey;                 /* anti-aliased glyphs, or 0 */
    int16_t family, size;
    uint8_t style, synth;
};

struct fm_metrics { int ascent, descent, leading, widmax; };

/* Find the best strike for family/size/style (falls back to other sizes,
 * plain style, the application font, then the system font). */
bool fm_get(int16_t family, int16_t size, uint8_t style, struct fm_font *out);
void fm_flush(void);                                          /* after resource files change */

/* The system font choice (Appearance, 0.74): requests for the system font
 * (family 0, which is also what Chicago and Charcoal name) get choice i's
 * family and style instead, for the desktop and for every program, as the
 * Appearance control panel's system font did on Mac OS 8.5 and later.
 * Choice 0 is Ninefold System itself. fm_sysfont_choose fails, changing
 * nothing, if the choice's family isn't installed. */
int fm_sysfont_count(void);
const char *fm_sysfont_name(int i);                           /* as Appearance lists it */
int fm_sysfont_index(void);
bool fm_sysfont_choose(int i);
int fm_sysfont_find(const char *name);                        /* -1 if no choice has it */
void fm_sysfont_font(int i, int16_t *family, uint8_t *style); /* the family and style choice i gives */
void fm_sysfont_raw(bool on);   /* true: family 0 is Ninefold System itself (to show it as a choice) */
void fm_metrics(const struct fm_font *f, struct fm_metrics *m);
int  fm_char_width(const struct fm_font *f, uint8_t c);
int  fm_text_width(const struct fm_font *f, const char *s, int n);   /* n < 0: up to NUL */

/* Draw into a 32-bit pixel buffer. Pixels outside [x0,x1) x [y0,y1) are
 * left alone. Returns the advance width.
 *   FM_SET    pixels of the 1-bit glyphs are set to `pixel`
 *   FM_BLEND  smooth text: `pixel` is blended into the buffer by the glyph
 *             coverage, byte by byte (so any 32-bit channel order works)
 *   FM_COVER  the coverage (0-255) itself is stored, keeping the larger
 *             value where glyphs overlap; `pixel` is ignored
 * Without a greymap, FM_BLEND and FM_COVER draw the 1-bit glyphs at full
 * coverage. */
enum fm_mode { FM_SET, FM_BLEND, FM_COVER };
struct fm_target {
    uint32_t *px;
    int stride;                  /* pixels per row */
    int x0, y0, x1, y1;          /* clip rectangle */
    enum fm_mode mode;
};
/* Smooth (anti-aliased) text where a font has a grey strike: the
 * Appearance control panel turns it off (appearance.smooth). */
extern bool fm_smooth_text;
int fm_draw(const struct fm_font *f, const struct fm_target *t, int x, int baseline,
            const char *s, int n, uint32_t pixel);
