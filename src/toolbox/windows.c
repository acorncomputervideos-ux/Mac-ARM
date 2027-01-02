/*
 * Window Manager - original implementation (see windows.h).
 *
 * Bookkeeping is done with regions, in global coordinates:
 *   strucRgn  everything the window covers (frame, title bar, shadow)
 *   contRgn   its content area
 *   updateRgn the part of the content that needs redrawing
 * A window's visible area is the desktop (GrayRgn) minus the structure
 * regions of the visible windows in front of it; its port's visRgn is that
 * area intersected with its content, in local coordinates. PaintOne draws a
 * window's frame and erases and invalidates its content within a
 * "clobbered" region; PaintBehind does that for a window and everything
 * behind it, down to the desktop.
 */
#include "toolbox/windows.h"
#include "toolbox/menus.h"
#include "toolbox/fonts.h"
#include "toolbox/qdint.h"
#include "toolbox/resource.h"
#include "kprintf.h"

struct wm_hooks wm_hooks;

static WindowPtr wlist;                     /* front to back */

/* The order of all windows, every application's, is kept here (nx), not
 * in the records: a window record's nextWindow is the next window of the
 * same application (relink), as each application had its own layer on Mac
 * OS. Programs walk nextWindow from FrontWindow and take every window of
 * kind userKind for theirs (Aura does); they must not find the Finder's. */
#define MAX_LINKS 512
struct wlink { WindowPtr w, next; };
static struct wlink links[MAX_LINKS];
static int nlinks;

static WindowPtr nx(WindowPtr w)
{
    for (int i = 0; i < nlinks; i++)
        if (links[i].w == w)
            return links[i].next;
    return 0;
}

static void set_nx(WindowPtr w, WindowPtr next)
{
    for (int i = 0; i < nlinks; i++)
        if (links[i].w == w) {
            links[i].next = next;
            return;
        }
    if (nlinks < MAX_LINKS)
        links[nlinks++] = (struct wlink){ w, next };
}

static void drop_link(WindowPtr w)
{
    for (int i = 0; i < nlinks; i++)
        if (links[i].w == w) {
            links[i] = links[--nlinks];
            return;
        }
}

/* each record's nextWindow: the next window behind it of its owner */
static void relink(void)
{
    for (WindowPtr w = wlist; w; w = nx(w)) {
        int o = wm_hooks.owner ? wm_hooks.owner(w) : 0;
        WindowPtr n = nx(w);
        while (n && wm_hooks.owner && wm_hooks.owner(n) != o)
            n = nx(n);
        wr32(w + wNextWindow, n);
    }
}

void wm_relink(void) { relink(); }
static GrafPtr wport;                       /* the Window Manager port: the whole screen */
static RgnHandle gray;                      /* the desktop: the screen below the menu bar */
static WindowPtr cur_front;                 /* the highlighted (active) window */
static struct { WindowPtr w; bool active; } pend[8];
static int npend;
static struct { WindowPtr w; RgnHandle vis; } updating[4];

/* Platinum */
#include "toolbox/theme.h"
#define C_SHADOW   0x555555
#define TITLE_MAX  22
#define TITLE_H    (PORCELAIN ? 27 : ROUNDED ? 22 : 19)
#define BORDER     6
/* the frame round a window with a title: the looks with thin lines have a
 * border of one pixel (0.90) */
#define THIN       (LOOK != LOOK_PLATINUM)
#define SIDE       (THIN ? 1 : BORDER)
#define TOP        (THIN ? TITLE_H : TITLE_H + 2)
#define COLLAPSED_H (THIN ? TITLE_H + 1 : 23)
#define SHADOW     (LOOK == LOOK_SEVEN || LOOK == LOOK_MONO ? 1 : 2)
#define GROW       15

/* WStateData (16 bytes, documented) + Ninefold's flags word */
#define WS_USER  0
#define WS_STD   8
#define WS_FLAGS 16
#define WS_SIZE  18
#define WF_COLLAPSED 1

/* ---- small helpers ---- */
static int proc_of(WindowPtr w) { return (int)(int32_t)rd32(w + wWindowDefProc); }

/* ---- window definitions from 'WDEF' resources (8f) ----
 * A window whose definition ID (procID / 16) is not a built-in one (0, 1)
 * uses the 'WDEF' of that ID, if there is one and a caller (the 68k
 * dispatcher) is set: it is sent the documented messages, and it computes
 * the regions, draws the frame and says which part a point is in. */
#define MAXCUSTOM 32
static struct { WindowPtr w; Handle def; void *owner; } custom[MAXCUSTOM];
static struct wm_defs defs;
void wm_set_defs(const struct wm_defs *d) { defs = *d; }

static int custom_slot(WindowPtr w)
{
    for (int i = 0; i < MAXCUSTOM; i++)
        if (w && custom[i].w == w)
            return i;
    return -1;
}
static bool is_custom(WindowPtr w) { return custom_slot(w) >= 0; }

static int32_t wdef(WindowPtr w, int16_t msg, int32_t param)
{
    int i = custom_slot(w);
    if (i < 0 || !defs.call)
        return 0;
    return defs.call(custom[i].owner, custom[i].def, (int16_t)(proc_of(w) & 15), w, msg, param);
}

static void attach_def(WindowPtr w, int16_t procID)
{
    int id = (uint16_t)procID >> 4;
    if (id <= 1 || !defs.call)
        return;
    Handle h = GetResource(FOUR_CC('W', 'D', 'E', 'F'), (int16_t)id);
    if (!h || !deref(h))
        return;
    for (int i = 0; i < MAXCUSTOM; i++)
        if (!custom[i].w) {
            HLock(h);
            custom[i].w = w;
            custom[i].def = h;
            custom[i].owner = defs.owner ? defs.owner() : NULL;
            return;
        }
}

static void detach_def(WindowPtr w)
{
    int i = custom_slot(w);
    if (i >= 0)
        custom[i].w = 0;
}

static int32_t pt_param(Point p) { return (int32_t)((uint32_t)(uint16_t)p.v << 16 | (uint16_t)p.h); }
static bool is_visible(WindowPtr w) { return rd8(w + wVisible); }
static bool is_hilited(WindowPtr w) { return rd8(w + wHilited); }
static bool doc_like(int p) { return p == documentProc || p == noGrowDocProc || p == zoomDocProc || p == zoomNoGrow || p == rDocProc; }
static bool has_title(int p) { return doc_like(p) || p == movableDBoxProc; }
static bool has_grow(int p) { return p == documentProc || p == zoomDocProc || p == rDocProc; }
static bool has_zoom(int p) { return p == zoomDocProc || p == zoomNoGrow; }
static RgnHandle rgn_of(WindowPtr w, int off) { return rd32(w + (uint32_t)off); }

static uint32_t wsdata(WindowPtr w) { Handle h = rd32(w + wDataHandle); return h ? deref(h) : 0; }
bool IsWindowCollapsed(WindowPtr w) { uint32_t d = wsdata(w); return d && (rd16(d + WS_FLAGS) & WF_COLLAPSED); }

static void color(uint32_t rgb)
{
    RGBColor c = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&c);
}

static void fill(int l, int t, int r, int b, uint32_t rgb)
{
    Rect x = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    color(rgb);
    PaintRect(&x);
}

static void bevel(int l, int t, int r, int b, uint32_t light, uint32_t dark)
{
    fill(l, t, r - 1, t + 1, light);
    fill(l, t, l + 1, b - 1, light);
    fill(l + 1, b - 1, r, b, dark);
    fill(r - 1, t + 1, r, b, dark);
}

static void frame(int l, int t, int r, int b, uint32_t rgb)
{
    Rect x = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    color(rgb);
    FrameRect(&x);
}

static Rect port_bounds(WindowPtr w)          /* basic or colour port */
{
    Rect b = { 0, 0, 0, 0 };
    qd_port_bounds(w, &b);
    return b;
}

void wm_content_rect(WindowPtr w, Rect *r)
{
    Rect pr, b;
    rd_rect(w + gpPortRect, &pr);
    b = port_bounds(w);
    *r = pr;
    OffsetRect(r, (int16_t)-b.left, (int16_t)-b.top);
}

void wm_vis_global(WindowPtr w, RgnHandle out)
{
    Rect b;
    b = port_bounds(w);
    CopyRgn(rgn_of(w, gpVisRgn), out);
    OffsetRgn(out, (int16_t)-b.left, (int16_t)-b.top);
}

bool wm_is_visible(WindowPtr w) { return w && rd8(w + wVisible); }

/* The frame rectangle (without the drop shadow). */
static void frame_rect(WindowPtr w, Rect *f)
{
    Rect c;
    wm_content_rect(w, &c);
    int p = proc_of(w);
    if (has_title(p)) {
        *f = (Rect){ (int16_t)(c.top - TOP), (int16_t)(c.left - SIDE), (int16_t)(c.bottom + SIDE), (int16_t)(c.right + SIDE) };
        if (IsWindowCollapsed(w))
            f->bottom = (int16_t)(f->top + COLLAPSED_H);
    } else if (p == dBoxProc) {
        *f = c;
        InsetRect(f, -BORDER, -BORDER);
    } else {
        *f = c;
        InsetRect(f, -1, -1);
    }
}

/* a shadow of the frame's own: a hard one; soft ones are not part of the
 * window at all (wm_hooks.arranged) */
static bool casts(int p) { return has_title(p) || p == dBoxProc || p == altDBoxProc; }
static bool has_shadow(int p) { return casts(p) && !(wm_hooks.arranged && theme_soft()); }

/* The cat's ears on top of a window, in the theme that has them: row y of
 * ear e. They lean outwards a little. */
#define EAR_H 9
static void ear_row(const Rect *f, int e, int y, int *l, int *r)
{
    int near = (EAR_H - 1 - y) * 3 / 4, far = (EAR_H - 1 - y) / 4, x = f->left + (e ? 48 : 28);
    *l = x + (e ? near : far);
    *r = x + 14 - (e ? far : near);
}

/* Recompute strucRgn and contRgn from the port. */
static void calc_regions(WindowPtr w)
{
    if (is_custom(w)) {
        wdef(w, wCalcRgns, 0);
        return;
    }
    Rect f, c;
    frame_rect(w, &f);
    wm_content_rect(w, &c);
    RgnHandle s = rgn_of(w, wStrucRgn), t = NewRgn();
    RectRgn(s, &f);
    if (has_shadow(proc_of(w))) {
        int k = proc_of(w) == altDBoxProc ? 2 : 3;
        SetRectRgn(t, (int16_t)(f.left + k), f.bottom, (int16_t)(f.right + SHADOW), (int16_t)(f.bottom + SHADOW));
        UnionRgn(s, t, s);
        SetRectRgn(t, f.right, (int16_t)(f.top + k), (int16_t)(f.right + SHADOW), (int16_t)(f.bottom + SHADOW));
        UnionRgn(s, t, s);
    }
    if (WINDOW_ROUND && has_title(proc_of(w))) {
        for (int y = 0; y < WINDOW_ROUND; y++) {        /* its upper corners are round */
            int in = theme_round(y, 999, WINDOW_ROUND);
            if (!in)
                break;
            SetRectRgn(t, f.left, (int16_t)(f.top + y), (int16_t)(f.left + in), (int16_t)(f.top + y + 1));
            DiffRgn(s, t, s);
            SetRectRgn(t, (int16_t)(f.right - in), (int16_t)(f.top + y), f.right, (int16_t)(f.top + y + 1));
            DiffRgn(s, t, s);
        }
        for (int e = 0; LOOK == LOOK_DRESS && DRESS->ears && doc_like(proc_of(w)) && e < 2; e++)
            for (int y = 0; y < EAR_H; y++) {
                int l, r;
                ear_row(&f, e, y, &l, &r);
                SetRectRgn(t, (int16_t)l, (int16_t)(f.top - EAR_H + y), (int16_t)r, (int16_t)(f.top - EAR_H + y + 1));
                UnionRgn(s, t, s);
            }
    }
    if (IsWindowCollapsed(w))
        SetEmptyRgn(rgn_of(w, wContRgn));
    else
        RectRgn(rgn_of(w, wContRgn), &c);
    DisposeRgn(t);
}

/* Desktop minus the structures of the visible windows in front of w
 * (w == 0: in front of nothing, i.e. all windows). */
static RgnHandle visible_area(WindowPtr w)
{
    RgnHandle a = NewRgn();
    CopyRgn(gray, a);
    for (WindowPtr x = wlist; x && x != w; x = nx(x))
        if (is_visible(x))
            DiffRgn(a, rgn_of(x, wStrucRgn), a);
    return a;
}

/* Set every window's visRgn (local coordinates). */
static void calc_all_vis(void)
{
    RgnHandle covered = NewRgn(), v = NewRgn();
    for (WindowPtr w = wlist; w; w = nx(w)) {
        bool busy = false;
        for (int i = 0; i < 4; i++)
            busy |= updating[i].w == w;
        if (!busy) {
            if (is_visible(w)) {
                DiffRgn(gray, covered, v);
                SectRgn(v, rgn_of(w, wContRgn), v);
                Rect b;
                b = port_bounds(w);
                OffsetRgn(v, b.left, b.top);
                CopyRgn(v, rgn_of(w, gpVisRgn));
            } else {
                SetEmptyRgn(rgn_of(w, gpVisRgn));
            }
        }
        if (is_visible(w))
            UnionRgn(covered, rgn_of(w, wStrucRgn), covered);
    }
    DisposeRgn(covered);
    DisposeRgn(v);
    if (wm_hooks.arranged)
        wm_hooks.arranged();
}

bool wm_frame(WindowPtr w, Rect *f)
{
    if (!is_visible(w) || is_custom(w) || !casts(proc_of(w)))
        return false;
    frame_rect(w, f);
    return true;
}

RgnHandle wm_structure(WindowPtr w) { return rgn_of(w, wStrucRgn); }

void CalcVis(WindowPtr w) { (void)w; calc_all_vis(); }
void CalcVisBehind(WindowPtr w, RgnHandle r) { (void)w; (void)r; calc_all_vis(); }
RgnHandle GetGrayRgn(void) { return gray; }
void GetWMgrPort(GrafPtr *p) { *p = wport; }
WindowPtr wm_first_window(void) { return wlist; }
WindowPtr wm_next_window(WindowPtr w) { return nx(w); }
/* GetNextWindow: the next window of the same application, as the record says */
WindowPtr GetNextWindow(WindowPtr w) { return rd32(w + wNextWindow); }
/* the asking application's first window, shown or not (low memory's WindowList) */
WindowPtr wm_my_first_window(void)
{
    for (WindowPtr w = wlist; w; w = nx(w))
        if (!wm_hooks.mine || wm_hooks.mine(w))
            return w;
    return 0;
}

/* The front window of all: the one that is highlighted. */
static WindowPtr front_of_all(void)
{
    for (WindowPtr w = wlist; w; w = nx(w))
        if (is_visible(w))
            return w;
    return 0;
}

WindowPtr wm_front_window(void) { return front_of_all(); }

/* FrontWindow: the asking process's front window. Each application sees
 * only its own windows, as each had its own layer on Mac OS; an
 * application that closes windows until FrontWindow is NULL must not
 * close the Finder's. */
WindowPtr FrontWindow(void)
{
    for (WindowPtr w = wlist; w; w = nx(w))
        if (is_visible(w) && (!wm_hooks.mine || wm_hooks.mine(w)))
            return w;
    return 0;
}

/* Another look may have other borders: every window's frame is worked out
 * again. The caller repaints the screen. */
void wm_look_changed(void)
{
    for (WindowPtr w = wlist; w; w = nx(w))
        if (is_visible(w))
            calc_regions(w);
    calc_all_vis();
}

/* ---- drawing: the Platinum window definition ---- */
static void box_rect(WindowPtr w, int part, Rect *r)
{
    Rect f;
    frame_rect(w, &f);
    int p = proc_of(w), x;
    if (part == inGoAway)
        x = f.left + 8;
    else if (part == inCollapseBox)
        x = f.right - 21;
    else if (has_zoom(p))
        x = f.right - 38;
    else
        x = -10000;
    if (ROUNDED && x > -10000)               /* three beads together at the left */
        x = f.left + (part == inGoAway ? 9 : part == inCollapseBox ? 28 : 47);
    int y = f.top + (PORCELAIN ? 8 : ROUNDED ? 6 : 4);
    *r = (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + 11), (int16_t)(x + 11) };
}

static bool has_box(WindowPtr w, int part)
{
    int p = proc_of(w);
    if (!doc_like(p))
        return false;
    if (part == inGoAway)
        return rd8(w + wGoAwayFlag);
    if (part == inZoomIn || part == inZoomOut)
        return has_zoom(p);
    return part == inCollapseBox;
}

static void draw_box(WindowPtr w, int part, bool pressed)
{
    Rect r;
    box_rect(w, part, &r);
    bool zoom = part == inZoomIn || part == inZoomOut;
    if (LOOK == LOOK_SEVEN || LOOK == LOOK_MONO) {
        bool mono = LOOK == LOOK_MONO;
        fill(r.left - 1, r.top, r.right + 1, r.bottom, mono ? 0xffffff : 0xeeeeee);     /* the lines stop at each side */
        fill(r.left, r.top, r.right, r.bottom, 0xffffff);
        frame(r.left, r.top, r.right, r.bottom, mono ? 0x000000 : 0x555577);
        if (pressed) {                      /* a burst */
            fill(r.left + 5, r.top + 2, r.left + 6, r.bottom - 2, 0x000000);
            fill(r.left + 2, r.top + 5, r.right - 2, r.top + 6, 0x000000);
        } else if (zoom)
            frame(r.left, r.top, r.left + 7, r.top + 7, mono ? 0x000000 : 0x555577);
        else if (part == inCollapseBox)
            fill(r.left + 1, r.top + 5, r.right - 1, r.top + 6, mono ? 0x000000 : 0x555577);
        return;
    }
    if (PORCELAIN) {
        uint32_t k = !is_hilited(w) ? QD_WHITE : part == inGoAway ? 0xff5f57 : zoom ? 0x34c26a : 0xffb72e;
        theme_bead(r.left - 1, r.top - 1, pressed ? theme_mix(k, 0x000000, 80) : k, is_hilited(w));
        if (is_hilited(w) && pressed)
            theme_mark(part == inGoAway ? MARK_CLOSE : zoom ? MARK_MORE : MARK_LESS, r.left - 2, r.top - 2, theme_mix(k, 0x000000, 170));
        return;
    }
    if (ROUNDED) {
        uint32_t k = !is_hilited(w) ? theme_mix(C_PLAT, 0x808694, 90) : DRESS ? DRESS->bead : C_HILITE != THEME_GLASS_BLUE ? C_FILL     /* only the blue one's differ in colour */
                   : part == inGoAway ? 0xf0483e : zoom ? 0x3fae3a : 0xf2a51e;
        if (pressed)
            k = theme_mix(k, 0x000000, 90);
        theme_box(r.left - 1, r.top - 1, r.right + 1, r.bottom + 1, 7, theme_flatshade(k), theme_mix(k, 0x000000, 104), GLASS, false);
        if (!is_hilited(w))
            return;
        theme_mark(part == inGoAway ? MARK_CLOSE : zoom ? MARK_MORE : MARK_LESS, r.left - 2, r.top - 2, theme_mix(k, 0x000000, 160));
        return;
    }
    fill(r.left, r.top, r.right, r.bottom, pressed ? 0x888888 : C_PLAT);
    frame(r.left, r.top, r.right, r.bottom, C_SHADOW);
    bevel(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1, pressed ? C_SHADOW : 0xffffff, pressed ? 0xbbbbbb : C_PLAT_DK);
    if (part == inZoomIn || part == inZoomOut)
        frame(r.left + 3, r.top + 3, r.left + 8, r.top + 8, C_SHADOW);
    else if (part == inCollapseBox)
        fill(r.left + 3, r.top + 5, r.left + 8, r.top + 6, C_SHADOW);
}

/* The title, cut to what fits (t), its left end and its width. */
static bool title_words(WindowPtr w, const Rect *f, uint8_t *t, int *tx, int *tw)
{
    Handle th = rd32(w + wTitleHandle);
    if (!th || !rd8(deref(th)))
        return false;
    TextFont(systemFont);
    TextSize(12);
    TextFace(0);
    memcpy(t, G(deref(th)), 1u + rd8(deref(th)));
    int maxw = f->right - f->left - (ROUNDED ? 140 : 90);
    *tw = StringWidth(t);
    if (*tw > maxw && maxw > 20) {              /* shorten with an ellipsis */
        while (t[0] > 1 && StringWidth(t) + CharWidth(0xc9) > maxw)
            t[0]--;
        t[++t[0]] = 0xc9;
        *tw = StringWidth(t);
    }
    *tx = (f->left + f->right - *tw) / 2;
    return true;
}

static void title_span(WindowPtr w, const Rect *f, int *l, int *r)
{
    uint8_t t[256];
    int x, n;
    if (title_words(w, f, t, &x, &n))
        *l = x - 10, *r = x + n + 10;
    else
        *l = *r = (f->left + f->right) / 2;
}

static void draw_title_text(WindowPtr w, const Rect *f, bool active)
{
    uint8_t t[256];
    int tx, tw;
    if (!title_words(w, f, t, &tx, &tw))
        return;
    if (LOOK == LOOK_SEVEN || LOOK == LOOK_MONO)
        fill(tx - 6, f->top + 3, tx + tw + 6, f->top + TITLE_H - 2, LOOK == LOOK_MONO || !active ? 0xffffff : 0xeeeeee);
    else if (LOOK == LOOK_PLATINUM)
        fill(tx - 8, f->top + 2, tx + tw + 8, f->top + TITLE_H - 1, C_PLAT);
    if (PORCELAIN) {
        color(active ? 0x2a2a42 : 0x8e90a6);
    } else if (ROUNDED) {     /* cut into the bar: an edge of light below, or of dark */
        uint32_t ink = !active ? 0x80848c : DRESS ? DRESS->ink : 0x20242e;
        bool pale = active && !theme_dark(ink);
        uint32_t behind = !active ? C_PLAT : DRESS ? DRESS->title.foot : 0xe0e2e6;
        color(theme_mix(behind, pale ? 0x000000 : 0xffffff, pale ? 130 : 150));
        MoveTo((int16_t)tx, (int16_t)(f->top + (pale ? 15 : 17)));
        DrawString(t);
        color(ink);
    } else
    color(LOOK == LOOK_SLAB ? (active ? 0xffffff : 0xd8dade) : active ? 0x000000 : C_DISABLED);
    MoveTo((int16_t)tx, (int16_t)(f->top + (PORCELAIN ? 18 : ROUNDED ? 16 : 15)));
    DrawString(t);
}

/* The bar at the top of a window in the looks with thin frames; f is the
 * whole frame, whose outline is there already. */
static void draw_thin_title(WindowPtr w, const Rect *f, bool active)
{
    int l = f->left + 1, t = f->top + 1, r = f->right - 1, b = f->top + TITLE_H - 1;
    if (PORCELAIN) {
        for (int y = t; y < b; y++) {
            uint32_t k = theme_mix(0xffffff, active ? 0xeeeff7 : 0xf7f7fc, (y - t) * 256 / (b - t));
            if (!qd_is_night())
                fill(l, y, r, y + 1, k);
        }
        if (qd_is_night()) {                    /* the same glass, with the light on it */
            fill(l, t, r, b, C_PLAT);
            theme_sheen(l, t, r, b, active);
        }
    } else if (LOOK == LOOK_GLASS) {
        for (int y = t; y < b; y++)
            fill(l, y, r, y + 1, y == t ? 0xffffff : theme_mix(theme_mix(0xffffff, active ? theme_mix(C_PLAT, 0x000000, 34) : C_PLAT, (y - t) * 256 / (b - t)), 0x000000, (y - t) & 2 ? active ? 7 : 4 : 0));
    } else if (LOOK == LOOK_DRESS) {
        static uint32_t px[256 * TITLE_MAX];
        int h = b - t - 1, tl, tr;
        title_span(w, f, &tl, &tr);
        for (int x = l; x < r; x += 256) {
            int n = MIN(r - x, 256);
            for (int y = 0; y < h; y++)
                for (int i = 0; i < n; i++)
                    px[y * n + i] = active ? theme_cloth_at(DRESS, x - l + i, y, r - l, h, tl - l, tr - l) : theme_mix(C_PLAT_LT, C_PLAT, y * 256 / h);
            qd_blit_native(px, n, h, n, (int16_t)x, (int16_t)t, false);
        }
        fill(l, b - 1, r, b, active ? DRESS->trim : theme_mix(C_PLAT, C_PLAT_DK, 128));
    } else if (LOOK == LOOK_SLAB) {
        fill(l, t, r, b, active ? 0x16171b : 0x868a92);
        bevel(l, t, r, b, active ? 0x5a5d66 : C_PLAT_LT, active ? 0x000000 : C_PLAT_DK);
    } else {
        bool mono = LOOK == LOOK_MONO;
        fill(l, t, r, b, mono || !active ? 0xffffff : 0xeeeeee);
        if (active)
            for (int k = 0; k < 6; k++)
                fill(l + 1, t + 3 + 2 * k, r - 1, t + 4 + 2 * k, mono ? 0x000000 : 0x8888a0);
    }
    fill(l, b, r, b + 1, PORCELAIN ? active ? 0xd6d8e8 : 0xe4e5f0 : LOOK == LOOK_GLASS ? active ? 0x9a9ea8 : 0xc8cbd1 : LOOK == LOOK_DRESS && active ? DRESS->line : active ? 0x000000 : C_SHADOW);
    if ((active || ROUNDED) && doc_like(proc_of(w))) {
        if (has_box(w, inGoAway)) draw_box(w, inGoAway, false);
        if (has_box(w, inZoomIn)) draw_box(w, inZoomIn, false);
        draw_box(w, inCollapseBox, false);
    }
    draw_title_text(w, f, active);
}

static void draw_frame(WindowPtr w)
{
    if (is_custom(w)) {
        PenNormal();
        TextFont(systemFont);
        TextSize(12);
        TextFace(0);
        wdef(w, wDraw, 0);
        return;
    }
    Rect f, c;
    frame_rect(w, &f);
    wm_content_rect(w, &c);
    int p = proc_of(w);
    bool active = is_hilited(w);
    if (has_shadow(p)) {
        int k = p == altDBoxProc ? 2 : 3;
        uint32_t ink = LOOK == LOOK_MONO ? 0x000000 : ROUNDED && !DRESS ? 0x7a7e8a : C_SHADOW;
        fill(f.left + k, f.bottom, f.right + SHADOW, f.bottom + SHADOW, ink);
        fill(f.right, f.top + k, f.right + SHADOW, f.bottom + SHADOW, ink);
    }
    if (p == plainDBox || p == altDBoxProc) {
        frame(f.left, f.top, f.right, f.bottom, PORCELAIN ? 0x9a9cb8 : 0x000000);
        return;
    }
    /* the frame ring (the content is not ours to draw) */
    RgnHandle ring = NewRgn(), inner = NewRgn(), save = NewRgn();
    RectRgn(ring, &f);
    if (!IsWindowCollapsed(w)) {
        RectRgn(inner, &c);
        DiffRgn(ring, inner, ring);
    }
    GetClip(save);
    SectRgn(save, ring, ring);
    SetClip(ring);
    fill(f.left, f.top, f.right, f.bottom, C_PLAT);
    SetClip(save);
    if (THIN) {
        uint32_t dl = PORCELAIN ? NIGHT ? active ? 0xa098d0 : 0xc2bce4 : active ? 0xa9abc4 : 0xc3c5d8 : LOOK == LOOK_DRESS ? active ? DRESS->line : 0x8c9098 : active ? 0x7e838e : 0xa4a8b0;
        frame(f.left, f.top, f.right, f.bottom, ROUNDED ? dl : active || LOOK == LOOK_MONO ? 0x000000 : C_SHADOW);
        if (has_title(p)) {
            draw_thin_title(w, &f, active);
            for (int y = 1; y < WINDOW_ROUND; y++) {        /* the line goes round the corners */
                int in = theme_round(y, 999, WINDOW_ROUND), to = MAX(theme_round(y - 1, 999, WINDOW_ROUND), in + 1);
                fill(f.left + in, f.top + y, f.left + to, f.top + y + 1, dl);
                fill(f.right - to, f.top + y, f.right - in, f.top + y + 1, dl);
            }
            for (int e = 0; LOOK == LOOK_DRESS && DRESS->ears && doc_like(p) && e < 2; e++)
                for (int y = 0; y <= EAR_H; y++) {
                    int a, z;
                    ear_row(&f, e, y, &a, &z);
                    if (y == EAR_H) {               /* they grow out of the bar */
                        ear_row(&f, e, y - 1, &a, &z);
                        fill(a + 1, f.top, z - 1, f.top + 1, active ? DRESS->title.top : C_PLAT_LT);
                        break;
                    }
                    fill(a, f.top - EAR_H + y, z, f.top - EAR_H + y + 1, dl);
                    fill(a + 1, f.top - EAR_H + y, z - 1, f.top - EAR_H + y + 1, active ? DRESS->title.top : C_PLAT_LT);
                    if (y > 3)                      /* pink inside */
                        fill(a + 4, f.top - EAR_H + y, z - 4, f.top - EAR_H + y + 1, active ? 0x8a626c : C_PLAT);
                }
        } else if (LOOK == LOOK_SLAB) {
            bevel(f.left + 1, f.top + 1, f.right - 1, f.bottom - 1, 0xffffff, C_PLAT_DK);
        } else if (LOOK == LOOK_DRESS) {
            frame(f.left + 2, f.top + 2, f.right - 2, f.bottom - 2, DRESS->trim);
        } else if (LOOK != LOOK_GLASS && !PORCELAIN) {    /* a dialog: a second, thicker line inside the first */
            frame(f.left + 3, f.top + 3, f.right - 3, f.bottom - 3, 0x000000);
            frame(f.left + 4, f.top + 4, f.right - 4, f.bottom - 4, 0x000000);
        }
        DisposeRgn(ring);
        DisposeRgn(inner);
        DisposeRgn(save);
        return;
    }
    frame(f.left, f.top, f.right, f.bottom, 0x000000);
    bevel(f.left + 1, f.top + 1, f.right - 1, f.bottom - 1, 0xffffff, active ? C_PLAT_DK : C_PLAT);
    if (has_title(p)) {
        if (active)
            for (int k = 0; k < 6; k++) {
                fill(f.left + 4, f.top + 4 + 2 * k, f.right - 4, f.top + 5 + 2 * k, C_PLAT_DK);
                fill(f.left + 4, f.top + 5 + 2 * k, f.right - 4, f.top + 6 + 2 * k, 0xffffff);
            }
        if (active && doc_like(p)) {
            if (has_box(w, inGoAway)) draw_box(w, inGoAway, false);
            if (has_box(w, inZoomIn)) draw_box(w, inZoomIn, false);
            draw_box(w, inCollapseBox, false);
        }
        draw_title_text(w, &f, active);
    }
    if (!IsWindowCollapsed(w))
        frame(c.left - 1, c.top - 1, c.right + 1, c.bottom + 1, active ? C_SHADOW : C_PLAT_DK);
    DisposeRgn(ring);
    DisposeRgn(inner);
    DisposeRgn(save);
}

static void with_wport_clip(RgnHandle clip, GrafPtr *save)
{
    GetPort(save);
    SetPort(wport);
    SetClip(clip);
    PenNormal();
}

static void end_wport(GrafPtr save)
{
    Rect big = { -32767, -32767, 32767, 32767 };
    ClipRect(&big);
    SetPort(save);
}

static void paint_desk(RgnHandle clobbered)
{
    RgnHandle a = visible_area(0);
    SectRgn(a, clobbered, a);
    if (!EmptyRgn(a)) {
        if (wm_hooks.paint_desk) {
            wm_hooks.paint_desk(a);
        } else {
            GrafPtr save;
            with_wport_clip(a, &save);
            RGBColor fg = { 0x5555, 0x5555, 0x9999 }, bk = { 0x8888, 0x8888, 0xbbbb };
            RGBForeColor(&fg);
            RGBBackColor(&bk);
            FillRgn(a, &qdGray);
            BackColor(whiteColor);
            end_wport(save);
        }
    }
    DisposeRgn(a);
}

void PaintOne(WindowPtr w, RgnHandle clobbered)
{
    if (!w) {
        paint_desk(clobbered);
        return;
    }
    if (!is_visible(w))
        return;
    RgnHandle v = visible_area(w), cont = NewRgn();
    SectRgn(v, rgn_of(w, wStrucRgn), v);
    SectRgn(v, clobbered, v);
    if (!EmptyRgn(v)) {
        GrafPtr save;
        with_wport_clip(v, &save);
        draw_frame(w);
        SectRgn(v, rgn_of(w, wContRgn), cont);
        if (!EmptyRgn(cont)) {                  /* erase in the window's background colour */
            RGBColor bk;
            qd_port_back_color(w, &bk);
            RGBBackColor(&bk);
            EraseRgn(cont);
            BackColor(whiteColor);
            UnionRgn(rgn_of(w, wUpdateRgn), cont, rgn_of(w, wUpdateRgn));
        }
        end_wport(save);
    }
    DisposeRgn(v);
    DisposeRgn(cont);
}

void PaintBehind(WindowPtr start, RgnHandle clobbered)
{
    for (WindowPtr w = start; w; w = nx(w))
        PaintOne(w, clobbered);
    paint_desk(clobbered);
}

/* ---- activation ---- */
static void post_activate(WindowPtr w, bool on)
{
    for (int i = 0; i < npend; i++)             /* a later state replaces an earlier one */
        if (pend[i].w == w) {
            for (int j = i; j < npend - 1; j++)
                pend[j] = pend[j + 1];
            npend--;
            break;
        }
    if (npend < 8) {
        pend[npend].w = w;
        pend[npend++].active = on;
    }
}

static void redraw_frame(WindowPtr w)
{
    RgnHandle v = visible_area(w);
    SectRgn(v, rgn_of(w, wStrucRgn), v);
    GrafPtr save;
    with_wport_clip(v, &save);
    draw_frame(w);
    end_wport(save);
    DisposeRgn(v);
}

void HiliteWindow(WindowPtr w, bool on)
{
    if (!w || (bool)is_hilited(w) == on)
        return;
    wr8(w + wHilited, on);
    if (is_visible(w))
        redraw_frame(w);
}

/* Keep the highlighted window equal to the front window. */
static void update_front(void)
{
    WindowPtr f = front_of_all();
    if (f == cur_front)
        return;
    if (cur_front) {
        HiliteWindow(cur_front, false);
        post_activate(cur_front, false);
    }
    cur_front = f;
    if (f) {
        HiliteWindow(f, true);
        post_activate(f, true);
    }
}

static bool activate_event(EventRecord *e, bool remove)
{
    int k = 0;
    while (k < npend && wm_hooks.mine && !wm_hooks.mine(pend[k].w))
        k++;                                    /* another process's window */
    if (k == npend)
        return false;
    e->what = activateEvt;
    e->message = pend[k].w;
    e->modifiers = pend[k].active ? activeFlag : 0;
    if (remove) {
        for (int i = k; i < npend - 1; i++)
            pend[i] = pend[i + 1];
        npend--;
    }
    return true;
}

bool CheckUpdate(EventRecord *e)
{
    for (WindowPtr w = wlist; w; w = nx(w))
        if (is_visible(w) && !EmptyRgn(rgn_of(w, wUpdateRgn)) && (!wm_hooks.mine || wm_hooks.mine(w))) {
            e->what = updateEvt;
            e->message = w;
            return true;
        }
    return false;
}

static bool update_event(EventRecord *e, bool remove) { (void)remove; return CheckUpdate(e); }

/* ---- creating windows ---- */
/* The menu bar was hidden or shown (mm_hide_bar): the desktop takes in
 * its strip, or gives it back, as when a full-screen program on Mac OS
 * hid the bar. */
void PaintBehind(WindowPtr start, RgnHandle clobbered);
static void bar_changed(bool hidden)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(wport);
    Rect sr;
    GetPortRect(&sr);
    SetPort(save);
    SetRectRgn(gray, sr.left, hidden ? sr.top : kMenuBarHeight, sr.right, sr.bottom);
    calc_all_vis();
    if (hidden) {                               /* what is under the strip now shows */
        RgnHandle strip = NewRgn();
        SetRectRgn(strip, sr.left, sr.top, sr.right, kMenuBarHeight);
        PaintBehind(wlist, strip);
        DisposeRgn(strip);
    }
}

void InitWindows(void)
{
    GrafPtr save;
    GetPort(&save);
    wport = NewPortNative(true);
    Rect sr;
    GetPortRect(&sr);
    gray = NewRgn();
    SetRectRgn(gray, sr.left, kMenuBarHeight, sr.right, sr.bottom);
    wlist = cur_front = 0;
    nlinks = 0;
    npend = 0;
    em_hooks.activate_event = activate_event;
    em_hooks.update_event = update_event;
    mm_bar_hook = bar_changed;
    SetPort(save);
    paint_desk(gray);
}

static void link_behind(WindowPtr w, WindowPtr behind)
{
    if (behind == kFirstWindowOfClass || !wlist) {
        set_nx(w, wlist);
        wlist = w;
        relink();
        return;
    }
    WindowPtr x = wlist;
    if (behind == kLastWindowOfClass) {
        while (nx(x))
            x = nx(x);
    } else {
        while (x && x != behind)
            x = nx(x);
        if (!x)
            x = wlist;
    }
    set_nx(w, nx(x));
    set_nx(x, w);
    relink();
}

static void unlink_window(WindowPtr w)
{
    if (wlist == w)
        wlist = nx(w);
    else
        for (WindowPtr x = wlist; x; x = nx(x))
            if (nx(x) == w) {
                set_nx(x, nx(w));
                break;
            }
    drop_link(w);
    relink();
}

static void set_title_width(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(wport);
    TextFont(systemFont);
    TextSize(12);
    Handle th = rd32(w + wTitleHandle);
    wr16(w + wTitleWidth, th ? (uint16_t)StringWidth(G(deref(th))) : 0);
    SetPort(save);
}

static WindowPtr new_window(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible,
                            int16_t procID, WindowPtr behind, bool goAway, int32_t refCon, bool col)
{
    GrafPtr save;
    GetPort(&save);
    WindowPtr w = storage ? storage : NewPtrClear(kWindowRecordSize);
    if (!w)
        return 0;
    memset(G(w), 0, kWindowRecordSize);
    if (wm_hooks.created)
        wm_hooks.created(w);
    if (col)
        OpenCPort(w);
    else
        OpenPort(w);
    PortSize((int16_t)(bounds->right - bounds->left), (int16_t)(bounds->bottom - bounds->top));
    MovePortTo(bounds->left, bounds->top);
    wr16(w + wWindowKind, userKind);
    wr8(w + wGoAwayFlag, goAway);
    wr8(w + wSpareFlag, has_zoom(procID));
    wr32(w + wWindowDefProc, (uint32_t)(int32_t)procID);
    wr32(w + wRefCon, (uint32_t)refCon);
    wr32(w + wStrucRgn, NewRgn());
    wr32(w + wContRgn, NewRgn());
    wr32(w + wUpdateRgn, NewRgn());
    Handle th = NewHandle(1 + title[0]);
    if (th)
        memcpy(G(deref(th)), title, 1u + title[0]);
    wr32(w + wTitleHandle, th);
    Handle ws = NewHandleClear(WS_SIZE);
    if (ws) {
        wr_rect(deref(ws) + WS_USER, bounds);
        Rect std;
        GetRegionBounds(gray, &std);
        std.top = (int16_t)(std.top + TOP + 3);
        std.left = (int16_t)(std.left + BORDER + 3);
        std.bottom = (int16_t)(std.bottom - BORDER - 5);
        std.right = (int16_t)(std.right - BORDER - 5);
        wr_rect(deref(ws) + WS_STD, &std);
    }
    wr32(w + wDataHandle, ws);
    set_title_width(w);
    attach_def(w, procID);
    wdef(w, wNew, 0);
    calc_regions(w);
    link_behind(w, behind);
    SetPort(save);
    calc_all_vis();
    if (visible)
        ShowWindow(w);
    return w;
}

WindowPtr NewCWindow(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible,
                     int16_t procID, WindowPtr behind, bool goAway, int32_t refCon)
{
    return new_window(storage, bounds, title, visible, procID, behind, goAway, refCon, true);
}

/* As on a Mac with Colour QuickDraw, NewWindow makes a basic GrafPort. */
WindowPtr NewWindow(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible,
                    int16_t procID, WindowPtr behind, bool goAway, int32_t refCon)
{
    return new_window(storage, bounds, title, visible, procID, behind, goAway, refCon, false);
}

static WindowPtr get_new_window(int16_t id, Ptr storage, WindowPtr behind, bool col)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('W', 'I', 'N', 'D'), id, &len);
    /* boundsRect (8), procID (2), visible (1) + fill, goAwayFlag (1) + fill,
     * refCon (4), title (Str255), then an optional word-aligned positioning word */
    if (!r || len < 19 || len < 19 + r[18])
        return 0;
    Rect b = { (int16_t)be16(r), (int16_t)be16(r + 2), (int16_t)be16(r + 4), (int16_t)be16(r + 6) };
    int16_t proc = (int16_t)be16(r + 8);
    bool vis = r[10] || r[11], goAway = r[12] || r[13];       /* a byte and a fill byte each */
    int32_t ref = (int32_t)be32(r + 14);
    uint8_t title[256];
    int tl = r[18];
    title[0] = (uint8_t)tl;
    memcpy(title + 1, r + 19, (size_t)tl);
    int po = 19 + tl + ((19 + tl) & 1);         /* the positioning word is word aligned */
    uint16_t pos = len >= po + 2 ? be16(r + po) : 0;
    if (pos == 0x280a || pos == 0x300a) {       /* centre / alert position on the main screen */
        Rect s;
        GetRegionBounds(gray, &s);
        int wdt = b.right - b.left, hgt = b.bottom - b.top;
        int left = (s.left + s.right - wdt) / 2;
        int top = pos == 0x280a ? (s.top + s.bottom - hgt) / 2 : s.top + (s.bottom - s.top - hgt) / 3;
        b = (Rect){ (int16_t)top, (int16_t)left, (int16_t)(top + hgt), (int16_t)(left + wdt) };
    }
    return new_window(storage, &b, title, vis, proc, behind, goAway, ref, col);
}

WindowPtr GetNewCWindow(int16_t id, Ptr storage, WindowPtr behind) { return get_new_window(id, storage, behind, true); }
WindowPtr GetNewWindow(int16_t id, Ptr storage, WindowPtr behind) { return get_new_window(id, storage, behind, false); }

void CloseWindow(WindowPtr w)
{
    if (!w)
        return;
    HideWindow(w);
    wdef(w, wDispose, 0);
    detach_def(w);
    unlink_window(w);
    if (cur_front == w)
        cur_front = 0;
    for (int i = 0; i < npend; i++)
        if (pend[i].w == w) {
            for (int j = i; j < npend - 1; j++)
                pend[j] = pend[j + 1];
            npend--;
            i--;
        }
    DisposeRgn(rgn_of(w, wStrucRgn));
    DisposeRgn(rgn_of(w, wContRgn));
    DisposeRgn(rgn_of(w, wUpdateRgn));
    DisposeHandle(rd32(w + wTitleHandle));
    DisposeHandle(rd32(w + wDataHandle));
    GrafPtr cur;
    GetPort(&cur);
    CloseCPort(w);
    if (cur == w)
        SetPort(wport);
    update_front();
    if (wm_hooks.closed)
        wm_hooks.closed(w);
}

void DisposeWindow(WindowPtr w)
{
    CloseWindow(w);
    DisposePtr(w);
}

/* ---- showing, hiding, ordering ---- */
void ShowWindow(WindowPtr w)
{
    if (!w || is_visible(w))
        return;
    wr8(w + wVisible, 1);
    calc_regions(w);
    if (wm_hooks.showing) {
        Rect f;
        GetRegionBounds(rgn_of(w, wStrucRgn), &f);
        wm_hooks.showing(w, &f);
    }
    calc_all_vis();
    if (front_of_all() == w)
        wr8(w + wHilited, 0);                   /* update_front highlights it */
    PaintOne(w, rgn_of(w, wStrucRgn));
    update_front();
}

void HideWindow(WindowPtr w)
{
    if (!w || !is_visible(w))
        return;
    if (wm_hooks.going)
        wm_hooks.going(w, WM_HIDE, false);
    RgnHandle was = visible_area(w);
    SectRgn(was, rgn_of(w, wStrucRgn), was);
    wr8(w + wVisible, 0);
    calc_all_vis();
    PaintBehind(nx(w), was);
    SetEmptyRgn(rgn_of(w, wUpdateRgn));
    DisposeRgn(was);
    update_front();
    if (wm_hooks.going)
        wm_hooks.going(w, WM_HIDE, true);
}

void ShowHide(WindowPtr w, bool show) { if (show) ShowWindow(w); else HideWindow(w); }

/* Re-ordering: remember what each window (and the desktop) showed, change
 * the order, then repaint only what each one newly gained. */
#define MAXTRACK 32
struct before { WindowPtr w[MAXTRACK]; RgnHandle vis[MAXTRACK]; int n; RgnHandle desk; };

static void shown_area(WindowPtr w, RgnHandle out)
{
    RgnHandle a = visible_area(w);
    SectRgn(a, rgn_of(w, wStrucRgn), out);
    DisposeRgn(a);
}

static void remember(struct before *b)
{
    b->n = 0;
    for (WindowPtr w = wlist; w && b->n < MAXTRACK; w = nx(w)) {
        b->w[b->n] = w;
        b->vis[b->n] = NewRgn();
        if (is_visible(w))
            shown_area(w, b->vis[b->n]);
        b->n++;
    }
    b->desk = visible_area(0);
}

static void repaint_gains(struct before *b)
{
    calc_all_vis();
    RgnHandle now = NewRgn();
    for (int i = 0; i < b->n; i++) {
        if (is_visible(b->w[i])) {
            shown_area(b->w[i], now);
            DiffRgn(now, b->vis[i], now);
            if (!EmptyRgn(now))
                PaintOne(b->w[i], now);
        }
        DisposeRgn(b->vis[i]);
    }
    RgnHandle d = visible_area(0);
    DiffRgn(d, b->desk, d);
    if (!EmptyRgn(d))
        paint_desk(d);
    DisposeRgn(d);
    DisposeRgn(b->desk);
    DisposeRgn(now);
}

void BringToFront(WindowPtr w)
{
    if (!w || wlist == w)
        return;
    struct before b;
    remember(&b);
    unlink_window(w);
    link_behind(w, kFirstWindowOfClass);
    repaint_gains(&b);
}

void SendBehind(WindowPtr w, WindowPtr behind)
{
    if (!w || w == behind)
        return;
    struct before b;
    remember(&b);
    unlink_window(w);
    link_behind(w, behind ? behind : kLastWindowOfClass);
    repaint_gains(&b);
    update_front();
}

void SelectWindow(WindowPtr w)
{
    if (!w)
        return;
    BringToFront(w);
    update_front();
}

/* ---- finding ---- */
static int hit(WindowPtr w, Point p)
{
    int pr = proc_of(w);
    Rect c, r;
    wm_content_rect(w, &c);
    if (has_title(pr) && is_hilited(w) && doc_like(pr)) {
        if (has_box(w, inGoAway) && (box_rect(w, inGoAway, &r), PtInRect(p, &r)))
            return inGoAway;
        if (has_box(w, inZoomIn) && (box_rect(w, inZoomIn, &r), PtInRect(p, &r))) {
            uint32_t d = wsdata(w);
            Rect std;
            if (d) rd_rect(d + WS_STD, &std);
            return d && EqualRect(&c, &std) ? inZoomIn : inZoomOut;
        }
        if (box_rect(w, inCollapseBox, &r), PtInRect(p, &r))
            return inCollapseBox;
    }
    if (!IsWindowCollapsed(w) && PtInRect(p, &c)) {
        Rect g = { (int16_t)(c.bottom - GROW), (int16_t)(c.right - GROW), c.bottom, c.right };
        if (has_grow(pr) && is_hilited(w) && PtInRect(p, &g))
            return inGrow;
        return inContent;
    }
    return has_title(pr) ? inDrag : inContent;
}

int16_t FindWindowPart(Point p, WindowPtr *wp)
{
    *wp = 0;
    if (p.v >= 0 && p.v < kMenuBarHeight)
        return inMenuBar;
    for (WindowPtr w = wlist; w; w = nx(w))
        if (is_visible(w) && PtInRgn(p, rgn_of(w, wStrucRgn))) {
            if (is_custom(w)) {                 /* wInContent (1)... wInCollapseBox (9): FindWindow's part - 2 */
                int32_t r = wdef(w, wHit, pt_param(p));
                if (r <= 0 || r > 9)
                    continue;
                *wp = w;
                return (int16_t)(r + 2);
            }
            *wp = w;
            return (int16_t)hit(w, p);
        }
    return inDesk;
}

/* A desk accessory's window (windowKind negative, the driver's reference
 * number) is inSysWindow wherever it is hit: the application passes the
 * click to SystemClick (Inside Macintosh Volume I, "The Window Manager"). */
int16_t FindWindow(Point p, WindowPtr *wp)
{
    int16_t part = FindWindowPart(p, wp);
    if (*wp && part != inDesk && (int16_t)rd16(*wp + wWindowKind) < 0)
        return inSysWindow;
    return part;
}

/* ---- moving and sizing ---- */
static void place(WindowPtr w, int left, int top)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    MovePortTo((int16_t)left, (int16_t)top);
    SetPort(save);
}

void MoveWindow(WindowPtr w, int16_t h, int16_t v, bool front)
{
    Rect c;
    wm_content_rect(w, &c);
    int dh = h - c.left, dv = v - c.top;
    if (dh || dv) {
        if (!is_visible(w)) {
            place(w, h, v);
            calc_regions(w);
        } else {
            RgnHandle was = visible_area(w), now, keep = NewRgn(), t = NewRgn();
            SectRgn(was, rgn_of(w, wStrucRgn), was);
            place(w, h, v);
            calc_regions(w);
            calc_all_vis();
            OffsetRgn(rgn_of(w, wUpdateRgn), (int16_t)dh, (int16_t)dv);
            now = visible_area(w);
            SectRgn(now, rgn_of(w, wStrucRgn), now);
            /* what was on the screen and still is: move the pixels */
            CopyRgn(was, keep);
            OffsetRgn(keep, (int16_t)dh, (int16_t)dv);
            SectRgn(keep, now, keep);
            /* ...except where it had pending updates */
            SectRgn(keep, rgn_of(w, wUpdateRgn), t);
            DiffRgn(keep, t, keep);
            if (qd_night && qd_glass) {         /* the glass shows something else there */
                if (!qd_night_port || qd_night_port(w))
                    SetEmptyRgn(keep);
                else
                    SectRgn(keep, rgn_of(w, wContRgn), keep);
            }
            if (!EmptyRgn(keep)) {
                GrafPtr save;
                Rect d, s;
                GetRegionBounds(keep, &d);
                s = d;
                OffsetRect(&s, (int16_t)-dh, (int16_t)-dv);
                Rect big = { -32767, -32767, 32767, 32767 };
                GetPort(&save);
                SetPort(wport);
                ClipRect(&big);
                CopyBits(wport + gpPortBits, wport + gpPortBits, &s, &d, srcCopy, keep);
                SetPort(save);
            }
            DiffRgn(now, keep, t);
            PaintOne(w, t);
            DiffRgn(was, rgn_of(w, wStrucRgn), t);
            PaintBehind(nx(w), t);
            DisposeRgn(was); DisposeRgn(now); DisposeRgn(keep); DisposeRgn(t);
        }
    }
    if (front)
        SelectWindow(w);
}

/* Change the content size or collapse state, then repaint what changed. */
static void reshape(WindowPtr w, void (*change)(WindowPtr, int, int), int a, int b, bool update)
{
    if (!is_visible(w)) {
        change(w, a, b);
        calc_regions(w);
        calc_all_vis();
        return;
    }
    RgnHandle was = visible_area(w), oldc = NewRgn(), t = NewRgn(), upd = NewRgn();
    SectRgn(was, rgn_of(w, wStrucRgn), was);
    CopyRgn(rgn_of(w, wContRgn), oldc);
    CopyRgn(rgn_of(w, wUpdateRgn), upd);
    change(w, a, b);
    calc_regions(w);
    calc_all_vis();
    /* redraw the frame everywhere; content only where it is new */
    RgnHandle now = visible_area(w);
    SectRgn(now, rgn_of(w, wStrucRgn), now);
    SectRgn(oldc, rgn_of(w, wContRgn), oldc);
    DiffRgn(now, oldc, t);
    PaintOne(w, t);
    if (!update) {
        CopyRgn(upd, rgn_of(w, wUpdateRgn));
        SectRgn(rgn_of(w, wUpdateRgn), rgn_of(w, wContRgn), rgn_of(w, wUpdateRgn));
    }
    DiffRgn(was, rgn_of(w, wStrucRgn), t);
    PaintBehind(nx(w), t);
    DisposeRgn(was); DisposeRgn(oldc); DisposeRgn(t); DisposeRgn(upd); DisposeRgn(now);
}

static void do_size(WindowPtr w, int width, int height)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    PortSize((int16_t)width, (int16_t)height);
    SetPort(save);
}

void SizeWindow(WindowPtr w, int16_t width, int16_t height, bool update)
{
    if (width <= 0 || height <= 0)
        return;
    reshape(w, do_size, width, height, update);
}

static void do_collapse(WindowPtr w, int on, int unused)
{
    (void)unused;
    uint32_t d = wsdata(w);
    if (d)
        wr16(d + WS_FLAGS, (uint16_t)(on ? rd16(d + WS_FLAGS) | WF_COLLAPSED : rd16(d + WS_FLAGS) & ~WF_COLLAPSED));
}

bool wm_doc_like(WindowPtr w) { return doc_like(proc_of(w)); }

void CollapseWindow(WindowPtr w, bool collapse)
{
    if (!doc_like(proc_of(w)) || IsWindowCollapsed(w) == collapse)
        return;
    enum wm_going what = collapse ? WM_FOLD : WM_UNFOLD;
    bool tell = wm_hooks.going && is_visible(w);
    if (tell)
        wm_hooks.going(w, what, false);
    reshape(w, do_collapse, collapse, 0, true);
    if (tell)
        wm_hooks.going(w, what, true);
}

void ZoomWindow(WindowPtr w, int16_t part, bool front)
{
    uint32_t d = wsdata(w);
    if (!d)
        return;
    Rect c, to;
    wm_content_rect(w, &c);
    if (part == inZoomOut) {
        wr_rect(wsdata(w) + WS_USER, &c);
        rd_rect(wsdata(w) + WS_STD, &to);
    } else {
        rd_rect(d + WS_USER, &to);
    }
    MoveWindow(w, to.left, to.top, false);
    SizeWindow(w, (int16_t)(to.right - to.left), (int16_t)(to.bottom - to.top), true);
    if (front)
        SelectWindow(w);
}

/* ---- tracking ---- */
enum { MANY = 512 };
static bool floating;                   /* one is shown above the windows (wm_hooks.outline) */

static bool float_outline(RgnHandle edge)
{
    static Rect box[MANY];
    if (floating) {                     /* the second time takes it away */
        floating = false;
        return wm_hooks.outline(NULL, 0);
    }
    struct nrgn e, g, both;
    nr_init(&e); nr_init(&g); nr_init(&both);
    nr_from_handle(&e, edge);
    nr_from_handle(&g, gray);
    nr_op(&e, &g, NR_SECT, &both);
    int n = 0;
    bool fits = true;
    for (int i = 0; i < both.nb && fits; i++)
        for (int k = 0; k < both.b[i].n && fits; k++) {
            const struct nspan *s = &both.s[both.b[i].first + k];
            fits = n < MANY;
            if (fits)
                box[n++] = (Rect){ (int16_t)both.b[i].top, (int16_t)s->l, (int16_t)both.b[i].bot, (int16_t)s->r };
        }
    nr_free(&e); nr_free(&g); nr_free(&both);
    return fits && (floating = wm_hooks.outline(box, n));
}

void wm_outline_gone(void)
{
    if (floating)
        wm_hooks.outline(NULL, 0);
    floating = false;
}

static void xor_outline(RgnHandle r)
{
    RgnHandle in = NewRgn();
    CopyRgn(r, in);
    InsetRgn(in, 1, 1);
    DiffRgn(r, in, in);
    if (wm_hooks.outline && float_outline(in)) {
        DisposeRgn(in);
        return;
    }
    PenMode(patXor);
    PenPat(&qdGray);
    color(0);
    PaintRgn(in);
    PenNormal();
    DisposeRgn(in);
}

/* For the Drag Manager: a gray outline drawn and taken away (by drawing
 * it again) on the screen below the menu bar, as DragGrayRgn draws its. */
void wm_xor_outline(RgnHandle r)
{
    GrafPtr save;
    with_wport_clip(gray, &save);
    xor_outline(r);
    end_wport(save);
}

static Point pin(Point p, const Rect *r)
{
    p.h = (int16_t)MAX(r->left, MIN(r->right - 1, p.h));
    p.v = (int16_t)MAX(r->top, MIN(r->bottom - 1, p.v));
    return p;
}

bool (*wm_drag_spring)(Point mouse, bool act);

int wm_outlining;                       /* an outline is on the screen: see process.c */

int32_t DragGrayRgn(RgnHandle r, Point start, const Rect *limit, const Rect *slop, int16_t axis)
{
    GrafPtr save;
    with_wport_clip(gray, &save);
    RgnHandle o = NewRgn();
    CopyRgn(r, o);
    xor_outline(o);
    wm_outlining++;
    Point cur = start;
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        Point q = pin(p, limit);
        if (axis == 1) q.v = start.v;                   /* hAxisOnly */
        if (axis == 2) q.h = start.h;                   /* vAxisOnly */
        if (q.h != cur.h || q.v != cur.v) {
            xor_outline(o);
            OffsetRgn(o, (int16_t)(q.h - cur.h), (int16_t)(q.v - cur.v));
            xor_outline(o);
            cur = q;
        }
        if (!up && wm_drag_spring && wm_drag_spring(p, false)) {
            xor_outline(o);
            end_wport(save);
            wm_drag_spring(p, true);
            with_wport_clip(gray, &save);
            xor_outline(o);
        }
        if (up) {
            wm_outlining--;
            xor_outline(o);
            DisposeRgn(o);
            end_wport(save);
            if (!PtInRect(p, slop))
                return (int32_t)0x80008000;
            return (int32_t)((uint32_t)(uint16_t)(cur.v - start.v) << 16 | (uint16_t)(cur.h - start.h));
        }
    }
}

void DragWindow(WindowPtr w, Point start, const Rect *bounds)
{
    if (!(em_modifiers() & cmdKey))
        SelectWindow(w);
    Rect lim = *bounds;
    int32_t off = DragGrayRgn(rgn_of(w, wStrucRgn), start, &lim, &lim, 0);
    if (off == (int32_t)0x80008000 || !off)
        return;
    int dh = (int16_t)(off & 0xffff), dv = (int16_t)(off >> 16);
    Rect c;
    wm_content_rect(w, &c);
    MoveWindow(w, (int16_t)(c.left + dh), (int16_t)(c.top + dv), false);
}

int32_t GrowWindow(WindowPtr w, Point start, const Rect *size)
{
    Rect c, f;
    wm_content_rect(w, &c);
    frame_rect(w, &f);
    int w0 = c.right - c.left, h0 = c.bottom - c.top, nw = w0, nh = h0;
    GrafPtr save;
    with_wport_clip(gray, &save);
    RgnHandle o = NewRgn(), t = NewRgn();
    bool cust = is_custom(w);
    Ptr gr = cust ? NewPtr(8) : 0;              /* wGrow's rectangle, for the 'WDEF' */
    if (cust) {
        PenNormal();
        PenMode(patXor);
        PenPat(&qdGray);
    }
    #define OUTLINE() do { \
        if (cust) { \
            if (gr) { wr_rect(gr, &(Rect){ c.top, c.left, (int16_t)(c.top + nh), (int16_t)(c.left + nw) }); \
                      wdef(w, wGrow, (int32_t)gr); } \
            break; } \
        SetRectRgn(o, f.left, f.top, (int16_t)(c.left + nw + SIDE), (int16_t)(c.top + nh + SIDE)); \
        SetRectRgn(t, c.left, c.top, (int16_t)(c.left + nw), (int16_t)(c.top + nh)); \
        XorRgn(o, t, o); xor_outline(o); } while (0)
    wm_outlining++;
    OUTLINE();
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        int ww = MAX(size->left, MIN(size->right, w0 + p.h - start.h));
        int hh = MAX(size->top, MIN(size->bottom, h0 + p.v - start.v));
        if (ww != nw || hh != nh) {
            OUTLINE();
            nw = ww;
            nh = hh;
            OUTLINE();
        }
        if (up)
            break;
    }
    wm_outlining--;
    OUTLINE();
    #undef OUTLINE
    if (gr) {
        DisposePtr(gr);
        PenNormal();
    }
    DisposeRgn(o);
    DisposeRgn(t);
    end_wport(save);
    if (nw == w0 && nh == h0)
        return 0;
    return (int32_t)((uint32_t)nh << 16 | (uint16_t)nw);
}

static bool track(WindowPtr w, int part)
{
    GrafPtr save;
    RgnHandle v = visible_area(w);
    with_wport_clip(v, &save);
    Rect r;
    box_rect(w, part, &r);
    bool in = true;
    draw_box(w, part, true);
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        bool now = PtInRect(up ? e.where : em_mouse(), &r);
        if (now != in) {
            in = now;
            draw_box(w, part, in);
        }
        if (up)
            break;
    }
    if (in)
        draw_box(w, part, false);
    end_wport(save);
    DisposeRgn(v);
    return in;
}

/* A box of a window with a 'WDEF': wDraw with the part's code toggles its
 * highlight, and wHit says whether the pointer is still in it. */
static bool track_custom(WindowPtr w, int part)
{
    int code = part - 2;
    GrafPtr save;
    RgnHandle v = visible_area(w);
    with_wport_clip(v, &save);
    bool in = true;
    wdef(w, wDraw, code);
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        int32_t r = wdef(w, wHit, pt_param(up ? e.where : em_mouse()));
        bool now = r == code || ((code == 5 || code == 6) && (r == 5 || r == 6));
        if (now != in) {
            in = now;
            wdef(w, wDraw, code);
        }
        if (up)
            break;
    }
    if (in)
        wdef(w, wDraw, code);
    end_wport(save);
    DisposeRgn(v);
    return in;
}

bool TrackGoAway(WindowPtr w, Point p)
{
    (void)p;
    return is_custom(w) ? track_custom(w, inGoAway) : track(w, inGoAway);
}

bool TrackBox(WindowPtr w, Point p, int16_t part)
{
    (void)p;
    if (is_custom(w))
        return track_custom(w, part);
    return track(w, part == inZoomOut ? inZoomIn : part);
}

void DrawGrowIcon(WindowPtr w)
{
    if (is_custom(w)) {
        if (!is_visible(w))
            return;
        GrafPtr save;
        GetPort(&save);
        SetPort(w);
        wdef(w, wDrawGIcon, 0);
        SetPort(save);
        return;
    }
    if (!is_visible(w) || IsWindowCollapsed(w) || !has_grow(proc_of(w)))
        return;
    Rect c;
    wm_content_rect(w, &c);
    RgnHandle v = visible_area(w);
    SectRgn(v, rgn_of(w, wContRgn), v);
    /* the window's own clip counts too: programs set it to be rid of the
     * lines where they have no scroll bar */
    Rect b = port_bounds(w);
    OffsetRgn(v, b.left, b.top);
    SectRgn(v, rgn_of(w, gpClipRgn), v);
    OffsetRgn(v, (int16_t)-b.left, (int16_t)-b.top);
    GrafPtr save;
    with_wport_clip(v, &save);
    int l = c.right - GROW, t = c.bottom - GROW;
    bool page = NIGHT, night = qd_night;                /* at night a program's page is still white, so its corner is too */
    qd_night = false;
    uint32_t edge = page ? 0xd4d4e2 : ROUNDED ? theme_mix(C_PLAT_DK, C_PLAT, 60) : 0x000000;
    fill(l - 1, c.top, l, c.bottom, edge);              /* scroll bar edges */
    fill(c.left, t - 1, c.right, t, edge);
    fill(l, t, c.right, c.bottom, page ? 0xf4f4fa : C_PLAT);
    if (is_hilited(w) && (LOOK == LOOK_SEVEN || LOOK == LOOK_MONO)) {  /* one square in front of another */
        fill(l + 5, t + 5, l + 13, t + 13, 0x000000);
        fill(l + 6, t + 6, l + 12, t + 12, 0xffffff);
        fill(l + 2, t + 2, l + 9, t + 9, 0x000000);
        fill(l + 3, t + 3, l + 8, t + 8, 0xffffff);
    } else if (is_hilited(w) && (ROUNDED)) {
        for (int k = 3; k < 12; k++)
            for (int j = 0; j < 3; j++)
                if (k + 4 * j < 12)
                    fill(l + 14 - k, t + 2 + k + 4 * j, l + 15 - k, t + 3 + k + 4 * j, 0x9a9eac);
    } else if (is_hilited(w)) {
        bevel(l, t, c.right, c.bottom, 0xffffff, C_PLAT_DK);
        for (int k = 0; k < 3; k++) {                   /* ridges */
            int x = l + 4 + 3 * k, y = t + 4 + 3 * k;
            fill(x, y, c.right - 3, y + 1, C_SHADOW);
            fill(x, y, x + 1, c.bottom - 3, C_SHADOW);
        }
    }
    qd_night = night;
    end_wport(save);
    DisposeRgn(v);
}

/* ---- titles, refCon ---- */
void SetWTitle(WindowPtr w, const uint8_t *t)
{
    Handle th = rd32(w + wTitleHandle);
    if (!th)
        return;
    SetHandleSize(th, 1 + t[0]);
    if (MemError())
        return;
    memcpy(G(deref(th)), t, 1u + t[0]);
    set_title_width(w);
    if (is_visible(w) && has_title(proc_of(w)))
        redraw_frame(w);
}

void GetWTitle(WindowPtr w, uint8_t *t)
{
    Handle th = rd32(w + wTitleHandle);
    t[0] = 0;
    if (th)
        memcpy(t, G(deref(th)), 1u + rd8(deref(th)));
}

void SetWRefCon(WindowPtr w, int32_t r) { wr32(w + wRefCon, (uint32_t)r); }
int32_t GetWRefCon(WindowPtr w) { return (int32_t)rd32(w + wRefCon); }
int16_t GetWVariant(WindowPtr w) { return (int16_t)(proc_of(w) & 15); }

/* ---- update regions ---- */
static void port_offset(GrafPtr p, int *dh, int *dv)
{
    Rect b;
    b = port_bounds(p);
    *dh = -b.left;
    *dv = -b.top;
}

static bool cur_window(WindowPtr *w)
{
    GrafPtr p;
    GetPort(&p);
    for (WindowPtr x = wlist; x; x = nx(x))
        if (x == p) {
            *w = x;
            return true;
        }
    return false;
}

static void inval(RgnHandle local, bool add)
{
    WindowPtr w;
    if (!cur_window(&w))
        return;
    int dh, dv;
    port_offset(w, &dh, &dv);
    RgnHandle g = NewRgn();
    CopyRgn(local, g);
    OffsetRgn(g, (int16_t)dh, (int16_t)dv);
    if (add) {
        SectRgn(g, rgn_of(w, wContRgn), g);
        UnionRgn(rgn_of(w, wUpdateRgn), g, rgn_of(w, wUpdateRgn));
    } else {
        DiffRgn(rgn_of(w, wUpdateRgn), g, rgn_of(w, wUpdateRgn));
    }
    DisposeRgn(g);
}

void InvalRgn(RgnHandle r) { inval(r, true); }
void ValidRgn(RgnHandle r) { inval(r, false); }
void InvalRect(const Rect *r) { RgnHandle t = NewRgn(); RectRgn(t, r); inval(t, true); DisposeRgn(t); }
void ValidRect(const Rect *r) { RgnHandle t = NewRgn(); RectRgn(t, r); inval(t, false); DisposeRgn(t); }

void BeginUpdate(WindowPtr w)
{
    int i = 0;
    while (i < 4 && updating[i].w)
        i++;
    if (i == 4)
        return;
    RgnHandle save = NewRgn(), u = NewRgn();
    CopyRgn(rgn_of(w, gpVisRgn), save);
    updating[i].w = w;
    updating[i].vis = save;
    int dh, dv;
    port_offset(w, &dh, &dv);
    CopyRgn(rgn_of(w, wUpdateRgn), u);
    OffsetRgn(u, (int16_t)-dh, (int16_t)-dv);
    SectRgn(rgn_of(w, gpVisRgn), u, rgn_of(w, gpVisRgn));
    SetEmptyRgn(rgn_of(w, wUpdateRgn));
    DisposeRgn(u);
}

void EndUpdate(WindowPtr w)
{
    for (int i = 0; i < 4; i++)
        if (updating[i].w == w) {
            CopyRgn(updating[i].vis, rgn_of(w, gpVisRgn));
            DisposeRgn(updating[i].vis);
            updating[i].w = 0;
            calc_all_vis();                     /* in case the window list changed meanwhile */
            return;
        }
}
