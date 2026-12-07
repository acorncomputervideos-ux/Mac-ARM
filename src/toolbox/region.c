/*
 * QuickDraw regions - original implementation.
 *
 * Guest format (a region handle):
 *   rgnSize (2)  total bytes (32767 if larger)
 *   rgnBBox (8)  top, left, bottom, right
 * and, unless the region is a rectangle (rgnSize = 10), Ninefold's own
 * band data (Apple never documented theirs):
 *   repeated { top (2), bottom (2), n (2), n x { left (2), right (2) } }
 *   then 0x7FFF.
 * Region arithmetic runs on native band lists (struct nrgn, qdint.h).
 */
#include "toolbox/qdint.h"
#include "kprintf.h"
#include "heap.h"

void *qd_alloc(size_t n) { return kmalloc(n); }
void qd_free(void *p) { kfree(p); }

#define RGN_END 0x7fff

void nr_init(struct nrgn *r) { memset(r, 0, sizeof *r); }

void nr_free(struct nrgn *r)
{
    qd_free(r->b);
    qd_free(r->s);
    nr_init(r);
}

void nr_clear(struct nrgn *r)
{
    r->nb = r->ns = 0;
    r->oom = false;
    r->bbox = (Rect){ 0, 0, 0, 0 };
}

static bool grow(void **p, int *cap, int need, size_t elem)
{
    if (need <= *cap)
        return true;
    int nc = *cap ? *cap * 2 : 16;
    while (nc < need)
        nc *= 2;
    void *n = qd_alloc((size_t)nc * elem);
    if (!n)
        return false;
    if (*p) {
        memcpy(n, *p, (size_t)*cap * elem);
        qd_free(*p);
    }
    *p = n;
    *cap = nc;
    return true;
}

void nr_add_band(struct nrgn *r, int top, int bot)
{
    if (!grow((void **)&r->b, &r->cb, r->nb + 1, sizeof *r->b)) {
        r->oom = true;
        return;
    }
    r->b[r->nb++] = (struct nband){ (int16_t)top, (int16_t)bot, r->ns, 0 };
}

void nr_add_span(struct nrgn *r, int l, int rt)
{
    if (l >= rt || !r->nb)
        return;
    struct nband *b = &r->b[r->nb - 1];
    if (b->n && r->s[r->ns - 1].r >= l) {           /* touches the previous span: merge */
        if (rt > r->s[r->ns - 1].r)
            r->s[r->ns - 1].r = (int16_t)rt;
        return;
    }
    if (!grow((void **)&r->s, &r->cs, r->ns + 1, sizeof *r->s)) {
        r->oom = true;
        return;
    }
    r->s[r->ns++] = (struct nspan){ (int16_t)l, (int16_t)rt };
    b->n++;
}

static bool same_spans(const struct nrgn *r, const struct nband *a, const struct nband *b)
{
    if (a->n != b->n)
        return false;
    for (int i = 0; i < a->n; i++)
        if (r->s[a->first + i].l != r->s[b->first + i].l || r->s[a->first + i].r != r->s[b->first + i].r)
            return false;
    return true;
}

/* Drop empty bands, merge equal neighbours, compute the bounding box. */
void nr_finish(struct nrgn *r)
{
    int out = 0, sout = 0;
    for (int i = 0; i < r->nb; i++) {
        struct nband b = r->b[i];
        if (!b.n || b.top >= b.bot)
            continue;
        /* compact spans */
        if (sout != b.first)
            memmove(&r->s[sout], &r->s[b.first], (size_t)b.n * sizeof *r->s);
        b.first = sout;
        if (out && r->b[out - 1].bot == b.top && same_spans(r, &r->b[out - 1], &b)) {
            r->b[out - 1].bot = b.bot;              /* spans not kept */
            continue;
        }
        sout += b.n;
        r->b[out++] = b;
    }
    r->nb = out;
    r->ns = sout;
    if (!out) {
        r->bbox = (Rect){ 0, 0, 0, 0 };
        return;
    }
    int l = 32767, rt = -32768;
    for (int i = 0; i < out; i++) {
        l = MIN(l, r->s[r->b[i].first].l);
        rt = MAX(rt, r->s[r->b[i].first + r->b[i].n - 1].r);
    }
    r->bbox = (Rect){ r->b[0].top, (int16_t)l, r->b[out - 1].bot, (int16_t)rt };
}

void nr_rect(struct nrgn *r, int l, int t, int rt, int b)
{
    nr_clear(r);
    if (l < rt && t < b) {
        nr_add_band(r, t, b);
        nr_add_span(r, l, rt);
    }
    nr_finish(r);
}

bool nr_copy(struct nrgn *dst, const struct nrgn *src)
{
    nr_clear(dst);
    if (!grow((void **)&dst->b, &dst->cb, src->nb, sizeof *dst->b) ||
        !grow((void **)&dst->s, &dst->cs, src->ns, sizeof *dst->s)) {
        dst->oom = true;
        return false;
    }
    if (src->nb)
        memcpy(dst->b, src->b, (size_t)src->nb * sizeof *src->b);
    if (src->ns)
        memcpy(dst->s, src->s, (size_t)src->ns * sizeof *src->s);
    dst->nb = src->nb;
    dst->ns = src->ns;
    dst->bbox = src->bbox;
    return true;
}

bool nr_empty(const struct nrgn *r) { return r->nb == 0; }

const struct nspan *nr_row(struct nr_cursor *c, int y, int *n)
{
    const struct nrgn *r = c->r;
    if (c->band > 0 && y < r->b[c->band - 1].bot)
        c->band = 0;                                /* went backwards: restart */
    while (c->band < r->nb && r->b[c->band].bot <= y)
        c->band++;
    if (c->band < r->nb && r->b[c->band].top <= y) {
        *n = r->b[c->band].n;
        return &r->s[r->b[c->band].first];
    }
    *n = 0;
    return NULL;
}

bool nr_contains(const struct nrgn *r, int x, int y)
{
    for (int i = 0; i < r->nb; i++) {
        const struct nband *b = &r->b[i];
        if (y < b->top)
            return false;
        if (y >= b->bot)
            continue;
        for (int j = 0; j < b->n; j++)
            if (x >= r->s[b->first + j].l && x < r->s[b->first + j].r)
                return true;
        return false;
    }
    return false;
}

/* ---- set operations ---- */
static bool apply(enum nr_op op, bool a, bool b)
{
    switch (op) {
    case NR_SECT:  return a && b;
    case NR_UNION: return a || b;
    case NR_DIFF:  return a && !b;
    default:       return a != b;
    }
}

static void combine_row(struct nrgn *out, const struct nspan *a, int na, const struct nspan *b, int nb,
                        enum nr_op op)
{
    int i = 0, j = 0;
    bool ina = false, inb = false;
    int start = 0;
    bool in = false;
    while (i < 2 * na || j < 2 * nb) {
        int xa = i < 2 * na ? (i & 1 ? a[i >> 1].r : a[i >> 1].l) : 32767 + 1;
        int xb = j < 2 * nb ? (j & 1 ? b[j >> 1].r : b[j >> 1].l) : 32767 + 1;
        int x = MIN(xa, xb);
        if (xa == x) { ina = !(i & 1); i++; }
        if (xb == x) { inb = !(j & 1); j++; }
        bool now = apply(op, ina, inb);
        if (now && !in)
            start = x;
        else if (!now && in)
            nr_add_span(out, start, x);
        in = now;
    }
}

static int band_at(const struct nrgn *r, int *k, int y)
{
    while (*k < r->nb && r->b[*k].bot <= y)
        (*k)++;
    return *k < r->nb && r->b[*k].top <= y ? *k : -1;
}

static inline int edge(const struct nrgn *r, int i)
{
    return i < 2 * r->nb ? (i & 1 ? r->b[i >> 1].bot : r->b[i >> 1].top) : 32768;
}

void nr_op(const struct nrgn *a, const struct nrgn *b, enum nr_op op, struct nrgn *out)
{
    struct nrgn res;
    nr_init(&res);
    /* Walk the band edges of both regions in order (each list is sorted);
     * between two consecutive edges neither region changes. */
    int ia = 0, ib = 0, ka = 0, kb = 0, y = 0;
    bool have = false;
    for (;;) {
        int ea = edge(a, ia), eb = edge(b, ib), next = MIN(ea, eb);
        if (next == 32768)
            break;
        if (ea == next) ia++;
        if (eb == next) ib++;
        if (have && next > y) {
            int ba = band_at(a, &ka, y), bb = band_at(b, &kb, y);
            int na = ba >= 0 ? a->b[ba].n : 0, nbb = bb >= 0 ? b->b[bb].n : 0;
            if (na || nbb) {
                nr_add_band(&res, y, next);
                combine_row(&res, na ? &a->s[a->b[ba].first] : NULL, na,
                            nbb ? &b->s[b->b[bb].first] : NULL, nbb, op);
            }
        }
        y = next;
        have = true;
    }
    nr_finish(&res);
    bool oom = res.oom || a->oom || b->oom;
    nr_free(out);
    *out = res;
    out->oom = oom;
}

void nr_offset(struct nrgn *r, int dh, int dv)
{
    for (int i = 0; i < r->nb; i++) {
        r->b[i].top = (int16_t)(r->b[i].top + dv);
        r->b[i].bot = (int16_t)(r->b[i].bot + dv);
    }
    for (int i = 0; i < r->ns; i++) {
        r->s[i].l = (int16_t)(r->s[i].l + dh);
        r->s[i].r = (int16_t)(r->s[i].r + dh);
    }
    if (r->nb) {
        r->bbox.left = (int16_t)(r->bbox.left + dh); r->bbox.right = (int16_t)(r->bbox.right + dh);
        r->bbox.top = (int16_t)(r->bbox.top + dv); r->bbox.bottom = (int16_t)(r->bbox.bottom + dv);
    }
}

/* InsetRgn: shrink (positive) or grow (negative) by dh on the left and
 * right and dv at the top and bottom. Box erosion/dilation is separable:
 * horizontally per span, vertically one row at a time. */
void nr_inset(struct nrgn *r, int dh, int dv)
{
    if (dh) {
        struct nrgn h;
        nr_init(&h);
        for (int i = 0; i < r->nb; i++) {
            nr_add_band(&h, r->b[i].top, r->b[i].bot);
            for (int j = 0; j < r->b[i].n; j++) {
                struct nspan s = r->s[r->b[i].first + j];
                nr_add_span(&h, s.l + dh, s.r - dh);      /* growing: touching spans merge */
            }
        }
        nr_finish(&h);
        nr_free(r);
        *r = h;
    }
    for (int k = 0; k < ABS(dv) && r->nb; k++) {
        struct nrgn up, down, t;
        nr_init(&up); nr_init(&down); nr_init(&t);
        nr_copy(&up, r); nr_offset(&up, 0, -1);
        nr_copy(&down, r); nr_offset(&down, 0, 1);
        enum nr_op op = dv > 0 ? NR_SECT : NR_UNION;
        nr_op(r, &up, op, &t);
        nr_op(&t, &down, op, r);
        nr_free(&up); nr_free(&down); nr_free(&t);
    }
}

/* ---- guest handles ---- */
void nr_from_handle(struct nrgn *r, RgnHandle h)
{
    nr_clear(r);
    uint32_t p = h ? deref(h) : 0;
    if (!p)
        return;
    Size len = GetHandleSize(h);
    Rect bb;
    rd_rect(p + 2, &bb);
    if (len <= 10 || rd16(p) == 10) {
        nr_rect(r, bb.left, bb.top, bb.right, bb.bottom);
        return;
    }
    uint32_t q = p + 10, end = p + (uint32_t)len;
    while (q + 2 <= end && rd16(q) != RGN_END && q + 6 <= end) {
        int top = (int16_t)rd16(q), bot = (int16_t)rd16(q + 2), n = rd16(q + 4);
        q += 6;
        nr_add_band(r, top, bot);
        for (int i = 0; i < n && q + 4 <= end; i++, q += 4)
            nr_add_span(r, (int16_t)rd16(q), (int16_t)rd16(q + 2));
    }
    nr_finish(r);
}

void nr_to_handle(const struct nrgn *r, RgnHandle h)
{
    if (!h)
        return;
    bool rect = r->nb == 0 || (r->nb == 1 && r->b[0].n == 1);
    uint32_t size = rect ? 10 : 10 + 6u * (uint32_t)r->nb + 4u * (uint32_t)r->ns + 2;
    SetHandleSize(h, (Size)size);
    if (MemError())
        return;
    uint32_t p = deref(h);
    wr16(p, (uint16_t)(size > 32767 ? 32767 : size));
    wr_rect(p + 2, &r->bbox);
    if (rect)
        return;
    uint32_t q = p + 10;
    for (int i = 0; i < r->nb; i++) {
        wr16(q, (uint16_t)r->b[i].top);
        wr16(q + 2, (uint16_t)r->b[i].bot);
        wr16(q + 4, (uint16_t)r->b[i].n);
        q += 6;
        for (int j = 0; j < r->b[i].n; j++, q += 4) {
            wr16(q, (uint16_t)r->s[r->b[i].first + j].l);
            wr16(q + 2, (uint16_t)r->s[r->b[i].first + j].r);
        }
    }
    wr16(q, RGN_END);
}

/* ---- the region API ---- */
RgnHandle NewRgn(void)
{
    Handle h = NewHandleClear(10);
    if (h)
        wr16(deref(h), 10);
    return h;
}

void DisposeRgn(RgnHandle r) { if (r) DisposeHandle(r); }

void CopyRgn(RgnHandle src, RgnHandle dst)
{
    if (src == dst || !src || !dst)
        return;
    Size n = GetHandleSize(src);
    SetHandleSize(dst, n);
    if (!MemError())
        memmove(G(deref(dst)), G(deref(src)), (size_t)n);
}

void SetEmptyRgn(RgnHandle r)
{
    SetHandleSize(r, 10);
    if (!MemError())
        memset(G(deref(r)), 0, 10), wr16(deref(r), 10);
}

void SetRectRgn(RgnHandle r, int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    if (left >= right || top >= bottom) {
        SetEmptyRgn(r);
        return;
    }
    SetHandleSize(r, 10);
    if (MemError())
        return;
    Rect b = { top, left, bottom, right };
    wr16(deref(r), 10);
    wr_rect(deref(r) + 2, &b);
}

void RectRgn(RgnHandle r, const Rect *rc) { SetRectRgn(r, rc->left, rc->top, rc->right, rc->bottom); }

static void unary(RgnHandle h, void (*fn)(struct nrgn *, int, int), int a, int b)
{
    struct nrgn r;
    nr_init(&r);
    nr_from_handle(&r, h);
    fn(&r, a, b);
    nr_to_handle(&r, h);
    nr_free(&r);
}

void OffsetRgn(RgnHandle r, int16_t dh, int16_t dv)
{
    if (!r || !deref(r))
        return;
    if (GetHandleSize(r) <= 10 || rd16(deref(r)) == 10) {   /* fast path for rectangles */
        Rect b;
        rd_rect(deref(r) + 2, &b);
        if (b.top < b.bottom) {
            b.top = (int16_t)(b.top + dv); b.bottom = (int16_t)(b.bottom + dv);
            b.left = (int16_t)(b.left + dh); b.right = (int16_t)(b.right + dh);
            wr_rect(deref(r) + 2, &b);
        }
        return;
    }
    unary(r, nr_offset, dh, dv);
}

void InsetRgn(RgnHandle r, int16_t dh, int16_t dv) { unary(r, nr_inset, dh, dv); }

static void binary(RgnHandle a, RgnHandle b, RgnHandle dst, enum nr_op op)
{
    struct nrgn x, y, z;
    nr_init(&x); nr_init(&y); nr_init(&z);
    nr_from_handle(&x, a);
    nr_from_handle(&y, b);
    nr_op(&x, &y, op, &z);
    nr_to_handle(&z, dst);
    nr_free(&x); nr_free(&y); nr_free(&z);
}

void SectRgn(RgnHandle a, RgnHandle b, RgnHandle d)  { binary(a, b, d, NR_SECT); }
void UnionRgn(RgnHandle a, RgnHandle b, RgnHandle d) { binary(a, b, d, NR_UNION); }
void DiffRgn(RgnHandle a, RgnHandle b, RgnHandle d)  { binary(a, b, d, NR_DIFF); }
void XorRgn(RgnHandle a, RgnHandle b, RgnHandle d)   { binary(a, b, d, NR_XOR); }

bool PtInRgn(Point p, RgnHandle h)
{
    struct nrgn r;
    nr_init(&r);
    nr_from_handle(&r, h);
    bool in = nr_contains(&r, p.h, p.v);
    nr_free(&r);
    return in;
}

bool RectInRgn(const Rect *rc, RgnHandle h)
{
    struct nrgn r, t, s;
    nr_init(&r); nr_init(&t); nr_init(&s);
    nr_from_handle(&r, h);
    nr_rect(&t, rc->left, rc->top, rc->right, rc->bottom);
    nr_op(&r, &t, NR_SECT, &s);
    bool any = !nr_empty(&s);
    nr_free(&r); nr_free(&t); nr_free(&s);
    return any;
}

bool EqualRgn(RgnHandle a, RgnHandle b)
{
    struct nrgn x, y;
    nr_init(&x); nr_init(&y);
    nr_from_handle(&x, a);
    nr_from_handle(&y, b);
    bool eq = x.nb == y.nb && x.ns == y.ns;
    for (int i = 0; eq && i < x.nb; i++)
        eq = x.b[i].top == y.b[i].top && x.b[i].bot == y.b[i].bot && x.b[i].n == y.b[i].n;
    for (int i = 0; eq && i < x.ns; i++)
        eq = x.s[i].l == y.s[i].l && x.s[i].r == y.s[i].r;
    nr_free(&x); nr_free(&y);
    return eq;
}

bool EmptyRgn(RgnHandle h)
{
    Rect b;
    if (!h || !deref(h))
        return true;
    rd_rect(deref(h) + 2, &b);
    return b.top >= b.bottom || b.left >= b.right;
}

void GetRegionBounds(RgnHandle h, Rect *bounds)
{
    if (h && deref(h))
        rd_rect(deref(h) + 2, bounds);
    else
        *bounds = (Rect){ 0, 0, 0, 0 };
}

/* Call fn for each rectangle of the region (bands x spans, top to bottom). */
void qd_rgn_rects(RgnHandle h, void (*fn)(const Rect *r, void *ctx), void *ctx)
{
    struct nrgn r;
    nr_init(&r);
    nr_from_handle(&r, h);
    for (int i = 0; i < r.nb; i++)
        for (int k = 0; k < r.b[i].n; k++) {
            const struct nspan *s = &r.s[r.b[i].first + k];
            Rect x = { r.b[i].top, s->l, r.b[i].bot, s->r };
            fn(&x, ctx);
        }
    nr_free(&r);
}
