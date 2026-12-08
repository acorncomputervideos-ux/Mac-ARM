#pragma once
/*
 * SANE, the Standard Apple Numerics Environment - Ninefold's own
 * clean-room implementation, written from the Apple Numerics Manual's
 * description of the package (no Apple code). See docs/SANE.md.
 *
 *   xf.c     the arithmetic: IEEE 754 single, double and 80-bit extended,
 *            four rounding directions, rounding precision, five exceptions
 *   xdec.c   exact binary <-> decimal conversion, decimal strings
 *   xelem.c  the elementary functions (logarithms, exponentials,
 *            trigonometry, powers, financial functions, random numbers)
 *   sane.c   FP68K (_Pack4) and Elems68K (_Pack5) operations decoded from
 *            their opwords, on operands in big-endian bytes
 *
 * The 68k dispatcher (src/mac68k/dispatch.c) pops the operand addresses,
 * checks them and calls sane_fp68k / sane_elems68k.
 */
#include "sane/xf.h"

/* ---- decimal records ---- */
#define SANE_SIGDIGLEN 20               /* digits in a Decimal's sig */
#define SANE_MAXDIGITS 19               /* significant digits a conversion gives */
#define SANE_DECIMAL_SIZE 26            /* sgn (1), unused (1), exp (2), sig (1 + 20), unused (1) */

typedef struct {
    int sgn;                            /* 0 or 1 */
    int exp;                            /* value = sig * 10^exp */
    char sig[SANE_SIGDIGLEN + 1];       /* digits; "0"; "I" infinity; "N" + 4 hex digits a NaN; "?" */
} sane_decimal;

typedef struct {
    int style;                          /* 0: floating (digits = significant digits), 1: fixed (after the point) */
    int digits;
} sane_decform;

void sane_decimal_read(const uint8_t b[SANE_DECIMAL_SIZE], sane_decimal *d);
void sane_decimal_write(const sane_decimal *d, uint8_t b[SANE_DECIMAL_SIZE]);
void sane_decform_read(const uint8_t b[4], sane_decform *f);

/* decimal -> binary, correctly rounded into r */
xf sane_dec2x(xfctx *c, const sane_decimal *d, const struct xfrange *r);
/* binary -> decimal, correctly rounded in c's direction */
void sane_x2dec(xfctx *c, xf x, const sane_decform *f, sane_decimal *d);
/* Scan a decimal number in s[*index..len): *index moves past it;
 * *valid_prefix says whether all of the rest was (the start of) a number. */
void sane_str2dec(const uint8_t *s, int len, int *index, sane_decimal *d, bool *valid_prefix);
/* A decimal as text (at most 80 characters). */
void sane_dec2str(const sane_decform *f, const sane_decimal *d, char out[81]);

/* ---- elementary functions (xelem.c): results rounded to extended ---- */
xf sane_ln(xfctx *c, xf x);
xf sane_log2(xfctx *c, xf x);
xf sane_ln1(xfctx *c, xf x);           /* ln(1 + x) */
xf sane_log21(xfctx *c, xf x);         /* log2(1 + x) */
xf sane_exp(xfctx *c, xf x);
xf sane_exp2(xfctx *c, xf x);
xf sane_exp1(xfctx *c, xf x);          /* e^x - 1 */
xf sane_exp21(xfctx *c, xf x);         /* 2^x - 1 */
xf sane_xpwri(xfctx *c, xf x, int16_t i);
xf sane_xpwry(xfctx *c, xf x, xf y);
xf sane_compound(xfctx *c, xf r, xf n);   /* (1 + r)^n */
xf sane_annuity(xfctx *c, xf r, xf n);    /* (1 - (1 + r)^-n) / r */
xf sane_sin(xfctx *c, xf x);
xf sane_cos(xfctx *c, xf x);
xf sane_tan(xfctx *c, xf x);
xf sane_atan(xfctx *c, xf x);
xf sane_random(xfctx *c, xf x);           /* the next of Park and Miller's sequence */

/* Not SANE's: more functions the 68881 has (src/m68k/fpu.inc), in
 * xelem.c too, rounded to extended in c's direction. */
xf xf_asin(xfctx *c, xf x);
xf xf_acos(xfctx *c, xf x);
xf xf_atanh(xfctx *c, xf x);
xf xf_sinh(xfctx *c, xf x);
xf xf_cosh(xfctx *c, xf x);
xf xf_tanh(xfctx *c, xf x);
xf xf_exp10(xfctx *c, xf x);
xf xf_log10(xfctx *c, xf x);
enum { XF_C_PI, XF_C_E, XF_C_LN2, XF_C_LN10, XF_C_LOG2E, XF_C_LOG10E, XF_C_LOG10_2 };
xf xf_const(xfctx *c, int which);

/* ---- FP68K and Elems68K (sane.c) ---- */
/* SANE's environment word: rounding direction in bits 14-13, exception
 * flags in bits 12-8, rounding precision in bits 6-5, halt enables in
 * bits 4-0. */
struct sane_state {
    uint16_t env;
    uint32_t halt;                      /* the halt vector: kept, not called */
};

/* How many operand addresses an opword takes from the 68k stack (after
 * the opword: the first is popped first) and how many bytes each points
 * to; -1 if the opword isn't one Ninefold knows. */
int sane_fp68k_operands(uint16_t op, int size[3]);
int sane_elems68k_operands(uint16_t op, int size[3]);

struct sane_out {
    bool set_ccr;                       /* compares: the 68k condition codes */
    uint8_t ccr;
    bool set_d0;                        /* FOREM: the quotient's low bits */
    uint16_t d0;
};
/* opd[i]: the bytes the i-th popped address points to */
void sane_fp68k(struct sane_state *s, uint16_t op, uint8_t *opd[3], struct sane_out *out);
void sane_elems68k(struct sane_state *s, uint16_t op, uint8_t *opd[3]);
