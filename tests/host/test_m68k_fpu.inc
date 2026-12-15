/* Host test of the 68881/68882 coprocessor (src/m68k/fpu.inc), original
 * code, included by test_m68k.c. Hand-assembled instructions, with the
 * expected results worked out from Motorola's manuals; on an x86 host,
 * random arithmetic is compared bit for bit with the x87, whose 80-bit
 * format is the 68881's, and the transcendental instructions with the C
 * library's long double functions. */
#include <math.h>
#if defined(__x86_64__) || defined(__i386__)
#include <fenv.h>
#define X87 1
#else
#define X87 0
#endif

#define GEN(mode, reg) (0xF200 | (mode) << 3 | (reg))
#define CMD(cls, rx, ry, op) ((cls) << 13 | (rx) << 10 | (ry) << 7 | (op))

enum {
    T_N = 0x08000000, T_Z = 0x04000000, T_I = 0x02000000, T_NAN = 0x01000000,
    T_BSUN = 0x8000, T_SNAN = 0x4000, T_OPERR = 0x2000, T_OVFL = 0x1000, T_UNFL = 0x0800,
    T_DZ = 0x0400, T_INEX2 = 0x0200, T_INEX1 = 0x0100,
    T_AIOP = 0x80, T_AOVFL = 0x40, T_AUNFL = 0x20, T_ADZ = 0x10, T_AINEX = 0x08,
};

#define FLOAD(...) do { LOAD(M68K_68020, __VA_ARGS__); cpu.has_fpu = true; } while (0)

static void ld_be(long double v, uint8_t b[10])
{
    uint8_t p[16];
    memcpy(p, &v, 10);
    b[0] = p[9], b[1] = p[8];
    for (int i = 0; i < 8; i++)
        b[2 + i] = p[7 - i];
}

static long double be_ld(const uint8_t b[10])
{
    long double v = 0;
    uint8_t *p = (uint8_t *)&v;
    p[9] = b[0], p[8] = b[1];
    for (int i = 0; i < 8; i++)
        p[7 - i] = b[2 + i];
    return v;
}

static void fput(int i, long double v)
{
    uint8_t b[10];
    ld_be(v, b);
    cpu.fp[i] = xf_unpack_ext(b);
}

static void fbytes(int i, uint8_t b[10])
{
    xf_pack_ext(cpu.fp[i], b);
    if ((b[0] & 0x7f) == 0x7f && b[1] == 0xff)
        b[2] |= 0x80;                   /* the x87 wants the integer bit of infinities and NaNs */
}

static long double fget(int i)
{
    uint8_t b[10];
    fbytes(i, b);
    return be_ld(b);
}

static bool same_ld(long double a, long double b)
{
    if (isnan(a) || isnan(b))
        return isnan(a) && isnan(b);
    return !memcmp(&a, &b, 10);
}

static void steps(int n)
{
    for (int i = 0; i < n; i++)
        CHECK(m68k_step(&cpu) == 0);
}

static void put_mem(uint32_t a, const uint8_t *b, int n)
{
    for (int i = 0; i < n; i++)
        mem[a + (uint32_t)i] = b[i];
}

/* units in the last place between two finite long doubles */
static long double ulps(long double got, long double want)
{
    if (got == want)
        return 0;
    int e;
    frexpl(want, &e);
    return fabsl(got - want) / ldexpl(1.0L, e - 64);
}

static void fpu_hand_tests(void)
{
    uint8_t b[16];

    /* no coprocessor: line F; nor on a 68000 */
    LOAD(M68K_68020, GEN(7, 4), CMD(2, 0, 0, 0), 0, 3);
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    LOAD(M68K_68000, GEN(7, 4), CMD(2, 0, 0, 0), 0, 3);
    cpu.has_fpu = true;
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    /* registers start as NaNs; FPCR, FPSR, FPIAR as zeros */
    FLOAD(0x4e71);
    CHECK(isnan(fget(0)) && isnan(fget(7)) && !cpu.fpcr && !cpu.fpsr && !cpu.fpiar);
    /* an opmode the 68881 doesn't have, and a coprocessor ID that isn't 1 */
    FLOAD(GEN(0, 0), CMD(0, 0, 0, 0x40));
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
    FLOAD(0xF400, 0x0000);
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);

    /* fmove.l #3,fp0; fmove.w #-2,fp1; fadd.x fp1,fp0; fmove.l fp0,d2 */
    FLOAD(GEN(7, 4), CMD(2, 0, 0, 0), 0, 3,
          GEN(7, 4), CMD(2, 4, 1, 0), 0xfffe,
          GEN(0, 0), CMD(0, 1, 0, 0x22),
          GEN(0, 2), CMD(3, 0, 0, 0));
    steps(4);
    CHECK(fget(0) == 1.0L && fget(1) == -2.0L && cpu.d[2] == 1);
    CHECK(cpu.fpiar == CODE + 18 && cpu.pc == CODE + 22);
    CHECK((cpu.fpsr & 0xff000000) == 0);
    /* fmove.b d3,fp2 (the low byte, signed) */
    FLOAD(GEN(0, 3), CMD(2, 6, 2, 0));
    cpu.d[3] = 0x123456f0;
    steps(1);
    CHECK(fget(2) == -16.0L && (cpu.fpsr & T_N));

    /* fmove.d (a0),fp2; fmul.s #2.5,fp2; fmove.s fp2,(a0)+; fmove.x fp2,(a1) */
    FLOAD(0x207c, 0x0000, 0x2000, 0x227c, 0x0000, 0x2100,
          GEN(2, 0), CMD(2, 5, 2, 0),
          GEN(7, 4), CMD(2, 1, 2, 0x23), 0x4020, 0x0000,
          GEN(3, 0), CMD(3, 1, 2, 0),
          GEN(2, 1), CMD(3, 2, 2, 0));
    {
        double d = 0.1;
        uint8_t le[8];
        memcpy(le, &d, 8);
        for (int i = 0; i < 8; i++)
            b[i] = le[7 - i];
        put_mem(0x2000, b, 8);
    }
    steps(6);
    long double want = (long double)0.1 * 2.5L;
    CHECK(same_ld(fget(2), want) && (cpu.fpsr & T_AINEX));      /* the last FMOVE was exact: INEX2 clear again */
    {
        float f = (float)want, g;
        uint8_t le[4] = { mem[0x2003], mem[0x2002], mem[0x2001], mem[0x2000] };
        memcpy(&g, le, 4);
        CHECK(f == g && cpu.a[0] == 0x2004);
        uint8_t x[10];
        ld_be(want, x);
        CHECK(!memcmp(mem + 0x2100, x, 2) && !mem[0x2102] && !mem[0x2103] && !memcmp(mem + 0x2104, x + 2, 8));
    }

    /* FMOVECR: pi, 10^2, 10^4096, ln 2 */
    FLOAD(GEN(0, 0), CMD(2, 7, 3, 0x00), GEN(0, 0), CMD(2, 7, 4, 0x34),
          GEN(0, 0), CMD(2, 7, 5, 0x3f), GEN(0, 0), CMD(2, 7, 6, 0x30));
    steps(4);
    fbytes(3, b);
    static const uint8_t pi[10] = { 0x40, 0x00, 0xc9, 0x0f, 0xda, 0xa2, 0x21, 0x68, 0xc2, 0x35 };
    CHECK(!memcmp(b, pi, 10));
    CHECK(fget(4) == 100.0L && same_ld(fget(5), 1e4096L) && same_ld(fget(6), 0.693147180559945309417232121458176568L));

    /* fcmp fp1,fp0 (1 against -2); fbogt +4; moveq #1,d3; moveq #2,d3 */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x38), 0xF282, 0x0004, 0x7601, 0x7602);
    fput(0, 1), fput(1, -2);
    steps(3);
    CHECK(cpu.d[3] == 2 && fget(0) == 1.0L && !(cpu.fpsr & (T_N | T_Z | T_NAN)));
    /* the same with fbeq: not taken */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x38), 0xF281, 0x0004, 0x7601, 0x7602);
    fput(0, 1), fput(1, -2);
    steps(3);
    CHECK(cpu.d[3] == 1);
    /* fbra.l: a 32-bit displacement from the extension word */
    FLOAD(0xF2CF, 0x0000, 0x0006, 0x7601, 0x7602);
    steps(2);
    CHECK(cpu.d[3] == 2);
    /* fcmp of equal numbers: Z; -0 against +0: Z and N */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x38));
    fput(0, -0.0L), fput(1, 0.0L);
    steps(1);
    CHECK((cpu.fpsr & (T_N | T_Z)) == (T_N | T_Z));
    /* fsolt d4 (false), fsogt d5 (true), fsne (a0) */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x38), 0xF244, 0x0004, 0xF245, 0x0002,
          0x207c, 0x0000, 0x2000, 0xF250, 0x000e);
    fput(0, 1), fput(1, -2);
    cpu.d[4] = 0x111111ff, cpu.d[5] = 0x22222200;
    steps(5);
    CHECK(cpu.d[4] == 0x11111100 && cpu.d[5] == 0x222222ff && mem[0x2000] == 0xff);

    /* fdbf d0 around addq.l #1,d1, starting with d0 = 2: three times round */
    FLOAD(0x7002, 0x5281, 0xF248, 0x0000, 0xfffa, 0x4e71);
    steps(7);
    CHECK(cpu.d[1] == 3 && (cpu.d[0] & 0xffff) == 0xffff && cpu.pc == CODE + 10);

    /* NaN: ftst sets NAN; the signalling fsgt sets BSUN (and IOP), quiet fsogt doesn't */
    FLOAD(GEN(0, 0), CMD(0, 0, 0, 0x3a), 0xF240, 0x0002, 0xF241, 0x0012, 0xF288, 0x0004, 0x7601, 0x7602);
    fput(0, NAN);
    steps(5);
    CHECK((cpu.fpsr & T_NAN) && (cpu.fpsr & T_BSUN) && (cpu.fpsr & T_AIOP));
    CHECK(!(cpu.d[0] & 0xff) && !(cpu.d[1] & 0xff) && cpu.d[3] == 2);   /* fbun taken */
    /* a signalling NaN: SNAN, and the result is quiet */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x22));
    fput(0, 1);
    {
        uint8_t s[10] = { 0x7f, 0xff, 0x80, 0x01 };
        cpu.fp[1] = xf_unpack_ext(s);
    }
    steps(1);
    fbytes(0, b);
    CHECK((cpu.fpsr & T_SNAN) && (cpu.fpsr & T_AIOP) && (b[2] & 0x40) && b[3] == 0x01);
    /* an invalid operation gives the default NaN: 0/0 */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x20));
    fput(0, 0), fput(1, 0);
    steps(1);
    fbytes(0, b);
    static const uint8_t dnan[10] = { 0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    CHECK(!memcmp(b, dnan, 10) && (cpu.fpsr & T_OPERR) && (cpu.fpsr & T_NAN));
    /* 1/0: DZ and infinity */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x20));
    fput(0, 1), fput(1, -0.0L);
    steps(1);
    CHECK(fget(0) == -INFINITY && (cpu.fpsr & (T_DZ | T_ADZ | T_I | T_N)) == (T_DZ | T_ADZ | T_I | T_N));

    /* fmovem fp0-fp2,-(a7); fmovem (a7)+,fp4-fp6 */
    FLOAD(GEN(4, 7), CMD(7, 0, 0, 0x07), GEN(3, 7), 0xC000 | 0x1000 | 0x0e);
    fput(0, 1), fput(1, -2.5L), fput(2, 1e300L);
    steps(1);
    CHECK(cpu.a[7] == 0x4000 - 36);
    static const uint8_t one[12] = { 0x3f, 0xff, 0, 0, 0x80 };
    CHECK(!memcmp(mem + 0x4000 - 36, one, 12));
    steps(1);
    CHECK(cpu.a[7] == 0x4000 && fget(4) == 1.0L && fget(5) == -2.5L && fget(6) == 1e300L);
    /* the dynamic list: fmovem d1,(a0) with d1 = $81 (FP0 and FP7) */
    FLOAD(0x207c, 0x0000, 0x2000, GEN(2, 0), 0xE000 | 0x1800 | 0x10);
    cpu.d[1] = 0x81;
    fput(0, 3), fput(7, 4);
    steps(2);
    CHECK(mem[0x2000] == 0x40 && mem[0x2001] == 0x00 && mem[0x2004] == 0xc0 &&
          mem[0x200c] == 0x40 && mem[0x200d] == 0x01 && mem[0x2010] == 0x80);

    /* control registers: fmove.l #$30,fpcr (round toward +inf); 1/3; fmove fpsr,d1; fmove fpcr,d2 */
    FLOAD(GEN(7, 4), 0x9000, 0x0000, 0x0030,
          GEN(7, 4), CMD(2, 0, 0, 0), 0, 1,
          GEN(7, 4), CMD(2, 0, 0, 0x20), 0, 3,
          GEN(0, 1), 0xA800, GEN(0, 2), 0xB000, GEN(1, 3), 0xA400);
    steps(6);
#if X87
    fesetround(FE_UPWARD);
    volatile long double three = 3;
    long double third = 1.0L / three;
    fesetround(FE_TONEAREST);
    CHECK(same_ld(fget(0), third));
#endif
    CHECK(fget(0) > 0.3333333333333333333L && (cpu.d[1] & (T_INEX2 | T_AINEX)) == (T_INEX2 | T_AINEX));
    CHECK(cpu.d[2] == 0x30 && cpu.a[3] == CODE + 16);
    /* FPCR keeps only its bits; fmovem fpcr/fpsr to memory and back */
    FLOAD(0x207c, 0x0000, 0x2000, GEN(7, 4), 0x9000, 0xffff, 0xffff,
          GEN(2, 0), 0xB800, GEN(7, 4), 0x9000, 0, 0, GEN(2, 0), 0x9800);
    steps(3);
    CHECK(cpu.fpcr == 0xfff0 && r32(0, 0x2000) == 0xfff0 && r32(0, 0x2004) == cpu.fpsr);
    steps(2);
    CHECK(cpu.fpcr == 0xfff0);
    /* single precision: 1/3 rounded to 24 bits */
    FLOAD(GEN(7, 4), 0x9000, 0x0000, 0x0040,
          GEN(7, 4), CMD(2, 0, 0, 0), 0, 1,
          GEN(7, 4), CMD(2, 0, 0, 0x20), 0, 3);
    steps(3);
    CHECK(fget(0) == (long double)(1.0f / 3.0f));

    /* FINT in each direction, FINTRZ */
    for (int m = 0; m < 4; m++) {
        static const long double want_int[4] = { 2, -2, 2, 3 };   /* RN 2.5, RZ -2.5, RM 2.5, RP 2.5 */
        static const long double arg[4] = { 2.5L, -2.5L, 2.5L, 2.5L };
        FLOAD(GEN(0, 0), CMD(0, 0, 2, 0x01), GEN(0, 0), CMD(0, 0, 1, 0x03));
        cpu.fpcr = (uint32_t)m << 4;
        fput(0, arg[m]);
        steps(2);
        CHECK(fget(2) == want_int[m] && fabsl(fget(1)) == 2.0L);
    }

    /* FMOD and FREM, with the quotient byte */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x25));
    fput(0, 7), fput(1, 2);
    steps(1);
    CHECK(fget(0) == -1.0L && ((cpu.fpsr >> 16) & 0xff) == 4);
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x21));
    fput(0, 7), fput(1, 2);
    steps(1);
    CHECK(fget(0) == 1.0L && ((cpu.fpsr >> 16) & 0xff) == 3);
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x21));
    fput(0, -7), fput(1, 2);
    steps(1);
    CHECK(fget(0) == -1.0L && ((cpu.fpsr >> 16) & 0xff) == 0x83);
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x21));
    fput(0, 5.5L), fput(1, -2);
    steps(1);
    CHECK(fget(0) == 1.5L && ((cpu.fpsr >> 16) & 0xff) == 0x82);

    /* FGETEXP, FGETMAN, FSCALE, FABS, FNEG, FSQRT, FSGLMUL */
    FLOAD(GEN(0, 0), CMD(0, 0, 1, 0x1e), GEN(0, 0), CMD(0, 0, 2, 0x1f),
          GEN(7, 4), CMD(2, 0, 3, 0x26), 0, 4,
          GEN(0, 0), CMD(0, 0, 4, 0x1a), GEN(0, 0), CMD(0, 4, 5, 0x18), GEN(0, 0), CMD(0, 0, 6, 0x04));
    fput(0, 12), fput(3, 1.5L);
    steps(6);
    CHECK(fget(1) == 3.0L && fget(2) == 1.5L && fget(3) == 24.0L && fget(4) == -12.0L && fget(5) == 12.0L);
    CHECK(same_ld(fget(6), sqrtl(12.0L)));
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x27));
    fput(0, 1.0L + 0x1p-30L), fput(1, 1.0L + 0x1p-30L);
    steps(1);
    CHECK(fget(0) == 1.0L);                                 /* the product rounded to 24 bits */

    /* FSINCOS fp0,fp2:fp3 (cosine to fp2, sine to fp3) */
    FLOAD(GEN(0, 0), CMD(0, 0, 3, 0x32));
    fput(0, 0.5L);
    steps(1);
    CHECK(ulps(fget(3), sinl(0.5L)) <= 1 && ulps(fget(2), cosl(0.5L)) <= 1);

    /* conversions out: overflow of an integer (OPERR, the largest), rounding to nearest */
    FLOAD(GEN(0, 0), CMD(3, 0, 0, 0), GEN(0, 1), CMD(3, 6, 1, 0), GEN(0, 2), CMD(3, 4, 2, 0));
    fput(0, 1e10L), fput(1, 2.5L), fput(2, -3.5L);
    cpu.d[1] = 0x12345600, cpu.d[2] = 0x12340000;
    steps(1);
    CHECK(cpu.d[0] == 0x7fffffff && (cpu.fpsr & T_OPERR) && (cpu.fpsr & T_AIOP));
    steps(2);
    CHECK(cpu.d[1] == 0x12345602 && cpu.d[2] == 0x1234fffc);
    /* fmove.d fp0,-(a7) */
    FLOAD(GEN(4, 7), CMD(3, 5, 0, 0));
    fput(0, 0.1L);
    steps(1);
    {
        double d = (double)0.1L, g;
        uint8_t le[8];
        for (int i = 0; i < 8; i++)
            le[i] = mem[0x4000 - 1 - i];
        memcpy(&g, le, 8);
        CHECK(cpu.a[7] == 0x4000 - 8 && g == d && (cpu.fpsr & T_INEX2));
    }

    /* packed decimal in: +1.2345E+3 */
    static const uint8_t p1[12] = { 0x00, 0x03, 0x00, 0x01, 0x23, 0x45 };
    FLOAD(0x207c, 0x0000, 0x2000, GEN(2, 0), CMD(2, 3, 0, 0));
    put_mem(0x2000, p1, 12);
    steps(2);
    CHECK(fget(0) == 1234.5L && !(cpu.fpsr & (T_INEX1 | T_INEX2)));
    /* -1.0E-1 rounded: INEX1 */
    static const uint8_t p2[12] = { 0xc0, 0x01, 0x00, 0x01 };
    FLOAD(0x207c, 0x0000, 0x2000, GEN(2, 0), CMD(2, 3, 0, 0));
    put_mem(0x2000, p2, 12);
    steps(2);
    CHECK(same_ld(fget(0), -0.1L) && (cpu.fpsr & T_INEX1) && (cpu.fpsr & T_AINEX));
    /* packed out with k = 5 and k = -2, and the dynamic k-factor in d1 */
    FLOAD(0x207c, 0x0000, 0x2000, GEN(2, 0), CMD(3, 3, 0, 5));
    fput(0, 1234.5L);
    steps(2);
    CHECK(!memcmp(mem + 0x2000, p1, 12));
    FLOAD(0x207c, 0x0000, 0x2000, GEN(2, 0), CMD(3, 7, 0, 0x10));
    fput(0, 0.125L);
    cpu.d[1] = 0x7e;                                        /* k = -2 */
    steps(2);
    static const uint8_t p3[12] = { 0x40, 0x01, 0x00, 0x01, 0x20 };
    CHECK(!memcmp(mem + 0x2000, p3, 12));

    /* FSAVE -(a7) writes a null frame; FRESTORE (a7)+ of one resets the registers */
    FLOAD(0xF327, 0xF35F);
    fput(0, 1);
    cpu.fpcr = 0x10;
    steps(1);
    CHECK(cpu.a[7] == 0x4000 - 4 && r32(0, 0x4000 - 4) == 0);
    steps(1);
    CHECK(cpu.a[7] == 0x4000 && isnan(fget(0)) && !cpu.fpcr);

    /* FTRAPF.W: no trap; FTRAPT: TRAPV's vector */
    FLOAD(0xF27A, 0x0000, 0x1234, 0xF27C, 0x000f);
    steps(1);
    CHECK(cpu.pc == CODE + 6);
    CHECK(m68k_step(&cpu) == M68K_VEC_TRAPV);

    /* transcendental instructions against the C library */
    static const struct { int op; long double (*f)(long double); } tr[] = {
        { 0x02, sinhl }, { 0x06, log1pl }, { 0x08, expm1l }, { 0x09, tanhl }, { 0x0a, atanl },
        { 0x0c, asinl }, { 0x0d, atanhl }, { 0x0e, sinl }, { 0x0f, tanl }, { 0x10, expl },
        { 0x11, exp2l }, { 0x12, exp10l }, { 0x14, logl }, { 0x15, log10l }, { 0x16, log2l },
        { 0x19, coshl }, { 0x1c, acosl }, { 0x1d, cosl },
    };
    static const long double args[] = { 0.3L, 0.7L, -0.45L, 0.0078125L, 0.999L };
    for (size_t t = 0; t < sizeof tr / sizeof tr[0]; t++)
        for (size_t a = 0; a < sizeof args / sizeof args[0]; a++) {
            FLOAD(GEN(0, 0), 0);
            mem[CODE + 3] = (uint8_t)(CMD(0, 0, 1, tr[t].op));
            mem[CODE + 2] = (uint8_t)(CMD(0, 0, 1, tr[t].op) >> 8);
            fput(0, args[a]);
            steps(1);
            long double got = fget(1), ref = tr[t].f(args[a]);
            if (!(isnan(ref) ? isnan(got) : ulps(got, ref) <= 2)) {
                printf("  FAIL opmode $%02x of %Lg: %.21Lg, libm %.21Lg\n", tr[t].op, args[a], got, ref);
                fails++;
            }
        }
    /* exact cases: 10^3, log10(1000), log2(8), e^0 */
    FLOAD(GEN(7, 4), CMD(2, 0, 0, 0x12), 0, 3, GEN(7, 4), CMD(2, 0, 1, 0x15), 0, 1000,
          GEN(7, 4), CMD(2, 0, 2, 0x16), 0, 8, GEN(7, 4), CMD(2, 0, 3, 0x10), 0, 0);
    steps(4);
    CHECK(fget(0) == 1000.0L && fget(1) == 3.0L && fget(2) == 3.0L && fget(3) == 1.0L && !(cpu.fpsr & T_INEX2));
    /* log of a negative number: OPERR, NaN; log of zero: DZ, -infinity */
    FLOAD(GEN(7, 4), CMD(2, 0, 0, 0x14), 0xffff, 0xffff, GEN(7, 4), CMD(2, 0, 1, 0x14), 0, 0);
    steps(1);
    CHECK(isnan(fget(0)) && (cpu.fpsr & T_OPERR));
    steps(1);
    CHECK(fget(1) == -INFINITY && (cpu.fpsr & T_DZ));
}

#if X87
static uint64_t frng = 0x9e3779b97f4a7c15ull;
static uint64_t frnd(void)
{
    frng ^= frng << 13, frng ^= frng >> 7, frng ^= frng << 17;
    return frng;
}

static long double random_ld(void)
{
    uint8_t b[10];
    uint64_t m = frnd();
    int k = (int)(frnd() % 16), e;
    if (k < 9) e = 0x3fff + (int)(frnd() % 80) - 40;
    else if (k < 11) e = (int)(frnd() % 70);
    else if (k < 13) e = 0x7ffe - (int)(frnd() % 70);
    else if (k == 13) e = 0;
    else if (k == 14) e = 0x3fff;
    else e = 0x7fff;
    if (k == 14)
        m &= 0xffffffffff000000ull;                 /* few bits: exact results */
    if (e == 0) m &= ~(1ull << 63);
    else m |= 1ull << 63;
    if (k == 13 && frnd() % 2) m = 0;
    if (e == 0x7fff && frnd() % 2) m = 1ull << 63;  /* infinity */
    b[0] = (uint8_t)((frnd() & 1) << 7 | e >> 8), b[1] = (uint8_t)e;
    for (int i = 0; i < 8; i++)
        b[2 + i] = (uint8_t)(m >> (56 - 8 * i));
    return be_ld(b);
}

static void x87_pc(int bits)
{
    unsigned short cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    cw = (unsigned short)((cw & ~0x300) | (bits == 24 ? 0x000 : bits == 53 ? 0x200 : 0x300));
    __asm__ volatile("fldcw %0" : : "m"(cw));
}

/* FADD, FSUB, FMUL, FDIV, FSQRT FPm,FPn in each rounding mode and precision, against the x87 */
static void fpu_random_tests(void)
{
    static const int ops[5] = { 0x22, 0x28, 0x23, 0x20, 0x04 };
    static const int fe[4] = { FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD };   /* RN RZ RM RP */
    static const int pc[3] = { 64, 24, 53 };
    int n = 0, bad = 0;
    FLOAD(GEN(0, 0), 0);
    for (int it = 0; it < 40000; it++) {
        int o = (int)(frnd() % 5), rm = (int)(frnd() % 4), p = (int)(frnd() % 3);
        long double a = random_ld(), bb = random_ld();
        if (o == 4 && frnd() % 2)
            bb = fabsl(bb);
        mem[CODE + 2] = (uint8_t)(CMD(0, 1, 0, ops[o]) >> 8), mem[CODE + 3] = (uint8_t)ops[o];
        cpu.pc = CODE;
        cpu.fpcr = (uint32_t)(rm << 4 | p << 6);
        cpu.fpsr = 0;
        fput(0, a), fput(1, bb);
        if (m68k_step(&cpu) != 0) { bad++; continue; }
        long double got = fget(0), want;
        volatile long double va = a, vb = bb;
        feclearexcept(FE_ALL_EXCEPT);
        fesetround(fe[rm]);
        x87_pc(pc[p]);
        switch (o) {
        case 0: want = va + vb; break;
        case 1: want = va - vb; break;
        case 2: want = va * vb; break;
        case 3: want = va / vb; break;
        default: want = sqrtl(vb); break;
        }
        bool inv = fetestexcept(FE_INVALID), dz = fetestexcept(FE_DIVBYZERO);
        bool ov = fetestexcept(FE_OVERFLOW), ix = fetestexcept(FE_INEXACT);
        x87_pc(64);
        fesetround(FE_TONEAREST);
        n++;
        bool flags_ok = (!!(cpu.fpsr & T_OPERR) == inv) && !!(cpu.fpsr & T_DZ) == dz &&
                        !!(cpu.fpsr & T_OVFL) == ov && !!(cpu.fpsr & T_INEX2) == ix;
        if ((o != 4 && isnan(a)) || isnan(bb))
            flags_ok = isnan(got);                  /* NaN operands: only propagation (the x87 signals on its own terms) */
        if (!same_ld(got, want) || !flags_ok) {
            if (bad++ < 10)
                printf("  FAIL op $%02x rm %d prec %d: %La, %La -> %La (fpsr %08x), x87 %La%s%s%s%s\n", ops[o], rm,
                       pc[p], a, bb, got, cpu.fpsr, want, inv ? " inv" : "", dz ? " dz" : "", ov ? " ov" : "",
                       ix ? " ix" : "");
        }
    }
    if (bad)
        fails++;
    printf("fpu: %d random operations against the x87, %d different\n", n, bad);
}
#endif

/* The 68040's FSxxx and FDxxx: rounded to single or double whatever the
 * FPCR's precision, against the x87 at that precision */
static void fpu_040_random_tests(void)
{
    static const int ops[8] = { 0x22, 0x28, 0x23, 0x20, 0x04, 0x00, 0x18, 0x1a };
    static const int fe[4] = { FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD };
    int n = 0, bad = 0;
    LOAD(M68K_68040, GEN(0, 0), 0);
    cpu.has_fpu = true;
    for (int it = 0; it < 30000; it++) {
        int o = (int)(frnd() % 8), rm = (int)(frnd() % 4), dbl = (int)(frnd() % 2);
        int opm = 0x40 | (dbl ? 4 : 0) | (ops[o] == 0x04 ? 1 : ops[o]);
        long double a = random_ld(), bb = random_ld();
        if (o == 4 && frnd() % 2)
            bb = fabsl(bb);
        uint16_t cmd = (uint16_t)CMD(0, 1, 0, opm);
        mem[CODE + 2] = (uint8_t)(cmd >> 8), mem[CODE + 3] = (uint8_t)cmd;
        cpu.pc = CODE;
        cpu.fpcr = (uint32_t)(rm << 4 | (int)(frnd() % 3) << 6);    /* its precision is ignored */
        cpu.fpsr = 0;
        fput(0, a), fput(1, bb);
        if (m68k_step(&cpu) != 0) { bad++; continue; }
        long double got = fget(0), want;
        volatile long double va = a, vb = bb, zero = 0;
        feclearexcept(FE_ALL_EXCEPT);
        fesetround(fe[rm]);
        x87_pc(dbl ? 53 : 24);
        switch (o) {
        case 0: want = va + vb; break;
        case 1: want = va - vb; break;
        case 2: want = va * vb; break;
        case 3: want = va / vb; break;
        case 4: want = sqrtl(vb); break;
        case 5: want = vb + zero; break;            /* a rounding move: the x87 rounds an addition of zero */
        case 6: want = fabsl(vb) + zero; break;
        default: want = -vb + zero; break;
        }
        bool inv = fetestexcept(FE_INVALID), dz = fetestexcept(FE_DIVBYZERO);
        bool ov = fetestexcept(FE_OVERFLOW), ix = fetestexcept(FE_INEXACT);
        x87_pc(64);
        fesetround(FE_TONEAREST);
        n++;
        if (o >= 5 && vb == 0)
            want = o == 7 ? -vb : o == 6 ? fabsl(vb) : vb;  /* a zero keeps its sign, as an addition of +0 may not */
        bool flags_ok = (!!(cpu.fpsr & T_OPERR) == inv) && !!(cpu.fpsr & T_DZ) == dz &&
                        !!(cpu.fpsr & T_OVFL) == ov && !!(cpu.fpsr & T_INEX2) == ix;
        if (o >= 5)
            flags_ok = true;                        /* the x87's addition may signal differently for denormals */
        if ((o < 4 && isnan(a)) || isnan(bb))
            flags_ok = isnan(got);
        if (!same_ld(got, want) || !flags_ok) {
            if (bad++ < 10)
                printf("  FAIL 040 op $%02x rm %d: %La, %La -> %La (fpsr %08x), x87 %La\n", opm, rm, a, bb, got,
                       cpu.fpsr, want);
        }
    }
    if (bad)
        fails++;
    printf("fpu: %d random 68040 FSxxx/FDxxx operations against the x87, %d different\n", n, bad);
}

static void fpu_tests(void)
{
    fpu_hand_tests();
    /* the 68040's opmodes are line F on a 68881/68882 */
    FLOAD(GEN(0, 0), CMD(0, 1, 0, 0x62));
    CHECK(m68k_step(&cpu) == M68K_VEC_LINE_F);
#if X87
    fpu_random_tests();
    fpu_040_random_tests();
#endif
}
