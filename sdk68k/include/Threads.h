/*
 * The Thread Manager, for 68k programs built with Retro68 to run on
 * Ninefold. Original declarations, written from "Inside Macintosh: Thread
 * Manager" (names and values are the book's). On a Mac a 68k program
 * reaches the Thread Manager through a trap; here the functions are
 * Ninefold's glue (sdk68k/threadsglue68k.c, by tools/libglue68.py): link
 * it with the program. Thread entries are C functions; terminators,
 * switchers and schedulers are Pascal routines, as the book has them.
 */
#ifndef __THREADS__
#define __THREADS__
#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 ThreadID;
typedef UInt32 ThreadStyle;
typedef UInt32 ThreadOptions;
typedef UInt16 ThreadState;
typedef void *(*ThreadEntryProcPtr)(void *threadParam);
typedef ThreadEntryProcPtr ThreadEntryUPP;
typedef pascal void (*ThreadTerminationProcPtr)(ThreadID thread, void *terminationProcParam);
typedef pascal void (*ThreadSwitchProcPtr)(ThreadID thread, void *switchProcParam);

enum { gestaltThreadMgrAttr = 'thds', gestaltThreadMgrPresent = 0, gestaltSpecificMatchSupport = 1,
       gestaltThreadsLibraryPresent = 2 };
enum { kNoThreadID = 0, kCurrentThreadID = 1, kApplicationThreadID = 2 };
enum { kCooperativeThread = 1, kPreemptiveThread = 2 };
enum { kReadyThreadState = 0, kStoppedThreadState = 1, kRunningThreadState = 2 };
enum { kNewSuspend = 1, kUsePremadeThread = 2, kCreateIfNeeded = 4, kFPUNotNeeded = 8, kExactMatchThread = 16 };

#define NewThreadEntryUPP(p) ((ThreadEntryUPP)(p))
#define DisposeThreadEntryUPP(p) ((void)(p))

OSErr NewThread(ThreadStyle style, ThreadEntryProcPtr entry, void *param, Size stackSize, ThreadOptions options,
                void **result, ThreadID *thread);
OSErr DisposeThread(ThreadID thread, void *result, Boolean recycle);
OSErr YieldToAnyThread(void);
OSErr YieldToThread(ThreadID thread);
OSErr GetCurrentThread(ThreadID *thread);
OSErr GetThreadState(ThreadID thread, ThreadState *state);
OSErr SetThreadState(ThreadID thread, ThreadState state, ThreadID suggested);
OSErr SetThreadStateEndCritical(ThreadID thread, ThreadState state, ThreadID suggested);
OSErr ThreadBeginCritical(void);
OSErr ThreadEndCritical(void);
OSErr SetThreadTerminator(ThreadID thread, ThreadTerminationProcPtr proc, void *param);
OSErr SetThreadSwitcher(ThreadID thread, ThreadSwitchProcPtr proc, void *param, Boolean inOrOut);
OSErr CreateThreadPool(ThreadStyle style, SInt16 count, Size stackSize);
OSErr GetFreeThreadCount(ThreadStyle style, SInt16 *count);
OSErr GetSpecificFreeThreadCount(ThreadStyle style, Size stackSize, SInt16 *count);
OSErr GetDefaultThreadStackSize(ThreadStyle style, Size *stackSize);
OSErr ThreadCurrentStackSpace(ThreadID thread, UInt32 *space);

#ifdef __cplusplus
}
#endif
#endif
