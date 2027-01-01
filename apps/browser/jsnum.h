#pragma once
/* Web Browser's JavaScript: numbers as text, and Math. See jsnum.c. */
#include <stdbool.h>
#include <stdint.h>
int js_digits(double d, char *out, int *point);                 /* out[18] */
int js_round_digits(double d, int places, bool sig, char *out, int cap, int *point);
int js_num_text(double d, char *out);                           /* out[32]; no NUL */
int js_read_num(const char *s, int n, double *d);
double js_floor(double x), js_trunc(double x), js_sqrt(double x), js_mod(double a, double b);
double js_log(double x), js_log2(double x), js_log10(double x), js_exp(double x), js_pow(double x, double y);
double js_sin(double x), js_cos(double x), js_tan(double x), js_asin(double x), js_acos(double x), js_atan(double x), js_atan2(double y, double x);
int32_t js_int32(double d);
