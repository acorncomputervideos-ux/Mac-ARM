/*
 * Foolscap - a word processor (0.95; original code; docs/FOOLSCAP.md):
 * pages as they will print, looks, styles, lists, finding and replacing,
 * undo, and rich text files that other word processors read. The document
 * itself is doc.h.
 */
#include "apps/common/app.h"
#include "apps/common/spelling.h"
#include "apps/foolscap/doc.h"
#include "toolbox/agenda.h"

enum { M_FILE = 129, M_EDIT, M_FONT, M_SIZE, M_LOOK, M_PARA, M_PAGE, M_PICTURE, M_SPELL };
enum { I_PUT = 1, I_ACTUAL = 3, I_HALF, I_WIDE, I_SAVE = 7 };
enum { SP_CHECK = 1, SP_NEXT, SP_BRITISH = 4, SP_AMERICAN };
enum { F_NEW = 1, F_OPEN, F_SAVE, F_SAVE_AS, F_TEXT = 6, F_PRINT = 8, F_QUIT = 10 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_CLEAR, E_ALL = 9, E_FIND = 11, E_NEXT, E_DATE = 14, E_QUOTES };
enum { L_PLAIN = 1, L_BOLD, L_ITALIC, L_UNDER, L_STRIKE, L_INK = 7, L_MARK = 16 };
enum { P_STYLE = 1, P_ALIGN = 7, P_SPACING = 12, P_GAP = 15, P_BULLETS = 17, P_NUMBERS, P_MORE = 20, P_LESS, P_NEWPAGE = 23 };
enum { G_A4 = 1, G_LETTER, G_MARGIN = 4, G_NUMBERS = 9 };
enum { W0 = 880, H0 = 690, TOP = 36, FOOT = 20, BAR = 15, FIND = 32, GUTTER = 14 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
enum { T_STYLE = 1, T_FONT, T_SIZE, T_BOLD, T_ITALIC, T_UNDER, T_ALIGN, T_BULLETS = T_ALIGN + 4, T_NUMBERS, T_INK, T_MARK = T_INK + 8 };
enum { B_NEXT = 1, B_REPLACE, B_ALL, B_DONE };
#define RTF FOUR_CC('R', 'T', 'F', ' ')
#define TEXT FOUR_CC('T', 'E', 'X', 'T')

static const int16_t fonts[FF_N] = { 20, 2, 21, 3, 22, 4 };
static const char *const font_names[FF_N] = { "Serif", "Book", "Grotesque", "Sans", "Typewriter", "Mono" };
static const char *const style_names[FS_STYLES] = { "Body", "Title", "Heading", "Subheading", "Quote" };
static const int margins[4] = { 36, 54, 72, 90 };
static const struct tool { int id, x, w; } tools[] = {
    { T_STYLE, 8, 100 }, { T_FONT, 114, 100 }, { T_SIZE, 220, 48 }, { T_BOLD, 280, 24 }, { T_ITALIC, 306, 24 }, { T_UNDER, 332, 24 },
    { T_ALIGN, 370, 24 }, { T_ALIGN + 1, 396, 24 }, { T_ALIGN + 2, 422, 24 }, { T_ALIGN + 3, 448, 24 }, { T_BULLETS, 486, 24 }, { T_NUMBERS, 512, 24 },
    { T_INK, 550, 18 }, { T_INK + 1, 570, 18 }, { T_INK + 2, 590, 18 }, { T_INK + 3, 610, 18 }, { T_INK + 4, 630, 18 }, { T_INK + 5, 650, 18 }, { T_INK + 6, 670, 18 }, { T_INK + 7, 690, 18 },
    { T_MARK, 724, 18 }, { T_MARK + 1, 744, 18 }, { T_MARK + 2, 764, 18 }, { T_MARK + 3, 784, 18 } };
static int anchor, caret;               /* the selection is between them */
static bool spelling = true;             /* doubtful words have a line under them */
static int fresh = -1;                  /* the word that ends here is still being typed */
static int ask_at = -1;                 /* the word to show the menu for, once it can be seen */
static int next_look = -1;              /* what the next thing typed will look like, if that was chosen */
static int scroll, goal = -1;           /* goal: the x that up and down keep to */
static bool caret_on = true, has_spec, changed, curly = true;
static FSSpec spec;
static char *big;                       /* a file; pictures make them large */
static int big_n;
static char find_s[80], with_s[80], note[96];
static struct app_field find_f = { find_s, sizeof find_s, 0 }, with_f = { with_s, sizeof with_s, 0 };
static int finding;                     /* 1: typing what to find, 2: what to put instead, 3: the bar shows, but the words have the keyboard */
static enum { D_NONE, D_TEXT, D_WORDS, D_PARAS, D_BAR, D_SIZE, D_MOVE } dragging;
static int drag_a, drag_b;
static int size_w, size_h;              /* the size being dragged out */
static int drop_at = -1;                /* where a picture being dragged would go */

static int lo(void) { return MIN(anchor, caret); }
static int hi(void) { return MAX(anchor, caret); }
static int foot(void) { return H - FOOT - (finding ? FIND : 0); }       /* where the pages end */
static int page_x(void) { return (W - BAR - fs_page.w) / 2; }
static int page_y(int p) { return TOP + GUTTER + p * (fs_page.h + GUTTER) - scroll; }

/* ---- fonts ---- */
static int face_of(int look) { return (look & FL_BOLD ? bold : 0) | (look & FL_ITALIC ? italic : 0); }
static void use_font(int look)          /* in whatever is being drawn in */
{
    TextFont(fonts[look & FL_FONT]);
    TextSize(fs_sizes[(look & FL_SIZE) >> 3]);
    TextFace((int16_t)face_of(look));
}
static struct { uint8_t known, asc, desc, w[256]; } metric[FF_N][8][4];
static uint8_t *measured(int look, int *asc, int *desc)
{
    int f = look & FL_FONT, s = (look & FL_SIZE) >> 3, b = face_of(look) & 3;
    if (f >= FF_N)
        f = 0;
    if (!metric[f][s][b].known) {
        GrafPtr save;
        FontInfo fi;
        GetPort(&save);
        SetPort(app_canvas.gw);
        use_font((look & ~FL_FONT) | f);
        GetFontInfo(&fi);
        metric[f][s][b].asc = (uint8_t)fi.ascent;
        metric[f][s][b].desc = (uint8_t)(fi.descent + fi.leading);
        for (int c = 0; c < 256; c++) {
            char t = (char)c;
            metric[f][s][b].w[c] = (uint8_t)TextWidth(&t, 0, 1);
        }
        metric[f][s][b].known = 1;
        SetPort(save);
    }
    if (asc)
        *asc = metric[f][s][b].asc, *desc = metric[f][s][b].desc;
    return metric[f][s][b].w;
}
static int width_of(int look, int c) { return measured(look, NULL, NULL)[c & 255]; }
static void height_of(int look, int *asc, int *desc) { measured(look, asc, desc); }

/* ---- small things ---- */
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t t[64];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Untitled"));
}
static void keep_scroll(void) { scroll = MAX(MIN(scroll, GUTTER + fs_pages * (fs_page.h + GUTTER) - (foot() - TOP)), 0); }
static void see(void)                   /* scroll until the caret shows */
{
    const struct fs_line *l = &fs_lines[fs_line_of(caret)];
    int y = page_y(l->page) + l->y;
    if (y < TOP + 10)
        scroll -= TOP + 10 - y;
    else if (y + l->h > foot() - 10)
        scroll += y + l->h - (foot() - 10);
    keep_scroll();
    caret_on = true;
    app_dirty = true;
}
static void done(int at)                /* the document has changed; the caret goes there */
{
    changed = true;
    if (fs_forgot)
        ksnprintf(note, sizeof note, "That change was too large to be undone.");
    fs_layout();
    anchor = caret = MIN(MAX(at, 0), fs.n - 1);
    goal = next_look = -1;
    see();
}
static void go(int to, bool extend)
{
    caret = MIN(MAX(to, 0), fs.n - 1);
    if (!extend)
        anchor = caret;
    next_look = -1;
    note[0] = 0;
    fs_seal();
    see();
}
static int look_now(void)               /* of the selection's start, or of what will be typed */
{
    if (next_look >= 0)
        return next_look;
    int i = anchor != caret ? lo() : caret > 0 && fs.t[caret - 1] != '\n' ? caret - 1 : caret;
    return fs.l[i];
}
static int para_now(void) { return fs.p[fs_end(lo())]; }
static void start_again(void)
{
    anchor = caret = scroll = 0;
    next_look = goal = -1;
    changed = false;
    note[0] = 0;
    fs_layout();
    see();
    set_title();
}

/* ---- putting words in ---- */
static void put_in(int n, int kind)     /* the first n of fs_spare, in place of the selection */
{
    int a = lo(), b = hi();
    for (int i = a; i < b; i++)
        if (fs.t[i] == '\n') {          /* whole paragraphs go in a change of their own */
            static char t[256];
            static uint16_t l[256], p[256];
            if (n <= 256) {
                memcpy(t, fs_spare.t, (size_t)n), memcpy(l, fs_spare.l, (size_t)n * 2), memcpy(p, fs_spare.p, (size_t)n * 2);
                fs_cut(a, b, 0);
                memcpy(fs_spare.t, t, (size_t)n), memcpy(fs_spare.l, l, (size_t)n * 2), memcpy(fs_spare.p, p, (size_t)n * 2);
            }
            break;
        }
    b = MIN(b, fs_end(a));
    if (fs_put(a, MAX(b - a, 0), &fs_spare, n, b > a ? 0 : kind)) {
        done(a + n);
    } else {
        fs_layout();
        go(MIN(a, fs.n - 1), false);
        ksnprintf(note, sizeof note, "The document is full: it holds %d characters.", FS_MAX);
        SysBeep(5);
    }
}
static void type(int ch)
{
    int look = look_now(), at = lo();
    if (curly && (ch == '\'' || ch == '"')) {
        int was = at ? (uint8_t)fs.t[at - 1] : '\n';
        bool opens = was == ' ' || was == '\n' || was == '\t' || was == '(' || was == '[' || was == 0xd1 || was == 0xd0 || was == 0xd2 || was == 0xd4;
        ch = ch == '"' ? (opens ? 0xd2 : 0xd3) : opens ? 0xd4 : 0xd5;
    }
    fs_spare.t[0] = (char)ch;
    fs_spare.l[0] = (uint16_t)look;
    fs_spare.p[0] = 0;
    put_in(1, 1);
    fresh = caret;
}
static void new_line(void)
{
    int a = lo(), e = fs_end(a), p = fs.p[e], style = (p & FP_STYLE) >> 10, look = look_now();
    if ((p & FP_LIST) && anchor == caret && e == fs_start(a)) {         /* Return on an empty item ends the list */
        fs_paras(a, a, FP_LIST, 0, 0, -1);
        done(a);
        return;
    }
    if (anchor == caret && a == e) {    /* at a paragraph's end; after a heading come ordinary words */
        bool body = style == FS_TITLE || style == FS_HEADING || style == FS_SUBHEADING;
        fs_spare.t[0] = fs_spare.t[1] = '\n';
        fs_spare.l[0] = fs.l[e];
        fs_spare.p[0] = (uint16_t)p;
        fs_spare.l[1] = body ? fs_style_look[FS_BODY] : (uint16_t)look;
        fs_spare.p[1] = body ? fs_style_para[FS_BODY] : (uint16_t)(p & ~FP_NEWPAGE);
        if (fs_put(e, 1, &fs_spare, 2, 0)) {
            done(e + 1);
            return;
        }
    }
    fs_spare.t[0] = '\n';
    fs_spare.l[0] = (uint16_t)look;
    fs_spare.p[0] = (uint16_t)p;
    put_in(1, 0);
    if (p & FP_NEWPAGE) {
        int at = caret;
        fs_paras(at, at, FP_NEWPAGE, 0, 0, -1);
        done(at);
    }
}
static void rub(bool forward, bool word)
{
    int a = lo(), b = hi();
    if (a == b && !forward && a == fs_start(a) && (para_now() & (FP_LIST | FP_INDENT))) {
        fs_paras(a, a, para_now() & FP_LIST ? FP_LIST : 0, 0, para_now() & FP_LIST ? 0 : -1, -1);       /* a list or an indent goes first */
        done(a);
        return;
    }
    if (a == b) {
        if (forward)
            b = MIN(b + 1, fs.n - 1);
        else
            a = MAX(a - 1, 0);
        while (word && (forward ? b < fs.n - 1 && fs_letter(fs.t[b]) : a > 0 && fs_letter(fs.t[a - 1])))
            forward ? b++ : a--;
    }
    if (a < b && fs_cut(a, b, anchor == caret && !forward ? 2 : 0))
        done(a);
}

static void ink(uint32_t c);
static int first_line(int page);
#include "apps/foolscap/shotview.h"

/* ---- the clipboard ---- */
static void put_scrap(OSType type, int n)
{
    Ptr p = n > 0 ? NewPtr(n) : 0;
    if (p) {
        memcpy(Gn(p, (uint32_t)n), big, (size_t)n);
        PutScrap(n, type, p);
        DisposePtr(p);
    }
}
static void copy(void)
{
    if (anchor == caret)
        return;
    ZeroScrap();
    put_scrap(RTF, fs_write_rtf(big, big_n, lo(), hi(), false));
    if (the_shot() >= 0) {
        shot_scrap(the_shot());         /* for Paintbox and the like */
        return;
    }
    int n = 0;
    for (int i = lo(); i < hi(); i++)
        if (fs.t[i] != FS_PIC)
            big[n++] = fs.t[i];
    put_scrap(TEXT, n);
}
static void paste(void)
{
    uint32_t off;
    Handle t = NewHandle(0);
    int n = t ? (int)GetScrap(t, RTF, &off) : 0;
    int a = lo(), b = hi(), p = para_now(), look = look_now(), w = fs_page.w, h = fs_page.h, m = fs_page.margin;
    bool num = fs_page.numbers, ok = false;
    if (a < b && fs_cut(a, b, 0))
        done(a);
    if (n > 0) {
        ok = fs_read_rtf(Gn(deref(t), (uint32_t)n), n) > 0 && fs_spare.n;
        fs_page.w = w, fs_page.h = h, fs_page.margin = m, fs_page.numbers = num;
    }
    if (!ok && t && GetScrap(t, FOUR_CC('P', 'I', 'C', 'T'), &off) > 10) {
        int f = shot_from_pict(t);
        DisposeHandle(t);
        if (f < 0 || !put_shot(f))
            SysBeep(5);
        return;
    }
    if (!ok && t && (n = (int)GetScrap(t, TEXT, &off)) > 0) {
        const char *s = Gn(deref(t), (uint32_t)n);
        n = MIN(n, FS_MAX - 1);
        for (int i = 0; i < n; i++) {
            fs_spare.t[i] = s[i] == '\r' ? '\n' : (uint8_t)s[i] < 32 && s[i] != '\t' && s[i] != '\n' ? ' ' : s[i];
            fs_spare.l[i] = (uint16_t)look, fs_spare.p[i] = (uint16_t)p;
        }
        fs_spare.n = n;
        ok = true;
    }
    if (t)
        DisposeHandle(t);
    if (!ok) {
        SysBeep(5);
        return;
    }
    n = fs_spare.n;
    for (int i = 0; a > fs_start(a) && i < n; i++)
        if (fs_spare.t[i] == '\n') {    /* a paragraph already begun keeps its own kind */
            fs_spare.p[i] = fs.p[fs_end(a)];
            break;
        }
    if (fs_put(a, 0, &fs_spare, n, 0))
        done(a + n);
    else
        say("There is not enough room left in the document for all of that.");
}

/* ---- looks and paragraphs ---- */
static void set_look(int mask, int look)
{
    if (anchor == caret) {
        next_look = (look_now() & ~mask) | look;
        app_dirty = true;
        return;
    }
    int a = anchor, c = caret;
    fs_look(lo(), hi(), mask, look);
    done(c);
    anchor = a, caret = c;
}
static void toggle(int bit) { set_look(bit, look_now() & bit ? 0 : bit); }
static void set_para(int mask, int p, int more, int look)
{
    int a = anchor, c = caret;
    fs_paras(lo(), hi(), mask, p, more, look);
    done(c);
    anchor = a, caret = c;
}
static void para_command(int item)
{
    int p = para_now();
    if (item >= P_STYLE && item < P_STYLE + FS_STYLES) {
        int s = item - P_STYLE;
        set_para(FP_STYLE | FP_ALIGN | FP_INDENT | FP_GAP | FP_LIST, fs_style_para[s], 0, fs_style_look[s]);
    } else if (item >= P_ALIGN && item < P_ALIGN + 4) {
        set_para(FP_ALIGN, item - P_ALIGN, 0, -1);
    } else if (item >= P_SPACING && item < P_SPACING + 3) {
        set_para(FP_SPACING, (item - P_SPACING) << 2, 0, -1);
    } else if (item == P_GAP) {
        set_para(FP_GAP, p & FP_GAP ? 0 : FP_GAP, 0, -1);
    } else if (item == P_BULLETS || item == P_NUMBERS) {
        int l = item == P_BULLETS ? FP_BULLETS : FP_NUMBERS;
        set_para(FP_LIST, (p & FP_LIST) == l ? 0 : l, 0, -1);
    } else if (item == P_MORE || item == P_LESS) {
        set_para(0, 0, item == P_MORE ? 1 : -1, -1);
    } else if (item == P_NEWPAGE) {
        int a = fs_start(lo());
        fs_paras(a, a, FP_NEWPAGE, p & FP_NEWPAGE ? 0 : FP_NEWPAGE, 0, -1);
        done(caret);
    }
}

/* ---- files ---- */
static bool ends_with(const uint8_t *name, const char *end)
{
    int n = name[0], k = (int)strlen(end);
    for (int i = 0; i < k; i++)
        if (n < k || (name[n - k + 1 + i] | 32) != end[i])
            return false;
    return true;
}
static void name_with(char *t, int cap, const char *ext)        /* the document's name with another ending */
{
    int k = has_spec ? MIN((int)spec.name[0], 27) : 0;
    memcpy(t, spec.name + 1, (size_t)k);
    for (int i = k - 1; i > 0 && i > k - 6; i--)
        if (t[i] == '.')
            k = i;
    ksnprintf(t + k, (size_t)(cap - k), "%s%s", k ? "" : "Untitled", ext);
}
static bool save(bool ask)
{
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        char t[80];
        name_with(t, sizeof t, ".rtf");
        StandardPutFile(nf_pstr(q, "Save this document as:"), nf_pstr(name, t), &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    int n = fs_write_rtf(big, big_n, 0, fs.n, true);
    OSErr e = n < 0 ? memFullErr : app_write(&spec, big, n, app->creator, RTF);
    if (e) {
        say(e == dskFulErr ? "The disk is full: the document was not saved." : "The document could not be saved there.");
        return false;
    }
    changed = false;
    set_title();
    return true;
}
static bool may_leave(void)
{
    if (!changed)
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return !(changed = false);
    default: return false;
    }
}
static void open_file(const FSSpec *f)
{
    int16_t ref;
    int32_t n = big_n;
    if (FSpOpenDF(f, fsRdPerm, &ref)) {
        say("That file could not be opened.");
        return;
    }
    OSErr e = FSRead(ref, &n, big);
    FSClose(ref);
    if (e && e != eofErr) {
        say("That file could not be read.");
        return;
    }
    int w = fs_page.w, h = fs_page.h, m = fs_page.margin, pw, ph;
    bool num = fs_page.numbers, jpeg;
    if (fs_is_art((uint8_t *)big, n, &pw, &ph, &jpeg)) {
        put_file(f);                    /* a picture goes into the document that is open */
        return;
    }
    if (n > 5 && !memcmp(big, "{\\rtf", 5))
        fs_new();                       /* the old document's pictures make room for the new one's */
    fs_page.w = 595, fs_page.h = 842, fs_page.margin = 72;
    int r = fs_read_rtf(big, n);
    if (!r) {
        bool words = n < 4 || memcmp(big, "PK\3\4", 4);
        for (int i = 0; i < MIN(n, 4000); i++)
            words &= big[i] != 0;
        if (!words) {
            fs_page.w = w, fs_page.h = h, fs_page.margin = m, fs_page.numbers = num;
            say("Foolscap reads rich text (.rtf) and plain text. Another word processor can save its documents as rich text.");
            return;
        }
        r = fs_read_text(big, n, fs_style_look[FS_BODY], 0) ? 1 : 2;
        fs_page.numbers = false;
    }
    fs_whole();
    has_spec = ends_with(f->name, ".rtf") || !memcmp(big, "{\\rtf", 5);  /* other kinds are saved under a new name */
    spec = *f;
    bool named = has_spec;
    has_spec = true;
    start_again();
    has_spec = named;
    if (r == 2 || n == big_n)
        say("This document is longer than Foolscap can hold. Only the first part of it is here.");
}
static void open_spec(const FSSpec *f)
{
    if (may_leave())
        open_file(f);
}
static void save_text(void)
{
    StandardFileReply r;
    uint8_t q[40], name[64];
    char t[80];
    name_with(t, sizeof t, ".txt");
    StandardPutFile(nf_pstr(q, "Save the words alone as:"), nf_pstr(name, t), &r);
    if (r.sfGood && app_write(&r.sfFile, big, fs_write_text(big, big_n, 0, fs.n), app->creator, TEXT))
        say("The file could not be saved there.");
}

/* ---- drawing ---- */
static void ink(uint32_t c)
{
    RGBColor rgb = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&rgb);
}
static void block(int x, int y, int x1, int y1, uint32_t c)
{
    Rect r = { (int16_t)y, (int16_t)x, (int16_t)y1, (int16_t)x1 };
    ink(c);
    PaintRect(&r);
}
/* ---- spelling ---- */
/* The word at or just before `at`: where it begins and ends. False: none, or part of an address. */
static bool word_at(int at, int *a, int *b)
{
    int i = at, j = at;
    while (i > 0 && fs_letter(fs.t[i - 1]))
        i--;
    while (j < fs.n - 1 && fs_letter(fs.t[j]))
        j++;
    *a = i, *b = j;
    int before = i ? fs.t[i - 1] & 255 : ' ', after = fs.t[j] & 255;
    return j > i && j - i < 200 && before != '@' && before != '/' && before != '_' && before != '.' && before != '\\' && after != '@' && after != '_' && after != '/' &&
           !((after == '.' || after == ':') && j + 1 < fs.n && fs_letter(fs.t[j + 1]));
}
static bool doubtful(int at, int *a, int *b)
{
    return word_at(at, a, b) && !NFSpellGood(fs.t + *a, (int16_t)(*b - *a));
}
static void paint_doubts(int k, int ox, int base)       /* under line k */
{
    int to = fs_to(k), a, b;
    for (int i = fs_lines[k].from; i < to; i = b) {
        if (!fs_letter(fs.t[i])) {
            b = i + 1;
            continue;
        }
        if (doubtful(i, &a, &b) && !(b == fresh && caret == fresh && anchor == caret))
            sp_wave(ox + fs_along(k, MAX(a, fs_lines[k].from), 0), ox + fs_along(k, MIN(b, to), 0), base + 2, TOP, foot());
        b = MAX(b, i + 1);
    }
}

/* Line k with the page's corner at ox, oy: on the screen, or for a printed page. */
static void paint_line(int k, int ox, int oy, bool screen)
{
    const struct fs_line *l = &fs_lines[k];
    int to = fs_to(k), y = oy + l->y, base = y + l->asc, a = lo(), b = hi(), seen = to, p = fs.p[fs_end(l->from)];
    ox += fs_page.margin;
    while (seen > l->from && (fs.t[seen - 1] == ' ' || fs.t[seen - 1] == '\n'))
        seen--;
    for (int i = l->from, j; i < seen; i = j) {
        for (j = i + 1; j < seen && fs.l[j] == fs.l[i]; j++)
            ;
        if (fs.l[i] & FL_MARK)
            block(ox + fs_along(k, i, 0), y, ox + fs_along(k, j, 0), y + l->h, fs_marks[fs.l[i] >> 13 & 3]);
    }
    if (screen && a < b && a < to && b > l->from) {
        int x0 = fs_along(k, MAX(a, l->from), 0), x1 = b >= to ? fs_along(k, to - 1, 0) + (fs.t[to - 1] == '\n' ? 6 : 0) : fs_along(k, b, 0);
        block(ox + x0, y, ox + MAX(x1, x0 + 2), y + l->h, 0xb4cafa);
    }
    if (l->from == 0 || fs.t[l->from - 1] == '\n') {
        char t[12] = "\xa5";
        if ((p & FP_LIST) == FP_NUMBERS)
            ksnprintf(t, sizeof t, "%d.", l->num);
        if (p & FP_LIST) {
            use_font(fs.l[l->from] & (FL_FONT | FL_SIZE));
            ink(fs_inks[(fs.l[l->from] & FL_COLOUR) >> 10]);
            MoveTo((int16_t)(ox + fs_left(p) - 6 - TextWidth(t, 0, (int16_t)strlen(t))), (int16_t)base);
            DrawText(t, 0, (int16_t)strlen(t));
        }
    }
    for (int i = l->from, j; i < seen; i = j) {
        if (fs.t[i] == FS_PIC) {
            paint_shot(i, k, ox + fs_along(k, i, 0), base, screen);
            j = i + 1;
            continue;
        }
        for (j = i + 1; j < seen && fs.l[j] == fs.l[i] && fs.t[j] != FS_PIC; j++)
            ;
        int look = fs.l[i], x0 = ox + fs_along(k, i, 0), x1 = ox + fs_along(k, j, 0), size = fs_sizes[(look & FL_SIZE) >> 3], thick = size >= 24 ? 2 : 1;
        uint32_t c = fs_inks[(look & FL_COLOUR) >> 10];
        if (look & FL_UNDER)
            block(x0, base + 1 + thick / 2, x1, base + 1 + thick / 2 + thick, c);
        use_font(look);
        ink(c);
        for (int q = i, r; q < j; q = r) {              /* word by word: each goes where the page has it, however wide the printer's letters are */
            r = q + 1;
            if (fs.t[q] == ' ' || fs.t[q] == '\t')
                continue;
            while (r < j && fs.t[r] != ' ' && fs.t[r] != '\t')
                r++;
            MoveTo((int16_t)(ox + fs_along(k, q, 0)), (int16_t)base);
            DrawText(fs.t + q, 0, (int16_t)(r - q));
        }
        if (look & FL_STRIKE)
            block(x0, base - size / 3, x1, base - size / 3 + thick, c);
    }
    if (screen && spelling)
        paint_doubts(k, ox, base);
}
static int first_line(int page)
{
    int a = 0, b = fs_nlines;
    while (a < b) {
        int m = (a + b) / 2;
        if (fs_lines[m].page < page)
            a = m + 1;
        else
            b = m;
    }
    return a;
}
static void paint_page(int page, int ox, int oy, int y0, int y1, bool screen)
{
    for (int k = first_line(page); k < fs_nlines && fs_lines[k].page == page; k++)
        if (oy + fs_lines[k].y + fs_lines[k].h > y0 && oy + fs_lines[k].y < y1)
            paint_line(k, ox, oy, screen);
    if (fs_page.numbers) {
        char t[12];
        ksnprintf(t, sizeof t, "%d", page + 1);
        use_font(FS_LOOK(FF_SERIF, 1));
        ink(0);
        MoveTo((int16_t)(ox + (fs_page.w - TextWidth(t, 0, (int16_t)strlen(t))) / 2), (int16_t)(oy + fs_page.h - fs_page.margin / 2));
        DrawText(t, 0, (int16_t)strlen(t));
    }
}
static void print(void)
{
    uint8_t title[64], file[64], t[256];
    char s[200], n[80];
    name_with(n, sizeof n, "");
    OSErr e = NFPrintOpen((int16_t)fs_page.w, (int16_t)fs_page.h);
    if (e) {
        say(e == fBsyErr ? "Another program is printing. Try again when it has finished." : "There is not enough memory to print.");
        return;
    }
    NFSetBusy(true);
    SetPort(app_canvas.gw);
    Rect all = { 0, 0, (int16_t)fs_page.h, (int16_t)fs_page.w };
    ClipRect(&all);
    for (int p = 0; p < fs_pages && !e; p++) {
        PicHandle pic = OpenPicture(&all);
        if (!pic) {
            e = memFullErr;
            break;
        }
        paint_page(p, 0, 0, -10000, 10000, false);
        ClosePicture();
        e = NFPrintPage(pic);
        KillPicture(pic);
    }
    e = e ? (NFPrintClose(NULL, NULL), e) : NFPrintClose(nf_pstr(title, n), file);
    NFSetBusy(false);
    app_dirty = true;
    if (e) {
        say(e == memFullErr ? "There is not enough memory to print all of it." : "The disk could not be written: nothing was printed.");
        return;
    }
    NFPrinter(n);
    if (n[0])                           /* Press Room asks how, and says how it went */
        return;
    memcpy(n, file + 1, file[0]);
    n[file[0]] = 0;
    ksnprintf(s, sizeof s, "Printed %d page%s to \xd2%s\xd3, a PDF file in the Printouts folder.", fs_pages, fs_pages == 1 ? "" : "s", n);
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}

static void thumb(int *at, int *len, int *track)
{
    int all = MAX(GUTTER + fs_pages * (fs_page.h + GUTTER), 1), seen = foot() - TOP;
    *track = seen;
    *len = MIN(MAX(seen * seen / all, 30), seen);
    *at = all > seen ? (int)((int64_t)(*track - *len) * scroll / (all - seen)) : 0;
}
static void draw_tools(void)
{
    int look = look_now(), p = para_now();
    cv_box(0, 0, W, TOP, 0, 0xf2f2f6, 0xd8d8e0);
    cv_rect(0, TOP - 1, W, 1, 0x8c8c98);
    for (unsigned i = 0; i < ARRAY_SIZE(tools); i++) {
        const struct tool *t = &tools[i];
        int x = t->x, w = t->w, id = t->id, y = 7;
        if (id >= T_INK) {
            bool on = id >= T_MARK ? (look >> 13 & 3) == id - T_MARK : (look & FL_COLOUR) >> 10 == id - T_INK;
            cv_rect(x, y + 2, 18, 18, on ? 0x202028 : 0x8c8c98);
            cv_rect(x + 1 + on, y + 3 + on, 16 - 2 * on, 16 - 2 * on, id >= T_MARK ? fs_marks[id - T_MARK] : fs_inks[id - T_INK]);
            if (id == T_MARK)
                cv_stroke(x + 3, y + 16, x + 14, y + 5, 20, 0xc02020);
            continue;
        }
        bool on = id == T_BOLD ? look & FL_BOLD : id == T_ITALIC ? look & FL_ITALIC : id == T_UNDER ? look & FL_UNDER :
                  id >= T_ALIGN && id < T_ALIGN + 4 ? (p & FP_ALIGN) == id - T_ALIGN : id == T_BULLETS ? (p & FP_LIST) == FP_BULLETS : id == T_NUMBERS ? (p & FP_LIST) == FP_NUMBERS : false;
        cv_box(x, y, w, 22, 5, 0x3a3a44, 0x24242c);
        cv_box(x + 1, y + 1, w - 2, 20, 4, on ? 0x8a8ab4 : 0xffffff, on ? 0xb4b4dc : 0xb8b8c2);
        cv_box(x + 2, y + 2, w - 4, 18, 3, on ? 0xa4a4d0 : 0xf0f0f4, on ? 0xb0b0dc : 0xd4d4dc);
        if (id <= T_SIZE) {             /* a pop-up menu */
            char s[24];
            ksnprintf(s, sizeof s, "%s", id == T_STYLE ? style_names[MIN((p & FP_STYLE) >> 10, FS_STYLES - 1)] : font_names[MIN(look & FL_FONT, FF_N - 1)]);
            if (id == T_SIZE)
                ksnprintf(s, sizeof s, "%d", fs_sizes[(look & FL_SIZE) >> 3]);
            cv_font(kFontSans, 12, 0);
            cv_text(x + 8, y + 15, s, 0x1c1c24);
            cv_begin();
            cv_pt((x + w - 15) * 16, (y + 9) * 16), cv_pt((x + w - 7) * 16, (y + 9) * 16), cv_pt((x + w - 11) * 16, (y + 14) * 16);
            cv_close();
            cv_fill(0x30303c, 0x30303c);
        } else if (id <= T_UNDER) {
            cv_font(id == T_BOLD ? kFontSans : 20, 14, id == T_BOLD ? bold : id == T_ITALIC ? italic : 0);
            cv_centre(x + 12, y + 16, id == T_BOLD ? "B" : id == T_ITALIC ? "I" : "U", 0x1c1c24);
            if (id == T_UNDER)
                cv_rect(x + 7, y + 17, 10, 1, 0x1c1c24);
        } else {
            for (int r = 0; r < 4; r++) {
                int rw = r & 1 ? 9 : 14, al = id - T_ALIGN;
                if (id >= T_BULLETS) {
                    if (r == 3)
                        break;
                    if (id == T_BULLETS) {
                        cv_disc(x + 7, y + 7 + r * 4, 1, 0x1c1c24, 0x1c1c24);
                    } else {
                        cv_rect(x + 6, y + 5 + r * 4, 1, 3, 0x1c1c24);
                        cv_rect(x + 8, y + 7 + r * 4, 1, 1, 0x1c1c24);
                    }
                    cv_rect(x + 11, y + 6 + r * 4, 8, 1, 0x1c1c24);
                } else {
                    rw = al == 3 ? 14 : rw;
                    cv_rect(x + 5 + (al == 1 ? (14 - rw) / 2 : al == 2 ? 14 - rw : 0), y + 5 + r * 3, rw, 1, 0x1c1c24);
                }
            }
        }
    }
}
static void draw(void)
{
    char t[200];
    int bottom = foot(), at, len, track;
    Rect whole = { 0, 0, H, W }, view = { TOP, 0, (int16_t)bottom, W - BAR };
    SetPort(cv->gw);
    ClipRect(&whole);
    cv_rect(0, TOP, W, bottom - TOP, 0x9a9cae);
    for (int p = 0; p < fs_pages; p++) {
        int x = page_x(), y = page_y(p), y0 = MAX(y, TOP), y1 = MIN(y + fs_page.h, bottom);
        if (y1 <= TOP - 4 || y0 >= bottom)
            continue;
        cv_rect(x + 3, MAX(y + 3, TOP), fs_page.w, MIN(y + fs_page.h + 3, bottom) - MAX(y + 3, TOP), 0x7a7c90);
        if (y1 <= y0)
            continue;
        cv_rect(x - 1, MAX(y - 1, TOP), fs_page.w + 2, MIN(y1 + 1, bottom) - MAX(y - 1, TOP), 0x565868);
        cv_rect(x, y0, fs_page.w, y1 - y0, 0xffffff);
        ClipRect(&view);
        paint_page(p, x, y, TOP, bottom, true);
        ClipRect(&whole);
    }
    if (dragging == D_MOVE && drop_at >= 0) {
        const struct fs_line *l = &fs_lines[fs_line_of(drop_at)];
        int y0 = MAX(page_y(l->page) + l->y, TOP), y1 = MIN(page_y(l->page) + l->y + l->h, bottom);
        if (y1 > y0)
            cv_rect(page_x() + fs_page.margin + fs_x(drop_at), y0, 2, y1 - y0, 0x3a4ec0);
    }
    if (anchor == caret && caret_on && (finding == 0 || finding == 3)) {
        const struct fs_line *l = &fs_lines[fs_line_of(caret)];
        int a, d, y = page_y(l->page) + l->y + l->asc;
        height_of(look_now(), &a, &d);
        int y0 = MAX(y - a, TOP), y1 = MIN(y + d, bottom);
        if (y1 > y0)
            cv_rect(page_x() + fs_page.margin + fs_x(caret), y0, 1, y1 - y0, 0x101018);
    }
    draw_tools();
    thumb(&at, &len, &track);
    cv_rect(W - BAR, TOP, BAR, track, 0xc6c6d0);
    cv_box(W - BAR + 2, TOP + at, BAR - 4, len, 5, 0xa9b4e8, 0x7482cc);
    if (finding) {
        cv_box(0, bottom, W, FIND, 0, 0xececf2, 0xd2d2dc);
        cv_rect(0, bottom, W, 1, 0x8c8c98);
        cv_font(kFontSans, 12, 0);
        cv_text(10, bottom + 20, "Find", 0x24242e);
        app_field_draw(&find_f, 42, bottom + 5, 200, 22, finding == 1);
        cv_text(252, bottom + 20, "Replace with", 0x24242e);
        app_field_draw(&with_f, 332, bottom + 5, 200, 22, finding == 2);
        app_draw_buttons();
    }
    cv_box(0, H - FOOT, W, FOOT, 0, 0xececf2, 0xd2d2dc);
    cv_rect(0, H - FOOT, W, 1, 0x9c9caa);
    cv_font(kFontSans, 10, 0);
    int words = anchor == caret ? fs_words(0, fs.n) : fs_words(lo(), hi());
    ksnprintf(t, sizeof t, "Page %d of %d     %d word%s%s", fs_lines[fs_line_of(caret)].page + 1, fs_pages, words, words == 1 ? "" : "s", anchor == caret ? "" : " selected");
    if (the_shot() >= 0)
        ksnprintf(t, sizeof t, "Page %d of %d     A picture", fs_lines[fs_line_of(caret)].page + 1, fs_pages);
    cv_text(10, H - 6, t, 0x3a3a46);
    if (note[0])
        cv_text(W - 14 - cv_width(note), H - 6, note, 0x3a3a46);
}

/* ---- finding ---- */
static void show_find(bool on)
{
    finding = on ? 1 : 0;
    find_f.caret = (int)strlen(find_s);
    for (int i = 0; i < app_nbuttons; i++)
        app_buttons[i].y = on ? foot() + 6 : -100;
    see();
}
static bool find_next(void)
{
    if (!find_s[0])
        return false;
    int at = fs_find(find_s, hi());
    if (at < 0) {
        ksnprintf(note, sizeof note, "That is nowhere in the document.");
        app_dirty = true;
        SysBeep(5);
        return false;
    }
    bool round = at < hi();
    go(at, false);
    caret = at + (int)strlen(find_s);
    see();
    if (round)
        ksnprintf(note, sizeof note, "On from the beginning again.");
    return true;
}
static void button(int id)
{
    int n = (int)strlen(with_s);
    if (id == B_DONE) {
        show_find(false);
    } else if (id == B_NEXT) {
        find_next();
    } else if (id == B_REPLACE) {
        if (hi() - lo() == (int)strlen(find_s) && hi() > lo() && fs_here(find_s, hi() - lo(), lo())) {
            int a = lo(), look = fs.l[a];
            for (int i = 0; i < n; i++)
                fs_spare.t[i] = with_s[i], fs_spare.l[i] = (uint16_t)look, fs_spare.p[i] = 0;
            put_in(n, 0);
        }
        find_next();
    } else if (id == B_ALL) {
        int k = fs_replace_all(find_s, with_s);
        if (k > 0)
            done(MIN(caret, fs.n - 1));
        ksnprintf(note, sizeof note, k < 0 ? "There is no room to replace them all." : k == 1 ? "1 replaced." : "%d replaced.", k);
        app_dirty = true;
    }
}

/* ---- putting spelling right ---- */
static void correct(int at, bool ask, bool by_key)   /* the menu for the word there */
{
    int a, b, look;
    char t[42];
    if (!doubtful(at, &a, &b))
        return;
    anchor = a, caret = b;
    see();
    if (ask) {                          /* first it must be on the screen */
        ask_at = a;
        return;
    }
    const struct fs_line *l = &fs_lines[fs_line_of(a)];
    int y = page_y(l->page) + l->y + l->h + 2, x = page_x() + fs_page.margin + fs_x(a);
    if (sp_menu(fs.t + a, b - a, x, y, by_key, t) == SP_CHANGE) {
        int n = (int)strlen(t);
        look = fs.l[a];
        for (int i = 0; i < n; i++)
            fs_spare.t[i] = t[i], fs_spare.l[i] = (uint16_t)look, fs_spare.p[i] = 0;
        put_in(n, 0);
    }
}
static void next_doubt(void)
{
    int a, b, from = MIN(hi(), fs.n - 1);
    if (anchor != caret && doubtful(lo(), &a, &b) && a == lo() && b == hi()) {
        int p = b;                      /* that one was passed over */
        from = MIN(p + 1, fs.n - 1);
    } else {
        from = lo();
    }
    for (int round = 0; round < 2; round++, from = 0)
        for (int i = from; i < fs.n - 1; i = MAX(b, i + 1)) {
            if (!fs_letter(fs.t[i])) {
                b = i + 1;
                continue;
            }
            if (doubtful(i, &a, &b)) {
                correct(a, true, true);
                return;
            }
        }
    ksnprintf(note, sizeof note, "No doubtful words.");
    app_dirty = true;
}

/* ---- doing things ---- */
static void put_date(void)
{
    static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    int y, m, d, look = look_now();
    char t[32];
    ag_date((int32_t)(NFClockNow() / 86400), &y, &m, &d);
    ksnprintf(t, sizeof t, "%d %s %d", d, months[(m - 1) % 12], y);
    int n = (int)strlen(t);
    for (int i = 0; i < n; i++)
        fs_spare.t[i] = t[i], fs_spare.l[i] = (uint16_t)look, fs_spare.p[i] = 0;
    put_in(n, 0);
}
static void command(int menu, int item)
{
    StandardFileReply r;
    int a, b;
    note[0] = 0;
    app_dirty = true;
    switch (menu) {
    case M_FILE:
        if (item == F_NEW && may_leave()) {
            fs_new();
            has_spec = false;
            start_again();
        } else if (item == F_OPEN && may_leave()) {
            StandardGetFile(NULL, -1, NULL, &r);
            if (r.sfGood)
                open_file(&r.sfFile);
        } else if (item == F_SAVE || item == F_SAVE_AS) {
            save(item == F_SAVE_AS);
        } else if (item == F_TEXT) {
            save_text();
        } else if (item == F_PRINT) {
            print();
        } else if (item == F_QUIT) {
            app_quit = true;
        }
        break;
    case M_EDIT:
        if (item == E_UNDO || item == E_REDO) {
            if (fs_undo(item == E_UNDO ? -1 : 1, &a, &b)) {
                done(b);
                anchor = a;
            }
        } else if (item == E_CUT || item == E_COPY) {
            copy();
            if (item == E_CUT && anchor != caret)
                rub(true, false);
        } else if (item == E_PASTE) {
            paste();
        } else if (item == E_CLEAR) {
            if (anchor != caret)
                rub(true, false);
        } else if (item == E_ALL) {
            go(0, false);
            caret = fs.n - 1;
        } else if (item == E_FIND) {
            show_find(true);
        } else if (item == E_NEXT) {
            find_next();
        } else if (item == E_DATE) {
            put_date();
        } else if (item == E_QUOTES) {
            curly = !curly;
        }
        break;
    case M_FONT: set_look(FL_FONT, item - 1); break;
    case M_SIZE: set_look(FL_SIZE, (item - 1) << 3); break;
    case M_LOOK:
        if (item == L_PLAIN)
            set_look(FL_BOLD | FL_ITALIC | FL_UNDER | FL_STRIKE, 0);
        else if (item <= L_STRIKE)
            toggle(item == L_BOLD ? FL_BOLD : item == L_ITALIC ? FL_ITALIC : item == L_UNDER ? FL_UNDER : FL_STRIKE);
        else if (item >= L_INK && item < L_INK + 8)
            set_look(FL_COLOUR, (item - L_INK) << 10);
        else if (item >= L_MARK)
            set_look(FL_MARK, (item - L_MARK) << 13);
        break;
    case M_PARA: para_command(item); break;
    case M_PICTURE: shot_command(item); break;
    case M_SPELL:
        if (item == SP_CHECK)
            spelling = !spelling;
        else if (item == SP_NEXT)
            next_doubt();
        else if (item >= SP_BRITISH)
            NFSpellEnglish(item == SP_BRITISH ? nfBritish : nfAmerican);
        break;
    case M_PAGE:
        if (item == G_A4)
            fs_page.w = 595, fs_page.h = 842;
        else if (item == G_LETTER)
            fs_page.w = 612, fs_page.h = 792;
        else if (item >= G_MARGIN && item < G_MARGIN + 4)
            fs_page.margin = margins[item - G_MARGIN];
        else
            fs_page.numbers = !fs_page.numbers;
        a = anchor, b = caret;
        done(b);
        anchor = a;
        break;
    }
}
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), l = GetMenuHandle(M_LOOK), p = GetMenuHandle(M_PARA), g = GetMenuHandle(M_PAGE);
    int look = look_now(), par = para_now();
    (fs_can(-1) ? EnableItem : DisableItem)(e, E_UNDO);
    (fs_can(1) ? EnableItem : DisableItem)(e, E_REDO);
    (anchor != caret ? EnableItem : DisableItem)(e, E_CUT);
    (anchor != caret ? EnableItem : DisableItem)(e, E_COPY);
    (anchor != caret ? EnableItem : DisableItem)(e, E_CLEAR);
    CheckItem(e, E_QUOTES, curly);
    for (int i = 0; i < FF_N; i++)
        CheckItem(GetMenuHandle(M_FONT), (int16_t)(i + 1), i == (look & FL_FONT));
    for (int i = 0; i < 8; i++) {
        CheckItem(GetMenuHandle(M_SIZE), (int16_t)(i + 1), i == (look & FL_SIZE) >> 3);
        CheckItem(l, (int16_t)(L_INK + i), i == (look & FL_COLOUR) >> 10);
    }
    CheckItem(l, L_PLAIN, !(look & (FL_BOLD | FL_ITALIC | FL_UNDER | FL_STRIKE)));
    CheckItem(l, L_BOLD, (look & FL_BOLD) != 0);
    CheckItem(l, L_ITALIC, (look & FL_ITALIC) != 0);
    CheckItem(l, L_UNDER, (look & FL_UNDER) != 0);
    CheckItem(l, L_STRIKE, (look & FL_STRIKE) != 0);
    for (int i = 0; i < 4; i++) {
        CheckItem(l, (int16_t)(L_MARK + i), i == (look >> 13 & 3));
        CheckItem(p, (int16_t)(P_ALIGN + i), i == (par & FP_ALIGN));
        CheckItem(g, (int16_t)(G_MARGIN + i), fs_page.margin == margins[i]);
    }
    for (int i = 0; i < FS_STYLES; i++)
        CheckItem(p, (int16_t)(P_STYLE + i), i == (par & FP_STYLE) >> 10);
    for (int i = 0; i < 3; i++)
        CheckItem(p, (int16_t)(P_SPACING + i), i == (par & FP_SPACING) >> 2);
    CheckItem(p, P_GAP, (par & FP_GAP) != 0);
    CheckItem(p, P_BULLETS, (par & FP_LIST) == FP_BULLETS);
    CheckItem(p, P_NUMBERS, (par & FP_LIST) == FP_NUMBERS);
    CheckItem(p, P_NEWPAGE, (par & FP_NEWPAGE) != 0);
    CheckItem(g, G_A4, fs_page.w == 595);
    CheckItem(g, G_LETTER, fs_page.w != 595);
    CheckItem(g, G_NUMBERS, fs_page.numbers);
    for (int i = I_ACTUAL; i <= I_SAVE; i++)
        if (i != I_SAVE - 1)
            (the_shot() >= 0 ? EnableItem : DisableItem)(GetMenuHandle(M_PICTURE), (int16_t)i);
    MenuHandle s = GetMenuHandle(M_SPELL);
    CheckItem(s, SP_CHECK, spelling);
    CheckItem(s, SP_BRITISH, NFSpellEnglish(-1) == nfBritish);
    CheckItem(s, SP_AMERICAN, NFSpellEnglish(-1) == nfAmerican);
}

/* ---- the mouse ---- */
static int spot(int x, int y)           /* the character's edge nearest to a point of the window */
{
    int p = (y + scroll - TOP - GUTTER) / (fs_page.h + GUTTER);
    p = MIN(MAX(p, 0), fs_pages - 1);
    return fs_hit(p, x - page_x() - fs_page.margin, y - page_y(p));
}
static void spread(int at)              /* the selection, by words or paragraphs, from drag_a..drag_b to `at` */
{
    int a = at, b = at;
    if (dragging == D_WORDS) {
        while (a > 0 && fs_letter(fs.t[a - 1]))
            a--;
        while (b < fs.n - 1 && fs_letter(fs.t[b]))
            b++;
    } else if (dragging == D_PARAS) {
        a = fs_start(at), b = MIN(fs_end(at) + 1, fs.n - 1);
    }
    if (at < drag_a)
        anchor = drag_b, caret = a;
    else
        anchor = drag_a, caret = MAX(b, drag_b);
}
static void popup(const struct tool *t, int menu, int item)
{
    Point p = { 8, (int16_t)t->x };
    SetPort(app_win);
    LocalToGlobal(&p);
    menus();
    int32_t mc = PopUpMenuSelect(GetMenuHandle((int16_t)menu), p.v, p.h, (int16_t)item);
    if (mc & 0xffff)
        command(menu, (int)(mc & 0xffff));
}
static void press(int x, int y, int clicks, int mods)
{
    int bottom = foot(), at, len, track;
    dragging = D_NONE;
    app_dirty = true;
    if (y < TOP) {
        for (unsigned i = 0; i < ARRAY_SIZE(tools); i++) {
            const struct tool *t = &tools[i];
            if (x < t->x || x >= t->x + t->w || y < 7 || y >= 29)
                continue;
            if (t->id == T_STYLE)
                popup(t, M_PARA, P_STYLE + ((para_now() & FP_STYLE) >> 10));
            else if (t->id == T_FONT)
                popup(t, M_FONT, 1 + (look_now() & FL_FONT));
            else if (t->id == T_SIZE)
                popup(t, M_SIZE, 1 + ((look_now() & FL_SIZE) >> 3));
            else if (t->id <= T_UNDER)
                toggle(t->id == T_BOLD ? FL_BOLD : t->id == T_ITALIC ? FL_ITALIC : FL_UNDER);
            else if (t->id < T_BULLETS)
                para_command(P_ALIGN + t->id - T_ALIGN);
            else if (t->id <= T_NUMBERS)
                para_command(t->id == T_BULLETS ? P_BULLETS : P_NUMBERS);
            else if (t->id < T_MARK)
                set_look(FL_COLOUR, (t->id - T_INK) << 10);
            else
                set_look(FL_MARK, (t->id - T_MARK) << 13);
            return;
        }
        return;
    }
    if (y >= bottom) {
        if (finding && y < bottom + FIND && x >= 42 && x < 542)
            finding = x < 250 ? 1 : 2;
        return;
    }
    if (x >= W - BAR) {
        thumb(&at, &len, &track);
        if (y - TOP >= at && y - TOP < at + len)
            dragging = D_BAR, drag_a = y - TOP - at;
        else
            scroll += (y - TOP < at ? -1 : 1) * (bottom - TOP - 40), keep_scroll();
        return;
    }
    if (finding)
        finding = 3;
    if (press_shot(x, y))
        return;
    at = spot(x, y);
    int a, b;
    if ((mods & controlKey) && doubtful(at, &a, &b)) {
        correct(at, false, false);
        return;
    }
    dragging = clicks == 2 ? D_WORDS : clicks >= 3 ? D_PARAS : D_TEXT;
    goal = -1;
    if (clicks > 1) {
        drag_a = drag_b = at;
        spread(at);
        drag_a = lo(), drag_b = hi();
        go(caret, true);
    } else {
        go(at, mods & shiftKey);
    }
}
static void drag(int x, int y)
{
    int at, len, track;
    if (dragging == D_BAR) {
        thumb(&at, &len, &track);
        int all = GUTTER + fs_pages * (fs_page.h + GUTTER) - track;
        scroll = track > len ? (int)((int64_t)(y - TOP - drag_a) * all / (track - len)) : 0;
        keep_scroll();
    } else if (dragging == D_SIZE || dragging == D_MOVE) {
        drag_shot(x, y);
    } else if (dragging == D_TEXT) {
        caret = spot(x, y);
    } else if (dragging) {
        spread(spot(x, y));
    }
    app_dirty = true;
}
static void release(int x, int y)
{
    int a, b;
    if (dragging == D_SIZE || dragging == D_MOVE) {
        release_shot(x, y);
        return;
    }
    if (spelling && (dragging == D_TEXT || dragging == D_WORDS) && !note[0] && doubtful(caret, &a, &b) && (anchor == caret || (lo() == a && hi() == b))) {
        ksnprintf(note, sizeof note, "Right-click the word, or press Command-;, for its spelling");
        app_dirty = true;
    }
    dragging = D_NONE;
}
static void tick(void)
{
    static int n;
    land();
    if (ask_at >= 0 && !app_dirty) {
        int at = ask_at;
        ask_at = -1;
        correct(at, false, true);
    }
    if (dragging && dragging != D_BAR && dragging != D_SIZE) {        /* past the edge: the pages go by */
        Point p;
        SetPort(app_win);
        GetMouse(&p);
        if (p.v < TOP || p.v >= foot()) {
            scroll += p.v < TOP ? MAX(p.v - TOP, -40) : MIN(p.v - foot() + 4, 40);
            keep_scroll();
            drag(p.h, p.v);
        }
    }
    if (++n % 8 == 0 && anchor == caret && !dragging) {
        caret_on = !caret_on;
        app_dirty = true;
    }
}

/* ---- the keyboard ---- */
static void up_down(int by, bool shift)
{
    int k = fs_line_of(caret), x = goal >= 0 ? goal : fs_x(caret), to = k + by;
    if (to < 0 || to >= fs_nlines) {
        go(to < 0 ? 0 : fs.n - 1, shift);
        return;
    }
    go(fs_along(to, -1, x), shift);
    goal = x;
}
static void key(int ch, int vk, int mods)
{
    bool shift = mods & shiftKey, word = mods & optionKey;
    (void)vk;
    note[0] = 0;
    app_dirty = true;
    if (finding == 1 || finding == 2) {
        if (ch == 27)
            show_find(false);
        else if (ch == 9)
            finding = 3 - finding;
        else if (ch == 13 || ch == 3)
            find_next();
        else
            app_field_key(finding == 1 ? &find_f : &with_f, ch);
        return;
    }
    int up = goal;
    goal = -1;
    if (ch == 27) {
        if (finding)
            show_find(false);
    } else if (ch == 28 || ch == 29) {
        int to = caret;
        if (anchor != caret && !shift && !word) {
            to = ch == 28 ? lo() : hi();
        } else if (word && ch == 28) {
            while (to > 0 && !fs_letter(fs.t[to - 1]))
                to--;
            while (to > 0 && fs_letter(fs.t[to - 1]))
                to--;
        } else if (word) {
            while (to < fs.n - 1 && !fs_letter(fs.t[to]))
                to++;
            while (to < fs.n - 1 && fs_letter(fs.t[to]))
                to++;
        } else {
            to += ch == 28 ? -1 : 1;
        }
        go(to, shift);
    } else if (ch == 30 || ch == 31) {
        goal = up;
        up_down(ch == 30 ? -1 : 1, shift);
    } else if (ch == 1) {
        go(fs_lines[fs_line_of(caret)].from, shift);
    } else if (ch == 4) {
        int k = fs_line_of(caret);
        go(fs_to(k) - 1, shift);
    } else if (ch == 11 || ch == 12) {
        goal = up;
        for (int i = (foot() - TOP) / 16; i > 0; i--)
            up_down(ch == 11 ? -1 : 1, shift);
    } else if (ch == 8 || ch == 127) {
        rub(ch == 127, word);
    } else if (ch == 13 || ch == 3) {
        new_line();
    } else if (ch == 9 && ((para_now() & FP_LIST) || shift)) {
        para_command(shift ? P_LESS : P_MORE);
    } else if (ch == 9 || ch >= 32) {
        type(ch);
    }
}

static void start(void)
{
    fs_width = width_of;
    fs_height = height_of;
    static const int sizes[] = { 20, 6, 2 };            /* megabytes for a file; less if there is little to be had */
    for (unsigned i = 0; i < ARRAY_SIZE(sizes) && !big; i++) {
        Ptr p = NewPtr(sizes[i] << 20), q = NewPtr(sizes[i] * 2 / 5 << 20);
        if (p && q) {
            big_n = sizes[i] << 20, big = (char *)Gn(p, (uint32_t)big_n);
            fs_art_cap = sizes[i] * 2 / 5 << 20, fs_art = Gn(q, (uint32_t)fs_art_cap);
        } else {
            if (p)
                DisposePtr(p);
            if (q)
                DisposePtr(q);
        }
    }
    if (!big)
        ExitToShell();
    InstallTrackingHandler(track_shot, 0, 0);
    InstallReceiveHandler(receive_shot, 0, 0);
    app_add_button(B_NEXT, B_PUSH, 548, -100, 60, 20, "Next");
    app_add_button(B_REPLACE, B_PUSH, 614, -100, 74, 20, "Replace");
    app_add_button(B_ALL, B_PUSH, 694, -100, 88, 20, "Replace All");
    app_add_button(B_DONE, B_PUSH, 810, -100, 60, 20, "Done");
    fs_new();
    start_again();
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    scroll += n * 60;
    keep_scroll();
    app_dirty = true;
}

int main(void)
{
    static struct app a = { .name = "Foolscap", .creator = FOUR_CC('N', 'f', 'F', 'c'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 880, .minh = 360, .resized = keep_scroll, .period = 4, .start = start, .tick = tick, .draw = draw,
                            .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command, .open = open_spec, .close = may_leave, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
