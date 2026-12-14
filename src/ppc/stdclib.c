/*
 * StdCLib for PowerPC applications. Original code; see stdclib.h and
 * docs/PPC.md. Written from the C standard; no other C library's code.
 *
 * Conventions this library keeps, as the classic Mac OS C compilers did:
 *  - '\n' is carriage return (13): MPW's C compilers swap '\n' and '\r',
 *    so a line ends with 13 in a program's strings and in its text files.
 *    puts, asctime, perror and fgets use 13; text and binary files are
 *    the same (nothing is translated).
 *  - time_t is unsigned long seconds since 1 January 1904, local time,
 *    as the Mac's clock counts; clock() counts sixtieths of a second.
 *  - long is 32 bits; long double is taken as double.
 */
#include "ppc/stdclib.h"

#define NL 13                   /* '\n' as MPW compiles it */
#define MAGIC 0x5374436Cu       /* 'StCl', before each malloc block */

/* the functions, in the order of their numbers */
#define FUNCS(X)                                                                                    \
    X(memcpy) X(memmove) X(memset) X(memcmp) X(memchr)                                              \
    X(strcpy) X(strncpy) X(strcat) X(strncat) X(strcmp) X(strncmp) X(strchr) X(strrchr)            \
    X(strstr) X(strlen) X(strspn) X(strcspn) X(strpbrk) X(strtok) X(strcoll) X(strxfrm) X(strerror) \
    X(malloc) X(calloc) X(realloc) X(free)                                                          \
    X(atoi) X(atol) X(atof) X(strtol) X(strtoul) X(strtod)                                          \
    X(abs) X(labs) X(div) X(ldiv) X(rand) X(srand) X(qsort) X(bsearch)                              \
    X(exit) X(abort) X(atexit) X(getenv) X(system)                                                  \
    X(isalnum) X(isalpha) X(iscntrl) X(isdigit) X(isgraph) X(islower) X(isprint) X(ispunct)         \
    X(isspace) X(isupper) X(isxdigit) X(tolower) X(toupper)                                         \
    X(fopen) X(freopen) X(fclose) X(fflush) X(fread) X(fwrite) X(fgetc) X(getc) X(fputc) X(putc)    \
    X(getchar) X(putchar) X(fgets) X(gets) X(fputs) X(puts) X(ungetc) X(fseek) X(ftell) X(rewind)   \
    X(fgetpos) X(fsetpos) X(feof) X(ferror) X(clearerr) X(remove) X(rename) X(setbuf) X(setvbuf)    \
    X(printf) X(fprintf) X(sprintf) X(snprintf) X(vprintf) X(vfprintf) X(vsprintf) X(vsnprintf)     \
    X(scanf) X(fscanf) X(sscanf) X(perror) X(_filbuf) X(_flsbuf)                                    \
    X(time) X(clock) X(difftime) X(mktime) X(localtime) X(gmtime) X(asctime) X(ctime) X(strftime)   \
    X(setlocale)

#define ENUM(n) F_##n,
#define NAME(n) #n,
enum { FUNCS(ENUM) F_COUNT };
const char *const stdc_names[] = { FUNCS(NAME) };
const int stdc_count = F_COUNT;

int stdc_data_symbol(const char *name)
{
    static const struct { const char *name; int at; } data[] = { { "errno", STDC_ERRNO }, { "_iob", STDC_IOB } };
    for (unsigned i = 0; i < sizeof data / sizeof data[0]; i++) {
        const char *a = name, *b = data[i].name;
        while (*a && *a == *b)
            a++, b++;
        if (*a == *b)
            return data[i].at;
    }
    return -1;
}

/* ---- the application's memory ---- */
static void bad(struct stdc *s, uint32_t a)
{
    if (!s->fault) {
        s->fault = true;
        s->fault_at = a;
    }
}

static bool ok(struct stdc *s, uint32_t a, uint32_t n)
{
    if (a < s->os.size && n <= s->os.size - a)
        return true;
    bad(s, a);
    return false;
}

static uint32_t g8(struct stdc *s, uint32_t a)
{
    if (a >= s->os.size) {
        bad(s, a);
        return 0;
    }
    return s->os.mem[a];
}

static void p8(struct stdc *s, uint32_t a, uint32_t v)
{
    if (a >= s->os.size) {
        bad(s, a);
        return;
    }
    s->os.mem[a] = (uint8_t)v;
}

static uint32_t g32(struct stdc *s, uint32_t a)
{
    if (!ok(s, a, 4))
        return 0;
    const uint8_t *p = s->os.mem + a;
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void p16(struct stdc *s, uint32_t a, uint32_t v)
{
    if (!ok(s, a, 2))
        return;
    s->os.mem[a] = (uint8_t)(v >> 8);
    s->os.mem[a + 1] = (uint8_t)v;
}

static void p32(struct stdc *s, uint32_t a, uint32_t v)
{
    if (!ok(s, a, 4))
        return;
    uint8_t *p = s->os.mem + a;
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* a C string of the application's, copied (cut short at cap - 1) */
static void gstr(struct stdc *s, uint32_t a, char *buf, int cap)
{
    int n = 0;
    for (uint32_t c; n < cap - 1 && (c = g8(s, a + (uint32_t)n)); n++)
        buf[n] = (char)c;
    buf[n] = 0;
}

static void set_errno(struct stdc *s, int e)
{
    p32(s, s->data + STDC_ERRNO, (uint32_t)e);
}

static uint32_t hstrlen(const char *t)
{
    uint32_t n = 0;
    while (t[n])
        n++;
    return n;
}

/* the arguments: r3-r10, then the caller's parameter area */
struct args {
    struct stdc *s;
    uint32_t r[8];
    uint32_t sp;
};

static uint32_t arg(const struct args *a, int i)
{
    return i < 8 ? a->r[i] : g32(a->s, a->sp + 24 + 4 * (uint32_t)i);
}

/* ---- characters (the C locale) ---- */
static bool c_space(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static bool c_digit(int c) { return c >= '0' && c <= '9'; }
static bool c_upper(int c) { return c >= 'A' && c <= 'Z'; }
static bool c_lower(int c) { return c >= 'a' && c <= 'z'; }
static bool c_alpha(int c) { return c_upper(c) || c_lower(c); }
static bool c_xdigit(int c) { return c_digit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }
static bool c_print(int c) { return c >= 32 && c < 127; }
static int c_tolower(int c) { return c_upper(c) ? c + 32 : c; }

/* ---- big numbers, for exact decimal conversions ---- */
static void bn_set(struct stdc_bn *x, uint64_t v)
{
    x->n = 0;
    while (v) {
        x->w[x->n++] = (uint32_t)v;
        v >>= 32;
    }
}

static void bn_copy(struct stdc_bn *d, const struct stdc_bn *x)
{
    d->n = x->n;
    for (int i = 0; i < x->n; i++)
        d->w[i] = x->w[i];
}

static void bn_mul_add(struct stdc_bn *x, uint32_t m, uint32_t add)
{
    uint64_t c = add;
    for (int i = 0; i < x->n; i++) {
        uint64_t t = (uint64_t)x->w[i] * m + c;
        x->w[i] = (uint32_t)t;
        c = t >> 32;
    }
    if (c && x->n < STDC_BN)
        x->w[x->n++] = (uint32_t)c;
}

static void bn_pow5(struct stdc_bn *x, unsigned e)
{
    static const uint32_t p5[] = { 1, 5, 25, 125, 625, 3125, 15625, 78125, 390625, 1953125, 9765625,
                                   48828125, 244140625, 1220703125 };
    for (; e >= 13; e -= 13)
        bn_mul_add(x, p5[13], 0);
    if (e)
        bn_mul_add(x, p5[e], 0);
}

static void bn_shl(struct stdc_bn *x, unsigned bits)
{
    if (!x->n || !bits)
        return;
    unsigned wd = bits / 32, b = bits % 32;
    int n = x->n + (int)wd + 1;
    if (n > STDC_BN)
        n = STDC_BN;
    for (int i = n - 1; i >= 0; i--) {
        int j = i - (int)wd;
        uint32_t hi = j >= 0 && j < x->n ? x->w[j] : 0;
        uint32_t lo = j - 1 >= 0 && j - 1 < x->n ? x->w[j - 1] : 0;
        x->w[i] = b ? (hi << b | lo >> (32 - b)) : hi;
    }
    x->n = n;
    while (x->n && !x->w[x->n - 1])
        x->n--;
}

static void bn_shr1(struct stdc_bn *x)
{
    for (int i = 0; i < x->n; i++)
        x->w[i] = x->w[i] >> 1 | (i + 1 < x->n ? x->w[i + 1] << 31 : 0);
    while (x->n && !x->w[x->n - 1])
        x->n--;
}

static int bn_cmp(const struct stdc_bn *a, const struct stdc_bn *b)
{
    if (a->n != b->n)
        return a->n < b->n ? -1 : 1;
    for (int i = a->n - 1; i >= 0; i--)
        if (a->w[i] != b->w[i])
            return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}

static void bn_sub(struct stdc_bn *a, const struct stdc_bn *b)   /* a >= b */
{
    uint64_t borrow = 0;
    for (int i = 0; i < a->n; i++) {
        uint64_t t = (uint64_t)a->w[i] - (i < b->n ? b->w[i] : 0) - borrow;
        a->w[i] = (uint32_t)t;
        borrow = t >> 63;
    }
    while (a->n && !a->w[a->n - 1])
        a->n--;
}

static int bn_bits(const struct stdc_bn *x)
{
    if (!x->n)
        return 0;
    uint32_t top = x->w[x->n - 1];
    int b = 0;
    while (top) {
        b++;
        top >>= 1;
    }
    return 32 * (x->n - 1) + b;
}

static uint32_t bn_div_small(struct stdc_bn *x, uint32_t d)
{
    uint64_t r = 0;
    for (int i = x->n - 1; i >= 0; i--) {
        uint64_t t = r << 32 | x->w[i];
        x->w[i] = (uint32_t)(t / d);
        r = t % d;
    }
    while (x->n && !x->w[x->n - 1])
        x->n--;
    return (uint32_t)r;
}

/* ---- doubles to text ---- */
/* The exact decimal digits of a finite, nonzero double's magnitude:
 * value = 0.DIGITS x 10^dp, without trailing zeros. */
static int exact_digits(struct stdc *s, uint64_t bits, int *dp)
{
    uint64_t m = bits & 0xFFFFFFFFFFFFFull;
    int e = (int)(bits >> 52 & 0x7FF);
    if (e)
        m |= 1ull << 52;
    else
        e = 1;
    e -= 1075;                                  /* value = m x 2^e */
    while (!(m & 1)) {
        m >>= 1;
        e++;
    }
    struct stdc_bn *x = &s->a;
    bn_set(x, m);
    int ten = 0;
    if (e >= 0)
        bn_shl(x, (unsigned)e);
    else {
        bn_pow5(x, (unsigned)-e);               /* m x 2^e = m x 5^-e x 10^e */
        ten = e;
    }
    uint32_t chunk[100];
    int nc = 0;
    while (x->n && nc < 100)
        chunk[nc++] = bn_div_small(x, 1000000000u);
    char *d = s->digits;
    int len = 0;
    for (int i = nc - 1; i >= 0; i--) {
        char t[9];
        uint32_t v = chunk[i];
        for (int k = 8; k >= 0; k--) {
            t[k] = (char)('0' + v % 10);
            v /= 10;
        }
        int k = 0;
        if (i == nc - 1)
            while (k < 8 && t[k] == '0')
                k++;
        for (; k < 9; k++)
            d[len++] = t[k];
    }
    *dp = len + ten;
    while (len > 1 && d[len - 1] == '0')
        len--;
    return len;
}

/* Keep `keep` digits, rounding to nearest, ties to even. */
static int round_digits(char *d, int len, int keep, int *dp)
{
    if (keep >= len)
        return len;
    if (keep < 0)
        return 0;
    bool up;
    if (d[keep] != '5')
        up = d[keep] > '5';
    else {
        up = false;
        for (int i = keep + 1; i < len; i++)
            if (d[i] != '0')
                up = true;
        if (!up)
            up = keep > 0 && ((d[keep - 1] - '0') & 1);
    }
    len = keep;
    if (up) {
        int i = keep - 1;
        while (i >= 0 && d[i] == '9')
            d[i--] = '0';
        if (i >= 0)
            d[i]++;
        else {
            for (int j = len; j > 0; j--)
                d[j] = d[j - 1];
            d[0] = '1';
            len++;
            (*dp)++;
        }
    }
    while (len > 0 && d[len - 1] == '0')
        len--;
    return len;
}

/* The text of |bits| for %e, %f or %g (upper case for E, F, G), without
 * sign or padding. Returns its length. */
int stdc_format_double(struct stdc *s, char *out, int cap, uint64_t bits, char conv, int prec, bool alt)
{
    bool upper = conv >= 'A' && conv <= 'Z';
    char c = (char)c_tolower(conv);
    int n = 0;
#define OUT(ch) do { if (n < cap - 1) out[n++] = (ch); } while (0)
    bits &= ~(1ull << 63);
    if ((bits >> 52) == 0x7FF) {
        const char *t = bits & 0xFFFFFFFFFFFFFull ? "nan" : "inf";
        for (int i = 0; i < 3; i++)
            OUT(upper ? (char)(t[i] - 32) : t[i]);
        out[n] = 0;
        return n;
    }
    if (prec < 0)
        prec = 6;
    if (prec > 1000)
        prec = 1000;
    char *d = s->digits;
    int dp = 1, len = bits ? exact_digits(s, bits, &dp) : 0;
    bool estyle = c == 'e', strip = false;
    int p = prec;
    if (c == 'g') {
        int P = prec ? prec : 1, X = 0;
        if (len) {
            len = round_digits(d, len, P, &dp);
            X = dp - 1;
        }
        if (P > X && X >= -4)
            p = P - 1 - X;
        else {
            estyle = true;
            p = P - 1;
        }
        strip = !alt;
    }
    int mark = -1;                              /* where the fraction starts */
    if (estyle) {
        if (len)
            len = round_digits(d, len, p + 1, &dp);
        int x = len ? dp - 1 : 0;
        OUT(len ? d[0] : '0');
        if (p > 0 || alt) {
            OUT('.');
            mark = n;
        }
        for (int k = 1; k <= p; k++)
            OUT(k < len ? d[k] : '0');
        if (strip && mark >= 0) {
            while (n > mark && out[n - 1] == '0')
                n--;
            if (n == mark)
                n--;
        }
        OUT(upper ? 'E' : 'e');
        OUT(x < 0 ? '-' : '+');
        if (x < 0)
            x = -x;
        char t[6];
        int k = 0;
        do {
            t[k++] = (char)('0' + x % 10);
            x /= 10;
        } while (x);
        if (k < 2)
            t[k++] = '0';
        while (k)
            OUT(t[--k]);
    } else {
        if (len)
            len = round_digits(d, len, dp + p, &dp);
        if (!len || dp <= 0)
            OUT('0');
        else
            for (int i = 0; i < dp; i++)
                OUT(i < len ? d[i] : '0');
        if (p > 0 || alt) {
            OUT('.');
            mark = n;
        }
        for (int k = 0; k < p; k++) {
            int i = dp + k;
            OUT(len && i >= 0 && i < len ? d[i] : '0');
        }
        if (strip && mark >= 0) {
            while (n > mark && out[n - 1] == '0')
                n--;
            if (n == mark)
                n--;
        }
    }
#undef OUT
    out[n] = 0;
    return n;
}

/* ---- text to doubles ---- */
struct txt {
    struct stdc *s;
    const char *h;              /* a string of Ninefold's, or */
    uint32_t g;                 /* one in the application's memory */
};

static int tc(const struct txt *t, uint32_t i)
{
    return t->h ? (uint8_t)t->h[i] : (int)g8(t->s, t->g + i);
}

static bool word_at(const struct txt *t, uint32_t i, const char *w)
{
    for (; *w; w++, i++)
        if (c_tolower(tc(t, i)) != *w)
            return false;
    return true;
}

#define MAXDIG 800

/* strtod: the double nearest the text (ties to even), and how many
 * characters it took (0: none). range: it overflowed or underflowed. */
static uint64_t scan_double(struct stdc *s, const struct txt *t, uint32_t *used, bool *range)
{
    uint32_t i = 0;
    *used = 0;
    *range = false;
    while (c_space(tc(t, i)))
        i++;
    uint64_t sign = 0;
    if (tc(t, i) == '+' || tc(t, i) == '-')
        sign = tc(t, i++) == '-' ? 1ull << 63 : 0;
    if (word_at(t, i, "inf")) {
        i += word_at(t, i, "infinity") ? 8 : 3;
        *used = i;
        return sign | 0x7FF0000000000000ull;
    }
    if (word_at(t, i, "nan")) {
        i += 3;
        if (tc(t, i) == '(') {
            uint32_t j = i + 1;
            while (c_alpha(tc(t, j)) || c_digit(tc(t, j)) || tc(t, j) == '_')
                j++;
            if (tc(t, j) == ')')
                i = j + 1;
        }
        *used = i;
        return sign | 0x7FF8000000000000ull;
    }
    char *d = s->digits;
    int nd = 0;
    long dexp = 0;
    bool any = false, sticky = false;
    for (int c; c_digit(c = tc(t, i)); i++) {
        any = true;
        if (c == '0' && !nd)
            continue;
        if (nd < MAXDIG)
            d[nd++] = (char)c;
        else {
            sticky |= c != '0';
            dexp++;
        }
    }
    if (tc(t, i) == '.') {
        uint32_t j = i + 1;
        bool frac = false;
        for (int c; c_digit(c = tc(t, j)); j++) {
            frac = true;
            if (c == '0' && !nd)
                dexp--;
            else if (nd < MAXDIG) {
                d[nd++] = (char)c;
                dexp--;
            } else
                sticky |= c != '0';
        }
        if (frac || any)
            i = j;
        any |= frac;
    }
    if (!any)
        return 0;
    if ((tc(t, i) | 32) == 'e') {
        uint32_t j = i + 1;
        bool neg = false;
        if (tc(t, j) == '+' || tc(t, j) == '-')
            neg = tc(t, j++) == '-';
        if (c_digit(tc(t, j))) {
            long x = 0;
            for (int c; c_digit(c = tc(t, j)); j++)
                if (x < 100000)
                    x = x * 10 + (c - '0');
            dexp += neg ? -x : x;
            i = j;
        }
    }
    *used = i;
    if (sticky) {                               /* digits past MAXDIG: they only break ties */
        d[nd++] = '1';
        dexp--;
    }
    while (nd && d[nd - 1] == '0') {
        nd--;
        dexp++;
    }
    if (!nd)
        return sign;
    if (nd + dexp > 310) {
        *range = true;
        return sign | 0x7FF0000000000000ull;
    }
    if (nd + dexp < -324) {
        *range = true;
        return sign;
    }
    struct stdc_bn *num = &s->a, *den = &s->b, *A = &s->c, *B = &s->d;
    bn_set(num, 0);
    for (int k = 0; k < nd;) {
        uint32_t chunk = 0, mul = 1;
        for (int j = 0; j < 9 && k < nd; j++, k++) {
            chunk = chunk * 10 + (uint32_t)(d[k] - '0');
            mul *= 10;
        }
        if (!num->n)
            bn_set(num, chunk);
        else
            bn_mul_add(num, mul, chunk);
    }
    bn_set(den, 1);
    if (dexp >= 0) {
        bn_pow5(num, (unsigned)dexp);
        bn_shl(num, (unsigned)dexp);
    } else {
        bn_pow5(den, (unsigned)-dexp);
        bn_shl(den, (unsigned)-dexp);
    }
    /* q = num x 2^sh / den, with 53 bits (fewer for a denormal) */
    int sh = 52 - (bn_bits(num) - bn_bits(den));
    uint64_t q;
    for (int pass = 0;; pass++) {
        if (sh > 1074)
            sh = 1074;
        bn_copy(A, num);
        bn_copy(B, den);
        if (sh >= 0)
            bn_shl(A, (unsigned)sh);
        else
            bn_shl(B, (unsigned)-sh);
        bn_shl(B, 53);
        q = 0;
        for (int bit = 53; bit >= 0; bit--) {
            if (bit < 53)
                bn_shr1(B);
            if (bn_cmp(A, B) >= 0) {
                bn_sub(A, B);
                q |= 1ull << bit;
            }
        }
        if (q < (1ull << 52) && sh < 1074 && pass < 2) {
            sh++;
            continue;
        }
        break;
    }
    bool inexact = A->n != 0;
    bn_shl(A, 1);
    int c = bn_cmp(A, B);
    if (c > 0 || (c == 0 && (q & 1)))
        q++;
    if (q == (1ull << 53)) {
        q >>= 1;
        sh--;
    }
    if (sh == 1074 && q < (1ull << 52)) {
        if (!q || inexact)
            *range = true;
        return sign | q;
    }
    int e = 52 - sh + 1023;
    if (e >= 2047) {
        *range = true;
        return sign | 0x7FF0000000000000ull;
    }
    return sign | (uint64_t)e << 52 | (q & 0xFFFFFFFFFFFFFull);
}

uint64_t stdc_strtod_text(struct stdc *s, const char *text, int *used, bool *range)
{
    struct txt t = { s, text, 0 };
    uint32_t u;
    uint64_t r = scan_double(s, &t, &u, range);
    *used = (int)u;
    return r;
}

/* The single nearest a double (ties to even), for scanf's %f. */
uint32_t stdc_double_to_single(uint64_t d)
{
    uint32_t sign = (uint32_t)(d >> 32) & 0x80000000u;
    int e = (int)(d >> 52 & 0x7FF);
    uint64_t m = d & 0xFFFFFFFFFFFFFull;
    if (e == 0x7FF)
        return m ? sign | 0x7FC00000u | (uint32_t)(m >> 29) : sign | 0x7F800000u;
    if (!e)
        return sign;                            /* a double denormal is far below a single's */
    m |= 1ull << 52;
    int fe = e - 1023 + 127;
    if (fe >= 255)
        return sign | 0x7F800000u;
    int shift = fe >= 1 ? 29 : 29 + 1 - fe;
    if (shift >= 64)
        return sign;
    uint64_t keep = m >> shift, rem = m & ((1ull << shift) - 1), half = 1ull << (shift - 1);
    if (rem > half || (rem == half && (keep & 1)))
        keep++;
    if (fe >= 1) {
        if (keep == (1ull << 24)) {
            keep >>= 1;
            if (++fe >= 255)
                return sign | 0x7F800000u;
        }
        return sign | (uint32_t)fe << 23 | ((uint32_t)keep & 0x7FFFFF);
    }
    return sign | (uint32_t)keep;               /* 2^23 is the smallest normal, as it should be */
}

static uint64_t int_to_double(int64_t v)
{
    if (!v)
        return 0;
    uint64_t sign = v < 0 ? 1ull << 63 : 0, m = v < 0 ? (uint64_t)-v : (uint64_t)v;
    int top = 63;
    while (!(m >> top))
        top--;
    if (top <= 52)
        m <<= 52 - top;
    else {                                      /* round to nearest, ties to even */
        int sh = top - 52;
        uint64_t rem = m & ((1ull << sh) - 1), half = 1ull << (sh - 1);
        m >>= sh;
        if (rem > half || (rem == half && (m & 1)))
            m++;
        if (m >> 53) {
            m >>= 1;
            top++;
        }
    }
    return sign | (uint64_t)(top + 1023) << 52 | (m & 0xFFFFFFFFFFFFFull);
}

/* ---- integers from text ---- */
/* strtol / strtoul. Returns the characters taken (0: no number). */
static uint32_t scan_int(const struct txt *t, int base, bool is_signed, uint32_t *out, bool *range)
{
    uint32_t i = 0;
    *out = 0;
    *range = false;
    while (c_space(tc(t, i)))
        i++;
    bool neg = false;
    if (tc(t, i) == '+' || tc(t, i) == '-')
        neg = tc(t, i++) == '-';
    if ((base == 0 || base == 16) && tc(t, i) == '0' && (tc(t, i + 1) | 32) == 'x' && c_xdigit(tc(t, i + 2))) {
        i += 2;
        base = 16;
    } else if (!base)
        base = tc(t, i) == '0' ? 8 : 10;
    if (base < 2 || base > 36)
        return 0;
    uint32_t start = i;
    uint64_t acc = 0;
    bool over = false;
    for (;;) {
        int c = tc(t, i), v = c_digit(c) ? c - '0' : c_alpha(c) ? c_tolower(c) - 'a' + 10 : 99;
        if (v >= base)
            break;
        if (!over) {
            acc = acc * (uint64_t)base + (uint64_t)v;
            if (acc > 0xFFFFFFFFull)
                over = true;
        }
        i++;
    }
    if (i == start)
        return 0;
    if (is_signed) {
        uint64_t limit = neg ? 0x80000000ull : 0x7FFFFFFFull;
        if (over || acc > limit) {
            *range = true;
            *out = neg ? 0x80000000u : 0x7FFFFFFFu;
        } else
            *out = neg ? (uint32_t)-(int64_t)acc : (uint32_t)acc;
    } else if (over) {
        *range = true;
        *out = 0xFFFFFFFFu;
    } else
        *out = neg ? (uint32_t)-(uint32_t)acc : (uint32_t)acc;
    return i;
}

/* ---- files ---- */
static uint32_t file_ptr(struct stdc *s, int k)
{
    return s->data + STDC_IOB + STDC_FILE_SIZE * (uint32_t)k;
}

static int file_of(struct stdc *s, uint32_t fp)
{
    uint32_t base = s->data + STDC_IOB;
    if (fp < base || (fp - base) % STDC_FILE_SIZE || (fp - base) / STDC_FILE_SIZE >= STDC_FILES)
        return -1;
    int k = (int)((fp - base) / STDC_FILE_SIZE);
    return s->f[k].used ? k : -1;
}

static void con_flush(struct stdc *s, int which)
{
    if (!s->conlen[which])
        return;
    s->con[which][s->conlen[which]] = 0;
    if (s->os.console)
        s->os.console(s->os.ctx, which + 1, s->con[which]);
    s->conlen[which] = 0;
}

static void con_put(struct stdc *s, int which, int c)
{
    if (c == 13 || c == 10) {
        if (!s->conlen[which]) {
            s->con[which][0] = 0;
            if (s->os.console)
                s->os.console(s->os.ctx, which + 1, "");
            return;
        }
        con_flush(s, which);
        return;
    }
    s->con[which][s->conlen[which]++] = (char)c;
    if (s->conlen[which] >= (int)sizeof s->con[0] - 1)
        con_flush(s, which);
}

static bool file_flush(struct stdc *s, int k)
{
    struct stdc_file *f = &s->f[k];
    if (f->con >= 2) {
        con_flush(s, f->con - 2);
        return true;
    }
    if (!f->writing)
        return true;
    bool good = true;
    if (f->len) {
        int e = s->os.write(s->os.ctx, f->ref, f->pos, f->buf, f->len);
        if (e) {
            f->err = true;
            set_errno(s, e);
            good = false;
        } else
            f->pos += f->len;
    }
    f->len = f->at = 0;
    f->writing = false;
    return good;
}

static int fget(struct stdc *s, int k)
{
    struct stdc_file *f = &s->f[k];
    if (f->unget >= 0) {
        int c = f->unget;
        f->unget = -1;
        return c;
    }
    if (!f->rd) {
        f->err = true;
        set_errno(s, STDC_EBADF);
        return -1;
    }
    if (f->con) {
        f->eof = true;                          /* there is no keyboard input to read */
        return -1;
    }
    if (f->writing && !file_flush(s, k))
        return -1;
    if (f->at >= f->len) {
        f->pos += f->len;
        f->len = f->at = 0;
        uint32_t got = 0;
        int e = s->os.read(s->os.ctx, f->ref, f->pos, f->buf, STDC_BUF, &got);
        if (e) {
            f->err = true;
            set_errno(s, e);
            return -1;
        }
        if (!got) {
            f->eof = true;
            return -1;
        }
        f->len = got;
    }
    return (int)g8(s, f->buf + f->at++);
}

static int fput(struct stdc *s, int k, int c)
{
    struct stdc_file *f = &s->f[k];
    c &= 0xFF;
    if (!f->wr) {
        f->err = true;
        set_errno(s, STDC_EBADF);
        return -1;
    }
    if (f->con) {
        con_put(s, f->con - 2, c);
        return c;
    }
    if (!f->writing) {
        f->pos += f->at;
        f->len = f->at = 0;
        f->unget = -1;
        f->writing = true;
        if (f->app) {
            uint32_t eof;
            if (!s->os.get_eof(s->os.ctx, f->ref, &eof))
                f->pos = eof;
        }
    }
    p8(s, f->buf + f->len++, (uint32_t)c);
    if (f->len >= STDC_BUF && !file_flush(s, k))
        return -1;
    return c;
}

static int32_t file_tell(struct stdc *s, int k)
{
    struct stdc_file *f = &s->f[k];
    if (f->con)
        return 0;
    if (f->writing)
        return (int32_t)(f->pos + f->len);
    return (int32_t)(f->pos + f->at) - (f->unget >= 0 ? 1 : 0);
}

static int file_seek(struct stdc *s, int k, int32_t off, int whence)
{
    struct stdc_file *f = &s->f[k];
    if (f->con)
        return 0;
    int64_t base;
    if (whence == 0)
        base = 0;
    else if (whence == 1)
        base = file_tell(s, k);
    else if (whence == 2) {
        if (!file_flush(s, k))
            return -1;
        uint32_t eof;
        int e = s->os.get_eof(s->os.ctx, f->ref, &eof);
        if (e) {
            set_errno(s, e);
            return -1;
        }
        base = eof;
    } else {
        set_errno(s, STDC_EINVAL);
        return -1;
    }
    int64_t to = base + off;
    if (to < 0) {
        set_errno(s, STDC_EINVAL);
        return -1;
    }
    if (!file_flush(s, k))
        return -1;
    f->pos = (uint32_t)to;
    f->len = f->at = 0;
    f->unget = -1;
    f->eof = false;
    return 0;
}

static int file_close(struct stdc *s, int k)
{
    struct stdc_file *f = &s->f[k];
    int r = file_flush(s, k) ? 0 : -1;
    if (!f->con) {
        int e = s->os.close(s->os.ctx, f->ref);
        if (e && !r) {
            set_errno(s, e);
            r = -1;
        }
        if (f->buf)
            s->os.dispose(s->os.ctx, f->buf);
    }
    *f = (struct stdc_file){ .unget = -1 };
    return r;
}

/* fopen into slot k */
static uint32_t file_open(struct stdc *s, int k, uint32_t name, uint32_t mode)
{
    char path[256], m[8];
    gstr(s, name, path, sizeof path);
    gstr(s, mode, m, sizeof m);
    int how;
    switch (m[0]) {
    case 'r': how = STDC_OPEN_READ; break;
    case 'w': how = STDC_OPEN_WRITE | STDC_OPEN_CREATE | STDC_OPEN_TRUNC; break;
    case 'a': how = STDC_OPEN_WRITE | STDC_OPEN_CREATE; break;
    default:
        set_errno(s, STDC_EINVAL);
        return 0;
    }
    for (int i = 1; m[i]; i++)
        if (m[i] == '+')
            how |= STDC_OPEN_READ | STDC_OPEN_WRITE;
    if (!path[0]) {
        set_errno(s, STDC_ENOENT);
        return 0;
    }
    uint32_t buf = s->os.alloc(s->os.ctx, STDC_BUF);
    if (!buf) {
        set_errno(s, STDC_ENOMEM);
        return 0;
    }
    int32_t ref;
    int e = s->os.open(s->os.ctx, path, how, &ref);
    if (e) {
        s->os.dispose(s->os.ctx, buf);
        set_errno(s, e);
        return 0;
    }
    s->f[k] = (struct stdc_file){
        .used = true, .rd = how & STDC_OPEN_READ, .wr = how & STDC_OPEN_WRITE, .app = m[0] == 'a',
        .unget = -1, .ref = ref, .buf = buf,
    };
    uint32_t fp = file_ptr(s, k);
    for (uint32_t i = 0; i < STDC_FILE_SIZE; i++)
        p8(s, fp + i, 0);
    p16(s, fp + 20, (uint32_t)k);
    return fp;
}

/* ---- printf ---- */
struct sink {
    struct stdc *s;
    int file;                   /* -1: into memory */
    uint32_t buf, room;         /* memory: where, and how many characters fit (before the 0) */
    uint32_t n;
    bool err;
};

static void put(struct sink *o, int c)
{
    if (o->file < 0) {
        if (o->n < o->room)
            p8(o->s, o->buf + o->n, (uint32_t)c);
    } else if (fput(o->s, o->file, c) < 0)
        o->err = true;
    o->n++;
}

static void put_n(struct sink *o, int c, int n)
{
    while (n-- > 0)
        put(o, c);
}

struct va {
    const struct args *a;
    int slot;                   /* the next argument slot, or */
    uint32_t ptr;               /* a va_list (mem) */
    bool mem;
};

static uint32_t va32(struct va *v)
{
    if (v->mem) {
        uint32_t x = g32(v->a->s, v->ptr);
        v->ptr += 4;
        return x;
    }
    return arg(v->a, v->slot++);
}

static uint64_t va64(struct va *v)
{
    uint64_t hi = va32(v);
    return hi << 32 | va32(v);
}

enum { FL_LEFT = 1, FL_PLUS = 2, FL_SPACE = 4, FL_ALT = 8, FL_ZERO = 16 };

static void emit_padded(struct sink *o, const char *prefix, int zeros, const char *body, int blen, int flags,
                        int width)
{
    int plen = (int)hstrlen(prefix), total = plen + zeros + blen;
    if (!(flags & FL_LEFT))
        put_n(o, ' ', width - total);
    for (int i = 0; i < plen; i++)
        put(o, prefix[i]);
    put_n(o, '0', zeros);
    for (int i = 0; i < blen; i++)
        put(o, body[i]);
    if (flags & FL_LEFT)
        put_n(o, ' ', width - total);
}

static void emit_int(struct sink *o, uint64_t mag, bool neg, int base, bool upper, int flags, int width,
                     int prec, bool is_signed)
{
    char t[24], body[24];
    int nd = 0;
    uint64_t m = mag;
    if (!(prec == 0 && m == 0))
        do {
            int dgt = (int)(m % (uint64_t)base);
            t[nd++] = (char)(dgt < 10 ? '0' + dgt : (upper ? 'A' : 'a') + dgt - 10);
            m /= (uint64_t)base;
        } while (m);
    for (int i = 0; i < nd; i++)
        body[i] = t[nd - 1 - i];
    char prefix[4] = { 0 };
    if (is_signed) {
        if (neg)
            prefix[0] = '-';
        else if (flags & FL_PLUS)
            prefix[0] = '+';
        else if (flags & FL_SPACE)
            prefix[0] = ' ';
    }
    if ((flags & FL_ALT) && base == 16 && mag) {
        prefix[0] = '0';
        prefix[1] = upper ? 'X' : 'x';
    }
    int zeros = prec > nd ? prec - nd : 0;
    if ((flags & FL_ALT) && base == 8 && !zeros && (nd == 0 || body[0] != '0'))
        zeros = 1;
    if ((flags & FL_ZERO) && !(flags & FL_LEFT) && prec < 0) {
        int total = (int)hstrlen(prefix) + zeros + nd;
        if (width > total)
            zeros += width - total;
    }
    emit_padded(o, prefix, zeros, body, nd, flags, width);
}

static void format(struct sink *o, uint32_t fmt, struct va *v)
{
    struct stdc *s = o->s;
    for (;;) {
        int c = (int)g8(s, fmt++);
        if (!c || s->fault)
            return;
        if (c != '%') {
            put(o, c);
            continue;
        }
        int flags = 0, width = 0, prec = -1;
        for (;; fmt++) {
            c = (int)g8(s, fmt);
            if (c == '-') flags |= FL_LEFT;
            else if (c == '+') flags |= FL_PLUS;
            else if (c == ' ') flags |= FL_SPACE;
            else if (c == '#') flags |= FL_ALT;
            else if (c == '0') flags |= FL_ZERO;
            else break;
        }
        if (g8(s, fmt) == '*') {
            fmt++;
            width = (int32_t)va32(v);
            if (width < 0) {
                flags |= FL_LEFT;
                width = -width;
            }
        } else
            while (c_digit((int)g8(s, fmt)))
                width = width * 10 + (int)g8(s, fmt++) - '0';
        if (g8(s, fmt) == '.') {
            fmt++;
            prec = 0;
            if (g8(s, fmt) == '*') {
                fmt++;
                prec = (int32_t)va32(v);
                if (prec < 0)
                    prec = -1;
            } else
                while (c_digit((int)g8(s, fmt)))
                    prec = prec * 10 + (int)g8(s, fmt++) - '0';
        }
        if (width > 100000)
            width = 100000;
        int len = 0;                            /* 1 hh, 2 h, 3 l, 4 ll / q, 5 L */
        for (;; fmt++) {
            c = (int)g8(s, fmt);
            if (c == 'h') len = len == 2 ? 1 : 2;
            else if (c == 'l') len = len == 3 ? 4 : 3;
            else if (c == 'q') len = 4;
            else if (c == 'L') len = 5;
            else if (c == 'j' || c == 'z' || c == 't') len = 3;
            else break;
        }
        c = (int)g8(s, fmt++);
        switch (c) {
        case 'd': case 'i': {
            int64_t x;
            if (len == 4)
                x = (int64_t)va64(v);
            else {
                x = (int32_t)va32(v);
                if (len == 1) x = (int8_t)x;
                else if (len == 2) x = (int16_t)x;
            }
            emit_int(o, x < 0 ? (uint64_t)0 - (uint64_t)x : (uint64_t)x, x < 0, 10, false, flags, width, prec, true);
            break;
        }
        case 'u': case 'o': case 'x': case 'X': {
            uint64_t x;
            if (len == 4)
                x = va64(v);
            else {
                x = va32(v);
                if (len == 1) x = (uint8_t)x;
                else if (len == 2) x = (uint16_t)x;
            }
            emit_int(o, x, false, c == 'u' ? 10 : c == 'o' ? 8 : 16, c == 'X', flags, width, prec, false);
            break;
        }
        case 'p':
            emit_int(o, va32(v), false, 16, false, flags | FL_ALT, width, prec, false);
            break;
        case 'c': {
            char ch = (char)va32(v);
            emit_padded(o, "", 0, &ch, 1, flags, width);
            break;
        }
        case 's': {
            uint32_t a = va32(v);
            if (!a) {
                emit_padded(o, "", 0, "(null)", prec >= 0 && prec < 6 ? prec : 6, flags, width);
                break;
            }
            int n = 0;
            while ((prec < 0 || n < prec) && g8(s, a + (uint32_t)n) && !s->fault)
                n++;
            if (!(flags & FL_LEFT))
                put_n(o, ' ', width - n);
            for (int i = 0; i < n; i++)
                put(o, (int)g8(s, a + (uint32_t)i));
            if (flags & FL_LEFT)
                put_n(o, ' ', width - n);
            break;
        }
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': {
            uint64_t bits = va64(v);
            bool neg = bits >> 63, finite = (bits >> 52 & 0x7FF) != 0x7FF;
            int n = stdc_format_double(s, s->num, (int)sizeof s->num, bits, (char)c, prec, flags & FL_ALT);
            char prefix[2] = { 0 };
            prefix[0] = neg ? '-' : (flags & FL_PLUS) ? '+' : (flags & FL_SPACE) ? ' ' : 0;
            int zeros = 0;
            if ((flags & FL_ZERO) && !(flags & FL_LEFT) && finite) {
                int total = (prefix[0] ? 1 : 0) + n;
                if (width > total)
                    zeros = width - total;
            }
            emit_padded(o, prefix, zeros, s->num, n, flags, width);
            break;
        }
        case 'n': {
            uint32_t a = va32(v);
            if (len == 1) p8(s, a, o->n);
            else if (len == 2) p16(s, a, o->n);
            else if (len == 4) { p32(s, a, 0); p32(s, a + 4, o->n); }
            else p32(s, a, o->n);
            break;
        }
        case '%':
            put(o, '%');
            break;
        case 0:
            return;
        default:                                /* not a conversion: as it stands */
            put(o, '%');
            put(o, c);
        }
    }
}

/* sprintf and the rest into memory (room: what fits before the 0) */
static uint32_t print_mem(struct stdc *s, uint32_t buf, uint32_t room, bool terminate, uint32_t fmt, struct va *v)
{
    struct sink o = { s, -1, buf, room, 0, false };
    format(&o, fmt, v);
    if (terminate)
        p8(s, buf + (o.n < room ? o.n : room), 0);
    return o.n;
}

static uint32_t print_file(struct stdc *s, uint32_t fp, uint32_t fmt, struct va *v)
{
    int k = file_of(s, fp);
    if (k < 0) {
        set_errno(s, STDC_EBADF);
        return (uint32_t)-1;
    }
    struct sink o = { s, k, 0, 0, 0, false };
    format(&o, fmt, v);
    if (s->f[k].con == 3)
        con_flush(s, 1);                        /* stderr isn't buffered */
    return o.err ? (uint32_t)-1 : o.n;
}

/* ---- scanf ---- */
struct in {
    struct stdc *s;
    int file;                   /* -1: a string */
    uint32_t str, pos;
    int la;                     /* a character looked at and not yet taken; -2 none */
    uint32_t n;                 /* characters taken */
};

static int in_peek(struct in *i)
{
    if (i->la == -2) {
        if (i->file >= 0)
            i->la = fget(i->s, i->file);
        else {
            uint32_t c = g8(i->s, i->str + i->pos);
            i->la = c ? (int)c : -1;
        }
    }
    return i->la;
}

static void in_take(struct in *i)
{
    if (in_peek(i) >= 0) {
        i->n++;
        if (i->file < 0)
            i->pos++;
    }
    i->la = -2;
}

/* the characters of a number, as many as fit its form, into buf */
static int collect_int(struct in *in, char *buf, int width, int base)
{
    int n = 0, c = in_peek(in);
    if ((c == '+' || c == '-') && n < width) {
        buf[n++] = (char)c;
        in_take(in);
    }
    c = in_peek(in);
    if ((base == 0 || base == 16) && c == '0' && n < width) {
        buf[n++] = '0';
        in_take(in);
        c = in_peek(in);
        if ((c | 32) == 'x' && n < width) {
            buf[n++] = (char)c;
            in_take(in);
            base = 16;
        } else if (!base)
            base = 8;
    }
    if (!base)
        base = 10;
    for (;;) {
        c = in_peek(in);
        int v = c_digit(c) ? c - '0' : c_alpha(c) ? c_tolower(c) - 'a' + 10 : 99;
        if (v >= base || n >= width || n >= 62)
            break;
        buf[n++] = (char)c;
        in_take(in);
    }
    buf[n] = 0;
    return n;
}

static int collect_float(struct in *in, char *buf, int width, int cap)
{
    int n = 0, c = in_peek(in);
#define TAKE() do { buf[n++] = (char)c; in_take(in); c = in_peek(in); } while (0)
    if ((c == '+' || c == '-') && n < width)
        TAKE();
    if ((c | 32) == 'i' || (c | 32) == 'n') {   /* inf, infinity, nan */
        while (n < width && n < cap - 1 && c_alpha(c))
            TAKE();
        buf[n] = 0;
        return n;
    }
    while (n < width && n < cap - 1 && c_digit(c))
        TAKE();
    if (n < width && n < cap - 1 && c == '.') {
        TAKE();
        while (n < width && n < cap - 1 && c_digit(c))
            TAKE();
    }
    if (n < width && n < cap - 1 && (c | 32) == 'e') {
        TAKE();
        if (n < width && n < cap - 1 && (c == '+' || c == '-'))
            TAKE();
        while (n < width && n < cap - 1 && c_digit(c))
            TAKE();
    }
#undef TAKE
    buf[n] = 0;
    return n;
}

static void store_int(struct stdc *s, uint32_t a, uint64_t v, int len)
{
    if (len == 1) p8(s, a, (uint32_t)v);
    else if (len == 2) p16(s, a, (uint32_t)v);
    else if (len == 4) { p32(s, a, (uint32_t)(v >> 32)); p32(s, a + 4, (uint32_t)v); }
    else p32(s, a, (uint32_t)v);
}

static int scan(struct stdc *s, struct in *in, uint32_t fmt, struct va *v)
{
    int count = 0;
    bool converted = false;
    char buf[400];
    for (;;) {
        int c = (int)g8(s, fmt++);
        if (!c || s->fault)
            break;
        if (c_space(c)) {
            while (c_space(in_peek(in)))
                in_take(in);
            continue;
        }
        if (c != '%' || g8(s, fmt) == '%') {
            if (c == '%') {
                fmt++;
                while (c_space(in_peek(in)))
                    in_take(in);
            }
            if (in_peek(in) != c) {
                if (in_peek(in) < 0 && !converted)
                    count = -1;
                break;
            }
            in_take(in);
            continue;
        }
        bool skip = false;
        if (g8(s, fmt) == '*') {
            skip = true;
            fmt++;
        }
        int width = 0;
        while (c_digit((int)g8(s, fmt)))
            width = width * 10 + (int)g8(s, fmt++) - '0';
        int len = 0;
        for (;; fmt++) {
            c = (int)g8(s, fmt);
            if (c == 'h') len = len == 2 ? 1 : 2;
            else if (c == 'l') len = len == 3 ? 4 : 3;
            else if (c == 'q') len = 4;
            else if (c == 'L') len = 5;
            else break;
        }
        int conv = (int)g8(s, fmt++);
        if (!conv)
            break;
        if (conv == 'n') {
            if (!skip)
                store_int(s, va32(v), in->n, len);
            continue;
        }
        if (conv != 'c' && conv != '[')
            while (c_space(in_peek(in)))
                in_take(in);
        if (in_peek(in) < 0) {
            if (!converted)
                count = -1;
            break;
        }
        bool matched = true;
        switch (conv) {
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'p': {
            int base = conv == 'd' || conv == 'u' ? 10 : conv == 'i' ? 0 : conv == 'o' ? 8 : 16;
            int n = collect_int(in, buf, width ? width : 62, base);
            struct txt t = { s, buf, 0 };
            uint32_t val;
            bool range;
            uint64_t v64 = 0;
            if (len == 4) {                     /* long long: the 64-bit value */
                uint32_t i = 0;
                bool neg = false;
                if (buf[i] == '+' || buf[i] == '-')
                    neg = buf[i++] == '-';
                int b = base;
                if ((b == 0 || b == 16) && buf[i] == '0' && (buf[i + 1] | 32) == 'x') {
                    i += 2;
                    b = 16;
                } else if (!b)
                    b = buf[i] == '0' ? 8 : 10;
                uint32_t start = i;
                for (; buf[i]; i++) {
                    int d = c_digit(buf[i]) ? buf[i] - '0' : c_tolower(buf[i]) - 'a' + 10;
                    v64 = v64 * (uint64_t)b + (uint64_t)d;
                }
                if (i == start)
                    matched = false;
                if (neg)
                    v64 = (uint64_t)0 - v64;
            } else if (!n || scan_int(&t, base, conv == 'd' || conv == 'i', &val, &range) != (uint32_t)n)
                matched = false;
            else
                v64 = val;
            if (matched && !skip)
                store_int(s, va32(v), v64, len);
            break;
        }
        case 'e': case 'f': case 'g': case 'E': case 'G': case 'a': {
            int n = collect_float(in, buf, width ? width : (int)sizeof buf - 1, (int)sizeof buf);
            int used;
            bool range;
            uint64_t d = n ? stdc_strtod_text(s, buf, &used, &range) : 0;
            if (!n || used != n)
                matched = false;
            else if (!skip) {
                uint32_t a = va32(v);
                if (len == 3 || len == 5) {
                    p32(s, a, (uint32_t)(d >> 32));
                    p32(s, a + 4, (uint32_t)d);
                } else
                    p32(s, a, stdc_double_to_single(d));
            }
            break;
        }
        case 's': {
            uint32_t a = skip ? 0 : va32(v);
            int n = 0;
            while (in_peek(in) >= 0 && !c_space(in_peek(in)) && (!width || n < width)) {
                if (!skip)
                    p8(s, a + (uint32_t)n, (uint32_t)in_peek(in));
                in_take(in);
                n++;
            }
            if (!skip)
                p8(s, a + (uint32_t)n, 0);
            break;
        }
        case 'c': {
            uint32_t a = skip ? 0 : va32(v);
            int want = width ? width : 1, n = 0;
            while (n < want && in_peek(in) >= 0) {
                if (!skip)
                    p8(s, a + (uint32_t)n, (uint32_t)in_peek(in));
                in_take(in);
                n++;
            }
            if (n < want)
                matched = false;
            break;
        }
        case '[': {
            bool set[256] = { false }, invert = false;
            if (g8(s, fmt) == '^') {
                invert = true;
                fmt++;
            }
            int first = 1;
            for (;;) {
                int ch = (int)g8(s, fmt);
                if (!ch)
                    break;
                fmt++;
                if (ch == ']' && !first)
                    break;
                first = 0;
                if (g8(s, fmt) == '-' && g8(s, fmt + 1) && g8(s, fmt + 1) != ']') {
                    int to = (int)g8(s, fmt + 1);
                    for (int x = ch; x <= to; x++)
                        set[x] = true;
                    fmt += 2;
                } else
                    set[ch] = true;
            }
            uint32_t a = skip ? 0 : va32(v);
            int n = 0;
            while (in_peek(in) >= 0 && set[in_peek(in)] != invert && (!width || n < width)) {
                if (!skip)
                    p8(s, a + (uint32_t)n, (uint32_t)in_peek(in));
                in_take(in);
                n++;
            }
            if (!n)
                matched = false;
            else if (!skip)
                p8(s, a + (uint32_t)n, 0);
            break;
        }
        default:
            matched = false;
        }
        if (!matched)
            break;
        converted = true;
        if (!skip)
            count++;
    }
    if (in->file >= 0 && in->la >= 0)
        s->f[in->file].unget = (int16_t)in->la;  /* the character looked at goes back */
    return count;
}

/* ---- time ---- */
static const char *const wday_name[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *const mon_name[] = { "January", "February", "March", "April", "May", "June", "July",
                                        "August", "September", "October", "November", "December" };

/* days since 1 January 1904 of a date (proleptic Gregorian) */
static int64_t days_of(int64_t y, int64_t m, int64_t d)    /* m 1-12 */
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468 - (-24107);          /* 1970 is day 0 there; 1904 is day -24107 */
}


struct tmv { int32_t sec, min, hour, mday, mon, year, wday, yday, isdst; };

static void tm_of(uint32_t t, struct tmv *tm)
{
    int64_t days = t / 86400, rem = t % 86400;
    tm->hour = (int32_t)(rem / 3600);
    tm->min = (int32_t)(rem / 60 % 60);
    tm->sec = (int32_t)(rem % 60);
    tm->wday = (int32_t)((days + 5) % 7);                   /* 1 January 1904 was a Friday */
    int64_t y = 1904 + days / 366;
    while (days_of(y + 1, 1, 1) <= days)
        y++;
    tm->yday = (int32_t)(days - days_of(y, 1, 1));
    int m = 1;
    while (m < 12 && days_of(y, m + 1, 1) <= days)
        m++;
    tm->mon = m - 1;
    tm->mday = (int32_t)(days - days_of(y, m, 1) + 1);
    tm->year = (int32_t)(y - 1900);
    tm->isdst = 0;
}

static void tm_get(struct stdc *s, uint32_t a, struct tmv *tm)
{
    int32_t *f = &tm->sec;
    for (int i = 0; i < 9; i++)
        f[i] = (int32_t)g32(s, a + 4 * (uint32_t)i);
}

static void tm_put(struct stdc *s, uint32_t a, const struct tmv *tm)
{
    const int32_t *f = &tm->sec;
    for (int i = 0; i < 9; i++)
        p32(s, a + 4 * (uint32_t)i, (uint32_t)f[i]);
}

static uint32_t make_time(struct stdc *s, uint32_t a)
{
    struct tmv tm;
    tm_get(s, a, &tm);
    int64_t sec = tm.sec, min = tm.min, hour = tm.hour, mday = tm.mday, mon = tm.mon, year = tm.year + 1900LL;
    year += mon / 12;
    mon %= 12;
    if (mon < 0) {
        mon += 12;
        year--;
    }
    int64_t t = (days_of(year, mon + 1, 1) + mday - 1) * 86400 + hour * 3600 + min * 60 + sec;
    if (t < 0 || t > 0xFFFFFFFFll)
        return 0xFFFFFFFFu;
    tm_of((uint32_t)t, &tm);
    tm_put(s, a, &tm);
    return (uint32_t)t;
}

static void append(char *out, int *n, int cap, const char *t)
{
    while (*t && *n < cap - 1)
        out[(*n)++] = *t++;
    out[*n] = 0;
}

static void append_num(char *out, int *n, int cap, int64_t v, int digits, char pad)
{
    char t[24];
    int k = 0;
    bool neg = v < 0;
    uint64_t m = neg ? (uint64_t)-v : (uint64_t)v;
    do {
        t[k++] = (char)('0' + m % 10);
        m /= 10;
    } while (m);
    while (k < digits)
        t[k++] = pad;
    if (neg)
        t[k++] = '-';
    char r[25];
    for (int i = 0; i < k; i++)
        r[i] = t[k - 1 - i];
    r[k] = 0;
    append(out, n, cap, r);
}

static void asctime_text(const struct tmv *tm, char *out, int cap)
{
    int n = 0;
    out[0] = 0;
    char t[4] = { 0 };
    for (int i = 0; i < 3; i++)
        t[i] = wday_name[(tm->wday % 7 + 7) % 7][i];
    append(out, &n, cap, t);
    append(out, &n, cap, " ");
    for (int i = 0; i < 3; i++)
        t[i] = mon_name[(tm->mon % 12 + 12) % 12][i];
    append(out, &n, cap, t);
    append(out, &n, cap, " ");
    append_num(out, &n, cap, tm->mday, 2, ' ');
    append(out, &n, cap, " ");
    append_num(out, &n, cap, tm->hour, 2, '0');
    append(out, &n, cap, ":");
    append_num(out, &n, cap, tm->min, 2, '0');
    append(out, &n, cap, ":");
    append_num(out, &n, cap, tm->sec, 2, '0');
    append(out, &n, cap, " ");
    append_num(out, &n, cap, tm->year + 1900LL, 1, '0');
    append(out, &n, cap, "\r");                 /* '\n', as MPW compiles it */
}

static void strftime_into(const struct tmv *tm, const char *fmt, char *out, int cap)
{
    int n = 0;
    out[0] = 0;
    int wd = (tm->wday % 7 + 7) % 7, mo = (tm->mon % 12 + 12) % 12;
    for (; *fmt && n < cap - 1; fmt++) {
        if (*fmt != '%') {
            out[n++] = *fmt;
            out[n] = 0;
            continue;
        }
        char t[16];
        switch (*++fmt) {
        case 'a': for (int i = 0; i < 3; i++) t[i] = wday_name[wd][i]; t[3] = 0; append(out, &n, cap, t); break;
        case 'A': append(out, &n, cap, wday_name[wd]); break;
        case 'b': case 'h': for (int i = 0; i < 3; i++) t[i] = mon_name[mo][i]; t[3] = 0; append(out, &n, cap, t); break;
        case 'B': append(out, &n, cap, mon_name[mo]); break;
        case 'c': {
            char c[64];
            strftime_into(tm, "%a %b %e %H:%M:%S %Y", c, sizeof c);
            append(out, &n, cap, c);
            break;
        }
        case 'd': append_num(out, &n, cap, tm->mday, 2, '0'); break;
        case 'e': append_num(out, &n, cap, tm->mday, 2, ' '); break;
        case 'H': append_num(out, &n, cap, tm->hour, 2, '0'); break;
        case 'I': append_num(out, &n, cap, tm->hour % 12 ? tm->hour % 12 : 12, 2, '0'); break;
        case 'j': append_num(out, &n, cap, tm->yday + 1, 3, '0'); break;
        case 'm': append_num(out, &n, cap, tm->mon + 1, 2, '0'); break;
        case 'M': append_num(out, &n, cap, tm->min, 2, '0'); break;
        case 'p': append(out, &n, cap, tm->hour < 12 ? "AM" : "PM"); break;
        case 'S': append_num(out, &n, cap, tm->sec, 2, '0'); break;
        case 'U': append_num(out, &n, cap, (tm->yday + 7 - wd) / 7, 2, '0'); break;
        case 'W': append_num(out, &n, cap, (tm->yday + 7 - (wd + 6) % 7) / 7, 2, '0'); break;
        case 'w': append_num(out, &n, cap, wd, 1, '0'); break;
        case 'x': {
            char c[32];
            strftime_into(tm, "%m/%d/%y", c, sizeof c);
            append(out, &n, cap, c);
            break;
        }
        case 'X': {
            char c[32];
            strftime_into(tm, "%H:%M:%S", c, sizeof c);
            append(out, &n, cap, c);
            break;
        }
        case 'y': append_num(out, &n, cap, ((tm->year % 100) + 100) % 100, 2, '0'); break;
        case 'Y': append_num(out, &n, cap, tm->year + 1900LL, 1, '0'); break;
        case 'Z': break;                        /* the Mac's clock has no time zone name */
        case '%': append(out, &n, cap, "%"); break;
        case 0: return;
        default: t[0] = '%'; t[1] = *fmt; t[2] = 0; append(out, &n, cap, t);
        }
    }
}

/* ---- errors ---- */
static const char *error_text(int e)
{
    switch (e) {
    case 0: return "No error";
    case STDC_ENOENT: return "No such file or directory";
    case STDC_EIO: return "I/O error";
    case STDC_EBADF: return "Bad file number";
    case STDC_ENOMEM: return "Not enough memory";
    case STDC_EACCES: return "Permission denied";
    case STDC_EEXIST: return "File exists";
    case STDC_EINVAL: return "Invalid argument";
    case STDC_EMFILE: return "Too many open files";
    case STDC_ENOSPC: return "No space left on device";
    case STDC_EDOM: return "Argument out of domain";
    case STDC_ERANGE: return "Result too large";
    }
    return 0;
}

static uint32_t strerror_at(struct stdc *s, int e)
{
    char t[64];
    int n = 0;
    t[0] = 0;
    const char *m = error_text(e);
    if (m)
        append(t, &n, sizeof t, m);
    else {
        append(t, &n, sizeof t, "Unknown error ");
        append_num(t, &n, sizeof t, e, 1, '0');
    }
    uint32_t a = s->data + STDC_STRERROR;
    for (int i = 0; i <= n; i++)
        p8(s, a + (uint32_t)i, (uint8_t)t[i]);
    return a;
}

/* ---- memory blocks ---- */
static uint32_t block_alloc(struct stdc *s, uint32_t n)
{
    if (n > 0x7FFFFFF0u)
        return 0;
    uint32_t a = s->os.alloc(s->os.ctx, n + 8);
    if (!a) {
        set_errno(s, STDC_ENOMEM);
        return 0;
    }
    p32(s, a, MAGIC);
    p32(s, a + 4, n);
    return a + 8;
}

static bool block_ok(struct stdc *s, uint32_t p)
{
    return p >= 8 && p - 8 < s->os.size && ok(s, p - 8, 8) && g32(s, p - 8) == MAGIC;
}

static void block_free(struct stdc *s, uint32_t p)
{
    if (!p || !block_ok(s, p))
        return;                                 /* not one of malloc's: left alone */
    p32(s, p - 8, 0);
    s->os.dispose(s->os.ctx, p - 8);
}

/* ---- sorting and searching (calls back into the application) ---- */
static int compare(struct stdc *s, uint32_t fn, uint32_t a, uint32_t b)
{
    uint32_t args[2] = { a, b };
    return (int32_t)s->os.call(s->os.ctx, fn, args, 2);
}

static void swap(struct stdc *s, uint32_t a, uint32_t b, uint32_t size)
{
    if (a == b || !ok(s, a, size) || !ok(s, b, size))
        return;
    uint8_t *m = s->os.mem;
    for (uint32_t i = 0; i < size; i++) {
        uint8_t t = m[a + i];
        m[a + i] = m[b + i];
        m[b + i] = t;
    }
}

static void sift(struct stdc *s, uint32_t base, uint32_t size, uint32_t fn, uint32_t root, uint32_t end)
{
    while (!s->fault) {
        uint32_t child = 2 * root + 1;
        if (child >= end)
            return;
        if (child + 1 < end && compare(s, fn, base + child * size, base + (child + 1) * size) < 0)
            child++;
        if (compare(s, fn, base + root * size, base + child * size) >= 0)
            return;
        swap(s, base + root * size, base + child * size, size);
        root = child;
    }
}

static void heap_sort(struct stdc *s, uint32_t base, uint32_t n, uint32_t size, uint32_t fn)
{
    if (n < 2 || !size || (uint64_t)n * size > 0xFFFFFFFFull || !ok(s, base, n * size))
        return;
    for (uint32_t i = n / 2; i-- > 0;)
        sift(s, base, size, fn, i, n);
    for (uint32_t end = n - 1; end > 0 && !s->fault; end--) {
        swap(s, base, base + end * size, size);
        sift(s, base, size, fn, 0, end);
    }
}

/* ---- running ---- */
void stdc_init(struct stdc *s, const struct stdc_os *os, uint32_t data)
{
    __builtin_memset(s, 0, sizeof *s);
    s->os = *os;
    s->data = data;
    s->seed = 1;
    for (uint32_t i = 0; i < STDC_DATA_SIZE; i++)
        p8(s, data + i, 0);
    for (int k = 0; k < STDC_FILES; k++)
        s->f[k].unget = -1;
    for (int k = 0; k < 3; k++) {
        s->f[k].used = true;
        s->f[k].con = (uint8_t)(k + 1);
        s->f[k].rd = k == 0;
        s->f[k].wr = k != 0;
        p16(s, file_ptr(s, k) + 20, (uint32_t)k);
    }
    const char *c = "C";
    for (int i = 0; i < 2; i++)
        p8(s, data + STDC_LOCALE + (uint32_t)i, (uint8_t)c[i]);
}

void stdc_finish(struct stdc *s)
{
    for (int k = 0; k < STDC_FILES; k++)
        if (s->f[k].used)
            file_close(s, k);
    con_flush(s, 0);
    con_flush(s, 1);
}

static uint32_t str_len(struct stdc *s, uint32_t a)
{
    uint32_t n = 0;
    while (g8(s, a + n) && !s->fault)
        n++;
    return n;
}

static uint32_t ctype_fn(int fn, int32_t c)
{
    if (c < 0 || c > 255) {
        if (fn == F_tolower || fn == F_toupper)
            return (uint32_t)c;
        return 0;
    }
    switch (fn) {
    case F_isalnum: return c_alpha(c) || c_digit(c);
    case F_isalpha: return c_alpha(c);
    case F_iscntrl: return c < 32 || c == 127;
    case F_isdigit: return c_digit(c);
    case F_isgraph: return c > 32 && c < 127;
    case F_islower: return c_lower(c);
    case F_isprint: return c_print(c);
    case F_ispunct: return c > 32 && c < 127 && !c_alpha(c) && !c_digit(c);
    case F_isspace: return c_space(c);
    case F_isupper: return c_upper(c);
    case F_isxdigit: return c_xdigit(c);
    case F_tolower: return (uint32_t)c_tolower(c);
    case F_toupper: return (uint32_t)(c_lower(c) ? c - 32 : c);
    }
    return 0;
}

static void do_exit(struct stdc *s)
{
    if (!s->exiting) {
        s->exiting = true;
        while (s->natexit > 0)
            s->os.call(s->os.ctx, s->atexit_fn[--s->natexit], 0, 0);
    }
    stdc_finish(s);
    s->os.exit(s->os.ctx);
}

uint32_t stdc_run(struct stdc *s, int fn, const uint32_t *gpr, uint64_t *fpr)
{
    struct args A = { .s = s, .sp = gpr[1] };
    for (int i = 0; i < 8; i++)
        A.r[i] = gpr[3 + i];
    const uint32_t *r = A.r;
    s->fault = false;
    switch (fn) {
    /* memory */
    case F_memcpy: case F_memmove: {
        uint32_t d = r[0], src = r[1], n = r[2];
        if (n && ok(s, d, n) && ok(s, src, n))
            __builtin_memmove(s->os.mem + d, s->os.mem + src, n);
        return d;
    }
    case F_memset:
        if (r[2] && ok(s, r[0], r[2]))
            __builtin_memset(s->os.mem + r[0], (int)(r[1] & 0xFF), r[2]);
        return r[0];
    case F_memcmp: {
        if (!r[2] || !ok(s, r[0], r[2]) || !ok(s, r[1], r[2]))
            return 0;
        for (uint32_t i = 0; i < r[2]; i++) {
            int d = (int)s->os.mem[r[0] + i] - (int)s->os.mem[r[1] + i];
            if (d)
                return (uint32_t)d;
        }
        return 0;
    }
    case F_memchr:
        if (!r[2] || !ok(s, r[0], r[2]))
            return 0;
        for (uint32_t i = 0; i < r[2]; i++)
            if (s->os.mem[r[0] + i] == (uint8_t)r[1])
                return r[0] + i;
        return 0;
    /* strings */
    case F_strcpy: {
        uint32_t i = 0, c;
        do {
            c = g8(s, r[1] + i);
            p8(s, r[0] + i, c);
            i++;
        } while (c && !s->fault);
        return r[0];
    }
    case F_strncpy: {
        uint32_t i = 0;
        for (; i < r[2] && !s->fault; i++) {
            uint32_t c = g8(s, r[1] + i);
            p8(s, r[0] + i, c);
            if (!c)
                break;
        }
        for (; i < r[2] && !s->fault; i++)
            p8(s, r[0] + i, 0);
        return r[0];
    }
    case F_strcat: case F_strncat: {
        uint32_t d = r[0] + str_len(s, r[0]), i = 0, c;
        for (; (fn == F_strcat || i < r[2]) && (c = g8(s, r[1] + i)) && !s->fault; i++)
            p8(s, d + i, c);
        p8(s, d + i, 0);
        return r[0];
    }
    case F_strcmp: case F_strcoll: case F_strncmp:
        for (uint32_t i = 0; (fn != F_strncmp || i < r[2]) && !s->fault; i++) {
            int a = (int)g8(s, r[0] + i), b = (int)g8(s, r[1] + i);
            if (a != b)
                return (uint32_t)(a - b);
            if (!a)
                break;
        }
        return 0;
    case F_strchr: case F_strrchr: {
        uint32_t found = 0, c;
        for (uint32_t i = 0; !s->fault; i++) {
            c = g8(s, r[0] + i);
            if (c == (r[1] & 0xFF)) {
                found = r[0] + i;
                if (fn == F_strchr)
                    return found;
            }
            if (!c)
                break;
        }
        return found;
    }
    case F_strstr: {
        uint32_t nl = str_len(s, r[1]);
        if (!nl)
            return r[0];
        for (uint32_t i = 0; g8(s, r[0] + i) && !s->fault; i++) {
            uint32_t k = 0;
            while (k < nl && g8(s, r[0] + i + k) == g8(s, r[1] + k))
                k++;
            if (k == nl)
                return r[0] + i;
        }
        return 0;
    }
    case F_strlen:
        return str_len(s, r[0]);
    case F_strspn: case F_strcspn: case F_strpbrk: {
        uint32_t i = 0, c;
        for (; (c = g8(s, r[0] + i)) && !s->fault; i++) {
            bool in = false;
            for (uint32_t k = 0, d; (d = g8(s, r[1] + k)); k++)
                if (d == c)
                    in = true;
            if (fn == F_strspn ? !in : in)
                break;
        }
        if (fn == F_strpbrk)
            return g8(s, r[0] + i) ? r[0] + i : 0;
        return i;
    }
    case F_strtok: {
        uint32_t p = r[0] ? r[0] : s->strtok_at;
        if (!p)
            return 0;
#define IN_DELIM(ch) ({ bool _in = false; for (uint32_t _k = 0, _d; (_d = g8(s, r[1] + _k)); _k++) if (_d == (ch)) _in = true; _in; })
        uint32_t c;
        while ((c = g8(s, p)) && IN_DELIM(c) && !s->fault)
            p++;
        if (!c) {
            s->strtok_at = 0;
            return 0;
        }
        uint32_t start = p;
        while ((c = g8(s, p)) && !IN_DELIM(c) && !s->fault)
            p++;
#undef IN_DELIM
        if (c) {
            p8(s, p, 0);
            s->strtok_at = p + 1;
        } else
            s->strtok_at = 0;
        return start;
    }
    case F_strxfrm: {
        uint32_t n = str_len(s, r[1]);
        if (n < r[2])
            for (uint32_t i = 0; i <= n; i++)
                p8(s, r[0] + i, g8(s, r[1] + i));
        return n;
    }
    case F_strerror:
        return strerror_at(s, (int32_t)r[0]);
    /* memory blocks */
    case F_malloc:
        return block_alloc(s, r[0]);
    case F_calloc: {
        uint64_t n = (uint64_t)r[0] * r[1];
        if (n > 0x7FFFFFF0u) {
            set_errno(s, STDC_ENOMEM);
            return 0;
        }
        uint32_t p = block_alloc(s, (uint32_t)n);
        if (p && n)
            __builtin_memset(s->os.mem + p, 0, (uint32_t)n);
        return p;
    }
    case F_realloc: {
        if (!r[0])
            return block_alloc(s, r[1]);
        if (!r[1]) {
            block_free(s, r[0]);
            return 0;
        }
        if (!block_ok(s, r[0]))
            return 0;
        uint32_t old = g32(s, r[0] - 4), p = block_alloc(s, r[1]);
        if (!p)
            return 0;
        __builtin_memmove(s->os.mem + p, s->os.mem + r[0], old < r[1] ? old : r[1]);
        block_free(s, r[0]);
        return p;
    }
    case F_free:
        block_free(s, r[0]);
        return 0;
    /* numbers */
    case F_atoi: case F_atol: case F_strtol: case F_strtoul: {
        struct txt t = { s, 0, r[0] };
        uint32_t v;
        bool range;
        int base = fn == F_atoi || fn == F_atol ? 10 : (int32_t)r[2];
        uint32_t used = scan_int(&t, base, fn != F_strtoul, &v, &range);
        if (fn == F_strtol || fn == F_strtoul) {
            if (r[1])
                p32(s, r[1], r[0] + used);
            if (range)
                set_errno(s, STDC_ERANGE);
            if (base < 0 || base == 1 || base > 36)
                set_errno(s, STDC_EINVAL);
        }
        return v;
    }
    case F_atof: case F_strtod: {
        struct txt t = { s, 0, r[0] };
        uint32_t used;
        bool range;
        fpr[1] = scan_double(s, &t, &used, &range);
        if (fn == F_strtod) {
            if (r[1])
                p32(s, r[1], r[0] + used);
            if (range)
                set_errno(s, STDC_ERANGE);
        }
        return r[0];
    }
    case F_abs: case F_labs:
        return (int32_t)r[0] < 0 ? (uint32_t)0 - r[0] : r[0];
    case F_div: case F_ldiv: {                  /* the result's address in r3, then numerator, denominator */
        int32_t n = (int32_t)r[1], d = (int32_t)r[2], q = 0, m = n;
        if (d && !(n == (int32_t)0x80000000 && d == -1)) {
            q = n / d;
            m = n % d;
        } else if (d == -1) {
            q = n;
            m = 0;
        }
        p32(s, r[0], (uint32_t)q);
        p32(s, r[0] + 4, (uint32_t)m);
        return r[0];
    }
    case F_rand:
        s->seed = s->seed * 1103515245u + 12345u;
        return s->seed >> 16 & 0x7FFF;
    case F_srand:
        s->seed = r[0];
        return 0;
    case F_qsort:                               /* (base, count, size, compare) */
        heap_sort(s, r[0], r[1], r[2], r[3]);
        return 0;
    case F_bsearch: {                           /* (key, base, count, size, compare) */
        uint32_t lo = 0, hi = r[2];
        while (lo < hi && !s->fault) {
            uint32_t mid = lo + (hi - lo) / 2, at = r[1] + mid * r[3];
            int c = compare(s, r[4], r[0], at);
            if (!c)
                return at;
            if (c < 0)
                hi = mid;
            else
                lo = mid + 1;
        }
        return 0;
    }
    /* the program */
    case F_exit:
        do_exit(s);
        return 0;
    case F_abort:
        stdc_finish(s);
        s->os.exit(s->os.ctx);
        return 0;
    case F_atexit:
        if (s->natexit >= STDC_ATEXIT)
            return (uint32_t)-1;
        s->atexit_fn[s->natexit++] = r[0];
        return 0;
    case F_getenv:
        return 0;                               /* Mac OS has no environment */
    case F_system:
        return 0;                               /* and no command processor */
    /* characters */
    case F_isalnum: case F_isalpha: case F_iscntrl: case F_isdigit: case F_isgraph: case F_islower:
    case F_isprint: case F_ispunct: case F_isspace: case F_isupper: case F_isxdigit: case F_tolower:
    case F_toupper:
        return ctype_fn(fn, (int32_t)r[0]);
    /* files */
    case F_fopen: {
        int k = 3;
        while (k < STDC_FILES && s->f[k].used)
            k++;
        if (k == STDC_FILES) {
            set_errno(s, STDC_EMFILE);
            return 0;
        }
        return file_open(s, k, r[0], r[1]);
    }
    case F_freopen: {
        int k = file_of(s, r[2]);
        if (k < 0) {
            uint32_t base = s->data + STDC_IOB;     /* a closed slot may be reopened */
            if (r[2] < base || (r[2] - base) % STDC_FILE_SIZE || (r[2] - base) / STDC_FILE_SIZE >= STDC_FILES)
                return 0;
            k = (int)((r[2] - base) / STDC_FILE_SIZE);
        } else
            file_close(s, k);
        return file_open(s, k, r[0], r[1]);
    }
    case F_fclose: {
        int k = file_of(s, r[0]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)file_close(s, k);
    }
    case F_fflush: {
        if (!r[0]) {
            bool good = true;
            for (int k = 0; k < STDC_FILES; k++)
                if (s->f[k].used)
                    good &= file_flush(s, k);
            return good ? 0 : (uint32_t)-1;
        }
        int k = file_of(s, r[0]);
        return k < 0 || !file_flush(s, k) ? (uint32_t)-1 : 0;
    }
    case F_fread: case F_fwrite: {              /* (ptr, size, count, file) */
        int k = file_of(s, r[3]);
        uint64_t total = (uint64_t)r[1] * r[2];
        if (k < 0 || !total)
            return 0;
        if (total > 0xFFFFFFFFull || !ok(s, r[0], (uint32_t)total))
            return 0;
        uint32_t done = 0;
        for (; done < total; done++) {
            if (fn == F_fread) {
                int c = fget(s, k);
                if (c < 0)
                    break;
                s->os.mem[r[0] + done] = (uint8_t)c;
            } else if (fput(s, k, s->os.mem[r[0] + done]) < 0)
                break;
        }
        return done / r[1];
    }
    case F_fgetc: case F_getc: case F_getchar: {
        int k = fn == F_getchar ? 0 : file_of(s, r[0]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)fget(s, k);
    }
    case F_fputc: case F_putc: case F_putchar: {
        int k = fn == F_putchar ? 1 : file_of(s, r[1]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)fput(s, k, (int)r[0]);
    }
    case F_fgets: {                             /* (buf, n, file) */
        int k = file_of(s, r[2]);
        int32_t n = (int32_t)r[1];
        if (k < 0 || n <= 0)
            return 0;
        int32_t i = 0;
        while (i < n - 1) {
            int c = fget(s, k);
            if (c < 0)
                break;
            p8(s, r[0] + (uint32_t)i++, (uint32_t)c);
            if (c == NL)
                break;
        }
        if (!i || s->f[k].err)
            return 0;
        p8(s, r[0] + (uint32_t)i, 0);
        return r[0];
    }
    case F_gets: {
        uint32_t i = 0;
        int c = 0;
        while ((c = fget(s, 0)) >= 0 && c != NL && !s->fault)
            p8(s, r[0] + i++, (uint32_t)c);
        if (c < 0 && !i)
            return 0;
        p8(s, r[0] + i, 0);
        return r[0];
    }
    case F_fputs: case F_puts: {
        int k = fn == F_puts ? 1 : file_of(s, r[1]);
        if (k < 0)
            return (uint32_t)-1;
        uint32_t c;
        for (uint32_t i = 0; (c = g8(s, r[0] + i)) && !s->fault; i++)
            if (fput(s, k, (int)c) < 0)
                return (uint32_t)-1;
        if (fn == F_puts && fput(s, k, NL) < 0)
            return (uint32_t)-1;
        if (s->f[k].con == 3)
            con_flush(s, 1);
        return 0;
    }
    case F_ungetc: {
        int k = file_of(s, r[1]);
        if (k < 0 || (int32_t)r[0] == -1)
            return (uint32_t)-1;
        s->f[k].unget = (int16_t)(r[0] & 0xFF);
        s->f[k].eof = false;
        return r[0] & 0xFF;
    }
    case F_fseek: {
        int k = file_of(s, r[0]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)file_seek(s, k, (int32_t)r[1], (int)r[2]);
    }
    case F_ftell: {
        int k = file_of(s, r[0]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)file_tell(s, k);
    }
    case F_rewind: {
        int k = file_of(s, r[0]);
        if (k >= 0) {
            file_seek(s, k, 0, 0);
            s->f[k].err = false;
        }
        return 0;
    }
    case F_fgetpos: {
        int k = file_of(s, r[0]);
        if (k < 0)
            return (uint32_t)-1;
        p32(s, r[1], (uint32_t)file_tell(s, k));
        return 0;
    }
    case F_fsetpos: {
        int k = file_of(s, r[0]);
        return k < 0 ? (uint32_t)-1 : (uint32_t)file_seek(s, k, (int32_t)g32(s, r[1]), 0);
    }
    case F_feof: case F_ferror: case F_clearerr: {
        int k = file_of(s, r[0]);
        if (k < 0)
            return 0;
        if (fn == F_clearerr) {
            s->f[k].eof = s->f[k].err = false;
            return 0;
        }
        return fn == F_feof ? s->f[k].eof : s->f[k].err;
    }
    case F_remove: case F_rename: {
        char a[256], b[256];
        gstr(s, r[0], a, sizeof a);
        int e;
        if (fn == F_remove)
            e = s->os.remove(s->os.ctx, a);
        else {
            gstr(s, r[1], b, sizeof b);
            e = s->os.rename(s->os.ctx, a, b);
        }
        if (e) {
            set_errno(s, e);
            return (uint32_t)-1;
        }
        return 0;
    }
    case F_setbuf: case F_setvbuf:
        return 0;                               /* each file has its own buffer already */
    /* printf */
    case F_printf: case F_vprintf: {
        struct va v = { &A, 1, r[1], fn == F_vprintf };
        return print_file(s, file_ptr(s, 1), r[0], &v);
    }
    case F_fprintf: case F_vfprintf: {
        struct va v = { &A, 2, r[2], fn == F_vfprintf };
        return print_file(s, r[0], r[1], &v);
    }
    case F_sprintf: case F_vsprintf: {
        struct va v = { &A, 2, r[2], fn == F_vsprintf };
        return print_mem(s, r[0], 0xFFFFFFFFu, true, r[1], &v);
    }
    case F_snprintf: case F_vsnprintf: {
        struct va v = { &A, 3, r[3], fn == F_vsnprintf };
        return print_mem(s, r[0], r[1] ? r[1] - 1 : 0, r[1] != 0, r[2], &v);
    }
    /* scanf */
    case F_scanf: case F_fscanf: case F_sscanf: {
        struct in in = { s, -1, 0, 0, -2, 0 };
        uint32_t fmt;
        struct va v = { &A, 0, 0, false };
        if (fn == F_scanf) {
            in.file = 0;
            fmt = r[0];
            v.slot = 1;
        } else if (fn == F_fscanf) {
            in.file = file_of(s, r[0]);
            if (in.file < 0)
                return (uint32_t)-1;
            fmt = r[1];
            v.slot = 2;
        } else {
            in.str = r[0];
            fmt = r[1];
            v.slot = 2;
        }
        return (uint32_t)scan(s, &in, fmt, &v);
    }
    case F_perror: {
        char t[200];
        int n = 0;
        t[0] = 0;
        if (r[0] && g8(s, r[0])) {
            char m[128];
            gstr(s, r[0], m, sizeof m);
            append(t, &n, sizeof t, m);
            append(t, &n, sizeof t, ": ");
        }
        int e = (int32_t)g32(s, s->data + STDC_ERRNO);
        const char *m = error_text(e);
        if (m)
            append(t, &n, sizeof t, m);
        else {
            append(t, &n, sizeof t, "Unknown error ");
            append_num(t, &n, sizeof t, e, 1, '0');
        }
        for (int i = 0; i < n; i++)
            fput(s, 2, t[i]);
        fput(s, 2, NL);
        return 0;
    }
    case F__filbuf: {                           /* what a getc macro calls when _cnt runs out */
        int k = file_of(s, r[0]);
        if (k < 0)
            return (uint32_t)-1;
        p32(s, r[0], 0);                        /* _cnt stays 0: every getc comes here */
        return (uint32_t)fget(s, k);
    }
    case F__flsbuf: {                           /* (c, file): the same for putc */
        int k = file_of(s, r[1]);
        if (k < 0)
            return (uint32_t)-1;
        p32(s, r[1], 0);
        return (uint32_t)fput(s, k, (int)r[0]);
    }
    /* time */
    case F_time: {
        uint32_t t = s->os.seconds(s->os.ctx);
        if (r[0])
            p32(s, r[0], t);
        return t;
    }
    case F_clock:
        return s->os.ticks(s->os.ctx);
    case F_difftime:
        fpr[1] = int_to_double((int64_t)r[0] - (int64_t)r[1]);
        return r[0];
    case F_mktime:
        return make_time(s, r[0]);
    case F_localtime: case F_gmtime: {
        struct tmv tm;
        tm_of(g32(s, r[0]), &tm);
        tm_put(s, s->data + STDC_TM, &tm);
        return s->data + STDC_TM;
    }
    case F_asctime: case F_ctime: {
        struct tmv tm;
        if (fn == F_ctime)
            tm_of(g32(s, r[0]), &tm);
        else
            tm_get(s, r[0], &tm);
        char t[32];
        asctime_text(&tm, t, sizeof t);
        uint32_t a = s->data + STDC_ASCTIME;
        for (uint32_t i = 0; i <= hstrlen(t); i++)
            p8(s, a + i, (uint8_t)t[i]);
        return a;
    }
    case F_strftime: {                          /* (buf, max, format, tm) */
        char f[256], t[512];
        struct tmv tm;
        gstr(s, r[2], f, sizeof f);
        tm_get(s, r[3], &tm);
        strftime_into(&tm, f, t, sizeof t);
        uint32_t n = hstrlen(t);
        if (n + 1 > r[1])
            return 0;
        for (uint32_t i = 0; i <= n; i++)
            p8(s, r[0] + i, (uint8_t)t[i]);
        return n;
    }
    case F_setlocale: {
        if (!r[1])
            return s->data + STDC_LOCALE;
        uint32_t c0 = g8(s, r[1]);
        if (!c0 || (c0 == 'C' && !g8(s, r[1] + 1)))
            return s->data + STDC_LOCALE;
        return 0;
    }
    }
    return 0;
}
