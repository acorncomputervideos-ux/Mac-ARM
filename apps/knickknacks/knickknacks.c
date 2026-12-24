/*
 * Knick-Knacks - a shelf of toys (1.5; original code and pictures;
 * docs/NATIVE.md): a lava lamp, a snow globe to shake, and five steel
 * balls. toys.h moves them, shelf.h draws them; this is the window.
 */
#include "apps/common/app.h"
#include "apps/knickknacks/shelf.h"

#define PREFS "Knick-Knacks"
enum { M_FILE = 129, M_EDIT, M_LAMP, M_ROOM };
enum { L_ON = 1, L_FIRST = 3 };
enum { R_DIM = 1, R_FOREVER, R_BOX = 4, R_SHAKE, R_SOUND = 7 };
enum { S_KNOCK = 200, S_SWITCH = 203, S_SWISH = 204, S_BOX = 210, BOX_TICKS = 42 * 60 };
enum { LEAVE, GLOBE, BALL } ;
static int held, from_x, from_y;
static uint32_t box_until;

static void keep(void)
{
    const uint8_t p[6] = { 'K', (uint8_t)wax_is, dim, lamp_on, ball_forever, app_mute };
    app_save(PREFS, p, sizeof p);
}

static void box(bool on)                        /* the music box in the globe's stand */
{
    static SndChannelPtr ch;
    SndCommand f = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
    if (ch) {
        SndDoImmediate(ch, &f);
        SndDoImmediate(ch, &q);
    }
    box_until = 0;
    Handle h = on && !app_mute ? GetResource(FOUR_CC('s', 'n', 'd', ' '), S_BOX) : 0;
    if (!h || (!ch && SndNewChannel(&ch, sampledSynth, 0, 0) != noErr))
        return;
    SndPlay(ch, h, true);
    box_until = TickCount() + BOX_TICKS;
}

static void start(void)
{
    uint8_t p[6];
    if (app_load(PREFS, p, sizeof p) == (int32_t)sizeof p && p[0] == 'K' && p[1] < WAX_COLOURS)
        wax_is = p[1], dim = p[2], lamp_on = p[3], ball_forever = p[4], app_mute = p[5];
    lamp_start();
    globe_start();
}

static void tick(void)
{
    static uint32_t last;
    static int glow = -1, hush;
    uint32_t now = TickCount(), n = last ? now - last : 1;
    last = now;
    for (uint32_t i = 0; i < MIN(n, 6u); i++) {
        cradle_step();
        if (ball_clack > 3000)
            app_sound(S_KNOCK + (ball_clack > 130000 ? 2 : ball_clack > 45000 ? 1 : 0));
        if ((now + i) & 1) {
            lamp_step();
            globe_step();
            hush -= hush > 0;
            if (globe_stir > 1500 && !hush)
                app_sound(S_SWISH), hush = 26;
        }
    }
    if (glow != (lamp_warm > 40))
        glow = lamp_warm > 40, backdrop_old = true;
    app_dirty = true;
}

static bool on_globe(int x, int y)
{
    int dx = x - GLOBE_X - (globe_x >> 8), dy = y - GLOBE_Y - (globe_y >> 8);
    return dx * dx + dy * dy < GLOBE_R * GLOBE_R || (ABS(dx) < 74 && dy > 70 && dy < SHELF - GLOBE_Y);
}
static void pull(int x, int y)                  /* a ball goes where the hand does, as far as its string lets it */
{
    int dx = x - CRADLE_X - (ball_held * 2 - BALLS + 1) * BALL_R, dy = MAX(y - PIVOT, 20), l = MAX(cv_sqrt(dx * dx + dy * dy), 1);
    int s = dx * 4096 / l, a = 0;
    for (int bit = 32768; bit; bit >>= 1)               /* the angle with that sine */
        if (rad_sin(a + bit) <= ABS(s) && a + bit <= SWING)
            a += bit;
    ball_to = s < 0 ? -a : a;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    held = LEAVE;
    from_x = x, from_y = y;
    if (ABS(x - LAMP_X) < 54 && y > LAMP_FOOT) {        /* its foot, where the switch is */
        lamp_on = !lamp_on;
        app_sound(S_SWITCH);
        keep();
    } else if (ABS(x - LAMP_X) < 50 && y > LAMP_FOOT - LAMP_H - 26 && y < LAMP_FOOT) {
        wax_is = (wax_is + 1) % WAX_COLOURS;
        backdrop_old = true;
        keep();
    } else if (ABS(x - GLOBE_X - 86) < 12 && ABS(y - GLOBE_Y - 118) < 18) {
        app_sound(S_SWITCH);
        box(!box_until);
    } else if (on_globe(x, y)) {
        held = GLOBE;
        globe_held = true;
        globe_tx = globe_x, globe_ty = globe_y;
    } else {
        for (int i = 0; i < BALLS; i++) {
            int bx, by;
            ball_place(i, &bx, &by);
            if (ABS(bx / 16 - x) <= BALL_R && ABS(by / 16 - y) <= BALL_R + 3) {
                held = BALL;
                ball_held = i;
                pull(x, y);
                break;
            }
        }
    }
}
static void drag(int x, int y)
{
    if (held == GLOBE)
        globe_tx = MIN(MAX(x - from_x, -120), 120) * 256, globe_ty = MIN(MAX(y - from_y, -110), 0) * 256;
    else if (held == BALL)
        pull(x, y);
}
static void release(int x, int y)
{
    (void)x, (void)y;
    globe_held = false;
    ball_held = -1;
    held = LEAVE;
}

static void shake(void)
{
    globe_vx += cv_rand(2) ? 9000 : -9000, globe_vy -= 5000;
}
static void menus(void)
{
    MenuHandle l = GetMenuHandle(M_LAMP), r = GetMenuHandle(M_ROOM);
    CheckItem(l, L_ON, lamp_on);
    for (int i = 0; i < WAX_COLOURS; i++)
        CheckItem(l, (int16_t)(L_FIRST + i), i == wax_is);
    CheckItem(r, R_DIM, dim);
    CheckItem(r, R_FOREVER, ball_forever);
    CheckItem(r, R_BOX, box_until != 0);
    CheckItem(r, R_SOUND, !app_mute);
}
static void command(int menu, int item)
{
    if (menu == M_FILE)
        app_quit = true;
    if (menu == M_LAMP) {
        if (item == L_ON)
            lamp_on = !lamp_on, app_sound(S_SWITCH);
        else if (item >= L_FIRST && item < L_FIRST + WAX_COLOURS)
            wax_is = item - L_FIRST;
    }
    if (menu == M_ROOM)
        switch (item) {
        case R_DIM: dim = !dim; app_sound(S_SWITCH); break;
        case R_FOREVER: ball_forever = !ball_forever; break;
        case R_BOX: box(!box_until); break;
        case R_SHAKE: shake(); break;
        case R_SOUND: app_mute = !app_mute; if (app_mute) box(false); break;
        }
    backdrop_old = app_dirty = true;
    keep();
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == ' ')
        shake();
    else if (ch >= '1' && ch <= '4')                    /* that many balls */
        for (int i = 0; i < ch - '0'; i++)
            ball[i].a = -42000, ball[i].v = 0;
}
static void frame(void)
{
    if (box_until && (int32_t)(TickCount() - box_until) > 0)
        box_until = 0;
    draw_shelf();
}

int main(void)
{
    static struct app a = { .name = "Knick-Knacks", .creator = FOUR_CC('N', 'f', 'K', 'n'), .w = W, .h = H, .period = 2, .background = true, .start = start,
                            .tick = tick, .draw = frame, .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command };
    return app_run(&a);
}
