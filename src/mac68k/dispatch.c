/*
 * The A-line trap dispatcher and Segment Loader for 68k applications
 * (see mac68k.h, docs/MAC68K.md). Original code, from the conventions
 * Inside Macintosh documents (Operating System Utilities: the Trap
 * Manager; Processes: the Segment Loader; Memory: the A5 world). No Apple
 * code: the routines behind the traps are Ninefold's native Toolbox.
 *
 * A trap is the instruction word $Axxx. The interpreter hands it to
 * on_exception before taking the "line 1010" exception; this file runs
 * the routine and lets the program go on after the trap word, as the Mac
 * OS Trap Dispatcher does.
 *
 *  - Toolbox traps ($A800-$AFFF; the number is the low 10 bits) take
 *    Pascal-convention parameters on the stack: traps_gen.inc, made by
 *    tools/traps68k.py, has one routine per trap that reads them, calls
 *    the native routine and leaves the result in the space the caller
 *    made. Bit 10 is "auto-pop": the return address on top of the stack
 *    is popped and returned to (glue that JSRs to a trap word).
 *  - Operating System traps ($A000-$A7FF; the number is the low byte;
 *    bits 9 and 10 are flags such as CLEAR and SYS) take registers and
 *    return a result code in D0, with the condition codes set from D0.W:
 *    written by hand below.
 */
#include "mac68k/mac68k.h"
#include "toolbox/kchr.h"
#include "toolbox/memory.h"
#include "toolbox/resource.h"
#include "toolbox/quickdraw.h"
#include "toolbox/picture.h"
#include "toolbox/utils.h"
#include "toolbox/lists.h"
#include "toolbox/fonts.h"
#include "toolbox/eventmgr.h"
#include "toolbox/windows.h"
#include "toolbox/menus.h"
#include "toolbox/indigomenu.h"
#include "toolbox/process.h"
#include "toolbox/controls.h"
#include "toolbox/textedit.h"
#include "toolbox/dialogs.h"
#include "toolbox/filemgr.h"
#include "toolbox/stdfile.h"
#include "toolbox/scrap.h"
#include "toolbox/intl.h"
#include "toolbox/aem.h"
#include "toolbox/sound.h"
#include "vfs.h"
#include "net.h"
#include "ppc/mathlib.h"
#include "ppc/stdclib.h"
#include "sane/xf.h"

#ifdef HOST_TEST
#include <stdio.h>
#include <string.h>
#define ksnprintf snprintf
#else
#include "kprintf.h"
#endif

struct mac68k_hooks mac68k_hooks;
struct mac68k_app *mac68k_current;

/* ---- low-memory globals (Inside Macintosh's addresses) ---- */
enum {
    LM_MemTop = 0x108, LM_HeapEnd = 0x114, LM_TheZone = 0x118, LM_ApplLimit = 0x130,
    LM_Ticks = 0x16A, LM_Time = 0x20C, LM_MemErr = 0x220, LM_ROM85 = 0x28E, LM_SysZone = 0x2A6,
    LM_ApplZone = 0x2AA, LM_DoubleTime = 0x2F0, LM_CaretTime = 0x2F4, LM_Lo3Bytes = 0x31A,
    LM_ScrnBase = 0x824, LM_CurApRefNum = 0x900, LM_CurrentA5 = 0x904, LM_CurStackBase = 0x908,
    LM_CurApName = 0x910, LM_CurJTOffset = 0x934, LM_WindowList = 0x9D6, LM_OneOne = 0xA02,
    LM_MinusOne = 0xA06, LM_ResErr = 0xA60, LM_MBarHeight = 0xBAA,
    LM_SFSaveDisk = 0x214, LM_CurDirStore = 0x398, LM_AppParmHandle = 0xAEC,
    LM_MBState = 0x172, LM_MTemp = 0x828, LM_RawMouse = 0x82C, LM_Mouse = 0x830, LM_CurMap = 0xA5A,
    LM_ResLoad = 0xA5E, LM_CPUFlag = 0x12F,
};

/* Ninefold's clock (src/kernel/clock.c), in seconds from 1 January 1904,
 * the Mac's epoch */
static uint32_t now_secs(void)
{
    uint32_t t;
    GetDateTime(&t);
    return t;
}

/* ---- the trap routines' context ---- */
struct trapctx {
    struct mac68k_app *app;
    uint32_t sp;                        /* the 68k stack: parameters on entry, result on exit */
    uint16_t word;
    bool failed;                        /* the application has been ended */
};
struct tbtrap { uint16_t num; uint8_t argbytes, resbytes; void (*fn)(struct trapctx *); const char *name; };
struct trapname { uint16_t word; const char *name; };
struct seltrap { uint16_t word; uint32_t sel; uint8_t argbytes, resbytes; const char *name; };

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void mixed_mode(struct mac68k_app *app);                 /* powerpc.inc */
static bool ppc_run_app(struct mac68k_app *app, uint64_t budget);
static void ppc_jit_start(struct mac68k_app *app);              /* powerpc.inc: the translator */
static void ppc_jit_code_loaded(struct mac68k_app *app);
static void ppc_jit_end(struct mac68k_app *app);
static void cfm_unload_all(struct mac68k_app *app);
static void cfm_term_all(struct mac68k_app *app);
static void stdc_end(struct mac68k_app *app);                   /* stdclib.inc */
static void stdc_free(struct mac68k_app *app);
static void th_free(struct mac68k_app *app);
static void ot_free(struct mac68k_app *app);                     /* opentransport.inc */
static bool lib68_control(struct mac68k_app *app, uint32_t pb);
static void m68k_thread_returned(struct mac68k_app *app);
static void ot_deliver(struct mac68k_app *app, bool now);
static void end_app(struct mac68k_app *app, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

static void say(const char *fmt, ...)
{
    char buf[200];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
#ifdef HOST_TEST
    vsnprintf(buf, sizeof buf, fmt, ap);
#else
    kvsnprintf(buf, sizeof buf, fmt, ap);
#endif
    __builtin_va_end(ap);
    if (mac68k_hooks.log)
        mac68k_hooks.log(buf);
}

static void end_app(struct mac68k_app *app, const char *fmt, ...)
{
    if (app->done)
        return;
    /* A PowerPC application quitting: its libraries' term routines first,
     * while it can still run code (not after a crash, nor a second time
     * if one of them quits too). */
    if (!fmt && app->ppc && !app->ending) {
        app->ending = true;
        cfm_term_all(app);
        if (app->done)
            return;
        stdc_end(app);
    }
    if (fmt) {
        __builtin_va_list ap;
        __builtin_va_start(ap, fmt);
#ifdef HOST_TEST
        vsnprintf(app->why, sizeof app->why, fmt, ap);
#else
        kvsnprintf(app->why, sizeof app->why, fmt, ap);
#endif
        __builtin_va_end(ap);
        app->crashed = true;
    }
    app->done = true;
    app->cpu.halted = true;             /* stops m68k_run, and any callback loop */
    if (mac68k_hooks.ended)
        mac68k_hooks.ended(app);
}

static void bad(struct trapctx *t, const char *what)
{
    if (!t->failed)
        end_app(t->app, "it passed the Toolbox %s (trap $%04X)", what, t->word);
    t->failed = true;
}

/* ---- reading and writing parameters ---- */
static bool ok_range(uint32_t a, uint32_t n) { return a < guest_size && n <= guest_size - a; }

static void *arg_ptr(struct trapctx *t, uint32_t a, uint32_t n)
{
    if (!a)
        return NULL;
    if (!ok_range(a, n)) {
        bad(t, "an address outside its memory");
        return NULL;
    }
    return G(a);
}

static Point arg_pt(uint32_t a) { return (Point){ (int16_t)rd16(a), (int16_t)rd16(a + 2) }; }

typedef void (*getter)(uint32_t a, void *out);

static bool arg_in(struct trapctx *t, uint32_t a, uint32_t n, void *out, size_t outsize, getter get)
{
    memset(out, 0, outsize);
    if (!a)
        return false;
    if (!ok_range(a, n)) {
        bad(t, "an address outside its memory");
        return false;
    }
    get(a, out);
    return true;
}

static void get_rect(uint32_t a, void *o)
{
    Rect *r = o;
    r->top = (int16_t)rd16(a), r->left = (int16_t)rd16(a + 2);
    r->bottom = (int16_t)rd16(a + 4), r->right = (int16_t)rd16(a + 6);
}
static void put_rect(uint32_t a, const void *o)
{
    const Rect *r = o;
    wr16(a, (uint16_t)r->top), wr16(a + 2, (uint16_t)r->left);
    wr16(a + 4, (uint16_t)r->bottom), wr16(a + 6, (uint16_t)r->right);
}
static void get_pt(uint32_t a, void *o) { *(Point *)o = arg_pt(a); }
static void put_pt(uint32_t a, const void *o)
{
    wr16(a, (uint16_t)((const Point *)o)->v);
    wr16(a + 2, (uint16_t)((const Point *)o)->h);
}
static void get_w(uint32_t a, void *o) { *(int16_t *)o = (int16_t)rd16(a); }
static void put_w(uint32_t a, const void *o) { wr16(a, (uint16_t)*(const int16_t *)o); }
static void get_c(uint32_t a, void *o) { *(int16_t *)o = rd8(a); }
static void put_c(uint32_t a, const void *o) { wr8(a, (uint8_t)*(const int16_t *)o); }
static void get_l(uint32_t a, void *o) { *(uint32_t *)o = rd32(a); }
static void put_l(uint32_t a, const void *o) { wr32(a, *(const uint32_t *)o); }
static void get_rgb(uint32_t a, void *o)
{
    RGBColor *c = o;
    c->red = rd16(a), c->green = rd16(a + 2), c->blue = rd16(a + 4);
}
static void put_rgb(uint32_t a, const void *o)
{
    const RGBColor *c = o;
    wr16(a, c->red), wr16(a + 2, c->green), wr16(a + 4, c->blue);
}
/* EventRecord: what, message, when, where (v, h), modifiers: 16 bytes */
static void get_evt(uint32_t a, void *o)
{
    EventRecord *e = o;
    e->what = (int16_t)rd16(a), e->message = rd32(a + 2), e->when = rd32(a + 6);
    e->where = arg_pt(a + 10), e->modifiers = rd16(a + 14);
}
static void put_evt(uint32_t a, const void *o)
{
    const EventRecord *e = o;
    wr16(a, (uint16_t)e->what), wr32(a + 2, e->message), wr32(a + 6, e->when);
    put_pt(a + 10, &e->where);
    wr16(a + 14, e->modifiers);
}
static void get_fi(uint32_t a, void *o)
{
    FontInfo *f = o;
    f->ascent = (int16_t)rd16(a), f->descent = (int16_t)rd16(a + 2);
    f->widMax = (int16_t)rd16(a + 4), f->leading = (int16_t)rd16(a + 6);
}
static void put_fi(uint32_t a, const void *o)
{
    const FontInfo *f = o;
    wr16(a, (uint16_t)f->ascent), wr16(a + 2, (uint16_t)f->descent);
    wr16(a + 4, (uint16_t)f->widMax), wr16(a + 6, (uint16_t)f->leading);
}
static void get_cursor(uint32_t a, void *o)
{
    Cursor *c = o;
    for (int i = 0; i < 16; i++) {
        c->data[i] = rd16(a + 2 * (uint32_t)i);
        c->mask[i] = rd16(a + 32 + 2 * (uint32_t)i);
    }
    c->hotSpot = arg_pt(a + 64);
}

/* ---- the 68k translator (src/m68k/jit.c), on the Pi; one for every
 * 68k program, as they share guest memory. "m68k.jit = off" in
 * settings.txt leaves 68k code to the interpreter ---- */
#if defined(__aarch64__) && !defined(HOST_TEST)
#include "m68k/jit.h"
#include "heap.h"
#include "settings.h"
#define M68K_JIT_CODE (4u << 20)
#define M68K_JIT_SRC  (1u << 20)

static struct m68k_jit *jit68;

static struct m68k_jit *jit68_get(void)
{
    static bool tried;
    if (tried)
        return jit68;
    tried = true;
    if (!strcmp(settings_get("m68k.jit", "on"), "off"))
        return NULL;
    struct m68k_jit *j = kmalloc(sizeof *j);
    void *code = kmalloc(M68K_JIT_CODE);
    uint8_t *map = kmalloc(M68K_JIT_MAP_BYTES(guest_size));
    uint8_t *src = kmalloc(M68K_JIT_SRC);
    if (!j || !code || !map || !src) {
        kfree(j);
        kfree(code);
        kfree(map);
        kfree(src);
        return NULL;
    }
    m68k_jit_init(j, guest_mem, guest_size, code, M68K_JIT_CODE, map, src, M68K_JIT_SRC);
    jit68 = j;
    return j;
}

static void jit68_report(struct mac68k_app *app)
{
    struct m68k_jit *j = jit68;
    if (j)
        kprintf("mac68k: translator: %llu blocks, %llu linked, %llu instructions interpreted, %llu checked, %llu changed, "
                "%llu flushes; %llu instructions in this program\n",
                (unsigned long long)j->blocks, (unsigned long long)j->links, (unsigned long long)j->fallbacks,
                (unsigned long long)j->checks, (unsigned long long)j->changed, (unsigned long long)j->flushes,
                (unsigned long long)app->cpu.instructions);
    if (j && j->fallbacks) {
        char line[200];
        int n = 0;
        for (int i = 0; i < 16; i++)
            if (j->fallback_lines[i] * 100 >= j->fallbacks)
                n += ksnprintf(line + n, sizeof line - (size_t)n, " %X:%llu%%", i,
                               (unsigned long long)(j->fallback_lines[i] * 100 / j->fallbacks));
        kprintf("mac68k: interpreted, by line:%s\n", line);
    }
}
#define JIT68_WRITTEN(a, n) do { if (jit68) m68k_jit_written(jit68, (a), (n)); } while (0)
#else
struct m68k_jit;
static struct m68k_jit *jit68_get(void) { return NULL; }
static void jit68_report(struct mac68k_app *app) { (void)app; }
static void m68k_jit_changed(struct m68k_jit *j) { (void)j; }
static uint64_t m68k_jit_run(struct m68k_jit *j, struct m68k_cpu *c, uint64_t n, uint32_t stop_pc)
{
    (void)j; (void)c; (void)n; (void)stop_pc;
    return 0;
}
#define JIT68_WRITTEN(a, n) ((void)0)
#endif

#include "mac68k/traps_gen.inc"

static const struct tbtrap *tb_index[1024];
static bool reg_toolbox_known(uint16_t n);

/* ---- the stack ---- */
static void push16(struct m68k_cpu *c, uint16_t v) { c->a[7] -= 2; wr16(c->a[7], v); }
static void push32(struct m68k_cpu *c, uint32_t v) { c->a[7] -= 4; wr32(c->a[7], v); }
static uint32_t pop32(struct m68k_cpu *c) { uint32_t v = rd32(c->a[7]); c->a[7] += 4; return v; }
static uint16_t pop16(struct m68k_cpu *c) { uint16_t v = rd16(c->a[7]); c->a[7] += 2; return v; }

/* ---- calling 68k code from the Toolbox (filters, action procedures) ---- */
/* Runs the Pascal-convention routine at `proc` with the parameters in
 * args (sizes 2 or 4), and returns its result (resbytes 0, 2 or 4). The
 * registers are as they were afterwards, as the Mac's callers expect. */
/* Registers for a register-based call: in, D0-D7 then A0-A7 (A7
 * ignored); out, the same after the routine, with its CCR. */
struct regs68 {
    uint32_t r[16];
    uint16_t ccr;
};
static uint32_t call68k_with(struct mac68k_app *app, uint32_t proc, int resbytes, const uint32_t *args,
                             const uint8_t *sizes, int n, struct regs68 *regs);
static uint32_t call68k(struct mac68k_app *app, uint32_t proc, int resbytes, const uint32_t *args,
                        const uint8_t *sizes, int n)
{
    return call68k_with(app, proc, resbytes, args, sizes, n, NULL);
}

static uint32_t call68k_with(struct mac68k_app *app, uint32_t proc, int resbytes, const uint32_t *args,
                             const uint8_t *sizes, int n, struct regs68 *regs)
{
    struct m68k_cpu *c = &app->cpu;
    if (app->done || app->depth > 8)
        return 0;
    struct m68k_cpu saved = *c;
    if (regs) {
        memcpy(c->d, regs->r, 32);
        memcpy(c->a, regs->r + 8, 28);      /* not A7 */
    }
    c->a[7] -= (uint32_t)resbytes;
    if (resbytes)
        memset(G(c->a[7]), 0, (size_t)resbytes);
    uint32_t result_at = c->a[7];
    for (int i = 0; i < n; i++) {
        if (sizes[i] == 2)
            push16(c, (uint16_t)args[i]);
        else
            push32(c, args[i]);
    }
    push32(c, MAC68K_RETURN);
    c->pc = proc;
    app->depth++;
    uint64_t steps = 0;
    struct m68k_jit *j = jit68_get();
    if (j)
        m68k_jit_changed(j);            /* the Toolbox ran since */
    while (c->pc != MAC68K_RETURN && !app->done && !c->halted) {
        if (j) {
            m68k_jit_run(j, c, 4096, MAC68K_RETURN);
            if (c->stopped)
                break;
            wr32(LM_Ticks, TickCount());
            continue;
        }
        m68k_step(c);
        if ((++steps & 4095) == 0)
            wr32(LM_Ticks, TickCount());
    }
    app->depth--;
    uint32_t r = resbytes == 2 ? rd16(result_at) : resbytes == 4 ? rd32(result_at) : 0;
    uint32_t argbytes = 0;
    for (int i = 0; i < n; i++)
        argbytes += sizes[i] == 2 ? 2 : 4;
    /* a Pascal routine takes its arguments off; a C routine (a completion
     * routine written in C, say) leaves them for the caller: both are right */
    if (!app->done && c->a[7] != result_at && c->a[7] != result_at - argbytes)
        say("mac68k: a callback at %08x left the stack %d bytes off", proc, (int)(c->a[7] - result_at));
    uint64_t ran = c->instructions;
    bool done = app->done, halted = c->halted;
    if (regs) {
        memcpy(regs->r, c->d, 32);
        memcpy(regs->r + 8, c->a, 32);
        regs->ccr = (uint16_t)(m68k_get_sr(c) & 0x1f);
    }
    *c = saved;                         /* includes the outer instruction's abort buffer */
    c->instructions = ran;
    c->halted = halted;
    (void)done;
    return r;
}

static uint32_t cb_find(const struct mac68k_app *app, bool users, uint32_t ref, int16_t item)
{
    for (int i = 0; i < MAC68K_MAXCB; i++) {
        const uint32_t *r = users ? &app->users[i].ref : &app->actions[i].ref;
        if (*r == ref && (!users || app->users[i].item == item))
            return users ? app->users[i].proc : app->actions[i].proc;
    }
    return 0;
}

static void cb_set(struct mac68k_app *app, bool users, uint32_t ref, int16_t item, uint32_t proc)
{
    int free_slot = -1;
    for (int i = 0; i < MAC68K_MAXCB; i++) {
        uint32_t r = users ? app->users[i].ref : app->actions[i].ref;
        int16_t it = users ? app->users[i].item : 0;
        if (r == ref && it == item) {
            free_slot = i;
            break;
        }
        if (!r && free_slot < 0)
            free_slot = i;
    }
    if (free_slot < 0) {
        say("mac68k: too many 68k callback procedures; one is ignored");
        return;
    }
    if (users)
        app->users[free_slot].ref = proc ? ref : 0, app->users[free_slot].item = item,
        app->users[free_slot].proc = proc;
    else
        app->actions[free_slot].ref = proc ? ref : 0, app->actions[free_slot].proc = proc;
}

/* PROCEDURE action(theControl: ControlHandle; partCode: INTEGER); the
 * thumb's has no parameters (Macintosh Toolbox Essentials 5-109). */
static void run_action(uint32_t proc, ControlHandle ch, int16_t part)
{
    struct mac68k_app *app = mac68k_current;
    if (!app || !proc)
        return;
    uint32_t args[2] = { ch, (uint16_t)part };
    uint8_t sizes[2] = { 4, 2 };
    call68k(app, proc, 0, args, sizes, part == 129 ? 0 : 2);
}
static void thunk_stored_action(ControlHandle ch, int16_t part)
{
    if (mac68k_current)
        run_action(cb_find(mac68k_current, false, ch, 0), ch, part);
}
static void thunk_track_action(ControlHandle ch, int16_t part)
{
    if (mac68k_current)
        run_action(mac68k_current->track, ch, part);
}

/* FUNCTION filter(theDialog: DialogPtr; VAR theEvent: EventRecord; VAR itemHit: INTEGER): BOOLEAN */
static bool thunk_filter(DialogPtr d, EventRecord *e, int16_t *item)
{
    struct mac68k_app *app = mac68k_current;
    if (!app || !app->filter)
        return false;
    struct m68k_cpu *c = &app->cpu;
    uint32_t sp0 = c->a[7];
    c->a[7] -= 18;                      /* room for the event and the item, below the live stack */
    uint32_t ev = c->a[7], it = c->a[7] + 16;
    put_evt(ev, e);
    wr16(it, (uint16_t)*item);
    uint32_t args[3] = { d, ev, it };
    uint8_t sizes[3] = { 4, 4, 4 };
    uint32_t r = call68k(app, app->filter, 2, args, sizes, 3);
    get_evt(ev, e);
    *item = (int16_t)rd16(it);
    c->a[7] = sp0;
    return (r >> 8) != 0;
}

/* PROCEDURE userItem(theWindow: WindowPtr; itemNo: INTEGER) */
static void thunk_user_item(DialogPtr d, int16_t item)
{
    struct mac68k_app *app = mac68k_current;
    if (!app)
        return;
    uint32_t proc = cb_find(app, true, d, item);
    if (!proc)
        return;
    GrafPtr port;
    GetPort(&port);
    uint32_t args[2] = { d, (uint16_t)item };
    uint8_t sizes[2] = { 4, 2 };
    call68k(app, proc, 0, args, sizes, 2);
    SetPort(port);
}

/* ---- Toolbox traps written by hand ---- */
#define POP(n) (t->sp = sp + (n))
#define ARGS uint32_t sp = t->sp

static void sp_InitGraf(struct trapctx *t)
{
    ARGS;
    uint32_t tp = rd32(sp);
    POP(4);
    if (!ok_range(tp - 202, 206)) {
        bad(t, "a QuickDraw globals address outside its memory");
        return;
    }
    struct mac68k_app *app = t->app;
    app->qd_port_var = tp;
    wr32(app->a5, tp);                  /* (A5) points to qd.thePort */
    /* the QDGlobals as seen from thePort (Imaging With QuickDraw 2-36) */
    memcpy(G(tp - 8), qdWhite.pat, 8);
    memcpy(G(tp - 16), qdBlack.pat, 8);
    memcpy(G(tp - 24), qdGray.pat, 8);
    memcpy(G(tp - 32), qdLtGray.pat, 8);
    memcpy(G(tp - 40), qdDkGray.pat, 8);
    Cursor arrow;
    qd_arrow(&arrow);
    for (int i = 0; i < 16; i++) {
        wr16(tp - 108 + 2 * (uint32_t)i, arrow.data[i]);
        wr16(tp - 76 + 2 * (uint32_t)i, arrow.mask[i]);
    }
    put_pt(tp - 44, &arrow.hotSpot);
    PixMapHandle pm = qd_screen_pixmap();
    if (pm && deref(pm)) {
        uint32_t p = deref(pm), sb = tp - 122;
        wr32(sb, rd32(p));
        wr16(sb + 4, rd16(p + 4) & 0x3fff);
        memcpy(G(sb + 6), G(p + 6), 8);
    }
    wr32(tp - 126, 1);                  /* randSeed */
    wr32(tp, qd_port());
}

static void sp_nothing(struct trapctx *t) { (void)t; }
static void sp_InitFonts(struct trapctx *t) { sp_nothing(t); }
static void sp_InitWindows(struct trapctx *t) { sp_nothing(t); }
static void sp_InitMenus(struct trapctx *t) { sp_nothing(t); }
static void sp_TEInit(struct trapctx *t) { sp_nothing(t); }
static void sp_InitDialogs(struct trapctx *t) { ARGS; POP(4); }
static void sp_SystemMenu(struct trapctx *t) { ARGS; POP(4); }
static void sp_SystemEvent(struct trapctx *t) { ARGS; POP(4); wr16(t->sp, 0); }   /* no desk accessories */
static void sp_UnloadSeg(struct trapctx *t) { ARGS; POP(4); }        /* segments stay loaded */

static void sp_EqualPt(struct trapctx *t)
{
    ARGS;
    bool eq = rd32(sp) == rd32(sp + 4);
    POP(8);
    wr8(t->sp, eq);
}

static void sp_TrackControl(struct trapctx *t)
{
    ARGS;
    uint32_t ch = rd32(sp + 8), proc = rd32(sp);
    Point p = arg_pt(sp + 4);
    struct mac68k_app *app = t->app;
    uint32_t saved = app->track;
    ControlActionProcPtr fn = NULL;
    if (proc == 0xffffffffu)
        fn = kUseStoredAction;
    else if (proc) {
        app->track = proc;
        fn = thunk_track_action;
    }
    int16_t part = TrackControl(ch, p, fn);
    app->track = saved;
    POP(12);
    wr16(t->sp, (uint16_t)part);
}

static void sp_SetControlAction(struct trapctx *t)
{
    ARGS;
    uint32_t ch = rd32(sp + 4), proc = rd32(sp);
    POP(8);
    cb_set(t->app, false, ch, 0, proc);
    SetControlAction(ch, proc && proc != 0xffffffffu ? thunk_stored_action : NULL);
}

static void sp_GetControlAction(struct trapctx *t)
{
    ARGS;
    uint32_t ch = rd32(sp);
    POP(4);
    wr32(t->sp, cb_find(t->app, false, ch, 0));
}

static void sp_ModalDialog(struct trapctx *t)
{
    ARGS;
    uint32_t filter = rd32(sp + 4), item_at = rd32(sp);
    POP(8);
    if (item_at && !ok_range(item_at, 2)) {
        bad(t, "an address outside its memory");
        return;
    }
    struct mac68k_app *app = t->app;
    uint32_t saved = app->filter;
    app->filter = filter;
    int16_t item = 0;
    ModalDialog(filter ? thunk_filter : NULL, &item);
    app->filter = saved;
    if (item_at)
        wr16(item_at, (uint16_t)item);
}

static void alert(struct trapctx *t, int16_t (*fn)(int16_t, ModalFilterProcPtr))
{
    ARGS;
    int16_t id = (int16_t)rd16(sp + 4);
    uint32_t filter = rd32(sp);
    POP(6);
    struct mac68k_app *app = t->app;
    uint32_t saved = app->filter;
    app->filter = filter;
    int16_t item = fn(id, filter ? thunk_filter : NULL);
    app->filter = saved;
    wr16(t->sp, (uint16_t)item);
}
static void sp_Alert(struct trapctx *t) { alert(t, Alert); }
static void sp_StopAlert(struct trapctx *t) { alert(t, StopAlert); }
static void sp_NoteAlert(struct trapctx *t) { alert(t, NoteAlert); }
static void sp_CautionAlert(struct trapctx *t) { alert(t, CautionAlert); }

static void sp_SetDialogItem(struct trapctx *t)
{
    ARGS;
    /* pushed in order: theDialog (4), itemNo (2), itemType (2), item (4), box (4) */
    uint32_t d = rd32(sp + 12), h = rd32(sp + 4), box_at = rd32(sp);
    int16_t item = (int16_t)rd16(sp + 10), type = (int16_t)rd16(sp + 8);
    Rect box;
    bool has = arg_in(t, box_at, 8, &box, sizeof box, get_rect);
    if (t->failed)
        return;
    POP(16);
    SetDialogItem(d, item, type, h, has ? &box : NULL);
    if ((type & 0x7f) == 0) {           /* userItem: the "handle" is a 68k drawing procedure */
        cb_set(t->app, true, d, item, h);
        dm_set_user_item(d, item, h ? thunk_user_item : NULL);
    }
}

static void get_res(struct trapctx *t, ResType type)
{
    ARGS;
    int16_t id = (int16_t)rd16(sp);
    POP(2);
    wr32(t->sp, GetResource(type, id));
}
/* PenState: pnLoc, pnSize (Points: v, h), pnMode, pnPat: 18 bytes */
static void sp_GetPenState(struct trapctx *t)
{
    ARGS;
    uint32_t a = rd32(sp);
    POP(4);
    if (!ok_range(a, 18)) {
        bad(t, "an address outside its memory");
        return;
    }
    PenState s;
    GetPenState(&s);
    wr16(a, (uint16_t)s.pnLoc.v); wr16(a + 2, (uint16_t)s.pnLoc.h);
    wr16(a + 4, (uint16_t)s.pnSize.v); wr16(a + 6, (uint16_t)s.pnSize.h);
    wr16(a + 8, (uint16_t)s.pnMode);
    memcpy(G(a + 10), s.pnPat.pat, 8);
}

static void sp_SetPenState(struct trapctx *t)
{
    ARGS;
    uint32_t a = rd32(sp);
    POP(4);
    if (!ok_range(a, 18)) {
        bad(t, "an address outside its memory");
        return;
    }
    PenState s;
    s.pnLoc = (Point){ (int16_t)rd16(a), (int16_t)rd16(a + 2) };
    s.pnSize = (Point){ (int16_t)rd16(a + 4), (int16_t)rd16(a + 6) };
    s.pnMode = (int16_t)rd16(a + 8);
    memcpy(s.pnPat.pat, G(a + 10), 8);
    SetPenState(&s);
}

/* Munger(h, offset, ptr1, len1, ptr2, len2): long */
static void sp_Munger(struct trapctx *t)
{
    ARGS;
    uint32_t h = rd32(sp + 20), p1 = rd32(sp + 12), p2 = rd32(sp + 4);
    int32_t off = (int32_t)rd32(sp + 16), l1 = (int32_t)rd32(sp + 8), l2 = (int32_t)rd32(sp);
    POP(24);
    if ((p1 && l1 > 0 && !ok_range(p1, (uint32_t)l1)) || (p2 && l2 > 0 && !ok_range(p2, (uint32_t)l2))) {
        bad(t, "an address outside its memory");
        return;
    }
    wr32(t->sp, (uint32_t)Munger(h, off, p1, l1, p2, l2));
}

static void sp_GetString(struct trapctx *t) { get_res(t, FOUR_CC('S', 'T', 'R', ' ')); }
static void sp_GetCursor(struct trapctx *t) { get_res(t, FOUR_CC('C', 'U', 'R', 'S')); }
static void sp_GetIcon(struct trapctx *t) { get_res(t, FOUR_CC('I', 'C', 'O', 'N')); }
static void sp_GetPattern(struct trapctx *t) { get_res(t, FOUR_CC('P', 'A', 'T', ' ')); }

static void sp_GetAppParms(struct trapctx *t)
{
    ARGS;
    uint32_t name = rd32(sp + 8), ref = rd32(sp + 4), parm = rd32(sp);
    POP(12);
    if ((name && !ok_range(name, 32)) || (ref && !ok_range(ref, 2)) || (parm && !ok_range(parm, 4))) {
        bad(t, "an address outside its memory");
        return;
    }
    if (name)
        memcpy(G(name), t->app->name, (size_t)t->app->name[0] + 1);
    if (ref)
        wr16(ref, (uint16_t)t->app->resfile);
    if (parm)
        wr32(parm, t->app->app_parms);
}

static void sp_ExitToShell(struct trapctx *t)
{
    t->failed = true;                   /* nothing more to do for this trap */
    end_app(t->app, NULL);
}

static void sp_Debugger(struct trapctx *t)
{
    (void)t;
    say("mac68k: the application called Debugger; there is none, so it goes on");
}

static void sp_DebugStr(struct trapctx *t)
{
    ARGS;
    uint32_t s = rd32(sp);
    POP(4);
    char msg[256] = "";
    if (s && ok_range(s, 256))
        p2cstr_copy(msg, sizeof msg, G(s));
    say("mac68k: DebugStr: %s", msg);
}

static void sp_Unimplemented(struct trapctx *t)
{
    t->failed = true;
    end_app(t->app, "it called _Unimplemented");
}

/* ---- files: FSSpec calls, resource files by name, Standard File ----
 * The File Manager (toolbox/filemgr.c) works on the guest's own parameter
 * blocks and FSSpecs; these routines take the parameters off the stack. */
static const struct seltrap *find_sel(uint16_t word, unsigned sel)
{
    for (unsigned i = 0; i < sizeof sel_traps / sizeof sel_traps[0]; i++)
        if (sel_traps[i].word == word && sel_traps[i].sel == sel)
            return &sel_traps[i];
    return NULL;
}

/* A selector call's parameters must be in its memory; false (and the
 * application ended) if it isn't one Ninefold has, or they aren't. */
static const struct seltrap *sel_args(struct trapctx *t, uint32_t sp, uint16_t word, unsigned sel, const char *what)
{
    const struct seltrap *st = find_sel(word, sel);
    if (!st) {
        t->failed = true;
        end_app(t->app, "it called %s with selector %u, which Ninefold doesn't have", what, sel);
        return NULL;
    }
    if (!ok_range(sp, (uint32_t)st->argbytes + st->resbytes + 2)) {
        t->failed = true;
        end_app(t->app, "its stack pointer is outside its memory");
        return NULL;
    }
    return st;
}

/* A Pascal string parameter (NULL stays NULL). */
static const uint8_t *arg_pstr(struct trapctx *t, uint32_t a)
{
    if (!a)
        return NULL;
    if (!ok_range(a, 1) || !ok_range(a, (uint32_t)rd8(a) + 1u)) {
        bad(t, "a string outside its memory");
        return NULL;
    }
    return G(a);
}

static bool arg_spec(struct trapctx *t, uint32_t a)
{
    if (a && ok_range(a, 70))
        return true;
    bad(t, "an FSSpec outside its memory");
    return false;
}

#include "mac68k/moretraps.inc"
#include "mac68k/cqd.inc"
#include "mac68k/printing.inc"
static void set_d0(struct m68k_cpu *c, int32_t err);
#include "mac68k/mactcp.inc"
static void da_tick(struct mac68k_app *app);
static bool da_event(struct mac68k_app *app, const EventRecord *e);
#include "mac68k/aevents.inc"
#include "mac68k/soundtraps.inc"
#include "mac68k/compattraps.inc"
#include "mac68k/deskmgr.inc"
#include "mac68k/timemgr.inc"
#include "mac68k/notify.inc"
#include "mac68k/dragmgr.inc"

static void res_note(struct mac68k_app *app, int16_t ref)
{
    for (int i = 0; i < MAC68K_MAXRES; i++)
        if (!app->res_opened[i]) {
            app->res_opened[i] = ref;
            return;
        }
}

/* Open the resource fork of the file at `path` (fe: fm_path's answer);
 * a file open already gives its reference number again, as on the Mac.
 * `perm` is the File Manager permission: fsRdPerm (1) opens the map
 * read-only (mapReadOnly), anything else lets changes be written. */
static int16_t res_open(struct mac68k_app *app, const char *path, OSErr fe, int perm)
{
    if (fe) {
        rm_set_error(fe);
        return -1;
    }
    int16_t r = rm_find_path(path);
    if (r > 0) {
        UseResFile(r);
        rm_set_error(noErr);
        return r;
    }
    r = OpenResFilePathPerm(path, perm != 1);
    if (r > 0)
        res_note(app, r);
    return r;
}

static void res_create(const char *path, OSErr fe, OSType creator, OSType type)
{
    if (fe && fe != fnfErr)
        rm_set_error(fe);
    else
        rm_set_error(fm_create_resource_fork(path, creator, type));
}

/* FUNCTION OpenResFile(fileName: Str255): INTEGER */
static void sp_OpenResFile(struct trapctx *t)
{
    ARGS;
    const uint8_t *name = arg_pstr(t, rd32(sp));
    if (t->failed)
        return;
    POP(4);
    char path[512];
    OSErr e = fm_path(&t->app->fm, 0, 0, name, path, sizeof path);
    wr16(t->sp, (uint16_t)res_open(t->app, path, e, 0));
}

/* FUNCTION OpenRFPerm(fileName: Str255; vRefNum: INTEGER; permission: SignedByte): INTEGER */
static void sp_OpenRFPerm(struct trapctx *t)
{
    ARGS;
    const uint8_t *name = arg_pstr(t, rd32(sp + 4));
    int16_t vref = (int16_t)rd16(sp + 2);
    int perm = rd8(sp);
    if (t->failed)
        return;
    POP(8);
    char path[512];
    OSErr e = fm_path(&t->app->fm, vref, 0, name, path, sizeof path);
    wr16(t->sp, (uint16_t)res_open(t->app, path, e, perm));
}

/* FUNCTION HOpenResFile(vRefNum: INTEGER; dirID: LONGINT; fileName: Str255; permission: SignedByte): INTEGER */
static void sp_HOpenResFile(struct trapctx *t)
{
    ARGS;
    int16_t vref = (int16_t)rd16(sp + 10);
    int32_t dir = (int32_t)rd32(sp + 6);
    const uint8_t *name = arg_pstr(t, rd32(sp + 2));
    int perm = rd8(sp);
    if (t->failed)
        return;
    POP(12);
    char path[512];
    OSErr e = fm_path(&t->app->fm, vref, dir, name, path, sizeof path);
    wr16(t->sp, (uint16_t)res_open(t->app, path, e, perm));
}

/* PROCEDURE CreateResFile(fileName: Str255) */
static void sp_CreateResFile(struct trapctx *t)
{
    ARGS;
    const uint8_t *name = arg_pstr(t, rd32(sp));
    if (t->failed)
        return;
    POP(4);
    char path[512];
    OSErr e = fm_path(&t->app->fm, 0, 0, name, path, sizeof path);
    res_create(path, e, 0, 0);
}

/* PROCEDURE HCreateResFile(vRefNum: INTEGER; dirID: LONGINT; fileName: Str255) */
static void sp_HCreateResFile(struct trapctx *t)
{
    ARGS;
    int16_t vref = (int16_t)rd16(sp + 8);
    int32_t dir = (int32_t)rd32(sp + 4);
    const uint8_t *name = arg_pstr(t, rd32(sp));
    if (t->failed)
        return;
    POP(10);
    char path[512];
    OSErr e = fm_path(&t->app->fm, vref, dir, name, path, sizeof path);
    res_create(path, e, 0, 0);
}

/* _HighLevelFSDispatch ($AA52): the FSSpec calls, selector in D0 */
static void sp_HighLevelFSDispatch(struct trapctx *t)
{
    ARGS;
    struct fm_proc *p = &t->app->fm;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xAA52, sel, "_HighLevelFSDispatch");
    if (!st)
        return;
    OSErr e = noErr;
    char path[512];
    switch (sel) {
    case 1: {                                           /* FSMakeFSSpec(vRefNum, dirID, fileName, spec) */
        uint32_t name = rd32(sp + 4), spec = rd32(sp);
        if (name)
            arg_pstr(t, name);
        if (!arg_spec(t, spec))
            return;
        if (t->failed)
            return;
        e = fm_make_spec(p, (int16_t)rd16(sp + 12), (int32_t)rd32(sp + 8), name, spec);
        break;
    }
    case 2: case 3: {                                   /* FSpOpenDF/RF(spec, permission, VAR refNum) */
        uint32_t spec = rd32(sp + 6), ref = rd32(sp);
        if (!arg_spec(t, spec) || !arg_ptr(t, ref, 2))
            return;
        int16_t r = 0;
        e = fm_spec_open(p, spec, sel == 3, (int8_t)rd8(sp + 4), &r);
        wr16(ref, (uint16_t)r);
        break;
    }
    case 4: case 14: {                                  /* FSpCreate / FSpCreateResFile(spec, creator, type, script) */
        uint32_t spec = rd32(sp + 10);
        if (!arg_spec(t, spec))
            return;
        OSType creator = rd32(sp + 6), type = rd32(sp + 2);
        if (sel == 4) {
            e = fm_spec_create(p, spec, creator, type);
        } else {
            OSErr fe = fm_spec_path(p, spec, path, sizeof path);
            res_create(path, fe, creator, type);
        }
        break;
    }
    case 5: {                                           /* FSpDirCreate(spec, script, VAR createdDirID) */
        uint32_t spec = rd32(sp + 6), out = rd32(sp);
        if (!arg_spec(t, spec) || (out && !arg_ptr(t, out, 4)))
            return;
        int32_t dir = 0;
        e = fm_spec_dir_create(p, spec, &dir);
        if (out)
            wr32(out, (uint32_t)dir);
        break;
    }
    case 6: case 9: case 10: {                          /* FSpDelete, FSpSetFLock, FSpRstFLock(spec) */
        uint32_t spec = rd32(sp);
        if (!arg_spec(t, spec))
            return;
        if (sel == 6)
            e = fm_spec_delete(p, spec);
        else                                            /* no locked files on FAT */
            e = fm_spec_path(p, spec, path, sizeof path);
        break;
    }
    case 7: case 8: {                                   /* FSpGetFInfo / FSpSetFInfo(spec, fndrInfo) */
        uint32_t spec = rd32(sp + 4), fi = rd32(sp);
        if (!arg_spec(t, spec) || !arg_ptr(t, fi, 16))
            return;
        e = sel == 7 ? fm_spec_get_finfo(p, spec, fi) : fm_spec_set_finfo(p, spec, fi);
        break;
    }
    case 11: {                                          /* FSpRename(spec, newName) */
        uint32_t spec = rd32(sp + 4), name = rd32(sp);
        if (!arg_spec(t, spec) || !arg_pstr(t, name))
            return;
        e = fm_spec_rename(p, spec, name);
        break;
    }
    case 12: case 15: {                                 /* FSpCatMove / FSpExchangeFiles(a, b) */
        uint32_t a = rd32(sp + 4), b = rd32(sp);
        if (!arg_spec(t, a) || !arg_spec(t, b))
            return;
        e = sel == 12 ? fm_spec_move(p, a, b) : fm_spec_exchange(p, a, b);
        break;
    }
    case 13: {                                          /* FSpOpenResFile(spec, permission): INTEGER */
        uint32_t spec = rd32(sp + 2);
        if (!arg_spec(t, spec))
            return;
        OSErr fe = fm_spec_path(p, spec, path, sizeof path);
        int perm = rd8(sp);
        POP(st->argbytes);
        wr16(t->sp, (uint16_t)res_open(t->app, path, fe, perm));
        return;
    }
    }
    POP(st->argbytes);
    if (st->resbytes)
        wr16(t->sp, (uint16_t)e);
}

/* -- Standard File -- */
struct sf_filter {
    struct mac68k_app *app;
    uint32_t proc, pb, your_data;
    bool custom;
};

/* FUNCTION filter(pb: CInfoPBPtr): BOOLEAN; CustomGetFile's has yourDataPtr too. TRUE hides the file. */
static bool sf_hide(void *ctx, const char *path)
{
    struct sf_filter *f = ctx;
    memset(G(f->pb), 0, 108 + 64);
    int16_t vref;
    int32_t par;
    if (fm_path_spec(path, &vref, &par, G(f->pb + 108)) || fm_cat_info_path(path, f->pb))
        return false;
    wr32(f->pb + 18, f->pb + 108);                      /* ioNamePtr */
    uint32_t args[2] = { f->pb, f->your_data };
    uint8_t sizes[2] = { 4, 4 };
    return (call68k(f->app, f->proc, 2, args, sizes, f->custom ? 2 : 1) >> 8) != 0;
}

static void copy_pstr(uint8_t *out, const uint8_t *s, int max)
{
    int n = s ? s[0] : 0;
    if (n > max)
        n = max;
    out[0] = (uint8_t)n;
    if (n)
        memcpy(out + 1, s + 1, (size_t)n);
}

/* _Pack3 ($A9EA): the selector word on top, then the parameters */
/* ---- Pack0: the List Manager (src/toolbox/lists.c) ---- */
/* PROCEDURE MyLDEF(lMessage: INTEGER; lSelect: BOOLEAN; lRect: Rect;
 *     lCell: Cell; lDataOffset, lDataLen: INTEGER; lHandle: ListHandle) */
static void thunk_ldef(Handle def, int16_t msg, bool sel, const Rect *r, Cell c, int16_t off, int16_t len,
                       ListHandle lh)
{
    struct mac68k_app *app = mac68k_current;
    if (!app || !def || !deref(def))
        return;
    struct m68k_cpu *cpu = &app->cpu;
    uint32_t sp0 = cpu->a[7];
    cpu->a[7] -= 8;                     /* the Rect, below the live stack */
    uint32_t ra = cpu->a[7];
    put_rect(ra, r);
    uint32_t args[7] = { (uint16_t)msg, sel ? 0x100u : 0u, ra, (uint32_t)(uint16_t)c.v << 16 | (uint16_t)c.h,
                         (uint16_t)off, (uint16_t)len, lh };
    uint8_t sizes[7] = { 2, 2, 4, 4, 2, 2, 4 };
    call68k(app, deref(def), 0, args, sizes, 7);
    cpu->a[7] = sp0;
}

/* FUNCTION MyClickLoop: BOOLEAN */
static bool thunk_click_loop(Ptr proc)
{
    struct mac68k_app *app = mac68k_current;
    if (!app)
        return true;
    return (call68k(app, proc, 2, NULL, NULL, 0) >> 8) != 0;
}

/* FUNCTION MySearch(aPtr, bPtr: Ptr; aLen, bLen: INTEGER): INTEGER */
static int16_t thunk_search(Ptr proc, Ptr a, Ptr b, int16_t alen, int16_t blen)
{
    struct mac68k_app *app = mac68k_current;
    if (!app)
        return 1;
    uint32_t args[4] = { a, b, (uint16_t)alen, (uint16_t)blen };
    uint8_t sizes[4] = { 4, 4, 2, 2 };
    return (int16_t)call68k(app, proc, 2, args, sizes, 4);
}

static const struct lm_hooks list_hooks = { thunk_ldef, thunk_click_loop, thunk_search };

/* ---- window definitions ('WDEF', 8f) ----
 * FUNCTION MyWindowDef(varCode: INTEGER; theWindow: WindowPtr;
 *     message: INTEGER; param: LONGINT): LONGINT
 * Run in the application that made the window, whichever process asked
 * for the drawing: its low memory (CurrentA5, its QuickDraw globals) is
 * made current for the call. It can't be running meanwhile: processes
 * switch only when one waits for an event. */
static void *wdef_owner(void) { return mac68k_current; }

static int32_t with_app(struct mac68k_app *app, uint32_t proc, int resbytes, const uint32_t *args,
                        const uint8_t *sizes, int n)
{
    if (!app || app->done || !proc)
        return 0;
    struct mac68k_app *was = mac68k_current;
    if (was != app) {
        mac68k_current = app;
        mac68k_sync(app);
    }
    uint32_t r = call68k(app, proc, resbytes, args, sizes, n);
    if (was != app) {
        mac68k_current = was;
        if (was)
            mac68k_sync(was);
    }
    return (int32_t)r;
}

static int32_t thunk_wdef(void *owner, Handle def, int16_t var, WindowPtr w, int16_t msg, int32_t param)
{
    if (!def || !deref(def))
        return 0;
    uint32_t args[4] = { (uint16_t)var, w, (uint16_t)msg, (uint32_t)param };
    uint8_t sizes[4] = { 2, 4, 2, 4 };
    return with_app(owner, deref(def), 4, args, sizes, 4);
}

static const struct wm_defs window_defs = { wdef_owner, thunk_wdef };

static void thunk_mdef(void *owner, Handle def, int16_t msg, MenuHandle m, uint32_t rect, Point hit, uint32_t item)
{
    if (!def || !deref(def))
        return;
    uint32_t args[5] = { (uint16_t)msg, m, rect, (uint32_t)(uint16_t)hit.v << 16 | (uint16_t)hit.h, item };
    uint8_t sizes[5] = { 2, 4, 4, 4, 4 };
    with_app(owner, deref(def), 0, args, sizes, 5);
}
static const struct mm_defs menu_defs = { wdef_owner, thunk_mdef };

static Cell rd_cell(uint32_t a) { return (Cell){ (int16_t)rd16(a), (int16_t)rd16(a + 2) }; }
static void wr_cell(uint32_t a, Cell c) { wr16(a, (uint16_t)c.v); wr16(a + 2, (uint16_t)c.h); }

static void sp_Pack0(struct trapctx *t)
{
    ARGS;
    unsigned sel = rd16(sp);
    const struct seltrap *st = sel_args(t, sp, 0xA9E7, sel, "Pack0 (List Manager)");
    if (!st)
        return;
    lm_set_hooks(&list_hooks);
    uint32_t b = sp + 2, res = 0;
    ListHandle lh = sel == 0x44 ? 0 : rd32(b);
    #define I16(o) ((int16_t)rd16(b + (o)))
    #define BOOL(o) (rd8(b + (o)) != 0)
    if (sel != 0x44 && (!lh || !deref(lh))) {
        t->sp = b + st->argbytes;                       /* no list: nothing to do */
        if (st->resbytes == 2) wr16(t->sp, 0);
        if (st->resbytes == 4) wr32(t->sp, 0);
        return;
    }
    switch (sel) {
    case 0x00: LActivate(BOOL(4), lh); break;
    case 0x04: res = (uint16_t)LAddColumn(I16(6), I16(4), lh); break;
    case 0x08: res = (uint16_t)LAddRow(I16(6), I16(4), lh); break;
    case 0x0C: case 0x58: {                             /* LAddToCell, LSetCell */
        int16_t n = I16(8);
        uint32_t d = rd32(b + 10);
        if (n > 0 && !arg_ptr(t, d, (uint32_t)n))
            return;
        if (sel == 0x0C) LAddToCell(d, n, rd_cell(b + 4), lh);
        else LSetCell(d, n, rd_cell(b + 4), lh);
        break;
    }
    case 0x10: LAutoScroll(lh); break;
    case 0x14: LCellSize(rd_cell(b + 4), lh); break;
    case 0x18: res = LClick(rd_cell(b + 6), I16(4), lh) ? 0x100 : 0; break;
    case 0x1C: LClrCell(rd_cell(b + 4), lh); break;
    case 0x20: LDelColumn(I16(6), I16(4), lh); break;
    case 0x24: LDelRow(I16(6), I16(4), lh); break;
    case 0x28: LDispose(lh); break;
    case 0x2C: LSetDrawingMode(BOOL(4), lh); break;
    case 0x30: LDraw(rd_cell(b + 4), lh); break;
    case 0x34: {                                        /* LGetCellDataLocation (LFind) */
        uint32_t lp = rd32(b + 8), op = rd32(b + 12);
        if (!arg_ptr(t, lp, 2) || !arg_ptr(t, op, 2))
            return;
        int16_t o, n;
        LGetCellDataLocation(&o, &n, rd_cell(b + 4), lh);
        wr16(op, (uint16_t)o);
        wr16(lp, (uint16_t)n);
        break;
    }
    case 0x38: {                                        /* LGetCell */
        uint32_t lp = rd32(b + 8), d = rd32(b + 12);
        if (!arg_ptr(t, lp, 2))
            return;
        int16_t n = (int16_t)rd16(lp);
        if (n > 0 && !arg_ptr(t, d, (uint32_t)n))
            return;
        LGetCell(d, &n, rd_cell(b + 4), lh);
        wr16(lp, (uint16_t)n);
        break;
    }
    case 0x3C: case 0x48: {                             /* LGetSelect, LNextCell */
        uint32_t cp = rd32(b + 4);
        if (!arg_ptr(t, cp, 4))
            return;
        Cell c = rd_cell(cp);
        bool r = sel == 0x3C ? LGetSelect(BOOL(8), &c, lh) : LNextCell(BOOL(10), BOOL(8), &c, lh);
        wr_cell(cp, c);
        res = r ? 0x100 : 0;
        break;
    }
    case 0x40: res = (uint32_t)LLastClick(lh); break;
    case 0x44: {                                        /* LNew */
        Rect rv, db;
        uint32_t rva = rd32(b + 22), dba = rd32(b + 18);
        if (!arg_ptr(t, rva, 8) || !arg_ptr(t, dba, 8))
            return;
        get_rect(rva, &rv);
        get_rect(dba, &db);
        res = LNew(&rv, &db, rd_cell(b + 14), I16(12), rd32(b + 8), BOOL(6), BOOL(4), BOOL(2), BOOL(0));
        break;
    }
    case 0x4C: {                                        /* LRect */
        uint32_t ra = rd32(b + 8);
        if (!arg_ptr(t, ra, 8))
            return;
        Rect r;
        LRect(&r, rd_cell(b + 4), lh);
        put_rect(ra, &r);
        break;
    }
    case 0x50: LScroll(I16(6), I16(4), lh); break;
    case 0x54: {                                        /* LSearch */
        uint32_t cp = rd32(b + 4), proc = rd32(b + 8), d = rd32(b + 14);
        int16_t n = I16(12);
        if (!arg_ptr(t, cp, 4) || (n > 0 && !arg_ptr(t, d, (uint32_t)n)))
            return;
        Cell c = rd_cell(cp);
        bool r = LSearch(d, n, proc, &c, lh);
        wr_cell(cp, c);
        res = r ? 0x100 : 0;
        break;
    }
    case 0x5C: LSetSelect(BOOL(8), rd_cell(b + 4), lh); break;
    case 0x60: LSize(I16(6), I16(4), lh); break;
    case 0x64: LUpdate(rd32(b + 4), lh); break;
    }
    #undef I16
    #undef BOOL
    if (t->failed)
        return;
    t->sp = b + st->argbytes;
    if (st->resbytes == 2) wr16(t->sp, (uint16_t)res);
    if (st->resbytes == 4) wr32(t->sp, res);
}

static void sp_Pack3(struct trapctx *t)
{
    ARGS;
    struct mac68k_app *app = t->app;
    unsigned sel = rd16(sp);
    const struct seltrap *st = sel_args(t, sp, 0xA9EA, sel, "Pack3 (Standard File)");
    if (!st)
        return;
    uint32_t b = sp + 2;
    bool put = sel == 1 || sel == 3 || sel == 5 || sel == 7;
    bool sfnew = sel >= 5;                              /* StandardFileReply, not SFReply */
    uint32_t prompt = 0, name = 0, reply = 0, filter = 0, types = 0, your_data = 0;
    int ntypes = -1;
    switch (sel) {
    case 1: prompt = rd32(b + 12), name = rd32(b + 8), reply = rd32(b); break;
    case 2: prompt = rd32(b + 18), filter = rd32(b + 14), ntypes = (int16_t)rd16(b + 12),
            types = rd32(b + 8), reply = rd32(b); break;
    case 3: prompt = rd32(b + 18), name = rd32(b + 14), reply = rd32(b + 6); break;
    case 4: prompt = rd32(b + 24), filter = rd32(b + 20), ntypes = (int16_t)rd16(b + 18),
            types = rd32(b + 14), reply = rd32(b + 6); break;
    case 5: prompt = rd32(b + 8), name = rd32(b + 4), reply = rd32(b); break;
    case 6: filter = rd32(b + 10), ntypes = (int16_t)rd16(b + 8), types = rd32(b + 4), reply = rd32(b); break;
    case 7: prompt = rd32(b + 34), name = rd32(b + 30), reply = rd32(b + 26); break;
    case 8: filter = rd32(b + 36), ntypes = (int16_t)rd16(b + 34), types = rd32(b + 30),
            reply = rd32(b + 26), your_data = rd32(b); break;
    }
    uint8_t pr[256], nm[64];
    const uint8_t *ps = arg_pstr(t, prompt), *ns = arg_pstr(t, name);
    if (!arg_ptr(t, reply, sfnew ? 88 : 74) || t->failed)
        return;
    copy_pstr(pr, ps, 255);
    copy_pstr(nm, ns, 63);
    uint32_t tl[64];
    if (ntypes > 64)
        ntypes = 64;
    if (ntypes >= 0 && types) {
        if (!arg_ptr(t, types, 4u * (uint32_t)ntypes))
            return;
        for (int i = 0; i < ntypes; i++)
            tl[i] = rd32(types + 4u * (uint32_t)i);
    } else {
        ntypes = -1;
    }
    struct sf_request rq = { put, ps ? pr : NULL, ns ? nm : NULL, ntypes, tl, NULL, NULL };
    struct sf_filter f = { app, filter, 0, your_data, sel == 8 };
    if (filter && !put) {
        f.pb = NewPtrClear(108 + 64);
        if (f.pb) {
            rq.hide = sf_hide;
            rq.ctx = &f;
        }
    }
    POP(2 + st->argbytes);
    static struct sf_reply out;
    sf_run(&app->fm, &rq, &out);
    if (f.pb)
        DisposePtr(f.pb);

    int16_t vref = 0;
    int32_t par = 0;
    uint8_t fname[64] = { 0 };
    if (out.good) {
        OSErr e = fm_path_spec(out.path, &vref, &par, fname);
        if (e && !(e == fnfErr && put))         /* a Save's file needn't be there yet */
            out.good = false;
    }
    if (out.good) {
        wr16(LM_SFSaveDisk, (uint16_t)-vref);
        wr32(LM_CurDirStore, (uint32_t)par);
    }
    if (sfnew) {
        memset(G(reply), 0, 88);
        wr8(reply, out.good);
        wr8(reply + 1, out.replacing);
        wr32(reply + 2, out.type);
        wr16(reply + 6, (uint16_t)vref);
        wr32(reply + 8, (uint32_t)par);
        memcpy(G(reply + 12), fname, 64);
        wr16(reply + 76, 0);                            /* sfScript: smSystemScript would be -1; Roman */
        wr16(reply + 78, out.flags);
    } else {
        memset(G(reply), 0, 74);
        wr8(reply, out.good);
        wr32(reply + 2, out.type);
        if (out.good)
            wr16(reply + 6, (uint16_t)fm_open_wd(&app->fm, vref, par));
        copy_pstr(G(reply + 10), fname, 63);
    }
}

/* ---- the Segment Loader ---- */
static bool load_segment(struct mac68k_app *app, int16_t seg)
{
    if (seg < 1 || seg >= MAC68K_MAXSEG) {
        end_app(app, "it asked for code segment %d, which can't be", seg);
        return false;
    }
    if (app->seg[seg])
        return true;
    int16_t cur = CurResFile();
    UseResFile(app->resfile);
    Handle h = Get1Resource(FOUR_CC('C', 'O', 'D', 'E'), seg);
    UseResFile(cur);
    if (!h || !deref(h) || GetHandleSize(h) < 4) {
        end_app(app, "its code segment %d (CODE %d) is missing", seg, seg);
        return false;
    }
    HLock(h);
    HNoPurge(h);
    uint32_t code = deref(h);
    uint16_t first = rd16(code), count = rd16(code + 2);
    if (first == 0xffff) {
        end_app(app, "its code is in the 32-bit (\"far model\") segment format, which Ninefold doesn't load yet");
        return false;
    }
    if ((uint32_t)first + 8u * count > app->jt_size) {
        end_app(app, "its CODE %d names jump table entries that don't exist", seg);
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t e = app->jt + first + 8 * i;
        if (rd16(e + 2) != 0x3F3C)      /* already loaded, or not ours */
            continue;
        uint16_t off = rd16(e);
        wr16(e, (uint16_t)seg);
        wr16(e + 2, 0x4EF9);            /* JMP (xxx).L */
        wr32(e + 4, code + 4 + off);
    }
    app->seg[seg] = h;
    return true;
}

/* _LoadSeg runs from an unloaded jump table entry (MOVE.W #seg,-(SP);
 * _LoadSeg): load the segment, then go to the entry, now a JMP. */
static void sp_LoadSeg(struct trapctx *t)
{
    ARGS;
    int16_t seg = (int16_t)rd16(sp);
    POP(2);
    struct mac68k_app *app = t->app;
    if (!load_segment(app, seg)) {
        t->failed = true;
        return;
    }
    uint32_t at = app->cpu.insn_pc;
    if (at >= app->jt + 6 && at < app->jt + app->jt_size && (at - app->jt) % 8 == 6)
        app->cpu.pc = at - 4;           /* the entry's JMP */
}

/* ---- Toolbox traps that take registers ---- */
static void set_d0(struct m68k_cpu *c, int32_t err)
{
    c->d[0] = (uint32_t)err;
    c->z = (err & 0xffff) == 0, c->n = (err >> 15) & 1, c->v = c->c = 0;
}

static void mem_result(struct m68k_cpu *c)
{
    OSErr e = MemError();
    wr16(LM_MemErr, (uint16_t)e);
    set_d0(c, e);
}

static bool reg_toolbox(struct mac68k_app *app, uint16_t w)
{
    struct m68k_cpu *c = &app->cpu;
    switch (w) {
    case 0xA9E1: {                                      /* HandToHand: A0 -> A0, D0 */
        Handle h = c->a[0];
        OSErr e = HandToHand(&h);
        c->a[0] = h;
        set_d0(c, e);
        return true;
    }
    case 0xA9E3: {                                      /* PtrToHand: A0 src, D0 size -> A0, D0 */
        Handle h = 0;
        OSErr e = ok_range(c->a[0], c->d[0]) ? PtrToHand(c->a[0], &h, (Size)c->d[0]) : memAdrErr;
        c->a[0] = h;
        set_d0(c, e);
        return true;
    }
    case 0xA9E2: {                                      /* PtrToXHand: A0 src, A1 dst, D0 size */
        Handle h = c->a[1];
        OSErr e = memAdrErr;
        if (ok_range(c->a[0], c->d[0])) {
            SetHandleSize(h, (Size)c->d[0]);
            e = MemError();
            if (!e)
                BlockMove(c->a[0], deref(h), (Size)c->d[0]);
        }
        c->a[0] = h;
        set_d0(c, e);
        return true;
    }
    case 0xA9E4: {                                      /* HandAndHand: A0 src, A1 dst */
        OSErr e = HandAndHand(c->a[0], c->a[1]);
        c->a[0] = c->a[1];
        set_d0(c, e);
        return true;
    }
    case 0xA9EF: {                                      /* PtrAndHand: A0 ptr, A1 handle, D0 size */
        OSErr e = ok_range(c->a[0], c->d[0]) ? PtrAndHand(c->a[0], c->a[1], (Size)c->d[0]) : memAdrErr;
        c->a[0] = c->a[1];
        set_d0(c, e);
        return true;
    }
    case 0xA9C6: {                                      /* SecondsToDate: D0 seconds, A0 record */
        if (!ok_range(c->a[0], 14)) {
            end_app(app, "it passed SecondsToDate an address outside its memory");
            return true;
        }
        DateTimeRec d;
        SecondsToDate(c->d[0], &d);
        const int16_t f[7] = { d.year, d.month, d.day, d.hour, d.minute, d.second, d.dayOfWeek };
        for (int i = 0; i < 7; i++)
            wr16(c->a[0] + 2u * (uint32_t)i, (uint16_t)f[i]);
        return true;
    }
    case 0xA9C7: {                                      /* DateToSeconds: A0 record -> D0 */
        if (!ok_range(c->a[0], 14)) {
            end_app(app, "it passed DateToSeconds an address outside its memory");
            return true;
        }
        DateTimeRec d = { (int16_t)rd16(c->a[0]), (int16_t)rd16(c->a[0] + 2), (int16_t)rd16(c->a[0] + 4),
                          (int16_t)rd16(c->a[0] + 6), (int16_t)rd16(c->a[0] + 8), (int16_t)rd16(c->a[0] + 10), 0 };
        c->d[0] = DateToSeconds(&d);
        return true;
    }
    case 0xA9EE: {                                      /* Pack7: Binary-Decimal Conversion */
        uint16_t sel = pop16(c);
        if (sel == 0) {                                 /* NumToString: D0 number, A0 string */
            if (!ok_range(c->a[0], 12)) {
                end_app(app, "it passed NumToString an address outside its memory");
                return true;
            }
            char buf[16];
            ksnprintf(buf, sizeof buf, "%ld", (long)(int32_t)c->d[0]);
            c2pstr_copy(G(c->a[0]), buf);
            return true;
        }
        if (sel == 1) {                                 /* StringToNum: A0 string -> D0 */
            if (!ok_range(c->a[0], 1) || !ok_range(c->a[0], (uint32_t)rd8(c->a[0]) + 1)) {
                end_app(app, "it passed StringToNum an address outside its memory");
                return true;
            }
            const uint8_t *s = G(c->a[0]);
            int32_t v = 0;
            bool neg = false;
            for (int i = 1; i <= s[0]; i++) {
                if (i == 1 && (s[i] == '-' || s[i] == '+'))
                    neg = s[i] == '-';
                else
                    v = v * 10 + (s[i] - '0');  /* as on the Mac: other characters give odd numbers */
            }
            c->d[0] = (uint32_t)(neg ? -v : v);
            return true;
        }
        if (sel == 2 || sel == 4) {                     /* PStr2Dec, CStr2Dec (s, VAR index, VAR d, VAR validPrefix) */
            uint32_t vp = pop32(c), dp = pop32(c), ip = pop32(c), sp = pop32(c);
            const char *what = sel == 2 ? "PStr2Dec" : "CStr2Dec";
            if (!ok_range(vp, 1) || !ok_range(dp, SANE_DECIMAL_SIZE) || !ok_range(ip, 2) || !ok_range(sp, 1)) {
                end_app(app, "it passed %s an address outside its memory", what);
                return true;
            }
            int len;
            if (sel == 2) {
                len = rd8(sp) + 1;                      /* indexes count from 1, past the length byte */
            } else {
                for (len = 0; ok_range(sp + (uint32_t)len, 1) && rd8(sp + (uint32_t)len) && len < 32767; len++)
                    ;
            }
            if (!ok_range(sp, (uint32_t)len)) {
                end_app(app, "it passed %s a string outside its memory", what);
                return true;
            }
            int index = (int16_t)rd16(ip);
            sane_decimal d;
            bool valid = false;
            if (index >= 0 && index <= len) {
                sane_str2dec(G(sp), len, &index, &d, &valid);
            } else {
                int none = len;
                sane_str2dec(G(sp), len, &none, &d, &valid);
            }
            wr16(ip, (uint16_t)index);
            sane_decimal_write(&d, G(dp));
            wr8(vp, valid ? 1 : 0);
            return true;
        }
        if (sel == 3) {                                 /* Dec2Str(f: DecForm by value, d, VAR s: DecStr) */
            uint32_t sp = pop32(c), dp = pop32(c);
            if (!ok_range(sp, 81) || !ok_range(dp, SANE_DECIMAL_SIZE) || !ok_range(c->a[7], 4)) {
                end_app(app, "it passed Dec2Str an address outside its memory");
                return true;
            }
            sane_decform f;
            sane_decform_read(G(c->a[7]), &f);
            c->a[7] += 4;
            sane_decimal d;
            sane_decimal_read(G(dp), &d);
            char out[81];
            sane_dec2str(&f, &d, out);
            c2pstr_copy(G(sp), out);
            return true;
        }
        end_app(app, "it called Pack7 with selector %d, which Ninefold doesn't have", sel);
        return true;
    }
    case 0xA9EB:                                        /* Pack4: FP68K */
    case 0xA9EC: {                                      /* Pack5: Elems68K */
        bool fp = w == 0xA9EB;
        uint16_t op = rd16(c->a[7]);
        int size[3];
        int n = fp ? sane_fp68k_operands(op, size) : sane_elems68k_operands(op, size);
        if (n < 0) {
            end_app(app, "it called %s with operation %04x, which Ninefold doesn't have", fp ? "FP68K" : "Elems68K", op);
            return true;
        }
        uint8_t *opd[3] = { 0 };
        for (int i = 0; i < n; i++) {
            uint32_t a = rd32(c->a[7] + 2 + 4u * (uint32_t)i);
            if (!ok_range(a, (uint32_t)size[i])) {
                end_app(app, "it passed %s an address outside its memory", fp ? "FP68K" : "Elems68K");
                return true;
            }
            opd[i] = G(a);
        }
        c->a[7] += 2 + 4u * (uint32_t)n;
        if (fp) {
            struct sane_out out;
            sane_fp68k(&app->sane, op, opd, &out);
            if (out.set_ccr) {
                c->x = out.ccr >> 4 & 1, c->n = out.ccr >> 3 & 1, c->z = out.ccr >> 2 & 1;
                c->v = out.ccr >> 1 & 1, c->c = out.ccr & 1;
            }
            if (out.set_d0)
                c->d[0] = (c->d[0] & 0xffff0000u) | out.d0;
        } else {
            sane_elems68k(&app->sane, op, opd);
        }
        return true;
    }
    }
    return false;
}

/* ---- trap addresses: GetTrapAddress and SetTrapAddress ----
 * Every trap has a stub in low memory: a Toolbox trap word with the
 * auto-pop bit (so a JSR to it works like the trap), or an OS trap word
 * and RTS. An application that asks where a trap is gets its stub; a
 * trap Ninefold lacks answers with _Unimplemented's, which is how
 * applications test whether a trap is there. */
static bool tb_have(uint16_t n) { return tb_index[n] || reg_toolbox_known(n); }

static uint32_t trap_address(struct mac68k_app *app, bool toolbox, uint16_t n)
{
    if (toolbox) {
        n &= 0x3ff;
        if (app->patch_tb[n])
            return app->patch_tb[n];
        return MAC68K_TB_STUBS + 2u * (tb_have(n) ? n : 0x09f);
    }
    n &= 0xff;
    if (app->patch_os[n])
        return app->patch_os[n];
    return MAC68K_OS_STUBS + 4u * n;
}

/* Old-style trap numbers (Inside Macintosh II-384): 0-$4F, $54 and $57
 * are OS traps. */
static bool old_style_is_os(uint16_t n) { n &= 0x1ff; return n <= 0x4f || n == 0x54 || n == 0x57; }

/* ---- Operating System traps ---- */
static bool cpu_is_040(void) { return mac68k_current && mac68k_current->cpu.model == M68K_68040; }

static int32_t gestalt(uint32_t sel, uint32_t *resp)
{
    switch (sel) {
    case FOUR_CC('s', 'y', 's', 'v'): *resp = 0x0700; return 0;   /* the calls of System 7.0 */
    /* 68k applications run on a 68040 (0.56), PowerPC ones' 68k glue on a
     * 68020 with a 68882, as before */
    case FOUR_CC('p', 'r', 'o', 'c'): *resp = cpu_is_040() ? 5 : 3; return 0;   /* gestalt68040, gestalt68020 */
    case FOUR_CC('c', 'p', 'u', 't'): *resp = cpu_is_040() ? 4 : 2; return 0;   /* gestaltCPU68040, gestaltCPU68020 */
    case FOUR_CC('f', 'p', 'u', ' '): *resp = cpu_is_040() ? 3 : 2; return 0;   /* gestalt68040FPU, gestalt68882 */
    case FOUR_CC('m', 'm', 'u', ' '): *resp = 0; return 0;        /* no MMU */
    case FOUR_CC('q', 'd', ' ', ' '): *resp = 0x0100; return 0;   /* Color QuickDraw */
    case FOUR_CC('a', 'd', 'd', 'r'): *resp = 5; return 0;        /* 32-bit addressing, capable */
    case FOUR_CC('v', 'm', ' ', ' '): *resp = 0; return 0;
    case FOUR_CC('e', 'v', 'n', 't'): *resp = 1; return 0;        /* gestaltAppleEventsPresent (8j) */
    case FOUR_CC('d', 'r', 'a', 'g'): *resp = 1; return 0;        /* gestaltDragMgrAttr: gestaltDragMgrPresent (0.61) */
    case FOUR_CC('o', 't', 'a', 'n'):                             /* gestaltOpenTpt */
        /* Open Transport and its TCP/IP, present and loaded (Networking
         * with Open Transport: gestaltOpenTpt...Mask 1, 2, 0x10, 0x20) */
        *resp = 0x01 | 0x02 | 0x10 | 0x20;
        return 0;
    case FOUR_CC('o', 't', 'v', 'r'):                             /* gestaltOpenTptVersions */
        *resp = 0x01308000;                     /* a NumVersion: 1.3, final, the book's version */
        return 0;
    case FOUR_CC('t', 'h', 'd', 's'):                             /* gestaltThreadMgrAttr */
        if (!mac68k_current)
            break;
        /* present, exact-match pools; ThreadsLib for PowerPC code. 68k
         * code reaches it through Ninefold's glue (lib68.inc) since 0.59 */
        *resp = 1u << 0 | 1u << 1 | (mac68k_current->ppc ? 1u << 2 : 0);
        return 0;
    /* gestaltSoundAttr: stereo (0), mixing (1), SndPlayDoubleBuffer (10),
     * several channels (11), 16-bit (12); no sound input (Inside
     * Macintosh: Sound, "Gestalt Selector and Response Bits") */
    case FOUR_CC('s', 'n', 'd', ' '): *resp = 1u << 0 | 1u << 1 | 1u << 10 | 1u << 11 | 1u << 12; return 0;
    case FOUR_CC('r', 'a', 'm', ' '):
    case FOUR_CC('l', 'r', 'a', 'm'): *resp = guest_size; return 0;
    }
    *resp = 0;
    return -5551;                                                 /* gestaltUndefSelectorErr */
}

static bool pstr_ok(uint32_t a, uint32_t n) { return ok_range(a, n ? n : 1); }

static void os_trap(struct mac68k_app *app, uint16_t w)
{
    struct m68k_cpu *c = &app->cpu;
    uint16_t n = w & 0xff;
    bool clear = w & 0x200, sys = w & 0x400;
    uint32_t a0 = c->a[0], d0 = c->d[0];
    /* NewPtr, NewHandle, ReallocateHandle with the SYS bit allocate in
     * the system heap, which outlives the program (R3) */
    if (sys && (n == 0x1E || n == 0x22 || n == 0x27)) {
        THz z = GetZone();
        SetZone(SystemZone());
        os_trap(app, (uint16_t)(w & ~0x400));
        SetZone(z);
        return;
    }
    if (n == 0x04 && ok_range(a0, 40) && lib68_control(app, a0))
        return;                                         /* Open Transport, for 68k applications */
    if ((n == 0x00 || n == 0x01 || n == 0x04) && ok_range(a0, 28) && mt_trap(app, w, a0))
        return;                                         /* MacTCP's driver (mactcp.inc) */
    if (fm_is_call(w)) {
        if (!ok_range(a0, 2)) {
            end_app(app, "it called the File Manager with a parameter block outside its memory");
            return;
        }
        set_d0(c, fm_call(&app->fm, w, a0, (uint16_t)d0));
        return;
    }
    switch (n) {
    case 0x1E: c->a[0] = clear ? NewPtrClear((Size)d0) : NewPtr((Size)d0); mem_result(c); return;
    case 0x1F: DisposePtr(a0); mem_result(c); return;
    case 0x20: SetPtrSize(a0, (Size)d0); mem_result(c); return;
    case 0x21: { Size s = GetPtrSize(a0); OSErr e = MemError(); wr16(LM_MemErr, (uint16_t)e);
                 set_d0(c, e ? e : s); return; }
    case 0x22: c->a[0] = clear ? NewHandleClear((Size)d0) : NewHandle((Size)d0); mem_result(c); return;
    case 0x23: DisposeHandle(a0); mem_result(c); return;
    case 0x24: SetHandleSize(a0, (Size)d0); mem_result(c); return;
    case 0x25: { Size s = GetHandleSize(a0); OSErr e = MemError(); wr16(LM_MemErr, (uint16_t)e);
                 set_d0(c, e ? e : s); return; }
    case 0x26: c->a[0] = HandleZone(a0); mem_result(c); return;
    case 0x27: ReallocateHandle(a0, (Size)d0); mem_result(c); return;
    case 0x28: c->a[0] = RecoverHandle(a0); wr16(LM_MemErr, (uint16_t)MemError()); return;
    case 0x29: HLock(a0); mem_result(c); return;
    case 0x2A: HUnlock(a0); mem_result(c); return;
    case 0x2B: EmptyHandle(a0); mem_result(c); return;
    case 0x49: HPurge(a0); mem_result(c); return;
    case 0x4A: HNoPurge(a0); mem_result(c); return;
    case 0x64: MoveHHi(a0); mem_result(c); return;
    case 0x67: HSetRBit(a0); mem_result(c); return;
    case 0x68: HClrRBit(a0); mem_result(c); return;
    case 0x69: { uint8_t s = HGetState(a0); OSErr e = MemError(); set_d0(c, e ? e : s); return; }
    case 0x6A: HSetState(a0, (uint8_t)d0); mem_result(c); return;
    case 0x66: c->a[0] = NewEmptyHandle(); mem_result(c); return;
    case 0x36: MoreMasters(); mem_result(c); return;
    case 0x1B:                                          /* SetZone: A0 a zone */
        if (zone_is(a0)) {
            SetZone(a0);
            wr32(LM_TheZone, a0);
            set_d0(c, 0);
        } else {
            set_d0(c, memAZErr);
        }
        wr16(LM_MemErr, (uint16_t)c->d[0]);
        return;
    case 0x2C: case 0x2D: case 0x63: case 0x40: case 0x4B:
        set_d0(c, 0);                                   /* its heap is already as big as it gets */
        return;
    case 0x2E:                                          /* BlockMove: A0 src, A1 dst, D0 count */
        if ((int32_t)d0 > 0) {
            if (!ok_range(a0, d0) || !ok_range(c->a[1], d0)) {
                end_app(app, "it called BlockMove with an address outside its memory");
                return;
            }
            memmove(G(c->a[1]), G(a0), d0);
        }
        set_d0(c, 0);
        return;
    case 0x1A: c->a[0] = GetZone(); set_d0(c, 0); return;
    case 0x1C: c->d[0] = (uint32_t)FreeMem(); return;
    case 0x1D: { Size grow; c->d[0] = (uint32_t)MaxMem(&grow); c->a[0] = (uint32_t)grow; return; }
    case 0x61: c->d[0] = (uint32_t)MaxBlock(); return;
    case 0x62: c->d[0] = (uint32_t)FreeMem(); c->a[0] = (uint32_t)MaxBlock(); return;
    case 0x4C: c->d[0] = (uint32_t)CompactMem((Size)d0); return;
    case 0x4D: PurgeMem((Size)d0); mem_result(c); return;
    case 0x65: c->d[0] = c->a[7] - app->world; return;            /* StackSpace */
    case 0x55: return;                                  /* StripAddress: 32-bit clean, D0 as it is */
    case 0x2F: set_d0(c, PostEvent((int16_t)a0, d0)); return;
    case 0x32: FlushEvents((uint16_t)d0, (uint16_t)(d0 >> 16)); set_d0(c, 0); return;
    case 0x30:                                          /* OSEventAvail / GetOSEvent: D0 mask, A0 event */
    case 0x31: {
        if (!ok_range(a0, 16)) {
            end_app(app, "it asked for an event with an address outside its memory");
            return;
        }
        EventRecord e;
        uint16_t mask = (uint16_t)d0 & (uint16_t)~(1u << updateEvt | 1u << activateEvt);
        bool got = n == 0x30 ? EventAvail(mask, &e) : GetNextEvent(mask, &e);
        put_evt(a0, &e);
        set_d0(c, got ? 0 : -1);
        return;
    }
    case 0x39:                                          /* ReadDateTime: A0 -> seconds */
        if (ok_range(a0, 4))
            wr32(a0, now_secs());
        set_d0(c, 0);
        return;
    case 0x3A:                                          /* SetDateTime: D0 seconds */
        SetDateTime(c->d[0]);
        set_d0(c, 0);
        return;
    case 0x3B: {                                        /* Delay: A0 ticks -> D0 final ticks */
        uint32_t end = TickCount() + a0;
        while (TickCount() < end && !app->done) {
            EventRecord e;
            WaitNextEvent(0, &e, end - TickCount(), 0);
        }
        c->d[0] = TickCount();
        return;
    }
    case 0x3C: {                                        /* CmpString: A0, A1, D0 = len1 << 16 | len2 */
        uint32_t l1 = d0 >> 16, l2 = d0 & 0xffff;
        if (!pstr_ok(a0, l1) || !pstr_ok(c->a[1], l2)) {
            end_app(app, "it compared strings outside its memory");
            return;
        }
        bool same = l1 == l2;
        for (uint32_t i = 0; same && i < l1; i++) {
            uint8_t x = rd8(a0 + i), y = rd8(c->a[1] + i);
            if (!(w & 0x400) && x >= 'a' && x <= 'z')   /* without CASE: case doesn't matter */
                x -= 32;
            if (!(w & 0x400) && y >= 'a' && y <= 'z')
                y -= 32;
            same = x == y;
        }
        set_d0(c, same ? 0 : 1);
        return;
    }
    case 0x54:                                          /* UprString: A0 chars, D0 length */
        if (!pstr_ok(a0, d0 & 0xffff)) {
            end_app(app, "it called UprString with an address outside its memory");
            return;
        }
        for (uint32_t i = 0; i < (d0 & 0xffff); i++)
            if (rd8(a0 + i) >= 'a' && rd8(a0 + i) <= 'z')
                wr8(a0 + i, rd8(a0 + i) - 32);
        return;
    case 0x46: {                                        /* GetTrapAddress, N- forms */
        bool toolbox = (w & 0x200) ? (w & 0x400) != 0 : !old_style_is_os((uint16_t)d0);
        c->a[0] = trap_address(app, toolbox, (uint16_t)d0);
        set_d0(c, 0);
        return;
    }
    case 0x47: {                                        /* SetTrapAddress: A0 address, D0 trap */
        bool toolbox = (w & 0x200) ? (w & 0x400) != 0 : !old_style_is_os((uint16_t)d0);
        uint16_t num = toolbox ? (uint16_t)(d0 & 0x3ff) : (uint16_t)(d0 & 0xff);
        uint32_t stub = toolbox ? MAC68K_TB_STUBS + 2u * num : MAC68K_OS_STUBS + 4u * num;
        uint32_t *slot = toolbox ? &app->patch_tb[num] : &app->patch_os[num];
        *slot = a0 == stub ? 0 : a0;
        say("mac68k: the application put its own routine at %08x in place of trap %s $%03x", a0,
            toolbox ? "Toolbox" : "OS", num);
        set_d0(c, 0);
        return;
    }
    case 0x90:                                          /* SysEnvirons: D0 version, A0 record */
        if (!ok_range(a0, 16)) {
            end_app(app, "it called SysEnvirons with an address outside its memory");
            return;
        }
        wr16(a0, 2);                                    /* environsVersion */
        wr16(a0 + 2, 6);                                /* machineType: envMacII, a 68020 Mac */
        wr16(a0 + 4, 0x0700);                           /* systemVersion */
        wr16(a0 + 6, app->cpu.model == M68K_68040 ? 5 : 3);    /* processor: env68040 or env68020 */
        wr8(a0 + 8, 1);                                 /* hasFPU: a 68881/68882 */
        wr8(a0 + 9, 1);                                 /* hasColorQD */
        wr16(a0 + 10, 0);                               /* keyBoardType: unknown */
        wr16(a0 + 12, 0);                               /* atDrvrVersNum: no AppleTalk */
        wr16(a0 + 14, 0);                               /* sysVRefNum */
        set_d0(c, 0);
        return;
    case 0xAD:                                          /* Gestalt: D0 selector -> A0 response */
        if ((w & 0x600) == 0) {
            uint32_t r;
            set_d0(c, gestalt(d0, &r));
            c->a[0] = r;
            return;
        }
        break;
    case 0x93: os_microseconds(c); return;              /* Microseconds: A0 high, D0 low */
    case 0x58: case 0x59: case 0x5A:                    /* InsTime/InsXTime, RmvTime, PrimeTime */
    case 0x33: case 0x34:                               /* VInstall, VRemove */
        os_timemgr(app, w);
        return;
    case 0x5E: case 0x5F:                               /* NMInstall, NMRemove */
        os_notify(app, w);
        return;
    case 0x98: set_d0(c, 0); return;                    /* HWPriv: caches, nothing to do */
    case 0xBD: set_d0(c, 0); return;                    /* FlushCodeCache: no cache to flush */
    }
    const char *name = NULL;
    for (unsigned i = 0; i < sizeof os_names / sizeof os_names[0]; i++)
        if (os_names[i].word == n)
            name = os_names[i].name;
    if (name)
        end_app(app, "it called _%s ($%04X), which Ninefold doesn't have yet", name, w);
    else
        end_app(app, "it called the unknown trap $%04X", w);
}

/* ---- dispatching ---- */
static bool reg_toolbox_known(uint16_t n)
{
    for (unsigned i = 0; i < sizeof reg_names / sizeof reg_names[0]; i++)
        if ((reg_names[i].word & 0x3ff) == n)
            return true;
    return false;
}

static void toolbox_trap(struct mac68k_app *app, uint16_t w)
{
    struct m68k_cpu *c = &app->cpu;
    uint16_t n = w & 0x3ff;
    uint32_t ret = c->insn_pc + 2;
    bool from_stub = c->insn_pc >= MAC68K_TB_STUBS && c->insn_pc < MAC68K_TB_STUBS + 2048;
    if (w & 0x400)
        ret = pop32(c);                 /* auto-pop: called through glue (or our stub) */
    if (app->patch_tb[n] && !from_stub) {
        push32(c, ret);
        c->pc = app->patch_tb[n];
        return;
    }
    c->pc = ret;
    uint16_t word = (uint16_t)(0xA800 | n);
    if (word == 0xAAFE) {               /* _MixedModeMagic: a routine descriptor (9c) */
        mixed_mode(app);
        return;
    }
    if (reg_toolbox(app, word))
        return;
    const struct tbtrap *tt = tb_index[n];
    if (!tt) {
        const char *name = NULL;
        for (unsigned i = 0; i < sizeof missing_names / sizeof missing_names[0]; i++)
            if (missing_names[i].word == word)
                name = missing_names[i].name;
        if (name)
            end_app(app, "it called %s ($%04X), which Ninefold doesn't have yet", name, word);
        else
            end_app(app, "it called the Toolbox trap $%04X, which Ninefold doesn't have yet", word);
        return;
    }
    if (!ok_range(c->a[7], (uint32_t)tt->argbytes + tt->resbytes)) {
        end_app(app, "its stack pointer is outside its memory");
        return;
    }
    struct trapctx t = { app, c->a[7], word, false };
    tt->fn(&t);
    if (!t.failed)
        c->a[7] = t.sp;
}

void mac68k_sync(struct mac68k_app *app)
{
    wr32(LM_Ticks, TickCount());
    wr32(LM_Time, now_secs());
    wr32(LM_CurrentA5, app->a5);
    wr32(LM_CurStackBase, app->stack_top);
    wr32(LM_ApplLimit, app->world);
    wr32(LM_HeapEnd, app->world);
    wr32(LM_ApplZone, ApplicationZone());
    wr32(LM_TheZone, GetZone());
    wr16(LM_CurApRefNum, (uint16_t)app->resfile);
    wr32(0x8FC, MAC68K_IODONE);         /* JIODone */
    memcpy(G(LM_CurApName), app->name, 32);
    wr16(LM_CurJTOffset, 32);
    wr16(LM_MBarHeight, (uint16_t)(app->mbar_hidden ? 0 : GetMBarHeight()));
    wr32(LM_WindowList, wm_my_first_window());
    cqd_sync(app);
    wr16(LM_MemErr, (uint16_t)MemError());
    wr16(LM_ResErr, (uint16_t)ResError());
    wr32(LM_AppParmHandle, app->app_parms);
    wr16(LM_CurMap, (uint16_t)CurResFile());
    Point m = em_mouse();                       /* global; the Toolbox has no separate raw one */
    for (uint32_t at = LM_MTemp; at <= LM_Mouse; at += 4) {
        wr16(at, (uint16_t)m.v);
        wr16(at + 2, (uint16_t)m.h);
    }
    wr8(LM_MBState, em_button() ? 0x00 : 0x80);    /* bit 7 set while the button is up */
    wr8(LM_CPUFlag, app->cpu.model == M68K_68040 ? 4 : 2);  /* 4: a 68040, 2: a 68020 */
    if (app->qd_port_var)
        wr32(app->qd_port_var, qd_port());
}

static void sync_static(void)
{
    wr32(LM_MemTop, guest_size);
    wr16(LM_ROM85, 0x3fff);             /* a 128K ROM or later, with Color QuickDraw */
    wr32(LM_SysZone, SystemZone());
    wr32(LM_ApplZone, ApplicationZone());
    wr32(LM_TheZone, GetZone());
    wr32(LM_DoubleTime, GetDblTime());
    wr32(LM_CaretTime, GetCaretTime());
    wr32(LM_Lo3Bytes, 0x00ffffff);
    wr32(LM_OneOne, 0x00010001);
    wr32(LM_MinusOne, 0xffffffff);
    PixMapHandle pm = qd_screen_pixmap();
    wr32(LM_ScrnBase, pm && deref(pm) ? rd32(deref(pm)) : 0);
}

static const char *vector_name(int v)
{
    switch (v) {
    case M68K_VEC_BUS_ERROR: return "a bus error";
    case M68K_VEC_ADDRESS_ERROR: return "an address error";
    case M68K_VEC_ILLEGAL: return "an illegal instruction";
    case M68K_VEC_ZERO_DIVIDE: return "a division by zero";
    case M68K_VEC_CHK: return "a failed range check (CHK)";
    case M68K_VEC_TRAPV: return "an overflow check (TRAPV)";
    case M68K_VEC_PRIVILEGE: return "a privilege violation";
    case M68K_VEC_TRACE: return "a trace exception";
    case M68K_VEC_LINE_F: return "a line-F instruction its 68882 doesn't have (a 68040 or MMU instruction?)";
    case M68K_VEC_FORMAT: return "a format error";
    }
    return "an exception";
}

static bool on_exception(struct m68k_cpu *c, int vector)
{
    struct mac68k_app *app = (struct mac68k_app *)c;
    if (vector == M68K_VEC_LINE_A) {
        uint16_t w = c->ir;
        uint32_t faults = guest_faults, refused = mm_bad_calls;
        app->traps++;
        mac68k_current = app;
        if (mac68k_hooks.trap)
            mac68k_hooks.trap(app, w);
        bool hid = rd16(LM_MBarHeight) == 0;
        if (hid != app->mbar_hidden) {  /* it set MBarHeight: 0 hides the menu bar (full-screen programs) */
            app->mbar_hidden = hid;
            mm_hide_bar(hid);
        }
        if (c->insn_pc == MAC68K_THREAD_END) {
            c->pc = c->insn_pc + 2;
            m68k_thread_returned(app);  /* a thread's entry routine returned */
        } else if (w & 0x0800)
            toolbox_trap(app, w);
        else {
            c->pc = c->insn_pc + 2;
            if (app->patch_os[w & 0xff] && !(c->insn_pc >= MAC68K_OS_STUBS && c->insn_pc < MAC68K_OS_STUBS + 1024)) {
                push32(c, c->pc);
                c->pc = app->patch_os[w & 0xff];
            } else {
                os_trap(app, w);
            }
        }
        mac68k_current = app;
        /* R3: an address the Toolbox was given that is outside the
         * guest's memory ends the program (on a Mac it would have crashed
         * the machine); a handle or pointer the Memory Manager refused is
         * only reported, as Mac programs often got away with those. */
        if (guest_faults != faults)
            end_app(app, "it gave the Toolbox an address outside its memory ($%08X, in trap $%04X)",
                    guest_fault_addr, w);
        if (mm_bad_calls != refused && !app->bad_reported) {
            app->bad_reported = true;
            say("%.*s: the Memory Manager refused $%08X, which is not a handle or pointer (trap $%04X)",
                app->name[0], (const char *)app->name + 1, mm_bad_addr, w);
        }
        if (app->timers && !app->done)
            tm_poll(app);               /* a trap may have waited: tasks due meanwhile run now */
        if (app->nm && !app->done)
            nm_poll(app);               /* Notification Manager responses */
        if (!app->done)
            mac68k_sync(app);
        return true;
    }
    /* the Mac would show a system error here; the Mac's ID is the vector's
     * number, less one, for vectors 2-11 */
    int id = vector >= 2 && vector <= 11 ? vector - 1 : vector >= 32 && vector < 48 ? 0 : 11;
    if (vector >= M68K_VEC_TRAP && vector < M68K_VEC_TRAP + 16)
        end_app(app, "it ran TRAP #%d, which Ninefold has no handler for", vector - M68K_VEC_TRAP);
    else if (vector == M68K_VEC_BUS_ERROR)
        end_app(app, "it used memory that isn't there (address $%08X, at $%08X; system error 1)",
                c->ex.fault_addr, c->insn_pc);
    else if (vector == M68K_VEC_ILLEGAL)
        end_app(app, "it ran an instruction the processor doesn't know ($%04X at $%08X; system error 3)",
                c->ir, c->insn_pc);
    else
        end_app(app, "of %s at $%08X (system error %d)", vector_name(vector), c->insn_pc, id);
    return true;
}

/* ---- the memory the CPU sees: guest memory, nothing else ---- */
static uint8_t bus_r8(void *ctx, uint32_t a)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size)
        m68k_bus_error(c, a, false);
    return guest_mem[a];
}
static uint16_t bus_r16(void *ctx, uint32_t a)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size - 1)
        m68k_bus_error(c, a, false);
    return rd16(a);
}
static uint32_t bus_r32(void *ctx, uint32_t a)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size - 3)
        m68k_bus_error(c, a, false);
    return rd32(a);
}
static void bus_w8(void *ctx, uint32_t a, uint8_t v)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size)
        m68k_bus_error(c, a, true);
    guest_mem[a] = v;
    JIT68_WRITTEN(a, 1);
}
static void bus_w16(void *ctx, uint32_t a, uint16_t v)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size - 1)
        m68k_bus_error(c, a, true);
    wr16(a, v);
    JIT68_WRITTEN(a, 2);
}
static void bus_w32(void *ctx, uint32_t a, uint32_t v)
{
    struct m68k_cpu *c = ctx;
    if (a >= guest_size - 3)
        m68k_bus_error(c, a, true);
    wr32(a, v);
    JIT68_WRITTEN(a, 4);
}

/* ---- loading and running ---- */
static void make_stubs(void)
{
    static bool made;
    if (made)
        return;
    made = true;
    for (unsigned i = 0; i < sizeof tb_traps / sizeof tb_traps[0]; i++)
        tb_index[tb_traps[i].num] = &tb_traps[i];
    for (uint16_t n = 0; n < 1024; n++)
        wr16(MAC68K_TB_STUBS + 2u * n, (uint16_t)(0xA800 | 0x400 | n));
    for (uint16_t n = 0; n < 256; n++) {
        wr16(MAC68K_OS_STUBS + 4u * n, (uint16_t)(0xA000 | n));
        wr16(MAC68K_OS_STUBS + 4u * n + 2, 0x4E75);
    }
    wr16(MAC68K_RETURN, 0x4E71);        /* never run: callbacks stop when they get here */
    wr16(MAC68K_EXIT, 0xA9F4);          /* _ExitToShell */
    wr16(MAC68K_THREAD_END, 0xA0FF);    /* caught by its address (on_exception), never dispatched */
    for (uint32_t a = MAC68K_PPC_IMPORT; a <= MAC68K_PPC_THREAD_END; a += 4)
        wr32(a, 0x44000002);            /* sc: InterfaceLib, the end of a callback, of main, of a thread */
    /* FUNCTION filter(d, VAR event, VAR item): BOOLEAN; FALSE: ModalDialog
     * handles the event itself (Return, Escape, Command-period included). */
    static const uint16_t std_filter[] = { 0x205F,          /* MOVE.L (SP)+,A0   the return address */
                                           0x4FEF, 0x000C,  /* LEA 12(SP),SP     the parameters */
                                           0x4257,          /* CLR.W (SP)        FALSE */
                                           0x4ED0 };        /* JMP (A0) */
    for (unsigned i = 0; i < sizeof std_filter / sizeof std_filter[0]; i++)
        wr16(MAC68K_STDFILTER + 2u * i, std_filter[i]);
    wr16(MAC68K_IODONE, 0x4E75);        /* RTS: back to whoever called the driver */
    mm_hooks.res_names = da_res_names;  /* AppendResMenu(m, 'DRVR'): the accessories' files too */
}

bool mac68k_is_app(int16_t resfile)
{
    int16_t cur = CurResFile();
    UseResFile(resfile);
    bool load = true;
    SetResLoad(false);
    Handle h = Get1Resource(FOUR_CC('C', 'O', 'D', 'E'), 0);
    SetResLoad(load);
    UseResFile(cur);
    return h != 0;
}

uint32_t mac68k_world_size(int16_t resfile)
{
    int16_t cur = CurResFile();
    UseResFile(resfile);
    Handle h0 = Get1Resource(FOUR_CC('C', 'O', 'D', 'E'), 0);
    UseResFile(cur);
    if (!h0 || !deref(h0) || GetHandleSize(h0) < 16)
        return 0;
    uint32_t above = rd32(deref(h0)), below = rd32(deref(h0) + 4);
    ReleaseResource(h0);                            /* it loads again into its own heap */
    if (above > (4u << 20) || below > (16u << 20))
        return 0;
    return MAC68K_STACK + above + below + 1024;     /* and its block header, rounding */
}

int mac68k_load(struct mac68k_app *app, int16_t resfile, const char *name, char *why, int cap)
{
    memset(app, 0, sizeof *app);
    fm_proc_init(&app->fm, NULL);
    make_stubs();
    wm_set_defs(&window_defs);
    cm_set_defs(&window_defs);
    mm_set_defs(&menu_defs);
    app->resfile = resfile;
    size_t nl = strlen(name);
    if (nl > 31)
        nl = 31;
    app->name[0] = (uint8_t)nl;
    memcpy(app->name + 1, name, nl);

    int16_t cur = CurResFile();
    UseResFile(resfile);
    Handle h0 = Get1Resource(FOUR_CC('C', 'O', 'D', 'E'), 0);
    UseResFile(cur);
    if (!h0 || !deref(h0) || GetHandleSize(h0) < 16) {
        ksnprintf(why, (size_t)cap, "it has no jump table (CODE 0)");
        return -1;
    }
    uint32_t c0 = deref(h0);
    uint32_t above = rd32(c0), below = rd32(c0 + 4), jt_size = rd32(c0 + 8), jt_off = rd32(c0 + 12);
    if (jt_off != 32 || above < 32 + jt_size || jt_size > (uint32_t)GetHandleSize(h0) - 16 ||
        above > (4u << 20) || below > (16u << 20)) {
        ksnprintf(why, (size_t)cap, "its jump table (CODE 0) is not one Ninefold can read");
        return -1;
    }
    if (jt_size < 8 || rd16(c0 + 16 + 2) != 0x3F3C || rd16(c0 + 16 + 6) != 0xA9F0) {
        ksnprintf(why, (size_t)cap, "its jump table is in a format Ninefold doesn't load yet");
        return -1;
    }
    app->world = NewPtrClear((Size)(MAC68K_STACK + below + above));
    if (!app->world) {
        ksnprintf(why, (size_t)cap, "there is not enough memory");
        return -1;
    }
    app->stack_top = app->world + MAC68K_STACK;
    app->a5 = app->stack_top + below;
    app->jt = app->a5 + 32;
    app->jt_size = jt_size;
    memcpy(G(app->jt), G(c0 + 16), jt_size);
    ReleaseResource(h0);

    static const struct m68k_bus bus_template = { 0, bus_r8, bus_r16, bus_r32, bus_w8, bus_w16, bus_w32 };
    struct m68k_bus bus = bus_template;
    bus.ctx = &app->cpu;
    m68k_init(&app->cpu, M68K_68040, &bus);    /* a 68040, as in a Quadra (0.56): its instructions and FPU */
    app->cpu.has_fpu = true;
    app->cpu.on_exception = on_exception;
    app->cpu.vbr = 0;
    /* supervisor state with interrupts open, as Mac applications ran */
    app->cpu.a[7] = app->stack_top;
    m68k_set_sr(&app->cpu, M68K_SR_S);
    app->cpu.a[7] = app->stack_top;
    push32(&app->cpu, MAC68K_EXIT);     /* if the first routine returns, the application quits */
    app->cpu.a[5] = app->a5;
    app->cpu.pc = app->jt + 2;          /* the first entry: MOVE.W #seg,-(SP); _LoadSeg */
    sync_static();
    mac68k_sync(app);
    app->ae_aware = ae_aware(resfile);
    ae_post_core(app, kAEOpenApplication, NULL, 0);   /* its first event, if it takes Apple events */
    return 0;
}

bool mac68k_run(struct mac68k_app *app, uint64_t budget)
{
    if (app->ppc)
        return ppc_run_app(app, budget);
    struct m68k_cpu *c = &app->cpu;
    uint64_t start = c->instructions;
    mac68k_current = app;
    struct m68k_jit *j = jit68_get();
    if (j)
        m68k_jit_changed(j);            /* other programs and the Toolbox ran since */
    while (!app->done) {
        if (j)
            m68k_jit_run(j, c, 4096, 0);
        else
            for (int i = 0; i < 4096 && !app->done; i++)
                m68k_step(c);
        if (app->done)
            break;
        wr32(LM_Ticks, TickCount());
        if (app->tcp)
            mt_poll(app, false);                        /* MacTCP's asynchronous calls and ASRs */
        if (app->ot)
            ot_deliver(app, false);                     /* Open Transport's notifiers */
        if (app->timers)
            tm_poll(app);                               /* Time Manager and VBL tasks */
        if (app->nm)
            nm_poll(app);                               /* Notification Manager responses */
        if (c->halted)
            end_app(app, "of a double fault (an exception while taking another)");
        else if (c->stopped)
            end_app(app, "it stopped the processor (STOP), and nothing will wake it");
        if (!budget && !app->done && mac68k_hooks.breathe && mac68k_hooks.breathe() && j)
            m68k_jit_changed(j);
        if (budget && c->instructions - start >= budget)
            break;
    }
    return !app->done;
}

void mac68k_files(struct mac68k_app *app, const char *home, const char *doc)
{
    fm_proc_init(&app->fm, home);
    if (app->app_parms)
        DisposeHandle(app->app_parms);
    /* AppParmHandle (Inside Macintosh II-57): message, count, then for
     * each file vRefNum (a working directory), fType, versNum, fName
     * (padded to an even length) */
    app->app_parms = NewHandleClear(4);
    if (doc && app->ae_aware) {                         /* Open Documents in place of Open Application */
        uint8_t spec[1][70];
        if (spec_of(doc, spec[0])) {
            ae_drop_all(app);
            ae_post_core(app, kAEOpenDocuments, spec, 1);
        }
    }
    if (!app->app_parms || !doc)
        return;
    int16_t vref;
    int32_t par;
    uint8_t name[64];
    struct vfs_dirent d;
    if (fm_path_spec(doc, &vref, &par, name) || vfs_stat(doc, &d) || d.dir)
        return;
    uint32_t len = 4 + 8 + (((uint32_t)name[0] + 2) & ~1u);
    SetHandleSize(app->app_parms, (Size)len);
    if (MemError())
        return;
    uint32_t h = deref(app->app_parms);
    wr16(h, 0);                                         /* appOpen */
    wr16(h + 2, 1);
    wr16(h + 4, (uint16_t)fm_open_wd(&app->fm, vref, par));
    wr32(h + 6, d.type);
    wr16(h + 10, 0);
    memcpy(G(h + 12), name, (size_t)name[0] + 1);
}

void mac68k_unload(struct mac68k_app *app)
{
    if (app->mbar_hidden)               /* it quit with the menu bar hidden */
        mm_hide_bar(false);
    for (int i = 0; i < MAC68K_MAXSEG; i++)
        if (app->seg[i]) {
            HUnlock(app->seg[i]);
            ReleaseResource(app->seg[i]);
            app->seg[i] = 0;
        }
    for (int i = 0; i < MAC68K_MAXRES; i++)
        if (app->res_opened[i]) {
            CloseResFile(app->res_opened[i]);
            app->res_opened[i] = 0;
        }
    fm_proc_end(&app->fm);
    ae_drop_all(app);
    if (app->app_parms)
        DisposeHandle(app->app_parms);
    app->app_parms = 0;
    if (app->world)
        DisposePtr(app->world);
    app->world = 0;
    print_free(app);
    mt_free(app);                       /* MacTCP's streams close */
    tm_free(app);                       /* its timers stop */
    nm_free(app);                       /* its notifications go */
    drag_free(app);                     /* and its drags */
    da_free_all(app);                   /* its desk accessories' files close */
    if (!app->ppc)
        jit68_report(app);
    if (app->ppc) {
        ppc_jit_end(app);
        pef_unload(&app->frag);
        cfm_unload_all(app);
        stdc_free(app);
    }
    /* Open Transport and the Thread Manager serve 68k programs too (0.58,
     * 0.59): until 0.71 their state was freed only for PowerPC ones, and a
     * 68k program left its threads' record (and any endpoints still open)
     * behind; the stress test (tests/stress) found it. */
    ot_free(app);                       /* its connections close */
    th_free(app);                       /* app->ppc_stack is the main thread's again */
    if (app->ppc) {
        if (app->ppc_stack)
            DisposePtr(app->ppc_stack);
        app->ppc_stack = 0;
    }
    if (mac68k_current == app)
        mac68k_current = NULL;
}

/* ---- PowerPC applications (9c) ---- */
#include "mac68k/ppcglue_gen.inc"
#include "mac68k/powerpc.inc"
