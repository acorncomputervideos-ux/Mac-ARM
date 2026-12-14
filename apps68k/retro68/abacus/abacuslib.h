/* AbacusLib's calls (original): a PowerPC shared library for Ninefold. */
#ifndef ABACUSLIB_H
#define ABACUSLIB_H

long abacus_version(void);              /* 0x0100: version 1.0 */
long abacus_gcd(long a, long b);
unsigned long abacus_factorial(short n);
double abacus_grow(double amount, double rate, short years);
long abacus_calls(void);                /* how many of the calls above were made */
const char *abacus_name(void);          /* the name its init routine was given */

#endif
