/*
 * Magpie: files that many people share, fetched from all of them at once
 * and passed on (BitTorrent; docs/MAGPIE.md). Original code. The engine is
 * torrent.h (with meta.h, bencode.h, announce.h and dht.h), which knows
 * nothing of windows; this is the window.
 */
#include "apps/common/app.h"
#include "src/kernel/macroman.c"
#include "errors.h"
static void *tt_alloc(size_t n);
static void tt_free(void *p);
#ifdef MAGPIE_PRETEND                   /* tests/pretend/swarm.h: other people inside the program, for a machine with no network */
#include "tests/pretend/swarm.h"
#endif
#include "apps/magpie/torrent.h"

enum { M_FILE = 129, M_EDIT = 130, M_TORRENT = 131, M_LIMITS = 132 };
enum { I_OPEN = 1, I_LINK, I_QUIT = 4 };
enum { I_CUT = 3, I_COPY, I_PASTE };
enum { I_PAUSE = 1, I_REMOVE, I_CHECK = 4, I_COPYLINK, I_PAUSEALL = 7, I_RESUMEALL, I_LOOK = 10, I_PLACE };
enum { I_DOWN = 2, I_UP = 9, I_STOP = 16, I_DHT = 21 };         /* the first choice of each kind */
enum { B_OPEN = 1, B_LINK, B_PAUSE, B_REMOVE, B_TAB, B_ADD = 20, B_CANCEL };
enum { W0 = 780, H0 = 540, LIST_Y = 52, ROW = 48, ROWS = 4, TABS_Y = LIST_Y + ROW * ROWS + 10, BOX_Y = TABS_Y + 24, LINE = 18 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define BOX_H (H - 26 - BOX_Y)
enum { TAB_ABOUT, TAB_FILES, TAB_PEOPLE, TAB_TRACKERS, TAB_SPEED, TABS };
enum { PAST = 600 };                    /* seconds of speed remembered: ten minutes */
static int past_in[PAST], past_out[PAST], past_n;
#define INK 0x1c1c24
#define SOFT 0x5c5c68

static const int down_limits[6] = { 0, 2000, 1000, 500, 200, 50 }, up_limits[6] = { 0, 1000, 500, 200, 100, 20 }, ratios[4] = { 100, 200, 300, 0 };
static struct { uint32_t magic; int32_t down, up, ratio, nodht, nnodes; struct { uint8_t id[20]; uint32_t ip; uint16_t port, pad; } node[40]; uint8_t list[TT_MOST][20]; int32_t nlist; } prefs;
static int cur = -1, tab, top_row, top_line;
static bool dirty[TT_MOST], linking, online;
static uint32_t saved_at;
static char link_text[2400], status[200];
static struct app_field link_field = { link_text, sizeof link_text, 0 };
static uint32_t status_until;

static void *tt_alloc(size_t n) { Ptr p = NewPtr((uint32_t)n + 8); return p ? G(p) : NULL; }
static void tt_free(void *p)
{
    if (p)
        DisposePtr((Ptr)GA(p));
}
static uint32_t tt_random(void) { return (uint32_t)cv_rand(1 << 15) << 17 ^ (uint32_t)cv_rand(1 << 15) << 5 ^ TickCount(); }
static void tt_rest(void)
{
    EventRecord e;
    WaitNextEvent(0, &e, 1, 0);
}
static void say(const char *s)
{
    ksnprintf(status, sizeof status, "%s", s);
    status_until = TickCount() + 8 * SEC;
    app_dirty = true;
}

/* ---- words ---- */
static const char *amount(int64_t n)            /* one of a few in turn */
{
    static char s[8][24];
    static int k;
    char *b = s[k = (k + 1) % 8];
    if (n < 1000)
        ksnprintf(b, 24, "%d bytes", (int)n);
    else if (n < 1000000)
        ksnprintf(b, 24, "%d KB", (int)(n / 1000));
    else if (n < 1000000000)
        ksnprintf(b, 24, "%d.%d MB", (int)(n / 1000000), (int)(n / 100000 % 10));
    else
        ksnprintf(b, 24, "%d.%02d GB", (int)(n / 1000000000), (int)(n / 10000000 % 100));
    return b;
}
static const char *speed(int n)
{
    static char s[4][24];
    static int k;
    char *b = s[k = (k + 1) % 4];
    if (n < 1000000)
        ksnprintf(b, 24, "%d KB/s", n / 1000);
    else
        ksnprintf(b, 24, "%d.%d MB/s", n / 1000000, n / 100000 % 10);
    return b;
}
static const char *while_of(int64_t secs)
{
    static char s[40];
    if (secs < 60)
        ksnprintf(s, sizeof s, "under a minute");
    else if (secs < 3600)
        ksnprintf(s, sizeof s, "%d minute%s", (int)(secs / 60), secs < 120 ? "" : "s");
    else if (secs < 86400 * 2)
        ksnprintf(s, sizeof s, "%d h %d min", (int)(secs / 3600), (int)(secs / 60 % 60));
    else
        ksnprintf(s, sizeof s, "%d days", (int)MIN(secs / 86400, 999));
    return s;
}
/* UTF-8, cut to fit w, in the canvas's font. */
static void words(int x, int y, int w, const char *s, uint32_t c)
{
    char t[260];
    int n = utf8_to_macroman(s, t, sizeof t - 1);
    t[MIN(MAX(n, 0), (int)sizeof t - 1)] = 0;
    n = (int)strlen(t);
    if (cv_width(t) > w) {
        while (n > 1 && cv_width(t) > w - 10)
            t[--n] = 0;
        t[n] = (char)0xc9;                      /* ... */
        t[n + 1] = 0;
    }
    cv_text(x, y, t, c);
}
static void right(int x, int y, const char *s, uint32_t c) { cv_text(x - cv_width(s), y, s, c); }

/* ---- saving ---- */
static void file_name(char *b, int cap, const uint8_t *hash, const char *ext)
{
    ksnprintf(b, (size_t)cap, "Magpie/%02x%02x%02x%02x%02x%02x%02x%02x.%s", hash[0], hash[1], hash[2], hash[3], hash[4], hash[5], hash[6], hash[7], ext);
}
static void save_one(int i)
{
    static uint8_t b[TT_PIECES / 8 + TT_FILES + TT_TRACKERS * (TT_URL + 4) + 1000];
    char name[60];
    dirty[i] = false;
    if (!tts[i].state || tts[i].leaving)
        return;
    int n = tt_save(i, b, sizeof b);
    file_name(name, sizeof name, tts[i].hash, "state");
    if (!n || !app_save(name, b, n))
        say("The card couldn't be written to: what has been fetched may have to be looked at again next time.");
}
static void save_prefs(void)
{
    prefs.magic = 0x4e664d31;
    prefs.down = tt_limit_down;
    prefs.up = tt_limit_up;
    prefs.ratio = tt_ratio;
    prefs.nodht = !tt_use_dht;
    if (nnodes > 8) {
        prefs.nnodes = MIN(nnodes, 40);
        for (int i = 0; i < prefs.nnodes; i++) {
            memcpy(prefs.node[i].id, nodes[i].id, 20);
            prefs.node[i].ip = nodes[i].ip;
            prefs.node[i].port = nodes[i].port;
        }
    }
    prefs.nlist = 0;
    for (int i = 0; i < TT_MOST; i++)
        if (tts[i].state && !tts[i].leaving)
            memcpy(prefs.list[prefs.nlist++], tts[i].hash, 20);
    app_save("Magpie Settings", &prefs, sizeof prefs);
}
static void forget(const uint8_t *hash)
{
    static const char *const ext[2] = { "state", "info" };
    for (int i = 0; i < 2; i++) {
        char name[60];
        FSSpec spec;
        file_name(name, sizeof name, hash, ext[i]);
        if (!app_pref(name, &spec))
            FSpDelete(&spec);
    }
}
static void tt_note(int i, int what)
{
    dirty[i] = true;
    app_dirty = true;
    if (what == N_INFO) {
        char name[60];
        file_name(name, sizeof name, tts[i].hash, "info");
        app_save(name, tts[i].info, tts[i].ninfo);
    }
    if (what == N_DONE) {
        static char s[200];
        ksnprintf(s, sizeof s, "\"%s\" is all here, in the Downloads folder.", tts[i].base);
        say(s);
        app_sound(300);
    }
}
static uint8_t *read_file(const FSSpec *spec, int32_t *n)      /* a whole file, of up to 10 MB; tt_free it */
{
    int16_t ref;
    uint8_t *b = NULL;
    *n = 0;
    if (FSpOpenDF(spec, fsRdPerm, &ref))
        return NULL;
    if (!GetEOF(ref, n) && *n > 0 && *n < 10 << 20 && (b = tt_alloc((size_t)*n)) && FSRead(ref, n, b)) {
        tt_free(b);
        b = NULL;
    }
    FSClose(ref);
    return b;
}
static void load(void)
{
    FSSpec spec;
    int32_t dir;
    if (NFPathToSpec("/boot/Downloads", &spec) == fnfErr)
        FSpDirCreate(&spec, smSystemScript, &dir);
    if (!app_pref("Magpie", &spec))
        FSpDirCreate(&spec, smSystemScript, &dir);      /* it says so if it is there already */
    if (app_load("Magpie Settings", &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != 0x4e664d31) {
        memset(&prefs, 0, sizeof prefs);
        return;
    }
    tt_limit_down = (int)lim(prefs.down, 0, 100000000);
    tt_limit_up = (int)lim(prefs.up, 0, 100000000);
    tt_ratio = (int)lim(prefs.ratio, 0, 1000);
    tt_use_dht = !prefs.nodht;
    for (int i = 0; i < lim(prefs.nnodes, 0, 40); i++)
        node_seen(prefs.node[i].id, prefs.node[i].ip, prefs.node[i].port);
    for (int i = 0; i < lim(prefs.nlist, 0, TT_MOST); i++) {
        char name[60];
        const char *why;
        int32_t n = 0, ni = 0;
        file_name(name, sizeof name, prefs.list[i], "state");
        uint8_t *s = app_pref(name, &spec) ? NULL : read_file(&spec, &n);
        file_name(name, sizeof name, prefs.list[i], "info");
        uint8_t *info = app_pref(name, &spec) ? NULL : read_file(&spec, &ni);
        if (s)
            tt_load(s, n, info, info ? ni : 0, &why);
        tt_free(s);
        tt_free(info);
    }
}

/* ---- the list ---- */
static int row_of(int n)                        /* the n-th torrent shown; -1: none */
{
    for (int i = 0; i < TT_MOST; i++)
        if (tts[i].state && !tts[i].leaving && n-- == 0)
            return i;
    return -1;
}
static int count(void)
{
    int n = 0;
    while (row_of(n) >= 0)
        n++;
    return n;
}
static void choose_row(int i)
{
    cur = i;
    top_line = 0;
    app_dirty = true;
    for (int n = 0; n < TT_MOST; n++)
        if (row_of(n) == i)
            top_row = (int)lim(top_row, n - ROWS + 1, n);
}
static int per_mille(const struct torrent *t)
{
    int64_t all = 0, got = 0;
    if (t->state == T_META)
        return t->mget ? t->mgot * 1000 / t->mparts : 0;
    for (int i = 0; i < t->m.nfiles; i++)
        if (t->m.files[i].want)
            all += t->m.files[i].size, got += t->m.files[i].got;
    return all ? (int)(got * 1000 / all) : 1000;
}
static void say_state(const struct torrent *t, char *s, int cap)
{
    int linked = 0, i = (int)(t - tts);
    for (int c = 0; c < TT_CONNS; c++)
        linked += conns[c].state == C_OPEN && conns[c].t == i;
    int64_t all = tt_wanted(t), left = all - all * per_mille(t) / 1000;
    size_t n = (size_t)cap;
    switch (t->state) {
    case T_META:
        if (!online)
            ksnprintf(s, n, "Waiting for a network");
        else if (linked)
            ksnprintf(s, n, "Asking %d %s what is in it", linked, linked == 1 ? "person" : "people");
        else
            ksnprintf(s, n, "Looking for people who have it");
        break;
    case T_PREP: ksnprintf(s, n, "Making room for %s", amount(all)); break;
    case T_CHECK: ksnprintf(s, n, "Looking at what is here already: %d of %d pieces", t->checkat, t->m.npieces); break;
    case T_PAUSED: 
        if (tt_done(t))
            ksnprintf(s, n, "Finished: %s here, %s given", amount(all), amount(t->up));
        else
            ksnprintf(s, n, "Paused: %s of %s", amount(all - left), amount(all));
        break;
    case T_ERROR: ksnprintf(s, n, "%s", t->why ? t->why : "It was stopped"); break;
    case T_RUN:
        if (tt_done(t))
            ksnprintf(s, n, "Sharing %s with %d %s: %s, %s given so far", amount(all), linked, linked == 1 ? "person" : "people", speed(t->rup), amount(t->up));
        else if (!online)
            ksnprintf(s, n, "Waiting for a network");
        else if (!linked)
            ksnprintf(s, n, "Looking for people who have it (%d known so far)", t->ncand);
        else if (t->rdown > 1000)
            ksnprintf(s, n, "%s of %s from %d %s: %s, %s left", amount(all - left), amount(all), linked, linked == 1 ? "person" : "people", speed(t->rdown), while_of(left / t->rdown));
        else
            ksnprintf(s, n, "%s of %s; linked to %d %s, waiting for a turn", amount(all - left), amount(all), linked, linked == 1 ? "person" : "people");
        break;
    }
}
static void bar(int x, int y, int w, int mille, uint32_t a, uint32_t b)
{
    cv_rect(x, y, w, 11, 0x6a6a76);
    cv_rect(x + 1, y + 1, w - 2, 9, 0xe2e2ea);
    int f = (w - 2) * mille / 1000;
    for (int i = 0; i < 9 && f; i++)
        cv_rect(x + 1, y + 1 + i, f, 1, i < 3 ? cv_mix(0xffffff, a, 90 + i * 55) : cv_mix(a, b, (i - 3) * 42));
}
static void scroll_mark(int y, int h, int first, int shown, int all)    /* how far down a list we are */
{
    if (all <= shown)
        return;
    cv_rect(W - 22, y, 8, h, 0xd8d8e0);
    int k = MAX(h * shown / all, 12);
    cv_rect(W - 22, y + (h - k) * first / (all - shown), 8, k, 0x8080a0);
}
static void draw_list(void)
{
    cv_rect(12, LIST_Y - 1, W - 24, ROW * ROWS + 2, 0x6a6a74);
    cv_rect(13, LIST_Y, W - 26, ROW * ROWS, 0xffffff);
    if (!count()) {
        cv_font(kFontSans, 14, bold);
        cv_centre(W / 2, LIST_Y + 80, "Nothing is being fetched", SOFT);
        cv_font(kFontSans, 12, 0);
        cv_centre(W / 2, LIST_Y + 104, "Open a .torrent file, or add a magnet link that you have copied. Share only what you may.", SOFT);
    }
    for (int r = 0; r < ROWS; r++) {
        int i = row_of(top_row + r), y = LIST_Y + r * ROW;
        if (i < 0)
            break;
        struct torrent *t = &tts[i];
        char s[200];
        bool on = i == cur, done = tt_done(t);
        cv_rect(13, y, W - 26, ROW - 1, on ? 0xdcdcf6 : r & 1 ? 0xf6f6fa : 0xffffff);
        cv_rect(13, y + ROW - 1, W - 26, 1, 0xdedee6);
        cv_font(kFontSans, 12, bold);
        words(24, y + 15, W - 150, t->base, INK);
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, "%d.%d%%", per_mille(t) / 10, per_mille(t) % 10);
        right(W - 34, y + 15, s, INK);
        bool still = t->state == T_PAUSED || t->state == T_ERROR;
        bar(24, y + 20, W - 58, per_mille(t), still ? 0xa8a8b4 : done ? 0x58b070 : 0x7070d8, still ? 0x80808c : done ? 0x2c7c44 : 0x3c3ca0);
        say_state(t, s, sizeof s);
        cv_font(kFontSans, 10, 0);
        words(24, y + 43, W - 60, s, t->state == T_ERROR ? 0xa02020 : SOFT);
    }
    scroll_mark(LIST_Y + 3, ROW * ROWS - 6, top_row, ROWS, count());
}

/* ---- the torrent chosen ---- */
static int lines(void)                          /* how many the open tab has */
{
    struct torrent *t = cur >= 0 ? &tts[cur] : NULL;
    int n = 0;
    if (t && tab == TAB_FILES)
        for (int i = 0; i < t->m.nfiles; i++)
            n += t->m.files[i].path != NULL;
    if (t && tab == TAB_TRACKERS)
        n = t->ntr + 1;
    if (t && tab == TAB_PEOPLE)
        for (int i = 0; i < TT_CONNS; i++)
            n += conns[i].state >= C_GREET && conns[i].t == cur;
    return n;
}
#define SHOWN ((BOX_H - 26) / LINE)
static int file_line(int n)                     /* the n-th that isn't padding */
{
    const struct torrent *t = &tts[cur];
    for (int i = 0; i < t->m.nfiles; i++)
        if (t->m.files[i].path && n-- == 0)
            return i;
    return -1;
}
static void head(const char *a, int xb, const char *b, int xc, const char *c, int xd, const char *d)
{
    cv_rect(13, BOX_Y + 1, W - 26, 19, 0xe6e6ee);
    cv_font(kFontSans, 10, bold);
    cv_text(24, BOX_Y + 14, a, SOFT);
    cv_text(xb, BOX_Y + 14, b, SOFT);
    cv_text(xc, BOX_Y + 14, c, SOFT);
    cv_text(xd, BOX_Y + 14, d, SOFT);
    cv_font(kFontSans, 12, 0);
}
static void draw_about(struct torrent *t)
{
    char s[240], v[60];
    int y = BOX_Y + 20;
    cv_font(kFontSans, 12, 0);
    if (!t->m.files) {
        cv_text(24, y, "What is in it isn't known yet: a link says only which torrent it is, and the people who have it say the rest.", INK);
        ksnprintf(s, sizeof s, "%d people are known who may have it.", t->ncand);
        cv_text(24, y + 20, s, SOFT);
        return;
    }
    int x = 24, w = W - 58, n = t->m.npieces;
    cv_text(x, y, "Pieces", INK);
    ksnprintf(s, sizeof s, "%d of %d, of %s each", t->nhave, n, amount(t->m.piece));
    right(W - 34, y, s, SOFT);
    cv_rect(x, y + 6, w, 28, 0x6a6a76);
    for (int i = 0; i < w - 2; i++) {           /* each column stands for the pieces in its share */
        int a = (int)((int64_t)i * n / (w - 2)), b = MAX((int)((int64_t)(i + 1) * n / (w - 2)), a + 1), have = 0, coming = 0, seen = 0;
        for (int p = a; p < b; p++) {
            have += bit(t->have, p);
            seen += t->avail[p] != 0;
        }
        for (int k = 0; k < TT_WORKS; k++)
            coming |= works[k].state && works[k].t == cur && works[k].piece >= a && works[k].piece < b;
        uint32_t c = coming ? 0xf0b040 : seen ? 0xdcdcec : 0xf4f4f8;
        cv_rect(x + 1 + i, y + 7, 1, 26, have ? cv_mix(c, 0x4848b8, 256 * have / (b - a)) : c);
    }
    y += 54;
    static const char *const names[6] = { "Fetched", "Given", "Thrown away", "In all", "Kind", "Kept in" };
    int64_t size = MAX(t->m.size, 1);
    for (int i = 0; i < 6; i++) {
        int cx = i < 3 ? 24 : 400, cy = y + i % 3 * 20;
        if (i == 0)
            ksnprintf(s, sizeof s, "%s", amount(t->down));
        else if (i == 1)
            ksnprintf(s, sizeof s, "%s (%d%% of its size)", amount(t->up), (int)MIN(t->up * 100 / size, 99999));
        else if (i == 2)
            ksnprintf(s, sizeof s, "%s", amount(t->wasted));
        else if (i == 4)
            ksnprintf(s, sizeof s, "%s", t->m.priv ? "Private: only its trackers find people" : "Open: people tell of others");
        else
            ksnprintf(s, sizeof s, "Downloads/%s", t->base);
        if (i == 3) {
            int nf = 0;
            for (int k = 0; k < t->m.nfiles; k++)
                nf += t->m.files[k].path != NULL;
            ksnprintf(s, sizeof s, "%s in %d file%s", amount(t->m.size), nf, nf == 1 ? "" : "s");
        }
        cv_text(cx, cy, names[i], SOFT);
        words(cx + 90, cy, 260, s, INK);
    }
    ksnprintf(v, sizeof v, "Port %d for those who call on us", tt_port);
    cv_font(kFontSans, 10, 0);
    cv_text(24, BOX_Y + BOX_H - 10, tt_listener >= 0 ? v : "Nobody can call on us: no port was free", SOFT);
    right(W - 34, BOX_Y + BOX_H - 10, "Dark: here.  Amber: coming.  Pale: someone linked has it.", SOFT);
}
static void draw_files(struct torrent *t)
{
    char s[60];
    head("Fetch      Name", 560, "Size", 660, "Here", 700, "");
    if (!t->m.files)
        cv_text(24, BOX_Y + 40, "The names of its files aren't known yet.", SOFT);
    for (int r = 0; r < SHOWN; r++) {
        int i = file_line(top_line + r), y = BOX_Y + 22 + r * LINE;
        if (i < 0)
            break;
        const struct tfile *f = &t->m.files[i];
        cv_rect(28, y + 2, 12, 12, INK);
        cv_rect(29, y + 3, 10, 10, 0xffffff);
        if (f->want) {
            cv_stroke(30, y + 7, 33, y + 10, 32, 0x2a2a90);
            cv_stroke(33, y + 10, 39, y + 1, 32, 0x2a2a90);
        }
        words(66, y + 13, 480, t->m.one ? t->base : f->path, f->want ? INK : 0x9a9aa2);
        cv_text(560, y + 13, amount(f->size), SOFT);
        ksnprintf(s, sizeof s, "%d%%", !f->want ? 0 : f->size ? (int)(f->got * 100 / f->size) : 100);
        cv_text(660, y + 13, f->want ? s : "not wanted", SOFT);
    }
}
static void draw_people(void)
{
    head("Address", 180, "Program", 400, "Has", 470, "Gives us       Takes from us");
    int n = 0, y = BOX_Y + 22;
    for (int i = 0; i < TT_CONNS; i++) {
        const struct conn *c = &conns[i];
        char s[120];
        if (c->state < C_GREET || c->t != cur || n++ < top_line || n - top_line > SHOWN)
            continue;
        NetFormatAddress(c->ip, s, sizeof s);
        cv_text(24, y + 13, s, INK);
        words(180, y + 13, 210, c->state == C_GREET ? "Meeting..." : c->client[0] ? c->client : "It doesn't say", INK);
        if (c->state == C_OPEN && tts[cur].m.npieces) {
            ksnprintf(s, sizeof s, "%d%%", (int)((int64_t)c->npieces * 100 / tts[cur].m.npieces));
            cv_text(400, y + 13, s, SOFT);
            cv_text(470, y + 13, c->rdown > 500 ? speed(c->rdown) : c->interesting && c->choking ? "not our turn" : "-", SOFT);
            cv_text(590, y + 13, c->rup > 500 ? speed(c->rup) : c->interested && c->choked ? "waiting" : "-", SOFT);
        }
        y += LINE;
    }
    if (!n)
        cv_text(24, BOX_Y + 40, "Nobody is linked to us just now.", SOFT);
}
static void draw_trackers(struct torrent *t)
{
    head("Tracker", 400, "What it says", 640, "Have it", 700, "Want it");
    for (int r = 0; r < SHOWN && top_line + r <= t->ntr; r++) {
        int k = top_line + r - 1, y = BOX_Y + 35 + r * LINE;
        char s[60];
        if (k < 0) {
            cv_text(24, y, "Without a tracker (DHT)", INK);
            ksnprintf(s, sizeof s, "%d helpers known", nnodes);
            cv_text(400, y, t->m.priv ? "Not for a private torrent" : !tt_use_dht ? "Turned off" : seek.on && seek.t == cur ? "Asking..." : s, SOFT);
            continue;
        }
        const struct tracker *q = &t->tr[k];
        words(24, y, 365, q->url, INK);
        words(400, y, 230, q->say[0] ? q->say : "Not asked yet", q->fails ? 0xa02020 : SOFT);
        if (q->seeds >= 0) {
            ksnprintf(s, sizeof s, "%d", q->seeds);
            cv_text(640, y, s, SOFT);
            ksnprintf(s, sizeof s, "%d", q->peers);
            cv_text(700, y, s, SOFT);
        }
    }
}
static void draw_speed(void)                    /* everything's, over the last ten minutes */
{
    int x = 24, y = BOX_Y + 34, w = W - 120, h = BOX_H - 66, most = 50000, top_in = 0, top_out = 0;
    static const int step[] = { 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000, 20000000, 50000000, 125000000 };
    for (int i = MAX(0, past_n - PAST); i < past_n; i++) {
        top_in = MAX(top_in, past_in[i % PAST]);
        top_out = MAX(top_out, past_out[i % PAST]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(step) && most < MAX(top_in, top_out); i++)
        most = step[i];
    cv_font(kFontSans, 11, 0);
    cv_rect(x, BOX_Y + 14, 10, 8, 0x4848b8);
    int tx = x + 16;
    char s[60];
    ksnprintf(s, sizeof s, "In, %s at the most", speed(top_in));
    cv_text(tx, BOX_Y + 22, s, INK);
    tx += cv_width(s) + 24;
    cv_rect(tx, BOX_Y + 14, 10, 8, 0xe08a28);
    ksnprintf(s, sizeof s, "Out, %s at the most", speed(top_out));
    cv_text(tx + 16, BOX_Y + 22, s, INK);
    cv_rect(x, y, w, h, 0xf6f6fb);
    for (int i = 0; i <= 4; i++) {
        cv_rect(x, y + h * i / 4, w, 1, i == 4 ? 0x6a6a76 : 0xdcdce6);
        cv_text(x + w + 6, y + h * i / 4 + 4, speed((int)((int64_t)most * (4 - i) / 4)), SOFT);
    }
    int was = -1, was_in = -1;
    for (int c = 0; c < w; c++) {
        int back = (w - 1 - c) * PAST / w, i = past_n - 1 - back;
        if (i < 0)
            continue;
        int a = (int)((int64_t)h * MIN(past_in[i % PAST], most) / most), b = (int)((int64_t)h * MIN(past_out[i % PAST], most) / most);
        for (int k = 0; k < a; k++)
            cv_rect(x + c, y + h - 1 - k, 1, 1, cv_mix(0xd8d8f4, 0x7878d0, k * 256 / h));
        int wa = was_in < 0 ? a : was_in;
        if (MAX(a, wa))
            cv_rect(x + c, y + h - MAX(a, wa), 1, MAX(ABS(a - wa), 2), 0x4848b8);
        was_in = a;
        cv_rect(x + c, y + h - 1 - MAX(b, was < 0 ? b : was), 1, MAX(ABS(b - (was < 0 ? b : was)), 2), 0xe08a28);
        was = b;
    }
    cv_font(kFontSans, 10, 0);
    cv_text(x, y + h + 14, "10 minutes ago", SOFT);
    right(x + w, y + h + 14, "now", SOFT);
}
static void draw_link(void)
{
    int x = 70, y = 150, w = W - 140, h = 150;
    cv_box(x - 2, y - 2, w + 4, h + 4, 8, 0x50505c, 0x34343c);
    cv_box(x, y, w, h, 7, 0xf4f4f8, 0xdcdce4);
    cv_font(kFontSans, 14, bold);
    cv_text(x + 18, y + 26, "Add a magnet link", INK);
    cv_font(kFontSans, 12, 0);
    cv_text(x + 18, y + 48, "Copy the link in the Web Browser and paste it here. It begins with magnet:?", SOFT);
    app_field_draw(&link_field, x + 18, y + 60, w - 36, 24, true);
}
static void draw(void)
{
    char s[240];
    cv_rect(0, 0, W, H, 0xdedee6);
    cv_rect(0, 0, W, 1, 0xffffff);
    struct torrent *t = cur >= 0 && tts[cur].state ? &tts[cur] : NULL;
    bool still = t && (t->state == T_PAUSED || t->state == T_ERROR);
    app_button(B_PAUSE)->label = still ? "Resume" : "Pause";
    app_button(B_PAUSE)->off = app_button(B_REMOVE)->off = !t || linking;
    app_button(B_OPEN)->off = app_button(B_LINK)->off = linking;
    int rd = 0, ru = 0;
    for (int i = 0; i < TT_MOST; i++)
        rd += tts[i].rdown, ru += tts[i].rup;
    cv_font(kFontSans, 12, bold);
    ksnprintf(s, sizeof s, "In %s     Out %s", speed(rd), speed(ru));
    right(W - 16, 30, s, 0x30305c);
    draw_list();
    cv_rect(12, BOX_Y, W - 24, BOX_H, 0x6a6a74);
    cv_rect(13, BOX_Y + 1, W - 26, BOX_H - 2, 0xffffff);
    top_line = (int)lim(top_line, 0, MAX(lines() - SHOWN, 0));
    if (t && tab == TAB_ABOUT)
        draw_about(t);
    else if (t && tab == TAB_FILES)
        draw_files(t);
    else if (t && tab == TAB_PEOPLE)
        draw_people();
    else if (t && tab == TAB_TRACKERS)
        draw_trackers(t);
    if (tab == TAB_SPEED)
        draw_speed();
    else if (t)
        scroll_mark(BOX_Y + 23, BOX_H - 27, top_line, SHOWN, lines());
    cv_font(kFontSans, 10, 0);
    int64_t room = NFStoreRoom("/boot");
    ksnprintf(s, sizeof s, "%s free on the card", amount(MAX(room, 0)));
    right(W - 16, H - 9, s, SOFT);
    if (status[0] && !due(status_until))
        words(16, H - 9, W - 200, status, INK);
    else
        words(16, H - 9, W - 200, online ? "Pieces are passed on to others while they are being fetched, and after." : "There is no network. See the Network control panel.", SOFT);
    for (int i = 0; i < TABS; i++)
        app_button(B_TAB + i)->on = tab == i;
    if (linking) {                              /* its own buttons go over everything */
        struct app_button keep[2] = { *app_button(B_ADD), *app_button(B_CANCEL) };
        app_nbuttons -= 2;
        app_draw_buttons();
        draw_link();
        app_nbuttons += 2;
        cv_font(kFontSans, 12, 0);
        for (int i = 0; i < 2; i++) {
            bool down = app_down == app_nbuttons - 2 + i;
            cv_box(keep[i].x, keep[i].y, keep[i].w, keep[i].h, 5, 0x3a3a44, 0x24242c);
            cv_box(keep[i].x + 1, keep[i].y + 1, keep[i].w - 2, keep[i].h - 2, 4, down ? 0x9a9aa6 : 0xffffff, down ? 0xa6a6b0 : 0xc4c4ce);
            cv_centre(keep[i].x + keep[i].w / 2, keep[i].y + keep[i].h / 2 + 4, keep[i].label, INK);
        }
    } else {
        app_draw_buttons();
    }
}

/* ---- doing things ---- */
static void added(int i, const char *why)
{
    if (i < 0) {
        say(why);
        SysBeep(1);
        return;
    }
    choose_row(i);
    save_one(i);
    save_prefs();
}
static void open_doc(const FSSpec *spec)
{
    int32_t n;
    const char *why = "That file couldn't be read.";
    uint8_t *b = read_file(spec, &n);
    added(b ? tt_add_file(b, n, &why) : -1, why);
    tt_free(b);
}
static void paste(void)
{
    uint32_t off;
    Handle h = NewHandle(0);
    int n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0, k = 0;
    const uint8_t *p = n > 0 ? G(rd32(h)) : NULL;
    if (n > 0) {
        for (int i = 0; i < n && k < (int)sizeof link_text - 1; i++)
            if (p[i] > 32 && p[i] < 127)        /* a link has no spaces: those are where a line was broken */
                link_text[k++] = (char)p[i];
        link_text[k] = 0;
        link_field.caret = k;
    }
    if (h)
        DisposeHandle(h);
    app_dirty = true;
}
static void end_link(void)
{
    linking = false;
    app_nbuttons -= 2;
    app_dirty = true;
}
static void begin_link(void)
{
    if (linking)
        return;
    linking = true;
    link_text[0] = 0;
    link_field.caret = 0;
    paste();
    if (!same_start(link_text, "magnet:"))
        link_text[0] = 0, link_field.caret = 0;
    app_add_button(B_ADD, B_PUSH, W - 70 - 98, 150 + 104, 80, 26, "Add");
    app_add_button(B_CANCEL, B_PUSH, W - 70 - 190, 150 + 104, 80, 26, "Cancel");
}
static void remove_cur(void)
{
    if (cur < 0)
        return;
    uint8_t hash[20];
    memcpy(hash, tts[cur].hash, 20);
    tt_remove(cur);
    forget(hash);
    int next = row_of(0);
    cur = -1;
    if (next >= 0)
        choose_row(next);
    save_prefs();
    say("Removed from the list. What it had fetched is still in the Downloads folder.");
}
static void pause_cur(void)
{
    if (cur < 0)
        return;
    if (tts[cur].state == T_PAUSED || tts[cur].state == T_ERROR)
        tt_resume(cur);
    else
        tt_pause(cur);
}
static void open_fetched(int f)                 /* a file of it in its own program; -1: all of it */
{
    static char p[1400];
    struct torrent *t = &tts[cur];
    FSSpec s;
    if (!t->m.files) {
        say("What is in it isn't known yet.");
        return;
    }
    if (f >= 0 && t->m.files[f].got < t->m.files[f].size) {
        say("That one isn't all here yet.");
        return;
    }
    if (f < 0 && t->m.one && t->m.files[0].got < t->m.files[0].size) {
        say("It isn't all here yet.");
        return;
    }
    ksnprintf(p, sizeof p, f >= 0 && !t->m.one ? "%s/%s/%s" : "%s/%s", tt_folder, t->base, f >= 0 ? t->m.files[f].path : "");
    if (NFPathToSpec(p, &s) || NFOpenInFinder(&s))
        say("It couldn't be opened: no program here knows that sort of file.");
}
static void button(int id)
{
    const char *why = NULL;
    StandardFileReply r;
    switch (id) {
    case B_OPEN:
        StandardGetFile(NULL, -1, NULL, &r);
        if (r.sfGood)
            open_doc(&r.sfFile);
        break;
    case B_LINK: begin_link(); break;
    case B_PAUSE: pause_cur(); break;
    case B_REMOVE: remove_cur(); break;
    case B_ADD: {
        int i = tt_add_magnet(link_text, &why);
        if (i >= 0)
            end_link();
        added(i, why);
        break;
    }
    case B_CANCEL: end_link(); break;
    default:
        tab = id - B_TAB;
        top_line = 0;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (linking)
        return;
    if (y >= LIST_Y && y < LIST_Y + ROW * ROWS) {
        int i = row_of(top_row + (y - LIST_Y) / ROW);
        if (x >= W - 26 && count() > ROWS)
            top_row = (int)lim(top_row + (y > LIST_Y + ROW * ROWS / 2 ? 1 : -1), 0, count() - ROWS);
        else if (i >= 0) {
            choose_row(i);
            if (clicks == 2)
                open_fetched(-1);
        }
    } else if (y > BOX_Y + 20 && y < BOX_Y + BOX_H && cur >= 0) {
        if (x >= W - 26)
            top_line = (int)lim(top_line + (y > BOX_Y + BOX_H / 2 ? SHOWN - 1 : 1 - SHOWN), 0, MAX(lines() - SHOWN, 0));
        else if (tab == TAB_FILES && x < 60) {
            int f = file_line(top_line + (y - BOX_Y - 22) / LINE);
            if (f >= 0 && (y - BOX_Y - 22) / LINE < SHOWN)
                tt_want(cur, f, !tts[cur].m.files[f].want);
        } else if (tab == TAB_FILES && clicks == 2) {
            int f = file_line(top_line + (y - BOX_Y - 22) / LINE);
            if (f >= 0 && (y - BOX_Y - 22) / LINE < SHOWN)
                open_fetched(f);
        }
    }
    app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (linking) {
        if (ch == 13 || ch == 3)
            button(B_ADD);
        else if (ch == 27)
            end_link();
        else
            app_field_key(&link_field, ch);
        return;
    }
    int at = 0;
    while (at < count() && row_of(at) != cur)
        at++;
    if (ch == 30 || ch == 31) {
        int i = row_of(MAX(at + (ch == 31 ? 1 : -1), 0));
        if (i >= 0)
            choose_row(i);
    } else if (ch == 9) {
        tab = (tab + 1) % 4;
        top_line = 0;
    } else if (ch == 11 || ch == 12) {
        top_line = (int)lim(top_line + (ch == 12 ? SHOWN - 1 : 1 - SHOWN), 0, MAX(lines() - SHOWN, 0));
    } else if (ch == ' ') {
        pause_cur();
    }
    app_dirty = true;
}
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), t = GetMenuHandle(M_TORRENT), l = GetMenuHandle(M_LIMITS);
    Str255 name;
    bool on = cur >= 0 && !linking, still = on && (tts[cur].state == T_PAUSED || tts[cur].state == T_ERROR);
    SetMenuItemText(t, I_PAUSE, nf_pstr(name, still ? "Resume" : "Pause"));
    for (int i = I_PAUSE; i <= I_COPYLINK; i++)
        if (i != 3)
            (on && (i != I_CHECK || tts[cur].m.files) ? EnableItem : DisableItem)(t, (int16_t)i);
    (on && tts[cur].m.files ? EnableItem : DisableItem)(t, I_LOOK);
    (linking ? EnableItem : DisableItem)(e, I_PASTE);
    for (int i = 0; i < 6; i++) {
        CheckItem(l, (int16_t)(I_DOWN + i), tt_limit_down == down_limits[i] * 1000);
        CheckItem(l, (int16_t)(I_UP + i), tt_limit_up == up_limits[i] * 1000);
    }
    for (int i = 0; i < 4; i++)
        CheckItem(l, (int16_t)(I_STOP + i), tt_ratio == ratios[i]);
    CheckItem(l, I_DHT, tt_use_dht);
}
static void copy_link(void)
{
    static uint8_t b[TT_TRACKERS * TT_URL + 200];
    struct out o = { b, 0, sizeof b, false };
    char h[4];
    o_s(&o, "magnet:?xt=urn:btih:");
    for (int i = 0; i < 20; i++) {
        ksnprintf(h, sizeof h, "%02x", tts[cur].hash[i]);
        o_s(&o, h);
    }
    for (int k = -1; k < tts[cur].ntr; k++) {
        o_s(&o, k < 0 ? "&dn=" : "&tr=");
        for (const char *p = k < 0 ? tts[cur].m.files ? tts[cur].m.name : tts[cur].base : tts[cur].tr[k].url; *p; p++)
            if ((*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z') || *p == '-' || *p == '.' || *p == '_')
                o_raw(&o, p, 1);
            else {
                ksnprintf(h, sizeof h, "%%%02X", (uint8_t)*p);
                o_s(&o, h);
            }
    }
    Ptr p = o.over ? 0 : NewPtr((uint32_t)o.n);
    if (!p)
        return;
    memcpy(G(p), b, (size_t)o.n);
    ZeroScrap();
    PutScrap(o.n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
    say("Its magnet link has been copied, for someone else to add.");
}
static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == I_QUIT)
            app_quit = true;
        else if (!linking)
            button(item == I_OPEN ? B_OPEN : B_LINK);
    } else if (menu == M_EDIT) {
        if (item == I_PASTE && linking)
            paste();
        else if (item == I_PASTE)
            begin_link();
    } else if (menu == M_TORRENT && item == I_PLACE) {
        FSSpec s;
        if (NFPathToSpec(tt_folder, &s) || NFOpenInFinder(&s))
            say("There is no Downloads folder yet: it comes with the first torrent.");
    } else if (menu == M_TORRENT && item == I_LOOK) {
        if (cur >= 0 && !linking)
            open_fetched(-1);
    } else if (menu == M_TORRENT && item >= I_PAUSEALL) {
        for (int i = 0; i < TT_MOST; i++)
            if (!tts[i].leaving)
                (item == I_PAUSEALL ? tt_pause : tt_resume)(i);
    } else if (menu == M_TORRENT && cur >= 0 && !linking) {
        if (item == I_PAUSE)
            pause_cur();
        else if (item == I_REMOVE)
            remove_cur();
        else if (item == I_CHECK)
            tt_check_all(cur);
        else if (item == I_COPYLINK)
            copy_link();
    } else if (menu == M_LIMITS) {
        if (item >= I_DOWN && item < I_DOWN + 6)
            tt_limit_down = down_limits[item - I_DOWN] * 1000;
        else if (item >= I_UP && item < I_UP + 6)
            tt_limit_up = up_limits[item - I_UP] * 1000;
        else if (item >= I_STOP && item < I_STOP + 4)
            tt_ratio = ratios[item - I_STOP];
        else if (item == I_DHT)
            tt_use_dht = !tt_use_dht;
        save_prefs();
    }
    app_dirty = true;
}
static void tick(void)
{
    static uint32_t drawn;
    NetInfo ni;
    uint32_t now = TickCount();
    static uint32_t noted;
    if (now - noted >= SEC) {
        int a = 0, b = 0;
        noted = now;
        for (int i = 0; i < TT_MOST; i++)
            a += tts[i].rdown, b += tts[i].rup;
        past_in[past_n % PAST] = a, past_out[past_n % PAST] = b;
        past_n++;
    }
    if (now - drawn >= 30) {
        drawn = now;
        app_dirty = true;
        NetGetInfo(&ni);
        online = ni.ready;
        tt_ip = ni.ip;
        if (tt_udp < 0 && online)               /* a cable put in after we began */
            tt_udp = NetUDPOpen((uint16_t)tt_port);
    }
#ifdef MAGPIE_PRETEND
    for (int i = 0; i < TT_MOST; i++)
        for (uint32_t k = 0; k < SW && tts[i].state; k++)
            peer_found(&tts[i], 0xc0a80100 + 20 + k, 6881);
#endif
    tt_step();
    static uint32_t swept;
    if (now - swept > 3 * SEC) {                /* what the program was told is written soon; which pieces are here, now and then */
        swept = now;
        for (int i = 0; i < TT_MOST; i++)
            if (dirty[i])
                save_one(i);
    }
    if (now - saved_at > 20 * SEC) {
        saved_at = now;
        for (int i = 0; i < TT_MOST; i++)
            if (tts[i].state == T_CHECK || (tts[i].state == T_RUN && (tts[i].nwant || tts[i].rup)))
                save_one(i);
        save_prefs();
    }
    if (cur < 0 || !tts[cur].state) {
        cur = -1;
        if (row_of(0) >= 0)
            choose_row(row_of(0));
    }
}
static bool closing(void)
{
    for (int i = 0; i < TT_MOST; i++)
        save_one(i);
    save_prefs();
    tt_end();
    return true;
}
static void start(void)
{
    static const char *const tabs[] = { "About It", "Files", "People", "Trackers", "Speed" };
    app_add_button(B_OPEN, B_PUSH, 12, 12, 76, 26, "Open...");
    app_add_button(B_LINK, B_PUSH, 96, 12, 90, 26, "Add Link...");
    app_add_button(B_PAUSE, B_PUSH, 210, 12, 80, 26, "Pause");
    app_add_button(B_REMOVE, B_PUSH, 298, 12, 80, 26, "Remove");
    for (int i = 0; i < TABS; i++)
        app_add_button(B_TAB + i, B_RADIO, 16 + i * 100, TABS_Y, 96, 20, tabs[i]);
    saved_at = TickCount();
    tt_begin(6881);
    load();
}
static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x;
    if (y < LIST_Y + ROW * ROWS)
        top_row = (int)lim(top_row + n, 0, MAX(count() - ROWS, 0));
    else
        top_line = (int)lim(top_line + n * 3, 0, MAX(lines() - SHOWN, 0));
    app_dirty = true;
}

static void resized(void)
{
    if (linking) {
        app_put(B_ADD, W - 70 - 98, 150 + 104);
        app_put(B_CANCEL, W - 70 - 190, 150 + 104);
    }
}
int main(void)
{
    static struct app a = { .name = "Magpie", .creator = FOUR_CC('N', 'f', 'M', 'p'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 680, .minh = 430, .resized = resized, .period = 1, .background = true, .start = start,
        .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .open = open_doc, .close = closing, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
