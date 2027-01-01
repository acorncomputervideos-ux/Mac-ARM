#pragma once
/*
 * VECTOR: Beyond the Grid - the game round the rules (original): the title,
 * the story, the map, the edges of the screen, and what is kept. The program
 * (vector.c), the test and the film all go through game_step and game_draw.
 */
#include "apps/vector/art.gen.h"
#define BADGES
#include "apps/common/small.h"
#include "apps/vector/edition.h"
#include "apps/vector/world.h"
#include "apps/vector/scene.h"
#include "apps/vector/words.h"

enum { K_L = 1, K_R = 2, K_U = 4, K_D = 8, K_JUMP = 16, K_SPIN = 32, K_DASH = 64, K_POUND = 128, K_PULSE = 256, K_CL = 512, K_CR = 1024, K_PAUSE = 2048, K_BACK = 4096, K_OK = 8192 };
enum { LEVELS = 21, SLOTS = 3, MAGIC = 0x56454332, MAGIC_WAS = 0x56454331, WAS = 20, RIDE = 21 };       /* there used to be 20; the Ore Run came later, and is in the second world */
enum { NO_SHAKE = 2 };                          /* in prefs.shake */
struct slot { uint8_t used, skills, ending, seen, done[LEVELS], shards[LEVELS], medal[LEVELS]; uint16_t crys[LEVELS]; uint32_t best[LEVELS], trial[LEVELS], played; };  /* done: 0, or a rank from 1 (C) to 4 (S) */
static struct { uint32_t magic; uint8_t no_music, no_sound, shake, gold, still, back, quiet, last; struct slot s[SLOTS]; } prefs;           /* still: the eye does not turn by itself; back: Q and E the other way; quiet: no hints */
struct slot_was { uint8_t used, skills, ending, seen, done[WAS], shards[WAS], medal[WAS]; uint16_t crys[WAS]; uint32_t best[WAS], trial[WAS], played; };
struct prefs_was { uint32_t magic; uint8_t set[8]; struct slot_was s[SLOTS]; };
static void prefs_read(int32_t n)               /* so many bytes were kept: believe them, or make what they were into what they are */
{
    static struct prefs_was o;
    if (n == (int32_t)sizeof prefs && prefs.magic == MAGIC) return;
    __builtin_memcpy(&o, &prefs, sizeof o), __builtin_memset(&prefs, 0, sizeof prefs);
    if (n != (int32_t)sizeof o || o.magic != MAGIC_WAS) return;
    prefs.magic = MAGIC, __builtin_memcpy(&prefs.no_music, o.set, sizeof o.set);
    for (int i = 0; i < SLOTS; i++) {
        struct slot *a = &prefs.s[i];
        const struct slot_was *b = &o.s[i];
        a->used = b->used, a->skills = b->skills, a->ending = b->ending, a->seen = b->seen, a->played = b->played;
        for (int k = 0; k < WAS; k++) a->done[k] = b->done[k], a->shards[k] = b->shards[k], a->medal[k] = b->medal[k], a->crys[k] = b->crys[k], a->best[k] = b->best[k], a->trial[k] = b->trial[k];
    }
}
static bool dirty;                              /* there is something to keep */

/* sounds and tunes, for whoever is listening */
enum { SND_JUMP = 200, SND_DOUBLE, SND_LAND, SND_STEP, SND_SPIN, SND_DASH, SND_POUND, SND_PULSE, SND_CRYSTAL, SND_CELL, SND_SHARD, SND_SKILL, SND_CHECK, SND_EXIT, SND_HURT, SND_FALL, SND_SPRING, SND_BONK, SND_CLANG, SND_BREAK, SND_SWITCH,
       SND_OPEN, SND_WRONG, SND_CRACK, SND_SPLASH, SND_SWIM, SND_SHOT, SND_ROAR, SND_BOSS, SND_BOOM, SND_GRAV, SND_TICK, SND_YES, SND_NO, SND_CHIRP, SND_SAD, SND_CHEER, SND_HUH, SND_OW, SND_WHEE, SND_GIGGLE, SND_NULL, SND_COUNT, SND_RANK, SND_SLAM, SND_SKID, SND_YAWN, SND_SNORE, SND_SHIVER,
       SND_GRASS, SND_STONE = SND_GRASS + 2, SND_WOOD = SND_STONE + 2, SND_IRON = SND_WOOD + 2, SND_GLASS = SND_IRON + 2, SND_SAND = SND_GLASS + 2, SND_ROLL = SND_SAND + 2, SND_TRACK = SND_ROLL + 2, SND_RISE, SND_LAST = SND_RISE + 7 };  /* two of each, for two feet */
enum { TUNE_NONE, TUNE_TITLE, TUNE_W1, TUNE_W2, TUNE_W3, TUNE_W4, TUNE_BOSS, TUNE_NULL, TUNE_END, TUNE_QUIET, TUNE_FILM, TUNE_CART, TUNES };
static void play_sound(int id);
static int pad_kind(void);                      /* what he is steered with: 0 the keyboard, 1 a controller, 2 one with a cross and a circle on it */
static void pad_shake(int strong, int weak, int ms);
static void play_music(int id);

enum { U_LOGO, U_TITLE, U_MENU, U_SLOTS, U_MAP, U_LEVELS, U_BRIEF, U_PLAY, U_DONE, U_STORY, U_CHOOSE, U_ENDING, U_CREDITS, U_LIBRARY, U_BONUS, U_FACES, U_TUNES, U_OPTIONS, U_DEMO, U_FILM };
static struct {
    int screen, t, sel, wipe, to, arg, was;     /* wipe: how far the lids are shut, up to LIDS and back */
    int world, lv, slot, trial, paused, pick, next, before;     /* next: where to go after a story */
    int shot, letters, say, say_n, quiet, got, gott, chain, chaint, bossbar, fresh, ending;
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
static const uint8_t the_way[LEVELS] = { 1, 2, 3, 4, 5, 6, 7, 8, RIDE, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20 }, world_at[5] = { 0, 5, 11, 16, 21 };    /* in what order; where each world begins */
static int world_of(int lv) { return lv == RIDE ? 1 : (lv - 1) / 5; }
static int row_of(int lv) { int k = 0; while (the_way[k] != lv) k++; return k - world_at[world_of(lv)]; }
static int rows(int w) { return world_at[w + 1] - world_at[w]; }
static int level_at(int w, int row) { return the_way[world_at[w] + row]; }
static bool secret(int lv) { return lv % 5 == 0; }
static bool bossy(int lv) { return lv % 5 == 4; }
enum { RECORDS = 39 };
static int row_high(int w) { return rows(w) > 5 ? 20 : 24; }
static int bits_in(int v) { int n = 0; while (v) n += v & 1, v >>= 1; return n; }
static int crys_in(int lv) { static int16_t n[LEVELS + 1]; if (!n[lv]) { static struct level q; const uint8_t *e = levels_data + 4 + 8 * (lv - 1); level_read(&q, levels_data + sm32(e), sm32(e + 4)); n[lv] = (int16_t)q.ncrys; } return n[lv]; }
static int crys_all(void) { int n = 0; for (int i = 0; i < LEVELS; i++) n += me()->crys[i]; return n; }
static int crys_most(void) { int n = 0; for (int i = 1; i <= LEVELS; i++) n += crys_in(i); return n; }
static int shards_in(int world) { int n = 0; for (int i = 0; i < rows(world); i++) n += bits_in(me()->shards[level_at(world, i) - 1]); return n; }
static int shards_all(void) { return shards_in(0) + shards_in(1) + shards_in(2) + shards_in(3); }
static bool world_open(int w) { return !w || me()->done[w * 5 - 2]; }
static bool level_open(int lv)
{
    int w = world_of(lv), k = row_of(lv);       /* nobody has to have been down the mine: he may have been past it before it was there */
    return world_open(w) && (secret(lv) ? shards_in(w) >= 9 : !k || me()->done[level_at(w, k - 1) - 1] || (lv == 9 && me()->done[7]));
}
static int upgrades(void) { int n = crys_all(); return (n >= 100) * A_CELL5 | (n >= 250) * A_MAGNET | (n >= 450) * A_WIDE | (n >= 700) * A_CELL6; }
static bool bonus_open(void) { return me()->ending != 0; }
static bool everything(void)
{
    if (crys_all() < crys_most() || shards_all() < RECORDS) return false;
    for (int i = 0; i < LEVELS; i++) if (!me()->done[i]) return false;
    return true;
}

/* ---- getting about ---- */
enum { CARD = 190, PRINT = 330 };               /* how long the first two screens stay */
static void enter(int screen, int arg);
static void shot_start(void);
static void show_ready(void);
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
    him.ride = lvl.ride, him.rock = him.rocked = him.rolled = 0, him.away = false, him.act = him.dim = him.moodt = him.lean = him.tilt = him.squash = him.squashv = 0, him.lx = him.ly = 0, him.idle = 0, him.skid = him.teeter = him.shake = him.dizzy = him.about = him.facing = 0, lurking = false, sunk = 0;
    him.gold = prefs.gold && bonus_open();
    guest.on = guest.only = false, cam.set = false, cam.shake = 0, ui.say_n = 0;
}
static void tune_for(int lv) { play_music(lv == 19 ? TUNE_NULL : lv == RIDE ? TUNE_CART : bossy(lv) ? TUNE_BOSS : TUNE_W1 + world_of(lv)); }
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
    him.ride = 0, him.away = kind != 0, guest.on = false, wld.ground = 1, wld.on = 1, him.idle = 0, him.act = 0, him.dim = 0;
}
static void enter(int screen, int arg)
{
    lurking = false;
    ui.was = ui.screen, ui.screen = screen, ui.t = 0, ui.paused = 0, ui.page = 0;
    switch (screen) {
    case U_LOGO: play_music(TUNE_NONE); break;
    case U_FILM: play_music(TUNE_FILM); break;
    case U_TITLE: scene_load(2), wld.ground = 1, play_music(TUNE_TITLE), ui.pick = arg; break;      /* 1: straight out of the light */
    case U_MENU: if (ui.was != U_TITLE) scene_load(2), wld.ground = 1; ui.sel = arg, play_music(TUNE_TITLE); break;
    case U_SLOTS: ui.sel = ui.slot, ui.pick = 0; break;
    case U_MAP: ui.world = arg, ui.pick = 0, scene_load(ui.world * 5 + 1), him.away = true, play_music(TUNE_W1 + ui.world); break;
    case U_LEVELS: ui.lv = arg, ui.world = world_of(arg), ui.sel = row_of(arg), scene_load(level_open(arg) ? arg : ui.world * 5 + 1), him.away = true, play_music(TUNE_W1 + ui.world); break;
    case U_BRIEF: ui.lv = arg, ui.letters = 0, scene_load(arg), world_start(&lvl, &wld, me()->skills | upgrades()), him.away = true, show_ready(), tune_for(arg); break;
    case U_DEMO: case U_PLAY:
        scene_load(ui.lv), cam.set = false;
        world_start(&lvl, &wld, screen == U_DEMO ? 0 : me()->skills | upgrades());
        for (int i = 0; i < lvl.nthing; i++) if (lvl.thing[i].kind == T_SKILL && wld.skills >> lvl.thing[i].arg & 1) wld.got[i / 32] |= 1u << (i % 32);
        show_ready();
        ui.steps = 0, ui.quiet = 700, ui.chaint = 0, ui.got = 0, ui.gott = 0, tune_for(ui.lv);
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
        if (ui.lv < 19) tell_story(s[world_of(ui.lv)], U_MAP, world_of(ui.lv) + 1);
        else tell_story(story_choose, U_CHOOSE, 0);
    } else if (!ui.trial && ui.lv == 19) {
        tell_story(story_choose, U_CHOOSE, 0);
    } else if (!ui.trial && !secret(ui.lv) && !bossy(ui.lv)) {
        go_to(U_LEVELS, level_at(world_of(ui.lv), row_of(ui.lv) + 1));
    } else go_to(U_LEVELS, ui.lv);
}

/* ---- what happens to him, seen and heard ---- */
static void habits(int fast, uint32_t e)        /* what he does when nobody has told him to do anything */
{
    const struct world *w = &wld;
    V at = VV(w->x >> 4, w->y >> 4, w->z >> 4);
    static int was_fast, wet_was;
    /* he can't stop dead, or turn on a sixpence, without his heels */
    int off = fast > 330 ? ABS(turn_to(w->yaw, fatan(w->vx, w->vz))) : 0;
    bool firm = w->ground && !w->dash && !w->spin && !w->stun && !w->wet && !w->pound;
    int before = him.skid;
    if (firm && off > 17000) him.skid = 7;
    else if (firm && was_fast > 620 && was_fast - fast > 100) him.skid = 108;
    else if (him.skid > 100) { if (--him.skid == 100) him.skid = 0; }
    else if (him.skid) him.skid--;
    if (!firm) him.skid = 0;
    if (him.skid && !before) play_sound(SND_SKID);
    if (him.skid && w->time % 2 == 0 && fast > 200) burst(B_PUFF, at, 2, 12, 60, 0xd8d0c0, 18, 0, 0);
    was_fast = fast;
    /* the edge */
    him.idle = w->ground && fast < 60 && !w->done ? him.idle + 1 : 0;
    int32_t h;
    bool edge = false;
    if (firm && him.idle > 8 && him.idle < NOD) for (int k = -1; k <= 1 && !edge; k++) edge = under(&lvl, w, w->x + (900 * fsin(w->yaw + k * 9000) >> 14), w->y + P / 2, w->z + (900 * fcos(w->yaw + k * 9000) >> 14), &h) < 0;
    if (edge) { if (++him.teeter == 4) play_sound(SND_HUH); him.mood = MOOD_WIDE, him.moodt = 4; }
    else him.teeter = 0;
    /* out of the water: once round the houses */
    if (wet_was && !w->wet) wet_was = 2;
    else if (w->wet) wet_was = 1;
    if (wet_was == 2 && firm) wet_was = 0, him.shake = 40, play_sound(SND_SHIVER);
    if (him.shake) {
        him.shake--;
        for (int k = 0; k < 2; k++) bit_add(B_GLOW, VV(at.x, at.y + 200 + fl_rand(160), at.z), VV(fl_rand(81) - 40, fl_rand(34), fl_rand(81) - 40), 34, 0, 0xb0f0ff, 26, 3, 0);
    }
    if (him.dizzy) { him.dizzy--; if (him.dizzy % 6 == 0) bit_add(B_STAR, VV(at.x + (fsin(him.dizzy * 2600) >> 7), at.y + 480, at.z + (fcos(him.dizzy * 2600) >> 7)), VV(0, 2, 0), 60, 0, 0xffe080, 16, 0, 0); }
    if (w->cells == 1 && !w->down && w->time % 34 == 0) bit_add(B_PUFF, VV(at.x, at.y + 330, at.z), VV(fl_rand(9) - 4, 14, fl_rand(9) - 4), 46, 3, 0x605c58, 44, 0, 0);
    /* left to himself */
    if (him.act == ACT_DOZE && !him.idle) {     /* what? what? */
        him.act = ACT_NONE, him.squash = -700, him.squashv = -80, him.mood = MOOD_WIDE, him.moodt = 70;
        if (!(e & E_HURT)) play_sound(SND_OW);
    }
    int k = him.teeter ? 0 : him.idle;
    him.facing = him.about ? him.facing + turn_to(w->yaw + him.facing, cam.yaw + 32768) : turn_to(w->yaw, cam.yaw + 32768);
    him.about = k > 470 ? MIN(256, him.about + 9) : MAX(0, him.about - 40);
    if (k == 262) play_sound(SND_HUH), him.mood = MOOD_WIDE, him.moodt = 50;
    if (k == 530) play_sound(SND_CHIRP), him.mood = MOOD_HAPPY, him.moodt = 150;
    if (k == 830) him.mood = MOOD_CROSS, him.moodt = 200;
    if (k == 1140) play_sound(SND_YAWN), him.mood = MOOD_SHUT, him.moodt = 100;
    if (k > 1390 && k < 1550 && k % 40 == 0) play_sound(SND_COUNT);
    if (k == 1562) him.mood = MOOD_HAPPY, him.moodt = 70, play_sound(SND_CRYSTAL), burst(B_STAR, VV(at.x + (fsin(w->yaw) >> 7), at.y + 330, at.z + (fcos(w->yaw) >> 7)), 3, 8, 110, 0xe0ffff, 24, 0, 0);
    if (k >= 1650 && k < 1950) him.mood = MOOD_HAPPY, him.moodt = 2;
    if (k == 1650 || k == 1800) play_sound(SND_GIGGLE);
    if (k >= NOD) {
        him.act = ACT_DOZE, him.mood = k < NOD + 90 ? MOOD_SLEEPY : MOOD_SHUT, him.moodt = 2;
        if ((k - NOD) % 192 == 120) play_sound(SND_SNORE);
        if ((k - NOD) % 48 == 20) bit_add(B_RING, VV(at.x, at.y + 380, at.z), VV(4, 9, 0), 24, 1, 0x70a0d0, 50, 0, 0);
    }
}
static void feel(int strong, int weak, int ms) { if (prefs.shake != NO_SHAKE && ui.screen == U_PLAY) pad_shake(strong, weak, ms); }
/* what it sounds like to walk on that */
static int underfoot(const struct world *w)
{
    static const uint16_t of[30] = { SND_STONE, SND_GRASS, SND_STONE, SND_STONE, SND_WOOD, SND_WOOD, SND_STONE, SND_WOOD, SND_STONE, SND_IRON, SND_IRON, SND_IRON, SND_IRON, SND_STONE, SND_IRON, SND_IRON, SND_GLASS, SND_STONE,
        SND_STONE, SND_SAND, SND_GLASS, SND_STONE, SND_IRON, SND_SAND, SND_GLASS, SND_STONE, SND_GLASS, SND_IRON, SND_WOOD, SND_WOOD };
    int s = w->on >= 0 && w->on < lvl.nbox ? lvl.box[w->on].style : 0;
    return s < 30 ? of[s] : SND_STONE;
}
static void riding(uint32_t e)                  /* what a cart does by itself */
{
    struct world *w = &wld;
    static int roll, was;
    V at = VV(w->x >> 4, (w->y >> 4) + 20, w->z >> 4);
    him.idle = 0, him.rolled = (him.rolled + (int)((int64_t)w->v * 10430 / (62 * 16))) & 65535;
    him.ride = w->ground ? MAX(1, him.ride - 40) : MIN(257, him.ride + 16);
    if (w->ground && w->v > 200 && !w->down && --roll <= 0) play_sound(SND_ROLL + fl_rand(2)), roll = 34 + fl_rand(20);
    if (w->ground && w->v > 200 && w->time % 9 == 0) feel(24, w->v > CART + 200 ? 60 : 24, 170);
    if (w->ground && fl_rand(26) == 0 && w->v > 600) him.rocked += fl_rand(2) ? 170 : -170, him.squashv += 26;
    if (e & E_LAND) {
        him.rocked += 700, play_sound(SND_TRACK), feel(200, 120, 150), cam.shake = MAX(cam.shake, 7);
        for (int s = -1; s <= 1; s += 2) burst(B_STAR, VV(at.x + (fcos(w->yaw) * s * 118 >> 14), at.y, at.z - (fsin(w->yaw) * s * 118 >> 14)), 6, 44, 70, 0xffc050, 22, 3, 0);
    }
    if (e & (E_JUMP | E_BONK)) him.rocked -= 520;
    him.rocked += -him.rock / 9 - him.rocked / 7, him.rock += him.rocked;
    if (w->ground && w->v > CART + 250 && w->time % 2 == 0) {           /* sparks, going down */
        int s = w->time % 4 ? 1 : -1;
        bit_add(B_STAR, VV(at.x + (fcos(w->yaw) * s * 118 >> 14), at.y, at.z - (fsin(w->yaw) * s * 118 >> 14)), VV((w->vx >> 5) + fl_rand(31) - 15, 14 + fl_rand(24), (w->vz >> 5) + fl_rand(31) - 15), 54, -2, 0xffb040, 20, 3, 0);
    }
    if (!was && w->down) him.ride = 1;
    was = w->down;
    if (e & E_JUMP && fl_rand(4) == 0) play_sound(SND_WHEE);
}
static void events(void)
{
    struct world *w = &wld;
    uint32_t e = w->events;
    V at = VV(w->x >> 4, w->y >> 4, w->z >> 4), mid = VV(at.x, at.y + 240, at.z);
    static const struct { uint32_t e; int s; } loud[] = {
        { E_JUMP, SND_JUMP }, { E_DOUBLE, SND_DOUBLE }, { E_SPRING | E_EXIT, SND_WHEE }, { E_HURT, SND_OW }, { E_SHARD | E_SKILL | E_OPEN, SND_CHEER }, { E_CHECK | E_CELL, SND_GIGGLE }, { E_FALL, SND_SAD }, { E_LAND, SND_LAND }, { E_CELL, SND_CELL }, { E_SHARD, SND_SHARD }, { E_SKILL, SND_SKILL }, { E_CHECK, SND_CHECK }, { E_EXIT, SND_EXIT }, { E_HURT, SND_HURT }, { E_FALL, SND_FALL },
        { E_SPRING, SND_SPRING }, { E_SPIN, SND_SPIN }, { E_DASH, SND_DASH }, { E_STAMP, SND_POUND }, { E_PULSE, SND_PULSE }, { E_BONK, SND_BONK }, { E_BREAK, SND_BREAK }, { E_SWITCH, SND_SWITCH }, { E_OPEN, SND_OPEN }, { E_CRACK, SND_CRACK }, { E_SPLASH, SND_SPLASH },
        { E_SHOT, SND_SHOT }, { E_ROAR, SND_ROAR }, { E_BOSS, SND_BOSS }, { E_BOOM, SND_BOOM }, { E_WRONG, SND_WRONG }, { E_CLANG, SND_CLANG }, { E_GRAV, SND_GRAV }, { E_SWIM, SND_SWIM } };
    for (int i = 0; i < (int)ARRAY_SIZE(loud); i++) if (e & loud[i].e) play_sound(loud[i].s);
    static const struct { uint32_t e; uint8_t strong, weak; int16_t ms; } felt[] = {      /* the hardest first; only the first of them is felt */
        { E_BOOM, 255, 255, 900 }, { E_BOSS, 255, 160, 380 }, { E_HURT, 220, 180, 300 }, { E_FALL, 160, 60, 260 }, { E_STAMP, 230, 90, 200 }, { E_ROAR, 150, 90, 600 }, { E_CLANG, 90, 200, 140 }, { E_BONK, 140, 170, 130 }, { E_BREAK, 90, 140, 110 },
        { E_CRACK, 40, 90, 160 }, { E_GRAV, 120, 60, 300 }, { E_SPRING, 100, 120, 130 }, { E_DASH, 60, 110, 120 }, { E_SHARD | E_SKILL | E_CHECK | E_EXIT, 0, 120, 220 }, { E_SPLASH, 50, 50, 140 }, { E_PULSE, 0, 80, 110 }, { E_SPIN, 0, 60, 80 } };
    for (int i = 0; i < (int)ARRAY_SIZE(felt); i++) if (e & felt[i].e) { feel(felt[i].strong, felt[i].weak, felt[i].ms); break; }
    if (e & E_JUMP) burst(B_PUFF, at, 4, 14, 60, 0xe0e0d8, 18, 0, 0);
    if (e & E_DOUBLE) bit_add(B_RING, at, VV(0, 0, 0), 60, 22, 0x60c8ff, 18, 0, 0), burst(B_STAR, at, 5, 20, 70, 0x80e0ff, 20, 1, 0);
    if (e & E_LAND && !lvl.ride) play_sound(underfoot(w)), burst(B_PUFF, at, 5, 16, 70, 0xd8d0c0, 18, 0, 0);
    if (e & E_CRYSTAL) {                        /* one after another, they go up the scale; and off to be counted */
        him.trail = him.trailt ? him.trail + 1 : 0, him.trailt = 70;
        play_sound(him.trail ? SND_RISE + (him.trail < 8 ? him.trail - 1 : 5 + (him.trail & 1)) : SND_CRYSTAL);
        burst(B_STAR, mid, 5, 22, 80, 0x70d8ff, 22, 1, 0);
        for (int i = 0; i < (int)ARRAY_SIZE(him.fly); i++) if (!him.fly[i]) { him.fly[i] = 1; break; }
        if (him.trail == 9) him.mood = MOOD_HAPPY, him.moodt = 60, play_sound(SND_GIGGLE);
    }
    if (him.trailt) him.trailt--;
    for (int i = 0; i < (int)ARRAY_SIZE(him.fly); i++) if (him.fly[i] && ++him.fly[i] > FLIES) him.fly[i] = 0, him.counted = 8;
    if (him.counted) him.counted--;
    if (e & E_BONK && w->chain > 1) {
        play_sound(SND_RISE + MIN(w->chain - 2, 6)), ui.chain = w->chain, ui.chaint = 80;
        bit_add(B_RING, at, VV(0, 4, 0), 90, 30, 0xffe080, 22, 0, 0);
        if (w->chain >= 3) him.mood = MOOD_HAPPY, him.moodt = 70;
    }
    if (w->swift && w->time % 2 == 0) bit_add(B_GLOW, mid, VV(0, 0, 0), 120, -5, 0x60c0ff, 14, 0, 0);
    if (e & E_CELL) burst(B_STAR, mid, 12, 26, 90, 0x60ff90, 30, 1, 0), him.mood = MOOD_HAPPY, him.moodt = 60;
    if (e & E_SHARD) burst(B_STAR, mid, 22, 34, 120, 0xff80e0, 46, 1, 0), bit_add(B_RING, at, VV(0, 6, 0), 80, 30, 0xff70d0, 34, 0, 0), him.mood = MOOD_HAPPY, him.moodt = 110, ui.got = 1, ui.gott = 170;
    if (e & E_CHECK) burst(B_STAR, VV(at.x, at.y + 300, at.z), 14, 30, 110, 0x60e8ff, 40, 0, 0), him.mood = MOOD_HAPPY, him.moodt = 70, ui.got = 2, ui.gott = 110;
    if (e & E_HURT) burst(B_STAR, mid, 10, 34, 100, 0xffd060, 24, 2, 0), cam.shake = 14;
    if (e & E_SPRING) bit_add(B_RING, at, VV(0, 0, 0), 120, 34, 0xffa0d0, 20, 0, 0), him.mood = MOOD_WIDE, him.moodt = 40;
    if (e & E_STAMP) bit_add(B_RING, VV(at.x, at.y + 20, at.z), VV(0, 0, 0), 100, 70, 0xffc080, 18, 0, 0), burst(B_PUFF, at, 10, 34, 110, 0xd0c4b0, 26, 0, 0), cam.shake = 16;
    if (e & E_BONK) burst(B_CHUNK, VV(at.x + (fsin(w->yaw) >> 6), at.y + 200, at.z + (fcos(w->yaw) >> 6)), 7, 54, 50, 0xd0a080, 40, 6, X_RUST), burst(B_STAR, mid, 6, 40, 120, 0xffe080, 20, 1, 0), cam.shake = MAX(cam.shake, 6);
    if (e & E_BREAK) {
        V b = mid;
        int tex = X_RUST;
        if (w->hitby < 255 && w->hitby < lvl.nbox) b = VV(lvl.box[w->hitby].x >> 4, (lvl.box[w->hitby].top >> 4) - 200, lvl.box[w->hitby].z >> 4), tex = lvl.box[w->hitby].flags & F_CRACK ? X_CRACK : X_PLANK;
        else if (lvl.boss >= 0) b = VV((w->b.x >> 4) + fl_rand(1400) - 700, (w->b.y >> 4) + fl_rand(1100), (w->b.z >> 4) + fl_rand(1400) - 700), burst(B_GLOW, b, 6, 30, 500, 0xffa040, 26, 0, 0), cam.shake = 12;
        burst(B_CHUNK, b, 12, 60, 90, 0xffffff, 50, 6, tex), burst(B_PUFF, b, 5, 20, 140, 0xc0a880, 24, 0, 0);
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
    if (lvl.ride) riding(e);
    if (w->ground && !lvl.ride) him.step = (him.step + fast * 15 / 4) & 0xffffff;
    if (w->ground && !lvl.ride && fast > 200 && (was >> 15) != (him.step >> 15)) {
        play_sound(underfoot(w) + (him.step >> 15 & 1)), him.steps++ % 4 ? (void)0 : play_sound(SND_STEP);
        if (!w->wet) burst(B_PUFF, at, 1, 8, 44, 0xd0c8b8, 14, 0, 0);
    }
    static int turned_from;
    int spun = turn_to(turned_from, w->yaw);
    turned_from = w->yaw, him.lean += (MAX(-2400, MIN(2400, spun * 2)) * MIN(256, fast / 3) / 256 - him.lean) / 6;
    /* what he weighs: he gives when he lands, comes back a little past it, and is still */
    static int32_t was_vy, was_fast;
    if (e & (E_LAND | E_STAMP)) {
        int hard = MIN(3300, -was_vy);
        him.squashv += hard / (w->wet ? 16 : 7);
        if (hard > 2200) feel(hard >= 3000 ? 190 : 110, 50, 110), cam.shake = MAX(cam.shake, 6), burst(B_PUFF, at, 6, 30, 90, 0xd8d0c0, 20, 0, 0);
        if (hard >= 3000 && e & E_LAND && !w->wet && !lvl.ride) him.dizzy = 60;
    }
    if (e & (E_JUMP | E_DOUBLE | E_SPRING)) him.squash = -500, him.squashv = -60;
    him.squashv += -him.squash / 7 - him.squashv / 4, him.squash += him.squashv;
    if (ABS(him.squash) < 12 && ABS(him.squashv) < 12) him.squash = him.squashv = 0;
    him.tilt += (MAX(-3000, MIN(3000, w->ground && !lvl.ride ? (fast - was_fast) * 44 : 0)) - him.tilt) / 5, was_vy = w->vy, was_fast = fast;
    for (int i = 0; i < lvl.nfoe; i++) {        /* and what they weigh */
        const struct foedef *d = &lvl.foe[i];
        const struct foe *f = &w->foe[i];
        V p = VV(f->x >> 4, f->y >> 4, f->z >> 4);
        if (ABS(p.x - at.x) + ABS(p.z - at.z) > U(24)) continue;
        if (d->kind == C_HOP && !f->state && !f->stun && w->time && !hop_at(d, w->time, i) && hop_at(d, w->time - 1, i)) burst(B_PUFF, p, 5, 20, 70, 0xd0c8b8, 16, 0, 0);
        if (d->kind == C_SHELL && !f->state && !f->stun && (d->a || d->b) && ((w->time * 1300 + 16384) >> 15) != (((w->time - 1) * 1300 + 16384) >> 15)) burst(B_PUFF, p, 2, 14, 80, 0xd0c8b8, 14, 0, 0);
        if (d->kind == C_CHARGER && !f->state && w->time % 6 == 0 && ABS(f->vx) + ABS(f->vz) > 300) burst(B_PUFF, p, 1, 8, 60, 0xd0c8b8, 16, 0, 0);
        if (f->state && f->t == 1 && !f->vx && !f->vz) burst(B_PUFF, p, 8, 34, 80, 0xe0d8c8, 18, 0, 0), cam.shake = MAX(cam.shake, 8);
    }
    if (him.moodt) him.moodt--;
    if (!lvl.ride) habits(fast, e);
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
#include "apps/vector/film.h"
static void show_ready(void) { __builtin_memset(&scene, 0, sizeof scene), scene.seen = ui.trial, lurking = lvl.boss >= 0 && !scene.seen; }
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
/* A controller's sticks, when there is one: -256 to 256 from side to side and
 * from up to down, the slack in the middle taken out. tick() fills them in. */
static struct { int x, y, turn; } stick;
static void stick_read(const int16_t k[4])
{
    enum { SLACK = 6000, FULL = 30000 };
    int far = fsqrt((int64_t)k[0] * k[0] + (int64_t)k[1] * k[1]), much = MIN(256, MAX(0, far - SLACK) * 256 / (FULL - SLACK));
    stick.x = much ? k[0] * much / far : 0, stick.y = much ? k[1] * much / far : 0;
    int t = MIN(256, MAX(0, ABS(k[2]) - SLACK) * 256 / (FULL - SLACK));
    t = (t * t / 256 + t) / 2, stick.turn = k[2] < 0 ? -t : t;      /* finely near the middle */
}
static int turning(int held)
{
    int t = stick.turn ? stick.turn * 120 / 256 : (!!(held & K_CR) - !!(held & K_CL)) * 110;
    return prefs.back ? -t : t;
}
static void play_step(int held, int press)
{
    struct world *w = &wld;
    struct in in = { 0, 0, 0 };
    if (scene.t) { entrance_step(press); return; }
    if (scene.stop) { scene.stop--, scene.pend |= press; return; }
    press |= scene.pend, scene.pend = 0;
    int dx = !!(held & K_R) - !!(held & K_L), dz = !!(held & K_U) - !!(held & K_D);
    if (dx || dz) in.ang = (fatan(dx, dz) + cam.yaw) & 65535, in.go = 256;
    if (stick.x || stick.y)                     /* any way at all, and as fast as it is pushed */
        in.ang = (fatan(stick.x, -stick.y) + cam.yaw) & 65535, in.go = MIN(256, 64 + fsqrt((int64_t)stick.x * stick.x + (int64_t)stick.y * stick.y) * 7 / 8);
    held |= press;
    in.keys = !!(held & K_JUMP) * IN_JUMP | !!(held & K_SPIN) * IN_SPIN | !!(held & K_DASH) * IN_DASH | !!(held & K_POUND) * IN_POUND | !!(held & K_PULSE) * IN_PULSE;
    if (ui.screen == U_DEMO) {
        const uint8_t *d = demo_data + ui.steps * 4;                /* which way; how hard, and the buttons */
        if ((uint32_t)ui.steps * 4 + 4 > demo_len) { go_to(U_TITLE, 0); in = (struct in){ 0, 0, 0 }; }
        else in = taped(d);
    }
    if (scene.over) {                            /* the last blow: slowly, and then not */
        scene.over++;
        if (scene.over > 256) scene.over = 0;
        else if (scene.over < 56 && scene.over % 4) { bits_step(), cam_step(&lvl, w, 0, true); return; }
        if (ui.screen == U_PLAY && scene.over < 210) in = (struct in){ 0, 0, 0 };
    }
    if (ui.screen == U_DEMO || ui.t > 20) {
        int slept = w->b.state;
        world_step(&lvl, w, &in);
        if (!w->done) ui.steps++;
        if (lvl.boss >= 0 && !slept && w->b.state && !scene.seen) scene.t = 1, scene.seen = true, lurking = false, w->events &= ~(uint32_t)E_ROAR, him.lean = him.tilt = 0;
        if (lvl.boss >= 0 && slept < 98 && w->b.state == 98) scene.over = 1, scene.was = cam.yaw;
        scene.stop = w->events & E_BOSS ? 7 : w->events & E_BONK ? 3 : 0;
    }
    events(), bits_step(), remarks();
    cam_step(&lvl, w, turning(held), prefs.still);
    if (ui.gott) ui.gott--;
    if (ui.chaint) ui.chaint--;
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
        if (t == 510) him.act = ACT_LOOK, play_sound(SND_HUH);
        if (t == 560) play_sound(SND_GIGGLE);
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
static int options_n(void) { return 7; }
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
    if (ui.screen != U_PLAY && ui.screen != U_STORY && ui.screen != U_DEMO && ui.screen != U_DONE && ui.screen != U_FILM) {
        wld.time++;
        if (him.blink) him.blink--; else him.blink = 130 + fl_rand(160);
        if (him.moodt) him.moodt--;
        bits_step();
    }
    if (me()->used && ui.screen == U_PLAY && !ui.paused && ui.ticks % 60 == 0) me()->played++;
    switch (ui.screen) {
    case U_LOGO:
        if (ui.t == 30) play_sound(SND_RANK);
        if (ui.t < CARD && (ok || back)) ui.t = CARD;
        else if (ui.t >= CARD + PRINT || ok || back) enter(U_FILM, 0);
        break;
    case U_FILM: film_step(press); break;
    case U_TITLE:
        him.idle = ui.t;
        if (ui.t % 420 == 200) him.mood = ui.t / 420 % 2 ? MOOD_HAPPY : MOOD_WIDE, him.moodt = 80, play_sound(ui.t / 420 % 2 ? SND_GIGGLE : SND_HUH);
        him.lx = fsin(ui.t * 90) >> 2;
        if (ok) play_sound(SND_YES), enter(U_MENU, 0);
        else if (ui.t > 1500 && demo_len) {     /* its own film, and then him, and round again */
            static int turn;
            if (++turn % 2) ui.lv = 1, ui.trial = 0, go_to(U_DEMO, 0);
            else play_music(0), go_to(U_FILM, 0);
        }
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
            int k = 0;
            while (!bossy(level_at(ui.world, k)) && me()->done[level_at(ui.world, k) - 1]) k++;
            play_sound(SND_YES), go_to(U_LEVELS, level_at(ui.world, k));
        }
        break;
    }
    case U_LEVELS: {
        int was = ui.sel;
        choose(press, rows(ui.world));
        int lv = level_at(ui.world, ui.sel);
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
        if (back) { go_to(U_LEVELS, ui.lv); break; }
        wld.time++, bits_step();
        if (ui.wipe) break;
        if (ok && ui.t > 12 && ui.t < FLY - 30) ui.t = FLY - 30;
        if (ui.t == 34) play_sound(SND_SLAM);
        if (ui.t >= FLY - 6 && him.away) {      /* and there he is */
            him.away = false, him.squash = 900, him.mood = MOOD_HAPPY, him.moodt = 60, wld.ground = 1;
            burst(B_STAR, VV(wld.x >> 4, (wld.y >> 4) + 180, wld.z >> 4), 16, 50, 160, 0x70d8ff, 34, 0, 0), play_sound(SND_CHIRP);
        }
        him.squash = him.squash * 7 / 8;
        if (ui.t >= FLOWN) enter(U_PLAY, 0), ui.t = 1000;       /* he is standing in it already */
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
        if (ui.t == 185) play_sound(ui.rank > 2 || ui.trial ? SND_CHEER : SND_CHIRP);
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
            do ui.sel = (ui.sel + LEVELS + sway_of(press & K_L, press & K_R)) % LEVELS; while (secret(the_way[ui.sel]) || bossy(the_way[ui.sel]));
            play_sound(SND_TICK);
        }
        if (secret(the_way[ui.sel]) || bossy(the_way[ui.sel])) ui.sel = 0;
        if (back || ok) go_to(U_MENU, 1);
        break;
    case U_BONUS:
        him.idle = ui.t;
        choose(press, 3);
        if (back) enter(U_MENU, 2);
        if (ok && !bonus_open()) play_sound(SND_NO);
        else if (ok) {
            play_sound(SND_YES);
            if (ui.sel == 0) go_to(U_FACES, 0);
            if (ui.sel == 1) go_to(U_TUNES, 0);
            if (ui.sel == 2) { if (everything()) prefs.gold = !prefs.gold, him.gold = prefs.gold, dirty = true; else play_sound(SND_NO); }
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
            else if (ui.sel == 5) prefs.shake = prefs.shake == NO_SHAKE ? 0 : NO_SHAKE, dirty = true, prefs.shake ? pad_shake(0, 0, 0) : pad_shake(160, 120, 250);
            else if (ok) enter(U_MENU, 3);
            play_sound(SND_TICK);
        }
        break;
    }
}

/* ---- the edges of the screen ---- */
static void frame(int x, int y, int w, int h, int dark)         /* where words go: a plain dark plate with a fine line round it */
{
    box(x, y, w, h, 0x060810, dark);
    box(x, y, w, 1, 0xb8c0cc, 150), box(x, y + h - 1, w, 1, 0x505866, 150), box(x, y + 1, 1, h - 2, 0xb8c0cc, 150), box(x + w - 1, y + 1, 1, h - 2, 0x505866, 150);
}
enum { YELLOW = 0xffcc18, ORANGE = 0xe25414, CREAM = 0xfafaf4, GREY = 0xa4acb8 };
static const char *const press_go[3] = { "PRESS SPACE", "PRESS A", "PRESS X" };
/* the keys and the buttons, as they are: 1 jump, 2 spin, 3 dash, 4 pound, 5 pulse, 6 look round, 7 go, 8 back */
static int badge(int which, int x, int y, bool draw)
{
    static const char *const say_it[3][9] = { { "", "Space", "X", "C", "V", "F", "Q E", "Arrows", "Esc" }, { "", "A", "X", "B", "LT", "Y", "LB RB", "Stick", "Back" }, { "", "", "", "", "L2", "", "L1 R1", "Stick", "Share" } };
    static const uint32_t paint[3][9] = { { 0 }, { 0, 0x3c9c34, 0x2c68d0, 0xcc3428, 0, 0xc89008, 0, 0, 0 }, { 0, 0x7cb0f8, 0xf090c8, 0xf86858, 0, 0x50d8a8, 0, 0, 0 } };
    int kind = pad_kind(), round = kind && paint[kind][which] != 0;
    const char *s = say_it[kind][which];
    int tw = 0;
    for (const char *q = s; *q; q++) tw += pic_of(P_FONT + *q - 32).w;
    int w = round ? 13 : MAX(13, tw + 7);
    if (!draw) return w;
    if (round) {                                /* a round one, lit from above */
        static const uint8_t in[13] = { 4, 2, 1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 4 };
        uint32_t c = kind == 1 ? paint[1][which] : 0x282c3c;
        for (int j = 0; j < 13; j++) box(x + in[j], y + j, 13 - 2 * in[j], 1, 0x080a14, 256);
        for (int j = 1; j < 12; j++) box(x + in[j] + 1, y + j, 11 - 2 * in[j], 1, j < 4 ? mixed(c, 0xffffff, 90) : j > 8 ? mixed(c, 0x000000, 70) : c, 256);
        c = paint[2][which];
        if (kind == 2) for (int j = -3; j <= 3; j++) for (int k = -3; k <= 3; k++) {
            bool on = which == 1 ? ABS(j) == ABS(k) : which == 2 ? MAX(ABS(j), ABS(k)) == 3 : which == 3 ? j * j + k * k >= 7 && j * j + k * k <= 11 : j == 2 ? true : j < 2 && ABS(k) == (j + 4) / 2;
            if (on) dot(x + 6 + k, y + 6 + j, c);
        }
    } else {                                    /* a key, or a shoulder: a cap with a front to it */
        uint32_t c = kind ? 0x484e60 : 0xe4e2d8;
        box(x + 1, y, w - 2, 13, 0x080a14, 256), box(x, y + 1, w, 11, 0x080a14, 256);
        box(x + 1, y + 1, w - 2, 9, c, 256), box(x + 1, y + 10, w - 2, 2, mixed(c, 0x000000, 110), 256), box(x + 1, y + 1, w - 2, 1, mixed(c, 0xffffff, 140), 256);
    }
    x += (w - tw + 1) / 2;
    for (const char *q = s; *q; q++) blit(P_FONT + *q - 32, x, y, false, kind ? 0xffffff : 0x181c2c, 256), x += pic_of(P_FONT + *q - 32).w;
    return w;
}
/* large letters: their dots say how much of each is covered */
static void ink_in(int i, int x, int y, uint32_t c, int much)
{
    struct pic p = pic_of(i);
    for (int j = MAX(0, clip_y0 - y); j < p.h && y + j < clip_y1; j++)
        for (int k = MAX(0, clip_x0 - x); k < p.w && x + k < clip_x1; k++) {
            int v = p.px[j * p.w + k];
            if (v) v = (int)(sm32(p.pal + 4 * v) & 255) + 1, scr[y + j][x + k] = mixed(scr[y + j][x + k], c, v * much >> 8);
        }
}
static int big_wide(const char *s) { int w = 0; for (; *s; s++) if (*s >= 32 && *s < 127) w += pic_of(P_BIG + *s - 32).w - 8; return w; }
static void big_words(int x, int y, const char *s, uint32_t c)
{
    for (int pass = 0; pass < 6; pass++) {
        static const int8_t dx[6] = { -1, 1, 0, 0, 2, 0 }, dy[6] = { 0, 0, -1, 1, 2, 0 };
        int at = x - 4;
        for (const char *q = s; *q; q++) {
            if (*q < 32 || *q > 126) continue;
            ink_in(P_BIG + *q - 32, at + dx[pass], y + dy[pass], pass == 5 ? c : 0x0a1022, 256);
            at += pic_of(P_BIG + *q - 32).w - 8;
        }
    }
}
static void big_mid(int x, int y, const char *s, uint32_t c) { big_words(x - big_wide(s) / 2, y, s, c); }
static void small_words(int x, int y, const char *s, uint32_t c)        /* the small print: no edge to it */
{
    for (; *s; s++) if (*s >= 32 && *s < 127) blit(P_FONT + *s - 32, x, y, false, c, 256), x += pic_of(P_FONT + *s - 32).w;
}
static void small_mid(int x, int y, const char *s, uint32_t c) { small_words(x - words_wide(s) / 2, y, s, c); }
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
static void list_line(int x, int y, int w, const char *s, bool on, uint32_t c)
{
    (void)w;
    if (on) for (int k = 0; k < 4; k++) box(x - 5 + k, y + 3 + k, 1, 7 - 2 * k, YELLOW, 256);
    write_at(x + 4, y, s, on ? YELLOW : c);
}
static void it_says(const char *s, int y, int n, int look)
{
    frame(14, y, 356, 48, 170);
    blit(P_NULL + look, 18, y + 2, false, 0, 0);
    typed(70, y + 6, 292, s, 0xffc0e4, n, false);
}
static void ranks(int x, int y, int r, int z)
{
    static const char *const t[5] = { "-", "C", "B", "A", "S" };
    static const uint32_t c[5] = { GREY, 0xd08850, 0xd0d8e4, YELLOW, 0x58d0ff };
    static const int8_t of[5] = { 0, 1, 2, 3, 4 };
    if (z < 2) { write_mid(x, y, t[r], c[r]); return; }
    x -= pic_of(P_RANK + of[r]).w / 2;
    for (int k = 0; k < 4; k++) ink_in(P_RANK + of[r], x + (k & 1 ? 3 : -1), y + (k & 2 ? 3 : -1), 0x0a1022, 256);
    ink_in(P_RANK + of[r], x, y, c[r], 256);
}
static void hud(void)
{
    if (scene.t || (scene.over && scene.over < 210)) return;
    const struct world *w = &wld;
    char t[60], *e;
    int most = most_cells(w), red = w->cells == 1 && ui.ticks / 12 & 1;
    for (int i = 0; i < most; i++) blit(P_CELL + (i >= w->cells), 10 + i * 13, 9, false, 0xff4040, red && !i ? 150 : 0);
    int pop = him.counted > 0;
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
        big_mid(SW / 2, 8, t, ui.steps <= lvl.par * 5 / 4 ? YELLOW : CREAM);
    }
    if (lvl.boss >= 0 && ui.bossbar > 2) {
        static const char *const n[4] = { "THE HARVESTER", "THE FOREMAN", "THE WARDEN", "THE NULL" };
        int kind = lvl.foe[lvl.boss].kind, lives = boss_lives(kind), left = lives - w->b.hits, y = SH + 2 - ui.bossbar;
        write_mid(SW / 2, y, n[kind - C_HARVESTER], 0xffc0e4);
        for (int i = 0; i < lives; i++) box(SW / 2 - lives * 15 + i * 30, y + 16, 27, 7, 0x100818, 256), box(SW / 2 - lives * 15 + i * 30 + 1, y + 17, 25, 5, i < left ? 0xff3c90 : 0x382038, 256), box(SW / 2 - lives * 15 + i * 30 + 1, y + 17, 25, 1, i < left ? 0xffc0e0 : 0x382038, 256);
    }
    if (w->hint >= 0 && w->hint < (int)ARRAY_SIZE(hints) && !prefs.quiet && ui.paused != 2 && !ui.say_n && !w->boss_on && !w->done) {
        int n = paragraph(0, 0, 300, hints[w->hint], 0, false, false);
        frame(30, SH - 20 - n * 13, 324, n * 13 + 10, 160), paragraph(42, SH - 15 - n * 13, 300, hints[w->hint], 0xd8f4ff, true, true);
    } else if (ui.say_n) it_says(ui.line, SH - 56, ui.say / 2, ui.say / 80 % 3);
    for (int i = 0; i < (int)ARRAY_SIZE(him.fly); i++) if (him.fly[i]) {
        int k = him.fly[i] * him.fly[i] * 256 / (FLIES * FLIES);
        blit(P_CRYSTAL, SW / 2 - 6 + (x - 18 - SW / 2 + 6) * k / 256, SH * 11 / 20 + (9 - SH * 11 / 20) * k / 256 - him.fly[i] * (FLIES - him.fly[i]) / 8, false, 0xffffff, 60);
    }
    if (ui.chaint && !w->done && !ui.gott) {    /* it goes in hard and settles */
        static const char *const n[] = { "TIDY", "VERY TIDY", "SPOTLESS", "RUTHLESS", "UNREASONABLE" };
        static const uint32_t c[] = { 0xfff0c0, 0xffe080, 0xffb850, 0xff80a0, 0xff70ff };
        int k = MIN(ui.chain - 2, 4), y = 27 - MAX(0, ui.chaint - 72) * 3 - MAX(0, 12 - ui.chaint) * 5;
        e = put_words(t, n[k]), e = put_words(e, "  X"), put_number(e, ui.chain);
        big_mid(SW / 2 + (ui.chaint > 66 ? (ui.chaint & 2) - 1 : 0), y, t, c[k]);
    }
    if (ui.gott && !w->done) {
        int y = 40 - MAX(0, ui.gott > 100 ? 0 : 20 - ui.gott) * 3;
        if (ui.got == 1) big_mid(SW / 2, y, "NEXUS RECORD", 0xff90d8);
        if (ui.got == 2) big_mid(SW / 2, y, "BEACON LIT", 0x70d8ff);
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
        for (int y = 0; y < y0; y++) scr[y][x] = y > y0 - 3 ? ORANGE : 0x000000;
        for (int y = y1; y < SH; y++) scr[y][x] = y < y1 + 3 ? ORANGE : 0x000000;
    }
}
static void title_eye(void)
{
    V m = VV(wld.x >> 4, wld.y >> 4, wld.z >> 4);
    wld.yaw = 32768;
    int a = (fsin((int)wld.time * 40) >> 3) - 2400;
    look_from(VV(m.x - (fcos(a) * 380 >> 14), m.y, m.z), a, 1500, 330, 480);
}
static const char owner[] = "~ 2026 Indigo Computers. All rights reserved.";
static void game_draw(void)
{
    char t[90], *e;
    clip(0, 0, SW, SH);
    struct slot *s = me();
    int mood_lv = ui.lv;
    switch (ui.screen) {                        /* what is behind it */
    case U_LOGO: box(0, 0, SW, SH, 0x000000, 256); break;
    case U_FILM: film_draw(); break;
    case U_PLAY: case U_DEMO: show_draw(mood_lv); break;
    case U_TITLE: case U_MENU: case U_SLOTS: case U_BONUS: case U_OPTIONS: title_eye(), scene_draw(&lvl, &wld, 1); break;
    case U_MAP: orbit(30), scene_draw(&lvl, &wld, ui.world * 5 + 1); if (!world_open(ui.world)) box(0, 0, SW, SH, 0x080c1c, 170); break;
    case U_LEVELS: orbit(24), scene_draw(&lvl, &wld, level_open(ui.lv) ? ui.lv : ui.world * 5 + 1); box(0, 0, SW, SH, 0x080c1c, 60); break;
    case U_BRIEF: fly_draw(ui.t); break;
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
    case U_LOGO: {                              /* whose it is; then the small print */
        int k = ui.t < CARD ? ui.t : ui.t - CARD, len = ui.t < CARD ? CARD : PRINT, dim = MAX(0, 256 - MIN(k, len - k) * 12);
        if (ui.t < CARD) {
            box(0, 0, SW, SH, 0xffffff, 256), blit(P_MAKER, (SW - pic_of(P_MAKER).w) / 2, 76, false, 0, 0);
        } else {
            small_mid(SW / 2, 44, "VECTOR`: Beyond the Grid", CREAM), small_mid(SW / 2, 60, owner, CREAM);
            static const char *const law[2] = { "VECTOR, the Null, and all other characters, names, places and music in this game are the property of Indigo Computers. Unauthorised copying, hiring, lending, broadcasting or public performance is prohibited.",
                                                "All characters are fictitious. Any resemblance to actual robots, working or otherwise, is purely coincidental." };
            paragraph(37, 88, 310, law[0], GREY, true, true), paragraph(37, 148, 310, law[1], GREY, true, true);
            small_mid(SW / 2, 192, "A Ninefold OS original game.  Version " VECTOR_VERSION, GREY);
        }
        if (dim) box(0, 0, SW, SH, 0x000000, dim);
        break;
    }
    case U_TITLE: case U_MENU: case U_SLOTS: case U_BONUS: case U_OPTIONS: {
        bool first = ui.screen == U_TITLE;
        int x = (SW - pic_of(P_LOGO).w) / 2, y = first ? 12 - MAX(0, 26 - ui.t) * 4 : 12;
        blit(P_LOGO, x, y, false, 0, 0), write_at(x + pic_of(P_LOGO).w - 2, y + 4, "`", CREAM);
        box(0, SH - 17, SW, 17, 0x000000, 120), small_mid(SW / 2, SH - 15, owner, CREAM);
        if (first) {
            if (ui.t / 32 & 1) big_words(50, 146, press_go[pad_kind()], CREAM);
            break;
        }
        enum { MX = 58, MY = 114 };
        frame(40, 106, ui.screen == U_SLOTS ? 240 : ui.screen == U_BONUS ? 240 : 172, 110, 150);
        if (ui.screen == U_MENU) {
            static const char *const m[5] = { "NEW GAME / CONTINUE", "THE NEXUS RECORDS", "BONUS", "OPTIONS", "CREDITS" };
            for (int i = 0; i < 5; i++) list_line(MX, MY + i * 19, 190, m[i], ui.sel == i, CREAM);
        } else if (ui.screen == U_SLOTS) {
            for (int i = 0; i < SLOTS; i++) {
                struct slot *q = &prefs.s[i];
                int keep = ui.slot, n, m, d = 0;
                ui.slot = i, n = crys_all(), m = shards_all(), ui.slot = keep;
                for (int k = 0; k < LEVELS; k++) d += q->done[k] != 0;
                e = put_words(t, "GAME "), e = put_number(e, i + 1), put_words(e, q->used ? q->ending & 4 ? "   Complete" : "" : "   Empty");
                list_line(MX, MY - 4 + i * 28, 208, t, ui.sel == i, CREAM);
                if (!q->used) continue;
                e = put_number(t, d), e = put_words(e, "/21 levels   "), e = put_number(e, n), e = put_words(e, " crystals   "), e = put_number(e, m), put_words(e, "/39 records");
                write_at(MX + 4, MY + 9 + i * 28, t, 0xc8d0dc);
            }
            write_at(MX + 4, 200, ui.pick ? "Erase this game?  \1 yes   \10 no" : "\1 select   \2 erase   \10 back", ui.pick ? 0xffa088 : GREY);
        } else if (ui.screen == U_BONUS) {
            const char *const m[3] = { "WHO'S WHO", "SOUND TEST", prefs.gold ? "GOLD PAINT: ON" : "GOLD PAINT: OFF" };
            for (int i = 0; i < 3; i++) list_line(MX, MY + i * 21, 190, m[i], ui.sel == i, bonus_open() && (i < 2 || everything()) ? CREAM : 0x8890a0);
            write_at(MX + 4, 188, !bonus_open() ? "Finish the game to open these." : ui.sel == 2 && !everything() ? "Needs every crystal, record and level." : "\10 back", GREY);
        } else {
            const char *const m[7] = { prefs.no_music ? "MUSIC: OFF" : "MUSIC: ON", prefs.no_sound ? "SOUND: OFF" : "SOUND: ON", prefs.quiet ? "HINTS: OFF" : "HINTS: ON", prefs.still ? "CAMERA: MANUAL" : "CAMERA: AUTOMATIC", prefs.back ? "TURNING: REVERSED" : "TURNING: NORMAL", prefs.shake == NO_SHAKE ? "RUMBLE: OFF" : "RUMBLE: ON", "BACK" };
            for (int i = 0; i < 7; i++) list_line(MX, MY - 3 + i * 14, 200, m[i], ui.sel == i, CREAM);
        }
        break;
    }
    case U_MAP: {
        bool open = world_open(ui.world);
        e = put_words(t, "WORLD 0"), put_number(e, ui.world + 1);
        write_mid(SW / 2, 22, t, GREY);
        big_mid(SW / 2, 36, open ? world_name[ui.world] : "NOT YET", CREAM);
        write_mid(SW / 2, 68, open ? world_line[ui.world] : "Something is still in the way.", 0xe8f4ff);
        if (ui.world) big_words(10 + (int)(ui.ticks / 20 & 1), 104, "<", CREAM);
        if (ui.world < 3) big_words(SW - 34 - (int)(ui.ticks / 20 & 1), 104, ">", CREAM);
        if (open) {
            int c = 0, of = 0, d = 0;
            for (int i = 0; i < rows(ui.world); i++) { int lv = level_at(ui.world, i); c += s->crys[lv - 1], of += crys_in(lv), d += s->done[lv - 1] != 0; }
            frame(62, 178, 260, 44, 160);
            blit(P_CRYSTAL, 76, 184, false, 0, 0), e = put_number(t, c), *e++ = '/', put_number(e, of), write_at(94, 186, t, 0xffffff);
            blit(P_SHARD, 176, 184, false, 0, 0), e = put_number(t, shards_in(ui.world)), *e++ = '/', put_number(e, ui.world == 1 ? 12 : 9), write_at(196, 186, t, 0xffffff);
            e = put_number(t, d), *e++ = '/', e = put_number(e, rows(ui.world)), put_words(e, " levels"), write_at(250, 186, t, 0xffffff);
            write_mid(SW / 2, 204, "\1 go   \7 look   \10 back", GREY);
        }
        break;
    }
    case U_LEVELS: {
        big_words(16, 10, world_name[ui.world], CREAM);
        e = put_number(t, crys_all()), put_words(e, " crystals"), write_at(SW - 14 - words_wide(t), 16, t, 0xc0ecff);
        frame(30, 42, 338, 134, 160);
        for (int i = 0; i < rows(ui.world); i++) {
            int lv = level_at(ui.world, i), y = 52 + i * row_high(ui.world);
            bool open = level_open(lv), sel = ui.sel == i;
            list_line(56, y, 304, open ? words_of(lv, 0) : secret(lv) ? "? ? ?" : "- - -", sel, open ? 0xc8e4f8 : 0x707888);
            if (!open) continue;
            if (s->done[lv - 1]) {
                e = put_number(t, s->crys[lv - 1]), *e++ = '/', put_number(e, crys_in(lv)), write_at(256 - words_wide(t), y, t, s->crys[lv - 1] == crys_in(lv) ? 0x80f0ff : CREAM);
                ranks(344, y - 1, s->done[lv - 1], 1);
                if (s->medal[lv - 1]) { static const uint32_t c[4] = { 0, 0xd08850, 0xd0d8e8, 0xffd840 }; box(322, y + 1, 9, 9, 0x081024, 256), box(323, y + 2, 7, 7, c[s->medal[lv - 1]], 256), box(325, y + 3, 2, 2, 0xffffff, 200); }
            }
            if (!secret(lv) && !bossy(lv)) for (int k = 0; k < 3; k++) blit(P_SHARD + !(s->shards[lv - 1] >> k & 1), 268 + k * 16, y - 2, false, 0, 0);
        }
        int lv = level_at(ui.world, ui.sel);
        if (!level_open(lv)) write_mid(SW / 2, 186, secret(lv) ? "Nine records of this world, and it opens." : "Finish the one before it.", 0xe0b0c8);
        else if (s->done[lv - 1]) {
            e = put_words(t, "Best "), e = put_time(e, s->best[lv - 1]);
            if (s->trial[lv - 1]) e = put_words(e, "    Time trial "), put_time(e, s->trial[lv - 1]);
            write_mid(SW / 2, 186, t, 0xe8f4ff);
        } else write_mid(SW / 2, 186, "New", 0xfff0a0);
        write_mid(SW / 2, 208, level_open(lv) && s->done[lv - 1] ? "\1 go   \3 against the clock   \10 back" : "\1 go   \10 back", GREY);
        break;
    }
    case U_BRIEF:
        fly_name(ui.t);
        if (ui.trial) { e = put_words(t, "Against the clock.  Gold: "), put_time(e, (uint32_t)(lvl.par * 5 / 4)), write_mid(SW / 2, 34, t, 0xfff0a0); }
        if (ui.t > 40 && ui.t < FLY) it_says(words_of(ui.lv, 1), SH - 82, ui.letters, ui.t / 90 % 3);
        break;
    case U_DEMO:
        hud();
        if (ui.t / 32 & 1) write_mid(SW / 2, 20, press_go[pad_kind()], 0xffffff);
        break;
    case U_PLAY:
        hud();
        if (ui.paused == 2) {
            uint32_t c = skill_paint[ui.pick];
            big_mid(SW / 2, 34, skill_name[ui.pick], c);
            frame(40, 164, 304, 58, 180), paragraph(54, 172, 276, skill_line[ui.pick], 0xe8f4ff, true, true);
            if (ui.t > 150 && ui.t / 24 & 1) write_mid(SW / 2, 204, "\1", GREY);
        } else if (ui.paused) {
            const char *const m[4] = { "Carry on", "Start again", prefs.quiet ? "Hints: off" : "Hints: on", "Leave" };
            box(0, 0, SW, SH, 0x080c1c, 110), frame(96, 48, 192, 146, 190);
            big_mid(SW / 2, 58, "PAUSED", CREAM);
            for (int i = 0; i < 4; i++) list_line(134, 92 + i * 20, 136, m[i], ui.sel == i, CREAM);
            write_mid(SW / 2, 176, "VECTOR doesn't mind waiting.", GREY);
        }
        break;
    case U_DONE: {
        frame(166, 26, 206, 186, 170);
        write_mid(269, 34, words_of(ui.lv, 0), GREY);
        big_mid(269, 46, ui.trial ? "FINISHED" : "RESTORED", CREAM);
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
            else { static const char *const m[4] = { "Try again?", "Bronze", "Silver", "Gold" }; static const uint32_t c[4] = { 0x8898b0, 0xd08850, 0xd0d8e8, 0xffd840 }; big_mid(269, 158, m[ui.medal], c[ui.medal]); }
            if (!ui.trial && ui.got && ui.t > 230) {
                static const char *const m[4] = { "A fifth cell!", "A crystal magnet!", "A sixth cell!", "A wider spin!" };
                int k = ui.got & A_CELL5 ? 0 : ui.got & A_MAGNET ? 1 : ui.got & A_CELL6 ? 2 : 3;
                if (ui.t / 16 & 1) write_at(224, 164, m[k], 0xfff0a0);
                write_at(224, 178, "Built from crystals.", 0xc0dcf0);
            } else if (!ui.trial) {
                static const char *const m[5] = { "", "Got there.", "Very tidy.", "Splendid.", "Perfectly restored." };
                write_at(224, 170, m[ui.rank], 0xe8f4ff);
            }
            write_mid(269, 197, "\1 on   \2 again", GREY);
        }
        break;
    }
    case U_STORY: case U_CHOOSE: {
        const struct shot *q = &ui.story[MAX(0, ui.shot)];
        box(0, 0, SW, 22, 0x000000, 256), box(0, SH - 22, SW, 22, 0x000000, 256);
        if (ui.screen == U_CHOOSE) {
            frame(52, 104, 280, 108, 190), write_mid(SW / 2, 32, "What should VECTOR do?", 0xffffff);
            for (int i = 0; i < 3; i++) list_line(92, 114 + i * 22, 226, choice_name[i], ui.sel == i, CREAM);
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
        if (ui.t > 90) write_at(SW - 14 - words_wide("\1 on   \10 skip"), SH - 17, "\1 on   \10 skip", 0x8090b0);
        break;
    }
    case U_ENDING:
        write_mid(SW / 2, 84, "THE END", 0x7888a8), big_mid(SW / 2, 102, end_name[ui.ending & 3], CREAM);
        if (ui.t > 90) { e = put_number(t, bits_in(me()->ending)), put_words(e, " of 3 endings found"), write_mid(SW / 2, 146, t, GREY); }
        break;
    case U_CREDITS:
        for (int i = 0; credits[i]; i++) {
            int y = SH + i * 17 - ui.t * 2 / 5;
            if (y < -30 || y > SH) continue;
            if (credits[i][0] == '*') big_mid(SW / 2, y - 6, credits[i] + 1, CREAM);
            else write_mid(SW / 2, y, credits[i], 0xe8f4ff);
        }
        break;
    case U_LIBRARY: {
        big_words(16, 8, "THE NEXUS RECORDS", CREAM);
        e = put_words(t, world_name[world_of(the_way[ui.sel])]), e = put_words(e, "   "), put_words(e, words_of(the_way[ui.sel], 0)), write_at(18, 36, t, GREY);
        e = put_number(t, shards_all()), put_words(e, "/39"), write_at(SW - 16 - words_wide(t), 14, t, 0xffd0f0);
        for (int i = 0; i < 3; i++) {
            bool have = s->shards[the_way[ui.sel] - 1] >> i & 1;
            frame(14, 54 + i * 52, 356, 49, 170), blit(P_SHARD + !have, 24, 70 + i * 52, false, 0, 0);
            paragraph(48, 58 + i * 52, 314, have ? words_of(the_way[ui.sel], 2 + i) : "Not found yet.", have ? 0xf0e8f8 : 0x707888, false, true);
        }
        write_mid(SW / 2, 218, "\7 turn the page   \10 back", GREY);
        break;
    }
    case U_FACES:
        big_mid(SW / 2, 10, faces[ui.sel].name, CREAM);
        frame(34, 194, 316, 36, 170), write_mid(SW / 2, 200, faces[ui.sel].line, 0xe8f4ff), write_mid(SW / 2, 214, "\7 the next one   \10 back", GREY);
        break;
    case U_TUNES:
        big_words(16, 8, "SOUND TEST", CREAM);
        frame(130, 38, 240, 190, 170);
        for (int i = 0; i < TUNES - 1; i++) list_line(160, 45 + i * 16, 200, tune_name[1 + i], ui.sel == i, CREAM);
        write_at(16, 216, "\1 play it", GREY);
        break;
    }
    if (ui.screen == U_TITLE && ui.pick == 1 && ui.t < 32) box(0, 0, SW, SH, 0xffffff, 256 - ui.t * 8);
    if (ui.wipe) lids(ui.wipe);
}
/* the mouse: which line of a list it is on, and yes */
static int game_click(int x, int y)
{
    static const struct { uint8_t screen, y, step, n; } list[] = { { U_MENU, 112, 19, 5 }, { U_SLOTS, 108, 28, 3 }, { U_BONUS, 112, 21, 3 }, { U_OPTIONS, 110, 14, 7 }, { U_LEVELS, 50, 24, 5 }, { U_TUNES, 43, 16, TUNES - 1 }, { U_CHOOSE, 112, 22, 3 } };
    if (ui.wipe) return 0;
    if (ui.screen == U_PLAY && ui.paused == 1) {
        if (y < 90 || y >= 90 + 4 * 20) return 0;
        ui.sel = (y - 90) / 20;
        return K_OK;
    }
    if (ui.screen == U_MAP || ui.screen == U_FACES || ui.screen == U_LIBRARY) {
        if (x < 60) return K_L;
        if (x >= SW - 60) return K_R;
    }
    for (int i = 0; i < (int)ARRAY_SIZE(list); i++) {
        if (list[i].screen != ui.screen) continue;
        bool levels = ui.screen == U_LEVELS;
        int k = (y - list[i].y) / (levels ? row_high(ui.world) : list[i].step);
        if (y < list[i].y || k >= (levels ? rows(ui.world) : list[i].n) || (ui.screen == U_SLOTS && ui.pick)) return 0;
        if (ui.screen == U_LEVELS && k != ui.sel) return k > ui.sel ? K_D : K_U;
        ui.sel = k;
        return K_OK;
    }
    return ui.screen == U_PLAY && !ui.paused ? 0 : K_OK;
}
static void game_first(void)
{
    if (prefs.magic != MAGIC) __builtin_memset(&prefs, 0, sizeof prefs), prefs.magic = MAGIC;
    ui.slot = MIN(prefs.last, SLOTS - 1);
    enter(U_LOGO, 0);
}
