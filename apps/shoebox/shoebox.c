/*
 * Shoebox (0.83): boxes of cards one makes oneself: buttons, words,
 * pictures and drawings on cards, which can do things when they are
 * clicked. An original program and design; docs/SHOEBOX.md. The box, its
 * file and the script language are in core.c and script.c, the pictures
 * in art.h.
 */
#include "apps/common/app.h"
#include "apps/shoebox/core.c"
#include "apps/shoebox/script.c"
#include "apps/shoebox/art.h"

enum { W = 880, H = 494, TOP = 38, FOOT = TOP + SB_H, PX = SB_W + 1, PW = W - PX };
enum { M_FILE = 129, M_EDIT, M_CARD, M_THING };
enum { F_NEW = 1, F_OPEN, F_SAVE = 4, F_SAVEAS, F_QUIT = 7 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_DELETE, E_ALL, E_FIND = 10, E_FINDNEXT };
enum { C_MODE = 1, C_NEW = 3, C_COPY, C_DELETE, C_EARLIER, C_LATER, C_SCRIPT = 9, C_BOX, C_NEXT = 12, C_PREV };
enum { T_BUTTON = 1, T_FIELD, T_LABEL, T_PICTURE, T_SHAPE, T_DRAW, T_DOUBLE = 8, T_FRONT, T_BACK, T_SCRIPT = 12 };
enum { B_MODE = 1, B_FIRST, B_BACK, B_NEXT, B_LAST, B_NEW, B_BOLD = 20, B_ITALIC, B_CENTRE, B_HIDDEN, B_EVERY, B_SCRIPT, B_DELETE, B_CSCRIPT,
       B_BSCRIPT, B_CCOPY, B_CDELETE, B_DONE = 40, B_CANCEL, B_TRY };
enum { P_STYLE = 1, P_FONT, P_SIZE_, P_PICTURE, P_ACTION, P_WORDS };
enum { TOOL_ARROW = 0, TOOLS = 7 };
static const char *const tool_name[TOOLS] = { "Arrow", "Button", "Field", "Words", "Picture", "Shape", "Draw" };
static const uint8_t tool_kind[TOOLS] = { 0, SB_BUTTON, SB_FIELD, SB_LABEL, SB_PICTURE, SB_SHAPE, SB_DRAWING };
static const char *const kind_name[SB_KINDS] = { "Button", "Field", "Words", "Picture", "Shape", "Drawing" };
static const struct { const char *name; int font; } fonts[] = { { "Sans", kFontSans }, { "Mono", kFontMono }, { "Book", 2 }, { "Grotesque", 21 }, { "Serif", 20 } };
static const char *const sound_name[] = { "ding", "pop", "boop", "chime", "tada", "buzz", "splash", "quack", "drum", "click" };

/* ---- the state ---- */
static struct sb_box box, other;        /* other: for pasting */
static struct canvas page, old;         /* the card; and as it was, for effects */
static FSSpec spec;
static bool has_spec, unsaved, editing, closing, running, stop_now;
static int sel = -1, tool, pressed = -1;
static bool page_dirty = true;
static char status[120];

static enum { NOWHERE, WORDS, NAME, SCRIPT } focus;            /* what is typed goes to */
static struct sb_edit ed;
static char ebuf[SB_TEXT_MAX + 2];
static int script_of, script_top;       /* a thing, -1 the card, -2 the box */
static bool typed;                      /* something, since the focus came */
static bool blink = true;
static char search[60];

void *sb_get(size_t n)
{
    Ptr p = NewPtr((Size)n);
    return p ? Gn(p, (uint32_t)n) : NULL;
}
void sb_free(void *p) { DisposePtr(GA(p)); }

static void layout(void);
static void say_status(const char *s) { ksnprintf(status, sizeof status, "%s", s); app_dirty = true; }
static void stale(void) { page_dirty = app_dirty = true; }
static void changed_box(void) { unsaved = true; stale(); }

/* ---- fonts: what each letter's width is ---- */
static struct { int font, size, face; int16_t w[256]; } wc[12];
static int16_t *cw = wc[0].w;
static int asc, lead;
static void use_font(int font, int size, int face)
{
    static int turn;
    int i = 0;
    cv_font(font, size, face);
    asc = size;
    lead = size * 5 / 4 + 2;
    while (i < (int)ARRAY_SIZE(wc) && (wc[i].font != font || wc[i].size != size || wc[i].face != face))
        i++;
    if (i == (int)ARRAY_SIZE(wc)) {
        i = turn++ % (int)ARRAY_SIZE(wc);
        wc[i].font = font;
        wc[i].size = size;
        wc[i].face = face;
        for (int c = 0; c < 256; c++) {
            char ch = (char)c;
            wc[i].w[c] = c < 32 ? 0 : TextWidth(&ch, 0, 1);
        }
    }
    cw = wc[i].w;
}
static int ww(const char *s, int n)
{
    int t = 0;
    while (n-- > 0)
        t += cw[(uint8_t)*s++];
    return t;
}

/* Words in lines, in the font in use; with e, what is chosen and the caret. */
static void draw_words(const char *s, int x, int y, int w, int h, bool mid, bool across, uint32_t ink, const struct sb_edit *e, int skip_lines)
{
    int n = (int)strlen(s), from = 0, end, next = 0, lines = 1;
    RGBColor rgb = { (uint16_t)((ink >> 16 & 255) * 257), (uint16_t)((ink >> 8 & 255) * 257), (uint16_t)((ink & 255) * 257) };
    if (across) {                       /* in the middle, up and down */
        for (int f = 0; (f = ed_next(s, n, f, w, ww, &end)) >= 0;)
            lines++;
        y += MAX((h - lines * lead) / 2, 0);
    }
    int lo = e ? MIN(e->at, e->from) : 0, hi = e ? MAX(e->at, e->from) : 0, bottom = y + h;
    for (int line = 0; next >= 0; line++, from = next) {
        next = ed_next(s, n, from, w, ww, &end);
        if (line < skip_lines)
            continue;
        if (y + lead > bottom + 4 && line > skip_lines)
            break;
        int lx = mid ? x + (w - ww(s + from, end - from)) / 2 : x;
        if (hi > lo && lo <= end && hi > from) {
            int a = MAX(lo, from), b = MIN(hi, end);
            cv_rect(lx + ww(s + from, a - from), y, ww(s + a, b - a) + (hi > end && next >= 0 ? 6 : 0), lead, 0xa9c4f5);
        }
        SetPort(cv->gw);
        RGBForeColor(&rgb);
        MoveTo((int16_t)lx, (int16_t)(y + asc));
        DrawText(s + from, 0, (int16_t)(end - from));
        if (e && lo == hi && blink && e->at >= from && e->at <= end && (next < 0 || e->at < next))
            cv_rect(lx + ww(s + from, e->at - from), y + 1, 2, lead - 2, 0x2a50c8);
        y += lead;
    }
}

/* ---- pictures from files ---- */
static struct { char path[256]; int32_t ref; NFPictureInfo info; uint32_t used; } pics[12];
static int pic_open(const char *path)
{
    static uint32_t clock;
    int at = 0;
    for (int i = 0; i < (int)ARRAY_SIZE(pics); i++) {
        if (pics[i].path[0] && !strcmp(pics[i].path, path)) {
            pics[i].used = ++clock;
            return pics[i].ref > 0 ? i : -1;
        }
        if (pics[i].used < pics[at].used)
            at = i;
    }
    if (pics[at].ref > 0)
        NFClosePicture(pics[at].ref);
    FSSpec f;
    ksnprintf(pics[at].path, sizeof pics[at].path, "%s", path);
    pics[at].used = ++clock;
    pics[at].ref = NFPathToSpec(path, &f) == noErr ? NFOpenPicture(&f, &pics[at].info) : -1;
    return pics[at].ref > 0 ? at : -1;
}
static void draw_file(const char *path, int x, int y, int w, int h)
{
    int i = pic_open(path);
    if (i < 0) {
        cv_rect(x, y, w, h, 0xc8c8d0);
        cv_rect(x + 1, y + 1, w - 2, h - 2, 0xf4f4f8);
        const char *name = path;
        for (const char *p = path; *p; p++)
            if (*p == '/')
                name = p + 1;
        use_font(kFontSans, 10, 0);
        char t[80];
        ksnprintf(t, sizeof t, "%s isn't there.", name[0] ? name : "The picture");
        draw_words(t, x + 4, y + 2, w - 8, h - 4, true, true, 0x8a8a94, NULL, 0);
        return;
    }
    int l = MAX(x, 0), t = MAX(y, 0), r = MIN(x + w, cv->w), b = MIN(y + h, cv->h);
    if (r > l && b > t)
        NFShowPicture(pics[i].ref, 0, w, h, l - x, t - y, r - l, b - t, cv_px + t * cv->w + l, cv->w);
}

/* ---- the card ---- */
static uint32_t shade(uint32_t c, int by) { return cv_mix(c, by < 0 ? 0x000000 : 0xffffff, ABS(by)); }
static void draw_shape(int style, int x, int y, int w, int h, uint32_t a, uint32_t b)
{
    if (w <= 0 || h <= 0)
        return;
    switch (style) {
    case SB_SOFT:
        cv_box(x, y, w, h, MIN(12, MIN(w, h) / 2), a, b);
        break;
    case SB_OVAL:
        cv_begin();
        cv_ellipse(x * 16 + w * 8, y * 16 + h * 8, w * 8, h * 8);
        cv_fill(a, b);
        break;
    case SB_STAR:  draw_star(x, y, w, h, a, b); break;
    case SB_HEART: draw_heart(x, y, w, h, a, b); break;
    default:       cv_rect(x, y, w, h, b);     /* a box is just the colour it was given */
    }
}
static void draw_thing(int i)
{
    const struct sb_thing *t = &box.thing[i];
    int x = t->x, y = t->y, w = t->w, h = t->h;
    const char *s = sb_str(t->text);
    const struct sb_edit *e = focus == WORDS && sel == i ? &ed : NULL;
    if (x > SB_W || y > SB_H || x + w < 0 || y + h < 0)
        return;
    switch (t->kind) {
    case SB_BUTTON:
    case SB_FIELD:
    case SB_LABEL: {
        bool down = pressed == i;
        uint32_t c = down ? shade(t->colour, -70) : t->colour;
        int in = t->kind == SB_LABEL && t->style == SB_CLEAR ? 2 : 6;
        if (t->style == SB_SHADOW)
            cv_rect(x + 3, y + 3, w - 2, h - 2, 0x707078);
        if (t->style == SB_ROUND && t->kind == SB_BUTTON) {
            int r = MIN(8, MIN(w, h) / 2);
            cv_box(x, y, w, h, r, shade(c, -140), shade(c, -170));
            cv_box(x + 1, y + 1, w - 2, h - 2, MAX(r - 1, 1), shade(c, 150), shade(c, -40));
            cv_box(x + 2, y + 2, w - 4, h - 4, MAX(r - 2, 1), shade(c, 70), c);
        } else if (t->style == SB_ROUND) {
            cv_box(x, y, w, h, MIN(10, MIN(w, h) / 2), 0x5a5a64, 0x5a5a64);
            cv_box(x + 1, y + 1, w - 2, h - 2, MIN(9, MAX(MIN(w, h) / 2 - 1, 1)), c, c);
        } else if (t->style != SB_CLEAR) {
            int k = t->style == SB_SHADOW ? 2 : 0;
            cv_rect(x, y, w - k, h - k, 0x3a3a44);
            cv_rect(x + 1, y + 1, w - 2 - k, h - 2 - k, c);
        }
        use_font(t->font, t->size, t->face);
        draw_words(s, x + in, y + (t->kind == SB_BUTTON ? 0 : in - 2), w - 2 * in, h - (t->kind == SB_BUTTON ? 0 : 2 * in - 4), t->centred,
                   t->kind == SB_BUTTON, down && t->style == SB_CLEAR ? shade(t->ink, 90) : t->ink, e, 0);
        break;
    }
    case SB_PICTURE: {
        int a = art_find(s);
        if (a >= 0)
            art_draw(a, x, y, w, h);
        else
            draw_file(s, x, y, w, h);
        break;
    }
    case SB_SHAPE: {
        int pen = t->size - 1;
        if (t->style == SB_LINE) {
            if (w > h)
                cv_stroke(x + pen / 2, y + h / 2, x + w - pen / 2, y + h / 2, MAX(t->size, 1) * 16, t->ink);
            else
                cv_stroke(x + w / 2, y + pen / 2, x + w / 2, y + h - pen / 2, MAX(t->size, 1) * 16, t->ink);
            break;
        }
        if (pen)
            draw_shape(t->style, x, y, w, h, t->ink, t->ink);
        int in = pen * (t->style == SB_STAR ? 3 : 1);
        draw_shape(t->style, x + in, y + in, w - 2 * in, h - 2 * in, shade(t->colour, 40), t->colour);
        break;
    }
    default: {
        int pos = 0, px = 0, py = 0, qx, qy, r;
        while ((r = sb_points(s, &pos, &qx, &qy))) {
            qx = x * 16 + qx * w * 16 / 1000;
            qy = y * 16 + qy * h * 16 / 1000;
            if (r == 1 || !s[pos] || s[pos] == ';') {
                cv_begin();
                cv_line(r == 1 ? px : qx - 8, r == 1 ? py : qy, qx, qy, t->size * 16);
                cv_fill(t->ink, t->ink);
            }
            px = qx;
            py = qy;
        }
    }
    }
}
static void draw_page(void)
{
    page_dirty = false;
    cv_use(&page);
    cv_rect(0, 0, SB_W, SB_H, box.card[box.at].colour);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < box.nthings; i++)
            if (box.thing[i].card == (pass ? box.at : 0) && !box.thing[i].hidden)
                draw_thing(i);
}

/* ---- undoing: the whole box, as it would be saved ---- */
enum { UNDOS = 24 };
struct state { Ptr p; int n, at; };
static struct state undo[UNDOS], redo[UNDOS];
static int nundo, nredo;
static bool keep(struct state *list, int *n)
{
    int len = sb_save(&box, NULL, 0);
    while (*n == UNDOS || (*n && MaxBlock() < len + 200000)) {
        DisposePtr(list[0].p);
        memmove(list, list + 1, sizeof *list * (size_t)(--*n));
    }
    Ptr p = NewPtr(len);
    if (!p)
        return false;
    sb_save(&box, Gn(p, (uint32_t)len), len);
    list[(*n)++] = (struct state){ p, len, box.at };
    return true;
}
static void drop(struct state *list, int *n)
{
    while (*n)
        DisposePtr(list[--*n].p);
}
static void snap(void)                  /* before a change */
{
    drop(redo, &nredo);
    keep(undo, &nundo);
    unsaved = true;
}
static void unfocus(void)
{
    if (focus == SCRIPT)
        return;
    focus = NOWHERE;
    app_dirty = true;
}
static void go_back(struct state *from, int *n, struct state *to, int *m)
{
    if (!*n)
        return;
    unfocus();
    keep(to, m);
    struct state s = from[--*n];
    if (!sb_load(&box, Gn(s.p, (uint32_t)s.n), s.n))
        box.at = MIN(MAX(s.at, 1), box.ncards);
    DisposePtr(s.p);
    sel = -1;
    changed_box();
    layout();
}

/* ---- a question over the window; which button, -1: none (Escape, quitting) ---- */
static struct { bool on; char text[700]; const char *b[4]; int nb, x, y, w, h, bx[4], bw[4], down; char *in; struct app_field f; } dlg;
static void draw_dialog(void)
{
    cv_begin();
    cv_round(dlg.x * 16, dlg.y * 16, dlg.w * 16, dlg.h * 16, 160);
    cv_fill_at(0, 0, 70, 48, 64);
    cv_box(dlg.x, dlg.y, dlg.w, dlg.h, 10, 0x55555f, 0x3a3a44);
    cv_box(dlg.x + 1, dlg.y + 1, dlg.w - 2, dlg.h - 2, 9, 0xffffff, 0xe8e8ee);
    use_font(kFontSans, 14, 0);
    draw_words(dlg.text, dlg.x + 22, dlg.y + 16, dlg.w - 44, dlg.h - 60, false, false, 0x1c1c24, NULL, 0);
    use_font(kFontSans, 12, 0);
    if (dlg.in)
        app_field_draw(&dlg.f, dlg.x + 22, dlg.y + dlg.h - 78, dlg.w - 44, 24, true);
    for (int i = 0; i < dlg.nb; i++) {
        int y = dlg.y + dlg.h - 40;
        bool down = dlg.down == i;
        if (i == dlg.nb - 1)
            cv_box(dlg.bx[i] - 3, y - 3, dlg.bw[i] + 6, 30, 9, 0x4a4a58, 0x33333f);
        cv_box(dlg.bx[i], y, dlg.bw[i], 24, 6, 0x3a3a44, 0x24242c);
        cv_box(dlg.bx[i] + 1, y + 1, dlg.bw[i] - 2, 22, 5, down ? 0x9a9aa6 : 0xfafafc, down ? 0xb0b0ba : 0xcfcfd8);
        cv_centre(dlg.bx[i] + dlg.bw[i] / 2, y + 16, dlg.b[i], 0x1c1c24);
    }
}

/* An event while a script or a question has the window. false: stop. */
static bool pump(uint32_t wait, EventRecord *e)
{
    if (page_dirty || app_dirty) {
        app_dirty = true;
        app_present();
    }
    bool ev = WaitNextEvent(everyEvent, e, wait, 0);
    if (!ev)
        e->what = nullEvent;
    WindowPtr w;
    switch (e->what) {
    case updateEvt:
        SetPort(app_win);
        BeginUpdate(app_win);
        app_present();
        EndUpdate(app_win);
        break;
    case kHighLevelEvent:
        AEProcessAppleEvent(e);
        break;
    case keyDown:
        if ((e->modifiers & cmdKey) && (e->message & charCodeMask) == '.')
            stop_now = true;
        break;
    case mouseDown:
        switch (FindWindow(e->where, &w)) {
        case inDrag: {
            Rect limit = { 24, 4, 764, 1020 };
            DragWindow(w, e->where, &limit);
            e->what = nullEvent;
            break;
        }
        case inGoAway:
            if (TrackGoAway(w, e->where))
                app_quit = true;
            break;
        case inContent:
            if (w != FrontWindow()) {
                SelectWindow(w);
                e->what = nullEvent;
            }
            break;
        default:
            e->what = nullEvent;
        }
    }
    return !stop_now && (closing || !app_quit);
}

static int dialog(const char *text, char *in, int cap, const char *const *b, int n)
{
    ksnprintf(dlg.text, sizeof dlg.text, "%s", text);
    dlg.nb = n;
    dlg.in = in;
    dlg.w = 420;
    cv_use(&app_canvas);
    use_font(kFontSans, 12, 0);
    int need = 24;
    for (int i = 0; i < n; i++) {
        dlg.b[i] = b[i];
        dlg.bw[i] = MIN(MAX(ww(b[i], (int)strlen(b[i])) + 26, 70), 300);
        need += dlg.bw[i] + 14;
    }
    dlg.w = MIN(MAX(dlg.w, need), W - 20);
    use_font(kFontSans, 14, 0);
    int lines = 1, end, len = (int)strlen(dlg.text);
    for (int f = 0; (f = ed_next(dlg.text, len, f, dlg.w - 44, ww, &end)) >= 0;)
        lines++;
    dlg.h = MIN(lines, 14) * lead + 72 + (in ? 38 : 0);
    dlg.x = (W - dlg.w) / 2;
    dlg.y = MAX((H - dlg.h) / 2 - 30, 10);
    for (int i = n - 1, x = dlg.x + dlg.w - 20; i >= 0; i--) {
        dlg.bx[i] = x -= dlg.bw[i];
        x -= 14;
    }
    dlg.down = -1;
    dlg.f = (struct app_field){ in, cap, 1000 };
    dlg.on = app_dirty = true;
    int got = -2;
    while (got == -2) {
        EventRecord e;
        if (!pump(20, &e)) {
            got = -1;
        } else if ((e.what == keyDown || e.what == autoKey) && !(e.modifiers & cmdKey)) {
            int c = (int)(e.message & charCodeMask);
            if (c == 13 || c == 3)
                got = n - 1;
            else if (c == 27)
                got = -1;
            else if (in)
                app_field_key(&dlg.f, c);
        } else if (e.what == mouseDown) {
            Point p = e.where;
            SetPort(app_win);
            GlobalToLocal(&p);
            int hit = -1;
            for (int i = 0; i < n; i++)
                if (p.h >= dlg.bx[i] && p.h < dlg.bx[i] + dlg.bw[i] && p.v >= dlg.y + dlg.h - 40 && p.v < dlg.y + dlg.h - 16)
                    hit = i;
            if (hit < 0)
                continue;
            do {
                SetPort(app_win);
                GetMouse(&p);
                int now = p.h >= dlg.bx[hit] && p.h < dlg.bx[hit] + dlg.bw[hit] && p.v >= dlg.y + dlg.h - 40 && p.v < dlg.y + dlg.h - 16 ? hit : -1;
                if (now != dlg.down) {
                    dlg.down = now;
                    app_dirty = true;
                    app_present();
                }
            } while (StillDown());
            if (dlg.down == hit)
                got = hit;
            dlg.down = -1;
            app_dirty = true;
        }
    }
    dlg.on = false;
    app_dirty = true;
    return got;
}
static void tell(const char *s)
{
    static const char *const ok[] = { "OK" };
    dialog(s, NULL, 0, ok, 1);
    stop_now = false;
}

/* ---- running scripts ---- */
static bool arrived;                    /* at another card: its `on open` is due */
static int ease(int t, int n) { return t * 256 / n * (512 - t * 256 / n) / 256; }
static void turn_to(int card, const char *effect)      /* the page canvas still shows the card before */
{
    int kind = 0;
    static const char *const name[] = { "", "wipe", "slide", "fade", "iris", "blinds" };
    for (int i = 1; i < (int)ARRAY_SIZE(name); i++)
        if (!strcmp(effect, name[i]))
            kind = i;
    if (page_dirty && kind)
        draw_page();                    /* (box.at is new; only things on every card can differ) */
    if (kind) {
        cv_use(&old);
        cv_blit(&page, 0, 0, SB_W, SB_H, 0, 0, -1);
    }
    box.at = card;
    pressed = -1;
    if (!kind) {
        stale();
        return;
    }
    draw_page();
    enum { STEPS = 14 };
    Rect r = { TOP, 0, FOOT, SB_W };
    for (int t = 1; t < STEPS; t++) {
        uint32_t t0 = TickCount();
        int k = ease(t, STEPS);
        cv_use(&app_canvas);
        if (kind == 1 || kind == 2) {
            int x = SB_W * k / 256;
            if (kind == 2)              /* the new one pushes in from the right */
                cv_blit(&old, x, 0, SB_W - x, SB_H, 0, TOP, -1);
            cv_blit(&page, 0, 0, x, SB_H, kind == 1 ? 0 : SB_W - x, TOP, -1);
        } else if (kind == 5) {
            for (int b = 0; b < 12; b++)
                cv_blit(&page, 0, b * 35, SB_W, 35 * k / 256, 0, TOP + b * 35, -1);
        } else {
            const uint32_t *a = Gn(rd32(rd32(GetGWorldPixMap(old.gw))), SB_W * SB_H * 4), *b = Gn(rd32(rd32(GetGWorldPixMap(page.gw))), SB_W * SB_H * 4);
            int rad = 390 * k / 256;
            for (int y = 0; y < SB_H; y++) {
                uint32_t *to = cv_px + (TOP + y) * W;
                const uint32_t *p = a + y * SB_W, *q = b + y * SB_W;
                int dy = (y - SB_H / 2) * (y - SB_H / 2);
                for (int x = 0; x < SB_W; x++)
                    if (kind == 4)
                        to[x] = (x - SB_W / 2) * (x - SB_W / 2) + dy < rad * rad ? q[x] : p[x];
                    else {
                        uint32_t rb = ((p[x] & 0xff00ff00) >> 8) * (uint32_t)(256 - k) + ((q[x] & 0xff00ff00) >> 8) * (uint32_t)k;
                        uint32_t g = ((p[x] & 0xff00ff) * (uint32_t)(256 - k) + (q[x] & 0xff00ff) * (uint32_t)k) >> 8;
                        to[x] = (rb & 0xff00ff00) | (g & 0xff00ff);
                    }
            }
        }
        SetPort(app_win);
        cv_show(&app_canvas, &r, &r);
        while (TickCount() - t0 < 2) {
            EventRecord e;
            if (WaitNextEvent(updateMask, &e, 1, 0) && e.what == updateEvt) {
                BeginUpdate(app_win);
                EndUpdate(app_win);
            }
        }
    }
    app_dirty = true;
}
static void h_go(int card, const char *effect)
{
    turn_to(card, effect);
    arrived = true;
    app_dirty = true;
}
static void h_changed(int i) { if (box.thing[i].card == box.at || !box.thing[i].card) stale(); }
static bool h_play(const char *s)
{
    for (int i = 0; i < (int)ARRAY_SIZE(sound_name); i++)
        if (sb_same(s, (int)strlen(s), sound_name[i], (int)strlen(sound_name[i]))) {
            app_sound(300 + i);
            return true;
        }
    return false;
}
static void h_say(const char *s) { NFSpeak(s, -1, 0); }
static bool h_tell(const char *s)
{
    static const char *const ok[] = { "OK" };
    return dialog(s, NULL, 0, ok, 1) >= 0;
}
static bool h_ask(const char *q, char *a, int cap)
{
    static const char *const b[] = { "Cancel", "OK" };
    return dialog(q, a, cap, b, 2) == 1;
}
static int h_choose(const char *q, const char *const *of, int n) { return dialog(q, NULL, 0, of, n); }
static bool h_wait(int ms)
{
    uint32_t t0 = TickCount(), n = (uint32_t)((ms * 6 + 50) / 100);
    EventRecord e;
    for (;;) {
        uint32_t gone = TickCount() - t0;
        if ((int32_t)gone < 0)
            gone = 0;
        if (gone >= n)
            return pump(0, &e);
        if (!pump(MIN(n - gone, 6u), &e))
            return false;
    }
}
static bool h_breathe(void)
{
    static uint32_t last;
    EventRecord e;
    if (TickCount() - last < 3)
        return true;
    bool on = pump(0, &e);
    last = TickCount();
    return on;
}
static void h_look(int what, char *out, int cap)
{
    Point p;
    if (what < 3) {
        static const char *const month[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
                                             "November", "December" };
        uint32_t now = NFClockNow(), z = now / 86400 + 695361;      /* days since 1 March of the year 0 */
        uint32_t era = z / 146097, doe = z % 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, mon = mp < 10 ? mp + 2 : mp - 10;
        if (what == 2)
            ksnprintf(out, (size_t)cap, "%u", (unsigned)TickCount());
        else if (what == 1)
            ksnprintf(out, (size_t)cap, "%u %s %u", (unsigned)(doy - (153 * mp + 2) / 5 + 1), month[mon], (unsigned)(yoe + era * 400 + (mon < 2)));
        else
            ksnprintf(out, (size_t)cap, "%u:%02u", (unsigned)(now / 3600 % 24), (unsigned)(now / 60 % 60));
        return;
    }
    SetPort(app_win);
    GetMouse(&p);
    ksnprintf(out, (size_t)cap, "%d", what == 3 ? MIN(MAX(p.h, 0), SB_W) : MIN(MAX(p.v - TOP, 0), SB_H));
}
static const struct sb_host host = { h_go, h_changed, h_play, h_say, h_tell, h_ask, h_choose, h_wait, h_breathe, h_look };

static void open_script(int of, int line);
static bool fire(int thing, const char *what, const char *key)
{
    bool did = false;
    running = true;
    stop_now = false;
    arrived = false;
    for (int hops = 0; hops < 12; hops++) {
        struct sb_run r;
        int how = sb_event(&box, &host, thing, what, key, &r);
        did |= how != SB_NONE;
        if (how == SB_WRONG && !app_quit) {
            static const char *const b[] = { "Show Me", "OK" };
            char t[400], who[100];
            const struct sb_thing *th = r.error_thing >= 0 && r.error_thing < box.nthings ? &box.thing[r.error_thing] : NULL;
            if (th)
                ksnprintf(who, sizeof who, "the %s's script%s%s%s", sb_kind_name[th->kind], th->name[0] ? " (" : "", th->name, th->name[0] ? ")" : "");
            else
                ksnprintf(who, sizeof who, "the %s's script", r.error_card ? "card" : "box");
            ksnprintf(t, sizeof t, "Line %d of %s:\n%s", r.error_line, who, r.error);
            running = false;
            stop_now = false;
            if (dialog(t, NULL, 0, b, 2) == 0) {
                editing = true;
                sel = th ? r.error_thing : -1;
                open_script(th ? r.error_thing : r.error_card ? -1 : -2, r.error_line);
            }
            return true;
        }
        if (!arrived || how == SB_STOPPED)
            break;
        arrived = false;
        thing = -1;
        what = "open";
        key = NULL;
    }
    running = false;
    stop_now = false;
    layout();
    return did;
}
static void go_card(int to, const char *effect)
{
    if (to < 1 || to > box.ncards || to == box.at)
        return;
    unfocus();
    sel = -1;
    if (!editing) {
        fire(-1, "close", NULL);
        if (editing || app_quit)        /* it had a mistake, and one went to look */
            return;
        sb_left(box.at);
    }
    turn_to(to, effect);
    if (!editing)
        fire(-1, "open", NULL);
    layout();
}
static void set_mode(bool edit)
{
    unfocus();
    sel = -1;
    tool = TOOL_ARROW;
    editing = edit;
    status[0] = 0;
    stale();
    layout();
    if (!edit) {
        sb_forget();
        fire(-1, "open", NULL);
    } else {
        say_status("Pick a tool and draw on the card, or click a thing to change it.");
    }
}

/* ---- the panel ---- */
static struct pop { int id, x, y, w; char label[60]; } pops[8];
static int npops;
static void add_pop(int id, int x, int y, int w, const char *label)
{
    if (npops < (int)ARRAY_SIZE(pops)) {
        struct pop *p = &pops[npops++];
        p->id = id;
        p->x = x;
        p->y = y;
        p->w = w;
        ksnprintf(p->label, sizeof p->label, "%s", label);
    }
}
enum { SW = 21 };
static int fill_y, ink_y, name_y;       /* where the panel's colours and name are; 0: not there */
static const char *const button_styles[] = { "Plain", "Round", "Clear", "Shadow" };
static const char *const shape_styles[] = { "Box", "Soft Box", "Oval", "Line", "Star", "Heart" };
static const uint8_t sizes[] = { 9, 10, 12, 14, 18, 24, 36, 48, 72 };
static const uint8_t pens[] = { 1, 2, 3, 5, 8, 12, 20 };

static void layout(void)
{
    app_nbuttons = npops = 0;
    fill_y = ink_y = name_y = 0;
    app_dirty = true;
    if (focus == SCRIPT) {
        app_add_button(B_CANCEL, B_PUSH, SB_W - 360, FOOT + 7, 74, 22, "Cancel");
        app_add_button(B_TRY, B_PUSH, SB_W - 278, FOOT + 7, 74, 22, "Check");
        app_add_button(B_DONE, B_PUSH, SB_W - 196, FOOT + 7, 74, 22, "Done");
        add_pop(P_WORDS, 12, FOOT + 7, 170, "Put In a Line");
        return;
    }
    app_add_button(B_MODE, B_PUSH, W - 104, 8, 94, 22, editing ? "Use It" : "Change It");
    app_add_button(B_FIRST, B_PUSH, 10, FOOT + 7, 30, 22, "|<");
    app_add_button(B_BACK, B_PUSH, 44, FOOT + 7, 30, 22, "<");
    app_add_button(B_NEXT, B_PUSH, 78, FOOT + 7, 30, 22, ">");
    app_add_button(B_LAST, B_PUSH, 112, FOOT + 7, 30, 22, ">|");
    if (!editing)
        return;
    app_add_button(B_NEW, B_PUSH, SB_W - 100, FOOT + 7, 90, 22, "New Card");
    int x = PX + 12, y = TOP + 34, w = PW - 24;
    name_y = y + 16;
    y += 50;
    if (sel < 0) {
        fill_y = y + 16;
        y += 16 + 2 * SW + 18;
        app_add_button(B_CSCRIPT, B_PUSH, x, y, w, 22, "This Card's Script\xc9");
        app_add_button(B_BSCRIPT, B_PUSH, x, y + 28, w, 22, "The Whole Box's Script\xc9");
        app_add_button(B_CCOPY, B_PUSH, x, y + 70, w, 22, "Another Card Like This");
        app_add_button(B_CDELETE, B_PUSH, x, y + 98, w, 22, "Throw This Card Away");
        app_button(B_CDELETE)->off = box.ncards < 2;
        return;
    }
    const struct sb_thing *t = &box.thing[sel];
    char s[60];
    bool words = t->kind <= SB_LABEL;
    if (t->kind == SB_PICTURE) {
        int a = art_find(sb_str(t->text));
        const char *n = sb_str(t->text);
        for (const char *p = n; a < 0 && *p; p++)
            if (*p == '/')
                n = p + 1;
        add_pop(P_PICTURE, x, y, w, n);
        y += 30;
    } else if (t->kind != SB_DRAWING) {
        add_pop(P_STYLE, x, y, words ? 88 : 122, words ? button_styles[MIN(t->style, SB_STYLES - 1)] : shape_styles[MIN(t->style, SB_SHAPES - 1)]);
    }
    if (words) {
        const char *f = "Other";
        for (int i = 0; i < (int)ARRAY_SIZE(fonts); i++)
            if (fonts[i].font == t->font)
                f = fonts[i].name;
        add_pop(P_FONT, x + 94, y, w - 94, f);
        y += 28;
        ksnprintf(s, sizeof s, "%d", t->size);
        add_pop(P_SIZE_, x, y, 60, s);
        app_add_button(B_BOLD, B_CHECK, x + 70, y, 46, 20, "Bold");
        app_add_button(B_ITALIC, B_CHECK, x + 130, y, 46, 20, "Slanted");
        app_button(B_BOLD)->on = t->face & 1;
        app_button(B_ITALIC)->on = t->face & 2;
        y += 26;
    } else if (t->kind != SB_PICTURE) {
        ksnprintf(s, sizeof s, "Pen %d", t->size);
        add_pop(P_SIZE_, t->kind == SB_DRAWING ? x : x + 130, y, 84, s);
        y += 28;
    }
    if (t->kind != SB_PICTURE && t->kind != SB_DRAWING) {
        fill_y = y + 14;
        y += 14 + 2 * SW + 6;
    }
    if (t->kind != SB_PICTURE) {
        ink_y = y + 14;
        y += 14 + 2 * SW + 8;
    }
    if (words) {
        app_add_button(B_CENTRE, B_CHECK, x, y, 120, 18, "In the middle");
        app_button(B_CENTRE)->on = t->centred;
        y += 20;
    }
    app_add_button(B_HIDDEN, B_CHECK, x, y, 120, 18, "Hidden");
    app_button(B_HIDDEN)->on = t->hidden;
    y += 20;
    app_add_button(B_EVERY, B_CHECK, x, y, 130, 18, "On every card");
    app_button(B_EVERY)->on = !t->card;
    y += 26;
    add_pop(P_ACTION, x, y, w, "When It Is Clicked");
    app_add_button(B_SCRIPT, B_PUSH, x, y + 28, 104, 22, "Script\xc9");
    app_add_button(B_DELETE, B_PUSH, x + w - 104, y + 28, 104, 22, "Throw Away");
}

static uint32_t palette(int i) { return i < 3 ? sb_colours[i].c : i < 19 ? sb_colours[i + 1].c : 0xd9c8f4; }     /* (grey is there twice) */
static void draw_swatches(int y, uint32_t now, const char *what)
{
    cv_text(PX + 12, y - 4, what, 0x4a4a56);
    for (int i = 0; i < 20; i++) {
        int x = PX + 12 + i % 10 * SW, yy = y + i / 10 * SW;
        uint32_t c = palette(i);
        cv_rect(x, yy, SW - 3, SW - 3, c == now ? 0x2a50c8 : 0x8a8a94);
        int in = c == now ? 2 : 1;
        cv_rect(x + in, yy + in, SW - 3 - 2 * in, SW - 3 - 2 * in, c);
    }
}
static int list_from(void) { return MAX(1, MIN(box.at - 10, box.ncards - 21)); }
static void card_title(int i, char *t, size_t n)
{
    if (box.card[i].name[0])
        ksnprintf(t, n, "%s", box.card[i].name);
    else
        ksnprintf(t, n, "Card %d", i);
}

static const uint8_t *tool_icon(int i)          /* 16 x 16, a bit each */
{
    static const uint8_t bits[TOOLS][32] = {
        { 0x40, 0, 0x60, 0, 0x70, 0, 0x78, 0, 0x7c, 0, 0x7e, 0, 0x7f, 0, 0x7f, 0x80, 0x7f, 0xc0, 0x7e, 0, 0x6e, 0, 0x47, 0, 0x07, 0, 0x03, 0x80, 0x03, 0x80, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0x3f, 0xfc, 0x40, 0x02, 0x80, 0x01, 0x80, 0x01, 0x9f, 0xf9, 0x9f, 0xf9, 0x80, 0x01, 0x80, 0x01, 0x40, 0x02, 0x3f, 0xfc, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0xff, 0xff, 0x80, 0x01, 0xb0, 0x01, 0x90, 0x01, 0x90, 0x01, 0x90, 0x01, 0x90, 0x01, 0x90, 0x01, 0x90, 0x01, 0xb0, 0x01, 0x80, 0x01, 0xff, 0xff, 0, 0, 0, 0 },
        { 0, 0, 0x7f, 0xfe, 0x7f, 0xfe, 0x61, 0x86, 0x41, 0x82, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0x80, 0x07, 0xe0, 0x07, 0xe0, 0, 0 },
        { 0, 0, 0xff, 0xff, 0x80, 0x01, 0x80, 0x19, 0x80, 0x3d, 0x80, 0x3d, 0x80, 0x19, 0x88, 0x01, 0x9c, 0x01, 0xbe, 0x21, 0xff, 0x71, 0xff, 0xf9, 0xff, 0xfd, 0xff, 0xff, 0xff, 0xff, 0, 0 },
        { 0, 0, 0x07, 0x80, 0x18, 0x60, 0x20, 0x10, 0x20, 0x10, 0x40, 0x08, 0x40, 0x08, 0x40, 0xff, 0x40, 0x89, 0x20, 0x91, 0x20, 0x91, 0x18, 0xe1, 0x07, 0x81, 0, 0x81, 0, 0xff, 0, 0 },
        { 0, 0x0c, 0, 0x1e, 0, 0x3f, 0, 0x7e, 0, 0xfc, 0x01, 0xf8, 0x03, 0xf0, 0x07, 0xe0, 0x0f, 0xc0, 0x1f, 0x80, 0x1f, 0, 0x26, 0, 0x38, 0, 0x60, 0, 0x40, 0, 0, 0 },
    };
    return bits[i];
}
enum { TOOLX = 12, TOOLW = 68 };

static void draw_script(void)
{
    cv_rect(0, TOP, SB_W, SB_H, 0xfbfbf6);
    cv_rect(0, TOP, 36, SB_H, 0xe9e9e2);
    use_font(kFontMono, 12, 0);
    int line, x, from = 0, end, next = 0, n = 1;
    ed_place(&ed, ed.at, 100000, ww, &line, &x);
    int rows = (SB_H - 12) / lead;
    if (line < script_top)
        script_top = line;
    if (line >= script_top + rows)
        script_top = line - rows + 1;
    for (int k = 0; next >= 0 && k < script_top + rows; k++, from = next, n++) {
        next = ed_next(ed.s, ed.n, from, 100000, ww, &end);
        if (k < script_top)
            continue;
        char t[12];
        int y = TOP + 6 + (k - script_top) * lead;
        ksnprintf(t, sizeof t, "%d", n);
        cv_text(30 - cv_width(t), y + asc, t, 0xa0a09a);
    }
    draw_words(ed.s, 44, TOP + 6, 100000, rows * lead, false, false, 0x202030, &ed, script_top);
}

static void draw(void)
{
    if (page_dirty)
        draw_page();
    cv_use(&app_canvas);
    for (int y = 0; y < TOP; y++)
        cv_rect(0, y, W, 1, y == TOP - 1 ? 0x8a8a94 : cv_mix(0xf2f2f6, 0xcfcfd8, y * 256 / TOP));
    cv_rect(0, FOOT, SB_W, H - FOOT, 0xdcdce4);
    cv_rect(0, FOOT, SB_W, 1, 0x8a8a94);
    char t[140];
    cv_font(kFontSans, 12, 0);
    if (focus == SCRIPT) {
        char who[90];
        if (script_of >= 0)
            ksnprintf(who, sizeof who, "%s %s", kind_name[box.thing[script_of].kind], box.thing[script_of].name[0] ? box.thing[script_of].name : sb_str(box.thing[script_of].text));
        else
            card_title(box.at, who, sizeof who);
        who[50] = 0;
        ksnprintf(t, sizeof t, script_of == -2 ? "The script of the whole box" : "The script of: %s", who);
        cv_font(kFontSans, 14, 1);
        cv_text(12, 24, t, 0x24242e);
        draw_script();
    } else if (editing) {
        for (int i = 0; i < TOOLS; i++) {
            int x = TOOLX + i * (TOOLW + 4);
            bool on = tool == i;
            cv_box(x, 4, TOOLW, 30, 5, on ? 0x3a4a80 : 0xb4b4be, on ? 0x2c3a68 : 0x9a9aa6);
            cv_box(x + 1, 5, TOOLW - 2, 28, 4, on ? 0x6a86d0 : 0xfafafc, on ? 0x4a66b0 : 0xdedee6);
            const uint8_t *b = tool_icon(i);
            uint32_t ink = on ? 0xffffff : 0x2a2a36;
            for (int k = 0; k < 256; k++)
                if (b[k / 8] & 0x80 >> k % 8)
                    cv_set(x + 5 + k % 16, 11 + k / 16, ink);
            cv_font(kFontSans, 11, 0);
            cv_text(x + 24, 23, tool_name[i], ink);
        }
    } else {
        cv_font(kFontSans, 14, 1);
        card_title(box.at, t, sizeof t);
        cv_text(12, 25, t, 0x24242e);
    }
    if (focus != SCRIPT)
        cv_blit(&page, 0, 0, SB_W, SB_H, 0, TOP, -1);

    /* the panel */
    cv_rect(SB_W, TOP, 1, H - TOP, 0x8a8a94);
    cv_rect(PX, TOP, PW, H - TOP, 0xe9e9ef);
    cv_font(kFontSans, 14, 1);
    if (focus == SCRIPT) {
        static const char help[] =
            "on click \xc9 end\non open, on key, on tick\n\ngo next   go to \"Name\"\n  with wipe, slide, fade, iris\nput 5 into score\nadd 1 to score\nput score into \"Box\"\n"
            "if score > 3 then \xc9 else \xc9 end\nrepeat 5 \xc9 end\nshow \"Duck\"   hide me\nmove \"Duck\" by 10, 0\nset colour of me to red\ntell \"Hello\"   say \"Hello\"\n"
            "ask \"Your name?\"   (answer)\nchoose \"Way?\", \"Left\", \"Right\"\nplay \"ding\"   wait 1\nrandom(6)   card   time\n-- a note to yourself";
        cv_text(PX + 12, TOP + 24, "What one can write", 0x24242e);
        use_font(kFontSans, 11, 0);
        lead = 20;
        draw_words(help, PX + 12, TOP + 34, PW - 20, H - TOP - 40, false, false, 0x3a3a48, NULL, 0);
    } else if (!editing) {
        cv_text(PX + 12, TOP + 24, "Cards", 0x24242e);
        cv_font(kFontSans, 12, 0);
        for (int k = 0, i = list_from(); k < 22 && i <= box.ncards; k++, i++) {
            int y = TOP + 32 + k * 19;
            if (i == box.at)
                cv_box(PX + 6, y, PW - 12, 18, 4, 0x4a66b0, 0x3c559a);
            card_title(i, t, sizeof t);
            while (t[0] && cv_width(t) > PW - 36)
                t[strlen(t) - 1] = 0;
            cv_text(PX + 14, y + 13, t, i == box.at ? 0xffffff : 0x2a2a36);
        }
    } else {
        const struct sb_thing *th = sel >= 0 ? &box.thing[sel] : NULL;
        cv_text(PX + 12, TOP + 24, th ? kind_name[th->kind] : "This Card", 0x24242e);
        cv_font(kFontSans, 11, 0);
        cv_text(PX + 12, name_y - 4, "Its name", 0x4a4a56);
        cv_font(kFontSans, 12, 0);
        struct app_field f = { focus == NAME ? ebuf : (char *)(uintptr_t)(th ? th->name : box.card[box.at].name), SB_NAME, focus == NAME ? ed.at : 0 };
        app_field_draw(&f, PX + 12, name_y, PW - 24, 22, focus == NAME);
        cv_font(kFontSans, 11, 0);
        if (fill_y)
            draw_swatches(fill_y, th ? th->colour : box.card[box.at].colour, "Its colour");
        if (ink_y)
            draw_swatches(ink_y, th->ink, th->kind <= SB_LABEL ? "Its words' colour" : "Its line's colour");
    }
    if (editing && focus != SCRIPT) {
        for (int i = 0; i < box.nthings; i++) {         /* outlines */
            const struct sb_thing *q = &box.thing[i];
            if (i == sel || (q->card && q->card != box.at) || (!q->hidden && !(q->kind == SB_LABEL && q->style == SB_CLEAR) && q->card))
                continue;
            uint32_t c = q->hidden ? 0xc06060 : q->card ? 0xb4b4c0 : 0x5fa87a;
            for (int k = 0; k < 2 * (q->w + q->h); k++) {
                int x = k < q->w ? k : k < q->w + q->h ? q->w - 1 : k < 2 * q->w + q->h ? 2 * q->w + q->h - k : 0;
                int y = k < q->w ? 0 : k < q->w + q->h ? k - q->w : k < 2 * q->w + q->h ? q->h - 1 : 2 * (q->w + q->h) - k;
                x += q->x;
                y += q->y;
                if (k % 6 < 3 && x >= 0 && x < SB_W && y >= 0 && y < SB_H)
                    cv_set(x, TOP + y, c);
            }
            if (q->hidden && q->x >= 0 && q->x < SB_W - 40 && q->y > 0 && q->y < SB_H - 14) {
                cv_font(kFontSans, 10, 0);
                cv_text(q->x + 3, TOP + q->y + 11, q->name[0] ? q->name : "hidden", 0xb05050);
            }
        }
        if (sel >= 0) {
            const struct sb_thing *q = &box.thing[sel];
            for (int k = 0; k < 2; k++) {
                int x0 = MAX(q->x - 1, 0), x1 = MIN(q->x + q->w + 1, SB_W), y0 = MAX(q->y - 1, 0), y1 = MIN(q->y + q->h + 1, SB_H);
                int y = k ? q->y + q->h : q->y - 1, x = k ? q->x + q->w : q->x - 1;
                if (y >= 0 && y < SB_H)
                    cv_rect(x0, TOP + y, x1 - x0, 1, 0x2a62e0);
                if (x >= 0 && x < SB_W)
                    cv_rect(x, TOP + y0, 1, y1 - y0, 0x2a62e0);
            }
            for (int k = 0; k < 9; k++) {
                int x = q->x + q->w * (k % 3) / 2, y = q->y + q->h * (k / 3) / 2;
                if (k == 4 || x < 0 || x >= SB_W || y < 0 || y >= SB_H)
                    continue;
                int l = MAX(x - 3, 0), u = MAX(y - 3, 0), r = MIN(x + 4, SB_W), b = MIN(y + 4, SB_H);
                cv_rect(l, TOP + u, r - l, b - u, 0x2a62e0);
                cv_rect(l + 1, TOP + u + 1, r - l - 2, b - u - 2, 0xffffff);
            }
        }
    }
    if (focus != SCRIPT) {
        cv_font(kFontSans, 12, 0);
        if (status[0])
            ksnprintf(t, sizeof t, "%s", status);
        else
            ksnprintf(t, sizeof t, "Card %d of %d", box.at, box.ncards);
        cv_text(152, FOOT + 23, t, 0x3a3a46);
    } else if (status[0]) {
        cv_font(kFontSans, 11, 0);
        cv_text(PX + 12, H - 12, status, 0xa03030);
    }
    for (int i = 0; i < npops; i++) {
        const struct pop *p = &pops[i];
        cv_box(p->x, p->y, p->w, 22, 5, 0x6a6a76, 0x4a4a56);
        cv_box(p->x + 1, p->y + 1, p->w - 2, 20, 4, 0xfdfdfe, 0xdadae2);
        cv_font(kFontSans, 12, 0);
        ksnprintf(t, sizeof t, "%s", p->label);
        while (t[0] && cv_width(t) > p->w - 28)
            t[strlen(t) - 1] = 0;
        cv_text(p->x + 8, p->y + 15, t, 0x1c1c24);
        cv_begin();
        int ax_ = (p->x + p->w - 11) * 16, ay_ = (p->y + 11) * 16;
        cv_pt(ax_ - 64, ay_ - 32); cv_pt(ax_ + 64, ay_ - 32); cv_pt(ax_, ay_ + 48);
        cv_close();
        cv_fill(0x3a3a46, 0x3a3a46);
    }
    app_draw_buttons();
    if (dlg.on)
        draw_dialog();
}

/* ---- typing ---- */
static void put_back_words(void)        /* what was typed so far, into the thing or its name */
{
    if (!typed && focus != SCRIPT && editing) {
        snap();                         /* once, before the first letter */
        typed = true;
    }
    if (focus == WORDS && sel >= 0) {
        sb_set(&box.thing[sel].text, ed.s, ed.n);
    } else if (focus == NAME) {
        char *to = sel >= 0 ? box.thing[sel].name : box.card[box.at].name;
        ksnprintf(to, SB_NAME, "%s", ed.s);
    }
    if (focus != SCRIPT)
        changed_box();
}
static void begin_words(int i)
{
    sel = i;
    ksnprintf(ebuf, sizeof ebuf, "%s", sb_str(box.thing[i].text));
    ed_begin(&ed, ebuf, box.thing[i].kind == SB_BUTTON ? 200 : SB_TEXT_MAX);
    focus = WORDS;
    typed = false;
    stale();
}
static void begin_name(void)
{
    ksnprintf(ebuf, sizeof ebuf, "%s", sel >= 0 ? box.thing[sel].name : box.card[box.at].name);
    ed_begin(&ed, ebuf, SB_NAME);
    focus = NAME;
    typed = false;
    app_dirty = true;
}
static char **script_slot(void)
{
    return script_of >= 0 ? &box.thing[script_of].script : script_of == -1 ? &box.card[box.at].script : &box.card[0].script;
}
static void open_script(int of, int line)
{
    unfocus();
    script_of = of;
    const char *s = sb_str(*script_slot());
    ksnprintf(ebuf, sizeof ebuf, "%s", s);
    if (!ebuf[0])
        ksnprintf(ebuf, sizeof ebuf, of == -2 ? "" : of == -1 ? "on open\n  \nend\n" : "on click\n  \nend\n");
    ed_begin(&ed, ebuf, SB_TEXT_MAX);
    int at = s[0] ? 0 : of == -2 ? 0 : of == -1 ? 10 : 11;
    for (int i = 0; line > 1 && ebuf[i]; i++)
        if (ebuf[i] == '\n' && --line == 1)
            at = i + 1;
    ed_move(&ed, at, false);
    script_top = 0;
    status[0] = 0;
    focus = SCRIPT;
    layout();
}
static void check_script(void)
{
    struct sb_run r;
    if (sb_check(ed.s, &r)) {
        say_status("I can read all of it.");
        return;
    }
    ksnprintf(status, sizeof status, "Line %d: %s", r.error_line, r.error);
    int at = 0;
    for (int i = 0, line = r.error_line; line > 1 && ed.s[i]; i++)
        if (ed.s[i] == '\n' && --line == 1)
            at = i + 1;
    ed_move(&ed, at, false);
    app_dirty = true;
}
static void close_script(bool keep_it)
{
    if (keep_it) {
        char **slot = script_slot();
        const char *was = sb_str(*slot);
        if (strcmp(was, ed.s)) {
            snap();
            if (!sb_set(slot, ed.s, ed.n))
                tell("There isn't enough memory for that script.");
        }
    }
    focus = NOWHERE;
    status[0] = 0;
    struct sb_run r;
    if (keep_it && !sb_check(ebuf, &r))
        ksnprintf(status, sizeof status, "That script has a mistake in line %d.", r.error_line);
    layout();
    stale();
}

static bool edit_key(int ch, int mods)  /* true: it was for what is being typed */
{
    int width = 100000;
    bool more = mods & shiftKey, was = ed.at != ed.from;
    int n = ed.n;
    cv_use(&app_canvas);
    if (focus == WORDS) {
        const struct sb_thing *t = &box.thing[sel];
        use_font(t->font, t->size, t->face);
        width = t->w - (t->kind == SB_LABEL && t->style == SB_CLEAR ? 4 : 12);
    } else if (focus == SCRIPT) {
        use_font(kFontMono, 12, 0);
    } else {
        use_font(kFontSans, 12, 0);
    }
    blink = true;
    bool word = mods & optionKey;
    switch (ch) {
    case 28:
        if (was && !more)
            ed_move(&ed, MIN(ed.at, ed.from), false);
        else {
            int at = ed.at - 1;
            while (word && at > 0 && (sb_letter(ed.s[at - 1]) || sb_digit(ed.s[at - 1])))
                at--;
            ed_move(&ed, at, more);
        }
        break;
    case 29:
        if (was && !more)
            ed_move(&ed, MAX(ed.at, ed.from), false);
        else {
            int at = ed.at + 1;
            while (word && at < ed.n && (sb_letter(ed.s[at]) || sb_digit(ed.s[at])))
                at++;
            ed_move(&ed, at, more);
        }
        break;
    case 30: ed_updown(&ed, -1, more, width, ww); break;
    case 31: ed_updown(&ed, 1, more, width, ww); break;
    case 11: ed_updown(&ed, -20, more, width, ww); break;
    case 12: ed_updown(&ed, 20, more, width, ww); break;
    case 1:  ed_move(&ed, 0, more); break;
    case 4:  ed_move(&ed, ed.n, more); break;
    case 8:  ed_rub(&ed, false); break;
    case 127: ed_rub(&ed, true); break;
    case 27:
    case 3:
        if (focus == SCRIPT)
            return true;
        unfocus();
        stale();
        return true;
    case 9:
        if (focus != SCRIPT)
            return false;
        ed_type(&ed, "  ", 2);
        break;
    case 13:
        if (focus == NAME) {
            unfocus();
            return true;
        }
        if (focus == WORDS && !editing && box.thing[sel].h < 2 * lead + 8)
            return false;               /* a field with one line */
        ed_type(&ed, "\n", 1);
        if (focus == SCRIPT) {          /* as far in as the line above */
            int a = ed.at - 1, k = 0;
            while (a > 0 && ed.s[a - 1] != '\n')
                a--;
            while (ed.s[a + k] == ' ')
                k++;
            char pad[40];
            memset(pad, ' ', sizeof pad);
            ed_type(&ed, pad, MIN(k, 40));
        }
        break;
    default:
        if (ch < 32)
            return false;
        char c = (char)ch;
        if (!ed_type(&ed, &c, 1))
            SysBeep(5);
    }
    if (ed.n != n || ch == 8 || ch >= 32 || ch == 13)
        put_back_words();
    if (focus == SCRIPT)
        status[0] = 0;
    stale();
    return true;
}

/* ---- the clipboard: text, or a box with one card of things on it ---- */
#define SCRAP FOUR_CC('N', 'f', 'S', 'b')
static void to_scrap(OSType type, const void *p, int n)
{
    Ptr g = NewPtr(MAX(n, 1));
    if (!g)
        return;
    memcpy(Gn(g, (uint32_t)MAX(n, 1)), p, (size_t)n);
    ZeroScrap();
    PutScrap(n, type, g);
    DisposePtr(g);
}
static void copy(void)
{
    if (focus != NOWHERE) {
        if (ed.at != ed.from)
            to_scrap(FOUR_CC('T', 'E', 'X', 'T'), ed.s + MIN(ed.at, ed.from), ABS(ed.at - ed.from));
        return;
    }
    if (sel < 0)
        return;
    sb_new(&other);
    struct sb_thing *t = &other.thing[0];
    *t = box.thing[sel];
    t->card = 1;
    other.nthings = 1;                  /* its words are still the box's own... */
    int n = sb_save(&other, NULL, 0);
    Ptr g = NewPtr(n);
    if (g) {
        sb_save(&other, Gn(g, (uint32_t)n), n);
        ZeroScrap();
        PutScrap(n, SCRAP, g);
        DisposePtr(g);
    }
    t->text = t->script = NULL;         /* ...so they aren't thrown away with it */
    sb_empty(&other);
}
static void paste(void)
{
    uint32_t off;
    Handle h = NewHandle(0);
    if (!h)
        return;
    if (focus != NOWHERE) {
        int n = (int)GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off);
        if (n > 0) {
            if (!ed_type(&ed, Gn(deref(h), (uint32_t)n), n))
                say_status("That is too much to put here.");
            if (focus == NAME)
                for (int i = 0; i < ed.n; i++)
                    if (ed.s[i] == '\n')
                        ed.s[i] = ' ';
            put_back_words();
        }
    } else if (editing) {
        int n = (int)GetScrap(h, SCRAP, &off);
        HLock(h);
        if (n > 0 && !sb_load(&other, Gn(deref(h), (uint32_t)n), n) && other.nthings) {
            snap();
            for (int k = 0; k < other.nthings && box.nthings < SB_THINGS; k++) {
                struct sb_thing *t = &box.thing[box.nthings], *o = &other.thing[k];
                *t = *o;                /* its words move over with it */
                o->text = o->script = NULL;
                t->card = box.at;
                for (int i = 0; i < box.nthings; i++)
                    if (box.thing[i].card == box.at && box.thing[i].x == t->x && box.thing[i].y == t->y) {
                        t->x += 15;
                        t->y += 15;
                        i = -1;
                    }
                sel = box.nthings++;
            }
            sb_empty(&other);
        } else if ((n = (int)GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off)) > 0) {
            snap();
            int i = sb_add_thing(&box, box.at, SB_LABEL, 60, 60);
            if (i >= 0) {
                box.thing[i].size = 14;
                box.thing[i].w = 400;
                box.thing[i].h = 200;
                sb_set(&box.thing[i].text, Gn(deref(h), (uint32_t)n), n);
                sel = i;
            }
        }
    }
    DisposeHandle(h);
    stale();
    layout();
}
static void throw_away(void)
{
    if (focus != NOWHERE) {
        ed_rub(&ed, true);
        put_back_words();
    } else if (editing && sel >= 0) {
        snap();
        sb_cut_thing(&box, sel);
        sel = -1;
        stale();
        layout();
    }
}

/* ---- pop-up menus ---- */
static int choose_from(const char *const *items, int n, int now, const struct pop *at)
{
    uint8_t s[70];
    MenuHandle m = NewMenu(200, nf_pstr(s, "x"));
    if (!m)
        return -1;
    n = MIN(n, 40);
    for (int i = 0; i < n; i++) {
        AppendMenu(m, nf_pstr(s, items[i][0] == '-' && !items[i][1] ? "(-" : "x"));
        if (items[i][0] != '-' || items[i][1])
            SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(s, items[i][0] ? items[i] : " "));
    }
    if (now >= 0)
        CheckItem(m, (int16_t)(now + 1), true);
    Point p = { (int16_t)at->y, (int16_t)at->x };
    SetPort(app_win);
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)(MAX(now, 0) + 1)) & 0xffff) - 1;
    DisposeMenu(m);
    SetPort(app_win);
    app_dirty = true;
    return k;
}

static void add_line(int thing, const char *line)      /* to what it does when it is clicked */
{
    static char s[SB_TEXT_MAX + 200];
    const char *was = sb_str(box.thing[thing].script);
    int at = -1, n = (int)strlen(was);
    if (n + (int)strlen(line) > SB_TEXT_MAX - 40)
        return;
    begin(&box, &host, NULL);
    int kind = n ? find_on(was, "click", true) : 0;
    if (kind == 1) {
        skip();
        for (at = S.tpos; at > 0 && was[at - 1] != '\n';)
            at--;
    }
    snap();
    if (!S.how && kind == 1)
        ksnprintf(s, (size_t)at + 1, "%s", was), ksnprintf(s + at, sizeof s - (size_t)at, "  %s\n%s", line, was + at);
    else if (!S.how && kind == 2)
        ksnprintf(s, sizeof s, "%s%s%s\n", was, was[n - 1] == '\n' ? "" : "\n", line);
    else
        ksnprintf(s, sizeof s, "%s%son click\n  %s\nend\n", was, n && was[n - 1] != '\n' ? "\n" : "", line);
    sb_set(&box.thing[thing].script, s, -1);
    char t[120];
    ksnprintf(t, sizeof t, "When it is clicked: %s", line);
    say_status(t);
}
static void unquote(char *s)            /* a " can't be inside a string */
{
    for (; *s; s++)
        if (*s == '"')
            *s = '\'';
}
static void pop_action(const struct pop *at)
{
    static const char *const items[] = { "Go to the Next Card", "Go to the Card Before", "Go Back", "Go to a Card\xc9", "-", "Play a Sound\xc9", "Say Something\xc9",
                                         "Show a Message\xc9", "-", "Hide This", "Forget All This" };
    static const char *const ok[] = { "Cancel", "OK" };
    int k = choose_from(items, (int)ARRAY_SIZE(items), -1, at);
    char line[300], words[200] = "";
    switch (k) {
    case 0: add_line(sel, "go next"); break;
    case 1: add_line(sel, "go previous"); break;
    case 2: add_line(sel, "go back"); break;
    case 3:
        if (dialog("Which card? Its name, or its number.", words, SB_NAME, ok, 2) != 1 || !words[0])
            break;
        if (!sb_find_card(&box, words, (int)strlen(words))) {
            tell("There is no card with that name or number.");
            break;
        }
        unquote(words);
        ksnprintf(line, sizeof line, "go to \"%s\"", words);
        add_line(sel, line);
        break;
    case 5:
        if (dialog("Which sound? ding, pop, boop, chime, tada, buzz, splash, quack, drum or click", words, 20, ok, 2) != 1 || !words[0])
            break;
        if (!h_play(words)) {
            tell("There is no sound of that name.");
            break;
        }
        unquote(words);
        ksnprintf(line, sizeof line, "play \"%s\"", words);
        add_line(sel, line);
        break;
    case 6:
    case 7:
        if (dialog(k == 6 ? "What should the computer say aloud?" : "What should the message be?", words, sizeof words, ok, 2) != 1 || !words[0])
            break;
        unquote(words);
        ksnprintf(line, sizeof line, "%s \"%s\"", k == 6 ? "say" : "tell", words);
        add_line(sel, line);
        break;
    case 9: add_line(sel, "hide me"); break;
    case 10:
        snap();
        sb_set(&box.thing[sel].script, NULL, 0);
        say_status("It does nothing now.");
        break;
    }
    app_dirty = true;
}

static bool pick_file(char *path, int cap)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (!r.sfGood)
        return false;
    FSSpec f = r.sfFile;
    NFPictureInfo info;
    int32_t ref = NFOpenPicture(&f, &info);
    if (ref <= 0 || NFSpecToPath(&f, path, cap)) {
        tell("That isn't a picture Shoebox can show. It knows PNG, JPEG, GIF and BMP.");
        return false;
    }
    NFClosePicture(ref);
    return true;
}
static void pop_picture(const struct pop *at)
{
    const char *list[ARRAY_SIZE(art) + 2];
    int n = 0;
    for (; n < (int)ARRAY_SIZE(art); n++)
        list[n] = art[n].name;
    list[n++] = "-";
    list[n++] = "A Picture File\xc9";
    int k = choose_from(list, n, art_find(sb_str(box.thing[sel].text)), at);
    char path[256];
    if (k < 0)
        return;
    if (k < (int)ARRAY_SIZE(art)) {
        snap();
        sb_set(&box.thing[sel].text, art[k].name, -1);
    } else if (pick_file(path, sizeof path)) {
        snap();
        sb_set(&box.thing[sel].text, path, -1);
        int i = pic_open(path);
        if (i >= 0) {                   /* its own shape, no bigger than fits */
            struct sb_thing *t = &box.thing[sel];
            int w = MAX(pics[i].info.width, 1), h = MAX(pics[i].info.height, 1), room_w = SB_W - MAX(t->x, 0), room_h = SB_H - MAX(t->y, 0);
            room_w = MIN(MAX(room_w, 60), 320);
            room_h = MIN(MAX(room_h, 60), 280);
            if ((int64_t)w * room_h > (int64_t)h * room_w)
                t->w = MIN(w, room_w), t->h = MAX((int)((int64_t)h * t->w / w), 1);
            else
                t->h = MIN(h, room_h), t->w = MAX((int)((int64_t)w * t->h / h), 1);
        }
    }
    stale();
}

static void pop(const struct pop *p0)
{
    struct pop p = *p0;
    struct sb_thing *t = sel >= 0 ? &box.thing[sel] : NULL;
    int k;
    if (p.id != P_WORDS)
        unfocus();
    switch (p.id) {
    case P_WORDS: {
        static const char *const lines[] = {
            "go next", "go to \"Card\" with wipe", "put 0 into score", "add 1 to score", "put score into \"Box\"", "-", "if score > 3 then\n  \nend", "repeat 5\n  \nend",
            "-", "show \"Duck\"", "hide \"Duck\"", "move \"Duck\" by 10, 0", "set colour of me to red", "-", "tell \"Hello\"", "ask \"What is your name?\"",
            "choose \"Which way?\", \"Left\", \"Right\"", "say \"Hello\"", "play \"ding\"", "wait 1",
        };
        const char *show[ARRAY_SIZE(lines)];
        for (int i = 0; i < (int)ARRAY_SIZE(lines); i++)
            show[i] = i == 6 ? "if score > 3 then \xc9 end" : i == 7 ? "repeat 5 \xc9 end" : lines[i];
        k = choose_from(show, (int)ARRAY_SIZE(lines), -1, &p);
        if (k < 0 || lines[k][0] == '-')
            break;
        int a = ed.at;                  /* on a line of its own, as far in as this one */
        while (a > 0 && ed.s[a - 1] != '\n')
            a--;
        int in = 0;
        while (ed.s[a + in] == ' ')
            in++;
        bool blank = !ed.s[a + in] || ed.s[a + in] == '\n';
        if (!blank) {
            int e = ed.at;
            while (ed.s[e] && ed.s[e] != '\n')
                e++;
            ed_move(&ed, e, false);
        } else {
            ed_move(&ed, a + in, false);
        }
        char pad[24];
        memset(pad, ' ', sizeof pad);
        in = MIN(in, 24);
        if (!blank) {
            ed_type(&ed, "\n", 1);
            ed_type(&ed, pad, in);
        }
        for (const char *s = lines[k]; *s; s++) {
            ed_type(&ed, s, 1);
            if (*s == '\n')
                ed_type(&ed, pad, in);
        }
        break;
    }
    case P_STYLE:
        k = t->kind <= SB_LABEL ? choose_from(button_styles, SB_STYLES, t->style, &p) : choose_from(shape_styles, SB_SHAPES, t->style, &p);
        if (k >= 0) {
            snap();
            t->style = (uint8_t)k;
        }
        break;
    case P_FONT: {
        const char *list[ARRAY_SIZE(fonts)];
        int now = -1;
        for (int i = 0; i < (int)ARRAY_SIZE(fonts); i++) {
            list[i] = fonts[i].name;
            if (fonts[i].font == t->font)
                now = i;
        }
        if ((k = choose_from(list, (int)ARRAY_SIZE(fonts), now, &p)) >= 0) {
            snap();
            t->font = (uint8_t)fonts[k].font;
        }
        break;
    }
    case P_SIZE_: {
        const uint8_t *of = t->kind <= SB_LABEL ? sizes : pens;
        int n = t->kind <= SB_LABEL ? (int)ARRAY_SIZE(sizes) : (int)ARRAY_SIZE(pens), now = -1;
        char s[9][8];
        const char *list[9];
        for (int i = 0; i < n; i++) {
            ksnprintf(s[i], sizeof s[i], "%d", of[i]);
            list[i] = s[i];
            if (of[i] == t->size)
                now = i;
        }
        if ((k = choose_from(list, n, now, &p)) >= 0) {
            snap();
            t->size = of[k];
        }
        break;
    }
    case P_PICTURE: pop_picture(&p); break;
    case P_ACTION:  pop_action(&p); break;
    }
    stale();
    layout();
}

/* ---- the mouse ---- */
static enum { D_NONE, D_MOVE, D_SIZE, D_NEW, D_DRAW, D_TEXT, D_PRESS } dragging;
static int from_x, from_y, handle_, was_x, was_y, was_w, was_h;
static bool moved;
static struct { int16_t x, y; bool first; } ink[2400];
static int nink;
static uint32_t inked_at;

static int text_at(int x, int y)        /* the place in what is being typed */
{
    cv_use(&app_canvas);
    if (focus == SCRIPT) {
        use_font(kFontMono, 12, 0);
        return ed_point(&ed, script_top + (y - TOP - 6 < 0 ? -1 : (y - TOP - 6) / lead), x - 44, 100000, ww);
    }
    const struct sb_thing *t = &box.thing[sel];
    use_font(t->font, t->size, t->face);
    int in = t->kind == SB_LABEL && t->style == SB_CLEAR ? 2 : 6, w = t->w - 2 * in, top = t->y + (t->kind == SB_BUTTON ? 0 : in - 2);
    if (t->kind == SB_BUTTON) {
        int lines = 1, end;
        for (int f = 0; (f = ed_next(ed.s, ed.n, f, w, ww, &end)) >= 0;)
            lines++;
        top += MAX((t->h - lines * lead) / 2, 0);
    }
    int line = y - TOP < top ? 0 : (y - TOP - top) / lead, lx = x - t->x - in;
    if (t->centred) {
        int f = 0, end = 0, next = 0;
        for (int k = 0; k <= line && next >= 0; k++, f = next)
            if ((next = ed_next(ed.s, ed.n, f, w, ww, &end)) < 0 || k == line)
                break;
        lx -= (w - ww(ed.s + f, end - f)) / 2;
    }
    return ed_point(&ed, line, lx, w, ww);
}

static void finish_drawing(void)        /* the strokes become a thing */
{
    if (nink < 2) {
        nink = 0;
        return;
    }
    int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999;
    for (int i = 0; i < nink; i++) {
        x0 = MIN(x0, ink[i].x), x1 = MAX(x1, ink[i].x);
        y0 = MIN(y0, ink[i].y), y1 = MAX(y1, ink[i].y);
    }
    int w = MAX(x1 - x0, 1), h = MAX(y1 - y0, 1), n = 0;
    static char s[SB_TEXT_MAX];
    for (int i = 0; i < nink && n < SB_TEXT_MAX - 20; i++)
        n += ksnprintf(s + n, (size_t)(SB_TEXT_MAX - n), "%s%d %d", !i ? "" : ink[i].first ? ";" : " ", (ink[i].x - x0) * 1000 / w, (ink[i].y - y0) * 1000 / h);
    nink = 0;
    snap();
    int i = sb_add_thing(&box, box.at, SB_DRAWING, x0, y0);
    if (i < 0)
        return;
    box.thing[i].w = w;
    box.thing[i].h = h;
    sb_set(&box.thing[i].text, s, -1);
    stale();
}
static void pick_tool(int t)
{
    unfocus();
    finish_drawing();
    tool = t;
    sel = -1;
    static const char *const hint[TOOLS] = {
        "Click a thing to change it; double-click to change its words.", "Drag out a button on the card, or just click.",
        "Drag out a field: people can type in it.", "Drag out a place for words.", "Drag out a place for a picture.", "Drag out a shape.",
        "Draw with the button held; choose the arrow when it is done.",
    };
    say_status(hint[t]);
    layout();
}

static int grip(int x, int y)           /* which of the chosen thing's handles; -1 */
{
    if (sel < 0)
        return -1;
    const struct sb_thing *q = &box.thing[sel];
    for (int k = 8; k >= 0; k--)
        if (k != 4 && ABS(x - (q->x + q->w * (k % 3) / 2)) <= 4 && ABS(y - (q->y + q->h * (k / 3) / 2)) <= 4)
            return k;
    return -1;
}

static void press(int x, int y, int clicks, int mods)
{
    int cx = x, cy = y - TOP;
    bool on_card = x < SB_W && y >= TOP && y < FOOT;
    dragging = D_NONE;
    moved = false;
    from_x = cx;
    from_y = cy;
    for (int i = 0; i < npops; i++)
        if (x >= pops[i].x && x < pops[i].x + pops[i].w && y >= pops[i].y && y < pops[i].y + 22) {
            pop(&pops[i]);
            return;
        }
    if (focus == SCRIPT) {
        if (!on_card)
            return;
        int at = text_at(x, y);
        blink = true;
        if (clicks == 2)
            ed_word(&ed, at);
        else
            ed_move(&ed, at, mods & shiftKey), dragging = D_TEXT;
        app_dirty = true;
        return;
    }
    if (!editing) {
        if (x > PX && y > TOP + 32) {
            int i = list_from() + (y - TOP - 32) / 19;
            if (i <= box.ncards)
                go_card(i, "");
            return;
        }
        if (!on_card)
            return;
        int i = sb_hit(&box, box.at, cx, cy, false);
        if (focus == WORDS && i != sel)
            unfocus(), stale();
        if (i >= 0 && box.thing[i].kind == SB_FIELD && !sb_has(&box, i, "click")) {
            if (focus != WORDS)
                begin_words(i);
            if (clicks == 2)
                ed_word(&ed, text_at(x, y));
            else
                ed_move(&ed, text_at(x, y), mods & shiftKey), dragging = D_TEXT;
            stale();
            return;
        }
        sel = i;
        if (i >= 0) {
            pressed = i;
            dragging = D_PRESS;
            stale();
        } else {
            fire(-1, "click", NULL);
        }
        return;
    }
    if (y >= 4 && y < 34 && x >= TOOLX && x < TOOLX + TOOLS * (TOOLW + 4)) {
        pick_tool((x - TOOLX) / (TOOLW + 4));
        return;
    }
    if (x >= PX + 12 && x < W - 12) {   /* the panel */
        if (y >= name_y && y < name_y + 22) {
            if (focus != NAME)
                begin_name();
            use_font(kFontSans, 12, 0);
            ed_move(&ed, ed_point(&ed, 0, x - PX - 17, 100000, ww), false);
            app_dirty = true;
            return;
        }
        int col = (x - PX - 12) / SW;
        for (int k = 0; k < 2; k++) {
            int at = k ? ink_y : fill_y;
            if (!at || y < at || y >= at + 2 * SW || col > 9)
                continue;
            uint32_t c = palette((y - at) / SW * 10 + col);
            unfocus();
            snap();
            *(sel < 0 ? &box.card[box.at].colour : k ? &box.thing[sel].ink : &box.thing[sel].colour) = c;
            stale();
        }
        return;
    }
    if (!on_card)
        return;
    if (focus == WORDS && sel >= 0 && sb_hit(&box, box.at, cx, cy, true) == sel) {
        if (clicks == 2)
            ed_word(&ed, text_at(x, y));
        else
            ed_move(&ed, text_at(x, y), mods & shiftKey), dragging = D_TEXT;
        stale();
        return;
    }
    unfocus();
    status[0] = 0;
    if (tool == TOOLS - 1) {
        dragging = D_DRAW;
        ink[0].x = (int16_t)cx, ink[0].y = (int16_t)cy, ink[0].first = true;
        nink = 1;
        inked_at = TickCount();
        return;
    }
    if (tool) {
        if (box.nthings >= SB_THINGS) {
            tell("There is no room for more things in this box.");
            return;
        }
        snap();
        sel = sb_add_thing(&box, box.at, tool_kind[tool], cx / 5 * 5, cy / 5 * 5);
        dragging = sel >= 0 ? D_NEW : D_NONE;
        stale();
        return;
    }
    int g = grip(cx, cy);
    if (g >= 0) {
        dragging = D_SIZE;
        handle_ = g;
    } else {
        sel = sb_hit(&box, box.at, cx, cy, true);
        if (sel >= 0 && clicks == 2) {
            if (box.thing[sel].kind <= SB_LABEL)
                begin_words(sel);
            else
                open_script(sel, 0);
            layout();
            return;
        }
        dragging = sel >= 0 ? D_MOVE : D_NONE;
    }
    if (sel >= 0) {
        const struct sb_thing *t = &box.thing[sel];
        was_x = t->x, was_y = t->y, was_w = t->w, was_h = t->h;
    }
    layout();
}

static int snap5(int v) { return (v + 5002) / 5 * 5 - 5000; }
static void drag(int x, int y)
{
    int cx = x, cy = y - TOP;
    struct sb_thing *t = sel >= 0 ? &box.thing[sel] : NULL;
    switch (dragging) {
    case D_TEXT:
        ed_move(&ed, text_at(x, y), true);
        stale();
        break;
    case D_PRESS: {
        int now = sb_hit(&box, box.at, cx, cy, false) == sel ? sel : -1;
        if (now != pressed) {
            pressed = now;
            stale();
        }
        break;
    }
    case D_DRAW:
        if (nink < (int)ARRAY_SIZE(ink) && ABS(cx - ink[nink - 1].x) + ABS(cy - ink[nink - 1].y) >= 2) {
            cx = MIN(MAX(cx, 0), SB_W - 1);
            cy = MIN(MAX(cy, 0), SB_H - 1);
            cv_use(&page);
            cv_stroke(ink[nink - 1].x, ink[nink - 1].y, cx, cy, 48, 0x202028);
            ink[nink].x = (int16_t)cx, ink[nink].y = (int16_t)cy, ink[nink].first = false;
            nink++;
            app_dirty = true;
        }
        break;
    case D_NEW:
        if (ABS(cx - from_x) + ABS(cy - from_y) > 8)
            moved = true;
        if (moved) {
            int a = snap5(from_x), b = snap5(from_y), c = snap5(cx), d = snap5(cy);
            t->x = MIN(a, c), t->y = MIN(b, d);
            t->w = MAX(ABS(a - c), 10), t->h = MAX(ABS(b - d), 10);
            stale();
        }
        break;
    case D_MOVE:
    case D_SIZE: {
        int dx = cx - from_x, dy = cy - from_y;
        if (!moved && ABS(dx) + ABS(dy) < 4)
            break;
        if (!moved)
            snap();
        moved = true;
        if (dragging == D_MOVE) {
            t->x = MIN(MAX(snap5(was_x + dx), 10 - t->w), SB_W - 10);
            t->y = MIN(MAX(snap5(was_y + dy), 10 - t->h), SB_H - 10);
        } else {
            int l = was_x, u = was_y, r = was_x + was_w, b = was_y + was_h;
            if (handle_ % 3 == 0) l = MIN(snap5(l + dx), r - 5);
            if (handle_ % 3 == 2) r = MAX(snap5(r + dx), l + 5);
            if (handle_ / 3 == 0) u = MIN(snap5(u + dy), b - 5);
            if (handle_ / 3 == 2) b = MAX(snap5(b + dy), u + 5);
            t->x = l, t->y = u, t->w = r - l, t->h = b - u;
        }
        stale();
        break;
    }
    default:
        break;
    }
}
static void release(int x, int y)
{
    (void)x, (void)y;
    int what = dragging;
    dragging = D_NONE;
    if (what == D_PRESS) {
        int i = pressed;
        pressed = sel = -1;
        stale();
        if (i >= 0)
            fire(i, "click", NULL);
    } else if (what == D_DRAW) {
        finish_drawing();
        layout();
    } else if (what == D_NEW) {
        struct sb_thing *t = &box.thing[sel];
        if (!moved) {
            t->x = MAX(MIN(t->x, SB_W - t->w), 0);
            t->y = MAX(MIN(t->y, SB_H - t->h), 0);
        }
        tool = TOOL_ARROW;
        if (t->kind <= SB_LABEL && t->kind != SB_FIELD) {      /* its words, straight away */
            begin_words(sel);
            ed_move(&ed, 0, false);
            ed_move(&ed, ed.n, true);
        }
        say_status(t->kind == SB_PICTURE ? "Choose which picture in the panel on the right." : t->kind == SB_BUTTON ? "Type its words. The panel says what it does when it is clicked." : "");
        layout();
    }
}

/* ---- files ---- */
static void title(void)
{
    uint8_t s[70];
    if (has_spec)
        memcpy(s, spec.name, sizeof spec.name < sizeof s ? sizeof spec.name : sizeof s);
    else
        nf_pstr(s, "Untitled Box");
    SetWTitle(app_win, s);
}
static bool save_box(bool ask)
{
    if (focus == SCRIPT)
        close_script(true);
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        nf_pstr(q, "Save this box as:");
        if (has_spec)
            memcpy(name, spec.name, sizeof name);
        else
            nf_pstr(name, "My Box");
        StandardPutFile(q, name, &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    int n = sb_save(&box, NULL, 0);
    Ptr p = NewPtr(n);
    OSErr e = p ? noErr : memFullErr;
    if (p) {
        sb_save(&box, Gn(p, (uint32_t)n), n);
        e = app_write(&spec, Gn(p, (uint32_t)n), n, app->creator, FOUR_CC('N', 'f', 'S', 'B'));
        DisposePtr(p);
    }
    title();
    if (e) {
        char t[90];
        ksnprintf(t, sizeof t, "The box couldn't be saved (error %d).", e);
        tell(t);
        return false;
    }
    unsaved = false;
    say_status("Saved.");
    return true;
}
static bool may_go(void)                /* the box is about to go: is that all right? */
{
    static const char *const b[] = { "Don't Save", "Cancel", "Save" };
    if (!unsaved)
        return true;
    int k = dialog("Save the changes to this box first?", NULL, 0, b, 3);
    stop_now = false;
    return k == 0 || (k == 2 && save_box(false));
}
static void settled(void)               /* another box is here */
{
    drop(undo, &nundo);
    drop(redo, &nredo);
    sb_forget();
    focus = NOWHERE;
    sel = -1;
    tool = nink = 0;
    unsaved = false;
    status[0] = 0;
    title();
    stale();
}
static void new_box(void)
{
    sb_new(&box);
    has_spec = false;
    settled();
    set_mode(true);
}
static void open_box(const FSSpec *s)
{
    int16_t ref;
    int32_t n = 0;
    if (running || !may_go())
        return;
    OSErr e = FSpOpenDF(s, fsRdPerm, &ref);
    if (!e) {
        Ptr p = 0;
        e = GetEOF(ref, &n);
        if (!e && (n > 4 * 1024 * 1024 || !(p = NewPtr(MAX(n, 1)))))
            e = memFullErr;
        if (!e)
            e = FSRead(ref, &n, Gn(p, (uint32_t)MAX(n, 1)));
        FSClose(ref);
        const char *bad = e ? NULL : sb_load(&box, Gn(p, (uint32_t)MAX(n, 1)), n);
        if (p)
            DisposePtr(p);
        if (bad) {
            tell(bad);
            return;
        }
    }
    if (e) {
        char t[90];
        ksnprintf(t, sizeof t, "That box couldn't be opened (error %d).", e);
        tell(t);
        return;
    }
    spec = *s;
    has_spec = true;
    settled();
    set_mode(false);
}

/* ---- commands ---- */
static void find(bool again)
{
    static const char *const b[] = { "Cancel", "Find" };
    if (!again || !search[0])
        if (dialog("Find the next card with these words on it:", search, sizeof search, b, 2) != 1)
            return;
    int c = sb_search(&box, search, box.at);
    if (!c)
        say_status("No card has those words on it.");
    else if (c == box.at)
        say_status("This is the only card with those words.");
    else
        go_card(c, "");
}
static void new_card(bool like_this)
{
    if (box.ncards >= SB_CARDS) {
        tell("There are as many cards in this box as it can hold.");
        return;
    }
    unfocus();
    snap();
    if (like_this)
        sb_copy_card(&box, box.at);
    else
        sb_add_card(&box, box.at);
    box.at++;
    sel = -1;
    stale();
    layout();
}
static void command_(int menu, int item);
static void button(int id)
{
    struct sb_thing *t = sel >= 0 ? &box.thing[sel] : NULL;
    switch (id) {
    case B_MODE:    set_mode(!editing); break;
    case B_FIRST:   go_card(1, ""); break;
    case B_BACK:    go_card((box.at + box.ncards - 2) % box.ncards + 1, ""); break;
    case B_NEXT:    go_card(box.at % box.ncards + 1, ""); break;
    case B_LAST:    go_card(box.ncards, ""); break;
    case B_NEW:     new_card(false); break;
    case B_CCOPY:   new_card(true); break;
    case B_CDELETE: command_(M_CARD, C_DELETE); break;
    case B_CSCRIPT: open_script(-1, 0); break;
    case B_BSCRIPT: open_script(-2, 0); break;
    case B_SCRIPT:  open_script(sel, 0); break;
    case B_DONE:    close_script(true); break;
    case B_CANCEL:  close_script(false); break;
    case B_TRY:     check_script(); break;
    case B_DELETE:  unfocus(); throw_away(); break;
    case B_BOLD: case B_ITALIC: case B_CENTRE: case B_HIDDEN: case B_EVERY:
        if (!t)
            break;
        snap();
        if (id == B_BOLD)
            t->face ^= 1;
        else if (id == B_ITALIC)
            t->face ^= 2;
        else if (id == B_CENTRE)
            t->centred = !t->centred;
        else if (id == B_HIDDEN)
            t->hidden = !t->hidden;
        else
            t->card = t->card ? 0 : box.at;
        stale();
        layout();
        break;
    }
}
static void command_(int menu, int item)
{
    if (menu == M_FILE) {
        switch (item) {
        case F_NEW:
            if (may_go())
                new_box();
            break;
        case F_OPEN: {
            StandardFileReply r;
            OSType types[1] = { FOUR_CC('N', 'f', 'S', 'B') };
            StandardGetFile(NULL, 1, types, &r);
            if (r.sfGood)
                open_box(&r.sfFile);
            break;
        }
        case F_SAVE:   save_box(false); break;
        case F_SAVEAS: save_box(true); break;
        case F_QUIT:   app_quit = true; break;
        }
    } else if (menu == M_EDIT) {
        switch (item) {
        case E_UNDO:   go_back(undo, &nundo, redo, &nredo); break;
        case E_REDO:   go_back(redo, &nredo, undo, &nundo); break;
        case E_CUT:
            copy();
            if (focus == NOWHERE || ed.at != ed.from)
                throw_away();
            break;
        case E_COPY:   copy(); break;
        case E_PASTE:  paste(); break;
        case E_DELETE: throw_away(); break;
        case E_ALL:
            if (focus != NOWHERE) {
                ed_move(&ed, 0, false);
                ed_move(&ed, ed.n, true);
                stale();
            }
            break;
        case E_FIND:
        case E_FINDNEXT:  find(item == E_FINDNEXT); break;
        }
    } else if (menu == M_CARD) {
        switch (item) {
        case C_MODE:    set_mode(!editing); break;
        case C_NEW:     new_card(false); break;
        case C_COPY:    new_card(true); break;
        case C_DELETE:
            if (box.ncards < 2)
                break;
            unfocus();
            snap();
            sel = -1;
            sb_cut_card(&box, box.at);
            say_status("The card is gone. Undo brings it back.");
            stale();
            layout();
            break;
        case C_EARLIER:
        case C_LATER:
            snap();
            sb_move_card(&box, box.at, box.at + (item == C_LATER ? 1 : -1));
            layout();
            break;
        case C_SCRIPT:  open_script(-1, 0); break;
        case C_BOX:     open_script(-2, 0); break;
        case C_NEXT:    button(B_NEXT); break;
        case C_PREV:    button(B_BACK); break;
        }
    } else if (menu == M_THING) {
        if (item >= T_BUTTON && item <= T_DRAW) {
            pick_tool(item);
        } else if (sel >= 0) {
            unfocus();
            if (item == T_SCRIPT) {
                open_script(sel, 0);
                return;
            }
            snap();
            if (item == T_DOUBLE) {
                int i = sb_copy_thing(&box, sel, box.thing[sel].card);
                if (i >= 0) {
                    box.thing[i].x += 15;
                    box.thing[i].y += 15;
                    sel = i;
                }
            } else {
                sel = sb_raise(&box, sel, item == T_FRONT);
            }
            stale();
            layout();
        }
    }
}
static void command(int menu, int item) { command_(menu, item); }
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), c = GetMenuHandle(M_CARD), t = GetMenuHandle(M_THING), f = GetMenuHandle(M_FILE);
    bool script = focus == SCRIPT, ed_on = editing && !script, chosen = focus != NOWHERE && ed.at != ed.from;
#define ABLE(m, i, yes) ((yes) ? EnableItem : DisableItem)(m, i)
    ABLE(f, F_SAVE, unsaved || !has_spec);
    ABLE(e, E_UNDO, nundo && !script);
    ABLE(e, E_REDO, nredo && !script);
    ABLE(e, E_CUT, chosen || (focus == NOWHERE && ed_on && sel >= 0));
    ABLE(e, E_COPY, chosen || (focus == NOWHERE && ed_on && sel >= 0));
    ABLE(e, E_PASTE, focus != NOWHERE || ed_on);
    ABLE(e, E_DELETE, chosen || (focus == NOWHERE && ed_on && sel >= 0));
    ABLE(e, E_ALL, focus != NOWHERE);
    ABLE(e, E_FIND, !script);
    ABLE(e, E_FINDNEXT, !script && search[0]);
    uint8_t s[40];
    SetMenuItemText(c, C_MODE, nf_pstr(s, editing ? "Use the Box" : "Change the Box"));
    ABLE(c, C_MODE, !script);
    ABLE(c, C_NEW, ed_on);
    ABLE(c, C_COPY, ed_on);
    ABLE(c, C_DELETE, ed_on && box.ncards > 1);
    ABLE(c, C_EARLIER, ed_on && box.at > 1);
    ABLE(c, C_LATER, ed_on && box.at < box.ncards);
    ABLE(c, C_SCRIPT, ed_on);
    ABLE(c, C_BOX, ed_on);
    ABLE(c, C_NEXT, !script);
    ABLE(c, C_PREV, !script);
    for (int i = T_BUTTON; i <= T_DRAW; i++)
        ABLE(t, (int16_t)i, ed_on);
    for (int i = T_DOUBLE; i <= T_SCRIPT; i++)
        if (i != T_SCRIPT - 1)
            ABLE(t, (int16_t)i, ed_on && sel >= 0);
#undef ABLE
}

static void key(int ch, int vk, int mods)
{
    (void)vk;
    if (focus != NOWHERE && edit_key(ch, mods))
        return;
    if (!editing && ch == 9) {          /* the next field */
        int from = focus == WORDS ? sel : -1;
        for (int k = 1; k <= box.nthings; k++) {
            int i = (from + k) % box.nthings;
            const struct sb_thing *t = &box.thing[i];
            if (t->kind == SB_FIELD && !t->hidden && (t->card == box.at || !t->card)) {
                begin_words(i);
                ed_move(&ed, 0, false);
                ed_move(&ed, ed.n, true);
                break;
            }
        }
        return;
    }
    if (editing) {
        if (sel >= 0 && ch >= 28 && ch <= 31) {
            struct sb_thing *t = &box.thing[sel];
            int by = mods & shiftKey ? 10 : 1;
            static uint32_t last;
            if (TickCount() - last > 60)
                snap();
            last = TickCount();
            t->x += ch == 28 ? -by : ch == 29 ? by : 0;
            t->y += ch == 30 ? -by : ch == 31 ? by : 0;
            changed_box();
        } else if (ch == 8 || ch == 127) {
            throw_away();
        } else if (ch == 13 && sel >= 0 && box.thing[sel].kind <= SB_LABEL) {
            begin_words(sel);
        } else if (ch == 27) {
            pick_tool(TOOL_ARROW);
        }
        return;
    }
    unfocus();
    char name[8] = { (char)ch, 0 };
    static const struct { int ch; const char *name; } names[] = { { 28, "left" }, { 29, "right" }, { 30, "up" }, { 31, "down" }, { 13, "return" }, { 32, "space" },
                                                                 { 27, "escape" }, { 8, "delete" } };
    for (int i = 0; i < (int)ARRAY_SIZE(names); i++)
        if (names[i].ch == ch)
            ksnprintf(name, sizeof name, "%s", names[i].name);
    if (!fire(-1, "key", name)) {
        if (ch == 28)
            button(B_BACK);
        else if (ch == 29)
            button(B_NEXT);
    }
}

static void tick(void)
{
    static uint32_t blinked;
    if (dlg.on || running)
        return;
    if (focus != NOWHERE && TickCount() - blinked > 32) {
        blinked = TickCount();
        blink = !blink;
        app_dirty = true;
        if (focus == WORDS)
            page_dirty = true;
    }
    if (editing || focus == SCRIPT || dragging)
        return;
    int at = box.at;
    for (int i = -1; i < box.nthings && box.at == at && !editing && focus != SCRIPT; i++)
        if ((i < 0 || box.thing[i].card == at || !box.thing[i].card) && (i < 0 || box.thing[i].script) && sb_has(&box, i, "tick"))
            fire(i, "tick", NULL);
}

static void start(void)
{
    if (!cv_new(&page, SB_W, SB_H) || !cv_new(&old, SB_W, SB_H)) {
        SysBeep(10);
        app_quit = true;
    }
    new_box();
}
static bool close_all(void)
{
    if (focus == SCRIPT)
        close_script(true);
    closing = true;
    bool go = may_go();
    closing = false;
    return go;
}

int main(void)
{
    static struct app a = { "Shoebox", FOUR_CC('N', 'f', 'S', 'b'), W, H, 6, false, start, tick, draw, press, drag, release,
                            key, menus, command, open_box, close_all, button, NULL, NULL, { 0, 0, 0, 0 } };
    return app_run(&a);
}
