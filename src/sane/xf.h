#pragma once
/*
 * xf: Ninefold's own software floating point for SANE (original code).
 *
 * A number is kept unpacked, with a 128-bit significand, and every result
 * is rounded once into the precision and exponent range asked for: the
 * IEEE 754 single, double and 80-bit extended formats SANE uses, or the
 * 120-bit working precision the elementary functions compute in. Rounding
 * follows the four IEEE directions; exceptions accumulate in the context
 * as SANE's five flags. Integer arithmetic only: the kernel is built
 * without floating-point registers, and the host tests check it against
 * the x87, which has the same extended format.
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint64_t hi, lo; } u128;

enum { XF_ZERO, XF_NUM, XF_INF, XF_NAN };

typedef struct {
    uint8_t cls;                /* XF_ZERO, XF_NUM, XF_INF, XF_NAN */
    uint8_t sign;               /* 1: negative */
    int32_t exp;                /* XF_NUM: value = sig / 2^127 * 2^exp, bit 127 of sig set */
    u128 sig;                   /* XF_NAN: the fraction as in the extended format, in sig.hi
                                 * (bit 62 the quiet bit, the NaN code in bits 61-54) */
} xf;

/* SANE's exception flags (and halt enables), in this order */
enum { XF_INVALID = 1, XF_UNDERFLOW = 2, XF_OVERFLOW = 4, XF_DIVBYZERO = 8, XF_INEXACT = 16 };
/* rounding directions */
enum { XF_NEAREST = 0, XF_UPWARD = 1, XF_DOWNWARD = 2, XF_TOWARDZERO = 3 };

typedef struct {
    uint8_t round;              /* a rounding direction */
    unsigned flags;             /* exceptions raised */
} xfctx;

/* A precision (significant bits) and exponent range to round into. */
struct xfrange { int prec; int32_t emin, emax; };
extern const struct xfrange XF_EXT, XF_DBL, XF_SGL, XF_WORK;
extern const struct xfrange XF_EXT_AS_DBL, XF_EXT_AS_SGL;   /* SANE's rounding precision settings */

/* NaN codes (left in the fraction of a NaN an operation makes) */
enum {
    NAN_SQRT = 1, NAN_ADD = 2, NAN_DIV = 4, NAN_MUL = 8, NAN_REM = 9, NAN_ASCBIN = 17, NAN_COMP = 20,
    NAN_ZERO = 21, NAN_TRIG = 33, NAN_INVTRIG = 34, NAN_LOG = 36, NAN_POWER = 37, NAN_FINAN = 38,
};

xf xf_nan(int code);
xf xf_inf(int sign);
xf xf_zero(int sign);
xf xf_one(void);
xf xf_from_int(int64_t v);
xf xf_from_u128(int sign, u128 v);               /* exact */
bool xf_is_snan(xf a);
int xf_nan_code(xf a);

/* Round an exact value sig / 2^127 * 2^exp (sig not necessarily normalized;
 * bit 0 may be a "sticky" bit standing for anything below it). */
xf xf_round(xfctx *c, int sign, int32_t exp, u128 sig, const struct xfrange *r);
xf xf_round_to(xfctx *c, xf a, const struct xfrange *r);   /* a again, in another precision */

xf xf_add(xfctx *c, xf a, xf b, const struct xfrange *r);
xf xf_sub(xfctx *c, xf a, xf b, const struct xfrange *r);
xf xf_mul(xfctx *c, xf a, xf b, const struct xfrange *r);
xf xf_div(xfctx *c, xf a, xf b, const struct xfrange *r);
xf xf_sqrt(xfctx *c, xf a, const struct xfrange *r);
/* IEEE remainder a - n b, n the integer nearest a / b (ties even); *quo
 * gets n's seven low bits, negative if n is. Operands of 64 bits or less. */
xf xf_rem(xfctx *c, xf a, xf b, int *quo);
/* To an integral value, in direction `round` (-1: the context's). */
xf xf_rint(xfctx *c, xf a, int round);
xf xf_scalb(xfctx *c, xf a, int32_t n, const struct xfrange *r);
xf xf_logb(xfctx *c, xf a);
xf xf_neg(xf a);
xf xf_abs(xf a);
/* -1 less, 0 equal, 1 greater, 2 unordered; signals invalid for a
 * signaling NaN, or any NaN when `signal_unordered`. */
int xf_cmp(xfctx *c, xf a, xf b, bool signal_unordered);
/* To a signed integer of `bits` (16, 32 or 64), rounded in the context's
 * direction. Out of range or NaN: invalid, and the most negative value. */
int64_t xf_to_int(xfctx *c, xf a, int bits);
/* NaN operands of a two-operand operation: the result (signals invalid for a signaling NaN). */
xf xf_nan_result(xfctx *c, xf a, xf b);

/* Packing and unpacking (big-endian bytes). Packing expects a value
 * already rounded to the format. */
xf xf_unpack_ext(const uint8_t b[10]);
void xf_pack_ext(xf a, uint8_t b[10]);
xf xf_unpack_dbl(const uint8_t b[8]);
void xf_pack_dbl(xf a, uint8_t b[8]);
xf xf_unpack_sgl(const uint8_t b[4]);
void xf_pack_sgl(xf a, uint8_t b[4]);

/* 128-bit helpers, shared with the other SANE files */
static inline bool u128_zero(u128 a) { return !(a.hi | a.lo); }
static inline int u128_cmp(u128 a, u128 b)
{
    return a.hi != b.hi ? (a.hi < b.hi ? -1 : 1) : a.lo != b.lo ? (a.lo < b.lo ? -1 : 1) : 0;
}
u128 u128_shl(u128 a, int n);
u128 u128_shr(u128 a, int n);
u128 u128_shr_jam(u128 a, int32_t n);       /* shifted-out bits leave bit 0 set */
u128 u128_add(u128 a, u128 b, bool *carry);
u128 u128_sub(u128 a, u128 b);
int u128_clz(u128 a);
