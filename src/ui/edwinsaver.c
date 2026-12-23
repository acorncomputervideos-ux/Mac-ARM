/*
 * Edwin on the rooftops: a screen saver (0.997). He walks along the
 * chimneys and ridges of a street at dusk, jumps from one to the next,
 * chases a moth, washes, and sleeps. A picture of large pixels, of which
 * only what changed is put on the screen; another street every few
 * minutes, so that nothing stays in one place. Original code and artwork.
 */
#include "ui/saver.h"
#include "ui/pet.h"
#include "gfx/gfx.h"
#include "kprintf.h"

enum { MAXW = 512, MAXH = 320, NSEG = 14, NWIN = 90, NTWINKLE = 70, NPUFF = 18 };
enum doing { SIT, WALK, RUN, JUMP, WASH, STRETCH, NAP, AWAY };
struct seg { int x0, x1, y; bool stack; };
static struct scene {
    int w, h, k, t, until;
    struct seg seg[NSEG];
    int nseg;
    struct { int x, y; bool lit; } win[NWIN];
    int nwin;
    struct { int x, y, phase; } star[NTWINKLE];
    struct { int x, y, age; } puff[NPUFF];
    int mx, my, mtx, mty;                       /* the moth, 1/16 pixels, and where it is going */
    int sx, sy, st;                             /* a shooting star */
    struct { enum doing st; int x, y, dir, at, left, step, jx, jy, tx, ty, jt, jn; bool caught; } cat;
    uint32_t back[MAXW * MAXH], now[MAXW * MAXH], was[MAXW * MAXH];
} *g;

static uint32_t seed = 0x2545f491;
static int rnd(int n)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (int)(seed % (uint32_t)MAX(n, 1));
}

static uint32_t *cv;                            /* what is drawn in */
static void dot(int x, int y, uint32_t c)
{
    if (x >= 0 && y >= 0 && x < g->w && y < g->h)
        cv[y * g->w + x] = c;
}
static void box(int x, int y, int w, int h, uint32_t c)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            dot(x + i, y + j, c);
}

/* ---- the street ---- */
static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static const uint32_t dusk[] = { 0x15133c, 0x1d194b, 0x28205c, 0x36296c, 0x4a3279, 0x623d82, 0x7f4a86, 0x9d5a86, 0xbb6d84, 0xd58581, 0xe89f82, 0xf4bb8c };
enum { DUSK = sizeof dusk / sizeof *dusk };

static void window_light(int i)
{
    int x = g->win[i].x, y = g->win[i].y;
    bool on = g->win[i].lit;
    box(x, y, 9, 12, 0x17132c);
    box(x + 1, y + 1, 7, 10, on ? 0xffd982 : 0x2c2850);
    box(x + 1, y + 1, 7, 2, on ? 0xe8a95a : 0x252046);          /* the blind */
    box(x + 4, y + 1, 1, 10, 0x17132c);
    box(x + 1, y + 6, 7, 1, 0x17132c);
    box(x - 1, y + 12, 11, 1, 0x6a5a86);
}

static void moon(int cx, int cy, int r)
{
    for (int y = -r - 12; y <= r + 12; y++)
        for (int x = -r - 12; x <= r + 12; x++) {
            int d = x * x + y * y;
            if (d <= r * r) {
                int shade = (x + r / 3) * (x + r / 3) + (y + r / 3) * (y + r / 3);
                dot(cx + x, cy + y, shade > r * r * 5 / 4 ? 0xe9d3a0 : 0xfdf0c8);
            } else if (d <= (r + 5) * (r + 5) ? !((x + y) & 1) : d <= (r + 11) * (r + 11) && !(x & 1) && !(y & 1)) {
                dot(cx + x, cy + y, 0x6f5a9a);
            }
        }
    static const int8_t pit[][3] = { { -8, -6, 3 }, { 5, -9, 2 }, { 7, 4, 4 }, { -5, 8, 2 }, { -12, 3, 2 }, { 1, 0, 1 } };
    for (size_t i = 0; i < ARRAY_SIZE(pit); i++)
        for (int y = -pit[i][2]; y <= pit[i][2]; y++)
            for (int x = -pit[i][2]; x <= pit[i][2]; x++)
                if (x * x + y * y <= pit[i][2] * pit[i][2])
                    dot(cx + pit[i][0] * r / 20 + x, cy + pit[i][1] * r / 20 + y, y < 0 ? 0xd3b886 : 0xe6cf9c);
}

static void street(void)
{
    int W = g->w, H = g->h, low = H * 7 / 10;
    cv = g->back;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = MIN(y, low) * (DUSK - 1) * 16 / low;
            cv[y * W + x] = dusk[MIN(v / 16 + (v % 16 > bayer[y & 3][x & 3]), DUSK - 1)];
        }
    for (int i = 0; i < NTWINKLE; i++)
        g->star[i].x = rnd(W), g->star[i].y = rnd(H * 4 / 10), g->star[i].phase = rnd(400);
    int r = H / 11;
    moon(W / 8 + rnd(W * 3 / 4), r + 14 + rnd(H / 8), r);
    /* far away, in the haze */
    for (int layer = 0; layer < 2; layer++) {
        uint32_t c = layer ? 0x74497e : 0x9a5f88, lamp = layer ? 0xf2b77c : 0xd99a86;
        for (int x = -rnd(20); x < W;) {
            int w = 12 + rnd(22), top = H * (layer ? 65 : 58) / 100 - rnd(H / 12), kind = rnd(6);
            box(x, top, w, H - top, c);
            if (kind == 0)                              /* a spire */
                for (int i = 0; i < 22; i++)
                    box(x + w / 2 - (i + 3) / 6, top - 22 + i, 1 + (i + 3) / 6 * 2, 1, c);
            else if (kind < 3)                          /* a gable */
                for (int i = 0; i < w / 2; i++)
                    box(x + w / 2 - i, top - w / 2 + i, i * 2, 1, c);
            else if (kind == 3)
                box(x + 3, top - 5, 3, 5, c), box(x + 7, top - 4, 3, 4, c);
            for (int n = rnd(4); n > 0; n--)
                box(x + 3 + rnd(MAX(w - 6, 1)), top + 4 + rnd(18), 1, 2, lamp);
            x += w + rnd(5);
        }
    }
    /* the roofs he walks on, with a chimney stack here and there */
    g->nseg = g->nwin = 0;
    int base = H * 80 / 100, y = base;
    for (int x = 0; x < W && g->nseg < NSEG; g->nseg++) {
        struct seg *s = &g->seg[g->nseg];
        s->stack = g->nseg && !s[-1].stack && rnd(5) < 3;
        s->x0 = x;
        x += s->stack ? 40 : 74 + rnd(60);
        if (W - x < 50 || g->nseg == NSEG - 1)
            x = W;
        if (x == W && s->x1 - s->x0 > 60)
            s->stack = false;
        s->x1 = x;
        y = s->stack ? y - 18 - rnd(8) : base - 10 + rnd(24);
        s->y = y;
    }
    for (int i = 0; i < g->nseg; i++) {
        const struct seg *s = &g->seg[i];
        int w = s->x1 - s->x0;
        uint32_t wall = i % 3 == 0 ? 0x3a2b52 : i % 3 == 1 ? 0x33284f : 0x402c4c, joint = 0x2b2140;
        for (int yy = s->y; yy < H; yy++)               /* bricks */
            for (int x = s->x0; x < s->x1; x++) {
                int row = (yy - s->y) / 4;
                dot(x, yy, (yy - s->y) % 4 == 3 || (x + row % 2 * 4) % 8 == 0 ? joint : wall);
            }
        if (s->stack) {
            box(s->x0 - 2, s->y, w + 4, 3, 0x8a6a94);
            box(s->x0 - 1, s->y + 3, w + 2, 2, 0x5a4470);
        } else {                                        /* slates, and the ridge in the moonlight */
            for (int j = 0; j < 14; j++)
                for (int x = s->x0; x < s->x1; x++)
                    dot(x, s->y + j, j % 5 == 4 || (x + j / 5 * 3) % 7 == 0 ? 0x211b3c : 0x3c3563);
            box(s->x0, s->y, w, 2, 0x9a86b8);
            box(s->x0, s->y + 14, w, 1, 0x17132c);
            box(s->x0, s->y + 2, 1, H, 0x211b3c);
            for (int x = s->x0 + 9; x + 14 < s->x1 && g->nwin < NWIN; x += 19)
                for (int yy = s->y + 20; yy + 14 < H && g->nwin < NWIN; yy += 20) {
                    g->win[g->nwin].x = x, g->win[g->nwin].y = yy, g->win[g->nwin].lit = rnd(5) < 2;
                    window_light(g->nwin++);
                }
        }
    }
    for (int i = 0; i < NPUFF; i++)
        g->puff[i].age = -1;
    g->mx = W * 8, g->my = H * 8, g->mtx = W * 10, g->mty = H * 7;
    g->st = 0;
    g->until = g->t + 30 * 240;
}

/* ---- Edwin ---- */
static void rest(enum doing st, int frames) { g->cat.st = st; g->cat.left = frames; }

static void jump(int tx, int ty)
{
    g->cat.jx = g->cat.x, g->cat.jy = g->cat.y, g->cat.tx = tx * 16, g->cat.ty = ty * 16;
    int far = MAX(ABS(g->cat.tx - g->cat.x), ABS(g->cat.ty - g->cat.y)) / 16;
    g->cat.jt = 0, g->cat.jn = 13 + far / 6;
    g->cat.st = JUMP;
}

static void think(void)
{
    int n = rnd(100), away = g->mx - g->cat.x;
    if (n < 30 && ABS(away) < 140 * 16 && ABS(away) > 24 * 16) {        /* the moth! */
        g->cat.dir = away < 0 ? -1 : 1;
        rest(RUN, 60);
    } else if (n < 60) {
        rest(WALK, 60 + rnd(160));
    } else if (n < 78) {
        rest(SIT, 90 + rnd(150));
    } else if (n < 88) {
        rest(WASH, 110 + rnd(80));
    } else if (n < 93) {
        rest(STRETCH, 45);
    } else {
        rest(NAP, 300 + rnd(300));
    }
}

static void cat_step(void)
{
    int W = g->w;
    const struct seg *s = &g->seg[g->cat.at];
    switch (g->cat.st) {
    case AWAY:                                          /* round the corner; perhaps to another street */
        if (--g->cat.left > 0)
            return;
        if (g->t > g->until)
            street();
        g->cat.dir = rnd(2) ? 1 : -1;
        g->cat.at = g->cat.dir > 0 ? 0 : g->nseg - 1;
        g->cat.x = (g->cat.dir > 0 ? -34 : W + 34) * 16;
        g->cat.y = g->seg[g->cat.at].y * 16;
        rest(WALK, 120);
        return;
    case WALK:
    case RUN: {
        int v = g->cat.st == RUN ? 50 : 20, x = (g->cat.x += v * g->cat.dir) / 16;
        g->cat.step += v;
        g->cat.left--;
        if (g->cat.st == RUN && ABS(g->mx - g->cat.x) < 26 * 16) {
            int up = MIN(MAX(g->cat.y / 16 - g->my / 16, 20), 60);      /* at it */
            jump(MIN(MAX(x + g->cat.dir * 16, s->x0 + 8), s->x1 - 8), s->y);
            g->cat.jn = 18 + up / 5;
            g->cat.caught = true;
            return;
        }
        int to = g->cat.at + g->cat.dir, edge = g->cat.dir > 0 ? s->x1 - 12 : s->x0 + 12;
        if (to >= 0 && to < g->nseg) {
            if ((x - edge) * g->cat.dir >= 0) {
                const struct seg *n = &g->seg[to];
                g->cat.at = to;
                jump(g->cat.dir > 0 ? n->x0 + 14 : n->x1 - 14, n->y);
            } else if (g->cat.left <= 0) {
                think();
            }
        } else if (x < -40 || x > W + 40) {
            rest(AWAY, 40 + rnd(120));
        } else if (g->cat.left <= 0 && x > 30 && x < W - 30) {
            think();
        }
        return;
    }
    case JUMP: {
        int t = ++g->cat.jt, n = g->cat.jn, hop = g->cat.caught ? 44 : 12 + MAX(g->cat.jy - g->cat.ty, 0) / 40;
        g->cat.x = g->cat.jx + (g->cat.tx - g->cat.jx) * t / n;
        g->cat.y = g->cat.jy + (g->cat.ty - g->cat.jy) * t / n - hop * 16 * 4 * t * (n - t) / (n * n);
        if (t < n)
            return;
        if (g->cat.caught) {                            /* it always gets away */
            g->cat.caught = false;
            g->mtx = rnd(W) * 16, g->mty = (g->h / 4 + rnd(g->h / 4)) * 16;
            rest(SIT, 70);
        } else {
            rest(WALK, 20 + rnd(90));
        }
        return;
    }
    default:
        if (--g->cat.left > 0)
            return;
        if (g->cat.st == NAP)
            rest(STRETCH, 45);
        else
            rest(WALK, 40 + rnd(120));
        if (!rnd(3))
            g->cat.dir = -g->cat.dir;
    }
}

static void cat_draw(void)
{
    static uint32_t px[PET_W * PET_H];
    int what = PET_SIT, n = 0, t = g->t;
    switch (g->cat.st) {
    case WALK:    what = PET_WALK, n = g->cat.step / 52; break;
    case RUN:     what = PET_RUN, n = g->cat.step / 110; break;
    case JUMP:    what = g->cat.jt * 2 < g->cat.jn ? PET_LEAP : PET_DROP; break;
    case WASH:    what = PET_WASH, n = t / 9; break;
    case STRETCH: what = PET_STRETCH; break;
    case NAP:     what = PET_NAP, n = t / 34; break;
    case AWAY:    return;
    default:      what = t % 120 < 5 ? PET_BLINK : PET_SIT, n = t / 24;
    }
    pet_picture(what, n, g->cat.dir < 0, px);
    int x0 = g->cat.x / 16 - PET_W / 2, y0 = g->cat.y / 16 - PET_H + 2;
    for (int y = 0; y < PET_H; y++)
        for (int x = 0; x < PET_W; x++)
            if (px[y * PET_W + x])
                dot(x0 + x, y0 + y, px[y * PET_W + x] & 0xffffff);
    for (int k = 0; g->cat.st == NAP && k < 1 + t / 30 % 3; k++) {
        int n2 = 4 + k, x = x0 + (g->cat.dir < 0 ? 14 - k * 7 : 46 + k * 7), y = y0 + 14 - k * 9;
        for (int i = 0; i < n2; i++)
            dot(x + i, y, 0xfdf0c8), dot(x + n2 - 1 - i, y + i, 0xfdf0c8), dot(x + i, y + n2 - 1, 0xfdf0c8);
    }
}

/* ---- the rest of the evening ---- */
static void paint(void)
{
    int W = g->w, H = g->h, t = g->t;
    cv = g->now;
    memcpy(g->now, g->back, (size_t)(W * H) * 4);
    for (int i = 0; i < NTWINKLE; i++) {
        int x = g->star[i].x, y = g->star[i].y, b = (t + g->star[i].phase) % 400;
        uint32_t under = g->back[y * W + x];
        if ((under >> 8 & 255) < 0x40 && b > 14)        /* (not on the moon) */
            dot(x, y, b < 40 ? 0xffffff : i % 3 ? 0x8f88c4 : 0xcfc8f0);
    }
    if (g->st > 0) {
        for (int i = 0; i < 12; i++)
            dot(g->sx - i, g->sy - i / 2, i < 3 ? 0xffffff : i < 7 ? 0xb8b0e0 : 0x6f64a8);
        g->sx += 5, g->sy += 2 + (g->st & 1), g->st--;
    } else if (!rnd(900)) {
        g->sx = rnd(W * 2 / 3), g->sy = rnd(H / 5), g->st = 22;
    }
    for (int i = 0; i < NPUFF; i++) {                   /* smoke from the stacks' pots */
        int a = g->puff[i].age;
        if (a < 0)
            continue;
        int x = g->puff[i].x + a / 7 + (a / 11 & 1), y = g->puff[i].y - a / 3, r = 1 + a / 26;
        for (int v = -r; v <= r; v++)
            for (int u = -r; u <= r; u++)
                if (u * u + v * v <= r * r && ((u + v + a / 8) & 1 || a < 40))
                    dot(x + u, y + v, a < 40 ? 0xb8a4c4 : 0x8f7ca6);
        g->puff[i].age = a > 110 ? -1 : a + 1;
    }
    cat_draw();
    int f = t / 3 & 1, mx = g->mx / 16, my = g->my / 16;        /* the moth, and its light */
    dot(mx, my, 0xffffff), dot(mx, my + 1, 0xffe9a0);
    dot(mx - 1, my - f, 0xffe9a0), dot(mx + 1, my - f, 0xffe9a0), dot(mx - 2, my + 1 - 2 * f, 0xf4c860), dot(mx + 2, my + 1 - 2 * f, 0xf4c860);
}

static void step(void)
{
    g->t++;
    cat_step();
    if (g->nwin && !rnd(170)) {                         /* somebody goes to bed */
        int i = rnd(g->nwin);
        g->win[i].lit = !g->win[i].lit;
        cv = g->back;
        window_light(i);
    }
    if (!(g->t % 26))
        for (int i = 0, k = rnd(g->nseg); i < NPUFF; i++)
            if (g->puff[i].age < 0) {
                if (g->seg[k].stack && (g->cat.at != k || g->cat.st == AWAY))
                    g->puff[i].x = (g->seg[k].x0 + g->seg[k].x1) / 2, g->puff[i].y = g->seg[k].y - 2, g->puff[i].age = 0;
                break;
            }
    if (ABS(g->mtx - g->mx) + ABS(g->mty - g->my) < 8 * 16 || !rnd(90)) {
        g->mtx = rnd(g->w) * 16;
        g->mty = (g->h * 45 / 100 + rnd(g->h * 25 / 100)) * 16;
    }
    g->mx += (g->mtx - g->mx) / 40 + (rnd(3) - 1) * 14;
    g->my += (g->mty - g->my) / 40 + (rnd(3) - 1) * 14;
}

static void begin(int w, int h, uint32_t s)
{
    seed = s ? s : 1;
    memset(g, 0, sizeof *g);
    g->w = w, g->h = h;
    street();
    g->cat.dir = 1;
    g->cat.x = -34 * 16;
    g->cat.y = g->seg[0].y * 16;
    rest(WALK, 150);
}

size_t edwinsaver_size(void) { return sizeof *g; }

void edwinsaver_start(void *mem, uint32_t s)
{
    g = mem;
    int k = MAX(MAX(screen.h / 256, 1), MAX((screen.w + MAXW - 1) / MAXW, (screen.h + MAXH - 1) / MAXH));
    begin((screen.w + k - 1) / k, (screen.h + k - 1) / k, s);
    g->k = k;
    memset(g->was, 0xff, sizeof g->was);
}

void edwinsaver_step(void)
{
    int k = g->k, W = g->w;
    step();
    paint();
    for (int y = 0; y < g->h; y++) {
        uint32_t *n = g->now + y * W, *o = g->was + y * W;
        int a = 0, b = W;
        while (a < W && n[a] == o[a])
            a++;
        if (a == W)
            continue;
        while (n[b - 1] == o[b - 1])
            b--;
        int sy = y * k, sh = MIN(k, screen.h - sy), sx = a * k, sw = MIN(b * k, screen.w) - sx;
        uint32_t *d = screen.px + (size_t)sy * screen.stride + sx;
        for (int i = 0; i < sw; i++)
            d[i] = gfx_native_color(n[a + i / k]);
        for (int j = 1; j < sh; j++)
            memcpy(d + (size_t)j * screen.stride, d, (size_t)sw * 4);
        memcpy(o + a, n + a, (size_t)(b - a) * 4);
        gfx_mark_dirty(R(sx, sy, sw, sh));
    }
}

/* For the control panel: him on a roof, w by h. */
void edwinsaver_picture(void *mem, uint32_t *out, int w, int h)
{
    struct scene *was = g;
    g = mem;
    begin(w, h, 77);
    g->cat.at = g->nseg / 2;
    const struct seg *s = &g->seg[g->cat.at];
    g->cat.x = (s->x0 + s->x1) * 8, g->cat.y = s->y * 16;
    g->cat.st = WALK, g->cat.step = 104;
    g->mx = g->cat.x + 46 * 16, g->my = g->cat.y - 50 * 16;
    g->t = 60;
    paint();
    memcpy(out, g->now, (size_t)(w * h) * 4);
    g = was;
}
