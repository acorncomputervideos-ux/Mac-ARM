/*
 * AddressXlation.h, for 68k and PowerPC programs built with Retro68 that
 * use MacTCP's name resolver. Original (since 0.65). The Multiversal
 * Interfaces don't declare the resolver; this declares what a program
 * needs to call it: the selectors, struct hostInfo, the result routine
 * and the calls, under Apple's names and Apple's guard, so a program's
 * own copy of Apple's header after this one adds nothing. The selector
 * numbers and the layout of hostInfo were checked against the interfaces
 * the resolver glue (dnr.c) is used with; no text of them is used, and
 * the layout is asserted below.
 *
 * The calls themselves are in the program: Apple's dnr.c (shipped with
 * programs, not with Ninefold), or the program's own code that loads the
 * 'dnrp' code from the System resources the same way (Relay, an
 * original sample, does: apps68k/retro68/relay/relay.c). Ninefold answers
 * them in its MacTCP driver (src/mac68k/mactcp.inc; docs/MAC68K.md).
 */
#ifndef __ADDRESSXLATION__
#define __ADDRESSXLATION__
#include <MacTCP.h>

enum { NUM_ALT_ADDRS = 4 };

#pragma pack(push, 2)
typedef struct hostInfo {
    long rtnCode;                       /* noErr, cacheFault while asking, or why not */
    char cname[255];                    /* the name, NUL-ended */
    SInt8 filler;
    unsigned long addr[NUM_ALT_ADDRS];  /* addr[0] is the address */
} hostInfo;
#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(hostInfo) == 276, "hostInfo is 276 bytes");
#else
_Static_assert(sizeof(hostInfo) == 276, "hostInfo is 276 bytes");
#endif

/* the resolver code's selectors: its first argument */
enum {
    OPENRESOLVER = 1, CLOSERESOLVER = 2, STRTOADDR = 3, ADDRTOSTR = 4,
    ENUMCACHE = 5, ADDRTONAME = 6, HXINFO = 7, MXINFO = 8
};

/* the result routine: called with the answer when StrToAddr returned
 * cacheFault (Ninefold: between slices of the program's code) */
typedef pascal void (*ResultProcPtr)(struct hostInfo *hostInfoPtr, Ptr userDataPtr);
#if TARGET_RT_MAC_CFM
typedef UniversalProcPtr ResultUPP;
enum { uppResultProcInfo = 0x03C0 };   /* Pascal: two 4-byte arguments */
#define NewResultUPP(proc) ((ResultUPP)NewRoutineDescriptor((ProcPtr)(proc), uppResultProcInfo, GetCurrentArchitecture()))
#else
typedef ResultProcPtr ResultUPP;
#define NewResultUPP(proc) ((ResultUPP)(proc))
#endif
#define NewResultProc(proc) NewResultUPP(proc)

/* the other result routines (EnumCache's, and HInfo's and MXInfo's) */
typedef struct HInfoRec { char cpuType[30]; char osType[30]; } HInfoRec;
typedef struct MXRec { unsigned short preference; char exchange[255]; } MXRec;
#pragma pack(push, 2)
typedef struct returnRec {
    long rtnCode;
    char cname[255];
    SInt8 filler;
    union { unsigned long addr[NUM_ALT_ADDRS]; struct HInfoRec hinfo; struct MXRec mx; } rdata;
} returnRec;
typedef struct cacheEntryRecord {
    char *cname;
    unsigned short ctype, cacheClass;
    unsigned long ttl;
    union { char *name; ip_addr addr; } rdata;
} cacheEntryRecord;
#pragma pack(pop)
typedef pascal void (*EnumResultProcPtr)(struct cacheEntryRecord *cacheEntryRecordPtr, Ptr userDataPtr);
typedef pascal void (*ResultProc2ProcPtr)(struct returnRec *returnRecPtr, Ptr userDataPtr);
#if TARGET_RT_MAC_CFM
typedef UniversalProcPtr EnumResultUPP;
typedef UniversalProcPtr ResultProc2UPP;
#define NewEnumResultUPP(proc) ((EnumResultUPP)NewRoutineDescriptor((ProcPtr)(proc), uppResultProcInfo, GetCurrentArchitecture()))
#define NewResultProc2UPP(proc) ((ResultProc2UPP)NewRoutineDescriptor((ProcPtr)(proc), uppResultProcInfo, GetCurrentArchitecture()))
#else
typedef EnumResultProcPtr EnumResultUPP;
typedef ResultProc2ProcPtr ResultProc2UPP;
#define NewEnumResultUPP(proc) ((EnumResultUPP)(proc))
#define NewResultProc2UPP(proc) ((ResultProc2UPP)(proc))
#endif
#define NewEnumResultProc(proc) NewEnumResultUPP(proc)
#define NewResultProc2Proc(proc) NewResultProc2UPP(proc)

/* Calling the 'dnrp' code, for resolver glue such as dnr.c, which keeps
 * it in a ProcPtr: as C calls a function (the selector, then the
 * arguments; an OSErr back). The Multiversal Interfaces' ProcPtr isn't a
 * function C can call, so on the 68k these name the function type; for
 * the PowerPC they go through Mixed Mode, with procInfos that say C, a
 * 2-byte result and 4-byte arguments. */
#if TARGET_RT_MAC_CFM
enum {
    uppOpenResolverProcInfo = 0x03E1, uppCloseResolverProcInfo = 0x00E1, uppStrToAddrProcInfo = 0xFFE1,
    uppAddrToStrProcInfo = 0x0FE1, uppEnumCacheProcInfo = 0x0FE1, uppAddrToNameProcInfo = 0xFFE1,
    uppHInfoProcInfo = 0xFFE1, uppMXInfoProcInfo = 0xFFE1
};
#define NF_DNR_CALL(r, info, ...) ((OSErr)CallUniversalProc((UniversalProcPtr)(r), (info), __VA_ARGS__))
#define CallOpenResolverProc(r, sel, name) NF_DNR_CALL(r, uppOpenResolverProcInfo, (sel), (name))
#define CallCloseResolverProc(r, sel) NF_DNR_CALL(r, uppCloseResolverProcInfo, (sel))
#define CallStrToAddrProc(r, sel, name, info, proc, user) NF_DNR_CALL(r, uppStrToAddrProcInfo, (sel), (name), (info), (proc), (user))
#define CallAddrToStrProc(r, sel, addr, str) NF_DNR_CALL(r, uppAddrToStrProcInfo, (sel), (addr), (str))
#define CallEnumCacheProc(r, sel, proc, user) NF_DNR_CALL(r, uppEnumCacheProcInfo, (sel), (proc), (user))
#define CallAddrToNameProc(r, sel, addr, info, proc, user) NF_DNR_CALL(r, uppAddrToNameProcInfo, (sel), (addr), (info), (proc), (user))
#define CallHInfoProc(r, sel, name, rec, proc, user) NF_DNR_CALL(r, uppHInfoProcInfo, (sel), (name), (rec), (proc), (user))
#define CallMXInfoProc(r, sel, name, rec, proc, user) NF_DNR_CALL(r, uppMXInfoProcInfo, (sel), (name), (rec), (proc), (user))
#else
typedef OSErr (*NFDnrProcPtr)(long selector, ...);
#define NF_DNR_CALL(r, ...) ((*(NFDnrProcPtr)(void *)(r))(__VA_ARGS__))
#define CallOpenResolverProc(r, sel, name) NF_DNR_CALL(r, (long)(sel), (name))
#define CallCloseResolverProc(r, sel) NF_DNR_CALL(r, (long)(sel))
#define CallStrToAddrProc(r, sel, name, info, proc, user) NF_DNR_CALL(r, (long)(sel), (name), (info), (proc), (user))
#define CallAddrToStrProc(r, sel, addr, str) NF_DNR_CALL(r, (long)(sel), (addr), (str))
#define CallEnumCacheProc(r, sel, proc, user) NF_DNR_CALL(r, (long)(sel), (proc), (user))
#define CallAddrToNameProc(r, sel, addr, info, proc, user) NF_DNR_CALL(r, (long)(sel), (addr), (info), (proc), (user))
#define CallHInfoProc(r, sel, name, rec, proc, user) NF_DNR_CALL(r, (long)(sel), (name), (rec), (proc), (user))
#define CallMXInfoProc(r, sel, name, rec, proc, user) NF_DNR_CALL(r, (long)(sel), (name), (rec), (proc), (user))
#endif

#ifdef __cplusplus
extern "C" {
#endif
OSErr OpenResolver(char *fileName);
OSErr CloseResolver(void);
OSErr StrToAddr(char *hostName, struct hostInfo *rtnStruct, ResultUPP resultproc, Ptr userDataPtr);
OSErr AddrToStr(unsigned long addr, char *addrStr);
OSErr EnumCache(EnumResultUPP resultproc, Ptr userDataPtr);
OSErr AddrToName(ip_addr addr, struct hostInfo *rtnStruct, ResultUPP resultproc, Ptr userDataPtr);
OSErr HInfo(char *hostName, struct returnRec *returnRecPtr, ResultProc2UPP resultProc, Ptr userDataPtr);
OSErr MXInfo(char *hostName, struct returnRec *returnRecPtr, ResultProc2UPP resultProc, Ptr userDataPtr);
#ifdef __cplusplus
}
#endif

#endif
