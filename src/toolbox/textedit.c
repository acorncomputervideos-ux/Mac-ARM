/*
 * TextEdit - original implementation (see textedit.h).
 *
 * Line i holds the characters [lineStarts[i], lineStarts[i+1]). A text
 * that ends in a Return has one more, empty, line, so the caret can be
 * shown on it. A line's Return belongs to it but is not drawn.
 */
#include "toolbox/textedit.h"
#include "toolbox/eventmgr.h"
#include "toolbox/qdint.h"
#include "toolbox/scrap.h"
#include "kprintf.h"

#include "toolbox/theme.h"
#define HILITE_BG (ui_theme.text_hilite)
#define MAXLEN    32000

/* ---- record access ---- */
static uint32_t tb(TEHandle te) { return deref(te); }
static int g16(TEHandle te, int off) { return (int16_t)rd16(tb(te) + (uint32_t)off); }
static void p16(TEHandle te, int off, int v) { wr16(tb(te) + (uint32_t)off, (uint16_t)v); }
static Handle htext(TEHandle te) { return rd32(tb(te) + teHText); }
static int tlen(TEHandle te) { return g16(te, teLength); }
static const uint8_t *txt(TEHandle te) { return G(deref(htext(te))); }   /* until memory moves */
static int nlines(TEHandle te) { return g16(te, teNLines); }
static int lstart(TEHandle te, int i) { return (int16_t)rd16(tb(te) + teLineStarts + 2u * (uint32_t)i); }
static void rect_of(TEHandle te, int off, Rect *r) { rd_rect(tb(te) + (uint32_t)off, r); }

/* The edit record's port, with its text settings; put back afterwards. */
struct tsave { GrafPtr port; int16_t font, size, mode; uint8_t face; };

/* ---- style runs (styled records only) ----
 * Read straight from the guest structures; a change reads the runs into
 * a native list, edits that, and writes it back (store_runs), which also
 * merges runs and rebuilds the style table. */
struct tstyle { int16_t font, size; uint8_t face; uint16_t r, g, b; };
struct trun { int start; struct tstyle s; int16_t height, ascent; };

static bool styled(TEHandle te) { return g16(te, teTxSize) == -1 && rd32(tb(te) + teTxFont) && deref(rd32(tb(te) + teTxFont)); }
bool TEIsStyled(TEHandle te) { return te && styled(te); }
static uint32_t srec(TEHandle te) { return deref(rd32(tb(te) + teTxFont)); }
static int nruns(TEHandle te) { int n = (int16_t)rd16(srec(te) + tsNRuns); return n < 1 ? 1 : n; }
static int run_start(TEHandle te, int k) { return k >= nruns(te) ? tlen(te) + 1 : k == 0 ? 0 : (int16_t)rd16(srec(te) + tsRuns + 4u * (uint32_t)k); }

/* the STElement of run k (0 if the table is damaged) */
static uint32_t run_elem(TEHandle te, int k)
{
    uint32_t sr = srec(te);
    int idx = (int16_t)rd16(sr + tsRuns + 4u * (uint32_t)k + 2), ns = (int16_t)rd16(sr + tsNStyles);
    Handle tab = rd32(sr + tsStyleTab);
    if (idx < 0 || idx >= ns || !tab || !deref(tab) || GetHandleSize(tab) < (idx + 1) * kSTElementSize)
        return 0;
    return deref(tab) + (uint32_t)idx * kSTElementSize;
}

static void run_style(TEHandle te, int k, struct trun *r)
{
    uint32_t e = run_elem(te, k);
    if (!e) {
        *r = (struct trun){ .s = { 0, 12, 0, 0, 0, 0 }, .height = 12, .ascent = 9 };
        return;
    }
    r->s = (struct tstyle){ (int16_t)rd16(e + stFont), (int16_t)rd16(e + stSize), rd8(e + stFace),
                            rd16(e + stColor), rd16(e + stColor + 2), rd16(e + stColor + 4) };
    r->height = (int16_t)rd16(e + stHeight);
    r->ascent = (int16_t)rd16(e + stAscent);
}

/* the run holding character off */
static int run_of(TEHandle te, int off)
{
    int n = nruns(te), k = 0;
    while (k + 1 < n && run_start(te, k + 1) <= off)
        k++;
    return k;
}

static void apply(const struct tstyle *s)
{
    TextFont(s->font);
    TextFace(s->face);
    TextSize(s->size);
}

static void apply_run(TEHandle te, int k)
{
    struct trun r;
    run_style(te, k, &r);
    apply(&r.s);
}

/* the runs as a native list (qd_free it); n gets the count */
static struct trun *load_runs(TEHandle te, int *n)
{
    int c = nruns(te);
    struct trun *r = qd_alloc(sizeof *r * (size_t)(c + 2));     /* room for two splits */
    if (!r)
        return NULL;
    for (int k = 0; k < c; k++) {
        run_style(te, k, &r[k]);
        r[k].start = run_start(te, k);
    }
    *n = c;
    return r;
}

static bool same_style(const struct tstyle *a, const struct tstyle *b)
{
    return a->font == b->font && a->size == b->size && a->face == b->face && a->r == b->r && a->g == b->g && a->b == b->b;
}

static void te_begin(TEHandle te, struct tsave *s);
static void te_end(const struct tsave *s);

/* Write runs back: in order, from 0, merged; the style table rebuilt
 * with each style's height and ascent from its font. */
static void store_runs(TEHandle te, struct trun *r, int n)
{
    int len = tlen(te), m = 0;
    for (int k = 0; k < n; k++) {
        int s = m == 0 ? 0 : r[k].start;
        if (m > 0 && s >= len)
            break;
        if (m > 0 && s <= r[m - 1].start) {
            if (s == r[m - 1].start)
                r[m - 1].s = r[k].s;
            continue;
        }
        r[m] = r[k];
        r[m++].start = s;
    }
    if (m == 0)
        return;
    int w = 1;                                  /* merge neighbours that now match */
    for (int k = 1; k < m; k++)
        if (!same_style(&r[w - 1].s, &r[k].s))
            r[w++] = r[k];
    m = w;
    struct tstyle *u = qd_alloc(sizeof *u * (size_t)m);
    int16_t *idx = qd_alloc(sizeof *idx * (size_t)m), *cnt = qd_alloc(sizeof *cnt * (size_t)m);
    if (!u || !idx || !cnt) {
        qd_free(u), qd_free(idx), qd_free(cnt);
        return;
    }
    int ns = 0;
    for (int k = 0; k < m; k++) {
        int j = 0;
        while (j < ns && !same_style(&u[j], &r[k].s))
            j++;
        if (j == ns)
            u[ns] = r[k].s, cnt[ns++] = 0;
        cnt[j]++;
        idx[k] = (int16_t)j;
    }
    Handle sh = rd32(tb(te) + teTxFont);
    SetHandleSize(sh, tsRuns + 4 * (m + 1));
    Handle tab = rd32(srec(te) + tsStyleTab);
    if (!MemError())
        SetHandleSize(tab, ns * kSTElementSize);
    if (!MemError()) {
        struct tsave sv;
        te_begin(te, &sv);
        for (int j = 0; j < ns; j++) {
            apply(&u[j]);
            FontInfo fi;
            GetFontInfo(&fi);
            uint32_t e = deref(tab) + (uint32_t)j * kSTElementSize;
            wr16(e + stCount, (uint16_t)cnt[j]);
            wr16(e + stHeight, (uint16_t)(fi.ascent + fi.descent + fi.leading));
            wr16(e + stAscent, (uint16_t)fi.ascent);
            wr16(e + stFont, (uint16_t)u[j].font);
            wr8(e + stFace, u[j].face);
            wr8(e + stFace + 1, 0);
            wr16(e + stSize, (uint16_t)u[j].size);
            wr16(e + stColor, u[j].r), wr16(e + stColor + 2, u[j].g), wr16(e + stColor + 4, u[j].b);
        }
        te_end(&sv);
        uint32_t sr = srec(te);
        wr16(sr + tsNRuns, (uint16_t)m);
        wr16(sr + tsNStyles, (uint16_t)ns);
        for (int k = 0; k < m; k++) {
            wr16(sr + tsRuns + 4u * (uint32_t)k, (uint16_t)r[k].start);
            wr16(sr + tsRuns + 4u * (uint32_t)k + 2, (uint16_t)idx[k]);
        }
        wr16(sr + tsRuns + 4u * (uint32_t)m, (uint16_t)(len + 1));     /* the end marker */
        wr16(sr + tsRuns + 4u * (uint32_t)m + 2, 0);
    }
    qd_free(u), qd_free(idx), qd_free(cnt);
}

/* the style of character off in a native list */
static const struct tstyle *style_in(const struct trun *r, int n, int off)
{
    int k = 0;
    while (k + 1 < n && r[k + 1].start <= off)
        k++;
    return &r[k].s;
}

/* The null style: the style the next typing takes after TESetStyle on an
 * empty selection (an StScrpRec in the NullSTRec's nullScrap). */
static uint32_t null_scrap(TEHandle te)
{
    Handle nh = rd32(srec(te) + tsNullStyle);
    if (!nh || !deref(nh))
        return 0;
    Handle sc = rd32(deref(nh) + 4);
    return sc && deref(sc) && GetHandleSize(sc) >= 2 + kScrpSTElementSize ? deref(sc) : 0;
}

static bool null_style(TEHandle te, struct tstyle *s)
{
    uint32_t p = null_scrap(te);
    if (!p || (int16_t)rd16(p) < 1)
        return false;
    uint32_t e = p + 2;
    *s = (struct tstyle){ (int16_t)rd16(e + scrpFont), (int16_t)rd16(e + scrpSize), rd8(e + scrpFace),
                          rd16(e + scrpColor), rd16(e + scrpColor + 2), rd16(e + scrpColor + 4) };
    return true;
}

static void set_null_style(TEHandle te, const struct tstyle *s)
{
    uint32_t p = null_scrap(te);
    if (!p)
        return;
    if (!s) {
        wr16(p, 0);
        return;
    }
    uint32_t e = p + 2;
    wr16(p, 1);
    wr32(e + scrpStartChar, 0);
    wr16(e + scrpHeight, 0), wr16(e + scrpAscent, 0);
    wr16(e + scrpFont, (uint16_t)s->font);
    wr8(e + scrpFace, s->face), wr8(e + scrpFace + 1, 0);
    wr16(e + scrpSize, (uint16_t)s->size);
    wr16(e + scrpColor, s->r), wr16(e + scrpColor + 2, s->g), wr16(e + scrpColor + 4, s->b);
}

/* An StScrpRec (guest handle) as a native list, starts as in the scrap. */
static struct trun *scrap_runs(Handle h, int *n)
{
    *n = 0;
    if (!h || !deref(h) || GetHandleSize(h) < 2)
        return NULL;
    int c = (int16_t)rd16(deref(h));
    if (c < 1 || GetHandleSize(h) < 2 + c * kScrpSTElementSize)
        return NULL;
    struct trun *r = qd_alloc(sizeof *r * (size_t)c);
    if (!r)
        return NULL;
    for (int k = 0; k < c; k++) {
        uint32_t e = deref(h) + 2 + (uint32_t)k * kScrpSTElementSize;
        int32_t s = (int32_t)rd32(e + scrpStartChar);
        r[k].start = s < 0 ? 0 : s > MAXLEN ? MAXLEN : (int)s;
        r[k].s = (struct tstyle){ (int16_t)rd16(e + scrpFont), (int16_t)rd16(e + scrpSize), rd8(e + scrpFace),
                                  rd16(e + scrpColor), rd16(e + scrpColor + 2), rd16(e + scrpColor + 4) };
        r[k].height = (int16_t)rd16(e + scrpHeight);
        r[k].ascent = (int16_t)rd16(e + scrpAscent);
    }
    *n = c;
    return r;
}

/* The runs of [a, b) as a new StScrpRec handle (starts from a). */
static Handle runs_scrap(TEHandle te, int a, int b)
{
    int n;
    struct trun *r = load_runs(te, &n);
    if (!r)
        return 0;
    int first = 0, c = 0;
    while (first + 1 < n && r[first + 1].start <= a)
        first++;
    for (int k = first; k < n && (k == first || r[k].start < b); k++)
        c++;
    Handle h = NewHandle(2 + c * kScrpSTElementSize);
    if (h) {
        wr16(deref(h), (uint16_t)c);
        for (int j = 0; j < c; j++) {
            const struct trun *x = &r[first + j];
            uint32_t e = deref(h) + 2 + (uint32_t)j * kScrpSTElementSize;
            wr32(e + scrpStartChar, (uint32_t)(j == 0 ? 0 : x->start - a));
            wr16(e + scrpHeight, (uint16_t)x->height), wr16(e + scrpAscent, (uint16_t)x->ascent);
            wr16(e + scrpFont, (uint16_t)x->s.font);
            wr8(e + scrpFace, x->s.face), wr8(e + scrpFace + 1, 0);
            wr16(e + scrpSize, (uint16_t)x->s.size);
            wr16(e + scrpColor, x->s.r), wr16(e + scrpColor + 2, x->s.g), wr16(e + scrpColor + 4, x->s.b);
        }
    }
    qd_free(r);
    return h;
}

/* For a walk through the text: the style is applied as each run starts. */
struct scur { int k, next; };

static void scur_at(TEHandle te, struct scur *c, int off)
{
    if (!styled(te)) {
        c->next = 1 << 30;
        return;
    }
    c->k = run_of(te, off);
    c->next = run_start(te, c->k + 1);
    if (c->next <= off)
        c->next = 1 << 30;
    apply_run(te, c->k);
}

static void scur_step(TEHandle te, struct scur *c, int off)
{
    if (off >= c->next)
        scur_at(te, c, off);
}


static void te_begin(TEHandle te, struct tsave *s)
{
    GetPort(&s->port);
    GrafPtr p = rd32(tb(te) + teInPort);
    SetPort(p);
    s->font = (int16_t)rd16(p + gpTxFont);
    s->size = (int16_t)rd16(p + gpTxSize);
    s->mode = (int16_t)rd16(p + gpTxMode);
    s->face = rd8(p + gpTxFace);
    if (styled(te)) {
        apply_run(te, 0);
    } else {
        TextFont((int16_t)g16(te, teTxFont));
        TextSize((int16_t)g16(te, teTxSize));
        TextFace(rd8(tb(te) + teTxFace));
    }
    TextMode(srcOr);
}

static void te_end(const struct tsave *s)
{
    TextFont(s->font);
    TextSize(s->size);
    TextMode(s->mode);
    TextFace(s->face);
    SetPort(s->port);
}

static void color(uint32_t rgb)
{
    RGBColor k = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&k);
}

/* width of text[from, to) in the current port */
static int width(TEHandle te, int from, int to)
{
    if (!styled(te))
        return to > from ? TextWidth(txt(te), (int16_t)from, (int16_t)(to - from)) : 0;
    int w = 0;
    for (int k = run_of(te, from); from < to; k++) {
        int e = run_start(te, k + 1);
        if (e > to || e <= from)
            e = to;
        apply_run(te, k);
        w += TextWidth(txt(te), (int16_t)from, (int16_t)(e - from));
        from = e;
    }
    return w;
}

/* end of line i without its Return */
static int line_end(TEHandle te, int i)
{
    int e = lstart(te, i + 1);
    if (e > lstart(te, i) && txt(te)[e - 1] == '\r')
        e--;
    return e;
}

/* ---- line layout ---- */
static void set_lines(TEHandle te, const int16_t *starts, int n)
{
    SetHandleSize(te, teLineStarts + 2 * (n + 1));
    if (MemError())
        return;
    for (int i = 0; i <= n; i++)
        wr16(tb(te) + teLineStarts + 2u * (uint32_t)i, (uint16_t)starts[i]);
    p16(te, teNLines, n);
}

/* A styled record's line-height table: each line as tall as the tallest
 * ascent plus the deepest descent of the styles on it. */
static void line_heights(TEHandle te)
{
    int n = nlines(te);
    Handle lh = rd32(srec(te) + tsLHTab);
    if (!lh)
        return;
    SetHandleSize(lh, 4 * n);
    if (MemError())
        return;
    for (int i = 0; i < n; i++) {
        int a = lstart(te, i), e = lstart(te, i + 1), asc = 0, desc = 0;
        int k = run_of(te, e > a ? a : a > 0 ? a - 1 : 0);
        do {
            struct trun r;
            run_style(te, k, &r);
            if (r.ascent > asc)
                asc = r.ascent;
            if (r.height - r.ascent > desc)
                desc = r.height - r.ascent;
            k++;
        } while (k < nruns(te) && run_start(te, k) < e);
        wr16(deref(lh) + 4u * (uint32_t)i, (uint16_t)(asc + desc));
        wr16(deref(lh) + 4u * (uint32_t)i + 2, (uint16_t)asc);
    }
}

/* Must be called inside te_begin (widths need the font). */
static void calc(TEHandle te)
{
    int len = tlen(te);
    Rect d;
    rect_of(te, teDestRect, &d);
    int maxw = d.right - d.left;
    bool wrap = g16(te, teCrOnly) >= 0;
    int cap = 64, n = 0;
    int16_t *ls = qd_alloc(sizeof *ls * (size_t)cap);
    if (!ls)
        return;
    int start = 0;
    while (start < len) {
        if (n + 2 >= cap) {
            int16_t *bigger = qd_alloc(sizeof *ls * (size_t)cap * 2);
            if (!bigger)
                break;
            memcpy(bigger, ls, sizeof *ls * (size_t)cap);
            qd_free(ls);
            ls = bigger;
            cap *= 2;
        }
        ls[n++] = (int16_t)start;
        const uint8_t *t = txt(te);
        int i = start, w = 0, brk = -1;
        struct scur sc;
        scur_at(te, &sc, start);
        while (i < len && t[i] != '\r') {
            scur_step(te, &sc, i);
            int cw = CharWidth(t[i]);
            if (wrap && w + cw > maxw && i > start) {
                if (t[i] == ' ') {          /* spaces at a break stay on the line */
                    while (i < len && t[i] == ' ')
                        i++;
                    brk = i;
                }
                break;
            }
            w += cw;
            i++;
            if (t[i - 1] == ' ')
                brk = i;
        }
        if (i < len && t[i] == '\r') {
            start = i + 1;
        } else if (i < len) {
            start = brk > start ? brk : i;
        } else {
            start = len;
        }
    }
    if (len == 0 || txt(te)[len - 1] == '\r')
        ls[n++] = (int16_t)len;              /* the empty last line */
    ls[n] = (int16_t)len;
    set_lines(te, ls, n);
    qd_free(ls);
    if (styled(te))
        line_heights(te);
}

void TECalText(TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    calc(te);
    te_end(&s);
}

static int line_of(TEHandle te, int off)
{
    int n = nlines(te);
    for (int i = 0; i < n; i++)
        if (off < lstart(te, i + 1) || i == n - 1)
            return i;
    return 0;
}

/* Line i's height and ascent: the record's, unless it is styled and its
 * lineHeight (or fontAscent) is -1, when they come from the table. */
static int line_metric(TEHandle te, int i, int field, int part)
{
    int v = g16(te, field);
    if (v >= 0 || !styled(te))
        return v;
    Handle lh = rd32(srec(te) + tsLHTab);
    if (lh && deref(lh) && i >= 0 && GetHandleSize(lh) >= 4 * (i + 1))
        return (int16_t)rd16(deref(lh) + 4u * (uint32_t)i + (uint32_t)part);
    return part ? 9 : 12;
}
static int line_h(TEHandle te, int i) { int h = line_metric(te, i, teLineHeight, 0); return h > 0 ? h : 1; }
static int line_asc(TEHandle te, int i) { return line_metric(te, i, teFontAscent, 2); }

/* the top of line i */
static int line_top(TEHandle te, int i)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    if (!styled(te) || g16(te, teLineHeight) >= 0)
        return d.top + i * line_h(te, 0);
    int y = d.top;
    for (int k = 0; k < i; k++)
        y += line_h(te, k);
    return y;
}

/* the line at vertical position v (the first above, the last below) */
static int line_at(TEHandle te, int v)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    int n = nlines(te), y = d.top;
    if (v < y)
        return 0;
    if (!styled(te) || g16(te, teLineHeight) >= 0) {
        int i = (v - y) / line_h(te, 0);
        return i < n ? i : n - 1;
    }
    for (int i = 0; i < n; i++) {
        int h = line_h(te, i);
        if (v < y + h)
            return i;
        y += h;
    }
    return n - 1;
}

/* left edge of line i (justification) */
static int line_x(TEHandle te, int i)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    int just = g16(te, teJust);
    if (just == teFlushDefault || just == teFlushLeft)
        return d.left;
    int w = width(te, lstart(te, i), line_end(te, i)), room = d.right - d.left - w;
    return d.left + (just == teCenter ? room / 2 : room);
}

static Point point_of(TEHandle te, int off)
{
    int i = line_of(te, off);
    if (off > line_end(te, i))
        off = line_end(te, i);
    return (Point){ (int16_t)line_top(te, i), (int16_t)(line_x(te, i) + width(te, lstart(te, i), off)) };
}

static int offset_of(TEHandle te, Point p)
{
    int i = line_at(te, p.v);
    if (i < 0)
        return 0;
    int x = line_x(te, i), e = line_end(te, i);
    const uint8_t *t = txt(te);
    struct scur sc;
    scur_at(te, &sc, lstart(te, i));
    for (int k = lstart(te, i); k < e; k++) {
        scur_step(te, &sc, k);
        int cw = CharWidth(t[k]);
        if (p.h < x + cw / 2)
            return k;
        x += cw;
    }
    return e;
}

/* ---- drawing ---- */
/* Draw lines [first, last] (and, if `rest`, erase the view below the
 * text). Inside te_begin. */
static void draw_lines(TEHandle te, int first, int last, bool rest)
{
    Rect d, v;
    rect_of(te, teDestRect, &d);
    rect_of(te, teViewRect, &v);
    RgnHandle saved = NewRgn(), clip = NewRgn(), vr = NewRgn();
    GetClip(saved);
    RectRgn(vr, &v);
    SectRgn(saved, vr, clip);
    SetClip(clip);
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    bool active = g16(te, teActive) != 0, sty = styled(te);
    RGBColor fg;
    GetForeColor(&fg);
    int top = line_top(te, first);
    for (int i = first; i <= last && i < nlines(te); top += line_h(te, i), i++) {
        int lh = line_h(te, i), asc = line_asc(te, i);
        if (top >= v.bottom || top + lh <= v.top)
            continue;
        Rect lr = { (int16_t)top, v.left, (int16_t)(top + lh), v.right };
        EraseRect(&lr);
        int a = lstart(te, i), e = line_end(te, i), x = line_x(te, i);
        bool last_line = i == nlines(te) - 1;
        if (active && ss != se && (ss < lstart(te, i + 1) || last_line) && se > a) {
            int h0 = ss < a ? d.left : x + width(te, a, ss);
            int h1 = se > e ? d.right : x + width(te, a, se);
            Rect hr = { (int16_t)top, (int16_t)h0, (int16_t)(top + lh), (int16_t)h1 };
            color(HILITE_BG);
            PaintRect(&hr);
        }
        RGBForeColor(&fg);
        if (e > a && !sty) {
            MoveTo((int16_t)x, (int16_t)(top + asc));
            DrawText(txt(te), (int16_t)a, (int16_t)(e - a));
        } else if (e > a) {                 /* run by run, each in its style and colour */
            MoveTo((int16_t)x, (int16_t)(top + asc));
            for (int k = run_of(te, a), from = a; from < e; k++) {
                int to = run_start(te, k + 1);
                if (to > e || to <= from)
                    to = e;
                struct trun r;
                run_style(te, k, &r);
                apply(&r.s);
                RGBColor c = { r.s.r, r.s.g, r.s.b };
                RGBForeColor(&c);
                DrawText(txt(te), (int16_t)from, (int16_t)(to - from));
                from = to;
            }
            RGBForeColor(&fg);
        }
        if (active && ss == se && g16(te, teCaretState) && line_of(te, ss) == i) {
            Point cp = point_of(te, ss);
            Rect cr = { (int16_t)top, cp.h, (int16_t)(top + lh), (int16_t)(cp.h + 1) };
            PaintRect(&cr);
        }
    }
    if (rest) {
        int bottom = line_top(te, nlines(te));
        if (bottom < v.bottom) {
            Rect br = { (int16_t)(bottom > v.top ? bottom : v.top), v.left, v.bottom, v.right };
            EraseRect(&br);
        }
    }
    SetClip(saved);
    DisposeRgn(saved);
    DisposeRgn(clip);
    DisposeRgn(vr);
}

static void redraw(TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    draw_lines(te, 0, nlines(te) - 1, true);
    te_end(&s);
}

void TEUpdate(const Rect *u, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    draw_lines(te, line_at(te, u->top), line_at(te, u->bottom), true);
    te_end(&s);
}

/* ---- creating ---- */
TEHandle TENew(const Rect *dest, const Rect *view)
{
    TEHandle te = NewHandleClear(teLineStarts + 4);
    if (!te)
        return 0;
    Handle h = NewHandle(0);
    GrafPtr port;
    GetPort(&port);
    FontInfo fi;
    GetFontInfo(&fi);
    uint32_t b = tb(te);
    wr_rect(b + teDestRect, dest);
    wr_rect(b + teViewRect, view);
    wr16(b + teLineHeight, (uint16_t)(fi.ascent + fi.descent + fi.leading));
    wr16(b + teFontAscent, (uint16_t)fi.ascent);
    wr32(b + teHText, h);
    wr16(b + teTxFont, rd16(port + gpTxFont));
    wr8(b + teTxFace, rd8(port + gpTxFace));
    wr16(b + teTxMode, rd16(port + gpTxMode));
    wr16(b + teTxSize, rd16(port + gpTxSize));
    wr32(b + teInPort, port);
    wr16(b + teCaretState, 0xff);
    TECalText(te);
    return te;
}

void TEDispose(TEHandle te)
{
    if (!te)
        return;
    if (styled(te)) {
        uint32_t sr = srec(te);
        Handle nh = rd32(sr + tsNullStyle);
        if (nh && deref(nh) && rd32(deref(nh) + 4))
            DisposeHandle(rd32(deref(nh) + 4));
        if (nh)
            DisposeHandle(nh);
        if (rd32(sr + tsStyleTab))
            DisposeHandle(rd32(sr + tsStyleTab));
        if (rd32(sr + tsLHTab))
            DisposeHandle(rd32(sr + tsLHTab));
        DisposeHandle(rd32(tb(te) + teTxFont));
    }
    DisposeHandle(htext(te));
    DisposeHandle(te);
}

Handle TEGetText(TEHandle te) { return htext(te); }

void TESetText(const void *text, int32_t length, TEHandle te)
{
    if (length > MAXLEN)
        length = MAXLEN;
    SetHandleSize(htext(te), length);
    if (MemError())
        return;
    memcpy(G(deref(htext(te))), text, (size_t)length);
    p16(te, teLength, (int)length);
    p16(te, teSelStart, (int)length);
    p16(te, teSelEnd, (int)length);
    if (styled(te)) {                       /* all of it in the first style */
        struct trun r;
        run_style(te, 0, &r);
        r.start = 0;
        store_runs(te, &r, 1);
        set_null_style(te, NULL);
    }
    TECalText(te);
}

/* ---- selection and activation ---- */
static void caret_on(TEHandle te)
{
    p16(te, teCaretState, 0xff);
    wr32(tb(te) + teCaretTime, TickCount());
}

void TESetSelect(int32_t start, int32_t end, TEHandle te)
{
    int len = tlen(te);
    start = start < 0 ? 0 : start > len ? len : start;
    end = end < 0 ? 0 : end > len ? len : end;
    if (start > end) {
        int32_t t = start;
        start = end;
        end = t;
    }
    p16(te, teSelStart, (int)start);
    p16(te, teSelEnd, (int)end);
    if (styled(te))
        set_null_style(te, NULL);           /* a new selection forgets the null style */
    caret_on(te);
    if (g16(te, teActive))
        redraw(te);
}

void TEActivate(TEHandle te)
{
    if (g16(te, teActive))
        return;
    p16(te, teActive, 1);
    caret_on(te);
    redraw(te);
}

void TEDeactivate(TEHandle te)
{
    if (!g16(te, teActive))
        return;
    p16(te, teActive, 0);
    redraw(te);
}

void TEIdle(TEHandle te)
{
    if (!g16(te, teActive) || g16(te, teSelStart) != g16(te, teSelEnd))
        return;
    uint32_t now = TickCount();
    if (now - rd32(tb(te) + teCaretTime) < GetCaretTime())
        return;
    wr32(tb(te) + teCaretTime, now);
    p16(te, teCaretState, g16(te, teCaretState) ? 0 : 0xff);
    struct tsave s;
    te_begin(te, &s);
    int i = line_of(te, g16(te, teSelStart));
    draw_lines(te, i, i, false);
    te_end(&s);
}

/* ---- editing ---- */
/* The runs after replacing [ss, se) with n characters styled by ins (or,
 * with none, in the null style or else the style of the character
 * before). NULL if the record isn't styled. */
static struct trun *spliced_runs(TEHandle te, int ss, int se, int n, const struct trun *ins, int nins, int *count)
{
    int on, len = tlen(te), nn = 0;
    struct trun *old = load_runs(te, &on);
    if (!old)
        return NULL;
    struct trun *r = qd_alloc(sizeof *r * (size_t)(on + nins + 2));
    if (!r) {
        qd_free(old);
        return NULL;
    }
    for (int k = 0; k < on && old[k].start < ss; k++)
        r[nn++] = old[k];
    if (n > 0 && nins > 0) {
        for (int j = 0; j < nins; j++)
            if (j == 0 || (ins[j].start > 0 && ins[j].start < n))
                r[nn] = ins[j], r[nn++].start = ss + (j == 0 ? 0 : ins[j].start);
    } else if (n > 0) {
        struct trun x = { .start = ss };
        if (!null_style(te, &x.s))
            x.s = *style_in(old, on, ss > 0 ? ss - 1 : 0);
        r[nn++] = x;
    }
    if (se < len) {
        r[nn] = (struct trun){ .start = ss + n, .s = *style_in(old, on, se) };
        nn++;
        for (int k = 0; k < on; k++)
            if (old[k].start > se)
                r[nn] = old[k], r[nn++].start = old[k].start + n - (se - ss);
    }
    if (nn == 0)                            /* all of it went: keep the style it had */
        r[nn++] = (struct trun){ .start = 0, .s = *style_in(old, on, ss) };
    qd_free(old);
    *count = nn;
    return r;
}

/* Replace the selection with n native bytes (styled by ins, if given);
 * the caret ends after them. */
static void replace_runs(TEHandle te, const uint8_t *src, int n, const struct trun *ins, int nins)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), len = tlen(te);
    if (len - (se - ss) + n > MAXLEN)
        n = MAXLEN - (len - (se - ss));
    if (n < 0)
        n = 0;
    int nl = len - (se - ss) + n, nr = 0;
    struct trun *runs = styled(te) ? spliced_runs(te, ss, se, n, ins, nins, &nr) : NULL;
    Handle h = htext(te);
    if (nl > len) {
        SetHandleSize(h, nl);
        if (MemError()) {
            qd_free(runs);
            return;
        }
    }
    uint8_t *t = G(deref(h));
    memmove(t + ss + n, t + se, (size_t)(len - se));
    if (n)
        memcpy(t + ss, src, (size_t)n);
    if (nl < len)
        SetHandleSize(h, nl);
    p16(te, teLength, nl);
    p16(te, teSelStart, ss + n);
    p16(te, teSelEnd, ss + n);
    if (runs) {
        store_runs(te, runs, nr);
        set_null_style(te, NULL);
    }
    qd_free(runs);
    caret_on(te);
    TECalText(te);
    redraw(te);
}

static void replace(TEHandle te, const uint8_t *src, int n) { replace_runs(te, src, n, NULL, 0); }

/* Inserts before the selection, which keeps its place after the text. */
static void insert_runs(const void *text, int32_t length, const struct trun *ins, int nins, TEHandle te)
{
    if (length < 0)
        length = 0;
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    p16(te, teSelEnd, ss);
    uint8_t *copy = qd_alloc((size_t)(length > 0 ? length : 1));
    if (!copy)
        return;
    memcpy(copy, text, (size_t)length);
    replace_runs(te, copy, (int)length, ins, nins);
    qd_free(copy);
    int n = g16(te, teSelStart) - ss;
    TESetSelect(ss + n, se + n, te);
}

void TEInsert(const void *text, int32_t length, TEHandle te)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    p16(te, teSelEnd, ss);
    uint8_t *copy = qd_alloc((size_t)(length > 0 ? length : 1));
    if (!copy)
        return;
    memcpy(copy, text, (size_t)length);
    replace(te, copy, (int)length);
    qd_free(copy);
    int n = g16(te, teSelStart) - ss;
    TESetSelect(ss + n, se + n, te);
}

void TEDelete(TEHandle te)
{
    if (g16(te, teSelStart) != g16(te, teSelEnd))
        replace(te, NULL, 0);
}

static void move_caret(TEHandle te, int off)
{
    TESetSelect(off, off, te);
}

void TEKey(uint8_t key, TEHandle te)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), len = tlen(te);
    switch (key) {
    case 0x08:                              /* backspace */
        if (ss == se && ss > 0)
            p16(te, teSelStart, ss - 1);
        TEDelete(te);
        return;
    case 0x7f:                              /* forward delete */
        if (ss == se && se < len)
            p16(te, teSelEnd, se + 1);
        TEDelete(te);
        return;
    case 0x1c:                              /* left */
        move_caret(te, ss != se ? ss : ss - 1);
        return;
    case 0x1d:                              /* right */
        move_caret(te, ss != se ? se : se + 1);
        return;
    case 0x1e:                              /* up */
    case 0x1f: {                            /* down */
        struct tsave s;
        te_begin(te, &s);
        Point p = point_of(te, key == 0x1e ? ss : se);
        int i = line_of(te, key == 0x1e ? ss : se);
        p.v = (int16_t)(key == 0x1e ? p.v - 1 : p.v + line_h(te, i));     /* into the line above or below */
        int off = key == 0x1e && i == 0 ? 0 : key == 0x1f && i == nlines(te) - 1 ? len : offset_of(te, p);
        te_end(&s);
        move_caret(te, off);
        return;
    }
    default:
        replace(te, &key, 1);
    }
}

/* ---- the TextEdit scrap and the desk scrap ----
 * TextEdit's own scrap is the handle and length in low memory
 * (TEScrpHandle, TEScrpLength), so programs that reach it there see it.
 * Copying text also puts it on the desk scrap (the Clipboard), so other
 * applications can paste it; TEFromScrap and TEToScrap move text between
 * the two, as in Inside Macintosh. */
#define LM_TEScrpLength 0xAB0u
#define LM_TEScrpHandle 0xAB4u

static Handle te_scrap(void)
{
    Handle h = rd32(LM_TEScrpHandle);
    if (!h) {
        THz z = GetZone();
        SetZone(SystemZone());
        h = NewHandle(0);
        SetZone(z);
        wr32(LM_TEScrpHandle, h);
        wr16(LM_TEScrpLength, 0);
    }
    return h;
}

void TECopy(TEHandle te)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    if (ss == se)
        return;
    Handle h = te_scrap();
    if (!h)
        return;
    SetHandleSize(h, se - ss);
    if (MemError())
        return;
    memcpy(G(deref(h)), txt(te) + ss, (size_t)(se - ss));
    wr16(LM_TEScrpLength, (uint16_t)(se - ss));
    scrap_put_text(G(deref(h)), se - ss);
    if (styled(te)) {                       /* and its styles, as 'styl' */
        Handle st = runs_scrap(te, ss, se);
        if (st) {
            HLock(st);
            PutScrap((int32_t)GetHandleSize(st), FOUR_CC('s', 't', 'y', 'l'), deref(st));
            DisposeHandle(st);
        }
    }
}

void TECut(TEHandle te)
{
    TECopy(te);
    TEDelete(te);
}

void TEPaste(TEHandle te)
{
    Handle h = rd32(LM_TEScrpHandle);
    if (!h || !deref(h))
        return;
    int n = (int16_t)rd16(LM_TEScrpLength);
    int size = (int)GetHandleSize(h);
    if (n < 0 || n > size)
        n = size;
    uint8_t *copy = qd_alloc((size_t)(n > 0 ? n : 1));
    if (!copy)
        return;
    memcpy(copy, G(deref(h)), (size_t)n);
    replace(te, copy, n);
    qd_free(copy);
}

Handle TEScrapHandle(void) { return te_scrap(); }

OSErr TEFromScrap(void)
{
    Handle h = te_scrap();
    if (!h)
        return memFullErr;
    int32_t n = GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), NULL);
    if (n < 0)
        return (OSErr)n;
    if (n > MAXLEN) {
        n = MAXLEN;
        SetHandleSize(h, n);
    }
    wr16(LM_TEScrpLength, (uint16_t)n);
    return noErr;
}

OSErr TEToScrap(void)
{
    Handle h = te_scrap();
    if (!h)
        return memFullErr;
    int32_t e = ZeroScrap();
    if (e)
        return (OSErr)e;
    int n = (int16_t)rd16(LM_TEScrpLength);
    if (n < 0 || n > GetHandleSize(h))
        n = (int)GetHandleSize(h);
    HLock(h);
    e = PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), deref(h));
    HUnlock(h);
    return (OSErr)e;
}

/* ---- the mouse ---- */
static bool word_char(uint8_t c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80 || c == '_' || c == '\''; }

static void word_at(TEHandle te, int off, int *a, int *b)
{
    const uint8_t *t = txt(te);
    int len = tlen(te);
    *a = *b = off;
    if (off < len && word_char(t[off])) {
        while (*a > 0 && word_char(t[*a - 1]))
            (*a)--;
        while (*b < len && word_char(t[*b]))
            (*b)++;
    } else if (off > 0 && word_char(t[off - 1])) {
        while (*a > 0 && word_char(t[*a - 1]))
            (*a)--;
    } else if (off < len) {
        *b = off + 1;
    }
}

void TEClick(Point pt, bool extend, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    int off = offset_of(te, pt);
    te_end(&s);
    uint32_t now = TickCount();
    bool dbl = now - rd32(tb(te) + teClickTime) <= GetDblTime() && g16(te, teClickLoc) == off;
    wr32(tb(te) + teClickTime, now);
    p16(te, teClickLoc, off);
    int anchor0, anchor1;                   /* the part that stays selected */
    if (dbl) {
        word_at(te, off, &anchor0, &anchor1);
    } else if (extend) {
        int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
        anchor0 = anchor1 = off < (ss + se) / 2 ? se : ss;
    } else {
        anchor0 = anchor1 = off;
    }
    int a = anchor0 < off ? anchor0 : off, b = anchor1 > off ? anchor1 : off;
    TESetSelect(a, b, te);
    EventRecord e;
    while (Button()) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        te_begin(te, &s);
        GlobalToLocal(&p);
        int o = offset_of(te, p);
        te_end(&s);
        int na, nb;
        if (dbl) {
            int w0, w1;
            word_at(te, o, &w0, &w1);
            na = w0 < anchor0 ? w0 : anchor0;
            nb = w1 > anchor1 ? w1 : anchor1;
        } else {
            na = o < anchor0 ? o : anchor0;
            nb = o > anchor1 ? o : anchor1;
        }
        if (na != g16(te, teSelStart) || nb != g16(te, teSelEnd))
            TESetSelect(na, nb, te);
        if (up)
            break;
    }
}

/* ---- the rest ---- */
void TEScroll(int16_t dh, int16_t dv, TEHandle te)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    OffsetRect(&d, dh, dv);
    wr_rect(tb(te) + teDestRect, &d);
    redraw(te);
}

void TESetAlignment(int16_t just, TEHandle te)
{
    p16(te, teJust, just);
}

int16_t TEGetOffset(Point pt, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    int o = offset_of(te, pt);
    te_end(&s);
    return (int16_t)o;
}

Point TEGetPoint(int16_t offset, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    Point p = point_of(te, offset);
    p.v = (int16_t)(p.v + line_asc(te, line_of(te, offset)));     /* the baseline, as on the Mac */
    te_end(&s);
    return p;
}

void TETextBox(const void *text, int32_t length, const Rect *box, int16_t just)
{
    TEHandle te = TENew(box, box);
    if (!te)
        return;
    TESetAlignment(just, te);
    TESetText(text, length, te);
    TEUpdate(box, te);
    TEDispose(te);
}

/* ---- styled TextEdit (Inside Macintosh: Text, "Styled TextEdit") ---- */
TEHandle TEStyleNew(const Rect *dest, const Rect *view)
{
    TEHandle te = TENew(dest, view);
    if (!te)
        return 0;
    GrafPtr port = rd32(tb(te) + teInPort);
    RGBColor fg;
    GetForeColor(&fg);
    struct trun r = { .start = 0,
                      .s = { (int16_t)rd16(port + gpTxFont), (int16_t)rd16(port + gpTxSize), rd8(port + gpTxFace),
                             fg.red, fg.green, fg.blue } };
    Handle sh = NewHandleClear(tsRuns + 8), tab = NewHandleClear(kSTElementSize), lh = NewHandleClear(4),
           nul = NewHandleClear(8), nsc = NewHandleClear(2 + kScrpSTElementSize);
    if (!sh || !tab || !lh || !nul || !nsc) {       /* no memory: an unstyled record */
        Handle all[] = { sh, tab, lh, nul, nsc };
        for (int i = 0; i < 5; i++)
            if (all[i])
                DisposeHandle(all[i]);
        return te;
    }
    wr32(deref(sh) + tsStyleTab, tab);
    wr32(deref(sh) + tsLHTab, lh);
    wr32(deref(sh) + tsNullStyle, nul);
    wr32(deref(nul) + 4, nsc);
    wr32(tb(te) + teTxFont, sh);                    /* txFont and txFace hold the style handle */
    p16(te, teTxSize, -1);
    p16(te, teLineHeight, -1);                      /* heights from the line-height table */
    p16(te, teFontAscent, -1);
    store_runs(te, &r, 1);
    TECalText(te);
    return te;
}

/* split the run holding off, so that a run starts there */
static void split(struct trun *r, int *n, int off)
{
    int k = 0;
    while (k + 1 < *n && r[k + 1].start <= off)
        k++;
    if (r[k].start == off)
        return;
    memmove(&r[k + 2], &r[k + 1], sizeof *r * (size_t)(*n - k - 1));
    r[k + 1] = r[k];
    r[k + 1].start = off;
    (*n)++;
}

static bool run_in(const struct trun *r, int n, int k, int a, int b)
{
    int next = k + 1 < n ? r[k + 1].start : 1 << 30;
    return r[k].start < b && next > a;
}

static void to_textstyle(const struct tstyle *s, TextStyle *ts)
{
    ts->tsFont = s->font;
    ts->tsFace = s->face;
    ts->tsSize = s->size;
    ts->tsColor = (RGBColor){ s->r, s->g, s->b };
}

/* the style typing would use: the null style, or the character before the caret */
static struct tstyle caret_style(TEHandle te, const struct trun *r, int n, int ss)
{
    struct tstyle x;
    if (!null_style(te, &x))
        x = *style_in(r, n, ss > 0 ? ss - 1 : 0);
    return x;
}

/* doFace adds the given styles (plain removes them all); with doToggle
 * they are removed instead when all the text already has them. This is
 * Ninefold's reading of TESetStyle in Inside Macintosh: Text. */
static void modify(struct tstyle *s, int mode, const TextStyle *ts, int toggle)
{
    if (mode & doFont)
        s->font = ts->tsFont;
    if (mode & doFace) {
        if (toggle == 1)
            s->face = (uint8_t)(s->face & ~ts->tsFace);
        else if (ts->tsFace == 0 && toggle < 0)
            s->face = 0;
        else
            s->face |= ts->tsFace;
    }
    if (mode & addSize) {
        int z = (s->size ? s->size : 12) + ts->tsSize;
        s->size = (int16_t)(z < 1 ? 1 : z > 127 ? 127 : z);
    } else if (mode & doSize) {
        s->size = ts->tsSize;
    }
    if (mode & doColor)
        s->r = ts->tsColor.red, s->g = ts->tsColor.green, s->b = ts->tsColor.blue;
}

static void restyled(TEHandle te, bool redraw_it)
{
    TECalText(te);
    if (redraw_it)
        redraw(te);
}

void TESetStyle(int16_t mode, const TextStyle *ts, bool redraw_it, TEHandle te)
{
    if (!styled(te) || !ts)
        return;
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), n;
    struct trun *r = load_runs(te, &n);
    if (!r)
        return;
    int toggle = -1;
    if ((mode & doToggle) && (mode & doFace)) {
        uint8_t common = 0xff;
        if (ss == se) {
            common = caret_style(te, r, n, ss).face;
        } else {
            for (int k = 0; k < n; k++)
                if (run_in(r, n, k, ss, se))
                    common &= r[k].s.face;
        }
        toggle = ts->tsFace && (common & ts->tsFace) == ts->tsFace ? 1 : 0;
    }
    if (ss == se) {                         /* the null style, for what is typed next */
        struct tstyle x = caret_style(te, r, n, ss);
        modify(&x, mode, ts, toggle);
        set_null_style(te, &x);
        qd_free(r);
        return;
    }
    split(r, &n, ss);
    split(r, &n, se);
    for (int k = 0; k < n; k++)
        if (r[k].start >= ss && r[k].start < se)
            modify(&r[k].s, mode, ts, toggle);
    store_runs(te, r, n);
    qd_free(r);
    restyled(te, redraw_it);
}

static bool style_matches(const struct tstyle *s, int mode, const TextStyle *ts)
{
    return (!(mode & doFont) || s->font == ts->tsFont) && (!(mode & doFace) || s->face == ts->tsFace) &&
           (!(mode & doSize) || s->size == ts->tsSize) &&
           (!(mode & doColor) || (s->r == ts->tsColor.red && s->g == ts->tsColor.green && s->b == ts->tsColor.blue));
}

void TEReplaceStyle(int16_t mode, const TextStyle *old, const TextStyle *new, bool redraw_it, TEHandle te)
{
    if (!styled(te) || !old || !new)
        return;
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), n;
    if (ss == se)
        return;
    struct trun *r = load_runs(te, &n);
    if (!r)
        return;
    split(r, &n, ss);
    split(r, &n, se);
    for (int k = 0; k < n; k++) {
        struct tstyle *s = &r[k].s;
        if (r[k].start < ss || r[k].start >= se || !style_matches(s, mode, old))
            continue;
        if (mode & doFont) s->font = new->tsFont;
        if (mode & doFace) s->face = new->tsFace;
        if (mode & doSize) s->size = new->tsSize;
        if (mode & doColor) s->r = new->tsColor.red, s->g = new->tsColor.green, s->b = new->tsColor.blue;
    }
    store_runs(te, r, n);
    qd_free(r);
    restyled(te, redraw_it);
}

void TEGetStyle(int16_t offset, TextStyle *ts, int16_t *lineHeight, int16_t *fontAscent, TEHandle te)
{
    if (!styled(te)) {
        ts->tsFont = (int16_t)g16(te, teTxFont);
        ts->tsFace = rd8(tb(te) + teTxFace);
        ts->tsSize = (int16_t)g16(te, teTxSize);
        ts->tsColor = (RGBColor){ 0, 0, 0 };
        *lineHeight = (int16_t)g16(te, teLineHeight);
        *fontAscent = (int16_t)g16(te, teFontAscent);
        return;
    }
    int len = tlen(te), off = offset >= len ? len - 1 : offset;
    struct trun r;
    run_style(te, run_of(te, off < 0 ? 0 : off), &r);
    to_textstyle(&r.s, ts);
    *lineHeight = r.height;
    *fontAscent = r.ascent;
}

bool TEContinuousStyle(int16_t *mode, TextStyle *ts, TEHandle te)
{
    if (!styled(te)) {
        int16_t lh, fa;
        TEGetStyle(0, ts, &lh, &fa, te);
        return true;
    }
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), n;
    struct trun *r = load_runs(te, &n);
    if (!r)
        return false;
    if (ss == se) {
        struct tstyle x = caret_style(te, r, n, ss);
        to_textstyle(&x, ts);
        qd_free(r);
        return true;
    }
    const struct tstyle *f = NULL;
    bool font = true, size = true, colour = true, face = true;
    uint8_t common = 0xff;
    for (int k = 0; k < n; k++) {
        if (!run_in(r, n, k, ss, se))
            continue;
        const struct tstyle *s = &r[k].s;
        if (!f)
            f = s;
        font &= s->font == f->font;
        size &= s->size == f->size;
        face &= s->face == f->face;
        colour &= s->r == f->r && s->g == f->g && s->b == f->b;
        common &= s->face;
    }
    to_textstyle(f, ts);
    ts->tsFace = common;                    /* the styles all of it has */
    int m = *mode;
    if (!font) m &= ~doFont;
    if (!size) m &= ~doSize;
    if (!colour) m &= ~doColor;
    bool all = m == *mode && (face || !(m & doFace));
    *mode = (int16_t)m;
    qd_free(r);
    return all;
}

int32_t TENumStyles(int32_t a, int32_t b, TEHandle te)
{
    if (!styled(te))
        return 1;
    if (a > b) { int32_t x = a; a = b; b = x; }
    int len = tlen(te), n = nruns(te), c = 0;
    if (a < 0) a = 0;
    if (b > len) b = len;
    if (a == b)
        return 1;
    for (int k = 0; k < n; k++)
        if (run_start(te, k) < b && run_start(te, k + 1) > a)
            c++;
    return c ? c : 1;
}

int32_t TEGetHeight(int32_t endLine, int32_t startLine, TEHandle te)
{
    int32_t n = nlines(te);
    if (endLine < startLine) { int32_t x = endLine; endLine = startLine; startLine = x; }
    if (startLine < 1) startLine = 1;
    if (endLine > n) endLine = n;
    int32_t h = 0;
    for (int32_t i = startLine; i <= endLine; i++)
        h += line_h(te, (int)i - 1);
    return h ? h : line_h(te, 0);                   /* an empty record still has one line */
}

Handle TEGetStyleHandle(TEHandle te) { return styled(te) ? rd32(tb(te) + teTxFont) : 0; }

void TESetStyleHandle(Handle h, TEHandle te)
{
    if (!styled(te) || !h || !deref(h) || GetHandleSize(h) < tsRuns + 8)
        return;
    wr32(tb(te) + teTxFont, h);
    TECalText(te);
}

Handle TEGetStyleScrapHandle(TEHandle te)
{
    return styled(te) ? runs_scrap(te, g16(te, teSelStart), g16(te, teSelEnd)) : 0;
}

void TEStyleInsert(const void *text, int32_t length, Handle styles, TEHandle te)
{
    int n = 0;
    struct trun *r = styled(te) ? scrap_runs(styles, &n) : NULL;
    insert_runs(text, length, r, n, te);
    qd_free(r);
}

void TEUseStyleScrap(int32_t a, int32_t b, Handle styles, bool redraw_it, TEHandle te)
{
    if (!styled(te))
        return;
    int len = tlen(te), sn, n;
    if (a > b) { int32_t x = a; a = b; b = x; }
    if (a < 0) a = 0;
    if (b > len) b = len;
    struct trun *sr = scrap_runs(styles, &sn);
    if (!sr || a == b) {
        qd_free(sr);
        return;
    }
    struct trun *r = load_runs(te, &n), *out = r ? qd_alloc(sizeof *out * (size_t)(n + sn + 2)) : NULL;
    if (out) {
        split(r, &n, (int)a);
        split(r, &n, (int)b);
        int m = 0;
        for (int k = 0; k < n && r[k].start < a; k++)
            out[m++] = r[k];
        for (int j = 0; j < sn; j++)
            if (j == 0 || (sr[j].start > 0 && a + sr[j].start < b))
                out[m] = sr[j], out[m++].start = (int)a + (j == 0 ? 0 : sr[j].start);
        for (int k = 0; k < n; k++)
            if (r[k].start >= b)
                out[m++] = r[k];
        store_runs(te, out, m);
        restyled(te, redraw_it);
    }
    qd_free(out);
    qd_free(r);
    qd_free(sr);
}

/* Paste the desk scrap's text with its 'styl' styles (if any). */
void TEStylePaste(TEHandle te)
{
    if (!styled(te)) {
        TEPaste(te);
        return;
    }
    Handle th = NewHandle(0), sh = NewHandle(0);
    uint32_t off = 0, soff = 0;
    int32_t n = th ? GetScrap(th, FOUR_CC('T', 'E', 'X', 'T'), &off) : -1;
    if (n < 0) {
        if (th) DisposeHandle(th);
        if (sh) DisposeHandle(sh);
        TEPaste(te);                        /* nothing on the desk scrap: TextEdit's own */
        return;
    }
    int sn = 0;
    struct trun *r = NULL;
    if (sh && GetScrap(sh, FOUR_CC('s', 't', 'y', 'l'), &soff) > 0)
        r = scrap_runs(sh, &sn);
    if (n > MAXLEN)
        n = MAXLEN;
    uint8_t *copy = qd_alloc((size_t)(n > 0 ? n : 1));
    if (copy) {
        memcpy(copy, G(deref(th)), (size_t)n);
        replace_runs(te, copy, (int)n, r, sn);
        qd_free(copy);
    }
    qd_free(r);
    DisposeHandle(th);
    if (sh) DisposeHandle(sh);
}
