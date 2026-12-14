/*
 * Host test for Ninefold's SANE (src/sane/): the soft-float core, decimal
 * conversions, elementary functions and the FP68K/Elems68K/Pack7 layer.
 *
 * On an x86 host the reference is the x87, whose 80-bit extended format
 * is SANE's: arithmetic, rounding directions and rounding precision, and
 * the exception flags are compared on random and hand-picked operands;
 * glibc's strtold, printf and long double functions are the reference for
 * the decimal conversions and the elementary functions. Elsewhere only the
 * fixed cases run.
 */
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sane/sane.h"
#ifdef HAVE_QUADMATH
#include <quadmath.h>
#endif

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (fails++ < 40) { printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } } while (0)

#if defined(__x86_64__) || defined(__i386__)
#define X87 1
#else
#define X87 0
#endif

/* ---- random numbers (xorshift, fixed seed) ---- */
static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint64_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }

/* An interesting 64-bit significand: random, or runs of ones and zeros (ties, carries). */
static uint64_t rnd_sig(void)
{
    switch (rnd() % 6) {
    case 0: return 1ull << 63;
    case 1: return ~0ull;
    case 2: return 1ull << 63 | (rnd() & 0xffff);                  /* short */
    case 3: { int k = (int)(rnd() % 64); return (~0ull << k) | 1ull << 63; }
    default: return rnd() | 1ull << 63;
    }
}

static void put_ext(uint8_t b[10], int sign, int e, uint64_t m)
{
    b[0] = (uint8_t)(sign << 7 | e >> 8);
    b[1] = (uint8_t)e;
    for (int i = 0; i < 8; i++)
        b[2 + i] = (uint8_t)(m >> (56 - 8 * i));
}

/* A random extended number in big-endian bytes. */
static void rnd_ext(uint8_t b[10])
{
    int sign = (int)(rnd() & 1);
    unsigned k = (unsigned)(rnd() % 100);
    if (k < 3) { put_ext(b, sign, 0, 0); return; }                          /* zero */
    if (k < 5) { put_ext(b, sign, 0x7fff, 1ull << 63); return; }            /* infinity */
    if (k < 6) { put_ext(b, sign, 0x7fff, 3ull << 62 | 5); return; }        /* quiet NaN */
    if (k < 10) { put_ext(b, sign, 0, rnd_sig() >> (rnd() % 64)); return; } /* denormal */
    int e;
    if (k < 18)
        e = (int)(rnd() % 2 ? 1 + rnd() % 80 : 0x7ffe - rnd() % 80);       /* near the ends */
    else
        e = 16383 + (int)(rnd() % 160) - 80;
    put_ext(b, sign, e, rnd_sig());
}

/* Exponent field 0 with the integer bit set: the x87 (and xf) read 1.f 2^-16382,
 * glibc's printf and conversions ignore the integer bit; only the x87 is a reference. */
static bool pseudo_denormal(const uint8_t b[10])
{
    return !(b[0] & 0x7f) && !b[1] && (b[2] & 0x80);
}

static bool same(xf a, xf b)
{
    if (a.cls != b.cls) return false;
    if (a.cls == XF_NAN) return true;
    if (a.sign != b.sign) return false;
    if (a.cls != XF_NUM) return true;
    return a.exp == b.exp && !u128_cmp(a.sig, b.sig);
}

static void hex(const uint8_t *b, int n, char *out)
{
    for (int i = 0; i < n; i++)
        sprintf(out + 2 * i, "%02x", b[i]);
}

#if X87
/* ---- the x87 reference ---- */
static long double ld_of(const uint8_t b[10])
{
    long double v = 0;
    uint8_t *p = (uint8_t *)&v;
    for (int i = 0; i < 8; i++)
        p[i] = b[9 - i];
    p[8] = b[1];
    p[9] = b[0];
    return v;
}

static void ext_of(long double v, uint8_t b[10])
{
    const uint8_t *p = (const uint8_t *)&v;
    for (int i = 0; i < 8; i++)
        b[9 - i] = p[i];
    b[1] = p[8];
    b[0] = p[9];
}

static void x87_precision(int bits)
{
    unsigned short cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    cw = (unsigned short)((cw & ~0x300) | (bits == 24 ? 0x000 : bits == 53 ? 0x200 : 0x300));
    __asm__ volatile("fldcw %0" : : "m"(cw));
}

static const int fe_round[4] = { FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO };

static unsigned x87_flags(void)
{
    unsigned f = 0;
    if (fetestexcept(FE_INVALID))   f |= XF_INVALID;
    if (fetestexcept(FE_UNDERFLOW)) f |= XF_UNDERFLOW;
    if (fetestexcept(FE_OVERFLOW))  f |= XF_OVERFLOW;
    if (fetestexcept(FE_DIVBYZERO)) f |= XF_DIVBYZERO;
    if (fetestexcept(FE_INEXACT))   f |= XF_INEXACT;
    return f;
}

enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_SQRT, OP_REM, OP_RINT, OP_SCALB, OP_TODBL, OP_TOSGL, OP_TOI64, NOPS };
static const char *const op_name[NOPS] = { "add", "sub", "mul", "div", "sqrt", "rem", "rint", "scalb",
                                            "to double", "to single", "to comp" };

static int underflow_mismatch;

/* One operation, by xf and by the x87, under rounding direction rd and precision prec. */
static void one(int op, const uint8_t a[10], const uint8_t b[10], int rd, int prec)
{
    const struct xfrange *r = prec == 24 ? &XF_EXT_AS_SGL : prec == 53 ? &XF_EXT_AS_DBL : &XF_EXT;
    xfctx c = { (uint8_t)rd, 0 };
    xf x = xf_unpack_ext(a), y = xf_unpack_ext(b), z;
    int n = (int)(rnd() % 40000) - 20000, quo = 0;
    uint8_t got[10] = { 0 }, want[10] = { 0 };
    int bytes = 10;
    switch (op) {
    case OP_ADD:   z = xf_add(&c, x, y, r); break;
    case OP_SUB:   z = xf_sub(&c, x, y, r); break;
    case OP_MUL:   z = xf_mul(&c, x, y, r); break;
    case OP_DIV:   z = xf_div(&c, x, y, r); break;
    case OP_SQRT:  z = xf_sqrt(&c, x, r); break;
    case OP_REM:   z = xf_rem(&c, x, y, &quo); break;
    case OP_RINT:  z = xf_rint(&c, x, -1); break;
    case OP_SCALB: z = xf_scalb(&c, x, n, &XF_EXT); break;
    case OP_TODBL: z = xf_round_to(&c, x, &XF_DBL); break;
    case OP_TOSGL: z = xf_round_to(&c, x, &XF_SGL); break;
    default: {
        int64_t v = xf_to_int(&c, x, 64);
        z = xf_from_int(v);
        break;
    }
    }
    if (z.cls == XF_NAN && x.cls != XF_NAN && y.cls != XF_NAN && op != OP_TOI64)
        CHECK(c.flags & XF_INVALID, "%s: a NaN made without invalid", op_name[op]);
    if (op == OP_TODBL) { xf_pack_dbl(z, got); z = xf_unpack_dbl(got); }
    if (op == OP_TOSGL) { xf_pack_sgl(z, got); z = xf_unpack_sgl(got); }
    xf_pack_ext(z, got);

    long double la = ld_of(a), lb = ld_of(b), lr = 0;
    volatile long double va = la, vb = lb;
    int lquo = 0;
    feclearexcept(FE_ALL_EXCEPT);
    fesetround(fe_round[rd]);
    x87_precision(prec);
    switch (op) {
    case OP_ADD:   lr = va + vb; break;
    case OP_SUB:   lr = va - vb; break;
    case OP_MUL:   lr = va * vb; break;
    case OP_DIV:   lr = va / vb; break;
    case OP_SQRT:  lr = sqrtl(va); break;
    case OP_REM:   lr = remquol(va, vb, &lquo); break;
    case OP_RINT:  lr = rintl(va); break;
    case OP_SCALB: lr = scalbnl(va, n); break;
    case OP_TODBL: { volatile double d = (double)va; lr = d; break; }
    case OP_TOSGL: { volatile float f = (float)va; lr = f; break; }
    default: { volatile long long v = llrintl(va); lr = (long double)v; break; }
    }
    unsigned lf = x87_flags();
    x87_precision(64);
    fesetround(FE_TONEAREST);
    ext_of(lr, want);
    (void)bytes;

    xf w = xf_unpack_ext(want), g = xf_unpack_ext(got);
    char ha[21], hb[21], hg[21], hw[21];
    hex(a, 10, ha); hex(b, 10, hb); hex(got, 10, hg); hex(want, 10, hw);
    CHECK(same(g, w), "%s rd %d prec %d: %s, %s: got %s, want %s", op_name[op], rd, prec, ha, hb, hg, hw);
    unsigned mask = XF_INVALID | XF_OVERFLOW | XF_DIVBYZERO | XF_INEXACT;
    if (op == OP_TOI64 || op == OP_REM)
        mask &= ~XF_INEXACT;            /* llrintl's and fprem1's inexact differ by library */
    if ((c.flags & mask) != (lf & mask))
        CHECK(0, "%s rd %d prec %d: %s, %s: flags %02x, want %02x", op_name[op], rd, prec, ha, hb, c.flags, lf);
    if ((c.flags ^ lf) & XF_UNDERFLOW)
        underflow_mismatch++;
    if (op == OP_REM && z.cls == XF_NUM)
        CHECK((quo & 7) == (lquo & 7) || (-quo & 7) == (-lquo & 7), "rem: quotient %d, want %d", quo, lquo);
}

static void test_x87(void)
{
    uint8_t a[10], b[10];
    for (int i = 0; i < 300000; i++) {
        rnd_ext(a);
        rnd_ext(b);
        if (rnd() % 4 == 0) {                   /* operands close together: cancellation */
            memcpy(b, a, 10);
            b[9] ^= (uint8_t)(rnd() & 7);
            if (rnd() & 1) b[0] ^= 0x80;
        }
        int op = (int)(rnd() % NOPS);
        int rd = (int)(rnd() % 4);
        int prec = 64;
        if (op <= OP_SQRT && rnd() % 3 == 0)
            prec = rnd() & 1 ? 53 : 24;
        if (op == OP_SQRT && (a[0] & 0x80) && rnd() % 2)
            a[0] &= 0x7f;
        one(op, a, b, rd, prec);
    }
    printf("  x87: %d operations compared (underflow flag differed %d times, tininess after rounding)\n",
           300000, underflow_mismatch);
}
#endif

/* ---- cases that need no reference ---- */
static xf ext_bytes(const char *h)
{
    uint8_t b[10];
    for (int i = 0; i < 10; i++) {
        unsigned v;
        sscanf(h + 2 * i, "%2x", &v);
        b[i] = (uint8_t)v;
    }
    return xf_unpack_ext(b);
}

static void test_fixed(void)
{
    xfctx c = { 0, 0 };
    xf one = xf_one(), two = xf_from_int(2), three = xf_from_int(3);
    xf third = xf_div(&c, one, three, &XF_EXT);
    uint8_t b[10];
    xf_pack_ext(third, b);
    char h[21];
    hex(b, 10, h);
    CHECK(!strcmp(h, "3ffdaaaaaaaaaaaaaaab"), "1/3 = %s", h);
    CHECK(c.flags == XF_INEXACT, "1/3 is inexact");
    c.flags = 0;
    xf r2 = xf_sqrt(&c, two, &XF_EXT);
    xf_pack_ext(r2, b);
    hex(b, 10, h);
    CHECK(!strcmp(h, "3fffb504f333f9de6484"), "sqrt 2 = %s", h);
    c.flags = 0;
    CHECK(xf_cmp(&c, xf_nan(1), one, false) == 2 && !c.flags, "quiet compare with a NaN");
    CHECK(xf_cmp(&c, xf_nan(1), one, true) == 2 && c.flags == XF_INVALID, "signaling compare with a NaN");
    c.flags = 0;
    xf q = xf_sqrt(&c, xf_neg(one), &XF_EXT);
    CHECK(q.cls == XF_NAN && xf_nan_code(q) == NAN_SQRT && c.flags == XF_INVALID, "sqrt(-1): NaN(1)");
    c.flags = 0;
    xf l = xf_logb(&c, ext_bytes("00000000000000000001"));
    CHECK(l.cls == XF_NUM && xf_to_int(&c, l, 32) == -16382, "logb of a denormal is the minimum exponent");
    c.flags = 0;
    CHECK(xf_to_int(&c, xf_from_int(40000), 16) == -32768 && c.flags == XF_INVALID, "40000 to an integer");
    c.flags = 0;
    CHECK(xf_to_int(&c, xf_from_int(-32768), 16) == -32768 && !c.flags, "-32768 to an integer");
    int quo;
    xf rr = xf_rem(&c, xf_from_int(7), xf_from_int(2), &quo);
    CHECK(xf_to_int(&c, rr, 32) == -1 && quo == 4, "7 rem 2 = -1, quotient 4 (%d)", quo);
}

/* ---- decimal conversions ---- */
static void dec_of(const char *digits, int exp, int sgn, sane_decimal *d)
{
    d->sgn = sgn;
    d->exp = exp;
    snprintf(d->sig, sizeof d->sig, "%s", digits);
}

static void dec_str(const char *text, const char *form_style, int digits, const char *want)
{
    sane_decimal d;
    int index = 0;
    bool valid;
    sane_str2dec((const uint8_t *)text, (int)strlen(text), &index, &d, &valid);
    sane_decform f = { !strcmp(form_style, "fixed"), digits };
    xfctx c = { 0, 0 };
    xf x = sane_dec2x(&c, &d, &XF_EXT);
    sane_decimal e;
    sane_x2dec(&c, x, &f, &e);
    char out[81];
    sane_dec2str(&f, &e, out);
    CHECK(!strcmp(out, want), "\"%s\" through extended as %s %d: \"%s\", want \"%s\"", text, form_style, digits, out, want);
}

static void test_decimal_fixed(void)
{
    dec_str("1", "float", 5, "1.0000e+0");
    dec_str("-0.1", "float", 19, "-1.000000000000000000e-1");
    dec_str("0.1", "float", 20, "1.000000000000000000e-1");
    dec_str("123.456", "fixed", 2, "123.46");
    dec_str("123.455", "fixed", 0, "123");
    dec_str("0.5", "fixed", 0, "0");
    dec_str("1.5", "fixed", 0, "2");
    dec_str("9.99", "fixed", 1, "10.0");
    dec_str("1e30", "fixed", 2, "?");
    dec_str("inf", "float", 3, "INF");
    dec_str("-INF", "fixed", 3, "-INF");
    dec_str("nan(17)", "float", 3, "NAN(017)");
    dec_str("NaN", "float", 3, "NAN(000)");
    dec_str("1e5000", "float", 3, "INF");
    dec_str("1e-5000", "float", 3, "0e+0");
    dec_str("3.6451995318824746025e-4951", "float", 5, "3.6452e-4951");   /* the least denormal */

    /* str2dec's index and valid prefix */
    struct { const char *s; int index; bool valid; const char *sig; int exp; } sc[] = {
        { "  12.5e3xyz", 8, false, "125", 2 },
        { "12.", 3, true, "12", 0 },
        { "1e", 1, true, "1", 0 },
        { "-", 0, true, "N8880", 0 },
        { "abc", 0, false, "N8880", 0 },
        { "0.000", 5, true, "0", 0 },
        { "123456789012345678901", 21, true, "12345678901234567891", 1 },
        { "1234567890123456789000", 22, true, "1234567890123456789", 3 },
    };
    for (unsigned i = 0; i < sizeof sc / sizeof sc[0]; i++) {
        sane_decimal d;
        int index = 0;
        bool valid;
        sane_str2dec((const uint8_t *)sc[i].s, (int)strlen(sc[i].s), &index, &d, &valid);
        CHECK(index == sc[i].index && valid == sc[i].valid && !strcmp(d.sig, sc[i].sig) && d.exp == sc[i].exp,
              "str2dec \"%s\": index %d valid %d sig %s exp %d", sc[i].s, index, valid, d.sig, d.exp);
    }

    /* guest records round trip */
    sane_decimal d, e;
    dec_of("314159", -5, 1, &d);
    uint8_t b[SANE_DECIMAL_SIZE];
    sane_decimal_write(&d, b);
    CHECK(b[0] == 1 && b[2] == 0xff && b[3] == 0xfb && b[4] == 6 && b[5] == '3', "decimal record layout");
    sane_decimal_read(b, &e);
    CHECK(e.sgn == 1 && e.exp == -5 && !strcmp(e.sig, "314159"), "decimal record read back");

    /* NaN codes survive binary -> decimal -> binary */
    xfctx c = { 0, 0 };
    sane_decform f = { 0, 10 };
    sane_x2dec(&c, xf_nan(NAN_LOG), &f, &d);
    CHECK(!strcmp(d.sig, "N9200"), "NaN(36) in decimal: %s", d.sig);
    xf n = sane_dec2x(&c, &d, &XF_EXT);
    CHECK(n.cls == XF_NAN && xf_nan_code(n) == NAN_LOG && !c.flags, "NaN(36) back from decimal");
    dec_of("12a", 0, 0, &d);
    n = sane_dec2x(&c, &d, &XF_EXT);
    CHECK(n.cls == XF_NAN && xf_nan_code(n) == NAN_ASCBIN && c.flags == XF_INVALID, "a bad digit: NaN(17)");
}

#if X87
static void rnd_digits(char *s, int n)
{
    for (int i = 0; i < n; i++)
        s[i] = (char)('0' + rnd() % 10);
    if (rnd() % 4 == 0)                      /* runs of nines and zeros: carries, halfway cases */
        for (int i = (int)(rnd() % (unsigned)n); i < n; i++)
            s[i] = rnd() & 1 ? '9' : '0';
    if (s[0] == '0')
        s[0] = '1';
    s[n] = 0;
}

/* decimal -> extended, double and single against strtold, strtod and strtof */
static void test_dec2x(void)
{
    int n_cases = 60000;
    for (int i = 0; i < n_cases; i++) {
        char sig[21], text[48];
        int nd = 1 + (int)(rnd() % 20);
        rnd_digits(sig, nd);
        int exp, k = (int)(rnd() % 10);
        if (k < 4) exp = (int)(rnd() % 61) - 30 - nd;
        else if (k < 6) exp = (int)(rnd() % 800) - 400;
        else if (k < 8) exp = (int)(rnd() % 120) + (rnd() & 1 ? 4870 : -5000);   /* ext's ends, denormals */
        else exp = (int)(rnd() % 80) + (rnd() & 1 ? 270 : -360);                   /* double's ends */
        int sgn = (int)(rnd() & 1);
        snprintf(text, sizeof text, "%s%se%d", sgn ? "-" : "", sig, exp);
        int rd = (int)(rnd() % 4);
        sane_decimal d;
        dec_of(sig, exp, sgn, &d);

        fesetround(fe_round[rd]);
        long double lv = strtold(text, NULL);
        double dv = strtod(text, NULL);
        float fv = strtof(text, NULL);
        fesetround(FE_TONEAREST);

        xfctx c = { (uint8_t)rd, 0 };
        uint8_t got[10], want[10];
        xf gx = sane_dec2x(&c, &d, &XF_EXT);
        xf_pack_ext(gx, got);
        ext_of(lv, want);
        if (!same(gx, xf_unpack_ext(want))) {       /* SANE's infinity is 7fff 0000..., the x87's 7fff 8000... */
            char h1[21], h2[21];
            hex(got, 10, h1);
            hex(want, 10, h2);
            CHECK(0, "dec2x %s rd %d: %s, want %s", text, rd, h1, h2);
        } else checks++;
        uint8_t gd[8], gs[4];
        xf_pack_dbl(sane_dec2x(&c, &d, &XF_DBL), gd);
        uint64_t wd;
        memcpy(&wd, &dv, 8);
        uint64_t gdv = 0;
        for (int j = 0; j < 8; j++) gdv = gdv << 8 | gd[j];
        CHECK(gdv == wd, "dec2x %s rd %d as double: %016llx, want %016llx", text, rd,
              (unsigned long long)gdv, (unsigned long long)wd);
        xf_pack_sgl(sane_dec2x(&c, &d, &XF_SGL), gs);
        uint32_t ws, gsv = (uint32_t)gs[0] << 24 | gs[1] << 16 | gs[2] << 8 | gs[3];
        memcpy(&ws, &fv, 4);
        CHECK(gsv == ws, "dec2x %s rd %d as single: %08x, want %08x", text, rd, gsv, ws);
    }
    printf("  decimal -> binary: %d strings in 3 formats against strtold/strtod/strtof\n", n_cases);
}

/* Digits and exponent of a printf %e or %f result. */
static void parse_printf(const char *p, char *sig, int *exp, int *sgn)
{
    *sgn = *p == '-';
    if (*sgn) p++;
    int n = 0, after = 0;
    bool point = false;
    for (; *p && *p != 'e'; p++) {
        if (*p == '.') { point = true; continue; }
        if (n == 0 && *p == '0') { if (point) after++; continue; }
        sig[n++] = *p;
        if (point) after++;
    }
    sig[n] = 0;
    *exp = -after + (*p == 'e' ? atoi(p + 1) : 0);
    if (!n) { strcpy(sig, "0"); *exp = 0; }
}

/* extended -> decimal against glibc's printf, which rounds exactly in the current direction */
static void test_x2dec(void)
{
    int n_cases = 60000, fixed_checked = 0;
    for (int i = 0; i < n_cases; i++) {
        uint8_t b[10];
        rnd_ext(b);
        if (rnd() % 3 == 0) {                 /* moderate magnitudes for the fixed style */
            b[0] = (uint8_t)((b[0] & 0x80) | 0x3f);
            b[1] = (uint8_t)(0xc0 + rnd() % 0x50);
            b[2] |= 0x80;
        }
        xf x = xf_unpack_ext(b);
        if (x.cls == XF_NAN || x.cls == XF_INF || pseudo_denormal(b))
            continue;
        long double v = ld_of(b);
        int rd = (int)(rnd() % 4);
        sane_decform f;
        char buf[12000], want[32];
        int wexp, wsgn;
        f.style = (int)(rnd() & 1);
        f.digits = f.style ? (int)(rnd() % 22) - 1 : 1 + (int)(rnd() % 19);
        fesetround(fe_round[rd]);
        if (f.style)
            snprintf(buf, sizeof buf, "%.*Lf", f.digits < 0 ? 0 : f.digits, v);
        else
            snprintf(buf, sizeof buf, "%.*Le", f.digits - 1, v);
        fesetround(FE_TONEAREST);
        if (f.style && f.digits < 0)
            continue;                         /* printf cannot round left of the point */
        parse_printf(buf, want, &wexp, &wsgn);
        sane_decimal d;
        xfctx c = { (uint8_t)rd, 0 };
        sane_x2dec(&c, x, &f, &d);
        if (f.style) {
            if (!strcmp(d.sig, "?")) {
                CHECK(strlen(want) > 19 || strlen(want) + 1 >= 19, "x2dec %s fixed %d: ? but printf has %s",
                      buf, f.digits, want);
                continue;
            }
            fixed_checked++;
            /* the same value: strip trailing zeros of both */
            char g[32];
            int gexp = d.exp;
            strcpy(g, d.sig);
            int gl = (int)strlen(g), wl = (int)strlen(want);
            while (gl > 1 && g[gl - 1] == '0') { g[--gl] = 0; gexp++; }
            while (wl > 1 && want[wl - 1] == '0') { want[--wl] = 0; wexp++; }
            if (!strcmp(g, "0")) gexp = 0;
            CHECK(!strcmp(g, want) && gexp == wexp && (d.sgn == wsgn || !strcmp(g, "0")),
                  "x2dec %Lg fixed %d rd %d: %s%se%d, want %s", v, f.digits, rd, d.sgn ? "-" : "", d.sig, d.exp, buf);
        } else {
            CHECK(!strcmp(d.sig, want) && d.exp == wexp && d.sgn == wsgn,
                  "x2dec float %d rd %d: %s%se%d, want %s", f.digits, rd, d.sgn ? "-" : "", d.sig, d.exp, buf);
        }
    }
    printf("  binary -> decimal: %d numbers against printf (%d in the fixed style)\n", n_cases, fixed_checked);
}
#endif

/* ---- elementary functions ---- */
static long double ld_val(xf x)
{
    uint8_t b[10];
    xf_pack_ext(x, b);
    long double v = 0;
    uint8_t *p = (uint8_t *)&v;
    for (int i = 0; i < 8; i++)
        p[i] = b[9 - i];
    p[8] = b[1];
    p[9] = b[0];
    return v;
}

static xf xf_ld(long double v)
{
    uint8_t b[10];
    const uint8_t *p = (const uint8_t *)&v;
    for (int i = 0; i < 8; i++)
        b[9 - i] = p[i];
    b[1] = p[8];
    b[0] = p[9];
    return xf_unpack_ext(b);
}

static void elem_is(const char *what, xf got, xf want, unsigned flags, unsigned want_flags)
{
    CHECK(same(got, want) && (got.cls != XF_NAN || xf_nan_code(got) == xf_nan_code(want)) && flags == want_flags,
          "%s: %.21Lg (flags %02x), want %.21Lg (flags %02x)", what, ld_val(got), flags, ld_val(want), want_flags);
}

static void test_elem_fixed(void)
{
    struct { const char *what; xf (*f)(xfctx *, xf); long double x; long double want; unsigned flags; } t[] = {
        { "ln 1", sane_ln, 1, 0, 0 },
        { "ln 0", sane_ln, 0, -INFINITY, XF_DIVBYZERO },
        { "ln -1", sane_ln, -1, NAN, XF_INVALID },
        { "ln inf", sane_ln, INFINITY, INFINITY, 0 },
        { "log2 1024", sane_log2, 1024, 10, 0 },
        { "log2 0.125", sane_log2, 0.125L, -3, 0 },
        { "ln1 -1", sane_ln1, -1, -INFINITY, XF_DIVBYZERO },
        { "ln1 -0", sane_ln1, -0.0L, -0.0L, 0 },
        { "exp 0", sane_exp, 0, 1, 0 },
        { "exp -inf", sane_exp, -INFINITY, 0, 0 },
        { "exp 20000", sane_exp, 20000, INFINITY, XF_OVERFLOW | XF_INEXACT },
        { "exp -20000", sane_exp, -20000, 0, XF_UNDERFLOW | XF_INEXACT },
        { "exp2 10", sane_exp2, 10, 1024, 0 },
        { "exp2 -16445", sane_exp2, -16445, 0x1p-16445L, 0 },             /* exact: no underflow */
        { "exp21 3", sane_exp21, 3, 7, 0 },
        { "exp1 -inf", sane_exp1, -INFINITY, -1, 0 },
        { "exp1 -1e9", sane_exp1, -1e9L, -1, XF_INEXACT },
        { "sin -0", sane_sin, -0.0L, -0.0L, 0 },
        { "cos 0", sane_cos, 0, 1, 0 },
        { "sin inf", sane_sin, INFINITY, NAN, XF_INVALID },
        { "atan inf", sane_atan, INFINITY, 1.57079632679489661926L, XF_INEXACT },
        { "atan -1", sane_atan, -1, -0.785398163397448309628L, XF_INEXACT },
    };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
        xfctx c = { 0, 0 };
        xf r = t[i].f(&c, xf_ld(t[i].x));
        xf w = xf_ld(t[i].want);
        if (w.cls == XF_NAN)
            w = xf_nan(t[i].f == sane_sin ? NAN_TRIG : NAN_LOG);
        elem_is(t[i].what, r, w, c.flags, t[i].flags);
    }

    struct { const char *what; long double x, y, want; unsigned flags; } p[] = {
        { "0^0", 0, 0, NAN, XF_INVALID },
        { "inf^0", INFINITY, 0, NAN, XF_INVALID },
        { "1^inf", 1, INFINITY, NAN, XF_INVALID },
        { "2^10", 2, 10, 1024, 0 },
        { "(-2)^3", -2, 3, -8, 0 },
        { "(-2)^0.5", -2, 0.5L, NAN, XF_INVALID },
        { "0^-1", 0, -1, INFINITY, XF_DIVBYZERO },
        { "(-0)^-3", -0.0L, -3, -INFINITY, XF_DIVBYZERO },
        { "0.5^inf", 0.5L, INFINITY, 0, 0 },
        { "4^0.5", 4, 0.5L, 2, 0 },
    };
    for (unsigned i = 0; i < sizeof p / sizeof p[0]; i++) {
        xfctx c = { 0, 0 };
        xf r = sane_xpwry(&c, xf_ld(p[i].x), xf_ld(p[i].y));
        xf w = xf_ld(p[i].want);
        if (w.cls == XF_NAN)
            w = xf_nan(NAN_POWER);
        elem_is(p[i].what, r, w, c.flags, p[i].flags);
    }
    xfctx c = { 0, 0 };
    xf v = sane_xpwri(&c, xf_from_int(3), -2);
    elem_is("3^-2 (xpwri)", v, xf_ld(1.0L / 9), c.flags, XF_INEXACT);
    c.flags = 0;
    v = sane_compound(&c, xf_ld(0.1L), xf_from_int(2));
    elem_is("1.1^2 (compound)", v, xf_ld(1.21L), c.flags, XF_INEXACT);
    c.flags = 0;
    v = sane_compound(&c, xf_from_int(-2), xf_one());
    elem_is("compound(-2, 1)", v, xf_nan(NAN_FINAN), c.flags, XF_INVALID);
    c.flags = 0;
    v = sane_annuity(&c, xf_zero(0), xf_from_int(12));
    elem_is("annuity(0, 12)", v, xf_from_int(12), c.flags, 0);
    c.flags = 0;
    /* (1 - 1.05^-10) / 0.05 = 7.72173492918481251283 */
    xf a = sane_annuity(&c, xf_ld(0.05L), xf_from_int(10));
    CHECK(fabsl(ld_val(a) - 7.72173492918481251283L) < 1e-18L, "annuity(0.05, 10) = %.21Lg", ld_val(a));

    /* Park and Miller's sequence from 1 */
    xf r = xf_one();
    static const int64_t seq[] = { 16807, 282475249, 1622650073, 984943658, 1144108930 };
    for (int i = 0; i < 5; i++) {
        r = sane_random(&c, r);
        CHECK(xf_to_int(&c, r, 64) == seq[i], "random %d: %lld", i, (long long)xf_to_int(&c, r, 64));
    }
    /* sin and tan near multiples of pi/2: exact reduction */
    c.flags = 0;
    xf s = sane_sin(&c, xf_ld(3.14159265358979323851L));   /* nearest extended to pi */
    CHECK(fabsl(ld_val(s) + 5.01655761266833202345e-20L) < 1e-38L, "sin(pi) = %.21Lg", ld_val(s));
    xf big = sane_sin(&c, xf_ld(0x1p16000L));
    CHECK(big.cls == XF_NUM && fabsl(ld_val(big)) <= 1, "sin(2^16000) = %.21Lg", ld_val(big));
}

#if X87 && defined(HAVE_QUADMATH)
/* against libquadmath's 113-bit functions, rounded to extended: at most one unit in the last place */
static long double ulps(long double got, __float128 want)
{
    long double w = (long double)want;
    if (isnan(w)) return isnan(got) ? 0 : 1e9L;
    if (isinf(w) || w == 0) return got == w ? 0 : 1e9L;
    int e = ilogbl(w);
    if (e < -16382) e = -16382;
    return fabsl((long double)(((__float128)got - want) / (__float128)ldexpl(1, e - 63)));
}

static long double rnd_range(long double lo, long double hi)
{
    return lo + (hi - lo) * (long double)(rnd() >> 11) / 0x1p53L;
}

static void test_elem_quad(void)
{
    enum { F_LN, F_LOG2, F_LN1, F_EXP, F_EXP2, F_EXP1, F_SIN, F_COS, F_TAN, F_ATAN, F_POW, F_COMP, F_ANN, NF };
    static const char *const name[NF] = { "ln", "log2", "ln1", "exp", "exp2", "exp1", "sin", "cos", "tan", "atan", "xpwry", "compound", "annuity" };
    long double worst[NF] = { 0 };
    int inexact_ulp[NF] = { 0 }, count = 0;
    for (int i = 0; i < 52000; i++) {
        int fn = i % NF;
        uint8_t b[10];
        long double x, y = 0;
        switch (fn) {
        case F_LN: case F_LOG2: case F_ATAN:
            do { rnd_ext(b); x = ld_of(b); } while (!isfinite(x) || x == 0 || pseudo_denormal(b));
            x = fabsl(x);
            if (fn == F_ATAN && rnd() & 1) x = -x;
            if (rnd() % 3 == 0) x = 1 + rnd_range(-0.3L, 0.3L);
            break;
        case F_LN1: x = rnd() & 1 ? rnd_range(-0.999L, 4) : ldexpl(rnd_range(-1, 1), -(int)(rnd() % 80)); break;
        case F_EXP: case F_EXP1: x = rnd() & 1 ? rnd_range(-11400, 11350) : ldexpl(rnd_range(-1, 1), -(int)(rnd() % 70)); break;
        case F_EXP2: x = rnd() & 1 ? rnd_range(-16440, 16380) : rnd_range(-2, 2); break;
        case F_POW: x = rnd_range(0, 100); y = rnd_range(-150, 150); break;
        case F_COMP: case F_ANN: x = rnd() & 1 ? rnd_range(-0.99L, 2) : rnd_range(-0.001L, 0.001L); y = rnd_range(-600, 600); break;
        default:
            if (rnd() % 3) x = rnd_range(-10, 10);
            else { do { rnd_ext(b); x = ld_of(b); } while (!isfinite(x) || pseudo_denormal(b)); }
            break;
        }
        xfctx c = { 0, 0 };
        xf X = xf_ld(x), r;
        __float128 q = x, w;
        switch (fn) {
        case F_LN:   r = sane_ln(&c, X);   w = logq(q); break;
        case F_LOG2: r = sane_log2(&c, X); w = log2q(q); break;
        case F_LN1:  r = sane_ln1(&c, X);  w = log1pq(q); break;
        case F_EXP:  r = sane_exp(&c, X);  w = expq(q); break;
        case F_EXP2: r = sane_exp2(&c, X); w = exp2q(q); break;
        case F_EXP1: r = sane_exp1(&c, X); w = expm1q(q); break;
        case F_SIN:  r = sane_sin(&c, X);  w = sinq(q); break;
        case F_COS:  r = sane_cos(&c, X);  w = cosq(q); break;
        case F_TAN:  r = sane_tan(&c, X);  w = tanq(q); break;
        case F_ATAN: r = sane_atan(&c, X); w = atanq(q); break;
        case F_POW:  r = sane_xpwry(&c, X, xf_ld(y)); w = powq(q, (__float128)y); break;
        case F_COMP: r = sane_compound(&c, X, xf_ld(y)); w = powq(1 + q, (__float128)y); break;
        default:     r = sane_annuity(&c, X, xf_ld(y)); w = -expm1q(-(__float128)y * log1pq(q)) / q; break;
        }
        long double u = ulps(ld_val(r), w);
        if (u > worst[fn]) worst[fn] = u;
        if (u > 0.5L) inexact_ulp[fn]++;
        CHECK(u <= 1, "%s(%.21Lg%s%.21Lg): %.21Lg, %Lg ulp off", name[fn], x, fn >= F_POW ? ", " : "",
              fn >= F_POW ? y : 0.0L, ld_val(r), u);
        count++;
    }
    printf("  elementary functions: %d values against libquadmath; worst error in units of the last place:\n   ", count);
    for (int f = 0; f < NF; f++)
        printf(" %s %.2Lf", name[f], worst[f]);
    printf("\n");
}
#endif

/* ---- FP68K and Elems68K on operands in bytes ---- */
static void ext_val(long double v, uint8_t b[10]) { xf_pack_ext(xf_ld(v), b); }

static void fp(struct sane_state *s, uint16_t op, void *a, void *b, void *d, struct sane_out *o)
{
    uint8_t *opd[3] = { a, b, d };
    int size[3];
    CHECK(sane_fp68k_operands(op, size) >= 1, "opword %04x is known", op);
    sane_fp68k(s, op, opd, o);
}

static void test_layer(void)
{
    struct sane_state s = { 0, 0 };
    struct sane_out o;
    uint8_t x[10], y[10];
    int size[3];
    CHECK(sane_fp68k_operands(0x0000, size) == 2 && size[0] == 10 && size[1] == 10, "FADDX operands");
    CHECK(sane_fp68k_operands(0x2804, size) == 2 && size[1] == 4, "FMULL operands");
    CHECK(sane_fp68k_operands(0x000b, size) == 3 && size[0] == SANE_DECIMAL_SIZE && size[2] == 4, "FX2DEC operands");
    CHECK(sane_fp68k_operands(0x0021, size) == -1 && sane_fp68k_operands(0x1813, size) == -1, "unknown opwords");
    CHECK(sane_elems68k_operands(0xc014, size) == 3 && sane_elems68k_operands(0x8010, size) == 2 &&
          size[1] == 2 && sane_elems68k_operands(0x0024, size) == -1, "Elems68K operands");

    /* x = 1; x += 2.5 (double); x /= 3 (integer) */
    ext_val(1, x);
    uint8_t d[8];
    xf_pack_dbl(xf_ld(2.5L), d);
    fp(&s, 0x0800, x, d, NULL, &o);
    uint8_t three[2] = { 0, 3 };
    fp(&s, 0x2006, x, three, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) == 3.5L / 3, "(1 + 2.5) / 3");
    CHECK(s.env == 0x1000, "inexact flag in the environment: %04x", s.env);

    /* rounding toward zero (to nearest, 1/3 rounds up), then double precision */
    s.env = 3 << 13;
    ext_val(1, x);
    fp(&s, 0x2006, x, three, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) < 1.0L / 3 && x[9] == 0xaa, "1/3 rounded toward zero");
    s.env = 1 << 5;
    ext_val(1, x);
    fp(&s, 0x2006, x, three, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) == (long double)(1.0 / 3), "1/3 in double precision");

    /* compares */
    s.env = 0;
    ext_val(1, x);
    ext_val(2, y);
    fp(&s, 0x0008, x, y, NULL, &o);
    CHECK(o.set_ccr && o.ccr == 0x19, "1 < 2: ccr %02x", o.ccr);
    fp(&s, 0x0008, y, x, NULL, &o);
    CHECK(o.ccr == 0, "2 > 1");
    fp(&s, 0x0008, x, x, NULL, &o);
    CHECK(o.ccr == 4, "1 = 1");
    xf_pack_ext(xf_nan(1), y);
    fp(&s, 0x0008, x, y, NULL, &o);
    CHECK(o.ccr == 2 && !s.env, "unordered, quietly");
    fp(&s, 0x000a, x, y, NULL, &o);
    CHECK(o.ccr == 2 && s.env == 0x0100, "unordered, signaling invalid");

    /* remainder and its quotient */
    s.env = 0;
    ext_val(-17, x);
    ext_val(5, y);
    fp(&s, 0x000c, x, y, NULL, &o);
    CHECK(o.set_d0 && (int16_t)o.d0 == -3 && ld_val(xf_unpack_ext(x)) == -2, "-17 rem 5 = -2, quotient -3 (%d)", (int16_t)o.d0);

    /* conversions */
    uint8_t i2[2], comp[8];
    ext_val(40000, x);
    fp(&s, 0x2010, i2, x, NULL, &o);
    CHECK(i2[0] == 0x80 && !i2[1] && (s.env & 0x0100), "40000 to integer: invalid");
    s.env = 0;
    xf_pack_ext(xf_inf(0), x);
    fp(&s, 0x3010, comp, x, NULL, &o);
    CHECK(comp[0] == 0x80 && !comp[7] && (s.env & 0x0100), "infinity to comp: comp's NaN");
    fp(&s, 0x300e, y, comp, NULL, &o);
    CHECK(xf_unpack_ext(y).cls == XF_NAN && xf_nan_code(xf_unpack_ext(y)) == NAN_COMP, "comp's NaN to extended: NaN(20)");

    /* classes */
    int16_t k;
    uint8_t kb[2];
    xf_pack_dbl(xf_ld(0x1p-1030L), d);
    fp(&s, 0x081c, kb, d, NULL, &o);
    k = (int16_t)(kb[0] << 8 | kb[1]);
    CHECK(k == 6, "a double denormal: class %d", k);
    xf_pack_ext(xf_inf(1), x);
    fp(&s, 0x001c, kb, x, NULL, &o);
    k = (int16_t)(kb[0] << 8 | kb[1]);
    CHECK(k == -3, "-infinity: class %d", k);

    /* next after */
    s.env = 0;
    xf_pack_dbl(xf_one(), d);
    uint8_t d2[8];
    xf_pack_dbl(xf_from_int(2), d2);
    fp(&s, 0x0813, d, d2, NULL, &o);
    CHECK(ld_val(xf_unpack_dbl(d)) == 1 + 0x1p-52L && !s.env, "next double after 1 toward 2");
    ext_val(1, x);
    ext_val(0, y);
    fp(&s, 0x0013, x, y, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) == 1 - 0x1p-64L, "next extended after 1 toward 0");
    uint8_t f0[4] = { 0 }, f1[4];
    xf_pack_sgl(xf_one(), f1);
    fp(&s, 0x1013, f0, f1, NULL, &o);
    CHECK(ld_val(xf_unpack_sgl(f0)) == 0x1p-149L && (s.env & 0x0200), "next single after 0: the least denormal, underflow");

    /* signs */
    ext_val(-2, x);
    fp(&s, 0x000f, x, NULL, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) == 2, "abs");
    fp(&s, 0x000d, x, NULL, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(x)) == -2, "neg");
    ext_val(5, y);
    fp(&s, 0x0011, x, y, NULL, &o);
    CHECK(ld_val(xf_unpack_ext(y)) == -5, "copy sign into the source");

    /* decimal */
    uint8_t dec[SANE_DECIMAL_SIZE], form[4] = { 0, 0, 0, 5 };
    ext_val(1.0L / 3, x);
    fp(&s, 0x000b, dec, x, form, &o);
    sane_decimal dd;
    sane_decimal_read(dec, &dd);
    CHECK(!strcmp(dd.sig, "33333") && dd.exp == -5 && !dd.sgn, "1/3 to 5 digits: %se%d", dd.sig, dd.exp);
    fp(&s, 0x0809, d, dec, NULL, &o);
    CHECK(ld_val(xf_unpack_dbl(d)) == (long double)0.33333, "0.33333 as a double");
    fp(&s, 0x3009, comp, dec, NULL, &o);
    CHECK(!memcmp(comp, "\0\0\0\0\0\0\0\0", 8), "0.33333 as comp: 0");

    /* environment calls */
    uint8_t env[2], saved[2];
    s.env = 0x2000 | 0x1000;                     /* upward, inexact */
    fp(&s, 0x0017, saved, NULL, NULL, &o);
    CHECK(saved[0] == 0x30 && !s.env, "procentry saves and clears");
    s.env = 0x0400;                              /* overflow during the procedure */
    fp(&s, 0x0019, saved, NULL, NULL, &o);
    CHECK(s.env == 0x3400, "procexit restores and raises: %04x", s.env);
    env[0] = 0; env[1] = 4;
    fp(&s, 0x001b, env, NULL, NULL, &o);
    CHECK(env[0] == 1, "test overflow: set");
    env[0] = 0; env[1] = 8;
    fp(&s, 0x001b, env, NULL, NULL, &o);
    CHECK(env[0] == 0, "test divbyzero: clear");
    env[0] = 0; env[1] = 8;
    fp(&s, 0x0015, env, NULL, NULL, &o);
    CHECK(s.env == 0x3c00, "setxcp divbyzero");
    fp(&s, 0x0003, env, NULL, NULL, &o);
    CHECK(env[0] == 0x3c && !env[1], "getenv");
    uint8_t hv[4] = { 0, 0, 0x12, 0x34 }, hv2[4];
    fp(&s, 0x0005, hv, NULL, NULL, &o);
    fp(&s, 0x0007, hv2, NULL, NULL, &o);
    CHECK(!memcmp(hv, hv2, 4), "halt vector kept");

    /* Elems68K */
    s.env = 0;
    ext_val(8, x);
    uint8_t *e1[3] = { x, NULL, NULL };
    sane_elems68k(&s, 0x0002, e1);
    CHECK(ld_val(xf_unpack_ext(x)) == 3 && !s.env, "log2 8 = 3");
    ext_val(2, x);
    uint8_t ip[2] = { 0xff, 0xfe };
    uint8_t *e2[3] = { x, ip, NULL };
    sane_elems68k(&s, 0x8010, e2);
    CHECK(ld_val(xf_unpack_ext(x)) == 0.25L, "2^-2 = 1/4");
    uint8_t rate[10], n[10];
    ext_val(0.5L, rate);
    ext_val(2, n);
    uint8_t *e3[3] = { x, rate, n };
    sane_elems68k(&s, 0xc014, e3);
    CHECK(ld_val(xf_unpack_ext(x)) == 2.25L, "compound(0.5, 2) = 2.25");
    s.env = 2 << 5;                               /* single precision */
    ext_val(2, x);
    sane_elems68k(&s, 0x0000, e1);
    CHECK(ld_val(xf_unpack_ext(x)) == (long double)logf(2), "ln 2 in single precision");
}

int main(void)
{
    test_fixed();
#if X87
    test_x87();
#else
    printf("  (not an x86 host: the x87 comparisons are skipped)\n");
#endif
    test_decimal_fixed();
    test_elem_fixed();
    test_layer();
#if X87
    test_dec2x();
    test_x2dec();
#ifdef HAVE_QUADMATH
    test_elem_quad();
#else
    printf("  (no libquadmath: the elementary functions are only spot-checked)\n");
#endif
#endif
    if (fails) {
        printf("sane: %d of %d checks failed\n", fails, checks);
        return 1;
    }
    printf("sane: all %d checks passed\n", checks);
    return 0;
}
