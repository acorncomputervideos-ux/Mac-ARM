/*
 * The booklet of VECTOR: Beyond the Grid, to be leafed through on the desk
 * (original code). Sixteen square pages, 'NfPg' 129 on, made by book.sh out
 * of book.html; two at a time, and a page that turns over the way they do.
 * (c) 2026 Indigo Computers.
 */
#include "apps/common/app.h"

enum { M_FILE = 129, M_EDIT = 130, M_GO = 131 };
enum { I_NEXT = 1, I_BACK = 2, I_COVER = 4, I_CONTENTS = 5, I_LAST = 6 };
enum { W0 = 1000, H0 = 520, PAGES = 16, LAST = PAGES / 2, PAGE = 560, KEPT = 6, TURN = 26, MARGIN = 20 };
/* Open at `at`, page 2 * at is on the left and the next on the right: at 0 there is only the cover, at LAST only the back. */
static int at, going, wanted;           /* going: -1, 0 or 1, while a page is in the air; wanted: where to, in the end */
static uint32_t since;
static bool begun;
static struct { int page, size; uint32_t when; Ptr px; } kept[KEPT];
static uint32_t now;

static int side(void)                   /* how big a page is shown */
{
    int s = MIN((app->w - MARGIN * 2) / 2, app->h - MARGIN * 2);
    return ABS(s - PAGE) < 12 ? PAGE : MAX(s, 100);
}
static void let_go(void)
{
    for (int i = 0; i < KEPT; i++) {
        if (kept[i].px)
            DisposePtr(kept[i].px);
        kept[i].px = 0;
    }
}
static const uint32_t *page_at(int page, int size)     /* its dots at that size; NULL: there is none, or no room */
{
    int k = 0;
    if (page < 1 || page > PAGES)
        return NULL;
    for (int i = 0; i < KEPT; i++) {
        if (kept[i].px && kept[i].page == page && kept[i].size == size) {
            kept[i].when = ++now;
            return (const uint32_t *)(void *)Gn(kept[i].px, (uint32_t)(size * size * 4));
        }
        if (!kept[i].px || (kept[k].px && kept[i].when < kept[k].when))
            k = i;
    }
    if (kept[k].px)
        DisposePtr(kept[k].px);
    kept[k].px = NewPtr(size * size * 4);
    if (!kept[k].px)
        return NULL;
    kept[k].page = page, kept[k].size = size, kept[k].when = ++now;
    uint32_t *px = (uint32_t *)(void *)Gn(kept[k].px, (uint32_t)(size * size * 4));
    Handle h = GetResource(FOUR_CC('N', 'f', 'P', 'g'), (int16_t)(128 + page));
    NFPictureInfo info;
    int32_t n = h ? GetHandleSize(h) : 0, ref = n > 0 ? NFOpenPictureData(Gn(deref(h), (uint32_t)n), n, &info) : 0;
    if (ref <= 0 || NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, px, size, size, size))
        for (int i = 0; i < size * size; i++)
            px[i] = __builtin_bswap32(0xfbf8f0);
    if (ref > 0)
        NFClosePicture(ref);
    return px;
}

static uint32_t shade(uint32_t c, int k)        /* as it is in memory, k of 256 as bright */
{
    uint32_t a = c >> 8;
    return (((a & 0xff00ff) * (uint32_t)k >> 8 & 0xff00ff) | ((a & 0xff00) * (uint32_t)k >> 8 & 0xff00)) << 8;
}
/* A page, its spine at x: to the right of it or (left) the left. Upright it is w wide, and its outer edge comes nearer by `lift` dots. */
static void show(int page, int x, int y, int s, int w, int lift, bool left, int dim)
{
    const uint32_t *px = page_at(page, s);
    if (!px || w < 1)
        return;
    int cw = app->w, ch = app->h, gutter = s / 9;
    for (int i = 0; i < w; i++) {
        int to = left ? x - 1 - i : x + i, u = i * s / w, up = lift * i / w, tall = s + up * 2;
        if (to < 0 || to >= cw)
            continue;
        int k = dim - (u < gutter ? (gutter - u) * (gutter - u) * 70 / (gutter * gutter) : 0);
        const uint32_t *from = px + (left ? s - 1 - u : u);
        for (int j = MAX(0, up - y); j < tall && y - up + j < ch; j++) {
            uint32_t c = from[(tall == s ? j : j * s / tall) * s];
            cv_px[(y - up + j) * cw + to] = k >= 255 ? c : shade(c, MAX(k, 0));
        }
    }
}
static void dim_row(int x, int y, int w, int h, int k)
{
    for (int j = MAX(y, 0); j < MIN(y + h, app->h); j++)
        for (int i = MAX(x, 0); i < MIN(x + w, app->w); i++)
            cv_px[j * app->w + i] = shade(cv_px[j * app->w + i], k);
}
static void shade_under(int x, int y, int w, int h)    /* a soft edge of dark round it, a little lower than it is */
{
    for (int k = 1; k < 14; k++) {
        int l = x - k, t = y + 5 - k, r = x + w + k - 1, b = y + 5 + h + k - 1, c = 96 + k * 12;
        dim_row(l, t, r - l + 1, 1, c), dim_row(l, b, r - l + 1, 1, c);
        dim_row(l, t + 1, 1, b - t - 1, c), dim_row(r, t + 1, 1, b - t - 1, c);
    }
    dim_row(x, y + h, w, 5, 96);
}
static void desk(void)                  /* what it lies on: the grid, beyond which is the rest */
{
    int w = app->w, h = app->h;
    for (int j = 0; j < h; j++) {
        uint32_t a = cv_mix(0x16305c, 0x070b1a, j * 256 / h), b = cv_mix(a, 0x4a86d8, 44);
        a = __builtin_bswap32(a), b = __builtin_bswap32(b);
        uint32_t *p = cv_px + j * w;
        for (int i = 0; i < w; i++)
            p[i] = (i + 12) % 40 == 0 || (j + 12) % 40 == 0 ? b : a;
    }
}

static int progress(void) { return MIN((int)(TickCount() - since) * 256 / TURN, 256); }
static int middle(int a, int s) { return app->w / 2 + (a == 0 ? -s / 2 : a == LAST ? s / 2 : 0); }      /* shut, it lies in the middle */

static void draw(void)
{
    int s = side(), y = (app->h - s) / 2;
    desk();
    if (!going) {
        int x = middle(at, s);
        shade_under(at ? x - s : x, y, at && at < LAST ? s * 2 : s, s);
        show(at * 2, x, y, s, s, 0, true, at == LAST ? 330 : 256), show(at * 2 + 1, x, y, s, s, 0, false, at ? 256 : 330);
        return;
    }
    int t = progress(), from = going > 0 ? at : at - 1;        /* the leaf between the openings `from` and the next; t: how far over it is */
    t = t * t * (768 - 2 * t) >> 16;                           /* gently off, gently down */
    if (going < 0)
        t = 256 - t;
    int x = middle(from, s) + (middle(from + 1, s) - middle(from, s)) * t / 256;
    int wide = ABS(cv_cos(t / 2)) * s >> 14, lift = cv_sin(t / 2) * (s / 14) >> 14;
    if (from > 0)
        shade_under(x - s, y, s, s);
    if (from + 1 < LAST)
        shade_under(x, y, s, s);
    show(from * 2, x, y, s, s, 0, true, 256 - (t > 128 ? (t - 128) / 2 : 0));
    show(from * 2 + 3, x, y, s, s, 0, false, 256 - (t < 128 ? (128 - t) / 2 : 0));
    if (t < 128)
        show(from * 2 + 1, x, y, s, wide, lift, false, 256 - t / 2);
    else
        show(from * 2 + 2, x, y, s, wide, lift, true, 256 - (256 - t) / 3);
}

static void turn(int to)
{
    wanted = MIN(MAX(to, 0), LAST);
    if (going || wanted == at)
        return;
    going = wanted > at ? 1 : -1, since = TickCount();
    app_sound(200 + (at & 1));
    app_dirty = true;
}
static void tick(void)
{
    if (!begun) {                       /* where there is room, its pages are their own size */
        Rect s, r;
        begun = true;
        app_screen(&s), app_window_is(&r);
        int w = PAGE * 2 + MARGIN * 2, h = PAGE + MARGIN * 2;
        if (s.right >= w + 16 && s.bottom >= h + 60) {
            r.left = (int16_t)((s.right - w) / 2), r.right = (int16_t)(r.left + w);
            r.top = (int16_t)(46 + (s.bottom - 56 - h) / 3), r.bottom = (int16_t)(r.top + h);
            app_window_to(&r);
        }
    }
    if (!going)
        return;
    app_dirty = true;
    if (progress() >= 256) {
        int to = wanted;
        at += going, going = 0;
        turn(to);                       /* and the next, if it was to go further */
    }
}

/* On the contents page, the line that is pointed at: the opening it is about, or -1. */
static int line_at(int x, int y)
{
    static const uint8_t page[9] = { 3, 4, 5, 6, 7, 8, 10, 12, 14 };
    int s = side(), px = (x - (middle(at, s) - s)) * PAGE / s, py = (y - (app->h - s) / 2) * PAGE / s;
    int k = (py - 241) / 27;
    return at == 1 && !going && px >= 30 && px < 290 && py >= 241 && k < 9 ? page[k] / 2 : -1;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    int k = line_at(x, y), s = side();
    if (k >= 0 && k != at)
        turn(k);
    else if (going)
        turn(wanted + (x < app->w / 2 ? -1 : 1));
    else if (at == LAST || (at && x < middle(at, s)))
        turn(at - 1);
    else
        turn(at + 1);
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    int from = going ? wanted : at;
    if (ch == 29 || ch == 31 || ch == ' ' || ch == 13 || ch == 12)
        turn(from + 1);
    else if (ch == 28 || ch == 30 || ch == 8 || ch == 11)
        turn(from - 1);
    else if (ch == 1)
        turn(0);
    else if (ch == 4)
        turn(LAST);
}
static void wheel(int x, int y, int n) { (void)x, (void)y; if (!going && n) turn(at + (n > 0 ? 1 : -1)); }
static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_GO);
    (at < LAST ? EnableItem : DisableItem)(m, I_NEXT);
    (at > 0 ? EnableItem : DisableItem)(m, I_BACK);
}
static void command(int menu, int item)
{
    int from = going ? wanted : at;
    if (menu == M_FILE)
        app_quit = true;
    else if (menu == M_GO)
        turn(item == I_NEXT ? from + 1 : item == I_BACK ? from - 1 : item == I_COVER ? 0 : item == I_CONTENTS ? 1 : LAST);
}
static void resized(void) { let_go(); }

int main(void)
{
    static struct app a = { .name = "VECTOR Booklet", .creator = FOUR_CC('N', 'f', 'V', 'B'), .w = W0, .h = H0, .period = 1, .tick = tick, .draw = draw,
                            .press = press, .key = key, .menus = menus, .command = command, .wheel = wheel, .fit = FIT_FLOW, .minw = 500, .minh = 280, .resized = resized };
    return app_run(&a);
}
