/*
 * More of the Toolbox for 68k applications (milestone 8i) - original
 * code, included by dispatch.c after traps_gen.inc.
 *
 * The packages and dispatchers here take a selector: Pack6 (International
 * Utilities) and _OSDispatch (temporary memory, the Process Manager) a
 * word pushed last; _DialogDispatch a word in D0; _ScriptUtil and
 * _PrGlue (the Print Manager) a long pushed last, which also says how
 * many bytes of parameters there are. Each routine's layout is the one
 * Inside Macintosh documents for its Pascal declaration: the first
 * parameter is pushed first, so the last one is nearest the stack pointer.
 *
 * What these do on Ninefold (docs/MAC68K.md lists the choices):
 * - dates, times and sorting follow the built-in United States tables
 *   (src/toolbox/intl.c) unless the application has 'itl0'/'itl1';
 * - temporary memory comes from the application's own heap;
 * - the Print Manager reports that there is no printer;
 * - KeyTranslate uses the 'KCHR' it is given (src/toolbox/kchr.c),
 *   dead keys included; keys a KCHR leaves empty get the US ones.
 */

/* ---- small helpers ---- */
static uint8_t *pstr_out(struct trapctx *t, uint32_t a, const uint8_t *s)
{
    uint8_t *p = arg_ptr(t, a, (uint32_t)s[0] + 1u);
    if (p)
        memcpy(p, s, (size_t)s[0] + 1u);
    return p;
}

static void put_res(struct trapctx *t, uint32_t at, unsigned resbytes, uint32_t res)
{
    t->sp = at;
    if (resbytes == 2) wr16(at, (uint16_t)res);
    if (resbytes == 4) wr32(at, res);
}

/* ---- Pack6: the International Utilities ---- */
static void sp_Pack6(struct trapctx *t)
{
    ARGS;
    unsigned sel = rd16(sp);
    const struct seltrap *st = sel_args(t, sp, 0xA9ED, sel, "Pack6 (International Utilities)");
    if (!st)
        return;
    uint32_t b = sp + 2, res = 0;
    #define I16(o) ((int16_t)rd16(b + (o)))
    uint8_t s[256];
    switch (sel) {
    case 0x00: case 0x0E:                               /* IUDateString, IUDatePString */
    case 0x02: case 0x10: {                             /* IUTimeString, IUTimePString */
        unsigned h = sel >= 0x0E ? 4 : 0;               /* the P forms have an itl handle last */
        Handle itl = h ? rd32(b) : 0;
        uint32_t out = rd32(b + h), secs = rd32(b + h + 6);
        if (sel == 0x00 || sel == 0x0E)
            IUDatePString(secs, (int8_t)rd8(b + h + 4), s, itl);   /* DateForm: a byte */
        else
            IUTimePString(secs, rd8(b + h + 4) != 0, s, itl);
        if (out)
            pstr_out(t, out, s);
        break;
    }
    case 0x04: res = IsMetric() ? 0x100 : 0; break;     /* IUMetric */
    case 0x06: res = GetIntlResource(I16(0)); break;    /* IUGetIntl */
    case 0x08: SetIntlResource(I16(6), I16(4), rd32(b)); break;
    case 0x0A: case 0x0C: case 0x1A: case 0x1C: {       /* IUMag(ID)(P)String */
        unsigned h = sel >= 0x1A ? 4 : 0;
        int16_t lb = I16(h), la = I16(h + 2);
        uint32_t pb = rd32(b + h + 4), pa = rd32(b + h + 8);
        if (la < 0) la = 0;
        if (lb < 0) lb = 0;
        const uint8_t *na = la ? arg_ptr(t, pa, (uint32_t)la) : (const uint8_t *)"";
        const uint8_t *nb = lb ? arg_ptr(t, pb, (uint32_t)lb) : (const uint8_t *)"";
        if (t->failed)
            return;
        res = (uint16_t)((sel == 0x0A || sel == 0x1A) ? IUMagString(na, nb, la, lb) : IUMagIDString(na, nb, la, lb));
        break;
    }
    case 0x18: break;                                   /* IUClearCache: nothing is cached */
    }
    #undef I16
    if (!t->failed)
        put_res(t, b + st->argbytes, st->resbytes, res);
}

/* ---- _OSDispatch: temporary memory and the Process Manager ---- */
enum { procNotFound = -600, kNoProcess = 0, kSystemProcess = 1, kCurrentProcess = 2, PSN_BASE = 0x100 };

/* Without the kernel's Process Manager (the host tests) the application
 * is the only process, number 1. */
static int pm_current(void) { return mac68k_hooks.proc_current ? mac68k_hooks.proc_current() : 1; }
static int pm_front(void) { return mac68k_hooks.proc_front ? mac68k_hooks.proc_front() : 1; }
static bool pm_exists(int p)
{
    if (p < 0 || p >= 32)
        return false;
    return mac68k_hooks.proc_name ? mac68k_hooks.proc_name(p) != NULL : p == 1;
}

/* A ProcessSerialNumber {high, low} -> a process, or -1 */
static int pm_of(uint32_t psn)
{
    uint32_t hi = rd32(psn), lo = rd32(psn + 4);
    if (hi)
        return -1;
    if (lo == kCurrentProcess)
        return pm_current();
    if (lo >= PSN_BASE && lo < PSN_BASE + 32 && pm_exists((int)(lo - PSN_BASE)))
        return (int)(lo - PSN_BASE);
    return -1;
}
static void pm_put(uint32_t psn, int p) { wr32(psn, 0); wr32(psn + 4, PSN_BASE + (uint32_t)p); }

static OSErr pm_info(struct trapctx *t, int p, uint32_t info)
{
    if (!arg_ptr(t, info, 60))
        return paramErr;
    bool me = p == pm_current();
    uint8_t name[64] = { 0 };
    const char *cname = mac68k_hooks.proc_name ? mac68k_hooks.proc_name(p) : NULL;
    if (me && !cname)
        memcpy(name, t->app->name, (size_t)t->app->name[0] + 1u);
    else if (cname) {
        size_t n = strlen(cname);
        if (n > 31) n = 31;
        name[0] = (uint8_t)n;
        memcpy(name + 1, cname, n);
    }
    uint32_t np = rd32(info + 4), spec = rd32(info + 56);
    if (np && !pstr_out(t, np, name))
        return paramErr;
    if (spec && !arg_ptr(t, spec, 70))
        return paramErr;
    pm_put(info + 8, p);
    wr32(info + 16, p == 0 && mac68k_hooks.proc_name ? FOUR_CC('F', 'N', 'D', 'R') : FOUR_CC('A', 'P', 'P', 'L'));
    wr32(info + 20, p == 0 && mac68k_hooks.proc_name ? FOUR_CC('M', 'A', 'C', 'S') : FOUR_CC('?', '?', '?', '?'));
    /* Its file: the path the Process Manager launched it from, as an
     * FSSpec; its Finder information gives the signature. */
    const char *path = mac68k_hooks.proc_path ? mac68k_hooks.proc_path(p) : NULL;
    int16_t vref = 0;
    int32_t par = 0;
    uint8_t fname[64];
    memcpy(fname, name, sizeof fname);
    if (path && *path && fm_path_spec(path, &vref, &par, fname) != noErr)
        vref = 0, par = 0, memcpy(fname, name, sizeof fname);
    if (spec) {
        wr16(spec, (uint16_t)vref), wr32(spec + 2, (uint32_t)par);
        memcpy(G(spec + 6), fname, 64);
        if (path && *path) {
            uint32_t type = rd32(info + 16);
            if (fm_spec_get_finfo(&t->app->fm, spec, info + 16) == noErr)   /* fdType, fdCreator */
                wr32(info + 16, type);                  /* the process type stays */
            else
                wr32(info + 16, type), wr32(info + 20, FOUR_CC('?', '?', '?', '?'));
        }
    }
    wr32(info + 24, 0);                                 /* processMode */
    wr32(info + 28, me ? rd32(LM_ApplZone) : 0);        /* processLocation */
    wr32(info + 32, me ? rd32(LM_ApplLimit) - rd32(LM_ApplZone) : 0);
    wr32(info + 36, me ? (uint32_t)FreeMem() : 0);
    pm_put(info + 40, 0);                               /* processLauncher: the Finder */
    if (!mac68k_hooks.proc_name)
        wr32(info + 40, 0), wr32(info + 44, kNoProcess);
    wr32(info + 48, 0);                                 /* processLaunchDate (ticks) */
    wr32(info + 52, 0);                                 /* processActiveTime */
    return noErr;
}

static void sp_OSDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = rd16(sp);
    const struct seltrap *st = sel_args(t, sp, 0xA88F, sel, "_OSDispatch (Process Manager)");
    if (!st)
        return;
    uint32_t b = sp + 2, res = 0;
    switch (sel) {
    case 0x15: {                                        /* TempMaxMem(VAR grow): Size */
        Size grow = 0;
        res = (uint32_t)MaxMem(&grow);
        uint32_t g = rd32(b);
        if (g && arg_ptr(t, g, 4))
            wr32(g, (uint32_t)grow);
        break;
    }
    case 0x16: res = rd32(LM_ApplLimit); break;         /* TempTopMem */
    case 0x18: res = (uint32_t)FreeMem(); break;        /* TempFreeMem */
    case 0x1D: case 0x1E: case 0x1F: case 0x20: {       /* TempNewHandle, TempHLock/HUnlock/DisposeHandle */
        uint32_t rc = rd32(b);
        if (rc && !arg_ptr(t, rc, 2))
            return;
        THz z = GetZone();
        SetZone(ApplicationZone());
        Handle h = rd32(b + 4);
        switch (sel) {
        case 0x1D: res = NewHandle((Size)h); break;    /* the size, for TempNewHandle */
        case 0x1E: HLock(h); break;
        case 0x1F: HUnlock(h); break;
        case 0x20: DisposeHandle(h); break;
        }
        OSErr e = MemError();
        SetZone(z);
        if (rc)
            wr16(rc, (uint16_t)e);
        break;
    }
    case 0x37: case 0x39: {                             /* GetCurrentProcess, GetFrontProcess */
        uint32_t psn = rd32(b);
        if (!arg_ptr(t, psn, 8))
            return;
        pm_put(psn, sel == 0x37 ? pm_current() : pm_front());
        break;
    }
    case 0x38: {                                        /* GetNextProcess(VAR psn) */
        uint32_t psn = rd32(b);
        if (!arg_ptr(t, psn, 8))
            return;
        int from;
        if (rd32(psn) == 0 && rd32(psn + 4) == kNoProcess)
            from = -1;
        else if ((from = pm_of(psn)) < 0) {
            res = (uint16_t)paramErr;
            break;
        }
        int p = from + 1;
        while (p < 32 && !pm_exists(p))
            p++;
        if (p < 32)
            pm_put(psn, p);
        else {
            wr32(psn, 0), wr32(psn + 4, kNoProcess);
            res = (uint16_t)procNotFound;
        }
        break;
    }
    case 0x3A: {                                        /* GetProcessInformation(psn, info) */
        uint32_t psn = rd32(b + 4);
        if (!arg_ptr(t, psn, 8))
            return;
        int p = pm_of(psn);
        res = (uint16_t)(p < 0 ? procNotFound : pm_info(t, p, rd32(b)));
        break;
    }
    case 0x3B: case 0x3C: {                             /* SetFrontProcess, WakeUpProcess */
        uint32_t psn = rd32(b);
        if (!arg_ptr(t, psn, 8))
            return;
        int p = pm_of(psn);
        if (p < 0)
            res = (uint16_t)procNotFound;
        else if (sel == 0x3B && mac68k_hooks.proc_bring_front)
            mac68k_hooks.proc_bring_front(p);
        break;
    }
    case 0x3D: {                                        /* SameProcess(psn1, psn2, VAR result) */
        uint32_t r = rd32(b), p2 = rd32(b + 4), p1 = rd32(b + 8);
        if (!arg_ptr(t, r, 1) || !arg_ptr(t, p1, 8) || !arg_ptr(t, p2, 8))
            return;
        int a = pm_of(p1), c = pm_of(p2);
        if (a < 0 || c < 0)
            res = (uint16_t)procNotFound;
        else
            wr8(r, a == c);
        break;
    }
    }
    if (!t->failed)
        put_res(t, b + st->argbytes, st->resbytes, res);
}

/* ---- _TEDispatch: the styled TextEdit calls (textedit.h) ----
 * Arguments are in Pascal order, so the record is at the top of the
 * stack and the first parameter deepest. A TextStyle is tsFont, tsFace
 * and a filler byte, tsSize, tsColor (12 bytes). */
static bool te_ok(uint32_t te) { return te && deref(te) && GetHandleSize(te) >= teLineStarts + 2; }

static void get_textstyle(uint32_t a, TextStyle *ts)
{
    *ts = (TextStyle){ (int16_t)rd16(a), rd8(a + 2), (int16_t)rd16(a + 4), { rd16(a + 6), rd16(a + 8), rd16(a + 10) } };
}

static void put_textstyle(uint32_t a, const TextStyle *ts)
{
    wr16(a, (uint16_t)ts->tsFont);
    wr8(a + 2, ts->tsFace);
    wr8(a + 3, 0);
    wr16(a + 4, (uint16_t)ts->tsSize);
    wr16(a + 6, ts->tsColor.red), wr16(a + 8, ts->tsColor.green), wr16(a + 10, ts->tsColor.blue);
}

static void sp_TEDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = rd16(sp);
    const struct seltrap *st = sel_args(t, sp, 0xA83D, sel, "_TEDispatch (styled TextEdit)");
    if (!st)
        return;
    uint32_t b = sp + 2, res = 0, te = rd32(b);
    if (!te_ok(te)) {
        bad(t, "a TextEdit record that isn't one");
        return;
    }
    TextStyle ts, ts2;
    switch (sel) {
    case 0x00: TEStylePaste(te); break;
    case 0x01: {                                        /* TESetStyle(mode, newStyle, fRedraw) */
        uint32_t a = rd32(b + 6);
        if (!arg_ptr(t, a, 12))
            return;
        get_textstyle(a, &ts);
        TESetStyle((int16_t)rd16(b + 10), &ts, rd8(b + 4) != 0, te);
        break;
    }
    case 0x02: {                                        /* TEReplaceStyle(mode, oldStyle, newStyle, fRedraw) */
        uint32_t n = rd32(b + 6), o = rd32(b + 10);
        if (!arg_ptr(t, n, 12) || !arg_ptr(t, o, 12))
            return;
        get_textstyle(o, &ts);
        get_textstyle(n, &ts2);
        TEReplaceStyle((int16_t)rd16(b + 14), &ts, &ts2, rd8(b + 4) != 0, te);
        break;
    }
    case 0x03: {                                        /* TEGetStyle(offset, VAR style, VAR lineHeight, VAR fontAscent) */
        uint32_t fa = rd32(b + 4), lh = rd32(b + 8), a = rd32(b + 12);
        if (!arg_ptr(t, a, 12) || !arg_ptr(t, lh, 2) || !arg_ptr(t, fa, 2))
            return;
        int16_t h, asc;
        TEGetStyle((int16_t)rd16(b + 16), &ts, &h, &asc, te);
        put_textstyle(a, &ts);
        wr16(lh, (uint16_t)h);
        wr16(fa, (uint16_t)asc);
        break;
    }
    case 0x04: res = TEGetStyleHandle(te); break;
    case 0x05: TESetStyleHandle(rd32(b + 4), te); break;
    case 0x06: res = TEGetStyleScrapHandle(te); break;
    case 0x07: {                                        /* TEStyleInsert(text, length, hST) */
        int32_t len = (int32_t)rd32(b + 8);
        if (len <= 0)
            break;
        void *text = arg_ptr(t, rd32(b + 12), (uint32_t)len);
        if (!text)
            return;
        TEStyleInsert(text, len, rd32(b + 4), te);
        break;
    }
    case 0x08: {                                        /* TEGetPoint(offset): Point */
        Point p = TEGetPoint((int16_t)rd16(b + 4), te);
        res = (uint32_t)(uint16_t)p.v << 16 | (uint16_t)p.h;
        break;
    }
    case 0x09: res = (uint32_t)TEGetHeight((int32_t)rd32(b + 8), (int32_t)rd32(b + 4), te); break;
    case 0x0A: {                                        /* TEContinuousStyle(VAR mode, VAR style): Boolean */
        uint32_t a = rd32(b + 4), m = rd32(b + 8);
        if (!arg_ptr(t, m, 2) || !arg_ptr(t, a, 12))
            return;
        int16_t mode = (int16_t)rd16(m);
        res = TEContinuousStyle(&mode, &ts, te) ? 0x0100 : 0;     /* a Boolean: the high byte */
        wr16(m, (uint16_t)mode);
        put_textstyle(a, &ts);
        break;
    }
    case 0x0B:                                          /* TEUseStyleScrap(rangeStart, rangeEnd, newStyles, fRedraw) */
        TEUseStyleScrap((int32_t)rd32(b + 14), (int32_t)rd32(b + 10), rd32(b + 6), rd8(b + 4) != 0, te);
        break;
    case 0x0C: break;                                   /* TECustomHook: Ninefold's TextEdit calls no hooks */
    case 0x0D: res = (uint32_t)TENumStyles((int32_t)rd32(b + 8), (int32_t)rd32(b + 4), te); break;
    case 0x0E: res = 0; break;                          /* TEFeatureFlag: every feature off */
    }
    if (!t->failed)
        put_res(t, b + st->argbytes, st->resbytes, res);
}

/* OpenPort and InitPort: a b/w GrafPort in the application's memory */
static void sp_OpenPort(struct trapctx *t) { ARGS; POP(4); uint32_t p = rd32(sp); if (p && arg_ptr(t, p, kGrafPortSize)) OpenPort(p); }
static void sp_InitPort(struct trapctx *t) { ARGS; POP(4); uint32_t p = rd32(sp); if (p && arg_ptr(t, p, kGrafPortSize)) InitPort(p); }

/* ---- _AliasDispatch: FindFolder (Inside Macintosh: Files, "Finding
 * Directories"). Ninefold's System Folder is ninefold/ on the card, and
 * its special folders are folders inside it, made when asked for. The
 * folder types are the Multiversal Interfaces'. Other volumes have none. */
#define SYSTEM_FOLDER_DEFAULT "/boot/ninefold"
static const char *system_folder = SYSTEM_FOLDER_DEFAULT;
void mac68k_set_system_folder(const char *path) { system_folder = path ? path : SYSTEM_FOLDER_DEFAULT; }

static const struct { uint32_t type; const char *name; } special_folders[] = {
    { FOUR_CC('m', 'a', 'c', 's'), "" },                  /* kSystemFolderType: the System Folder itself */
    { FOUR_CC('p', 'r', 'e', 'f'), "Preferences" },
    { FOUR_CC('a', 'm', 'n', 'u'), "Indigo Menu Items" },
    { FOUR_CC('e', 'x', 't', 'n'), "Extensions" },
    { FOUR_CC('c', 't', 'r', 'l'), "Control Panels" },
    { FOUR_CC('s', 't', 'r', 't'), "Startup Items" },
    { FOUR_CC('f', 'o', 'n', 't'), "Fonts" },
    { FOUR_CC('t', 'e', 'm', 'p'), "Temporary Items" },
    { FOUR_CC('p', 'r', 'n', 't'), "PrintMonitor Documents" },
};
enum { kOnSystemDisk = -32768 };

static int16_t find_folder(int16_t vref, uint32_t type, bool create, int16_t *found_vref, int32_t *found_dir)
{
    const char *name = NULL;
    for (size_t i = 0; i < sizeof special_folders / sizeof special_folders[0]; i++)
        if (special_folders[i].type == type)
            name = special_folders[i].name;
    char path[256];
    int16_t sys_vref;
    int32_t parent;
    uint8_t n[64];
    if (fm_path_spec(system_folder, &sys_vref, &parent, n))
        return -35;                                     /* nsvErr: no System Folder */
    if (vref != kOnSystemDisk && vref != sys_vref)
        return -43;                                     /* fnfErr: other volumes have no special folders */
    if (!name)
        return -43;
    ksnprintf(path, sizeof path, *name ? "%s/%s" : "%s", system_folder, name);
    struct vfs_dirent d;
    if (vfs_stat(path, &d)) {
        if (!create)
            return -43;
        if (vfs_mkdir(path))
            return -36;                                 /* ioErr */
        fm_changed();
    } else if (!d.dir) {
        return -120;                                    /* dirNFErr: a file has its name */
    }
    *found_vref = sys_vref;
    *found_dir = fm_dir_id(path);
    return *found_dir ? 0 : -120;
}

enum { ALIAS_SIZE = 6 + 70 };                          /* userType, aliasSize, then the FSSpec */

static void sp_AliasDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xA823, sel, "_AliasDispatch");
    if (!st)
        return;
    uint32_t res = 0;
    switch (sel) {
    case 0x00: {                                        /* FindFolder(vRefNum, type, create, VAR vRefNum, VAR dirID) */
        uint32_t pdir = rd32(sp), pvref = rd32(sp + 4);
        if (!arg_ptr(t, pdir, 4) || !arg_ptr(t, pvref, 2))
            return;
        int16_t fv = 0;
        int32_t fd = 0;
        res = (uint16_t)find_folder((int16_t)rd16(sp + 14), rd32(sp + 10), rd16(sp + 8) != 0, &fv, &fd);
        wr16(pvref, (uint16_t)fv);
        wr32(pdir, (uint32_t)fd);
        break;
    }
    /* Aliases. An AliasRecord's public part is its userType (a long) and
     * aliasSize (a word); the rest is the Alias Manager's own (Inside
     * Macintosh: Files 4-6). Ninefold keeps the target's FSSpec there, so
     * an alias finds its file while it stays where it was: no search by
     * file ID or by name when it has moved. */
    case 0x02: case 0x08: {                             /* NewAlias(from, target, VAR alias), NewAliasMinimal(target, VAR alias) */
        uint32_t palias = rd32(sp), target = rd32(sp + 4);
        if (!arg_ptr(t, palias, 4) || !arg_spec(t, target))
            return;
        wr32(palias, 0);
        Handle h = NewHandleClear(ALIAS_SIZE);
        if (!h) {
            res = (uint16_t)memFullErr;
            break;
        }
        uint32_t a = deref(h);
        wr16(a + 4, ALIAS_SIZE);
        for (unsigned i = 0; i < 70; i++)
            wr8(a + 6 + i, rd8(target + i));
        wr32(palias, h);
        break;
    }
    case 0x03: {                                        /* ResolveAlias(from, alias, VAR target, VAR wasChanged) */
        uint32_t pchanged = rd32(sp), target = rd32(sp + 4);
        Handle h = rd32(sp + 8);
        if (!arg_ptr(t, pchanged, 1) || !arg_spec(t, target))
            return;
        if (!h || !deref(h) || GetHandleSize(h) < ALIAS_SIZE || rd16(deref(h) + 4) != ALIAS_SIZE) {
            res = (uint16_t)paramErr;
            break;
        }
        uint32_t a = deref(h);                          /* the name is in the handle: it is not moved here */
        res = (uint16_t)fm_make_spec(&t->app->fm, (int16_t)rd16(a + 6), (int32_t)rd32(a + 8), a + 12, target);
        wr8(pchanged, 0);
        break;
    }
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- _DialogDispatch: the dialog calls of System 7 ---- */

static void sp_DialogDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xAA68, sel, "_DialogDispatch");
    if (!st)
        return;
    uint32_t res = 0;
    switch (sel) {
    case 0x03: {                                        /* GetStdFilterProc(VAR proc) */
        uint32_t p = rd32(sp);
        if (!arg_ptr(t, p, 4))
            return;
        wr32(p, MAC68K_STDFILTER);
        break;
    }
    case 0x04: res = (uint16_t)SetDialogDefaultItem(rd32(sp + 2), (int16_t)rd16(sp)); break;
    case 0x05: res = (uint16_t)SetDialogCancelItem(rd32(sp + 2), (int16_t)rd16(sp)); break;
    case 0x06: break;                                   /* SetDialogTracksCursor: the I-beam always shows */
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- _ScriptUtil: the Script Manager, Roman script only ---- */
/* Days from 1 January 1904 <-> a civil date (proleptic Gregorian). */
static int64_t days_from_civil(int64_t y, int m, int d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468 - (-24107);      /* 1970 -> 1904 */
}
static void civil_from_days(int64_t z, int64_t *y, int *m, int *d)
{
    z += 719468 - 24107;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = yoe + era * 400 + (*m <= 2);
}

/* LongDateRec: era, year, month, day, hour, minute, second, dayOfWeek,
 * dayOfYear, weekOfYear, pm, res1..res3 (14 integers) */
static void long_secs_to_date(int64_t secs, uint32_t rec)
{
    int64_t days = secs >= 0 ? secs / 86400 : -((-secs + 86399) / 86400);
    int64_t rem = secs - days * 86400, y;
    int m, d;
    civil_from_days(days, &y, &m, &d);
    int64_t jan1 = days_from_civil(y, 1, 1);
    int doy = (int)(days - jan1) + 1;
    int dow = (int)(((days % 7) + 7 + 5) % 7) + 1;     /* 1 Jan 1904 was a Friday (6) */
    int16_t v[14] = { (int16_t)(y > 0 ? 0 : -1), (int16_t)y, (int16_t)m, (int16_t)d, (int16_t)(rem / 3600),
                      (int16_t)(rem / 60 % 60), (int16_t)(rem % 60), (int16_t)dow, (int16_t)doy,
                      (int16_t)((doy - 1) / 7 + 1), (int16_t)(rem >= 43200), 0, 0, 0 };
    for (int i = 0; i < 14; i++)
        wr16(rec + 2u * (uint32_t)i, (uint16_t)v[i]);
}
static int64_t long_date_to_secs(uint32_t rec)
{
    int64_t y = (int16_t)rd16(rec + 2);
    int m = (int16_t)rd16(rec + 4), d = (int16_t)rd16(rec + 6);
    y += (m - 1) / 12;                                  /* out-of-range fields carry, as on the Mac */
    m = (m - 1) % 12 + 1;
    if (m < 1) m += 12, y--;
    return (days_from_civil(y, m, 1) + d - 1) * 86400 + (int64_t)(int16_t)rd16(rec + 8) * 3600 +
           (int16_t)rd16(rec + 10) * 60 + (int16_t)rd16(rec + 12);
}

/* String2DateStatus */
enum { leftOverChars = 2, fatalDateTime = 0x8000, dateTimeNotFound = 0x8400 };

static int num_at(const uint8_t *s, int n, int *i)
{
    int v = -1;
    while (*i < n && s[*i] >= '0' && s[*i] <= '9')
        v = (v < 0 ? 0 : v * 10) + (s[(*i)++] - '0');
    return v;
}
static void skip_space(const uint8_t *s, int n, int *i) { while (*i < n && (s[*i] == ' ' || s[*i] == '\t')) (*i)++; }

/* "12/8/2026" or "12/8/26" (month, day, year: the US order) */
static uint16_t string_to_date(const uint8_t *s, int n, int *used, uint32_t rec)
{
    int i = 0, f[3];
    skip_space(s, n, &i);
    for (int k = 0; k < 3; k++) {
        if (k) {
            if (i >= n || (s[i] != '/' && s[i] != '-' && s[i] != '.'))
                return k == 0 ? dateTimeNotFound : fatalDateTime;
            i++;
        }
        if ((f[k] = num_at(s, n, &i)) < 0)
            return k == 0 ? dateTimeNotFound : fatalDateTime;
    }
    if (f[2] < 100)
        f[2] += f[2] < 40 ? 2000 : 1900;
    if (f[0] < 1 || f[0] > 12 || f[1] < 1 || f[1] > 31)
        return fatalDateTime;
    wr16(rec + 2, (uint16_t)f[2]), wr16(rec + 4, (uint16_t)f[0]), wr16(rec + 6, (uint16_t)f[1]);
    *used = i;
    return i < n ? leftOverChars : 0;
}

/* "1:05 PM", "13:05:30" */
static uint16_t string_to_time(const uint8_t *s, int n, int *used, uint32_t rec)
{
    int i = 0, f[3] = { 0, 0, 0 };
    skip_space(s, n, &i);
    if ((f[0] = num_at(s, n, &i)) < 0)
        return dateTimeNotFound;
    for (int k = 1; k < 3 && i < n && s[i] == ':'; k++) {
        i++;
        if ((f[k] = num_at(s, n, &i)) < 0)
            return fatalDateTime;
    }
    int j = i;
    skip_space(s, n, &j);
    if (j + 1 < n && (s[j + 1] == 'M' || s[j + 1] == 'm')) {
        uint8_t a = s[j] | 0x20;
        if (a == 'a' || a == 'p') {
            if (f[0] < 1 || f[0] > 12)
                return fatalDateTime;
            f[0] = f[0] % 12 + (a == 'p' ? 12 : 0);
            i = j + 2;
        }
    }
    if (f[0] > 23 || f[1] > 59 || f[2] > 59)
        return fatalDateTime;
    wr16(rec + 8, (uint16_t)f[0]), wr16(rec + 10, (uint16_t)f[1]), wr16(rec + 12, (uint16_t)f[2]);
    *used = i;
    return i < n ? leftOverChars : 0;
}

static bool word_char(uint8_t c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
}

static void sp_ScriptUtil(struct trapctx *t)
{
    ARGS;
    if (!ok_range(sp, 4)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    uint32_t sel = rd32(sp);
    unsigned resbytes = (sel >> 24) & 0x7f, argbytes = (sel >> 16) & 0xff, fn = sel & 0xffff;
    uint32_t b = sp + 4, res = 0;
    if (!ok_range(b, argbytes + resbytes)) {
        bad(t, "a stack pointer outside its memory");
        return;
    }
    #define I16(o) ((int16_t)rd16(b + (o)))
    switch (fn) {
    case 0x0000: case 0x0002: case 0x0006: break;      /* FontScript, IntlScript, FontToScript: smRoman */
    case 0x0004: break;                                 /* KeyScript */
    case 0x0008: res = (uint32_t)sm_get_manager_variable(I16(0)); break;
    case 0x000A: case 0x000E: break;                    /* Set...Variable: noErr, nothing changes */
    case 0x000C: res = (uint32_t)sm_get_script_variable(I16(2), I16(0)); break;
    case 0x0010: break;                                 /* CharByte: smSingleByte */
    case 0x0012: {                                      /* CharType(textBuf, offset) */
        int16_t off = I16(0);
        const uint8_t *p = arg_ptr(t, rd32(b + 2), off > 0 ? (uint32_t)off + 1u : 1u);
        if (!p)
            return;
        res = (uint16_t)sm_char_type(p, off < 0 ? 0 : off);
        break;
    }
    case 0x0014: {                                      /* Pixel2Char(text, len, slop, pixelWidth, VAR leadingEdge) */
        int16_t len = I16(8);
        uint32_t le = rd32(b);
        const uint8_t *p = len > 0 ? arg_ptr(t, rd32(b + 10), (uint32_t)len) : (const uint8_t *)"";
        if (t->failed || (le && !arg_ptr(t, le, 1)))
            return;
        bool lead = false;
        res = (uint16_t)sm_pixel_to_char(p, len < 0 ? 0 : len, I16(4), &lead);
        if (le)
            wr8(le, lead);
        break;
    }
    case 0x0016: {                                      /* Char2Pixel(text, len, slop, offset, direction) */
        int16_t len = I16(6);
        const uint8_t *p = len > 0 ? arg_ptr(t, rd32(b + 8), (uint32_t)len) : (const uint8_t *)"";
        if (t->failed)
            return;
        res = (uint16_t)sm_char_to_pixel(p, len < 0 ? 0 : len, I16(2));
        break;
    }
    case 0x0018: {                                      /* Transliterate(src, dst, target, srcMask) */
        Handle src = rd32(b + 10), dst = rd32(b + 6);
        uint16_t target = rd16(b + 4);
        if (!src || !dst || !deref(src)) {
            res = (uint16_t)paramErr;
            break;
        }
        Size n = GetHandleSize(src);
        SetHandleSize(dst, n);
        if (MemError()) {
            res = (uint16_t)MemError();
            break;
        }
        uint8_t *d = HandleBytes(dst);
        const uint8_t *s0 = HandleBytes(src);
        for (Size i = 0; i < n; i++) {
            uint8_t c = s0[i];
            if ((target & 0x8000) && c >= 'a' && c <= 'z') c -= 32;          /* smTransUpper */
            if ((target & 0x4000) && c >= 'A' && c <= 'Z') c += 32;          /* smTransLower */
            d[i] = c;
        }
        break;
    }
    case 0x001A: {                                      /* FindWord(text, len, offset, leadingEdge, breaks, offsets) */
        int16_t len = I16(12), off = I16(10);
        bool lead = rd8(b + 8) != 0;
        uint32_t ot = rd32(b);
        const uint8_t *p = len > 0 ? arg_ptr(t, rd32(b + 14), (uint32_t)len) : (const uint8_t *)"";
        if (t->failed || !arg_ptr(t, ot, 12))
            return;
        if (len < 0) len = 0;
        int c = lead ? off : off - 1;                   /* the character the offset is on */
        if (c < 0) c = 0;
        if (c >= len) c = len - 1;
        int s = c, e = c + 1;
        if (len == 0)
            s = e = 0;
        else if (word_char(p[c])) {
            while (s > 0 && word_char(p[s - 1])) s--;
            while (e < len && word_char(p[e])) e++;
        } else if (p[c] == ' ' || p[c] == '\t') {
            while (s > 0 && (p[s - 1] == ' ' || p[s - 1] == '\t')) s--;
            while (e < len && (p[e] == ' ' || p[e] == '\t')) e++;
        }
        for (int i = 0; i < 6; i++)
            wr16(ot + 2u * (uint32_t)i, 0);
        wr16(ot, (uint16_t)s), wr16(ot + 2, (uint16_t)e);
        break;
    }
    case 0x001C: {                                      /* HiliteText(text, len, first, second, offsets) */
        uint32_t ot = rd32(b);
        if (!arg_ptr(t, ot, 12))
            return;
        int16_t a = I16(6), c = I16(4);
        for (int i = 0; i < 6; i++)
            wr16(ot + 2u * (uint32_t)i, 0);
        wr16(ot, (uint16_t)(a < c ? a : c)), wr16(ot + 2, (uint16_t)(a < c ? c : a));
        break;
    }
    case 0x001E: {                                      /* DrawJust(text, len, slop): slop ignored */
        int16_t len = I16(2);
        if (len > 0) {
            const uint8_t *p = arg_ptr(t, rd32(b + 4), (uint32_t)len);
            if (!p)
                return;
            DrawText(p, 0, len);
        }
        break;
    }
    case 0x0020: {                                      /* MeasureJust(text, len, slop, charLocs) */
        int16_t len = I16(6);
        if (len < 0) len = 0;
        const uint8_t *p = len ? arg_ptr(t, rd32(b + 8), (uint32_t)len) : (const uint8_t *)"";
        uint32_t locs = rd32(b);
        if (t->failed || !arg_ptr(t, locs, 2u * (uint32_t)len + 2u))
            return;
        for (int16_t i = 0; i <= len; i++)
            wr16(locs + 2u * (uint32_t)i, (uint16_t)TextWidth(p, 0, i));
        break;
    }
    case 0x0028: {                                      /* VisibleLength(text, len): without trailing blanks */
        int32_t len = (int32_t)rd32(b);
        if (len <= 0)
            break;
        const uint8_t *p = arg_ptr(t, rd32(b + 4), (uint32_t)len);
        if (!p)
            return;
        while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t' || p[len - 1] == '\r'))
            len--;
        res = (uint32_t)len;
        break;
    }
    case 0xFFDE: {                                      /* TruncText(width, text, VAR length, where) */
        uint32_t lp = rd32(b + 2);
        if (!arg_ptr(t, lp, 2))
            return;
        int16_t len = (int16_t)rd16(lp);
        uint8_t *p = len > 0 ? arg_ptr(t, rd32(b + 6), (uint32_t)len) : (uint8_t *)G(0);
        if (t->failed)
            return;
        if (len < 0) len = 0;
        res = (uint16_t)sm_trunc_text(I16(10), p, &len, I16(0));
        wr16(lp, (uint16_t)len);
        break;
    }
    case 0xFFE0: {                                      /* TruncString(width, VAR s, where) */
        uint8_t *s = (uint8_t *)arg_pstr(t, rd32(b + 2));
        if (!s)
            return;
        int16_t len = s[0];
        res = (uint16_t)sm_trunc_text(I16(6), s + 1, &len, I16(0));
        s[0] = (uint8_t)len;
        break;
    }
    case 0xFFF0: {                                      /* LongSecondsToDate(VAR secs, VAR rec) */
        uint32_t sa = rd32(b + 4), ra = rd32(b);
        if (!arg_ptr(t, sa, 8) || !arg_ptr(t, ra, 28))
            return;
        long_secs_to_date((int64_t)((uint64_t)rd32(sa) << 32 | rd32(sa + 4)), ra);
        break;
    }
    case 0xFFF2: {                                      /* LongDateToSeconds(rec, VAR secs) */
        uint32_t ra = rd32(b + 4), sa = rd32(b);
        if (!arg_ptr(t, sa, 8) || !arg_ptr(t, ra, 28))
            return;
        uint64_t v = (uint64_t)long_date_to_secs(ra);
        wr32(sa, (uint32_t)(v >> 32)), wr32(sa + 4, (uint32_t)v);
        break;
    }
    case 0xFFF4: case 0xFFF6: {                         /* StringToTime / StringToDate */
        int32_t len = (int32_t)rd32(b + 12);
        uint32_t rec = rd32(b), usedp = rd32(b + 4);
        if (len < 0) len = 0;
        if (len > 255) len = 255;
        const uint8_t *p = len ? arg_ptr(t, rd32(b + 16), (uint32_t)len) : (const uint8_t *)"";
        if (t->failed || !arg_ptr(t, rec, 28) || (usedp && !arg_ptr(t, usedp, 4)))
            return;
        int used = 0;
        res = fn == 0xFFF6 ? string_to_date(p, len, &used, rec) : string_to_time(p, len, &used, rec);
        if (usedp)
            wr32(usedp, (uint32_t)used);
        break;
    }
    case 0xFFF8: break;                                 /* InitDateCache: nothing to cache */
    default:
        t->failed = true;
        end_app(t->app, "it called the Script Manager routine $%08X, which Ninefold doesn't have", sel);
        return;
    }
    #undef I16
    if (!t->failed)
        put_res(t, b + argbytes, resbytes, res);
}

/* ---- small Toolbox traps ---- */
/* PROCEDURE DragControl(c: ControlHandle; startPt: Point; limitRect, slopRect: Rect; axis: INTEGER) */
static void sp_DragControl(struct trapctx *t)
{
    ARGS;
    POP(18);
    int16_t axis = (int16_t)rd16(sp);
    Rect slop, limit, r;
    if (!arg_in(t, rd32(sp + 2), 8, &slop, sizeof slop, get_rect) ||
        !arg_in(t, rd32(sp + 6), 8, &limit, sizeof limit, get_rect))
        return;
    Point start = arg_pt(sp + 10);
    ControlHandle c = rd32(sp + 14);
    if (!c || !deref(c))
        return;
    GetControlBounds(c, &r);
    RgnHandle rgn = NewRgn();
    SetRectRgn(rgn, r.left, r.top, r.right, r.bottom);
    uint32_t d = (uint32_t)DragGrayRgn(rgn, start, &limit, &slop, axis);
    DisposeRgn(rgn);
    if (d != 0x80008000u && d != 0)
        MoveControl(c, (int16_t)(r.left + (int16_t)(d & 0xffff)), (int16_t)(r.top + (int16_t)(d >> 16)));
}

/* Resources stay where the Resource Manager put them: nothing to preload. */
static void sp_CouldDialog(struct trapctx *t) { ARGS; POP(2); }
static void sp_FreeDialog(struct trapctx *t) { ARGS; POP(2); }
static void sp_CouldAlert(struct trapctx *t) { ARGS; POP(2); }
static void sp_FreeAlert(struct trapctx *t) { ARGS; POP(2); }
static void sp_ErrorSound(struct trapctx *t) { ARGS; POP(4); }    /* alerts beep with SysBeep */

/* PROCEDURE PackBits(VAR srcPtr, dstPtr: Ptr; srcBytes: INTEGER)
 * Runs of 2 or more equal bytes become (1 - n, byte); the rest literal
 * groups (n - 1, bytes), at most 128 bytes each. */
static void sp_PackBits(struct trapctx *t)
{
    ARGS;
    POP(10);
    int16_t n = (int16_t)rd16(sp);
    uint32_t dpp = rd32(sp + 2), spp = rd32(sp + 6);
    if (!arg_ptr(t, dpp, 4) || !arg_ptr(t, spp, 4) || n <= 0)
        return;
    uint32_t s = rd32(spp), d = rd32(dpp);
    if (!arg_ptr(t, s, (uint32_t)n) || !arg_ptr(t, d, (uint32_t)n + ((uint32_t)n + 127) / 128))
        return;
    uint32_t end = s + (uint32_t)n;
    while (s < end) {
        uint32_t run = 1;
        while (s + run < end && run < 128 && rd8(s + run) == rd8(s))
            run++;
        if (run >= 2) {
            wr8(d++, (uint8_t)(1 - (int)run));
            wr8(d++, rd8(s));
            s += run;
            continue;
        }
        uint32_t lit = 1;                               /* up to the next run of 2 */
        while (s + lit < end && lit < 128 && !(s + lit + 1 < end && rd8(s + lit) == rd8(s + lit + 1)))
            lit++;
        wr8(d++, (uint8_t)(lit - 1));
        for (uint32_t i = 0; i < lit; i++)
            wr8(d++, rd8(s + i));
        s += lit;
    }
    wr32(spp, s), wr32(dpp, d);
}

/* PROCEDURE UnpackBits(VAR srcPtr, dstPtr: Ptr; dstBytes: INTEGER) */
static void sp_UnpackBits(struct trapctx *t)
{
    ARGS;
    POP(10);
    int16_t n = (int16_t)rd16(sp);
    uint32_t dpp = rd32(sp + 2), spp = rd32(sp + 6);
    if (!arg_ptr(t, dpp, 4) || !arg_ptr(t, spp, 4) || n <= 0)
        return;
    uint32_t s = rd32(spp), d = rd32(dpp);
    if (!arg_ptr(t, d, (uint32_t)n))
        return;
    uint32_t end = d + (uint32_t)n;
    while (d < end) {
        if (!arg_ptr(t, s, 2))
            return;
        int8_t k = (int8_t)rd8(s++);
        if (k == -128)
            continue;                                   /* no-op */
        uint32_t cnt = k < 0 ? (uint32_t)(1 - k) : (uint32_t)k + 1u;
        if (cnt > end - d)
            cnt = end - d;
        if (k < 0) {
            uint8_t v = rd8(s++);
            for (uint32_t i = 0; i < cnt; i++)
                wr8(d++, v);
        } else {
            if (!arg_ptr(t, s, cnt))
                return;
            for (uint32_t i = 0; i < cnt; i++)
                wr8(d++, rd8(s++));
            s += (uint32_t)k + 1u - cnt;
        }
    }
    wr32(spp, s), wr32(dpp, d);
}

/* PROCEDURE StuffHex(thingPtr: Ptr; s: Str255) */
static void sp_StuffHex(struct trapctx *t)
{
    ARGS;
    POP(8);
    const uint8_t *s = arg_pstr(t, rd32(sp));
    if (!s)
        return;
    uint32_t n = s[0] / 2u;
    uint32_t d = rd32(sp + 4);
    if (!n || !arg_ptr(t, d, n))
        return;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t v = 0;
        for (int k = 0; k < 2; k++) {
            uint8_t c = s[1 + 2 * i + (uint32_t)k];
            v = (uint8_t)(v << 4 | (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                                    c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0));
        }
        wr8(d + i, v);
    }
}

/* FUNCTION KeyTranslate(transData: Ptr; keycode: INTEGER; VAR state: LONGINT): LONGINT
 * The US keyboard (Ninefold's own table, the published virtual key codes):
 * the character goes in the low byte; there are no dead keys. */
static uint8_t us_key(unsigned vk, unsigned mods)
{
    static const char plain[0x33] = "asdfhgzxcv\xa4" "bqweryt123465=97-80]ou[ip\rlj'k;\\,/nm.\t `";
    static const char shift[0x33] = "ASDFHGZXCV\xb1" "BQWERYT!@#$^%+(&_*)}OU{IP\rLJ\"K:|<?NM>\t ~";
    bool sh = mods & 0x02, caps = mods & 0x04, ctrl = mods & 0x10;
    uint8_t c;
    if (vk < 0x33) {
        c = (uint8_t)(sh ? shift[vk] : plain[vk]);
        if (caps && c >= 'a' && c <= 'z')
            c -= 32;
        if (ctrl && ((c | 0x20) >= 'a' && (c | 0x20) <= 'z'))
            c &= 0x1f;
        return c;
    }
    switch (vk) {
    case 0x33: return 0x08;                             /* delete */
    case 0x35: case 0x47: return 0x1b;                  /* escape, clear */
    case 0x4c: return 0x03;                             /* enter */
    case 0x41: return '.';
    case 0x43: return '*';
    case 0x45: return '+';
    case 0x4b: return '/';
    case 0x4e: return '-';
    case 0x51: return '=';
    case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: case 0x58: case 0x59:
        return (uint8_t)('0' + vk - 0x52);
    case 0x5b: return '8';
    case 0x5c: return '9';
    case 0x72: return 0x05;                             /* help */
    case 0x73: return 0x01;                             /* home */
    case 0x74: return 0x0b;                             /* page up */
    case 0x75: return 0x7f;                             /* forward delete */
    case 0x77: return 0x04;                             /* end */
    case 0x79: return 0x0c;                             /* page down */
    case 0x7b: return 0x1c;                             /* arrows */
    case 0x7c: return 0x1d;
    case 0x7d: return 0x1f;
    case 0x7e: return 0x1e;
    case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x67: case 0x69:
    case 0x6b: case 0x6d: case 0x6f: case 0x71: case 0x76: case 0x78: case 0x7a:
        return 0x10;                                    /* function keys */
    }
    return 0;
}

static void sp_KeyTranslate(struct trapctx *t)
{
    ARGS;
    POP(10);
    uint32_t state = rd32(sp), data = rd32(sp + 6);
    uint16_t code = rd16(sp + 4);
    if (state && !arg_ptr(t, state, 4))
        return;
    uint32_t st = state ? rd32(state) : 0, r = 0;
    if (data && data < guest_size && guest_size - data >= 260 && rd16(data) == 2) {
        uint32_t len = MIN(guest_size - data, 65536u);
        r = kchr_translate(Gn(data, len), len, code, &st);
    }
    if (!r && !st)
        r = us_key(code & 0x7f, code >> 8);
    if (state)
        wr32(state, st);
    wr32(t->sp, r);
}

/* Microseconds: A0 the high long, D0 the low */
static void os_microseconds(struct m68k_cpu *c)
{
    uint64_t us = em_hooks.now_us ? em_hooks.now_us() : (uint64_t)TickCount() * 1000000u / 60u;
    c->a[0] = (uint32_t)(us >> 32);
    c->d[0] = (uint32_t)us;
}
