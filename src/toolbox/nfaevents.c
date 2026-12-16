/*
 * Apple events for native applications (refinement R2c) - original code;
 * see nfaevents.h. The descriptors live in Mac memory (src/toolbox/aem.c);
 * these calls copy the caller's native AEDesc into a guest one for the
 * moment of the call, as nffiles.c does for FSSpecs.
 */
#include "toolbox/nfaevents.h"
#include "toolbox/nffiles.h"
#include "toolbox/filemgr.h"
#include "toolbox/process.h"
#include "kprintf.h"
#include "toolbox/memory.h"
#include "toolbox/eventmgr.h"

/* Two guest AEDescs (16 bytes) for a moment; 0 if no memory. */
static uint32_t scratch(void) { return NewPtrClear(16); }

static void desc_in(const AEDesc *n, uint32_t g)
{
    wr32(g, n ? n->descriptorType : typeNull);
    wr32(g + 4, n ? n->dataHandle : 0);
}

static void desc_out(uint32_t g, AEDesc *n)
{
    if (n) {
        n->descriptorType = rd32(g);
        n->dataHandle = rd32(g + 4);
    }
}


/* ---- handlers ---- */
OSErr AEInstallEventHandler(AEEventClass cls, AEEventID id, AEEventHandlerProcPtr fn, int32_t refcon, bool sys)
{
    (void)sys;
    struct nf_ae *a = proc_ae();
    if (!a || !fn)
        return paramErr;
    int free_slot = -1;
    for (int i = 0; i < NFAE_HANDLERS; i++) {
        if (a->h[i].fn && a->h[i].cls == cls && a->h[i].id == id) {
            a->h[i].fn = fn;                    /* replaces the one installed before */
            a->h[i].refcon = refcon;
            return noErr;
        }
        if (!a->h[i].fn && free_slot < 0)
            free_slot = i;
    }
    if (free_slot < 0)
        return memFullErr;
    a->h[free_slot].cls = cls, a->h[free_slot].id = id;
    a->h[free_slot].fn = fn, a->h[free_slot].refcon = refcon;
    return noErr;
}

OSErr AERemoveEventHandler(AEEventClass cls, AEEventID id, AEEventHandlerProcPtr fn, bool sys)
{
    (void)sys;
    struct nf_ae *a = proc_ae();
    if (a)
        for (int i = 0; i < NFAE_HANDLERS; i++)
            if (a->h[i].fn && a->h[i].cls == cls && a->h[i].id == id && (!fn || a->h[i].fn == fn)) {
                a->h[i].fn = 0;
                return noErr;
            }
    return errAEHandlerNotFound;
}

static int find_handler(struct nf_ae *a, uint32_t cls, uint32_t id)
{
    for (int i = 0; i < NFAE_HANDLERS; i++)
        if (a->h[i].fn && a->h[i].cls == cls && a->h[i].id == id)
            return i;
    return -1;
}

static void class_id(uint32_t ev, uint32_t *cls, uint32_t *id)
{
    uint8_t b[4];
    *cls = *id = 0;
    if (!ae_get(ev, 0, keyEventClassAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        *cls = be32(b);
    if (!ae_get(ev, 0, keyEventIDAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        *id = be32(b);
}

/* Call the handler for the guest event at d with the guest reply at r;
 * the handler's error goes in the reply if it has none of its own. */
static OSErr dispatch(struct nf_ae *a, uint32_t d, uint32_t r)
{
    uint32_t cls, id;
    class_id(d, &cls, &id);
    int i = find_handler(a, cls, id);
    if (i < 0) i = find_handler(a, cls, typeWildCard);
    if (i < 0) i = find_handler(a, typeWildCard, id);
    if (i < 0) i = find_handler(a, typeWildCard, typeWildCard);
    OSErr err = errAEEventNotHandled;
    if (i >= 0) {
        AppleEvent ev, reply;
        desc_out(d, &ev);
        desc_out(r, &reply);
        err = a->h[i].fn(&ev, &reply, a->h[i].refcon);
    }
    if (err && rd32(r) == typeAppleEvent) {
        uint32_t t;
        int32_t n;
        if (ae_size_of(r, 0, keyErrorNumber, false, &t, &n) == errAEDescNotFound) {
            uint8_t eb[2] = { (uint8_t)((uint16_t)err >> 8), (uint8_t)err };
            ae_put_ptr(r, 0, keyErrorNumber, typeShortInteger, eb, 2, false);
        }
    }
    return err;
}

OSErr AEProcessAppleEvent(const EventRecord *e)
{
    struct nf_ae *a = proc_ae();
    if (!a || !e || e->what != kHighLevelEvent || !a->received.ev)
        return errAENotAppleEvent;
    struct nfae_msg m = a->received;
    a->received.ev = 0;
    uint32_t d = scratch();
    if (!d) {
        DisposeHandle(m.ev);
        return memFullErr;
    }
    wr32(d, typeAppleEvent), wr32(d + 4, m.ev);
    /* The reply goes to another process: it is made in the system zone,
     * so it outlives this application's heap. */
    bool wanted = m.from >= 0 && m.mode != kAENoReply;
    THz z = GetZone();
    SetZone(SystemZone());
    if (!wanted || ae_create_event(kCoreEventClass, kAEAnswer, 0, m.rtid, 0, d + 8))
        ae_set_null(d + 8);
    SetZone(z);
    OSErr err = dispatch(a, d, d + 8);
    Handle reply = rd32(d + 8) == typeAppleEvent ? rd32(d + 12) : 0;
    if (reply && (!wanted || proc_ae_reply(m.from, reply, m.rtid, m.mode) != noErr))
        DisposeHandle(reply);
    DisposeHandle(m.ev);
    DisposePtr(d);
    return err;
}

/* ---- reading ---- */
/* typeFSS data: 70 bytes, big-endian, in the event; a native FSSpec for
 * the application. */
static OSErr get_item(const AEDesc *list, int32_t index, AEKeyword key, bool attr, DescType want, AEKeyword *key_out,
                      DescType *type_out, void *data, int32_t max, int32_t *actual)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(list, d);
    bool fss = want == typeFSS && data && max >= (int32_t)sizeof(FSSpec);
    uint8_t raw[70];
    uint32_t k = 0, t = 0;
    int32_t n = 0;
    OSErr e = ae_get(d, index, key, attr, want, &k, &t, fss ? raw : data, fss ? 70 : max, &n, 0);
    DisposePtr(d);
    if (e)
        return e;
    if (fss) {
        if (n != 70)
            return errAECorruptData;
        FSSpec *s = data;
        s->vRefNum = (int16_t)(raw[0] << 8 | raw[1]);
        s->parID = (int32_t)be32(raw + 2);
        memcpy(s->name, raw + 6, 64);
        n = (int32_t)sizeof(FSSpec);
    }
    if (key_out)
        *key_out = k;
    if (type_out)
        *type_out = t;
    if (actual)
        *actual = n;
    return noErr;
}

OSErr AEGetParamPtr(const AppleEvent *ev, AEKeyword key, DescType want, DescType *type, void *data, int32_t max,
                    int32_t *actual)
{
    return get_item(ev, 0, key, false, want, NULL, type, data, max, actual);
}

OSErr AEGetAttributePtr(const AppleEvent *ev, AEKeyword key, DescType want, DescType *type, void *data,
                        int32_t max, int32_t *actual)
{
    return get_item(ev, 0, key, true, want, NULL, type, data, max, actual);
}

OSErr AEGetNthPtr(const AEDescList *list, int32_t index, DescType want, AEKeyword *key, DescType *type, void *data,
                  int32_t max, int32_t *actual)
{
    if (index < 1)
        return errAEIllegalIndex;
    return get_item(list, index, 0, false, want, key, type, data, max, actual);
}

OSErr AEGetParamDesc(const AppleEvent *ev, AEKeyword key, DescType want, AEDesc *result)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(ev, d);
    ae_set_null(d + 8);
    OSErr e = ae_get(d, 0, key, false, want, NULL, NULL, NULL, 0, NULL, d + 8);
    desc_out(d + 8, result);
    DisposePtr(d);
    return e;
}

OSErr AECountItems(const AEDescList *list, int32_t *count)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(list, d);
    int32_t n = 0;
    OSErr e = ae_count(d, &n);
    if (count)
        *count = n;
    DisposePtr(d);
    return e;
}

OSErr AEPutParamPtr(AppleEvent *ev, AEKeyword key, DescType type, const void *data, int32_t size)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(ev, d);
    OSErr e = ae_put_ptr(d, 0, key, type, data, size, false);
    desc_out(d, ev);
    DisposePtr(d);
    return e;
}

OSErr AEDisposeDesc(AEDesc *desc)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(desc, d);
    OSErr e = ae_dispose_desc(d);
    desc_out(d, desc);
    DisposePtr(d);
    return e;
}

OSErr AEInteractWithUser(int32_t timeout, void *nm, void *idle)
{
    (void)timeout, (void)nm, (void)idle;
    int p = proc_current();
    if (p != proc_front())
        proc_bring_front(p);
    return noErr;
}

/* ---- making and sending (0.70) ---- */
/* A native FSSpec as the 70-byte Mac record (big-endian). */
static void fss_raw(const FSSpec *s, uint8_t raw[70])
{
    raw[0] = (uint8_t)((uint16_t)s->vRefNum >> 8), raw[1] = (uint8_t)s->vRefNum;
    uint32_t par = (uint32_t)s->parID;
    raw[2] = (uint8_t)(par >> 24), raw[3] = (uint8_t)(par >> 16), raw[4] = (uint8_t)(par >> 8), raw[5] = (uint8_t)par;
    memcpy(raw + 6, s->name, 64);
}

/* Data the caller gives: a native FSSpec becomes the Mac record. */
static const void *data_in(DescType type, const void *data, int32_t *size, uint8_t raw[70])
{
    if (type == typeFSS && data && *size == (int32_t)sizeof(FSSpec)) {
        fss_raw(data, raw);
        *size = 70;
        return raw;
    }
    return data;
}

OSErr AECreateDesc(DescType type, const void *data, int32_t size, AEDesc *result)
{
    if (!result || size < 0)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    uint8_t raw[70];
    data = data_in(type, data, &size, raw);
    OSErr e = ae_create_desc(type, data, size, d);
    if (e)
        ae_set_null(d);
    desc_out(d, result);
    DisposePtr(d);
    return e;
}

OSErr AEDuplicateDesc(const AEDesc *src, AEDesc *result)
{
    if (!result)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(src, d);
    OSErr e = ae_duplicate(d, d + 8);
    if (e)
        ae_set_null(d + 8);
    desc_out(d + 8, result);
    DisposePtr(d);
    return e;
}

OSErr AECreateList(const void *factoring, int32_t factored, bool record, AEDescList *result)
{
    (void)factoring, (void)factored;            /* factored lists are kept whole */
    if (!result)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    OSErr e = ae_create_list(record, d);
    if (e)
        ae_set_null(d);
    desc_out(d, result);
    DisposePtr(d);
    return e;
}

static OSErr put_ptr(AEDescList *list, int32_t index, AEKeyword key, DescType type, const void *data, int32_t size)
{
    if (!list || size < 0)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(list, d);
    uint8_t raw[70];
    data = data_in(type, data, &size, raw);
    OSErr e = ae_put_ptr(d, index, key, type, data, size, false);
    desc_out(d, list);
    DisposePtr(d);
    return e;
}

OSErr AEPutPtr(AEDescList *list, int32_t index, DescType type, const void *data, int32_t size)
{
    return put_ptr(list, index, 0, type, data, size);
}

static OSErr put_desc(AEDescList *list, int32_t index, AEKeyword key, const AEDesc *item, bool attr)
{
    if (!list || !item)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(list, d);
    desc_in(item, d + 8);
    OSErr e = ae_put_desc(d, index, key, d + 8, attr);
    desc_out(d, list);
    DisposePtr(d);
    return e;
}

OSErr AEPutDesc(AEDescList *list, int32_t index, const AEDesc *item) { return put_desc(list, index, 0, item, false); }

OSErr AEPutParamDesc(AppleEvent *ev, AEKeyword key, const AEDesc *item) { return put_desc(ev, 0, key, item, false); }

OSErr AEGetAttributeDesc(const AppleEvent *ev, AEKeyword key, DescType want, AEDesc *result)
{
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(ev, d);
    ae_set_null(d + 8);
    OSErr e = ae_get(d, 0, key, true, want, NULL, NULL, NULL, 0, NULL, d + 8);
    desc_out(d + 8, result);
    DisposePtr(d);
    return e;
}

OSErr AECreateAppleEvent(AEEventClass cls, AEEventID id, const AEAddressDesc *target, int16_t rtid, int32_t tid,
                         AppleEvent *result)
{
    if (!result)
        return paramErr;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(target, d);
    OSErr e = ae_create_event(cls, id, target ? d : 0, rtid, tid, d + 8);
    if (e)
        ae_set_null(d + 8);
    desc_out(d + 8, result);
    DisposePtr(d);
    return e;
}

static int16_t return_id(uint32_t ev)
{
    uint8_t b[2] = { 0, 0 };
    ae_get(ev, 0, keyReturnIDAttr, true, typeShortInteger, NULL, NULL, b, 2, NULL, 0);
    return (int16_t)(b[0] << 8 | b[1]);
}

/* The process the event's keyAddressAttr names, or an error (negative). */
static int target_of(uint32_t ev)
{
    uint32_t a = scratch();
    if (!a)
        return memFullErr;
    int to = errAEUnknownAddressType;
    if (!ae_get(ev, 0, keyAddressAttr, true, typeWildCard, NULL, NULL, NULL, 0, NULL, a)) {
        uint32_t type = rd32(a);
        Handle h = rd32(a + 4);
        int32_t n = h ? GetHandleSize(h) : 0;
        uint8_t b[8] = { 0 };
        for (int32_t i = 0; h && i < n && i < 8; i++)
            b[i] = rd8(deref(h) + (uint32_t)i);
        to = n <= 8 ? proc_ae_target(type, b, n) : errAEUnknownAddressType;
        ae_dispose_desc(a);
    }
    DisposePtr(a);
    return to;
}

OSErr AESend(const AppleEvent *event, AppleEvent *reply, int32_t mode, int16_t priority, int32_t timeout, void *idle,
             void *filter)
{
    (void)priority, (void)idle, (void)filter;
    struct nf_ae *a = proc_ae();
    if (reply)
        reply->descriptorType = typeNull, reply->dataHandle = 0;
    if (!a)
        return paramErr;
    if (!event || event->descriptorType != typeAppleEvent || !event->dataHandle)
        return errAENotAppleEvent;
    int how = mode & 3;
    if (how != kAENoReply && how != kAEQueueReply && how != kAEWaitReply)
        return errAEUnknownSendMode;
    uint32_t d = scratch();
    if (!d)
        return memFullErr;
    desc_in(event, d);
    int to = target_of(d);
    if (to < 0) {
        DisposePtr(d);
        return (OSErr)to;
    }
    int me = proc_current();
    int16_t rtid = return_id(d);
    OSErr e;
    if (to == me && how == kAEWaitReply) {
        /* handled at once, the reply an Apple event (kAEAnswer) */
        e = ae_create_event(kCoreEventClass, kAEAnswer, 0, rtid, 0, d + 8);
        if (!e) {
            uint8_t src[2] = { 0, 2 };          /* kAESameProcess */
            ae_put_ptr(d, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
            dispatch(a, d, d + 8);
            desc_out(d + 8, reply);
            if (!reply)
                ae_dispose_desc(d + 8);
        }
        DisposePtr(d);
        return e;
    }
    /* A copy goes, made in the system zone so that it outlives the
     * sender: from another process it says where it came from. */
    THz z = GetZone();
    SetZone(SystemZone());
    e = ae_duplicate(d, d + 8);
    if (!e) {
        uint8_t src[2] = { 0, (uint8_t)(to == me ? 2 : 3) };  /* kAESameProcess, kAELocalProcess */
        ae_put_ptr(d + 8, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
        if (to != me) {
            uint32_t lo = proc_psn(me);
            uint8_t psn[8] = { 0, 0, 0, 0, (uint8_t)(lo >> 24), (uint8_t)(lo >> 16), (uint8_t)(lo >> 8), (uint8_t)lo };
            if (!ae_create_desc(typeProcessSerialNumber, psn, 8, d)) {
                ae_put_desc(d + 8, 0, keyAddressAttr, d, true);
                ae_dispose_desc(d);
            }
        }
    }
    SetZone(z);
    if (e) {
        DisposePtr(d);
        return e;
    }
    Handle copy = rd32(d + 12);
    DisposePtr(d);
    if (to == me)
        e = nfae_post(a, &(struct nfae_msg){ copy, (int16_t)me, (uint8_t)how, rtid }) ? noErr : memFullErr;
    else
        e = proc_ae_send(to, copy, rtid, (uint8_t)how);
    if (e) {
        DisposeHandle(copy);
        return e;
    }
    if (how != kAEWaitReply)
        return noErr;
    /* Wait while the others run: about a minute by default, for ever
     * with kNoTimeOut. */
    uint32_t now = TickCount();
    uint32_t until = timeout == kNoTimeOut ? 0xFFFFFFFFu : now + (uint32_t)(timeout < 0 ? 3600 : timeout);
    if (until < now)
        until = 0xFFFFFFFFu;
    if (a->reply)
        DisposeHandle(a->reply);
    a->reply = 0;
    a->waiting = true;
    a->wait_rtid = rtid;
    bool alive = proc_ae_await(a, to, until);
    a->waiting = false;
    if (a->reply) {
        if (reply)
            reply->descriptorType = typeAppleEvent, reply->dataHandle = a->reply;
        else
            DisposeHandle(a->reply);
        a->reply = 0;
        return noErr;
    }
    return alive ? errAETimeout : connectionInvalid;
}

OSErr GetCurrentProcess(ProcessSerialNumber *psn)
{
    if (!psn)
        return paramErr;
    psn->highLongOfPSN = 0, psn->lowLongOfPSN = proc_psn(proc_current());
    return noErr;
}

OSErr GetFrontProcess(ProcessSerialNumber *psn)
{
    if (!psn)
        return paramErr;
    psn->highLongOfPSN = 0, psn->lowLongOfPSN = proc_psn(proc_front());
    return noErr;
}

/* ---- the Process Manager's side ---- */
bool nfae_reply(struct nf_ae *a, Handle reply, int16_t rtid, bool queue)
{
    if (a->waiting && rtid == a->wait_rtid && !a->reply) {
        a->reply = reply;
        return true;
    }
    return queue && nfae_post(a, &(struct nfae_msg){ reply, -1, kAENoReply, rtid });
}

bool nfae_post(struct nf_ae *a, const struct nfae_msg *m)
{
    if (!a->aware || a->nq == NFAE_QUEUE)
        return false;
    a->q[a->nq++] = *m;
    return true;
}

bool nfae_required(struct nf_ae *a, const char *doc)
{
    if (!a->aware)
        return false;
    uint8_t spec[70];
    if (doc) {
        int16_t vref;
        int32_t par;
        uint8_t name[64];
        if (fm_path_spec(doc, &vref, &par, name))
            return false;
        spec[0] = (uint8_t)((uint16_t)vref >> 8), spec[1] = (uint8_t)vref;
        spec[2] = (uint8_t)((uint32_t)par >> 24), spec[3] = (uint8_t)((uint32_t)par >> 16);
        spec[4] = (uint8_t)((uint32_t)par >> 8), spec[5] = (uint8_t)par;
        memcpy(spec + 6, name, 64);
    }
    THz z = GetZone();
    SetZone(SystemZone());                      /* the system sends it */
    uint32_t d = scratch();
    OSErr e = d ? ae_create_event(kCoreEventClass, doc ? kAEOpenDocuments : kAEOpenApplication, 0, -1, 0, d)
                : memFullErr;
    if (!e && doc) {
        e = ae_create_list(false, d + 8);
        if (!e)
            e = ae_put_ptr(d + 8, 0, 0, typeFSS, spec, 70, false);
        if (!e)
            e = ae_put_desc(d, 0, keyDirectObject, d + 8, false);
        ae_dispose_desc(d + 8);
    }
    if (!e) {
        uint8_t src[2] = { 0, 3 };              /* keyEventSourceAttr: kAELocalProcess */
        ae_put_ptr(d, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
    }
    bool ok = false;
    if (!e) {
        struct nfae_msg m = { rd32(d + 4), -1, kAENoReply, 0 };
        ok = nfae_post(a, &m);
        if (!ok)
            ae_dispose_desc(d);
    } else if (d)
        ae_dispose_desc(d);
    if (d)
        DisposePtr(d);
    SetZone(z);
    return ok;
}

bool nfae_high_level(struct nf_ae *a, uint16_t mask, EventRecord *e, bool remove)
{
    if (!(mask & highLevelEventMask) || !a->nq)
        return false;
    uint32_t d = scratch();
    if (!d)
        return false;
    wr32(d, typeAppleEvent), wr32(d + 4, a->q[0].ev);
    uint32_t cls, id;
    class_id(d, &cls, &id);
    DisposePtr(d);
    memset(e, 0, sizeof *e);
    e->what = kHighLevelEvent;
    e->message = cls;
    e->where = (Point){ (int16_t)(id >> 16), (int16_t)id };
    if (remove) {
        if (a->received.ev)
            DisposeHandle(a->received.ev);      /* never processed: no reply goes back */
        a->received = a->q[0];
        memmove(&a->q[0], &a->q[1], sizeof a->q[0] * (size_t)--a->nq);
    }
    return true;
}

void nfae_drop(struct nf_ae *a)
{
    for (int i = 0; i < a->nq; i++)
        DisposeHandle(a->q[i].ev);
    a->nq = 0;
    if (a->received.ev)
        DisposeHandle(a->received.ev);
    a->received.ev = 0;
    if (a->reply)
        DisposeHandle(a->reply);
    a->reply = 0;
    a->waiting = false;
}
