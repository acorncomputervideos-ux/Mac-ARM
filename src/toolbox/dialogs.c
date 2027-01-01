/*
 * Dialog Manager - original implementation (see dialogs.h).
 */
#include "toolbox/dialogs.h"
#include "toolbox/sound.h"
#include "toolbox/menus.h"
#include "toolbox/fonts.h"
#include "toolbox/qdint.h"
#include "toolbox/picture.h"
#include "toolbox/resource.h"
#include "kprintf.h"

struct dm_hooks dm_hooks;

#include "toolbox/theme.h"
#define HIDDEN    8192                      /* HideDialogItem moves items right by 16384 */

static uint8_t params[4][256];

/* per-dialog native state */
#define MAXDLG 16
#define MAXUSER 16
static struct dext {
    DialogPtr d;
    int16_t cancel;
    int16_t icon;                           /* alert icon, or -1 */
    struct { int16_t item; UserItemProcPtr fn; } user[MAXUSER];
} ext[MAXDLG];

static struct dext *ext_of(DialogPtr d)
{
    for (int i = 0; i < MAXDLG; i++)
        if (ext[i].d == d)
            return &ext[i];
    return NULL;
}

bool IsDialogWindow(WindowPtr w) { return w && ext_of(w); }

/* ---- the item list ---- */
static Handle items_of(DialogPtr d) { return rd32(d + dItems); }
int16_t CountDITL(DialogPtr d) { Handle h = items_of(d); return h ? (int16_t)(rd16(deref(h)) + 1) : 0; }

/* Offset of item n (1-based) within the item list. */
static uint32_t item_off(DialogPtr d, int n)
{
    if (n < 1 || n > CountDITL(d))
        return 0;
    uint32_t b = deref(items_of(d)), off = 2;
    for (int i = 1; i < n; i++) {
        uint32_t len = rd8(b + off + 13);
        off += 14 + len + (len & 1);
    }
    return off;
}

static uint32_t item_addr(DialogPtr d, int n) { uint32_t o = item_off(d, n); return o ? deref(items_of(d)) + o : 0; }
static int item_type(DialogPtr d, int n) { uint32_t a = item_addr(d, n); return a ? rd8(a + 12) : 0; }
static Handle item_handle(DialogPtr d, int n) { uint32_t a = item_addr(d, n); return a ? rd32(a) : 0; }
static void item_rect(DialogPtr d, int n, Rect *r) { uint32_t a = item_addr(d, n); if (a) rd_rect(a + 4, r); }
static bool hidden(const Rect *r) { return r->left >= HIDDEN; }
static bool enabled(DialogPtr d, int n) { return !(item_type(d, n) & itemDisable); }

/* ---- drawing helpers ---- */
static void color(uint32_t rgb)
{
    RGBColor k = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&k);
}

static void back(uint32_t rgb)
{
    RGBColor k = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBBackColor(&k);
}

static void fill(int l, int t, int r, int b, uint32_t rgb)
{
    Rect x = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    color(rgb);
    PaintRect(&x);
}

static TEHandle te_of(DialogPtr d) { return rd32(d + dTextH); }
static int cur_field(DialogPtr d) { return (int16_t)rd16(d + dEditField) + 1; }   /* item number, 0: none */

/* TextEdit erases with the port's background: white inside edit fields. */
#define WITH_WHITE(d, stmt) do { GrafPtr _s; GetPort(&_s); SetPort(d); back(0xffffff); color(0); stmt; back(C_PLAT); SetPort(_s); } while (0)

/* Text with ^0..^3 replaced by the ParamText strings. */
static int expand(const uint8_t *src, int n, uint8_t *out, int cap)
{
    int k = 0;
    for (int i = 0; i < n && k < cap; i++) {
        if (src[i] == '^' && i + 1 < n && src[i + 1] >= '0' && src[i + 1] <= '3') {
            const uint8_t *p = params[src[++i] - '0'];
            for (int j = 0; j < p[0] && k < cap; j++)
                out[k++] = p[1 + j];
        } else {
            out[k++] = src[i];
        }
    }
    return k;
}

/* ---- alert icons (Ninefold's own drawings) ---- */
static void draw_builtin_icon(int which, const Rect *r)
{
    int l = r->left, t = r->top;
    if (which == kStopIcon) {               /* a red octagon with a white bar */
        PolyHandle p = OpenPoly();
        MoveTo((int16_t)(l + 9), (int16_t)t);
        LineTo((int16_t)(l + 22), (int16_t)t);
        LineTo((int16_t)(l + 31), (int16_t)(t + 9));
        LineTo((int16_t)(l + 31), (int16_t)(t + 22));
        LineTo((int16_t)(l + 22), (int16_t)(t + 31));
        LineTo((int16_t)(l + 9), (int16_t)(t + 31));
        LineTo((int16_t)l, (int16_t)(t + 22));
        LineTo((int16_t)l, (int16_t)(t + 9));
        LineTo((int16_t)(l + 9), (int16_t)t);
        ClosePoly();
        color(0xcc2222);
        PaintPoly(p);
        color(0x000000);
        FramePoly(p);
        KillPoly(p);
        fill(l + 7, t + 13, l + 25, t + 19, 0xffffff);
    } else if (which == kNoteIcon) {        /* a blue disc with a white "i" */
        Rect o = { (int16_t)t, (int16_t)l, (int16_t)(t + 32), (int16_t)(l + 32) };
        color(0x3366cc);
        PaintOval(&o);
        color(0x000000);
        FrameOval(&o);
        fill(l + 14, t + 7, l + 18, t + 11, 0xffffff);
        fill(l + 14, t + 13, l + 18, t + 26, 0xffffff);
    } else {                                /* a yellow triangle with a black "!" */
        PolyHandle p = OpenPoly();
        MoveTo((int16_t)(l + 16), (int16_t)(t + 1));
        LineTo((int16_t)(l + 31), (int16_t)(t + 30));
        LineTo((int16_t)l, (int16_t)(t + 30));
        LineTo((int16_t)(l + 16), (int16_t)(t + 1));
        ClosePoly();
        color(0xffcc00);
        PaintPoly(p);
        color(0x000000);
        FramePoly(p);
        KillPoly(p);
        fill(l + 14, t + 10, l + 18, t + 21, 0x000000);
        fill(l + 14, t + 23, l + 18, t + 27, 0x000000);
    }
}

void PlotIcon(const Rect *r, Handle icon)
{
    if (!icon || GetHandleSize(icon) < 128)
        return;
    Ptr bm = NewPtrClear(14);
    if (!bm)
        return;
    wr32(bm, deref(icon));
    wr16(bm + 4, 4);
    wr_rect(bm + 6, &(Rect){ 0, 0, 32, 32 });
    GrafPtr port;
    GetPort(&port);
    Rect src = { 0, 0, 32, 32 };
    color(0x000000);
    CopyBits(bm, port + gpPortBits, &src, r, srcOr, 0);
    DisposePtr(bm);
}

/* ---- drawing items ---- */
static void field_text(DialogPtr d, int n, const Rect *r)
{
    Handle h = item_handle(d, n);
    int len = h ? (int)GetHandleSize(h) : 0;
    uint8_t *copy = qd_alloc((size_t)len + 1);
    if (!copy)
        return;
    if (len)
        memcpy(copy, G(deref(h)), (size_t)len);
    WITH_WHITE(d, TETextBox(copy, len, r, teFlushDefault));
    qd_free(copy);
}

static void draw_item(DialogPtr d, int n)
{
    Rect r;
    item_rect(d, n, &r);
    if (hidden(&r))
        return;
    int type = item_type(d, n) & ~itemDisable;
    Handle h = item_handle(d, n);
    switch (type & ~3) {
    case ctrlItem:
        Draw1Control(h);
        break;
    case statText: {
        int len = h ? (int)GetHandleSize(h) : 0;
        uint8_t raw[256], out[1024];
        if (len > 255)
            len = 255;
        if (len)
            memcpy(raw, G(deref(h)), (size_t)len);
        int k = expand(raw, len, out, (int)sizeof out);
        color(0x000000);
        TETextBox(out, k, &r, teFlushDefault);
        break;
    }
    case editText: {
        Rect f = r;
        InsetRect(&f, -3, -3);
        if (!theme_flat()) {                /* inset bevel */
            fill(f.left, f.top, f.right - 1, f.top + 1, C_PLAT_DK);
            fill(f.left, f.top, f.left + 1, f.bottom - 1, C_PLAT_DK);
        }
        fill(f.left + 1, f.bottom - 1, f.right, f.bottom, 0xffffff);
        fill(f.right - 1, f.top + 1, f.right, f.bottom, 0xffffff);
        InsetRect(&f, 1, 1);
        color(PORCELAIN ? n == cur_field(d) ? C_HILITE : GEL_LINE : 0x000000);
        FrameRect(&f);
        InsetRect(&f, 1, 1);
        fill(f.left, f.top, f.right, f.bottom, 0xffffff);
        if (n == cur_field(d) && te_of(d))
            WITH_WHITE(d, TEUpdate(&r, te_of(d)));
        else
            field_text(d, n, &r);
        break;
    }
    case iconItem:
        if (h)
            PlotIcon(&r, h);
        else if (!dm_hooks.draw_icon || !dm_hooks.draw_icon((int16_t)rd16(item_addr(d, n) + 14), &r))
            draw_builtin_icon(rd16(item_addr(d, n) + 14), &r);
        break;
    case picItem:
        if (h) {
            DrawPicture(h, &r);
        } else {                            /* no such 'PICT': a frame where it goes */
            color(C_PLAT_DK);
            FrameRect(&r);
        }
        break;
    default: {                              /* user item */
        struct dext *x = ext_of(d);
        for (int i = 0; x && i < MAXUSER; i++)
            if (x->user[i].fn && x->user[i].item == n)
                x->user[i].fn(d, (int16_t)n);
        break;
    }
    }
}

void DrawDialog(DialogPtr d)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(d);
    struct dext *x = ext_of(d);
    if (x && x->icon >= 0)
        draw_builtin_icon(x->icon, &(Rect){ 10, 20, 42, 52 });
    for (int n = 1; n <= CountDITL(d); n++)
        draw_item(d, n);
    back(C_PLAT);
    color(0x000000);
    SetPort(save);
}

void UpdateDialog(DialogPtr d, RgnHandle rgn)
{
    (void)rgn;                              /* the visible region limits the drawing */
    DrawDialog(d);
}

/* Make item n the current edit field: on the Mac, its text handle becomes
 * TextEdit's hText, so the item's text is always up to date. */
static void use_field_text(DialogPtr d, int n)
{
    TEHandle te = te_of(d);
    Handle th = rd32(deref(te) + teHText), ih = item_handle(d, n);
    if (th != ih && cur_field(d) == 0)
        DisposeHandle(th);                  /* TENew's own, empty, handle */
    wr16(d + dEditField, (uint16_t)(n - 1));
    Rect r;
    item_rect(d, n, &r);
    wr_rect(deref(te) + teDestRect, &r);
    wr_rect(deref(te) + teViewRect, &r);
    wr32(deref(te) + teHText, ih);
    wr16(deref(te) + teLength, (uint16_t)GetHandleSize(ih));
    TECalText(te);
}

/* ---- creating ---- */
static int16_t ctrl_proc(int type)
{
    switch (type & 3) {
    case chkCtrl: return checkBoxProc;
    case radCtrl: return radioButProc;
    default:      return pushButProc;
    }
}

static DialogPtr new_dialog(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible, int16_t procID,
                            WindowPtr behind, bool goAway, int32_t refCon, Handle items, bool col)
{
    struct dext *x = ext_of(0);
    if (!x)
        return 0;
    if (!storage)
        storage = NewPtrClear(kDialogRecordSize);
    if (!storage)
        return 0;
    DialogPtr d = col ? NewCWindow(storage, bounds, title, false, procID, behind, goAway, refCon)
                      : NewWindow(storage, bounds, title, false, procID, behind, goAway, refCon);
    if (!d)
        return 0;
    memset(x, 0, sizeof *x);
    x->d = d;
    x->icon = -1;
    wr16(d + wWindowKind, dialogKind);
    wr32(d + dItems, items);
    wr16(d + dEditField, 0xffff);
    wr16(d + dADefItem, 1);
    GrafPtr save;
    GetPort(&save);
    SetPort(d);
    back(C_PLAT);
    TextFont(systemFont);
    TextSize(12);
    /* make the items: controls, text handles, icons */
    for (int n = 1; n <= CountDITL(d); n++) {
        uint32_t a = item_addr(d, n);
        int type = rd8(a + 12) & ~itemDisable, len = rd8(a + 13);
        Rect r;
        rd_rect(a + 4, &r);
        Handle h = 0;
        if ((type & ~3) == ctrlItem) {
            if ((type & 3) == resCtrl) {
                h = GetNewControl((int16_t)rd16(item_addr(d, n) + 14), d);
                if (h) {
                    wr8(deref(h) + contrlVis, 0);
                    wr_rect(deref(h) + contrlRect, &r);
                    wr8(deref(h) + contrlVis, 255);
                }
            } else {
                uint8_t t[256];
                t[0] = (uint8_t)len;
                memcpy(t + 1, G(item_addr(d, n) + 14), (size_t)len);
                h = NewControl(d, &r, t, true, 0, 0, 1, ctrl_proc(type), 0);
            }
        } else if (type == statText || type == editText) {
            h = NewHandle(len);
            if (h && len)
                memcpy(G(deref(h)), G(item_addr(d, n) + 14), (size_t)len);
        } else if (type == iconItem && len >= 2) {
            h = GetResource(FOUR_CC('I', 'C', 'O', 'N'), (int16_t)rd16(item_addr(d, n) + 14));
        } else if (type == picItem && len >= 2) {
            h = GetPicture((int16_t)rd16(item_addr(d, n) + 14));
        }
        wr32(item_addr(d, n), h);
        if (type == editText && !rd32(d + dTextH)) {     /* the first edit field gets the caret */
            TEHandle te = TENew(&r, &r);
            wr32(d + dTextH, te);
            use_field_text(d, n);
            TESetSelect(0, 32767, te);
        }
    }
    if (te_of(d))
        TEActivate(te_of(d));
    SetPort(save);
    /* default button ring */
    if (CountDITL(d) >= 1 && (item_type(d, 1) & ~itemDisable) == (ctrlItem | btnCtrl))
        SetDialogDefaultItem(d, 1);
    if (visible) {
        ShowWindow(d);
        SelectWindow(d);
    }
    return d;
}

DialogPtr NewColorDialog(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible, int16_t procID,
                         WindowPtr behind, bool goAway, int32_t refCon, Handle items)
{
    return new_dialog(storage, bounds, title, visible, procID, behind, goAway, refCon, items, true);
}

/* As on a Mac with Colour QuickDraw: NewDialog makes a basic GrafPort, and
 * GetNewDialog and alerts a colour one only if a 'dctb' / 'actb' (colour
 * table) of the same ID exists. RGB colours draw in either. */
DialogPtr NewDialog(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible, int16_t procID,
                    WindowPtr behind, bool goAway, int32_t refCon, Handle items)
{
    return new_dialog(storage, bounds, title, visible, procID, behind, goAway, refCon, items, false);
}

static bool has_res(ResType t, int16_t id)
{
    Size len;
    return res_bytes(t, id, &len) != NULL;
}

static Handle copy_ditl(int16_t id)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('D', 'I', 'T', 'L'), id, &len);
    return r ? NewHandleFrom(r, len) : 0;
}

/* Mac positioning words (centre / alert position on the main screen). */
static void position(uint16_t pos, Rect *b)
{
    if (pos != 0x280a && pos != 0x300a && pos != 0x700a)
        return;
    Rect s;
    GetRegionBounds(GetGrayRgn(), &s);
    int w = b->right - b->left, h = b->bottom - b->top;
    int left = (s.left + s.right - w) / 2;
    int top = pos == 0x280a ? (s.top + s.bottom - h) / 2 : s.top + (s.bottom - s.top - h) / 3;
    *b = (Rect){ (int16_t)top, (int16_t)left, (int16_t)(top + h), (int16_t)(left + w) };
}

DialogPtr GetNewDialog(int16_t id, Ptr storage, WindowPtr behind)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('D', 'L', 'O', 'G'), id, &len);
    /* boundsRect (8), procID (2), visible (1) + fill, goAway (1) + fill, refCon (4),
     * itemsID (2), title, then (word aligned) an optional positioning word */
    if (!r || len < 21 || len < 21 + r[20])
        return 0;
    Rect b = { (int16_t)be16(r), (int16_t)be16(r + 2), (int16_t)be16(r + 4), (int16_t)be16(r + 6) };
    int tl = r[20];
    int po = 21 + tl + ((21 + tl) & 1);
    if (len >= po + 2)
        position(be16(r + po), &b);
    uint8_t title[256];
    memcpy(title, r + 20, 1u + (size_t)tl);
    Handle items = copy_ditl((int16_t)be16(r + 18));
    if (!items)
        return 0;
    return new_dialog(storage, &b, title, r[10] != 0 || r[11] != 0, (int16_t)be16(r + 8), behind,
                      r[12] != 0 || r[13] != 0, (int32_t)be32(r + 14), items,
                      has_res(FOUR_CC('d', 'c', 't', 'b'), id));
}

void CloseDialog(DialogPtr d)
{
    struct dext *x = ext_of(d);
    if (x)
        x->d = 0;
    for (int n = 1; n <= CountDITL(d); n++) {
        int type = item_type(d, n) & ~itemDisable;
        Handle h = item_handle(d, n);
        if ((type == statText || type == editText) && h && !(te_of(d) && n == cur_field(d)))
            DisposeHandle(h);               /* the current field's text goes with TextEdit */
    }
    KillControls(d);
    TEDispose(te_of(d));
    wr32(d + dTextH, 0);
    CloseWindow(d);
    DisposeHandle(items_of(d));
    wr32(d + dItems, 0);
}

void DisposeDialog(DialogPtr d)
{
    CloseDialog(d);
    DisposePtr(d);
}

/* ---- items ---- */
void GetDialogItem(DialogPtr d, int16_t n, int16_t *type, Handle *h, Rect *box)
{
    uint32_t a = item_addr(d, n);
    if (!a) {
        if (type) *type = 0;
        if (h) *h = 0;
        return;
    }
    if (type) *type = rd8(a + 12);
    if (h) *h = rd32(a);
    if (box) rd_rect(a + 4, box);
}

void SetDialogItem(DialogPtr d, int16_t n, int16_t type, Handle h, const Rect *box)
{
    uint32_t a = item_addr(d, n);
    if (!a)
        return;
    wr8(a + 12, (uint8_t)type);
    wr32(a, h);
    if (box)
        wr_rect(a + 4, box);
}

void dm_set_user_item(DialogPtr d, int16_t item, UserItemProcPtr fn)
{
    struct dext *x = ext_of(d);
    if (!x)
        return;
    for (int i = 0; i < MAXUSER; i++)
        if (!x->user[i].fn || x->user[i].item == item) {
            x->user[i].item = item;
            x->user[i].fn = fn;
            return;
        }
}

void GetDialogItemText(Handle h, uint8_t *t)
{
    int n = h ? (int)GetHandleSize(h) : 0;
    if (n > 255)
        n = 255;
    t[0] = (uint8_t)n;
    if (n)
        memcpy(t + 1, G(deref(h)), (size_t)n);
}

/* Which dialog item owns this text handle? */
static bool find_text(Handle h, DialogPtr *d, int *n)
{
    for (int i = 0; i < MAXDLG; i++)
        if (ext[i].d)
            for (int k = 1; k <= CountDITL(ext[i].d); k++)
                if (item_handle(ext[i].d, k) == h && ((item_type(ext[i].d, k) & ~itemDisable) == statText ||
                                                      (item_type(ext[i].d, k) & ~itemDisable) == editText)) {
                    *d = ext[i].d;
                    *n = k;
                    return true;
                }
    return false;
}

static void redraw_item(DialogPtr d, int n)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(d);
    Rect r;
    item_rect(d, n, &r);
    if ((item_type(d, n) & ~itemDisable) == statText)
        EraseRect(&r);
    draw_item(d, n);
    back(C_PLAT);
    SetPort(save);
}

void SetDialogItemText(Handle h, const uint8_t *t)
{
    if (!h)
        return;
    SetHandleSize(h, t[0]);
    if (MemError())
        return;
    if (t[0])
        memcpy(G(deref(h)), t + 1, t[0]);
    DialogPtr d;
    int n;
    if (find_text(h, &d, &n)) {
        if (n == cur_field(d)) {
            uint8_t copy[256];
            memcpy(copy, t + 1, t[0]);
            WITH_WHITE(d, TESetText(copy, t[0], te_of(d)));
        }
        if (wm_is_visible(d))
            redraw_item(d, n);
    }
}

/* Move the caret to edit field n. */
static void set_field(DialogPtr d, int n)
{
    int old = cur_field(d);
    if (!te_of(d) || old == n)
        return;
    use_field_text(d, n);
    if (old && wm_is_visible(d))
        redraw_item(d, old);
}

void SelectDialogItemText(DialogPtr d, int16_t n, int16_t start, int16_t end)
{
    if ((item_type(d, n) & ~itemDisable) != editText || !te_of(d))
        return;
    set_field(d, n);
    WITH_WHITE(d, TESetSelect(start, end, te_of(d)));
    if (wm_is_visible(d))
        redraw_item(d, n);
}

void HideDialogItem(DialogPtr d, int16_t n)
{
    uint32_t a = item_addr(d, n);
    if (!a)
        return;
    Rect r;
    rd_rect(a + 4, &r);
    if (hidden(&r))
        return;
    if ((item_type(d, n) & ~itemDisable & ~3) == ctrlItem)
        HideControl(rd32(a));
    else if (wm_is_visible(d)) {
        GrafPtr save;
        GetPort(&save);
        SetPort(d);
        Rect e = r;
        InsetRect(&e, -4, -4);
        EraseRect(&e);
        InvalRect(&e);
        SetPort(save);
    }
    r.left = (int16_t)(r.left + 16384);
    r.right = (int16_t)(r.right + 16384);
    wr_rect(a + 4, &r);
}

void ShowDialogItem(DialogPtr d, int16_t n)
{
    uint32_t a = item_addr(d, n);
    if (!a)
        return;
    Rect r;
    rd_rect(a + 4, &r);
    if (!hidden(&r))
        return;
    r.left = (int16_t)(r.left - 16384);
    r.right = (int16_t)(r.right - 16384);
    wr_rect(a + 4, &r);
    if ((item_type(d, n) & ~itemDisable & ~3) == ctrlItem)
        ShowControl(rd32(a));
    else if (wm_is_visible(d))
        redraw_item(d, n);
}

int16_t FindDialogItem(DialogPtr d, Point p)
{
    for (int n = 1; n <= CountDITL(d); n++) {
        Rect r;
        item_rect(d, n, &r);
        if (!hidden(&r) && PtInRect(p, &r))
            return (int16_t)(n - 1);
    }
    return -1;
}

OSErr SetDialogDefaultItem(DialogPtr d, int16_t n)
{
    int old = (int16_t)rd16(d + dADefItem);
    uint8_t off = 0, on = 1;
    if (old >= 1 && (item_type(d, old) & ~itemDisable) == (ctrlItem | btnCtrl))
        SetControlData(item_handle(d, old), 0, kControlPushButtonDefaultTag, 1, &off);
    wr16(d + dADefItem, (uint16_t)n);
    if (n >= 1 && (item_type(d, n) & ~itemDisable) == (ctrlItem | btnCtrl))
        SetControlData(item_handle(d, n), 0, kControlPushButtonDefaultTag, 1, &on);
    return noErr;
}

OSErr SetDialogCancelItem(DialogPtr d, int16_t n)
{
    struct dext *x = ext_of(d);
    if (x)
        x->cancel = n;
    return noErr;
}

void ParamText(const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3)
{
    const uint8_t *p[4] = { p0, p1, p2, p3 };
    for (int i = 0; i < 4; i++)
        if (p[i])
            memcpy(params[i], p[i], 1u + p[i][0]);
        else
            params[i][0] = 0;
}

void dm_param_get(int i, uint8_t out[256])
{
    memcpy(out, params[i & 3], 1u + params[i & 3][0]);
}

void DialogCut(DialogPtr d) { if (te_of(d)) WITH_WHITE(d, TECut(te_of(d))); }
void DialogCopy(DialogPtr d) { if (te_of(d)) TECopy(te_of(d)); }
void DialogPaste(DialogPtr d) { if (te_of(d)) WITH_WHITE(d, TEPaste(te_of(d))); }
void DialogDelete(DialogPtr d) { if (te_of(d)) WITH_WHITE(d, TEDelete(te_of(d))); }

/* The alert sound; when it cannot be heard (no sound output, the volume
 * or the alert sound off), the menu bar flashes instead, as on a Mac with
 * the volume at 0. */
void SysBeep(int16_t duration)
{
    (void)duration;
    if (snd_alert())
        return;
    FlashMenuBar(0);
    EventRecord e;
    uint32_t until = TickCount() + 6;
    while (TickCount() < until)
        WaitNextEvent(0, &e, 1, 0);
    FlashMenuBar(0);
}

/* ---- events ---- */
static bool is_dialog(WindowPtr w)
{
    return w && (int16_t)rd16(w + wWindowKind) == dialogKind && ext_of(w);
}

bool IsDialogEvent(const EventRecord *e)
{
    if (e->what == updateEvt || e->what == activateEvt)
        return is_dialog((WindowPtr)e->message);
    WindowPtr f = FrontWindow();
    if (!is_dialog(f))
        return false;
    if (e->what == mouseDown) {
        WindowPtr w;
        return FindWindow(e->where, &w) == inContent && w == f;
    }
    return e->what == keyDown || e->what == autoKey || e->what == nullEvent;
}

static void next_field(DialogPtr d)
{
    int n = CountDITL(d), cur = cur_field(d);
    for (int k = 1; k <= n; k++) {
        int i = (cur + k - 1) % n + 1;
        Rect r;
        item_rect(d, i, &r);
        if ((item_type(d, i) & ~itemDisable) == editText && !hidden(&r)) {
            SelectDialogItemText(d, (int16_t)i, 0, 32767);
            return;
        }
    }
}

bool DialogSelect(const EventRecord *e, DialogPtr *dp, int16_t *item)
{
    DialogPtr d = (e->what == updateEvt || e->what == activateEvt) ? (DialogPtr)e->message : FrontWindow();
    *dp = d;
    *item = 0;
    if (!is_dialog(d))
        return false;
    GrafPtr save;
    GetPort(&save);
    SetPort(d);
    bool hit = false;
    switch (e->what) {
    case updateEvt:
        BeginUpdate(d);
        DrawDialog(d);
        EndUpdate(d);
        break;
    case activateEvt:
        if (te_of(d)) {
            if (e->modifiers & activeFlag)
                WITH_WHITE(d, TEActivate(te_of(d)));
            else
                WITH_WHITE(d, TEDeactivate(te_of(d)));
        }
        break;
    case nullEvent:
        if (te_of(d))
            WITH_WHITE(d, TEIdle(te_of(d)));
        break;
    case mouseDown: {
        Point p = e->where;
        GlobalToLocal(&p);
        int n = FindDialogItem(d, p) + 1;
        if (!n)
            break;
        int type = item_type(d, n) & ~itemDisable;
        if ((type & ~3) == ctrlItem) {
            hit = TrackControl(item_handle(d, n), p, kUseStoredAction) != 0;
        } else if (type == editText && te_of(d)) {
            if (n != cur_field(d))
                SelectDialogItemText(d, (int16_t)n, 0, 0);
            WITH_WHITE(d, TEClick(p, (e->modifiers & shiftKey) != 0, te_of(d)));
            hit = true;
        } else {
            hit = true;
        }
        if (hit) {
            *item = (int16_t)n;
            hit = enabled(d, n);
        }
        break;
    }
    case keyDown:
    case autoKey: {
        uint8_t c = (uint8_t)(e->message & charCodeMask);
        if (!te_of(d) || !cur_field(d))
            break;
        if (e->modifiers & cmdKey) {
            if (c == 'x' || c == 'X') DialogCut(d);
            else if (c == 'c' || c == 'C') DialogCopy(d);
            else if (c == 'v' || c == 'V') DialogPaste(d);
            else if (c == 'a' || c == 'A') SelectDialogItemText(d, (int16_t)cur_field(d), 0, 32767);
            break;
        }
        if (c == '\t') {
            next_field(d);
            break;
        }
        WITH_WHITE(d, TEKey(c, te_of(d)));
        *item = (int16_t)cur_field(d);
        hit = enabled(d, *item);
        break;
    }
    default:
        break;
    }
    SetPort(save);
    return hit;
}

/* Show a button pressed for a moment, as when it is clicked. */
static void flash(DialogPtr d, int n)
{
    if ((item_type(d, n) & ~itemDisable & ~3) != ctrlItem)
        return;
    ControlHandle c = item_handle(d, n);
    HiliteControl(c, inButton);
    EventRecord e;
    uint32_t until = TickCount() + 8;
    while (TickCount() < until)
        WaitNextEvent(0, &e, 1, 0);
    HiliteControl(c, 0);
}

static bool usable_button(DialogPtr d, int n)
{
    if (n < 1 || n > CountDITL(d) || !enabled(d, n))
        return false;
    Rect r;
    item_rect(d, n, &r);
    if (hidden(&r))
        return false;
    if ((item_type(d, n) & ~3) == ctrlItem)
        return GetControlHilite(item_handle(d, n)) != kControlInactivePart;
    return true;
}

/* The standard filter: Return/Enter, Escape/Command-period. */
static bool std_filter(DialogPtr d, const EventRecord *e, int16_t *item)
{
    if (e->what != keyDown && e->what != autoKey)
        return false;
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    int n = 0;
    if (c == '\r' || c == 0x03)
        n = (int16_t)rd16(d + dADefItem);
    else if (c == 0x1b || ((e->modifiers & cmdKey) && c == '.')) {
        struct dext *x = ext_of(d);
        n = x ? x->cancel : 0;
    }
    if (!n || !usable_button(d, n))
        return false;
    flash(d, n);
    *item = (int16_t)n;
    return true;
}

void ModalDialog(ModalFilterProcPtr filter, int16_t *item)
{
    DialogPtr d = FrontWindow();
    *item = 0;
    if (!is_dialog(d))
        return;
    /* An update another window asks for, which nobody here draws, is left
     * for the application (its update region stays, so it draws all of it
     * once the dialog has gone); then this dialog's own are looked for
     * directly, so that a pending one doesn't keep coming back instead of
     * the other events. */
    bool others_wait = false;
    for (;;) {
        EventRecord e;
        if (others_wait && !EmptyRgn((RgnHandle)rd32(d + wUpdateRgn))) {
            e.what = updateEvt;
            e.message = d;
            e.when = TickCount();
            e.modifiers = 0;
        } else if (!WaitNextEvent(others_wait ? everyEvent & ~updateMask : everyEvent, &e, 10, 0)) {
            e.what = nullEvent;
        }
        if (filter && filter(d, &e, item))
            return;
        if (std_filter(d, &e, item))
            return;
        if ((e.what == updateEvt || e.what == activateEvt) && (DialogPtr)e.message != d && !is_dialog((WindowPtr)e.message)) {
            if ((!dm_hooks.other_event || !dm_hooks.other_event(&e)) && e.what == updateEvt)
                others_wait = true;
            continue;
        }
        if (e.what == nullEvent && dm_hooks.other_event)
            dm_hooks.other_event(&e);
        if (e.what == diskEvt || (e.what >= app1Evt && e.what < osEvt)) {
            if (dm_hooks.other_event)       /* the application's, not the dialog's */
                dm_hooks.other_event(&e);
            continue;
        }
        if (e.what == mouseDown) {
            WindowPtr w;
            int part = FindWindow(e.where, &w);
            if (w == d && part == inDrag) {
                Rect lim;
                GetRegionBounds(GetGrayRgn(), &lim);
                DragWindow(d, e.where, &lim);
                continue;
            }
            if (w != d || part != inContent) {
                SysBeep(1);
                continue;
            }
        }
        if (e.what == keyDown && (e.modifiers & cmdKey) && !te_of(d))
            continue;
        DialogPtr dd;
        if (IsDialogEvent(&e) && DialogSelect(&e, &dd, item) && dd == d)
            return;
    }
}

/* ---- alerts ---- */
static int16_t run_alert(int16_t id, ModalFilterProcPtr filter, int icon)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('A', 'L', 'R', 'T'), id, &len);
    /* boundsRect (8), itemsID (2), stages (2), then an optional positioning word */
    if (!r || len < 12)
        return -1;
    Rect b = { (int16_t)be16(r), (int16_t)be16(r + 2), (int16_t)be16(r + 4), (int16_t)be16(r + 6) };
    if (len >= 14)
        position(be16(r + 12), &b);
    int stages = be16(r + 10);
    Handle items = copy_ditl((int16_t)be16(r + 8));
    if (!items)
        return -1;
    DialogPtr d = new_dialog(0, &b, (const uint8_t *)"", false, dBoxProc, kFirstWindowOfClass, false, 0, items,
                             has_res(FOUR_CC('a', 'c', 't', 'b'), id));
    if (!d)
        return -1;
    struct dext *x = ext_of(d);
    x->icon = (int16_t)icon;
    int def = (stages & 8) ? 2 : 1;
    SetDialogDefaultItem(d, (int16_t)def);
    /* Escape: the button called Cancel; with a single button, that one */
    int buttons = 0, only = 0;
    for (int n = 1; n <= CountDITL(d); n++)
        if ((item_type(d, n) & ~itemDisable) == (ctrlItem | btnCtrl)) {
            uint8_t t[256];
            GetControlTitle(item_handle(d, n), t);
            if (pstr_equal(t, (const uint8_t *)"\x06" "Cancel"))
                x->cancel = (int16_t)n;
            buttons++;
            only = n;
        }
    if (!x->cancel && buttons == 1)
        x->cancel = (int16_t)only;
    ShowWindow(d);
    SelectWindow(d);
    if (dm_hooks.alert_text) {
        static char say[600];
        int k = 0;
        for (int n = 1; n <= CountDITL(d) && k < 580; n++)
            if ((item_type(d, n) & ~itemDisable) == statText) {
                uint8_t t[256];
                GetDialogItemText(item_handle(d, n), t);
                k += expand(t + 1, t[0], (uint8_t *)say + k, 580 - k);
                say[k++] = ' ';
            }
        say[k] = 0;
        dm_hooks.alert_text(say);
    }
    int16_t item;
    ModalDialog(filter, &item);
    DisposeDialog(d);
    return item;
}

int16_t Alert(int16_t id, ModalFilterProcPtr filter) { return run_alert(id, filter, -1); }
int16_t StopAlert(int16_t id, ModalFilterProcPtr filter) { return run_alert(id, filter, kStopIcon); }
int16_t NoteAlert(int16_t id, ModalFilterProcPtr filter) { return run_alert(id, filter, kNoteIcon); }
int16_t CautionAlert(int16_t id, ModalFilterProcPtr filter) { return run_alert(id, filter, kCautionIcon); }
