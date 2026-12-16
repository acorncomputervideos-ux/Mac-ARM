/*
 * The Thread Manager: ThreadsLib for PowerPC applications (docs/PPC.md),
 * and since 0.59 the same calls for 68k applications built with
 * Ninefold's glue (sdk68k/threadsglue68k.c, lib68.inc; docs/MAC68K.md).
 * Included by powerpc.inc. Original code, written from Inside Macintosh:
 * Thread Manager; no Apple code.
 *
 * Cooperative threads, as on a Power Macintosh (whose Thread Manager has
 * no preemptive ones for PowerPC code; Ninefold has none for 68k code
 * either). Each thread has its own registers (PowerPC or 68k) and its
 * own stack in the application's heap; the
 * application's own thread (kApplicationThreadID) is the one main runs
 * on. A thread runs until it calls YieldToAnyThread, YieldToThread,
 * SetThreadState or DisposeThread, or returns from its entry routine;
 * then Ninefold saves its registers and loads the next one's.
 *
 * Switches happen only in a call the application makes itself, not in
 * one made from a callback (the Toolbox calling the application back,
 * qsort's comparison, a thread's switcher or terminator): those run on
 * the stack of the call that made them, which a switch would leave
 * behind. There a yield does nothing and returns noErr.
 */

enum { kNoThreadID = 0, kCurrentThreadID = 1, kApplicationThreadID = 2 };
enum { kReadyThreadState = 0, kStoppedThreadState = 1, kRunningThreadState = 2 };
enum { kCooperativeThread = 1, kPreemptiveThread = 2 };
enum { kNewSuspend = 1, kUsePremadeThread = 2, kCreateIfNeeded = 4, kFPUNotNeeded = 8, kExactMatchThread = 16 };
enum { threadTooManyReqsErr = -617, threadNotFoundErr = -618, threadProtocolErr = -619 };
#define THREAD_MAX 32
#define THREAD_STACK_DEFAULT (64u * 1024)
#define THREAD_STACK_MIN (8u * 1024)
#define THREAD_TASKREF 0x4E665468u          /* 'NfTh': the one task, the application */

struct mac68k_thread {
    uint32_t id;                            /* 0: a free slot */
    uint8_t state;
    bool started;                           /* its entry routine has been called */
    bool premade;                           /* from the pool: back to it when recycled */
    uint32_t gpr[32], cr, xer, lr, ctr, pc, fpscr;
    uint64_t fpr[32];
    /* a 68k application's: the programmer's model */
    uint32_t d[8], a[8];
    uint16_t sr;
    uint8_t ccr[5];                         /* X N Z V C */
    xf fp[8];
    uint32_t fpcr, fpsr, fpiar;
    uint32_t stack, stack_top;
    uint32_t entry, param, result;          /* entry: a transition vector */
    uint32_t term, term_param, sw_in, sw_in_param, sw_out, sw_out_param;
};

struct mac68k_threads {
    struct mac68k_thread t[THREAD_MAX];     /* t[0]: the application's own */
    int cur;
    uint32_t next_id;
    uint32_t scheduler;
    uint32_t info;                          /* a SchedulerInfoRec for the scheduler */
    int critical;
    int pool;                               /* premade cooperative threads */
    uint32_t pool_stack;
    /* 68k: a switch waits until the call that asked for it has written
     * its results into the thread leaving (lib68.inc does it then) */
    int pending;                            /* the slot to switch to, plus 1; 0: none */
    bool pending_save;                      /* false: the thread leaving has ended */
};

static struct mac68k_threads *th_of(struct mac68k_app *app)
{
    if (app->threads)
        return app->threads;
#ifdef HOST_TEST
    struct mac68k_threads *T = malloc(sizeof *T);
#else
    struct mac68k_threads *T = kmalloc(sizeof *T);
#endif
    if (!T)
        return NULL;
    memset(T, 0, sizeof *T);
    T->t[0].id = kApplicationThreadID;
    T->t[0].state = kRunningThreadState;
    T->t[0].started = true;
    T->next_id = kApplicationThreadID + 1;
    app->threads = T;
    return T;
}

/* When the application is unloaded. Its threads' stacks are in its heap,
 * which goes with it; the stack it started on is put back. */
static void th_free(struct mac68k_app *app)
{
    struct mac68k_threads *T = app->threads;
    if (T && T->cur != 0 && app->ppc) {            /* a PowerPC program's own stack */
        app->ppc_stack = T->t[0].stack;
        app->ppc_stack_top = T->t[0].stack_top;
    }
#ifdef HOST_TEST
    free(app->threads);
#else
    kfree(app->threads);
#endif
    app->threads = NULL;
}

/* the slot of a thread, kCurrentThreadID meaning the one running; -1 */
static int th_find(struct mac68k_threads *T, uint32_t id)
{
    if (id == kCurrentThreadID)
        return T->cur;
    if (id == kNoThreadID)
        return -1;
    for (int i = 0; i < THREAD_MAX; i++)
        if (T->t[i].id == id)
            return i;
    return -1;
}

/* A routine the application gave: a routine descriptor's PowerPC
 * routine, or a transition vector as it is. 0: 68k code, not handled. */
static uint32_t th_proc(uint32_t upp)
{
    if (mac68k_current && !mac68k_current->ppc)     /* 68k: the routine itself */
        return upp && ok_range(upp, 2) ? upp : 0;
    if (!upp || !ok_range(upp, 8))
        return 0;
    if (ok_range(upp, 32) && rd16(upp) == 0xAAFE)
        return (rd8(upp + 17) & 0x0f) == 1 ? rd32(upp + 20) + (rd16(upp + 18) & 1 ? upp : 0) : 0;
    return upp;
}

/* A switcher or terminator: (ThreadID, void *param). On the 68k a Pascal
 * routine, as Inside Macintosh declares them. */
static void th_callback(struct mac68k_app *app, uint32_t upp, uint32_t a, uint32_t b)
{
    uint32_t proc = th_proc(upp), args[2] = { a, b };
    if (!proc)
        return;
    if (!app->ppc) {
        static const uint8_t sizes[2] = { 4, 4 };
        call68k(app, proc, 0, args, sizes, 2);
        return;
    }
    ppc_call(app, proc, args, 2);
}

/* the application's scheduler: (SchedulerInfoRecPtr): ThreadID */
static uint32_t th_scheduler(struct mac68k_app *app, uint32_t upp, uint32_t info)
{
    uint32_t proc = th_proc(upp);
    if (!proc)
        return kNoThreadID;
    if (!app->ppc) {
        static const uint8_t sizes[1] = { 4 };
        return call68k(app, proc, 4, &info, sizes, 1);
    }
    return ppc_call(app, proc, &info, 1);
}

static void th_save(struct mac68k_app *app, struct mac68k_thread *t)
{
    if (!app->ppc) {
        struct m68k_cpu *c = &app->cpu;
        memcpy(t->d, c->d, sizeof t->d);
        memcpy(t->a, c->a, sizeof t->a);
        memcpy(t->fp, c->fp, sizeof t->fp);
        t->pc = c->pc, t->sr = c->sr, t->fpcr = c->fpcr, t->fpsr = c->fpsr, t->fpiar = c->fpiar;
        t->ccr[0] = c->x, t->ccr[1] = c->n, t->ccr[2] = c->z, t->ccr[3] = c->v, t->ccr[4] = c->c;
        return;
    }
    struct ppc_cpu *p = &app->pcpu;
    memcpy(t->gpr, p->gpr, sizeof t->gpr);
    memcpy(t->fpr, p->fpr, sizeof t->fpr);
    t->cr = p->cr, t->xer = p->xer, t->lr = p->lr, t->ctr = p->ctr, t->pc = p->pc, t->fpscr = p->fpscr;
    t->stack = app->ppc_stack, t->stack_top = app->ppc_stack_top;
}

/* A 68k thread starts with its stack holding a long word for a Pascal
 * routine's result, its parameter and a return address that ends it,
 * which suits a C entry routine and a Pascal one alike (the result is
 * taken from D0, as a C routine leaves it); its registers are clear but
 * for A5, the application's globals, and A7. */
static void th_load68(struct mac68k_app *app, struct mac68k_thread *t)
{
    struct m68k_cpu *c = &app->cpu;
    if (!t->started) {
        uint32_t a5 = c->a[5];
        memset(t->d, 0, sizeof t->d);
        memset(t->a, 0, sizeof t->a);
        memset(t->fp, 0, sizeof t->fp);
        uint32_t sp = (t->stack_top - 16) & ~3u;
        wr32(sp -= 4, 0);
        wr32(sp -= 4, t->param);
        wr32(sp -= 4, MAC68K_THREAD_END);
        t->a[5] = a5, t->a[7] = sp;
        t->pc = t->entry;
        t->sr = c->sr & 0xff00;
        memset(t->ccr, 0, sizeof t->ccr);
        t->fpcr = c->fpcr, t->fpsr = 0, t->fpiar = 0;
        t->started = true;
    }
    memcpy(c->d, t->d, sizeof t->d);
    memcpy(c->a, t->a, sizeof t->a);
    memcpy(c->fp, t->fp, sizeof t->fp);
    c->pc = t->pc, c->sr = t->sr, c->fpcr = t->fpcr, c->fpsr = t->fpsr, c->fpiar = t->fpiar;
    c->x = t->ccr[0], c->n = t->ccr[1], c->z = t->ccr[2], c->v = t->ccr[3], c->c = t->ccr[4];
}

static void th_load(struct mac68k_app *app, struct mac68k_thread *t)
{
    if (!app->ppc) {
        th_load68(app, t);
        return;
    }
    struct ppc_cpu *p = &app->pcpu;
    if (!t->started) {                      /* a fresh stack and the entry routine's registers */
        memset(t->gpr, 0, sizeof t->gpr);
        uint32_t sp = (t->stack_top - 64) & ~15u;
        wr32(sp, 0);                        /* the end of the back chain */
        t->gpr[1] = sp;
        t->gpr[2] = rd32(t->entry + 4);
        t->gpr[3] = t->param;
        t->pc = rd32(t->entry);
        t->lr = MAC68K_PPC_THREAD_END;
        t->cr = t->xer = t->ctr = 0;
        t->fpscr = p->fpscr & 3;            /* the rounding mode carries over */
        memset(t->fpr, 0, sizeof t->fpr);
        t->started = true;
    }
    memcpy(p->gpr, t->gpr, sizeof t->gpr);
    memcpy(p->fpr, t->fpr, sizeof t->fpr);
    p->cr = t->cr, p->xer = t->xer, p->lr = t->lr, p->ctr = t->ctr, p->pc = t->pc, p->fpscr = t->fpscr;
    p->reserved = false;
    app->ppc_stack = t->stack, app->ppc_stack_top = t->stack_top;
}

/* The next thread to run, other than slot `not`: the suggested one if it
 * is ready, then the application's scheduler's choice, then the next
 * ready one after the current. -1: none. */
static int th_pick(struct mac68k_app *app, struct mac68k_threads *T, uint32_t suggested, int not)
{
    int s = suggested == kCurrentThreadID ? -1 : th_find(T, suggested);
    if (s >= 0 && s != not && T->t[s].state == kReadyThreadState)
        return s;
    if (T->scheduler && T->info) {
        wr32(T->info, 16);                  /* InfoRecSize */
        wr32(T->info + 4, T->t[T->cur].id);
        wr32(T->info + 8, s >= 0 ? T->t[s].id : kNoThreadID);
        wr32(T->info + 12, kNoThreadID);    /* no thread is ever interrupted */
        int c = th_find(T, th_scheduler(app, T->scheduler, T->info));
        if (c >= 0 && c != not && T->t[c].state == kReadyThreadState)
            return c;
    }
    for (int k = 1; k <= THREAD_MAX; k++) {
        int i = (T->cur + k) % THREAD_MAX;
        if (i != not && T->t[i].id && T->t[i].state == kReadyThreadState)
            return i;
    }
    return -1;
}

/* Leave the current thread for slot `to`. The current one's registers are
 * saved as they are, so the caller has already put its result in r3 and
 * its return address in pc; `save` false for a thread that has ended. */
static void th_switch(struct mac68k_app *app, struct mac68k_threads *T, int to, bool save)
{
    struct mac68k_thread *from = &T->t[T->cur], *t = &T->t[to];
    if (save) {
        if (from->sw_out)
            th_callback(app, from->sw_out, from->id, from->sw_out_param);
        th_save(app, from);
        if (from->state == kRunningThreadState)
            from->state = kReadyThreadState;
    }
    T->cur = to;
    t->state = kRunningThreadState;
    th_load(app, t);
    if (t->sw_in)
        th_callback(app, t->sw_in, t->id, t->sw_in_param);
    if (app->ppc)
        app->ppc_switched = true;
}

/* 68k: the switch a call asked for, now that its results are in place. */
static void th_switch_pending(struct mac68k_app *app)
{
    struct mac68k_threads *T = app->threads;
    if (!T || !T->pending)
        return;
    int to = T->pending - 1;
    T->pending = 0;
    th_switch(app, T, to, T->pending_save);
}

/* Return `err` from the call being made, after switching to `to`. */
static uint32_t th_yield_to(struct mac68k_app *app, struct mac68k_threads *T, int to, uint32_t err)
{
    if (!app->ppc) {
        T->pending = to + 1, T->pending_save = true;
        return err;
    }
    struct ppc_cpu *p = &app->pcpu;
    p->gpr[3] = err;
    p->pc = p->lr;
    th_switch(app, T, to, true);
    return err;
}

/* A thread is done: its terminator runs, its stack goes back to the heap. */
static void th_finish(struct mac68k_app *app, struct mac68k_threads *T, int i, uint32_t result, bool recycle)
{
    struct mac68k_thread *t = &T->t[i];
    if (t->result && ok_range(t->result, 4))
        wr32(t->result, result);
    if (t->term)
        th_callback(app, t->term, t->id, t->term_param);
    if (t->stack)
        DisposePtr(t->stack);
    if (recycle && t->premade)
        T->pool++;
    memset(t, 0, sizeof *t);
}

/* The thread running has ended (it returned, or disposed of itself): on
 * to another; the application's own thread if no other is ready. */
static void th_end_current(struct mac68k_app *app, struct mac68k_threads *T, uint32_t result, bool recycle)
{
    int i = T->cur;
    th_finish(app, T, i, result, recycle);
    int next = th_pick(app, T, kNoThreadID, i);
    if (next < 0) {
        next = 0;                           /* nothing ready: wake the application's thread */
        T->t[0].state = kReadyThreadState;
    }
    if (!app->ppc) {
        T->pending = next + 1, T->pending_save = false;
        return;
    }
    th_switch(app, T, next, false);
}

/* A 68k thread's entry routine returned (to MAC68K_THREAD_END). */
static void m68k_thread_returned(struct mac68k_app *app)
{
    struct mac68k_threads *T = app->threads;
    if (!T || T->cur == 0 || app->depth) {
        end_app(app, "it returned to the end of a thread it wasn't in");
        return;
    }
    th_end_current(app, T, app->cpu.d[0], false);
    th_switch_pending(app);
}

/* A thread's entry routine returned (to MAC68K_PPC_THREAD_END). */
static bool ppc_thread_returned(struct mac68k_app *app)
{
    struct mac68k_threads *T = app->threads;
    if (!T || T->cur == 0 || app->depth) {
        end_app(app, "it returned to the end of a thread it wasn't in");
        return false;
    }
    th_end_current(app, T, app->pcpu.gpr[3], false);
    app->ppc_switched = false;
    return !app->done;
}

static uint32_t th_new(struct mac68k_threads *T, const uint32_t *r)
{
    uint32_t style = r[3], entry = th_proc(r[4]), param = r[5], size = r[6], opts = r[7], result = r[8], out = r[9];
    if (out && ok_range(out, 4))
        wr32(out, kNoThreadID);
    if (style != kCooperativeThread || !entry || !ok_range(entry, 2))
        return (uint32_t)paramErr;
    int i = 1;
    while (i < THREAD_MAX && T->t[i].id)
        i++;
    if (i == THREAD_MAX)
        return (uint32_t)threadTooManyReqsErr;
    if (!size)
        size = T->pool && (opts & kUsePremadeThread) && T->pool_stack ? T->pool_stack : THREAD_STACK_DEFAULT;
    bool premade = false;
    if (opts & kUsePremadeThread) {
        bool fits = (opts & kExactMatchThread) ? size == T->pool_stack : size <= T->pool_stack;
        if (T->pool > 0 && fits) {
            T->pool--;
            premade = true;
        } else if (!(opts & kCreateIfNeeded)) {
            return (uint32_t)threadTooManyReqsErr;
        }
    }
    if (size < THREAD_STACK_MIN)
        size = THREAD_STACK_MIN;
    Ptr stack = NewPtr((Size)size);
    if (!stack) {
        if (premade)
            T->pool++;
        return (uint32_t)memFullErr;
    }
    struct mac68k_thread *t = &T->t[i];
    memset(t, 0, sizeof *t);
    t->id = T->next_id++;
    t->state = (opts & kNewSuspend) ? kStoppedThreadState : kReadyThreadState;
    t->premade = premade;
    t->stack = stack;
    t->stack_top = stack + size;
    t->entry = entry, t->param = param, t->result = result;
    if (out && ok_range(out, 4))
        wr32(out, t->id);
    return noErr;
}

static uint32_t th_set_state(struct mac68k_app *app, struct mac68k_threads *T, uint32_t id, uint32_t state,
                             uint32_t suggested)
{
    int i = th_find(T, id);
    if (i < 0)
        return (uint32_t)threadNotFoundErr;
    if (state > kRunningThreadState)
        return (uint32_t)paramErr;
    if (i != T->cur) {
        if (state != kRunningThreadState) {
            T->t[i].state = (uint8_t)state;
            return noErr;
        }
        if (app->depth)
            return (uint32_t)threadProtocolErr;
        T->t[i].state = kReadyThreadState;
        return th_yield_to(app, T, i, noErr);
    }
    if (state == kRunningThreadState)
        return noErr;
    if (app->depth)
        return state == kStoppedThreadState ? (uint32_t)threadProtocolErr : noErr;
    int next = th_pick(app, T, suggested, T->cur);
    if (next < 0)                           /* nothing else could run: stopping would never end */
        return state == kStoppedThreadState ? (uint32_t)threadProtocolErr : noErr;
    T->t[T->cur].state = (uint8_t)state;
    return th_yield_to(app, T, next, noErr);
}

static void th_put(uint32_t at, uint32_t v, int size)
{
    if (!at || !ok_range(at, (uint32_t)size))
        return;
    if (size == 2)
        wr16(at, (uint16_t)v);
    else
        wr32(at, v);
}

/* A call: its parameters in r[3] on (a PowerPC application's registers,
 * or a 68k one's, read from its stack by lib68.inc). */
static uint32_t thread_call(struct mac68k_app *app, int k, const uint32_t *r)
{
    struct mac68k_threads *T = th_of(app);
    if (!T)
        return (uint32_t)memFullErr;
    switch (k) {
    case T_NewThread:
        return th_new(T, r);
    case T_SetThreadScheduler:                  /* (ThreadSchedulerUPP) */
        T->scheduler = r[3];
        if (r[3] && !T->info)
            T->info = NewPtrClear(16);
        return noErr;
    case T_SetThreadSwitcher: {                 /* (ThreadID, ThreadSwitchUPP, void *param, Boolean inOrOut) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        if (r[6] & 0xff)
            T->t[i].sw_in = r[4], T->t[i].sw_in_param = r[5];
        else
            T->t[i].sw_out = r[4], T->t[i].sw_out_param = r[5];
        return noErr;
    }
    case T_SetThreadTerminator: {               /* (ThreadID, ThreadTerminationUPP, void *param) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        T->t[i].term = r[4], T->t[i].term_param = r[5];
        return noErr;
    }
    case T_CreateThreadPool: {                  /* (ThreadStyle, short count, Size stackSize) */
        int16_t n = (int16_t)r[4];
        if (r[3] != kCooperativeThread || n < 0)
            return (uint32_t)paramErr;
        int used = 1;
        for (int i = 1; i < THREAD_MAX; i++)
            used += T->t[i].id != 0;
        if (used + T->pool + n > THREAD_MAX)
            return (uint32_t)threadTooManyReqsErr;
        T->pool += n;
        uint32_t size = r[5] ? r[5] : THREAD_STACK_DEFAULT;
        if (size > T->pool_stack)
            T->pool_stack = size;
        return noErr;
    }
    case T_GetFreeThreadCount:                  /* (ThreadStyle, short *) */
        th_put(r[4], r[3] == kCooperativeThread ? (uint32_t)T->pool : 0, 2);
        return noErr;
    case T_GetSpecificFreeThreadCount:          /* (ThreadStyle, Size, short *) */
        th_put(r[5], r[3] == kCooperativeThread && r[4] <= T->pool_stack ? (uint32_t)T->pool : 0, 2);
        return noErr;
    case T_GetDefaultThreadStackSize:           /* (ThreadStyle, Size *) */
        th_put(r[4], THREAD_STACK_DEFAULT, 4);
        return r[3] == kCooperativeThread ? noErr : (uint32_t)paramErr;
    case T_ThreadCurrentStackSpace: {           /* (ThreadID, UInt32 *) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        struct mac68k_thread *t = &T->t[i];
        uint32_t cur_sp = app->ppc ? app->pcpu.gpr[1] : app->cpu.a[7];
        uint32_t sp = i == T->cur ? cur_sp : app->ppc ? t->gpr[1] : t->a[7];
        uint32_t base = i == T->cur && app->ppc ? app->ppc_stack : t->stack;
        th_put(r[4], !t->started && i != T->cur ? t->stack_top - t->stack : sp > base ? sp - base : 0, 4);
        return noErr;
    }
    case T_DisposeThread: {                     /* (ThreadID, void *result, Boolean recycle) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        if (i == 0)
            return (uint32_t)threadProtocolErr; /* the application's own thread ends with it */
        if (i != T->cur) {
            th_finish(app, T, i, r[4], (r[5] & 0xff) != 0);
            return noErr;
        }
        if (app->depth)
            return (uint32_t)threadProtocolErr;
        th_end_current(app, T, r[4], (r[5] & 0xff) != 0);
        return noErr;
    }
    case T_YieldToThread: {                     /* (ThreadID) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        if (i == T->cur || app->depth)
            return noErr;
        if (T->t[i].state == kStoppedThreadState)
            return (uint32_t)threadProtocolErr;
        return th_yield_to(app, T, i, noErr);
    }
    case T_YieldToAnyThread: {
        if (app->depth)
            return noErr;
        int i = th_pick(app, T, kNoThreadID, T->cur);
        return i < 0 ? noErr : th_yield_to(app, T, i, noErr);
    }
    case T_GetThreadCurrentTaskRef:             /* (ThreadTaskRef *) */
        th_put(r[3], THREAD_TASKREF, 4);
        return noErr;
    case T_GetThreadStateGivenTaskRef: {        /* (ThreadTaskRef, ThreadID, ThreadState *) */
        int i = r[3] == THREAD_TASKREF ? th_find(T, r[4]) : -1;
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        th_put(r[5], T->t[i].state, 2);
        return noErr;
    }
    case T_SetThreadReadyGivenTaskRef: {        /* (ThreadTaskRef, ThreadID): stopped to ready */
        int i = r[3] == THREAD_TASKREF ? th_find(T, r[4]) : -1;
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        if (T->t[i].state != kStoppedThreadState)
            return (uint32_t)threadProtocolErr;
        T->t[i].state = kReadyThreadState;
        return noErr;
    }
    case T_GetCurrentThread:                    /* (ThreadID *) */
        th_put(r[3], T->t[T->cur].id, 4);
        return noErr;
    case T_GetThreadState: {                    /* (ThreadID, ThreadState *) */
        int i = th_find(T, r[3]);
        if (i < 0)
            return (uint32_t)threadNotFoundErr;
        th_put(r[4], T->t[i].state, 2);
        return noErr;
    }
    case T_SetThreadStateEndCritical:           /* (ThreadID, ThreadState, ThreadID suggested) */
        if (T->critical > 0)
            T->critical--;
        return th_set_state(app, T, r[3], r[4] & 0xffff, r[5]);
    case T_SetThreadState:
        return th_set_state(app, T, r[3], r[4] & 0xffff, r[5]);
    case T_ThreadBeginCritical:                 /* only preemptive threads would notice */
        T->critical++;
        return noErr;
    case T_ThreadEndCritical:
        if (T->critical > 0)
            T->critical--;
        return noErr;
    case T_SetDebuggerNotificationProcs:        /* no debugger to notify */
        return noErr;
    }
    return (uint32_t)paramErr;
}

static uint32_t thread_native(struct mac68k_app *app, int k) { return thread_call(app, k, app->pcpu.gpr); }
