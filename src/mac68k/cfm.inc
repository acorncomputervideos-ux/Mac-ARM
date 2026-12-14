/*
 * The Code Fragment Manager's shared libraries (milestone 9f; docs/PPC.md).
 * Included by powerpc.inc. Original code, written from "Mac OS Runtime
 * Architectures" (the Code Fragment Manager, import and export, version
 * checking, initialization) and the open Multiversal Interfaces' 'cfrg'
 * layout. No Apple code.
 *
 *  - An application's imports name libraries. Each is one of Ninefold's
 *    own (builtin_libs: InterfaceLib and the Toolbox libraries split from
 *    it, CFragManager, MathLib) or a PEF shared library on the card,
 *    which the host finds (struct mac68k_libfinder) and pef.c loads into
 *    the application's heap, after the libraries it imports in turn. So
 *    ppc_libs[] is in dependency order, and pef.c's one-at-a-time import
 *    table is never in use twice.
 *  - Each process has its own instance of each library, as Mac OS gives
 *    each application its own copy of a library's data by default.
 *  - Initialization routines run in that order before the application's
 *    own; a library opened later with GetSharedLibrary is initialized
 *    then. Termination routines run when CloseConnection lets a library
 *    go; Ninefold doesn't run them when the application quits, since all
 *    its memory goes at once.
 */

/* Code Fragment Manager result codes */
enum {
    cfragConnectionIDErr = -2801, cfragNoSymbolErr = -2802, cfragNoLibraryErr = -2804,
    cfragFragmentFormatErr = -2806, cfragUnresolvedErr = -2807, cfragNoPrivateMemErr = -2809,
    cfragImportTooOldErr = -2813, cfragImportTooNewErr = -2814, cfragInitLoopErr = -2815,
    cfragInitFunctionErr = -2821, cfragArchitectureErr = -2823,
};
enum { kReferenceCFrag = 1, kFindCFrag = 2, kPrivateCFragCopy = 5 };
#define CFM_CONN_TAG 0x43460000u                    /* 'CF' and the library's number + 1 */

static bool ci_eq(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a >= 'a' && *a <= 'z' ? (char)(*a - 32) : *a;
        char y = *b >= 'a' && *b <= 'z' ? (char)(*b - 32) : *b;
        if (x != y)
            return false;
        if (!x)
            return true;
    }
}

static int cfm_find(struct mac68k_app *app, const char *name)
{
    for (int i = 0; i < app->ppc_nlibs; i++)
        if (app->ppc_libs[i].name[0] && ci_eq(app->ppc_libs[i].name, name))
            return i;
    return -1;
}

static void cfm_copy_name(char *dst, const char *src)
{
    size_t n = strlen(src);
    if (n > 63)
        n = 63;
    memcpy(dst, src, n);
    dst[n] = 0;
}

/* The Code Fragment Manager's import lookup (pef.c's resolver): in the
 * libraries already loaded. */
static bool ppc_resolve(void *ctx, const char *lib, const char *sym, int cls, uint32_t *addr)
{
    struct mac68k_app *app = ctx;
    int i = cfm_find(app, lib);
    if (i < 0)
        return false;                               /* a weak library that isn't there */
    struct mac68k_ppclib *e = &app->ppc_libs[i];
    if (e->builtin >= 0) {
        /* errno and _iob are data; taken whatever class the import says,
         * as Retro68's MakePEF marks every import a transition vector */
        if (cls == PEF_TVECT_SYMBOL && builtin_symbol(e->builtin, sym, addr))
            return true;
        return stdc_data(app, e->builtin, sym, addr);
    }
    return pef_find_export(&e->frag, sym, addr, NULL);
}

/* ---- 'cfrg' ---- */
/* The member of 'cfrg' 0 for the PowerPC in the data fork with this usage
 * (0: a library, 1: an application) and, for a library, this name. The
 * layout (Multiversal's cfir_t): architecture, update level, current and
 * oldest definition versions at 8 and 12, stack size at 16, usage at 22,
 * where at 23, offset and length at 24 and 28, member size at 40, name. */
static bool cfrg_member(int16_t resfile, int usage, const char *name, uint32_t *offset, uint32_t *length,
                        uint32_t *stack, uint32_t *current, uint32_t *old_def)
{
    int16_t cur = CurResFile();
    UseResFile(resfile);
    Handle h = Get1Resource(FOUR_CC('c', 'f', 'r', 'g'), 0);
    UseResFile(cur);
    if (!h || !deref(h))
        return false;
    uint32_t p = deref(h), n = (uint32_t)GetHandleSize(h);
    bool found = false;
    if (n >= 32 && rd32(p + 8) == 1) {
        uint32_t count = rd16(p + 30), m = 32;
        for (uint32_t i = 0; i < count && m + 43 <= n; i++) {
            uint32_t size = rd16(p + m + 40);
            if (rd32(p + m) == FOUR_CC('p', 'w', 'p', 'c') && rd8(p + m + 22) == usage && rd8(p + m + 23) == 1) {
                bool match = !name;
                if (name) {
                    char nm[64];
                    uint32_t k = rd8(p + m + 42);
                    if (k > 63 || m + 43 + k > n)
                        k = 0;
                    for (uint32_t j = 0; j < k; j++)
                        nm[j] = (char)rd8(p + m + 43 + j);
                    nm[k] = 0;
                    match = ci_eq(nm, name);
                }
                if (match) {
                    *offset = rd32(p + m + 24);
                    *length = rd32(p + m + 28);
                    if (stack)
                        *stack = rd32(p + m + 16);
                    if (current)
                        *current = rd32(p + m + 8);
                    if (old_def)
                        *old_def = rd32(p + m + 12);
                    found = true;
                    break;
                }
            }
            if (size < 43)
                break;
            m += size;
        }
    }
    ReleaseResource(h);
    return found;
}

bool mac68k_cfrg_library(int16_t resfile, const char *name, uint32_t *offset, uint32_t *length,
                         uint32_t *current, uint32_t *old_def)
{
    return cfrg_member(resfile, 0, name, offset, length, NULL, current, old_def);
}

/* ---- loading ---- */
static int cfm_builtin(const char *name)
{
    for (int b = 0; b < N_BUILTIN; b++)
        if (ci_eq(builtin_libs[b].name, name))
            return b;
    return -1;
}

/* the libraries being loaded, outermost first: an import cycle shows here */
static const char *cfm_stack[8];
static int cfm_depth;

static int cfm_add(struct mac68k_app *app, const char *name, int builtin, int16_t *err, char *why, int cap)
{
    if (app->ppc_nlibs >= MAC68K_PPC_LIBS) {
        *err = cfragNoPrivateMemErr;
        ksnprintf(why, (size_t)cap, "it uses more shared libraries than Ninefold can load (%d)", MAC68K_PPC_LIBS);
        return -1;
    }
    struct mac68k_ppclib *e = &app->ppc_libs[app->ppc_nlibs];
    memset(e, 0, sizeof *e);
    cfm_copy_name(e->name, name);
    e->builtin = (int8_t)builtin;
    return app->ppc_nlibs++;
}

static int cfm_load(struct mac68k_app *app, const char *name, uint32_t old_imp, uint32_t cur, bool fresh,
                    const uint8_t *given, uint32_t given_len, int16_t *err, char *why, int cap);

/* Load the fragment in data[0..len) as the library `name`: the libraries
 * it imports first, then it. Its index, or -1. */
static int cfm_load_code(struct mac68k_app *app, const char *name, const uint8_t *data, uint32_t len,
                         int16_t *err, char *why, int cap)
{
    struct pef_library deps[24];
    int nd = pef_imported_libraries(data, len, deps, 24);
    if (nd < 0 || nd > 24) {
        *err = cfragFragmentFormatErr;
        ksnprintf(why, (size_t)cap, "its shared library \"%s\" is damaged or not PowerPC code", name);
        return -1;
    }
    if (cfm_depth >= (int)(sizeof cfm_stack / sizeof cfm_stack[0])) {
        *err = cfragInitLoopErr;
        ksnprintf(why, (size_t)cap, "its shared libraries import each other too deeply (at \"%s\")", name);
        return -1;
    }
    cfm_stack[cfm_depth++] = name;
    for (int i = 0; i < nd; i++) {
        int d = cfm_load(app, deps[i].name, deps[i].old_imp, deps[i].current, false, NULL, 0, err, why, cap);
        if (d >= 0) {
            app->ppc_libs[d].imported = true;
        } else if (!(deps[i].weak && *err == cfragNoLibraryErr)) {
            cfm_depth--;
            return -1;
        }
    }
    cfm_depth--;
    int i = cfm_add(app, name, -1, err, why, cap);
    if (i < 0)
        return -1;
    struct mac68k_ppclib *e = &app->ppc_libs[i];
    char lw[100];
    if (pef_load(&e->frag, data, len, ppc_resolve, app, lw, sizeof lw)) {
        *err = cfragUnresolvedErr;
        ksnprintf(why, (size_t)cap, "its shared library \"%s\" can't be loaded: %s", name, lw);
        memset(e, 0, sizeof *e);
        e->builtin = -1;
        if (i == app->ppc_nlibs - 1)
            app->ppc_nlibs--;
        return -1;
    }
    ppc_jit_code_loaded(app);
    return i;
}

/* The library `name`, loaded if it isn't (unless `fresh`: a new copy).
 * given: its code is there (GetMemFragment, GetDiskFragment); else the
 * host's finder looks for it. Its index, or -1 with err and why. */
static int cfm_load(struct mac68k_app *app, const char *name, uint32_t old_imp, uint32_t cur, bool fresh,
                    const uint8_t *given, uint32_t given_len, int16_t *err, char *why, int cap)
{
    if (!fresh) {
        int i = cfm_find(app, name);
        if (i >= 0)
            return i;
    }
    for (int d = 0; d < cfm_depth; d++)
        if (ci_eq(cfm_stack[d], name)) {
            *err = cfragInitLoopErr;
            ksnprintf(why, (size_t)cap, "its shared library \"%s\" imports itself, through others", name);
            return -1;
        }
    int b = given ? -1 : cfm_builtin(name);
    if (b >= 0)
        return cfm_add(app, builtin_libs[b].name, b, err, why, cap);
    if (given)
        return cfm_load_code(app, name, given, given_len, err, why, cap);
    struct mac68k_libcode lc = { 0 };
    const struct mac68k_libfinder *lf = &app->libfinder;
    if (!lf->find || !lf->find(lf->ctx, name, &lc)) {
        *err = cfragNoLibraryErr;
        ksnprintf(why, (size_t)cap, "it needs the shared library \"%s\", which isn't beside it or in ninefold/Extensions",
                  name);
        return -1;
    }
    /* versions (Mac OS Runtime Architectures, "Checking for Compatible
     * Import Libraries"): the library's current version must be at least
     * the oldest the importer works with, and the oldest it still serves
     * at most the importer's current one; 0 means no version */
    int i = -1;
    if (old_imp && lc.current && lc.current < old_imp) {
        *err = cfragImportTooOldErr;
        ksnprintf(why, (size_t)cap, "its shared library \"%s\" is too old a version", name);
    } else if (cur && lc.old_def && lc.old_def > cur) {
        *err = cfragImportTooNewErr;
        ksnprintf(why, (size_t)cap, "its shared library \"%s\" is too new a version for it", name);
    } else {
        i = cfm_load_code(app, name, lc.data, lc.len, err, why, cap);
    }
    if (lf->release)
        lf->release(lf->ctx, lc.data);
    return i;
}

/* Run the initialization routines of the libraries that haven't had it,
 * in order. false: one failed, and the application has ended. */
static bool cfm_init_pending(struct mac68k_app *app)
{
    for (int i = 0; i < app->ppc_nlibs && !app->done; i++) {
        struct mac68k_ppclib *e = &app->ppc_libs[i];
        if (e->builtin >= 0 || e->inited || !e->name[0])
            continue;
        e->inited = true;
        if (!e->frag.init)
            continue;
        /* a CFragInitBlock (Mac OS Runtime Architectures 3-15): context,
         * closure and connection IDs, the locator (where: in the data
         * fork), then the library's name */
        Ptr blk = NewPtrClear(128);
        if (blk) {
            wr32(blk + 0, 1);
            wr32(blk + 4, 1);
            wr32(blk + 8, CFM_CONN_TAG | (uint32_t)(i + 1));
            wr32(blk + 12, 1);                      /* kDataForkCFragLocator */
            size_t n = strlen(e->name);
            wr8(blk + 64, (uint8_t)n);
            memcpy(Gn(blk + 65, n ? n : 1), e->name, n);
            wr32(blk + 28, blk + 64);
        }
        uint32_t args[1] = { blk };
        uint32_t r = ppc_call(app, e->frag.init, args, 1);
        if (blk)
            DisposePtr(blk);
        if (!app->done && r) {
            end_app(app, "its shared library \"%s\" failed to start (error %d)", e->name, (int)(int16_t)r);
            return false;
        }
    }
    return !app->done;
}

/* The application quits (9f): each library's term routine, the ones that
 * use others first, so each still has what it needs. Mac OS ran them as
 * the application's context closed; a library that crashes in one ends
 * the application there, as a crash anywhere else would. */
static void cfm_term_all(struct mac68k_app *app)
{
    for (int i = app->ppc_nlibs - 1; i >= 0 && !app->done; i--) {
        struct mac68k_ppclib *e = &app->ppc_libs[i];
        if (e->builtin < 0 && e->inited && e->frag.term) {
            uint32_t tv = e->frag.term;
            e->frag.term = 0;                       /* once */
            ppc_call(app, tv, NULL, 0);
        }
    }
}

static void cfm_unload_all(struct mac68k_app *app)
{
    for (int i = 0; i < app->ppc_nlibs; i++)
        if (app->ppc_libs[i].builtin < 0)
            pef_unload(&app->ppc_libs[i].frag);
    app->ppc_nlibs = 0;
}

/* Load the libraries the application's fragment imports. 0, or -1 with
 * a sentence in why. */
static int cfm_load_imports(struct mac68k_app *app, const uint8_t *code, uint32_t len, char *why, int cap)
{
    struct pef_library deps[24];
    int nd = pef_imported_libraries(code, len, deps, 24);
    if (nd < 0 || nd > 24) {
        ksnprintf(why, (size_t)cap, "its code is damaged (its imported libraries don't add up)");
        return -1;
    }
    cfm_depth = 0;
    for (int i = 0; i < nd; i++) {
        int16_t err = 0;
        int d = cfm_load(app, deps[i].name, deps[i].old_imp, deps[i].current, false, NULL, 0, &err, why, cap);
        if (d >= 0)
            app->ppc_libs[d].imported = true;
        else if (!(deps[i].weak && err == cfragNoLibraryErr))
            return -1;
    }
    return 0;
}

/* sections only, as mac68k_ppc_size counts them */
static uint32_t pef_mem(const uint8_t *code, uint32_t len);

static uint32_t libs_size(const uint8_t *code, uint32_t len, const struct mac68k_libfinder *lf, char seen[][64],
                          int *nseen, int depth)
{
    struct pef_library deps[24];
    int nd = pef_imported_libraries(code, len, deps, 24);
    uint32_t total = 0;
    if (nd > 24)
        nd = 24;
    for (int i = 0; i < nd && depth < 8; i++) {
        bool known = cfm_builtin(deps[i].name) >= 0;
        for (int k = 0; k < *nseen && !known; k++)
            known = ci_eq(seen[k], deps[i].name);
        if (known || *nseen >= MAC68K_PPC_LIBS)
            continue;
        cfm_copy_name(seen[(*nseen)++], deps[i].name);
        struct mac68k_libcode lc = { 0 };
        if (!lf || !lf->find || !lf->find(lf->ctx, deps[i].name, &lc))
            continue;
        total += pef_mem(lc.data, lc.len) + 1024 + libs_size(lc.data, lc.len, lf, seen, nseen, depth + 1);
        if (lf->release)
            lf->release(lf->ctx, lc.data);
    }
    return total;
}

uint32_t mac68k_ppc_libs_size(const uint8_t *code, uint32_t len, const struct mac68k_libfinder *lf)
{
    static char seen[MAC68K_PPC_LIBS][64];
    int nseen = 0;
    return libs_size(code, len, lf, seen, &nseen, 0);
}

/* ---- the Code Fragment Manager's calls ---- */
static int cfm_conn(struct mac68k_app *app, uint32_t id)
{
    int i = (int)(id & 0xffff) - 1;
    if ((id & 0xffff0000u) != CFM_CONN_TAG || i < 0 || i >= app->ppc_nlibs || !app->ppc_libs[i].name[0])
        return -1;
    return i;
}

/* a Pascal string from the application, as C */
static void p2c_guest(uint32_t p, char *out, int cap)
{
    int n = p && ok_range(p, 1) ? rd8(p) : 0;
    if (n > cap - 1)
        n = cap - 1;
    if (n && !ok_range(p + 1, (uint32_t)n))
        n = 0;
    for (int i = 0; i < n; i++)
        out[i] = (char)rd8(p + 1 + (uint32_t)i);
    out[n] = 0;
}

static void c2p_guest(uint32_t p, const char *s, int cap)
{
    if (!p || !ok_range(p, (uint32_t)cap))
        return;
    int n = (int)strlen(s);
    if (n > cap - 1)
        n = cap - 1;
    wr8(p, (uint8_t)n);
    for (int i = 0; i < n; i++)
        wr8(p + 1 + (uint32_t)i, (uint8_t)s[i]);
}

/* Connect to library `name` (code given or found), as GetSharedLibrary,
 * GetMemFragment and GetDiskFragment do; the result code. */
static uint32_t cfm_connect(struct mac68k_app *app, const char *name, uint32_t options, const uint8_t *given,
                            uint32_t given_len, uint32_t conn_out, uint32_t main_out, uint32_t err_out)
{
    int16_t err = 0;
    char why[160];
    int i;
    put_out(conn_out, 0, 4);
    put_out(main_out, 0, 4);
    if (options == kFindCFrag) {
        i = cfm_find(app, name);
        if (i < 0)
            err = cfragNoLibraryErr;
    } else {
        cfm_depth = 0;
        i = cfm_load(app, name, 0, 0, options == kPrivateCFragCopy, given, given_len, &err, why, sizeof why);
    }
    if (i < 0) {
        c2p_guest(err_out, name, 256);
        return (uint32_t)(int32_t)err;
    }
    if (!cfm_init_pending(app))
        return (uint32_t)(int32_t)cfragInitFunctionErr;
    struct mac68k_ppclib *e = &app->ppc_libs[i];
    e->opened++;
    put_out(conn_out, CFM_CONN_TAG | (uint32_t)(i + 1), 4);
    put_out(main_out, e->builtin < 0 ? e->frag.main : 0, 4);
    c2p_guest(err_out, "", 256);
    return 0;
}

/* how many symbols, and the i-th, of a library */
static uint32_t cfm_count(struct mac68k_ppclib *e)
{
    if (e->builtin < 0)
        return pef_export_count(&e->frag);
    uint8_t g = builtin_libs[e->builtin].groups;
    uint32_t n = (g & G_TOOLBOX) ? (uint32_t)N_GLUE : 0;
    for (uint32_t k = 0; k < N_NATIVE; k++)
        if (native_group(k) & g)
            n++;
    return n;
}

static bool cfm_symbol_at(struct mac68k_ppclib *e, uint32_t i, char *name, int cap, uint32_t *addr, int *cls)
{
    if (e->builtin < 0)
        return pef_export_at(&e->frag, i, name, cap, addr, cls);
    uint8_t g = builtin_libs[e->builtin].groups;
    const char *s = NULL;
    if (g & G_TOOLBOX) {
        if (i < N_GLUE)
            s = ppc_glue_index[i].name;
        else
            i -= (uint32_t)N_GLUE;
    }
    for (uint32_t k = 0; !s && k < N_NATIVE; k++)
        if ((native_group(k) & g) && !i--)
            s = native_name(k);
    if (!s)
        return false;
    cfm_copy_name(name, s);
    *cls = PEF_TVECT_SYMBOL;
    return builtin_symbol(e->builtin, s, addr);
}

/* GetDiskFragment's file: read through the File Manager (HOpen on the
 * FSSpec's directory), into a block of its own. */
static uint8_t *cfm_read_file(struct mac68k_app *app, uint32_t spec, uint32_t offset, uint32_t length,
                              uint32_t *got, Ptr *blk, int16_t *err)
{
    uint32_t pb = fs_block(app);
    *blk = 0;
    if (!ok_range(spec, 70)) {
        *err = paramErr;
        return NULL;
    }
    wr32(pb + PB_NamePtr, spec + 6);
    wr16(pb + PB_VRefNum, rd16(spec));
    wr32(pb + 48, rd32(spec + 2));                  /* ioDirID */
    wr8(pb + PB_Permssn, 1);                        /* fsRdPerm */
    if ((*err = fs_call(app, 0xA200, pb, 0)))
        return NULL;
    uint16_t ref = rd16(pb + PB_RefNum);
    fs_call(app, 0xA011, pb, 0);                    /* GetEOF */
    uint32_t eof = rd32(pb + PB_Misc);
    if (offset > eof || (length && length > eof - offset)) {
        *err = cfragFragmentFormatErr;
    } else {
        uint32_t n = length ? length : eof - offset;
        *blk = n ? NewPtr((Size)n) : 0;
        if (!*blk) {
            *err = cfragNoPrivateMemErr;
        } else {
            wr16(pb + PB_RefNum, ref);
            wr16(pb + PB_PosMode, 1);               /* fsFromStart */
            wr32(pb + PB_PosOffset, offset);
            fs_call(app, 0xA044, pb, 0);
            wr16(pb + PB_RefNum, ref);
            wr32(pb + PB_Buffer, *blk);
            wr32(pb + PB_ReqCount, n);
            *err = fs_call(app, 0xA002, pb, 0);
            if (*err == eofErr)
                *err = 0;
            *got = rd32(pb + PB_ActCount);
        }
    }
    wr16(pb + PB_RefNum, ref);
    fs_call(app, 0xA001, pb, 0);
    if (*err) {
        if (*blk)
            DisposePtr(*blk);
        *blk = 0;
        return NULL;
    }
    return Gn(*blk, *got);
}

static uint32_t cfm_native(struct mac68k_app *app, int n)
{
    struct ppc_cpu *p = &app->pcpu;
    uint32_t *r = p->gpr;
    char name[256];
    switch (n) {
    case N_GetSharedLibrary:    /* (libName, archType, options, *connID, *mainAddr, errMessage) */
        p2c_guest(r[3], name, 64);
        if (r[4] != FOUR_CC('p', 'w', 'p', 'c') && r[4] != FOUR_CC('?', '?', '?', '?')) {
            c2p_guest(r[8], name, 256);
            return (uint32_t)(int32_t)cfragArchitectureErr;
        }
        return cfm_connect(app, name, r[5], NULL, 0, r[6], r[7], r[8]);
    case N_GetMemFragment: {    /* (memAddr, length, fragName, options, *connID, *mainAddr, errMessage) */
        p2c_guest(r[5], name, 64);
        if (!name[0])
            cfm_copy_name(name, "(in memory)");
        if (!r[4] || !ok_range(r[3], r[4])) {
            c2p_guest(r[9], name, 256);
            return (uint32_t)(int32_t)cfragFragmentFormatErr;
        }
        return cfm_connect(app, name, r[6] == kFindCFrag ? kFindCFrag : kPrivateCFragCopy, Gn(r[3], r[4]), r[4],
                           r[7], r[8], r[9]);
    }
    case N_GetDiskFragment: {   /* (fileSpec, offset, length, fragName, options, *connID, *mainAddr, errMessage) */
        p2c_guest(r[6], name, 64);
        if (!name[0] && ok_range(r[3], 70))
            p2c_guest(r[3] + 6, name, 64);
        if (r[7] == kFindCFrag)
            return cfm_connect(app, name, kFindCFrag, NULL, 0, r[8], r[9], r[10]);
        int16_t err = 0;
        uint32_t got = 0;
        Ptr blk;
        const uint8_t *code = cfm_read_file(app, r[3], r[4], r[5], &got, &blk, &err);
        if (!code) {
            c2p_guest(r[10], name, 256);
            put_out(r[8], 0, 4);
            return (uint32_t)(int32_t)err;
        }
        uint32_t res = cfm_connect(app, name, kPrivateCFragCopy, code, got, r[8], r[9], r[10]);
        DisposePtr(blk);
        return res;
    }
    case N_FindSymbol: {        /* (connID, symName, *symAddr, *symClass) */
        int i = cfm_conn(app, r[3]);
        if (i < 0)
            return (uint32_t)(int32_t)cfragConnectionIDErr;
        p2c_guest(r[4], name, 256);
        struct mac68k_ppclib *e = &app->ppc_libs[i];
        uint32_t addr = 0;
        int cls = PEF_TVECT_SYMBOL;
        bool ok;
        if (e->builtin < 0)
            ok = pef_find_export(&e->frag, name, &addr, &cls);
        else if (!(ok = builtin_symbol(e->builtin, name, &addr)) && (ok = stdc_data(app, e->builtin, name, &addr)))
            cls = PEF_DATA_SYMBOL;
        if (!ok)
            return (uint32_t)(int32_t)cfragNoSymbolErr;
        put_out(r[5], addr, 4);
        if (r[6] && ok_range(r[6], 1))
            wr8(r[6], (uint8_t)cls);
        return 0;
    }
    case N_CountSymbols: {      /* (connID, *symCount) */
        int i = cfm_conn(app, r[3]);
        if (i < 0)
            return (uint32_t)(int32_t)cfragConnectionIDErr;
        put_out(r[4], cfm_count(&app->ppc_libs[i]), 4);
        return 0;
    }
    case N_GetIndSymbol: {      /* (connID, symIndex, symName, *symAddr, *symClass) */
        int i = cfm_conn(app, r[3]);
        if (i < 0)
            return (uint32_t)(int32_t)cfragConnectionIDErr;
        uint32_t addr = 0;
        int cls = 0;
        if (!cfm_symbol_at(&app->ppc_libs[i], r[4], name, 256, &addr, &cls))
            return (uint32_t)(int32_t)cfragNoSymbolErr;
        c2p_guest(r[5], name, 256);
        put_out(r[6], addr, 4);
        if (r[7] && ok_range(r[7], 1))
            wr8(r[7], (uint8_t)cls);
        return 0;
    }
    case N_CloseConnection: {   /* (*connID) */
        uint32_t id = r[3] && ok_range(r[3], 4) ? rd32(r[3]) : 0;
        int i = cfm_conn(app, id);
        if (i < 0)
            return (uint32_t)(int32_t)cfragConnectionIDErr;
        struct mac68k_ppclib *e = &app->ppc_libs[i];
        if (e->opened > 0)
            e->opened--;
        if (!e->opened && !e->imported && e->builtin < 0) {
            /* nothing else uses it: its termination routine, then it goes */
            if (e->frag.term)
                ppc_call(app, e->frag.term, NULL, 0);
            pef_unload(&e->frag);
            memset(e, 0, sizeof *e);
            e->builtin = -1;
        }
        put_out(r[3], 0, 4);
        return 0;
    }
    }
    return (uint32_t)(int32_t)paramErr;
}

/* ---- MathLib ---- */
/* FPSCR: the exception summary and sticky bits */
enum {
    FPSCR_FX = 0x80000000u, FPSCR_VX = 0x20000000u, FPSCR_OX = 0x10000000u, FPSCR_UX = 0x08000000u,
    FPSCR_ZX = 0x04000000u, FPSCR_XX = 0x02000000u, FPSCR_VXSOFT = 0x00000400u,
};

static uint32_t math_native(struct mac68k_app *app, int k)
{
    struct ppc_cpu *p = &app->pcpu;
    struct mathlib_call m = { .x = p->fpr[1], .y = p->fpr[2], .n = (int32_t)p->gpr[5], .round = (int)(p->fpscr & 3) };
    int sig = mathlib_fns[k].sig;
    mathlib_run(k, &m);
    uint32_t set = 0;
    if (m.flags & XF_INVALID)
        set |= FPSCR_VX | FPSCR_VXSOFT;
    if (m.flags & XF_OVERFLOW)
        set |= FPSCR_OX;
    if (m.flags & XF_UNDERFLOW)
        set |= FPSCR_UX;
    if (m.flags & XF_DIVBYZERO)
        set |= FPSCR_ZX;
    if (m.flags & XF_INEXACT)
        set |= FPSCR_XX;
    if (set & ~p->fpscr & ~FPSCR_VX)
        set |= FPSCR_FX;
    p->fpscr |= set;
    switch (sig) {
    case ML_I_D:
        return (uint32_t)m.iresult;
    case ML_D_DPI:
        put_out(p->gpr[5], (uint32_t)m.iresult, 4);
        break;
    case ML_D_DPD:
        if (p->gpr[5] && ok_range(p->gpr[5], 8)) {
            wr32(p->gpr[5], (uint32_t)(m.dout >> 32));
            wr32(p->gpr[5] + 4, (uint32_t)m.dout);
        }
        break;
    }
    p->fpr[1] = m.result;
    return p->gpr[3];                               /* r3 is not the result */
}
