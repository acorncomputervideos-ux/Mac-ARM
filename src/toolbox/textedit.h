#pragma once
/*
 * TextEdit - clean-room, after Inside Macintosh: Text, chapter 2
 * (monostyled TextEdit).
 *
 * An edit record is a TERec in a relocatable block in guest memory, in the
 * documented layout, with the text in its own handle (hText). Lines wrap
 * at word boundaries to the destination rectangle unless crOnly is
 * negative. Text is drawn in the font, size and style the port had when
 * TENew was called.
 *
 * Cut and copy put the text in TextEdit's scrap (TEScrpHandle and
 * TEScrpLength in low memory) and on the desk scrap (scrap.h); TEFromScrap
 * and TEToScrap move it between the two.
 *
 * Styled TextEdit (Inside Macintosh: Text, "Styled TextEdit") keeps its
 * style runs in guest memory in the documented layout: in a record made
 * by TEStyleNew, txSize is -1 and the four bytes at txFont hold a handle
 * to a TEStyleRec (its runs, a style table of STElements, a line-height
 * table and the null style). Lines then have their own height and ascent,
 * the largest of the styles on them, unless the program has put a fixed
 * lineHeight (not -1) in the record. The style scrap is an StScrpRec,
 * put on the desk scrap as 'styl' next to the 'TEXT'.
 *
 * Not yet: outline highlighting, and the hook fields (wordBreak, clickLoop,
 * highHook, caretHook are not called).
 */
#include "toolbox/quickdraw.h"

typedef Handle TEHandle;

enum {
    teDestRect = 0, teViewRect = 8, teSelRect = 16, teLineHeight = 24, teFontAscent = 26,
    teSelPoint = 28, teSelStart = 32, teSelEnd = 34, teActive = 36, teWordBreak = 38,
    teClickLoop = 42, teClickTime = 46, teClickLoc = 50, teCaretTime = 52, teCaretState = 56,
    teJust = 58, teLength = 60, teHText = 62, teRecalBack = 66, teRecalLines = 68,
    teClikStuff = 70, teCrOnly = 72, teTxFont = 74, teTxFace = 76, teTxMode = 78, teTxSize = 80,
    teInPort = 82, teHighHook = 86, teCaretHook = 90, teNLines = 94, teLineStarts = 96,
};

/* TEStyleRec, STElement, ScrpSTElement and TextStyle (all as in the
 * Multiversal Interfaces); the style modes for TESetStyle */
enum { tsNRuns = 0, tsNStyles = 2, tsStyleTab = 4, tsLHTab = 8, tsRefCon = 12, tsNullStyle = 16, tsRuns = 20 };
enum { stCount = 0, stHeight = 2, stAscent = 4, stFont = 6, stFace = 8, stSize = 10, stColor = 12, kSTElementSize = 18 };
enum { scrpStartChar = 0, scrpHeight = 4, scrpAscent = 6, scrpFont = 8, scrpFace = 10, scrpSize = 12, scrpColor = 14,
       kScrpSTElementSize = 20 };
enum { doFont = 1, doFace = 2, doSize = 4, doColor = 8, doAll = 15, addSize = 16, doToggle = 32 };
typedef struct { int16_t tsFont; uint8_t tsFace; int16_t tsSize; RGBColor tsColor; } TextStyle;

/* justification */
enum { teFlushDefault = 0, teCenter = 1, teFlushRight = -1, teFlushLeft = -2 };

TEHandle TENew(const Rect *destRect, const Rect *viewRect);
void TEDispose(TEHandle te);
void TESetText(const void *text, int32_t length, TEHandle te);    /* does not redraw */
Handle TEGetText(TEHandle te);
void TECalText(TEHandle te);
void TESetSelect(int32_t start, int32_t end, TEHandle te);
void TEActivate(TEHandle te);
void TEDeactivate(TEHandle te);
void TEIdle(TEHandle te);
void TEKey(uint8_t key, TEHandle te);
void TEClick(Point pt, bool extend, TEHandle te);                /* local coordinates */
void TEUpdate(const Rect *update, TEHandle te);
void TETextBox(const void *text, int32_t length, const Rect *box, int16_t just);
void TEScroll(int16_t dh, int16_t dv, TEHandle te);
void TESetAlignment(int16_t just, TEHandle te);
void TEInsert(const void *text, int32_t length, TEHandle te);
void TEDelete(TEHandle te);
void TECut(TEHandle te);
void TECopy(TEHandle te);
void TEPaste(TEHandle te);
OSErr TEFromScrap(void);
OSErr TEToScrap(void);
Handle TEScrapHandle(void);
int16_t TEGetOffset(Point pt, TEHandle te);
Point TEGetPoint(int16_t offset, TEHandle te);

/* styled TextEdit */
TEHandle TEStyleNew(const Rect *destRect, const Rect *viewRect);
bool TEIsStyled(TEHandle te);
void TESetStyle(int16_t mode, const TextStyle *style, bool redraw, TEHandle te);
void TEReplaceStyle(int16_t mode, const TextStyle *oldStyle, const TextStyle *newStyle, bool redraw, TEHandle te);
void TEGetStyle(int16_t offset, TextStyle *style, int16_t *lineHeight, int16_t *fontAscent, TEHandle te);
bool TEContinuousStyle(int16_t *mode, TextStyle *style, TEHandle te);
int32_t TENumStyles(int32_t rangeStart, int32_t rangeEnd, TEHandle te);
int32_t TEGetHeight(int32_t endLine, int32_t startLine, TEHandle te);
Handle TEGetStyleHandle(TEHandle te);
void TESetStyleHandle(Handle h, TEHandle te);
Handle TEGetStyleScrapHandle(TEHandle te);                      /* a new StScrpHandle, or 0 */
void TEStyleInsert(const void *text, int32_t length, Handle styles, TEHandle te);
void TEUseStyleScrap(int32_t rangeStart, int32_t rangeEnd, Handle styles, bool redraw, TEHandle te);
void TEStylePaste(TEHandle te);
