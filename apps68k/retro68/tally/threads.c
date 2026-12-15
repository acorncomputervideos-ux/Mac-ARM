/*
 * Tally's seventh line: the Thread Manager, which a PowerPC program
 * imports from ThreadsLib (Inside Macintosh: Thread Manager). Retro68 has
 * no header for it, so the calls are declared here; the linker binds them
 * to ThreadsLib's exports. Original code.
 *
 * Two threads take turns with the application's own, each adding to a
 * string and keeping a floating-point value going across its yields (so
 * each thread's registers must be its own); a third starts suspended, is
 * woken, and disposes of itself with a result; the pool, terminators, a
 * switcher, the stack space and a callback (qsort's comparison) made on a
 * thread's own stack are checked on the way.
 *
 * Since 0.59 Loom (apps68k/retro68/loom) runs the same checks on the 68k,
 * through Ninefold's glue (sdk68k/threadsglue68k.c). There the
 * terminator and switcher are Pascal routines, as Inside Macintosh
 * declares them (pascal is nothing on the PowerPC).
 */
#include <MacTypes.h>
#include "stdc.h"

typedef unsigned long ThreadID;
typedef unsigned short ThreadState;
enum { kCurrentThreadID = 1, kApplicationThreadID = 2 };
enum { kReadyThreadState = 0, kStoppedThreadState = 1, kRunningThreadState = 2 };
enum { kCooperativeThread = 1 };
enum { kNewSuspend = 1, kUsePremadeThread = 2 };

short NewThread(unsigned long style, void *(*entry)(void *), void *param, long stackSize, unsigned long options,
                void **result, ThreadID *thread);
short YieldToAnyThread(void);
short YieldToThread(ThreadID thread);
short GetCurrentThread(ThreadID *thread);
short GetThreadState(ThreadID thread, ThreadState *state);
short SetThreadState(ThreadID thread, ThreadState state, ThreadID suggested);
short DisposeThread(ThreadID thread, void *result, unsigned char recycle);
short SetThreadTerminator(ThreadID thread, pascal void (*proc)(ThreadID, void *), void *param);
short SetThreadSwitcher(ThreadID thread, pascal void (*proc)(ThreadID, void *), void *param, unsigned char inOrOut);
short CreateThreadPool(unsigned long style, short count, long stackSize);
short GetFreeThreadCount(unsigned long style, short *count);
short ThreadCurrentStackSpace(ThreadID thread, unsigned long *space);

static char order[32];
static int norder, ended, switched_in;
static volatile double sums[2];
static unsigned long space;
static ThreadID main_id;

static int sorted_in_thread;

static int by_value(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}

static void *worker(void *param)
{
    int which = (int)(long)param;
    double x = which ? 0.25 : 0.5;
    ThreadID me;
    GetCurrentThread(&me);
    for (int i = 0; i < 3; i++) {
        order[norder++] = (char)('a' + which);
        x *= 3;                             /* kept in a register across the yield */
        YieldToAnyThread();
    }
    sums[which] = x;
    if (which == 1) {                       /* a callback from StdCLib, on this thread's own stack */
        int v[4] = { 4, 1, 3, 2 };
        qsort(v, 4, sizeof v[0], by_value);
        sorted_in_thread = v[0] == 1 && v[1] == 2 && v[2] == 3 && v[3] == 4;
    }
    if (which == 0)
        ThreadCurrentStackSpace(kCurrentThreadID, &space);
    return (void *)(long)(1000 * (which + 1) + (me > kApplicationThreadID));
}

static void *sleeper(void *param)
{
    order[norder++] = 'z';
    DisposeThread(kCurrentThreadID, param, 0);
    order[norder++] = '!';                  /* never: it has gone */
    return 0;
}

static pascal void terminated(ThreadID t, void *param)
{
    (void)t;
    ended += (int)(long)param;
}

static pascal void switching_in(ThreadID t, void *param)
{
    (void)t;
    (void)param;
    switched_in++;
}

void tally_threads(char *s)
{
    ThreadID a = 0, b = 0, z = 0;
    void *ra = 0, *rb = 0, *rz = 0;
    short pool0 = -1, pool1 = -1;
    ThreadState zstate = 9;
    norder = ended = switched_in = sorted_in_thread = 0;
    memset(order, 0, sizeof order);
    GetCurrentThread(&main_id);

    CreateThreadPool(kCooperativeThread, 2, 0);
    GetFreeThreadCount(kCooperativeThread, &pool0);
    short e1 = NewThread(kCooperativeThread, worker, (void *)0, 0, kUsePremadeThread, &ra, &a);
    GetFreeThreadCount(kCooperativeThread, &pool1);
    short e2 = NewThread(kCooperativeThread, worker, (void *)1, 0, 0, &rb, &b);
    short e3 = NewThread(kCooperativeThread, sleeper, (void *)77, 0, kNewSuspend, &rz, &z);
    SetThreadTerminator(a, terminated, (void *)1);
    SetThreadTerminator(b, terminated, (void *)10);
    SetThreadTerminator(z, terminated, (void *)100);
    SetThreadSwitcher(a, switching_in, 0, 1);
    GetThreadState(z, &zstate);

    while (ra == 0 || rb == 0)              /* the workers set them as they end */
        YieldToAnyThread();
    order[norder++] = '|';
    SetThreadState(z, kReadyThreadState, 0);
    YieldToThread(z);
    ThreadState gone;
    short e4 = GetThreadState(z, &gone);

    int ok = !e1 && !e2 && !e3 && main_id == kApplicationThreadID && pool0 >= 2 && pool1 == pool0 - 1 &&
             zstate == kStoppedThreadState && e4 == -618 && ended == 111 && switched_in == 4 &&
             space > 1024 && space < 64 * 1024 && sorted_in_thread && sums[0] == 13.5 && sums[1] == 6.75;
    sprintf(s, "Threads: %s, results %ld %ld %ld, sums %g %g: %s", order, (long)ra, (long)rb, (long)rz,
            sums[0], sums[1], ok ? "all agree" : "MISMATCH");
    if (!ok)
        sprintf(s + strlen(s), " (%d %d %d %lu %d %d %d %d %d %d %lu)", e1, e2, e3, main_id, pool0, pool1, zstate, e4,
                ended, switched_in, space);
}
