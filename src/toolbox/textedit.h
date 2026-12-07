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
 * Not yet: styled TextEdit (TEStyleNew), the Scrap Manager (TEFromScrap
 * and TEToScrap do nothing: cut, copy and paste use TextEdit's private
 * scrap), outline highlighting, and the hook fields (wordBreak, clickLoop,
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

/* ---- native ---- */
/* Put text on TextEdit's scrap (Copy in an application without TextEdit). */
void te_set_scrap(const void *text, int32_t len);
