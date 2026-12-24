/*
 * Ledger - a spreadsheet (0.94; original code; docs/TALLY.md): 26 columns
 * by 500 rows, exact decimal numbers, formulas that keep up, charts,
 * undo, and comma-separated files. The sheet itself is sheet.h.
 */
#include "apps/common/app.h"
#include "apps/common/letters.h"
#include "apps/ledger/sheet.h"

enum { M_FILE = 129, M_EDIT, M_CELLS, M_LOOK, M_CHART };
enum { F_NEW = 1, F_OPEN, F_SAVE, F_SAVE_AS, F_CSV = 6, F_QUIT = 8 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_CLEAR, E_ALL = 9, E_DOWN = 11, E_RIGHT, E_SERIES };
enum { C_ROW = 1, C_COL, C_NO_ROW, C_NO_COL, C_UP = 6, C_DOWN, C_SUM = 9, C_HELP = 11 };
enum { L_FIRST = 1, L_LAST = 7, L_BOLD = 9, L_LEFT = 11, L_RIGHT = 13, L_COLOUR = 15, L_COLOUR_END = 22 };
enum { G_BARS = 1, G_LINES, G_PIE, G_NONE = 5 };
enum { W0 = 900, H0 = 620, ENTRY_Y = 38, HEAD_Y = 68, HEAD_H = 20, SIDE = 44, ROW = 20, FOOT = 22, BAR = 15, GX = SIDE, GY = HEAD_Y + HEAD_H, WIDE = 84, PW = 400, PH = 256 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define GW (W - SIDE - BAR)
#define GH (H - GY - FOOT - BAR)
enum { B_BOLD = 1, B_POUND, B_PERCENT, B_TWO, B_LEFT, B_MIDDLE, B_RIGHT, B_SUM, B_CHART };
#define DOC FOUR_CC('N', 'f', 'L', 'D')

static const uint32_t fills[8] = { 0xffffff, 0xfff3b0, 0xcdeec8, 0xcfe3ff, 0xffd6e2, 0xffdcb8, 0xe3d6fb, 0xe2e2e8 };
static const uint32_t inks[6] = { 0x3f6fd8, 0xe8734a, 0x46a868, 0xc04f9c, 0xe0b030, 0x5a5a72 };
static int ac, ar, bc, br;              /* the selection: from here to there */
static int left, top;                   /* the first column and row shown */
static char entry[TL_ENTRY + 1];
static struct app_field field = { entry, sizeof entry, 0 };
static bool editing, typed;             /* typed: begun by typing, so the arrows finish it */
static bool has_spec, changed;
static FSSpec spec;
static struct { char text[TL_TEXT]; uint16_t look; } clip[TL_CELLS];
static int clip_c, clip_r, clip_w, clip_h;      /* where it came from, and its size */
static bool clip_cut;
static int16_t clip_count;              /* the scrap's, when it was ours */
static char big[4 << 20];               /* a file */
static int px = W0 - PW - 24, py = H0 - PH - 44;  /* the chart's place */
static enum { D_NONE, D_SELECT, D_ROWS, D_COLS, D_WIDTH, D_CHART, D_POINT, D_VBAR, D_HBAR } dragging;
static int drag_a, drag_b, point_at;
static char note[80];                   /* in the foot, until the next thing done */

static int lo_c(void) { return MIN(ac, bc); }
static int hi_c(void) { return MAX(ac, bc); }
static int lo_r(void) { return MIN(ar, br); }
static int hi_r(void) { return MAX(ar, br); }
static int width(int c) { return tl_wide[c] ? tl_wide[c] : WIDE; }
static int col_x(int c)                 /* in the window; c may be TL_COLS */
{
    int x = GX;
    for (int i = left; i < c; i++)
        x += width(i);
    return x;
}
static int col_at(int x)
{
    int c = left;
    while (c < TL_COLS - 1 && x >= col_x(c + 1))
        c++;
    return c;
}
static int row_at(int y) { return MIN(MAX(top + (y - GY) / ROW, 0), TL_ROWS - 1); }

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
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Ledger"));
}
static void show_cur(void)              /* the cell's own text in the entry field */
{
    editing = false;
    ksnprintf(entry, sizeof entry, "%s", tl_cell[TL_AT(ac, ar)].text);
    field.caret = (int)strlen(entry);
    app_dirty = true;
}
static void see(int c, int r)           /* scroll until it shows */
{
    left = MIN(left, c);
    while (left < c && col_x(c + 1) > GX + GW)
        left++;
    top = MIN(top, r);
    top = MAX(top, r - GH / ROW + 1);
}
static void done(void)                  /* the sheet has changed */
{
    changed = true;
    note[0] = 0;
    if (!tl_keep())
        ksnprintf(note, sizeof note, "This sheet is too full to undo changes.");
    tl_recalc();
    show_cur();
}
static void commit(void)
{
    if (!editing)
        return;
    editing = false;
    if (!strcmp(entry, tl_cell[TL_AT(ac, ar)].text)) {
        show_cur();
        return;
    }
    tl_type(ac, ar, entry);
    done();
}
static void go(int c, int r, bool extend)
{
    commit();
    c = MIN(MAX(c, 0), TL_COLS - 1);
    r = MIN(MAX(r, 0), TL_ROWS - 1);
    bc = c, br = r;
    if (!extend)
        ac = c, ar = r;
    see(c, r);
    show_cur();
}

/* ---- the clipboard ---- */
static void copy(bool cut)
{
    int c0 = lo_c(), r0 = lo_r();
    clip_c = c0, clip_r = r0, clip_w = hi_c() - c0 + 1, clip_h = hi_r() - r0 + 1, clip_cut = cut;
    for (int r = 0; r < clip_h; r++)
        for (int c = 0; c < clip_w; c++) {
            const struct tl_cell *q = &tl_cell[TL_AT(c0 + c, r0 + r)];
            memcpy(clip[r * clip_w + c].text, q->text, TL_TEXT);
            clip[r * clip_w + c].look = q->look;
        }
    int cols, rows = tl_used(&cols);    /* for other programs: what shows, with tabs between */
    int n = tl_write_table(big, (int)sizeof big, c0, r0, MAX(MIN(hi_c(), cols - 1), c0), MAX(MIN(hi_r(), rows - 1), r0), '\t');
    ZeroScrap();
    Ptr p = n > 1 ? NewPtr(n) : 0;
    if (p) {
        memcpy(Gn(p, (uint32_t)n), big, (size_t)n);
        PutScrap(n - 1, FOUR_CC('T', 'E', 'X', 'T'), p);
        DisposePtr(p);
    }
    clip_count = (int16_t)rd16(InfoScrap() + 8);
}
static void wipe(void)
{
    for (int r = lo_r(); r <= hi_r(); r++)
        for (int c = lo_c(); c <= hi_c(); c++)
            tl_cell[TL_AT(c, r)].text[0] = 0;
}
static void paste(void)
{
    if (clip_w && clip_count == (int16_t)rd16(InfoScrap() + 8)) {
        int c0 = lo_c(), r0 = lo_r(), w = clip_w, h = clip_h;
        if (w == 1 && h == 1 && !clip_cut)              /* one cell fills the selection */
            w = hi_c() - c0 + 1, h = hi_r() - r0 + 1;
        w = MIN(w, TL_COLS - c0), h = MIN(h, TL_ROWS - r0);
        for (int r = 0; r < h; r++)
            for (int c = 0; c < w; c++) {
                int i = r % clip_h * clip_w + c % clip_w;
                struct tl_cell *q = &tl_cell[TL_AT(c0 + c, r0 + r)];
                if (clip_cut)
                    memcpy(q->text, clip[i].text, TL_TEXT);
                else
                    tl_shift(clip[i].text, q->text, TS_MOVE, c0 + c - clip_c - c % clip_w, r0 + r - clip_r - r % clip_h);
                q->look = clip[i].look;
            }
        ac = c0, ar = r0, bc = c0 + w - 1, br = r0 + h - 1;
        done();
        return;
    }
    uint32_t off;
    Handle t = NewHandle(0);
    int n = t ? (int)GetScrap(t, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    if (n > 0) {
        int lost = tl_read_table(Gn(deref(t), (uint32_t)n), n, lo_c(), lo_r());
        done();
        if (lost)
            ksnprintf(note, sizeof note, "%d cells did not fit.", lost);
    } else {
        SysBeep(5);
    }
    if (t)
        DisposeHandle(t);
}

/* ---- files ---- */
static void start_again(void)
{
    ac = ar = bc = br = left = top = 0;
    tl_now = tl_npast = 0;
    tl_keep();
    tl_recalc();
    changed = false;
    note[0] = 0;
    show_cur();
    set_title();
}
static bool save(bool ask)
{
    commit();
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        if (has_spec)
            memcpy(name, spec.name, sizeof name);
        else
            nf_pstr(name, "My Sheet");
        StandardPutFile(nf_pstr(q, "Save this sheet as:"), name, &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    int n = tl_pack(big, (int)sizeof big);
    OSErr e = n < 0 ? memFullErr : app_write(&spec, big, n, app->creator, DOC);
    if (e) {
        say(e == dskFulErr ? "The disk is full: the sheet was not saved." : "The sheet could not be saved there.");
        return false;
    }
    changed = false;
    set_title();
    return true;
}
static bool may_leave(void)
{
    commit();
    if (!changed)
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return !(changed = false);
    default: return false;
    }
}
/* UTF-8, when it is that, as Mac Roman; in place, for it never grows. */
static int to_roman(char *s, int n)
{
    int o = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n;) {
            uint8_t c = (uint8_t)s[i];
            int k = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
            uint32_t v = k > 1 ? c & (0x7f >> k) : c;
            for (int j = 1; j < k; j++) {
                if (i + j >= n || ((uint8_t)s[i + j] & 0xc0) != 0x80)
                    return n;           /* it wasn't UTF-8 */
                v = v << 6 | ((uint8_t)s[i + j] & 0x3f);
            }
            if (!k)
                return n;
            if (pass) {
                char t[8];
                int m = k == 1 ? (t[0] = (char)c, 1) : v == 0xfeff ? 0 : MIN(tk_put_roman(t, v), k);
                memcpy(s + o, t, (size_t)m);
                o += m;
            }
            i += k;
        }
    return o;
}
static void open_file(const FSSpec *f)
{
    int16_t ref;
    int32_t n = sizeof big;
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
    if (tl_unpack(big, n)) {
        spec = *f;
        has_spec = true;
        start_again();
        return;
    }
    for (int i = 0; i < MIN(n, 2000); i++)
        if (!big[i]) {
            say("That is not a sheet, or a table of words and numbers.");
            return;
        }
    tl_clear();
    int lost = tl_read_table(big, to_roman(big, n), 0, 0);
    has_spec = false;                   /* saved as a sheet, under a name of its own */
    start_again();
    if (lost)
        ksnprintf(note, sizeof note, "%d cells did not fit: a sheet has %d columns and %d rows.", lost, TL_COLS, TL_ROWS);
}
static void open_spec(const FSSpec *f)
{
    if (may_leave())
        open_file(f);
}
static void save_csv(void)
{
    StandardFileReply r;
    uint8_t q[40], name[64];
    char t[80];
    commit();
    int k = has_spec ? MIN((int)spec.name[0], 26) : 0;
    memcpy(t, spec.name + 1, (size_t)k);
    ksnprintf(t + k, sizeof t - (size_t)k, "%s", k ? ".csv" : "My Sheet.csv");
    StandardPutFile(nf_pstr(q, "Save the values as:"), nf_pstr(name, t), &r);
    if (!r.sfGood)
        return;
    int cols, rows = tl_used(&cols), n = rows ? tl_write_table(big, (int)sizeof big / 4, 0, 0, cols - 1, rows - 1, ',') : 0;
    if (n < 0) {
        say("This sheet is too full to save that way.");
        return;
    }
    int at = (int)sizeof big / 4, o = at;               /* as UTF-8, after it */
    for (int i = 0; i < n; i++)
        o += tk_put_utf8(big + o, (uint8_t)big[i] < 128 ? (uint32_t)big[i] : tk_roman[(uint8_t)big[i] - 128]);
    if (app_write(&r.sfFile, big + at, o - at, app->creator, FOUR_CC('T', 'E', 'X', 'T')))
        say("The file could not be saved there.");
}

/* ---- drawing ---- */
static void clip_to(int x, int y, int x1, int y1)
{
    Rect r = { (int16_t)y, (int16_t)x, (int16_t)y1, (int16_t)x1 };
    SetPort(cv->gw);
    ClipRect(&r);
}
static void draw_cell(int c, int r, int x, int y)
{
    const struct tl_cell *q = &tl_cell[TL_AT(c, r)];
    if (!q->text[0])
        return;
    char t[TL_TEXT];
    int w = width(c), side = q->look & TF_SIDE;
    tl_shown(c, r, t, sizeof t);
    cv_font(kFontSans, 12, q->look & TF_BOLD ? bold : 0);
    int tw = cv_width(t);
    if (!side)
        side = q->kind == TV_NUM ? TF_RIGHT : q->kind == TV_TEXT ? TF_LEFT : TF_MIDDLE;
    int room = w;
    if (tw > w - 8 && q->kind == TV_NUM) {
        int n = MIN((w - 8) / MAX(cv_width("#"), 1), 30);
        memset(t, '#', (size_t)n);
        t[n] = 0;
        tw = cv_width(t);
    } else if (tw > w - 8 && side == TF_LEFT) {         /* words run on over empty cells */
        for (int k = c + 1; k < TL_COLS && room < tw + 8 && !tl_cell[TL_AT(k, r)].text[0]; k++)
            room += width(k);
    }
    clip_to(MAX(x + 1, GX), y, MIN(x + room, GX + GW), MIN(y + ROW, GY + GH));
    cv_text(side == TF_RIGHT ? x + w - 5 - tw : side == TF_MIDDLE ? x + (w - tw) / 2 : x + 5, y + 14, t,
            q->kind == TV_ERR ? 0xc02020 : q->kind == TV_NUM && q->n < 0 ? 0xb02828 : 0x16161e);
}

static int64_t value(int c, int r)
{
    const struct tl_cell *q = &tl_cell[TL_AT(c, r)];
    return q->kind == TV_NUM || q->kind == TV_BOOL ? q->n : 0;
}
static void short_text(char *t, int w)  /* cut to fit */
{
    int n = (int)strlen(t);
    while (n > 1 && cv_width(t) > w)
        t[--n] = 0;
}
static void draw_chart(void)
{
    const struct tl_chart *g = &tl_chart;
    if (!g->kind)
        return;
    cv_begin();
    cv_round(px * 16, py * 16, PW * 16, PH * 16, 8 * 16);
    cv_fill_at(0, 0, 60, 48, 64);
    cv_box(px, py, PW, PH, 8, 0x8a8a98, 0x6c6c7a);
    cv_box(px + 1, py + 1, PW - 2, PH - 2, 7, 0xffffff, 0xf6f6fa);
    cv_font(kFontSans, 10, 0);
    /* names down the side and along the top, if they are words */
    int c0 = g->c0, r0 = g->r0, c1 = g->c1, r1 = g->r1;
    bool side = false, head = false;
    for (int r = r0 + (r1 > r0); r <= r1; r++)
        side |= tl_cell[TL_AT(c0, r)].kind == TV_TEXT;
    if (!side && r1 - r0 > 2 && tl_cell[TL_AT(c0, r0)].kind == TV_TEXT) {
        side = true;                    /* or numbers under a heading that only count: years, say */
        for (int r = r0 + 1; r <= r1; r++)
            side &= tl_cell[TL_AT(c0, r)].kind == TV_NUM && (r < r0 + 2 || value(c0, r) - value(c0, r - 1) == TL_ONE);
    }
    side &= c1 > c0;
    for (int c = c0 + side; c <= c1; c++)
        head |= tl_cell[TL_AT(c, r0)].kind == TV_TEXT;
    head &= r1 > r0;
    int s0 = c0 + side, ns = MIN(c1 - s0 + 1, 6), p0 = r0 + head, np = MIN(r1 - p0 + 1, 60);
    char t[TL_TEXT] = "";
    const char *title = t;
    if (has_spec) {
        memcpy(t, spec.name + 1, spec.name[0]);
        t[spec.name[0]] = 0;
    }
    if (head && (ns == 1 || g->kind == G_PIE)) {
        tl_shown(s0, r0, t, sizeof t);
        title = t;
    }
    cv_font(kFontSans, 12, bold);
    cv_centre(px + PW / 2, py + 18, title, 0x24242e);
    cv_font(kFontSans, 10, 0);
    if (g->kind == G_PIE) {
        int64_t sum = 0;
        for (int i = 0; i < np; i++)
            sum += MAX(value(s0, p0 + i), 0) / 1024;    /* no overflow: 60 of them */
        int cx = px + 130, cy = py + 148, rad = 100;
        int64_t at = 0;
        for (int i = 0; i < np && sum; i++) {
            int64_t v = MAX(value(s0, p0 + i), 0) / 1024;
            int a0 = (int)MIN(at / MAX(sum / 256, 1), 256), a1;
            at += v;
            a1 = at == sum ? 256 : (int)MIN(at / MAX(sum / 256, 1), 256);
            uint32_t ink = i < 6 ? inks[i] : cv_mix(inks[i % 6], 0xffffff, 40 + i / 6 * 30);
            if (a1 > a0) {
                cv_begin();
                cv_pt(cx * 16, cy * 16);
                cv_arc(cx * 16, cy * 16, rad * 16, rad * 16, a0 - 64, a1 - 64);
                cv_close();
                cv_fill(cv_mix(ink, 0xffffff, 40), ink);
                if (a1 - a0 < 256)
                    cv_stroke(cx, cy, cx + rad * cv_cos(a0 - 64) / 4096, cy + rad * cv_sin(a0 - 64) / 4096, 24, 0xffffff);
            }
            if (i < 14) {
                cv_box(px + 252, py + 38 + i * 16, 10, 10, 2, cv_mix(ink, 0xffffff, 40), ink);
                char l[TL_TEXT + 12];
                if (side)
                    tl_shown(c0, p0 + i, l, 60);
                else
                    ksnprintf(l, sizeof l, "%d", i + 1);
                short_text(l, 104);
                int n = (int)strlen(l), pc = (int)(v / MAX(sum / 1000, 1));
                ksnprintf(l + n, sizeof l - (size_t)n, "  %d%%", (pc + 5) / 10);
                cv_text(px + 268, py + 47 + i * 16, l, 0x30303a);
            }
        }
        if (!sum)
            cv_centre(px + PW / 2, py + PH / 2, "There is nothing here to share out.", 0x70707c);
        return;
    }
    int64_t lo = 0, hi = 0;
    for (int s = 0; s < ns; s++)
        for (int i = 0; i < np; i++)
            lo = MIN(lo, value(s0 + s, p0 + i)), hi = MAX(hi, value(s0 + s, p0 + i));
    if (hi - 1 < lo)
        hi = lo + 1;
    /* a round step that makes 3 to 7 lines; in units so large that nothing overflows */
    int64_t unit = MAX((hi / 2 - lo / 2) / 1000000000, 1);
    lo /= unit, hi = (hi + (hi > 0 ? unit - 1 : 0)) / unit;
    int64_t step = 1;
    for (int k = 0; (hi - lo) / step > 6; k++)
        step = k % 3 == 1 ? step / 2 * 5 : step * 2;
    lo = lo < 0 ? -((-lo + step - 1) / step) * step : 0;
    hi = (hi + step - 1) / step * step;
    if (hi == lo)
        hi = lo + step;
    int x0 = px + 58, x1 = px + PW - 14, y0 = py + 32, y1 = py + PH - (ns > 1 ? 44 : 28), h = y1 - y0;
    for (int64_t v = lo; v <= hi; v += step) {
        int y = y1 - (int)((v - lo) * h / (hi - lo));
        cv_rect(x0, y, x1 - x0, 1, v ? 0xdcdce4 : 0x70707c);
        int64_t shown = v * unit;
        char l[TL_RES];
        tl_show_number(shown, TF_PLAIN, l);
        if (l[0] && strlen(l) > 9)
            tl_show_number(shown / 1000, TF_WHOLE, l), ksnprintf(l + strlen(l), 4, "k");
        cv_text(x0 - 5 - cv_width(l), y + 3, l, 0x5a5a66);
    }
    int zero = y1 - (int)(-lo * h / (hi - lo)), span = x1 - x0;
    for (int i = 0; i < np; i++) {
        int a = x0 + span * i / np, b = x0 + span * (i + 1) / np, bw = MAX((b - a) * 3 / 4 / ns, 1);
        for (int s = 0; s < ns; s++) {
            int64_t v = value(s0 + s, p0 + i) / unit;
            int y = y1 - (int)((v - lo) * h / (hi - lo));
            if (g->kind == G_BARS) {
                int x = (a + b - bw * ns) / 2 + s * bw;
                cv_box(x, MIN(y, zero), MAX(bw - 1, 1), MAX(ABS(zero - y), 1), 0, cv_mix(inks[s], 0xffffff, 60), inks[s]);
            } else {
                if (i) {
                    int64_t u = value(s0 + s, p0 + i - 1) / unit;
                    cv_stroke((x0 + span * (i - 1) / np + a) / 2, y1 - (int)((u - lo) * h / (hi - lo)), (a + b) / 2, y, 36, inks[s]);
                }
                cv_disc((a + b) / 2, y, 3, inks[s], inks[s]);
            }
        }
        int every = MAX(np * 44 / span, 1);
        if (i % every == 0) {
            char l[TL_TEXT];
            if (side)
                tl_shown(c0, p0 + i, l, sizeof l);
            else
                ksnprintf(l, sizeof l, "%d", i + 1);
            short_text(l, (b - a) * every - 4);
            cv_centre((a + b) / 2, y1 + 14, l, 0x3a3a46);
        }
    }
    for (int s = 0, x = x0; s < ns && ns > 1; s++) {
        char l[TL_TEXT];
        if (head)
            tl_shown(s0 + s, r0, l, sizeof l);
        else
            ksnprintf(l, sizeof l, "Column %c", 'A' + s0 + s);
        short_text(l, 80);
        cv_box(x, py + PH - 21, 10, 10, 2, inks[s], inks[s]);
        cv_text(x + 14, py + PH - 12, l, 0x30303a);
        x += 24 + cv_width(l);
    }
}

/* A scroll bar: where its thumb is. */
static void thumb(bool down, int *at, int *len, int *track)
{
    *track = down ? GH : GW;
    int all = down ? TL_ROWS : TL_COLS, seen = down ? GH / ROW : 9, from = down ? top : left;
    *len = MAX(*track * seen / all, 30);
    *at = (*track - *len) * from / MAX(all - (down ? seen : 1), 1);
}
static void draw(void)
{
    char t[200];
    clip_to(0, 0, W, H);
    cv_box(0, 0, W, HEAD_Y, 0, 0xf2f2f6, 0xd8d8e0);
    const struct tl_cell *cur = &tl_cell[TL_AT(ac, ar)];
    app_button(B_CHART)->off = tl_chart.kind == 0 && lo_c() == hi_c() && lo_r() == hi_r();
    app_draw_buttons();
    for (int i = 0; i < 8; i++) {       /* the colours */
        cv_rect(588 + i * 22, 8, 18, 18, (cur->look >> 6) == i ? 0x202028 : 0x8c8c98);
        cv_rect(589 + i * 22 + ((cur->look >> 6) == i), 9 + ((cur->look >> 6) == i), 16 - 2 * ((cur->look >> 6) == i), 16 - 2 * ((cur->look >> 6) == i), fills[i]);
    }
    cv_font(kFontSans, 12, bold);
    int n = tl_name(t, ac, ar);
    if ((ac != bc || ar != br) && !editing) {
        n = tl_name(t, lo_c(), lo_r());
        t[n] = ':';
        tl_name(t + n + 1, hi_c(), hi_r());
    }
    cv_rect(6, ENTRY_Y, 82, 24, 0x8c8c98);
    cv_rect(7, ENTRY_Y + 1, 80, 22, 0xffffff);
    cv_centre(47, ENTRY_Y + 16, t, 0x24242e);
    cv_font(kFontSans, 12, 0);
    app_field_draw(&field, 94, ENTRY_Y, W - 100, 24, editing);

    /* the grid */
    int last_c = col_at(GX + GW - 1), last_r = MIN(top + (GH - 1) / ROW, TL_ROWS - 1);
    cv_rect(GX, GY, GW, GH, 0xc4c4cc);
    for (int r = top; r <= last_r; r++) {
        int y = GY + (r - top) * ROW;
        for (int c = left; c <= last_c; c++) {
            int x = col_x(c), w = width(c);
            uint32_t f = fills[tl_cell[TL_AT(c, r)].look >> 6 & 7];
            if (c >= lo_c() && c <= hi_c() && r >= lo_r() && r <= hi_r() && (c != ac || r != ar))
                f = cv_mix(f, 0x6a8ad8, 70);
            cv_rect(x, y, MIN(w, GX + GW - x), MIN(ROW, GY + GH - y), 0xdadae2);
            cv_rect(x, y, MIN(w - 1, GX + GW - x), MIN(ROW - 1, GY + GH - y), f);
        }
    }
    for (int r = top; r <= last_r; r++)
        for (int c = left; c <= last_c; c++)            /* words that run on lie over the cells' edges */
            draw_cell(c, r, col_x(c), GY + (r - top) * ROW);
    for (int r = top, c = left - 1; r <= last_r && c >= 0; r++) {
        /* and may have begun in a column scrolled out of sight */
        int k = c, x = GX - width(c);
        while (k > 0 && !tl_cell[TL_AT(k, r)].text[0])
            x -= width(--k);
        if (tl_cell[TL_AT(left, r)].text[0] == 0 && tl_cell[TL_AT(k, r)].kind == TV_TEXT)
            draw_cell(k, r, x, GY + (r - top) * ROW);
    }
    clip_to(0, 0, W, H);
    if (ac >= left && ac <= last_c && ar >= top && ar <= last_r) {      /* a ring round the one being typed in */
        int x = col_x(ac), y = GY + (ar - top) * ROW, x1 = MIN(x + width(ac), GX + GW), y1 = MIN(y + ROW, GY + GH);
        uint32_t ring = editing ? 0xd8802a : 0x2a4ab0;
        cv_rect(x - 1, y - 1, x1 - x + 1, 2, ring);
        cv_rect(x - 1, y1 - 2, x1 - x + 1, 2, ring);
        cv_rect(x - 1, y - 1, 2, y1 - y + 1, ring);
        cv_rect(x1 - 2, y - 1, 2, y1 - y + 1, ring);
        if (editing) {                  /* what is being typed, or as much of its end as there is room for */
            const char *s = entry;
            cv_font(kFontSans, 12, 0);
            while (*s && cv_width(s) > MAX(width(ac), 160) - 10)
                s++;
            int w = MAX(cv_width(s) + 8, x1 - x - 3);
            clip_to(x + 1, y + 1, MIN(x + 1 + w, GX + GW), y1 - 2);
            cv_rect(x + 1, y + 1, MIN(w, GX + GW - x - 1), y1 - y - 3, 0xfffdf2);
            cv_text(x + 5, y + 14, s, 0x16161e);
            clip_to(0, 0, W, H);
        }
    }
    /* the names along the top and down the side */
    cv_font(kFontSans, 10, 0);
    cv_box(0, HEAD_Y, W, HEAD_H, 0, 0xececf2, 0xcfcfd9);
    cv_rect(0, GY, SIDE, GH, 0xe2e2ea);
    for (int c = left; c <= last_c; c++) {
        int x = col_x(c), w = MIN(width(c), GX + GW - x);
        if (c >= lo_c() && c <= hi_c())
            cv_box(x, HEAD_Y, w, HEAD_H, 0, 0xb8c8f0, 0x94aae0);
        cv_rect(x + w - 1, HEAD_Y, 1, HEAD_H, 0x9c9caa);
        t[0] = (char)('A' + c), t[1] = 0;
        cv_centre(x + w / 2, HEAD_Y + 14, t, 0x2a2a36);
    }
    clip_to(0, GY, SIDE, GY + GH);
    for (int r = top; r <= last_r; r++) {
        int y = GY + (r - top) * ROW, h = MIN(ROW, GY + GH - y);
        if (r >= lo_r() && r <= hi_r())
            cv_rect(0, y, SIDE, h, 0xa8baea);
        cv_rect(0, y + h - 1, SIDE, 1, 0xb4b4c0);
        ksnprintf(t, sizeof t, "%d", r + 1);
        cv_centre(SIDE / 2, y + 14, t, 0x2a2a36);
    }
    clip_to(0, 0, W, H);
    cv_rect(SIDE - 1, HEAD_Y, 1, HEAD_H + GH, 0x8c8c98);
    cv_rect(0, GY - 1, W, 1, 0x8c8c98);
    /* scroll bars */
    for (int down = 0; down < 2; down++) {
        int at, len, track, x = down ? GX + GW : GX, y = down ? GY : GY + GH;
        thumb(down, &at, &len, &track);
        cv_rect(x, y, down ? BAR : track, down ? track : BAR, 0xc6c6d0);
        cv_box(x + (down ? 2 : at), y + (down ? at : 2), down ? BAR - 4 : len, down ? len : BAR - 4, 5, 0xa9b4e8, 0x7482cc);
    }
    cv_rect(0, GY + GH, SIDE, BAR, 0xe2e2ea);
    cv_rect(GX + GW, GY + GH, BAR, BAR, 0xe2e2ea);
    /* what the selection comes to */
    cv_box(0, H - FOOT, W, FOOT, 0, 0xececf2, 0xd2d2dc);
    cv_rect(0, H - FOOT, W, 1, 0x9c9caa);
    int64_t sum = 0, count = 0, mean = 0;
    bool ok = true;
    for (int r = lo_r(); r <= hi_r(); r++)
        for (int c = lo_c(); c <= hi_c(); c++) {
            const struct tl_cell *q = &tl_cell[TL_AT(c, r)];
            if (q->kind == TV_NUM)
                count++, ok &= tl_add(sum, q->n, &sum);
        }
    if (note[0]) {
        ksnprintf(t, sizeof t, "%s", note);
    } else if (count > 1 && ok && tl_muldiv(sum, 1, count, &mean)) {
        char a[TL_RES], b[TL_RES];
        tl_show_number(sum, TF_PLAIN, a);
        tl_show_number(mean, TF_PLAIN, b);
        ksnprintf(t, sizeof t, "Sum %s     Average %s     Count %d", a, b, (int)count);
    } else {
        ksnprintf(t, sizeof t, "%s", editing && entry[0] == '=' ? "Click a cell, or drag over some, to put them in the formula. Return when done." :
                  "Type into a cell. Begin with = for a formula, such as =SUM(B2:B9).");
    }
    cv_text(10, H - 7, t, 0x3a3a46);
    draw_chart();
}

/* ---- doing things ---- */
static void set_look(int mask, int look)
{
    commit();
    for (int r = lo_r(); r <= hi_r(); r++)
        for (int c = lo_c(); c <= hi_c(); c++) {
            struct tl_cell *q = &tl_cell[TL_AT(c, r)];
            q->look = (uint16_t)((q->look & ~mask) | look);
        }
    done();
}
static void toggle(int mask, int look)
{
    set_look(mask, (tl_cell[TL_AT(ac, ar)].look & mask) == look ? 0 : look);
}
static void add_up(void)                /* the numbers above, or to the left */
{
    commit();
    char a[8], b[8];
    if (ac != bc || ar != br) {         /* a selection: its columns, just under it */
        int r = hi_r() + 1, c0 = lo_c(), c1 = hi_c(), r0 = lo_r();
        if (r == TL_ROWS)
            return;
        for (int c = c0; c <= c1; c++) {
            tl_name(a, c, r0), tl_name(b, c, r - 1);
            ksnprintf(entry, sizeof entry, "=SUM(%s:%s)", a, b);
            tl_type(c, r, entry);
            tl_cell[TL_AT(c, r)].look = tl_cell[TL_AT(c, r - 1)].look;
        }
        ac = c0, bc = c1, ar = br = r;
        see(ac, ar);
        done();
        return;
    }
    int r = ar, c = ac;
    while (r > 0 && tl_cell[TL_AT(ac, r - 1)].kind == TV_NUM)
        r--;
    while (r == ar && c > 0 && tl_cell[TL_AT(c - 1, ar)].kind == TV_NUM)
        c--;
    if (r == ar && c == ac) {
        ksnprintf(note, sizeof note, "There are no numbers above or beside this cell.");
        app_dirty = true;
        return;
    }
    tl_name(a, c, r), tl_name(b, r < ar ? ac : ac - 1, r < ar ? ar - 1 : ar);
    ksnprintf(entry, sizeof entry, "=SUM(%s:%s)", a, b);
    tl_type(ac, ar, entry);
    tl_cell[TL_AT(ac, ar)].look |= tl_cell[r < ar ? TL_AT(ac, ar - 1) : TL_AT(ac - 1, ar)].look & 7;
    done();
}
static void chart(int kind)
{
    commit();
    if (kind && (ac != bc || ar != br)) {
        int cols, rows = tl_used(&cols);
        tl_chart = (struct tl_chart){ kind, lo_c(), lo_r(), MAX(MIN(hi_c(), cols - 1), lo_c()), MAX(MIN(hi_r(), rows - 1), lo_r()) };
    } else if (kind && !tl_chart.kind) {
        ksnprintf(note, sizeof note, "First select what the chart should show.");
        app_dirty = true;
        return;
    } else {
        tl_chart.kind = kind;
    }
    done();
}
static void sort(bool down)
{
    commit();
    int cols, rows = tl_used(&cols), r0 = lo_r(), r1 = MIN(hi_r(), rows - 1), c0 = lo_c(), c1 = hi_c(), by = ac;
    if (c0 == c1 && r0 == hi_r()) {     /* one cell: the whole table, by this column */
        r0 = 0, r1 = rows - 1, c0 = 0, c1 = MAX(cols - 1, 0);
    }
    if (r1 > r0 && tl_cell[TL_AT(by, r0)].kind == TV_TEXT && tl_cell[TL_AT(by, r0 + 1)].kind == TV_NUM)
        r0++;                           /* a heading stays */
    if (r1 > r0 && tl_sort(c0, r0, c1, r1, by, down))
        done();
}
static void insert(bool cols, bool out)
{
    commit();
    int at = cols ? lo_c() : lo_r(), n = cols ? hi_c() - at + 1 : hi_r() - at + 1;
    if (!tl_insert(cols, at, out ? -n : n)) {
        say(cols ? "There is something in the last column, and nowhere to move it." : "There is something in the last row, and nowhere to move it.");
        return;
    }
    if (out)
        bc = ac = cols ? at : ac, br = ar = cols ? ar : at;
    done();
}
static void command(int menu, int item)
{
    StandardFileReply r;
    if (menu != M_EDIT || item > E_CLEAR || !editing)
        commit();
    switch (menu) {
    case M_FILE:
        if (item == F_NEW && may_leave()) {
            tl_clear();
            has_spec = false;
            start_again();
        } else if (item == F_OPEN && may_leave()) {
            StandardGetFile(NULL, -1, NULL, &r);
            if (r.sfGood)
                open_file(&r.sfFile);
        } else if (item == F_SAVE || item == F_SAVE_AS) {
            save(item == F_SAVE_AS);
        } else if (item == F_CSV) {
            save_csv();
        } else if (item == F_QUIT) {
            app_quit = true;
        }
        break;
    case M_EDIT:
        if (item == E_UNDO || item == E_REDO) {
            if (editing) {
                show_cur();             /* what was being typed */
            } else if (tl_undo(item == E_UNDO ? -1 : 1)) {
                changed = true;
                tl_recalc();
                show_cur();
            }
        } else if (item == E_CUT || item == E_COPY) {
            commit();
            copy(item == E_CUT);
            if (item == E_CUT)
                wipe(), done();
        } else if (item == E_PASTE) {
            commit();
            paste();
        } else if (item == E_CLEAR) {
            editing = false;
            wipe(), done();
        } else if (item == E_ALL) {
            int cols, rows = tl_used(&cols);
            ac = ar = 0, bc = MAX(cols - 1, 0), br = MAX(rows - 1, 0);
            show_cur();
        } else if (item >= E_DOWN) {
            tl_fill(lo_c(), lo_r(), hi_c(), hi_r(), item == E_RIGHT || (item == E_SERIES && lo_r() == hi_r()), item == E_SERIES);
            done();
        }
        break;
    case M_CELLS:
        if (item <= C_NO_COL)
            insert(item == C_COL || item == C_NO_COL, item >= C_NO_ROW);
        else if (item == C_UP || item == C_DOWN)
            sort(item == C_DOWN);
        else if (item == C_SUM)
            add_up();
        else if (item == C_HELP)
            Alert(131, NULL);
        break;
    case M_LOOK:
        if (item <= L_LAST)
            set_look(TF_NUMBERS, item - L_FIRST);
        else if (item == L_BOLD)
            toggle(TF_BOLD, TF_BOLD);
        else if (item >= L_LEFT && item <= L_RIGHT)
            toggle(TF_SIDE, (item - L_LEFT + 1) << 4);
        else if (item >= L_COLOUR)
            set_look(TF_FILL, (item - L_COLOUR) << 6);
        break;
    case M_CHART:
        chart(item == G_NONE ? 0 : item);
        break;
    }
}
static void button(int id)
{
    switch (id) {
    case B_BOLD: toggle(TF_BOLD, TF_BOLD); break;
    case B_POUND: toggle(TF_NUMBERS, TF_POUND); break;
    case B_PERCENT: toggle(TF_NUMBERS, TF_PERCENT); break;
    case B_TWO: toggle(TF_NUMBERS, TF_TWO); break;
    case B_SUM: add_up(); break;
    case B_CHART: chart(tl_chart.kind && ac == bc && ar == br ? 0 : tl_chart.kind ? tl_chart.kind : G_BARS); break;
    default: toggle(TF_SIDE, (id - B_LEFT + 1) << 4);
    }
}
static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), l = GetMenuHandle(M_LOOK), g = GetMenuHandle(M_CHART), c = GetMenuHandle(M_CELLS);
    int look = tl_cell[TL_AT(ac, ar)].look;
    (editing || tl_can(-1) ? EnableItem : DisableItem)(e, E_UNDO);
    (tl_can(1) ? EnableItem : DisableItem)(e, E_REDO);
    for (int i = E_DOWN; i <= E_SERIES; i++)
        ((i != E_RIGHT && lo_r() != hi_r()) || (i != E_DOWN && lo_c() != hi_c()) ? EnableItem : DisableItem)(e, (int16_t)i);
    for (int i = L_FIRST; i <= L_LAST; i++)
        CheckItem(l, (int16_t)i, i - L_FIRST == (look & 7));
    CheckItem(l, L_BOLD, look & TF_BOLD);
    for (int i = L_LEFT; i <= L_RIGHT; i++)
        CheckItem(l, (int16_t)i, i - L_LEFT + 1 == (look & TF_SIDE) >> 4);
    for (int i = L_COLOUR; i <= L_COLOUR_END; i++)
        CheckItem(l, (int16_t)i, i - L_COLOUR == look >> 6);
    for (int i = G_BARS; i <= G_PIE; i++)
        CheckItem(g, (int16_t)i, i == tl_chart.kind);
    (tl_chart.kind ? EnableItem : DisableItem)(g, G_NONE);
    (void)c;
}

/* ---- the mouse ---- */
static bool wants_cell(void)            /* a formula, and the caret is where a cell could go */
{
    if (!editing || entry[0] != '=')
        return false;
    int i = field.caret;
    while (i > 0 && entry[i - 1] == ' ')
        i--;
    const char *after = "=(+-*/^&,:<>";
    for (const char *p = after; i > 0 && *p; p++)
        if (*p == entry[i - 1])
            return true;
    return false;
}
static void point_to(int c, int r)      /* put the cells from drag_a, drag_b to here in the formula */
{
    char t[24], tail[TL_ENTRY + 1];
    int n = tl_name(t, MIN(c, drag_a), MIN(r, drag_b));
    if (c != drag_a || r != drag_b) {
        t[n++] = ':';
        n += tl_name(t + n, MAX(c, drag_a), MAX(r, drag_b));
    }
    ksnprintf(tail, sizeof tail, "%s", entry + field.caret);
    if (point_at + n + (int)strlen(tail) > TL_ENTRY)
        return;
    ksnprintf(entry + point_at, sizeof entry - (size_t)point_at, "%s%s", t, tail);
    field.caret = point_at + n;
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    dragging = D_NONE;
    note[0] = 0;
    app_dirty = true;
    if (tl_chart.kind && x >= px && x < px + PW && y >= py && y < py + PH) {
        dragging = D_CHART, drag_a = x - px, drag_b = y - py;
        return;
    }
    if (y < ENTRY_Y) {
        if (x >= 588 && x < 588 + 8 * 22 && y >= 6 && y < 28)
            set_look(TF_FILL, (x - 588) / 22 << 6);
        return;
    }
    if (y < HEAD_Y) {
        if (x >= 94) {                  /* the caret goes where it was clicked */
            cv_use(&app_canvas);
            cv_font(kFontSans, 12, 0);
            int n = (int)strlen(entry), i = 0;
            while (i < n && 99 + TextWidth(entry, 0, (int16_t)(i + 1)) - 3 < x)
                i++;
            if (cv_width(entry) <= W - 110)
                field.caret = i;
            editing = true, typed = false;
        }
        return;
    }
    if (y >= H - FOOT)
        return;
    if (x >= GX + GW || y >= GY + GH) {
        int at, len, track;
        bool down = x >= GX + GW;
        thumb(down, &at, &len, &track);
        int p = down ? y - GY : x - GX;
        if (p >= at && p < at + len)
            dragging = down ? D_VBAR : D_HBAR, drag_a = p - at;
        else if (down)
            top = MIN(MAX(top + (p < at ? -1 : 1) * (GH / ROW - 1), 0), TL_ROWS - GH / ROW);
        else
            left = MIN(MAX(left + (p < at ? -4 : 4), 0), TL_COLS - 1);
        return;
    }
    if (y < GY && x >= GX) {
        int c = col_at(x);
        if (c > left && x < col_x(c) + 5)
            c--;
        if (ABS(x - col_x(c + 1)) < 5) {                /* a column's edge */
            commit();
            if (clicks == 2) {          /* as wide as what is in it */
                int w = 24;
                cv_use(&app_canvas);
                for (int r = 0; r < TL_ROWS; r++) {
                    char t[TL_TEXT];
                    if (!tl_cell[TL_AT(c, r)].text[0])
                        continue;
                    tl_shown(c, r, t, sizeof t);
                    cv_font(kFontSans, 12, tl_cell[TL_AT(c, r)].look & TF_BOLD ? bold : 0);
                    w = MAX(w, cv_width(t) + 12);
                }
                tl_wide[c] = MIN(w, 600);
                done();
                return;
            }
            dragging = D_WIDTH, drag_a = c, drag_b = width(c);
            return;
        }
        commit();
        dragging = D_COLS;
        if (!(mods & shiftKey))
            ac = c;
        bc = c, ar = 0, br = TL_ROWS - 1;
        show_cur();
        return;
    }
    if (x < GX && y >= GY) {
        commit();
        dragging = D_ROWS;
        if (!(mods & shiftKey))
            ar = row_at(y);
        br = row_at(y), ac = 0, bc = TL_COLS - 1;
        show_cur();
        return;
    }
    if (y < GY)
        return;
    int c = col_at(x), r = row_at(y);
    if (wants_cell()) {
        dragging = D_POINT, drag_a = c, drag_b = r, point_at = field.caret;
        point_to(c, r);
        return;
    }
    if (clicks == 2 && c == ac && r == ar) {
        editing = true, typed = false;
        return;
    }
    dragging = D_SELECT;
    go(c, r, mods & shiftKey);
}
static void drag(int x, int y)
{
    int at, len, track;
    app_dirty = true;
    switch (dragging) {
    case D_SELECT:
        bc = col_at(MAX(x, GX)), br = row_at(MIN(MAX(y, GY), GY + GH - 1));
        break;
    case D_POINT:
        point_to(col_at(MIN(MAX(x, GX), GX + GW - 1)), row_at(MIN(MAX(y, GY), GY + GH - 1)));
        break;
    case D_COLS: bc = col_at(MAX(x, GX)); break;
    case D_ROWS: br = row_at(MIN(MAX(y, GY), GY + GH - 1)); break;
    case D_WIDTH: tl_wide[drag_a] = MIN(MAX(x - col_x(drag_a), 20), 600); break;
    case D_CHART:
        px = MIN(MAX(x - drag_a, 0), W - PW), py = MIN(MAX(y - drag_b, HEAD_Y), H - PH);
        break;
    case D_VBAR:
        thumb(true, &at, &len, &track);
        top = MIN(MAX((y - GY - drag_a) * (TL_ROWS - GH / ROW) / (track - len), 0), TL_ROWS - GH / ROW);
        break;
    case D_HBAR:
        thumb(false, &at, &len, &track);
        left = MIN(MAX((x - GX - drag_a) * (TL_COLS - 1) / (track - len), 0), TL_COLS - 1);
        break;
    default: break;
    }
}
static void release(int x, int y)
{
    (void)x, (void)y;
    if (dragging == D_WIDTH && drag_b != width(drag_a))
        done();
    dragging = D_NONE;
}

/* ---- the keyboard ---- */
static void key(int ch, int vk, int mods)
{
    bool shift = mods & shiftKey;
    note[0] = 0;
    app_dirty = true;
    if (ch == 27) {
        show_cur();
    } else if (ch == 13 || ch == 3) {
        if (!editing && (ac != bc || ar != br))
            br = ar, bc = ac;
        go(ac, ar + (shift ? -1 : 1), false);
    } else if (ch == 9) {
        go(ac + (shift ? -1 : 1), ar, false);
    } else if (ch >= 28 && ch <= 31 && (!editing || (typed && entry[0] != '='))) {
        int c = shift ? bc : ac, r = shift ? br : ar;
        go(c + (ch == 29) - (ch == 28), r + (ch == 31) - (ch == 30), shift);
    } else if (editing && ch == 127) {
        if (field.caret < (int)strlen(entry))
            field.caret++, app_field_key(&field, 8);
    } else if (editing && (ch == 1 || ch == 4)) {
        field.caret = ch == 1 ? 0 : (int)strlen(entry);
    } else if (ch == 11 || ch == 12) {
        go(ac, ar + (ch == 11 ? -1 : 1) * (GH / ROW - 1), shift);
    } else if (ch == 1) {
        go(0, 0, shift);
    } else if (ch == 4) {
        int cols, rows = tl_used(&cols);
        go(MAX(cols - 1, 0), MAX(rows - 1, 0), shift);
    } else if (vk == 0x78) {            /* F2 */
        editing = true, typed = false;
    } else if (!editing && (ch == 8 || ch == 127)) {
        wipe(), done();
    } else if (ch >= 32 || editing) {
        if (!editing) {
            entry[0] = 0;
            field.caret = 0;
            editing = typed = true;
            see(ac, ar);
        }
        app_field_key(&field, ch);
    }
}

static void start(void)
{
    static const struct { int id, x, w; const char *s; } b[] = {
        { B_BOLD, 8, 48, "Bold" }, { B_POUND, 66, 30, "\xa3" }, { B_PERCENT, 100, 30, "%" }, { B_TWO, 134, 46, "0.00" }, { B_LEFT, 190, 46, "Left" },
        { B_MIDDLE, 240, 58, "Middle" }, { B_RIGHT, 302, 50, "Right" }, { B_SUM, 364, 72, "Add Up" }, { B_CHART, 442, 62, "Chart" } };
    for (unsigned i = 0; i < ARRAY_SIZE(b); i++)
        app_add_button(b[i].id, B_PUSH, b[i].x, 7, b[i].w, 21, b[i].s);
    if (!has_spec && !tl_now)
        start_again();
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    top = MAX(0, MIN(top + n * 3, TL_ROWS - GH / ROW));
    app_dirty = true;
}

static void resized(void)
{
    px = MAX(MIN(px, W - PW), 0), py = MAX(MIN(py, H - PH), HEAD_Y);
    top = MAX(MIN(top, TL_ROWS - GH / ROW), 0);
}
int main(void)
{
    static struct app a = { .name = "Ledger", .creator = FOUR_CC('N', 'f', 'L', 'g'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 760, .minh = 440, .resized = resized, .start = start, .draw = draw, .press = press, .drag = drag,
                            .release = release, .key = key, .menus = menus, .command = command, .open = open_spec, .close = may_leave, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
