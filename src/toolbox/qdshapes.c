/*
 * QuickDraw shape rasterisation - original. Every shape becomes a native
 * region (struct nrgn); quickdraw.c then paints region ∩ clip.
 * Integer arithmetic only (the kernel is built without floating point).
 * A pixel belongs to a shape when its centre does.
 */
#include "toolbox/qdshapes.h"

static uint64_t isqrt(uint64_t n)
{
    uint64_t r = 0, bit = 1ull << 62;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= r + bit) {
            n -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

static int64_t floordiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

/* Horizontal extent of the ellipse inscribed in rect at row y, as
 * [*l, *r). Pixel x is inside when its centre is:
 *   (2x+1 - (left+right))^2 * H^2 + (2y+1 - (top+bottom))^2 * W^2 < W^2 * H^2
 * Returns false if the row misses the ellipse. */
static bool oval_row(const Rect *rc, int y, int *l, int *r)
{
    int64_t W = rc->right - rc->left, H = rc->bottom - rc->top;
    if (W <= 0 || H <= 0 || y < rc->top || y >= rc->bottom)
        return false;
    int64_t dy = 2 * (int64_t)y + 1 - (rc->top + rc->bottom);
    int64_t T = W * W * (H * H - dy * dy);            /* need X^2 * H^2 < T */
    if (T <= 0)
        return false;
    int64_t m = (int64_t)isqrt((uint64_t)T) / H;
    while ((m + 1) * (m + 1) * H * H < T)
        m++;
    while (m >= 0 && m * m * H * H >= T)
        m--;
    if (m < 0)
        return false;
    int64_t c = rc->left + rc->right;                 /* X = 2x+1-c, |X| <= m */
    int64_t x0 = -floordiv(-(c - 1 - m), 2), x1 = floordiv(c - 1 + m, 2) + 1;
    if (x0 >= x1)
        return false;
    *l = (int)x0;
    *r = (int)x1;
    return true;
}

void sh_rect(struct nrgn *out, const Rect *r)
{
    nr_rect(out, r->left, r->top, r->right, r->bottom);
}

void sh_oval(struct nrgn *out, const Rect *rc)
{
    nr_clear(out);
    for (int y = rc->top; y < rc->bottom; y++) {
        int l, r;
        if (oval_row(rc, y, &l, &r)) {
            nr_add_band(out, y, y + 1);
            nr_add_span(out, l, r);
        }
    }
    nr_finish(out);
}

void sh_roundrect(struct nrgn *out, const Rect *rc, int ow, int oh)
{
    int W = rc->right - rc->left, H = rc->bottom - rc->top;
    ow = MIN(ABS(ow), W);
    oh = MIN(ABS(oh), H);
    if (ow < 2 || oh < 2) {
        sh_rect(out, rc);
        return;
    }
    Rect top = { rc->top, rc->left, (int16_t)(rc->top + oh), (int16_t)(rc->left + ow) };
    Rect bot = { (int16_t)(rc->bottom - oh), rc->left, rc->bottom, (int16_t)(rc->left + ow) };
    nr_clear(out);
    for (int y = rc->top; y < rc->bottom; y++) {
        int l = rc->left, r, inset = 0;
        if (y < rc->top + oh / 2) {
            if (!oval_row(&top, y, &l, &r))
                continue;
            inset = l - rc->left;
        } else if (y >= rc->bottom - oh / 2) {
            if (!oval_row(&bot, y, &l, &r))
                continue;
            inset = l - rc->left;
        }
        nr_add_band(out, y, y + 1);
        nr_add_span(out, rc->left + inset, rc->right - inset);
    }
    nr_finish(out);
}

/* sin(d) * 16384 for d = 0..90 */
static const int16_t sin_tab[91] = {
    0, 286, 572, 857, 1143, 1428, 1713, 1997, 2280, 2563, 2845, 3126,
    3406, 3686, 3964, 4240, 4516, 4790, 5063, 5334, 5604, 5872, 6138, 6402,
    6664, 6924, 7182, 7438, 7692, 7943, 8192, 8438, 8682, 8923, 9162, 9397,
    9630, 9860, 10087, 10311, 10531, 10749, 10963, 11174, 11381, 11585, 11786, 11982,
    12176, 12365, 12551, 12733, 12911, 13085, 13255, 13421, 13583, 13741, 13894, 14044,
    14189, 14330, 14466, 14598, 14726, 14849, 14968, 15082, 15191, 15296, 15396, 15491,
    15582, 15668, 15749, 15826, 15897, 15964, 16026, 16083, 16135, 16182, 16225, 16262,
    16294, 16322, 16344, 16362, 16374, 16382, 16384,
};

static int isin(int d)
{
    d %= 360;
    if (d < 0) d += 360;
    if (d <= 90) return sin_tab[d];
    if (d <= 180) return sin_tab[180 - d];
    if (d <= 270) return -sin_tab[d - 180];
    return -sin_tab[360 - d];
}

/* QuickDraw angle a (0 = 12 o'clock, clockwise, measured on the
 * rectangle as if it were square) as a direction in square space. */
static void dir(int a, int64_t *x, int64_t *y)
{
    *x = isin(a);
    *y = -isin(a + 90);
}

void sh_arc(struct nrgn *out, const Rect *rc, int start, int arc, const Rect *hole)
{
    if (arc < 0) {
        start += arc;
        arc = -arc;
    }
    bool full = arc >= 360;
    int64_t sx, sy, ex, ey;
    dir(start, &sx, &sy);
    dir(start + arc, &ex, &ey);
    int64_t W = rc->right - rc->left, H = rc->bottom - rc->top;
    nr_clear(out);
    for (int y = rc->top; y < rc->bottom; y++) {
        int l, r, hl = 0, hr = 0;
        if (!oval_row(rc, y, &l, &r))
            continue;
        bool has_hole = hole && oval_row(hole, y, &hl, &hr);
        nr_add_band(out, y, y + 1);
        int runstart = 0;
        bool in = false;
        for (int x = l; x <= r; x++) {
            bool inside = x < r;
            if (inside && has_hole && x >= hl && x < hr)
                inside = false;
            if (inside && !full) {
                /* pixel centre in square space (scale x by H, y by W) */
                int64_t px = (2 * (int64_t)x + 1 - (rc->left + rc->right)) * H;
                int64_t py = (2 * (int64_t)y + 1 - (rc->top + rc->bottom)) * W;
                if (px == 0 && py == 0)
                    py = -1;            /* the exact centre goes with 12 o'clock */
                int64_t c1 = sx * py - sy * px;          /* > 0: clockwise from start */
                int64_t c2 = px * ey - py * ex;          /* > 0: before the end */
                /* on the start ray: in; on the end ray: out (the line
                 * through a ray also holds its opposite, told apart by the
                 * dot product) */
                bool after_start = c1 > 0 || (c1 == 0 && px * sx + py * sy >= 0);
                bool before_end = c2 > 0 || (c2 == 0 && px * ex + py * ey < 0);
                inside = arc <= 180 ? (after_start && before_end) : (after_start || before_end);
                if (arc == 0)
                    inside = false;
            }
            if (inside && !in)
                runstart = x;
            if (!inside && in)
                nr_add_span(out, runstart, x);
            in = inside;
        }
    }
    nr_finish(out);
}

/* Even-odd fill of a set of edges (closed polygon or any segments). */
void sh_edges(struct nrgn *out, const Point *a, const Point *b, int n)
{
    nr_clear(out);
    if (n <= 0)
        return;
    int top = 32767, bot = -32768;
    for (int i = 0; i < n; i++) {
        top = MIN(top, MIN(a[i].v, b[i].v));
        bot = MAX(bot, MAX(a[i].v, b[i].v));
    }
    int64_t *xs = qd_alloc(sizeof(int64_t) * (size_t)n);
    if (!xs) {
        out->oom = true;
        return;
    }
    for (int y = top; y < bot; y++) {
        int k = 0;
        int64_t yc = 2 * (int64_t)y + 1;                 /* doubled row centre */
        for (int i = 0; i < n; i++) {
            int64_t y0 = 2 * (int64_t)a[i].v, y1 = 2 * (int64_t)b[i].v;
            if ((y0 <= yc) == (y1 <= yc))
                continue;                                 /* does not cross this row */
            int64_t x0 = a[i].h, x1 = b[i].h;
            /* crossing x in 1/65536 pixel */
            xs[k++] = (x0 << 16) + ((x1 - x0) << 16) * (yc - y0) / (y1 - y0);
        }
        for (int i = 1; i < k; i++)                       /* insertion sort: few crossings */
            for (int j = i; j > 0 && xs[j - 1] > xs[j]; j--) {
                int64_t t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t;
            }
        if (k < 2)
            continue;
        nr_add_band(out, y, y + 1);
        for (int i = 0; i + 1 < k; i += 2) {
            /* pixel x is inside if x + 0.5 is in [xa, xb) */
            int64_t xa = xs[i] - 32768, xb = xs[i + 1] - 32768;
            int l = (int)((xa + 65535) >> 16), r = (int)((xb + 65535) >> 16);
            nr_add_span(out, l, r);
        }
    }
    qd_free(xs);
    nr_finish(out);
}

/* The pen (pw x ph) swept along the line from p0 to p1, endpoints included. */
void sh_line(struct nrgn *out, Point p0, Point p1, int pw, int ph)
{
    nr_clear(out);
    if (pw <= 0 || ph <= 0)
        return;
    int x0 = p0.h, y0 = p0.v, x1 = p1.h, y1 = p1.v;
    int top = MIN(y0, y1), rows = ABS(y1 - y0) + ph;
    int *mn = qd_alloc(sizeof(int) * 2 * (size_t)rows);
    if (!mn) {
        out->oom = true;
        return;
    }
    int *mx = mn + rows;
    for (int i = 0; i < rows; i++) {
        mn[i] = 32767;
        mx[i] = -32768;
    }
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, x = x0, y = y0;
    for (;;) {
        for (int k = 0; k < ph; k++) {
            int i = y - top + k;
            mn[i] = MIN(mn[i], x);
            mx[i] = MAX(mx[i], x + pw);
        }
        if (x == x1 && y == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
    for (int i = 0; i < rows; i++)
        if (mn[i] < mx[i]) {
            nr_add_band(out, top + i, top + i + 1);
            nr_add_span(out, mn[i], mx[i]);
        }
    qd_free(mn);
    nr_finish(out);
}
