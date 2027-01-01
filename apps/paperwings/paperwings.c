/*
 * Paper Wings - a paper plane, in three dimensions (0.92; original code,
 * design and pictures; docs/NATIVE.md). The worlds, the flying and the
 * drawing are fly.h; this is the window, the keys and what is written on top.
 */
#define THIS_GAME TG_PAPERWINGS
#include "apps/common/app.h"
#include "apps/common/nameplate.h"
#include "apps/paperwings/fly.h"

#define NAME_PREFS "Paper Wings"
enum { W = 800, H = 520 };
enum { M_GAME = 129, M_EDIT, M_WORLD, M_OPTIONS };
enum { I_FLY = 1, I_FREE, I_END, I_HOW = 5, I_FORGET, I_QUIT = 8 };
enum { O_FULL = 1, O_NOSE, O_MAP, O_MOUSE = 5, O_DIVE, O_SOUND = 8, O_CHIP = 10 };

static struct { uint32_t best[FL_WORLDS]; uint8_t nose, nomap, mouse, dive, mute, world, nochip, spare; } prefs;
static bool title = true, paused, full, record;
static int age, done_age;               /* ticks on this page; since the end */
static struct { char s[48]; uint32_t c; int left; } word;

static void say(const char *s, uint32_t c, int ticks)
{
    ksnprintf(word.s, sizeof word.s, "%s", s);
    word.c = c;
    word.left = ticks;
}
static int medal(int world, uint32_t t);
static void prizes(void)               /* the trophies, by what has been done so far */
{
    int flown = 0, gold = 0;
    for (int i = 0; i < FL_WORLDS; i++)
        if (prefs.best[i])
            flown++, gold += medal(i, prefs.best[i]) == 3;
    trophy_if(flown > 0, 0), trophy_if(gold > 0, 1), trophy_if(flown == FL_WORLDS, 2), trophy_if(gold == FL_WORLDS, 3);
}
static void keep(void) { prizes(), app_save(NAME_PREFS, &prefs, sizeof prefs); }

static void fl_event(int what)
{
    if (title)                          /* the machine is only showing off */
        return;
    static int run;                     /* rings in a row: the chime climbs */
    switch (what) {
    case FE_RING:
        app_sound(200 + run % 8);
        run++;
        break;
    case FE_STAR:
        app_sound(208);
        say(me.free ? "A star!" : "A star!  One second off", 0xffe468, 80);
        break;
    case FE_PUFF: app_sound(209); break;
    case FE_THERMAL:
        app_sound(213);
        say("Warm air: up you go", 0xffffff, 90);
        break;
    case FE_MISS:
        run = 0;
        app_sound(211);
        if (!me.free)
            say("Missed it: three seconds more", 0xffb0a0, 100);
        break;
    case FE_CRASH:
        run = 0;
        app_sound(210);
        say("Crumpled!", 0xffb0a0, 70);
        break;
    case FE_DONE: {
        run = 0;
        done_age = 0;
        app_sound(212);
        uint32_t t = (uint32_t)MAX(fl_time(), 1);
        record = !prefs.best[fl_world] || t < prefs.best[fl_world];
        if (record) {
            prefs.best[fl_world] = t;
            keep();
        }
        word.left = 0;
        break;
    }
    }
}

/* ---- writing and shapes over the picture ---- */
static void clock_text(char *s, size_t n, uint32_t t)
{
    ksnprintf(s, n, "%u:%02u.%u", t / 3600, t / 60 % 60, t % 60 / 6);
}
static void shade(int x, int y, int w, int h, int r, uint32_t c, int alpha)
{
    cv_begin();
    cv_round(x * 16, y * 16, w * 16, h * 16, r * 16);
    cv_fill_at(c, c, alpha, 0, 0);
}
static void text(int x, int y, const char *s, uint32_t c)       /* with a shadow, to be read over anything */
{
    cv_text(x + 1, y + 1, s, 0x101828);
    cv_text(x, y, s, c);
}
static void middle(int x, int y, const char *s, uint32_t c) { text(x - cv_width(s) / 2, y, s, c); }
static int medal(int world, uint32_t t)         /* 3 gold, 2 silver, 1 bronze */
{
    const struct look *k = &looks[world];
    return !t ? 0 : t <= (uint32_t)k->gold * 60 ? 3 : t <= (uint32_t)k->silver * 60 ? 2 : t <= (uint32_t)k->bronze * 60 ? 1 : 0;
}
static void draw_medal(int x, int y, int r, int which)
{
    static const uint32_t top[4] = { 0x8090a8, 0xf0b080, 0xf4f6fc, 0xffe880 }, low[4] = { 0x60708c, 0xa8602c, 0x98a0b4, 0xe09818 };
    if (which) {
        cv_begin();                             /* its ribbon */
        cv_pt((x - r) * 16, (y - r * 2) * 16), cv_pt(x * 16, (y - r * 2) * 16), cv_pt((x + r / 2) * 16, y * 16), cv_pt((x - r / 2) * 16, y * 16);
        cv_close();
        cv_fill(0xe04848, 0xc03038);
        cv_begin();
        cv_pt(x * 16, (y - r * 2) * 16), cv_pt((x + r) * 16, (y - r * 2) * 16), cv_pt((x + r / 2) * 16, y * 16), cv_pt((x - r / 2) * 16, y * 16);
        cv_close();
        cv_fill(0x4870d0, 0x3050a8);
    }
    cv_disc(x, y, r + 1, 0x303848, 0x303848);
    cv_disc(x, y, r, top[which], low[which]);
    cv_disc(x, y, r * 2 / 3, low[which], top[which]);
}
static void star(int x, int y, int r, uint32_t c)
{
    cv_begin();
    for (int i = 0; i < 10; i++) {
        int k = i & 1 ? r * 7 : r * 16;
        cv_pt(x * 16 + (k * fsin(i * 6554) >> 14), y * 16 - (k * fcos(i * 6554) >> 14));
    }
    cv_close();
    cv_fill(c, c);
}

/* The map: the world from above, a dot to each two squares of it. */
static void draw_map(int ox, int oy)
{
    enum { N = 104, R = N / 2 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int dx = x - R, dy = R - y;
            if (dx * dx + dy * dy >= R * R)
                continue;
            int gx = (dx * GRID / N) + GRID / 2, gz = (dy * GRID / N) + GRID / 2;
            uint32_t c = dx * dx + dy * dy >= (R - 2) * (R - 2) ? 0xf4f4f0 : ground[gz][gx] < 0 ? look->deep : paint[gz][gx][0];
            uint32_t *p = &cv_px[(oy + y) * cv->w + ox + x];
            *p = __builtin_bswap32(cv_mix(__builtin_bswap32(*p) & 0xffffff, c, 205));
        }
    int unit = U(GRID * CELL) / N;
    if (!me.free)
        for (int k = 0; k < nrings; k++) {
            int x = ox + R + rings[k].x / unit, y = oy + R - rings[k].z / unit;
            cv_rect(x - 1, y - 1, k == me.next ? 4 : 2, k == me.next ? 4 : 2, k == me.next ? 0xffd040 : k < me.next ? 0x707888 : 0xffffff);
        }
    int x = MAX(-R + 5, MIN(R - 5, (me.x >> 8) / unit)), y = MAX(-R + 5, MIN(R - 5, (me.z >> 8) / unit)), a = me.yaw >> 8;
    for (int k = 0; k < 2; k++) {
        int r = k ? 88 : 116;
        x = k ? x : x + ox + R, y = k ? y : oy + R - y;
        cv_begin();
        for (int i = 0; i < 3; i++) {
            int b = a + (i ? i * 26000 - 6232 : 0);
            cv_pt(x * 16 + (r * fsin(b) >> 14), y * 16 - (r * fcos(b) >> 14));
        }
        cv_close();
        cv_fill(k ? 0xe04040 : 0xffffff, k ? 0xe04040 : 0xffffff);
    }
}

static void draw_pointer(void)          /* to the next ring, when it can't be seen */
{
    if (me.next >= nrings || me.free)
        return;
    struct v3 v = to_eye(rings[me.next].x, rings[me.next].y, rings[me.next].z);
    int w = cv->w, h = cv->h;
    if (v.z > NEAR) {
        struct sv p = project(v);
        if (p.x > 0 && p.y > 0 && p.x < w * 16 && p.y < h * 16)
            return;
    }
    int a = fatan(v.x, v.y), x = w / 2 + (int)((int64_t)w * 3 / 8 * fsin(a) >> 14), y = h / 2 - (int)((int64_t)h * 3 / 8 * fcos(a) >> 14);
    for (int k = 0; k < 2; k++) {
        int r = k ? 16 * 16 : 20 * 16;
        cv_begin();
        for (int i = 0; i < 3; i++)
            cv_pt(x * 16 + (r * fsin(a + i * 21845) >> 14), y * 16 - (r * fcos(a + i * 21845) >> 14));
        cv_close();
        cv_fill_at(k ? 0xffd850 : 0x202838, k ? 0xffb428 : 0x202838, k ? 255 : 150, 0, 0);
    }
}

static void draw_flight(void)
{
    int w = cv->w, h = cv->h;
    char s[64], t[24];
    if (!me.free) {
        shade(12, 12, 156, 62, 10, 0x101828, 110);
        clock_text(t, sizeof t, (uint32_t)MAX(fl_time(), 0));
        cv_font(kFontSans, 24, bold);
        cv_text(24, 39, t, 0xffffff);
        cv_font(kFontSans, 12, bold);
        ksnprintf(s, sizeof s, "Ring %d of %d", MIN(me.next + 1, nrings), nrings);
        cv_text(24, 61, s, 0xffe080);
        if (prefs.best[fl_world]) {
            clock_text(t, sizeof t, prefs.best[fl_world]);
            ksnprintf(s, sizeof s, "Best %s", t);
            text(24, 92, s, 0xffffff);
        }
    }
    cv_font(kFontSans, 12, bold);
    shade(12, h - 48, 210, 36, 10, 0x101828, 110);
    cv_text(24, h - 25, "Puffs", 0xffffff);
    for (int i = 0; i < 5; i++)
        cv_disc(70 + i * 15, h - 30, 5, i < me.puffs ? 0xffffff : 0x586478, i < me.puffs ? 0xa8d8ff : 0x586478);
    star(154, h - 30, 8, 0xffe040);
    ksnprintf(s, sizeof s, "%d of %d", me.got, FL_STARS);
    cv_text(167, h - 25, s, 0xffffff);
    if (!prefs.nomap)
        draw_map(w - 116, 12);
    ksnprintf(s, sizeof s, "height %d   speed %d", (int)((me.y >> 8) - floor_at(me.x >> 8, me.z >> 8)) / 256, me.speed / 256);
    text(w - 16 - cv_width(s), h - 25, s, 0xffffff);
    draw_pointer();
    if (me.state == FL_READY && !paused) {
        cv_font(kFontSans, 24, bold);
        middle(w / 2, h / 3, me.wait > 100 ? "Ready..." : me.wait > 50 ? "Steady..." : "Go!", 0xffffff);
        cv_font(kFontSans, 12, bold);
        middle(w / 2, h / 3 + 24, prefs.mouse ? "Steer with the mouse.  Click for a puff of wind." : "Steer with the arrows.  Space is a puff of wind.", 0xffffff);
    } else if (word.left > 0) {
        cv_font(kFontSans, 18, bold);
        middle(w / 2, h / 4, word.s, word.c);
    }
    if (paused) {
        shade(0, 0, w, h, 0, 0x101828, 110);
        cv_font(kFontSans, 24, bold);
        middle(w / 2, h / 2, "Paused", 0xffffff);
        cv_font(kFontSans, 12, bold);
        middle(w / 2, h / 2 + 24, "P to go on, Escape to end this flight", 0xffffff);
    }
    if (me.state != FL_FINISHED || done_age < 50)
        return;
    uint32_t got = (uint32_t)MAX(fl_time(), 1);
    int x = w / 2 - 170, y = h / 2 - 116, m = medal(fl_world, got);
    static const char *const won[4] = { "You made it round!", "A bronze medal!", "A silver medal!", "A gold medal!" };
    shade(x, y, 340, 232, 14, 0x101828, 180);
    cv_font(kFontSans, 24, bold);
    cv_centre(w / 2, y + 40, won[m], 0xffffff);
    draw_medal(x + 62, y + 118, 26, m);
    clock_text(t, sizeof t, got);
    cv_text(x + 116, y + 92, t, 0xffe080);
    cv_font(kFontSans, 12, bold);
    cv_text(x + 206, y + 90, record ? "Your best yet!" : "", 0xa0f0b0);
    ksnprintf(s, sizeof s, "%d of %d rings,  %d of %d stars", nrings - me.missed, nrings, me.got, FL_STARS);
    cv_text(x + 116, y + 118, s, 0xffffff);
    if (m < 3) {
        int next = m == 2 ? look->gold : m == 1 ? look->silver : look->bronze;
        clock_text(t, sizeof t, (uint32_t)next * 60);
        ksnprintf(s, sizeof s, "%s at %s", m == 2 ? "Gold" : m == 1 ? "Silver" : "Bronze", t);
        cv_text(x + 116, y + 140, s, 0xc8d0e0);
    }
    cv_centre(w / 2, y + 190, "Return to fly it again", 0xffffff);
    cv_centre(w / 2, y + 210, "Escape for another world", 0xc8d0e0);
}

static void card_at(int i, int *x, int *y, int *w, int *h)
{
    *w = MIN((cv->w - 100) / 4, 190);
    *h = 112;
    *x = cv->w / 2 + (i - 2) * (*w + 12) + 6;
    *y = cv->h - 160;
}
static void draw_title(void)
{
    int w = cv->w;
    cv_name(w / 2, 34);
    cv_font(kFontSans, 12, bold);
    middle(w / 2, cv->h - 10, "\xa9 2026 Indigo Computers", 0xffffff);
    for (int i = 0; i < FL_WORLDS; i++) {
        int x, y, cw, ch;
        card_at(i, &x, &y, &cw, &ch);
        bool on = i == fl_world;
        shade(x, y, cw, ch, 10, on ? 0xffffff : 0x101828, on ? 235 : 130);
        shade(x + 8, y + 8, cw - 16, 26, 6, looks[i].mid, 255);                 /* a strip of its sky and its sea */
        shade(x + 8, y + 24, cw - 16, 12, 4, looks[i].deep, 255);
        cv_disc(x + cw - 26, y + 18, 6, looks[i].disc, looks[i].disc);
        uint32_t ink = on ? 0x1c2438 : 0xffffff;
        cv_font(kFontSans, 14, bold);
        cv_text(x + 12, y + 58, looks[i].name, ink);
        cv_font(kFontSans, 12, 0);
        char s[32], t[16];
        clock_text(t, sizeof t, prefs.best[i] ? prefs.best[i] : (uint32_t)looks[i].bronze * 60);
        ksnprintf(s, sizeof s, prefs.best[i] ? "Best %s" : "Bronze at %s", t);
        cv_text(x + 12, y + 80, s, ink);
        int m = medal(i, prefs.best[i]);
        if (m)
            draw_medal(x + cw - 24, y + 92, 9, m);
    }
    if (age % 90 < 66) {
        cv_font(kFontSans, 14, bold);
        middle(w / 2, cv->h - 28, "Return to fly the course,  J to just fly,  the arrows to choose a world", 0xffffff);
    }
}

static bool fl_chip_draw(void)          /* the triangles fly.h has listed */
{
    _Static_assert(sizeof(struct fl_vert) == sizeof(NF3DVertex) && sizeof(struct fl_batch) == sizeof(NF3DBatch), "the same thing by another name");
    NF3DScene s = { (int16_t)fl_w, (int16_t)fl_h, fl_f, NEAR, 1 << 22, (const NF3DVertex *)(const void *)fl_v, (const NF3DBatch *)(const void *)fl_b, fl_nv, fl_nb };
    return NF3DDraw(&s, fl_px, fl_stride);
}

static void picture(void)
{
    fl_chip = !prefs.nochip && NF3DAvailable();
    fl_draw(cv_px, cv->w, cv->h, cv->w);
    if (title)
        draw_title();
    else
        draw_flight();
}

/* ---- playing ---- */
static void show_off(void)              /* the title page, over a world the machine flies about */
{
    title = true;
    paused = false;
    age = 0;
    word.left = 0;
    cam.nose = false;
    fl_begin(false);
    me.auto_pilot = true;
    me.wait = 0;
}
static void choose(int world)
{
    if (world != fl_world) {
        fl_load(world);
        prefs.world = (uint8_t)world;
        keep();
    }
    show_off();
}
static void fly(bool free)
{
    title = paused = false;
    word.left = 0;
    fl_begin(free);
    me.auto_pilot = false;
    cam.nose = prefs.nose;
    age = 0;
}
static void set_full(bool on)
{
    if (on == full)
        return;
    if (on) {
        app_full_max = FL_MAXW;
        if (!app_go_full()) {
            SysBeep(10);
            return;
        }
        if (app_full.h > FL_MAXH) {     /* a very tall screen: not this one */
            app_end_full();
            SysBeep(10);
            return;
        }
    } else {
        app_end_full();
    }
    full = on;
}

static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }

static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 6u), turn = 0, tilt = 0;
    last = now;
    if (FrontWindow() != (full ? app_fullwin : app_win))
        return;
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37)) {
        turn = (down(k, 0x7c) || down(k, 0x02)) * 256 - (down(k, 0x7b) || down(k, 0x00)) * 256;         /* the arrows, or WASD */
        tilt = (down(k, 0x7e) || down(k, 0x0d)) * 256 - (down(k, 0x7d) || down(k, 0x01)) * 256;
    }
    if (prefs.mouse && !title) {
        Point p;
        Rect r;
        SetPort(full ? app_fullwin : app_win);
        GetMouse(&p);
        GetPortRect(&r);
        int w = r.right - r.left, h = r.bottom - r.top;
        if (!turn)
            turn = MAX(-256, MIN(256, (p.h - w / 2) * 256 / (w / 3)));
        if (!tilt)
            tilt = MAX(-256, MIN(256, (h / 2 - p.v) * 256 / (h / 3)));
    }
    if (prefs.dive)
        tilt = -tilt;
    age += n;
    if (!paused) {
        word.left -= n;
        done_age += n;
        for (int i = 0; i < n; i++) {
            fl_step(turn, tilt);
            fl_follow(1);
        }
        if (title && me.state == FL_FINISHED)
            show_off();
    }
    if (full) {
        cv_use(&app_full);
        picture();
        app_show_full();
    } else {
        app_dirty = true;
    }
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (title) {
        if (ch == 13 || ch == 3 || ch == ' ')
            fly(false);
        else if (ch == 'j' || ch == 'J')
            fly(true);
        else if (ch == 28)
            choose((fl_world + FL_WORLDS - 1) % FL_WORLDS);
        else if (ch == 29)
            choose((fl_world + 1) % FL_WORLDS);
        else if (ch >= '1' && ch < '1' + FL_WORLDS)
            choose(ch - '1');
        else if (ch == 27 && full)
            set_full(false);
    } else if (ch == 27) {
        show_off();
    } else if (ch == 'p' || ch == 'P') {
        paused = me.state != FL_FINISHED && !paused;
    } else if ((ch == 13 || ch == 3) && me.state == FL_FINISHED) {
        fly(false);
    } else if (ch == ' ' && !paused) {
        fl_puff();
    } else if (ch == 'v' || ch == 'V') {
        cam.nose = !cam.nose;
        prefs.nose = cam.nose;
    } else if (ch == 'm' || ch == 'M') {
        prefs.nomap = !prefs.nomap;
    }
    if (ch == 'f' || ch == 'F')
        set_full(!full);
}
static void pressed(int x, int y)       /* on the picture */
{
    if (!title) {
        if (me.state == FL_FINISHED && done_age > 60)
            fly(false);
        else if (!paused)
            fl_puff();
        return;
    }
    for (int i = 0; i < FL_WORLDS; i++) {
        int cx, cy, cw, ch;
        card_at(i, &cx, &cy, &cw, &ch);
        if (x < cx || y < cy || x >= cx + cw || y >= cy + ch)
            continue;
        if (i == fl_world)
            fly(false);
        else
            choose(i);
        return;
    }
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    cv_use(&app_canvas);
    pressed(x, y);
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), w = GetMenuHandle(M_WORLD), o = GetMenuHandle(M_OPTIONS);
    if (title)
        DisableItem(g, I_END);
    else
        EnableItem(g, I_END);
    for (int i = 0; i < FL_WORLDS; i++)
        CheckItem(w, (int16_t)(i + 1), i == fl_world);
    CheckItem(o, O_NOSE, prefs.nose);
    CheckItem(o, O_MAP, !prefs.nomap);
    CheckItem(o, O_MOUSE, prefs.mouse);
    CheckItem(o, O_DIVE, prefs.dive);
    CheckItem(o, O_SOUND, !app_mute);
    CheckItem(o, O_CHIP, !prefs.nochip && NF3DAvailable());
    if (NF3DAvailable())
        EnableItem(o, O_CHIP);
    else
        DisableItem(o, O_CHIP);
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
    if (menu == M_WORLD) {
        choose(item - 1);
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); return;
        case O_NOSE: prefs.nose = !prefs.nose; cam.nose = prefs.nose && !title; break;
        case O_MAP: prefs.nomap = !prefs.nomap; break;
        case O_MOUSE: prefs.mouse = !prefs.mouse; break;
        case O_CHIP: prefs.nochip = !prefs.nochip; break;
        case O_DIVE: prefs.dive = !prefs.dive; break;
        case O_SOUND: app_mute = !app_mute; prefs.mute = app_mute; break;
        }
        keep();
    } else if (menu == M_GAME) {
        switch (item) {
        case I_FLY: fly(false); break;
        case I_FREE: fly(true); break;
        case I_END: show_off(); break;
        case I_HOW:
            if (full)
                break;
            tell("Fly through the gold ring; the next ones show the way. Diving makes speed, climbing spends it. Stars take a second off "
                 "and give you a puff of wind (Space). Specks in the air are warm and lift you. V changes the view, M the map, P waits.");
            break;
        case I_FORGET:
            memset(prefs.best, 0, sizeof prefs.best);
            keep();
            break;
        case I_QUIT: app_quit = true; break;
        }
    }
    app_dirty = true;
}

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
    if (e->what == mouseDown) {
        Rect r;
        SetPort(app_fullwin);
        GetPortRect(&r);
        cv_use(&app_full);
        pressed(e->where.h * app_full.w / MAX(r.right - r.left, 1), e->where.v * app_full.h / MAX(r.bottom - r.top, 1));
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    return true;
}
static void start(void)
{
    if (app_load(NAME_PREFS, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.world >= FL_WORLDS)
        memset(&prefs, 0, sizeof prefs);
    app_mute = prefs.mute;
    prizes();
    fl_load(prefs.world);
    show_off();
}

int main(void)
{
    static struct app a = { .name = "Paper Wings", .creator = FOUR_CC('N', 'f', 'P', 'W'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = picture, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
