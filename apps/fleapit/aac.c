/* AAC sound: see aac.h. Original code. */
#include "aac.h"
#include "aactab.h"
#include "kprintf.h"

#define PI 3.14159265358979323846
enum { MAXCH = 8, ZERO = 0, ESC = 11, NOISE = 13, OUT_PHASE = 14, IN_PHASE = 15 };
enum { ONLY_LONG, LONG_START, EIGHT_SHORT, LONG_STOP };
struct cx { float re, im; };
struct ics {
    int seq, shape, max, ngroup, nwin, nb;
    uint8_t glen[8];
    const uint16_t *band;
    uint8_t cb[8][52];
    int16_t sf[8][52];
    int npulse, pstart, poff[4], pamp[4];
    bool tns;
    struct { int n, res; struct { int len, order; bool down; int8_t c[32]; int bits; } f[4]; } t[8];
};
struct ch { float coef[1024], over[1024]; int shape; };
struct bits { const uint8_t *d; int at, end; bool bad; };
struct aac {
    int sfi, config;
    struct ics ic[2];
    struct ch ch[MAXCH];
    float pcm[MAXCH][1024];
    uint8_t place[MAXCH];               /* 0 left, 1 right, 2 middle, 3 left behind, 4 right behind, 5 nowhere */
    uint32_t seed;
    float cube[8192], two[400];         /* x to the 4/3; 2 to the (i - 200) / 4 */
    float win[2][2][1024];              /* [shape][long, short] */
    struct cx tw[2][512], rot[2][512];  /* the transform's turns, for 512 and for 64 */
    uint16_t rev[2][512];
    uint16_t quick[12][1024];           /* by the next 10 bits: length << 12 | index; 0: a longer one */
};

/* ---- arithmetic that there is no library for ---- */
static double sine(double x)
{
    while (x > PI) x -= 2 * PI;
    while (x < -PI) x += 2 * PI;
    if (x > PI / 2) x = PI - x;
    if (x < -PI / 2) x = -PI - x;
    double t = x, s = x;
    for (int i = 1; i < 12; i++)
        t *= -x * x / (2 * i * (2 * i + 1)), s += t;
    return s;
}
static double cosine(double x) { return sine(x + PI / 2); }
static double cube_root(double v)
{
    double r = v > 1 ? v : 1;
    while (r * r * r > v * 2) r /= 1.5;
    for (int i = 0; i < 30; i++)
        r = (2 * r + v / (r * r)) / 3;
    return r;
}
static double bessel(double x)
{
    double s = 1, t = 1;
    for (int i = 1; i < 60; i++)
        t *= (x / 2 / i) * (x / 2 / i), s += t;
    return s;
}

/* ---- bits ---- */
static uint32_t peek(const struct bits *b, int n)       /* up to 24 */
{
    uint32_t v = 0;
    int at = b->at >> 3, last = b->end >> 3;
    for (int i = 0; i < 4; i++)
        v = v << 8 | (at + i < last ? b->d[at + i] : 0);
    return v << (b->at & 7) >> (32 - n);
}
static void skip(struct bits *b, int n)
{
    b->at += n;
    if (b->at > b->end)
        b->at = b->end, b->bad = true;
}
static int get(struct bits *b, int n)
{
    if (!n)
        return 0;
    int v = (int)peek(b, n);
    skip(b, n);
    return v;
}

static const struct { const uint16_t *code; const uint8_t *len; int n; } books[12] = {
    { NULL, NULL, 0 }, { aa_code1, aa_len1, 81 }, { aa_code2, aa_len2, 81 }, { aa_code3, aa_len3, 81 }, { aa_code4, aa_len4, 81 }, { aa_code5, aa_len5, 81 }, { aa_code6, aa_len6, 81 },
    { aa_code7, aa_len7, 64 }, { aa_code8, aa_len8, 64 }, { aa_code9, aa_len9, 169 }, { aa_code10, aa_len10, 169 }, { aa_code11, aa_len11, 289 },
};
static int huff(struct aac *a, struct bits *b, int book)
{
    uint16_t q = a->quick[book][peek(b, 10)];
    if (q) {
        skip(b, q >> 12);
        return (q & 0xfff) - 1;
    }
    uint32_t v = peek(b, 16);
    for (int i = 0; i < books[book].n; i++)
        if (books[book].len[i] > 10 && v >> (16 - books[book].len[i]) == books[book].code[i]) {
            skip(b, books[book].len[i]);
            return i;
        }
    b->bad = true;
    return 0;
}
static int huff_sf(struct aac *a, struct bits *b)
{
    uint16_t q = a->quick[0][peek(b, 10)];
    if (q) {
        skip(b, q >> 12);
        return (q & 0xfff) - 1;
    }
    uint32_t v = peek(b, 19);
    for (int i = 0; i < 121; i++)
        if (aa_sf_len[i] > 10 && v >> (19 - aa_sf_len[i]) == aa_sf_code[i]) {
            skip(b, aa_sf_len[i]);
            return i;
        }
    b->bad = true;
    return 60;
}

/* ---- what the packets say ---- */
static bool read_info(struct aac *a, struct bits *b, struct ics *s)
{
    skip(b, 1);
    s->seq = get(b, 2);
    s->shape = get(b, 1);
    s->ngroup = 1, s->glen[0] = 1;
    if (s->seq == EIGHT_SHORT) {
        s->max = get(b, 4);
        for (int i = 0; i < 7; i++)
            if (get(b, 1))
                s->glen[s->ngroup - 1]++;
            else
                s->glen[s->ngroup++] = 1;
        s->nwin = 8, s->nb = aa_nshort[a->sfi], s->band = aa_short[a->sfi];
    } else {
        s->max = get(b, 6);
        s->nwin = 1, s->nb = aa_nlong[a->sfi], s->band = aa_long[a->sfi];
        if (get(b, 1))
            return false;                       /* (foretelling is not for this kind) */
    }
    return s->max <= s->nb;
}
static bool read_ics(struct aac *a, struct bits *b, struct ics *s, struct ch *c, bool common)
{
    int gain = get(b, 8);
    if (!common && !read_info(a, b, s))
        return false;
    int w = s->seq == EIGHT_SHORT ? 3 : 5;
    for (int g = 0; g < s->ngroup; g++)
        for (int k = 0; k < s->max;) {
            int cb = get(b, 4), n = 0, v;
            do
                n += v = get(b, w);
            while (v == (1 << w) - 1 && !b->bad);
            if (cb == 12 || k + n > s->max || b->bad)
                return false;
            while (n--)
                s->cb[g][k++] = (uint8_t)cb;
        }
    int sf = gain, pos = 0, noise = gain - 90;
    bool first = true;
    for (int g = 0; g < s->ngroup; g++)
        for (int k = 0; k < s->max; k++) {
            int cb = s->cb[g][k], *p = cb >= OUT_PHASE ? &pos : cb == NOISE ? &noise : &sf;
            if (cb == ZERO) {
                s->sf[g][k] = 0;
                continue;
            }
            if (cb == NOISE && first)
                noise += get(b, 9) - 256, first = false;
            else
                *p += huff_sf(a, b) - 60;
            *p = MIN(255, MAX(-199, *p));
            s->sf[g][k] = (int16_t)*p;
        }
    s->npulse = 0;
    if (get(b, 1)) {
        if (s->seq == EIGHT_SHORT)
            return false;
        s->npulse = get(b, 2) + 1;
        s->pstart = get(b, 6);
        if (s->pstart >= s->nb)
            return false;
        for (int i = 0; i < s->npulse; i++)
            s->poff[i] = get(b, 5), s->pamp[i] = get(b, 4);
    }
    s->tns = get(b, 1);
    if (s->tns) {
        bool sh = s->seq == EIGHT_SHORT;
        for (int i = 0; i < s->nwin; i++) {
            s->t[i].n = get(b, sh ? 1 : 2);
            if (s->t[i].n)
                s->t[i].res = get(b, 1);
            for (int f = 0; f < s->t[i].n; f++) {
                s->t[i].f[f].len = get(b, sh ? 4 : 6);
                int o = s->t[i].f[f].order = get(b, sh ? 3 : 5);
                if (o > 12 + 8)
                    return false;
                if (!o)
                    continue;
                s->t[i].f[f].down = get(b, 1);
                int bits = 3 + s->t[i].res - get(b, 1);
                for (int k = 0; k < o; k++) {
                    int v = get(b, bits);
                    s->t[i].f[f].c[k] = (int8_t)(v >= 1 << (bits - 1) ? v - (1 << bits) : v);
                }
            }
        }
    }
    if (get(b, 1))
        return false;                           /* (a gain of its own: neither) */
    memset(c->coef, 0, sizeof c->coef);
    int win = 0;
    for (int g = 0; g < s->ngroup; win += s->glen[g++])
        for (int k = 0; k < s->max; k++) {
            int cb = s->cb[g][k];
            if (cb == ZERO || cb >= NOISE)
                continue;
            float scale = a->two[s->sf[g][k] - 100 + 200 < 0 ? 0 : s->sf[g][k] + 100];
            for (int w1 = win; w1 < win + s->glen[g]; w1++) {
                float *o = c->coef + w1 * 128 + s->band[k], *end = c->coef + w1 * 128 + s->band[k + 1];
                int n = (int)(s->band[k]);
                while (o < end) {
                    int i = huff(a, b, cb), v[4], m = cb < 5 ? 4 : 2;
                    if (b->bad)
                        return false;
                    if (cb < 5)
                        v[0] = i / 27, v[1] = i / 9 % 3, v[2] = i / 3 % 3, v[3] = i % 3;
                    else if (cb < 7)
                        v[0] = i / 9, v[1] = i % 9;
                    else if (cb < 9)
                        v[0] = i >> 3, v[1] = i & 7;
                    else if (cb < 11)
                        v[0] = i / 13, v[1] = i % 13;
                    else
                        v[0] = i / 17, v[1] = i % 17;
                    if (cb < 3)
                        for (int j = 0; j < 4; j++) v[j]--;
                    else if (cb == 5 || cb == 6)
                        v[0] -= 4, v[1] -= 4;
                    bool neg[4] = { false };
                    if (cb == 3 || cb == 4 || cb > 6)
                        for (int j = 0; j < m; j++)
                            if (v[j])
                                neg[j] = get(b, 1);
                    for (int j = 0; j < m; j++) {
                        if (cb == ESC && v[j] == 16) {
                            int z = 4;
                            while (get(b, 1) && z < 13 && !b->bad)
                                z++;
                            v[j] = (1 << z) + get(b, z);
                        }
                        if (neg[j])
                            v[j] = -v[j];
                    }
                    for (int j = 0; j < m; j++, n++) {
                        int q = v[j];
                        if (s->npulse) {
                            int at = s->band[s->pstart];
                            for (int p = 0; p < s->npulse; p++) {
                                at += s->poff[p];
                                if (at == n)
                                    q = q > 0 ? q + s->pamp[p] : q - s->pamp[p];
                            }
                        }
                        q = MIN(8191, MAX(-8191, q));
                        *o++ = (q < 0 ? -a->cube[-q] : a->cube[q]) * scale;
                    }
                }
            }
        }
    return !b->bad;
}

static void hiss(struct aac *a, struct ics *s, struct ch *c, int g, int win, int k, uint32_t *seed)
{
    for (int w = win; w < win + s->glen[g]; w++) {
        float *o = c->coef + w * 128 + s->band[k], e = 0;
        int n = s->band[k + 1] - s->band[k];
        for (int i = 0; i < n; i++) {
            *seed = *seed * 1664525 + 1013904223;
            o[i] = (float)(int32_t)*seed * (1.0f / 2147483648.0f);
            e += o[i] * o[i];
        }
        float m = a->two[MAX(0, s->sf[g][k] + 200) > 399 ? 399 : MAX(0, s->sf[g][k] + 200)] / (e > 0 ? __builtin_sqrtf(e) : 1);
        for (int i = 0; i < n; i++)
            o[i] *= m;
    }
}
static void noises(struct aac *a, struct ics *s, struct ch *c)
{
    for (int g = 0, win = 0; g < s->ngroup; win += s->glen[g++])
        for (int k = 0; k < s->max; k++)
            if (s->cb[g][k] == NOISE)
                hiss(a, s, c, g, win, k, &a->seed);
}
static void together(struct aac *a, struct ics *s, struct ch *l, struct ch *r, int ms, uint8_t used[8][52])
{
    for (int g = 0, win = 0; g < s->ngroup; win += s->glen[g++])
        for (int k = 0; k < s->max; k++) {
            int cr = s[1].cb[g][k], cl = s[0].cb[g][k];
            bool m = ms == 2 || (ms == 1 && used[g][k]);
            if (cl == NOISE || cr == NOISE) {
                uint32_t as = a->seed;
                if (cl == NOISE)
                    hiss(a, s, l, g, win, k, &a->seed);
                if (cr == NOISE)
                    hiss(a, s + 1, r, g, win, k, m ? &as : &a->seed);
                if (cr == NOISE || cr < NOISE)
                    continue;
            }
            for (int w = win; w < win + s->glen[g]; w++) {
                float *x = l->coef + w * 128, *y = r->coef + w * 128;
                int from = s->band[k], to = s->band[k + 1];
                if (cr >= OUT_PHASE) {
                    float f = a->two[MIN(399, MAX(0, 200 - s[1].sf[g][k]))] * (cr == IN_PHASE ? 1 : -1) * (ms == 1 && used[g][k] ? -1 : 1);
                    for (int i = from; i < to; i++)
                        y[i] = x[i] * f;
                } else if (m) {
                    for (int i = from; i < to; i++) {
                        float p = x[i], q = y[i];
                        x[i] = p + q, y[i] = p - q;
                    }
                }
            }
        }
}
static void shape_noise(struct aac *a, struct ics *s, struct ch *c)
{
    int most = s->seq == EIGHT_SHORT ? aa_tns_short[a->sfi] : aa_tns_long[a->sfi];
    if (!s->tns)
        return;
    most = MIN(most, s->max);
    for (int w = 0; w < s->nwin; w++) {
        int top = s->nb;
        for (int f = 0; f < s->t[w].n; f++) {
            int bot = MAX(0, top - s->t[w].f[f].len), o = s->t[w].f[f].order;
            int from = s->band[MIN(bot, most)], to = s->band[MIN(top, most)];
            top = bot;
            if (!o || from >= to)
                continue;
            float lpc[32], t[32];
            int res = 3 + s->t[w].res;
            for (int m = 0; m < o; m++) {
                int v = s->t[w].f[f].c[m];
                double q = ((1 << (res - 1)) + (v >= 0 ? -0.5 : 0.5)) / (PI / 2);
                float r = (float)sine(v / q);
                for (int i = 0; i < m; i++)
                    t[i] = lpc[i] + r * lpc[m - 1 - i];
                for (int i = 0; i < m; i++)
                    lpc[i] = t[i];
                lpc[m] = r;
            }
            float *x = c->coef + w * 128;
            int d = s->t[w].f[f].down ? -1 : 1, at = d < 0 ? to - 1 : from;
            for (int n = 0; n < to - from; n++, at += d) {
                float v = x[at];
                for (int i = 0; i < MIN(o, n); i++)
                    v -= lpc[i] * x[at - d * (i + 1)];
                x[at] = v;
            }
        }
    }
}

/* ---- from tones to a wave ---- */
static void fft(const struct aac *a, struct cx *z, int k)       /* 512 or 64 */
{
    int n = k ? 64 : 512;
    for (int i = 0; i < n; i++) {
        int j = a->rev[k][i];
        if (j > i) {
            struct cx t = z[i];
            z[i] = z[j], z[j] = t;
        }
    }
    for (int i = 0; i < n; i += 2) {
        struct cx p = z[i], q = z[i + 1];
        z[i] = (struct cx){ p.re + q.re, p.im + q.im }, z[i + 1] = (struct cx){ p.re - q.re, p.im - q.im };
    }
    for (int h = 2; h < n; h *= 2)
        for (int i = 0; i < n; i += 2 * h)
            for (int j = 0; j < h; j++) {
                struct cx w = a->rot[k][j * (n / 2 / h)], *p = &z[i + j], *q = &z[i + j + h];
                float re = q->re * w.re - q->im * w.im, im = q->re * w.im + q->im * w.re;
                q->re = p->re - re, q->im = p->im - im;
                p->re += re, p->im += im;
            }
}
/* n tones to the middle half (n samples) of the 2n-long wave; the rest is the same again, mirrored. */
static void imdct(const struct aac *a, const float *x, float *out, int k)
{
    int n = k ? 128 : 1024, q = n / 2;
    struct cx z[512];
    for (int i = 0; i < q; i++) {
        float re = x[n - 1 - 2 * i], im = x[2 * i];
        struct cx w = a->tw[k][i];
        z[i].re = re * w.re - im * w.im, z[i].im = re * w.im + im * w.re;
    }
    fft(a, z, k);
    for (int i = 0; i < q; i++) {
        struct cx w = a->tw[k][i];
        float re = z[i].re * w.re - z[i].im * w.im, im = z[i].re * w.im + z[i].im * w.re;
        out[2 * i] = re, out[n - 1 - 2 * i] = -im;
    }
}
/* y is the middle of the wave: its first half falls in the first n samples. */
static void rise(float *o, const float *y, const float *w, int n)       /* the rising half, n samples, added */
{
    for (int i = 0; i < n / 2; i++)
        o[i] -= y[n / 2 - 1 - i] * w[i], o[n / 2 + i] += y[i] * w[n / 2 + i];
}
static void fall(float *o, const float *y, const float *w, int n)       /* the falling half */
{
    for (int i = 0; i < n / 2; i++)
        o[i] += y[n / 2 + i] * w[n - 1 - i], o[n / 2 + i] += y[n - 1 - i] * w[n / 2 - 1 - i];
}
static void wave(struct aac *a, const struct ics *s, struct ch *c, float *out)
{
    float y[1024];
    const float *was = a->win[c->shape][0], *was_s = a->win[c->shape][1], *now = a->win[s->shape][0], *now_s = a->win[s->shape][1];
    memcpy(out, c->over, sizeof c->over);
    memset(c->over, 0, sizeof c->over);
    if (s->seq == EIGHT_SHORT) {
        float t[2048];
        memset(t, 0, sizeof t);
        for (int w = 0; w < 8; w++) {
            imdct(a, c->coef + w * 128, y, 1);
            rise(t + 448 + w * 128, y, w ? now_s : was_s, 128);
            fall(t + 576 + w * 128, y, now_s, 128);
        }
        for (int i = 0; i < 1024; i++)
            out[i] += t[i], c->over[i] = t[1024 + i];
    } else {
        imdct(a, c->coef, y, 0);
        if (s->seq == LONG_STOP) {
            /* nothing, a short rise, then all of it */
            float f[1024];
            for (int i = 0; i < 448; i++)
                f[i] = 0, f[1023 - i] = 1;
            memcpy(f + 448, was_s, 128 * sizeof(float));
            rise(out, y, f, 1024);
        } else {
            rise(out, y, was, 1024);
        }
        if (s->seq == LONG_START) {
            float f[1024];
            for (int i = 0; i < 448; i++)
                f[i] = 0, f[1023 - i] = 1;
            memcpy(f + 448, now_s, 128 * sizeof(float));
            fall(c->over, y, f, 1024);
        } else {
            fall(c->over, y, now, 1024);
        }
    }
    c->shape = s->shape;
}

/* ---- the whole ---- */
static void skip_program(struct bits *b)        /* a program_config_element */
{
    skip(b, 4 + 2 + 4);
    int n[6] = { get(b, 4), get(b, 4), get(b, 4), get(b, 2), get(b, 3), get(b, 4) };
    for (int i = 0; i < 2; i++)
        if (get(b, 1))
            skip(b, 4);
    if (get(b, 1))
        skip(b, 3);
    skip(b, 5 * (n[0] + n[1] + n[2]) + 4 * (n[3] + n[4]) + 5 * n[5]);
    b->at = MIN((b->at + 7) & ~7, b->end);
    int c = get(b, 8);
    skip(b, 8 * c);
}
int aac_decode(struct aac *a, const uint8_t *d, int len, int16_t out[2048])
{
    struct bits b = { d, 0, len * 8, false };
    int n = 0, singles = 0, pairs = 0;
    uint8_t used[8][52];
    for (;;) {
        int id = get(&b, 3);
        if (b.bad)
            return 0;
        if (id == 7)
            break;
        if (id == 0 || id == 3) {               /* one channel */
            skip(&b, 4);
            if (n >= MAXCH || !read_ics(a, &b, a->ic, &a->ch[n], false))
                return 0;
            noises(a, a->ic, &a->ch[n]);
            shape_noise(a, a->ic, &a->ch[n]);
            wave(a, a->ic, &a->ch[n], a->pcm[n]);
            a->place[n++] = id == 3 ? 5 : singles++ ? 6 : 2;
        } else if (id == 1) {                   /* two */
            skip(&b, 4);
            int common = get(&b, 1), ms = 0;
            if (n + 2 > MAXCH)
                return 0;
            if (common) {
                if (!read_info(a, &b, &a->ic[0]))
                    return 0;
                a->ic[1] = a->ic[0];
                ms = get(&b, 2);
                if (ms == 1)
                    for (int g = 0; g < a->ic[0].ngroup; g++)
                        for (int k = 0; k < a->ic[0].max; k++)
                            used[g][k] = (uint8_t)get(&b, 1);
            }
            if (!read_ics(a, &b, &a->ic[0], &a->ch[n], common) || !read_ics(a, &b, &a->ic[1], &a->ch[n + 1], common))
                return 0;
            if (common)
                together(a, a->ic, &a->ch[n], &a->ch[n + 1], ms, used);
            else
                noises(a, &a->ic[0], &a->ch[n]), noises(a, &a->ic[1], &a->ch[n + 1]);
            for (int i = 0; i < 2; i++) {
                shape_noise(a, &a->ic[i], &a->ch[n + i]);
                wave(a, &a->ic[i], &a->ch[n + i], a->pcm[n + i]);
                a->place[n + i] = (uint8_t)(pairs ? 3 + i : i);
            }
            n += 2, pairs++;
        } else if (id == 4) {
            skip(&b, 4);
            int align = get(&b, 1), c = get(&b, 8);
            if (c == 255)
                c += get(&b, 8);
            if (align)
                b.at = MIN((b.at + 7) & ~7, b.end);
            skip(&b, c * 8);
        } else if (id == 5) {
            skip_program(&b);
        } else if (id == 6) {
            int c = get(&b, 4);
            if (c == 15)
                c += get(&b, 8) - 1;
            skip(&b, c * 8);
        } else {
            return 0;
        }
    }
    if (!n)
        return 0;
    for (int i = 0; i < 1024; i++) {
        float l = 0, r = 0;
        for (int c = 0; c < n; c++) {
            float v = a->pcm[c][i];
            switch (a->place[c]) {
            case 0: l += v; break;
            case 1: r += v; break;
            case 2: v *= pairs ? 0.7071f : 1, l += v, r += v; break;
            case 3: l += 0.7071f * v; break;
            case 4: r += 0.7071f * v; break;
            case 6: l += 0.5f * v, r += 0.5f * v; break;
            }
        }
        if (n > 2)
            l *= 0.6f, r *= 0.6f;
        l = l > 32767 ? 32767 : l < -32768 ? -32768 : l, r = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
        out[i * 2] = (int16_t)(l < 0 ? l - 0.5f : l + 0.5f), out[i * 2 + 1] = (int16_t)(r < 0 ? r - 0.5f : r + 0.5f);
    }
    return 1024;
}
void aac_restart(struct aac *a)
{
    for (int i = 0; i < MAXCH; i++)
        memset(a->ch[i].over, 0, sizeof a->ch[i].over);
}

static void make_windows(struct aac *a)
{
    for (int k = 0; k < 2; k++) {
        int n = k ? 128 : 1024;
        double alpha = (k ? 6 : 4) * PI, sum = 0, all = 0;
        for (int i = 0; i < n; i++)
            a->win[0][k][i] = (float)sine(PI / (2 * n) * (i + 0.5));
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i <= n; i++) {
                double x = (double)(i - n / 2) / (n / 2), v = bessel(alpha * __builtin_sqrt(1 - x * x));
                if (!pass) {
                    all += v;
                } else if (i < n) {
                    sum += v;
                    a->win[1][k][i] = (float)__builtin_sqrt(sum / all);
                }
            }
    }
}
struct aac *aac_new(void *(*grab)(size_t))
{
    struct aac *a = grab(sizeof *a);
    if (!a)
        return NULL;
    memset(a, 0, sizeof *a);
    return a;
}
static void make_tables(struct aac *a)          /* (by the one who decodes: this is floating point) */
{
    static const double quarter[4] = { 1, 1.18920711500272106672, 1.41421356237309504880, 1.68179283050742908606 };
    for (int i = 0; i < 8192; i++)
        a->cube[i] = i ? (float)(i * cube_root(i)) : 0;
    for (int i = 0; i < 400; i++) {
        double v = quarter[i & 3];
        for (int k = i / 4; k < 50; k++)
            v /= 2;
        for (int k = 50; k < i / 4; k++)
            v *= 2;
        a->two[i] = (float)v;
    }
    make_windows(a);
    for (int k = 0; k < 2; k++) {
        int n = k ? 256 : 2048, q = n / 4;
        double amp = __builtin_sqrt(2.0 / n);
        for (int i = 0; i < q; i++) {
            double t = 2 * PI * (i + 0.125) / n;
            a->tw[k][i] = (struct cx){ (float)(-cosine(t) * amp), (float)(-sine(t) * amp) };
            a->rot[k][i] = (struct cx){ (float)cosine(2 * PI * i / q), (float)sine(2 * PI * i / q) };
            int r = 0;
            for (int j = 1; j < q; j *= 2)
                r = r * 2 + (i & j ? 1 : 0);
            a->rev[k][i] = (uint16_t)r;
        }
    }
    for (int bk = 0; bk < 12; bk++)
        for (int i = 0; i < (bk ? books[bk].n : 121); i++) {
            int l = bk ? books[bk].len[i] : aa_sf_len[i];
            uint32_t c = bk ? books[bk].code[i] : aa_sf_code[i];
            for (int k = 0; l <= 10 && k < 1 << (10 - l); k++)
                a->quick[bk][(c << (10 - l)) + (uint32_t)k] = (uint16_t)(l << 12 | (i + 1));
        }
}
bool aac_setup(struct aac *a, const uint8_t *asc, int len, int *rate)
{
    static const int rates[13] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
    struct bits b = { asc, 0, len * 8, false };
    int type = get(&b, 5), r;
    if (type == 31)
        type = 32 + get(&b, 6);
    a->sfi = get(&b, 4);
    r = a->sfi == 15 ? get(&b, 24) : a->sfi < 13 ? rates[a->sfi] : 0;
    a->config = get(&b, 4);
    if (type == 5 || type == 29) {              /* the HE kinds: what is under the treble */
        if (get(&b, 4) == 15)
            skip(&b, 24);
        type = get(&b, 5);
    }
    if (type != 2 || r < 7000 || get(&b, 1) || b.bad)
        return false;                           /* (the 960-long kind is for broadcasts) */
    if (a->sfi == 15) {
        a->sfi = 0;
        for (int i = 1; i < 13; i++)
            if (ABS(rates[i] - r) < ABS(rates[a->sfi] - r))
                a->sfi = i;
    }
    *rate = r;
    a->seed = 1998;
    make_tables(a);
    return true;
}
