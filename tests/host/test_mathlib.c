/*
 * Host test for MathLib (src/ppc/mathlib.c): every function against the
 * host's C library, on special values and on random numbers across the
 * range. Exact functions must match bit for bit; the elementary ones
 * within two units in the last place of glibc's, which is itself up to
 * about 1.6 off in places (tanh near 1, sinh near 0.7: checked against
 * 50-digit arithmetic, MathLib's results there are the closer ones).
 *
 * The exception flags are compared too: all five for the exact functions,
 * invalid and division by zero for the others (glibc's inexact, overflow
 * and underflow for them follow its own rounding, a bit or two away), and
 * the exact functions again in each of the four rounding modes.
 */
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ppc/mathlib.h"
#include "sane/xf.h"

static int fails, checks;

static uint64_t bits(double d) { uint64_t b; memcpy(&b, &d, 8); return b; }
static double dbl(uint64_t b) { double d; memcpy(&d, &b, 8); return d; }

static int find(const char *name)
{
    for (int i = 0; i < mathlib_count; i++)
        if (!strcmp(mathlib_fns[i].name, name))
            return i;
    printf("FAIL no %s\n", name);
    exit(1);
}

/* units in the last place between two doubles (NaNs equal each other) */
static uint64_t ulps(uint64_t a, uint64_t b)
{
    if (isnan(dbl(a)) && isnan(dbl(b)))
        return 0;
    if (isnan(dbl(a)) || isnan(dbl(b)))
        return ~0ull;
    if ((a >> 63) != (b >> 63))
        return (a << 1 | b << 1) == 0 ? 0 : ~0ull;          /* +0 and -0 differ */
    return a > b ? a - b : b - a;
}

static void check(const char *name, double x, double y, uint64_t got, uint64_t want, uint64_t tol)
{
    checks++;
    if (ulps(got, want) > tol) {
        if (fails++ < 30)
            printf("FAIL %s(%.17g, %.17g) = %.17g, want %.17g\n", name, x, y, dbl(got), dbl(want));
    }
}

static double (*const d_d[])(double) = {
    sqrt, sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, asinh, acosh, atanh, exp, exp2, expm1,
    log, log2, log10, log1p, logb, fabs, floor, ceil, trunc, rint, nearbyint, round,
};
static const char *const d_d_names[] = {
    "sqrt", "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh",
    "exp", "exp2", "expm1", "log", "log2", "log10", "log1p", "logb", "fabs", "floor", "ceil", "trunc",
    "rint", "nearbyint", "round",
};
static double (*const d_dd[])(double, double) = { atan2, pow, fmod, remainder, copysign, fdim, fmax, fmin, hypot, nextafter };
static const char *const d_dd_names[] = { "atan2", "pow", "fmod", "remainder", "copysign", "fdim", "fmax", "fmin", "hypot",
                                          "nextafterd" };

/* the host's flags, as MathLib's (XF_...), after clearing them for a call */
static unsigned host_flags(void)
{
    int e = fetestexcept(FE_ALL_EXCEPT);
    return (e & FE_INVALID ? XF_INVALID : 0u) | (e & FE_DIVBYZERO ? XF_DIVBYZERO : 0u) |
           (e & FE_OVERFLOW ? XF_OVERFLOW : 0u) | (e & FE_UNDERFLOW ? XF_UNDERFLOW : 0u) |
           (e & FE_INEXACT ? XF_INEXACT : 0u);
}

static void check_flags(const char *name, double x, double y, unsigned got, unsigned want, unsigned mask)
{
    checks++;
    if ((got ^ want) & mask) {
        if (fails++ < 30)
            printf("FAIL %s(%.17g, %.17g) flags %02x, want %02x (compared: %02x)\n", name, x, y, got & mask,
                   want & mask, mask);
    }
}

static const int host_round[4] = { FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD };   /* by FPSCR RN */
enum { ALL_FLAGS = XF_INVALID | XF_DIVBYZERO | XF_OVERFLOW | XF_UNDERFLOW | XF_INEXACT,
       SURE_FLAGS = XF_INVALID | XF_DIVBYZERO };

static bool exact(const char *n)
{
    static const char *const e[] = { "sqrt", "fabs", "floor", "ceil", "trunc", "rint", "nearbyint", "round", "logb",
                                     "fmod", "remainder", "copysign", "fdim", "fmax", "fmin", "nextafterd", NULL };
    for (int i = 0; e[i]; i++)
        if (!strcmp(n, e[i]))
            return true;
    return false;
}

static double rnd(void)
{
    switch (rand() % 4) {
    case 0:                                                 /* anything */
        return dbl(((uint64_t)rand() << 34) ^ ((uint64_t)rand() << 4) ^ (uint64_t)rand());
    case 1:                                                 /* small numbers */
        return (rand() / (double)RAND_MAX - 0.5) * 20;
    case 2:                                                 /* near 0 and 1 */
        return (rand() % 2 ? 1 : 0) + (rand() / (double)RAND_MAX - 0.5) * 1e-6;
    default:                                                /* integers and halves */
        return (rand() % 200 - 100) / 2.0;
    }
}

int main(void)
{
    static const double special[] = { 0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, 3.0, -3.0, 1e-310, -1e-310, 1e308, -1e308,
                                      INFINITY, -INFINITY, NAN, 0.1, 10.0, 100.5, -2.5, 3.5, 1e-20, 710.0, -745.0 };
    int ns = (int)(sizeof special / sizeof special[0]);
    srand(9);
    for (unsigned f = 0; f < sizeof d_d / sizeof d_d[0]; f++) {
        int k = find(d_d_names[f]);
        uint64_t tol = exact(d_d_names[f]) ? 0 : 2;
        for (int i = 0; i < ns + 4000; i++) {
            double x = i < ns ? special[i] : rnd();
            struct mathlib_call c = { .x = bits(x) };
            mathlib_run(k, &c);
            feclearexcept(FE_ALL_EXCEPT);
            double want = d_d[f](x);
            unsigned wf = host_flags();
            check(d_d_names[f], x, 0, c.result, bits(want), tol);
            check_flags(d_d_names[f], x, 0, c.flags, wf, tol ? SURE_FLAGS : ALL_FLAGS);
            for (int r = 1; !tol && r < 4 && i % 4 == 0; r++) {     /* the other rounding modes */
                struct mathlib_call d = { .x = bits(x), .round = r };
                mathlib_run(k, &d);
                fesetround(host_round[r]);
                feclearexcept(FE_ALL_EXCEPT);
                want = d_d[f](x);
                wf = host_flags();
                fesetround(FE_TONEAREST);
                check(d_d_names[f], x, r, d.result, bits(want), 0);
                check_flags(d_d_names[f], x, r, d.flags, wf, ALL_FLAGS);
            }
        }
    }
    for (unsigned f = 0; f < sizeof d_dd / sizeof d_dd[0]; f++) {
        int k = find(d_dd_names[f]);
        uint64_t tol = exact(d_dd_names[f]) ? 0 : 2;
        for (int i = 0; i < ns * ns + 4000; i++) {
            double x = i < ns * ns ? special[i / ns] : rnd(), y = i < ns * ns ? special[i % ns] : rnd();
            /* fmax and fmin of a signalling NaN: C99 allows the number or a NaN */
            if (f == 6 || f == 7) {
                if ((isnan(x) && !(bits(x) & (1ull << 51))) || (isnan(y) && !(bits(y) & (1ull << 51))))
                    continue;
            }
            struct mathlib_call c = { .x = bits(x), .y = bits(y) };
            mathlib_run(k, &c);
            feclearexcept(FE_ALL_EXCEPT);
            double want = d_dd[f](x, y);
            unsigned wf = host_flags();
            check(d_dd_names[f], x, y, c.result, bits(want), tol);
            check_flags(d_dd_names[f], x, y, c.flags, wf, tol ? SURE_FLAGS : ALL_FLAGS);
            for (int r = 1; !tol && r < 4 && i % 4 == 0; r++) {
                struct mathlib_call d = { .x = bits(x), .y = bits(y), .round = r };
                mathlib_run(k, &d);
                fesetround(host_round[r]);
                feclearexcept(FE_ALL_EXCEPT);
                want = d_dd[f](x, y);
                wf = host_flags();
                fesetround(FE_TONEAREST);
                check(d_dd_names[f], x, y, d.result, bits(want), 0);
                check_flags(d_dd_names[f], x, y, d.flags, wf, ALL_FLAGS);
            }
        }
    }
    /* the others */
    int kl = find("ldexp"), kf = find("frexp"), km = find("modf"), kr = find("rinttol"), kt = find("roundtol");
    int kn = find("__isnand"), ki = find("__isfinited"), ko = find("__isnormald"), kg = find("__signbitd");
    for (int i = 0; i < ns + 3000; i++) {
        double x = i < ns ? special[i] : rnd();
        int n = rand() % 2200 - 1100;
        struct mathlib_call c = { .x = bits(x), .n = n };
        for (int r = 0; r < 4; r++) {                       /* ldexp: in each rounding mode */
            c.round = r;
            mathlib_run(kl, &c);
            fesetround(host_round[r]);
            feclearexcept(FE_ALL_EXCEPT);
            double want = ldexp(x, n);
            unsigned wf = host_flags();
            fesetround(FE_TONEAREST);
            check("ldexp", x, n, c.result, bits(want), 0);
            check_flags("ldexp", x, n, c.flags, wf, ALL_FLAGS);
        }
        c.round = 0;
        int e = 0;
        double m = frexp(x, &e);
        mathlib_run(kf, &c);
        check("frexp", x, 0, c.result, bits(m), 0);
        checks++;
        if (isfinite(x) && c.iresult != e && fails++ < 30)
            printf("FAIL frexp(%g) exponent %d, want %d\n", x, c.iresult, e);
        double ip;
        m = modf(x, &ip);
        mathlib_run(km, &c);
        check("modf", x, 0, c.result, bits(m), 0);
        check("modf int", x, 0, c.dout, bits(ip), 0);
        if (isfinite(x) && fabs(x) < 2e9) {
            mathlib_run(kr, &c);
            checks++;
            if (c.iresult != (int32_t)rint(x) && fails++ < 30)
                printf("FAIL rinttol(%g) = %d\n", x, c.iresult);
            mathlib_run(kt, &c);
            checks++;
            if (c.iresult != (int32_t)round(x) && fails++ < 30)
                printf("FAIL roundtol(%g) = %d\n", x, c.iresult);
        }
        int want[4] = { isnan(x) != 0, isfinite(x) != 0, isnormal(x) != 0, signbit(x) != 0 };
        int which[4] = { kn, ki, ko, kg };
        for (int j = 0; j < 4; j++) {
            mathlib_run(which[j], &c);
            checks++;
            if ((c.iresult != 0) != want[j] && fails++ < 30)
                printf("FAIL %s(%g) = %d\n", mathlib_fns[which[j]].name, x, c.iresult);
        }
    }
    /* a directed rounding mode reaches the result */
    /* (sqrt(2) to nearest is above the true value, so downward is one less) */
    struct mathlib_call c = { .x = bits(2.0), .round = 3 };
    mathlib_run(find("sqrt"), &c);
    checks++;
    if (c.result != bits(sqrt(2.0)) - 1 && fails++ < 30)
        printf("FAIL sqrt(2) rounded down\n");
    if (fails) {
        printf("mathlib: %d of %d checks failed\n", fails, checks);
        return 1;
    }
    printf("mathlib: all %d checks passed\n", checks);
    return 0;
}
