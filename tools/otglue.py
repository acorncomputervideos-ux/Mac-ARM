#!/usr/bin/env python3
"""Writes sdk68k/otglue68k.c: Open Transport for 68k applications built
with Retro68 (original).

Ninefold answers Open Transport's calls itself (src/mac68k/opentransport.inc).
A PowerPC application imports them by name from the Code Fragment Manager's
libraries. A 68k application has no Code Fragment Manager, so it links this
glue instead: a C function for each call, under the call's name, that puts
the call's parameters in a block of eight long words (each widened to a
long) and hands the call's name and the block to Ninefold with a Device
Manager _Control call to Ninefold's Open Transport driver (reference number
-66, csCode 'Nf'). The result comes back in D0, and in A0 too: each glue
function returns a pointer, which GCC's m68k convention puts in both, so
it serves callers that expect a number and callers that expect a pointer.

Each call's parameters are given below as their widths: on the 68k a
16-bit or 8-bit parameter takes two bytes of the stack, not four, so the
glue has to know them. They are the widths of the types in Inside
Macintosh: Networking with Open Transport's declarations: P a pointer or
reference, L a 32-bit number (OTFlags, OTByteCount, InetHost, OSStatus,
OTFieldsType ...), W a 16-bit one (OTStructType, InetPort), B an 8-bit one
(Boolean, OTMemset's fill byte).

The calls are the ones Ninefold has (OT_FUNCS in src/mac68k/powerpc.inc);
this script reads them from there and stops if one has no widths here.

Usage: python3 tools/otglue.py sdk68k/otglue68k.c
"""
import re
import sys

REFNUM = -66
CSCODE = 0x4E66        # 'Nf'

ARGS = {
    "InitOpenTransport": "", "InitOpenTransportInContext": "LP",
    "CloseOpenTransport": "", "CloseOpenTransportInContext": "P",
    "OTCreateConfiguration": "P", "OTCloneConfiguration": "P", "OTDestroyConfiguration": "P",
    "OTOpenEndpoint": "PLPP", "OTOpenEndpointInContext": "PLPPP",
    "OTAsyncOpenEndpoint": "PLPPP", "OTAsyncOpenEndpointInContext": "PLPPPP",
    "OTOpenInternetServices": "PLP", "OTOpenInternetServicesInContext": "PLPP",
    "OTAsyncOpenInternetServices": "PLPP", "OTAsyncOpenInternetServicesInContext": "PLPPP",
    "OTCloseProvider": "P",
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
CTYPE = {"P": "void *", "L": "unsigned long ", "W": "unsigned short ", "B": "unsigned char "}


def names(path="src/mac68k/powerpc.inc"):
    src = open(path).read()
    m = re.search(r"#define OT_FUNCS\(X\)(.*?)\n\n", src, re.S)
    return re.findall(r"X\((\w+)\)", m.group(1))


def main(out):
    fns = names()
    missing = [n for n in fns if n not in ARGS]
    if missing:
        sys.exit(f"otglue: no parameter widths for {', '.join(missing)}")
    lines = [
        "/*",
        " * Open Transport for 68k applications on Ninefold: written by",
        " * tools/otglue.py (do not edit). Link it with a 68k application that",
        " * calls Open Transport. Each function widens its parameters to long",
        " * words and hands them, with its name, to Ninefold's Open Transport",
        " * driver with _Control. Original code.",
        " */",
        "",
        "void *nf_ot_call(const char *name, const unsigned long *args);",
        "",
        "__asm__(",
        '    "    .text\\n"',
        '    "    .even\\n"',
        '    "    .globl nf_ot_call\\n"',
        '    "nf_ot_call:\\n"',
        '    "    move.l 4(%sp),%a1\\n"          /* the call\'s name */',
        '    "    move.l 8(%sp),%d0\\n"          /* its eight parameters */',
        '    "    lea -52(%sp),%sp\\n"           /* a parameter block */',
        '    "    clr.l 12(%sp)\\n"              /* ioCompletion */',
        f'    "    move.w #{REFNUM},24(%sp)\\n"          /* ioCRefNum: Ninefold\'s Open Transport */',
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
            f'    return nf_ot_call("{n}", a);',
            "}",
            "",
        ]
    open(out, "w").write("\n".join(lines))
    print(f"otglue: {out}: {len(fns)} calls")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
