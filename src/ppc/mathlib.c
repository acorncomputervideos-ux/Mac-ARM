/*
 * MathLib for PowerPC applications (milestone 9f). Original code; see
 * mathlib.h. The functions are the C99 ones by their usual definitions
 * (special cases as in C99 Annex F), computed with src/sane's
 * elementary functions in extended precision and rounded once more to
 * double.
 */
#include "ppc/mathlib.h"
#include "sane/sane.h"
#include "sane/xf.h"

const struct mathlib_fn mathlib_fns[] = {
    { "sqrt", ML_D_D },   { "sin", ML_D_D },    { "cos", ML_D_D },       { "tan", ML_D_D },
    { "asin", ML_D_D },   { "acos", ML_D_D },   { "atan", ML_D_D },      { "sinh", ML_D_D },
    { "cosh", ML_D_D },   { "tanh", ML_D_D },   { "asinh", ML_D_D },     { "acosh", ML_D_D },
    { "atanh", ML_D_D },  { "exp", ML_D_D },    { "exp2", ML_D_D },      { "expm1", ML_D_D },
    { "log", ML_D_D },    { "log2", ML_D_D },   { "log10", ML_D_D },     { "log1p", ML_D_D },
    { "logb", ML_D_D },   { "fabs", ML_D_D },   { "floor", ML_D_D },     { "ceil", ML_D_D },
    { "trunc", ML_D_D },  { "rint", ML_D_D },   { "nearbyint", ML_D_D }, { "round", ML_D_D },
    { "atan2", ML_D_DD }, { "pow", ML_D_DD },   { "fmod", ML_D_DD },     { "remainder", ML_D_DD },
    { "copysign", ML_D_DD }, { "fdim", ML_D_DD }, { "fmax", ML_D_DD },   { "fmin", ML_D_DD },
    { "hypot", ML_D_DD }, { "nextafterd", ML_D_DD },
    { "ldexp", ML_D_DI }, { "scalb", ML_D_DI },
    { "frexp", ML_D_DPI }, { "modf", ML_D_DPD },
    { "rinttol", ML_I_D }, { "roundtol", ML_I_D },
    { "__isnand", ML_I_D }, { "__isfinited", ML_I_D }, { "__isnormald", ML_I_D }, { "__signbitd", ML_I_D },
};
const int mathlib_count = (int)(sizeof mathlib_fns / sizeof mathlib_fns[0]);

enum {
    F_SQRT, F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH, F_ASINH, F_ACOSH,
    F_ATANH, F_EXP, F_EXP2, F_EXPM1, F_LOG, F_LOG2, F_LOG10, F_LOG1P, F_LOGB, F_FABS, F_FLOOR, F_CEIL,
    F_TRUNC, F_RINT, F_NEARBYINT, F_ROUND,
    F_ATAN2, F_POW, F_FMOD, F_REMAINDER, F_COPYSIGN, F_FDIM, F_FMAX, F_FMIN, F_HYPOT, F_NEXTAFTER,
    F_LDEXP, F_SCALB, F_FREXP, F_MODF, F_RINTTOL, F_ROUNDTOL,
    F_ISNAN, F_ISFINITE, F_ISNORMAL, F_SIGNBIT,
};

#define SIGN (1ull << 63)
#define EXPMASK 0x7ff0000000000000ull
#define DNAN 0x7ff8000000000000ull

static xf in(uint64_t b)
{
    uint8_t t[8];
    for (int i = 0; i < 8; i++)
        t[i] = (uint8_t)(b >> (56 - 8 * i));
    return xf_unpack_dbl(t);
}

static uint64_t out(xfctx *c, xf a)
{
    a = xf_round_to(c, a, &XF_DBL);
    uint8_t t[8];
    xf_pack_dbl(a, t);
    uint64_t b = 0;
    for (int i = 0; i < 8; i++)
        b = b << 8 | t[i];
    return b;
}

static bool is_nan(uint64_t b) { return (b & EXPMASK) == EXPMASK && (b & ~(SIGN | EXPMASK)); }
static bool is_inf(uint64_t b) { return (b & ~SIGN) == EXPMASK; }
static bool is_zero(uint64_t b) { return !(b & ~SIGN); }

/* A NaN argument becomes the result (quiet); a signalling one raises invalid. */
static uint64_t nan_of(struct mathlib_call *m, uint64_t a)
{
    if (!(a & (1ull << 51)))
        m->flags |= XF_INVALID;
    return a | (1ull << 51);
}

static xf work(xfctx *c, xf a) { return xf_round_to(c, a, &XF_WORK); }
static xf one(void) { return xf_one(); }

/* to an integral value in a direction, without raising inexact */
static xf integral(xfctx *c, xf a, int dir)
{
    unsigned f = c->flags;
    xf r = xf_rint(c, a, dir);
    c->flags = f | (c->flags & XF_INVALID);
    return r;
}

/* round half away from zero */
static xf round_half_away(xfctx *c, xf a)
{
    if (a.cls != XF_NUM)
        return a;
    xf t = integral(c, a, XF_TOWARDZERO);
    xf frac = xf_abs(xf_sub(c, a, t, &XF_WORK));           /* exact */
    xf half = xf_scalb(c, one(), -1, &XF_WORK);
    if (xf_cmp(c, frac, half, false) >= 0) {
        xf step = a.sign ? xf_neg(one()) : one();
        t = xf_add(c, t, step, &XF_WORK);
    }
    return t;
}

static uint64_t atan2_bits(xfctx *c, struct mathlib_call *m)
{
    uint64_t y = m->x, x = m->y;
    if (is_nan(y) || is_nan(x))
        return nan_of(m, is_nan(y) ? y : x);
    xf pi = xf_const(c, XF_C_PI);
    xf r;
    bool ys = y >> 63, xs = x >> 63;
    if (is_zero(y)) {
        r = xs ? pi : xf_zero(0);
    } else if (is_inf(y)) {
        if (is_inf(x))
            r = xf_scalb(c, pi, -2, &XF_WORK), r = xs ? xf_sub(c, pi, r, &XF_WORK) : r;   /* pi/4 or 3pi/4 */
        else
            r = xf_scalb(c, pi, -1, &XF_WORK);
    } else if (is_inf(x)) {
        r = xs ? pi : xf_zero(0);
    } else if (is_zero(x)) {
        r = xf_scalb(c, pi, -1, &XF_WORK);
    } else {
        xf q = xf_abs(xf_div(c, in(y), in(x), &XF_WORK));
        r = work(c, sane_atan(c, q));
        if (xs)
            r = xf_sub(c, pi, r, &XF_WORK);
    }
    if (ys)
        r = xf_neg(r);
    return out(c, r);
}

/* 0: y is not an integer, 1: an even one, 2: an odd one */
static int integer_kind(uint64_t y)
{
    int e = (int)((y >> 52) & 0x7ff) - 1023;
    if (is_inf(y) || is_nan(y))
        return 0;
    if (is_zero(y))
        return 1;
    if (e < 0)
        return 0;
    if (e >= 53)
        return 1;                                           /* all such doubles are even */
    uint64_t sig = (y & ((1ull << 52) - 1)) | (1ull << 52);
    int frac = 52 - e;
    if (frac > 0 && (sig & ((1ull << frac) - 1)))
        return 0;
    return (sig >> frac) & 1 ? 2 : 1;
}

/* C99 F.9.4.4 for the cases SANE's x^y doesn't decide the same way */
static uint64_t pow_bits(xfctx *c, struct mathlib_call *m)
{
    const uint64_t ONE = 0x3ff0000000000000ull;
    uint64_t x = m->x, y = m->y;
    if (is_zero(y) || x == ONE)
        return ONE;                                         /* x^0 and 1^y are 1, even for a NaN */
    if (is_nan(x) || is_nan(y))
        return nan_of(m, is_nan(x) ? x : y);
    bool yneg = y >> 63, xneg = x >> 63;
    int kind = integer_kind(y);
    if (is_inf(y)) {
        uint64_t ax = x & ~SIGN;
        if (ax == ONE)
            return ONE;
        return (ax < ONE) == yneg ? EXPMASK : 0;
    }
    if (is_inf(x)) {
        uint64_t sign = xneg && kind == 2 ? SIGN : 0;
        return sign | (yneg ? 0 : EXPMASK);
    }
    if (is_zero(x)) {
        uint64_t sign = kind == 2 ? (x & SIGN) : 0;
        if (yneg) {
            m->flags |= XF_DIVBYZERO;
            return sign | EXPMASK;
        }
        return sign;
    }
    if (xneg && !kind) {
        m->flags |= XF_INVALID;
        return DNAN;
    }
    return out(c, sane_xpwry(c, in(x), in(y)));
}

/* e^|x| - 1, worked in working precision */
static xf em1_abs(xfctx *c, xf x) { return work(c, sane_exp1(c, xf_abs(x))); }

static uint64_t fmod_bits(xfctx *c, struct mathlib_call *m, bool ieee)
{
    uint64_t x = m->x, y = m->y;
    if (is_nan(x) || is_nan(y))
        return nan_of(m, is_nan(x) ? x : y);
    if (is_inf(x) || is_zero(y)) {
        m->flags |= XF_INVALID;
        return DNAN;
    }
    if (is_inf(y) || is_zero(x))
        return x;
    int quo;
    xf a = in(x), b = in(y);
    xf r = xf_rem(c, a, b, &quo);                          /* IEEE remainder: exact */
    if (!ieee && r.cls == XF_NUM && r.sign != a.sign) {
        xf ab = xf_abs(b);
        r = xf_add(c, r, a.sign ? xf_neg(ab) : ab, &XF_WORK);
    }
    if (r.cls == XF_ZERO)
        r.sign = a.sign;
    return out(c, r);
}

static uint64_t hypot_bits(xfctx *c, struct mathlib_call *m)
{
    uint64_t x = m->x, y = m->y;
    if (is_inf(x) || is_inf(y))
        return EXPMASK;
    if (is_nan(x) || is_nan(y))
        return nan_of(m, is_nan(x) ? x : y);
    xf a = in(x), b = in(y);
    xf s = xf_add(c, xf_mul(c, a, a, &XF_WORK), xf_mul(c, b, b, &XF_WORK), &XF_WORK);
    return out(c, xf_sqrt(c, s, &XF_WORK));
}

static uint64_t nextafter_bits(struct mathlib_call *m)
{
    uint64_t x = m->x, y = m->y;
    if (is_nan(x) || is_nan(y))
        return nan_of(m, is_nan(x) ? x : y);
    if (x == y || (is_zero(x) && is_zero(y)))
        return y;
    uint64_t r;
    if (is_zero(x)) {
        r = (y & SIGN) | 1;                                 /* the smallest denormal towards y */
    } else {
        /* adding 1 to the bits moves away from zero, subtracting towards
         * it, for either sign: away when y is further out on x's side */
        bool away = (y >> 63) == (x >> 63) && (y & ~SIGN) > (x & ~SIGN);
        r = away ? x + 1 : x - 1;
    }
    if (is_inf(r))
        m->flags |= XF_OVERFLOW | XF_INEXACT;
    else if (!(r & EXPMASK))
        m->flags |= XF_UNDERFLOW | XF_INEXACT;
    return r;
}

static uint64_t d_d(xfctx *c, struct mathlib_call *m, int fn)
{
    uint64_t b = m->x;
    switch (fn) {
    case F_FABS:
        return b & ~SIGN;
    case F_FLOOR:
        return out(c, integral(c, in(b), XF_DOWNWARD));
    case F_CEIL:
        return out(c, integral(c, in(b), XF_UPWARD));
    case F_TRUNC:
        return out(c, integral(c, in(b), XF_TOWARDZERO));
    case F_RINT:
        return out(c, xf_rint(c, in(b), -1));
    case F_NEARBYINT:
        return out(c, integral(c, in(b), c->round));
    case F_ROUND:
        return out(c, round_half_away(c, in(b)));
    }
    if (is_nan(b))
        return nan_of(m, b);
    xf x = in(b);
    switch (fn) {
    case F_SQRT:
        return out(c, xf_sqrt(c, x, &XF_DBL));
    case F_SIN:
        return out(c, sane_sin(c, x));
    case F_COS:
        return out(c, sane_cos(c, x));
    case F_TAN:
        return out(c, sane_tan(c, x));
    case F_ASIN:
        return out(c, xf_asin(c, x));
    case F_ACOS:
        return out(c, xf_acos(c, x));
    case F_ATAN:
        return out(c, sane_atan(c, x));
    case F_SINH: {
        /* (E + E / (E + 1)) / 2 with E = e^|x| - 1: no cancellation near 0 */
        if (x.cls != XF_NUM)
            return b;
        xf e = em1_abs(c, x);
        if (e.cls == XF_INF)
            return out(c, x.sign ? xf_neg(e) : e);
        xf r = xf_add(c, e, xf_div(c, e, xf_add(c, e, one(), &XF_WORK), &XF_WORK), &XF_WORK);
        r = xf_scalb(c, r, -1, &XF_WORK);
        return out(c, x.sign ? xf_neg(r) : r);
    }
    case F_COSH: {
        /* (e^|x| + e^-|x|) / 2 */
        if (x.cls == XF_INF)
            return EXPMASK;
        xf e = work(c, sane_exp(c, xf_abs(x)));
        if (e.cls == XF_INF)
            return EXPMASK | (c->flags |= XF_OVERFLOW | XF_INEXACT, 0);
        xf r = xf_add(c, e, xf_div(c, one(), e, &XF_WORK), &XF_WORK);
        return out(c, xf_scalb(c, r, -1, &XF_WORK));
    }
    case F_TANH: {
        /* E / (E + 2) with E = e^(2|x|) - 1 */
        if (x.cls == XF_ZERO)
            return b;
        if (x.cls == XF_INF)
            return (b & SIGN) | 0x3ff0000000000000ull;
        xf e = em1_abs(c, xf_scalb(c, x, 1, &XF_WORK));
        xf r = e.cls == XF_INF ? one() : xf_div(c, e, xf_add(c, e, xf_from_int(2), &XF_WORK), &XF_WORK);
        return out(c, x.sign ? xf_neg(r) : r);
    }
    case F_ATANH:
        return out(c, xf_atanh(c, x));
    case F_ASINH: {
        /* sign(x) * log1p(|x| + x^2 / (1 + sqrt(1 + x^2))) */
        if (x.cls != XF_NUM)
            return b;
        xf a = xf_abs(x), sq = xf_mul(c, a, a, &XF_WORK);
        xf d = xf_add(c, one(), xf_sqrt(c, xf_add(c, one(), sq, &XF_WORK), &XF_WORK), &XF_WORK);
        xf r = sane_ln1(c, xf_add(c, a, xf_div(c, sq, d, &XF_WORK), &XF_WORK));
        return out(c, x.sign ? xf_neg(r) : r);
    }
    case F_ACOSH: {
        /* log1p(t + sqrt(t * (t + 2))) with t = x - 1 */
        if (x.cls == XF_INF && !x.sign)
            return b;
        if (x.sign || xf_cmp(c, x, one(), false) < 0) {
            m->flags |= XF_INVALID;
            return DNAN;
        }
        xf t = xf_sub(c, x, one(), &XF_WORK);
        xf two = xf_from_int(2);
        xf s = xf_sqrt(c, xf_mul(c, t, xf_add(c, t, two, &XF_WORK), &XF_WORK), &XF_WORK);
        return out(c, sane_ln1(c, xf_add(c, t, s, &XF_WORK)));
    }
    case F_EXP:
        return out(c, sane_exp(c, x));
    case F_EXP2:
        return out(c, sane_exp2(c, x));
    case F_EXPM1:
        return out(c, sane_exp1(c, x));
    case F_LOG:
        return out(c, sane_ln(c, x));
    case F_LOG2:
        return out(c, sane_log2(c, x));
    case F_LOG10:
        return out(c, xf_log10(c, x));
    case F_LOG1P:
        return out(c, sane_ln1(c, x));
    case F_LOGB:
        if (x.cls == XF_ZERO) {
            m->flags |= XF_DIVBYZERO;
            return SIGN | EXPMASK;
        }
        if (x.cls == XF_INF)
            return EXPMASK;
        return out(c, xf_logb(c, x));
    }
    return DNAN;
}

void mathlib_run(int fn, struct mathlib_call *m)
{
    static const uint8_t dir[4] = { XF_NEAREST, XF_TOWARDZERO, XF_UPWARD, XF_DOWNWARD };
    xfctx c = { dir[m->round & 3], 0 };
    m->flags = 0;
    m->result = 0;
    m->iresult = 0;
    m->dout = 0;
    if (fn < 0 || fn >= mathlib_count)
        return;
    uint64_t x = m->x;
    switch (fn) {
    case F_ATAN2:
        m->result = atan2_bits(&c, m);
        break;
    case F_POW:
        m->result = pow_bits(&c, m);
        break;
    case F_FMOD:
        m->result = fmod_bits(&c, m, false);
        break;
    case F_REMAINDER:
        m->result = fmod_bits(&c, m, true);
        break;
    case F_COPYSIGN:
        m->result = (x & ~SIGN) | (m->y & SIGN);
        break;
    case F_FDIM:
    case F_FMAX:
    case F_FMIN: {
        uint64_t y = m->y;
        if (is_nan(x) || is_nan(y)) {
            if (fn == F_FDIM)
                m->result = nan_of(m, is_nan(x) ? x : y);
            else
                m->result = is_nan(x) ? (is_nan(y) ? nan_of(m, x) : y) : x;   /* the number, if one is */
            break;
        }
        int r = xf_cmp(&c, in(x), in(y), false);
        if (fn == F_FDIM)
            m->result = r > 0 ? out(&c, xf_sub(&c, in(x), in(y), &XF_DBL)) : 0;
        else if (fn == F_FMAX)
            m->result = r > 0 || (r == 0 && !(x >> 63)) ? x : y;
        else
            m->result = r < 0 || (r == 0 && (x >> 63)) ? x : y;
        break;
    }
    case F_HYPOT:
        m->result = hypot_bits(&c, m);
        break;
    case F_NEXTAFTER:
        m->result = nextafter_bits(m);
        break;
    case F_LDEXP:
    case F_SCALB:
        if (is_nan(x))
            m->result = nan_of(m, x);
        else
            m->result = out(&c, xf_scalb(&c, in(x), m->n, &XF_WORK));
        break;
    case F_FREXP: {
        xf a = in(x);
        if (a.cls != XF_NUM) {
            m->result = is_nan(x) ? nan_of(m, x) : x;
            break;
        }
        int32_t e = (int32_t)xf_to_int(&c, xf_logb(&c, a), 32) + 1;
        m->result = out(&c, xf_scalb(&c, a, -e, &XF_WORK));
        m->iresult = e;
        break;
    }
    case F_MODF: {
        if (is_nan(x)) {
            m->result = m->dout = nan_of(m, x);
            break;
        }
        xf a = in(x), t = integral(&c, a, XF_TOWARDZERO);
        m->dout = out(&c, t);
        if (is_inf(x)) {
            m->result = x & SIGN;
        } else {
            xf f = xf_sub(&c, a, t, &XF_WORK);
            if (f.cls == XF_ZERO)
                f.sign = a.sign;
            m->result = out(&c, f);
        }
        break;
    }
    case F_RINTTOL:
        m->iresult = (int32_t)xf_to_int(&c, xf_rint(&c, in(x), -1), 32);
        break;
    case F_ROUNDTOL:
        m->iresult = (int32_t)xf_to_int(&c, round_half_away(&c, in(x)), 32);
        break;
    case F_ISNAN:
        m->iresult = is_nan(x);
        break;
    case F_ISFINITE:
        m->iresult = (x & EXPMASK) != EXPMASK;
        break;
    case F_ISNORMAL:
        m->iresult = (x & EXPMASK) != EXPMASK && (x & EXPMASK) != 0;
        break;
    case F_SIGNBIT:
        m->iresult = (int32_t)(x >> 63);
        break;
    default:
        m->result = d_d(&c, m, fn);
        break;
    }
    m->flags |= c.flags;
}
