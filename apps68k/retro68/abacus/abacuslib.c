/*
 * AbacusLib - a small PowerPC shared library, original, written for
 * Ninefold to try its Code Fragment Manager: a code fragment of its own
 * (a 'shlb' file with a 'cfrg' naming it "AbacusLib"), loaded when an
 * application that imports it starts, or on request through
 * GetSharedLibrary. It imports MathLib in turn, so loading it loads that
 * too, and it keeps a count in its own data section, which every
 * connection to the same copy shares.
 */
#include <math.h>
#include "abacuslib.h"

static long calls;

long abacus_version(void)
{
    calls++;
    return 0x0100;
}

long abacus_gcd(long a, long b)
{
    calls++;
    if (a < 0)
        a = -a;
    if (b < 0)
        b = -b;
    while (b) {
        long t = a % b;
        a = b;
        b = t;
    }
    return a;
}

unsigned long abacus_factorial(short n)
{
    calls++;
    unsigned long f = 1;
    for (short i = 2; i <= n; i++)
        f *= (unsigned long)i;
    return f;
}

/* amount saved for years at rate a year, compounded yearly: pow is MathLib's */
double abacus_grow(double amount, double rate, short years)
{
    calls++;
    return amount * pow(1.0 + rate, (double)years);
}

long abacus_calls(void)
{
    return calls;
}
