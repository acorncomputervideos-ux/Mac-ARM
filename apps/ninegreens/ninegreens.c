/*
 * Nine Greens - miniature golf (0.82; original code, course and pictures;
 * docs/NATIVE.md). The course and how the ball rolls are course.h; this
 * draws them, takes the strokes and keeps the card, for one to four.
 */
#define THIS_GAME TG_NINEGREENS
#include "apps/common/app.h"
#include "apps/ninegreens/course.h"

enum { M_GAME = 129, M_EDIT = 130, M_HOLE = 131 };
enum { I_NEW1 = 1, I_NEW4 = 4, I_SKIP = 6, I_SOUND = 7, I_BEST = 8, I_QUIT = 10 };
enum { BAR = 116, W = GF_W, H = GF_H + BAR, MOST = 10 };

static struct canvas green;             /* what doesn't move on this hole */
static int nplayers = 1, player, hole, card[4][GF_HOLES];
static bool round_over, aiming, practice;       /* practice: one hole, again and again */
static int aim_x, aim_y, age, ended_at, banner_at;
static struct { int32_t best; } prefs;
static struct { int x, y, vx, vy, life; uint32_t c; } bit[90];      /* splashes, sand, fireworks; 1/16 px */
static char remark[60];
static const uint32_t ball_c[4] = { 0xffffff, 0xffd040, 0xff8090, 0x80d0ff };

static void spray(int x, int y, int n, int force, uint32_t c)
{
    for (int i = 0; i < (int)ARRAY_SIZE(bit) && n; i++)
        if (!bit[i].life) {
            int a = cv_rand(256), v = force / 3 + cv_rand(force);
            bit[i].x = x * 16;
            bit[i].y = y * 16;
            bit[i].vx = cv_cos(a) * v / 4096;
            bit[i].vy = cv_sin(a) * v / 4096 - force / 2;
            bit[i].life = 20 + cv_rand(26);
            bit[i].c = cv_mix(c, 0xffffff, cv_rand(140));
            n--;
        }
}
static void gf_event(int e, int x, int y)
{
    static uint32_t last;
    if (e == GE_KNOCK || e == GE_SQUEAK || e == GE_SAND) {
        if (TickCount() - last < 5)
            return;
        last = TickCount();
    }
    app_sound(199 + e);
    if (e == GE_SPLASH)
        spray(x, y, 26, 50, 0x60b0f0);
    else if (e == GE_SAND)
        spray(x, y, 3, 16, 0xe0c890);
    else if (e == GE_BOING)
        spray(x, y, 5, 26, 0xffe070);
    else if (e == GE_IN)
        spray(x, y, 34, 56, gf_at == &gf_hole[8] ? 0xff6020 : 0xffd850);
}

/* ---- the picture ---- */
static void line16(int x0, int y0, int x1, int y1, int width, uint32_t c)
{
    cv_begin();
    cv_line(x0, y0, x1, y1, width);
    cv_fill(c, c);
}
static bool in_shape(const int16_t *p, int x, int y)
{
    int k = 0;
    bool c = false;
    while (p[2 * k] != -1)
        k++;
    for (int i = 0, j = k - 1; i < k; j = i++)
        if ((p[2 * i + 1] > y) != (p[2 * j + 1] > y) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i])
            c = !c;
    return c;
}
static const int16_t *next_shape(const int16_t *p)
{
    while (*p != -1)
        p += 2;
    return p + 1;
}
static void trace(const int16_t *p, int dy)
{
    cv_begin();
    for (; *p != -1; p += 2)
        cv_pt(p[0] * 16, (p[1] + dy) * 16);
    cv_close();
}
static void tree(int x, int y, int r)
{
    cv_begin();
    cv_ellipse(x * 16 + 60, y * 16 + 90, r * 16, r * 14);
    cv_fill_at(0, 0, 70, 0, 0);
    for (int i = 0; i < 5; i++) {
        int a = i * 51 + x;
        cv_disc(x + cv_cos(a) * r / 9000, y + cv_sin(a) * r / 9000, r * 5 / 8, 0x3f9a48, 0x1f6a38);
    }
    cv_disc(x - r / 5, y - r / 4, r / 2, 0x78c860, 0x3f9a48);
}

static void paint_green(void)
{
    cv_use(&green);
    uint32_t keep = cv_seed;
    cv_seed = 77 + (uint32_t)hole * 991;
    cv_rect(0, 0, GF_W, GF_H, 0x2f7a3c);
    for (int i = 0; i < 2600; i++) {            /* rough grass */
        int x = cv_rand(GF_W), y = cv_rand(GF_H);
        cv_rect(x, y, 1, 2 + cv_rand(3), cv_rand(2) ? 0x3a8a46 : 0x276a34);
    }
    for (int i = 0; i < 60; i++) {
        static const uint32_t petal[] = { 0xffffff, 0xffe060, 0xff90b0, 0xb0a0ff };
        int x = cv_rand(GF_W), y = cv_rand(GF_H);
        uint32_t c = petal[cv_rand(4)];
        cv_rect(x - 1, y, 3, 1, c);
        cv_rect(x, y - 1, 1, 3, c);
        cv_rect(x, y, 1, 1, 0xf0a020);
    }
    const int16_t *p = gf_at->edge;
    for (int n = 0; *p != -2; n++, p = next_shape(p)) {
        bool on = n < gf_at->greens;
        if (on) {
            for (int i = 0; p[2 * i] != -1; i++) {      /* its shadow and its wooden rail */
                const int16_t *a = p + 2 * i, *b = a[2] == -1 ? p : a + 2;
                line16(a[0] * 16 + 40, a[1] * 16 + 90, b[0] * 16 + 40, b[1] * 16 + 90, 18 * 16, 0x1c5028);
            }
            for (int i = 0; p[2 * i] != -1; i++) {
                const int16_t *a = p + 2 * i, *b = a[2] == -1 ? p : a + 2;
                line16(a[0] * 16, a[1] * 16, b[0] * 16, b[1] * 16, 16 * 16, 0x8a5a30);
            }
            for (int i = 0; p[2 * i] != -1; i++) {
                const int16_t *a = p + 2 * i, *b = a[2] == -1 ? p : a + 2;
                line16(a[0] * 16, a[1] * 16 - 20, b[0] * 16, b[1] * 16 - 20, 11 * 16, 0xc89058);
            }
            trace(p, 0);
            cv_fill(0x5cc468, 0x48ac58);
            for (int y = 0; y < GF_H; y++)      /* mown in stripes */
                for (int x = 0; x < GF_W; x++)
                    if (((x + y) / 34 & 1) && in_shape(p, x, y))
                        cv_set(x, y, cv_mix(cv_get(x, y), 0xffffff, 18));
        } else {
            trace(p, 5);
            cv_fill_at(0, 0, 80, 3, 0);
            trace(p, 0);
            cv_fill(0xa87040, 0x7c4c28);
            trace(p, -4);
            cv_fill(0xe0a868, 0xc08048);
        }
    }
    for (const struct gf_part *f = gf_at->part; f < gf_at->part + 9 && f->kind; f++) {
        switch (f->kind) {
        case F_SLOPE:
            for (int x = 0; x < f->w; x++) {    /* lit from the left: up is light, down is dark */
                int t = f->a < 0 ? 70 : 90;
                for (int y = f->y + 1; y < f->y + f->h - 1; y++)
                    cv_set(f->x + x, y, cv_mix(cv_get(f->x + x, y), f->a < 0 ? 0xffffff : 0x083018, t * (f->a < 0 ? x : f->w - x) / f->w + 14));
            }
            for (int k = 0; k < 3; k++)
                for (int j = 0; j < 3; j++) {   /* arrows down the hill */
                    int d = f->a < 0 ? -1 : 1, x = f->x + 22 + k * 32, y = f->y + 30 + j * 40;
                    line16(x * 16, (y - 6) * 16, (x + 6 * d) * 16, y * 16, 26, 0xe8ffe0);
                    line16(x * 16, (y + 6) * 16, (x + 6 * d) * 16, y * 16, 26, 0xe8ffe0);
                }
            break;
        case F_SAND:
            cv_begin();
            cv_ellipse(f->x * 16, f->y * 16, f->w * 16 + 24, f->h * 16 + 24);
            cv_fill(0xa88848, 0xc8a868);
            cv_begin();
            cv_ellipse(f->x * 16, f->y * 16 + 20, f->w * 16, f->h * 16);
            cv_fill(0xe8d098, 0xf4e4b4);
            for (int i = 0; i < 60; i++) {
                int a = cv_rand(256), r = cv_rand(90);
                cv_set(f->x + cv_cos(a) * f->w * r / 100 / 4096, f->y + cv_sin(a) * f->h * r / 100 / 4096, 0xc0a060);
            }
            break;
        case F_WATER:
            cv_begin();
            cv_ellipse(f->x * 16, f->y * 16, f->w * 16 + 64, f->h * 16 + 64);
            cv_fill(0x8a8e98, 0xb8bcc4);
            cv_begin();
            cv_ellipse(f->x * 16, f->y * 16 + 16, f->w * 16, f->h * 16);
            cv_fill(0x2870b8, 0x58b0e8);
            break;
        case F_PIPE:
            for (int k = 0; k < 2; k++) {
                int x = k ? f->w : f->x, y = k ? f->h : f->y;
                cv_disc(x, y, 14, 0xe0e4ee, 0x707888);
                cv_disc(x, y, 11, 0x080810, 0x30303c);
            }
            break;
        case F_HILL:
            for (int y = -f->w; y <= f->w; y++)
                for (int x = -f->w; x <= f->w; x++) {
                    int d = ph_root(x * x + y * y);
                    if (d >= f->w || !in_shape(gf_at->edge, f->x + x, f->y + y))
                        continue;
                    int up = f->w - MAX(d, f->h), lit = 128 - (x + y) * 90 / MAX(d, 1);        /* rock, lit from the top left */
                    uint32_t c = cv_mix(0x4a9a50, 0x7a5a48, MIN(up * 400 / f->w, 256));
                    c = cv_mix(c, lit > 128 ? 0xffe8c0 : 0x201018, ABS(lit - 128) * 100 / 128);
                    if (((d / 9 + cv_sin(x * 3 + y * 2) / 2600) & 1) && d > f->h)
                        c = cv_mix(c, 0x301810, 26);
                    if (d < f->h)
                        c = cv_mix(0xffd040, 0xe04818, d * 256 / f->h);
                    cv_set(f->x + x, f->y + y, c);
                }
            break;
        }
    }
    if (hole != 8)
        cv_disc(gf_at->cup[0], gf_at->cup[1], GF_CUP + 1, 0x2c6c38, 0xa8e8a0);
    cv_disc(gf_at->cup[0], gf_at->cup[1], GF_CUP - 1, 0x080c08, 0x203020);
    cv_rect(gf_at->tee[0] - 1, gf_at->tee[1] - 22, 3, 44, 0xe8ffe0);
    for (int i = 0; i < 26; i++) {              /* trees, where there is room for them */
        int x = cv_rand(GF_W), y = cv_rand(GF_H), r = 14 + cv_rand(12);
        bool clear = y > 14;
        const int16_t *q = gf_at->edge;
        for (int n = 0; n < gf_at->greens; n++, q = next_shape(q))
            for (int a = 0; a < 256 && clear; a += 16)
                clear = !in_shape(q, x + cv_cos(a) * (r + 22) / 4096, y + cv_sin(a) * (r + 22) / 4096) && !in_shape(q, x, y);
        if (clear)
            tree(x, y, r);
    }
    cv_seed = keep;
    cv_use(&app_canvas);
}

static void draw_cat(int x, int y, int dy)      /* Edwin from above, on the way up or down */
{
    int d = dy < 0 ? -1 : 1, step = age / 5 % 2, sway = cv_sin(age * 5) / 1024;
    cv_begin();
    cv_ellipse(x * 16 + 24, y * 16 + 50, 10 * 16, 15 * 16);
    cv_fill_at(0, 0, 80, 0, 0);
    line16(x * 16, (y - d * 10) * 16, (x + sway) * 16, (y - d * 19) * 16, 56, 0x202028);
    line16((x + sway) * 16, (y - d * 19) * 16, (x + sway * 2) * 16, (y - d * 26) * 16, 48, 0x202028);
    for (int k = 0; k < 4; k++)
        cv_disc(x + (k & 1 ? 7 : -7), y + (k & 2 ? 8 : -8) + ((k == 0 || k == 3) == step ? 3 : -2), 3, 0x34343f, 0x202028);
    cv_disc(x, y - d * 5, 9, 0x3a3a46, 0x18181e);
    cv_disc(x, y + d * 3, 8, 0x3a3a46, 0x18181e);
    cv_disc(x, y + d * 10, 3, 0xffffff, 0xe4e4e0);              /* the spot, just showing */
    for (int k = -1; k <= 1; k += 2) {
        cv_begin();
        cv_pt((x + k * 2) * 16, (y + d * 11) * 16);
        cv_pt((x + k * 8) * 16, (y + d * 9) * 16);
        cv_pt((x + k * 7) * 16, (y + d * 16) * 16);
        cv_close();
        cv_fill(0x5e4654, 0x30303c);
    }
    cv_disc(x, y + d * 15, 7, 0x3a3a46, 0x18181e);
    cv_disc(x - 3, y + d * 18, 1, 0xe0e050, 0xe0e050);
    cv_disc(x + 3, y + d * 18, 1, 0xe0e050, 0xe0e050);
}

static void draw_duck(int x, int y, int d)
{
    cv_begin();
    cv_ellipse(x * 16, (y + 5) * 16, 15 * 16, 5 * 16);
    cv_fill_at(0x0c3868, 0x0c3868, 110, 0, 0);
    cv_begin();
    cv_ellipse(x * 16, y * 16, 13 * 16, 8 * 16);
    cv_fill(0xfff0a0, 0xe8b830);
    cv_begin();
    cv_pt((x - d * 10) * 16, (y - 3) * 16);
    cv_pt((x - d * 18) * 16, (y - 9) * 16);
    cv_pt((x - d * 13) * 16, (y + 3) * 16);
    cv_close();
    cv_fill(0xf8d860, 0xe8b830);
    cv_disc(x + d * 9, y - 10, 6, 0xfff0a0, 0xf0c840);
    cv_begin();
    cv_ellipse((x + d * 16) * 16, (y - 9) * 16, 5 * 16, 2 * 16);
    cv_fill(0xff9030, 0xe06010);
    cv_disc(x + d * 11, y - 12, 1, 0x101018, 0x101018);
}

static void draw_parts(bool over)               /* what lies on the green; then what stands over the ball */
{
    for (const struct gf_part *f = gf_at->part; f < gf_at->part + 9 && f->kind; f++) {
        int32_t x, y, x2, y2;
        if (f->kind == F_MILL && over) {        /* the mill itself, seen from the front, over its gap */
            int mx = f->x, top = 60;
            cv_begin();
            cv_pt((mx - 27) * 16, 226 * 16);
            cv_pt((mx - 19) * 16, (top + 26) * 16);
            cv_pt((mx + 19) * 16, (top + 26) * 16);
            cv_pt((mx + 27) * 16, 226 * 16);
            cv_close();
            cv_fill(0xffffff, 0xc8c8d8);
            cv_rect(mx - 6, 118, 12, 14, 0x506080);
            cv_rect(mx - 6, 160, 12, 14, 0x506080);
            cv_begin();
            cv_pt((mx - 24) * 16, (top + 28) * 16);
            cv_curve((mx - 20) * 16, top * 16, (mx + 20) * 16, top * 16, (mx + 24) * 16, (top + 28) * 16);
            cv_close();
            cv_fill(0xe06050, 0xa03038);
            int a = gf_sails(f, gf_t);          /* a sail pointing down reaches right across the gap */
            for (int i = 0; i < 4; i++) {
                int b = (a + i * 16384 + 16384) & 65535, c = ph_cos(b), s = ph_sin(b), l = 172, cy = 96;
                line16(mx * 16, cy * 16, mx * 16 + c * l / 1024, cy * 16 + s * l / 1024, 56, 0x6a4020);
                cv_begin();
                for (int k = 0; k < 4; k++) {
                    int u = k == 0 || k == 3 ? 36 : l, w = k < 2 ? 2 : 17;
                    cv_pt(mx * 16 + (c * u - s * w) / 1024, cy * 16 + (s * u + c * w) / 1024);
                }
                cv_close();
                cv_fill_at(0xfff4d8, 0xe8d0a0, 225, 0, 0);
            }
            cv_disc(mx, 96, 6, 0xffd860, 0xc88820);
        } else if (f->kind == F_SLIDER && !over) {
            static const uint32_t car[] = { 0xe04858, 0x3888d8, 0xf0a828 };
            gf_where(f, gf_t, &x, &y);
            int bx = (x >> 16) - f->w / 2, by = (y >> 16) - f->h / 2;
            uint32_t c = car[f->x / 160 % 3];
            cv_begin();
            cv_round(bx * 16 + 48, by * 16 + 90, f->w * 16, f->h * 16, 160);
            cv_fill_at(0, 0, 80, 0, 0);
            cv_box(bx, by, f->w, f->h, 10, 0x303038, 0x181820);
            cv_box(bx + 3, by + 3, f->w - 6, f->h - 6, 8, cv_mix(c, 0xffffff, 80), c);
            cv_box(bx + 7, by + f->h / 2 - 12, f->w - 14, 24, 4, 0x282830, 0x50505c);
            cv_disc(bx + f->w / 2, by + 9, 3, 0xffffc0, 0xffe860);
            cv_disc(bx + f->w / 2, by + f->h - 9, 3, 0xffffc0, 0xffe860);
        } else if (f->kind == F_BUMPER && !over) {
            cv_begin();
            cv_ellipse(f->x * 16 + 40, f->y * 16 + 70, f->w * 16, f->w * 16);
            cv_fill_at(0, 0, 80, 0, 0);
            cv_disc(f->x, f->y, f->w, 0x404048, 0x202028);
            cv_disc(f->x, f->y, f->w - 4, 0xff8888, 0xd03040);
            cv_disc(f->x, f->y, f->w - 10, 0xffffff, 0xd8d8e0);
        } else if (f->kind == F_CAT && !over) {
            gf_where(f, gf_t, &x, &y);
            gf_where(f, gf_t + 4, &x2, &y2);
            static int way = 1;
            way = y2 == y ? way : y2 > y ? 1 : -1;
            draw_cat(x >> 16, y >> 16, y2 >= y ? 1 : -1);
        } else if (f->kind == F_WATER && !over) {
            for (int k = 0; k < 3; k++) {       /* ripples, and its duck going round */
                int a = age + k * 83, rx = f->x + cv_cos(a / 3 + k * 80) * f->w / 7000, ry = f->y + cv_sin(a / 3 + k * 80) * f->h / 7000;
                cv_rect(rx - 9, ry, 18, 1, 0xa8dcff);
                cv_rect(rx - 4, ry + 3, 10, 1, 0x88c8f8);
            }
            int a = age / 5;
            draw_duck(f->x + cv_cos(a) * f->w / 8192, f->y + cv_sin(a) * f->h / 8192 + (age / 20 & 1), cv_sin(a) < 0 ? 1 : -1);
        }
    }
}

static void draw_flag(int x, int y)
{
    int32_t far_off = ABS((gf_ball.x >> 16) - x) + ABS((gf_ball.y >> 16) - y);
    int up = far_off < 60 ? 60 - far_off : 0;           /* somebody holds it when the ball is near */
    y -= up / 2;
    line16(x * 16, y * 16, x * 16, (y - 52) * 16, 26, 0xf0f0f8);
    cv_begin();
    cv_pt(x * 16, (y - 52) * 16);
    int w = cv_sin(age * 5) / 200;
    cv_curve((x + 9) * 16, (y - 56) * 16 + w, (x + 17) * 16, (y - 42) * 16 - w, (x + 27) * 16, (y - 46) * 16);
    cv_pt((x + 1) * 16, (y - 34) * 16);
    cv_close();
    cv_fill(0xff5060, 0xc82838);
}

static void draw_ball(void)
{
    int x = gf_ball.x >> 12, y = gf_ball.y >> 12;
    if (gf_state == GF_WET || (gf_state == GF_IN && ended_at && age - ended_at > 4))
        return;
    cv_begin();
    cv_ellipse(x + 26, y + 40, GF_R * 16, GF_R * 16);
    cv_fill_at(0, 0, 100, 0, 0);
    cv_begin();
    cv_ellipse(x, y, GF_R * 16, GF_R * 16);
    cv_fill(cv_mix(ball_c[player], 0xffffff, 160), cv_mix(ball_c[player], 0x606070, 70));
    cv_disc(x / 16 - 2, y / 16 - 2, 1, 0xffffff, 0xffffff);
}

static int total(int p)
{
    int n = 0;
    for (int h = 0; h < GF_HOLES; h++)
        n += card[p][h];
    return n;
}

static void draw_card(void)
{
    char s[80];
    cv_rect(0, GF_H, W, BAR, 0xf4ecd4);
    cv_rect(0, GF_H, W, 3, 0x7c4c28);
    cv_font(kFontSans, 18, bold);
    ksnprintf(s, sizeof s, "%d. %s", hole + 1, gf_at->name);
    cv_text(16, GF_H + 28, s, 0x1c4828);
    cv_font(kFontSans, 12, 0);
    cv_text(16, GF_H + 48, gf_at->hint, 0x5a5040);
    ksnprintf(s, sizeof s, "Par %d", gf_at->par);
    cv_font(kFontSans, 12, bold);
    cv_text(16, GF_H + 72, s, 0x1c4828);
    ksnprintf(s, sizeof s, "Strokes %d", gf_strokes);
    cv_text(76, GF_H + 72, s, 0x1c4828);
    if (practice)
        cv_text(180, GF_H + 72, "Practice", 0xb05020);
    if (prefs.best) {
        cv_font(kFontSans, 10, 0);
        ksnprintf(s, sizeof s, "Best round: %d (par 27)", (int)prefs.best);
        cv_text(16, GF_H + 98, s, 0x807460);
    }
    int x0 = 396, y0 = GF_H + 10, cw = 32, ch = 16;
    for (int r = -1; r < nplayers + 1; r++) {
        int y = y0 + (r + 1) * ch;
        cv_rect(x0, y, 392, ch - 1, r < 0 ? 0x2c6c38 : r == nplayers ? 0xd8ccac : r == player && !round_over ? 0xffffff : 0xe8dfc4);
        cv_font(kFontSans, 10, bold);
        uint32_t ink = r < 0 ? 0xffffff : 0x282418;
        if (r < 0)
            cv_text(x0 + 6, y + 11, "Hole", ink);
        else if (r == nplayers)
            cv_text(x0 + 6, y + 11, "Par", ink);
        else {
            cv_disc(x0 + 12, y + 7, 5, 0x404040, 0x404040);
            cv_disc(x0 + 12, y + 7, 4, ball_c[r], cv_mix(ball_c[r], 0x606070, 60));
            ksnprintf(s, sizeof s, "Player %d", r + 1);
            cv_text(x0 + 22, y + 11, s, ink);
        }
        int sum = 0;
        for (int h = 0; h <= GF_HOLES; h++) {
            int v = h == GF_HOLES ? sum : r < 0 ? h + 1 : r == nplayers ? gf_hole[h].par : card[r][h];
            sum += v;
            if (r < 0 && h == GF_HOLES)
                ksnprintf(s, sizeof s, "Total");
            else
                ksnprintf(s, sizeof s, "%d", v);
            uint32_t c = ink;
            if (r >= 0 && r < nplayers && h < GF_HOLES && v)
                c = v < gf_hole[h].par ? 0xc02030 : ink;
            if (v)
                cv_centre(x0 + 82 + h * cw + (h == GF_HOLES ? 6 : 0), y + 11, s, c);
        }
    }
}

static void draw(void)
{
    char s[80];
    cv_blit(&green, 0, 0, GF_W, GF_H, 0, 0, -1);
    if (hole == 8 && age / 6 % 2)
        cv_disc(gf_at->cup[0], gf_at->cup[1], GF_CUP - 1, 0x601000, 0x200800);
    draw_parts(false);
    if (aiming) {                               /* a dotted line, as far as the pull is strong */
        int bx = gf_ball.x >> 16, by = gf_ball.y >> 16, dx = bx - aim_x, dy = by - aim_y, d = cv_sqrt(dx * dx + dy * dy);
        if (d > 8) {
            int pull = MIN(d, 160), n = 2 + pull / 11;
            uint32_t c = cv_mix(0xffffff, 0xff4030, pull * 256 / 160);
            for (int i = 1; i <= n; i++)
                cv_disc(bx + dx * i * 13 / d, by + dy * i * 13 / d, i == n ? 4 : 2, c, c);
            line16(bx * 16, by * 16, (bx - dx * pull / d) * 16, (by - dy * pull / d) * 16, 20, 0x305838);
            cv_disc(bx - dx * pull / d, by - dy * pull / d, 5, 0xe8e8f0, 0x8088a0);
        }
    } else if (gf_state == GF_STILL && !round_over && !ended_at) {
        int r = 11 + (age / 8 % 4);
        cv_begin();
        cv_ellipse(gf_ball.x >> 12, gf_ball.y >> 12, r * 16, r * 16);
        cv_ellipse(gf_ball.x >> 12, gf_ball.y >> 12, r * 16 - 20, r * 16 - 20);
        cv_hole();
        cv_fill_at(0xffffff, 0xffffff, 150, 0, 0);
    }
    draw_ball();
    draw_flag(gf_at->cup[0], gf_at->cup[1]);
    draw_parts(true);
    for (int i = 0; i < (int)ARRAY_SIZE(bit); i++)
        if (bit[i].life)
            cv_rect(bit[i].x / 16, bit[i].y / 16, 2 + bit[i].life / 18, 2 + bit[i].life / 18, bit[i].c);
    if (round_over || remark[0]) {
        cv_begin();
        cv_round((GF_W / 2 - 190) * 16, 20 * 16, 380 * 16, (round_over ? 74 : 40) * 16, 160);
        cv_fill_at(0x183820, 0x0c2414, 225, 0, 0);
        cv_font(kFontSans, 18, bold);
        cv_centre(GF_W / 2, 46, remark, 0xffe890);
        if (round_over) {
            cv_font(kFontSans, 12, 0);
            ksnprintf(s, sizeof s, "Click for another round.");
            cv_centre(GF_W / 2, 74, s, 0xffffff);
        }
    }
    draw_card();
}

/* ---- the round ---- */
static void begin(void)
{
    gf_begin(hole);
    ended_at = 0;
    aiming = false;
    remark[0] = 0;
    if (nplayers > 1) {
        ksnprintf(remark, sizeof remark, "Player %d", player + 1);
        banner_at = age;
    }
    app_dirty = true;
}
static void new_round(int players)
{
    nplayers = players;
    player = hole = 0;
    round_over = practice = false;
    memset(card, 0, sizeof card);
    gf_at = &gf_hole[0];
    begin();
    paint_green();
}
static void next(void)
{
    if (practice) {
        begin();
        return;
    }
    if (++player < nplayers) {
        begin();
        return;
    }
    player = 0;
    if (++hole < GF_HOLES) {
        begin();
        paint_green();
        return;
    }
    hole = GF_HOLES - 1;
    round_over = true;
    ended_at = 0;
    int best = 0;
    for (int p = 1; p < nplayers; p++)
        if (total(p) < total(best))
            best = p;
    int t = total(best);
    if (nplayers > 1)
        ksnprintf(remark, sizeof remark, "Player %d wins with %d!", best + 1, t);
    else if (t < 27)
        ksnprintf(remark, sizeof remark, "Round in %d: %d under par!", t, 27 - t);
    else
        ksnprintf(remark, sizeof remark, t == 27 ? "Round in %d: right on par!" : "Round in %d.", t);
    trophy_if(t <= 27, 1), trophy_if(t <= 22, 2);
    best_score(t);
    if (!prefs.best || t < prefs.best) {
        prefs.best = t;
        app_save("Nine Greens", &prefs, sizeof prefs);
    }
    app_sound(208);
    for (int i = 0; i < 3; i++)
        spray(200 + i * 200, 160, 30, 70, ball_c[i]);
}
static void finished(void)
{
    static const char *const names[] = { "An eagle!", "A birdie!", "Par.", "One over.", "Two over." };
    int d = gf_strokes - gf_at->par;
    if (!practice)
        card[player][hole] = gf_strokes;
    if (gf_state != GF_IN)
        ksnprintf(remark, sizeof remark, "Ten strokes. On to the next one.");
    else if (gf_strokes == 1)
        ksnprintf(remark, sizeof remark, "A HOLE IN ONE!");
    else if (d <= 2)
        ksnprintf(remark, sizeof remark, "%s", names[MAX(d + 2, 0)]);
    else
        ksnprintf(remark, sizeof remark, "In at last, in %d.", gf_strokes);
    trophy_if(gf_state == GF_IN && gf_strokes == 1, 0);
    if (gf_state == GF_IN && d < 0)
        app_sound(208);
    ended_at = age;
}

static void tick(void)
{
    static uint32_t last;
    uint32_t t = TickCount();
    int n = (int)MIN(t - last, 4u);
    last = t;
    for (int i = 0; i < n * GF_STEPS; i++)
        gf_step();
    age += n;
    for (int i = 0; i < (int)ARRAY_SIZE(bit); i++)
        for (int k = 0; k < n && bit[i].life; k++) {
            bit[i].x += bit[i].vx;
            bit[i].y += bit[i].vy;
            bit[i].vy += 3;
            bit[i].life--;
        }
    if (gf_state == GF_WET) {
        static int wet_at;
        if (!wet_at)
            wet_at = age;
        else if (age - wet_at > 50) {
            wet_at = 0;
            gf_replace();
            ksnprintf(remark, sizeof remark, "In the pond: a stroke more.");
            banner_at = age;
        }
    }
    if (!ended_at && !round_over && (gf_state == GF_IN || (gf_state == GF_STILL && gf_strokes >= MOST)))
        finished();
    if (ended_at && age - ended_at > 120)
        next();
    if (!ended_at && !round_over && remark[0] && age - banner_at > 90)
        remark[0] = 0;
    app_dirty = true;
}

static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (round_over) {
        new_round(nplayers);
    } else if (ended_at) {
        next();
    } else if (gf_state == GF_STILL && y < GF_H) {
        aiming = true;
        aim_x = x;
        aim_y = y;
    }
}
static void drag(int x, int y)
{
    aim_x = x;
    aim_y = y;
}
static void release(int x, int y)
{
    if (!aiming)
        return;
    aiming = false;
    int dx = (gf_ball.x >> 16) - x, dy = (gf_ball.y >> 16) - y, d = cv_sqrt(dx * dx + dy * dy);
    if (d <= 8 || gf_state != GF_STILL)
        return;                                 /* put back by the ball: no stroke */
    int v = MIN(d, 160) * 900 / 160;
    gf_strike(GF_SPEED(v) / d * dx, GF_SPEED(v) / d * dy);
    remark[0] = 0;
    app_sound(207);
}

static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_GAME);
    CheckItem(m, I_SOUND, !app_mute);
    (round_over || ended_at ? DisableItem : EnableItem)(m, I_SKIP);
}
static void command(int menu, int item)
{
    if (menu == M_HOLE) {
        new_round(1);
        practice = true;
        hole = item - 1;
        begin();
        paint_green();
        return;
    }
    if (menu != M_GAME)
        return;
    if (item >= I_NEW1 && item <= I_NEW4) {
        new_round(item);
    } else if (item == I_SKIP && !round_over && !ended_at) {
        gf_strokes = MOST;                      /* giving up costs the most */
        gf_state = GF_STILL;
        finished();
        ksnprintf(remark, sizeof remark, "On to the next one.");
    } else if (item == I_SOUND) {
        app_mute = !app_mute;
    } else if (item == I_BEST) {
        prefs.best = 0;
        app_save("Nine Greens", &prefs, sizeof prefs);
    } else if (item == I_QUIT) {
        app_quit = true;
    }
    app_dirty = true;
}

static void start(void)
{
    app_load("Nine Greens", &prefs, sizeof prefs);
    if (!cv_new(&green, GF_W, GF_H)) {
        app_quit = true;
        return;
    }
    new_round(1);
}

int main(void)
{
    static struct app a = { "Nine Greens", FOUR_CC('N', 'f', '9', 'G'), W, H, 1, false, start, tick, draw, press, drag, release,
                            NULL, menus, command, NULL, NULL, NULL, NULL, NULL, { 0, 0, 0, 0 } };
    return app_run(&a);
}
