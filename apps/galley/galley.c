/*
 * Galley - shows PDF files (0.96; original code; docs/GALLEY.md): pages one
 * under another, larger and smaller, finding, copying the words, and going
 * where a link leads. Reading them is pdf.h, drawing them page.h and
 * outline.h.
 */
#include "apps/common/app.h"
#include "apps/common/letters.h"
#include "media/inflate.c"
#include "apps/galley/page.h"

enum { M_FILE = 129, M_EDIT, M_VIEW, M_GO };
enum { F_OPEN = 1, F_ABOUT = 3, F_PRINT = 5, F_QUIT = 7 };
enum { E_COPY = 1, E_ALL, E_FIND = 4, E_NEXT, E_BEFORE };
enum { V_WIDTH = 1, V_PAGE, V_REAL, V_LARGER = 5, V_SMALLER };
enum { G_NEXT = 1, G_BEFORE, G_FIRST = 4, G_LAST, G_BACK = 7 };
enum { W0 = 920, H0 = 700, TOP = 36, FOOT = 20, BAR = 15, GUTTER = 14 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
enum { B_BEFORE = 1, B_NEXT, B_SMALL, B_LARGE, B_WIDTH, B_WHOLE, B_FIND };
enum { KEPT = 8, HOLD = 26 << 20 };     /* pages kept drawn, and the most they may take */

static struct { int page; fx z; uint32_t *px; int w, h; uint32_t used; struct pg_word *words; int n; } kept[KEPT];
static uint8_t *file;
static uint32_t file_n;
static FSSpec spec;
static fx zoom = FX1;                   /* pixels to a point */
static enum { FIT_NONE, FIT_WIDTH, FIT_PAGE } fit = FIT_WIDTH;
static uint16_t size_w[PD_PAGES], size_h[PD_PAGES];     /* points */
static int top_of[PD_PAGES + 1], widest;                /* pixels, at this zoom */
static int scroll, across, back[32], nback;
static char page_s[8] = "", find_s[80], note[100];
static struct app_field page_f = { page_s, sizeof page_s, 0 }, find_f = { find_s, sizeof find_s, 0 };
static int typing;                      /* 1: the page's number, 2: what to find */
struct place { int page, at; };         /* a letter's edge */
static struct place anchor, caret;
static bool dragging_bar, dragging_side, selecting;
static int grab;
static uint32_t patience;               /* when to give a page up */

/* ---- what the engine asks for ---- */
static void drop(int i)
{
    if (kept[i].px)
        DisposePtr((Ptr)GA(kept[i].px));
    if (kept[i].words)
        DisposePtr((Ptr)GA(kept[i].words));
    memset(&kept[i], 0, sizeof kept[i]);
    kept[i].page = -1;
}
static bool drop_oldest(void)
{
    int old = -1;
    for (int i = 0; i < KEPT; i++)
        if (kept[i].px && (old < 0 || kept[i].used < kept[old].used))
            old = i;
    if (old < 0)
        return false;
    drop(old);
    return true;
}
static void *og_alloc(size_t n)
{
    Ptr p = 0;
    while (n < (50u << 20) && !(p = NewPtrClear((int32_t)n)) && drop_oldest())
        ;
    return p ? Gn(p, (uint32_t)n) : NULL;
}
static void og_free(void *p)
{
    if (p)
        DisposePtr((Ptr)GA(p));
}
static bool pg_stop(void) { return TickCount() > patience; }
static struct slice pg_outline(int i)
{
    static Handle face[12];
    if (!face[i] && (face[i] = GetResource(FOUR_CC('s', 'f', 'n', 't'), (int16_t)(128 + i))) != 0)
        HLock(face[i]);
    uint32_t n = face[i] ? (uint32_t)GetHandleSize(face[i]) : 0;
    return (struct slice){ face[i] ? (const uint8_t *)Gn(deref(face[i]), n) : (const uint8_t *)"", n };
}
static uint32_t *pg_jpeg(const uint8_t *p, uint32_t n, int *w, int *h, int wantw, int wanth)
{
    NFPictureInfo info;
    int32_t ref = NFOpenPictureData(p, (int32_t)n, &info);
    uint32_t *o = NULL;
    if (ref <= 0)
        return NULL;
    *w = MIN(info.width, MAX(wantw, 1)), *h = MIN(info.height, MAX(wanth, 1));
    if ((o = og_alloc((size_t)*w * (size_t)*h * 4)) != NULL) {
        NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, o, *w, *w, *h);
        for (int i = 0; i < *w * *h; i++)
            o[i] = __builtin_bswap32(o[i]) & 0xffffff;
    }
    NFClosePicture(ref);
    return o;
}

/* ---- where things are ---- */
static int view_w(void) { return W - BAR; }
static int view_h(void) { return H - TOP - FOOT; }
static int px_of(int points) { return (int)((points * zoom + FX1 / 2) >> 20); }
static int page_x(int p)
{
    int w = px_of(size_w[p]);
    return w + 2 * GUTTER <= view_w() ? (view_w() - w) / 2 : widest + 2 * GUTTER <= view_w() ? GUTTER : GUTTER + (widest - w) / 2 - across;
}
static int page_y(int p) { return TOP + top_of[p] - scroll; }
static int page_at(int y)               /* the page at a height of the window */
{
    int a = 0, b = pd_npages - 1, t = y - TOP + scroll;
    while (a < b) {
        int m = (a + b + 1) / 2;
        if (top_of[m] <= t)
            a = m;
        else
            b = m - 1;
    }
    return a;
}
static int page_now(void) { return pd_npages ? page_at(TOP + view_h() / 3) : 0; }
static void keep_scroll(void)
{
    scroll = MAX(MIN(scroll, top_of[pd_npages] - view_h()), 0);
    across = MAX(MIN(across, widest + 2 * GUTTER - view_w()), 0);
    int p = page_now();
    if (typing != 1)
        ksnprintf(page_s, sizeof page_s, "%d", pd_npages ? p + 1 : 0);
    app_dirty = true;
}
static void set_zoom(fx z, int how)
{
    int p = page_now(), old = pd_npages ? size_h[p] : 1;
    fx part = pd_npages ? fx_div(FXI(scroll - top_of[p]), FXI(MAX(px_of(old), 1))) : 0;
    int w = 1, h = 1;
    for (int i = 0; i < pd_npages; i++)
        w = MAX(w, size_w[i]);
    if (pd_npages)
        h = size_h[p];
    fit = how;
    if (how == FIT_WIDTH)
        z = fx_div(FXI(view_w() - 2 * GUTTER), FXI(w)), z = MIN(z, FX1 * 7 / 4);
    if (how == FIT_PAGE)
        z = fx_div(FXI(view_h() - 2 * GUTTER), FXI(h)), z = MIN(z, fx_div(FXI(view_w() - 2 * GUTTER), FXI(size_w[p])));
    z = fx_lim(z, FX1 / 10, 4 * FX1);
    while (z > FX1 / 10 && (((w * z) >> 20) > OG_WIDE - 2 || ((w * z) >> 20) * ((h * z) >> 20) > 5500000))
        z = z * 9 / 10;                 /* no more than there is room for */
    zoom = z;
    int y = GUTTER;
    widest = 0;
    for (int i = 0; i < pd_npages; i++) {
        top_of[i] = y;
        y += px_of(size_h[i]) + GUTTER;
        widest = MAX(widest, px_of(size_w[i]));
    }
    top_of[pd_npages] = y;
    if (pd_npages)
        scroll = how == FIT_PAGE ? top_of[p] - GUTTER : top_of[p] + (int)((part * px_of(old)) >> 20);
    across = MAX((widest + 2 * GUTTER - view_w()) / 2, 0);
    keep_scroll();
}
static void go_page(int p)
{
    if (!pd_npages)
        return;
    p = MAX(MIN(p, pd_npages - 1), 0);
    scroll = top_of[p] - GUTTER;
    typing = 0;
    keep_scroll();
}
static void remember(void)              /* where Go Back goes */
{
    if (nback == 32)
        memmove(back, back + 1, sizeof back - sizeof *back), nback--;
    back[nback++] = page_now();
}

/* ---- pages, drawn and kept ---- */
static int ready(int p, bool draw)      /* where it is in kept[]; -1: there is no room */
{
    int i, spot = -1, w = px_of(size_w[p]), h = px_of(size_h[p]);
    static uint32_t clock;
    int64_t held = 0;
    for (i = 0; i < KEPT; i++)
        if (kept[i].px && kept[i].page == p && kept[i].z == zoom) {
            kept[i].used = ++clock;
            return i;
        }
    if (!draw)
        return -1;
    for (i = 0; i < KEPT; i++)          /* at another size: of no more use */
        if (kept[i].px && kept[i].z != zoom)
            drop(i);
    for (i = 0; i < KEPT; i++)
        held += (int64_t)kept[i].w * kept[i].h * 4;
    while (held + (int64_t)w * h * 4 > HOLD && drop_oldest())
        for (held = 0, i = 0; i < KEPT; i++)
            held += (int64_t)kept[i].w * kept[i].h * 4;
    for (i = 0; i < KEPT; i++)
        spot = kept[i].px ? spot : i;
    if (spot < 0) {
        drop_oldest();
        for (i = 0; i < KEPT; i++)
            spot = kept[i].px ? spot : i;
    }
    uint32_t *px = og_alloc((size_t)MAX(w * h, 1) * 4);
    if (!px || spot < 0) {
        og_free(px);
        return -1;
    }
    kept[spot].page = p;                /* not yet its px, so that drawing it can't throw it away */
    NFSetBusy(true);
    patience = TickCount() + 60 * 20;
    pg_draw(p, px, w, h, zoom);
    NFSetBusy(false);
    for (i = 0; i < w * h; i++)
        px[i] = __builtin_bswap32(px[i]);
    kept[spot].z = zoom, kept[spot].w = w, kept[spot].h = h, kept[spot].used = ++clock;
    kept[spot].n = 0;
    kept[spot].words = og_alloc((size_t)MAX(pg_ntext, 1) * sizeof *kept[spot].words);
    if (kept[spot].words)
        memcpy(kept[spot].words, pg_text, (size_t)(kept[spot].n = pg_ntext) * sizeof *pg_text);
    kept[spot].px = px;
    return spot;
}
static const struct pg_word *words_of(int p, int *n)    /* good until the next page is drawn */
{
    int i = ready(p, false);
    if (i >= 0) {
        *n = kept[i].n;
        return kept[i].words;
    }
    patience = TickCount() + 60 * 5;
    pg_draw(p, NULL, size_w[p], size_h[p], FX1);
    *n = pg_ntext;
    return pg_text;
}
/* what comes between a letter and the one before it: 0, a space or a new line */
static int between(const struct pg_word *a, const struct pg_word *b)
{
    int high = MAX(MIN(a->y1 - a->y0, b->y1 - b->y0), 1), low = MAX(a->y0, b->y0), shared = MIN(a->y1, b->y1) - low;
    if (shared * 2 < high || b->x1 < a->x0 - high)
        return '\n';
    return a->u != ' ' && b->u != ' ' && b->x0 - a->x1 > high / 5 ? ' ' : 0;
}

/* ---- the selection ---- */
static bool before(struct place a, struct place b) { return a.page < b.page || (a.page == b.page && a.at < b.at); }
static struct place lo(void) { return before(anchor, caret) ? anchor : caret; }
static struct place hi(void) { return before(anchor, caret) ? caret : anchor; }
static bool chosen(void) { return anchor.page != caret.page || anchor.at != caret.at; }
static struct place spot(int x, int y)  /* the letter's edge nearest to a point of the window */
{
    struct place o = { page_at(y), 0 };
    int n, best = 1 << 30;
    int px = (int)fx_div(FXI(x - page_x(o.page)), zoom * 1) / (int)(FX1 / 16), py = (int)(fx_div(FXI(y - page_y(o.page)), zoom) / (FX1 / 16));
    const struct pg_word *w = words_of(o.page, &n);
    for (int i = 0; i < n; i++) {
        int dy = py < w[i].y0 ? w[i].y0 - py : py > w[i].y1 ? py - w[i].y1 : 0, dx = px < w[i].x0 ? w[i].x0 - px : px > w[i].x1 ? px - w[i].x1 : 0;
        if (dy * 8 + dx < best)
            best = dy * 8 + dx, o.at = i + (px > (w[i].x0 + w[i].x1) / 2);
    }
    return o;
}
static void copy(void)
{
    struct place a = lo(), b = hi();
    enum { MOST = 1 << 20 };
    char *t = chosen() ? og_alloc(MOST) : NULL;
    int n = 0;
    if (!t) {
        SysBeep(5);
        return;
    }
    NFSetBusy(true);
    for (int p = a.page; p <= b.page && n < MOST - 16; p++) {
        int k;
        const struct pg_word *w = words_of(p, &k);
        for (int i = p == a.page ? a.at : 0; i < (p == b.page ? MIN(b.at, k) : k) && n < MOST - 16; i++) {
            int gap = n && i ? between(&w[i - 1], &w[i]) : 0;
            if (gap)
                t[n++] = (char)(gap == '\n' ? '\r' : ' ');
            n += w[i].u == 0xfb01 || w[i].u == 0xfb02 ? (t[n] = 'f', t[n + 1] = w[i].u == 0xfb01 ? 'i' : 'l', 2) : tk_put_roman(t + n, w[i].u);
        }
        if (p < b.page)
            t[n++] = '\r';
    }
    NFSetBusy(false);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), (Ptr)GA(t));
    og_free(t);
}

/* ---- finding ---- */
static int fold(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c >= 0xc0 && c <= 0xde && c != 0xd7 ? c + 32 : c == 0x2019 || c == 0x2018 ? '\'' : c == 0x201c || c == 0x201d ? '"' : c == 0xa0 ? ' ' : c; }
/* Is what is looked for at letter i? How many letters it takes; 0: no. */
static int match(const struct pg_word *w, int n, int i, const uint16_t *s, int k)
{
    int from = i, j = 0;
    while (j < k) {
        if (i >= n)
            return 0;
        int c = fold(w[i].u), gap = i > from ? between(&w[i - 1], &w[i]) : 0;
        if (gap && s[j] == ' ') {
            j++;
            continue;
        }
        if (c == 0xfb01 || c == 0xfb02) {
            if (s[j] != 'f' || (j + 1 < k && s[j + 1] != (c == 0xfb01 ? 'i' : 'l')))
                return 0;
            j += 2;
        } else {
            if (c != s[j] || (gap == ' ' && s[j] != ' '))
                return 0;
            j++;
        }
        i++;
    }
    return i - from;
}
static void show_place(struct place a)  /* scroll until it can be seen */
{
    int n;
    const struct pg_word *w = words_of(a.page, &n);
    if (a.at >= n)
        return;
    int y = top_of[a.page] + (int)(w[a.at].y0 * zoom / 16 >> 20), x = (int)(w[a.at].x0 * zoom / 16 >> 20);
    if (y < scroll + 10 || y > scroll + view_h() - 50)
        scroll = y - view_h() / 3;
    if (widest + 2 * GUTTER > view_w() && (x < across || x > across + view_w() - 80))
        across = x - view_w() / 3;
    keep_scroll();
}
static bool find(int way)
{
    uint16_t s[80];
    int k = 0;
    for (const char *p = find_s; *p; p++)
        s[k++] = (uint16_t)fold((uint8_t)*p < 128 ? (uint8_t)*p : tk_roman[(uint8_t)*p - 128]);
    if (!k || !pd_npages) {
        SysBeep(5);
        return false;
    }
    struct place at = chosen() ? lo() : (struct place){ page_now(), -1 };
    if (!chosen() && way < 0)
        at.at = 1 << 28;
    NFSetBusy(true);
    for (int i = 0; i <= pd_npages; i++) {
        int p = ((at.page + way * i) % pd_npages + pd_npages) % pd_npages, n;
        const struct pg_word *w = words_of(p, &n);
        for (int j = i ? (way > 0 ? 0 : n - 1) : MIN(at.at + way, n); j >= 0 && j < n; j += way) {
            int m = match(w, n, j, s, k);
            if (!m)
                continue;
            NFSetBusy(false);
            anchor = (struct place){ p, j }, caret = (struct place){ p, j + m };
            ksnprintf(note, sizeof note, "%s", p != at.page && (way > 0) == (p < at.page) ? "Round to the other end and on" : "");
            show_place(anchor);
            return true;
        }
    }
    NFSetBusy(false);
    ksnprintf(note, sizeof note, "Not found: %s", find_s);
    SysBeep(5);
    app_dirty = true;
    return false;
}

/* ---- links ---- */
static int page_of(val dest, int deep)  /* the page a destination is on; -1 */
{
    uint32_t num;
    static uint8_t a[256], b[256];
    dest = pd_go(dest);
    if (!dest.n || deep > 4)
        return -1;
    if (dest.p[0] == '[') {
        PD_EACH(dest, v) {
            if (pd_ref(v, &num)) {
                for (int i = 0; i < pd_npages; i++)
                    if (pd_pages[i] == num)
                        return i;
                return -1;
            }
            return pd_isnum(v) ? pd_int(v, -1) : -1;
        }
        return -1;
    }
    if (pd_isdict(dest))
        return page_of(pd_get(dest, "D"), deep + 1);
    if (dest.p[0] == '/') {
        char key[128];
        uint32_t n = MIN(pd_word(pd_from(dest, 1)), 127u);
        memcpy(key, dest.p + 1, n);
        key[n] = 0;
        return page_of(pd_get(pd_get(pd_root, "Dests"), key), deep + 1);
    }
    /* a name in the tree of them: each part says which names it has */
    int n = pd_string(dest, a, sizeof a);
    val t = pd_get(pd_get(pd_root, "Names"), "Dests");
    for (int level = 0; level < 12 && t.n; level++) {
        val kids = pd_get(t, "Kids"), names = pd_get(t, "Names"), next = { t.p, 0 };
        bool key = true, hit = false;
        if (names.n) {
            PD_EACH(names, v) {
                if (key)
                    hit = pd_string(pd_go(v), b, sizeof b) == n && !memcmp(a, b, (size_t)n);
                else if (hit)
                    return page_of(v, deep + 1);
                key = !key;
            }
            return -1;
        }
        PD_EACH(kids, v) {
            val k = pd_go(v), lim = pd_get(k, "Limits");
            int m = pd_string(pd_at(lim, 1), b, sizeof b), c = memcmp(a, b, (size_t)MIN(m, n));
            if (c < 0 || (!c && n <= m)) {
                next = k;
                break;
            }
        }
        t = next;
    }
    return -1;
}
static bool follow(int x, int y)        /* a link here? */
{
    int p = page_at(y);
    struct mat m = pg_matrix(p, zoom), inv;
    fx px, py, r[4];
    if (!mat_inv(m, &inv))
        return false;
    mat_at(&inv, FXI(x - page_x(p)), FXI(y - page_y(p)), &px, &py);
    PD_EACH(pd_get(pd_obj(pd_pages[p]), "Annots"), e) {
        val d = pd_go(e), act = pd_get(d, "A");
        if (!pd_name(pd_get(d, "Subtype"), "Link") || pd_nums(pd_get(d, "Rect"), r, 4) != 4 || px < MIN(r[0], r[2]) || px > MAX(r[0], r[2]) || py < MIN(r[1], r[3]) || py > MAX(r[1], r[3]))
            continue;
        int to = page_of(pd_name(pd_get(act, "S"), "GoTo") ? act : pd_get(d, "Dest"), 0);
        if (to >= 0) {
            remember();
            go_page(to);
            return true;
        }
        if (pd_get(act, "URI").n) {
            uint8_t t[80];
            int n = pd_string(pd_get(act, "URI"), t, sizeof t - 1);
            t[n] = 0;
            ksnprintf(note, sizeof note, "That leads to %s", (char *)t);
            app_dirty = true;
            return true;
        }
    }
    return false;
}

/* ---- drawing ---- */
static void thumb(int *at, int *len)
{
    int all = MAX(top_of[pd_npages], 1), seen = view_h();
    *len = MIN(MAX((int)((int64_t)seen * seen / all), 30), seen);
    *at = all > seen ? (int)((int64_t)(seen - *len) * scroll / (all - seen)) : 0;
}
static void side(int *at, int *len)     /* along the bottom, when the pages are wider than the window */
{
    int all = widest + 2 * GUTTER, seen = view_w();
    *len = all > seen ? MAX((int)((int64_t)seen * seen / all), 30) : 0;
    *at = all > seen ? (seen - *len) * across / (all - seen) : 0;
}
static void draw_page(int p, int bottom)
{
    int x = page_x(p), y = page_y(p), w = px_of(size_w[p]), h = px_of(size_h[p]);
    int x0 = MAX(x, 0), x1 = MIN(x + w, view_w()), y0 = MAX(y, TOP), y1 = MIN(y + h, bottom);
    cv_rect(MAX(x + 3, 0), MAX(y + 3, TOP), MIN(x + w + 3, view_w()) - MAX(x + 3, 0), MIN(y + h + 3, bottom) - MAX(y + 3, TOP), 0x7a7c90);
    if (x1 <= x0 || y1 <= y0)
        return;
    int k = ready(p, true);
    if (k < 0) {
        cv_rect(x0, y0, x1 - x0, y1 - y0, 0xffffff);
        cv_font(kFontSans, 12, 0);
        cv_centre((x0 + x1) / 2, (y0 + y1) / 2, "There is not enough memory to show this page so large.", 0x606070);
        return;
    }
    for (int j = y0; j < y1; j++)
        memcpy(cv_px + (size_t)j * (size_t)cv->w + (size_t)x0, kept[k].px + (size_t)(j - y) * (size_t)w + (size_t)(x0 - x), (size_t)(x1 - x0) * 4);
    struct place a = lo(), b = hi();
    if (!chosen() || p < a.page || p > b.page)
        return;
    const struct pg_word *q = kept[k].words;
    for (int i = p == a.page ? a.at : 0; i < (p == b.page ? MIN(b.at, kept[k].n) : kept[k].n); i++) {
        int gx = q[i].x1, l = x + (int)(q[i].x0 * zoom / 16 >> 20), t = y + (int)(q[i].y0 * zoom / 16 >> 20), u = y + (int)(q[i].y1 * zoom / 16 >> 20);
        if (i + 1 < (p == b.page ? MIN(b.at, kept[k].n) : kept[k].n) && between(&q[i], &q[i + 1]) != '\n')
            gx = MAX(gx, q[i + 1].x0);
        int r = x + (int)(gx * zoom / 16 >> 20);
        for (int j = MAX(t, y0); j < MIN(u, y1); j++)
            for (int c = MAX(l, x0); c < MIN(r, x1); c++) {     /* a marker pen: only what is lighter changes */
                uint32_t v = cv_get(c, j);
                cv_set(c, j, ((v >> 16 & 255) * 0xb4 / 255) << 16 | ((v >> 8 & 255) * 0xc8 / 255) << 8 | (v & 255));
            }
    }
}
static void draw(void)
{
    int bottom = H - FOOT, at, len;
    char t[120];
    cv_rect(0, TOP, W, bottom - TOP, 0x9a9cae);
    if (!pd_npages) {
        cv_font(20, 24, 0);
        cv_centre(view_w() / 2, H / 2 - 20, "Galley", 0x3c3e50);
        cv_font(kFontSans, 12, 0);
        cv_centre(view_w() / 2, H / 2 + 6, "Choose Open from the File menu, or double-click a PDF file.", 0x3c3e50);
        cv_centre(view_w() / 2, H / 2 + 24, "What you print is in the Printouts folder.", 0x3c3e50);
    }
    for (int p = pd_npages ? page_at(TOP) : 0; p < pd_npages && page_y(p) < bottom; p++)
        draw_page(p, bottom);
    cv_use(&app_canvas);
    cv_box(0, 0, W, TOP, 0, 0xf2f2f6, 0xd8d8e0);
    cv_rect(0, TOP - 1, W, 1, 0xc6c8da);
    app_draw_buttons();
    cv_font(kFontSans, 12, 0);
    app_field_draw(&page_f, 72, 7, 44, 22, typing == 1);
    ksnprintf(t, sizeof t, "of %d", pd_npages);
    cv_text(122, 23, t, 0x24242e);
    ksnprintf(t, sizeof t, "%d%%", (int)((zoom * 100 + FX1 / 2) >> 20));
    cv_centre(262, 23, t, 0x24242e);
    app_field_draw(&find_f, W - 278, 7, 200, 22, typing == 2);
    if (!find_s[0] && typing != 2)
        cv_text(W - 271, 23, "Find", 0x9a9aa6);
    thumb(&at, &len);
    cv_rect(W - BAR, TOP, BAR, view_h(), 0xc6c6d0);
    if (top_of[pd_npages] > view_h())
        cv_box(W - BAR + 2, TOP + at, BAR - 4, len, 5, 0xb4b0d8, 0x9a95c4);
    side(&at, &len);
    if (len) {
        cv_rect(0, bottom - 11, view_w(), 11, 0xc6c6d0);
        cv_box(at, bottom - 10, len, 9, 4, 0xb4b0d8, 0x9a95c4);
    }
    cv_box(0, bottom, W, FOOT, 0, 0xececf2, 0xd2d2dc);
    cv_rect(0, bottom, W, 1, 0xc6c8da);
    cv_font(kFontSans, 10, 0);
    if (pd_npages) {
        int p = page_now();
        ksnprintf(t, sizeof t, "%d by %d mm     %u KB", size_w[p] * 254 / 720, size_h[p] * 254 / 720, (unsigned)((file_n + 1023) >> 10));
        cv_text(10, H - 6, t, 0x3a3a46);
    }
    if (note[0])
        cv_text(W - 14 - cv_width(note), H - 6, note, 0x3a3a46);
}

/* ---- files ---- */
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void shut(void)
{
    pg_forget();
    pd_close();
    for (int i = 0; i < KEPT; i++)
        drop(i);
    og_free(file);
    file = NULL, file_n = 0;
    anchor = caret = (struct place){ 0, 0 };
    scroll = across = nback = 0;
    top_of[0] = 0, widest = 0;
    note[0] = 0;
}
static void open_file(const FSSpec *f)
{
    int16_t ref;
    int32_t n = 0;
    char t[80];
    if (FSpOpenDF(f, fsRdPerm, &ref) || GetEOF(ref, &n)) {
        say("That file could not be opened.");
        return;
    }
    shut();
    if (n > 30 << 20 || !(file = og_alloc((size_t)MAX(n, 1)))) {
        FSClose(ref);
        say("That file is too big for Galley: it can open files of up to 30 MB.");
    } else {
        NFSetBusy(true);
        OSErr e = FSRead(ref, &n, file);
        FSClose(ref);
        file_n = (uint32_t)n;
        bool ok = !e && pd_open(file, file_n);
        NFSetBusy(false);
        if (!ok) {
            say(e ? "That file could not be read." : pd_trouble);
            shut();
        }
    }
    for (int i = 0; i < pd_npages; i++) {
        int w, h;
        pg_size(i, &w, &h);
        size_w[i] = (uint16_t)w, size_h[i] = (uint16_t)h;
    }
    spec = *f;
    int k = pd_npages ? MIN((int)f->name[0], 63) : 0;
    memcpy(t, f->name + 1, (size_t)k);
    t[k] = 0;
    uint8_t title[80];
    SetWTitle(app_win, nf_pstr(title, k ? t : "Galley"));
    set_zoom(FX1, fit == FIT_NONE ? FIT_WIDTH : (int)fit);
    scroll = 0;
    keep_scroll();
}
static void ask_open(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        open_file(&r.sfFile);
}
static int tell(char *o, int n, int cap, const char *what, const char *key)     /* a line about the document */
{
    uint8_t s[200];
    uint32_t info_n;
    val info = { pd.p, 0 };
    for (uint32_t i = file_n > 7 ? file_n - 7 : 0; i > 0 && !info.n; i--)       /* the last /Info */
        if (file[i] == '/' && !memcmp(file + i, "/Info", 5) && pd_ref(pd_from(pd, i + 5), &info_n))
            info = pd_obj(info_n);
    int k = pd_string(pd_get(info, key), s, sizeof s);
    if (!k || n > cap - 100)
        return n;
    ksnprintf(o + n, (size_t)(cap - n), "%s: ", what);
    n = (int)strlen(o);
    if (k > 1 && s[0] == 0xfe && s[1] == 0xff) {
        for (int i = 2; i + 1 < k && n < cap - 8; i += 2)
            n += tk_put_roman(o + n, (uint32_t)(s[i] << 8 | s[i + 1]));
    } else {
        for (int i = 0; i < k && n < cap - 8; i++)
            n += tk_put_roman(o + n, s[i]);
    }
    o[n++] = '\r', o[n] = 0;
    return n;
}
static void about_document(void)
{
    char t[250] = "";
    int n = tell(t, 0, 240, "Title", "Title");
    n = tell(t, n, 240, "By", "Author");
    n = tell(t, n, 240, "Made with", "Creator");
    if (!n)
        ksnprintf(t, sizeof t, "This document says nothing about itself.");
    say(t);
}

/* ---- commands ---- */
static void zoom_by(int way)
{
    static const uint8_t steps[] = { 5, 10, 15, 20, 25, 30, 35, 40, 50, 60, 80 };       /* twentieths */
    int k = way > 0 ? 0 : (int)ARRAY_SIZE(steps) - 1;
    while (k >= 0 && k < (int)ARRAY_SIZE(steps) && (way > 0 ? steps[k] * FX1 / 20 <= zoom + 2000 : steps[k] * FX1 / 20 >= zoom - 2000))
        k += way;
    if (k < 0 || k >= (int)ARRAY_SIZE(steps))
        return;
    fx was = zoom;
    set_zoom(steps[k] * FX1 / 20, FIT_NONE);
    if (zoom == was)
        ksnprintf(note, sizeof note, "There is no room to show it any larger"), app_dirty = true;
}
static void button(int id)
{
    note[0] = 0;
    typing = 0;
    switch (id) {
    case B_BEFORE: go_page(page_now() - 1); break;
    case B_NEXT: go_page(page_now() + 1); break;
    case B_SMALL: zoom_by(-1); break;
    case B_LARGE: zoom_by(1); break;
    case B_WIDTH: set_zoom(FX1, FIT_WIDTH); break;
    case B_WHOLE: set_zoom(FX1, FIT_PAGE); break;
    case B_FIND: find(1); break;
    }
    app_dirty = true;
}
static void command(int menu, int item)
{
    note[0] = 0;
    app_dirty = true;
    if (menu == M_FILE) {
        if (item == F_OPEN)
            ask_open();
        else if (item == F_ABOUT)
            about_document();
        else if (item == F_PRINT)
            NFPrintFile(&spec);
        else if (item == F_QUIT)
            app_quit = true;
    } else if (menu == M_EDIT) {
        if (item == E_COPY) {
            copy();
        } else if (item == E_ALL && pd_npages) {
            int n;
            words_of(pd_npages - 1, &n);
            anchor = (struct place){ 0, 0 }, caret = (struct place){ pd_npages - 1, n };
        } else if (item == E_FIND) {
            typing = 2, find_f.caret = (int)strlen(find_s);
        } else if (item == E_NEXT) {
            find(1);
        } else if (item == E_BEFORE) {
            find(-1);
        }
    } else if (menu == M_VIEW) {
        if (item == V_WIDTH || item == V_PAGE)
            set_zoom(FX1, item == V_WIDTH ? FIT_WIDTH : FIT_PAGE);
        else if (item == V_REAL)
            set_zoom(FX1, FIT_NONE);
        else
            zoom_by(item == V_LARGER ? 1 : -1);
    } else if (menu == M_GO) {
        switch (item) {
        case G_NEXT: go_page(page_now() + 1); break;
        case G_BEFORE: go_page(page_now() - 1); break;
        case G_FIRST: go_page(0); break;
        case G_LAST: go_page(pd_npages - 1); break;
        case G_BACK: if (nback) go_page(back[--nback]); break;
        }
    }
}
static void menus(void)
{
    MenuHandle f = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), v = GetMenuHandle(M_VIEW), g = GetMenuHandle(M_GO);
    bool any = pd_npages > 0;
    (any ? EnableItem : DisableItem)(f, F_ABOUT);
    (any ? EnableItem : DisableItem)(f, F_PRINT);
    (chosen() ? EnableItem : DisableItem)(e, E_COPY);
    for (int i = E_ALL; i <= E_BEFORE; i++)
        if (i != 3)
            (any ? EnableItem : DisableItem)(e, (int16_t)i);
    for (int i = V_WIDTH; i <= V_SMALLER; i++)
        if (i != 4)
            (any ? EnableItem : DisableItem)(v, (int16_t)i);
    CheckItem(v, V_WIDTH, any && fit == FIT_WIDTH);
    CheckItem(v, V_PAGE, any && fit == FIT_PAGE);
    CheckItem(v, V_REAL, any && fit == FIT_NONE && zoom == FX1);
    for (int i = G_NEXT; i <= G_LAST; i++)
        if (i != 3)
            (any ? EnableItem : DisableItem)(g, (int16_t)i);
    (nback ? EnableItem : DisableItem)(g, G_BACK);
}

/* ---- the mouse and the keyboard ---- */
static int start_x, start_y;
static void press(int x, int y, int clicks, int mods)
{
    int at, len;
    dragging_bar = dragging_side = selecting = false;
    note[0] = 0;
    app_dirty = true;
    if (y < TOP) {
        typing = x >= 72 && x < 116 ? 1 : x >= W - 278 && x < W - 78 ? 2 : 0;
        if (typing == 1)
            page_s[0] = 0, page_f.caret = 0;
        if (typing == 2)
            find_f.caret = (int)strlen(find_s);
        return;
    }
    if (typing) {
        typing = 0;
        keep_scroll();
    }
    if (y >= H - FOOT || !pd_npages)
        return;
    if (x >= W - BAR) {
        thumb(&at, &len);
        if (y - TOP >= at && y - TOP < at + len)
            dragging_bar = true, grab = y - TOP - at;
        else
            scroll += (y - TOP < at ? -1 : 1) * (view_h() - 40), keep_scroll();
        return;
    }
    side(&at, &len);
    if (len && y >= H - FOOT - 11) {
        if (x >= at && x < at + len)
            dragging_side = true, grab = x - at;
        else
            across += (x < at ? -1 : 1) * (view_w() - 60), keep_scroll();
        return;
    }
    start_x = x, start_y = y;
    struct place p = spot(x, y);
    selecting = true;
    if (mods & shiftKey) {
        caret = p;
    } else if (clicks >= 2) {           /* a word; a third click: its line */
        int n;
        const struct pg_word *w = words_of(p.page, &n);
        int a = MIN(p.at, n - 1), b = a;
        if (n > 0) {
            while (a > 0 && !(clicks == 2 ? between(&w[a - 1], &w[a]) || w[a - 1].u == ' ' : between(&w[a - 1], &w[a]) == '\n'))
                a--;
            while (b + 1 < n && !(clicks == 2 ? between(&w[b], &w[b + 1]) || w[b + 1].u == ' ' : between(&w[b], &w[b + 1]) == '\n'))
                b++;
            anchor = (struct place){ p.page, a }, caret = (struct place){ p.page, b + 1 };
        }
        selecting = false;
    } else {
        anchor = caret = p;
    }
}
static void drag(int x, int y)
{
    int at, len;
    if (dragging_bar) {
        thumb(&at, &len);
        int track = view_h();
        scroll = track > len ? (int)((int64_t)(y - TOP - grab) * (top_of[pd_npages] - track) / (track - len)) : 0;
        keep_scroll();
    } else if (dragging_side) {
        side(&at, &len);
        across = len && view_w() > len ? (x - grab) * (widest + 2 * GUTTER - view_w()) / (view_w() - len) : 0;
        keep_scroll();
    } else if (selecting) {
        caret = spot(x, MAX(MIN(y, H - FOOT - 1), TOP));
        app_dirty = true;
    }
}
static void release(int x, int y)
{
    if (selecting && ABS(x - start_x) < 4 && ABS(y - start_y) < 4 && !chosen())
        follow(x, y);
    dragging_bar = dragging_side = selecting = false;
}
static void tick(void)
{
    Point p;
    if (!selecting)
        return;
    SetPort(app_win);
    GetMouse(&p);
    if (p.v < TOP || p.v >= H - FOOT) {
        scroll += p.v < TOP ? MAX(p.v - TOP, -50) : MIN(p.v - (H - FOOT) + 4, 50);
        keep_scroll();
        drag(p.h, p.v);
    }
}
static void key(int ch, int vk, int mods)
{
    (void)vk;
    note[0] = 0;
    app_dirty = true;
    if (typing) {
        if (ch == 27) {
            typing = 0;
            keep_scroll();
        } else if (ch == 13 || ch == 3) {
            if (typing == 1) {
                int n = 0;
                for (const char *s = page_s; *s; s++)
                    n = n * 10 + *s - '0';
                remember();
                go_page(n - 1);
            } else {
                find(mods & shiftKey ? -1 : 1);
            }
        } else if (typing == 2 || ch < 32 || (ch >= '0' && ch <= '9' && strlen(page_s) < 5)) {
            app_field_key(typing == 1 ? &page_f : &find_f, ch);
        }
        return;
    }
    switch (ch) {
    case 30: scroll -= 40; break;
    case 31: scroll += 40; break;
    case 28: if (widest + 2 * GUTTER > view_w()) { across -= 40; break; } go_page(page_now() - 1); return;
    case 29: if (widest + 2 * GUTTER > view_w()) { across += 40; break; } go_page(page_now() + 1); return;
    case 11: scroll -= view_h() - 40; break;
    case 12: scroll += view_h() - 40; break;
    case ' ': scroll += (mods & shiftKey ? -1 : 1) * (view_h() - 40); break;
    case 1: scroll = 0; break;
    case 4: scroll = top_of[pd_npages]; break;
    case '+': case '=': zoom_by(1); return;
    case '-': zoom_by(-1); return;
    default: return;
    }
    keep_scroll();
}
static void start(void)
{
    for (int i = 0; i < KEPT; i++)
        kept[i].page = -1;
    app_add_button(B_BEFORE, B_PUSH, 8, 7, 28, 22, "<");
    app_add_button(B_NEXT, B_PUSH, 38, 7, 28, 22, ">");
    app_add_button(B_SMALL, B_PUSH, 206, 7, 28, 22, "-");
    app_add_button(B_LARGE, B_PUSH, 290, 7, 28, 22, "+");
    app_add_button(B_WIDTH, B_PUSH, 336, 7, 80, 22, "Fit Width");
    app_add_button(B_WHOLE, B_PUSH, 420, 7, 80, 22, "Whole Page");
    app_add_button(B_FIND, B_PUSH, W - 70, 7, 60, 22, "Next");
    keep_scroll();
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    scroll += n * 72;
    keep_scroll();
    app_dirty = true;
}

static void resized(void)
{
    app_put(B_FIND, W - 70, 7);
    if (pd_npages)
        set_zoom(zoom, fit);
}
int main(void)
{
    static struct app a = { .name = "Galley", .creator = FOUR_CC('N', 'f', 'G', 'y'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 800, .minh = 400, .resized = resized, .period = 4, .start = start, .tick = tick, .draw = draw,
                            .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command, .open = open_file, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
