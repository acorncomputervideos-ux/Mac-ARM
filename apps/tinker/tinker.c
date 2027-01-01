/*
 * Tinker (1.0; original code; docs/TINKER.md): make applications on
 * Ninefold itself. Draw a window with buttons, words, pictures and so on;
 * type what they do in a small language (lang.c, code.c, words.c); press
 * Run; and Save as Application gives a program with its own icon that
 * needs nothing else (player.c, appfile.c).
 */
#include "apps/common/app.h"
#include "apps/common/words.h"
#include "apps/common/letters.h"
#include "../browser/core.c"
#include "apps/tinker/lang.h"
#include "apps/tinker/lang.c"
#include "apps/tinker/code.c"
#include "apps/tinker/words.c"
#include "apps/tinker/project.c"
#include "apps/tinker/player.c"
#include "apps/tinker/appfile.c"

enum { W0 = 980, H0 = 660, TOP = 40, PANEL = 222, LEFT = 112 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define FOOT (H - 22)
#define PX (W - PANEL)
enum { OX = LEFT + 14, OY = TOP + 34 };    /* the window being made */
#define MAXW (W0 - PANEL - OX - 14)    /* what is made has the same limits in a window of any size */
#define MAXH (H0 - 22 - OY - 14)
enum { M_FILE = 129, M_EDIT, M_SHOW, M_THING, M_EXAMPLES };
enum { F_NEW = 1, F_OPEN, F_SAVE = 4, F_SAVEAS, F_APP = 7, F_QUIT = 9 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_DELETE, E_ALL, E_DUP = 10, E_FIND = 12, E_MORE, E_TIDY = 15 };
enum { S_DESIGN = 1, S_CODE, S_PICS, S_RUN = 5, S_STOP };
enum { T_FRONT = 1, T_BACK, T_MIDDLE = 4, T_WIDE, T_EVENT = 7, T_CODE };
enum { B_DESIGN = 1, B_CODE, B_PICS, B_RUN, B_APP, B_BOLD = 20, B_CENTRED, B_SERIF, B_VISIBLE, B_ENABLED, B_EVENT, B_DELETE, B_FILL, B_INK, B_PAGEB, B_PAGEF,
       B_PAGEN, B_PAGEX, B_ICON, B_START, B_PUT = 60, B_NEWPIC, B_NAMEPIC, B_CUTPIC, B_COPYPIC, B_IMPORT, B_USEPIC, B_FLIP, B_TURN, B_WIPE };
enum { MAC_CODE_MAX = 150000 };

static enum { DESIGN, CODE, PICS } mode;
static FSSpec spec;
static bool has_spec, unsaved;
static int sel, tool, page_now = 1;     /* sel: a thing, 0 the window */
static char status[220];
static struct canvas stage;             /* the window being made, as it will look */
static Handle bar;                      /* Tinker's own menu bar */
static char *code_buf;
static struct ed_text ce;
static int code_top, code_left, code_bad;      /* the first line and column that show; a line with a mistake */
static bool code_new;                   /* typed since it was last looked over */
static uint32_t code_when;
static char find_[60];

void *tl_get(size_t n)
{
    Ptr p = NewPtr((Size)MAX(n, 1u));
    return p ? Gn(p, (uint32_t)MAX(n, 1u)) : NULL;
}
void tl_free(void *p) { DisposePtr(GA(p)); }

static void layout(void);
static void say(const char *s) { ksnprintf(status, sizeof status, "%s", s); app_dirty = true; }
static void title(void);
static void changed(void)
{
    if (!unsaved) {
        unsaved = true;
        title();
    }
    status[0] = 0;
    app_dirty = true;
}

/* ---- what was printed ---- */
enum { OUTS = 200, OUTW = 160 };
static char out[OUTS][OUTW];
static int out_n;
static void r_print(const char *s)
{
    do {                                /* each line of it */
        char *o = out[out_n++ % OUTS];
        int k = 0;
        while (*s && *s != '\n') {
            if (k < OUTW - 1)
                o[k++] = *s;
            s++;
        }
        o[k] = 0;
    } while (*s++ == '\n');
    app_dirty = true;
}

/* ---- undo: the whole project, as its file ---- */
enum { UNDOS = 40 };
static struct state { char *d; int n, at, mode; char sel[TL_NAME]; } undo[UNDOS], redo[UNDOS];
static int nundo, nredo, run_of_typing;
static void code_in(void) { p_code_set(ce.s, ce.n); }  /* what is typed, into the project */
static void code_out(void)
{
    ksnprintf(code_buf, MAC_CODE_MAX, "%s", P.code ? P.code : "");
    ed_begin(&ce, code_buf, MAC_CODE_MAX);
    ce.at = ce.from = 0;
}
static bool grab(struct state *s)
{
    code_in();
    s->n = p_save(NULL, 0);
    if (!(s->d = tl_get((size_t)s->n + 1)))
        return false;
    p_save(s->d, s->n);
    s->d[s->n] = 0;
    s->at = ce.at;
    s->mode = mode;
    ksnprintf(s->sel, sizeof s->sel, "%s", sel ? P.t[sel].name : "");
    return true;
}
static void forget(struct state *list, int *n)
{
    while (*n)
        tl_free(list[--*n].d);
}
static void push(struct state *list, int *n)
{
    if (*n == UNDOS) {
        tl_free(list[0].d);
        memmove(list, list + 1, (UNDOS - 1) * sizeof *list);
        --*n;
    }
    if (grab(&list[*n]))
        ++*n;
}
static void snap(void)                  /* before a change */
{
    push(undo, &nundo);
    forget(redo, &nredo);
    run_of_typing = 0;
    changed();
}
static void unfocus(void);
static void put_back(const struct state *s)
{
    p_load(s->d);
    code_out();
    ed_move(&ce, s->at, false);
    sel = s->sel[0] ? tl_thing_named(s->sel, (int)strlen(s->sel)) : 0;
    page_now = MIN(page_now, P.pages);
    code_new = true;
}
static void go_back(struct state *from, int *n, struct state *to, int *m)
{
    unfocus();
    if (!*n) {
        SysBeep(1);
        return;
    }
    push(to, m);
    struct state s = from[--*n];
    put_back(&s);
    mode = (__typeof__(mode))s.mode;
    tl_free(s.d);
    run_of_typing = 0;
    changed();
    layout();
}

/* ---- pop-up menus ---- */
static int pop_up(const char *const *items, int n, int now, int x, int y)
{
    uint8_t s[90];
    MenuHandle m = NewMenu(200, nf_pstr(s, "x"));
    if (!m)
        return -1;
    n = MIN(n, 60);
    for (int i = 0; i < n; i++) {
        bool line = items[i][0] == '-' && !items[i][1];
        AppendMenu(m, nf_pstr(s, line ? "(-" : "x"));
        if (!line)
            SetMenuItemText(m, (int16_t)(i + 1), nf_pstr(s, items[i][0] ? items[i] : " "));
    }
    if (now >= 0)
        CheckItem(m, (int16_t)(now + 1), true);
    Point p = { (int16_t)y, (int16_t)x };
    SetPort(app_win);
    LocalToGlobal(&p);
    int k = (int)(PopUpMenuSelect(m, p.v, p.h, (int16_t)(MAX(now, 0) + 1)) & 0xffff) - 1;
    DisposeMenu(m);
    SetPort(app_win);
    app_dirty = true;
    return k;
}

/* ---- the panel beside the window being made ---- */
enum { R_NAME = 1, R_X, R_Y, R_W, R_H, R_SIZE, R_MIN, R_MAX, R_VALUE, R_TITLE, R_WORDS };
static struct row { int id, x, y, w, h; const char *label; } rows[14];
static int nrows, typing;               /* the row being typed in */
static char row_buf[8000];
static struct ed_text row_ed;
static struct app_field row_f;
static int swatch_y, page_y;            /* where they are; 0: not there */
static bool ink_now;                    /* the colours are for the words */
static struct pop { int id, x, y, w; char label[40]; } pops[4];
static int npops;

static void row(int id, int x, int y, int w, int h, const char *label)
{
    if (nrows < (int)ARRAY_SIZE(rows))
        rows[nrows++] = (struct row){ id, x, y, w, h, label };
}
static void row_text(int id, char *b, int cap)
{
    const struct thing *t = &P.t[sel];
    b[0] = 0;
    switch (id) {
    case R_NAME: ksnprintf(b, (size_t)cap, "%s", t->name); break;
    case R_X: ksnprintf(b, (size_t)cap, "%d", (int)(t->x / PT)); break;
    case R_Y: ksnprintf(b, (size_t)cap, "%d", (int)(t->y / PT)); break;
    case R_W: ksnprintf(b, (size_t)cap, "%d", sel ? t->w : P.w); break;
    case R_H: ksnprintf(b, (size_t)cap, "%d", sel ? t->h : P.h); break;
    case R_SIZE: ksnprintf(b, (size_t)cap, "%d", t->size); break;
    case R_MIN: tl_show(t->lo, b, cap); break;
    case R_MAX: tl_show(t->hi, b, cap); break;
    case R_VALUE: tl_show(t->value, b, cap); break;
    case R_TITLE: ksnprintf(b, (size_t)cap, "%s", P.title); break;
    case R_WORDS: ksnprintf(b, (size_t)cap, "%s", p_str(t->text)); break;
    }
}
/* Every name `was` in the code becomes `now`. */
static void rename_in_code(const char *was, const char *now)
{
    int n = (int)strlen(was), k = (int)strlen(now);
    char *s = ce.s;
    for (int i = 0; i < ce.n;) {
        if (s[i] == '-' && s[i + 1] == '-') {
            while (i < ce.n && s[i] != '\n')
                i++;
        } else if (tl_letter((uint8_t)s[i])) {
            int j = i;
            while (tl_letter((uint8_t)s[j]) || tl_digit((uint8_t)s[j]))
                j++;
            if (j - i == n && tl_same(s + i, n, was, n) && (!i || s[i - 1] != '.') && ce.n + k - n < ce.cap - 1) {
                memmove(s + i + k, s + j, (size_t)(ce.n - j + 1));
                memcpy(s + i, now, (size_t)k);
                ce.n += k - n;
                j = i + k;
            }
            i = j;
        } else {
            i++;
        }
    }
    ed_move(&ce, ce.at, false);
    code_new = true;
}
static void unfocus(void)               /* what was typed in the panel counts now */
{
    int id = typing;
    char was[80];
    if (!id)
        return;
    typing = 0;
    app_dirty = true;
    struct thing *t = &P.t[sel];
    if (id == R_WORDS)
        return;                         /* (it went in as it was typed) */
    row_text(id, was, sizeof was);
    if (!strcmp(was, row_buf))
        return;
    val v;
    int num = tl_parsenum(row_buf, (int)strlen(row_buf), &v) ? (int)clampi(tl_int(v), -4000, 4000) : 0;
    if (id != R_NAME && id != R_TITLE && !tl_parsenum(row_buf, (int)strlen(row_buf), &v)) {
        say("That isn't a number.");
        return;
    }
    if (id == R_NAME && !p_name_ok(row_buf, sel)) {
        int n = (int)strlen(row_buf);
        ksnprintf(status, sizeof status, tl_thing_named(row_buf, n) ? "There is already a thing called %s." :
                  "\"%s\" can't be a name: use letters, digits and _, start with a letter, and no word the language has.", row_buf);
        return;
    }
    snap();
    switch (id) {
    case R_NAME: rename_in_code(t->name, row_buf); ksnprintf(t->name, sizeof t->name, "%s", row_buf); break;
    case R_TITLE: ksnprintf(P.title, sizeof P.title, "%s", row_buf[0] ? row_buf : "Untitled"); break;
    case R_X: t->x = num * PT; break;
    case R_Y: t->y = num * PT; break;
    case R_W:
        if (sel)
            t->w = MAX(num, 4);
        else
            P.w = (int)clampi(num, 80, MAXW);
        break;
    case R_H:
        if (sel)
            t->h = MAX(num, 4);
        else
            P.h = (int)clampi(num, 60, MAXH);
        break;
    case R_SIZE: t->size = (uint8_t)clampi(num, 6, 127); break;
    case R_MIN: t->lo = v; break;
    case R_MAX: t->hi = v; break;
    case R_VALUE: t->value = v; break;
    }
}
static void focus_row(int id)
{
    unfocus();
    typing = id;
    row_text(id, row_buf, id == R_WORDS ? (int)sizeof row_buf : 64);
    ed_begin(&row_ed, row_buf, sizeof row_buf);
    row_f = (struct app_field){ row_buf, id == R_NAME ? TL_NAME : 63, 1000 };
    blink = true;
    run_of_typing = 0;
    app_dirty = true;
}
static bool has_words(int k) { return k != K_SLIDER && k != K_BAR && k != K_PICTURE; }

/* ---- pictures ---- */
static int pic_now, pic_colour = 10, pic_tool;
enum { PEN, RUB, FILL, LINE, FRAME, SOLID, PTOOLS };
static const char *const ptool_name[PTOOLS] = { "Pen", "Rubber", "Fill", "Line", "Frame", "Box" };
static int zoom(void) { return P.npic ? MAX(MIN(512 / P.pic[pic_now].w, (FOOT - TOP - 30) / P.pic[pic_now].h), 1) : 1; }
enum { GX = 150, GY = TOP + 14 };

/* ---- where everything goes ---- */
static void layout(void)
{
    app_nbuttons = nrows = npops = swatch_y = page_y = 0;
    app_add_button(B_DESIGN, B_PUSH, 10, 8, 78, 24, "Design");
    app_add_button(B_CODE, B_PUSH, 92, 8, 78, 24, "Code");
    app_add_button(B_PICS, B_PUSH, 174, 8, 78, 24, "Pictures");
    app_add_button(B_RUN, B_PUSH, W / 2 - 50, 6, 100, 28, R.on ? "Stop" : "Run");
    app_add_button(B_APP, B_PUSH, W - 190, 8, 180, 24, "Save as Application\xc9");
    int x = PX + 14, y = TOP + 36, w = PANEL - 28, half = (w - 10) / 2;
    if (mode == DESIGN && sel) {
        const struct thing *t = &P.t[sel];
        int k = t->kind;
        row(R_NAME, x + 44, y, w - 44, 22, "Name");
        y += 28;
        if (has_words(k)) {
            int h = k == K_TEXT || k == K_LIST || k == K_POPUP ? 74 : 40;
            row(R_WORDS, x, y + 16, w, h, k == K_LIST || k == K_POPUP ? "What it lists, a line each" : "Words in it");
            y += h + 24;
        } else if (k == K_PICTURE) {
            pops[npops++] = (struct pop){ 1, x + 54, y, w - 54, "" };
            ksnprintf(pops[0].label, sizeof pops[0].label, "%s", p_str(t->text));
            y += 32;
        } else {
            row(R_MIN, x + 32, y, 40, 22, "From");
            row(R_MAX, x + 92, y, 40, 22, "to");
            row(R_VALUE, x + w - 40, y, 40, 22, "at");
            y += 30;
        }
        static const char *const lab[4] = { "Left", "Top", "Width", "Height" };
        for (int i = 0; i < 4; i++)
            row(R_X + i, x + (i & 1) * (half + 10) + 42, y + (i / 2) * 26, half - 42, 22, lab[i]);
        y += 58;
        if (has_words(k)) {
            row(R_SIZE, x + 42, y, half - 42, 22, "Size");
            app_add_button(B_BOLD, B_CHECK, x + half + 10, y + 2, half, 18, "Bold");
            app_add_button(B_CENTRED, B_CHECK, x, y + 26, half, 18, "Centred");
            app_add_button(B_SERIF, B_CHECK, x + half + 10, y + 26, half, 18, "Serif");
            app_button(B_BOLD)->on = t->bold;
            app_button(B_CENTRED)->on = t->centred;
            app_button(B_SERIF)->on = t->serif;
            y += 50;
        }
        app_add_button(B_VISIBLE, B_CHECK, x, y, half, 18, "Visible");
        app_add_button(B_ENABLED, B_CHECK, x + half + 10, y, half, 18, "Enabled");
        app_button(B_VISIBLE)->on = !t->hidden;
        app_button(B_ENABLED)->on = !t->off;
        y += 26;
        if (P.pages > 1) {
            pops[npops++] = (struct pop){ 2, x + 54, y, w - 54, "" };
            ksnprintf(pops[npops - 1].label, 40, t->page ? "Page %d" : "Every page", t->page);
            y += 30;
        }
        if (k != K_PICTURE) {
            app_add_button(B_FILL, B_RADIO, x, y, half, 18, "Colour");
            if (has_words(k))
                app_add_button(B_INK, B_RADIO, x + half + 10, y, half, 18, "Words");
            app_button(B_FILL)->on = !ink_now || !has_words(k);
            if (has_words(k))
                app_button(B_INK)->on = ink_now;
            swatch_y = y + 24;
        }
        app_add_button(B_EVENT, B_PUSH, x, FOOT - 64, w, 24, "What It Does\xc9");
        app_add_button(B_DELETE, B_PUSH, x, FOOT - 34, w, 24, "Delete");
    } else if (mode == DESIGN) {
        row(R_TITLE, x + 44, y, w - 44, 22, "Name");
        row(R_W, x + 44, y + 30, 46, 22, "Width");
        row(R_H, x + w - 46, y + 30, 46, 22, "Height");
        page_y = y + 72;
        app_add_button(B_PAGEB, B_PUSH, x, page_y + 20, 28, 24, "<");
        app_add_button(B_PAGEF, B_PUSH, x + w - 28, page_y + 20, 28, 24, ">");
        app_add_button(B_PAGEN, B_PUSH, x, page_y + 50, half, 24, "New Page");
        app_add_button(B_PAGEX, B_PUSH, x + half + 10, page_y + 50, half, 24, "Delete");
        app_button(B_PAGEB)->off = page_now <= 1;
        app_button(B_PAGEF)->off = page_now >= P.pages;
        app_button(B_PAGEX)->off = P.pages < 2;
        swatch_y = page_y + 114;
        app_add_button(B_ICON, B_PUSH, x, FOOT - 64, w, 24, "Draw Its Icon\xc9");
        app_add_button(B_START, B_PUSH, x, FOOT - 34, w, 24, "When It Starts\xc9");
    } else if (mode == CODE) {
        app_add_button(B_PUT, B_PUSH, x, FOOT - 34, w, 24, "Put It in the Code");
    } else {
        int by = FOOT - 34;
        app_add_button(B_CUTPIC, B_PUSH, x, by, half, 24, "Delete");
        app_add_button(B_COPYPIC, B_PUSH, x + half + 10, by, half, 24, "Another");
        app_add_button(B_NAMEPIC, B_PUSH, x, by - 30, half, 24, "Name\xc9");
        app_add_button(B_USEPIC, B_PUSH, x + half + 10, by - 30, half, 24, "Use It");
        app_add_button(B_FLIP, B_PUSH, x, by - 60, half, 24, "Flip");
        app_add_button(B_TURN, B_PUSH, x + half + 10, by - 60, half, 24, "Turn");
        app_add_button(B_NEWPIC, B_PUSH, 10, FOOT - 64, 120, 24, "New Picture\xc9");
        app_add_button(B_IMPORT, B_PUSH, 10, FOOT - 34, 120, 24, "From a File\xc9");
        for (int id = B_NAMEPIC; id <= B_TURN; id++)
            if (id != B_IMPORT)
                app_button(id)->off = !P.npic;
    }
    app_dirty = true;
}

/* ---- painting: the designer ---- */
static void draw_rows(void)
{
    for (int i = 0; i < nrows; i++) {
        const struct row *r = &rows[i];
        cv_font(kFontSans, 12, 0);
        if (r->id == R_WORDS) {
            const char *s = typing == R_WORDS ? row_buf : p_str(P.t[sel].text);
            cv_text(r->x, r->y - 5, r->label, 0x4a4a56);
            cv_rect(r->x, r->y, r->w, r->h, typing == r->id ? 0x6a54e0 : 0xb8bace);
            cv_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, 0xffffff);
            use_font(kFontSans, 12, 0);
            int line = 0, x;
            if (typing == R_WORDS)
                ed_place(&row_ed, row_ed.at, r->w - 12, ww, &line, &x);
            draw_words(s, r->x + 5, r->y + 3, r->w - 12, r->h - 5, false, false, 0x14141c, typing == R_WORDS ? &row_ed : NULL, MAX(line - (r->h - 5) / lead + 1, 0));
            continue;
        }
        cv_text(r->x - 4 - cv_width(r->label), r->y + 16, r->label, 0x4a4a56);
        char b[80];
        row_text(r->id, b, sizeof b);
        struct app_field f = { b, sizeof b, 0 };
        app_field_draw(typing == r->id ? &row_f : &f, r->x, r->y, r->w, r->h, typing == r->id);
    }
}
static void draw_swatches(int y, uint32_t now, bool clear)
{
    int x = PX + 14;
    for (int i = 0; i <= P_COLOURS; i++) {
        int xx = x + i % 12 * 16, yy = y + i / 12 * 16;
        uint32_t c = i ? p_palette[i] : 0xffffff;
        cv_rect(xx, yy, 15, 15, 0x7a7a86);
        cv_rect(xx + 1, yy + 1, 13, 13, c);
        if (!i) {
            if (clear)
                cv_stroke(xx + 2, yy + 12, xx + 12, yy + 2, 24, 0xd83030);
            else
                cv_rect(xx, yy, 15, 15, 0xe8e8ee);
        }
        if (i ? c == now : clear && now == 0xff000000) {
            cv_rect(xx - 1, yy - 1, 17, 2, 0x1c1c24), cv_rect(xx - 1, yy + 14, 17, 2, 0x1c1c24);
            cv_rect(xx - 1, yy - 1, 2, 17, 0x1c1c24), cv_rect(xx + 14, yy - 1, 2, 17, 0x1c1c24);
        }
    }
}
static void draw_tool(int k, int x, int y)     /* a small one of its kind */
{
    struct thing t = { .kind = (uint8_t)k, .size = 9, .x = x * PT, .y = y * PT, .w = 26, .h = 16, .colour = 0xffffff };
    t.lo = tl_num(0);
    t.hi = tl_num(100);
    t.value = tl_num(60);
    switch (k) {
    case K_BUTTON: t.colour = 0xe4e4ea; break;
    case K_WORDS: cv_font(20, 14, 1); cv_text(x + 4, y + 13, "Aa", 0x1c1c24); return;
    case K_FIELD: cv_rect(x + 5, y + 4, 1, 8, 0); break;
    case K_TEXT:
        draw_thing(&t, false, NULL);
        for (int i = 0; i < 4; i++)
            cv_rect(x + 3, y + 3 + i * 3, i == 3 ? 10 : 19, 1, 0x70707c);
        return;
    case K_TICK: t.value = tl_bool(true); t.w = 14; t.x += 6 * PT; break;
    case K_LIST:
        draw_thing(&t, false, NULL);
        cv_rect(x + 2, y + 6, 22, 4, 0x3a62c8);
        cv_rect(x + 4, y + 3, 14, 1, 0x70707c), cv_rect(x + 4, y + 12, 16, 1, 0x70707c);
        return;
    case K_SLIDER:
    case K_BAR: t.colour = 0x3c80e8; t.h = k == K_BAR ? 10 : 16; t.y += k == K_BAR ? 3 * PT : 0; break;
    case K_PICTURE:
        cv_rect(x, y, 26, 17, 0x5a5a66);
        cv_rect(x + 1, y + 1, 24, 15, 0xa8d4f8);
        cv_rect(x + 1, y + 11, 24, 5, 0x50b848);
        cv_disc(x + 18, y + 6, 3, 0xf8d020, 0xf8d020);
        return;
    case K_BOX: t.colour = 0x3c80e8; break;
    case K_OVAL: t.colour = 0xf08020; t.w = 18; t.h = 18; t.x += 4 * PT; t.y -= PT; break;
    }
    draw_thing(&t, false, NULL);
}
static const char *const tool_name[KINDS] = { "Arrow", "Button", "Words", "Field", "Text box", "Tick box", "Pop-up", "List", "Slider", "Bar", "Picture", "Box", "Oval" };
enum { TOOL_H = 34 };
static bool on_page(const struct thing *t) { return t->kind && (!t->page || t->page == page_now); }
static int handle_x(const struct thing *t, int i) { return (int)(t->x / PT) + (i % 3) * t->w / 2; }
static int handle_y(const struct thing *t, int i) { return (int)(t->y / PT) + (i / 3) * t->h / 2; }
static void draw_design(void)
{
    cv_rect(0, TOP, LEFT, FOOT - TOP, 0xdcdce4);
    for (int k = 0; k < KINDS; k++) {
        int y = TOP + 8 + k * TOOL_H;
        if (k == tool)
            cv_box(6, y, LEFT - 12, TOOL_H - 3, 6, 0xffffff, 0xf0f2fa);
        if (k) {
            draw_tool(k, 12, y + 7);
        } else {
            cv_begin();
            static const int8_t a[] = { 0, 0, 0, 14, 4, 11, 7, 17, 10, 16, 7, 10, 11, 10 };
            for (int i = 0; i < 14; i += 2)
                cv_pt((19 + a[i]) * 16, (y + 7 + a[i + 1]) * 16);
            cv_close();
            cv_fill(0x1c1c24, 0x1c1c24);
        }
        cv_font(kFontSans, 12, 0);
        cv_text(45, y + 20, tool_name[k], 0x1c1c24);
    }
    cv_rect(LEFT, TOP, PX - LEFT, FOOT - TOP, 0x8f97a8);
    /* the window, with its title bar */
    cv_use(&stage);
    cv_rect(0, 0, P.w, P.h, P.back);
    for (int y = 16; y < P.h; y += 16)
        for (int x = 16; x < P.w; x += 16)
            cv_set(x, y, cv_mix(P.back, dark(P.back) ? 0xffffff : 0x000000, 60));
    for (int i = 0; i < P.norder; i++) {
        const struct thing *t = &P.t[P.order[i]];
        if (!on_page(t))
            continue;
        draw_thing(t, false, NULL);
        if (t->hidden) {                /* seen through a mist */
            int x0 = (int)MAX(t->x / PT, 0), y0 = (int)MAX(t->y / PT, 0);
            for (int y = y0; y < MIN(t->y / PT + t->h, P.h); y++)
                for (int x = x0 + ((y ^ x0) & 1); x < MIN(t->x / PT + t->w, P.w); x += 2)
                    cv_set(x, y, P.back);
        }
    }
    if (sel && on_page(&P.t[sel])) {
        const struct thing *t = &P.t[sel];
        int x = (int)(t->x / PT), y = (int)(t->y / PT);
        for (int i = 0; i < t->w; i += 2)
            cv_set(x + i, y - 1, 0x2a50c8), cv_set(x + i, y + t->h, 0x2a50c8);
        for (int i = 0; i < t->h; i += 2)
            cv_set(x - 1, y + i, 0x2a50c8), cv_set(x + t->w, y + i, 0x2a50c8);
        for (int i = 0; i < 9; i++)
            if (i != 4) {
                cv_rect(handle_x(t, i) - 3, handle_y(t, i) - 3, 7, 7, 0xffffff);
                cv_rect(handle_x(t, i) - 2, handle_y(t, i) - 2, 5, 5, 0x2a50c8);
            }
    }
    cv_use(&app_canvas);
    cv_begin();
    cv_round((OX - 1) * 16, (OY - 22) * 16, (P.w + 8) * 16, (P.h + 30) * 16, 64);
    cv_fill_at(0, 0, 60, 32, 48);
    cv_rect(OX - 1, OY - 21, P.w + 2, P.h + 22, 0x3a3a44);
    cv_box(OX, OY - 20, P.w, 19, 1, 0xf4f4f8, 0xc4c4ce);
    cv_box(OX + 6, OY - 16, 11, 11, 1, 0x6a6a76, 0x8a8a96);
    cv_rect(OX + 7, OY - 15, 9, 9, 0xe0e0e8);
    cv_font(kFontSans, 12, 1);
    cv_centre(OX + P.w / 2, OY - 6, P.title, 0x1c1c24);
    cv_blit(&stage, 0, 0, P.w, P.h, OX, OY, -1);
    if (!sel)
        for (int i = 0; i < 3; i++)     /* its corner, to pull */
            cv_stroke(OX + P.w - 4 - i * 4, OY + P.h - 2, OX + P.w - 2, OY + P.h - 4 - i * 4, 16, 0x6a6a76);
    if (P.n == 0 && P.w > 260 && P.h > 120) {
        use_font(kFontSans, 14, 0);
        draw_words("This is your app's window. Choose something on the left, then click here to put it in.", OX + 40, OY + P.h / 2 - 40, P.w - 80, 80, true, true, 0x8a8a96, NULL, 0);
    }
    /* the panel */
    char b[90];
    cv_font(kFontSans, 14, 1);
    if (sel)
        ksnprintf(b, sizeof b, "%s", tool_name[P.t[sel].kind]);
    cv_text(PX + 14, TOP + 24, sel ? b : "The app", 0x1c1c24);
    draw_rows();
    cv_font(kFontSans, 12, 0);
    if (page_y) {
        ksnprintf(b, sizeof b, "Page %d of %d", page_now, P.pages);
        cv_text(PX + 14, page_y + 10, "Pages", 0x4a4a56);
        cv_centre(PX + PANEL / 2, page_y + 36, b, 0x1c1c24);
        cv_text(PX + 14, page_y + 104, "Background", 0x4a4a56);
    }
    if (swatch_y)
        draw_swatches(swatch_y, !sel ? P.back : ink_now && has_words(P.t[sel].kind) ? P.t[sel].ink : P.t[sel].colour, sel && !(ink_now && has_words(P.t[sel].kind)));
}

/* ---- painting: the code ---- */
enum { GUTTER = 46, OUTH = 92, ROW = 16 };
#define CODE_H (FOOT - TOP - OUTH)
static int mono;                        /* a letter's width */
static int topic, word_now = -1, words_top;
static int code_rows(void) { return (CODE_H - 6) / ROW; }
static int code_cols(void) { return (PX - GUTTER - 22) / MAX(mono, 1); }
static int line_of(int at)
{
    int n = 0;
    for (int i = 0; i < at; i++)
        n += ce.s[i] == '\n';
    return n;
}
static int line_start(int line)
{
    int i = 0;
    while (line > 0 && i < ce.n)
        line -= ce.s[i++] == '\n';
    return line > 0 ? ce.n : i;
}
static int line_begin(int at) { while (at > 0 && ce.s[at - 1] != '\n') at--; return at; }
static int line_end(int at) { while (at < ce.n && ce.s[at] != '\n') at++; return at; }
static int code_lines(void) { return line_of(ce.n) + 1; }
static void code_see(void)              /* the caret shows */
{
    int l = line_of(ce.at), c = ce.at - line_begin(ce.at);
    code_top = (int)clampi(code_top, l - code_rows() + 1, l);
    code_left = c < code_left ? MAX(c - 8, 0) : c >= code_left + code_cols() ? c - code_cols() + 8 : code_left;
    code_top = MAX(code_top, 0);
    blink = true;
    app_dirty = true;
}

/* The words, by topic; after them, the project's own things. */
static const char *const topics[] = { "Shapes of Code", "Properties", "My Things", "Talk", "Sound", "Things", "Draw", "Numbers", "Words", "Lists", "Keep", "Internet", "Time", "App" };
static struct entry list_[160];
static char own_how[160][48];
static int nlist;
static void fill_list(void)
{
    nlist = 0;
    if (topic == 0) {
        for (int i = 0; i < (int)ARRAY_SIZE(tl_grammar); i++)
            list_[nlist++] = tl_grammar[i];
    } else if (topic == 1) {
        for (int i = 0; i < (int)ARRAY_SIZE(p_props); i++)
            if (p_props[i].what) {
                ksnprintf(own_how[nlist], 48, "button1.%s", p_props[i].name);
                list_[nlist] = (struct entry){ p_props[i].name, own_how[nlist], p_props[i].what[0] ? p_props[i].what : "read it, or set it: button1.width = 80" };
                nlist++;
            }
    } else if (topic == 2) {
        for (int i = 0; i < P.norder && nlist < 160; i++) {
            const struct thing *t = &P.t[P.order[i]];
            ksnprintf(own_how[nlist], 48, "%s", t->name);
            list_[nlist] = (struct entry){ t->name, own_how[nlist], tool_name[t->kind] };
            nlist++;
        }
    } else {
        for (int i = 0; i < tl_nwords; i++)
            if (!strcmp(tl_words[i].topic, topics[topic]))
                list_[nlist++] = (struct entry){ tl_words[i].name, tl_words[i].how, tl_words[i].what };
    }
    word_now = MIN(word_now, nlist - 1);
    words_top = (int)clampi(words_top, 0, MAX(nlist - 1, 0));
}
enum { LIST_Y = TOP + 40, LIST_ROW = 18, LIST_N = 17, HELP_Y = LIST_Y + LIST_N * LIST_ROW + 12 };

static uint32_t word_colour(const char *s, int n)
{
    static const char *const events[] = { "start", "click", "double_click", "change", "enter", "key", "press", "drag", "release", "tick", "choose", "quit", "me", "second", "seconds", "times" };
    if (tl_thing_named(s, n))
        return 0xa8500c;
    if (tl_word_at(s, n) >= 0)
        return 0x0c6c74;
    if (tl_is(s, n, "is") || tl_is(s, n, "set") || (tl_reserved(s, n) && !tl_is_app(s, n)))
        return 0x2438b8;
    for (unsigned i = 0; i < ARRAY_SIZE(events); i++)
        if (tl_is(s, n, events[i]))
            return 0x2438b8;
    return tl_is_app(s, n) ? 0x7a3c9c : 0x1c1c24;
}
static void code_run(const char *s, int a, int b, int y, uint32_t c)   /* letters a to b of the line at s */
{
    char t[300];
    int from = MAX(a, code_left), to = MIN(b, code_left + code_cols() + 1), n = MIN(to - from, 298);
    if (n <= 0)
        return;
    memcpy(t, s + from, (size_t)n);
    t[n] = 0;
    cv_text(GUTTER + 6 + (from - code_left) * mono, y, t, c);
}
static void draw_code(void)
{
    cv_rect(0, TOP, PX, CODE_H, 0xffffff);
    cv_rect(0, TOP, GUTTER, CODE_H, 0xececf2);
    cv_font(kFontMono, 12, 0);
    int at = line_start(code_top), lo = MIN(ce.at, ce.from), hi = MAX(ce.at, ce.from), total = code_lines();
    for (int r = 0; r < code_rows() && code_top + r < total; r++) {
        int e = line_end(at), y = TOP + 4 + r * ROW, n = e - at, line = code_top + r + 1;
        const char *s = ce.s + at;
        if (line == code_bad)
            cv_rect(0, y, PX - 14, ROW, 0xffd8d4);
        else if (hi == lo && ce.at >= at && ce.at <= e)
            cv_rect(GUTTER, y, PX - GUTTER - 14, ROW, 0xf3f6ff);
        if (hi > lo && lo <= e && hi > at) {
            int a = (int)clampi(MAX(lo, at) - at - code_left, 0, code_cols()), b = (int)clampi(MIN(hi, e) - at - code_left + (hi > e), 0, code_cols() + 1);
            cv_rect(GUTTER + 6 + a * mono, y, (b - a) * mono, ROW, 0xa9c4f5);
        }
        char num[12];
        ksnprintf(num, sizeof num, "%d", line);
        cv_text(GUTTER - 8 - (int)strlen(num) * mono, y + 12, num, line == code_bad ? 0xc02020 : 0x9a9aa8);
        for (int i = 0, j; i < n; i = j) {
            j = i + 1;
            if (s[i] == '-' && i + 1 < n && s[i + 1] == '-') {
                j = n;
                code_run(s, i, j, y + 12, 0x7a8a7a);
            } else if (s[i] == '"') {
                j = MIN(tl_quote(s, j, true) + 1, n);
                code_run(s, i, j, y + 12, 0x1c7c34);
            } else if (tl_letter((uint8_t)s[i])) {
                while (j < n && (tl_letter((uint8_t)s[j]) || tl_digit((uint8_t)s[j])))
                    j++;
                code_run(s, i, j, y + 12, i && s[i - 1] == '.' ? 0x5c5c78 : word_colour(s + i, j - i));
            } else if (tl_digit((uint8_t)s[i]) || s[i] == '#') {
                while (j < n && (tl_digit((uint8_t)s[j]) || s[j] == '.' || (s[i] == '#' && tl_letter((uint8_t)s[j]))))
                    j++;
                code_run(s, i, j, y + 12, 0x9c2c70);
            } else if (s[i] != ' ') {
                code_run(s, i, j, y + 12, 0x3a3a48);
            }
        }
        if (lo == hi && blink && !typing && ce.at >= at && ce.at <= e && ce.at - at >= code_left)
            cv_rect(GUTTER + 6 + (ce.at - at - code_left) * mono, y, 2, ROW, 0x2a50c8);
        at = e + 1;
    }
    if (!ce.n) {
        use_font(kFontSans, 14, 0);
        draw_words("Here you say what your app does. Easiest: in Design, click a button and choose What It Does.\n\nThe list on the right has every word there is, with an example of each.", GUTTER + 40, TOP + 60, 500, 200, false, false, 0x9a9aa8, NULL, 0);
    }
    int rows_ = code_rows(), k = total > rows_ ? MAX(CODE_H * rows_ / total, 20) : CODE_H;     /* the scroll bar */
    cv_rect(PX - 14, TOP, 14, CODE_H, 0xe6e6ec);
    if (total > rows_)
        cv_box(PX - 12, TOP + (CODE_H - k) * code_top / MAX(total - rows_, 1), 10, k, 4, 0xb4b4c0, 0x9a9aa8);
    /* what was printed */
    int y = TOP + CODE_H;
    cv_rect(0, y, PX, OUTH, 0x1e2430);
    cv_font(kFontSans, 10, 1);
    cv_text(8, y + 13, "OUTPUT", 0x7c88a0);
    cv_font(kFontMono, 12, 0);
    for (int i = 0; i < 5 && i < out_n; i++) {
        char t[130];
        ksnprintf(t, sizeof t, "%s", out[(out_n - MIN(out_n, 5) + i) % OUTS]);
        t[MIN((PX - 70) / MAX(mono, 1), 128)] = 0;
        cv_text(64, y + 13 + i * ROW, t, 0xd4e4c8);
    }
    if (!out_n)
        cv_text(64, y + 13, "What print writes shows here.", 0x5c6880);
    /* the words */
    fill_list();
    int x = PX + 14, w = PANEL - 28;
    cv_rect(x, LIST_Y, w, LIST_N * LIST_ROW + 2, 0xc2c4d6);
    cv_rect(x + 1, LIST_Y + 1, w - 2, LIST_N * LIST_ROW, 0xffffff);
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < LIST_N && words_top + i < nlist; i++) {
        bool now = words_top + i == word_now;
        if (now)
            cv_rect(x + 1, LIST_Y + 1 + i * LIST_ROW, w - 2, LIST_ROW, 0x3a62c8);
        cv_text(x + 8, LIST_Y + 14 + i * LIST_ROW, list_[words_top + i].name, now ? 0xffffff : 0x1c1c24);
    }
    if (nlist > LIST_N) {
        int all = LIST_N * LIST_ROW, th = MAX(all * LIST_N / nlist, 16);
        cv_rect(x + w - 12, LIST_Y + 1, 11, all, 0xe6e6ec);
        cv_box(x + w - 11, LIST_Y + 1 + (all - th) * words_top / (nlist - LIST_N), 9, th, 4, 0xb4b4c0, 0x9a9aa8);
    }
    if (word_now >= 0) {
        use_font(kFontMono, 12, 0);
        int hy = HELP_Y, lines = text_lines(list_[word_now].how, (int)strlen(list_[word_now].how), w);
        draw_words(list_[word_now].how, x, hy, w, 7 * lead, false, false, 0x1c7c34, NULL, 0);
        hy += MIN(lines, 7) * lead + 6;
        use_font(kFontSans, 12, 0);
        draw_words(list_[word_now].what, x, hy, w, FOOT - 40 - hy, false, false, 0x33333f, NULL, 0);
    } else {
        use_font(kFontSans, 12, 0);
        draw_words("Click a word to see what it does. Click it twice to put it in your code.", x, HELP_Y, w, 80, false, false, 0x6a6a76, NULL, 0);
    }
}

/* ---- painting: the pictures ---- */
static int drag_x0, drag_y0, drag_x1, drag_y1;
static bool shaping;                    /* a line or box is being pulled */
static void pic_line(int x0, int y0, int x1, int y1, void (*dot)(int, int))
{
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        dot(x0, y0);
        if (x0 == x1 && y0 == y1)
            return;
        int e2 = 2 * e;
        if (e2 >= dy)
            e += dy, x0 += sx;
        if (e2 <= dx)
            e += dx, y0 += sy;
    }
}
static void pic_shape(void (*dot)(int, int))
{
    int l = MIN(drag_x0, drag_x1), r = MAX(drag_x0, drag_x1), t = MIN(drag_y0, drag_y1), b = MAX(drag_y0, drag_y1);
    if (pic_tool == LINE) {
        pic_line(drag_x0, drag_y0, drag_x1, drag_y1, dot);
        return;
    }
    for (int y = t; y <= b; y++)
        for (int x = l; x <= r; x++)
            if (pic_tool == SOLID || x == l || x == r || y == t || y == b)
                dot(x, y);
}
static void dot_set(int x, int y)
{
    struct pic *p = &P.pic[pic_now];
    if (x >= 0 && y >= 0 && x < p->w && y < p->h)
        p->px[y * p->w + x] = (uint8_t)(pic_tool == RUB ? 0 : pic_colour);
}
static void cell(int x, int y, int k)
{
    int z = zoom();
    uint32_t a = 0xffffff, b = 0xe4e4ec;
    if (k)
        cv_rect(GX + x * z, GY + y * z, z, z, p_palette[k]);
    else if (z > 7)
        cv_rect(GX + x * z, GY + y * z, z, z, a), cv_rect(GX + x * z, GY + y * z, z / 2, z / 2, b), cv_rect(GX + x * z + z / 2, GY + y * z + z / 2, z - z / 2, z - z / 2, b);
    else
        cv_rect(GX + x * z, GY + y * z, z, z, (x ^ y) & 1 ? a : b);
}
static void dot_show(int x, int y)
{
    if (x >= 0 && y >= 0 && x < P.pic[pic_now].w && y < P.pic[pic_now].h)
        cell(x, y, pic_colour);
}
enum { PLIST_ROW = 46 };
#define PLIST_N ((FOOT - TOP - 80) / PLIST_ROW)
static int plist_top;
static void draw_pics(void)
{
    cv_rect(0, TOP, 140, FOOT - TOP, 0xdcdce4);
    cv_rect(140, TOP, PX - 140, FOOT - TOP, 0x8f97a8);
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < PLIST_N && plist_top + i < P.npic; i++) {
        const struct pic *p = &P.pic[plist_top + i];
        int y = TOP + 8 + i * PLIST_ROW;
        if (plist_top + i == pic_now)
            cv_box(6, y, 128, PLIST_ROW - 2, 6, 0xffffff, 0xf0f2fa);
        int w = 36, h = 36;
        if (p->w > p->h)
            h = MAX(36 * p->h / p->w, 1);
        else
            w = MAX(36 * p->w / p->h, 1);
        draw_pic(p, 12 + (36 - w) / 2, y + 4 + (36 - h) / 2, w, h);
        char b[40];
        ksnprintf(b, sizeof b, "%s", p->name);
        while (b[0] && cv_width(b) > 78)
            b[strlen(b) - 1] = 0;
        cv_text(54, y + 20, b, 0x1c1c24);
        ksnprintf(b, sizeof b, plist_top + i ? "%d x %d" : "The app's icon", p->w, p->h);
        cv_font(kFontSans, 10, 0);
        cv_text(54, y + 34, b, 0x7a7a86);
        cv_font(kFontSans, 12, 0);
    }
    int x = PX + 14, y = TOP + 24;
    cv_font(kFontSans, 14, 1);
    if (!P.npic) {
        use_font(kFontSans, 14, 0);
        draw_words("Draw pictures here for your app: the first one is its icon.\n\nPress New Picture to begin.", GX + 80, TOP + 180, 360, 160, true, true, 0xffffff, NULL, 0);
        cv_font(kFontSans, 14, 1);
        cv_text(x, y, "Pictures", 0x1c1c24);
        return;
    }
    const struct pic *p = &P.pic[pic_now];
    cv_text(x, y, p->name, 0x1c1c24);
    int z = zoom();
    cv_rect(GX - 1, GY - 1, p->w * z + 2, p->h * z + 2, 0x3a3a44);
    for (int j = 0; j < p->h; j++)
        for (int i = 0; i < p->w; i++)
            cell(i, j, p->px[j * p->w + i]);
    if (shaping)
        pic_shape(dot_show);
    draw_pic(p, x, y + 12, p->w, p->h);
    draw_pic(p, x + p->w + 12, y + 12, MIN(p->w * 2, 110), MIN(p->h * 2, 110));
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < PTOOLS; i++) {
        int xx = x + i % 3 * 65, yy = TOP + 170 + i / 3 * 28;
        cv_box(xx, yy, 62, 24, 5, i == pic_tool ? 0x3a62c8 : 0x8a8a96, i == pic_tool ? 0x2a4aa0 : 0x7a7a86);
        cv_box(xx + 1, yy + 1, 60, 22, 4, i == pic_tool ? 0xd4e0fc : 0xfafafc, i == pic_tool ? 0xb8ccf8 : 0xdcdce4);
        cv_centre(xx + 31, yy + 16, ptool_name[i], 0x1c1c24);
    }
    draw_swatches(TOP + 240, pic_colour ? p_palette[pic_colour] : 0xff000000, true);
    cv_text(x, TOP + 330, "Now:", 0x4a4a56);
    cv_rect(x + 40, TOP + 314, 40, 22, 0x7a7a86);
    cell(0, 0, p->px[0]);
    if (pic_colour)
        cv_rect(x + 41, TOP + 315, 38, 20, p_palette[pic_colour]);
    else
        cv_rect(x + 41, TOP + 315, 38, 20, 0xffffff), cv_text(x + 46, TOP + 330, "clear", 0x7a7a86);
}

static void draw(void)
{
    if (!mono) {
        cv_font(kFontMono, 12, 0);
        mono = cv_width("m");
    }
    cv_box(0, 0, W, TOP, 0, 0xf2f2f6, 0xd0d0da);
    cv_rect(0, TOP - 1, W, 1, 0xc6c8da);
    cv_rect(PX, TOP, PANEL, FOOT - TOP, 0xe8e8ee);
    if (mode == DESIGN)
        draw_design();
    else if (mode == CODE)
        draw_code();
    else
        draw_pics();
    cv_rect(PX, TOP, 1, FOOT - TOP, 0xc6c8da);
    app_draw_buttons();
    for (int i = 0; i < 3; i++)         /* the one that shows is lit */
        if ((int)mode == i)
            cv_rect(12 + i * 82, 33, 74, 3, 0x3a62c8);
    if (mode == CODE)
        pops[0] = (struct pop){ 3, PX + 14, TOP + 10, PANEL - 28, "" }, npops = 1, ksnprintf(pops[0].label, 40, "%s", topics[topic]);
    for (int i = 0; i < npops; i++) {
        struct thing t = { .kind = K_POPUP, .size = 12, .x = pops[i].x * PT, .y = pops[i].y * PT, .w = pops[i].w, .h = 24, .colour = 0xffffff };
        t.value = tl_num(1);
        t.text = tl_str(pops[i].label[0] ? pops[i].label : "None");
        cv_font(kFontSans, 12, 0);
        if (pops[i].id != 3)
            cv_text(PX + 14, pops[i].y + 16, pops[i].id == 1 ? "Picture" : "On", 0x4a4a56);
        draw_thing(&t, false, NULL);
        tl_drop(&t.text);
    }
    cv_rect(0, FOOT, W, H - FOOT, code_bad && mode == CODE ? 0xfbe4e0 : 0xdcdce4);
    cv_rect(0, FOOT, W, 1, 0xc6c8da);
    cv_font(kFontSans, 12, 0);
    const char *s = status;
    if (!s[0])
        s = R.on ? "Running. Click Stop, or close its window, to go on making it." : mode == DESIGN ? tool ? "Now click in the window where it should go. Or pull to make it as big as you like." :
            sel ? "Pull it to move it, its corners to change its size. What It Does says what happens when it is clicked." : "Click a thing to change it. The window's corner makes it bigger or smaller." :
            mode == CODE ? "Command-R runs it." : "The pictures you draw here can be put in the window, or drawn by your code.";
    cv_text(10, H - 6, s, code_bad && mode == CODE ? 0xa01818 : 0x33333f);
}

/* ---- running it ---- */
static struct state before;             /* the project as it was made */
static void show_line(int line)
{
    int at = line_start(MAX(line - 1, 0));
    while (at < ce.n && ce.s[at] == ' ')
        at++;
    ed_move(&ce, at, false);
    code_see();
}
static bool look_over(bool show)        /* is the code right? */
{
    struct tl_error e;
    code_in();
    code_new = false;
    if (tl_compile(P.code ? P.code : "", &e)) {
        if (code_bad)
            status[0] = 0;
        code_bad = 0;
        app_dirty = true;
        return true;
    }
    code_bad = e.line;
    ksnprintf(status, sizeof status, "Line %d: %s", e.line, e.why);
    if (show) {
        mode = CODE;
        layout();
        show_line(e.line);
        SysBeep(1);
    }
    app_dirty = true;
    return false;
}
static void r_failed(void)
{
    if (R.alone) {
        char b[260];
        ksnprintf(b, sizeof b, "%s had to stop.\n\nLine %d: %s", P.title, r_error.line, r_error.why);
        tell(b);
    }
    R.stop = true;
}
static void menus_back(void)
{
    r_menus(false);
    SetMenuBar(bar);
    DrawMenuBar();
}
static void stop_run(void)
{
    if (!R.on)
        return;
    r_close();
    menus_back();
    tl_stop();
    put_back(&before);
    tl_free(before.d);
    before.d = NULL;
    if (r_error.why[0]) {
        code_bad = r_error.line;
        mode = CODE;
        show_line(r_error.line);
        ksnprintf(status, sizeof status, "It stopped at line %d: %s", r_error.line, r_error.why);
        code_new = false;
    } else {
        say("");
        code_new = true;
    }
    SelectWindow(app_win);
    layout();
}
static void run(void)
{
    unfocus();
    if (!look_over(true) || !grab(&before))
        return;
    r_error.line = 0;
    r_error.why[0] = 0;
    status[0] = 0;
    out_n = 0;
    r_opened = layout;
    r_open();
    if (!R.on) {
        tl_free(before.d);
        tell("There isn't enough memory to run it.");
    }
    layout();
}

/* ---- the code editor ---- */
static bool opens(const char *s, int n)        /* does this line begin something that ends with `end`? */
{
    int i = 0, a, last;
    while (i < n && s[i] == ' ')
        i++;
    for (a = i; i < n && (tl_letter((uint8_t)s[i]) || tl_digit((uint8_t)s[i]));)
        i++;
    const char *w = s + a;
    int k = i - a;
    if (tl_is(w, k, "on") || tl_is(w, k, "to") || tl_is(w, k, "every") || tl_is(w, k, "repeat") || tl_is(w, k, "for") || tl_is(w, k, "while"))
        return true;
    if (tl_is(w, k, "else") && i == n)
        return true;
    if (!tl_is(w, k, "if") && !tl_is(w, k, "else"))
        return false;
    for (last = i; i < n;) {            /* `if ... then` with nothing after it, or no `then` */
        if (s[i] == '-' && i + 1 < n && s[i + 1] == '-')
            break;
        if (s[i] == '"')
            for (i++; i < n && s[i] != '"';)
                i++;
        int b = i;
        while (i < n && tl_letter((uint8_t)s[i]))
            i++;
        if (tl_is(s + b, i - b, "then"))
            last = i;
        if (i == b)
            i++;
    }
    if (tl_is(s + MAX(last - 4, 0), 4, "then"))
        for (; last < n && !(s[last] == '-' && last + 1 < n && s[last + 1] == '-'); last++)
            if (s[last] != ' ')
                return false;
    return true;
}
static bool shuts(const char *s, int n, bool *also_else)
{
    int i = 0, a;
    while (i < n && s[i] == ' ')
        i++;
    for (a = i; i < n && tl_letter((uint8_t)s[i]);)
        i++;
    *also_else = tl_is(s + a, i - a, "else");
    return *also_else || tl_is(s + a, i - a, "end");
}
static void code_typed(bool in_a_row)   /* before a change by typing */
{
    if (!in_a_row || !run_of_typing || TickCount() - code_when > 90) {
        snap();
        run_of_typing = in_a_row;
    }
    changed();
    code_new = true;
    code_bad = 0;
    code_when = TickCount();
}
static void indent(int by)              /* the lines that are chosen */
{
    int a = line_begin(MIN(ce.at, ce.from)), b = MAX(ce.at, ce.from);
    code_typed(false);
    for (int at = a; at <= b && at <= ce.n; at = line_end(at) + 1) {
        if (by > 0) {
            ed_move(&ce, at, false);
            ed_type(&ce, "  ", 2);
            b += 2;
        } else {
            for (int k = 0; k < 2 && at < ce.n && ce.s[at] == ' '; k++) {
                ed_move(&ce, at, false);
                ed_rub(&ce, true);
                b--;
            }
        }
    }
    ce.from = a;
    ce.at = MAX(b, a);
}
static void dedent_end(void)            /* `end` or `else` was just finished: out by one step */
{
    int a = line_begin(ce.at), e = line_end(ce.at), prev = a;
    bool els, was;
    if (!shuts(ce.s + a, e - a, &els))
        return;
    int in = 0, up = 0;
    while (ce.s[a + in] == ' ')
        in++;
    do {                                /* the line above that says something */
        if (!prev)
            return;
        prev = line_begin(prev - 1);
    } while (line_end(prev) == prev);
    while (ce.s[prev + up] == ' ')
        up++;
    int e2 = line_end(prev), want = opens(ce.s + prev, e2 - prev) ? up : up - 2;
    (void)was;
    if (want < 0 || in <= want)
        return;
    int at = ce.at;
    memmove(ce.s + a + want, ce.s + a + in, (size_t)(ce.n - a - in + 1));
    ce.n -= in - want;
    ed_move(&ce, at - (in - want), false);
}
static void code_return(void)
{
    code_typed(false);
    if (ce.at != ce.from)
        ed_rub(&ce, false);
    dedent_end();
    int a = line_begin(ce.at), in = 0;
    char s[90];
    while (a + in < ce.at && ce.s[a + in] == ' ' && in < 60)
        in++;
    bool begins = opens(ce.s + a, ce.at - a) && ce.at == line_end(ce.at);
    s[0] = '\n';
    memset(s + 1, ' ', 80);
    if (!begins) {
        ed_type(&ce, s, 1 + in);
        return;
    }
    int depth = 0;                      /* is there an `end` for it already? */
    for (int i = 0; i <= ce.n; i = line_end(i) + 1) {
        bool els;
        int n = line_end(i) - i;
        if (shuts(ce.s + i, n, &els) && !els)
            depth--;
        else if (opens(ce.s + i, n) && !shuts(ce.s + i, n, &els))
            depth++;
    }
    ed_type(&ce, s, 1 + in + 2);
    int at = ce.at;
    if (depth > 0) {
        ed_type(&ce, s, 1 + in);
        ed_type(&ce, "end", 3);
        ed_move(&ce, at, false);
    }
}
static void tidy(void)                  /* every line in by as much as it is deep */
{
    char *d = tl_get(MAC_CODE_MAX);
    int n = 0, deep = 0, line = line_of(ce.at);
    if (!d)
        return;
    code_typed(false);
    for (int i = 0; i <= ce.n; i = line_end(i) + 1) {
        int e = line_end(i), a = i;
        bool els;
        while (a < e && ce.s[a] == ' ')
            a++;
        while (e > a && ce.s[e - 1] == ' ')
            e--;
        if (shuts(ce.s + a, e - a, &els))
            deep = MAX(deep - 1, 0);
        for (int k = 0; k < deep * 2 && e > a && n < MAC_CODE_MAX - 2; k++)
            d[n++] = ' ';
        if (n + e - a >= MAC_CODE_MAX - 2)
            break;
        memcpy(d + n, ce.s + a, (size_t)(e - a));
        n += e - a;
        if (opens(ce.s + a, e - a))
            deep++;
        if (line_end(i) < ce.n)
            d[n++] = '\n';
    }
    memcpy(ce.s, d, (size_t)n);
    ce.s[ce.n = n] = 0;
    tl_free(d);
    ed_move(&ce, line_start(line), false);
    code_see();
}
static void put_code(const char *s)     /* an example, where the caret is; a handler goes to the end */
{
    code_typed(false);
    bool whole = opens(s, (int)(strlen(s))) && (tl_same(s, 3, "on ", 3) || tl_same(s, 3, "to ", 3) || tl_same(s, 6, "every ", 6));
    if (whole) {
        ed_move(&ce, ce.n, false);
        if (ce.n && ce.s[ce.n - 1] != '\n')
            ed_type(&ce, "\n", 1);
        if (ce.n > 1 && ce.s[ce.n - 2] != '\n')
            ed_type(&ce, "\n", 1);
    }
    int a = ce.at, in = whole ? 0 : MIN(a - line_begin(a), 60);
    if (!whole)
        for (int k = line_begin(a); k < a; k++)
            in = ce.s[k] == ' ' ? in : 0;
    for (const char *p = s; *p;) {
        int k = 0;
        while (p[k] && p[k] != '\n')
            k++;
        ed_type(&ce, p, k);
        p += k;
        if (*p == '\n') {
            char b[64];
            b[0] = '\n';
            memset(b + 1, ' ', 63);
            ed_type(&ce, b, 1 + in);
            p++;
        }
    }
    int blank = a;                      /* to the empty line in it */
    for (int i = a; i < ce.at; i = line_end(i) + 1)
        if (i > a && ce.s[i] == ' ' && line_end(i) < ce.n) {
            int k = i;
            while (ce.s[k] == ' ')
                k++;
            if (ce.s[k] == '\n') {
                blank = k;
                break;
            }
        }
    if (whole)
        ed_move(&ce, ce.n, false), ed_type(&ce, "\n", 1);
    if (blank > a)
        ed_move(&ce, blank, false);
    code_see();
}
static void go_handler(const char *event)      /* to `on EVENT NAME`; it is written if it isn't there */
{
    char want[80], s[120];
    const char *name = sel ? P.t[sel].name : "";
    ksnprintf(want, sizeof want, "on %s%s%s", event, name[0] ? " " : "", name);
    unfocus();
    mode = CODE;
    layout();
    int n = (int)strlen(want);
    for (int i = 0; i <= ce.n; i = line_end(i) + 1) {
        int e = line_end(i), k = 0, j = i;
        while (j < e && ce.s[j] == ' ')
            j++;
        for (; j < e && k < n; j++) {
            if (ce.s[j] == ' ' && j + 1 < e && ce.s[j + 1] == ' ')
                continue;
            if (tl_low((uint8_t)ce.s[j]) != tl_low((uint8_t)want[k]))
                break;
            k++;
        }
        if (k == n && (j >= e || !(tl_letter((uint8_t)ce.s[j]) || tl_digit((uint8_t)ce.s[j])))) {
            ed_move(&ce, line_end(MIN(e + 1, ce.n)), false);
            code_see();
            return;
        }
    }
    ksnprintf(s, sizeof s, "%s\n  \nend", want);
    put_code(s);
    ksnprintf(status, sizeof status, "Type what should happen, between \"%s\" and \"end\". For example: message \"Hello!\"", want);
}
static void what_it_does(int x, int y)
{
    static const char *const names[] = { "When It Is Clicked", "When It Is Clicked Twice", "When It Changes", "When Return Is Pressed in It", "While It Is Pulled", "When the Button Goes Down on It", "When the Button Comes Up" };
    static const char *const ev[] = { "click", "double_click", "change", "enter", "drag", "press", "release" };
    static const uint8_t fits[KINDS] = { 0, 1, 0x73, 0x0c, 4, 5, 4, 7, 4, 1, 0x73, 0x73, 0x73 };
    const char *list[7];
    int of[7], n = 0, f = fits[P.t[sel].kind];
    for (int i = 0; i < 7; i++)
        if (f >> i & 1)
            list[n] = names[i], of[n++] = i;
    int k = n == 1 ? 0 : pop_up(list, n, -1, x, y);
    if (k >= 0)
        go_handler(ev[of[k]]);
}
static void find(bool again)
{
    static const char *const ok[] = { "Cancel", "Find" };
    if (mode != CODE)
        return;
    if ((!again || !find_[0]) && (box("Find what in the code?", find_, sizeof find_, ok, 2, NULL) != 1 || !find_[0]))
        return;
    int n = (int)strlen(find_), at = tl_textfind(ce.s, ce.n, find_, n, MAX(ce.at, ce.from));
    if (at < 0)
        at = tl_textfind(ce.s, ce.n, find_, n, 0);
    if (at < 0) {
        say("It isn't in the code.");
        SysBeep(1);
        return;
    }
    ce.from = at;
    ce.at = at + n;
    code_see();
}

/* ---- files ---- */
static void title(void)
{
    uint8_t s[90];
    char b[80];
    if (has_spec) {
        memcpy(b, spec.name + 1, spec.name[0]);
        b[spec.name[0]] = 0;
    } else {
        ksnprintf(b, sizeof b, "Untitled Project");
    }
    char t[90];
    ksnprintf(t, sizeof t, "%s%s", b, unsaved ? " (changed)" : "");
    SetWTitle(app_win, nf_pstr(s, t));
}
static void failed(const char *what, OSErr e)
{
    char t[100];
    ksnprintf(t, sizeof t, "%s (error %d).", what, e);
    tell(t);
}
static bool save_it(bool ask)
{
    unfocus();
    code_in();
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        char b[60];
        ksnprintf(b, 28, "%s", P.title);
        if (has_spec)
            memcpy(name, spec.name, sizeof name);
        else
            ksnprintf(b + strlen(b), 12, " Project"), nf_pstr(name, b);
        StandardPutFile(nf_pstr(q, "Save this project as:"), name, &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    int n = p_save(NULL, 0);
    char *d = tl_get((size_t)n + 1);
    OSErr e = memFullErr;
    if (d) {
        p_save(d, n);
        e = app_write(&spec, d, n, app->creator, FOUR_CC('T', 'k', 'P', 'r'));
        tl_free(d);
    }
    if (e) {
        failed("The project couldn't be saved", e);
        return false;
    }
    unsaved = false;
    title();
    say("Saved.");
    return true;
}
static bool may_go(void)
{
    static const char *const b[] = { "Don't Save", "Cancel", "Save" };
    if (!unsaved)
        return true;
    int k = box("Save the changes to this project first?", NULL, 0, b, 3, NULL);
    return k == 0 || (k == 2 && save_it(false));
}
static void settled(void)               /* another project is here */
{
    typing = tool = sel = out_n = code_bad = code_top = code_left = pic_now = plist_top = 0;
    page_now = 1;
    forget(undo, &nundo);
    forget(redo, &nredo);
    code_out();
    unsaved = false;
    status[0] = 0;
    code_new = false;
    title();
    layout();
}
static void new_one(void)
{
    p_empty();
    ksnprintf(P.title, sizeof P.title, "My App");
    P.w = 420;
    P.h = 280;
    P.back = 0xf4f4f8;
    p_code_set("", 0);
    has_spec = false;
    mode = DESIGN;
    settled();
}
static void take(const char *d)         /* a project's bytes */
{
    const char *bad = p_load(d);
    P.w = MIN(P.w, MAXW);
    P.h = MIN(P.h, MAXH);
    if (bad) {
        new_one();
        tell(bad);
    }
}
static void open_it(const FSSpec *s)
{
    int16_t ref;
    int32_t n = 0;
    char *d = NULL;
    if (R.on)
        stop_run();
    if (!may_go())
        return;
    OSErr e = FSpOpenDF(s, fsRdPerm, &ref);
    if (!e) {
        e = GetEOF(ref, &n);
        if (!e && (n > 4000000 || !(d = tl_get((size_t)n + 9))))
            e = memFullErr;
        if (!e)
            e = FSRead(ref, &n, d);
        FSClose(ref);
    }
    if (e) {
        if (d)
            tl_free(d);
        failed("That couldn't be opened", e);
        return;
    }
    memset(d + n, 0, 9);
    spec = *s;
    has_spec = true;
    mode = DESIGN;
    if (memcmp(d, "Tinker 1", 8)) {
        tell("That isn't a Tinker project.");
        new_one();
    } else {
        take(d);
        settled();
    }
    tl_free(d);
}
static void example(int i)
{
    if (!may_go())
        return;
    Handle h = GetResource(FOUR_CC('T', 'k', 'E', 'x'), (int16_t)(128 + i));
    if (!h)
        return;
    int n = GetHandleSize(h);
    char *d = tl_get((size_t)n + 9);
    if (!d)
        return;
    memcpy(d, (void *)HandleBytes(h), (size_t)n);
    memset(d + n, 0, 9);
    mode = DESIGN;
    has_spec = false;
    take(d);
    tl_free(d);
    settled();
    say("An example. Press Run to try it; Code shows how it is made. Change what you like.");
}
static void make_app(void)
{
    StandardFileReply r;
    uint8_t q[60], name[64];
    char b[260];
    unfocus();
    if (!look_over(true))
        return;
    tl_stop();
    ksnprintf(b, 32, "%s", P.title);
    StandardPutFile(nf_pstr(q, "Save the application as:"), nf_pstr(name, b), &r);
    if (!r.sfGood)
        return;
    memcpy(b, r.sfFile.name + 1, r.sfFile.name[0]);     /* its name is the app's name */
    b[r.sfFile.name[0]] = 0;
    if (strcmp(b, P.title)) {
        snap();
        ksnprintf(P.title, sizeof P.title, "%s", b);
    }
    const char *bad = app_file(&r.sfFile);
    if (bad) {
        tell(bad);
        return;
    }
    char t[330];
    ksnprintf(t, sizeof t, "\"%s\" is an application now. Double-click it in the Finder to open it. It needs nothing else: you can copy it to another disk.\n\nTo change it later, keep the project too (Save, in the File menu).", b);
    static const char *const ok[] = { "OK" };
    box(t, NULL, 0, ok, 1, P.npic ? &P.pic[0] : NULL);
    layout();
}

/* ---- commands ---- */
static char *thing_clip;                /* a thing that was copied: a project with only it in it */
static void copy_thing(void)
{
    if (thing_clip)
        tl_free(thing_clip);
    thing_clip = NULL;
    int id = sel, *order = P.order, one[1] = { id }, n = P.norder, npic = P.npic, cn = P.code_n;
    P.order = one;
    P.norder = 1;
    P.npic = P.code_n = 0;
    int size = p_save(NULL, 0);
    if ((thing_clip = tl_get((size_t)size + 1)) != NULL) {
        p_save(thing_clip, size);
        thing_clip[size] = 0;
    }
    P.order = order;
    P.norder = n;
    P.npic = npic;
    P.code_n = cn;
}
static void fresh_name(int id)          /* button1 -> button2 */
{
    struct thing *t = &P.t[id];
    char base[TL_NAME];
    ksnprintf(base, sizeof base - 4, "%s", t->name);
    int n = (int)strlen(base);
    while (n > 1 && tl_digit((uint8_t)base[n - 1]))
        n--;
    base[n] = 0;
    t->name[0] = 0;
    for (int k = 2;; k++) {
        char b[TL_NAME + 8];
        ksnprintf(b, sizeof b, "%s%d", base, k);
        if (p_name_ok(b, id)) {
            ksnprintf(t->name, sizeof t->name, "%s", b);
            return;
        }
    }
}
static void duplicate(int id)
{
    snap();
    int k = p_copy_thing(id);
    if (!k)
        return;
    fresh_name(k);
    P.t[k].x += 16 * PT;
    P.t[k].y += 16 * PT;
    sel = k;
    layout();
}
static void paste_thing(void)
{
    if (!thing_clip)
        return;
    /* read it with the loader into a second project, then take the thing over */
    struct project was = P;
    memset(&P, 0, sizeof P);
    bool ok = p_start() && !p_load(thing_clip) && P.n;
    struct thing got = { 0 };
    if (ok) {
        got = P.t[1];
        P.t[1].kind = 0;
        P.n = P.norder = 0;
    }
    p_empty();
    if (P.t)
        tl_free(P.t);
    if (P.order)
        tl_free(P.order);
    P = was;
    if (!ok)
        return;
    snap();
    int k = p_slot();
    if (!k)
        return;
    P.t[k] = got;
    if (!p_name_ok(got.name, k))
        fresh_name(k);
    P.t[k].x = clampi(got.x + 16 * PT, 0, (P.w - 10) * PT);
    P.t[k].y = clampi(got.y + 16 * PT, 0, (P.h - 10) * PT);
    P.t[k].page = (uint8_t)(got.page ? page_now : 0);
    sel = k;
    layout();
}
static void cut_page(void)
{
    static const char *const b[] = { "Cancel", "Delete" };
    char t[90];
    ksnprintf(t, sizeof t, "Delete page %d, and everything on it?", page_now);
    if (box(t, NULL, 0, b, 2, NULL) != 1)
        return;
    snap();
    for (int i = P.n; i > 0; i--) {
        if (!P.t[i].kind)
            continue;
        if (P.t[i].page == page_now)
            p_cut_thing(i);
        else if (P.t[i].page > page_now)
            P.t[i].page--;
    }
    P.pages--;
    page_now = MIN(page_now, P.pages);
    sel = 0;
}
static bool name_pic(const char *ask, char *name)
{
    static const char *const ok[] = { "Cancel", "OK" };
    if (box(ask, name, TL_NAME, ok, 2, NULL) != 1 || !name[0])
        return false;
    for (char *p = name; *p; p++)       /* one word, as the file has it */
        if ((uint8_t)*p <= 32 || *p == '"' || *p == '/')
            *p = '_';
    return true;
}
static void free_pic_name(char *name)
{
    if (!P.npic && !strcmp(name, "picture1"))
        ksnprintf(name, TL_NAME, "icon");
    for (int k = P.npic + 1; p_pic(name, (int)strlen(name)) >= 0; k++)
        ksnprintf(name, TL_NAME, "picture%d", k);
}
static const uint8_t pic_sizes[] = { 16, 24, 32, 48, 64 };
static int ask_size(int x, int y)
{
    static const char *const s[] = { "16 x 16", "24 x 24", "32 x 32 (icons)", "48 x 48", "64 x 64" };
    int k = pop_up(s, 5, 2, x, y);
    return k < 0 ? 0 : pic_sizes[k];
}
static void add_pic(const char *name0, int w, int h)
{
    char name[TL_NAME];
    ksnprintf(name, sizeof name, "%s", name0);
    free_pic_name(name);
    snap();
    int i = p_new_pic(name, w, h);
    if (i < 0) {
        tell("There are too many pictures.");
        return;
    }
    pic_now = i;
    plist_top = MAX(plist_top, i - PLIST_N + 1);
}
static void import(void)
{
    StandardFileReply r;
    NFPictureInfo info;
    int size = ask_size(10, FOOT - 34);
    if (!size)
        return;
    StandardGetFile(NULL, -1, NULL, &r);
    if (!r.sfGood)
        return;
    int32_t ref = NFOpenPicture(&r.sfFile, &info);
    if (ref <= 0) {
        tell("That isn't a picture Tinker can read. It knows PNG, JPEG, GIF, WebP, SVG and BMP.");
        return;
    }
    int w = size, h = size;
    if (info.width > info.height)
        h = MAX(size * info.height / MAX(info.width, 1), 1);
    else
        w = MAX(size * info.width / MAX(info.height, 1), 1);
    uint32_t *a = tl_get((size_t)(w * h * 4)), *b = tl_get((size_t)(w * h * 4));
    if (a && b) {                       /* over white and over black: where they differ it is clear */
        for (int i = 0; i < w * h; i++)
            a[i] = 0xffffff00, b[i] = 0;
        if (NFPictureIsClear(ref)) {
            NFShowPictureOver(ref, 0, w, h, 0, 0, w, h, a, w);
            NFShowPictureOver(ref, 0, w, h, 0, 0, w, h, b, w);
        } else {
            NFShowPicture(ref, 0, w, h, 0, 0, w, h, a, w);
            memcpy(b, a, (size_t)(w * h * 4));
        }
        char name[TL_NAME];
        int n = MIN(r.sfFile.name[0], TL_NAME - 1);
        memcpy(name, r.sfFile.name + 1, (size_t)n);
        name[n] = 0;
        for (int i = 0; i < n; i++)
            if (name[i] == '.')
                name[i] = 0;
            else if ((uint8_t)name[i] <= 32)
                name[i] = '_';
        int had = P.npic;
        add_pic(name[0] ? name : "picture1", w, h);
        for (int i = 0; P.npic > had && i < w * h; i++) {
            uint32_t c = __builtin_bswap32(a[i]) & 0xffffff, d = __builtin_bswap32(b[i]) & 0xffffff;
            int best = 1, far = 1 << 30;
            if ((int)(c >> 8 & 255) - (int)(d >> 8 & 255) > 128)
                continue;
            for (int k = 1; k <= P_COLOURS; k++) {
                int dr = (int)(c >> 16 & 255) - (int)(p_palette[k] >> 16 & 255), dg = (int)(c >> 8 & 255) - (int)(p_palette[k] >> 8 & 255), db = (int)(c & 255) - (int)(p_palette[k] & 255);
                int e = dr * dr * 3 + dg * dg * 6 + db * db;
                if (e < far)
                    far = e, best = k;
            }
            P.pic[pic_now].px[i] = (uint8_t)best;
        }
    }
    if (a)
        tl_free(a);
    if (b)
        tl_free(b);
    NFClosePicture(ref);
}
static void change_pic(int id)
{
    struct pic *p = &P.pic[pic_now];
    uint8_t *o = tl_get((size_t)(p->w * p->h));
    if (!o)
        return;
    snap();
    p = &P.pic[pic_now];
    memcpy(o, p->px, (size_t)(p->w * p->h));
    int w = p->w, h = p->h;
    if (id == B_FLIP) {
        for (int i = 0; i < w * h; i++)
            p->px[i] = o[i / w * w + w - 1 - i % w];
    } else {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                p->px[x * h + h - 1 - y] = o[y * w + x];
        p->w = h;
        p->h = w;
    }
    tl_free(o);
}

static void command(int menu, int item);
static void button(int id)
{
    int x = PX + 14, w = PANEL - 28;
    if (R.on) {
        if (id == B_CODE || id == B_DESIGN) {   /* to watch what it prints */
            mode = id == B_CODE ? CODE : DESIGN;
            layout();
            return;
        }
        stop_run();
        return;
    }
    if (id != B_PUT)
        unfocus();
    struct thing *t = &P.t[sel];
    switch (id) {
    case B_DESIGN: mode = DESIGN; break;
    case B_CODE: mode = CODE; break;
    case B_PICS: mode = PICS; break;
    case B_RUN: run(); return;
    case B_APP: make_app(); return;
    case B_BOLD: snap(); t->bold = !t->bold; break;
    case B_CENTRED: snap(); t->centred = !t->centred; break;
    case B_SERIF: snap(); t->serif = !t->serif; break;
    case B_VISIBLE: snap(); t->hidden = !t->hidden; break;
    case B_ENABLED: snap(); t->off = !t->off; break;
    case B_FILL: ink_now = false; break;
    case B_INK: ink_now = true; break;
    case B_EVENT: what_it_does(x, FOOT - 64); return;
    case B_DELETE: command(M_EDIT, E_DELETE); return;
    case B_PAGEB: page_now--; break;
    case B_PAGEF: page_now++; break;
    case B_PAGEN:
        if (P.pages < 99) {
            snap();
            if (P.pages == 1)           /* what is there now belongs to the first */
                for (int i = 1; i <= P.n; i++)
                    P.t[i].page = P.t[i].kind ? 1 : 0;
            page_now = ++P.pages;
            say("A new page. In the code, page = 2 goes to page 2.");
        }
        break;
    case B_PAGEX: cut_page(); break;
    case B_ICON:
        mode = PICS;
        pic_now = 0;
        if (!P.npic)
            add_pic("picture1", 32, 32);
        break;
    case B_START: sel = 0; go_handler("start"); return;
    case B_PUT:
        if (word_now >= 0 && word_now < nlist)
            put_code(list_[word_now].how);
        break;
    case B_NEWPIC: {
        int size = ask_size(10, FOOT - 64);
        if (size)
            add_pic("picture1", size, size);
        break;
    }
    case B_IMPORT: import(); break;
    case B_NAMEPIC: {
        char name[TL_NAME], was[TL_NAME];
        ksnprintf(name, sizeof name, "%s", P.pic[pic_now].name);
        ksnprintf(was, sizeof was, "%s", name);
        if (!name_pic("What should this picture be called?", name) || !strcmp(name, was))
            break;
        if (p_pic(name, (int)strlen(name)) >= 0 && p_pic(name, (int)strlen(name)) != pic_now) {
            tell("Another picture has that name already.");
            break;
        }
        snap();
        ksnprintf(P.pic[pic_now].name, TL_NAME, "%s", name);
        for (int i = 1; i <= P.n; i++)
            if (P.t[i].kind == K_PICTURE && !strcmp(p_str(P.t[i].text), was))
                p_text(&P.t[i], name);
        break;
    }
    case B_CUTPIC: snap(); p_cut_pic(pic_now); pic_now = MAX(MIN(pic_now, P.npic - 1), 0); break;
    case B_COPYPIC: {
        struct pic p = P.pic[pic_now];
        int had = P.npic;
        add_pic("picture1", p.w, p.h);
        if (P.npic > had)
            memcpy(P.pic[pic_now].px, p.px, (size_t)(p.w * p.h));
        break;
    }
    case B_USEPIC: {                    /* into the window */
        snap();
        int id_ = p_new_thing(K_PICTURE, P.w / 2 - 32, P.h / 2 - 32);
        if (id_) {
            const struct pic *p = &P.pic[pic_now];
            int k = MAX(64 / MAX(p->w, p->h), 1);
            p_text(&P.t[id_], p->name);
            P.t[id_].w = p->w * k;
            P.t[id_].h = p->h * k;
            P.t[id_].page = (uint8_t)(P.pages > 1 ? page_now : 0);
            if (p_name_ok(p->name, id_))
                ksnprintf(P.t[id_].name, TL_NAME, "%s", p->name);
            sel = id_;
            mode = DESIGN;
            say("It is in the window now. Pull it to where it should be.");
        }
        break;
    }
    case B_FLIP:
    case B_TURN: change_pic(id); break;
    }
    (void)w;
    layout();
}
static void command(int menu, int item)
{
    if (R.on)
        stop_run();
    struct ed_text *e = typing == R_WORDS ? &row_ed : mode == CODE && !typing ? &ce : NULL;
    if (menu == M_FILE) {
        switch (item) {
        case F_NEW:
            unfocus();
            if (may_go())
                new_one();
            break;
        case F_OPEN: {
            StandardFileReply r;
            OSType type = FOUR_CC('T', 'k', 'P', 'r');
            StandardGetFile(NULL, 1, &type, &r);
            if (r.sfGood)
                open_it(&r.sfFile);
            break;
        }
        case F_SAVE: save_it(false); break;
        case F_SAVEAS: save_it(true); break;
        case F_APP: make_app(); break;
        case F_QUIT: app_quit = true; break;
        }
    } else if (menu == M_EDIT) {
        switch (item) {
        case E_UNDO: go_back(undo, &nundo, redo, &nredo); break;
        case E_REDO: go_back(redo, &nredo, undo, &nundo); break;
        case E_CUT:
        case E_COPY:
        case E_PASTE:
        case E_ALL:
            if (e) {
                if (item != E_COPY && item != E_ALL) {
                    if (e == &ce)
                        code_typed(false);
                    else
                        snap();
                }
                bool did = edit_clip(e, item == E_ALL ? 3 : item - E_CUT);
                if (e == &ce)
                    code_see();
                else if (did)
                    p_text(&P.t[sel], row_buf);
                app_dirty = true;
            } else if (typing) {
                char b[64];
                if (item == E_COPY || item == E_CUT) {
                    clip_out(row_buf, (int)strlen(row_buf));
                    if (item == E_CUT)
                        row_buf[0] = 0, row_f.caret = 0;
                } else if (item == E_PASTE) {
                    struct ed_text t;
                    b[0] = 0;
                    ed_begin(&t, b, sizeof b);
                    edit_clip(&t, 2);
                    for (int i = 0; b[i] && b[i] != '\n'; i++)
                        app_field_key(&row_f, (uint8_t)b[i]);
                }
                app_dirty = true;
            } else if (mode == DESIGN && sel && item != E_PASTE && item != E_ALL) {
                copy_thing();
                if (item == E_CUT)
                    command(M_EDIT, E_DELETE);
            } else if (mode == DESIGN && item == E_PASTE) {
                paste_thing();
            }
            break;
        case E_DELETE:
            if (e) {
                if (e == &ce)
                    code_typed(false);
                ed_rub(e, false);
                if (e == &row_ed)
                    p_text(&P.t[sel], row_buf);
            } else if (mode == DESIGN && sel) {
                typing = 0;
                snap();
                p_cut_thing(sel);
                sel = 0;
                code_new = true;
                layout();
            }
            app_dirty = true;
            break;
        case E_DUP:
            if (mode == DESIGN && sel)
                unfocus(), duplicate(sel);
            break;
        case E_FIND: find(false); break;
        case E_MORE: find(true); break;
        case E_TIDY:
            mode = CODE;
            layout();
            tidy();
            break;
        }
    } else if (menu == M_SHOW) {
        if (item == S_RUN)
            run();
        else if (item >= S_DESIGN && item <= S_PICS)
            button(B_DESIGN + item - S_DESIGN);
    } else if (menu == M_THING && item == T_CODE) {
        sel = 0;
        go_handler("start");
    } else if (menu == M_THING && sel) {
        struct thing *t = &P.t[sel];
        unfocus();
        if (item == T_EVENT) {
            what_it_does(PX + 14, FOOT - 64);
            return;
        }
        snap();
        if (item == T_FRONT) {
            p_front(sel);
        } else if (item == T_BACK) {
            int k = P.norder - 1;
            for (int i = P.norder - 1; i >= 0; i--)
                if (P.order[i] != sel)
                    P.order[k--] = P.order[i];
            P.order[0] = sel;
        } else if (item == T_MIDDLE) {
            t->x = (P.w - t->w) / 2 * PT;
        } else if (item == T_WIDE) {
            t->x = 16 * PT;
            t->w = P.w - 32;
        }
        layout();
    } else if (menu == M_EXAMPLES) {
        example(item - 1);
    }
}
static void on(int menu, int item, bool yes)
{
    MenuHandle m = GetMenuHandle((int16_t)menu);
    if (!m)
        return;
    if (yes)
        EnableItem(m, (int16_t)item);
    else
        DisableItem(m, (int16_t)item);
}
static void menus(void)
{
    bool text = typing || mode == CODE;
    on(M_EDIT, E_UNDO, nundo > 0);
    on(M_EDIT, E_REDO, nredo > 0);
    for (int i = E_CUT; i <= E_COPY; i++)
        on(M_EDIT, i, text || (mode == DESIGN && sel));
    on(M_EDIT, E_PASTE, text || (mode == DESIGN && thing_clip));
    on(M_EDIT, E_DELETE, text || (mode == DESIGN && sel));
    on(M_EDIT, E_ALL, typing == R_WORDS || (mode == CODE && !typing));
    on(M_EDIT, E_DUP, mode == DESIGN && sel);
    on(M_EDIT, E_FIND, mode == CODE);
    on(M_EDIT, E_MORE, mode == CODE && find_[0]);
    on(M_SHOW, S_STOP, R.on);
    MenuHandle m = GetMenuHandle(M_SHOW);
    for (int i = 0; m && i < 3; i++)
        CheckItem(m, (int16_t)(S_DESIGN + i), (int)mode == i);
    for (int i = T_FRONT; i <= T_EVENT; i++)
        if (i != 3 && i != 6)
            on(M_THING, i, mode == DESIGN && sel);
}

/* ---- the mouse ---- */
static enum { D_NONE, D_MOVE, D_SIZE, D_NEW, D_WINDOW, D_TEXT, D_WORDS, D_BAR, D_LIST, D_DRAW, D_SHAPE } dragging;
static int from_x, from_y, was_x, was_y, was_w, was_h, grip;
static bool moved;
static int grid(int v) { return (v + 4002) / 4 * 4 - 4000; }
static int code_at(int x, int y)
{
    int line = code_top + (y - TOP - 4 < 0 ? -1 : (y - TOP - 4) / ROW), col = MAX(x - GUTTER - 6 + mono / 2, 0) / MAX(mono, 1) + code_left;
    if (line < 0)
        return 0;
    if (line >= code_lines())
        return ce.n;
    int a = line_start(line);
    return MIN(a + col, line_end(a));
}
static void pic_fill(int x, int y)
{
    struct pic *p = &P.pic[pic_now];
    static uint16_t todo[P_SIDE * P_SIDE];
    int was = p->px[y * p->w + x], n = 0;
    if (was == pic_colour)
        return;
    p->px[y * p->w + x] = (uint8_t)pic_colour;
    todo[n++] = (uint16_t)(y * p->w + x);
    while (n) {
        int at = todo[--n], ax = at % p->w, ay = at / p->w;
        static const int8_t d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            int bx_ = ax + d[k][0], by = ay + d[k][1];
            if (bx_ >= 0 && by >= 0 && bx_ < p->w && by < p->h && p->px[by * p->w + bx_] == was) {
                p->px[by * p->w + bx_] = (uint8_t)pic_colour;
                todo[n++] = (uint16_t)(by * p->w + bx_);
            }
        }
    }
}
static int swatch_at(int x, int y, int top)
{
    int i = (x - PX - 14) / 16, j = (y - top) / 16;
    return top && x >= PX + 14 && y >= top && i < 12 && j < 4 ? j * 12 + i : -1;
}
static void press(int x, int y, int clicks, int mods)
{
    dragging = D_NONE;
    moved = false;
    from_x = x;
    from_y = y;
    if (R.on) {
        stop_run();
        return;
    }
    if (y < TOP || y >= FOOT)
        return;
    for (int i = 0; i < npops; i++) {
        const struct pop *p = &pops[i];
        if (x < p->x || x >= p->x + p->w || y < p->y || y >= p->y + 24)
            continue;
        if (p->id == 3) {
            int k = pop_up(topics, (int)ARRAY_SIZE(topics), topic, p->x, p->y);
            if (k >= 0)
                topic = k, word_now = -1, words_top = 0;
        } else if (p->id == 1) {
            const char *list[P_PICS + 2];
            int n = 0;
            for (; n < P.npic; n++)
                list[n] = P.pic[n].name;
            if (n)
                list[n++] = "-";
            list[n++] = "Draw a New One\xc9";
            int k = pop_up(list, n, p_pic(p_str(P.t[sel].text), (int)strlen(p_str(P.t[sel].text))), p->x, p->y);
            unfocus();
            if (k == n - 1) {
                add_pic("picture1", 32, 32);
                p_text(&P.t[sel], P.pic[pic_now].name);
                mode = PICS;
            } else if (k >= 0 && k < P.npic) {
                snap();
                p_text(&P.t[sel], P.pic[k].name);
            }
            layout();
        } else {
            char b[21][20];
            const char *list[21];
            int n = MIN(P.pages, 20);
            for (int k = 0; k <= n; k++) {
                ksnprintf(b[k], 20, k ? "Page %d" : "Every Page", k);
                list[k] = b[k];
            }
            int k = pop_up(list, n + 1, P.t[sel].page, p->x, p->y);
            if (k >= 0) {
                unfocus();
                snap();
                P.t[sel].page = (uint8_t)k;
                page_now = k ? k : page_now;
            }
            layout();
        }
        return;
    }
    for (int i = 0; i < nrows; i++) {
        const struct row *r = &rows[i];
        if (x < r->x || x >= r->x + r->w || y < r->y || y >= r->y + r->h)
            continue;
        if (typing != r->id)
            focus_row(r->id);
        if (r->id == R_WORDS) {
            int line = 0, xx;
            use_font(kFontSans, 12, 0);
            ed_place(&row_ed, row_ed.at, r->w - 12, ww, &line, &xx);
            line = MAX(line - (r->h - 5) / lead + 1, 0);
            int at = ed_point(&row_ed, MAX(y - r->y - 3, 0) / lead + line, x - r->x - 5, r->w - 12, ww);
            if (clicks == 2)
                ed_word(&row_ed, at);
            else
                ed_move(&row_ed, at, mods & shiftKey);
        } else {
            cv_font(kFontSans, 12, 0);
            int at = 0, xx = r->x + 5;
            for (; row_buf[at] && xx + TextWidth(row_buf + at, 0, 1) / 2 < x; at++)
                xx += TextWidth(row_buf + at, 0, 1);
            row_f.caret = at;
        }
        app_dirty = true;
        return;
    }
    if (mode == DESIGN) {
        int k = swatch_at(x, y, swatch_y);
        unfocus();
        if (k >= 0) {
            bool ink = sel && ink_now && has_words(P.t[sel].kind);
            uint32_t c = k ? p_palette[k] : 0xff000000;
            if (k || (sel && !ink)) {
                snap();
                *(!sel ? &P.back : ink ? &P.t[sel].ink : &P.t[sel].colour) = c;
            }
            return;
        }
        if (x < LEFT) {
            int t = (y - TOP - 8) / TOOL_H;
            if (t >= 0 && t < KINDS) {
                tool = t == tool ? 0 : t;
                if (clicks > 1 && t) {  /* straight into the middle */
                    snap();
                    sel = p_new_thing(t, P.w / 2 - 50, P.h / 2 - 14);
                    P.t[sel].page = (uint8_t)(P.pages > 1 ? page_now : 0);
                    tool = 0;
                }
                layout();
            }
            return;
        }
        if (x >= PX)
            return;
        int wx = x - OX, wy = y - OY;
        if (!sel && !tool && ABS(wx - P.w) < 12 && ABS(wy - P.h) < 12) {
            dragging = D_WINDOW;
            was_w = P.w;
            was_h = P.h;
            return;
        }
        if (tool && wx >= 0 && wy >= 0 && wx < P.w && wy < P.h) {
            snap();
            sel = p_new_thing(tool, grid(wx), grid(wy));
            if (sel) {
                P.t[sel].page = (uint8_t)(P.pages > 1 ? page_now : 0);
                dragging = D_NEW;
            }
            tool = 0;
            layout();
            return;
        }
        if (sel && on_page(&P.t[sel]))
            for (int i = 0; i < 9; i++)
                if (i != 4 && ABS(wx - handle_x(&P.t[sel], i)) < 5 && ABS(wy - handle_y(&P.t[sel], i)) < 5) {
                    dragging = D_SIZE;
                    grip = i;
                }
        if (!dragging) {
            int hit = 0;
            for (int i = P.norder - 1; i >= 0 && !hit; i--) {
                const struct thing *t = &P.t[P.order[i]];
                if (on_page(t) && wx * PT >= t->x && wx * PT < t->x + t->w * PT && wy * PT >= t->y && wy * PT < t->y + t->h * PT)
                    hit = P.order[i];
            }
            sel = hit;
            dragging = hit ? D_MOVE : D_NONE;
            layout();
            if (hit && clicks == 2) {
                dragging = D_NONE;
                what_it_does(x, y);
                return;
            }
        }
        if (sel) {
            was_x = (int)(P.t[sel].x / PT);
            was_y = (int)(P.t[sel].y / PT);
            was_w = P.t[sel].w;
            was_h = P.t[sel].h;
        }
        return;
    }
    if (mode == CODE) {
        if (x >= PX) {
            int k = (y - LIST_Y - 1) / LIST_ROW;
            if (nlist > LIST_N && x >= W - 14 - 13 && y >= LIST_Y && y < HELP_Y) {
                dragging = D_LIST;
            } else if (y > LIST_Y && k < LIST_N && words_top + k < nlist) {
                word_now = words_top + k;
                if (clicks == 2)
                    put_code(list_[word_now].how);
            }
            app_dirty = true;
        } else if (y >= TOP + CODE_H) {
            return;
        } else if (x >= PX - 14) {
            dragging = D_BAR;
        } else {
            int at = code_at(x, y);
            if (x < GUTTER) {           /* a line number: the line */
                ce.from = line_begin(at);
                ce.at = MIN(line_end(at) + 1, ce.n);
            } else if (clicks == 2) {
                ed_word(&ce, at);
            } else {
                ed_move(&ce, at, mods & shiftKey);
                dragging = D_TEXT;
            }
            run_of_typing = 0;
            blink = true;
            app_dirty = true;
        }
        return;
    }
    /* pictures */
    if (x < 140) {
        int i = plist_top + (y - TOP - 8) / PLIST_ROW;
        if (i < P.npic && y < FOOT - 70)
            pic_now = i;
        layout();
        return;
    }
    if (!P.npic)
        return;
    int k = swatch_at(x, y, TOP + 240);
    if (k >= 0) {
        pic_colour = k;
        if (pic_tool == RUB)
            pic_tool = PEN;
    }
    if (x >= PX + 14 && y >= TOP + 170 && y < TOP + 226)
        pic_tool = MIN((y - TOP - 170) / 28 * 3 + MIN((x - PX - 14) / 65, 2), PTOOLS - 1);
    int z = zoom(), cx = (x - GX) / z, cy = (y - GY) / z;
    app_dirty = true;
    if (x < GX || y < GY || cx >= P.pic[pic_now].w || cy >= P.pic[pic_now].h)
        return;
    if (mods & optionKey) {             /* take the colour from there */
        pic_colour = P.pic[pic_now].px[cy * P.pic[pic_now].w + cx];
        return;
    }
    snap();
    drag_x0 = drag_x1 = cx;
    drag_y0 = drag_y1 = cy;
    if (pic_tool == FILL) {
        pic_fill(cx, cy);
    } else if (pic_tool <= RUB) {
        dot_set(cx, cy);
        dragging = D_DRAW;
    } else {
        dragging = D_SHAPE;
        shaping = true;
    }
}
static void drag(int x, int y)
{
    int dx = x - from_x, dy = y - from_y;
    if (!dragging || R.on)
        return;
    struct thing *t = &P.t[sel];
    if (!moved && (dragging == D_MOVE || dragging == D_SIZE || dragging == D_WINDOW)) {
        if (ABS(dx) + ABS(dy) < 3)
            return;
        snap();
    }
    moved = true;
    switch (dragging) {
    case D_MOVE:
        t->x = clampi(grid(was_x + dx), 8 - t->w, P.w - 8) * PT;
        t->y = clampi(grid(was_y + dy), 8 - t->h, P.h - 8) * PT;
        break;
    case D_NEW:
        if (ABS(dx) > 7 || ABS(dy) > 7) {
            t->w = MAX(grid(dx), 8);
            t->h = MAX(grid(dy), 8);
        }
        break;
    case D_SIZE: {
        int l = was_x, r = was_x + was_w, u = was_y, b = was_y + was_h;
        if (grip % 3 == 0)
            l = MIN(grid(l + dx), r - 8);
        else if (grip % 3 == 2)
            r = MAX(grid(r + dx), l + 8);
        if (grip / 3 == 0)
            u = MIN(grid(u + dy), b - 8);
        else if (grip / 3 == 2)
            b = MAX(grid(b + dy), u + 8);
        t->x = l * PT;
        t->y = u * PT;
        t->w = r - l;
        t->h = b - u;
        break;
    }
    case D_WINDOW:
        P.w = (int)clampi(grid(was_w + dx), 80, MAXW);
        P.h = (int)clampi(grid(was_h + dy), 60, MAXH);
        break;
    case D_TEXT:
        ed_move(&ce, code_at(x, y), true);
        code_see();
        break;
    case D_BAR: code_top = (int)clampi((int64_t)(y - TOP - 10) * code_lines() / MAX(CODE_H - 20, 1), 0, MAX(code_lines() - code_rows(), 0)); break;
    case D_LIST: words_top = (int)clampi((y - LIST_Y - 10) * (nlist - LIST_N) / (LIST_N * LIST_ROW - 20), 0, MAX(nlist - LIST_N, 0)); break;
    case D_DRAW:
    case D_SHAPE: {
        int z = zoom(), cx = (int)clampi(x < GX ? -1 : (x - GX) / z, dragging == D_DRAW ? -99 : 0, dragging == D_DRAW ? 199 : P.pic[pic_now].w - 1),
            cy = (int)clampi(y < GY ? -1 : (y - GY) / z, dragging == D_DRAW ? -99 : 0, dragging == D_DRAW ? 199 : P.pic[pic_now].h - 1);
        if (dragging == D_DRAW) {
            pic_line(drag_x1, drag_y1, cx, cy, dot_set);
        }
        drag_x1 = cx;
        drag_y1 = cy;
        break;
    }
    default: break;
    }
    app_dirty = true;
}
static void release(int x, int y)
{
    if (dragging == D_BAR || dragging == D_LIST)
        moved = true, drag(x, y);
    if (dragging == D_SHAPE && shaping)
        pic_shape(dot_set);
    shaping = false;
    dragging = D_NONE;
    app_dirty = true;
}
static void wheel(int x, int y, int n)
{
    if (R.on && FrontWindow() == R.win)
        return;
    if (mode == CODE && x >= PX)
        words_top = (int)clampi(words_top + n * 3, 0, MAX(nlist - LIST_N, 0));
    else if (mode == CODE)
        code_top = (int)clampi(code_top + n * 3, 0, MAX(code_lines() - code_rows(), 0));
    else if (mode == PICS && x < 140)
        plist_top = (int)clampi(plist_top + n, 0, MAX(P.npic - PLIST_N, 0));
    (void)y;
    app_dirty = true;
}

/* ---- the keyboard ---- */
static void key(int ch, int vk, int mods)
{
    (void)vk;
    if (R.on)
        return;
    blink = true;
    app_dirty = true;
    if (typing == R_WORDS) {
        bool m;
        if (ch == 27 || ch == 3) {
            unfocus();
            return;
        }
        if (!run_of_typing && (ch >= 32 || ch == 8 || ch == 13)) {
            snap();
            run_of_typing = 1;
        }
        use_font(kFontSans, 12, 0);
        if (edit_keys(&row_ed, ch, mods, rows[1].w - 12, true, &m)) {
            p_text(&P.t[sel], row_buf);
            changed();
        }
        return;
    }
    if (typing) {
        if (ch == 13 || ch == 3) {
            unfocus();
            layout();
        } else if (ch == 27) {
            typing = 0;
        } else if (ch == 9) {
            int i = 0;
            while (i < nrows && rows[i].id != typing)
                i++;
            focus_row(rows[(i + 1) % nrows].id);
        } else {
            app_field_key(&row_f, ch);
        }
        return;
    }
    if (mode == CODE) {
        bool m;
        int line = line_of(ce.at);
        if (ch == 13) {
            code_return();
        } else if (ch == 9) {
            if (line_of(ce.from) != line || (mods & shiftKey)) {
                indent(mods & shiftKey ? -1 : 1);
            } else {
                code_typed(false);
                ed_type(&ce, "  ", 2);
            }
        } else if (ch == 1) {
            ed_move(&ce, line_begin(ce.at), mods & shiftKey);
        } else if (ch == 4) {
            ed_move(&ce, line_end(ce.at), mods & shiftKey);
        } else if (ch == 11 || ch == 12) {
            code_top = (int)clampi(code_top + (ch == 11 ? -1 : 1) * (code_rows() - 1), 0, MAX(code_lines() - code_rows(), 0));
            return;
        } else {
            if (ch >= 32 || ch == 8)
                code_typed(true);
            use_font(kFontMono, 12, 0);
            edit_keys(&ce, ch, mods, 1 << 28, true, &m);
        }
        code_see();
        return;
    }
    if (mode == DESIGN) {
        struct thing *t = &P.t[sel];
        if (ch == 27) {
            tool = 0;
            sel = 0;
            layout();
        } else if (sel && (ch == 8 || ch == 127)) {
            command(M_EDIT, E_DELETE);
        } else if (sel && ch >= 28 && ch <= 31) {
            int by = mods & shiftKey ? 10 : 1;
            if (!run_of_typing)
                snap(), run_of_typing = 1;
            t->x += (ch == 28 ? -by : ch == 29 ? by : 0) * PT;
            t->y += (ch == 30 ? -by : ch == 31 ? by : 0) * PT;
            changed();
        } else if (sel && has_words(t->kind) && ch >= 32) {     /* typing: into its words */
            focus_row(R_WORDS);
            row_ed.from = 0;
            row_ed.at = row_ed.n;
            key(ch, vk, mods);
        }
    }
}

/* ---- all the time ---- */
static bool event(const EventRecord *e) { return r_event(e); }
static void tick(void)
{
    static uint32_t blinked;
    uint32_t now = TickCount();
    if (R.on) {
        bool front = FrontWindow() == R.win;
        if (front != r_menus_in) {
            if (front)
                r_menus(true);
            else
                menus_back();
        }
        r_step();
        if (R.stop)
            stop_run();
        return;
    }
    if (now - blinked >= 30) {
        blinked = now;
        blink = !blink;
        app_dirty |= app_win == FrontWindow() && (typing || mode == CODE);
    }
    if (code_new && mode == CODE && now - code_when > 100 && app_win == FrontWindow())
        look_over(false);
}
static void open_spec(const FSSpec *s) { open_it(s); }
static bool close_all(void)
{
    if (R.on)
        stop_run();
    unfocus();
    closing = true;
    bool ok = may_go();
    closing = false;
    return ok;
}
static void start(void)
{
    bar = GetMenuBar();
    code_buf = tl_get(MAC_CODE_MAX);
    if (!code_buf || !p_start() || !cv_new(&stage, MAXW, MAXH)) {
        app_quit = true;
        return;
    }
    new_one();
}

static struct app me = {
    .name = "Tinker", .creator = FOUR_CC('N', 'f', 'T', 'k'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = W0, .minh = H0, .resized = layout, .period = 1, .background = true, .start = start, .tick = tick, .draw = draw,
    .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command, .open = open_spec, .close = close_all,
    .button = button, .event = event, .wheel = wheel,
};
int main(void)
{
    Handle h = GetResource(FOUR_CC('T', 'I', 'N', 'K'), 128);
    if (h) {                            /* this is an app that was made with it */
        uint32_t n = (uint32_t)GetHandleSize(h);
        char *d = tl_get(n + 1);
        if (!d || !p_start())
            return 1;
        memcpy(d, (void *)HandleBytes(h), n);
        d[n] = 0;
        ReleaseResource(h);
        return r_alone(d);
    }
    return app_run(&me);
}
