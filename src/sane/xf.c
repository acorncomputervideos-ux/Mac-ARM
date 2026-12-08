/*
 * xf: software floating point for SANE - original code (see xf.h).
 */
#include "sane/xf.h"

/* Precision and exponent ranges. A value is normal from 2^emin up; below
 * that it is denormal (fewer significant bits), as in IEEE 754. */
const struct xfrange XF_EXT = { 64, -16382, 16383 };
const struct xfrange XF_DBL = { 53, -1022, 1023 };
const struct xfrange XF_SGL = { 24, -126, 127 };
const struct xfrange XF_EXT_AS_DBL = { 53, -16382, 16383 };
const struct xfrange XF_EXT_AS_SGL = { 24, -16382, 16383 };
/* working precision: 8 bits of the 128 are left as guard bits */
const struct xfrange XF_WORK = { 120, -(1 << 24), 1 << 24 };

/* ---- 128-bit integers ---- */
u128 u128_shl(u128 a, int n)
{
    if (n <= 0) return a;
    if (n >= 128) return (u128){ 0, 0 };
    if (n >= 64) return (u128){ a.lo << (n - 64), 0 };
    return (u128){ a.hi << n | a.lo >> (64 - n), a.lo << n };
}

u128 u128_shr(u128 a, int n)
{
    if (n <= 0) return a;
    if (n >= 128) return (u128){ 0, 0 };
    if (n >= 64) return (u128){ 0, a.hi >> (n - 64) };
    return (u128){ a.hi >> n, a.lo >> n | a.hi << (64 - n) };
}

u128 u128_shr_jam(u128 a, int32_t n)
{
    if (n <= 0) return a;
    if (n >= 128) return (u128){ 0, u128_zero(a) ? 0 : 1 };
    u128 r = u128_shr(a, n);
    if (!u128_zero(u128_sub(a, u128_shl(r, n))))
        r.lo |= 1;
    return r;
}

u128 u128_add(u128 a, u128 b, bool *carry)
{
    u128 r = { a.hi + b.hi, a.lo + b.lo };
    if (r.lo < a.lo)
        r.hi++;
    *carry = r.hi < a.hi || (r.hi == a.hi && r.lo < a.lo);
    return r;
}

u128 u128_sub(u128 a, u128 b)
{
    u128 r = { a.hi - b.hi, a.lo - b.lo };
    if (a.lo < b.lo)
        r.hi--;
    return r;
}

static int clz64(uint64_t v) { return v ? __builtin_clzll(v) : 64; }
int u128_clz(u128 a) { return a.hi ? clz64(a.hi) : 64 + clz64(a.lo); }

static u128 bit(int n) { return u128_shl((u128){ 0, 1 }, n); }
static u128 low_mask(int n) { return u128_sub(bit(n), (u128){ 0, 1 }); }   /* n < 128 */
static u128 and128(u128 a, u128 b) { return (u128){ a.hi & b.hi, a.lo & b.lo }; }
static u128 andn128(u128 a, u128 b) { return (u128){ a.hi & ~b.hi, a.lo & ~b.lo }; }

/* 128 x 128 -> 256 bits: r[0] the low word */
static void mul128(u128 a, u128 b, uint64_t r[4])
{
    typedef unsigned __int128 w;
    w p00 = (w)a.lo * b.lo, p01 = (w)a.lo * b.hi, p10 = (w)a.hi * b.lo, p11 = (w)a.hi * b.hi;
    r[0] = (uint64_t)p00;
    w mid = (p00 >> 64) + (uint64_t)p01 + (uint64_t)p10;
    r[1] = (uint64_t)mid;
    w top = (mid >> 64) + (p01 >> 64) + (p10 >> 64) + (uint64_t)p11;
    r[2] = (uint64_t)top;
    r[3] = (uint64_t)((top >> 64) + (p11 >> 64));
}

/* ---- special values ---- */
xf xf_zero(int sign) { return (xf){ XF_ZERO, (uint8_t)sign, 0, { 0, 0 } }; }
xf xf_inf(int sign) { return (xf){ XF_INF, (uint8_t)sign, 0, { 0, 0 } }; }
xf xf_one(void) { return (xf){ XF_NUM, 0, 0, { 1ull << 63, 0 } }; }

xf xf_nan(int code)
{
    return (xf){ XF_NAN, 0, 0, { 1ull << 62 | (uint64_t)(code & 0xff) << 54, 0 } };
}

bool xf_is_snan(xf a) { return a.cls == XF_NAN && !(a.sig.hi & 1ull << 62); }
int xf_nan_code(xf a) { return (int)(a.sig.hi >> 54 & 0xff); }

xf xf_nan_result(xfctx *c, xf a, xf b)
{
    if (xf_is_snan(a) || xf_is_snan(b))
        c->flags |= XF_INVALID;
    xf r;
    if (a.cls == XF_NAN && b.cls == XF_NAN)
        r = xf_nan_code(a) >= xf_nan_code(b) ? a : b;   /* the larger code wins */
    else
        r = a.cls == XF_NAN ? a : b;
    r.sig.hi |= 1ull << 62;
    return r;
}

static xf quiet(xfctx *c, xf a)
{
    return xf_nan_result(c, a, a);
}

static xf invalid(xfctx *c, int code)
{
    c->flags |= XF_INVALID;
    return xf_nan(code);
}

xf xf_from_u128(int sign, u128 v)
{
    if (u128_zero(v))
        return xf_zero(sign);
    int n = u128_clz(v);
    return (xf){ XF_NUM, (uint8_t)sign, 127 - n, u128_shl(v, n) };
}

xf xf_from_int(int64_t v)
{
    uint64_t m = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    return xf_from_u128(v < 0, (u128){ 0, m });
}

xf xf_neg(xf a) { a.sign ^= 1; return a; }
xf xf_abs(xf a) { a.sign = 0; return a; }

/* ---- rounding ---- */
xf xf_round(xfctx *c, int sign, int32_t exp, u128 sig, const struct xfrange *r)
{
    if (u128_zero(sig))
        return xf_zero(sign);
    int n = u128_clz(sig);
    sig = u128_shl(sig, n);
    exp -= n;
    bool tiny = false;
    if (exp < r->emin) {                            /* denormal: fewer bits */
        int64_t d = (int64_t)r->emin - exp;
        sig = u128_shr_jam(sig, d > 130 ? 130 : (int32_t)d);
        exp = r->emin;
        tiny = true;
    }
    int drop = 128 - r->prec;
    u128 mask = low_mask(drop);
    u128 rest = and128(sig, mask);
    sig = andn128(sig, mask);
    if (!u128_zero(rest)) {
        c->flags |= XF_INEXACT;
        if (tiny)
            c->flags |= XF_UNDERFLOW;
        bool up;
        switch (c->round) {
        case XF_UPWARD:     up = !sign; break;
        case XF_DOWNWARD:   up = sign; break;
        case XF_TOWARDZERO: up = false; break;
        default: {
            int k = u128_cmp(rest, bit(drop - 1));
            up = k > 0 || (k == 0 && !u128_zero(and128(sig, bit(drop))));
        }
        }
        if (up) {
            bool carry;
            sig = u128_add(sig, bit(drop), &carry);
            if (carry) {
                sig = (u128){ 1ull << 63, 0 };
                exp++;
            }
        }
    }
    if (u128_zero(sig))
        return xf_zero(sign);
    n = u128_clz(sig);
    sig = u128_shl(sig, n);
    exp -= n;
    if (exp > r->emax) {
        c->flags |= XF_OVERFLOW | XF_INEXACT;
        bool to_inf = c->round == XF_NEAREST || (c->round == XF_UPWARD && !sign) ||
                      (c->round == XF_DOWNWARD && sign);
        if (to_inf)
            return xf_inf(sign);
        return (xf){ XF_NUM, (uint8_t)sign, r->emax, andn128((u128){ ~0ull, ~0ull }, mask) };
    }
    return (xf){ XF_NUM, (uint8_t)sign, exp, sig };
}

xf xf_round_to(xfctx *c, xf a, const struct xfrange *r)
{
    if (a.cls != XF_NUM)
        return a;
    return xf_round(c, a.sign, a.exp, a.sig, r);
}

/* ---- arithmetic ---- */
static xf addsub(xfctx *c, xf a, xf b, const struct xfrange *r)
{
    if (a.cls == XF_NAN || b.cls == XF_NAN)
        return xf_nan_result(c, a, b);
    if (a.cls == XF_INF) {
        if (b.cls == XF_INF && a.sign != b.sign)
            return invalid(c, NAN_ADD);
        return a;
    }
    if (b.cls == XF_INF)
        return b;
    if (a.cls == XF_ZERO && b.cls == XF_ZERO)
        return a.sign == b.sign ? a : xf_zero(c->round == XF_DOWNWARD);
    if (a.cls == XF_ZERO)
        return xf_round_to(c, b, r);
    if (b.cls == XF_ZERO)
        return xf_round_to(c, a, r);
    if (a.exp < b.exp || (a.exp == b.exp && u128_cmp(a.sig, b.sig) < 0)) {
        xf t = a;
        a = b;
        b = t;
    }
    int64_t d = (int64_t)a.exp - b.exp;
    u128 bs = u128_shr_jam(b.sig, d > 130 ? 130 : (int32_t)d);
    if (a.sign == b.sign) {
        bool carry;
        u128 s = u128_add(a.sig, bs, &carry);
        int32_t e = a.exp;
        if (carry) {
            s = u128_shr_jam(s, 1);
            s.hi |= 1ull << 63;
            e++;
        }
        return xf_round(c, a.sign, e, s, r);
    }
    u128 s = u128_sub(a.sig, bs);
    if (u128_zero(s))
        return xf_zero(c->round == XF_DOWNWARD);
    return xf_round(c, a.sign, a.exp, s, r);
}

xf xf_add(xfctx *c, xf a, xf b, const struct xfrange *r) { return addsub(c, a, b, r); }

xf xf_sub(xfctx *c, xf a, xf b, const struct xfrange *r)
{
    if (b.cls != XF_NAN)
        b.sign ^= 1;
    return addsub(c, a, b, r);
}

xf xf_mul(xfctx *c, xf a, xf b, const struct xfrange *r)
{
    if (a.cls == XF_NAN || b.cls == XF_NAN)
        return xf_nan_result(c, a, b);
    int sign = a.sign ^ b.sign;
    if (a.cls == XF_INF || b.cls == XF_INF) {
        if (a.cls == XF_ZERO || b.cls == XF_ZERO)
            return invalid(c, NAN_MUL);
        return xf_inf(sign);
    }
    if (a.cls == XF_ZERO || b.cls == XF_ZERO)
        return xf_zero(sign);
    uint64_t p[4];
    mul128(a.sig, b.sig, p);
    u128 top = { p[3], p[2] };
    if (p[1] | p[0])
        top.lo |= 1;
    return xf_round(c, sign, a.exp + b.exp + 1, top, r);
}

xf xf_div(xfctx *c, xf a, xf b, const struct xfrange *r)
{
    if (a.cls == XF_NAN || b.cls == XF_NAN)
        return xf_nan_result(c, a, b);
    int sign = a.sign ^ b.sign;
    if (a.cls == XF_INF)
        return b.cls == XF_INF ? invalid(c, NAN_DIV) : xf_inf(sign);
    if (b.cls == XF_INF)
        return xf_zero(sign);
    if (b.cls == XF_ZERO) {
        if (a.cls == XF_ZERO)
            return invalid(c, NAN_DIV);
        c->flags |= XF_DIVBYZERO;
        return xf_inf(sign);
    }
    if (a.cls == XF_ZERO)
        return xf_zero(sign);
    /* restoring division, one quotient bit at a time; rem has a 129th bit */
    u128 rem = a.sig, q = { 0, 0 };
    int32_t e = a.exp - b.exp;
    bool top = false;
    if (u128_cmp(rem, b.sig) < 0) {
        top = rem.hi >> 63;
        rem = u128_shl(rem, 1);
        e--;
    }
    for (int i = 0; i < 128; i++) {
        q = u128_shl(q, 1);
        if (top || u128_cmp(rem, b.sig) >= 0) {
            rem = u128_sub(rem, b.sig);
            q.lo |= 1;
        }
        top = rem.hi >> 63;
        rem = u128_shl(rem, 1);
    }
    if (top || !u128_zero(rem))
        q.lo |= 1;      /* only the 128th bit: the quotient's error is below one unit there */
    return xf_round(c, sign, e, q, r);
}

/* 192-bit helpers for the square root */
static void w3_shl2_or(uint64_t r[3], unsigned two)
{
    r[2] = r[2] << 2 | r[1] >> 62;
    r[1] = r[1] << 2 | r[0] >> 62;
    r[0] = r[0] << 2 | two;
}
static int w3_cmp(const uint64_t a[3], const uint64_t b[3])
{
    for (int i = 2; i >= 0; i--)
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return 0;
}
static void w3_sub(uint64_t a[3], const uint64_t b[3])
{
    unsigned borrow = 0;
    for (int i = 0; i < 3; i++) {
        uint64_t x = a[i] - b[i] - borrow;
        borrow = (a[i] < b[i]) || (a[i] == b[i] && borrow);
        a[i] = x;
    }
}

xf xf_sqrt(xfctx *c, xf a, const struct xfrange *r)
{
    if (a.cls == XF_NAN)
        return quiet(c, a);
    if (a.cls == XF_ZERO)
        return a;
    if (a.sign)
        return invalid(c, NAN_SQRT);
    if (a.cls == XF_INF)
        return a;
    /* value = sig * 2^E, E = exp - 127; radicand R = sig * 2^j with E - j even */
    int32_t E = a.exp - 127;
    int j = (E & 1) ? 127 : 128;
    uint64_t R[4] = { 0, 0, 0, 0 };
    if (j == 128) {
        R[3] = a.sig.hi;
        R[2] = a.sig.lo;
    } else {
        R[3] = a.sig.hi >> 1;
        R[2] = a.sig.hi << 63 | a.sig.lo >> 1;
        R[1] = a.sig.lo << 63;
    }
    uint64_t rem[3] = { 0, 0, 0 }, root[3] = { 0, 0, 0 };
    for (int i = 0; i < 128; i++) {
        int b = 254 - 2 * i;                        /* the pair's low bit */
        unsigned two = (unsigned)(R[b / 64] >> (b % 64)) & 3;
        w3_shl2_or(rem, two);
        uint64_t trial[3] = { root[0], root[1], root[2] };
        w3_shl2_or(trial, 1);
        root[2] = root[2] << 1 | root[1] >> 63;
        root[1] = root[1] << 1 | root[0] >> 63;
        root[0] <<= 1;
        if (w3_cmp(rem, trial) >= 0) {
            w3_sub(rem, trial);
            root[0] |= 1;
        }
    }
    u128 s = { root[1], root[0] };
    if (rem[0] | rem[1] | rem[2])
        s.lo |= 1;
    int32_t half = (E - j) / 2;                     /* exact: E - j is even */
    return xf_round(c, 0, half + 127, s, r);
}

xf xf_rem(xfctx *c, xf a, xf b, int *quo)
{
    *quo = 0;
    if (a.cls == XF_NAN || b.cls == XF_NAN)
        return xf_nan_result(c, a, b);
    if (a.cls == XF_INF || b.cls == XF_ZERO)
        return invalid(c, NAN_REM);
    if (b.cls == XF_INF || a.cls == XF_ZERO)
        return a;
    /* a = A 2^ea, b = B 2^eb with 64-bit integers A and B */
    uint64_t A = a.sig.hi, B = b.sig.hi;
    int32_t ea = a.exp - 63, eb = b.exp - 63;
    int32_t d = ea - eb, e = eb;
    u128 Bv = { 0, B };
    if (d < -1)
        return a;                                   /* |a| < |b| / 2 */
    if (d == -1) {                                  /* b = 2B 2^ea */
        Bv = (u128){ B >> 63, B << 1 };
        e = ea;
        d = 0;
    }
    u128 R = { 0, A };
    uint32_t q = 0;
    if (u128_cmp(R, Bv) >= 0) {
        R = u128_sub(R, Bv);
        q = 1;
    }
    for (int32_t i = 0; i < d; i++) {
        R = u128_shl(R, 1);
        q <<= 1;
        if (u128_cmp(R, Bv) >= 0) {
            R = u128_sub(R, Bv);
            q |= 1;
        }
    }
    /* a = q b + R 2^e, 0 <= R < b: round q to nearest, ties to even */
    int k = u128_cmp(u128_shl(R, 1), Bv);
    int sign = a.sign;
    if (k > 0 || (k == 0 && (q & 1))) {
        R = u128_sub(Bv, R);
        q++;
        sign ^= 1;
    }
    int qs = (int)(q & 0x7f);
    *quo = (a.sign ^ b.sign) ? -qs : qs;
    if (u128_zero(R))
        return xf_zero(a.sign);
    return xf_round(c, sign, e + 127, R, &XF_EXT);  /* exact */
}

xf xf_rint(xfctx *c, xf a, int round)
{
    if (a.cls == XF_NAN)
        return quiet(c, a);
    if (a.cls != XF_NUM || a.exp >= 127)
        return a;
    if (round < 0)
        round = c->round;
    int32_t fb = 127 - a.exp;                       /* fraction bits */
    u128 ip = { 0, 0 };
    int k;                                          /* the fraction against one half */
    if (fb > 128) {
        k = -1;
    } else if (fb == 128) {
        k = u128_cmp(a.sig, bit(127));
    } else {
        ip = u128_shr(a.sig, fb);
        u128 rest = and128(a.sig, low_mask(fb));
        if (u128_zero(rest))
            return a;
        k = u128_cmp(rest, bit(fb - 1));
    }
    c->flags |= XF_INEXACT;
    bool up;
    switch (round) {
    case XF_UPWARD:     up = !a.sign; break;
    case XF_DOWNWARD:   up = a.sign; break;
    case XF_TOWARDZERO: up = false; break;
    default:            up = k > 0 || (k == 0 && (ip.lo & 1)); break;
    }
    if (up) {
        bool carry;
        ip = u128_add(ip, (u128){ 0, 1 }, &carry);
    }
    return xf_from_u128(a.sign, ip);
}

xf xf_scalb(xfctx *c, xf a, int32_t n, const struct xfrange *r)
{
    if (a.cls == XF_NAN)
        return quiet(c, a);
    if (a.cls != XF_NUM)
        return a;
    if (n > (1 << 20)) n = 1 << 20;
    if (n < -(1 << 20)) n = -(1 << 20);
    return xf_round(c, a.sign, a.exp + n, a.sig, r);
}

xf xf_logb(xfctx *c, xf a)
{
    if (a.cls == XF_NAN)
        return quiet(c, a);
    if (a.cls == XF_INF)
        return xf_inf(0);
    if (a.cls == XF_ZERO) {
        c->flags |= XF_DIVBYZERO;
        return xf_inf(1);
    }
    /* IEEE 754-1985: a denormal's unbiased exponent is the minimum */
    return xf_from_int(a.exp < XF_EXT.emin ? XF_EXT.emin : a.exp);
}

int xf_cmp(xfctx *c, xf a, xf b, bool signal_unordered)
{
    if (a.cls == XF_NAN || b.cls == XF_NAN) {
        if (signal_unordered || xf_is_snan(a) || xf_is_snan(b))
            c->flags |= XF_INVALID;
        return 2;
    }
    if (a.cls == XF_ZERO && b.cls == XF_ZERO)
        return 0;
    if (a.cls == XF_ZERO) return b.sign ? 1 : -1;
    if (b.cls == XF_ZERO) return a.sign ? -1 : 1;
    if (a.sign != b.sign)
        return a.sign ? -1 : 1;
    int m;                                          /* magnitudes */
    if (a.cls == XF_INF || b.cls == XF_INF)
        m = (a.cls == XF_INF) - (b.cls == XF_INF);
    else if (a.exp != b.exp)
        m = a.exp < b.exp ? -1 : 1;
    else
        m = u128_cmp(a.sig, b.sig);
    return a.sign ? -m : m;
}

int64_t xf_to_int(xfctx *c, xf a, int bits)
{
    int64_t lo = bits == 64 ? INT64_MIN : -((int64_t)1 << (bits - 1));
    xf r = xf_rint(c, a, -1);
    if (r.cls == XF_ZERO)
        return 0;
    if (r.cls != XF_NUM || r.exp > 63) {
        c->flags |= XF_INVALID;
        return lo;
    }
    uint64_t m = u128_shr(r.sig, 127 - r.exp).lo;
    uint64_t limit = (uint64_t)1 << (bits - 1);    /* 2^(bits-1) */
    if (m > limit - (r.sign ? 0 : 1)) {
        c->flags |= XF_INVALID;
        return lo;
    }
    return r.sign ? (int64_t)(0 - m) : (int64_t)m;
}

/* ---- packing ---- */
static uint64_t be64(const uint8_t *b)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++)
        v = v << 8 | b[i];
    return v;
}

static void put64(uint8_t *b, uint64_t v)
{
    for (int i = 7; i >= 0; i--, v >>= 8)
        b[i] = (uint8_t)v;
}

static xf unpack(int sign, int32_t e, uint64_t m, int32_t emax_biased, int32_t bias, int fbits)
{
    /* m holds the significand with its integer bit at bit 63 (explicit or added) */
    if (e == emax_biased) {
        uint64_t f = m << 1;
        if (!f)
            return xf_inf(sign);
        return (xf){ XF_NAN, (uint8_t)sign, 0, { m & ~(1ull << 63), 0 } };
    }
    (void)fbits;
    if (!m)
        return xf_zero(sign);
    int32_t ee = (e ? e : 1) - bias;
    return xf_round(&(xfctx){ 0, 0 }, sign, ee, (u128){ m, 0 }, &XF_WORK);   /* exact: normalizes */
}

xf xf_unpack_ext(const uint8_t b[10])
{
    unsigned se = (unsigned)b[0] << 8 | b[1];
    return unpack((int)(se >> 15), (int32_t)(se & 0x7fff), be64(b + 2), 0x7fff, 16383, 63);
}

xf xf_unpack_dbl(const uint8_t b[8])
{
    uint64_t v = be64(b);
    int32_t e = (int32_t)(v >> 52 & 0x7ff);
    uint64_t f = v & ((1ull << 52) - 1);
    uint64_t m = (e && e != 0x7ff ? 1ull << 52 : 0) | f;
    return unpack((int)(v >> 63), e, m << 11, 0x7ff, 1023, 52);
}

xf xf_unpack_sgl(const uint8_t b[4])
{
    uint32_t v = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
    int32_t e = (int32_t)(v >> 23 & 0xff);
    uint64_t f = v & ((1u << 23) - 1);
    uint64_t m = (e && e != 0xff ? 1ull << 23 : 0) | f;
    return unpack((int)(v >> 31), e, m << 40, 0xff, 127, 23);
}

/* The significand of a (rounded to the format) as an integer of fbits + 1
 * bits, with its biased exponent. */
static uint64_t pack_num(xf a, int32_t emin, int32_t bias, int shift, int32_t *e)
{
    uint64_t m = a.sig.hi;
    if (a.exp >= emin) {
        *e = a.exp + bias;
        return m >> shift;
    }
    int32_t d = emin - a.exp;
    *e = 0;
    return d + shift >= 64 ? 0 : m >> (shift + d);
}

void xf_pack_ext(xf a, uint8_t b[10])
{
    unsigned se = (unsigned)a.sign << 15;
    uint64_t m = 0;
    if (a.cls == XF_INF) {
        se |= 0x7fff;
    } else if (a.cls == XF_NAN) {
        se |= 0x7fff;
        m = a.sig.hi & ~(1ull << 63);
        if (!(m << 1))
            m = 1ull << 62;
    } else if (a.cls == XF_NUM) {
        int32_t e;
        m = pack_num(a, -16382, 16383, 0, &e);
        se |= (unsigned)e;
    }
    b[0] = (uint8_t)(se >> 8);
    b[1] = (uint8_t)se;
    put64(b + 2, m);
}

void xf_pack_dbl(xf a, uint8_t b[8])
{
    uint64_t v = (uint64_t)a.sign << 63;
    if (a.cls == XF_INF) {
        v |= 0x7ffull << 52;
    } else if (a.cls == XF_NAN) {
        uint64_t f = (a.sig.hi >> 11) & ((1ull << 52) - 1);
        v |= 0x7ffull << 52 | (f ? f : 1ull << 51);
    } else if (a.cls == XF_NUM) {
        int32_t e;
        uint64_t m = pack_num(a, -1022, 1023, 11, &e);
        v |= (uint64_t)e << 52 | (m & ((1ull << 52) - 1));
    }
    put64(b, v);
}

void xf_pack_sgl(xf a, uint8_t b[4])
{
    uint32_t v = (uint32_t)a.sign << 31;
    if (a.cls == XF_INF) {
        v |= 0xffu << 23;
    } else if (a.cls == XF_NAN) {
        uint32_t f = (uint32_t)(a.sig.hi >> 40) & ((1u << 23) - 1);
        v |= 0xffu << 23 | (f ? f : 1u << 22);
    } else if (a.cls == XF_NUM) {
        int32_t e;
        uint64_t m = pack_num(a, -126, 127, 40, &e);
        v |= (uint32_t)e << 23 | ((uint32_t)m & ((1u << 23) - 1));
    }
    b[0] = (uint8_t)(v >> 24);
    b[1] = (uint8_t)(v >> 16);
    b[2] = (uint8_t)(v >> 8);
    b[3] = (uint8_t)v;
}
