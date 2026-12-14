/*
 * Decimal numbers for the Calculator (original): see decimal.h.
 */
/* included by calculator.c, after decimal.h */

typedef __int128 i128;

#define MAXM   100000000000000000LL        /* |m| < 10^17 */
#define DIGITS DEC_DIGITS


/* 128-bit division without the compiler's runtime library (the kernel
 * links none): shift and subtract, truncating toward zero like C. */
typedef unsigned __int128 u128;

static u128 udivmod(u128 n, uint64_t d, uint64_t *rem)
{
    u128 q = 0, r = 0;
    for (int i = 127; i >= 0; i--) {
        r = r << 1 | (u128)((n >> i) & 1);
        if (r >= d) {
            r -= d;
            q |= (u128)1 << i;
        }
    }
    if (rem)
        *rem = (uint64_t)r;
    return q;
}

static i128 sdiv(i128 n, int64_t d, int64_t *rem)
{
    bool neg = (n < 0) != (d < 0);
    uint64_t r;
    u128 q = udivmod(n < 0 ? (u128)-n : (u128)n, d < 0 ? (uint64_t)-d : (uint64_t)d, &r);
    if (rem)
        *rem = n < 0 ? -(int64_t)r : (int64_t)r;
    return neg ? -(i128)q : (i128)q;
}

static struct dec reduce(i128 m, int e)
{
    while (m >= MAXM || m <= -MAXM) {
        int64_t r;
        m = sdiv(m, 10, &r);
        if (r >= 5) m++;
        else if (r <= -5) m--;
        e++;
    }
    int64_t r;
    while (m != 0 && e < 0) {
        i128 q = sdiv(m, 10, &r);
        if (r)
            break;
        m = q;
        e++;
    }
    if (m == 0)
        e = 0;
    return (struct dec){ (int64_t)m, e };
}

struct dec dec_add(struct dec a, struct dec b)
{
    if (a.e < b.e) {
        struct dec t = a; a = b; b = t;
    }
    i128 am = a.m, bm = b.m;
    while (a.e > b.e && (am < (i128)MAXM * MAXM && am > -(i128)MAXM * MAXM)) {
        am *= 10;
        a.e--;
    }
    while (a.e > b.e) {                    /* b is far smaller: lose its last digits */
        bm = sdiv(bm, 10, NULL);
        b.e++;
    }
    return reduce(am + bm, a.e);
}

struct dec dec_neg(struct dec a) { a.m = -a.m; return a; }
struct dec dec_mul(struct dec a, struct dec b) { return reduce((i128)a.m * b.m, a.e + b.e); }

struct dec dec_div(struct dec a, struct dec b, bool *err)
{
    if (!b.m) {
        *err = true;
        return (struct dec){ 0, 0 };
    }
    i128 n = a.m;
    int e = a.e - b.e;
    while (n != 0 && n < (i128)MAXM * MAXM * 10 && n > -(i128)MAXM * MAXM * 10) {
        n *= 10;
        e--;
    }
    return reduce(sdiv(n, b.m, NULL), e);
}

struct dec dec_parse(const char *s)
{
    i128 m = 0;
    int e = 0;
    bool neg = false, frac = false;
    for (; *s; s++) {
        if (*s == '-') neg = true;
        else if (*s == '.') frac = true;
        else if (*s >= '0' && *s <= '9') {
            m = m * 10 + (*s - '0');
            if (frac) e--;
        }
    }
    return reduce(neg ? -m : m, e);
}

/* Up to DIGITS significant digits; scientific notation when too big or small. */
void dec_format(struct dec d, char *out, int cap)
{
    if (!d.m) {
        ksnprintf(out, (size_t)cap, "0");
        return;
    }
    bool neg = d.m < 0;
    uint64_t m = (uint64_t)(neg ? -d.m : d.m);
    char dig[24];
    int n = 0;
    for (uint64_t t = m; t; t /= 10)
        n++;
    for (int i = n - 1; i >= 0; i--, m /= 10)
        dig[i] = (char)('0' + m % 10);
    int e = d.e;
    if (n > DIGITS) {                       /* round to DIGITS digits */
        int carry = dig[DIGITS] >= '5';
        e += n - DIGITS;
        n = DIGITS;
        for (int i = n - 1; carry && i >= 0; i--) {
            if (dig[i] == '9') dig[i] = '0';
            else { dig[i]++; carry = 0; }
        }
        if (carry) {
            memmove(dig + 1, dig, (size_t)n);
            dig[0] = '1';
            e++;
        }
        while (n > 1 && dig[n - 1] == '0') {
            n--;
            e++;
        }
    }
    int point = n + e;                      /* digits before the decimal point */
    char *o = out;
    if (neg)
        *o++ = '-';
    if (point > DIGITS || point < -5) {     /* scientific */
        *o++ = dig[0];
        if (n > 1) {
            *o++ = '.';
            for (int i = 1; i < n; i++)
                *o++ = dig[i];
        }
        ksnprintf(o, (size_t)(cap - (o - out)), "e%d", point - 1);
        return;
    }
    if (point <= 0) {
        *o++ = '0';
        *o++ = '.';
        for (int i = 0; i < -point; i++)
            *o++ = '0';
        for (int i = 0; i < n; i++)
            *o++ = dig[i];
    } else {
        for (int i = 0; i < point; i++)
            *o++ = i < n ? dig[i] : '0';
        if (n > point) {
            *o++ = '.';
            for (int i = point; i < n; i++)
                *o++ = dig[i];
        }
    }
    *o = 0;
}

