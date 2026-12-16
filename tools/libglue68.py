#!/usr/bin/env python3
"""Writes Ninefold's glue for 68k applications built with Retro68
(original): sdk68k/otglue68k.c (Open Transport) and
sdk68k/threadsglue68k.c (the Thread Manager).

Ninefold answers these calls itself (src/mac68k/opentransport.inc,
src/mac68k/threads.inc). A PowerPC application imports them by name from
the Code Fragment Manager's libraries. A 68k application has no Code
Fragment Manager, so it links this glue instead: a C function for each
call, under the call's name, that puts the call's parameters in a block
of eight long words (each widened to a long) and hands the call's name
and the block to Ninefold with a Device Manager _Control call to
Ninefold's library driver (src/mac68k/lib68.inc: reference number -66,
csCode 'Nf'). The result comes back in D0, and in A0 too: each glue
function returns a pointer, which GCC's m68k convention puts in both, so
it serves callers that expect a number and callers that expect a pointer.

Each call's parameters are given below as their widths: on the 68k a
16-bit or 8-bit parameter takes two bytes of the stack, not four, so the
glue has to know them. They are the widths of the types in Inside
Macintosh's declarations (Networking with Open Transport; Thread
Manager): P a pointer or reference, L a 32-bit number (OTFlags,
OTByteCount, InetHost, OSStatus, OTFieldsType, ThreadID, ThreadStyle,
ThreadOptions, Size ...), W a 16-bit one (OTStructType, InetPort,
ThreadState, a short count), B an 8-bit one (Boolean, OTMemset's fill
byte).

The calls are the ones Ninefold has (OT_FUNCS and THREAD_FUNCS in
src/mac68k/powerpc.inc); this script reads them from there and stops if
one has no widths here.

Usage: python3 tools/libglue68.py ot sdk68k/otglue68k.c
       python3 tools/libglue68.py threads sdk68k/threadsglue68k.c
"""
import re
import sys

REFNUM = -66
CSCODE = 0x4E66        # 'Nf'

OT_ARGS = {
    "InitOpenTransport": "", "InitOpenTransportInContext": "LP",
    "CloseOpenTransport": "", "CloseOpenTransportInContext": "P",
    "OTCreateConfiguration": "P", "OTCloneConfiguration": "P", "OTDestroyConfiguration": "P",
    "OTOpenEndpoint": "PLPP", "OTOpenEndpointInContext": "PLPPP",
    "OTAsyncOpenEndpoint": "PLPPP", "OTAsyncOpenEndpointInContext": "PLPPPP",
    "OTOpenInternetServices": "PLP", "OTOpenInternetServicesInContext": "PLPP",
    "OTAsyncOpenInternetServices": "PLPP", "OTAsyncOpenInternetServicesInContext": "PLPPP",
    "OTCloseProvider": "P",
    # Open Transport's private entry points, as Aura's ot.h declares them (0.73)
    "InitOpenTransportPriv": "LP", "CloseOpenTransportPriv": "P",
    "OTAsyncOpenEndpointPriv": "PLPPPP", "OTAsyncOpenInternetServicesPriv": "PLPPP",
    "OTCloseProviderPriv": "PP",
    "OTSetSynchronous": "P", "OTSetAsynchronous": "P", "OTIsSynchronous": "P",
    "OTSetBlocking": "P", "OTSetNonBlocking": "P", "OTIsBlocking": "P",
    "OTInstallNotifier": "PPP", "OTRemoveNotifier": "P", "OTUseSyncIdleEvents": "PB",
    "OTAckSends": "P", "OTDontAckSends": "P", "OTIsAckingSends": "P",
    "OTEnterNotifier": "P", "OTLeaveNotifier": "P", "OTCancelSynchronousCalls": "PL",
    "OTBind": "PPP", "OTUnbind": "P", "OTConnect": "PPP", "OTRcvConnect": "PP",
    "OTListen": "PP", "OTAccept": "PPP", "OTSnd": "PPLL", "OTRcv": "PPLP",
    "OTSndUData": "PP", "OTRcvUData": "PPP", "OTRcvUDErr": "PP",
    "OTSndOrderlyDisconnect": "P", "OTRcvOrderlyDisconnect": "P",
    "OTSndDisconnect": "PP", "OTRcvDisconnect": "PP",
    "OTLook": "P", "OTGetEndpointState": "P", "OTCountDataBytes": "PP",
    "OTGetEndpointInfo": "PP", "OTGetProtAddress": "PPP",
    "OTAlloc": "PWLP", "OTAllocInContext": "PWLPP", "OTFree": "PW",
    "OTInetStringToAddress": "PPP", "OTInetAddressToName": "PLP",
    "OTInetHostToString": "LP", "OTInetStringToHost": "PP",
    "OTInitInetAddress": "PWL", "OTInitDNSAddress": "PP", "OTInetGetInterfaceInfo": "PL",
    "OTAllocMem": "L", "OTAllocMemInContext": "LP", "OTFreeMem": "P",
    "OTMemcpy": "PPL", "OTMemmove": "PPL", "OTMemset": "PBL", "OTMemzero": "PL", "OTMemcmp": "PPL",
    "OTStrCopy": "PP", "OTStrCat": "PP", "OTStrLength": "P", "OTStrEqual": "PP",
    "OTGetTimeStamp": "P", "OTElapsedMilliseconds": "P", "OTElapsedMicroseconds": "P",
    "OTSubtractTimeStamps": "PPP", "OTTimeStampInMilliseconds": "P", "OTTimeStampInMicroseconds": "P",
    "OTAtomicAdd32": "LP", "OTAtomicAdd16": "LP", "OTAtomicAdd8": "LP",
    "OTLIFOEnqueue": "PP", "OTLIFODequeue": "P", "OTLIFOStealList": "P", "OTReverseList": "P",
    "OTIdle": "", "OTDelay": "L",
}
THREAD_ARGS = {
    "NewThread": "LPPLLPP", "SetThreadScheduler": "P", "SetThreadSwitcher": "LPPB",
    "SetThreadTerminator": "LPP", "CreateThreadPool": "LWL", "GetFreeThreadCount": "LP",
    "GetSpecificFreeThreadCount": "LLP", "GetDefaultThreadStackSize": "LP",
    "ThreadCurrentStackSpace": "LP", "DisposeThread": "LPB", "YieldToThread": "L",
    "YieldToAnyThread": "", "GetThreadCurrentTaskRef": "P", "GetThreadStateGivenTaskRef": "LLP",
    "SetThreadReadyGivenTaskRef": "LL", "GetCurrentThread": "P", "GetThreadState": "LP",
    "SetThreadState": "LWL", "SetThreadStateEndCritical": "LWL", "ThreadBeginCritical": "",
    "ThreadEndCritical": "", "SetDebuggerNotificationProcs": "PPP",
}
LIBS = {"ot": ("OT_FUNCS", OT_ARGS, "Open Transport"), "threads": ("THREAD_FUNCS", THREAD_ARGS, "the Thread Manager")}
CTYPE = {"P": "void *", "L": "unsigned long ", "W": "unsigned short ", "B": "unsigned char "}


def names(macro, path="src/mac68k/powerpc.inc"):
    src = open(path).read()
    m = re.search(r"#define " + macro + r"\(X\)(.*?)\n#define", src, re.S)
    return re.findall(r"X\((\w+)\)", m.group(1))


def main(lib, out):
    macro, ARGS, title = LIBS[lib]
    fns = names(macro)
    missing = [n for n in fns if n not in ARGS]
    if missing:
        sys.exit(f"libglue68: no parameter widths for {', '.join(missing)}")
    lines = [
        "/*",
        f" * {title[0].upper() + title[1:]} for 68k applications on Ninefold: written by",
        f" * tools/libglue68.py (do not edit). Link it with a 68k application that",
        f" * calls {title}. Each function widens its parameters to long",
        " * words and hands them, with its name, to Ninefold's library driver",
        " * with _Control. Original code.",
        " */",
        "",
        "void *nf_lib_call(const char *name, const unsigned long *args) __attribute__((weak));",
        "",
        "__asm__(",
        '    "    .text\\n"',
        '    "    .even\\n"',
        '    "    .weak nf_lib_call\\n"',
        '    "nf_lib_call:\\n"',
        '    "    move.l 4(%sp),%a1\\n"          /* the call\'s name */',
        '    "    move.l 8(%sp),%d0\\n"          /* its eight parameters */',
        '    "    lea -52(%sp),%sp\\n"           /* a parameter block */',
        '    "    clr.l 12(%sp)\\n"              /* ioCompletion */',
        f'    "    move.w #{REFNUM},24(%sp)\\n"          /* ioCRefNum: Ninefold\'s library driver */',
        f'    "    move.w #0x{CSCODE:04X},26(%sp)\\n"      /* csCode */',
        '    "    move.l %a1,28(%sp)\\n"         /* csParam: the name, */',
        '    "    move.l %d0,32(%sp)\\n"         /* the parameters, */',
        '    "    clr.l 36(%sp)\\n"              /* and the result */',
        '    "    move.l %sp,%a0\\n"',
        '    "    .short 0xA004\\n"              /* _Control */',
        '    "    move.l 36(%sp),%d0\\n"',
        '    "    move.l %d0,%a0\\n"             /* a pointer result goes in A0 too */',
        '    "    lea 52(%sp),%sp\\n"',
        '    "    rts\\n"',
        ");",
        "",
    ]
    for n in fns:
        kinds = ARGS[n]
        params = ", ".join(f"{CTYPE[k]}a{i}" for i, k in enumerate(kinds)) or "void"
        vals = ", ".join(f"(unsigned long)a{i}" for i in range(len(kinds))) or "0"
        lines += [
            f"void *{n}({params});",
            f"void *{n}({params})",
            "{",
            f"    const unsigned long a[8] = {{ {vals} }};",
            f'    return nf_lib_call("{n}", a);',
            "}",
            "",
        ]
    open(out, "w").write("\n".join(lines))
    print(f"libglue68: {out}: {len(fns)} calls")


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in LIBS:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
