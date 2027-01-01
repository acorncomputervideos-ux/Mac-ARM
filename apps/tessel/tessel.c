/*
 * Death Keeps Time - a murder in London in 1926, for Ninefold (0.993, second edition 2.0;
 * original story, code, pictures and music; docs/TESSEL.md). The game is
 * play.h, which knows nothing of windows; this is the pointer, the keys,
 * the menus, the files and the band.
 */
#ifndef BOOK
#define BOOK 1                          /* the second case is apps/sleeper/sleeper.c */
#endif
#define THIS_GAME (BOOK == 1 ? TG_TESSEL : TG_SLEEPER)
#include "apps/common/app.h"
#include "apps/tessel/voice.h"
static void play_voice(int who, const char *line, int n);
#include "apps/tessel/play.h"

enum { Z = 3, PW = SW * Z, PH = SH * Z, TUNES = 10 };
enum { MN_FILE = 129, MN_CASE };
enum { F_NEW = 1, F_OPEN, F_SAVE = 4, F_SAVE_AS, F_QUIT = 7 };
#if BOOK == 1
enum { C_BOOK = 1, C_BOARD, C_SHOW, C_SLOW = 5, C_NORMAL, C_QUICK, C_MUSIC = 9, C_SOUND, C_VOICE, C_TITLES = 13, C_PARLOUR, C_SHORT, C_ALBUM, C_SAID };
#define PREFS "Death Keeps Time"
#define SAVE_AS "Carraway Square.dkt"
#define CREATOR FOUR_CC('N', 'f', 'T', 'k')
#else
enum { C_BOOK = 1, C_BOARD, C_SHOW, C_SLOW = 5, C_NORMAL, C_QUICK, C_MUSIC = 9, C_SOUND, C_VOICE, C_TITLES = 13, C_SAID };
#define PREFS "Death Takes the Sleeper"
#define SAVE_AS "Drumbogle Summit.dts"
#define CREATOR FOUR_CC('N', 'f', 'T', 'z')
#endif
#define BOX "Midnight at Marrow Hall"
#define ALBUM "London by Night"
#define OURS (BOOK == 1 ? FOUR_CC('N', 'f', 'T', 'S') : FOUR_CC('N', 'f', 'T', 'Z'))

static struct { uint32_t magic; uint8_t speed, no_music, no_sound, no_voice; struct game g; } prefs;
static bool has_spec;
static FSSpec spec;
static struct game kept;                /* as it was last saved to a document */

/* ---- the band: one tune, going round, on a channel of its own ---- */
static SndChannelPtr player;
static int now, next, loud;             /* tunes; 0..64 how loud it is at present */
static Handle tunes[TUNES + 1];
static void band_do(int cmd, uint32_t p2)
{
    SndCommand c = { (uint16_t)cmd, 0, (int32_t)p2 };
    if (player)
        SndDoImmediate(player, &c);
}
static void band_loud(void)             /* 0x100 is full; it never comes near that */
{
    uint32_t v = (uint32_t)(loud * 5 / 4);
    band_do(volumeCmd, v << 16 | v);
}
static bool short_talk(void)            /* somebody is speaking in a short case, or in the parlour */
{
#if BOOK == 1
    return (P.mode == M_PARLOUR && J.phase == QP_SAY) || (P.mode == M_SHORT && X.line_t);
#else
    return false;
#endif
}
static void band_tick(void)
{
    int want = prefs.no_music ? 0 : next;
    if (now != want && loud) {          /* the old one goes away gently */
        loud = MAX(loud - 5, 0);
        band_loud();
    } else if (now != want) {
        band_do(quietCmd, 0);
        now = 0;
        if (!want)
            return;
        if (!tunes[want] && (tunes[want] = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)(128 + want))) != 0)
            HLock(tunes[want]);
        if (!tunes[want] || (!player && SndNewChannel(&player, sampledSynth, 0, 0) != noErr)) {
            next = 0;
            return;
        }
        now = want;
        band_loud();
        band_do(soundCmd, rd32(tunes[want]));
        band_do(freqCmd, 60);
    } else if (now) {                   /* under the talking when there is talking */
        int to = P.wait == W_SAY || P.wait == W_ASK || P.mode == M_BOOK || P.mode == M_BOARD || P.mode == M_LOG || short_talk() ? 30 : P.mode == M_ALBUM ? 80 : now == 7 ? 64 : 52;
        if (loud != to) {
            loud += loud < to ? MIN(2, to - loud) : -MIN(2, loud - to);
            band_loud();
        }
    }
}
static void play_music(int id) { next = id >= 0 && id <= TUNES ? id : 0; }
static void play_sound(int id)
{
    if (!prefs.no_sound && id >= 0)
        app_sound(200 + id);
}

/* ---- the voices: made as they are wanted, on a channel of their own ---- */
static SndChannelPtr throat;
static Ptr said;                        /* a sound header (22 bytes) and what follows it */
static bool speaking;
static void hush(void)
{
    SndCommand c = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
    if (speaking)
        SndDoImmediate(throat, &c), SndDoImmediate(throat, &q);
    speaking = false;
}
static void play_voice(int who, const char *line, int n)
{
    hush();
    if (prefs.no_voice || n <= 0)
        return;
    if (!said && !(said = NewPtr(22 + VOICE_MAX)))
        return;
    if (!throat) {
        if (SndNewChannel(&throat, sampledSynth, 0, 0) != noErr) {
            throat = 0;
            return;
        }
        SndCommand v = { volumeCmd, 0, 0x00b000b0 };
        SndDoImmediate(throat, &v);
    }
    int len = voice_say(who, line, n, Gn(said + 22, VOICE_MAX), VOICE_MAX);
    if (!len)
        return;
    uint32_t h = said;
    wr32(h, 0), wr32(h + 4, (uint32_t)len), wr32(h + 8, (uint32_t)VOICE_RATE << 16);
    wr32(h + 12, 0), wr32(h + 16, 0), wr8(h + 20, 0), wr8(h + 21, 60);
    SndCommand c = { bufferCmd, 0, (int32_t)h };
    speaking = SndDoImmediate(throat, &c) == noErr;
}

/* ---- files ---- */
static bool in_game(void) { return P.mode == M_ROOM || P.mode == M_BOOK || P.mode == M_BOARD || P.mode == M_LOG; }
static void say(const char *s)
{
    uint8_t p[256];
    ParamText(nf_pstr(p, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t p[256];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(p, PREFS));
}
static void keep(void)                  /* where we are, for "Go On" */
{
    if (can_save())
        game_seal(&prefs.g), P.can_resume = true;
    else if (P.mode == M_CREDITS)       /* it is over: there is nothing to go on with */
        prefs.g.magic = 0, P.can_resume = false;
    prefs.magic = GAME_MAGIC, prefs.speed = (uint8_t)P.speed;
    app_save(PREFS, &prefs, sizeof prefs);
}
static bool save(bool ask)
{
    if (!can_save()) {
        say("Wait until nobody is speaking, and then save.");
        return false;
    }
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        StandardPutFile(nf_pstr(q, "Save this case as:"), nf_pstr(name, SAVE_AS), &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    struct game g;
    game_seal(&g);
    OSErr e = app_write(&spec, &g, sizeof g, app->creator, OURS);
    if (e) {
        say(e == dskFulErr ? "The disk is full: the case was not saved." : "The case could not be saved there.");
        return false;
    }
    kept = g;
    set_title();
    return true;
}
static bool may_leave(void)             /* before another case takes this one's place */
{
    if (!in_game() || (kept.magic && gm.ticks - kept.ticks < 200 && gm.nitems == kept.nitems && gm.room == kept.room))
        return true;
    if (!can_save())                    /* the last place we came to, then */
        return CautionAlert(131, NULL) == 1;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return true;
    default: return false;
    }
}
static void read_game(const FSSpec *s)
{
    static struct game g;
    int16_t ref;
    int32_t n = sizeof g;
    OSErr e = FSpOpenDF(s, fsRdPerm, &ref);
    if (!e) {
        e = FSRead(ref, &n, &g);
        FSClose(ref);
    }
    if (e || n != (int32_t)sizeof g || !game_good(&g)) {
        say("That is not one of Mr. Tessel's cases, or it is damaged.");
        return;
    }
    spec = *s, has_spec = true, kept = g;
    play_resume(&g);
    set_title();
}
static void open_game(const FSSpec *s)  /* from the Finder */
{
    if (may_leave())
        read_game(s);
}
static void ask_open(void)
{
    if (!may_leave())
        return;
    StandardFileReply r;
    static const OSType ours[1] = { OURS };
    StandardGetFile(NULL, 1, ours, &r);
    if (r.sfGood)
        read_game(&r.sfFile);
}
static void new_game(void)
{
    if (!may_leave())
        return;
    has_spec = false, kept.magic = 0;
    play_new();
    set_title();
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

/* ---- the pointer, the keys and the menus ---- */
static void press(int x, int y, int clicks, int mods)
{
    play_click(lim(x / Z, 0, SW - 1), lim(y / Z, 0, SH - 1), (mods & (controlKey | optionKey)) != 0, clicks == 2);
}
static void let_go(int x, int y) { play_release(lim(x / Z, 0, SW - 1), lim(y / Z, 0, SH - 1)); }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (P.mode == M_TITLE && (ch == 13 || ch == 3))
        P.want = P.can_resume ? WANT_RESUME : WANT_NEW;
    else
        play_key(ch);
}
static void menus(void)
{
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    MenuHandle f = GetMenuHandle(MN_FILE), c = GetMenuHandle(MN_CASE);
    ABLE(f, F_SAVE, can_save()), ABLE(f, F_SAVE_AS, can_save());
    ABLE(c, C_BOOK, P.mode == M_BOOK || can_save()), ABLE(c, C_BOARD, P.mode == M_BOARD || can_save()), ABLE(c, C_SHOW, P.mode == M_ROOM);
    CheckItem(c, C_BOOK, P.mode == M_BOOK), CheckItem(c, C_BOARD, P.mode == M_BOARD), CheckItem(c, C_SHOW, P.show_all);
    for (int i = 0; i < 3; i++)
        CheckItem(c, (int16_t)(C_SLOW + i), P.speed == i);
    CheckItem(c, C_MUSIC, !prefs.no_music), CheckItem(c, C_SOUND, !prefs.no_sound), CheckItem(c, C_VOICE, !prefs.no_voice);
    ABLE(c, C_TITLES, P.mode == M_TITLE), ABLE(c, C_SAID, P.mode == M_LOG || (P.mode == M_ROOM && can_save())), CheckItem(c, C_SAID, P.mode == M_LOG);
#if BOOK == 1
    ABLE(c, C_PARLOUR, P.mode == M_TITLE || P.mode == M_PARLOUR || can_save()), CheckItem(c, C_PARLOUR, P.mode == M_PARLOUR);
    bool may = P.mode == M_TITLE || (P.mode == M_ROOM && can_save());
    ABLE(c, C_SHORT, may || P.mode == M_SHORT), ABLE(c, C_ALBUM, may || P.mode == M_ALBUM);
    CheckItem(c, C_SHORT, P.mode == M_SHORT), CheckItem(c, C_ALBUM, P.mode == M_ALBUM);
#endif
}
static void command(int menu, int item)
{
    if (menu == MN_FILE) {
        if (item == F_NEW)
            new_game();
        else if (item == F_OPEN)
            ask_open();
        else if (item == F_SAVE || item == F_SAVE_AS)
            save(item == F_SAVE_AS);
        else if (item == F_QUIT)
            app_quit = true;
    } else if (menu == MN_CASE) {
        if (item == C_BOOK && (P.mode == M_BOOK || can_save()))
            P.mode = P.mode == M_BOARD ? M_ROOM : P.mode, play_key('n');
        else if (item == C_BOARD && P.mode == M_BOARD)
            P.mode = M_ROOM, P.wait = W_IDLE;
        else if (item == C_BOARD && can_save())
            P.mode = M_ROOM, play_key('b');
        else if (item == C_SHOW)
            P.show_all = !P.show_all;
        else if (item >= C_SLOW && item <= C_QUICK)
            P.speed = item - C_SLOW;
        else if (item == C_MUSIC)
            prefs.no_music = !prefs.no_music;
        else if (item == C_SOUND)
            prefs.no_sound = !prefs.no_sound;
        else if (item == C_VOICE && (prefs.no_voice = !prefs.no_voice))
            hush();
        else if (item == C_TITLES && P.mode == M_TITLE)
            play_titles();
#if BOOK == 1
        else if (item == C_PARLOUR && P.mode == M_PARLOUR)
            parlour_close();
        else if (item == C_PARLOUR && (P.mode == M_TITLE || can_save()))
            keep(), parlour_open();
        else if ((item == C_SHORT && P.mode == M_SHORT) || (item == C_ALBUM && P.mode == M_ALBUM))
            extras_close();
        else if ((item == C_SHORT || item == C_ALBUM) && (P.mode == M_TITLE || (P.mode == M_ROOM && can_save())))
            keep(), item == C_SHORT ? short_open() : album_open();
#endif
        else if (item == C_SAID && P.mode == M_LOG)
            P.mode = M_ROOM;
        else if (item == C_SAID && P.mode == M_ROOM && can_save())
            log_open();
    }
}

/* ---- the clock, and the picture three times its size ---- */
static uint32_t shown_[SH][SW];
static bool fresh = true;
static void prizes(void)
{
#if BOOK == 1                           /* the cuttings in the album are the trophies */
    static uint32_t had;
    for (int i = 0; AL.cuttings != had && i < 32; i++)
        trophy_if(AL.cuttings >> i & 1, i);
    had = AL.cuttings;
#else
    trophy_if(strokes >= 9, 10);
    if (P.mode == M_CREDITS) {
        int ends = 0;
        for (int i = 0; i < r16(t_ends); i++)
            ends += flag(r16(t_ends + 2 + i * 2));
        trophy_won(0), trophy_if(tied() == r16(t_links), 1), trophy_if(!ends, 3);
    }
#endif
}
static void tick(void)
{
    Point p;
    prizes();
    SetPort(app_win);
    GetMouse(&p);
    P.mx = lim(p.h / Z, 0, SW - 1), P.my = lim(p.v / Z, 0, SH - 1);
    play_tick();
    int want = P.want;
    P.want = WANT_NONE;
    if (want == WANT_NEW)
        new_game();
    else if (want == WANT_OPEN)
        ask_open();
    else if (want == WANT_RESUME && game_good(&prefs.g))
        play_resume(&prefs.g);
    if (P.moved && can_save())
        P.moved = false, keep();
    if (P.mode == M_CREDITS && prefs.g.magic)
        keep();
#if BOOK == 1
    if (P.mode == M_PARLOUR && P.moved)
        P.moved = false, app_save(BOX, &MH_kept, sizeof MH_kept);
    if (X.save)
        X.save = false, app_save(ALBUM, &AL, sizeof AL);
#endif
    if (!short_talk() && (P.wait != W_SAY || (P.mode != M_ROOM && P.mode != M_BOARD)))
        hush();
    band_tick();
    play_draw();
    if (fresh || memcmp(shown_, scr, sizeof scr))
        app_dirty = true;
}
static void draw(void)
{
    for (int y = 0; y < SH; y++) {
        if (!fresh && !memcmp(shown_[y], scr[y], sizeof scr[y]))
            continue;
        uint32_t *d = cv_px + y * Z * cv->w, *q = d;
        for (int x = 0; x < SW; x++, q += Z)
            q[0] = q[1] = q[2] = __builtin_bswap32(scr[y][x]);
        memcpy(d + cv->w, d, PW * 4), memcpy(d + 2 * cv->w, d, PW * 4);
        memcpy(shown_[y], scr[y], sizeof scr[y]);
    }
    fresh = false;
}
static void start(void)
{
    uint32_t n = 0, m = 0;
    const uint8_t *story = resource(FOUR_CC('N', 'f', 'T', 's'), &n), *art = resource(FOUR_CC('N', 'f', 'T', 'a'), &m);
    if (!story || !art || !play_init(story, n, art)) {
        SysBeep(10);
        app_quit = true;
        return;
    }
    if (app_load(PREFS, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != GAME_MAGIC)
        memset(&prefs, 0, sizeof prefs), prefs.speed = 1;
    P.speed = lim(prefs.speed, 0, 2);
    P.can_resume = game_good(&prefs.g);
#if BOOK == 1
    if (app_load(BOX, &MH_kept, sizeof MH_kept) != (int32_t)sizeof MH_kept || !parlour_good(&MH_kept))
        memset(&MH_kept, 0, sizeof MH_kept);
    if (app_load(ALBUM, &AL, sizeof AL) != (int32_t)sizeof AL || !album_good(&AL))
        memset(&AL, 0, sizeof AL);
    q_seed = (uint32_t)TickCount() | 1;
#endif
    play_titles();
    play_draw();
}
static bool closing(void)               /* nothing is lost: it can be gone on with */
{
    keep();
    band_do(quietCmd, 0);
    if (player)
        SndDisposeChannel(player, true);
    player = 0;
    hush();
    if (throat)
        SndDisposeChannel(throat, true);
    throat = 0;
    return true;
}

int main(void)
{
    static struct app a = { PREFS, CREATOR, PW, PH, 3, false, start, tick, draw, press, 0, let_go, key, menus, command, open_game, closing };
    return app_run(&a);
}
