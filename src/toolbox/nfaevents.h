#pragma once
/*
 * Apple events for native applications - original code, written from
 * Inside Macintosh: Interapplication Communication, chapters 3 to 5. No
 * Apple code or headers.
 *
 * A native application that sets isHighLevelEventAware in its 'SIZE' -1
 * resource receives the required Apple events, as a Mac application
 * does: Open Application or Open Documents first, Open Documents for a
 * document the Finder opens while it runs, and Quit Application when the
 * Finder shuts down or restarts. They come from WaitNextEvent as
 * kHighLevelEvent; AEProcessAppleEvent calls the handler installed for
 * them, and the reply (with the handler's error, if any) goes back to the
 * sender. A handler that returns userCanceledErr from Quit Application
 * stops a shut down.
 *
 * These are thin wrappers over the Apple Event Manager's core
 * (src/toolbox/aem.c), which keeps descriptors in Mac memory: an AEDesc
 * here is a native struct holding the same two fields. A typeFSS item
 * read with AEGetNthPtr or AEGetParamPtr comes back as a native FSSpec
 * (src/toolbox/nffiles.h).
 *
 * A native application sends Apple events too (0.70): AECreateAppleEvent
 * with an address made by AECreateDesc (typeApplSignature, or
 * typeProcessSerialNumber from GetCurrentProcess or GetFrontProcess),
 * parameters put in with AEPutParamPtr or AEPutParamDesc, then AESend
 * with kAENoReply, kAEQueueReply (the reply comes later as a
 * kHighLevelEvent of class kCoreEventClass, ID kAEAnswer) or kAEWaitReply
 * (AESend returns with the reply, the others running meanwhile, or
 * errAETimeout). The event can go to another native application, a 68k
 * one, the Finder ('MACS': it opens, prints or moves to the Bin the
 * FSSpecs in the direct object) or to itself. AESend leaves the event
 * with the caller, as on Mac OS; it goes on with AEDisposeDesc. A typeFSS
 * item put in with AEPutPtr or AEPutParamPtr is a native FSSpec, sent as
 * the 70-byte Mac record. The idle and filter procedures of AESend are not
 * called: the others run while the application waits.
 */
#include "toolbox/mactypes.h"
#include "toolbox/eventmgr.h"
#include "toolbox/aem.h"

typedef uint32_t DescType;
typedef uint32_t AEKeyword;
typedef uint32_t AEEventClass;
typedef uint32_t AEEventID;

typedef struct {
    DescType descriptorType;
    Handle dataHandle;
} AEDesc;
typedef AEDesc AEDescList;
typedef AEDesc AERecord;
typedef AEDesc AppleEvent;
typedef AEDesc AEAddressDesc;
typedef struct { uint32_t highLongOfPSN, lowLongOfPSN; } ProcessSerialNumber;

typedef OSErr (*AEEventHandlerProcPtr)(const AppleEvent *theAppleEvent, AppleEvent *reply, int32_t handlerRefcon);

enum { kHighLevelEvent = 23, highLevelEventMask = 0x0400 };
enum { userCanceledErr = -128 };
enum { kAENoReply = 1, kAEQueueReply = 2, kAEWaitReply = 3 };
enum { kAENormalPriority = 0, kAEHighPriority = 1 };
enum { kAEDefaultTimeout = -1, kNoTimeOut = -2 };
enum { kAutoGenerateReturnID = -1, kAnyTransactionID = 0 };
enum { kNoProcess = 0, kSystemProcess = 1, kCurrentProcess = 2 };
enum { procNotFound = -600, connectionInvalid = -609 };

OSErr AEInstallEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerProcPtr handler,
                            int32_t handlerRefcon, bool isSysHandler);
OSErr AERemoveEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerProcPtr handler,
                           bool isSysHandler);
OSErr AEProcessAppleEvent(const EventRecord *theEventRecord);

OSErr AEGetParamDesc(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType, AEDesc *result);
OSErr AEGetParamPtr(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType,
                    DescType *typeCode, void *dataPtr, int32_t maximumSize, int32_t *actualSize);
OSErr AEGetAttributePtr(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType,
                        DescType *typeCode, void *dataPtr, int32_t maximumSize, int32_t *actualSize);
OSErr AEPutParamPtr(AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType typeCode, const void *dataPtr,
                    int32_t dataSize);
OSErr AECountItems(const AEDescList *theAEDescList, int32_t *theCount);
OSErr AEGetNthPtr(const AEDescList *theAEDescList, int32_t index, DescType desiredType, AEKeyword *theAEKeyword,
                  DescType *typeCode, void *dataPtr, int32_t maximumSize, int32_t *actualSize);
OSErr AEDisposeDesc(AEDesc *theAEDesc);
/* Before a handler asks the user something: the application comes to
 * the front (the notification and idle procedure are not used). */
OSErr AEInteractWithUser(int32_t timeOutInTicks, void *nmReqPtr, void *idleProc);

/* Making and sending (0.70) */
OSErr AECreateDesc(DescType typeCode, const void *dataPtr, int32_t dataSize, AEDesc *result);
OSErr AEDuplicateDesc(const AEDesc *theAEDesc, AEDesc *result);
OSErr AECreateList(const void *factoringPtr, int32_t factoredSize, bool isRecord, AEDescList *resultList);
OSErr AEPutPtr(AEDescList *theAEDescList, int32_t index, DescType typeCode, const void *dataPtr, int32_t dataSize);
OSErr AEPutDesc(AEDescList *theAEDescList, int32_t index, const AEDesc *theAEDesc);
OSErr AEPutParamDesc(AppleEvent *theAppleEvent, AEKeyword theAEKeyword, const AEDesc *theAEDesc);
OSErr AEGetAttributeDesc(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType,
                         AEDesc *result);
OSErr AECreateAppleEvent(AEEventClass theAEEventClass, AEEventID theAEEventID, const AEAddressDesc *target,
                         int16_t returnID, int32_t transactionID, AppleEvent *result);
OSErr AESend(const AppleEvent *theAppleEvent, AppleEvent *reply, int32_t sendMode, int16_t sendPriority,
             int32_t timeOutInTicks, void *idleProc, void *filterProc);
/* The Process Manager's serial numbers, for a typeProcessSerialNumber address. */
OSErr GetCurrentProcess(ProcessSerialNumber *PSN);
OSErr GetFrontProcess(ProcessSerialNumber *PSN);

/* ---- native ---- */
/* A native process's Apple events (the Process Manager keeps one each).
 * A message: the event's handle, the process it came from (-1: the
 * system), the reply mode it was sent with, its return ID. */
struct nfae_msg { Handle ev; int16_t from; uint8_t mode; int16_t rtid; };
#define NFAE_HANDLERS 16
#define NFAE_QUEUE    8
struct nf_ae {
    bool aware;                                 /* isHighLevelEventAware */
    struct { AEEventClass cls; AEEventID id; AEEventHandlerProcPtr fn; int32_t refcon; } h[NFAE_HANDLERS];
    struct nfae_msg q[NFAE_QUEUE];
    int nq;
    struct nfae_msg received;                    /* the one WaitNextEvent gave (.ev 0: none) */
    bool waiting;                               /* in AESend with kAEWaitReply */
    int16_t wait_rtid;
    Handle reply;                               /* the reply it waits for, once come */
};
struct nf_ae *proc_ae(void);                    /* the calling native application's (process.c) */
/* The Process Manager's: a reply to the process that sent an event. */
OSErr proc_ae_reply(int to, Handle reply, int16_t rtid, uint8_t mode);
/* The Process Manager's, for AESend (0.70): the process an address names
 * (typeApplSignature or typeProcessSerialNumber data), or procNotFound or
 * errAEUnknownAddressType (negative); the serial number's low long of
 * process p; handing an event (in the system zone; taken on noErr) from
 * the calling process to process `to`; waiting until the reply comes
 * (a->reply), the tick `until`, or `to` ends (false). */
int proc_ae_target(uint32_t type, const void *data, int32_t size);
uint32_t proc_psn(int p);
OSErr proc_ae_send(int to, Handle ev, int16_t rtid, uint8_t mode);
bool proc_ae_await(struct nf_ae *a, int to, uint32_t until);
/* A reply for a native process: to the AESend waiting for it, else queued
 * as a high-level event if `queue`. */
bool nfae_reply(struct nf_ae *a, Handle reply, int16_t rtid, bool queue);

bool nfae_post(struct nf_ae *a, const struct nfae_msg *m);
/* Open Application (doc NULL) or Open Documents with the document at this path. */
bool nfae_required(struct nf_ae *a, const char *doc);
bool nfae_high_level(struct nf_ae *a, uint16_t mask, EventRecord *e, bool remove);
void nfae_drop(struct nf_ae *a);
