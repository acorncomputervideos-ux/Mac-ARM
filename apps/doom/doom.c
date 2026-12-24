/*
 * Ninefold Doom: Ninefold's side of the port (original; docs/DOOM.md).
 * Choosing a game, the window and the whole screen, keys, the mouse and
 * the sound. The engine is id Software's, fetched by scripts/fetch-doom.sh
 * and not part of this repository; the program the two make together is
 * under the engine's licence, the GNU GPL version 2.
 */
#include "apps/common/app.h"
#include "apps/doom/port.h"

enum { W = 640, H = 480, DW = 320, DH = 200, RATE = 44100, BUF = 1536 };
enum { M_GAME = 129, I_ADD = 1, I_FULL = 3, I_MOUSE, I_KEYS = 6, I_QUIT = 8 };
enum { B_PLAY = 1, B_FULL, B_ADD };
#define DATA "/boot/Applications/Doom Files"
#define KEPT "/boot/ninefold/Preferences/Ninefold Doom"

static struct { uint32_t magic; bool full, mouse; char game[200], extra[200], brought[200]; } prefs;
static bool playing;                    /* the engine has started */
char port_saves[40];

/* ================================================================
 * The picture: 320 x 200 for a screen of 4 to 3. Each of its pixels keeps
 * its hard edge; only those of the screen's that fall across an edge are
 * mixed.
 * ================================================================ */
struct mix { int16_t at; uint8_t next; };       /* next: how much of the one after, of 32 */
static struct mix across[2048], down[2048];
static int map_w, map_h;
static void map(struct mix *m, int n, int from)
{
    for (int i = 0; i < n; i++) {
        int p = (int)(((int64_t)(2 * i + 1) * from * 65536 / n - 65536) / 2), at = p >> 16;
        int64_t t = ((int64_t)(p & 65535) - 32768) * n / from + 32768;          /* the mixing takes one screen pixel */
        int w = (int)(MIN(MAX(t, 0), 65536) >> 11);
        if (at < 0)
            at = 0, w = 0;
        if (at >= from - 1)
            at = from - 1, w = 0;
        if (w == 32)
            at++, w = 0;
        m[i] = (struct mix){ (int16_t)at, (uint8_t)w };
    }
}
static inline uint32_t blend(uint32_t a, uint32_t b, uint32_t w)
{
    return ((((a & 0xff00ff) * (32 - w) + (b & 0xff00ff) * w) >> 5) & 0xff00ff) |
           ((((a >> 8 & 0xff00ff) * (32 - w) + (b >> 8 & 0xff00ff) * w) >> 5 & 0xff00ff) << 8);
}
static void enlarge(const uint8_t *px, const uint32_t *pal, uint32_t *out, int row, int w, int h)
{
    static uint32_t line[2][2048];
    int have[2] = { -1, -1 };
    if (map_w != w || map_h != h)
        map(across, map_w = w, DW), map(down, map_h = h, DH);
    for (int y = 0; y < h; y++, out += row) {
        const uint32_t *l[2] = { 0, 0 };
        for (int k = 0; k < (down[y].next ? 2 : 1); k++) {
            int s = down[y].at + k, i = s & 1;
            if (have[i] != s) {
                const uint8_t *p = px + s * DW;
                have[i] = s;
                for (int x = 0; x < w; x++) {
                    uint32_t c = pal[p[across[x].at]];
                    line[i][x] = across[x].next ? blend(c, pal[p[across[x].at + 1]], across[x].next) : c;
                }
            }
            l[k] = line[i];
        }
        if (!l[1])
            memcpy(out, l[0], (size_t)w * 4);
        else
            for (int x = 0; x < w; x++)
                out[x] = blend(l[0][x], l[1][x], down[y].next);
    }
}
static Rect place(void)                 /* on the whole screen: the largest 4 to 3 */
{
    int w = MIN(app_full.w, app_full.h * 4 / 3), h = MIN(app_full.h, w * 3 / 4), x = (app_full.w - w) / 2, y = (app_full.h - h) / 2;
    return (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
}
void port_show(const uint8_t *px, const uint32_t pal[256])
{
    if (app_fullwin) {
        Rect r = place(), to = r, all;
        cv_use(&app_full);
        enlarge(px, pal, cv_px + r.top * app_full.w + r.left, app_full.w, r.right - r.left, r.bottom - r.top);
        SetPort(app_fullwin);
        GetPortRect(&all);
        int by = MAX((all.right - all.left) / app_full.w, 1);
        to = (Rect){ (int16_t)(r.top * by), (int16_t)(r.left * by), (int16_t)(r.bottom * by), (int16_t)(r.right * by) };
        cv_show(&app_full, &r, &to);
        cv_use(&app_canvas);
        return;
    }
    cv_use(&app_canvas);
    enlarge(px, pal, cv_px, W, W, H);
    Rect r = { 0, 0, H, W };
    SetPort(app_win);
    cv_show(&app_canvas, &r, &r);
}
static void full(bool on)
{
    if (on == (app_fullwin != 0))
        return;
    if (!on) {
        app_end_full();
        return;
    }
    if (!app_go_full()) {
        SysBeep(10);
        return;
    }
    memset(cv_px, 0, (size_t)app_full.w * (size_t)app_full.h * 4);
    app_show_full();
}

/* ================================================================
 * Time, which stops when the game does.
 * ================================================================ */
static uint32_t ticked;                 /* TickCount when the game last had its turn */
uint32_t port_ms(void)
{
    static uint32_t was, sum;           /* in 60ths */
    uint32_t now = TickCount();
    if (was)
        sum += MIN(now - was, 15u);
    was = ticked = now;
    return (uint32_t)((uint64_t)sum * 1000 / 60);
}
void port_sleep(void)
{
    EventRecord e;
    WaitNextEvent(0, &e, 1, 0);
}

/* ================================================================
 * Keys. The engine wants to know when each goes down and up. Going down
 * comes as an event; going up is seen in GetKeys.
 * ================================================================ */
/* Of the Mac's virtual key codes: the engine's (its doomkeys.h). */
static const uint8_t doom_key[128] = {
    'a', 's', 'd', 'f', 'h', 'g', 'z', 'x', 'c', 'v', '`', 'b', 'q', 'w', 'e', 'r',
    'y', 't', '1', '2', '3', '4', '6', '5', '=', '9', '7', '-', '8', '0', ']', 'o',
    'u', '[', 'i', 'p', 13, 'l', 'j', '\'', 'k', ';', '\\', 0xa0, '/', 'n', 'm', 0xa1,
    9, 0xa2, '`', 127, 0, 27, 0, 0, 0xb6, 0, 0xb8, 0xa3, 0xb6, 0xb8, 0xa3, 0,
    [0x43] = '*', [0x45] = '+', [0x4b] = '/', [0x4c] = 13, [0x4e] = '-', [0x51] = '=',
    [0x53] = '1', '2', '3', '4', '5', '6', '7', [0x5b] = '8', '9',
    [0x7a] = 0xbb, [0x78] = 0xbc, [0x63] = 0xbd, [0x76] = 0xbe, [0x60] = 0xbf, [0x61] = 0xc0, [0x62] = 0xc1, [0x64] = 0xc2,
    [0x65] = 0xc3, [0x6d] = 0xc4, [0x67] = 0xd7, [0x6f] = 0xd8,
    [0x73] = 0xc7, [0x74] = 0xc9, [0x75] = 0xd3, [0x77] = 0xcf, [0x79] = 0xd1, [0x71] = 0xff,
    [0x7b] = 0xac, [0x7c] = 0xae, [0x7d] = 0xaf, [0x7e] = 0xad,
};
/* The left hand walks too: W, A, S, D and E do what the arrows and Space
 * do, and still are letters (for the codes that everybody knows). */
static int walks(int vk) { return vk == 0x0d ? 0xad : vk == 1 ? 0xaf : vk == 0 ? 0xa0 : vk == 2 ? 0xa1 : vk == 0x0e ? 0xa2 : 0; }

static struct { uint8_t sent; uint32_t since; } held[128];      /* sent: the engine's key that is down for it */
static int turned;                      /* of the wheel */
static uint32_t clicked;                /* when the button went down: a quick click fires too */
static bool map_down(const KeyMap k, int vk) { return ((const uint8_t *)k)[vk >> 3] >> (vk & 7) & 1; }
static void key_up(int vk)
{
    if (held[vk].sent)
        glue_key(false, held[vk].sent, 0);
    held[vk].sent = 0;
}
static void key_down(int vk, int ch, bool again)
{
    int d = doom_key[vk], walk = glue_playing() ? walks(vk) : 0;
    if (!d)
        return;
    held[vk].since = TickCount();
    if (again && glue_playing() && held[vk].sent)
        return;                         /* a key that repeats is for typing */
    if (!again)
        key_up(vk);                     /* pressed twice before anyone looked */
    /* One event with both meanings: two would spoil the codes, which want one letter after another. */
    held[vk].sent = (uint8_t)(walk ? walk : d);
    glue_key(true, held[vk].sent, ch == 8 ? 127 : ch ? ch : d < 128 ? d : 0);
}
static void let_go_all(void)
{
    for (int i = 0; i < 128; i++)
        key_up(i);
}
static bool take(const EventRecord *e)
{
    if (!playing)
        return false;
    int vk = (int)(e->message >> 8 & 127);
    switch (e->what) {
    case keyDown:
    case autoKey:
        if (e->modifiers & cmdKey)
            return false;
        key_down(vk, (int)(e->message & charCodeMask), e->what == autoKey);
        return true;
    case mouseDown: {
        KeyMap k;
        GetKeys(k);
        if (!app_fullwin)
            return false;
        if (e->modifiers & controlKey && !map_down(k, 0x3b) && glue_playing())  /* the other button */
            glue_key(true, 0xa2, 0), glue_key(false, 0xa2, 0);
        else if (!glue_playing())
            glue_key(true, 13, 13), glue_key(false, 13, 0);
        else
            clicked = TickCount();
        return true;
    }
    case mouseUp:
        return true;
    }
    return false;
}
static bool on_event(const EventRecord *e)
{
    EventRecord next;
    bool mine = take(e);
    /* Then all that was typed since, in its order, and not one key a frame. */
    while (mine && EventAvail(keyDownMask | autoKeyMask, &next) && !(next.modifiers & cmdKey) && GetNextEvent(keyDownMask | autoKeyMask, &next))
        take(&next);
    return mine;
}
void port_poll(void)
{
    static const uint8_t mods[] = { 0x38, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e };
    KeyMap k;
    GetKeys(k);
    for (unsigned i = 0; i < sizeof mods; i++)
        if (map_down(k, mods[i]) != (held[mods[i]].sent != 0)) {
            if (held[mods[i]].sent)
                key_up(mods[i]);
            else
                key_down(mods[i], 0, false);
        }
    for (int i = 0; i < 128; i++)       /* a tap lasts long enough to be seen */
        if (held[i].sent && !map_down(k, i) && TickCount() - held[i].since >= 6)
            key_up(i);
    for (; turned; turned += turned > 0 ? -1 : 1)
        glue_key(true, turned > 0 ? 0xe1 : 0xe0, 0), glue_key(false, turned > 0 ? 0xe1 : 0xe0, 0);

    /* The mouse turns. At the side of the screen it can't go on, so there it goes on turning. */
    static int was = -1, pressed;
    if (!app_fullwin || !prefs.mouse || !glue_playing()) {
        was = -1;
        if (pressed)
            glue_mouse(pressed = 0, 0);
        return;
    }
    Point p;
    Rect all;
    SetPort(app_fullwin);
    GetPortRect(&all);
    GetMouse(&p);
    int by = was < 0 ? 0 : (p.h - was) * 3, b = Button() || (clicked && TickCount() - clicked < 6);
    was = p.h;
    by += p.h <= 1 ? -48 : p.h >= all.right - 2 ? 48 : 0;
    if (by || b != pressed)
        glue_mouse(pressed = b, by);
}

/* ================================================================
 * Sound
 * ================================================================ */
static SndChannelPtr chan;
static Ptr hdr, buf[2];
static void fill(int i)
{
    static int16_t made[BUF * 2];
    int16_t *to = (int16_t *)(void *)Gn(buf[i] + 16, BUF * 4);
    if (playing && TickCount() - ticked < 45)
        glue_sound(made, BUF);
    else
        memset(made, 0, sizeof made);   /* the game is waiting */
    for (int k = 0; k < BUF * 2; k++)
        to[k] = (int16_t)__builtin_bswap16((uint16_t)made[k]);
    wr32(buf[i], BUF);
    wr32(buf[i] + 4, 1);                /* ready */
}
static void back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd == SND_DOUBLEBACK)
        fill(cmd->param1 & 1);
}
static void silence(void)
{
    if (chan)
        SndDisposeChannel(chan, true);
    chan = 0;
}
static void sound(void)
{
    hdr = NewPtrClear(24), buf[0] = NewPtrClear(16 + BUF * 4), buf[1] = NewPtrClear(16 + BUF * 4);
    if (!hdr || !buf[0] || !buf[1] || SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        return;
    }
    SndSetNativeCallBack(chan, back);
    wr16(hdr, 2), wr16(hdr + 2, 16), wr16(hdr + 4, 0), wr16(hdr + 6, 0);
    wr32(hdr + 8, (uint32_t)RATE << 16), wr32(hdr + 12, buf[0]), wr32(hdr + 16, buf[1]);
    fill(0), fill(1);
    if (SndPlayDoubleBuffer(chan, hdr) != noErr)
        silence();
}

/* ================================================================
 * Leaving
 * ================================================================ */
void port_say(const char *s) { kprintf("%s", s); }
static void tell(const char *s)
{
    Str255 t;
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    Alert(129, NULL);
}
_Noreturn void port_leave(const char *why)
{
    silence();
    full(false);
    if (why)
        tell(why);
    ExitToShell();
    for (;;)
        ;
}

/* ================================================================
 * Choosing a game. A data file (.wad) is an IWAD, a whole game, or a PWAD,
 * something to add to one.
 * ================================================================ */
struct wad { char path[200], name[64]; bool whole; };
static struct wad wads[24];
static int nwads, chosen = -1, extra = -1;
static uint8_t title[DW * DH];
static uint32_t title_pal[256];
static bool have_title;

static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool part(int16_t ref, uint32_t at, void *to, int32_t n)
{
    int32_t k = n;
    return SetFPos(ref, fsFromStart, (int32_t)at) == noErr && FSRead(ref, &k, to) == noErr && k == n;
}
static bool ends(const char *s, const char *with)       /* with: small letters */
{
    size_t n = strlen(s), k = strlen(with);
    for (size_t i = 0; i < k; i++)
        if (n < k || (s[n - k + i] | 32) != (with[i] | 32))
            return false;
    return true;
}
static void add_wad(const FSSpec *spec)
{
    static const char *const known[][2] = {
        { "freedoom1.wad", "Freedoom: Phase 1" }, { "freedoom2.wad", "Freedoom: Phase 2" }, { "freedm.wad", "FreeDM" }, { "doom1.wad", "Doom Shareware" },
        { "doom2.wad", "Doom II" }, { "doom.wad", "Doom" }, { "tnt.wad", "TNT: Evilution" }, { "plutonia.wad", "The Plutonia Experiment" },
        { "chex.wad", "Chex Quest" },
    };
    struct wad *w = &wads[nwads];
    uint8_t h[12];
    int16_t ref;
    if (nwads == (int)ARRAY_SIZE(wads) || NFSpecToPath(spec, w->path, sizeof w->path) != noErr)
        return;
    for (int i = 0; i < nwads; i++)
        if (!strcmp(wads[i].path, w->path))
            return;
    if (FSpOpenDF(spec, fsRdPerm, &ref) != noErr)
        return;
    bool ok = part(ref, 0, h, 12) && (h[0] == 'I' || h[0] == 'P') && h[1] == 'W' && h[2] == 'A' && h[3] == 'D';
    FSClose(ref);
    if (!ok)
        return;
    w->whole = h[0] == 'I';
    ksnprintf(w->name, sizeof w->name, "%s", "");
    memcpy(w->name, spec->name + 1, MIN(spec->name[0], 63));
    w->name[MIN(spec->name[0], 63)] = 0;
    for (unsigned i = 0; i < ARRAY_SIZE(known); i++)
        if (strlen(w->name) == strlen(known[i][0]) && ends(w->name, known[i][0])) {
            ksnprintf(w->name, sizeof w->name, "%s", known[i][1]);
            break;
        }
    nwads++;
}
static void look_in(const char *path)
{
    FSSpec dir;
    NFCatItem it;
    if (NFPathToSpec(path, &dir) != noErr)
        return;
    for (int16_t i = 1; NFGetIndItem(&dir, i, &it) == noErr; i++) {
        char n[64];
        memcpy(n, it.spec.name + 1, MIN(it.spec.name[0], 63));
        n[MIN(it.spec.name[0], 63)] = 0;
        if (!it.isFolder && ends(n, ".wad"))
            add_wad(&it.spec);
    }
}
/* The game's own title picture: a list of columns, each of runs. */
static void load_title(const char *path)
{
    FSSpec spec;
    int16_t ref;
    uint8_t h[12], e[16];
    Ptr dir = 0, pic = 0;
    have_title = false;
    if (NFPathToSpec(path, &spec) != noErr || FSpOpenDF(&spec, fsRdPerm, &ref) != noErr)
        return;
    uint32_t n = 0, at = 0, len = 0, pal = 0;
    if (part(ref, 0, h, 12) && (n = le32(h + 4)) < 65536 && n && (dir = NewPtr((Size)(n * 16))) != 0 && part(ref, le32(h + 8), Gn(dir, n * 16), (int32_t)(n * 16)))
        for (uint32_t i = 0; i < n; i++) {
            memcpy(e, Gn(dir + i * 16, 16), 16);
            if (!memcmp(e + 8, "TITLEPIC", 8))
                at = le32(e), len = le32(e + 4);
            if (!memcmp(e + 8, "PLAYPAL", 8))
                pal = le32(e);
        }
    static uint8_t rgb[768];
    if (at && pal && len > 8 && len < 1u << 20 && part(ref, pal, rgb, 768) && (pic = NewPtr((Size)len)) != 0 && part(ref, at, Gn(pic, len), (int32_t)len)) {
        const uint8_t *p = Gn(pic, len);
        int w = p[0] | p[1] << 8, hi = p[2] | p[3] << 8;
        memset(title, 0, sizeof title);
        for (int x = 0; x < w && x < DW && w <= 2048 && 8 + (uint32_t)w * 4 <= len; x++)
            for (uint32_t q = le32(p + 8 + x * 4); q < len - 4 && p[q] != 255; q += p[q + 1] + 4u)
                for (uint32_t i = 0; i < p[q + 1] && q + 3 + i < len; i++)
                    if (p[q] + i < DH)
                        title[(p[q] + i) * DW + (uint32_t)x] = p[q + 3 + i];
        for (int i = 0; i < 256; i++)
            title_pal[i] = (uint32_t)rgb[i * 3] << 8 | (uint32_t)rgb[i * 3 + 1] << 16 | (uint32_t)rgb[i * 3 + 2] << 24;
        have_title = w == DW && hi == DH;
    }
    if (pic)
        DisposePtr(pic);
    if (dir)
        DisposePtr(dir);
    FSClose(ref);
}
static void choose(int i)
{
    if (i == chosen)
        return;
    chosen = i;
    ksnprintf(prefs.game, sizeof prefs.game, "%s", i < 0 ? "" : wads[i].path);
    if (i >= 0)
        load_title(wads[i].path);
    app_dirty = true;
}
static void save(void) { app_save("Ninefold Doom", &prefs, sizeof prefs); }
static void find_all(void)
{
    nwads = 0;
    chosen = extra = -1;
    look_in(DATA);
    look_in("/boot/Documents/Doom");
    look_in("/boot/Documents");
    look_in("/boot");
    FSSpec s;
    if (prefs.brought[0] && NFPathToSpec(prefs.brought, &s) == noErr)
        add_wad(&s);
    int first = -1;
    for (int i = 0; i < nwads; i++) {
        if (wads[i].whole && first < 0)
            first = i;
        if (wads[i].whole && !strcmp(wads[i].path, prefs.game))
            first = i;
        if (!wads[i].whole && !strcmp(wads[i].path, prefs.extra))
            extra = i;
    }
    choose(first);
}
static int wrong;                       /* says so in a moment, when the window is whole again */
static void bring(const FSSpec *spec)
{
    int n = nwads;
    if (playing)
        return;
    add_wad(spec);
    for (int i = 0; i < nwads && n == nwads; i++) {     /* it was in the list already */
        char p[200];
        if (NFSpecToPath(spec, p, sizeof p) == noErr && !strcmp(p, wads[i].path))
            n = i;
    }
    if (n >= nwads) {
        wrong = 4;
        return;
    }
    ksnprintf(prefs.brought, sizeof prefs.brought, "%s", wads[n].path);
    if (wads[n].whole) {
        choose(n);
    } else {
        extra = n;
        ksnprintf(prefs.extra, sizeof prefs.extra, "%s", wads[n].path);
    }
    save();
    app_dirty = true;
}
static void add_game(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        bring(&r.sfFile);
}
static void play(void)
{
    static char *argv[8];
    int n = 0;
    if (chosen < 0 || playing)
        return;
    save();
    const char *leaf = wads[chosen].path;
    for (const char *p = leaf; *p; p++)
        if (*p == '/')
            leaf = p + 1;
    ksnprintf(port_saves, sizeof port_saves, "%s", leaf);
    if (ends(port_saves, ".wad"))
        port_saves[strlen(port_saves) - 4] = 0;
    memcpy(port_saves + MIN(strlen(port_saves), 30u), " ", 2);
    argv[n++] = (char *)"doom", argv[n++] = (char *)"-iwad", argv[n++] = wads[chosen].path;
    if (extra >= 0)
        argv[n++] = (char *)"-file", argv[n++] = wads[extra].path;
    app_nbuttons = 0;
    NFSetBusy(true);
    playing = true;
    ticked = TickCount();
    glue_start(n, argv);
    NFSetBusy(false);
    if (prefs.full)
        full(true);
    sound();
}

/* ================================================================
 * The window
 * ================================================================ */
enum { PX = 100, PY = 262, PW = 440, ROW = 24, ROWS = 4 };
static int games[24], ngames, top_row;
static void draw(void)
{
    if (playing)
        return;                         /* the engine draws */
    if (have_title) {
        enlarge(title, title_pal, cv_px, W, W, H);
    } else {
        cv_rect(0, 0, W, H, 0x180808);
        cv_font(kFontSans, 24, bold);
        cv_centre(W / 2, 130, "Ninefold Doom", 0xe06030);
    }
    for (int y = PY - 14; y < H; y++)   /* the picture goes dark towards the bottom */
        for (int x = 0; x < W; x++)
            cv_px[y * W + x] = y < H - 34 ? cv_px[y * W + x] >> 2 & 0x3f3f3f3f : cv_px[y * W + x] >> 4 & 0x0f0f0f0f;
    cv_rect(0, PY - 15, W, 1, 0x903018);
    cv_font(kFontSans, 12, 0);
    ngames = 0;
    for (int i = 0; i < nwads; i++)
        if (wads[i].whole)
            games[ngames++] = i;
    top_row = MIN(MAX(top_row, 0), MAX(ngames - ROWS, 0));
    cv_rect(PX, PY, PW, ROW * ROWS, 0x100606);
    for (int i = 0; i < ROWS && top_row + i < ngames; i++) {
        int g = games[top_row + i], y = PY + i * ROW;
        if (g == chosen)
            cv_rect(PX, y, PW, ROW, 0xa03414);
        cv_font(kFontSans, 12, g == chosen ? bold : 0);
        cv_text(PX + 14, y + 16, wads[g].name, g == chosen ? 0xffffff : 0xe0b8a0);
    }
    cv_font(kFontSans, 12, 0);
    if (!ngames) {
        cv_centre(W / 2, PY + 34, "There is no game here yet.", 0xffffff);
        cv_centre(W / 2, PY + 54, "Bring a file such as DOOM.WAD or freedoom1.wad, and press Add...", 0xe0b8a0);
    }
    char t[120];
    ksnprintf(t, sizeof t, "Added to it: %s", extra < 0 ? "nothing" : wads[extra].name);
    cv_text(PX, PY + ROW * ROWS + 20, t, 0xe0b8a0);
    if (extra >= 0)
        cv_text(PX + PW - cv_width("Take it away"), PY + ROW * ROWS + 20, "Take it away", 0xffa060);
    cv_font(kFontSans, 10, 0);
    cv_centre(W / 2, H - 12, "Arrows or W A S D walk    Control fires    Space opens    Shift runs    Esc: the game's menu", 0xc09080);
    app_button(B_PLAY)->off = chosen < 0;
    app_button(B_FULL)->on = prefs.full;
    cv_rect(W / 2 + 100 - 8, PY + 132, 124, 28, 0xd8d4d4);      /* behind the check box */
    app_draw_buttons();
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (playing)
        return;
    if (x >= PX && x < PX + PW && y >= PY && y < PY + ROW * ROWS) {
        int i = top_row + (y - PY) / ROW;
        if (i < ngames) {
            choose(games[i]);
            if (clicks == 2)
                play();
        }
    } else if (extra >= 0 && x > PX + PW - 90 && x < PX + PW && y > PY + ROW * ROWS + 6 && y < PY + ROW * ROWS + 26) {
        extra = -1;
        prefs.extra[0] = 0;
        save();
        app_dirty = true;
    }
}
static void button(int id)
{
    if (id == B_PLAY)
        play();
    else if (id == B_ADD)
        add_game();
    else
        prefs.full = !prefs.full, save();
    app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    int at = 0;
    for (int i = 0; i < ngames; i++)
        if (games[i] == chosen)
            at = i;
    if (ch == 13 || ch == 3) {
        play();
    } else if ((ch == 30 || ch == 31) && ngames) {
        at = MIN(MAX(at + (ch == 30 ? -1 : 1), 0), ngames - 1);
        top_row = MIN(MAX(top_row, at - ROWS + 1), at);
        choose(games[at]);
    }
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (playing)
        turned = MIN(MAX(turned + n, -4), 4);
    else
        top_row += n, app_dirty = true;
}
static void tick(void)
{
    static bool away;
    if (wrong && !--wrong)
        tell("That isn't a Doom data file. Their names end in \".wad\".");
    if (!playing)
        return;
    WindowPtr f = FrontWindow();
    if (f != app_win && f != app_fullwin) {     /* it waits */
        if (!away)
            let_go_all();
        away = true;
        return;
    }
    away = false;
    glue_tick();
}
static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_GAME);
    CheckItem(m, I_FULL, playing ? app_fullwin != 0 : prefs.full);
    CheckItem(m, I_MOUSE, prefs.mouse);
    if (playing)
        DisableItem(m, I_ADD);
}
static bool closing(void)
{
    if (playing)
        glue_stop();
    silence();
    full(false);
    save();
    return true;
}
static void command(int menu, int item)
{
    if (menu != M_GAME)
        return;
    switch (item) {
    case I_ADD: add_game(); break;
    case I_FULL:
        prefs.full = playing ? app_fullwin == 0 : !prefs.full;
        save();
        if (playing)
            full(prefs.full);
        break;
    case I_MOUSE: prefs.mouse = !prefs.mouse; save(); break;
    case I_KEYS:
        tell("Arrows or W, A, S, D walk; comma and full stop step sideways. Control fires, Space or E opens, Shift runs. 1 to 7 or the wheel: weapons. "
             "Tab: the map. F2 saves, F3 loads, F6 and F9 at once. On the whole screen the mouse turns and fires.");
        break;
    case I_QUIT: app_quit = true; break;
    }
    app_dirty = true;
}
static void start(void)
{
    FSSpec s;
    int32_t id;
    if (NFPathToSpec(KEPT, &s) == fnfErr)
        FSpDirCreate(&s, smSystemScript, &id);
    if (app_load("Ninefold Doom", &prefs, sizeof prefs) != sizeof prefs || prefs.magic != 0x446d3031) {
        memset(&prefs, 0, sizeof prefs);
        prefs.magic = 0x446d3031;
        prefs.full = prefs.mouse = true;
    }
    app_add_button(B_PLAY, B_PUSH, W / 2 - 50, PY + 134, 100, 24, "Play");
    app_add_button(B_ADD, B_PUSH, W / 2 - 220, PY + 134, 100, 24, "Add...");
    app_add_button(B_FULL, B_CHECK, W / 2 + 100, PY + 134, 110, 24, "Whole screen");
    find_all();
}

int main(void)
{
    static struct app a = { "Ninefold Doom", FOUR_CC('N', 'f', 'D', 'm'), W, H, 1, true, start, tick, draw, press, NULL, NULL,
                            key, menus, command, bring, closing, button, on_event, NULL, { 0, 0, 0, 0 }, wheel };
    return app_run(&a);
}
