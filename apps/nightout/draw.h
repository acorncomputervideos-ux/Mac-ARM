#pragma once
/* Edwin's Night Out: the pictures, put together on a small screen of
 * 384 x 240 dots, 0RGB each (original; docs/NATIVE.md). */
#include "apps/nightout/play.h"

enum { SW = 384, SH = 240 };
static uint32_t scr[SH][SW];
static const uint8_t *art_data;
static uint32_t art_len;
static bool hat;                        /* it is that time of year */

struct pic { int w, h, n; const uint8_t *pal, *px; };
static uint32_t no32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static struct pic pic_of(int i)
{
    const uint8_t *p = art_data + no32(art_data + 4 + 4 * i);
    int n = no16(p + 4);
    return (struct pic){ no16(p), no16(p + 2), n, p + 8, p + 8 + 4 * n };
}
static bool art_open(const uint8_t *p, uint32_t len)
{
    art_data = p, art_len = len;
    return len > 1000 && no32(p) == P_COUNT;
}
static uint32_t mixed(uint32_t a, uint32_t b, int t)            /* t of 256 of b */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return rb | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}
static uint32_t added(uint32_t a, uint32_t b, int t)            /* light on it */
{
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) {
        uint32_t v = (a >> s & 255) + ((b >> s & 255) * (uint32_t)t >> 8);
        o |= (v > 255 ? 255 : v) << s;
    }
    return o;
}
/* tint: 0 as it is; else every dot goes `much` of 256 toward it */
static void blit(int i, int x, int y, bool flip, uint32_t tint, int much)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    int x0 = x < 0 ? -x : 0, x1 = x + p.w > SW ? SW - x : p.w, y0 = y < 0 ? -y : 0, y1 = y + p.h > SH ? SH - y : p.h;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int c = 0; c < p.n; c++)
        pal[c] = much ? mixed(no32(p.pal + 4 * c), tint, much) : no32(p.pal + 4 * c);
    for (int r = y0; r < y1; r++) {
        const uint8_t *from = p.px + r * p.w;
        uint32_t *to = scr[y + r] + x;
        for (int c = x0; c < x1; c++) {
            int v = from[flip ? p.w - 1 - c : c];
            if (v)
                to[c] = pal[v];
        }
    }
}
/* a picture that joins itself left and right, its left edge `off` dots back */
static void ribbon(int i, int off, int y)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    for (int c = 0; c < p.n; c++)
        pal[c] = no32(p.pal + 4 * c);
    off = (off % p.w + p.w) % p.w;
    for (int r = y < 0 ? -y : 0; r < p.h && y + r < SH; r++) {
        const uint8_t *from = p.px + r * p.w;
        uint32_t *to = scr[y + r];
        for (int x = 0, c = off; x < SW; x++) {
            if (from[c])
                to[x] = pal[from[c]];
            if (++c == p.w)
                c = 0;
        }
    }
}
static void box(int x, int y, int w, int h, uint32_t c, int t)  /* t of 256 of c over what is there */
{
    for (int r = y < 0 ? 0 : y; r < y + h && r < SH; r++)
        for (int q = x < 0 ? 0 : x; q < x + w && q < SW; q++)
            scr[r][q] = t >= 256 ? c : mixed(scr[r][q], c, t);
}
static void glow(int x, int y, int r, uint32_t c, int t)
{
    for (int dy = -r; dy <= r; dy++) {
        int sy = y + dy;
        if (sy < 0 || sy >= SH)
            continue;
        for (int dx = -r; dx <= r; dx++) {
            int sx = x + dx, d = dx * dx + dy * dy;
            if (sx < 0 || sx >= SW || d >= r * r)
                continue;
            int v = t - t * d / (r * r);
            v = (v * v / (t ? t : 1) + ((sx + sy) & 1) * 6) / 14 * 14;          /* in steps, as pixels have it */
            scr[sy][sx] = added(scr[sy][sx], c, v);
        }
    }
}
static void dot(int x, int y, uint32_t c)
{
    if (x >= 0 && x < SW && y >= 0 && y < SH)
        scr[y][x] = c;
}

/* ---- words ---- */
static int words_wide(const char *s)
{
    int w = 0;
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            w += pic_of(P_FONT + *s - 32).w;
    return w;
}
static void words_edge(int x, int y, const char *s)
{
    for (; *s; s++) {
        if (*s < 32 || *s > 126)
            continue;
        int g = P_FONT + *s - 32;
        for (int d = 0; d < 9; d++)
            if (d != 4)
                blit(g, x + d % 3 - 1, y + d / 3 - 1, false, 0x100c24, 256);
        x += pic_of(g).w;
    }
}
static void write_at(int x, int y, const char *s, uint32_t c)   /* the edge of them all first */
{
    words_edge(x, y, s);
    for (; *s; s++)
        if (*s >= 32 && *s < 127) {
            blit(P_FONT + *s - 32, x, y, false, c, 256);
            x += pic_of(P_FONT + *s - 32).w;
        }
}
static void write_mid(int x, int y, const char *s, uint32_t c) { write_at(x - words_wide(s) / 2, y, s, c); }
static int number(char *t, int v)       /* no printf here: the test and the program share this */
{
    char b[12];
    int n = 0, k = 0;
    do b[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n)
        t[k++] = b[--n];
    t[k] = 0;
    return k;
}
/* in lines no wider than w; how many there were. draw false: only count. */
static int paragraph(int x, int y, int w, const char *s, uint32_t c, bool middle, bool draw)
{
    int lines = 0;
    while (*s) {
        char t[80];
        int n = 0, keep = 0;
        while (s[n] && n < 79) {
            t[n] = s[n], t[n + 1] = 0;
            if (words_wide(t) > w)
                break;
            n++;
            if (!s[n] || s[n] == ' ')
                keep = n;
        }
        n = keep ? keep : n ? n : 1;
        t[n] = 0;
        if (draw)
            write_at(middle ? x + (w - words_wide(t)) / 2 : x, y + lines * 13, t, c);
        lines++;
        s += n;
        while (*s == ' ')
            s++;
    }
    return lines;
}

/* ---- dust, feathers and stars ---- */
struct speck { int32_t x, y; int16_t vx, vy, t, life; uint8_t kind; };
enum { S_PUFF = 1, S_SPARK, S_FEATHER, S_DROP, S_SNOW, S_DARK };
static struct speck speck[80];
static uint32_t dice = 1;
static int roll(int n) { dice = dice * 1664525u + 1013904223u; return (int)((dice >> 16) * (uint32_t)n >> 16); }
static void add_speck(int kind, int32_t x, int32_t y, int vx, int vy, int life)
{
    static int next;
    speck[next++ % 80] = (struct speck){ x, y, (int16_t)vx, (int16_t)vy, 0, (int16_t)life, (uint8_t)kind };
}
static void burst(int kind, int32_t x, int32_t y, int n, int speed, int life)
{
    for (int i = 0; i < n; i++) {
        int a = roll(256), v = speed / 2 + roll(speed / 2 + 1);
        add_speck(kind, x, y, v * wave(a) / 4096, v * wave(a + 64) / 4096, life / 2 + roll(life / 2 + 1));
    }
}
static void specks_step(void)
{
    for (int i = 0; i < 80; i++) {
        struct speck *s = &speck[i];
        if (!s->life)
            continue;
        s->x += s->vx, s->y += s->vy;
        if (s->kind == S_FEATHER)
            s->vx = (int16_t)(s->vx * 15 / 16 + wave(s->t * 6 + i * 50) / 160), s->vy = (int16_t)(s->vy * 14 / 16 + 12);
        else if (s->kind == S_DROP || s->kind == S_SNOW || s->kind == S_DARK)
            s->vy = (int16_t)(s->vy + 30);
        else
            s->vx = (int16_t)(s->vx * 15 / 16), s->vy = (int16_t)(s->vy * 15 / 16);
        if (++s->t >= s->life)
            s->life = 0;
    }
}
static void specks_draw(int cx, int cy)
{
    for (int i = 0; i < 80; i++) {
        const struct speck *s = &speck[i];
        int x = (s->x >> 8) - cx, y = (s->y >> 8) - cy, q;
        if (!s->life)
            continue;
        q = s->t * 4 / s->life;
        switch (s->kind) {
        case S_PUFF: blit(P_PUFF + q, x - 12, y - 12, false, 0, 0); break;
        case S_SPARK: blit(P_SPARK + q, x - 5, y - 5, false, 0, 0); break;
        case S_FEATHER:
            for (int k = -2; k <= 2; k++)
                dot(x + k, y + (wave(s->t * 6 + i * 50) * k >> 13), k == 2 ? 0x5a6484 : 0xc8d0e8);
            break;
        case S_DROP: box(x, y, 2, 2, 0xa8d0f0, 256); break;
        case S_SNOW: box(x, y, 2, 1, 0xffffff, 256); break;
        case S_DARK: box(x, y, 2, 2, 0x343a58, 256); break;
        }
    }
}

/* ---- a level ---- */
static const uint32_t zone_haze[5] = { 0xf09c78, 0x589c8c, 0x5480a8, 0xb8c8e4, 0x785234 };
static void backdrop(int zone, int cx, int cy, int span)        /* span: how far cy can go */
{
    int s = P_SKY0 + zone * 3, up = span > 0 ? cy * 26 / span : 0;
    blit(s, 0, 0, false, 0, 0);
    ribbon(s + 1, cx / 5, SH - 158 - up / 2);
    if (zone != 4)
        for (int y = 150; y < SH; y++)          /* the air between */
            box(0, y, SW, 1, zone_haze[zone], (y - 150) / 2);
    ribbon(s + 2, cx * 2 / 5, SH - 108 - up);
}
static int edwin_pic(const struct world *w, int age)
{
    int f;
    if (w->climb)
        f = 23 + ((w->y >> 11) & 1);
    else if (w->pounce)
        f = 21 + (w->pounce < 6);
    else if (w->stun || w->down)
        f = 25 + (age / 6 & 1);
    else if (!w->ground)
        f = w->vy < 0 ? 19 : 20;
    else if (no_abs(w->vx) > 380)
        f = 11 + ((w->x >> 8) * w->dir / 7 & 7);
    else if (no_abs(w->vx) > 40)
        f = 3 + ((w->x >> 8) * w->dir / 4 & 7);
    else if (age % 900 > 700)
        f = 29 + (age / 14 & 1);
    else
        f = age % 200 < 6 ? 2 : age / 40 & 1;
    return P_EDWIN + f + (hat ? 31 : 0);
}
static void edwin_at(int f, int x, int y, int dir, uint32_t tint, int much) { blit(f, x - 18, y - 26, dir < 0, tint, much); }

struct view { int cx, cy, age, still; int32_t was[6][2]; int8_t wasd[6]; int16_t wasf[6]; };
static void look(const struct level *l, const struct world *w, struct view *v, bool at_once)
{
    int x = (w->x >> 8) + w->dir * 34 - SW / 2, y = (w->y >> 8) - 142;
    int mx = l->w * TILE - SW, my = l->h * TILE - SH;
    x = x < 0 ? 0 : x > mx ? mx : x, y = y < 0 ? 0 : y > my ? my : y;
    if (at_once) {
        v->cx = x * 16, v->cy = y * 16;
        return;
    }
    int dx = x * 16 - v->cx, dy = y * 16 - v->cy;
    v->cx += dx / 14 + (dx > 0) - (dx < 0), v->cy += dy / (no_abs(dy) > 900 ? 7 : 12) + (dy > 0) - (dy < 0);
}

static void level_draw(const struct level *l, const struct world *w, const struct view *v)
{
    int cx = v->cx / 16, cy = v->cy / 16, set = P_TILES0 + l->zone * TILES;
    uint32_t t = w->time;
    backdrop(l->zone, cx, cy, l->h * TILE - SH);
    /* behind everything: the cogs that carry planks about */
    for (int i = 0; i < l->nmover; i++) {
        const struct def *d = &l->mover[i];
        if (d->kind == O_WHEEL && !d->b) {
            int turn = (int)((t % (uint32_t)d->c) * 72 / (uint32_t)d->c);
            blit(P_GEAR + turn % 6, d->x - 48 - cx, d->y - 48 - cy, false, 0, 0);
        }
    }
    for (int i = 0; i < l->nitem; i++) {
        const struct item *o = &l->item[i];
        if (o->kind == O_HOME)
            blit(P_HOME, o->x - 24 - cx, o->y - 48 - cy, false, 0, 0);
    }
    for (int ty = cy / TILE; ty <= (cy + SH - 1) / TILE; ty++)
        for (int tx = cx / TILE; tx <= (cx + SW - 1) / TILE; tx++) {
            int k = tile_at(l, tx, ty), x = tx * TILE - cx, y = ty * TILE - cy;
            if (!k || tile_kind[k] == K_WET)
                continue;
            if (tile_kind[k] == K_CRUMB) {
                int c = crumb_of(l, w, tx, ty), a = c >= 0 ? w->crumb[c].t : 0;
                if (a > CRUMB_HOLDS) {
                    int g = a - CRUMB_HOLDS;
                    if (g < 40)
                        blit(set + k, x, y + g * g / 8, false, 0, 0);
                    continue;
                }
                x += a ? (a / 2 & 1) * 2 - 1 : 0;
            }
            blit(set + k, x, y, false, 0, 0);
        }
    for (int i = 0; i < l->nitem; i++) {
        const struct item *o = &l->item[i];
        int x = o->x - cx, y = o->y - cy, bob = wave((int)(t * 2) + o->x) / 1600;
        if (x < -60 || x > SW + 60 || y < -40 || y > SH + 60)
            continue;
        bool have = got(w, i);
        switch (o->kind) {
        case O_FISH: if (!have) blit(P_FISH + ((t / 8 + (uint32_t)o->x / 16) & 3), x - 8, y - 12, false, 0, 0); break;
        case O_BELL:
            if (!have) {
                glow(x, y - 8, 22, 0xffb040, 90 + bob * 10);
                blit(P_BELL + (t / 9 & 3), x - 8, y - 16 + bob, false, 0, 0);
            }
            break;
        case O_MILK: if (!have) blit(P_MILK, x - 8, y - 18, false, 0, 0); break;
        case O_CATNIP: if (!have) blit(P_CATNIP, x - 8, y - 16 + bob, false, 0, 0); break;
        case O_LAMP:
            blit(P_LAMP + have, x - 12, y - 48, false, 0, 0);
            if (have)
                glow(x, y - 38, 44, 0xffc060, 120 + (int)(t / 5 % 3) * 6);
            break;
        case O_SIGN:
            blit(set + T_POLE, x - 8, y - 12, false, 0, 0);
            blit(set + T_SIGN, x - 8, y - 24, false, 0, 0);
            break;
        case O_HOME: glow(x, y - 24, 52, 0xffb050, 110); break;
        }
    }
    for (int i = 0; i < l->nmover; i++) {
        int x, y, half;
        mover_at(&l->mover[i], t, &x, &y, &half);
        blit(P_PLANK + (l->mover[i].kind == O_BARGE), (x >> 8) - (half == 38 ? 40 : 24) - cx, (y >> 8) - (half == 38 ? 3 : 0) - cy, false, 0, 0);
    }
    for (int i = 0; i < l->nfoe; i++) {
        const struct foe *f = &w->foe[i];
        int x = (f->x >> 8) - cx, y = (f->y >> 8) - cy, k = l->foe[i].kind, a = f->t / 6;
        bool left = f->dir < 0;
        if (f->state == 10 || x < -40 || x > SW + 40 || y < -60 || y > SH + 60)
            continue;
        switch (k) {
        case O_PIGEON: blit(P_PIGEON + (f->state == 9 ? 2 + (f->t / 3 & 1) : f->t % 60 < 24 ? a & 1 : 0), x - 10, y - 16, left, 0, 0); break;
        case O_HOG: blit(P_HEDGEHOG + (a & 1), x - 11, y - 14, left, 0, 0); break;
        case O_DOG:
            blit(P_DOG + (f->state == 1 ? 0 : (f->x >> 8) / (no_abs(f->vx) > 200 ? 6 : 4) & 3), x - 16, y - 21 + (f->state == 1 ? 2 : 0), left, 0, 0);
            if (f->state == 1)
                for (int s = 0; s < 3; s++)
                    blit(P_SPARK + 1, x + wave(f->t * 4 + s * 85) / 300 - 5, y - 28 + wave(f->t * 4 + s * 85 + 64) / 1300, false, 0, 0);
            break;
        case O_OWL: blit(P_OWL + (int[]){ 0, 1, 2, 1 }[a & 3], x - 14, y - 18, left, 0, 0); break;
        case O_BIRD:
            blit(P_MAGPIE + (f->state == BIRD_REST ? 4 : f->state == BIRD_DIZZY ? 5 : f->state == BIRD_DIVE ? 1 : f->t / 5 & 3), x - 24, y - 33, left, 0, 0);
            break;
        }
    }
    int ex = (w->x >> 8) - cx, ey = (w->y >> 8) - cy, f = edwin_pic(w, v->still);
    if (w->mad) {
        static const uint32_t rainbow[6] = { 0xff5060, 0xffa040, 0xffe850, 0x60e070, 0x50b0ff, 0xb070ff };
        for (int i = 5; i >= 0; i--)
            if (v->was[i][0])
                edwin_at(v->wasf[i], (v->was[i][0] >> 8) - cx, (v->was[i][1] >> 8) - cy, v->wasd[i], rainbow[(i + (int)(t / 4)) % 6], 256);
    }
    if (!w->done && !(w->safe && !w->down && t / 3 & 1))
        edwin_at(f, ex, ey, w->dir, 0xffffff, w->mad ? (int)(t / 3 & 1) * 60 : 0);
    if (w->done)
        edwin_at(P_EDWIN + (v->age % 160 < 8 ? 2 : v->age / 40 & 1) + (hat ? 31 : 0), ex, ey - 6, -1, 0, 0);
    /* the river goes over him */
    for (int ty = cy / TILE; ty <= (cy + SH - 1) / TILE; ty++)
        for (int tx = cx / TILE; tx <= (cx + SW - 1) / TILE; tx++) {
            int k = tile_at(l, tx, ty), x = tx * TILE - cx, y = ty * TILE - cy;
            if (tile_kind[k] != K_WET)
                continue;
            struct pic p = pic_of(set + k);
            int slide = k == T_WATER ? (int)(t / 5) : (int)(t / 9);
            for (int r = 0; r < 16; r++)
                for (int c = 0; c < 16; c++) {
                    int q = p.px[r * 16 + ((c + slide) & 15)];
                    if (q && x + c >= 0 && x + c < SW && y + r >= 0 && y + r < SH)
                        scr[y + r][x + c] = mixed(scr[y + r][x + c], no32(p.pal + 4 * q), 226);
                }
        }
    specks_draw(cx, cy);
    /* what is in the air */
    if (l->zone == 3)
        for (int i = 0; i < 90; i++) {
            int z = i % 3 + 1, x = (i * 97 + (int)(t / 4) * (z - 2) + wave((int)t + i * 40) / 700 - cx * z / 3) % SW, y = (i * 61 + (int)t * z / 3 - cy * z / 3) % SH;
            x += x < 0 ? SW : 0, y += y < 0 ? SH : 0;
            box(x, y, z > 1 ? 2 : 1, z > 2 ? 2 : 1, 0xffffff, 130 + z * 40);
        }
    else if (l->zone == 1)
        for (int i = 0; i < 9; i++) {           /* fireflies */
            int x = (i * 137 + wave((int)t + i * 60) / 200 - cx * 3 / 4) % (SW + 40), y = 90 + i * 53 % 120 + wave((int)(t * 2) + i * 90) / 400, b = wave((int)(t * 2) + i * 70);
            x += x < 0 ? SW + 40 : 0;
            if (b > 0) {
                glow(x, y, 6, 0xa0ff60, b / 28);
                dot(x, y, 0xf0ffb0);
            }
        }
    else if (l->zone == 4)
        for (int i = 0; i < 26; i++) {
            int x = (i * 83 + wave((int)(t / 2) + i * 30) / 300 - cx / 2) % SW, y = (i * 47 + (int)(t / 6) - cy / 2) % SH;
            x += x < 0 ? SW : 0, y += y < 0 ? SH : 0;
            box(x, y, 1, 1, 0xffd890, 120);
        }
}

static const char *sign_near(const struct level *l, const struct world *w, const char *const *say)
{
    for (int i = 0; i < l->nitem; i++)
        if (l->item[i].kind == O_SIGN && no_abs((w->x >> 8) - l->item[i].x) < 44 && no_abs((w->y >> 8) - l->item[i].y) < 50)
            return say[l->item[i].arg];
    return 0;
}
static void hud(const struct level *l, const struct world *w, int seconds)
{
    char t[24];
    blit(P_FISH, 6, 6, false, 0, 0);
    int n = number(t, w->fish);
    (void)n, (void)l;
    write_at(25, 5, t, 0xffffff);
    for (int i = 0; i < 3; i++)
        if (w->bells >> i & 1)
            blit(P_BELL, 58 + i * 16, 4, false, 0, 0);
        else
            blit(P_BELL, 58 + i * 16, 4, false, 0x2c2848, 200);
    for (int i = 0; i < 9 || i < w->lives; i++) {       /* nine lives, in ears */
        int x = SW - 12 - i % 18 * 10, y = 6;
        uint32_t c = i < w->lives ? 0xffffff : 0x4c4870, k = i < w->lives ? 0x1b1b26 : 0x2c2848;
        box(x - 1, y, 8, 8, c, 256);
        box(x, y + 2, 6, 5, k, 256);
        dot(x + 2, y, k), dot(x + 3, y, k), dot(x, y + 1, k), dot(x + 5, y + 1, k);
        if (i < w->lives)
            dot(x + 1, y + 4, 0xe8e850), dot(x + 4, y + 4, 0xe8e850);
    }
    number(t, seconds / 60);
    int k = 0;
    while (t[k])
        k++;
    t[k++] = ':', t[k++] = (char)('0' + seconds % 60 / 10), t[k++] = (char)('0' + seconds % 10), t[k] = 0;
    write_mid(SW / 2, 5, t, 0xc8c8f0);
    if (w->mad) {
        box(SW / 2 - 41, 22, 82, 5, 0x100c24, 256);
        box(SW / 2 - 40, 23, w->mad * 80 / 480, 3, (uint32_t[]){ 0x60e070, 0xffe850 }[w->mad < 120 && w->time / 6 & 1], 256);
    }
}
static void speech(const char *s)
{
    int n = paragraph(0, 0, 330, s, 0, true, false);
    box(16, SH - 14 - n * 13, SW - 32, n * 13 + 8, 0x181238, 210);
    box(16, SH - 14 - n * 13, SW - 32, 1, 0xffd060, 256), box(16, SH - 7, SW - 32, 1, 0xffd060, 256);
    paragraph(27, SH - 11 - n * 13, 330, s, 0xfff4d8, true, true);
}
