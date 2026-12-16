/*
 * More traps for wider application compatibility (milestone 12) -
 * original code, included by dispatch.c. Parameters are read Pascal
 * style (the last nearest the stack pointer); each routine removes its
 * parameters and leaves its result (put_res). Signatures are those of the
 * Multiversal Interfaces (ToolboxUtil.yaml, QuickDraw.yaml, ...).
 */
#include "toolbox/utils.h"

static void pop(struct trapctx *t, uint32_t bytes) { t->sp += bytes; }

/* FUNCTION f(x: LONGINT): LONGINT */
#define LONG1(name, fn) \
    static void sp_##name(struct trapctx *t) { ARGS; put_res(t, sp + 4, 4, (uint32_t)fn((int32_t)rd32(sp))); }
/* FUNCTION f(a, b: LONGINT): LONGINT (b nearest the stack pointer) */
#define LONG2(name, fn) \
    static void sp_##name(struct trapctx *t) \
    { ARGS; put_res(t, sp + 8, 4, (uint32_t)fn((int32_t)rd32(sp + 4), (int32_t)rd32(sp))); }

LONG1(FracSqrt, FracSqrt)
LONG1(FracSin, FracSin)
LONG1(FracCos, FracCos)
LONG2(FixATan2, FixATan2)
LONG2(FixDiv, FixDiv)
LONG2(FracMul, FracMul)
LONG2(FracDiv, FracDiv)
LONG1(Long2Fix, Long2Fix)
LONG1(Fix2Long, Fix2Long)
LONG1(Fix2Frac, Fix2Frac)
LONG1(Frac2Fix, Frac2Fix)
LONG2(BitAnd, BitAnd)
LONG2(BitOr, BitOr)
LONG2(BitXor, BitXor)
LONG1(BitNot, BitNot)

/* FUNCTION BitShift(a: LONGINT; n: INTEGER): LONGINT */
static void sp_BitShift(struct trapctx *t)
{
    ARGS;
    put_res(t, sp + 6, 4, (uint32_t)BitShift((int32_t)rd32(sp + 2), (int16_t)rd16(sp)));
}

/* FUNCTION BitTst(bp: Ptr; bn: LONGINT): BOOLEAN; BitSet, BitClr */
static bool bit_args(struct trapctx *t, uint32_t sp, uint8_t **p, int32_t *n)
{
    *n = (int32_t)rd32(sp);
    uint32_t a = rd32(sp + 4) + (uint32_t)(*n >> 3);
    if (!arg_ptr(t, a, 1))
        return false;
    *p = G(rd32(sp + 4));
    return true;
}

static void sp_BitTst(struct trapctx *t)
{
    ARGS;
    uint8_t *p;
    int32_t n;
    if (!bit_args(t, sp, &p, &n))
        return;
    put_res(t, sp + 8, 2, BitTst(p, n) ? 0x0100 : 0);
}

static void sp_BitSet(struct trapctx *t)
{
    ARGS;
    uint8_t *p;
    int32_t n;
    if (bit_args(t, sp, &p, &n))
        BitSet(p, n);
    pop(t, 8);
}

static void sp_BitClr(struct trapctx *t)
{
    ARGS;
    uint8_t *p;
    int32_t n;
    if (bit_args(t, sp, &p, &n))
        BitClr(p, n);
    pop(t, 8);
}

/* PROCEDURE LongMul(a, b: LONGINT; VAR c: Int64Bit) - c: hiLong, loLong */
static void sp_LongMul(struct trapctx *t)
{
    ARGS;
    uint32_t c = rd32(sp);
    if (!arg_ptr(t, c, 8))
        return;
    int32_t hi;
    uint32_t lo;
    LongMul((int32_t)rd32(sp + 8), (int32_t)rd32(sp + 4), &hi, &lo);
    wr32(c, (uint32_t)hi);
    wr32(c + 4, lo);
    pop(t, 12);
}

/* FUNCTION DeltaPoint(a, b: Point): LONGINT - a minus b, v in the high word */
static void sp_DeltaPoint(struct trapctx *t)
{
    ARGS;
    uint32_t b = rd32(sp), a = rd32(sp + 4);
    uint16_t v = (uint16_t)((a >> 16) - (b >> 16)), h = (uint16_t)(a - b);
    put_res(t, sp + 8, 4, (uint32_t)v << 16 | h);
}

/* FUNCTION PinRect(r: Rect; p: Point): LONGINT - the point moved inside r */
static void sp_PinRect(struct trapctx *t)
{
    ARGS;
    uint32_t r = rd32(sp + 4), p = rd32(sp);
    if (!arg_ptr(t, r, 8))
        return;
    int16_t top = (int16_t)rd16(r), left = (int16_t)rd16(r + 2);
    int16_t bottom = (int16_t)rd16(r + 4), right = (int16_t)rd16(r + 6);
    int16_t v = (int16_t)(p >> 16), h = (int16_t)p;
    if (v < top) v = top;
    if (v >= bottom) v = (int16_t)(bottom - 1);
    if (h < left) h = left;
    if (h >= right) h = (int16_t)(right - 1);
    put_res(t, sp + 8, 4, (uint32_t)(uint16_t)v << 16 | (uint16_t)h);
}

/* PROCEDURE PtToAngle(r: Rect; p: Point; VAR angle: INTEGER) */
static void sp_PtToAngle(struct trapctx *t)
{
    ARGS;
    uint32_t ap = rd32(sp), p = rd32(sp + 4), r = rd32(sp + 8);
    if (!arg_ptr(t, r, 8) || !arg_ptr(t, ap, 2))
        return;
    int16_t a = PtToAngleOf((int16_t)rd16(r), (int16_t)rd16(r + 2), (int16_t)rd16(r + 4), (int16_t)rd16(r + 6),
                            (int16_t)(p >> 16), (int16_t)p);
    wr16(ap, (uint16_t)a);
    pop(t, 12);
}

/* Calls that have nothing to do here: the fractional-width and font
 * scaling switches (Ninefold's text has whole-pixel widths and scales
 * no bitmaps), the menu flash count, the packages (all are always in),
 * desk accessories (there are none), extra character spacing. */
static void sp_SetFractEnable(struct trapctx *t) { pop(t, 2); }
static void sp_SetFScaleDisable(struct trapctx *t) { pop(t, 2); }
static void sp_SetMenuFlash(struct trapctx *t) { pop(t, 2); }
static void sp_InitPack(struct trapctx *t) { pop(t, 2); }
static void sp_InitAllPacks(struct trapctx *t) { (void)t; }
static void sp_CharExtra(struct trapctx *t) { pop(t, 4); }

/* The same as calls Ninefold has, under other names. */
static void sp_InvalMenuBar(struct trapctx *t) { tb_DrawMenuBar(t); }
static void sp_GetCWMgrPort(struct trapctx *t) { tb_GetWMgrPort(t); }    /* VAR port */
/* FUNCTION TEStyleNew(destRect, viewRect: Rect): TEHandle */
static void sp_TEStyleNew(struct trapctx *t)
{
    uint32_t sp = t->sp;
    uint32_t p0 = rd32(sp + 4); Rect a0; bool h0 = arg_in(t, p0, 8, &a0, sizeof a0, get_rect);
    uint32_t p1 = rd32(sp + 0); Rect a1; bool h1 = arg_in(t, p1, 8, &a1, sizeof a1, get_rect);
    if (t->failed) return;
    uint32_t r = TEStyleNew(h0 ? &a0 : NULL, h1 ? &a1 : NULL);
    t->sp = sp + 8;
    wr32(t->sp, r);
}
static void sp_TEPinScroll(struct trapctx *t) { tb_TEScroll(t); }        /* (dh, dv, hTE) */
/* PROCEDURE TEAutoView(auto: BOOLEAN; hTE: TEHandle): accepted. Ninefold's
 * TextEdit keeps the selection in view where the caller scrolls it, and
 * TEFeatureFlag reports every feature off, so there is nothing to switch. */
static void sp_TEAutoView(struct trapctx *t) { pop(t, 6); }

/* ---- _FontDispatch: outline fonts (Inside Macintosh: Text 4-61) ----
 * Ninefold draws bitmap strikes (smoothed ones included), never outlines,
 * so IsOutline is FALSE whatever the size; the two preferences are kept
 * so a program reads back what it set, and FlushFonts has nothing to flush. */
enum { hmHelpManagerNotInited = -855 };                    /* the Help Manager (Pack14) is not there */
static bool outline_preferred, preserve_glyph;

static void sp_FontDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xA854, sel, "_FontDispatch");
    if (!st)
        return;
    uint32_t res = 0;
    switch (sel) {
    case 0x00: res = 0; break;                                  /* IsOutline */
    case 0x01: outline_preferred = rd8(sp) != 0; break;
    case 0x09: res = outline_preferred ? 0x100 : 0; break;     /* a Boolean in the high byte */
    case 0x0A: preserve_glyph = rd8(sp) != 0; break;
    case 0x0B: res = preserve_glyph ? 0x100 : 0; break;
    case 0x0C: res = noErr; break;                              /* FlushFonts */
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- _ResourceDispatch: ReadPartialResource (Inside Macintosh: More
 * Toolbox 1-110). Count bytes from offset into the buffer: from the
 * handle, which is loaded first if it is empty. ResError says what failed. */
static void sp_ResourceDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xA822, sel, "_ResourceDispatch");
    if (!st)
        return;
    if (sel == 0x01) {
        int32_t count = (int32_t)rd32(sp), off = (int32_t)rd32(sp + 8);
        uint32_t buf = rd32(sp + 4);
        Handle h = rd32(sp + 12);
        if (h && !deref(h))
            LoadResource(h);
        uint32_t p = h ? deref(h) : 0;
        if (!p) {
            rm_set_error(resNotFound);
        } else if (count < 0 || off < 0 || (uint32_t)off + (uint32_t)count > (uint32_t)GetHandleSize(h)) {
            rm_set_error(inputOutOfBounds);
        } else if (count && !arg_ptr(t, buf, (uint32_t)count)) {
            return;
        } else {
            for (int32_t i = 0; i < count; i++)
                wr8(buf + (uint32_t)i, rd8(p + (uint32_t)off + (uint32_t)i));
            rm_set_error(noErr);
        }
    }
    put_res(t, sp + st->argbytes, st->resbytes, 0);
}

/* ---- _Pack14, the Help Manager: there are no balloons and no Help menu,
 * so HMGetHelpMenuHandle answers NIL and hmHelpManagerNotInited, which a
 * program takes as "no Help menu to add items to". */
static void sp_Pack14(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xffff;
    const struct seltrap *st = sel_args(t, sp, 0xA830, sel, "_Pack14 (Help Manager)");
    if (!st)
        return;
    uint32_t res = 0;
    if (sel == 0x0200) {
        uint32_t pmh = rd32(sp);
        if (!arg_ptr(t, pmh, 4))
            return;
        wr32(pmh, 0);
        res = (uint16_t)hmHelpManagerNotInited;
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}

/* ---- _IconDispatch: PlotIconID draws the icon family's black-and-white
 * member ('ICN#', else 'ICON') in the rectangle; alignment and transforms
 * are not applied. resNotFound when the family has neither. */
static void sp_IconDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xffff;
    const struct seltrap *st = sel_args(t, sp, 0xABC9, sel, "_IconDispatch");
    if (!st)
        return;
    uint32_t res = 0;
    if (sel == 0x0500) {
        int16_t id = (int16_t)rd16(sp);
        Rect r;
        if (!arg_in(t, rd32(sp + 6), 8, &r, sizeof r, get_rect))
            return;
        Handle h = GetResource(FOUR_CC('I', 'C', 'N', '#'), id);
        if (!h)
            h = GetResource(FOUR_CC('I', 'C', 'O', 'N'), id);
        if (h && deref(h) && GetHandleSize(h) >= 128) {
            PlotIcon(&r, h);
            res = noErr;
        } else {
            res = (uint16_t)resNotFound;
        }
    }
    put_res(t, sp + st->argbytes, st->resbytes, res);
}
/* PROCEDURE ShieldCursor(shieldRect: Rect; offsetPt: Point): hidden
 * wherever it is (ShowCursor shows it again, as after HideCursor) */
static void sp_ShieldCursor(struct trapctx *t) { HideCursor(); pop(t, 8); }
