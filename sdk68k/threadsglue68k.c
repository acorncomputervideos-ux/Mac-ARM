/*
 * The Thread Manager for 68k applications on Ninefold: written by
 * tools/libglue68.py (do not edit). Link it with a 68k application that
 * calls the Thread Manager. Each function widens its parameters to long
 * words and hands them, with its name, to Ninefold's library driver
 * with _Control. Original code.
 */

void *nf_lib_call(const char *name, const unsigned long *args) __attribute__((weak));

__asm__(
    "    .text\n"
    "    .even\n"
    "    .weak nf_lib_call\n"
    "nf_lib_call:\n"
    "    move.l 4(%sp),%a1\n"          /* the call's name */
    "    move.l 8(%sp),%d0\n"          /* its eight parameters */
    "    lea -52(%sp),%sp\n"           /* a parameter block */
    "    clr.l 12(%sp)\n"              /* ioCompletion */
    "    move.w #-66,24(%sp)\n"          /* ioCRefNum: Ninefold's library driver */
    "    move.w #0x4E66,26(%sp)\n"      /* csCode */
    "    move.l %a1,28(%sp)\n"         /* csParam: the name, */
    "    move.l %d0,32(%sp)\n"         /* the parameters, */
    "    clr.l 36(%sp)\n"              /* and the result */
    "    move.l %sp,%a0\n"
    "    .short 0xA004\n"              /* _Control */
    "    move.l 36(%sp),%d0\n"
    "    move.l %d0,%a0\n"             /* a pointer result goes in A0 too */
    "    lea 52(%sp),%sp\n"
    "    rts\n"
);

void *NewThread(unsigned long a0, void *a1, void *a2, unsigned long a3, unsigned long a4, void *a5, void *a6);
void *NewThread(unsigned long a0, void *a1, void *a2, unsigned long a3, unsigned long a4, void *a5, void *a6)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4, (unsigned long)a5, (unsigned long)a6 };
    return nf_lib_call("NewThread", a);
}

void *SetThreadScheduler(void *a0);
void *SetThreadScheduler(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("SetThreadScheduler", a);
}

void *SetThreadSwitcher(unsigned long a0, void *a1, void *a2, unsigned char a3);
void *SetThreadSwitcher(unsigned long a0, void *a1, void *a2, unsigned char a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("SetThreadSwitcher", a);
}

void *SetThreadTerminator(unsigned long a0, void *a1, void *a2);
void *SetThreadTerminator(unsigned long a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("SetThreadTerminator", a);
}

void *CreateThreadPool(unsigned long a0, unsigned short a1, unsigned long a2);
void *CreateThreadPool(unsigned long a0, unsigned short a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("CreateThreadPool", a);
}

void *GetFreeThreadCount(unsigned long a0, void *a1);
void *GetFreeThreadCount(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("GetFreeThreadCount", a);
}

void *GetSpecificFreeThreadCount(unsigned long a0, unsigned long a1, void *a2);
void *GetSpecificFreeThreadCount(unsigned long a0, unsigned long a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("GetSpecificFreeThreadCount", a);
}

void *GetDefaultThreadStackSize(unsigned long a0, void *a1);
void *GetDefaultThreadStackSize(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("GetDefaultThreadStackSize", a);
}

void *ThreadCurrentStackSpace(unsigned long a0, void *a1);
void *ThreadCurrentStackSpace(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("ThreadCurrentStackSpace", a);
}

void *DisposeThread(unsigned long a0, void *a1, unsigned char a2);
void *DisposeThread(unsigned long a0, void *a1, unsigned char a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("DisposeThread", a);
}

void *YieldToThread(unsigned long a0);
void *YieldToThread(unsigned long a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("YieldToThread", a);
}

void *YieldToAnyThread(void);
void *YieldToAnyThread(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("YieldToAnyThread", a);
}

void *GetThreadCurrentTaskRef(void *a0);
void *GetThreadCurrentTaskRef(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("GetThreadCurrentTaskRef", a);
}

void *GetThreadStateGivenTaskRef(unsigned long a0, unsigned long a1, void *a2);
void *GetThreadStateGivenTaskRef(unsigned long a0, unsigned long a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("GetThreadStateGivenTaskRef", a);
}

void *SetThreadReadyGivenTaskRef(unsigned long a0, unsigned long a1);
void *SetThreadReadyGivenTaskRef(unsigned long a0, unsigned long a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("SetThreadReadyGivenTaskRef", a);
}

void *GetCurrentThread(void *a0);
void *GetCurrentThread(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("GetCurrentThread", a);
}

void *GetThreadState(unsigned long a0, void *a1);
void *GetThreadState(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("GetThreadState", a);
}

void *SetThreadState(unsigned long a0, unsigned short a1, unsigned long a2);
void *SetThreadState(unsigned long a0, unsigned short a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("SetThreadState", a);
}

void *SetThreadStateEndCritical(unsigned long a0, unsigned short a1, unsigned long a2);
void *SetThreadStateEndCritical(unsigned long a0, unsigned short a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("SetThreadStateEndCritical", a);
}

void *ThreadBeginCritical(void);
void *ThreadBeginCritical(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("ThreadBeginCritical", a);
}

void *ThreadEndCritical(void);
void *ThreadEndCritical(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("ThreadEndCritical", a);
}

void *SetDebuggerNotificationProcs(void *a0, void *a1, void *a2);
void *SetDebuggerNotificationProcs(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("SetDebuggerNotificationProcs", a);
}
