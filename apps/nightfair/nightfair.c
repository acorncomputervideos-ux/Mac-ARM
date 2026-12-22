/*
 * Night Fair - a pinball table (0.82; original code, design and pictures;
 * docs/NATIVE.md). The table itself, its physics and rules, is table.h;
 * this draws it and listens to the keys.
 */
#include "apps/common/app.h"
#include "apps/nightfair/table.h"

enum { M_GAME = 129, M_EDIT = 130 };
enum { I_NEW = 1, I_SOUND = 3, I_HOW = 4, I_BEST = 5, I_QUIT = 7 };
enum { SIDE = 200, W = TB_W + SIDE, H = TB_H };

static struct canvas table;             /* everything that never moves */
static int pull;                        /* the plunger, 0 to 100 */
static bool pulling;
static struct { uint32_t best[5]; } prefs;
static struct { char s[48]; int left; } sayings[4];
static int nsay, wheel_at, wheel_v, age;
static uint32_t shown;                  /* the score, counting up */
static int was_ballno, final_place = -1;

static bool demo;                       /* nobody is there, and the table plays itself */
static void tb_sound(int id)
{
    if (!demo)                          /* it plays itself quietly */
        app_sound(199 + id);
}
static void tb_say(const char *s)
{
    if (nsay == (int)ARRAY_SIZE(sayings)) {
        memmove(sayings, sayings + 1, sizeof sayings - sizeof sayings[0]);
        nsay--;
    }
    ksnprintf(sayings[nsay].s, sizeof sayings[0].s, "%s", s);
    sayings[nsay++].left = 110;
}

static void comma(char *s, uint32_t v)
{
    char d[16];
    int n = 0;
    do
        d[n++] = (char)('0' + v % 10);
    while (v /= 10);
    while (n) {
        *s++ = d[--n];
        if (n && n % 3 == 0)
            *s++ = ',';
    }
    *s = 0;
}

/* ---- the picture ---- */
static void stroke(int x0, int y0, int x1, int y1, int width, uint32_t c)       /* all sixteenths of a pixel */
{
    cv_begin();
    cv_line(x0, y0, x1, y1, width);
    cv_fill(c, c);
}
static void lamp(int x, int y, int r, uint32_t c, bool on)
{
    if (on)
        for (int k = 3; k > 0; k--) {
            cv_begin();
            cv_ellipse(x * 16, y * 16, (r + k * 4) * 16, (r + k * 4) * 16);
            cv_fill_at(c, c, 34, 0, 0);
        }
    cv_disc(x, y, r + 1, 0x10101c, 0x10101c);
    cv_disc(x, y, r, on ? cv_mix(c, 0xffffff, 150) : cv_mix(c, 0x101020, 170), on ? c : cv_mix(c, 0x101020, 190));
}
static void poly(const int16_t *p, int n, uint32_t c0, uint32_t c1)
{
    cv_begin();
    for (int i = 0; i < n; i++)
        cv_pt(p[2 * i] * 16, p[2 * i + 1] * 16);
    cv_close();
    cv_fill(c0, c1);
}
static void tent(int x, int y, int w, int h, uint32_t a, uint32_t b)
{
    enum { N = 6 };
    for (int i = 0; i < N; i++) {               /* the roof's stripes, then the walls */
        int16_t roof[] = { (int16_t)x, (int16_t)(y - h), (int16_t)(x - w / 2 + w * i / N), (int16_t)y, (int16_t)(x - w / 2 + w * (i + 1) / N), (int16_t)y };
        poly(roof, 3, i % 2 ? b : a, cv_mix(i % 2 ? b : a, 0x101030, 90));
        int l = x - w * 3 / 8 + w * 3 / 4 * i / N, r = x - w * 3 / 8 + w * 3 / 4 * (i + 1) / N;
        for (int yy = y; yy < y + h * 2 / 3; yy++)
            cv_rect(l, yy, r - l, 1, cv_mix(i % 2 ? b : a, 0x101030, 60 + (yy - y) * 120 / h));
        cv_disc(x - w / 2 + w * (2 * i + 1) / (2 * N), y, w / (2 * N), i % 2 ? b : a, cv_mix(i % 2 ? b : a, 0x101030, 60));
    }
    int16_t flag[] = { (int16_t)x, (int16_t)(y - h - 14), (int16_t)(x + 13), (int16_t)(y - h - 10), (int16_t)x, (int16_t)(y - h - 6) };
    cv_rect(x - 1, y - h - 14, 2, 16, 0xd8d8e8);
    poly(flag, 3, 0xffd050, 0xf0a030);
}
static void rail(const struct tb_seg *s, uint32_t c, int w)
{
    stroke(s->x0 * 16, s->y0 * 16 + 40, s->x1 * 16, s->y1 * 16 + 40, w * 16 + 16, 0x060612);
    stroke(s->x0 * 16, s->y0 * 16, s->x1 * 16, s->y1 * 16, w * 16, c);
    stroke(s->x0 * 16 - 8, s->y0 * 16 - 12, s->x1 * 16 - 8, s->y1 * 16 - 12, w * 5, cv_mix(c, 0xffffff, 150));
}

static void paint_table(void)
{
    cv_use(&table);
    for (int y = 0; y < H; y++)                 /* a night sky down to a lit field */
        cv_rect(0, y, TB_W, 1, y < 380 ? cv_mix(0x0c1038, 0x3a2070, y * 256 / 380) : cv_mix(0x3a2070, 0x142a3c, (y - 380) * 256 / (H - 380)));
    cv_seed = 4242;
    for (int i = 0; i < 130; i++) {
        int x = cv_rand(TB_W), y = cv_rand(330), v = 90 + cv_rand(130);
        cv_rect(x, y, 1 + (i % 9 == 0), 1 + (i % 9 == 0), (uint32_t)(v << 16 | v << 8 | (v + 35)));
    }
    cv_disc(92, 130, 26, 0xfff4d0, 0xe8d8a0);   /* the moon */
    cv_disc(102, 123, 22, 0x141848, 0x181a50);
    /* hills, tents and the ground */
    cv_begin();
    cv_pt(0, 460 * 16);
    cv_curve(90 * 16, 390 * 16, 150 * 16, 440 * 16, 220 * 16, 420 * 16);
    cv_curve(300 * 16, 398 * 16, 380 * 16, 440 * 16, TB_W * 16, 410 * 16);
    cv_pt(TB_W * 16, H * 16);
    cv_pt(0, H * 16);
    cv_close();
    cv_fill(0x1c3c50, 0x0c1a28);
    tent(110, 432, 92, 40, 0xd04050, 0xf0e8d8);
    tent(312, 428, 78, 34, 0x3878c0, 0xf0e8d8);
    tent(205, 482, 124, 50, 0xe08030, 0xfff0d0);
    cv_rect(0, 520, TB_W, 1, 0x24405a);
    cv_font(kFontSans, 24, bold);
    cv_centre(205, 658, "Night Fair", 0xffd878);
    /* bulbs' string along the arch is drawn live; here the plastics */
    static const int16_t left[] = { 90, 462, 90, 517, 124, 540 }, right[] = { 320, 462, 320, 517, 286, 540 };
    poly(left, 3, 0xe85070, 0x802048);
    poly(right, 3, 0xe85070, 0x802048);
    /* outside the arch: the cabinet */
    for (int y = 0; y < 182; y++) {
        int d = 180 - y, k = d < 160 ? 200 * ph_root(160ll * 160 - (int64_t)d * d) / 160 : 0;
        cv_rect(0, y, 220 - k, 1, 0x30184a);
        cv_rect(220 + k, y, TB_W - 220 - k, 1, 0x30184a);
    }
    cv_rect(0, 182, 18, H - 182, 0x30184a);
    cv_rect(422, 182, 18, H - 182, 0x30184a);
    cv_rect(392, 657, 30, H - 657, 0x30184a);
    for (int i = 0; i < TB_NWALLS + TB_NARCH; i++) {
        const struct tb_seg *s = &tb_seg[i];
        if (s->kind == K_TARGET || s->kind == K_BELL || s->kind == K_GATE)
            continue;
        rail(s, s->kind == K_WALL ? 0xa8b0c8 : 0xf8f0e8, s->kind == K_SLING ? 5 : 4);
    }
    cv_use(&app_canvas);
}

static void wheel(int cx, int cy, int r, int at)       /* the big wheel behind everything, turning */
{
    static const uint32_t car[] = { 0xff6070, 0xffc850, 0x60d890, 0x60b8ff, 0xc890ff, 0xff9850, 0x70e8e0, 0xf088c0 };
    uint32_t steel = 0x7078b0;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 32; i++) {
            int rr = k ? r : r * 3 / 4, a = i * 8;
            stroke(cx * 16 + (cv_cos(a) * rr >> 8), cy * 16 + (cv_sin(a) * rr >> 8), cx * 16 + (cv_cos(a + 8) * rr >> 8), cy * 16 + (cv_sin(a + 8) * rr >> 8), 22, steel);
        }
    stroke(cx * 16, cy * 16, (cx - r * 2 / 3) * 16, (cy + r + 22) * 16, 40, 0x505888);
    stroke(cx * 16, cy * 16, (cx + r * 2 / 3) * 16, (cy + r + 22) * 16, 40, 0x505888);
    for (int i = 0; i < 8; i++) {
        int a = at / 16 + i * 32, x = cx * 16 + (cv_cos(a) * r >> 8), y = cy * 16 + (cv_sin(a) * r >> 8);
        stroke(cx * 16, cy * 16, x, y, 16, steel);
        cv_box(x / 16 - 7, y / 16 + 1, 14, 9, 4, cv_mix(car[i], 0xffffff, 70), car[i]);
        cv_disc(x / 16, y / 16, 2, 0xfff0a0, 0xffe060);
    }
    cv_disc(cx, cy, 6, 0xe0e4ff, 0x8088c0);
}

static void draw_ball(const struct tb_ball *b)
{
    int x = b->x >> 12, y = b->y >> 12;
    cv_begin();
    cv_ellipse(x + 40, y + 56, TB_R * 16, TB_R * 16);
    cv_fill_at(0, 0, 90, 0, 0);
    cv_begin();
    cv_ellipse(x, y, TB_R * 16, TB_R * 16);
    cv_fill(0xf4f6ff, 0x6a7088);
    cv_begin();
    cv_ellipse(x - 44, y - 52, 42, 34);
    cv_fill(0xffffff, 0xf0f4ff);
}

static void draw_flipper(int i)
{
    const struct tb_flip *f = &tb_flip[i];
    int c = (int)(ph_cos(f->a) * (i ? -1 : 1)), s = (int)ph_sin(f->a);
    for (int k = 0; k < 2; k++) {               /* the shadow, then the bat with its rubber */
        int ox = k ? 0 : 32, oy = k ? 0 : 64;
        for (int t = 0; t < (k ? 2 : 1); t++) {
            int r0 = (t ? 6 : 9) * 16, r1 = (t ? 3 : 5) * 16, x = f->x * 16 + ox, y = f->y * 16 + oy;
            int ex = x + (c * 54 >> 10), ey = y + (s * 54 >> 10);
            int nx = -s, ny = c;                /* the sides are straight between two round ends */
            cv_begin();
            cv_pt(x + (nx * r0 >> 14), y + (ny * r0 >> 14));
            cv_pt(ex + (nx * r1 >> 14), ey + (ny * r1 >> 14));
            cv_pt(ex - (nx * r1 >> 14), ey - (ny * r1 >> 14));
            cv_pt(x - (nx * r0 >> 14), y - (ny * r0 >> 14));
            cv_close();
            uint32_t col = !k ? 0x080814 : t ? 0xfff4e0 : 0xe03850;
            cv_fill(col, k ? cv_mix(col, 0x301030, 60) : col);
            cv_begin();
            cv_ellipse(x, y, r0, r0);
            cv_fill(col, k ? cv_mix(col, 0x301030, 60) : col);
            cv_begin();
            cv_ellipse(ex, ey, r1, r1);
            cv_fill(col, k ? cv_mix(col, 0x301030, 60) : col);
        }
    }
    cv_disc(f->x, f->y, 3, 0xc0c4d8, 0x606880);
}

static void draw_table(void)
{
    char s[24];
    bool blink = age / 10 % 2, party = tb_flash && age / 3 % 2;
    cv_blit(&table, 0, 0, TB_W, H, 0, 0, -1);
    wheel(205, 372, 62, wheel_at);
    for (int i = 0; i < 30; i++) {              /* bulbs along the arch, running */
        int a = 128 + i * 128 / 29, on = tb_flash ? (i + age / 3) % 2 : (i + age / 9) % 4 == 0;
        lamp(220 + cv_cos(a) * 209 / 4096, 180 + cv_sin(a) * 167 / 4096, 3, i % 3 == 0 ? 0xffd050 : i % 3 == 1 ? 0xff7080 : 0x70d0ff, on);
    }
    for (int i = 0; i < 3; i++)                 /* the lanes */
        lamp(170 + i * 36, 128, 7, 0xffd860, tb_lane[i] || party || (tb_skill == i && blink));
    static const char letters[] = "FAIR";
    for (int i = 0; i < 4; i++) {
        int y = 306 + i * 34;
        if (!tb_target[i]) {
            cv_box(23, y - 15, 8, 31, 2, 0xfff0d0, 0xf0a040);
            cv_rect(24, y - 5, 6, 10, 0xd83850);
        }
        lamp(50, y, 9, 0xff8840, tb_target[i] || party);
        s[0] = letters[i];
        s[1] = 0;
        cv_font(kFontSans, 12, bold);
        cv_centre(50, y + 5, s, tb_target[i] ? 0x401000 : 0xe0c0a0);
    }
    lamp(302, 330, 6, 0x60ff90, tb_wheel_lit ? blink : tb_multi ? age / 5 % 2 : party);     /* before the cup */
    lamp(290, 350, 5, 0x60ff90, tb_wheel_lit ? !blink : tb_multi ? age / 5 % 2 : party);
    cv_disc(TB_CUPX, TB_CUPY, 13, 0xb0b8d0, 0x505870);
    cv_disc(TB_CUPX, TB_CUPY, 10, 0x000000, 0x202030);
    {                                           /* the spinner */
        int h = tb_spin_left ? 2 + (age * 3 % 9) : 3;
        cv_rect(353, 269, 35, 2, 0x8088a0);
        cv_box(356, 270 - h, 29, 2 * h, 2, 0xfff0c0, 0xe0a040);
    }
    /* the high striker: a column of lights beside its bell */
    for (int i = 0; i < 7; i++)
        lamp(374 - i * 2, 446 - i * 13, 3, i > 4 ? 0xff5050 : 0xffc040, tb_bell && tb_bell_high >= (i + 1) * 13 && (tb_bell_high < 90 || blink));
    cv_box(380, 380, 8, 31, 2, 0xffe080, 0xc07820);
    for (int i = 0; i < 3; i++) {
        int x = tb_bumper[i].x, y = tb_bumper[i].y, r = tb_bumper[i].r;
        static const uint32_t cap[] = { 0xff5068, 0x40a8f0, 0xffb030 };
        bool on = tb_bump[i] > 0 || (tb_frenzy && blink);
        cv_begin();
        cv_ellipse(x * 16 + 48, y * 16 + 90, r * 16, r * 16);
        cv_fill_at(0, 0, 90, 0, 0);
        cv_disc(x, y, r, 0xffffff, 0xa0a4b8);
        cv_disc(x, y, r - 4 + (tb_bump[i] > TB_HZ / 12 ? 3 : 0), on ? 0xffffff : cv_mix(cap[i], 0xffffff, 70), on ? cv_mix(cap[i], 0xffffff, 120) : cap[i]);
        for (int k = 0; k < 6; k++) {           /* a striped top, like a carousel's */
            int a = k * 43 + 10;
            cv_begin();
            cv_pt(x * 16, y * 16);
            cv_arc(x * 16, y * 16, (r - 5) * 16, (r - 5) * 16, a, a + 21);
            cv_close();
            cv_fill_at(0xffffff, 0xffffff, on ? 230 : 150, 0, 0);
        }
        cv_disc(x, y, 5, 0xffe890, 0xe0a030);
    }
    for (int i = 0; i < 2; i++)                 /* the kickers' rubber jumps out */
        if (tb_sling[i]) {
            int x0 = i ? 322 : 88, x1 = i ? 282 : 128, d = i ? -9 : 9;
            stroke(x0 * 16, 455 * 16, ((x0 + x1) / 2 + d) * 16, 496 * 16, 70, 0xffffff);
            stroke(((x0 + x1) / 2 + d) * 16, 496 * 16, x1 * 16, 545 * 16, 70, 0xffffff);
        }
    lamp(205, 562, 8, 0xff5070, tb_ballno && tb_save > 0 && !tb_tilt && (tb_save > 3 * TB_HZ || blink));   /* another go */
    stroke(390 * 16, 150 * 16, 420 * 16, 128 * 16, 30, 0xffc860);
    int back = pull * 22 / 100;                 /* the plunger */
    cv_rect(403, 657 + back, 4, H - 657 - back, 0xb8bccc);
    cv_box(397, 655 + back, 16, 6, 2, 0xf0f0ff, 0x8088a0);
    for (int i = 0; i < TB_BALLS; i++)
        if (tb_ball[i].live && tb_ballno) {
            struct tb_ball b = tb_ball[i];
            if (b.lane && b.y > TB_PX(640))
                b.y += TB_PX(1) * back;
            draw_ball(&b);
        }
    draw_flipper(0);
    draw_flipper(1);
}

static void draw(void)
{
    char s[40];
    draw_table();
    for (int y = 0; y < H; y++)
        cv_rect(TB_W, y, SIDE, 1, cv_mix(0x40205e, 0x160c26, y * 256 / H));
    cv_rect(TB_W, 0, 2, H, 0xc89040);
    int cx = TB_W + SIDE / 2;
    cv_box(TB_W + 12, 14, SIDE - 24, 150, 8, 0xffd070, 0xa06020);
    cv_box(TB_W + 15, 17, SIDE - 30, 144, 6, 0x241018, 0x120810);
    comma(s, shown);
    cv_font(kFontSans, 24, bold);
    cv_centre(cx, 54, s, 0xffb040);
    cv_font(kFontSans, 12, bold);
    if (!tb_ballno)
        cv_centre(cx, 80, "Press Return to play", age / 30 % 2 ? 0xffe0a0 : 0xa07040);
    else if (demo)
        cv_centre(cx, 80, "Playing itself. Press Return!", 0xffe0a0);
    else if (tb_end_at) {
        char a[16];
        comma(a, (uint32_t)(tb_bonus * 100 * tb_mult));
        ksnprintf(s, sizeof s, "Bonus %s", a);
        cv_centre(cx, 80, s, 0xffe0a0);
    } else {
        ksnprintf(s, sizeof s, tb_extra ? "Ball %d of 3, and one more" : "Ball %d of 3", tb_ballno);
        cv_centre(cx, 80, s, 0xffe0a0);
    }
    cv_rect(TB_W + 30, 92, SIDE - 60, 1, 0x604028);
    if (nsay) {                                 /* what has just happened, on two lines if long */
        const char *t = sayings[0].s, *gap = t;
        while (*gap && !(gap[0] == ' ' && gap[1] == ' '))
            gap++;
        cv_font(kFontSans, 12, bold);
        uint32_t c = age / 4 % 2 && sayings[0].left > 80 ? 0xffffff : 0xffd860;
        if (*gap) {
            ksnprintf(s, sizeof s, "%s", t);
            s[gap - t] = 0;
            cv_centre(cx, 118, s, c);
            cv_centre(cx, 140, gap + 2, c);
        } else {
            cv_centre(cx, 128, t, c);
        }
    }
    /* the bonus's multiple, and what is on */
    static const char *const x[] = { "x1", "x2", "x3", "x4", "x5" };
    for (int i = 0; i < 5; i++) {
        lamp(TB_W + 36 + i * 32, 190, 10, 0x70c8ff, tb_ballno && i < tb_mult);
        cv_font(kFontSans, 10, bold);
        cv_centre(TB_W + 36 + i * 32, 194, x[i], tb_ballno && i < tb_mult ? 0x002040 : 0x90a8c0);
    }
    const struct { const char *say; bool on; uint32_t c; } what[] = {
        { "Big wheel lit", tb_wheel_lit, 0x60ff90 }, { "Two balls: jackpot lit", tb_multi, 0xff70b0 }, { "Dodgems: bumpers x5", tb_frenzy > 0, 0xffc040 },
    };
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < 3; i++) {
        lamp(TB_W + 30, 224 + i * 24, 5, what[i].c, what[i].on && tb_ballno);
        cv_text(TB_W + 46, 229 + i * 24, what[i].say, what[i].on && tb_ballno ? 0xffffff : 0x9080a8);
    }
    cv_font(kFontSans, 12, bold);
    cv_text(TB_W + 22, 318, "Best at the fair", 0xffd070);
    for (int i = 0; i < 5; i++) {
        comma(s, prefs.best[i]);
        cv_font(kFontSans, 12, i == final_place ? bold : 0);
        cv_text(TB_W + SIDE - 22 - cv_width(s), 342 + i * 20, prefs.best[i] ? s : "-", i == final_place && age / 15 % 2 ? 0xffffff : 0xd0c0e0);
        ksnprintf(s, sizeof s, "%d", i + 1);
        cv_text(TB_W + 22, 342 + i * 20, s, 0x9080a8);
    }
    static const char *const keys[][2] = { { "Z or \x1c", "left flipper" }, { "/ or \x1d", "right flipper" }, { "Space", "plunger: hold, let go" },
                                           { "X  .  C", "nudge the table" } };
    cv_font(kFontSans, 12, bold);
    cv_text(TB_W + 22, 476, "Keys", 0xffd070);
    for (int i = 0; i < 4; i++) {
        cv_font(kFontSans, 12, bold);
        cv_text(TB_W + 22, 500 + i * 34, i == 0 ? "Z  or  Left" : i == 1 ? "/  or  Right" : keys[i][0], 0xe8e0f0);
        cv_font(kFontSans, 10, 0);
        cv_text(TB_W + 22, 514 + i * 34, keys[i][1], 0xa898c0);
    }
    cv_font(kFontSans, 10, 0);
    cv_text(TB_W + 22, 646, "P pauses.", 0xa898c0);
}

/* ---- the game ---- */
static bool paused;
static int idle, demo_hold[2];
static void demo_play(void)
{
    if (tb_ballno && tb_ball[0].lane)
        tb_launch(40 + tb_rand(60));
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < TB_BALLS; i++) {
            const struct tb_ball *b = &tb_ball[i];
            int x = b->x >> 16, y = b->y >> 16, dx = s ? tb_flip[1].x - x : x - tb_flip[0].x;
            if (b->live && b->vy > -TB_SPEED(60) && dx > 14 + tb_rand(12) && dx < 62 && y > 566 && y < 622)
                demo_hold[s] = 8;
        }
        demo_hold[s] = MAX(demo_hold[s] - 1, 0);
        tb_flipper(s, demo_hold[s] > 0);
    }
}
static void new_game(void)
{
    demo = false;
    idle = 0;
    tb_seed = TickCount() * 2654435761u | 1;
    final_place = -1;
    shown = 0;
    nsay = 0;
    paused = false;
    tb_new_game();
    tb_say("ROLL UP!  ROLL UP!");
    app_sound(199 + S_BANK);
    app_dirty = true;
}
static void finished(void)
{
    if (demo) {
        demo = false;
        return;
    }
    for (int i = 0; i < 5; i++)
        if (tb_score > prefs.best[i]) {
            memmove(prefs.best + i + 1, prefs.best + i, (size_t)(4 - i) * sizeof prefs.best[0]);
            prefs.best[i] = tb_score;
            final_place = i;
            app_save("Night Fair", &prefs, sizeof prefs);
            break;
        }
}

static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }

static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
    last = now;
    if (paused)
        return;
    KeyMap k;
    GetKeys(k);
    bool cmd = down(k, 0x37);
    if (!tb_ballno && (idle += n) > 25 * 60) {
        new_game();
        demo = true;
        nsay = 0;
    }
    if (demo && tb_ballno) {
        demo_play();
    } else {
        tb_flipper(0, !cmd && (down(k, 0x06) || down(k, 0x7b) || down(k, 0x38)));   /* Z, Left, Shift */
        tb_flipper(1, !cmd && (down(k, 0x2c) || down(k, 0x7c) || down(k, 0x3c)));   /* /, Right, the other Shift */
        bool space = !cmd && (down(k, 0x31) || down(k, 0x7d));                      /* Space, Down */
        if (tb_ballno && space) {
            pulling = true;
            pull = MIN(pull + 2 * n, 100);
        } else if (pulling) {
            pulling = false;
            tb_launch(pull);
            pull = 0;
        }
    }
    for (int i = 0; i < n * TB_STEPS; i++)
        tb_step();
    age += n;
    wheel_v += ((tb_cup || tb_multi ? 40 : tb_wheel_lit ? 16 : 6) - wheel_v) / 4;
    wheel_at += wheel_v * n;
    for (int i = 0; i < n && shown != tb_score; i++)
        shown = tb_score < shown ? tb_score : shown + (tb_score - shown + 7) / 8;
    if (nsay && (sayings[0].left -= n) <= (nsay > 1 ? 50 : 0)) {
        memmove(sayings, sayings + 1, sizeof sayings - sizeof sayings[0]);
        nsay--;
    }
    if (was_ballno && !tb_ballno)
        finished();
    was_ballno = tb_ballno;
    app_dirty = true;
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (demo) {
        demo = false;
        tb_ballno = was_ballno = 0;
    }
    idle = 0;
    KeyMap k;
    GetKeys(k);
    if (ch == ' ' && !down(k, 0x31)) {          /* a tap too short to see: a good strong pull */
        tb_launch(80);
    } else if (ch == 13 || ch == 3) {
        if (!tb_ballno)
            new_game();
    } else if (ch == 'x' || ch == 'X') {
        tb_nudge(1);
    } else if (ch == 'c' || ch == 'C') {
        tb_nudge(-1);
    } else if (ch == '.' || ch == '>') {
        tb_nudge(0);
    } else if ((ch == 'p' || ch == 'P') && tb_ballno) {
        paused = !paused;
        nsay = 0;
        if (paused)
            tb_say("PAUSED  P to go on");
        app_dirty = true;
    }
}

static void menus(void)
{
    CheckItem(GetMenuHandle(M_GAME), I_SOUND, !app_mute);
}
static void say(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void command(int menu, int item)
{
    if (menu != M_GAME)
        return;
    switch (item) {
    case I_NEW: new_game(); break;
    case I_SOUND: app_mute = !app_mute; break;
    case I_HOW:
        say("Knock down F, A, I and R to light the big wheel, then send the ball into its cup: a second ball joins in, "
            "and each ride after that is a jackpot. The lanes at the top multiply your bonus. Hit the high striker hard. "
            "Nudge gently, or the table tilts.");
        break;
    case I_BEST:
        memset(&prefs, 0, sizeof prefs);
        app_save("Night Fair", &prefs, sizeof prefs);
        final_place = -1;
        break;
    case I_QUIT: app_quit = true; break;
    }
    app_dirty = true;
}

static void start(void)
{
    tb_setup();
    app_load("Night Fair", &prefs, sizeof prefs);
    if (!cv_new(&table, TB_W, H)) {
        app_quit = true;
        return;
    }
    paint_table();
}

int main(void)
{
    static struct app a = { "Night Fair", FOUR_CC('N', 'f', 'N', 'F'), W, H, 1, false, start, tick, draw, NULL, NULL, NULL,
                            key, menus, command, NULL, NULL, NULL, NULL, NULL, { 0, 0, 0, 0 } };
    return app_run(&a);
}
