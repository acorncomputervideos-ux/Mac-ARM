/*
 * Retro68's MacTypes.h (which brings in its Multiversal Interfaces, the
 * whole Toolbox in Multiverse.h), and then names those interfaces don't
 * have that programs written against Apple's later interfaces use, for
 * 68k programs built with Retro68 to run on Ninefold. Original. Each
 * value is from the source named beside it.
 */
#ifndef NINEFOLD_MACTYPES_H
#define NINEFOLD_MACTYPES_H
#include_next <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The Event Manager's character codes for keys that don't print: the
 * codes Ninefold's keyboard sends, as a Mac's did (src/include/events.h,
 * src/mac68k/moretraps.inc); line feed is ASCII's. */
enum {
    kHomeCharCode = 0x01, kEnterCharCode = 0x03, kEndCharCode = 0x04, kHelpCharCode = 0x05,
    kBackspaceCharCode = 0x08, kTabCharCode = 0x09, kLineFeedCharCode = 0x0A, kPageUpCharCode = 0x0B,
    kPageDownCharCode = 0x0C, kReturnCharCode = 0x0D, kFunctionKeyCharCode = 0x10, kEscapeCharCode = 0x1B,
    kClearCharCode = 0x1B, kLeftArrowCharCode = 0x1C, kRightArrowCharCode = 0x1D, kUpArrowCharCode = 0x1E,
    kDownArrowCharCode = 0x1F, kDeleteCharCode = 0x7F,
};
/* the Control key's modifier bit, which Multiverse.h spells ControlKey */
enum { controlKey = ControlKey };

/* Gestalt: the processor, as 'proc' and 'cput' number them (Multiverse.h
 * has gestalt68000 1, gestalt68040 5, gestaltCPU68040 4; Ninefold answers
 * gestalt68020 3 and gestaltCPU68020 2: src/mac68k/dispatch.c) */
enum { gestalt68010 = 2, gestalt68020 = 3, gestalt68030 = 4 };
enum { gestaltCPU68000 = 0, gestaltCPU68010 = 1, gestaltCPU68020 = 2, gestaltCPU68030 = 3 };

/* a GDevice's attribute bit for its type (Imaging With QuickDraw 5-27;
 * src/mac68k/cqd.inc) */
enum { gdDevType = 0 };

/* the File Manager's directory IDs of a volume's root and of its parent
 * ("Inside Macintosh: Files"; src/toolbox/filemgr.c gives the same) */
enum { fsRtParID = 1, fsRtDirID = 2 };

/* QuickDraw's types by their later names */
typedef Region MacRegion;
typedef Polygon MacPolygon;

/* Microseconds ("Inside Macintosh: Processes", chapter 3): _Microseconds
 * ($A193) leaves the count's high long in A0 and its low long in D0 */
typedef struct UnsignedWide { UInt32 hi, lo; } UnsignedWide;
static __inline__ void Microseconds(UnsignedWide *microTickCount)
{
    register UInt32 hi __asm__("a0");
    register UInt32 lo __asm__("d0");
    __asm__ volatile(".short 0xA193" : "=r"(hi), "=r"(lo) : : "d1", "d2", "a1", "cc", "memory");
    microTickCount->hi = hi;
    microTickCount->lo = lo;
}

/* Names from Apple's later interfaces for things Inside Macintosh gives
 * under older ones: a menu's ID and InsertMenu's beforeID for the
 * hierarchical list (hierMenu, -1: Toolbox Essentials ch. 3); a control
 * part and the indicator's (inThumb, 129: ch. 5); the Device Manager's
 * OpenDriver and CloseDriver. */
typedef short MenuID;
enum { kInsertHierarchicalMenu = -1 };
typedef short ControlPartCode;
enum { kControlIndicatorPart = inThumb };
#define MacOpenDriver OpenDriver
#define MacCloseDriver CloseDriver
/* Gestalt 'icon': the bit for Icon Utilities. Ninefold does not answer
 * the selector, so a program's check finds none and the bit is not read. */
enum { gestaltIconUtilitiesPresent = 0 };

/* Since 0.64. FindWindow's result, which Apple's later interfaces call a
 * WindowPartCode (inDesk ... inZoomOut: Toolbox Essentials ch. 4). The
 * operating-system event's message: suspendResumeMessage in its high
 * byte, then resumeFlag and convertClipboardFlag (ch. 2; Multiverse.h
 * has them as SUSPENDRESUMEBITS, RESUME and CONVERTCLIPBOARD). */
typedef short WindowPartCode;
enum { suspendResumeMessage = 0x01, resumeFlag = 1, convertClipboardFlag = 2 };

/* Since 0.64. Mixed Mode's macros for building a ProcInfo (Inside
 * Macintosh: PowerPC System Software, ch. 2): a size in bytes as a size
 * code, and the result's size code in its place, after the calling
 * convention's four bits. Multiverse.h has the size codes and
 * STACK_ROUTINE_PARAMETER. */
#ifndef SIZE_CODE
#define SIZE_CODE(size) (((size) == 4) ? kFourByteCode : (((size) == 2) ? kTwoByteCode : (((size) == 1) ? kOneByteCode : 0)))
#endif
#ifndef RESULT_SIZE
#define RESULT_SIZE(sizeCode) ((long)(sizeCode) << kCallingConventionWidth)
#endif

/* Since 0.72. The accessors of Apple's later interfaces for programs
 * that are not Carbon ("Carbon Porting Guide", "Accessor functions"): on
 * the 68k a window, a dialog and their port are the same record, so each
 * is a cast. Multiverse.h declares GetWindowPort only for Carbon. */
#if !TARGET_API_MAC_CARBON
#define GetWindowPort(w) ((CGrafPtr)(w))
#define GetWindowFromPort(p) ((WindowPtr)(p))
#define GetDialogWindow(d) ((WindowPtr)(d))
#define GetDialogPort(d) ((CGrafPtr)(d))
#define GetDialogFromWindow(w) ((DialogPtr)(w))
#define GetQDGlobalsThePort() (qd.thePort)
#define GetListDataHandle(l) ((**(l)).cells)
#endif

/* Since 0.72. TRUE and FALSE, as Apple's older Types.h spelled them
 * (Inside Macintosh: Overview, "Boolean"). */
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#ifdef __cplusplus
}
#endif
#endif
