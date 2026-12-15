/*
 * Open Transport's core interface, for 68k programs built with Retro68 to
 * run on Ninefold. Original declarations, written from "Inside Macintosh:
 * Networking with Open Transport": the names, layouts and values are the
 * book's (Retro68's Multiversal Interfaces have no Open Transport). Only
 * what Ninefold implements is here, and nothing whose value the book
 * doesn't give.
 *
 * The functions are Ninefold's glue (sdk68k/otglue68k.c, written by
 * tools/libglue68.py): link it with the program. Each hands its call to
 * Ninefold, which does the work (src/mac68k/opentransport.inc).
 */
#ifndef __OPENTRANSPORT__
#define __OPENTRANSPORT__
#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *ProviderRef;
typedef void *EndpointRef;
typedef void *MapperRef;
typedef void *OTConfigurationRef;
typedef void *OTClientContextPtr;
typedef UInt32 OTEventCode;
typedef SInt32 OTResult;
typedef UInt32 OTFlags;
typedef UInt32 OTByteCount;
typedef UInt32 OTOpenFlags;
typedef SInt32 OTReason;
typedef UInt16 OTStructType;
typedef UInt32 OTFieldsType;
typedef pascal void (*OTNotifyProcPtr)(void *contextPtr, OTEventCode code, OTResult result, void *cookie);

#define kOTInvalidEndpointRef ((EndpointRef)0)
#define kOTInvalidProviderRef ((ProviderRef)0)

typedef struct TNetbuf { OTByteCount maxlen, len; UInt8 *buf; } TNetbuf;
typedef struct TBind { TNetbuf addr; OTByteCount qlen; } TBind;
typedef struct TCall { TNetbuf addr, opt, udata; SInt32 sequence; } TCall;
typedef struct TUnitData { TNetbuf addr, opt, udata; } TUnitData;
typedef struct TDiscon { TNetbuf udata; OTReason reason; SInt32 sequence; } TDiscon;
typedef struct TEndpointInfo {
    SInt32 addr, options, tsdu, etsdu, connect, discon;
    UInt32 servtype, flags;
} TEndpointInfo;
typedef struct OTLink { struct OTLink *fNext; } OTLink;
typedef struct OTLIFO { OTLink *fHead; } OTLIFO;
typedef struct OTTimeStamp { UInt32 hi, lo; } OTTimeStamp;

enum { gestaltOpenTptVersions = 'otvr' };
enum {
    gestaltOpenTptPresentMask = 0x00000001, gestaltOpenTptLoadedMask = 0x00000002,
    gestaltOpenTptTCPPresentMask = 0x00000010, gestaltOpenTptTCPLoadedMask = 0x00000020,
};
enum { kInitOTForApplicationMask = 1 };

/* endpoint states */
enum { T_UNINIT = 0, T_UNBND = 1, T_IDLE = 2, T_OUTCON = 3, T_INCON = 4, T_DATAXFER = 5, T_OUTREL = 6,
       T_INREL = 7 };
/* events: what OTLook returns and a notifier is told */
enum { T_LISTEN = 0x0001, T_CONNECT = 0x0002, T_DATA = 0x0004, T_EXDATA = 0x0008, T_DISCONNECT = 0x0010,
       T_ERROR = 0x0020, T_UDERR = 0x0040, T_ORDREL = 0x0080, T_GODATA = 0x0100, T_PASSCON = 0x1000 };
/* completion events */
enum {
    T_BINDCOMPLETE = 0x20000001, T_UNBINDCOMPLETE = 0x20000002, T_ACCEPTCOMPLETE = 0x20000003,
    T_DISCONNECTCOMPLETE = 0x20000005, T_OPENCOMPLETE = 0x20000007, T_GETPROTADDRCOMPLETE = 0x20000008,
    T_GETINFOCOMPLETE = 0x2000000A, kOTSyncIdleEvent = 0x20000011,
};
/* OTAlloc's structure types and fields */
enum { T_BIND = 1, T_OPTMGMT = 2, T_CALL = 3, T_DIS = 4, T_UNITDATA = 5, T_UDERROR = 6, T_INFO = 7 };
enum { T_ADDR = 0x01, T_OPT = 0x02, T_UDATA = 0x04, T_ALL = 0xFFFF };
/* OTSnd and OTRcv flags */
enum { T_MORE = 0x0001 };
/* results (those Ninefold gives: src/mac68k/opentransport.inc) */
enum {
    kOTNoError = 0, kOTBadAddressErr = -3150, kOTBadReferenceErr = -3153, kOTOutStateErr = -3155,
    kOTBadSequenceErr = -3156, kOTLookErr = -3158, kOTBufferOverflowErr = -3160, kOTFlowErr = -3161,
    kOTNoDataErr = -3162, kOTNoDisconnectErr = -3163, kOTNoUDErrErr = -3164, kOTNoReleaseErr = -3166,
    kOTNotSupportedErr = -3167, kOTStateChangeErr = -3168, kOTNoStructureTypeErr = -3169, kOTBadNameErr = -3170,
    kOTAddressBusyErr = -3172, kOTCanceledErr = -3180, kOTNotFoundErr = -3201, kOTOutOfMemoryErr = -3211,
};

/* starting and stopping */
OSStatus InitOpenTransport(void);
void CloseOpenTransport(void);
OSStatus InitOpenTransportInContext(UInt32 flags, OTClientContextPtr *outContext);
void CloseOpenTransportInContext(OTClientContextPtr context);

/* configurations and providers */
OTConfigurationRef OTCreateConfiguration(const char *path);
OTConfigurationRef OTCloneConfiguration(OTConfigurationRef cfig);
void OTDestroyConfiguration(OTConfigurationRef cfig);
OSStatus OTCloseProvider(ProviderRef ref);
OSStatus OTSetSynchronous(ProviderRef ref);
OSStatus OTSetAsynchronous(ProviderRef ref);
Boolean OTIsSynchronous(ProviderRef ref);
OSStatus OTSetBlocking(ProviderRef ref);
OSStatus OTSetNonBlocking(ProviderRef ref);
Boolean OTIsBlocking(ProviderRef ref);
OSStatus OTInstallNotifier(ProviderRef ref, OTNotifyProcPtr proc, void *contextPtr);
void OTRemoveNotifier(ProviderRef ref);
OSStatus OTUseSyncIdleEvents(ProviderRef ref, Boolean useEvents);
OSStatus OTCancelSynchronousCalls(ProviderRef ref, OSStatus err);

/* endpoints */
EndpointRef OTOpenEndpoint(OTConfigurationRef cfig, OTOpenFlags oflag, TEndpointInfo *info, OSStatus *err);
OSStatus OTAsyncOpenEndpoint(OTConfigurationRef cfig, OTOpenFlags oflag, TEndpointInfo *info,
                             OTNotifyProcPtr proc, void *contextPtr);
OSStatus OTBind(EndpointRef ref, TBind *reqAddr, TBind *retAddr);
OSStatus OTUnbind(EndpointRef ref);
OSStatus OTConnect(EndpointRef ref, TCall *sndCall, TCall *rcvCall);
OSStatus OTRcvConnect(EndpointRef ref, TCall *call);
OSStatus OTListen(EndpointRef ref, TCall *call);
OSStatus OTAccept(EndpointRef listener, EndpointRef worker, TCall *call);
OTResult OTSnd(EndpointRef ref, void *buf, OTByteCount nbytes, OTFlags flags);
OTResult OTRcv(EndpointRef ref, void *buf, OTByteCount nbytes, OTFlags *flags);
OSStatus OTSndUData(EndpointRef ref, TUnitData *udata);
OSStatus OTRcvUData(EndpointRef ref, TUnitData *udata, OTFlags *flags);
OSStatus OTSndOrderlyDisconnect(EndpointRef ref);
OSStatus OTRcvOrderlyDisconnect(EndpointRef ref);
OSStatus OTSndDisconnect(EndpointRef ref, TCall *call);
OSStatus OTRcvDisconnect(EndpointRef ref, TDiscon *discon);
OTResult OTLook(EndpointRef ref);
OTResult OTGetEndpointState(EndpointRef ref);
OSStatus OTGetProtAddress(EndpointRef ref, TBind *boundAddr, TBind *peerAddr);
void *OTAlloc(EndpointRef ref, OTStructType structType, OTFieldsType fields, OSStatus *err);
OTResult OTFree(void *ptr, OTStructType structType);

/* utilities */
void *OTAllocMem(OTByteCount size);
void OTFreeMem(void *mem);
void OTMemcpy(void *dest, const void *src, OTByteCount n);
void OTMemmove(void *dest, const void *src, OTByteCount n);
void OTMemzero(void *mem, OTByteCount n);
void OTMemset(void *mem, UInt8 fill, OTByteCount n);
Boolean OTMemcmp(const void *a, const void *b, OTByteCount n);
void OTStrCopy(char *dest, const char *src);
void OTStrCat(char *dest, const char *src);
OTByteCount OTStrLength(const char *s);
Boolean OTStrEqual(const char *a, const char *b);
OTTimeStamp *OTGetTimeStamp(OTTimeStamp *t);
UInt32 OTElapsedMilliseconds(OTTimeStamp *start);
UInt32 OTElapsedMicroseconds(OTTimeStamp *start);
SInt32 OTAtomicAdd32(SInt32 add, SInt32 *where);
void OTLIFOEnqueue(OTLIFO *list, OTLink *link);
OTLink *OTLIFODequeue(OTLIFO *list);
OTLink *OTLIFOStealList(OTLIFO *list);
OTLink *OTReverseList(OTLink *first);
void OTIdle(void);

#ifdef __cplusplus
}
#endif
#endif
