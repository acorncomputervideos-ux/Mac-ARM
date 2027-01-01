/*
 * Ninefold Navigator - a native Ninefold application (original code;
 * docs/BROWSER.md).
 *
 * A small, plain web browser: it fetches pages and their pictures over
 * HTTP with the network calls (fetch.h; docs/NETWORK.md), reads their
 * HTML and style sheets with its own core (core.c, style.c) and draws them
 * with QuickDraw in Ninefold's fonts. The page is painted off the screen
 * and copied to the window whole. Scripts run in an engine of its own
 * (live.c, alive.h). https:// goes through Ninefold's own TLS (docs/TLS.md).
 * Its start page is a 'TEXT' resource; the bookmarks, the pages read
 * before and the cookies are files in ninefold/Preferences.
 */
#include "ninefold.h"
#define BW_URL_MAX 3072                 /* (with its tabs' history in them, 4096 is more than a program may have) */
#include "core.c"
#include "reader.h"
#include "paint.h"
#include "inside.h"
#include "cookies.c"
#include "fetch.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, TEXT_HOME = 128, TEXT_TIPS = 129 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_GO = 131, M_MARKS = 132, M_VIEW = 133, M_POPUP = 200 };
enum { I_ABOUT = 1 };
enum { I_NEW_TAB = 1, I_SECRET_TAB = 2, I_REOPEN = 3, I_OPEN_LOC = 5, I_OPEN_FILE = 6, I_SAVE = 8, I_PRINT = 10, I_CLOSE = 12, I_QUIT = 14 };
enum { I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_ALL = 7, I_FIND = 9, I_AGAIN = 10, I_PREFS = 12 };
enum { I_BACK = 1, I_FORWARD = 2, I_RELOAD = 4, I_STOP = 5, I_HOME = 7, I_SET_HOME = 8, I_HISTORY = 10, I_DOWNLOADS = 11, I_RESUME = 12, I_NEXT_TAB = 14 };
enum { I_LARGER = 1, I_SMALLER = 2, I_NORMAL = 3, I_PICTURES = 5, I_SHEETS = 6, I_READER = 8, I_SOURCE = 10 };
enum { I_ADD = 1, I_SHOW = 2, I_FIRST = 4 };

#define HOME_URL "about:home"
#define MARKS_URL "about:bookmarks"
#define PAST_URL "about:history"
#define DOWN_URL "about:downloads"
#define TIPS_URL "about:tips"
#define PIC_URL "about:picture/"
#define INSIDE_URL "about:inside/"
#define SOURCE "view-source:"
#define READER "reader:"
#define PAGE_TYPES "text/html, text/plain, image/webp, image/png, image/jpeg, image/gif, image/svg+xml, */*;q=0.5"

/* What words in the address bar search with (Preferences: menu 201 has
 * their names, in this order). All of them answer without much scripting. */
static const struct { const char *name, *url, *form, *field; } engines[] = {
    { "FrogFind", "http://frogfind.com/?q=", "http://frogfind.com/", "q" },
    { "DuckDuckGo", "https://html.duckduckgo.com/html/?q=", "https://html.duckduckgo.com/html/", "q" },
    { "Wikipedia", "https://en.wikipedia.org/w/index.php?search=", "https://en.wikipedia.org/w/index.php", "search" },
    { "Wiby", "http://wiby.me/?q=", "http://wiby.me/", "q" },
};
static int engine;
static bool for_google = true;          /* Google's own results need scripts: search with it for them */
enum { NEW_START, NEW_HOME, NEW_BLANK };
static int new_tabs = NEW_START;        /* what a new tab shows */
static bool keep_past = true;           /* remember the pages read */
static bool resume_first;               /* begin with the pages of last time, not at home */
static int reader_look = RD_PAPER;

enum { TB_H = 50, ST_H = 16, SB_W = 16, TABS_H = 21, LINE_STEP = 24 };
enum { BADGE = 44, TURNS = 32 };         /* the lighthouse's side; its pictures, one turn of the beam */
enum { B_BACK, B_FORWARD, B_RELOAD, B_HOME, B_MARK, B_PAST, NBUTTONS };

static WindowPtr win;
static ControlHandle vbar;
static bool quitting;
static char home[400] = HOME_URL;       /* where Home goes */
static bool use_sheets = true;
enum { LEAST_ZOOM = -1, MOST_ZOOM = 3 };
static int zoom;                        /* text larger by so many sizes */

static int64_t fetch_now(void) { return (int64_t)NFClockNow() - 2082844800; }  /* (Ninefold counts from 1904) */

/* the page */
static struct bw_doc doc;
static char pool[1 << 20];
static struct bw_run runs[32000];
#define BODY_MAX (2 << 20)
static char *body;                      /* the page's bytes (for laying out again) */
static size_t body_n;
static bool body_plain;
static enum bw_charset body_cs;
static char page_url[BW_URL_MAX];       /* the page shown */
static int32_t scroll;                  /* pixels from the page's top */
static int scale = 1;                   /* scroll bar units: pixels per value */

/* typing */
static char address[BW_URL_MAX];        /* the address bar, Mac Roman */
static bool addr_focus, addr_all;       /* typing goes there; all selected (typing replaces it) */
static int caret;                       /* typing: where in what is typed it goes */
static int addr_tail;                   /* from here on it was filled in, and is selected; 0: nothing was */
static char addr_full[BW_URL_MAX];      /* the whole address of what was filled in */
static int field = -1;                  /* the form field typing goes to, -1: none */
static bool finding;                    /* ... or to the words to find, in the status bar */
static char find_text[60];
static struct bw_place sel_a, sel_b;    /* the text selected, from where to where */
static bool has_sel;
static char status_msg[200];
static int hover = -1;                  /* the link under the pointer */
static bool said;                       /* what was said matters more, until the pointer moves off it */

/* the tabs, each with where it has been */
#define HIST 32
#define MAX_TABS 8
static struct tab {
    struct { char url[BW_URL_MAX]; int32_t scroll, life; } h[HIST];      /* life: the live page it is a place of */
    int32_t id;
    int hn, hpos;
    /* for those not in front: the page */
    char url[BW_URL_MAX], title[80];
    Ptr body, fields;                   /* its bytes; what was typed into its forms */
    size_t n;
    int nfields;
    bool plain;
    enum bw_charset cs;
    int32_t scroll;                     /* -1: the top, or the fragment */
    int16_t vref;
    int32_t dir;
    /* ... or one it is to fetch */
    char want[BW_URL_MAX], from[128];
    bool push, fresh, tried;
    bool secret;                        /* a private one: nothing of it is kept */
    bool to_read;                       /* its page is to be shown by the Reader */
    int32_t want_scroll;
} tabs[MAX_TABS] = { { .hpos = -1 } };
static int ntabs = 1, cur, tab_ids;
#define hist (tabs[cur].h)
#define hist_n (tabs[cur].hn)
#define hist_pos (tabs[cur].hpos)
static int nrestore;                    /* fields already in doc.inputs, to be kept */
static char go_from[128];               /* the host of the page whose link or form it is; "": typed */
static bool go_fresh, as_source, as_reader;     /* past the servers' copies; show the text of it; show the article in it */

/* local files: the folder of the last file opened (links to files beside it work) */
static int16_t file_vref;
static int32_t file_dir;

/* loading */
static struct fetch page_f;
static struct { int tab; bool push, source, reader, google; int32_t want_scroll; } ld;   /* want_scroll: from the history; -1: the top or the fragment */
static char *recv_buf;                  /* the page on its way */
static size_t recv_n;
static bool loading(void) { return F_BUSY(&page_f); }
static bool here(void) { return loading() && ld.tab == cur; }  /* the page in front */

/* pictures: kept from page to page until their room is needed */
enum { P_NONE, P_WANTED, P_COMING, P_HERE, P_BAD };
struct pic {
    int state;
    int32_t ref;
    NFPictureInfo info;
    uint32_t used;                      /* the last page it was on */
    int16_t frame;
    uint32_t turn;                      /* TickCount for the next frame */
    char url[BW_URL_MAX];
};
static struct pic pics[BW_MAX_IMAGES + 40];
static int16_t pic_of[BW_MAX_IMAGES];   /* the page's pictures in pics[] */
static uint32_t page_no;
static bool show_pics = true;
#define PIC_FILE_MAX (6 << 20)
static struct pic_job { struct fetch f; bool sheet; int pic; Ptr buf; int32_t n, cap; } jobs[3];
static bool pics_new;                   /* one has come whose size the page didn't know */
static uint32_t pics_laid;              /* when the page was last laid out for that */

/* a file being saved: one at a time, the others wait their turn (downs) */
static struct { struct fetch f; FSSpec spec; int16_t ref; bool bad; uint32_t shown; int at; } sv;

/* bookmarks */
#define MAX_MARKS 60
static struct { char title[48], url[400]; } marks[MAX_MARKS];
static int nmarks;

/* the page as it goes on the screen */
static struct { GWorldPtr gw; int w, h; } view;

static void go(const char *url, bool push, const char *post, int32_t want_scroll);
static void show_html(const char *html, const char *url, bool push);
static void resolve(const char *ref, char *out, int cap);
static const char *bare(const char *u);
static void complete(void);
static void open_location(void);

/* A search at Google, as an address of the search engine chosen: Google's
 * results are drawn by scripts, so its page would only say to turn them on. */
static bool google_words(const struct bw_url *u, char *url, int cap)
{
    const char *h = u->host, *p = u->path;
    if (bw_starts(h, strlen(h), "www."))
        h += 4;
    if (!bw_starts(h, strlen(h), "google.") || !bw_starts(p, strlen(p), "/search?"))
        return false;
    for (p += 8; *p;) {
        int n = 0;
        while (p[n] && p[n] != '&')
            n++;
        if (n > 2 && p[0] == 'q' && p[1] == '=') {
            char q[BW_URL_MAX];
            bw_copy(q, sizeof q, p + 2, n - 2);
            ksnprintf(url, (size_t)cap, "%s%s", engines[engine].url, q);
            return true;
        }
        p += p[n] ? n + 1 : n;
    }
    return false;
}

/* A page's address without what says how it is shown. */
static const char *plain_url(const char *u)
{
    return bw_starts(u, strlen(u), SOURCE) ? u + strlen(SOURCE) : bw_starts(u, strlen(u), READER) ? u + strlen(READER) : u;
}
static bool reading(void) { return bw_starts(page_url, strlen(page_url), READER); }
static const char *shown_url(void) { return reading() ? plain_url(page_url) : page_url; }     /* in the address field */

static void page_host(const char *url, char *out, int cap)
{
    struct bw_url u;
    url = plain_url(url);
    ksnprintf(out, (size_t)cap, "%s", bw_url_parse(url, &u) ? u.host : "");
}

/* ---- fonts: the core's styles as QuickDraw's ---- */
static const int16_t families[4] = { 21, 2 /* Ninefold Book */, kFontMono, 21 /* Ninefold Grotesque */ };

static void use_style(uint8_t st)
{
    TextFont(families[BW_FAMILY(st)]);
    TextSize(bw_sizes[BW_SIZE_IX(st)]);
    TextFace(BW_FACE(st));                      /* bold 1, italic 2, underline 4: QuickDraw's bits */
}

static int measure(void *ctx, uint8_t st, const char *s, int n)
{
    (void)ctx;
    use_style(st);
    return TextWidth(s, 0, (int16_t)n);
}

static struct { bool known; int a, d; } metric_cache[256];

static void metrics(void *ctx, uint8_t st, int *a, int *d)
{
    (void)ctx;
    if (!metric_cache[st].known) {
        use_style(st);
        FontInfo fi;
        GetFontInfo(&fi);
        metric_cache[st].a = fi.ascent;
        metric_cache[st].d = fi.descent + fi.leading;
        metric_cache[st].known = true;
    }
    *a = metric_cache[st].a;
    *d = metric_cache[st].d;
}

static void colour(uint32_t c)
{
    RGBColor rgb = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&rgb);
}

static void grey(uint16_t v)
{
    RGBColor c = { v, v, v };
    RGBForeColor(&c);
}

/* ---- geometry (local coordinates) ---- */
static Rect port_rect(void)
{
    Rect r;
    GetPortRect(&r);
    return r;
}

static int tabs_h(void) { return ntabs > 1 ? TABS_H : 0; }

static Rect content_rect(void)
{
    Rect p = port_rect();
    Rect c = { (int16_t)(p.top + TB_H + 1 + tabs_h()), p.left, (int16_t)(p.bottom - ST_H), (int16_t)(p.right - SB_W + 1) };
    return c;
}

static Rect button_rect(int i)
{
    static const int16_t x[NBUTTONS] = { 5, 55, 109, 161, 211, 271 }, w[NBUTTONS] = { 48, 52, 50, 48, 58, 50 };
    Rect r = { 3, x[i], TB_H - 2, (int16_t)(x[i] + w[i]) };
    return r;
}

static Rect address_rect(void)
{
    Rect p = port_rect();
    Rect r = { 14, 334, 37, (int16_t)(p.right - BADGE - 12) };
    return r;
}
static Rect badge_rect(void)            /* the lighthouse, as browsers used to have at the right */
{
    Rect p = port_rect();
    Rect r = { 3, (int16_t)(p.right - BADGE - 5), 3 + BADGE, (int16_t)(p.right - 5) };
    return r;
}

static Rect tab_rect(int i)             /* i == ntabs: the + after them */
{
    Rect p = port_rect();
    int w = MIN((p.right - p.left - 30) / ntabs, 190), x = p.left + 2 + i * w;
    Rect r = { (int16_t)(p.top + TB_H + 3), (int16_t)x, (int16_t)(p.top + TB_H + 1 + TABS_H), (int16_t)(i == ntabs ? x + 22 : x + w - 2) };
    return r;
}

static int view_h(void)
{
    Rect c = content_rect();
    return c.bottom - c.top;
}

/* ---- drawing ---- */
static void text_at(int x, int y, const char *s)
{
    MoveTo((int16_t)x, (int16_t)y);
    DrawText(s, 0, (int16_t)strlen(s));
}

static void draw_text_clipped(int x, int y, const char *s, int maxw)
{
    int n = (int)strlen(s);
    if (TextWidth(s, 0, (int16_t)n) <= maxw) {
        text_at(x, y, s);
        return;
    }
    int ell = CharWidth(0xc9);
    while (n > 0 && TextWidth(s, 0, (int16_t)n) + ell > maxw)
        n--;
    MoveTo((int16_t)x, (int16_t)y);
    DrawText(s, 0, (int16_t)n);
    DrawText("\xc9", 0, 1);
}

/* The program's own pictures ('PNG ' and 'JPEG' resources by name, drawn
 * by tools/browserart.py): 0 if there is none of that name. */
static int32_t own_picture(const char *name, NFPictureInfo *info)
{
    uint8_t nm[64];
    if (strlen(name) >= sizeof nm)
        return 0;
    nf_pstr(nm, name);
    Handle h = GetNamedResource(FOUR_CC('P', 'N', 'G', ' '), nm);
    if (!h)
        h = GetNamedResource(FOUR_CC('J', 'P', 'E', 'G'), nm);
    if (!h)
        return 0;
    Size n = GetHandleSize(h);
    int32_t ref = NFOpenPictureData(Gn(deref(h), (uint32_t)n), n, info);
    ReleaseResource(h);
    return MAX(ref, 0);
}

enum { G_BACK, G_FORWARD, G_RELOAD, G_HOME, G_STAR, G_PAST, G_STOP, G_STARRED, G_GLOBE, G_LOCK, G_PAGE, G_HOME16, G_STAR16, G_PAST16, NGLYPHS };

/* A small picture in the window, over the colour (0xRRGGBB) that is there. */
static void draw_glyph(int g, int x, int y, uint32_t on, bool dim)
{
    static const char *const names[NGLYPHS] = { "back", "forward", "reload", "home", "star", "history", "stop", "starred",
                                                "globe16", "lock16", "page16", "home16", "star16", "history16" };
    static struct { bool tried; int32_t ref; } have[NGLYPHS];
    static GWorldPtr gw;
    enum { SIDE = 24 };
    NFPictureInfo info;
    if (!have[g].tried) {
        have[g].tried = true;
        have[g].ref = own_picture(names[g], &info);
    }
    if (!gw)
        gw = NFNewGWorld(SIDE, SIDE);
    if (!gw || !have[g].ref)
        return;
    uint32_t *px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(gw))), SIDE * SIDE * 4);
    int n = g >= G_GLOBE ? 16 : SIDE;
    uint32_t bg = __builtin_bswap32(on);
    for (int i = 0; i < SIDE * SIDE; i++)
        px[i] = bg;
    NFShowPictureOver(have[g].ref, 0, n, n, 0, 0, n, n, px, SIDE);
    for (int i = 0; i < SIDE * SIDE && dim; i++) {      /* grey, and most of the way to the background */
        uint32_t c = __builtin_bswap32(px[i]), v = ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10;
        uint32_t r = (v + 2 * (on >> 16 & 255)) / 3, gr = (v + 2 * (on >> 8 & 255)) / 3, b = (v + 2 * (on & 255)) / 3;
        px[i] = __builtin_bswap32(r << 16 | gr << 8 | b);
    }
    Rect from = { 0, 0, (int16_t)n, (int16_t)n }, to = { (int16_t)y, (int16_t)x, (int16_t)(y + n), (int16_t)(x + n) };
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits(rd32(GetGWorldPixMap(gw)), win + 2, &from, &to, 0, 0);
}

/* The one for a page's address. */
static int glyph_of(const char *url)
{
    url = bw_starts(url, strlen(url), READER) ? plain_url(url) : url;
    int n = (int)strlen(url);
    return bw_starts(url, n, "https:") ? G_LOCK : bw_starts(url, n, "http:") ? G_GLOBE : !strcmp(url, HOME_URL) ? G_HOME16
         : !strcmp(url, MARKS_URL) ? G_STAR16 : !strcmp(url, PAST_URL) ? G_PAST16 : G_PAGE;
}

static bool is_marked(const char *url)
{
    url = bw_starts(url, strlen(url), READER) ? plain_url(url) : url;
    for (int i = 0; i < nmarks; i++)
        if (!strcmp(marks[i].url, url))
            return true;
    return false;
}

static uint32_t bar_colour(void) { return tabs[cur].secret ? 0xcfc6e6 : 0xdddddd; }    /* (lilac: a private tab) */

static int over_button = -1;            /* the one under the pointer */

static bool can_back(void) { return hist_pos > 0; }
static bool can_forward(void) { return hist_pos >= 0 && hist_pos < hist_n - 1; }

static void draw_button(int i, bool pressed)
{
    static const char *const labels[NBUTTONS] = { "Back", "Forward", "Reload", "Home", "Bookmark", "History" };
    Rect r = button_rect(i);
    bool on = i == B_BACK ? can_back() : i == B_FORWARD ? can_forward() : true;
    const char *label = i == B_RELOAD && here() ? "Stop" : labels[i];
    static const uint8_t glyphs[NBUTTONS] = { G_BACK, G_FORWARD, G_RELOAD, G_HOME, G_STAR, G_PAST };
    int g = i == B_RELOAD && here() ? G_STOP : i == B_MARK && is_marked(page_url) ? G_STARRED : glyphs[i];
    bool raised = on && !pressed && over_button == i;
    uint32_t face = pressed ? 0xb8b8b8 : raised ? 0xececec : bar_colour();
    colour(bar_colour());
    PaintRect(&r);
    if (pressed || raised) {
        colour(face);
        PaintRoundRect(&r, 8, 8);
        colour(pressed ? 0x666666 : 0x999999);
        FrameRoundRect(&r, 8, 8);
    }
    draw_glyph(g, (r.left + r.right) / 2 - 12, r.top + 4, face, !on);
    TextFont(kFontSans);
    TextSize(10);
    TextFace(0);
    int w = TextWidth(label, 0, (int16_t)strlen(label));
    grey(on ? 0x1111 : 0x8888);
    text_at((r.left + r.right - w) / 2, r.bottom - 5, label);
}

static char *caret_in;                  /* what the caret is a place of */
static int addr_x;                      /* where the address's first letter was drawn */

/* The caret in s: at its end when typing has just come to it. */
static int caret_at(const char *s)
{
    int n = (int)strlen(s);
    if (caret_in != s || caret > n || caret < 0)
        caret_in = (char *)(uintptr_t)s, caret = n;
    return caret;
}

/* The letter of a line of text that an x is nearest to. */
static int letter_at(const char *s, int n, int x)
{
    int i = 0, was = 0;
    for (; i < n; i++) {
        int w = TextWidth(s, 0, (int16_t)(i + 1));
        if (x < (was + w) / 2)
            break;
        was = w;
    }
    return i;
}

static bool can_read;                   /* there is an article in the page */
enum { READER_W = 48 };
static bool has_reader(void) { return (can_read || reading()) && !addr_focus; }
static Rect reader_rect(void)
{
    Rect r = address_rect();
    Rect b = { (int16_t)(r.top + 3), (int16_t)(r.right - READER_W - 3), (int16_t)(r.bottom - 3), (int16_t)(r.right - 3) };
    return b;
}

static void draw_address(void)
{
    Rect r = address_rect();
    RGBColor white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&white);
    PaintRect(&r);
    grey(addr_focus ? 0x0000 : 0x6666);
    FrameRect(&r);
    if (addr_focus) {
        Rect in = { (int16_t)(r.top + 1), (int16_t)(r.left + 1), (int16_t)(r.bottom - 1), (int16_t)(r.right - 1) };
        FrameRect(&in);
    }
    TextFont(kFontSans);
    TextSize(12);
    TextFace(0);
    /* (a padlock only when the page came over a secure connection) */
    draw_glyph(!addr_focus && !strcmp(address, shown_url()) ? glyph_of(address) : G_GLOBE, r.left + 5, r.top + 4, 0xffffff, addr_focus);
    int left = 22, room = has_reader() ? READER_W + 6 : 3, n = (int)strlen(address);
    int x = r.left + left + 3, w = TextWidth(address, 0, (int16_t)n), at = addr_focus && !addr_all && !addr_tail ? caret_at(address) : n;
    int upto = at == n ? w : TextWidth(address, 0, (int16_t)at);
    Rect clip = { (int16_t)(r.top + 2), (int16_t)(r.left + left), (int16_t)(r.bottom - 2), (int16_t)(r.right - room) };
    if (has_reader()) {                         /* there is an article: the Reader can show it */
        Rect pill = reader_rect();
        colour(reading() ? 0x4c46a0 : 0xe6e6f4);
        PaintRoundRect(&pill, 14, 14);
        colour(reading() ? 0x38327c : 0x9a98c4);
        FrameRoundRect(&pill, 14, 14);
        TextSize(10);
        colour(reading() ? 0xffffff : 0x38327c);
        text_at((pill.left + pill.right - TextWidth("Reader", 0, 6)) / 2, pill.top + 12, "Reader");
        TextSize(12);
    }
    ClipRect(&clip);
    if (addr_focus && x + upto > r.right - room - 7)
        x = r.right - room - 7 - upto;          /* keep the place typed at in view */
    addr_x = x;
    if (addr_focus && (addr_all || addr_tail) && address[0]) {
        int from = addr_all ? 0 : TextWidth(address, 0, (int16_t)addr_tail);
        RGBColor hl = { 0xc000, 0xd000, 0xffff };
        RGBForeColor(&hl);
        Rect s = { (int16_t)(r.top + 4), (int16_t)(x + from - (from ? 0 : 1)), (int16_t)(r.bottom - 4), (int16_t)(x + w + 1) };
        PaintRect(&s);
    }
    grey(0);
    text_at(x, r.top + 16, address);
    if (addr_focus && !addr_all && !addr_tail) {
        MoveTo((int16_t)(x + upto), (int16_t)(r.top + 4));
        LineTo((int16_t)(x + upto), (int16_t)(r.bottom - 5));
    }
    Rect big = { -32000, -32000, 32000, 32000 };
    ClipRect(&big);
}

/* The lighthouse: its beam goes round while a page is on its way, and
 * always finishes the turn. The first of its pictures is the one at rest. */
static int beam;                        /* 0: at rest; else 1 to TURNS */
static void draw_badge(bool pressed)
{
    static int32_t ref = -1;
    static GWorldPtr gw;
    NFPictureInfo info;
    Rect r = badge_rect(), from = { 0, 0, BADGE, BADGE }, edge = { (int16_t)(r.top - 1), (int16_t)(r.left - 1), (int16_t)(r.bottom + 1), (int16_t)(r.right + 1) };
    if (ref < 0) {
        ref = own_picture("badge", &info);
        gw = NFNewGWorld(BADGE, BADGE);
    }
    if (!ref || !gw)
        return;
    uint32_t *px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(gw))), BADGE * BADGE * 4);
    NFShowPictureOver(ref, 0, BADGE * (TURNS + 1), BADGE, beam * BADGE, 0, BADGE, BADGE, px, BADGE);
    for (int i = 0; i < BADGE * BADGE && pressed; i++)
        px[i] = __builtin_bswap32(__builtin_bswap32(px[i]) >> 1 & 0x7f7f7f);
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits(rd32(GetGWorldPixMap(gw)), win + 2, &from, &r, 0, 0);
    colour(0x55517c);
    FrameRect(&edge);
    grey(0);
}

static void step_badge(void)
{
    static uint32_t next;
    bool on = here();
    if ((!on && !beam) || TickCount() < next)
        return;
    next = TickCount() + 3;
    beam = beam < TURNS ? beam + 1 : on ? 1 : 0;
    SetPort(win);
    draw_badge(false);
}

static void draw_toolbar(void)
{
    Rect p = port_rect();
    Rect tb = { p.top, p.left, (int16_t)(p.top + TB_H), p.right };
    colour(bar_colour());
    PaintRect(&tb);
    grey(0xffff);
    MoveTo(tb.left, tb.top);
    LineTo(tb.right, tb.top);
    grey(0x8888);
    MoveTo(tb.left, (int16_t)(tb.bottom));
    LineTo(tb.right, (int16_t)(tb.bottom));
    for (int i = 0; i < NBUTTONS; i++)
        draw_button(i, false);
    draw_address();
    draw_badge(false);
    grey(0);
}

static uint32_t tab_face(int i)
{
    return tabs[i].secret ? (i == cur ? 0xe9e3f8 : 0xbfb4dc) : i == cur ? 0xf4f4f4 : 0xd0d0d0;
}

static void draw_tabs(void)
{
    if (ntabs < 2)
        return;
    Rect p = port_rect();
    Rect all = { (int16_t)(p.top + TB_H + 1), p.left, (int16_t)(p.top + TB_H + 1 + TABS_H), p.right };
    grey(0xbbbb);
    PaintRect(&all);
    grey(0x8888);
    MoveTo(all.left, (int16_t)(all.bottom - 1));
    LineTo(all.right, (int16_t)(all.bottom - 1));
    TextFont(kFontSans);
    TextSize(10);
    TextFace(0);
    for (int i = 0; i <= ntabs; i++) {
        Rect b = tab_rect(i);
        bool front = i == cur;
        if (i < ntabs) {
            Rect in = { (int16_t)(b.top + 1), (int16_t)(b.left + 1), (int16_t)(front ? b.bottom : b.bottom - 1), (int16_t)(b.right - 1) };
            colour(tab_face(i));
            PaintRect(&in);
            grey(0x7777);                       /* the edge, open below in front */
            MoveTo(b.left, (int16_t)(b.bottom - 1));
            LineTo(b.left, (int16_t)(b.top + 2));
            LineTo((int16_t)(b.left + 2), b.top);
            LineTo((int16_t)(b.right - 3), b.top);
            LineTo((int16_t)(b.right - 1), (int16_t)(b.top + 2));
            LineTo((int16_t)(b.right - 1), (int16_t)(b.bottom - 1));
        }
        grey(0x4444);
        int x = b.left + (i < ntabs ? 7 : 6), y = b.top + (i < ntabs ? 6 : 5);
        if (i == ntabs) {
            MoveTo((int16_t)x, (int16_t)(y + 4));
            LineTo((int16_t)(x + 8), (int16_t)(y + 4));
            MoveTo((int16_t)(x + 4), (int16_t)y);
            LineTo((int16_t)(x + 4), (int16_t)(y + 8));
            break;
        }
        MoveTo((int16_t)x, (int16_t)y);
        LineTo((int16_t)(x + 6), (int16_t)(y + 6));
        MoveTo((int16_t)(x + 6), (int16_t)y);
        LineTo((int16_t)x, (int16_t)(y + 6));
        const struct tab *t = &tabs[i];
        const char *name = front ? (doc.title[0] ? doc.title : page_url) : t->title[0] ? t->title : t->url;
        static char source[100];
        if (bw_starts(name, strlen(name), SOURCE)) {
            ksnprintf(source, sizeof source, "Source: %s", bare(name + strlen(SOURCE)));
            name = source;
        }
        bool coming = (loading() && ld.tab == i) || (t->want[0] && !t->tried);
        if (!name[0])
            name = coming ? "Loading\xc9" : "Untitled";
        grey(coming ? 0x7777 : 0x1111);
        TextFace(coming ? italic : 0);
        draw_glyph(glyph_of(front ? page_url : t->url), x + 12, b.top + 1, tab_face(i), coming);
        grey(coming ? 0x7777 : 0x1111);
        draw_text_clipped(x + 31, b.top + 12, name, b.right - x - 36);
        TextFace(0);
    }
    grey(0);
}

static void draw_grow(void)            /* (its lines would go on up, through the toolbar) */
{
    Rect p = port_rect(), corner = { (int16_t)(p.bottom - ST_H), (int16_t)(p.right - SB_W), p.bottom, p.right }, big = { -32000, -32000, 32000, 32000 };
    ClipRect(&corner);
    DrawGrowIcon(win);
    ClipRect(&big);
}

static void draw_status(void)
{
    Rect p = port_rect();
    Rect st = { (int16_t)(p.bottom - ST_H + 1), p.left, p.bottom, (int16_t)(p.right - SB_W + 1) };
    grey(0xe8e8);
    PaintRect(&st);
    grey(0x8888);
    MoveTo(st.left, (int16_t)(st.top - 1));
    LineTo((int16_t)(st.right - 1), (int16_t)(st.top - 1));
    grey(0x2222);
    TextFont(kFontSans);
    TextSize(10);
    TextFace(0);
    const char *s = status_msg;
    char t[BW_URL_MAX];
    if (finding) {
        int x = st.left + 6;
        text_at(x, st.top + 11, "Find:");
        x += TextWidth("Find:", 0, 5) + 6;
        text_at(x, st.top + 11, find_text);
        int fx = x;
        x += TextWidth(find_text, 0, (int16_t)strlen(find_text)) + 1;
        fx += TextWidth(find_text, 0, (int16_t)caret_at(find_text));
        MoveTo((int16_t)fx, (int16_t)(st.top + 2));
        LineTo((int16_t)fx, (int16_t)(st.top + 12));
        x = x + 20 > st.left + 260 ? x + 20 : st.left + 260;
        grey(0x6666);
        draw_text_clipped(x, st.top + 11, status_msg[0] ? status_msg : "Return finds the next one; Escape when you are done.", st.right - x - 6);
        grey(0);
        draw_grow();
        return;
    }
    if (hover >= 0 && hover < doc.nlinks && !here() && !said) {
        bw_url_resolve(doc.base[0] ? doc.base : page_url, doc.pool + doc.links[hover], t, sizeof t);
        if (bw_starts(t, (int)strlen(t), "about:"))  /* (ours, with nowhere to name) */
            t[0] = 0;
        s = t;
    }
    draw_text_clipped(st.left + 6, st.top + 11, s, st.right - st.left - 12);
    grey(0);
    draw_grow();
}

static const char *option_text(const struct bw_input *in, int i, const char **value)
{
    const char *p = doc.pool + in->options;
    while (i--) {
        p += strlen(p) + 1;
        p += strlen(p) + 1;
    }
    if (value)
        *value = p + strlen(p) + 1;
    return p;
}

static void view_pixels(uint32_t **px)
{
    *px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(view.gw))), (uint32_t)(view.w * view.h * 4));
}

static bool on_paper;                   /* the page is being printed, not shown */

/* A box of the style sheets': shadow, inside and edge. false: it is for the paper, which gets plain ones. */
static bool draw_box(const struct bw_box *b, int x, int y, int w, int h, uint32_t back, int solid)
{
    struct paint p = { NULL, view.w, view.h };
    if (on_paper)
        return false;
    view_pixels(&p.px);
    paint_shadow(&p, x, y, w, h, b);
    if (solid)
        paint_fill(&p, x, y, w, h, b->round, back, solid, NULL);
    if (b->nstops)
        paint_fill(&p, x, y, w, h, b->round, 0, 0, b);
    paint_frame(&p, x, y, w, h, b->round, b->thick, b->edge);
    return true;
}

/* A picture in a place at x, y: whole, cut to fill it or repeated. */
static bool draw_pic(const struct pic *p, const struct bw_box *b, int x, int y, int w, int h)
{
    struct paint to = { NULL, view.w, view.h };
    int px, py, tw, th, tiles = 0;
    bool any = false, round = b && (b->round[0] | b->round[1] | b->round[2] | b->round[3]);
    view_pixels(&to.px);
    paint_place(b, w, h, p->info.width, p->info.height, &px, &py, &tw, &th);
    if (round)
        paint_corners(&to, x, y, w, h, b->round, false);
    int x0 = MAX(x, 0), y0 = MAX(y, 0), x1 = MIN(x + w, view.w), y1 = MIN(y + h, view.h);
    bool across = b && b->repeat & 1, down = b && b->repeat & 2;
    px += x, py += y;
    if (across)
        px -= px > x0 ? (px - x0 + tw - 1) / tw * tw : 0, px += px + tw <= x0 ? (x0 - px) / tw * tw : 0;
    if (down)
        py -= py > y0 ? (py - y0 + th - 1) / th * th : 0, py += py + th <= y0 ? (y0 - py) / th * th : 0;
    for (int ty = py; ty < y1; ty += th) {
        for (int tx = px; tx < x1 && tiles < 3000; tx += tw, tiles++) {
            int a = MAX(tx, x0), c = MAX(ty, y0), e = MIN(tx + tw, x1), f = MIN(ty + th, y1);
            if (a < e && c < f)
                any |= !NFShowPictureOver(p->ref, p->frame, tw, th, a - tx, c - ty, e - a, f - c, to.px + c * view.w + a, view.w);
            if (!across)
                break;
        }
        if (!down)
            break;
    }
    if (round)
        paint_corners(&to, x, y, w, h, b->round, true);
    return any;
}

static struct pic *pic_at(const struct bw_run *r)
{
    struct pic *p = r->image >= 0 && pic_of[r->image] >= 0 ? &pics[pic_of[r->image]] : NULL;
    return p && p->state == P_HERE ? p : NULL;
}

/* A line of a text area, from i: where it ends; *next: where the next
 * begins, past the text's end if this is the last. */
static int area_line(const char *s, int i, int width, int *next)
{
    int n = (int)strlen(s), e = i, space = -1;
    for (; e < n && s[e] != '\n'; e++) {
        if (s[e] == ' ')
            space = e;
        else if (e > i && TextWidth(s + i, 0, (int16_t)(e + 1 - i)) > width) {
            e = space > i ? space + 1 : e;
            *next = e;
            return e;
        }
    }
    *next = e + 1;
    return e;
}

static void draw_field(const struct bw_run *r, int ox, int oy)
{
    Rect b = { (int16_t)(oy + r->y), (int16_t)(ox + r->x), (int16_t)(oy + r->y + r->h),
               (int16_t)(ox + r->x + r->w) };
    const struct bw_input *in = r->input >= 0 ? &doc.inputs[r->input] : NULL;
    const struct bw_box *box = r->box >= 0 && !on_paper ? &doc.boxes[r->box] : NULL;
    int up, down, base;
    metrics(NULL, r->style, &up, &down);
    base = b.top + (r->h - up - down) / 2 + up;
    use_style(r->style);
    if (r->kind == BW_FIELD) {
        if (box) {
            draw_box(box, b.left, b.top, r->w, r->h, box->back, box->solid);
            colour(r->rgb);
        } else {
            RGBColor white = { 0xffff, 0xffff, 0xffff };
            RGBForeColor(&white);
            PaintRect(&b);
            grey(r->input == field ? 0 : 0x6666);
            FrameRect(&b);
            grey(0);
        }
        if (in) {
            static char shown[BW_VALUE_MAX];
            bool here_now = r->input == field && !finding && !addr_focus;
            int n = (int)strlen(in->value);
            for (int i = 0; i < n; i++)
                shown[i] = in->type == BW_IN_PASSWORD ? (char)0xa5 : in->value[i];
            shown[n] = 0;
            Rect clip = b;
            clip.left += 2;
            clip.right -= 2;
            ClipRect(&clip);
            Rect cc = { 0, 0, (int16_t)view.h, (int16_t)view.w };
            int pad = box ? MIN(MAX(box->round[0] / 2, 6), 16) : 4, at = here_now ? caret_at(in->value) : 0;
            if (in->area) {
                base = b.top + 4 + up;
                clip.top += 2, clip.bottom -= 2;
                ClipRect(&clip);
            }
            if (!n && in->noptions) {
                RGBColor pale = { 0x8888, 0x8888, 0x8888 };
                if (box && light(box->solid > 127 ? box->back : 0xffffff) < 110)
                    pale.red = pale.green = pale.blue = 0xb4b4;
                RGBForeColor(&pale);
                text_at(b.left + pad, base, doc.pool + in->options);
                colour(box ? r->rgb : 0);
            }
            if (in->area) {
                int fits = MAX((r->h - 8) / (up + down), 1), line = 0, skip = 0;
                for (int i = 0, next = 0; here_now && i <= n; i = next, line++) {       /* down to the line typed on */
                    area_line(shown, i, r->w - 2 * pad - 4, &next);
                    if (at < next || next > n) {
                        skip = MAX(line - fits + 1, 0);
                        break;
                    }
                }
                line = 0;
                for (int i = 0, next = 0; i <= n; i = next, line++) {
                    int e = area_line(shown, i, r->w - 2 * pad - 4, &next), y = base + (line - skip) * (up + down);
                    if (line >= skip) {
                        MoveTo((int16_t)(b.left + pad), (int16_t)y);
                        DrawText(shown + i, 0, (int16_t)(e - i));
                        if (here_now && at >= i && at <= e && (at < next || next > n)) {
                            int cx = b.left + pad + TextWidth(shown + i, 0, (int16_t)(at - i));
                            MoveTo((int16_t)cx, (int16_t)(y - up));
                            LineTo((int16_t)cx, (int16_t)(y + down - 1));
                        }
                    }
                    if (y > b.bottom)
                        break;
                }
            } else {
                int upto = TextWidth(shown, 0, (int16_t)at), x = b.left + pad;
                if (here_now && x + upto > b.right - 2 - pad)
                    x = b.right - 2 - pad - upto;
                text_at(x, base, shown);
                if (here_now) {
                    MoveTo((int16_t)(x + upto), (int16_t)(base - up));
                    LineTo((int16_t)(x + upto), (int16_t)(base + down - 1));
                }
            }
            ClipRect(&cc);
        }
    } else if (r->kind == BW_MENU) {
        Rect cc = { 0, 0, (int16_t)view.h, (int16_t)view.w }, clip = b;
        grey(0xf4f4);
        PaintRoundRect(&b, 8, 8);
        grey(0x2222);
        FrameRoundRect(&b, 8, 8);
        for (int i = 0; i < 5; i++) {           /* the arrow */
            MoveTo((int16_t)(b.right - 16 + i), (int16_t)((b.top + b.bottom) / 2 - 2 + i));
            LineTo((int16_t)(b.right - 8 - i), (int16_t)((b.top + b.bottom) / 2 - 2 + i));
        }
        clip.right -= 19;
        ClipRect(&clip);
        if (in && in->noptions)
            text_at(b.left + 8, b.bottom - 6, option_text(in, in->chosen, NULL));
        ClipRect(&cc);
    } else if (r->kind == BW_BUTTON) {
        if (box) {
            draw_box(box, b.left, b.top, r->w, r->h, box->back, box->solid);
            colour(r->rgb);
        } else {
            grey(0xeeee);
            PaintRoundRect(&b, 8, 8);
            grey(0x2222);
            FrameRoundRect(&b, 8, 8);
        }
        const struct pic *icon = pic_at(r);
        if (icon && !on_paper) {
            int side = doc.images[r->image].w;
            draw_pic(icon, NULL, (b.left + b.right - side) / 2, (b.top + b.bottom - side) / 2, side, side);
            return;
        }
        int w = TextWidth(doc.pool + r->text, 0, (int16_t)r->len);
        MoveTo((int16_t)((b.left + b.right - w) / 2), (int16_t)base);
        DrawText(doc.pool + r->text, 0, (int16_t)r->len);
    } else {                                    /* a check box or a radio button */
        RGBColor white = { 0xffff, 0xffff, 0xffff };
        RGBForeColor(&white);
        if (in && in->type == BW_IN_RADIO)
            PaintOval(&b);
        else
            PaintRect(&b);
        grey(0);
        if (in && in->type == BW_IN_RADIO) {
            FrameOval(&b);
            if (in->checked) {
                Rect d = { (int16_t)(b.top + 3), (int16_t)(b.left + 3), (int16_t)(b.bottom - 3),
                           (int16_t)(b.right - 3) };
                PaintOval(&d);
            }
        } else {
            FrameRect(&b);
            if (in && in->checked) {
                MoveTo((int16_t)(b.left + 2), (int16_t)(b.top + 2));
                LineTo((int16_t)(b.right - 3), (int16_t)(b.bottom - 3));
                MoveTo((int16_t)(b.right - 3), (int16_t)(b.top + 2));
                LineTo((int16_t)(b.left + 2), (int16_t)(b.bottom - 3));
            }
        }
    }
}

static bool place_before(struct bw_place a, struct bw_place b) { return a.run < b.run || (a.run == b.run && a.off < b.off); }

/* A picture for the paper: scaled as finely as is worth it, into the page
 * by CopyBits, as the paper is a recorded picture and not pixels. */
static bool print_picture(const struct pic *p, const struct bw_run *r, int ox, int oy)
{
    int k = MAX(MIN(3, 1400 / MAX(MAX((int)r->w, (int)r->h), 1)), 1), w = r->w * k, h = r->h * k;
    if (w <= 0 || h <= 0 || w > 4000 || h > 4000)
        return false;
    GWorldPtr gw = NFNewGWorld((int16_t)w, (int16_t)h);
    if (!gw)
        return false;
    uint32_t *px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(gw))), (uint32_t)(w * h * 4));
    memset(px, 0xff, (size_t)w * (size_t)h * 4);
    bool ok = !NFShowPictureOver(p->ref, p->frame, w, h, 0, 0, w, h, px, w);
    if (ok) {
        Rect from = { 0, 0, (int16_t)h, (int16_t)w };
        Rect to = { (int16_t)(oy + r->y), (int16_t)(ox + r->x), (int16_t)(oy + r->y + r->h), (int16_t)(ox + r->x + r->w) };
        RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
        RGBForeColor(&black);
        RGBBackColor(&white);
        CopyBits(rd32(GetGWorldPixMap(gw)), view.gw + 2, &from, &to, 0, 0);
    }
    NFDisposeGWorld(gw);
    return ok;
}

/* A background: its colour, its picture, its gradient. */
static void draw_back(const struct bw_run *r, int ox, int oy)
{
    const struct bw_box *b = &doc.boxes[r->box];
    const struct pic *p = pic_at(r);
    struct paint to = { NULL, view.w, view.h };
    int x = ox + (int)r->x, y = oy + (int)r->y;
    view_pixels(&to.px);
    paint_shadow(&to, x, y, r->w, r->h, b);
    if (b->solid)
        paint_fill(&to, x, y, r->w, r->h, b->round, r->rgb, b->solid, NULL);
    for (int i = 0; i < 2; i++)
        if ((i == 0) == b->over) {              /* whichever is behind comes first */
            if (p)
                draw_pic(p, b, x, y, r->w, r->h);
        } else if (b->nstops) {
            paint_fill(&to, x, y, r->w, r->h, b->round, 0, 0, b);
        }
}

/* A picture, or the place kept for one. */
static void draw_picture(const struct bw_run *r, int ox, int oy)
{
    int x0 = MAX(ox + (int)r->x, 0), y0 = MAX(oy + (int)r->y, 0);
    int x1 = MIN(ox + (int)(r->x + r->w), view.w), y1 = MIN(oy + (int)(r->y + r->h), view.h);
    if (x0 >= x1 || y0 >= y1)
        return;
    struct pic *p = r->image >= 0 && pic_of[r->image] >= 0 ? &pics[pic_of[r->image]] : NULL;
    if (p && p->state == P_HERE && on_paper) {
        if (print_picture(p, r, ox, oy))
            return;
    } else if (p && p->state == P_HERE) {
        const struct bw_box *b = r->box >= 0 ? &doc.boxes[r->box] : NULL;
        struct paint to = { NULL, view.w, view.h };
        int x = ox + (int)r->x, y = oy + (int)r->y;
        view_pixels(&to.px);
        if (b)
            paint_shadow(&to, x, y, r->w, r->h, b);
        bool any = draw_pic(p, b, x, y, r->w, r->h);
        if (b)
            paint_frame(&to, x, y, r->w, r->h, b->round, b->thick, b->edge);
        if (any)
            return;
    }
    if (doc.pool[doc.images[r->image].src] == 1)
        return;                                 /* (a drawing that can't be drawn: nothing) */
    Rect b = { (int16_t)y0, (int16_t)x0, (int16_t)y1, (int16_t)x1 }, all = { 0, 0, (int16_t)view.h, (int16_t)view.w };
    grey(0xf4f4);
    PaintRect(&b);
    grey(0xbbbb);
    FrameRect(&b);
    if (r->len && b.bottom - b.top > 14) {
        ClipRect(&b);
        TextFont(kFontSans);
        TextSize(10);
        TextFace(0);
        grey(0x6666);
        MoveTo((int16_t)(b.left + 4), (int16_t)(b.top + 12));
        DrawText(doc.pool + r->text, 0, (int16_t)r->len);
        ClipRect(&all);
    }
}

/* A part of the page's text, in a colour, behind a run of it. */
static void draw_behind(int i, int ox, int oy, struct bw_place sel_a, struct bw_place sel_b, uint32_t rgb)
{
    const struct bw_run *r = &doc.runs[i];
    if (i < sel_a.run || i > sel_b.run)
        return;
    int from = i == sel_a.run ? sel_a.off : 0, to = i == sel_b.run ? MIN(sel_b.off, (int)r->len) : r->len;
    if (from >= to)
        return;
    const char *t = doc.pool + r->text;
    int a, d, x = TextWidth(t, 0, (int16_t)from), w = TextWidth(t, 0, (int16_t)to) - x;
    /* the space to the next run on the line, if that is selected too */
    if (i < sel_b.run && to == r->len && doc.runs[i + 1].kind == BW_TEXT && doc.runs[i + 1].y == r->y && doc.runs[i + 1].join != BW_CELL &&
        doc.runs[i + 1].x > r->x)
        w = doc.runs[i + 1].x - r->x - x;
    metrics(NULL, r->style, &a, &d);
    use_style(r->style);
    Rect b = { (int16_t)(oy + r->y - a), (int16_t)(ox + r->x + x), (int16_t)(oy + r->y + d), (int16_t)(ox + r->x + x + w) };
    colour(rgb);
    PaintRect(&b);
}

/* All the places the words looked for are, while Find is open. */
#define MAX_FOUND 1000
static struct { struct bw_place a, b; } found[MAX_FOUND];
static int nfound, found_now = -1;

/* What is selected, and what was found. */
static void draw_selected(int i, int ox, int oy)
{
    for (int k = 0; k < nfound && found[k].a.run <= i; k++)
        draw_behind(i, ox, oy, found[k].a, found[k].b, k == found_now ? 0xffb347 : 0xfff07a);
    if (has_sel && (found_now < 0 || !nfound))
        draw_behind(i, ox, oy, sel_a, sel_b, 0xb4d0ff);
}

/* The next run to paint: those of a layer, then those of the one in front. */
static void next_run(int *run, int *layer)
{
    if (++*run >= doc.nruns)
        *run = 0, ++*layer;
}

/* Paints the page off the screen. */
static int print_x, print_y;            /* the paper's edges */
static void paint_page(void)
{
    SetPort(view.gw);
    Rect all = { 0, 0, (int16_t)view.h, (int16_t)view.w };
    ClipRect(&all);
    if (on_paper) {
        Rect sheet = { (int16_t)print_y, (int16_t)print_x, (int16_t)(print_y + view.h), (int16_t)(print_x + view.w) };
        ClipRect(&sheet);
    } else {
        colour(doc.bg);
        PaintRect(&all);
    }
    int ox = print_x, oy = print_y - (int)scroll;
    int32_t top = scroll - 40, bottom = scroll + view.h + 40;
    for (int k = 0, layer = 0; layer < 8; next_run(&k, &layer)) {
        int i = k;
        const struct bw_run *r = &doc.runs[i];
        if (!(doc.layers >> layer & 1) || k >= doc.nruns) {
            k = doc.nruns;
            continue;
        }
        if (r->layer != layer || r->y > bottom || r->y + r->h < top)
            continue;                           /* (not "that's all": tables go back up) */
        switch (r->kind) {
        case BW_TEXT:
            use_style(r->style);
            draw_selected(i, ox, oy);
            colour(r->rgb);
            MoveTo((int16_t)(ox + r->x), (int16_t)(oy + r->y));
            DrawText(doc.pool + r->text, 0, (int16_t)r->len);
            break;
        case BW_FILL:
        case BW_FRAME: {
            int32_t y0 = MAX(oy + r->y, -10), y1 = MIN(oy + r->y + r->h, print_y + view.h + 10);
            Rect b = { (int16_t)y0, (int16_t)(ox + r->x), (int16_t)y1, (int16_t)(ox + r->x + r->w) };
            if (r->box >= 0 && !on_paper) {
                const struct bw_box *box = &doc.boxes[r->box];
                struct paint to = { NULL, view.w, view.h };
                view_pixels(&to.px);
                if (r->kind == BW_FILL)
                    draw_back(r, ox, oy);
                else
                    paint_frame(&to, ox + r->x, oy + r->y, r->w, r->h, box->round, box->thick, r->rgb);
                break;
            }
            colour(r->rgb);
            if (r->kind == BW_FILL)
                PaintRect(&b);
            else
                FrameRect(&b);
            break;
        }
        case BW_IMAGE:
            draw_picture(r, ox, oy);
            break;
        case BW_RULE:
            grey(0x9999);
            MoveTo((int16_t)(ox + r->x), (int16_t)(oy + r->y));
            LineTo((int16_t)(ox + r->x + r->w), (int16_t)(oy + r->y));
            grey(0xdddd);
            MoveTo((int16_t)(ox + r->x), (int16_t)(oy + r->y + 1));
            LineTo((int16_t)(ox + r->x + r->w), (int16_t)(oy + r->y + 1));
            break;
        case BW_BULLET: {
            int a, d;
            metrics(NULL, r->style, &a, &d);
            int cy = oy + r->y - a / 3;
            Rect b = { (int16_t)(cy - 3), (int16_t)(ox + r->x), (int16_t)(cy + 3), (int16_t)(ox + r->x + 6) };
            colour(r->rgb);
            if (r->h <= 1)
                PaintOval(&b);
            else if (r->h == 2)
                FrameOval(&b);
            else
                PaintRect(&b);
            break;
        }
        default:
            draw_field(r, ox, oy);
            break;
        }
    }
    grey(0);
    TextFace(0);
}

/* Copies a part of the painted page to the window. */
static void show_part(const Rect *part)
{
    SetPort(win);
    Rect c = content_rect();
    Rect to = { (int16_t)(part->top + c.top), (int16_t)(part->left + c.left), (int16_t)(part->bottom + c.top), (int16_t)(part->right + c.left) };
    RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
    ClipRect(&c);
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits(rd32(GetGWorldPixMap(view.gw)), win + 2, part, &to, 0, 0);
    Rect big = { -32000, -32000, 32000, 32000 };
    ClipRect(&big);
}

static void draw_page(void)
{
    if (!view.gw)
        return;
    paint_page();
    Rect all = { 0, 0, (int16_t)view.h, (int16_t)view.w };
    show_part(&all);
}

static void draw_all(void)
{
    draw_toolbar();
    draw_tabs();
    draw_page();
    draw_status();
    DrawControls(win);
}

static void redraw_page(void)
{
    draw_page();
}

static void put_clip(const char *s, int n);
static void set_status(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(status_msg, sizeof status_msg, fmt, ap);
    va_end(ap);
    if (win) {
        SetPort(win);
        draw_status();
    }
}

static bool live_scrolled_by;           /* the page's scripts are to hear of it */

/* ---- scrolling ---- */
static int32_t max_scroll(void)
{
    int32_t m = doc.height - view_h();
    return m > 0 ? m : 0;
}

static void sync_bar(void)
{
    int32_t m = max_scroll();
    scale = (int)(m / 30000) + 1;
    SetControlMaximum(vbar, (int16_t)(m / scale));
    SetControlValue(vbar, (int16_t)(scroll / scale));
}

static void scroll_to(int32_t y)
{
    if (y > max_scroll())
        y = max_scroll();
    if (y < 0)
        y = 0;
    if (y == scroll)
        return;
    scroll = y;
    live_scrolled_by = true;
    sync_bar();
    redraw_page();
}

static void scroll_action(ControlHandle c, int16_t part)
{
    (void)c;
    int page = view_h() - LINE_STEP;
    if (part == inUpButton)
        scroll_to(scroll - LINE_STEP);
    else if (part == inDownButton)
        scroll_to(scroll + LINE_STEP);
    else if (part == inPageUp)
        scroll_to(scroll - page);
    else if (part == inPageDown)
        scroll_to(scroll + page);
}

static void place_bar(void)
{
    Rect p = port_rect();
    MoveControl(vbar, (int16_t)(p.right - SB_W + 1), (int16_t)(p.top + TB_H + tabs_h()));
    SizeControl(vbar, SB_W, (int16_t)(p.bottom - p.top - TB_H - tabs_h() - ST_H + 2));
}

/* ---- pictures ---- */
static void resolve(const char *ref, char *out, int cap) { bw_url_resolve(doc.base[0] ? doc.base : page_url, ref, out, cap); }

/* The address a picture is fetched from: a secure page's pictures come
 * securely too. */
static void picture_url(const char *src, char *out, int cap)
{
    static char t[BW_URL_MAX];
    if (src[0] == 1 || bw_starts(src, strlen(src), "data:")) {  /* in the page or a sheet: by what it is, wherever that stands */
        uint32_t h = 2166136261u;
        int from = src[0] != 1 ? 0 : (int)strlen(src) > 42 ? 42 : (int)strlen(src);  /* (the shapes' colours) */
        for (const char *c = src + from; *c; c++)
            h = (h ^ (uint8_t)*c) * 16777619u;
        ksnprintf(out, (size_t)cap, INSIDE_URL "%c%08x%08x", src[0] == 1 ? src[1] : 'c', (unsigned)h, (unsigned)strlen(src));
        if (src[0] == 1)                        /* (what it is, its two colours) */
            bw_cat(out, cap, src + 2, 8), bw_cat(out, cap, src + 26, 16);
        return;
    }
    resolve(src, t, sizeof t);
    if (bw_starts(page_url, strlen(page_url), "https:") && bw_starts(t, strlen(t), "http:"))
        ksnprintf(out, (size_t)cap, "https:%s", t + 5);
    else
        ksnprintf(out, (size_t)cap, "%s", t);
}

static int find_pic(const char *url)
{
    for (int i = 0; i < (int)ARRAY_SIZE(pics); i++)
        if (pics[i].state && !strcmp(pics[i].url, url))
            return i;
    return -1;
}

static void drop_pic(int i)
{
    if (pics[i].state == P_HERE)
        NFClosePicture(pics[i].ref);
    pics[i].state = P_NONE;
}

/* Lets go of the picture not seen for longest, not one of this page's. */
static bool drop_oldest(void)
{
    int best = -1;
    for (int i = 0; i < (int)ARRAY_SIZE(pics); i++)
        if (pics[i].state && pics[i].state != P_COMING && pics[i].used != page_no && (best < 0 || pics[i].used < pics[best].used))
            best = i;
    if (best >= 0)
        drop_pic(best);
    return best >= 0;
}

static bool picture_size(void *ctx, const char *src, int *w, int *h)
{
    (void)ctx;
    static char url[BW_URL_MAX];
    picture_url(src, url, sizeof url);
    int i = find_pic(url);
    if (i < 0 || pics[i].state != P_HERE)
        return false;
    *w = pics[i].info.width;
    *h = pics[i].info.height;
    return true;
}

/* ---- pictures in the page itself: drawings, and "data:" ---- */

static void open_inside(struct pic *p, const char *src)
{
    const char *s = src;
    int n = (int)strlen(src), len;
    p->state = P_BAD;
    if (src[0] == 1) {
        uint32_t from = hex8(src + 10), to = hex8(src + 18);
        if (from >= to || to > laid_n)
            return;
        s = laid_html + from;
        n = (int)(to - from);
    }
    int32_t cap = n + 100000;
    Ptr buf = NewPtr(cap);
    if (!buf)
        return;
    char *d = Gn(buf, (uint32_t)cap);
    len = src[0] == 1 && src[1] == 's' ? drawing_bytes(s, n, hex8(src + 26), (int32_t)hex8(src + 34), src + 42, d, cap) : data_bytes(s, n, d);
    int32_t ref = 0;
    while (len > 0 && (ref = NFOpenPictureData(d, len, &p->info)) == memFullErr && drop_oldest())
        ;
    DisposePtr(buf);
    if (ref <= 0)
        return;
    p->ref = ref;
    p->state = P_HERE;
    p->turn = TickCount() + (uint32_t)NFPictureDelay(ref, 0) * 60 / 1000;
}

/* After laying out: which pictures the page has, and which to fetch. */
static void list_pics(void)
{
    static char url[BW_URL_MAX];
    for (int k = 0; k < doc.nimages; k++) {
        picture_url(doc.pool + doc.images[k].src, url, sizeof url);
        int i = find_pic(url);
        if (i < 0) {
            do {
                for (i = 0; i < (int)ARRAY_SIZE(pics) && pics[i].state; i++)
                    ;
            } while (i == (int)ARRAY_SIZE(pics) && drop_oldest());
            if (i < (int)ARRAY_SIZE(pics)) {
                memset(&pics[i], 0, sizeof pics[i]);
                ksnprintf(pics[i].url, sizeof pics[i].url, "%s", url);
                pics[i].state = P_WANTED;
                if (bw_starts(url, strlen(url), PIC_URL)) {     /* one of the program's own */
                    pics[i].ref = own_picture(url + strlen(PIC_URL), &pics[i].info);
                    pics[i].state = pics[i].ref ? P_HERE : P_BAD;
                } else if (bw_starts(url, strlen(url), INSIDE_URL)) {
                    pics[i].used = page_no;     /* (not to be let go of to make room for itself) */
                    open_inside(&pics[i], doc.pool + doc.images[k].src);
                    pics_new = pics_new || (pics[i].state == P_HERE && !doc.images[k].w);
                }
            } else {
                i = -1;
            }
        }
        pic_of[k] = (int16_t)i;
        if (i >= 0)
            pics[i].used = page_no;
    }
}

static void need_view(void)
{
    Rect c = content_rect();
    int w = c.right - c.left, h = c.bottom - c.top;
    if (view.gw && view.w == w && view.h == h)
        return;
    if (view.gw)
        NFDisposeGWorld(view.gw);
    view.gw = NFNewGWorld((int16_t)w, (int16_t)h);
    view.w = w;
    view.h = h;
}

/* ---- pages read before ---- */
#define MAX_PAST 400
static struct past { uint32_t when, hash; char title[72], url[400]; } past[MAX_PAST];   /* the latest last */
static int npast;
static bool past_changed;

static uint32_t url_hash(const char *u)         /* without the #part */
{
    uint32_t h = 2166136261u;
    for (; *u && *u != '#'; u++)
        h = (h ^ (uint8_t)*u) * 16777619u;
    return h;
}

static bool same_page(const char *a, const char *b)
{
    while (*a && *a == *b && *a != '#')
        a++, b++;
    return (!*a || *a == '#') && (!*b || *b == '#');
}

static int find_past(const char *url)
{
    uint32_t h = url_hash(url);
    for (int i = npast - 1; i >= 0; i--)
        if (past[i].hash == h && same_page(past[i].url, url))
            return i;
    return -1;
}

static void add_past(uint32_t when, const char *title, const char *url)
{
    url = plain_url(url);
    if (!keep_past || !bw_starts(url, strlen(url), "http") || strlen(url) >= sizeof past[0].url)
        return;
    int i = find_past(url);
    if (i < 0 && npast == MAX_PAST)
        i = 0;
    if (i >= 0) {
        memmove(&past[i], &past[i + 1], sizeof past[0] * (size_t)(npast - i - 1));
        npast--;
    }
    struct past *p = &past[npast++];
    int n = 0;
    p->when = when;
    p->hash = url_hash(url);
    for (; *title && n < (int)sizeof p->title - 1; title++)
        p->title[n++] = (uint8_t)*title < ' ' ? ' ' : *title;
    p->title[n] = 0;
    ksnprintf(p->url, sizeof p->url, "%s", url);
    past_changed = true;
}

static bool link_visited(void *ctx, const char *href)
{
    (void)ctx;
    static char url[BW_URL_MAX];
    if (href[0] == '#' || !npast)
        return false;
    resolve(href, url, sizeof url);
    return find_past(url) >= 0;
}

/* "http://www." isn't what anyone types first. */
static const char *bare(const char *u)
{
    if (bw_starts(u, strlen(u), "http://"))
        u += 7;
    else if (bw_starts(u, strlen(u), "https://"))
        u += 8;
    return bw_starts(u, strlen(u), "www.") ? u + 4 : u;
}

/* What is typed in the address bar, gone on with from the pages read before
 * and the bookmarks: the site first, then, after a slash, the page. What
 * was added is selected, so typing on takes its place. */
static void complete(void)
{
    int n = (int)strlen(address), k = 0;
    const char *typed = bare(address), *url = NULL;
    int tn = (int)strlen(typed);
    addr_full[0] = 0;
    if (!tn || typed[0] == ' ' || typed[tn - 1] == '/')     /* (with a slash at its end it is a place already) */
        return;
    bool page = false;
    for (int i = 0; i < tn; i++)
        page = page || typed[i] == '/';
    for (int i = npast + nmarks - 1; i >= 0; i--) {
        const char *u = i >= nmarks ? past[i - nmarks].url : marks[i].url, *b = bare(u);
        for (k = 0; k < tn && b[k] && (page ? b[k] == typed[k] : bw_lower(b[k]) == bw_lower(typed[k])); k++)
            ;
        if (k == tn && !b[k])
            return;                             /* a page read before is what it says */
        if (k == tn && bw_starts(u, strlen(u), "http") && !url)
            url = u;
    }
    if (!url)
        return;
    const char *b = bare(url);
    int end = (int)strlen(b);
    if (!page)
        for (end = 0; b[end] && b[end] != '/'; end++)
            ;
    if (end <= tn || n + end - tn + 1 >= (int)sizeof address)
        return;
    bw_copy(addr_full, sizeof addr_full, url, (int)(b - url) + end);
    memcpy(address + n, b + tn, (size_t)(end - tn));
    address[n + end - tn] = 0;
    addr_tail = n;
}

/* ---- the style sheets of pages, fetched like their pictures ---- */
#define SHEET_FILE_MAX (1 << 20)
static struct sheet { int state; Ptr buf; int32_t n; uint32_t used; char url[BW_URL_MAX]; } sheets[BW_MAX_SHEETS + 8];
static int16_t sheet_of[BW_MAX_SHEETS];
static bool sheets_new;

static int find_sheet(const char *url)
{
    for (int i = 0; i < (int)ARRAY_SIZE(sheets); i++)
        if (sheets[i].state && !strcmp(sheets[i].url, url))
            return i;
    return -1;
}

static void drop_sheet(int i)
{
    if (sheets[i].buf)
        DisposePtr(sheets[i].buf);
    sheets[i].buf = 0;
    sheets[i].state = P_NONE;
}

static bool sheet_text(void *ctx, const char *href, const char **css, size_t *n)
{
    (void)ctx;
    static char url[BW_URL_MAX];
    picture_url(href, url, sizeof url);
    int i = find_sheet(url);
    if (i < 0 || sheets[i].state != P_HERE)
        return false;
    *css = Gn(sheets[i].buf, (uint32_t)sheets[i].n);
    *n = (size_t)sheets[i].n;
    return true;
}

/* After laying out: which sheets the page has, and which to fetch. */
static void list_sheets(void)
{
    static char url[BW_URL_MAX];
    for (int k = 0; k < doc.nsheets; k++) {
        picture_url(doc.pool + doc.sheets[k], url, sizeof url);
        int i = find_sheet(url);
        for (int j = 0; j < (int)ARRAY_SIZE(sheets) && i < 0; j++)
            if (!sheets[j].state)
                i = j;
        if (i < 0) {                            /* the one not used for longest goes */
            for (int j = 0; j < (int)ARRAY_SIZE(sheets); j++)
                if (sheets[j].state != P_COMING && sheets[j].used != page_no && (i < 0 || sheets[j].used < sheets[i].used))
                    i = j;
            if (i >= 0)
                drop_sheet(i);
        }
        sheet_of[k] = (int16_t)i;
        if (i < 0)
            continue;
        if (!sheets[i].state) {
            ksnprintf(sheets[i].url, sizeof sheets[i].url, "%s", url);
            sheets[i].state = P_WANTED;
        }
        sheets[i].used = page_no;
    }
}

/* ---- the page ---- */
#include "alive.h"

static int print_width;                 /* not 0: laid out for paper, this wide */
static Ptr keep_copy(const void *d, size_t n);
static void find_all(void);
static void tab_leave(void);
static void tab_enter(int k);
static void tab_show(int k);

static void lay_out(void)
{
    need_view();
    has_sel = false;
    /* keep what was typed into the fields */
    int nkeep = doc.ninputs;
    Ptr kept = nkeep ? keep_copy(doc.inputs, sizeof doc.inputs[0] * (size_t)nkeep) : 0;
    const struct bw_input *keep = kept ? Gn(kept, (uint32_t)(sizeof doc.inputs[0] * (size_t)nkeep)) : NULL;
    SetPort(win);
    Rect c = content_rect();
    doc.pool = pool;
    doc.pool_cap = sizeof pool;
    doc.runs = runs;
    doc.runs_cap = (int)(sizeof runs / sizeof runs[0]);
    doc.measure = measure;
    doc.metrics = metrics;
    doc.picture = show_pics ? picture_size : NULL;
    doc.sheet = sheet_text;
    doc.no_sheets = !use_sheets;
    doc.visited = link_visited;
    doc.zoom = zoom;
    size_t n;
    enum bw_charset cs;
    const char *html = live_source(&n, &cs);
    laid_html = html, laid_n = n;
    doc.inside = show_pics;
    doc.tall = view.h;
    bw_layout(&doc, html, n, cs, body_plain, print_width ? print_width : c.right - c.left);
    if (keep && doc.ninputs == nkeep && (!alive || !live_begun))        /* (a live page's tree has them) */
        for (int i = 0; i < nkeep; i++)
            if (doc.inputs[i].type == keep[i].type && doc.inputs[i].noptions == keep[i].noptions) {
                memcpy(doc.inputs[i].value, keep[i].value, sizeof keep[i].value);
                doc.inputs[i].checked = keep[i].checked;
                doc.inputs[i].chosen = keep[i].chosen;
            }
    if (kept)
        DisposePtr(kept);
    if (finding)
        find_all();
    list_pics();
    list_sheets();
    TextFont(kFontSans);
    TextSize(12);
    TextFace(0);
}

/* Laying the same page out again, for another width or because pictures
 * have come: what was at the top of the window stays there. */
static void lay_out_again(void)
{
    static char words[400], chosen[2][2000];
    int len = -1, nth = 0, sel = has_sel ? bw_copy_text(&doc, sel_a, sel_b, chosen[0], sizeof chosen[0]) : 0;
    struct bw_place a = sel_a, b = sel_b;
    int32_t dy = 0;
    if (scroll > 0)
        for (int i = 0; i < doc.nruns && len < 0; i++) {
            const struct bw_run *r = &doc.runs[i];
            if (r->kind != BW_TEXT || r->y < scroll || r->len < 3)
                continue;
            len = r->len < (int)sizeof words ? r->len : (int)sizeof words;
            memcpy(words, doc.pool + r->text, (size_t)len);
            dy = r->y - scroll;
            for (int j = 0; j < i; j++)
                nth += doc.runs[j].kind == BW_TEXT && doc.runs[j].len >= len && !memcmp(doc.pool + doc.runs[j].text, words, (size_t)len);
        }
    lay_out();
    for (int i = 0; i < doc.nruns && len > 0; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->kind == BW_TEXT && r->len >= len && !memcmp(doc.pool + r->text, words, (size_t)len) && !nth--) {
            scroll = r->y - dy;
            break;
        }
    }
    scroll = MAX(MIN(scroll, max_scroll()), 0);
    sync_bar();
    if (sel && a.run < doc.nruns && b.run <= doc.nruns && bw_copy_text(&doc, a, b, chosen[1], sizeof chosen[1]) == sel && !memcmp(chosen[0], chosen[1], (size_t)sel))
        sel_a = a, sel_b = b, has_sel = true;   /* what was selected is there still */
}

static void set_title(void)
{
    uint8_t t[256];
    char s[160];
    if (doc.title[0])
        ksnprintf(s, sizeof s, "%s", doc.title);
    else {
        struct bw_url u;
        if (bw_starts(page_url, strlen(page_url), SOURCE))
            ksnprintf(s, sizeof s, "Source of %s", page_url + strlen(SOURCE));
        else if (bw_url_parse(page_url, &u) && u.host[0])
            ksnprintf(s, sizeof s, "%s", u.host);
        else
            ksnprintf(s, sizeof s, "Ninefold Navigator");
    }
    if (tabs[cur].secret && strcmp(page_url, "about:private"))
        ksnprintf(s + strlen(s), sizeof s - strlen(s), " (Private)");
    SetWTitle(win, nf_pstr(t, s));
}

static void free_buf(struct pic_job *j)
{
    if (j->buf)
        DisposePtr(j->buf);
    j->buf = 0;
    j->n = j->cap = 0;
}

static void stop_pics(void)
{
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++) {
        if (F_BUSY(&jobs[i].f)) {
            fetch_stop(&jobs[i].f);
            if (jobs[i].sheet)
                sheets[jobs[i].pic].state = P_WANTED;
            else
                pics[jobs[i].pic].state = P_WANTED;
        }
        free_buf(&jobs[i]);
    }
}

/* Where a tab has been: one place more, or the same one, by its last address. */
static void push_hist(struct tab *t, const char *url, bool push, int32_t was)
{
    if (push) {
        if (t->hpos >= 0)
            t->h[t->hpos].scroll = was;
        if (t->hpos >= HIST - 1) {
            memmove(&t->h[0], &t->h[1], sizeof t->h[0] * (HIST - 1));
            t->hpos--;
        }
        t->hpos++;
        t->hn = t->hpos + 1;
    }
    if (t->hpos >= 0 && url[0])
        ksnprintf(t->h[t->hpos].url, sizeof t->h[0].url, "%s", url), t->h[t->hpos].life = 0;
}

/* ---- the Reader ---- */
/* The page in front as it was sent, while the Reader shows its article. */
static struct { Ptr body; size_t n; bool plain; enum bw_charset cs; int32_t scroll; } whole;
static uint32_t read_look;              /* when to look for an article again (scripts bring some) */
static int read_looks;

static void whole_forget(void)
{
    if (whole.body)
        DisposePtr(whole.body);
    whole.body = 0;
}

/* The article in h[0..n), made into the page in body. false: there is none. */
static bool make_article(const char *h, size_t n, enum bw_charset cs, const char *url)
{
    Ptr room = NewPtr(RD_ROOM), to = NewPtr(BODY_MAX);
    size_t k = 0;
    if (room && to) {
        k = rd_article(h, n, doc.base[0] ? doc.base : url, reader_look, Gn(room, RD_ROOM), Gn(to, BODY_MAX), BODY_MAX);
        if (k) {
            memcpy(body, Gn(to, BODY_MAX), k);
            body_n = k;
            body_cs = cs;
            body_plain = false;
        }
    }
    if (room)
        DisposePtr(room);
    if (to)
        DisposePtr(to);
    return k > 0;
}

/* Is there an article in the page in front? */
static void look_for_article(void)
{
    struct bw_url u;
    bool was = can_read;
    can_read = false;
    if (reading() || body_plain || !bw_url_parse(page_url, &u) || !(bw_eq(u.scheme, "http") || bw_eq(u.scheme, "https") || bw_eq(u.scheme, "file")) || !strcmp(u.path, "/"))
        return;                                 /* (the front of a site is no article) */
    Ptr room = NewPtr(RD_ROOM);
    if (!room)
        return;
    size_t n;
    enum bw_charset cs;
    const char *h = live_source(&n, &cs);
    can_read = rd_article(h, n, "", 0, Gn(room, RD_ROOM), NULL, 0) > 0;
    DisposePtr(room);
    if (can_read != was && !addr_focus) {
        SetPort(win);
        draw_address();
    }
}

static void step_reader(void)           /* a page its scripts fill: look again a few times */
{
    if (!alive || can_read || read_looks >= 5 || TickCount() < read_look || here())
        return;
    read_looks++;
    read_look = TickCount() + 60u * (uint32_t)(1 + read_looks);
    look_for_article();
}

/* The page in body[] is ready: lay it out and show it. */
static void page_ready(const char *url, bool push, int32_t want_scroll)
{
    live_end();
    stop_pics();
    page_no++;
    pics_new = sheets_new = false;
    if (as_source)
        body_plain = true;
    if (as_reader) {
        static struct bw_url u;
        doc.base[0] = 0;
        whole_forget();
        whole.body = keep_copy(body, body_n);
        whole.n = body_n, whole.plain = body_plain, whole.cs = body_cs, whole.scroll = 0;
        as_reader = !body_plain && bw_url_parse(url, &u) && make_article(body, body_n, body_cs, url);
        if (!as_reader)
            ksnprintf(status_msg, sizeof status_msg, "There is no article on this page for the Reader to show.");
    }
    ksnprintf(page_url, sizeof page_url, "%s%s", as_source ? SOURCE : as_reader ? READER : "", url);
    as_source = as_reader = false;
    if (!reading())
        whole_forget();
    finding = false;
    nfound = 0;
    ksnprintf(address, sizeof address, "%s", shown_url());
    addr_tail = 0;
    addr_focus = false;
    field = -1;
    hover = -1;
    doc.ninputs = nrestore;
    bool typed = nrestore > 0;
    nrestore = 0;
    size_t gap;
    if (!body_plain && body_n + 6 <= BODY_MAX && (gap = bw_body_gap(body, body_n)) < body_n) {
        memmove(body + gap + 6, body + gap, body_n - gap);
        memcpy(body + gap, "<body>", 6);
        body_n += 6;
    }
    live_begin(page_url);
    lay_out();
    for (int i = 0; i < doc.ninputs && typed && alive; i++)
        if (doc.inputs[i].type != BW_IN_HIDDEN && doc.inputs[i].type != BW_IN_SUBMIT)
            live_send_field(i);
    push_hist(&tabs[cur], page_url, push, scroll);
    if (alive)
        hist[hist_pos].life = live_no;
    scroll = 0;
    struct bw_url u;
    if (want_scroll >= 0)
        scroll = want_scroll;
    else if (bw_url_parse(url, &u) && u.frag[0]) {
        int32_t y = bw_anchor_y(&doc, u.frag);
        if (y >= 0)
            scroll = y;
    }
    if (scroll > max_scroll())
        scroll = max_scroll();
    sync_bar();
    set_title();
    if (doc.truncated)
        ksnprintf(status_msg, sizeof status_msg, "The page is too big: only its beginning is shown.");
    else if (!status_msg[0])
        ksnprintf(status_msg, sizeof status_msg, "%s", doc.title[0] ? doc.title : "Done");
    can_read = false;
    read_looks = 0;
    read_look = TickCount() + 90;
    addr_focus = true;                          /* (it is all drawn in a moment) */
    look_for_article();
    addr_focus = false;
    SetPort(win);
    draw_all();
}

/* To the Reader and back: the same place, shown another way. */
static void toggle_reader(void)
{
    static char url[BW_URL_MAX];
    ksnprintf(url, sizeof url, "%s", plain_url(page_url));
    if (reading()) {
        if (!whole.body) {
            go(url, false, NULL, -1);
            return;
        }
        int32_t at = whole.scroll;
        memcpy(body, Gn(whole.body, (uint32_t)whole.n), whole.n);
        body_n = whole.n;
        body_plain = whole.plain;
        body_cs = whole.cs;
        whole_forget();
        status_msg[0] = 0;
        page_ready(url, false, at);
        return;
    }
    size_t n;
    enum bw_charset cs;
    const char *h = live_source(&n, &cs);
    whole_forget();
    whole.body = keep_copy(body, body_n);
    whole.n = body_n;
    whole.plain = body_plain;
    whole.cs = body_cs;
    whole.scroll = scroll;
    if (!make_article(h, n, cs, url)) {
        whole_forget();
        SysBeep(1);
        set_status("There is no article on this page for the Reader to show.");
        return;
    }
    static char as[BW_URL_MAX];
    ksnprintf(as, sizeof as, "%s%s", READER, url);
    status_msg[0] = 0;
    page_ready(as, false, 0);
}

/* An HTML page made here (the start page, errors). */
static void show_html(const char *html, const char *url, bool push)
{
    size_t n = strlen(html);
    if (n > BODY_MAX)
        n = BODY_MAX;
    memcpy(body, html, n);
    body_n = n;
    body_plain = false;
    body_cs = BW_MACROMAN;
    status_msg[0] = 0;
    page_ready(url, push, -1);
}

/* Text as it is written in HTML. */
static void html_text(char *out, int cap, const char *s)
{
    int n = 0;
    for (; *s && n + 8 < cap; s++) {
        const char *r = *s == '&' ? "&amp;" : *s == '<' ? "&lt;" : *s == '"' ? "&quot;" : NULL;
        if (r)
            n += ksnprintf(out + n, (size_t)(cap - n), "%s", r);
        else
            out[n++] = *s;
    }
    out[n] = 0;
}

static void error_page(const char *url, bool push, const char *head, const char *detail)
{
    static char h[8192], shown[1500];
    html_text(shown, sizeof shown, url);
    ksnprintf(h, sizeof h, "<title>%s</title><h2>%s</h2><p>%s</p><p><small>%s</small></p>"
              "<p><a href=\"about:home\">Go to the start page</a></p>", head, head, detail, shown);
    as_source = as_reader = false;
    show_html(h, url, push);
    set_status("%s", head);
}

static void stop_loading(const char *why)
{
    fetch_stop(&page_f);
    if (why)
        set_status("%s", why);
    SetPort(win);
    draw_toolbar();
}

/* ---- saving files ---- */
/* A name for a file from where it comes; at most 31 characters. */
static void name_of(const char *url, const char *given, uint8_t *name)
{
    struct bw_url u;
    const char *p = given;
    if (!p[0] && bw_url_parse(url, &u)) {
        p = u.path;
        for (const char *q = u.path; *q && *q != '?'; q++)
            if (*q == '/' && q[1] && q[1] != '?')
                p = q + 1;
    }
    char t[200];
    int n = 0;
    for (; *p && *p != '?' && n < (int)sizeof t - 1; p++) {
        char c = *p;
        if (c == '%' && hexval(p[1]) >= 0 && hexval(p[2]) >= 0)
            c = (char)(hexval(p[1]) * 16 + hexval(p[2])), p += 2;
        t[n++] = c == ':' || c == '/' || c == '\\' || (uint8_t)c < ' ' ? '-' : (uint8_t)c >= 0x80 ? '_' : c;
    }
    t[n] = 0;
    if (!n || !strcmp(t, "-"))
        n = ksnprintf(t, sizeof t, "Untitled");
    int dot = n;                                /* too long: the end of the name goes, not the .zip */
    while (dot > 0 && t[dot - 1] != '.')
        dot--;
    int tail = dot > 1 && n - dot < 6 ? n - dot + 1 : 0;
    if (n > 31) {
        memmove(t + 31 - tail, t + n - tail, (size_t)tail);
        n = 31;
    }
    name[0] = (uint8_t)n;
    memcpy(name + 1, t, (size_t)n);
}

static bool save_headed(struct fetch *f)
{
    if (f->h.status >= 400) {
        set_status("Nothing was saved: the server answered %d.", f->h.status);
        return false;
    }
    OSErr e = FSpCreate(&sv.spec, 0, 0, smSystemScript);        /* (the Finder knows files by their endings) */
    if ((e && e != dupFNErr) || FSpOpenDF(&sv.spec, fsRdWrPerm, &sv.ref)) {
        sv.ref = 0;
        SysBeep(1);
        set_status("The file couldn't be written.");
        return false;
    }
    SetEOF(sv.ref, 0);
    return true;
}

static bool save_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    int32_t k = n;
    sv.bad = FSWrite(sv.ref, &k, d) != noErr || k != n;
    return !sv.bad;
}

/* What has been downloaded, the latest last, and what waits for its turn. */
enum { D_WAITS, D_COMES, D_DONE, D_FAILED };
#define MAX_DOWNS 40
static struct down { int state; bool secret; uint32_t when, size; FSSpec spec; char name[40], from[128], url[BW_URL_MAX], path[200], why[80]; } downs[MAX_DOWNS];
static int ndowns;
static bool downs_changed;

static void down_remove(int k)
{
    memmove(&downs[k], &downs[k + 1], sizeof downs[0] * (size_t)(ndowns - k - 1));
    ndowns--;
    if (sv.at > k)
        sv.at--;
    downs_changed = true;
}

static void down_ends(int state, const char *why)
{
    if (sv.at < 0 || sv.at >= ndowns)
        return;
    struct down *d = &downs[sv.at];
    d->state = state;
    d->when = NFClockNow();
    d->size = sv.f.got;
    ksnprintf(d->why, sizeof d->why, "%s", why);
    sv.at = -1;
    downs_changed = true;
}

/* The next that waits, when none is coming. */
static void down_next(void)
{
    for (int k = 0; k < ndowns && !F_BUSY(&sv.f); k++) {
        struct down *d = &downs[k];
        if (d->state != D_WAITS)
            continue;
        d->state = D_COMES;
        sv.at = k;
        sv.spec = d->spec;
        sv.ref = 0;
        sv.bad = false;
        sv.f.headed = save_headed;
        sv.f.take = save_take;
        fetch_ready(&sv.f, d->url, NULL, "*/*");
        ksnprintf(sv.f.from, sizeof sv.f.from, "%s", d->from);
        sv.f.secret = d->secret;
        fetch_ask(&sv.f);
        if (!F_BUSY(&sv.f))
            down_ends(D_FAILED, sv.f.title);
        downs_changed = true;
    }
}

static void down_add(const char *url, const char *from, const FSSpec *spec)
{
    for (int k = 0; ndowns == MAX_DOWNS && k < ndowns; k++)
        if (downs[k].state >= D_DONE)
            down_remove(k);                     /* the oldest makes room */
    if (ndowns == MAX_DOWNS) {
        SysBeep(1);
        set_status("Too many files are waiting already.");
        return;
    }
    struct down *d = &downs[ndowns++];
    memset(d, 0, sizeof *d);
    d->spec = *spec;
    d->secret = tabs[cur].secret;
    d->when = NFClockNow();
    int n = MIN((int)spec->name[0], 31);
    memcpy(d->name, spec->name + 1, (size_t)n);
    ksnprintf(d->url, sizeof d->url, "%s", url);
    ksnprintf(d->from, sizeof d->from, "%s", from);
    NFSpecToPath(spec, d->path, sizeof d->path);
    downs_changed = true;
    if (F_BUSY(&sv.f))
        set_status("\"%s\" will be next: see Downloads in the Go menu.", d->name);
    else
        set_status("Asking for \"%s\"\xc9", d->name);
    down_next();
}

/* A new file in the Downloads folder: "name", or "name 2" and so on. */
static bool down_place(const uint8_t *name, FSSpec *spec)
{
    char p[120], n[64], *dot;
    int32_t dir;
    memcpy(n, name + 1, name[0]);
    n[name[0]] = 0;
    for (dot = n + name[0]; dot > n && *dot != '.'; dot--)
        ;
    if (dot == n)
        dot = n + name[0];
    if (NFPathToSpec("/boot/Downloads", spec) == fnfErr)
        FSpDirCreate(spec, smSystemScript, &dir);
    for (int k = 1; k < 100; k++) {
        int stem = (int)(dot - n), most = 31 - (int)strlen(dot) - (k > 1 ? 3 : 0);
        char a[64];
        bw_copy(a, sizeof a, n, MIN(stem, MAX(most, 1)));
        if (k > 1)
            ksnprintf(a + strlen(a), sizeof a - strlen(a), " %d", k);
        ksnprintf(p, sizeof p, "/boot/Downloads/%s%s", a, dot);
        OSErr e = NFPathToSpec(p, spec);
        bool taken = e != fnfErr;
        for (int i = 0; i < ndowns; i++)        /* (one that waits has no file yet) */
            taken = taken || (downs[i].state < D_DONE && !strcmp(downs[i].path, p));
        if (!taken)
            return true;
    }
    return false;
}

/* ask: where to, and under what name; else it goes into Downloads. */
static void start_save(const char *url, const char *given, bool asks)
{
    if (!bw_starts(url, strlen(url), "http")) {
        SysBeep(1);
        set_status("That isn't on the Web, so there is nothing to fetch.");
        return;
    }
    uint8_t name[64], ask[40];
    char from[128];
    StandardFileReply reply;
    name_of(url, given, name);
    if (asks || !down_place(name, &reply.sfFile)) {
        StandardPutFile(nf_pstr(ask, "Save this file as:"), name, &reply);
        if (!reply.sfGood)
            return;
    }
    page_host(page_url, from, sizeof from);
    down_add(url, from, &reply.sfFile);
}

static void step_save(void)
{
    if (!F_BUSY(&sv.f)) {
        down_next();
        return;
    }
    fetch_step(&sv.f);
    char name[40];
    int nl = MIN((int)sv.spec.name[0], 31);
    memcpy(name, sv.spec.name + 1, (size_t)nl);
    name[nl] = 0;
    if (F_BUSY(&sv.f)) {
        if (sv.f.state == F_BODY && !loading() && TickCount() - sv.shown > 20) {
            sv.shown = TickCount();
            if (sv.f.h.length > 0 && !sv.f.h.chunked)
                set_status("Saving \"%s\": %u of %u KB", name, (unsigned)(sv.f.got / 1024), (unsigned)((sv.f.h.length + 1023) / 1024));
            else
                set_status("Saving \"%s\": %u KB", name, (unsigned)(sv.f.got / 1024));
        }
        return;
    }
    if (sv.ref) {
        FSClose(sv.ref);
        sv.ref = 0;
        if (sv.f.state == F_DONE && !sv.f.cut) {
            set_status("Saved \"%s\" (%u KB): it is listed in Downloads, in the Go menu.", name, (unsigned)((sv.f.got + 1023) / 1024));
            down_ends(D_DONE, "");
            return;
        }
        FSpDelete(&sv.spec);                    /* a part of a file is no use to anyone */
        SysBeep(1);
        set_status(sv.bad ? "\"%s\" wasn't saved: the disk is full, or can't be written." : "\"%s\" wasn't saved: the connection ended too soon.", name);
        down_ends(D_FAILED, sv.bad ? "the disk is full, or can't be written" : "the connection ended too soon");
    } else if (sv.f.state == F_FAILED) {
        SysBeep(1);
        set_status("Nothing was saved: %s. %s", sv.f.title, sv.f.why);
        down_ends(D_FAILED, sv.f.title);
    } else {                                    /* (the server had no such file, or the disk no room) */
        down_ends(D_FAILED, sv.f.h.status >= 400 ? "the server hasn't got it" : "the file couldn't be written");
    }
}

/* ---- the page's pictures, up to three at a time ---- */
static bool pic_headed(struct fetch *f)
{
    struct pic_job *j = f->owner;
    int32_t most = j->sheet ? SHEET_FILE_MAX : PIC_FILE_MAX, want = f->h.chunked || f->h.length <= 0 ? 128 * 1024 : (int32_t)MIN(f->h.length, most + 1);
    if (j->sheet && f->h.ctype[0] && !bw_eq(f->h.ctype, "text/css") && !bw_eq(f->h.ctype, "text/plain"))
        return false;
    if (f->h.status >= 400 || want > most || !(j->buf = NewPtr(want)))
        return false;
    j->cap = want;
    j->n = 0;
    return true;
}

static bool pic_take(struct fetch *f, const char *d, int n)
{
    struct pic_job *j = f->owner;
    if (j->n + n > j->cap) {
        int32_t cap = MAX(j->cap * 2, j->n + n);
        Ptr more = cap > (j->sheet ? SHEET_FILE_MAX * 2 : PIC_FILE_MAX) ? 0 : NewPtr(cap);
        if (!more)
            return false;
        memcpy(Gn(more, (uint32_t)j->n), Gn(j->buf, (uint32_t)j->n), (size_t)j->n);
        DisposePtr(j->buf);
        j->buf = more;
        j->cap = cap;
    }
    memcpy(Gn(j->buf + (uint32_t)j->n, (uint32_t)n), d, (size_t)n);
    j->n += n;
    return true;
}

/* Is the picture in the window now? Its place is drawn again if so. */
static bool on_screen(int pic, const struct bw_run **run)
{
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->image >= 0 && pic_of[r->image] == pic && r->y < scroll + view.h && r->y + r->h > scroll) {
            if (run)
                *run = r;
            return true;
        }
    }
    return false;
}

static void redraw_pic(int pic)
{
    if (!view.gw)
        return;
    bool clear = (pics[pic].state == P_HERE && NFPictureIsClear(pics[pic].ref)) || doc.layers & ~2 || doc.nboxes;
    if (clear)
        paint_page();                           /* what shows through it, too */
    SetPort(view.gw);
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->image < 0 || pic_of[r->image] != pic || r->y >= scroll + view.h || r->y + r->h <= scroll)
            continue;
        SetPort(view.gw);
        if (!clear)
            draw_picture(r, 0, -(int)scroll);
        Rect part = { (int16_t)MAX(r->y - scroll, 0), (int16_t)MAX(r->x, 0), (int16_t)MIN(r->y + r->h - scroll, view.h), (int16_t)MIN(r->x + r->w, view.w) };
        if (part.left < part.right && part.top < part.bottom)
            show_part(&part);
    }
    SetPort(win);
}

static void pic_came(int i, int32_t ref, const NFPictureInfo *info)
{
    struct pic *p = &pics[i];
    p->state = ref > 0 ? P_HERE : P_BAD;
    if (ref <= 0)
        return;
    p->ref = ref;
    p->info = *info;
    p->frame = 0;
    p->turn = TickCount() + (uint32_t)NFPictureDelay(ref, 0) * 60 / 1000;
    for (int k = 0; k < doc.nimages; k++)
        if (pic_of[k] == i && !doc.images[k].w)
            pics_new = true;                    /* the page has to make room for it */
    redraw_pic(i);
}

static bool file_spec(const char *path, FSSpec *spec);

static void job_begin(struct pic_job *j, const char *url, const char *types)
{
    j->f.owner = j;
    j->f.headed = pic_headed;
    j->f.take = pic_take;
    fetch_ready(&j->f, url, NULL, types);
    page_host(page_url, j->f.from, sizeof j->f.from);
    j->f.part = true;
    j->f.secret = tabs[cur].secret;
    fetch_ask(&j->f);
}

/* A sheet from a file beside the page. */
static void read_sheet(struct sheet *t, const char *path)
{
    FSSpec spec;
    int16_t ref;
    t->state = P_BAD;
    if (!file_spec(path, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return;
    int32_t len = 0;
    GetEOF(ref, &len);
    if (len > 0 && len <= SHEET_FILE_MAX && (t->buf = NewPtr(len))) {
        FSRead(ref, &len, Gn(t->buf, (uint32_t)len));
        t->n = MAX(len, 0);
        t->state = P_HERE;
        sheets_new = true;
    }
    FSClose(ref);
}

static void step_pics(void)
{
    if (here())
        return;
    int busy = 0, left = 0, next = -1, sheet = -1, styles = 0;
    for (int k = 0; k < doc.nsheets && use_sheets; k++)
        if (sheet_of[k] >= 0) {
            struct sheet *t = &sheets[sheet_of[k]];
            styles += t->state == P_WANTED || t->state == P_COMING;
            if (t->state == P_WANTED && sheet < 0)
                sheet = sheet_of[k];
        }
    for (int k = 0; k < doc.nimages && show_pics; k++)
        if (pic_of[k] >= 0 && pics[pic_of[k]].state == P_WANTED) {
            left++;
            if (next < 0)
                next = pic_of[k];
        }
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++) {
        struct pic_job *j = &jobs[i];
        if (!F_BUSY(&j->f)) {
            struct bw_url u;
            if (sheet >= 0) {                   /* the look of the page comes before its pictures */
                struct sheet *t = &sheets[sheet];
                if (bw_url_parse(t->url, &u) && bw_eq(u.scheme, "file")) {
                    read_sheet(t, u.path);
                    break;
                }
                j->sheet = true;
                j->pic = sheet;
                t->state = P_COMING;
                job_begin(j, t->url, "text/css, */*;q=0.1");
                sheet = -1;
                continue;
            }
            if (next < 0 || styles > (int)ARRAY_SIZE(jobs) - 1)
                continue;
            struct pic *p = &pics[next];
            NFPictureInfo info;
            if (bw_url_parse(p->url, &u) && bw_eq(u.scheme, "file")) {
                FSSpec spec;
                int32_t ref = file_spec(u.path, &spec) ? NFOpenPicture(&spec, &info) : 0;
                while (ref == memFullErr && drop_oldest())
                    ref = NFOpenPicture(&spec, &info);
                pic_came(next, ref, &info);
                break;                          /* one each time round */
            }
            j->sheet = false;
            j->pic = next;
            p->state = P_COMING;
            job_begin(j, p->url, "image/webp, image/png, image/jpeg, image/gif, image/svg+xml, image/bmp");
            next = -1;                          /* the next one next time */
        }
        if (F_BUSY(&j->f)) {
            fetch_step(&j->f);
            busy += !j->sheet;
        }
        if (!F_BUSY(&j->f) && j->sheet) {
            struct sheet *t = &sheets[j->pic];
            t->state = P_BAD;
            if (j->f.state == F_DONE && j->buf) {
                t->buf = j->buf;                /* (it keeps it) */
                t->n = j->n;
                t->state = P_HERE;
                sheets_new = true;
                j->buf = 0;
            }
            free_buf(j);
            styles--;
        } else if (!F_BUSY(&j->f)) {
            NFPictureInfo info;
            int32_t ref = 0;
            if (j->f.state == F_DONE && j->buf && j->n > 0) {
                const void *d = Gn(j->buf, (uint32_t)j->n);
                do
                    ref = NFOpenPictureData(d, j->n, &info);
                while (ref == memFullErr && drop_oldest());
            }
            free_buf(j);
            pic_came(j->pic, ref, &info);
            busy -= busy > 0;
            left = MAX(left, 1);
        }
    }
    uint32_t now = TickCount();
    if (((sheets_new && styles <= 0) || (pics_new && (now - pics_laid > 45 || (!busy && next < 0)))) && !StillDown()) {
        pics_new = sheets_new = false;
        lay_out_again();
        draw_page();
        DrawControls(win);
        pics_laid = TickCount();
    }
    static int told;
    int todo = left + busy;
    if (todo != told && !F_BUSY(&sv.f) && !finding) {
        if (todo > 0)
            set_status("%d picture%s still to come", todo, todo == 1 ? "" : "s");
        else
            set_status("%s", doc.title[0] ? doc.title : "Done");
    }
    told = todo;
}

/* Moving pictures: the next frame of those in the window. false: none move. */
static bool step_frames(void)
{
    bool any = false;
    uint32_t now = TickCount();
    for (int k = 0; k < doc.nimages; k++) {
        int i = pic_of[k];
        if (i < 0 || pics[i].state != P_HERE || pics[i].info.frames < 2 || !on_screen(i, NULL))
            continue;
        any = true;
        if ((int32_t)(now - pics[i].turn) < 0)
            continue;
        pics[i].frame = (int16_t)((pics[i].frame + 1) % pics[i].info.frames);
        pics[i].turn = now + (uint32_t)MAX(NFPictureDelay(pics[i].ref, pics[i].frame) * 60 / 1000, 2);
        redraw_pic(i);
    }
    return any;
}

/* ---- the page coming ---- */
static char save_url[BW_URL_MAX], save_name[64];        /* it turned out to be a file to save */
static bool show_picture;                               /* ... or a picture */

static bool is_html(const struct bw_http *h) { return !h->ctype[0] || bw_eq(h->ctype, "text/html") || bw_eq(h->ctype, "application/xhtml+xml"); }

static bool page_headed(struct fetch *f)
{
    recv_n = 0;
    save_url[0] = 0;
    if (!f->h.attachment && (is_html(&f->h) || bw_starts(f->h.ctype, strlen(f->h.ctype), "text/")))
        return true;
    show_picture = !f->h.attachment && bw_starts(f->h.ctype, strlen(f->h.ctype), "image/");
    ksnprintf(save_url, sizeof save_url, "%s", f->url);
    ksnprintf(save_name, sizeof save_name, "%s", f->h.filename);
    return false;
}

static bool page_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    size_t k = MIN((size_t)n, BODY_MAX - recv_n);
    memcpy(recv_buf + recv_n, d, k);
    recv_n += k;
    return recv_n < BODY_MAX;
}

/* A page with one picture on it. */
static void picture_page(const char *url, bool push)
{
    static char h[BW_URL_MAX * 2 + 200], t[BW_URL_MAX + 200];
    uint8_t name[64];
    name_of(url, "", name);
    name[1 + name[0]] = 0;
    html_text(t, sizeof t, url);
    ksnprintf(h, sizeof h, "<title>%s</title><p align=center><img src=\"%s\">", (const char *)name + 1, t);
    show_html(h, url, push);
}

/* A page that sends its reader on to another (<meta http-equiv=refresh>),
 * at once or nearly. Not round and round, and not from the Web to a file. */
static bool too_many_turns(void)
{
    static uint32_t began;
    static int times;
    if (TickCount() - began > 30 * 60)
        began = TickCount(), times = 0;
    return ++times > 5;
}

static void send_on(void)
{
    static char to[BW_URL_MAX];
    resolve(doc.next, to, sizeof to);
    if (doc.next_wait > 5 || !strcmp(to, page_url) || !bw_starts(to, strlen(to), "http"))
        return;
    if (too_many_turns())
        return;
    page_host(page_url, go_from, sizeof go_from);
    go(to, false, NULL, -1);
}

static void tab_came(struct tab *t);

/* Called every time round the event loop while loading. */
static void step_load(void)
{
    int was = page_f.state;
    static uint32_t shown;
    fetch_step(&page_f);
    if (F_BUSY(&page_f)) {
        if (!here())
            return;
        if (page_f.state != was || (page_f.state == F_BODY && TickCount() - shown > 15)) {
            shown = TickCount();
            if (page_f.state == F_LOOK)
                set_status("Looking up %s\xc9", page_f.u.host);
            else if (page_f.state == F_JOIN)
                set_status("Connecting to %s\xc9", page_f.u.host);
            else if (page_f.state == F_BODY)
                set_status("Loading %s\xc9 %u KB", page_f.u.host, (unsigned)(page_f.got / 1024));
            else
                set_status("Waiting for %s\xc9", page_f.u.host);
        }
        return;
    }
    if (ld.tab != cur) {
        tab_came(&tabs[ld.tab]);
        return;
    }
    if (page_f.state == F_FAILED) {
        error_page(page_f.url, ld.push, page_f.title, page_f.why);
        return;
    }
    if (page_f.state == F_IDLE) {               /* not a page after all */
        if (show_picture) {
            picture_page(save_url, ld.push);
            return;
        }
        if (page_url[0])
            ksnprintf(address, sizeof address, "%s", shown_url());
        set_status("That is a file, not a page.");
        SetPort(win);
        draw_toolbar();
        if (page_f.is_post)
            set_status("The server answered with a file of type %s, which can't be shown.", page_f.h.ctype);
        else
            start_save(save_url, save_name, false);
        return;
    }
    memcpy(body, recv_buf, recv_n);
    body_n = recv_n;
    body_plain = !is_html(&page_f.h);
    body_cs = bw_guess_charset(body, body_n, page_f.h.charset);
    status_msg[0] = 0;
    if (page_f.h.status >= 400)
        ksnprintf(status_msg, sizeof status_msg, "The server answered %d.", page_f.h.status);
    if (ld.google && !status_msg[0])
        ksnprintf(status_msg, sizeof status_msg, "Searched with %s, not Google: Edit > Preferences can change that.", engines[engine].name);
    as_source = ld.source;
    as_reader = ld.reader;
    page_ready(page_f.url, ld.push, ld.want_scroll);
    if (!ld.source && doc.next[0])
        send_on();
    if (!ld.source && !tabs[cur].secret && page_f.h.status < 400)
        add_past(NFClockNow(), doc.title, page_f.url);
    if (recv_n >= BODY_MAX)
        set_status("The page is bigger than 2 MB: only its beginning is shown.");
    else if (page_f.cut)
        set_status("The connection ended early: this may not be all of the page.");
}

/* ---- what is kept on the card: bookmarks and choices, pages read before, cookies ---- */
static OSErr prefs_spec(const char *which, bool old, FSSpec *spec)      /* old: from when this was called Web Browser */
{
    char path[80];
    ksnprintf(path, sizeof path, "/boot/ninefold/Preferences/%s%s", old ? "Web Browser" : "Ninefold Navigator", which);
    OSErr e = NFPathToSpec(path, spec);
    return e == fnfErr ? noErr : e;
}

static char prefs[600000];

static int32_t read_prefs(const char *which)
{
    FSSpec spec;
    int16_t ref;
    int32_t n = (int32_t)sizeof prefs - 1;
    if ((prefs_spec(which, false, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref)) && (prefs_spec(which, true, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref)))
        return -1;
    if (FSRead(ref, &n, prefs) && n < 0)
        n = 0;
    FSClose(ref);
    prefs[MAX(n, 0)] = 0;
    return MAX(n, 0);
}

static bool write_prefs(const char *which, int32_t len)
{
    FSSpec spec;
    int16_t ref;
    OSErr e = prefs_spec(which, false, &spec);
    if (!e)
        e = FSpCreate(&spec, FOUR_CC('N', 'f', 'W', 'b'), FOUR_CC('p', 'r', 'e', 'f'), smSystemScript);
    if ((e && e != dupFNErr) || FSpOpenDF(&spec, fsRdWrPerm, &ref))
        return false;
    e = FSWrite(ref, &len, prefs);
    if (!e)
        e = SetEOF(ref, len);
    FSClose(ref);
    if (!e && !prefs_spec(which, true, &spec))
        FSpDelete(&spec);                       /* (if there is one) */
    return !e;
}

/* The next line of prefs, cut at its tabs. Its parts; 0: no more lines. */
static int next_line(char **at, char **part, int max)
{
    char *p = *at;
    int n = 1;
    if (!*p)
        return 0;
    part[0] = p;
    for (; *p && *p != '\r' && *p != '\n'; p++)
        if (*p == '\t' && n < max) {
            *p = 0;
            part[n++] = p + 1;
        }
    if (*p)
        *p++ = 0;
    *at = p;
    return n;
}

static uint32_t number(const char *s)
{
    uint32_t v = 0;
    while (bw_digit(*s))
        v = v * 10 + (uint32_t)(*s++ - '0');
    return v;
}

static void marks_menu(void)
{
    MenuHandle m = GetMenuHandle(M_MARKS);
    uint8_t t[64];
    while (CountMenuItems(m) >= I_FIRST - 1)
        DeleteMenuItem(m, CountMenuItems(m));
    if (nmarks)
        AppendMenu(m, nf_pstr(t, "(-"));
    for (int i = 0; i < nmarks; i++) {
        AppendMenu(m, nf_pstr(t, "x"));
        SetMenuItemText(m, (int16_t)(I_FIRST + i), nf_pstr(t, marks[i].title));
    }
}

static void add_mark(const char *title, const char *url)
{
    if (nmarks >= MAX_MARKS)
        return;
    int n = 0;
    for (; *title && n < (int)sizeof marks[0].title - 1; title++)
        marks[nmarks].title[n++] = (uint8_t)*title < ' ' ? ' ' : *title;
    marks[nmarks].title[n] = 0;
    ksnprintf(marks[nmarks].url, sizeof marks[0].url, "%s", url);
    nmarks++;
}

/* One line each: "pictures 1" and the like, and for each bookmark its
 * title, a tab and its address. */
static void load_prefs(void)
{
    char *at = prefs, *q[6];
    if (read_prefs("") < 0) {
        add_mark("FrogFind, a search engine", "http://frogfind.com/");
        add_mark("68k.news", "http://68k.news/");
        add_mark("The first web site", "http://info.cern.ch/");
    } else {
        for (int n; (n = next_line(&at, q, 2)) > 0;) {
            const char *s = q[0];
            size_t k = strlen(s);
            if (n == 2)
                add_mark(s, q[1]);
            else if (bw_starts(s, k, "pictures "))
                show_pics = s[9] != '0';
            else if (bw_starts(s, k, "sheets "))
                use_sheets = s[7] != '0';
            else if (bw_starts(s, k, "text "))
                zoom = MIN((int)number(s + 5), MOST_ZOOM - LEAST_ZOOM) + LEAST_ZOOM;
            else if (bw_starts(s, k, "search "))
                engine = MIN((int)number(s + 7), (int)ARRAY_SIZE(engines) - 1);
            else if (bw_starts(s, k, "google "))
                for_google = s[7] != '0';
            else if (bw_starts(s, k, "newtab "))
                new_tabs = MIN((int)number(s + 7), NEW_BLANK);
            else if (bw_starts(s, k, "cookies "))
                cookie_rule = MIN((int)number(s + 8), COOKIES_NONE);
            else if (bw_starts(s, k, "scripts "))
                use_scripts = s[8] != '0';
            else if (bw_starts(s, k, "resume "))
                resume_first = s[7] != '0';
            else if (bw_starts(s, k, "reader "))
                reader_look = MIN((int)number(s + 7), RD_LOOKS - 1);
            else if (bw_starts(s, k, "past "))
                keep_past = s[5] != '0';
            else if (bw_starts(s, k, "home ") && s[5])
                ksnprintf(home, sizeof home, "%s", s + 5);
        }
    }
    marks_menu();
    if (read_prefs(" History") > 0)
        for (at = prefs; next_line(&at, q, 3) > 0;)
            add_past(number(q[0]), q[1] ? q[1] : "", q[2] ? q[2] : "");
    past_changed = false;
    at = prefs;
    if (read_prefs(" Downloads") > 0)           /* when, how large, where, name, from, address */
        for (int n; (n = next_line(&at, q, 6)) > 0 && ndowns < MAX_DOWNS;) {
            if (n < 6)
                continue;
            struct down *d = &downs[ndowns++];
            memset(d, 0, sizeof *d);
            d->state = D_DONE;
            d->when = number(q[0]);
            d->size = number(q[1]);
            bw_copy(d->path, sizeof d->path, q[2], -1);
            bw_copy(d->name, sizeof d->name, q[3], -1);
            bw_copy(d->from, sizeof d->from, q[4], -1);
            bw_copy(d->url, sizeof d->url, q[5], -1);
        }
    downs_changed = false;
}

static void save_prefs(void)
{
    int n = ksnprintf(prefs, sizeof prefs, "pictures %d\rsheets %d\rtext %d\rsearch %d\rgoogle %d\rnewtab %d\rcookies %d\rscripts %d\rpast %d\rresume %d\rreader %d\rhome %s\r",
                      show_pics, use_sheets, zoom - LEAST_ZOOM, engine, for_google, new_tabs, cookie_rule, use_scripts, keep_past, resume_first, reader_look, home);
    for (int i = 0; i < nmarks; i++)
        n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%s\t%s\r", marks[i].title, marks[i].url);
    if (!write_prefs("", n))
        set_status("The bookmarks couldn't be saved.");
}

static void load_cookies(void)
{
    char *at = prefs, *q[6];
    if (read_prefs(" Cookies") <= 0)
        return;
    for (int n; (n = next_line(&at, q, 6)) > 0;) {
        struct cookie *c = &cookies[ncookies];
        if (n < 6 || ncookies == MAX_COOKIES || !q[0][0] || q[1][0] != '/' || !q[4][0])
            continue;
        memset(c, 0, sizeof *c);
        bw_copy(c->domain, sizeof c->domain, q[0], -1);
        bw_copy(c->path, sizeof c->path, q[1], -1);
        for (const char *f = q[2]; *f; f++) {
            c->only_host = c->only_host || *f == 'h';
            c->secure = c->secure || *f == 's';
            c->strict = c->strict || *f == 'c';
            c->unseen = c->unseen || *f == 'o';
        }
        c->until = number(q[3]);
        bw_copy(c->name, sizeof c->name, q[4], -1);
        bw_copy(c->value, sizeof c->value, q[5], -1);
        c->used = ++cookie_clock;
        ncookies++;
    }
}

static void load_shelves(void)
{
    char *at = prefs, *q[2];
    if (read_prefs(" Storage") <= 0)
        return;
    for (int n; (n = next_line(&at, q, 2)) > 0;)
        if (n == 2 && strlen(q[0]) < 200 && !shelf_find(q[0], 0, false))
            shelf_put(q[0], 0, q[1], (int32_t)strlen(q[1]));
    for (int i = 0; i < (int)ARRAY_SIZE(shelves); i++)          /* (the first was the last used) */
        if (shelves[i].text)
            shelves[i].used = (uint32_t)(ARRAY_SIZE(shelves) - (size_t)i);
    shelf_clock = ARRAY_SIZE(shelves);
    shelves_changed = false;
}

static void save_tabs(void);

/* Pages read, tabs, downloads and cookies, when they have changed: now and then, and at the end. */
static void save_past(bool now)
{
    static uint32_t last;
    if (!now && (TickCount() - last < 60 * 60 || loading()))
        return;
    last = TickCount();
    if (past_changed) {
        int n = 0;
        for (int i = 0; i < npast; i++)
            n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%u\t%s\t%s\r", (unsigned)past[i].when, past[i].title, past[i].url);
        write_prefs(" History", n);
        past_changed = false;
    }
    save_tabs();
    if (downs_changed) {
        int n = 0;
        for (int i = 0; i < ndowns; i++)
            if (downs[i].state == D_DONE && !downs[i].secret)
                n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%u\t%u\t%s\t%s\t%s\t%s\r", (unsigned)downs[i].when, (unsigned)downs[i].size, downs[i].path, downs[i].name,
                               downs[i].from, downs[i].url);
        write_prefs(" Downloads", n);
        downs_changed = false;
    }
    if (cookies_changed) {
        int n = 0;
        for (int i = 0; i < ncookies; i++) {
            const struct cookie *c = &cookies[i];
            if (c->until && !c->secret && cookie_rule == COOKIES_KEEP)
                n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%s\t%s\t%s%s%s%s-\t%u\t%s\t%s\r", c->domain, c->path, c->only_host ? "h" : "", c->secure ? "s" : "",
                               c->strict ? "c" : "", c->unseen ? "o" : "", (unsigned)MIN(c->until, 0xffffffffLL), c->name, c->value);
        }
        write_prefs(" Cookies", n);
        cookies_changed = false;
    }
    if (shelves_changed) {                      /* what sites keep here, the last used first */
        int n = 0;
        uint32_t under = 0xffffffffu;
        for (;;) {
            struct shelf *best = NULL;
            for (int i = 0; i < (int)ARRAY_SIZE(shelves); i++)
                if (shelves[i].text && !shelves[i].tab && shelves[i].used < under && (!best || shelves[i].used > best->used))
                    best = &shelves[i];
            if (!best || cookie_rule != COOKIES_KEEP || n + best->n + 210 > (int)sizeof prefs)
                break;
            under = best->used;
            n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%s\t", best->origin);
            memcpy(prefs + n, Gn(best->text, (uint32_t)best->n), (size_t)best->n);
            n += best->n;
            prefs[n++] = '\r';
        }
        write_prefs(" Storage", n);
        shelves_changed = false;
    }
}

/* The pages read before, the latest first, by days. */
static const char *const days[7] = { "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday" };     /* (1904 began on a Friday) */

/* The day, month and year of a count of days since 1904 (the sum's years begin in March). */
static void date_of(uint32_t d, uint32_t *day, uint32_t *month, uint32_t *year)
{
    uint32_t z = d + 695361, era = z / 146097, doe = z % 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *day = doy - (153 * mp + 2) / 5 + 1;
    *month = mp < 10 ? mp + 3 : mp - 9;
    *year = yoe + era * 400 + (*month <= 2);
}

#define ICON(name, side) "<img src=\"about:picture/" name "\" width=" side " height=" side "> "

static void show_past(const char *url, bool push)
{
    static char h[300000], a[1000], b[300];
    uint32_t today = NFClockNow() / 86400, day = 0xffffffff;
    int n = ksnprintf(h, sizeof h, "<title>History</title><style>body{font-family:sans-serif;font-size:14px}</style><h1>" ICON("history", "24") "History</h1>");
    if (!npast)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<p>The pages you read will be listed here.</p>");
    for (int i = npast - 1; i >= 0 && n + 3000 < (int)sizeof h; i--) {
        uint32_t t = past[i].when, d = t / 86400;
        if (d != day) {
            uint32_t dd, mm, yy;
            date_of(d, &dd, &mm, &yy);
            if (day != 0xffffffff)
                n += ksnprintf(h + n, sizeof h - (size_t)n, "</table>");
            day = d;
            if (d == today || d + 1 == today)
                n += ksnprintf(h + n, sizeof h - (size_t)n, "<h3>%s</h3>", d == today ? "Today" : "Yesterday");
            else
                n += ksnprintf(h + n, sizeof h - (size_t)n, "<h3>%s, %u/%u/%u</h3>", days[d % 7], (unsigned)dd, (unsigned)mm, (unsigned)yy);
            n += ksnprintf(h + n, sizeof h - (size_t)n, "<table width=\"100%%\" cellpadding=3>");
        }
        html_text(a, sizeof a, past[i].url);
        html_text(b, sizeof b, past[i].title[0] ? past[i].title : bare(past[i].url));
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<tr><td width=50 valign=top><small><font color=\"#707070\">%02u:%02u</font></small><td><a href=\"%s\">%s</a>"
                       " <small><font color=\"#707070\">%s</font></small>", (unsigned)(t % 86400 / 3600), (unsigned)(t % 3600 / 60), a, b, a);
    }
    if (npast)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "</table>");
    n += ksnprintf(h + n, sizeof h - (size_t)n, "<hr><p>");
    if (npast)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<a href=\"about:forget?pages\">Forget these pages</a><br>");
    if (ncookies)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<a href=\"about:forget?cookies\">Forget all cookies</a> <small>(%d: sites use them to know you are signed in)</small>", ncookies);
    else
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<small>There are no cookies.</small>");
    show_html(h, url, push);
}

static void show_marks(const char *url, bool push)
{
    static char h[MAX_MARKS * 1400 + 600], a[900], b[200];
    int n = ksnprintf(h, sizeof h, "<title>Bookmarks</title><style>body{font-family:sans-serif;font-size:14px}</style><h1>" ICON("starred", "24") "Bookmarks</h1>");
    if (!nmarks)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<p>There are none yet. <b>Add Bookmark</b> in the Bookmarks menu keeps the page you are reading.</p>");
    n += ksnprintf(h + n, sizeof h - (size_t)n, "<table width=\"100%%\" cellpadding=4>");
    for (int i = 0; i < nmarks && n + 1400 < (int)sizeof h; i++) {
        html_text(a, sizeof a, marks[i].url);
        html_text(b, sizeof b, marks[i].title);
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<tr%s><td width=16 valign=top>" ICON("globe16", "16") "<td><a href=\"%s\">%s</a><br><small><font color=\"#707070\">%s</font></small><td align=right width=70>"
                       "<small><a href=\"about:forget?%d\">Remove</a></small>", i & 1 ? "" : " bgcolor=\"#f0f4fa\"", a, b, a, i);
    }
    ksnprintf(h + n, sizeof h - (size_t)n, "</table>");
    show_html(h, url, push);
}

/* ---- the downloads' page ---- */
static int down_size(char *out, int cap, uint32_t n)
{
    if (n < 1024 * 1024)
        return ksnprintf(out, (size_t)cap, "%u KB", (unsigned)((n + 1023) / 1024));
    return ksnprintf(out, (size_t)cap, "%u.%u MB", (unsigned)(n >> 20), (unsigned)((n & 0xfffff) * 10 >> 20));
}

static int downs_page(char *h, int cap)
{
    char t[300], size[40], from[300];
    int n = ksnprintf(h, (size_t)cap, "<title>Downloads</title><style>body{font-family:sans-serif;font-size:14px}</style><body><h1>" ICON("disk", "24") "Downloads</h1>");
    bool any = false, done = false;
#define SAY(...) (n += ksnprintf(h + n, (size_t)(cap - n), __VA_ARGS__))
    for (int k = 0; k < ndowns; k++)
        any = any || !downs[k].secret || tabs[cur].secret, done = done || downs[k].state >= D_DONE;
    if (!any)
        SAY("<p>There are none yet. Hold Control and click a link or a picture to download what it leads to.</p>");
    SAY("<table width=\"100%%\" cellpadding=6>");
    for (int k = ndowns - 1, row = 0; k >= 0 && n + 2500 < cap; k--) {
        const struct down *d = &downs[k];
        if (d->secret && !tabs[cur].secret)
            continue;
        html_text(t, sizeof t, d->name);
        html_text(from, sizeof from, d->from[0] ? d->from : "an address typed");
        SAY("<tr%s><td width=16 valign=top>" ICON("page16", "16") "<td>", row++ & 1 ? "" : " bgcolor=\"#f0f4fa\"");
        if (d->state == D_DONE)
            SAY("<a href=\"about:file?open%d\"><b>%s</b></a><br>", k, t);
        else
            SAY("<b>%s</b><br>", t);
        if (d->state == D_COMES) {
            bool known = sv.f.h.length > 0 && !sv.f.h.chunked && sv.f.state == F_BODY;
            uint32_t got = sv.f.state == F_BODY ? sv.f.got : 0;
            int per = known ? (int)((uint64_t)got * 100 / (uint64_t)sv.f.h.length) : 0;
            if (known) {
                char all[40];
                down_size(size, sizeof size, got);
                down_size(all, sizeof all, (uint32_t)sv.f.h.length);
                SAY("<table width=320 cellpadding=0 cellspacing=0><tr height=10>");
                if (per > 0)
                    SAY("<td width=%d height=10 bgcolor=\"#5a52b8\">", MAX(per * 320 / 100, 2));
                if (per < 99)
                    SAY("<td height=10 bgcolor=\"#d4d4e4\">");
                SAY("</table><small>%s of %s (%d%%), from %s</small>", size, all, per, from);
            } else {
                down_size(size, sizeof size, got);
                SAY("<small>%s%s from %s</small>", got ? size : "Asking for it", got ? " so far," : "", from);
            }
            SAY("<td align=right width=150><small><a href=\"about:file?stop%d\">Stop</a></small>", k);
        } else if (d->state == D_WAITS) {
            SAY("<small>Waiting its turn, from %s</small><td align=right width=150><small><a href=\"about:file?gone%d\">Remove</a></small>", from, k);
        } else {
            uint32_t today = NFClockNow() / 86400, day = d->when / 86400, dd, mm, yy;
            char when[40];
            date_of(day, &dd, &mm, &yy);
            if (day == today || day + 1 == today)
                ksnprintf(when, sizeof when, "%s at %02u:%02u", day == today ? "today" : "yesterday", (unsigned)(d->when % 86400 / 3600), (unsigned)(d->when % 3600 / 60));
            else
                ksnprintf(when, sizeof when, "%u/%u/%u", (unsigned)dd, (unsigned)mm, (unsigned)yy);
            down_size(size, sizeof size, d->size);
            if (d->state == D_DONE)
                SAY("<small>%s, from %s, %s</small><td align=right width=150><small><a href=\"about:file?show%d\">Show Folder</a> &nbsp; ", size, from, when, k);
            else
                SAY("<small><font color=\"#a02020\">Not saved: %s</font>, %s</small><td align=right width=150><small><a href=\"about:file?more%d\">Try Again</a> &nbsp; ", d->why, when, k);
            SAY("<a href=\"about:file?gone%d\">Remove</a></small>", k);
        }
    }
    SAY("</table>");
    if (done)
        SAY("<p><small><a href=\"about:file?tidy0\">Clear the list</a> (the files stay where they are)</small></p>");
#undef SAY
    return n;
}

static void show_downs(const char *url, bool push)
{
    static char h[120000];
    downs_page(h, sizeof h);
    show_html(h, url, push);
}

/* The list again, as it is now: the page stays where it is. */
static void downs_again(void)
{
    body_n = (size_t)downs_page(body, 120000);
    lay_out();
    scroll = MAX(MIN(scroll, max_scroll()), 0);
    sync_bar();
    draw_page();
    DrawControls(win);
}

static void step_downs(void)
{
    static uint32_t last;
    static bool was;
    if (strcmp(page_url, DOWN_URL) || StillDown())
        return;
    bool busy = F_BUSY(&sv.f) || sv.at >= 0;
    if ((busy || was) && TickCount() - last > 30) {
        last = TickCount();
        was = busy;
        downs_again();
    }
}

static void stop(void);

/* A click in the list: what to do and with which. */
static void down_click(const char *what)
{
    int k = 0;
    for (const char *p = what + 4; bw_digit(*p) && k < 1000; p++)
        k = k * 10 + *p - '0';
    if (bw_starts(what, strlen(what), "tidy")) {
        for (k = ndowns - 1; k >= 0; k--)
            if (downs[k].state >= D_DONE)
                down_remove(k);
    } else if (k < ndowns) {
        struct down *d = &downs[k];
        FSSpec at;
        if (bw_starts(what, strlen(what), "stop")) {
            if (k == sv.at)
                stop();
        } else if (bw_starts(what, strlen(what), "gone")) {
            if (d->state != D_COMES)
                down_remove(k);
        } else if (bw_starts(what, strlen(what), "more")) {
            d->state = D_WAITS;
            down_next();
        } else {
            char path[200];
            ksnprintf(path, sizeof path, "%s", d->path);
            int n = (int)strlen(path);
            if (what[0] == 's')
                while (n > 1 && path[n - 1] != '/')
                    n--;
            path[n > 1 && what[0] == 's' ? n - 1 : n] = 0;
            if (NFPathToSpec(path, &at) != noErr || NFOpenInFinder(&at) != noErr) {
                SysBeep(1);
                set_status("\"%s\" isn't there any more.", d->name);
            }
            return;
        }
    }
    downs_again();
}

/* ---- where one left off ---- */
/* The pages that were open last time, and the tabs closed lately. */
static struct left { char url[BW_URL_MAX], title[80]; int32_t scroll; } last_pages[MAX_TABS], closed[10];
static int nlast, last_front, nclosed;

static bool worth_keeping(const char *url)
{
    url = plain_url(url);
    return bw_starts(url, strlen(url), "http") || bw_starts(url, strlen(url), "file:");
}

static void load_tabs(void)
{
    char *at = prefs, *q[4];
    if (read_prefs(" Tabs") <= 0)
        return;
    for (int n; (n = next_line(&at, q, 4)) > 0 && nlast < MAX_TABS;) {
        if (n < 4 || !worth_keeping(q[2]) || strlen(q[2]) >= BW_URL_MAX)
            continue;
        if (q[0][0] == '*')
            last_front = nlast;
        struct left *l = &last_pages[nlast++];
        l->scroll = (int32_t)number(q[1]);
        ksnprintf(l->url, sizeof l->url, "%s", q[2]);
        ksnprintf(l->title, sizeof l->title, "%s", q[3]);
    }
}

/* The pages open now, if they are others than were written last. */
static void save_tabs(void)
{
    static uint32_t was;
    uint32_t h = 2166136261u;
    int n = 0;
    for (int k = 0; k < ntabs; k++) {
        const struct tab *t = &tabs[k];
        const char *url = k == cur ? page_url : t->url[0] ? t->url : t->want;
        if (t->secret || bw_starts(url, strlen(url), "file:") || !worth_keeping(url))
            continue;                           /* (a file's folder isn't known next time) */
        char title[80];
        ksnprintf(title, sizeof title, "%s", k == cur ? doc.title : t->title);
        for (char *c = title; *c; c++)
            *c = (uint8_t)*c < ' ' ? ' ' : *c;
        n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%s\t%d\t%s\t%s\r", k == cur ? "*" : "-", (int)MAX(k == cur ? scroll : t->scroll, 0), url, title);
    }
    for (int i = 0; i < n; i++)
        h = (h ^ (uint8_t)prefs[i]) * 16777619u;
    if (!n || h == was)                         /* (nothing but pages of its own: last time's are kept) */
        return;
    was = h;
    write_prefs(" Tabs", n);
}

static int tab_add(void);

/* A page in a tab behind, fetched when there is time. */
static bool tab_later(const struct left *l)
{
    int k = tab_add();
    if (k < 0)
        return false;
    struct tab *t = &tabs[k];
    ksnprintf(t->want, sizeof t->want, "%s", l->url);
    ksnprintf(t->title, sizeof t->title, "%s", l->title);
    t->push = true;
    t->want_scroll = l->scroll;
    return true;
}

static void resume(void)
{
    if (!nlast)
        return;
    bool fresh = ntabs == 1 && !tabs[cur].secret && (!page_url[0] || !strcmp(page_url, HOME_URL) || !strcmp(page_url, home) || !strcmp(page_url, "about:blank"));
    int n = nlast, front = cur, had = ntabs;
    nlast = 0;                                  /* (once) */
    for (int i = 0; i < n; i++)
        if (!(fresh && i == last_front) && !tab_later(&last_pages[i]))
            break;
    if (fresh)
        go(last_pages[last_front].url, true, NULL, last_pages[last_front].scroll);
    else if (had < ntabs)
        tab_show(front + 1 < ntabs ? had : front);
    SetPort(win);
    draw_tabs();
}

static void reopen(void)
{
    if (!nclosed)
        return;
    static struct left l;
    l = closed[nclosed - 1];
    int k = tab_add();
    if (k < 0)
        return;
    nclosed--;
    tab_leave();
    tab_enter(k);
    go(l.url, true, NULL, l.scroll);
}

static void remember_closed(const char *url, const char *title, int32_t at)
{
    if (!url[0] || !strcmp(url, HOME_URL) || !strcmp(url, "about:blank"))
        return;
    if (nclosed == (int)ARRAY_SIZE(closed))
        memmove(&closed[0], &closed[1], sizeof closed[0] * (size_t)--nclosed);
    struct left *l = &closed[nclosed++];
    ksnprintf(l->url, sizeof l->url, "%s", url);
    ksnprintf(l->title, sizeof l->title, "%s", title);
    l->scroll = at;
}

/* ---- private tabs ---- */
#define SECRET_URL "about:private"
static const char secret_page[] = "<title>Private Tab</title><style>body{font-family:sans-serif;font-size:14px}</style><body bgcolor=\"#ece7f8\"><center><br><br><table width=560 cellpadding=18><tr><td bgcolor=\"#ffffff\">"
    "<h1><font color=\"#4c3c90\">A private tab</font></h1><p>The pages you read here are not put in the History, nor typed in for you later. "
    "Cookies and whatever else sites leave are forgotten when the last private tab closes, and sites you are signed in to elsewhere don't know you here.</p>"
    "<p>The sites themselves, and whoever runs your network, can still see that you visit them. Files you download and bookmarks you add are yours to keep.</p></table></center>";

/* The last of them has closed: so has all they kept. */
static void secrets_end(void)
{
    for (int k = 0; k < ntabs; k++)
        if (tabs[k].secret)
            return;
    for (int i = ncookies - 1; i >= 0; i--)
        if (cookies[i].secret)
            drop_cookie(i);
    shelves_forget(SECRET_SHELF);
}

/* ---- the start page ---- */
static int own_text(int16_t id, char *out, int cap)
{
    Handle h = GetResource(FOUR_CC('T', 'E', 'X', 'T'), id);
    if (!h)
        return 0;
    int n = (int)MIN(GetHandleSize(h), (Size)cap);
    memcpy(out, Gn(deref(h), (uint32_t)n), (size_t)n);
    return n;
}

static void own_page(const char *url, bool push, int32_t want_scroll)   /* what is in body */
{
    body_plain = false;
    body_cs = BW_MACROMAN;
    status_msg[0] = 0;
    page_ready(url, push, want_scroll);
}

/* A row of the start page's lists. */
static int start_row(char *out, int cap, const char *title, const char *url, const char *icon)
{
    char u[900], t[300], cut[50];
    ksnprintf(cut, sizeof cut, "%s", title[0] ? title : bare(url));
    if (strlen(title) >= sizeof cut)
        cut[sizeof cut - 2] = (char)0xc9;
    html_text(u, sizeof u, url);
    html_text(t, sizeof t, cut);
    return ksnprintf(out, (size_t)cap, "<tr><td width=16><img src=\"about:picture/%s\" width=16 height=16><td><a href=\"%s\">%s</a>", icon, u, t);
}

/* One of the parts of the start page that are not always the same. */
static int start_part(const char *what, char *out, int cap)
{
    enum { ROWS = 6 };
    uint32_t now = NFClockNow(), hour = now % 86400 / 3600, d = now / 86400;
    int n = 0;
    bool morning = hour >= 5 && hour < 12, day = hour >= 12 && hour < 18;
    if (!strcmp(what, "BANNER"))
        return ksnprintf(out, (size_t)cap, "%s", morning ? "morning" : day ? "day" : "night");
    if (!strcmp(what, "HELLO"))
        return ksnprintf(out, (size_t)cap, "Good %s", morning ? "morning" : day ? "afternoon" : "evening");
    if (!strcmp(what, "DATE")) {
        static const char *const months[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September",
                                                "October", "November", "December" };
        uint32_t dd, mm, yy;
        date_of(d, &dd, &mm, &yy);
        return ksnprintf(out, (size_t)cap, "%s, %u %s %u", days[d % 7], (unsigned)dd, months[(mm - 1) % 12], (unsigned)yy);
    }
    if (!strcmp(what, "MARKS")) {
        for (int i = nmarks - 1; i >= 0 && i >= nmarks - ROWS; i--)
            n += start_row(out + n, cap - n, marks[i].title, marks[i].url, "star16");
        if (!nmarks)
            n = ksnprintf(out, (size_t)cap, "<tr><td class=none>Click the star at the top of the window to keep the page you are reading.");
        return n;
    }
    if (!strcmp(what, "AGAIN"))                 /* the pages of last time */
        return !nlast ? 0 : ksnprintf(out, (size_t)cap, "<tr><td width=16><img src=\"about:picture/history16\" width=16 height=16><td><a href=\"about:again\"><b>Pick up where you left off</b></a> "
                                      "<small>(%d page%s)</small>", nlast, nlast == 1 ? "" : "s");
    if (!strcmp(what, "PAST")) {
        int rows = nlast > 0;
        for (int i = npast - 1; i >= 0 && rows < ROWS; i--, rows++)
            n += start_row(out + n, cap - n, past[i].title, past[i].url, "globe16");
        if (!rows)
            n = ksnprintf(out, (size_t)cap, "<tr><td class=none>The pages you read will be here, to go back to.");
        return n;
    }
    if (!strcmp(what, "ACTION") || !strcmp(what, "FIELD") || !strcmp(what, "ENGINE"))
        return ksnprintf(out, (size_t)cap, "%s", what[0] == 'A' ? engines[engine].form : what[0] == 'F' ? engines[engine].field : engines[engine].name);
    if (!strcmp(what, "TIP")) {                 /* another one every time: they are lines of a TEXT */
        static char t[6000];
        static int turn = -1;
        int len = own_text(TEXT_TIPS + 1, t, sizeof t - 1), lines = 0;
        t[len] = 0;
        for (int i = 0; i < len; i++)
            lines += t[i] == '\n';
        if (!lines)
            return 0;
        turn = turn < 0 ? (int)(now / 60 % (uint32_t)lines) : (turn + 1) % lines;
        const char *s = t;
        for (int k = turn; k > 0; s++)
            k -= *s == '\n';
        while (s[n] && s[n] != '\n' && n < cap - 1) {
            out[n] = s[n];
            n++;
        }
    }
    return n;
}

/* The page is a TEXT resource with places like %HELLO% to fill in. */
static void show_start(const char *url, bool push, int32_t want_scroll)
{
    static char t[16000];
    int len = own_text(TEXT_HOME, t, sizeof t);
    size_t n = 0;
    for (int i = 0; i < len && n + 1 < BODY_MAX; i++) {
        char w[12];
        int k = 0;
        while (t[i] == '%' && k < 11 && i + 1 + k < len && t[i + 1 + k] >= 'A' && t[i + 1 + k] <= 'Z') {
            w[k] = t[i + 1 + k];
            k++;
        }
        if (k && i + 1 + k < len && t[i + 1 + k] == '%') {
            w[k] = 0;
            n += (size_t)start_part(w, body + n, BODY_MAX - (int)n);
            i += k + 1;
        } else {
            body[n++] = t[i];
        }
    }
    body_n = n;
    own_page(url, push, want_scroll);
}

static void mark_page(void)
{
    const char *page_url = shown_url();
    for (int i = 0; i < nmarks; i++)
        if (!strcmp(marks[i].url, page_url)) {
            set_status("\"%s\" is in your bookmarks already.", marks[i].title);
            return;
        }
    if (nmarks >= MAX_MARKS || strlen(page_url) >= sizeof marks[0].url) {
        SysBeep(1);
        set_status(nmarks >= MAX_MARKS ? "There is no room for more bookmarks." : "The page's address is too long for a bookmark.");
        return;
    }
    add_mark(doc.title[0] ? doc.title : page_url, page_url);
    marks_menu();
    save_prefs();
    set_status("Added \"%s\" to your bookmarks.", marks[nmarks - 1].title);
    draw_toolbar();
}

/* The star in the toolbar. */
static void toggle_mark(void)
{
    const char *page_url = shown_url();
    for (int i = 0; i < nmarks; i++)
        if (!strcmp(marks[i].url, page_url)) {
            memmove(&marks[i], &marks[i + 1], (size_t)(nmarks - i - 1) * sizeof marks[0]);
            nmarks--;
            marks_menu();
            save_prefs();
            set_status("It is no longer in your bookmarks.");
            draw_toolbar();
            return;
        }
    mark_page();
}

/* Mac Roman (what is typed) as UTF-8 (what servers expect). */
static void to_utf8(const char *s, char *out, int cap)
{
    int o = 0;
    for (; *s && o < cap - 4; s++) {
        uint8_t c = (uint8_t)*s;
        uint32_t cp = c;
        if (c >= 0x80) {
            cp = '?';
            for (unsigned k = 0; k < sizeof mac_map / sizeof mac_map[0]; k++)
                if (mac_map[k].b == c) {
                    cp = mac_map[k].cp;
                    break;
                }
        }
        if (cp < 0x80) {
            out[o++] = (char)cp;
        } else if (cp < 0x800) {
            out[o++] = (char)(0xc0 | cp >> 6);
            out[o++] = (char)(0x80 | (cp & 0x3f));
        } else {
            out[o++] = (char)(0xe0 | cp >> 12);
            out[o++] = (char)(0x80 | (cp >> 6 & 0x3f));
            out[o++] = (char)(0x80 | (cp & 0x3f));
        }
    }
    out[o] = 0;
}

/* ---- local files ---- */
static bool is_picture(const char *nm, int nl)
{
    static const char *const ends[] = { ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".webp", ".svg" };
    for (unsigned i = 0; i < ARRAY_SIZE(ends); i++) {
        int k = (int)strlen(ends[i]);
        if (nl > k && bw_starts(nm + nl - k, (size_t)k, ends[i]))
            return true;
    }
    return false;
}

static bool load_spec(const FSSpec *spec, const char *url, bool push)
{
    int16_t ref;
    if (FSpOpenDF(spec, fsRdPerm, &ref) != noErr)
        return false;
    int32_t len = 0;
    GetEOF(ref, &len);
    if (len > BODY_MAX)
        len = BODY_MAX;
    int32_t got = len;
    FSRead(ref, &got, body);
    FSClose(ref);
    body_n = (size_t)(got > 0 ? got : 0);
    int nl = spec->name[0];
    const char *nm = (const char *)spec->name + 1;
    body_plain = !(nl > 4 && (bw_starts(nm + nl - 4, 4, ".htm") || bw_starts(nm + nl - 5, 5, ".html")));
    body_cs = bw_guess_charset(body, body_n, NULL);
    file_vref = spec->vRefNum;
    file_dir = spec->parID;
    status_msg[0] = 0;
    if (is_picture((const char *)nm, nl))
        picture_page(url, push);
    else
        page_ready(url, push, -1);
    return true;
}

static void open_spec(const FSSpec *spec, bool push)
{
    char url[BW_URL_MAX], name[80];
    int nl = spec->name[0];
    memcpy(name, spec->name + 1, (size_t)nl);
    name[nl] = 0;
    char enc[256] = "";
    for (int i = 0; i < nl; i++) {           /* spaces and the like, percent-encoded */
        uint8_t c = (uint8_t)name[i];
        if (bw_alpha((char)c) || bw_digit((char)c) || c == '.' || c == '-' || c == '_')
            ksnprintf(enc + strlen(enc), sizeof enc - strlen(enc), "%c", c);
        else
            ksnprintf(enc + strlen(enc), sizeof enc - strlen(enc), "%%%02X", c);
    }
    ksnprintf(url, sizeof url, "file:///%s", enc);
    if (!load_spec(spec, url, push))
        error_page(url, push, "Can't open the file", "The file couldn't be read.");
}

/* file:///name: a file in the folder of the last file opened */
static bool file_spec(const char *p, FSSpec *spec)
{
    const char *last = p;
    for (const char *q = p; *q && *q != '?'; q++)
        if (*q == '/')
            last = q + 1;
    uint8_t name[64];
    int n = 0;
    for (const char *q = last; *q && *q != '?' && n < 63; q++) {
        if (*q == '%' && hexval(q[1]) >= 0 && hexval(q[2]) >= 0) {
            name[1 + n++] = (uint8_t)(hexval(q[1]) * 16 + hexval(q[2]));
            q += 2;
        } else {
            name[1 + n++] = (uint8_t)*q;
        }
    }
    name[0] = (uint8_t)n;
    return n && file_dir && FSMakeFSSpec(file_vref, file_dir, name, spec) == noErr;
}

/* A file beside the page. */
static bool load_file(const char *path, int32_t most, Ptr *buf, int32_t *n)
{
    FSSpec spec;
    int16_t ref;
    int32_t len = 0;
    if (!file_spec(path, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return false;
    GetEOF(ref, &len);
    if (len <= most && (*buf = NewPtr(MAX(len, 1)))) {
        FSRead(ref, &len, Gn(*buf, (uint32_t)MAX(len, 1)));
        *n = MAX(len, 0);
    }
    FSClose(ref);
    return *buf != 0;
}

static void open_file_url(const struct bw_url *u, const char *url, bool push)
{
    FSSpec spec;
    if (!file_spec(u->path, &spec) || !load_spec(&spec, url, push))
        error_page(url, push, "Can't open the file",
                   "Files open from File > Open File, and the files beside the one opened that it links to.");
}

/* ---- going places ---- */
static void go(const char *typed, bool push, const char *post, int32_t want_scroll)
{
    char from[sizeof go_from];
    const char *type = go_type;
    go_type = NULL;
    bool fresh = go_fresh, source = bw_starts(typed, strlen(typed), SOURCE), to_read = bw_starts(typed, strlen(typed), READER);
    ksnprintf(from, sizeof from, "%s", go_from);
    go_from[0] = 0;
    go_fresh = false;
    typed = plain_url(typed);
    if (bw_starts(typed, strlen(typed), "magnet:?")) {          /* for Magpie, which finds it on the clipboard */
        put_clip(typed, (int)strlen(typed));
        said = true;
        set_status("The link has been copied. In Magpie, choose Add Link.");
        return;
    }
    if (loading() && ld.tab != cur && !page_f.is_post) {        /* one behind can wait */
        struct tab *t = &tabs[ld.tab];
        ksnprintf(t->want, sizeof t->want, "%s%s", ld.source ? SOURCE : ld.reader ? READER : "", page_f.url);
        t->push = ld.push;
        t->want_scroll = ld.want_scroll;
        t->tried = false;
    }
    if (loading())
        stop_loading(NULL);
    finding = false;
    addr_tail = 0;
    struct bw_url u;
    char url[BW_URL_MAX];
    if (!bw_url_parse(typed, &u)) {
        /* words: a search */
        char q[BW_URL_MAX] = "", w[BW_URL_MAX];
        to_utf8(typed, w, sizeof w);
        bw_url_encode(q, sizeof q, w);
        ksnprintf(url, sizeof url, "%s%s", engines[engine].url, q);
        if (!bw_url_parse(url, &u))
            return;
    }
    bool google = for_google && !source && !post && google_words(&u, url, sizeof url);
    if (google && !bw_url_parse(url, &u))
        return;
    bw_url_format(&u, url, sizeof url);
    as_source = source && (bw_eq(u.scheme, "about") || bw_eq(u.scheme, "file"));
    as_reader = to_read && bw_eq(u.scheme, "file");
    if (bw_eq(u.scheme, "about")) {
        if (bw_eq(u.path, "home")) {
            show_start(url, push, want_scroll);
            return;
        }
        if (bw_eq(u.path, "tips")) {
            body_n = (size_t)own_text(TEXT_TIPS, body, BODY_MAX);
            own_page(url, push, want_scroll);
            return;
        }
        if (bw_eq(u.path, "bookmarks")) {
            show_marks(url, push);
            return;
        }
        if (bw_eq(u.path, "history")) {
            show_past(url, push);
            return;
        }
        if (bw_eq(u.path, "downloads")) {
            show_downs(url, push);
            return;
        }
        if (bw_eq(u.path, "private")) {
            show_html(secret_page, url, push);
            return;
        }
        if (bw_eq(u.path, "again")) {
            resume();
            return;
        }
        show_html(bw_eq(u.path, "blank") ? "" : "<h2>No such page</h2>", url, push);
        return;
    }
    if (bw_eq(u.scheme, "file")) {
        open_file_url(&u, url, push);
        return;
    }
    if (!bw_eq(u.scheme, "http") && !bw_eq(u.scheme, "https")) {
        char d[200];
        ksnprintf(d, sizeof d, "The browser can't follow %s: links.", u.scheme);
        set_status("%s", d);
        SysBeep(1);
        return;
    }
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        char d[300];
        ksnprintf(d, sizeof d, "The network isn't ready (%s). Connect an Ethernet cable or join a Wi-Fi network "
                  "in the Network control panel, then try again.", ni.status);
        error_page(url, push, "Not connected", d);
        return;
    }
    ld.tab = cur;
    ld.push = push;
    ld.source = source;
    ld.reader = to_read;
    ld.want_scroll = want_scroll;
    ld.google = google;
    ksnprintf(address, sizeof address, "%s", url);
    addr_focus = false;
    page_f.headed = page_headed;
    page_f.take = page_take;
    fetch_ready(&page_f, url, post, PAGE_TYPES);
    if (post && type) {
        static char kind[160];
        ksnprintf(kind, sizeof kind, "%s", type);
        page_f.post_type = kind;
    }
    ksnprintf(page_f.from, sizeof page_f.from, "%s", from);
    page_f.fresh = fresh;
    page_f.secret = tabs[cur].secret;
    fetch_ask(&page_f);
    if (page_f.state == F_FAILED) {
        error_page(url, push, page_f.title, page_f.why);
        return;
    }
    set_status(page_f.state == F_LOOK ? "Looking up %s\xc9" : "Connecting to %s\xc9", page_f.u.host);
    SetPort(win);
    draw_toolbar();
}

static void submit(int form, int pressed)
{
    if (form < 0 || form >= doc.nforms)
        return;
    static char q[FETCH_POST_MAX], v[BW_VALUE_MAX * 3];
    q[0] = 0;
    for (int i = 0; i < doc.ninputs; i++) {
        const struct bw_input *in = &doc.inputs[i];
        if (in->form != form || !in->name[0])
            continue;
        if ((in->type == BW_IN_CHECK || in->type == BW_IN_RADIO) && !in->checked)
            continue;
        if (in->type == BW_IN_SUBMIT && i != pressed)
            continue;
        if (q[0])
            bw_cat(q, sizeof q, "&", 1);
        bw_url_encode(q, sizeof q, in->name);
        bw_cat(q, sizeof q, "=", 1);
        to_utf8(in->value, v, sizeof v);
        for (char *p = v, *e; in->area && *p; p = e + (*e == '\n')) {     /* (its lines end in CR LF) */
            for (e = p; *e && *e != '\n'; e++)
                ;
            char end = *e;
            *e = 0;
            bw_url_encode(q, sizeof q, p);
            *e = end;
            if (end)
                bw_cat(q, sizeof q, "%0D%0A", 6);
        }
        if (!in->area)
            bw_url_encode(q, sizeof q, v);
    }
    const char *base = doc.base[0] ? doc.base : page_url;
    char action[BW_URL_MAX];
    bw_url_resolve(base, doc.pool + doc.forms[form].action, action, sizeof action);
    page_host(page_url, go_from, sizeof go_from);
    if (doc.forms[form].post) {
        go(action, true, q, -1);
        return;
    }
    char *qm = action;
    while (*qm && *qm != '?' && *qm != '#')
        qm++;
    *qm = 0;
    static char url[BW_URL_MAX + FETCH_POST_MAX];
    ksnprintf(url, sizeof url, "%s?%s", action, q);
    if (strlen(url) >= BW_URL_MAX) {
        go_from[0] = 0;
        set_status("That is too much for this form to send.");
        SysBeep(1);
        return;
    }
    go(url, true, NULL, -1);
}

static void back(void)
{
    if (!can_back() || live_travel(hist_pos - 1))
        return;
    hist[hist_pos].scroll = scroll;
    hist_pos--;
    go(hist[hist_pos].url, false, NULL, hist[hist_pos].scroll);
}

static void forward(void)
{
    if (!can_forward() || live_travel(hist_pos + 1))
        return;
    hist[hist_pos].scroll = scroll;
    hist_pos++;
    go(hist[hist_pos].url, false, NULL, hist[hist_pos].scroll);
}

static void reload(void)
{
    if (here()) {
        stop_loading("Stopped.");
        return;
    }
    if (page_url[0]) {
        stop_pics();
        for (int k = 0; k < doc.nimages; k++)   /* its pictures too */
            if (pic_of[k] >= 0)
                drop_pic(pic_of[k]);
        for (int k = 0; k < doc.nsheets; k++)
            if (sheet_of[k] >= 0)
                drop_sheet(sheet_of[k]);
        doc.nimages = doc.nsheets = 0;
        go_fresh = true;
        go(page_url, false, NULL, scroll);
    }
}

static void open_location(void)
{
    caret_in = NULL;
    addr_focus = true;
    addr_all = true;
    addr_tail = 0;
    field = -1;
    finding = false;
    SetPort(win);
    draw_toolbar();
    redraw_page();
    draw_status();
}

/* The page's HTML (or text) as a file. */
/* The page on paper: laid out again as wide as the sheet, and cut between
 * lines, never through one (unless a picture is taller than a sheet). */
static void print_page(void)
{
    enum { EDGE = 36, SHEETS = 200 };
    uint8_t t[64], file[64], msg[200];
    char s[160], n[64];
    static int32_t cut[SHEETS + 1];
    GrafPtr was;
    GetPort(&was);
    OSErr e = NFPrintOpen(595, 842);
    if (e) {
        set_status(e == fBsyErr ? "Another program is printing. Try again when it has finished." : "There is not enough memory to print.");
        return;
    }
    NFSetBusy(true);
    int kept_w = view.w, kept_h = view.h, wide = 595 - 2 * EDGE, high = 842 - 2 * EDGE;
    int32_t kept = scroll;
    print_width = wide * 4 / 3;                 /* the letters are three quarters of the screen's */
    lay_out();
    print_width = 0;
    wide = wide * 4 / 3, high = high * 4 / 3;
    int sheets = 0;
    for (int32_t y = 0; y < doc.height && sheets < SHEETS; ) {
        int32_t end = y + high;
        for (int again = 0; again < 40 && end < doc.height; again++) {
            int32_t up = end;
            for (int i = 0; i < doc.nruns; i++) {
                const struct bw_run *r = &doc.runs[i];
                int a, d;
                if (r->kind == BW_FILL || r->kind == BW_FRAME || r->kind == BW_RULE)
                    continue;
                int32_t top = r->y, foot = r->y + r->h;
                if (r->kind == BW_TEXT || r->kind == BW_BULLET) {
                    metrics(NULL, r->style, &a, &d);
                    top = r->y - a, foot = r->y + d;
                }
                if (top < end && foot > end && top > y + high / 3)
                    up = MIN(up, top);
            }
            if (up == end)
                break;
            end = up;
        }
        cut[sheets++] = y;
        cut[sheets] = y = MIN(end, (int32_t)doc.height);
    }
    view.w = wide + 1;
    on_paper = true;
    has_sel = false;
    Rect big = { 0, 0, 842 * 4 / 3, 595 * 4 / 3 }, paper = { 0, 0, 842, 595 };
    for (int p = 0; p < sheets && !e; p++) {
        SetPort(view.gw);
        ClipRect(&big);
        PicHandle whole = OpenPicture(&big);
        if (!whole) {
            e = memFullErr;
            break;
        }
        print_x = EDGE * 4 / 3, print_y = EDGE * 4 / 3;
        scroll = cut[p];
        view.h = cut[p + 1] - cut[p];
        paint_page();
        ClipRect(&big);
        use_style(0);
        TextFont(kFontSans);
        TextSize(10);
        TextFace(0);
        grey(0x7777);
        ksnprintf(s, sizeof s, "%d of %d", p + 1, sheets);
        MoveTo((int16_t)(print_x + wide - TextWidth(s, 0, (int16_t)strlen(s))), (int16_t)(842 * 4 / 3 - 24));
        DrawText(s, 0, (int16_t)strlen(s));
        MoveTo((int16_t)print_x, (int16_t)(842 * 4 / 3 - 24));
        DrawText(page_url, 0, (int16_t)MIN((int)strlen(page_url), 90));
        ClosePicture();
        print_x = print_y = 0;
        PicHandle pic = OpenPicture(&paper);    /* the same, at three quarters */
        if (pic) {
            DrawPicture(whole, &paper);
            ClosePicture();
            e = NFPrintPage(pic);
            KillPicture(pic);
        } else {
            e = memFullErr;
        }
        KillPicture(whole);
    }
    on_paper = false;
    view.w = kept_w, view.h = kept_h, scroll = kept;
    SetPort(view.gw);
    Rect all = { 0, 0, (int16_t)kept_h, (int16_t)kept_w };
    ClipRect(&all);
    name_of(page_url, doc.title, t);
    int k = MIN((int)t[0], 50);
    memcpy(n, t + 1, (size_t)k), n[k] = 0;
    e = e ? (NFPrintClose(NULL, NULL), e) : NFPrintClose(nf_pstr(msg, n[0] ? n : "Web Page"), file);
    lay_out();
    NFSetBusy(false);
    SetPort(was);
    draw_all();
    char where[64];
    NFPrinter(where);
    if (e)
        set_status(e == memFullErr ? "There is not enough memory to print all of it." : "The disk could not be written: nothing was printed.");
    else if (!where[0]) {
        memcpy(n, file + 1, MIN((int)file[0], 63)), n[MIN((int)file[0], 63)] = 0;
        set_status("Printed to %s, a PDF file in the Printouts folder.", n);
    }
}

static void save_page(void)
{
    uint8_t name[64], ask[40];
    StandardFileReply reply;
    if (doc.title[0]) {
        name_of("", doc.title, name);
        int n = MIN((int)name[0], 26);
        memcpy(name + 1 + n, body_plain ? ".txt " : ".html", 5);
        name[0] = (uint8_t)(n + (body_plain ? 4 : 5));
    } else {
        name_of(page_url, "", name);
    }
    StandardPutFile(nf_pstr(ask, "Save this page as:"), name, &reply);
    if (!reply.sfGood)
        return;
    int16_t ref;
    int32_t n = (int32_t)body_n;
    OSErr e = FSpCreate(&reply.sfFile, 0, 0, smSystemScript);
    if (!e || e == dupFNErr)
        e = FSpOpenDF(&reply.sfFile, fsRdWrPerm, &ref);
    if (!e) {
        e = FSWrite(ref, &n, body);
        if (!e)
            e = SetEOF(ref, n);
        FSClose(ref);
    }
    if (e)
        SysBeep(1);
    set_status(e ? "The page couldn't be saved." : "Saved the page, without its pictures.");
}

/* ---- several pages at once ---- */
/* The page in front is in the variables above; its tab holds only where it
 * has been. The others' pages wait in their tabs. */
static void tab_empty(struct tab *t)
{
    if (t->body)
        DisposePtr(t->body);
    if (t->fields)
        DisposePtr(t->fields);
    t->body = t->fields = 0;
    t->nfields = 0;
}

static Ptr keep_copy(const void *d, size_t n)
{
    Ptr p = NewPtr((Size)(n ? n : 1));
    if (p && n)
        memcpy(Gn(p, (uint32_t)n), d, n);
    return p;
}

/* The page in front makes way for another. */
static void tab_leave(void)
{
    struct tab *t = &tabs[cur];
    whole_forget();
    live_end();                                 /* (its scripts begin again when it comes back) */
    stop_pics();
    tab_empty(t);
    ksnprintf(t->url, sizeof t->url, "%s", page_url);
    ksnprintf(t->title, sizeof t->title, "%s", doc.title);
    t->scroll = scroll;
    t->plain = body_plain;
    t->cs = body_cs;
    t->vref = file_vref;
    t->dir = file_dir;
    t->n = body_n;
    if (page_url[0])
        t->body = keep_copy(body, body_n);      /* (no room for it: it is fetched again) */
    if (doc.ninputs && (t->fields = keep_copy(doc.inputs, sizeof doc.inputs[0] * (size_t)doc.ninputs)))
        t->nfields = doc.ninputs;
}

static void tab_enter(int k)
{
    struct tab *t = &tabs[cur = k];
    addr_focus = finding = false;
    addr_tail = 0;
    status_msg[0] = 0;
    file_vref = t->vref;
    file_dir = t->dir;
    place_bar();
    if (t->body) {
        body_n = t->n;
        memcpy(body, Gn(t->body, (uint32_t)t->n), t->n);
        body_plain = t->plain;
        body_cs = t->cs;
        nrestore = t->nfields;
        if (nrestore)
            memcpy(doc.inputs, Gn(t->fields, (uint32_t)(sizeof doc.inputs[0] * (size_t)nrestore)), sizeof doc.inputs[0] * (size_t)nrestore);
        tab_empty(t);
        static char url[BW_URL_MAX];
        as_reader = t->to_read;
        t->to_read = false;
        ksnprintf(url, sizeof url, "%s", as_reader ? plain_url(t->url) : t->url);
        page_ready(url, false, t->scroll);
    } else {
        body_n = 0;
        body_plain = false;
        page_url[0] = 0;
        page_ready("", false, 0);
        if (t->want[0]) {
            ksnprintf(address, sizeof address, "%s", t->want);
        } else if (t->url[0]) {
            ksnprintf(t->want, sizeof t->want, "%s", t->url);
            t->push = t->fresh = false;
            t->want_scroll = t->scroll;
        }
    }
    if (loading() && ld.tab == cur) {
        ksnprintf(address, sizeof address, "%s", page_f.url);
        set_status("Loading %s\xc9", page_f.u.host);
    } else if (t->want[0]) {
        static char url[BW_URL_MAX];
        ksnprintf(url, sizeof url, "%s", t->want);
        t->want[0] = 0;
        ksnprintf(go_from, sizeof go_from, "%s", t->from);
        go(url, t->push, NULL, t->want_scroll);
    } else if (doc.next[0]) {
        send_on();
    }
    SetPort(win);
    draw_toolbar();
    draw_tabs();
}

static void tab_show(int k)
{
    if (k == cur || k < 0 || k >= ntabs)
        return;
    tab_leave();
    tab_enter(k);
}

/* Another, empty, behind the page in front. -1: there are enough. */
static int tab_add(void)
{
    if (ntabs >= MAX_TABS) {
        SysBeep(1);
        set_status("Eight pages at once is all there is room for. Close one first.");
        return -1;
    }
    struct tab *t = &tabs[ntabs++];
    memset(t, 0, sizeof *t);
    t->hpos = -1;
    t->id = ++tab_ids;
    if (ntabs == 2) {                           /* the strip of tabs appears */
        place_bar();
        lay_out_again();
        SetPort(win);
        draw_all();
    }
    return ntabs - 1;
}

static void tab_new(bool secret)
{
    if (tab_add() < 0)
        return;
    tab_leave();
    tabs[ntabs - 1].secret = secret;
    tab_enter(ntabs - 1);
    if (secret) {
        go(SECRET_URL, true, NULL, -1);
        open_location();
        return;
    }
    go(new_tabs == NEW_HOME ? home : new_tabs == NEW_BLANK ? "about:blank" : HOME_URL, true, NULL, -1);
    if (new_tabs != NEW_HOME || !strcmp(home, HOME_URL))
        open_location();
}

/* A link in a tab of its own, which loads while the page in front is read. */
static void tab_open(const char *url)
{
    if (!bw_starts(url, strlen(url), "http")) {
        static char u[BW_URL_MAX];
        ksnprintf(u, sizeof u, "%s", url);
        int k = tab_add();
        if (k >= 0) {
            tabs[k].secret = tabs[cur].secret;
            tabs[k].vref = file_vref;
            tabs[k].dir = file_dir;
            tab_leave();
            tab_enter(k);
            go(u, true, NULL, -1);
        }
        return;
    }
    char from[128];
    page_host(page_url, from, sizeof from);
    int k = tab_add();
    if (k < 0)
        return;
    struct tab *t = &tabs[k];
    struct bw_url u;
    t->secret = tabs[cur].secret;
    static char words[BW_URL_MAX];
    if (for_google && bw_url_parse(url, &u) && google_words(&u, words, sizeof words))
        url = words;
    ksnprintf(t->want, sizeof t->want, "%s", url);
    ksnprintf(t->from, sizeof t->from, "%s", from);
    ksnprintf(t->title, sizeof t->title, "%s", bare(url));
    t->push = true;
    t->want_scroll = -1;
    SetPort(win);
    draw_tabs();
}

static void tab_close(int k)
{
    if (ntabs == 1) {
        quitting = true;
        return;
    }
    if (loading() && ld.tab == k)
        fetch_stop(&page_f);
    else if (loading() && ld.tab > k)
        ld.tab--;
    bool front = k == cur;
    if (front)
        live_end(), stop_pics(), whole_forget();
    bool secret = tabs[k].secret;
    if (!secret)
        remember_closed(front ? page_url : tabs[k].url[0] ? tabs[k].url : tabs[k].want, front ? doc.title : tabs[k].title, front ? scroll : tabs[k].scroll);
    shelves_forget(tabs[k].id + 1);
    tab_empty(&tabs[k]);
    memmove(&tabs[k], &tabs[k + 1], sizeof tabs[0] * (size_t)(ntabs - k - 1));
    ntabs--;
    if (secret)
        secrets_end();
    if (front) {
        tab_enter(MIN(k, ntabs - 1));
    } else {
        if (k < cur)
            cur--;
        if (ntabs == 1) {
            place_bar();
            lay_out_again();
        }
    }
    SetPort(win);
    draw_all();
}

/* What a page behind calls itself. */
static void quick_title(struct tab *t, const char *h, size_t n, enum bw_charset cs)
{
    for (size_t i = 0; i + 7 < n && i < 60000; i++) {
        if (h[i] != '<' || !bw_starts(h + i, n - i, "<title"))
            continue;
        while (i < n && h[i] != '>')
            i++;
        size_t e = ++i;
        while (e < n && h[e] != '<' && e - i < 300)
            e++;
        if (i < e) {
            char s[400];
            s[decode(h + i, e - i, cs, true, s, (int)sizeof s - 1)] = 0;
            const char *p = s;
            while (bw_space(*p))
                p++;
            ksnprintf(t->title, sizeof t->title, "%s", p);
        }
        return;
    }
}

/* The page that has come is one behind. */
static void tab_came(struct tab *t)
{
    if (page_f.state == F_DONE)
        t->body = keep_copy(recv_buf, recv_n);
    if (page_f.state != F_DONE || !t->body) {   /* asked for again, and what is wrong shown, when it comes to the front */
        ksnprintf(t->want, sizeof t->want, "%s%s", ld.source ? SOURCE : ld.reader ? READER : "", page_f.url);
        t->tried = true;
    } else {
        t->n = recv_n;
        t->to_read = ld.reader;
        t->plain = !is_html(&page_f.h) || ld.source;
        t->cs = bw_guess_charset(recv_buf, recv_n, page_f.h.charset);
        t->scroll = ld.want_scroll;
        ksnprintf(t->url, sizeof t->url, "%s%s", ld.source ? SOURCE : ld.reader ? READER : "", page_f.url);
        push_hist(t, t->url, ld.push, 0);
        quick_title(t, recv_buf, recv_n, t->cs);
        if (!ld.source && !t->secret && page_f.h.status < 400)
            add_past(NFClockNow(), t->title, page_f.url);
    }
    SetPort(win);
    draw_tabs();
}

/* The next page wanted behind, when nothing else is on its way. */
static void step_tabs(void)
{
    for (int k = 0; k < ntabs && !loading(); k++)
        if (k != cur && tabs[k].want[0] && !tabs[k].tried) {
            struct tab *t = &tabs[k];
            ld.tab = k;
            ld.push = t->push;
            ld.want_scroll = t->want_scroll;
            ld.google = false;
            ld.source = bw_starts(t->want, strlen(t->want), SOURCE);
            ld.reader = bw_starts(t->want, strlen(t->want), READER);
            page_f.headed = page_headed;
            page_f.take = page_take;
            fetch_ready(&page_f, plain_url(t->want), NULL, PAGE_TYPES);
            page_f.secret = t->secret;
            ksnprintf(page_f.from, sizeof page_f.from, "%s", t->from);
            t->want[0] = 0;
            fetch_ask(&page_f);
            if (!loading())
                tab_came(t);
            return;
        }
}

/* The page as it was sent, in a tab of its own. */
static void view_source(void)
{
    static char url[BW_URL_MAX];
    if (!page_url[0] || plain_url(page_url) != page_url || tab_add() < 0)
        return;
    ksnprintf(url, sizeof url, "%s", page_url);
    Ptr text = keep_copy(body, body_n);
    size_t n = body_n;
    enum bw_charset cs = body_cs;
    if (!text)
        return;
    tabs[ntabs - 1].secret = tabs[cur].secret;
    tab_leave();
    tabs[ntabs - 1].vref = file_vref;
    tabs[ntabs - 1].dir = file_dir;
    tab_enter(ntabs - 1);
    memcpy(body, Gn(text, (uint32_t)n), n);
    DisposePtr(text);
    body_n = n;
    body_cs = cs;
    status_msg[0] = 0;
    as_source = true;
    page_ready(url, true, 0);
}

/* The same page, looking different. */
static void look_again(void)
{
    save_prefs();
    lay_out_again();
    SetPort(win);
    draw_page();
    DrawControls(win);
}

static void set_zoom(int z)
{
    static const char *const names[] = { "small", "normal", "large", "larger", "largest" };
    if (z < LEAST_ZOOM || z > MOST_ZOOM) {
        SysBeep(1);
        return;
    }
    zoom = z;
    look_again();
    set_status("Text size: %s", names[z - LEAST_ZOOM]);
}

static void set_home(void)
{
    if (!strcmp(home, page_url))
        ksnprintf(home, sizeof home, "%s", HOME_URL);
    else if (strlen(page_url) < sizeof home)
        ksnprintf(home, sizeof home, "%s", page_url);
    save_prefs();
    set_status(strcmp(home, HOME_URL) ? "Home is this page now." : "Home is the start page now.");
}

/* ---- Preferences ---- */
enum { DLOG_PREFS = 129, P_OK = 1, P_CANCEL, P_HOME, P_THIS, P_START, P_TAB, P_ENGINE, P_GOOGLE, P_TEXT, P_PICS, P_SHEETS, P_COOKIES,
       P_PAST, P_FORGET_PAST, P_FORGET_COOKIES, P_SCRIPTS, P_BEGIN };

static ControlHandle pref(DialogPtr d, int item)
{
    int16_t type;
    Handle h;
    Rect box;
    GetDialogItem(d, (int16_t)item, &type, &h, &box);
    return h;
}

static void preferences(void)
{
    DialogPtr d = GetNewDialog(DLOG_PREFS, 0, kFirstWindowOfClass);
    if (!d)
        return;
    uint8_t p[256];
    SetDialogItemText(pref(d, P_HOME), nf_pstr(p, home));
    SetControlValue(pref(d, P_TAB), (int16_t)(new_tabs + 1));
    SetControlValue(pref(d, P_ENGINE), (int16_t)(engine + 1));
    SetControlValue(pref(d, P_GOOGLE), for_google);
    SetControlValue(pref(d, P_TEXT), (int16_t)(zoom - LEAST_ZOOM + 1));
    SetControlValue(pref(d, P_PICS), show_pics);
    SetControlValue(pref(d, P_SHEETS), use_sheets);
    SetControlValue(pref(d, P_SCRIPTS), use_scripts);
    SetControlValue(pref(d, P_COOKIES), (int16_t)(cookie_rule + 1));
    SetControlValue(pref(d, P_PAST), keep_past);
    SetControlValue(pref(d, P_BEGIN), resume_first + 1);
    HiliteControl(pref(d, P_THIS), page_url[0] && strlen(page_url) < 255 ? 0 : 255);
    HiliteControl(pref(d, P_FORGET_PAST), npast ? 0 : 255);
    HiliteControl(pref(d, P_FORGET_COOKIES), ncookies || shelf_clock ? 0 : 255);
    SetDialogDefaultItem(d, P_OK);
    SetDialogCancelItem(d, P_CANCEL);
    SelectDialogItemText(d, P_HOME, 0, 32767);
    ShowWindow(d);
    bool no_past = false, no_cookies = false, scripts = use_scripts;
    int16_t item;
    do {
        ModalDialog(NULL, &item);
        switch (item) {
        case P_GOOGLE: case P_PICS: case P_SHEETS: case P_PAST: case P_SCRIPTS:
            SetControlValue(pref(d, item), !GetControlValue(pref(d, item)));
            break;
        case P_THIS: case P_START:
            SetDialogItemText(pref(d, P_HOME), nf_pstr(p, item == P_THIS ? page_url : HOME_URL));
            SelectDialogItemText(d, P_HOME, 0, 32767);
            break;
        case P_FORGET_PAST:                     /* (done when OK is clicked: the button says it will be) */
            no_past = true;
            HiliteControl(pref(d, item), 255);
            break;
        case P_FORGET_COOKIES:
            no_cookies = true;
            HiliteControl(pref(d, item), 255);
            break;
        }
    } while (item != P_OK && item != P_CANCEL);
    if (item == P_OK) {
        Str255 t;
        char typed[256], *s = typed;
        GetDialogItemText(pref(d, P_HOME), t);
        memcpy(typed, t + 1, t[0]);
        typed[t[0]] = 0;
        while (*s == ' ')
            s++;
        for (size_t n = strlen(s); n && s[n - 1] == ' ';)
            s[--n] = 0;
        struct bw_url u;
        if (!*s)
            ksnprintf(home, sizeof home, "%s", HOME_URL);
        else if (bw_url_parse(s, &u))
            bw_url_format(&u, home, sizeof home);
        else
            SysBeep(1);                         /* not an address: as it was */
        new_tabs = GetControlValue(pref(d, P_TAB)) - 1;
        engine = GetControlValue(pref(d, P_ENGINE)) - 1;
        for_google = GetControlValue(pref(d, P_GOOGLE));
        zoom = GetControlValue(pref(d, P_TEXT)) - 1 + LEAST_ZOOM;
        show_pics = GetControlValue(pref(d, P_PICS));
        use_sheets = GetControlValue(pref(d, P_SHEETS));
        scripts = GetControlValue(pref(d, P_SCRIPTS));
        cookie_rule = GetControlValue(pref(d, P_COOKIES)) - 1;
        keep_past = GetControlValue(pref(d, P_PAST));
        resume_first = GetControlValue(pref(d, P_BEGIN)) == 2;
        if (no_past)
            npast = 0, past_changed = true;
        if (no_cookies || cookie_rule == COOKIES_NONE)
            ncookies = 0, shelves_forget(0);
        cookies_changed = true;                 /* (what is kept on the card may be less now) */
    }
    DisposeDialog(d);
    SetPort(win);
    if (item != P_OK)
        return;
    if (scripts != use_scripts && (!strcmp(page_url, HOME_URL) || !strcmp(page_url, PAST_URL)))
        use_scripts = scripts;
    save_past(true);
    stop_pics();
    if (!strcmp(page_url, HOME_URL) || !strcmp(page_url, PAST_URL)) {     /* pages that show some of it */
        save_prefs();
        go(page_url, false, NULL, scroll);
    } else if (scripts != use_scripts) {        /* the page as it was sent, with its scripts or without */
        use_scripts = scripts;
        save_prefs();
        static char url[BW_URL_MAX];
        ksnprintf(url, sizeof url, "%s", page_url);
        if (!bw_starts(url, strlen(url), SOURCE))
            page_ready(url, false, scroll);
    } else {
        look_again();
    }
    draw_toolbar();
    set_status("Your preferences have been saved.");
}

/* ---- finding words ---- */
static void select_range(struct bw_place a, struct bw_place b)
{
    if (place_before(b, a)) {
        struct bw_place t = a;
        a = b;
        b = t;
    }
    has_sel = a.run != b.run || a.off != b.off;
    sel_a = a;
    sel_b = b;
}

/* Every place the words are, in the page as it is laid out now. */
static void find_all(void)
{
    struct bw_place from = { 0, 0 };
    nfound = 0;
    found_now = -1;
    while (find_text[0] && nfound < MAX_FOUND && bw_find(&doc, find_text, from, &found[nfound].a, &found[nfound].b))
        from = found[nfound++].b;
}

/* To one of them. */
static void show_found(int k)
{
    if (!nfound) {
        found_now = -1;
        has_sel = false;
        redraw_page();
        set_status(find_text[0] ? "\"%s\" isn't on this page." : "", find_text);
        return;
    }
    found_now = k;
    select_range(found[k].a, found[k].b);
    int32_t y = doc.runs[found[k].a.run].y;
    if (y < scroll + 30 || y > scroll + view_h() - 20) {
        scroll = MAX(MIN(y - view_h() / 3, max_scroll()), 0);
        sync_bar();
    }
    redraw_page();
    DrawControls(win);
    if (nfound == MAX_FOUND)
        set_status("%d of very many", k + 1);
    else
        set_status("%d of %d", k + 1, nfound);
}

/* The next one, or the one before. */
static void find_next(bool back)
{
    if (!find_text[0])
        return;
    int k = finding ? found_now : -1;
    if (!finding || !nfound)
        find_all();
    if (k < 0 && has_sel)                       /* from what is selected */
        for (k = 0; k < nfound && place_before(found[k].a, sel_a); k++)
            ;
    else if (k < 0)
        k = back ? nfound : -1;
    if (!nfound)
        SysBeep(1);
    else if (has_sel && k < nfound && k >= 0 && place_before(sel_a, found[k].a) && !back)
        k--;
    show_found(nfound ? (back ? (k > 0 ? k : nfound) - 1 : (k + 1) % nfound) : 0);
    if (!finding)                               /* (Find Again alone lights up only the one) */
        nfound = 0, found_now = -1, redraw_page();
}

/* As it is typed: the first from the top of the window. */
static void find_typed(void)
{
    find_all();
    int k = 0;
    while (k < nfound && doc.runs[found[k].a.run].y < scroll)
        k++;
    show_found(k < nfound ? k : 0);
}

static void end_find(void)
{
    finding = false;
    nfound = 0;
    found_now = -1;
    redraw_page();                              /* (the one it was at stays selected, to copy) */
}

static void start_find(void)
{
    finding = true;
    caret_in = NULL;
    find_all();
    addr_focus = false;
    field = -1;
    status_msg[0] = 0;
    SetPort(win);
    draw_toolbar();
    redraw_page();
    draw_status();
}

/* ---- the clipboard ---- */
static void put_clip(const char *s, int n)
{
    Ptr p = n > 0 ? NewPtr(n) : 0;
    if (!p)
        return;
    memcpy(Gn(p, (uint32_t)n), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}

/* What typing goes to; NULL: the page. */
static char *typing(int *cap)
{
    if (addr_focus)
        return *cap = sizeof address, address;
    if (finding)
        return *cap = sizeof find_text, find_text;
    if (field >= 0 && field < doc.ninputs)
        return *cap = sizeof doc.inputs[0].value, doc.inputs[field].value;
    return NULL;
}

static void show_typing(void)
{
    if (addr_focus)
        draw_address();
    else if (finding)
        draw_status();
    else
        redraw_page();
}

static bool edit_text(char *s, int cap, char ch, bool *all);

/* The scripts hear of what was typed. */
static void field_typed(void)
{
    if (!alive || addr_focus || finding)
        return;
    live_acted = true;
    live_send_field(field);
    live_after(true);
}

/* For the clipboard, where lines end in CR. */
static void clip_lines(char *out, int cap, const char *s)
{
    bw_copy(out, cap, s, -1);
    for (; *out; out++)
        *out = *out == '\n' ? '\r' : *out;
}

static void edit_command(int item)
{
    static char text[32768];
    int cap = 0;
    char *t = typing(&cap);
    if (addr_focus && addr_tail && item == I_PASTE)
        address[addr_tail] = 0;                 /* it goes where the filled in part is */
    if (addr_focus && item != I_COPY)
        addr_tail = 0;
    bool secret = t && !addr_focus && !finding && doc.inputs[field].type == BW_IN_PASSWORD;
    if (item == I_ALL) {
        struct bw_place end = { doc.nruns, 0 };
        if (addr_focus)
            addr_all = true;
        else if (!t)
            select_range((struct bw_place){ 0, 0 }, end);
        t ? show_typing() : redraw_page();
    } else if (item == I_COPY && !t) {
        if (has_sel)
            put_clip(text, bw_copy_text(&doc, sel_a, sel_b, text, sizeof text));
    } else if ((item == I_COPY || item == I_CUT) && t && !secret) {
        clip_lines(text, sizeof text, t);
        put_clip(text, (int)strlen(text));
    }
    if ((item == I_CUT || item == I_CLEAR) && t && !(secret && item == I_CUT)) {
        t[0] = 0;
        show_typing();
        field_typed();
    }
    if (item == I_PASTE && t) {
        uint32_t off;
        Handle h = NewHandle(0);
        int32_t n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
        const char *p = n > 0 ? (const char *)Gn(deref(h), (uint32_t)n) : NULL;
        bool lines = !addr_focus && !finding && doc.inputs[field].area;
        for (int32_t i = 0; i < n && i < cap; i++)
            edit_text(t, cap, lines && (p[i] == '\r' || p[i] == '\n') ? '\n' : (uint8_t)p[i] < ' ' || p[i] == 127 ? ' ' : p[i], addr_focus ? &addr_all : NULL);
        if (addr_focus)                         /* an address has no space at its end */
            for (int k = (int)strlen(t); k && t[k - 1] == ' '; k--)
                t[k - 1] = 0;
        if (h)
            DisposeHandle(h);
        finding ? find_typed() : show_typing();
        if (finding)
            draw_status();
        field_typed();
    }
}

static void open_file(void)
{
    StandardFileReply reply;
    StandardGetFile(NULL, -1, NULL, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile, true);
}

/* ---- menus ---- */
static void stop(void);

static void able(MenuHandle m, int item, bool on)
{
    if (on)
        EnableItem(m, (int16_t)item);
    else
        DisableItem(m, (int16_t)item);
}

static void update_menus(void)
{
    int cap;
    MenuHandle e = GetMenuHandle(M_EDIT);
    bool t = typing(&cap) != NULL;
    able(e, I_CUT, t);
    able(e, I_COPY, t || has_sel);
    able(e, I_PASTE, t);
    able(e, I_CLEAR, t);
    able(e, I_AGAIN, find_text[0]);
    MenuHandle g = GetMenuHandle(M_GO), v = GetMenuHandle(M_VIEW);
    uint8_t s[40];
    CheckItem(v, I_PICTURES, show_pics);
    CheckItem(v, I_SHEETS, use_sheets);
    able(v, I_LARGER, zoom < MOST_ZOOM);
    able(v, I_SMALLER, zoom > LEAST_ZOOM);
    able(v, I_NORMAL, zoom != 0);
    able(v, I_SOURCE, page_url[0] && plain_url(page_url) == page_url);
    able(v, I_READER, can_read || reading());
    CheckItem(v, I_READER, reading());
    able(GetMenuHandle(M_FILE), I_REOPEN, nclosed > 0);
    able(g, I_RESUME, nlast > 0);
    able(g, I_NEXT_TAB, ntabs > 1);
    bool is_home = !strcmp(home, page_url);
    able(g, I_SET_HOME, page_url[0] && (!is_home || strcmp(home, HOME_URL)));
    SetMenuItemText(g, I_SET_HOME, nf_pstr(s, is_home && strcmp(home, HOME_URL) ? "Use the Start Page as Home" : "Use This Page as Home"));
    SetMenuItemText(GetMenuHandle(M_FILE), I_CLOSE, nf_pstr(s, ntabs > 1 ? "Close Tab" : "Close"));
    if (can_back())
        EnableItem(g, I_BACK);
    else
        DisableItem(g, I_BACK);
    if (can_forward())
        EnableItem(g, I_FORWARD);
    else
        DisableItem(g, I_FORWARD);
    if (here() || F_BUSY(&sv.f))
        EnableItem(g, I_STOP);
    else
        DisableItem(g, I_STOP);
}

static void stop(void)
{
    if (here()) {
        stop_loading("Stopped.");
    } else if (F_BUSY(&sv.f)) {
        fetch_stop(&sv.f);
        if (sv.ref) {
            FSClose(sv.ref);
            FSpDelete(&sv.spec);
            sv.ref = 0;
        }
        set_status("Stopped: the file wasn't saved.");
        down_ends(D_FAILED, "stopped");
    }
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_NEW_TAB || item == I_SECRET_TAB)
            tab_new(item == I_SECRET_TAB);
        else if (item == I_REOPEN)
            reopen();
        else if (item == I_OPEN_LOC)
            open_location();
        else if (item == I_OPEN_FILE)
            open_file();
        else if (item == I_SAVE)
            save_page();
        else if (item == I_PRINT)
            print_page();
        else if (item == I_CLOSE)
            tab_close(cur);
        else if (item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_FIND)
            start_find();
        else if (item == I_AGAIN)
            find_next(false);
        else if (item == I_PREFS)
            preferences();
        else
            edit_command(item);
        break;
    case M_MARKS:
        if (item == I_ADD)
            mark_page();
        else if (item == I_SHOW)
            go(MARKS_URL, true, NULL, -1);
        else if (item >= I_FIRST && item - I_FIRST < nmarks)
            go(marks[item - I_FIRST].url, true, NULL, -1);
        break;
    case M_GO:
        if (item == I_BACK)
            back();
        else if (item == I_FORWARD)
            forward();
        else if (item == I_RELOAD) {
            if (!here())
                reload();
        } else if (item == I_STOP) {
            stop();
        } else if (item == I_HOME) {
            go(home, true, NULL, -1);
        } else if (item == I_SET_HOME) {
            set_home();
        } else if (item == I_HISTORY) {
            go(PAST_URL, true, NULL, -1);
        } else if (item == I_DOWNLOADS) {
            go(DOWN_URL, true, NULL, -1);
        } else if (item == I_RESUME) {
            resume();
        } else if (item == I_NEXT_TAB) {
            tab_show((cur + 1) % ntabs);
        }
        break;
    case M_VIEW:
        if (item == I_LARGER) {
            set_zoom(zoom + 1);
        } else if (item == I_SMALLER) {
            set_zoom(zoom - 1);
        } else if (item == I_NORMAL) {
            set_zoom(0);
        } else if (item == I_PICTURES || item == I_SHEETS) {
            if (item == I_PICTURES)
                show_pics = !show_pics;
            else
                use_sheets = !use_sheets;
            stop_pics();
            look_again();
        } else if (item == I_READER) {
            toggle_reader();
        } else if (item == I_SOURCE) {
            view_source();
        }
        break;
    }
    HiliteMenu(0);
}

/* ---- the mouse ---- */
static bool track_button(int i)
{
    Rect r = button_rect(i);
    bool in = true;
    draw_button(i, true);
    while (StillDown()) {
        Point p;
        GetMouse(&p);
        bool now = PtInRect(p, &r);
        if (now != in) {
            in = now;
            draw_button(i, in);
        }
    }
    draw_button(i, false);
    return in;
}

static int to_hash(const char *u)
{
    int n = 0;
    while (u[n] && u[n] != '#')
        n++;
    return n;
}

static void follow(const char *href)
{
    static char url[BW_URL_MAX];
    int n = 0;
    resolve(href, url, sizeof url);
    if (live_jump(url))
        return;
    if (reading() && bw_starts(url, strlen(url), plain_url(page_url)) && url[to_hash(plain_url(page_url))] == '#')
        href = url + to_hash(url);
    if (href[0] == '#') {                       /* on this page */
        int32_t y = bw_anchor_y(&doc, href + 1);
        if (y >= 0)
            scroll_to(y);
        return;
    }
    if (bw_starts(href, strlen(href), "about:file?")) {
        static char what[20];
        ksnprintf(what, sizeof what, "%s", href + 11);
        if (!strcmp(page_url, DOWN_URL))        /* only our own pages may ask for these */
            down_click(what);
        return;
    }
    if (bw_starts(href, strlen(href), "about:reader?")) {
        char c = href[13];
        if (!reading())
            return;
        if (c == 'w' && href[15] == 'o') {
            toggle_reader();
        } else {
            int32_t at = scroll;
            reader_look = c == 'n' ? RD_NIGHT : c == 'w' ? RD_WHITE : RD_PAPER;
            save_prefs();
            if (whole.body) {
                static char url[BW_URL_MAX];
                ksnprintf(url, sizeof url, "%s", page_url);
                if (make_article(Gn(whole.body, (uint32_t)whole.n), whole.n, whole.cs, plain_url(url)))
                    page_ready(url, false, at);
            } else {
                go(page_url, false, NULL, at);
            }
        }
        return;
    }
    if (bw_starts(href, strlen(href), "about:forget?")) {
        const char *what = href + 13;           /* only our own pages may ask for that */
        if (!strcmp(page_url, PAST_URL) && (!strcmp(what, "pages") || !strcmp(what, "cookies"))) {
            if (what[0] == 'p')
                npast = 0, past_changed = true;
            else
                ncookies = 0, cookies_changed = true, shelves_forget(0);
            save_past(true);
            show_past(PAST_URL, false);
            return;
        }
        if (strcmp(page_url, MARKS_URL))
            return;
        for (const char *p = href + 13; bw_digit(*p) && n < 1000; p++)
            n = n * 10 + *p - '0';
        if (n < nmarks) {
            memmove(&marks[n], &marks[n + 1], sizeof marks[0] * (size_t)(nmarks - n - 1));
            nmarks--;
            marks_menu();
            save_prefs();
            int32_t at = scroll;
            show_marks(MARKS_URL, false);
            scroll_to(at);
        }
        return;
    }
    resolve(href, url, sizeof url);
    page_host(page_url, go_from, sizeof go_from);
    go(url, true, NULL, -1);
}

/* A <select>'s menu. A long one comes in pages: the menu's first and last
 * items turn them. */
static void pop_menu(const struct bw_run *r, struct bw_input *in)
{
    enum { PAGE = 30 };
    static char lines[PAGE][124];
    int from = in->noptions > PAGE ? in->chosen / PAGE * PAGE : 0;
    Rect c = content_rect();
    Point p = { (int16_t)(c.top + r->y - scroll + 2), (int16_t)(c.left + r->x) };
    LocalToGlobal(&p);
    while (in->noptions) {
        uint8_t t[130];
        int n = MIN(in->noptions - from, PAGE), up = from > 0, down = from + n < in->noptions;
        MenuHandle m = NewMenu(M_POPUP, nf_pstr(t, "x"));
        if (!m)
            return;
        for (int i = 0; i < n + up + down; i++) {
            AppendMenu(m, nf_pstr(t, "x"));
            ksnprintf(lines[MIN(i, PAGE - 1)], sizeof lines[0], "%s", i < up ? "Earlier\xc9" : i - up < n ? option_text(in, from + i - up, NULL) : "More\xc9");
            SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(t, lines[MIN(i, PAGE - 1)][0] ? lines[MIN(i, PAGE - 1)] : " "));
        }
        bool here = in->chosen >= from && in->chosen < from + n;
        if (here)
            CheckItem(m, (int16_t)(in->chosen - from + up + 1), true);
        int k = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)(here ? in->chosen - from + up + 1 : 1)) & 0xffff) - 1;
        DisposeMenu(m);
        if (k < 0)
            return;
        if (k < up) {
            from -= PAGE;
        } else if (k - up >= n) {
            from += PAGE;
        } else {
            const char *v;
            in->chosen = (int16_t)(from + k - up);
            option_text(in, in->chosen, &v);
            ksnprintf(in->value, sizeof in->value, "%s", v);
            return;
        }
    }
}

/* A Control-click, or the other button: what can be done with what is there. */
static void pop_context(Point p, int hit)
{
    enum { NOTHING, OPEN, OPEN_TAB, COPY, SAVE, P_OPEN, P_COPY, P_SAVE, BACK, FORWARD, RELOAD, MARK, COPY_TEXT, VIEW };
    static char link[BW_URL_MAX], pic[BW_URL_MAX];
    int8_t does[16];
    int n = 0;
    uint8_t t[64];
    const struct bw_run *r = hit >= 0 ? &doc.runs[hit] : NULL;
    MenuHandle m = NewMenu(M_POPUP, nf_pstr(t, "x"));
    if (!m)
        return;
#define ITEM(what, words) (AppendMenu(m, nf_pstr(t, words)), does[n++] = (what))
    if (r && r->link >= 0) {
        resolve(doc.pool + doc.links[r->link], link, sizeof link);
        ITEM(OPEN, "Open Link");
        ITEM(OPEN_TAB, "Open Link in New Tab");
        ITEM(COPY, "Copy Link's Address");
        ITEM(SAVE, "Download Linked File\xc9");
    }
    if (r && r->kind == BW_IMAGE && r->image >= 0) {
        picture_url(doc.pool + doc.images[r->image].src, pic, sizeof pic);
        if (n)
            ITEM(NOTHING, "(-");
        ITEM(P_OPEN, "Open Picture");
        ITEM(P_COPY, "Copy Picture's Address");
        ITEM(P_SAVE, "Download Picture\xc9");
    }
    if (!n) {
        if (has_sel) {
            ITEM(COPY_TEXT, "Copy");
            ITEM(NOTHING, "(-");
        }
        ITEM(BACK, can_back() ? "Back" : "(Back");
        ITEM(FORWARD, can_forward() ? "Forward" : "(Forward");
        ITEM(RELOAD, "Reload");
        ITEM(NOTHING, "(-");
        ITEM(MARK, "Add Bookmark");
        ITEM(VIEW, "View Source");
    }
#undef ITEM
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, 0) & 0xffff);
    DisposeMenu(m);
    SetPort(win);
    switch (k >= 1 && k <= n ? does[k - 1] : NOTHING) {
    case OPEN: follow(doc.pool + doc.links[r->link]); break;
    case OPEN_TAB: tab_open(link); break;
    case VIEW: view_source(); break;
    case COPY: put_clip(link, (int)strlen(link)); break;
    case SAVE: start_save(link, "", true); break;
    case P_OPEN: go(pic, true, NULL, -1); break;
    case P_COPY: put_clip(pic, (int)strlen(pic)); break;
    case P_SAVE: start_save(pic, "", true); break;
    case BACK: back(); break;
    case FORWARD: forward(); break;
    case RELOAD: reload(); break;
    case MARK: mark_page(); break;
    case COPY_TEXT: edit_command(I_COPY); break;
    }
}

static struct bw_place mouse_place(Point p)
{
    Rect c = content_rect();
    struct bw_place at = { 0, 0 };
    bw_place_at(&doc, p.h - c.left, p.v - c.top + scroll, &at);
    return at;
}

/* Selecting text, from where the button went down. true: some was. */
static bool drag_select(Point p, bool wait)
{
    Rect c = content_rect();
    struct bw_place a = mouse_place(p), b, last = a;
    bool moved = !wait;
    while (StillDown()) {
        Point q;
        GetMouse(&q);
        if (!moved && ABS(q.h - p.h) < 5 && ABS(q.v - p.v) < 5)
            continue;
        moved = true;
        int32_t was = scroll;
        if (q.v < c.top)
            scroll_to(scroll - 16);
        else if (q.v >= c.bottom)
            scroll_to(scroll + 16);
        b = mouse_place(q);
        if (b.run == last.run && b.off == last.off && scroll == was)
            continue;
        last = b;
        select_range(a, b);
        redraw_page();
        DrawControls(win);
    }
    return moved && has_sel;
}

static bool in_word(char c) { return bw_alpha(c) || bw_digit(c) || c == '\'' || (uint8_t)c == 0xd5 || ((uint8_t)c >= 0x80 && (uint8_t)c < 0xa0); }

static void select_word(Point p)
{
    struct bw_place a = mouse_place(p), b = a;
    const char *t = doc.pool + doc.runs[a.run].text;
    while (a.off > 0 && in_word(t[a.off - 1]))
        a.off--;
    while (b.off < doc.runs[b.run].len && in_word(t[b.off]))
        b.off++;
    select_range(a, b);
    redraw_page();
}

static void place_caret(int k, int x, int y);

/* The same on a live page: its scripts hear of it first, and may see to it. */
static void live_click(Point p, int hit, int16_t mods, bool twice)
{
    const struct bw_run *r = hit >= 0 ? &doc.runs[hit] : NULL;
    int32_t at = live_spot(p, hit), life = live_no;
    int k = r ? r->input : -1, type = k >= 0 ? doc.inputs[k].type : -1;
    bool words = r && r->kind == BW_TEXT && r->link < 0, redo = addr_focus || field >= 0 || has_sel;
    static char href[BW_URL_MAX], url[BW_URL_MAX];
    href[0] = 0;
    if (r && r->link >= 0)
        ksnprintf(href, sizeof href, "%s", doc.pool + doc.links[r->link]);
    live_acted = true;
    live_hold = true;                           /* the page keeps still until this is over */
    bool no = live_point("mousedown", at, p, mods);
    addr_focus = false;
    has_sel = false;
    if (!no)
        live_to_field(type == BW_IN_TEXT || type == BW_IN_PASSWORD ? k : -1);
    if (field >= 0) {
        finding = false;
        if (field == k)
            place_caret(k, p.h - content_rect().left, p.v - content_rect().top + scroll);
    }
    SetPort(win);
    if (redo || field >= 0) {
        draw_toolbar();
        redraw_page();
        draw_status();
    }
    if (type == BW_IN_SELECT) {
        int was = doc.inputs[k].chosen;
        if (!no) {
            pop_menu(r, &doc.inputs[k]);
            SetPort(win);
            redraw_page();
            if (doc.inputs[k].chosen != was) {
                live_send_field(k);
                lc.at = at;
                live_do(OP_SETTLED);
            }
        }
        live_hold = false;
        live_after(true);
        return;
    }
    bool dragged = !no && k < 0 && drag_select(p, true);
    Point q = p;
    while (StillDown())
        ;
    GetMouse(&q);
    Rect c = content_rect();
    bool same = !dragged && PtInRect(q, &c) && (live_spot(q, bw_hit(&doc, q.h - c.left, q.v - c.top + scroll)) == at || (ABS(q.h - p.h) < 5 && ABS(q.v - p.v) < 5));
    live_point("mouseup", at, q, mods);
    bool done = !same || live_point("click", at, q, mods);
    if (same && twice) {
        live_point("dblclick", at, q, mods);
        if (!done && words)
            select_word(p);
    }
    if (!done && type == BW_IN_SUBMIT) {
        lc.at = at;
        lc.on = true;
        live_do(OP_SUBMIT);
    }
    live_hold = false;
    if (!done && href[0]) {
        if (live_way.post)
            DisposePtr(live_way.post);
        live_way.post = 0;
        live_way.on = false;                    /* (the link has the last word) */
        resolve(href, url, sizeof url);
        if (mods & cmdKey)
            tab_open(url);
        else
            follow(href);
    }
    if (life == live_no)
        live_after(true);
}

static void click_page(Point p, int16_t mods)
{
    static uint32_t last_when;
    static Point last_at;
    Rect c = content_rect();
    int hit = bw_hit(&doc, p.h - c.left, p.v - c.top + scroll);
    bool twice = TickCount() - last_when < (uint32_t)GetDblTime() && ABS(p.h - last_at.h) < 4 && ABS(p.v - last_at.v) < 4;
    last_when = TickCount();
    last_at = p;
    if (mods & controlKey) {
        pop_context(p, hit);
        return;
    }
    if (alive && !live_off) {
        live_click(p, hit, mods, twice);
        return;
    }
    bool redo = addr_focus || field >= 0 || has_sel;
    addr_focus = false;
    field = -1;
    has_sel = false;
    const struct bw_run *r = hit >= 0 ? &doc.runs[hit] : NULL;
    if (r && r->input >= 0) {
        struct bw_input *in = &doc.inputs[r->input];
        if (in->type == BW_IN_TEXT || in->type == BW_IN_PASSWORD) {
            field = r->input;
            finding = false;
            place_caret(field, p.h - c.left, p.v - c.top + scroll);
            draw_status();
        } else if (in->type == BW_IN_CHECK) {
            in->checked = !in->checked;
        } else if (in->type == BW_IN_SELECT) {
            pop_menu(r, in);
            SetPort(win);
        } else if (in->type == BW_IN_RADIO) {
            for (int i = 0; i < doc.ninputs; i++)
                if (doc.inputs[i].type == BW_IN_RADIO && doc.inputs[i].form == in->form &&
                    !strcmp(doc.inputs[i].name, in->name))
                    doc.inputs[i].checked = false;
            in->checked = true;
        } else if (in->type == BW_IN_SUBMIT) {
            submit(in->form, r->input);
            return;
        }
        draw_toolbar();
        redraw_page();
        return;
    }
    if (redo) {
        draw_toolbar();
        redraw_page();
    }
    if (r && r->link >= 0) {
        int link = r->link;
        if (!drag_select(p, true)) {
            has_sel = false;
            static char url[BW_URL_MAX];
            resolve(doc.pool + doc.links[link], url, sizeof url);
            if (mods & cmdKey)
                tab_open(url);
            else
                follow(doc.pool + doc.links[link]);
        }
        return;
    }
    if (twice && r && r->kind == BW_TEXT) {     /* a word */
        select_word(p);
        return;
    }
    drag_select(p, false);
}

static void grow(Point where)
{
    Rect limits = { 200, 420, 2000, 3000 };
    int32_t sz = GrowWindow(win, where, &limits);
    if (!sz)
        return;
    SizeWindow(win, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
    SetPort(win);
    place_bar();
    lay_out_again();
    live_do(OP_SIZED);
    Rect p = port_rect();
    InvalRect(&p);
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 2000, 3000 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGrow:
        grow(e->where);
        break;
    case inZoomIn:
    case inZoomOut:
        if (TrackBox(w, e->where, (int16_t)part)) {
            SetPort(win);
            Rect p = port_rect();
            EraseRect(&p);
            ZoomWindow(w, (int16_t)part, true);
            place_bar();
            lay_out_again();
            live_do(OP_SIZED);
            p = port_rect();
            InvalRect(&p);
        }
        break;
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quitting = true;
        break;
    case inContent: {
        if (w != FrontWindow()) {
            SelectWindow(w);
            break;
        }
        SetPort(win);
        Point p = e->where;
        GlobalToLocal(&p);
        ControlHandle c;
        int16_t cp = FindControl(p, win, &c);
        if (cp && c == vbar) {
            if (cp == inThumb) {
                TrackControl(c, p, NULL);
                scroll_to((int32_t)GetControlValue(vbar) * scale);
            } else {
                TrackControl(c, p, scroll_action);
            }
            break;
        }
        for (int i = 0; i < NBUTTONS; i++) {
            Rect r = button_rect(i);
            if (PtInRect(p, &r)) {
                if (!track_button(i))
                    return;
                if (i == B_BACK)
                    back();
                else if (i == B_FORWARD)
                    forward();
                else if (i == B_RELOAD)
                    reload();
                else if (i == B_MARK)
                    toggle_mark();
                else if (i == B_PAST)
                    go(PAST_URL, true, NULL, -1);
                else
                    go(home, true, NULL, -1);
                return;
            }
        }
        Rect lamp = badge_rect();
        if (PtInRect(p, &lamp)) {               /* the lighthouse: home */
            bool in = true;
            draw_badge(true);
            while (StillDown()) {
                GetMouse(&p);
                if (PtInRect(p, &lamp) != in)
                    in = !in, draw_badge(in);
            }
            draw_badge(false);
            if (in)
                go(home, true, NULL, -1);
            return;
        }
        for (int i = 0; i <= ntabs && ntabs > 1; i++) {
            Rect r = tab_rect(i);
            if (!PtInRect(p, &r))
                continue;
            if (i == ntabs)
                tab_new(tabs[cur].secret);
            else if (p.h < r.left + 17)
                tab_close(i);
            else
                tab_show(i);
            return;
        }
        Rect a = address_rect();
        if (has_reader() && !here()) {
            Rect pill = reader_rect();
            if (PtInRect(p, &pill)) {
                while (StillDown())
                    ;
                GetMouse(&p);
                if (PtInRect(p, &pill))
                    toggle_reader();
                return;
            }
        }
        if (PtInRect(p, &a)) {
            if (!addr_focus) {
                addr_focus = true;
                addr_all = true;
                caret_in = NULL;
            } else {
                addr_all = false;
                caret_in = address;
                TextFont(kFontSans);
                TextSize(12);
                TextFace(0);
                caret = letter_at(address, (int)strlen(address), p.h - addr_x);
            }
            addr_tail = 0;
            field = -1;
            finding = false;
            draw_toolbar();
            redraw_page();
            return;
        }
        Rect cr = content_rect();
        if (PtInRect(p, &cr))
            click_page(p, (int16_t)e->modifiers);
        break;
    }
    }
}

/* ---- the keyboard ---- */
static bool edit_text(char *s, int cap, char ch, bool *all)
{
    int n = (int)strlen(s), at = caret_at(s);
    uint8_t c = (uint8_t)ch;
    if (all && *all) {
        *all = false;
        if (c == 0x1c || c == 0x1e || c == 1)
            return caret = 0, true;
        if (c == 0x1d || c == 0x1f || c == 4)
            return caret = n, true;
        if (ch == 8 || ch == 127 || c >= ' ') {
            s[0] = 0;
            n = at = caret = 0;
            if (ch == 8 || ch == 127)
                return true;
        } else {
            *all = true;
        }
    }
    if (c == 0x1c || c == 0x1d) {               /* the arrows, Home and End */
        caret = MAX(MIN(at + (c == 0x1c ? -1 : 1), n), 0);
    } else if (c == 1 || c == 4) {
        caret = at = c == 1 ? 0 : n;
    } else if (ch == 8 || ch == 127) {
        if (ch == 8 && at)
            at = --caret;
        else if (ch == 8 || at == n)
            return true;
        memmove(s + at, s + at + 1, (size_t)(n - at));
    } else if ((c >= ' ' || ch == '\n') && n + 1 < cap) {
        memmove(s + at + 1, s + at, (size_t)(n - at + 1));
        s[at] = ch;
        caret++;
    } else {
        return false;
    }
    return true;
}

/* The run a field is drawn by. */
static const struct bw_run *field_run(int k)
{
    for (int i = 0; i < doc.nruns; i++)
        if (doc.runs[i].kind == BW_FIELD && doc.runs[i].input == k)
            return &doc.runs[i];
    return NULL;
}
static int field_pad(const struct bw_run *r) { return r->box >= 0 ? MIN(MAX(doc.boxes[r->box].round[0] / 2, 6), 16) : 4; }

/* A line up or down in a text area. */
static void area_move(const char *s, const struct bw_run *r, int by)
{
    int at = caret_at(s), n = (int)strlen(s), width = r->w - 2 * field_pad(r) - 4, before = -1, before_end = 0, x = 0;
    use_style(r->style);
    for (int i = 0, next = 0; i <= n; i = next) {
        int e = area_line(s, i, width, &next);
        if (at < next || next > n) {
            x = TextWidth(s + i, 0, (int16_t)(at - i));
            if (by < 0) {
                caret = before < 0 ? 0 : before + letter_at(s + before, before_end - before, x);
            } else if (next > n) {
                caret = n;
            } else {
                int from = next;
                e = area_line(s, from, width, &next);
                caret = from + letter_at(s + from, e - from, x);
            }
            return;
        }
        before = i;
        before_end = e > i && e == next ? e - 1 : e;
    }
}

/* A click in a field: typing goes there. */
static void place_caret(int k, int x, int y)
{
    static char shown[BW_VALUE_MAX];
    const struct bw_run *r = field_run(k);
    if (!r)
        return;
    const struct bw_input *in = &doc.inputs[k];
    int n = (int)strlen(in->value), pad = field_pad(r), up, down, was = caret_in == in->value ? caret : 0;
    bool had = caret_in == in->value;
    for (int i = 0; i <= n; i++)
        shown[i] = in->type == BW_IN_PASSWORD && i < n ? (char)0xa5 : in->value[i];
    metrics(NULL, r->style, &up, &down);
    use_style(r->style);
    caret_in = (char *)(uintptr_t)in->value;
    x -= r->x + pad;
    if (!in->area) {                            /* (it may have been drawn further along) */
        int upto = had ? TextWidth(shown, 0, (int16_t)MIN(was, n)) : 0;
        caret = letter_at(shown, n, x + MAX(upto - (r->w - 2 - 2 * pad), 0));
        return;
    }
    int width = r->w - 2 * pad - 4, fits = MAX((r->h - 8) / (up + down), 1), line = 0, skip = 0;
    for (int i = 0, next = 0; had && i <= n; i = next, line++) {
        area_line(shown, i, width, &next);
        if (was < next || next > n) {
            skip = MAX(line - fits + 1, 0);
            break;
        }
    }
    int want = MAX(y - r->y - 4, 0) / (up + down) + skip;
    line = 0;
    for (int i = 0, next = 0; i <= n; i = next, line++) {
        int e = area_line(shown, i, width, &next);
        if (line == want || next > n) {
            caret = i + letter_at(shown + i, e - i, x);
            if (caret == e && e == next && e > i)
                caret--;
            return;
        }
    }
}

static void key_page(char ch);
static void key(char ch, int16_t mods)
{
    if (addr_focus) {
        if (ch == '\r' || ch == 3) {
            char typed[BW_URL_MAX];
            ksnprintf(typed, sizeof typed, "%s", addr_tail ? addr_full : address);
            addr_focus = false;
            addr_tail = 0;
            go(typed, true, NULL, -1);
            draw_toolbar();
        } else if (ch == 27) {                  /* Escape: back to the page's address */
            ksnprintf(address, sizeof address, "%s", shown_url());
            addr_focus = false;
            addr_tail = 0;
            draw_toolbar();
        } else if (addr_tail && (ch == 0x1d || ch == 0x1c || ch == 9 || ch == 4 || ch == 0x1f)) {
            addr_tail = 0;                      /* an arrow: what was filled in is right */
            caret = (int)strlen(address);
            draw_address();
        } else {
            bool tail = addr_tail > 0;
            if (tail && (ch == 8 || (uint8_t)ch >= ' '))
                address[addr_tail] = 0, addr_tail = 0;
            if (tail && ch == 8) {              /* only what was filled in goes */
                draw_address();
            } else if (edit_text(address, sizeof address, ch, &addr_all)) {
                if ((uint8_t)ch > ' ' && ch != 127 && caret == (int)strlen(address))
                    complete();
                draw_address();
            }
        }
        return;
    }
    if (finding) {
        if (ch == '\r' || ch == 3 || ch == 0x1f || ch == 0x1e) {
            find_next((mods & shiftKey) || ch == 0x1e);
        } else if (ch == 27 || ch == 9) {
            end_find();
            set_status("%s", doc.title);
        } else if (edit_text(find_text, sizeof find_text, ch, NULL)) {
            if (ch == 8 || ch == 127 || (uint8_t)ch >= ' ')
                find_typed();
            draw_status();
        }
        return;
    }
    if (!alive || live_off) {
        key_page(ch);
        return;
    }
    int32_t life = live_no;
    live_acted = true;
    live_hold = true;
    bool no = live_press(ch, mods);
    if (!no)
        key_page(ch);
    if (life == live_no && alive) {
        live_press(0, mods);
        live_hold = false;
        live_after(true);
    }
}

/* A key for the page itself. */
static void key_page(char ch)
{
    if (field >= 0 && field < doc.ninputs) {
        struct bw_input *in = &doc.inputs[field];
        const struct bw_run *lines = in->area ? field_run(field) : NULL;
        if (lines && ch == '\r')
            ch = '\n';
        if (lines && (ch == 0x1e || ch == 0x1f)) {
            area_move(in->value, lines, ch == 0x1e ? -1 : 1);
            redraw_page();
        } else if ((ch == '\r' || ch == 3) && alive) {
            if (strcmp(field_was, in->value)) {
                field_remember();
                lc.at = (int32_t)in->at;
                live_do(OP_SETTLED);
            }
            lc.at = (int32_t)in->at;
            lc.on = false;
            live_do(OP_SUBMIT);
        } else if (ch == '\r' || ch == 3) {
            int f = in->form;
            field = -1;
            submit(f, -1);
        } else if (ch == 9) {                   /* the next field, if there is one */
            int i = field + 1;
            while (i < doc.ninputs && doc.inputs[i].type != BW_IN_TEXT && doc.inputs[i].type != BW_IN_PASSWORD)
                i++;
            i = i < doc.ninputs ? i : -1;
            if (alive)
                live_to_field(i);
            field = i;
            redraw_page();
        } else if (ch == 27) {
            if (alive)
                live_to_field(-1);
            field = -1;
            redraw_page();
        } else if (edit_text(in->value, sizeof in->value, ch, NULL)) {
            redraw_page();
            if (alive && (ch == 8 || ch == 127 || ch == '\n' || (uint8_t)ch >= ' '))
                live_send_field(field);
        }
        return;
    }
    int page = view_h() - LINE_STEP;
    switch ((uint8_t)ch) {
    case 0x1e: scroll_to(scroll - LINE_STEP); break;            /* up arrow */
    case 0x1f: scroll_to(scroll + LINE_STEP); break;            /* down arrow */
    case 0x0b: scroll_to(scroll - page); break;                 /* page up */
    case 0x0c: case ' ': scroll_to(scroll + page); break;       /* page down, space */
    case 0x01: scroll_to(0); break;                             /* home */
    case 0x04: scroll_to(max_scroll()); break;                  /* end */
    case 0x1c: case 8: back(); break;                           /* left arrow, delete */
    case 0x1d: forward(); break;                                /* right arrow */
    case 27: stop(); break;
    case 9: open_location(); break;                             /* Tab: the address bar */
    }
}

/* The link under the pointer, shown in the status bar. */
static void track_hover(void)
{
    static Point last = { -1, -1 };
    Point p;
    SetPort(win);
    GetMouse(&p);
    if (p.h == last.h && p.v == last.v)
        return;
    last = p;
    Rect c = content_rect();
    int h = -1;
    if (PtInRect(p, &c) && FrontWindow() == win) {
        int r = bw_hit(&doc, p.h - c.left, p.v - c.top + scroll);
        if (r >= 0)
            h = doc.runs[r].link;
        static int32_t at_was;
        static uint32_t told;
        int32_t at = alive && !live_off ? live_spot(p, r) : -1;
        if (alive && !live_off && live_begun && (at != at_was || TickCount() - told >= 4)) {
            at_was = at;
            told = TickCount();
            live_point("mousemove", at, p, 0);
            live_after(false);
            if (!alive)
                return;
        }
        if (h >= doc.nlinks)
            h = -1;
    }
    if (h != hover) {
        hover = h;
        said = false;
        draw_status();
    }
    int b = -1;
    for (int i = 0; i < NBUTTONS; i++) {
        Rect r = button_rect(i);
        if (PtInRect(p, &r))
            b = i;
    }
    if (b != over_button) {
        int was = over_button;
        over_button = b;
        if (was >= 0)
            draw_button(was, false);
        if (b >= 0)
            draw_button(b, false);
        grey(0);
    }
}

/* ---- Apple events ---- */
static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    if (e != noErr)
        return e;
    int32_t n = 0;
    AECountItems(&docs, &n);
    if (n >= 1) {
        FSSpec spec;
        AEKeyword k;
        DescType t;
        int32_t got;
        if (AEGetNthPtr(&docs, 1, typeFSS, &k, &t, &spec, (int32_t)sizeof spec, &got) == noErr) {
            open_spec(&spec, true);
            if (doc.next[0])            /* a page by which another program asks for an address */
                send_on();
        }
    }
    AEDisposeDesc(&docs);
    return noErr;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quitting = true;
    return noErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    Ptr room = NewPtr(2 * (BODY_MAX + 1));
    win = room ? GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass) : 0;
    if (!win)
        return 1;
    body = Gn(room, 2 * (BODY_MAX + 1));
    recv_buf = body + BODY_MAX + 1;
    GrafPtr wm;
    GetWMgrPort(&wm);
    SetPort(wm);
    Rect sr = port_rect();
    SetPort(win);
    Rect wr = port_rect();
    Point at = { 0, 0 };
    LocalToGlobal(&at);
    if (at.v + wr.bottom > sr.bottom - 4)       /* fewer lines than it is made for (1280 x 720) */
        SizeWindow(win, wr.right, (int16_t)(sr.bottom - 4 - at.v), false);
    Rect sb = { 0, 0, 100, SB_W };
    uint8_t empty[1] = { 0 };
    vbar = NewControl(win, &sb, empty, true, 0, 0, 0, scrollBarProc, 0);
    place_bar();
    ShowWindow(win);
    SelectWindow(win);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    page_f.conn = sv.f.conn = -1;
    sv.at = -1;
    load_cookies();
    load_shelves();
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        jobs[i].f.conn = -1;
    load_prefs();
    load_tabs();
    if (resume_first && nlast)
        resume();
    else
        go(home, true, NULL, -1);

    while (!quitting) {
        EventRecord e;
        bool busy = loading() || beam || F_BUSY(&sv.f), moving = step_frames();
        for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
            busy = busy || F_BUSY(&jobs[i].f);
        int nap = MIN(busy ? 1 : moving ? 2 : 6, live_turn());
        bool ev = WaitNextEvent(everyEvent, &e, (uint32_t)nap, 0);
        int turned = NFTakeWheel(0);            /* the mouse's wheel (1.0) */
        if (turned) {
            SetPort(win);
            scroll_to(scroll + turned * 80);
        }
        if (loading())
            step_load();
        step_save();
        step_pics();
        step_badge();
        step_tabs();
        step_downs();
        step_reader();
        save_past(false);
        static bool waiting;
        if (here() != waiting)                  /* the hourglass, until the page shows */
            NFSetBusy(waiting = here());
        if (FrontWindow() == win)
            track_hover();
        if (!ev)
            continue;
        switch (e.what) {
        case mouseDown:
            mouse_down(&e);
            break;
        case keyDown:
        case autoKey:
            SetPort(win);
            if (e.modifiers & cmdKey) {
                update_menus();
                char ch = (char)(e.message & charCodeMask);
                do_command(MenuKey(ch == '=' ? '+' : ch));
            } else if ((e.message & charCodeMask) == 9 && (e.modifiers & controlKey)) {
                tab_show((cur + 1) % ntabs);
            } else {
                key((char)(e.message & charCodeMask), (int16_t)e.modifiers);
            }
            break;
        case updateEvt:
            SetPort(win);
            BeginUpdate(win);
            draw_all();
            EndUpdate(win);
            break;
        case activateEvt:
            HiliteControl(vbar, (e.modifiers & activeFlag) ? 0 : 255);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    fetch_stop(&page_f);
    live_end();
    stop_pics();
    stop();
    save_past(true);
    DisposeWindow(win);
    return 0;
}
