/*
 * Corner Pocket - eight ball and nine ball, seen from above (original code,
 * drawing and sounds; docs/NATIVE.md). The table and the balls on it are
 * balls.h, the games rules.h, the other players player.h, and all that goes
 * on round them play.h; this is the table as a bird sees it, and the menus.
 */
#include "apps/cue/play.h"
#include "apps/cue/stick.h"

enum { W = 1000, H = 640, BW = 820, BH = 410, OX = 62, OY = 77 };       /* the bed, and where its corner is */
static const char *const view_name = "Corner Pocket", *const view_line = "Eight ball and nine ball, in a hall that never shuts";
static const int8_t kinds[] = { G_EIGHT, G_NINE, -1 };
static const int8_t *const view_kinds = kinds;
static const char *const view_help = "Hold the button on the table to aim. Pull down on the bar at the right and let go to play; or hold Space and let go; "
    "or pull back from the cue ball itself. Click the big white ball to put spin on it. The arrows aim finely.";
static struct canvas bg;
static int bg_cloth = -1;
static enum { PULL_NONE, PULL_AIM, PULL_CUE, PULL_BALL } pulling;

static int sx(int64_t x) { return OX * 16 + (int)(x * BW * 16 / tb.w); }        /* sixteenths of a dot */
static int sy(int64_t y) { return (OY + BH) * 16 - (int)(y * BW * 16 / tb.w); }
static int across(int64_t d) { return (int)(d * BW * 16 / tb.w); }
static int64_t tx(int x) { return (int64_t)(x - OX) * tb.w / BW; }
static int64_t ty(int y) { return (int64_t)(OY + BH - y) * tb.w / BW; }

static void ring(int64_t x, int64_t y, int64_t r)
{
    for (int i = 0; i < 40; i++)
        cv_pt(sx(x + (r * q_cos(i * (FULL / 40)) >> 30)), sy(y + (r * q_sin(i * (FULL / 40)) >> 30)));
    cv_close();
}
static void cushion(const struct nose *s, int64_t deep, int64_t in)     /* its outline, `in` further back from the nose */
{
    int64_t o = s->side, back = s->at + o * deep, nose = s->at + o * in;
#define AT(q, p) (s->along ? cv_pt(sx(p), sy(q)) : cv_pt(sx(q), sy(p)))
    AT(s->from - tb.jr - 12 * MM, back);
    for (int i = 0; i <= 6; i++)
        AT(s->from - ((int64_t)tb.jr * q_cos(i * (FULL / 24)) >> 30), nose + o * (tb.jr - ((int64_t)tb.jr * q_sin(i * (FULL / 24)) >> 30)));
    for (int i = 6; i >= 0; i--)
        AT(s->to + ((int64_t)tb.jr * q_cos(i * (FULL / 24)) >> 30), nose + o * (tb.jr - ((int64_t)tb.jr * q_sin(i * (FULL / 24)) >> 30)));
    AT(s->to + tb.jr + 12 * MM, back);
#undef AT
    cv_close();
}

static void paint_table(void)
{
    cv_use(&bg);
    uint32_t keep_seed = cv_seed, c = cloth(), dark = cv_mix(c, 0, 90);
    cv_seed = 4711;
    for (int y = 0; y < H; y++)         /* the carpet, darker away from the lamps */
        for (int x = 0; x < W; x++) {
            int dx = x - (OX + BW / 2), dy = (y - (OY + BH / 2)) * 3 / 2, d = cv_sqrt((int64_t)dx * dx + dy * dy);
            int u = (x + y) % 28, v = (x - y + 2800) % 28, motif = (u < 2 || v < 2) ? 16 : (ABS(u - 14) + ABS(v - 14) < 5) ? 26 : 0;
            cv_set(x, y, cv_mix(cv_mix(0x4a2430, 0x8a5848, motif * 4), 0x08060c, MIN(60 + d * 170 / 620, 240) - cv_rand(10)));
        }
    enum { RAIL = 52, WOOD = 44 };
    int x0 = OX - RAIL, y0 = OY - RAIL, w = BW + 2 * RAIL, h = BH + 2 * RAIL;
    for (int k = 0; k < 6; k++) {       /* the table's shadow */
        cv_begin();
        cv_round((x0 - 2 * k + 6) * 16, (y0 - 2 * k + 12) * 16, (w + 4 * k) * 16, (h + 4 * k) * 16, (26 + k) * 16);
        cv_fill_at(0, 0, 40, 0, 0);
    }
    cv_box(x0, y0, w, h, 24, 0x3a1a0c, 0x240e06);
    cv_box(x0 + 1, y0 + 1, w - 2, h - 3, 23, 0xa05c30, 0x6a3418);
    for (int y = y0 + 3; y < y0 + h - 3; y++)           /* the grain runs along each rail */
        for (int x = x0 + 3; x < x0 + w - 3; x++) {
            bool side = x < OX - 8 || x >= OX + BW + 8;
            int a = side ? x : y, b = side ? y : x, wave = cv_sin(b / 3 + a * 9) / 1400 + cv_sin(b / 7 + a * 23) / 1000;
            int g_ = ((a * 5 + wave) % 11 + 11) % 11;
            if ((x < x0 + 22 && y < y0 + 22) || (x > x0 + w - 22 && y < y0 + 22) || (x < x0 + 22 && y > y0 + h - 22) || (x > x0 + w - 22 && y > y0 + h - 22))
                continue;
            cv_set(x, y, cv_mix(cv_get(x, y), g_ < 5 ? 0x3a1808 : 0xe09858, 12 + g_ * 3 + cv_rand(8)));
        }
    veil(OX - 20, OY - 20, BW + 40, BH + 40, 6, 0x2a1208, 200);
    for (int i = 1; i < 8; i++)         /* sights, of mother of pearl */
        for (int k = 0; k < 2 && i != 4; k++) {
            int x = OX + BW * i / 8, y = k ? OY + BH + WOOD - 8 : OY - WOOD + 8;
            cv_begin();
            cv_pt((x - 5) * 16, y * 16), cv_pt(x * 16, (y - 4) * 16), cv_pt((x + 5) * 16, y * 16), cv_pt(x * 16, (y + 4) * 16);
            cv_close();
            cv_fill(0xfffcf0, 0xc8d8d8);
        }
    for (int i = 1; i < 4; i++)
        for (int k = 0; k < 2; k++) {
            int y = OY + BH * i / 4, x = k ? OX + BW + WOOD - 8 : OX - WOOD + 8;
            cv_begin();
            cv_pt((x - 4) * 16, y * 16), cv_pt(x * 16, (y - 5) * 16), cv_pt((x + 4) * 16, y * 16), cv_pt(x * 16, (y + 5) * 16);
            cv_close();
            cv_fill(0xfffcf0, 0xc8d8d8);
        }
    for (int y = OY - 16; y < OY + BH + 16; y++)        /* the bed, under three lamps */
        for (int x = OX - 16; x < OX + BW + 16; x++) {
            int l = 0;
            for (int n = 0; n < LAMPS; n++) {
                int dx = x - (OX + BW * (2 * n + 1) / 6), dy = y - (OY + BH / 2);
                l += 26000000 / (dx * dx + dy * dy * 5 / 4 + 90000);
            }
            l = MIN(l * 256 / 520, 330) + 26 + cv_rand(11) - 5;
            uint32_t p = l > 256 ? cv_mix(c, 0xffffff, (l - 256) / 2) : cv_mix(0x04100c, c, l);
            cv_set(x, y, p);
        }
    cv_rect(OX + BW / 4, OY, 1, BH, cv_mix(c, 0xffffff, 60));
    int32_t fx, fy;
    spot_of(0, &fx, &fy);
    cv_disc(sx(fx) / 16, sy(fy) / 16, 2, 0xe8f0e8, 0xe8f0e8);
    for (int i = 0; i < 6; i++) {
        cushion(&tb.nose[i], 52 * MM, 0);               /* its shadow on the bed, then itself */
        cv_fill_at(0, 0, 90, 24, tb.nose[i].side > 0 && !tb.nose[i].along ? 70 : 20);
    }
    for (int i = 0; i < 6; i++) {
        const struct nose *s = &tb.nose[i];
        cv_begin();
        cushion(s, 50 * MM, 0);
        cv_fill(cv_mix(c, 0xffffff, 64), cv_mix(c, 0xffffff, 40));
        cv_begin();
        cushion(s, 50 * MM, 9 * MM);
        cv_fill(dark, cv_mix(dark, 0, 40));
        cv_begin();
        cushion(s, 50 * MM, 13 * MM);
        cv_fill(cv_mix(c, 0, 26), cv_mix(c, 0, 60));
    }
    for (int i = 0; i < 6; i++) {
        const struct pocket *p = &tb.pocket[i];
        int64_t r = p->r + 4 * MM, x = p->x, y = p->y;
        cv_begin();
        ring(x, y, r + 11 * MM);
        cv_fill(0x4a3428, 0x1a100a);
        cv_begin();
        ring(x, y, r + 5 * MM);
        cv_fill(0x8a6a50, 0x34241a);
        cv_begin();
        ring(x, y, r);
        cv_fill(0x000000, 0x140e0c);
    }
    cv_seed = keep_seed;
    cv_use(&app_canvas);
    bg_cloth = prefs.cloth;
}

static void draw_stick(void)
{
    const struct ball *c = &g.k.b[0];
    int64_t dx = q_cos(aim.a), dy = q_sin(aim.a);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 1; i < (int)ARRAY_SIZE(stick); i++) {
            int64_t a = (int64_t)tb.r + (pull + stick[i - 1].to) * MM, b = (int64_t)tb.r + (pull + stick[i].to) * MM, wa = stick[i - 1].wide * MM / 14, wb = stick[i].wide * MM / 14;
            cv_begin();
            for (int k = 0; k < 4; k++) {
                int64_t l = k == 0 || k == 3 ? a : b, s = (k == 0 || k == 3 ? wa : wb) * (k < 2 ? 1 : -1);
                cv_pt(sx(c->x - ((dx * l + dy * s) >> 30)), sy(c->y - ((dy * l - dx * s) >> 30)));
            }
            cv_close();
            if (!pass)
                cv_fill_at(0, 0, 70, 10 * 16, 14 * 16);
            else
                cv_fill(cv_mix(stick[i].c, 0xffffff, 50), cv_mix(stick[i].c, 0, 60));
        }
}
static void draw_lines(void)
{
    const struct ball *c = &g.k.b[0];
    int what;
    int64_t d = way_ahead(aim.a, &what), nx = q_cos(aim.a), ny = q_sin(aim.a), gx = c->x + (nx * d >> 30), gy = c->y + (ny * d >> 30);
    for (int64_t s = tb.r + 14 * MM; s < d - tb.r; s += 30 * MM) {
        int x = sx(c->x + (nx * s >> 30)), y = sy(c->y + (ny * s >> 30));
        cv_begin();
        cv_ellipse(x, y, 22, 22);
        cv_fill_at(0xffffff, 0xffffff, 150, 0, 0);
    }
    cv_begin();
    ring(gx, gy, tb.r);
    for (int i = 39; i >= 0; i--)
        cv_pt(sx(gx + ((int64_t)(tb.r - 5 * MM) * q_cos(i * (FULL / 40)) >> 30)), sy(gy + ((int64_t)(tb.r - 5 * MM) * q_sin(i * (FULL / 40)) >> 30)));
    cv_hole();
    bool bad = what && !ball_on(what) && !(g.opening && g.kind == G_EIGHT);
    cv_fill_at(bad ? 0xff5040 : 0xffffff, bad ? 0xff5040 : 0xffffff, 210, 0, 0);
    if (!what || bad)
        return;
    const struct ball *b = &g.k.b[what];
    int64_t ox = b->x - gx, oy = b->y - gy, n = MAX(q_len(ox, oy), 1), full = (ox * nx + oy * ny) / n;  /* of 1 << 30 */
    int64_t l = tb.r + 40 * MM + full * 200 / (1 << 30) * MM, k = 60 * MM + ((1 << 30) - full) * 160 / (1 << 30) * MM;
    int side = (nx * oy - ny * ox) >> 30 > 0 ? -1 : 1;
    cv_begin();
    cv_line(sx(b->x + ox * tb.r / n), sy(b->y + oy * tb.r / n), sx(b->x + ox * l / n), sy(b->y + oy * l / n), 28);
    cv_fill_at(0xffe080, 0xffe080, 220, 0, 0);
    cv_begin();
    cv_line(sx(gx - side * oy * tb.r / n), sy(gy + side * ox * tb.r / n), sx(gx - side * oy * k / n), sy(gy + side * ox * k / n), 20);
    cv_fill_at(0xffffff, 0xffffff, 130, 0, 0);
}
static void view_scene(void)
{
    if (bg_cloth != prefs.cloth)
        paint_table();
    cv_use(&bg);
    const uint32_t *from = cv_px;
    int row = cv->w;
    cv_use(&app_canvas);
    for (int y = 0; y < H; y++)
        memcpy(cv_px + y * cv->w, from + y * row, W * 4);
    for (int i = 0; i < 6; i++)         /* those on their way down */
        if (sinking[i].t > 0) {
            const struct pocket *p = &tb.pocket[sinking[i].at];
            int t = sinking[i].t, x = (int)(sinking[i].x + (int64_t)(p->x - sinking[i].x) * (20 - t) / 20), y = (int)(sinking[i].y + (int64_t)(p->y - sinking[i].y) * (20 - t) / 20);
            ball_draw(sx(x), sy(y), across(tb.r) * (60 + t * 2) / 100, sinking[i].who, &from_above, 0, 256 * t / 20);
        }
    for (int i = 0; i < g.k.n; i++) {
        const struct ball *b = &g.k.b[i];
        if (!b->on)
            continue;
        int64_t off = b->x - tb.w / 2;
        cv_begin();
        cv_ellipse(sx(b->x + off / 90) + 20, sy(b->y) + 56, across(tb.r) + 10, across(tb.r));
        cv_fill_at(0, 0, 88, 0, 0);
    }
    bool lining = state == P_AIM || state == P_PULL || state == P_SHOW;
    if (state == P_AIM && my_turn() && !prefs.noline)
        draw_lines();
    for (int i = 0; i < g.k.n; i++)
        if (g.k.b[i].on)
            ball_draw(sx(g.k.b[i].x), sy(g.k.b[i].y), across(tb.r) + 4, i, &from_above, cloth(), 256);
    if (lining && g.k.b[0].on)
        draw_stick();
}

static void view_begin(void) { pulling = PULL_NONE; }
static void view_drag(int x, int y)
{
    if (state != P_AIM || !my_turn())
        return;
    const struct ball *c = &g.k.b[0];
    int64_t dx = tx(x) - c->x, dy = ty(y) - c->y;
    if (pulling == PULL_BALL) {
        int32_t nx = (int32_t)MAX(tb.r, MIN(tx(x), (int64_t)tb.w - tb.r)), ny = (int32_t)MAX(tb.r, MIN(ty(y), (int64_t)tb.h - tb.r));
        if (may_place(nx, ny))
            g.k.b[0].x = nx, g.k.b[0].y = ny;
    } else if (pulling == PULL_CUE) {
        int64_t d = q_len(dx, dy);
        holding = d > 2 * tb.r;
        if (holding)
            aim.a = q_angle(-dy, -dx);
        power = (int)MAX(0, MIN((d - 2 * tb.r) / MM * 1000 / 480, 1000));
        pull = 30 + power / 3;
    } else if (pulling == PULL_AIM && q_len(dx, dy) > tb.r) {
        aim.a = q_angle(dy, dx);
    }
    app_dirty = true;
}
static void view_press(int x, int y)
{
    const struct ball *c = &g.k.b[0];
    if (state != P_AIM || !my_turn() || y > H - HUD)
        return;
    bool near = q_len(tx(x) - c->x, ty(y) - c->y) < 2 * tb.r;
    pulling = near ? (placing ? PULL_BALL : PULL_CUE) : PULL_AIM;
    if (pulling == PULL_AIM)
        view_drag(x, y);
}
static void view_release(int x, int y)
{
    (void)x, (void)y;
    if (pulling == PULL_CUE) {
        if (holding && power > 15)
            play_now();
        else
            holding = false, power = 350, pull = 30;
    }
    pulling = PULL_NONE;
    app_dirty = true;
}
static void view_hover(int x, int y) { (void)x, (void)y; }

/* ---- the program ---- */
enum { M_GAME = 129, M_EDIT, M_TABLE };
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 6u);
    last = now;
    if (!n)
        return;
    if (FrontWindow() == app_win)
        play_keys(n);
    play_tick(n);
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    turn_aim(-n * (FULL / 3600));
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if ((ch == 13 || ch == 3) && state == P_TITLE)
        do_hot(H_PLAY);
    else if ((ch == 13 || ch == 3) && state == P_END)
        do_hot(H_NEXT);
    else if (ch == 27 && state == P_AIM)
        turn_spin(-aim.side, -aim.up);
}
static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_GAME), t = GetMenuHandle(M_TABLE), e = GetMenuHandle(M_EDIT);
    bool mine = state == P_AIM && my_turn();
    (mine ? EnableItem : DisableItem)(m, 2);
    (have_before && (mine || state == P_END) ? EnableItem : DisableItem)(m, 4);
    (have_before && mine && prefs.against == ALONE ? EnableItem : DisableItem)(e, 1);
    CheckItem(t, 1, !prefs.noline);
    CheckItem(t, 2, !app_mute);
    for (int i = 0; i < 4; i++)
        CheckItem(t, (int16_t)(4 + i), prefs.cloth == i);
}
static void command(int menu, int item)
{
    if (menu == M_GAME)
        play_do((const int8_t[]){ 0, D_NEW, D_GIVE, 0, D_AGAIN, 0, D_HOW, 0, D_QUIT }[item]);
    else if (menu == M_EDIT && item == 1)
        play_do(D_BACK);
    else if (menu == M_TABLE)
        play_do(item == 1 ? D_LINES : item == 2 ? D_SOUND : D_CLOTH + item - 4);
}
static bool closing(void) { keep(); return true; }
static void start(void)
{
    if (!cv_new(&bg, W, H))
        app_quit = true;
    cv_use(&app_canvas);
    play_start();
}
static void press(int x, int y, int clicks, int mods) { (void)clicks, (void)mods; play_press(x, y); }

int main(void)
{
    static struct app a = { .name = "Corner Pocket", .creator = FOUR_CC('N', 'f', 'C', 'P'), .w = W, .h = H, .period = 1, .background = false, .start = start, .tick = tick,
                            .draw = play_draw, .press = press, .drag = play_drag, .release = play_release, .key = key, .menus = menus, .command = command, .close = closing, .wheel = wheel };
    return app_run(&a);
}
