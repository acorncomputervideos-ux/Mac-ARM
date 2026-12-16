/*
 * MacTCP.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original. The Multiversal Interfaces (which Retro68
 * uses) declare MacTCP's TCP parameter blocks; this adds the names
 * they lack (the completion routine's), and (since 0.64) UDP's, which they leave out. Ninefold answers MacTCP's calls itself (src/mac68k/mactcp.inc),
 * calling a completion routine with the parameter block in A0 and also on
 * the stack, so a routine declared here, in C, receives it. Its guard is
 * the one Apple's header used, so a program's own copy of that header,
 * after this one, adds nothing.
 */
#ifndef __MACTCP__
#define __MACTCP__
#include <MacTypes.h>

/* The completion routine. The Multiversal Interfaces type a parameter
 * block's ioCompletion as ProcPtr, a routine descriptor pointer, so
 * (since 0.65) the UPP is that type too, as Apple's interfaces had it for
 * the PowerPC, and a program that puts a UPP made by NewTCPIOCompletionUPP
 * in ioCompletion compiles unchanged. On the 68k the UPP is the routine's
 * address; for the PowerPC it is a routine descriptor that says
 * "register-based, the parameter block in A0" ($9802). */
typedef void (*TCPIOCompletionProcPtr)(TCPiopb *iopb);
typedef ProcPtr TCPIOCompletionUPP;
#if TARGET_RT_MAC_CFM
#define NewTCPIOCompletionUPP(proc) \
    ((TCPIOCompletionUPP)NewRoutineDescriptor((ProcPtr)(proc), 0x00009802, GetCurrentArchitecture()))
#define DisposeTCPIOCompletionUPP(upp) DisposeRoutineDescriptor((UniversalProcPtr)(upp))
#else
#define NewTCPIOCompletionUPP(proc) ((TCPIOCompletionUPP)(void *)(TCPIOCompletionProcPtr)(proc))
#define DisposeTCPIOCompletionUPP(upp) ((void)(upp))
#endif

/* an IP address, or its four bytes in network order */
typedef struct ip_addrbytes {
    union {
        ip_addr addr;
        UInt8 byte[4];
    } a;
} ip_addrbytes;

/* ---- UDP (since 0.64) ----
 * The csCodes are the Multiversal Interfaces' (their MacTCP definitions
 * number udpCreate 20 to udpMultiRead 29), under the names Apple's
 * interfaces gave them. The parameter blocks below are written for
 * Ninefold: their fields, in order, with their sizes and mac68k
 * alignment, were checked against the MacTCP.h Apple published with its
 * Universal Interfaces, and the offsets are asserted below. No text of
 * Apple's header is used. Ninefold answers UDPCreate, UDPRead,
 * UDPBfrReturn, UDPWrite and UDPRelease (src/mac68k/mactcp.inc); the
 * others return controlErr. */
enum {
    UDPCreate = 20, UDPRead = 21, UDPBfrReturn = 22, UDPWrite = 23, UDPRelease = 24,
    UDPMaxMTUSize = 25, UDPStatus = 26, UDPMultiCreate = 27, UDPMultiSend = 28, UDPMultiRead = 29,
    UDPCtlMax = 29
};
enum { UDPDataArrival = 1, UDPICMPReceived = 2, lastUDPEvent = 32767 };
typedef unsigned short UDPEventCode;
typedef unsigned short udp_port;

/* the notification routine: Pascal, like TCP's, without terminReason */
typedef pascal void (*UDPNotifyProcPtr)(StreamPtr udpStream, unsigned short eventCode, Ptr userDataPtr,
                                        ICMPReport *icmpMsg);
#if TARGET_RT_MAC_CFM
typedef UniversalProcPtr UDPNotifyUPP;
enum { uppUDPNotifyProcInfo = 0x00003EC0 };   /* Pascal; 4, 2, 4 and 4 bytes */
#define NewUDPNotifyUPP(proc) ((UDPNotifyUPP)NewRoutineDescriptor((ProcPtr)(proc), uppUDPNotifyProcInfo, GetCurrentArchitecture()))
#define DisposeUDPNotifyUPP(upp) (DisposeRoutineDescriptor((UniversalProcPtr)(upp)))
#else
typedef UDPNotifyProcPtr UDPNotifyUPP;
#define NewUDPNotifyUPP(proc) ((UDPNotifyUPP)(proc))
#define DisposeUDPNotifyUPP(upp) ((void)(upp))
#endif
#define NewUDPNotifyProc(proc) NewUDPNotifyUPP(proc)

struct UDPiopb;
typedef void (*UDPIOCompletionProcPtr)(struct UDPiopb *iopb);
typedef UDPIOCompletionProcPtr UDPIOCompletionUPP;
#define NewUDPIOCompletionUPP(proc) ((UDPIOCompletionUPP)(proc))
#define DisposeUDPIOCompletionUPP(upp) ((void)(upp))
#define NewUDPIOCompletionProc(proc) NewUDPIOCompletionUPP(proc)

#pragma pack(push, 2)
/* UDPCreate and UDPRelease */
typedef struct UDPCreatePB {
    Ptr rcvBuff;                    /* 0: the stream's receive buffer */
    unsigned long rcvBuffLen;       /* 4 */
    UDPNotifyUPP notifyProc;        /* 8 */
    unsigned short localPort;       /* 12: 0 asks for one; the port is returned */
    Ptr userDataPtr;                /* 14 */
    udp_port endingPort;            /* 18: UDPMultiCreate */
} UDPCreatePB;
/* UDPWrite */
typedef struct UDPSendPB {
    unsigned short reserved;        /* 0 */
    ip_addr remoteHost;             /* 2 */
    udp_port remotePort;            /* 6 */
    Ptr wdsPtr;                     /* 8: a write data structure, as for TCPSend */
    Boolean checkSum;               /* 12 */
    SInt8 filler;                   /* 13 */
    unsigned short sendLength;      /* 14 */
    Ptr userDataPtr;                /* 16 */
    udp_port localPort;             /* 20: UDPMultiSend */
} UDPSendPB;
/* UDPRead and UDPBfrReturn */
typedef struct UDPReceivePB {
    unsigned short timeOut;         /* 0: seconds */
    ip_addr remoteHost;             /* 2: who sent it */
    udp_port remotePort;            /* 6 */
    Ptr rcvBuff;                    /* 8: the datagram, in the stream's buffer */
    unsigned short rcvBuffLen;      /* 12: its length */
    unsigned short secondTimeStamp; /* 14 */
    Ptr userDataPtr;                /* 16 */
    ip_addr destHost;               /* 20: UDPMultiRead */
    udp_port destPort;              /* 24 */
} UDPReceivePB;
/* UDPMaxMTUSize */
typedef struct UDPMTUPB {
    unsigned short mtuSize;         /* 0 */
    ip_addr remoteHost;             /* 2 */
    Ptr userDataPtr;                /* 6 */
} UDPMTUPB;

typedef struct UDPiopb {
    SInt8 fill12[12];               /* 0 */
    UDPIOCompletionUPP ioCompletion;    /* 12 */
    short ioResult;                 /* 16 */
    Ptr ioNamePtr;                  /* 18 */
    short ioVRefNum;                /* 22 */
    short ioCRefNum;                /* 24 */
    short csCode;                   /* 26 */
    StreamPtr udpStream;            /* 28 */
    union {                         /* 32 */
        UDPCreatePB create;
        UDPSendPB send;
        UDPReceivePB receive;
        UDPMTUPB mtu;
    } csParam;
} UDPiopb;
#pragma pack(pop)

#ifdef __cplusplus
#define NF_UDP_AT(type, field, at) static_assert(__builtin_offsetof(type, field) == (at), #type "." #field)
#else
#define NF_UDP_AT(type, field, at) _Static_assert(__builtin_offsetof(type, field) == (at), #type "." #field)
#endif
NF_UDP_AT(UDPiopb, ioCompletion, 12);
NF_UDP_AT(UDPiopb, csCode, 26);
NF_UDP_AT(UDPiopb, udpStream, 28);
NF_UDP_AT(UDPiopb, csParam, 32);
NF_UDP_AT(UDPCreatePB, localPort, 12);
NF_UDP_AT(UDPCreatePB, userDataPtr, 14);
NF_UDP_AT(UDPCreatePB, endingPort, 18);
NF_UDP_AT(UDPSendPB, remoteHost, 2);
NF_UDP_AT(UDPSendPB, wdsPtr, 8);
NF_UDP_AT(UDPSendPB, sendLength, 14);
NF_UDP_AT(UDPSendPB, localPort, 20);
NF_UDP_AT(UDPReceivePB, remoteHost, 2);
NF_UDP_AT(UDPReceivePB, rcvBuff, 8);
NF_UDP_AT(UDPReceivePB, rcvBuffLen, 12);
NF_UDP_AT(UDPReceivePB, userDataPtr, 16);
NF_UDP_AT(UDPReceivePB, destPort, 24);
NF_UDP_AT(UDPMTUPB, userDataPtr, 6);
#undef NF_UDP_AT

#endif
