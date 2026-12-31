#pragma once
/*
 * VECTOR: Beyond the Grid - the game round the rules (original): the title,
 * the story, the map, the edges of the screen, and what is kept. The program
 * (vector.c), the test and the film all go through game_step and game_draw.
 */
#include "apps/vector/art.gen.h"
#include "apps/common/small.h"
#include "apps/vector/world.h"
#include "apps/vector/scene.h"
#include "apps/vector/words.h"

enum { K_L = 1, K_R = 2, K_U = 4, K_D = 8, K_JUMP = 16, K_SPIN = 32, K_DASH = 64, K_POUND = 128, K_PULSE = 256, K_CL = 512, K_CR = 1024, K_PAUSE = 2048, K_BACK = 4096, K_OK = 8192 };
enum { LEVELS = 20, SLOTS = 3, MAGIC = 0x56454331 };
struct slot { uint8_t used, skills, ending, seen, done[LEVELS], shards[LEVELS], medal[LEVELS]; uint16_t crys[LEVELS]; uint32_t best[LEVELS], trial[LEVELS], played; };  /* done: 0, or a rank from 1 (C) to 4 (S) */
static struct { uint32_t magic; uint8_t no_music, no_sound, big, gold, still, back, quiet, last; struct slot s[SLOTS]; } prefs;           /* still: the eye does not turn by itself; back: Q and E the other way; quiet: no hints */
static bool dirty;                              /* there is something to keep */

/* sounds and tunes, for whoever is listening */
enum { SND_JUMP = 200, SND_DOUBLE, SND_LAND, SND_STEP, SND_SPIN, SND_DASH, SND_POUND, SND_PULSE, SND_CRYSTAL, SND_CELL, SND_SHARD, SND_SKILL, SND_CHECK, SND_EXIT, SND_HURT, SND_FALL, SND_SPRING, SND_BONK, SND_CLANG, SND_BREAK, SND_SWITCH,
       SND_OPEN, SND_WRONG, SND_CRACK, SND_SPLASH, SND_SWIM, SND_SHOT, SND_ROAR, SND_BOSS, SND_BOOM, SND_GRAV, SND_TICK, SND_YES, SND_NO, SND_CHIRP, SND_SAD, SND_NULL, SND_COUNT, SND_RANK, SND_LAST };
enum { TUNE_NONE, TUNE_TITLE, TUNE_W1, TUNE_W2, TUNE_W3, TUNE_W4, TUNE_BOSS, TUNE_NULL, TUNE_END, TUNE_QUIET, TUNES };
static void play_sound(int id);
static void play_music(int id);

enum { U_LOGO, U_TITLE, U_MENU, U_SLOTS, U_MAP, U_LEVELS, U_BRIEF, U_PLAY, U_DONE, U_STORY, U_CHOOSE, U_ENDING, U_CREDITS, U_LIBRARY, U_BONUS, U_FACES, U_TUNES, U_OPTIONS, U_DEMO };
static struct {
    int screen, t, sel, wipe, to, arg, was;     /* wipe: how far the lids are shut, up to LIDS and back */
    int world, lv, slot, trial, paused, pick, next, before;     /* next: where to go after a story */
    int shot, letters, say, say_n, quiet, got, gott, bossbar, fresh, ending;
    const struct shot *story;
    const char *line;
    int crys, rank, medal, steps, record, page;
    uint32_t ticks;
} ui;
enum { LIDS = 16 };
static struct level lvl;
static struct world wld;
static const uint8_t *levels_data, *demo_data;
static uint32_t levels_len, demo_len;
static struct slot *me(void) { return &prefs.s[ui.slot]; }

/* ---- the file of levels ---- */
static bool levels_open(const uint8_t *p, uint32_t n)
{
    if (n < 4 + 8 * LEVELS || w16(p) != LEVELS) return false;
    levels_data = p, levels_len = n;
    for (int i = 0; i < LEVELS; i++) {
        uint32_t off = sm32(p + 4 + 8 * i), len = sm32(p + 8 + 8 * i);
        if (off > n || len > n - off || !level_read(&lvl, p + off, len)) return false;
    }
    return true;
}
static const char *words_of(int lv, int k)      /* 0 its name, 1 what the Null says, 2.. the records */
{
    const char *s = (const char *)levels_data + 4 + 8 * LEVELS;
    for (int i = (lv - 1) * 5 + k; i > 0; i--) while (*s++) { }
    return s;
}
static void level_get(int lv)
{
    const uint8_t *e = levels_data + 4 + 8 * (lv - 1);
    level_read(&lvl, levels_data + sm32(e), sm32(e + 4));
    __builtin_memset(bits, 0, sizeof bits);
}
static bool secret(int lv) { return lv % 5 == 0; }
static bool bossy(int lv) { return lv % 5 == 4; }
static int bits_in(int v) { int n = 0; while (v) n += v & 1, v >>= 1; return n; }
static int crys_in(int lv) { static int16_t n[LEVELS + 1]; if (!n[lv]) { static struct level q; const uint8_t *e = levels_data + 4 + 8 * (lv - 1); level_read(&q, levels_data + sm32(e), sm32(e + 4)); n[lv] = (int16_t)q.ncrys; } return n[lv]; }
static int crys_all(void) { int n = 0; for (int i = 0; i < LEVELS; i++) n += me()->crys[i]; return n; }
static int crys_most(void) { int n = 0; for (int i = 1; i <= LEVELS; i++) n += crys_in(i); return n; }
static int shards_in(int world) { int n = 0; for (int i = 0; i < 5; i++) n += bits_in(me()->shards[world * 5 + i]); return n; }
static int shards_all(void) { return shards_in(0) + shards_in(1) + shards_in(2) + shards_in(3); }
static bool world_open(int w) { return !w || me()->done[w * 5 - 2]; }
static bool level_open(int lv)
{
    int w = (lv - 1) / 5, k = (lv - 1) % 5;
    return world_open(w) && (secret(lv) ? shards_in(w) == 9 : !k || me()->done[lv - 2]);
}
static int upgrades(void) { int n = crys_all(); return (n >= 100) * A_CELL5 | (n >= 250) * A_MAGNET | (n >= 450) * A_WIDE | (n >= 700) * A_CELL6; }
static bool bonus_open(void) { return me()->ending != 0; }
static bool everything(void)
{
    if (crys_all() < crys_most() || shards_all() < 36) return false;
    for (int i = 0; i < LEVELS; i++) if (!me()->done[i]) return false;
    return true;
}

/* ---- getting about ---- */
static void enter(int screen, int arg);
static void shot_start(void);
static void go_to(int screen, int arg)
{
    if (ui.wipe) return;
    ui.wipe = 1, ui.to = screen, ui.arg = arg;
}
static void say(const char *s) { ui.say_n = 1, ui.line = s, ui.say = 0, ui.quiet = 1500, play_sound(SND_NULL); }
#define ONE_OF(a) (a)[fl_rand((int)ARRAY_SIZE(a))]
static void look_from(V at, int yaw, int32_t dist, int32_t high, int32_t aim)
{
    cam.yaw = yaw & 65535;
    cam.x = at.x - (int32_t)((int64_t)dist * fsin(yaw) >> 14), cam.z = at.z - (int32_t)((int64_t)dist * fcos(yaw) >> 14), cam.y = at.y + high;
    cam.tx = at.x, cam.ty = at.y, cam.tz = at.z;
    cam.pitch = turn_to(0, fatan(aim - high, dist));
}
static V middle(int n, int of) { const struct box *b = &lvl.box[lvl.path[(lvl.npath - 1) * n / of]]; return VV(b->x >> 4, b->top >> 4, b->z >> 4); }
static void scene_load(int lv)
{
    level_get(lv), world_start(&lvl, &wld, 0);
    him.away = false, him.act = him.dim = him.moodt = him.lean = him.squash = 0, him.lx = him.ly = 0, him.idle = 0;
    him.big = prefs.big && bonus_open(), him.gold = prefs.gold && bonus_open();
    guest.on = guest.only = false, cam.set = false, cam.shake = 0, ui.say_n = 0;
}
static void tune_for(int lv) { play_music(lv == 19 ? TUNE_NULL : bossy(lv) ? TUNE_BOSS : TUNE_W1 + (lv - 1) / 5); }
static void tell_story(const struct shot *s, int next, int arg) { ui.story = s, ui.next = next, ui.before = arg, go_to(U_STORY, 0); }
static void stage(int kind)                     /* somewhere to be looked at */
{
    static const uint8_t zone_of[16] = { 0, 0, 0, 1, 1, 1, 0, 2, 0, 0, 1, 0, 1, 2, 3 };
    int zone = kind ? zone_of[kind] : 0;
    struct level *l = &lvl;
    __builtin_memset(l, 0, sizeof *l);
    l->zone = zone, l->nbox = 2, l->npath = 2, l->path[1] = 1, l->nfoe = kind != 0, l->boss = kind >= C_HARVESTER ? 0 : -1, l->floor = -40 * P, l->par = 1;
    l->box[0] = (struct box){ .z = -30 * P, .hx = 3 * P, .hz = 3 * P, .top = 0, .bot = -P, .flags = F_SHOW, .chan = -1 };
    l->box[1] = (struct box){ .hx = (kind >= C_HARVESTER ? 9 : 4) * P, .hz = (kind >= C_HARVESTER ? 9 : 4) * P, .top = 0, .bot = -P * 3 / 2, .flags = F_ROUND, .style = zone == 0 ? 1 : zone == 1 ? 9 : zone == 2 ? 18 : 24, .chan = -1 };
    l->foe[0] = (struct foedef){ .kind = (int16_t)(kind ? kind : 1), .c = 300, .a = P };
    if (!kind) l->nfoe = 0;
    world_start(l, &wld, 0);
    him.away = kind != 0, guest.on = false, wld.ground = 1, wld.on = 1, him.idle = 0, him.act = 0, him.dim = 0;
}
static void enter(int screen, int arg)
{
    ui.was = ui.screen, ui.screen = screen, ui.t = 0, ui.paused = 0, ui.page = 0;
    switch (screen) {
    case U_LOGO: play_music(TUNE_NONE); break;
    case U_TITLE: scene_load(2), wld.ground = 1, play_music(TUNE_TITLE); break;
    case U_MENU: if (ui.was != U_TITLE) scene_load(2), wld.ground = 1; ui.sel = arg, play_music(TUNE_TITLE); break;
    case U_SLOTS: ui.sel = ui.slot, ui.pick = 0; break;
    case U_MAP: ui.world = arg, ui.pick = 0, scene_load(ui.world * 5 + 1), him.away = true, play_music(TUNE_W1 + ui.world); break;
    case U_LEVELS: ui.lv = arg, ui.world = (arg - 1) / 5, ui.sel = (arg - 1) % 5, scene_load(level_open(arg) ? arg : ui.world * 5 + 1), him.away = true, play_music(TUNE_W1 + ui.world); break;
    case U_BRIEF: ui.lv = arg, ui.letters = 0, scene_load(arg), him.away = true, play_music(TUNE_QUIET); break;
    case U_DEMO: case U_PLAY:
        scene_load(ui.lv), cam.set = false;
        world_start(&lvl, &wld, screen == U_DEMO ? 0 : me()->skills | upgrades());
        for (int i = 0; i < lvl.nthing; i++) if (lvl.thing[i].kind == T_SKILL && wld.skills >> lvl.thing[i].arg & 1) wld.got[i / 32] |= 1u << (i % 32);
        ui.steps = 0, ui.quiet = 700, ui.got = 0, ui.gott = 0, tune_for(ui.lv);
        break;
    case U_STORY: ui.shot = -1, play_music(ui.story == story_start || ui.story == story_choose ? TUNE_QUIET : ui.story == story_give || ui.story == story_two_of_us || ui.story == story_old ? TUNE_END : TUNE_QUIET); break;
    case U_CHOOSE: scene_load(19), guest.on = guest.only = true, ui.sel = 1, ui.shot = 2, ui.story = story_choose, shot_start(); break;
    case U_ENDING: play_music(TUNE_END); break;
    case U_CREDITS: scene_load(20), him.away = true, play_music(ui.was == U_ENDING ? TUNE_TITLE : TUNE_END); break;
    case U_LIBRARY: ui.sel = ui.lv ? ui.lv - 1 : 0, scene_load(12), him.away = true, play_music(TUNE_W3); break;
    case U_BONUS: ui.sel = arg; break;
    case U_FACES: ui.sel = 0, stage(0), play_music(TUNE_W1); break;
    case U_TUNES: ui.sel = 0, stage(0); break;
    case U_OPTIONS: ui.sel = 0; break;
    case U_DONE: break;
    }
}

/* ---- a level, done ---- */
static int rank_of(int crys, int of, int shards, bool has_shards, uint32_t steps, int par, int falls)      /* 1 to 4 */
{
    int64_t late = MAX(0, (int64_t)steps - par * 2);
    int n = (of ? crys * 50 / of : 50) + (has_shards ? shards * 5 : 15) + (int)MAX(0, 20 - late * 20 / (par * 2)) + MAX(0, 15 - falls * 5);
    return n >= 95 ? 4 : n >= 80 ? 3 : n >= 55 ? 2 : 1;
}
static void level_done(void)
{
    struct slot *s = me();
    int k = ui.lv - 1;
    ui.crys = wld.crys, ui.fresh = 0, ui.medal = 0;
    if (ui.trial) {
        ui.medal = ui.steps <= lvl.par * 5 / 4 ? 3 : ui.steps <= lvl.par * 7 / 4 ? 2 : ui.steps <= lvl.par * 5 / 2 ? 1 : 0;
        if (!s->trial[k] || (uint32_t)ui.steps < s->trial[k]) s->trial[k] = (uint32_t)ui.steps, ui.fresh |= 4;
        s->medal[k] = (uint8_t)MAX(s->medal[k], ui.medal);
    } else {
        int before = upgrades();
        ui.rank = rank_of(wld.crys, lvl.ncrys, bits_in(wld.shards), !secret(ui.lv) && !bossy(ui.lv), (uint32_t)ui.steps, lvl.par, wld.falls);
        if (!s->done[k]) ui.fresh |= 1;
        s->done[k] = (uint8_t)MAX(s->done[k], ui.rank), s->shards[k] |= wld.shards, s->crys[k] = (uint16_t)MAX(s->crys[k], wld.crys);
        if (!s->best[k] || (uint32_t)ui.steps < s->best[k]) s->best[k] = (uint32_t)ui.steps, ui.fresh |= 2;
        for (int i = 0; i < lvl.nthing; i++) if (lvl.thing[i].kind == T_SKILL) s->skills |= (uint8_t)(1 << lvl.thing[i].arg);
        ui.got = upgrades() & ~before;
    }
    dirty = true;
}
static void after_level(void)                   /* on from the counting-up */
{
    if (!ui.trial && ui.fresh & 1 && bossy(ui.lv)) {
        static const struct shot *const s[3] = { story_one, story_two, story_three };
        if (ui.lv < 19) tell_story(s[ui.lv / 5], U_MAP, ui.lv / 5 + 1);
        else tell_story(story_choose, U_CHOOSE, 0);
    } else if (!ui.trial && ui.lv == 19) {
        tell_story(story_choose, U_CHOOSE, 0);
    } else if (!ui.trial && !secret(ui.lv) && ui.lv % 5 < 4) {
        go_to(U_LEVELS, ui.lv + 1);
    } else go_to(U_LEVELS, ui.lv);
}

/* ---- what happens to him, seen and heard ---- */
static void events(void)
{
    struct world *w = &wld;
    uint32_t e = w->events;
    V at = VV(w->x >> 4, w->y >> 4, w->z >> 4), mid = VV(at.x, at.y + 240, at.z);
    static const struct { uint32_t e; int s; } loud[] = {
        { E_JUMP, SND_JUMP }, { E_DOUBLE, SND_DOUBLE }, { E_LAND, SND_LAND }, { E_CRYSTAL, SND_CRYSTAL }, { E_CELL, SND_CELL }, { E_SHARD, SND_SHARD }, { E_SKILL, SND_SKILL }, { E_CHECK, SND_CHECK }, { E_EXIT, SND_EXIT }, { E_HURT, SND_HURT }, { E_FALL, SND_FALL },
        { E_SPRING, SND_SPRING }, { E_SPIN, SND_SPIN }, { E_DASH, SND_DASH }, { E_STAMP, SND_POUND }, { E_PULSE, SND_PULSE }, { E_BONK, SND_BONK }, { E_BREAK, SND_BREAK }, { E_SWITCH, SND_SWITCH }, { E_OPEN, SND_OPEN }, { E_CRACK, SND_CRACK }, { E_SPLASH, SND_SPLASH },
        { E_SHOT, SND_SHOT }, { E_ROAR, SND_ROAR }, { E_BOSS, SND_BOSS }, { E_BOOM, SND_BOOM }, { E_WRONG, SND_WRONG }, { E_CLANG, SND_CLANG }, { E_GRAV, SND_GRAV }, { E_SWIM, SND_SWIM } };
    for (int i = 0; i < (int)ARRAY_SIZE(loud); i++) if (e & loud[i].e) play_sound(loud[i].s);
    if (e & E_JUMP) burst(B_PUFF, at, 4, 14, 60, 0xe0e0d8, 18, 0, 0);
    if (e & E_DOUBLE) bit_add(B_RING, at, VV(0, 0, 0), 60, 22, 0x60c8ff, 18, 0, 0), burst(B_STAR, at, 5, 20, 70, 0x80e0ff, 20, 1, 0);
    if (e & E_LAND) burst(B_PUFF, at, 5, 16, 70, 0xd8d0c0, 18, 0, 0), him.squash = 12;
    if (e & E_CRYSTAL) burst(B_STAR, mid, 5, 22, 80, 0x70d8ff, 22, 1, 0);
    if (e & E_CELL) burst(B_STAR, mid, 12, 26, 90, 0x60ff90, 30, 1, 0), him.mood = MOOD_HAPPY, him.moodt = 60;
    if (e & E_SHARD) burst(B_STAR, mid, 22, 34, 120, 0xff80e0, 46, 1, 0), bit_add(B_RING, at, VV(0, 6, 0), 80, 30, 0xff70d0, 34, 0, 0), him.mood = MOOD_HAPPY, him.moodt = 110, ui.got = 1, ui.gott = 170;
    if (e & E_CHECK) burst(B_STAR, VV(at.x, at.y + 300, at.z), 14, 30, 110, 0x60e8ff, 40, 0, 0), him.mood = MOOD_HAPPY, him.moodt = 70, ui.got = 2, ui.gott = 110;
    if (e & E_HURT) burst(B_STAR, mid, 10, 34, 100, 0xffd060, 24, 2, 0), cam.shake = 14;
    if (e & E_SPRING) bit_add(B_RING, at, VV(0, 0, 0), 120, 34, 0xffa0d0, 20, 0, 0), him.mood = MOOD_WIDE, him.moodt = 40;
    if (e & E_STAMP) bit_add(B_RING, VV(at.x, at.y + 20, at.z), VV(0, 0, 0), 100, 70, 0xffc080, 18, 0, 0), burst(B_PUFF, at, 10, 34, 110, 0xd0c4b0, 26, 0, 0), cam.shake = 16;
    if (e & E_BONK) burst(B_CHUNK, VV(at.x + (fsin(w->yaw) >> 6), at.y + 200, at.z + (fcos(w->yaw) >> 6)), 7, 40, 50, 0xd0a080, 50, 3, X_RUST), burst(B_STAR, mid, 6, 40, 120, 0xffe080, 20, 1, 0), cam.shake = MAX(cam.shake, 6);
    if (e & E_BREAK) {
        V b = mid;
        int tex = X_RUST;
        if (w->hitby < 255 && w->hitby < lvl.nbox) b = VV(lvl.box[w->hitby].x >> 4, (lvl.box[w->hitby].top >> 4) - 200, lvl.box[w->hitby].z >> 4), tex = lvl.box[w->hitby].flags & F_CRACK ? X_CRACK : X_PLANK;
        else if (lvl.boss >= 0) b = VV((w->b.x >> 4) + fl_rand(1400) - 700, (w->b.y >> 4) + fl_rand(1100), (w->b.z >> 4) + fl_rand(1400) - 700), burst(B_GLOW, b, 6, 30, 500, 0xffa040, 26, 0, 0), cam.shake = 12;
        burst(B_CHUNK, b, 12, 44, 90, 0xffffff, 60, 3, tex), burst(B_PUFF, b, 5, 20, 140, 0xc0a880, 24, 0, 0);
    }
    if (e & E_OPEN) him.mood = MOOD_HAPPY, him.moodt = 50;
    if (e & E_CLANG) burst(B_STAR, mid, 8, 40, 90, 0xffffff, 16, 1, 0), cam.shake = MAX(cam.shake, 8);
    if (e & E_SPLASH) burst(B_GLOW, at, 16, 46, 110, 0xb0f0ff, 30, 2, 0);
    if (e & E_ROAR) cam.shake = 22, him.mood = MOOD_CROSS, him.moodt = 90;
    if (e & E_BOOM) burst(B_GLOW, VV(w->b.x >> 4, (w->b.y >> 4) + 500, w->b.z >> 4), 40, 90, 700, 0xffc070, 60, 0, 0), burst(B_CHUNK, VV(w->b.x >> 4, (w->b.y >> 4) + 500, w->b.z >> 4), 40, 80, 160, 0xffffff, 110, 3, X_GIRDER), cam.shake = 50, him.mood = MOOD_WIDE, him.moodt = 60;
    if (e & E_SKILL) burst(B_STAR, mid, 30, 40, 140, 0xffffff, 60, 0, 0);
    if (w->dash && w->time % 2 == 0) bit_add(B_GLOW, mid, VV(0, 0, 0), 190, -5, 0x3090ff, 16, 0, 0);
    if (w->wet && w->time % 14 == 0) bit_add(B_GLOW, VV(at.x, at.y + 380, at.z), VV(fl_rand(5) - 2, 14, fl_rand(5) - 2), 26, 0, 0xc0ffff, 50, 0, 0);
    for (int i = 0; i < MAX_ORB; i++) if (w->orb[i].t && w->orb[i].kind >= 2 && w->time % 3 == 0) bit_add(B_GLOW, VV(w->orb[i].x >> 4, w->orb[i].y >> 4, w->orb[i].z >> 4), VV(0, 0, 0), 130, -5, w->orb[i].kind == 2 ? 0xb040ff : 0x40c0ff, 20, 0, 0);

    int was = him.step, fast = fsqrt((int64_t)w->vx * w->vx + (int64_t)w->vz * w->vz);
    if (w->ground) him.step = (him.step + fast * 9 / 4) & 0xffffff;
    if (w->ground && fast > 200 && (was >> 15) != (him.step >> 15)) {
        play_sound(SND_STEP);
        if (!w->wet) burst(B_PUFF, at, 1, 8, 44, 0xd0c8b8, 14, 0, 0);
    }
    static int turned_from;
    int spun = turn_to(turned_from, w->yaw);
    turned_from = w->yaw, him.lean += (MAX(-2400, MIN(2400, spun * 2)) * MIN(256, fast / 3) / 256 - him.lean) / 6;
    if (him.squash) him.squash--;
    if (him.moodt) him.moodt--;
    him.idle = w->ground && fast < 60 && !w->done ? him.idle + 1 : 0;
    if (him.idle == 600) play_sound(SND_CHIRP), him.mood = MOOD_HAPPY, him.moodt = 130;
    if (him.idle == 1500) him.mood = MOOD_SLEEPY, him.moodt = 600, play_sound(SND_SAD);
    if (him.blink) him.blink--;
    else him.blink = 110 + fl_rand(200);
    /* he looks at what is interesting */
    int32_t wx = 0, wy = 0, near = 14;
    for (int i = 0; i < lvl.nfoe + lvl.nthing; i++) {
        const struct thing *t = i >= lvl.nfoe ? &lvl.thing[i - lvl.nfoe] : 0;
        if (t ? got(w, i - lvl.nfoe) || t->kind == T_HINT || t->kind == T_CRYSTAL : w->foe[i].state != 0) continue;
        int32_t dx = ((t ? t->x : w->foe[i].x) - w->x) / P, dz = ((t ? t->z : w->foe[i].z) - w->z) / P, dy = ((t ? t->y : w->foe[i].y) - w->y) / P;
        if (ABS(dx) + ABS(dz) >= near || ABS(dy) > 6) continue;
        int a = turn_to(w->yaw, fatan(dx, dz));
        if (ABS(a) < 15000) near = ABS(dx) + ABS(dz), wx = MAX(-9000, MIN(9000, a)), wy = MAX(-3000, MIN(3000, (dy - 1) * 1600));
    }
    him.lx += (wx - him.lx) / 8, him.ly += (wy - him.ly) / 8;
}
static void remarks(void)                       /* the Null, unable to say nothing */
{
    if (ui.say_n) {
        if (++ui.say > 60 + 3 * 60 + 120) ui.say_n = 0;
        return;
    }
    if (ui.quiet) { ui.quiet--; return; }
    if (ui.screen != U_PLAY || ui.trial || wld.boss_on || wld.hint >= 0) return;
    uint32_t e = wld.events;
    if (e & E_FALL && fl_rand(3) == 0) say(ONE_OF(it_fell));
    else if (e & E_HURT && fl_rand(3) == 0) say(ONE_OF(it_hurt));
    else if (e & E_SHARD) say(ONE_OF(it_shard));
    else if (e & E_BONK && fl_rand(5) == 0) say(ONE_OF(it_kill));
    else if (e & E_CHECK && fl_rand(3) == 0) say(ONE_OF(it_check));
    else if (him.idle == 900) say(ONE_OF(it_idle));
}
static int turning(int held) { int t = !!(held & K_CR) - !!(held & K_CL); return (prefs.back ? -t : t) * 110; }
static void play_step(int held, int press)
{
    struct world *w = &wld;
    struct in in = { 0, 0, 0 };
    int dx = !!(held & K_R) - !!(held & K_L), dz = !!(held & K_U) - !!(held & K_D);
    if (dx || dz) in.ang = (fatan(dx, dz) + cam.yaw) & 65535, in.go = 256;
    held |= press;
    in.keys = !!(held & K_JUMP) * IN_JUMP | !!(held & K_SPIN) * IN_SPIN | !!(held & K_DASH) * IN_DASH | !!(held & K_POUND) * IN_POUND | !!(held & K_PULSE) * IN_PULSE;
    if (ui.screen == U_DEMO) {
        const uint8_t *d = demo_data + ui.steps * 4;                /* which way; how hard, and the buttons */
        if ((uint32_t)ui.steps * 4 + 4 > demo_len) { go_to(U_TITLE, 0); in = (struct in){ 0, 0, 0 }; }
        else in = (struct in){ d[0] << 8 | d[1], (d[2] << 8 | d[3]) >> 5, d[3] & 31 };
    }
    if (ui.screen == U_DEMO || ui.t > 20) {
        world_step(&lvl, w, &in);
        if (!w->done) ui.steps++;
    }
    events(), bits_step(), remarks();
    cam_step(&lvl, w, turning(held), prefs.still);
    if (ui.gott) ui.gott--;
    if (lvl.boss >= 0) {
        ui.bossbar += ((w->boss_on ? 34 : 0) - ui.bossbar) / 6 + ((w->boss_on ? 34 : 0) > ui.bossbar) - ((w->boss_on ? 34 : 0) < ui.bossbar);
        if (w->events & E_BOOM) play_music(TUNE_QUIET);
    }
    if (w->skill >= 0 && ui.screen == U_PLAY) ui.paused = 2, ui.pick = w->skill, ui.t = 100, play_sound(SND_RANK);
    if (w->done && ++ui.page == 1 && ui.screen == U_PLAY) level_done();
    if (w->done && ui.page == 150 && ui.screen == U_DEMO) go_to(U_TITLE, 0);
    if (w->done && ui.page == 150 && ui.screen == U_PLAY) ui.screen = U_DONE, ui.t = 0;
}

/* ---- a step of whatever it is ---- */
static int choose(int press, int n)             /* up and down a list */
{
    int was = ui.sel;
    if (press & K_U) ui.sel = (ui.sel + n - 1) % n;
    if (press & K_D) ui.sel = (ui.sel + 1) % n;
    if (ui.sel != was) play_sound(SND_TICK);
    return ui.sel;
}
static int sway_of(int l, int r) { return !!r - !!l; }
static void orbit(int lv_far)                   /* round a piece of the level */
{
    int k = ui.t / 900 % 3;
    V a = middle(1 + k * 2, 7), b = middle(2 + k * 2, 7);
    int q = ui.t % 900;
    V m = VV(a.x + (b.x - a.x) * q / 900, a.y + (b.y - a.y) * q / 900, a.z + (b.z - a.z) * q / 900);
    look_from(m, 7000 + ui.t * 14 + k * 9000, U(lv_far), U(lv_far) * 2 / 5, 0);
}
static void shot_start(void)
{
    const struct shot *s = &ui.story[ui.shot];
    scene_load(s->lv);
    ui.letters = 0;
    wld.ground = 1;
    if (s->view == V_ROUND || s->view == V_BOTH || (s->view == V_FACE && s->lv == 19)) {
        V m = middle(s->view == V_BOTH || s->lv == 19 || bossy(s->lv) ? 1 : 1, bossy(s->lv) ? 1 : 3);
        wld.x = m.x * 16, wld.y = m.y * 16, wld.z = m.z * 16 - (s->view == V_BOTH ? 4 * P : 0), wld.yaw = 0;
        if (s->lv != 19 && bossy(s->lv)) wld.b.state = 99;
    } else him.away = s->view != V_FACE;
    guest.only = true;
    him.act = s->act == D_SLEEP || s->act == D_OUT || s->act == D_BACK ? ACT_SLEEP : s->act == D_GIVE ? ACT_GIVE : s->act == D_LOOK ? ACT_LOOK : ACT_NONE;
    if (s->act == D_OUT && s->view == V_BOTH) him.act = ACT_GIVE;
    him.dim = s->act == D_SLEEP || s->act == D_WAKE || s->act == D_BACK || (s->act == D_OUT && s->view == V_FACE) ? 256 : 0;
    if (s->act == D_DANCE) wld.done = 1;
    if (s->act == D_WAKE) him.act = ACT_SLEEP;
}
static void story_step(int press)
{
    int len = ui.shot >= 0 ? ui.story[ui.shot].len : 0;
    bool on = ui.shot < 0 || ui.t > len || (press & (K_JUMP | K_OK) && ui.t > 20), out = press & K_BACK;
    if (on || out) {
        if (out || !ui.story[ui.shot + 1].len) {
            if (ui.story == story_old || ui.story == story_two_of_us || ui.story == story_give) go_to(U_ENDING, 0);
            else go_to(ui.next, ui.before);
            if (!out) ui.t = 21;
            return;
        }
        ui.shot++, ui.t = 1, shot_start();
    }
    const struct shot *s = &ui.story[ui.shot];
    if (s->it && ui.t % 5 == 1 && ui.t / 2 < (int)words_wide(s->text) / 6) play_sound(SND_NULL);
    wld.time++, him.idle++, bits_step();
    if (him.blink) him.blink--; else him.blink = 150;
    if (s->act == D_WAKE) {                     /* a flicker, another, and there he is */
        int t = ui.t;
        him.dim = t < 60 ? 256 : t < 70 ? 90 : t < 100 ? 256 : t < 106 ? 60 : t < 130 ? 220 : MAX(0, 220 - (t - 130) * 4);
        him.mood = t < 200 ? MOOD_SLEEPY : t < 260 ? MOOD_WIDE : MOOD_CALM, him.moodt = 2;
        if (t < 100) him.mood = MOOD_SHUT;
        if (t == 200) him.act = ACT_LOOK, play_sound(SND_CHIRP);
        if (t == 60 || t == 100 || t == 130) play_sound(SND_SWITCH);
    }
    if (s->act == D_SLEEP || (s->act == D_OUT && s->view == V_FACE)) him.mood = MOOD_SHUT, him.moodt = 2;
    if (s->act == D_OUT && s->view == V_BOTH) him.dim = MIN(256, ui.t), him.mood = MOOD_SAD, him.moodt = 2;
    if (s->act == D_GIVE) him.mood = MOOD_SAD, him.moodt = 2;
    if (s->act == D_BACK) {                     /* wait for it */
        int t = ui.t;
        him.mood = t < 420 ? MOOD_SHUT : t < 500 ? MOOD_SLEEPY : t < 540 ? MOOD_WIDE : MOOD_HAPPY, him.moodt = 2;
        him.dim = t < 240 ? 256 : t < 246 ? 150 : t < 320 ? 256 : t < 330 ? 110 : t < 380 ? 256 : MAX(0, 256 - (t - 380) * 3);
        if (t == 240 || t == 320 || t == 380) play_sound(SND_SWITCH);
        if (t == 510) him.act = ACT_LOOK, play_sound(SND_CHIRP);
    }
}
static void story_eye(void)                     /* where it is seen from */
{
    const struct shot *s = &ui.story[MAX(0, ui.shot)];
    int t = ui.t;
    V me_at = VV(wld.x >> 4, wld.y >> 4, wld.z >> 4);
    guest.on = false;
    switch (s->view) {
    case V_FAR: { V m = middle(1, 2); look_from(m, 5000 + t * 12, U(34), U(13), 0); break; }
    case V_SWEEP: {                             /* along the way, over everything */
        int len = MAX(1, s->len), n = MAX(1, lvl.npath - 3), at = MIN(t, len) * n * 64 / len, k = MIN(1 + at / 64, lvl.npath - 2), q = at % 64;
        int rise = s->act == D_BRIGHT ? MAX(0, 200 - t) * 6 : 0;
        const struct box *a = &lvl.box[lvl.path[k]], *b = &lvl.box[lvl.path[k + 1]];
        static V now;                           /* it glides from one to the next */
        V m = VV((a->x >> 4) + ((b->x >> 4) - (a->x >> 4)) * q / 64, (a->top >> 4) + ((b->top >> 4) - (a->top >> 4)) * q / 64, (a->z >> 4) + ((b->z >> 4) - (a->z >> 4)) * q / 64);
        if (t < 3) now = m;
        now.x += (m.x - now.x) / 24, now.y += (m.y - now.y) / 24, now.z += (m.z - now.z) / 24;
        look_from(VV(now.x, now.y - rise, now.z), 6000 + t * 10, U(23), U(12), -100);
        break;
    }
    case V_FACE: look_from(me_at, wld.yaw + 32768 + 3600 - t * 6, 1150 - MIN(t, 300), 400 - MIN(t, 300) / 3, 270); break;
    case V_ROUND: look_from(me_at, wld.yaw + 26000 + t * 40, 1300 + t / 2, 460, 260); break;
    case V_NULL: case V_NULLFAR: {
        V m = middle(1, 2);
        m.y += U(9);
        look_from(m, 3000 + t * 10, 2300 - MIN(t, 300) * 2, 100, 40);
        guest.on = true, guest.x = m.x, guest.y = m.y, guest.z = m.z, guest.r = 420, guest.yaw = cam.yaw + 32768, guest.pitch = 0, guest.broken = 24, guest.shut = s->act == D_CROSS ? 100 : MAX(40, 230 - t * 4);
        break;
    }
    case V_BOTH: case V_UP: case V_DARK: {
        look_from(VV(me_at.x + 260, me_at.y, me_at.z + U(3)), 5600 + t * 6, U(10), 900, 330);
        int up = s->act == D_LOW ? 0 : MIN(t, 200) * 2;
        guest.on = true, guest.x = me_at.x, guest.y = me_at.y + 330 + up + (fsin((int)wld.time * 200) >> 9), guest.z = me_at.z + U(7), guest.r = 330, guest.yaw = 32768, guest.pitch = -1500, guest.broken = s->act == D_LOW ? 90 : 26;
        guest.shut = s->act == D_CROSS ? MIN(300, 90 + t) : s->act == D_LOW ? 112 : 60;
        break;
    }
    }
}
static int options_n(void) { return 6; }
static void game_step(int held, int press)
{
    ui.ticks++, ui.t++;
    fl_seed += (uint32_t)held;
    if (ui.wipe) {
        ui.wipe++;
        if (ui.wipe == LIDS) enter(ui.to, ui.arg);
        if (ui.wipe >= 2 * LIDS) ui.wipe = 0;
        press = 0;
        if (ui.screen != U_PLAY && ui.screen != U_DEMO) held = 0;
    }
    bool ok = press & (K_JUMP | K_OK), back = press & K_BACK;
    if (ui.screen != U_PLAY && ui.screen != U_STORY && ui.screen != U_DEMO && ui.screen != U_DONE) {
        wld.time++;
        if (him.blink) him.blink--; else him.blink = 130 + fl_rand(160);
        if (him.moodt) him.moodt--;
        bits_step();
    }
    if (me()->used && ui.screen == U_PLAY && !ui.paused && ui.ticks % 60 == 0) me()->played++;
    switch (ui.screen) {
    case U_LOGO:
        if (ui.t == 40) play_sound(SND_CHIRP);
        if (ui.t > 230 || ok || back) go_to(U_TITLE, 0);
        break;
    case U_TITLE:
        him.idle = ui.t;
        if (ui.t % 420 == 200) him.mood = ui.t / 420 % 2 ? MOOD_HAPPY : MOOD_WIDE, him.moodt = 80, play_sound(SND_CHIRP);
        him.lx = fsin(ui.t * 90) >> 2;
        if (ok) play_sound(SND_YES), enter(U_MENU, 0);
        else if (ui.t > 1500 && demo_len) ui.lv = 1, ui.trial = 0, go_to(U_DEMO, 0);
        break;
    case U_DEMO:
        play_step(0, 0);
        if (ok || back) go_to(U_TITLE, 0);
        break;
    case U_MENU:
        him.idle = ui.t;
        choose(press, 5);
        if (back) enter(U_TITLE, 0);
        if (ok) {
            play_sound(SND_YES);
            if (ui.sel == 0) enter(U_SLOTS, 0);
            if (ui.sel == 1) go_to(U_LIBRARY, 0);
            if (ui.sel == 2) enter(U_BONUS, 0);
            if (ui.sel == 3) enter(U_OPTIONS, 0);
            if (ui.sel == 4) go_to(U_CREDITS, 0);
        }
        break;
    case U_SLOTS:
        if (ui.pick) {                          /* really? */
            if (ok) __builtin_memset(&prefs.s[ui.sel], 0, sizeof prefs.s[0]), dirty = true, ui.pick = 0, play_sound(SND_SAD);
            else if (press) ui.pick = 0;
            break;
        }
        choose(press, SLOTS);
        if (back) enter(U_MENU, 0);
        if (press & K_SPIN && prefs.s[ui.sel].used) ui.pick = 1, play_sound(SND_NO);
        if (ok) {
            play_sound(SND_YES);
            ui.slot = ui.sel, prefs.last = (uint8_t)ui.sel;
            if (!me()->used) {
                me()->used = 1, dirty = true;
                tell_story(story_start, U_BRIEF, 1), ui.trial = 0;
            } else {
                int w = 0;
                while (w < 3 && world_open(w + 1)) w++;
                go_to(U_MAP, w);
            }
        }
        break;
    case U_MAP: {
        int d = sway_of(press & K_L, press & K_R);
        if (d && ui.world + d >= 0 && ui.world + d < 4) play_sound(SND_TICK), go_to(U_MAP, ui.world + d);
        else if (d) play_sound(SND_NO);
        if (back) go_to(U_MENU, 0);
        if (ok) {
            if (!world_open(ui.world)) { play_sound(SND_NO); break; }
            int lv = ui.world * 5 + 1;
            while (lv % 5 < 4 && me()->done[lv - 1]) lv++;
            play_sound(SND_YES), go_to(U_LEVELS, lv);
        }
        break;
    }
    case U_LEVELS: {
        int was = ui.sel;
        choose(press, 5);
        int lv = ui.world * 5 + 1 + ui.sel;
        if (ui.sel != was && level_open(lv)) scene_load(lv), him.away = true, ui.lv = lv;
        ui.lv = lv;
        if (back) go_to(U_MAP, ui.world);
        if (ok || press & K_DASH) {
            bool race = press & K_DASH;
            if (!level_open(lv) || (race && !me()->done[lv - 1])) { play_sound(SND_NO); break; }
            ui.trial = race, play_sound(SND_YES), go_to(U_BRIEF, lv);
        }
        break;
    }
    case U_BRIEF:
        if (ui.t % 4 == 0 && ui.t > 40 && ui.letters < 200) ui.letters += 2, words_of(ui.lv, 1)[0] && ui.letters < 90 ? play_sound(SND_NULL) : (void)0;
        if (ok || ui.t > 420) go_to(U_PLAY, 0);
        if (back) go_to(U_LEVELS, ui.lv);
        break;
    case U_PLAY:
        if (ui.paused == 2) {                   /* he has been given something */
            wld.time++, wld.ground = 1, him.mood = MOOD_HAPPY, him.moodt = 2, bits_step();
            if (ui.t % 14 == 0) burst(B_STAR, VV(wld.x >> 4, (wld.y >> 4) + 200, wld.z >> 4), 3, 26, 120, skill_paint[ui.pick], 50, 0, 0);
            if (ok && ui.t > 150) ui.paused = 0, wld.want = 0, wld.was = 255, play_sound(SND_YES);
            break;
        }
        if (ui.paused) {
            choose(press, 4);
            if (press & (K_PAUSE | K_BACK)) ui.paused = 0;
            if (ok) {
                play_sound(SND_YES);
                if (ui.sel == 0) ui.paused = 0, wld.was = 255;
                if (ui.sel == 1) go_to(U_PLAY, 0);
                if (ui.sel == 2) prefs.quiet = !prefs.quiet, dirty = true;
                if (ui.sel == 3) go_to(U_LEVELS, ui.lv);
            }
            break;
        }
        if (press & (K_PAUSE | K_BACK) && !wld.done) { ui.paused = 1, ui.sel = 0, play_sound(SND_TICK); break; }
        play_step(held, press);
        break;
    case U_DONE:
        wld.time++, cam_step(&lvl, &wld, 0, true), bits_step();
        if (ui.t < 120 && ui.t % 3 == 0 && ui.t > 16 && !ui.trial) play_sound(SND_COUNT);
        if (ui.t == 150) play_sound(SND_RANK);
        if (ui.t == 230 && ui.got) play_sound(SND_SKILL);
        if (ok && ui.t < 150) ui.t = 150;
        else if (ok && ui.t > 165) after_level();
        if (press & K_SPIN && ui.t > 30) go_to(U_PLAY, 0);
        break;
    case U_STORY: story_step(press); break;
    case U_CHOOSE:
        him.idle++;
        if (ui.wipe) break;                     /* chosen */
        choose(press, 3);
        if (ok && ui.t > 40) {
            static const struct shot *const s[3] = { story_old, story_two_of_us, story_give };
            ui.ending = ui.sel + 1, me()->ending |= (uint8_t)(1 << ui.sel), dirty = true;
            play_sound(SND_YES), tell_story(s[ui.sel], U_ENDING, 0);
        }
        break;
    case U_ENDING: if ((ok && ui.t > 60) || ui.t > 420) go_to(U_CREDITS, 0); break;
    case U_CREDITS: if (ok || back || ui.t > 2700) go_to(U_MENU, 0); break;
    case U_LIBRARY:
        if (press & (K_L | K_R)) {
            ui.sel = (ui.sel + LEVELS + sway_of(press & K_L, press & K_R)) % LEVELS;
            while (secret(ui.sel + 1) || bossy(ui.sel + 1)) ui.sel = (ui.sel + LEVELS + sway_of(press & K_L, press & K_R)) % LEVELS;
            play_sound(SND_TICK);
        }
        if (secret(ui.sel + 1) || bossy(ui.sel + 1)) ui.sel = ui.sel / 5 * 5;
        if (back || ok) go_to(U_MENU, 1);
        break;
    case U_BONUS:
        him.idle = ui.t;
        choose(press, 4);
        if (back) enter(U_MENU, 2);
        if (ok && !bonus_open()) play_sound(SND_NO);
        else if (ok) {
            play_sound(SND_YES);
            if (ui.sel == 0) go_to(U_FACES, 0);
            if (ui.sel == 1) go_to(U_TUNES, 0);
            if (ui.sel == 2) prefs.big = !prefs.big, him.big = prefs.big, dirty = true;
            if (ui.sel == 3) { if (everything()) prefs.gold = !prefs.gold, him.gold = prefs.gold, dirty = true; else play_sound(SND_NO); }
        }
        break;
    case U_FACES: {
        int d = sway_of(press & K_L, press & K_R), n = (int)ARRAY_SIZE(faces);
        if (d) ui.sel = (ui.sel + d + n) % n, play_sound(SND_TICK), stage(faces[ui.sel].kind), ui.t = 1;
        him.idle++;
        if (back || ok) go_to(U_BONUS, 0);
        break;
    }
    case U_TUNES:
        him.step += 700, him.idle = 700;
        choose(press, TUNES - 1);
        if (ok) play_music(1 + ui.sel);
        if (back) go_to(U_BONUS, 1);
        break;
    case U_OPTIONS:
        him.idle = ui.t;
        choose(press, options_n());
        if (back) enter(U_MENU, 3);
        if (ok || press & (K_L | K_R)) {
            uint8_t *const at[5] = { &prefs.no_music, &prefs.no_sound, &prefs.quiet, &prefs.still, &prefs.back };
            if (ui.sel < 5) *at[ui.sel] = !*at[ui.sel], dirty = true;
            else if (ok) enter(U_MENU, 3);
            play_sound(SND_TICK);
        }
        break;
    }
}

/* ---- the edges of the screen ---- */
static void frame(int x, int y, int w, int h, int dark)         /* where words go: dark glass, with a blue edge that doesn't quite meet */
{
    box(x, y, w, h, 0x081024, dark);
    box(x + 6, y, w - 12, 1, 0x48b8f0, 200), box(x + 6, y + h - 1, w - 12, 1, 0x48b8f0, 200), box(x, y + 6, 1, h - 12, 0x48b8f0, 200), box(x + w - 1, y + 6, 1, h - 12, 0x48b8f0, 200);
    for (int k = 0; k < 6; k++) dot(x + k, y + 5 - k, 0xb0f0ff), dot(x + w - 1 - k, y + 5 - k, 0xb0f0ff), dot(x + k, y + h - 6 + k, 0xb0f0ff), dot(x + w - 1 - k, y + h - 6 + k, 0xb0f0ff);
}
static void big_words(int x, int y, const char *s, uint32_t top, uint32_t low, int z)   /* the same letters, larger, and cut from something that shines */
{
    for (int pass = 0; pass < 2; pass++) {
        int at = x;
        for (const char *q = s; *q; q++) {
            if (*q < 32 || *q > 126) continue;
            struct pic p = pic_of(P_FONT + *q - 32);
            for (int j = 0; j < p.h; j++)
                for (int i = 0; i < p.w; i++) {
                    if (!p.px[j * p.w + i]) continue;
                    if (!pass) box(at + i * z - 1, y + j * z - 1, z + 3, z + 3, 0x081024, 256);
                    else for (int k = 0; k < z; k++) box(at + i * z, y + j * z + k, z, 1, mixed(top, low, MIN(256, (j * z + k) * 256 / MAX(1, p.h * z - 1))), 256);
                }
            at += p.w * z;
        }
    }
}
static void big_mid(int x, int y, const char *s, uint32_t top, uint32_t low, int z) { big_words(x - words_wide(s) * z / 2, y, s, top, low, z); }
static char *put_words(char *t, const char *s) { while (*s) *t++ = *s++; *t = 0; return t; }
static char *put_number(char *t, int v) { return t + number(t, MAX(0, v)); }
static char *put_time(char *t, uint32_t steps)
{
    int c = (int)(steps * 100 / 60);
    t = put_number(t, c / 6000), *t++ = ':', *t++ = (char)('0' + c / 1000 % 6), *t++ = (char)('0' + c / 100 % 10), *t++ = '.', *t++ = (char)('0' + c / 10 % 10), *t++ = (char)('0' + c % 10), *t = 0;
    return t;
}
static void typed(int x, int y, int w, const char *s, uint32_t c, int n, bool mid)      /* the first n letters of it, where they will be in the end */
{
    char t[240];
    int k = 0;
    int lines = 0;
    while (*s && k < n) {                       /* a line at a time, as paragraph has them */
        int m = 0, keep = 0;
        char l[80];
        while (s[m] && m < 79) {
            l[m] = s[m], l[m + 1] = 0;
            if (words_wide(l) > w) break;
            m++;
            if (!s[m] || s[m] == ' ') keep = m;
        }
        m = keep ? keep : MAX(1, m), l[m] = 0;
        int all = words_wide(l), show = MIN(m, n - k);
        for (int i = 0; i < show; i++) t[i] = l[i];
        t[show] = 0;
        write_at(mid ? x + (w - all) / 2 : x, y + lines * 13, t, c);
        k += m, lines++, s += m;
        while (*s == ' ') s++;
    }
}
static void menu_line(int x, int y, int w, const char *s, bool on, uint32_t c)
{
    if (on) {
        int q = 120 + (fsin((int)ui.ticks * 900) >> 8);
        box(x, y - 2, w, 15, 0x2880d0, q), box(x, y - 2, 2, 15, 0xb0f4ff, 256);
        blit(P_FACE, x - 24, y - 4, false, 0, 0);
    }
    write_at(x + 8, y, s, on ? 0xffffff : c);
}
static void it_says(const char *s, int y, int n, int look)
{
    frame(14, y, 356, 48, 170);
    blit(P_NULL + look, 18, y + 2, false, 0, 0);
    typed(70, y + 6, 292, s, 0xffc0e4, n, false);
}
static void ranks(int x, int y, int r, int z)
{
    static const char *const s[5] = { "-", "C", "B", "A", "S" };
    static const uint8_t ess[9] = { 62, 99, 96, 112, 62, 7, 3, 99, 62 };       /* the letters' own S looks like a six when it is big */
    static const uint32_t c[5][2] = { { 0x506080, 0x506080 }, { 0xe0b080, 0x905030 }, { 0xf0f4ff, 0x7888a8 }, { 0xfff0a0, 0xe09820 }, { 0xf0ffff, 0x30b0f0 } };
    if (r != 4 || z < 2) { big_mid(x, y, s[r], c[r][0], c[r][1], z); return; }
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; j < 9; j++)
            for (int i = 0; i < 7; i++) if (ess[j] >> (6 - i) & 1) {
                if (!pass) box(x + (2 * i - 7) * z / 2 - 1, y + j * z - 1, z + 3, z + 3, 0x081024, 256);
                else box(x + (2 * i - 7) * z / 2, y + j * z, z, z, mixed(c[4][0], c[4][1], j * 32), 256);
            }
}
static void hud(void)
{
    const struct world *w = &wld;
    char t[60], *e;
    int most = most_cells(w), red = w->cells == 1 && ui.ticks / 12 & 1;
    for (int i = 0; i < most; i++) blit(P_CELL + (i >= w->cells), 10 + i * 13, 9, false, 0xff4040, red && !i ? 150 : 0);
    int pop = 0;
    for (int i = 0; i < (int)ARRAY_SIZE(bits) && !pop; i++) pop = bits[i].kind == B_STAR && bits[i].c == 0x70d8ff && bits[i].life > 18;
    e = put_number(t, w->crys), *e++ = '/', put_number(e, lvl.ncrys);
    int x = SW - 14 - words_wide(t);
    write_at(x, 11, t, 0xffffff), blit(P_CRYSTAL, x - 18, 9 - pop * 2, false, 0xffffff, pop * 110);
    if (!secret(ui.lv) && !bossy(ui.lv))
        for (int i = 0; i < 3; i++) {
            bool have = w->shards >> i & 1, before = me()->shards[ui.lv - 1] >> i & 1;
            blit(P_SHARD + !have, SW - 58 + i * 16, 28, false, 0xc060a0, !have && before ? 90 : 0);
        }
    if (ui.trial) {
        put_time(t, (uint32_t)ui.steps);
        big_mid(SW / 2, 8, t, ui.steps <= lvl.par * 5 / 4 ? 0xfff0a0 : 0xffffff, ui.steps <= lvl.par * 5 / 4 ? 0xe09820 : 0x80b0e0, 2);
    }
    if (lvl.boss >= 0 && ui.bossbar > 2) {
        static const char *const n[4] = { "THE HARVESTER", "THE FOREMAN", "THE WARDEN", "THE NULL" };
        int kind = lvl.foe[lvl.boss].kind, lives = boss_lives(kind), left = lives - w->b.hits, y = SH + 2 - ui.bossbar;
        write_mid(SW / 2, y, n[kind - C_HARVESTER], 0xffc0e4);
        for (int i = 0; i < lives; i++) box(SW / 2 - lives * 15 + i * 30, y + 16, 27, 7, 0x100818, 256), box(SW / 2 - lives * 15 + i * 30 + 1, y + 17, 25, 5, i < left ? 0xff3c90 : 0x382038, 256), box(SW / 2 - lives * 15 + i * 30 + 1, y + 17, 25, 1, i < left ? 0xffc0e0 : 0x382038, 256);
    }
    if (w->hint >= 0 && w->hint < 34 && !prefs.quiet && ui.paused != 2 && !ui.say_n && !w->boss_on && !w->done) {
        int n = paragraph(0, 0, 300, hints[w->hint], 0, false, false);
        frame(30, SH - 20 - n * 13, 324, n * 13 + 10, 160), paragraph(42, SH - 15 - n * 13, 300, hints[w->hint], 0xd8f4ff, true, true);
    } else if (ui.say_n) it_says(ui.line, SH - 56, ui.say / 2, ui.say / 80 % 3);
    if (ui.gott && !w->done) {
        int y = 40 - MAX(0, ui.gott > 100 ? 0 : 20 - ui.gott) * 3;
        if (ui.got == 1) big_mid(SW / 2, y, "NEXUS RECORD", 0xfff0ff, 0xf060c8, 2);
        if (ui.got == 2) big_mid(SW / 2, y, "BEACON LIT", 0xf0ffff, 0x40c8f0, 2);
    }
    if (ui.t < 150 && ui.screen == U_PLAY && !ui.trial) {
        int a = ui.t < 130 ? 0 : (ui.t - 130) * 6;
        write_mid(SW / 2, 60 - a, words_of(ui.lv, 0), 0xffffff);
    }
    if (w->down && !w->cells) box(0, 0, SW, SH, 0x000000, MIN(256, (70 - w->down) * 4));
}
static void lids(int t)                         /* one eye shuts, and opens somewhere else */
{
    int shut = t <= LIDS ? t : 2 * LIDS - t, h = (SH / 2 + 24) * shut / LIDS;
    for (int x = 0; x < SW; x++) {
        int d = ABS(x - SW / 2), bend = d * d / 700 * (LIDS - shut) / LIDS, y0 = MIN(SH / 2, MAX(0, h - 24 + bend)), y1 = MAX(SH / 2, SH - MAX(0, h - 24 + bend));
        for (int y = 0; y < y0; y++) scr[y][x] = y > y0 - 3 ? 0x48b8f0 : 0x060a18;
        for (int y = y1; y < SH; y++) scr[y][x] = y < y1 + 3 ? 0x48b8f0 : 0x060a18;
    }
}
static void title_eye(void)
{
    V m = VV(wld.x >> 4, wld.y >> 4, wld.z >> 4);
    wld.yaw = 32768;
    int a = (fsin((int)wld.time * 40) >> 3) - 2400;
    look_from(VV(m.x - (fcos(a) * 300 >> 14), m.y, m.z), a, 1180, 330, 250);
}
static void badge(int x, int y)                 /* whose it is, small */
{
    static const uint32_t c[3] = { 0x60b050, 0xf0b030, 0xe05038 };
    for (int i = 0; i < 9; i++) box(x + i % 3 * 4, y + i / 3 * 4, 3, 3, i == 4 ? 0xffffff : mixed(c[i / 3], 0x3080e0, i % 3 * 90), 256);
}
static void game_draw(void)
{
    char t[90], *e;
    clip(0, 0, SW, SH);
    struct slot *s = me();
    int mood_lv = ui.lv;
    switch (ui.screen) {                        /* what is behind it */
    case U_LOGO: box(0, 0, SW, SH, 0x060a18, 256); break;
    case U_TITLE: case U_MENU: case U_SLOTS: case U_BONUS: case U_OPTIONS: title_eye(), scene_draw(&lvl, &wld, 1); break;
    case U_MAP: orbit(30), scene_draw(&lvl, &wld, ui.world * 5 + 1); if (!world_open(ui.world)) box(0, 0, SW, SH, 0x080c1c, 170); break;
    case U_LEVELS: orbit(24), scene_draw(&lvl, &wld, level_open(ui.lv) ? ui.lv : ui.world * 5 + 1); box(0, 0, SW, SH, 0x080c1c, 60); break;
    case U_BRIEF: orbit(28), scene_draw(&lvl, &wld, ui.lv), box(0, 0, SW, SH, 0x080c1c, 90); break;
    case U_LIBRARY: orbit(26), scene_draw(&lvl, &wld, 13), box(0, 0, SW, SH, 0x080c1c, 130); break;
    case U_CREDITS: orbit(32), scene_draw(&lvl, &wld, 20), box(0, 0, SW, SH, 0x080c1c, 110); break;
    case U_STORY: case U_CHOOSE:
        story_eye(), scene_draw(&lvl, &wld, ui.story[MAX(0, ui.shot)].mood);
        if (ui.story[MAX(0, ui.shot)].act == D_OUT && ui.story[MAX(0, ui.shot)].view == V_BOTH && ui.t > 200) box(0, 0, SW, SH, 0xf0fcff, MIN(256, (ui.t - 200) * 4));
        if (ui.story[MAX(0, ui.shot)].act == D_BRIGHT && ui.t < 64) box(0, 0, SW, SH, 0xf0fcff, 256 - ui.t * 4);
        break;
    case U_ENDING: box(0, 0, SW, SH, 0x060a18, 256); break;
    case U_FACES: case U_TUNES: {
        int kind = ui.screen == U_TUNES ? 0 : faces[ui.sel].kind;
        look_from(VV(0, kind >= C_HARVESTER ? 100 : 0, 0), 32768 + ui.t * 70 + 60000, kind >= C_HARVESTER ? kind == C_NULL ? 2700 : 3400 : 1350, kind >= C_HARVESTER ? 900 : 420, kind >= C_HARVESTER ? 560 : 220);
        wld.yaw = 0, wld.b.yaw = 0;
        if (kind == C_FOREMAN) look_from(VV(0, 1500, U(15)), fsin(ui.t * 60) >> 2, 5200, 900, 300);
        scene_draw(&lvl, &wld, 0);
        break;
    }
    case U_DONE: {                              /* he makes room for the figures */
        int was = cam.yaw;
        cam.yaw = (cam.yaw + MIN(ui.t, 40) * 82) & 65535, scene_draw(&lvl, &wld, mood_lv), cam.yaw = was;
        break;
    }
    default: scene_draw(&lvl, &wld, mood_lv); break;
    }
    switch (ui.screen) {
    case U_LOGO: {
        int a = MIN(256, ui.t * 6), n = ui.t / 6;
        for (int i = 0; i < 9 && i < n; i++) {
            static const uint32_t c[3] = { 0x60b050, 0xf0b030, 0xe05038 };
            box(SW / 2 - 25 + i % 3 * 18, 70 + i / 3 * 18, 15, 15, i == 4 ? 0xffffff : mixed(c[i / 3], 0x3080e0, i % 3 * 90), a);
        }
        if (ui.t > 60) write_mid(SW / 2, 142, "A Ninefold OS Original Game", 0xe8f4ff);
        if (ui.t > 90) write_mid(SW / 2, 162, "(c) 2026 Indigo Computers", 0x7888a8);
        break;
    }
    case U_TITLE: case U_MENU: case U_SLOTS: case U_BONUS: case U_OPTIONS: {
        bool first = ui.screen == U_TITLE;
        int y = first ? 26 - MAX(0, 40 - ui.t) * 2 : 8;
        blit(P_LOGO, first ? 14 : SW / 2 - 134, y, false, 0, 0);
        int sweep = (int)(ui.ticks * 4 % 900);  /* a gleam goes over it */
        struct pic p = pic_of(P_LOGO);
        for (int j = 0; j < p.h; j++) {
            int i = sweep - j;
            for (int k = 0; k < 9; k++) if (i + k >= 0 && i + k < p.w && p.px[j * p.w + i + k] && y + j >= 0) { uint32_t *q = &scr[y + j][(first ? 14 : SW / 2 - 134) + i + k]; *q = added(*q, 0xffffff, 110 - ABS(k - 4) * 22); }
        }
        if (first) {
            big_words(48, y + 66, "BEYOND THE GRID", 0xffffff, 0x60c0f0, 1);
            if (ui.t / 32 & 1) write_at(74, 168, "PRESS SPACE", 0xffffff);
            badge(14, 219), write_at(32, 220, "A Ninefold OS Original Game", 0xe8f4ff);
            break;
        }
        frame(66, 82, 252, 134, 170);
        if (ui.screen == U_MENU) {
            static const char *const m[5] = { "Play", "The Nexus Records", "Bonus", "Options", "Credits" };
            for (int i = 0; i < 5; i++) menu_line(104, 94 + i * 23, 190, m[i], ui.sel == i, 0xa8c8e0);
        } else if (ui.screen == U_SLOTS) {
            for (int i = 0; i < SLOTS; i++) {
                struct slot *q = &prefs.s[i];
                int keep = ui.slot, n, m, d = 0;
                ui.slot = i, n = crys_all(), m = shards_all(), ui.slot = keep;
                for (int k = 0; k < LEVELS; k++) d += q->done[k] != 0;
                e = put_words(t, "Unit "), e = put_number(e, i + 1);
                if (!q->used) put_words(e, "    not switched on yet");
                menu_line(100, 92 + i * 34, 208, t, ui.sel == i, 0xa8c8e0);
                if (!q->used) continue;
                e = put_number(t, d), e = put_words(e, " of 20 levels   "), e = put_number(e, n), e = put_words(e, " crystals   "), e = put_number(e, m), put_words(e, "/36");
                write_at(108, 106 + i * 34, t, 0x78a0c0);
                if (q->ending & 4) blit(P_SHARD, 292, 90 + i * 34, false, 0, 0);
            }
            write_mid(SW / 2, 198, ui.pick ? "Forget it all?  Space: yes" : "Space: begin   X: forget it", ui.pick ? 0xffa0a0 : 0x88b0d0);
        } else if (ui.screen == U_BONUS) {
            const char *const m[4] = { "Who's Who", "Listening Post", prefs.big ? "Very Large Head: on" : "Very Large Head: off", prefs.gold ? "Gold Paint: on" : "Gold Paint: off" };
            for (int i = 0; i < 4; i++) menu_line(104, 94 + i * 23, 190, m[i], ui.sel == i, bonus_open() && (i < 3 || everything()) ? 0xa8c8e0 : 0x506888);
            write_mid(SW / 2, 192, !bonus_open() ? "Finish the story to open all this." : ui.sel == 3 && !everything() ? "Every crystal, every record, every level." : "Well earned.", 0x88b0d0);
        } else {
            const char *const m[6] = { prefs.no_music ? "Music: off" : "Music: on", prefs.no_sound ? "Sounds: off" : "Sounds: on", prefs.quiet ? "Hints: off" : "Hints: on", prefs.still ? "The view turns: when told" : "The view turns: by itself", prefs.back ? "Q and E: the other way round" : "Q and E: as usual", "Back" };
            for (int i = 0; i < 6; i++) menu_line(104, 90 + i * 20, 200, m[i], ui.sel == i, 0xa8c8e0);
        }
        break;
    }
    case U_MAP: {
        bool open = world_open(ui.world);
        e = put_words(t, "WORLD 0"), put_number(e, ui.world + 1);
        write_mid(SW / 2, 22, t, 0x98d0f0);
        big_mid(SW / 2, 36, open ? world_name[ui.world] : "NOT YET", 0xffffff, 0x60c0f0, 2);
        write_mid(SW / 2, 68, open ? world_line[ui.world] : "Something is still in the way.", 0xe8f4ff);
        if (ui.world) big_words(10 + (int)(ui.ticks / 20 & 1), 104, "<", 0xffffff, 0x60c0f0, 3);
        if (ui.world < 3) big_words(SW - 34 - (int)(ui.ticks / 20 & 1), 104, ">", 0xffffff, 0x60c0f0, 3);
        if (open) {
            int c = 0, of = 0, d = 0;
            for (int i = 1; i <= 5; i++) c += s->crys[ui.world * 5 + i - 1], of += crys_in(ui.world * 5 + i), d += s->done[ui.world * 5 + i - 1] != 0;
            frame(62, 178, 260, 44, 160);
            blit(P_CRYSTAL, 76, 184, false, 0, 0), e = put_number(t, c), *e++ = '/', put_number(e, of), write_at(94, 186, t, 0xffffff);
            blit(P_SHARD, 176, 184, false, 0, 0), e = put_number(t, shards_in(ui.world)), put_words(e, "/9"), write_at(196, 186, t, 0xffffff);
            e = put_number(t, d), put_words(e, "/5 levels"), write_at(250, 186, t, 0xffffff);
            write_mid(SW / 2, 204, "Space: go   Arrows: look   Esc: back", 0x88b0d0);
        }
        break;
    }
    case U_LEVELS: {
        big_words(16, 10, world_name[ui.world], 0xffffff, 0x60c0f0, 2);
        e = put_number(t, crys_all()), put_words(e, " crystals"), write_at(SW - 14 - words_wide(t), 16, t, 0xc0ecff);
        frame(30, 42, 338, 134, 160);
        for (int i = 0; i < 5; i++) {
            int lv = ui.world * 5 + 1 + i, y = 52 + i * 24;
            bool open = level_open(lv), sel = ui.sel == i;
            menu_line(56, y, 304, open ? words_of(lv, 0) : secret(lv) ? "? ? ?" : "- - -", sel, open ? 0xc8e4f8 : 0x506888);
            if (!open) continue;
            if (s->done[lv - 1]) {
                e = put_number(t, s->crys[lv - 1]), *e++ = '/', put_number(e, crys_in(lv)), write_at(256 - words_wide(t), y, t, s->crys[lv - 1] == crys_in(lv) ? 0x80f0ff : 0xa8c8e0);
                ranks(344, y - 1, s->done[lv - 1], 1);
                if (s->medal[lv - 1]) { static const uint32_t c[4] = { 0, 0xd08850, 0xd0d8e8, 0xffd840 }; box(322, y + 1, 9, 9, 0x081024, 256), box(323, y + 2, 7, 7, c[s->medal[lv - 1]], 256), box(325, y + 3, 2, 2, 0xffffff, 200); }
            }
            if (!secret(lv) && !bossy(lv)) for (int k = 0; k < 3; k++) blit(P_SHARD + !(s->shards[lv - 1] >> k & 1), 268 + k * 16, y - 2, false, 0, 0);
        }
        int lv = ui.world * 5 + 1 + ui.sel;
        if (!level_open(lv)) write_mid(SW / 2, 186, secret(lv) ? "All nine records of this world, and it opens." : "Finish the one before it.", 0xe0b0c8);
        else if (s->done[lv - 1]) {
            e = put_words(t, "Best "), e = put_time(e, s->best[lv - 1]);
            if (s->trial[lv - 1]) e = put_words(e, "    Time trial "), put_time(e, s->trial[lv - 1]);
            write_mid(SW / 2, 186, t, 0xe8f4ff);
        } else write_mid(SW / 2, 186, "New", 0xfff0a0);
        write_mid(SW / 2, 208, level_open(lv) && s->done[lv - 1] ? "Space: go   C: against the clock   Esc: back" : "Space: go   Esc: back", 0x88b0d0);
        break;
    }
    case U_BRIEF:
        e = put_words(t, world_name[(ui.lv - 1) / 5]), e = put_words(e, secret(ui.lv) ? "   secret" : "   "), secret(ui.lv) ? (void)0 : (void)put_number(e, (ui.lv - 1) % 5 + 1);
        write_mid(SW / 2, 62, t, 0x98d0f0);
        big_mid(SW / 2, 76, words_of(ui.lv, 0), 0xffffff, 0x60c0f0, words_wide(words_of(ui.lv, 0)) > 180 ? 1 : 2);
        if (ui.trial) { e = put_words(t, "Against the clock.  Gold: "), put_time(e, (uint32_t)(lvl.par * 5 / 4)), write_mid(SW / 2, 112, t, 0xfff0a0); }
        it_says(words_of(ui.lv, 1), 160, ui.letters, ui.t / 90 % 3);
        break;
    case U_DEMO:
        hud();
        if (ui.t / 32 & 1) write_mid(SW / 2, 20, "PRESS SPACE", 0xffffff);
        break;
    case U_PLAY:
        hud();
        if (ui.paused == 2) {
            uint32_t c = skill_paint[ui.pick];
            big_mid(SW / 2, 34, skill_name[ui.pick], 0xffffff, c, 2);
            frame(40, 164, 304, 58, 180), paragraph(54, 172, 276, skill_line[ui.pick], 0xe8f4ff, true, true);
            if (ui.t > 150 && ui.t / 24 & 1) write_mid(SW / 2, 206, "Space", 0x88b0d0);
        } else if (ui.paused) {
            const char *const m[4] = { "Carry on", "Start again", prefs.quiet ? "Hints: off" : "Hints: on", "Leave" };
            box(0, 0, SW, SH, 0x080c1c, 110), frame(96, 48, 192, 146, 190);
            big_mid(SW / 2, 58, "PAUSED", 0xffffff, 0x60c0f0, 2);
            for (int i = 0; i < 4; i++) menu_line(134, 92 + i * 20, 136, m[i], ui.sel == i, 0xa8c8e0);
            write_mid(SW / 2, 176, "He doesn't mind waiting.", 0x88b0d0);
        }
        break;
    case U_DONE: {
        frame(166, 26, 206, 186, 170);
        write_mid(269, 34, words_of(ui.lv, 0), 0x98d0f0);
        big_mid(269, 46, ui.trial ? "FINISHED" : "RESTORED", 0xffffff, 0x60c0f0, 2);
        int q = MIN(ui.t, 120);
        if (!ui.trial) {
            blit(P_CRYSTAL, 184, 78, false, 0, 0), write_at(204, 80, "Crystals", 0xc0dcf0);
            e = put_number(t, ui.crys * q / 120), *e++ = '/', put_number(e, lvl.ncrys), write_at(358 - words_wide(t), 80, t, 0xffffff);
            if (!secret(ui.lv) && !bossy(ui.lv)) {
                blit(P_SHARD, 184, 97, false, 0, 0), write_at(204, 98, "Records", 0xc0dcf0);
                for (int k = 0; k < 3; k++) blit(P_SHARD + !(wld.shards >> k & 1 && ui.t > 50 + k * 14), 312 + k * 16, 97, false, 0, 0);
            }
            write_at(204, 116, "Falls", 0xc0dcf0), put_number(t, wld.falls), write_at(358 - words_wide(t), 116, t, 0xffffff);
        }
        write_at(204, 134, "Time", 0xc0dcf0), put_time(t, (uint32_t)((int64_t)ui.steps * q / 120)), write_at(358 - words_wide(t), 134, t, ui.fresh & (ui.trial ? 4 : 2) && ui.t > 120 ? 0xfff0a0 : 0xffffff);
        if (ui.t > 150) {
            int z = ui.t < 158 ? 6 - (ui.t - 150) / 3 : 4;
            if (!ui.trial) ranks(196, 154, ui.rank, z);
            else { static const char *const m[4] = { "Try again?", "Bronze", "Silver", "Gold" }; static const uint32_t c[4] = { 0x8898b0, 0xd08850, 0xd0d8e8, 0xffd840 }; big_mid(269, 158, m[ui.medal], 0xffffff, c[ui.medal], 2); }
            if (!ui.trial && ui.got && ui.t > 230) {
                static const char *const m[4] = { "A fifth cell!", "A crystal magnet!", "A sixth cell!", "A wider spin!" };
                int k = ui.got & A_CELL5 ? 0 : ui.got & A_MAGNET ? 1 : ui.got & A_CELL6 ? 2 : 3;
                if (ui.t / 16 & 1) write_at(224, 164, m[k], 0xfff0a0);
                write_at(224, 178, "Built from crystals.", 0xc0dcf0);
            } else if (!ui.trial) {
                static const char *const m[5] = { "", "Got there.", "Very tidy.", "Splendid.", "Perfectly restored." };
                write_at(224, 170, m[ui.rank], 0xe8f4ff);
            }
            write_mid(269, 197, "Space: on   X: again", 0x88b0d0);
        }
        break;
    }
    case U_STORY: case U_CHOOSE: {
        const struct shot *q = &ui.story[MAX(0, ui.shot)];
        box(0, 0, SW, 22, 0x000000, 256), box(0, SH - 22, SW, 22, 0x000000, 256);
        if (ui.screen == U_CHOOSE) {
            frame(52, 104, 280, 108, 190), write_mid(SW / 2, 32, "What should VECTOR do?", 0xffffff);
            for (int i = 0; i < 3; i++) menu_line(92, 114 + i * 22, 226, choice_name[i], ui.sel == i, 0xa8c8e0);
            write_mid(SW / 2, 188, choice_line[ui.sel], 0xfff0c0);
            break;
        }
        int n = ui.t * 2 / 3;
        if (q->it) it_says(q->text, SH - 76, n, ui.t / 90 % 3);
        else if (q->text && q->text[0]) {
            int k = paragraph(0, 0, 330, q->text, 0, true, false);
            box(0, SH - 30 - k * 13, SW, k * 13 + 8, 0x000000, 130);
            typed(27, SH - 26 - k * 13, 330, q->text, 0xffffff, n, true);
        }
        if (ui.t > 90) write_at(SW - 14 - words_wide("Space: on   Esc: skip"), SH - 17, "Space: on   Esc: skip", 0x506080);
        break;
    }
    case U_ENDING:
        write_mid(SW / 2, 84, "THE END", 0x7888a8), big_mid(SW / 2, 102, end_name[ui.ending & 3], 0xffffff, 0x60c0f0, 2);
        if (ui.t > 90) { e = put_number(t, bits_in(me()->ending)), put_words(e, " of 3 endings found"), write_mid(SW / 2, 146, t, 0x98d0f0); }
        break;
    case U_CREDITS:
        for (int i = 0; credits[i]; i++) {
            int y = SH + i * 17 - ui.t * 2 / 5;
            if (y < -30 || y > SH) continue;
            if (credits[i][0] == '*') big_mid(SW / 2, y - 6, credits[i] + 1, 0xffffff, 0x60c0f0, 2);
            else write_mid(SW / 2, y, credits[i], 0xe8f4ff);
        }
        break;
    case U_LIBRARY: {
        big_words(16, 8, "THE NEXUS RECORDS", 0xffffff, 0xf080d0, 2);
        e = put_words(t, world_name[ui.sel / 5]), e = put_words(e, "   "), put_words(e, words_of(ui.sel + 1, 0)), write_at(18, 36, t, 0x98d0f0);
        e = put_number(t, shards_all()), put_words(e, "/36"), write_at(SW - 16 - words_wide(t), 14, t, 0xffd0f0);
        for (int i = 0; i < 3; i++) {
            bool have = s->shards[ui.sel] >> i & 1;
            frame(14, 54 + i * 52, 356, 49, 170), blit(P_SHARD + !have, 24, 70 + i * 52, false, 0, 0);
            paragraph(48, 58 + i * 52, 314, have ? words_of(ui.sel + 1, 2 + i) : "Not found yet.", have ? 0xf0e8f8 : 0x506888, false, true);
        }
        write_mid(SW / 2, 218, "Arrows: turn the page   Esc: back", 0x88b0d0);
        break;
    }
    case U_FACES:
        big_mid(SW / 2, 10, faces[ui.sel].name, 0xffffff, 0x60c0f0, 2);
        frame(34, 194, 316, 36, 170), write_mid(SW / 2, 200, faces[ui.sel].line, 0xe8f4ff), write_mid(SW / 2, 214, "Arrows: the next one   Esc: back", 0x88b0d0);
        break;
    case U_TUNES:
        big_words(16, 8, "LISTENING POST", 0xffffff, 0x60c0f0, 2);
        frame(130, 38, 240, 190, 170);
        for (int i = 0; i < TUNES - 1; i++) menu_line(160, 47 + i * 19, 200, tune_name[1 + i], ui.sel == i, 0xa8c8e0);
        write_at(16, 216, "Space: play it", 0x88b0d0);
        break;
    }
    if (ui.wipe) lids(ui.wipe);
}
static void game_first(void)
{
    if (prefs.magic != MAGIC) __builtin_memset(&prefs, 0, sizeof prefs), prefs.magic = MAGIC;
    ui.slot = MIN(prefs.last, SLOTS - 1);
    enter(U_LOGO, 0);
}
