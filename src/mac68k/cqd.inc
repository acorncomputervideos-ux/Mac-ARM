/*
 * Colour QuickDraw for applications: colour ports and PixMaps, the screen
 * device (GDevice), offscreen graphics worlds (_QDExtensions), the Color
 * Manager's conversions and the Palette Manager. Original code, written
 * from "Inside Macintosh: Imaging With QuickDraw" (chapters 4-6) and
 * "Advanced Color Imaging"; included by dispatch.c.
 *
 * Ninefold has one screen, 32 bits deep, direct colour. So there is one
 * GDevice, the main one, in the system heap, whose PixMap is the screen's.
 * Colour indexes on it are the colours themselves (Color2Index of an
 * RGBColor is $00RRGGBB, as on a Mac's direct device), and palettes change
 * no colour table: PmForeColor and PmBackColor take their colour from the
 * palette, and that is all they need to do.
 *
 * Offscreen worlds are 32 bits deep, or 1 bit when asked for 1; other
 * depths get 32 bits (QuickDraw draws at 1 and 32 only), and the PixMap
 * says so, so a program that reads its pixelSize sees the truth.
 */

enum { LM_MainDevice = 0x8A4, LM_DeviceList = 0x8A8, LM_TheGDevice = 0xCC8 };

/* GDevice fields (Imaging With QuickDraw 5-26) and attribute bits */
enum {
    GD_RefNum = 0, GD_ID = 2, GD_Type = 4, GD_ITable = 6, GD_ResPref = 10, GD_SearchProc = 12,
    GD_CompProc = 16, GD_Flags = 20, GD_PMap = 22, GD_RefCon = 26, GD_NextGD = 30, GD_Rect = 34,
    GD_Mode = 42, GD_CCBytes = 46, GD_CCDepth = 48, GD_CCXData = 50, GD_CCXMask = 54, GD_SIZE = 62,
};
enum { gdDevType = 0, ramInit = 10, mainScreen = 11, allInit = 12, screenDevice = 13, noDriver = 14,
       screenActive = 15 };
enum { directType = 2 };
enum { cDepthErr = -157, paletteHeader = 16, paletteEntry = 16 };

static Handle main_gdevice;

static Handle cqd_main_device(void)
{
    if (main_gdevice && deref(main_gdevice))
        return main_gdevice;
    PixMapHandle pm = qd_screen_pixmap();
    if (!pm || !deref(pm))
        return 0;
    THz z = GetZone();
    SetZone(SystemZone());
    Handle h = NewHandleClear(GD_SIZE);
    SetZone(z);
    if (!h)
        return 0;
    uint32_t g = deref(h);
    wr16(g + GD_Type, directType);
    wr16(g + GD_ResPref, 4);
    wr16(g + GD_Flags, (uint16_t)(1u << gdDevType | 1u << ramInit | 1u << mainScreen | 1u << allInit |
                                  1u << screenDevice | 1u << screenActive));
    wr32(g + GD_PMap, pm);
    memcpy(G(g + GD_Rect), G(deref(pm) + 6), 8);
    wr32(g + GD_Mode, 0x86);                    /* a 32-bit mode, as video drivers number them */
    main_gdevice = h;
    return h;
}

/* low memory, each time an application runs (mac68k_sync) */
static void cqd_sync(struct mac68k_app *app)
{
    Handle gd = cqd_main_device();
    wr32(LM_MainDevice, gd);
    wr32(LM_DeviceList, gd);
    if (!app->gdevice)
        app->gdevice = gd;
    wr32(LM_TheGDevice, app->gdevice);
}

static uint32_t cur_gdevice(void)
{
    uint32_t gd = rd32(LM_TheGDevice);
    return gd ? gd : cqd_main_device();
}

/* ---- ports and PixMaps ---- */
static uint32_t arg_port(struct trapctx *t, uint32_t p)
{
    if (!p || !arg_ptr(t, p, kGrafPortSize))
        return 0;
    return p;
}

static void sp_OpenCPort(struct trapctx *t) { ARGS; POP(4); uint32_t p = arg_port(t, rd32(sp)); if (p) OpenCPort(p); }
static void sp_InitCPort(struct trapctx *t) { ARGS; POP(4); uint32_t p = arg_port(t, rd32(sp)); if (p) InitCPort(p); }
static void sp_CloseCPort(struct trapctx *t) { ARGS; POP(4); uint32_t p = arg_port(t, rd32(sp)); if (p) CloseCPort(p); }

/* NewPixMap: a PixMap like the current device's, with no pixels yet */
static void sp_NewPixMap(struct trapctx *t)
{
    ARGS;
    Handle h = NewHandleClear(50);
    uint32_t gd = cur_gdevice();
    if (h && gd && rd32(deref(gd) + GD_PMap)) {
        uint32_t src = deref(rd32(deref(gd) + GD_PMap));
        memcpy(G(deref(h)), G(src), 50);
        wr32(deref(h), 0);                      /* baseAddr */
        wr16(deref(h) + 4, 0x8000);             /* rowBytes */
        memset(G(deref(h) + 6), 0, 8);          /* bounds */
    }
    t->app->qd_err = h ? noErr : memFullErr;
    put_res(t, sp, 4, h);
}

static bool pixmap_ok(uint32_t pm) { return pm && deref(pm) && GetHandleSize(pm) >= 50; }

static void sp_DisposePixMap(struct trapctx *t)
{
    ARGS;
    POP(4);
    uint32_t pm = rd32(sp);
    if (!pixmap_ok(pm))
        return;
    Handle ct = rd32(deref(pm) + 42);
    if (ct && !qd_shared_ctab(ct))
        DisposeHandle(ct);
    DisposeHandle(pm);
}

/* CopyPixMap: every field; the destination keeps its own colour table, with the source's colours */
static void sp_CopyPixMap(struct trapctx *t)
{
    ARGS;
    POP(8);
    uint32_t src = rd32(sp + 4), dst = rd32(sp);
    if (!pixmap_ok(src) || !pixmap_ok(dst))
        return;
    Handle dct = rd32(deref(dst) + 42), sct = rd32(deref(src) + 42);
    memcpy(G(deref(dst)), G(deref(src)), 50);
    if (dct && !qd_shared_ctab(dct) && sct && deref(sct)) {
        Size n = GetHandleSize(sct);
        SetHandleSize(dct, n);
        if (!MemError())
            memcpy(G(deref(dct)), G(deref(sct)), (size_t)n);
        wr32(deref(dst) + 42, dct);
    }
}

static void sp_SetPortPix(struct trapctx *t)
{
    ARGS;
    POP(4);
    if (pixmap_ok(rd32(sp)))
        SetPortPix(rd32(sp));
}

/* ---- the screen device ---- */
static void sp_GetMainDevice(struct trapctx *t) { ARGS; put_res(t, sp, 4, cqd_main_device()); }
static void sp_GetDeviceList(struct trapctx *t) { ARGS; put_res(t, sp, 4, cqd_main_device()); }
static void sp_GetGDevice(struct trapctx *t) { ARGS; put_res(t, sp, 4, cur_gdevice()); }
static void sp_GetNextDevice(struct trapctx *t) { ARGS; put_res(t, sp + 4, 4, 0); }    /* one screen */
static void sp_GetMaxDevice(struct trapctx *t) { ARGS; put_res(t, sp + 4, 4, cqd_main_device()); }

static void sp_SetGDevice(struct trapctx *t)
{
    ARGS;
    POP(4);
    uint32_t gd = rd32(sp);
    if (gd && !(deref(gd) && GetHandleSize(gd) >= GD_SIZE))
        return;
    t->app->gdevice = gd ? gd : cqd_main_device();
    wr32(LM_TheGDevice, t->app->gdevice);
}

static void sp_TestDeviceAttribute(struct trapctx *t)
{
    ARGS;
    uint32_t gd = rd32(sp + 2);
    int16_t attr = (int16_t)rd16(sp);
    bool r = gd && deref(gd) && GetHandleSize(gd) >= GD_SIZE && attr >= 0 && attr < 16 &&
             (rd16(deref(gd) + GD_Flags) >> attr & 1);
    put_res(t, sp + 6, 2, r ? 0x100 : 0);
}

static void sp_SetDeviceAttribute(struct trapctx *t)
{
    ARGS;
    POP(8);
    uint32_t gd = rd32(sp + 4);
    int16_t attr = (int16_t)rd16(sp + 2);
    bool v = rd8(sp) != 0;
    if (!gd || !deref(gd) || GetHandleSize(gd) < GD_SIZE || attr < 0 || attr > 15)
        return;
    uint16_t f = rd16(deref(gd) + GD_Flags);
    f = v ? (uint16_t)(f | 1u << attr) : (uint16_t)(f & ~(1u << attr));
    wr16(deref(gd) + GD_Flags, f);
}

/* PROCEDURE DeviceLoop(drawingRgn: RgnHandle; drawingProc: DeviceLoopDrawingProcPtr;
 *                      userData: LONGINT; flags: DeviceLoopFlags);
 * The drawing procedure runs once, for the one screen, at 32 bits:
 * PROCEDURE drawingProc(depth: INTEGER; deviceFlags: INTEGER; targetDevice: GDHandle; userData: LONGINT) */
static void sp_DeviceLoop(struct trapctx *t)
{
    ARGS;
    POP(16);
    uint32_t proc = rd32(sp + 8), user = rd32(sp + 4);
    Handle gd = cqd_main_device();
    if (!proc || !gd)
        return;
    uint32_t args[4] = { 32, rd16(deref(gd) + GD_Flags), gd, user };
    uint8_t sizes[4] = { 2, 2, 4, 4 };
    call68k(t->app, proc, 0, args, sizes, 4);
}

/* ---- the Color Manager ---- */
static uint32_t index_of(const RGBColor *c) { return (uint32_t)(c->red >> 8) << 16 | (uint32_t)(c->green >> 8) << 8 | (c->blue >> 8); }

static void sp_Color2Index(struct trapctx *t)
{
    ARGS;
    RGBColor c;
    if (!arg_in(t, rd32(sp), 6, &c, sizeof c, get_rgb))
        return;
    put_res(t, sp + 4, 4, index_of(&c));
}

static void sp_Index2Color(struct trapctx *t)
{
    ARGS;
    POP(8);
    uint32_t i = rd32(sp + 4), out = rd32(sp);
    RGBColor c = { (uint16_t)((i >> 16 & 0xff) * 0x101), (uint16_t)((i >> 8 & 0xff) * 0x101), (uint16_t)((i & 0xff) * 0x101) };
    if (out && arg_ptr(t, out, 6))
        put_rgb(out, &c);
}

static void sp_InvertColor(struct trapctx *t)
{
    ARGS;
    POP(4);
    uint32_t a = rd32(sp);
    RGBColor c;
    if (!arg_in(t, a, 6, &c, sizeof c, get_rgb))
        return;
    c.red = (uint16_t)~c.red, c.green = (uint16_t)~c.green, c.blue = (uint16_t)~c.blue;
    put_rgb(a, &c);
}

static void sp_RealColor(struct trapctx *t) { ARGS; put_res(t, sp + 4, 2, 0x100); }   /* every colour is exact */
static void sp_GetCTSeed(struct trapctx *t) { ARGS; put_res(t, sp, 4, qd_new_ctseed()); }
static void sp_QDError(struct trapctx *t) { ARGS; put_res(t, sp, 2, (uint16_t)t->app->qd_err); }

/* GetCTable: the application's (or the System's) 'clut', else a standard one */
static void sp_GetCTable(struct trapctx *t)
{
    ARGS;
    int16_t id = (int16_t)rd16(sp);
    Handle r = GetResource(FOUR_CC('c', 'l', 'u', 't'), id), h = 0;
    if (r && deref(r)) {
        Size n = GetHandleSize(r);
        h = NewHandle(n);
        if (h)
            memcpy(G(deref(h)), G(deref(r)), (size_t)n);
    } else {
        h = qd_std_ctab(id);
    }
    put_res(t, sp + 2, 4, h);
}

static void sp_DisposeCTable(struct trapctx *t)
{
    ARGS;
    POP(4);
    Handle h = rd32(sp);
    if (h && !qd_shared_ctab(h) && deref(h))
        DisposeHandle(h);
}

/* ---- colour icons ('cicn'; Imaging With QuickDraw 4-104) ----
 * The resource is a CIcon record (PixMap, mask BitMap, BitMap, iconData:
 * 82 bytes), then the mask's bits, the BitMap's bits, the colour table
 * and the pixel image. GetCIcon makes a CIcon handle holding the record
 * and the two sets of bits (iconMaskData), the colour table in its own
 * handle (pmTable) and the image in another (iconData). PlotCIcon points
 * the three baseAddrs at those and copies the PixMap through the mask. */
enum { CI_PMAP = 0, CI_MASK = 50, CI_BMAP = 64, CI_DATA = 78, CI_MASKDATA = 82 };

static uint32_t bits_bytes(uint32_t bm)        /* rowBytes x height of a BitMap or PixMap */
{
    int h = (int16_t)rd16(bm + 10) - (int16_t)rd16(bm + 6);
    return h > 0 ? (uint32_t)(rd16(bm + 4) & 0x3fff) * (uint32_t)h : 0;
}

static void sp_GetCIcon(struct trapctx *t)
{
    ARGS;
    int16_t id = (int16_t)rd16(sp);
    Handle r = GetResource(FOUR_CC('c', 'i', 'c', 'n'), id), ci = 0;
    uint32_t n = r && deref(r) ? (uint32_t)GetHandleSize(r) : 0;
    if (n >= CI_MASKDATA) {
        uint32_t p = deref(r);
        uint32_t masks = bits_bytes(p + CI_MASK), bms = bits_bytes(p + CI_BMAP), pix = bits_bytes(p + CI_PMAP);
        uint32_t ct = CI_MASKDATA + masks + bms, cts = n >= ct + 8 ? 8 + 8 * ((uint32_t)(int16_t)rd16(p + ct + 6) + 1) : 0;
        if (cts && rd16(p + CI_PMAP + 4) & 0x8000 && ct + cts + pix <= n) {
            ci = NewHandle((Size)(CI_MASKDATA + masks + bms));
            Handle cth = ci ? NewHandle((Size)cts) : 0, data = cth ? NewHandle((Size)pix) : 0;
            if (data) {
                p = deref(r);                   /* the heap may have moved it */
                memcpy(G(deref(ci)), G(p), CI_MASKDATA + masks + bms);
                memcpy(G(deref(cth)), G(p + ct), cts);
                memcpy(G(deref(data)), G(p + ct + cts), pix);
                uint32_t c = deref(ci);
                wr32(c + CI_PMAP + 42, cth);    /* pmTable */
                wr32(c + CI_DATA, data);
                wr32(c + CI_PMAP, 0);
                wr32(c + CI_MASK, 0);
                wr32(c + CI_BMAP, 0);
            } else {
                if (cth) DisposeHandle(cth);
                if (ci) DisposeHandle(ci);
                ci = 0;
            }
        }
    }
    t->app->qd_err = ci ? noErr : r ? memFullErr : resNotFound;
    put_res(t, sp + 2, 4, ci);
}

static bool cicon_ok(Handle ci)
{
    return ci && deref(ci) && GetHandleSize(ci) >= CI_MASKDATA &&
           (uint32_t)GetHandleSize(ci) >= CI_MASKDATA + bits_bytes(deref(ci) + CI_MASK) + bits_bytes(deref(ci) + CI_BMAP);
}

static void sp_PlotCIcon(struct trapctx *t)
{
    ARGS;
    POP(8);
    Handle ci = rd32(sp);
    Rect r;
    if (!cicon_ok(ci) || !arg_in(t, rd32(sp + 4), 8, &r, sizeof r, get_rect))
        return;
    GrafPtr port;
    GetPort(&port);
    if (!port)
        return;
    Handle data = rd32(deref(ci) + CI_DATA), ct = rd32(deref(ci) + CI_PMAP + 42);
    bool colour = data && deref(data) && ct && deref(ct) &&
                  (uint32_t)GetHandleSize(data) >= bits_bytes(deref(ci) + CI_PMAP);
    uint8_t s0 = HGetState(ci), s1 = colour ? HGetState(data) : 0;
    HLock(ci);
    if (colour)
        HLock(data);
    uint32_t c = deref(ci), maskbits = c + CI_MASKDATA;
    wr32(c + CI_MASK, maskbits);
    wr32(c + CI_BMAP, maskbits + bits_bytes(c + CI_MASK));
    Rect mb, sb;
    get_rect(c + CI_MASK + 6, &mb);
    uint32_t src = c + CI_BMAP;                 /* no image: the black-and-white one */
    if (colour) {
        wr32(c + CI_PMAP, deref(data));
        src = c + CI_PMAP;
    }
    get_rect(src + 6, &sb);
    if (rd16(c + CI_MASK + 4) & 0x3fff)
        CopyMask(src, c + CI_MASK, port + 2, &sb, &mb, &r);
    else
        CopyBits(src, port + 2, &sb, &r, srcCopy, 0);
    HSetState(ci, s0);
    if (colour)
        HSetState(data, s1);
}

static void sp_DisposeCIcon(struct trapctx *t)
{
    ARGS;
    POP(4);
    Handle ci = rd32(sp);
    if (!cicon_ok(ci))
        return;
    Handle data = rd32(deref(ci) + CI_DATA), ct = rd32(deref(ci) + CI_PMAP + 42);
    if (data && deref(data))
        DisposeHandle(data);
    if (ct && !qd_shared_ctab(ct) && deref(ct))
        DisposeHandle(ct);
    DisposeHandle(ci);
}

/* the port's GrafVars (a colour port's grafVars handle: rgbOpColor, rgbHiliteColor, ...) */
static void grafvars_rgb(struct trapctx *t, unsigned off)
{
    ARGS;
    POP(4);
    RGBColor c;
    GrafPtr p = qd_port();
    if (!arg_in(t, rd32(sp), 6, &c, sizeof c, get_rgb) || !p || !qd_is_color_port(p))
        return;
    Handle gv = rd32(p + cpGrafVars);
    if (gv && deref(gv) && GetHandleSize(gv) >= 12)
        put_rgb(deref(gv) + off, &c);
}
static void sp_OpColor(struct trapctx *t) { grafvars_rgb(t, 0); }
static void sp_HiliteColor(struct trapctx *t) { grafvars_rgb(t, 6); }

/* _PaletteDispatch: HasDepth, SetDepth, PMgrVersion and Entry2Index (the
 * index on the current device of the current port's palette's entry: on
 * Ninefold's direct device, the colour itself) */
static RGBColor entry_color(struct mac68k_app *app, int16_t entry);

static void sp_PaletteDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xffff;
    const struct seltrap *st = sel_args(t, sp, 0xAAA2, sel, "_PaletteDispatch");
    if (!st)
        return;
    uint32_t res = 0;
    switch (sel) {
    case 0x0A14: {                                      /* HasDepth: 32 bits only */
        int16_t depth = (int16_t)rd16(sp + 4);
        res = depth == 32 || depth == 0 ? 0x86 : 0;     /* the mode, or 0 */
        break;
    }
    case 0x0A13:                                        /* SetDepth: the screen's depth is fixed */
        res = rd16(sp + 4) == 32 ? noErr : (uint16_t)cDepthErr;
        break;
    case 0x0015: res = 0x0202; break;                   /* PMgrVersion */
    case 0x0000: {                                      /* Entry2Index */
        RGBColor c = entry_color(t->app, (int16_t)rd16(sp));
        res = index_of(&c);
        break;
    }
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- offscreen graphics worlds ---- */
enum { gwPixPurge = 1, gwNoNewDevice = 2, gwUseTempMem = 4, gwKeepLocal = 8,
       gwReallocPix = 1, gwPixelsLocked = 0x80, gwFlagErr = 0x80000000u };

static bool is_gworld(uint32_t p) { return p && qd_is_color_port(p); }

static GWorldPtr new_gworld(struct trapctx *t, int16_t depth, uint32_t rectp, OSErr *e)
{
    Rect r;
    if (!arg_in(t, rectp, 8, &r, sizeof r, get_rect)) {
        *e = paramErr;
        return 0;
    }
    if (r.right <= r.left || r.bottom <= r.top) {
        *e = paramErr;
        return 0;
    }
    GWorldPtr gw = qd_new_gworld_depth(&r, depth == 1 ? 1 : 32);
    *e = gw ? noErr : memFullErr;
    return gw;
}

static void sp_QDExtensions(struct trapctx *t)
{
    ARGS;
    uint32_t sel = t->app->cpu.d[0];
    const struct seltrap *st = sel_args(t, sp, 0xAB1D, sel, "_QDExtensions (offscreen graphics worlds)");
    if (!st)
        return;
    uint32_t res = 0;
    switch (sel) {
    case 0x00160000: {                                  /* NewGWorld */
        uint32_t out = rd32(sp + 18);
        OSErr e = noErr;
        if (!out || !arg_ptr(t, out, 4))
            return;
        GWorldPtr gw = new_gworld(t, (int16_t)rd16(sp + 16), rd32(sp + 12), &e);
        if (t->failed)
            return;
        wr32(out, gw);
        t->app->qd_err = e;
        res = (uint16_t)e;
        break;
    }
    case 0x00160003: {                                  /* UpdateGWorld */
        uint32_t out = rd32(sp + 18);
        if (!out || !arg_ptr(t, out, 4))
            return;
        uint32_t gw = rd32(out);
        int16_t depth = (int16_t)rd16(sp + 16);
        Rect r;
        if (!arg_in(t, rd32(sp + 12), 8, &r, sizeof r, get_rect))
            return;
        if (!is_gworld(gw)) {
            res = gwFlagErr;
            break;
        }
        PixMapHandle pm = GetGWorldPixMap(gw);
        Rect b;
        get_rect(deref(pm) + 6, &b);
        int have = rd16(deref(pm) + 32), want = depth == 1 ? 1 : depth == 0 ? have : 32;
        if (have == want && b.right - b.left == r.right - r.left && b.bottom - b.top == r.bottom - r.top) {
            put_rect(deref(pm) + 6, &r);                 /* the same pixels, new coordinates */
            put_rect(gw + gpPortRect, &r);
            RectRgn(rd32(gw + gpVisRgn), &r);
            break;
        }
        GrafPtr save = qd_port();
        OSErr e = noErr;
        GWorldPtr n = new_gworld(t, (int16_t)want, rd32(sp + 12), &e);
        if (!n) {
            t->app->qd_err = e;
            res = gwFlagErr;
            break;
        }
        qd_dispose_gworld(gw);
        wr32(out, n);
        SetPort(save == gw ? n : save);
        res = gwReallocPix;
        break;
    }
    case 0x00040004: {                                  /* DisposeGWorld */
        uint32_t gw = rd32(sp);
        if (!is_gworld(gw) || !arg_ptr(t, gw, kGrafPortSize))
            return;
        if (qd_port() == gw)
            SetPort(0);
        qd_dispose_gworld(gw);
        break;
    }
    case 0x00080005: {                                  /* GetGWorld(VAR port, VAR gdh) */
        uint32_t pp = rd32(sp + 4), gp = rd32(sp);
        if (pp && arg_ptr(t, pp, 4))
            wr32(pp, qd_port());
        if (gp && arg_ptr(t, gp, 4))
            wr32(gp, cur_gdevice());
        break;
    }
    case 0x00080006: {                                  /* SetGWorld(port, gdh) */
        uint32_t p = rd32(sp + 4), gd = rd32(sp);
        if (p && !arg_ptr(t, p, kGrafPortSize))
            return;
        SetPort(p);
        if (gd && !is_gworld(p)) {
            t->app->gdevice = gd;
            wr32(LM_TheGDevice, gd);
        }
        break;
    }
    case 0x00040001: res = 0x100; break;                /* LockPixels: they never move */
    case 0x0004000D: res = gwPixelsLocked; break;       /* GetPixelsState */
    case 0x0004000F: {                                  /* GetPixBaseAddr */
        uint32_t pm = rd32(sp);
        res = pixmap_ok(pm) ? rd32(deref(pm)) : 0;
        break;
    }
    case 0x00040012: res = cqd_main_device(); break;    /* GetGWorldDevice */
    case 0x00040013: res = 0x100; break;                /* QDDone: drawing is never deferred */
    case 0x00000014: res = 0x00000130; break;           /* OffscreenVersion */
    case 0x00040016: res = 0x100; break;                /* PixMap32Bit */
    case 0x00040017: {                                  /* GetGWorldPixMap */
        uint32_t gw = rd32(sp);
        res = is_gworld(gw) && arg_ptr(t, gw, kGrafPortSize) ? GetGWorldPixMap(gw) : 0;
        break;
    }
    default:                                            /* nothing to do: Unlock, purging, the ...Changed calls */
        break;
    }
    if (!t->failed)
        put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- the Palette Manager ---- */
static void sp_InitPalettes(struct trapctx *t) { (void)t; }

static uint32_t palette_entries(uint32_t pal)
{
    if (!pal || !deref(pal) || GetHandleSize(pal) < paletteHeader)
        return 0;
    uint32_t n = rd16(deref(pal));
    uint32_t room = (uint32_t)(GetHandleSize(pal) - paletteHeader) / paletteEntry;
    return n < room ? n : room;
}

static void sp_NewPalette(struct trapctx *t)
{
    ARGS;
    int16_t entries = (int16_t)rd16(sp + 8), usage = (int16_t)rd16(sp + 2), tol = (int16_t)rd16(sp);
    Handle ct = rd32(sp + 4);
    if (entries < 0)
        entries = 0;
    Handle pal = NewHandleClear(paletteHeader + paletteEntry * (Size)entries);
    if (pal) {
        wr16(deref(pal), (uint16_t)entries);
        int ctn = ct && deref(ct) && GetHandleSize(ct) >= 8 ? (int16_t)rd16(deref(ct) + 6) + 1 : 0;
        if (ct && ctn > (GetHandleSize(ct) - 8) / 8)
            ctn = (int)((GetHandleSize(ct) - 8) / 8);
        for (int i = 0; i < entries; i++) {
            uint32_t e = deref(pal) + paletteHeader + paletteEntry * (uint32_t)i;
            if (i < ctn)
                memcpy(G(e), G(deref(ct) + 8 + 8 * (uint32_t)i + 2), 6);
            wr16(e + 6, (uint16_t)usage);
            wr16(e + 8, (uint16_t)tol);
        }
    }
    put_res(t, sp + 10, 4, pal);
}

static void sp_GetNewPalette(struct trapctx *t)
{
    ARGS;
    Handle r = GetResource(FOUR_CC('p', 'l', 't', 't'), (int16_t)rd16(sp)), h = 0;
    if (r && deref(r)) {
        Size n = GetHandleSize(r);
        h = NewHandle(n);
        if (h)
            memcpy(G(deref(h)), G(deref(r)), (size_t)n);
    }
    put_res(t, sp + 2, 4, h);
}

static int palette_slot(struct mac68k_app *app, uint32_t win, bool make)
{
    int free_slot = -1;
    for (int i = 0; i < 16; i++) {
        if (app->palettes[i].win == win && app->palettes[i].pal)
            return i;
        if (!app->palettes[i].pal && free_slot < 0)
            free_slot = i;
    }
    return make ? free_slot : -1;
}

static void sp_DisposePalette(struct trapctx *t)
{
    ARGS;
    POP(4);
    uint32_t pal = rd32(sp);
    if (!pal || !deref(pal))
        return;
    for (int i = 0; i < 16; i++)
        if (t->app->palettes[i].pal == pal)
            t->app->palettes[i].pal = 0, t->app->palettes[i].win = 0;
    DisposeHandle(pal);
}

static void sp_ActivatePalette(struct trapctx *t) { ARGS; POP(4); }

static void sp_NSetPalette(struct trapctx *t)
{
    ARGS;
    POP(10);
    uint32_t win = rd32(sp + 6), pal = rd32(sp + 2);
    int i = palette_slot(t->app, win, true);
    if (i < 0) {
        say("mac68k: more than 16 windows with palettes; one is ignored");
        return;
    }
    t->app->palettes[i].win = pal ? win : 0;
    t->app->palettes[i].pal = pal;
}

static uint32_t palette_of(struct mac68k_app *app, uint32_t win)
{
    int i = palette_slot(app, win, false);
    if (i < 0)
        i = palette_slot(app, 0xffffffffu, false);      /* the application's default */
    return i < 0 ? 0 : app->palettes[i].pal;
}

static void sp_GetPalette(struct trapctx *t) { ARGS; put_res(t, sp + 4, 4, palette_of(t->app, rd32(sp))); }

/* the entry's colour; with no palette, the default one: white, black */
static RGBColor entry_color(struct mac68k_app *app, int16_t entry)
{
    uint32_t pal = palette_of(app, qd_port());
    if (entry >= 0 && (uint32_t)entry < palette_entries(pal)) {
        RGBColor c;
        get_rgb(deref(pal) + paletteHeader + paletteEntry * (uint32_t)entry, &c);
        return c;
    }
    return entry == 0 ? (RGBColor){ 0xffff, 0xffff, 0xffff } : (RGBColor){ 0, 0, 0 };
}

static void sp_PmForeColor(struct trapctx *t) { ARGS; POP(2); RGBColor c = entry_color(t->app, (int16_t)rd16(sp)); RGBForeColor(&c); }
static void sp_PmBackColor(struct trapctx *t) { ARGS; POP(2); RGBColor c = entry_color(t->app, (int16_t)rd16(sp)); RGBBackColor(&c); }

static uint32_t entry_at(uint32_t pal, int16_t i)
{
    if (i < 0 || (uint32_t)i >= palette_entries(pal))
        return 0;
    return deref(pal) + paletteHeader + paletteEntry * (uint32_t)i;
}

static void sp_GetEntryColor(struct trapctx *t)
{
    ARGS;
    POP(10);
    uint32_t e = entry_at(rd32(sp + 6), (int16_t)rd16(sp + 4)), out = rd32(sp);
    if (e && out && arg_ptr(t, out, 6))
        memcpy(G(out), G(e), 6);
}

static void sp_SetEntryColor(struct trapctx *t)
{
    ARGS;
    POP(10);
    uint32_t e = entry_at(rd32(sp + 6), (int16_t)rd16(sp + 4)), in = rd32(sp);
    if (e && in && arg_ptr(t, in, 6))
        memcpy(G(e), G(in), 6);
}

static void sp_GetEntryUsage(struct trapctx *t)
{
    ARGS;
    POP(14);
    uint32_t e = entry_at(rd32(sp + 10), (int16_t)rd16(sp + 8)), u = rd32(sp + 4), tol = rd32(sp);
    if (!e)
        return;
    if (u && arg_ptr(t, u, 2))
        wr16(u, rd16(e + 6));
    if (tol && arg_ptr(t, tol, 2))
        wr16(tol, rd16(e + 8));
}

static void sp_SetEntryUsage(struct trapctx *t)
{
    ARGS;
    POP(10);
    uint32_t e = entry_at(rd32(sp + 6), (int16_t)rd16(sp + 4));
    int16_t u = (int16_t)rd16(sp + 2), tol = (int16_t)rd16(sp);
    if (!e)
        return;
    if (u != -1)                                        /* -1: leave it */
        wr16(e + 6, (uint16_t)u);
    if (tol != -1)
        wr16(e + 8, (uint16_t)tol);
}
