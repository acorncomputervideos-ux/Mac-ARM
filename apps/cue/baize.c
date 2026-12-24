/*
 * Green Baize - snooker, six reds, eight ball and nine ball in three
 * dimensions (original code, drawing and sounds; docs/NATIVE.md). The room
 * and the table are drawn by hall.h; here are the eye that looks at them,
 * the pointer and the menus.
 */
#include "apps/cue/hall.h"

enum { W = 1000, H = 640 };
static const char *const view_name = "Green Baize", *const view_line = "Snooker and pool, with the lamps low and the cloth brushed";
static const int8_t kinds[] = { G_SNOOKER, G_SIX, G_EIGHT, G_NINE, -1 };
static const int8_t *const view_kinds = kinds;
static const char *const view_help = "Drag left and right to aim, up and down to raise your eye; the wheel comes nearer. The arrows aim finely. "
    "Pull down on the bar at the right and let go to play, or hold Space and let go. The big white ball is for spin. 1, 2 and 3 change the view; F fills the screen.";

/* ---- the eye ---- */
enum { BEHIND, ABOVE, ACROSS };
struct place { int32_t x, y, yaw, pitch, dist, drop; };         /* what it looks at, from where; sixteenths of a mm. drop: how far below the middle of the picture that is, of 100 */
static struct place now;
static int view = BEHIND, full;
static int32_t lift = FULL / 28, away = 1150, round_yaw = FULL / 8, round_lift = FULL / 14, round_away = 3400;  /* the player's own choices; away in mm */
static bool cut;                        /* go straight there */
static enum { PULL_NONE, PULL_AIM, PULL_LOOK, PULL_BALL, PULL_POINT } pulling;
static int last_x, last_y;

static int focal(void) { return MIN(cv->w * 95 / 100, cv->h * 150 / 100); }
static int32_t fit(int64_t wide, int64_t high)  /* how far off to see all of that */
{
    return (int32_t)MAX(wide * focal() / (cv->w * 82 / 100), high * focal() / ((cv->h - HUD) * 88 / 100));
}
static struct place wanted(void)
{
    const struct ball *c = &g.k.b[0];
    struct place p = { UN(c->x), UN(c->y), aim.a, lift, away * M16, 14 };
    int32_t mx = UN(tb.w) / 2, my = UN(tb.h) / 2;
    if (state == P_TITLE) {
        static uint32_t t0;
        uint32_t t = TickCount();
        if (!t0)
            t0 = t;
        return (struct place){ mx, my, (int32_t)(((t - t0) * (FULL / 5400) + FULL / 5) & (FULL - 1)), FULL / 34 + (q_sin((int32_t)((t - t0) * (FULL / 3100) & (FULL - 1))) >> 13), UN(tb.w) * 7 / 10, 6 };
    }
    if (view == ABOVE)
        return (struct place){ mx, my, FULL / 4, FULL / 4 - 40000, fit(UN(tb.w) + 2 * (PAD + WOOD), UN(tb.h) + 2 * (PAD + WOOD)), -6 };
    if (view == ACROSS)
        return (struct place){ mx, my, round_yaw, round_lift, round_away * M16, 0 };
    if (replaying) {                    /* from beside the shot, on whichever side has more table in view */
        static struct place beside;
        if (state == P_SHOW) {
            int64_t dx = q_cos(aim.a) >> 16, dy = q_sin(aim.a) >> 16, ox = mx - p.x, oy = my - p.y;
            beside = (struct place){ (p.x + mx) / 2, (p.y + my) / 2, (aim.a + (dx * oy - dy * ox > 0 ? 1 : -1) * (FULL / 7)) & (FULL - 1), FULL / 18, 2500 * M16, 0 };
        }
        return beside;
    }
    if (state == P_ROLL || state == P_WAIT || state == P_END) {
        p.pitch = MAX(lift, FULL / 17), p.dist = MAX(p.dist, 2100 * M16);
        if (!c->on)
            p.x = now.x, p.y = now.y;
        else                            /* half towards the middle, to see more of it */
            p.x = (p.x * 2 + mx) / 3, p.y = (p.y * 2 + my) / 3;
        p.drop = 6;
    } else if (!my_turn()) {
        p.pitch = FULL / 18, p.dist = 1900 * M16;
    } else if (placing) {
        p.pitch = MAX(lift, FULL / 13), p.dist = MAX(p.dist, 1500 * M16);
    }
    return p;
}
static void look_from(void)
{
    eye_turn(now.yaw, now.pitch);
    eye.focal = focal();
    eye.cx = cv->w / 2, eye.cy = (cv->h - HUD) / 2 + cv->h * now.drop / 100;
    int32_t up = UN(tb.r) + (int32_t)((int64_t)now.dist * -eye.f[2] >> 14);
    eye.at = (struct p3){ (int32_t)(now.x - ((int64_t)now.dist * eye.f[0] >> 14)), (int32_t)(now.y - ((int64_t)now.dist * eye.f[1] >> 14)), MAX(up, 85 * M16) };
}
static void move_eye(int n)
{
    if (pulling == PULL_BALL)
        return;
    struct place p = wanted();
    if (cut) {
        now = p;
        cut = false;
        app_dirty = true;
        return;
    }
    int slow = state == P_TITLE ? 40 : pulling == PULL_AIM || pulling == PULL_LOOK ? 3 : state == P_ROLL ? 28 : 11;
    struct place was = now;
    for (; n > 0; n--) {
#define EASE(a) now.a += (p.a - now.a) / slow
        EASE(x), EASE(y), EASE(pitch), EASE(dist);
        now.drop += p.drop > now.drop ? 1 : p.drop < now.drop ? -1 : 0;
        now.yaw = (now.yaw + shortest(now.yaw, p.yaw) / (state == P_AIM && my_turn() && q_abs(shortest(now.yaw, p.yaw)) < FULL / 40 ? 3 : slow)) & (FULL - 1);
#undef EASE
    }
    if (memcmp(&was, &now, sizeof was))
        app_dirty = true;
}
static bool spot_under(int x, int y, int32_t *bx, int32_t *by)         /* where on the table that dot is, a ball's middle up; the table's lengths */
{
    int64_t a, b, dx, dy;
    look_from();
    if (!row_on(y, UN(tb.r), &a, &b, &dx, &dy))
        return false;
    a = (a + dx * x) >> 16, b = (b + dy * x) >> 16;
    if (q_abs(a) > 8000 * M16 || q_abs(b) > 8000 * M16)
        return false;
    *bx = (int32_t)MIN(MAX(a, -2000 * M16) * 4096, 0x7fffffffll), *by = (int32_t)MIN(MAX(b, -2000 * M16) * 4096, 0x7fffffffll);
    return true;
}

static void view_scene(void)
{
    look_from();
    bool cue = state == P_AIM || state == P_PULL || state == P_SHOW;
    hall_draw(cue, state == P_AIM && my_turn() && !prefs.noline);
}
static void view_begin(void) { pulling = PULL_NONE; }
static void point_at(int x, int y)
{
    int32_t bx, by;
    if (spot_under(x, y, &bx, &by)) {
        int64_t dx = (int64_t)bx - g.k.b[0].x, dy = (int64_t)by - g.k.b[0].y;
        if (q_len(dx, dy) > 2 * tb.r)
            aim.a = q_angle(dy, dx);
    }
}
static void view_press(int x, int y)
{
    last_x = x, last_y = y;
    pulling = view == ACROSS ? PULL_LOOK : PULL_NONE;
    if (y > cv->h - HUD)
        pulling = PULL_NONE;
    else if (state == P_AIM && my_turn()) {
        int32_t bx, by;
        if (placing && spot_under(x, y, &bx, &by) && q_len((int64_t)bx - g.k.b[0].x, (int64_t)by - g.k.b[0].y) < 3 * tb.r)
            pulling = PULL_BALL;
        else if (view == ABOVE)
            pulling = PULL_POINT, point_at(x, y);
        else if (view == BEHIND)
            pulling = PULL_AIM;
    }
    app_dirty = true;
}
static void view_drag(int x, int y)
{
    int dx = x - last_x, dy = y - last_y;
    last_x = x, last_y = y;
    app_dirty = true;
    if (pulling == PULL_LOOK) {
        round_yaw = (round_yaw - dx * (FULL / 1800)) & (FULL - 1);
        round_lift = MAX(FULL / 60, MIN(round_lift + dy * (FULL / 2200), FULL / 5));
    } else if (state != P_AIM || !my_turn()) {
        pulling = PULL_NONE;
    } else if (pulling == PULL_AIM) {   /* slowly for a little, faster for a lot */
        int fast = q_abs(dx) < 3 ? 14400 : q_abs(dx) < 10 ? 6000 : 3000;
        turn_aim(-dx * (FULL / fast));
        lift = MAX(FULL / 60, MIN(lift + dy * (FULL / 2600), FULL / 5));
    } else if (pulling == PULL_POINT) {
        point_at(x, y);
    } else if (pulling == PULL_BALL) {
        int32_t bx, by;
        if (spot_under(x, y, &bx, &by)) {
            if (snooker()) {            /* it stays in the D */
                int64_t ox = MIN(bx - line_at(), 0), oy = by - tb.h / 2, d = q_len(ox, oy);
                if (d > dee())
                    ox = ox * dee() / d, oy = oy * dee() / d;
                bx = (int32_t)(line_at() + ox), by = (int32_t)(tb.h / 2 + oy);
            }
            bx = MAX(tb.r, MIN(bx, tb.w - tb.r)), by = MAX(tb.r, MIN(by, tb.h - tb.r));
            if (may_place(bx, by))
                g.k.b[0].x = bx, g.k.b[0].y = by;
        }
    }
}
static void view_release(int x, int y)
{
    (void)x, (void)y;
    pulling = PULL_NONE;
    app_dirty = true;
}
static void view_hover(int x, int y) { (void)x, (void)y; }

/* ---- the program ---- */
enum { M_GAME = 129, M_EDIT, M_VIEW, M_CLOTH };
static void set_full(bool on)
{
    if (on == full)
        return;
    if (on) {
        app_full_max = 1366;
        if (!app_go_full()) {
            SysBeep(10);
            return;
        }
        if (app_full.h < 480) {
            app_end_full();
            SysBeep(10);
            return;
        }
    } else {
        HideCursor();
        app_end_full();
    }
    if (on)
        ShowCursor();                   /* the pointer is needed here */
    full = on;
    nhots = 0;
    app_dirty = true;
}
static void show(void)
{
    cv_use(&app_full);
    play_draw();
    app_show_full();
    app_dirty = false;
}
static void tick(void)
{
    static uint32_t last;
    uint32_t t = TickCount();
    int n = (int)MIN(t - last, 6u);
    last = t;
    if (!n || FrontWindow() != (full ? app_fullwin : app_win))
        return;                         /* another program is in front: the game waits */
    cv_use(full ? &app_full : &app_canvas);
    play_keys(n);
    play_tick(n);
    move_eye(n);
    if (full && app_dirty)
        show();
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (view == ACROSS)
        round_away = MAX(1500, MIN(round_away + n * 90, 4600));
    else if (view == BEHIND)
        away = MAX(420, MIN(away + n * 45, 2400));
    else
        turn_aim(-n * (FULL / 3600));
    app_dirty = true;
}
static void look(int v) { view = v; app_dirty = true; }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if ((ch == 13 || ch == 3) && state == P_TITLE)
        do_hot(H_PLAY);
    else if ((ch == 13 || ch == 3) && state == P_END)
        do_hot(H_NEXT);
    else if (ch == 'f' || ch == 'F')
        set_full(!full);
    else if (ch >= '1' && ch <= '3')
        look(ch - '1');
    else if (ch == '-' || ch == '=' || ch == '+')
        wheel(0, 0, ch == '-' ? 2 : -2);
    else if (ch == 27 && full)
        set_full(false);
    else if (ch == 27)
        turn_spin(-aim.side, -aim.up);
    else if ((ch == 'r' || ch == 'R') && !demo)
        see_again();
}
static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_GAME), v = GetMenuHandle(M_VIEW), e = GetMenuHandle(M_EDIT), c = GetMenuHandle(M_CLOTH);
    bool mine = state == P_AIM && my_turn();
    (mine ? EnableItem : DisableItem)(m, 2);
    (have_before && (mine || state == P_END) ? EnableItem : DisableItem)(m, 4);
    (have_before && mine && prefs.against == ALONE ? EnableItem : DisableItem)(e, 1);
    for (int i = 0; i < 3; i++)
        CheckItem(v, (int16_t)(3 + i), view == i);
    CheckItem(v, 7, !prefs.noline);
    CheckItem(v, 8, !app_mute);
    for (int i = 0; i < 4; i++)
        CheckItem(c, (int16_t)(1 + i), prefs.cloth == i);
}
static void command(int menu, int item)
{
    if (menu == M_GAME) {
        int what = (const int8_t[]){ 0, D_NEW, D_GIVE, 0, D_AGAIN, 0, D_HOW, 0, D_QUIT }[item];
        if (what == D_HOW)
            set_full(false);
        play_do(what);
    } else if (menu == M_EDIT && item == 1) {
        play_do(D_BACK);
    } else if (menu == M_CLOTH) {
        play_do(D_CLOTH + item - 1);
    } else if (menu == M_VIEW) {
        if (item == 1)
            set_full(!full);
        else if (item <= 5)
            look(item - 3);
        else
            play_do(item == 7 ? D_LINES : D_SOUND);
    }
}
static bool closing(void) { keep(); return true; }
static void start(void)
{
    cv_use(&app_canvas);
    play_start();
    cut = true;
}
static void press(int x, int y, int clicks, int mods) { (void)clicks, (void)mods; play_press(x, y); }

static bool event(const EventRecord *e)         /* full screen has a window of its own */
{
    if (app_quit && full)
        set_full(false);
    if (!full)
        return false;
    if (e->what == updateEvt && (WindowPtr)e->message == app_fullwin) {
        BeginUpdate(app_fullwin);
        app_show_full();
        EndUpdate(app_fullwin);
        return true;
    }
    if (e->what != mouseDown)
        return false;
    Rect r;
    Point p = e->where, was = p;
    SetPort(app_fullwin);
    GetPortRect(&r);
    int w = MAX(r.right - r.left, 1), h = MAX(r.bottom - r.top, 1);
#define ACROSS_(q) ((q).h * app_full.w / w), ((q).v * app_full.h / h)
    cv_use(&app_full);
    play_press(ACROSS_(p));
    while (full && StillDown()) {
        SetPort(app_fullwin);
        GetMouse(&p);
        cv_use(&app_full);
        if (p.h != was.h || p.v != was.v)
            play_drag(ACROSS_(p));
        was = p;
        tick();
    }
    cv_use(&app_full);
    play_release(ACROSS_(p));
#undef ACROSS_
    return true;
}

int main(void)
{
    static struct app a = { .name = "Green Baize", .creator = FOUR_CC('N', 'f', 'G', 'B'), .w = W, .h = H, .own_full = true, .period = 1, .background = true,  .start = start, .tick = tick,
                            .draw = play_draw, .press = press, .drag = play_drag, .release = play_release, .key = key, .menus = menus, .command = command, .close = closing,
                            .wheel = wheel, .event = event };
    return app_run(&a);
}
