/*
 * Printing to PDF - original implementation (see print.h).
 *
 * A page arrives as the version 2 picture picture.c recorded while the
 * application drew into its printing port. The recorder writes a small,
 * regular set of opcodes (Inside Macintosh: Imaging With QuickDraw,
 * appendix A): state (clip, patterns, pen, text, colours), the shape verbs
 * (frame, paint, erase, invert, fill) for rectangles, rounded rectangles,
 * ovals, arcs, polygons and rectangular regions, lines, long text and
 * DirectBitsRect. Each becomes PDF content (ISO 32000-1, section 8 and 9):
 *
 *  - Coordinates: the page's content stream starts with a matrix that
 *    turns QuickDraw's (y down, from the picture frame's top left) into
 *    PDF's (y up, from the paper's bottom left). One QuickDraw pixel is one
 *    point, 1/72 inch, as the Print Manager's 72 dpi records promise.
 *  - The pen: QuickDraw's pen is a rectangle that hangs below and to the
 *    right of the point. Framing a shape paints the shape less the shape
 *    inset by the pen, so frames are filled with the even-odd rule; a line
 *    paints every point the pen rectangle passes, the hull of the pen at
 *    both ends. Nothing is stroked, so widths are exact.
 *  - Patterns: printed as their colour mixed with the background colour in
 *    the pattern's proportion of set bits (50% gray is a gray, not dots).
 *    Inverting (and the Xor modes) uses PDF's Difference blend with white.
 *  - Text: PDF's standard fonts in the Mac OS Roman encoding: Times for
 *    Ninefold's serif families (Book, Serif), Courier for the fixed-width
 *    ones (Mono, Typewriter), Helvetica for the rest. Ninefold Serif,
 *    Grotesque and Typewriter have Times, Helvetica and Courier's widths,
 *    so text set in them keeps its layout on paper exactly; other families
 *    keep their line breaks and positions but not every character width.
 *  - Pixels: an RGB image with the run-length filter (PDF's RunLengthDecode
 *    is PackBits' scheme).
 *
 * Opcodes it does not know end the page early rather than guess; the
 * recorder never writes them.
 */
#include "toolbox/print.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"
#include "kprintf.h"

/* ---- a growing byte buffer ---- */
struct buf {
    uint8_t *p;
    uint32_t n, cap;
    bool oom;
};

static void b_put(struct buf *b, const void *s, uint32_t n)
{
    if (b->oom || !n)
        return;
    if (b->n + n > b->cap) {
        uint32_t cap = b->cap ? b->cap : 4096;
        while (cap < b->n + n)
            cap *= 2;
        uint8_t *p = qd_alloc(cap);
        if (!p) {
            b->oom = true;
            return;
        }
        if (b->n)
            memcpy(p, b->p, b->n);
        qd_free(b->p);
        b->p = p;
        b->cap = cap;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
}

static void b_str(struct buf *b, const char *s) { b_put(b, s, (uint32_t)strlen(s)); }
static void b_ch(struct buf *b, char c) { b_put(b, &c, 1); }

static void b_uint(struct buf *b, uint32_t v)
{
    char t[12];
    int i = 11;
    t[i] = 0;
    do {
        t[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    b_str(b, t + i);
}

static void b_int(struct buf *b, int32_t v)
{
    if (v < 0) {
        b_ch(b, '-');
        v = -v;
    }
    b_uint(b, (uint32_t)v);
}

/* a number in hundredths, then a space */
static void b_num(struct buf *b, int32_t h)
{
    if (h < 0) {
        b_ch(b, '-');
        h = -h;
    }
    b_uint(b, (uint32_t)h / 100);
    uint32_t f = (uint32_t)h % 100;
    if (f) {
        b_ch(b, '.');
        b_ch(b, (char)('0' + f / 10));
        if (f % 10)
            b_ch(b, (char)('0' + f % 10));
    }
    b_ch(b, ' ');
}

static void b_free(struct buf *b) { qd_free(b->p); memset(b, 0, sizeof *b); }

/* ---- the document ---- */
enum { OBJ_CATALOG = 1, OBJ_PAGES = 2, OBJ_INFO = 3, OBJ_FONT0 = 4, NFONTS = 13, OBJ_FIRST_FREE = OBJ_FONT0 + NFONTS };

static const char *const font_names[NFONTS] = {
    "Helvetica", "Helvetica-Bold", "Helvetica-Oblique", "Helvetica-BoldOblique",
    "Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic",
    "Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique", "Symbol",
};

struct pdf_doc {
    struct buf out;
    uint32_t *offs;                 /* each object's offset, by number (0 unused) */
    int nobj, capobj;
    int *pages;                     /* page object numbers */
    int npages, cappages;
    bool done, oom;
};

static int new_obj(struct pdf_doc *d)
{
    if (d->nobj + 1 >= d->capobj) {
        int cap = d->capobj ? d->capobj * 2 : 64;
        uint32_t *o = qd_alloc(sizeof *o * (size_t)cap);
        if (!o) {
            d->oom = true;
            return 0;
        }
        memset(o, 0, sizeof *o * (size_t)cap);
        if (d->offs)
            memcpy(o, d->offs, sizeof *o * (size_t)d->capobj);
        qd_free(d->offs);
        d->offs = o;
        d->capobj = cap;
    }
    return ++d->nobj;
}

static void begin_obj(struct pdf_doc *d, int n)
{
    if (n > 0 && n <= d->nobj)
        d->offs[n] = d->out.n;
    b_int(&d->out, n);
    b_str(&d->out, " 0 obj\n");
}

struct pdf_doc *pdf_new(void)
{
    struct pdf_doc *d = qd_alloc(sizeof *d);
    if (!d)
        return NULL;
    memset(d, 0, sizeof *d);
    while (d->nobj < OBJ_FIRST_FREE - 1)
        new_obj(d);
    /* the header, with a comment of high bytes: a binary file (7.5.2) */
    b_str(&d->out, "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
    for (int i = 0; i < NFONTS; i++) {
        begin_obj(d, OBJ_FONT0 + i);
        b_str(&d->out, "<< /Type /Font /Subtype /Type1 /BaseFont /");
        b_str(&d->out, font_names[i]);
        if (i < 12)
            b_str(&d->out, " /Encoding /MacRomanEncoding");
        b_str(&d->out, " >>\nendobj\n");
    }
    if (d->oom || d->out.oom) {
        pdf_free(d);
        return NULL;
    }
    return d;
}

void pdf_free(struct pdf_doc *d)
{
    if (!d)
        return;
    b_free(&d->out);
    qd_free(d->offs);
    qd_free(d->pages);
    qd_free(d);
}

int pdf_pages(const struct pdf_doc *d) { return d ? d->npages : 0; }

/* ---- reading the picture ---- */
struct rd {
    const uint8_t *p;
    uint32_t n, i;
    bool bad;
};

static uint32_t g8(struct rd *r) { if (r->i >= r->n) { r->bad = true; return 0; } return r->p[r->i++]; }
static uint32_t g16(struct rd *r) { uint32_t h = g8(r); return h << 8 | g8(r); }
static int32_t gs16(struct rd *r) { return (int16_t)g16(r); }
static void skip(struct rd *r, uint32_t n) { if (r->n - r->i < n) { r->bad = true; r->i = r->n; } else r->i += n; }
static Rect grect(struct rd *r)
{
    Rect x;
    x.top = (int16_t)g16(r); x.left = (int16_t)g16(r); x.bottom = (int16_t)g16(r); x.right = (int16_t)g16(r);
    return x;
}
static Point gpt(struct rd *r) { Point p; p.v = (int16_t)g16(r); p.h = (int16_t)g16(r); return p; }

/* ---- the state a page is drawn with ---- */
struct page {
    struct pdf_doc *d;
    struct buf c;                   /* the content stream */
    struct buf res;                 /* the XObject entries of the page's resources */
    Rect clip;
    bool clip_all;
    RGBColor fg, bk;
    Point pn_size, ov_size, txloc;
    int pn_mode, tx_font, tx_face, tx_mode, tx_size;
    Pattern pn_pat, bk_pat, fill_pat;
    int nimg;
};

static int density(const Pattern *p)                /* set bits, of 64 */
{
    int n = 0;
    for (int i = 0; i < 8; i++)
        n += __builtin_popcount(p->pat[i]);
    return n;
}

static RGBColor mix(RGBColor a, RGBColor b, int of64)
{
    RGBColor c;
    c.red = (uint16_t)(((uint32_t)a.red * (uint32_t)of64 + (uint32_t)b.red * (uint32_t)(64 - of64)) / 64);
    c.green = (uint16_t)(((uint32_t)a.green * (uint32_t)of64 + (uint32_t)b.green * (uint32_t)(64 - of64)) / 64);
    c.blue = (uint16_t)(((uint32_t)a.blue * (uint32_t)of64 + (uint32_t)b.blue * (uint32_t)(64 - of64)) / 64);
    return c;
}

static void put_color(struct buf *b, RGBColor c)
{
    b_num(b, (int32_t)((uint32_t)c.red * 100u / 65535u));
    b_num(b, (int32_t)((uint32_t)c.green * 100u / 65535u));
    b_num(b, (int32_t)((uint32_t)c.blue * 100u / 65535u));
    b_str(b, "rg\n");
}

/* how a verb paints: a colour, or the Difference blend (invert); false: nothing */
enum paint { P_NONE, P_COLOR, P_INVERT };

static enum paint how_pattern(const struct page *pg, int mode, const Pattern *pat, RGBColor *out)
{
    static const RGBColor white = { 0xffff, 0xffff, 0xffff };
    int dn = density(pat);
    if (mode >= notPatCopy && mode <= notPatBic) {
        dn = 64 - dn;
        mode -= 4;
    }
    switch (mode) {
    case patOr:                                     /* only the set bits paint */
        if (!dn)
            return P_NONE;
        *out = mix(pg->fg, white, dn);
        return P_COLOR;
    case patXor:
        return dn ? P_INVERT : P_NONE;
    case patBic:                                    /* set bits paint the background */
        if (!dn)
            return P_NONE;
        *out = pg->bk;
        return P_COLOR;
    default:
        *out = mix(pg->fg, pg->bk, dn);
        return P_COLOR;
    }
}

static void begin_draw(struct page *pg)
{
    b_str(&pg->c, "q\n");
    if (!pg->clip_all) {
        b_num(&pg->c, pg->clip.left * 100);
        b_num(&pg->c, pg->clip.top * 100);
        b_num(&pg->c, (pg->clip.right - pg->clip.left) * 100);
        b_num(&pg->c, (pg->clip.bottom - pg->clip.top) * 100);
        b_str(&pg->c, "re W n\n");
    }
}

static void end_draw(struct page *pg) { b_str(&pg->c, "Q\n"); }

static void set_paint(struct page *pg, enum paint p, RGBColor c)
{
    if (p == P_INVERT) {
        b_str(&pg->c, "/GDiff gs 1 1 1 rg\n");
    } else {
        put_color(&pg->c, c);
    }
}

/* ---- paths, in hundredths of a point ---- */
static void mv(struct buf *b, int32_t x, int32_t y) { b_num(b, x); b_num(b, y); b_str(b, "m\n"); }
static void ln(struct buf *b, int32_t x, int32_t y) { b_num(b, x); b_num(b, y); b_str(b, "l\n"); }
static void cv(struct buf *b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3)
{
    b_num(b, x1); b_num(b, y1); b_num(b, x2); b_num(b, y2); b_num(b, x3); b_num(b, y3);
    b_str(b, "c\n");
}

#define KAPPA 5523                  /* 4(sqrt 2 - 1)/3, in ten-thousandths: a quarter ellipse as one Bezier */

static void rect_path(struct buf *b, Rect r)
{
    b_num(b, r.left * 100); b_num(b, r.top * 100);
    b_num(b, (r.right - r.left) * 100); b_num(b, (r.bottom - r.top) * 100);
    b_str(b, "re\n");
}

/* a rectangle with corners of ow x oh (diameters); ow = oh = full size: an oval */
static void rrect_path(struct buf *b, Rect r, int ow, int oh)
{
    int32_t l = r.left * 100, t = r.top * 100, rt = r.right * 100, bt = r.bottom * 100;
    int32_t rx = ow * 50, ry = oh * 50;
    if (rx > (rt - l) / 2) rx = (rt - l) / 2;
    if (ry > (bt - t) / 2) ry = (bt - t) / 2;
    if (rx <= 0 || ry <= 0) {
        rect_path(b, r);
        return;
    }
    int32_t kx = rx * KAPPA / 10000, ky = ry * KAPPA / 10000;
    mv(b, l + rx, t);
    ln(b, rt - rx, t);
    cv(b, rt - rx + kx, t, rt, t + ry - ky, rt, t + ry);
    ln(b, rt, bt - ry);
    cv(b, rt, bt - ry + ky, rt - rx + kx, bt, rt - rx, bt);
    ln(b, l + rx, bt);
    cv(b, l + rx - kx, bt, l, bt - ry + ky, l, bt - ry);
    ln(b, l, t + ry);
    cv(b, l, t + ry - ky, l + rx - kx, t, l + rx, t);
    b_str(b, "h\n");
}

static const int16_t sin_tab[91] = {
    0, 175, 349, 523, 698, 872, 1045, 1219, 1392, 1564, 1736, 1908, 2079,
    2250, 2419, 2588, 2756, 2924, 3090, 3256, 3420, 3584, 3746, 3907, 4067, 4226,
    4384, 4540, 4695, 4848, 5000, 5150, 5299, 5446, 5592, 5736, 5878, 6018, 6157,
    6293, 6428, 6561, 6691, 6820, 6947, 7071, 7193, 7314, 7431, 7547, 7660, 7771,
    7880, 7986, 8090, 8192, 8290, 8387, 8480, 8572, 8660, 8746, 8829, 8910, 8988,
    9063, 9135, 9205, 9272, 9336, 9397, 9455, 9511, 9563, 9613, 9659, 9703, 9744,
    9781, 9816, 9848, 9877, 9903, 9925, 9945, 9962, 9976, 9986, 9994, 9998, 10000,
};

static int32_t isin(int deg)                        /* in ten-thousandths */
{
    deg %= 360;
    if (deg < 0) deg += 360;
    if (deg <= 90) return sin_tab[deg];
    if (deg <= 180) return sin_tab[180 - deg];
    if (deg <= 270) return -sin_tab[deg - 180];
    return -sin_tab[360 - deg];
}

/* the point at `deg` (QuickDraw's: clockwise from 12 o'clock) on the oval in r */
static void arc_pt(Rect r, int deg, int32_t *x, int32_t *y)
{
    int32_t cx = (r.left + r.right) * 50, cy = (r.top + r.bottom) * 50;
    int32_t rx = (r.right - r.left) * 50, ry = (r.bottom - r.top) * 50;
    *x = cx + rx * isin(deg) / 10000;
    *y = cy - ry * isin(deg + 90) / 10000;
}

/* the arc from start through `arc` degrees, as line segments every 3 degrees */
static void arc_points(struct buf *b, Rect r, int start, int arc, bool first_move)
{
    int n = (arc < 0 ? -arc : arc) / 3 + 1;
    for (int i = 0; i <= n; i++) {
        int deg = start + arc * i / n;
        int32_t x, y;
        arc_pt(r, deg, &x, &y);
        if (i == 0 && first_move) mv(b, x, y);
        else ln(b, x, y);
    }
}

static void wedge_path(struct buf *b, Rect r, int start, int arc)
{
    mv(b, (r.left + r.right) * 50, (r.top + r.bottom) * 50);
    arc_points(b, r, start, arc, false);
    b_str(b, "h\n");
}

static Rect inset(Rect r, int dh, int dv)
{
    r.left = (int16_t)(r.left + dh); r.right = (int16_t)(r.right - dh);
    r.top = (int16_t)(r.top + dv); r.bottom = (int16_t)(r.bottom - dv);
    return r;
}

static bool empty(Rect r) { return r.right <= r.left || r.bottom <= r.top; }

/* the pen swept from a to b: the convex hull of its rectangle at both ends */
static void line_path(struct buf *b, Point a, Point z, Point pen)
{
    int32_t px[8], py[8];
    for (int k = 0; k < 2; k++) {
        Point p = k ? z : a;
        px[4 * k + 0] = p.h, py[4 * k + 0] = p.v;
        px[4 * k + 1] = p.h + pen.h, py[4 * k + 1] = p.v;
        px[4 * k + 2] = p.h + pen.h, py[4 * k + 2] = p.v + pen.v;
        px[4 * k + 3] = p.h, py[4 * k + 3] = p.v + pen.v;
    }
    /* Andrew's monotone chain over 8 points */
    int idx[8];
    for (int i = 0; i < 8; i++)
        idx[i] = i;
    for (int i = 1; i < 8; i++)
        for (int j = i; j > 0 && (px[idx[j]] < px[idx[j - 1]] ||
                                  (px[idx[j]] == px[idx[j - 1]] && py[idx[j]] < py[idx[j - 1]])); j--) {
            int tmp = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = tmp;
        }
    int hull[16], h = 0;
    #define CROSS(o, a_, b_) ((int64_t)(px[a_] - px[o]) * (py[b_] - py[o]) - (int64_t)(py[a_] - py[o]) * (px[b_] - px[o]))
    for (int i = 0; i < 8; i++) {
        while (h >= 2 && CROSS(hull[h - 2], hull[h - 1], idx[i]) <= 0)
            h--;
        hull[h++] = idx[i];
    }
    for (int i = 6, lo = h + 1; i >= 0; i--) {
        while (h >= lo && CROSS(hull[h - 2], hull[h - 1], idx[i]) <= 0)
            h--;
        hull[h++] = idx[i];
    }
    #undef CROSS
    if (h > 1)
        h--;                                        /* the last is the first again */
    for (int i = 0; i < h; i++) {
        if (i == 0) mv(b, px[hull[i]] * 100, py[hull[i]] * 100);
        else ln(b, px[hull[i]] * 100, py[hull[i]] * 100);
    }
    b_str(b, "h\n");
}

/* ---- the shape verbs ---- */
enum { V_FRAME, V_PAINT, V_ERASE, V_INVERT, V_FILL };
enum { K_RECT, K_RRECT, K_OVAL, K_ARC };

static enum paint verb_paint(const struct page *pg, int verb, RGBColor *c)
{
    switch (verb) {
    case V_FRAME: case V_PAINT: return how_pattern(pg, pg->pn_mode, &pg->pn_pat, c);
    case V_ERASE: return how_pattern(pg, patCopy, &pg->bk_pat, c);
    case V_INVERT: return P_INVERT;
    default: return how_pattern(pg, patCopy, &pg->fill_pat, c);
    }
}

static void shape(struct page *pg, int kind, int verb, Rect r, int a, int b2)
{
    if (empty(r))
        return;
    RGBColor c = { 0, 0, 0 };
    enum paint p = verb_paint(pg, verb, &c);
    if (p == P_NONE || (verb == V_FRAME && (pg->pn_size.h <= 0 || pg->pn_size.v <= 0)))
        return;
    begin_draw(pg);
    set_paint(pg, p, c);
    struct buf *b = &pg->c;
    bool frame = verb == V_FRAME;
    Rect in = inset(r, pg->pn_size.h, pg->pn_size.v);
    switch (kind) {
    case K_RECT:
        rect_path(b, r);
        if (frame && !empty(in))
            rect_path(b, in);
        break;
    case K_OVAL:
        rrect_path(b, r, r.right - r.left, r.bottom - r.top);
        if (frame && !empty(in))
            rrect_path(b, in, in.right - in.left, in.bottom - in.top);
        break;
    case K_RRECT:
        rrect_path(b, r, a, b2);
        if (frame && !empty(in))
            rrect_path(b, in, a - 2 * pg->pn_size.h, b2 - 2 * pg->pn_size.v);
        break;
    case K_ARC:
        if (!frame) {
            wedge_path(b, r, a, b2);
        } else {                                    /* the band between the oval and its inset, along the arc */
            arc_points(b, r, a, b2, true);
            if (!empty(in)) {
                int32_t x, y;
                arc_pt(in, a + b2, &x, &y);
                ln(b, x, y);
                arc_points(b, in, a + b2, -b2, false);
            } else {
                ln(b, (r.left + r.right) * 50, (r.top + r.bottom) * 50);
            }
            b_str(b, "h\n");
        }
        break;
    }
    b_str(b, frame ? "f*\n" : "f\n");
    end_draw(pg);
}

static void line(struct page *pg, Point a, Point z)
{
    RGBColor c = { 0, 0, 0 };
    enum paint p = how_pattern(pg, pg->pn_mode, &pg->pn_pat, &c);
    if (p == P_NONE || pg->pn_size.h <= 0 || pg->pn_size.v <= 0)
        return;
    begin_draw(pg);
    set_paint(pg, p, c);
    line_path(&pg->c, a, z, pg->pn_size);
    b_str(&pg->c, "f\n");
    end_draw(pg);
}

static void poly(struct page *pg, int verb, struct rd *r)
{
    uint32_t at = r->i, size = g16(r);
    if (size < 10 || size > r->n - at) {
        r->bad = true;
        return;
    }
    skip(r, 8);                                     /* polyBBox */
    int n = (int)(size - 10) / 4;
    Point *pts = n ? qd_alloc(sizeof *pts * (size_t)n) : NULL;
    if (n && !pts) {
        r->i = at + size;
        return;
    }
    for (int i = 0; i < n; i++)
        pts[i] = gpt(r);
    r->i = at + size;
    if (verb == V_FRAME) {
        for (int i = 0; i + 1 < n; i++)
            line(pg, pts[i], pts[i + 1]);
    } else if (n >= 3) {
        RGBColor c = { 0, 0, 0 };
        enum paint p = verb_paint(pg, verb, &c);
        if (p != P_NONE) {
            begin_draw(pg);
            set_paint(pg, p, c);
            for (int i = 0; i < n; i++) {
                if (i == 0) mv(&pg->c, pts[i].h * 100, pts[i].v * 100);
                else ln(&pg->c, pts[i].h * 100, pts[i].v * 100);
            }
            b_str(&pg->c, "h f*\n");
            end_draw(pg);
        }
    }
    qd_free(pts);
}

/* ---- text ---- */
static int font_index(int family, int face)
{
    int base;
    switch (family) {
    case 2: case 20: base = 4; break;              /* serif: Times */
    case 4: case 22: base = 8; break;              /* fixed width: Courier */
    case 23: return 12;                            /* Symbol */
    default: {
        uint8_t name[256];
        GetFontName((int16_t)family, name);
        base = 0;
        for (int i = 1; i + 3 <= name[0]; i++) {
            if (!memcmp(name + i, "Mono", 4) || !memcmp(name + i, "Cour", 4) || !memcmp(name + i, "Type", 4))
                base = 8;
            if (!memcmp(name + i, "Seri", 4) && !(i > 4 && !memcmp(name + i - 4, "Sans", 4)))
                base = 4;
            if (!memcmp(name + i, "Time", 4) || !memcmp(name + i, "Book", 4))
                base = 4;
        }
    }
    }
    return base + ((face & 1) ? 1 : 0) + ((face & 2) ? 2 : 0);
}

static void text(struct page *pg, struct rd *r)
{
    uint32_t n = g8(r);
    if (r->bad || n > r->n - r->i) {
        r->bad = true;
        return;
    }
    const uint8_t *s = r->p + r->i;
    r->i += n;
    if (!n)
        return;
    RGBColor c = pg->fg;
    enum paint p = P_COLOR;
    if (pg->tx_mode == srcXor || pg->tx_mode == notSrcXor)
        p = P_INVERT;
    else if (pg->tx_mode == srcBic)
        c = pg->bk;
    int size = pg->tx_size > 0 ? pg->tx_size : 12;
    begin_draw(pg);
    set_paint(pg, p, c);
    struct buf *b = &pg->c;
    b_str(b, "BT /F");
    b_int(b, font_index(pg->tx_font, pg->tx_face));
    b_ch(b, ' ');
    b_int(b, size);
    b_str(b, " Tf ");
    if (pg->tx_face & 0x20) b_str(b, "85 Tz ");     /* condense */
    if (pg->tx_face & 0x40) b_str(b, "115 Tz ");    /* extend */
    if (pg->tx_face & 0x08) b_str(b, "1 Tr ");      /* outline */
    b_str(b, "1 0 0 -1 ");
    b_num(b, pg->txloc.h * 100);
    b_num(b, pg->txloc.v * 100);
    b_str(b, "Tm (");
    for (uint32_t i = 0; i < n; i++) {
        uint8_t ch = s[i];
        if (ch == '(' || ch == ')' || ch == '\\') {
            b_ch(b, '\\');
            b_ch(b, (char)ch);
        } else if (ch < 0x20 || ch >= 0x7f) {
            char o[4] = { '\\', (char)('0' + (ch >> 6)), (char)('0' + (ch >> 3 & 7)), (char)('0' + (ch & 7)) };
            b_put(b, o, 4);
        } else {
            b_ch(b, (char)ch);
        }
    }
    b_str(b, ") Tj ET\n");
    if (pg->tx_face & 0x04) {                        /* underline: a rule one pixel below the baseline */
        struct fm_font f;
        if (fm_get((int16_t)pg->tx_font, (int16_t)size, (uint8_t)pg->tx_face, &f)) {
            int w = fm_text_width(&f, (const char *)s, (int)n);
            Rect u = { (int16_t)(pg->txloc.v + 1), pg->txloc.h, (int16_t)(pg->txloc.v + 1 + (size >= 24 ? 2 : 1)),
                       (int16_t)(pg->txloc.h + w) };
            rect_path(b, u);
            b_str(b, "f\n");
        }
    }
    end_draw(pg);
}

/* ---- pixels ---- */
/* PackBits: one row's bytes (want of them) from `in` */
static bool unpack(struct rd *r, uint32_t count, uint8_t *out, uint32_t want)
{
    uint32_t end = r->i + count, o = 0;
    if (count > r->n - r->i)
        return false;
    while (r->i < end && o < want) {
        int8_t k = (int8_t)r->p[r->i++];
        if (k >= 0) {
            uint32_t m = (uint32_t)k + 1;
            if (m > end - r->i || m > want - o)
                return false;
            memcpy(out + o, r->p + r->i, m);
            r->i += m;
            o += m;
        } else if (k != -128) {
            uint32_t m = (uint32_t)(1 - k);
            if (r->i >= end || m > want - o)
                return false;
            memset(out + o, r->p[r->i++], m);
            o += m;
        }
    }
    r->i = end;
    return o == want;
}

/* RunLengthDecode's encoding (7.4.5): runs of 2-128, literals of 1-128, 128 ends */
static void rle(struct buf *b, const uint8_t *in, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint32_t run = 1;
        while (i + run < n && run < 128 && in[i + run] == in[i])
            run++;
        if (run >= 2) {
            uint8_t h[2] = { (uint8_t)(257 - run), in[i] };
            b_put(b, h, 2);
            i += run;
            continue;
        }
        uint32_t lit = 1;
        while (i + lit < n && lit < 128 && !(i + lit + 1 < n && in[i + lit] == in[i + lit + 1]))
            lit++;
        uint8_t h = (uint8_t)(lit - 1);
        b_put(b, &h, 1);
        b_put(b, in + i, lit);
        i += lit;
    }
    uint8_t eod = 128;
    b_put(b, &eod, 1);
}

static void direct_bits(struct page *pg, struct rd *r)
{
    skip(r, 4);                                     /* baseAddr */
    uint32_t rb = g16(r) & 0x3fff;
    Rect bounds = grect(r);
    skip(r, 2);                                     /* pmVersion */
    uint32_t pack = g16(r);
    skip(r, 4 + 8 + 2);                             /* packSize, resolutions, pixelType */
    uint32_t psize = g16(r), ncmp = g16(r);
    skip(r, 2 + 12);
    Rect src = grect(r), dst = grect(r);
    int mode = (int)g16(r);
    (void)src;
    int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    if (r->bad || psize != 32 || w <= 0 || h <= 0 || rb < (uint32_t)w * 4 || (ncmp != 3 && ncmp != 4)) {
        r->bad = true;
        return;
    }
    uint8_t *rgb = qd_alloc((size_t)w * (size_t)h * 3), *row = qd_alloc(rb > (uint32_t)w * 4 ? rb : (uint32_t)w * 4);
    if (!rgb || !row) {
        qd_free(rgb);
        qd_free(row);
        r->bad = true;
        return;
    }
    bool ok = true;
    for (int y = 0; y < h && ok; y++) {
        uint8_t *o = rgb + (size_t)y * (size_t)w * 3;
        if (rb < 8 || pack == 1 || pack == 2) {     /* as they are: xRGB (packType 1), or RGB (2) */
            uint32_t bpp = pack == 2 ? 3 : 4, n = (uint32_t)w * bpp;
            if (n > r->n - r->i) { ok = false; break; }
            for (int x = 0; x < w; x++)
                memcpy(o + 3 * x, r->p + r->i + (uint32_t)x * bpp + (bpp - 3), 3);
            r->i += bpp == 4 && rb >= n ? rb : n;
            continue;
        }
        uint32_t count = rb > 250 ? g16(r) : g8(r);
        if (!unpack(r, count, row, (uint32_t)w * ncmp)) { ok = false; break; }
        const uint8_t *pl = row + (ncmp == 4 ? w : 0);  /* planes: (alpha,) red, green, blue */
        for (int x = 0; x < w; x++) {
            o[3 * x] = pl[x];
            o[3 * x + 1] = pl[w + x];
            o[3 * x + 2] = pl[2 * w + x];
        }
    }
    qd_free(row);
    if (!ok) {
        qd_free(rgb);
        r->bad = true;
        return;
    }
    struct pdf_doc *d = pg->d;
    int obj = new_obj(d);
    struct buf data = { 0 };
    rle(&data, rgb, (uint32_t)w * (uint32_t)h * 3);
    qd_free(rgb);
    if (!obj || data.oom) {
        b_free(&data);
        return;
    }
    begin_obj(d, obj);
    b_str(&d->out, "<< /Type /XObject /Subtype /Image /Width ");
    b_int(&d->out, w);
    b_str(&d->out, " /Height ");
    b_int(&d->out, h);
    b_str(&d->out, " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /RunLengthDecode");
    if (mode == srcOr || mode == transparent)       /* white is not drawn */
        b_str(&d->out, " /Mask [255 255 255 255 255 255]");
    b_str(&d->out, " /Length ");
    b_int(&d->out, (int32_t)data.n);
    b_str(&d->out, " >>\nstream\n");
    b_put(&d->out, data.p, data.n);
    b_str(&d->out, "\nendstream\nendobj\n");
    b_free(&data);
    int k = ++pg->nimg;
    b_str(&pg->res, " /Im");
    b_int(&pg->res, k);
    b_ch(&pg->res, ' ');
    b_int(&pg->res, obj);
    b_str(&pg->res, " 0 R");
    if (empty(dst))
        return;
    begin_draw(pg);
    b_num(&pg->c, (dst.right - dst.left) * 100);
    b_str(&pg->c, "0 0 ");
    b_num(&pg->c, -(dst.bottom - dst.top) * 100);
    b_num(&pg->c, dst.left * 100);
    b_num(&pg->c, dst.bottom * 100);
    b_str(&pg->c, "cm /Im");
    b_int(&pg->c, k);
    b_str(&pg->c, " Do\n");
    end_draw(pg);
}

/* ---- one page ---- */
static Rect read_rgn_bbox(struct rd *r)
{
    uint32_t at = r->i, size = g16(r);
    Rect bb = grect(r);
    if (size < 10 || size > r->n - at) {
        r->bad = true;
        return bb;
    }
    r->i = at + size;
    return bb;
}

static bool play(struct page *pg, struct rd *r)
{
    if (r->i & 1)
        r->i++;
    uint32_t opc = g16(r);
    if (r->bad)
        return false;
    Pattern pat;
    switch (opc) {
    case 0x0000: break;
    case 0x0001: {
        pg->clip = read_rgn_bbox(r);
        pg->clip_all = false;
        break;
    }
    case 0x0002: for (int i = 0; i < 8; i++) pg->bk_pat.pat[i] = (uint8_t)g8(r); break;
    case 0x0003: pg->tx_font = gs16(r); break;
    case 0x0004: pg->tx_face = (int)g8(r); break;
    case 0x0005: pg->tx_mode = gs16(r); break;
    case 0x0007: pg->pn_size = gpt(r); break;
    case 0x0008: pg->pn_mode = gs16(r); break;
    case 0x0009: for (int i = 0; i < 8; i++) pat.pat[i] = (uint8_t)g8(r); pg->pn_pat = pat; break;
    case 0x000A: for (int i = 0; i < 8; i++) pg->fill_pat.pat[i] = (uint8_t)g8(r); break;
    case 0x000B: pg->ov_size = gpt(r); break;
    case 0x000D: pg->tx_size = gs16(r); break;
    case 0x0011: skip(r, 2); break;
    case 0x001A: pg->fg.red = (uint16_t)g16(r); pg->fg.green = (uint16_t)g16(r); pg->fg.blue = (uint16_t)g16(r); break;
    case 0x001B: pg->bk.red = (uint16_t)g16(r); pg->bk.green = (uint16_t)g16(r); pg->bk.blue = (uint16_t)g16(r); break;
    case 0x0020: { Point a = gpt(r), z = gpt(r); line(pg, a, z); break; }
    case 0x0021: { Point a = gpt(r); int dh = (int8_t)g8(r), dv = (int8_t)g8(r);
                   line(pg, a, (Point){ (int16_t)(a.v + dv), (int16_t)(a.h + dh) }); break; }
    case 0x0028: pg->txloc = gpt(r); text(pg, r); break;
    case 0x0029: pg->txloc.h = (int16_t)(pg->txloc.h + (int)g8(r)); text(pg, r); break;
    case 0x002A: pg->txloc.v = (int16_t)(pg->txloc.v + (int)g8(r)); text(pg, r); break;
    case 0x002B: pg->txloc.h = (int16_t)(pg->txloc.h + (int)g8(r)); pg->txloc.v = (int16_t)(pg->txloc.v + (int)g8(r));
                 text(pg, r); break;
    case 0x0030: case 0x0031: case 0x0032: case 0x0033: case 0x0034:
        shape(pg, K_RECT, (int)opc & 7, grect(r), 0, 0); break;
    case 0x0040: case 0x0041: case 0x0042: case 0x0043: case 0x0044:
        shape(pg, K_RRECT, (int)opc & 7, grect(r), pg->ov_size.h, pg->ov_size.v); break;
    case 0x0050: case 0x0051: case 0x0052: case 0x0053: case 0x0054:
        shape(pg, K_OVAL, (int)opc & 7, grect(r), 0, 0); break;
    case 0x0060: case 0x0061: case 0x0062: case 0x0063: case 0x0064: {
        Rect x = grect(r);
        int a = gs16(r), b = gs16(r);
        shape(pg, K_ARC, (int)opc & 7, x, a, b);
        break;
    }
    case 0x0070: case 0x0071: case 0x0072: case 0x0073: case 0x0074: poly(pg, (int)opc & 7, r); break;
    case 0x0080: case 0x0081: case 0x0082: case 0x0083: case 0x0084: {
        Rect bb = read_rgn_bbox(r);                 /* the recorder writes rectangles only */
        shape(pg, K_RECT, (int)opc & 7, bb, 0, 0);
        break;
    }
    case 0x009A: direct_bits(pg, r); break;
    case 0x00A0: skip(r, 2); break;
    case 0x00A1: skip(r, 2); skip(r, g16(r)); break;
    case 0x0C00: skip(r, 24); break;
    case 0x00FF: return false;
    default: r->bad = true; return false;
    }
    return !r->bad;
}

bool pdf_page(struct pdf_doc *d, const uint8_t *pict, uint32_t len, int paper_w, int paper_h,
              int page_x, int page_y)
{
    if (!d || d->done || !pict || len < 10)
        return false;
    struct rd r = { pict, len, 2, false };
    Rect frame = grect(&r);
    struct page pg;
    memset(&pg, 0, sizeof pg);
    pg.d = d;
    pg.clip_all = true;
    pg.bk = (RGBColor){ 0xffff, 0xffff, 0xffff };
    pg.pn_size = (Point){ 1, 1 };
    pg.pn_mode = patCopy;
    pg.tx_mode = srcOr;
    memset(pg.pn_pat.pat, 0xff, 8);
    memset(pg.fill_pat.pat, 0xff, 8);
    /* QuickDraw's frame top left at (page_x, page_y) from the paper's top left, y down */
    b_str(&pg.c, "1 0 0 -1 ");
    b_num(&pg.c, (page_x - frame.left) * 100);
    b_num(&pg.c, (paper_h - page_y + frame.top) * 100);
    b_str(&pg.c, "cm\n");
    while (play(&pg, &r))
        ;
    int content = new_obj(d), page = new_obj(d);
    if (!content || !page || pg.c.oom || pg.res.oom) {
        b_free(&pg.c);
        b_free(&pg.res);
        d->oom = true;
        return false;
    }
    begin_obj(d, content);
    b_str(&d->out, "<< /Length ");
    b_int(&d->out, (int32_t)pg.c.n);
    b_str(&d->out, " >>\nstream\n");
    b_put(&d->out, pg.c.p, pg.c.n);
    b_str(&d->out, "endstream\nendobj\n");
    begin_obj(d, page);
    b_str(&d->out, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ");
    b_int(&d->out, paper_w);
    b_ch(&d->out, ' ');
    b_int(&d->out, paper_h);
    b_str(&d->out, "] /Contents ");
    b_int(&d->out, content);
    b_str(&d->out, " 0 R\n/Resources << /ProcSet [/PDF /Text /ImageC] /Font <<");
    for (int i = 0; i < NFONTS; i++) {
        b_str(&d->out, " /F");
        b_int(&d->out, i);
        b_ch(&d->out, ' ');
        b_int(&d->out, OBJ_FONT0 + i);
        b_str(&d->out, " 0 R");
    }
    b_str(&d->out, " >>\n/ExtGState << /GDiff << /Type /ExtGState /BM /Difference >> >>");
    if (pg.res.n) {
        b_str(&d->out, "\n/XObject <<");
        b_put(&d->out, pg.res.p, pg.res.n);
        b_str(&d->out, " >>");
    }
    b_str(&d->out, " >> >>\nendobj\n");
    b_free(&pg.c);
    b_free(&pg.res);
    if (d->npages == d->cappages) {
        int cap = d->cappages ? d->cappages * 2 : 16;
        int *p = qd_alloc(sizeof *p * (size_t)cap);
        if (!p) {
            d->oom = true;
            return false;
        }
        if (d->pages)
            memcpy(p, d->pages, sizeof *p * (size_t)d->npages);
        qd_free(d->pages);
        d->pages = p;
        d->cappages = cap;
    }
    d->pages[d->npages++] = page;
    return !d->out.oom;
}

static void pdf_string(struct buf *b, const char *s)
{
    b_ch(b, '(');
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c == '(' || c == ')' || c == '\\') {
            b_ch(b, '\\');
            b_ch(b, (char)c);
        } else if (c >= 0x20 && c < 0x7f) {
            b_ch(b, (char)c);
        }
    }
    b_ch(b, ')');
}

bool pdf_finish(struct pdf_doc *d, const char *title, const uint8_t **out, uint32_t *len)
{
    if (!d || d->oom)
        return false;
    if (!d->done) {
        struct buf *o = &d->out;
        begin_obj(d, OBJ_CATALOG);
        b_str(o, "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
        begin_obj(d, OBJ_PAGES);
        b_str(o, "<< /Type /Pages /Count ");
        b_int(o, d->npages);
        b_str(o, " /Kids [");
        for (int i = 0; i < d->npages; i++) {
            b_ch(o, ' ');
            b_int(o, d->pages[i]);
            b_str(o, " 0 R");
        }
        b_str(o, " ] >>\nendobj\n");
        begin_obj(d, OBJ_INFO);
        b_str(o, "<< /Producer (Ninefold Print Manager)");
        if (title && *title) {
            b_str(o, " /Title ");
            pdf_string(o, title);
        }
        b_str(o, " >>\nendobj\n");
        uint32_t xref = o->n;
        b_str(o, "xref\n0 ");
        b_int(o, d->nobj + 1);
        b_str(o, "\n0000000000 65535 f \n");
        for (int i = 1; i <= d->nobj; i++) {
            char e[21];
            uint32_t v = d->offs[i];
            for (int k = 9; k >= 0; k--, v /= 10)
                e[k] = (char)('0' + v % 10);
            memcpy(e + 10, " 00000 n \n", 10);
            b_put(o, e, 20);
        }
        b_str(o, "trailer\n<< /Size ");
        b_int(o, d->nobj + 1);
        b_str(o, " /Root 1 0 R /Info 3 0 R >>\nstartxref\n");
        b_uint(o, xref);
        b_str(o, "\n%%EOF\n");
        d->done = true;
    }
    if (d->out.oom)
        return false;
    *out = d->out.p;
    *len = d->out.n;
    return true;
}
