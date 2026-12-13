/*
 * Web Browser - a native Ninefold application (original code;
 * docs/BROWSER.md).
 *
 * A small web browser: it fetches pages over HTTP with the network calls
 * (Net..., docs/NETWORK.md), reads their HTML with its own core (core.c:
 * URLs, HTTP, HTML layout and a small CSS subset) and draws them with
 * QuickDraw in Ninefold's fonts. Links, back and forward, simple forms
 * (GET and POST), anchors, JPEG/BMP images and text files work. Embedded
 * images and scripts are not supported yet. Its start page is a
 * 'TEXT' resource.
 */
#include "ninefold.h"
#include "gfx/bmp.h"
#include "gfx/jpeg.h"
#include "core.c"

int browser_tls_start(const char *host);
int browser_tls_handshake(int conn);
int browser_tls_send(int conn, const void *data, int len);
int browser_tls_receive(int conn, void *data, int cap);
void browser_tls_close(void);

/* The image decoders use the kernel heap API. Back those calls with this
 * process's Toolbox heap and expose guest bytes as native pointers. */
void *kmalloc(size_t n) { Ptr p = NewPtr((Size)n); return p ? G(p) : NULL; }
void *kzalloc(size_t n) { Ptr p = NewPtrClear((Size)n); return p ? G(p) : NULL; }
void kfree(void *p) { if (p) DisposePtr(GA(p)); }

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, TEXT_HOME = 128 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_GO = 131 };
enum { I_ABOUT = 1 };
enum { I_OPEN_LOC = 1, I_OPEN_FILE = 2, I_CLOSE = 4, I_QUIT = 6 };
enum { I_BACK = 1, I_FORWARD = 2, I_RELOAD = 4, I_STOP = 5, I_HOME = 7,
       I_ADD_BOOKMARK = 9, I_BOOKMARKS = 10 };

#define HOME_URL "about:home"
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
static bool image_page;
static PixMapHandle image_pixmap;
static int image_width, image_height;

/* typing */
static char address[BW_URL_MAX];        /* the address bar, Mac Roman */
static bool addr_focus, addr_all;       /* typing goes there; all selected (typing replaces it) */
static int field = -1;                  /* the form field typing goes to, -1: none */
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
static enum { L_IDLE, L_DNS, L_CONNECT, L_TLS, L_SEND, L_RECV } ld_state;
static struct {
    struct bw_url u;
    char url[BW_URL_MAX];
    uint32_t ip;
    int conn;
    char req[BW_URL_MAX + 3072];
    int req_n, req_sent;
    uint32_t last_tick;
    int redirects;
    bool push;
    char post[2048];
    bool is_post;
    int32_t want_scroll;                /* from the history; -1: the top or the fragment */
} ld;
static char recv_buf[BODY_MAX + 1];
static size_t recv_n;

static void go(const char *url, bool push, const char *post, int32_t want_scroll);
static void show_html(const char *html, const char *url, bool push);
static void show_bookmarks(bool push);
static bool add_bookmark(void);
static void clear_image_page(void);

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

static void colour(int c)
{
    static const RGBColor cols[] = { { 0, 0, 0 }, { 0, 0, 0xcccc }, { 0x7000, 0x7000, 0x7000 },
                                     { 0xcccc, 0, 0 } };
    RGBForeColor(&cols[c]);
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
    const char *label = i == B_RELOAD && ld_state != L_IDLE ? "Stop" : labels[i];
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
    int x = r.left + 6, w = TextWidth(address, 0, (int16_t)strlen(address));
    Rect clip = { (int16_t)(r.top + 2), (int16_t)(r.left + 3), (int16_t)(r.bottom - 2), (int16_t)(r.right - 3) };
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
    if (hover >= 0 && hover < doc.nlinks && ld_state == L_IDLE) {
        bw_url_resolve(doc.base[0] ? doc.base : page_url, doc.pool + doc.links[hover], t, sizeof t);
        s = t;
    }
    draw_text_clipped(st.left + 6, st.top + 11, s, st.right - st.left - 12);
    grey(0);
    DrawGrowIcon(win);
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
            char shown[160];
            int n = (int)strlen(in->value);
            for (int i = 0; i < n; i++)
                shown[i] = in->type == BW_IN_PASSWORD ? (char)0xa5 : in->value[i];
            shown[n] = 0;
            Rect clip = b;
            clip.left += 2;
            clip.right -= 2;
            ClipRect(&clip);
            Rect cc = content_rect();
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

static void draw_page(void)
{
    Rect c = content_rect();
    ClipRect(&c);
    RGBColor white = { 0xffff, 0xffff, 0xffff };
    RGBForeColor(&white);
    PaintRect(&c);
    if (image_page && image_pixmap) {
        int vw = c.right - c.left, vh = c.bottom - c.top;
        int dw = image_width, dh = image_height;
        if (dw > vw || dh > vh) {
            if ((int64_t)vw * image_height <= (int64_t)vh * image_width) {
                dw = vw;
                dh = (int)((int64_t)image_height * vw / image_width);
            } else {
                dh = vh;
                dw = (int)((int64_t)image_width * vh / image_height);
            }
        }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        Rect src = { 0, 0, (int16_t)image_height, (int16_t)image_width };
        Rect dst = { (int16_t)(c.top + (vh - dh) / 2), (int16_t)(c.left + (vw - dw) / 2),
                     (int16_t)(c.top + (vh + dh) / 2), (int16_t)(c.left + (vw + dw) / 2) };
        CopyBits(deref(image_pixmap), win + gpPortBits, &src, &dst, srcCopy, 0);
        grey(0);
        TextFace(0);
        Rect big = { -32000, -32000, 32000, 32000 };
        ClipRect(&big);
        return;
    }
    int ox = c.left, oy = c.top - (int)scroll;
    int32_t top = scroll - 40, bottom = scroll + (c.bottom - c.top) + 40;
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->y < top)
            continue;
        if (r->y > bottom)
            break;
        switch (r->kind) {
        case BW_TEXT:
            use_style(r->style);
            colour(r->colour);
            MoveTo((int16_t)(ox + r->x), (int16_t)(oy + r->y));
            DrawText(doc.pool + r->text, 0, (int16_t)r->len);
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
            grey(0);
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
    Rect big = { -32000, -32000, 32000, 32000 };
    ClipRect(&big);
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

/* ---- the page ---- */
static void lay_out(void)
{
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
    bw_layout(&doc, body, body_n, body_cs, body_plain, c.right - c.left);
    if (doc.ninputs == nkeep)
        for (int i = 0; i < nkeep; i++)
            if (doc.inputs[i].type == keep[i].type)
                memcpy(doc.inputs[i].value, keep[i].value, sizeof keep[i].value), doc.inputs[i].checked =
                                                                                       keep[i].checked;
    TextFont(kFontSans);
    TextSize(12);
    TextFace(0);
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

/* The page in body[] is ready: lay it out and show it. */
static void page_ready(const char *url, bool push, int32_t want_scroll)
{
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
    else if (!status_msg[0] || ld_state == L_IDLE)
        ksnprintf(status_msg, sizeof status_msg, "%s", doc.title[0] ? doc.title : "Done");
    SetPort(win);
    draw_all();
}

/* An HTML page made here (the start page, errors). */
static void show_html(const char *html, const char *url, bool push)
{
    clear_image_page();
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

/* ---- bookmarks ---- */
// Kept as a small text file at the boot volume's root so bookmarks survive
// restarts without depending on a particular browser installation folder.
#define BOOKMARKS_MAX 32
#define BOOKMARK_DATA_CAP (BOOKMARKS_MAX * (BW_URL_MAX + 130))
#define BOOKMARK_HTML_CAP (BOOKMARKS_MAX * ((BW_URL_MAX + 128) * 5 + 64))
#define BOOKMARK_SIG 0x4e66426du
static struct { char url[BW_URL_MAX]; char title[128]; } bookmarks[BOOKMARKS_MAX];
static char bookmark_data[BOOKMARK_DATA_CAP];
static char bookmark_html[BOOKMARK_HTML_CAP];
static int bookmark_count;

static bool bookmarks_file(FSSpec *spec)
{
    static const uint8_t name[] = { 16, 'W','e','b',' ','B','o','o','k','m','a','r','k','s','.','n','f' };
    OSErr e = FSMakeFSSpec(0, 0, name, spec);
    if (e == fnfErr) {
        e = FSpCreate(spec, BOOKMARK_SIG, FOUR_CC('T','E','X','T'), smSystemScript);
        if (e != noErr && e != dupFNErr)
            return false;
        e = FSMakeFSSpec(0, 0, name, spec);
    }
    return e == noErr;
}

/* Lines are URL, tab, title, carriage return. Both fields are bounded. */
static int read_bookmarks(void)
{
    FSSpec spec;
    bookmark_count = 0;
    if (!bookmarks_file(&spec))
        return 0;
    int16_t ref;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr)
        return 0;
    int32_t len = 0;
    GetEOF(ref, &len);
    if (len > BOOKMARK_DATA_CAP)
        len = BOOKMARK_DATA_CAP;
    int32_t got = len;
    OSErr e = FSRead(ref, &got, bookmark_data);
    FSClose(ref);
    if (e != noErr && e != eofErr)
        return 0;
    size_t pos = 0, end = (size_t)(got > 0 ? got : 0);
    while (pos < end && bookmark_count < BOOKMARKS_MAX) {
        size_t start = pos, tab = end;
        while (pos < end && bookmark_data[pos] != '\r' && bookmark_data[pos] != '\n') {
            if (bookmark_data[pos] == '\t' && tab == end)
                tab = pos;
            pos++;
        }
        size_t stop = pos;
        while (pos < end && (bookmark_data[pos] == '\r' || bookmark_data[pos] == '\n'))
            pos++;
        if (tab == end || tab == start || tab + 1 >= stop)
            continue;
        size_t un = tab - start, tn = stop - tab - 1;
        if (un >= sizeof bookmarks[0].url) un = sizeof bookmarks[0].url - 1;
        if (tn >= sizeof bookmarks[0].title) tn = sizeof bookmarks[0].title - 1;
        memcpy(bookmarks[bookmark_count].url, bookmark_data + start, un);
        bookmarks[bookmark_count].url[un] = 0;
        memcpy(bookmarks[bookmark_count].title, bookmark_data + tab + 1, tn);
        bookmarks[bookmark_count].title[tn] = 0;
        bookmark_count++;
    }
    return bookmark_count;
}

static bool write_bookmarks(void)
{
    FSSpec spec;
    if (!bookmarks_file(&spec))
        return false;
    size_t n = 0;
    for (int i = 0; i < bookmark_count; i++) {
        size_t un = strlen(bookmarks[i].url), tn = strlen(bookmarks[i].title);
        if (n + un + tn + 2 >= sizeof bookmark_data)
            return false;
        memcpy(bookmark_data + n, bookmarks[i].url, un); n += un;
        bookmark_data[n++] = '\t';
        memcpy(bookmark_data + n, bookmarks[i].title, tn); n += tn;
        bookmark_data[n++] = '\r';
    }
    int16_t ref;
    OSErr e = FSpOpenDF(&spec, fsRdWrPerm, &ref);
    if (e != noErr)
        return false;
    int32_t count = (int32_t)n;
    e = FSWrite(ref, &count, bookmark_data);
    if (e == noErr)
        e = SetEOF(ref, (int32_t)n);
    OSErr ce = FSClose(ref);
    if (e == noErr)
        e = ce;
    return e == noErr;
}

static bool add_bookmark(void)
{
    struct bw_url u;
    if (!bw_url_parse(page_url, &u) ||
        (!bw_eq(u.scheme, "http") && !bw_eq(u.scheme, "https"))) {
        set_status("Only web pages can be bookmarked.");
        return false;
    }
    read_bookmarks();
    int at = -1;
    for (int i = 0; i < bookmark_count; i++)
        if (!strcmp(bookmarks[i].url, page_url)) { at = i; break; }
    if (at < 0) {
        if (bookmark_count == BOOKMARKS_MAX) {
            memmove(&bookmarks[0], &bookmarks[1], sizeof bookmarks[0] * (BOOKMARKS_MAX - 1));
            bookmark_count--;
        }
        at = bookmark_count++;
    }
    ksnprintf(bookmarks[at].url, sizeof bookmarks[at].url, "%s", page_url);
    ksnprintf(bookmarks[at].title, sizeof bookmarks[at].title, "%s", doc.title[0] ? doc.title : page_url);
    for (char *p = bookmarks[at].title; *p; p++)
        if (*p == '\t' || *p == '\r' || *p == '\n')
            *p = ' ';
    if (!write_bookmarks()) {
        set_status("Couldn't save bookmarks to the boot volume.");
        return false;
    }
    set_status("Bookmark saved.");
    return true;
}

static void html_append(char *out, size_t cap, size_t *n, const char *s)
{
    while (*s && *n + 1 < cap)
        out[(*n)++] = *s++;
    out[*n] = 0;
}

static void html_escape_append(char *out, size_t cap, size_t *n, const char *s)
{
    for (; *s && *n + 1 < cap; s++) {
        const char *rep = NULL;
        switch (*s) {
        case '&': rep = "&amp;"; break;
        case '<': rep = "&lt;"; break;
        case '>': rep = "&gt;"; break;
        case '"': rep = "&quot;"; break;
        default: out[(*n)++] = *s; out[*n] = 0; continue;
        }
        html_append(out, cap, n, rep);
    }
}

static void show_bookmarks(bool push)
{
    read_bookmarks();
    size_t n = 0;
    bookmark_html[0] = 0;
    html_append(bookmark_html, sizeof bookmark_html, &n,
                "<title>Bookmarks</title><h1>Bookmarks</h1>");
    if (!bookmark_count) {
        html_append(bookmark_html, sizeof bookmark_html, &n,
                    "<p>No bookmarks yet. Open a web page and choose Go &gt; Bookmark This Page.</p>");
    } else {
        html_append(bookmark_html, sizeof bookmark_html, &n, "<ul>");
        for (int i = 0; i < bookmark_count; i++) {
            html_append(bookmark_html, sizeof bookmark_html, &n, "<li><a href=\"");
            html_escape_append(bookmark_html, sizeof bookmark_html, &n, bookmarks[i].url);
            html_append(bookmark_html, sizeof bookmark_html, &n, "\">");
            html_escape_append(bookmark_html, sizeof bookmark_html, &n, bookmarks[i].title);
            html_append(bookmark_html, sizeof bookmark_html, &n, "</a><br><small>");
            html_escape_append(bookmark_html, sizeof bookmark_html, &n, bookmarks[i].url);
            html_append(bookmark_html, sizeof bookmark_html, &n, "</small></li>");
        }
        html_append(bookmark_html, sizeof bookmark_html, &n, "</ul>");
    }
    show_html(bookmark_html, "about:bookmarks", push);
}

static void error_page(const char *url, bool push, const char *head, const char *detail)
{
    static char h[4096];
    ksnprintf(h, sizeof h, "<title>%s</title><h2>%s</h2><p>%s</p><p><small>%s</small></p>"
              "<p><a href=\"about:home\">Go to the start page</a></p>", head, head, detail, url);
    show_html(h, url, push);
    set_status("%s", head);
}

static void stop_loading(const char *why)
{
    if (ld_state >= L_CONNECT && ld.conn >= 0) {
        browser_tls_close();
        NetTCPAbort(ld.conn);
    }
    ld.conn = -1;
    ld_state = L_IDLE;
    if (why)
        set_status("%s", why);
    SetPort(win);
    draw_toolbar();
}

static void clear_image_page(void)
{
    if (image_pixmap)
        DisposePixMap32(image_pixmap);
    image_pixmap = 0;
    image_width = image_height = 0;
    image_page = false;
}

static bool decode_image_page(const uint8_t *data, size_t len)
{
    uint32_t *pixels = NULL;
    int w = 0, h = 0, e;
    if (len > UINT32_MAX)
        return false;
    if (jpeg_is_jpeg(data, (uint32_t)len))
        e = jpeg_decode(data, (uint32_t)len, &pixels, &w, &h);
    else if (len >= 2 && data[0] == 'B' && data[1] == 'M')
        e = bmp_decode(data, (uint32_t)len, &pixels, &w, &h);
    else
        return false;
    if (e || !pixels || w <= 0 || h <= 0)
        return false;
    if (w > 512 || h > 384) {
        kfree(pixels);
        return false;
    }

    PixMapHandle pm = NewPixMap32((int16_t)w, (int16_t)h);
    if (!pm) {
        kfree(pixels);
        return false;
    }
    HLock(pm);
    Ptr pixmap = deref(pm);
    Ptr base = rd32(pixmap);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            wr32(base + (uint32_t)y * (uint32_t)w * 4 + (uint32_t)x * 4,
                 pixels[(size_t)y * (size_t)w + (size_t)x] & 0x00ffffffu);
    kfree(pixels);
    clear_image_page();
    image_pixmap = pm;
    image_width = w;
    image_height = h;
    image_page = true;
    return true;
}

/* The response is all here (or the connection ended). */
static void finish_load(void)
{
    browser_tls_close();
    NetTCPClose(ld.conn);
    ld.conn = -1;
    ld_state = L_IDLE;
    struct bw_http h;
    int head = bw_http_head(recv_buf, recv_n, &h);
    if (head <= 0) {                            /* no head: HTTP/0.9, or nothing */
        if (!recv_n) {
            error_page(ld.url, ld.push, "The server sent nothing back", "The connection closed without a reply.");
            return;
        }
        memset(&h, 0, sizeof h);
        h.status = 200;
        head = 0;
    }
    if (h.status >= 300 && h.status < 400 && h.location[0]) {
        if (++ld.redirects > 8) {
            error_page(ld.url, ld.push, "Too many redirections", "The server sent the browser round in circles.");
            return;
        }
        char next[BW_URL_MAX];
        bw_url_resolve(ld.url, h.location, next, sizeof next);
        struct bw_url next_u;
        if (bw_eq(ld.u.scheme, "https") && bw_url_parse(next, &next_u) &&
            bw_eq(next_u.scheme, "http")) {
            error_page(ld.url, ld.push, "Secure redirect refused",
                       "This page tried to continue over unencrypted HTTP. Open the HTTP address yourself if you trust it.");
            return;
        }
        bool keep_post = ld.is_post && (h.status == 307 || h.status == 308);
        int redirects = ld.redirects;
        bool push = ld.push;
        go(next, push, keep_post ? ld.post : NULL, -1);
        ld.redirects = redirects;
        return;
    }
    char *b = recv_buf + head;
    size_t n = recv_n - (size_t)head;
    if (h.chunked)
        n = bw_http_dechunk(b, n);
    if (bw_starts(h.ctype, strlen(h.ctype), "image/")) {
        if (!decode_image_page((const uint8_t *)b, n)) {
            error_page(ld.url, ld.push, "Can't show this image",
                       "The browser can display JPEG and BMP pictures up to 512 by 384 pixels.");
            return;
        }
        body_n = 0;
        body_plain = false;
        body_cs = BW_UTF8;
        doc.title[0] = 0;
        status_msg[0] = 0;
        page_ready(ld.url, ld.push, ld.want_scroll);
        if (bw_eq(ld.u.scheme, "https"))
            set_status("HTTPS secure (TLS 1.2), JPEG/BMP %d by %d", image_width, image_height);
        else
            set_status("JPEG/BMP image, %d by %d", image_width, image_height);
        return;
    }
    bool html = !h.ctype[0] || bw_eq(h.ctype, "text/html") || bw_eq(h.ctype, "application/xhtml+xml");
    bool text = !html && bw_starts(h.ctype, strlen(h.ctype), "text/");
    if (!html && !text) {
        char d[300];
        ksnprintf(d, sizeof d, "It is a file of type %s (%u KB). The browser shows web pages and text only.",
                  h.ctype, (unsigned)((n + 1023) / 1024));
        error_page(ld.url, ld.push, "This isn't a web page", d);
        return;
    }
    memmove(body, b, n);
    body_n = n;
    body_plain = text;
    body_cs = bw_guess_charset(body, n, h.charset);
    status_msg[0] = 0;
    if (h.status >= 400)
        ksnprintf(status_msg, sizeof status_msg, "The server answered %d.", h.status);
    page_ready(ld.url, ld.push, ld.want_scroll);
    if (bw_eq(ld.u.scheme, "https") && !status_msg[0])
        set_status("HTTPS secure (TLS 1.2)");
    if (recv_n >= BODY_MAX)
        set_status("The page is bigger than 2 MB: only its beginning is shown.");
}

/* Called every time round the event loop while loading. */
static void step_load(void)
{
    uint32_t now = TickCount();
    if (ld_state == L_DNS) {
        int e = NetLookup(ld.u.host, &ld.ip);
        if (e == E_AGAIN) {
            if (now - ld.last_tick > 15 * 60)
                stop_loading(NULL), error_page(ld.url, ld.push, "No answer from the name server",
                                               "Looking up the server's address took too long.");
            return;
        }
        if (e < 0) {
            stop_loading(NULL);
            char d[200];
            ksnprintf(d, sizeof d, "There is no server called \"%s\", or the name server couldn't be reached.",
                      ld.u.host);
            error_page(ld.url, ld.push, "Can't find the server", d);
            return;
        }
        bool secure = bw_eq(ld.u.scheme, "https");
        ld.conn = NetTCPConnect(ld.ip, (uint16_t)(ld.u.port ? ld.u.port : (secure ? 443 : 80)));
        if (ld.conn < 0) {
            stop_loading(NULL);
            error_page(ld.url, ld.push, "Can't connect", "The network refused to open a connection.");
            return;
        }
        ld_state = L_CONNECT;
        ld.last_tick = now;
        set_status("Connecting to %s\xc9", ld.u.host);
    }
    if (ld_state == L_CONNECT) {
        int st = NetTCPState(ld.conn);
        if (st == kNetEstablished) {
            if (bw_eq(ld.u.scheme, "https")) {
                if (!NetClockIsSet()) {
                    stop_loading(NULL);
                    error_page(ld.url, ld.push, "Set the clock before using HTTPS",
                               "Set Date & Time to the correct UTC time, then try again. HTTPS checks certificate dates.");
                    return;
                }
                if (browser_tls_start(ld.u.host) < 0) {
                    stop_loading(NULL);
                    error_page(ld.url, ld.push, "HTTPS could not start",
                               "The hardware random source or clock is unavailable. The browser will not make an insecure connection.");
                    return;
                }
                ld_state = L_TLS;
                set_status("Securing connection to %s", ld.u.host);
            } else {
                ld_state = L_SEND;
            }
            ld.last_tick = now;
        } else if (st == kNetClosed || now - ld.last_tick > 20 * 60) {
            stop_loading(NULL);
            error_page(ld.url, ld.push, "Can't connect to the server",
                       "The server didn't accept the connection (it may be down, or not serve the web).");
            return;
        } else {
            return;
        }
    }
    if (ld_state == L_TLS) {
        int hs = browser_tls_handshake(ld.conn);
        if (hs > 0) {
            ld_state = L_SEND;
            ld.last_tick = now;
        } else if (hs < 0) {
            stop_loading(NULL);
            error_page(ld.url, ld.push, "HTTPS certificate check failed",
                       "The TLS handshake failed. Check the UTC clock, site name and certificate; no unencrypted fallback was attempted.");
            return;
        } else if (now - ld.last_tick > 60 * 60) {
            stop_loading(NULL);
            error_page(ld.url, ld.push, "HTTPS handshake timed out", "The secure connection did not finish in time.");
            return;
        }
    }
    if (ld_state == L_SEND) {
        while (ld.req_sent < ld.req_n) {
            int k = bw_eq(ld.u.scheme, "https")
                ? browser_tls_send(ld.conn, ld.req + ld.req_sent, ld.req_n - ld.req_sent)
                : NetTCPSend(ld.conn, ld.req + ld.req_sent, ld.req_n - ld.req_sent);
            if (k == E_AGAIN || k == 0)
                return;
            if (k < 0) {
                stop_loading(NULL);
                error_page(ld.url, ld.push, "The connection failed", "Sending the request failed.");
                return;
            }
            ld.req_sent += k;
            ld.last_tick = now;
        }
        ld_state = L_RECV;
        recv_n = 0;
        set_status("Waiting for %s\xc9", ld.u.host);
    }
    if (ld_state == L_RECV) {
        for (int rounds = 0; rounds < 16; rounds++) {
            if (recv_n >= BODY_MAX) {
                finish_load();
                return;
            }
            int k = bw_eq(ld.u.scheme, "https")
                ? browser_tls_receive(ld.conn, recv_buf + recv_n, (int)(BODY_MAX - recv_n))
                : NetTCPReceive(ld.conn, recv_buf + recv_n, (int)(BODY_MAX - recv_n));
            if (k == E_AGAIN)
                break;
            if (k == 0 || k < 0) {
                if (k < 0 && !recv_n) {
                    stop_loading(NULL);
                    error_page(ld.url, ld.push, "The connection was reset", "The server closed the connection.");
                    return;
                }
                finish_load();
                return;
            }
            recv_n += (size_t)k;
            ld.last_tick = now;
            /* all of a Content-Length body: done, without waiting for the close */
            struct bw_http h;
            int head = bw_http_head(recv_buf, recv_n, &h);
            if (head > 0 && h.length >= 0 && !h.chunked && recv_n >= (size_t)head + (size_t)h.length) {
                finish_load();
                return;
            }
        }
        set_status("Loading %s\xc9 %u KB", ld.u.host, (unsigned)(recv_n / 1024));
        if (now - ld.last_tick > 30 * 60) {
            if (recv_n)
                finish_load();
            else
                stop_loading(NULL), error_page(ld.url, ld.push, "The server didn't answer",
                                               "Nothing came back for 30 seconds.");
        }
    }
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
static bool load_spec(const FSSpec *spec, const char *url, bool push)
{
    clear_image_page();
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
static void open_file_url(const struct bw_url *u, const char *url, bool push)
{
    const char *p = u->path, *last = p;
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
    FSSpec spec;
    if (!n || !file_dir || FSMakeFSSpec(file_vref, file_dir, name, &spec) != noErr || !load_spec(&spec, url, push))
        error_page(url, push, "Can't open the file",
                   "Files open from File > Open File, and the files beside the one opened that it links to.");
}

/* ---- going places ---- */
static void go(const char *typed, bool push, const char *post, int32_t want_scroll)
{
    clear_image_page();
    if (ld_state != L_IDLE)
        stop_loading(NULL);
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
        if (bw_eq(u.path, "bookmarks")) {
            show_bookmarks(push);
            return;
        }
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
    memset(&ld, 0, sizeof ld);
    ld.u = u;
    ld.u.frag[0] = 0;
    ksnprintf(ld.url, sizeof ld.url, "%s", url);
    ld.conn = -1;
    ld.push = push;
    ld.want_scroll = want_scroll;
    ld.is_post = post != NULL;
    if (post)
        ksnprintf(ld.post, sizeof ld.post, "%s", post);
    char host[160];
    if (u.port)
        ksnprintf(host, sizeof host, "%s:%d", u.host, u.port);
    else
        ksnprintf(host, sizeof host, "%s", u.host);
    if (post)
        ld.req_n = ksnprintf(ld.req, sizeof ld.req,
                             "POST %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: Mozilla/4.0 (compatible; Ninefold Web "
                             "Browser 1.0)\r\nAccept: text/html, text/plain, */*;q=0.5\r\nAccept-Encoding: identity"
                             "\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\n"
                             "Connection: close\r\n\r\n%s",
                             u.path, host, (int)strlen(post), post);
    else
        ld.req_n = ksnprintf(ld.req, sizeof ld.req,
                             "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: Mozilla/4.0 (compatible; Ninefold Web "
                             "Browser 1.0)\r\nAccept: text/html, text/plain, */*;q=0.5\r\nAccept-Encoding: identity"
                             "\r\nConnection: close\r\n\r\n",
                             u.path, host);
    if (ld.req_n >= (int)sizeof ld.req)
        ld.req_n = (int)sizeof ld.req - 1;
    ksnprintf(address, sizeof address, "%s", url);
    addr_focus = false;
    if (NetParseAddress(u.host, &ld.ip)) {
        ld.conn = NetTCPConnect(ld.ip, (uint16_t)(u.port ? u.port : (bw_eq(u.scheme, "https") ? 443 : 80)));
        ld_state = ld.conn >= 0 ? L_CONNECT : L_IDLE;
        if (ld.conn < 0) {
            error_page(url, push, "Can't connect", "The network refused to open a connection.");
            return;
        }
    } else {
        ld_state = L_DNS;
        set_status("Looking up %s\xc9", u.host);
    }
    ld.last_tick = TickCount();
    SetPort(win);
    draw_toolbar();
}

static void submit(int form, int pressed)
{
    if (form < 0 || form >= doc.nforms)
        return;
    char q[2048] = "", v[480];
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
    char url[BW_URL_MAX];
    ksnprintf(url, sizeof url, "%s?%s", action, q);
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
    if (ld_state != L_IDLE) {
        stop_loading("Stopped.");
        return;
    }
    if (page_url[0])
        go(page_url, false, NULL, scroll);
}

static void open_location(void)
{
    addr_focus = true;
    addr_all = true;
    field = -1;
    SetPort(win);
    draw_toolbar();
    redraw_page();
}

static void open_file(void)
{
    StandardFileReply reply;
    StandardGetFile(NULL, -1, NULL, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile, true);
}

/* ---- menus ---- */
static void update_menus(void)
{
    MenuHandle g = GetMenuHandle(M_GO);
    struct bw_url u;
    if (bw_url_parse(page_url, &u) && (bw_eq(u.scheme, "http") || bw_eq(u.scheme, "https")))
        EnableItem(g, I_ADD_BOOKMARK);
    else
        DisableItem(g, I_ADD_BOOKMARK);
    if (can_back())
        EnableItem(g, I_BACK);
    else
        DisableItem(g, I_BACK);
    if (can_forward())
        EnableItem(g, I_FORWARD);
    else
        DisableItem(g, I_FORWARD);
    if (ld_state != L_IDLE)
        EnableItem(g, I_STOP);
    else
        DisableItem(g, I_STOP);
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
        else if (item == I_CLOSE || item == I_QUIT)
            quitting = true;
        break;
    case M_GO:
        if (item == I_BACK)
            back();
        else if (item == I_FORWARD)
            forward();
        else if (item == I_RELOAD) {
            if (ld_state == L_IDLE)
                reload();
        } else if (item == I_STOP && ld_state != L_IDLE)
            stop_loading("Stopped.");
        else if (item == I_HOME)
            go(HOME_URL, true, NULL, -1);
        else if (item == I_ADD_BOOKMARK)
            add_bookmark();
        else if (item == I_BOOKMARKS)
            go("about:bookmarks", true, NULL, -1);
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

static void click_page(Point p)
{
    Rect c = content_rect();
    int hit = bw_hit(&doc, p.h - c.left, p.v - c.top + scroll);
    bool had_focus = addr_focus || field >= 0;
    addr_focus = false;
    if (hit < 0) {
        field = -1;
        if (had_focus) {
            draw_toolbar();
            redraw_page();
        }
        return;
    }
    const struct bw_run *r = &doc.runs[hit];
    if (r->input >= 0) {
        struct bw_input *in = &doc.inputs[r->input];
        if (in->type == BW_IN_TEXT || in->type == BW_IN_PASSWORD) {
            field = r->input;
        } else if (in->type == BW_IN_CHECK) {
            in->checked = !in->checked;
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
    if (r->link >= 0) {
        char url[BW_URL_MAX];
        const char *href = doc.pool + doc.links[r->link];
        if (href[0] == '#') {                   /* on this page */
            int32_t y = bw_anchor_y(&doc, href + 1);
            if (y >= 0)
                scroll_to(y);
            return;
        }
        bw_url_resolve(doc.base[0] ? doc.base : page_url, href, url, sizeof url);
        go(url, true, NULL, -1);
    }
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
    lay_out();
    if (scroll > max_scroll())
        scroll = max_scroll();
    sync_bar();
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
            lay_out();
            if (scroll > max_scroll())
                scroll = max_scroll();
            sync_bar();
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
            draw_toolbar();
            redraw_page();
            return;
        }
        Rect cr = content_rect();
        if (PtInRect(p, &cr))
            click_page(p);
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
    if (field >= 0 && field < doc.ninputs) {
        struct bw_input *in = &doc.inputs[field];
        if (ch == '\r' || ch == 3) {
            int f = in->form;
            field = -1;
            submit(f, -1);
        } else if (ch == 27 || ch == 9) {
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
    go(HOME_URL, true, NULL, -1);

    while (!quitting) {
        EventRecord e;
        bool ev = WaitNextEvent(everyEvent, &e, ld_state == L_IDLE ? 6 : 1, 0);
        if (ld_state != L_IDLE)
            step_load();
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
    if (ld_state != L_IDLE)
        stop_loading(NULL);
    DisposeWindow(win);
    return 0;
}

