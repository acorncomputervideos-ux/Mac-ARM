/*
 * Oompah - a music maker for Ninefold (0.99; original code;
 * docs/OOMPAH.md). Four players and a drummer, notes on a grid, a song
 * put together from parts, and the whole of it made into a sound file
 * for Jukebox. The tune is tune.h, the instruments synth.h; this is the
 * window.
 */
#include "apps/common/app.h"
#include "apps/oompah/tune.h"
#include "apps/oompah/synth.h"
#include "apps/oompah/band.h"

enum { W = 952, H = 616, PANEL = 156, KEYS = 160, GX = 204, SW = 23, RY = 60, RH = 13, ROWS = 26, DY = RY + ROWS * RH + 8, DH = 16,
       PY = DY + TN_DRUMS * DH + 8, OY = PY + 30, RATE = 44100, BUF = 2048, CARD = (PY + 48 - RY) / 5 };
enum { M_FILE = 129, M_EDIT, M_TUNE, M_KEY, M_PLAYER };
enum { F_NEW = 1, F_OPEN, F_SAVE, F_SAVE_AS, F_JUKEBOX = 6, F_SOUND, F_QUIT = 9 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_CLEAR, E_ADD = 9, E_TAKE };
enum { T_PLAY = 1, T_START, T_SONG, T_RECORD, T_TUNE = 6, T_DRUMS, T_UP = 9, T_DOWN, T_OCT_UP, T_OCT_DOWN };
enum { DRUMMER = TN_TRACKS };

static const uint32_t inks[5] = { 0xe0524a, 0x2f8fd8, 0x46a857, 0xb067d2, 0xe59a28 }, pales[5] = { 0xf6c1bb, 0xb6d8f2, 0xbfe3c4, 0xe0c6ec, 0xf6dcae };
static struct tune tune, saved_tune;    /* saved_tune: as it is on the card */
static struct tn_part clip;
static bool has_clip, has_spec;
static FSSpec spec;
static int who, cur, slot, low = 48, len = 2, octave = 4;       /* the player, the part, the place in the order; the lowest note seen; the last note's length */
static bool song = true, record;

/* ---- undoing: whole tunes ---- */
enum { STEPS = 40 };
static struct tune past[STEPS + 1];
static int npast, at_past;
static void remember(void)              /* before a change */
{
    if (at_past == STEPS) {
        memmove(past, past + 1, sizeof *past * (STEPS - 1));
        at_past--;
    }
    past[at_past++] = tune;
    npast = at_past;
}
static void tidy(void)                  /* after the tune is another */
{
    slot = MIN(slot, tune.norder);
    app_dirty = true;
}
static void undo(bool again)
{
    if (again ? at_past >= npast : !at_past)
        return;
    static struct tune now;
    now = tune;
    if (again) {
        tune = past[at_past];
        past[at_past++] = now;
    } else {
        tune = past[--at_past];
        past[at_past] = now;
    }
    tidy();
}

/* ---- the sound ---- */
static struct sy sy;
static SndChannelPtr chan;
static Ptr hdr, buf[2];
static uint32_t first[2], heard_from, heard_tick, quiet_since;          /* the frame each buffer starts with; the one being heard, and when it began */
static int16_t made[BUF * 2];
static void fill(int i)
{
    uint8_t *b = Gn(buf[i], 16 + BUF * 4);
    first[i] = sy.frames;
    sy_render(&sy, &tune, made, BUF);
    for (int k = 0; k < BUF * 2; k++)
        ((int16_t *)(b + 16))[k] = (int16_t)__builtin_bswap16((uint16_t)made[k]);
    wr32(buf[i], BUF);
    wr32(buf[i] + 4, 1);                /* ready */
}
static void back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd != SND_DOUBLEBACK)
        return;
    int i = cmd->param1 & 1;
    heard_from = first[i ^ 1];
    heard_tick = TickCount();
    fill(i);
}
static void silence(void)
{
    if (chan)
        SndDisposeChannel(chan, true);
    chan = 0;
}
static bool sound(void)                 /* start it, if it is not going */
{
    quiet_since = TickCount();
    if (chan)
        return true;
    if (!hdr) {
        hdr = NewPtrClear(24), buf[0] = NewPtrClear(16 + BUF * 4), buf[1] = NewPtrClear(16 + BUF * 4);
        if (!hdr || !buf[0] || !buf[1])
            return false;
    }
    if (SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        return false;
    }
    SndSetNativeCallBack(chan, back);
    wr16(hdr, 2), wr16(hdr + 2, 16), wr16(hdr + 4, 0), wr16(hdr + 6, 0);
    wr32(hdr + 8, (uint32_t)RATE << 16), wr32(hdr + 12, buf[0]), wr32(hdr + 16, buf[1]);
    fill(0), fill(1);
    heard_from = first[0], heard_tick = TickCount();
    if (SndPlayDoubleBuffer(chan, hdr) != noErr) {
        silence();
        return false;
    }
    return true;
}
static uint32_t heard(void) { return heard_from + MIN((TickCount() - heard_tick) * RATE / 60, (uint32_t)BUF); }
static bool now_playing(int *slot_at, int *step)         /* what is being heard, not what is being made */
{
    uint32_t h = heard();
    for (int i = sy.nmark - 1; i >= 0 && i > sy.nmark - SY_MARKS; i--)
        if ((int32_t)(h - sy.mark[i % SY_MARKS].frame) >= 0) {
            *slot_at = sy.mark[i % SY_MARKS].slot, *step = sy.mark[i % SY_MARKS].step;
            return sy.playing || (sy.over && h - sy.mark[i % SY_MARKS].frame < RATE / 4);
        }
    return false;
}
static void note_on(int track, int pitch) { if (sound()) sy_note(&sy, track, tune.track[track].inst, pitch, -1); }
static void notes_off(void)             /* those played by hand */
{
    for (int i = 0; i < SY_VOICES; i++)
        if (sy.v[i].left == -1)
            sy.v[i].held = false;
}
static uint32_t off_at;                 /* when to: for notes from the keyboard */
static void hit(int drum) { if (sound()) sy_hit(&sy, drum, TN_LOUD); }
static void play(int from)
{
    if (!sound()) {
        SysBeep(10);
        return;
    }
    sy.nmark = 0;
    sy_play(&sy, song ? from : 0, song ? -1 : cur, false);
}
static void play_or_stop(void)
{
    if (sy.playing)
        sy_stop(&sy);
    else
        play(slot < tune.norder ? slot : 0);
    app_dirty = true;
}

/* ---- drawing ---- */
static void slider(int x, int y, int w, int v, int lo, int hi, uint32_t c)
{
    int at = x + (v - lo) * (w - 8) / (hi - lo);
    cv_box(x, y + 4, w, 4, 2, 0x8d8576, 0xb8b0a0);
    cv_rect(x + 1, y + 5, MAX(at - x, 1), 2, c);
    cv_box(at, y, 9, 12, 3, 0x4a4438, 0x4a4438);
    cv_box(at + 1, y + 1, 7, 10, 2, 0xffffff, 0xd8d2c4);
}
static void key_button(int x, int y, int w, int h, bool on, uint32_t c)
{
    cv_box(x, y, w, h, 5, 0x3c372e, 0x2a261f);
    cv_box(x + 1, y + 1, w - 2, h - 2, 4, on ? cv_mix(c, 0x000000, 60) : 0xfffdf6, on ? c : 0xcfc7b6);
}
static int level[5];                    /* how hard each is blowing, 0 to 100 */
static void bandsman(int x, int y, int k)       /* each dot two across and two down */
{
    band_paint(k, k == DRUMMER ? -1 : tune.track[k].inst, inks[k], (k == DRUMMER ? tune.drum_mute : tune.track[k].mute) ? 0 : level[k], TickCount());
    cv_rect(x - 2, y - 2, BAND_W * 2 + 4, BAND_H * 2 + 4, 0x2a1a0e);
    cv_rect(x - 1, y - 1, BAND_W * 2 + 2, BAND_H * 2 + 2, 0xc89440);
    for (int j = 0; j < BAND_H * 2; j++)
        for (int i = 0; i < BAND_W * 2; i++)
            cv_set(x + i, y + j, band_px[j / 2][i / 2]);
}
static bool black(int p) { return 0x54a >> p % 12 & 1; }
static void draw_note(int x, int y, int w, uint32_t c, bool faint)
{
    if (faint) {
        cv_box(x + 1, y + 2, w - 2, RH - 4, 3, c, c);
        return;
    }
    cv_box(x, y, w, RH, 4, cv_mix(c, 0x000000, 130), cv_mix(c, 0x000000, 130));
    cv_box(x + 1, y + 1, w - 2, RH - 2, 3, cv_mix(c, 0xffffff, 90), c);
    cv_rect(x + w - 5, y + 3, 1, RH - 6, cv_mix(c, 0x000000, 90));
}
static int making = -1;                 /* a sound file, so many of 100 done */
static void draw(void)
{
    const struct tn_part *p = &tune.part[cur];
    int at_slot = -1, step = -1;
    bool going = now_playing(&at_slot, &step);
    char t[64];
    bool here = going && (sy.only >= 0 ? sy.only == cur : at_slot < tune.norder && tune.order[at_slot] == cur);
    cv_rect(0, 0, W, H, 0xe9e1cf);
    for (int y = 0; y < 44; y++)
        cv_rect(0, y, W, 1, cv_mix(0x7a4a2c, 0x54301a, y * 256 / 44));
    cv_rect(0, 44, W, 1, 0x2a1a0e);
    /* the top: play, round and round, record, speed, swing, key */
    cv_font(kFontSans, 12, 0);
    key_button(10, 8, 44, 28, sy.playing, 0x46a857);
    if (sy.playing)
        cv_rect(26, 16, 12, 12, 0xffffff);
    else
        for (int i = 0; i < 13; i++)
            cv_rect(27, 16 + i, 1 + MIN(i, 12 - i) * 2, 1, 0x2c6e38);
    key_button(62, 8, 64, 28, song, 0x2f8fd8), key_button(126, 8, 64, 28, !song, 0x2f8fd8);
    cv_centre(94, 26, "Song", song ? 0xffffff : 0x2a261f), cv_centre(158, 26, "Part", song ? 0x2a261f : 0xffffff);
    key_button(200, 8, 34, 28, record, 0xd83a30);
    cv_disc(217, 22, 6, record ? 0xffffff : 0xe8574c, record ? 0xffd8d4 : 0xa81c14);
    ksnprintf(t, sizeof t, "Speed %d", tune.tempo);
    cv_text(252, 19, t, 0xffeecb), slider(252, 25, 130, tune.tempo, 40, 240, 0xffb347);
    ksnprintf(t, sizeof t, "Swing %d%%", tune.swing);
    cv_text(400, 19, t, 0xffeecb), slider(400, 25, 90, tune.swing, 0, 100, 0xffb347);
    key_button(510, 8, 130, 28, false, 0);
    ksnprintf(t, sizeof t, "%s %s", tn_keys[tune.key], tn_scales[tune.scale]);
    cv_text(520, 26, t, 0x2a261f);
    for (int i = 0; i < 5; i++)
        cv_rect(622 + i, 20 + i, 9 - 2 * i, 1, 0x2a261f);
    int all = 0, till = 0;
    for (int i = 0; i < tune.norder; i++)
        all += TN_STEPS;
    if (going && sy.only < 0)
        till = at_slot * TN_STEPS + step;
    all = all * 15 / tune.tempo, till = till * 15 / tune.tempo;
    ksnprintf(t, sizeof t, "%d:%02d of %d:%02d", till / 60, till % 60, all / 60, all % 60);
    cv_text(W - 14 - cv_width(t), 26, t, 0xffeecb);
    /* the players */
    for (int k = 0; k < 5; k++) {
        int y = RY - 8 + k * CARD;
        cv_box(6, y, PANEL - 10, CARD - 5, 7, who == k ? inks[k] : 0xa89f8c, who == k ? inks[k] : 0xa89f8c);
        cv_box(who == k ? 8 : 7, who == k ? y + 2 : y + 1, PANEL - (who == k ? 14 : 12), CARD - (who == k ? 9 : 7), 6, 0xfffaf0, who == k ? pales[k] : 0xf1e8d6);
        bool off = k == DRUMMER ? tune.drum_mute : tune.track[k].mute;
        bandsman(13, y + 6, k);
        cv_font(kFontSans, 10, bold);
        if (k == DRUMMER) {
            cv_text(72, y + 18, "Drums", 0x2a261f);
        } else {
            cv_text(72, y + 18, sy_insts[tune.track[k].inst].name, 0x2a261f);
            for (int i = 0; i < 4; i++)
                cv_rect(PANEL - 16 + i, y + 24 + i, 7 - 2 * i, 1, 0x6a6252);
        }
        cv_font(kFontSans, 9, 0);
        cv_text(72, y + 45, "Loud", 0x6a6252), slider(98, y + 36, 46, k == DRUMMER ? tune.drum_vol : tune.track[k].vol, 0, 255, inks[k]);
        if (k != DRUMMER) {
            cv_text(72, y + 63, "Side", 0x6a6252), slider(98, y + 54, 46, tune.track[k].pan, 0, 255, inks[k]);
            cv_text(72, y + 81, "Echo", 0x6a6252), slider(98, y + 72, 46, tune.track[k].echo, 0, 255, inks[k]);
        }
        key_button(12, y + 84, 54, 13, off, 0x8a8272);
        cv_centre(39, y + 94, off ? "Resting" : "Rest", off ? 0xffffff : 0x4a4438);
    }
    /* the notes */
    cv_rect(KEYS - 1, RY - 1, GX + TN_STEPS * SW - KEYS + 1, ROWS * RH + 2, 0x4a4438);
    for (int r = 0; r < ROWS; r++) {
        int n = low + ROWS - 1 - r, y = RY + r * RH;
        bool in = tn_fits(&tune, n), home = (n - tune.key + 120) % 12 == 0;
        cv_rect(GX, y, TN_STEPS * SW, RH - 1, who == DRUMMER ? 0xe4dccb : home ? 0xfff0c4 : in ? 0xfffaf0 : 0xe6dcc8);
        cv_rect(GX, y + RH - 1, TN_STEPS * SW, 1, 0xd8cdb6);
        cv_rect(KEYS, y, 42, RH, black(n) ? 0xfffdf6 : 0xfffdf6);
        if (!black(n))
            cv_rect(KEYS, y + RH - 1, 42, 1, 0xb8ae9a);
        if (black(n))
            cv_box(KEYS, y, 27, RH, 2, 0x4a4438, 0x1c1812), cv_rect(KEYS + 27, y + RH / 2, 15, 1, 0xb8ae9a);
        if (n % 12 == 0) {
            cv_font(kFontSans, 9, 0);
            ksnprintf(t, sizeof t, "C%d", n / 12 - 1);
            cv_text(KEYS + 26, y + 10, t, 0x8a8272);
        }
    }
    cv_font(kFontSans, 9, 0);
    for (int i = 0; i <= TN_STEPS; i++) {
        uint32_t c = i % 16 == 0 ? 0x8a7f68 : i % 4 == 0 ? 0xbcb098 : 0xddd2bc;
        cv_rect(GX + i * SW - (i > 0), RY, 1, ROWS * RH, c);
        if (i < TN_STEPS && i % 4 == 0) {
            ksnprintf(t, sizeof t, "%d", i / 4 % 4 + 1);
            cv_text(GX + i * SW + 3, RY - 4, t, i % 16 ? 0x8a7f68 : 0x4a4438);
        }
    }
    if (here)
        for (int y = RY; y < RY + ROWS * RH; y++)
            for (int x = GX + step * SW; x < GX + step * SW + SW - 1; x++)
                cv_set(x, y, cv_mix(cv_get(x, y), 0xffd24a, 110));
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < TN_TRACKS; k++)
            for (int i = 0; (k == who) == pass && i < p->count[k]; i++) {
                const struct tn_note *n = &p->n[k][i];
                int r = low + ROWS - 1 - n->pitch;
                if (r >= 0 && r < ROWS)
                    draw_note(GX + n->at * SW, RY + r * RH, n->len * SW - 1, pass ? here && step >= n->at && step < n->at + n->len ? cv_mix(inks[k], 0xffffff, 110) : inks[k] : pales[k], !pass);
                else if (pass)          /* there is more, that way */
                    cv_rect(GX + n->at * SW + 2, r < 0 ? RY + 1 : RY + ROWS * RH - 3, SW - 5, 2, inks[k]);
            }
    int bar = ROWS * RH * ROWS / (TN_HIGH - TN_LOW + 1), top = (TN_HIGH - (low + ROWS - 1)) * ROWS * RH / (TN_HIGH - TN_LOW + 1);
    cv_box(GX + TN_STEPS * SW + 2, RY, 8, ROWS * RH, 4, 0xcfc4ae, 0xddd4c0);
    cv_box(GX + TN_STEPS * SW + 2, RY + top, 8, bar, 4, 0x8a7f68, 0xa39880);
    /* the drums */
    cv_rect(KEYS - 1, DY - 1, GX + TN_STEPS * SW - KEYS + 1, TN_DRUMS * DH + 1, 0x4a4438);
    for (int d = 0; d < TN_DRUMS; d++) {
        int y = DY + d * DH;
        cv_rect(KEYS, y, 43, DH - 1, 0xf1e8d6);
        cv_font(kFontSans, 9, 0);
        cv_text(KEYS + 2, y + 11, tn_drums[d], 0x4a4438);
        for (int i = 0; i < TN_STEPS; i++) {
            int x = GX + i * SW, v = p->drum[d][i];
            uint32_t bg = i / 4 % 2 ? 0xe9dec8 : 0xf7efdf;
            cv_rect(x, y, SW - 1, DH - 1, here && i == step ? cv_mix(bg, 0xffd24a, 130) : bg);
            if (v)
                cv_box(x + (v == TN_LOUD ? 3 : 6), y + (v == TN_LOUD ? 2 : 4), SW - (v == TN_LOUD ? 7 : 13), DH - (v == TN_LOUD ? 5 : 9), 4,
                       here && i == step ? 0xfff0c0 : cv_mix(inks[4], 0xffffff, 80), inks[4]);
        }
    }
    /* the parts, and the song made of them */
    cv_font(kFontSans, 10, bold);
    cv_text(KEYS, PY + 16, "Parts", 0x4a4438), cv_text(KEYS, OY + 16, "Song", 0x4a4438);
    for (int i = 0; i < TN_PARTS; i++) {
        int x = GX + i * 34;
        uint32_t c = cv_mix(inks[i % 5], i < 5 ? 0xffffff : 0x000000, i < 5 ? 40 : i < 10 ? 60 : 120);
        key_button(x, PY, 30, 22, i == cur, c);
        t[0] = (char)('A' + i), t[1] = 0;
        cv_centre(x + 15, PY + 15, t, i == cur ? 0xffffff : tn_empty(&tune.part[i]) ? 0xb0a690 : 0x2a261f);
    }
    cv_font(kFontSans, 9, 0);
    cv_text(GX + TN_PARTS * 34 + 6, PY + 15, record ? "Recording: play with the keys A to ;" : "Double-click a part to put it in the song", 0x8a7f68);
    for (int i = 0; i < TN_ORDER; i++) {
        int x = GX + i * SW;
        if (i < tune.norder) {
            int k = tune.order[i];
            uint32_t c = cv_mix(inks[k % 5], k < 5 ? 0xffffff : 0x000000, k < 5 ? 40 : k < 10 ? 60 : 120);
            bool now = going && sy.only < 0 && i == at_slot;
            cv_box(x, OY, SW - 1, 24, 4, i == slot ? 0x1c1812 : cv_mix(c, 0x000000, 110), i == slot ? 0x1c1812 : cv_mix(c, 0x000000, 110));
            cv_box(x + 1 + (i == slot), OY + 1 + (i == slot), SW - 3 - 2 * (i == slot), 22 - 2 * (i == slot), 3, now ? 0xfff0a8 : cv_mix(c, 0xffffff, 70), now ? 0xffd24a : c);
            t[0] = (char)('A' + k), t[1] = 0;
            cv_font(kFontSans, 10, bold);
            cv_centre(x + SW / 2, OY + 16, t, now ? 0x2a261f : 0xffffff);
        } else {
            cv_box(x, OY, SW - 1, 24, 4, 0xd9cfba, 0xd9cfba);
            if (i == tune.norder)
                cv_rect(x + 7, OY + 11, 9, 2, 0x8a7f68), cv_rect(x + 10, OY + 8, 2, 9, 0x8a7f68);
        }
    }
    if (making >= 0) {
        cv_box(W / 2 - 170, H / 2 - 40, 340, 80, 10, 0x2a1a0e, 0x2a1a0e);
        cv_box(W / 2 - 168, H / 2 - 38, 336, 76, 9, 0xfffaf0, 0xf1e8d6);
        cv_font(kFontSans, 12, bold);
        cv_centre(W / 2, H / 2 - 10, "Making the recording\xc9", 0x2a261f);
        cv_box(W / 2 - 140, H / 2 + 6, 280, 12, 6, 0xb8ae9a, 0xcfc4ae);
        cv_box(W / 2 - 140, H / 2 + 6, MAX(280 * making / 100, 12), 12, 6, 0x7fd08c, 0x46a857);
    }
}

/* ---- files ---- */
static char file[120000];
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t t[64];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Oompah"));
}
static void name_of(char *t, int cap)   /* the tune's, without its ending */
{
    int n = has_spec ? spec.name[0] : 0, k = 0;
    while (k < n && k < cap - 1 && k < 26 && !(spec.name[k + 1] == '.' && n - k <= 5))
        t[k] = (char)spec.name[k + 1], k++;
    t[k] = 0;
    if (!k)
        ksnprintf(t, (uint32_t)cap, "My Tune");
}
static bool save(bool ask)
{
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        char t[40], u[48];
        name_of(t, sizeof t);
        ksnprintf(u, sizeof u, "%s.oom", t);
        StandardPutFile(nf_pstr(q, "Save this tune as:"), nf_pstr(name, u), &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    int n = tn_write(&tune, file, sizeof file);
    OSErr e = n < 0 ? memFullErr : app_write(&spec, file, n, app->creator, FOUR_CC('N', 'f', 'O', 'T'));
    if (e) {
        say(e == dskFulErr ? "The disk is full: the tune was not saved." : "The tune could not be saved there.");
        return false;
    }
    saved_tune = tune;
    set_title();
    return true;
}
static bool may_leave(void)
{
    if (!memcmp(&tune, &saved_tune, sizeof tune))
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return true;
    default: return false;
    }
}
static void look_at_notes(void)         /* so that some can be seen */
{
    const struct tn_part *p = &tune.part[cur];
    int a = 999, b = 0;
    if (who == DRUMMER)
        return;
    for (int i = 0; i < p->count[who]; i++)
        a = MIN(a, p->n[who][i].pitch), b = MAX(b, p->n[who][i].pitch);
    if (a <= b && (a < low || b >= low + ROWS))
        low = MIN(MAX((a + b) / 2 - ROWS / 2, TN_LOW), TN_HIGH - ROWS + 1);
}
static void fresh(void)                 /* the tune is a new one */
{
    sy_stop(&sy);
    saved_tune = tune;
    npast = at_past = slot = who = 0;
    cur = tune.order[0];
    look_at_notes();
    set_title();
    app_dirty = true;
}
static void open_tune(const FSSpec *s)
{
    int16_t ref;
    int32_t n = sizeof file;
    if (!may_leave())
        return;
    if (FSpOpenDF(s, fsRdPerm, &ref) != noErr) {
        say("That tune could not be opened.");
        return;
    }
    OSErr e = FSRead(ref, &n, file);
    FSClose(ref);
    has_spec = (!e || e == eofErr) && tn_read(&tune, file, (int)n);
    if (has_spec)
        spec = *s;
    else
        say("That is not one of Oompah's tunes.");
    fresh();
}
static int put4(uint8_t *b, int n, const char *s) { memcpy(b + n, s, 4); return n + 4; }
static int le(uint8_t *b, int n, uint32_t v, int k) { while (k--) b[n++] = (uint8_t)v, v >>= 8; return n; }
static int info(uint8_t *b, int n, const char *id, const char *s)
{
    int k = (int)strlen(s) + 1;
    n = le(b, put4(b, n, id), (uint32_t)k, 4);
    memcpy(b + n, s, (size_t)k);
    n += k;
    if (k & 1)
        b[n++] = 0;
    return n;
}
static OSErr make_sound(const FSSpec *to, const char *title)    /* the song, as a sound file */
{
    enum { BIT = 8192 };
    static int16_t pcm[BIT * 2];
    static struct sy other;
    uint8_t h[256];
    int16_t ref;
    int32_t k, whole = 0;
    silence();                          /* the echo is needed for this */
    sy_stop(&sy);
    OSErr e = FSpCreate(to, FOUR_CC('N', 'f', 'J', 'b'), FOUR_CC('W', 'A', 'V', 'E'), smSystemScript);
    if ((e && e != dupFNErr) || (e = FSpOpenDF(to, fsRdWrPerm, &ref)) != noErr)
        return e;
    int n = le(h, put4(h, 0, "RIFF"), 0, 4);
    n = put4(h, put4(h, n, "WAVE"), "fmt ");
    n = le(h, n, 16, 4), n = le(h, n, 1, 2), n = le(h, n, 2, 2), n = le(h, n, RATE, 4), n = le(h, n, RATE * 4, 4), n = le(h, n, 4, 2), n = le(h, n, 16, 2);
    int list = n = put4(h, n, "LIST");
    n = put4(h, n + 4, "INFO");
    n = info(h, n, "INAM", title), n = info(h, n, "IART", "The Oompah Band"), n = info(h, n, "IPRD", "Made on Ninefold");
    le(h, list, (uint32_t)(n - list - 4), 4);
    int data = n = put4(h, n, "data");
    n += 4;
    k = n;
    e = FSWrite(ref, &k, h);
    for (int i = 0; i < tune.norder; i++)
        whole += TN_STEPS * RATE * 15 / tune.tempo;
    sy_init(&other, RATE);
    sy_play(&other, 0, -1, false);
    int32_t done = 0;
    int loud = 1, after = 0;
    while (!e && (!other.over || (loud > 60 && after < 5 * RATE))) {    /* and until the echo has died away */
        sy_render(&other, &tune, pcm, BIT);
        after += other.over ? BIT : 0;
        loud = 0;
        for (int i = 0; i < BIT * 2; i += 7)
            loud = MAX(loud, ABS(pcm[i]));
        k = sizeof pcm;                 /* the lowest byte first, as it is here */
        e = FSWrite(ref, &k, pcm);
        done += k;
        making = (int)MIN((int64_t)done / 4 * 100 / whole, 100);
        app_dirty = true;
        app_present();
    }
    if (!e)
        e = SetEOF(ref, n + done);
    le(h, 4, (uint32_t)(n + done - 8), 4), le(h, data, (uint32_t)done, 4);
    k = n;
    if (!e && (e = SetFPos(ref, fsFromStart, 0)) == noErr)
        e = FSWrite(ref, &k, h);
    FSClose(ref);
    making = -1;
    sy_quiet(&sy);
    app_dirty = true;
    app_present();                      /* the bar goes before anything is said */
    return e;
}
static void to_jukebox(bool ask)
{
    FSSpec to;
    char t[40], p[96];
    name_of(t, sizeof t);
    OSErr e;
    if (ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        ksnprintf(p, sizeof p, "%s.wav", t);
        StandardPutFile(nf_pstr(q, "Save the recording as:"), nf_pstr(name, p), &r);
        if (!r.sfGood)
            return;
        to = r.sfFile;
        e = noErr;
    } else {
        int32_t id;
        FSSpec dir;
        if (NFPathToSpec("/boot/Music", &dir) == fnfErr)
            FSpDirCreate(&dir, smSystemScript, &id);
        ksnprintf(p, sizeof p, "/boot/Music/%s.wav", t);
        e = NFPathToSpec(p, &to);
        e = e == fnfErr ? noErr : e;
    }
    if (!e)
        e = make_sound(&to, t);
    if (e) {
        say(e == dskFulErr ? "The disk is full: the recording is not all there." : "The recording could not be saved there.");
        return;
    }
    if (!ask) {
        char m[160];
        ksnprintf(m, sizeof m, "\"%s\" is in the Music folder. Jukebox finds it when it is opened, or with Look for New Music in its File menu.", t);
        say(m);
    }
}

/* ---- the mouse ---- */
static enum { NOTHING, MOVING, LENGTH, STROKES, SCROLL, SLIDE, KEYS_DOWN, ORDER } doing;
static struct tn_part before;           /* the part, as it was when the button went down */
static int held, from_step, from_pitch, last_step, last_pitch, stroke, stroke_drum, moved;
static struct { uint8_t *v; int x, w, lo, hi; } sl;
static bool slide_at(int x, int y, int sx, int sy_, int w, uint8_t *v, int lo, int hi)
{
    if (x < sx - 4 || x > sx + w + 4 || y < sy_ - 3 || y > sy_ + 14)
        return false;
    remember();
    sl.v = v, sl.x = sx, sl.w = w, sl.lo = lo, sl.hi = hi;
    doing = SLIDE;
    return true;
}
static void slide(int x) { *sl.v = (uint8_t)MIN(MAX(sl.lo + ((x - 4 - sl.x) * (sl.hi - sl.lo) + (sl.w - 8) / 2) / (sl.w - 8), sl.lo), sl.hi); }
static void command(int menu, int item);
static void menus(void);
static void pop(int menu, int x, int y, int item)
{
    Point p = { (int16_t)y, (int16_t)x };
    SetPort(app_win);
    LocalToGlobal(&p);
    menus();
    int32_t mc = PopUpMenuSelect(GetMenuHandle((int16_t)menu), p.v, p.h, (int16_t)item);
    if (mc & 0xffff)
        command(menu, (int)(mc & 0xffff));
}
static void go_to_part(int k)
{
    cur = k;
    if (sy.playing && sy.only >= 0)
        sy.only = k;
    look_at_notes();
}
static void add_to_song(void)
{
    if (tune.norder >= TN_ORDER) {
        SysBeep(10);
        return;
    }
    remember();
    int at = slot < tune.norder ? slot + 1 : tune.norder;
    memmove(tune.order + at + 1, tune.order + at, (size_t)(tune.norder - at));
    tune.order[at] = (uint8_t)cur;
    tune.norder++;
    slot = at;
}
static void take_from_song(void)
{
    if (tune.norder < 2 || slot >= tune.norder) {
        SysBeep(10);
        return;
    }
    remember();
    memmove(tune.order + slot, tune.order + slot + 1, (size_t)(tune.norder - slot - 1));
    tune.order[--tune.norder] = 0;
    slot = MIN(slot, tune.norder - 1);
}
static void press_panel(int x, int y)
{
    int k = (y - RY + 8) / CARD, in = y - (RY - 8 + k * CARD);
    if (y < RY - 8 || k > 4)
        return;
    who = k;
    look_at_notes();
    if (x < 68 && in >= 83) {
        remember();
        if (k == DRUMMER)
            tune.drum_mute ^= 1;
        else
            tune.track[k].mute ^= 1;
    } else if (slide_at(x, in, 98, 36, 46, k == DRUMMER ? &tune.drum_vol : &tune.track[k].vol, 0, 255) ||
               (k != DRUMMER && (slide_at(x, in, 98, 54, 46, &tune.track[k].pan, 0, 255) || slide_at(x, in, 98, 72, 46, &tune.track[k].echo, 0, 255)))) {
        slide(x);
    } else if (k == DRUMMER) {
        hit(6);
    } else if (x > 68 && in < 34) {
        app_present();
        pop(M_PLAYER, 70, y - in + 10, tune.track[k].inst + 1);
    }
}
static void press(int x, int y, int clicks, int mods)
{
    struct tn_part *p = &tune.part[cur];
    int step = (x - GX) / SW, pitch = low + ROWS - 1 - (y - RY) / RH;
    doing = NOTHING;
    app_dirty = true;
    if (y < 44) {
        if (x >= 10 && x < 54)
            play_or_stop();
        else if (x >= 62 && x < 190) {
            bool was = sy.playing;
            song = x < 126;
            if (was)
                play(slot < tune.norder ? slot : 0);
        } else if (x >= 200 && x < 234) {
            record = !record;
        } else if (slide_at(x, y, 252, 25, 130, &tune.tempo, 40, 240) || slide_at(x, y, 400, 25, 90, &tune.swing, 0, 100)) {
            slide(x);
        } else if (x >= 510 && x < 640) {
            pop(M_KEY, 512, 10, tune.key + 1);
        }
    } else if (x < PANEL) {
        press_panel(x, y);
    } else if (y >= RY && y < RY + ROWS * RH) {
        if (x >= GX + TN_STEPS * SW) {
            doing = SCROLL, last_pitch = y, from_pitch = low;
        } else if (who == DRUMMER) {
            who = 0;                    /* the notes are somebody else's */
        } else if (x < GX) {
            if (x >= KEYS)
                doing = KEYS_DOWN, last_pitch = pitch, note_on(who, pitch);
        } else {
            held = tn_at(p, who, step, pitch);
            moved = 0, last_step = from_step = step, last_pitch = from_pitch = pitch;
            remember();
            if (held < 0) {
                held = tn_put(p, who, step, len, pitch);
                if (held < 0) {
                    SysBeep(10);
                    return;
                }
                doing = LENGTH, before = *p;
                last_step = -1;
            } else {
                const struct tn_note *n = &p->n[who][held];
                doing = x >= GX + (n->at + n->len) * SW - 7 ? LENGTH : MOVING;
                before = *p;
            }
            note_on(who, pitch);
        }
    } else if (y >= DY && y < DY + TN_DRUMS * DH && x >= KEYS && x < GX + TN_STEPS * SW) {
        int d = (y - DY) / DH;
        who = DRUMMER;
        if (x < GX) {
            hit(d);
            return;
        }
        remember();
        int v = p->drum[d][step];
        stroke = v == 0 ? (mods & shiftKey ? TN_SOFT : TN_LOUD) : v == TN_LOUD ? TN_SOFT : 0;
        p->drum[d][step] = (uint8_t)stroke;
        stroke_drum = d;
        if (stroke && !sy.playing)
            hit(d);
        doing = STROKES;
    } else if (y >= PY && y < PY + 22 && x >= GX && x < GX + TN_PARTS * 34) {
        go_to_part((x - GX) / 34);
        if (clicks == 2)
            add_to_song();
    } else if (y >= OY && y < OY + 24 && x >= GX && x < GX + TN_ORDER * SW) {
        if (step < tune.norder) {
            slot = step;
            go_to_part(tune.order[slot]);
            doing = ORDER;
            moved = 0;
        } else {
            slot = tune.norder;
            add_to_song();
        }
    }
}
static void drag(int x, int y)
{
    struct tn_part *p = &tune.part[cur];
    int step = MIN(MAX((x - GX) / SW, 0), TN_STEPS - 1), pitch = low + ROWS - 1 - MIN(MAX((y - RY) / RH, 0), ROWS - 1);
    app_dirty = true;
    switch (doing) {
    case SLIDE: slide(x); break;
    case SCROLL: low = MIN(MAX(from_pitch - (y - last_pitch) * (TN_HIGH - TN_LOW + 1) / (ROWS * RH), TN_LOW), TN_HIGH - ROWS + 1); break;
    case KEYS_DOWN:
        if (pitch != last_pitch)
            notes_off(), note_on(who, pitch), last_pitch = pitch;
        break;
    case STROKES:
        if (x >= GX && x < GX + TN_STEPS * SW)
            p->drum[stroke_drum][step] = (uint8_t)stroke;
        break;
    case LENGTH:
    case MOVING: {
        struct tn_note n = before.n[who][held];
        if (step == last_step && pitch == last_pitch)
            break;
        if (doing == LENGTH && step == (last_step < 0 ? from_step : last_step))
            break;
        moved = 1;
        *p = before;                    /* so that notes passed over come back */
        tn_drop(p, who, held);
        if (doing == LENGTH) {
            n.len = (uint8_t)MAX(step - n.at + 1, 1);
            len = n.len;
        } else {
            n.at = (uint8_t)MIN(MAX(n.at + step - from_step, 0), TN_STEPS - n.len);
            n.pitch = (uint8_t)MIN(MAX(n.pitch + pitch - from_pitch, TN_LOW), TN_HIGH);
            if (pitch != last_pitch)
                notes_off(), note_on(who, n.pitch);
        }
        tn_put(p, who, n.at, n.len, n.pitch);
        last_step = step, last_pitch = pitch;
        break;
    }
    case ORDER:
        if (x >= GX && step < tune.norder && step != slot) {
            if (!moved)
                remember(), moved = 1;
            uint8_t k = tune.order[slot];
            tune.order[slot] = tune.order[step], tune.order[step] = k;
            slot = step;
        }
        break;
    default:
        app_dirty = false;
    }
}
static void release(int x, int y)
{
    (void)x, (void)y;
    if (doing == MOVING && !moved) {    /* a click on a note takes it out */
        tn_drop(&tune.part[cur], who, held);
        app_dirty = true;
    }
    if (doing == MOVING || doing == LENGTH || doing == KEYS_DOWN)
        notes_off();
    doing = NOTHING;
}

/* ---- menus and keys ---- */
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), t = GetMenuHandle(M_TUNE), k = GetMenuHandle(M_KEY), v = GetMenuHandle(M_PLAYER);
    uint8_t p[32];
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    ABLE(e, E_UNDO, at_past > 0);
    ABLE(e, E_REDO, at_past < npast);
    ABLE(e, E_PASTE, has_clip);
    ABLE(e, E_TAKE, tune.norder > 1 && slot < tune.norder);
    ABLE(e, E_ADD, tune.norder < TN_ORDER);
    SetMenuItemText(t, T_PLAY, nf_pstr(p, sy.playing ? "Stop" : "Play"));
    CheckItem(t, T_SONG, song);
    CheckItem(t, T_RECORD, record);
    for (int i = 0; i < 12; i++)
        CheckItem(k, (int16_t)(i + 1), tune.key == i);
    for (int i = 0; i < TN_SCALES; i++)
        CheckItem(k, (int16_t)(i + 14), tune.scale == i);
    for (int i = 0; i < SY_INSTS; i++) {
        CheckItem(v, (int16_t)(i + 1), who != DRUMMER && tune.track[who].inst == i);
        ABLE(v, (int16_t)(i + 1), who != DRUMMER);
    }
}
static void command(int menu, int item)
{
    struct tn_part *p = &tune.part[cur];
    app_dirty = true;
    if (menu == M_FILE) {
        if (item == F_NEW && may_leave())
            tn_new(&tune), has_spec = false, fresh();
        else if (item == F_OPEN) {
            StandardFileReply r;
            StandardGetFile(NULL, -1, NULL, &r);
            if (r.sfGood)
                open_tune(&r.sfFile);
        } else if (item == F_SAVE || item == F_SAVE_AS)
            save(item == F_SAVE_AS);
        else if (item == F_JUKEBOX || item == F_SOUND)
            to_jukebox(item == F_SOUND);
        else if (item == F_QUIT)
            app_quit = true;
    } else if (menu == M_EDIT) {
        if (item == E_UNDO || item == E_REDO)
            undo(item == E_REDO);
        else if (item == E_COPY || item == E_CUT)
            clip = *p, has_clip = true;
        if (item == E_CUT || item == E_CLEAR)
            remember(), memset(p, 0, sizeof *p);
        else if (item == E_PASTE && has_clip)
            remember(), *p = clip, look_at_notes();
        else if (item == E_ADD)
            add_to_song();
        else if (item == E_TAKE)
            take_from_song();
    } else if (menu == M_TUNE) {
        static const int8_t by[4] = { 1, -1, 12, -12 };
        if (item == T_PLAY)
            play_or_stop();
        else if (item == T_START)
            slot = 0, play(0);
        else if (item == T_SONG)
            song = !song;
        else if (item == T_RECORD)
            record = !record;
        else if (item == T_TUNE || item == T_DRUMS) {
            remember();
            tn_seed ^= TickCount() * 2654435761u;
            tn_seed += !tn_seed;
            if (item == T_TUNE)
                tn_make_tune(&tune, p), look_at_notes();
            else
                tn_make_drums(p);
        } else if (item >= T_UP) {
            remember();
            if (!tn_shift(p, who == DRUMMER ? -1 : who, by[item - T_UP]))
                at_past--, SysBeep(10);
            look_at_notes();
        }
    } else if (menu == M_KEY) {
        remember();
        if (item <= 12)
            tune.key = (uint8_t)(item - 1);
        else if (item >= 14)
            tune.scale = (uint8_t)(item - 14);
    } else if (menu == M_PLAYER && who != DRUMMER) {
        remember();
        tune.track[who].inst = (uint8_t)(item - 1);
        note_on(who, 60);
        off_at = TickCount() + 24;
    }
}
static void typed(int semitone)         /* the letters are a keyboard */
{
    int pitch = 12 * (octave + 1) + semitone, s, step;
    if (who == DRUMMER) {
        hit(semitone % TN_DRUMS);
        if (record && now_playing(&s, &step)) {
            remember();
            tune.part[sy.only >= 0 ? sy.only : tune.order[MIN(s, tune.norder - 1)]].drum[semitone % TN_DRUMS][step] = TN_LOUD;
        }
        return;
    }
    if (pitch > TN_HIGH)
        return;
    notes_off();
    note_on(who, pitch);
    off_at = TickCount() + 14;
    if (record && now_playing(&s, &step)) {
        remember();
        tn_put(&tune.part[sy.only >= 0 ? sy.only : tune.order[MIN(s, tune.norder - 1)]], who, step, len, pitch);
    }
}
static void key(int ch, int vk, int mods)
{
    static const char piano[] = "awsedftgyhujkolp;'";
    (void)vk, (void)mods;
    app_dirty = true;
    if (ch == ' ')
        play_or_stop();
    else if (ch == 13 || ch == 3)
        slot = 0, play(0);
    else if (ch == 8 || ch == 0x7f)
        take_from_song();
    else if (ch == 0x1e)
        low = MIN(low + 2, TN_HIGH - ROWS + 1);
    else if (ch == 0x1f)
        low = MAX(low - 2, TN_LOW);
    else if (ch == 0x1c || ch == 0x1d) {
        slot = MIN(MAX(slot + (ch == 0x1c ? -1 : 1), 0), tune.norder - 1);
        go_to_part(tune.order[slot]);
    } else if (ch == 9)
        who = (who + 1) % 5, look_at_notes();
    else if (ch == 'z' || ch == 'x')
        octave = MIN(MAX(octave + (ch == 'x' ? 1 : -1), 1), 7);
    else if (ch >= '1' && ch <= '5')
        who = ch - '1', look_at_notes();
    else
        for (int i = 0; piano[i]; i++)
            if (ch == piano[i])
                typed(i);
}

static void tick(void)
{
    static int was_step = -1, was_slot = -1;
    int s = -1, step = -1;
    if (off_at && (int32_t)(TickCount() - off_at) >= 0)
        off_at = 0, notes_off();
    if (!chan)
        return;
    bool going = now_playing(&s, &step), noise = going || sy.playing;
    for (int i = 0; i < 5; i++) {
        int to = MIN(sy.peak[i] / 70, 100);
        sy.peak[i] = sy.peak[i] * 3 / 4;
        int next = to > level[i] ? to : level[i] - (level[i] + 7) / 8;
        if (next / 6 != level[i] / 6)
            app_dirty = true;
        level[i] = MAX(next, 0);
        noise |= level[i] > 1;
    }
    static uint32_t moved_at;           /* the band moves about, a few times a second */
    if (noise && TickCount() - moved_at >= 5)
        moved_at = TickCount(), app_dirty = true;
    if (!going)
        s = step = -1;
    if (s != was_slot || step != was_step) {
        if (going && song && sy.only < 0 && s != was_slot && s < tune.norder && doing == NOTHING)
            cur = tune.order[s];        /* the page turns with the music */
        was_slot = s, was_step = step;
        app_dirty = true;
    }
    if (noise)
        quiet_since = TickCount();
    else if (TickCount() - quiet_since > 300)
        silence();
}
static void start(void)
{
    sy_init(&sy, RATE);
    tn_seed = TickCount() | 1;
    tn_new(&tune);
    MenuHandle v = GetMenuHandle(M_PLAYER);
    uint8_t p[32];
    for (int i = 0; i < SY_INSTS; i++)
        AppendMenu(v, nf_pstr(p, sy_insts[i].name));
    fresh();
}
static bool closing(void)
{
    if (!may_leave())
        return false;
    silence();
    return true;
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    low = MIN(MAX(low - n, TN_LOW), TN_HIGH - ROWS + 1);
    app_dirty = true;
}

int main(void)
{
    static struct app a = { "Oompah", FOUR_CC('N', 'f', 'O', 'm'), W, H, 2, true, start, tick, draw, press, drag, release, key, menus, command,
                            open_tune, closing };
    a.wheel = wheel;
    return app_run(&a);
}
