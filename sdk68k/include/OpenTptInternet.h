/*
 * Open Transport's TCP/IP interface, for 68k programs built with Retro68
 * to run on Ninefold. Original declarations, written from "Inside
 * Macintosh: Networking with Open Transport" (names, layouts and values
 * are the book's); the functions are Ninefold's glue (sdk68k/otglue68k.c).
 */
#ifndef __OPENTPTINTERNET__
#define __OPENTPTINTERNET__
#include <OpenTransport.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *InetSvcRef;
typedef UInt32 InetHost;
typedef UInt16 InetPort;

#define kTCPName "tcp"
#define kUDPName "udp"
#define kDNRName "dnr"
#define kDefaultInternetServicesPath ((OTConfigurationRef)-3L)

enum { AF_INET = 2, AF_DNS = 42 };
enum { T_DNRSTRINGTOADDRCOMPLETE = 0x10000001 };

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

InetSvcRef OTOpenInternetServices(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus *err);
OSStatus OTAsyncOpenInternetServices(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyProcPtr proc,
                                     void *contextPtr);
OSStatus OTInetStringToAddress(InetSvcRef ref, char *name, InetHostInfo *hinfo);
void OTInetHostToString(InetHost host, char *s);
OSStatus OTInetStringToHost(const char *s, InetHost *host);
void OTInitInetAddress(InetAddress *addr, InetPort port, InetHost host);
OTByteCount OTInitDNSAddress(DNSAddress *addr, char *str);
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *info, SInt32 index);

#ifdef __cplusplus
}
#endif
#endif
