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

/* Process 5 is another application, 'TELE'; the Finder is 'MACS'. */
int proc_ae_target(uint32_t type, const void *data, int32_t size)
{
    const uint8_t *b = data;
    if (type == typeProcessSerialNumber && size >= 8) {
        uint32_t lo = be32(b + 4);
        if (lo == kCurrentProcess || lo == 0x100u + (uint32_t)current)
            return current;
        return lo == 0x105 ? 5 : procNotFound;
    }
    if (type == typeApplSignature && size >= 4) {
        uint32_t sig = be32(b);
        return sig == 0x54454C45 ? 5 : sig == 0x4D414353 ? 0 : sig == 0x4E4F5445 ? current : procNotFound;
    }
    return errAEUnknownAddressType;
}
uint32_t proc_psn(int p) { return 0x100u + (uint32_t)p; }

static Handle sent;                             /* the last event handed over */
static int sent_to;
static uint8_t sent_mode;
static int16_t sent_rtid;
OSErr proc_ae_send(int to, Handle ev, int16_t rtid, uint8_t mode)
{
    if (to == 0)
        return memFullErr;                      /* the Finder's queue is full, say */
    if (sent)
        DisposeHandle(sent);
    sent = ev, sent_to = to, sent_mode = mode, sent_rtid = rtid;
    return noErr;
}

/* How the other application answers while this one waits: 1 replies
 * (with the return ID it was sent), 0 never (a time-out), -1 it quits. */
static int answer = 1, awaited;
bool proc_ae_await(struct nf_ae *a, int to, uint32_t until)
{
    (void)to, (void)until;
    awaited++;
    if (answer < 0)
        return false;
    if (answer == 0)
        return true;
    uint32_t d = NewPtrClear(8);
    ae_create_event(kCoreEventClass, kAEAnswer, 0, sent_rtid, 0, d);
    uint8_t v[4] = { 0, 0, 0, 42 };
    ae_put_ptr(d, 0, keyDirectObject, typeLongInteger, v, 4, false);
    Handle h = rd32(d + 4);
    DisposePtr(d);
    CHECK(!nfae_reply(a, h, (int16_t)(sent_rtid + 1), false), "a reply to another event isn't taken");
    CHECK(nfae_reply(a, h, sent_rtid, false), "the reply waited for");
    return true;
}
uint32_t TickCount(void) { return 1000; }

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

/* A kAEAnswer with this return ID, as another process would send. */
static Handle mac68k_answer(int16_t rtid)
{
    uint32_t d = NewPtrClear(8);
    ae_create_event(kCoreEventClass, kAEAnswer, 0, rtid, 0, d);
    Handle h = rd32(d + 4);
    DisposePtr(d);
    return h;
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

    /* ---- sending (0.70) ---- */
    CHECK(AERemoveEventHandler(typeWildCard, typeWildCard, on_quit, false) == noErr, "remove ****");
    AEAddressDesc addr;
    uint32_t sig = 0x54454C45;                  /* 'TELE' */
    uint8_t sigbe[4] = { 'T', 'E', 'L', 'E' };
    (void)sig;
    CHECK(AECreateDesc(typeApplSignature, sigbe, 4, &addr) == noErr && addr.descriptorType == typeApplSignature,
          "an address");
    AppleEvent ev, reply;
    CHECK(AECreateAppleEvent(0x54454C45, 0x73656E64 /* 'send' */, &addr, kAutoGenerateReturnID, kAnyTransactionID,
                             &ev) == noErr && ev.descriptorType == typeAppleEvent, "AECreateAppleEvent");
    CHECK(AEPutParamPtr(&ev, keyDirectObject, typeChar, "hello", 5) == noErr, "a text parameter");
    AEDescList files;
    CHECK(AECreateList(NULL, 0, false, &files) == noErr && files.descriptorType == typeAEList, "AECreateList");
    FSSpec fs = { -2, 0x12345, { 4, 'M', 'i', 'n', 'e' } };
    CHECK(AEPutPtr(&files, 0, typeFSS, &fs, (int32_t)sizeof fs) == noErr, "AEPutPtr an FSSpec");
    CHECK(AEPutParamDesc(&ev, 0x66696C65 /* 'file' */, &files) == noErr, "AEPutParamDesc");
    AEDisposeDesc(&files);

    /* kAENoReply: the copy goes, the event stays the sender's */
    CHECK(AESend(&ev, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL) == noErr,
          "AESend kAENoReply");
    CHECK(sent && sent_to == 5 && sent_mode == kAENoReply && reply.descriptorType == typeNull, "handed to 5");
    CHECK(sent != ev.dataHandle, "a copy went");
    uint32_t g = NewPtrClear(8);
    wr32(g, typeAppleEvent), wr32(g + 4, sent);
    char text[8] = { 0 };
    int32_t n = 0;
    CHECK(ae_get(g, 0, keyDirectObject, false, typeChar, NULL, NULL, text, 8, &n, 0) == noErr && n == 5 &&
          !memcmp(text, "hello", 5), "the parameter went");
    uint8_t psn[8] = { 0 };
    uint32_t t = 0;
    CHECK(ae_get(g, 0, keyAddressAttr, true, typeWildCard, NULL, &t, psn, 8, &n, 0) == noErr &&
          t == typeProcessSerialNumber && be32(psn + 4) == 0x100u + (uint32_t)current, "the sender's address");
    uint8_t src[2] = { 0 };
    CHECK(ae_get(g, 0, keyEventSourceAttr, true, typeShortInteger, NULL, NULL, src, 2, NULL, 0) == noErr &&
          src[1] == 3, "kAELocalProcess");
    AEDescList got_files;
    wr32(g, typeAppleEvent), wr32(g + 4, sent);
    AppleEvent sent_ev = { typeAppleEvent, sent };
    CHECK(AEGetParamDesc(&sent_ev, 0x66696C65, typeAEList, &got_files) == noErr, "the list went");
    FSSpec back;
    CHECK(AEGetNthPtr(&got_files, 1, typeFSS, NULL, &t, &back, (int32_t)sizeof back, &n) == noErr &&
          back.vRefNum == -2 && back.parID == 0x12345 && back.name[0] == 4, "the FSSpec went as the Mac record");
    AEDisposeDesc(&got_files);
    DisposePtr(g);

    /* kAEWaitReply: the answer comes back */
    awaited = 0;
    CHECK(AESend(&ev, &reply, kAEWaitReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL) == noErr &&
          awaited == 1 && reply.descriptorType == typeAppleEvent, "AESend kAEWaitReply");
    int32_t v = 0;
    CHECK(AEGetParamPtr(&reply, keyDirectObject, typeLongInteger, &t, &v, 4, &n) == noErr && be32((uint8_t *)&v) == 42,
          "the reply's result");
    CHECK(!app.waiting && !app.reply, "not waiting now");
    AEDisposeDesc(&reply);
    answer = 0;
    CHECK(AESend(&ev, &reply, kAEWaitReply, 0, 30, NULL, NULL) == errAETimeout, "errAETimeout");
    answer = -1;
    CHECK(AESend(&ev, &reply, kAEWaitReply, 0, kNoTimeOut, NULL, NULL) == connectionInvalid,
          "the other quit: connectionInvalid");
    CHECK(AESend(&ev, &reply, 0x10, 0, 0, NULL, NULL) == errAEUnknownSendMode, "a bad mode");
    CHECK(AESend(&addr, &reply, kAENoReply, 0, 0, NULL, NULL) == errAENotAppleEvent, "not an event");

    /* kAEQueueReply: the reply comes later as a high-level event */
    CHECK(nfae_reply(&app, mac68k_answer(sent_rtid), sent_rtid, true) && app.nq == 1, "queued reply");
    CHECK(nfae_high_level(&app, everyEvent, &peek, true) && (uint32_t)peek.message == kCoreEventClass &&
          (uint32_t)(uint16_t)peek.where.v << 16 == (kAEAnswer & 0xFFFF0000u), "kAEAnswer as an event");
    CHECK(AEProcessAppleEvent(&peek) == errAEEventNotHandled && replies == 3 - 0, "no reply to a reply");
    AEDisposeDesc(&ev);
    AEDisposeDesc(&addr);

    /* to an unknown application, to the Finder (refused), to itself */
    uint8_t nobody[4] = { 'N', 'O', 'N', 'E' };
    AECreateDesc(typeApplSignature, nobody, 4, &addr);
    AECreateAppleEvent(kCoreEventClass, kAEOpenApplication, &addr, kAutoGenerateReturnID, 0, &ev);
    CHECK(AESend(&ev, &reply, kAENoReply, 0, 0, NULL, NULL) == procNotFound, "procNotFound");
    AEDisposeDesc(&ev), AEDisposeDesc(&addr);
    AECreateDesc(typeApplSignature, "MACS", 4, &addr);
    AECreateAppleEvent(kCoreEventClass, kAEOpenApplication, &addr, kAutoGenerateReturnID, 0, &ev);
    CHECK(AESend(&ev, &reply, kAENoReply, 0, 0, NULL, NULL) == memFullErr, "a refusal is passed on");
    AEDisposeDesc(&ev), AEDisposeDesc(&addr);

    ProcessSerialNumber me;
    CHECK(GetCurrentProcess(&me) == noErr && me.highLongOfPSN == 0 && me.lowLongOfPSN == 0x100u + (uint32_t)current,
          "GetCurrentProcess");
    uint8_t mebe[8] = { 0, 0, 0, 0, 0, 0, (uint8_t)(me.lowLongOfPSN >> 8), (uint8_t)me.lowLongOfPSN };
    AECreateDesc(typeProcessSerialNumber, mebe, 8, &addr);
    CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, on_oapp, 100, false) == noErr, "oapp again");
    AECreateAppleEvent(kCoreEventClass, kAEOpenApplication, &addr, kAutoGenerateReturnID, 0, &ev);
    int before = opened_app;
    CHECK(AESend(&ev, &reply, kAEWaitReply, 0, 0, NULL, NULL) == noErr && opened_app == before + 100 &&
          reply.descriptorType == typeAppleEvent, "to itself, waiting: handled at once");
    AEDisposeDesc(&reply);
    CHECK(AESend(&ev, &reply, kAEQueueReply, 0, 0, NULL, NULL) == noErr && app.nq == 1, "to itself, queued");
    CHECK(next(kAEOpenApplication) == noErr && opened_app == before + 200, "and handled from the queue");
    CHECK(replies == 4 && reply_to == current, "its reply goes back to itself (%d %d)", replies, reply_to);
    AEDisposeDesc(&ev), AEDisposeDesc(&addr);
    if (sent)
        DisposeHandle(sent);
    sent = 0;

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
