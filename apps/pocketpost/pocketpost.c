/*
 * Pocket Post - photos, files and words between this computer and a phone,
 * with nothing to put on the phone: a native Ninefold program (original
 * code, pictures, words and sounds; docs/POCKETPOST.md). web.h answers the
 * phone, page.html is what the phone sees; this is the window.
 */
#include "apps/common/app.h"
#include "apps/common/when.h"
#include "apps/common/weblink.h"
#include "macroman.h"
#include "src/kernel/macroman.c"
#define QR_VERSION 3
#include "src/ui/qr.c"
#include "apps/pocketpost/web.h"

enum { M_FILE = 129, M_EDIT, M_PHONE };
enum { I_SEND = 1, I_SHOW = 2, I_QUIT = 4 };
enum { I_CUT = 3, I_COPY, I_PASTE, I_SENDSCRAP = 7 };
enum { I_NEWCODE = 1, I_CLEAR, I_START = 4, I_SOUNDS };
enum { W = 800, H = 560, LEFT = 272, FX = LEFT + 20, FW = W - LEFT - 40, FOOT = 62, DOT = 6, CARD = QR_SIDE * DOT + 36 };
enum { S_COME = 201, S_SENT, S_HELLO };
enum { BT_SEND = 1, BT_FILE, BT_SCRAP, BT_I0 = 100 };   /* and three for each item in sight */
enum { TEXT_ROWS = 14, ROW = 17, PIC_W = 260, PIC_H = 190 };
#define MAGIC 0x506f7331u
#define DROP "/boot/Downloads/From My Phone"

static struct { uint32_t magic; char key[PP_KEY + 2]; uint8_t quiet, pad[3]; } prefs;
static struct { uint32_t magic; int32_t n; struct pp_item item[PP_ITEMS]; } *kept;
struct shot { uint32_t id; int32_t ref; int w, h; };    /* the pictures that are open */
static struct shot shot[8];
static char typed[900];
static struct app_field field = { typed, sizeof typed, 0 };
static uint8_t square[QR_SIDE][QR_SIDE];
static char where[64];                  /* "http://192.168.1.20:8090/abcdefghjk" */
static bool up, was_here, over_it;
static int scroll;
static uint32_t drawn, kept_change, keep_at;

static bool in_front(void) { return app_win == FrontWindow(); }

/* ---- what is kept: words, and what came from the phone ---- */
static void path_of(const struct pp_item *it, char *out, int cap)      /* (Mac Roman; the File Manager turns it) */
{
    ksnprintf(out, (size_t)cap, DROP "/%s", it->name);
}
static void keep(void)
{
    prefs.magic = MAGIC, prefs.quiet = app_mute;
    memcpy(prefs.key, pp_key, sizeof pp_key);
    app_save("Pocket Post", &prefs, sizeof prefs);
    kept->magic = MAGIC, kept->n = 0;
    for (int i = 0; i < pp_n; i++)
        if (pp_item[i].kind == PP_WORDS || !pp_item[i].mine)
            kept->item[kept->n++] = pp_item[i];
    app_save("Pocket Post Sent", kept, (int32_t)(sizeof *kept - sizeof kept->item[0] * (size_t)(PP_ITEMS - kept->n)));
}
static bool new_key(void)
{
    static const char a[] = "abcdefghjkmnpqrstuvwxyz23456789";
    uint8_t r[64];
    int n = 0;
    if (!NFRandomBytes(r, sizeof r))
        return false;
    for (int i = 0; i < (int)sizeof r && n < PP_KEY; i++)
        if (r[i] < 31 * 8)
            pp_key[n++] = a[r[i] % 31];
    pp_key[n] = 0;
    return n == PP_KEY;
}
static void load(void)
{
    bool old = app_load("Pocket Post", &prefs, sizeof prefs) == (int32_t)sizeof prefs && prefs.magic == MAGIC && prefs.key[PP_KEY - 1] && !prefs.key[PP_KEY];
    if (old)
        memcpy(pp_key, prefs.key, sizeof pp_key), app_mute = prefs.quiet;
    up = old || new_key();
    int32_t n = app_load("Pocket Post Sent", kept, sizeof *kept);
    if (n > 8 && kept->magic == MAGIC && kept->n > 0 && kept->n <= PP_ITEMS && 8 + kept->n * (int32_t)sizeof kept->item[0] <= n)
        for (int i = 0; i < kept->n; i++) {
            struct pp_item *it = &pp_item[pp_n];
            FInfo f;
            char p[200];
            *it = kept->item[i];
            it->text[PP_TEXT] = 0, it->name[63] = 0;
            if (it->kind != PP_WORDS) {
                path_of(it, p, sizeof p);
                it->gone = NFPathToSpec(p, &it->spec) || FSpGetFInfo(&it->spec, &f);
            }
            pp_next = MAX(pp_next, it->id + 1), pp_n++;
        }
    pp_change = NFClockNow();           /* never what a phone has seen already */
    if (!old && up)
        keep();
    kept_change = pp_change;
}

/* ---- what web.h asks for ---- */
static void pp_news(struct pp_item *it)
{
    char t[80];
    app_sound(S_COME), scroll = 0, app_dirty = true;
    if (in_front())
        return;
    if (it->kind == PP_WORDS)
        t[MIN(utf8_to_macroman(it->text, t, 64), 63)] = 0;
    else
        ksnprintf(t, sizeof t, "%s", it->name);
    for (char *p = t; *p; p++)
        if (*p < 32 && *p >= 0)
            *p = ' ';
    NFTell("From your phone", t);
}
static bool pp_near(int sock)
{
    NetInfo i;
    uint32_t ip;
    uint16_t port;
    NetGetInfo(&i);
    return NetTCPPeer(sock, &ip, &port) && (ip & i.mask) == (i.ip & i.mask);
}
static bool pp_coming(const char *name, uint32_t size, FSSpec *part)
{
    static int k;
    FSSpec s;
    int32_t dir;
    char p[96];
    NFTodayInfo t;
    (void)name;
    NFToday(&t, sizeof t);
    if ((uint32_t)t.freeMB < 20 + (size >> 20))
        return false;
    if (NFPathToSpec("/boot/Downloads", &s) == fnfErr)
        FSpDirCreate(&s, smSystemScript, &dir);
    if (NFPathToSpec(DROP, &s) == fnfErr)
        FSpDirCreate(&s, smSystemScript, &dir);
    ksnprintf(p, sizeof p, DROP "/Arriving %d", ++k);
    OSErr e = NFPathToSpec(p, part);
    if (!e)
        FSpDelete(part);
    return (!e || e == fnfErr) && !FSpCreate(part, FOUR_CC('N', 'f', 'P', 'p'), FOUR_CC('p', 'a', 'r', 't'), smSystemScript);
}
static int kind_of(const char *name)
{
    bool shows;
    pp_type(name, &shows);
    return shows ? PP_PICTURE : PP_FILE;
}
static bool pp_landed(const char *name, const FSSpec *part, struct pp_item *it)
{
    char clean[48], m[120], p[200];
    int n = 0, len = utf8_to_macroman(name, m, sizeof m), dot = len;
    while (dot > 0 && m[dot] != '.')
        dot--;
    if (!dot || len - dot > 6)
        dot = len;
    /* a name can't say where it goes, or hide; its ending stays whole */
    for (int i = 0; i < len; i++) {
        uint8_t ch = (uint8_t)m[i];
        if (i < dot && n >= 40)
            continue;
        if (ch >= 32 && ch != 127 && ch != '/' && ch != '\\' && ch != ':' && ch != '*' && ch != '?' && ch != '"' && ch != '<' && ch != '>' && ch != '|' && !(!n && (ch == '.' || ch == ' ')) && n < 47)
            clean[n++] = (char)ch;
    }
    while (n && (clean[n - 1] == ' ' || clean[n - 1] == '.'))
        n--;
    if (!n)
        memcpy(clean, "Something", 9), n = 9;
    clean[n] = 0;
    for (dot = n; dot > 0 && clean[dot] != '.'; dot--)
        ;
    if (!dot || n - dot > 6)
        dot = n;
    for (int k = 1; k < 1000; k++) {    /* "Photo.jpg", "Photo 2.jpg" */
        FInfo f;
        uint8_t ps[64];
        char c = clean[dot], stem[48];
        memcpy(stem, clean, sizeof stem), stem[dot] = 0;
        if (k == 1)
            ksnprintf(it->name, sizeof it->name, "%s", clean);
        else
            ksnprintf(it->name, sizeof it->name, "%s %d%s", stem, k, c ? clean + dot : "");
        path_of(it, p, sizeof p);
        OSErr e = NFPathToSpec(p, &it->spec);
        if (!e && !FSpGetFInfo(&it->spec, &f))
            continue;
        if ((e && e != fnfErr) || FSpRename(part, nf_pstr(ps, it->name)) || NFPathToSpec(p, &it->spec))
            return false;
        it->kind = (uint8_t)kind_of(it->name);
        memset(&f, 0, sizeof f);        /* whose it is goes by its name, as with anything from a stick */
        if (!FSpGetFInfo(&it->spec, &f))
            f.fdType = f.fdCreator = 0, FSpSetFInfo(&it->spec, &f);
        return true;
    }
    return false;
}

/* ---- sending ---- */
static void send_file(const FSSpec *s)
{
    int16_t ref;
    int32_t n = 0;
    if (FSpOpenDF(s, fsRdPerm, &ref)) {
        SysBeep(10);
        return;
    }
    GetEOF(ref, &n), FSClose(ref);
    struct pp_item *it = pp_add(PP_FILE, true);
    memcpy(it->name, s->name + 1, MIN(s->name[0], 63));
    it->spec = *s, it->size = (uint32_t)n, it->kind = (uint8_t)kind_of(it->name);
    app_sound(S_SENT), scroll = 0, app_dirty = true;
}
static void send_words(const char *s, int n)   /* Mac Roman */
{
    while (n && (uint8_t)s[n - 1] <= 32)
        n--;
    while (n && (uint8_t)*s <= 32)
        s++, n--;
    if (!n)
        return;
    struct pp_item *it = pp_add(PP_WORDS, true);
    int k = macroman_to_utf8((const uint8_t *)s, MIN(n, PP_TEXT), it->text, PP_TEXT);
    for (int i = 0; i < k; i++)
        if (it->text[i] == '\r')
            it->text[i] = '\n';
    it->text[pp_clean(it->text, k)] = 0;
    app_sound(S_SENT), scroll = 0, app_dirty = true;
}
static void send_typed(void)
{
    send_words(typed, (int)strlen(typed));
    typed[0] = 0, field.caret = 0;
}
static void choose_file(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        send_file(&r.sfFile);
}
static int scrap_size(void)
{
    uint32_t off;
    return GetScrap(0, FOUR_CC('T', 'E', 'X', 'T'), &off);
}
static Handle scrap_text(int *n)
{
    uint32_t off;
    Handle h = NewHandle(0);
    *n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    if (h && *n <= 0)
        DisposeHandle(h), h = 0;
    return h;
}
static void send_scrap(void)
{
    int n;
    Handle h = scrap_text(&n);
    if (!h) {
        SysBeep(10);
        return;
    }
    send_words(G(rd32(h)), n);
    DisposeHandle(h);
}
static void copy_words(const char *utf8)
{
    int cap = (int)strlen(utf8) + 1;
    Ptr p = NewPtr(cap);
    if (!p)
        return;
    char *t = G(p);
    int n = utf8_to_macroman(utf8, t, cap);
    for (int i = 0; i < n; i++)
        if (t[i] == '\n')
            t[i] = '\r';
    ZeroScrap(), PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p), DisposePtr(p);
}
static bool link_in(const char *s, char *out, int cap) /* the first address in it */
{
    for (; *s; s++)
        if (pp_begins(s, "http://") || pp_begins(s, "https://")) {
            int n = 0;
            while ((uint8_t)*s > 32 && *s != '<' && *s != '>' && *s != '"' && n < cap - 1)
                out[n++] = *s++;
            while (n && (out[n - 1] == '.' || out[n - 1] == ',' || out[n - 1] == ')'))
                n--;
            out[n] = 0;
            return n > 10;
        }
    return false;
}
static void show_folder(void)
{
    FSSpec s;
    if (!NFPathToSpec(DROP, &s))
        NFOpenInFinder(&s);
    else
        SysBeep(10);
}

/* ---- pictures, one opened at a time so that the window goes on ---- */
static bool may_open;
static struct shot *shot_of(const struct pp_item *it)
{
    static int turn;
    for (int i = 0; i < (int)ARRAY_SIZE(shot); i++)
        if (shot[i].id == it->id)
            return &shot[i];
    if (!may_open)
        return NULL;
    may_open = false, app_dirty = true; /* and another next time */
    struct shot *s = &shot[turn++ % (int)ARRAY_SIZE(shot)];
    if (s->id && s->ref > 0)
        NFClosePicture(s->ref);
    NFPictureInfo in;
    s->id = it->id;
    s->ref = it->size > 40000000 ? -1 : NFOpenPicture(&it->spec, &in);
    if (s->ref > 0) {
        int w = MAX(in.width, 1), h = MAX(in.height, 1);
        s->w = MIN(w, PIC_W), s->h = (int)((int64_t)h * s->w / w);
        if (s->h > PIC_H)
            s->h = PIC_H, s->w = (int)((int64_t)w * PIC_H / h);
        s->w = MAX(s->w, 8), s->h = MAX(s->h, 8);
    }
    return s;
}

/* ---- the window ---- */
static void size_words(char *t, int cap, uint32_t n)
{
    if (n < 1000)
        ksnprintf(t, (size_t)cap, "%u bytes", n);
    else if (n < 1000000)
        ksnprintf(t, (size_t)cap, "%u KB", (n + 500) / 1000);
    else
        ksnprintf(t, (size_t)cap, "%u.%u MB", n / 1000000, n / 100000 % 10);
}
static void cut(char *t, int w)         /* with "..." if it's wider than that */
{
    for (int n = (int)strlen(t); n > 2 && cv_width(t) > w; n--)
        t[n - 1] = 0, t[n - 2] = (char)0xc9;
}
static int wrap(const char *s, int w, int (*out)[2], int cap, bool *more)
{
    int n = 0, at = 0;
    while (s[at] && n < cap) {
        int k = 0, sp = -1;
        while (s[at + k] && s[at + k] != '\n' && TextWidth(s + at, 0, (int16_t)(k + 1)) <= w) {
            if (s[at + k] == ' ')
                sp = k;
            k++;
        }
        bool line = s[at + k] == '\n';
        if (s[at + k] && !line && sp > 0)
            k = sp;
        if (!line)
            k = MAX(k, 1);
        out[n][0] = at, out[n++][1] = k;
        at += k;
        if (line)
            at++;
        else
            while (s[at] == ' ')
                at++;
    }
    *more = s[at] != 0;
    return n;
}
static void page_icon(int x, int y, const char *name)
{
    char e[6];
    int n = (int)strlen(name), d = n;
    while (d > 0 && name[d] != '.')
        d--;
    cv_box(x, y + 1, 34, 42, 4, 0xb9bcd2, 0xa9acc6), cv_box(x + 1, y + 1, 32, 40, 3, 0xffffff, 0xf0f0f8);
    cv_begin(), cv_pt((x + 23) * 16, (y + 1) * 16), cv_pt((x + 33) * 16, (y + 11) * 16), cv_pt((x + 23) * 16, (y + 11) * 16), cv_close(), cv_fill(0xd6d8ea, 0xc6c9e0);
    if (d && n - d <= 5) {
        int k = 0;
        for (const char *p = name + d + 1; *p && k < 4; p++)
            e[k++] = *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p;
        e[k] = 0;
        cv_box(x + 3, y + 21, 28, 13, 3, 0x7a69ee, 0x5b4bd0), cv_font(kFontSans, 9, bold), cv_centre(x + 17, y + 31, e, 0xffffff);
    }
}
static void paw(int x, int y, uint32_t c)
{
    cv_disc(x, y + 4, 5, c, c), cv_disc(x - 7, y - 2, 2, c, c), cv_disc(x - 3, y - 6, 2, c, c), cv_disc(x + 3, y - 6, 2, c, c), cv_disc(x + 7, y - 2, 2, c, c);
}
static void edwin(int x, int y)         /* looking over the top of the card: y is its edge */
{
    bool blink = NFClockNow() % 7 == 3, look = was_here;
    cv_begin(), cv_pt((x - 19) * 16, (y + 1) * 16), cv_pt((x - 22) * 16, (y - 31) * 16), cv_pt((x - 5) * 16, (y - 21) * 16), cv_close(), cv_fill(0x23232c, 0x16161c);
    cv_begin(), cv_pt((x + 19) * 16, (y + 1) * 16), cv_pt((x + 22) * 16, (y - 31) * 16), cv_pt((x + 5) * 16, (y - 21) * 16), cv_close(), cv_fill(0x23232c, 0x16161c);
    cv_begin(), cv_pt((x - 17) * 16, (y - 15) * 16), cv_pt((x - 19) * 16, (y - 26) * 16), cv_pt((x - 10) * 16, (y - 20) * 16), cv_close(), cv_fill(0xc98a98, 0xa86a78);
    cv_begin(), cv_pt((x + 17) * 16, (y - 15) * 16), cv_pt((x + 19) * 16, (y - 26) * 16), cv_pt((x + 10) * 16, (y - 20) * 16), cv_close(), cv_fill(0xc98a98, 0xa86a78);
    cv_begin(), cv_arc(x * 16, (y + 2) * 16, 23 * 16, 25 * 16, 128, 256), cv_close(), cv_fill(0x2c2c38, 0x18181f);
    for (int k = -1; k <= 1; k += 2) {
        int ex = x + k * 9;
        if (blink) {
            cv_stroke(ex - 4, y - 8, ex + 4, y - 8, 28, 0x8fce6a);
            continue;
        }
        cv_disc(ex, y - 9, 5, 0xc8f08a, 0x86c452);
        int lx = ex + (look ? 1 : 0), ly = y - 9 + (look ? 0 : 1);
        cv_box(lx - 1, ly - 4, 3, 8, 1, 0x101014, 0x101014), cv_set(lx - 2, ly - 2, 0xffffff);
    }
    cv_disc(x, y - 3, 1, 0xd88a98, 0xd88a98);
    cv_box(x - 31, y - 5, 13, 12, 6, 0x2a2a35, 0x1a1a22), cv_box(x + 18, y - 5, 13, 12, 6, 0x2a2a35, 0x1a1a22);
}
static void draw_left(void)
{
    for (int y = 0; y < app->h; y++)
        cv_rect(0, y, LEFT, 1, cv_mix(0x7767ec, 0x3c2fa4, y * 256 / app->h));
    int cx = LEFT / 2, x = cx - CARD / 2, y = 92;
    cv_font(kFontSans, 18, bold), cv_centre(cx, 34, "Pocket Post", 0xffffff);
    bool on = pp_listener >= 0 && where[0];
    edwin(cx + 52, y);
    for (int k = 0; k < 4; k++)
        cv_box(x - k, y - k + 3, CARD + 2 * k, CARD + 2 * k, 18 + k, cv_mix(0x6a5be0, 0x3a2e98, 90 + k * 20), cv_mix(0x4a3cb6, 0x2c2280, 120));
    cv_box(x, y, CARD, CARD, 16, 0xffffff, 0xffffff);
    if (on) {
        for (int j = 0; j < QR_SIDE; j++)
            for (int i = 0; i < QR_SIDE; i++)
                if (square[j][i])
                    cv_rect(x + 18 + i * DOT, y + 18 + j * DOT, DOT, DOT, 0x1b1638);
    } else {
        cv_font(kFontSans, 12, normal);
        cv_centre(cx, y + CARD / 2 - 6, up ? "No network yet." : "The chip gave no", 0x555878);
        cv_centre(cx, y + CARD / 2 + 12, up ? "See Network in Settings." : "random numbers.", 0x555878);
    }
    cv_box(cx + 52 - 31, y - 5, 13, 12, 6, 0x2a2a35, 0x1a1a22), cv_box(cx + 52 + 18, y - 5, 13, 12, 6, 0x2a2a35, 0x1a1a22);       /* his paws, over the edge */
    y += CARD + 30;
    if (on) {
        cv_font(kFontSans, 14, bold), cv_centre(cx, y, "Point your phone's camera at it", 0xffffff);
        cv_font(kFontSans, 12, normal), cv_centre(cx, y + 20, "and tap the link that comes up.", 0xdcd7ff);
        cv_font(kFontSans, 10, normal), cv_centre(cx, y + 44, "Or type this into its browser:", 0xb9b1f2);
        cv_font(kFontSans, 11, bold), cv_centre(cx, y + 60, where + 7, 0xffffff);
    }
    char t[64];
    bool here = pp_here();
    if (here)
        ksnprintf(t, sizeof t, pp_phone[0] == 'i' || pp_phone[0] == 'A' ? "Your %s is here" : "A %s is here", pp_phone);
    else
        ksnprintf(t, sizeof t, "Waiting for a phone");
    cv_font(kFontSans, 12, bold);
    int w = cv_width(t) + 42;
    y = app->h - 46;
    cv_box(cx - w / 2, y, w, 28, 14, here ? 0xffffff : 0x4a3db4, here ? 0xe9f7ec : 0x4a3db4);
    cv_disc(cx - w / 2 + 17, y + 14, 4, here ? 0x3ccb6a : 0xa79ff0, here ? 0x1fa04a : 0x8f86e4);
    cv_text(cx - w / 2 + 28, y + 18, t, here ? 0x1c4a2c : 0xe2deff);
}
static void item_button(int id, int *x, int y, const char *label)
{
    cv_font(kFontSans, 12, 0);
    int w = cv_width(label) + 22;
    app_add_button(id, B_PUSH, *x, y, w, 22, label);
    *x += w + 6;
}
/* An item, its foot at y; its height. Above the top or under the foot: only measured. */
static int draw_item(int n, int y, int top, int foot, bool paint)
{
    static char say[PP_TEXT + 1];
    struct pp_item *it = &pp_item[n];
    struct when w = when_of(it->when);
    int rows[TEXT_ROWS][2], nrow = 0, h, bw, id = BT_I0 + n * 4, fw = app->w - LEFT - 40;
    bool more = false, mine = it->mine;
    struct shot *s = NULL;
    char t[120], link[20];
    if (it->kind == PP_WORDS) {
        utf8_to_macroman(it->text, say, sizeof say);
        cv_font(kFontSans, 12, normal);
        nrow = wrap(say, fw * 64 / 100, rows, TEXT_ROWS, &more);
        int wide = 0;
        for (int k = 0; k < nrow; k++)
            wide = MAX(wide, TextWidth(say, (int16_t)rows[k][0], (int16_t)rows[k][1]));
        bw = wide + 26, h = nrow * ROW + 14 + (more ? ROW : 0);
    } else {
        if (it->kind == PP_PICTURE && !it->gone && y > top - 400 && y - 400 < foot)
            s = shot_of(it);
        if (s && s->ref > 0)
            bw = s->w + 12, h = s->h + 12;
        else
            bw = 250, h = 60;
    }
    bool buttons = it->kind == PP_WORDS ? !mine : !mine && !it->gone;
    int all = h + 20 + (buttons ? 28 : 0);
    if (!paint)
        return all;
    int x = mine ? app->w - 20 - bw : FX, by = y - all;
    if (by > foot || y < top)
        return all;
    if (s && s->ref > 0) {
        cv_box(x, by + 1, bw, h, 12, 0xd4d5e4, 0xc4c6da), cv_box(x, by, bw, h, 12, 0xffffff, 0xffffff);
        int cut_top = MAX(top - (by + 6), 0), cut_foot = MIN(s->h, foot - (by + 6));
        if (cut_foot > cut_top)
            NFShowPictureOver(s->ref, 0, s->w, s->h, 0, cut_top, s->w, cut_foot - cut_top, cv_px + (by + 6 + cut_top) * cv->w + x + 6, cv->w);
    } else {
        cv_box(x, by + 1, bw, h, 12, mine ? 0x4436ae : 0xd4d5e4, mine ? 0x3a2e98 : 0xc4c6da);
        cv_box(x, by, bw, h, 12, mine ? 0x7a69ee : 0xffffff, mine ? 0x5b4bd0 : 0xf7f7fc);
    }
    uint32_t ink = mine ? 0xffffff : 0x20223a;
    if (it->kind == PP_WORDS) {
        cv_font(kFontSans, 12, normal);
        for (int k = 0; k < nrow; k++) {
            static char part[PP_TEXT + 1];
            memcpy(part, say + rows[k][0], (size_t)rows[k][1]), part[rows[k][1]] = 0;
            cv_text(x + 13, by + 18 + k * ROW, part, ink);
        }
        if (more)
            cv_text(x + 13, by + 18 + nrow * ROW, "\311 and more: Copy has it all", mine ? 0xd9d3ff : 0x8488a6);
    } else if (!s || s->ref <= 0) {
        page_icon(x + 11, by + 8, it->name);
        cv_font(kFontSans, 12, bold);
        ksnprintf(t, sizeof t, "%s", it->name), cut(t, bw - 70), cv_text(x + 55, by + 26, t, ink);
        cv_font(kFontSans, 11, normal), size_words(t, sizeof t, it->size), cv_text(x + 55, by + 43, it->gone ? "It has been moved or thrown away" : t, mine ? 0xd9d3ff : 0x7a7e9a);
    }
    int yy = by + h + 6;
    if (buttons && yy > top - 4 && yy + 22 < foot + 6) {
        int bx = x;
        if (it->kind == PP_WORDS) {
            item_button(id, &bx, yy, "Copy");
            if (link_in(it->text, link, sizeof link))
                item_button(id + 1, &bx, yy, "Open the Link");
        } else {
            item_button(id + 2, &bx, yy, "Open");
            item_button(id + 3, &bx, yy, "Show in Folder");
        }
    }
    ksnprintf(t, sizeof t, "%d:%02d%s", w.hour, w.minute, !mine ? "" : it->kind == PP_WORDS ? "" : it->got ? ", the phone has it" : ", waiting on the phone's page");
    if (s && s->ref > 0 && !mine) {
        int k = (int)strlen(t);
        ksnprintf(t + k, sizeof t - (size_t)k, "  %s", it->name);
    }
    cv_font(kFontSans, 10, normal), cut(t, fw - 20);
    cv_text(mine ? app->w - 24 - cv_width(t) : x + 4, y - 6, t, 0x8a8ea8);
    return all;
}
static void draw(void)
{
    int top = 14, foot = app->h - FOOT;
    app_nbuttons = 0, may_open = true;
    cv_ground(LEFT, 0, app->w - LEFT, app->h, app->h);
    uint32_t done = 0;
    const char *name = NULL;
    bool to_phone = false;
    uint32_t size = pp_busy(&done, &name, &to_phone);
    if (size)
        foot -= 44;
    Rect r = { (int16_t)0, LEFT, (int16_t)foot, (int16_t)app->w }, whole = { 0, 0, (int16_t)app->h, (int16_t)app->w };
    SetPort(cv->gw), ClipRect(&r);
    int all = 0;
    for (int i = 0; i < pp_n; i++)
        all += draw_item(i, 0, top, foot, false) + 10;
    scroll = MIN(MAX(scroll, 0), MAX(0, all - (foot - top)));
    int y = all < foot - top ? top + all : foot + scroll;
    for (int i = pp_n - 1; i >= 0; i--)
        y -= draw_item(i, y - 10, top, foot, true) + 10;
    SetPort(cv->gw), ClipRect(&whole);
    int mid = LEFT + (app->w - LEFT) / 2;
    if (!pp_n) {
        paw(mid, foot / 2 - 62, 0xc9c6ec), paw(mid + 34, foot / 2 - 78, 0xdad8f4), paw(mid - 30, foot / 2 - 88, 0xdad8f4);
        cv_font(kFontSans, 18, bold), cv_centre(mid, foot / 2 - 18, "Photos, files and words, both ways", 0x3b3d5c);
        cv_font(kFontSans, 12, normal);
        cv_centre(mid, foot / 2 + 8, "What you send from your phone turns up here, and is kept in Downloads.", 0x767a98);
        cv_centre(mid, foot / 2 + 27, "To send something to it, type below, or drop a file on this window.", 0x767a98);
        cv_centre(mid, foot / 2 + 46, "There is nothing to install: the phone only needs the same Wi-Fi.", 0x767a98);
    }
    if (size) {
        char t[120], a[24], b[24];
        cv_font(kFontSans, 12, bold), utf8_to_macroman(name, t, sizeof t), cut(t, app->w - LEFT - 230), cv_text(FX, foot + 16, t, 0x2a2c48);
        size_words(a, sizeof a, done), size_words(b, sizeof b, size);
        cv_font(kFontSans, 11, normal), ksnprintf(t, sizeof t, "%s, %s of %s", to_phone ? "going" : "arriving", a, b);
        cv_text(app->w - 20 - cv_width(t), foot + 16, t, 0x767a98);
        cv_box(FX, foot + 24, app->w - LEFT - 40, 10, 5, 0xcfd0e2, 0xdcdded);
        cv_box(FX, foot + 24, MAX(10, (int)((uint64_t)done * (uint32_t)(app->w - LEFT - 40) / size)), 10, 5, 0x8c7cf6, 0x5b4bd0);
    }
    /* what to send */
    int fy = app->h - FOOT;
    cv_rect(LEFT, fy, app->w - LEFT, 1, 0xd6d7e6), cv_rect(LEFT, fy + 1, app->w - LEFT, FOOT - 1, 0xfafafd);
    cv_font(kFontSans, 12, normal);
    int bx = app->w - 20;
    app_field_draw(&field, FX, fy + 17, app->w - LEFT - 40 - 250, 28, in_front());
    if (!typed[0])
        cv_text(FX + 12, fy + 36, "Something for your phone", 0xa4a7bc);
    app_add_button(BT_FILE, B_PUSH, bx - 84, fy + 18, 84, 26, "Send File\311");
    app_add_button(BT_SCRAP, B_PUSH, bx - 84 - 82, fy + 18, 76, 26, "Clipboard");
    app_add_button(BT_SEND, B_PUSH, bx - 84 - 82 - 72, fy + 18, 66, 26, "Send");
    app_button(BT_SEND)->off = !typed[0], app_button(BT_SCRAP)->off = scrap_size() <= 0;
    draw_left();
    app_draw_buttons();
    if (over_it)
        for (int k = 0; k < 4; k++)
            cv_rect(LEFT + k, k, app->w - LEFT - 2 * k, 1, 0x6a54e0), cv_rect(LEFT + k, app->h - 1 - k, app->w - LEFT - 2 * k, 1, 0x6a54e0), cv_rect(LEFT + k, k, 1, app->h - 2 * k, 0x6a54e0), cv_rect(app->w - 1 - k, k, 1, app->h - 2 * k, 0x6a54e0);
}

/* ---- doing things ---- */
static void button(int id)
{
    app_dirty = true;
    if (id == BT_SEND) {
        send_typed();
    } else if (id == BT_FILE) {
        choose_file();
    } else if (id == BT_SCRAP) {
        send_scrap();
    } else if (id >= BT_I0 && (id - BT_I0) / 4 < pp_n) {
        struct pp_item *it = &pp_item[(id - BT_I0) / 4];
        static char link[PP_TEXT];
        switch ((id - BT_I0) % 4) {
        case 0: copy_words(it->text); break;
        case 1: if (!link_in(it->text, link, sizeof link) || !web_open("Pocket Post", link)) SysBeep(10); break;
        case 2:
            if (NFOpenInFinder(&it->spec))
                it->gone = 1, pp_change++, SysBeep(10);
            break;
        case 3: show_folder(); break;
        }
    }
}
static void press(int x, int y, int clicks, int mods)
{
    (void)x, (void)y, (void)clicks, (void)mods;
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    scroll -= n * 40, app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == 13 || ch == 3)
        send_typed();
    else if (ch == 30 || ch == 31 || ch == 11 || ch == 12)
        scroll += ch == 30 ? 40 : ch == 31 ? -40 : ch == 11 ? 300 : -300, app_dirty = true;
    else
        app_field_key(&field, ch);
}
static void able(MenuHandle m, int i, bool on) { if (on) EnableItem(m, (int16_t)i); else DisableItem(m, (int16_t)i); }
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), p = GetMenuHandle(M_PHONE);
    able(e, I_CUT, typed[0]), able(e, I_COPY, typed[0]), able(e, I_PASTE, scrap_size() > 0), able(e, I_SENDSCRAP, scrap_size() > 0);
    able(p, I_CLEAR, pp_n > 0);
    CheckItem(p, I_START, NFStartsWithComputer()), CheckItem(p, I_SOUNDS, !app_mute);
}
static void address(void)               /* the square, when the address or the key is another */
{
    static char was[64];
    NetInfo i;
    char ip[20];
    NetGetInfo(&i);
    where[0] = 0;
    if (i.ready && i.ip && pp_listener >= 0) {
        NetFormatAddress(i.ip, ip, sizeof ip);
        ksnprintf(where, sizeof where, "http://%s:%d/%s", ip, pp_port, pp_key);
    }
    if (strcmp(was, where)) {
        memcpy(was, where, sizeof was);
        if (where[0] && !qr_make(where, square))
            where[0] = 0;
        app_dirty = true;
    }
}
static void command(int menu, int item)
{
    app_dirty = true;
    if (menu == M_FILE) {
        if (item == I_SEND) choose_file();
        else if (item == I_SHOW) show_folder();
        else if (item == I_QUIT) app_quit = true;
    } else if (menu == M_EDIT) {
        if (item == I_CUT || item == I_COPY) {
            Ptr p = typed[0] ? NewPtr((int32_t)strlen(typed)) : 0;
            if (!p)
                return;
            memcpy(G(p), typed, strlen(typed));
            ZeroScrap(), PutScrap((int32_t)strlen(typed), FOUR_CC('T', 'E', 'X', 'T'), p), DisposePtr(p);
            if (item == I_CUT)
                typed[0] = 0, field.caret = 0;
        } else if (item == I_PASTE) {
            int n;
            Handle h = scrap_text(&n);
            const uint8_t *p = h ? G(rd32(h)) : NULL;
            for (int i = 0; h && i < n; i++)
                app_field_key(&field, p[i] < 32 ? ' ' : p[i]);
            if (h)
                DisposeHandle(h);
        } else if (item == I_SENDSCRAP) {
            send_scrap();
        }
    } else if (menu == M_PHONE) {
        if (item == I_NEWCODE) {
            if (CautionAlert(130, NULL) == 1) {
                for (int i = 0; i < PP_CONNS; i++)
                    pp_end(&pc[i], true);
                up = new_key(), pp_seen = 0, keep(), address();
            }
        } else if (item == I_CLEAR) {
            pp_n = 0, pp_change++, scroll = 0;
        } else if (item == I_START) {
            if (NFStartWithComputer(!NFStartsWithComputer()))
                SysBeep(10);
        } else if (item == I_SOUNDS) {
            app_mute = !app_mute, keep();
        }
    }
}

/* ---- files dragged from the Finder ---- */
static OSErr dropped(WindowPtr w, void *refcon, DragRef drag)
{
    uint16_t items = 0;
    int took = 0;
    (void)w, (void)refcon;
    over_it = false;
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
            send_file(&s), took++;
    }
    return took ? noErr : dragNotAcceptedErr;
}
static OSErr over(DragTrackingMessage msg, WindowPtr w, void *refcon, DragRef drag)
{
    (void)w, (void)refcon, (void)drag;
    if (msg == kDragTrackingEnterWindow || msg == kDragTrackingLeaveWindow) {
        over_it = msg == kDragTrackingEnterWindow, app_dirty = true;
        app_present();
    }
    return noErr;
}

/* ---- now and then ---- */
static void tick(void)
{
    static bool hid, was_front;
    static uint32_t minute, change;
    uint32_t now = TickCount();
    if (!hid) {
        hid = true;
        if (NFCameWithComputer())
            NFHide();
    }
    if (!minute || now - minute > 600) {
        NFTodayInfo i;
        minute = now | 1;
        NFToday(&i, sizeof i);
        char t[64];
        ksnprintf(t, sizeof t, i.user[0] ? "%s's Ninefold" : "your Ninefold", i.user);
        macroman_to_utf8((const uint8_t *)t, (int)strlen(t), pp_who, sizeof pp_who);
    }
    NetInfo in;
    NetGetInfo(&in);
    bool can = up && in.ready && in.ip;
    pp_tick(can);
    uint32_t done, from = NFMicros();
    const char *name;
    bool to;
    while (can && pp_busy(&done, &name, &to) && NFMicros() - from < 9000)
        NFRest(400), pp_tick(can);      /* half the time for what is on its way, half for everybody else */
    address();
    bool here = pp_here();
    if (here != was_here) {
        was_here = here, app_dirty = true;
        if (here)
            app_sound(S_HELLO);
    }
    if (pp_change != change || in_front() != was_front || now - drawn > (pp_busy(&done, &name, &to) ? 8u : 60u))
        change = pp_change, was_front = in_front(), drawn = now, app_dirty = true;
    if (pp_change != kept_change && now - keep_at > 120)
        kept_change = pp_change, keep_at = now, keep();
}
static bool closing(void)
{
    pp_close();
    if (pp_change != kept_change)
        keep();
    return true;
}
static void start(void)
{
    static uint8_t *room;
    pp_item = G(NewPtrClear(sizeof *pp_item * PP_ITEMS)), kept = G(NewPtrClear(sizeof *kept)), room = G(NewPtr(PP_CONNS * PP_BUF));
    for (int i = 0; i < PP_CONNS; i++)
        pc[i].buf = room + i * PP_BUF;
    Handle p = GetResource(FOUR_CC('H', 'T', 'M', 'L'), 128), q = GetResource(FOUR_CC('P', 'N', 'G', ' '), 128);
    if (p)
        HLock(p), pp_page = G(rd32(p)), pp_npage = GetHandleSize(p);
    if (q)
        HLock(q), pp_icon = G(rd32(q)), pp_nicon = GetHandleSize(q);
    load();
    InstallTrackingHandler(over, app_win, NULL);
    InstallReceiveHandler(dropped, app_win, NULL);
}

int main(void)
{
    static struct app a = { .name = "Pocket Post", .creator = FOUR_CC('N', 'f', 'P', 'p'), .w = W, .h = H, .period = 1, .background = true, .start = start, .tick = tick, .draw = draw,
                            .press = press, .key = key, .wheel = wheel, .menus = menus, .command = command, .button = button, .close = closing, .fit = FIT_FLOW, .minw = 720, .minh = 480 };
    return app_run(&a);
}
