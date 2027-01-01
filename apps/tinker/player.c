/*
 * Tinker's player (1.0; original code): an app that was made with Tinker,
 * in a window of its own. Tinker uses it for Run; and an app saved with
 * Save as Application is Tinker's own program with the project in its
 * resource fork, which starts here and never shows the maker.
 */
#define FM_PATH_MAX_ 512
static bool closing;                    /* questions are still asked while it ends */
static bool same_site(const char *a, const char *b) { return !strcmp(a, b); }
static int64_t fetch_now(void) { return NFClockUTC(); }
/* (an app keeps no cookies) */
static bool for_secret;
static void cookie_set(const struct bw_url *u, const char *s, int n, int64_t now) { (void)u, (void)s, (void)n, (void)now; }
static void cookies_for(const struct bw_url *u, bool cross, int64_t now, char *out, int cap) { (void)u, (void)cross, (void)now, (void)cap; out[0] = 0; }
#include "apps/browser/fetch.h"

enum { RM_APPLE = 500, RM_FILE, RM_EDIT, RM_OWN };     /* menus */
static struct {
    bool on, alone;                     /* alone: a saved app */
    bool dirty, stop, busy;             /* busy: its code is running */
    WindowPtr win;
    struct canvas c, paper;             /* what shows; what it has drawn behind the things */
    bool papered;
    int page, focus, hot;               /* hot: the thing the button went down on; -1 the window */
    bool in;                            /* the pointer is still over it */
    int mx, my, grab;
    uint32_t start, last, blinked;
    uint32_t due[64];
    char key[16];
    bool menus;                         /* its menus are in the menu bar */
    struct { uint8_t what; int16_t x, y; uint16_t ch, vk, mods; uint32_t when; } q[24];        /* what happened meanwhile */
    int nq;
} R;
static struct ed_text r_ed;
static char r_buf[60002];
static struct tl_error r_error;
static void r_failed(void);             /* the maker shows where; a saved app says so */
static void r_print(const char *s);
static void r_open(void);
static void r_close(void);

/* ---- pictures from files ---- */
static struct { char path[256]; int32_t ref; NFPictureInfo info; uint32_t used; } pf[8];
static int pf_open(const char *path)
{
    static uint32_t clock;
    int at = 0;
    for (int i = 0; i < (int)ARRAY_SIZE(pf); i++) {
        if (pf[i].path[0] && !strcmp(pf[i].path, path)) {
            pf[i].used = ++clock;
            return pf[i].ref > 0 ? i : -1;
        }
        if (pf[i].used < pf[at].used)
            at = i;
    }
    if (pf[at].ref > 0)
        NFClosePicture(pf[at].ref);
    FSSpec f;
    ksnprintf(pf[at].path, sizeof pf[at].path, "%s", path);
    pf[at].used = ++clock;
    pf[at].ref = NFPathToSpec(path, &f) == noErr ? NFOpenPicture(&f, &pf[at].info) : -1;
    return pf[at].ref > 0 ? at : -1;
}

/* ---- painting things ---- */
static uint32_t shade(uint32_t c, int by) { return cv_mix(c, by < 0 ? 0x000000 : 0xffffff, ABS(by)); }
static bool dark(uint32_t c) { return (c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255) < 1280; }
static void draw_pic(const struct pic *p, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    int x0 = MAX(x, 0), x1 = MIN(x + w, cv->w), y0 = MAX(y, 0), y1 = MIN(y + h, cv->h);
    static uint32_t pal[P_COLOURS + 1];
    if (!pal[7])
        for (int i = 1; i <= P_COLOURS; i++)
            pal[i] = __builtin_bswap32(p_palette[i]);
    for (int yy = y0; yy < y1; yy++) {
        const uint8_t *s = p->px + (int64_t)(yy - y) * p->h / h * p->w;
        uint32_t *d = cv_px + yy * cv->w;
        uint32_t step = (uint32_t)(((int64_t)p->w << 16) / w), at = (uint32_t)(((int64_t)(x0 - x) * p->w << 16) / w);
        for (int xx = x0; xx < x1; xx++, at += step) {
            int k = s[MIN((int)(at >> 16), p->w - 1)];
            if (k)
                d[xx] = pal[k];
        }
    }
}
static void draw_picture(const char *name, int x, int y, int w, int h)
{
    int i = p_pic(name, (int)strlen(name));
    if (i >= 0) {
        draw_pic(&P.pic[i], x, y, w, h);
        return;
    }
    if (name[0] && (i = pf_open(name)) >= 0) {
        int l = MAX(x, 0), t = MAX(y, 0), r = MIN(x + w, cv->w), b = MIN(y + h, cv->h);
        if (r > l && b > t)
            NFShowPicture(pf[i].ref, 0, w, h, l - x, t - y, r - l, b - t, cv_px + t * cv->w + l, cv->w);
        return;
    }
    cv_rect(x, y, w, h, 0xb0b0bc);
    cv_rect(x + 1, y + 1, w - 2, h - 2, 0xeeeef4);
}
static void thing_font(const struct thing *t) { use_font(t->serif ? 20 : kFontSans, t->size, t->bold ? 1 : 0); }
static int list_row(const struct thing *t) { return t->size * 5 / 4 + 6; }
static int text_lines(const char *s, int n, int w)
{
    int k = 1, end;
    for (int f = 0; (f = ed_next(s, n, f, w, ww, &end)) >= 0;)
        k++;
    return k;
}
static int thing_rows(const struct thing *t)   /* lines in it, and how many fit; in its font */
{
    return t->kind == K_LIST ? p_lines(p_str(t->text)) : text_lines(p_str(t->text), (int)strlen(p_str(t->text)), t->w - 24);
}
static int thing_fit(const struct thing *t) { return MAX(t->kind == K_LIST ? (t->h - 4) / list_row(t) : (t->h - 8) / lead, 1); }
static void draw_bar(const struct thing *t, int x, int y, int rows, int fit)
{
    if (rows <= fit)
        return;
    int h = t->h - 4, k = MAX(h * fit / rows, 16), at = (h - k) * t->top / MAX(rows - fit, 1);
    cv_rect(x + t->w - 14, y + 2, 12, h, 0xe6e6ec);
    cv_box(x + t->w - 13, y + 2 + at, 10, k, 4, 0xb4b4c0, 0x9a9aa8);
}
static void draw_thing(const struct thing *t, bool down, const struct ed_text *e)
{
    int x = (int)(t->x >= 0 ? t->x / PT : -((-t->x + PT - 1) / PT)), y = (int)(t->y >= 0 ? t->y / PT : -((-t->y + PT - 1) / PT)), w = t->w, h = t->h;
    if (x >= cv->w || y >= cv->h || x + w <= 0 || y + h <= 0)
        return;
    uint32_t ink = t->off ? 0x9a9aa2 : t->ink;
    bool clear = t->colour == 0xff000000;
    const char *s = p_str(t->text);
    if (t->kind != K_BOX && t->kind != K_OVAL && t->kind != K_PICTURE)
        thing_font(t);
    int base = y + (h - lead) / 2 + asc;
    switch (t->kind) {
    case K_BUTTON: {
        uint32_t c = t->off ? 0xdcdce0 : clear ? 0xf0f0f4 : t->colour;
        if (!clear) {
            cv_box(x, y, w, h, MIN(7, h / 3), t->off ? 0xa0a0a8 : shade(c, -150), t->off ? 0xa0a0a8 : shade(c, -190));
            cv_box(x + 1, y + 1, w - 2, h - 2, MIN(6, h / 3), down ? shade(c, -90) : shade(c, 170), down ? shade(c, -40) : shade(c, -50));
            cv_box(x + 2, y + 2, w - 4, h - 4, MIN(5, h / 3), down ? shade(c, -70) : shade(c, 70), down ? shade(c, -30) : shade(c, -16));
        } else if (down) {
            cv_box(x, y, w, h, MIN(7, h / 3), 0xd0d0da, 0xd0d0da);
        }
        int n = (int)strlen(s), tall = text_lines(s, n, w - 8) * lead;
        draw_words(s, x + 4, y + MAX((h - tall) / 2, 1), w - 8, h, t->centred, false, ink, NULL, 0);
        break;
    }
    case K_WORDS:
        if (!clear && t->colour != 0xffffff)
            cv_rect(x, y, w, h, t->colour);
        draw_words(s, x + 2, y + 1, w - 4, h, t->centred, false, ink, NULL, 0);
        break;
    case K_FIELD:
    case K_TEXT: {
        cv_rect(x, y, w, h, e ? 0x3a5ab8 : 0x74747e);
        cv_rect(x + 1, y + 1, w - 2, h - 2, clear ? 0xffffff : t->off ? 0xececf0 : t->colour);
        if (t->kind == K_TEXT) {
            int fit = thing_fit(t);
            draw_words(s, x + 6, y + 4, w - 24, fit * lead, t->centred, false, ink, e, t->top);
            draw_bar(t, x, y, thing_rows(t), fit);
            break;
        }
        int n = (int)strlen(s), skip = 0, at = e ? MIN(e->at, n) : 0;
        while (skip < at && ww(s + skip, at - skip) > w - 14)
            skip++;
        int fit = 0;
        while (skip + fit < n && ww(s + skip, fit + 1) <= w - 10)
            fit++;
        int x0 = t->centred && !skip ? x + (w - ww(s, fit)) / 2 : x + 5, y0 = y + (h - lead) / 2;
        if (e && e->at != e->from) {
            int a = MAX(MIN(e->at, e->from), skip), b = MIN(MAX(e->at, e->from), skip + fit);
            if (b > a)
                cv_rect(x0 + ww(s + skip, a - skip), y0, ww(s + a, b - a), lead, 0xa9c4f5);
        }
        static char line[402];
        fit = MIN(fit, 400);
        memcpy(line, s + skip, (size_t)fit);
        line[fit] = 0;
        cv_text(x0, base, line, ink);
        if (e && e->at == e->from && blink)
            cv_rect(x0 + ww(s + skip, at - skip), y0 + 1, 2, lead - 2, 0x2a50c8);
        break;
    }
    case K_TICK: {
        int yy = y + h / 2 - 7;
        cv_box(x, yy, 14, 14, 3, 0x50505c, 0x40404a);
        cv_box(x + 1, yy + 1, 12, 12, 2, down ? 0xc4c4ce : 0xffffff, down ? 0xb8b8c4 : 0xececf2);
        if (tl_true(t->value)) {
            cv_stroke(x + 3, yy + 6, x + 6, yy + 10, 40, t->off ? 0x9a9aa2 : 0x2a48b0);
            cv_stroke(x + 6, yy + 10, x + 13, yy + 1, 40, t->off ? 0x9a9aa2 : 0x2a48b0);
        }
        cv_text(x + 20, base, s, ink);
        break;
    }
    case K_POPUP: {
        int n = 0;
        const char *l = p_line(s, (int)tl_int(t->value), &n);
        cv_box(x, y, w, h, 6, 0x5a5a66, 0x44444e);
        cv_box(x + 1, y + 1, w - 2, h - 2, 5, down ? 0xd0d0da : 0xffffff, down ? 0xb8b8c4 : 0xd8d8e0);
        char b[100];
        n = l && t->value.m > 0 ? MIN(n, 98) : 0;
        if (n)
            memcpy(b, l, (size_t)n);
        while (n && ww(b, n) > w - 32)
            n--;
        b[n] = 0;
        cv_text(x + 9, base, b, ink);
        for (int i = 0; i < 4; i++) {
            cv_rect(x + w - 18 + i, y + h / 2 - 2 - i, 8 - i * 2, 1, ink);
            cv_rect(x + w - 18 + i, y + h / 2 + 2 + i, 8 - i * 2, 1, ink);
        }
        break;
    }
    case K_LIST: {
        int row = list_row(t), fit = thing_fit(t), rows = thing_rows(t), n;
        cv_rect(x, y, w, h, e ? 0x3a5ab8 : 0x74747e);
        cv_rect(x + 1, y + 1, w - 2, h - 2, clear ? 0xffffff : t->colour);
        const char *l = p_line(s, t->top + 1, &n);
        for (int i = 0; l && i < fit; i++) {
            bool now = tl_int(t->value) == t->top + i + 1;
            if (now)
                cv_rect(x + 2, y + 2 + i * row, w - 4 - (rows > fit ? 12 : 0), row, 0x3a62c8);
            char b[200];
            int k = MIN(n, 198);
            memcpy(b, l, (size_t)k);
            while (k && ww(b, k) > w - 14 - (rows > fit ? 12 : 0))
                k--;
            b[k] = 0;
            cv_text(x + 7, y + 2 + i * row + 3 + asc, b, now ? 0xffffff : ink);
            l += n;
            l = *l == '\n' && l[1] ? l + 1 : NULL;
            for (n = 0; l && l[n] && l[n] != '\n';)
                n++;
        }
        draw_bar(t, x, y, rows, fit);
        break;
    }
    case K_SLIDER:
    case K_BAR: {
        val span = tl_add(t->hi, t->lo, true), up = tl_add(p_within(t, t->value), t->lo, true);
        int64_t sp = MAX(tl_scaled(span, 3), 1), u = MIN(MAX(tl_scaled(up, 3), 0), sp);
        uint32_t c = clear ? 0x8c8c98 : t->off ? 0xb8b8c2 : t->colour;
        if (t->kind == K_BAR) {
            int fill = (int)((w - 2) * u / sp);
            cv_box(x, y, w, h, MIN(5, h / 2), 0x5a5a66, 0x6a6a76);
            cv_box(x + 1, y + 1, w - 2, h - 2, MIN(4, h / 2), 0xd8d8e0, 0xf6f6fa);
            if (fill > 1)
                cv_box(x + 1, y + 1, fill, h - 2, MIN(4, MIN(h, fill) / 2), shade(c, 80), shade(c, -30));
        } else {
            int k = 7 + (int)((w - 14) * u / sp);
            cv_box(x + 2, y + h / 2 - 3, w - 4, 6, 3, 0x8a8a96, 0xc0c0ca);
            if (k > 8)
                cv_box(x + 3, y + h / 2 - 2, k - 3, 4, 2, c, shade(c, 60));
            cv_box(x + k - 7, y + h / 2 - 9, 14, 18, 5, 0x50505c, 0x3c3c46);
            cv_box(x + k - 6, y + h / 2 - 8, 12, 16, 4, down ? 0xd0d0da : 0xffffff, down ? 0xb4b4c0 : 0xcacad4);
        }
        break;
    }
    case K_PICTURE: draw_picture(s, x, y, w, h); break;
    case K_BOX:
    case K_OVAL:
        if (!clear) {
            if (t->kind == K_BOX) {
                cv_rect(x, y, w, h, t->colour);
            } else {
                cv_begin();
                cv_ellipse(x * 16 + w * 8, y * 16 + h * 8, w * 8, h * 8);
                cv_fill(t->colour, t->colour);
            }
        }
        if (s[0]) {
            thing_font(t);
            int tall = text_lines(s, (int)strlen(s), w - 8) * lead;
            draw_words(s, x + 4, y + (h - tall) / 2, w - 8, h, true, false, ink, NULL, 0);
        }
        break;
    }
}

/* ---- a question in a window of its own; which button, -1: none (Escape) ---- */
static struct { WindowPtr win; struct canvas c; } bx;
static bool r_pump(uint32_t wait, EventRecord *e);
static int box(const char *text, char *in, int cap, const char *const *b, int n, const struct pic *art)
{
    int bw[8], bxx[8], need = 40, down = -1, got = -2;
    struct canvas *was = cv;
    n = MIN(n, 8);
    use_font(kFontSans, 12, 0);
    for (int i = 0; i < n; i++) {
        bw[i] = MIN(MAX(ww(b[i], (int)strlen(b[i])) + 28, 72), 260);
        need += bw[i] + 12;
    }
    int w = MIN(MAX(420, need), 960), left = art ? 84 : 24;
    use_font(kFontSans, 14, 0);
    int len = (int)strlen(text), h = MAX(MIN(text_lines(text, len, w - left - 24), 24) * lead, art ? 48 : 0) + 78 + (in ? 36 : 0);
    if (!cv_new(&bx.c, w, h))
        return -1;
    for (int i = n - 1, x = w - 20; i >= 0; i--) {
        bxx[i] = x -= bw[i];
        x -= 12;
    }
    GrafPtr wm;
    Rect s;
    GetWMgrPort(&wm);
    SetPort(wm);
    GetPortRect(&s);
    int l = (s.right - s.left - w) / 2, t = MAX((s.bottom - s.top - h) / 3, 50);
    Rect r = { (int16_t)t, (int16_t)l, (int16_t)(t + h), (int16_t)(l + w) };
    bx.win = NewCWindow(0, &r, (const uint8_t *)"\0", true, dBoxProc, kFirstWindowOfClass, false, 0);
    if (!bx.win) {
        NFDisposeGWorld(bx.c.gw);
        cv_use(was);
        return -1;
    }
    struct app_field f = { in, cap, 1000 };
    bool draw = true;
    while (got == -2) {
        if (draw) {
            cv_use(&bx.c);
            cv_rect(0, 0, w, h, 0xe8e8ee);
            use_font(kFontSans, 14, 0);
            if (art)
                draw_pic(art, 20, 16, 48, 48);
            draw_words(text, left, 14, w - left - 24, h - 70, false, false, 0x1c1c24, NULL, 0);
            use_font(kFontSans, 12, 0);
            if (in)
                app_field_draw(&f, 22, h - 80, w - 44, 26, true);
            for (int i = 0; i < n; i++) {
                int y = h - 38;
                if (i == n - 1)
                    cv_box(bxx[i] - 3, y - 3, bw[i] + 6, 30, 9, 0x4a4a58, 0x33333f);
                cv_box(bxx[i], y, bw[i], 24, 6, 0x3a3a44, 0x24242c);
                cv_box(bxx[i] + 1, y + 1, bw[i] - 2, 22, 5, down == i ? 0x9a9aa6 : 0xfafafc, down == i ? 0xb0b0ba : 0xcfcfd8);
                cv_centre(bxx[i] + bw[i] / 2, y + 16, b[i], 0x1c1c24);
            }
            SetPort(bx.win);
            Rect to = { 0, 0, (int16_t)h, (int16_t)w };
            cv_show(&bx.c, &to, &to);
            draw = false;
        }
        EventRecord e;
        if (!r_pump(20, &e)) {
            got = -1;
        } else if (e.what == updateEvt && (WindowPtr)e.message == bx.win) {
            draw = true;
        } else if ((e.what == keyDown || e.what == autoKey) && !(e.modifiers & cmdKey)) {
            int c = (int)(e.message & charCodeMask);
            if (c == 13 || c == 3)
                got = n - 1;
            else if (c == 27)
                got = -1;
            else if (in)
                draw |= app_field_key(&f, c);
        } else if (e.what == mouseDown) {
            Point p = e.where;
            SetPort(bx.win);
            GlobalToLocal(&p);
            for (int i = 0; i < n; i++)
                if (p.h >= bxx[i] && p.h < bxx[i] + bw[i] && p.v >= h - 38 && p.v < h - 14)
                    down = i;
            draw = down >= 0;
        } else if (e.what == mouseUp && down >= 0) {
            Point p = e.where;
            SetPort(bx.win);
            GlobalToLocal(&p);
            if (p.h >= bxx[down] && p.h < bxx[down] + bw[down] && p.v >= h - 38 && p.v < h - 14)
                got = down;
            down = -1;
            draw = true;
        }
    }
    DisposeWindow(bx.win);
    bx.win = 0;
    NFDisposeGWorld(bx.c.gw);
    cv_use(was);
    app_dirty = R.dirty = true;
    return got;
}
static void tell(const char *s)
{
    static const char *const ok[] = { "OK" };
    box(s, NULL, 0, ok, 1, NULL);
}

/* ---- the window ---- */
static bool r_shown(const struct thing *t) { return t->kind && !t->hidden && (!t->page || t->page == R.page); }
static void r_paint(void)
{
    struct canvas *was = cv;
    cv_use(&R.c);
    if (R.papered)
        cv_blit(&R.paper, 0, 0, P.w, P.h, 0, 0, -1);
    else
        cv_rect(0, 0, P.w, P.h, P.back);
    for (int i = 0; i < P.norder; i++) {
        const struct thing *t = &P.t[P.order[i]];
        if (r_shown(t))
            draw_thing(t, R.hot == P.order[i] && R.in, R.focus == P.order[i] ? &r_ed : NULL);
    }
    R.dirty = false;
    SetPort(R.win);
    Rect r = { 0, 0, (int16_t)P.h, (int16_t)P.w };
    cv_show(&R.c, &r, &r);
    if (was)
        cv_use(was);
}
static void p_changed(int id)
{
    R.dirty = true;
    if (R.on && id == R.focus && P.t[id].text.t == T_TEXT && P.t[id].text.s->s != r_ed.s) {     /* its words were set while it is typed in */
        ksnprintf(r_buf, sizeof r_buf, "%s", p_str(P.t[id].text));
        if (strcmp(r_ed.s, r_buf) || r_ed.n != (int)strlen(r_buf))
            ed_begin(&r_ed, r_buf, sizeof r_buf);
    }
}
static void r_focus(int id)
{
    R.focus = id && (P.t[id].kind == K_FIELD || P.t[id].kind == K_TEXT) && !P.t[id].off ? id : 0;
    if (R.focus) {
        ksnprintf(r_buf, sizeof r_buf, "%s", p_str(P.t[id].text));
        ed_begin(&r_ed, r_buf, sizeof r_buf);
    }
    blink = true;
    R.blinked = TickCount();
    R.dirty = true;
}
static bool r_menus_in;
static void r_menus(bool in)            /* its own menus in the menu bar, or out */
{
    static MenuHandle own[4 + TL_MENUS];
    static int nown;
    uint8_t s[256];
    if (in == r_menus_in)
        return;
    r_menus_in = in;
    ClearMenuBar();
    for (int i = 0; i < nown; i++)
        DisposeMenu(own[i]);
    nown = 0;
    if (!in)
        return;
    char t[80];
    MenuHandle m = own[nown++] = NewMenu(RM_APPLE, (const uint8_t *)"\001\024");
    ksnprintf(t, sizeof t, "About %s\xc9", P.title);
    AppendMenu(m, nf_pstr(s, "x"));
    SetMenuItemText(m, 1, nf_pstr(s, t));
    int file = -1;
    for (int i = 0; i < tl_menus(); i++)
        if (!strcmp(tl_menu(i, 0), "File"))
            file = i;
    m = own[nown++] = NewMenu(RM_FILE, nf_pstr(s, "File"));
    bool typing = false;
    for (int i = 1; i <= P.n; i++)
        typing |= P.t[i].kind == K_FIELD || P.t[i].kind == K_TEXT;
    if (typing) {
        MenuHandle ed = own[nown++] = NewMenu(RM_EDIT, nf_pstr(s, "Edit"));
        AppendMenu(ed, nf_pstr(s, "Cut/X;Copy/C;Paste/V;(-;Select All/A"));
    }
    for (int i = 0; i < tl_menus(); i++) {
        MenuHandle to = i == file ? m : (own[nown++] = NewMenu((int16_t)(RM_OWN + i), nf_pstr(s, tl_menu(i, 0))));
        for (int k = 1; tl_menu(i, k); k++) {
            ksnprintf(t, sizeof t, "%s", tl_menu(i, k));
            int n = (int)strlen(t), cmd = 0;
            if (n > 2 && t[n - 2] == '/') {
                cmd = t[n - 1];
                t[n - 2] = 0;
            }
            AppendMenu(to, nf_pstr(s, !strcmp(t, "-") ? "(-" : "x"));
            if (strcmp(t, "-"))
                SetMenuItemText(to, (int16_t)k, nf_pstr(s, t));
            if (cmd)
                SetItemCmd(to, (int16_t)k, (int16_t)(cmd >= 'a' && cmd <= 'z' ? cmd - 32 : cmd));
        }
    }
    if (file >= 0)
        AppendMenu(m, nf_pstr(s, "(-"));
    AppendMenu(m, nf_pstr(s, "Quit/Q"));
    for (int i = 0; i < nown; i++)
        InsertMenu(own[i], 0);
    DrawMenuBar();
}

/* ---- running its code ---- */
static void r_ran(int how)
{
    R.busy = false;
    if (how == TL_WRONG)
        r_failed();
    else if (how == TL_STOPPED)
        R.stop = true;
}
static bool r_do(int ev, int thing, const char *item)          /* false: it has nothing for that */
{
    if (R.busy || R.stop)
        return true;
    R.busy = true;
    int how = tl_event(ev, thing, item, &r_error);
    if (how == TL_NONE && thing)
        how = tl_event(ev, 0, item, &r_error);
    r_ran(how);
    return how != TL_NONE;
}

static int64_t kept_at = -1;            /* what `save` keeps: a list, in a file of the app's own */
static val kept;
static void kept_name(char *b, int cap)
{
    ksnprintf(b, (size_t)cap, "%s Data", P.title);
    for (char *p = b; *p; p++)
        if (*p == '/' || *p == ':')
            *p = '-';
}
static void kept_load(void)
{
    if (kept_at >= 0)
        return;
    kept_at = 0;
    kept = (val){ .t = T_NOTHING };
    char name[80];
    kept_name(name, sizeof name);
    const int cap = 1 << 20;
    char *b = tl_get((size_t)cap);
    int32_t n = b ? app_load(name, b, cap) : -1;
    if (n > 0)
        tl_fromjson(b, n, &kept);
    if (b)
        tl_free(b);
    if (kept.t != T_LIST) {
        tl_drop(&kept);
        kept = tl_newlist();
    }
}

static struct fetch *web;               /* one at a time */
static char *web_got;
static int web_n;
static char web_why[200];
enum { WEB_MOST = 2000000 };
static bool web_headed(struct fetch *f) { (void)f; return true; }
static bool web_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    n = MIN(n, WEB_MOST - web_n);
    memcpy(web_got + web_n, d, (size_t)n);
    web_n += n;
    return web_n < WEB_MOST;
}
static int to_roman(char *s, int n)     /* UTF-8, if that is what it is, in place; its new length */
{
    int k = 0;
    for (int pass = 0; pass < 2; pass++) {
        k = 0;
        for (int i = 0; i < n;) {
            uint8_t c = (uint8_t)s[i];
            int more = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : -1;
            uint32_t u = more <= 0 ? c : more == 1 ? c & 31u : more == 2 ? c & 15u : c & 7u;
            if (more < 0 || i + more >= n + (more == 0))
                return n;               /* (then it is Mac Roman already) */
            for (int j = 1; j <= more; j++) {
                if ((s[i + j] & 0xc0) != 0x80)
                    return n;
                u = u << 6 | (uint32_t)(s[i + j] & 63);
            }
            i += more + 1;
            if (pass) {
                char o[8];
                int m = u == 0xfeff ? 0 : more ? tk_put_roman(o, u) : 1;
                if (!more)
                    o[0] = (char)(u ? u : ' ');
                m = MIN(m, more + 1);
                memcpy(s + k, o, (size_t)m);
                k += m;
            }
        }
    }
    return k;
}

static bool path_of(val v, char *path, int cap)        /* "Documents/Notes" is on the start-up disk */
{
    val s = tl_astext(v);
    if (!s.t)
        return false;
    ksnprintf(path, (size_t)cap, "%s%s", s.s->s[0] == '/' ? "" : "/boot/", s.s->s);
    tl_drop(&s);
    return true;
}
static uint32_t r_colour(val *a, int n, int i, uint32_t none)
{
    return i < n ? p_needcolour(a[i]) : none;
}
static int r_num(val v) { return (int)clampi(tl_int(tl_needs(v)), -30000, 30000); }
static bool r_paper(void)               /* draw on it from here on */
{
    if (!R.papered) {
        if (!R.paper.gw && !cv_new(&R.paper, P.w, P.h)) {
            tl_wrong("There isn't enough memory to draw.");
            return false;
        }
        cv_use(&R.paper);
        cv_rect(0, 0, P.w, P.h, P.back);
        R.papered = true;
    }
    cv_use(&R.paper);
    R.dirty = true;
    return true;
}

static const struct { const char *name; uint8_t vk; } vks[] = {
    { "a", 0 }, { "s", 1 }, { "d", 2 }, { "f", 3 }, { "h", 4 }, { "g", 5 }, { "z", 6 }, { "x", 7 }, { "c", 8 }, { "v", 9 }, { "b", 11 }, { "q", 12 },
    { "w", 13 }, { "e", 14 }, { "r", 15 }, { "y", 16 }, { "t", 17 }, { "1", 18 }, { "2", 19 }, { "3", 20 }, { "4", 21 }, { "6", 22 }, { "5", 23 },
    { "9", 25 }, { "7", 26 }, { "8", 28 }, { "0", 29 }, { "o", 31 }, { "u", 32 }, { "i", 34 }, { "p", 35 }, { "return", 36 }, { "l", 37 }, { "j", 38 },
    { "k", 40 }, { "n", 45 }, { "m", 46 }, { "tab", 48 }, { "space", 49 }, { "delete", 51 }, { "escape", 53 }, { "shift", 56 }, { "option", 58 },
    { "control", 59 }, { "left", 123 }, { "right", 124 }, { "down", 125 }, { "up", 126 },
};
static bool key_is_down(val v)
{
    KeyMap k;
    if (v.t != T_TEXT && v.t != T_NUM)
        return false;
    val s = tl_astext(v);
    int vk = -1;
    for (int i = 0; s.t && i < (int)ARRAY_SIZE(vks); i++)
        if (tl_is(s.s->s, s.s->n, vks[i].name))
            vk = vks[i].vk;
    if (vk < 0)
        tl_wrong("I don't know a key called %s. Try \"a\", \"left\", \"space\" or \"return\".", tl_short(v));
    tl_drop(&s);
    if (vk < 0 || FrontWindow() != R.win)
        return false;
    GetKeys(k);
    return ((const uint8_t *)k)[vk >> 3] >> (vk & 7) & 1;
}

static const char *const sound_name[] = { "ding", "pop", "boop", "chime", "tada", "buzz", "splash", "quack", "drum", "click" };
static bool r_play(const char *s)
{
    for (int i = 0; i < (int)ARRAY_SIZE(sound_name); i++)
        if (tl_same(s, (int)strlen(s), sound_name[i], (int)strlen(sound_name[i]))) {
            app_sound(300 + i);
            return true;
        }
    return false;
}
static SndChannelPtr synth;
static void r_note(val which, int ms)
{
    int midi = -1;
    val hz;
    if (tl_isnum(which, &hz)) {
        int64_t f = tl_scaled(hz, 3), a = 8176;         /* note 0 is 8.176 Hz; each is 1.05946 times the one before */
        for (midi = 0; midi < 127 && a * 1029302 / 1000000 < f; midi++)
            a = a * 1059463 / 1000000;
    } else if (which.t == T_TEXT) {
        static const int8_t of[7] = { 9, 11, 0, 2, 4, 5, 7 };
        const char *s = which.s->s;
        int c = tl_low((uint8_t)s[0]), i = 1;
        if (c >= 'a' && c <= 'g') {
            midi = 60 + of[c - 'a'];
            for (; s[i] == '#' || s[i] == 'b'; i++)
                midi += s[i] == '#' ? 1 : -1;
            if (tl_digit((uint8_t)s[i]))
                midi += (s[i] - '4') * 12;
        } else if (tl_same(s, which.s->n, "rest", 4)) {
            midi = -2;
        }
    }
    if (midi == -1) {
        tl_wrong("I don't know the note %s. Try \"C4\", \"F#5\", \"rest\" or a number such as 440.", tl_short(which));
        return;
    }
    if (!synth && SndNewChannel(&synth, squareWaveSynth, 0, 0) != noErr)
        return;
    int half = (int)clampi(ms * 2, 2, 32000);
    SndCommand t = { timbreCmd, 60, 0 }, c = { midi < 0 ? restCmd : freqDurationCmd, (int16_t)half, midi < 0 ? 0 : (int32_t)clampi(midi, 1, 127) };
    SndDoCommand(synth, &t, true);
    SndDoCommand(synth, &c, true);
}

/* Seconds since 1904 as year, month (1 on), day, weekday (0 Monday). */
static void when(uint32_t s, int *y, int *m, int *d, int *wd)
{
    static const uint8_t len[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int days = (int)(s / 86400);
    *wd = (days + 4) % 7;               /* 1 January 1904 was a Friday */
    for (*y = 1904;; ++*y) {
        int n = *y % 4 ? 365 : 366;
        if (days < n)
            break;
        days -= n;
    }
    for (*m = 0;; ++*m) {
        int n = len[*m] + (*m == 1 && *y % 4 == 0);
        if (days < n)
            break;
        days -= n;
    }
    ++*m;
    *d = days + 1;
}
static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *const weekdays[] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };

static bool r_wait(int64_t ticks, bool (*done)(void))
{
    uint32_t from = TickCount();
    while ((int64_t)(TickCount() - from) < ticks && !(done && done())) {
        EventRecord e;
        if (!r_pump(1, &e))
            return false;
    }
    return true;
}
static bool web_over(void)
{
    for (int i = 0; i < 4 && F_BUSY(web); i++)
        fetch_step(web);
    return !F_BUSY(web);
}

void tl_do(const char *name, int id, val *a, int n, val *out)
{
    (void)id;
    char b[700], path[FM_PATH_MAX_ + 8];
    static const char *const ok[] = { "Cancel", "OK" };
#define IS(k) (!strcmp(name, (k)))
    if (p_do(name, a, n, out))
        return;
    if (IS("message")) {
        tl_show(a[0], b, sizeof b);
        tell(b);
    } else if (IS("print")) {
        int k = 0;
        for (int i = 0; i < n && k < (int)sizeof b - 20; i++) {
            if (i)
                b[k++] = ' ';
            k += tl_show(a[i], b + k, (int)sizeof b - k);
            k = MIN(k, (int)sizeof b - 1);
        }
        b[n ? k : 0] = 0;
        r_print(b);
    } else if (IS("ask")) {
        char in[256] = "";
        tl_show(a[0], b, sizeof b);
        if (n > 1)
            tl_show(a[1], in, sizeof in);
        if (box(b, in, sizeof in, ok, 2, NULL) == 1)
            *out = tl_str(in);
    } else if (IS("choose")) {
        static char words[7][60];
        const char *list[7];
        int k = 0;
        if (n == 2 && a[1].t == T_LIST) {
            for (; k < a[1].l->n && k < 7; k++)
                tl_show(a[1].l->v[k], words[k], 60), list[k] = words[k];
        } else {
            for (; k < n - 1 && k < 7; k++)
                tl_show(a[k + 1], words[k], 60), list[k] = words[k];
        }
        tl_show(a[0], b, sizeof b);
        int got = k ? box(b, NULL, 0, list, k, NULL) : -1;
        if (got >= 0)
            *out = tl_str(list[got]);
    } else if (IS("say")) {
        tl_show(a[0], b, sizeof b);
        NFSpeak(b, -1, 0);
    } else if (IS("play")) {
        tl_show(a[0], b, 60);
        if (!r_play(b))
            tl_wrong("I have no sound called %s. There are ding, pop, boop, chime, tada, buzz, splash, quack, drum and click.", tl_short(a[0]));
    } else if (IS("note")) {
        r_note(a[0], n > 1 ? (int)clampi(tl_scaled(tl_needs(a[1]), 3), 1, 16000) : 300);
    } else if (IS("focus")) {
        int t = p_needthing(a[0]);
        if (t)
            r_focus(t);
    } else if (IS("clear")) {
        uint32_t c = r_colour(a, n, 0, P.back);
        if (n && c != 0xff000000)
            P.back = c;
        if (R.papered && r_paper())
            cv_rect(0, 0, P.w, P.h, P.back);
        R.dirty = true;
    } else if (IS("draw_line") || IS("draw_box") || IS("draw_frame") || IS("draw_circle") || IS("draw_text") || IS("draw_picture")) {
        bool line = IS("draw_line"), box_ = IS("draw_box"), frame = IS("draw_frame"), ring = IS("draw_circle"), text = IS("draw_text");
        struct canvas *was = cv;
        int v[4] = { 0 }, first = text || IS("draw_picture") ? 1 : 0, nums = ring ? 3 : first ? 2 : 4;
        for (int i = 0; i < nums; i++)
            v[i] = r_num(a[first + i]);
        int next = first + nums;
        uint32_t c = next && (line || box_ || frame || ring || text) ? r_colour(a, n, next, 0) : 0;
        int wide = n > next + 1 ? r_num(a[next + 1]) : 1;
        if (L.how || c == 0xff000000 || !r_paper())
            return;
        if (line) {
            cv_stroke(v[0], v[1], v[2], v[3], (int)clampi(wide, 1, 400) * 16, c);
        } else if (box_) {
            cv_rect(v[0], v[1], v[2], v[3], c);
        } else if (frame) {
            int k = (int)clampi(wide, 1, 400);
            cv_rect(v[0], v[1], v[2], k, c);
            cv_rect(v[0], v[1] + v[3] - k, v[2], k, c);
            cv_rect(v[0], v[1], k, v[3], c);
            cv_rect(v[0] + v[2] - k, v[1], k, v[3], c);
        } else if (ring) {
            if (v[2] > 0)
                cv_disc(v[0], v[1], MIN(v[2], 2000), c, c);
        } else if (text) {
            tl_show(a[0], b, sizeof b);
            use_font(kFontSans, n > next + 1 ? (int)clampi(wide, 6, 127) : 12, 0);
            draw_words(b, v[0], v[1], 4000, 4000, false, false, c, NULL, 0);
        } else {
            int big = n > 3 ? r_num(a[3]) : 1;
            tl_show(a[0], b, 256);
            int i = p_pic(b, (int)strlen(b)), w = 0, h = 0;
            if (i >= 0)
                w = P.pic[i].w, h = P.pic[i].h;
            else if ((i = pf_open(b)) >= 0)
                w = pf[i].info.width, h = pf[i].info.height;
            else
                tl_wrong("There is no picture called %s.", tl_short(a[0]));
            if (w)
                draw_picture(b, v[0], v[1], w * MAX(big, 1), h * MAX(big, 1));
        }
        cv_use(was);
    } else if (IS("colour_at")) {
        int x = r_num(a[0]), y = r_num(a[1]);
        struct canvas *was = cv;
        uint32_t c = P.back;
        if (R.papered && x >= 0 && y >= 0 && x < P.w && y < P.h) {
            cv_use(&R.paper);
            c = cv_get(x, y) & 0xffffff;
            cv_use(was);
        }
        *out = p_colval(c);
    } else if (IS("save")) {
        kept_load();
        val k = tl_astext(a[0]);
        if (k.t && kept.t) {
            tl_put(kept, k.s->s, k.s->n, tl_copy(a[1], 20));
            val j = tl_tojson(kept);
            kept_name(path, 80);
            if (j.t && !app_save(path, j.s->s, j.s->n))
                tl_wrong("It couldn't be saved. (Is the disk full?)");
            tl_drop(&j);
        }
        tl_drop(&k);
    } else if (IS("load")) {
        kept_load();
        val k = tl_astext(a[0]);
        const val *v = k.t && kept.t ? tl_look(kept, k.s->s, k.s->n) : NULL;
        *out = v ? tl_copy(*v, 20) : n > 1 ? tl_keep(a[1]) : *out;
        tl_drop(&k);
    } else if (IS("read_file")) {
        FSSpec f;
        int16_t ref;
        int32_t len = 0;
        if (!path_of(a[0], path, FM_PATH_MAX_) || NFPathToSpec(path, &f) || FSpOpenDF(&f, fsRdPerm, &ref))
            return;
        char *t = NULL;
        if (!GetEOF(ref, &len) && len <= 2000000 && (t = tl_get((size_t)len + 1)) && (!FSRead(ref, &len, t) || len)) {
            len = to_roman(t, len);
            for (int i = 0; i < len; i++)
                t[i] = t[i] == '\r' && i + 1 < len && t[i + 1] == '\n' ? ' ' : t[i] == '\r' ? '\n' : t[i];
            *out = tl_textn(t, len);
        } else if (t && !len) {
            *out = tl_str("");
        }
        if (t)
            tl_free(t);
        FSClose(ref);
    } else if (IS("write_file")) {
        FSSpec f;
        val t = tl_astext(a[1]);
        if (path_of(a[0], path, FM_PATH_MAX_) && t.t) {
            OSErr e = NFPathToSpec(path, &f);
            if (!e || e == fnfErr)
                e = app_write(&f, t.s->s, t.s->n, FOUR_CC('N', 'f', 'N', 'o'), FOUR_CC('T', 'E', 'X', 'T'));
            if (e)
                tl_wrong("The file %s couldn't be written (error %d).", tl_short(a[0]), e);
        }
        tl_drop(&t);
    } else if (IS("pick_file") || IS("name_file")) {
        StandardFileReply r;
        uint8_t q[40], nm[64];
        if (IS("pick_file")) {
            StandardGetFile(NULL, -1, NULL, &r);
        } else {
            tl_show(a[0], b, 60);
            StandardPutFile(nf_pstr(q, "Save as:"), nf_pstr(nm, b), &r);
        }
        if (r.sfGood && !NFSpecToPath(&r.sfFile, path, FM_PATH_MAX_))
            *out = tl_str(path);
        R.dirty = true;
    } else if (IS("files")) {
        FSSpec f;
        *out = tl_newlist();
        if (path_of(a[0], path, FM_PATH_MAX_) && !NFPathToSpec(path, &f)) {
            NFCatItem it;
            for (int i = 1; i < 2000 && !NFGetIndItem(&f, (int16_t)i, &it); i++)
                tl_push(*out, tl_textn((const char *)it.spec.name + 1, it.spec.name[0]));
        }
    } else if (IS("fetch")) {
        web_why[0] = 0;
        if (!web)
            web = tl_get(sizeof *web);
        if (web && !web_got)
            web_got = tl_get(WEB_MOST);
        if (!web || !web_got) {
            tl_wrong("There isn't enough memory to fetch that.");
            return;
        }
        memset(web, 0, sizeof *web);
        web->conn = -1;
        web->headed = web_headed;
        web->take = web_take;
        web_n = 0;
        val u = tl_astext(a[0]), post = n > 1 ? (a[1].t == T_LIST ? tl_tojson(a[1]) : tl_astext(a[1])) : (val){ .t = T_NOTHING };
        if (u.t && post.t == T_TEXT && post.s->n >= FETCH_POST_MAX)
            tl_wrong("That is too much to send: %d letters is the most.", FETCH_POST_MAX - 1);
        if (u.t && !L.how) {
            fetch_ready(web, u.s->s, post.t == T_TEXT ? post.s->s : NULL, "*/*");
            if (n > 1 && (a[1].t == T_LIST || (post.t == T_TEXT && (post.s->s[0] == '{' || post.s->s[0] == '['))))
                web->post_type = "application/json";
            fetch_ask(web);
            r_wait(120 * 60, web_over);
            if (web->state == F_DONE && web->h.status < 400) {
                web_n = to_roman(web_got, web_n);
                *out = tl_textn(web_got, web_n);
            } else if (web->state == F_DONE) {
                ksnprintf(web_why, sizeof web_why, "The server answered with error %d.", web->h.status);
            } else {
                ksnprintf(web_why, sizeof web_why, "%s", web->state == F_FAILED ? web->why : "It took too long.");
            }
            fetch_stop(web);
        }
        tl_drop(&u);
        tl_drop(&post);
    } else if (IS("fetch_error")) {
        *out = tl_str(web_why);
    } else if (IS("wait")) {
        r_wait(clampi(tl_scaled(tl_needs(a[0]), 3), 0, 86400000) * 60 / 1000, NULL);
    } else if (IS("timer")) {
        *out = tl_frac((int64_t)(TickCount() - R.start) * 1000 / 60, 3);
    } else if (IS("now") || IS("today") || IS("clock")) {
        uint32_t s = NFClockNow();
        int y, m, d, wd;
        when(s, &y, &m, &d, &wd);
        int hh = (int)(s / 3600 % 24), mm = (int)(s / 60 % 60);
        if (IS("now")) {
            ksnprintf(b, sizeof b, "%02d:%02d", hh, mm);
            *out = tl_str(b);
        } else if (IS("today")) {
            ksnprintf(b, sizeof b, "%d %s %d", d, months[m - 1], y);
            *out = tl_str(b);
        } else {
            *out = tl_newlist();
            const struct { const char *k; int v; } part[] = { { "year", y }, { "month", m }, { "day", d }, { "hour", hh }, { "minute", mm }, { "second", (int)(s % 60) } };
            for (int i = 0; i < 6; i++)
                tl_put(*out, part[i].k, (int)strlen(part[i].k), tl_num(part[i].v));
            tl_put(*out, "weekday", 7, tl_str(weekdays[wd]));
            tl_put(*out, "month_name", 10, tl_str(months[m - 1]));
        }
    } else if (IS("key_down")) {
        *out = tl_bool(key_is_down(a[0]));
    } else if (IS("quit")) {
        R.stop = true;
        L.how = TL_STOPPED;
    }
#undef IS
}

bool tl_app_get(const char *s, int n, val *out)
{
    if (tl_is(s, n, "width"))
        *out = tl_num(P.w);
    else if (tl_is(s, n, "height"))
        *out = tl_num(P.h);
    else if (tl_is(s, n, "mouse_x") || tl_is(s, n, "mouse_y")) {
        Point p;
        SetPort(R.win);
        GetMouse(&p);
        *out = tl_num(tl_is(s, n, "mouse_x") ? p.h : p.v);
    } else if (tl_is(s, n, "mouse_down"))
        *out = tl_bool(R.hot != 0 && Button());
    else if (tl_is(s, n, "page"))
        *out = tl_num(R.page);
    else if (tl_is(s, n, "title"))
        *out = tl_str(P.title);
    else if (tl_is(s, n, "background"))
        *out = p_colval(P.back);
    else if (tl_is(s, n, "key"))
        *out = tl_str(R.key);
    else
        return false;
    return true;
}
int tl_app_set(const char *s, int n, const val *v)
{
    if (tl_is(s, n, "page")) {
        if (v) {
            int p = (int)clampi(tl_int(tl_needs(*v)), 1, 99);
            if (p != R.page)
                r_focus(0);
            R.page = p;
            R.dirty = true;
        }
        return 1;
    }
    if (tl_is(s, n, "title")) {
        if (v) {
            uint8_t p[256];
            char b[128];
            tl_show(*v, b, sizeof b);
            SetWTitle(R.win, nf_pstr(p, b));    /* (the project keeps its own: its saved values go by that) */
        }
        return 1;
    }
    if (tl_is(s, n, "background")) {
        if (v) {
            uint32_t c = p_needcolour(*v);
            if (c != 0xff000000)
                P.back = c;
            R.dirty = true;
        }
        return 1;
    }
    return tl_is_app(s, n) ? -1 : 0;
}

/* ---- what the person does ---- */
static void r_mouse(void)
{
    Point p;
    SetPort(R.win);
    GetMouse(&p);
    R.mx = p.h;
    R.my = p.v;
}
static int r_under(int x, int y)
{
    for (int i = P.norder - 1; i >= 0; i--) {
        const struct thing *t = &P.t[P.order[i]];
        if (r_shown(t) && x * PT >= t->x && x * PT < t->x + t->w * PT && y * PT >= t->y && y * PT < t->y + t->h * PT)
            return P.order[i];
    }
    return 0;
}
static int text_at(const struct thing *t, int x, int y)
{
    int tx = (int)(t->x / PT), ty = (int)(t->y / PT);
    thing_font(t);
    if (t->kind == K_TEXT)
        return ed_point(&r_ed, MAX(y - ty - 4, 0) / lead + t->top, x - tx - 6, t->w - 24, ww);
    int skip = 0, i;
    while (skip < r_ed.at && ww(r_ed.s + skip, r_ed.at - skip) > t->w - 14)
        skip++;
    int at = t->centred && !skip ? tx + (t->w - ww(r_ed.s, r_ed.n)) / 2 : tx + 5;
    for (i = skip; i < r_ed.n && at + ww(r_ed.s + i, 1) / 2 < x; i++)
        at += ww(r_ed.s + i, 1);
    return i;
}
static void r_choose_line(int id, int64_t to)
{
    struct thing *t = &P.t[id];
    int rows = p_lines(p_str(t->text));
    to = clampi(to, rows ? 1 : 0, rows);
    if (tl_int(t->value) == to)
        return;
    t->value = tl_num(to);
    int fit = thing_fit(t);
    t->top = (int)clampi(t->top, to - fit, to - 1);
    R.dirty = true;
    r_do(EV_CHANGE, id, NULL);
}
static void r_slide(int id)
{
    struct thing *t = &P.t[id];
    if (t->kind == K_LIST || t->kind == K_TEXT) {       /* its scroll bar */
        thing_font(t);
        int rows = thing_rows(t), fit = thing_fit(t);
        t->top = (int)clampi((int64_t)(R.my - t->y / PT - 8) * (rows - fit) / MAX(t->h - 16, 1), 0, MAX(rows - fit, 0));
        R.dirty = true;
        return;
    }
    val span = tl_add(t->hi, t->lo, true);
    int64_t k = clampi(R.mx - t->x / PT - 7, 0, MAX(t->w - 14, 1));
    val v = tl_add(tl_divide(tl_mul(span, tl_num(k)), tl_num(MAX(t->w - 14, 1))), t->lo, false);
    v = tl_round(v, tl_scaled(span, 0) >= 10 ? 0 : 2);
    if (tl_cmp(v, t->value)) {
        t->value = v;
        R.dirty = true;
        r_do(EV_CHANGE, id, NULL);
    }
}
static void r_popup(int id)
{
    struct thing *t = &P.t[id];
    uint8_t s[260];
    MenuHandle m = NewMenu(200, nf_pstr(s, "x"));
    if (!m)
        return;
    const char *l;
    int n, k = 0;
    while (k < 60 && (l = p_line(p_str(t->text), k + 1, &n))) {
        AppendMenu(m, nf_pstr(s, n == 1 && *l == '-' ? "(-" : "x"));
        s[0] = (uint8_t)MIN(n, 100);
        memcpy(s + 1, l, s[0]);
        if (!(n == 1 && *l == '-'))
            SetMenuItemText(m, (int16_t)(k + 1), n ? s : nf_pstr(s, " "));
        k++;
    }
    int now = (int)tl_int(t->value);
    if (now)
        CheckItem(m, (int16_t)now, true);
    Point p = { (int16_t)(t->y / PT), (int16_t)(t->x / PT) };
    SetPort(R.win);
    LocalToGlobal(&p);
    int got = k ? (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)MAX(now, 1)) & 0xffff) : 0;
    DisposeMenu(m);
    SetPort(R.win);
    R.dirty = true;
    if (got && got != now) {
        t->value = tl_num(got);
        r_do(EV_CHANGE, id, NULL);
    }
}
static bool r_wants(int id) { return P.t[id].kind != K_FIELD && P.t[id].kind != K_TEXT; }
static void r_press(int x, int y, int clicks, int mods)
{
    int id = r_under(x, y);
    struct thing *t = &P.t[id];
    if (R.focus && id != R.focus)
        r_focus(0);
    R.hot = id ? id : -1;
    R.in = true;
    R.grab = 0;
    R.mx = x;
    R.my = y;
    R.dirty = true;
    if (id && t->off)
        return;
    if (id) {
        thing_font(t);
        bool bar = (t->kind == K_LIST || t->kind == K_TEXT) && x > t->x / PT + t->w - 15 && thing_rows(t) > thing_fit(t);
        if (t->kind == K_FIELD || t->kind == K_TEXT) {
            if (bar) {
                R.grab = 1;
                r_slide(id);
                return;
            }
            if (R.focus != id)
                r_focus(id);
            int at = text_at(t, x, y);
            if (clicks == 2)
                ed_word(&r_ed, at);
            else if (clicks > 2)
                r_ed.from = 0, r_ed.at = r_ed.n;
            else
                ed_move(&r_ed, at, mods & shiftKey);
            R.grab = 2;
            return;
        }
        if (t->kind == K_SLIDER || bar) {
            R.grab = 1;
            r_slide(id);
            return;
        }
        if (t->kind == K_POPUP) {
            R.hot = 0;
            r_popup(id);
            return;
        }
        if (t->kind == K_LIST) {
            int row = (int)(y - t->y / PT - 2) / list_row(t);
            if (row < thing_fit(t) && t->top + row < p_lines(p_str(t->text)))
                r_choose_line(id, t->top + row + 1);
            if (clicks == 2)
                r_do(EV_DOUBLE, id, NULL);
            return;
        }
    }
    r_do(EV_PRESS, id, NULL);
    if (clicks == 2 && !R.stop && (!id || tl_thing_there(id)))
        r_do(EV_DOUBLE, id, NULL);
}
static void r_hold(void)                /* the button, while it is down, and when it comes up */
{
    if (!R.hot)
        return;
    int id = MAX(R.hot, 0), x = R.mx, y = R.my;
    struct thing *t = &P.t[id];
    if (id && !t->kind) {               /* deleted meanwhile */
        R.hot = 0;
        return;
    }
    r_mouse();
    bool up = !Button(), moved = x != R.mx || y != R.my;
    if (id) {
        bool in = R.mx * PT >= t->x && R.mx * PT < t->x + t->w * PT && R.my * PT >= t->y && R.my * PT < t->y + t->h * PT;
        R.dirty |= in != R.in;
        R.in = in;
    }
    if (id && t->off) {
        R.hot = up ? 0 : R.hot;
        return;
    }
    if (moved && R.grab == 1)
        r_slide(id);
    else if (moved && R.grab == 2 && R.focus == id)
        ed_move(&r_ed, text_at(t, R.mx, R.my), true), R.dirty = true;
    else if (moved && !R.grab && (!id || r_wants(id)))
        r_do(EV_DRAG, id, NULL);
    if (!up || R.stop)
        return;
    bool grabbed = R.grab, in = R.in;
    R.hot = R.grab = 0;
    R.dirty = true;
    if (grabbed || (id && !tl_thing_there(id)))
        return;
    r_do(EV_RELEASE, id, NULL);
    if (R.stop || (id && (!in || !tl_thing_there(id))) || (id && t->kind == K_LIST))
        return;
    if (id && t->kind == K_TICK) {
        t->value = tl_bool(!tl_true(t->value));
        r_do(EV_CHANGE, id, NULL);
    }
    if (!R.stop && (!id || tl_thing_there(id)))
        r_do(EV_CLICK, id, NULL);
}
static void r_typed(void)               /* what is in the field now is its text */
{
    int id = R.focus;
    p_text(&P.t[id], r_ed.s);
    blink = true;
    R.blinked = TickCount();
    R.dirty = true;
    r_do(EV_CHANGE, id, NULL);
}
static void r_see(void)                 /* a text box: the caret's line shows */
{
    struct thing *t = &P.t[R.focus];
    int line, x;
    if (!R.focus || t->kind != K_TEXT)
        return;
    thing_font(t);
    ed_place(&r_ed, r_ed.at, t->w - 24, ww, &line, &x);
    t->top = (int)clampi(t->top, MAX(line - thing_fit(t) + 1, 0), line);
}
static bool edit_keys(struct ed_text *e, int ch, int mods, int width, bool lines, bool *moved)        /* true: the text is another */
{
    bool more = mods & shiftKey, cmd = mods & (cmdKey | optionKey);
    *moved = true;
    switch (ch) {
    case 28: ed_move(e, cmd ? 0 : !more && e->at != e->from ? MIN(e->at, e->from) : e->at - 1, more); return false;
    case 29: ed_move(e, cmd ? e->n : !more && e->at != e->from ? MAX(e->at, e->from) : e->at + 1, more); return false;
    case 30:
    case 31:
        if (lines)
            ed_updown(e, ch == 30 ? -1 : 1, more, width, ww);
        else
            ed_move(e, ch == 30 ? 0 : e->n, more);
        return false;
    case 1: ed_move(e, 0, more); return false;
    case 4: ed_move(e, e->n, more); return false;
    case 8: ed_rub(e, false); return true;
    case 127: ed_rub(e, true); return true;
    }
    if (ch >= 32 || (lines && ch == 13)) {
        char c = (char)(ch == 13 ? '\n' : ch);
        return ed_type(e, &c, 1);
    }
    *moved = false;
    return false;
}
static void clip_out(const char *s, int n)
{
    Ptr p = NewPtr(MAX(n, 1));
    if (!p)
        return;
    memcpy(Gn(p, (uint32_t)MAX(n, 1)), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static bool edit_clip(struct ed_text *e, int what)     /* 0 cut, 1 copy, 2 paste, 3 all; true: the text is another */
{
    int a = MIN(e->at, e->from), b = MAX(e->at, e->from);
    if (what == 3) {
        e->from = 0;
        e->at = e->n;
        return false;
    }
    if (what < 2) {
        if (b > a)
            clip_out(e->s + a, b - a);
        if (b > a && !what)
            ed_rub(e, false);
        return b > a && !what;
    }
    Handle h = NewHandle(0);
    uint32_t off = 0;
    int32_t n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    bool did = false;
    if (n > 0) {
        HLock(h);
        did = ed_type(e, (void *)HandleBytes(h), (int)n);
        HUnlock(h);
    }
    if (h)
        DisposeHandle(h);
    return did;
}
static void r_key(int ch, int vk, int mods)
{
    struct thing *t = &P.t[R.focus];
    if (R.focus && t->kind && !(ch == 13 && t->kind == K_FIELD) && ch != 9 && ch != 27 && ch != 3) {
        bool moved;
        thing_font(t);
        bool did = edit_keys(&r_ed, ch, mods, t->w - 24, t->kind == K_TEXT, &moved);
        r_see();
        blink = true;
        R.dirty = true;
        if (did) {
            r_see();
            r_typed();
        }
        if (moved)
            return;
    }
    if (ch == 9) {                      /* the next field */
        int from = 0, got = 0;
        for (int i = 0; i < P.norder; i++)
            if (P.order[i] == R.focus)
                from = i + 1;
        for (int k = 0; k < P.norder && !got; k++) {
            int id = P.order[(from + k) % P.norder];
            if (r_shown(&P.t[id]) && !r_wants(id) && !P.t[id].off)
                got = id;
        }
        if (got) {
            r_focus(got);
            r_ed.from = 0;
            return;
        }
    }
    if (R.focus && (ch == 13 || ch == 3)) {
        r_do(EV_ENTER, R.focus, NULL);
        return;
    }
    char b[2] = { (char)tl_low(ch), 0 };
    const char *name = ch > 32 && ch != 127 ? b : NULL;
    for (int i = 0; !name && i < (int)ARRAY_SIZE(vks); i++)
        if (vks[i].vk == vk || (vks[i].vk >= 123 && ch == (int)(uint8_t)"\034\035\037\036"[vks[i].vk - 123]) || (ch == 32 && vks[i].vk == 49) ||
            (ch == 13 && vks[i].vk == 36) || (ch == 3 && vks[i].vk == 36) || (ch == 27 && vks[i].vk == 53) || (ch == 8 && vks[i].vk == 51) || (ch == 9 && vks[i].vk == 48))
            name = vks[i].name;
    if (!name)
        return;
    ksnprintf(R.key, sizeof R.key, "%s", name);
    r_do(EV_KEY, 0, R.key);
}
static void r_about(void)
{
    char b[200];
    static const char *const ok[] = { "OK" };
    ksnprintf(b, sizeof b, "%s\nMade with Tinker, on Ninefold.", P.title);
    box(b, NULL, 0, ok, 1, P.npic ? &P.pic[0] : NULL);
}
static void r_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    if (menu == RM_APPLE) {
        r_about();
    } else if (menu == RM_EDIT && R.focus) {
        thing_font(&P.t[R.focus]);
        if (edit_clip(&r_ed, item == 5 ? 3 : item - 1))
            r_typed();
        r_see();
        R.dirty = true;
    } else if (menu >= RM_FILE) {
        int file = -1, k = menu - RM_OWN;
        for (int i = 0; i < tl_menus(); i++)
            if (!strcmp(tl_menu(i, 0), "File"))
                file = i;
        if (menu == RM_FILE)
            k = file;
        const char *w = k >= 0 && k < tl_menus() && item ? tl_menu(k, item) : NULL;
        if (menu == RM_FILE && !w) {
            R.stop = item != 0;
        } else if (w) {
            char b[80];
            ksnprintf(b, sizeof b, "%s", w);
            int n = (int)strlen(b);
            if (n > 2 && b[n - 2] == '/')
                b[n - 2] = 0;
            r_do(EV_CHOOSE, 0, b);
        }
    }
    HiliteMenu(0);
}

/* An event: true if it was for the app. While its code runs, what is for
 * later is kept. */
static bool r_event(const EventRecord *e)
{
    static uint32_t last;
    static Point where;
    static int clicks;
    WindowPtr w;
    if (!R.on)
        return false;
    bool front = FrontWindow() == R.win;
    switch (e->what) {
    case updateEvt:
        if ((WindowPtr)e->message != R.win)
            return false;
        SetPort(R.win);
        BeginUpdate(R.win);
        r_paint();
        EndUpdate(R.win);
        return true;
    case mouseDown: {
        int part = FindWindow(e->where, &w);
        if (part == inMenuBar) {
            if (!front)
                return false;
            int32_t chosen = (int32_t)MenuSelect(e->where);
            if (!R.busy)
                r_command(chosen);
            else if (chosen >> 16 == RM_FILE)      /* Quit works whatever it is doing */
                R.stop = true;
            HiliteMenu(0);
            return true;
        }
        if (w != R.win)
            return false;
        if (part == inDrag) {
            Rect limit = { 24, 4, 1196, 1916 };
            DragWindow(w, e->where, &limit);
        } else if (part == inGoAway) {
            R.stop |= TrackGoAway(w, e->where);
        } else if (part == inContent && !front) {
            SelectWindow(w);
        } else if (part == inContent) {
            bool again = e->when - last < GetDblTime() && ABS(where.h - e->where.h) < 5 && ABS(where.v - e->where.v) < 5;
            clicks = again ? clicks + 1 : 1;
            last = e->when;
            where = e->where;
            Point p = e->where;
            SetPort(R.win);
            GlobalToLocal(&p);
            if (!R.busy)
                r_press(p.h, p.v, clicks, e->modifiers);
            else if (R.nq < (int)ARRAY_SIZE(R.q))
                R.q[R.nq++] = (__typeof__(R.q[0])){ mouseDown, p.h, p.v, (uint16_t)clicks, 0, e->modifiers, e->when };
        }
        return true;
    }
    case keyDown:
    case autoKey: {
        int ch = (int)(e->message & charCodeMask), vk = (int)(e->message >> 8 & 255);
        if (!front)
            return false;
        if ((e->modifiers & cmdKey) && ch == '.') {
            R.stop = true;
        } else if (e->modifiers & cmdKey) {
            if (!R.busy)
                r_command(MenuKey((int16_t)ch));
            else if (tl_low(ch) == 'q')
                R.stop = true;
        } else if (!R.busy) {
            r_key(ch, vk, e->modifiers);
        } else if (R.nq < (int)ARRAY_SIZE(R.q) && e->what == keyDown) {
            R.q[R.nq++] = (__typeof__(R.q[0])){ keyDown, 0, 0, (uint16_t)ch, (uint16_t)vk, e->modifiers, e->when };
        }
        return true;
    }
    case mouseUp:
        return front;
    }
    return false;
}

/* A step of its life: call it often. */
static void r_step(void)
{
    if (!R.on)
        return;
    uint32_t now = TickCount();
    while (R.nq && !R.busy && !R.stop) {
        __typeof__(R.q[0]) q = R.q[0];
        memmove(&R.q[0], &R.q[1], (size_t)--R.nq * sizeof R.q[0]);
        if (q.what == mouseDown)
            r_press(q.x, q.y, q.ch, q.mods);
        else
            r_key(q.ch, q.vk, q.mods);
    }
    if (!R.busy && !R.stop)
        r_hold();
    if (now - R.blinked >= 30) {
        R.blinked = now;
        blink = !blink;
        R.dirty |= R.focus != 0;
    }
    int turned = 0;
    if (R.alone && (turned = NFTakeWheel(0)) != 0) {
        r_mouse();
        int id = r_under(R.mx, R.my);
        struct thing *t = &P.t[id];
        if (id && (t->kind == K_LIST || t->kind == K_TEXT)) {
            thing_font(t);
            t->top = (int)clampi(t->top + turned * 3, 0, MAX(thing_rows(t) - thing_fit(t), 0));
            R.dirty = true;
        }
    }
    if (now - R.last >= 2) {            /* thirty times a second */
        R.last = now - R.last > 12 ? now : R.last + 2;
        R.dirty |= p_glide();
        for (int i = 0; i < MIN(tl_timers(), (int)ARRAY_SIZE(R.due)) && !R.busy && !R.stop; i++)
            if ((int32_t)(now - R.due[i]) >= 0) {
                uint32_t every = (uint32_t)MAX(tl_timer_ms(i) * 60 / 1000, 1);
                R.due[i] += every;
                if ((int32_t)(now - R.due[i]) >= 0)
                    R.due[i] = now + every;     /* it was late: don't hurry to catch up */
                R.busy = true;
                r_ran(tl_timer(i, &r_error));
            }
        if (!R.busy && !R.stop)
            r_do(EV_TICK, 0, NULL);
        if (R.dirty && !R.stop)
            r_paint();
    }
}
static bool r_still(void)               /* nothing moves by itself: the computer may rest */
{
    if (tl_has(EV_TICK, 0) || R.hot)
        return false;
    for (int i = 1; i <= P.n; i++)
        if (P.t[i].kind && P.t[i].gsteps)
            return false;
    return true;
}

/* An event while its code waits. false: stop. */
static bool r_pump(uint32_t wait, EventRecord *e)
{
    if (!WaitNextEvent(everyEvent, e, wait, 0))
        e->what = nullEvent;
    if (e->what == kHighLevelEvent) {
        AEProcessAppleEvent(e);
    } else if (e->what == updateEvt) {
        WindowPtr w = (WindowPtr)e->message;
        if (w == bx.win) {
            BeginUpdate(w);
            EndUpdate(w);               /* (box draws it) */
        } else if (R.on && w == R.win) {
            r_event(e);
        } else if (app_win && w == app_win) {
            SetPort(app_win);
            BeginUpdate(app_win);
            app_present();
            EndUpdate(app_win);
        }
    } else if (bx.win) {
        WindowPtr w;
        if (e->what == mouseDown && (FindWindow(e->where, &w) != inContent || w != bx.win)) {
            SysBeep(1);
            e->what = nullEvent;
        }
    } else if (R.on) {
        if (!r_event(e) && e->what == mouseDown) {
            WindowPtr w;                /* a click in the maker stops what is running */
            if (!R.alone && FindWindow(e->where, &w) == inContent && w == app_win)
                R.stop = true;
            else
                SysBeep(1);
        }
        if (app_win && app_dirty)
            app_present();
    }
    if (R.on) {
        uint32_t now = TickCount();
        if (now - R.last >= 2) {
            R.last = now;
            R.dirty |= p_glide();
        }
        if (R.dirty)
            r_paint();
        return !R.stop && (closing || !app_quit);
    }
    return closing || !app_quit;
}
bool tl_breathe(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    if (now - last < 2)
        return !R.stop;
    last = now;
    EventRecord e;
    return r_pump(0, &e);
}

/* ---- from start to end ---- */
static void (*r_opened)(void);          /* the maker's: its window is there, nothing has run yet */
static void r_open(void)                /* P is compiled already */
{
    bool alone = R.alone;
    memset(&R, 0, sizeof R);
    R.alone = alone;
    R.page = 1;
    R.start = R.last = R.blinked = TickCount();
    kept_at = -1;
    web_why[0] = 0;
    tl_seed ^= (uint64_t)NFClockNow() << 20 ^ TickCount();
    struct canvas *was = cv;
    if (!cv_new(&R.c, P.w, P.h)) {
        cv_use(was);
        return;
    }
    if (was)
        cv_use(was);
    GrafPtr wm;
    Rect s;
    uint8_t t[80];
    GetWMgrPort(&wm);
    SetPort(wm);
    GetPortRect(&s);
    int l = MAX((s.right - s.left - P.w) / 2, 2), top = MAX((s.bottom - s.top - P.h) / 2 - 10, 46);
    Rect r = { (int16_t)top, (int16_t)l, (int16_t)(top + P.h), (int16_t)(l + P.w) };
    R.win = NewCWindow(0, &r, nf_pstr(t, P.title), true, noGrowDocProc, kFirstWindowOfClass, true, 0);
    if (!R.win) {
        NFDisposeGWorld(R.c.gw);
        return;
    }
    R.on = R.dirty = true;
    r_menus(true);
    r_paint();
    if (r_opened)
        r_opened();
    for (int i = 0; i < MIN(tl_timers(), (int)ARRAY_SIZE(R.due)); i++)
        R.due[i] = R.start + (uint32_t)MAX(tl_timer_ms(i) * 60 / 1000, 1);
    r_do(EV_MAIN, 0, NULL);
    if (!R.stop)
        r_do(EV_START, 0, NULL);
    for (int i = 0; i < P.norder && !R.focus && !R.stop; i++) {     /* typing goes to the first place for it */
        const struct thing *n = &P.t[P.order[i]];
        if ((n->kind == K_FIELD || n->kind == K_TEXT) && !n->hidden && (!n->page || n->page == R.page))
            r_focus(P.order[i]);
    }
}
static void r_close(void)
{
    if (!R.on)
        return;
    if (!r_error.why[0] && tl_has(EV_QUIT, 0)) {
        closing = true;
        R.stop = R.busy = false;
        r_do(EV_QUIT, 0, NULL);
        closing = false;
    }
    R.on = false;
    r_menus(false);
    DisposeWindow(R.win);
    R.win = 0;
    NFDisposeGWorld(R.c.gw);
    if (R.paper.gw)
        NFDisposeGWorld(R.paper.gw);
    if (synth)
        SndDisposeChannel(synth, true);
    synth = 0;
    if (web) {
        fetch_stop(web);
        tl_free(web);
        web = NULL;
    }
    if (web_got)
        tl_free(web_got);
    web_got = NULL;
    if (kept_at >= 0)
        tl_drop(&kept);
    kept_at = -1;
}
static struct app r_app = { .name = "App", .creator = FOUR_CC('T', 'k', 'A', 'p') };
static int r_alone(const char *project)        /* a saved app: the whole of its life */
{
    app = &r_app;
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, app_on_start, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, app_on_quit, 0, false);
    InitCursor();
    R.alone = true;
    const char *w = p_load(project);
    if (!w && !tl_compile(P.code, &r_error))
        w = r_error.why;
    if (w) {
        tell(w);
        return 1;
    }
    r_error.why[0] = 0;
    r_open();
    while (R.on && !R.stop && !app_quit) {
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, r_still() ? 3 : 1, 0)) {
            if (e.what == kHighLevelEvent)
                AEProcessAppleEvent(&e);
            else
                r_event(&e);
        }
        r_step();
    }
    r_close();
    for (int i = 0; i < 4; i++)
        if (app_chan[i])
            SndDisposeChannel(app_chan[i], true);
    return 0;
}
