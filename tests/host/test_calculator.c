/* Host tests for the Calculator's decimal arithmetic (original):
 * apps/calculator/decimal.c, built for the host. */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#define ksnprintf snprintf
#include "../../apps/calculator/decimal.h"
#include "../../apps/calculator/decimal.c"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static const char *calc(const char *a, char op, const char *b)
{
    static char out[40];
    struct dec x = dec_parse(a), y = dec_parse(b), r = { 0, 0 };
    bool err = false;
    switch (op) {
    case '+': r = dec_add(x, y); break;
    case '-': r = dec_add(x, dec_neg(y)); break;
    case '*': r = dec_mul(x, y); break;
    case '/': r = dec_div(x, y, &err); break;
    }
    if (err)
        return "Error";
    dec_format(r, out, sizeof out);
    return out;
}

#define CALC(a, op, b, want) do { const char *got = calc(a, op, b); \
    if (strcmp(got, want)) { printf("  FAIL %s %c %s = %s, want %s\n", a, op, b, got, want); fails++; } } while (0)

static void test_decimal(void)
{
    puts("Calculator arithmetic:");
    CALC("0.1", '+', "0.2", "0.3");
    CALC("1", '-', "0.9", "0.1");
    CALC("2", '-', "5", "-3");
    CALC("12", '*', "12", "144");
    CALC("1", '/', "3", "0.333333333333");
    CALC("2", '/', "3", "0.666666666667");
    CALC("10", '/', "4", "2.5");
    CALC("1", '/', "0", "Error");
    CALC("0", '*', "5", "0");
    CALC("999999999999", '+', "1", "1e12");
    CALC("123456789", '*', "1000", "123456789000");
    CALC("123456789012", '*', "1000", "1.23456789012e14");
    CALC("0.000001", '/', "1000", "1e-9");
    CALC("0.001", '*', "0.001", "0.000001");
    CALC("-1.5", '*', "-2", "3");
    CALC("100000000000000000000", '/', "10", "1e19");
    CALC("7", '/', "7", "1");
    CALC("0.5", '+', "0.5", "1");
    CALC("3.14159", '-', "3", "0.14159");
    /* many additions of a tenth stay exact */
    struct dec s = { 0, 0 }, t = dec_parse("0.1");
    for (int i = 0; i < 1000; i++)
        s = dec_add(s, t);
    char o[40];
    dec_format(s, o, sizeof o);
    CHECK(strcmp(o, "100") == 0);
}

int main(void)
{
    test_decimal();
    if (fails) {
        printf("calculator: %d check(s) FAILED\n", fails);
        return 1;
    }
    puts("calculator: all checks passed");
    return 0;
}
