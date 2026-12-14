/*
 * SANE's elementary functions (Elems68K) - original code (see sane.h).
 *
 * Each function works in xf's 120-bit working precision, with series
 * after argument reduction, and rounds once to extended at the end, so
 * results are within a hair of correctly rounded. Argument reduction for
 * sin, cos and tan is exact for every extended argument: it multiplies by
 * the bits of 2/pi the argument's exponent calls for (Payne and Hanek),
 * from a table tools/mksaneconsts.py computes.
 */
#include "sane/sane.h"
#include "sane/consts.inc"

#define W (&XF_WORK)
#define ADD(a, b) xf_add(w, (a), (b), W)
#define SUB(a, b) xf_sub(w, (a), (b), W)
#define MUL(a, b) xf_mul(w, (a), (b), W)
#define DIV(a, b) xf_div(w, (a), (b), W)
#define I(n) xf_from_int(n)

static xf konst(int32_t e, uint64_t hi, uint64_t lo)
{
    xfctx c = { XF_NEAREST, 0 };
    return xf_round(&c, 0, e, (u128){ hi, lo }, W);
}
static xf ln2(void) { return konst(SANE_LN2_EXP, SANE_LN2_HI, SANE_LN2_LO); }
static xf pio2(void) { return konst(SANE_PIO2_EXP, SANE_PIO2_HI, SANE_PIO2_LO); }

/* Terms below 2^-124 of the sum no longer matter. */
static bool negligible(xf term, xf sum)
{
    return term.cls == XF_ZERO || (sum.cls == XF_NUM && term.exp < sum.exp - 124);
}

/* The working result, rounded to extended; the working exceptions carry over. */
static xf done(xfctx *c, const xfctx *w, xf r)
{
    c->flags |= w->flags & (XF_INVALID | XF_DIVBYZERO | XF_INEXACT);
    if (w->flags & XF_OVERFLOW) c->flags |= XF_OVERFLOW | XF_INEXACT;
    if (w->flags & XF_UNDERFLOW) c->flags |= XF_UNDERFLOW | XF_INEXACT;
    return xf_round_to(c, r, &XF_EXT);
}

static xf nan_in(xfctx *c, xf x)
{
    return xf_nan_result(c, x, x);
}

static xf domain(xfctx *c, int code)
{
    c->flags |= XF_INVALID;
    return xf_nan(code);
}

/* s + s^3/3 + s^5/5 + ...  (atanh s) */
static xf atanh_series(xfctx *w, xf s)
{
    xf s2 = MUL(s, s), term = s, sum = s;
    for (int k = 3; k < 400; k += 2) {
        term = MUL(term, s2);
        xf t = DIV(term, I(k));
        if (negligible(t, sum))
            break;
        sum = ADD(sum, t);
    }
    return sum;
}

/* ln x for finite x > 0 */
static xf ln_w(xfctx *w, xf x)
{
    int32_t e = x.exp;
    xf m = x;
    m.exp = 0;                                       /* 1 <= m < 2 */
    xf sqrt2 = xf_sqrt(w, I(2), W);
    if (xf_cmp(w, m, sqrt2, false) > 0) {
        m.exp = -1;
        e++;
    }
    xf s = DIV(SUB(m, xf_one()), ADD(m, xf_one()));
    xf lnm = s.cls == XF_ZERO ? s : xf_scalb(w, atanh_series(w, s), 1, W);
    if (!e)
        return lnm;
    return ADD(MUL(I(e), ln2()), lnm);
}

/* ln(1 + x) for finite x > -1 */
static xf ln1_w(xfctx *w, xf x)
{
    if (x.cls == XF_ZERO)
        return x;
    if (x.exp < -2) {                                /* |x| < 1/4 */
        xf s = DIV(x, ADD(I(2), x));
        return xf_scalb(w, atanh_series(w, s), 1, W);
    }
    return ln_w(w, ADD(xf_one(), x));
}

/* e^x for finite x, |x| < 2^21 */
static xf exp_w(xfctx *w, xf x)
{
    if (x.cls == XF_ZERO)
        return xf_one();
    xf k = xf_rint(&(xfctx){ XF_NEAREST, 0 }, DIV(x, ln2()), XF_NEAREST);
    int64_t kk = xf_to_int(&(xfctx){ XF_NEAREST, 0 }, k, 64);
    xf r = SUB(x, MUL(k, ln2()));                    /* |r| <= ln2 / 2, nearly */
    r = xf_scalb(w, r, -8, W);
    xf sum = xf_one(), term = xf_one();
    for (int n = 1; n < 60; n++) {
        term = DIV(MUL(term, r), I(n));
        if (negligible(term, sum))
            break;
        sum = ADD(sum, term);
    }
    for (int i = 0; i < 8; i++)
        sum = MUL(sum, sum);
    return xf_scalb(w, sum, (int32_t)kk, W);
}

/* e^x - 1 for finite x, |x| < 2^21 */
static xf exp1_w(xfctx *w, xf x)
{
    if (x.cls == XF_ZERO)
        return x;
    if (x.exp < -1) {                                /* |x| < 1/2: the series itself */
        xf sum = x, term = x;
        for (int n = 2; n < 80; n++) {
            term = DIV(MUL(term, x), I(n));
            if (negligible(term, sum))
                break;
            sum = ADD(sum, term);
        }
        return sum;
    }
    return SUB(exp_w(w, x), xf_one());
}

/* Exponentials of very large arguments: overflow or underflow at once. */
static xf exp_huge(xfctx *c, int neg_result_small)
{
    return xf_round(c, 0, neg_result_small ? -(1 << 22) : 1 << 22, (u128){ 1ull << 63, 0 }, &XF_EXT);
}

/* ---- logarithms ---- */
xf sane_ln(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.sign && x.cls != XF_ZERO) return domain(c, NAN_LOG);
    if (x.cls == XF_ZERO) { c->flags |= XF_DIVBYZERO; return xf_inf(1); }
    if (x.cls == XF_INF) return x;
    if (x.exp == 0 && x.sig.hi == 1ull << 63 && !x.sig.lo) return xf_zero(0);   /* ln 1 */
    xfctx w = { XF_NEAREST, 0 };
    return done(c, &w, ln_w(&w, x));
}

static bool power_of_two(xf x) { return x.cls == XF_NUM && x.sig.hi == 1ull << 63 && !x.sig.lo; }

xf sane_log2(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.sign && x.cls != XF_ZERO) return domain(c, NAN_LOG);
    if (x.cls == XF_ZERO) { c->flags |= XF_DIVBYZERO; return xf_inf(1); }
    if (x.cls == XF_INF) return x;
    if (power_of_two(x)) return xf_from_int(x.exp);                 /* exact */
    xfctx w = { XF_NEAREST, 0 };
    return done(c, &w, xf_div(&w, ln_w(&w, x), ln2(), W));
}

static xf ln1_common(xfctx *c, xf x, bool base2)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return x;
    if (x.cls == XF_INF) return x.sign ? domain(c, NAN_LOG) : x;
    xfctx w = { XF_NEAREST, 0 };
    int k = xf_cmp(&w, x, xf_neg(xf_one()), false);
    if (k < 0) return domain(c, NAN_LOG);
    if (k == 0) { c->flags |= XF_DIVBYZERO; return xf_inf(1); }
    xf r = ln1_w(&w, x);
    if (base2)
        r = xf_div(&w, r, ln2(), W);
    return done(c, &w, r);
}

xf sane_ln1(xfctx *c, xf x) { return ln1_common(c, x, false); }
xf sane_log21(xfctx *c, xf x) { return ln1_common(c, x, true); }

/* ---- exponentials ---- */
static xf exp_common(xfctx *c, xf x, bool base2, bool minus1)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return minus1 ? x : xf_one();
    if (x.cls == XF_INF) {
        if (!x.sign) return x;
        return minus1 ? xf_neg(xf_one()) : xf_zero(0);
    }
    if (x.exp > 20) {
        if (!x.sign) return exp_huge(c, 0);
        if (minus1) { c->flags |= XF_INEXACT; return xf_neg(xf_one()); }
        return exp_huge(c, 1);
    }
    xfctx w = { XF_NEAREST, 0 };
    if (base2) {
        xf k = xf_rint(&(xfctx){ 0, 0 }, x, XF_NEAREST);
        if (xf_cmp(&w, k, x, false) == 0) {          /* 2^n: exact */
            xf p = xf_scalb(c, xf_one(), (int32_t)xf_to_int(&w, k, 32), &XF_EXT);
            return minus1 ? xf_sub(c, p, xf_one(), &XF_EXT) : p;
        }
        x = xf_mul(&w, x, ln2(), W);
    }
    return done(c, &w, minus1 ? exp1_w(&w, x) : exp_w(&w, x));
}

xf sane_exp(xfctx *c, xf x) { return exp_common(c, x, false, false); }
xf sane_exp2(xfctx *c, xf x) { return exp_common(c, x, true, false); }
xf sane_exp1(xfctx *c, xf x) { return exp_common(c, x, false, true); }
xf sane_exp21(xfctx *c, xf x) { return exp_common(c, x, true, true); }

/* ---- powers ---- */
static xf ipow_w(xfctx *w, xf x, uint32_t n)
{
    xf r = xf_one();
    while (n) {
        if (n & 1)
            r = MUL(r, x);
        n >>= 1;
        if (n)
            x = MUL(x, x);
    }
    return r;
}

xf sane_xpwri(xfctx *c, xf x, int16_t i)
{
    if (i == 0) return xf_one();
    if (x.cls == XF_NAN) return nan_in(c, x);
    bool odd = i & 1;
    int sign = x.sign && odd;
    if (x.cls == XF_ZERO) {
        if (i > 0) return xf_zero(sign);
        c->flags |= XF_DIVBYZERO;
        return xf_inf(sign);
    }
    if (x.cls == XF_INF) return i > 0 ? xf_inf(sign) : xf_zero(sign);
    xfctx w = { XF_NEAREST, 0 };
    uint32_t n = (uint32_t)(i < 0 ? -(int32_t)i : i);
    xf r = ipow_w(&w, x, n);
    if (i < 0)
        r = xf_div(&w, xf_one(), r, W);
    return done(c, &w, r);
}

/* Whether a number is an integer, and if so whether it is odd. */
static bool integral(xf y, bool *odd)
{
    *odd = false;
    if (y.cls == XF_ZERO) return true;
    if (y.cls != XF_NUM) return false;
    if (y.exp >= 127) return true;
    if (y.exp < 0) return false;
    u128 frac_mask = u128_sub(u128_shl((u128){ 0, 1 }, 127 - y.exp), (u128){ 0, 1 });
    if ((y.sig.hi & frac_mask.hi) | (y.sig.lo & frac_mask.lo)) return false;
    *odd = (u128_shr(y.sig, 127 - y.exp).lo & 1) != 0;
    return true;
}

xf sane_xpwry(xfctx *c, xf x, xf y)
{
    if (x.cls == XF_NAN || y.cls == XF_NAN) return xf_nan_result(c, x, y);
    xfctx w = { XF_NEAREST, 0 };
    bool odd, yint = integral(y, &odd);
    if (y.cls == XF_ZERO)
        return x.cls == XF_ZERO || x.cls == XF_INF ? domain(c, NAN_POWER) : xf_one();
    int one = xf_cmp(&w, xf_abs(x), xf_one(), false);
    if (one == 0 && !x.sign)
        return y.cls == XF_INF ? domain(c, NAN_POWER) : xf_one();
    if (x.sign && !yint && x.cls != XF_ZERO) return domain(c, NAN_POWER);
    int sign = x.sign && yint && odd;
    if (x.cls == XF_ZERO) {
        if (!y.sign) return xf_zero(sign);
        c->flags |= XF_DIVBYZERO;
        return xf_inf(sign);
    }
    if (x.cls == XF_INF) return y.sign ? xf_zero(sign) : xf_inf(sign);
    if (y.cls == XF_INF) {
        if (one == 0) return domain(c, NAN_POWER);       /* (-1)^inf */
        return (one > 0) != (y.sign != 0) ? xf_inf(0) : xf_zero(0);
    }
    if (yint && y.exp < 15) {
        int16_t i = (int16_t)xf_to_int(&w, y, 32);
        xf r = sane_xpwri(c, x, i);
        return r;
    }
    if (y.cls == XF_NUM && y.exp == -1 && power_of_two(y) && !y.sign && !x.sign)
        return xf_sqrt(c, x, &XF_EXT);               /* x^0.5: exact when it can be */
    xf t = xf_mul(&w, y, ln_w(&w, xf_abs(x)), W);
    if (t.cls == XF_NUM && t.exp > 20) {
        xf r = exp_huge(c, t.sign);
        r.sign = (uint8_t)sign;
        return r;
    }
    xf r = exp_w(&w, t);
    r.sign = (uint8_t)sign;
    return done(c, &w, r);
}

xf sane_compound(xfctx *c, xf r, xf n)
{
    if (r.cls == XF_NAN || n.cls == XF_NAN) return xf_nan_result(c, r, n);
    xfctx w = { XF_NEAREST, 0 };
    if (n.cls == XF_ZERO) return xf_one();
    int k = xf_cmp(&w, r, xf_neg(xf_one()), false);
    if (k < 0) return domain(c, NAN_FINAN);
    if (k == 0) {
        if (!n.sign) return xf_zero(0);
        c->flags |= XF_DIVBYZERO;
        return xf_inf(0);
    }
    if (r.cls == XF_ZERO) return xf_one();
    xf t = xf_mul(&w, n, ln1_w(&w, r), W);
    if (t.cls == XF_INF) return t.sign ? xf_zero(0) : xf_inf(0);
    if (t.exp > 20) return exp_huge(c, t.sign);
    return done(c, &w, exp_w(&w, t));
}

xf sane_annuity(xfctx *c, xf r, xf n)
{
    if (r.cls == XF_NAN || n.cls == XF_NAN) return xf_nan_result(c, r, n);
    xfctx w = { XF_NEAREST, 0 };
    if (r.cls == XF_ZERO) return n;
    if (n.cls == XF_ZERO) return xf_zero(0);
    int k = xf_cmp(&w, r, xf_neg(xf_one()), false);
    if (k <= 0) return domain(c, NAN_FINAN);
    /* -expm1(-n ln(1 + r)) / r */
    xf t = xf_neg(xf_mul(&w, n, ln1_w(&w, r), W));
    xf e;
    if (t.cls == XF_INF)
        e = t.sign ? xf_neg(xf_one()) : xf_inf(0);
    else if (t.exp > 20)
        return t.sign ? xf_div(c, xf_one(), r, &XF_EXT) : exp_huge(c, 0);
    else
        e = exp1_w(&w, t);
    return done(c, &w, xf_div(&w, xf_neg(e), r, W));
}

/* ---- trigonometry ---- */
static int two_over_pi_bit(int32_t i)              /* bit i after the binary point, i >= 1 */
{
    int32_t k = (i - 1) / 32;
    if (k >= SANE_TWO_OVER_PI_WORDS)
        return 0;
    return (int)(sane_two_over_pi[k] >> (31 - (i - 1) % 32) & 1);
}

/* |x| = (4m + q) pi/2 + r with |r| <= pi/4: returns q, and r in working precision. */
#define TW 320                                      /* bits of 2/pi used */
static int reduce(xfctx *w, xf x, xf *r)
{
    x.sign = 0;
    xf pio4 = pio2();
    pio4.exp--;
    if (xf_cmp(w, x, pio4, false) <= 0) {
        *r = x;
        return 0;
    }
    /* x = M 2^E with a 64-bit M (an extended argument) */
    uint64_t M = x.sig.hi;
    int32_t E = x.exp - 63;
    int32_t i0 = E - 1 > 1 ? E - 1 : 1;
    /* Tw: bits i0 .. i0+TW-1 of 2/pi; P = M Tw, little-endian 32-bit words */
    uint32_t tw[TW / 32] = { 0 };
    for (int j = 0; j < TW; j++)
        if (two_over_pi_bit(i0 + j))
            tw[(TW - 1 - j) / 32] |= 1u << ((TW - 1 - j) % 32);
    uint32_t P[TW / 32 + 3] = { 0 };
    uint32_t m[2] = { (uint32_t)M, (uint32_t)(M >> 32) };
    for (int a = 0; a < 2; a++) {
        uint64_t carry = 0;
        for (int b = 0; b < TW / 32; b++) {
            uint64_t t = (uint64_t)m[a] * tw[b] + P[a + b] + carry;
            P[a + b] = (uint32_t)t;
            carry = t >> 32;
        }
        for (int k = a + TW / 32; carry; k++) {
            uint64_t t = (uint64_t)P[k] + carry;
            P[k] = (uint32_t)t;
            carry = t >> 32;
        }
    }
    const int pbits = 32 * (TW / 32 + 3);
    /* the binary point of x 2/pi is above bit s of P */
    int32_t s = i0 + TW - 1 - E;
#define PBIT(i) ((i) >= 0 && (i) < pbits ? (int)(P[(i) / 32] >> ((i) % 32) & 1) : 0)
    int q = PBIT(s) | PBIT(s + 1) << 1;
    /* the fraction, from bit s-1 down: as a 128-bit significand */
    int neg = PBIT(s - 1);                          /* >= 1/2: take it from the next multiple */
    int32_t lead = -1;
    for (int32_t i = s - 1; i >= 0; i--)
        if (PBIT(i) != neg) { lead = i; break; }
    if (lead < 0) {                                 /* exactly 0 or 1/2 away: cannot happen for finite x */
        *r = xf_zero(0);
        return (q + neg) & 3;
    }
    u128 f = { 0, 0 };
    for (int k = 0; k < 128; k++) {
        f = u128_shl(f, 1);
        int32_t i = lead - k;
        if (i >= 0 && (PBIT(i) ^ neg))
            f.lo |= 1;
    }
#undef PBIT
    /* f / 2^127 * 2^(lead - s); with neg, the bits were complemented: 1 - frac (minus one unit far below) */
    xf fr = xf_round(w, 0, lead - s, f, W);
    if (neg) {
        q = (q + 1) & 3;
        fr.sign = 1;
    }
    *r = MUL(fr, pio2());
    return q;
}

static xf sin_series(xfctx *w, xf r)
{
    xf r2 = MUL(r, r), term = r, sum = r;
    for (int n = 2; n < 80; n += 2) {
        term = xf_neg(DIV(MUL(term, r2), I(n * (n + 1))));
        if (negligible(term, sum))
            break;
        sum = ADD(sum, term);
    }
    return sum;
}

static xf cos_series(xfctx *w, xf r)
{
    xf r2 = MUL(r, r), term = xf_one(), sum = xf_one();
    for (int n = 1; n < 80; n += 2) {
        term = xf_neg(DIV(MUL(term, r2), I(n * (n + 1))));
        if (negligible(term, sum))
            break;
        sum = ADD(sum, term);
    }
    return sum;
}

enum { SIN, COS, TAN };

static xf trig(xfctx *c, xf x, int which)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_INF) return domain(c, NAN_TRIG);
    if (x.cls == XF_ZERO) return which == COS ? xf_one() : x;
    xfctx w = { XF_NEAREST, 0 };
    xf r;
    int q = reduce(&w, x, &r);
    xf s = sin_series(&w, r), co = cos_series(&w, r), res;
    if (which == TAN) {
        res = q & 1 ? xf_neg(xf_div(&w, co, s, W)) : xf_div(&w, s, co, W);
        if (x.sign) res = xf_neg(res);
    } else {
        int k = (q + (which == COS)) & 3;        /* cos x = sin(x + pi/2) */
        res = k & 1 ? co : s;
        if (k & 2) res = xf_neg(res);
        if (which == SIN && x.sign) res = xf_neg(res);
    }
    w.flags |= XF_INEXACT;
    return done(c, &w, res);
}

xf sane_sin(xfctx *c, xf x) { return trig(c, x, SIN); }
xf sane_cos(xfctx *c, xf x) { return trig(c, x, COS); }
xf sane_tan(xfctx *c, xf x) { return trig(c, x, TAN); }

/* atan x for finite x, in working precision */
static xf atan_w(xfctx *w, xf x)
{
    if (x.cls == XF_ZERO)
        return x;
    int sign = x.sign;
    x.sign = 0;
    bool inv = xf_cmp(w, x, xf_one(), false) > 0;
    xf t = inv ? xf_div(w, xf_one(), x, W) : x;
    int halvings = 0;
    while (t.exp > -4) {                             /* t >= 1/16: atan t = 2 atan(t / (1 + sqrt(1 + t^2))) */
        t = DIV(t, ADD(xf_one(), xf_sqrt(w, ADD(xf_one(), MUL(t, t)), W)));
        halvings++;
    }
    xf t2 = MUL(t, t), term = t, sum = t;
    for (int k = 3; k < 200; k += 2) {
        term = xf_neg(MUL(term, t2));
        xf u = DIV(term, I(k));
        if (negligible(u, sum))
            break;
        sum = ADD(sum, u);
    }
    sum = xf_scalb(w, sum, halvings, W);
    if (inv)
        sum = SUB(pio2(), sum);
    sum.sign = (uint8_t)sign;
    w->flags |= XF_INEXACT;
    return sum;
}

xf sane_atan(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return x;
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    if (x.cls == XF_INF) {
        xf p = pio2();
        p.sign = x.sign;
        w->flags |= XF_INEXACT;
        return done(c, w, p);
    }
    return done(c, w, atan_w(w, x));
}

/* ---- more functions, for the 68881 (src/m68k/fpu.inc) ---- */
static xf ln10_w(xfctx *w) { return ln_w(w, I(10)); }

xf xf_asin(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return x;
    if (x.cls == XF_INF) return domain(c, NAN_INVTRIG);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    int k = xf_cmp(w, xf_abs(x), xf_one(), false);
    if (k > 0) return domain(c, NAN_INVTRIG);
    xf r;
    if (k == 0) {
        r = pio2();
        r.sign = x.sign;
        w->flags |= XF_INEXACT;
    } else {
        xf d = xf_sqrt(w, MUL(SUB(xf_one(), x), ADD(xf_one(), x)), W);   /* sqrt(1 - x^2) */
        r = atan_w(w, DIV(x, d));
    }
    return done(c, w, r);
}

xf xf_acos(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_INF) return domain(c, NAN_INVTRIG);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    int k = xf_cmp(w, xf_abs(x), xf_one(), false);
    if (k > 0) return domain(c, NAN_INVTRIG);
    if (k == 0 && !x.sign) return xf_zero(0);
    xf r;
    if (k == 0) {
        r = xf_scalb(w, pio2(), 1, W);              /* acos -1 = pi */
        w->flags |= XF_INEXACT;
    } else {
        /* 2 atan(sqrt((1 - x) / (1 + x))) */
        r = xf_scalb(w, atan_w(w, xf_sqrt(w, DIV(SUB(xf_one(), x), ADD(xf_one(), x)), W)), 1, W);
        w->flags |= XF_INEXACT;
    }
    return done(c, w, r);
}

xf xf_atanh(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return x;
    if (x.cls == XF_INF) return domain(c, NAN_INVTRIG);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    xf a = xf_abs(x);
    int k = xf_cmp(w, a, xf_one(), false);
    if (k > 0) return domain(c, NAN_INVTRIG);
    if (k == 0) { c->flags |= XF_DIVBYZERO; return xf_inf(x.sign); }
    /* atanh |x| = ln(1 + 2|x| / (1 - |x|)) / 2 */
    xf r = xf_scalb(w, ln1_w(w, DIV(xf_scalb(w, a, 1, W), SUB(xf_one(), a))), -1, W);
    r.sign = x.sign;
    return done(c, w, r);
}

xf xf_sinh(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO || x.cls == XF_INF) return x;
    if (x.exp > 20) { xf r = exp_huge(c, 0); r.sign = x.sign; return r; }
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    /* (E + E / (E + 1)) / 2 with E = e^|x| - 1 */
    xf e = exp1_w(w, xf_abs(x));
    xf r = xf_scalb(w, ADD(e, DIV(e, ADD(e, xf_one()))), -1, W);
    r.sign = x.sign;
    return done(c, w, r);
}

xf xf_cosh(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return xf_one();
    if (x.cls == XF_INF) return xf_inf(0);
    if (x.exp > 20) return exp_huge(c, 0);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    xf e = exp_w(w, xf_abs(x));
    return done(c, w, xf_scalb(w, ADD(e, DIV(xf_one(), e)), -1, W));
}

xf xf_tanh(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return x;
    if (x.cls == XF_INF || x.exp > 7) {            /* |x| >= 256: +-1 */
        xf r = xf_one();
        r.sign = x.sign;
        if (x.cls != XF_INF) c->flags |= XF_INEXACT;
        return r;
    }
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    /* E / (E + 2) with E = e^(2|x|) - 1 */
    xf e = exp1_w(w, xf_scalb(w, xf_abs(x), 1, W));
    xf r = DIV(e, ADD(e, I(2)));
    r.sign = x.sign;
    return done(c, w, r);
}

xf xf_exp10(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.cls == XF_ZERO) return xf_one();
    if (x.cls == XF_INF) return x.sign ? xf_zero(0) : x;
    if (x.exp > 15) return exp_huge(c, x.sign);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    bool odd;
    if (integral(x, &odd) && x.exp < 5) {
        int32_t n = (int32_t)xf_to_int(w, x, 32);
        if (n >= 0 && n <= 27)                        /* 10^27 < 2^90: exact */
            return done(c, w, ipow_w(w, I(10), (uint32_t)n));
    }
    return done(c, w, exp_w(w, MUL(x, ln10_w(w))));
}

xf xf_log10(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    if (x.sign && x.cls != XF_ZERO) return domain(c, NAN_LOG);
    if (x.cls == XF_ZERO) { c->flags |= XF_DIVBYZERO; return xf_inf(1); }
    if (x.cls == XF_INF) return x;
    if (x.exp == 0 && x.sig.hi == 1ull << 63 && !x.sig.lo) return xf_zero(0);
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    /* exact powers of ten (up to 10^27) give their exponent exactly */
    for (int n = 1; n <= 27; n++) {
        xf p = ipow_w(w, I(10), (uint32_t)n);
        if (xf_cmp(w, p, x, false) == 0)
            return xf_from_int(n);
    }
    return done(c, w, DIV(ln_w(w, x), ln10_w(w)));
}

/* The 68881's constant ROM values that are not exact: pi, e, and logarithms. */
xf xf_const(xfctx *c, int which)
{
    xfctx wc = { XF_NEAREST, 0 }, *w = &wc;
    xf r;
    switch (which) {
    case XF_C_PI: r = xf_scalb(w, pio2(), 1, W); break;
    case XF_C_E: r = exp_w(w, xf_one()); break;
    case XF_C_LN2: r = ln2(); break;
    case XF_C_LN10: r = ln10_w(w); break;
    case XF_C_LOG2E: r = DIV(xf_one(), ln2()); break;
    case XF_C_LOG10E: r = DIV(xf_one(), ln10_w(w)); break;
    default: r = DIV(ln2(), ln10_w(w)); break;        /* log10 2 */
    }
    w->flags = XF_INEXACT;
    return done(c, w, r);
}

/* ---- random numbers: x <- 16807 x mod (2^31 - 1) ---- */
xf sane_random(xfctx *c, xf x)
{
    if (x.cls == XF_NAN) return nan_in(c, x);
    xfctx w = { XF_TOWARDZERO, 0 };
    int64_t v = x.cls == XF_INF ? 0 : xf_to_int(&w, x, 64);
    const int64_t m = 2147483647;
    v %= m;
    if (v < 0) v += m;
    v = v * 16807 % m;
    return xf_from_int(v);
}
