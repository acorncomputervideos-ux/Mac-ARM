/*
 * The 68881/68882 floating-point coprocessor - original code, included by
 * m68k.c (it uses the interpreter's effective-address machinery).
 *
 * Written from Motorola's published documentation of the coprocessor's
 * programming model and instruction set (the MC68881/MC68882 User's
 * Manual and the M68000 Family Programmer's Reference Manual): eight
 * 80-bit registers, FPCR, FPSR and FPIAR, the general instructions in
 * every operand format (long, single, extended, packed decimal, word,
 * double, byte), FMOVECR, FMOVEM, the conditional instructions and
 * FSAVE/FRESTORE. The arithmetic is Ninefold's SANE core (src/sane), so
 * the results are IEEE results; see docs/M68K.md for what differs from
 * the chips (no exception traps, no microcode-exact transcendental
 * results).
 */
#include "sane/sane.h"

enum { FMT_L, FMT_S, FMT_X, FMT_P, FMT_W, FMT_D, FMT_B, FMT_PDYN };
static const int fmt_bytes[8] = { 4, 4, 12, 12, 2, 8, 1, 12 };

/* FPSR: condition codes, quotient, exception status, accrued exceptions */
enum {
    FPCC_N = 0x08000000, FPCC_Z = 0x04000000, FPCC_I = 0x02000000, FPCC_NAN = 0x01000000,
    FX_BSUN = 0x8000, FX_SNAN = 0x4000, FX_OPERR = 0x2000, FX_OVFL = 0x1000,
    FX_UNFL = 0x0800, FX_DZ = 0x0400, FX_INEX2 = 0x0200, FX_INEX1 = 0x0100,
    FA_IOP = 0x80, FA_OVFL = 0x40, FA_UNFL = 0x20, FA_DZ = 0x10, FA_INEX = 0x08,
};

static xf fp_default_nan(void)
{
    return (xf){ XF_NAN, 0, 0, { 0x7fffffffffffffffull, 0 } };
}

static void fpu_reset_state(struct m68k_cpu *c)
{
    for (int i = 0; i < 8; i++)
        c->fp[i] = fp_default_nan();
    c->fpcr = c->fpsr = c->fpiar = 0;
}

/* ---- the environment ---- */
static xfctx fp_ctx(const struct m68k_cpu *c)
{
    static const uint8_t mode[4] = { XF_NEAREST, XF_TOWARDZERO, XF_DOWNWARD, XF_UPWARD };
    return (xfctx){ mode[(c->fpcr >> 4) & 3], 0 };
}

static const struct xfrange *fp_prec(const struct m68k_cpu *c)
{
    switch ((c->fpcr >> 6) & 3) {
    case 1: return &XF_EXT_AS_SGL;
    case 2: return &XF_EXT_AS_DBL;
    default: return &XF_EXT;
    }
}

/* Exceptions an operation raised (SANE's flags) into the status byte. */
static void fp_raise(struct m68k_cpu *c, unsigned f, bool input_conversion)
{
    uint32_t e = 0;
    if (f & XF_INVALID) e |= FX_OPERR;
    if (f & XF_OVERFLOW) e |= FX_OVFL;
    if (f & XF_UNDERFLOW) e |= FX_UNFL;
    if (f & XF_DIVBYZERO) e |= FX_DZ;
    if (f & XF_INEXACT) e |= input_conversion ? FX_INEX1 : FX_INEX2;
    c->fpsr |= e;
}

/* The accrued byte from the status byte, at the end of an instruction. */
static void fp_accrue(struct m68k_cpu *c)
{
    uint32_t e = c->fpsr, a = 0;
    if (e & (FX_BSUN | FX_SNAN | FX_OPERR)) a |= FA_IOP;
    if (e & FX_OVFL) a |= FA_OVFL;
    if ((e & FX_UNFL) && (e & FX_INEX2)) a |= FA_UNFL;
    if (e & FX_DZ) a |= FA_DZ;
    if (e & (FX_INEX1 | FX_INEX2 | FX_OVFL)) a |= FA_INEX;
    c->fpsr |= a;
}

static void fp_set_cc(struct m68k_cpu *c, xf r)
{
    uint32_t cc = 0;
    if (r.sign) cc |= FPCC_N;
    if (r.cls == XF_ZERO) cc |= FPCC_Z;
    if (r.cls == XF_INF) cc |= FPCC_I;
    if (r.cls == XF_NAN) cc |= FPCC_NAN;
    c->fpsr = (c->fpsr & 0x00ffffff) | cc;
}

static xf fp_quiet(xf a)
{
    a.sig.hi |= 1ull << 62;
    return a;
}

/* ---- operands ---- */
static int fp_strlen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

static uint32_t be32(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
static void put_be32(uint8_t *b, uint32_t v) { b[0] = (uint8_t)(v >> 24); b[1] = (uint8_t)(v >> 16); b[2] = (uint8_t)(v >> 8); b[3] = (uint8_t)v; }

static void fp_read(struct m68k_cpu *c, uint32_t a, uint8_t *b, int n)
{
    int i = 0;
    for (; n - i >= 4; i += 4)
        put_be32(b + i, rl(c, a + (uint32_t)i));
    if (n - i >= 2) {
        uint16_t v = rw(c, a + (uint32_t)i);
        b[i] = (uint8_t)(v >> 8), b[i + 1] = (uint8_t)v;
        i += 2;
    }
    if (n - i)
        b[i] = rb(c, a + (uint32_t)i);
}

static void fp_write(struct m68k_cpu *c, uint32_t a, const uint8_t *b, int n)
{
    int i = 0;
    for (; n - i >= 4; i += 4)
        wl(c, a + (uint32_t)i, be32(b + i));
    if (n - i >= 2) {
        ww(c, a + (uint32_t)i, (uint32_t)b[i] << 8 | b[i + 1]);
        i += 2;
    }
    if (n - i)
        wb(c, a + (uint32_t)i, b[i]);
}

/* The address of a memory operand of n bytes (modes 2-7, not immediate). */
static uint32_t fp_addr(struct m68k_cpu *c, int mode, int reg, int n)
{
    uint32_t step = reg == 7 && n == 1 ? 2u : (uint32_t)n;
    switch (mode) {
    case 2: return c->a[reg];
    case 3: {
        uint32_t a = c->a[reg];
        c->a[reg] += step;
        return a;
    }
    case 4:
        c->a[reg] -= step;
        return c->a[reg];
    default: {
        struct ea e;
        ea_decode(c, mode, reg, L, &e);
        if (e.kind != K_MEM)
            illegal(c);
        return e.addr;
    }
    }
}

/* The bytes of a source operand: a data register, immediate data or memory. */
static void fp_fetch(struct m68k_cpu *c, int mode, int reg, int fmt, uint8_t b[12])
{
    int n = fmt_bytes[fmt];
    if (mode == 0) {
        if (n > 4)
            illegal(c);
        uint32_t v = c->d[reg];
        if (n == 4) put_be32(b, v);
        else if (n == 2) b[0] = (uint8_t)(v >> 8), b[1] = (uint8_t)v;
        else b[0] = (uint8_t)v;
        return;
    }
    if (mode == 1)
        illegal(c);
    if (mode == 7 && reg == 4) {                    /* immediate */
        if (n == 1) {
            b[0] = (uint8_t)fw(c);
        } else if (n == 2) {
            uint16_t v = fw(c);
            b[0] = (uint8_t)(v >> 8), b[1] = (uint8_t)v;
        } else {
            for (int i = 0; i < n; i += 4)
                put_be32(b + i, fl(c));
        }
        return;
    }
    fp_read(c, fp_addr(c, mode, reg, n), b, n);
}

/* Store n bytes to a data alterable destination. */
static void fp_store(struct m68k_cpu *c, int mode, int reg, int fmt, const uint8_t *b)
{
    int n = fmt_bytes[fmt];
    if (mode == 0) {
        if (n > 4)
            illegal(c);
        uint32_t m = n == 4 ? 0xffffffffu : n == 2 ? 0xffffu : 0xffu;
        uint32_t v = n == 4 ? be32(b) : n == 2 ? (uint32_t)b[0] << 8 | b[1] : b[0];
        c->d[reg] = (c->d[reg] & ~m) | v;
        return;
    }
    if (mode == 1 || (mode == 7 && reg >= 2))
        illegal(c);
    fp_write(c, fp_addr(c, mode, reg, n), b, n);
}

static void ext12_to10(const uint8_t b[12], uint8_t e[10])
{
    e[0] = b[0], e[1] = b[1];
    for (int i = 0; i < 8; i++)
        e[2 + i] = b[4 + i];
}

static xf fp_unpack_x(const uint8_t b[12])
{
    uint8_t e[10];
    ext12_to10(b, e);
    return xf_unpack_ext(e);
}

static void fp_pack_x(xf v, uint8_t b[12])
{
    uint8_t e[10];
    xf_pack_ext(v, e);
    if (v.cls == XF_NAN)
        e[2] |= 0x80;                               /* NaNs carry the integer bit, as the chips write them */
    b[0] = e[0], b[1] = e[1], b[2] = b[3] = 0;
    for (int i = 0; i < 8; i++)
        b[4 + i] = e[2 + i];
}

/* ---- packed decimal: SM SE YY EXP2..0 | EXP3 | 0 | INT, then 16 BCD digits ---- */
static xf fp_unpack_p(xfctx *x, const uint8_t b[12], const struct xfrange *r)
{
    uint32_t w0 = be32(b);
    int sign = (int)(w0 >> 31);
    if ((w0 & 0x7fff0000) == 0x7fff0000) {
        uint8_t m[8];
        bool any = false;
        for (int i = 0; i < 8; i++) {
            m[i] = b[4 + i];
            any |= m[i] != 0;
        }
        if (!any)
            return xf_inf(sign);
        uint8_t e[10] = { (uint8_t)(sign << 7 | 0x7f), 0xff };
        for (int i = 0; i < 8; i++)
            e[2 + i] = m[i];
        return xf_unpack_ext(e);
    }
    sane_decimal d;
    d.sgn = sign;
    int e = (int)((w0 >> 24 & 15) % 10 * 100 + (w0 >> 20 & 15) % 10 * 10 + (w0 >> 16 & 15) % 10);
    if (w0 & 0x40000000)
        e = -e;
    char dig[17];
    dig[0] = (char)('0' + (w0 & 15) % 10);
    for (int i = 0; i < 16; i++) {
        int v = b[4 + i / 2] >> (i & 1 ? 0 : 4) & 15;
        dig[1 + i] = (char)('0' + v % 10);
    }
    int s = 0;
    while (s < 16 && dig[s] == '0')
        s++;
    int n = 0;
    for (int i = s; i < 17; i++)
        d.sig[n++] = dig[i];
    d.sig[n] = 0;
    d.exp = e - 16;
    if (n == 1 && d.sig[0] == '0')
        return xf_zero(sign);
    return sane_dec2x(x, &d, r);
}

static void fp_pack_p(struct m68k_cpu *c, xfctx *x, xf v, int k, uint8_t b[12])
{
    for (int i = 0; i < 12; i++)
        b[i] = 0;
    uint32_t w0 = (uint32_t)v.sign << 31;
    if (v.cls == XF_INF || v.cls == XF_NAN) {
        w0 |= 0x7fff0000;
        put_be32(b, w0);
        if (v.cls == XF_NAN) {
            uint8_t e[10];
            xf_pack_ext(v, e);
            for (int i = 0; i < 8; i++)
                b[4 + i] = e[2 + i];
        }
        return;
    }
    if (v.cls == XF_ZERO) {
        put_be32(b, w0);
        return;
    }
    if (k > 17) {
        c->fpsr |= FX_OPERR;
        k = 17;
    }
    sane_decimal d;
    sane_decform f = { k > 0 ? 0 : 1, k > 0 ? k : -k };
    xfctx t = *x;
    sane_x2dec(&t, v, &f, &d);
    if (f.style == 1 && (d.sig[0] == '?' || d.sig[0] == '0' || fp_strlen(d.sig) > 17)) {
        f = (sane_decform){ 0, d.sig[0] == '0' ? 1 : 17 };
        t = *x;
        sane_x2dec(&t, v, &f, &d);
    }
    x->flags |= t.flags;
    int n = fp_strlen(d.sig);
    int E = d.exp + n - 1;
    uint32_t ae = (uint32_t)(E < 0 ? -E : E);
    w0 |= (E < 0 ? 0x40000000u : 0) | (ae / 100 % 10) << 24 | (ae / 10 % 10) << 20 | (ae % 10) << 16 |
          (ae / 1000 % 10) << 12 | (uint32_t)(d.sig[0] - '0');
    put_be32(b, w0);
    for (int i = 1; i < n && i <= 16; i++)
        b[4 + (i - 1) / 2] |= (uint8_t)((d.sig[i] - '0') << ((i - 1) & 1 ? 0 : 4));
}

/* A source operand in a format, as a value; conversions of packed
 * decimal round in the current mode and report INEX1. */
static xf fp_value(struct m68k_cpu *c, int fmt, const uint8_t *b)
{
    switch (fmt) {
    case FMT_L: return xf_from_int((int32_t)be32(b));
    case FMT_W: return xf_from_int((int16_t)((uint16_t)b[0] << 8 | b[1]));
    case FMT_B: return xf_from_int((int8_t)b[0]);
    case FMT_S: return xf_unpack_sgl(b);
    case FMT_D: return xf_unpack_dbl(b);
    case FMT_X: return fp_unpack_x(b);
    default: {
        xfctx x = fp_ctx(c);
        xf v = fp_unpack_p(&x, b, &XF_EXT);
        fp_raise(c, x.flags, true);
        return v;
    }
    }
}

/* A value to the bytes of a destination format, rounded in the current mode. */
static void fp_format(struct m68k_cpu *c, int fmt, xf v, int k, uint8_t b[12])
{
    xfctx x = fp_ctx(c);
    if (v.cls == XF_NAN && xf_is_snan(v)) {
        c->fpsr |= FX_SNAN;
        v = fp_quiet(v);
    }
    switch (fmt) {
    case FMT_L: case FMT_W: case FMT_B: {
        int bits = fmt == FMT_L ? 32 : fmt == FMT_W ? 16 : 8;
        int64_t lo = -((int64_t)1 << (bits - 1)), hi = ((int64_t)1 << (bits - 1)) - 1, r;
        if (v.cls == XF_NAN || v.cls == XF_INF) {
            x.flags |= XF_INVALID;
            r = v.sign ? lo : hi;
        } else {
            xf t = xf_rint(&x, v, x.round);
            xfctx y = { XF_TOWARDZERO, 0 };
            int64_t w = t.cls == XF_ZERO ? 0 : t.exp > 62 ? (t.sign ? INT64_MIN : INT64_MAX) : xf_to_int(&y, t, 64);
            if (w < lo || w > hi) {
                x.flags = (x.flags & ~XF_INEXACT) | XF_INVALID;
                r = w < lo ? lo : hi;
            } else {
                r = w;
            }
        }
        if (bits == 32) put_be32(b, (uint32_t)r);
        else if (bits == 16) b[0] = (uint8_t)((uint64_t)r >> 8), b[1] = (uint8_t)r;
        else b[0] = (uint8_t)r;
        break;
    }
    case FMT_S: xf_pack_sgl(xf_round_to(&x, v, &XF_SGL), b); break;
    case FMT_D: xf_pack_dbl(xf_round_to(&x, v, &XF_DBL), b); break;
    case FMT_X: fp_pack_x(v, b); break;
    default: fp_pack_p(c, &x, v, k, b); break;
    }
    fp_raise(c, x.flags, false);
}

/* ---- conditions: the 32 predicates ---- */
static bool fp_cond(struct m68k_cpu *c, int p)
{
    bool N = c->fpsr & FPCC_N, Z = c->fpsr & FPCC_Z, U = c->fpsr & FPCC_NAN;
    if ((p & 0x10) && U) {
        c->fpsr |= FX_BSUN | FA_IOP;
    }
    switch (p & 15) {
    case 0: return false;                           /* F, SF */
    case 1: return Z;                               /* EQ, SEQ */
    case 2: return !(U || Z || N);                  /* OGT, GT */
    case 3: return Z || !(U || N);                  /* OGE, GE */
    case 4: return N && !(U || Z);                  /* OLT, LT */
    case 5: return Z || (N && !U);                  /* OLE, LE */
    case 6: return !(U || Z);                       /* OGL, GL */
    case 7: return !U;                              /* OR, GLE */
    case 8: return U;                               /* UN, NGLE */
    case 9: return U || Z;                          /* UEQ, NGL */
    case 10: return U || !(N || Z);                 /* UGT, NLE */
    case 11: return U || Z || !N;                   /* UGE, NLT */
    case 12: return U || (N && !Z);                 /* ULT, NGE */
    case 13: return U || Z || N;                    /* ULE, NGT */
    case 14: return !Z;                             /* NE, SNE */
    default: return true;                           /* T, ST */
    }
}

/* ---- the operations ---- */
static xf fp_const_rom(struct m68k_cpu *c, int off)
{
    xfctx x = fp_ctx(c);
    xf r;
    static const int which[16] = { [0x0] = XF_C_PI + 1, [0xb] = XF_C_LOG10_2 + 1, [0xc] = XF_C_E + 1,
                                   [0xd] = XF_C_LOG2E + 1, [0xe] = XF_C_LOG10E + 1 };
    if (off < 0x10 && which[off]) {
        r = xf_const(&x, which[off] - 1);
    } else if (off == 0x30 || off == 0x31) {
        r = xf_const(&x, off == 0x30 ? XF_C_LN2 : XF_C_LN10);
    } else if (off >= 0x32 && off <= 0x3f) {
        int n = off == 0x32 ? 0 : 1 << (off - 0x33);   /* 10^0, 10^1, 10^2, 10^4 ... 10^4096 */
        sane_decimal d = { 0, n, "1" };
        r = sane_dec2x(&x, &d, &XF_EXT);
    } else {
        r = xf_zero(0);                              /* 0.0 (0x0f) and the unused offsets */
    }
    r = xf_round_to(&x, r, fp_prec(c));
    fp_raise(c, x.flags, false);
    return r;
}

/* x mod y with the quotient truncated (FMOD) */
static xf fp_fmod(xfctx *x, xf a, xf b, int *quo)
{
    int q;
    xf r = xf_rem(x, a, b, &q);
    if (r.cls == XF_NUM && r.sign != a.sign) {
        xfctx w = { XF_NEAREST, 0 };
        xf bb = xf_abs(b);
        bb.sign = a.sign;
        r = xf_round_to(&w, xf_add(&w, r, bb, &XF_WORK), &XF_EXT);
        int m = (q < 0 ? -q : q);
        m = (m + 127) & 0x7f;                       /* one less */
        q = q < 0 ? -m : m;
    }
    if (r.cls == XF_ZERO)
        r.sign = a.sign;
    *quo = q;
    return r;
}

static void fp_set_quotient(struct m68k_cpu *c, int q, int sign)
{
    uint32_t m = (uint32_t)(q < 0 ? -q : q) & 0x7f;
    c->fpsr = (c->fpsr & ~0x00ff0000u) | (uint32_t)sign << 23 | m << 16;
}

/* the 68040's single- and double-rounding forms (FSMOVE, FDADD...) */
static bool fp_040_op(int opm)
{
    switch (opm) {
    case 0x40: case 0x41: case 0x44: case 0x45: case 0x58: case 0x5a: case 0x5c: case 0x5e:
    case 0x60: case 0x62: case 0x63: case 0x64: case 0x66: case 0x67: case 0x68: case 0x6c:
        return true;
    }
    return false;
}

static bool fp_monadic_ok(const struct m68k_cpu *c, int opm)
{
    if (c->model == M68K_68040 && fp_040_op(opm))
        return true;
    switch (opm) {
    case 0x00: case 0x01: case 0x02: case 0x03: case 0x04: case 0x06: case 0x08: case 0x09:
    case 0x0a: case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x10: case 0x11: case 0x12:
    case 0x14: case 0x15: case 0x16: case 0x18: case 0x19: case 0x1a: case 0x1c: case 0x1d:
    case 0x1e: case 0x1f: case 0x3a:
        return true;
    }
    return (opm >= 0x20 && opm <= 0x28) || (opm & 0x78) == 0x30 || opm == 0x38;
}

/* opmode on source s and destination register n */
static void fp_arith(struct m68k_cpu *c, int opm, xf s, int n)
{
    xfctx x = fp_ctx(c);
    const struct xfrange *p = fp_prec(c);
    if (opm & 0x40) {                               /* the 68040's: rounded to single or double whatever FPCR says */
        p = opm & 4 ? &XF_EXT_AS_DBL : &XF_EXT_AS_SGL;
        opm = (opm & 0x3f) == 0x01 || (opm & 0x3f) == 0x05 ? 0x04 : opm & ~0x44;
    }
    xf d = c->fp[n], r;
    bool dyadic = opm >= 0x20 && opm != 0x3a && (opm & 0x78) != 0x30;
    bool store = opm != 0x38 && opm != 0x3a;
    c->fpiar = c->insn_pc;
    /* NaNs: a signaling one signals; the destination's NaN wins */
    if (s.cls == XF_NAN || (dyadic && d.cls == XF_NAN)) {
        if ((s.cls == XF_NAN && xf_is_snan(s)) || (dyadic && d.cls == XF_NAN && xf_is_snan(d)))
            c->fpsr |= FX_SNAN;
        r = fp_quiet(dyadic && d.cls == XF_NAN ? d : s);
        if ((opm & 0x78) == 0x30)
            c->fp[opm & 7] = r;
        if (opm == 0x25 || opm == 0x21)
            fp_set_quotient(c, 0, 0);
        goto out;
    }
    switch (opm) {
    case 0x00: r = xf_round_to(&x, s, p); break;                    /* FMOVE */
    case 0x01: r = xf_rint(&x, s, x.round); break;                  /* FINT */
    case 0x03: r = xf_rint(&x, s, XF_TOWARDZERO); break;            /* FINTRZ */
    case 0x04: r = xf_sqrt(&x, s, p); break;                        /* FSQRT */
    case 0x18: r = xf_round_to(&x, xf_abs(s), p); break;            /* FABS */
    case 0x1a: r = xf_round_to(&x, xf_neg(s), p); break;            /* FNEG */
    case 0x1e:                                                      /* FGETEXP */
        r = s.cls == XF_INF ? (x.flags |= XF_INVALID, fp_default_nan()) : s.cls == XF_ZERO ? s : xf_from_int(s.exp);
        break;
    case 0x1f:                                                      /* FGETMAN */
        if (s.cls == XF_INF) {
            x.flags |= XF_INVALID;
            r = fp_default_nan();
        } else {
            r = s;
            if (r.cls == XF_NUM)
                r.exp = 0;
            r = xf_round_to(&x, r, p);
        }
        break;
    case 0x02: r = xf_sinh(&x, s); break;
    case 0x06: r = sane_ln1(&x, s); break;                          /* FLOGNP1 */
    case 0x08: r = sane_exp1(&x, s); break;                         /* FETOXM1 */
    case 0x09: r = xf_tanh(&x, s); break;
    case 0x0a: r = sane_atan(&x, s); break;
    case 0x0c: r = xf_asin(&x, s); break;
    case 0x0d: r = xf_atanh(&x, s); break;
    case 0x0e: r = sane_sin(&x, s); break;
    case 0x0f: r = sane_tan(&x, s); break;
    case 0x10: r = sane_exp(&x, s); break;                          /* FETOX */
    case 0x11: r = sane_exp2(&x, s); break;                         /* FTWOTOX */
    case 0x12: r = xf_exp10(&x, s); break;                          /* FTENTOX */
    case 0x14: r = sane_ln(&x, s); break;                           /* FLOGN */
    case 0x15: r = xf_log10(&x, s); break;
    case 0x16: r = sane_log2(&x, s); break;
    case 0x19: r = xf_cosh(&x, s); break;
    case 0x1c: r = xf_acos(&x, s); break;
    case 0x1d: r = sane_cos(&x, s); break;
    case 0x20: r = xf_div(&x, d, s, p); break;                      /* FDIV */
    case 0x22: r = xf_add(&x, d, s, p); break;                      /* FADD */
    case 0x23: r = xf_mul(&x, d, s, p); break;                      /* FMUL */
    case 0x28: r = xf_sub(&x, d, s, p); break;                      /* FSUB */
    case 0x24: r = xf_div(&x, d, s, &XF_EXT_AS_SGL); break;         /* FSGLDIV */
    case 0x27: r = xf_mul(&x, d, s, &XF_EXT_AS_SGL); break;         /* FSGLMUL */
    case 0x25: {                                                    /* FREM */
        int q;
        r = xf_rem(&x, d, s, &q);
        fp_set_quotient(c, q, d.sign ^ s.sign);
        break;
    }
    case 0x21: {                                                    /* FMOD */
        int q = 0;
        if (d.cls == XF_INF || s.cls == XF_ZERO) {
            x.flags |= XF_INVALID;
            r = fp_default_nan();
        } else if (s.cls == XF_INF || d.cls == XF_ZERO) {
            r = d;
        } else {
            r = fp_fmod(&x, d, s, &q);
        }
        fp_set_quotient(c, q, d.sign ^ s.sign);
        break;
    }
    case 0x26: {                                                    /* FSCALE */
        if (s.cls == XF_INF) {
            x.flags |= XF_INVALID;
            r = fp_default_nan();
            break;
        }
        xfctx t = { XF_TOWARDZERO, 0 };
        int64_t k = s.cls == XF_ZERO ? 0 : s.exp > 20 ? (s.sign ? -(1 << 21) : 1 << 21) : xf_to_int(&t, xf_rint(&t, s, XF_TOWARDZERO), 64);
        r = d.cls == XF_NUM ? xf_scalb(&x, d, (int32_t)k, p) : d;
        break;
    }
    case 0x38: {                                                    /* FCMP */
        int k = xf_cmp(&x, d, s, false);
        uint32_t cc = 0;
        if (k < 0) cc = FPCC_N;
        else if (k == 0) {
            cc = FPCC_Z;
            if ((d.cls == XF_ZERO && s.cls == XF_ZERO) ? (d.sign && !s.sign) : (d.sign && s.sign && d.cls == XF_INF))
                cc |= FPCC_N;
        }
        c->fpsr = (c->fpsr & 0x00ffffff) | cc;
        fp_raise(c, x.flags, false);
        return;
    }
    case 0x3a: r = s; break;                                        /* FTST */
    default:
        if ((opm & 0x78) == 0x30) {                                 /* FSINCOS */
            xfctx y = x;
            xf co = sane_cos(&y, s);
            if (p != &XF_EXT) co = xf_round_to(&y, co, p);
            c->fp[opm & 7] = co;
            r = sane_sin(&x, s);
            x.flags |= y.flags;
            break;
        }
        return;
    }
    if (r.cls == XF_NAN)
        r = fp_default_nan();                       /* an invalid operation's NaN */
    if (opm < 0x20 && opm != 0x00 && opm != 0x01 && opm != 0x03 && opm != 0x04 && opm != 0x18 &&
        opm != 0x1a && opm != 0x1e && opm != 0x1f && p != &XF_EXT)
        r = xf_round_to(&x, r, p);                  /* transcendental results, to the precision */
    if ((opm & 0x78) == 0x30 && p != &XF_EXT)
        r = xf_round_to(&x, r, p);
    fp_raise(c, x.flags, false);
out:
    if (store)
        c->fp[n] = r;
    fp_set_cc(c, r);
}

/* FMOVE and FMOVEM of FPCR, FPSR and FPIAR */
static void fp_move_control(struct m68k_cpu *c, uint16_t cmd, int mode, int reg, bool to_mem)
{
    int list = (cmd >> 10) & 7;
    if (!list)
        list = 1;                                   /* FPIAR */
    int count = (list & 1) + (list >> 1 & 1) + (list >> 2 & 1);
    uint32_t *regs[3] = { &c->fpcr, &c->fpsr, &c->fpiar };
    static const uint32_t mask[3] = { 0x0000fff0, 0x0ffffff8, 0xffffffff };
    if (mode == 0 || mode == 1) {
        if (count != 1 || (mode == 1 && list != 1))
            illegal(c);
        int i = list == 4 ? 0 : list == 2 ? 1 : 2;
        if (to_mem) {
            if (mode == 0) c->d[reg] = *regs[i];
            else c->a[reg] = *regs[i];
        } else {
            *regs[i] = (mode == 0 ? c->d[reg] : c->a[reg]) & mask[i];
        }
        return;
    }
    if (mode == 7 && reg == 4) {                    /* immediate */
        if (to_mem)
            illegal(c);
        for (int i = 0; i < 3; i++)
            if (list & (4 >> i))
                *regs[i] = fl(c) & mask[i];
        return;
    }
    if (to_mem && mode == 7 && reg >= 2)
        illegal(c);
    uint32_t a = fp_addr(c, mode, reg, 4 * count);
    for (int i = 0; i < 3; i++) {
        if (!(list & (4 >> i)))
            continue;
        if (to_mem)
            wl(c, a, *regs[i]);
        else
            *regs[i] = rl(c, a) & mask[i];
        a += 4;
    }
}

/* FMOVEM of data registers */
static void fp_movem(struct m68k_cpu *c, uint16_t cmd, int mode, int reg, bool to_mem)
{
    int m = (cmd >> 11) & 3;
    int list = m & 1 ? (int)(c->d[(cmd >> 4) & 7] & 0xff) : cmd & 0xff;
    bool predec = !(m & 2);
    if (predec != (mode == 4) || (!to_mem && mode == 4) || mode < 2 || (mode == 7 && (reg == 4 || (to_mem && reg >= 2))))
        illegal(c);
    if (mode == 4) {                                /* bit 0 is FP0 ... FP7 at the highest address first */
        uint32_t a = c->a[reg];
        for (int i = 7; i >= 0; i--) {
            if (!(list & (1 << i)))
                continue;
            a -= 12;
            uint8_t b[12];
            fp_pack_x(c->fp[i], b);
            fp_write(c, a, b, 12);
        }
        c->a[reg] = a;
        return;
    }
    int count = 0;
    for (int i = 0; i < 8; i++)
        count += list >> i & 1;
    uint32_t a = mode == 3 ? c->a[reg] : fp_addr(c, mode, reg, 12 * count);
    for (int i = 0; i < 8; i++) {                   /* bit 7 is FP0 */
        if (!(list & (0x80 >> i)))
            continue;
        uint8_t b[12];
        if (to_mem) {
            fp_pack_x(c->fp[i], b);
            fp_write(c, a, b, 12);
        } else {
            fp_read(c, a, b, 12);
            c->fp[i] = fp_unpack_x(b);
        }
        a += 12;
    }
    if (mode == 3)
        c->a[reg] = a;
}

/* The general instruction: opword $F200 | <ea>, then a command word. */
static void fp_general(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    uint16_t cmd = fw(c);
    int cls = cmd >> 13, rx = (cmd >> 10) & 7, ry = (cmd >> 7) & 7, opm = cmd & 0x7f;
    switch (cls) {
    case 0:                                         /* FPm to FPn */
        if (op & 0x3f || !fp_monadic_ok(c, opm))
            raise_ex(c, M68K_VEC_LINE_F, EX_PLAIN, c->insn_pc);
        c->fpsr &= ~0xff00u;
        fp_arith(c, opm, c->fp[rx], ry);
        break;
    case 2: {                                       /* <ea> to FPn, or FMOVECR */
        if (rx == 7) {
            if (op & 0x3f)
                raise_ex(c, M68K_VEC_LINE_F, EX_PLAIN, c->insn_pc);
            c->fpsr &= ~0xff00u;
            xf r = fp_const_rom(c, opm);
            c->fp[ry] = r;
            fp_set_cc(c, r);
            break;
        }
        if (!fp_monadic_ok(c, opm))
            raise_ex(c, M68K_VEC_LINE_F, EX_PLAIN, c->insn_pc);
        uint8_t b[12];
        fp_fetch(c, mode, reg, rx, b);
        c->fpsr &= ~0xff00u;
        fp_arith(c, opm, fp_value(c, rx, b), ry);
        break;
    }
    case 3: {                                       /* FMOVE FPn to <ea> */
        int k = 0;
        if (rx == FMT_P)
            k = (int)(int8_t)(uint8_t)(opm << 1) >> 1;   /* a 7-bit signed k-factor */
        else if (rx == FMT_PDYN)
            k = (int)(int8_t)(uint8_t)(c->d[(opm >> 4) & 7] << 1) >> 1;
        c->fpsr &= ~0xff00u;
        c->fpiar = c->insn_pc;
        uint8_t b[12];
        fp_format(c, rx == FMT_PDYN ? FMT_P : rx, c->fp[ry], k, b);
        fp_store(c, mode, reg, rx == FMT_PDYN ? FMT_P : rx, b);
        break;
    }
    case 4: fp_move_control(c, cmd, mode, reg, false); return;
    case 5: fp_move_control(c, cmd, mode, reg, true); return;
    case 6: fp_movem(c, cmd, mode, reg, false); return;
    case 7: fp_movem(c, cmd, mode, reg, true); return;
    default:
        raise_ex(c, M68K_VEC_LINE_F, EX_PLAIN, c->insn_pc);
    }
    fp_accrue(c);
}

/* Line F with the coprocessor: returns false for what isn't its own. */
static bool fpu_line_f(struct m68k_cpu *c, uint16_t op)
{
    if ((op & 0x0e00) != 0x0200)                    /* coprocessor ID 1 */
        return false;
    int type = (op >> 6) & 7, mode = (op >> 3) & 7, reg = op & 7;
    switch (type) {
    case 0: fp_general(c, op); return true;
    case 1: {                                       /* FScc, FDBcc, FTRAPcc */
        uint16_t pred = fw(c);
        if (pred & 0xffc0)
            return false;
        if (mode == 1) {                            /* FDBcc Dn,<label> */
            uint32_t base = c->pc;
            int16_t disp = (int16_t)fw(c);
            if (!fp_cond(c, pred)) {
                uint16_t v = (uint16_t)(c->d[reg] - 1);
                c->d[reg] = (c->d[reg] & 0xffff0000u) | v;
                if (v != 0xffff)
                    c->pc = base + (uint32_t)(int32_t)disp;
            }
            return true;
        }
        if (mode == 7 && reg >= 2) {                /* FTRAPcc */
            if (reg == 2) fw(c);
            else if (reg == 3) fl(c);
            else if (reg != 4) return false;
            if (fp_cond(c, pred))
                trap2(c, M68K_VEC_TRAPV);
            return true;
        }
        struct ea e;
        need_mode(c, mode, reg, M_DALT);
        ea_decode(c, mode, reg, B, &e);
        ea_put(c, &e, B, fp_cond(c, pred) ? 0xff : 0);
        return true;
    }
    case 2: case 3: {                               /* FBcc (FNOP is FBF with no displacement) */
        if (op & 0x0020)
            return false;
        uint32_t base = c->pc;
        uint32_t disp = type == 2 ? (uint32_t)(int32_t)(int16_t)fw(c) : fl(c);
        if (fp_cond(c, op & 0x3f))
            c->pc = base + disp;
        return true;
    }
    case 4: {                                       /* FSAVE: an idle machine saves a null frame */
        need_super(c);
        if (mode < 2 || mode == 3 || (mode == 7 && reg >= 2))
            illegal(c);
        wl(c, fp_addr(c, mode, reg, 4), 0);
        return true;
    }
    case 5: {                                       /* FRESTORE */
        need_super(c);
        if (mode < 2 || mode == 4 || (mode == 7 && reg == 4))
            illegal(c);
        uint32_t a = mode == 3 ? c->a[reg] : fp_addr(c, mode, reg, 4);
        uint32_t v = rl(c, a);
        if (!(v >> 24))
            fpu_reset_state(c);                     /* a null frame resets the coprocessor */
        if (mode == 3)
            c->a[reg] = a + 4 + (v >> 24 ? (v >> 16 & 0xff) : 0);
        return true;
    }
    default:
        return false;
    }
}
