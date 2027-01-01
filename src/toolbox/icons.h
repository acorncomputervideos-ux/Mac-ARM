#pragma once
/*
 * Icons (part of the Icon Utilities) and the Finder's bundle lookup.
 *
 * Original implementation from the published formats: "Inside Macintosh:
 * More Macintosh Toolbox", chapter 5 (Icon Utilities: icon families,
 * 'ICN#', 'icl4', 'icl8'), and "Inside Macintosh: Macintosh Toolbox
 * Essentials", chapter 7 (Finder Interface: 'BNDL', 'FREF', custom icons).
 * The colours of 'icl4' and 'icl8' are the Mac's standard 4-bit and 8-bit
 * colour tables, as published in "Inside Macintosh: Imaging With
 * QuickDraw" (the 8-bit one is a 6x6x6 colour cube plus ramps, computed
 * here). No Apple code or artwork.
 *
 * An icon family is the resources of one ID: 'ICN#' (black-and-white
 * icon and its mask; needed), 'icl4' (16 colours), 'icl8' (256 colours),
 * and, as Mac OS 8.5's Icon Services added them, 'il32' (32-bit colour,
 * each plane run-length compressed) with 'l8mk' (an 8-bit mask: soft
 * edges and shadows). The format of 'il32' is the one icns files use
 * (publicly documented; our decoder is original).
 */
#include "toolbox/resource.h"

#define ICON_SIZE 32
#define ICON_CLEAR 0xff000000u           /* a transparent pixel (qd_blit_native keyed) */

/* A 32x32 icon as native pixels 0xTTRRGGBB: TT is the transparency, 0 for
 * opaque, 255 (ICON_CLEAR) where the mask is clear, in between for soft
 * edges and shadows. Colours are not premultiplied. */
struct icon32 {
    uint32_t px[ICON_SIZE * ICON_SIZE];
    /* The family's own 16x16 image (0.75), in the same pixel format, if it
     * has one ('is32' with 's8mk', else 'ics8' or 'ics4' with 'ics#'):
     * list views and small icons use it in place of the large one halved. */
    uint32_t sm[16 * 16];
    bool has_sm;
    /* What the large icons go by (2.0; ui/bigicon.h): */
    uint32_t hash;              /* FNV-1a of px as it came from its family */
    uint32_t label;             /* the label's colour, and 1 (coloured) or 2 (tinted) in the top byte */
    bool app, alias;            /* a program's; with the arrow */
};

/* Standard icon IDs (Icons.h) used for the built-in generic icons. */
enum {
    kGenericDocumentIconResource = -4000,
    kGenericFolderIconResource = -3999,
    kGenericApplicationIconResource = -3996,
    kGenericHardDiskIconResource = -3995,
    kCustomIconResource = -16455,        /* a file's own icon, with kHasCustomIcon */
};
#define kHasCustomIcon 0x0400            /* Finder flag */

uint32_t icon_clut8(uint8_t i);          /* 0x00RRGGBB */
uint32_t icon_clut4(uint8_t i);

/* Decode a family from its resource bytes (any may be NULL; ICN# is
 * needed for the mask). The deepest available image is used. */
bool icon_decode(const uint8_t *icn, Size icn_len, const uint8_t *icl4, Size icl4_len,
                 const uint8_t *icl8, Size icl8_len, struct icon32 *out);

/* Decode a 32-bit image ('il32') and its mask ('l8mk'). */
bool icon_decode32(const uint8_t *il32, Size il32_len, const uint8_t *l8mk, Size l8mk_len, struct icon32 *out);

/* Decode the small images of a family (16x16) the same ways; out has
 * 256 pixels. */
bool icon_decode_small(const uint8_t *ics, Size ics_len, const uint8_t *ics4, Size ics4_len,
                       const uint8_t *ics8, Size ics8_len, uint32_t *out);
bool icon_decode32_small(const uint8_t *is32, Size is32_len, const uint8_t *s8mk, Size s8mk_len, uint32_t *out);

/* A pixel of an icon laid over `under` (0x00RRGGBB). */
static inline uint32_t icon_over(uint32_t px, uint32_t under)
{
    uint32_t t = px >> 24, out = 0;
    if (t == 0)
        return px & 0xffffff;
    if (t == 255)
        return under & 0xffffff;
    for (int s = 0; s < 24; s += 8)
        out |= ((((px >> s) & 0xff) * (255 - t) + ((under >> s) & 0xff) * t + 127) / 255) << s;
    return out;
}

/* The icon at half size (16x16, `out` in the same pixel format): the
 * family's own small image if it has one, else each pixel the average of
 * four, by their opacity. */
void icon_half(const struct icon32 *ic, uint32_t out[16 * 16], bool darken);

/* Load family `id`: from the current resource file only (one_deep), or
 * along the resource chain; its small image too, if it has one. */
bool icon_get_family(int16_t id, bool one_deep, struct icon32 *out);

/* The icon family the current resource file's bundle ('BNDL' and 'FREF')
 * gives files of `type`; 0 if none. *signature (if not NULL) receives the
 * bundle's owner signature (the application's creator code), or 0. */
int16_t icon_bundle_id(uint32_t type, uint32_t *signature);

/* All of the bundle's file types (from its 'FREF's, at most `max`) and the
 * icon family each gets (0: none); returns how many. */
int icon_bundle_map(uint32_t *signature, uint32_t *types, int16_t *ids, int max);

/* The Finder's look for a selected icon: darkened. */
void icon_darken(struct icon32 *ic);
/* A Finder label's look (0.72): the icon's colours multiplied by a light
 * shade of `rgb` (0x00RRGGBB), so its outlines stay dark. */
void icon_dye(uint32_t *px, int n, uint32_t rgb, bool all);   /* icon_colour's (all) or icon_tint's work on n pixels */
void icon_tint(struct icon32 *ic, uint32_t rgb);
void icon_colour(struct icon32 *ic, uint32_t rgb);      /* one colour, lights and shades kept */
