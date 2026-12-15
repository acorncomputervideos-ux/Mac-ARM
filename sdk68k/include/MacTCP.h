/*
 * MacTCP.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original. The Multiversal Interfaces (which Retro68
 * uses) declare MacTCP's parameter blocks; this adds the two names they
 * lack. Ninefold answers MacTCP's calls itself (src/mac68k/mactcp.inc),
 * calling a completion routine with the parameter block in A0 and also on
 * the stack, so a routine declared here, in C, receives it. Its guard is
 * the one Apple's header used, so a program's own copy of that header,
 * after this one, adds nothing.
 */
#ifndef __MACTCP__
#define __MACTCP__
#include <MacTypes.h>

typedef void (*TCPIOCompletionProcPtr)(TCPiopb *iopb);
typedef TCPIOCompletionProcPtr TCPIOCompletionUPP;
#define NewTCPIOCompletionUPP(proc) ((TCPIOCompletionUPP)(proc))
#define DisposeTCPIOCompletionUPP(upp) ((void)(upp))

/* an IP address, or its four bytes in network order */
typedef struct ip_addrbytes {
    union {
        ip_addr addr;
        UInt8 byte[4];
    } a;
} ip_addrbytes;

#endif
