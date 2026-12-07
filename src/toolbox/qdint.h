#pragma once
/* QuickDraw internals shared by region.c, quickdraw.c and the tests. */
#include "toolbox/quickdraw.h"

/* A region as native bands: rows [top, bot) that all have the same spans
 * [l, r). Canonical form: bands sorted and non-empty, spans sorted, merged
 * and non-empty, no two adjacent bands with identical spans. */
struct nspan { int16_t l, r; };
struct nband { int16_t top, bot; int first, n; };
struct nrgn {
    int nb, ns, cb, cs;
    struct nband *b;
    struct nspan *s;
    Rect bbox;
    bool oom;                    /* an allocation failed: result is incomplete */
};

enum nr_op { NR_SECT, NR_UNION, NR_DIFF, NR_XOR };

void nr_init(struct nrgn *r);
void nr_free(struct nrgn *r);
void nr_clear(struct nrgn *r);
void nr_rect(struct nrgn *r, int l, int t, int rt, int b);
bool nr_copy(struct nrgn *dst, const struct nrgn *src);
void nr_op(const struct nrgn *a, const struct nrgn *b, enum nr_op op, struct nrgn *out);
void nr_offset(struct nrgn *r, int dh, int dv);
void nr_inset(struct nrgn *r, int dh, int dv);
bool nr_contains(const struct nrgn *r, int x, int y);
bool nr_empty(const struct nrgn *r);
/* Building: bands in increasing y, spans in increasing x; nr_finish
 * merges and canonicalises. */
void nr_add_band(struct nrgn *r, int top, int bot);
void nr_add_span(struct nrgn *r, int l, int rt);
void nr_finish(struct nrgn *r);

void nr_from_handle(struct nrgn *r, RgnHandle h);
void nr_to_handle(const struct nrgn *r, RgnHandle h);

/* Scanline cursor over a region, for y increasing. */
struct nr_cursor { const struct nrgn *r; int band; };
static inline void nr_cursor_init(struct nr_cursor *c, const struct nrgn *r) { c->r = r; c->band = 0; }
/* Spans covering row y (n == 0 if none). */
const struct nspan *nr_row(struct nr_cursor *c, int y, int *n);

/* Guest Rect/Point access */
static inline void rd_rect(uint32_t a, Rect *r)
{
    r->top = (int16_t)rd16(a); r->left = (int16_t)rd16(a + 2);
    r->bottom = (int16_t)rd16(a + 4); r->right = (int16_t)rd16(a + 6);
}
static inline void wr_rect(uint32_t a, const Rect *r)
{
    wr16(a, (uint16_t)r->top); wr16(a + 2, (uint16_t)r->left);
    wr16(a + 4, (uint16_t)r->bottom); wr16(a + 6, (uint16_t)r->right);
}

void *qd_alloc(size_t n);        /* native scratch memory (kernel heap) */
void  qd_free(void *p);
