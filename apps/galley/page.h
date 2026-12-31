#pragma once
/*
 * Galley's pages (0.96; original code, from ISO 32000-1 sections 8 to 11;
 * docs/GALLEY.md): the drawing commands of a page, carried out in a picture
 * of 0xRRGGBB pixels, and the words on it with their places.
 */
#include "apps/galley/pdf.h"

/* the program gives these */
static struct slice pg_outline(int i);  /* a font to stand in: serif, sans, typewriter, each plain, bold, italic, both */
static uint32_t *pg_jpeg(const uint8_t *p, uint32_t n, int *w, int *h, int wantw, int wanth);  /* 0xRRGGBB; og_free it */
static bool pg_stop(void);              /* asked now and then: give up? */

enum { PG_TEXT = 60000, PG_FONTS = 48, PG_PTS = 200000 };
struct pg_word { int32_t x0, y0, x1, y1; uint16_t u; };   /* 1/16 points from the page's top left, as it is shown */
static struct pg_word pg_text[PG_TEXT];
static int pg_ntext;

/* ---- more arithmetic ---- */
static fx fx_log2(fx x)
{
    fx r = 0;
    if (x <= 0)
        return -FXI(40);
    while (x < FX1)
        x <<= 1, r -= FX1;
    while (x >= 2 * FX1)
        x >>= 1, r += FX1;
    for (fx b = FX1 / 2; b; b >>= 1) {
        x = fx_mul(x, x);
        if (x >= 2 * FX1)
            x >>= 1, r += b;
    }
    return r;
}
static fx fx_exp2(fx x)
{
    fx r = FX1, root = 2 * FX1, n = x >> 20;
    x &= FX1 - 1;
    for (fx b = FX1 / 2; b; b >>= 1) {
        root = fx_sqrt(root);
        if (x & b)
            r = fx_mul(r, root);
    }
    return n < -30 ? 0 : n < 0 ? r >> -n : n > 25 ? FXI(1 << 25) : r << n;
}
static fx fx_pow(fx x, fx n) { return n == FX1 ? x : !n ? FX1 : x <= 0 ? 0 : fx_exp2(fx_mul(fx_log2(x), n)); }
static fx fx_lim(fx v, fx a, fx b) { return v < a ? a : v > b ? b : v; }

/* ---- streams that are asked for again and again ---- */
static struct { const uint8_t *key; struct bytes b; } pg_kept[16];
static struct slice pg_keep(val d)
{
    static int turn;
    for (int i = 0; i < 16; i++)
        if (pg_kept[i].key == d.p && d.n)
            return (struct slice){ pg_kept[i].b.p, pg_kept[i].b.n };
    int i = turn++ % 16;
    og_free(pg_kept[i].b.p);
    memset(&pg_kept[i], 0, sizeof pg_kept[i]);
    pd_stream(d, &pg_kept[i].b);
    pg_kept[i].key = d.p;
    return (struct slice){ pg_kept[i].b.p, pg_kept[i].b.n };
}

/* ---- functions (7.10) ---- */
static val fn_post(val s, fx *st, int *n, int *budget, bool run)        /* a { } of PostScript; what follows it */
{
    val a = { s.p, 0 }, b = a;
    s = pd_trim(pd_from(s, 1));
#define FN_TOP(k) st[*n - 1 - (k)]
    while (s.n && s.p[0] != '}' && --*budget > 0) {
        val next = pd_after(s);
        if (s.p[0] == '{') {
            a = b, b = s;
        } else if (!run) {
            ;
        } else if (pd_isnum(s)) {
            if (*n < 60)
                st[(*n)++] = pd_fx(s);
        } else if (pd_isw(s, "if") || pd_isw(s, "ifelse")) {
            bool two = pd_isw(s, "ifelse"), yes = *n > 0 && st[--*n];
            if (yes)
                fn_post(two ? a : b, st, n, budget, true);
            else if (two)
                fn_post(b, st, n, budget, true);
        } else {
            static const struct { const char *w; int id, takes; } ops[] = { { "add", 1, 2 }, { "sub", 2, 2 }, { "mul", 3, 2 }, { "div", 4, 2 }, { "idiv", 5, 2 }, { "mod", 6, 2 },
                { "neg", 7, 1 }, { "abs", 8, 1 }, { "sqrt", 9, 1 }, { "exp", 10, 2 }, { "ln", 11, 1 }, { "log", 12, 1 }, { "cvi", 13, 1 }, { "truncate", 13, 1 }, { "cvr", 14, 1 },
                { "floor", 15, 1 }, { "ceiling", 16, 1 }, { "round", 17, 1 }, { "eq", 18, 2 }, { "ne", 19, 2 }, { "gt", 20, 2 }, { "ge", 21, 2 }, { "lt", 22, 2 }, { "le", 23, 2 },
                { "and", 24, 2 }, { "or", 25, 2 }, { "not", 26, 1 }, { "pop", 27, 1 }, { "exch", 28, 2 }, { "dup", 29, 1 }, { "copy", 30, 1 }, { "index", 31, 1 }, { "roll", 32, 2 },
                { "true", 33, 0 }, { "false", 34, 0 } };
            for (unsigned i = 0; i < sizeof ops / sizeof *ops; i++) {
                if (!pd_isw(s, ops[i].w))
                    continue;
                if (*n < ops[i].takes)
                    break;
                fx y = *n > 0 ? FN_TOP(0) : 0, x = *n > 1 ? FN_TOP(1) : 0, r = 0;
                int id = ops[i].id, k = (int)(y >> 20);
                *n -= ops[i].takes;
                bool push = true;
                switch (id) {
                case 1: r = x + y; break;
                case 2: r = x - y; break;
                case 3: r = fx_mul(x, y); break;
                case 4: r = fx_div(x, y); break;
                case 5: r = y >> 20 ? FXI((x >> 20) / (y >> 20)) : 0; break;
                case 6: r = y >> 20 ? FXI((x >> 20) % (y >> 20)) : 0; break;
                case 7: r = -y; break;
                case 8: r = y < 0 ? -y : y; break;
                case 9: r = fx_sqrt(y); break;
                case 10: r = fx_pow(x, y); break;
                case 11: r = fx_mul(fx_log2(y), 726817); break;
                case 12: r = fx_mul(fx_log2(y), 315653); break;
                case 13: r = y < 0 ? -(-y >> 20 << 20) : y >> 20 << 20; break;
                case 14: r = y; break;
                case 15: r = y >> 20 << 20; break;
                case 16: r = (y + FX1 - 1) >> 20 << 20; break;
                case 17: r = (y + FX1 / 2) >> 20 << 20; break;
                case 18: r = x == y ? FX1 : 0; break;
                case 19: r = x != y ? FX1 : 0; break;
                case 20: r = x > y ? FX1 : 0; break;
                case 21: r = x >= y ? FX1 : 0; break;
                case 22: r = x < y ? FX1 : 0; break;
                case 23: r = x <= y ? FX1 : 0; break;
                case 24: r = x & y; break;
                case 25: r = x | y; break;
                case 26: r = y ? 0 : FX1; break;
                case 27: push = false; break;
                case 28: st[(*n)++] = y; r = x; break;
                case 29: st[(*n)++] = y; r = y; break;
                case 30:
                    push = false;
                    for (int j = 0, from = *n - k; from >= 0 && k > 0 && j < k && *n < 60; j++)
                        st[(*n)++] = st[from + j];
                    break;
                case 31: r = k >= 0 && k < *n ? st[*n - 1 - k] : 0; break;
                case 32: {
                    int m = (int)(x >> 20);
                    push = false;
                    if (m > 0 && m <= *n) {
                        fx t[64];
                        for (int j = 0; j < m; j++)
                            t[((j + k) % m + m) % m] = st[*n - m + j];
                        memcpy(st + *n - m, t, sizeof *t * (size_t)m);
                    }
                    break;
                }
                case 33: r = FX1; break;
                default: break;
                }
                if (push && *n < 60)
                    st[(*n)++] = r;
                break;
            }
        }
        s = pd_trim(next);
    }
    return pd_from(s, 1);
}
static int fn_eval(val f, const fx *in, int nin, fx *out, int most)     /* how many came out */
{
    fx dom[16], ran[64], x[8];
    int n = 0, nd = pd_nums(pd_get(f, "Domain"), dom, 16), nr = pd_nums(pd_get(f, "Range"), ran, 64);
    nin = MIN(nin, 8);
    if (f.n && f.p[0] == '[') {         /* one for each */
        for (; n < most; n++) {
            val g = pd_at(f, n);
            if (!g.n || g.p[0] == '[' || !fn_eval(g, in, nin, out + n, 1))
                break;
        }
        return n;
    }
    for (int i = 0; i < nin; i++)
        x[i] = 2 * i + 1 < nd ? fx_lim(in[i], dom[2 * i], dom[2 * i + 1]) : in[i];
    switch (pd_int(pd_get(f, "FunctionType"), -1)) {
    case 2: {
        fx c0[32] = { 0 }, c1[32] = { FX1 }, p = fx_pow(x[0], pd_fx(pd_get(f, "N")));
        int a = pd_nums(pd_get(f, "C0"), c0, 32), b = pd_nums(pd_get(f, "C1"), c1, 32);
        for (n = 0; n < MIN(MAX(MAX(a, b), 1), most) && n < 32; n++)
            out[n] = c0[n] + fx_mul(p, c1[n] - c0[n]);
        break;
    }
    case 3: {
        fx bound[64], enc[130];
        int nb = pd_nums(pd_get(f, "Bounds"), bound, 64), i = 0, ne = pd_nums(pd_get(f, "Encode"), enc, 130);
        while (i < nb && x[0] >= bound[i])
            i++;
        fx a = i ? bound[i - 1] : nd ? dom[0] : 0, b = i < nb ? bound[i] : nd > 1 ? dom[1] : FX1;
        if (2 * i + 1 < ne)
            x[0] = b == a ? enc[2 * i] : enc[2 * i] + fx_mul(fx_div(x[0] - a, b - a), enc[2 * i + 1] - enc[2 * i]);
        val g = pd_at(pd_get(f, "Functions"), i);
        static int deep;
        if (g.n && deep < 6) {
            deep++;
            n = fn_eval(g, x, 1, out, most);
            deep--;
        }
        break;
    }
    case 0: {
        struct slice s = pg_keep(f);
        fx size[8], enc[16], dec[64];
        int bps = pd_int(pd_get(f, "BitsPerSample"), 8), ns = pd_nums(pd_get(f, "Size"), size, 8), ne = pd_nums(pd_get(f, "Encode"), enc, 16), nn = pd_nums(pd_get(f, "Decode"), dec, 64);
        int64_t at[8], frac = 0, step = 1, base = 0, next = 0;
        if (ns < nin || nr < 2 || (bps != 1 && bps != 2 && bps != 4 && bps != 8 && bps != 16 && bps != 32))
            break;
        for (int i = 0; i < nin; i++) { /* between two samples along the first input; the nearest along others */
            int64_t top = MAX(size[i] >> 20, 1) - 1;
            fx lo = 2 * i + 1 < ne ? enc[2 * i] : 0, hi = 2 * i + 1 < ne ? enc[2 * i + 1] : FXI(top), d = 2 * i + 1 < nd ? dom[2 * i + 1] - dom[2 * i] : FX1;
            fx e = fx_lim(lo + (d ? fx_mul(fx_div(x[i] - (nd ? dom[2 * i] : 0), d), hi - lo) : 0), 0, FXI(top));
            at[i] = i ? (e + FX1 / 2) >> 20 : e >> 20;
            if (!i)
                frac = e & (FX1 - 1), next = at[0] < top ? 1 : 0;
            if (step > 1 << 26)
                return 0;
            base += at[i] * step;
            step *= top + 1;
        }
        int no = MIN(nr / 2, most);
        for (n = 0; n < no; n++) {
            fx v[2];
            for (int k = 0; k < 2; k++) {
                int64_t bit = ((base + (k ? next : 0)) * (nr / 2) + n) * bps;
                uint32_t b = (uint32_t)(bit >> 3), raw = (uint32_t)os_8(s, b);
                fx unit;
                if (bps < 8)
                    unit = fx_div(raw >> (8 - bps - (int)(bit & 7)) & ((1u << bps) - 1), (1 << bps) - 1);
                else if (bps == 8)
                    unit = fx_div(raw, 255);
                else
                    unit = fx_div(os_16(s, b), 65535);
                fx lo = 2 * n + 1 < nn ? dec[2 * n] : ran[2 * n], hi = 2 * n + 1 < nn ? dec[2 * n + 1] : ran[2 * n + 1];
                v[k] = lo + fx_mul(unit, hi - lo);
            }
            out[n] = v[0] + fx_mul(v[1] - v[0], frac);
        }
        break;
    }
    case 4: {
        struct slice s = pg_keep(f);
        fx st[64];
        int k = 0, budget = 3000;
        for (int i = 0; i < nin; i++)
            st[k++] = x[i];
        val v = pd_trim(s);
        if (!v.n || v.p[0] != '{')
            break;
        fn_post(v, st, &k, &budget, true);
        int no = MIN(MIN(nr / 2, most), k);
        for (n = 0; n < no; n++)
            out[n] = st[k - no + n];
        break;
    }
    default: break;
    }
    for (int i = 0; i < n; i++)
        if (2 * i + 1 < nr)
            out[i] = fx_lim(out[i], ran[2 * i], ran[2 * i + 1]);
    return n;
}

/* ---- colours (8.6) ---- */
enum { CS_GREY, CS_RGB, CS_CMYK, CS_LAB, CS_INDEXED, CS_TINT, CS_PATTERN };
struct pcs { uint8_t kind, n; val alt, fn; int hival; };        /* alt: an indexed one's base, a tint's stand-in */
static int fx_byte(fx v) { return (int)((fx_lim(v, 0, FX1) * 255 + FX1 / 2) >> 20); }
static uint32_t rgb_of(fx r, fx g, fx b) { return (uint32_t)(fx_byte(r) << 16 | fx_byte(g) << 8 | fx_byte(b)); }
static struct pcs cs_make(val v, val res, int deep)
{
    struct pcs c = { CS_GREY, 1, { 0 }, { 0 }, 0 };
    v = pd_go(v);
    if (!v.n || deep > 5)
        return c;
    if (v.p[0] == '/') {
        if (pd_name(v, "DeviceRGB") || pd_name(v, "RGB") || pd_name(v, "CalRGB"))
            c.kind = CS_RGB, c.n = 3;
        else if (pd_name(v, "DeviceCMYK") || pd_name(v, "CMYK"))
            c.kind = CS_CMYK, c.n = 4;
        else if (pd_name(v, "Pattern"))
            c.kind = CS_PATTERN, c.n = 0;
        else if (!pd_name(v, "DeviceGray") && !pd_name(v, "G") && !pd_name(v, "CalGray") && v.n < 200000000) {
            char key[64];
            uint32_t k = MIN(pd_word(pd_from(v, 1)), 63u);
            memcpy(key, v.p + 1, k);
            key[k] = 0;
            val w = pd_get(pd_get(res, "ColorSpace"), key);
            if (w.n)
                return cs_make(w, res, deep + 1);
        }
        return c;
    }
    val k = pd_at(v, 0);
    if (pd_name(k, "ICCBased")) {
        int n = pd_int(pd_get(pd_at(v, 1), "N"), 3);
        c.kind = n == 1 ? CS_GREY : n == 4 ? CS_CMYK : CS_RGB, c.n = (uint8_t)(n == 1 || n == 4 ? n : 3);
    } else if (pd_name(k, "CalRGB")) {
        c.kind = CS_RGB, c.n = 3;
    } else if (pd_name(k, "Lab")) {
        c.kind = CS_LAB, c.n = 3;
    } else if (pd_name(k, "Indexed") || pd_name(k, "I")) {
        c.kind = CS_INDEXED, c.alt = pd_at(v, 1), c.hival = MIN(MAX(pd_int(pd_at(v, 2), 0), 0), 255), c.fn = pd_at(v, 3);
    } else if (pd_name(k, "Separation") || pd_name(k, "DeviceN")) {
        c.kind = CS_TINT, c.alt = pd_at(v, 2), c.fn = pd_at(v, 3);
        if (pd_name(k, "DeviceN")) {
            int n = 0;
            PD_EACH(pd_at(v, 1), w)
                n++;
            c.n = (uint8_t)MIN(MAX(n, 1), 8);
        }
    } else if (pd_name(k, "Pattern")) {
        c.kind = CS_PATTERN, c.n = 0, c.alt = pd_at(v, 1);
    } else if (k.p != v.p && k.n) {
        return cs_make(k, res, deep + 1);
    }
    return c;
}
static uint32_t cs_rgb(const struct pcs *c, const fx *v, val res, int deep)
{
    if (deep > 5)
        return 0;
    switch (c->kind) {
    case CS_GREY: return rgb_of(v[0], v[0], v[0]);
    case CS_RGB: return rgb_of(v[0], v[1], v[2]);
    case CS_CMYK: {
        fx k = FX1 - fx_lim(v[3], 0, FX1);
        return rgb_of(fx_mul(FX1 - fx_lim(v[0], 0, FX1), k), fx_mul(FX1 - fx_lim(v[1], 0, FX1), k), fx_mul(FX1 - fx_lim(v[2], 0, FX1), k));
    }
    case CS_LAB: {
        fx m = (v[0] + FXI(16)) / 116, t[3] = { m + v[1] / 500, m, m - v[2] / 200 }, x[3];
        for (int i = 0; i < 3; i++)
            x[i] = t[i] > 216946 ? fx_mul(fx_mul(t[i], t[i]), t[i]) : fx_mul(t[i] - 144632, 134646);
        x[0] = fx_mul(x[0], 996670), x[2] = fx_mul(x[2], 1141749);      /* D65's white: 0.9505, 1.089 */
        fx l[3] = { fx_mul(x[0], 3397964) - fx_mul(x[1], 1611872) - fx_mul(x[2], 522766), fx_mul(x[1], 1967023) - fx_mul(x[0], 1016174) + fx_mul(x[2], 43579),
                    fx_mul(x[0], 58343) - fx_mul(x[1], 213910) + fx_mul(x[2], 1108325) };
        for (int i = 0; i < 3; i++) {
            fx q = fx_lim(l[i], 0, FX1);
            l[i] = q < 3283 ? fx_mul(q, 13547602) : fx_mul(fx_pow(q, 436907), 1106248) - 57672;
        }
        return rgb_of(l[0], l[1], l[2]);
    }
    case CS_INDEXED: {
        struct pcs base = cs_make(c->alt, res, deep + 1);
        int i = MIN(MAX((int)(v[0] >> 20), 0), c->hival), n = base.n;
        static uint8_t t[1024];
        fx w[8] = { 0 };
        struct slice s;
        if (base.kind >= CS_INDEXED && base.kind != CS_TINT)
            return 0;
        if (c->fn.n && (c->fn.p[0] == '(' || pd_isdict(c->fn) == false)) {
            s.n = (uint32_t)pd_string(c->fn, t, sizeof t);
            s.p = t;
        } else {
            s = pg_keep(c->fn);
        }
        for (int k = 0; k < n && k < 8; k++) {
            w[k] = fx_div(os_8(s, (uint32_t)(i * n + k)), 255);
            if (base.kind == CS_LAB)
                w[k] = k ? w[k] * 255 - FXI(128) : w[k] * 100;
        }
        return cs_rgb(&base, w, res, deep + 1);
    }
    case CS_TINT: {
        struct pcs alt = cs_make(c->alt, res, deep + 1);
        fx o[8] = { 0 };
        if (!fn_eval(c->fn, v, c->n, o, 8))
            return rgb_of(FX1 - v[0], FX1 - v[0], FX1 - v[0]);
        return cs_rgb(&alt, o, res, deep + 1);
    }
    default: return 0x808080;
    }
}

/* ---- fonts (9.5 to 9.10) ---- */
struct pfont {
    const uint8_t *key;
    struct ofont of;
    struct bytes file;
    bool cid, type3, standin, cidmap, symbolic, twobyte;
    int glyph[256];
    fx w[256];                          /* thousandths of the size, as 1/1000 of FX1... that is, text units */
    uint16_t uni[256];
    uint16_t *cidw, *cids, *cuni;       /* by CID or code, 65536 of each: widths in tenths of thousandths, what a code's CID is, its character */
    struct bytes gidmap;
    val dict, procs, res;
    struct mat fm;
    val proc[256];
    uint32_t used;
};
static struct pfont *pg_font[PG_FONTS];
static uint32_t pg_clock;

static void pf_free(struct pfont *f)
{
    if (!f)
        return;
    of_close(&f->of);
    og_free(f->file.p), og_free(f->cidw), og_free(f->cids), og_free(f->cuni), og_free(f->gidmap.p);
    og_free(f);
}
static void pg_forget(void)             /* everything kept for the document */
{
    for (int i = 0; i < PG_FONTS; i++)
        pf_free(pg_font[i]), pg_font[i] = NULL;
    for (int i = 0; i < 16; i++) {
        og_free(pg_kept[i].b.p);
        memset(&pg_kept[i], 0, sizeof pg_kept[i]);
    }
    pg_ntext = 0;
}
static uint32_t pf_code(val v, int *n)  /* <0041> */
{
    uint8_t t[4];
    uint32_t x = 0;
    *n = pd_string(v, t, 4);
    for (int i = 0; i < *n; i++)
        x = x << 8 | t[i];
    return x;
}
/* A CMap's codes into to[65536]: CIDs, or with `text` characters. */
static void pf_cmap(struct slice s, uint16_t *to, bool text, bool *onebyte)
{
    val v = pd_trim(s), arg[3];
    int n = 0, mode = 0;                /* 1 one code, 2 a range, 3 how long codes are */
    while (v.n) {
        val next = pd_after(v);
        if (pd_isw(v, "begincodespacerange")) mode = 3, n = 0;
        else if (pd_isw(v, "begincidrange") || pd_isw(v, "beginbfrange")) mode = 2, n = 0;
        else if (pd_isw(v, "begincidchar") || pd_isw(v, "beginbfchar")) mode = 1, n = 0;
        else if (v.n > 3 && !memcmp(v.p, "end", 3)) mode = 0;
        else if (mode) {
            arg[n++] = v;
            if (n == (mode == 2 ? 3 : 2)) {
                int k, m;
                uint32_t a = pf_code(arg[0], &k), b = mode == 1 ? a : pf_code(arg[1], &m), c;
                n = 0;
                if (mode == 3) {
                    if (k == 1 && onebyte)
                        *onebyte = true;
                } else {
                    val t = arg[mode];
                    for (uint32_t i = a, j = 0; i <= b && i < 65536; i++, j++) {
                        val e = t.n && t.p[0] == '[' ? pd_at(t, (int)MIN(j, 300u)) : t;
                        if (text) {
                            uint8_t u[4];
                            int got = pd_string(e, u, 4);
                            c = got >= 2 ? (uint32_t)(u[0] << 8 | u[1]) : got ? u[0] : 0;
                            c = c >= 0xd800 && c < 0xe000 ? '?' : c;
                        } else {
                            c = (uint32_t)MAX(pd_int(e, 0), 0);
                        }
                        to[i] = (uint16_t)(t.n && t.p[0] == '[' ? c : c + j);
                    }
                }
            }
        }
        v = pd_trim(next);
    }
}
static bool pf_holds(val name, const char *w)   /* part of a font's name, whichever case */
{
    uint32_t n = name.n ? pd_word(pd_from(name, 1)) + 1 : 0, k = (uint32_t)strlen(w);
    for (uint32_t i = 1; i + k <= n; i++) {
        uint32_t j = 0;
        while (j < k && (name.p[i + j] | 32) == w[j])
            j++;
        if (j == k)
            return true;
    }
    return false;
}
static int pf_winansi(int c)
{
    static const uint16_t w[32] = { 0x20ac, 0x2022, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x2022, 0x17d, 0x2022,
                                    0x2022, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x2022, 0x17e, 0x178 };
    return c >= 128 && c < 160 ? w[c - 128] : c < 32 ? 0 : c == 0xad ? '-' : c;
}
static int pf_macroman(int c) { return c < 32 ? 0 : c < 128 ? c : tk_roman[c - 128]; }
static int pf_symbol(int c)             /* the Symbol font's own encoding, its letters and the commonest signs */
{
    static const uint16_t up[26] = { 0x391, 0x392, 0x3a7, 0x394, 0x395, 0x3a6, 0x393, 0x397, 0x399, 0x3d1, 0x39a, 0x39b, 0x39c, 0x39d, 0x39f, 0x3a0, 0x398, 0x3a1, 0x3a3, 0x3a4, 0x3a5, 0x3c2, 0x3a9, 0x39e, 0x3a8, 0x396 };
    static const uint16_t low[26] = { 0x3b1, 0x3b2, 0x3c7, 0x3b4, 0x3b5, 0x3c6, 0x3b3, 0x3b7, 0x3b9, 0x3d5, 0x3ba, 0x3bb, 0x3bc, 0x3bd, 0x3bf, 0x3c0, 0x3b8, 0x3c1, 0x3c3, 0x3c4, 0x3c5, 0x3d6, 0x3c9, 0x3be, 0x3c8, 0x3b6 };
    static const uint16_t high[] = { 0x3d2, 0x2032, 0x2264, 0x2044, 0x221e, 0x192, 0x2663, 0x2666, 0x2665, 0x2660, 0x2194, 0x2190, 0x2191, 0x2192, 0x2193, 0xb0, 0xb1, 0x2033, 0x2265, 0xd7, 0x221d,
                                     0x2202, 0x2022, 0xf7, 0x2260, 0x2261, 0x2248, 0x2026 };
    if (c >= 'A' && c <= 'Z')
        return up[c - 'A'];
    if (c >= 'a' && c <= 'z')
        return low[c - 'a'];
    if (c >= 0xa1 && c < 0xa1 + (int)(sizeof high / sizeof *high))
        return high[c - 0xa1];
    return c == 0xe5 ? 0x2211 : c == 0xd5 ? 0x220f : c == 0xd6 ? 0x221a : c == 0xf2 ? 0x222b : c == 0xb7 ? 0x2022 : c == '-' ? 0x2212 : c >= 32 && c < 127 ? c : 0;
}
static struct pfont *pf_make(val d)
{
    struct pfont *f = og_alloc(sizeof *f);
    if (!f)
        return NULL;
    val sub = pd_get(d, "Subtype"), base = pd_get(d, "BaseFont"), enc = pd_get(d, "Encoding"), desc, inner = d;
    f->key = d.p, f->dict = d;
    f->type3 = pd_name(sub, "Type3");
    if (pd_name(sub, "Type0")) {
        f->cid = f->twobyte = true;
        inner = pd_at(pd_get(d, "DescendantFonts"), 0);
    }
    desc = pd_get(inner, "FontDescriptor");
    int flags = pd_int(pd_get(desc, "Flags"), 0);
    f->symbolic = flags & 4;
    val ff = pd_get(desc, "FontFile3");
    ff = ff.n ? ff : pd_get(desc, "FontFile2");
    ff = ff.n ? ff : pd_get(desc, "FontFile");
    if (ff.n && pd_stream(ff, &f->file) && !of_open(&f->of, f->file.p, f->file.n)) {
        og_free(f->file.p);
        memset(&f->file, 0, sizeof f->file);
    }
    if (!f->of.kind && !f->type3) {     /* not in the file: one of ours */
        bool mono = (flags & 1) || pf_holds(base, "courier") || pf_holds(base, "mono") || pf_holds(base, "consol");
        bool serif = (flags & 2) || pf_holds(base, "times") || pf_holds(base, "serif") || pf_holds(base, "roman") || pf_holds(base, "georgia") || pf_holds(base, "garamond") ||
                     pf_holds(base, "book") || pf_holds(base, "palat") || pf_holds(base, "symbol") || pf_holds(base, "minion");
        if (pf_holds(base, "sans") || pf_holds(base, "arial") || pf_holds(base, "helv"))
            serif = false;
        bool heavy = pf_holds(base, "bold") || pf_holds(base, "black") || pf_holds(base, "heavy") || (flags & 1 << 18), slant = pf_holds(base, "italic") || pf_holds(base, "oblique") || (flags & 64);
        struct slice s = pg_outline((mono ? 8 : serif ? 0 : 4) + heavy + 2 * slant);
        f->standin = of_open(&f->of, s.p, s.n);
    }
    val tu = pd_get(d, "ToUnicode");
    if (f->cid) {
        f->cidw = og_alloc(65536 * 2);
        f->cuni = og_alloc(65536 * 2);
        if (!f->cidw || !f->cuni) {
            pf_free(f);
            return NULL;
        }
        int dw = pd_int(pd_get(inner, "DW"), 1000);
        for (int i = 0; i < 65536; i++)
            f->cidw[i] = (uint16_t)MIN(MAX(dw, 0) * 10, 65535);
        int64_t from = -1, to = -1;
        PD_EACH(pd_get(inner, "W"), v) {
            val x = pd_go(v);
            if (from < 0) {
                from = pd_int(x, 0);
            } else if (x.n && x.p[0] == '[') {
                PD_EACH(x, w) {
                    if (from >= 0 && from < 65536)
                        f->cidw[from] = (uint16_t)fx_lim(pd_fx(pd_go(w)) * 10 >> 20, 0, 65535);
                    from++;
                }
                from = -1;
            } else if (to < 0) {
                to = pd_int(x, 0);
            } else {
                for (int64_t i = MAX(from, 0); i <= to && i < 65536; i++)
                    f->cidw[i] = (uint16_t)fx_lim(pd_fx(x) * 10 >> 20, 0, 65535);
                from = to = -1;
            }
        }
        if (pd_isdict(enc)) {
            struct bytes b;
            if (pd_stream(enc, &b) && (f->cids = og_alloc(65536 * 2)) != NULL) {
                bool one = false;
                pf_cmap((struct slice){ b.p, b.n }, f->cids, false, &one);
                f->twobyte = !one;
            }
            og_free(b.p);
        }
        val m = pd_get(inner, "CIDToGIDMap");
        if (pd_isdict(m))
            f->cidmap = pd_stream(m, &f->gidmap);
        if (tu.n) {
            struct bytes b;
            if (pd_stream(tu, &b))
                pf_cmap((struct slice){ b.p, b.n }, f->cuni, true, NULL);
            og_free(b.p);
        }
        return f;
    }
    /* one byte a character: what each is called, what it is, and its glyph */
    fx ws[256];
    int nw = pd_nums(pd_get(d, "Widths"), ws, 256), first = pd_int(pd_get(d, "FirstChar"), 0);
    fx miss = pd_fx(pd_get(desc, "MissingWidth"));
    f->fm = (struct mat){ FX1 / 1000, 0, 0, FX1 / 1000, 0, 0 };
    if (f->type3) {
        fx m[6];
        if (pd_nums(pd_get(d, "FontMatrix"), m, 6) == 6)
            f->fm = (struct mat){ m[0], m[1], m[2], m[3], m[4], m[5] };
        f->procs = pd_get(d, "CharProcs");
        f->res = pd_get(d, "Resources");
    }
    val dif = pd_isdict(enc) ? pd_get(enc, "Differences") : (val){ d.p, 0 }, be = pd_isdict(enc) ? pd_get(enc, "BaseEncoding") : enc;
    bool symbol = !f->file.p && pf_holds(base, "symbol"), dingbats = !f->file.p && pf_holds(base, "dingbat");
    val name[256] = { { 0 } };
    int code = 0;
    PD_EACH(dif, v) {
        val x = pd_go(v);
        if (pd_isnum(x))
            code = pd_int(x, 0);
        else if (x.n && x.p[0] == '/' && code >= 0 && code < 256)
            name[code++] = x;
    }
    bool given = pd_name(be, "WinAnsiEncoding") || pd_name(be, "MacRomanEncoding") || pd_name(be, "StandardEncoding");
    for (int c = 0; c < 256; c++) {
        int u = pd_name(be, "WinAnsiEncoding") ? pf_winansi(c) : pd_name(be, "MacRomanEncoding") ? pf_macroman(c) : symbol ? pf_symbol(c) : dingbats ? (c > 32 ? 0x25a0 : c) : of_standard(c);
        int g = -1;
        if (name[c].n) {
            val x = pd_from(name[c], 1);
            uint32_t n = pd_word(x);
            u = (int)of_unicode(x.p, n);
            if (f->of.kind && !f->standin)
                g = of_by_name(&f->of, x.p, n);
            if (f->type3 && n < 60) {
                char key[64];
                memcpy(key, x.p, n);
                key[n] = 0;
                f->proc[c] = pd_get(f->procs, key);
            }
        }
        if (g < 0 && f->of.kind == OF_TRUETYPE) {
            if (name[c].n || (given && !f->symbolic) || f->standin)
                g = u ? of_by_unicode(&f->of, (uint32_t)u) : -1;
            if (g <= 0 && !f->standin && !name[c].n) {
                g = tt_cmap(&f->of, 3, 0, (uint32_t)c);
                g = g ? g : tt_cmap(&f->of, 3, 0, 0xf000 + (uint32_t)c);
                g = g ? g : tt_cmap(&f->of, 1, 0, (uint32_t)c);
            }
            if (g <= 0 && u && !f->standin) {   /* by the Mac's letters */
                for (int m = 32; m < 256 && g <= 0; m++)
                    if (pf_macroman(m) == u)
                        g = tt_cmap(&f->of, 1, 0, (uint32_t)m);
                g = g > 0 ? g : of_by_unicode(&f->of, (uint32_t)u);
            }
            if (g <= 0 && !f->standin && !tt_has(&f->of, 3, 0) && !tt_has(&f->of, 1, 0) && !tt_has(&f->of, 3, 1))
                g = c;
        } else if (g < 0 && f->of.kind) {
            if (!name[c].n && !given)
                g = of_builtin(&f->of, c);
            if (g < 0 && u)
                g = of_by_unicode(&f->of, (uint32_t)u);
        }
        f->glyph[c] = g;
        f->uni[c] = (uint16_t)u;
        int k = c - first;
        fx w = k >= 0 && k < nw ? ws[k] : miss;
        if (nw <= 0 && f->of.kind == OF_TRUETYPE && of_advance(&f->of, MAX(g, 0)) >= 0)
            w = fx_div(FXI(of_advance(&f->of, MAX(g, 0))) * 1000 / f->of.upem, FX1);
        f->w[c] = f->type3 ? fx_mul(w, f->fm.a ? f->fm.a : FX1) : w / 1000;
    }
    if (tu.n) {
        struct bytes b;
        uint16_t *t = og_alloc(65536 * 2);
        if (t && pd_stream(tu, &b)) {
            pf_cmap((struct slice){ b.p, b.n }, t, true, NULL);
            for (int c = 0; c < 256; c++)
                if (t[c])
                    f->uni[c] = t[c];
            og_free(b.p);
        }
        og_free(t);
    }
    return f;
}
static struct pfont *pg_get_font(val d)
{
    int old = 0;
    if (!pd_isdict(d))
        return NULL;
    pg_clock++;
    for (int i = 0; i < PG_FONTS; i++) {
        if (pg_font[i] && pg_font[i]->key == d.p) {
            pg_font[i]->used = pg_clock;
            return pg_font[i];
        }
        if (!pg_font[i] || (pg_font[old] && pg_font[i]->used < pg_font[old]->used))
            old = i;
    }
    pf_free(pg_font[old]);
    pg_font[old] = pf_make(d);
    if (pg_font[old])
        pg_font[old]->used = pg_clock;
    return pg_font[old];
}

/* ---- the drawing's state ---- */
enum { BM_NORMAL, BM_MULTIPLY, BM_SCREEN, BM_DARKEN, BM_LIGHTEN, BM_DIFFERENCE, BM_OVERLAY };
struct ink { struct pcs cs; uint32_t rgb; val pat, res; int a; };
struct gs {
    struct mat m;
    struct og_clip clip;
    struct og_mask *soft;
    struct ink fill, line;
    int mul, blend;                     /* mul: how much there is of the group this is in */
    fx lw, miter, dash[8], phase;
    int cap, join, ndash;
    struct pfont *font;
    val fontd;
    fx tc, tw, th, tl, size, rise;
    int mode;
    bool fixed;                         /* colours are not to be changed */
};
struct target { uint32_t *px; int w, h; };
static struct target pg_t;
static struct mat pg_base;              /* the page's own space to pixels */
static struct gs pg_g, pg_stack[64];
static int pg_nstack, pg_floor, pg_deep;
static bool pg_quiet;                   /* only the words are wanted */
static bool pg_nowords;                 /* and here they aren't */
static int64_t pg_budget;
static fx pg_zoom;

static struct og_mask *mask_new(void)
{
    struct og_mask *m = og_alloc(sizeof *m + (size_t)pg_t.w * (size_t)pg_t.h);
    if (m)
        m->refs = 1, m->w = pg_t.w, m->h = pg_t.h;
    return m;
}
static struct og_mask *mask_use(struct og_mask *m) { if (m) m->refs++; return m; }
static void mask_drop(struct og_mask *m) { if (m && !--m->refs) og_free(m); }
static void gs_push(void)
{
    if (pg_nstack < 64) {
        pg_stack[pg_nstack++] = pg_g;
        mask_use(pg_g.clip.mask), mask_use(pg_g.soft);
    }
}
static void gs_pop(void)
{
    if (pg_nstack > pg_floor) {
        mask_drop(pg_g.clip.mask), mask_drop(pg_g.soft);
        pg_g = pg_stack[--pg_nstack];
        if (pg_g.fontd.n)
            pg_g.font = pg_get_font(pg_g.fontd);        /* it may have been let go */
    }
}

/* ---- paint ---- */
enum { PT_SOLID, PT_AXIAL, PT_RADIAL, PT_TILE, PT_IMAGE, PT_FUNCTION };
static struct paint {
    int kind, a, blend;
    uint32_t rgb;
    struct mat inv;                     /* pixels to the pattern's, or the picture's, space */
    uint32_t lut[257];
    fx x0, y0, r0, dx, dy, dr, len2, scale;
    bool ext0, ext1;
    const uint32_t *px;                 /* a picture or a tile, 0xAARRGGBB */
    int w, h;
    fx bx, by, sx, sy;                  /* a tile's corner and step */
    bool smooth;
    val fn;
    struct pcs cs;
} pg_p;

static inline uint32_t px_mix(uint32_t d, uint32_t s, int a, int blend)         /* a of 255 */
{
    uint32_t o = 0;
    if (!blend) {
        if (a >= 255)
            return s & 0xffffff;
        uint32_t t = (uint32_t)(a + (a >> 7));
        uint32_t rb = ((d & 0xff00ff) * (256 - t) + (s & 0xff00ff) * t) >> 8 & 0xff00ff, g = ((d & 0xff00) * (256 - t) + (s & 0xff00) * t) >> 8 & 0xff00;
        return rb | g;
    }
    for (int k = 0; k < 24; k += 8) {
        int b = (int)(d >> k & 255), c = (int)(s >> k & 255), r;
        switch (blend) {
        case BM_MULTIPLY: r = b * c / 255; break;
        case BM_SCREEN: r = b + c - b * c / 255; break;
        case BM_DARKEN: r = MIN(b, c); break;
        case BM_LIGHTEN: r = MAX(b, c); break;
        case BM_DIFFERENCE: r = ABS(b - c); break;
        default: r = b < 128 ? 2 * b * c / 255 : 255 - 2 * (255 - b) * (255 - c) / 255; break;
        }
        o |= (uint32_t)(b + (r - b) * a / 255) << k;
    }
    return o;
}
static uint32_t pt_sample(const struct paint *p, fx x, fx y)    /* a picture at x, y of its own pixels */
{
    if (!p->smooth) {
        int i = (int)fx_lim(x >> 20, 0, p->w - 1), j = (int)fx_lim(y >> 20, 0, p->h - 1);
        return p->px[(size_t)j * (size_t)p->w + (size_t)i];
    }
    x = fx_lim(x - FX1 / 2, 0, FXI(p->w - 1)), y = fx_lim(y - FX1 / 2, 0, FXI(p->h - 1));
    int i = (int)(x >> 20), j = (int)(y >> 20), u = (int)(x >> 12 & 255), v = (int)(y >> 12 & 255);
    const uint32_t *q = p->px + (size_t)j * (size_t)p->w + (size_t)i;
    int di = i + 1 < p->w, dj = j + 1 < p->h ? p->w : 0;
    uint32_t o = 0;
    for (int k = 0; k < 32; k += 8)
        o |= (uint32_t)((((int)(q[0] >> k & 255) * (256 - u) + (int)(q[di] >> k & 255) * u) * (256 - v) + ((int)(q[dj] >> k & 255) * (256 - u) + (int)(q[dj + di] >> k & 255) * u) * v) >> 16) << k;
    return o;
}
static void pt_span(void *ctx, int y, int x0, int x1, const uint8_t *cover)
{
    const struct paint *p = ctx;
    uint32_t *d = pg_t.px + (size_t)y * (size_t)pg_t.w;
    if (p->kind == PT_SOLID) {
        for (int x = x0; x < x1; x++)
            if (cover[x])
                d[x] = px_mix(d[x], p->rgb, p->a == 255 ? cover[x] : cover[x] * p->a / 255, p->blend);
        return;
    }
    fx px, py;
    mat_at(&p->inv, FXI(x0) + FX1 / 2, FXI(y) + FX1 / 2, &px, &py);
    for (int x = x0; x < x1; x++, px += p->inv.a, py += p->inv.b) {
        uint32_t c;
        if (!cover[x])
            continue;
        if (p->kind == PT_IMAGE) {
            c = pt_sample(p, px, py);
        } else if (p->kind == PT_TILE) {
            fx u = (px - p->bx) % p->sx, v = (py - p->by) % p->sy;
            u = u < 0 ? u + p->sx : u, v = v < 0 ? v + p->sy : v;
int j = (int)(fx_div(v, p->sy) * p->h >> 20), i = (int)(fx_div(u, p->sx) * p->w >> 20);
            c = p->px[(size_t)MIN(j, p->h - 1) * (size_t)p->w + (size_t)MIN(i, p->w - 1)];
        } else if (p->kind == PT_FUNCTION) {
            fx in[2] = { px, py }, o[8] = { 0 };
            fn_eval(p->fn, in, 2, o, 8);
            c = cs_rgb(&p->cs, o, pg_g.fill.res, 0) | 0xff000000;
        } else {
            fx t;
            if (p->kind == PT_AXIAL) {
                t = p->len2 ? fx_div(fx_mul(fx_mul(px - p->x0, p->scale), p->dx) + fx_mul(fx_mul(py - p->y0, p->scale), p->dy), p->len2) : 0;
            } else {                    /* the largest circle through here (8.7.4.5.4) */
                fx qx = fx_mul(px - p->x0, p->scale), qy = fx_mul(py - p->y0, p->scale), A = p->len2 - fx_mul(p->dr, p->dr);
                fx B = fx_mul(qx, p->dx) + fx_mul(qy, p->dy) + fx_mul(p->r0, p->dr), C = fx_mul(qx, qx) + fx_mul(qy, qy) - fx_mul(p->r0, p->r0), s[2];
                int n = 0;
                if (ABS(A) < 16) {
                    if (!B)
                        continue;
                    s[n++] = fx_div(C, 2 * B);
                } else {
                    fx D = fx_mul(B, B) - fx_mul(A, C);
                    if (D < 0)
                        continue;
                    D = fx_sqrt(D);
                    s[n++] = fx_div(B + D, A), s[n++] = fx_div(B - D, A);
                    if (s[1] > s[0])
                        t = s[0], s[0] = s[1], s[1] = t;
                }
                bool found = false;
                for (int i = 0; i < n && !found; i++)
                    if (p->r0 + fx_mul(s[i], p->dr) >= 0 && (s[i] >= 0 || p->ext0) && (s[i] <= FX1 || p->ext1))
                        t = s[i], found = true;
                if (!found)
                    continue;
            }
            if ((t < 0 && !p->ext0) || (t > FX1 && !p->ext1))
                continue;
            c = p->lut[fx_lim(t, 0, FX1) >> 12] | 0xff000000;
        }
        int a = (int)(c >> 24) * cover[x] / 255;
        if (a)
            d[x] = px_mix(d[x], c, p->a == 255 ? a : a * p->a / 255, p->blend);
    }
}
static void pg_paint_path(bool evenodd, const struct ink *ink);
static void pg_run(struct slice s, val res);
static void pg_form(val x, val res);

static bool pt_shading(val sh, struct mat m, struct paint *p, val res)
{
    fx c[6], dom[4] = { 0, FX1, 0, FX1 };
    int type = pd_int(pd_get(sh, "ShadingType"), 0);
    p->cs = cs_make(pd_raw(sh, "ColorSpace"), res, 0);
    p->fn = pd_get(sh, "Function");
    if (type == 1) {
        fx k[6];
        if (pd_nums(pd_get(sh, "Matrix"), k, 6) == 6)
            m = mat_mul((struct mat){ k[0], k[1], k[2], k[3], k[4], k[5] }, m);
        p->kind = PT_FUNCTION;
        return mat_inv(m, &p->inv);
    }
    if ((type != 2 && type != 3) || pd_nums(pd_get(sh, "Coords"), c, 6) < (type == 2 ? 4 : 6) || !mat_inv(m, &p->inv))
        return false;
    pd_nums(pd_get(sh, "Domain"), dom, 2);
    val e = pd_get(sh, "Extend");
    p->ext0 = pd_true(pd_at(e, 0)), p->ext1 = pd_true(pd_at(e, 1));
    p->kind = type == 2 ? PT_AXIAL : PT_RADIAL;
    p->x0 = c[0], p->y0 = c[1];
    fx x1 = c[type == 2 ? 2 : 3], y1 = c[type == 2 ? 3 : 4], r1 = type == 2 ? 0 : c[5];
    fx big = MAX(MAX(ABS(x1 - c[0]), ABS(y1 - c[1])), type == 2 ? 1 : MAX(ABS(c[2]), ABS(r1)));
    p->scale = fx_div(FX1, big);        /* so that squares keep their fractions */
    p->dx = fx_mul(x1 - c[0], p->scale), p->dy = fx_mul(y1 - c[1], p->scale);
    p->r0 = type == 2 ? 0 : fx_mul(c[2], p->scale), p->dr = type == 2 ? 0 : fx_mul(r1 - c[2], p->scale);
    p->len2 = fx_mul(p->dx, p->dx) + fx_mul(p->dy, p->dy);
    for (int i = 0; i <= 256; i++) {
        fx t = dom[0] + (dom[1] - dom[0]) * i / 256, o[8] = { 0 };
        fn_eval(p->fn, &t, 1, o, 8);
        p->lut[i] = cs_rgb(&p->cs, o, res, 0);
    }
    return true;
}
/* Something drawn on white and on black shows how much of it there is. */
static uint32_t *pg_draw_apart(int w, int h, struct mat base, struct slice s, val form, val res, struct ink *ink)
{
    uint32_t *a = og_alloc((size_t)w * (size_t)h * 4), *b = og_alloc((size_t)w * (size_t)h * 4);
    struct target was = pg_t;
    struct gs g = pg_g;
    struct mat pb = pg_base;
    int floor = pg_floor;
    bool nw = pg_nowords;
    if (a && b && pg_deep < 10 && pg_nstack < 60) {
        pg_nowords = true;
        for (int i = 0; i < 2; i++) {
            pg_t = (struct target){ i ? b : a, w, h };
            for (size_t k = 0; k < (size_t)w * (size_t)h; k++)
                pg_t.px[k] = i ? 0 : 0xffffff;
            memset(&pg_g, 0, sizeof pg_g);
            pg_g.m = pg_base = base;
            pg_g.clip = (struct og_clip){ 0, 0, w, h, NULL };
            pg_g.fill = pg_g.line = (struct ink){ { CS_GREY, 1, { 0 }, { 0 }, 0 }, 0, { 0 }, { 0 }, 255 };
            pg_g.mul = 255, pg_g.lw = pg_g.th = FX1, pg_g.miter = FXI(10);
            if (ink)
                pg_g.fill.rgb = pg_g.line.rgb = ink->rgb, pg_g.fixed = true;
            pg_floor = pg_nstack;
            pg_deep++;
            if (form.n)
                pg_form(form, res);
            else
                pg_run(s, res);
            pg_deep--;
            while (pg_nstack > pg_floor)
                gs_pop();
            mask_drop(pg_g.clip.mask), mask_drop(pg_g.soft);
        }
        for (size_t k = 0; k < (size_t)w * (size_t)h; k++) {
            uint32_t x = a[k], y = b[k];
            int al = 255 - ((int)(x >> 8 & 255) - (int)(y >> 8 & 255));
            al = MIN(MAX(al, 0), 255);
            uint32_t o = (uint32_t)al << 24;
            for (int j = 0; al && j < 24; j += 8)
                o |= (uint32_t)MIN((int)(y >> j & 255) * 255 / al, 255) << j;
            a[k] = o;
        }
    }
    pg_t = was, pg_g = g, pg_floor = floor, pg_base = pb, pg_nowords = nw;
    og_free(b);
    return a;
}

/* The clip with the soft mask worked in; the caller drops it */
static struct og_clip pg_clip(void)
{
    struct og_clip c = pg_g.clip;
    if (!pg_g.soft) {
        mask_use(c.mask);
        return c;
    }
    if (!c.mask) {
        c.mask = mask_use(pg_g.soft);
        return c;
    }
    struct og_mask *m = mask_new();
    if (m)
        for (size_t i = 0; i < (size_t)pg_t.w * (size_t)pg_t.h; i++)
            m->m[i] = (uint8_t)(c.mask->m[i] * pg_g.soft->m[i] / 255);
    c.mask = m ? m : mask_use(c.mask);
    return c;
}
static void pg_paint_path(bool evenodd, const struct ink *ink)  /* what is in the path, with this ink */
{
    if (pg_quiet)
        return;
    struct og_clip clip = pg_clip();
    uint32_t *tile = NULL;
    static struct paint keep[3];        /* a tile's own drawing paints too */
    static int depth;
    bool ok = true;
    if (ink->cs.kind == CS_PATTERN && ink->pat.n && depth < 3) {
        val d = ink->pat;
        fx k[6];
        struct mat m = pg_base;
        if (pd_nums(pd_get(d, "Matrix"), k, 6) == 6)
            m = mat_mul((struct mat){ k[0], k[1], k[2], k[3], k[4], k[5] }, m);
        keep[depth++] = pg_p;
        pg_p = (struct paint){ .a = ink->a * pg_g.mul / 255, .blend = pg_g.blend };
        if (pd_int(pd_get(d, "PatternType"), 0) == 2) {
            ok = pt_shading(pd_get(d, "Shading"), m, &pg_p, ink->res);
        } else {
            fx bb[4], sx = pd_fx(pd_get(d, "XStep")), sy = pd_fx(pd_get(d, "YStep"));
            struct bytes b = { 0 };
            sx = sx < 0 ? -sx : sx, sy = sy < 0 ? -sy : sy;
            ok = false;
            if (pd_nums(pd_get(d, "BBox"), bb, 4) == 4 && sx && sy && pd_stream(d, &b)) {
                int w = (int)fx_lim((fx_mul(sx, fx_sqrt(fx_mul(m.a, m.a) + fx_mul(m.b, m.b))) + FX1 / 2) >> 20, 1, 1500);
                int h = (int)fx_lim((fx_mul(sy, fx_sqrt(fx_mul(m.c, m.c) + fx_mul(m.d, m.d))) + FX1 / 2) >> 20, 1, 1500);
                struct mat base = { fx_div(FXI(w), sx), 0, 0, fx_div(FXI(h), sy), -fx_mul(bb[0], fx_div(FXI(w), sx)), -fx_mul(bb[1], fx_div(FXI(h), sy)) };
                og_shut();              /* the path waits while the tile is drawn */
                int n = og_n;
                struct og_edge *es = og_alloc((size_t)MAX(n + 1, 1) * sizeof *es);
                int8_t *ds = og_alloc((size_t)MAX(n + 1, 1));
                if (es && ds) {
                    memcpy(es, og_e, (size_t)n * sizeof *es);
                    memcpy(ds, og_dir, (size_t)n);
                    struct paint p = pg_p;
                    tile = pg_draw_apart(w, h, base, (struct slice){ b.p, b.n }, (val){ 0 }, pd_get(d, "Resources"), pd_int(pd_get(d, "PaintType"), 1) == 2 ? (struct ink *)(uintptr_t)ink : NULL);
                    pg_p = p;
                    memcpy(og_e, es, (size_t)n * sizeof *es);
                    memcpy(og_dir, ds, (size_t)n);
                    og_n = n, og_open = false;
                    pg_p.kind = PT_TILE, pg_p.px = tile, pg_p.w = w, pg_p.h = h;
                    pg_p.bx = bb[0], pg_p.by = bb[1], pg_p.sx = sx, pg_p.sy = sy;
                    ok = tile && mat_inv(m, &pg_p.inv);
                }
                og_free(es), og_free(ds);
            }
            og_free(b.p);
        }
        if (ok)
            og_fill(evenodd, &clip, pt_span, &pg_p);
        pg_p = keep[--depth];
    } else {
        struct paint p;
        p.kind = PT_SOLID, p.a = ink->a * pg_g.mul / 255, p.blend = pg_g.blend, p.rgb = ink->rgb;
        og_fill(evenodd, &clip, pt_span, &p);
    }
    og_free(tile);
    mask_drop(clip.mask);
}

/* ---- the path being made, in pixels/256 ---- */
static struct { int32_t x, y; } pp[PG_PTS];
static uint8_t pk[PG_PTS];              /* 0 move, 1 line, 2 a curve's (three of them), 3 the part is closed */
static int pn;
static fx pg_cx, pg_cy;                 /* the current point, as given */
static void pa_add(int kind, fx x, fx y)
{
    fx a, b;
    if (pn >= PG_PTS)
        return;
    mat_at(&pg_g.m, x, y, &a, &b);
    pp[pn].x = og_px(a), pp[pn].y = og_px(b);
    pk[pn++] = (uint8_t)kind;
    pg_cx = x, pg_cy = y;
}
static void pa_shut(void)
{
    if (pn && pn < PG_PTS && pk[pn - 1] != 3) {
        int i = pn - 1;
        while (i > 0 && pk[i])
            i--;
        pp[pn] = pp[i];
        pk[pn++] = 3;
    }
}
static void pa_fill(void)               /* into the shape to be painted */
{
    og_begin();
    for (int i = 0; i < pn; i++) {
        if (!pk[i])
            og_move(pp[i].x, pp[i].y);
        else if (pk[i] == 2 && i + 2 < pn)
            og_curve(pp[i].x, pp[i].y, pp[i + 1].x, pp[i + 1].y, pp[i + 2].x, pp[i + 2].y), i += 2;
        else
            og_line(pp[i].x, pp[i].y);
    }
}

/* ---- lines ---- */
static void st_poly(const int32_t (*q)[2], int n)       /* a piece, turned the same way as the others */
{
    int64_t area = 0;
    for (int i = 0; i < n; i++)
        area += (int64_t)q[i][0] * q[(i + 1) % n][1] - (int64_t)q[(i + 1) % n][0] * q[i][1];
    for (int i = 0; i < n; i++) {
        int k = area < 0 ? n - 1 - i : i;
        (i ? og_line : og_move)(q[k][0], q[k][1]);
    }
    og_shut();
}
static const int16_t st_sin[17] = { 0, 1598, 3135, 4551, 5793, 6811, 7568, 8035, 8192, 8035, 7568, 6811, 5793, 4551, 3135, 1598, 0 };
static void st_round(int32_t x, int32_t y, int32_t r)
{
    int32_t q[32][2];
    int n = r < 400 ? 8 : r < 1500 ? 16 : 32;
    for (int i = 0; i < n; i++) {
        int a = i * 32 / n, c = (a + 8) % 32;
        q[i][0] = x + (int32_t)((int64_t)r * (c < 16 ? st_sin[c] : -st_sin[c - 16]) / 8192);
        q[i][1] = y + (int32_t)((int64_t)r * (a < 16 ? st_sin[a] : -st_sin[a - 16]) / 8192);
    }
    st_poly((const int32_t (*)[2])q, n);
}
static int64_t st_len(int64_t dx, int64_t dy)
{
    uint64_t n = (uint64_t)(dx * dx + dy * dy), r = 0, bit = 1ull << 62;
    while (bit > n)
        bit >>= 2;
    for (; bit; bit >>= 2)
        if (n >= r + bit)
            n -= r + bit, r = (r >> 1) + bit;
        else
            r >>= 1;
    return (int64_t)r;
}
static int32_t st_half;
static void st_normal(const int32_t *a, const int32_t *b, int32_t *nx, int32_t *ny)
{
    int64_t dx = b[0] - a[0], dy = b[1] - a[1], l = st_len(dx, dy);
    *nx = l ? (int32_t)(-dy * st_half / l) : 0, *ny = l ? (int32_t)(dx * st_half / l) : 0;
}
static void st_run(int32_t (*p)[2], int n, bool ring)   /* a stretch of line through these points */
{
    int m = 1;
    for (int i = 1; i < n; i++)         /* no two the same in a row */
        if (p[i][0] != p[m - 1][0] || p[i][1] != p[m - 1][1])
            p[m][0] = p[i][0], p[m][1] = p[i][1], m++;
    if (ring && m > 1 && p[0][0] == p[m - 1][0] && p[0][1] == p[m - 1][1])
        m--;
    if (m < 2) {
        if (pg_g.cap == 1)
            st_round(p[0][0], p[0][1], st_half);
        else if (pg_g.cap == 2) {
            int32_t h = st_half, q[4][2] = { { p[0][0] - h, p[0][1] - h }, { p[0][0] + h, p[0][1] - h }, { p[0][0] + h, p[0][1] + h }, { p[0][0] - h, p[0][1] + h } };
            st_poly((const int32_t (*)[2])q, 4);
        }
        return;
    }
    for (int i = 0; i + (ring ? 0 : 1) < m; i++) {
        int32_t *a = p[i], *b = p[(i + 1) % m], nx, ny, ax = a[0], ay = a[1], bx = b[0], by = b[1];
        st_normal(a, b, &nx, &ny);
        if (pg_g.cap == 2 && !ring) {
            if (!i)
                ax -= ny, ay += nx;
            if (i == m - 2)
                bx += ny, by -= nx;
        }
        int32_t q[4][2] = { { ax + nx, ay + ny }, { bx + nx, by + ny }, { bx - nx, by - ny }, { ax - nx, ay - ny } };
        st_poly((const int32_t (*)[2])q, 4);
        if (pg_g.cap == 1 && !ring && !i)
            st_round(a[0], a[1], st_half);
        if (pg_g.cap == 1 && !ring && i == m - 2)
            st_round(b[0], b[1], st_half);
        if (!ring && i == m - 2)
            break;
        /* the corner at b */
        const int32_t *c = p[(i + 2) % m];
        int32_t mx, my;
        st_normal(b, c, &mx, &my);
        int64_t turn = (int64_t)nx * my - (int64_t)ny * mx, dot = (int64_t)nx * mx + (int64_t)ny * my, hh = (int64_t)st_half * st_half;
        if (st_half < 160)
            continue;                   /* too thin to show */
        if (pg_g.join == 1) {
            st_round(b[0], b[1], st_half);
            continue;
        }
        int sg = turn > 0 ? -1 : 1;
        int32_t t[4][2] = { { b[0], b[1] }, { b[0] + sg * nx, b[1] + sg * ny }, { b[0] + sg * mx, b[1] + sg * my }, { 0, 0 } };
        /* 1/sin(half the corner)^2 = 2 hh / (hh + dot), against the limit squared */
        if (!pg_g.join && hh + dot > 0 && 2 * hh < (int64_t)fx_lim(fx_mul(pg_g.miter, pg_g.miter) >> 20, 1, 10000) * (hh + dot)) {
            int32_t tip[4][2] = { { b[0], b[1] }, { t[1][0], t[1][1] }, { b[0] + (int32_t)(sg * (int64_t)(nx + mx) * hh / (hh + dot)), b[1] + (int32_t)(sg * (int64_t)(ny + my) * hh / (hh + dot)) },
                                  { t[2][0], t[2][1] } };
            st_poly((const int32_t (*)[2])tip, 4);
        } else {
            st_poly((const int32_t (*)[2])t, 3);
        }
    }
}
static int32_t st_px(fx v)              /* a length, in pixels/256 */
{
    fx det = fx_mul(pg_g.m.a, pg_g.m.d) - fx_mul(pg_g.m.b, pg_g.m.c);
    return og_px(fx_mul(v, fx_sqrt(det < 0 ? -det : det)));
}
static void pa_stroke(const struct ink *ink)
{
    static int32_t q[20000][2], dash[20000][2];
    if (pg_quiet)
        return;
    st_half = MIN(MAX(st_px(pg_g.lw) / 2, 110), 1 << 19);
    int32_t on[8], all = 0;
    for (int i = 0; i < pg_g.ndash; i++)
        all += on[i] = MAX(st_px(pg_g.dash[i]), 0);
    og_begin();
    for (int i = 0; i < pn;) {
        int n = 0;
        bool ring = false;
        q[n][0] = pp[i].x, q[n++][1] = pp[i].y;
        for (i++; i < pn && pk[i]; i++) {
            if (n >= 19970)
                break;
            if (pk[i] == 2 && i + 2 < pn) {
                int64_t x0 = q[n - 1][0], y0 = q[n - 1][1], x1 = pp[i].x, y1 = pp[i].y, x2 = pp[i + 1].x, y2 = pp[i + 1].y, x3 = pp[i + 2].x, y3 = pp[i + 2].y;
                int k = og_steps((int32_t)MAX(MAX(ABS(x1 - x0), ABS(y1 - y0)), MAX(MAX(ABS(x2 - x1), ABS(y2 - y1)), MAX(ABS(x3 - x2), ABS(y3 - y2)))));
                for (int t = 1; t <= k; t++) {
                    int64_t u = k - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = (int64_t)t * t * t, e = (int64_t)k * k * k;
                    q[n][0] = (int32_t)((x0 * a + x1 * b + x2 * c + x3 * d) / e), q[n++][1] = (int32_t)((y0 * a + y1 * b + y2 * c + y3 * d) / e);
                }
                i += 2;
            } else {
                q[n][0] = pp[i].x, q[n++][1] = pp[i].y;
                if (pk[i] == 3) {
                    ring = true;
                    i++;
                    break;
                }
            }
        }
        while (i < pn && pk[i] == 1 && ring)    /* on from a closed part without a move */
            break;
        if (all < 128) {
            st_run(q, n, ring);
        } else {                        /* dashes */
            int k = 0, m = 1;
            int64_t left = st_px(pg_g.phase) % (all * (pg_g.ndash & 1 ? 2 : 1));
            bool draw = true;
            while (left >= on[k])
                left -= on[k], k = (k + 1) % pg_g.ndash, draw = !draw;
            left = on[k] - left;
            dash[0][0] = q[0][0], dash[0][1] = q[0][1];
            for (int j = 1; j < n; j++) {
                int64_t dx = q[j][0] - q[j - 1][0], dy = q[j][1] - q[j - 1][1], l = st_len(dx, dy), at = 0;
                while (l - at > left && og_n < OG_EDGES - 600) {
                    at += left;
                    int32_t x = q[j - 1][0] + (int32_t)(dx * at / l), y = q[j - 1][1] + (int32_t)(dy * at / l);
                    if (draw && m < 19999)
                        dash[m][0] = x, dash[m++][1] = y, st_run(dash, m, false);
                    dash[0][0] = x, dash[0][1] = y, m = 1;
                    draw = !draw, k = (k + 1) % pg_g.ndash, left = MAX(on[k], 1);
                }
                left -= l - at;
                if (m < 19999)
                    dash[m][0] = q[j][0], dash[m++][1] = q[j][1];
            }
            if (draw)
                st_run(dash, m, false);
        }
        if (og_n > OG_EDGES / 2)
            pg_paint_path(false, ink), og_begin();
    }
    pg_paint_path(false, ink);
}

/* ---- clipping ---- */
static void clip_span(void *ctx, int y, int x0, int x1, const uint8_t *cover)
{
    struct og_mask *m = ctx;
    uint8_t *d = m->m + (size_t)y * (size_t)m->w;
    for (int x = x0; x < x1; x++)
        d[x] = MAX(d[x], cover[x]);
}
static int px_round(int32_t v) { return (v + 128) >> 8; }
static void pg_clip_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    int32_t t;
    if (x1 < x0)
        t = x0, x0 = x1, x1 = t;
    if (y1 < y0)
        t = y0, y0 = y1, y1 = t;
    int a = px_round(x0), b = px_round(y0), c = MAX(px_round(x1), a + (x1 > x0)), d = MAX(px_round(y1), b + (y1 > y0));
    struct og_clip *k = &pg_g.clip;
    k->x0 = MAX(k->x0, a), k->y0 = MAX(k->y0, b), k->x1 = MIN(k->x1, c), k->y1 = MIN(k->y1, d);
}
static void pa_clip(bool evenodd)
{
    if (pg_quiet)
        return;
    if ((pn == 4 || pn == 5) && pk[1] == 1 && pk[2] == 1 && pk[3] == 1 && (pn == 4 || (pk[4] && pk[4] != 2 && pp[4].x == pp[0].x && pp[4].y == pp[0].y)) &&
        ((pp[0].x == pp[1].x && pp[1].y == pp[2].y && pp[2].x == pp[3].x && pp[3].y == pp[0].y) || (pp[0].y == pp[1].y && pp[1].x == pp[2].x && pp[2].y == pp[3].y && pp[3].x == pp[0].x))) {
        pg_clip_box(pp[0].x, pp[0].y, pp[2].x, pp[2].y);
        return;
    }
    if (!pn) {
        pg_g.clip.x1 = pg_g.clip.x0;
        return;
    }
    struct og_mask *m = mask_new();
    if (!m)
        return;
    pa_fill();
    og_fill(evenodd, &pg_g.clip, clip_span, m);
    mask_drop(pg_g.clip.mask);
    pg_g.clip.mask = m;
}

/* ---- pictures (8.9) ---- */
static uint32_t *im_shrink(uint32_t *s, int w, int h, int *dw, int *dh)         /* to about dw by dh, by averages; s is taken */
{
    int W = MAX(MIN(*dw, w), 1), H = MAX(MIN(*dh, h), 1);
    if (W * 3 > w * 2 && H * 3 > h * 2) {
        *dw = w, *dh = h;
        return s;
    }
    uint32_t *o = og_alloc((size_t)W * (size_t)H * 4);
    if (!o) {
        *dw = w, *dh = h;
        return s;
    }
    for (int y = 0; y < H; y++) {
        int y0 = (int)((int64_t)y * h / H), y1 = MAX((int)((int64_t)(y + 1) * h / H), y0 + 1);
        for (int x = 0; x < W; x++) {
            int x0 = (int)((int64_t)x * w / W), x1 = MAX((int)((int64_t)(x + 1) * w / W), x0 + 1);
            uint64_t a = 0, r = 0, g = 0, b = 0, n = (uint64_t)(x1 - x0) * (uint64_t)(y1 - y0);
            for (int j = y0; j < y1; j++)
                for (int i = x0; i < x1; i++) {
                    uint32_t c = s[(size_t)j * (size_t)w + (size_t)i], k = c >> 24;
                    a += k, r += (c >> 16 & 255) * k, g += (c >> 8 & 255) * k, b += (c & 255) * k;
                }
            o[(size_t)y * (size_t)W + (size_t)x] = a ? (uint32_t)((a + n / 2) / n) << 24 | (uint32_t)(r / a) << 16 | (uint32_t)(g / a) << 8 | (uint32_t)(b / a) : 0;
        }
    }
    og_free(s);
    *dw = W, *dh = H;
    return o;
}
/* A picture's pixels, 0xAARRGGBB */
static uint32_t *im_read(val d, val raw, val res, int *pw, int *ph, int wantw, int wanth)
{
    int w = pd_int(pd_get2(d, "Width", "W"), 0), h = pd_int(pd_get2(d, "Height", "H"), 0), bpc = pd_int(pd_get2(d, "BitsPerComponent", "BPC"), 8);
    bool stencil = pd_true(pd_get2(d, "ImageMask", "IM"));
    struct bytes b;
    val left, parms;
    fx dec[16];
    int nd = pd_nums(pd_get2(d, "Decode", "D"), dec, 16);
    if (w < 1 || h < 1 || w > 30000 || h > 30000 || (int64_t)w * h > 100000000 || !pd_unpack(d, raw, &b, &left, &parms))
        return NULL;
    uint32_t *o = NULL;
    if (left.n) {
        if (pd_name(left, "DCTDecode") || pd_name(left, "DCT")) {
            /* Adobe's four-ink files are upside down and Decode says so, which the
             * decoder has seen to; without a Decode they are the right way up */
            int inks = 0;
            uint32_t mark = 0;
            for (uint32_t i = 2; i + 20 < b.n && b.p[i] == 0xff && b.p[i + 1] != 0xda; i += 2 + (uint32_t)(b.p[i + 2] << 8 | b.p[i + 3])) {
                if (b.p[i + 1] == 0xee && !memcmp(b.p + i + 4, "Adobe", 5))
                    mark = i + 4;
                if (b.p[i + 1] >= 0xc0 && b.p[i + 1] <= 0xc2)
                    inks = b.p[i + 9];
            }
            if (inks == 4 && mark && !(nd && dec[0] > dec[1]) && !b.p[mark + 11])
                b.p[mark] = 'a';
            nd = inks == 4 ? 0 : nd;
            o = pg_jpeg(b.p, b.n, pw, ph, wantw, wanth);
            for (size_t i = 0; o && i < (size_t)*pw * (size_t)*ph; i++)
                o[i] = nd && dec[0] > dec[1] ? ~o[i] | 0xff000000 : o[i] | 0xff000000;
        }
        og_free(b.p);
        return o;
    }
    /* a big one is thinned as it is read: every k'th pixel of every k'th row */
    int k = 1;
    while (w / (k + 1) >= wantw * 2 && h / (k + 1) >= wanth * 2)
        k++;
    int W = (w + k - 1) / k, H = (h + k - 1) / k;
    struct pcs cs = stencil ? (struct pcs){ CS_GREY, 1, { 0 }, { 0 }, 0 } : cs_make(pd_get2(d, "ColorSpace", "CS").n ? pd_get2(d, "ColorSpace", "CS") : (val){ (const uint8_t *)"/G", 2 }, res, 0);
    if (stencil)
        bpc = 1;
    int n = cs.kind == CS_PATTERN ? 1 : cs.n;
    int64_t row = ((int64_t)w * n * bpc + 7) / 8;
    if ((bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16) || !(o = og_alloc((size_t)W * (size_t)H * 4))) {
        og_free(b.p);
        return NULL;
    }
    struct slice s = { b.p, b.n };
    int top = (1 << MIN(bpc, 8)) - 1;
    static uint32_t lut[256];
    static fx scale[8][256];
    for (int c = 0; c < n && c < 8; c++)
        for (int i = 0; i <= top; i++) {
            fx lo = 0, hi = cs.kind == CS_INDEXED ? FXI((1 << bpc) - 1) : FX1;
            if (cs.kind == CS_LAB)
                lo = c ? -FXI(100) : 0, hi = FXI(100);
            if (2 * c + 1 < nd)
                lo = dec[2 * c], hi = dec[2 * c + 1];
            scale[c][i] = lo + (hi - lo) * i / top;
        }
    if (n == 1)
        for (int i = 0; i <= top; i++)
            lut[i] = stencil ? (scale[0][i] ? 0 : 0xff000000) : cs_rgb(&cs, (fx[8]){ scale[0][i] }, res, 0) | 0xff000000;
    fx key[16];
    int nk = pd_nums(pd_get(d, "Mask"), key, 16);
    bool plain = cs.kind == CS_RGB && bpc == 8 && !nd;
    uint32_t last = 0, lastkey = 1;
    for (int y = 0; y < H; y++) {
        int64_t at = row * y * k;
        uint32_t *q = o + (size_t)y * (size_t)W;
        if (at >= s.n)
            break;
        for (int x = 0; x < W; x++) {
            int64_t i = (int64_t)x * k * n;
            uint32_t v[8] = { 0 };
            if (plain) {
                uint32_t e = (uint32_t)(at + i);
                v[0] = (uint32_t)os_8(s, e), v[1] = (uint32_t)os_8(s, e + 1), v[2] = (uint32_t)os_8(s, e + 2);
                q[x] = 0xff000000 | v[0] << 16 | v[1] << 8 | v[2];
            } else {
                for (int c = 0; c < n && c < 8; c++) {
                    int64_t bit = (i + c) * bpc;
                    uint32_t raw8 = (uint32_t)os_8(s, (uint32_t)(at + (bit >> 3)));
                    v[c] = bpc >= 8 ? raw8 : raw8 >> (8 - bpc - (int)(bit & 7)) & (uint32_t)top;
                }
                if (n == 1) {
                    q[x] = lut[v[0]];
                } else {
                    uint32_t kk = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
                    if (kk != lastkey || n > 4 || (!x && !y)) {
                        fx f[8];
                        for (int c = 0; c < n && c < 8; c++)
                            f[c] = scale[c][v[c]];
                        last = cs_rgb(&cs, f, res, 0) | 0xff000000, lastkey = kk;
                    }
                    q[x] = last;
                }
            }
            if (nk >= 2 * n) {
                bool out = true;
                for (int c = 0; c < n && c < 8; c++)
                    out &= (fx)v[c] >= key[2 * c] >> 20 && (fx)v[c] <= key[2 * c + 1] >> 20;
                if (out)
                    q[x] = 0;
            }
        }
    }
    og_free(b.p);
    *pw = W, *ph = H;
    return o;
}
static void pg_image(val d, val raw, val res)
{
    if (pg_quiet || pg_g.clip.x1 <= pg_g.clip.x0 || pg_g.clip.y1 <= pg_g.clip.y0)
        return;
    struct mat m = pg_g.m;
    int dw = (int)fx_lim((fx_sqrt(fx_mul(m.a, m.a) + fx_mul(m.b, m.b)) + FX1 - 1) >> 20, 1, 8000), dh = (int)fx_lim((fx_sqrt(fx_mul(m.c, m.c) + fx_mul(m.d, m.d)) + FX1 - 1) >> 20, 1, 8000), w, h;
    bool stencil = pd_true(pd_get2(d, "ImageMask", "IM"));
    uint32_t *p = im_read(d, raw, res, &w, &h, dw, dh);
    val sm = pd_get(d, "SMask"), rm;
    bool hard = false;
    if (!pd_isdict(sm))
        sm = pd_get(d, "Mask"), hard = true;
    if (p && !stencil && pd_isdict(sm) && pd_raw_stream(sm, &rm)) {
        int mw, mh;
        uint32_t *q = im_read(sm, rm, res, &mw, &mh, dw, dh);
        if (q) {
            if ((int64_t)mw * mh > (int64_t)w * h) {    /* the mask is the finer */
                uint32_t *o = og_alloc((size_t)mw * (size_t)mh * 4);
                if (o) {
                    for (int y = 0; y < mh; y++)
                        for (int x = 0; x < mw; x++)
                            o[(size_t)y * (size_t)mw + (size_t)x] = p[(size_t)((int64_t)y * h / mh) * (size_t)w + (size_t)((int64_t)x * w / mw)];
                    og_free(p);
                    p = o, w = mw, h = mh;
                }
            }
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    uint32_t c = q[(size_t)((int64_t)y * mh / h) * (size_t)mw + (size_t)((int64_t)x * mw / w)];
                    uint32_t *o = &p[(size_t)y * (size_t)w + (size_t)x];
                    *o = (*o & 0xffffff) | (hard ? c & 0xff000000 : (c & 255) << 24);
                }
            og_free(q);
        }
    }
    og_begin();
    int32_t c[4][2];
    for (int i = 0; i < 4; i++) {
        fx x, y;
        mat_at(&m, i == 1 || i == 2 ? FX1 : 0, i >= 2 ? FX1 : 0, &x, &y);
        c[i][0] = og_px(x), c[i][1] = og_px(y);
    }
    bool square = (c[0][0] == c[3][0] && c[0][1] == c[1][1]) || (c[0][1] == c[3][1] && c[0][0] == c[1][0]);
    if (square) {                       /* to whole pixels, so that pieces side by side meet */
        int32_t x0 = MIN(c[0][0], c[2][0]) & ~255, x1 = (MAX(c[0][0], c[2][0]) + 255) & ~255, y0 = MIN(c[0][1], c[2][1]) & ~255, y1 = (MAX(c[0][1], c[2][1]) + 255) & ~255;
        og_move(x0, y0), og_line(x1, y0), og_line(x1, y1), og_line(x0, y1);
    } else {
        og_move(c[0][0], c[0][1]);
        for (int i = 1; i < 4; i++)
            og_line(c[i][0], c[i][1]);
    }
    og_shut();
    struct og_clip clip = pg_clip();
    struct paint t = { .kind = PT_IMAGE, .a = pg_g.fill.a * pg_g.mul / 255, .blend = pg_g.blend };
    if (p) {
        int nw = dw, nh = dh;
        p = im_shrink(p, w, h, &nw, &nh);
        w = nw, h = nh;
        if (stencil)
            for (size_t i = 0; i < (size_t)w * (size_t)h; i++)
                p[i] = (p[i] & 0xff000000) | pg_g.fill.rgb;
        t.px = p, t.w = w, t.h = h;
        t.smooth = dw < w * 4;
        struct mat inv;
        if (mat_inv(m, &inv)) {
            t.inv = (struct mat){ fx_mul(inv.a, FXI(w)), -fx_mul(inv.b, FXI(h)), fx_mul(inv.c, FXI(w)), -fx_mul(inv.d, FXI(h)), fx_mul(inv.e, FXI(w)), fx_mul(FX1 - inv.f, FXI(h)) };
            og_fill(false, &clip, pt_span, &t);
        }
    } else {                            /* a kind it can't read: its place, in grey */
        t.kind = PT_SOLID, t.rgb = 0xd8d8de;
        og_fill(false, &clip, pt_span, &t);
    }
    mask_drop(clip.mask);
    og_free(p);
}

/* ---- text (9.4) ---- */
static struct mat pg_tm, pg_tlm;
static struct og_mask *pg_tclip;        /* letters to clip by, until ET */
static void tx_on(fx w)                 /* the pen goes along */
{
    pg_tm.e = fx_clamp((__int128)pg_tm.e + fx_mul(w, pg_tm.a)), pg_tm.f = fx_clamp((__int128)pg_tm.f + fx_mul(w, pg_tm.b));
}
static void tx_word(fx x0, fx y0, fx w, struct mat m, uint32_t u)
{
    fx ax, ay, bx, by;
    if (pg_ntext >= PG_TEXT || pg_nowords || !u)
        return;
    mat_at(&m, x0, y0 - FX1 / 5, &ax, &ay);
    mat_at(&m, x0 + w, y0 + FX1 * 4 / 5, &bx, &by);
    if (ax > bx)
        x0 = ax, ax = bx, bx = x0;
    if (ay > by)
        y0 = ay, ay = by, by = y0;
#define TX_U(v) ((int32_t)(fx_lim(fx_div(v, pg_zoom), -FXI(30000), FXI(30000)) >> 16))
    pg_text[pg_ntext++] = (struct pg_word){ TX_U(ax), TX_U(ay), TX_U(bx), TX_U(by), (uint16_t)u };
}
static void tx_show(val str, val res)
{
    static uint8_t buf[8][8192];
    static int level;
    struct pfont *f = pg_g.font;
    if (!f || level > 7)
        return;
    uint8_t *s = buf[level];
    int n = pd_string(str, s, 8192);
    for (int i = 0; i < n;) {
        uint32_t c = s[i++], u;
        bool space = c == 32 && (!f->cid || !f->twobyte);
        int g;
        fx w;
        if (f->cid) {
            if (f->twobyte && i < n)
                c = c << 8 | s[i++];
            uint32_t cid = f->cids ? f->cids[c] : c;
            w = FXI(f->cidw[cid & 65535]) / 10000;
            u = f->cuni[c & 65535];
            g = f->standin ? of_by_unicode(&f->of, u) : f->of.kind == OF_CFF ? cff_by_cid(&f->of, (int)cid) : f->cidmap ? (int)os_16((struct slice){ f->gidmap.p, f->gidmap.n }, cid * 2) : (int)cid;
        } else {
            g = f->glyph[c], w = f->w[c], u = f->uni[c];
        }
        struct mat t = mat_mul((struct mat){ fx_mul(pg_g.size, pg_g.th), 0, 0, pg_g.size, 0, pg_g.rise }, pg_tm), m = mat_mul(t, pg_g.m);
        tx_word(0, 0, w, m, u);
        bool shows = pg_g.mode != 3 && !pg_quiet;
        if (f->type3) {
            val d = f->proc[c & 255];
            struct bytes b;
            if (shows && pg_deep < 8 && pg_nstack < 60 && d.n && pd_stream(d, &b)) {
                struct mat tm = pg_tm, tlm = pg_tlm;
                int floor = pg_floor;
                bool nw = pg_nowords;
                gs_push();
                pg_floor = pg_nstack;
                pg_g.m = mat_mul(f->fm, m);
                pg_nowords = true;
                pg_deep++, level++;
                pg_run((struct slice){ b.p, b.n }, f->res.n ? f->res : res);
                pg_deep--, level--;
                pg_nowords = nw;
                while (pg_nstack > pg_floor)
                    gs_pop();
                pg_floor = floor;
                gs_pop();
                pg_tm = tm, pg_tlm = tlm;
                og_free(b.p);
                f = pg_g.font;
                if (!f)
                    return;
            }
        } else if (shows && f->of.kind && g >= 0) {
            struct og_place at = { m, f->of.upem };
            if (f->standin) {           /* as wide as the one it stands for */
                int adv = of_advance(&f->of, g);
                fx own = adv > 0 ? FXI(adv) / f->of.upem : 0;
                if (own && w && (w * 10 < own * 9 || w * 10 > own * 11)) {
                    fx k = fx_lim(fx_div(w, own), FX1 / 2, FX1 * 3 / 2);
                    at.m.a = fx_mul(m.a, k), at.m.b = fx_mul(m.b, k);
                }
            }
            int32_t bold = pg_g.mode == 2 || pg_g.mode == 6 ? MIN(st_px(pg_g.lw) / 2, 256 * 3) : 0;
            const struct ink *ink = pg_g.mode % 4 == 1 ? &pg_g.line : &pg_g.fill;
            for (int k = 0; k < (bold > 20 ? 5 : 1); k++) {
                struct og_place q = at;
                q.m.e += (fx)(k == 1 ? bold : k == 2 ? -bold : 0) << 12, q.m.f += (fx)(k == 3 ? bold : k == 4 ? -bold : 0) << 12;
                /* off the drawing altogether? */
                if (q.m.e < -FXI(3000) || q.m.f < -FXI(3000) || q.m.e > FXI(pg_t.w + 3000) || q.m.f > FXI(pg_t.h + 3000))
                    break;
                og_begin();
                of_glyph(&f->of, g, &q);
                if (og_n && pg_g.mode < 7)
                    pg_paint_path(false, ink);
                if (og_n && pg_g.mode >= 4) {
                    if (!pg_tclip)
                        pg_tclip = mask_new();
                    if (pg_tclip)
                        og_fill(false, &pg_g.clip, clip_span, pg_tclip);
                }
            }
        }
        fx tx = fx_mul(fx_mul(w, pg_g.size) + pg_g.tc + (space ? pg_g.tw : 0), pg_g.th);
        tx_on(tx);
    }
}

/* ---- commands ---- */
static struct mat mat_of(const fx *k) { return (struct mat){ k[0], k[1], k[2], k[3], k[4], k[5] }; }
static void pg_form(val x, val res)     /* a drawing used as a whole */
{
    struct bytes b;
    fx k[6];
    if (pg_deep > 10 || pg_nstack > 60 || !pd_stream(x, &b))
        return;
    val own = pd_get(x, "Resources");
    int floor = pg_floor;
    struct mat tm = pg_tm, tlm = pg_tlm;
    gs_push();
    pg_floor = pg_nstack;
    if (pd_nums(pd_get(x, "Matrix"), k, 6) == 6)
        pg_g.m = mat_mul(mat_of(k), pg_g.m);
    if (pd_nums(pd_get(x, "BBox"), k, 4) == 4) {
        pn = 0;
        pa_add(0, k[0], k[1]), pa_add(1, k[2], k[1]), pa_add(1, k[2], k[3]), pa_add(1, k[0], k[3]);
        pa_clip(false);
    }
    pn = 0;
    if (pd_isdict(pd_get(x, "Group"))) {
        pg_g.mul = pg_g.mul * pg_g.fill.a / 255;
        pg_g.fill.a = pg_g.line.a = 255;
    }
    pg_deep++;
    pg_run((struct slice){ b.p, b.n }, own.n ? own : res);
    pg_deep--;
    while (pg_nstack > pg_floor)
        gs_pop();
    pg_floor = floor;
    gs_pop();
    pn = 0;
    pg_tm = tm, pg_tlm = tlm;
    og_free(b.p);
}
static void pg_state(val d, val res)    /* gs */
{
    static const struct { const char *s; int b; } modes[] = { { "Normal", 0 }, { "Multiply", BM_MULTIPLY }, { "Screen", BM_SCREEN }, { "Darken", BM_DARKEN }, { "Lighten", BM_LIGHTEN },
        { "Difference", BM_DIFFERENCE }, { "Exclusion", BM_DIFFERENCE }, { "Overlay", BM_OVERLAY }, { "HardLight", BM_OVERLAY }, { "SoftLight", BM_OVERLAY }, { "ColorBurn", BM_MULTIPLY },
        { "ColorDodge", BM_SCREEN } };
    val v;
    if ((v = pd_get(d, "ca")).n)
        pg_g.fill.a = fx_byte(pd_fx(v));
    if ((v = pd_get(d, "CA")).n)
        pg_g.line.a = fx_byte(pd_fx(v));
    if ((v = pd_get(d, "LW")).n)
        pg_g.lw = pd_fx(v);
    if ((v = pd_get(d, "LC")).n)
        pg_g.cap = pd_int(v, 0);
    if ((v = pd_get(d, "LJ")).n)
        pg_g.join = pd_int(v, 0);
    if ((v = pd_get(d, "Font")).n) {
        pg_g.fontd = pd_at(v, 0), pg_g.size = pd_fx(pd_at(v, 1));
        pg_g.font = pg_get_font(pg_g.fontd);
    }
    if ((v = pd_get(d, "BM")).n) {
        v = v.p[0] == '[' ? pd_at(v, 0) : v;
        pg_g.blend = 0;
        for (unsigned i = 0; i < sizeof modes / sizeof *modes; i++)
            if (pd_name(v, modes[i].s))
                pg_g.blend = modes[i].b;
    }
    v = pd_get(d, "SMask");
    if (v.n && !pg_quiet) {
        mask_drop(pg_g.soft);
        pg_g.soft = NULL;
        val g = pd_get(v, "G");
        if (pd_isdict(v) && pd_isdict(g) && pg_deep < 8) {
            struct og_mask *m = mask_new();
            uint32_t *p = m ? pg_draw_apart(pg_t.w, pg_t.h, pg_g.m, (struct slice){ 0 }, g, res, NULL) : NULL;
            bool alpha = pd_name(pd_get(v, "S"), "Alpha");
            for (size_t i = 0; p && i < (size_t)pg_t.w * (size_t)pg_t.h; i++) {
                uint32_t c = p[i], a = c >> 24;
                m->m[i] = (uint8_t)(alpha ? a : ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) * a / 65280);
            }
            og_free(p);
            pg_g.soft = m;
        }
    }
}
static val pg_named(val res, const char *kind, val name)        /* something in the resources */
{
    char key[128];
    if (!name.n || name.p[0] != '/')
        return (val){ name.p, 0 };
    uint32_t n = MIN(pd_word(pd_from(name, 1)), 127u);
    memcpy(key, name.p + 1, n);
    key[n] = 0;
    return pd_get(pd_get(res, kind), key);
}
static void pg_colour(struct ink *k, const val *a, int n, val res)
{
    fx v[8] = { 0 };
    if (k->cs.kind == CS_PATTERN) {
        if (n && a[n - 1].p[0] == '/')
            k->pat = pg_named(res, "Pattern", a[n - 1]), k->res = res;
        if (n > 1) {
            struct pcs c = cs_make(k->cs.alt, res, 0);
            for (int i = 0; i < n - 1 && i < 8; i++)
                v[i] = pd_fx(a[i]);
            k->rgb = cs_rgb(&c, v, res, 0);
        }
        return;
    }
    for (int i = 0; i < n && i < 8; i++)
        v[i] = pd_fx(a[i]);
    k->rgb = cs_rgb(&k->cs, v, res, 0);
}
static void pg_device(struct ink *k, int kind, int comps, const val *a, int n)
{
    fx v[4] = { 0 };
    for (int i = 0; i < n && i < comps; i++)
        v[i] = pd_fx(a[i]);
    k->cs = (struct pcs){ (uint8_t)kind, (uint8_t)comps, { 0 }, { 0 }, 0 };
    k->rgb = cs_rgb(&k->cs, v, (val){ 0 }, 0);
}
#define OP1(a) (a)
#define OP2(a, b) ((a) << 8 | (b))
#define OP3(a, b, c) ((a) << 16 | (b) << 8 | (c))
static void pg_run(struct slice s, val res)
{
    val a[40], v = pd_trim(s);
    int n = 0, clip = 0;
    fx k[6];
    while (v.n && --pg_budget > 0) {
        int c = v.p[0];
        if (pd_isnum(v) || c == '/' || c == '(' || c == '[' || c == '<') {
            if (n == 40) {
                memmove(a, a + 1, sizeof *a * 39);
                n--;
            }
            a[n++] = v;
            v = pd_trim(pd_after(v));
            continue;
        }
        uint32_t w = pd_word(v);
        if (!w) {
            v = pd_trim(pd_from(v, 1));
            continue;
        }
        int op = w == 1 ? c : w == 2 ? OP2(c, v.p[1]) : w == 3 ? OP3(c, v.p[1], v.p[2]) : 0;
        v = pd_trim(pd_from(v, w));
        if (!(pg_budget & 1023) && pg_stop())
            return;
#define NUM(i) ((i) < n ? pd_fx(a[i]) : 0)
#define LAST(i) pd_fx(a[n - 1 - (i)])
        for (int i = 0; i < 6; i++)
            k[i] = NUM(i);
        bool painted = false;
        switch (op) {
        case OP1('q'): gs_push(); break;
        case OP1('Q'): gs_pop(); break;
        case OP2('c', 'm'): if (n >= 6) pg_g.m = mat_mul(mat_of(k), pg_g.m); break;
        case OP1('w'): pg_g.lw = k[0] < 0 ? -k[0] : k[0]; break;
        case OP1('J'): pg_g.cap = (int)(k[0] >> 20); break;
        case OP1('j'): pg_g.join = (int)(k[0] >> 20); break;
        case OP1('M'): pg_g.miter = k[0]; break;
        case OP1('d'):
            pg_g.ndash = n ? pd_nums(a[0], pg_g.dash, 8) : 0;
            pg_g.phase = NUM(1) > 0 ? NUM(1) : 0;
            break;
        case OP2('g', 's'): if (n) pg_state(pg_named(res, "ExtGState", a[0]), res); break;
        /* paths */
        case OP1('m'): pa_add(0, k[0], k[1]); break;
        case OP1('l'): pa_add(pn ? 1 : 0, k[0], k[1]); break;
        case OP1('c'): if (pn && pn + 3 < PG_PTS) pa_add(2, k[0], k[1]), pa_add(2, k[2], k[3]), pa_add(2, k[4], k[5]); break;
        case OP1('v'): if (pn && pn + 3 < PG_PTS) pa_add(2, pg_cx, pg_cy), pa_add(2, k[0], k[1]), pa_add(2, k[2], k[3]); break;
        case OP1('y'): if (pn && pn + 3 < PG_PTS) pa_add(2, k[0], k[1]), pa_add(2, k[2], k[3]), pa_add(2, k[2], k[3]); break;
        case OP1('h'): pa_shut(); break;
        case OP2('r', 'e'):
            pa_add(0, k[0], k[1]), pa_add(1, k[0] + k[2], k[1]), pa_add(1, k[0] + k[2], k[1] + k[3]), pa_add(1, k[0], k[1] + k[3]);
            pa_shut();
            break;
        case OP1('W'): clip = 1; break;
        case OP2('W', '*'): clip = 2; break;
        case OP1('n'): painted = true; break;
        case OP1('s'): pa_shut(); /* fall through */
        case OP1('S'): pa_stroke(&pg_g.line), painted = true; break;
        case OP1('f'): case OP1('F'): pa_fill(), pg_paint_path(false, &pg_g.fill), painted = true; break;
        case OP2('f', '*'): pa_fill(), pg_paint_path(true, &pg_g.fill), painted = true; break;
        case OP1('b'): case OP2('b', '*'): pa_shut(); /* fall through */
        case OP1('B'): case OP2('B', '*'):
            pa_fill(), pg_paint_path(op > 255, &pg_g.fill);
            pa_stroke(&pg_g.line), painted = true;
            break;
        case OP2('s', 'h'): {
            struct paint p = { .a = pg_g.fill.a * pg_g.mul / 255, .blend = pg_g.blend };
            val sh = n ? pg_named(res, "Shading", a[0]) : (val){ 0 };
            if (!pg_quiet && sh.n && pt_shading(sh, pg_g.m, &p, res)) {
                struct og_clip q = pg_clip();
                og_begin();
                og_move(q.x0 * 256, q.y0 * 256), og_line(q.x1 * 256, q.y0 * 256), og_line(q.x1 * 256, q.y1 * 256), og_line(q.x0 * 256, q.y1 * 256);
                og_fill(false, &q, pt_span, &p);
                mask_drop(q.mask);
            }
            break;
        }
        /* colours */
        case OP1('g'): if (!pg_g.fixed) pg_device(&pg_g.fill, CS_GREY, 1, a, n); break;
        case OP1('G'): if (!pg_g.fixed) pg_device(&pg_g.line, CS_GREY, 1, a, n); break;
        case OP2('r', 'g'): if (!pg_g.fixed) pg_device(&pg_g.fill, CS_RGB, 3, a, n); break;
        case OP2('R', 'G'): if (!pg_g.fixed) pg_device(&pg_g.line, CS_RGB, 3, a, n); break;
        case OP1('k'): if (!pg_g.fixed) pg_device(&pg_g.fill, CS_CMYK, 4, a, n); break;
        case OP1('K'): if (!pg_g.fixed) pg_device(&pg_g.line, CS_CMYK, 4, a, n); break;
        case OP2('c', 's'): case OP2('C', 'S'):
            if (n && !pg_g.fixed) {
                struct ink *i = op == OP2('c', 's') ? &pg_g.fill : &pg_g.line;
                i->cs = cs_make(a[0], res, 0);
                fx z[8] = { 0 };
                if (i->cs.kind == CS_CMYK)
                    z[3] = FX1;
                for (int j = 0; i->cs.kind == CS_TINT && j < 8; j++)
                    z[j] = FX1;
                i->rgb = i->cs.kind == CS_PATTERN ? 0 : cs_rgb(&i->cs, z, res, 0);
                i->pat.n = 0;
            }
            break;
        case OP2('s', 'c'): case OP3('s', 'c', 'n'): if (!pg_g.fixed) pg_colour(&pg_g.fill, a, n, res); break;
        case OP2('S', 'C'): case OP3('S', 'C', 'N'): if (!pg_g.fixed) pg_colour(&pg_g.line, a, n, res); break;
        case OP2('d', '1'): pg_g.fixed = true; break;
        /* text */
        case OP2('B', 'T'): pg_tm = pg_tlm = (struct mat){ FX1, 0, 0, FX1, 0, 0 }; break;
        case OP2('E', 'T'):
            if (pg_tclip) {
                mask_drop(pg_g.clip.mask);
                pg_g.clip.mask = pg_tclip;
                pg_tclip = NULL;
            }
            break;
        case OP2('T', 'c'): pg_g.tc = k[0]; break;
        case OP2('T', 'w'): pg_g.tw = k[0]; break;
        case OP2('T', 'z'): pg_g.th = k[0] / 100; break;
        case OP2('T', 'L'): pg_g.tl = k[0]; break;
        case OP2('T', 's'): pg_g.rise = k[0]; break;
        case OP2('T', 'r'): pg_g.mode = (int)fx_lim(k[0] >> 20, 0, 7); break;
        case OP2('T', 'f'):
            if (n >= 2) {
                pg_g.fontd = pg_named(res, "Font", a[n - 2]), pg_g.size = LAST(0);
                pg_g.font = pg_get_font(pg_g.fontd);
            }
            break;
        case OP2('T', 'D'): pg_g.tl = -k[1]; /* fall through */
        case OP2('T', 'd'): pg_tm = pg_tlm = mat_mul((struct mat){ FX1, 0, 0, FX1, k[0], k[1] }, pg_tlm); break;
        case OP2('T', 'm'): if (n >= 6) pg_tm = pg_tlm = mat_of(k); break;
        case OP2('T', '*'): pg_tm = pg_tlm = mat_mul((struct mat){ FX1, 0, 0, FX1, 0, -pg_g.tl }, pg_tlm); break;
        case OP1('"'): if (n >= 3) pg_g.tw = k[0], pg_g.tc = k[1]; /* fall through */
        case OP1('\''): pg_tm = pg_tlm = mat_mul((struct mat){ FX1, 0, 0, FX1, 0, -pg_g.tl }, pg_tlm); /* fall through */
        case OP2('T', 'j'): if (n) tx_show(a[n - 1], res); break;
        case OP2('T', 'J'):
            if (n && a[n - 1].p[0] == '[')
                PD_EACH(a[n - 1], e) {
                    if (pd_isnum(e)) {
                        fx t = fx_mul(fx_mul(-pd_fx(e) / 1000, pg_g.size), pg_g.th);
                        tx_on(t);
                    } else {
                        tx_show(e, res);
                    }
                }
            break;
        case OP2('D', 'o'): {
            val x = n ? pg_named(res, "XObject", a[0]) : (val){ 0 }, raw;
            if (pd_name(pd_get(x, "Subtype"), "Form"))
                pg_form(x, res);
            else if (pd_isdict(x) && pd_raw_stream(x, &raw))
                pg_image(x, raw, res);
            break;
        }
        case OP2('B', 'I'): {           /* a picture on the spot: pairs until ID, then its bytes until EI */
            static char head[1024];
            uint32_t h = 2;
            memcpy(head, "<<", 2);
            while (v.n && !pd_isw(v, "ID")) {
                val e = pd_after(v);
                uint32_t len = (uint32_t)(e.p - v.p);
                if (!len || h + len + 4 > sizeof head)
                    break;
                memcpy(head + h, v.p, len);
                h += len;
                head[h++] = ' ';
                v = pd_trim(e);
            }
            memcpy(head + h, ">>", 2);
            if (!pd_isw(v, "ID"))
                break;
            v = pd_from(v, 3);
            uint32_t i = 0;
            for (; i + 2 < v.n; i++)
                if (pd_ws(v.p[i]) && v.p[i + 1] == 'E' && v.p[i + 2] == 'I' && (i + 3 >= v.n || pd_ws(v.p[i + 3]))) {
                    /* bytes can look like that: what follows must be commands */
                    bool text = true;
                    for (uint32_t j = i + 3; j < i + 20 && j < v.n; j++)
                        text &= v.p[j] < 127 && (v.p[j] >= 32 || pd_ws(v.p[j]));
                    if (text)
                        break;
                }
            pg_image((val){ (const uint8_t *)head, h + 2 }, (val){ v.p, MIN(i, v.n) }, res);
            v = pd_trim(pd_from(v, i + 3));
            break;
        }
        default: break;
        }
        if (painted) {
            if (clip)
                pa_clip(clip == 2);
            clip = 0, pn = 0;
        }
        n = 0;
    }
}

/* ---- a page ---- */
struct pg_box { fx x0, y0, x1, y1; int turn; };
static struct pg_box pg_size(int page, int *w, int *h) /* in points, as it is shown */
{
    fx k[4];
    struct pg_box b = { 0, 0, FXI(612), FXI(792), 0 };
    if (pd_nums(pd_page_key(page, "CropBox"), k, 4) == 4 || pd_nums(pd_page_key(page, "MediaBox"), k, 4) == 4) {
        fx x0 = MIN(k[0], k[2]), x1 = MAX(k[0], k[2]), y0 = MIN(k[1], k[3]), y1 = MAX(k[1], k[3]);
        if (x1 - x0 >= FXI(8) && y1 - y0 >= FXI(8) && x1 - x0 < FXI(15000) && y1 - y0 < FXI(15000))
            b = (struct pg_box){ x0, y0, x1, y1, 0 };
    }
    b.turn = ((pd_int(pd_page_key(page, "Rotate"), 0) / 90) % 4 + 4) % 4;
    int a = (int)((b.x1 - b.x0 + FX1 / 2) >> 20), c = (int)((b.y1 - b.y0 + FX1 / 2) >> 20);
    *w = b.turn & 1 ? c : a, *h = b.turn & 1 ? a : c;
    return b;
}
static struct mat pg_matrix(int page, fx z)
{
    int w, h;
    struct pg_box b = pg_size(page, &w, &h);
    switch (b.turn) {
    case 1: return (struct mat){ 0, z, z, 0, -fx_mul(b.y0, z), -fx_mul(b.x0, z) };
    case 2: return (struct mat){ -z, 0, 0, z, fx_mul(b.x1, z), -fx_mul(b.y0, z) };
    case 3: return (struct mat){ 0, -z, -z, 0, fx_mul(b.y1, z), fx_mul(b.x1, z) };
    default: return (struct mat){ z, 0, 0, -z, -fx_mul(b.x0, z), fx_mul(b.y1, z) };
    }
}
/* Draws a page into px, w by h, z pixels to a point; px NULL: finds only its words. */
static struct mat pg_after = { FX1, 0, 0, FX1, 0, 0 };          /* and then this: a part of a page, or one turned (Press Room) */
static void pg_draw(int page, uint32_t *px, int w, int h, fx z)
{
    pg_t = (struct target){ px, w, h };
    pg_quiet = !px;
    pg_nowords = false;
    pg_zoom = z;
    pg_ntext = pg_nstack = pg_floor = pg_deep = pn = 0;
    pg_budget = 30000000;
    pg_tclip = NULL;
    memset(&pg_g, 0, sizeof pg_g);
    pg_g.m = pg_base = mat_mul(pg_matrix(page, z), pg_after);
    pg_g.clip = (struct og_clip){ 0, 0, w, h, NULL };
    pg_g.fill = pg_g.line = (struct ink){ { CS_GREY, 1, { 0 }, { 0 }, 0 }, 0, { 0 }, { 0 }, 255 };
    pg_g.mul = 255, pg_g.lw = pg_g.th = FX1, pg_g.miter = FXI(10);
    for (size_t i = 0; px && i < (size_t)w * (size_t)h; i++)
        px[i] = 0xffffff;
    struct gs fresh = pg_g;
    val p = pd_obj(pd_pages[page]), res = pd_page_key(page, "Resources"), c = pd_get(p, "Contents");
    struct bytes all = { 0 }, b;
    if (c.n && c.p[0] == '[') {         /* pieces that read as one */
        PD_EACH(c, e)
            if (pd_stream(pd_go(e), &b)) {
                if (by_room(&all, b.n + 1)) {
                    memcpy(all.p + all.n, b.p, b.n);
                    all.n += b.n;
                    all.p[all.n++] = '\n';
                }
                og_free(b.p);
            }
    } else {
        pd_stream(c, &all);
    }
    pg_run((struct slice){ all.p, all.n }, res);
    og_free(all.p);
    /* notes, stamps and forms, which are drawn on top */
    PD_EACH(pd_get(p, "Annots"), e) {
        while (pg_nstack)
            pg_floor = 0, gs_pop();
        mask_drop(pg_g.clip.mask), mask_drop(pg_g.soft);
        pg_g = fresh;
        val d = pd_go(e), ap = pd_get(pd_get(d, "AP"), "N");
        fx r[4], bb[4], k[6];
        if (!pd_isdict(pd_trim(ap)) || (pd_int(pd_get(d, "F"), 0) & 34) || pd_name(pd_get(d, "Subtype"), "Popup"))
            continue;
        if (!pd_get(ap, "BBox").n) {    /* one for each state it can be in */
            char key[64];
            val as = pd_get(d, "AS");
            uint32_t n = as.n ? MIN(pd_word(pd_from(as, 1)), 63u) : 0;
            memcpy(key, as.p + 1, n);
            key[n] = 0;
            ap = pd_get(ap, key);
        }
        if (pd_nums(pd_get(d, "Rect"), r, 4) != 4 || pd_nums(pd_get(ap, "BBox"), bb, 4) != 4)
            continue;
        struct mat m = { FX1, 0, 0, FX1, 0, 0 };
        if (pd_nums(pd_get(ap, "Matrix"), k, 6) == 6)
            m = mat_of(k);
        fx x0 = (fx)1 << 48, y0 = x0, x1 = -x0, y1 = -x0;
        for (int i = 0; i < 4; i++) {
            fx x, y;
            mat_at(&m, bb[i & 1 ? 2 : 0], bb[i & 2 ? 3 : 1], &x, &y);
            x0 = MIN(x0, x), x1 = MAX(x1, x), y0 = MIN(y0, y), y1 = MAX(y1, y);
        }
        if (x1 <= x0 || y1 <= y0)
            continue;
        fx sx = fx_div(ABS(r[2] - r[0]), x1 - x0), sy = fx_div(ABS(r[3] - r[1]), y1 - y0);
        pg_g.m = mat_mul((struct mat){ sx, 0, 0, sy, MIN(r[0], r[2]) - fx_mul(x0, sx), MIN(r[1], r[3]) - fx_mul(y0, sy) }, pg_g.m);
        pg_form(ap, res);
    }
    pg_floor = 0;
    while (pg_nstack)
        gs_pop();
    mask_drop(pg_g.clip.mask), mask_drop(pg_g.soft), mask_drop(pg_tclip);
    pg_g.clip.mask = pg_g.soft = pg_tclip = NULL;
}
