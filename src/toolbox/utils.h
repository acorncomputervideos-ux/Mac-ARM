#pragma once
/*
 * Toolbox Utilities and Operating System Utilities that are not about
 * memory (8e): Munger, string handles, and the calendar. Original code,
 * from Inside Macintosh: Text ("Munger") and Operating System Utilities
 * ("Date and Time Utilities"). No Apple code.
 */
#include "toolbox/memory.h"

/* Search the handle's data from `offset` for ptr1 (len1 bytes) and, if
 * found, replace it with ptr2 (len2 bytes). ptr1 nil: the target is the
 * len1 bytes at offset; len1 < 0: the target is the rest of the data;
 * ptr2 nil: only search. Returns the offset after the replacement, the
 * offset found (ptr2 nil), or a negative number if not found. Pointers
 * are guest addresses. */
int32_t Munger(Handle h, int32_t offset, Ptr ptr1, int32_t len1, Ptr ptr2, int32_t len2);

/* Mathematical utilities (Inside Macintosh: Operating System Utilities).
 * Fixed is a 16.16 fixed-point number in a long. */
int16_t HiWord(int32_t x);
int16_t LoWord(int32_t x);
int32_t FixRatio(int16_t numer, int16_t denom);   /* denom 0: the largest Fixed of numer's sign */
int32_t FixMul(int32_t a, int32_t b);             /* rounded */
int16_t FixRound(int32_t x);                      /* to the nearest integer, halves away from 0 */

/* More of them (12, toolbox/fixmath.c). Fract is a 2.30 fixed-point
 * number in a long; angles are Fixed radians. */
int32_t FracSin(int32_t x);
int32_t FracCos(int32_t x);
int32_t FixATan2(int32_t x, int32_t y);           /* the angle of the point (x, y) */
int32_t FracSqrt(int32_t x);                      /* x unsigned, 0 to 4 */
int32_t FixDiv(int32_t x, int32_t y);
int32_t FracMul(int32_t x, int32_t y);
int32_t FracDiv(int32_t x, int32_t y);
int32_t Long2Fix(int32_t x);
int32_t Fix2Long(int32_t x);
int32_t Fix2Frac(int32_t x);
int32_t Frac2Fix(int32_t x);
bool BitTst(const uint8_t *p, int32_t n);         /* bit 0: the high bit of p[0] */
void BitSet(uint8_t *p, int32_t n);
void BitClr(uint8_t *p, int32_t n);
int32_t BitAnd(int32_t a, int32_t b);
int32_t BitOr(int32_t a, int32_t b);
int32_t BitXor(int32_t a, int32_t b);
int32_t BitNot(int32_t a);
int32_t BitShift(int32_t a, int16_t n);           /* n > 0 left, n < 0 right */
void LongMul(int32_t a, int32_t b, int32_t *hi, uint32_t *lo);
int16_t PtToAngleOf(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t v, int16_t h);

Handle NewString(const uint8_t *pstr);             /* a 'STR '-style handle */
void SetString(Handle h, const uint8_t *pstr);

/* Seconds since midnight, 1 January 1904 (the Mac's clock), and the date
 * they are. dayOfWeek: 1 = Sunday ... 7 = Saturday. */
typedef struct { int16_t year, month, day, hour, minute, second, dayOfWeek; } DateTimeRec;
void SecondsToDate(uint32_t secs, DateTimeRec *d);
uint32_t DateToSeconds(const DateTimeRec *d);
/* The current time (GetDateTime, ReadDateTime, the low-memory Time): the
 * kernel's clock once SetDateTimeSource has named it; a fixed time before. */
void GetDateTime(uint32_t *secs);
void SetDateTime(uint32_t secs);            /* ignored without a source */
void SetDateTimeSource(uint32_t (*get)(void), void (*set)(uint32_t));
