/*
 * Party Line - Internet Relay Chat (original code, pictures, words and
 * sounds; docs/PARTYLINE.md). irc.h is the talk with the servers; this is
 * the window.
 */
#include "apps/common/app.h"
#include "apps/common/edit.h"
#ifdef PARTYLINE_PRETEND                /* tests/pretend/party.h: a network inside the program, for a machine without one */
#include "tests/pretend/party.h"
#endif
#include "apps/partyline/irc.h"

enum { M_FILE = 129, M_EDIT, M_ROOM, M_PERSON, M_WORDS };
enum { I_NETS = 1, I_CONNECT, I_OFF, I_SAVE = 5, I_PREFS = 7, I_QUIT = 9 };
enum { I_CUT = 3, I_COPY, I_PASTE, I_ALL, I_FIND = 8, I_AGAIN };
enum { I_JOIN = 1, I_LIST, I_LEAVE, I_ALWAYS = 5, I_NEXT = 7, I_BEFORE, I_NEWS, I_CLEAR = 11, I_QUIETLY = 13, I_FORYOU, I_PALS };
enum { I_CHAT = 1, I_WHOIS, I_PING, I_IGNORE = 5, I_OP = 7, I_VOICE, I_KICK, I_BAN, I_FRIEND = 12 };
enum { I_BOLD = 1, I_ITALIC, I_UNDER, I_RED = 5, I_ORANGE, I_GREEN, I_BLUE, I_PURPLE, I_PLAIN = 11 };
enum { W0 = 940, H0 = 650, LW = 184, X = LW + 1, PW = 152, TOP = 48, FOOT = 22, INH = 36, SB = 15, TREE = 19, PROW = 16 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define BOTTOM (H - FOOT - INH)
enum { V_TALK, V_NETS, V_LIST, V_PREFS, V_CALLS, V_PALS };
enum { B_NETS = 1, B_ROOMS, B_CHAT, B_WHOIS, B_DONE, B_GO, B_ADD, B_REMOVE, B_TLS, B_START, B_KEEP, B_JOINIT, B_REFRESH, B_STAMP, B_COMES, B_SOUND, B_PEOPLE, B_SMALL, B_MIDDLE, B_LARGE, B_CALLS, B_PALS, B_ALL, B_TALKERS, B_NOBODY, B_WORDS, B_PAPER, B_EVENING, B_GREEN, B_PALADD, B_PALOUT, B_PALCHAT, B_PALWHO, B_FORGET, B_PRESET };
enum { S_CALL = 201, S_KNOCK = 202 };

/* ---- what is kept (Preferences > Party Line) ---- */
#define MAGIC 0x506c3131u
static struct {
    uint32_t magic;
    int32_t stamp, comes, sound, people, size;
    char words[200], ignored[600];
    struct ir_conf net[IR_NETS];
} set;

/* What Party Line 1 didn't have is kept in files of its own, so that its settings still load. */
enum { CALLS = 100 };
struct call { uint32_t when; char net[32], room[IR_NAME], who[IR_NICK], text[200]; };
static struct {
    uint32_t magic;
    int32_t look, forget, pals, calls;  /* forget: what was said isn't kept */
    char pal[IR_PALS][IR_NICK], alias[sizeof ir_aliases];
    struct call call[CALLS];            /* the newest first */
} more;
static int calls_new, calls_top, call_at = -1, pal_at = -1, pals_top;
static uint32_t kept_seen, kept_when;
static bool talk_new;                   /* something has been said since the talk was last kept */

/* ---- how the talk looks ---- */
struct look_of { uint32_t paper, ink, faint, info, come, error, action, notice, called, sel, link, panel, line, person, away, mark; int light; };
static const struct look_of looks[3] = {
    { 0xffffff, 0x16161e, 0xa0a4b2, 0x55607a, 0x9094a4, 0xb02a20, 0x7a35a8, 0x8a5a10, 0xfff3c4, 0xb8cdf6, 0x1a45c8, 0xf5f6fa, 0xc0c4d4, 0x20222e, 0xa6aabc, 0xe05a4a, 0 },
    { 0x1c1e2b, 0xe4e6f2, 0x6c7190, 0x9fb0d8, 0x72779a, 0xff8a7a, 0xd3a4f6, 0xe8c07a, 0x443c22, 0x3c5290, 0x8ab4ff, 0x242738, 0x3a3e56, 0xd4d8ec, 0x6c7190, 0xff7a68, 130 },
    { 0x06120a, 0x54f07c, 0x23803c, 0x3cc05c, 0x2a8a44, 0xb8ff6a, 0x8affa0, 0xa8e868, 0x123a1c, 0x1c6432, 0xa6ffc0, 0x0a1a10, 0x1c4a2a, 0x46d068, 0x2a7a40, 0xb8ff6a, 0 },
};
static const struct look_of *lk = &looks[0];

static int view, scroll, tree_top, people_top, grab, list_top, list_at = -1, list_n;
static struct ir_room *cur;
static uint32_t cur_total, mark;        /* lines there at the last drawing; where the news begins (0: nowhere) */
static char chosen[IR_NICK], status[200], note[260];
static bool bad_note, finding, was_front;
static uint32_t status_at;
static char typed[1200], find[80], filter[60];
static struct ed_text in;
static char pal_name[IR_NICK];
static struct app_field pal_field = { pal_name, sizeof pal_name, 0 };
static struct app_field find_field = { find, sizeof find, 0 }, filter_field = { filter, sizeof filter, 0 };
static uint32_t found_line = 0xffffffffu;
static char history[40][600];
static int histories, hist_at = -1;
struct place { uint32_t line; int at; };
static struct place sel_a, sel_b;       /* chosen text: lines of cur */
static bool selected;
static int16_t list_row[IR_LIST];

static void ir_free(void *p) { if (p) DisposePtr((Ptr)GA(p)); }
static void *ir_alloc(size_t n) { Ptr p = NewPtrClear((uint32_t)n); return p ? G(p) : NULL; }
static uint32_t ir_clock(void) { return NFClockNow(); }
static void tell(const char *s) { ksnprintf(status, sizeof status, "%s", s); status_at = TickCount(); app_dirty = true; }

/* ---- letters and how wide they are ---- */
static uint8_t wide[2][256];            /* plain, bold */
static int line_h = 16;
static void measure(void)
{
    static const uint8_t sizes[3] = { 10, 12, 14 };
    int size = sizes[MIN(MAX(set.size, 0), 2)];
    for (int b = 0; b < 2; b++) {
        cv_font(kFontSans, size, b);
        for (int c = 0; c < 256; c++) {
            char t[2] = { (char)c, 0 };
            wide[b][c] = c < 32 ? 0 : (uint8_t)TextWidth(t, 0, 1);
        }
    }
    line_h = size + 5;
    for (int i = 0; i < ir_rooms; i++)
        for (int k = 0; k < IR_LINES; k++)
            ir_room[i]->line[k].rows = 0;
}
static int font_size(void) { return line_h - 5; }
static void fit(int x, int y, int w, const char *s, uint32_t c)        /* cut with "..." if it is too long */
{
    char t[300];
    ml_copy(t, sizeof t, s, 299);
    int n = (int)strlen(t);
    while (n > 1 && cv_width(t) > w) {
        t[--n] = 0;
        t[n - 1] = (char)0xc9;
    }
    cv_text(x, y, t, c);
}
static void bar(int x, int y, int w, int h) { for (int i = 0; i < h; i++) cv_rect(x, y + i, w, 1, cv_mix(0xf6f6fa, 0xd2d3de, i * 256 / h)); }

static const uint32_t ink[16] = {       /* the sixteen colours, as they are read on white */
    0xffffff, 0x000000, 0x00007f, 0x008a00, 0xe00000, 0x7f0000, 0x9c009c, 0xd87000, 0xc8b400, 0x00b800, 0x009393, 0x00a8b8, 0x1030e0, 0xe000e0, 0x7f7f7f, 0xc4c4c8,
};
static uint32_t nick_ink(const char *s)
{
    static const uint32_t c[12] = { 0xb03030, 0x1f7a3a, 0x2f55b8, 0x9a5a00, 0x7a35a8, 0x00808a, 0xb0307a, 0x56700a, 0x3f3fa0, 0xa84a18, 0x2a6f8f, 0x6a4a3a };
    uint32_t h = 5381;
    for (; *s; s++)
        h = h * 33 + (uint32_t)ml_lower((uint8_t)*s);
    int k = (int)((h ^ h >> 7) % 12);
    if (more.look == 2)
        return cv_mix(0x2fa84c, 0xb4ffc4, k * 21);
    return cv_mix(c[k], 0xffffff, lk->light);
}

/* ---- a line of talk: its rows ---- */
static uint8_t link_mark[IR_TEXT];
static bool link_begins(const struct ir_net *n, const char *s)
{
    if (ml_begins(s, "http://") || ml_begins(s, "https://") || ml_begins(s, "www."))
        return s[4] != ' ' && s[4];
    return (*s == '#' || *s == '&') && ir_is_channel(n, s) && s[1] && ir_letter(s[1]) && !(s[1] >= '0' && s[1] <= '9');
}
static void mark_links(const struct ir_net *n, const char *s)
{
    int len = (int)strlen(s);
    memset(link_mark, 0, (size_t)len + 1);
    for (int i = 0; i < len; i++) {
        uint8_t before = i ? (uint8_t)s[i - 1] : ' ';
        if ((before > 32 && !ir_has("(<[\"'", before) && !(before >= '0' && before <= '9' && i > 1 && (s[i - 2] == 3 || (i > 2 && s[i - 3] == 3)))) || !link_begins(n, s + i))
            continue;
        int e = i;
        while (e < len && (uint8_t)s[e] > 32)
            e++;
        int next = e;
        while (e > i + 1 && ir_has(".,;:!?)>]\"'", s[e - 1]))
            e--;
        memset(link_mark + i, 1, (size_t)(e - i));
        i = next;
    }
}
struct look { bool bold, italic, under; int fg, bg; };
static int look_step(struct look *k, const char *s)            /* a code's length, taken in; 0: a letter */
{
    int fg, bg, n = ir_code(s, &fg, &bg);
    switch (n ? *s : 0) {
    case 2: k->bold = !k->bold; break;
    case 29: k->italic = !k->italic; break;
    case 31: k->under = !k->under; break;
    case 15: *k = (struct look){ .fg = -1, .bg = -1 }; break;
    case 22: { int t = k->fg; k->fg = k->bg < 0 ? 0 : k->bg; k->bg = t < 0 ? 1 : t; break; }
    case 3:
        if (fg != -1)
            k->fg = fg == -2 ? -1 : fg;
        if (bg != -1)
            k->bg = bg == -2 ? -1 : bg;
        break;
    }
    return n;
}
/* The end of the row that begins at s[at]; the look goes on to the next. */
static int row_end(const char *s, int at, int w, struct look *k)
{
    int x = 0, space = -1;
    struct look at_space = *k;
    for (int i = at; s[i];) {
        int c = look_step(k, s + i);
        if (c) {
            i += c;
            continue;
        }
        x += wide[k->bold][(uint8_t)s[i]];
        if (s[i] == ' ')
            space = i + 1, at_space = *k;
        else if (x > w && i > at) {
            if (space > at)
                return *k = at_space, space;
            return i;
        }
        i++;
    }
    return (int)strlen(s);
}
static void draw_row(const char *s, int a, int b, struct look k, int x, int y, uint32_t usual, bool links, int from, int to)   /* from..to is chosen */
{
    char run[IR_TEXT];
    for (int i = a; i < b;) {
        int c = look_step(&k, s + i);
        if (c) {
            i += c;
            continue;
        }
        int n = 0, w = 0, e = i;
        bool link = links && link_mark[i], in_sel = i >= from && i < to;
        for (; e < b && (uint8_t)s[e] >= 32 && (links && link_mark[e]) == link && (e >= from && e < to) == in_sel; e++)
            run[n++] = s[e], w += wide[k.bold][(uint8_t)s[e]];
        run[n] = 0;
        if (!n) {
            i++;
            continue;
        }
        if (in_sel)
            cv_rect(x, y - line_h + 4, w, line_h, lk->sel);
        else if (k.bg >= 0)
            cv_rect(x, y - line_h + 4, w, line_h, ink[k.bg & 15]);
        uint32_t c2 = link ? lk->link : k.fg >= 0 ? (k.bg >= 0 ? ink[k.fg & 15] : k.fg % 16 == 0 ? 0x9a9aa4 : k.fg % 16 == 1 ? usual : cv_mix(ink[k.fg & 15], 0xffffff, lk->light)) : k.bg == 1 ? 0xffffff : usual;
        cv_font(kFontSans, font_size(), k.bold | (k.italic ? 2 : 0));
        cv_text(x, y, run, c2);
        if (link || k.under)
            cv_rect(x, y + 2, w, 1, c2);
        x += w;
        i = e;
    }
}

/* ---- the talk ---- */
static bool with_people(void) { return cur && cur->kind == R_CHANNEL && set.people; }
static int talk_right(void) { return with_people() ? W - PW - 1 : W; }
static int text_x(void) { return X + 8 + (set.stamp ? 44 : 0) + 112; }
static int text_w(void) { return talk_right() - SB - 10 - text_x(); }
static int rows_of(struct ir_line *l)           /* 0: not shown */
{
    if (l->kind == K_COME && (!set.comes || (set.comes == 2 && l->flags & F_QUIET)))
        return 0;
    if (!l->rows) {
        struct look k = { .fg = -1, .bg = -1 };
        int at = 0, len = (int)strlen(l->text), n = 0;
        do {
            at = row_end(l->text, at, text_w(), &k);
            n++;
        } while (at < len);
        l->rows = (int16_t)n;
    }
    return l->rows;
}
static uint32_t first_line(const struct ir_room *r) { return r->total > IR_LINES ? r->total - IR_LINES : 0; }
static int all_rows(void)
{
    int n = 0;
    for (uint32_t i = first_line(cur); i < cur->total; i++)
        n += rows_of(&cur->line[i % IR_LINES]);
    return n;
}
static int see_rows(void) { return (BOTTOM - TOP - 6) / line_h; }
static void scroll_to(int s) { scroll = cur ? MAX(0, MIN(s, all_rows() - see_rows())) : 0; app_dirty = true; }
static bool before(struct place a, struct place b) { return a.line < b.line || (a.line == b.line && a.at < b.at); }
static void clock_words(char *o, int cap, uint32_t t)
{
    int m = (int)(t / 60 % 1440), h = m / 60;
    if (NFClock24())
        ksnprintf(o, (size_t)cap, "%02d:%02d", h, m % 60);
    else
        ksnprintf(o, (size_t)cap, "%d:%02d%c", h % 12 ? h % 12 : 12, m % 60, h < 12 ? 'a' : 'p');
}
static void draw_line(uint32_t n, int y)        /* y: its first row's baseline */
{
    struct ir_line *l = &cur->line[n % IR_LINES];
    char t[80];
    int tx = text_x(), top = TOP + 4, x = X + 8;
    int rows = rows_of(l);
    if (l->kind == K_DAY) {
        int mid = (X + talk_right() - SB) / 2, w;
        if (y < top + 8 || y >= BOTTOM)
            return;
        cv_font(kFontSans, 11, 1);
        w = cv_width(l->text) / 2 + 12;
        cv_rect(X + 12, y - 4, mid - w - X - 12, 1, lk->line);
        cv_rect(mid + w, y - 4, talk_right() - SB - 12 - mid - w, 1, lk->line);
        cv_centre(mid, y, l->text, lk->faint);
        return;
    }
    bool old = l->flags & F_OLD;        /* from the card */
    uint32_t c = l->kind == K_ERROR ? lk->error : l->kind == K_COME ? lk->come : l->kind == K_INFO ? lk->info : l->kind == K_ACTION ? lk->action : l->kind == K_NOTICE ? lk->notice : lk->ink;
    if (old)
        c = cv_mix(c, lk->paper, 90);
    if (l->flags & F_CALLED && cur->kind == R_CHANNEL)
        for (int i = 0; i < rows; i++)
            if (y + i * line_h - line_h + 4 >= top - 2 && y + i * line_h < BOTTOM)
                cv_rect(X, y + (i - 1) * line_h + 4, talk_right() - SB - X, line_h, lk->called);
    if (n == found_line)
        cv_rect(X, MAX(y - line_h + 4, TOP), 3, MIN(rows * line_h, BOTTOM - TOP), 0xe08a18);
    if (y >= top + 8) {
        if (set.stamp) {
            clock_words(t, sizeof t, l->when);
            cv_font(kFontSans, 10, 0);
            cv_text(x, y, t, lk->faint);
        }
        cv_font(kFontSans, font_size(), 1);
        if (l->who[0]) {
            ksnprintf(t, sizeof t, l->kind == K_ACTION ? "\xa5 %s" : l->kind == K_NOTICE ? "-%s-" : "%s", l->who);
            int k = (int)strlen(t);
            while (k > 2 && cv_width(t) > 104)
                t[--k] = 0, t[k - 1] = (char)0xc9;
            cv_text(tx - 10 - cv_width(t), y, t, cv_mix(l->flags & F_MINE ? lk->info : nick_ink(l->who), lk->paper, old ? 90 : 0));
        } else
            cv_text(tx - 18, y, l->kind == K_ERROR ? "!" : "\xa5", l->kind == K_ERROR ? c : lk->line);
    }
    mark_links(&ir_net[cur->net], l->text);
    int from = 0, to = 0, len = (int)strlen(l->text);
    if (selected) {
        struct place a = before(sel_a, sel_b) ? sel_a : sel_b, b = before(sel_a, sel_b) ? sel_b : sel_a;
        if (n >= a.line && n <= b.line)
            from = n == a.line ? a.at : 0, to = n == b.line ? b.at : len;
    }
    struct look k = { .fg = -1, .bg = -1 };
    for (int at = 0, i = 0; i < rows; i++, y += line_h) {
        struct look k0 = k;
        int e = row_end(l->text, at, text_w(), &k);
        if (y >= top + 8 && y < BOTTOM)
            draw_row(l->text, at, e, k0, tx, y, c, true, from, to);
        at = e;
    }
}
static void thumb(int total, int see, int at, int y0, int h, int *y, int *len)          /* at: rows above the view */
{
    *len = total > see ? MAX(24, h * see / total) : h;
    *y = y0 + (total > see ? (h - *len) * at / (total - see) : 0);
}
static void draw_bar(int x, int y0, int h, int total, int see, int at)
{
    int y, len;
    bool dark = view == V_TALK && more.look;
    cv_rect(x, y0, SB, h, dark ? lk->panel : 0xe6e7ee);
    cv_rect(x, y0, 1, h, dark ? lk->line : 0xb8bac8);
    if (total <= see)
        return;
    thumb(total, see, at, y0, h, &y, &len);
    cv_box(x + 2, y + 1, SB - 3, len - 2, 4, 0x6f7390, 0x5f6380);
    cv_box(x + 3, y + 2, SB - 5, len - 4, 3, 0xc6cae4, 0xa6abd0);
}
static void draw_talk(void)
{
    int right = talk_right();
    cv_rect(X, TOP, right - X, BOTTOM - TOP, lk->paper);
    if (!cur) {
        cv_font(kFontSans, 14, 1);
        cv_centre((X + W) / 2, 280, "Not on any network yet", 0x8086a0);
        cv_font(kFontSans, 12, 0);
        cv_centre((X + W) / 2, 304, "Press Networks to choose one.", 0x8086a0);
        return;
    }
    if (scroll && cur->total > cur_total)       /* keep what is being read in its place */
        for (uint32_t i = MAX(cur_total, first_line(cur)); i < cur->total; i++)
            scroll += rows_of(&cur->line[i % IR_LINES]);
    cur_total = cur->total;
    int total = all_rows(), y = BOTTOM - 8 + scroll * line_h;
    scroll = MAX(0, MIN(scroll, total - see_rows()));
    y = BOTTOM - 8 + scroll * line_h;
    if (total < see_rows())
        y = TOP + 6 + total * line_h - 4;       /* a short talk is at the top */
    for (uint32_t n = cur->total; n-- > first_line(cur) && y >= TOP;) {
        int r = rows_of(&cur->line[n % IR_LINES]);
        if (!r)
            continue;
        int first = y - (r - 1) * line_h;
        if (first - line_h < BOTTOM)
            draw_line(n, first);
        if (mark && n == mark && first - line_h + 3 > TOP && first - line_h + 3 < BOTTOM) {
            cv_rect(X + 4, first - line_h + 3, right - SB - X - 8, 1, lk->mark);
            cv_font(kFontSans, 10, 1);
            cv_rect(right - SB - 36, first - line_h - 2, 28, 11, lk->paper);
            cv_text(right - SB - 32, first - line_h + 6, "new", lk->mark);
        }
        y = first - line_h;
    }
    draw_bar(right - SB, TOP, BOTTOM - TOP, total, see_rows(), total - see_rows() - scroll);
    if (scroll) {
        cv_box((X + right - SB) / 2 - 60, BOTTOM - 26, 120, 20, 9, 0x5a62a8, 0x444c90);
        cv_font(kFontSans, 11, 1);
        cv_centre((X + right - SB) / 2, BOTTOM - 12, "Go to the newest", 0xffffff);
    }
}
static bool place_at(int x, int y, struct place *p)            /* the letter under a point of the talk */
{
    if (!cur)
        return false;
    int total = all_rows(), base = total < see_rows() ? TOP + 6 + total * line_h - 4 : BOTTOM - 8 + scroll * line_h;
    if (!total)
        return false;
    uint32_t last = cur->total;
    for (uint32_t n = cur->total; n-- > first_line(cur);) {
        struct ir_line *l = &cur->line[n % IR_LINES];
        int r = rows_of(l), first = base - (r - 1) * line_h;
        if (!r)
            continue;
        if (last == cur->total && y > base + 4) {       /* below everything: the end */
            *p = (struct place){ n, (int)strlen(l->text) };
            return true;
        }
        last = n;
        if (y > first - line_h + 4) {
            int row = MIN((y - (first - line_h + 4)) / line_h, r - 1), at = 0, e = 0;
            struct look k = { .fg = -1, .bg = -1 }, k0 = k;
            for (int i = 0; i <= row; i++)
                at = e, k0 = k, e = row_end(l->text, at, text_w(), &k);
            int px = text_x();
            while (at < e) {
                int c = look_step(&k0, l->text + at);
                if (c) {
                    at += c;
                    continue;
                }
                int w = wide[k0.bold][(uint8_t)l->text[at]];
                if (x < px + (w + 1) / 2)
                    break;
                px += w;
                at++;
            }
            *p = (struct place){ n, at };
            return true;
        }
        base = first - line_h;
    }
    *p = (struct place){ last, 0 };
    return true;
}

/* ---- the rest of the window ---- */
static const char *state_words(const struct ir_net *n)
{
    static const char *const w[] = { "Not connected", "Looking up the server\xc9", "Calling\xc9", "Making the line secure\xc9", "Signing in\xc9", "Connected", "Waiting to try again\xc9" };
    return w[n->state];
}
static void badge(int right, int y, int n, bool hot)
{
    char t[12];
    ksnprintf(t, sizeof t, n > 99 ? "99+" : "%d", n);
    cv_font(kFontSans, 10, 1);
    int w = MAX(cv_width(t) + 9, 17);
    cv_box(right - w, y, w, 13, 6, hot ? 0xe85a48 : 0x9aa0bc, hot ? 0xc83828 : 0x848aa8);
    cv_text(right - w + (w - cv_width(t)) / 2, y + 10, t, 0xffffff);
}
static int tree_see(void) { return (H - FOOT - 72 - 8) / TREE; }
static void draw_tree(void)
{
    cv_rect(0, 0, LW, H - FOOT, 0xe8eaf2);
    cv_rect(LW, 0, 1, H - FOOT, 0xa4a8ba);
    tree_top = MAX(0, MIN(tree_top, ir_rooms - tree_see()));
    for (int i = tree_top; i < ir_rooms && i < tree_top + tree_see(); i++) {
        const struct ir_room *r = ir_room[i];
        const struct ir_net *n = &ir_net[r->net];
        int y = 8 + (i - tree_top) * TREE;
        bool on = r == cur && view == V_TALK, gone = n->state != IR_ON || (r->kind == R_CHANNEL && !r->joined);
        if (on)
            cv_box(4, y, LW - 8, TREE, 4, 0x5f6cc0, 0x4450a0);
        if (r->kind == R_SERVER) {
            uint32_t a = n->state == IR_ON ? 0x5cd468 : n->state ? 0xffd45c : 0xc4c6d0, b = n->state == IR_ON ? 0x1f9438 : n->state ? 0xd8941c : 0x9c9eaa;
            cv_disc(15, y + 9, 5, on ? 0xffffff : cv_mix(b, 0, 60), on ? 0xffffff : cv_mix(b, 0, 60));
            cv_disc(15, y + 9, 4, a, b);
        }
        cv_font(kFontSans, 12, r->kind == R_SERVER || r->unread);
        int right = LW - 10;
        if (r->unread && r->kind != R_SERVER)
            right -= 30;
        const char *s = r->kind == R_SERVER ? n->set.name[0] ? n->set.name : n->set.host : r->shown;
        int x = r->kind == R_SERVER ? 26 : 28;
        if (r->kind == R_PERSON) {      /* a head and shoulders */
            uint32_t c = on ? 0xdfe3ff : 0x8a90b0;
            cv_disc(33, y + 6, 3, c, c);
            cv_box(28, y + 10, 11, 6, 3, c, c);
            x = 43;
        }
        fit(x, y + 14, right - x, s, on ? 0xffffff : gone && r->kind != R_SERVER ? 0x9a9eb0 : 0x20222e);
        if (r->unread && r->kind != R_SERVER)
            badge(LW - 10, y + 3, r->unread, r->called > 0);
        else if (r->quiet) {            /* a moon: quiet here */
            uint32_t c = on ? 0xffffff : 0x9aa0bc, b = on ? 0x5260b2 : 0xe8eaf2;
            cv_disc(LW - 17, y + 9, 5, c, c);
            cv_disc(LW - 14, y + 7, 4, b, b);
        }
    }
    cv_rect(0, H - FOOT - 66, LW, 1, 0xc4c8d8);
}
static void draw_people(void)
{
    int x = W - PW, h = BOTTOM - TOP - 34, see = h / PROW;
    char t[80];
    const struct ir_net *n = &ir_net[cur->net];
    cv_rect(x - 1, TOP, 1, BOTTOM - TOP, lk->line);
    cv_rect(x, TOP, PW, BOTTOM - TOP, lk->panel);
    people_top = MAX(0, MIN(people_top, cur->people - see));
    for (int i = people_top; i < cur->people && i < people_top + see; i++) {
        const struct ir_person *p = &cur->who[i];
        int y = TOP + 4 + (i - people_top) * PROW, s = ir_sign(n, p->modes);
        bool on = chosen[0] && !ir_cmp(n, chosen, p->nick);
        if (on)
            cv_rect(x, y, PW - (cur->people > see ? SB : 0), PROW, lk->sel);
        if (s) {
            uint32_t c = s == '+' ? 0x4a78d8 : s == '%' ? 0x9a62d0 : 0xd8901c;
            cv_disc(x + 11, y + 8, 5, cv_mix(c, 0xffffff, 60), c);
            cv_font(kFontSans, 10, 1);
            char g[2] = { (char)s, 0 };
            cv_centre(x + 11, y + 12, s == '@' ? "o" : g, 0xffffff);
        }
        ir_show(t, sizeof t, p->nick);
        cv_font(kFontSans, 12, 0);
        fit(x + 21, y + 12, PW - 24 - (cur->people > see ? SB : 0), t, p->away ? lk->away : lk->person);
    }
    if (cur->people > see)
        draw_bar(W - SB, TOP, h + 2, cur->people, see, people_top);
    cv_rect(x, BOTTOM - 32, PW, 1, lk->line);
}
static void draw_input(bool front)
{
    static char a[1200];
    int y = BOTTOM, x = X + 8, w = W - X - 16;
    bar(X, y, W - X, INH);
    cv_rect(X, y, W - X, 1, 0xa4a8ba);
    cv_rect(x, y + 6, w, INH - 12, front && !finding ? 0x3a3a9a : 0x7a7a88);
    cv_rect(x + 1, y + 7, w - 2, INH - 14, lk->paper);
    if (!in.n) {
        cv_font(kFontSans, 12, 0);
        ksnprintf(a, sizeof a, !cur ? " " : cur->kind == R_SERVER ? "Type a command, such as /join #room or /help" : "Say something in %s", cur ? cur->shown : "");
        cv_text(x + 8, y + 23, a, lk->faint);
    }
    struct look k = { .fg = -1, .bg = -1 };
    int upto = 0, start = 0;
    for (int i = 0; i < in.at;) {       /* the text slides so that the caret shows */
        int c = look_step(&k, typed + i);
        if (c && i + c > in.at)
            break;
        upto += c ? 0 : wide[k.bold][(uint8_t)typed[i]];
        i += c ? c : 1;
    }
    k = (struct look){ .fg = -1, .bg = -1 };
    while (upto > w - 24 && typed[start]) {
        int c = look_step(&k, typed + start);
        upto -= c ? 0 : wide[k.bold][(uint8_t)typed[start]];
        start += c ? c : 1;
    }
    struct look k0 = k;
    int e = start, room = w - 18;
    while (typed[e]) {
        int c = look_step(&k, typed + e);
        room -= c ? 0 : wide[k.bold][(uint8_t)typed[e]];
        if (room < 0)
            break;
        e += c ? c : 1;
    }
    draw_row(typed, start, e, k0, x + 8, y + 23, lk->ink, false, MIN(in.at, in.from), MAX(in.at, in.from));
    if (front && !finding && in.at == in.from)
        cv_rect(x + 8 + upto, y + 10, 1, INH - 20, lk->ink);
}
static void draw_head(void)
{
    bar(X, 0, W - X, TOP - 1);
    cv_rect(X, TOP - 1, W - X, 1, 0xa4a8ba);
    if (!cur)
        return;
    const struct ir_net *n = &ir_net[cur->net];
    char t[IR_TEXT];
    cv_font(kFontSans, 14, 1);
    fit(X + 12, 20, 420, cur->kind == R_SERVER ? n->title[0] ? n->title : n->set.name : cur->shown, 0x20222e);
    int x = X + 20 + MIN(cv_width(cur->kind == R_SERVER ? n->title[0] ? n->title : n->set.name : cur->shown), 420);
    cv_font(kFontSans, 11, 0);
    if (cur->kind == R_CHANNEL && cur->joined && n->state == IR_ON)
        ksnprintf(t, sizeof t, "%d %s%s%s", cur->people, cur->people == 1 ? "person" : "people", cur->modes[0] ? ", +" : "", cur->modes);
    else
        ksnprintf(t, sizeof t, "%s", cur->kind == R_CHANNEL && n->state == IR_ON ? "You aren't in this room" : cur->kind == R_PERSON ? "Only the two of you" : state_words(n));
    fit(x, 20, W - 220 - x, t, 0x7a7e92);
    if (cur->kind == R_CHANNEL) {
        ir_plain(t, sizeof t, cur->topic);
        fit(X + 12, 38, W - X - 24, t[0] ? t : "No topic", t[0] ? 0x44485c : 0xa4a8b8);
    } else if (cur->kind == R_SERVER) {
        ksnprintf(t, sizeof t, "%s, port %d, %s", n->host[0] ? n->host : n->set.host, n->port ? n->port : n->set.tls ? 6697 : 6667, n->set.tls ? "a secure line" : "not a secure line");
        fit(X + 12, 38, W - X - 24, t, 0x44485c);
    }
    cv_font(kFontSans, 12, 0);
    app_field_draw(&find_field, W - 192, 5, 180, 20, finding);
    if (!find[0] && !finding)
        cv_text(W - 184, 20, "Find", 0xa4a6b4);
}
static void draw_foot(void)
{
    char t[260];
    const struct ir_net *n = cur ? &ir_net[cur->net] : NULL;
    bar(0, H - FOOT, W, FOOT);
    cv_rect(0, H - FOOT, W, 1, 0x9a9cac);
    cv_font(kFontSans, 11, 0);
    if (status[0])
        ksnprintf(t, sizeof t, "%s", status);
    else if (!n)
        ksnprintf(t, sizeof t, "Party Line");
    else if (n->state != IR_ON)
        ksnprintf(t, sizeof t, "%s: %s", n->set.name, state_words(n));
    else {
        char w[60];
        ir_show(w, sizeof w, n->nick);
        ksnprintf(t, sizeof t, "You are %s%s on %s.", w, n->away ? " (away)" : "", n->title[0] ? n->title : n->set.name);
        if (n->lag >= 0)
            ksnprintf(t + strlen(t), sizeof t - strlen(t), " It answers in %d.%d s.", n->lag / 60, n->lag % 60 / 6);
        if (n->secure)
            ksnprintf(t + strlen(t), sizeof t - strlen(t), " The line is secure.");
    }
    fit(12, H - 7, W - 24, t, 0x44465a);
}

/* ---- the networks ---- */
enum { N_NAME, N_HOST, N_NICK, N_ACCOUNT, N_PASS, N_SERVER, N_REAL, N_JOIN, N_RUN, N_FIELDS };
static struct ir_conf form;
static int form_at = -1, focus;         /* which network the form is for */
static struct app_field f_field[N_FIELDS], w_field[2];
static const char *const f_name[N_FIELDS] = { "Name:", "Server:", "Nickname:", "Account:", "Password:", "Server password:", "Real name:", "Rooms to join:", "Commands first:" };
static const char *const f_tip[N_FIELDS] = {
    "", "Its address, and a port after a colon if it needs one", "What the others call you", "Only if you have registered one; empty: the nickname",
    "Your account's", "Most servers have none; bouncers do", "Anything, or nothing: anybody can see it", "#one, #two: when it connects", "Separated by semicolons, as you would type them with /raw",
};
static const struct { const char *name, *host; int tls; } presets[7] = {
    { "Libera.Chat", "irc.libera.chat:6697", 1 }, { "OFTC", "irc.oftc.net:6697", 1 }, { "EFnet", "irc.efnet.org:6667", 0 }, { "Undernet", "irc.undernet.org:6667", 0 },
    { "hackint", "irc.hackint.org:6697", 1 }, { "Rizon", "irc.rizon.net:6697", 1 }, { "DALnet", "irc.dal.net:6697", 1 },
};
static void save(void)
{
    static struct ir_conf keep[IR_NETS];
    set.magic = MAGIC;
    memcpy(set.words, ir_words, sizeof set.words);
    memcpy(set.ignored, ir_ignored, sizeof set.ignored);
    for (int i = 0; i < IR_NETS; i++) {
        set.net[i] = keep[i] = ir_net[i].set;
        if (!set.net[i].keep) {
            memset(set.net[i].pass, 0, sizeof set.net[i].pass);
            memset(set.net[i].server_pass, 0, sizeof set.net[i].server_pass);
        }
    }
    app_save("Party Line", &set, sizeof set);
    memset(set.net, 0, sizeof set.net);
    memset(keep, 0, sizeof keep);
}
static void form_fields(void)
{
    char *s[N_FIELDS] = { form.name, form.host, form.nick, form.account, form.pass, form.server_pass, form.real, form.join, form.run };
    int cap[N_FIELDS] = { sizeof form.name, sizeof form.host, sizeof form.nick, sizeof form.account, sizeof form.pass, sizeof form.server_pass, sizeof form.real, sizeof form.join, sizeof form.run };
    for (int i = 0; i < N_FIELDS; i++)
        f_field[i] = (struct app_field){ s[i], cap[i], (int)strlen(s[i]) };
}
static void preset(int i)
{
    ksnprintf(form.name, sizeof form.name, "%s", presets[i].name);
    ksnprintf(form.host, sizeof form.host, "%s", presets[i].host);
    form.tls = presets[i].tls;
    form_fields();
}
static void form_open(int i)
{
    form_at = i;
    form = ir_net[i].set;
    note[0] = 0;
    bad_note = false;
    if (!form.used) {
        memset(&form, 0, sizeof form);
        form.used = form.at_start = form.keep = 1;
        for (int k = 0; k < IR_NETS; k++)
            if (ir_net[k].set.used && !form.nick[0])
                ksnprintf(form.nick, sizeof form.nick, "%s", ir_net[k].set.nick);
        preset(0);
        ksnprintf(note, sizeof note, "A new network. Choose one of these, or type another server's address. Then choose a nickname and press Connect.");
    }
    form_fields();
    focus = form.nick[0] ? N_JOIN : N_NICK;
    view = V_NETS;
    app_dirty = true;
}
static bool form_keep(void)             /* into the network; false: something is missing */
{
    if (form_at < 0)
        return true;
    char w[100];
    ir_word(form.nick, w, sizeof w);
    ksnprintf(form.nick, sizeof form.nick, "%s", w);
    ir_word(form.host, w, sizeof w);
    ksnprintf(form.host, sizeof form.host, "%s", w);
    form_fields();
    const char *why = !form.host[0] ? "The server's address is missing." : !form.nick[0] ? "Choose a nickname first." : form.nick[0] >= '0' && form.nick[0] <= '9' ? "A nickname can't begin with a figure." : NULL;
    if (why) {
        ksnprintf(note, sizeof note, "%s", why);
        bad_note = true;
        focus = form.host[0] ? N_NICK : N_HOST;
        return false;
    }
    if (!form.name[0])
        ml_copy(form.name, sizeof form.name, form.host, 31);
    struct ir_net *n = &ir_net[form_at];
    n->set = form;
    if (n->state == IR_OFF)
        ksnprintf(n->title, sizeof n->title, "%s", form.name);
    ir_open(n, R_SERVER, "");
    save();
    return true;
}
static int nets(void) { int k = 0; for (int i = 0; i < IR_NETS; i++) k += ir_net[i].set.used != 0; return k; }
static void draw_nets(bool front)
{
    cv_rect(X, 0, W - X, H - FOOT, 0xf4f5fa);
    bar(X, 0, W - X, 40);
    cv_rect(X, 39, W - X, 1, 0xa4a8ba);
    cv_font(kFontSans, 14, 1);
    cv_text(X + 16, 25, "Networks", 0x20222e);
    int y = 52;
    for (int i = 0; i < IR_NETS; i++) {
        if (!ir_net[i].set.used && i != form_at)
            continue;
        if (i == form_at)
            cv_box(X + 12, y, 160, 22, 4, 0x5f6cc0, 0x4450a0);
        cv_font(kFontSans, 12, 1);
        const char *s = i == form_at ? form.name : ir_net[i].set.name;
        fit(X + 22, y + 15, 140, s[0] ? s : "A new one", i == form_at ? 0xffffff : 0x20222e);
        y += 24;
    }
    cv_rect(X + 184, 40, 1, H - FOOT - 40, 0xd0d3e0);
    if (form_at < 0)
        return;
    int x = X + 200;
    cv_font(kFontSans, 12, 0);
    static char t[260];
    if (note[0]) {                      /* in two lines at the most */
        struct look k = { .fg = -1, .bg = -1 };
        int size = set.size, e;
        set.size = 1;
        ksnprintf(t, sizeof t, "%s", note);
        e = line_h == 17 ? row_end(t, 0, W - x - 16, &k) : MIN((int)strlen(t), 80);
        set.size = size;
        char a[260];
        ml_copy(a, sizeof a, t, e);
        cv_text(x, 60, a, bad_note ? 0xb02a20 : 0x44485c);
        fit(x, 76, W - x - 16, t + e, bad_note ? 0xb02a20 : 0x44485c);
    }
    for (int i = 0; i < N_FIELDS; i++) {
        int fy = 122 + i * 44;
        cv_font(kFontSans, 12, 0);
        cv_text(x + 108 - cv_width(f_name[i]), fy + 16, f_name[i], 0x20222e);
        if ((i == N_PASS || i == N_SERVER)) {
            static char dots[128];
            int n = (int)strlen(f_field[i].s);
            memset(dots, 0xa5, (size_t)n);
            dots[n] = 0;
            struct app_field f = { dots, 128, f_field[i].caret };
            app_field_draw(&f, x + 116, fy, 300, 23, front && focus == i);
        } else
            app_field_draw(&f_field[i], x + 116, fy, i == N_JOIN || i == N_RUN ? W - x - 132 : 300, 23, front && focus == i);
        cv_font(kFontSans, 10, 0);
        cv_text(x + 118, fy + 35, f_tip[i], 0x8a8ea0);
    }
}

/* ---- the rooms of a network ---- */
static void filter_list(void)
{
    list_n = 0;
    for (int i = 0; i < ir_listed; i++) {
        bool ok = !filter[0];
        for (const char *s = ir_list[i].name; !ok && *s; s++)
            ok = ml_begins(s, filter);
        for (const char *s = ir_list[i].topic; !ok && *s; s++)
            ok = ml_begins(s, filter);
        if (ok)
            list_row[list_n++] = (int16_t)i;
    }
    list_at = -1;
}
enum { LTOP = 66, LROW = 18 };
#define LSEE ((H - FOOT - 44 - LTOP) / LROW)
static void draw_list(bool front)
{
    char t[120];
    struct ir_net *n = ir_list_net >= 0 ? &ir_net[ir_list_net] : NULL;
    cv_rect(X, 0, W - X, H - FOOT, 0xffffff);
    bar(X, 0, W - X, 40);
    cv_font(kFontSans, 14, 1);
    ksnprintf(t, sizeof t, "Rooms on %s", n ? n->title : "?");
    fit(X + 14, 25, 300, t, 0x20222e);
    cv_font(kFontSans, 12, 0);
    ksnprintf(t, sizeof t, n && n->listing ? "Fetching\xc9 %d" : ir_listed == IR_LIST ? "The %d fullest" : "%d", ir_listed);
    cv_text(X + 330, 25, t, 0x7a7e92);
    app_field_draw(&filter_field, W - 232, 9, 220, 22, front);
    if (!filter[0])
        cv_text(W - 224, 25, "Find a name or a topic", 0xa4a6b4);
    bar(X, 40, W - X, 22);
    cv_rect(X, 61, W - X, 1, 0xb8bac8);
    cv_font(kFontSans, 11, 1);
    cv_text(X + 14, 55, "Room", 0x44485c);
    cv_text(X + 196, 55, "People", 0x44485c);
    cv_text(X + 250, 55, "Topic", 0x44485c);
    list_top = MAX(0, MIN(list_top, list_n - LSEE));
    for (int i = list_top; i < list_n && i < list_top + LSEE; i++) {
        const struct ir_listed *l = &ir_list[list_row[i]];
        int y = LTOP + (i - list_top) * LROW;
        if (i == list_at)
            cv_rect(X, y, W - X - SB, LROW, 0xc8d6fa);
        else if (i & 1)
            cv_rect(X, y, W - X - SB, LROW, 0xf5f7fc);
        ir_show(t, sizeof t, l->name);
        cv_font(kFontSans, 12, 1);
        fit(X + 14, y + 13, 170, t, 0x20222e);
        cv_font(kFontSans, 12, 0);
        ksnprintf(t, sizeof t, "%d", l->users);
        cv_text(X + 236 - cv_width(t), y + 13, t, 0x55607a);
        fit(X + 250, y + 13, W - X - 250 - SB - 8, l->topic, 0x44485c);
    }
    draw_bar(W - SB, 62, H - FOOT - 40 - 62, list_n, LSEE, list_top);
    cv_rect(X, H - FOOT - 40, W - X, 1, 0xc0c4d4);
    cv_rect(X, H - FOOT - 39, W - X, 39, 0xf0f1f6);
}
static void draw_prefs(bool front)
{
    cv_rect(X, 0, W - X, H - FOOT, 0xf4f5fa);
    bar(X, 0, W - X, 40);
    cv_rect(X, 39, W - X, 1, 0xa4a8ba);
    cv_font(kFontSans, 14, 1);
    cv_text(X + 16, 25, "Preferences", 0x20222e);
    cv_font(kFontSans, 12, 1);
    cv_text(X + 24, 72, "Words that call you", 0x20222e);
    cv_text(X + 24, 146, "People you don't hear", 0x20222e);
    cv_text(X + 24, 220, "The talk", 0x20222e);
    cv_text(X + 24, 356, "Letters", 0x20222e);
    cv_text(X + 340, 220, "Show who comes and goes", 0x20222e);
    cv_text(X + 340, 322, "The look", 0x20222e);
    cv_font(kFontSans, 12, 0);
    app_field_draw(&w_field[0], X + 24, 80, MIN(640, W - X - 48), 23, front && focus == 0);
    app_field_draw(&w_field[1], X + 24, 154, MIN(640, W - X - 48), 23, front && focus == 1);
    cv_font(kFontSans, 10, 0);
    cv_text(X + 26, 116, "Besides your nickname, with commas between them. You hear a sound, and the line is marked.", 0x8a8ea0);
    cv_text(X + 26, 190, "Nicknames, or masks such as *!*@example.org, with blanks between them.", 0x8a8ea0);
}

/* ---- what was said to you, and your friends ---- */
enum { CROW = 40, FROW = 26 };
#define CSEE ((H - FOOT - 40 - 44) / CROW)
#define FSEE ((H - FOOT - 40 - 84) / FROW)
static void page(const char *title, const char *words)
{
    cv_rect(X, 0, W - X, H - FOOT, 0xffffff);
    bar(X, 0, W - X, 40);
    cv_rect(X, 39, W - X, 1, 0xa4a8ba);
    cv_font(kFontSans, 14, 1);
    cv_text(X + 14, 25, title, 0x20222e);
    int x = X + 28 + cv_width(title);
    cv_font(kFontSans, 11, 0);
    fit(x, 25, W - x - 12, words, 0x7a7e92);
    cv_rect(X, H - FOOT - 40, W - X, 1, 0xc0c4d4);
    cv_rect(X, H - FOOT - 39, W - X, 39, 0xf0f1f6);
}
static void draw_calls(void)
{
    char t[200], w[16];
    page("For You", "Everything said to you, wherever it was. Double-click to go there.");
    if (!more.calls) {
        cv_font(kFontSans, 13, 0);
        cv_centre((X + W) / 2, 200, "Nobody has called you yet.", 0x8086a0);
    }
    calls_top = MAX(0, MIN(calls_top, more.calls - CSEE));
    for (int i = calls_top; i < more.calls && i < calls_top + CSEE; i++) {
        const struct call *c = &more.call[i];
        int y = 42 + (i - calls_top) * CROW, right = W - SB - 12;
        if (i == call_at)
            cv_rect(X, y, W - X - SB, CROW, 0xc8d6fa);
        else if (i & 1)
            cv_rect(X, y, W - X - SB, CROW, 0xf5f7fc);
        cv_font(kFontSans, 11, 0);
        clock_words(w, sizeof w, c->when);
        if (c->when / 86400 != NFClockNow() / 86400) {
            char d[60];
            ir_day_words(d, sizeof d, c->when);
            int k = (int)strlen(d);
            d[k > 5 ? k - 5 : k] = 0;   /* without the year */
            ksnprintf(t, sizeof t, "%s, %s", d, w);
        } else
            ksnprintf(t, sizeof t, "%s", w);
        right -= cv_width(t);
        cv_text(right, y + 16, t, 0x8a8ea0);
        cv_font(kFontSans, 12, 1);
        uint32_t ink1 = nick_ink(c->who);
        cv_text(X + 14, y + 16, c->who, more.look ? 0x2f55b8 : ink1);
        int x = X + 14 + cv_width(c->who);
        cv_font(kFontSans, 11, 0);
        if (strcmp(c->room, c->who))
            ksnprintf(t, sizeof t, "in %s, %s", c->room, c->net);
        else
            ksnprintf(t, sizeof t, "to you alone, %s", c->net);
        fit(x + 8, y + 16, right - x - 20, t, 0x7a7e92);
        cv_font(kFontSans, 12, 0);
        fit(X + 14, y + 32, W - X - SB - 28, c->text, 0x20222e);
    }
    draw_bar(W - SB, 40, H - FOOT - 80, more.calls, CSEE, calls_top);
}
static void draw_pals(bool front)
{
    char t[200], w[60];
    page("Friends", "You are told when they come, on every network you are on.");
    app_field_draw(&pal_field, X + 14, 50, 214, 23, front);
    cv_font(kFontSans, 12, 0);
    if (!pal_name[0])
        cv_text(X + 22, 66, "A nickname to add", 0xa4a6b4);
    cv_rect(X, 82, W - X, 1, 0xd4d7e4);
    if (!ir_pals) {
        cv_font(kFontSans, 13, 0);
        cv_centre((X + W) / 2, 220, "Nobody yet. Add a name here, or choose A Friend in the Person menu.", 0x8086a0);
    }
    pals_top = MAX(0, MIN(pals_top, ir_pals - FSEE));
    for (int i = pals_top; i < ir_pals && i < pals_top + FSEE; i++) {
        const struct ir_pal *p = &ir_pal[i];
        int y = 84 + (i - pals_top) * FROW;
        if (i == pal_at)
            cv_rect(X, y, W - X - SB, FROW, 0xc8d6fa);
        uint32_t c = p->here ? 0x1f9438 : 0xa4a8b8;
        cv_disc(X + 22, y + 13, 5, cv_mix(c, 0xffffff, 110), c);
        ir_show(w, sizeof w, p->nick);
        cv_font(kFontSans, 12, 1);
        cv_text(X + 36, y + 17, w, p->here ? 0x20222e : 0x8a8ea0);
        t[0] = 0;
        for (int k = 0; k < IR_NETS; k++)
            if (p->here >> k & 1) {
                ir_cat(t, sizeof t, t[0] ? ", " : "on ");
                ir_cat(t, sizeof t, ir_net[k].title);
            }
        cv_font(kFontSans, 11, 0);
        fit(X + 220, y + 17, W - X - SB - 230, t[0] ? t : p->known ? "not here" : "not connected", 0x7a7e92);
    }
    draw_bar(W - SB, 83, H - FOOT - 123, ir_pals, FSEE, pals_top);
}

/* ---- buttons ---- */
static void buttons(void)
{
    app_nbuttons = 0;
    struct ir_net *n = cur ? &ir_net[cur->net] : NULL;
    app_add_button(B_NETS, B_PUSH, 8, H - FOOT - 58, 82, 23, "Networks\xc9");
    app_add_button(B_ROOMS, B_PUSH, 94, H - FOOT - 58, 82, 23, "Room List");
    app_add_button(B_CALLS, B_PUSH, 8, H - FOOT - 31, 82, 23, "For You");
    app_add_button(B_PALS, B_PUSH, 94, H - FOOT - 31, 82, 23, "Friends");
    app_button(B_ROOMS)->off = !n || n->state != IR_ON;
    if (view == V_TALK && with_people()) {
        app_add_button(B_CHAT, B_PUSH, W - PW + 6, BOTTOM - 27, 68, 22, "Chat");
        app_add_button(B_WHOIS, B_PUSH, W - PW + 78, BOTTOM - 27, 68, 22, "Who Is");
        app_button(B_CHAT)->off = app_button(B_WHOIS)->off = !chosen[0];
    } else if (view == V_NETS) {
        int x = X + 200;
        app_add_button(B_ADD, B_PUSH, X + 12, H - FOOT - 38, 74, 24, "Add");
        app_add_button(B_REMOVE, B_PUSH, X + 96, H - FOOT - 38, 74, 24, "Remove");
        app_button(B_ADD)->off = nets() == IR_NETS || (form_at >= 0 && !ir_net[form_at].set.used);
        app_button(B_REMOVE)->off = form_at < 0 || !ir_net[form_at].set.used;
        if (form_at >= 0) {
            for (int i = 0; i < 7 && !ir_net[form_at].set.used; i++)
                app_add_button(B_PRESET + i, B_PUSH, x + (i ? 22 + i * 75 : 6), 88, i ? 70 : 86, 23, presets[i].name);
            app_add_button(B_TLS, B_CHECK, x + 426, 122 + 44, 124, 22, "Secure (TLS)");
            app_add_button(B_KEEP, B_CHECK, x + 426, 122 + 44 * 4, 124, 22, "Keep on the card");
            app_add_button(B_START, B_CHECK, x + 116, 122 + 44 * 9, 300, 22, "Connect when Party Line opens");
            app_button(B_TLS)->on = form.tls;
            app_button(B_KEEP)->on = form.keep;
            app_button(B_START)->on = form.at_start;
            app_add_button(B_GO, B_PUSH, W - 226, H - FOOT - 38, 104, 24, ir_net[form_at].state ? "Reconnect" : "Connect");
        }
        app_add_button(B_DONE, B_PUSH, W - 112, H - FOOT - 38, 96, 24, "Done");
    } else if (view == V_LIST) {
        app_add_button(B_REFRESH, B_PUSH, X + 12, H - FOOT - 32, 100, 24, "Fetch Again");
        app_add_button(B_JOINIT, B_PUSH, W - 226, H - FOOT - 32, 104, 24, "Join");
        app_add_button(B_DONE, B_PUSH, W - 112, H - FOOT - 32, 96, 24, "Done");
        app_button(B_JOINIT)->off = list_at < 0 || list_at >= list_n;
        app_button(B_REFRESH)->off = ir_list_net < 0 || ir_net[ir_list_net].listing || ir_net[ir_list_net].state != IR_ON;
    } else if (view == V_CALLS) {
        app_add_button(B_FORGET, B_PUSH, X + 12, H - FOOT - 32, 100, 24, "Forget All");
        app_button(B_FORGET)->off = !more.calls;
        app_add_button(B_DONE, B_PUSH, W - 112, H - FOOT - 32, 96, 24, "Done");
    } else if (view == V_PALS) {
        bool one = pal_at >= 0 && pal_at < ir_pals;
        app_add_button(B_PALADD, B_PUSH, X + 236, 50, 70, 24, "Add");
        app_button(B_PALADD)->off = !pal_name[0];
        app_add_button(B_PALCHAT, B_PUSH, X + 12, H - FOOT - 32, 80, 24, "Chat");
        app_add_button(B_PALWHO, B_PUSH, X + 100, H - FOOT - 32, 80, 24, "Who Is");
        app_add_button(B_PALOUT, B_PUSH, X + 188, H - FOOT - 32, 80, 24, "Remove");
        app_button(B_PALCHAT)->off = app_button(B_PALWHO)->off = !one || !ir_pal[pal_at].here;
        app_button(B_PALOUT)->off = !one;
        app_add_button(B_DONE, B_PUSH, W - 112, H - FOOT - 32, 96, 24, "Done");
    } else if (view == V_PREFS) {
        static const char *const who[3] = { "Nobody", "Everybody", "Only those who have been talking" }, *const look[3] = { "Paper", "Evening", "Green screen" };
        app_add_button(B_STAMP, B_CHECK, X + 24, 230, 290, 22, "Show the time of each line");
        app_add_button(B_PEOPLE, B_CHECK, X + 24, 254, 290, 22, "Show the people in a room");
        app_add_button(B_SOUND, B_CHECK, X + 24, 278, 290, 22, "A sound when somebody calls you");
        app_add_button(B_WORDS, B_CHECK, X + 24, 302, 290, 22, "Remember what was said, on the card");
        app_button(B_WORDS)->on = !more.forget;
        for (int i = 0; i < 3; i++) {
            app_add_button(B_ALL + i, B_RADIO, X + 340, 230 + i * 24, 230, 22, who[(i + 1) % 3]);
            app_add_button(B_PAPER + i, B_RADIO, X + 340, 332 + i * 24, 200, 22, look[i]);
        }
        app_button(B_ALL + (set.comes + 2) % 3)->on = true;
        app_button(B_PAPER + more.look)->on = true;
        app_add_button(B_SMALL, B_RADIO, X + 24, 368, 80, 22, "Small");
        app_add_button(B_MIDDLE, B_RADIO, X + 114, 368, 80, 22, "Medium");
        app_add_button(B_LARGE, B_RADIO, X + 214, 368, 80, 22, "Large");
        app_button(B_STAMP)->on = set.stamp;
        app_button(B_PEOPLE)->on = set.people;
        app_button(B_SOUND)->on = set.sound;
        app_button(B_SMALL + MIN(MAX(set.size, 0), 2))->on = true;
        app_add_button(B_DONE, B_PUSH, W - 112, H - FOOT - 38, 96, 24, "Done");
    }
}
static void draw(void)
{
    bool front = FrontWindow() == app_win;
    if (view == V_TALK) {
        draw_talk();
        if (with_people())
            draw_people();
        draw_head();                    /* over what the talk's first row leaves above it */
        draw_input(front);
    } else if (view == V_NETS)
        draw_nets(front);
    else if (view == V_LIST)
        draw_list(front);
    else if (view == V_CALLS)
        draw_calls();
    else if (view == V_PALS)
        draw_pals(front);
    else
        draw_prefs(front);
    draw_tree();
    draw_foot();
    buttons();
    app_draw_buttons();
    if (calls_new)
        badge(94, H - FOOT - 36, calls_new, true);
    int here = 0;
    for (int i = 0; i < ir_pals; i++)
        here += ir_pal[i].here != 0;
    if (here)
        badge(180, H - FOOT - 36, here, false);
}

/* ---- what was said, on the card (Preferences > Party Line Talk) ----
 * "PLT2", then for each room: its network's name and its own (32 and IR_NAME
 * bytes), whether it is quiet, how many bytes of lines follow; a line is its
 * time, kind and flags, and two strings. */
enum { TALK_CAP = 2 << 20, TALK_LINES = 150 };
struct kept_room { char net[32], name[IR_NAME]; int32_t quiet, bytes; };
static uint8_t *kept;
static int kept_n;
static bool talk_kept(const struct ir_room *r)
{
    int k = (int)strlen(r->shown);      /* not what is said to NickServ and the like */
    return r->kind != R_SERVER && ir_net[r->net].set.used && (r->kind == R_CHANNEL || k < 4 || !ml_is(r->shown + k - 4, "serv"));
}
static void keep_talk(void)             /* into memory: the rooms there are, then the others from before */
{
    uint8_t *b = ir_alloc(TALK_CAP);
    int n = 4;
    if (!b)
        return;
    memcpy(b, "PLT2", 4);
    for (int i = 0; i < ir_rooms; i++) {
        struct ir_room *r = ir_room[i];
        struct kept_room h = { .quiet = r->quiet };
        if (!talk_kept(r) || n + (int)sizeof h > TALK_CAP)
            continue;
        ksnprintf(h.net, sizeof h.net, "%s", ir_net[r->net].set.name);
        ksnprintf(h.name, sizeof h.name, "%s", r->name);
        int at = n + (int)sizeof h, m = at, left = TALK_LINES;
        uint32_t from = r->total;
        while (from > first_line(r) && left) {
            const struct ir_line *l = &r->line[--from % IR_LINES];
            left -= l->kind == K_SAY || l->kind == K_ACTION || l->kind == K_NOTICE;
        }
        for (; from < r->total && !more.forget; from++) {
            const struct ir_line *l = &r->line[from % IR_LINES];
            int a = (int)strlen(l->who) + 1, c = (int)strlen(l->text) + 1;
            if (l->kind != K_SAY && l->kind != K_ACTION && l->kind != K_NOTICE && l->kind != K_DAY)
                continue;
            if (m + 6 + a + c > TALK_CAP)
                break;
            memcpy(b + m, &l->when, 4);
            b[m + 4] = l->kind, b[m + 5] = l->flags;
            memcpy(b + m + 6, l->who, (size_t)a);
            memcpy(b + m + 6 + a, l->text, (size_t)c);
            m += 6 + a + c;
        }
        h.bytes = m - at;
        memcpy(b + n, &h, sizeof h);
        n = m;
    }
    for (int at = 4; at + (int)sizeof(struct kept_room) <= kept_n;) {
        struct kept_room h;
        memcpy(&h, kept + at, sizeof h);
        bool open = false;
        for (int i = 0; i < ir_rooms; i++)
            open = open || (ir_room[i]->kind != R_SERVER && !strcmp(ir_net[ir_room[i]->net].set.name, h.net) && !strcmp(ir_room[i]->name, h.name));
        int all = (int)sizeof h + h.bytes;
        if (more.forget)
            h.bytes = 0, memcpy(kept + at, &h, sizeof h);
        if (!open && (h.bytes || h.quiet) && n + (int)sizeof h + h.bytes <= TALK_CAP / 2) {
            memcpy(b + n, kept + at, sizeof h + (size_t)h.bytes);
            n += (int)sizeof h + h.bytes;
        }
        at += all;
    }
    ir_free(kept);
    kept = ir_alloc((size_t)n);
    kept_n = kept ? n : 0;
    if (kept)
        memcpy(kept, b, (size_t)n);
    ir_free(b);
}
static void load_talk(void)
{
    kept = ir_alloc(TALK_CAP);
    int n = kept ? app_load("Party Line Talk", kept, TALK_CAP) : 0, at = 4;
    if (n >= 4 && kept[0] == 'P' && kept[1] == 'L' && kept[2] == 'T' && kept[3] == '2')
        while (at + (int)sizeof(struct kept_room) <= n) {      /* as far as it makes sense */
            struct kept_room h;
            memcpy(&h, kept + at, sizeof h);
            if (h.bytes < 0 || h.bytes > n - at - (int)sizeof h || h.net[31] || h.name[IR_NAME - 1])
                break;
            at += (int)sizeof h + h.bytes;
        }
    kept_n = at > 4 ? at : 0;
}
static void ir_opened(struct ir_room *r)
{
    for (int at = 4; at + (int)sizeof(struct kept_room) <= kept_n;) {
        struct kept_room h;
        memcpy(&h, kept + at, sizeof h);
        const uint8_t *p = kept + at + sizeof h, *e = p + h.bytes;
        at += (int)sizeof h + h.bytes;
        if (strcmp(h.net, ir_net[r->net].set.name) || strcmp(h.name, r->name))
            continue;
        r->quiet = h.quiet != 0;
        while (e - p > 8) {
            uint32_t when;
            int kind = p[4], flags = p[5];
            memcpy(&when, p, 4);
            const char *who = (const char *)p + 6, *text;
            const uint8_t *z = p + 6;
            while (z < e && *z)
                z++;
            text = (const char *)++z;
            while (z < e && *z)
                z++;
            if (z >= e)
                break;
            p = z + 1;
            if (kind <= K_DAY)
                ir_add(r, when, kind, flags | F_OLD, who, text);
        }
        r->seen = r->total;
        return;
    }
}
static void save_more(void)
{
    more.magic = 0x506c3230;
    more.pals = ir_pals;
    for (int i = 0; i < ir_pals; i++)
        ksnprintf(more.pal[i], IR_NICK, "%s", ir_pal[i].nick);
    memcpy(more.alias, ir_aliases, sizeof more.alias);
    app_save("Party Line More", &more, sizeof more);
}
static void save_talk_kept(void)
{
    keep_talk();
    if (kept_n)
        app_save("Party Line Talk", kept, kept_n);
    talk_new = false;
    kept_when = TickCount();
}
static void load_more(void)
{
    if (app_load("Party Line More", &more, sizeof more) != (int32_t)sizeof more || more.magic != 0x506c3230)
        memset(&more, 0, sizeof more);
    more.look = more.look < 0 || more.look > 2 ? 0 : more.look;
    lk = &looks[more.look];
    more.calls = MAX(0, MIN(more.calls, CALLS));
    for (int i = 0; i < CALLS; i++) {
        struct call *c = &more.call[i];
        c->net[31] = c->room[IR_NAME - 1] = c->who[IR_NICK - 1] = c->text[199] = 0;
    }
    more.alias[sizeof more.alias - 1] = 0;
    memcpy(ir_aliases, more.alias, sizeof ir_aliases);
    for (int i = 0; i < MIN(more.pals, IR_PALS); i++) {
        more.pal[i][IR_NICK - 1] = 0;
        ir_befriend(more.pal[i], true);
    }
    kept_seen = ir_kept;
}

/* ---- doing things ---- */
static void leave_view(void)            /* from the settings, back to the talk */
{
    if (view == V_PREFS)
        save(), save_more();
    if (view == V_NETS)
        form_at = -1;
    view = V_TALK;
    focus = 0;
    app_dirty = true;
}
static void go(struct ir_room *r)
{
    if (view != V_TALK)
        leave_view();
    if (r != cur) {
        if (cur)
            cur->seen = cur->total;
        cur = r;
        scroll = people_top = 0;
        chosen[0] = 0;
        selected = false;
        found_line = 0xffffffffu;
        mark = r && r->unread && r->seen && r->seen < r->total ? r->seen : 0;
        cur_total = r ? r->total : 0;
        if (r)
            for (int k = 0; k < IR_LINES; k++)          /* the talk may be wider now, or narrower */
                r->line[k].rows = 0;
    }
    if (r)
        r->unread = r->called = 0;
    for (int i = 0; i < ir_rooms; i++)
        if (ir_room[i] == r)
            tree_top = i < tree_top ? i : i >= tree_top + tree_see() ? i - tree_see() + 1 : tree_top;
    app_dirty = true;
}
static void ir_gone(struct ir_room *r)
{
    if (r->kind != R_SERVER)
        keep_talk(), talk_new = true;   /* it may be opened again */
    for (int i = 0; i < IR_NETS; i++)
        if (ir_asked_in[i] == r)
            ir_asked_in[i] = NULL;
    if (r != cur)
        return;
    int at = 0;
    while (at < ir_rooms && ir_room[at] != r)
        at++;
    struct ir_room *next = at + 1 < ir_rooms && ir_room[at + 1]->net == r->net ? ir_room[at + 1] : at ? ir_room[at - 1] : at + 1 < ir_rooms ? ir_room[at + 1] : NULL;
    int v = view;
    view = V_TALK;
    go(next);
    view = v;
}
static bool form_done(void) { return view != V_NETS || !ir_net[form_at < 0 ? 0 : form_at].set.used || form_keep(); }
static void other_view(int v)
{
    if (view == v || !form_done())
        return;
    leave_view();
    finding = false;
    view = v;
}
static void to_clip(const char *s, int n);
static bool expecting;                  /* a room was asked for by hand: go there when it opens */
static void ir_arrived(struct ir_room *r)
{
    if (view == V_TALK && (expecting || (cur && cur->kind == R_SERVER && cur->net == r->net && !cur->unread)))
        go(r);
    expecting = false;
}
static uint32_t rang;
static void ir_called(struct ir_room *r, const struct ir_line *l)
{
    struct call *c = &more.call[0];
    memmove(more.call + 1, more.call, sizeof more.call - sizeof more.call[0]);
    memset(c, 0, sizeof *c);
    more.calls = MIN(more.calls + 1, CALLS);
    c->when = l->when;
    ksnprintf(c->net, sizeof c->net, "%s", ir_net[r->net].set.name);
    ksnprintf(c->room, sizeof c->room, "%s", r->shown);
    ksnprintf(c->who, sizeof c->who, "%s", l->who);
    ir_plain(c->text, sizeof c->text, l->text);
    if (view == V_CALLS)
        call_at += call_at >= 0, calls_top += calls_top > 0;
    else if (r != cur || FrontWindow() != app_win || view != V_TALK)
        calls_new = MIN(calls_new + 1, CALLS);
    if (set.sound && (r != cur || FrontWindow() != app_win || view != V_TALK) && (!rang || TickCount() - rang > 90)) {
        rang = TickCount();
        app_sound(r->kind == R_PERSON ? S_KNOCK : S_CALL);
    }
}
static void ir_friend(struct ir_net *n, const struct ir_pal *p, bool first)
{
    char w[60];
    bool here = p->here >> (n - ir_net) & 1;
    ir_show(w, sizeof w, p->nick);
    ksnprintf(status, sizeof status, here ? "%s is here, on %s." : "%s has gone from %s.", w, n->title);
    status_at = TickCount();
    if (here && !first && set.sound && (!rang || TickCount() - rang > 90)) {
        rang = TickCount();
        app_sound(S_KNOCK);
    }
}
static void show_list(void)
{
    filter[0] = 0;
    filter_field.caret = 0;
    list_top = 0;
    view = V_LIST;
    filter_list();
    app_dirty = true;
}
static void type_out(const char *s)             /* as if typed in this room */
{
    bool list;
    if (!cur)
        return;
    expecting = expecting || ml_begins(s, "/j");
    struct ir_room *r = ir_typed(cur, s, &list);
    if (r)
        go(r);
    if (list)
        show_list();
    app_dirty = true;
}
static void pal_talk(bool who)          /* to the friend chosen, on the first network they are on */
{
    if (pal_at < 0 || pal_at >= ir_pals || !ir_pal[pal_at].here)
        return;
    char t[100], w[60];
    struct ir_net *n = &ir_net[ir_bits(ir_pal[pal_at].here)];
    ir_show(w, sizeof w, ir_pal[pal_at].nick);
    if (!cur || &ir_net[cur->net] != n)
        go(ir_server(n));
    leave_view();
    ksnprintf(t, sizeof t, who ? "/whois %s" : "/query %s", w);
    type_out(t);
}
static void to_call(int i)              /* where that was said */
{
    if (i < 0 || i >= more.calls)
        return;
    const struct call c = more.call[i];
    static char t[IR_TEXT];
    for (int k = 0; k < ir_rooms; k++) {
        struct ir_room *r = ir_room[k];
        if (r->kind == R_SERVER || strcmp(r->shown, c.room) || strcmp(ir_net[r->net].set.name, c.net))
            continue;
        go(r);
        for (uint32_t n = r->total; n-- > first_line(r);) {
            struct ir_line *l = &r->line[n % IR_LINES];
            ir_plain(t, sizeof c.text, l->text);
            if (l->when != c.when || strcmp(l->who, c.who) || strcmp(t, c.text))
                continue;
            int below = 0;
            for (uint32_t j = n + 1; j < r->total; j++)
                below += rows_of(&r->line[j % IR_LINES]);
            found_line = n;
            scroll_to(MAX(0, below - see_rows() / 2));
            return;
        }
        tell("That was too long ago: it isn't in the room any more.");
        return;
    }
    tell("You aren't in that room now.");
}
static void open_link(const char *url)  /* the Web Browser opens a page of ours that sends it there */
{
    static char u[1300], x[4000], t[8300];
    FSSpec s;
    int k = 0;
    u[ml_to_utf8(u, sizeof u - 1, url, (int)strlen(url))] = 0;
    for (const char *p = u; *p && k < (int)sizeof x - 8; p++)
        if (*p == '&')
            memcpy(x + k, "&amp;", 5), k += 5;
        else if ((uint8_t)*p <= 32 || (uint8_t)*p > 126 || *p == '"' || *p == '<' || *p == '>' || *p == '\'' || *p == ';')
            k += ksnprintf(x + k, 4, "%%%02X", (uint8_t)*p);
        else
            x[k++] = *p;
    x[k] = 0;
    const char *pre = ml_begins(x, "www.") ? "https://" : "";
    int n = ksnprintf(t, sizeof t, "<title>Party Line</title><meta http-equiv=\"refresh\" content=\"0;url=%s%s\"><h2><a href=\"%s%s\">Open the link</a></h2>", pre, x, pre, x);
    if (app_pref("Party Line Link.html", &s) || app_write(&s, t, n, FOUR_CC('N', 'f', 'W', 'b'), FOUR_CC('T', 'E', 'X', 'T')) || NFOpenInFinder(&s)) {
        to_clip(url, (int)strlen(url));
        tell("The Web Browser couldn't be opened, so the address is copied.");
    } else
        tell("Opening it in the Web Browser. (With Option held, a click only copies the address.)");
}
static void type_to(const char *cmd, const char *who)           /* "/whois", about the person chosen */
{
    char t[200], w[60];
    ir_show(w, sizeof w, who);
    ksnprintf(t, sizeof t, "%s %s", cmd, w);
    type_out(t);
}
static void send_line(void)
{
    if (!in.n || !cur)
        return;
    if (histories && !strcmp(history[(histories - 1) % 40], typed))
        ;
    else if (!ml_begins(typed, "/ns") && !ml_begins(typed, "/msg nickserv"))   /* passwords aren't remembered */
        ksnprintf(history[histories++ % 40], sizeof history[0], "%s", typed);
    hist_at = -1;
    scroll = 0;
    mark = 0;
    static char t[sizeof typed];
    memcpy(t, typed, sizeof t);
    typed[0] = 0;
    ed_begin(&in, typed, sizeof typed);
    type_out(t);
    memset(t, 0, sizeof t);
}
static void recall(int by)              /* what was typed before */
{
    int oldest = MAX(0, histories - 40), at = hist_at < 0 ? histories : hist_at;
    at += by;
    if (at < oldest || !histories)
        return;
    if (at >= histories)
        typed[0] = 0, hist_at = -1;
    else
        ksnprintf(typed, sizeof typed, "%s", history[at % 40]), hist_at = at;
    ed_begin(&in, typed, sizeof typed);
}
static void complete(void)              /* Tab: a name begun is finished; again: the next that fits */
{
    static char stem[60];
    static int from, turn, ends = -1;
    char w[80], put[90];
    if (!cur)
        return;
    if (ends != in.at || !in.n) {
        from = in.at;
        while (from && typed[from - 1] != ' ')
            from--;
        ml_copy(stem, sizeof stem, typed + from, in.at - from);
        turn = 0;
    }
    if (!stem[0])
        return;
    for (int round = 0; round < 2; round++) {
        int n = 0;
        put[0] = 0;
        if (stem[0] == '/' && !from) {
            for (unsigned i = 0; i < ARRAY_SIZE(ir_cmds) && !put[0]; i++)
                if (ir_cmds[i].what[0] && ml_begins(ir_cmds[i].name, stem + 1) && n++ == turn)
                    ksnprintf(put, sizeof put, "/%s ", ir_cmds[i].name);
        } else if (ir_is_channel(&ir_net[cur->net], stem)) {
            for (int i = 0; i < ir_rooms && !put[0]; i++)
                if (ir_room[i]->kind == R_CHANNEL && ir_room[i]->net == cur->net && ml_begins(ir_room[i]->shown, stem) && n++ == turn)
                    ksnprintf(put, sizeof put, "%s ", ir_room[i]->shown);
        } else {
            for (int i = 0; i < cur->people && !put[0]; i++) {
                ir_show(w, sizeof w, cur->who[i].nick);
                if (ml_begins(w, stem) && n++ == turn)
                    ksnprintf(put, sizeof put, from ? "%s " : "%s: ", w);
            }
            if (cur->kind == R_PERSON && !put[0] && ml_begins(cur->shown, stem) && !turn)
                ksnprintf(put, sizeof put, "%s ", cur->shown);
        }
        if (put[0] || !turn)
            break;
        turn = 0;
    }
    if (!put[0])
        return;
    turn++;
    in.from = from;
    ed_type(&in, put, (int)strlen(put));
    ends = in.at;
}
static void find_next(void)             /* from here upwards */
{
    if (!cur || !find[0])
        return;
    static char t[IR_TEXT];
    uint32_t from = found_line < cur->total && found_line >= first_line(cur) ? found_line : cur->total;
    for (uint32_t n = from; n-- > first_line(cur);) {
        struct ir_line *l = &cur->line[n % IR_LINES];
        if (!rows_of(l))
            continue;
        bool hit = ml_begins(l->who, find);
        ir_plain(t, sizeof t, l->text);
        for (const char *s = t; !hit && *s; s++)
            hit = ml_begins(s, find);
        if (!hit)
            continue;
        int below = 0;
        for (uint32_t i = n + 1; i < cur->total; i++)
            below += rows_of(&cur->line[i % IR_LINES]);
        found_line = n;
        cur_total = cur->total;
        scroll_to(MAX(0, below - see_rows() / 2));
        tell("Found. Return looks further back.");
        return;
    }
    tell(found_line == 0xffffffffu ? "Nobody said that here." : "Nothing further back. Return begins again at the newest.");
    found_line = 0xffffffffu;
    SysBeep(5);
}
static int talk_text(char *o, int cap, struct place a, struct place b, bool stamps)    /* the talk as plain text */
{
    static char t[IR_TEXT], plain[IR_TEXT], when[16];
    int n = 0;
    for (uint32_t i = MAX(a.line, first_line(cur)); i <= b.line && i < cur->total; i++) {
        struct ir_line *l = &cur->line[i % IR_LINES];
        if (!rows_of(l))
            continue;
        int from = i == a.line ? a.at : 0, to = i == b.line ? b.at : (int)strlen(l->text);
        ml_copy(t, sizeof t, l->text + from, to - from);
        ir_plain(plain, sizeof plain, t);
        when[0] = 0;
        if (stamps)
            clock_words(when, sizeof when, l->when);
        int left = cap - n;
        if (left < IR_TEXT + 100)
            break;
        if (a.line == b.line && !stamps)
            ksnprintf(o + n, (size_t)left, "%s", plain);
        else
            ksnprintf(o + n, (size_t)left, "%s%s%s%s%s%s\r", when, stamps ? "  " : "", l->kind == K_ACTION ? "* " : l->who[0] ? "<" : "- ", l->who, l->kind == K_ACTION ? " " : l->who[0] ? "> " : "", plain);
        n += (int)strlen(o + n);
    }
    return n;
}
static char big[IR_LINES * 200 + 2000];
static void to_clip(const char *s, int n)
{
    Ptr p = n > 0 ? NewPtr(n) : 0;
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static struct app_field *active(void)           /* the one-line field being typed in, or NULL */
{
    if (view == V_NETS)
        return form_at >= 0 ? &f_field[focus] : NULL;
    if (view == V_CALLS)
        return NULL;
    if (view == V_PALS)
        return &pal_field;
    return view == V_PREFS ? &w_field[focus & 1] : view == V_LIST ? &filter_field : finding ? &find_field : NULL;
}
static void copy_out(bool cut)
{
    struct app_field *f = active();
    if (f) {
        if (f == &f_field[N_PASS] || f == &f_field[N_SERVER])
            return;                     /* they don't come out again */
        to_clip(f->s, (int)strlen(f->s));
        if (cut)
            f->s[0] = 0, f->caret = 0;
    } else if (in.at != in.from) {
        int a = MIN(in.at, in.from), b = MAX(in.at, in.from);
        to_clip(typed + a, b - a);
        if (cut)
            ed_cut(&in, a, b);
    } else if (selected && cur) {
        struct place a = before(sel_a, sel_b) ? sel_a : sel_b, b = before(sel_a, sel_b) ? sel_b : sel_a;
        to_clip(big, talk_text(big, sizeof big, a, b, false));
    }
}
static void paste(void)
{
    uint32_t off;
    struct app_field *f = active();
    Handle h = NewHandle(0);
    int n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    const uint8_t *p = n > 0 ? G(rd32(h)) : NULL;
    for (int i = 0; i < n; i++) {       /* lines become one line: nobody floods a room by mistake */
        char c = (char)(p[i] == '\r' || p[i] == '\n' || p[i] == '\t' ? ' ' : p[i]);
        if (((uint8_t)c < 32 && c != 2 && c != 3 && c != 29 && c != 31 && c != 15) || (c == ' ' && i == n - 1 && p[i] != ' '))
            continue;
        if (f)
            app_field_key(f, (uint8_t)c);
        else if (!ed_type(&in, &c, 1))
            break;
    }
    if (h)
        DisposeHandle(h);
    if (view == V_LIST)
        filter_list();
}
static void save_talk(void)
{
    StandardFileReply r;
    uint8_t name[64], ask[40];
    if (!cur)
        return;
    const char *q = "Save this conversation as:";
    ask[0] = (uint8_t)strlen(q);
    memcpy(ask + 1, q, ask[0]);
    char t[40];
    const char *s = cur->kind == R_SERVER ? ir_net[cur->net].set.name : cur->shown;
    int k = 0;
    for (; *s && k < 24; s++)
        if (*s != '#' && *s != '/' && *s != ':' && *s != '\\' && *s != '|' && *s != '*' && *s != '?' && *s != '"' && *s != '<' && *s != '>')
            t[k++] = *s;
    ksnprintf(t + k, sizeof t - (size_t)k, " talk");
    name[0] = (uint8_t)strlen(t);
    memcpy(name + 1, t, name[0]);
    StandardPutFile(ask, name, &r);
    app_dirty = true;
    if (!r.sfGood || !cur)
        return;
    int n = talk_text(big, sizeof big, (struct place){ first_line(cur), 0 }, (struct place){ cur->total, 0 }, true);
    OSErr e = app_write(&r.sfFile, big, n, FOUR_CC('t', 't', 'x', 't'), FOUR_CC('T', 'E', 'X', 'T'));
    tell(e ? "It could not be saved. Is the card full?" : "Saved.");
}
static bool always(void)                /* is this room in the network's list? */
{
    const char *s = cur && cur->kind == R_CHANNEL ? ir_net[cur->net].set.join : "";
    char w[80];
    while (*s) {
        int k = 0;
        while (s[k] && s[k] != ',')
            k++;
        ml_copy(w, sizeof w, s, k);
        char name[IR_NAME];
        ir_word(w, name, sizeof name);
        if (!ir_cmp(&ir_net[cur->net], name, cur->shown))
            return true;
        s += k + (s[k] == ',');
    }
    return false;
}
static void set_always(bool on)
{
    struct ir_conf *c = &ir_net[cur->net].set;
    char keep[sizeof c->join] = "", w[120], name[IR_NAME];
    for (const char *s = c->join; *s;) {
        int k = 0;
        while (s[k] && s[k] != ',')
            k++;
        ml_copy(w, sizeof w, s, k);
        s += k + (s[k] == ',');
        ir_word(w, name, sizeof name);
        if (!name[0] || !ir_cmp(&ir_net[cur->net], name, cur->shown))
            continue;
        const char *from = w;
        while (*from == ' ')
            from++;
        if (keep[0])
            ir_cat(keep, sizeof keep, ", ");
        ir_cat(keep, sizeof keep, from);
    }
    if (on) {
        if (strlen(keep) + strlen(cur->shown) + strlen(cur->key) + 4 > sizeof keep) {
            tell("There is no space for more rooms in this network's list.");
            return;
        }
        if (keep[0])
            ir_cat(keep, sizeof keep, ", ");
        ir_cat(keep, sizeof keep, cur->shown);
        if (cur->key[0])
            ir_cat(keep, sizeof keep, " "), ir_cat(keep, sizeof keep, cur->key);
    }
    ir_cpy(c->join, sizeof c->join, keep);
    save();
    tell(on ? "Party Line will come here every time." : "Party Line won't come here by itself any more.");
}
static void step_room(int by, bool news)
{
    int at = 0;
    if (!ir_rooms)
        return;
    while (at < ir_rooms && ir_room[at] != cur)
        at++;
    for (int hot = news; hot >= 0; hot--)           /* where somebody called first */
        for (int i = 1; i <= ir_rooms; i++) {
            struct ir_room *r = ir_room[((at + by * i) % ir_rooms + ir_rooms) % ir_rooms];
            if (!news || (hot ? r->called : r->unread) > 0) {
                go(r);
                return;
            }
        }
    tell("Nothing new anywhere.");
}
static void word_code(int item)
{
    static const char *const code[] = { "\002", "\035", "\037", "", "\00304", "\00307", "\00303", "\00302", "\00306", "", "\017" };
    const char *c = code[item - 1];
    if (view != V_TALK || finding || !c[0])
        return;
    if (in.at == in.from) {
        ed_type(&in, c, (int)strlen(c));
        return;
    }
    char t[1200];                       /* round what is chosen */
    int a = MIN(in.at, in.from), b = MAX(in.at, in.from);
    ml_copy(t, sizeof t, typed + a, b - a);
    ed_type(&in, c, (int)strlen(c));
    ed_type(&in, t, (int)strlen(t));
    if (item != I_PLAIN)
        ed_type(&in, item <= I_UNDER ? c : "\003", item <= I_UNDER ? (int)strlen(c) : 1);
}

static void button(int id)
{
    if (id >= B_PRESET && id < B_PRESET + 7) {
        preset(id - B_PRESET);
        app_dirty = true;
        return;
    }
    switch (id) {
    case B_NETS: {
        int i = cur ? cur->net : 0;
        if (view == V_NETS)
            break;
        if (view == V_PREFS)
            save();
        form_open(i);
        break;
    }
    case B_ROOMS: type_out("/list"); break;
    case B_CHAT: type_to("/query", chosen); break;
    case B_WHOIS: type_to("/whois", chosen); break;
    case B_DONE:
        if (view == V_NETS && (ir_net[form_at < 0 ? 0 : form_at].set.used || form.nick[0]) && !form_keep())
            break;
        leave_view();
        if (!cur && ir_rooms)
            go(ir_room[0]);
        break;
    case B_GO:
        if (!form_keep())
            break;
        {
            struct ir_net *n = &ir_net[form_at];
            if (n->state)
                ir_quit(n, "Back in a moment");
            ir_connect(n);
            go(ir_server(n));
        }
        break;
    case B_ADD:
        if (!form_keep())
            break;
        for (int i = 0; i < IR_NETS; i++)
            if (!ir_net[i].set.used) {
                form_open(i);
                break;
            }
        break;
    case B_REMOVE:
        if (CautionAlert(130, NULL) == 1) {
            struct ir_net *n = &ir_net[form_at];
            ir_quit(n, "Party Line, on Ninefold");
            for (int i = ir_rooms; i-- > 0;)
                if (ir_room[i]->net == form_at)
                    ir_shut(ir_room[i]);
            memset(&n->set, 0, sizeof n->set);
            n->title[0] = 0;
            save();
            int k = 0;
            while (k < IR_NETS && !ir_net[k].set.used)
                k++;
            form_open(k < IR_NETS ? k : 0);
        }
        break;
    case B_TLS:
        form.tls = !form.tls;
        for (int i = 0; form.host[i]; i++)      /* the usual port goes with it */
            if (!strcmp(form.host + i, form.tls ? ":6667" : ":6697"))
                ksnprintf(form.host + i, sizeof form.host - (size_t)i, form.tls ? ":6697" : ":6667");
        break;
    case B_START: form.at_start = !form.at_start; break;
    case B_KEEP: form.keep = !form.keep; break;
    case B_REFRESH: ir_list_ask(&ir_net[ir_list_net]); filter_list(); break;
    case B_JOINIT:
        if (list_at >= 0 && list_at < list_n) {
            char t[100], w[IR_NAME];
            struct ir_room *s = ir_server(&ir_net[ir_list_net]);
            ir_show(w, sizeof w, ir_list[list_row[list_at]].name);
            ksnprintf(t, sizeof t, "/join %s", w);
            if (!cur || cur->net != ir_list_net)
                go(s);
            leave_view();
            type_out(t);
        }
        break;
    case B_STAMP: set.stamp = !set.stamp; measure(); break;
    case B_ALL: case B_TALKERS: case B_NOBODY: set.comes = (id - B_ALL + 1) % 3; measure(); break;
    case B_WORDS: more.forget = !more.forget; talk_new = true; break;
    case B_PAPER: case B_EVENING: case B_GREEN: more.look = id - B_PAPER; lk = &looks[more.look]; break;
    case B_CALLS: other_view(V_CALLS); calls_new = calls_top = 0; call_at = -1; break;
    case B_PALS: other_view(V_PALS); pals_top = 0; break;
    case B_FORGET: more.calls = 0; call_at = -1; ir_kept++; break;
    case B_PALADD: {
        char w[IR_NICK], u[120];
        u[ml_to_utf8(u, sizeof u - 1, pal_name, (int)strlen(pal_name))] = 0;
        ir_word(u, w, sizeof w);
        if (!w[0])
            break;
        if (!ir_befriend(w, true))
            tell("Forty friends are the most.");
        pal_name[0] = 0, pal_field.caret = 0;
        break;
    }
    case B_PALOUT:
        if (pal_at >= 0 && pal_at < ir_pals)
            ir_befriend(ir_pal[pal_at].nick, false);
        pal_at = -1;
        break;
    case B_PALCHAT: case B_PALWHO: pal_talk(id == B_PALWHO); break;
    case B_PEOPLE: set.people = !set.people; measure(); break;
    case B_SOUND: set.sound = !set.sound; break;
    case B_SMALL: case B_MIDDLE: case B_LARGE: set.size = id - B_SMALL; measure(); break;
    }
    app_dirty = true;
}

static int press_mods;
static void press(int x, int y, int clicks, int mods)
{
    grab = 0;
    press_mods = mods;
    if (x < LW) {
        int i = tree_top + (y - 8) / TREE;
        if (y >= 8 && i < ir_rooms && i < tree_top + tree_see()) {
            if (view == V_NETS) {       /* the network of that room, or nothing if the form isn't right */
                if (form_at >= 0 && ir_net[form_at].set.used && !form_keep())
                    return;
            }
            go(ir_room[i]);
            if (clicks == 2 && cur->kind == R_SERVER && ir_net[cur->net].state == IR_OFF)
                type_out("/connect");
        }
        return;
    }
    if (view == V_NETS) {
        int at = 52;
        for (int i = 0; i < IR_NETS && x < X + 180; i++) {
            if (!ir_net[i].set.used && i != form_at)
                continue;
            if (y >= at && y < at + 24 && i != form_at) {
                if (!ir_net[form_at < 0 ? 0 : form_at].set.used || form_keep())
                    form_open(i);
                return;
            }
            at += 24;
        }
        for (int i = 0; i < N_FIELDS; i++)
            if (x > X + 316 && y >= 122 + i * 44 && y < 122 + i * 44 + 24)
                focus = i, f_field[i].caret = (int)strlen(f_field[i].s);
        app_dirty = true;
        return;
    }
    if (view == V_PREFS) {
        if (y >= 80 && y < 104)
            focus = 0;
        if (y >= 154 && y < 178)
            focus = 1;
        app_dirty = true;
        return;
    }
    if (view == V_CALLS) {
        int i = calls_top + (y - 42) / CROW;
        if (x >= W - SB)
            grab = 5;
        else if (y >= 42 && y < 42 + CSEE * CROW) {
            call_at = i < more.calls ? i : -1;
            if (clicks == 2)
                to_call(call_at);
        }
        app_dirty = true;
        return;
    }
    if (view == V_PALS) {
        int i = pals_top + (y - 84) / FROW;
        if (y >= 84 && y < 84 + FSEE * FROW && x < W - SB) {
            pal_at = i < ir_pals ? i : -1;
            if (clicks == 2)
                pal_talk(false);
        }
        app_dirty = true;
        return;
    }
    if (view == V_LIST) {
        if (x >= W - SB && y > 62)
            grab = 3;
        else if (y >= LTOP && y < LTOP + LSEE * LROW) {
            int i = list_top + (y - LTOP) / LROW;
            list_at = i < list_n ? i : -1;
            if (clicks == 2 && list_at >= 0)
                button(B_JOINIT);
        }
        app_dirty = true;
        return;
    }
    if (!cur)
        return;
    app_dirty = true;
    if (y < TOP) {
        finding = x > W - 194 && y < 28;
        if (!finding && y > 26 && cur->kind == R_CHANNEL)
            type_out("/topic");         /* all of it */
        return;
    }
    finding = false;
    if (y >= BOTTOM) {
        if (y >= H - FOOT)
            return;
        struct look k = { .fg = -1, .bg = -1 };
        int px = X + 16, i = 0;
        while (typed[i]) {
            int c = look_step(&k, typed + i), w = c ? 0 : wide[k.bold][(uint8_t)typed[i]];
            if (!c && x < px + (w + 1) / 2)
                break;
            px += w;
            i += c ? c : 1;
        }
        ed_move(&in, i, (mods & shiftKey) != 0);
        selected = false;
        if (clicks == 2)
            ed_word(&in, i);
        return;
    }
    if (with_people() && x >= W - PW) {
        int see = (BOTTOM - TOP - 34) / PROW, i = people_top + (y - TOP - 4) / PROW;
        if (y > BOTTOM - 32)
            return;
        if (cur->people > see && x >= W - SB) {
            grab = 2;
            return;
        }
        chosen[0] = 0;
        if (i < cur->people) {
            ksnprintf(chosen, sizeof chosen, "%s", cur->who[i].nick);
            if (clicks == 2)
                type_to("/query", chosen);
        }
        return;
    }
    if (x >= talk_right() - SB) {
        grab = 1;
        return;
    }
    if (scroll && y > BOTTOM - 26 && ABS(x - (X + talk_right() - SB) / 2) < 60) {
        scroll = 0;
        return;
    }
    if (place_at(x, y, &sel_a)) {
        const struct ir_line *l = &cur->line[sel_a.line % IR_LINES];
        if (x < text_x() - 4 && x > text_x() - 116 && l->who[0]) {      /* on a name: that person */
            char w[60];
            for (int i = 0; i < cur->people; i++) {
                ir_show(w, sizeof w, cur->who[i].nick);
                if (strcmp(w, l->who))
                    continue;
                ksnprintf(chosen, sizeof chosen, "%s", cur->who[i].nick);
                people_top = i - (BOTTOM - TOP - 34) / PROW / 2;
                if (clicks == 2)
                    type_to("/query", chosen);
                return;
            }
        }
        sel_b = sel_a;
        selected = false;
        grab = 4;
        in.from = in.at;
    }
}
static void drag(int x, int y)
{
    int py, len;
    if (grab == 1 && cur) {
        int total = all_rows(), see = see_rows();
        thumb(total, see, 0, TOP, BOTTOM - TOP, &py, &len);
        if (total > see)
            scroll_to(total - see - (y - TOP - len / 2) * (total - see) / MAX(BOTTOM - TOP - len, 1));
    } else if (grab == 2 && cur) {
        int see = (BOTTOM - TOP - 34) / PROW;
        people_top = (y - TOP - 10) * cur->people / MAX(BOTTOM - TOP - 34, 1) - see / 2;
        app_dirty = true;
    } else if (grab == 3) {
        list_top = (y - LTOP) * list_n / (LSEE * LROW) - LSEE / 2;
        app_dirty = true;
    } else if (grab == 5) {
        calls_top = (y - 42) * more.calls / (CSEE * CROW) - CSEE / 2;
        app_dirty = true;
    } else if (grab == 4 && cur) {
        if (y < TOP + 4)
            scroll_to(scroll + 1);
        else if (y > BOTTOM && scroll)
            scroll_to(scroll - 1);
        if (place_at(x, MAX(TOP + 4, MIN(y, BOTTOM - 1)), &sel_b))
            selected = sel_a.line != sel_b.line || sel_a.at != sel_b.at;
        app_dirty = true;
    }
}
static void release(int x, int y)
{
    if (grab == 1 || grab == 2 || grab == 3 || grab == 5)
        drag(x, y);
    if (grab == 4 && !selected && cur && sel_a.line < cur->total && x >= text_x()) {            /* a click: on an address? */
        struct ir_line *l = &cur->line[sel_a.line % IR_LINES];
        int a = sel_a.at;
        char t[300], code[sizeof t];
        mark_links(&ir_net[cur->net], l->text);
        if (!link_mark[a] && a && link_mark[a - 1])
            a--;
        if (link_mark[a] && l->text[a]) {
            int b = a;
            while (a && link_mark[a - 1])
                a--;
            while (link_mark[b] && l->text[b])
                b++;
            ml_copy(code, sizeof code, l->text + a, b - a);
            ir_plain(t, sizeof t, code);
            if (ir_is_channel(&ir_net[cur->net], t)) {
                ksnprintf(code, sizeof code, "/join %s", t);
                type_out(code);
            } else {
                if (press_mods & (optionKey | rightOptionKey)) {
                    to_clip(t, (int)strlen(t));
                    tell("The address is copied.");
                } else
                    open_link(t);
            }
        }
    }
    grab = 0;
}
static void key(int ch, int vk, int mods)
{
    (void)vk;
    struct app_field *f = active();
    app_dirty = true;
    if (view == V_NETS || view == V_PREFS) {
        int n = view == V_NETS ? N_FIELDS : 2;
        if (ch == 27)
            button(B_DONE);
        else if (ch == 9)
            focus = (focus + (mods & shiftKey ? n - 1 : 1)) % n;
        else if (ch == 13 || ch == 3) {
            if (view == V_NETS)
                button(B_GO);
        } else if (f)
            app_field_key(f, ch);
        if (view == V_NETS && ch >= 32)
            note[0] = bad_note ? 0 : note[0], bad_note = false;
        return;
    }
    if (view == V_CALLS || view == V_PALS) {
        bool c = view == V_CALLS;
        int *at = c ? &call_at : &pal_at, n = c ? more.calls : ir_pals;
        if (ch == 27)
            leave_view();
        else if (ch == 13 || ch == 3) {
            if (c)
                to_call(call_at);
            else
                button(pal_name[0] ? B_PALADD : B_PALCHAT);
        } else if ((ch == 30 || ch == 31) && n) {
            *at = MAX(0, MIN(*at + (ch == 30 ? -1 : 1), n - 1));
            int see = c ? CSEE : FSEE, *top = c ? &calls_top : &pals_top;
            *top = *at < *top ? *at : *at >= *top + see ? *at - see + 1 : *top;
        } else if (f)
            app_field_key(f, ch);
        return;
    }
    if (view == V_LIST) {
        if (ch == 27)
            leave_view();
        else if (ch == 13 || ch == 3)
            button(B_JOINIT);
        else if (ch == 30 || ch == 31) {
            list_at = MAX(0, MIN(list_at + (ch == 30 ? -1 : 1), list_n - 1));
            list_top = list_at < list_top ? list_at : list_at >= list_top + LSEE ? list_at - LSEE + 1 : list_top;
        } else if (ch == 11 || ch == 12)
            list_top += ch == 11 ? -LSEE : LSEE;
        else if (app_field_key(f, ch) && ch != 28 && ch != 29)
            filter_list(), list_top = 0;
        return;
    }
    if (f) {                            /* finding */
        if (ch == 27)
            finding = false, find[0] = 0, found_line = 0xffffffffu;
        else if (ch == 13 || ch == 3)
            find_next();
        else if (app_field_key(f, ch))
            found_line = 0xffffffffu;
        return;
    }
    if (ch == 11 || ch == 12) {
        scroll_to(scroll + (ch == 11 ? 1 : -1) * (see_rows() - 2));
        return;
    }
    if (ch == 1 || ch == 4) {           /* Home and End: of the line, or of the talk if there is none */
        if (in.n)
            ed_move(&in, ch == 1 ? 0 : in.n, (mods & shiftKey) != 0);
        else
            scroll_to(ch == 1 ? all_rows() : 0);
        return;
    }
    selected = false;
    bool more = (mods & shiftKey) != 0;
    if (ch == 13 || ch == 3)
        send_line();
    else if (ch == 9)
        complete();
    else if (ch == 27)
        typed[0] = 0, ed_begin(&in, typed, sizeof typed), scroll = 0, mark = 0;
    else if (ch == 30 || ch == 31)
        recall(ch == 30 ? -1 : 1);
    else if (ch == 28 || ch == 29)
        ed_move(&in, in.at + (ch == 28 ? -1 : 1), more);
    else if (ch == 8 || ch == 127)
        ed_rub(&in, ch == 127);
    else if (ch >= 32) {
        char c = (char)ch;
        if (cur)
            ed_type(&in, &c, 1);
    }
}
static void menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), r = GetMenuHandle(M_ROOM), p = GetMenuHandle(M_PERSON), w = GetMenuHandle(M_WORDS);
    struct ir_net *n = cur ? &ir_net[cur->net] : NULL;
    bool talk = view == V_TALK && cur, on = n && n->state == IR_ON, room = talk && cur->kind == R_CHANNEL;
    bool who = talk && on && ((room && chosen[0]) || cur->kind == R_PERSON), boss = false;
    if (room) {
        int i = ir_person(cur, n->nick);
        boss = i >= 0 && ir_sign(n, cur->who[i].modes) && ir_sign(n, cur->who[i].modes) != '+';
    }
    const struct { MenuHandle m; int item; bool on; } all[] = {
        { f, I_CONNECT, n && !n->state }, { f, I_OFF, n && n->state }, { f, I_SAVE, talk && cur->total }, { e, I_FIND, talk }, { e, I_AGAIN, talk && find[0] },
        { r, I_JOIN, on }, { r, I_LIST, on }, { r, I_LEAVE, talk && cur->kind != R_SERVER }, { r, I_ALWAYS, room }, { r, I_NEXT, ir_rooms > 1 }, { r, I_BEFORE, ir_rooms > 1 },
        { r, I_NEWS, ir_rooms > 0 }, { r, I_CLEAR, talk && cur->total }, { p, I_CHAT, who && room }, { p, I_WHOIS, who }, { p, I_PING, who }, { p, I_IGNORE, who },
        { p, I_OP, who && boss }, { p, I_VOICE, who && boss }, { p, I_KICK, who && boss }, { p, I_BAN, who && boss },
        { r, I_QUIETLY, talk && cur->kind != R_SERVER }, { p, I_FRIEND, talk && (cur->kind == R_PERSON || (room && chosen[0])) },
    };
    for (unsigned i = 0; i < ARRAY_SIZE(all); i++)
        (all[i].on ? EnableItem : DisableItem)(all[i].m, (int16_t)all[i].item);
    for (int i = I_BOLD; i <= I_PLAIN; i++)
        if (i != 4 && i != 10)
            (talk && !finding ? EnableItem : DisableItem)(w, (int16_t)i);
    CheckItem(r, I_ALWAYS, room && always());
    CheckItem(r, I_QUIETLY, talk && cur->quiet);
    CheckItem(p, I_FRIEND, talk && n && ir_pal_at(n, cur->kind == R_PERSON ? cur->name : chosen) >= 0);
}
static void command(int menu, int item)
{
    const char *who = cur && cur->kind == R_PERSON ? cur->name : chosen;
    app_dirty = true;
    if (menu == M_FILE) {
        switch (item) {
        case I_NETS: button(B_NETS); break;
        case I_CONNECT: type_out("/connect"); break;
        case I_OFF: type_out("/quit"); break;
        case I_SAVE: save_talk(); break;
        case I_PREFS:
            if (view == V_NETS && ir_net[form_at < 0 ? 0 : form_at].set.used && !form_keep())
                break;
            leave_view();
            view = V_PREFS;
            w_field[0] = (struct app_field){ ir_words, sizeof ir_words, (int)strlen(ir_words) };
            w_field[1] = (struct app_field){ ir_ignored, sizeof ir_ignored, (int)strlen(ir_ignored) };
            break;
        case I_QUIT: app_quit = true; break;
        }
    } else if (menu == M_EDIT) {
        switch (item) {
        case I_CUT: copy_out(true); break;
        case I_COPY: copy_out(false); break;
        case I_PASTE: paste(); break;
        case I_ALL:
            if (view != V_TALK || finding || !cur)
                break;
            if (in.n)
                in.from = 0, in.at = in.n;
            else if (cur->total) {
                uint32_t last = cur->total - 1;
                sel_a = (struct place){ first_line(cur), 0 };
                sel_b = (struct place){ last, (int)strlen(cur->line[last % IR_LINES].text) };
                selected = true;
            }
            break;
        case I_FIND: finding = view == V_TALK; break;
        case I_AGAIN: find_next(); break;
        }
    } else if (menu == M_ROOM) {
        switch (item) {
        case I_JOIN:
            if (view != V_TALK)
                leave_view();
            finding = false;
            ksnprintf(typed, sizeof typed, "/join #");
            ed_begin(&in, typed, sizeof typed);
            tell("Type the room's name and press Return. Room List shows what there is.");
            break;
        case I_LIST: type_out("/list"); break;
        case I_LEAVE: type_out("/close"); break;
        case I_ALWAYS: if (cur && cur->kind == R_CHANNEL) set_always(!always()); break;
        case I_NEXT: step_room(1, false); break;
        case I_BEFORE: step_room(-1, false); break;
        case I_NEWS: step_room(1, true); break;
        case I_QUIETLY: if (cur) type_out("/mute"); break;
        case I_FORYOU: button(B_CALLS); break;
        case I_PALS: button(B_PALS); break;
        case I_CLEAR: type_out("/clear"); selected = false; mark = 0; scroll = 0; break;
        }
    } else if (menu == M_PERSON && who[0]) {
        switch (item) {
        case I_CHAT: type_to("/query", who); break;
        case I_WHOIS: type_to("/whois", who); break;
        case I_PING: type_to("/ping", who); break;
        case I_IGNORE: type_to("/ignore", who); save(); break;
        case I_FRIEND: type_to(ir_pal_at(&ir_net[cur->net], who) >= 0 ? "/unfriend" : "/friend", who); break;
        case I_OP: type_to("/op", who); break;
        case I_VOICE: type_to("/voice", who); break;
        case I_KICK: type_to("/kick", who); break;
        case I_BAN: type_to("/ban", who); type_to("/kick", who); break;
        }
    } else if (menu == M_WORDS)
        word_code(item);
}

static void tick(void)
{
    static uint32_t before_changes;
    static int listed;
    ir_step();
    bool front = FrontWindow() == app_win;
    if (cur && view == V_TALK && front && (cur->unread || cur->called))
        cur->unread = cur->called = 0;
    if (view == V_LIST && listed != ir_listed + (ir_list_net >= 0 && ir_net[ir_list_net].listing ? 100000 : 0)) {
        listed = ir_listed + (ir_net[ir_list_net].listing ? 100000 : 0);
        filter_list();
        app_dirty = true;
    }
    if (before_changes != ir_changes)
        before_changes = ir_changes, app_dirty = talk_new = true;
    if (kept_seen != ir_kept) {         /* friends, commands of one's own, quiet rooms: at once */
        kept_seen = ir_kept;
        save_more();
        save_talk_kept();
    } else if (talk_new && TickCount() - kept_when > 4 * 3600)
        save_talk_kept(), save_more();
    if (status[0] && TickCount() - status_at > 8 * 60)
        status[0] = 0, app_dirty = true;
    if (was_front != front) {
        was_front = front;
        if (!front && cur && view == V_TALK)
            cur->seen = cur->total, mark = 0;
        else if (front && cur && cur->unread && cur->seen)
            mark = cur->seen;           /* what came while you were elsewhere */
        app_dirty = true;
    }
}
static void start(void)
{
    if (app_load("Party Line", &set, sizeof set) != (int32_t)sizeof set || set.magic != MAGIC) {
        memset(&set, 0, sizeof set);
        set.stamp = set.comes = set.sound = set.people = set.size = 1;
    }
    set.words[sizeof set.words - 1] = set.ignored[sizeof set.ignored - 1] = 0;
    memcpy(ir_words, set.words, sizeof ir_words);
    memcpy(ir_ignored, set.ignored, sizeof ir_ignored);
    ed_begin(&in, typed, sizeof typed);
    load_more();
    load_talk();
    kept_when = TickCount();
    measure();
    for (int i = 0; i < IR_NETS; i++) {
        struct ir_net *n = &ir_net[i];
        struct ir_conf *c = &set.net[i];
        n->c = n->lag = -1;
        c->name[31] = c->host[95] = c->nick[IR_NICK - 1] = c->account[63] = c->pass[127] = c->server_pass[127] = c->real[63] = c->join[399] = c->run[299] = 0;
        ir_usual(n);
        if (!c->used)
            continue;
        n->set = *c;
        ksnprintf(n->title, sizeof n->title, "%s", c->name);
        ir_open(n, R_SERVER, "");
    }
    memset(set.net, 0, sizeof set.net);
    if (!ir_rooms) {
        form_open(0);
        return;
    }
    go(ir_room[0]);
    for (int i = 0; i < IR_NETS; i++)
        if (ir_net[i].set.used && ir_net[i].set.at_start)
            ir_connect(&ir_net[i]);
}
static bool close_up(void)
{
    if (view == V_NETS && form_at >= 0 && ir_net[form_at].set.used && form.host[0] && form.nick[0])
        form_keep();
    save();
    save_more();
    save_talk_kept();
    for (int i = 0; i < IR_NETS; i++) {
        if (ir_net[i].set.used)
            ir_quit(&ir_net[i], "Party Line, on Ninefold");
        memset(&ir_net[i].set, 0, sizeof ir_net[i].set);
    }
    memset(&form, 0, sizeof form);
    return true;
}
static void wheel(int x, int y, int n)
{
    (void)y;
    if (x < LW)
        tree_top += n * 2;
    else if (view == V_LIST)
        list_top += n * 3;
    else if (view == V_CALLS)
        calls_top += n;
    else if (view == V_PALS)
        pals_top += n;
    else if (view == V_TALK && with_people() && x >= W - PW)
        people_top += n * 3;
    else if (view == V_TALK && cur)
        scroll_to(scroll - n * 3);
    app_dirty = true;
}

static void resized(void)
{
    for (int i = 0; i < ir_rooms; i++)          /* the talk is broken into lines again */
        for (int k = 0; k < IR_LINES; k++)
            ir_room[i]->line[k].rows = 0;
    if (cur)
        scroll_to(scroll);
}
int main(void)
{
    static struct app a = { .name = "Party Line", .creator = FOUR_CC('N', 'f', 'P', 'L'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 760, .minh = 440, .resized = resized, .period = 2, .background = true,
                            .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key,
                            .menus = menus, .command = command, .close = close_up, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
