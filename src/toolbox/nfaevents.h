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
 * (src/toolbox/nffiles.h). Sending Apple events from native applications
 * is not here yet.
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

typedef OSErr (*AEEventHandlerProcPtr)(const AppleEvent *theAppleEvent, AppleEvent *reply, int32_t handlerRefcon);

enum { kHighLevelEvent = 23, highLevelEventMask = 0x0400 };
enum { userCanceledErr = -128 };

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
};
struct nf_ae *proc_ae(void);                    /* the calling native application's (process.c) */
/* The Process Manager's: a reply to the process that sent an event. */
OSErr proc_ae_reply(int to, Handle reply, int16_t rtid, uint8_t mode);

bool nfae_post(struct nf_ae *a, const struct nfae_msg *m);
/* Open Application (doc NULL) or Open Documents with the document at this path. */
bool nfae_required(struct nf_ae *a, const char *doc);
bool nfae_high_level(struct nf_ae *a, uint16_t mask, EventRecord *e, bool remove);
void nfae_drop(struct nf_ae *a);
