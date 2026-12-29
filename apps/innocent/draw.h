#pragma once
/*
 * It Was Like That: how it looks (original). The house is one tall picture
 * of 640 x 512 dots, 0RGB each: roof, bedroom, the room, and what is under
 * it. A screen shows as much of that as it has room for. Every dot of a room
 * knows how much of which lamp falls on it, so a lamp can go out, or off.
 */
#include "apps/innocent/play.h"

enum { FW = 640, FH = 512, UP_H = 92, UP_Y = 88, ROOM_Y = UP_Y + UP_H, UNDER_Y = ROOM_Y + RH, LAMPS = 5 };
static uint32_t (*fb)[FW], (*lit)[FW], (*lux)[FW];      /* the picture; the empty house as it is lit now; the light itself, 128 being all of it */
static const uint8_t *art;
static int f16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static uint32_t f32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
struct pic { int w, h, n; const uint8_t *pal, *px; };
static struct pic pic_of(int i)
{
    const uint8_t *p = art + f32(art + 4 + 4 * i);
    int n = f16(p + 4);
    return (struct pic){ f16(p), f16(p + 2), n, p + 8, p + 8 + 4 * n };
}

static int wave(int a)                          /* 256 to a turn, times 4096 */
{
    a &= 255;
    int u = a & 127, q = u * (128 - u) * 4;     /* nearly a sine */
    q = q * 4096 / 16384, q = (q * 3174 + q * q / 4096 * 922) / 4096;
    return a & 128 ? -q : q;
}

/* ---- a room as its file has it ---- */
struct room { int w, h, lamps; uint8_t col[LAMPS][3]; const uint8_t *day, *glow, *field[LAMPS]; };
static bool room_open(const uint8_t *b, uint32_t len, struct room *r, struct place *p)
{
    if (len < 20) return false;
    int n = f16(b), words = f16(b + 2), at = 4;
#define NEXT (at += 2, f16(b + at - 2))
    r->w = NEXT, r->h = NEXT, r->lamps = NEXT;
    if (n > 400 || r->lamps > LAMPS || r->w != RW || len != (uint32_t)(n * 2 + words + r->w * r->h * (4 + r->lamps))) return false;
    for (int i = 0; i < r->lamps * 3; i++) r->col[i / 3][i % 3] = (uint8_t)NEXT;
    if (p) {
        int *q[] = { &p->door, &p->box, &p->bowl, &p->crispx, &p->crispy, &p->nap0, &p->nap1, &p->napy, &p->special, &p->sp0, &p->sp1, &p->spy, &p->nledge, &p->nthing };
        for (int i = 0; i < 14; i++) *q[i] = NEXT;
        if (p->nledge > MAXL || p->nthing > MAXT) return false;
        for (int i = 0; i < p->nledge; i++) p->ledge[i].x0 = (int16_t)NEXT, p->ledge[i].x1 = (int16_t)NEXT, p->ledge[i].y = (int16_t)NEXT;
        for (int i = 0; i < p->nthing; i++) p->thing[i].kind = (int16_t)NEXT, p->thing[i].x = (int16_t)NEXT, p->thing[i].y = (int16_t)NEXT;
        for (int i = 0; i < NTASK; i++) p->task[i].kind = (int16_t)NEXT, p->task[i].n = (int16_t)NEXT;
        const char *t = (const char *)b + n * 2;
        p->name = t;
        for (int i = 0; i < NTASK; i++) { while (*t) t++; p->task[i].text = ++t; }
    }
#undef NEXT
    const uint8_t *d = b + n * 2 + words;
    int dots = r->w * r->h;
    r->day = d, r->glow = d + dots * 3;
    for (int i = 0; i < r->lamps; i++) r->field[i] = d + dots * (4 + i);
    return true;
}
/* on: how much each lamp gives, of 256; day: how much the big light does */
static void light_up(const struct room *r, int y0, const int *on, int day)
{
    int tab[LAMPS][9][3];
    static const int dark[3] = { 38, 42, 66 };
    for (int l = 0; l < r->lamps; l++)
        for (int k = 0; k < 9; k++)
            for (int c = 0; c < 3; c++) tab[l][k][c] = r->col[l][c] * k * on[l] / (7 * 512);
    for (int y = 0, i = 0; y < r->h; y++)
        for (int x = 0; x < FW; x++, i++) {
            int v[3] = { dark[0], dark[1], dark[2] };
            for (int l = 0; l < r->lamps; l++) {
                const int *t = tab[l][r->field[l][i]];
                v[0] += t[0], v[1] += t[1], v[2] += t[2];
            }
            uint32_t o = 0, u = 0;
            int g = r->glow[i];
            for (int c = 0; c < 3; c++) {
                int q = v[c] + ((128 - v[c]) * day >> 8), a = r->day[i * 3 + c], b;
                q = q > 160 ? 160 : q;
                b = a * q >> 7, b = b > 255 ? 255 : b;
                b += (a - b) * g >> 8;
                o = o << 8 | (uint32_t)b, u = u << 8 | (uint32_t)q;
            }
            lit[y0 + y][x] = o, lux[y0 + y][x] = u;
        }
}

/* ---- dots ---- */
static uint32_t mixed(uint32_t a, uint32_t b, int t)
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return rb | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}
static uint32_t in_light(uint32_t c, int x, int y)      /* a little more than falls there, so that things can be told apart */
{
    uint32_t l = lux[y - UP_Y][x], o = 0;
    for (int s = 16; s >= 0; s -= 8) {
        int q = ((int)(l >> s & 255) * 5 + 150 * 3) >> 3, v = (int)(c >> s & 255) * q >> 7;
        o = o << 8 | (uint32_t)(v > 255 ? 255 : v);
    }
    return o;
}
static bool shines(uint32_t c) { return c == 0xf2e94a || c == 0xb8a020 || c == 0xffe88c; }      /* his eyes, and his halo */
static void box(int x, int y, int w, int h, uint32_t c, int t)
{
    for (int r = y < 0 ? 0 : y; r < y + h && r < FH; r++)
        for (int q = x < 0 ? 0 : x; q < x + w && q < FW; q++) fb[r][q] = t >= 256 ? c : mixed(fb[r][q], c, t);
}
static void ldot(int x, int y, uint32_t c) { if (x >= 0 && x < FW && y >= UP_Y && y < UNDER_Y) fb[y][x] = in_light(c, x, y); }
static void lbox(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) ldot(x + i, y + j, c); }
/* light: by the lamps; else as it is. tint: all of it that colour, or 0 */
static void blit(int i, int x, int y, bool flip, bool light, uint32_t tint)
{
    struct pic p = pic_of(i);
    uint32_t pal[256];
    for (int c = 0; c < p.n; c++) pal[c] = tint ? tint : f32(p.pal + 4 * c);
    for (int r = 0; r < p.h; r++) {
        int Y = y + r;
        if (Y < 0 || Y >= FH) continue;
        bool lamp = light && Y >= UP_Y && Y < UNDER_Y;
        for (int c = 0; c < p.w; c++) {
            int X = x + c, v = p.px[r * p.w + (flip ? p.w - 1 - c : c)];
            if (!v || X < 0 || X >= FW) continue;
            fb[Y][X] = lamp && !shines(pal[v]) ? in_light(pal[v], X, Y) : pal[v];
        }
    }
}
/* turned, 256 to a turn, about its middle, which is at x, y */
static void spun(int i, int x, int y, int turn)
{
    struct pic p = pic_of(i);
    int R = (p.w > p.h ? p.w : p.h) * 3 / 4 + 1, s = wave(turn), c = wave(turn + 64);
    for (int dy = -R; dy <= R; dy++)
        for (int dx = -R; dx <= R; dx++) {
            int u = ((dx * c + dy * s) >> 12) + p.w / 2, v = ((dy * c - dx * s) >> 12) + p.h / 2, k;
            if (u < 0 || v < 0 || u >= p.w || v >= p.h || !(k = p.px[v * p.w + u])) continue;
            ldot(x + dx, y + dy, f32(p.pal + 4 * k));
        }
}

/* ---- words ---- */
static int wide(const char *s)
{
    int w = 0;
    for (; *s; s++) if (*s >= 32 && *s < 127) w += pic_of(P_FONT + *s - 32).w + (*s == '1');
    return w;
}
static void say(int x, int y, const char *s, uint32_t c)
{
    for (int pass = 0; pass < 2; pass++) {
        int X = x;
        for (const char *t = s; *t; t++) {
            if (*t < 32 || *t > 126) continue;
            int g = P_FONT + *t - 32;
            if (pass) blit(g, X, y, false, false, c);
            else for (int d = 0; d < 9; d++) if (d != 4) blit(g, X + d % 3 - 1, y + d / 3 - 1, false, false, 0x120c1c);
            X += pic_of(g).w + (*t == '1');           /* a one is thin, and leans on its neighbour */
        }
    }
}
static void say_mid(int x, int y, const char *s, uint32_t c) { say(x - wide(s) / 2, y, s, c); }
static int num(char *t, int v)
{
    char b[12];
    int n = 0, k = 0;
    if (v < 0) t[k++] = '-', v = -v;
    do b[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n) t[k++] = b[--n];
    t[k] = 0;
    return k;
}
static void join(char *t, const char *a, int n, const char *b)
{
    while (*a) *t++ = *a++;
    t += num(t, n);
    while ((*t++ = *b++) != 0) ;
}
static void bubble(int x, int y, const char *s, uint32_t ink, uint32_t paper, int v0, int v1)   /* over x, its point at y */
{
    int w = wide(s) + 10, l = x - w / 2;
    if (l < v0 + 3) l = v0 + 3;
    if (l + w > v1 - 3) l = v1 - 3 - w;
    box(l + 1, y - 22, w - 2, 17, paper, 256), box(l, y - 21, w, 15, paper, 256);
    box(l + 1, y - 23, w - 2, 1, 0x120c1c, 256), box(l + 1, y - 5, w - 2, 1, 0x120c1c, 256), box(l - 1, y - 21, 1, 15, 0x120c1c, 256), box(l + w, y - 21, 1, 15, 0x120c1c, 256);
    fb[y - 22][l] = fb[y - 22][l + w - 1] = fb[y - 6][l] = fb[y - 6][l + w - 1] = 0x120c1c;
    int px = x < l + 6 ? l + 6 : x > l + w - 7 ? l + w - 7 : x;
    for (int k = 0; k < 4; k++) box(px - 3 + k, y - 5 + k, 6 - k * 2 + (k == 3), 1, paper, 256), box(px - 4 + k, y - 5 + k, 1, 1, 0x120c1c, 256), box(px + 3 - k, y - 5 + k, 1, 1, 0x120c1c, 256);
    int X = l + 5;
    for (; *s; s++) if (*s >= 32 && *s < 127) { blit(P_FONT + *s - 32, X, y - 20, false, false, ink); X += pic_of(P_FONT + *s - 32).w; }
}

/* ---- what flies about ---- */
static struct speck { int32_t x, y, vx, vy; int16_t t, life; uint32_t c; uint8_t size, kind; } speck[160];
static uint32_t dice = 77;
static int roll(int n) { dice = dice * 1664525u + 1013904223u; return (int)((dice >> 16) * (uint32_t)n >> 16); }
static void fling(int kind, int x, int y, int vx, int vy, int life, uint32_t c, int size)
{
    static int next;
    speck[next++ % 160] = (struct speck){ x * 256, y * 256, vx, vy, 0, (int16_t)life, c, (uint8_t)size, (uint8_t)kind };
}
static void specks_step(void)
{
    for (int i = 0; i < 160; i++) {
        struct speck *s = &speck[i];
        if (!s->life) continue;
        s->x += s->vx, s->y += s->vy;
        if (s->kind == 0) { s->vy += 52; if (s->y > (FLOOR + 6) * 256 && s->vy > 0) s->y = (FLOOR + 6) * 256, s->vy = -s->vy * 2 / 5, s->vx = s->vx * 3 / 5; }
        else s->vx = s->vx * 15 / 16, s->vy = s->vy * 15 / 16 - (s->kind == 2 ? 4 : 0);
        if (++s->t >= s->life) s->life = 0;
    }
}
static void specks_draw(void)
{
    for (int i = 0; i < 160; i++) {
        const struct speck *s = &speck[i];
        if (!s->life) continue;
        int x = s->x >> 8, y = ROOM_Y + (s->y >> 8);
        if (s->kind == 1) {                     /* dust */
            int r = 1 + s->t * 4 / s->life;
            for (int b = -r; b <= r; b++) for (int a = -r; a <= r; a++) if (a * a + b * b <= r * r && ((a + b + x + y) & 1 || s->t * 2 < s->life)) ldot(x + a, y + b, s->c);
        } else {
            lbox(x, y, s->size, s->size, s->c);
        }
    }
}

/* ---- the room and who is in it ---- */
struct show {                                   /* what the picture remembers from one step to the next */
    struct room room, up;
    bool ready;
    int on[LAMPS], day, up_day, flick, blink, age;
    bool had[MESSES];
    char typed[24];
    int ntyped;
};
static struct show sh_;
static void house_lit(const struct night *g, bool now)
{
    struct show *s = &sh_;
    int on[LAMPS] = { 256, 256, 256, 256, 256 }, up[LAMPS] = { 0, 256 };
    if (s->age % 7 == 0) s->flick = 206 + roll(50);
    if (g) for (int i = 0; i < g->p->nthing; i++) if (g->thing[i].kind == K_LAMP && g->thing[i].state != T_STANDS) on[1] = 0;
    if (g && (g->p->special == SP_SCRATCH || g->p->special == SP_SHAKE)) on[0] = s->flick;
    int day = g ? g->light : 0, ud = g ? g->up_light : 0;
    bool same = !now && day == s->day;
    for (int l = 0; l < LAMPS; l++) same = same && s->on[l] == on[l], s->on[l] = on[l];
    if (!same) light_up(&s->room, UP_H, on, day), s->day = day;
    if (now || ud != s->up_day) up[0] = ud, light_up(&s->up, 0, up, ud * 3 / 4), s->up_day = ud;
}
static void outside(void)                       /* over the roof, and under the floor */
{
    for (int y = 0; y < UP_Y; y++) {
        uint32_t c = mixed(0x0c1030, 0x2c3a74, y * 256 / UP_Y);
        for (int x = 0; x < FW; x++) fb[y][x] = c;
    }
    uint32_t r = 5;
    for (int i = 0; i < 120; i++) { r = r * 1664525u + 1013904223u; fb[(r >> 8) % 50][(r >> 16) % FW] = i % 5 ? 0x7c88b8 : 0xf0f4ff; }
    box(560, 14, 40, 60, 0x5c3a44, 256), box(556, 10, 48, 7, 0x7c5058, 256), box(566, 0, 10, 10, 0xb0603c, 256), box(584, 2, 10, 8, 0xb0603c, 256);
    for (int j = 0; j < 40; j += 6) for (int i = 0; i < 40; i++) fb[16 + j][560 + i] = 0x402834;
    for (int j = 0; j < 5; j++)
        for (int i = -1; i < FW / 16 + 1; i++) {
            int x = i * 16 + (j & 1) * 8, y = 48 + j * 8;
            uint32_t c = (uint32_t)((i * 7 + j * 5) % 4 == 0 ? 0x4a5480 : (i * 3 + j) % 5 == 0 ? 0x3c4470 : 0x434c78);
            box(x, y, 15, 9, c, 256), box(x, y, 15, 1, 0x6a78ac, 256), box(x + 15, y, 1, 8, 0x262c50, 256), box(x + 1, y + 7, 14, 1, 0x2e3560, 256);
        }
    box(0, 84, FW, 4, 0x1c2040, 256), box(0, 84, FW, 1, 0x7888bc, 256);
    box(0, UNDER_Y, FW, FH - UNDER_Y, 0x1c1420, 256), box(0, UNDER_Y, FW, 5, 0x3a2830, 256), box(0, UNDER_Y, FW, 1, 0x120c18, 256);
    for (int x = 20; x < FW; x += 80) box(x, UNDER_Y + 1, 18, 5, 0x5a4038, 256);
}
static void mess_draw(const struct mess *m)
{
    const struct thing_info *k = &thing_info[m->kind];
    uint32_t r = m->seed | 1;
#define R(n) (r = r * 1664525u + 1013904223u, (int)((r >> 16) * (uint32_t)(n) >> 16))
    if (k->lands) spun(P_T_VASE + m->kind, m->x, ROOM_Y + FLOOR + 5 - k->w / 2, m->seed & 64 ? 62 : -62);
    if (k->lands == 2) return;
    for (int i = 0, n = k->lands ? 6 : 10 + k->noise * 2; i < n; i++) {
        int x = m->x + R(44) - 22, y = ROOM_Y + FLOOR - 3 + R(14), w = 2 + R(5), h = 1 + R(3);
        uint32_t c = k->bit[R(3) == 0];
        lbox(x - 1, y + h, w + 1, 1, mixed(c, 0x0c0818, 190)), lbox(x, y, w, h, c), lbox(x, y, w - 1, 1, mixed(c, 0xffffff, 110));
    }
#undef R
}
static void work_draw(const struct night *g)    /* what he has done to the place */
{
    const struct place *p = g->p;
    int w = g->work;
    switch (p->special) {
    case SP_SCRATCH:
        for (int i = 0; i < w / 45; i++) {
            int x = p->sp0 + 4 + i * 7 % 17, y = 194 + i * 11 % 24;
            for (int k = 0; k < 9; k++) ldot(x - k / 4, ROOM_Y + y + k, 0x5a2c18), ldot(x - k / 4 + 1, ROOM_Y + y + k, 0xf4d8b0);
            if (i % 4 == 0) lbox(x - 3, ROOM_Y + y + 9, 5, 2, 0xf8ecd4);
        }
        break;
    case SP_STEAL:
        if (w < 1000) blit(P_CHICKEN, 322 - w / 45 + (g->pose == P_WORKS ? g->t / 5 % 2 : 0), ROOM_Y + 153 - 25, false, true, 0);
        else lbox(300, ROOM_Y + 150, 40, 2, 0xe8ecf4), lbox(312, ROOM_Y + 147, 14, 2, 0xf4ecd8), lbox(310, ROOM_Y + 146, 3, 4, 0xf4ecd8);
        break;
    case SP_UNROLL: {
        int n = w * 150 / 1000, r = 7 - w * 5 / 1000;
        for (int y = 0; y < (w ? (w > 300 ? 72 : 10 + w * 62 / 300) : 8); y++) lbox(238, ROOM_Y + 164 + y, 9, 1, y % 11 ? 0xfafaff : 0xc8ccdc);
        for (int i = 0; i < n; i++) { int y = FLOOR - 9 + (wave(i * 9) >> 10) + (wave(i * 4 + 40) >> 11); lbox(240 + i, ROOM_Y + y, 1, 7, i % 11 ? 0xfafaff : 0xc8ccdc), ldot(240 + i, ROOM_Y + y + 7, 0x8890b0); }
        for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r) ldot(242 + x, ROOM_Y + 164 + y, x * x + y * y < 5 ? 0xa07850 : x * x + y * y > (r - 1) * (r - 1) ? 0xd0d4e4 : 0xfafaff);
        break; }
    case SP_KEYS: {
        const struct thing *t = 0;
        for (int i = 0; i < p->nthing; i++) if (g->thing[i].kind == K_SCREEN && g->thing[i].state == T_STANDS) t = &g->thing[i];
        if (!t || !w) break;
        int x = (t->x >> 8) - 14, y = ROOM_Y + (t->y >> 8) - 36 + 8;
        box(x, y, 28, 15, 0xf4f8ff, 256);
        for (int i = 0; i < w / 16 && i < 62; i++) if (i * 7 % 5) box(x + 2 + i % 12 * 2, y + 2 + i / 12 * 3 % 12, 1, 2, 0x283048, 256);
        break; }
    }
}
static int cat_pic(const struct night *g)
{
    int b = sh_.age % 190;
    if (g->pose == P_TOLD) return P_C_SMUG + (g->pose_t / 20 & 1);
    if (g->pose == P_COUGHS) return P_C_HAIR + (g->pose_t / 12 & 1);
    if (g->pose == P_BOX_) return P_C_BOX + (man_here(g) ? g->pose_t / 30 & 1 : 2);
    if (g->pose == P_NAP_) return P_C_NAP + (g->pose_t / 36 & 1);
    if (g->pose == P_LOAF_) return P_C_LOAF + (g->pose_t / 36 & 1);
    if (g->pose == P_EATS) return P_C_EAT + (g->pose_t / 10 & 1);
    if (g->meow && !g->air && !g->vx) return P_C_MEOW + (g->meow < 36 && g->meow > 12);
    if (g->pose == P_ANGEL_) return man_here(g) || g->h == H_STAIRS ? P_C_ANGEL + (g->pose_t / 30 & 1) : P_C_SMUG + (g->pose_t / 30 & 1);
    if (g->pose == P_WORKS) return g->p->special == SP_STEAL ? P_C_PAW + (g->t / 8) % 3 : P_C_SCRATCH + (g->t / 7 & 1);
    if (g->air) return g->vy < 0 ? P_C_LEAP : P_C_DROP;
    if (g->paw) return P_C_PAW + (g->paw > 12 ? 0 : g->paw > 6 ? 2 : 1);
    if (gabs(g->vx) > 420) return P_C_RUN + ((g->x >> 8) * g->dir / 7 & 7);
    if (gabs(g->vx) > 40) return P_C_WALK + ((g->x >> 8) * g->dir / 4 & 7);
    if (g->landed) return P_C_WALK + 4;
    if (g->still > 700) return P_C_FLOP + (g->still / 40 & 1);
    if (g->still > 420) return P_C_WASH + (g->still / 14 & 1);
    if (g->still > 380) return P_C_STRETCH;
    if (g->still > 110) return b < 8 ? P_C_SIT + 2 : P_C_SIT + (sh_.age / 40 & 1);
    return P_C_STAND;
}
static void man_draw(const struct night *g)
{
    int f, y = ROOM_Y + FLOOR - 4 - 154;
    switch (g->h) {
    case H_SWEEPS: f = P_HSWEEP + (g->ht / 7 & 3); break;
    case H_POURS: f = P_HPOUR; break;
    case H_LOOKS: f = g->ht < 60 ? P_HLOOK : P_HSTAND; break;
    case H_CROSS: f = P_HCROSS + (g->ht > 70); break;
    case H_SLIPS: f = P_HSHRUG; break;
    default: f = P_HWALK + (g->hstep / 9 & 7);
    }
    if (gabs(g->hx - g->p->door) < 26) {        /* the door is open */
        box(26, ROOM_Y + 64, 68, 158, 0xf0c888, 256), box(26, ROOM_Y + 64, 68, 158, 0x8c6048, 90), box(84, ROOM_Y + 64, 10, 158, 0xd8c4a0, 256), box(83, ROOM_Y + 64, 1, 158, 0x3c2834, 256);
    }
    blit(f, g->hx - 42, y, g->face < 0, true, 0);
    if (g->sus > 4 && g->h != H_CROSS) {
        int x = g->hx - 16, Y = y - 10;
        box(x - 1, Y - 1, 34, 7, 0x120c1c, 256), box(x, Y, 32, 5, 0x40384c, 256), box(x, Y, g->sus * 32 / 100, 5, g->sus > 65 ? 0xff4c40 : 0xffc040, 256);
        say_mid(g->hx, Y - 16, g->sus > 65 ? "?!" : "?", g->sus > 65 ? 0xff6050 : 0xffe080);
    }
}
static void watch_events(const struct night *g) /* what flies off when something happens */
{
    struct show *s = &sh_;
    for (int i = 0; i < MESSES; i++) {
        const struct mess *m = &g->mess[i];
        bool is = m->state != 0;
        if (is && !s->had[i]) {
            const struct thing_info *k = &thing_info[m->kind];
            for (int n = 0; n < (k->lands == 2 ? 3 : 14 + k->noise * 2); n++) fling(0, m->x + roll(16) - 8, FLOOR - 4 - roll(14), roll(900) - 450, -200 - roll(900), 34 + roll(24), k->bit[roll(3) == 0], 1 + roll(3));
            for (int n = 0; n < 6; n++) fling(1, m->x + roll(30) - 15, FLOOR - roll(6), roll(500) - 250, -roll(120), 20 + roll(14), 0xc8c0d8, 2);
        }
        if (!is && s->had[i]) for (int n = 0; n < 4; n++) fling(1, m->x + roll(24) - 12, FLOOR, roll(200) - 100, -roll(100), 18, 0xc8c0d8, 2);
        s->had[i] = is;
    }
    int x = g->x >> 8, y = g->y >> 8;
    for (int i = 0; i < g->nev; i++) {
        if (g->ev[i] == EV_LAND || g->ev[i] == EV_ZOOM) for (int n = 0; n < 4; n++) fling(1, x + roll(20) - 10, y - 1, roll(300) - 150, -40, 14, 0xb0a8c4, 2);
        if (g->ev[i] == EV_SCRATCH) for (int n = 0; n < 3; n++) fling(0, x + g->dir * 14, y - 40 + roll(16), roll(400) - 200, -roll(300), 40, g->p->special == SP_SHAKE ? 0x3c9c58 : 0xf0c890, 2);
        if (g->ev[i] == EV_CRUNCH || g->ev[i] == EV_BAG) for (int n = 0; n < 6; n++) fling(0, x + g->dir * 22, y - 8, roll(500) - 250, -200 - roll(400), 30, 0xf4c040, 2);
        if (g->ev[i] == EV_POUR) for (int n = 0; n < 12; n++) fling(0, g->p->bowl + roll(14) - 7, FLOOR - 70 + roll(40), 0, 0, 30, 0xa86438, 2);
    }
    if (g->zoom && gabs(g->vx) > 500 && g->t % 3 == 0) fling(1, x - g->dir * 18, y - 2 - roll(8), -g->dir * 100, -30, 16, 0xd8d0f0, 2);
}
static void bar(int x, int y, int w, int v, int most, uint32_t c)
{
    box(x - 1, y - 1, w + 2, 7, 0x120c1c, 256), box(x, y, w, 5, 0x3a3450, 256), box(x, y, w * v / most, 5, c, 256), box(x, y, w * v / most, 1, 0xffffff, 90);
}
static void plan(const struct place *p, const bool *done, int x, int y, int step)
{
    for (int i = 0; i < NTASK; i++) {
        blit(P_PAWMARK + done[i], x, y + i * step, false, false, 0);
        say(x + 24, y + i * step + 2, p->task[i].text, done[i] ? 0xffc84c : 0xf0ecf8);
    }
}
static int bottom = FH;                         /* how far down can be seen */
static void scene_draw(const struct night *g, int v0, int v1, int top, bool hud)        /* v0 to v1, from top down: what will be seen of it */
{
    struct show *s = &sh_;
    const struct place *p = g->p;
    int quake = g->shake ? (g->shake & 1 ? 1 : -1) * (g->shake > 5 ? 2 : 1) : 0, x = g->x >> 8, y = ROOM_Y + (g->y >> 8);
    outside();
    memcpy(fb[UP_Y], lit, sizeof(uint32_t) * FW * (UP_H + RH));
    /* upstairs */
    int bed = g->h == H_ASLEEP ? (g->noise > 45 ? 4 : (int[]){ 0, 1, 2, 3 }[s->age / 34 & 3]) : g->h == H_WAKES ? (g->ht < 12 ? 4 : 5) : 6;
    blit(P_BED + bed, 159, UP_Y + 12, false, true, 0);
    if (g->h == H_ASLEEP && g->noise <= 45)
        for (int k = 0; k < 3; k++) { int a = (s->age + k * 40) % 120; if (a < 100) say(214 + a / 5 + (wave(a * 5) >> 11), UP_Y + 34 - a / 4, "z", mixed(0xb8c8ff, 0x54588c, a * 2)); }
    /* the room */
    blit(P_BOWL + (g->bowl != 0), p->bowl - 16, ROOM_Y + FLOOR - 13, false, true, 0);
    work_draw(g);
    for (int i = 0; i < p->nthing; i++) {
        const struct thing *t = &g->thing[i];
        const struct thing_info *k = &thing_info[t->kind];
        if (t->state == T_STANDS) {
            int X = (t->x >> 8) - k->w / 2 - 1, Y = ROOM_Y + (t->y >> 8) - k->h - 1;
            if (p->special == SP_SHAKE && g->pose == P_WORKS && t->x < 230 * 256) X += g->t / 3 % 3 - 1;
            if (t->rock > 2) spun(P_T_VASE + t->kind, X + k->w / 2 + 1, Y + k->h / 2 + 1, wave(t->rock * 24) >> 9);
            else blit(P_T_VASE + t->kind, X, Y, false, true, 0);
        }
    }
    for (int i = 0; i < MESSES; i++) if (g->mess[i].state) mess_draw(&g->mess[i]);
    if (man_here(g)) man_draw(g);
    if (g->crisps < 3) blit(P_T_CRISPS, p->crispx - 12 + (g->crisps ? g->t / 4 % 2 : 0), ROOM_Y + p->crispy - 30, false, true, 0);
    else if (g->crisps == 3) blit(P_FLAKES, p->crispx - 25, ROOM_Y + p->crispy - 16, false, true, 0);
    if (g->hairball) blit(P_HAIRBALL, g->hairball - 9, ROOM_Y + FLOOR - 8, false, true, 0);
    if (g->pose != P_BOX_) blit(P_CARTON, p->box - 19, ROOM_Y + FLOOR - 20, false, true, 0);
    for (int i = 0; i < p->nthing; i++) {
        const struct thing *t = &g->thing[i];
        if (t->state == T_FALLS) spun(P_T_VASE + t->kind, t->x >> 8, ROOM_Y + (t->y >> 8) - thing_info[t->kind].h / 2, t->turn);
    }
    specks_draw();
    if (!g->air) for (int i = -15; i <= 15; i++) if (y < UNDER_Y) { int q = y + 1; if (x + i >= 0 && x + i < FW && (i & 1 || gabs(i) < 11)) fb[q][x + i] = mixed(fb[q][x + i], 0x080614, 120); }
    blit(cat_pic(g), x - 36, y - 51, g->dir < 0, true, 0);
    if (g->dot && (g->dot > 60 || g->dot / 4 & 1)) {
        int X = g->dotx >> 8, Y = ROOM_Y + (g->doty >> 8) - 3;
        for (int b = -5; b <= 5; b++) for (int a = -5; a <= 5; a++) if (a * a + b * b < 28 && X + a >= 0 && X + a < FW) fb[Y + b][X + a] = a * a + b * b < 6 ? 0xffd0c8 : a * a + b * b < 11 ? 0xff3428 : mixed(fb[Y + b][X + a], 0xff2020, 100);
    }
    if (quake) for (int r = ROOM_Y; r < UNDER_Y; r++) memmove(quake > 0 ? fb[r] + quake : fb[r], quake > 0 ? fb[r] : fb[r] - quake, sizeof(uint32_t) * (size_t)(FW - gabs(quake)));
    if (g->pop_t) { char t[24]; join(t, "+", g->pop, g->chain > 1 && g->pop_y == FLOOR - 34 ? "" : ""); say_mid(g->pop_x < v0 + 30 ? v0 + 30 : g->pop_x > v1 - 30 ? v1 - 30 : g->pop_x, ROOM_Y + g->pop_y - (60 - g->pop_t) / 3, t, 0xffe070); if (g->chain > 1 && g->pop_t > 20) { join(t, "x", g->chain, ""); say_mid(g->pop_x, ROOM_Y + g->pop_y - 16 - (60 - g->pop_t) / 3, t, 0xff9048); } }
    if (g->cat.t) bubble(x, y - (g->pose == P_ANGEL_ ? 54 : g->pose == P_NAP_ ? 22 : 44), g->cat.text, 0x181020, 0xfdfaf0, v0, v1);
    if (g->man.t) {
        if (man_here(g)) bubble(g->hx, ROOM_Y + FLOOR - 154, g->man.text, 0xffffff, 0x9c3c54, v0, v1);
        else if (g->h <= H_WAKES) bubble(g->h == H_WAKES ? 214 : 200, UP_Y + (g->h == H_WAKES ? 26 : 38), g->man.text, 0xffffff, 0x9c3c54, v0, v1);
    }
    if (!hud) return;
    /* how it is going: in the corner over his bedroom window */
    int m = g->t * 60 / HOUR, X = v1 - 100, Y = (top > UP_Y ? top : UP_Y) + 5;
    char t[40];
    num(t, m);
    char c[12] = "3:00";
    if (g->over == 1) c[0] = '4';
    else if (m > 9) c[2] = t[0], c[3] = t[1];
    else c[3] = t[0];
    box(X - 6, Y - 3, 104, 78, 0x181228, 150);
    say(X, Y, c, m >= 50 && g->t / 20 & 1 ? 0xffb0a0 : 0xff6050);
    for (int i = 0; i < 3; i++) say(X + 62 + i * 11, Y, "x", i < g->strikes ? 0xff4c40 : 0x4c4668);
    num(t, g->score), say(X, Y + 15, t, 0xffe070);
    for (int i = 0; i < NTASK; i++) blit(P_PAWMARK + g->done[i], X - 2 + i * 18, Y + 30, false, false, 0);
    say(X, Y + 45, "Hunger", 0xf0ecf8), bar(X + 48, Y + 50, 44, 1, 1, g->t / 30 & 1 ? 0xff5c44 : 0xff8c50);     /* it has never been anything else */
    say(X, Y + 58, "Zoomies", g->charge >= 100 && g->t / 12 & 1 ? 0xffe070 : 0xf0ecf8), bar(X + 54, Y + 63, 38, g->zoom ? g->zoom * 100 / 330 : g->charge, 100, g->charge >= 100 || g->zoom ? 0x70f0a0 : 0x5090e0);
    /* how well the human sleeps */
    if (g->h == H_ASLEEP) bar(220, UP_Y + 79, 90, g->noise, 100, g->noise > 70 ? 0xff5c44 : g->noise > 45 ? 0xffc040 : 0x60b0f0);
    if (g->h == H_STAIRS || g->h == H_WAKES) say_mid((v0 + v1) / 2, ROOM_Y + 30, g->t / 14 & 1 ? "SOMEBODY IS COMING" : "LOOK INNOCENT", g->t / 14 & 1 ? 0xff7060 : 0xffe070);
    if (g->task_t) { int e = 24 + wide(p->task[g->task_i].text) + 16, q = (v0 + v1) / 2 - e / 2; box(q, ROOM_Y + 48, e, 20, 0x181228, 220), box(q, ROOM_Y + 48, e, 1, 0xffc84c, 256), box(q, ROOM_Y + 67, e, 1, 0xffc84c, 256), blit(P_PAWMARK + 1, q + 5, ROOM_Y + 51, false, false, 0), say(q + 26, ROOM_Y + 52, p->task[g->task_i].text, 0xffe8a0); }
    /* the plan, where there is room under the floor */
    for (int i = 0; i < NTASK && bottom == FH; i++) {
        int a = (i % 2 ? (v0 + v1) / 2 + 6 : v0 + 14), b = UNDER_Y + 9 + i / 2 * 16;
        blit(P_PAWMARK + g->done[i], a, b, false, false, 0), say(a + 21, b + 1, p->task[i].text, g->done[i] ? 0xffc84c : 0xa8a0c0);
    }
}
