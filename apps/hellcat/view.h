#pragma once
/*
 * Hellcat: the room as he sees it, his paws, and what is written on top
 * (original; docs/HELLCAT.md). Nothing here is the machine's, so the tests
 * can draw it too.
 */
#include "apps/hellcat/render.h"
#include "apps/hellcat/world.h"

/* ---- the whole picture, and words on it ---- */
static uint32_t *vw_px;                         /* bytes 0 R G B */
static int vw_w, vw_h, vw_stride;
static const uint8_t *vw_font;                  /* 95 letters from the space on: how wide, then 14 rows of 16 bits */
enum { LETTER = 29 };
static uint32_t vw_mix(uint32_t a, uint32_t b, int t)           /* t of 256 */
{
    uint32_t q = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return q | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}
static void vw_box(int x, int y, int w, int h, uint32_t c, int t)
{
    int x1 = MIN(x + w, vw_w), y1 = MIN(y + h, vw_h);
    x = MAX(x, 0), y = MAX(y, 0);
    uint32_t s = __builtin_bswap32(c);
    for (; y < y1; y++)
        for (int i = x; i < x1; i++) {
            uint32_t *q = &vw_px[y * vw_stride + i];
            *q = t >= 256 ? s : vw_mix(*q >> 8, s >> 8, t) << 8;
        }
}
static int word_width(const char *s, int k)
{
    int w = 0;
    for (; *s; s++) if (*s >= 32 && *s < 127) w += vw_font[(*s - 32) * LETTER] * k;
    return w;
}
static void words_at(int x, int y, const char *s, int k, uint32_t c0, uint32_t c1)     /* y: the top; c0 above, c1 below */
{
    for (int pass = 0; pass < 2; pass++) {
        int at = x + (pass ? 0 : k);
        for (const char *p = s; *p; p++) {
            if (*p < 32 || *p >= 127) continue;
            const uint8_t *g = vw_font + (*p - 32) * LETTER;
            for (int r = 0; r < 14 * k; r++) {
                int yy = y + r + (pass ? 0 : k), bits = g[1 + r / k * 2] << 8 | g[2 + r / k * 2];
                if (!bits || yy < 0 || yy >= vw_h) continue;
                uint32_t c = __builtin_bswap32(pass ? vw_mix(c0, c1, MIN(r * 256 / (11 * k), 256)) : 0x08040c);
                for (int q = 0; q < g[0] * k; q++)
                    if (bits >> (15 - q / k) & 1 && at + q >= 0 && at + q < vw_w) vw_px[yy * vw_stride + at + q] = c;
            }
            at += g[0] * k;
        }
    }
}
static void words_mid(int x, int y, const char *s, int k, uint32_t c0, uint32_t c1) { words_at(x - word_width(s, k) / 2, y, s, k, c0, c1); }
static int words_in(int x, int y, int w, const char *s, uint32_t c, bool mid)          /* broken into lines; how far down it came */
{
    char row[120];
    while (*s) {
        int n = 0, keep = 0, width = 0;
        for (; s[n] && n < 118; n++) {
            if (s[n] == ' ') keep = n;
            char one[2] = { s[n], 0 };
            if ((width += word_width(one, 1)) > w) break;
        }
        if (!s[n]) keep = n;
        if (!keep) keep = MAX(n, 1);
        memcpy(row, s, (size_t)keep), row[keep] = 0;
        if (mid) words_mid(x + w / 2, y, row, 1, c, c); else words_at(x, y, row, 1, c, c);
        y += 13, s += keep;
        while (*s == ' ') s++;
    }
    return y;
}
/* One of the pictures, flat on the glass: x, y its feet; size: 256 for a dot a dot */
static void pic_at(int id, int x, int y, int size, const int light[3], int yclip0, int yclip1, bool flip)
{
    const struct sprite *s = &rd_sprites[id];
    if (!s->w || size < 8) return;
    uint32_t pal[256];
    for (int c = 8; c < 256; c++) {
        uint32_t v = rd_ramp[c], q[3] = { v >> 16 & 255, v >> 8 & 255, v & 255 };
        for (int k = 0; k < 3; k++) if (light && !rd_shine[c >> 3]) q[k] = MIN(q[k] * (uint32_t)light[k] >> 7, 255u);
        pal[c] = __builtin_bswap32(q[0] << 16 | q[1] << 8 | q[2]);
    }
    int w = s->w * size >> 8, h = s->h * size >> 8, x0 = x - ((flip ? s->w - s->ox : s->ox) * size >> 8), y0 = y - (s->oy * size >> 8);
    for (int r = MAX(yclip0 - y0, 0); r < h && y0 + r < yclip1; r++) {
        const uint8_t *row = rd_dots + s->at + MIN((r << 8) / size, s->h - 1) * s->w;
        uint32_t *px = vw_px + (y0 + r) * vw_stride + x0;
        for (int i = MAX(-x0, 0); i < w && x0 + i < vw_w; i++) {
            int u = MIN((i << 8) / size, s->w - 1), c = row[flip ? s->w - 1 - u : u];
            if (c) px[i] = pal[c];
        }
    }
}

/* ---- the skies: a cold night, a purple one, and one on fire ---- */
static uint32_t vw_sky[SKYW * SKYH];
static uint32_t sky_h(int x, int y, int s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 1442695041u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static int sky_noise(int x, int y, int cell, int s)             /* 0 to 255; goes round every SKYW */
{
    int a = x / cell, b = y / cell, n = SKYW / cell, fx = x % cell * 256 / cell, fy = y % cell * 256 / cell;
    fx = fx * fx / 256 * (768 - 2 * fx) / 256, fy = fy * fy / 256 * (768 - 2 * fy) / 256;
    int p = sky_h(a, b, s) & 255, q = sky_h((a + 1) % n, b, s) & 255, r = sky_h(a, b + 1, s) & 255, t = sky_h((a + 1) % n, b + 1, s) & 255;
    int u = p + (q - p) * fx / 256, v = r + (t - r) * fx / 256;
    return u + (v - u) * fy / 256;
}
static void sky_make(int kind)
{
    static const uint32_t top[3] = { 0x040818, 0x0c0620, 0x180408 }, low[3] = { 0x1c3058, 0x40204c, 0x8c2408 }, cloud[3] = { 0x243454, 0x583060, 0x481008 }, edge[3] = { 0x5878a0, 0x9868a0, 0xff7020 };
    int hy = SKYH - 40;
    for (int y = 0; y < SKYH; y++)
        for (int x = 0; x < SKYW; x++) {
            int up = MIN(y * 256 / hy, 256);
            uint32_t c = vw_mix(top[kind], low[kind], up * up / 256);
            uint32_t st = sky_h(x, y, 5) % 900;
            if (kind < 2 && st < 3 && y < hy - 20) c = st ? 0x7080a0 : 0xf0f4ff;
            int dx = x - 150, dy = y - 118, q = dx * dx + dy * dy;         /* the moon */
            if (q < 340) c = vw_mix(kind == 2 ? 0xffa050 : 0xf4f0d8, kind == 2 ? 0xc04818 : 0xb8b8b0, sky_noise(x, y, 8, 9));
            else if (q < 2600) c = vw_mix(c, kind == 2 ? 0xff8030 : 0xa0b0d8, (2600 - q) * 90 / 2600);
            int n = (sky_noise(x, y * 2 % 512, 64, 1) * 4 + sky_noise(x, y * 2 % 512, 32, 2) * 2 + sky_noise(x, y * 2 % 512, 16, 3)) / 7;
            int d = (n - 132) * 5;
            if (d > 0) c = vw_mix(c, d < 60 ? edge[kind] : cloud[kind], MIN(d * 3, 215));
            vw_sky[y * SKYW + x] = c;
        }
    /* the roofs of a town, chimneys and all; in that other place their windows are lit */
    for (int x = 0; x < SKYW;) {
        int w = 14 + sky_h(x, 1, 7) % 26, h = 10 + sky_h(x, 2, 7) % 22, pot = 3 + sky_h(x, 3, 7) % 8;
        w = MIN(w, SKYW - x);
        for (int i = 0; i < w; i++) {
            int t = h + MIN(MIN(i, w - 1 - i), 7) + (i >= pot && i < pot + 4 ? 9 : 0);
            for (int y = MAX(hy + 4 - t, 0); y < SKYH; y++) {
                uint32_t c = kind == 2 ? 0x100406 : 0x04050c;
                if (sky_h(x, i / 5, 4) % 4 == 0 && i % 5 > 1 && y > hy + 14 - h && (y - hy + h) % 9 > 4 && sky_h(x + i / 5, (y - hy + h) / 9, 6) % 3 == 0) c = kind == 2 ? 0xff8020 : 0xd0a040;
                vw_sky[y * SKYW + x + i] = c;
            }
        }
        x += w;
    }
    for (int i = 0; i < SKYW * SKYH; i++) vw_sky[i] = __builtin_bswap32(vw_sky[i]);
    rd_sky = vw_sky;
}

/* ---- one pair of eyes ---- */
static const int32_t thing_tall[] = { 0 };
static void light_at(int32_t x, int32_t y, int32_t z, int out[3])
{
    const uint8_t *a = air_at(W.p, x >> 4, y >> 4, z >> 4);
    for (int k = 0; k < 3; k++) out[k] = MIN(a[k] + 34, 300);
    for (int i = 0; i < nglow; i++) {
        const struct glow *g = &glows[i];
        int64_t dx = (x >> 4) - g->x, dy = (y >> 4) - g->y, dz = (z >> 4) - g->z, q = dx * dx + dy * dy + dz * dz, r = (int64_t)g->r * g->r;
        if (q < r) for (int k = 0; k < 3; k++) out[k] = MIN(out[k] + (int)(g->c[k] * (r - q) / r), 460);
    }
}
static int side_of(int32_t x, int32_t z, int yaw, bool *flip)   /* which of the five sides one sees */
{
    int a = (fatan(cam.x - (x >> 4), cam.z - (z >> 4)) - yaw + 4096) & 65535, s = a >> 13;
    *flip = s > 4;
    return s > 4 ? 8 - s : s;
}
static int weapon_low[WEAPONS] = { -48, -52, -52, -46, -56, -44 };  /* how far below the glass each is held */
static void view_draw(int who, int x, int y, int w, int h)
{
    struct player *p = &W.pl[who];
    (void)thing_tall;
    rd_px = vw_px + y * vw_stride + x, rd_w = w, rd_h = h, rd_stride = vw_stride, rd_f = MAX(w * 170 / 320, h * 170 / 200 * 7 / 8), rd_far = 90 * 256;
    if (h * 2 <= w) rd_f = w * 150 / 320;
    /* what shines */
    nglow = 0;
    for (int i = 0; i < 2; i++) {
        const struct player *o = &W.pl[i];
        if (o->in && o->frame > 9 && o->gun != A_CLAWS && o->gun != A_HAIR) light_add(o->x >> 4, (o->y + ONE) >> 4, o->z >> 4, 6 * 256, o->gun == A_TAILS ? 70 : 150, o->gun == A_TAILS ? 110 : 100, o->gun == A_TAILS ? 220 : 40);
    }
    for (int i = 0; i < SHOTS && nglow < GLOWS - 4; i++) {
        const struct shot *s = &W.shot[i];
        if (s->kind == SH_FIRE || s->kind == SH_LETTER) light_add(s->x >> 4, s->y >> 4, s->z >> 4, 900, 170, 80, 20);
        if (s->kind == SH_GOO) light_add(s->x >> 4, s->y >> 4, s->z >> 4, 800, 40, 150, 20);
        if (s->kind == SH_SOUL) light_add(s->x >> 4, s->y >> 4, s->z >> 4, 800, 60, 90, 200);
    }
    for (int i = 0; i < FXS && nglow < GLOWS; i++)
        if (W.fx[i].t && W.fx[i].pic == FX_BOOM && W.fx[i].t < 16) light_add(W.fx[i].x >> 4, W.fx[i].y >> 4, W.fx[i].z >> 4, 8 * 256, 260 - W.fx[i].t * 12, 130 - W.fx[i].t * 6, 40);
    if (W.dott) light_add(W.dotx >> 4, W.doty >> 4, W.dotz >> 4, 500, 200, 20, 10);
    int eye = p->dead ? MAX(CM(118) - p->dead * CM(4), CM(26)) : CM(118) + p->up + (fsin(p->bob) * MIN(fsqrt((int64_t)p->vx * p->vx + (int64_t)p->vz * p->vz), 120) >> 14);
    int shake = W.shake ? (int)(sky_h(W.time, who, 1) % (uint32_t)(W.shake * 24 + 1)) - W.shake * 12 : 0;
    cam_set(p->x >> 4, (p->y + eye) >> 4, p->z >> 4, (p->yaw + shake) & 65535, MIN(MAX(p->pitch + p->kick + shake / 2, -15000), 15000), p->dead ? MIN(p->dead * 260, 9000) : p->ouch * 14);
    for (int i = 0; i < rd_n; i++) if (rd_s[i].mover >= 0) rd_s[i].dy = W.p->mover[rd_s[i].mover].kind == MV_STILL ? 0 : W.mv[rd_s[i].mover].dy >> 4;
    draw_place();
    int l[3];
    for (int i = 0; i < W.nitem; i++) {
        const struct item *t = &W.item[i];
        if (t->gone) continue;
        light_at(t->x, t->y + ONE / 2, t->z, l);
        bool pick = t->kind < T_BOX;
        int32_t up = pick ? (fsin(W.time * 420 + i * 9000) + 16384) * 20 >> 15 : 0;
        if (pick) for (int k = 0; k < 3; k++) l[k] = MAX(l[k], 120);
        draw_shadow(t->x >> 4, (t->y >> 4) + 2, t->z >> 4, t->kind < T_BARREL ? 50 : 90);
        draw_sprite(S_THING + (t->kind - T_MILK) * S_PER + (W.time / 9 + i) % S_PER, t->x >> 4, (t->y >> 4) + up, t->z >> 4, false, l, 256, 256, t->t ? 0xff6020 : 0);
    }
    for (int i = 0; i < W.nfoe; i++) {
        const struct foe *f = &W.foe[i];
        if (!f->kind || f->state == F_WAITING) continue;
        const struct foe_is *k = &foe_is[f->kind - T_MOUSE];
        light_at(f->x, f->y + CM(k->h) / 2, f->z, l);
        int base = (f->kind - T_MOUSE) * S_FOE;
        if (f->state == F_GONE) { draw_sprite(FX_REMAINS + f->kind - T_MOUSE, f->x >> 4, f->y >> 4, f->z >> 4, false, l, 256, 256, 0); continue; }
        if (f->state == F_DYING) { draw_sprite(base + S_DIE + MIN(f->t / 8, 3), f->x >> 4, f->y >> 4, f->z >> 4, false, l, 256, 256, 0); continue; }
        bool flip;
        int side = side_of(f->x, f->z, f->yaw, &flip), pose;
        int at = f->kind == T_CUCUMBER ? 26 : 22;
        if (f->state == F_HURT) pose = f->t < 0 && f->t / 8 & 1 ? 0 : 6;
        else if (f->state == F_HITTING) pose = f->t < at - 5 ? 4 : f->t < at + 10 ? 5 : 0;
        else pose = f->state == F_ASLEEP && !k->flies ? 0 : (W.time + i * 5) * k->speed / 2600 % 4;
        draw_shadow(f->x >> 4, k->flies ? floor_under(f->x, f->y, f->z, 300, &(int){ 0 }) >> 4 : f->y >> 4, f->z >> 4, k->r * 2);
        draw_sprite(base + pose * S_SIDES + side, f->x >> 4, f->y >> 4, f->z >> 4, flip, l, 256, 256, f->state == F_HURT && f->t >= 0 && f->t < 4 ? 0xffffff : f->kind == T_CUCUMBER && f->state == F_HITTING && f->t / 3 & 1 ? 0xffffff : 0);
    }
    for (int i = 0; i < 2; i++) {               /* the other cat: there is only one Edwin, so it is his reflection */
        const struct player *o = &W.pl[i];
        if (i == who || !o->in) continue;
        light_at(o->x, o->y + ONE / 2, o->z, l);
        draw_shadow(o->x >> 4, o->y >> 4, o->z >> 4, 80);
        draw_sprite(S_FACE + (o->dead ? FACE_DEAD : 1), o->x >> 4, (o->y >> 4) + 130, o->z >> 4, false, l, 330, 256, 0);
    }
    for (int i = 0; i < SHOTS; i++) {
        const struct shot *s = &W.shot[i];
        if (!s->kind) continue;
        light_at(s->x, s->y, s->z, l);
        int pic = s->kind == SH_SOUL ? FX_STAR : FX_LETTER + (s->kind - 1) * 2;
        draw_sprite(pic + (W.time / 4 & 1), s->x >> 4, s->y >> 4, s->z >> 4, s->life & 8, l, s->kind == SH_SOUL ? MIN(256, (50 - MIN(s->life, 48)) * 28) : 256, 256, s->kind == SH_SOUL ? 0x4080ff : 0);         /* souls grow as they go */
    }
    for (int i = 0; i < SPECKS; i++) if (W.speck[i].left) draw_speck(W.speck[i].x >> 4, W.speck[i].y >> 4, W.speck[i].z >> 4, W.speck[i].size, W.speck[i].c, 256);
    if (W.dott) {
        const struct player *o = &W.pl[0].gun == &W.pl[who].gun ? p : &W.pl[0];
        if (o->gun == A_LASER && o->cool) {
            int32_t a[3] = { (o->x + (int32_t)((int64_t)fcos(o->yaw) * CM(14) >> 14)) >> 4, (o->y + CM(98)) >> 4, (o->z - (int32_t)((int64_t)fsin(o->yaw) * CM(14) >> 14)) >> 4 }, b[3] = { W.dotx >> 4, W.doty >> 4, W.dotz >> 4 };
            draw_beam(a, b, 7, 0xff4030);
        }
        draw_speck(W.dotx >> 4, W.doty >> 4, W.dotz >> 4, 26, 0xff3020, 190), draw_speck(W.dotx >> 4, W.doty >> 4, W.dotz >> 4, 12, 0xffe0c0, 256);
    }
    for (int i = 0; i < FXS; i++) {
        const struct fx *f = &W.fx[i];
        static const int full[3] = { 128, 128, 128 };
        if (f->t) draw_sprite(f->pic + MIN((f->t - 1) / f->each, f->n - 1), f->x >> 4, f->y >> 4, f->z >> 4, false, full, f->size, f->pic >= FX_PUFF && f->pic < FX_STAR ? 170 : 256, 0);
    }
    draw_haze(W.p->fogc, W.p->fog);
    /* his paws */
    if (!p->dead && W.time > 1) {
        light_at(p->x, p->y + ONE, p->z, l);
        int grey = (l[0] + l[1] + l[2]) / 3;
        for (int k = 0; k < 3; k++) l[k] = p->gun == A_CLAWS ? MIN((l[k] + grey) / 4 + 24, 120) : MIN(l[k] + 24, 256);      /* he is a black cat */
        int size = MIN(w * 256 / 320, h * 256 / 170), down = p->swap ? (p->swap < 10 ? p->swap : 20 - p->swap) * h / 14 : 0, f = p->frame ? 1 + MIN((16 - p->frame) * 3 / 16, 2) : 0;
        int bx = fsin(p->bob / 2) * (p->air ? 0 : MIN(ABS(p->vx) + ABS(p->vz), 160)) / 16384 * w / 7000, by = ABS(bx) / 2 + p->kick / 40 + MAX(MIN(p->up / 260, 10), -10) + (p->climb ? (W.time / 6 & 1) * 14 : 0);
        pic_at(S_WEAPON + p->gun * W_FRAMES + f, x + w / 2 + bx, y + h + weapon_low[p->gun] * size / 256 + down + by, size, l, y, y + h, false);
    }
}

/* ---- what he needs to know ---- */
static int lives_wide(int n) { return 16 + (n > 9) * 6; }
static void hud_draw(int who, int x, int y, int w, int h, int clock)
{
    struct player *p = &W.pl[who];
    char s[40];
    vw_box(x, y, w, h, p->red > p->gold * 6 ? 0xc01010 : 0xffd040, p->red > p->gold * 6 ? MIN(p->red * 2, 170) : p->gold * 5);
    if (p->nip) vw_box(x, y, w, h, 0x40ff60, p->nip < 180 && p->nip / 12 & 1 ? 0 : 38 + (fsin(W.time * 700) >> 10));
    if (W.done > 1) vw_box(x, y, w, h, 0x000000, MIN(W.done * 5, 256));
    if (!p->dead) {                             /* where it will go */
        int cx = x + w / 2, cy = y + h / 2;
        uint32_t c = p->gun == A_LASER ? 0xff5040 : 0xe8f0d0;
        vw_box(cx - 5, cy, 3, 1, c, 200), vw_box(cx + 3, cy, 3, 1, c, 200), vw_box(cx, cy - 5, 1, 3, c, 200), vw_box(cx, cy + 3, 1, 3, c, 200);
    }
    int b = y + h - 34;
    static const int full[3] = { 128, 128, 128 };
    /* the face says it all */
    int hurt = p->hp > 75 ? 0 : p->hp > 45 ? 1 : p->hp > 20 ? 2 : 3, look = W.time / 50 % 8, f;
    f = p->dead ? FACE_DEAD : p->nip ? FACE_NIP : p->ouch > 14 ? FACE_OUCH : p->grin ? FACE_GRIN : p->meow > 200 ? FACE_OUCH : p->cool && (p->was & IN_FIRE) ? FACE_MAD : W.time % 190 < 8 ? FACE_BLINK : hurt * 3 + (look == 2 ? 0 : look == 5 ? 2 : 1);
    vw_box(x + 4, b, 116, 30, 0x0c0814, 150), vw_box(x + 4, b, 116, 1, 0x806090, 160);
    pic_at(S_FACE + f, x + 23, b + 17, 190, full, y, y + h, false);
    ksnprintf(s, sizeof s, "%d", MAX(p->hp, 0));
    words_at(x + 46, b + 1, s, 2, p->hp > 25 ? 0xffffff : 0xffb0a0, p->hp > 25 ? 0xffa040 : 0xe02020);
    if (p->armour) ksnprintf(s, sizeof s, "+%d", p->armour), words_at(x + 88, b + 9, s, 1, 0xd0e8ff, 0x60a0ff);
    if (p->gun) {
        static const uint8_t what[AMMOS] = { T_BONES, T_HAIR, T_CELL, T_SOUL };
        int a = gun_is[p->gun].ammo;
        ksnprintf(s, sizeof s, "%d", p->ammo[a]);
        int ww = word_width(s, 2);
        vw_box(x + w - ww - 46, b, ww + 42, 30, 0x0c0814, 150), vw_box(x + w - ww - 46, b, ww + 42, 1, 0x806090, 160);
        words_at(x + w - 10 - ww, b + 1, s, 2, 0xffffff, 0xffc040);
        pic_at(S_THING + (what[a] - T_MILK) * S_PER, x + w - ww - 28, b + 25, 256, full, y, y + h, false);
    }
    /* the hour, in the corner */
    int m = clock / 540;
    ksnprintf(s, sizeof s, "%d:%02d AM", 3 + m / 60, m % 60);
    int cw = word_width(s, 1);
    vw_box(x + w - cw - 12, y + 4, cw + 8, 15, 0x0c0814, 150), words_at(x + w - cw - 8, y + 5, s, 1, 0xa0ffb0, 0x30d060);
    /* how many of him are left */
    int lw = lives_wide(W.lives) + 20 + 14 * ((p->keys & 1) + (p->keys >> 1 & 1) + (p->keys >> 2 & 1));
    vw_box(x + 4, y + 4, lw, 15, 0x0c0814, 150);
    pic_at(S_FACE + 1, x + 13, y + 12, 80, full, y, y + h, false);
    ksnprintf(s, sizeof s, "%d", MAX(W.lives, 0)), words_at(x + 23, y + 5, s, 1, 0xffffff, 0xffd080);
    for (int k = 0, at = x + 38; k < 3; k++) if (p->keys >> k & 1) {
        static const uint32_t kc[3] = { 0x60d0ff, 0xffe040, 0xff6060 };
        vw_box(at, y + 7, 10, 9, kc[k], 256), vw_box(at + 3, y + 9, 4, 5, 0x181020, 256), at += 14;
    }
    if (W.boss && W.foe[W.boss - 1].state != F_GONE && W.foe[W.boss - 1].state != F_WAITING && W.foe[W.boss - 1].state != F_ASLEEP) {
        const struct foe *q = &W.foe[W.boss - 1];
        int most = foe_is[q->kind - T_MOUSE].hp * (W.skill == 0 ? 75 : 100) / 100 * (W.pl[1].in ? 3 : 2) / 2, bw = MIN(w - 150, 200);
        static const char *const nm[3] = { "THE VET", "THE THIEVING MAGPIE", "THE THREE-HEADED DOG" };
        vw_box(x + w / 2 - bw / 2 - 1, y + 20, bw + 2, 6, 0x0c0814, 200), vw_box(x + w / 2 - bw / 2, y + 21, MAX(bw * q->hp / MAX(most, 1), 0), 4, 0xe03020, 256);
        words_mid(x + w / 2, y + 5, nm[q->kind - T_VET], 1, 0xffffff, 0xff9060);
    }
    if (W.p->arena) ksnprintf(s, sizeof s, "Wave %d", W.wave), words_mid(x + w / 2, y + 5, s, 1, 0xffffff, 0xffc060);
    if (W.sayt && W.say) words_in(x + 30, y + (W.boss ? 32 : 26), w - 60, W.say, 0xffe8a0, true);
    if (p->dead > 40) words_mid(x + w / 2, y + h / 2 - 20, W.lives > 0 ? "Always lands on his feet" : "That was all nine", 1, 0xffffff, 0xff8060);
}

/* ---- the plan of the place, as far as he has seen it ---- */
static uint8_t seen_[MX * MZ];
static void seen_step(void)                     /* a few looks round every tick */
{
    for (int i = 0; i < 2; i++) {
        const struct player *p = &W.pl[i];
        if (!p->in) continue;
        for (int k = 0; k < 4; k++) {
            int a = (W.time * 7919 + k * 16384 + i * 5000) & 65535;
            for (int d = 0; d < 22; d++) {
                int32_t x = p->x + (int32_t)((int64_t)fsin(a) * d * ONE >> 14), z = p->z + (int32_t)((int64_t)fcos(a) * d * ONE >> 14);
                int cx = x >> 12, cz = z >> 12;
                if (cx < 0 || cz < 0 || cx >= MX || cz >= MZ) break;
                seen_[cz * MX + cx] = 1;
                if (solid_at(x, p->y + CM(110), z)) break;
            }
        }
    }
}
static void plan_draw(int x, int y, int w, int h)
{
    const struct player *p = &W.pl[0];
    int k = MAX(h / 50, 3);
    vw_box(x, y, w, h, 0x06040c, 190);
    for (int cz = 0; cz < MZ; cz++)
        for (int cx = 0; cx < MX; cx++) {
            int dx = x + w / 2 + ((cx * ONE - p->x) * k >> 12), dy = y + h / 2 - ((cz * ONE + ONE - p->z) * k >> 12);
            if (!seen_[cz * MX + cx] || dx < x || dy < y || dx + k > x + w || dy + k > y + h) continue;
            bool wall = solid_at(cx * ONE + ONE / 2, p->y + CM(110), cz * ONE + ONE / 2);
            int fl = wall ? 0 : floor_under(cx * ONE + ONE / 2, p->y + CM(110), cz * ONE + ONE / 2, 40, &(int){ 0 });
            int up = (fl - p->y) / 2048;
            vw_box(dx, dy, k, k, wall ? 0xc08850 : up > 0 ? 0x506090 : up < 0 ? 0x202848 : 0x384068, wall ? 230 : 150);
        }
    for (int i = 0; i < W.nitem; i++) {
        const struct item *t = &W.item[i];
        if (t->gone || t->kind < T_KEYFISH || t->kind > T_KEYBIRD || !seen_[(t->z >> 12) * MX + (t->x >> 12)]) continue;
        static const uint32_t kc[3] = { 0x60d0ff, 0xffe040, 0xff6060 };
        vw_box(x + w / 2 + ((t->x - p->x) * k >> 12) - 2, y + h / 2 - ((t->z - p->z) * k >> 12) - 2, 5, 5, W.time / 12 & 1 ? kc[t->kind - T_KEYFISH] : 0xffffff, 256);
    }
    for (int i = 0; i < 2; i++) if (W.pl[i].in) {
        int ax = x + w / 2 + ((W.pl[i].x - p->x) * k >> 12), ay = y + h / 2 - ((W.pl[i].z - p->z) * k >> 12);
        for (int d = 0; d < 9; d++) vw_box(ax + (fsin(W.pl[i].yaw) * d >> 14) - 1, ay - (fcos(W.pl[i].yaw) * d >> 14) - 1, 2 + (d < 3), 2 + (d < 3), i ? 0x80ff80 : 0xffffff, 256);
    }
}
