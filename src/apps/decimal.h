#pragma once
/*
 * Decimal numbers for the Calculator (original). The kernel is built
 * without floating point, so a number is a 64-bit mantissa and a power of
 * ten (m * 10^e, |m| < 10^17), with 128-bit intermediate products. Sums
 * of decimal fractions are exact: 0.1 + 0.2 is 0.3.
 */
#include "types.h"

#define DEC_DIGITS 12                       /* significant digits shown */

struct dec { int64_t m; int e; };

struct dec dec_add(struct dec a, struct dec b);
struct dec dec_neg(struct dec a);
struct dec dec_mul(struct dec a, struct dec b);
struct dec dec_div(struct dec a, struct dec b, bool *err);   /* err set on division by zero */
struct dec dec_parse(const char *s);                          /* "-12.5" */
/* Up to DEC_DIGITS significant digits, scientific ("1.5e20") when too big or small. */
void dec_format(struct dec d, char *out, int cap);
