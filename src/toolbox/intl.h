#pragma once
/*
 * International Utilities (Pack6) and the Script Manager's common calls,
 * for Roman text only - original code, written from their descriptions in
 * Inside Macintosh: Text and Inside Macintosh volume I ("International
 * Utilities Package"). No Apple code or resources.
 *
 * The 'itl0' (numbers, short dates, times) and 'itl1' (long dates) tables
 * are Ninefold's own, for the United States conventions, built in the
 * documented record layouts (Intl0Rec, 32 bytes; Intl1Rec, 332 bytes)
 * unless a resource file the program can see has its own. Strings are
 * Mac Roman. Pointers are native pointers into guest memory.
 */
#include "toolbox/memory.h"

/* Intl0Rec offsets */
enum {
    i0DecimalPt = 0, i0ThousSep = 1, i0ListSep = 2, i0CurrSym = 3, i0CurrFmt = 6, i0DateOrder = 7,
    i0ShrtDateFmt = 8, i0DateSep = 9, i0TimeCycle = 10, i0TimeFmt = 11, i0MornStr = 12, i0EveStr = 16,
    i0TimeSep = 20, i0TimeSuff = 21, i0MetricSys = 29, i0Vers = 30, INTL0_SIZE = 32,
};
/* Intl1Rec offsets */
enum {
    i1Days = 0, i1Months = 112, i1SuppressDay = 304, i1LngDateFmt = 305, i1DayLeading0 = 306,
    i1AbbrLen = 307, i1St0 = 308, i1Vers = 328, i1LocalRtn = 330, INTL1_SIZE = 332,
};
enum { shortDate = 0, longDate = 1, abbrevDate = 2 };

/* The 'itl0' / 'itl1' handle a program sees (a resource, or Ninefold's
 * own); other numbers: 0. */
Handle GetIntlResource(int16_t id);
void SetIntlResource(int16_t refNum, int16_t id, Handle h);      /* only remembers it */
bool IsMetric(void);

/* Seconds since 1904 as text, into a Pascal string (at most 255). itl:
 * an 'itl0' (short dates, times) or 'itl1' (long dates) handle, or 0 for
 * the current one. */
void IUDatePString(uint32_t secs, int16_t form, uint8_t *out, Handle itl);
void IUTimePString(uint32_t secs, bool wantSeconds, uint8_t *out, Handle itl);

/* Sorting order: -1, 0, 1. Letters sort by their base letter, ignoring
 * case and diacritical marks, with ligatures as their letters (Æ as AE);
 * ties are broken by case (upper first), then marks (none first), then
 * the character codes. */
int16_t IUMagString(const uint8_t *a, const uint8_t *b, int16_t la, int16_t lb);
/* Equality: 0 if the strings are the same once ligatures are spelled
 * out, 1 if not (case and marks count). */
int16_t IUMagIDString(const uint8_t *a, const uint8_t *b, int16_t la, int16_t lb);

/* ---- Script Manager: one script, Roman (smRoman = 0) ---- */
enum { smRoman = 0 };
int16_t sm_char_type(const uint8_t *text, int16_t offset);
int32_t sm_get_manager_variable(int16_t verb);
int32_t sm_get_script_variable(int16_t script, int16_t verb);
/* Pixel2Char / Char2Pixel in the current port's font (slop: extra pixels, ignored) */
int16_t sm_pixel_to_char(const uint8_t *text, int16_t len, int16_t pixels, bool *leading);
int16_t sm_char_to_pixel(const uint8_t *text, int16_t len, int16_t offset);
/* TruncText: shortens text[0..*len) to fit `width` pixels with an
 * ellipsis at its end (where 0) or in its middle (where 1); returns
 * 0 (fits), 1 (truncated) or -1 (not even the ellipsis fits). */
int16_t sm_trunc_text(int16_t width, uint8_t *text, int16_t *len, int16_t where);
