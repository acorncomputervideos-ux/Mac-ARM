/*
 * Edwin's Night Out 3D - the same cat, the same magpie, and a town with a
 * front, a back and two sides (original code, design, levels and pictures;
 * docs/NATIVE.md). world.h is what happens, levels.py the town, scene.h how
 * it looks; this is the window, the keys, the band and what is written on top.
 */
#define THIS_GAME TG_NIGHTOUT3D
#include "apps/common/app.h"
#include "apps/common/nameplate.h"
enum { FL_MAXW = 1024, FL_MAXH = 768 };
#include "apps/nightout3d/scene.h"

#define NAME "Edwin's Night Out 3D"
#define MAGIC 0x4e334431u
enum { W = 800, H = 520, LEVELS = 10 };
enum { M_GAME = 129, M_EDIT, M_OPTIONS };
enum { I_TITLE = 1, I_MAP, I_AGAIN, I_PAUSE = 5, I_HOW, I_FORGET, I_QUIT = 9 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND, O_HAT = 6, O_CHIP = 8 };
enum { S_TITLE, S_MAP, S_CARD, S_PLAY, S_TALLY, S_OVER, S_END };
enum { SO_JUMP = 200, SO_LAND, SO_FISH, SO_BELL, SO_MILK, SO_CATNIP, SO_HURT, SO_SPLASH, SO_SPRING, SO_POUNCE, SO_BONK, SO_LAMP, SO_COO, SO_BARK, SO_HOME, SO_CRACK, SO_CAW, SO_SWOOP, SO_PICK };
enum { MU_NONE, MU_TITLE, MU_ROOFS, MU_BIRD = 7 };

static struct { uint32_t magic; uint8_t at, no_music, no_sound, hat, nochip, pad[3]; struct { uint8_t done, bells; int16_t fish; int32_t time; } best[LEVELS]; } prefs;
static struct { int screen, age, level, pick, time, shown; bool paused, record; } N;
static struct level L;
static struct world w;
static const uint8_t *data;
static uint32_t data_len;
static const char *names[LEVELS][2];
static bool full, ready;
static struct { char s[48]; int left; } word;

static void prizes(void)               /* the trophies, by what has been done so far */
{
    int done = 0, all = 0;
    for (int i = 0; i < LEVELS; i++) {
        bool three = (prefs.best[i].bells & 7) == 7;
        done += prefs.best[i].done != 0, all += three;
        trophy_if(three, 1);
    }
    trophy_if(done > 0, 0), trophy_if(done >= 5, 2), trophy_if(done == LEVELS, 3), trophy_if(all == LEVELS, 4);
}
static void keep(void) { prizes(), app_save(NAME, &prefs, sizeof prefs); }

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
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = N.paused ? 30 : 80;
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

/* ---- the levels ---- */
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static bool levels_open(void)
{
    if (data_len < 4 + 8 * LEVELS || w16(data) != LEVELS)
        return false;
    const char *s = (const char *)data + 4 + 8 * LEVELS, *end = (const char *)data + data_len;
    for (int i = 0; i < LEVELS * 2; i++) {
        names[i / 2][i & 1] = s;
        while (s < end && *s) s++;
        if (s++ >= end) return false;
    }
    return true;
}
static void level_get(int i)
{
    uint32_t at = r32(data + 4 + 8 * i), len = r32(data + 8 + 8 * i);
    if (at > data_len || len > data_len - at || !level_read(&L, data + at, len)) {
        ready = false;
        return;
    }
    N.level = i;
    scene_load(&L);
    world_start(&L, &w);
    cam_start(&L, &w);
}
static bool may_play(int i) { return i >= 0 && i < LEVELS && (!i || prefs.best[i - 1].done || prefs.best[i].done); }
static void go(int screen) { N.screen = screen, N.age = 0, N.paused = false, word.left = 0; }
static void settle(void)                /* on his feet, with nothing happening */
{
    static const struct in still;
    for (int i = 0; i < 30; i++)
        world_step(&L, &w, &still);
    w.at = 0, w.bird = 2;
    cam_start(&L, &w);
}
static void to_title(void)
{
    level_get(0), settle();
    go(S_TITLE);
    wanted = MU_TITLE;
}
static void show_level(int i)           /* behind the list */
{
    N.pick = i;
    level_get(i), settle();
}
static void to_map(void)
{
    go(S_MAP);
    show_level(may_play(prefs.at) ? prefs.at : 0);
    wanted = MU_TITLE;
}
static void begin(int i)
{
    if (!may_play(i))
        return;
    level_get(i);
    N.time = 0, prefs.at = (uint8_t)i;
    go(S_CARD);
    wanted = i == LEVELS - 1 ? MU_BIRD : MU_ROOFS + L.zone;
}

/* ---- what is heard, and seen, about a step ---- */
static void say(const char *s) { ksnprintf(word.s, sizeof word.s, "%s", s), word.left = 110; }
static void hear(uint32_t e)
{
    static const struct { uint32_t e; int s; } of[] = { { E_JUMP, SO_JUMP }, { E_LAND, SO_LAND }, { E_FISH, SO_FISH }, { E_BELL, SO_BELL }, { E_MILK, SO_MILK }, { E_CATNIP, SO_CATNIP }, { E_HURT, SO_HURT },
        { E_SPLASH, SO_SPLASH }, { E_FALL, SO_HURT }, { E_SPRING, SO_SPRING }, { E_POUNCE, SO_POUNCE }, { E_BONK, SO_BONK }, { E_CLIMB, SO_LAND }, { E_COO, SO_COO }, { E_BARK, SO_BARK }, { E_HOME, SO_HOME },
        { E_CRACK, SO_CRACK }, { E_CAW, SO_CAW }, { E_SWOOP, SO_SWOOP } };
    for (int i = 0; i < (int)ARRAY_SIZE(of); i++)
        if (e & of[i].e)
            app_sound(of[i].s);
    int32_t x = w.x >> 4, y = w.y >> 4, z = w.z >> 4;
    if (e & (E_LAND | E_JUMP)) burst(x, y + 40, z, 5, 22, L.zone == 3 ? 0xffffff : 0xd0c4d8, 34, 1, 14);
    if (e & E_FISH) burst(x, y + 300, z, 5, 26, 0xffd060, 22, 1, 20);
    if (e & (E_BELL | E_MILK | E_CATNIP)) burst(x, y + 300, z, 22, 44, 0xfff0a0, 26, 1, 34);
    if (e & E_POUNCE) burst(x, y + 150, z, 6, 18, 0xffffff, 26, 0, 14);
    if (e & E_BONK) burst(x, y + 100, z, 14, 50, 0xffe070, 34, 3, 26);
    if (e & E_COO) burst(x, y + 200, z, 16, 40, 0xc0c4d8, 28, 1, 40), say("Three fish for frightening a pigeon");
    if (e & E_CRACK) burst(x, y - 20, z, 10, 20, 0xb87464, 36, 3, 24);
    if (e & E_SPLASH) burst(x, y + 100, z, 30, 80, 0xb0e0e8, 40, 4, 40);
    if (e & E_BELL && !w.done) {
        static const char *const n[4] = { "", "One bell!", "Two bells!", "All three bells!" };
        say(n[(w.bells & 1) + (w.bells >> 1 & 1) + (w.bells >> 2 & 1)]);
    }
    if (e & E_MILK) say("Milk! A life back");
    if (e & E_CATNIP) say("CATNIP!");
}
static void finish(void)
{
    N.record = !prefs.best[N.level].time || N.time < prefs.best[N.level].time;
    if (N.record) prefs.best[N.level].time = N.time;
    prefs.best[N.level].done = 1, prefs.best[N.level].bells |= w.bells;
    prefs.best[N.level].fish = MAX(prefs.best[N.level].fish, w.fish);
    prefs.at = (uint8_t)MIN(N.level + 1, LEVELS - 1);
    keep();
    N.shown = 0;
    go(S_TALLY);
}

/* ---- a sixtieth of a second ---- */
struct held { int x, y, turn, keys; };
static void step_once(const struct held *k, int press, bool new_x, bool new_y)
{
    bool yes = press & (IN_JUMP | IN_POUNCE);
    N.age++;
    if (word.left) word.left--;
    switch (N.screen) {
    case S_TITLE:
        w.time++, cam.age++, cam.how = CAT_SIT, cam.yaw = (cam.yaw + 50) & 65535, cam.dist = U(8);
        if (yes && N.age > 10) to_map(), app_sound(SO_BELL);
        break;
    case S_MAP:
        w.time++, cam.age++, cam.how = CAT_SIT, cam.yaw = (cam.yaw + 90) & 65535, cam.dist = U(15);
        if (new_y || new_x) {
            int to = N.pick + (new_y ? -k->y : k->x * 5);
            if (may_play(to)) show_level(to), app_sound(SO_PICK);
        } else if (yes && N.age > 10) {
            begin(N.pick);
        }
        break;
    case S_CARD:
        w.time++, cam.age++;
        if (N.age > 170 || (yes && N.age > 20)) go(S_PLAY);
        break;
    case S_PLAY: {
        if (N.paused) break;
        struct in in = { 0, 0, k->keys };
        if (k->x || k->y) in.go = 256, in.ang = (cam.yaw + fatan(k->x, k->y)) & 65535;
        world_step(&L, &w, &in);
        cam_step(&L, &w, k->turn, in.go);
        hear(w.events);
        N.time += !w.done;
        if (w.over) go(S_OVER), wanted = MU_NONE;
        else if (w.done && ++w.done > 150) finish();
        if (w.done) cam.yaw = (cam.yaw + 120) & 65535;
        break;
    }
    case S_TALLY:
        w.time++, cam.age++, cam.how = CAT_SIT, cam.yaw = (cam.yaw + 90) & 65535;
        if (N.age % 3 == 0 && N.shown < w.fish) N.shown++, app_sound(SO_FISH);
        if (yes && N.age > 30) {
            if (N.level == LEVELS - 1) go(S_END), wanted = MU_TITLE;
            else to_map();
        }
        break;
    case S_OVER:
        w.time++, cam.age++;
        if (yes && N.age > 40) begin(N.level);
        break;
    case S_END:
        w.time++, cam.age++, cam.how = CAT_SIT, cam.yaw = (cam.yaw + 50) & 65535, cam.dist = U(7);
        if (yes && N.age > 100) to_title();
        break;
    }
}
static void escape(void)
{
    if (N.screen == S_PLAY && !N.paused) N.paused = true;
    else if (N.screen == S_TITLE) return;
    else if (N.screen == S_MAP || N.screen == S_END) to_title();
    else to_map();
}

/* ---- what is written on top ---- */
static void panel(int x, int y, int pw, int ph, int alpha)
{
    cv_begin(), cv_round(x * 16, y * 16, pw * 16, ph * 16, 12 * 16), cv_fill_at(0x1c1848, 0x0c0a28, alpha, 0, 0);
}
static void text(int x, int y, const char *s, uint32_t c) { cv_text(x + 1, y + 2, s, 0x100c28), cv_text(x, y, s, c); }
static void middle(int x, int y, const char *s, uint32_t c) { text(x - cv_width(s) / 2, y, s, c); }
static void clock_text(char *s, size_t n, int t) { ksnprintf(s, n, "%d:%02d.%d", t / 3600, t / 60 % 60, t % 60 / 6); }
static void bell_at(int x, int y, int r, bool have)
{
    uint32_t a = have ? 0xffe880 : 0x4c4878, b = have ? 0xe8a428 : 0x38345c;
    cv_disc(x, y + r, r / 3, b, b);
    cv_begin();
    cv_pt((x - r) * 16, (y + r * 3 / 4) * 16), cv_curve((x - r * 2 / 3) * 16, y * 16, (x - r) * 16, (y - r) * 16, x * 16, (y - r) * 16), cv_curve((x + r) * 16, (y - r) * 16, (x + r * 2 / 3) * 16, y * 16, (x + r) * 16, (y + r * 3 / 4) * 16);
    cv_close(), cv_fill(a, b);
}
static void fish_at(int x, int y, int r)
{
    cv_begin(), cv_pt((x - r / 2) * 16, y * 16), cv_pt((x - r * 3 / 2) * 16, (y - r * 2 / 3) * 16), cv_pt((x - r * 3 / 2) * 16, (y + r * 2 / 3) * 16), cv_close(), cv_fill(0xff9830, 0xf07820);
    cv_begin(), cv_ellipse(x * 16, y * 16, r * 16, r * 10), cv_fill(0xffc850, 0xff9830);
    cv_disc(x + r / 2, y - r / 6, MAX(r / 6, 1), 0x201830, 0x201830);
}
static void face_at(int x, int y, int r)        /* him, for his lives */
{
    for (int e = -1; e <= 1; e += 2)
        cv_begin(), cv_pt((x + e * r) * 16, y * 16), cv_pt((x + e * r * 9 / 10) * 16, (y - r * 4 / 3) * 16), cv_pt((x + e * r / 8) * 16, (y - r * 3 / 4) * 16), cv_close(), cv_fill(0x343048, 0x343048);
    cv_disc(x, y, r, 0x4c4864, 0x282438);
    for (int e = -1; e <= 1; e += 2)
        cv_disc(x + e * r * 2 / 5, y - r / 8, MAX(r / 4, 2), 0xffe44c, 0xffd030), cv_disc(x + e * r * 2 / 5, y - r / 8, MAX(r / 9, 1), 0x101018, 0x101018);
}
static void draw_play(void)
{
    char s[48];
    int cw = cv->w, ch = cv->h;
    panel(12, 12, 86, 40, 150), face_at(36, 34, 13);
    cv_font(kFontSans, 18, bold);
    ksnprintf(s, sizeof s, "%d", w.lives), cv_text(60, 39, s, w.lives < 3 && N.age / 15 % 2 ? 0xff8080 : 0xffffff);
    ksnprintf(s, sizeof s, "%d", w.fish);
    int fw = cv_width(s) + 58;
    panel(cw - 12 - fw, 12, fw, 40, 150), fish_at(cw - fw + 12, 32, 13), cv_text(cw - 20 - cv_width(s), 39, s, 0xffffff);
    panel(cw / 2 - 62, 12, 124, 40, 150);
    for (int i = 0; i < 3; i++) bell_at(cw / 2 - 36 + i * 36, 30, 12, w.bells >> i & 1);
    if (w.mad) {
        panel(cw / 2 - 82, ch - 40, 164, 18, 150);
        cv_box(cw / 2 - 78, ch - 36, MAX(156 * w.mad / 480, 10), 10, 5, 0xa0ff9c, 0x40c060);
    }
    if (word.left && !N.paused) cv_font(kFontSans, 24, bold), middle(cw / 2, 96, word.s, 0xfff0a0);
    if (N.level == 0 && N.time < 1500 && !N.paused) {
        cv_font(kFontSans, 14, bold);
        static const char *const how[4] = { "The arrows run, whichever way you like", "Space jumps. Hold it to go higher", "X pounces, in the air as well", "Q and E look round him" };
        middle(cw / 2, ch - 26, how[N.time / 375], 0xffffff);
    } else if (N.level == LEVELS - 1 && w.at >= L.npath - 1 && !w.done && !word.left) {
        cv_font(kFontSans, 14, bold);
        middle(cw / 2, ch - 26, "Wait until he swoops and gets his beak stuck. Then jump on him.", 0xffffff);
    }
    if (N.paused) {
        panel(cw / 2 - 200, ch / 2 - 90, 400, 180, 215);
        cv_font(kFontSans, 24, bold), cv_centre(cw / 2, ch / 2 - 48, "Washing his ears", 0xffffff);
        cv_font(kFontSans, 12, bold);
        cv_centre(cw / 2, ch / 2 - 14, "Arrows or WASD run      Space jumps", 0xd8d4f0), cv_centre(cw / 2, ch / 2 + 8, "X or Shift pounces      Q and E look round", 0xd8d4f0);
        cv_centre(cw / 2, ch / 2 + 30, "Run at a ledge or at ivy to climb it", 0xd8d4f0), cv_centre(cw / 2, ch / 2 + 64, "Space to go on,  Escape to leave", 0xfff0a0);
    }
}
static void row_at(int i, int *x, int *y, int *rw, int *rh) { *rh = MIN((cv->h - 120) / LEVELS, 44), *rw = MIN(cv->w - 60, 430), *x = 30, *y = 80 + i * *rh; }
static void draw_map(void)
{
    char s[64], t[16];
    cv_font(kFontSans, 24, bold), text(34, 52, "Where to?", 0xffffff);
    for (int i = 0; i < LEVELS; i++) {
        int x, y, rw, rh;
        row_at(i, &x, &y, &rw, &rh);
        bool on = i == N.pick, may = may_play(i);
        cv_begin(), cv_round(x * 16, y * 16, rw * 16, (rh - 4) * 16, 8 * 16), cv_fill_at(on ? 0xffe890 : 0x241e58, on ? 0xffc040 : 0x14103c, on ? 245 : 185, 0, 0);
        uint32_t ink = on ? 0x201840 : may ? 0xffffff : 0x8480a8;
        cv_font(kFontSans, 14, bold);
        ksnprintf(s, sizeof s, "%d", i + 1), cv_centre(x + 22, y + rh / 2 + 3, s, ink);
        cv_text(x + 44, y + rh / 2 + 3, may ? names[i][0] : "The magpie went that way", ink);
        if (may) for (int b = 0; b < 3; b++) bell_at(x + rw - 128 + b * 20, y + rh / 2 - 3, 7, prefs.best[i].bells >> b & 1);
        if (prefs.best[i].time) {
            clock_text(t, sizeof t, prefs.best[i].time);
            cv_font(kFontSans, 12, 0), cv_text(x + rw - 14 - cv_width(t), y + rh / 2 + 3, t, ink);
        }
    }
    cv_font(kFontSans, 12, bold), text(34, cv->h - 18, "The arrows choose,  Space goes,  Escape goes back", 0xffffff);
}
static void draw_tally(void)
{
    char s[64], t[16];
    int cw = cv->w, x = cw / 2, y = MAX(cv->h / 2 - 120, 20);
    panel(x - 190, y, 380, 230, 215);
    cv_font(kFontSans, 24, bold), cv_centre(x, y + 44, N.level == LEVELS - 1 ? "Got him!" : "Home, for now", 0xfff0a0);
    for (int i = 0; i < 3; i++) bell_at(x - 60 + i * 60, y + 86, 20, w.bells >> i & 1 && N.age > 20 + i * 14);
    cv_font(kFontSans, 18, bold);
    fish_at(x - 60, y + 142, 13);
    ksnprintf(s, sizeof s, "%d fish", N.shown), cv_text(x - 34, y + 148, s, 0xffffff);
    clock_text(t, sizeof t, N.time);
    ksnprintf(s, sizeof s, N.record ? "%s   Your best yet!" : "%s", t), cv_centre(x, y + 180, s, N.record ? 0xa0f0b0 : 0xffffff);
    cv_font(kFontSans, 12, bold), cv_centre(x, y + 212, "Space to go on", 0xd8d4f0);
}

static bool fl_chip_draw(void)          /* the triangles solid.h has listed */
{
    _Static_assert(sizeof(struct fl_vert) == sizeof(NF3DVertex) && sizeof(struct fl_batch) == sizeof(NF3DBatch), "the same thing by another name");
    NF3DScene s = { (int16_t)fl_w, (int16_t)fl_h, fl_f, NEAR, 1 << 22, (const NF3DVertex *)(const void *)fl_v, (const NF3DBatch *)(const void *)fl_b, fl_nv, fl_nb };
    return NF3DDraw(&s, fl_px, fl_stride);
}
static void picture(void)
{
    if (!ready) {
        cv_rect(0, 0, cv->w, cv->h, 0x140f30);
        return;
    }
    fl_chip = !prefs.nochip && NF3DAvailable();
    scene_draw(&L, &w, cv_px, cv->w, cv->h, cv->w);
    int cw = cv->w, ch = cv->h;
    switch (N.screen) {
    case S_TITLE:
        cv_name(cw / 2, 22);
        cv_font(kFontSans, 12, bold), middle(cw / 2, ch - 14, "\xa9 2026 Indigo Computers", 0xffffff);
        cv_font(kFontSans, 18, bold);
        if (N.age / 40 % 3) middle(cw / 2, ch - 40, "Press Space", 0xffffff);
        break;
    case S_MAP: draw_map(); break;
    case S_CARD:
        panel(cw / 2 - 260, ch / 3 - 60, 520, 120, 205);
        cv_font(kFontSans, 24, bold), cv_centre(cw / 2, ch / 3 - 8, names[N.level][0], 0xfff0a0);
        cv_font(kFontSans, 14, 0), cv_centre(cw / 2, ch / 3 + 28, names[N.level][1], 0xffffff);
        break;
    case S_PLAY: draw_play(); break;
    case S_TALLY: draw_tally(); break;
    case S_OVER:
        panel(cw / 2 - 210, ch / 3 - 50, 420, 120, 215);
        cv_font(kFontSans, 24, bold), cv_centre(cw / 2, ch / 3, "That was all nine", 0xffffff);
        cv_font(kFontSans, 14, bold), cv_centre(cw / 2, ch / 3 + 36, "Space to have nine more", 0xfff0a0);
        break;
    case S_END:
        panel(cw / 2 - 270, 40, 540, 104, 205);
        cv_font(kFontSans, 24, bold), cv_centre(cw / 2, 82, "Edwin has his bell back", 0xfff0a0);
        cv_font(kFontSans, 14, 0), cv_centre(cw / 2, 116, "He will tell nobody where he has been. He will be asleep by nine.", 0xffffff);
        cv_font(kFontSans, 24, bold), middle(cw / 2, ch - 40, "The End", 0xffffff);
        break;
    }
}

/* ---- the window, whole or not ---- */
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
static int tapped;                      /* pressed and let go again between two looks */
static void see_hat(void)
{
    /* from the first of December to Twelfth Night, as the desktop has it */
    uint32_t days = NFClockNow() / 86400, year = 1904;
    while (days >= (year % 4 ? 365u : 366u))
        days -= year++ % 4 ? 365 : 366;
    uint32_t dec = year % 4 ? 334 : 335;
    santa = prefs.hat == 1 || (!prefs.hat && year >= 2020 && (days >= dec || days < 6));
}
static void tick(void)
{
    static uint32_t last;
    static struct held was;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
    last = now;
    if (!ready)
        return;
    band_tick();
    if (FrontWindow() != (full ? app_fullwin : app_win)) {
        if (N.screen == S_PLAY && !N.paused)
            N.paused = true, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    struct held h = { 0, 0, 0, 0 };
    if (!down(k, 0x37)) {
        h.x = (down(k, 0x7c) || down(k, 0x02)) - (down(k, 0x7b) || down(k, 0x00));              /* the arrows, or WASD */
        h.y = (down(k, 0x7e) || down(k, 0x0d)) - (down(k, 0x7d) || down(k, 0x01));
        h.turn = down(k, 0x0e) - down(k, 0x0c);                                                 /* E and Q */
        h.keys = (down(k, 0x31) || down(k, 0x06) || down(k, 0x24)) * IN_JUMP | (down(k, 0x07) || down(k, 0x38) || down(k, 0x3c)) * IN_POUNCE;
    }
    for (int i = 0; i < n && ready; i++) {
        struct held now_h = h;
        now_h.keys |= tapped, tapped = 0;
        step_once(&now_h, now_h.keys & ~was.keys, h.x && h.x != was.x, h.y && h.y != was.y);
        was = now_h;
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
    (void)mods;
    KeyMap k;
    GetKeys(k);
    if (ch == 27) {
        if (N.screen == S_TITLE && full) set_full(false);
        else if (ready) escape();
    } else if ((ch == 'p' || ch == 'P') && N.screen == S_PLAY) {
        N.paused = !N.paused;
    } else if (ch == 'f' || ch == 'F') {
        set_full(!full);
    } else if ((ch == ' ' || ch == 13 || ch == 'z' || ch == 'Z') && !down(k, vk)) {
        tapped |= IN_JUMP;
    } else if ((ch == 'x' || ch == 'X') && !down(k, vk)) {
        tapped |= IN_POUNCE;
    }
    if (N.paused && N.screen == S_PLAY && ch == ' ')
        N.paused = false;
    app_dirty = true;
}
static void pressed(int x, int y)
{
    if (N.screen != S_MAP) {
        tapped |= IN_JUMP;
        return;
    }
    for (int i = 0; i < LEVELS; i++) {
        int rx, ry, rw, rh;
        row_at(i, &rx, &ry, &rw, &rh);
        if (x < rx || y < ry || x >= rx + rw || y >= ry + rh - 4 || !may_play(i))
            continue;
        if (i == N.pick) begin(i);
        else show_level(i), app_sound(SO_PICK);
        return;
    }
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    cv_use(&app_canvas);
    if (ready) pressed(x, y);
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (N.screen == S_PLAY) EnableItem(g, I_AGAIN), EnableItem(g, I_PAUSE);
    else DisableItem(g, I_AGAIN), DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, N.paused);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !app_mute), CheckItem(o, O_HAT, santa);
    CheckItem(o, O_CHIP, !prefs.nochip && NF3DAvailable());
    if (NF3DAvailable()) EnableItem(o, O_CHIP);
    else DisableItem(o, O_CHIP);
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
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_MAP: to_map(); break;
        case I_AGAIN: begin(N.level); break;
        case I_PAUSE: N.paused = !N.paused; break;
        case I_HOW:
            tell("The arrows (or W, A, S, D) run. Space jumps: hold it to go higher. X pounces, even in the air. Run at a ledge or at ivy to climb it. "
                 "Q and E look round. P waits, F fills the screen. Follow the magpie!");
            break;
        case I_FORGET:
            memset(prefs.best, 0, sizeof prefs.best);
            prefs.at = 0;
            keep();
            to_title();
            break;
        }
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: app_mute = !app_mute, prefs.no_sound = app_mute; break;
        case O_HAT: prefs.hat = santa ? 2 : 1, see_hat(); break;
        case O_CHIP: prefs.nochip = !prefs.nochip; break;
        }
        keep();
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
        if (ready) pressed(e->where.h * app_full.w / MAX(r.right - r.left, 1), e->where.v * app_full.h / MAX(r.bottom - r.top, 1));
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    if (player)
        SndDisposeChannel(player, true);
    return true;
}
static void start(void)
{
    if (app_load(NAME, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != MAGIC || prefs.at >= LEVELS)
        memset(&prefs, 0, sizeof prefs), prefs.magic = MAGIC;
    app_mute = prefs.no_sound;
    see_hat();
    Handle h = GetResource(FOUR_CC('N', 'f', '3', 'l'), 128);
    if (h) {
        HLock(h);
        data_len = (uint32_t)GetHandleSize(h);
        data = Gn(rd32(h), data_len);
        ready = levels_open();
    }
    if (ready)
        to_title();
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'E', '3'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = picture, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
