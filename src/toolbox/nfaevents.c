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

enum { kAENoReply = 1 };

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
        desc_out(d + 8, &reply);
        err = a->h[i].fn(&ev, &reply, a->h[i].refcon);
    }
    Handle reply = rd32(d + 8) == typeAppleEvent ? rd32(d + 12) : 0;
    if (err && reply) {
        uint32_t t;
        int32_t n;
        if (ae_size_of(d + 8, 0, keyErrorNumber, false, &t, &n) == errAEDescNotFound) {
            uint8_t eb[2] = { (uint8_t)((uint16_t)err >> 8), (uint8_t)err };
            ae_put_ptr(d + 8, 0, keyErrorNumber, typeShortInteger, eb, 2, false);
        }
    }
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

/* ---- the Process Manager's side ---- */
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
}
