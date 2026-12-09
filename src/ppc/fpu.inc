/*
 * The PowerPC floating-point unit (original code; docs/PPC.md),
 * included by src/ppc/ppc.c.
 *
 * IEEE 754 double and single precision in integer arithmetic (the kernel
 * is built without floating-point registers), with the FPSCR as the
 * architecture books describe it: sticky exception bits, FX, FEX, VX,
 * FR, FI and the result class (FPRF), the rounding modes, and the
 * enabled-exception rules (an enabled invalid operation or zero divide
 * leaves the target alone; enabled overflow and underflow deliver the
 * exponent-adjusted result). MSR[FE0,FE1] are taken as zero, as Mac OS
 * runs programs: no floating-point program exception is ever taken.
 *
 * A finite non-zero value is unpacked as sig * 2^(e - 63), sig with its
 * top bit (63) set; wider intermediates as sig128 * 2^(e - 127).
 */

typedef unsigned __int128 u128;

enum {
    FPSCR_FX = 0x80000000, FPSCR_FEX = 0x40000000, FPSCR_VX = 0x20000000, FPSCR_OX = 0x10000000,
    FPSCR_UX = 0x08000000, FPSCR_ZX = 0x04000000, FPSCR_XX = 0x02000000, FPSCR_VXSNAN = 0x01000000,
    FPSCR_VXISI = 0x00800000, FPSCR_VXIDI = 0x00400000, FPSCR_VXZDZ = 0x00200000, FPSCR_VXIMZ = 0x00100000,
    FPSCR_VXVC = 0x00080000, FPSCR_FR = 0x00040000, FPSCR_FI = 0x00020000, FPSCR_FPRF = 0x0001F000,
    FPSCR_FPCC = 0x0000F000, FPSCR_VXSOFT = 0x400, FPSCR_VXSQRT = 0x200, FPSCR_VXCVI = 0x100,
    FPSCR_VE = 0x80, FPSCR_OE = 0x40, FPSCR_UE = 0x20, FPSCR_ZE = 0x10, FPSCR_XE = 0x08,
    FPSCR_NI = 0x04, FPSCR_RN = 0x03,

    FPSCR_ALL_VX = FPSCR_VXSNAN | FPSCR_VXISI | FPSCR_VXIDI | FPSCR_VXZDZ | FPSCR_VXIMZ | FPSCR_VXVC |
                   FPSCR_VXSOFT | FPSCR_VXSQRT | FPSCR_VXCVI,
    FPSCR_EXCEPTIONS = FPSCR_OX | FPSCR_UX | FPSCR_ZX | FPSCR_XX | FPSCR_ALL_VX,
};

/* the result classes (FPRF) */
enum {
    FPRF_QNAN = 0x11, FPRF_NINF = 0x09, FPRF_NNORM = 0x08, FPRF_NDENORM = 0x18, FPRF_NZERO = 0x12,
    FPRF_PZERO = 0x02, FPRF_PDENORM = 0x14, FPRF_PNORM = 0x04, FPRF_PINF = 0x05,
};

#define DSIGN 0x8000000000000000ull
#define DEXP  0x7FF0000000000000ull
#define DFRAC 0x000FFFFFFFFFFFFFull
#define DQUIET 0x0008000000000000ull
#define DEFAULT_NAN 0x7FF8000000000000ull

/* what one operation did: new exception bits, and how it rounded */
struct fpst {
    uint32_t exc;
    bool inexact, up;           /* FI, FR */
    bool suppress;              /* an enabled invalid or zero divide: the target is left alone */
};

static int clz64(uint64_t v) { return v ? __builtin_clzll(v) : 64; }

static bool is_nan(uint64_t d) { return (d & DEXP) == DEXP && (d & DFRAC); }
static bool is_snan(uint64_t d) { return is_nan(d) && !(d & DQUIET); }
static bool is_inf(uint64_t d) { return (d & ~DSIGN) == DEXP; }
static bool is_zero(uint64_t d) { return !(d & ~DSIGN); }

/* a finite non-zero double, unpacked */
static uint64_t unpack(uint64_t d, int *e)
{
    int ex = (int)(d >> 52 & 0x7FF);
    uint64_t f = d & DFRAC;
    if (ex == 0) {
        int n = clz64(f);
        *e = -1011 - n;
        return f << n;
    }
    *e = ex - 1023;
    return (f | 1ull << 52) << 11;
}

/* K * 2^q, exactly representable, as a double */
static uint64_t exact_double(bool sign, uint64_t k, int q)
{
    uint64_t s = sign ? DSIGN : 0;
    if (!k)
        return s;
    int n = 63 - clz64(k);
    int e = q + n;
    if (e >= -1022) {
        uint64_t m = n <= 52 ? k << (52 - n) : k >> (n - 52);
        return s | (uint64_t)(e + 1023) << 52 | (m & DFRAC);
    }
    int sh = q + 1074;
    return s | (sh >= 0 ? k << sh : k >> -sh);
}

static int rounding(const struct ppc_cpu *cpu) { return cpu->fpscr & FPSCR_RN; }

/*
 * Round sig * 2^(e - 63) (plus a sticky bit below sig) to double or
 * single precision in the current mode, with the overflow, underflow
 * and inexact rules. Tininess is detected before rounding.
 */
static uint64_t round_pack(struct ppc_cpu *cpu, struct fpst *st, bool sign, int e, uint64_t sig, bool sticky,
                           bool single)
{
    int p = single ? 24 : 53, emin = single ? -126 : -1022, emax = single ? 127 : 1023;
    int bias_adjust = single ? 192 : 1536;
    int mode = rounding(cpu);

    if (!sig)
        return sign ? DSIGN : 0;
    bool tiny = e < emin;
    if (tiny && (cpu->fpscr & FPSCR_UE)) {
        e += bias_adjust;
        tiny = false;
        st->exc |= FPSCR_UX;
    }

    int e_in = e;
    for (int pass = 0; pass < 2; pass++) {
        int shift = tiny ? emin - e : 0;            /* bits lost to denormalization */
        int drop = 64 - p + shift;                  /* low bits of sig rounded off */
        uint64_t kept, rem, half;
        bool rem_sticky = sticky;
        if (drop >= 65) {
            kept = 0; rem = 0; half = 1; rem_sticky = true;     /* below half an ulp */
        } else if (drop == 64) {
            kept = 0; rem = sig; half = 1ull << 63;
        } else {
            kept = sig >> drop;
            rem = sig & ((1ull << drop) - 1);
            half = 1ull << (drop - 1);
        }
        bool inexact = rem || rem_sticky;
        bool up;
        switch (mode) {
        case 0: up = rem > half || (rem == half && (rem_sticky || (kept & 1))); break;
        case 1: up = false; break;
        case 2: up = inexact && !sign; break;
        default: up = inexact && sign; break;
        }
        kept += up;

        int q;                                      /* the value is kept * 2^q */
        if (tiny) {
            q = emin - (p - 1);
        } else {
            q = e - (p - 1);
            if (kept >> p) {                        /* the rounding carried */
                kept >>= 1;
                q++;
                e++;
            }
            if (e > emax) {
                if (pass == 0 && (cpu->fpscr & FPSCR_OE)) {
                    e = e_in - bias_adjust;         /* the exponent-adjusted result */
                    st->exc |= FPSCR_OX;
                    continue;
                }
                st->exc |= FPSCR_OX | FPSCR_XX;
                st->inexact = true;
                bool to_inf = mode == 0 || (mode == 2 && !sign) || (mode == 3 && sign);
                st->up = to_inf;
                if (to_inf)
                    return (sign ? DSIGN : 0) | DEXP;
                /* the largest finite number */
                return exact_double(sign, (1ull << p) - 1, emax - (p - 1));
            }
        }
        if (inexact) {
            st->exc |= FPSCR_XX;
            if (tiny)
                st->exc |= FPSCR_UX;
        }
        st->inexact = inexact;
        st->up = up;
        return exact_double(sign, kept, q);
    }
    return 0;   /* not reached */
}

static uint64_t round128(struct ppc_cpu *cpu, struct fpst *st, bool sign, int e, u128 sig, bool single)
{
    return round_pack(cpu, st, sign, e, (uint64_t)(sig >> 64), (uint64_t)sig != 0, single);
}

/* ---- NaNs and invalid operations ---- */

static uint64_t quiet(uint64_t d) { return d | DQUIET; }

/* The NaN result of an operation with NaN operands: the first of a, b, c
 * (as the instruction names them) that is a NaN, made quiet. */
static uint64_t nan_result(struct fpst *st, int n, const uint64_t *ops)
{
    for (int k = 0; k < n; k++)
        if (is_snan(ops[k]))
            st->exc |= FPSCR_VXSNAN;
    for (int k = 0; k < n; k++)
        if (is_nan(ops[k]))
            return quiet(ops[k]);
    return DEFAULT_NAN;
}

static bool any_nan(int n, const uint64_t *ops)
{
    for (int k = 0; k < n; k++)
        if (is_nan(ops[k]))
            return true;
    return false;
}

static uint64_t invalid(struct fpst *st, uint32_t why)
{
    st->exc |= why;
    return DEFAULT_NAN;
}

/* ---- arithmetic ---- */

/* sa * 2^(ea - 127) + sb * 2^(eb - 127), both normalized (bit 127), exactly enough to round */
static uint64_t add128(struct ppc_cpu *cpu, struct fpst *st, bool asign, int ea, u128 sa, bool bsign, int eb,
                       u128 sb, bool single)
{
    if (eb > ea || (eb == ea && sb > sa)) {
        bool ts = asign; asign = bsign; bsign = ts;
        int te = ea; ea = eb; eb = te;
        u128 tv = sa; sa = sb; sb = tv;
    }
    /* make room for a carry and guard bits; jam what is shifted out */
    sa = sa >> 2 | ((sa & 3) != 0);
    sb = sb >> 2 | ((sb & 3) != 0);
    int d = ea - eb;
    if (d >= 127)
        sb = sb != 0;
    else if (d > 0)
        sb = sb >> d | ((sb & (((u128)1 << d) - 1)) != 0);
    u128 s;
    if (asign == bsign)
        s = sa + sb;
    else {
        s = sa - sb;
        if (!s)
            return rounding(cpu) == 3 ? DSIGN : 0;      /* x - x */
    }
    /* normalize to bit 127; the value was s * 2^(ea - 125) */
    int n = clz64((uint64_t)(s >> 64));
    if (n == 64)
        n += clz64((uint64_t)s);
    s <<= n;
    return round128(cpu, st, asign, ea + 2 - n, s, single);
}

static uint64_t fp_addsub(struct ppc_cpu *cpu, struct fpst *st, uint64_t a, uint64_t b, bool sub, bool single)
{
    uint64_t ops[2] = { a, b };
    if (any_nan(2, ops))
        return nan_result(st, 2, ops);
    if (sub)
        b ^= DSIGN;
    if (is_inf(a) || is_inf(b)) {
        if (is_inf(a) && is_inf(b) && (a ^ b) & DSIGN)
            return invalid(st, FPSCR_VXISI);
        return is_inf(a) ? a : b;
    }
    if (is_zero(a) && is_zero(b)) {
        if ((a ^ b) & DSIGN)
            return rounding(cpu) == 3 ? DSIGN : 0;
        return a;
    }
    if (is_zero(a) || is_zero(b)) {
        uint64_t v = is_zero(a) ? b : a;
        int e;
        uint64_t s = unpack(v, &e);
        return round_pack(cpu, st, v >> 63, e, s, false, single);
    }
    int ea, eb;
    uint64_t sa = unpack(a, &ea), sb = unpack(b, &eb);
    return add128(cpu, st, a >> 63, ea, (u128)sa << 64, b >> 63, eb, (u128)sb << 64, single);
}

/* a * c, exactly: sig * 2^(e - 127), normalized */
static u128 mul_exact(uint64_t a, uint64_t c, int *e)
{
    int ea, ec;
    uint64_t sa = unpack(a, &ea), sc = unpack(c, &ec);
    u128 p = (u128)sa * sc;
    if (p >> 127) {
        *e = ea + ec + 1;
        return p;
    }
    *e = ea + ec;
    return p << 1;
}

static uint64_t fp_mul(struct ppc_cpu *cpu, struct fpst *st, uint64_t a, uint64_t c, bool single)
{
    uint64_t ops[2] = { a, c };
    if (any_nan(2, ops))
        return nan_result(st, 2, ops);
    bool sign = (a ^ c) >> 63;
    if (is_inf(a) || is_inf(c)) {
        if (is_zero(a) || is_zero(c))
            return invalid(st, FPSCR_VXIMZ);
        return (sign ? DSIGN : 0) | DEXP;
    }
    if (is_zero(a) || is_zero(c))
        return sign ? DSIGN : 0;
    int e;
    u128 p = mul_exact(a, c, &e);
    return round128(cpu, st, sign, e, p, single);
}

static uint64_t fp_div(struct ppc_cpu *cpu, struct fpst *st, uint64_t a, uint64_t b, bool single)
{
    uint64_t ops[2] = { a, b };
    if (any_nan(2, ops))
        return nan_result(st, 2, ops);
    bool sign = (a ^ b) >> 63;
    uint64_t s = sign ? DSIGN : 0;
    if (is_inf(a))
        return is_inf(b) ? invalid(st, FPSCR_VXIDI) : s | DEXP;
    if (is_inf(b))
        return s;
    if (is_zero(b)) {
        if (is_zero(a))
            return invalid(st, FPSCR_VXZDZ);
        st->exc |= FPSCR_ZX;
        return s | DEXP;
    }
    if (is_zero(a))
        return s;
    int ea, eb;
    uint64_t sa = unpack(a, &ea) >> 11, sb = unpack(b, &eb) >> 11;     /* 53-bit integers */
    int e = ea - eb;
    if (sa < sb) {
        sa <<= 1;
        e--;
    }
    uint64_t q = 0, rem = sa;
    for (int k = 0; k < 64; k++) {
        q <<= 1;
        if (rem >= sb) {
            rem -= sb;
            q |= 1;
        }
        rem <<= 1;
    }
    return round_pack(cpu, st, sign, e, q, rem != 0, single);
}

/* a * c + b, rounded once; negate the product for the msub forms */
static uint64_t fp_fma(struct ppc_cpu *cpu, struct fpst *st, uint64_t a, uint64_t c, uint64_t b, bool sub,
                       bool single)
{
    uint64_t ops[3] = { a, b, c };
    if (any_nan(3, ops)) {
        if ((is_inf(a) && is_zero(c)) || (is_zero(a) && is_inf(c)))
            st->exc |= FPSCR_VXIMZ;
        return nan_result(st, 3, ops);
    }
    if (sub)
        b ^= DSIGN;
    bool psign = (a ^ c) >> 63;
    if (is_inf(a) || is_inf(c)) {
        if (is_zero(a) || is_zero(c))
            return invalid(st, FPSCR_VXIMZ);
        if (is_inf(b) && (b >> 63) != psign)
            return invalid(st, FPSCR_VXISI);
        return (psign ? DSIGN : 0) | DEXP;
    }
    if (is_inf(b))
        return b;
    if (is_zero(a) || is_zero(c)) {
        if (is_zero(b)) {
            if ((b >> 63) != psign)
                return rounding(cpu) == 3 ? DSIGN : 0;
            return b;
        }
        int e;
        uint64_t s = unpack(b, &e);
        return round_pack(cpu, st, b >> 63, e, s, false, single);
    }
    int ep;
    u128 p = mul_exact(a, c, &ep);
    if (is_zero(b))
        return round128(cpu, st, psign, ep, p, single);
    int eb;
    uint64_t sb = unpack(b, &eb);
    return add128(cpu, st, psign, ep, p, b >> 63, eb, (u128)sb << 64, single);
}

static uint64_t fp_sqrt(struct ppc_cpu *cpu, struct fpst *st, uint64_t b)
{
    if (is_nan(b))
        return nan_result(st, 1, &b);
    if (is_zero(b))
        return b;
    if (b >> 63)
        return invalid(st, FPSCR_VXSQRT);
    if (is_inf(b))
        return b;
    int e;
    uint64_t s = unpack(b, &e);
    /* b = s * 2^(e - 63) = N * 2^E with N = s << 64 or s << 63 and E even */
    int E = e - 127;
    u128 n = (u128)s << 64;
    if (E & 1) {
        n = (u128)s << 63;
        E++;
    }
    u128 res = 0, bit = (u128)1 << 126;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else
            res >>= 1;
        bit >>= 2;
    }
    /* sqrt(b) = res * 2^(E/2), res < 2^64 with bit 63 set */
    return round_pack(cpu, st, false, E / 2 + 63, (uint64_t)res, n != 0, false);
}

/* double to single precision, as frsp does */
static uint64_t fp_round_single(struct ppc_cpu *cpu, struct fpst *st, uint64_t b)
{
    if (is_nan(b)) {
        if (is_snan(b))
            st->exc |= FPSCR_VXSNAN;
        return quiet(b) & ~0x1FFFFFFFull;
    }
    if (is_inf(b) || is_zero(b))
        return b;
    int e;
    uint64_t s = unpack(b, &e);
    return round_pack(cpu, st, b >> 63, e, s, false, true);
}

/* fctiw, fctiwz: to a 32-bit integer, in the low word */
static uint64_t fp_to_int(struct ppc_cpu *cpu, struct fpst *st, uint64_t b, bool toward_zero)
{
    if (is_nan(b)) {
        if (is_snan(b))
            st->exc |= FPSCR_VXSNAN;
        st->exc |= FPSCR_VXCVI;
        return 0x80000000u;
    }
    bool sign = b >> 63;
    if (is_inf(b)) {
        st->exc |= FPSCR_VXCVI;
        return sign ? 0x80000000u : 0x7FFFFFFFu;
    }
    if (is_zero(b))
        return 0;
    int e;
    uint64_t s = unpack(b, &e);
    if (e >= 32) {
        st->exc |= FPSCR_VXCVI;
        return sign ? 0x80000000u : 0x7FFFFFFFu;
    }
    uint64_t k, rem, half = 1ull << 63;
    bool sticky = false;
    if (e >= 0) {
        k = s >> (63 - e);
        rem = e == 63 ? 0 : s << (e + 1);
    } else if (e == -1) {
        k = 0; rem = s;
    } else {
        k = 0;
        int sh = -1 - e;
        rem = sh >= 64 ? 0 : s >> sh;
        sticky = sh >= 64 || (s & ((1ull << sh) - 1));
    }
    bool inexact = rem || sticky, up;
    switch (toward_zero ? 1 : rounding(cpu)) {
    case 0: up = rem > half || (rem == half && (sticky || (k & 1))); break;
    case 1: up = false; break;
    case 2: up = inexact && !sign; break;
    default: up = inexact && sign; break;
    }
    k += up;
    if (k > (sign ? 0x80000000ull : 0x7FFFFFFFull)) {
        st->exc |= FPSCR_VXCVI;
        return sign ? 0x80000000u : 0x7FFFFFFFu;
    }
    if (inexact)
        st->exc |= FPSCR_XX;
    st->inexact = inexact;
    st->up = up;
    /* the high word is undefined; this gives the sign-extended value */
    return sign ? (uint64_t)-(int64_t)k : k;
}

/* ---- single-precision values in memory ---- */

static uint64_t single_to_double(uint32_t f)
{
    uint64_t s = (uint64_t)(f >> 31) << 63;
    uint32_t ex = f >> 23 & 0xFF, fr = f & 0x7FFFFF;
    if (ex == 0xFF)
        return s | DEXP | (uint64_t)fr << 29;
    if (ex == 0) {
        if (!fr)
            return s;
        return exact_double(f >> 31, fr, -149);
    }
    return s | (uint64_t)(ex - 127 + 1023) << 52 | (uint64_t)fr << 29;
}

/* stfs: the architecture's bit mapping, with denormalization; no rounding */
static uint32_t double_to_single(uint64_t d)
{
    uint32_t ex = d >> 52 & 0x7FF;
    if (ex > 896 || !(d & ~DSIGN))
        return (uint32_t)(d >> 32 & 0xC0000000u) | (uint32_t)(d >> 29 & 0x3FFFFFFFu);
    uint32_t sign = (uint32_t)(d >> 32) & 0x80000000u;
    int e = (int)ex - 1023;
    uint64_t frac = (d & DFRAC) | (ex ? 1ull << 52 : 0);
    while (e < -126 && frac) {
        frac >>= 1;
        e++;
    }
    return sign | (uint32_t)(frac >> 29 & 0x7FFFFF);
}

/* ---- the FPSCR ---- */

static uint32_t fprf_of(uint64_t d, bool single)
{
    bool neg = d >> 63;
    if (is_nan(d)) return FPRF_QNAN;
    if (is_inf(d)) return neg ? FPRF_NINF : FPRF_PINF;
    if (is_zero(d)) return neg ? FPRF_NZERO : FPRF_PZERO;
    int ex = (int)(d >> 52 & 0x7FF);
    bool denorm = ex == 0 || (single && ex - 1023 < -126);
    return neg ? (denorm ? FPRF_NDENORM : FPRF_NNORM) : (denorm ? FPRF_PDENORM : FPRF_PNORM);
}

/* FEX and VX from the other bits */
static uint32_t fpscr_summary(uint32_t f)
{
    f &= ~(FPSCR_FEX | FPSCR_VX);
    if (f & FPSCR_ALL_VX)
        f |= FPSCR_VX;
    if (((f & FPSCR_VX) && (f & FPSCR_VE)) || ((f & FPSCR_OX) && (f & FPSCR_OE)) ||
        ((f & FPSCR_UX) && (f & FPSCR_UE)) || ((f & FPSCR_ZX) && (f & FPSCR_ZE)) ||
        ((f & FPSCR_XX) && (f & FPSCR_XE)))
        f |= FPSCR_FEX;
    return f;
}

/* set exception bits: FX for each that goes from 0 to 1 */
static void fpscr_raise(struct ppc_cpu *cpu, uint32_t exc)
{
    exc &= FPSCR_EXCEPTIONS;
    if (exc & ~cpu->fpscr)
        cpu->fpscr |= FPSCR_FX;
    cpu->fpscr = fpscr_summary(cpu->fpscr | exc);
}

static void fp_record(struct ppc_cpu *cpu, uint32_t i)
{
    if (RC(i))
        set_crf(cpu, 1, cpu->fpscr >> 28);
}

/* An arithmetic result: the exception bits, then FR, FI and FPRF, unless an
 * enabled invalid operation or zero divide holds the target back. */
static void fp_result(struct ppc_cpu *cpu, uint32_t i, struct fpst *st, uint64_t r, bool single, bool set_class)
{
    bool held = ((st->exc & FPSCR_ALL_VX) && (cpu->fpscr & FPSCR_VE)) ||
                ((st->exc & FPSCR_ZX) && (cpu->fpscr & FPSCR_ZE));
    fpscr_raise(cpu, st->exc);
    cpu->fpscr &= ~(FPSCR_FR | FPSCR_FI);
    if (!held) {
        if (st->inexact) cpu->fpscr |= FPSCR_FI;
        if (st->up) cpu->fpscr |= FPSCR_FR;
        cpu->fpr[RD(i)] = r;
        if (set_class)
            cpu->fpscr = (cpu->fpscr & ~FPSCR_FPRF) | fprf_of(r, single) << 12;
    }
    fp_record(cpu, i);
}

/* ---- the instructions ---- */

/* opcode 59 (single) and the A-form part of 63 */
static bool fp_arith(struct ppc_cpu *cpu, uint32_t i, bool single)
{
    uint64_t a = cpu->fpr[RA(i)], b = cpu->fpr[RB(i)], c = cpu->fpr[MB(i)], r;
    struct fpst st = { 0 };
    switch ((i >> 1) & 31) {
    case 18: r = fp_div(cpu, &st, a, b, single); break;                 /* fdiv */
    case 20: r = fp_addsub(cpu, &st, a, b, true, single); break;        /* fsub */
    case 21: r = fp_addsub(cpu, &st, a, b, false, single); break;       /* fadd */
    case 25: r = fp_mul(cpu, &st, a, c, single); break;                 /* fmul */
    case 28: r = fp_fma(cpu, &st, a, c, b, true, single); break;        /* fmsub */
    case 29: r = fp_fma(cpu, &st, a, c, b, false, single); break;       /* fmadd */
    case 30:                                                            /* fnmsub */
    case 31:                                                            /* fnmadd */
        r = fp_fma(cpu, &st, a, c, b, ((i >> 1) & 31) == 30, single);
        if (!is_nan(r))
            r ^= DSIGN;
        break;
    case 24:                                                            /* fres */
        if (!single)
            return false;
        /* an estimate; this one is 1/b to double, then to single */
        r = fp_div(cpu, &st, 0x3FF0000000000000ull, b, false);
        r = fp_round_single(cpu, &st, r);
        break;
    case 26: {                                                          /* frsqrte */
        if (single)
            return false;
        /* an estimate; this one is 1/sqrt(b), each step rounded */
        if (is_zero(b)) {
            st.exc |= FPSCR_ZX;
            r = (b & DSIGN) | DEXP;
        } else {
            r = fp_sqrt(cpu, &st, b);
            if (!is_nan(r) && !is_inf(r))
                r = fp_div(cpu, &st, 0x3FF0000000000000ull, r, false);
            else if (is_inf(r))
                r = 0;
        }
        break;
    }
    case 23:                                                            /* fsel */
        if (single)
            return false;
        cpu->fpr[RD(i)] = !is_nan(a) && (is_zero(a) || !(a >> 63)) ? c : b;
        fp_record(cpu, i);
        return true;
    default:
        return false;
    }
    if (single && is_nan(r))
        r &= ~0x1FFFFFFFull;
    fp_result(cpu, i, &st, r, single, true);
    return true;
}

static void fp_compare(struct ppc_cpu *cpu, uint32_t i, bool ordered)
{
    uint64_t a = cpu->fpr[RA(i)], b = cpu->fpr[RB(i)];
    uint32_t c;
    if (is_nan(a) || is_nan(b)) {
        c = 1;
        uint32_t exc = 0;
        if (is_snan(a) || is_snan(b)) {
            exc |= FPSCR_VXSNAN;
            if (ordered && !(cpu->fpscr & FPSCR_VE))
                exc |= FPSCR_VXVC;
        } else if (ordered)
            exc |= FPSCR_VXVC;
        fpscr_raise(cpu, exc);
    } else {
        bool az = is_zero(a), bz = is_zero(b);
        bool an = a >> 63, bn = b >> 63;
        int cmp;
        if (az && bz)
            cmp = 0;
        else if (an != bn)
            cmp = an ? -1 : 1;
        else {
            uint64_t ma = a & ~DSIGN, mb = b & ~DSIGN;
            cmp = ma == mb ? 0 : (ma < mb) != an ? -1 : 1;
        }
        c = cmp < 0 ? 8 : cmp > 0 ? 4 : 2;
    }
    cpu->fpscr = (cpu->fpscr & ~FPSCR_FPCC) | c << 12;
    set_crf(cpu, CRFD(i), c);
}

static void fp_op63(struct ppc_cpu *cpu, uint32_t i)
{
    if (i & 0x20) {                                 /* A-form: the extended opcode is 5 bits */
        if (!fp_arith(cpu, i, false))
            illegal(cpu);
        return;
    }
    uint64_t b = cpu->fpr[RB(i)];
    struct fpst st = { 0 };
    switch (XO(i)) {
    case 0: fp_compare(cpu, i, false); return;                          /* fcmpu */
    case 32: fp_compare(cpu, i, true); return;                          /* fcmpo */
    case 12:                                                            /* frsp */
        fp_result(cpu, i, &st, fp_round_single(cpu, &st, b), true, true);
        return;
    case 14:                                                            /* fctiw */
    case 15:                                                            /* fctiwz */
        fp_result(cpu, i, &st, fp_to_int(cpu, &st, b, XO(i) == 15), false, false);
        return;
    case 72: cpu->fpr[RD(i)] = b; break;                                /* fmr */
    case 40: cpu->fpr[RD(i)] = b ^ DSIGN; break;                        /* fneg */
    case 264: cpu->fpr[RD(i)] = b & ~DSIGN; break;                      /* fabs */
    case 136: cpu->fpr[RD(i)] = b | DSIGN; break;                       /* fnabs */
    case 583: cpu->fpr[RD(i)] = cpu->fpscr; break;                      /* mffs */
    case 64: {                                                          /* mcrfs */
        int sh = 28 - 4 * CRFS(i);
        set_crf(cpu, CRFD(i), cpu->fpscr >> sh);
        uint32_t clear = (0xFu << sh) & (FPSCR_FX | FPSCR_EXCEPTIONS);
        cpu->fpscr = fpscr_summary(cpu->fpscr & ~clear);
        return;
    }
    case 38:                                                            /* mtfsb1 */
    case 70: {                                                          /* mtfsb0 */
        int bit = RD(i);
        uint32_t m = 0x80000000u >> bit;
        if (bit != 1 && bit != 2) {
            if (XO(i) == 38) {
                if ((m & FPSCR_EXCEPTIONS) && !(cpu->fpscr & m))
                    cpu->fpscr |= FPSCR_FX;
                cpu->fpscr |= m;
            } else
                cpu->fpscr &= ~m;
        }
        cpu->fpscr = fpscr_summary(cpu->fpscr);
        break;
    }
    case 134: {                                                         /* mtfsfi */
        int sh = 28 - 4 * CRFD(i);
        uint32_t m = 0xFu << sh;
        cpu->fpscr = fpscr_summary((cpu->fpscr & ~m) | (((i >> 12) & 0xF) << sh & m));
        break;
    }
    case 711: {                                                         /* mtfsf */
        uint32_t fm = (i >> 17) & 0xFF, m = 0;
        for (int f = 0; f < 8; f++)
            if (fm & (0x80 >> f))
                m |= 0xF0000000u >> (4 * f);
        cpu->fpscr = fpscr_summary((cpu->fpscr & ~m) | ((uint32_t)b & m));
        break;
    }
    default:
        illegal(cpu);
    }
    fp_record(cpu, i);
}

/* loads and stores: ea is computed by the caller */
static void fp_load_single(struct ppc_cpu *cpu, int frd, uint32_t ea)
{
    cpu->fpr[frd] = single_to_double(rd32(cpu, ea));
}

static void fp_load_double(struct ppc_cpu *cpu, int frd, uint32_t ea)
{
    uint64_t hi = rd32(cpu, ea);
    cpu->fpr[frd] = hi << 32 | rd32(cpu, ea + 4);
}

static void fp_store_single(struct ppc_cpu *cpu, int frs, uint32_t ea)
{
    wr32(cpu, ea, double_to_single(cpu->fpr[frs]));
}

static void fp_store_double(struct ppc_cpu *cpu, int frs, uint32_t ea)
{
    uint64_t v = cpu->fpr[frs];
    wr32(cpu, ea, (uint32_t)(v >> 32));
    wr32(cpu, ea + 4, (uint32_t)v);
}
