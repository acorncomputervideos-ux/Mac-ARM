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
 * icon and its mask; needed), 'icl4' (16 colours), 'icl8' (256 colours).
 */
#include "toolbox/resource.h"

#define ICON_SIZE 32
#define ICON_CLEAR 0xff000000u           /* a transparent pixel (qd_blit_native keyed) */

/* A 32x32 icon as native pixels; ICON_CLEAR where the mask is clear. */
struct icon32 { uint32_t px[ICON_SIZE * ICON_SIZE]; };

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

/* Load family `id`: from the current resource file only (one_deep), or
 * along the resource chain. */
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
