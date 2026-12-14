/*
 * SANE binary <-> decimal conversion - original code (see sane.h).
 *
 * Both directions are exact before the one rounding: a binary number
 * M 2^E is written out in full in decimal (as M 2^E, or M 5^-E 10^E),
 * and a decimal D 10^e becomes D 10^e, or the quotient of D 2^k by
 * 10^-e, in big integers. The Toolbox is single-threaded, so the big
 * integers are static.
 */
#include "sane/sane.h"

/* ---- big unsigned integers, 32-bit words, least significant first ---- */
#define BN_WORDS 1300                   /* 41600 bits: 5^16446 * 2^64 and 10^5100 * 2^192 fit */
typedef struct { int n; uint32_t w[BN_WORDS]; } bn;

static bn bn_a, bn_b, bn_c;

static void bn_set_u128(bn *x, u128 v)
{
    x->w[0] = (uint32_t)v.lo;
    x->w[1] = (uint32_t)(v.lo >> 32);
    x->w[2] = (uint32_t)v.hi;
    x->w[3] = (uint32_t)(v.hi >> 32);
    x->n = 4;
    while (x->n && !x->w[x->n - 1])
        x->n--;
}

static void bn_mul_small(bn *x, uint32_t m)
{
    uint64_t carry = 0;
    for (int i = 0; i < x->n; i++) {
        uint64_t t = (uint64_t)x->w[i] * m + carry;
        x->w[i] = (uint32_t)t;
        carry = t >> 32;
    }
    if (carry && x->n < BN_WORDS)
        x->w[x->n++] = (uint32_t)carry;
}

static uint32_t bn_divmod_small(bn *x, uint32_t d)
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

static void bn_shl(bn *x, int32_t k)
{
    if (!x->n || k <= 0)
        return;
    int ws = k / 32, bs = k % 32;
    int n = x->n + ws + 1;
    if (n > BN_WORDS)
        n = BN_WORDS;
    for (int i = n - 1; i >= 0; i--) {
        int s = i - ws;
        uint32_t hi = s >= 0 && s < x->n ? x->w[s] : 0;
        uint32_t lo = s - 1 >= 0 && s - 1 < x->n ? x->w[s - 1] : 0;
        x->w[i] = bs ? (hi << bs | lo >> (32 - bs)) : hi;
    }
    x->n = n;
    while (x->n && !x->w[x->n - 1])
        x->n--;
}

static int32_t bn_bitlen(const bn *x)
{
    if (!x->n)
        return 0;
    return 32 * (x->n - 1) + 32 - __builtin_clz(x->w[x->n - 1]);
}

static int bn_bit(const bn *x, int32_t i)
{
    int w = i / 32;
    return w < x->n ? (int)(x->w[w] >> (i % 32) & 1) : 0;
}

static int bn_cmp(const bn *a, const bn *b)
{
    if (a->n != b->n)
        return a->n < b->n ? -1 : 1;
    for (int i = a->n - 1; i >= 0; i--)
        if (a->w[i] != b->w[i])
            return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}

static void bn_sub(bn *a, const bn *b)          /* a >= b */
{
    int64_t borrow = 0;
    for (int i = 0; i < a->n; i++) {
        int64_t t = (int64_t)a->w[i] - (i < b->n ? b->w[i] : 0) - borrow;
        borrow = t < 0;
        a->w[i] = (uint32_t)t;
    }
    while (a->n && !a->w[a->n - 1])
        a->n--;
}

static void bn_shl1_or(bn *x, int b)
{
    uint32_t carry = (uint32_t)b;
    for (int i = 0; i < x->n; i++) {
        uint32_t t = x->w[i];
        x->w[i] = t << 1 | carry;
        carry = t >> 31;
    }
    if (carry && x->n < BN_WORDS)
        x->w[x->n++] = carry;
    else if (!x->n && b)
        x->w[x->n++] = 1;
}

static void bn_mul_pow(bn *x, uint32_t base, int32_t e)
{
    /* base^chunk fitting in 32 bits */
    uint32_t big = base, k = 1;
    while ((uint64_t)big * base <= 0xffffffffu) {
        big *= base;
        k++;
    }
    for (; e >= (int32_t)k; e -= (int32_t)k)
        bn_mul_small(x, big);
    while (e-- > 0)
        bn_mul_small(x, base);
}

/* The top 128 bits of x (and whether any below are set), and x's bit length. */
static u128 bn_top128(const bn *x, int32_t *len, bool *sticky)
{
    *len = bn_bitlen(x);
    u128 t = { 0, 0 };
    *sticky = false;
    for (int32_t i = 0; i < 128; i++) {
        int32_t b = *len - 1 - i;
        t = u128_shl(t, 1);
        if (b >= 0 && bn_bit(x, b))
            t.lo |= 1;
    }
    for (int32_t b = *len - 129; b >= 0 && !*sticky; b--)
        if (bn_bit(x, b))
            *sticky = true;
    return t;
}

/* ---- decimal -> binary ---- */
static int hexval(int ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

xf sane_dec2x(xfctx *c, const sane_decimal *d, const struct xfrange *r)
{
    int sign = d->sgn ? 1 : 0;
    const char *s = d->sig;
    if (s[0] == 'I' || s[0] == 'i')
        return xf_inf(sign);
    if (s[0] == 'N' || s[0] == 'n') {
        uint64_t h = 0;
        for (int i = 1; i <= 4 && hexval(s[i]) >= 0; i++)
            h |= (uint64_t)hexval(s[i]) << (16 - 4 * i);
        xf n = { XF_NAN, (uint8_t)sign, 0, { h << 47 | 1ull << 62, 0 } };
        return n;
    }
    u128 D = { 0, 0 };
    int nd = 0;
    for (const char *p = s; *p; p++) {
        if (*p < '0' || *p > '9' || ++nd > SANE_SIGDIGLEN) {
            c->flags |= XF_INVALID;
            return xf_nan(NAN_ASCBIN);
        }
        /* D = 10 D + digit, in 128 bits (20 digits < 2^67) */
        u128 d8 = u128_shl(D, 3), d2 = u128_shl(D, 1);
        bool carry;
        D = u128_add(d8, d2, &carry);
        D = u128_add(D, (u128){ 0, (uint64_t)(*p - '0') }, &carry);
    }
    if (u128_zero(D))
        return xf_zero(sign);
    int32_t e = d->exp;
    if (e > 5100) e = 5100;                 /* still overflows, or underflows, as it would */
    if (e < -5100) e = -5100;
    bn *x = &bn_a;
    if (e >= 0) {
        bn_set_u128(x, D);
        bn_mul_pow(x, 10, e);
        int32_t len;
        bool sticky;
        u128 t = bn_top128(x, &len, &sticky);
        if (sticky)
            t.lo |= 1;
        return xf_round(c, sign, len - 1, t, r);
    }
    /* D / 10^-e: Q = floor(D 2^k / P) with about 125 bits */
    bn *P = &bn_b, *R = &bn_c;
    P->n = 1;
    P->w[0] = 1;
    bn_mul_pow(P, 10, -e);
    bn_set_u128(R, D);
    int32_t dlen = bn_bitlen(R);
    int32_t k = bn_bitlen(P) - dlen + 125;
    if (k < 0)
        k = 0;
    /* N = D << k; R = N >> 126 (< P), then the last 126 bits one at a time */
    if (k >= 126) {
        bn_shl(R, k - 126);
    } else {
        bn_set_u128(R, u128_shr(D, 126 - k));
    }
    u128 Q = { 0, 0 };
    for (int32_t i = 125; i >= 0; i--) {
        int b = i >= k ? (int)(u128_shr(D, i - k).lo & 1) : 0;
        bn_shl1_or(R, b);
        Q = u128_shl(Q, 1);
        if (bn_cmp(R, P) >= 0) {
            bn_sub(R, P);
            Q.lo |= 1;
        }
    }
    if (R->n)
        Q.lo |= 1;                          /* sticky: Q has 124 or more bits, far above */
    return xf_round(c, sign, 127 - k, Q, r);
}

/* ---- binary -> decimal ---- */
static char digits[13000];                  /* 5^16446 * 2^64 has under 11600 digits */
static uint32_t chunks[BN_WORDS + 64];

/* x (destroyed) in decimal; returns the number of digits. */
static int bn_to_dec(bn *x)
{
    int nc = 0;
    while (x->n && nc < (int)(sizeof chunks / sizeof chunks[0]))
        chunks[nc++] = bn_divmod_small(x, 1000000000u);
    int len = 0;
    for (int i = nc - 1; i >= 0; i--) {
        uint32_t v = chunks[i];
        char t[9];
        for (int j = 8; j >= 0; j--, v /= 10)
            t[j] = (char)('0' + v % 10);
        int j = 0;
        if (i == nc - 1)
            while (j < 8 && t[j] == '0')
                j++;
        for (; j < 9; j++)
            digits[len++] = t[j];
    }
    if (!len)
        digits[len++] = '0';
    return len;
}

static void set_sig(sane_decimal *d, const char *s)
{
    int i = 0;
    for (; s[i] && i < SANE_SIGDIGLEN; i++)
        d->sig[i] = s[i];
    d->sig[i] = 0;
}

void sane_x2dec(xfctx *c, xf x, const sane_decform *f, sane_decimal *d)
{
    d->sgn = x.sign;
    d->exp = 0;
    if (x.cls == XF_NAN) {
        static const char hx[] = "0123456789ABCDEF";
        unsigned h = (unsigned)(x.sig.hi >> 47 & 0xffff);
        char s[6] = { 'N', hx[h >> 12], hx[h >> 8 & 15], hx[h >> 4 & 15], hx[h & 15], 0 };
        set_sig(d, s);
        return;
    }
    if (x.cls == XF_INF) {
        set_sig(d, "I");
        return;
    }
    if (x.cls == XF_ZERO) {
        set_sig(d, "0");
        return;
    }
    /* x = M 2^E exactly */
    u128 M = x.sig;
    int32_t E = x.exp - 127;
    int tz = 0;
    while (!(M.lo & 1)) {
        M = u128_shr(M, 1);
        tz++;
    }
    E += tz;
    bn *b = &bn_a;
    bn_set_u128(b, M);
    int32_t dexp = 0;
    if (E >= 0) {
        bn_shl(b, E);
    } else {
        bn_mul_pow(b, 5, -E);
        dexp = E;
    }
    int len = bn_to_dec(b);
    while (len > 1 && digits[len - 1] == '0') {
        len--;
        dexp++;
    }
    /* how many digits to keep */
    int n;
    if (f->style == 0) {
        n = f->digits < 1 ? 1 : f->digits > SANE_MAXDIGITS ? SANE_MAXDIGITS : f->digits;
    } else {
        int fd = f->digits > 99 ? 99 : f->digits < -99 ? -99 : f->digits;
        n = len + dexp + fd;
        if (n > SANE_MAXDIGITS) {
            set_sig(d, "?");
            return;
        }
    }
    int32_t rexp = dexp + (len - n);          /* exponent of the last kept digit */
    char out[SANE_SIGDIGLEN + 2];
    int olen;
    if (n >= len) {                           /* exact: pad with zeros */
        for (olen = 0; olen < len; olen++)
            out[olen] = digits[olen];
        for (; olen < n; olen++)
            out[olen] = '0';
    } else {
        /* the discarded digits against one half of the last kept one */
        int first = n >= 0 ? digits[n] - '0' : 0;
        bool rest = false;
        for (int i = n >= 0 ? n + 1 : 0; i < len && !rest; i++)
            rest = digits[i] != '0';
        if (n < 0)
            rest = true;                      /* everything (nonzero) is below half */
        c->flags |= XF_INEXACT;
        int last = n > 0 ? digits[n - 1] - '0' : 0;
        bool up;
        switch (c->round) {
        case XF_UPWARD:     up = !x.sign; break;
        case XF_DOWNWARD:   up = x.sign; break;
        case XF_TOWARDZERO: up = false; break;
        default:            up = first > 5 || (first == 5 && (rest || (last & 1))); break;
        }
        if (n <= 0) {
            /* nothing kept: zero, or one unit of the last place */
            olen = 1;
            out[0] = up ? '1' : '0';
            rexp = dexp + (len - n);
            if (!up)
                rexp = 0;
            if (n < 0 && f->style == 1 && up)
                rexp = -(f->digits);
        } else {
            for (olen = 0; olen < n; olen++)
                out[olen] = digits[olen];
            if (up) {
                int i = n - 1;
                while (i >= 0 && out[i] == '9')
                    out[i--] = '0';
                if (i >= 0) {
                    out[i]++;
                } else {                      /* 99..9 -> 100..0 */
                    for (int j = olen; j > 0; j--)
                        out[j] = out[j - 1];
                    out[0] = '1';
                    olen++;
                    if (f->style == 0 || olen > SANE_MAXDIGITS) {
                        olen--;
                        rexp++;
                    }
                }
            }
        }
    }
    out[olen] = 0;
    set_sig(d, out);
    d->exp = rexp;
}

/* ---- guest records ---- */
void sane_decimal_read(const uint8_t b[SANE_DECIMAL_SIZE], sane_decimal *d)
{
    d->sgn = b[0] ? 1 : 0;
    d->exp = (int16_t)(b[2] << 8 | b[3]);
    int n = b[4] > SANE_SIGDIGLEN ? SANE_SIGDIGLEN : b[4];
    for (int i = 0; i < n; i++)
        d->sig[i] = (char)b[5 + i];
    d->sig[n] = 0;
}

void sane_decimal_write(const sane_decimal *d, uint8_t b[SANE_DECIMAL_SIZE])
{
    int exp = d->exp > 32767 ? 32767 : d->exp < -32768 ? -32768 : d->exp;
    b[0] = (uint8_t)d->sgn;
    b[1] = 0;
    b[2] = (uint8_t)((unsigned)exp >> 8);
    b[3] = (uint8_t)exp;
    int n = 0;
    while (d->sig[n] && n < SANE_SIGDIGLEN)
        n++;
    b[4] = (uint8_t)n;
    for (int i = 0; i < SANE_SIGDIGLEN; i++)
        b[5 + i] = i < n ? (uint8_t)d->sig[i] : 0;
    b[25] = 0;
}

void sane_decform_read(const uint8_t b[4], sane_decform *f)
{
    f->style = b[0] ? 1 : 0;
    f->digits = (int16_t)(b[2] << 8 | b[3]);
}

/* ---- decimal strings ---- */
static int lower(int ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; }

static void nan_sig(sane_decimal *d, int code)
{
    static const char hx[] = "0123456789ABCDEF";
    unsigned h = 0x8000u | (unsigned)(code & 0xff) << 7;
    char s[6] = { 'N', hx[h >> 12], hx[h >> 8 & 15], hx[h >> 4 & 15], hx[h & 15], 0 };
    set_sig(d, s);
}

void sane_str2dec(const uint8_t *s, int len, int *index, sane_decimal *d, bool *valid_prefix)
{
    int i = *index, end = -1;               /* end: just past the longest number seen */
    d->sgn = 0;
    d->exp = 0;
    nan_sig(d, NAN_ASCBIN);
    *valid_prefix = false;
    while (i < len && (s[i] == ' ' || s[i] == '\t'))
        i++;
    int sgn = 0;
    if (i < len && (s[i] == '+' || s[i] == '-'))
        sgn = s[i++] == '-';
    /* INF and NAN(code) */
    if (i < len && (lower(s[i]) == 'i' || lower(s[i]) == 'n')) {
        const char *w = lower(s[i]) == 'i' ? "inf" : "nan";
        int j = 0;
        while (j < 3 && i + j < len && lower(s[i + j]) == w[j])
            j++;
        if (j < 3) {
            *valid_prefix = i + j == len;
            return;
        }
        i += 3;
        d->sgn = sgn;
        if (w[0] == 'i') {
            set_sig(d, "I");
            *index = i;
            *valid_prefix = i == len;
            return;
        }
        nan_sig(d, 0);
        end = i;
        if (i < len && s[i] == '(') {
            int j = i + 1, code = 0;
            while (j < len && s[j] >= '0' && s[j] <= '9')
                code = code * 10 + (s[j++] - '0') % 256;
            if (j < len && s[j] == ')') {
                nan_sig(d, code);
                end = j + 1;
            } else if (j == len) {
                *index = end;
                *valid_prefix = true;
                return;
            }
        }
        *index = end;
        *valid_prefix = end == len;
        return;
    }
    /* digits [. digits] [e [sign] digits] */
    char sig[SANE_SIGDIGLEN + 1];
    int n = 0, exp = 0;
    bool any = false, sticky = false, point = false;
    for (; i < len; i++) {
        uint8_t ch = s[i];
        if (ch == '.' && !point) {
            point = true;
            continue;
        }
        if (ch < '0' || ch > '9')
            break;
        any = true;
        if (n == 0 && ch == '0') {           /* leading zeros */
            if (point)
                exp--;
            continue;
        }
        if (n < SANE_MAXDIGITS) {
            sig[n++] = (char)ch;
            if (point)
                exp--;
        } else {
            if (ch != '0')
                sticky = true;
            if (!point)
                exp++;
        }
    }
    if (!any) {
        *valid_prefix = i == len;
        return;
    }
    end = i;
    if (i < len && lower(s[i]) == 'e') {
        int j = i + 1, es = 0, ev = 0;
        bool ed = false;
        if (j < len && (s[j] == '+' || s[j] == '-'))
            es = s[j++] == '-';
        while (j < len && s[j] >= '0' && s[j] <= '9') {
            ed = true;
            if (ev < 100000)
                ev = ev * 10 + (s[j] - '0');
            j++;
        }
        if (ed) {
            exp += es ? -ev : ev;
            end = j;
        }
        i = j;
    }
    if (sticky) {                            /* a 20th digit keeps the rounding right */
        sig[n++] = '1';
        exp--;
    }
    sig[n] = 0;
    d->sgn = sgn;
    if (!n) {
        set_sig(d, "0");
        d->exp = 0;
    } else {
        set_sig(d, sig);
        d->exp = exp < -32768 ? -32768 : exp > 32767 ? 32767 : exp;
    }
    *index = end;
    *valid_prefix = i == len;
}

void sane_dec2str(const sane_decform *f, const sane_decimal *d, char out[81])
{
    int o = 0;
#define PUT(ch) do { if (o < 80) out[o++] = (char)(ch); } while (0)
    const char *s = d->sig;
    int len = 0;
    while (s[len])
        len++;
    if (s[0] == '?' || !len) {
        PUT('?');
    } else if (s[0] == 'I' || s[0] == 'N') {
        if (d->sgn)
            PUT('-');
        if (s[0] == 'I') {
            PUT('I'); PUT('N'); PUT('F');
        } else {
            unsigned h = 0;
            for (int i = 1; i <= 4 && hexval(s[i]) >= 0; i++)
                h |= (unsigned)hexval(s[i]) << (16 - 4 * i);
            unsigned code = h >> 7 & 0xff;
            PUT('N'); PUT('A'); PUT('N'); PUT('(');
            PUT('0' + code / 100); PUT('0' + code / 10 % 10); PUT('0' + code % 10);
            PUT(')');
        }
    } else if (f->style == 0) {
        /* d.ddde+x */
        if (d->sgn)
            PUT('-');
        PUT(s[0]);
        if (len > 1) {
            PUT('.');
            for (int i = 1; i < len; i++)
                PUT(s[i]);
        }
        int e = s[0] == '0' ? 0 : d->exp + len - 1;
        PUT('e');
        PUT(e < 0 ? '-' : '+');
        char t[8];
        int tn = 0;
        unsigned v = (unsigned)(e < 0 ? -e : e);
        do { t[tn++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (tn)
            PUT(t[--tn]);
    } else {
        /* ddd.ddd, with at least f->digits after the point */
        if (d->sgn)
            PUT('-');
        int ip = len + d->exp;                      /* digits before the point */
        if (ip <= 0) {
            PUT('0');
        } else {
            for (int i = 0; i < ip; i++)
                PUT(i < len ? s[i] : '0');
        }
        int fd = d->exp < 0 ? -d->exp : 0;
        if (f->digits > fd)
            fd = f->digits > 60 ? 60 : f->digits;
        if (fd > 0) {
            PUT('.');
            for (int k = 0; k < fd; k++) {
                int i = ip + k;                     /* index into s */
                PUT(i >= 0 && i < len ? s[i] : '0');
            }
        }
    }
    out[o] = 0;
#undef PUT
}
