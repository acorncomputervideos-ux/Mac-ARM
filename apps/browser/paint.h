/*
 * Ninefold Navigator - boxes drawn straight into the page's pixels: round
 * corners with smooth edges, soft shadows and gradients (original code;
 * CSS Backgrounds and Borders and CSS Images say what they look like).
 * Whole numbers only.
 */
struct paint { uint32_t *px; int w, h; };       /* the pixels: each one's bytes are clearness, red, green, blue */

#define PAINT_ROW 4096
static uint32_t paint_row[PAINT_ROW];           /* a line of colours: how solid << 24 | rgb */
static uint32_t paint_ramp[256];                /* a gradient, from its start to its end */

static uint32_t paint_root(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v)
        bit >>= 2;
    for (; bit; bit >>= 2)
        if (v >= r + bit)
            v -= r + bit, r = (r >> 1) + bit;
        else
            r >>= 1;
    return r;
}

static void paint_dot(uint32_t *p, uint32_t rgb, int solid)     /* solid: of 255 */
{
    if (solid >= 255) {
        *p = (rgb >> 16 & 255) << 8 | (rgb >> 8 & 255) << 16 | (rgb & 255) << 24;
        return;
    }
    if (solid <= 0)
        return;
    uint32_t was = *p, k = (uint32_t)solid + (uint32_t)(solid >> 7), m = 256 - k;
    uint32_t r = ((was >> 8 & 255) * m + (rgb >> 16 & 255) * k) >> 8, g = ((was >> 16 & 255) * m + (rgb >> 8 & 255) * k) >> 8, b = ((was >> 24) * m + (rgb & 255) * k) >> 8;
    *p = r << 8 | g << 16 | b << 24;
}

/* Corners as large as the box has room for. */
static void paint_fit(const int16_t *from, int w, int h, int *r)
{
    int64_t part = 65536;
    w = w < 0 ? 0 : w, h = h < 0 ? 0 : h;
    for (int i = 0; i < 4; i++) {
        r[i] = from[i];
        int sum = from[i] + from[(i + 1) & 3], side = i & 1 ? h : w;
        if (sum > side && (int64_t)side * 65536 / sum < part)
            part = (int64_t)side * 65536 / sum;
    }
    for (int i = 0; i < 4 && part < 65536; i++)
        r[i] = (int)(r[i] * part / 65536);
}

/* How much of the pixel x, y of a box w by h with these corners is in it, of 255. */
static int paint_cover(const int *r, int w, int h, int x, int y)
{
    if (x < 0 || y < 0 || x >= w || y >= h)
        return 0;
    for (int i = 0; i < 4; i++) {
        bool right = i == 1 || i == 2, foot = i > 1;
        int dx = right ? x - (w - r[i]) : r[i] - 1 - x, dy = foot ? y - (h - r[i]) : r[i] - 1 - y;
        if (dx < 0 || dy < 0)
            continue;
        uint32_t ax = (uint32_t)(2 * dx + 1), ay = (uint32_t)(2 * dy + 1);
        int d = (int)paint_root((ax * ax + ay * ay) * 64), v = (r[i] * 16 + 8 - d) * 16;    /* sixteenths of a pixel */
        return v < 0 ? 0 : v > 255 ? 255 : v;
    }
    return 255;
}

/* The pixels at the two ends of a line that corners may touch. */
static void paint_ends(const int *r, int h, int y, int *left, int *right)
{
    *left = y < r[0] ? r[0] : 0;
    *right = y < r[1] ? r[1] : 0;
    if (y >= h - r[3] && r[3] > *left)
        *left = r[3];
    if (y >= h - r[2] && r[2] > *right)
        *right = r[2];
}

/* The sine of whole degrees, in 4096ths. */
static int paint_sine(int a)
{
    a = (a % 360 + 360) % 360;
    int sign = a > 180 ? -1 : 1, x = a % 180 * (180 - a % 180);
    return a % 180 ? sign * (int)((int64_t)4 * x * 4096 / (40500 - x)) : 0;
}

static void paint_gradient(const struct bw_box *b)      /* paint_ramp from its stops */
{
    for (int i = 0, k = 0; i < 256; i++) {
        int at = i * 1000 / 255;
        while (k + 1 < b->nstops && at >= b->stop[k + 1].at * 10)
            k++;
        int n = k + 1 < b->nstops ? k + 1 : k, a0 = b->stop[k].at * 10, a1 = b->stop[n].at * 10;
        int t = n == k || at <= a0 ? 0 : a1 > a0 ? (at - a0) * 256 / (a1 - a0) : 256;
        uint32_t c0 = b->stop[k].rgb, c1 = b->stop[n].rgb, c = (uint32_t)(b->stop[k].solid * (256 - t) + b->stop[n].solid * t) >> 8 << 24;
        for (int s = 0; s < 24; s += 8)
            c |= ((c0 >> s & 255) * (uint32_t)(256 - t) + (c1 >> s & 255) * (uint32_t)t) >> 8 << s;
        paint_ramp[i] = c;
    }
}

/* Fills the box at x, y: with a colour (b NULL), or the gradient of b. */
static void paint_fill(const struct paint *p, int x, int y, int w, int h, const int16_t *round, uint32_t rgb, int solid, const struct bw_box *b)
{
    int r[4], x0 = x < 0 ? -x : 0, x1 = x + w > p->w ? p->w - x : w, y0 = y < 0 ? -y : 0, y1 = y + h > p->h ? p->h - y : h;
    if (w <= 0 || h <= 0 || x0 >= x1 || y0 >= y1 || x1 - x0 > PAINT_ROW)
        return;
    paint_fit(round, w, h, r);
    int64_t sx = 0, sy = 0, at = 0;
    if (b) {
        paint_gradient(b);
        int sine = paint_sine(b->angle), cosine = paint_sine(b->angle + 90);
        int64_t len = ((int64_t)w * (sine < 0 ? -sine : sine) + (int64_t)h * (cosine < 0 ? -cosine : cosine)) / 4096;
        len = len < 1 ? 1 : len;
        sx = (int64_t)sine * 255 * 16 / len;    /* (65536ths of a step of the ramp for each pixel) */
        sy = -(int64_t)cosine * 255 * 16 / len;
        at = 128 * 65536 - sx * w / 2 - sy * h / 2;
    } else {
        for (int i = 0; i < x1 - x0; i++)
            paint_row[i] = (uint32_t)solid << 24 | rgb;
    }
    for (int j = y0; j < y1; j++) {
        uint32_t *to = p->px + (y + j) * p->w + x;
        int left, right;
        if (b && b->radial) {
            for (int i = x0; i < x1; i++) {     /* an ellipse whose edge goes through the corners */
                int64_t dx = (int64_t)(2 * i + 1 - w) * 23170 / w, dy = (int64_t)(2 * j + 1 - h) * 23170 / h;
                uint32_t d = paint_root((uint32_t)(dx * dx + dy * dy)) * 255 / 32768;
                paint_row[i - x0] = paint_ramp[d > 255 ? 255 : d];
            }
        } else if (b) {
            int64_t t = at + sy * j + sx * x0;
            for (int i = x0; i < x1; i++, t += sx) {
                int k = (int)(t >> 16);
                paint_row[i - x0] = paint_ramp[k < 0 ? 0 : k > 255 ? 255 : k];
            }
        }
        paint_ends(r, h, j, &left, &right);
        for (int i = x0; i < x1; i++) {
            uint32_t c = paint_row[i - x0];
            int a = (int)(c >> 24);
            if (i < left || i >= w - right)
                a = a * paint_cover(r, w, h, i, j) / 255;
            paint_dot(&to[i], c, a);
        }
    }
}

/* A line round it, just inside. */
static void paint_frame(const struct paint *p, int x, int y, int w, int h, const int16_t *round, int thick, uint32_t rgb)
{
    int r[4], in[4], iw = w - 2 * thick, ih = h - 2 * thick;
    if (w <= 0 || h <= 0 || thick <= 0)
        return;
    paint_fit(round, w, h, r);
    for (int i = 0; i < 4; i++)
        in[i] = r[i] > thick ? r[i] - thick : 0;
    for (int j = y < 0 ? -y : 0; j < h && y + j < p->h; j++) {
        int left, right;
        paint_ends(r, h, j, &left, &right);
        left = left > thick ? left : thick;
        right = right > thick ? right : thick;
        if (j < thick || j >= h - thick || left + right >= w)
            left = w, right = 0;
        for (int i = 0; i < w; i++) {
            if (i == left && i < w - right)
                i = w - right;
            if (x + i < 0 || x + i >= p->w)
                continue;
            int a = paint_cover(r, w, h, i, j) - (iw > 0 && ih > 0 ? paint_cover(in, iw, ih, i - thick, j - thick) : 0);
            if (a > 0)
                paint_dot(p->px + (y + j) * p->w + x + i, rgb, a);
        }
    }
}

/* Its shadow: round about it, not under it. */
static void paint_shadow(const struct paint *p, int x, int y, int w, int h, const struct bw_box *b)
{
    int r[4], most = 0, sw = w + 2 * b->spread, sh = h + 2 * b->spread, sx = x + b->sx - b->spread, sy = y + b->sy - b->spread, soft = b->blur;
    if (sw <= 0 || sh <= 0 || !b->shade_solid)
        return;
    paint_fit(b->round, w, h, r);
    for (int i = 0; i < 4; i++)
        most = r[i] > most ? r[i] : most;
    int R = most + (most ? b->spread : 0) + soft / 2, half = sw < sh ? sw / 2 : sh / 2;
    R = (R < 0 ? 0 : R > half ? half : R) * 16;
    int y0 = sy - soft < 0 ? 0 : sy - soft, y1 = sy + sh + soft > p->h ? p->h : sy + sh + soft;
    int x0 = sx - soft < 0 ? 0 : sx - soft, x1 = sx + sw + soft > p->w ? p->w : sx + sw + soft;
    for (int j = y0; j < y1; j++) {
        int left = 0, right = 0;
        bool beside = j >= y && j < y + h;
        if (beside)
            paint_ends(r, h, j - y, &left, &right);
        int qy = 2 * (j - sy) + 1 - sh;
        qy = (qy < 0 ? -qy : qy) * 8 - sh * 8 + R;      /* sixteenths of a pixel */
        for (int i = x0; i < x1; i++) {
            int under = 0;
            if (beside && i >= x + left && i < x + w - right) {
                i = x + w - right - 1;          /* (nothing to see there) */
                continue;
            }
            if (beside && i >= x && i < x + w)
                under = paint_cover(r, w, h, i - x, j - y);
            int qx = 2 * (i - sx) + 1 - sw, d;
            qx = (qx < 0 ? -qx : qx) * 8 - sw * 8 + R;
            if (qx > 0 && qy > 0)
                d = (int)paint_root((uint32_t)(qx * qx + qy * qy)) - R;
            else
                d = (qx > qy ? qx : qy) - R;
            int t = soft ? 512 - d * 32 / soft : 512 - d * 64;  /* 0 to 1024 across twice the blur */
            if (t <= 0)
                continue;
            t = t > 1024 ? 1024 : t;
            int a = (int)((int64_t)t * t * (3072 - 2 * t) >> 20);      /* 0 to 1024, softly */
            a = a * b->shade_solid / 1024 * (255 - under) / 255;
            paint_dot(p->px + j * p->w + i, b->shade, a);
        }
    }
}

/* The corners of a picture's place, kept while it is drawn and put back round it. */
#define PAINT_CORNER 160
static uint32_t paint_kept[4][PAINT_CORNER * PAINT_CORNER];

static void paint_corners(const struct paint *p, int x, int y, int w, int h, const int16_t *round, bool back)
{
    int r[4];
    paint_fit(round, w, h, r);
    for (int i = 0; i < 4; i++) {
        bool right = i == 1 || i == 2, foot = i > 1;
        r[i] = r[i] > PAINT_CORNER ? PAINT_CORNER : r[i];
        for (int j = 0; j < r[i]; j++)
            for (int k = 0; k < r[i]; k++) {
                int px = right ? w - r[i] + k : k, py = foot ? h - r[i] + j : j;
                if (x + px < 0 || y + py < 0 || x + px >= p->w || y + py >= p->h)
                    continue;
                uint32_t *at = p->px + (y + py) * p->w + x + px, *kept = &paint_kept[i][j * PAINT_CORNER + k];
                if (!back) {
                    *kept = *at;
                    continue;
                }
                uint32_t c = *kept;
                paint_dot(at, (c >> 8 & 255) << 16 | (c >> 16 & 255) << 8 | c >> 24, 255 - paint_cover(r, w, h, px, py));
            }
    }
}

/* Where a picture nw by nh goes in a place w by h, and how large. */
static void paint_place(const struct bw_box *b, int w, int h, int nw, int nh, int *x, int *y, int *tw, int *th)
{
    int fit = b ? b->fit : BW_FIT_FILL;
    *x = *y = 0;
    *tw = w < 1 ? 1 : w;
    *th = h < 1 ? 1 : h;
    if (nw <= 0 || nh <= 0 || fit == BW_FIT_FILL)
        return;
    bool wide = (int64_t)nw * h > (int64_t)nh * w;      /* wider than the place is */
    if (fit == BW_FIT_COVER || fit == BW_FIT_INSIDE) {
        if (wide == (fit == BW_FIT_COVER))
            *tw = (int)(((int64_t)nw * h + nh / 2) / nh);
        else
            *th = (int)(((int64_t)nh * w + nw / 2) / nw);
    } else {
        *tw = nw;
        *th = nh;
        if (fit == BW_FIT_SIZE) {
            int pw = b->w_pct ? w * b->pw / 100 : b->pw, ph = b->h_pct ? h * b->ph / 100 : b->ph;
            *tw = pw ? pw : ph ? (int)((int64_t)nw * ph / nh) : nw;
            *th = ph ? ph : pw ? (int)((int64_t)nh * pw / nw) : nh;
        }
    }
    *tw = *tw < 1 ? 1 : *tw;
    *th = *th < 1 ? 1 : *th;
    if (b->px_pct || b->px || b->py_pct || b->py) {
        *x = b->px_pct ? (int)((int64_t)(w - *tw) * b->px / 10000) : b->px;
        *y = b->py_pct ? (int)((int64_t)(h - *th) * b->py / 10000) : b->py;
    } else {
        *x = (w - *tw) / 2, *y = (h - *th) / 2; /* object-fit: in the middle */
    }
}
