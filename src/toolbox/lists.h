#pragma once
/*
 * List Manager (Pack0, 8e) - an original implementation written from
 * "Inside Macintosh: More Macintosh Toolbox", chapter 4. No Apple code.
 *
 * A list is a handle to a ListRec in the documented layout (applications
 * read its fields: rView, visible, cellSize, dataBounds, vScroll...).
 * Cells are numbered by Point {v = row, h = column} from dataBounds'
 * top-left. Their data is kept as on the Mac: all of it in the `cells`
 * handle, one after the other in row order, and cellArray holds each
 * cell's offset in it (bit 15 set: selected) and, last, the end; so the
 * data of a list is at most 32767 bytes.
 *
 * The standard list definition (procID 0) draws each cell's data as text
 * in the port's font, indented by `indent`, and highlights selected
 * cells by inverting them. Lists with another procID use the 'LDEF'
 * resource of that ID through lm_hooks (the 68k dispatcher runs 68k
 * code), or the standard one if there is no such resource or hook.
 *
 * Pointers to cell data (Ptr) are guest addresses.
 */
#include "toolbox/controls.h"

typedef Handle ListHandle;
typedef Point Cell;
typedef Rect ListBounds;

/* ListRec field offsets */
enum {
    lrRView = 0, lrPort = 8, lrIndent = 12, lrCellSize = 16, lrVisible = 20, lrVScroll = 28,
    lrHScroll = 32, lrSelFlags = 36, lrLActive = 37, lrLReserved = 38, lrListFlags = 39,
    lrClikTime = 40, lrClikLoc = 44, lrMouseLoc = 48, lrClikLoop = 52, lrLastClick = 56,
    lrRefCon = 60, lrListDefProc = 64, lrUserHandle = 68, lrDataBounds = 72, lrCells = 80,
    lrMaxIndex = 84, lrCellArray = 86,
};
/* selFlags */
enum { lOnlyOne = 0x80, lExtendDrag = 0x40, lNoDisjoint = 0x20, lNoExtend = 0x10, lNoRect = 0x08,
       lUseSense = 0x04, lNoNilHilite = 0x02 };
/* listFlags */
enum { lDoHAutoscroll = 1, lDoVAutoscroll = 2, lDrawingModeOff = 8 };
/* list definition messages */
enum { lInitMsg = 0, lDrawMsg = 1, lHiliteMsg = 2, lCloseMsg = 3 };

ListHandle LNew(const Rect *rView, const ListBounds *dataBounds, Point cSize, int16_t theProc,
                WindowPtr theWindow, bool drawIt, bool hasGrow, bool scrollHoriz, bool scrollVert);
void LDispose(ListHandle lh);
int16_t LAddColumn(int16_t count, int16_t colNum, ListHandle lh);
int16_t LAddRow(int16_t count, int16_t rowNum, ListHandle lh);
void LDelColumn(int16_t count, int16_t colNum, ListHandle lh);
void LDelRow(int16_t count, int16_t rowNum, ListHandle lh);
void LSetCell(Ptr dataPtr, int16_t dataLen, Cell c, ListHandle lh);
void LAddToCell(Ptr dataPtr, int16_t dataLen, Cell c, ListHandle lh);
void LClrCell(Cell c, ListHandle lh);
void LGetCell(Ptr dataPtr, int16_t *dataLen, Cell c, ListHandle lh);
void LGetCellDataLocation(int16_t *offset, int16_t *len, Cell c, ListHandle lh);   /* LFind */
bool LGetSelect(bool next, Cell *c, ListHandle lh);
void LSetSelect(bool setIt, Cell c, ListHandle lh);
bool LNextCell(bool hNext, bool vNext, Cell *c, ListHandle lh);
void LRect(Rect *cellRect, Cell c, ListHandle lh);
bool LSearch(Ptr dataPtr, int16_t dataLen, Ptr searchProc, Cell *c, ListHandle lh);
void LSize(int16_t width, int16_t height, ListHandle lh);
void LCellSize(Point cSize, ListHandle lh);
void LSetDrawingMode(bool drawIt, ListHandle lh);                    /* LDoDraw */
void LDraw(Cell c, ListHandle lh);
void LScroll(int16_t dCols, int16_t dRows, ListHandle lh);
void LAutoScroll(ListHandle lh);
void LUpdate(RgnHandle theRgn, ListHandle lh);
void LActivate(bool act, ListHandle lh);
bool LClick(Point pt, int16_t modifiers, ListHandle lh);           /* true: a double-click */
int32_t LLastClick(ListHandle lh);

/* For the 68k dispatcher: custom list definitions, click loops and
 * search procedures are 68k code. */
struct lm_hooks {
    /* run the 'LDEF' (locked handle) with a message */
    void (*ldef)(Handle defProc, int16_t msg, bool sel, const Rect *r, Cell c, int16_t off, int16_t len,
                 ListHandle lh);
    bool (*click_loop)(Ptr proc);                                  /* false: stop tracking */
    int16_t (*search)(Ptr proc, Ptr a, Ptr b, int16_t aLen, int16_t bLen);   /* 0: a match */
};
void lm_set_hooks(const struct lm_hooks *h);
