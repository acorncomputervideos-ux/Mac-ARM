/*
 * The parts of Open Transport's interface Wire uses, declared from Inside
 * Macintosh: Networking with Open Transport (original; Retro68's headers
 * have no Open Transport). Names, layouts and values are the book's.
 */
#ifndef WIRE_OT_H
#define WIRE_OT_H
#include <MacTypes.h>

typedef void *EndpointRef;
typedef void *InetSvcRef;
typedef void *OTConfigurationRef;
typedef void *OTClientContextPtr;
typedef UInt32 OTEventCode;
typedef SInt32 OTResult;
typedef UInt32 InetHost;
typedef UInt16 InetPort;
typedef pascal void (*OTNotifyProcPtr)(void *context, OTEventCode code, OTResult result, void *cookie);

typedef struct TNetbuf { UInt32 maxlen, len; UInt8 *buf; } TNetbuf;
typedef struct TBind { TNetbuf addr; UInt32 qlen; } TBind;
typedef struct TCall { TNetbuf addr, opt, udata; SInt32 sequence; } TCall;
typedef struct TUnitData { TNetbuf addr, opt, udata; } TUnitData;
typedef struct TDiscon { TNetbuf udata; SInt32 reason, sequence; } TDiscon;
typedef struct TEndpointInfo { SInt32 addr, options, tsdu, etsdu, connect, discon; UInt32 servtype, flags; } TEndpointInfo;
typedef struct InetAddress { UInt16 fAddressType; InetPort fPort; InetHost fHost; UInt8 fUnused[8]; } InetAddress;
typedef struct DNSAddress { UInt16 fAddressType; char fName[256]; } DNSAddress;
typedef struct InetHostInfo { char name[256]; InetHost addrs[10]; } InetHostInfo;
typedef struct InetInterfaceInfo {
    InetHost fAddress, fNetmask, fBroadcastAddr, fDefaultGatewayAddr, fDNSAddr;
    UInt16 fVersion, fHWAddrLen;
    UInt8 *fHWAddr;
    UInt32 fIfMTU;
    UInt8 *fReservedPtrs[2];
    char fDomainName[256];
    UInt32 fIPSecondaryCount;
    UInt8 fReserved[252];
} InetInterfaceInfo;
typedef struct OTLink { struct OTLink *fNext; } OTLink;
typedef struct OTLIFO { OTLink *fHead; } OTLIFO;
typedef struct OTTimeStamp { UInt32 hi, lo; } OTTimeStamp;

enum { AF_INET = 2, AF_DNS = 42 };
enum { kInitOTForApplicationMask = 1 };
#define kDefaultInternetServicesPath ((OTConfigurationRef)-3L)
enum { T_UNBND = 1, T_IDLE = 2, T_OUTCON = 3, T_INCON = 4, T_DATAXFER = 5, T_OUTREL = 6, T_INREL = 7 };
enum { T_LISTEN = 1, T_CONNECT = 2, T_DATA = 4, T_DISCONNECT = 0x10, T_ORDREL = 0x80, T_GODATA = 0x100,
       T_PASSCON = 0x1000 };
enum { T_BINDCOMPLETE = 0x20000001, T_ACCEPTCOMPLETE = 0x20000003, T_OPENCOMPLETE = 0x20000007 };
enum { T_BIND = 1, T_CALL = 3, T_DIS = 4, T_UNITDATA = 5 };
enum { T_ADDR = 1, T_OPT = 2, T_UDATA = 4, T_ALL = 0xffff };
enum { kOTNoError = 0, kOTLookErr = -3158, kOTFlowErr = -3161, kOTNoDataErr = -3162, kOTBadNameErr = -3170 };

/* OTClientLib, OTClientUtilLib, OTInetClientLib (stand-ins: otstubs.c) */
OSStatus InitOpenTransportInContext(UInt32 flags, OTClientContextPtr *outContext);
void CloseOpenTransportInContext(OTClientContextPtr context);
EndpointRef OTOpenEndpointInContext(OTConfigurationRef config, UInt32 oflag, TEndpointInfo *info, OSStatus *err,
                                    OTClientContextPtr context);
OSStatus OTAsyncOpenEndpointInContext(OTConfigurationRef config, UInt32 oflag, TEndpointInfo *info,
                                      OTNotifyProcPtr proc, void *contextPtr, OTClientContextPtr context);
void *OTAllocInContext(EndpointRef ref, UInt16 structType, UInt32 fields, OSStatus *err, OTClientContextPtr context);
void *OTAllocMemInContext(UInt32 size, OTClientContextPtr context);
InetSvcRef OTOpenInternetServicesInContext(OTConfigurationRef config, UInt32 oflag, OSStatus *err,
                                           OTClientContextPtr context);

/* OpenTransportLib */
OTConfigurationRef OTCreateConfiguration(const char *path);
OSStatus OTCloseProvider(void *ref);
OSStatus OTSetSynchronous(void *ref);
OSStatus OTSetAsynchronous(void *ref);
OSStatus OTSetBlocking(void *ref);
OSStatus OTSetNonBlocking(void *ref);
OSStatus OTInstallNotifier(void *ref, OTNotifyProcPtr proc, void *contextPtr);
OSStatus OTBind(EndpointRef ref, TBind *reqAddr, TBind *retAddr);
OSStatus OTConnect(EndpointRef ref, TCall *sndCall, TCall *rcvCall);
OSStatus OTRcvConnect(EndpointRef ref, TCall *call);
OSStatus OTListen(EndpointRef ref, TCall *call);
OSStatus OTAccept(EndpointRef listener, EndpointRef worker, TCall *call);
OTResult OTSnd(EndpointRef ref, void *buf, UInt32 nbytes, UInt32 flags);
OTResult OTRcv(EndpointRef ref, void *buf, UInt32 nbytes, UInt32 *flags);
OSStatus OTSndUData(EndpointRef ref, TUnitData *udata);
OSStatus OTRcvUData(EndpointRef ref, TUnitData *udata, UInt32 *flags);
OSStatus OTSndOrderlyDisconnect(EndpointRef ref);
OSStatus OTRcvOrderlyDisconnect(EndpointRef ref);
OSStatus OTRcvDisconnect(EndpointRef ref, TDiscon *discon);
OTResult OTLook(EndpointRef ref);
OTResult OTGetEndpointState(EndpointRef ref);
OSStatus OTGetProtAddress(EndpointRef ref, TBind *boundAddr, TBind *peerAddr);
OTResult OTFree(void *ptr, UInt16 structType);
void OTFreeMem(void *mem);
void OTMemcpy(void *dest, const void *src, UInt32 n);
void OTMemzero(void *mem, UInt32 n);
Boolean OTMemcmp(const void *a, const void *b, UInt32 n);
void OTStrCopy(char *dest, const char *src);
void OTStrCat(char *dest, const char *src);
UInt32 OTStrLength(const char *s);
Boolean OTStrEqual(const char *a, const char *b);
OTTimeStamp *OTGetTimeStamp(OTTimeStamp *t);
UInt32 OTElapsedMilliseconds(OTTimeStamp *start);
SInt32 OTAtomicAdd32(SInt32 add, SInt32 *where);
void OTLIFOEnqueue(OTLIFO *list, OTLink *link);
OTLink *OTLIFODequeue(OTLIFO *list);
OTLink *OTLIFOStealList(OTLIFO *list);
OTLink *OTReverseList(OTLink *first);
void OTIdle(void);

/* OpenTptInternetLib */
OSStatus OTInetStringToAddress(InetSvcRef ref, char *name, InetHostInfo *hinfo);
void OTInetHostToString(InetHost host, char *s);
OSStatus OTInetStringToHost(const char *s, InetHost *host);
void OTInitInetAddress(InetAddress *addr, InetPort port, InetHost host);
UInt32 OTInitDNSAddress(DNSAddress *addr, char *str);
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *info, SInt32 index);

#endif
