/*
 * Web Browser - a native Ninefold application (original code;
 * docs/BROWSER.md).
 *
 * A small, plain web browser: it fetches pages and their pictures over
 * HTTP with the network calls (fetch.h; docs/NETWORK.md), reads their
 * HTML with its own core (core.c: URLs, HTTP, HTML layout) and draws them
 * with QuickDraw in Ninefold's fonts. The page is painted off the screen
 * and copied to the window whole. Scripts and style sheets of their own
 * are left out. https:// goes through Ninefold's own TLS (docs/TLS.md).
 * Its start page is a 'TEXT' resource; the bookmarks are a file in
 * ninefold/Preferences.
 */
#include "ninefold.h"
#include "core.c"
#include "fetch.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, TEXT_HOME = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_GO = 131, M_MARKS = 132, M_POPUP = 200 };
enum { I_ABOUT = 1 };
enum { I_OPEN_LOC = 1, I_OPEN_FILE = 2, I_SAVE = 4, I_CLOSE = 6, I_QUIT = 8 };
enum { I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_CLEAR = 6, I_ALL = 7, I_FIND = 9, I_AGAIN = 10 };
enum { I_BACK = 1, I_FORWARD = 2, I_RELOAD = 4, I_STOP = 5, I_HOME = 7, I_PICTURES = 9 };
enum { I_ADD = 1, I_SHOW = 2, I_FIRST = 4 };

#define HOME_URL "about:home"
#define MARKS_URL "about:bookmarks"
#define SEARCH_URL "http://frogfind.com/?q="   /* what words in the address bar search with */

enum { TB_H = 36, ST_H = 16, SB_W = 16, LINE_STEP = 24 };
enum { B_BACK, B_FORWARD, B_RELOAD, B_HOME, NBUTTONS };

static WindowPtr win;
static ControlHandle vbar;
static bool quitting;

/* the page */
static struct bw_doc doc;
static char pool[1 << 20];
static struct bw_run runs[32000];
#define BODY_MAX (2 << 20)
static char body[BODY_MAX + 1];         /* the page's bytes (for laying out again) */
static size_t body_n;
static bool body_plain;
static enum bw_charset body_cs;
static char page_url[BW_URL_MAX];       /* the page shown */
static int32_t scroll;                  /* pixels from the page's top */
static int scale = 1;                   /* scroll bar units: pixels per value */

/* typing */
static char address[BW_URL_MAX];        /* the address bar, Mac Roman */
static bool addr_focus, addr_all;       /* typing goes there; all selected (typing replaces it) */
static int field = -1;                  /* the form field typing goes to, -1: none */
static bool finding;                    /* ... or to the words to find, in the status bar */
static char find_text[60];
static struct bw_place sel_a, sel_b;    /* the text selected, from where to where */
static bool has_sel;
static char status_msg[200];
static int hover = -1;                  /* the link under the pointer */

/* history */
#define HIST 32
static struct { char url[BW_URL_MAX]; int32_t scroll; } hist[HIST];
static int hist_n, hist_pos = -1;

/* local files: the folder of the last file opened (links to files beside it work) */
static int16_t file_vref;
static int32_t file_dir;

/* loading */
static struct fetch page_f;
static struct { bool push; int32_t want_scroll; } ld;   /* want_scroll: from the history; -1: the top or the fragment */
static char recv_buf[BODY_MAX + 1];
static size_t recv_n;
static bool loading(void) { return F_BUSY(&page_f); }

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
static struct pic_job { struct fetch f; int pic; Ptr buf; int32_t n, cap; } jobs[3];
static bool pics_new;                   /* one has come whose size the page didn't know */
static uint32_t pics_laid;              /* when the page was last laid out for that */

/* a file being saved */
static struct { struct fetch f; FSSpec spec; int16_t ref; bool bad; uint32_t shown; } sv;

/* bookmarks */
#define MAX_MARKS 60
static struct { char title[48], url[400]; } marks[MAX_MARKS];
static int nmarks;

/* the page as it goes on the screen */
static struct { GWorldPtr gw; int w, h; } view;

static void go(const char *url, bool push, const char *post, int32_t want_scroll);
static void show_html(const char *html, const char *url, bool push);

/* ---- fonts: the core's styles as QuickDraw's ---- */
static const int16_t families[4] = { kFontSans, 2 /* Ninefold Book */, kFontMono, 21 /* Ninefold Grotesque */ };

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

static Rect content_rect(void)
{
    Rect p = port_rect();
    Rect c = { (int16_t)(p.top + TB_H + 1), p.left, (int16_t)(p.bottom - ST_H), (int16_t)(p.right - SB_W + 1) };
    return c;
}

static Rect button_rect(int i)
{
    static const int16_t x[NBUTTONS] = { 8, 64, 128, 190 }, w[NBUTTONS] = { 50, 58, 56, 50 };
    Rect r = { 7, x[i], 29, (int16_t)(x[i] + w[i]) };
    return r;
}

static Rect address_rect(void)
{
    Rect p = port_rect();
    Rect r = { 7, 250, 29, (int16_t)(p.right - 10) };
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

static bool can_back(void) { return hist_pos > 0; }
static bool can_forward(void) { return hist_pos >= 0 && hist_pos < hist_n - 1; }

static void draw_button(int i, bool pressed)
{
    static const char *const labels[NBUTTONS] = { "Back", "Forward", "Reload", "Home" };
    Rect r = button_rect(i);
    bool on = i == B_BACK ? can_back() : i == B_FORWARD ? can_forward() : true;
    const char *label = i == B_RELOAD && loading() ? "Stop" : labels[i];
    grey(pressed ? 0x9999 : 0xf4f4);
    PaintRoundRect(&r, 8, 8);
    grey(on ? 0x2222 : 0x9999);
    FrameRoundRect(&r, 8, 8);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(0);
    int w = TextWidth(label, 0, (int16_t)strlen(label));
    text_at((r.left + r.right - w) / 2, r.top + 15, label);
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
    bool lock = !addr_focus && bw_starts(address, strlen(address), "https:") && !strcmp(address, page_url);
    if (lock) {                                 /* it came over a secure connection */
        Rect top = { (int16_t)(r.top + 4), (int16_t)(r.left + 7), (int16_t)(r.top + 14), (int16_t)(r.left + 14) };
        Rect low = { (int16_t)(r.top + 10), (int16_t)(r.left + 5), (int16_t)(r.bottom - 5), (int16_t)(r.left + 16) };
        colour(0x707070);
        FrameRoundRect(&top, 6, 6);
        colour(0xd8a020);
        PaintRect(&low);
        colour(0x705010);
        FrameRect(&low);
    }
    int left = lock ? 16 : 3;
    int x = r.left + left + 3, w = TextWidth(address, 0, (int16_t)strlen(address));
    Rect clip = { (int16_t)(r.top + 2), (int16_t)(r.left + left), (int16_t)(r.bottom - 2), (int16_t)(r.right - 3) };
    ClipRect(&clip);
    if (addr_focus && x + w > r.right - 10)
        x = r.right - 10 - w;               /* keep the end in view while typing */
    if (addr_focus && addr_all && address[0]) {
        RGBColor hl = { 0xc000, 0xd000, 0xffff };
        RGBForeColor(&hl);
        Rect s = { (int16_t)(r.top + 4), (int16_t)(x - 1), (int16_t)(r.bottom - 4), (int16_t)(x + w + 1) };
        PaintRect(&s);
    }
    grey(0);
    text_at(x, r.top + 15, address);
    if (addr_focus && !addr_all) {
        MoveTo((int16_t)(x + w + 1), (int16_t)(r.top + 4));
        LineTo((int16_t)(x + w + 1), (int16_t)(r.bottom - 5));
    }
    Rect big = { -32000, -32000, 32000, 32000 };
    ClipRect(&big);
}

static void draw_toolbar(void)
{
    Rect p = port_rect();
    Rect tb = { p.top, p.left, (int16_t)(p.top + TB_H), p.right };
    grey(0xdddd);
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
        x += TextWidth(find_text, 0, (int16_t)strlen(find_text)) + 1;
        MoveTo((int16_t)x, (int16_t)(st.top + 2));
        LineTo((int16_t)x, (int16_t)(st.top + 12));
        x = x + 20 > st.left + 260 ? x + 20 : st.left + 260;
        grey(0x6666);
        draw_text_clipped(x, st.top + 11, status_msg[0] ? status_msg : "Return finds the next one; Escape when you are done.", st.right - x - 6);
        grey(0);
        draw_grow();
        return;
    }
    if (hover >= 0 && hover < doc.nlinks && !loading()) {
        bw_url_resolve(doc.base[0] ? doc.base : page_url, doc.pool + doc.links[hover], t, sizeof t);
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

static void draw_field(const struct bw_run *r, int ox, int oy)
{
    Rect b = { (int16_t)(oy + r->y), (int16_t)(ox + r->x), (int16_t)(oy + r->y + r->h),
               (int16_t)(ox + r->x + r->w) };
    const struct bw_input *in = r->input >= 0 ? &doc.inputs[r->input] : NULL;
    use_style(r->style);
    if (r->kind == BW_FIELD) {
        RGBColor white = { 0xffff, 0xffff, 0xffff };
        RGBForeColor(&white);
        PaintRect(&b);
        grey(r->input == field ? 0 : 0x6666);
        FrameRect(&b);
        grey(0);
        if (in) {
            char shown[BW_VALUE_MAX];
            int n = (int)strlen(in->value);
            for (int i = 0; i < n; i++)
                shown[i] = in->type == BW_IN_PASSWORD ? (char)0xa5 : in->value[i];
            shown[n] = 0;
            Rect clip = b;
            clip.left += 2;
            clip.right -= 2;
            ClipRect(&clip);
            Rect cc = { 0, 0, (int16_t)view.h, (int16_t)view.w };
            int w = TextWidth(shown, 0, (int16_t)n), x = b.left + 4;
            if (r->input == field && x + w > b.right - 6)
                x = b.right - 6 - w;
            text_at(x, b.bottom - 5, shown);
            if (r->input == field) {
                MoveTo((int16_t)(x + w + 1), (int16_t)(b.top + 3));
                LineTo((int16_t)(x + w + 1), (int16_t)(b.bottom - 4));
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
        grey(0xeeee);
        PaintRoundRect(&b, 8, 8);
        grey(0x2222);
        FrameRoundRect(&b, 8, 8);
        int w = TextWidth(doc.pool + r->text, 0, (int16_t)r->len);
        MoveTo((int16_t)((b.left + b.right - w) / 2), (int16_t)(b.bottom - 6));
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

static void view_pixels(uint32_t **px)
{
    *px = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(view.gw))), (uint32_t)(view.w * view.h * 4));
}

/* A picture, or the place kept for one. */
static void draw_picture(const struct bw_run *r, int ox, int oy)
{
    int x0 = MAX(ox + (int)r->x, 0), y0 = MAX(oy + (int)r->y, 0);
    int x1 = MIN(ox + (int)(r->x + r->w), view.w), y1 = MIN(oy + (int)(r->y + r->h), view.h);
    if (x0 >= x1 || y0 >= y1)
        return;
    struct pic *p = r->image >= 0 && pic_of[r->image] >= 0 ? &pics[pic_of[r->image]] : NULL;
    if (p && p->state == P_HERE) {
        uint32_t *px;
        view_pixels(&px);
        if (!NFShowPicture(p->ref, p->frame, r->w, r->h, x0 - ox - r->x, y0 - oy - r->y, x1 - x0, y1 - y0, px + y0 * view.w + x0, view.w))
            return;
    }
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

/* What is selected, behind a run of text. */
static void draw_selected(int i, int ox, int oy)
{
    const struct bw_run *r = &doc.runs[i];
    if (!has_sel || i < sel_a.run || i > sel_b.run)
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
    colour(0xb4d0ff);
    PaintRect(&b);
}

/* Paints the page off the screen. */
static void paint_page(void)
{
    SetPort(view.gw);
    Rect all = { 0, 0, (int16_t)view.h, (int16_t)view.w };
    ClipRect(&all);
    colour(doc.bg);
    PaintRect(&all);
    int ox = 0, oy = -(int)scroll;
    int32_t top = scroll - 40, bottom = scroll + view.h + 40;
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->y > bottom || r->y + r->h < top)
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
            int32_t y0 = MAX(oy + r->y, -10), y1 = MIN(oy + r->y + r->h, view.h + 10);
            Rect b = { (int16_t)y0, (int16_t)(ox + r->x), (int16_t)y1, (int16_t)(ox + r->x + r->w) };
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
    draw_page();
    draw_status();
    DrawControls(win);
}

static void redraw_page(void)
{
    draw_page();
}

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
    MoveControl(vbar, (int16_t)(p.right - SB_W + 1), (int16_t)(p.top + TB_H));
    SizeControl(vbar, SB_W, (int16_t)(p.bottom - p.top - TB_H - ST_H + 2));
}

/* ---- pictures ---- */
static void resolve(const char *ref, char *out, int cap) { bw_url_resolve(doc.base[0] ? doc.base : page_url, ref, out, cap); }

/* The address a picture is fetched from: a secure page's pictures come
 * securely too. */
static void picture_url(const char *src, char *out, int cap)
{
    static char t[BW_URL_MAX];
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

/* ---- the page ---- */
static void lay_out(void)
{
    need_view();
    has_sel = false;
    /* keep what was typed into the fields */
    static struct bw_input keep[BW_MAX_INPUTS];
    int nkeep = doc.ninputs;
    memcpy(keep, doc.inputs, sizeof keep);
    SetPort(win);
    Rect c = content_rect();
    doc.pool = pool;
    doc.pool_cap = sizeof pool;
    doc.runs = runs;
    doc.runs_cap = (int)(sizeof runs / sizeof runs[0]);
    doc.measure = measure;
    doc.metrics = metrics;
    doc.picture = show_pics ? picture_size : NULL;
    bw_layout(&doc, body, body_n, body_cs, body_plain, c.right - c.left);
    if (doc.ninputs == nkeep)
        for (int i = 0; i < nkeep; i++)
            if (doc.inputs[i].type == keep[i].type && doc.inputs[i].noptions == keep[i].noptions) {
                memcpy(doc.inputs[i].value, keep[i].value, sizeof keep[i].value);
                doc.inputs[i].checked = keep[i].checked;
                doc.inputs[i].chosen = keep[i].chosen;
            }
    list_pics();
    TextFont(kFontSans);
    TextSize(12);
    TextFace(0);
}

/* Laying the same page out again, for another width or because pictures
 * have come: what was at the top of the window stays there. */
static void lay_out_again(void)
{
    static char words[400];
    int len = -1, nth = 0;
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
}

static void set_title(void)
{
    uint8_t t[256];
    char s[160];
    if (doc.title[0])
        ksnprintf(s, sizeof s, "%s", doc.title);
    else {
        struct bw_url u;
        if (bw_url_parse(page_url, &u) && u.host[0])
            ksnprintf(s, sizeof s, "%s", u.host);
        else
            ksnprintf(s, sizeof s, "Web Browser");
    }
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
            pics[jobs[i].pic].state = P_WANTED;
        }
        free_buf(&jobs[i]);
    }
}

/* The page in body[] is ready: lay it out and show it. */
static void page_ready(const char *url, bool push, int32_t want_scroll)
{
    stop_pics();
    page_no++;
    pics_new = false;
    ksnprintf(page_url, sizeof page_url, "%s", url);
    ksnprintf(address, sizeof address, "%s", url);
    addr_focus = false;
    field = -1;
    hover = -1;
    doc.ninputs = 0;
    lay_out();
    if (push) {
        if (hist_pos >= 0 && hist_pos < HIST)
            hist[hist_pos].scroll = scroll;
        if (hist_pos >= HIST - 1) {
            memmove(&hist[0], &hist[1], sizeof hist[0] * (HIST - 1));
            hist_pos--;
        }
        hist_pos++;
        hist_n = hist_pos + 1;
    }
    if (hist_pos >= 0)
        ksnprintf(hist[hist_pos].url, sizeof hist[0].url, "%s", url);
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
    SetPort(win);
    draw_all();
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

static void start_save(const char *url, const char *given)
{
    if (F_BUSY(&sv.f)) {
        SysBeep(1);
        set_status("One file at a time: another is still being saved.");
        return;
    }
    if (!bw_starts(url, strlen(url), "http")) {
        SysBeep(1);
        set_status("That isn't on the Web, so there is nothing to fetch.");
        return;
    }
    uint8_t name[64], ask[40];
    StandardFileReply reply;
    name_of(url, given, name);
    StandardPutFile(nf_pstr(ask, "Save this file as:"), name, &reply);
    if (!reply.sfGood)
        return;
    sv.spec = reply.sfFile;
    sv.ref = 0;
    sv.bad = false;
    sv.f.headed = save_headed;
    sv.f.take = save_take;
    set_status("Asking for the file\xc9");
    fetch_begin(&sv.f, url, NULL, "*/*");
}

static void step_save(void)
{
    if (!F_BUSY(&sv.f))
        return;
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
            set_status("Saved \"%s\" (%u KB).", name, (unsigned)((sv.f.got + 1023) / 1024));
            return;
        }
        FSpDelete(&sv.spec);                    /* a part of a file is no use to anyone */
        SysBeep(1);
        set_status(sv.bad ? "\"%s\" wasn't saved: the disk is full, or can't be written." : "\"%s\" wasn't saved: the connection ended too soon.", name);
    } else if (sv.f.state == F_FAILED) {
        SysBeep(1);
        set_status("Nothing was saved: %s. %s", sv.f.title, sv.f.why);
    }
}

/* ---- the page's pictures, up to three at a time ---- */
static bool pic_headed(struct fetch *f)
{
    struct pic_job *j = f->owner;
    int32_t want = f->h.chunked || f->h.length <= 0 ? 128 * 1024 : (int32_t)MIN(f->h.length, PIC_FILE_MAX + 1);
    if (f->h.status >= 400 || want > PIC_FILE_MAX || !(j->buf = NewPtr(want)))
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
        Ptr more = cap > PIC_FILE_MAX ? 0 : NewPtr(cap);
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
        if (r->kind == BW_IMAGE && r->image >= 0 && pic_of[r->image] == pic && r->y < scroll + view.h && r->y + r->h > scroll) {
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
    SetPort(view.gw);
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->kind != BW_IMAGE || r->image < 0 || pic_of[r->image] != pic || r->y >= scroll + view.h || r->y + r->h <= scroll)
            continue;
        SetPort(view.gw);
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

static void step_pics(void)
{
    if (loading() || !show_pics)
        return;
    int busy = 0, left = 0, next = -1;
    for (int k = 0; k < doc.nimages; k++)
        if (pic_of[k] >= 0 && pics[pic_of[k]].state == P_WANTED) {
            left++;
            if (next < 0)
                next = pic_of[k];
        }
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++) {
        struct pic_job *j = &jobs[i];
        if (!F_BUSY(&j->f)) {
            if (next < 0)
                continue;
            struct pic *p = &pics[next];
            struct bw_url u;
            NFPictureInfo info;
            if (bw_url_parse(p->url, &u) && bw_eq(u.scheme, "file")) {
                FSSpec spec;
                int32_t ref = file_spec(u.path, &spec) ? NFOpenPicture(&spec, &info) : 0;
                while (ref == memFullErr && drop_oldest())
                    ref = NFOpenPicture(&spec, &info);
                pic_came(next, ref, &info);
                break;                          /* one each time round */
            }
            j->pic = next;
            j->f.owner = j;
            j->f.headed = pic_headed;
            j->f.take = pic_take;
            p->state = P_COMING;
            fetch_begin(&j->f, p->url, NULL, "image/png, image/jpeg, image/gif, image/bmp");
            next = -1;                          /* the next one next time */
        }
        if (F_BUSY(&j->f)) {
            fetch_step(&j->f);
            busy++;
        }
        if (!F_BUSY(&j->f)) {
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
            busy--;
            left = MAX(left, 1);
        }
    }
    uint32_t now = TickCount();
    if (pics_new && (now - pics_laid > 45 || (!busy && next < 0)) && !StillDown()) {
        pics_new = false;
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

/* Called every time round the event loop while loading. */
static void step_load(void)
{
    int was = page_f.state;
    static uint32_t shown;
    fetch_step(&page_f);
    if (F_BUSY(&page_f)) {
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
            ksnprintf(address, sizeof address, "%s", page_url);
        set_status("That is a file, not a page.");
        SetPort(win);
        draw_toolbar();
        if (page_f.is_post)
            set_status("The server answered with a file of type %s, which can't be shown.", page_f.h.ctype);
        else
            start_save(save_url, save_name);
        return;
    }
    memcpy(body, recv_buf, recv_n);
    body_n = recv_n;
    body_plain = !is_html(&page_f.h);
    body_cs = bw_guess_charset(body, body_n, page_f.h.charset);
    status_msg[0] = 0;
    if (page_f.h.status >= 400)
        ksnprintf(status_msg, sizeof status_msg, "The server answered %d.", page_f.h.status);
    page_ready(page_f.url, ld.push, ld.want_scroll);
    if (recv_n >= BODY_MAX)
        set_status("The page is bigger than 2 MB: only its beginning is shown.");
    else if (page_f.cut)
        set_status("The connection ended early: this may not be all of the page.");
}

/* ---- bookmarks ---- */
static OSErr prefs_spec(FSSpec *spec)
{
    OSErr e = NFPathToSpec("/boot/ninefold/Preferences/Web Browser", spec);
    return e == fnfErr ? noErr : e;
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

static char prefs[MAX_MARKS * 460 + 100];

/* One line each: "pictures 1", then a title, a tab and an address. */
static void load_prefs(void)
{
    FSSpec spec;
    int16_t ref;
    int32_t n = (int32_t)sizeof prefs - 1;
    if (prefs_spec(&spec) || FSpOpenDF(&spec, fsRdPerm, &ref)) {
        add_mark("FrogFind, a search engine", "http://frogfind.com/");
        add_mark("68k.news", "http://68k.news/");
        add_mark("The first web site", "http://info.cern.ch/");
        marks_menu();
        return;
    }
    if (FSRead(ref, &n, prefs) && n < 0)
        n = 0;
    FSClose(ref);
    prefs[MAX(n, 0)] = 0;
    show_pics = !bw_starts(prefs, strlen(prefs), "pictures 0");
    for (char *p = prefs; *p;) {
        char *tab = NULL, *e = p;
        for (; *e && *e != '\r' && *e != '\n'; e++)
            if (*e == '\t' && !tab)
                tab = e;
        char end = *e;
        *e = 0;
        if (tab) {
            *tab = 0;
            add_mark(p, tab + 1);
        }
        p = end ? e + 1 : e;
    }
    marks_menu();
}

static void save_prefs(void)
{
    FSSpec spec;
    int16_t ref;
    int n = ksnprintf(prefs, sizeof prefs, "pictures %d\r", show_pics);
    for (int i = 0; i < nmarks; i++)
        n += ksnprintf(prefs + n, sizeof prefs - (size_t)n, "%s\t%s\r", marks[i].title, marks[i].url);
    int32_t len = n;
    OSErr e = prefs_spec(&spec);
    if (!e)
        e = FSpCreate(&spec, FOUR_CC('N', 'f', 'W', 'b'), FOUR_CC('p', 'r', 'e', 'f'), smSystemScript);
    if ((e && e != dupFNErr) || FSpOpenDF(&spec, fsRdWrPerm, &ref)) {
        set_status("The bookmarks couldn't be saved.");
        return;
    }
    e = FSWrite(ref, &len, prefs);
    if (!e)
        SetEOF(ref, len);
    FSClose(ref);
}

static void show_marks(const char *url, bool push)
{
    static char h[MAX_MARKS * 1400 + 600], a[900], b[200];
    int n = ksnprintf(h, sizeof h, "<title>Bookmarks</title><h1>Bookmarks</h1>");
    if (!nmarks)
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<p>There are none yet. <b>Add Bookmark</b> in the Bookmarks menu keeps the page you are reading.</p>");
    n += ksnprintf(h + n, sizeof h - (size_t)n, "<table width=\"100%%\" cellpadding=4>");
    for (int i = 0; i < nmarks && n + 1400 < (int)sizeof h; i++) {
        html_text(a, sizeof a, marks[i].url);
        html_text(b, sizeof b, marks[i].title);
        n += ksnprintf(h + n, sizeof h - (size_t)n, "<tr%s><td><a href=\"%s\">%s</a><br><small><font color=\"#707070\">%s</font></small><td align=right width=70>"
                       "<small><a href=\"about:forget?%d\">Remove</a></small>", i & 1 ? "" : " bgcolor=\"#f0f4fa\"", a, b, a, i);
    }
    ksnprintf(h + n, sizeof h - (size_t)n, "</table>");
    show_html(h, url, push);
}

static void mark_page(void)
{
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
    static const char *const ends[] = { ".png", ".jpg", ".jpeg", ".gif", ".bmp" };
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
    if (loading())
        stop_loading(NULL);
    finding = false;
    struct bw_url u;
    char url[BW_URL_MAX];
    if (!bw_url_parse(typed, &u)) {
        /* words: a search */
        char q[BW_URL_MAX] = "", w[BW_URL_MAX];
        to_utf8(typed, w, sizeof w);
        bw_url_encode(q, sizeof q, w);
        ksnprintf(url, sizeof url, "%s%s", SEARCH_URL, q);
        if (!bw_url_parse(url, &u))
            return;
    }
    bw_url_format(&u, url, sizeof url);
    if (bw_eq(u.scheme, "about")) {
        if (bw_eq(u.path, "home")) {
            Handle hdl = GetResource(FOUR_CC('T', 'E', 'X', 'T'), TEXT_HOME);
            if (hdl) {
                Size n = GetHandleSize(hdl);
                if (n > BODY_MAX)
                    n = BODY_MAX;
                memcpy(body, G(deref(hdl)), (size_t)n);
                body_n = (size_t)n;
                body_plain = false;
                body_cs = BW_MACROMAN;
                status_msg[0] = 0;
                page_ready(url, push, want_scroll);
                return;
            }
        }
        if (bw_eq(u.path, "bookmarks")) {
            show_marks(url, push);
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
    ld.push = push;
    ld.want_scroll = want_scroll;
    ksnprintf(address, sizeof address, "%s", url);
    addr_focus = false;
    page_f.headed = page_headed;
    page_f.take = page_take;
    fetch_begin(&page_f, url, post, "text/html, text/plain, image/png, image/jpeg, image/gif, */*;q=0.5");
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
        bw_url_encode(q, sizeof q, v);
    }
    const char *base = doc.base[0] ? doc.base : page_url;
    char action[BW_URL_MAX];
    bw_url_resolve(base, doc.pool + doc.forms[form].action, action, sizeof action);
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
        set_status("That is too much for this form to send.");
        SysBeep(1);
        return;
    }
    go(url, true, NULL, -1);
}

static void back(void)
{
    if (!can_back())
        return;
    hist[hist_pos].scroll = scroll;
    hist_pos--;
    go(hist[hist_pos].url, false, NULL, hist[hist_pos].scroll);
}

static void forward(void)
{
    if (!can_forward())
        return;
    hist[hist_pos].scroll = scroll;
    hist_pos++;
    go(hist[hist_pos].url, false, NULL, hist[hist_pos].scroll);
}

static void reload(void)
{
    if (loading()) {
        stop_loading("Stopped.");
        return;
    }
    if (page_url[0]) {
        stop_pics();
        for (int k = 0; k < doc.nimages; k++)   /* its pictures too */
            if (pic_of[k] >= 0)
                drop_pic(pic_of[k]);
        doc.nimages = 0;
        go(page_url, false, NULL, scroll);
    }
}

static void open_location(void)
{
    addr_focus = true;
    addr_all = true;
    field = -1;
    finding = false;
    SetPort(win);
    draw_toolbar();
    redraw_page();
    draw_status();
}

/* The page's HTML (or text) as a file. */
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

static void find_next(void)
{
    struct bw_place from = { 0, 0 }, a, b;
    if (!find_text[0])
        return;
    if (has_sel)
        from = sel_b;
    bool round = false, ok = bw_find(&doc, find_text, from, &a, &b);
    if (!ok && has_sel) {
        from = (struct bw_place){ 0, 0 };
        round = ok = bw_find(&doc, find_text, from, &a, &b);
    }
    if (!ok) {
        SysBeep(1);
        has_sel = false;
        redraw_page();
        set_status("\"%s\" isn't on this page.", find_text);
        return;
    }
    select_range(a, b);
    int32_t y = doc.runs[a.run].y;
    if (y < scroll + 30 || y > scroll + view_h() - 20) {
        scroll = MAX(MIN(y - view_h() / 3, max_scroll()), 0);
        sync_bar();
    }
    redraw_page();
    set_status(round ? "Back at the first one." : "Found.");
}

static void start_find(void)
{
    finding = true;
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

static void edit_command(int item)
{
    static char text[32768];
    int cap = 0;
    char *t = typing(&cap);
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
        put_clip(t, (int)strlen(t));
    }
    if ((item == I_CUT || item == I_CLEAR) && t && !(secret && item == I_CUT)) {
        t[0] = 0;
        show_typing();
    }
    if (item == I_PASTE && t) {
        uint32_t off;
        Handle h = NewHandle(0);
        int32_t n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
        const char *p = n > 0 ? (const char *)Gn(deref(h), (uint32_t)n) : NULL;
        for (int32_t i = 0; i < n && i < cap; i++)
            edit_text(t, cap, (uint8_t)p[i] < ' ' ? ' ' : p[i], addr_focus ? &addr_all : NULL);
        if (addr_focus)                         /* an address has no space at its end */
            for (int k = (int)strlen(t); k && t[k - 1] == ' '; k--)
                t[k - 1] = 0;
        if (h)
            DisposeHandle(h);
        show_typing();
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
    CheckItem(GetMenuHandle(M_GO), I_PICTURES, show_pics);
    MenuHandle g = GetMenuHandle(M_GO);
    if (can_back())
        EnableItem(g, I_BACK);
    else
        DisableItem(g, I_BACK);
    if (can_forward())
        EnableItem(g, I_FORWARD);
    else
        DisableItem(g, I_FORWARD);
    if (loading() || F_BUSY(&sv.f))
        EnableItem(g, I_STOP);
    else
        DisableItem(g, I_STOP);
}

static void stop(void)
{
    if (loading()) {
        stop_loading("Stopped.");
    } else if (F_BUSY(&sv.f)) {
        fetch_stop(&sv.f);
        if (sv.ref) {
            FSClose(sv.ref);
            FSpDelete(&sv.spec);
            sv.ref = 0;
        }
        set_status("Stopped: the file wasn't saved.");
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
        if (item == I_OPEN_LOC)
            open_location();
        else if (item == I_OPEN_FILE)
            open_file();
        else if (item == I_SAVE)
            save_page();
        else if (item == I_CLOSE || item == I_QUIT)
            quitting = true;
        break;
    case M_EDIT:
        if (item == I_FIND)
            start_find();
        else if (item == I_AGAIN)
            find_next();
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
            if (!loading())
                reload();
        } else if (item == I_STOP) {
            stop();
        } else if (item == I_PICTURES) {
            show_pics = !show_pics;
            save_prefs();
            if (!show_pics)
                stop_pics();
            lay_out_again();
            redraw_page();
            DrawControls(win);
        }
        else if (item == I_HOME)
            go(HOME_URL, true, NULL, -1);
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

static void follow(const char *href)
{
    static char url[BW_URL_MAX];
    int n = 0;
    if (href[0] == '#') {                       /* on this page */
        int32_t y = bw_anchor_y(&doc, href + 1);
        if (y >= 0)
            scroll_to(y);
        return;
    }
    if (bw_starts(href, strlen(href), "about:forget?")) {
        if (strcmp(page_url, MARKS_URL))        /* only our own page may ask for that */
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
    enum { NOTHING, OPEN, COPY, SAVE, P_OPEN, P_COPY, P_SAVE, BACK, FORWARD, RELOAD, MARK, COPY_TEXT };
    static char link[BW_URL_MAX], pic[BW_URL_MAX];
    int8_t does[12];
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
    }
#undef ITEM
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, 0) & 0xffff);
    DisposeMenu(m);
    SetPort(win);
    switch (k >= 1 && k <= n ? does[k - 1] : NOTHING) {
    case OPEN: follow(doc.pool + doc.links[r->link]); break;
    case COPY: put_clip(link, (int)strlen(link)); break;
    case SAVE: start_save(link, ""); break;
    case P_OPEN: go(pic, true, NULL, -1); break;
    case P_COPY: put_clip(pic, (int)strlen(pic)); break;
    case P_SAVE: start_save(pic, ""); break;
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

static void click_page(Point p, int16_t mods)
{
    static uint32_t last_when;
    static Point last_at;
    Rect c = content_rect();
    int hit = bw_hit(&doc, p.h - c.left, p.v - c.top + scroll);
    bool twice = TickCount() - last_when < GetDblTime() && ABS(p.h - last_at.h) < 4 && ABS(p.v - last_at.v) < 4;
    last_when = TickCount();
    last_at = p;
    if (mods & controlKey) {
        pop_context(p, hit);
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
            follow(doc.pool + doc.links[link]);
        }
        return;
    }
    if (twice && r && r->kind == BW_TEXT) {     /* a word */
        struct bw_place a = mouse_place(p), b = a;
        const char *t = doc.pool + doc.runs[a.run].text;
        while (a.off > 0 && in_word(t[a.off - 1]))
            a.off--;
        while (b.off < doc.runs[b.run].len && in_word(t[b.off]))
            b.off++;
        select_range(a, b);
        redraw_page();
        return;
    }
    drag_select(p, false);
}

static void grow(Point where)
{
    Rect limits = { 200, 420, 760, 1020 };
    int32_t sz = GrowWindow(win, where, &limits);
    if (!sz)
        return;
    SizeWindow(win, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
    SetPort(win);
    place_bar();
    lay_out_again();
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
        Rect limit = { 24, 4, 764, 1020 };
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
                else
                    go(HOME_URL, true, NULL, -1);
                return;
            }
        }
        Rect a = address_rect();
        if (PtInRect(p, &a)) {
            if (!addr_focus) {
                addr_focus = true;
                addr_all = true;
            } else {
                addr_all = false;
            }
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
    size_t n = strlen(s);
    if (all && *all && (ch == 8 || ch == 127 || (uint8_t)ch >= ' ')) {
        s[0] = 0;
        n = 0;
        *all = false;
        if (ch == 8 || ch == 127)
            return true;
    }
    if (ch == 8) {
        if (n)
            s[n - 1] = 0;
    } else if ((uint8_t)ch >= ' ' && ch != 127 && (int)n + 1 < cap) {
        s[n] = ch;
        s[n + 1] = 0;
    } else {
        return false;
    }
    return true;
}

static void key(char ch, int16_t code)
{
    (void)code;
    if (addr_focus) {
        if (ch == '\r' || ch == 3) {
            addr_focus = false;
            char typed[BW_URL_MAX];
            ksnprintf(typed, sizeof typed, "%s", address);
            go(typed, true, NULL, -1);
            draw_toolbar();
        } else if (ch == 27) {                  /* Escape: back to the page's address */
            ksnprintf(address, sizeof address, "%s", page_url);
            addr_focus = false;
            draw_toolbar();
        } else if (edit_text(address, sizeof address, ch, &addr_all)) {
            draw_address();
        }
        return;
    }
    if (finding) {
        if (ch == '\r' || ch == 3) {
            find_next();
        } else if (ch == 27 || ch == 9) {
            finding = false;
            set_status("%s", doc.title);
        } else if (edit_text(find_text, sizeof find_text, ch, NULL)) {
            status_msg[0] = 0;
            has_sel = false;
            draw_status();
        }
        return;
    }
    if (field >= 0 && field < doc.ninputs) {
        struct bw_input *in = &doc.inputs[field];
        if (ch == '\r' || ch == 3) {
            int f = in->form;
            field = -1;
            submit(f, -1);
        } else if (ch == 9) {                   /* the next field, if there is one */
            int i = field + 1;
            while (i < doc.ninputs && doc.inputs[i].type != BW_IN_TEXT && doc.inputs[i].type != BW_IN_PASSWORD)
                i++;
            field = i < doc.ninputs ? i : -1;
            redraw_page();
        } else if (ch == 27) {
            field = -1;
            redraw_page();
        } else if (edit_text(in->value, sizeof in->value, ch, NULL)) {
            redraw_page();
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
    }
    if (h != hover) {
        hover = h;
        draw_status();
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
        if (AEGetNthPtr(&docs, 1, typeFSS, &k, &t, &spec, (int32_t)sizeof spec, &got) == noErr)
            open_spec(&spec, true);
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
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SetPort(win);
    Rect sb = { 0, 0, 100, SB_W };
    uint8_t empty[1] = { 0 };
    vbar = NewControl(win, &sb, empty, true, 0, 0, 0, scrollBarProc, 0);
    place_bar();
    ShowWindow(win);
    SelectWindow(win);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    page_f.conn = sv.f.conn = -1;
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        jobs[i].f.conn = -1;
    load_prefs();
    go(HOME_URL, true, NULL, -1);

    while (!quitting) {
        EventRecord e;
        bool busy = loading() || F_BUSY(&sv.f), moving = step_frames();
        for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
            busy = busy || F_BUSY(&jobs[i].f);
        bool ev = WaitNextEvent(everyEvent, &e, busy ? 1 : moving ? 2 : 6, 0);
        if (loading())
            step_load();
        step_save();
        step_pics();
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
                do_command(MenuKey((int16_t)(e.message & charCodeMask)));
            } else {
                key((char)(e.message & charCodeMask), (int16_t)((e.message >> 8) & 0xff));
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
    stop_pics();
    stop();
    DisposeWindow(win);
    return 0;
}
