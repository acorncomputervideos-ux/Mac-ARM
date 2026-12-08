#pragma once
/*
 * Scrap Manager - the desk scrap (the Clipboard), original code written
 * from its description in Inside Macintosh: More Macintosh Toolbox,
 * chapter 2.
 *
 * One desk scrap for every application, native or 68k: a handle in the
 * system zone holding entries of type (4 bytes), length (4) and data,
 * each padded to an even length. ScrapStuff, the record InfoScrap returns,
 * is kept in low memory at its documented address ($960), so programs
 * that read ScrapCount or ScrapHandle there see the right values. The
 * scrap is always in memory: LoadScrap and UnloadScrap do nothing (there
 * is no Clipboard file).
 */
#include "toolbox/mactypes.h"

enum { noScrapErr = -100, noTypeErr = -102 };

/* ScrapStuff in low memory: scrapSize, scrapHandle, scrapCount, scrapState, scrapName */
#define SCRAP_INFO 0x960u

int32_t ZeroScrap(void);
int32_t PutScrap(int32_t length, OSType type, Ptr source);     /* source: a guest address */
int32_t GetScrap(Handle dest, OSType type, uint32_t *offset);  /* dest may be 0: only the length */
int32_t LoadScrap(void);
int32_t UnloadScrap(void);
Ptr InfoScrap(void);                                          /* the address of ScrapStuff */

/* Native helpers: put text on the scrap (ZeroScrap + PutScrap 'TEXT'),
 * and how much text it holds (-1: none). */
int32_t scrap_put_text(const void *text, int32_t len);
int32_t scrap_text_length(void);
