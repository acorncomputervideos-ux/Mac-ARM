#pragma once
/*
 * MathLib for PowerPC applications (milestone 9f; docs/PPC.md): Ninefold's
 * own implementation of the C math functions classic PowerPC programs
 * import from the shared library called "MathLib". Original code, on
 * Ninefold's software floating point (src/sane), since the kernel has no
 * floating-point registers. No Apple code.
 *
 * Doubles go in and out as their IEEE bits. The caller (powerpc.inc) takes
 * the arguments from the PowerPC registers and puts the result back.
 */
#include <stdbool.h>
#include <stdint.h>

/* How a function is called (the PowerPC registers it uses). */
enum mathlib_sig {
    ML_D_D,         /* double f(double): f1 -> f1 */
    ML_D_DD,        /* double f(double, double): f1, f2 -> f1 */
    ML_D_DI,        /* double f(double, long): f1, r5 -> f1 */
    ML_D_DPI,       /* double f(double, int *): f1, r5 -> f1, *r5 */
    ML_D_DPD,       /* double f(double, double *): f1, r5 -> f1, *r5 */
    ML_I_D,         /* long f(double): f1 -> r3 */
};

struct mathlib_fn {
    const char *name;
    uint8_t sig;
};
extern const struct mathlib_fn mathlib_fns[];
extern const int mathlib_count;

struct mathlib_call {
    uint64_t x, y;          /* the double arguments */
    int32_t n;              /* the integer argument (ML_D_DI) */
    int round;              /* the rounding direction: 0 nearest, 1 toward zero, 2 up, 3 down (FPSCR RN) */
    uint64_t result;        /* the double result */
    int32_t iresult;        /* the integer result (ML_I_D), or what goes in *int (ML_D_DPI) */
    uint64_t dout;          /* what goes in *double (ML_D_DPD) */
    unsigned flags;         /* exceptions raised: XF_INVALID ... XF_INEXACT (src/sane/xf.h) */
};

/* Run function number `fn` (an index into mathlib_fns). */
void mathlib_run(int fn, struct mathlib_call *c);
