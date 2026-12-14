/*
 * List Manager (8e): an original implementation from "Inside Macintosh:
 * More Macintosh Toolbox", chapter 4. See lists.h. No Apple code.
 */
#include "toolbox/lists.h"
#include "toolbox/qdint.h"
#include "toolbox/eventmgr.h"
#include "toolbox/resource.h"
#include "kprintf.h"

static struct lm_hooks hooks;
void lm_set_hooks(const struct lm_hooks *h) { hooks = *h; }

/* ---- the record ---- */
static uint32_t L(ListHandle lh) { return deref(lh); }
static Point get_pt(uint32_t a) { return (Point){ (int16_t)rd16(a), (int16_t)rd16(a + 2) }; }
static void put_pt(uint32_t a, Point p) { wr16(a, (uint16_t)p.v); wr16(a + 2, (uint16_t)p.h); }
static Rect get_r(ListHandle lh, int off) { Rect r; rd_rect(L(lh) + (uint32_t)off, &r); return r; }
static void put_r(ListHandle lh, int off, const Rect *r) { wr_rect(L(lh) + (uint32_t)off, r); }
static int rows(ListHandle lh) { Rect d = get_r(lh, lrDataBounds); return d.bottom - d.top; }
static int cols(ListHandle lh) { Rect d = get_r(lh, lrDataBounds); return d.right - d.left; }
static int ncells(ListHandle lh) { int r = rows(lh), c = cols(lh); return r > 0 && c > 0 ? r * c : 0; }
static uint32_t arr(ListHandle lh, int i) { return L(lh) + lrCellArray + 2u * (uint32_t)i; }
static int off_of(ListHandle lh, int i) { return rd16(arr(lh, i)) & 0x7fff; }
static bool sel_of(ListHandle lh, int i) { return (rd16(arr(lh, i)) & 0x8000) != 0; }
static Handle cells(ListHandle lh) { return rd32(L(lh) + lrCells); }
static bool drawing(ListHandle lh) { return !(rd8(L(lh) + lrListFlags) & lDrawingModeOff); }
static bool active(ListHandle lh) { return rd8(L(lh) + lrLActive) != 0; }

static bool valid(ListHandle lh, Cell c)
{
    Rect d = get_r(lh, lrDataBounds);
    return c.v >= d.top && c.v < d.bottom && c.h >= d.left && c.h < d.right;
}

static int index_of(ListHandle lh, Cell c)
{
    Rect d = get_r(lh, lrDataBounds);
    return (c.v - d.top) * (d.right - d.left) + (c.h - d.left);
}

static Cell cell_of(ListHandle lh, int i)
{
    Rect d = get_r(lh, lrDataBounds);
    int w = d.right - d.left;
    return (Cell){ (int16_t)(d.top + i / w), (int16_t)(d.left + i % w) };
}

static void set_sel(ListHandle lh, int i, bool on)
{
    uint16_t v = rd16(arr(lh, i));
    wr16(arr(lh, i), on ? (uint16_t)(v | 0x8000) : (uint16_t)(v & 0x7fff));
}

/* ---- drawing ---- */
static Rect cell_rect(ListHandle lh, Cell c)
{
    Rect v = get_r(lh, lrVisible), rv = get_r(lh, lrRView);
    Point cs = get_pt(L(lh) + lrCellSize);
    int16_t l = (int16_t)(rv.left + (c.h - v.left) * cs.h), t = (int16_t)(rv.top + (c.v - v.top) * cs.v);
    return (Rect){ t, l, (int16_t)(t + cs.v), (int16_t)(l + cs.h) };
}

static bool is_visible(ListHandle lh, Cell c)
{
    Rect v = get_r(lh, lrVisible);
    return c.v >= v.top && c.v < v.bottom && c.h >= v.left && c.h < v.right;
}

struct saved { GrafPtr port; RgnHandle clip; PenState pen; };

static bool begin(ListHandle lh, struct saved *s, const Rect *clip_to)
{
    GrafPtr p = rd32(L(lh) + lrPort);
    if (!p)
        return false;
    GetPort(&s->port);
    SetPort(p);
    GetPenState(&s->pen);
    PenNormal();
    s->clip = NewRgn();
    if (s->clip)
        GetClip(s->clip);
    Rect r = get_r(lh, lrRView), c;
    if (clip_to)
        SectRect(&r, clip_to, &r);
    RgnHandle nr = NewRgn();
    if (nr && s->clip) {
        RectRgn(nr, &r);
        SectRgn(nr, s->clip, nr);
        SetClip(nr);
        DisposeRgn(nr);
    } else {
        if (nr)
            DisposeRgn(nr);
        c = r;
        ClipRect(&c);
    }
    return true;
}

static void end(struct saved *s)
{
    if (s->clip) {
        SetClip(s->clip);
        DisposeRgn(s->clip);
    }
    SetPenState(&s->pen);
    SetPort(s->port);
}

/* the list definition: the standard one, or an 'LDEF' through the hook */
static void ldef(ListHandle lh, int16_t msg, bool sel, const Rect *r, Cell c)
{
    int i = valid(lh, c) ? index_of(lh, c) : -1;
    int16_t off = (int16_t)(i >= 0 ? off_of(lh, i) : 0);
    int16_t len = (int16_t)(i >= 0 ? off_of(lh, i + 1) - off : 0);
    Handle def = rd32(L(lh) + lrListDefProc);
    if (def && hooks.ldef) {
        hooks.ldef(def, msg, sel, r, c, off, len, lh);
        return;
    }
    switch (msg) {
    case lInitMsg: {
        FontInfo fi;
        GetFontInfo(&fi);
        put_pt(L(lh) + lrIndent, (Point){ fi.ascent, 5 });
        break;
    }
    case lDrawMsg: {
        EraseRect(r);
        Point in = get_pt(L(lh) + lrIndent);
        MoveTo((int16_t)(r->left + in.h), (int16_t)(r->top + in.v));
        Handle ch = cells(lh);
        if (len > 0 && ch) {
            uint8_t buf[256];
            int n = len < 255 ? len : 255;
            memcpy(buf, G(deref(ch)) + off, (size_t)n);         /* drawing may move memory */
            DrawText(buf, 0, (int16_t)n);
        }
        if (sel)
            InvertRect(r);
        break;
    }
    case lHiliteMsg:
        InvertRect(r);
        break;
    }
}

static void draw_cell(ListHandle lh, Cell c)
{
    if (!drawing(lh) || !valid(lh, c) || !is_visible(lh, c))
        return;
    Rect r = cell_rect(lh, c);
    struct saved s;
    if (!begin(lh, &s, &r))
        return;
    ldef(lh, lDrawMsg, sel_of(lh, index_of(lh, c)) && active(lh), &r, c);
    end(&s);
}

/* the visible cells, and the part of rView without cells erased */
static void draw_all(ListHandle lh, RgnHandle only)
{
    if (!drawing(lh))
        return;
    struct saved s;
    if (!begin(lh, &s, NULL))
        return;
    Rect v = get_r(lh, lrVisible), rv = get_r(lh, lrRView), d = get_r(lh, lrDataBounds);
    Point cs = get_pt(L(lh) + lrCellSize);
    for (int16_t y = v.top; y < v.bottom; y++)
        for (int16_t x = v.left; x < v.right; x++) {
            Cell c = { y, x };
            Rect r = cell_rect(lh, c);
            if (only && !RectInRgn(&r, only))
                continue;
            if (valid(lh, c)) {
                ldef(lh, lDrawMsg, sel_of(lh, index_of(lh, c)) && active(lh), &r, c);
            } else {
                EraseRect(&r);
            }
        }
    /* below and right of the last cells */
    int16_t bottom = (int16_t)(rv.top + (d.bottom - v.top) * cs.v), right = (int16_t)(rv.left + (d.right - v.left) * cs.h);
    if (bottom < rv.bottom) {
        Rect e = { bottom, rv.left, rv.bottom, rv.right };
        EraseRect(&e);
    }
    if (right < rv.right) {
        Rect e = { rv.top, right, rv.bottom, rv.right };
        EraseRect(&e);
    }
    end(&s);
}

/* ---- scrolling ---- */
static int full_rows(ListHandle lh)
{
    Rect rv = get_r(lh, lrRView);
    Point cs = get_pt(L(lh) + lrCellSize);
    return cs.v > 0 ? (rv.bottom - rv.top) / cs.v : 0;
}

static int full_cols(ListHandle lh)
{
    Rect rv = get_r(lh, lrRView);
    Point cs = get_pt(L(lh) + lrCellSize);
    return cs.h > 0 ? (rv.right - rv.left) / cs.h : 0;
}

/* visible from its top-left: as many cells as rView shows, partly too */
static void set_visible(ListHandle lh, int top, int left)
{
    Rect rv = get_r(lh, lrRView), d = get_r(lh, lrDataBounds);
    Point cs = get_pt(L(lh) + lrCellSize);
    int maxtop = d.bottom - full_rows(lh), maxleft = d.right - full_cols(lh);
    if (top > maxtop) top = maxtop;
    if (left > maxleft) left = maxleft;
    if (top < d.top) top = d.top;
    if (left < d.left) left = d.left;
    int nr = cs.v > 0 ? (rv.bottom - rv.top + cs.v - 1) / cs.v : 0;
    int nc = cs.h > 0 ? (rv.right - rv.left + cs.h - 1) / cs.h : 0;
    Rect v = { (int16_t)top, (int16_t)left, (int16_t)(top + nr), (int16_t)(left + nc) };
    put_r(lh, lrVisible, &v);
}

static void update_bars(ListHandle lh)
{
    Rect v = get_r(lh, lrVisible), d = get_r(lh, lrDataBounds);
    ControlHandle vs = rd32(L(lh) + lrVScroll), hs = rd32(L(lh) + lrHScroll);
    GrafPtr save;
    GetPort(&save);
    if (rd32(L(lh) + lrPort))
        SetPort(rd32(L(lh) + lrPort));
    if (vs) {
        int mx = d.bottom - d.top - full_rows(lh);
        SetControlMaximum(vs, (int16_t)(mx > 0 ? mx : 0));
        SetControlValue(vs, (int16_t)(v.top - d.top));
        if (drawing(lh))
            HiliteControl(vs, active(lh) && mx > 0 ? 0 : 255);
    }
    if (hs) {
        int mx = d.right - d.left - full_cols(lh);
        SetControlMaximum(hs, (int16_t)(mx > 0 ? mx : 0));
        SetControlValue(hs, (int16_t)(v.left - d.left));
        if (drawing(lh))
            HiliteControl(hs, active(lh) && mx > 0 ? 0 : 255);
    }
    SetPort(save);
}

static void scroll_to(ListHandle lh, int top, int left)
{
    Rect before = get_r(lh, lrVisible);
    set_visible(lh, top, left);
    Rect after = get_r(lh, lrVisible);
    update_bars(lh);
    if (!EqualRect(&before, &after))
        draw_all(lh, 0);
}

void LScroll(int16_t dCols, int16_t dRows, ListHandle lh)
{
    if (!lh)
        return;
    Rect v = get_r(lh, lrVisible);
    scroll_to(lh, v.top + dRows, v.left + dCols);
}

void LAutoScroll(ListHandle lh)
{
    Cell c = { 0, 0 };
    Rect d = get_r(lh, lrDataBounds);
    c = (Cell){ d.top, d.left };
    if (!LGetSelect(true, &c, lh) || is_visible(lh, c))
        return;
    scroll_to(lh, c.v, c.h);
}

/* ---- creating ---- */
static void layout_bars(ListHandle lh)
{
    Rect rv = get_r(lh, lrRView);
    bool grow = (rd8(L(lh) + lrListFlags) & 0x20) != 0;
    ControlHandle vs = rd32(L(lh) + lrVScroll), hs = rd32(L(lh) + lrHScroll);
    if (vs) {
        MoveControl(vs, rv.right, (int16_t)(rv.top - 1));
        SizeControl(vs, 16, (int16_t)(rv.bottom - rv.top + 2 - (grow || hs ? 15 : 0)));
    }
    if (hs) {
        MoveControl(hs, (int16_t)(rv.left - 1), rv.bottom);
        SizeControl(hs, (int16_t)(rv.right - rv.left + 2 - (grow || vs ? 15 : 0)), 16);
    }
}

ListHandle LNew(const Rect *rView, const ListBounds *db, Point cSize, int16_t theProc, WindowPtr w, bool drawIt,
                bool hasGrow, bool scrollHoriz, bool scrollVert)
{
    int nr = db->bottom - db->top, nc = db->right - db->left;
    if (nr < 0 || nc < 0 || (int64_t)nr * nc > 16000)
        return 0;
    int n = nr * nc;
    ListHandle lh = NewHandleClear(lrCellArray + 2 * (n + 1));
    Handle data = NewHandle(0);
    if (!lh || !data) {
        if (lh) DisposeHandle(lh);
        if (data) DisposeHandle(data);
        return 0;
    }
    uint32_t p = L(lh);
    wr_rect(p + lrRView, rView);
    wr32(p + lrPort, w);
    wr_rect(p + lrDataBounds, db);
    wr32(p + lrCells, data);
    wr16(p + lrMaxIndex, (uint16_t)(2 * n));
    wr8(p + lrLActive, 1);
    wr8(p + lrListFlags, (uint8_t)((drawIt ? 0 : lDrawingModeOff) | (hasGrow ? 0x20 : 0) |
                                   (scrollVert ? lDoVAutoscroll : 0) | (scrollHoriz ? lDoHAutoscroll : 0)));
    Cell none = { -1, -1 };
    put_pt(p + lrLastClick, none);
    if (theProc && hooks.ldef) {
        Handle def = GetResource(FOUR_CC('L', 'D', 'E', 'F'), theProc);
        if (def) {
            HLock(def);
            wr32(L(lh) + lrListDefProc, def);
        }
    }
    GrafPtr save;
    GetPort(&save);
    if (w)
        SetPort(w);
    if (cSize.v <= 0) {                         /* the default: the port font's line height */
        FontInfo fi;
        GetFontInfo(&fi);
        cSize.v = (int16_t)(fi.ascent + fi.descent + fi.leading);
    }
    if (cSize.h <= 0)
        cSize.h = (int16_t)((rView->right - rView->left) / (nc > 0 ? nc : 1));
    put_pt(L(lh) + lrCellSize, cSize);
    Rect zero = { 0, 0, 0, 0 };
    ldef(lh, lInitMsg, false, &zero, (Cell){ 0, 0 });
    set_visible(lh, db->top, db->left);
    if (w) {
        Rect b = { 0, 0, 16, 16 };
        if (scrollVert)
            wr32(L(lh) + lrVScroll, NewControl(w, &b, (const uint8_t *)"", drawIt, 0, 0, 0, 16, (int32_t)lh));
        if (scrollHoriz)
            wr32(L(lh) + lrHScroll, NewControl(w, &b, (const uint8_t *)"", drawIt, 0, 0, 0, 16, (int32_t)lh));
        layout_bars(lh);
        update_bars(lh);
    }
    SetPort(save);
    if (drawIt)
        draw_all(lh, 0);
    return lh;
}

void LDispose(ListHandle lh)
{
    if (!lh || !L(lh))
        return;
    Rect zero = { 0, 0, 0, 0 };
    ldef(lh, lCloseMsg, false, &zero, (Cell){ 0, 0 });
    ControlHandle vs = rd32(L(lh) + lrVScroll), hs = rd32(L(lh) + lrHScroll);
    if (vs) DisposeControl(vs);
    if (hs) DisposeControl(hs);
    if (cells(lh))
        DisposeHandle(cells(lh));
    DisposeHandle(lh);
}

/* ---- changing the shape: rebuild the cells from the old ones ----
 * `from(i)`: the old index of new cell i, or -1 for an empty new cell. */
struct shape { int nr, nc; int ar, ac, cnt; bool rows_op, del; };

static int old_index(const struct shape *s, int onr, int onc, int r, int c)
{
    (void)onr;
    if (s->rows_op) {
        if (s->del) { if (r >= s->ar) r += s->cnt; }
        else if (r >= s->ar && r < s->ar + s->cnt) return -1;
        else if (r >= s->ar + s->cnt) r -= s->cnt;
    } else {
        if (s->del) { if (c >= s->ac) c += s->cnt; }
        else if (c >= s->ac && c < s->ac + s->cnt) return -1;
        else if (c >= s->ac + s->cnt) c -= s->cnt;
    }
    return r * onc + c;
}

static bool reshape(ListHandle lh, const struct shape *s, Rect newbounds)
{
    int onr = rows(lh), onc = cols(lh), on = ncells(lh);
    int nn = s->nr > 0 && s->nc > 0 ? s->nr * s->nc : 0;
    Handle ch = cells(lh);
    int total = on ? off_of(lh, on) : 0;
    uint8_t *olddata = qd_alloc((size_t)total + 1);
    uint16_t *oldarr = qd_alloc(sizeof(uint16_t) * (size_t)(on + 1));
    if (!olddata || !oldarr) {
        qd_free(olddata);
        qd_free(oldarr);
        return false;
    }
    if (total)
        memcpy(olddata, G(deref(ch)), (size_t)total);
    for (int i = 0; i <= on; i++)
        oldarr[i] = rd16(arr(lh, i));
    /* the new size of the data */
    int ntotal = 0;
    for (int i = 0; i < nn; i++) {
        int o = old_index(s, onr, onc, i / s->nc, i % s->nc);
        if (o >= 0)
            ntotal += (oldarr[o + 1] & 0x7fff) - (oldarr[o] & 0x7fff);
    }
    SetHandleSize(lh, lrCellArray + 2 * (nn + 1));
    if (MemError()) {
        qd_free(olddata);
        qd_free(oldarr);
        return false;
    }
    SetHandleSize(ch, ntotal);
    uint8_t *nd = G(deref(ch));
    int at = 0;
    for (int i = 0; i < nn; i++) {
        int o = old_index(s, onr, onc, i / s->nc, i % s->nc);
        uint16_t flag = 0;
        if (o >= 0) {
            int a = oldarr[o] & 0x7fff, b = oldarr[o + 1] & 0x7fff;
            memcpy(nd + at, olddata + a, (size_t)(b - a));
            flag = oldarr[o] & 0x8000;
            wr16(arr(lh, i), (uint16_t)(at | flag));
            at += b - a;
        } else {
            wr16(arr(lh, i), (uint16_t)at);
        }
    }
    wr16(arr(lh, nn), (uint16_t)at);
    wr16(L(lh) + lrMaxIndex, (uint16_t)(2 * nn));
    put_r(lh, lrDataBounds, &newbounds);
    qd_free(olddata);
    qd_free(oldarr);
    Rect v = get_r(lh, lrVisible);
    set_visible(lh, v.top, v.left);
    update_bars(lh);
    draw_all(lh, 0);
    return true;
}

int16_t LAddRow(int16_t count, int16_t rowNum, ListHandle lh)
{
    Rect d = get_r(lh, lrDataBounds);
    if (rowNum < d.top) rowNum = d.top;
    if (rowNum > d.bottom) rowNum = d.bottom;
    if (count <= 0 || (int64_t)(rows(lh) + count) * (cols(lh) > 0 ? cols(lh) : 1) > 16000)
        return rowNum;
    struct shape s = { rows(lh) + count, cols(lh), rowNum - d.top, 0, count, true, false };
    Rect nb = d;
    nb.bottom = (int16_t)(nb.bottom + count);
    reshape(lh, &s, nb);
    return rowNum;
}

int16_t LAddColumn(int16_t count, int16_t colNum, ListHandle lh)
{
    Rect d = get_r(lh, lrDataBounds);
    if (colNum < d.left) colNum = d.left;
    if (colNum > d.right) colNum = d.right;
    if (count <= 0 || (int64_t)(cols(lh) + count) * (rows(lh) > 0 ? rows(lh) : 1) > 16000)
        return colNum;
    struct shape s = { rows(lh), cols(lh) + count, 0, colNum - d.left, count, false, false };
    Rect nb = d;
    nb.right = (int16_t)(nb.right + count);
    reshape(lh, &s, nb);
    return colNum;
}

/* count 0 or rowNum outside the list: delete every row (as on the Mac) */
void LDelRow(int16_t count, int16_t rowNum, ListHandle lh)
{
    Rect d = get_r(lh, lrDataBounds);
    if (count <= 0 || rowNum < d.top || rowNum >= d.bottom) {
        rowNum = d.top;
        count = (int16_t)rows(lh);
    }
    if (rowNum + count > d.bottom)
        count = (int16_t)(d.bottom - rowNum);
    struct shape s = { rows(lh) - count, cols(lh), rowNum - d.top, 0, count, true, true };
    Rect nb = d;
    nb.bottom = (int16_t)(nb.bottom - count);
    reshape(lh, &s, nb);
}

void LDelColumn(int16_t count, int16_t colNum, ListHandle lh)
{
    Rect d = get_r(lh, lrDataBounds);
    if (count <= 0 || colNum < d.left || colNum >= d.right) {
        colNum = d.left;
        count = (int16_t)cols(lh);
    }
    if (colNum + count > d.right)
        count = (int16_t)(d.right - colNum);
    struct shape s = { rows(lh), cols(lh) - count, 0, colNum - d.left, count, false, true };
    Rect nb = d;
    nb.right = (int16_t)(nb.right - count);
    reshape(lh, &s, nb);
}

/* ---- cell data ---- */
/* Replace bytes [keep, end) of cell i's data with n bytes from p (guest). */
static void put_data(ListHandle lh, int i, int keep, Ptr p, int n)
{
    int a = off_of(lh, i), b = off_of(lh, i + 1), cn = ncells(lh);
    int total = off_of(lh, cn);
    int oldlen = b - a - keep;
    int delta = n - oldlen;
    if (n < 0 || total + delta > 32767)
        return;
    Handle ch = cells(lh);
    uint8_t tmp[256];
    uint8_t *big = NULL;
    const uint8_t *src = NULL;
    if (n) {                                    /* the source may be inside the cells */
        big = n > (int)sizeof tmp ? qd_alloc((size_t)n) : tmp;
        if (!big)
            return;
        memcpy(big, G(p), (size_t)n);
        src = big;
    }
    if (delta > 0) {
        SetHandleSize(ch, total + delta);
        if (MemError()) {
            if (big != tmp) qd_free(big);
            return;
        }
    }
    uint8_t *d = G(deref(ch));
    memmove(d + b + delta, d + b, (size_t)(total - b));
    if (n)
        memcpy(d + a + keep, src, (size_t)n);
    if (delta < 0)
        SetHandleSize(ch, total + delta);
    for (int k = i + 1; k <= cn; k++) {
        uint16_t v = rd16(arr(lh, k));
        wr16(arr(lh, k), (uint16_t)((v & 0x8000) | ((v & 0x7fff) + delta)));
    }
    if (big && big != tmp)
        qd_free(big);
}

void LSetCell(Ptr dataPtr, int16_t dataLen, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c))
        return;
    put_data(lh, index_of(lh, c), 0, dataPtr, dataLen > 0 ? dataLen : 0);
    draw_cell(lh, c);
}

void LAddToCell(Ptr dataPtr, int16_t dataLen, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c) || dataLen <= 0)
        return;
    int i = index_of(lh, c);
    put_data(lh, i, off_of(lh, i + 1) - off_of(lh, i), dataPtr, dataLen);
    draw_cell(lh, c);
}

void LClrCell(Cell c, ListHandle lh) { LSetCell(0, 0, c, lh); }

void LGetCell(Ptr dataPtr, int16_t *dataLen, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c)) {
        *dataLen = 0;
        return;
    }
    int i = index_of(lh, c), a = off_of(lh, i), n = off_of(lh, i + 1) - a;
    if (n > *dataLen)
        n = *dataLen > 0 ? *dataLen : 0;
    if (n)
        memmove(G(dataPtr), G(deref(cells(lh))) + a, (size_t)n);
    *dataLen = (int16_t)n;
}

void LGetCellDataLocation(int16_t *offset, int16_t *len, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c)) {
        *offset = *len = -1;
        return;
    }
    int i = index_of(lh, c);
    *offset = (int16_t)off_of(lh, i);
    *len = (int16_t)(off_of(lh, i + 1) - *offset);
}

/* ---- selection and cells ---- */
bool LGetSelect(bool next, Cell *c, ListHandle lh)
{
    if (!lh)
        return false;
    if (!next)
        return valid(lh, *c) && sel_of(lh, index_of(lh, *c));
    Rect d = get_r(lh, lrDataBounds);
    Cell s = *c;
    if (s.v < d.top || s.h < d.left) {          /* from the first cell */
        if (s.v < d.top) s.v = d.top;
        if (s.h < d.left) s.h = d.left;
    }
    if (s.h >= d.right) { s.h = d.left; s.v++; }
    if (!valid(lh, s))
        return false;
    int n = ncells(lh);
    for (int i = index_of(lh, s); i < n; i++)
        if (sel_of(lh, i)) {
            *c = cell_of(lh, i);
            return true;
        }
    return false;
}

void LSetSelect(bool setIt, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c))
        return;
    int i = index_of(lh, c);
    if (sel_of(lh, i) == setIt)
        return;
    set_sel(lh, i, setIt);
    draw_cell(lh, c);
}

bool LNextCell(bool hNext, bool vNext, Cell *c, ListHandle lh)
{
    if (!lh)
        return false;
    Rect d = get_r(lh, lrDataBounds);
    Cell n = *c;
    if (hNext) {
        if (n.h + 1 < d.right) {
            n.h++;
        } else if (vNext && n.v + 1 < d.bottom) {
            n.h = d.left;
            n.v++;
        } else {
            return false;
        }
    } else if (vNext) {
        if (n.v + 1 >= d.bottom)
            return false;
        n.v++;
    } else {
        return false;
    }
    *c = n;
    return true;
}

void LRect(Rect *r, Cell c, ListHandle lh)
{
    if (!lh || !valid(lh, c)) {
        *r = (Rect){ 0, 0, 0, 0 };
        return;
    }
    *r = cell_rect(lh, c);
}

static uint8_t fold(uint8_t ch) { return ch >= 'a' && ch <= 'z' ? (uint8_t)(ch - 32) : ch; }

/* the standard search: the cell's data equals the given data, ignoring case */
bool LSearch(Ptr dataPtr, int16_t dataLen, Ptr proc, Cell *c, ListHandle lh)
{
    if (!lh)
        return false;
    Rect d = get_r(lh, lrDataBounds);
    Cell s = *c;
    if (!valid(lh, s))
        s = (Cell){ d.top, d.left };
    int n = ncells(lh);
    for (int i = valid(lh, s) ? index_of(lh, s) : n; i < n; i++) {
        int a = off_of(lh, i), len = off_of(lh, i + 1) - a;
        Ptr cp = deref(cells(lh)) + (uint32_t)a;
        bool hit;
        if (proc && hooks.search) {
            hit = hooks.search(proc, dataPtr, cp, dataLen, (int16_t)len) == 0;
        } else {
            hit = len == dataLen;
            const uint8_t *x = G(dataPtr), *y = G(cp);
            for (int k = 0; hit && k < len; k++)
                hit = fold(x[k]) == fold(y[k]);
        }
        if (hit) {
            *c = cell_of(lh, i);
            return true;
        }
    }
    return false;
}

/* ---- size and drawing state ---- */
void LSize(int16_t width, int16_t height, ListHandle lh)
{
    if (!lh)
        return;
    Rect rv = get_r(lh, lrRView);
    rv.right = (int16_t)(rv.left + width);
    rv.bottom = (int16_t)(rv.top + height);
    put_r(lh, lrRView, &rv);
    Rect v = get_r(lh, lrVisible);
    set_visible(lh, v.top, v.left);
    GrafPtr save;
    GetPort(&save);
    if (rd32(L(lh) + lrPort))
        SetPort(rd32(L(lh) + lrPort));
    layout_bars(lh);
    SetPort(save);
    update_bars(lh);
}

void LCellSize(Point cSize, ListHandle lh)
{
    if (!lh)
        return;
    put_pt(L(lh) + lrCellSize, cSize);
    Rect v = get_r(lh, lrVisible);
    set_visible(lh, v.top, v.left);
    update_bars(lh);
}

void LSetDrawingMode(bool drawIt, ListHandle lh)
{
    if (!lh)
        return;
    uint8_t f = rd8(L(lh) + lrListFlags);
    wr8(L(lh) + lrListFlags, drawIt ? (uint8_t)(f & ~lDrawingModeOff) : (uint8_t)(f | lDrawingModeOff));
    if (drawIt)
        update_bars(lh);
}

void LDraw(Cell c, ListHandle lh) { if (lh) draw_cell(lh, c); }

void LUpdate(RgnHandle rgn, ListHandle lh)
{
    if (!lh)
        return;
    draw_all(lh, rgn);
    GrafPtr save;
    GetPort(&save);
    if (rd32(L(lh) + lrPort))
        SetPort(rd32(L(lh) + lrPort));
    ControlHandle bars[2] = { rd32(L(lh) + lrVScroll), rd32(L(lh) + lrHScroll) };
    for (int i = 0; i < 2; i++)
        if (bars[i] && drawing(lh)) {
            Rect b;
            GetControlBounds(bars[i], &b);
            if (!rgn || RectInRgn(&b, rgn))
                Draw1Control(bars[i]);
        }
    SetPort(save);
}

void LActivate(bool act, ListHandle lh)
{
    if (!lh || active(lh) == act)
        return;
    wr8(L(lh) + lrLActive, act ? 1 : 0);
    update_bars(lh);
    int n = ncells(lh);                         /* selected cells show only while active */
    for (int i = 0; i < n; i++)
        if (sel_of(lh, i))
            draw_cell(lh, cell_of(lh, i));
}

int32_t LLastClick(ListHandle lh)
{
    Point p = get_pt(L(lh) + lrLastClick);
    return (int32_t)((uint32_t)(uint16_t)p.v << 16 | (uint16_t)p.h);
}

/* ---- clicks ---- */
static ListHandle tracking;

static void bar_action(ControlHandle ch, int16_t part)
{
    ListHandle lh = tracking;
    if (!lh || !part)
        return;
    bool vert = ch == (ControlHandle)rd32(L(lh) + lrVScroll);
    int page = vert ? full_rows(lh) - 1 : full_cols(lh) - 1;
    if (page < 1) page = 1;
    int d = part == 20 ? -1 : part == 21 ? 1 : part == 22 ? -page : part == 23 ? page : 0;
    if (vert) LScroll(0, (int16_t)d, lh);
    else LScroll((int16_t)d, 0, lh);
}

static void select_only(ListHandle lh, Cell a, Cell b, bool rect)
{
    /* select the rectangle of cells between a and b (or just b), deselect others */
    int t = a.v < b.v ? a.v : b.v, bt = a.v < b.v ? b.v : a.v;
    int l = a.h < b.h ? a.h : b.h, r = a.h < b.h ? b.h : a.h;
    if (!rect) { t = bt = b.v; l = r = b.h; }
    int n = ncells(lh);
    for (int i = 0; i < n; i++) {
        Cell c = cell_of(lh, i);
        bool want = c.v >= t && c.v <= bt && c.h >= l && c.h <= r;
        LSetSelect(want, c, lh);
    }
}

bool LClick(Point pt, int16_t mods, ListHandle lh)
{
    if (!lh)
        return false;
    GrafPtr save;
    GetPort(&save);
    WindowPtr w = rd32(L(lh) + lrPort);
    if (w)
        SetPort(w);
    /* the scroll bars */
    ControlHandle bars[2] = { rd32(L(lh) + lrVScroll), rd32(L(lh) + lrHScroll) };
    for (int i = 0; i < 2; i++) {
        if (!bars[i])
            continue;
        int16_t part = TestControl(bars[i], pt);
        if (!part)
            continue;
        tracking = lh;
        if (part == 129) {                      /* the thumb */
            if (TrackControl(bars[i], pt, NULL)) {
                Rect d = get_r(lh, lrDataBounds), v = get_r(lh, lrVisible);
                int val = GetControlValue(bars[i]);
                if (i == 0) scroll_to(lh, d.top + val, v.left);
                else scroll_to(lh, v.top, d.left + val);
            }
        } else {
            TrackControl(bars[i], pt, bar_action);
        }
        tracking = 0;
        SetPort(save);
        return false;
    }
    Rect rv = get_r(lh, lrRView);
    if (!PtInRect(pt, &rv)) {
        SetPort(save);
        return false;
    }
    uint8_t flags = rd8(L(lh) + lrSelFlags);
    Point cs = get_pt(L(lh) + lrCellSize);
    Rect v = get_r(lh, lrVisible);
    #define CELL_AT(p) ((Cell){ (int16_t)(v.top + ((p).v - rv.top) / (cs.v > 0 ? cs.v : 1)), \
                                (int16_t)(v.left + ((p).h - rv.left) / (cs.h > 0 ? cs.h : 1)) })
    Cell first = CELL_AT(pt);
    bool shift = (mods & shiftKey) && !(flags & lNoExtend) && !(flags & lOnlyOne);
    bool cmd = (mods & cmdKey) && !(flags & lNoDisjoint) && !(flags & lOnlyOne);
    bool sense = true;
    Cell anchor = first;
    if (!valid(lh, first)) {
        if (!shift && !cmd && !(flags & lNoNilHilite)) {
            int n = ncells(lh);                 /* a click below the cells deselects */
            for (int i = 0; i < n; i++)
                LSetSelect(false, cell_of(lh, i), lh);
        }
    } else if (cmd) {
        sense = !sel_of(lh, index_of(lh, first));
        LSetSelect(sense, first, lh);
    } else if (shift) {
        Rect d = get_r(lh, lrDataBounds);
        Cell s = { d.top, d.left };
        if (LGetSelect(true, &s, lh))
            anchor = s;
        select_only(lh, anchor, first, !(flags & lNoRect));
    } else {
        select_only(lh, first, first, false);
    }
    Cell last = first;
    bool up = false;
    do {                                        /* until the button is released */
        EventRecord e;
        up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point m;
        if (up) {                               /* where the button came up, not where it is now */
            m = e.where;
            GlobalToLocal(&m);
        } else {
            GetMouse(&m);
        }
        put_pt(L(lh) + lrMouseLoc, m);
        Ptr loop = rd32(L(lh) + lrClikLoop);
        if (loop && hooks.click_loop && !hooks.click_loop(loop))
            break;
        /* scrolling when the mouse is outside rView */
        uint8_t lf = rd8(L(lh) + lrListFlags);
        if ((lf & lDoVAutoscroll) && m.v < rv.top) LScroll(0, -1, lh);
        else if ((lf & lDoVAutoscroll) && m.v >= rv.bottom) LScroll(0, 1, lh);
        if ((lf & lDoHAutoscroll) && m.h < rv.left) LScroll(-1, 0, lh);
        else if ((lf & lDoHAutoscroll) && m.h >= rv.right) LScroll(1, 0, lh);
        v = get_r(lh, lrVisible);
        if (m.v < rv.top) m.v = rv.top;
        if (m.v >= rv.bottom) m.v = (int16_t)(rv.bottom - 1);
        if (m.h < rv.left) m.h = rv.left;
        if (m.h >= rv.right) m.h = (int16_t)(rv.right - 1);
        Cell c = CELL_AT(m);
        Rect d = get_r(lh, lrDataBounds);
        if (c.v >= d.bottom) c.v = (int16_t)(d.bottom - 1);
        if (c.h >= d.right) c.h = (int16_t)(d.right - 1);
        if (!valid(lh, c) || !valid(lh, first) || (c.v == last.v && c.h == last.h))
            continue;
        last = c;
        if (flags & lOnlyOne)
            select_only(lh, c, c, false);
        else if (cmd)
            LSetSelect(sense, c, lh);
        else
            select_only(lh, anchor, c, !(flags & lNoRect));
    } while (!up);
    #undef CELL_AT
    /* a double-click: the same cell again, soon enough */
    Cell prev = get_pt(L(lh) + lrLastClick);
    uint32_t now = TickCount();
    bool dbl = valid(lh, first) && prev.v == last.v && prev.h == last.h &&
               now - rd32(L(lh) + lrClikTime) <= GetDblTime();
    put_pt(L(lh) + lrLastClick, valid(lh, last) ? last : (Cell){ -1, -1 });
    wr32(L(lh) + lrClikTime, now);
    put_pt(L(lh) + lrClikLoc, pt);
    SetPort(save);
    return dbl;
}
