/*
 * Mac.h - writing classic 68k Macintosh applications in C for Ninefold
 * (docs/MAC68K.md). Original code.
 *
 * The types and calls of the Macintosh Toolbox as Inside Macintosh
 * documents them, written for clang's m68k target. Ninefold runs the
 * result with its 68k interpreter; the program is an ordinary classic
 * Mac application (CODE resources, A-line traps), so it is meant to run
 * on a real 68020-or-later Mac as well, though that has not been tried.
 *
 * Mac structures are 2-byte aligned (the 68000's rule); clang's m68k
 * target aligns longs to 4, hence the #pragma pack below.
 */
#pragma once

#ifndef __m68k__
#error "Mac.h is for 68k applications: compile with --target=m68k-unknown-none-elf"
#endif

typedef unsigned char Boolean;
typedef unsigned char Byte;
typedef signed char SignedByte;
typedef short OSErr;
typedef long OSStatus;
typedef long Size;
typedef char *Ptr;
typedef Ptr *Handle;
typedef unsigned long ResType;
typedef unsigned long OSType;
typedef unsigned char Str255[256];
typedef unsigned char Str63[64];
typedef unsigned char Str31[32];
typedef const unsigned char *ConstStr255Param;
typedef unsigned char *StringPtr;
typedef StringPtr *StringHandle;
typedef unsigned char Style;
typedef unsigned char KeyMap[16];

enum { false = 0, true = 1 };
#define nil ((void *)0)
#define NULL ((void *)0)
enum { noErr = 0, memFullErr = -108, resNotFound = -192 };

#pragma pack(push, 2)

typedef struct { short v, h; } Point;
typedef struct { short top, left, bottom, right; } Rect;
typedef struct { Byte pat[8]; } Pattern;
typedef Pattern *PatPtr;
typedef PatPtr *PatHandle;
typedef struct { unsigned short red, green, blue; } RGBColor;
typedef struct { short data[16], mask[16]; Point hotSpot; } Cursor;
typedef Cursor *CursPtr;
typedef CursPtr *CursHandle;
typedef struct { short ascent, descent, widMax, leading; } FontInfo;
typedef struct { Ptr baseAddr; short rowBytes; Rect bounds; } BitMap;

typedef struct { short rgnSize; Rect rgnBBox; } Region;
typedef Region *RgnPtr;
typedef RgnPtr *RgnHandle;
typedef struct { short polySize; Rect polyBBox; Point polyPoints[1]; } Polygon;
typedef Polygon **PolyHandle;

/* Imaging With QuickDraw 3-5 */
typedef struct GrafPort {
    short device;
    BitMap portBits;
    Rect portRect;
    RgnHandle visRgn, clipRgn;
    Pattern bkPat, fillPat;
    Point pnLoc, pnSize;
    short pnMode;
    Pattern pnPat;
    short pnVis;
    short txFont;
    Style txFace;
    char filler;
    short txMode, txSize;
    long spExtra, fgColor, bkColor;
    short colrBit, patStretch;
    Handle picSave, rgnSave, polySave;
    void *grafProcs;
} GrafPort, *GrafPtr;

/* Imaging With QuickDraw 2-36: what InitGraf fills in; (A5) points at thePort */
typedef struct {
    char privates[76];
    long randSeed;
    BitMap screenBits;
    Cursor arrow;
    Pattern dkGray, ltGray, gray, black, white;
    GrafPtr thePort;
} QDGlobals;

/* Macintosh Toolbox Essentials 4-65 */
typedef struct WindowRecord {
    GrafPort port;
    short windowKind;
    Boolean visible, hilited, goAwayFlag, spareFlag;
    RgnHandle strucRgn, contRgn, updateRgn;
    Handle windowDefProc, dataHandle;
    StringHandle titleHandle;
    short titleWidth;
    Handle controlList;
    struct WindowRecord *nextWindow;
    Handle windowPic;
    long refCon;
} WindowRecord;
typedef GrafPtr WindowPtr;
typedef WindowPtr WindowRef;
typedef WindowPtr DialogPtr;

typedef struct {
    short what;
    unsigned long message;
    unsigned long when;
    Point where;
    unsigned short modifiers;
} EventRecord;

typedef struct { short menuID, menuWidth, menuHeight; Handle menuProc; long enableFlags; Str255 menuData; } MenuInfo;
typedef MenuInfo **MenuHandle;
typedef Handle ControlHandle;
typedef Handle TEHandle;

#pragma pack(pop)

typedef Handle (*IgnoredProc)(void);
/* Procedures the Toolbox calls back (filters, action procedures) use the
 * Pascal convention, which clang cannot produce; with this SDK pass nil.
 * (Ninefold's dispatcher does call 68k procedures written in assembly or
 * by other compilers.) */
typedef void *ControlActionProc;
typedef void *ModalFilterProc;

/* event kinds and masks (Macintosh Toolbox Essentials, chapter 2) */
enum { nullEvent = 0, mouseDown = 1, mouseUp = 2, keyDown = 3, keyUp = 4, autoKey = 5,
       updateEvt = 6, diskEvt = 7, activateEvt = 8, osEvt = 15 };
enum { everyEvent = -1, mDownMask = 2, mUpMask = 4, keyDownMask = 8, updateMask = 64 };
enum { activeFlag = 1, btnState = 0x80, cmdKey = 0x100, shiftKey = 0x200, optionKey = 0x800 };
#define charCodeMask 0x000000ffUL
/* FindWindow */
enum { inDesk = 0, inMenuBar = 1, inSysWindow = 2, inContent = 3, inDrag = 4, inGrow = 5,
       inGoAway = 6, inZoomIn = 7, inZoomOut = 8 };
/* window definitions */
enum { documentProc = 0, dBoxProc = 1, plainDBox = 2, altDBoxProc = 3, noGrowDocProc = 4,
       movableDBoxProc = 5, zoomDocProc = 8, rDocProc = 16 };
/* transfer modes, colours */
enum { srcCopy = 0, srcOr = 1, srcXor = 2, srcBic = 3, patCopy = 8, patOr = 9, patXor = 10, patBic = 11 };
enum { blackColor = 33, whiteColor = 30, redColor = 205, greenColor = 341, blueColor = 409,
       cyanColor = 273, magentaColor = 137, yellowColor = 69 };
/* text faces */
enum { normal = 0, bold = 1, italic = 2, underline = 4, outline = 8, shadow = 16 };
enum { systemFont = 0, applFont = 1 };
/* controls */
enum { pushButProc = 0, checkBoxProc = 1, radioButProc = 2, scrollBarProc = 16 };
enum { inButton = 10, inCheckBox = 11, inUpButton = 20, inDownButton = 21, inPageUp = 22,
       inPageDown = 23, inThumb = 129 };
/* dialog items */
enum { ok = 1, cancel = 2, userItem = 0, btnCtrl = 4, ctrlItem = 4, statText = 8, editText = 16,
       itemDisable = 128 };

#define WindowFirst ((WindowPtr)-1L)

#include "Traps.h"

/* Register-based calls (osglue.s) */
Handle NewHandle(Size byteCount);
Handle NewHandleClear(Size byteCount);
Ptr NewPtr(Size byteCount);
Ptr NewPtrClear(Size byteCount);
void DisposeHandle(Handle h);
void DisposePtr(Ptr p);
Size GetHandleSize(Handle h);
void SetHandleSize(Handle h, Size newSize);
void HLock(Handle h);
void HUnlock(Handle h);
void BlockMove(const void *src, void *dst, Size count);
void MoreMasters(void);
void MaxApplZone(void);
Size FreeMem(void);
OSErr MemError(void);
void FlushEvents(short whichMask, short stopMask);
OSErr Gestalt(OSType selector, long *response);
void NumToString(long theNum, Str255 theString);
void StringToNum(ConstStr255Param theString, long *theNum);
void Delay(long numTicks, unsigned long *finalTicks);

/* the application's QuickDraw globals (crt0.s) */
extern QDGlobals qd;

/* C library pieces (libc68k.c) */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);
void *memmove(void *d, const void *s, unsigned long n);
unsigned long strlen(const char *s);
/* Pascal string literals: "\pText" (the SDK compiles with -fpascal-strings) */
void CopyCStringToPascal(const char *src, Str255 dst);
void GetIndString(Str255 theString, short strListID, short index);
