/*
 * Apple events for 68k applications (milestone 8j) - original code,
 * included by dispatch.c after moretraps.inc. The data side is
 * src/toolbox/aem.c; this is the 68k side: _Pack8's calls, the handlers
 * an application installs, and Apple events reaching it through
 * WaitNextEvent as kHighLevelEvent (Inside Macintosh: Interapplication
 * Communication, chapters 3 to 5, and Processes, chapter 1).
 *
 * An application whose 'SIZE' -1 resource sets isHighLevelEventAware gets
 * an Open Application event, or Open Documents with the document the
 * Finder opened it with, as its first event, and Open Documents for a
 * document opened later while it runs. It can send Apple events to
 * itself (AESend to kCurrentProcess or its own serial number). Ninefold
 * has no other Apple event senders or receivers yet.
 */
enum { kHighLevelEvent = 23, highLevelEventMask = 0x400 };
enum { kAENoReply = 1, kAEQueueReply = 2, kAEWaitReply = 3 };

static bool ae_aware(int16_t resfile)
{
    int16_t cur = CurResFile();
    UseResFile(resfile);
    Handle h = Get1Resource(FOUR_CC('S', 'I', 'Z', 'E'), -1);
    if (!h)
        h = Get1Resource(FOUR_CC('S', 'I', 'Z', 'E'), 0);
    UseResFile(cur);
    return h && deref(h) && GetHandleSize(h) >= 2 && (rd16(deref(h)) & 0x0040);   /* isHighLevelEventAware */
}

/* A guest AEDesc for a moment (two of them: 16 bytes); 0 if no memory. */
static uint32_t ae_scratch(void) { return NewPtrClear(16); }

static void ae_queue(struct mac68k_app *app, Handle ev)
{
    if (app->ae_queued == MAC68K_MAXAEQ) {
        DisposeHandle(ev);
        say("mac68k: an Apple event was dropped: %d are waiting already", MAC68K_MAXAEQ);
        return;
    }
    app->ae_queue[app->ae_queued++] = ev;
}

/* oapp, or odoc / pdoc with these documents (FSSpecs: 70 bytes each, native) */
static void ae_post_core(struct mac68k_app *app, uint32_t id, const uint8_t (*specs)[70], int n)
{
    if (!app->ae_aware)
        return;
    uint32_t d = ae_scratch();
    if (!d)
        return;
    uint8_t psn[8] = { 0, 0, 0, 0, 0, 0, 0, kCurrentProcess };
    uint32_t addr = d + 8;
    OSErr e = ae_create_desc(typeProcessSerialNumber, psn, 8, addr);
    if (!e)
        e = ae_create_event(kCoreEventClass, id, addr, -1, 0, d);
    ae_dispose_desc(addr);
    if (!e && n) {
        uint32_t list = d + 8;
        e = ae_create_list(false, list);
        for (int i = 0; !e && i < n; i++)
            e = ae_put_ptr(list, 0, 0, typeFSS, specs[i], 70, false);
        if (!e)
            e = ae_put_desc(d, 0, keyDirectObject, list, false);
        ae_dispose_desc(list);
    }
    if (!e) {
        uint8_t src[2] = { 0, 3 };                      /* keyEventSourceAttr: kAELocalProcess */
        ae_put_ptr(d, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
        ae_queue(app, rd32(d + 4));
    } else
        ae_dispose_desc(d);
    DisposePtr(d);
}

static bool spec_of(const char *path, uint8_t spec[70])
{
    int16_t vref;
    int32_t par;
    uint8_t name[64];
    if (fm_path_spec(path, &vref, &par, name))
        return false;
    memset(spec, 0, 70);
    spec[0] = (uint8_t)((uint16_t)vref >> 8), spec[1] = (uint8_t)vref;
    spec[2] = (uint8_t)((uint32_t)par >> 24), spec[3] = (uint8_t)((uint32_t)par >> 16);
    spec[4] = (uint8_t)((uint32_t)par >> 8), spec[5] = (uint8_t)par;
    memcpy(spec + 6, name, 64);
    return true;
}

bool mac68k_open_document(struct mac68k_app *app, const char *path)
{
    uint8_t spec[1][70];
    if (!app->ae_aware || !spec_of(path, spec[0]))
        return false;
    ae_post_core(app, kAEOpenDocuments, spec, 1);
    return true;
}

static void ae_drop_all(struct mac68k_app *app)
{
    for (int i = 0; i < app->ae_queued; i++)
        DisposeHandle(app->ae_queue[i]);
    app->ae_queued = 0;
    if (app->ae_received)
        DisposeHandle(app->ae_received);
    app->ae_received = 0;
}

/* ---- events through the Event Manager ---- */
static bool ae_event_for(struct mac68k_app *app, int16_t mask, bool take, EventRecord *e)
{
    if (!(mask & highLevelEventMask) || !app->ae_queued)
        return false;
    Handle h = app->ae_queue[0];
    uint32_t d = ae_scratch();
    if (!d)
        return false;
    wr32(d, typeAppleEvent), wr32(d + 4, h);
    uint8_t b[4] = { 0 };
    uint32_t cls = 0, id = 0;
    if (!ae_get(d, 0, keyEventClassAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        cls = be32(b);
    if (!ae_get(d, 0, keyEventIDAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        id = be32(b);
    DisposePtr(d);
    memset(e, 0, sizeof *e);
    e->what = kHighLevelEvent;
    e->message = cls;
    e->where = (Point){ (int16_t)(id >> 16), (int16_t)id };
    e->when = TickCount();
    if (take) {
        if (app->ae_received)
            DisposeHandle(app->ae_received);            /* never accepted */
        app->ae_received = h;
        memmove(&app->ae_queue[0], &app->ae_queue[1], sizeof app->ae_queue[0] * (size_t)--app->ae_queued);
    }
    return true;
}

static void event_trap(struct trapctx *t, int kind)        /* 0 GetNextEvent, 1 WaitNextEvent, 2 EventAvail */
{
    uint32_t sp = t->sp;
    unsigned args = kind == 1 ? 12 : 4;
    uint32_t p1 = rd32(sp + (kind == 1 ? 8 : 0));
    EventRecord a1;
    bool h1 = arg_in(t, p1, 16, &a1, sizeof a1, get_evt);
    if (t->failed)
        return;
    int16_t mask = (int16_t)rd16(sp + args);
    bool r;
    if (ae_event_for(t->app, mask, kind != 2, &a1))
        r = true;
    else if (kind == 1)
        r = WaitNextEvent(mask, &a1, rd32(sp + 4), rd32(sp + 0));
    else
        r = kind == 0 ? GetNextEvent(mask, &a1) : EventAvail(mask, &a1);
    if (h1)
        put_evt(p1, &a1);
    t->sp = sp + args + 2;
    wr8(t->sp, r ? 1 : 0);
}
static void sp_GetNextEvent(struct trapctx *t) { event_trap(t, 0); }
static void sp_WaitNextEvent(struct trapctx *t) { event_trap(t, 1); }
static void sp_EventAvail(struct trapctx *t) { event_trap(t, 2); }

/* ---- handlers ---- */
static int ae_find_handler(struct mac68k_app *app, uint32_t cls, uint32_t id)
{
    for (int i = 0; i < MAC68K_MAXAEH; i++)
        if (app->ae_handlers[i].proc && app->ae_handlers[i].cls == cls && app->ae_handlers[i].id == id)
            return i;
    return -1;
}

/* Call the handler for the event at guest descriptor ev (reply: a guest
 * descriptor, typeNull if none is wanted). Its result, or
 * errAEEventNotHandled. */
static OSErr ae_dispatch(struct mac68k_app *app, uint32_t ev, uint32_t reply)
{
    uint8_t b[4];
    uint32_t cls = 0, id = 0;
    if (!ae_get(ev, 0, keyEventClassAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        cls = be32(b);
    if (!ae_get(ev, 0, keyEventIDAttr, true, typeType, NULL, NULL, b, 4, NULL, 0))
        id = be32(b);
    int i = ae_find_handler(app, cls, id);
    if (i < 0) i = ae_find_handler(app, cls, typeWildCard);
    if (i < 0) i = ae_find_handler(app, typeWildCard, id);
    if (i < 0) i = ae_find_handler(app, typeWildCard, typeWildCard);
    OSErr e = errAEEventNotHandled;
    if (i >= 0) {
        Handle saved = app->ae_current;
        app->ae_current = rd32(ev + 4);
        /* FUNCTION handler(theAppleEvent, reply: AppleEvent; refcon: LONGINT): OSErr */
        uint32_t args[3] = { ev, reply, app->ae_handlers[i].refcon };
        static const uint8_t sizes[3] = { 4, 4, 4 };
        e = (OSErr)(int16_t)call68k(app, app->ae_handlers[i].proc, 2, args, sizes, 3);
        app->ae_current = saved;
    }
    if (e && rd32(reply) == typeAppleEvent) {
        uint8_t eb[2] = { (uint8_t)((uint16_t)e >> 8), (uint8_t)e };
        uint32_t tt;
        int32_t ss;
        if (ae_size_of(reply, 0, keyErrorNumber, false, &tt, &ss) == errAEDescNotFound)
            ae_put_ptr(reply, 0, keyErrorNumber, typeShortInteger, eb, 2, false);
    }
    return e;
}

/* Is this address descriptor this application? */
static bool ae_is_self(struct mac68k_app *app, uint32_t addr)
{
    (void)app;
    if (rd32(addr) != typeProcessSerialNumber || !rd32(addr + 4) || GetHandleSize(rd32(addr + 4)) < 8)
        return false;
    uint32_t p = deref(rd32(addr + 4));
    if (rd32(p))
        return false;
    uint32_t lo = rd32(p + 4);
    return lo == kCurrentProcess || lo == PSN_BASE + (uint32_t)pm_current();
}

/* AESend: only to itself. */
static OSErr ae_send(struct mac68k_app *app, uint32_t ev, uint32_t reply, int32_t mode)
{
    ae_set_null(reply);
    if (rd32(ev) != typeAppleEvent || !ae_is_aggregate(ev))
        return errAENotAppleEvent;
    uint32_t s = ae_scratch();
    if (!s)
        return memFullErr;
    OSErr e = ae_get(ev, 0, keyAddressAttr, true, typeWildCard, NULL, NULL, NULL, 0, NULL, s);
    bool self = !e && ae_is_self(app, s);
    ae_dispose_desc(s);
    if (e) {
        DisposePtr(s);
        return errAEUnknownAddressType;
    }
    if (!self) {
        DisposePtr(s);
        return procNotFound;                            /* no other process takes Apple events yet */
    }
    uint8_t src[2] = { 0, 2 };                          /* kAESameProcess */
    if ((mode & 3) == kAEWaitReply) {
        /* handled at once; the reply is an Apple event (kAEAnswer) */
        e = ae_create_event(kCoreEventClass, kAEAnswer, 0, 0, 0, reply);
        if (!e) {
            ae_put_ptr(ev, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
            ae_dispatch(app, ev, reply);                /* its error goes in the reply */
        }
        DisposePtr(s);
        return e;
    }
    if ((mode & 3) != kAENoReply && (mode & 3) != kAEQueueReply) {
        DisposePtr(s);
        return errAEUnknownSendMode;
    }
    e = ae_duplicate(ev, s);
    if (!e) {
        ae_put_ptr(s, 0, keyEventSourceAttr, typeShortInteger, src, 2, true);
        ae_queue(app, rd32(s + 4));
    }
    DisposePtr(s);
    return e;
}

/* ---- _Pack8 ---- */
static void sp_Pack8(struct trapctx *t)
{
    ARGS;
    struct mac68k_app *app = t->app;
    uint32_t d0 = app->cpu.d[0];
    unsigned sel = d0 & 0xff, argbytes = ((d0 >> 8) & 0xff) * 2u;
    if (!ok_range(sp, argbytes + 2)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    #define L(o) rd32(sp + (o))
    #define W(o) ((int16_t)rd16(sp + (o)))
    #define DESC(o) (arg_ptr(t, L(o), 8) ? L(o) : 0)
    #define OUT32(a, v) do { uint32_t a_ = (a); if (a_ && arg_ptr(t, a_, 4)) wr32(a_, (v)); } while (0)
    OSErr e = noErr;
    switch (sel) {
    case 0x25: {                                        /* AECreateDesc(type, data, size, VAR desc) */
        uint32_t out = DESC(0);
        int32_t n = (int32_t)L(4);
        const void *p = n > 0 ? arg_ptr(t, L(8), (uint32_t)n) : "";
        if (t->failed)
            return;
        e = ae_create_desc(L(12), p, n, out);
        break;
    }
    case 0x04: { uint32_t d = DESC(0); if (t->failed) return; e = ae_dispose_desc(d); break; }
    case 0x03: {                                        /* AECoerceDesc(desc, type, VAR out) */
        uint32_t out = DESC(0), d = DESC(8);
        if (t->failed)
            return;
        e = ae_coerce_desc(d, L(4), out);
        break;
    }
    case 0x02: {                                        /* AECoercePtr(type, data, size, want, VAR out) */
        uint32_t out = DESC(0);
        int32_t n = (int32_t)L(8);
        const void *p = n > 0 ? arg_ptr(t, L(12), (uint32_t)n) : "";
        if (t->failed)
            return;
        e = ae_coerce_ptr(L(16), p, n, L(4), out);
        break;
    }
    case 0x05: {                                        /* AEDuplicateDesc(src, VAR dst) */
        uint32_t dst = DESC(0), src = DESC(4);
        if (t->failed)
            return;
        e = ae_duplicate(src, dst);
        break;
    }
    case 0x06: {                                        /* AECreateList(prefix, prefixSize, isRecord, VAR list) */
        uint32_t out = DESC(0);
        if (t->failed)
            return;
        e = ae_create_list(rd8(sp + 4) != 0, out);      /* the prefix is not needed */
        break;
    }
    case 0x07: {                                        /* AECountItems(list, VAR count) */
        uint32_t l = DESC(4);
        if (t->failed)
            return;
        int32_t n;
        e = ae_count(l, &n);
        OUT32(L(0), (uint32_t)n);
        break;
    }
    case 0x08: case 0x0F: case 0x16: {                  /* AEPutPtr, AEPutParamPtr, AEPutAttributePtr */
        int32_t n = (int32_t)L(0);
        const void *p = n > 0 ? arg_ptr(t, L(4), (uint32_t)n) : "";
        uint32_t l = DESC(16);
        if (t->failed)
            return;
        if (sel == 0x08)
            e = ae_put_ptr(l, (int32_t)L(12), 0, L(8), p, n, false);
        else
            e = ae_put_ptr(l, 0, L(12), L(8), p, n, sel == 0x16);
        break;
    }
    case 0x09: case 0x10: case 0x27: {                  /* AEPutDesc, AEPutParamDesc, AEPutAttributeDesc */
        uint32_t d = DESC(0), l = DESC(8);
        if (t->failed)
            return;
        e = sel == 0x09 ? ae_put_desc(l, (int32_t)L(4), 0, d, false) : ae_put_desc(l, 0, L(4), d, sel == 0x27);
        break;
    }
    case 0x0A: {                                        /* AEGetNthPtr(list, index, want, VAR key, VAR type, data, max, VAR size) */
        uint32_t l = DESC(28);
        int32_t max = (int32_t)L(4);
        void *buf = max > 0 ? arg_ptr(t, L(8), (uint32_t)max) : NULL;
        if (t->failed)
            return;
        uint32_t k = 0, ty = 0;
        int32_t n = 0;
        e = ae_get(l, (int32_t)L(24), 0, false, L(20), &k, &ty, buf, max, &n, 0);
        if (!e) {
            OUT32(L(16), k);
            OUT32(L(12), ty);
            OUT32(L(0), (uint32_t)n);
        }
        break;
    }
    case 0x0B: {                                        /* AEGetNthDesc(list, index, want, VAR key, VAR desc) */
        uint32_t out = DESC(0), l = DESC(16);
        if (t->failed)
            return;
        uint32_t k = 0;
        e = ae_get(l, (int32_t)L(12), 0, false, L(8), &k, NULL, NULL, 0, NULL, out);
        if (!e)
            OUT32(L(4), k);
        break;
    }
    case 0x2A: case 0x29: case 0x28: {                  /* AESizeOfNthItem, AESizeOfParam, AESizeOfAttribute */
        uint32_t l = DESC(12);
        if (t->failed)
            return;
        uint32_t ty;
        int32_t n;
        e = sel == 0x2A ? ae_size_of(l, (int32_t)L(8), 0, false, &ty, &n) : ae_size_of(l, 0, L(8), sel == 0x28, &ty, &n);
        if (!e) {
            OUT32(L(4), ty);
            OUT32(L(0), (uint32_t)n);
        }
        break;
    }
    case 0x0E: case 0x13: {                             /* AEDeleteItem(list, index), AEDeleteParam(rec, key) */
        uint32_t l = DESC(4);
        if (t->failed)
            return;
        e = sel == 0x0E ? ae_delete(l, (int32_t)L(0), 0, false) : ae_delete(l, 0, L(0), false);
        break;
    }
    case 0x11: case 0x15: {                             /* AEGetParamPtr, AEGetAttributePtr */
        uint32_t l = DESC(24);
        int32_t max = (int32_t)L(4);
        void *buf = max > 0 ? arg_ptr(t, L(8), (uint32_t)max) : NULL;
        if (t->failed)
            return;
        uint32_t ty = 0;
        int32_t n = 0;
        e = ae_get(l, 0, L(20), sel == 0x15, L(16), NULL, &ty, buf, max, &n, 0);
        if (!e) {
            OUT32(L(12), ty);
            OUT32(L(0), (uint32_t)n);
        }
        break;
    }
    case 0x12: case 0x26: {                             /* AEGetParamDesc, AEGetAttributeDesc */
        uint32_t out = DESC(0), l = DESC(12);
        if (t->failed)
            return;
        e = ae_get(l, 0, L(8), sel == 0x26, L(4), NULL, NULL, NULL, 0, NULL, out);
        break;
    }
    case 0x14: {                                        /* AECreateAppleEvent(class, id, target, returnID, transID, VAR evt) */
        uint32_t out = DESC(0), target = L(10);
        if (target && !arg_ptr(t, target, 8))
            return;
        if (t->failed)
            return;
        e = ae_create_event(L(18), L(14), target, W(8), (int32_t)L(4), out);
        break;
    }
    case 0x17: {                                        /* AESend(evt, VAR reply, mode, priority, timeout, idle, filter) */
        uint32_t ev = DESC(22), reply = DESC(18);
        if (t->failed)
            return;
        e = ae_send(app, ev, reply, (int32_t)L(14));
        break;
    }
    case 0x1B: {                                        /* AEProcessAppleEvent(theEventRecord) */
        uint32_t er = L(0);
        if (!arg_ptr(t, er, 16))
            return;
        if (rd16(er) != kHighLevelEvent || !app->ae_received) {
            e = errAENotAppleEvent;
            break;
        }
        uint32_t d = ae_scratch();
        if (!d) {
            e = memFullErr;
            break;
        }
        Handle h = app->ae_received;
        app->ae_received = 0;
        wr32(d, typeAppleEvent), wr32(d + 4, h);
        ae_set_null(d + 8);                             /* no reply is wanted */
        app->ae_suspended = false;
        e = ae_dispatch(app, d, d + 8);
        if (!app->ae_suspended)
            ae_dispose_desc(d);
        ae_dispose_desc(d + 8);
        DisposePtr(d);
        break;
    }
    case 0x1F: {                                        /* AEInstallEventHandler(class, id, proc, refcon, isSys) */
        uint32_t cls = L(14), id = L(10), proc = L(6);
        int i = ae_find_handler(app, cls, id);
        for (int k = 0; i < 0 && k < MAC68K_MAXAEH; k++)
            if (!app->ae_handlers[k].proc)
                i = k;
        if (i < 0 || !proc) {
            e = i < 0 ? memFullErr : paramErr;
            break;
        }
        app->ae_handlers[i].cls = cls, app->ae_handlers[i].id = id;
        app->ae_handlers[i].proc = proc, app->ae_handlers[i].refcon = L(2);
        break;
    }
    case 0x20: {                                        /* AERemoveEventHandler(class, id, proc, isSys) */
        int i = ae_find_handler(app, L(10), L(6));
        if (i < 0 || (L(2) && app->ae_handlers[i].proc != L(2)))
            e = errAEHandlerNotFound;
        else
            app->ae_handlers[i].proc = 0;
        break;
    }
    case 0x21: {                                        /* AEGetEventHandler(class, id, VAR proc, VAR refcon, isSys) */
        int i = ae_find_handler(app, L(14), L(10));
        if (i < 0)
            e = errAEHandlerNotFound;
        else {
            OUT32(L(6), app->ae_handlers[i].proc);
            OUT32(L(2), app->ae_handlers[i].refcon);
        }
        break;
    }
    case 0x1A: {                                        /* AEGetTheCurrentEvent(VAR evt) */
        uint32_t out = DESC(0);
        if (t->failed)
            return;
        if (app->ae_current)
            wr32(out, typeAppleEvent), wr32(out + 4, app->ae_current);
        else
            ae_set_null(out);
        break;
    }
    case 0x2C: {                                        /* AESetTheCurrentEvent(evt) */
        uint32_t d = DESC(0);
        if (t->failed)
            return;
        app->ae_current = rd32(d) == typeAppleEvent ? rd32(d + 4) : 0;
        break;
    }
    case 0x2B: {                                        /* AESuspendTheCurrentEvent: it is kept until resumed */
        uint32_t d = DESC(0);
        if (t->failed)
            return;
        (void)d;
        app->ae_suspended = true;                       /* AEProcessAppleEvent leaves it alone */
        break;
    }
    case 0x18: {                                        /* AEResumeTheCurrentEvent(evt, reply, dispatcher, refcon) */
        uint32_t ev = DESC(12), reply = DESC(8);
        if (t->failed)
            return;
        uint32_t proc = L(4);
        if (proc == 0xFFFFFFFFu)                        /* kAEUseStandardDispatch */
            ae_dispatch(app, ev, reply);
        else if (proc) {
            uint32_t args[3] = { ev, reply, L(0) };
            static const uint8_t sizes[3] = { 4, 4, 4 };
            call68k(app, proc, 2, args, sizes, 3);
        }
        ae_dispose_desc(ev);
        break;
    }
    case 0x1C:                                          /* AEInteractWithUser: it may */
        if (mac68k_hooks.proc_bring_front)
            mac68k_hooks.proc_bring_front(pm_current());
        break;
    case 0x1D: {                                        /* AEGetInteractionAllowed(VAR level) */
        uint32_t a = L(0);
        if (a && arg_ptr(t, a, 1))
            wr8(a, 1);                                  /* kAEInteractWithLocal */
        break;
    }
    case 0x1E: case 0x19: break;                        /* AESetInteractionAllowed, AEResetTimer */
    case 0x00: case 0x01: case 0x22: case 0x23:         /* special and coercion handlers: kept nowhere */
    case 0x37: case 0x38: case 0x35:                    /* object accessors, object callbacks */
        break;
    case 0x2D: case 0x24: case 0x39: case 0x3B:         /* get special / coercion handler, object accessor */
        e = errAEHandlerNotFound;
        break;
    case 0x36:                                          /* AEResolve: no object model */
        e = errAENoSuchObject;
        break;
    case 0x3A: {                                        /* AEDisposeToken */
        uint32_t d = DESC(0);
        if (t->failed)
            return;
        e = ae_dispose_desc(d);
        break;
    }
    default:
        t->failed = true;
        end_app(app, "it called the Apple Event Manager with selector $%04X, which Ninefold doesn't have",
                (unsigned)(d0 & 0xffff));
        return;
    }
    #undef L
    #undef W
    #undef DESC
    #undef OUT32
    if (t->failed)
        return;
    t->sp = sp + argbytes;
    wr16(t->sp, (uint16_t)e);
}
