/*
 * Over the Fence - the Ninefolds next door, a native Ninefold program (2.0;
 * original code, pictures, words and sounds; docs/FENCE.md). link.h is the
 * line between two computers, street.h the people; this is the window.
 */
#include "apps/common/app.h"
#include "apps/common/when.h"
#include "apps/common/together.h"
#include "apps/fence/street.h"

enum { M_FILE = 129, M_EDIT, M_NB, M_STREET };
enum { I_HAND = 1, I_SHOW = 2, I_QUIT = 4 };
enum { I_CUT = 3, I_COPY, I_PASTE };
enum { I_KNOCK = 1, I_G0 = 3, I_FORGET = 8 };
enum { I_SEEN = 1, I_START, I_BELL };
enum { W = 800, H = 570, SKY = 206, SIDE = 196, TX = 14, TW = W - SIDE - 28, TY = SKY + 12, FIELD = H - 42, LOT = 112, LOTS = 6, MINE_W = 128 };
enum { S_KNOCK = 201, S_TALK, S_HOME, S_SENT, S_TAKEN };
enum { BT_HAND = 1, BT_KNOCK, BT_YES, BT_NO, BT_TAKE, BT_LEAVE, BT_STOP_OUT, BT_STOP_IN, BT_PLAY, BT_NOT_NOW, BT_CANCEL_GAME, BT_SHOW, BT_LEFT, BT_RIGHT, BT_SEND, BT_G0 = 30 };
#define MAGIC 0x4f746631u
#define DROP "/boot/Downloads/Over the Fence"

static struct {
    uint32_t magic;
    uint8_t secret[32];
    uint8_t hidden, quiet, pad[2];
    int32_t n;
    struct kept_nb nb[ST_KEPT];
} prefs;
struct kept_talk { uint8_t key[32]; int32_t n; struct line line[ST_LINES]; };
static struct { uint32_t magic; int32_t n; struct kept_talk t[ST_KEPT]; } *talks;

static const struct { const char *name, *shorter; } game[] = { { "New Balls Please", "Tennis" }, { "Square Go", "Square Go" }, { "Skirting Board Grand Prix", "Racing" }, { "Chess", "Chess" } };
enum { GAMES = ARRAY_SIZE(game) };

static int sel = -1, first_lot;         /* whose house is chosen */
static char typed[ST_TEXT];
static struct app_field field = { typed, sizeof typed, 0 };
static uint32_t save_at, typing_at, minute, shown_at;
static int lot[ST_NBS], nlots, scroll;
static bool was_front = true, up;
static char told[64];                   /* news of the chosen one that isn't talk */
static int told_of = -1;
static uint32_t told_at;

static bool in_front(void) { return app_win == FrontWindow(); }
static struct nb *chosen(void) { return sel >= 0 && nbs[sel].used ? &nbs[sel] : NULL; }
static bool wants(const struct nb *b) { return b->knock || b->in.state == H_OFFERED || b->play_theirs || b->unread; }

/* ---- what is kept ---- */
static void keep(void)
{
    prefs.magic = MAGIC, prefs.hidden = st_hidden, prefs.quiet = app_mute, prefs.n = 0;
    for (int i = 0; i < ST_NBS; i++)
        if (nbs[i].used && nbs[i].known && prefs.n < ST_KEPT)
            prefs.nb[prefs.n++] = nbs[i].k;
    app_save("Over the Fence", &prefs, sizeof prefs);
    st_changed = false;
}
static void keep_talk(void)
{
    talks->magic = MAGIC, talks->n = 0;
    for (int i = 0; i < ST_NBS; i++)
        if (nbs[i].used && nbs[i].known && talks->n < ST_KEPT) {
            struct kept_talk *t = &talks->t[talks->n++];
            memcpy(t->key, nbs[i].k.key, 32), t->n = nbs[i].nline, memcpy(t->line, nbs[i].line, sizeof t->line);
        }
    app_save("Over the Fence Talk", talks, (int32_t)(sizeof *talks - (size_t)(ST_KEPT - talks->n) * sizeof talks->t[0]));
    st_said = false;
}
static void load(void)
{
    bool old = app_load("Over the Fence", &prefs, sizeof prefs) == (int32_t)sizeof prefs && prefs.magic == MAGIC && prefs.n >= 0 && prefs.n <= ST_KEPT;
    talks = G(NewPtrClear(sizeof *talks));
    if (!old) {
        memset(&prefs, 0, sizeof prefs);
        if (!NFRandomBytes(prefs.secret, 32))
            return;
    }
    memcpy(lk_secret, prefs.secret, 32);
    up = x25519(lk_me, lk_secret, NULL);
    st_hidden = prefs.hidden, app_mute = prefs.quiet;
    for (int i = 0; i < prefs.n; i++) {
        prefs.nb[i].name[31] = 0;
        struct nb *b = st_add(prefs.nb[i].key, prefs.nb[i].name);
        b->known = true, b->k = prefs.nb[i];
    }
    int32_t n = app_load("Over the Fence Talk", talks, sizeof *talks);
    for (int i = 0; n > 8 && talks->magic == MAGIC && i < talks->n && i < ST_KEPT && 8 + (i + 1) * (int32_t)sizeof talks->t[0] <= n; i++) {
        struct nb *b = st_find(talks->t[i].key);
        if (!b || talks->t[i].n < 0 || talks->t[i].n > ST_LINES)
            continue;
        memcpy(b->line, talks->t[i].line, sizeof b->line), b->nline = talks->t[i].n;
        for (int k = 0; k < ST_LINES; k++)
            b->line[k].text[ST_TEXT - 1] = 0;
    }
    if (!old)
        keep();
}

/* ---- what street.h asks for ---- */
static void st_news(int n, int what)
{
    struct nb *b = &nbs[n];
    char t[100];
    const char *say = NULL;
    app_dirty = true;
    switch (what) {
    case NEWS_HOME: app_sound(S_HOME); break;
    case NEWS_TALK: app_sound(S_TALK), say = b->nline ? b->line[b->nline - 1].text : ""; break;
    case NEWS_KNOCK: app_sound(S_KNOCK), say = b->knock == K_THEY_ASK ? "would like to be neighbours" : "is at the fence: look at the words"; break;
    case NEWS_FRIEND: app_sound(S_HOME), say = "You are neighbours now"; break;
    case NEWS_OFFER: ksnprintf(t, sizeof t, "has something for you: %s", b->in.name), app_sound(S_KNOCK), say = t; break;
    case NEWS_FILE: ksnprintf(t, sizeof t, "handed you %s", b->in.last.name[0] ? b->in.name : "it"), app_sound(S_TAKEN), say = "What they handed you is all here"; break;
    case NEWS_FILE_BAD: app_sound(S_SENT), say = "Something didn't get over the fence"; break;
    case NEWS_PLAY: ksnprintf(t, sizeof t, "fancies a game: %s", game[MIN(MAX(b->play_theirs - 1, 0), GAMES - 1)].name), app_sound(S_KNOCK), say = t; break;
    case NEWS_PLAYNO: app_sound(S_SENT), say = "Not just now, thank you"; break;
    case NEWS_REFUSED: say = "isn't answering just now"; break;
    }
    if (say && what != NEWS_TALK && what != NEWS_KNOCK && what != NEWS_OFFER && what != NEWS_PLAY)
        ksnprintf(told, sizeof told, "%s", what == NEWS_REFUSED ? "Nobody answered" : say), told_of = n, told_at = TickCount();
    if (say && !in_front())
        NFTell(b->k.name, say);
    if (in_front() && sel < 0 && (b->knock || what == NEWS_TALK))
        sel = n;
    if (in_front() && sel == n && what == NEWS_TALK)
        b->unread = 0;
}
static bool game_spec(int g, FSSpec *s)
{
    char path[96];
    FInfo f;
    ksnprintf(path, sizeof path, "/boot/Applications/%s", game[g].name);
    return !NFPathToSpec(path, s) && !FSpGetFInfo(s, &f);
}
static void st_open_game(int g, const struct tw_note *note)
{
    FSSpec s;
    if (g < 0 || g >= GAMES || !game_spec(g, &s) || !NFLeaveFor(game[g].name, note, sizeof *note))
        return;
    NFOpenInFinder(&s);
}
static bool st_fits(uint32_t size)
{
    NFTodayInfo i;
    NFToday(&i, sizeof i);
    return (uint32_t)i.freeMB > 20 + (size >> 20);
}
static bool st_coming(const char *name, struct handed *h)
{
    FSSpec s;
    int32_t dir;
    FInfo f;
    char clean[48], path[200];
    if (NFPathToSpec("/boot/Downloads", &s) == fnfErr)
        FSpDirCreate(&s, smSystemScript, &dir);
    if (NFPathToSpec(DROP, &s) == fnfErr)
        FSpDirCreate(&s, smSystemScript, &dir);
    /* a name can't say where it goes, or hide */
    int n = 0;
    for (const char *p = name; *p && n < 40; p++)
        if ((uint8_t)*p >= 32 && *p != '/' && *p != ':' && *p != '\\' && !(*p == '.' && !n) && !(*p == ' ' && !n))
            clean[n++] = *p;
    while (n && (clean[n - 1] == ' ' || clean[n - 1] == '.'))
        n--;
    if (!n)
        memcpy(clean, "Something", 9), n = 9;
    clean[n] = 0;
    for (int k = 1; k < 200; k++) {
        /* "Song.mp3", "Song 2.mp3" */
        int dot = n;
        while (dot && clean[dot] != '.')
            dot--;
        if (!dot || n - dot > 6)
            dot = n;
        char c = clean[dot];
        clean[dot] = 0;
        if (k == 1)
            ksnprintf(path, sizeof path, DROP "/%s%c%s", clean, c ? c : ' ', c ? clean + dot + 1 : "");
        else
            ksnprintf(path, sizeof path, DROP "/%s %d%c%s", clean, k, c ? c : ' ', c ? clean + dot + 1 : "");
        clean[dot] = c;
        int e = (int)strlen(path);
        if (path[e - 1] == ' ')
            path[e - 1] = 0;
        OSErr err = NFPathToSpec(path, &h->last);
        if (!err && !FSpGetFInfo(&h->last, &f))
            continue;
        if (err && err != fnfErr)
            return false;
        ksnprintf(path, sizeof path, DROP "/Coming over %u", h->id & 0xffffff);
        err = NFPathToSpec(path, &h->spec);
        if (!err)
            FSpDelete(&h->spec);
        return (!err || err == fnfErr) && !FSpCreate(&h->spec, FOUR_CC('N', 'f', 'O', 'F'), FOUR_CC('p', 'a', 'r', 't'), smSystemScript);
    }
    return false;
}

/* ---- the street ---- */
static int hour(void) { struct when w = when_of(NFClockNow()); return w.hour * 60 + w.minute; }
static int dark(void)                   /* of 256 */
{
    int m = hour();
    return m < 360 ? 256 : m < 480 ? 256 - (m - 360) * 256 / 120 : m < 1080 ? 0 : m < 1230 ? (m - 1080) * 256 / 150 : 256;
}
static void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_pt(x0 * 16, y0 * 16), cv_pt(x1 * 16, y1 * 16), cv_pt(x2 * 16, y2 * 16);
    cv_close();
    cv_fill(a, b);
}
static void window_at(int x, int y, int w, int h, bool lit, int d)
{
    uint32_t glass = lit ? cv_mix(0xffe9a8, 0xffcf62, d) : cv_mix(0x9fb6cc, 0x2b3050, d);
    if (lit && d > 60) {                /* its light on the wall */
        cv_begin(), cv_ellipse((x + w / 2) * 16, (y + h / 2) * 16, w * 15, h * 15), cv_fill_at(0xffd980, 0xffd980, d / 5, 0, 0);
    }
    cv_box(x - 2, y - 2, w + 4, h + 4, 2, 0xffffff, 0xe6e6ee);
    cv_rect(x, y, w, h, glass);
    cv_rect(x + w / 2 - 1, y, 2, h, 0xf4f4f8), cv_rect(x, y + h / 2 - 1, w, 2, 0xf4f4f8);
    if (lit)
        cv_rect(x, y, 3, h, cv_mix(0xe8788a, 0xb04a68, d)), cv_rect(x + w - 3, y, 3, h, cv_mix(0xe8788a, 0xb04a68, d));
}
/* (x is its middle) the same house for the same person on everybody's screen */
static void house(const uint8_t *key, int x, int ground, bool home, bool faint, int d)
{
    static const uint32_t walls[10] = { 0xf3c9a8, 0xbcd9ee, 0xf6e3a1, 0xcfe3bd, 0xe8bccb, 0xd9cdee, 0xf1f0e6, 0xbfe2dc, 0xefb59a, 0xd8d3c6 };
    static const uint32_t roofs[6] = { 0xa84b3c, 0x5b6678, 0x7a4f6b, 0x4f7466, 0x8a5a36, 0x46588c };
    static const uint32_t doors[6] = { 0x2f6f4f, 0xb03040, 0x2e5fa8, 0xe0a030, 0x6a4a9a, 0x30343c };
    uint32_t wall = walls[key[0] % 10], roof = roofs[key[1] % 6], door = doors[key[2] % 6], night = 0x1c2148;
    int tall = key[3] % 3, w = 74 + key[4] % 3 * 6, h = 62 + tall * 9, l = x - w / 2, t = ground - h, n = d * 5 / 8;
    if (faint)
        wall = cv_mix(wall, 0xd6dae4, 150), roof = cv_mix(roof, 0xb4bac8, 150), door = cv_mix(door, 0xb4bac8, 130);
    cv_begin(), cv_ellipse(x * 16, ground * 16, (w / 2 + 10) * 16, 5 * 16), cv_fill_at(0x102010, 0x102010, 50, 0, 0);
    cv_rect(x + w / 4 - 2, t - 30, 11, 26, cv_mix(cv_mix(roof, 0x402020, 70), night, n));       /* the chimney */
    cv_rect(x + w / 4 - 4, t - 32, 15, 4, cv_mix(cv_mix(roof, 0xffffff, 60), night, n));
    cv_box(l, t, w, h, 2, cv_mix(cv_mix(wall, 0xffffff, 70), night, n), cv_mix(cv_mix(wall, 0x604030, 34), night, n));
    if (key[5] % 3) {
        tri(l - 7, t + 2, x, t - 32, l + w + 7, t + 2, cv_mix(cv_mix(roof, 0xffffff, 54), night, n), cv_mix(roof, night, n));
    } else {
        cv_begin(), cv_pt((l - 7) * 16, (t + 2) * 16), cv_pt((l + 9) * 16, (t - 27) * 16), cv_pt((l + w - 9) * 16, (t - 27) * 16), cv_pt((l + w + 7) * 16, (t + 2) * 16), cv_close();
        cv_fill(cv_mix(cv_mix(roof, 0xffffff, 54), night, n), cv_mix(roof, night, n));
    }
    cv_rect(l - 7, t + 1, w + 14, 3, cv_mix(0xffffff, night, n));
    window_at(l + 9, t + 13, 18, 18, home, d), window_at(l + w - 27, t + 13, 18, 18, home && key[6] & 1, d);
    int dx = key[7] & 1 ? l + 14 : l + w - 32;
    cv_box(dx - 2, ground - 33, 22, 33, 3, cv_mix(0xffffff, night, n), cv_mix(0xe0e0e8, night, n));
    cv_box(dx, ground - 31, 18, 31, 2, cv_mix(cv_mix(door, 0xffffff, 60), night, n), cv_mix(door, night, n));
    cv_disc(dx + 14, ground - 15, 1, 0xf0d070, 0xd0a030);
    if (tall) {
        int wx = key[7] & 1 ? l + w - 30 : l + 10;
        window_at(wx, ground - 27, 20, 16, home, d);
    }
    if (home)                           /* smoke */
        for (int i = 0; i < 4; i++) {
            int age = (int)((TickCount() / 2 + (uint32_t)i * 46 + key[8]) % 184), sx = x + w / 4 + 3 + cv_sin(age * 2 + key[9]) * (3 + age / 20) / 4096 + age / 9, sy = t - 34 - age * 44 / 184;
            cv_begin(), cv_ellipse(sx * 16, sy * 16, (3 + age / 20) * 16, (3 + age / 24) * 16), cv_fill_at(0xffffff, 0xe8ecf4, MAX(0, 150 - age * 150 / 184) * (d > 128 ? 1 : 2) / 2, 0, 0);
        }
}
static void sign(int x, int y, const char *name, bool on, bool home, int d)     /* on two posts, over the pavement */
{
    char t[40];
    ksnprintf(t, sizeof t, "%s", name);
    cv_font(kFontSans, 12, bold);
    for (int n = (int)strlen(t); n > 2 && cv_width(t) > LOT - 24; n--)
        t[n - 1] = 0, t[n - 2] = (char)0xc9;
    int w = cv_width(t) + 18;
    cv_box(x - w / 2, y, w, 19, 9, on ? 0x6c5be0 : cv_mix(0xffffff, 0x3c4270, d * 3 / 4), on ? 0x4a3cb4 : cv_mix(0xe9ecf6, 0x2c3158, d * 3 / 4));
    cv_text(x - w / 2 + 9, y + 14, t, on ? 0xffffff : home ? cv_mix(0x20223a, 0xf4f4ff, d > 120 ? 256 : 0) : cv_mix(0x6a7088, 0xa6acd0, d > 120 ? 256 : 0));
}
static void fence(int x0, int x1, int ground, int d)
{
    uint32_t a = cv_mix(0xffffff, 0x6a74a8, d * 5 / 8), b = cv_mix(0xd8dce8, 0x4a5284, d * 5 / 8);
    cv_rect(x0, ground - 19, x1 - x0, 4, b), cv_rect(x0, ground - 9, x1 - x0, 4, b);
    for (int x = x0 + 3; x < x1 - 7; x += 11) {
        cv_begin(), cv_pt(x * 16, ground * 16), cv_pt(x * 16, (ground - 22) * 16), cv_pt((x * 2 + 7) * 8, (ground - 27) * 16), cv_pt((x + 7) * 16, (ground - 22) * 16), cv_pt((x + 7) * 16, ground * 16), cv_close();
        cv_fill(a, b);
    }
}
static void cat(int x, int y, int d)    /* Edwin, on the fence, from behind; the white spot is on the other side */
{
    uint32_t c = cv_mix(0x23222c, 0x0c0c16, d), e = cv_mix(0x3a3948, 0x20203a, d);
    int a = cv_sin((int)(TickCount() / 3 % 256)) * 5 / 4096;
    cv_stroke(x * 16, (y - 3) * 16, (x + 6 + a) * 16, (y + 12) * 16, 50, c), cv_stroke((x + 6 + a) * 16, (y + 12) * 16, (x + 3 + a * 2) * 16, (y + 20) * 16, 44, c);
    cv_begin(), cv_ellipse(x * 16, (y - 8) * 16, 9 * 16, 11 * 16), cv_fill(e, c);
    tri(x - 7, y - 21, x - 7, y - 33, x, y - 27, e, c), tri(x + 7, y - 21, x + 7, y - 33, x, y - 27, e, c);
    cv_begin(), cv_ellipse(x * 16, (y - 21) * 16, 8 * 16, 7 * 16), cv_fill(e, c);
}
static void count_lots(void)
{
    nlots = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < ST_NBS; i++)
            if (nbs[i].used && nbs[i].known == !pass && (nbs[i].known || st_home(&nbs[i]) || nbs[i].knock))
                lot[nlots++] = i;
    first_lot = MIN(MAX(first_lot, 0), MAX(0, nlots - LOTS + 1));
}
static int lot_x(int k) { return MINE_W + 22 + (k - first_lot) * LOT + LOT / 2; }
static void draw_street(void)
{
    int d = dark(), ground = SKY - 40;
    static const uint32_t day[2] = { 0x6fb3ec, 0xdcf0fb }, dusk[2] = { 0x4b4a94, 0xf6b08c }, night[2] = { 0x0d1238, 0x39407e };
    uint32_t a = d < 128 ? cv_mix(day[0], dusk[0], d * 2) : cv_mix(dusk[0], night[0], (d - 128) * 2), b = d < 128 ? cv_mix(day[1], dusk[1], d * 2) : cv_mix(dusk[1], night[1], (d - 128) * 2);
    for (int y = 0; y < ground; y++)
        cv_rect(0, y, W, 1, cv_mix(a, b, y * 256 / ground));
    if (d > 120) {
        for (int i = 0; i < 46; i++) {
            int x = (i * 197 + 31) % W, y = (i * 71 + 13) % 104, t = (int)(TickCount() / 8 + (uint32_t)i * 37) % 64;
            cv_rect(x, y, 1 + i % 5 / 4, 1 + i % 5 / 4, cv_mix(0xffffff, cv_mix(a, b, y * 256 / ground), t < 8 ? 190 : 256 - (d - 120)));
        }
        cv_disc(W - 76, 40, 17, 0xfffbe6, 0xe8e2c0);
    } else {
        cv_begin(), cv_ellipse((W - 76) * 16, 44 * 16, 40 * 16, 40 * 16), cv_fill_at(0xfff4b8, 0xfff4b8, 70, 0, 0);
        cv_disc(W - 76, 44, 20, 0xfff8c8, 0xffdc6a);
    }
    for (int i = 0; i < 3; i++) {       /* clouds */
        int x = (int)((uint32_t)(i * 331 + 90) + TickCount() / (20 + (uint32_t)i * 7)) % (W + 160) - 80, y = 26 + i * 19;
        cv_begin();
        cv_ellipse(x * 16, y * 16, 34 * 16, 9 * 16), cv_ellipse((x - 12) * 16, (y - 7) * 16, 15 * 16, 10 * 16), cv_ellipse((x + 10) * 16, (y - 5) * 16, 18 * 16, 11 * 16);
        cv_fill_at(0xffffff, 0xeef4fc, 190 - d / 2 - d / 5, 0, 0);
    }
    cv_begin(), cv_ellipse(180 * 16, (ground + 26) * 16, 320 * 16, 78 * 16), cv_fill(cv_mix(0x9fd08a, 0x25305e, d * 7 / 8), cv_mix(0x84bd78, 0x202a54, d * 7 / 8));
    cv_begin(), cv_ellipse(640 * 16, (ground + 40) * 16, 360 * 16, 80 * 16), cv_fill(cv_mix(0x8cc47c, 0x222c58, d * 7 / 8), cv_mix(0x74b26c, 0x1c264e, d * 7 / 8));
    for (int y = ground - 6; y < SKY; y++)
        cv_rect(0, y, W, 1, y < SKY - 12 ? cv_mix(cv_mix(0x8acb6e, 0x5aa550, (y - ground + 6) * 256 / 40), 0x18234a, d * 3 / 4) : cv_mix(cv_mix(0xc9ccd6, 0xa9adba, (y - SKY + 12) * 20), 0x2a3058, d * 3 / 4));
    count_lots();
    for (int k = first_lot; k < nlots && k < first_lot + LOTS; k++) {
        struct nb *n = &nbs[lot[k]];
        int x = lot_x(k);
        if (lot[k] == sel)
            cv_begin(), cv_ellipse(x * 16, ground * 16, 54 * 16, 12 * 16), cv_fill_at(0xffffff, 0xfff6c0, 120, 0, 0);
        house(n->k.key, x, ground, st_home(n), !n->known, d);
        sign(x, ground + 7, n->k.name, lot[k] == sel, st_home(n), d);
        if (wants(n)) {
            int hop = (int)(TickCount() / 3 % 24), y = ground - 112 - (hop < 12 ? hop : 24 - hop) / 3;
            cv_begin(), cv_round((x - 13) * 16, y * 16, 26 * 16, 21 * 16, 8 * 16), cv_close(), cv_pt((x - 5) * 16, (y + 19) * 16), cv_pt((x + 5) * 16, (y + 19) * 16), cv_pt(x * 16, (y + 28) * 16), cv_close(), cv_fill(0xf2566a, 0xd02c48);
            char t[8];
            ksnprintf(t, sizeof t, n->knock ? "?" : n->unread && n->in.state != H_OFFERED && !n->play_theirs ? "%d" : "!", n->unread);
            cv_font(kFontSans, 14, bold), cv_centre(x, y + 16, t, 0xffffff);
        }
    }
    fence(MINE_W + 2, W, ground + 2, d);        /* in front of them, for their gardens' sake */
    for (int k = first_lot; k < nlots && k < first_lot + LOTS; k++)     /* and a gate at each */
        sign(lot_x(k), ground + 7, nbs[lot[k]].k.name, lot[k] == sel, st_home(&nbs[lot[k]]), d);
    house(lk_me, MINE_W / 2, ground + 4, true, false, d);
    sign(MINE_W / 2, ground + 10, st_name[0] ? st_name : "You", false, true, d);
    cat(MINE_W + 15, ground - 23, d);
    if (!nlots) {
        static const char *const none[2] = { "Nobody else is in the street yet.", "Open Over the Fence on another Ninefold on the same network, and its house appears here." };
        cv_box(MINE_W + 60, 48, W - MINE_W - 120, 56, 12, 0xffffff, 0xeef0fa);
        cv_font(kFontSans, 14, bold), cv_centre(MINE_W + W / 2 - MINE_W / 2, 71, up ? none[0] : "This computer can't keep a secret just now, so its door stays shut.", 0x24263c);
        cv_font(kFontSans, 12, normal), cv_centre(MINE_W + W / 2 - MINE_W / 2, 91, none[1], 0x5a6078);
    }
}

/* ---- the talk ---- */
enum { ROW = 17 };
static int wrap(const char *s, int w, int (*out)[2], int cap)      /* where its rows begin, and how long they are */
{
    int n = 0, at = 0;
    while (s[at] && n < cap) {
        int k = 0, sp = -1;
        while (s[at + k] && TextWidth(s + at, 0, (int16_t)(k + 1)) <= w) {
            if (s[at + k] == ' ')
                sp = k;
            k++;
        }
        if (s[at + k] && sp > 0)
            k = sp;
        k = MAX(k, 1);
        out[n][0] = at, out[n++][1] = k;
        at += k;
        while (s[at] == ' ')
            at++;
    }
    return n;
}
static int card_y;                      /* under what waits for an answer */
static void draw_talk(const struct nb *b)
{
    int rows[24][2], y = FIELD - 14 + scroll, top = card_y + 8, used = 0;
    Rect r = { (int16_t)(top - 4), 0, (int16_t)(FIELD - 8), (int16_t)(TX + TW + 6) };
    SetPort(app_canvas.gw);
    ClipRect(&r);
    for (int i = b->nline - 1; i >= 0; i--) {
        const struct line *l = &b->line[i];
        struct when w = when_of(l->when), v = when_of(i ? b->line[i - 1].when : 0);
        bool mine = l->flags & LINE_MINE, newday = w.day != v.day || w.month != v.month;
        char t[60];
        cv_font(kFontSans, 12, normal);
        int h;
        if (l->flags & LINE_NOTE) {
            h = 24;
            if (y - h < FIELD && y > top - 10)
                cv_centre(TX + TW / 2, y - 8, l->text, 0x7a7f98);
        } else {
            int n = wrap(l->text, TW * 62 / 100, rows, 24), wide = 0;
            for (int k = 0; k < n; k++)
                wide = MAX(wide, TextWidth(l->text, (int16_t)rows[k][0], (int16_t)rows[k][1]));
            h = n * ROW + 13;
            int bw = wide + 24, x = mine ? TX + TW - bw : TX, by = y - h;
            if (by < FIELD && y > top - 10) {
                cv_box(x, by, bw, h - 5, 11, mine ? 0x7a69ee : 0xf4f5fb, mine ? 0x5b4bd0 : 0xe2e5f2);
                for (int k = 0; k < n; k++) {
                    ksnprintf(t, sizeof t, "%s", "");
                    char part[ST_TEXT];
                    memcpy(part, l->text + rows[k][0], (size_t)rows[k][1]), part[rows[k][1]] = 0;
                    cv_text(x + 12, by + 17 + k * ROW, part, mine ? 0xffffff : 0x20223a);
                }
                ksnprintf(t, sizeof t, "%d:%02d%s", w.hour, w.minute, !mine ? "" : l->flags & LINE_GOT ? "" : b->ready ? "" : " - waiting");
                cv_font(kFontSans, 10, normal);
                int tw_ = cv_width(t);
                cv_text(mine ? x - tw_ - 7 : x + bw + 7, by + h - 10, t, 0x9296ac);
            }
        }
        y -= h, used += h;
        if (newday) {
            ksnprintf(t, sizeof t, "%s %d %s", when_days[w.weekday], w.day, when_months[w.month]);
            cv_font(kFontSans, 10, bold);
            if (y > top)
                cv_centre(TX + TW / 2, y - 6, t, 0xa2a6bc);
            y -= 20, used += 20;
        }
    }
    scroll = MIN(MAX(scroll, 0), MAX(0, used - (FIELD - 14 - top)));
    if (!b->nline && b->known) {
        cv_font(kFontSans, 12, normal);
        cv_centre(TX + TW / 2, (top + FIELD) / 2, "Say something over the fence. If they're out, it waits for them.", 0x8a8fa8);
    }
    Rect all = { 0, 0, H, W };
    ClipRect(&all);
}
static void size_words(char *t, int cap, uint32_t n)
{
    if (n < 1000)
        ksnprintf(t, (size_t)cap, "%u bytes", n);
    else if (n < 1000000)
        ksnprintf(t, (size_t)cap, "%u KB", (n + 500) / 1000);
    else
        ksnprintf(t, (size_t)cap, "%u.%u MB", n / 1000000, n / 100000 % 10);
}
static void push(int id, int x, int y, int w, const char *label)
{
    app_add_button(id, B_PUSH, x, y, w, 24, label);
}
static void card(const char *head, const char *words, int yes, const char *yes_name, int no, const char *no_name)
{
    cv_box(TX, card_y, TW, 56, 10, 0xffffff, 0xfff4d6), cv_box(TX, card_y + 6, 5, 44, 2, 0xf0a830, 0xe08a18);
    cv_font(kFontSans, 12, bold), cv_text(TX + 16, card_y + 23, head, 0x2c2410);
    cv_font(kFontSans, 12, normal), cv_text(TX + 16, card_y + 42, words, 0x6a5c38);
    int x = TX + TW - 12;
    if (yes)
        x -= 96, push(yes, x, card_y + 16, 96, yes_name);
    if (no)
        x -= 104, push(no, x, card_y + 16, 96, no_name);
    card_y += 64;
}
static void bar(int x, int y, int w, const struct handed *h, const char *what)
{
    char t[60], s[24];
    uint32_t all = h->size[0] + h->size[1];
    size_words(s, sizeof s, all);
    cv_font(kFontSans, 12, normal);
    ksnprintf(t, sizeof t, "%s", h->name);
    for (int n = (int)strlen(t); n > 2 && cv_width(t) > w - 20; n--)
        t[n - 1] = 0, t[n - 2] = (char)0xc9;
    cv_text(x, y + 11, t, 0x24263c);
    cv_box(x, y + 18, w - 22, 10, 5, 0xc8ccdc, 0xdadeea);
    if (h->state == H_GOING && all)
        cv_box(x, y + 18, MAX(10, (int)((uint64_t)h->done * (uint32_t)(w - 22) / all)), 10, 5, 0x8c7cf6, 0x5b4bd0);
    cv_font(kFontSans, 10, normal);
    ksnprintf(t, sizeof t, h->state == H_GOING ? "%s, %s" : "%s, waiting for them", s, what);
    cv_text(x, y + 41, t, 0x767b92);
}
static void draw_side(struct nb *b)
{
    int x = W - SIDE, y = SKY + 14;
    char t[80];
    for (int i = 0; i < SIDE; i++)
        cv_rect(x + i, SKY, 1, H - SKY, i ? 0xeceef7 : 0xcfd3e2);
    x += 16;
    cv_font(kFontSans, 14, bold), cv_text(x, y + 12, b->k.name, 0x20223a);
    bool home = st_home(b);
    cv_disc(x + 4, y + 26, 4, home ? 0x6ede8a : 0xc4c8d6, home ? 0x2ca050 : 0xa4a9bc);
    cv_font(kFontSans, 12, normal);
    cv_text(x + 14, y + 31, !b->known ? "New in the street" : b->ready ? "At home" : home ? "Coming to the fence\xc9" : "Out", 0x5a6078);
    y += 48;
    int w = SIDE - 32;
    if (told_of == st_index(b) && TickCount() - told_at < 600) {
        int rows[3][2], n = wrap(told, w, rows, 3);
        for (int i = 0; i < n; i++) {
            ksnprintf(t, sizeof t, "%s", told + rows[i][0]), t[rows[i][1]] = 0;
            cv_text(x, H - 14 - (n - 1 - i) * 16, t, 0x5b4bd0);
        }
    }
    if (!b->known) {
        if (!b->knock)
            push(BT_KNOCK, x, y, w, "Say Hello\xc9"), app_button(BT_KNOCK)->off = !home || st_kept() >= ST_KEPT;
        cv_font(kFontSans, 12, normal);
        static const char *const how[] = { "Once you're neighbours you", "can talk, hand things over", "and play games together." };
        for (int i = 0; i < 3; i++)
            cv_text(x, y + 50 + i * 16, how[i], 0x767b92);
        return;
    }
    push(BT_HAND, x, y, w, "Hand Something Over\xc9");
    y += 40;
    cv_font(kFontSans, 10, bold), cv_text(x, y + 4, "PLAY TOGETHER", 0x8a8fa8);
    y += 12;
    for (int g = 0; g < GAMES; g++) {
        push(BT_G0 + g, x + (g & 1) * (w / 2 + 2), y + g / 2 * 30, w / 2 - 2, game[g].shorter);
        app_button(BT_G0 + g)->off = !b->ready || !(b->games & st_games & 1u << g) || b->play_mine || b->play_theirs;
    }
    y += 72;
    if (b->play_mine) {
        ksnprintf(t, sizeof t, "Asked about %s", game[b->play_mine - 1].shorter);
        cv_font(kFontSans, 12, normal), cv_text(x, y + 6, t, 0x5a6078);
        y += 20;
    }
    if (b->out.state != H_NONE) {
        bar(x, y, w, &b->out, "going over"), app_add_button(BT_STOP_OUT, B_PUSH, x + w - 18, y + 14, 18, 18, "x");
        y += 54;
    }
    if (b->in.state == H_GOING) {
        bar(x, y, w, &b->in, "coming over"), app_add_button(BT_STOP_IN, B_PUSH, x + w - 18, y + 14, 18, 18, "x");
        y += 54;
    } else if (b->in.last.name[0] && y < H - 60) {
        push(BT_SHOW, x, y, w, "Show What They Gave");
    }
}
static void draw(void)
{
    struct nb *b;
    app_nbuttons = 0;
    draw_street();
    cv_rect(0, SKY, W, H - SKY, 0xfbfbfe);
    if (first_lot)
        push(BT_LEFT, MINE_W + 34, 8, 30, "<");
    if (nlots > first_lot + LOTS - 1)
        push(BT_RIGHT, W - 38, 8, 30, ">");
    b = chosen();
    if (!b) {
        cv_font(kFontSans, 14, bold), cv_centre(W / 2, SKY + 130, nlots ? "Click a house" : "It's quiet out there", 0x3a3e58);
        cv_font(kFontSans, 12, normal);
        cv_centre(W / 2, SKY + 154, "Talk, hand over a file, or play a game together. Everything between two houses is sealed,", 0x767b92);
        cv_centre(W / 2, SKY + 172, "and nothing comes over the fence until you've said yes.", 0x767b92);
        app_draw_buttons();
        return;
    }
    draw_side(b);
    card_y = TY;
    char h[120], t[120], s[24];
    if (b->knock == K_CALLING) {
        ksnprintf(h, sizeof h, "Knocking at %s's door\xc9", b->k.name);
        card(h, "They need to be there to answer.", 0, "", BT_NO, "Never Mind");
    } else if (b->knock) {
        cv_box(TX, card_y, TW, 168, 12, 0xffffff, 0xf0eefe);
        ksnprintf(h, sizeof h, b->knock == K_THEY_ASK ? "%s would like to be neighbours" : "%s is at the fence", b->k.name);
        cv_font(kFontSans, 14, bold), cv_centre(TX + TW / 2, card_y + 28, h, 0x24263c);
        cv_font(kFontSans, 12, normal), cv_centre(TX + TW / 2, card_y + 50, "Ask them: do they see these same three words?", 0x5a6078);
        cv_box(TX + 50, card_y + 62, TW - 100, 42, 10, 0x6c5be0, 0x4a3cb4);
        cv_font(kFontSans, 18, bold), cv_centre(TX + TW / 2, card_y + 89, b->words, 0xffffff);
        if (b->i_said) {
            cv_font(kFontSans, 12, normal), cv_centre(TX + TW / 2, card_y + 138, "Now they have to say yes too\xc9", 0x5a6078);
        } else {
            push(BT_NO, TX + TW / 2 - 170, card_y + 122, 160, "No, Go Away"), push(BT_YES, TX + TW / 2 + 10, card_y + 122, 160, "Yes, the Same Words");
            app_button(BT_YES)->off = st_kept() >= ST_KEPT;
        }
        card_y += 176;
    }
    if (b->in.state == H_OFFERED) {
        size_words(s, sizeof s, b->in.size[0] + b->in.size[1]);
        ksnprintf(t, sizeof t, "%s", b->in.name);
        cv_font(kFontSans, 12, bold);
        for (int n = (int)strlen(t); n > 2 && cv_width(t) > TW - 240; n--)
            t[n - 1] = 0, t[n - 2] = (char)0xc9;
        ksnprintf(h, sizeof h, "%s, %s. It goes into Downloads.", s, b->in.type == FOUR_CC('A', 'P', 'P', 'L') ? "a program" : "a file");
        card(t, h, BT_TAKE, "Take It", BT_LEAVE, "No, Thanks");
    }
    if (b->play_theirs) {
        ksnprintf(h, sizeof h, "%s?", game[MIN(b->play_theirs - 1, GAMES - 1)].name);
        ksnprintf(t, sizeof t, "%s fancies a game, each on your own computer.", b->k.name);
        card(h, t, BT_PLAY, "Play", BT_NOT_NOW, "Not Now");
    }
    if (b->known || b->nline)
        draw_talk(b);
    if (b->known) {
        if (b->typing && TickCount() - b->typing < 240) {
            ksnprintf(t, sizeof t, "%s is typing\xc9", b->k.name);
            cv_font(kFontSans, 10, normal), cv_text(TX + 4, FIELD - 3, t, 0x8a8fa8);
        }
        cv_font(kFontSans, 12, normal);
        app_field_draw(&field, TX, FIELD + 4, TW - 74, 26, in_front());
        if (!typed[0])
            cv_text(TX + 10, FIELD + 21, b->ready ? "Say something" : "Leave a note: they get it when they're back", 0xa2a6bc);
        push(BT_SEND, TX + TW - 66, FIELD + 5, 66, "Say");
    }
    app_draw_buttons();
}

/* ---- doing things ---- */
static void choose(int n)
{
    sel = n, scroll = 0;
    if (chosen())
        chosen()->unread = 0;
    app_dirty = true;
}
static void say(void)
{
    struct nb *b = chosen();
    int n = (int)strlen(typed);
    while (n && typed[n - 1] == ' ')
        typed[--n] = 0;
    if (!b || !b->known || !n)
        return;
    st_talk(b, typed);
    typed[0] = 0, field.caret = 0, scroll = 0;
    app_sound(S_SENT), app_dirty = true;
}
static void hand(const FSSpec *s)
{
    struct nb *b = chosen();
    if (!b || !b->known || !st_hand(b, s))
        SysBeep(10);
    app_dirty = true;
}
static void hand_over(void)
{
    StandardFileReply r;
    if (!chosen() || !chosen()->known)
        return;
    StandardGetFile(NULL, -2, NULL, &r);
    if (r.sfGood)
        hand(&r.sfFile);
}
static void show(void)
{
    FSSpec s;
    if (!NFPathToSpec(DROP, &s))
        NFOpenInFinder(&s);
    else
        SysBeep(10);
}
static void button(int id)
{
    struct nb *b = chosen();
    app_dirty = true;
    if (id == BT_LEFT || id == BT_RIGHT) {
        first_lot += id == BT_LEFT ? -1 : 1;
        return;
    }
    if (!b)
        return;
    if (id >= BT_G0 && id < BT_G0 + GAMES) {
        st_ask_game(b, id - BT_G0);
        return;
    }
    switch (id) {
    case BT_HAND: hand_over(); break;
    case BT_KNOCK: st_knock(b), app_sound(S_KNOCK); break;
    case BT_YES: st_same_words(b, true); break;
    case BT_NO: if (b->knock == K_CALLING) b->knock = K_NONE, st_hang_up(b); else st_same_words(b, false); break;
    case BT_TAKE: st_take(b, true); break;
    case BT_LEAVE: st_take(b, false); break;
    case BT_STOP_OUT: st_stop_file(b, false); break;
    case BT_STOP_IN: st_stop_file(b, true); break;
    case BT_PLAY: st_answer_game(b, true); break;
    case BT_NOT_NOW: st_answer_game(b, false); break;
    case BT_SHOW: show(); break;
    case BT_SEND: say(); break;
    }
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (y < SKY)
        for (int k = first_lot; k < nlots && k < first_lot + LOTS; k++)
            if (ABS(x - lot_x(k)) < LOT / 2)
                choose(lot[k]);
}
static void wheel(int x, int y, int n)
{
    (void)x;
    if (y > SKY)
        scroll = MAX(0, scroll - n * 34), app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    struct nb *b = chosen();
    if (ch == 9 && nlots) {
        int k = 0;
        while (k < nlots && lot[k] != sel)
            k++;
        choose(lot[k >= nlots ? 0 : (k + (mods & shiftKey ? nlots - 1 : 1)) % nlots]);
    } else if (ch == 13 || ch == 3) {
        say();
    } else if (ch == 30 || ch == 31) {
        scroll = MAX(0, scroll + (ch == 30 ? 34 : -34)), app_dirty = true;
    } else if (b && b->known && app_field_key(&field, ch)) {
        if (b->ready && ch >= 32 && TickCount() - typing_at > 120)
            typing_at = TickCount(), st_tell(b, SAY_TYPING, NULL, 0);
    }
}
static void scrap(int item)
{
    if (item == I_PASTE) {
        uint32_t off;
        Handle h = NewHandle(0);
        int n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
        const uint8_t *p = n > 0 ? G(rd32(h)) : NULL;
        for (int i = 0; i < n; i++)
            app_field_key(&field, p[i] < 32 ? ' ' : p[i]);
        if (h)
            DisposeHandle(h);
        return;
    }
    const struct nb *b = chosen();      /* what is being typed; or else the last thing they said */
    const char *s = typed;
    for (int i = b ? b->nline - 1 : -1; i >= 0 && !*s; i--)
        if (!(b->line[i].flags & (LINE_MINE | LINE_NOTE)))
            s = b->line[i].text;
    int n = (int)strlen(s);
    Ptr p = n ? NewPtr(n) : 0;
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap(), PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p), DisposePtr(p);
    if (item == I_CUT)
        typed[0] = 0, field.caret = 0, app_dirty = true;
}
static void able(MenuHandle m, int i, bool on) { if (on) EnableItem(m, (int16_t)i); else DisableItem(m, (int16_t)i); }
static void menus(void)
{
    const struct nb *b = chosen();
    MenuHandle f = GetMenuHandle(M_FILE), n = GetMenuHandle(M_NB), s = GetMenuHandle(M_STREET);
    able(f, I_HAND, b && b->known);
    able(n, I_KNOCK, b && !b->known && !b->knock && st_home(b));
    for (int g = 0; g < GAMES; g++)
        able(n, I_G0 + g, b && b->ready && b->games & st_games & 1u << g && !b->play_mine && !b->play_theirs);
    able(n, I_FORGET, b && b->known);
    CheckItem(s, I_SEEN, !st_hidden), CheckItem(s, I_START, NFStartsWithComputer()), CheckItem(s, I_BELL, !app_mute);
}
static void command(int menu, int item)
{
    struct nb *b = chosen();
    app_dirty = true;
    if (menu == M_FILE) {
        if (item == I_HAND) hand_over();
        else if (item == I_SHOW) show();
        else if (item == I_QUIT) app_quit = true;
    } else if (menu == M_EDIT) {
        if (item >= I_CUT && item <= I_PASTE) scrap(item);
    } else if (menu == M_NB && b) {
        if (item == I_KNOCK) st_knock(b), app_sound(S_KNOCK);
        else if (item >= I_G0 && item < I_G0 + GAMES) st_ask_game(b, item - I_G0);
        else if (item == I_FORGET && CautionAlert(130, NULL) == 1) st_forget(b);
    } else if (menu == M_STREET) {
        if (item == I_SEEN) st_hidden = !st_hidden, keep();
        else if (item == I_START) { if (NFStartWithComputer(!NFStartsWithComputer())) SysBeep(10); }
        else if (item == I_BELL) app_mute = !app_mute, keep();
    }
}

/* ---- files dragged from the Finder ---- */
static OSErr dropped(WindowPtr w, void *refcon, DragRef drag)
{
    uint16_t items = 0;
    int took = 0;
    (void)w, (void)refcon;
    if (!chosen() || !chosen()->known)
        return dragNotAcceptedErr;
    CountDragItems(drag, &items);
    for (uint16_t i = 1; i <= items; i++) {
        ItemReference item;
        uint8_t h[80];
        int32_t size = sizeof h;
        if (GetDragItemReferenceNumber(drag, i, &item) || GetFlavorData(drag, item, flavorTypeHFS, h, &size, 0) || size != (int32_t)sizeof h)
            continue;
        FSSpec s;
        FInfo f;
        s.vRefNum = (int16_t)(h[10] << 8 | h[11]), s.parID = (int32_t)((uint32_t)h[12] << 24 | (uint32_t)h[13] << 16 | (uint32_t)h[14] << 8 | h[15]);
        memcpy(s.name, h + 16, 64);
        if (!FSpGetFInfo(&s, &f))
            hand(&s), took++;
    }
    return took ? noErr : dragNotAcceptedErr;
}
static OSErr over(DragTrackingMessage msg, WindowPtr w, void *refcon, DragRef drag)
{
    (void)refcon;
    if (msg == kDragTrackingEnterWindow && chosen() && chosen()->known) {
        Rect r;
        SetPort(w), GetPortRect(&r);
        RgnHandle g = NewRgn();
        RectRgn(g, &r), ShowDragHilite(drag, g, true), DisposeRgn(g);
    } else if (msg == kDragTrackingLeaveWindow) {
        HideDragHilite(drag);
    }
    return noErr;
}

/* ---- now and then ---- */
static void tick(void)
{
    uint32_t now = TickCount();
    static bool hid;
    if (!hid) {
        hid = true;
        if (NFCameWithComputer())
            NFHide();
    }
    if (up)
        st_tick();
    bool front = in_front();
    if (front != was_front) {
        was_front = front, app_dirty = true;
        if (front && chosen())
            chosen()->unread = 0;
    }
    if (front && now - shown_at >= 4)   /* the smoke, and the bars */
        shown_at = now, app_dirty = true;
    if (now - minute > 600) {           /* what this computer has, and whose it is */
        minute = now;
        uint32_t g = 0;
        FSSpec s;
        for (int i = 0; i < GAMES; i++)
            g |= (uint32_t)game_spec(i, &s) << i;
        st_games = g;
        NFTodayInfo i;
        NFToday(&i, sizeof i);
        ksnprintf(st_name, sizeof st_name, "%s", i.user[0] ? i.user : "A Ninefold");
        app_dirty = true;
    }
    if ((st_changed || st_said) && now - save_at > 180) {
        save_at = now;
        if (st_changed)
            keep();
        if (st_said)
            keep_talk();
    }
}
static bool closing(void)
{
    st_goodbye();
    keep();
    if (st_said)
        keep_talk();
    return true;
}
static void start(void)
{
    memset(st_who, -1, sizeof st_who);
    minute = TickCount() - 1000;
    load();
    for (int i = 0; i < ST_NBS && sel < 0; i++)
        if (nbs[i].used && nbs[i].known)
            sel = i;
    InstallTrackingHandler(over, app_win, NULL);
    InstallReceiveHandler(dropped, app_win, NULL);
}

int main(void)
{
    static struct app a = { .name = "Over the Fence", .creator = FOUR_CC('N', 'f', 'O', 'F'), .w = W, .h = H, .period = 1, .background = true, .start = start, .tick = tick, .draw = draw,
                            .press = press, .key = key, .wheel = wheel, .menus = menus, .command = command, .button = button, .close = closing };
    return app_run(&a);
}
