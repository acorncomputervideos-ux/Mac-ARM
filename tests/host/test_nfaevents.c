/* Host test for src/toolbox/nfaevents.c: the required Apple events
 * reaching a native application - queued by the Process Manager, given
 * out as kHighLevelEvent, dispatched to the handlers it installed, its
 * documents read as native FSSpecs, and the reply (with the handler's
 * error) going back. The Process Manager and the File Manager are
 * stand-ins here. */
#include "toolbox/nfaevents.h"
#include "toolbox/nffiles.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void report(const char *msg, uint32_t addr) { printf("  zone: %s at %08x\n", msg, addr); }

/* ---- stand-ins ---- */
static struct nf_ae app;
static int current = 3, front = 0, brought = -1;
struct nf_ae *proc_ae(void) { return &app; }
int proc_current(void) { return current; }
int proc_front(void) { return front; }
void proc_bring_front(int p) { brought = p; front = p; }

static int replies, reply_to;
static int16_t reply_rtid;
static OSErr reply_err;
OSErr proc_ae_reply(int to, Handle reply, int16_t rtid, uint8_t mode)
{
    (void)mode;
    replies++;
    reply_to = to;
    reply_rtid = rtid;
    uint32_t d = NewPtrClear(8);
    wr32(d, typeAppleEvent), wr32(d + 4, reply);
    uint8_t b[2] = { 0, 0 };
    ae_get(d, 0, keyErrorNumber, false, typeShortInteger, NULL, NULL, b, 2, NULL, 0);
    reply_err = (OSErr)(int16_t)(b[0] << 8 | b[1]);
    DisposePtr(d);
    DisposeHandle(reply);
    return noErr;
}

OSErr fm_path_spec(const char *path, int16_t *vref, int32_t *parent, uint8_t name[64])
{
    if (strcmp(path, "/sd/Notes/Mine"))
        return fnfErr;
    *vref = -2, *parent = 0x12345;
    memset(name, 0, 64);
    name[0] = 4, memcpy(name + 1, "Mine", 4);
    return noErr;
}

/* ---- the application's handlers ---- */
static int opened_app, opened_docs;
static FSSpec got;
static OSErr on_oapp(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply;
    opened_app += refcon;
    return noErr;
}

static OSErr on_odoc(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    CHECK(e == noErr && docs.descriptorType == typeAEList, "the document list (%d)", e);
    int32_t n = 0;
    CHECK(AECountItems(&docs, &n) == noErr && n == 1, "one document (%d)", (int)n);
    AEKeyword k;
    DescType t;
    int32_t size = 0;
    e = AEGetNthPtr(&docs, 1, typeFSS, &k, &t, &got, (int32_t)sizeof got, &size);
    CHECK(e == noErr && t == typeFSS && size == (int32_t)sizeof got, "AEGetNthPtr typeFSS (%d, %d)", e, (int)size);
    CHECK(AEGetNthPtr(&docs, 0, typeFSS, &k, &t, &got, (int32_t)sizeof got, &size) == errAEIllegalIndex,
          "index 0 refused");
    AEDisposeDesc(&docs);
    CHECK(docs.descriptorType == typeNull && docs.dataHandle == 0, "AEDisposeDesc empties it");
    opened_docs++;
    return noErr;
}

static OSErr on_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    AEInteractWithUser(-1, NULL, NULL);
    return userCanceledErr;                     /* "Cancel" in Save changes? */
}

/* The next event, as WaitNextEvent would give it, then processed. */
static OSErr next(uint32_t want_id)
{
    EventRecord e;
    bool got_one = nfae_high_level(&app, everyEvent, &e, true);
    uint32_t id = (uint32_t)(uint16_t)e.where.v << 16 | (uint16_t)e.where.h;
    CHECK(got_one && e.what == kHighLevelEvent && (uint32_t)e.message == kCoreEventClass && id == want_id,
          "kHighLevelEvent %08x %08x", (unsigned)e.message, (unsigned)id);
    return AEProcessAppleEvent(&e);
}

int main(void)
{
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);
    Size free0 = FreeMem();

    /* not isHighLevelEventAware: nothing is sent */
    CHECK(!nfae_required(&app, NULL) && app.nq == 0, "an application that doesn't take them gets none");
    app.aware = true;

    CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, on_oapp, 1, false) == noErr, "install oapp");
    CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, on_odoc, 0, false) == noErr, "install odoc");
    CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, on_oapp, 10, false) == noErr &&
          app.h[0].refcon == 10, "installing again replaces");

    /* Open Application, the first event */
    EventRecord peek;
    CHECK(!nfae_high_level(&app, everyEvent & ~highLevelEventMask, &peek, false), "the mask is honoured");
    CHECK(nfae_required(&app, NULL) && app.nq == 1, "oapp queued");
    CHECK(next(kAEOpenApplication) == noErr && opened_app == 10, "oapp handled (%d)", opened_app);
    CHECK(replies == 0, "no reply for an event from the system");

    /* Open Documents: the FSSpec comes back native */
    CHECK(!nfae_required(&app, "/sd/elsewhere"), "no event for a path the File Manager doesn't know");
    CHECK(nfae_required(&app, "/sd/Notes/Mine"), "odoc queued");
    CHECK(next(kAEOpenDocuments) == noErr && opened_docs == 1, "odoc handled");
    CHECK(got.vRefNum == -2 && got.parID == 0x12345 && got.name[0] == 4 && !memcmp(got.name + 1, "Mine", 4),
          "the document's FSSpec (%d %x %.*s)", got.vRefNum, (unsigned)got.parID, got.name[0], got.name + 1);

    /* Quit Application from the Finder, answered: no handler yet */
    uint32_t d = NewPtrClear(8);
    CHECK(ae_create_event(kCoreEventClass, kAEQuitApplication, 0, 77, 0, d) == noErr, "quit event");
    struct nfae_msg m = { rd32(d + 4), 0, 2 /* kAEQueueReply */, 77 };
    CHECK(nfae_post(&app, &m), "quit queued");
    CHECK(next(kAEQuitApplication) == errAEEventNotHandled, "no handler: errAEEventNotHandled");
    CHECK(replies == 1 && reply_to == 0 && reply_rtid == 77 && reply_err == errAEEventNotHandled,
          "the reply says so (%d %d %d %d)", replies, reply_to, reply_rtid, reply_err);

    /* ... and with a handler that cancels: the error goes back; the
     * application came forward to ask */
    CHECK(AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, on_quit, 0, false) == noErr, "install quit");
    CHECK(ae_create_event(kCoreEventClass, kAEQuitApplication, 0, 78, 0, d) == noErr, "quit event");
    m = (struct nfae_msg){ rd32(d + 4), 0, 2, 78 };
    nfae_post(&app, &m);
    CHECK(next(kAEQuitApplication) == userCanceledErr, "the handler's result");
    CHECK(replies == 2 && reply_rtid == 78 && reply_err == userCanceledErr, "userCanceledErr in the reply (%d)",
          reply_err);
    CHECK(brought == current, "AEInteractWithUser brought it to the front");

    /* a wildcard handler takes what has none of its own */
    CHECK(AERemoveEventHandler(kCoreEventClass, kAEQuitApplication, on_quit, false) == noErr, "remove");
    CHECK(AERemoveEventHandler(kCoreEventClass, kAEQuitApplication, on_quit, false) == errAEHandlerNotFound,
          "removed already");
    CHECK(AEInstallEventHandler(typeWildCard, typeWildCard, on_quit, 0, false) == noErr, "install ****");
    CHECK(ae_create_event(kCoreEventClass, kAEQuitApplication, 0, 79, 0, d) == noErr, "quit event");
    m = (struct nfae_msg){ rd32(d + 4), 0, 2, 79 };
    nfae_post(&app, &m);
    CHECK(next(kAEQuitApplication) == userCanceledErr, "the wildcard handler");

    /* the queue is bounded; what is left when it quits is disposed of */
    int queued = 0;
    while (nfae_required(&app, NULL))
        queued++;
    CHECK(queued == NFAE_QUEUE, "%d events wait at most (%d)", NFAE_QUEUE, queued);
    CHECK(nfae_high_level(&app, everyEvent, &peek, true), "one taken, never processed");
    CHECK(AEProcessAppleEvent(&(EventRecord){ .what = 1 }) == errAENotAppleEvent, "not a high-level event");
    nfae_drop(&app);
    CHECK(app.nq == 0 && !app.received.ev, "dropped");
    DisposePtr(d);
    CHECK(mm_check_zone(z, report) == 0, "zone consistent");
    CHECK(FreeMem() == free0, "every handle disposed of (%d bytes left)", (int)(free0 - FreeMem()));

    if (fails) { printf("nfaevents: %d check(s) FAILED\n", fails); return 1; }
    printf("nfaevents: all checks passed\n");
    return 0;
}
