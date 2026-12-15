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
/* Resource Manager: errors, resource attributes, resource file attributes */
enum { resFNotFound = -193, addResFailed = -194, rmvResFailed = -196, resAttrErr = -198, mapReadErr = -199 };
enum { resSysHeap = 64, resPurgeable = 32, resLocked = 16, resProtected = 8, resPreload = 4, resChanged = 2 };
enum { mapReadOnly = 128, mapCompact = 64, mapChanged = 32 };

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
/* Imaging With QuickDraw 3-34 */
typedef struct { Point pnLoc; Point pnSize; short pnMode; Pattern pnPat; } PenState;
/* Imaging With QuickDraw 7: a picture: picSize, picFrame, then opcodes */
typedef struct { short picSize; Rect picFrame; } Picture;
typedef Picture *PicPtr;
typedef PicPtr *PicHandle;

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

/* More Macintosh Toolbox 4: the List Manager */
typedef Point Cell;
typedef Rect ListBounds;
typedef char DataArray[32001];
typedef char *DataPtr, **DataHandle;
typedef struct ListRec {
    Rect rView;
    GrafPtr port;
    Point indent;
    Point cellSize;
    ListBounds visible;
    ControlHandle vScroll, hScroll;
    SignedByte selFlags;
    Boolean lActive;
    SignedByte lReserved, listFlags;
    long clikTime;
    Point clikLoc, mouseLoc;
    void *lClickLoop;
    Cell lastClick;
    long refCon;
    Handle listDefProc, userHandle;
    ListBounds dataBounds;
    DataHandle cells;
    short maxIndex;
    short cellArray[1];
} ListRec, *ListPtr, **ListHandle;
enum { lOnlyOne = -128, lExtendDrag = 64, lNoDisjoint = 32, lNoExtend = 16, lNoRect = 8,
       lUseSense = 4, lNoNilHilite = 2 };
enum { lDoVAutoscroll = 2, lDoHAutoscroll = 1 };
enum { lInitMsg = 0, lDrawMsg = 1, lHiliteMsg = 2, lCloseMsg = 3 };
#define LDoDraw(drawIt, lh) LSetDrawingMode(drawIt, lh)
#define LFind(offset, len, cell, lh) LGetCellDataLocation(offset, len, cell, lh)
typedef Handle TEHandle;

/* Colour QuickDraw and the Print Manager: Ninefold's SDK passes these as
 * opaque pointers and handles; their records are in Inside Macintosh:
 * Imaging With QuickDraw. */
typedef GrafPtr CGrafPtr, GWorldPtr;
typedef Handle GDHandle, PixMapHandle, CTabHandle, PaletteHandle, PixPatHandle, CIconHandle, THPrint;
typedef GrafPtr TPPrPort;
typedef Ptr TPPrDlg;
typedef void *DeviceLoopDrawingUPP, *ProcPtr;
typedef Rect *TPRect;
typedef struct TPrStatus TPrStatus;
typedef short QDErr;

#pragma pack(pop)

typedef Handle (*IgnoredProc)(void);
/* Procedures the Toolbox calls back (filters, action procedures) use the
 * Pascal convention, which clang cannot produce; with this SDK pass nil.
 * (Ninefold's dispatcher does call 68k procedures written in assembly or
 * by other compilers.) */
typedef void *ControlActionProc;
typedef void *ModalFilterProc;
typedef void *FileFilterProc;
typedef void *DlgHookProc;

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

/* ---- files (Inside Macintosh: Files) ---- */
#pragma pack(push, 2)
typedef short ScriptCode;
typedef struct { OSType fdType, fdCreator; unsigned short fdFlags; Point fdLocation; short fdFldr; } FInfo;
typedef struct { Rect frRect; unsigned short frFlags; Point frLocation; short frView; } DInfo;
typedef struct { short vRefNum; long parID; Str63 name; } FSSpec;
typedef FSSpec *FSSpecPtr;
typedef OSType SFTypeList[4];
typedef const OSType *ConstSFTypeListPtr;
typedef struct {
    Boolean good, copy;
    OSType fType;
    short vRefNum;                      /* a working directory */
    short version;
    Str63 fName;
} SFReply;
typedef struct {
    Boolean sfGood, sfReplacing;
    OSType sfType;
    FSSpec sfFile;
    ScriptCode sfScript;
    short sfFlags;
    Boolean sfIsFolder, sfIsVolume;
    long sfReserved1;
    short sfReserved2;
} StandardFileReply;
typedef struct { short vRefNum; OSType fType; short versNum; Str255 fName; } AppFile;

/* Sound Manager (Inside Macintosh: Sound, chapter 2) */
typedef struct { unsigned short cmd; short param1; long param2; } SndCommand;
typedef struct SndChannel {
    struct SndChannel *nextChan;
    Ptr firstMod;
    void *callBack;                     /* pascal void (*)(SndChannelPtr, SndCommand *) */
    long userInfo, wait;
    SndCommand cmdInProgress;
    short flags, qLength, qHead, qTail;
    SndCommand queue[128];
} SndChannel, *SndChannelPtr;
enum { squareWaveSynth = 1, waveTableSynth = 3, sampledSynth = 5 };
enum { nullCmd = 0, quietCmd = 3, flushCmd = 4, reInitCmd = 5, waitCmd = 10, pauseCmd = 11, resumeCmd = 12,
       callBackCmd = 13, syncCmd = 14, availableCmd = 24, versionCmd = 25, freqDurationCmd = 40, restCmd = 41,
       freqCmd = 42, ampCmd = 43, timbreCmd = 44, getAmpCmd = 45, volumeCmd = 46, getVolumeCmd = 47,
       waveTableCmd = 60, soundCmd = 80, bufferCmd = 81, rateCmd = 82, getRateCmd = 85,
       rateMultiplierCmd = 86, getRateMultiplierCmd = 87 };
#define dataOffsetFlag 0x8000

/* parameter blocks: the 24-byte header, then the call's fields */
#define PB_HEADER \
    void *qLink; short qType, ioTrap; Ptr ioCmdAddr; void *ioCompletion; \
    OSErr ioResult; StringPtr ioNamePtr; short ioVRefNum;
typedef struct {
    PB_HEADER
    short ioRefNum;
    SignedByte ioVersNum, ioPermssn;
    Ptr ioMisc, ioBuffer;
    long ioReqCount, ioActCount;
    short ioPosMode;
    long ioPosOffset;
} IOParam;
typedef struct {
    PB_HEADER
    short ioFRefNum;
    SignedByte ioFVersNum, filler1;
    short ioFDirIndex;
    SignedByte ioFlAttrib, ioFlVersNum;
    FInfo ioFlFndrInfo;
    long ioDirID;                       /* ioFlNum in FileParam */
    unsigned short ioFlStBlk;
    long ioFlLgLen, ioFlPyLen;
    unsigned short ioFlRStBlk;
    long ioFlRLgLen, ioFlRPyLen;
    unsigned long ioFlCrDat, ioFlMdDat;
} FileParam;
typedef struct {
    PB_HEADER
    long filler2;
    short ioVolIndex;
    unsigned long ioVCrDate, ioVLsMod;
    short ioVAtrb;
    unsigned short ioVNmFls, ioVBitMap, ioAllocPtr, ioVNmAlBlks;
    long ioVAlBlkSiz, ioVClpSiz;
    unsigned short ioAlBlSt;
    long ioVNxtCNID;
    unsigned short ioVFrBlk, ioVSigWord;
    short ioVDrvInfo, ioVDRefNum, ioVFSID;
    unsigned long ioVBkUp;
    unsigned short ioVSeqNum;
    long ioVWrCnt, ioVFilCnt, ioVDirCnt;
    long ioVFndrInfo[8];
} HVolumeParam;
typedef union { IOParam ioParam; FileParam fileParam; HVolumeParam volumeParam; } ParamBlockRec;
typedef ParamBlockRec *ParmBlkPtr;
typedef union { IOParam ioParam; FileParam fileParam; HVolumeParam volumeParam; } HParamBlockRec;
typedef HParamBlockRec *HParmBlkPtr;
typedef struct {
    PB_HEADER
    short ioFRefNum;
    SignedByte ioFVersNum, filler1;
    short ioFDirIndex;
    SignedByte ioFlAttrib, ioACUser;
    FInfo ioFlFndrInfo;
    long ioDirID;
    unsigned short ioFlStBlk;
    long ioFlLgLen, ioFlPyLen;
    unsigned short ioFlRStBlk;
    long ioFlRLgLen, ioFlRPyLen;
    unsigned long ioFlCrDat, ioFlMdDat, ioFlBkDat;
    char ioFlXFndrInfo[16];
    long ioFlParID, ioFlClpSiz;
} HFileInfo;
typedef struct {
    PB_HEADER
    short ioFRefNum;
    SignedByte ioFVersNum, filler1;
    short ioFDirIndex;
    SignedByte ioFlAttrib, ioACUser;
    DInfo ioDrUsrWds;
    long ioDrDirID;
    unsigned short ioDrNmFls;
    short filler3[9];
    unsigned long ioDrCrDat, ioDrMdDat, ioDrBkDat;
    char ioDrFndrInfo[16];
    long ioDrParID;
} DirInfo;
typedef union { HFileInfo hFileInfo; DirInfo dirInfo; } CInfoPBRec;
typedef CInfoPBRec *CInfoPBPtr;
typedef struct {
    PB_HEADER
    short filler1, ioWDIndex;
    long ioWDProcID;
    short ioWDVRefNum;
    short filler2[7];
    long ioWDDirID;
} WDPBRec;
typedef WDPBRec *WDPBPtr;
#undef PB_HEADER
#pragma pack(pop)

/* permissions, positioning modes, Finder flags */
enum { fsCurPerm = 0, fsRdPerm = 1, fsWrPerm = 2, fsRdWrPerm = 3, fsRdWrShPerm = 4 };
enum { fsAtMark = 0, fsFromStart = 1, fsFromLEOF = 2, fsFromMark = 3 };
enum { kIsInvisible = 0x4000, kHasBundle = 0x2000, kHasCustomIcon = 0x0400, kIsStationery = 0x0800 };
enum { appOpen = 0, appPrint = 1 };
enum { fsRtParID = 1, fsRtDirID = 2 };
/* result codes */
enum {
    dirFulErr = -33, dskFulErr = -34, nsvErr = -35, ioErr = -36, bdNamErr = -37, fnOpnErr = -38,
    eofErr = -39, posErr = -40, tmfoErr = -42, fnfErr = -43, wPrErr = -44, fLckdErr = -45,
    vLckdErr = -46, fBsyErr = -47, dupFNErr = -48, opWrErr = -49, paramErr = -50, rfNumErr = -51,
    permErr = -54, wrPermErr = -61, dirNFErr = -120, tmwdoErr = -121, badMovErr = -122,
    notAFileErr = -1302,
};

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
/* Operating System Utilities: the calendar (registers: SecondsToDate, DateToSeconds) */
typedef struct { short year, month, day, hour, minute, second, dayOfWeek; } DateTimeRec;
void SecondsToDate(unsigned long secs, DateTimeRec *d);
void DateToSeconds(const DateTimeRec *d, unsigned long *secs);
void Delay(long numTicks, unsigned long *finalTicks);

/* File Manager parameter-block calls (glue.s): the block in A0, the result in D0 */
OSErr PBOpenSync(ParmBlkPtr pb);
OSErr PBCloseSync(ParmBlkPtr pb);
OSErr PBReadSync(ParmBlkPtr pb);
OSErr PBWriteSync(ParmBlkPtr pb);
OSErr PBGetVInfoSync(ParmBlkPtr pb);
OSErr PBCreateSync(ParmBlkPtr pb);
OSErr PBDeleteSync(ParmBlkPtr pb);
OSErr PBOpenRFSync(ParmBlkPtr pb);
OSErr PBRenameSync(ParmBlkPtr pb);
OSErr PBGetFInfoSync(ParmBlkPtr pb);
OSErr PBSetFInfoSync(ParmBlkPtr pb);
OSErr PBAllocateSync(ParmBlkPtr pb);
OSErr PBGetEOFSync(ParmBlkPtr pb);
OSErr PBSetEOFSync(ParmBlkPtr pb);
OSErr PBFlushVolSync(ParmBlkPtr pb);
OSErr PBGetVolSync(ParmBlkPtr pb);
OSErr PBSetVolSync(ParmBlkPtr pb);
OSErr PBGetFPosSync(ParmBlkPtr pb);
OSErr PBSetFPosSync(ParmBlkPtr pb);
OSErr PBFlushFileSync(ParmBlkPtr pb);
OSErr PBHOpenSync(HParmBlkPtr pb);
OSErr PBHOpenRFSync(HParmBlkPtr pb);
OSErr PBHCreateSync(HParmBlkPtr pb);
OSErr PBHDeleteSync(HParmBlkPtr pb);
OSErr PBHRenameSync(HParmBlkPtr pb);
OSErr PBHGetFInfoSync(HParmBlkPtr pb);
OSErr PBHSetFInfoSync(HParmBlkPtr pb);
OSErr PBHGetVInfoSync(HParmBlkPtr pb);
OSErr PBHGetVolSync(WDPBPtr pb);
OSErr PBHSetVolSync(WDPBPtr pb);
OSErr PBOpenWDSync(WDPBPtr pb);
OSErr PBCloseWDSync(WDPBPtr pb);
OSErr PBCatMoveSync(void *pb);
OSErr PBDirCreateSync(HParmBlkPtr pb);
OSErr PBGetWDInfoSync(WDPBPtr pb);
OSErr PBGetFCBInfoSync(void *pb);
OSErr PBGetCatInfoSync(CInfoPBPtr pb);
OSErr PBSetCatInfoSync(CInfoPBPtr pb);
OSErr PBExchangeFilesSync(HParmBlkPtr pb);
OSErr PBHOpenDFSync(HParmBlkPtr pb);
OSErr PBMakeFSSpecSync(HParmBlkPtr pb);
OSErr PBHGetVolParmsSync(HParmBlkPtr pb);

/* The File Manager's high-level calls (files68k.c, on the calls above) */
OSErr FSOpen(ConstStr255Param fileName, short vRefNum, short *refNum);
OSErr OpenRF(ConstStr255Param fileName, short vRefNum, short *refNum);
OSErr HOpen(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum);
OSErr HOpenDF(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum);
OSErr HOpenRF(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum);
OSErr FSRead(short refNum, long *count, void *buffPtr);
OSErr FSWrite(short refNum, long *count, const void *buffPtr);
OSErr FSClose(short refNum);
OSErr GetEOF(short refNum, long *logEOF);
OSErr SetEOF(short refNum, long logEOF);
OSErr GetFPos(short refNum, long *filePos);
OSErr SetFPos(short refNum, short posMode, long posOff);
OSErr Allocate(short refNum, long *count);
OSErr Create(ConstStr255Param fileName, short vRefNum, OSType creator, OSType fileType);
OSErr HCreate(short vRefNum, long dirID, ConstStr255Param fileName, OSType creator, OSType fileType);
OSErr FSDelete(ConstStr255Param fileName, short vRefNum);
OSErr HDelete(short vRefNum, long dirID, ConstStr255Param fileName);
OSErr Rename(ConstStr255Param oldName, short vRefNum, ConstStr255Param newName);
OSErr HRename(short vRefNum, long dirID, ConstStr255Param oldName, ConstStr255Param newName);
OSErr GetFInfo(ConstStr255Param fileName, short vRefNum, FInfo *fndrInfo);
OSErr SetFInfo(ConstStr255Param fileName, short vRefNum, const FInfo *fndrInfo);
OSErr HGetFInfo(short vRefNum, long dirID, ConstStr255Param fileName, FInfo *fndrInfo);
OSErr HSetFInfo(short vRefNum, long dirID, ConstStr255Param fileName, const FInfo *fndrInfo);
OSErr GetVol(StringPtr volName, short *vRefNum);
OSErr SetVol(ConstStr255Param volName, short vRefNum);
OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID);
OSErr HSetVol(ConstStr255Param volName, short vRefNum, long dirID);
OSErr FlushVol(ConstStr255Param volName, short vRefNum);
OSErr DirCreate(short vRefNum, long parentDirID, ConstStr255Param directoryName, long *createdDirID);
OSErr GetWDInfo(short wdRefNum, short *vRefNum, long *dirID, long *procID);
/* the documents the Finder opened the application with (AppParmHandle) */
void CountAppFiles(short *message, short *count);
void GetAppFiles(short index, AppFile *theFile);
void ClrAppFiles(short index);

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
