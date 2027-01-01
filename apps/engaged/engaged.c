/*
 * Engaged Tone - the internet of 1997, all of it pretend: a dialler, a modem
 * that screeches, pages that take their time, and somebody downstairs who
 * wants the phone (original code, words, pictures, sounds and music;
 * docs/NATIVE.md). It never touches the network, and no number is ever rung.
 * line.h is the telephone line, pages.h the internet, web.h the rules and
 * look.h what it all looks like; this is the window, the keys and the
 * loudspeaker.
 */
#include "apps/common/app.h"
#include "apps/engaged/web.h"
#include "apps/engaged/look.h"

enum { M_LINE = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_RING = 1, I_WEB, I_HOW = 4, I_QUIT = 6 };
enum { O_MUSIC = 1, O_SOUND, O_REDIAL };

static bool ready;

/* ---- the band: one channel that goes round and round ---- */
static SndChannelPtr player;
static int playing, wanted, loud;
static void band_do(int cmd, uint32_t p2)
{
    SndCommand c = { (uint16_t)cmd, 0, (int32_t)p2 };
    if (player)
        SndDoImmediate(player, &c);
}
static void band_loud(void) { band_do(volumeCmd, (uint32_t)loud << 16 | (uint32_t)loud); }
static void band_tick(void)
{
    static Handle tune[8];
    int want = prefs.no_music || FrontWindow() != app_win ? 0 : wanted, to = ln.mum ? 20 : 64;
    if (playing != want && loud) {
        loud = MAX(loud - 6, 0);
        band_loud();
    } else if (playing != want) {
        band_do(quietCmd, 0);
        playing = 0;
        if (!want)
            return;
        if (!tune[want] && (tune[want] = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)(128 + want))) != 0)
            HLock(tune[want]);
        if (!tune[want] || (!player && SndNewChannel(&player, sampledSynth, 0, 0) != noErr)) {
            wanted = 0;
            return;
        }
        playing = want;
        band_loud();
        band_do(soundCmd, rd32(tune[want]));
        band_do(freqCmd, 60);
    } else if (playing && loud != to) {
        loud += loud < to ? MIN(4, to - loud) : -MIN(4, loud - to);
        band_loud();
    }
}
static void play_music(int on) { wanted = on; }
/* the telephone line has a channel to itself, so that it can be put down */
static void line_sound(int id)
{
    static SndChannelPtr line;
    SndCommand f = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
    if (line)
        SndDoImmediate(line, &f), SndDoImmediate(line, &q);
    Handle h = id && !app_mute ? GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)id) : 0;
    if (h && (line || SndNewChannel(&line, sampledSynth, 0, 0) == noErr))
        SndPlay(line, h, true);
}
static void play_sound(int id) { app_sound(id); }
static void keep(void) { app_save("Engaged Tone", &prefs, sizeof prefs); }

/* The dialler is a small window and the browser a large one. */
static void size_to(int w, int h)
{
    Rect r, s;
    if (app->w == w && app->h == h)
        return;
    app_fill_screen(false);
    app_window_is(&r), app_screen(&s);
    int x = MIN(MAX((r.left + r.right - w) / 2, 6), MAX(s.right - w - 6, 6)), y = MAX(MIN(r.top, s.bottom - h - 8), 46), was = app->fit;
    r = (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    app->fit = FIT_FLOW;
    app_window_to(&r);
    app->fit = was, app_w0 = w, app_h0 = h, app_unzoomed = (Rect){ 0, 0, 0, 0 };
    app_place(), app_fit_screen();
}
static void look(void)                                  /* what is on the screen has changed, perhaps */
{
    static int was = -1;
    char t[60];
    Str255 name;
    int now = ui.screen == U_WEB ? 100 + ui.page : ui.screen;
    if (now == was)
        return;
    bool web = ui.screen == U_WEB;
    was = now;
    size_to(web ? WEB_W : DIAL_W, web ? WEB_H : DIAL_H);
    if (ui.screen == U_DIAL)
        focus = -1;
    dial_buttons();
    ksnprintf(t, sizeof t, web && ui.page == PG_HOME ? "Welcome to %s" : "%s", web && ui.page == PG_HOME ? isps[ln.isp] : web ? pages[ui.page].title : ui.screen == U_BILL ? "The Bill" : "Engaged Tone PPP");
    SetWTitle(app_win, nf_pstr(name, t));
    app_dirty = true;
}
static void draw(void)
{
    if (ready)
        game_draw();
    else
        cv_rect(0, 0, DIAL_W, DIAL_H, FACE);
}

/* ---- the keys and the clock ---- */
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
    last = now;
    if (!ready)
        return;
    band_tick();
    for (int i = 0; i < n; i++)                         /* the meter runs whether you look or not */
        game_step();
    look();
    app_dirty = true;
}
static void password_dots(void)
{
    for (int i = 0; i < (int)sizeof pass_dots; i++)
        pass_dots[i] = i < prefs.stars ? (char)0xa5 : 0;
}
static void key(int ch, int vk, int mods)
{
    (void)vk;
    if (!ready)
        return;
    if (ui.screen == U_DIAL && !ln.state && ch == 9) {
        focus = (focus + (mods & shiftKey ? FIELDS - 1 + (focus < 0) : 1)) % FIELDS;
    } else if (ui.screen == U_DIAL && !ln.state && focus >= 0 && ch != 13 && ch != 27) {
        if (focus == F_PASS) {                          /* how many letters is all it ever knows of it */
            int k = prefs.stars + (ch == 8 ? -1 : ch >= 32 ? 1 : 0);
            prefs.stars = (uint8_t)MIN(MAX(k, 0), 16), password_dots(), fields[F_PASS].caret = prefs.stars;
        } else if (focus == F_NAME || ch < 32 || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-') {
            app_field_key(&fields[focus], ch);
        } else {
            SysBeep(5);
        }
        keep();
    } else {
        game_key(ch);
    }
    look();
    app_dirty = true;
}
static int choose(int x, int y, const char *const *items, int n, int now)
{
    Str255 s;
    MenuHandle m = NewMenu(200, nf_pstr(s, "x"));
    if (!m)
        return -1;
    for (int i = 0; i < n; i++)
        AppendMenu(m, nf_pstr(s, "x")), SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(s, items[i]));
    CheckItem(m, (int16_t)(now + 1), true);
    Point p = { (int16_t)y, (int16_t)x };
    SetPort(app_win);
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)(now + 1)) & 0xffff) - 1;
    DisposeMenu(m);
    SetPort(app_win);
    app_dirty = true;
    return k;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (!ready)
        return;
    if (ui.screen == U_DIAL && !ln.state && !ui.redial) {
        int k = -1;
        focus = -1;
        if (hit(x, y, 142, 14, 190, 20)) {
            if ((k = choose(142, 14, isps, ISPS, prefs.isp)) >= 0)
                prefs.isp = (uint8_t)k;
        } else if (hit(x, y, 308, 136, 122, 20)) {
            const char *s[SPEEDS];
            for (int i = 0; i < SPEEDS; i++)
                s[i] = speeds[i].name;
            if ((k = choose(308, 136, s, SPEEDS, prefs.speed)) >= 0)
                prefs.speed = (uint8_t)k;
        }
        for (int i = 0; i < FIELDS; i++)
            if (hit(x, y, 102, 84 + i * 26, i == F_NUMBER ? 150 : 200, 20))
                focus = i, fields[i].caret = (int)strlen(fields[i].s);
        if (k >= 0)
            keep();
    }
    game_click(x, y);
    look();
    app_dirty = true;
}
static void release(int x, int y) { (void)x, (void)y, game_release(), app_dirty = true; }
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (ready && ui.screen == U_WEB && !ln.mum && !ui.file)
        scroll_by(n * 48), app_dirty = true;
}
static void quiet(void) { line_sound(0), app_mute = !app_mute, prefs.no_sound = app_mute, keep(); }
static void button(int id)
{
    switch (id) {
    case BT_CONNECT: play_sound(SO_CLICK), connect(); break;
    case BT_BROWSE: play_sound(SO_CLICK), browse(); break;
    case BT_PLEAD: mum_plead(); break;
    case BT_ALLRIGHT: line_drop(); break;
    case BT_AGAIN: game_key(13), connect(); break;
    case BT_REDIAL: prefs.no_redial = !prefs.no_redial, keep(); break;
    case BT_SPEAKER: quiet(); break;
    }
    look(), dial_buttons();
    app_dirty = true;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_LINE), o = GetMenuHandle(M_OPTIONS);
    Str255 t;
    SetMenuItemText(g, I_RING, nf_pstr(t, ln.state == L_ON ? "Disconnect" : ln.state || ui.redial ? "Cancel" : "Connect"));
    SetMenuItemText(g, I_WEB, nf_pstr(t, ui.screen == U_WEB ? "Show Dialler" : "Open Browser"));
    if (ln.state == L_ON) EnableItem(g, I_WEB); else DisableItem(g, I_WEB);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !app_mute), CheckItem(o, O_REDIAL, !prefs.no_redial);
}
static void tell(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void command(int menu, int item)
{
    if (menu == M_LINE && item == I_RING && ready) {
        if (ui.screen == U_BILL) game_key(13);
        connect();
    } else if (menu == M_LINE && item == I_WEB && ready) {
        if (ui.screen == U_WEB) dialler(); else browse();
    } else if (menu == M_LINE && item == I_HOW) {
        tell("Click Connect and wait; then open the browser. The internet has about a dozen pages, and they come when they are ready. "
             "Every minute costs money, somebody will want the phone, and none of it is real: nothing is ever rung.");
    } else if (menu == M_LINE && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: quiet(); break;
        case O_REDIAL: prefs.no_redial = !prefs.no_redial; break;
        }
        keep();
    }
    look();
    app_dirty = true;
}
static bool closing(void)
{
    line_sound(0);
    keep();
    if (player)
        SndDisposeChannel(player, true);
    return true;
}

static uint8_t *resource(OSType type, uint32_t *n)
{
    Handle h = GetResource(type, 128);
    if (!h)
        return 0;
    HLock(h);
    *n = (uint32_t)GetHandleSize(h);
    return Gn(rd32(h), *n);
}
static void start(void)
{
    app_load("Engaged Tone", &prefs, sizeof prefs);    /* 1.0's are shorter, and the rest is nothing */
    uint32_t n = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'E', 'a'), &n);
    dice = NFClockNow() * 2654435761u ^ TickCount();
    ready = a && art_open(a, n);
    if (ready)
        game_first();
    fields[F_NAME] = (struct app_field){ prefs.name, NAME, 0 }, fields[F_NUMBER] = (struct app_field){ prefs.number, NUMBER - 6, 0 }, fields[F_PASS] = (struct app_field){ pass_dots, sizeof pass_dots, 0 };
    password_dots();
    app_mute = prefs.no_sound;
}

int main(void)
{
    static struct app a = { .name = "Engaged Tone", .creator = FOUR_CC('N', 'f', 'E', 'T'), .w = DIAL_W, .h = DIAL_H, .period = 1, .background = true, .start = start, .button = button,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .release = release, .wheel = wheel };
    app_period = true;
    return app_run(&a);
}
