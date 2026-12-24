/*
 * Flipside: Soulseek, where people let each other fetch the music they have
 * (docs/FLIPSIDE.md). Original code. The engine is soul.h (with wire.h),
 * which knows nothing of windows; this is the window.
 */
#include "apps/common/app.h"
#include "src/kernel/macroman.c"
#include "src/media/inflate.c"
#include "errors.h"
#include "apps/flipside/soul.h"

enum { M_FILE = 129, M_EDIT = 130, M_SHOW = 131, M_ITEM = 132, M_LIMITS = 133 };
enum { I_SIGN = 1, I_OUT, I_QUIT = 4 };
enum { I_CUT = 3, I_COPY, I_PASTE };
enum { I_FETCH = 1, I_FOLDER, I_THEIRS, I_WORDS = 5, I_HUSH, I_PAUSE = 8, I_REMOVE, I_FIND, I_CLEAR = 12 };
enum { I_DOWN = 2, I_UP = 9, I_EARS = 16 };
enum { B_TAB = 1, B_SEARCH = 10, B_MUSIC, B_GOOD, B_BEST, B_FETCH, B_FOLDER, B_THEIRS, B_PAUSE, B_REMOVE, B_REVEAL, B_CLEAR, B_SHARE, B_SHAREMUSIC, B_LOOK, B_OPENSHARE, B_SEND, B_HUSH, B_BROWSE,
       B_SIGN, B_CANCEL = 40, B_KEEP, B_MAKE, B_SEE, B_GO };
enum { TAB_SEARCH, TAB_GETS, TAB_SHELF, TAB_WORDS, TAB_SHARE, TABS };
enum { SEC = 60 };
enum { W0 = 900, H0 = 580, TOP = 46, LINE = 19, FOOT = 26 };
#define W (app->w)
#define H (app->h)
#define INK 0x1c1c24
#define SOFT 0x5c5c68
#define RED 0xa02020
#define SHAREDIR "/boot/Shared for Soulseek"

static const int down_limits[6] = { 0, 2000, 1000, 500, 200, 50 }, up_limits[6] = { 0, 1000, 500, 200, 100, 20 };
static struct { uint32_t magic; char name[SO_NAME], pass[64]; int32_t keep, down, up, share, sharemusic, deaf, music, quality, nignore; char ignore[40][SO_NAME]; } prefs;
static int tab;
static bool signing, seeing, dirty, online, news;
static char status[200];
static uint32_t status_until, saved_at;
static char f_words[200], f_name[31], f_pass[64], f_say[400], f_user[SO_NAME], f_filter[80];
static struct app_field search = { f_words, sizeof f_words, 0 }, name_field = { f_name, sizeof f_name, 0 }, pass_field = { f_pass, sizeof f_pass, 0 }, say_field = { f_say, sizeof f_say, 0 },
    user_field = { f_user, sizeof f_user, 0 }, filter = { f_filter, sizeof f_filter, 0 };
static struct app_field *active = &search;

static void *so_alloc(size_t n) { Ptr p = NewPtr((uint32_t)n + 8); return p ? G(p) : NULL; }
static void so_free(void *p)
{
    if (p)
        DisposePtr((Ptr)GA(p));
}
static uint32_t so_random(void) { return (uint32_t)cv_rand(1 << 15) << 17 ^ (uint32_t)cv_rand(1 << 15) << 5 ^ TickCount(); }
static bool so_exists(const char *path)
{
    FSSpec spec;
    return NFPathToSpec(path, &spec) == noErr;
}
static void so_delete(const char *path)
{
    FSSpec spec;
    if (NFPathToSpec(path, &spec) == noErr)
        FSpDelete(&spec);
}
static void say(const char *s)
{
    ksnprintf(status, sizeof status, "%s", s);
    status_until = TickCount() + 9 * SEC;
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
static const char *while_of(int64_t secs)
{
    static char s[40];
    if (secs < 60)
        ksnprintf(s, sizeof s, "under a minute");
    else if (secs < 3600)
        ksnprintf(s, sizeof s, "%d minute%s", (int)(secs / 60), secs < 120 ? "" : "s");
    else
        ksnprintf(s, sizeof s, "%d h %d min", (int)MIN(secs / 3600, 999), (int)(secs / 60 % 60));
    return s;
}
/* What somebody wrote, whatever it is, cut to fit w. */
static void words(int x, int y, int w, const char *s, uint32_t c)
{
    char u[420], t[420];
    so_show(u, sizeof u, s);
    int n = utf8_to_macroman(u, t, sizeof t - 1);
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
static void save_prefs(void)
{
    prefs.magic = 0x4e664632;
    prefs.down = so_down_limit;
    prefs.up = so_up_limit;
    prefs.nignore = so_nignore;
    memcpy(prefs.ignore, so_ignore, sizeof prefs.ignore);
    static char pass[64];
    memcpy(pass, prefs.pass, sizeof pass);
    if (!prefs.keep)
        memset(prefs.pass, 0, sizeof prefs.pass);
    app_save("Flipside Settings", &prefs, sizeof prefs);
    memcpy(prefs.pass, pass, sizeof pass);
    memset(pass, 0, sizeof pass);
}
static void save_list(void)
{
    enum { CAP = 1 << 20 };
    dirty = false;
    saved_at = TickCount();
    uint8_t *b = so_alloc(CAP);
    int n = b ? so_save(b, CAP) : 0;
    if (!n || !app_save("Flipside Downloads", b, n))
        say("The list of downloads couldn't be saved on the card.");
    so_free(b);
}
static void load(void)
{
    enum { CAP = 1 << 20 };
    if (app_load("Flipside Settings", &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != 0x4e664632) {
        memset(&prefs, 0, sizeof prefs);
        prefs.keep = true;
        prefs.music = true;
        prefs.up = 500000;
    }
    prefs.name[30] = prefs.pass[63] = 0;
    so_down_limit = MAX(prefs.down, 0);
    so_up_limit = MAX(prefs.up, 0);
    so_nignore = MIN(MAX(prefs.nignore, 0), 40);
    memcpy(so_ignore, prefs.ignore, sizeof so_ignore);
    for (int i = 0; i < 40; i++)
        so_ignore[i][SO_NAME - 1] = 0;
    uint8_t *b = so_alloc(CAP);
    int32_t n = b ? app_load("Flipside Downloads", b, CAP) : 0;
    if (n > 0)
        so_load(b, n);
    so_free(b);
}

/* ---- what we share ---- */
static int share_depth;
static void share_folder(const FSSpec *spec, const char *base, const char *called)
{
    NFCatItem it;
    int nb = (int)strlen(base);
    if (++share_depth < 12)
        for (int pass = 0; pass < 2; pass++)    /* its files first, all together */
            for (int16_t i = 1; NFGetIndItem(spec, i, &it) == noErr; i++) {
                char path[600], name[700];
                if (it.isFolder != (pass == 1) || it.spec.name[0] == 0 || it.spec.name[1] == '.' || NFSpecToPath(&it.spec, path, sizeof path) != noErr || (int)strlen(path) <= nb)
                    continue;
                if (it.isFolder) {
                    share_folder(&it.spec, base, called);
                    continue;
                }
                ksnprintf(name, sizeof name, "%s%s", called, path + nb);
                for (char *p = name; *p; p++)
                    if (*p == '/')
                        *p = '\\';
                if (it.dataSize > 0 && !so_share_add(path, name, (uint32_t)it.dataSize))
                    break;
            }
    share_depth--;
}
static void share_all(void)
{
    FSSpec spec;
    int32_t dir;
    so_share_none();
    if (prefs.share) {
        OSErr e = NFPathToSpec(SHAREDIR, &spec);
        if (e == fnfErr)
            FSpDirCreate(&spec, smSystemScript, &dir);
        share_folder(&spec, SHAREDIR, "Shared");
    }
    if (prefs.sharemusic && NFPathToSpec("/boot/Music", &spec) == noErr)
        share_folder(&spec, "/boot/Music", "Music");
    so_share_ready();
    app_dirty = true;
}

/* ---- a list of files, sorted and sifted ---- */
enum { S_NAME, S_FOLDER, S_SIZE, S_LENGTH, S_QUALITY, S_WHO, S_READY, S_NONE };
struct view { struct list *l; int *at; int n, cap, top, cur, sort, seen; bool down, stale; uint32_t when; };
static struct view hits = { .l = &so_hits, .cur = -1, .sort = S_READY, .stale = true }, shelf = { .l = &so_shelf, .cur = -1, .sort = S_FOLDER, .stale = true };
static int quality(const struct found *f)       /* to compare: what it keeps of the sound */
{
    if (f->kind == KIND_FLAC || f->kind == KIND_WAV || f->kind == KIND_AIFF)
        return 10000 + f->bits * 100 + f->rate / 1000;
    if (f->kbps)
        return f->kbps;
    return f->secs > 0 && is_music(f->kind) ? (int)MIN(f->size * 8 / 1000 / f->secs, 9999) : 0;
}
static int compare_text(const char *a, const char *b)
{
    while (*a && low((uint8_t)*a) == low((uint8_t)*b))
        a++, b++;
    return low((uint8_t)*a) - low((uint8_t)*b);
}
static int compare(const struct view *v, int i, int j)
{
    const struct found *a = &v->l->f[i], *b = &v->l->f[j];
    const char *na = said(v->l, a->name), *nb = said(v->l, b->name);
    int64_t d = 0;
    switch (v->sort) {
    case S_NAME: d = compare_text(leaf(na), leaf(nb)); break;
    case S_FOLDER: d = compare_text(na, nb); break;
    case S_SIZE: d = b->size - a->size; break;
    case S_LENGTH: d = b->secs - a->secs; break;
    case S_QUALITY: d = quality(b) - quality(a); break;
    case S_WHO: d = compare_text(said(v->l, a->who), said(v->l, b->who)); break;
    case S_READY:
        d = a->open != b->open ? b->open - a->open : MIN(a->queue, 1000) / 20 - MIN(b->queue, 1000) / 20;
        if (!d)
            d = (int64_t)b->speed - a->speed;
        break;
    }
    if (d)
        return (d < 0 ? -1 : 1) * (v->down ? -1 : 1);
    return i - j;
}
static bool sifted(const struct view *v, const struct found *f)
{
    if (v->l == &so_hits) {
        if (prefs.music && !is_music(f->kind))
            return false;
        return prefs.quality == 0 || quality(f) >= (prefs.quality == 1 ? 256 : 10000);
    }
    return !f_filter[0] || so_match(said(v->l, f->name), (const uint8_t *)f_filter, (int)strlen(f_filter));
}
static void sort_view(struct view *v)
{
    v->stale = false;
    v->when = TickCount();
    v->seen = v->l->n;
    v->n = 0;
    if (v->l->n > v->cap) {
        so_free(v->at);
        v->cap = MAX(v->l->n + 2000, 5000);
        v->at = so_alloc((size_t)v->cap * sizeof(int) * 2);
        if (!v->at)
            v->cap = 0;
    }
    if (!v->cap)
        return;
    for (int i = 0; i < v->l->n; i++)
        if (sifted(v, &v->l->f[i]))
            v->at[v->n++] = i;
    int *a = v->at, *b = v->at + v->cap;        /* a merge sort, from the bottom */
    for (int k = 1; k < v->n; k *= 2) {
        for (int i = 0; i < v->n; i += 2 * k) {
            int p = i, pe = MIN(i + k, v->n), q = pe, qe = MIN(i + 2 * k, v->n), o = i;
            while (p < pe || q < qe)
                b[o++] = q >= qe || (p < pe && compare(v, a[p], a[q]) <= 0) ? a[p++] : a[q++];
        }
        int *t = a;
        a = b;
        b = t;
    }
    if (a != v->at)
        memcpy(v->at, a, (size_t)v->n * sizeof(int));
}
/* More have come: in their places, or below, when something is chosen or
 * scrolled to and rows must not slide from under the hand. */
static void more_in_view(struct view *v)
{
    if ((v->cur < 0 && !v->top) || v->l->n > v->cap || v->l->n < v->seen) {
        sort_view(v);
        return;
    }
    for (; v->seen < v->l->n; v->seen++)
        if (sifted(v, &v->l->f[v->seen]))
            v->at[v->n++] = v->seen;
    v->when = TickCount();
}
static struct view *view(void) { return tab == TAB_SHELF ? &shelf : &hits; }
#define VIEW_Y (TOP + 74)
#define ROWS ((H - FOOT - 40 - VIEW_Y - 20) / LINE)
struct col { int x, w; const char *name; };
static void columns(struct col c[7])
{
    int own = tab == TAB_SEARCH, rest = W - 24 - 14 - 70 - 54 - 104 - (own ? 190 : 0), x = 22;
    int w[7] = { rest * 6 / 10, rest * 4 / 10, 70, 54, 104, own ? 110 : 0, own ? 80 : 0 };
    static const char *const n[7] = { "Name", "Folder", "Size", "Length", "Quality", "From", "Ready" };
    for (int i = 0; i < 7; i++) {
        c[i] = (struct col){ x, w[i] - 8, n[i] };
        x += w[i];
    }
}
static void folder_of(const char *path, char *out, int cap)     /* the last one or two */
{
    const char *l = leaf(path), *e = l > path ? l - 1 : path, *d = e;
    int up = 0;
    while (d > path && (d[-1] != '\\' || ++up < 2))
        d--;
    int n = MIN((int)(e - d), cap - 1);
    for (int i = 0; i < n; i++)
        out[i] = d[i] == '\\' ? '/' : d[i];
    out[MAX(n, 0)] = 0;
}
static void quality_text(const struct found *f, char *s, int cap)
{
    s[0] = 0;
    if (f->kind == KIND_PROGRAM)
        ksnprintf(s, (size_t)cap, "a program!");
    else if (quality(f) >= 10000 && f->bits)
        ksnprintf(s, (size_t)cap, "%d-bit %d.%d kHz", f->bits, f->rate / 1000, f->rate / 100 % 10);
    else if (quality(f) >= 10000)
        ksnprintf(s, (size_t)cap, "lossless");
    else if (quality(f))
        ksnprintf(s, (size_t)cap, "%d kbit/s%s", quality(f), f->vbr ? " V" : "");
}
static void draw_bar(int y, int h, int first, int shown, int all)
{
    if (all <= shown)
        return;
    cv_rect(W - 22, y, 8, h, 0xd8d8e0);
    int k = MAX(h * shown / all, 14);
    cv_rect(W - 22, y + (int)((int64_t)(h - k) * first / (all - shown)), 8, k, 0x8080a0);
}
static void frame(int y, int h)
{
    cv_rect(12, y, W - 24, h, 0x6a6a74);
    cv_rect(13, y + 1, W - 26, h - 2, 0xffffff);
}
static void draw_view(struct view *v, const char *none, const char *none2)
{
    struct col c[7];
    if (v->stale)
        sort_view(v);
    else if (v->seen != v->l->n && TickCount() - v->when > 40)
        more_in_view(v);
    columns(c);
    frame(VIEW_Y, 22 + ROWS * LINE);
    cv_rect(13, VIEW_Y + 1, W - 26, 19, 0xe6e6ee);
    for (int i = 0; i < 7; i++) {
        if (c[i].w <= 0)
            continue;
        cv_font(kFontSans, 10, v->sort == i ? bold : 0);
        cv_text(c[i].x, VIEW_Y + 14, c[i].name, v->sort == i ? INK : SOFT);
        if (v->sort == i) {
            int x = c[i].x + cv_width(c[i].name) + 6;
            for (int k = 0; k < 4; k++)
                cv_rect(x + k, VIEW_Y + (v->down ? 12 - k : 8 + k), 7 - 2 * k, 1, SOFT);
        }
    }
    v->top = (int)MAX(MIN(v->top, v->n - ROWS), 0);
    if (!v->n) {
        cv_font(kFontSans, 14, bold);
        cv_centre(W / 2, VIEW_Y + 90, none, SOFT);
        cv_font(kFontSans, 12, 0);
        cv_centre(W / 2, VIEW_Y + 114, none2, SOFT);
    }
    cv_font(kFontSans, 12, 0);
    for (int r = 0; r < ROWS && v->top + r < v->n; r++) {
        int i = v->at[v->top + r], y = VIEW_Y + 21 + r * LINE;
        const struct found *f = &v->l->f[i];
        const char *path = said(v->l, f->name);
        char s[200];
        bool on = i == v->cur;
        cv_rect(13, y, W - 26, LINE, on ? 0xd8dcf8 : r & 1 ? 0xf5f5fa : 0xffffff);
        uint32_t ink = f->kind == KIND_PROGRAM ? RED : INK;
        words(c[0].x, y + 14, c[0].w, leaf(path), ink);
        folder_of(path, s, sizeof s);
        words(c[1].x, y + 14, c[1].w, s, SOFT);
        cv_text(c[2].x, y + 14, amount(f->size), SOFT);
        if (f->secs) {
            ksnprintf(s, sizeof s, "%d:%02d", MIN(f->secs / 60, 9999), f->secs % 60);
            cv_text(c[3].x, y + 14, s, SOFT);
        }
        quality_text(f, s, sizeof s);
        cv_text(c[4].x, y + 14, s, f->kind == KIND_PROGRAM ? RED : SOFT);
        if (tab == TAB_SEARCH) {
            words(c[5].x, y + 14, c[5].w, said(v->l, f->who), SOFT);
            ksnprintf(s, sizeof s, f->open ? "at once" : f->queue ? "%d waiting" : "in a while", MIN(f->queue, 9999));
            cv_text(c[6].x, y + 14, s, f->open ? 0x2c7c44 : SOFT);
        }
    }
    draw_bar(VIEW_Y + 23, ROWS * LINE - 4, v->top, ROWS, v->n);
}

/* ---- downloads ---- */
enum { GROW = 40 };
#define GROWS ((H - FOOT - 40 - TOP - 12) / GROW)
static int gcur = -1, gtop;
static int get_row(int n)                       /* the n-th on the list; -1: none */
{
    for (int i = 0; i < SO_GETS; i++)
        if (gets[i].state && n-- == 0)
            return i;
    return -1;
}
static int get_count(void) { int n = 0; for (int i = 0; i < SO_GETS; i++) n += gets[i].state != G_FREE; return n; }
static void get_text(const struct get *g, char *s, int cap)
{
    size_t n = (size_t)cap;
    switch (g->state) {
    case G_WAIT:
        if (so_state != SO_ON)
            ksnprintf(s, n, "It goes on when you are signed in");
        else
            ksnprintf(s, n, "%s%s", g->why[0] ? g->why : "About to ask", g->why[0] ? "; it will be tried again" : "");
        break;
    case G_ASKED:
        if (g->place)
            ksnprintf(s, n, "Number %d in their queue", g->place);
        else
            ksnprintf(s, n, "Asked for, and waiting for a turn");
        break;
    case G_READY: ksnprintf(s, n, "They are ready to send it"); break;
    case G_MOVE:
        ksnprintf(s, n, "%s of %s, %s a second, %s left", amount(g->got), amount(g->size), amount(g->speed), g->speed > 100 ? while_of((g->size - g->got) / g->speed) : "some time");
        break;
    case G_DONE: ksnprintf(s, n, "%s", g->why[0] ? g->why : "Here"); break;
    case G_PAUSED: ksnprintf(s, n, "Paused: %s of %s", amount(g->sure), amount(g->size)); break;
    default: ksnprintf(s, n, "%s", g->why); break;
    }
}
static void draw_gets(void)
{
    int all = get_count();
    frame(TOP + 8, GROWS * GROW + 2);
    gtop = MAX(MIN(gtop, all - GROWS), 0);
    if (!all) {
        cv_font(kFontSans, 14, bold);
        cv_centre(W / 2, TOP + 110, "Nothing is being fetched", SOFT);
        cv_font(kFontSans, 12, 0);
        cv_centre(W / 2, TOP + 134, "Search for something, then double-click it. Fetch only what you may.", SOFT);
    }
    for (int r = 0; r < GROWS; r++) {
        int i = get_row(gtop + r), y = TOP + 9 + r * GROW;
        if (i < 0)
            break;
        const struct get *g = &gets[i];
        char s[200];
        cv_rect(13, y, W - 26, GROW - 1, i == gcur ? 0xd8dcf8 : r & 1 ? 0xf5f5fa : 0xffffff);
        cv_rect(13, y + GROW - 1, W - 26, 1, 0xe2e2ea);
        cv_font(kFontSans, 12, bold);
        words(24, y + 16, W - 330, leaf(g->path), INK);
        cv_font(kFontSans, 12, 0);
        int x = W - 290, w = 180, f = (int)((w - 2) * (g->state == G_DONE ? g->size : g->got) / MAX(g->size, 1));
        cv_rect(x, y + 7, w, 11, 0x6a6a76);
        cv_rect(x + 1, y + 8, w - 2, 9, 0xe2e2ea);
        uint32_t c = g->state == G_DONE ? g->odd ? 0xc08020 : 0x3c9458 : g->state == G_MOVE ? 0x5858c8 : 0x9a9aa8;
        for (int k = 0; k < 9 && f > 0; k++)
            cv_rect(x + 1, y + 8 + k, f, 1, cv_mix(0xffffff, c, 110 + k * 18));
        ksnprintf(s, sizeof s, "%d%%", (int)((g->state == G_DONE ? g->size : g->got) * 100 / MAX(g->size, 1)));
        right(W - 34, y + 17, s, INK);
        cv_font(kFontSans, 10, 0);
        get_text(g, s, sizeof s);
        words(24, y + 32, W - 330, s, g->state == G_FAILED || g->odd ? RED : SOFT);
        ksnprintf(s, sizeof s, "from %s", g->user);
        words(x, y + 32, 240, s, SOFT);
    }
    draw_bar(TOP + 12, GROWS * GROW - 6, gtop, GROWS, all);
}

/* ---- words between people ---- */
static char talk_to[SO_NAME];
static char people[60][SO_NAME];
static int npeople;
static void find_people(void)                   /* the latest first */
{
    npeople = 0;
    if (talk_to[0])
        memcpy(people[npeople++], talk_to, SO_NAME);
    for (int i = so_nwords - 1; i >= 0; i--) {
        bool there = false;
        for (int k = 0; k < npeople; k++)
            there |= !strcmp(people[k], so_words_kept[i].who);
        if (!there && npeople < 60)
            memcpy(people[npeople++], so_words_kept[i].who, SO_NAME);
    }
}
#define TALK_H (H - FOOT - 40 - TOP - 8)
static void draw_words(void)
{
    cv_rect(12, TOP + 8, 170, TALK_H, 0x6a6a74);
    cv_rect(13, TOP + 9, 168, TALK_H - 2, 0xffffff);
    cv_rect(190, TOP + 8, W - 202, TALK_H, 0x6a6a74);
    cv_rect(191, TOP + 9, W - 204, TALK_H - 2, 0xffffff);
    find_people();
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < npeople && i < (TALK_H - 4) / LINE; i++) {
        bool on = !strcmp(people[i], talk_to);
        if (on)
            cv_rect(13, TOP + 10 + i * LINE, 168, LINE, 0xd8dcf8);
        words(22, TOP + 24 + i * LINE, 150, people[i], INK);
    }
    if (!npeople)
        cv_text(22, TOP + 28, "Nobody yet", SOFT);
    if (!talk_to[0]) {
        cv_text(206, TOP + 32, "Choose somebody's file and then Say Something in the Item menu, or wait to be spoken to.", SOFT);
        cv_text(206, TOP + 52, "What is said here goes through the server as it is: it is not secret.", SOFT);
        return;
    }
    int y = TOP + TALK_H - 6;                   /* from the last, upwards */
    for (int i = so_nwords - 1; i >= 0 && y > TOP + 26; i--) {
        const struct word *w = &so_words_kept[i];
        if (strcmp(w->who, talk_to))
            continue;
        char t[420], lines[8][160];
        int n = utf8_to_macroman(w->text, t, sizeof t - 1), nl = 0, a = 0;
        t[MIN(MAX(n, 0), (int)sizeof t - 1)] = 0;
        cv_font(kFontSans, 12, 0);
        n = (int)strlen(t);
        while (a < n && nl < 8) {               /* broken where it fits */
            int e = a, gap = a;
            while (e < n && e - a < 158 && TextWidth(t, (int16_t)a, (int16_t)(e - a + 1)) < W - 330) {
                if (t[e] == ' ')
                    gap = e;
                e++;
            }
            if (e < n && gap > a)
                e = gap;
            e = MAX(e, a + 1);
            memcpy(lines[nl], t + a, (size_t)(e - a));
            lines[nl++][e - a] = 0;
            a = e + (t[e] == ' ');
        }
        for (int k = nl - 1; k >= 0 && y > TOP + 26; k--) {
            cv_text(310, y, lines[k], INK);
            if (!k) {
                cv_font(kFontSans, 12, bold);
                words(202, y, 100, w->ours ? "You" : w->who, w->ours ? 0x3c3ca0 : 0x8a4a10);
                cv_font(kFontSans, 12, 0);
            }
            y -= 17;
        }
        y -= 3;
    }
}

/* ---- sharing ---- */
static void draw_share(void)
{
    char s[240];
    int y = TOP + 26;
    cv_font(kFontSans, 14, bold);
    cv_text(20, y, "What you let others fetch", INK);
    cv_font(kFontSans, 12, 0);
    cv_text(20, y + 20, "Nothing, unless you tick a box here. Only what is in those folders can ever be seen or fetched; the rest of the card can't.", SOFT);
    cv_text(20, y + 38, "Most people here share something, and some won't give to those who don't. Share only what you may: your own music, say.", SOFT);
    if (nshares)
        ksnprintf(s, sizeof s, "%d file%s in %d folder%s can be fetched by others. %s given since Flipside was opened.", nshares, nshares == 1 ? "" : "s", so_share_dirs, so_share_dirs == 1 ? "" : "s", amount(so_given_all));
    else
        ksnprintf(s, sizeof s, "%s", prefs.share || prefs.sharemusic ? "There is nothing in there yet. Put something in, then click Look Again." : "Nothing is shared.");
    cv_text(20, TOP + 142, s, nshares ? 0x2c7c44 : INK);
    int top = TOP + 156, h = H - FOOT - 40 - top, n = 0;
    frame(top, h);
    cv_rect(13, top + 1, W - 26, 19, 0xe6e6ee);
    cv_font(kFontSans, 10, bold);
    cv_text(24, top + 14, "Going to", SOFT);
    cv_text(170, top + 14, "File", SOFT);
    cv_text(W - 260, top + 14, "How it goes", SOFT);
    cv_font(kFontSans, 12, 0);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < SO_GIVES && 22 + (n + 1) * LINE < h; i++) {
            const struct give *v = &gives[i];
            if (!v->state || (v->state == V_QUEUED) != (pass == 1))
                continue;
            int at = top + 35 + n++ * LINE;
            words(24, at, 138, v->user, INK);
            words(170, at, W - 450, leaf(shares[v->share].name), INK);
            if (v->state == V_MOVE)
                ksnprintf(s, sizeof s, "%s of %s, %s a second", amount(v->sent), amount(shares[v->share].size), amount(v->speed));
            else if (v->state == V_QUEUED)
                ksnprintf(s, sizeof s, "Number %d in the queue", give_place(v));
            else
                ksnprintf(s, sizeof s, "Asking if they are ready");
            cv_text(W - 260, at, s, SOFT);
        }
    if (!n)
        cv_text(24, top + 40, "Nobody is fetching anything of yours just now.", SOFT);
}

/* ---- signing in ---- */
enum { SX = 150, SY = 70, SH = 372 };
#define SW (W - 2 * SX)
static void draw_sign(void)
{
    static const char *const notes[] = {
        "Soulseek has no locks. The name, the password, what you search for and what you fetch all cross the",
        "internet as they are, and people you deal with can see your address. No program can change that.",
        "So use a password you use nowhere else: click Make One Up. There is no way to have one sent again,",
        "so keep it here, or write it down. A new name is yours from the first time you use it.",
        "",
        "What Flipside does see to: nothing is shared unless you choose it; no file comes that you didn't ask",
        "for; nothing that comes can go anywhere but Downloads/Soulseek; nothing that comes is ever run; and",
        "nobody can make it call the other machines in your home." };
    cv_box(SX - 2, SY - 2, SW + 4, SH + 4, 8, 0x50505c, 0x34343c);
    cv_box(SX, SY, SW, SH, 7, 0xf4f4f8, 0xdcdce4);
    cv_font(kFontSans, 14, bold);
    cv_text(SX + 20, SY + 28, "Sign in to Soulseek", INK);
    cv_font(kFontSans, 12, 0);
    cv_text(SX + 20, SY + 62, "Name", INK);
    cv_text(SX + 20, SY + 96, "Password", INK);
    app_field_draw(&name_field, SX + 100, SY + 46, 240, 24, active == &name_field);
    char dots[64];
    int n = (int)strlen(f_pass);
    for (int i = 0; i < n; i++)
        dots[i] = (char)0xa5;
    dots[n] = 0;
    struct app_field hidden = { dots, sizeof dots, pass_field.caret };
    app_field_draw(seeing ? &pass_field : &hidden, SX + 100, SY + 80, 240, 24, active == &pass_field);
    cv_font(kFontSans, 10, 0);
    for (int i = 0; i < 8; i++)
        cv_text(SX + 20, SY + 182 + i * 16, notes[i], i == 2 ? INK : SOFT);
    cv_font(kFontSans, 12, 0);
    if (so_why[0] && so_state == SO_OFF)
        words(SX + 20, SY + 314, SW - 40, so_why, RED);
}
static void show_buttons(void)                  /* those of the open tab; the sheet's */
{
    static const char *const names[TABS] = { "Search", "Downloads", "Their Things", "Words", "Sharing" };
    app_nbuttons = 0;
    int y = H - FOOT - 32;
    for (int i = 0; i < TABS; i++)
        app_add_button(B_TAB + i, B_RADIO, 14 + i * 110, 14, 104, 20, i == TAB_WORDS && news ? "Words (new)" : names[i]);
    app_add_button(B_SIGN, B_PUSH, W - 96, 11, 84, 26, so_wanted ? "Sign Out" : "Sign In...");
    if (tab == TAB_SEARCH) {
        app_add_button(B_SEARCH, B_PUSH, W - 96, TOP + 10, 84, 26, "Search");
        app_add_button(B_MUSIC, B_CHECK, 14, TOP + 46, 110, 20, "Only music");
        app_add_button(B_GOOD, B_CHECK, 134, TOP + 46, 150, 20, "256 kbit/s or better");
        app_add_button(B_BEST, B_CHECK, 304, TOP + 46, 110, 20, "Only lossless");
    }
    if (tab == TAB_SHELF)
        app_add_button(B_BROWSE, B_PUSH, 280, TOP + 10, 84, 26, "Look");
    if (tab == TAB_SEARCH || tab == TAB_SHELF) {
        app_add_button(B_FETCH, B_PUSH, 12, y, 84, 26, "Fetch");
        app_add_button(B_FOLDER, B_PUSH, 104, y, 130, 26, "Fetch the Folder");
        if (tab == TAB_SEARCH)
            app_add_button(B_THEIRS, B_PUSH, 242, y, 150, 26, "See What They Have");
    }
    if (tab == TAB_GETS) {
        app_add_button(B_PAUSE, B_PUSH, 12, y, 84, 26, "Pause");
        app_add_button(B_REMOVE, B_PUSH, 104, y, 84, 26, "Remove");
        app_add_button(B_REVEAL, B_PUSH, 196, y, 120, 26, "Show Its Folder");
        app_add_button(B_CLEAR, B_PUSH, 324, y, 150, 26, "Clear Those Done");
    }
    if (tab == TAB_WORDS) {
        app_add_button(B_SEND, B_PUSH, W - 96, y, 84, 26, "Say");
        app_add_button(B_HUSH, B_PUSH, 12, y, 150, 26, "Don't Hear Them");
    }
    if (tab == TAB_SHARE) {
        app_add_button(B_SHARE, B_CHECK, 20, TOP + 76, 460, 20, "Share the folder \"Shared for Soulseek\" on the card");
        app_add_button(B_SHAREMUSIC, B_CHECK, 20, TOP + 100, 460, 20, "Share the Music folder too");
        app_add_button(B_LOOK, B_PUSH, W - 116, TOP + 74, 100, 26, "Look Again");
        app_add_button(B_OPENSHARE, B_PUSH, W - 236, TOP + 74, 112, 26, "Open Folder");
    }
    if (signing) {
        app_add_button(B_MAKE, B_PUSH, SX + 350, SY + 79, 110, 26, "Make One Up");
        app_add_button(B_SEE, B_CHECK, SX + 100, SY + 112, 130, 20, "Show it");
        app_add_button(B_KEEP, B_CHECK, SX + 100, SY + 134, 300, 20, "Keep it on this card");
        app_add_button(B_GO, B_PUSH, SX + SW - 100, SY + SH - 42, 84, 26, "Sign In");
        app_add_button(B_CANCEL, B_PUSH, SX + SW - 194, SY + SH - 42, 84, 26, "Not Now");
    }
}
static const char *state_text(void)
{
    static char s[200];
    static const char *const t[] = { "Not signed in", "Looking for the server...", "Calling the server...", "Signing in...", "", "" };
    if (!online)
        return "There is no network. See the Network control panel.";
    if (so_state == SO_ON)
        ksnprintf(s, sizeof s, "Signed in as %s", so_me);
    else if (so_state == SO_WAITING)
        ksnprintf(s, sizeof s, "%s. It will be tried again in %s.", so_why[0] ? so_why : "Not connected", while_of((int32_t)(so_again - so_now) / 60));
    else
        return t[so_state];
    return s;
}
static void draw(void)
{
    char s[240];
    int y = H - FOOT - 32;
    show_buttons();
    cv_rect(0, 0, W, H, 0xdedee6);
    cv_rect(0, 0, W, 1, 0xffffff);
    cv_rect(0, TOP - 1, W, 1, 0xb4b4c0);
    cv_rect(0, TOP, W, 1, 0xf4f4f8);
    for (int i = 0; i < TABS; i++)
        app_button(B_TAB + i)->on = tab == i;
    struct view *v = view();
    bool some = v->cur >= 0 && v->cur < v->l->n;
    cv_font(kFontSans, 12, 0);
    if (tab == TAB_SEARCH) {
        app_field_draw(&search, 14, TOP + 11, W - 120, 24, active == &search && !signing);
        app_button(B_MUSIC)->on = prefs.music;
        app_button(B_GOOD)->on = prefs.quality == 1;
        app_button(B_BEST)->on = prefs.quality == 2;
        app_button(B_SEARCH)->off = so_state != SO_ON;
        draw_view(v, so_search_token ? "Nothing yet" : "What would you like to hear?",
                  so_search_token ? so_hits.n ? "There are answers, but not of the kind ticked above." : "Answers come in for a minute or so. Fewer words find more." : "Type a singer, a song or a record. A word with - before it leaves things out: beatles -live");
        cv_font(kFontSans, 12, 0);
        if (so_hits.n) {
            ksnprintf(s, sizeof s, "%d file%s from %d %s", so_hits.n, so_hits.n == 1 ? "" : "s", so_answers, so_answers == 1 ? "person" : "people");
            if (v->n != so_hits.n)
                ksnprintf(s, sizeof s, "%d of %d files, from %d people", v->n, so_hits.n, so_answers);
            right(W - 16, TOP + 60, s, SOFT);
        }
    } else if (tab == TAB_SHELF) {
        cv_text(14, TOP + 28, "Of", SOFT);
        app_field_draw(&user_field, 36, TOP + 11, 236, 24, active == &user_field && !signing);
        app_button(B_BROWSE)->off = so_state != SO_ON || !f_user[0];
        cv_text(14, TOP + 60, "Only", SOFT);
        app_field_draw(&filter, 50, TOP + 45, 222, 22, active == &filter && !signing);
        ksnprintf(s, sizeof s, "%s has %d files%s", so_shelf_of, so_shelf.n, so_shelf.more ? " and more" : "");
        words(376, TOP + 28, W - 390, so_shelf_state == 1 ? "Asking them..." : so_shelf_state == 2 ? s : so_shelf_state < 0 ? "They can't be reached just now, or they won't say." : "", so_shelf_state < 0 ? RED : SOFT);
        draw_view(v, so_shelf_state == 1 ? "Asking..." : "Nothing to see", "Type somebody's name above and click Look, or choose a file of theirs in Search and click See What They Have.");
    } else if (tab == TAB_GETS) {
        bool on = gcur >= 0 && gets[gcur].state;
        app_button(B_PAUSE)->off = !on || gets[gcur].state == G_DONE;
        app_button(B_PAUSE)->label = on && gets[gcur].state == G_PAUSED ? "Resume" : on && gets[gcur].state == G_FAILED ? "Try Again" : "Pause";
        app_button(B_REMOVE)->off = !on;
        app_button(B_REVEAL)->off = !on || !gets[gcur].made;
        draw_gets();
    } else if (tab == TAB_WORDS) {
        draw_words();
        cv_font(kFontSans, 12, 0);
        app_field_draw(&say_field, 190, y + 1, W - 296, 24, active == &say_field && !signing);
        app_button(B_SEND)->off = so_state != SO_ON || !talk_to[0];
        app_button(B_HUSH)->off = !talk_to[0];
    } else {
        app_button(B_SHARE)->on = prefs.share;
        app_button(B_SHAREMUSIC)->on = prefs.sharemusic;
        app_button(B_OPENSHARE)->off = !prefs.share;
        app_button(B_LOOK)->off = !prefs.share && !prefs.sharemusic;
        draw_share();
    }
    if (tab == TAB_SEARCH || tab == TAB_SHELF) {
        app_button(B_FETCH)->off = app_button(B_FOLDER)->off = !some;
        if (tab == TAB_SEARCH)
            app_button(B_THEIRS)->off = !some || so_state != SO_ON;
    }
    cv_font(kFontSans, 10, 0);
    int rd = 0, ru = 0;
    for (int i = 0; i < SO_GETS; i++)
        rd += gets[i].speed;
    for (int i = 0; i < SO_GIVES; i++)
        ru += gives[i].speed;
    ksnprintf(s, sizeof s, "In %s a second   Out %s a second   %s free on the card", amount(rd), amount(ru), amount(MAX(NFStoreRoom("/boot"), 0)));
    right(W - 16, H - 9, s, SOFT);
    cv_disc(20, H - 13, 5, 0x50505c, 0x50505c);
    uint32_t lamp = so_state == SO_ON ? 0x40c060 : so_wanted ? 0xf0b040 : 0xb0b0ba;
    cv_disc(20, H - 13, 4, cv_mix(0xffffff, lamp, 180), lamp);
    words(32, H - 9, W - 400, status[0] && (int32_t)(TickCount() - status_until) < 0 ? status : state_text(), INK);
    if (signing) {
        int sheet = 5;                          /* its own buttons go over everything */
        app_nbuttons -= sheet;
        app_draw_buttons();
        app_nbuttons += sheet;
        app_button(B_KEEP)->on = prefs.keep;
        app_button(B_SEE)->on = seeing;
        app_button(B_GO)->off = !f_name[0] || !f_pass[0];
        draw_sign();
        static struct app_button all[40];
        int n = app_nbuttons;
        memcpy(all, app_buttons, sizeof all);
        memcpy(app_buttons, all + n - sheet, sizeof all[0] * (size_t)sheet);
        app_nbuttons = sheet;
        app_down -= n - sheet;
        app_draw_buttons();
        app_down += n - sheet;
        memcpy(app_buttons, all, sizeof all);
        app_nbuttons = n;
    } else {
        app_draw_buttons();
    }
}

/* ---- doing things ---- */
static void to_utf8(const char *s, char *out, int cap)          /* what was typed */
{
    int n = macroman_to_utf8((const uint8_t *)s, (int)strlen(s), out, cap - 1);
    out[MIN(MAX(n, 0), cap - 1)] = 0;
}
static void open_tab(int t)
{
    tab = t;
    active = t == TAB_SEARCH ? &search : t == TAB_SHELF ? &user_field : t == TAB_WORDS ? &say_field : NULL;
    if (t == TAB_WORDS)
        news = false;
    app_dirty = true;
}
static void begin_sign(void)
{
    signing = true;
    seeing = false;
    ksnprintf(f_name, sizeof f_name, "%s", prefs.name);
    ksnprintf(f_pass, sizeof f_pass, "%s", prefs.pass);
    name_field.caret = (int)strlen(f_name);
    pass_field.caret = (int)strlen(f_pass);
    active = f_name[0] ? &pass_field : &name_field;
    app_dirty = true;
}
static void end_sign(void)
{
    signing = false;
    memset(f_pass, 0, sizeof f_pass);
    open_tab(tab);
}
static void sign_in(void)
{
    if (!f_name[0] || !f_pass[0])
        return;
    memcpy(prefs.name, f_name, sizeof f_name);
    memcpy(prefs.pass, f_pass, sizeof f_pass);
    save_prefs();
    so_begin(prefs.name, prefs.pass);
    end_sign();
}
static void make_pass(void)                     /* sixteen letters that nobody would guess */
{
    static const char set[] = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    struct { uint32_t t[4]; Point p; uint8_t old[20]; } seed;
    uint8_t h[20];
    memset(&seed, 0, sizeof seed);
    for (int i = 0; i < 16; i++) {              /* the instant of the click, to the tick of the finest clock, and all that went before */
        uint64_t fine;
        __asm__ volatile("mrs %0, cntvct_el0" : "=r"(fine));
        seed.t[0] = (uint32_t)fine;
        seed.t[1] ^= so_random();
        seed.t[2] += TickCount();
        GetMouse(&seed.p);
        NFSHA1(&seed, sizeof seed, h);
        memcpy(seed.old, h, 20);
        f_pass[i] = set[(h[0] << 8 | h[1]) % (sizeof set - 1)];
    }
    f_pass[16] = 0;
    pass_field.caret = 16;
    seeing = true;
    say("Write it down somewhere too: nobody can send it to you again.");
}
static void start_search(void)
{
    char q[400];
    if (so_state != SO_ON) {
        say("Sign in first.");
        return;
    }
    to_utf8(f_words, q, sizeof q);
    if (so_search(q, NULL)) {
        hits.cur = -1;
        hits.top = 0;
        hits.stale = true;
    }
}
static const char *cur_who(void)                /* whose the chosen thing is, or NULL */
{
    struct view *v = view();
    if (tab == TAB_GETS)
        return gcur >= 0 && gets[gcur].state ? gets[gcur].user : NULL;
    if (tab == TAB_WORDS)
        return talk_to[0] ? talk_to : NULL;
    if (tab == TAB_SHARE || v->cur < 0 || v->cur >= v->l->n)
        return NULL;
    return tab == TAB_SHELF ? so_shelf_of : said(v->l, v->l->f[v->cur].who);
}
static void fetch(bool folder)
{
    struct view *v = view();
    const char *who = cur_who(), *why = "";
    if (!who || (tab != TAB_SEARCH && tab != TAB_SHELF))
        return;
    const struct found *f = &v->l->f[v->cur];
    const char *path = said(v->l, f->name);
    if (folder) {
        if (tab == TAB_SHELF) {                 /* it is all known already */
            int n = dir_len(path), took = 0;
            for (int i = 0; i < v->l->n; i++) {
                const char *p = said(v->l, v->l->f[i].name);
                if (v->l->f[i].kind != KIND_PROGRAM && dir_len(p) == n && same_bytes_n(p, path, n))
                    took += so_fetch(who, p, v->l->f[i].size, &why) >= 0;
            }
            say(took ? "The folder is on the list of downloads." : why);
        } else {
            say(so_fetch_folder(who, path) ? "They are being asked what is in it; it will all be on the list of downloads." : "They can't be asked just now.");
        }
        return;
    }
    if (f->kind == KIND_PROGRAM) {
        SysBeep(1);
        say("That is a program for another machine, and strangers' programs are best left alone.");
        return;
    }
    say(so_fetch(who, path, f->size, &why) >= 0 ? "It is on the list of downloads." : why);
}
static void see_theirs(const char *who)
{
    if (!who)
        return;
    ksnprintf(f_user, sizeof f_user, "%s", who);
    user_field.caret = (int)strlen(f_user);
    f_filter[0] = 0;
    filter.caret = 0;
    shelf.cur = -1;
    shelf.top = 0;
    shelf.stale = true;
    if (!so_browse(f_user))
        say("They can't be asked just now.");
    open_tab(TAB_SHELF);
}
static void speak_to(const char *who)
{
    if (!who)
        return;
    ksnprintf(talk_to, sizeof talk_to, "%s", who);
    open_tab(TAB_WORDS);
}
static void hush(const char *who)
{
    if (!who)
        return;
    so_hush(who);
    save_prefs();
    say("They aren't heard any more, and can't fetch anything of yours.");
}
static void reveal(const char *path)            /* the folder it is in */
{
    char p[400];
    FSSpec spec;
    ksnprintf(p, sizeof p, "%s", path);
    int n = (int)strlen(p);
    while (n > 1 && p[n - 1] != '/')
        n--;
    p[n - 1] = 0;
    if (NFPathToSpec(p, &spec) == noErr)
        NFOpenInFinder(&spec);
}
static void clear_done(void)
{
    for (int i = 0; i < SO_GETS; i++)
        if (gets[i].state == G_DONE)
            so_get_remove(i);
    gcur = -1;
}
static void button(int id)
{
    switch (id) {
    case B_SIGN:
        if (so_wanted)
            so_stop("");
        else
            begin_sign();
        break;
    case B_GO: sign_in(); break;
    case B_CANCEL: end_sign(); break;
    case B_KEEP: prefs.keep = !prefs.keep; break;
    case B_SEE: seeing = !seeing; break;
    case B_MAKE: make_pass(); break;
    case B_SEARCH: start_search(); break;
    case B_MUSIC: prefs.music = !prefs.music; hits.stale = true; break;
    case B_GOOD: prefs.quality = prefs.quality == 1 ? 0 : 1; hits.stale = true; break;
    case B_BEST: prefs.quality = prefs.quality == 2 ? 0 : 2; hits.stale = true; break;
    case B_FETCH: fetch(false); break;
    case B_FOLDER: fetch(true); break;
    case B_THEIRS: see_theirs(cur_who()); break;
    case B_BROWSE: { char who[SO_NAME]; memcpy(who, f_user, SO_NAME); see_theirs(who); break; }
    case B_PAUSE:
        if (gcur >= 0)
            (gets[gcur].state == G_PAUSED || gets[gcur].state == G_FAILED ? so_get_resume : so_get_pause)(gcur);
        break;
    case B_REMOVE:
        if (gcur >= 0) {
            so_get_remove(gcur);
            gcur = -1;
        }
        break;
    case B_REVEAL:
        if (gcur >= 0 && gets[gcur].state)
            reveal(gets[gcur].local);
        break;
    case B_CLEAR: clear_done(); break;
    case B_SHARE: prefs.share = !prefs.share; share_all(); save_prefs(); break;
    case B_SHAREMUSIC: prefs.sharemusic = !prefs.sharemusic; share_all(); save_prefs(); break;
    case B_LOOK: share_all(); break;
    case B_OPENSHARE: reveal(SHAREDIR "/x"); break;
    case B_HUSH: hush(cur_who()); talk_to[0] = 0; break;
    case B_SEND: {
        char t[800];
        to_utf8(f_say, t, sizeof t);
        if (talk_to[0] && so_tell(talk_to, t)) {
            f_say[0] = 0;
            say_field.caret = 0;
        }
        break;
    }
    default:
        if (id >= B_TAB && id < B_TAB + TABS)
            open_tab(id - B_TAB);
    }
    app_dirty = true;
}
static bool in(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    app_dirty = true;
    if (signing) {
        if (in(x, y, SX + 100, SY + 46, 240, 24))
            active = &name_field;
        else if (in(x, y, SX + 100, SY + 80, 240, 24))
            active = &pass_field;
        return;
    }
    if (tab == TAB_SHELF && in(x, y, 36, TOP + 11, 236, 24))
        active = &user_field;
    else if (tab == TAB_SHELF && in(x, y, 50, TOP + 45, 222, 22))
        active = &filter;
    if (tab == TAB_SEARCH || tab == TAB_SHELF) {
        struct view *v = view();
        struct col c[7];
        columns(c);
        if (y >= VIEW_Y && y < VIEW_Y + 20) {
            for (int i = 6; i >= 0; i--)
                if (x >= c[i].x - 4 && c[i].w > 0) {
                    v->down = v->sort == i && !v->down;
                    v->sort = i;
                    v->stale = true;
                    break;
                }
        } else if (y >= VIEW_Y + 21 && y < VIEW_Y + 21 + ROWS * LINE) {
            int r = v->top + (y - VIEW_Y - 21) / LINE;
            if (x > W - 26 && v->n > ROWS)
                v->top += y > VIEW_Y + ROWS * LINE / 2 ? ROWS - 1 : 1 - ROWS;
            else if (r < v->n) {
                v->cur = v->at[r];
                if (clicks == 2)
                    fetch(false);
            }
        }
    } else if (tab == TAB_GETS && y > TOP + 8 && y < TOP + 9 + GROWS * GROW) {
        int i = get_row(gtop + (y - TOP - 9) / GROW);
        if (x > W - 26 && get_count() > GROWS)
            gtop += y > TOP + GROWS * GROW / 2 ? GROWS - 1 : 1 - GROWS;
        else if (i >= 0) {
            gcur = i;
            if (clicks == 2 && gets[i].state == G_DONE)
                reveal(gets[i].local);
        }
    } else if (tab == TAB_WORDS && in(x, y, 12, TOP + 9, 170, TALK_H)) {
        int i = (y - TOP - 10) / LINE;
        if (i >= 0 && i < npeople)
            memmove(talk_to, people[i], SO_NAME);
    }
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (signing) {
        if (ch == 13 || ch == 3)
            sign_in();
        else if (ch == 27)
            end_sign();
        else if (ch == 9)
            active = active == &name_field ? &pass_field : &name_field;
        else if (active)
            app_field_key(active, ch);
        app_dirty = true;
        return;
    }
    struct view *v = view();
    if (ch == 13 || ch == 3) {
        if (tab == TAB_SEARCH)
            start_search();
        else if (tab == TAB_SHELF && active == &user_field)
            button(B_BROWSE);
        else if (tab == TAB_WORDS)
            button(B_SEND);
    } else if ((ch == 30 || ch == 31) && (tab == TAB_SEARCH || tab == TAB_SHELF) && v->n) {
        int r = -1;
        for (int i = 0; i < v->n; i++)
            if (v->at[i] == v->cur)
                r = i;
        r = MAX(MIN(r + (ch == 31 ? 1 : -1), v->n - 1), 0);
        v->cur = v->at[r];
        v->top = MAX(MIN(v->top, r), r - ROWS + 1);
    } else if ((ch == 30 || ch == 31) && tab == TAB_GETS) {
        for (int n = 0; n < get_count(); n++)
            if (get_row(n) == gcur || gcur < 0) {
                int to = gcur < 0 ? 0 : MAX(n + (ch == 31 ? 1 : -1), 0);
                if (get_row(to) >= 0) {
                    gcur = get_row(to);
                    gtop = MAX(MIN(gtop, to), to - GROWS + 1);
                }
                break;
            }
    } else if (ch == 11 || ch == 12) {
        int d = ch == 12 ? 1 : -1;
        if (tab == TAB_GETS)
            gtop += d * (GROWS - 1);
        else
            v->top += d * (ROWS - 1);
    } else if (ch == 9 && tab == TAB_SHELF) {
        active = active == &user_field ? &filter : &user_field;
    } else if (active && app_field_key(active, ch) && active == &filter) {
        shelf.stale = true;
    }
    app_dirty = true;
}
static void paste(void)
{
    uint32_t off;
    Handle h = NewHandle(0);
    int n = h && active ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    for (int i = 0; i < n && i < 400; i++) {
        uint8_t c = ((const uint8_t *)G(rd32(h)))[i];
        app_field_key(active, c < 32 ? ' ' : c);
    }
    if (h)
        DisposeHandle(h);
    shelf.stale |= active == &filter;
}
static void menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), s = GetMenuHandle(M_SHOW), t = GetMenuHandle(M_ITEM), l = GetMenuHandle(M_LIMITS);
    struct view *v = view();
    bool some = !signing && (tab == TAB_SEARCH || tab == TAB_SHELF) && v->cur >= 0 && v->cur < v->l->n, got = !signing && tab == TAB_GETS && gcur >= 0 && gets[gcur].state, who = !signing && cur_who();
    (so_wanted || signing ? DisableItem : EnableItem)(f, I_SIGN);
    (so_wanted ? EnableItem : DisableItem)(f, I_OUT);
    (active ? EnableItem : DisableItem)(e, I_PASTE);
    for (int i = 0; i < TABS; i++)
        CheckItem(s, (int16_t)(i + 1), tab == i);
    (some ? EnableItem : DisableItem)(t, I_FETCH);
    (some ? EnableItem : DisableItem)(t, I_FOLDER);
    for (int i = 0; i < 3; i++)
        (who ? EnableItem : DisableItem)(t, (int16_t)(i ? I_WORDS + i - 1 : I_THEIRS));
    for (int i = I_PAUSE; i <= I_FIND; i++)
        (got ? EnableItem : DisableItem)(t, (int16_t)i);
    for (int i = 0; i < 6; i++) {
        CheckItem(l, (int16_t)(I_DOWN + i), so_down_limit == down_limits[i] * 1000);
        CheckItem(l, (int16_t)(I_UP + i), so_up_limit == up_limits[i] * 1000);
    }
    CheckItem(l, I_EARS, !prefs.deaf);
}
static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == I_QUIT)
            app_quit = true;
        else if ((item == I_SIGN) != so_wanted)
            button(B_SIGN);
    } else if (menu == M_EDIT && item == I_PASTE) {
        paste();
    } else if (menu == M_SHOW && !signing) {
        open_tab(item - 1);
    } else if (menu == M_ITEM && !signing) {
        if (item == I_FETCH || item == I_FOLDER)
            fetch(item == I_FOLDER);
        else if (item == I_THEIRS)
            see_theirs(cur_who());
        else if (item == I_WORDS)
            speak_to(cur_who());
        else if (item == I_HUSH)
            hush(cur_who());
        else if (tab == TAB_GETS && item <= I_FIND)
            button(item == I_PAUSE ? B_PAUSE : item == I_REMOVE ? B_REMOVE : B_REVEAL);
        else if (item == I_CLEAR)
            clear_done();
    } else if (menu == M_LIMITS) {
        if (item >= I_DOWN && item < I_DOWN + 6)
            so_down_limit = down_limits[item - I_DOWN] * 1000;
        else if (item >= I_UP && item < I_UP + 6)
            so_up_limit = up_limits[item - I_UP] * 1000;
        else if (item == I_EARS) {
            prefs.deaf = !prefs.deaf;
            so_ears(!prefs.deaf);
        }
        save_prefs();
    }
    app_dirty = true;
}
static void so_note(int what, int which)
{
    app_dirty = true;
    if (what == N_GET || what == N_DONE)
        dirty = true;
    if (what == N_DONE) {
        static char s[200];
        ksnprintf(s, sizeof s, gets[which].odd ? "\"%s\" is here, but it isn't what its name says." : "\"%s\" is here, in Downloads/Soulseek.", leaf(gets[which].path));
        say(s);
        app_sound(300);
    } else if (what == N_TROUBLE) {
        say(so_why);
    } else if (what == N_STATE && so_state == SO_OFF && so_why[0]) {
        if (!signing)
            begin_sign();
    } else if (what == N_WORD && !so_words_kept[which].ours) {
        if (!talk_to[0])
            memcpy(talk_to, so_words_kept[which].who, SO_NAME);
        news = tab != TAB_WORDS;
        app_sound(301);
    } else if (what == N_SHELF) {
        shelf.stale = true;
    }
}
#ifdef FLIPSIDE_PRETEND                 /* tests/pretend/soul.h: things to look at, for a machine with no network */
#include "tests/pretend/soul.h"
#endif
static void tick(void)
{
    static uint32_t drawn;
    uint32_t now = TickCount();
    if (now - drawn >= 30) {
        NetInfo ni;
        NetGetInfo(&ni);
        drawn = now;
        app_dirty = true;
        online = ni.ready;
    }
#ifdef FLIPSIDE_PRETEND
    pretend();
#else
    so_step();
#endif
    if (now - saved_at > (dirty ? 5 : 60) * SEC) {      /* how far each has come is worth keeping too */
        bool moving = dirty;
        for (int i = 0; i < SO_GETS; i++)
            moving |= gets[i].state == G_MOVE;
        saved_at = now;
        if (moving)
            save_list();
    }
}
static bool closing(void)
{
    so_stop("");
    save_list();
    save_prefs();
    so_end();
    memset(&prefs, 0, sizeof prefs);
    return true;
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (tab == TAB_GETS)
        gtop += n;
    else
        view()->top = MAX(view()->top + n * 3, 0);
    app_dirty = true;
}
static void start(void)
{
    FSSpec spec;
    int32_t dir;
    if (NFPathToSpec("/boot/Downloads", &spec) == fnfErr)
        FSpDirCreate(&spec, smSystemScript, &dir);
    so_now = saved_at = TickCount();
    for (int i = 0; i < SO_GETS; i++)
        gets[i].store = -1;
    for (int i = 0; i < SO_GIVES; i++)
        gives[i].store = -1;
    for (int i = 0; i < SO_CONNS; i++)
        conns[i].tcp = -1;
    load();
    dirty = false;
    so_ears(!prefs.deaf);
    share_all();
#ifndef FLIPSIDE_PRETEND
    if (prefs.name[0] && prefs.pass[0])
        so_begin(prefs.name, prefs.pass);
    else
#endif
        begin_sign();
}
int main(void)
{
    static struct app a = { .name = "Flipside", .creator = FOUR_CC('N', 'f', 'F', 's'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 780, .minh = 500, .period = 1, .background = true, .start = start,
        .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .button = button, .wheel = wheel };
    return app_run(&a);
}
