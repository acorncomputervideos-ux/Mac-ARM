/*
 * Open Transport for 68k applications on Ninefold: written by
 * tools/libglue68.py (do not edit). Link it with a 68k application that
 * calls Open Transport. Each function widens its parameters to long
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

void *InitOpenTransport(void);
void *InitOpenTransport(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("InitOpenTransport", a);
}

void *InitOpenTransportInContext(unsigned long a0, void *a1);
void *InitOpenTransportInContext(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("InitOpenTransportInContext", a);
}

void *CloseOpenTransport(void);
void *CloseOpenTransport(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("CloseOpenTransport", a);
}

void *CloseOpenTransportInContext(void *a0);
void *CloseOpenTransportInContext(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("CloseOpenTransportInContext", a);
}

void *OTCreateConfiguration(void *a0);
void *OTCreateConfiguration(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTCreateConfiguration", a);
}

void *OTCloneConfiguration(void *a0);
void *OTCloneConfiguration(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTCloneConfiguration", a);
}

void *OTDestroyConfiguration(void *a0);
void *OTDestroyConfiguration(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTDestroyConfiguration", a);
}

void *OTOpenEndpoint(void *a0, unsigned long a1, void *a2, void *a3);
void *OTOpenEndpoint(void *a0, unsigned long a1, void *a2, void *a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTOpenEndpoint", a);
}

void *OTOpenEndpointInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4);
void *OTOpenEndpointInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4 };
    return nf_lib_call("OTOpenEndpointInContext", a);
}

void *OTAsyncOpenEndpoint(void *a0, unsigned long a1, void *a2, void *a3, void *a4);
void *OTAsyncOpenEndpoint(void *a0, unsigned long a1, void *a2, void *a3, void *a4)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4 };
    return nf_lib_call("OTAsyncOpenEndpoint", a);
}

void *OTAsyncOpenEndpointInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4, void *a5);
void *OTAsyncOpenEndpointInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4, void *a5)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4, (unsigned long)a5 };
    return nf_lib_call("OTAsyncOpenEndpointInContext", a);
}

void *OTOpenInternetServices(void *a0, unsigned long a1, void *a2);
void *OTOpenInternetServices(void *a0, unsigned long a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTOpenInternetServices", a);
}

void *OTOpenInternetServicesInContext(void *a0, unsigned long a1, void *a2, void *a3);
void *OTOpenInternetServicesInContext(void *a0, unsigned long a1, void *a2, void *a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTOpenInternetServicesInContext", a);
}

void *OTAsyncOpenInternetServices(void *a0, unsigned long a1, void *a2, void *a3);
void *OTAsyncOpenInternetServices(void *a0, unsigned long a1, void *a2, void *a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTAsyncOpenInternetServices", a);
}

void *OTAsyncOpenInternetServicesInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4);
void *OTAsyncOpenInternetServicesInContext(void *a0, unsigned long a1, void *a2, void *a3, void *a4)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4 };
    return nf_lib_call("OTAsyncOpenInternetServicesInContext", a);
}

void *OTCloseProvider(void *a0);
void *OTCloseProvider(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTCloseProvider", a);
}

void *OTSetSynchronous(void *a0);
void *OTSetSynchronous(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTSetSynchronous", a);
}

void *OTSetAsynchronous(void *a0);
void *OTSetAsynchronous(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTSetAsynchronous", a);
}

void *OTIsSynchronous(void *a0);
void *OTIsSynchronous(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTIsSynchronous", a);
}

void *OTSetBlocking(void *a0);
void *OTSetBlocking(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTSetBlocking", a);
}

void *OTSetNonBlocking(void *a0);
void *OTSetNonBlocking(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTSetNonBlocking", a);
}

void *OTIsBlocking(void *a0);
void *OTIsBlocking(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTIsBlocking", a);
}

void *OTInstallNotifier(void *a0, void *a1, void *a2);
void *OTInstallNotifier(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTInstallNotifier", a);
}

void *OTRemoveNotifier(void *a0);
void *OTRemoveNotifier(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTRemoveNotifier", a);
}

void *OTUseSyncIdleEvents(void *a0, unsigned char a1);
void *OTUseSyncIdleEvents(void *a0, unsigned char a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTUseSyncIdleEvents", a);
}

void *OTAckSends(void *a0);
void *OTAckSends(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTAckSends", a);
}

void *OTDontAckSends(void *a0);
void *OTDontAckSends(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTDontAckSends", a);
}

void *OTIsAckingSends(void *a0);
void *OTIsAckingSends(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTIsAckingSends", a);
}

void *OTEnterNotifier(void *a0);
void *OTEnterNotifier(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTEnterNotifier", a);
}

void *OTLeaveNotifier(void *a0);
void *OTLeaveNotifier(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTLeaveNotifier", a);
}

void *OTCancelSynchronousCalls(void *a0, unsigned long a1);
void *OTCancelSynchronousCalls(void *a0, unsigned long a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTCancelSynchronousCalls", a);
}

void *OTBind(void *a0, void *a1, void *a2);
void *OTBind(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTBind", a);
}

void *OTUnbind(void *a0);
void *OTUnbind(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTUnbind", a);
}

void *OTConnect(void *a0, void *a1, void *a2);
void *OTConnect(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTConnect", a);
}

void *OTRcvConnect(void *a0, void *a1);
void *OTRcvConnect(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTRcvConnect", a);
}

void *OTListen(void *a0, void *a1);
void *OTListen(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTListen", a);
}

void *OTAccept(void *a0, void *a1, void *a2);
void *OTAccept(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTAccept", a);
}

void *OTSnd(void *a0, void *a1, unsigned long a2, unsigned long a3);
void *OTSnd(void *a0, void *a1, unsigned long a2, unsigned long a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTSnd", a);
}

void *OTRcv(void *a0, void *a1, unsigned long a2, void *a3);
void *OTRcv(void *a0, void *a1, unsigned long a2, void *a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTRcv", a);
}

void *OTSndUData(void *a0, void *a1);
void *OTSndUData(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTSndUData", a);
}

void *OTRcvUData(void *a0, void *a1, void *a2);
void *OTRcvUData(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTRcvUData", a);
}

void *OTRcvUDErr(void *a0, void *a1);
void *OTRcvUDErr(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTRcvUDErr", a);
}

void *OTSndOrderlyDisconnect(void *a0);
void *OTSndOrderlyDisconnect(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTSndOrderlyDisconnect", a);
}

void *OTRcvOrderlyDisconnect(void *a0);
void *OTRcvOrderlyDisconnect(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTRcvOrderlyDisconnect", a);
}

void *OTSndDisconnect(void *a0, void *a1);
void *OTSndDisconnect(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTSndDisconnect", a);
}

void *OTRcvDisconnect(void *a0, void *a1);
void *OTRcvDisconnect(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTRcvDisconnect", a);
}

void *OTLook(void *a0);
void *OTLook(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTLook", a);
}

void *OTGetEndpointState(void *a0);
void *OTGetEndpointState(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTGetEndpointState", a);
}

void *OTCountDataBytes(void *a0, void *a1);
void *OTCountDataBytes(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTCountDataBytes", a);
}

void *OTGetEndpointInfo(void *a0, void *a1);
void *OTGetEndpointInfo(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTGetEndpointInfo", a);
}

void *OTGetProtAddress(void *a0, void *a1, void *a2);
void *OTGetProtAddress(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTGetProtAddress", a);
}

void *OTAlloc(void *a0, unsigned short a1, unsigned long a2, void *a3);
void *OTAlloc(void *a0, unsigned short a1, unsigned long a2, void *a3)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3 };
    return nf_lib_call("OTAlloc", a);
}

void *OTAllocInContext(void *a0, unsigned short a1, unsigned long a2, void *a3, void *a4);
void *OTAllocInContext(void *a0, unsigned short a1, unsigned long a2, void *a3, void *a4)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4 };
    return nf_lib_call("OTAllocInContext", a);
}

void *OTFree(void *a0, unsigned short a1);
void *OTFree(void *a0, unsigned short a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTFree", a);
}

void *OTInetStringToAddress(void *a0, void *a1, void *a2);
void *OTInetStringToAddress(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTInetStringToAddress", a);
}

void *OTInetAddressToName(void *a0, unsigned long a1, void *a2);
void *OTInetAddressToName(void *a0, unsigned long a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTInetAddressToName", a);
}

void *OTInetHostToString(unsigned long a0, void *a1);
void *OTInetHostToString(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTInetHostToString", a);
}

void *OTInetStringToHost(void *a0, void *a1);
void *OTInetStringToHost(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTInetStringToHost", a);
}

void *OTInitInetAddress(void *a0, unsigned short a1, unsigned long a2);
void *OTInitInetAddress(void *a0, unsigned short a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTInitInetAddress", a);
}

void *OTInitDNSAddress(void *a0, void *a1);
void *OTInitDNSAddress(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTInitDNSAddress", a);
}

void *OTInetGetInterfaceInfo(void *a0, unsigned long a1);
void *OTInetGetInterfaceInfo(void *a0, unsigned long a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTInetGetInterfaceInfo", a);
}

void *OTAllocMem(unsigned long a0);
void *OTAllocMem(unsigned long a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTAllocMem", a);
}

void *OTAllocMemInContext(unsigned long a0, void *a1);
void *OTAllocMemInContext(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTAllocMemInContext", a);
}

void *OTFreeMem(void *a0);
void *OTFreeMem(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTFreeMem", a);
}

void *OTMemcpy(void *a0, void *a1, unsigned long a2);
void *OTMemcpy(void *a0, void *a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTMemcpy", a);
}

void *OTMemmove(void *a0, void *a1, unsigned long a2);
void *OTMemmove(void *a0, void *a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTMemmove", a);
}

void *OTMemset(void *a0, unsigned char a1, unsigned long a2);
void *OTMemset(void *a0, unsigned char a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTMemset", a);
}

void *OTMemzero(void *a0, unsigned long a1);
void *OTMemzero(void *a0, unsigned long a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTMemzero", a);
}

void *OTMemcmp(void *a0, void *a1, unsigned long a2);
void *OTMemcmp(void *a0, void *a1, unsigned long a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTMemcmp", a);
}

void *OTStrCopy(void *a0, void *a1);
void *OTStrCopy(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTStrCopy", a);
}

void *OTStrCat(void *a0, void *a1);
void *OTStrCat(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTStrCat", a);
}

void *OTStrLength(void *a0);
void *OTStrLength(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTStrLength", a);
}

void *OTStrEqual(void *a0, void *a1);
void *OTStrEqual(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTStrEqual", a);
}

void *OTGetTimeStamp(void *a0);
void *OTGetTimeStamp(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTGetTimeStamp", a);
}

void *OTElapsedMilliseconds(void *a0);
void *OTElapsedMilliseconds(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTElapsedMilliseconds", a);
}

void *OTElapsedMicroseconds(void *a0);
void *OTElapsedMicroseconds(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTElapsedMicroseconds", a);
}

void *OTSubtractTimeStamps(void *a0, void *a1, void *a2);
void *OTSubtractTimeStamps(void *a0, void *a1, void *a2)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2 };
    return nf_lib_call("OTSubtractTimeStamps", a);
}

void *OTTimeStampInMilliseconds(void *a0);
void *OTTimeStampInMilliseconds(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTTimeStampInMilliseconds", a);
}

void *OTTimeStampInMicroseconds(void *a0);
void *OTTimeStampInMicroseconds(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTTimeStampInMicroseconds", a);
}

void *OTAtomicAdd32(unsigned long a0, void *a1);
void *OTAtomicAdd32(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTAtomicAdd32", a);
}

void *OTAtomicAdd16(unsigned long a0, void *a1);
void *OTAtomicAdd16(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTAtomicAdd16", a);
}

void *OTAtomicAdd8(unsigned long a0, void *a1);
void *OTAtomicAdd8(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTAtomicAdd8", a);
}

void *OTLIFOEnqueue(void *a0, void *a1);
void *OTLIFOEnqueue(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTLIFOEnqueue", a);
}

void *OTLIFODequeue(void *a0);
void *OTLIFODequeue(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTLIFODequeue", a);
}

void *OTLIFOStealList(void *a0);
void *OTLIFOStealList(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTLIFOStealList", a);
}

void *OTReverseList(void *a0);
void *OTReverseList(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTReverseList", a);
}

void *OTIdle(void);
void *OTIdle(void)
{
    const unsigned long a[8] = { 0 };
    return nf_lib_call("OTIdle", a);
}

void *OTDelay(unsigned long a0);
void *OTDelay(unsigned long a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("OTDelay", a);
}

void *InitOpenTransportPriv(unsigned long a0, void *a1);
void *InitOpenTransportPriv(unsigned long a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("InitOpenTransportPriv", a);
}

void *CloseOpenTransportPriv(void *a0);
void *CloseOpenTransportPriv(void *a0)
{
    const unsigned long a[8] = { (unsigned long)a0 };
    return nf_lib_call("CloseOpenTransportPriv", a);
}

void *OTAsyncOpenEndpointPriv(void *a0, unsigned long a1, void *a2, void *a3, void *a4, void *a5);
void *OTAsyncOpenEndpointPriv(void *a0, unsigned long a1, void *a2, void *a3, void *a4, void *a5)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4, (unsigned long)a5 };
    return nf_lib_call("OTAsyncOpenEndpointPriv", a);
}

void *OTAsyncOpenInternetServicesPriv(void *a0, unsigned long a1, void *a2, void *a3, void *a4);
void *OTAsyncOpenInternetServicesPriv(void *a0, unsigned long a1, void *a2, void *a3, void *a4)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1, (unsigned long)a2, (unsigned long)a3, (unsigned long)a4 };
    return nf_lib_call("OTAsyncOpenInternetServicesPriv", a);
}

void *OTCloseProviderPriv(void *a0, void *a1);
void *OTCloseProviderPriv(void *a0, void *a1)
{
    const unsigned long a[8] = { (unsigned long)a0, (unsigned long)a1 };
    return nf_lib_call("OTCloseProviderPriv", a);
}
