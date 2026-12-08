/*
 * FP68K (_Pack4) and Elems68K (_Pack5): SANE's operations decoded from
 * their opwords, on operands in big-endian bytes - original code (see
 * sane.h and docs/SANE.md).
 *
 * An FP68K opword holds the operation in its low five bits and the
 * operand format in bits 13-11. Arithmetic operations (even codes) work
 * on an extended destination and a source in that format; the others
 * (odd codes) manage the environment, convert to and from decimal, or
 * change signs. The caller pushes the operands' addresses and then the
 * opword; FP68K pops them all, destination first.
 */
#include "sane/sane.h"

enum {
    FOADD = 0x00, FOSUB = 0x02, FOMUL = 0x04, FODIV = 0x06, FOCMP = 0x08, FOCPX = 0x0A,
    FOREM = 0x0C, FOZ2X = 0x0E, FOX2Z = 0x10, FOSQRT = 0x12, FORTI = 0x14, FOTTI = 0x16,
    FOSCALB = 0x18, FOLOGB = 0x1A, FOCLASS = 0x1C,
    FOSETENV = 0x01, FOGETENV = 0x03, FOSETHV = 0x05, FOGETHV = 0x07, FOD2B = 0x09,
    FOB2D = 0x0B, FONEG = 0x0D, FOABS = 0x0F, FOCPYSGN = 0x11, FONEXT = 0x13,
    FOSETXCP = 0x15, FOPROCENTRY = 0x17, FOPROCEXIT = 0x19, FOTESTXCP = 0x1B,
};
enum { FMT_EXT, FMT_DBL, FMT_SGL, FMT_RSV, FMT_INT, FMT_LNG, FMT_COMP };

static const int fmt_size[8] = { 10, 8, 4, -1, 2, 4, 8, -1 };

static int code_of(uint16_t op) { return op & 0x1f; }
static int fmt_of(uint16_t op) { return op >> 11 & 7; }

int sane_fp68k_operands(uint16_t op, int size[3])
{
    int code = code_of(op), fs = fmt_size[fmt_of(op)];
    if ((op & 0xc7e0) || fs < 0)
        return -1;
    switch (code) {
    case FOADD: case FOSUB: case FOMUL: case FODIV: case FOCMP: case FOCPX: case FOREM: case FOZ2X:
        size[0] = 10; size[1] = fs; return 2;
    case FOX2Z:
        size[0] = fs; size[1] = 10; return 2;
    case FOSCALB:
        size[0] = 10; size[1] = 2; return 2;
    case FOCLASS:
        size[0] = 2; size[1] = fs; return 2;
    case FOSQRT: case FORTI: case FOTTI: case FOLOGB: case FONEG: case FOABS:
        size[0] = 10; return 1;
    case FOCPYSGN:
        size[0] = 10; size[1] = 10; return 2;
    case FONEXT:
        if (fmt_of(op) > FMT_SGL) return -1;
        size[0] = fs; size[1] = fs; return 2;
    case FOSETENV: case FOGETENV: case FOSETXCP: case FOPROCENTRY: case FOPROCEXIT: case FOTESTXCP:
        size[0] = 2; return 1;
    case FOSETHV: case FOGETHV:
        size[0] = 4; return 1;
    case FOD2B:
        if (fmt_of(op) > FMT_SGL && fmt_of(op) != FMT_COMP) return -1;
        size[0] = fs; size[1] = SANE_DECIMAL_SIZE; return 2;
    case FOB2D:
        if (fmt_of(op) > FMT_SGL && fmt_of(op) != FMT_COMP) return -1;
        size[0] = SANE_DECIMAL_SIZE; size[1] = fs; size[2] = 4; return 3;
    }
    return -1;
}

/* ---- the environment ---- */
static xfctx ctx_of(const struct sane_state *s)
{
    return (xfctx){ (uint8_t)(s->env >> 13 & 3), 0 };
}

static const struct xfrange *precision(const struct sane_state *s)
{
    switch (s->env >> 5 & 3) {
    case 1: return &XF_EXT_AS_DBL;
    case 2: return &XF_EXT_AS_SGL;
    default: return &XF_EXT;
    }
}

/* Exceptions raised: they set their flags (halts are recorded, never taken). */
static void signal_flags(struct sane_state *s, unsigned flags)
{
    s->env |= (uint16_t)((flags & 0x1f) << 8);
}

/* ---- operands ---- */
static uint64_t be(const uint8_t *b, int n)
{
    uint64_t v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | b[i];
    return v;
}

static void put_be(uint8_t *b, int n, uint64_t v)
{
    for (int i = n - 1; i >= 0; i--, v >>= 8)
        b[i] = (uint8_t)v;
}

static xf read_op(const uint8_t *b, int fmt)
{
    switch (fmt) {
    case FMT_DBL: return xf_unpack_dbl(b);
    case FMT_SGL: return xf_unpack_sgl(b);
    case FMT_INT: return xf_from_int((int16_t)be(b, 2));
    case FMT_LNG: return xf_from_int((int32_t)be(b, 4));
    case FMT_COMP: {
        uint64_t v = be(b, 8);
        if (v == 1ull << 63)
            return xf_nan(NAN_COMP);                /* comp's NaN */
        return xf_from_int((int64_t)v);
    }
    default: return xf_unpack_ext(b);
    }
}

/* x, rounded into fmt, stored */
static void write_op(xfctx *c, uint8_t *b, int fmt, xf x)
{
    switch (fmt) {
    case FMT_DBL: xf_pack_dbl(xf_round_to(c, x, &XF_DBL), b); return;
    case FMT_SGL: xf_pack_sgl(xf_round_to(c, x, &XF_SGL), b); return;
    case FMT_INT: put_be(b, 2, (uint64_t)xf_to_int(c, x, 16)); return;
    case FMT_LNG: put_be(b, 4, (uint64_t)xf_to_int(c, x, 32)); return;
    case FMT_COMP: {
        if (x.cls == XF_NAN || x.cls == XF_INF) {
            if (x.cls == XF_INF || xf_is_snan(x))
                c->flags |= XF_INVALID;
            put_be(b, 8, 1ull << 63);
            return;
        }
        put_be(b, 8, (uint64_t)xf_to_int(c, x, 64));   /* out of range: invalid, comp's NaN */
        return;
    }
    default: xf_pack_ext(xf_round_to(c, x, &XF_EXT), b); return;
    }
}

/* SANE's classes: 1 signaling NaN, 2 quiet NaN, 3 infinity, 4 zero,
 * 5 normal, 6 denormal; negative for a negative number. */
static int16_t classify(const uint8_t *b, int fmt, xf x)
{
    int k;
    if (x.cls == XF_NAN) k = xf_is_snan(x) ? 1 : 2;
    else if (x.cls == XF_INF) k = 3;
    else if (x.cls == XF_ZERO) k = 4;
    else {
        int32_t emin = fmt == FMT_DBL ? -1022 : fmt == FMT_SGL ? -126 : fmt == FMT_EXT ? -16382 : -100000;
        k = x.exp < emin ? 6 : 5;
        if (fmt == FMT_EXT && !(b[0] & 0x7f) && !b[1])
            k = 6;                                  /* exponent field 0 */
    }
    return (int16_t)(x.sign ? -k : k);
}

/* the next number after x toward y, in a format of p significant bits */
static xf next_after(xfctx *c, xf x, xf y, const struct xfrange *r)
{
    if (x.cls == XF_NAN || y.cls == XF_NAN)
        return xf_nan_result(c, x, y);
    int k = xf_cmp(c, x, y, false);
    if (k == 0)
        return x;
    int up = k < 0;                                 /* toward larger */
    xf tiny = xf_round(&(xfctx){ 0, 0 }, 0, r->emin - (r->prec - 1), (u128){ 1ull << 63, 0 }, &XF_WORK);
    if (x.cls == XF_ZERO) {
        tiny.sign = (uint8_t)!up;
        c->flags |= XF_UNDERFLOW | XF_INEXACT;
        return tiny;
    }
    if (x.cls == XF_INF) {                          /* the largest finite number */
        xfctx t = { XF_TOWARDZERO, 0 };
        xf big = xf_round(&t, x.sign, r->emax + 1, (u128){ 1ull << 63, 0 }, r);
        return big;
    }
    /* one unit in the last place of x (toward zero for a power of two going down) */
    int32_t e = x.exp < r->emin ? r->emin : x.exp;
    bool away = up != (x.sign != 0);
    if (!away && x.exp >= r->emin && x.sig.hi == 1ull << 63 && !x.sig.lo && x.exp > r->emin)
        e--;
    xf ulp = xf_round(&(xfctx){ 0, 0 }, 0, e - (r->prec - 1), (u128){ 1ull << 63, 0 }, &XF_WORK);
    xfctx t = { XF_NEAREST, 0 };
    xf z = up ? xf_add(&t, x, ulp, r) : xf_sub(&t, x, ulp, r);
    if (z.cls == XF_INF)
        c->flags |= XF_OVERFLOW | XF_INEXACT;
    else if (z.cls == XF_ZERO || z.exp < r->emin)
        c->flags |= XF_UNDERFLOW | XF_INEXACT;
    if (z.cls == XF_ZERO)
        z.sign = x.sign;
    return z;
}

static const struct xfrange *range_of(int fmt)
{
    return fmt == FMT_DBL ? &XF_DBL : fmt == FMT_SGL ? &XF_SGL : &XF_EXT;
}

void sane_fp68k(struct sane_state *s, uint16_t op, uint8_t *opd[3], struct sane_out *out)
{
    int code = code_of(op), fmt = fmt_of(op);
    xfctx c = ctx_of(s);
    const struct xfrange *p = precision(s);
    out->set_ccr = out->set_d0 = false;
    uint8_t *dst = opd[0], *src = opd[1];
    switch (code) {
    case FOADD: case FOSUB: case FOMUL: case FODIV: {
        xf a = xf_unpack_ext(dst), b = read_op(src, fmt), r;
        if (code == FOADD) r = xf_add(&c, a, b, p);
        else if (code == FOSUB) r = xf_sub(&c, a, b, p);
        else if (code == FOMUL) r = xf_mul(&c, a, b, p);
        else r = xf_div(&c, a, b, p);
        xf_pack_ext(r, dst);
        break;
    }
    case FOCMP: case FOCPX: {
        static const uint8_t ccr[4] = { 0x19, 0x04, 0x00, 0x02 };   /* <: XNC, =: Z, >: none, unordered: V */
        int k = xf_cmp(&c, xf_unpack_ext(dst), read_op(src, fmt), code == FOCPX);
        out->set_ccr = true;
        out->ccr = ccr[k + 1];
        break;
    }
    case FOREM: {
        int quo;
        xf r = xf_rem(&c, xf_unpack_ext(dst), read_op(src, fmt), &quo);
        xf_pack_ext(r, dst);
        int mag = (quo < 0 ? -quo : quo) & 0x7f;
        out->set_d0 = true;
        out->d0 = (uint16_t)(quo < 0 ? -mag : mag);
        break;
    }
    case FOZ2X:
        xf_pack_ext(xf_round_to(&c, read_op(src, fmt), &XF_EXT), dst);   /* exact, but signals on a signaling NaN */
        break;
    case FOX2Z:
        write_op(&c, dst, fmt, xf_unpack_ext(src));
        break;
    case FOSQRT:
        xf_pack_ext(xf_sqrt(&c, xf_unpack_ext(dst), p), dst);
        break;
    case FORTI:
        xf_pack_ext(xf_rint(&c, xf_unpack_ext(dst), c.round), dst);
        break;
    case FOTTI:
        xf_pack_ext(xf_rint(&c, xf_unpack_ext(dst), XF_TOWARDZERO), dst);
        break;
    case FOSCALB:
        xf_pack_ext(xf_scalb(&c, xf_unpack_ext(dst), (int16_t)be(src, 2), p), dst);
        break;
    case FOLOGB:
        xf_pack_ext(xf_logb(&c, xf_unpack_ext(dst)), dst);
        break;
    case FOCLASS:
        put_be(dst, 2, (uint16_t)classify(src, fmt, read_op(src, fmt)));
        break;
    case FONEG: {
        xf_pack_ext(xf_neg(xf_unpack_ext(dst)), dst);
        break;
    }
    case FOABS:
        dst[0] &= 0x7f;                             /* only the sign changes, NaNs included */
        break;
    case FOCPYSGN:
        /* the source takes the destination's sign (see docs/SANE.md) */
        src[0] = (uint8_t)((src[0] & 0x7f) | (dst[0] & 0x80));
        break;
    case FONEXT: {
        xf r = next_after(&c, read_op(dst, fmt), read_op(src, fmt), range_of(fmt));
        if (fmt == FMT_EXT) xf_pack_ext(r, dst);
        else if (fmt == FMT_DBL) xf_pack_dbl(r, dst);
        else xf_pack_sgl(r, dst);
        break;
    }
    case FOSETENV:
        s->env = (uint16_t)be(dst, 2);
        break;
    case FOGETENV:
        put_be(dst, 2, s->env);
        break;
    case FOSETHV:
        s->halt = (uint32_t)be(dst, 4);
        break;
    case FOGETHV:
        put_be(dst, 4, s->halt);
        break;
    case FOSETXCP:
        c.flags |= (unsigned)(be(dst, 2) & 0x1f);
        break;
    case FOTESTXCP: {
        /* the word names exceptions; its high byte becomes a Pascal boolean */
        unsigned mask = (unsigned)(be(dst, 2) & 0x1f);
        dst[0] = (s->env >> 8 & mask) ? 1 : 0;
        break;
    }
    case FOPROCENTRY:
        put_be(dst, 2, s->env);
        s->env = 0;
        break;
    case FOPROCEXIT: {
        unsigned raised = s->env >> 8 & 0x1f;
        s->env = (uint16_t)be(dst, 2);
        c.flags |= raised;
        break;
    }
    case FOD2B: {
        sane_decimal d;
        sane_decimal_read(src, &d);
        if (fmt == FMT_COMP) {
            xfctx w = c;
            xf x = sane_dec2x(&w, &d, &XF_EXT);
            c.flags = w.flags;
            write_op(&c, dst, fmt, x);
        } else {
            xf x = sane_dec2x(&c, &d, range_of(fmt));
            if (fmt == FMT_EXT) xf_pack_ext(x, dst);
            else if (fmt == FMT_DBL) xf_pack_dbl(x, dst);
            else xf_pack_sgl(x, dst);
        }
        break;
    }
    case FOB2D: {
        sane_decform f;
        sane_decform_read(opd[2], &f);
        sane_decimal d;
        sane_x2dec(&c, read_op(src, fmt), &f, &d);
        sane_decimal_write(&d, dst);
        break;
    }
    }
    signal_flags(s, c.flags);
}

/* ---- Elems68K ---- */
enum {
    LNX = 0x00, LOG2X = 0x02, LN1X = 0x04, LOG21X = 0x06, EXPX = 0x08, EXP2X = 0x0A,
    EXP1X = 0x0C, EXP21X = 0x0E, XPWRI = 0x8010, XPWRY = 0x8012, COMPOUND = 0xC014,
    ANNUITY = 0xC016, SINX = 0x18, COSX = 0x1A, TANX = 0x1C, ATANX = 0x1E, RANDX = 0x20,
};

int sane_elems68k_operands(uint16_t op, int size[3])
{
    switch (op) {
    case LNX: case LOG2X: case LN1X: case LOG21X: case EXPX: case EXP2X: case EXP1X: case EXP21X:
    case SINX: case COSX: case TANX: case ATANX: case RANDX:
        size[0] = 10; return 1;
    case XPWRI:
        size[0] = 10; size[1] = 2; return 2;
    case XPWRY:
        size[0] = 10; size[1] = 10; return 2;
    case COMPOUND: case ANNUITY:
        size[0] = 10; size[1] = 10; size[2] = 10; return 3;
    }
    return -1;
}

void sane_elems68k(struct sane_state *s, uint16_t op, uint8_t *opd[3])
{
    xfctx c = ctx_of(s);
    xf x = xf_unpack_ext(opd[0]), r;
    switch (op) {
    case LNX: r = sane_ln(&c, x); break;
    case LOG2X: r = sane_log2(&c, x); break;
    case LN1X: r = sane_ln1(&c, x); break;
    case LOG21X: r = sane_log21(&c, x); break;
    case EXPX: r = sane_exp(&c, x); break;
    case EXP2X: r = sane_exp2(&c, x); break;
    case EXP1X: r = sane_exp1(&c, x); break;
    case EXP21X: r = sane_exp21(&c, x); break;
    case SINX: r = sane_sin(&c, x); break;
    case COSX: r = sane_cos(&c, x); break;
    case TANX: r = sane_tan(&c, x); break;
    case ATANX: r = sane_atan(&c, x); break;
    case RANDX: r = sane_random(&c, x); break;
    case XPWRI: r = sane_xpwri(&c, x, (int16_t)be(opd[1], 2)); break;
    case XPWRY: r = sane_xpwry(&c, x, xf_unpack_ext(opd[1])); break;
    case COMPOUND: r = sane_compound(&c, xf_unpack_ext(opd[1]), xf_unpack_ext(opd[2])); break;
    case ANNUITY: r = sane_annuity(&c, xf_unpack_ext(opd[1]), xf_unpack_ext(opd[2])); break;
    default: return;
    }
    const struct xfrange *p = precision(s);
    if (p != &XF_EXT)
        r = xf_round_to(&c, r, p);
    xf_pack_ext(r, opd[0]);
    signal_flags(s, c.flags);
}
