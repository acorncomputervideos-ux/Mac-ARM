/*
 * StdCLib for PowerPC applications: what Ninefold gives src/ppc/stdclib.c
 * (docs/PPC.md, "StdCLib"). Included by powerpc.inc. Original code.
 *
 * Memory comes from the application's heap (NewPtr), files go through
 * the same File Manager its traps reach (names as the File Manager takes
 * them, from the default directory), the console is the serial log, and
 * qsort's comparisons are PowerPC calls. Each application has its own
 * copy: its own errno, _iob and open files.
 */
#include "ppc/stdclib.h"
#ifdef HOST_TEST
#include <stdlib.h>
#define stdc_kalloc(n) malloc(n)
#define stdc_kfree(p) free(p)
#else
#include "heap.h"
#define stdc_kalloc(n) kmalloc(n)
#define stdc_kfree(p) kfree(p)
#endif

static int stdc_err(OSErr e)
{
    switch (e) {
    case 0: return 0;
    case fnfErr: case dirNFErr: case nsvErr: case bdNamErr: return STDC_ENOENT;
    case dupFNErr: return STDC_EEXIST;
    case tmfoErr: return STDC_EMFILE;
    case dskFulErr: return STDC_ENOSPC;
    case wPrErr: case fLckdErr: case vLckdErr: case permErr: case wrPermErr: case opWrErr: return STDC_EACCES;
    }
    return STDC_EIO;
}

/* a C name as a Pascal string, below the idle 68k stack (under fs_block's) */
static uint32_t stdc_pname(struct mac68k_app *app, const char *name, uint32_t below)
{
    uint32_t a = (app->cpu.a[7] - below) & ~3u;
    uint32_t n = (uint32_t)strlen(name);
    if (n > 255)
        n = 255;
    wr8(a, (uint8_t)n);
    memcpy(G(a + 1), name, n);
    return a;
}

static int stdc_os_open(void *ctx, const char *name, int how, int32_t *ref)
{
    struct mac68k_app *app = ctx;
    uint32_t pn = stdc_pname(app, name, 512), pb = fs_block(app);
    OSErr e;
    if (how & STDC_OPEN_CREATE) {
        wr32(pb + PB_NamePtr, pn);
        e = fs_call(app, 0xA008, pb, 0);                        /* Create */
        if (!e) {
            pb = fs_block(app);                                 /* a text file */
            wr32(pb + PB_NamePtr, pn);
            if (!fs_call(app, 0xA00C, pb, 0)) {
                wr32(pb + 32, FOUR_CC('T', 'E', 'X', 'T'));
                wr32(pb + 36, FOUR_CC('?', '?', '?', '?'));
                fs_call(app, 0xA00D, pb, 0);
            }
        } else if (e != dupFNErr)
            return stdc_err(e);
    }
    pb = fs_block(app);
    wr32(pb + PB_NamePtr, pn);
    wr8(pb + PB_Permssn, how & STDC_OPEN_WRITE ? 3 : 1);    /* fsRdWrPerm, fsRdPerm */
    if ((e = fs_call(app, 0xA000, pb, 0)))                     /* Open */
        return stdc_err(e);
    *ref = (int16_t)rd16(pb + PB_RefNum);
    if (how & STDC_OPEN_TRUNC) {
        pb = fs_block(app);
        wr16(pb + PB_RefNum, (uint16_t)*ref);
        wr32(pb + PB_Misc, 0);
        fs_call(app, 0xA012, pb, 0);                            /* SetEOF */
    }
    return 0;
}

static OSErr stdc_seek(struct mac68k_app *app, int32_t ref, uint32_t pos)
{
    uint32_t pb = fs_block(app);
    wr16(pb + PB_RefNum, (uint16_t)ref);
    wr16(pb + PB_PosMode, 1);                                   /* fsFromStart */
    wr32(pb + PB_PosOffset, pos);
    return fs_call(app, 0xA044, pb, 0);
}

static int stdc_os_read(void *ctx, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n, uint32_t *got)
{
    struct mac68k_app *app = ctx;
    *got = 0;
    OSErr e = stdc_seek(app, ref, pos);
    if (e == eofErr)
        return 0;
    if (e)
        return stdc_err(e);
    uint32_t pb = fs_block(app);
    wr16(pb + PB_RefNum, (uint16_t)ref);
    wr32(pb + PB_Buffer, buf);
    wr32(pb + PB_ReqCount, n);
    e = fs_call(app, 0xA002, pb, 0);
    *got = rd32(pb + PB_ActCount);
    return e && e != eofErr ? stdc_err(e) : 0;
}

static int stdc_os_write(void *ctx, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n)
{
    struct mac68k_app *app = ctx;
    OSErr e = stdc_seek(app, ref, pos);
    if (e)
        return stdc_err(e);
    uint32_t pb = fs_block(app);
    wr16(pb + PB_RefNum, (uint16_t)ref);
    wr32(pb + PB_Buffer, buf);
    wr32(pb + PB_ReqCount, n);
    return stdc_err(fs_call(app, 0xA003, pb, 0));
}

static int stdc_os_get_eof(void *ctx, int32_t ref, uint32_t *eof)
{
    struct mac68k_app *app = ctx;
    uint32_t pb = fs_block(app);
    wr16(pb + PB_RefNum, (uint16_t)ref);
    OSErr e = fs_call(app, 0xA011, pb, 0);
    *eof = rd32(pb + PB_Misc);
    return stdc_err(e);
}

static int stdc_os_close(void *ctx, int32_t ref)
{
    struct mac68k_app *app = ctx;
    uint32_t pb = fs_block(app);
    wr16(pb + PB_RefNum, (uint16_t)ref);
    return stdc_err(fs_call(app, 0xA001, pb, 0));
}

static int stdc_os_remove(void *ctx, const char *name)
{
    struct mac68k_app *app = ctx;
    uint32_t pn = stdc_pname(app, name, 512), pb = fs_block(app);
    wr32(pb + PB_NamePtr, pn);
    return stdc_err(fs_call(app, 0xA009, pb, 0));
}

static int stdc_os_rename(void *ctx, const char *from, const char *to)
{
    struct mac68k_app *app = ctx;
    uint32_t a = stdc_pname(app, from, 512), b = stdc_pname(app, to, 800), pb = fs_block(app);
    wr32(pb + PB_NamePtr, a);
    wr32(pb + PB_Misc, b);
    return stdc_err(fs_call(app, 0xA00B, pb, 0));
}

static uint32_t stdc_os_alloc(void *ctx, uint32_t n)
{
    (void)ctx;
    return NewPtr((Size)n);
}

static void stdc_os_dispose(void *ctx, uint32_t a)
{
    (void)ctx;
    if (a)
        DisposePtr(a);
}

static void stdc_os_console(void *ctx, int fd, const char *line)
{
    struct mac68k_app *app = ctx;
    char name[64];                              /* the kernel's say() has no %.*s */
    int n = app->name[0] < (int)sizeof name - 1 ? app->name[0] : (int)sizeof name - 1;
    memcpy(name, app->name + 1, (size_t)n);
    name[n] = 0;
    say("%s%s %s", name, fd == 2 ? " (stderr):" : ":", line);
}

static uint32_t stdc_os_call(void *ctx, uint32_t tv, const uint32_t *args, int n)
{
    return ppc_call(ctx, tv, args, n);
}

static uint32_t stdc_os_seconds(void *ctx)
{
    (void)ctx;
    uint32_t t;
    GetDateTime(&t);
    return t;
}

static uint32_t stdc_os_ticks(void *ctx)
{
    (void)ctx;
    return TickCount();
}

static void stdc_os_exit(void *ctx)
{
    end_app(ctx, NULL);
}

/* The application's StdCLib, made the first time it is needed. */
static struct stdc *stdc_of(struct mac68k_app *app)
{
    if (app->stdc)
        return app->stdc;
    struct stdc *s = stdc_kalloc(sizeof *s);
    if (!s)
        return NULL;
    Ptr data = NewPtrClear(STDC_DATA_SIZE);
    if (!data) {
        stdc_kfree(s);
        return NULL;
    }
    struct stdc_os os = {
        .ctx = app, .mem = guest_mem, .size = guest_size, .alloc = stdc_os_alloc, .dispose = stdc_os_dispose,
        .open = stdc_os_open, .read = stdc_os_read, .write = stdc_os_write, .get_eof = stdc_os_get_eof,
        .close = stdc_os_close, .remove = stdc_os_remove, .rename = stdc_os_rename, .console = stdc_os_console,
        .call = stdc_os_call, .seconds = stdc_os_seconds, .ticks = stdc_os_ticks, .exit = stdc_os_exit,
    };
    stdc_init(s, &os, data);
    app->stdc = s;
    app->stdc_data = data;
    return s;
}

/* errno and _iob: in the application's own data block */
static bool stdc_data(struct mac68k_app *app, int b, const char *sym, uint32_t *addr)
{
    if (!(builtin_libs[b].groups & G_STDC))
        return false;
    int off = stdc_data_symbol(sym);
    struct stdc *s = off >= 0 ? stdc_of(app) : NULL;
    if (!s)
        return false;
    *addr = s->data + (uint32_t)off;
    return true;
}

static uint32_t stdc_native(struct mac68k_app *app, int k)
{
    struct ppc_cpu *p = &app->pcpu;
    struct stdc *s = stdc_of(app);
    if (!s) {
        end_app(app, "there wasn't memory for its C library (StdCLib)");
        return 0;
    }
    uint32_t r = stdc_run(s, k, p->gpr, p->fpr);
    if (s->fault && !app->done)
        end_app(app, "it gave %s memory outside its own (at $%08X)", stdc_names[k], s->fault_at);
    return r;
}

/* The application is quitting: its files are written out and closed. */
static void stdc_end(struct mac68k_app *app)
{
    if (app->stdc)
        stdc_finish(app->stdc);
}

static void stdc_free(struct mac68k_app *app)
{
    if (app->stdc)
        stdc_kfree(app->stdc);
    if (app->stdc_data)
        DisposePtr(app->stdc_data);
    app->stdc = NULL;
    app->stdc_data = 0;
}
