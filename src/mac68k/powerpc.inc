/*
 * PowerPC applications (milestone 9c; docs/PPC.md). Included by
 * dispatch.c, whose trap machinery it uses. Original code, written from
 * Apple's published descriptions: "Mac OS Runtime Architectures" (the
 * Code Fragment Manager, PEF, transition vectors, the PowerPC calling
 * conventions) and Inside Macintosh: PowerPC System Software (the Mixed
 * Mode Manager, routine descriptors, procInfo). No Apple code.
 *
 * How it fits together, as on a Power Macintosh:
 *
 *  - The application's code fragment (a PEF container, usually its data
 *    fork, found through its 'cfrg' 0 resource) is loaded by pef.c.
 *  - Its imports from InterfaceLib are bound to transition vectors that
 *    point at one `sc` instruction, MAC68K_PPC_IMPORT; the vector's TOC
 *    word is the call's number. A call through one stops the PowerPC
 *    interpreter there with the number in r2.
 *  - Most InterfaceLib calls are Toolbox traps. Ninefold runs the 68k
 *    glue its SDK uses for the same call (tools/traps68k.py: the C
 *    arguments as 4-byte stack slots, passed on the Pascal way or in
 *    registers, the trap, the result in D0) on the application's 68k
 *    processor, so a PowerPC program reaches exactly the routines a 68k
 *    one does. The PowerPC arguments (r3-r10, then the caller's
 *    parameter area) become the stack slots; D0 becomes r3.
 *  - Callbacks are routine descriptors (NewRoutineDescriptor): 32 bytes
 *    that start with the trap word $AAFE, _MixedModeMagic. When the
 *    Toolbox calls one as 68k code, the trap reads its procInfo, takes the
 *    parameters off the 68k stack, runs the PowerPC routine, and puts the
 *    result back where the 68k caller expects it.
 */

#define PPC_STACK_DEFAULT (256u * 1024)
#define PPC_STACK_MIN (64u * 1024)
#define PPC_STACK_MAX (4u << 20)

/* Calls that are not Toolbox traps: written here. Their numbers follow
 * the glue's: first these, then the Code Fragment Manager's (9f), then
 * MathLib's (src/ppc/mathlib.c). */
enum {
    N_NewRoutineDescriptor, N_DisposeRoutineDescriptor, N_CallUniversalProc,
    N_BlockMoveData,
    N_FSOpen, N_OpenRF, N_FSClose, N_FSRead, N_FSWrite, N_GetFPos, N_SetFPos, N_GetEOF, N_SetEOF,
    N_Create, N_FSDelete, N_GetVRefNum, N_FlushVol, N_GetVol, N_SetVol,
    N_GetSharedLibrary, N_GetDiskFragment, N_GetMemFragment, N_FindSymbol, N_CountSymbols, N_GetIndSymbol,
    N_CloseConnection,
    N_MATH,                                 /* then MathLib's, mathlib_fns[] order */
};
static const char *const native_names[N_MATH] = {
    "NewRoutineDescriptor", "DisposeRoutineDescriptor", "CallUniversalProc",
    "BlockMoveData",
    "FSOpen", "OpenRF", "FSClose", "FSRead", "FSWrite", "GetFPos", "SetFPos", "GetEOF", "SetEOF",
    "Create", "FSDelete", "GetVRefNum", "FlushVol", "GetVol", "SetVol",
    "GetSharedLibrary", "GetDiskFragment", "GetMemFragment", "FindSymbol", "CountSymbols", "GetIndSymbol",
    "CloseConnection",
};
/* ThreadsLib (threads.inc): its calls' names */
#define THREAD_FUNCS(X)                                                                               \
    X(NewThread) X(SetThreadScheduler) X(SetThreadSwitcher) X(SetThreadTerminator) X(CreateThreadPool) \
    X(GetFreeThreadCount) X(GetSpecificFreeThreadCount) X(GetDefaultThreadStackSize)                  \
    X(ThreadCurrentStackSpace) X(DisposeThread) X(YieldToThread) X(YieldToAnyThread)                  \
    X(GetThreadCurrentTaskRef) X(GetThreadStateGivenTaskRef) X(SetThreadReadyGivenTaskRef)            \
    X(GetCurrentThread) X(GetThreadState) X(SetThreadState) X(SetThreadStateEndCritical)              \
    X(ThreadBeginCritical) X(ThreadEndCritical) X(SetDebuggerNotificationProcs)
#define THREAD_ENUM(n) T_##n,
#define THREAD_NAME(n) #n,
enum { THREAD_FUNCS(THREAD_ENUM) THREAD_COUNT };
static const char *const thread_names[THREAD_COUNT] = { THREAD_FUNCS(THREAD_NAME) };

/* Open Transport (opentransport.inc): its calls' names, in every one of its libraries. */
#define OT_FUNCS(X)                                                                                     \
    X(InitOpenTransport) X(InitOpenTransportInContext) X(CloseOpenTransport) X(CloseOpenTransportInContext) \
    X(OTCreateConfiguration) X(OTCloneConfiguration) X(OTDestroyConfiguration)                        \
    X(OTOpenEndpoint) X(OTOpenEndpointInContext) X(OTAsyncOpenEndpoint) X(OTAsyncOpenEndpointInContext) \
    X(OTOpenInternetServices) X(OTOpenInternetServicesInContext) X(OTAsyncOpenInternetServices)         \
    X(OTAsyncOpenInternetServicesInContext) X(OTCloseProvider)                                          \
    X(OTSetSynchronous) X(OTSetAsynchronous) X(OTIsSynchronous) X(OTSetBlocking) X(OTSetNonBlocking)    \
    X(OTIsBlocking) X(OTInstallNotifier) X(OTRemoveNotifier) X(OTUseSyncIdleEvents) X(OTAckSends)       \
    X(OTDontAckSends) X(OTIsAckingSends) X(OTEnterNotifier) X(OTLeaveNotifier) X(OTCancelSynchronousCalls) \
    X(OTBind) X(OTUnbind) X(OTConnect) X(OTRcvConnect) X(OTListen) X(OTAccept) X(OTSnd) X(OTRcv)        \
    X(OTSndUData) X(OTRcvUData) X(OTRcvUDErr) X(OTSndOrderlyDisconnect) X(OTRcvOrderlyDisconnect)       \
    X(OTSndDisconnect) X(OTRcvDisconnect) X(OTLook) X(OTGetEndpointState) X(OTCountDataBytes)           \
    X(OTGetEndpointInfo) X(OTGetProtAddress) X(OTAlloc) X(OTAllocInContext) X(OTFree)                   \
    X(OTInetStringToAddress) X(OTInetAddressToName) X(OTInetHostToString) X(OTInetStringToHost)         \
    X(OTInitInetAddress) X(OTInitDNSAddress) X(OTInetGetInterfaceInfo)                                 \
    X(OTAllocMem) X(OTAllocMemInContext) X(OTFreeMem) X(OTMemcpy) X(OTMemmove) X(OTMemset) X(OTMemzero) \
    X(OTMemcmp) X(OTStrCopy) X(OTStrCat) X(OTStrLength) X(OTStrEqual) X(OTGetTimeStamp)                \
    X(OTElapsedMilliseconds) X(OTElapsedMicroseconds) X(OTSubtractTimeStamps)                         \
    X(OTTimeStampInMilliseconds) X(OTTimeStampInMicroseconds) X(OTAtomicAdd32) X(OTAtomicAdd16)        \
    X(OTAtomicAdd8) X(OTLIFOEnqueue) X(OTLIFODequeue) X(OTLIFOStealList) X(OTReverseList) X(OTIdle)     \
    X(OTDelay) X(InitOpenTransportPriv) X(CloseOpenTransportPriv) X(OTAsyncOpenEndpointPriv)         \
    X(OTAsyncOpenInternetServicesPriv) X(OTCloseProviderPriv)

#define OT_ENUM(n) OT_##n,
#define OT_NAME(n) #n,
enum { OT_FUNCS(OT_ENUM) OT_COUNT };
static const char *const ot_names[OT_COUNT] = { OT_FUNCS(OT_NAME) };

/* the low-memory accessors' table (tools/lowmem.py; lowmem.inc) */
enum { LMK_VALUE, LMK_POINT, LMK_STRUCT, LMK_STR, LMK_BYTES, LMK_INDEX };
#include "mac68k/lowmem_gen.inc"

#define N_STDC (N_MATH + (uint32_t)mathlib_count)     /* then StdCLib's, stdc_names[] order */
#define N_LM (N_STDC + (uint32_t)stdc_count)          /* then the low-memory accessors, lm_fns[] order */
#define N_THREAD (N_LM + (uint32_t)LM_COUNT)          /* then ThreadsLib's, thread_names[] order */
#define N_OT (N_THREAD + (uint32_t)THREAD_COUNT)      /* then Open Transport's, ot_names[] order */
#define N_NATIVE (N_OT + (uint32_t)OT_COUNT)
#define N_GLUE (sizeof ppc_glue_index / sizeof ppc_glue_index[0])

static const char *native_name(uint32_t k)
{
    return k < N_MATH ? native_names[k] : k < N_STDC ? mathlib_fns[k - N_MATH].name
         : k < N_LM ? stdc_names[k - N_STDC] : k < N_THREAD ? lm_fns[k - N_LM].name
         : k < N_OT ? thread_names[k - N_THREAD] : ot_names[k - N_OT];
}

/* Ninefold's own libraries (9f), and what each exports: the Toolbox
 * (InterfaceLib, and the libraries later systems moved parts of it to),
 * the Code Fragment Manager's calls, MathLib. */
enum { G_TOOLBOX = 1, G_CFM = 2, G_MATH = 4, G_STDC = 8, G_LOWMEM = 16, G_THREADS = 32, G_OT = 64 };
static const struct { const char *name; uint8_t groups; } builtin_libs[] = {
    { "InterfaceLib", G_TOOLBOX | G_CFM | G_LOWMEM },
    { "CFragManager", G_CFM },
    { "MathLib", G_MATH },
    { "StdCLib", G_STDC },
    { "ThreadsLib", G_THREADS },
    { "OpenTransportLib", G_OT },           /* Open Transport 1.1's */
    { "OpenTptInternetLib", G_OT },
    { "OTClientLib", G_OT },                /* and 1.3's */
    { "OTClientUtilLib", G_OT },
    { "OTUtilityLib", G_OT },
    { "OTInetClientLib", G_OT },
    { "AppearanceLib", G_TOOLBOX },
    { "ControlsLib", G_TOOLBOX },
    { "DialogsLib", G_TOOLBOX },
    { "MenusLib", G_TOOLBOX },
    { "WindowsLib", G_TOOLBOX },
    { "FontManager", G_TOOLBOX },
    { "QuickDrawText", G_TOOLBOX },
};
#define N_BUILTIN ((int)(sizeof builtin_libs / sizeof builtin_libs[0]))

static int native_group(uint32_t k)
{
    return k >= N_OT ? G_OT : k >= N_THREAD ? G_THREADS : k >= N_LM ? G_LOWMEM : k >= N_STDC ? G_STDC : k >= N_MATH ? G_MATH : k >= N_GetSharedLibrary ? G_CFM : G_TOOLBOX;
}

/* the glue, and a transition vector per call, in the system heap */
static uint32_t glue_base, tvec_base;

static bool ppc_glue_ready(void)
{
    if (tvec_base)
        return true;
    THz z = GetZone();
    SetZone(SystemZone());
    Ptr g = NewPtr((Size)sizeof ppc_glue_words);
    Ptr t = NewPtr((Size)(8 * (N_GLUE + N_NATIVE)));
    SetZone(z);
    if (!g || !t) {
        if (g)
            DisposePtr(g);
        if (t)
            DisposePtr(t);
        return false;
    }
    for (uint32_t i = 0; i < sizeof ppc_glue_words / 2; i++)
        wr16(g + 2 * i, ppc_glue_words[i]);
    for (uint32_t i = 0; i < N_GLUE + N_NATIVE; i++) {
        wr32(t + 8 * i, MAC68K_PPC_IMPORT);
        wr32(t + 8 * i + 4, i);
    }
    glue_base = g;
    tvec_base = t;
    return true;
}

static int glue_find(const char *name)
{
    int lo = 0, hi = (int)N_GLUE - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = strcmp(name, ppc_glue_index[mid].name);
        if (!c)
            return mid;
        if (c < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }
    return -1;
}

/* A symbol of one of Ninefold's own libraries: its transition vector. */
static bool builtin_symbol(int b, const char *sym, uint32_t *addr)
{
    uint8_t g = builtin_libs[b].groups;
    int i = (g & G_TOOLBOX) ? glue_find(sym) : -1;
    for (uint32_t k = 0; i < 0 && k < N_NATIVE; k++)
        if ((native_group(k) & g) && !strcmp(sym, native_name(k)))
            i = (int)(N_GLUE + k);
    if (i < 0)
        return false;
    *addr = tvec_base + 8 * (uint32_t)i;
    return true;
}

static bool ppc_resolve(void *ctx, const char *lib, const char *sym, int cls, uint32_t *addr);
static bool cfrg_member(int16_t resfile, int usage, const char *name, uint32_t *offset, uint32_t *length,
                        uint32_t *stack, uint32_t *current, uint32_t *old_def);
static uint32_t cfm_native(struct mac68k_app *app, int n);
static uint32_t math_native(struct mac68k_app *app, int k);
static uint32_t stdc_native(struct mac68k_app *app, int k);
static uint32_t lm_native(struct mac68k_app *app, int k);
static uint32_t thread_native(struct mac68k_app *app, int k);
static uint32_t ot_native(struct mac68k_app *app, int k);
static void ot_deliver(struct mac68k_app *app, bool now);
static bool ppc_thread_returned(struct mac68k_app *app);
static bool stdc_data(struct mac68k_app *app, int b, const char *sym, uint32_t *addr);

/* ---- the 'cfrg' resource ---- */
bool mac68k_is_ppc_app(int16_t resfile, uint32_t *offset, uint32_t *length, uint32_t *stack)
{
    return cfrg_member(resfile, 1, NULL, offset, length, stack, NULL, NULL);
}

static uint32_t ppc_stack_size(uint32_t stack)
{
    if (!stack)
        return PPC_STACK_DEFAULT;
    return stack < PPC_STACK_MIN ? PPC_STACK_MIN : stack > PPC_STACK_MAX ? PPC_STACK_MAX : stack;
}

/* the memory a fragment's sections take, 0 if it can't be read */
static uint32_t pef_mem(const uint8_t *code, uint32_t len)
{
    if (!pef_is_container(code, len))
        return 0;
    uint32_t n = be16(code + 32), total = 0;
    if (n > PEF_MAX_SECTIONS || 40 + 28 * n > len)
        return 0;
    for (uint32_t s = 0; s < n; s++) {
        const uint8_t *h = code + 40 + 28 * s;
        uint32_t sz = h[24] == 4 ? be32(h + 16) : be32(h + 8);
        if (sz > (64u << 20))
            return 0;
        total += sz + 4096;                         /* its block, alignment and header */
    }
    return total;
}

uint32_t mac68k_ppc_size(const uint8_t *code, uint32_t len, uint32_t stack)
{
    uint32_t m = pef_mem(code, len);
    return m ? m + ppc_stack_size(stack) + MAC68K_STACK + 4096 : 0;
}

/* ---- the PowerPC's memory: guest memory, nothing else ---- */
static uint8_t pbus_r8(void *ctx, uint32_t a)
{
    if (a >= guest_size)
        ppc_bus_error(ctx, a, false);
    return guest_mem[a];
}
static uint16_t pbus_r16(void *ctx, uint32_t a)
{
    if (a >= guest_size - 1)
        ppc_bus_error(ctx, a, false);
    return rd16(a);
}
static uint32_t pbus_r32(void *ctx, uint32_t a)
{
    if (a >= guest_size - 3)
        ppc_bus_error(ctx, a, false);
    return rd32(a);
}
static void pbus_w8(void *ctx, uint32_t a, uint8_t v)
{
    if (a >= guest_size)
        ppc_bus_error(ctx, a, true);
    guest_mem[a] = v;
}
static void pbus_w16(void *ctx, uint32_t a, uint16_t v)
{
    if (a >= guest_size - 1)
        ppc_bus_error(ctx, a, true);
    wr16(a, v);
}
static void pbus_w32(void *ctx, uint32_t a, uint32_t v)
{
    if (a >= guest_size - 3)
        ppc_bus_error(ctx, a, true);
    wr32(a, v);
}

/* ---- calls between the two processors ---- */

/* Run the 68k routine at `proc` the C way: n 4-byte arguments, the first
 * nearest the return address; its result is D0. */
static uint32_t call68k_c(struct mac68k_app *app, uint32_t proc, const uint32_t *args, int n)
{
    struct m68k_cpu *c = &app->cpu;
    if (app->done || app->depth > 8)
        return 0;
    struct m68k_cpu saved = *c;
    for (int i = n - 1; i >= 0; i--)
        push32(c, args[i]);
    push32(c, MAC68K_RETURN);
    c->pc = proc;
    app->depth++;
    uint64_t steps = 0;
    while (c->pc != MAC68K_RETURN && !app->done && !c->halted) {
        m68k_step(c);
        if ((++steps & 4095) == 0)
            wr32(LM_Ticks, TickCount());
    }
    app->depth--;
    uint32_t r = c->d[0];
    uint64_t ran = c->instructions;
    bool halted = c->halted;
    *c = saved;
    c->instructions = ran;
    c->halted = halted;
    return r;
}

#ifdef HOST_TEST
/* For tests/host/test_mac68k.c: run one InterfaceLib call's 68k glue on
 * `app`'s 68k processor, the C way; 0xDEADBEEF if there is no such call. */
uint32_t mac68k_test_glue(struct mac68k_app *app, const char *name, const uint32_t *args, int n);
uint32_t mac68k_test_glue(struct mac68k_app *app, const char *name, const uint32_t *args, int n)
{
    int k = ppc_glue_ready() ? glue_find(name) : -1;
    if (k < 0)
        return 0xDEADBEEFu;
    mac68k_current = app;
    return call68k_c(app, glue_base + 2u * ppc_glue_index[k].at, args, n);
}
#endif

static bool ppc_exception(struct mac68k_app *app);

/* Run the PowerPC routine whose transition vector is at `tv` with n
 * arguments (the first 8 in r3-r10, the rest in the parameter area), and
 * return r3. The registers are as they were before, as for a callback. */
static uint32_t ppc_call(struct mac68k_app *app, uint32_t tv, const uint32_t *args, int n)
{
    struct ppc_cpu *p = &app->pcpu;
    if (app->done || app->depth > 8)
        return 0;
    if (!ok_range(tv, 8)) {
        end_app(app, "it gave the Toolbox a routine at $%08X, outside its memory", tv);
        return 0;
    }
    struct ppc_cpu saved = *p;
    uint32_t sp = ((p->gpr[1] - 256 - 4u * (uint32_t)(n > 8 ? n - 8 : 0)) & ~15u);
    if (sp < app->ppc_stack + 1024 || sp > app->ppc_stack_top) {
        end_app(app, "its PowerPC stack ran out");
        return 0;
    }
    wr32(sp, p->gpr[1]);                            /* the back chain */
    for (int i = 0; i < n; i++) {
        if (i < 8)
            p->gpr[3 + i] = args[i];
        else
            wr32(sp + 24 + 4 * (uint32_t)i, args[i]);
    }
    p->gpr[1] = sp;
    p->gpr[2] = rd32(tv + 4);
    p->lr = MAC68K_PPC_RETURN;
    p->pc = rd32(tv);
    app->depth++;
    uint64_t steps = 0;
    for (;;) {
        ppc_run(p, 4096);
        if (p->ex.vector == PPC_EXC_SYSCALL && p->ex.srr0 == MAC68K_PPC_RETURN + 4)
            break;
        if (p->ex.vector && !ppc_exception(app))
            break;
        if (app->done)
            break;
        if ((++steps & 15) == 0)
            wr32(LM_Ticks, TickCount());
    }
    app->depth--;
    uint32_t r = p->gpr[3];
    uint64_t ran = p->instructions;
    *p = saved;
    p->instructions = ran;
    return r;
}

/* A 1-, 2- or 4-byte value as a PowerPC register holds it. */
static uint32_t widen(uint32_t v, int code)
{
    return code == 1 ? (v & 0xff) : code == 2 ? (uint32_t)(int32_t)(int16_t)v : v;
}

/* Register-based procInfos (Inside Macintosh: PowerPC System Software,
 * "Mixed Mode Manager"): the convention in bits 0-3 (kRegisterBased, 2),
 * the result's size in bits 4-5 and its place in bits 6-10, then each
 * parameter in 5 bits from bit 11: its size in 2, its register in 3. A
 * register is a RegisterSelectorType: D0-D3 0-3, A0-A3 4-7, D4-D7 8-11,
 * A4-A6 12-14; 16-20 name the C, V, Z, N and X bits of the CCR, which a
 * Boolean result sets. */
static uint32_t *reg68_at(struct m68k_cpu *c, int which)
{
    if (which < 4) return &c->d[which];
    if (which < 8) return &c->a[which - 4];
    if (which < 12) return &c->d[which - 4];
    if (which < 15) return &c->a[which - 8];
    return 0;
}

static uint32_t reg68_get(struct m68k_cpu *c, int which)
{
    uint32_t *r = reg68_at(c, which);
    return r ? *r : 0;
}

/* a result of `size` (1, 2 or 4 bytes) into its register, or a CCR bit */
static void reg68_put(struct m68k_cpu *c, int which, uint32_t v, int size)
{
    uint32_t *r = reg68_at(c, which);
    if (r) {
        uint32_t keep = size == 1 ? 0xffffff00u : size == 2 ? 0xffff0000u : 0;
        *r = (*r & keep) | (v & ~keep);
        return;
    }
    static const uint16_t bit[5] = { M68K_SR_C, M68K_SR_V, M68K_SR_Z, M68K_SR_N, M68K_SR_X };
    if (which >= 16 && which <= 20) {
        uint16_t sr = m68k_get_sr(c);
        m68k_set_sr(c, (uint16_t)((sr & ~bit[which - 16]) | (v ? bit[which - 16] : 0)));
    }
}

/* _MixedModeMagic ($AAFE): 68k code called a routine descriptor. c->pc
 * is past the trap word; the return address is on top of the stack. */
static void mixed_mode(struct mac68k_app *app)
{
    struct m68k_cpu *c = &app->cpu;
    uint32_t rd = c->insn_pc;
    if (!ok_range(rd, 32) || rd8(rd + 2) != 7 || rd16(rd + 10) != 0) {
        end_app(app, "it called a routine descriptor Ninefold can't read (at $%08X)", rd);
        return;
    }
    uint32_t info = rd32(rd + 12), proc = rd32(rd + 20);
    uint8_t isa = rd8(rd + 17) & 0x0f;
    if (rd16(rd + 18) & 1)                          /* kProcDescriptorIsRelative */
        proc += rd;
    if (isa == 0) {                                 /* kM68kISA: 68k code after all */
        c->pc = proc;
        return;
    }
    if (isa != 1) {
        end_app(app, "it called a routine descriptor for an instruction set Ninefold doesn't know");
        return;
    }
    int conv = (int)(info & 0x0f), res = (int)(info >> 4 & 3);
    uint32_t args[13], sp = c->a[7];
    int n = 0;
    while (n < 13 && (info >> (6 + 2 * n) & 3))
        n++;
    if (conv == 0) {                                /* kPascalStackBased: the last parameter on top */
        uint32_t bytes = 0;
        for (int i = n - 1; i >= 0; i--) {
            int code = (int)(info >> (6 + 2 * i) & 3);
            uint32_t at = sp + 4 + bytes;
            if (code == 3) {
                args[i] = rd32(at);
                bytes += 4;
            } else {
                args[i] = widen(code == 1 ? rd8(at) : rd16(at), code);
                bytes += 2;
            }
        }
        uint32_t ret = rd32(sp);
        uint32_t r = ppc_call(app, proc, args, n);
        if (app->done)
            return;
        uint32_t at = sp + 4 + bytes;
        if (res == 1)
            wr8(at, (uint8_t)r);
        else if (res == 2)
            wr16(at, (uint16_t)r);
        else if (res == 3)
            wr32(at, r);
        c->a[7] = at;
        c->pc = ret;
    } else if (conv == 1) {                         /* kCStackBased: 4-byte slots, the first on top */
        for (int i = 0; i < n; i++)
            args[i] = widen(rd32(sp + 4 + 4 * (uint32_t)i), (int)(info >> (6 + 2 * i) & 3));
        uint32_t r = ppc_call(app, proc, args, n);
        if (app->done)
            return;
        c->d[0] = r;
        c->pc = pop32(c);
    } else if (conv == 2) {                         /* kRegisterBased: up to four, in registers */
        int k = 0;
        while (k < 4 && (info >> (11 + 5 * k) & 3)) {
            uint32_t f = info >> (11 + 5 * k) & 0x1f;
            args[k] = widen(reg68_get(c, (int)(f >> 2)), (int)(f & 3));
            k++;
        }
        struct m68k_cpu saved = *c;
        uint32_t r = ppc_call(app, proc, args, k);
        if (app->done)
            return;
        uint64_t ran = c->instructions;
        *c = saved;                                 /* the 68k registers are kept, but for the result */
        c->instructions = ran;
        if (res)
            reg68_put(c, (int)(info >> 6 & 0x1f), r, res);
        c->pc = pop32(c);
    } else {
        end_app(app, "the Toolbox called one of its routines in a way Ninefold can't pass on to PowerPC "
                     "code yet (calling convention %d)", conv);
    }
}

/* ---- InterfaceLib ---- */
static uint32_t ppc_file_call(struct mac68k_app *app, int n);

/* The calls written here. Arguments: r3 onwards. */
static uint32_t ppc_native(struct mac68k_app *app, int n)
{
    struct ppc_cpu *p = &app->pcpu;
    switch (n) {
    case N_NewRoutineDescriptor: {
        /* (ProcPtr theProc, ProcInfoType procInfo, ISAType ISA): a
         * RoutineDescriptor (Inside Macintosh: PowerPC System Software
         * 2-28) with one RoutineRecord.
         *
         * Unlike Mac OS, which made a new one each time, Ninefold gives
         * back the descriptor it already made for the same routine,
         * procInfo and ISA: programs compare UPPs (Courier checks the
         * handler AEGetEventHandler returns against
         * NewAEEventHandlerUPP(open_app)), and a UPP made in a loop and
         * never disposed of then costs nothing. */
        for (int i = 0; i < app->ppc_nrd; i++) {
            Ptr r = app->ppc_rd[i];
            if (rd32(r + 20) == p->gpr[3] && rd32(r + 12) == p->gpr[4] && rd8(r + 17) == (uint8_t)p->gpr[5])
                return r;
        }
        Ptr rd = NewPtrClear(32);
        if (!rd)
            return 0;
        if (app->ppc_nrd < (int)(sizeof app->ppc_rd / sizeof app->ppc_rd[0]))
            app->ppc_rd[app->ppc_nrd++] = rd;
        wr16(rd, 0xAAFE);                           /* goMixedModeTrap */
        wr8(rd + 2, 7);                             /* kRoutineDescriptorVersion */
        wr32(rd + 12, p->gpr[4]);                   /* procInfo */
        wr8(rd + 17, (uint8_t)p->gpr[5]);           /* ISA */
        wr32(rd + 20, p->gpr[3]);                   /* procDescriptor */
        return rd;
    }
    case N_DisposeRoutineDescriptor:
        /* a shared descriptor stays (another NewRoutineDescriptor may
         * have handed it out too); only one Ninefold didn't keep goes */
        for (int i = 0; i < app->ppc_nrd; i++)
            if (app->ppc_rd[i] == p->gpr[3])
                return 0;
        if (p->gpr[3])
            DisposePtr(p->gpr[3]);
        return 0;
    case N_CallUniversalProc: {
        /* (UniversalProcPtr, ProcInfoType, ...): a PowerPC routine is
         * called directly; 68k code through a Pascal-convention call */
        uint32_t upp = p->gpr[3], info = p->gpr[4], args[13];
        int k = 0;
        while (k < 13 && (info >> (6 + 2 * k) & 3))
            k++;
        for (int i = 0; i < k; i++)
            args[i] = i < 6 ? p->gpr[5 + i] : rd32(p->gpr[1] + 24 + 4 * (uint32_t)(i + 2));
        uint32_t proc = upp;
        bool ppc_code = true;
        if (ok_range(upp, 32) && rd16(upp) == 0xAAFE) {
            proc = rd32(upp + 20) + (rd16(upp + 18) & 1 ? upp : 0);
            ppc_code = (rd8(upp + 17) & 0x0f) == 1;
        } else {
            ppc_code = false;                       /* a plain 68k routine address */
        }
        if (ppc_code)
            return ppc_call(app, proc, args, k);
        if ((info & 0x0f) == 2) {                   /* kRegisterBased: the parameters in registers */
            struct regs68 r;
            struct m68k_cpu *c = &app->cpu;
            memcpy(r.r, c->d, 32);
            memcpy(r.r + 8, c->a, 32);
            for (int i = 0; i < 4 && (info >> (11 + 5 * i) & 3); i++) {
                uint32_t f = info >> (11 + 5 * i) & 0x1f;
                int which = (int)(f >> 2);
                uint32_t v = p->gpr[5 + i];
                int at = which < 4 ? which : which < 8 ? 8 + which - 4 : -1;
                if (at >= 0)
                    r.r[at] = v;
            }
            call68k_with(app, proc, 0, NULL, NULL, 0, &r);
            int res = (int)(info >> 4 & 3), loc = (int)(info >> 6 & 0x1f);
            if (!res)
                return 0;
            if (loc >= 16 && loc <= 20) {
                static const uint16_t bit[5] = { M68K_SR_C, M68K_SR_V, M68K_SR_Z, M68K_SR_N, M68K_SR_X };
                return (r.ccr & bit[loc - 16]) != 0;
            }
            int at = loc < 4 ? loc : loc < 8 ? 8 + loc - 4 : loc < 12 ? loc - 4 : loc < 15 ? 8 + loc - 8 : 0;
            uint32_t v = r.r[at];
            return res == 1 ? (v & 0xff) : res == 2 ? (uint32_t)(int32_t)(int16_t)v : v;
        }
        if ((info & 0x0f) == 1) {                   /* kCStackBased: as C calls it (the MacTCP resolver) */
            uint32_t r = call68k_c(app, proc, args, k);
            int res = (int)(info >> 4 & 3);
            return res == 1 ? (r & 0xff) : res == 2 ? (uint32_t)(int32_t)(int16_t)r : r;
        }
        if ((info & 0x0f) != 0) {
            end_app(app, "it called 68k code with CallUniversalProc in a way Ninefold doesn't pass on yet "
                         "(calling convention %u)", info & 0x0f);
            return 0;
        }
        uint8_t sizes[13];
        for (int i = 0; i < k; i++) {
            int code = (int)(info >> (6 + 2 * i) & 3);
            sizes[i] = code == 3 ? 4 : 2;
            if (code == 1)
                args[i] <<= 8;                      /* a byte goes in the high half of its word */
        }
        int res = (int)(info >> 4 & 3);
        uint32_t r = call68k(app, proc, res == 3 ? 4 : res ? 2 : 0, args, sizes, k);
        return res == 1 ? r >> 8 : res == 2 ? (uint32_t)(int32_t)(int16_t)r : r;
    }
    case N_BlockMoveData: {                             /* (srcPtr, destPtr, byteCount) */
        uint32_t src = p->gpr[3], dst = p->gpr[4], len = p->gpr[5];
        if ((int32_t)len <= 0)
            return 0;
        if (!ok_range(src, len) || !ok_range(dst, len)) {
            end_app(app, "it gave BlockMoveData memory outside its own ($%08X to $%08X, %u bytes)", src, dst, len);
            return 0;
        }
        memmove(G(dst), G(src), len);
        return 0;
    }
    default:
        if (n >= (int)N_OT)
            return ot_native(app, n - (int)N_OT);
        if (n >= (int)N_THREAD)
            return thread_native(app, n - (int)N_THREAD);
        if (n >= (int)N_LM)
            return lm_native(app, n - (int)N_LM);
        if (n >= (int)N_STDC)
            return stdc_native(app, n - (int)N_STDC);
        if (n >= N_MATH)
            return math_native(app, n - N_MATH);
        if (n >= N_GetSharedLibrary)
            return cfm_native(app, n);
        return ppc_file_call(app, n);
    }
}

/* ---- the File Manager's high-level calls ----
 * On a Mac these are glue around the parameter-block traps (Inside
 * Macintosh: Files, "File Manager Reference"). Here they fill in a
 * parameter block below the idle 68k stack and call the same File
 * Manager the traps reach. The offsets are those of ParamBlockRec. */
enum {
    PB_NamePtr = 18, PB_VRefNum = 22, PB_RefNum = 24, PB_Permssn = 27, PB_Misc = 28, PB_Buffer = 32,
    PB_ReqCount = 36, PB_ActCount = 40, PB_PosMode = 44, PB_PosOffset = 46, PB_FCBVRefNum = 52,
};

static uint32_t fs_block(struct mac68k_app *app)
{
    uint32_t pb = (app->cpu.a[7] - 192) & ~3u;
    memset(Gn(pb, 128), 0, 128);
    return pb;
}

static OSErr fs_call(struct mac68k_app *app, uint16_t trap, uint32_t pb, uint16_t sel)
{
    OSErr e = fm_call(&app->fm, trap, pb, sel);
    wr16(pb + 16, (uint16_t)e);                         /* ioResult */
    return e;
}

static void put_out(uint32_t a, uint32_t v, int bytes)
{
    if (a && ok_range(a, (uint32_t)bytes)) {
        if (bytes == 2)
            wr16(a, (uint16_t)v);
        else
            wr32(a, v);
    }
}

static uint32_t ppc_file_call(struct mac68k_app *app, int n)
{
    struct ppc_cpu *p = &app->pcpu;
    uint32_t r3 = p->gpr[3], r4 = p->gpr[4], r5 = p->gpr[5], r6 = p->gpr[6];
    uint32_t pb = fs_block(app);
    OSErr e;
    switch (n) {
    case N_FSOpen:                                      /* (fileName, vRefNum, VAR refNum) */
    case N_OpenRF:
        wr32(pb + PB_NamePtr, r3);
        wr16(pb + PB_VRefNum, (uint16_t)r4);
        e = fs_call(app, n == N_FSOpen ? 0xA000 : 0xA00A, pb, 0);
        put_out(r5, e ? 0 : rd16(pb + PB_RefNum), 2);
        return (uint32_t)(int32_t)e;
    case N_FSClose:                                     /* (refNum) */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        return (uint32_t)(int32_t)fs_call(app, 0xA001, pb, 0);
    case N_FSRead:                                      /* (refNum, VAR count, buffPtr) */
    case N_FSWrite: {
        uint32_t want = r4 && ok_range(r4, 4) ? rd32(r4) : 0;
        wr16(pb + PB_RefNum, (uint16_t)r3);
        wr32(pb + PB_Buffer, r5);
        wr32(pb + PB_ReqCount, want);
        e = fs_call(app, n == N_FSRead ? 0xA002 : 0xA003, pb, 0);
        put_out(r4, rd32(pb + PB_ActCount), 4);
        return (uint32_t)(int32_t)e;
    }
    case N_GetFPos:                                     /* (refNum, VAR filePos) */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        e = fs_call(app, 0xA018, pb, 0);
        put_out(r4, rd32(pb + PB_PosOffset), 4);
        return (uint32_t)(int32_t)e;
    case N_SetFPos:                                     /* (refNum, posMode, posOff) */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        wr16(pb + PB_PosMode, (uint16_t)r4);
        wr32(pb + PB_PosOffset, r5);
        return (uint32_t)(int32_t)fs_call(app, 0xA044, pb, 0);
    case N_GetEOF:                                      /* (refNum, VAR logEOF) */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        e = fs_call(app, 0xA011, pb, 0);
        put_out(r4, rd32(pb + PB_Misc), 4);
        return (uint32_t)(int32_t)e;
    case N_SetEOF:                                      /* (refNum, logEOF) */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        wr32(pb + PB_Misc, r4);
        return (uint32_t)(int32_t)fs_call(app, 0xA012, pb, 0);
    case N_Create:                                      /* (fileName, vRefNum, creator, fileType) */
        wr32(pb + PB_NamePtr, r3);
        wr16(pb + PB_VRefNum, (uint16_t)r4);
        if ((e = fs_call(app, 0xA008, pb, 0)))
            return (uint32_t)(int32_t)e;
        if ((e = fs_call(app, 0xA00C, pb, 0)))          /* GetFInfo, then its type and creator */
            return (uint32_t)(int32_t)e;
        wr32(pb + 32, r6);
        wr32(pb + 36, r5);
        return (uint32_t)(int32_t)fs_call(app, 0xA00D, pb, 0);
    case N_FSDelete:                                    /* (fileName, vRefNum) */
        wr32(pb + PB_NamePtr, r3);
        wr16(pb + PB_VRefNum, (uint16_t)r4);
        return (uint32_t)(int32_t)fs_call(app, 0xA009, pb, 0);
    case N_GetVRefNum:                                  /* (fileRefNum, VAR vRefNum): GetFCBInfo */
        wr16(pb + PB_RefNum, (uint16_t)r3);
        e = fs_call(app, 0xA260, pb, 8);
        put_out(r4, e ? 0 : rd16(pb + PB_FCBVRefNum), 2);
        return (uint32_t)(int32_t)e;
    case N_FlushVol:                                    /* (volName, vRefNum) */
        wr32(pb + PB_NamePtr, r3);
        wr16(pb + PB_VRefNum, (uint16_t)r4);
        return (uint32_t)(int32_t)fs_call(app, 0xA013, pb, 0);
    case N_GetVol:                                      /* (volName, VAR vRefNum) */
        wr32(pb + PB_NamePtr, r3);
        e = fs_call(app, 0xA014, pb, 0);
        put_out(r4, rd16(pb + PB_VRefNum), 2);
        return (uint32_t)(int32_t)e;
    case N_SetVol:                                      /* (volName, vRefNum) */
        wr32(pb + PB_NamePtr, r3);
        wr16(pb + PB_VRefNum, (uint16_t)r4);
        return (uint32_t)(int32_t)fs_call(app, 0xA015, pb, 0);
    }
    return (uint32_t)(int32_t)paramErr;
}

#include "mac68k/cfm.inc"
#include "mac68k/stdclib.inc"
#include "mac68k/lowmem.inc"
#include "mac68k/threads.inc"
#include "mac68k/opentransport.inc"
#include "mac68k/lib68.inc"

/* r2 holds the call's number (the transition vector's TOC word). */
static void ppc_import(struct mac68k_app *app)
{
    struct ppc_cpu *p = &app->pcpu;
    uint32_t n = p->gpr[2];
    app->ppc_calls++;
    mac68k_current = app;
    uint32_t r;
    if (n < N_GLUE) {
        uint32_t args[12];
        for (int i = 0; i < 8; i++)
            args[i] = p->gpr[3 + i];
        for (int i = 8; i < 12; i++)
            args[i] = ok_range(p->gpr[1] + 24 + 4 * (uint32_t)i, 4) ? rd32(p->gpr[1] + 24 + 4 * (uint32_t)i) : 0;
        r = call68k_c(app, glue_base + 2u * ppc_glue_index[n].at, args, 12);
    } else if (n < N_GLUE + N_NATIVE) {
        r = ppc_native(app, (int)(n - N_GLUE));
    } else {
        end_app(app, "it called through a damaged InterfaceLib transition vector");
        return;
    }
    mac68k_current = app;
    if (app->done)
        return;
    if (app->ppc_switched) {                        /* the Thread Manager loaded another thread's registers */
        app->ppc_switched = false;
        return;
    }
    p->gpr[3] = r;
    p->pc = p->lr;
}

/* The PowerPC stopped with an exception: an InterfaceLib call, the end
 * of main, or a crash. false: stop running (it has ended). */
static bool ppc_exception(struct mac68k_app *app)
{
    struct ppc_cpu *p = &app->pcpu;
    uint32_t at = p->ex.srr0;
    switch (p->ex.vector) {
    case PPC_EXC_SYSCALL:
        if (at == MAC68K_PPC_IMPORT + 4) {
            ppc_import(app);
            return !app->done;
        }
        if (at == MAC68K_PPC_THREAD_END + 4)
            return ppc_thread_returned(app);
        if (at == MAC68K_PPC_EXIT + 4) {                    /* main returned */
            int i = glue_find("ExitToShell");
            uint32_t none[1] = { 0 };
            if (i >= 0)
                call68k_c(app, glue_base + 2u * ppc_glue_index[i].at, none, 0);
            if (!app->done)
                end_app(app, "its main routine returned");
            return false;
        }
        end_app(app, "it made a system call (sc at $%08X), which Mac OS programs don't", at - 4);
        return false;
    case PPC_EXC_PROGRAM:
        if (p->ex.srr1 & PPC_PROGRAM_TRAP)
            end_app(app, "it stopped at a trap instruction (at $%08X): a failed check or a call to the debugger", at);
        else if (p->ex.srr1 & PPC_PROGRAM_PRIVILEGED)
            end_app(app, "it ran an instruction only the system may run ($%08X at $%08X)", rd32(at), at);
        else
            end_app(app, "it ran an instruction a PowerPC 750 doesn't have ($%08X at $%08X; AltiVec?)",
                    ok_range(at, 4) ? rd32(at) : 0, at);
        return false;
    case PPC_EXC_DSI:
        end_app(app, "it used memory that isn't there (address $%08X, at $%08X)", p->ex.dar, at);
        return false;
    case PPC_EXC_ISI:
        if (at < 0x100)
            end_app(app, "it called a routine at address $%08X: a missing import or an empty routine pointer", at);
        else
            end_app(app, "it jumped to memory that isn't there ($%08X)", at);
        return false;
    case PPC_EXC_ALIGNMENT:
        end_app(app, "it used lwarx or stwcx. on an address that isn't a word ($%08X, at $%08X)", p->ex.dar, at);
        return false;
    }
    end_app(app, "of an exception at $%08X", at);
    return false;
}

/* ---- loading and running ---- */
int mac68k_load_ppc(struct mac68k_app *app, int16_t resfile, const char *name, const uint8_t *code,
                    uint32_t len, uint32_t stack, const struct mac68k_libfinder *lf, char *why, int cap)
{
    memset(app, 0, sizeof *app);
    fm_proc_init(&app->fm, NULL);
    make_stubs();
    wm_set_defs(&window_defs);
    cm_set_defs(&window_defs);
    mm_set_defs(&menu_defs);
    app->resfile = resfile;
    app->ppc = true;
    if (lf)
        app->libfinder = *lf;
    size_t nl = strlen(name);
    if (nl > 31)
        nl = 31;
    app->name[0] = (uint8_t)nl;
    memcpy(app->name + 1, name, nl);
    if (!ppc_glue_ready()) {
        ksnprintf(why, (size_t)cap, "there is not enough memory");
        return -1;
    }
    /* the 68k side: a stack for the glue and callbacks, and a small A5
     * world (InitGraf keeps the address of qd.thePort at A5) */
    app->world = NewPtrClear((Size)(MAC68K_STACK + 256));
    uint32_t ss = ppc_stack_size(stack);
    app->ppc_stack = NewPtrClear((Size)ss);
    if (!app->world || !app->ppc_stack) {
        ksnprintf(why, (size_t)cap, "there is not enough memory");
        mac68k_unload(app);
        return -1;
    }
    app->stack_top = app->world + MAC68K_STACK;
    app->a5 = app->stack_top + 128;
    app->ppc_stack_top = app->ppc_stack + ss;
    /* the libraries it imports (and theirs), then it */
    if (cfm_load_imports(app, code, len, why, cap) || pef_load(&app->frag, code, len, ppc_resolve, app, why, cap)) {
        mac68k_unload(app);
        return -1;
    }
    if (!app->frag.main) {
        ksnprintf(why, (size_t)cap, "its code has no main routine");
        mac68k_unload(app);
        return -1;
    }

    static const struct m68k_bus bus_template = { 0, bus_r8, bus_r16, bus_r32, bus_w8, bus_w16, bus_w32 };
    struct m68k_bus bus = bus_template;
    bus.ctx = &app->cpu;
    m68k_init(&app->cpu, M68K_68020, &bus);
    app->cpu.has_fpu = true;
    app->cpu.on_exception = on_exception;
    app->cpu.a[7] = app->stack_top;
    m68k_set_sr(&app->cpu, M68K_SR_S);
    app->cpu.a[7] = app->stack_top;
    app->cpu.a[5] = app->a5;
    app->cpu.pc = MAC68K_EXIT;

    static const struct ppc_bus pbus_template = { 0, pbus_r8, pbus_r16, pbus_r32, pbus_w8, pbus_w16, pbus_w32 };
    struct ppc_bus pb = pbus_template;
    pb.ctx = &app->pcpu;
    ppc_init(&app->pcpu, &pb);
    ppc_jit_start(app);
    struct ppc_cpu *p = &app->pcpu;
    p->gpr[1] = (app->ppc_stack_top - 64) & ~15u;   /* a back chain of 0 */
    p->lr = MAC68K_PPC_EXIT;
    p->gpr[2] = rd32(app->frag.main + 4);
    p->pc = rd32(app->frag.main);
    sync_static();
    mac68k_sync(app);
    app->ae_aware = ae_aware(resfile);
    ae_post_core(app, kAEOpenApplication, NULL, 0);
    return 0;
}

/* ---- the translator (src/ppc/jit.c), on the Pi; "ppc.jit = off" in
 * settings.txt leaves PowerPC code to the interpreter ---- */
#if defined(__aarch64__) && !defined(HOST_TEST)
#include "ppc/jit.h"
#include "heap.h"
#include "settings.h"
#define PPC_JIT_CODE (4u << 20)

static void ppc_jit_start(struct mac68k_app *app)
{
    if (!strcmp(settings_get("ppc.jit", "on"), "off"))
        return;
    struct ppc_jit *j = kmalloc(sizeof *j);
    void *code = kmalloc(PPC_JIT_CODE);
    if (!j || !code) {
        kfree(j);
        kfree(code);
        return;
    }
    app->pcpu.mem = guest_mem;
    app->pcpu.mem_size = guest_size;
    ppc_jit_init(j, &app->pcpu, code, PPC_JIT_CODE);
}

static void ppc_jit_code_loaded(struct mac68k_app *app)
{
    if (app->pcpu.jit)
        ppc_jit_flush(app->pcpu.jit);
}

static void ppc_jit_end(struct mac68k_app *app)
{
    struct ppc_jit *j = app->pcpu.jit;
    if (!j)
        return;
    kprintf("ppc: translator: %llu blocks, %llu linked, %llu instructions interpreted, %llu flushes, %llu instructions in all\n",
            (unsigned long long)j->blocks, (unsigned long long)j->links, (unsigned long long)j->fallbacks, (unsigned long long)j->flushes,
            (unsigned long long)app->pcpu.instructions);
    kfree(j->code);
    kfree(j);
    app->pcpu.jit = NULL;
    app->pcpu.fast_run = NULL;
}
#else
static void ppc_jit_start(struct mac68k_app *app) { (void)app; }
static void ppc_jit_code_loaded(struct mac68k_app *app) { (void)app; }
static void ppc_jit_end(struct mac68k_app *app) { (void)app; }
#endif

static bool ppc_run_app(struct mac68k_app *app, uint64_t budget)
{
    struct ppc_cpu *p = &app->pcpu;
    uint64_t start = p->instructions;
    mac68k_current = app;
    if (!app->ppc_started) {
        app->ppc_started = true;
        cfm_init_pending(app);                      /* its libraries' initialization routines */
        if (app->frag.init && !app->done) {
            /* its initialization routine, given a CFragInitBlock (Mac OS
             * Runtime Architectures 3-15): nothing in it Ninefold fills in
             * but the fragment's location kind (in the data fork) */
            Ptr blk = NewPtrClear(64);
            uint32_t args[1] = { blk };
            if (blk)
                wr32(blk + 12, 1);                  /* kDataForkCFragLocator */
            uint32_t err = ppc_call(app, app->frag.init, args, 1);
            if (blk)
                DisposePtr(blk);
            if (!app->done && err)
                end_app(app, "its initialization routine failed (error %d)", (int)(int16_t)err);
        }
    }
    while (!app->done) {
        ppc_run(p, 4096);
        if (p->ex.vector && !ppc_exception(app))
            break;
        wr32(LM_Ticks, TickCount());
        if (app->ot)
            ot_deliver(app, false);             /* Open Transport's notifiers */
        if (app->tcp)
            mt_poll(app, false);                /* MacTCP's asynchronous calls, through the 68k glue */
        if (!budget && !app->done && mac68k_hooks.breathe)
            mac68k_hooks.breathe();
        if (budget && p->instructions - start >= budget)
            break;
    }
    return !app->done;
}
