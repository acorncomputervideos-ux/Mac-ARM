#pragma once
/*
 * How billiard balls behave (original; docs/NATIVE.md): the table, the balls
 * on it, and what happens when one is struck. Whole numbers only, and the
 * same shot always ends the same way. Corner Pocket, Green Baize and the
 * players inside them all use it.
 *
 * Lengths are 1/65536 mm; speeds are that per step, STEPS steps to a second.
 * x runs along the table, y across it, z up from it (a right-handed set).
 * A ball's turning is kept as the speed of its skin: (sx, sy) is the speed
 * it would roll at, so it rolls when that equals (vx, vy), and slides, with
 * screw or follow, when not; sz is side, positive anticlockwise from above.
 */
enum { MM = 65536, STEPS = 240, BALLS = 22, FULL = 1 << 24 };          /* FULL: a whole turn */
#define MMS(v) ((int32_t)((int64_t)(v) * MM / STEPS))                  /* mm a second */
#define MMSS(a) ((int32_t)((int64_t)(a) * MM / (STEPS * STEPS)))       /* mm a second, a second */

/* ---- sums ---- */
static int64_t q_abs(int64_t v) { return v < 0 ? -v : v; }
static int64_t q_root(uint64_t v)
{
    if (!v)
        return 0;
    uint64_t x = 1ull << ((65 - __builtin_clzll(v)) / 2);
    for (;;) {
        uint64_t y = (x + v / x) / 2;
        if (y >= x)
            return (int64_t)x;
        x = y;
    }
}
static int64_t q_len(int64_t x, int64_t y) { return q_root((uint64_t)(x * x + y * y)); }
static int32_t q_sin(int32_t a)         /* of 1 << 30; a: FULL to a turn */
{
    a &= FULL - 1;
    int neg = a >= FULL / 2;
    a &= FULL / 2 - 1;
    if (a > FULL / 4)
        a = FULL / 2 - a;
    int64_t x = (int64_t)a * 1686629713 >> 22, xx = x * x >> 30, t = x;        /* a in radians, of 1 << 30 */
    int64_t s = x;
    for (int k = 1; k < 7; k++) {
        t = -(t * xx >> 30) / ((2 * k) * (2 * k + 1));
        s += t;
    }
    return (int32_t)(neg ? -s : s);
}
static int32_t q_cos(int32_t a) { return q_sin(a + FULL / 4); }
static int32_t q_angle(int64_t y, int64_t x)    /* the direction of (x, y), found by halves */
{
    if (!x && !y)
        return 0;
    while (q_abs(x) >= 1ll << 31 || q_abs(y) >= 1ll << 31)
        x /= 2, y /= 2;
    int32_t a = y >= 0 ? (x >= 0 ? 0 : FULL / 4) : (x < 0 ? FULL / 2 : FULL / 4 * 3);
    for (int32_t b = FULL / 8; b; b /= 2)       /* is it further round than a + b? */
        if (((int64_t)q_cos(a + b) >> 1) * y - ((int64_t)q_sin(a + b) >> 1) * x >= 0)
            a += b;
    return a;
}
static uint32_t q_seed = 12345;
static int q_rand(int n)
{
    q_seed ^= q_seed << 13, q_seed ^= q_seed >> 17, q_seed ^= q_seed << 5;
    return (int)(q_seed % (uint32_t)n);
}
static int q_bell(int n)                /* -n to n, mostly near 0 */
{
    return n ? (q_rand(2 * n + 1) + q_rand(2 * n + 1) + q_rand(2 * n + 1)) / 3 - n : 0;
}

/* ---- the table ---- */
struct pocket { int32_t x, y, r; };     /* a ball whose middle is nearer than r drops */
struct nose { int32_t from, to, at; int8_t along, side; };     /* a straight cushion: along x (0) or y (1); side: which way is out */
struct jaw { int32_t x, y; };           /* the round end of one */
struct table {
    int32_t w, h, r, jr;                /* the bed between the cushions, a ball's and a jaw's radius */
    int32_t corner, middle;             /* where a cushion ends: from the corner, from the middle of the side */
    int32_t roll;                       /* how the cloth slows a rolling ball */
    struct pocket pocket[6];            /* 0 1 2: y = h, x going up; 3 4 5: y = 0 */
    struct nose nose[6];
    struct jaw jaw[12];
};
static struct table tb;

static void table_make(int w, int h, int ball2, int jr, int mouth, int side_mouth, int drop, int roll)        /* mm; ball2: half mms across */
{
    memset(&tb, 0, sizeof tb);
    tb.w = w * MM, tb.h = h * MM, tb.r = ball2 * MM / 4, tb.jr = jr * MM, tb.roll = MMSS(roll);
    /* corner jaws: circles of radius jr at (corner, -jr) and (-jr, corner), `mouth` apart */
    tb.corner = (int32_t)((int64_t)(mouth + 2 * jr) * MM * 46341 / 65536) - tb.jr;
    tb.middle = side_mouth * MM / 2 + tb.jr;
    int32_t in = drop * MM * 3 / 8;
    for (int i = 0; i < 6; i++) {
        struct pocket *p = &tb.pocket[i];
        int far = i < 3, col = i % 3;
        if (col == 1)
            *p = (struct pocket){ tb.w / 2, far ? tb.h + drop * MM : -drop * MM, drop * MM };
        else
            *p = (struct pocket){ col ? tb.w + in : -in, far ? tb.h + in : -in, drop * MM };
    }
    int n = 0, j = 0;
    for (int far = 0; far < 2; far++)
        for (int k = 0; k < 2; k++) {
            int32_t a = k ? tb.w / 2 + tb.middle : tb.corner, b = k ? tb.w - tb.corner : tb.w / 2 - tb.middle, y = far ? tb.h : 0, jy = far ? tb.h + tb.jr : -tb.jr;
            tb.nose[n++] = (struct nose){ a, b, y, 0, (int8_t)(far ? 1 : -1) };
            tb.jaw[j++] = (struct jaw){ a, jy };
            tb.jaw[j++] = (struct jaw){ b, jy };
        }
    for (int far = 0; far < 2; far++) {
        int32_t x = far ? tb.w : 0, jx = far ? tb.w + tb.jr : -tb.jr;
        tb.nose[n++] = (struct nose){ tb.corner, tb.h - tb.corner, x, 1, (int8_t)(far ? 1 : -1) };
        tb.jaw[j++] = (struct jaw){ jx, tb.corner };
        tb.jaw[j++] = (struct jaw){ jx, tb.h - tb.corner };
    }
}

/* ---- the balls ---- */
struct ball { int32_t x, y, vx, vy, sx, sy, sz; int8_t on, pocket; };  /* on: 1 on the table; pocket: where it went */
struct rack {
    struct ball b[BALLS];
    int n;                              /* balls in this game, 0 is the cue ball */
    /* what has happened since the stroke */
    int first;                          /* the first ball the cue ball met, or -1 */
    uint32_t down;                      /* a bit for each ball potted */
    int rails, after;                   /* cushions met; and after the first ball was */
    int steps;
};
enum { S_BALL = 1, S_RAIL, S_POCKET };
static void (*q_noise)(int what, int32_t speed);       /* for the sounds; only of the real shot */

static bool moving(const struct ball *b) { return b->on && (b->vx || b->vy || b->sx || b->sy); }
static bool still(const struct rack *k)
{
    for (int i = 0; i < k->n; i++)
        if (moving(&k->b[i]))
            return false;
    return true;
}

/* a: the direction. v: speed in mm a second. side, up: where the tip meets the
 * ball, of 256 for its radius: right of the middle, and above it. */
static void strike(struct rack *k, int32_t a, int v, int side, int up)
{
    struct ball *c = &k->b[0];
    int64_t s = MMS(v);
    c->vx = (int32_t)(s * q_cos(a) >> 30);
    c->vy = (int32_t)(s * q_sin(a) >> 30);
    c->sx = (int32_t)((int64_t)c->vx * up * 5 / 512);
    c->sy = (int32_t)((int64_t)c->vy * up * 5 / 512);
    c->sz = (int32_t)(s * side * 5 / 512);
    k->first = -1;
    k->down = 0;
    k->rails = k->after = k->steps = 0;
}

static void bounce(struct rack *k, int i, int64_t cx, int64_t cy)      /* off a cushion that lies towards (cx, cy), of 1 << 30 */
{
    struct ball *b = &k->b[i];
    int64_t vn = (b->vx * cx + b->vy * cy) >> 30, vt = (-b->vx * cy + b->vy * cx) >> 30;
    int64_t sn = (b->sx * cx + b->sy * cy) >> 30, st = (-b->sx * cy + b->sy * cx) >> 30;
    if (vn <= 0)
        return;
    int64_t give = 205 - MIN(vn * 45 / MMS(4000), 60), back = vn * give >> 8;   /* 0.8 of it slowly, less when hard */
    int64_t slip = vt + b->sz, grip = (vn + back) * 36 >> 8, f = slip * 2 / 7;
    f = MAX(-grip, MIN(grip, f));
    vt -= f;
    b->sz = (int32_t)(b->sz - f * 5 / 2);
    sn = sn * 40 >> 8;                  /* the rubber rubs most of the roll off */
    vn = -back;
    b->vx = (int32_t)((vn * cx - vt * cy) >> 30), b->vy = (int32_t)((vn * cy + vt * cx) >> 30);
    b->sx = (int32_t)((sn * cx - st * cy) >> 30), b->sy = (int32_t)((sn * cy + st * cx) >> 30);
    k->rails++;
    if (k->first >= 0)
        k->after++;
    if (q_noise)
        q_noise(S_RAIL, (int32_t)back);
}
static void knock(struct rack *k, int i, int j)
{
    struct ball *a = &k->b[i], *b = &k->b[j];
    int64_t dx = b->x - a->x, dy = b->y - a->y, d = MAX(q_len(dx, dy), 1);
    int64_t nx = (dx * (1ll << 30)) / d, ny = (dy * (1ll << 30)) / d;
    int64_t vn = ((int64_t)(a->vx - b->vx) * nx + (int64_t)(a->vy - b->vy) * ny) >> 30;
    if (vn <= 0)
        return;
    int64_t p = vn * 251 >> 8;          /* (1 + 0.96) / 2 */
    p = MAX(p, 1);
    a->vx -= (int32_t)(p * nx >> 30), a->vy -= (int32_t)(p * ny >> 30);
    b->vx += (int32_t)(p * nx >> 30), b->vy += (int32_t)(p * ny >> 30);
    if (k->first < 0 && (!i || !j))
        k->first = i + j;
    if (q_noise)
        q_noise(S_BALL, (int32_t)vn);
}

static void rub(struct ball *b)         /* a step's worth of cloth */
{
    enum { SLIDE = MMSS(1960), TWIST = MMSS(420) };
    int64_t ux = b->vx - b->sx, uy = b->vy - b->sy, u = q_len(ux, uy);
    if (u > SLIDE * 7 / 2) {
        int64_t fx = SLIDE * ux / u, fy = SLIDE * uy / u;
        b->vx -= (int32_t)fx, b->vy -= (int32_t)fy;
        b->sx += (int32_t)(fx * 5 / 2), b->sy += (int32_t)(fy * 5 / 2);
    } else {
        int64_t vx = b->vx - ux * 2 / 7, vy = b->vy - uy * 2 / 7, v = q_len(vx, vy);
        if (v <= tb.roll * 2)
            vx = vy = 0;
        else
            vx -= vx * tb.roll / v, vy -= vy * tb.roll / v;
        b->vx = b->sx = (int32_t)vx, b->vy = b->sy = (int32_t)vy;
    }
    b->sz = b->sz > TWIST ? b->sz - TWIST : b->sz < -TWIST ? b->sz + TWIST : 0;
}

/* When, of 65536 for this step, does a point at (dx, dy) going (vx, vy) come
 * within `reach` of the origin? -1: it doesn't. */
static int32_t meet(int64_t dx, int64_t dy, int64_t vx, int64_t vy, int64_t reach, int32_t left)
{
    int64_t most = reach + q_abs(vx) + q_abs(vy);
    if (q_abs(dx) > most || q_abs(dy) > most)
        return -1;
    int64_t b = dx * vx + dy * vy, a = vx * vx + vy * vy, rr = reach * reach;
    if (b >= 0 || !a)
        return -1;
    if (dx * dx + dy * dy <= rr)
        return 0;
    int64_t near = a >> 16 ? -b / (a >> 16) : left;    /* when it is nearest */
    int32_t hi = (int32_t)MIN(near, (int64_t)left), lo = 0;
    int64_t x = dx + (vx * hi >> 16), y = dy + (vy * hi >> 16);
    if (x * x + y * y > rr)
        return -1;
    while (hi - lo > 1) {
        int32_t t = (hi + lo) / 2;
        x = dx + (vx * t >> 16), y = dy + (vy * t >> 16);
        if (x * x + y * y > rr)
            lo = t;
        else
            hi = t;
    }
    return lo;
}

static void drops(struct rack *k, int i)
{
    struct ball *b = &k->b[i];
    enum { OUT = 40 * MM };
    if (b->x > 60 * MM && b->x < tb.w - 60 * MM && b->y > 0 && b->y < tb.h)
        return;
    int64_t best = INT64_MAX;
    int at = 0;
    for (int p = 0; p < 6; p++) {
        int64_t dx = b->x - tb.pocket[p].x, dy = b->y - tb.pocket[p].y, d = dx * dx + dy * dy - (int64_t)tb.pocket[p].r * tb.pocket[p].r;
        if (d < best)
            best = d, at = p;
    }
    if (best > 0 && b->x > -OUT && b->x < tb.w + OUT && b->y > -OUT && b->y < tb.h + OUT)
        return;
    if (q_noise)
        q_noise(S_POCKET, (int32_t)q_len(b->vx, b->vy));
    b->on = 0;
    b->pocket = (int8_t)at;
    k->down |= 1u << i;
    b->vx = b->vy = b->sx = b->sy = b->sz = 0;
}

static void step(struct rack *k)
{
    int32_t left = 65536;
    for (int turn = 0; left > 0 && turn < 300; turn++) {
        int32_t soon = left;
        int kind = 0, who = 0, with = 0;
        int64_t cx = 0, cy = 0;
        for (int i = 0; i < k->n; i++) {
            const struct ball *a = &k->b[i];
            if (!a->on)
                continue;
            bool go = a->vx || a->vy;
            for (int j = i + 1; j < k->n; j++) {
                const struct ball *b = &k->b[j];
                if (!b->on || (!go && !b->vx && !b->vy))
                    continue;
                int32_t t = meet(b->x - a->x, b->y - a->y, b->vx - a->vx, b->vy - a->vy, 2 * tb.r, left);
                if (t >= 0 && t < soon)
                    soon = t, kind = 1, who = i, with = j;
            }
            if (!go)
                continue;
            int64_t safe = tb.r + q_abs(a->vx) + q_abs(a->vy);
            if (a->x > safe && a->x < tb.w - safe && a->y > safe && a->y < tb.h - safe)
                continue;
            for (int c = 0; c < 6; c++) {
                const struct nose *s = &tb.nose[c];
                int64_t p = s->along ? a->x : a->y, q = s->along ? a->y : a->x, v = s->along ? a->vx : a->vy, vq = s->along ? a->vy : a->vx;
                int64_t gap = (s->at - p) * s->side - tb.r, out = v * s->side;
                if (out <= 0 || gap > out || gap < -tb.r)
                    continue;
                int32_t t = gap <= 0 ? 0 : (int32_t)((gap << 16) / out);
                q += vq * t >> 16;
                if (t < soon && q >= s->from && q <= s->to) {
                    soon = t, kind = 2, who = i;
                    cx = s->along ? s->side * (1ll << 30) : 0, cy = s->along ? 0 : s->side * (1ll << 30);
                }
            }
            for (int c = 0; c < 12; c++) {
                int64_t dx = a->x - tb.jaw[c].x, dy = a->y - tb.jaw[c].y;
                int32_t t = meet(dx, dy, a->vx, a->vy, tb.r + tb.jr, left);
                if (t >= 0 && t < soon) {
                    soon = t, kind = 2, who = i;
                    dx += (int64_t)a->vx * t >> 16, dy += (int64_t)a->vy * t >> 16;
                    int64_t d = MAX(q_len(dx, dy), 1);
                    cx = -(dx * (1ll << 30)) / d, cy = -(dy * (1ll << 30)) / d;
                }
            }
        }
        for (int i = 0; i < k->n; i++) {
            struct ball *a = &k->b[i];
            if (a->on)
                a->x += (int32_t)((int64_t)a->vx * soon >> 16), a->y += (int32_t)((int64_t)a->vy * soon >> 16);
        }
        left -= soon;
        if (kind == 1)
            knock(k, who, with);
        else if (kind == 2)
            bounce(k, who, cx, cy);
        else
            break;
    }
    for (int i = 0; i < k->n; i++) {
        struct ball *b = &k->b[i];
        if (!b->on || !(b->vx || b->vy || b->sx || b->sy || b->sz))
            continue;
        if (b->vx || b->vy)
            drops(k, i);
        if (b->on)
            rub(b);
    }
    k->steps++;
}
static void run(struct rack *k)         /* to the end: for players who think ahead */
{
    void (*keep)(int, int32_t) = q_noise;
    q_noise = 0;
    while (!still(k) && k->steps < STEPS * 30)
        step(k);
    q_noise = keep;
}

/* ---- room on the table ---- */
static bool room(const struct rack *k, int except, int32_t x, int32_t y)       /* for a ball to be put there */
{
    if (x < tb.r || y < tb.r || x > tb.w - tb.r || y > tb.h - tb.r)
        return false;
    for (int i = 0; i < k->n; i++) {
        int64_t dx = k->b[i].x - x, dy = k->b[i].y - y;
        if (i != except && k->b[i].on && dx * dx + dy * dy < 4ll * tb.r * tb.r + (int64_t)tb.r * MM / 8)
            return false;
    }
    return true;
}
/* Can a ball go straight from (x, y) to (tx, ty)? `a` and `b` don't count. */
static bool clear_way(const struct rack *k, int32_t x, int32_t y, int32_t tx, int32_t ty, int a, int b)
{
    int64_t dx = tx - x, dy = ty - y, d = q_len(dx, dy);
    if (d < MM)
        return true;
    int64_t nx = (dx * (1ll << 30)) / d, ny = (dy * (1ll << 30)) / d;
    for (int i = 0; i < k->n; i++) {
        if (!k->b[i].on || i == a || i == b)
            continue;
        int64_t ox = k->b[i].x - x, oy = k->b[i].y - y, on = (ox * nx + oy * ny) >> 30, off = (ox * ny - oy * nx) >> 30;
        if (on > -tb.r && on < d + tb.r && q_abs(off) < 2 * tb.r) {
            if (on >= 0 && on <= d)
                return false;
            int64_t ex = on < 0 ? ox : k->b[i].x - tx, ey = on < 0 ? oy : k->b[i].y - ty;
            if (ex * ex + ey * ey < 4ll * tb.r * tb.r)
                return false;
        }
    }
    return true;
}
