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
