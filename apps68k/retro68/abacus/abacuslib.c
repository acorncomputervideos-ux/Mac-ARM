/*
 * AbacusLib - a small PowerPC shared library, original, written for
 * Ninefold to try its Code Fragment Manager: a code fragment of its own
 * (a 'shlb' file with a 'cfrg' naming it "AbacusLib"), loaded when an
 * application that imports it starts, or on request through
 * GetSharedLibrary. It imports MathLib in turn, so loading it loads that
 * too, and it keeps a count in its own data section, which every
 * connection to the same copy shares.
 *
 * Its init routine keeps the name the Code Fragment Manager started it
 * under; its term routine, run as the application quits, leaves its count
 * in ApplScratch, the twelve bytes of low memory set aside for
 * applications, where Ninefold's host test looks for it. Retro68's
 * MakePEF doesn't name init and term routines; tools/pefentry.py does.
 */
#include <math.h>
#include <string.h>
#include "abacuslib.h"

static long calls;
static char started_as[64];

/* The start of a CFragInitBlock ("Mac OS Runtime Architectures"): what an
 * init routine is given. Only the name is used here. */
struct init_block {
    void *context, *closure, *connection;
    long where;                          /* the locator's kind, then its 12 bytes */
    long locator[3];
    unsigned char *lib_name;             /* a Pascal string */
};

short abacus_init(const struct init_block *b)
{
    started_as[0] = 0;
    if (b && b->lib_name && b->lib_name[0] < sizeof started_as) {
        memcpy(started_as, b->lib_name + 1, b->lib_name[0]);
        started_as[b->lib_name[0]] = 0;
    }
    return 0;                            /* noErr: it may be used */
}

#define ApplScratch ((volatile unsigned long *)0x0A78)

void abacus_term(void)
{
    ApplScratch[0] = 0x41624C62;         /* 'AbLb' */
    ApplScratch[1] = (unsigned long)calls;
}

const char *abacus_name(void)
{
    return started_as;
}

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
