#pragma once
/*
 * Galley's PDF files (0.96; original code, from ISO 32000-1; docs/GALLEY.md):
 * the objects, the table that finds them, and the filters. An object is
 * looked at where it lies, as a piece of the file (struct slice), never copied.
 */
#include "apps/galley/outline.h"
#include "media/inflate.h"

typedef struct slice val;               /* an object: from its first character to the end of what it is in; n 0: null */
enum { PD_OBJS = 400000, PD_PACKS = 512, PD_PAGES = 5000 };
struct pd_xref { uint8_t kind; uint32_t a, b; };        /* 1: at a. 2: number b in the packed objects a */
static struct slice pd;                 /* the file */
static struct pd_xref *pd_x;
static int pd_nx;
static struct { int num; uint8_t *p; uint32_t n; } pd_pack[PD_PACKS];
static int pd_npack;
static uint32_t pd_pages[PD_PAGES];     /* each page's object number */
static int pd_npages;
static val pd_root;
static const char *pd_trouble;

/* ---- characters ---- */
static bool pd_ws(int c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == 0; }
static bool pd_delim(int c) { return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '/' || c == '%'; }
static val pd_from(val v, uint32_t i) { return i >= v.n ? (val){ v.p + v.n, 0 } : (val){ v.p + i, v.n - i }; }
static val pd_trim(val v)               /* past spaces and comments */
{
    uint32_t i = 0;
    while (i < v.n && (pd_ws(v.p[i]) || v.p[i] == '%')) {
        if (v.p[i] == '%')
            while (i < v.n && v.p[i] != '\n' && v.p[i] != '\r')
                i++;
        else
            i++;
    }
    return pd_from(v, i);
}
static uint32_t pd_word(val v)          /* the length of a word */
{
    uint32_t i = 0;
    while (i < v.n && !pd_ws(v.p[i]) && !pd_delim(v.p[i]))
        i++;
    return i;
}
static bool pd_isw(val v, const char *w)
{
    uint32_t k = (uint32_t)strlen(w);
    return v.n >= k && !memcmp(v.p, w, k) && (v.n == k || pd_ws(v.p[k]) || pd_delim(v.p[k]));
}
static bool pd_name(val v, const char *w)       /* is it the name /w? */
{
    return v.n && v.p[0] == '/' && pd_isw((val){ v.p + 1, v.n - 1 }, w);
}
static val pd_after(val v)              /* past one object (not following a reference) */
{
    v = pd_trim(v);
    if (!v.n)
        return v;
    int c = v.p[0];
    uint32_t i = 1;
    if (c == '(') {
        int deep = 1;
        for (; i < v.n && deep; i++)
            if (v.p[i] == '\\')
                i++;
            else
                deep += v.p[i] == '(' ? 1 : v.p[i] == ')' ? -1 : 0;
        return pd_from(v, i);
    }
    if (c == '<' && (v.n < 2 || v.p[1] != '<')) {
        while (i < v.n && v.p[i] != '>')
            i++;
        return pd_from(v, i + 1);
    }
    if (c == '[' || c == '<' || c == '{') {     /* without calling itself, so that no depth is too much */
        int deep = 0;
        val w = v;
        do {
            w = pd_trim(w);
            if (!w.n)
                return w;
            int k = w.p[0];
            if (k == '[' || k == '{')
                deep++, w = pd_from(w, 1);
            else if (k == '<' && w.n > 1 && w.p[1] == '<')
                deep++, w = pd_from(w, 2);
            else if (k == ']' || k == '}')
                deep--, w = pd_from(w, 1);
            else if (k == '>')
                deep--, w = pd_from(w, w.n > 1 && w.p[1] == '>' ? 2 : 1);
            else if (k == '(' || k == '<')
                w = pd_after(w);
            else
                w = pd_from(w, MAX(pd_word(pd_from(w, k == '/' || k == ')' ? 1 : 0)) + (k == '/' || k == ')' ? 1 : 0), 1u));
        } while (deep > 0);
        return w;
    }
    if (c == '/')
        return pd_from(v, 1 + pd_word(pd_from(v, 1)));
    return pd_from(v, MAX(pd_word(v), 1u));
}
static bool pd_digits(val v, uint32_t *o, uint32_t *n)
{
    uint32_t i = *o, x = 0, from = i;
    while (i < v.n && v.p[i] >= '0' && v.p[i] <= '9' && i - from < 10)
        x = x * 10 + (uint32_t)(v.p[i++] - '0');
    *n = x, *o = i;
    return i > from;
}
static bool pd_ref(val v, uint32_t *num)        /* "12 0 R"? */
{
    uint32_t o = 0, g;
    v = pd_trim(v);
    if (!pd_digits(v, &o, num) || o >= v.n || !pd_ws(v.p[o]))
        return false;
    while (o < v.n && pd_ws(v.p[o]))
        o++;
    if (!pd_digits(v, &o, &g) || o >= v.n || !pd_ws(v.p[o]))
        return false;
    while (o < v.n && pd_ws(v.p[o]))
        o++;
    return pd_isw(pd_from(v, o), "R");
}
static fx pd_fx(val v)                  /* a number; 0 if it isn't */
{
    v = pd_trim(v);
    int64_t w = 0, f = 0, unit = 1;
    uint32_t i = 0;
    bool neg = false;
    while (i < v.n && (v.p[i] == '-' || v.p[i] == '+'))
        neg |= v.p[i++] == '-';
    while (i < v.n && v.p[i] >= '0' && v.p[i] <= '9')
        w = w * 10 + v.p[i++] - '0', w = MIN(w, 1000000000LL);      /* (MIN looks at things twice) */
    if (i < v.n && v.p[i] == '.')
        for (i++; i < v.n && v.p[i] >= '0' && v.p[i] <= '9'; i++)
            if (unit < 1000000000LL)
                f = f * 10 + v.p[i] - '0', unit *= 10;
    fx r = w * FX1 + (f * FX1 + unit / 2) / unit;
    return neg ? -r : r;
}
static bool pd_isnum(val v) { return v.n && ((v.p[0] >= '0' && v.p[0] <= '9') || v.p[0] == '-' || v.p[0] == '+' || v.p[0] == '.'); }

/* ---- filters ---- */
struct bytes { uint8_t *p; uint32_t n, cap; };
enum { PD_MOST = 40 << 20 };
static bool by_room(struct bytes *b, uint32_t more)
{
    if (b->n + more <= b->cap)
        return true;
    uint32_t cap = MAX(b->cap * 2, b->n + more + 256);
    if (b->n + more > PD_MOST)
        return false;
    uint8_t *p = og_alloc(cap);
    if (!p)
        return false;
    if (b->n)
        memcpy(p, b->p, b->n);
    og_free(b->p);
    b->p = p, b->cap = cap;
    return true;
}
static bool by_put(struct bytes *b, int c)
{
    if (b->n >= b->cap && !by_room(b, 1))
        return false;
    b->p[b->n++] = (uint8_t)c;
    return true;
}
static void pd_inflate(val v, struct bytes *o)
{
    uint32_t skip = v.n > 2 && (v.p[0] & 15) == 8 && (v.p[0] << 8 | v.p[1]) % 31 == 0 ? 2 : 0;
    for (uint32_t cap = MAX(v.n * 5, 4096u);; cap = MIN(cap * 3, (uint32_t)PD_MOST)) {
        if (!(o->p = og_alloc(cap)))
            return;
        size_t used = 0;
        int64_t n = inflate_raw(v.p + skip, v.n - skip, o->p, cap, &used);
        if (n >= 0) {
            o->n = (uint32_t)n, o->cap = cap;
            return;
        }
        if (cap >= PD_MOST || cap > (uint64_t)v.n * 1200) {
            /* damaged, or cut short: keep the good beginning, whose end the zeros after it show */
            o->n = cap, o->cap = cap;
            while (o->n && !o->p[o->n - 1])
                o->n--;
            return;
        }
        og_free(o->p);
        o->p = NULL;
    }
}
static void pd_lzw(val v, struct bytes *o, bool early)
{
    static uint16_t prev[4097];
    static uint8_t last[4097], st[4098];
    int bits = 9, next = 258, old = -1, first = 0;
    uint32_t acc = 0;
    for (uint32_t i = 0, have = 0;;) {
        while (have < (uint32_t)bits) {
            if (i >= v.n)
                return;
            acc = acc << 8 | v.p[i++], have += 8;
        }
        int c = (int)(acc >> (have - (uint32_t)bits) & ((1u << bits) - 1));
        have -= (uint32_t)bits;
        if (c == 257)
            return;
        if (c == 256) {
            bits = 9, next = 258, old = -1;
            continue;
        }
        int k = 0, x = c;
        if (c >= next) {
            if (old < 0 || c > next)
                return;
            st[k++] = (uint8_t)first, x = old;
        }
        while (x >= 258 && k < 4097)
            st[k++] = last[x], x = prev[x];
        if (x > 255)
            return;
        st[k++] = (uint8_t)x, first = x;
        while (k)
            if (!by_put(o, st[--k]))
                return;
        if (old >= 0 && next < 4096)
            prev[next] = (uint16_t)old, last[next++] = (uint8_t)first;
        old = c;
        int lim = next + (early ? 1 : 0);
        bits = lim > 2048 ? 12 : lim > 1024 ? 11 : lim > 512 ? 10 : 9;
        if (lim == 2048 || lim == 1024 || lim == 512)
            bits++;
        bits = MIN(bits, 12);
    }
}
static int pd_hexit(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static void pd_hex(val v, struct bytes *o)
{
    int half = -1;
    for (uint32_t i = 0; i < v.n && v.p[i] != '>'; i++) {
        int h = pd_hexit(v.p[i]);
        if (h < 0)
            continue;
        if (half < 0)
            half = h;
        else if (by_put(o, half << 4 | h))
            half = -1;
        else
            return;
    }
    if (half >= 0)
        by_put(o, half << 4);
}
static void pd_a85(val v, struct bytes *o)
{
    uint32_t x = 0;
    int k = 0;
    for (uint32_t i = 0; i < v.n && v.p[i] != '~'; i++) {
        int c = v.p[i];
        if (c == 'z' && !k) {
            for (int j = 0; j < 4; j++)
                by_put(o, 0);
        } else if (c >= '!' && c <= 'u') {
            x = x * 85 + (uint32_t)(c - '!');
            if (++k == 5) {
                for (int j = 24; j >= 0; j -= 8)
                    if (!by_put(o, (int)(x >> j & 255)))
                        return;
                x = 0, k = 0;
            }
        }
    }
    if (k > 1) {
        for (int j = k; j < 5; j++)
            x = x * 85 + 84;
        for (int j = 0; j < k - 1; j++)
            by_put(o, (int)(x >> (24 - 8 * j) & 255));
    }
}
static void pd_runs(val v, struct bytes *o)
{
    for (uint32_t i = 0; i < v.n && v.p[i] != 128;) {
        int c = v.p[i++];
        if (c < 128)
            for (int j = 0; j <= c && i < v.n; j++)
                if (!by_put(o, v.p[i++]))
                    return;
        if (c > 128 && i < v.n) {
            for (int j = 0; j < 257 - c; j++)
                if (!by_put(o, v.p[i]))
                    return;
            i++;
        }
    }
}
static void pd_predict(struct bytes *b, int kind, int colours, int bpc, int columns)
{
    if (kind < 2 || colours < 1 || colours > 32 || columns < 1 || columns > 100000 || (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16))
        return;
    uint32_t row = (uint32_t)(colours * bpc * columns + 7) / 8, bpp = (uint32_t)MAX(colours * bpc / 8, 1), out = 0;
    if (kind == 2) {
        if (bpc == 8)
            for (uint32_t r = 0; r + row <= b->n; r += row)
                for (uint32_t i = bpp; i < row; i++)
                    b->p[r + i] = (uint8_t)(b->p[r + i] + b->p[r + i - bpp]);
        return;
    }
    for (uint32_t in = 0; in < b->n; in += row + 1) {
        int f = b->p[in];
        uint32_t n = MIN(row, b->n - in - 1);
        uint8_t *q = b->p + out, *up = out ? q - row : NULL;
        memmove(q, b->p + in + 1, n);
        for (uint32_t i = 0; i < n; i++) {
            int a = i >= bpp ? q[i - bpp] : 0, u = up ? up[i] : 0, c = up && i >= bpp ? up[i - bpp] : 0, p = a + u - c;
            int pa = ABS(p - a), pb = ABS(p - u), pc = ABS(p - c);
            q[i] = (uint8_t)(q[i] + (f == 1 ? a : f == 2 ? u : f == 3 ? (a + u) / 2 : f == 4 ? (pa <= pb && pa <= pc ? a : pb <= pc ? u : c) : 0));
        }
        memset(q + n, 0, row - n);
        out += row;
        if (n < row)
            break;
    }
    b->n = MIN(out, b->n);
}

static val pd_obj(uint32_t num);
static int pd_int(val v, int other);
static bool pd_true(val v);
static val pd_get(val d, const char *key);
/* ---- faxes, which scanners make (ITU-T T.4 and T.6) ---- */
static const uint16_t ccitt_white[104][2] = {   /* a code with a 1 before it, and its run */
    { 309, 0 }, { 71, 1 }, { 23, 2 }, { 24, 3 }, { 27, 4 }, { 28, 5 }, { 30, 6 }, { 31, 7 }, { 51, 8 }, { 52, 9 }, { 39, 10 }, { 40, 11 }, { 72, 12 },
    { 67, 13 }, { 116, 14 }, { 117, 15 }, { 106, 16 }, { 107, 17 }, { 167, 18 }, { 140, 19 }, { 136, 20 }, { 151, 21 }, { 131, 22 }, { 132, 23 },
    { 168, 24 }, { 171, 25 }, { 147, 26 }, { 164, 27 }, { 152, 28 }, { 258, 29 }, { 259, 30 }, { 282, 31 }, { 283, 32 }, { 274, 33 }, { 275, 34 },
    { 276, 35 }, { 277, 36 }, { 278, 37 }, { 279, 38 }, { 296, 39 }, { 297, 40 }, { 298, 41 }, { 299, 42 }, { 300, 43 }, { 301, 44 }, { 260, 45 },
    { 261, 46 }, { 266, 47 }, { 267, 48 }, { 338, 49 }, { 339, 50 }, { 340, 51 }, { 341, 52 }, { 292, 53 }, { 293, 54 }, { 344, 55 }, { 345, 56 },
    { 346, 57 }, { 347, 58 }, { 330, 59 }, { 331, 60 }, { 306, 61 }, { 307, 62 }, { 308, 63 }, { 59, 64 }, { 50, 128 }, { 87, 192 }, { 183, 256 },
    { 310, 320 }, { 311, 384 }, { 356, 448 }, { 357, 512 }, { 360, 576 }, { 359, 640 }, { 716, 704 }, { 717, 768 }, { 722, 832 }, { 723, 896 },
    { 724, 960 }, { 725, 1024 }, { 726, 1088 }, { 727, 1152 }, { 728, 1216 }, { 729, 1280 }, { 730, 1344 }, { 731, 1408 }, { 664, 1472 },
    { 665, 1536 }, { 666, 1600 }, { 88, 1664 }, { 667, 1728 }, { 2056, 1792 }, { 2060, 1856 }, { 2061, 1920 }, { 4114, 1984 }, { 4115, 2048 },
    { 4116, 2112 }, { 4117, 2176 }, { 4118, 2240 }, { 4119, 2304 }, { 4124, 2368 }, { 4125, 2432 }, { 4126, 2496 }, { 4127, 2560 },
};
static const uint16_t ccitt_black[104][2] = {   /* a code with a 1 before it, and its run */
    { 1079, 0 }, { 10, 1 }, { 7, 2 }, { 6, 3 }, { 11, 4 }, { 19, 5 }, { 18, 6 }, { 35, 7 }, { 69, 8 }, { 68, 9 }, { 132, 10 }, { 133, 11 },
    { 135, 12 }, { 260, 13 }, { 263, 14 }, { 536, 15 }, { 1047, 16 }, { 1048, 17 }, { 1032, 18 }, { 2151, 19 }, { 2152, 20 }, { 2156, 21 },
    { 2103, 22 }, { 2088, 23 }, { 2071, 24 }, { 2072, 25 }, { 4298, 26 }, { 4299, 27 }, { 4300, 28 }, { 4301, 29 }, { 4200, 30 }, { 4201, 31 },
    { 4202, 32 }, { 4203, 33 }, { 4306, 34 }, { 4307, 35 }, { 4308, 36 }, { 4309, 37 }, { 4310, 38 }, { 4311, 39 }, { 4204, 40 }, { 4205, 41 },
    { 4314, 42 }, { 4315, 43 }, { 4180, 44 }, { 4181, 45 }, { 4182, 46 }, { 4183, 47 }, { 4196, 48 }, { 4197, 49 }, { 4178, 50 }, { 4179, 51 },
    { 4132, 52 }, { 4151, 53 }, { 4152, 54 }, { 4135, 55 }, { 4136, 56 }, { 4184, 57 }, { 4185, 58 }, { 4139, 59 }, { 4140, 60 }, { 4186, 61 },
    { 4198, 62 }, { 4199, 63 }, { 1039, 64 }, { 4296, 128 }, { 4297, 192 }, { 4187, 256 }, { 4147, 320 }, { 4148, 384 }, { 4149, 448 }, { 8300, 512 },
    { 8301, 576 }, { 8266, 640 }, { 8267, 704 }, { 8268, 768 }, { 8269, 832 }, { 8306, 896 }, { 8307, 960 }, { 8308, 1024 }, { 8309, 1088 },
    { 8310, 1152 }, { 8311, 1216 }, { 8274, 1280 }, { 8275, 1344 }, { 8276, 1408 }, { 8277, 1472 }, { 8282, 1536 }, { 8283, 1600 }, { 8292, 1664 },
    { 8293, 1728 }, { 2056, 1792 }, { 2060, 1856 }, { 2061, 1920 }, { 4114, 1984 }, { 4115, 2048 }, { 4116, 2112 }, { 4117, 2176 }, { 4118, 2240 },
    { 4119, 2304 }, { 4124, 2368 }, { 4125, 2432 }, { 4126, 2496 }, { 4127, 2560 },
};
struct fax { val v; uint32_t bit; };
static uint32_t fax_peek(const struct fax *f, int n)    /* the next n bits, up to 24 */
{
    uint32_t b = f->bit >> 3, x = 0;
    for (uint32_t i = 0; i < 4; i++)
        x = x << 8 | (b + i < f->v.n ? f->v.p[b + i] : 0);
    return x << (f->bit & 7) >> (32 - n);
}
static int fax_run(struct fax *f, bool black)   /* a whole run; -1: not one */
{
    int all = 0;
    for (;;) {
        const uint16_t (*t)[2] = black ? ccitt_black : ccitt_white;
        int got = -1;
        for (int n = 2; n <= 13 && got < 0; n++) {
            uint32_t c = 1u << n | fax_peek(f, n);
            for (int i = 0; i < 104; i++)
                if (t[i][0] == c) {
                    got = t[i][1];
                    f->bit += (uint32_t)n;
                    break;
                }
        }
        if (got < 0)
            return -1;
        all += got;
        if (got < 64 || all > 100000)
            return all;
    }
}
static void pd_fax(val v, val parms, int h, struct bytes *o)     /* one bit a pixel, 0 black */
{
    struct fax f = { v, 0 };
    int k = pd_int(pd_get(parms, "K"), 0), rows = pd_int(pd_get(parms, "Rows"), h);
    int w = pd_int(pd_get(parms, "Columns"), 1728);
    bool align = pd_true(pd_get(parms, "EncodedByteAlign")), black1 = pd_true(pd_get(parms, "BlackIs1"));
    if (w < 1 || w > 30000)
        return;
    rows = MAX(rows, h);
    uint32_t row = (uint32_t)(w + 7) / 8;
    int32_t *mem = og_alloc((size_t)(w + 8) * 8), *ref = mem, *cur = mem + w + 8;     /* where the colour changes */
    if (!mem || rows < 1 || (int64_t)row * rows > PD_MOST || !by_room(o, row * (uint32_t)rows)) {
        og_free(mem);
        return;
    }
    memset(o->p, 255, row * (uint32_t)rows);
    ref[0] = ref[1] = ref[2] = ref[3] = w;
    for (int y = 0; y < rows && f.bit < v.n * 8; y++) {
        bool flat = k == 0;
        if (align)
            f.bit = (f.bit + 7) & ~7u;
        if (k >= 0) {                   /* lines may begin with a mark: eleven 0s and a 1 */
            uint32_t at = f.bit;
            while (at < v.n * 8 && !(v.p[at >> 3] >> (7 - (at & 7)) & 1))
                at++;
            if (at - f.bit >= 11) {
                f.bit = at + 1;
                if (k > 0)
                    flat = fax_peek(&f, 1), f.bit++;
                if (fax_peek(&f, 12) == 1)      /* two together: the end */
                    break;
            } else if (k > 0) {
                flat = fax_peek(&f, 1), f.bit++;
            }
        }
        int n = 0, a0 = 0, b = 0;
        bool black = false, bad = false;
        if (flat) {
            while (a0 < w) {
                int r = fax_run(&f, black);
                if (r < 0) {
                    bad = true;
                    break;
                }
                a0 = MIN(a0 + r, w);
                cur[n++] = a0;
                black = !black;
                if (n > w)
                    break;
            }
        } else {
            a0 = -1;
            while (a0 < w && n <= w) {
                /* b1: the first change past a0 on the line above, to the other colour */
                b = 0;
                while (ref[b] < w && (ref[b] <= a0 || (b & 1) != (int)black))
                    b++;
                int b1 = ref[b], b2 = b1 < w ? ref[b + 1] : w, from = MAX(a0, 0);
                uint32_t c = fax_peek(&f, 7);
                int len, to;
                if (c >> 6)                 len = 1, to = b1;
                else if (c >> 4 == 3)       len = 3, to = b1 + 1;
                else if (c >> 4 == 2)       len = 3, to = b1 - 1;
                else if (c >> 1 == 3)       len = 6, to = b1 + 2;
                else if (c >> 1 == 2)       len = 6, to = b1 - 2;
                else if (c == 3)            len = 7, to = b1 + 3;
                else if (c == 2)            len = 7, to = b1 - 3;
                else if (c >> 3 == 1) {     /* pass */
                    f.bit += 4;
                    a0 = b2;
                    continue;
                } else if (c >> 4 == 1) {   /* two runs */
                    f.bit += 3;
                    int r1 = fax_run(&f, black), r2 = r1 < 0 ? -1 : fax_run(&f, !black);
                    if (r2 < 0) {
                        bad = true;
                        break;
                    }
                    cur[n++] = MIN(from + r1, w);
                    cur[n++] = a0 = MIN(from + r1 + r2, w);
                    continue;
                } else {
                    bad = true;             /* the end, or damage */
                    break;
                }
                f.bit += (uint32_t)len;
                cur[n++] = a0 = MIN(MAX(to, from), w);
                black = !black;
            }
        }
        if (bad && !n && k < 0)
            break;
        cur[n] = cur[n + 1] = cur[n + 2] = cur[n + 3] = w;
        for (int i = 0; i < n; i += 2)
            for (int x = cur[i]; x < cur[i + 1]; x++)
                o->p[(uint32_t)y * row + (uint32_t)(x >> 3)] &= (uint8_t)~(128 >> (x & 7));
        int32_t *t = ref;
        ref = cur, cur = t;
        if (bad && k < 0)
            break;
    }
    o->n = row * (uint32_t)rows;
    for (uint32_t i = 0; black1 && i < o->n; i++)
        o->p[i] = (uint8_t)~o->p[i];
    og_free(mem);
}

/* ---- finding objects ---- */
static val pd_go(val v)                 /* through references to the thing itself */
{
    uint32_t n;
    v = pd_trim(v);
    for (int i = 0; i < 8 && pd_ref(v, &n); i++)
        v = pd_trim(pd_obj(n));
    return pd_isw(v, "null") ? (val){ v.p, 0 } : v;
}
static bool pd_isdict(val v) { return v.n > 1 && v.p[0] == '<' && v.p[1] == '<'; }
static val pd_raw(val d, const char *key)       /* a dictionary's entry, as it stands */
{
    d = pd_trim(d);
    if (!pd_isdict(d))
        return (val){ d.p, 0 };
    val v = pd_trim(pd_from(d, 2));
    while (v.n && v.p[0] == '/') {
        val w = pd_trim(pd_after(v));
        if (pd_name(v, key))
            return w;
        uint32_t num;
        if (pd_ref(w, &num))
            w = pd_after(pd_after(w));
        v = pd_trim(pd_after(w));
    }
    return (val){ d.p, 0 };
}
static val pd_get(val d, const char *key) { return pd_go(pd_raw(d, key)); }
static val pd_get2(val d, const char *key, const char *shorter)
{
    val v = pd_get(d, key);
    return v.n ? v : pd_get(d, shorter);
}
static int pd_int(val v, int other)
{
    fx x = pd_fx(v);
    return pd_isnum(v) ? (int)(x >= 0 ? x >> 20 : -(-x >> 20)) : other;
}
static bool pd_true(val v) { return pd_isw(v, "true"); }
static bool pd_each(val *it, val *v)    /* an array's things in turn: *it starts as the array */
{
    if (it->n && it->p[0] == '[' && it->p == v->p)
        *it = pd_from(*it, 1);
    *it = pd_trim(*it);
    if (!it->n || it->p[0] == ']')
        return false;
    uint32_t num;
    *v = *it;
    *it = pd_ref(*it, &num) ? pd_after(pd_after(pd_after(*it))) : pd_after(*it);
    if (it->p == v->p)
        return false;
    return true;
}
#define PD_EACH(arr, v) for (val v##_it = (arr), v = v##_it; v##_it.n && (v.p != v##_it.p || v##_it.p[0] == '[') && pd_each(&v##_it, &v);)
static val pd_at(val a, int i)
{
    if (!a.n || a.p[0] != '[')
        return (val){ a.p, 0 };
    PD_EACH(a, v)
        if (!i--)
            return pd_go(v);
    return (val){ a.p, 0 };
}
static int pd_nums(val a, fx *o, int most)      /* an array of numbers; how many */
{
    int n = 0;
    if (a.n && a.p[0] == '[')
        PD_EACH(a, v)
            if (n < most)
                o[n++] = pd_fx(pd_go(v));
    return n;
}

/* A stream's bytes, unpacked as far as a picture's own packing: then *left
 * is that filter's name. The caller frees o->p. */
static bool pd_raw_stream(val d, val *o)
{
    val e = pd_trim(pd_after(d));
    if (!pd_isdict(d) || !pd_isw(e, "stream"))
        return false;
    e = pd_from(e, 6);
    if (e.n && e.p[0] == '\r')
        e = pd_from(e, 1);
    if (e.n && e.p[0] == '\n')
        e = pd_from(e, 1);
    int len = pd_int(pd_get(d, "Length"), -1);
    if (len >= 0 && (uint32_t)len <= e.n && pd_isw(pd_trim(pd_from(e, (uint32_t)len)), "endstream")) {
        *o = (val){ e.p, (uint32_t)len };
        return true;
    }
    for (uint32_t i = 0; i + 9 <= e.n; i++)
        if (e.p[i] == 'e' && !memcmp(e.p + i, "endstream", 9)) {
            *o = (val){ e.p, i };
            return true;
        }
    *o = e;
    return true;
}
static bool pd_unpack(val d, val raw, struct bytes *o, val *left, val *parms)
{
    val f = pd_get2(d, "Filter", "F"), dp = pd_get2(d, "DecodeParms", "DP");
    int nf = 0;
    val fs[8] = { { 0 } }, ps[8] = { { 0 } };
    if (f.n && f.p[0] == '/')
        fs[nf] = f, ps[nf++] = dp.n && dp.p[0] == '[' ? pd_at(dp, 0) : dp;
    else if (f.n && f.p[0] == '[')
        for (; nf < 8 && (fs[nf] = pd_at(f, nf)).n; nf++)
            ps[nf] = pd_at(dp, nf);
    *left = (val){ d.p, 0 };
    if (parms)
        *parms = *left;
    memset(o, 0, sizeof *o);
    val in = raw;
    for (int i = 0; i < nf; i++) {
        struct bytes b = { 0 };
        if (pd_name(fs[i], "FlateDecode") || pd_name(fs[i], "Fl"))
            pd_inflate(in, &b);
        else if (pd_name(fs[i], "LZWDecode") || pd_name(fs[i], "LZW"))
            pd_lzw(in, &b, pd_int(pd_get(ps[i], "EarlyChange"), 1) != 0);
        else if (pd_name(fs[i], "ASCIIHexDecode") || pd_name(fs[i], "AHx"))
            pd_hex(in, &b);
        else if (pd_name(fs[i], "ASCII85Decode") || pd_name(fs[i], "A85"))
            pd_a85(in, &b);
        else if (pd_name(fs[i], "RunLengthDecode") || pd_name(fs[i], "RL"))
            pd_runs(in, &b);
        else if (pd_name(fs[i], "CCITTFaxDecode") || pd_name(fs[i], "CCF"))
            pd_fax(in, ps[i], pd_int(pd_get2(d, "Height", "H"), 0), &b);
        else if (pd_name(fs[i], "Crypt"))
            continue;
        else {
            *left = fs[i];
            if (parms)
                *parms = ps[i];
            break;
        }
        pd_predict(&b, pd_int(pd_get(ps[i], "Predictor"), 1), pd_int(pd_get(ps[i], "Colors"), 1), pd_int(pd_get(ps[i], "BitsPerComponent"), 8),
                   pd_int(pd_get(ps[i], "Columns"), 1));
        og_free(o->p);
        *o = b;
        in = (val){ b.p, b.n };
        if (!b.p)
            return false;
    }
    if (!o->p) {                        /* nothing to undo: a copy */
        if (!by_room(o, in.n + 1))
            return false;
        memcpy(o->p, in.p, in.n);
        o->n = in.n;
    }
    return true;
}
static bool pd_stream(val d, struct bytes *o)
{
    val raw, left;
    memset(o, 0, sizeof *o);
    if (!pd_raw_stream(d, &raw))
        return false;
    if (pd_unpack(d, raw, o, &left, NULL) && !left.n)
        return true;
    og_free(o->p);
    memset(o, 0, sizeof *o);
    return false;
}

static val pd_body(uint32_t at, int64_t want)   /* what follows "12 0 obj"; want -1: any number */
{
    val v = pd_trim(pd_from(pd, at));
    uint32_t num, gen, o = 0;
    if (!pd_digits(v, &o, &num) || (want >= 0 && num != want))
        return (val){ pd.p, 0 };
    v = pd_trim(pd_from(v, o));
    o = 0;
    if (!pd_digits(v, &o, &gen))
        return (val){ pd.p, 0 };
    v = pd_trim(pd_from(v, o));
    return v.n > 3 && !memcmp(v.p, "obj", 3) ? pd_trim(pd_from(v, 3)) : (val){ pd.p, 0 };
}
static val pd_obj(uint32_t num)
{
    static int deep;
    val none = { pd.p, 0 };
    if (num >= (uint32_t)pd_nx || !pd_x[num].kind)
        return none;
    if (pd_x[num].kind == 1)
        return pd_body(pd_x[num].a, num);
    int k = 0, host = (int)pd_x[num].a;
    while (k < pd_npack && pd_pack[k].num != host)
        k++;
    if (k == pd_npack) {
        struct bytes b;
        if (k == PD_PACKS || deep > 3 || host >= pd_nx || pd_x[host].kind != 1)
            return none;
        deep++;
        bool ok = pd_stream(pd_obj((uint32_t)host), &b);
        deep--;
        if (k != pd_npack)
            ok = false;
        if (!ok) {
            og_free(b.p);
            return none;
        }
        pd_pack[pd_npack].num = host, pd_pack[pd_npack].p = b.p, pd_pack[pd_npack++].n = b.n;
    }
    /* pairs of numbers and places come first, then the objects */
    val s = { pd_pack[k].p, pd_pack[k].n }, head = pd_obj((uint32_t)host), v = s;
    int n = pd_int(pd_get(head, "N"), 0), first = pd_int(pd_get(head, "First"), 0);
    for (int i = 0; i < n && v.n; i++) {
        v = pd_trim(v);
        uint32_t a, b, o = 0;
        if (!pd_digits(v, &o, &a))
            break;
        v = pd_trim(pd_from(v, o));
        o = 0;
        if (!pd_digits(v, &o, &b))
            break;
        v = pd_from(v, o);
        if (a == num)
            return first >= 0 ? pd_trim(pd_from(s, (uint32_t)first + b)) : none;
    }
    return none;
}

static bool pd_room(uint32_t n)         /* the table has places up to n */
{
    if (n > PD_OBJS)
        return false;
    if ((int)n <= pd_nx)
        return true;
    struct pd_xref *x = og_alloc((n + 64) * sizeof *x);
    if (!x)
        return false;
    if (pd_nx)
        memcpy(x, pd_x, (size_t)pd_nx * sizeof *x);
    og_free(pd_x);
    pd_x = x;
    pd_nx = (int)n;
    return true;
}
static uint32_t pd_field(const uint8_t *p, int w, uint32_t other)
{
    uint32_t v = w ? 0 : other;
    while (w--)
        v = v << 8 | *p++;
    return v;
}
static bool pd_table(uint32_t at, val *trailer, uint32_t *prev, uint32_t *hybrid)       /* one table, or stream of one */
{
    val v = pd_trim(pd_from(pd, at));
    *prev = *hybrid = 0;
    if (pd_isw(v, "xref")) {
        v = pd_trim(pd_from(v, 4));
        while (v.n && v.p[0] >= '0' && v.p[0] <= '9') {
            uint32_t first, n, o = 0;
            pd_digits(v, &o, &first);
            v = pd_trim(pd_from(v, o));
            o = 0;
            if (!pd_digits(v, &o, &n) || n > PD_OBJS || first > PD_OBJS || !pd_room(first + n))
                return false;
            v = pd_from(v, o);
            for (uint32_t i = 0; i < n; i++) {
                uint32_t a, b;
                v = pd_trim(v), o = 0;
                if (!pd_digits(v, &o, &a))
                    return false;
                v = pd_trim(pd_from(v, o)), o = 0;
                if (!pd_digits(v, &o, &b))
                    return false;
                v = pd_trim(pd_from(v, o));
                if (v.n && v.p[0] == 'n' && !pd_x[first + i].kind)
                    pd_x[first + i] = (struct pd_xref){ 1, a, b };
                else if (v.n && v.p[0] == 'f' && !pd_x[first + i].kind)
                    pd_x[first + i] = (struct pd_xref){ 0, 1, 0 };
                v = pd_trim(pd_from(v, 1));
            }
        }
        if (!pd_isw(v, "trailer"))
            return false;
        *trailer = pd_trim(pd_from(v, 7));
        *hybrid = (uint32_t)MAX(pd_int(pd_raw(*trailer, "XRefStm"), 0), 0);
    } else {
        struct bytes b;
        fx w[3], ix[512];
        *trailer = pd_body(at, -1);
        if (!pd_name(pd_raw(*trailer, "Type"), "XRef") || pd_nums(pd_raw(*trailer, "W"), w, 3) != 3 || !pd_stream(*trailer, &b))
            return false;
        int a = (int)(w[0] >> 20), c = (int)(w[1] >> 20), d = (int)(w[2] >> 20), size = pd_int(pd_raw(*trailer, "Size"), 0), k = pd_nums(pd_raw(*trailer, "Index"), ix, 512);
        if (k < 2)
            ix[0] = 0, ix[1] = FXI(size), k = 2;
        uint32_t o = 0;
        for (int i = 0; i + 1 < k; i += 2)
            for (int64_t j = ix[i] >> 20, e = j + (ix[i + 1] >> 20); j >= 0 && j < e && j < PD_OBJS; j++) {
                if (a < 0 || c < 0 || d < 0 || a > 4 || c > 8 || d > 4 || a + c + d < 1 || o + (uint32_t)(a + c + d) > b.n || !pd_room((uint32_t)j + 1))
                    break;
                uint32_t t = pd_field(b.p + o, a, 1);
                if (!pd_x[j].kind && (t == 1 || t == 2))
                    pd_x[j] = (struct pd_xref){ (uint8_t)t, pd_field(b.p + o + a, c, 0), pd_field(b.p + o + a + c, d, 0) };
                o += (uint32_t)(a + c + d);
            }
        og_free(b.p);
    }
    *prev = (uint32_t)MAX(pd_int(pd_raw(*trailer, "Prev"), 0), 0);
    return true;
}
static void pd_rebuild(void)            /* no table, or a wrong one: look for every "n 0 obj" */
{
    for (int i = 0; i < pd_nx; i++)
        pd_x[i].kind = 0;
    val root = { pd.p, 0 };
    for (uint32_t i = 3; i + 3 < pd.n; i++) {
        if (pd.p[i] == 't' && i + 7 < pd.n && !memcmp(pd.p + i, "trailer", 7)) {
            val r = pd_raw(pd_from(pd, i + 7), "Root");
            root = r.n ? r : root;
        }
        if (pd.p[i] != 'o' || pd.p[i + 1] != 'b' || pd.p[i + 2] != 'j' || !(pd_ws(pd.p[i - 1]) || (pd.p[i - 1] >= '0' && pd.p[i - 1] <= '9')))
            continue;
        uint32_t k = i;
        while (k && pd_ws(pd.p[k - 1]))
            k--;
        while (k && pd.p[k - 1] >= '0' && pd.p[k - 1] <= '9')
            k--;
        while (k && pd_ws(pd.p[k - 1]))
            k--;
        uint32_t e = k, num, o = 0;
        while (k && e - k < 10 && pd.p[k - 1] >= '0' && pd.p[k - 1] <= '9')
            k--;
        if (k == e || !pd_digits(pd_from(pd, k), &o, &num) || num >= PD_OBJS || !pd_room(num + 1))
            continue;
        pd_x[num] = (struct pd_xref){ 1, k, 0 };
    }
    for (int i = 0; i < pd_nx; i++) {   /* packed ones, where no plain one took their number */
        val v = pd_x[i].kind == 1 ? pd_obj((uint32_t)i) : root;
        if (pd_x[i].kind != 1 || !pd_isdict(v))
            continue;
        val t = pd_raw(v, "Type");
        if (pd_name(t, "ObjStm")) {
            struct bytes b;
            if (!pd_stream(v, &b))
                continue;
            val s = { b.p, b.n };
            for (int n = pd_int(pd_get(v, "N"), 0), k = 0; k < n; k++) {
                uint32_t a, c, o = 0;
                s = pd_trim(s);
                if (!pd_digits(s, &o, &a))
                    break;
                s = pd_trim(pd_from(s, o)), o = 0;
                if (!pd_digits(s, &o, &c))
                    break;
                s = pd_from(s, o);
                if (a < PD_OBJS && pd_room(a + 1) && pd_x[a].kind != 1)
                    pd_x[a] = (struct pd_xref){ 2, (uint32_t)i, (uint32_t)k };
            }
            og_free(b.p);
        } else if (pd_name(t, "XRef") && !root.n) {
            root = pd_raw(v, "Root");
        }
    }
    pd_root = pd_go(root);
    for (int i = 0; i < pd_nx && !pd_isdict(pd_get(pd_root, "Pages")); i++)
        if (pd_name(pd_get(pd_obj((uint32_t)i), "Type"), "Catalog"))
            pd_root = pd_obj((uint32_t)i);
}
static void pd_walk(uint32_t num, int deep)     /* the tree of pages */
{
    val v = pd_obj(num), kids = pd_get(v, "Kids");
    if (deep > 40 || pd_npages >= PD_PAGES || !pd_isdict(v))
        return;
    if (!kids.n || pd_name(pd_get(v, "Type"), "Page")) {
        pd_pages[pd_npages++] = num;
        return;
    }
    int left = PD_PAGES;
    PD_EACH(kids, k) {
        uint32_t n;
        if (pd_ref(k, &n) && n != num && left-- > 0)
            pd_walk(n, deep + 1);
    }
}
static void pd_close(void)
{
    for (int i = 0; i < pd_npack; i++)
        og_free(pd_pack[i].p);
    og_free(pd_x);
    pd_x = NULL;
    pd_nx = pd_npack = pd_npages = 0;
    pd = pd_root = (val){ 0 };
}
static bool pd_open(const uint8_t *p, uint32_t n)       /* p stays where it is until pd_close */
{
    uint32_t at = 0, prev, hybrid, num;
    val tr = { p, 0 }, first = tr;
    pd_close();
    pd = (val){ p, n };
    pd_trouble = NULL;
    bool ok = false;
    for (uint32_t i = 0; i < 1024 && i + 5 < n; i++)
        ok |= !memcmp(p + i, "%PDF-", 5);
    if (!ok) {
        pd_trouble = "This is not a PDF file.";
        return false;
    }
    for (uint32_t i = n > 9 ? n - 9 : 0; i > 0 && i + 2048 > n && !at; i--)
        if (!memcmp(p + i, "startxref", 9))
            at = (uint32_t)MAX(pd_int(pd_trim(pd_from(pd, i + 9)), 0), 0);
    ok = at > 0;
    for (int i = 0; ok && at && i < 200; i++, at = prev) {
        ok = pd_table(at, &tr, &prev, &hybrid);
        if (!first.n)
            first = tr;
        val t2;
        uint32_t p2, h2;
        if (ok && hybrid)
            pd_table(hybrid, &t2, &p2, &h2);
        if (prev == at)
            break;
    }
    if (ok)
        pd_root = pd_get(first, "Root");
    if (ok && pd_ref(pd_raw(pd_root, "Pages"), &num))
        pd_walk(num, 0);
    if (!pd_npages) {
        pd_rebuild();
        if (pd_ref(pd_raw(pd_root, "Pages"), &num))
            pd_walk(num, 0);
        for (int i = 0; i < pd_nx && !pd_npages && i < PD_OBJS; i++)    /* not even that: any pages there are */
            if (pd_x[i].kind && pd_name(pd_get(pd_obj((uint32_t)i), "Type"), "Page") && pd_npages < PD_PAGES)
                pd_pages[pd_npages++] = (uint32_t)i;
    }
    if (pd_raw(first, "Encrypt").n) {
        pd_trouble = "This document is locked (encrypted), and Galley can't open those.";
        return false;
    }
    if (!pd_npages)
        pd_trouble = "This file is damaged: no pages could be found in it.";
    return pd_npages > 0;
}
static val pd_page_key(int page, const char *key)       /* a page's, or what it takes from those above it */
{
    val v = page >= 0 && page < pd_npages ? pd_obj(pd_pages[page]) : (val){ pd.p, 0 };
    for (int i = 0; i < 40 && pd_isdict(v); i++) {
        val x = pd_get(v, key);
        if (x.n)
            return x;
        v = pd_get(v, "Parent");
    }
    return (val){ pd.p, 0 };
}
/* A string's bytes, unescaped; how many */
static int pd_string(val v, uint8_t *o, int cap)
{
    int n = 0;
    if (!v.n)
        return 0;
    if (v.p[0] == '<') {
        int half = -1;
        for (uint32_t i = 1; i < v.n && v.p[i] != '>'; i++) {
            int h = pd_hexit(v.p[i]);
            if (h < 0)
                continue;
            if (half < 0)
                half = h;
            else {
                if (n < cap)
                    o[n++] = (uint8_t)(half << 4 | h);
                half = -1;
            }
        }
        if (half >= 0 && n < cap)
            o[n++] = (uint8_t)(half << 4);
        return n;
    }
    if (v.p[0] != '(')
        return 0;
    int deep = 1;
    for (uint32_t i = 1; i < v.n && n < cap; i++) {
        int c = v.p[i];
        if (c == '(')
            deep++;
        else if (c == ')' && !--deep)
            break;
        else if (c == '\\' && i + 1 < v.n) {
            c = v.p[++i];
            if (c >= '0' && c <= '7') {
                int x = c - '0';
                for (int k = 0; k < 2 && i + 1 < v.n && v.p[i + 1] >= '0' && v.p[i + 1] <= '7'; k++)
                    x = x * 8 + v.p[++i] - '0';
                c = x & 255;
            } else if (c == '\r' || c == '\n') {
                i += c == '\r' && i + 1 < v.n && v.p[i + 1] == '\n';
                continue;
            } else {
                c = c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
            }
        }
        o[n++] = (uint8_t)c;
    }
    return n;
}
