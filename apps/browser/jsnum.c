/*
 * Web Browser's JavaScript - numbers (original code): a double as its
 * shortest decimal digits and back, both exact, with big integers, as
 * ECMA-262 (Number::toString, StringToNumber) asks; and the functions of
 * Math. Uses the floating-point unit: compiled apart from the rest of the
 * browser (see docs/BROWSER.md).
 */
#include "jsnum.h"

static uint64_t bits_of(double d) { union { double d; uint64_t u; } x = { .d = d }; return x.u; }
static double of_bits(uint64_t u) { union { double d; uint64_t u; } x = { .u = u }; return x.d; }

/* ---- big integers: little-endian words ---- */
#define BIG 44                          /* 1,408 bits: 2^1074 * 10^17 and room */
struct big { int n; uint32_t w[BIG]; };

static void big_set(struct big *b, uint64_t v)
{
    b->n = 0;
    while (v)
        b->w[b->n++] = (uint32_t)v, v >>= 32;
}
static void big_mul(struct big *b, uint32_t m, uint32_t add)
{
    uint64_t c = add;
    for (int i = 0; i < b->n; i++)
        c += (uint64_t)b->w[i] * m, b->w[i] = (uint32_t)c, c >>= 32;
    if (c && b->n < BIG)
        b->w[b->n++] = (uint32_t)c;
}
static void big_ten(struct big *b, int e)
{
    for (; e >= 9; e -= 9)
        big_mul(b, 1000000000u, 0);
    uint32_t m = 1;
    while (e-- > 0)
        m *= 10;
    if (m > 1)
        big_mul(b, m, 0);
}
static void big_shl(struct big *b, int s)
{
    int k = s / 32, r = s % 32;
    if (!b->n || !s)
        return;
    if (b->n + k + 1 > BIG)
        k = BIG - 1 - b->n;             /* never, with the sizes above */
    b->w[b->n] = 0;
    for (int i = b->n; i >= 0; i--) {
        uint32_t lo = i && r ? b->w[i - 1] >> (32 - r) : 0;
        b->w[i + k] = (i < b->n ? b->w[i] << r : 0) | lo;
    }
    for (int i = 0; i < k; i++)
        b->w[i] = 0;
    b->n += k + 1;
    while (b->n && !b->w[b->n - 1])
        b->n--;
}
static int big_cmp(const struct big *a, const struct big *b)
{
    if (a->n != b->n)
        return a->n < b->n ? -1 : 1;
    for (int i = a->n - 1; i >= 0; i--)
        if (a->w[i] != b->w[i])
            return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}
static void big_add(struct big *a, const struct big *b)
{
    uint64_t c = 0;
    int n = a->n > b->n ? a->n : b->n;
    for (int i = 0; i < n; i++) {
        c += (uint64_t)(i < a->n ? a->w[i] : 0) + (i < b->n ? b->w[i] : 0);
        a->w[i] = (uint32_t)c, c >>= 32;
    }
    a->n = n;
    if (c && n < BIG)
        a->w[a->n++] = (uint32_t)c;
}
static void big_sub(struct big *a, const struct big *b)     /* a >= b */
{
    int64_t c = 0;
    for (int i = 0; i < a->n; i++) {
        c += (int64_t)a->w[i] - (i < b->n ? b->w[i] : 0);
        a->w[i] = (uint32_t)c, c >>= 32;
    }
    while (a->n && !a->w[a->n - 1])
        a->n--;
}
static int big_bits(const struct big *a) { return a->n ? a->n * 32 - __builtin_clz(a->w[a->n - 1]) : 0; }

/* ---- a number's digits ---- */
/* The fewest digits that read back as d (> 0, finite); the value is
 * 0.DIGITS * 10^*point. Their count (1 to 17). After Steele and White. */
int js_digits(double d, char *out, int *point)
{
    /* most numbers in a page have a few decimals: n / 10^k, both exact */
    static const double ten[] = { 1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6 };
    if (d < 1e9 && d >= 1e-3)
        for (int k = 0; k <= 6; k++) {
            uint64_t n = (uint64_t)(d * ten[k] + .5);
            if (n && (double)n / ten[k] == d) {
                char t[24];
                int c = 0, z = 0;
                while (n)
                    t[c++] = (char)('0' + n % 10), n /= 10;
                while (t[z] == '0')
                    z++;
                *point = c - k;
                int m = c - z;
                for (int i = 0; i < m; i++)
                    out[i] = t[c - 1 - i];
                return m;
            }
        }
    uint64_t u = bits_of(d), f = u & ((1ull << 52) - 1);
    int e = (int)(u >> 52 & 2047);
    bool edge = !f && e > 1;            /* the gap below is half the gap above */
    if (e)
        f |= 1ull << 52;
    else
        e = 1;
    e -= 1075;
    struct big r, s, up, dn;            /* d = r/s; half the gaps are up/s, dn/s */
    big_set(&r, f), big_set(&s, 1), big_set(&up, 1);
    big_shl(&r, 1 + edge), big_shl(&s, 1 + edge);
    if (e > 0)
        big_shl(&r, e), big_shl(&up, e);
    else
        big_shl(&s, -e);
    dn = up;
    if (edge)
        big_shl(&up, 1);
    bool even = !(f & 1);
    int p = (int)(((int64_t)(63 - __builtin_clzll(f) + e) * 1233) >> 12);   /* about log10 */
    if (p >= 0)
        big_ten(&s, p);
    else
        big_ten(&r, -p), big_ten(&up, -p), big_ten(&dn, -p);
    for (;;) {                          /* r + up <= s, and just */
        struct big t = r;
        big_add(&t, &up);
        int c = big_cmp(&t, &s);
        if (c < 0 || (c == 0 && !even))
            break;
        big_mul(&s, 10, 0), p++;
    }
    for (;;) {
        struct big t = r, q = up;
        big_mul(&t, 10, 0), big_mul(&q, 10, 0);
        big_add(&t, &q);
        int c = big_cmp(&t, &s);
        if (c > 0 || (c == 0 && even))
            break;
        big_mul(&r, 10, 0), big_mul(&up, 10, 0), big_mul(&dn, 10, 0), p--;
    }
    *point = p;
    int n = 0;
    for (;;) {
        big_mul(&r, 10, 0), big_mul(&up, 10, 0), big_mul(&dn, 10, 0);
        int q = 0;
        while (big_cmp(&r, &s) >= 0)
            big_sub(&r, &s), q++;
        struct big t = r;
        big_add(&t, &up);
        int lo = big_cmp(&r, &dn), hi = big_cmp(&t, &s);
        bool low = lo < 0 || (lo == 0 && even), high = hi > 0 || (hi == 0 && even);
        if (low || high || n == 17) {
            if (high && low) {
                big_shl(&r, 1);
                int c = big_cmp(&r, &s);
                high = c > 0 || (c == 0 && (q & 1));
            }
            out[n++] = (char)('0' + q + high);
            return n;
        }
        out[n++] = (char)('0' + q);
    }
}

/* d (>= 0, finite) exactly rounded (halves up) to `places` after the point,
 * or, if sig, to that many digits in all. The digits; 0.DIGITS * 10^*point. */
int js_round_digits(double d, int places, bool sig, char *out, int cap, int *point)
{
    *point = 0;
    if (d == 0)
        return 0;
    uint64_t u = bits_of(d), f = u & ((1ull << 52) - 1);
    int e = (int)(u >> 52 & 2047);
    if (e)
        f |= 1ull << 52;
    else
        e = 1;
    e -= 1075;
    struct big r, s;
    big_set(&r, f), big_set(&s, 1);
    if (e > 0)
        big_shl(&r, e);
    else
        big_shl(&s, -e);
    int p = 0;
    while (big_cmp(&r, &s) >= 0)
        big_mul(&s, 10, 0), p++;
    for (;;) {
        struct big t = r;
        big_mul(&t, 10, 0);
        if (big_cmp(&t, &s) >= 0)
            break;
        r = t, p--;
    }
    int want = sig ? places : p + places, n = 0;
    if (want > cap)
        want = cap;
    if (want < 0)
        return 0;
    for (; n < want; n++) {
        int q = 0;
        big_mul(&r, 10, 0);
        while (big_cmp(&r, &s) >= 0)
            big_sub(&r, &s), q++;
        out[n] = (char)('0' + q);
    }
    big_shl(&r, 1);
    if (big_cmp(&r, &s) >= 0) {
        int i = n - 1;
        while (i >= 0 && out[i] == '9')
            out[i--] = '0';
        if (i >= 0)
            out[i]++;
        else {                          /* 9.99 became 10.0 */
            for (i = n; i > 0; i--)
                if (i < cap)
                    out[i] = out[i - 1];
            out[0] = '1', p++;
            if (!sig && n < cap)
                n++;
            else if (!n)
                n = 1;
        }
    }
    *point = p;
    return n;
}

static char *put_int(char *o, int v)
{
    char t[12];
    int n = 0;
    do
        t[n++] = (char)('0' + v % 10);
    while (v /= 10);
    while (n)
        *o++ = t[--n];
    return o;
}

int js_num_text(double d, char *out)
{
    char dg[20], *o = out;
    int p, n;
    if (d != d) {
        o[0] = 'N', o[1] = 'a', o[2] = 'N';
        return 3;
    }
    if (d == 0) {
        *o = '0';
        return 1;
    }
    if (d < 0)
        *o++ = '-', d = -d;
    if (bits_of(d) == 0x7ffull << 52) {
        for (const char *s = "Infinity"; *s; s++)
            *o++ = *s;
        return (int)(o - out);
    }
    if (d < 4294967296.0 && d == (double)(uint32_t)d) {
        uint32_t v = (uint32_t)d;
        char t[12];
        for (n = 0; v; v /= 10)
            t[n++] = (char)('0' + v % 10);
        while (n)
            *o++ = t[--n];
        return (int)(o - out);
    }
    n = js_digits(d, dg, &p);
    if (p > 0 && p <= 21) {
        for (int i = 0; i < (n > p ? n : p); i++) {
            if (i == p)
                *o++ = '.';
            *o++ = i < n ? dg[i] : '0';
        }
    } else if (p <= 0 && p > -6) {
        *o++ = '0', *o++ = '.';
        for (int i = p; i < 0; i++)
            *o++ = '0';
        for (int i = 0; i < n; i++)
            *o++ = dg[i];
    } else {
        *o++ = dg[0];
        if (n > 1)
            *o++ = '.';
        for (int i = 1; i < n; i++)
            *o++ = dg[i];
        *o++ = 'e', *o++ = p > 0 ? '+' : '-';
        o = put_int(o, p > 0 ? p - 1 : 1 - p);
    }
    return (int)(o - out);
}

/* ---- and back ---- */
/* digits * 10^e, rounded to nearest; more: something not 0 was cut after them */
static double make(const char *dg, int n, int e, bool more)
{
    static const double ten[] = { 1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };
    while (n && *dg == '0')
        dg++, n--;
    if (!n)
        return 0;
    if (n + e > 310)
        return of_bits(0x7ffull << 52);
    if (n + e < -330)
        return 0;
    if (n <= 15 && !more && e >= -22 && e <= 22) {          /* both exact: one rounding */
        uint64_t v = 0;
        for (int i = 0; i < n; i++)
            v = v * 10 + (uint64_t)(dg[i] - '0');
        return e < 0 ? (double)v / ten[-e] : (double)v * ten[e];
    }
    struct big r, s;
    big_set(&r, 0), big_set(&s, 1);
    for (int i = 0; i < n; i++) {
        if (r.n)
            big_mul(&r, 10, (uint32_t)(dg[i] - '0'));
        else
            big_set(&r, (uint64_t)(dg[i] - '0'));
    }
    if (e > 0)
        big_ten(&r, e);
    else
        big_ten(&s, -e);
    /* r/s * 2^-x in [2^53, 2^55): its whole part holds the result and a round bit */
    int x = big_bits(&r) - big_bits(&s) - 54;
    if (x < -1075)
        x = -1075;                      /* denormals have fewer bits */
    if (x < 0)
        big_shl(&r, -x);
    else
        big_shl(&s, x);
    uint64_t q = 0;
    int top = big_bits(&r) - big_bits(&s);
    if (top > 62)
        top = 62;
    if (top >= 0) {
        big_shl(&s, top);
        for (int i = top; i >= 0; i--) {
            q <<= 1;
            if (big_cmp(&r, &s) >= 0)
                big_sub(&r, &s), q |= 1;
            big_shl(&r, 1);
        }
    }
    bool rest = r.n || more;
    while (q >> 54)
        rest |= q & 1, q >>= 1, x++;
    /* q has 54 bits (or fewer, denormal): the last is the round bit */
    bool half = q & 1;
    q >>= 1, x++;
    if (half && (rest || (q & 1)))
        q++;
    if (q >> 53)
        q >>= 1, x++;
    if (!(q >> 52))
        return of_bits(q);              /* denormal (x is -1074), or 0 */
    if (x + 1075 >= 2047)
        return of_bits(0x7ffull << 52);
    return of_bits((uint64_t)(x + 1075) << 52 | (q & ((1ull << 52) - 1)));
}

/* The number at s: "12", ".5", "1e-3"; how many characters it took (0: none). */
int js_read_num(const char *s, int n, double *d)
{
    char dg[48];
    int i = 0, k = 0, e = 0;
    bool any = false, point = false, more = false;
    for (; i < n; i++) {
        char c = s[i];
        if (c == '.' && !point) {
            point = true;
            continue;
        }
        if (c < '0' || c > '9')
            break;
        any = true;
        if (k == 0 && c == '0') {
            e -= point;
            continue;
        }
        if (k < (int)sizeof dg)
            dg[k++] = c, e -= point;
        else
            more |= c != '0', e += !point;
        if (e > 100000 || e < -100000)
            e = e > 0 ? 100000 : -100000;
    }
    *d = 0;
    if (!any)
        return 0;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        int j = i + 1, v = 0;
        bool neg = false;
        if (j < n && (s[j] == '+' || s[j] == '-'))
            neg = s[j++] == '-';
        if (j < n && s[j] >= '0' && s[j] <= '9') {
            for (; j < n && s[j] >= '0' && s[j] <= '9'; j++)
                if (v < 100000)
                    v = v * 10 + s[j] - '0';
            e += neg ? -v : v, i = j;
        }
    }
    *d = make(dg, k, e, more);
    return i;
}

/* ---- Math ---- */
#define LN2_HI 6.93147180369123816490e-01
#define LN2_LO 1.90821492927058770002e-10
#define PI 3.14159265358979323846
static const double inf = __builtin_inf(), nan_ = __builtin_nan("");

double js_floor(double x) { return __builtin_floor(x); }
double js_trunc(double x) { return __builtin_trunc(x); }
double js_sqrt(double x) { return x < 0 ? nan_ : __builtin_sqrt(x); }

static double scale(double x, int n)
{
    while (n > 1000)
        x *= of_bits(2023ull << 52), n -= 1000;
    while (n < -1000)
        x *= of_bits(23ull << 52), n += 1000;
    return x * of_bits((uint64_t)(n + 1023) << 52);
}

/* A sum kept in two parts, for pow's sake. */
struct two { double h, l; };
static struct two two_sum(double a, double b) { double s = a + b, t = s - a; return (struct two){ s, (a - (s - t)) + (b - t) }; }
static struct two quick(double a, double b) { double s = a + b; return (struct two){ s, b - (s - a) }; }
static struct two two_mul(double a, double b) { double p = a * b; return (struct two){ p, __builtin_fma(a, b, -p) }; }
static struct two t_add(struct two a, struct two b) { struct two s = two_sum(a.h, b.h); return quick(s.h, s.l + a.l + b.l); }
static struct two t_mul(struct two a, struct two b) { struct two p = two_mul(a.h, b.h); return quick(p.h, p.l + a.h * b.l + a.l * b.h); }
static struct two t_div(struct two a, struct two b)
{
    double q = a.h / b.h;
    struct two p = two_mul(q, b.h);
    double r = ((a.h - p.h) - p.l + a.l - q * b.l) / b.h;
    return quick(q, r);
}
static const struct two LN2 = { 0.6931471805599453, 2.3190468138462996e-17 };

static struct two t_log(double x)       /* x > 0, finite */
{
    int e = 0;
    if (x < 2.2250738585072014e-308)
        x *= 18014398509481984.0, e = -54;
    uint64_t u = bits_of(x);
    e += (int)(u >> 52) - 1023;
    double m = of_bits((u & ((1ull << 52) - 1)) | 1023ull << 52);
    if (m > 1.4142135623730951)
        m *= .5, e++;
    /* 2 atanh((m-1)/(m+1)) = 2(z + z^3/3 + z^5/5 ...), |z| < .172 */
    struct two z = t_div((struct two){ m - 1, 0 }, two_sum(m, 1)), w = t_mul(z, z), s = { 0, 0 };
    for (int k = 23; k >= 1; k -= 2)
        s = t_add(t_mul(s, w), t_div((struct two){ 1, 0 }, (struct two){ k, 0 }));
    s = t_mul(s, z);
    s.h *= 2, s.l *= 2;
    return t_add(t_mul(LN2, (struct two){ e, 0 }), s);
}
static double t_exp(struct two x)
{
    if (x.h > 709.79)
        return inf;
    if (x.h < -745.2)
        return 0;
    double k = __builtin_floor(x.h / LN2.h + .5);
    struct two r = t_add(x, t_mul(LN2, (struct two){ -k, 0 }));
    r.h /= 64, r.l /= 64;               /* e^r = (e^(r/64))^64 */
    struct two s = { 1, 0 };
    for (int i = 9; i >= 1; i--)
        s = t_add((struct two){ 1, 0 }, t_div(t_mul(s, r), (struct two){ i, 0 }));
    for (int i = 0; i < 6; i++)
        s = t_mul(s, s);
    return scale(s.h, (int)k);
}
double js_log(double x)
{
    if (x != x || x < 0)
        return nan_;
    return x == 0 ? -inf : x == inf ? inf : t_log(x).h;
}
double js_exp(double x) { return x != x ? x : t_exp((struct two){ x, 0 }); }
double js_log2(double x)
{
    if (!(x > 0) || x == inf)
        return js_log(x);
    return t_div(t_log(x), LN2).h;
}
double js_log10(double x)
{
    if (!(x > 0) || x == inf)
        return js_log(x);
    return t_div(t_log(x), (struct two){ 2.302585092994046, -2.1707562233822494e-16 }).h;
}
double js_pow(double x, double y)
{
    if (y == 0)
        return 1;
    if (x != x || y != y)
        return nan_;
    double a = x < 0 || (x == 0 && bits_of(x) >> 63) ? -x : x;
    bool whole = y == __builtin_floor(y), odd = whole && __builtin_fabs(y) < 9007199254740992.0 && __builtin_floor(y / 2) * 2 != y;
    if (y == inf || y == -inf)
        return a == 1 ? nan_ : (a > 1) == (y > 0) ? inf : 0;
    double r;
    if (a == 0 || a == inf)
        r = (a == 0) == (y > 0) ? 0 : inf;
    else if (x < 0 && !whole)
        return nan_;
    else if (a == 1)
        r = 1;
    else if (whole && y > 0 && y <= 64) {   /* small whole powers: exact while they fit */
        struct two p = { 1, 0 }, b = { a, 0 };
        for (int k = (int)y; k; k >>= 1, b = k ? t_mul(b, b) : b)
            if (k & 1)
                p = t_mul(p, b);
        r = p.h == p.h ? p.h : t_exp(t_mul(t_log(a), (struct two){ y, 0 }));
    } else {
        double big = t_log(a).h * y;
        r = big > 710 ? inf : big < -746 ? 0 : t_exp(t_mul(t_log(a), (struct two){ y, 0 }));
    }
    return a != x && odd ? -r : r;
}

/* x = k * pi/2 + r: k's last two bits */
static int quarter(double x, struct two *r)
{
    double k = __builtin_floor(x / (PI / 2) + .5);
    if (__builtin_fabs(k) < 1e9) {
        struct two h = { 1.5707963267948966, 6.123233995736766e-17 };
        struct two p = two_mul(k, h.h), q = two_mul(k, h.l);
        struct two s = two_sum(x, -p.h);
        *r = quick(s.h, s.l - p.l);
        *r = t_add(*r, (struct two){ -q.h, -q.l });
        *r = t_add(*r, (struct two){ k * 1.4973849048591833e-33, 0 });
        return (int)((int64_t)k & 3);
    }
    *r = (struct two){ 0, 0 };          /* past any sense in a page */
    return 0;
}
static double sin_of(struct two x)
{
    double z = x.h * x.h, s = 0;
    for (int k = 21; k >= 3; k -= 2)
        s = -(1 + s) * z / (double)(k * (k - 1));
    return x.h + (x.h * s + x.l);
}
static double cos_of(struct two x)
{
    double z = x.h * x.h, s = 0;
    for (int k = 22; k >= 4; k -= 2)
        s = -(1 + s) * z / (double)(k * (k - 1));
    struct two t = two_mul(x.h, x.h), a = two_sum(1, -.5 * t.h);      /* 1 - z/2 ( 1 + s ) */
    return a.h + (a.l - .5 * t.l - .5 * z * s - x.h * x.l);
}
double js_sin(double x)
{
    struct two r;
    if (x != x || x == inf || x == -inf)
        return nan_;
    if (x == 0)
        return x;
    int q = quarter(x, &r);
    double v = q & 1 ? cos_of(r) : sin_of(r);
    return q & 2 ? -v : v;
}
double js_cos(double x)
{
    struct two r;
    if (x != x || x == inf || x == -inf)
        return nan_;
    int q = quarter(x, &r);
    double v = q & 1 ? sin_of(r) : cos_of(r);
    return q == 1 || q == 2 ? -v : v;
}
double js_tan(double x) { return x == 0 ? x : js_sin(x) / js_cos(x); }
double js_atan(double x)
{
    if (x != x || x == 0)
        return x;
    double a = __builtin_fabs(x);
    bool turn = a > 1;
    if (turn)
        a = a == inf ? 0 : 1 / a;
    /* halve the angle twice, then the series */
    double b = a / (1 + __builtin_sqrt(1 + a * a));
    b = b / (1 + __builtin_sqrt(1 + b * b));
    double z = b * b, s = 0;
    for (int k = 25; k >= 1; k -= 2)
        s = 1.0 / k - z * s;
    s = 4 * b * s;
    if (!turn && a < 1e-4)
        s = a - a * a * a / 3;          /* the series again, without the halving's roundings */
    /* one step of Newton's, with the error worked out exactly: tan s against |x| */
    double v = __builtin_fabs(x);
    if (v > 1e-4 && v < 1e15) {
        struct two at = { s, 0 };
        double si = sin_of(at), co = cos_of(at), e;
        if (turn) {
            struct two m = two_mul(v, si);      /* 1/v against tan s: (cos - v sin) / (v cos + sin) */
            e = ((co - m.h) - m.l) / (v * co + si);
            return x < 0 ? -(PI / 2 - s + (6.123233995736766e-17 - e)) : PI / 2 - s + (6.123233995736766e-17 - e);
        }
        struct two m = two_mul(v, co);
        e = ((m.h - si) + m.l) / (co + v * si);
        s += e;
    } else if (turn)
        s = PI / 2 - s + 6.123233995736766e-17;
    return x < 0 ? -s : s;
}
double js_atan2(double y, double x)
{
    if (x != x || y != y)
        return nan_;
    bool ny = bits_of(y) >> 63, nx = bits_of(x) >> 63;
    double ay = __builtin_fabs(y), ax = __builtin_fabs(x), r;
    if (ay == 0)
        r = nx ? PI : 0;
    else if (ax == 0)
        r = PI / 2;
    else if (ay == inf || ax == inf)
        r = ay == ax ? (nx ? 3 * PI / 4 : PI / 4) : ay == inf ? PI / 2 : nx ? PI : 0;
    else {
        r = js_atan(ay / ax);
        if (nx)
            r = PI - r;
    }
    return ny ? -r : r;
}
double js_asin(double x) { return x != x || x > 1 || x < -1 ? nan_ : x == 0 ? x : js_atan2(x, __builtin_sqrt((1 - x) * (1 + x))); }
double js_acos(double x) { return x != x || x > 1 || x < -1 ? nan_ : js_atan2(__builtin_sqrt((1 - x) * (1 + x)), x); }

/* The remainder, as % wants it: the sign of a. Exact. */
double js_mod(double a, double b)
{
    if (a != a || b != b || a == inf || a == -inf || b == 0)
        return nan_;
    double x = __builtin_fabs(a), y = __builtin_fabs(b);
    if (y == inf || x < y)
        return a;
    if (x < 9007199254740992.0 && x == (double)(uint64_t)x && y == (double)(uint64_t)y)
        x = (double)((uint64_t)x % (uint64_t)y);
    else
        while (x >= y) {
            int k = (int)(bits_of(x) >> 52) - (int)(bits_of(y) >> 52);
            double t = bits_of(y) >> 52 ? of_bits(bits_of(y) + ((uint64_t)k << 52)) : y;
            if (!(bits_of(y) >> 52))    /* a denormal: double it up */
                while (t + t <= x)
                    t += t;
            if (t > x)
                t *= .5;
            x -= t;
        }
    return bits_of(a) >> 63 ? -x : x;
}
/* ToInt32 */
int32_t js_int32(double d)
{
    if (d >= -2147483648.0 && d <= 2147483647.0)
        return (int32_t)d;
    uint64_t u = bits_of(d);
    int e = (int)(u >> 52 & 2047) - 1075;
    if (e > 31 || e < -52 || (u >> 52 & 2047) == 2047)
        return 0;
    uint64_t f = (u & ((1ull << 52) - 1)) | 1ull << 52;
    uint32_t v = e >= 0 ? (uint32_t)(f << e) : (uint32_t)(f >> -e);
    return (int32_t)(u >> 63 ? 0u - v : v);
}
