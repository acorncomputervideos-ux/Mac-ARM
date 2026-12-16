/*
 * The Drag Manager for 68k programs (0.61, between programs and with the
 * Finder since 0.62) - clean-room, after Inside Macintosh: Drag and Drop.
 * One trap, _DragDispatch ($ABED), with the routine's selector in D0; the
 * names, selectors, parameters, error codes, constants and flavour
 * layouts are the Multiversal Interfaces' (DragMgr.yaml).
 *
 *  - A drag (DragRef) is a small block in the heap of the program that
 *    made it, which only names it; its items, their flavours and the data
 *    are kept here, in one table for all programs, so that any program
 *    the drag passes over can read it. AddDragItemFlavor with no data
 *    promises it: GetFlavorData then calls the drag's send procedure
 *    (SetDragSendProc), in the program that made the drag, which gives
 *    the data with SetDragItemFlavorData.
 *  - Tracking and receive handlers belong to a window, or (window NULL)
 *    to all the program's windows. TrackDrag follows the mouse until the
 *    button comes up, with a gray outline of the drag's region, and calls
 *    the tracking handlers of the window under the mouse - whichever
 *    program's it is - with the messages enter handler, enter window, in
 *    window (as the mouse moves), leave window and leave handler; when
 *    the button comes up over a window, its tracking handlers get leave
 *    window and leave handler, then its receive handlers are called, the
 *    window's own first, until one returns noErr. TrackDrag then returns
 *    noErr, else dragNotAcceptedErr. Another program's handlers run as
 *    that program: the Process Manager makes it the current one (its
 *    port, resource files, heap and low memory) while they run.
 *  - ShowDragHilite inverts a frame three pixels wide inside (or outside)
 *    the given region of the window being tracked; HideDragHilite inverts
 *    it back.
 *  - Dropped on the Finder (a folder or volume icon in its window, a
 *    volume on the desktop): the drop location becomes the folder, and
 *    the Finder takes each item's flavorTypeHFS ('hfs ') file - moved
 *    there on its own volume, else copied, as the Finder does with its
 *    own drags - or makes the file a flavorTypePromiseHFS ('phfs') item
 *    promises (it asks for the promised flavour, and the program makes
 *    the file at the drop location), or saves a 'TEXT' item as a text
 *    clipping. A drag of icons in the Finder is a drag too, with an
 *    'hfs ' flavour for each file, so programs' windows can take files.
 *
 * What is Ninefold's own: the drop location the Finder gives is a 'fss '
 * descriptor (an FSSpec) of the folder, where a Mac's Finder gives an
 * alias; a text clipping is a plain text document (type 'TEXT', named by
 * the 'clnm' flavour, else "Clipping"), which Ninefold's Finder opens
 * itself. The Finder takes drops in its window and on volume icons, not
 * on the desktop itself. Dropped on the Bin (since 0.68), a drag's files
 * ('hfs ' items) go in their volumes' Bins, as with the Finder's own
 * drags; the Bin takes nothing else. While a program's drag is over a
 * place the Finder takes drops in, the Finder frames it (finder_hilite,
 * since 0.67). The drag's image and its drawing and input procedures are
 * kept but not used: the outline is always the gray outline.
 * WaitMouseMoved says the mouse moved once it is 4 pixels or
 * more from where it was, in either direction. ZoomRects and ZoomRegion
 * draw nothing. Limits: DRAG_MAXD drags and DRAG_MAXH handlers a program,
 * DRAG_MAXI items a drag, DRAG_MAXF flavours an item, a megabyte of data
 * a flavour.
 *
 * Native programs (since 0.66; src/toolbox/nfdrag.h) take part in the
 * same drags: the native calls at the end of this file work on the same
 * records, a native program's handlers (C functions, kept in a table of
 * their own by process) are called as that program, and its windows are
 * targets like any program's. A native sender gives its data when it adds
 * a flavour, or (0.70) promises it (data NULL) and gives it from the send
 * procedure it set with SetDragSendProc, called as that program when a
 * receiver asks.
 */
#include "toolbox/theme.h"
#define NFDRAG_CORE
#include "toolbox/nfdrag.h"             /* the names, codes and the native calls */

#define DRAG_MAXD 4
#define DRAG_MAXALL 16                  /* drags of all programs at once */
#define DRAG_MAXH 16
#define DRAG_MAXI 64
#define DRAG_MAXF 16
#define DRAG_MAXDATA (1u << 20)


struct dflavor { uint32_t type, flags, size; uint8_t *data; bool promised; };
struct ditem { uint32_t ref; Rect bounds; int nf; struct dflavor f[DRAG_MAXF]; };
struct dragrec {
    uint32_t ref;                       /* the DragRef: a block in the owner's heap */
    struct mac68k_app *owner;           /* the program that made it; NULL: the Finder */
    int nowner;                         /* or the native process that made it (owner NULL) */
    int ni;
    struct ditem items[DRAG_MAXI];
    uint32_t send, send_rc, input, input_rc, draw, draw_rc, image_pm, image_rgn, image_flags, behaviors;
    void (*nsend)(void);                /* a native maker's send procedure (0.70), and its refcon */
    void *nsend_rc;
    Point origin, mouse;
    int16_t mods, mods_down, mods_up;
    uint32_t attrs, win;                /* attributes; the window being tracked */
    uint8_t drop[8];                    /* the drop location, an AEDesc */
    bool drop_ours;                     /* its handle is the Drag Manager's (the Finder's drop) */
    RgnHandle hilite;                   /* shown in win, or 0 */
};
struct mac68k_drag {
    struct { uint32_t proc, win, refcon; bool receive; } h[DRAG_MAXH];
};
static struct dragrec *drag_all[DRAG_MAXALL];

/* native programs' handlers: C functions, of process `proc` */
#define DRAG_MAXNH 64
typedef int16_t (*drag_ntrack_fn)(int16_t message, uint32_t win, void *refcon, uint32_t drag);
typedef int16_t (*drag_nreceive_fn)(uint32_t win, void *refcon, uint32_t drag);
static struct { int proc; void (*fn)(void); uint32_t win; void *refcon; bool receive; } drag_nh[DRAG_MAXNH];

static void *drag_alloc(size_t n)
{
#ifdef HOST_TEST
    void *p = malloc(n);
#else
    void *p = kmalloc(n);
#endif
    if (p)
        memset(p, 0, n);
    return p;
}

static void drag_release(void *p)
{
#ifdef HOST_TEST
    free(p);
#else
    kfree(p);
#endif
}

static struct mac68k_drag *drag_get(struct mac68k_app *app)
{
    if (!app->drag)
        app->drag = drag_alloc(sizeof *app->drag);
    return app->drag;
}

static void drag_dispose(struct dragrec *d)
{
    for (int i = 0; i < DRAG_MAXALL; i++)
        if (drag_all[i] == d)
            drag_all[i] = NULL;
    for (int i = 0; i < d->ni; i++)
        for (int k = 0; k < d->items[i].nf; k++)
            drag_release(d->items[i].f[k].data);
    if (d->hilite)
        DisposeRgn(d->hilite);
    if (d->drop_ours)
        DisposeHandle((uint32_t)d->drop[4] << 24 | (uint32_t)d->drop[5] << 16 | (uint32_t)d->drop[6] << 8 | d->drop[7]);
    drag_release(d);
}

static void drag_free(struct mac68k_app *app)
{
    for (int i = 0; i < DRAG_MAXALL; i++)
        if (drag_all[i] && drag_all[i]->owner == app)
            drag_dispose(drag_all[i]);
    drag_release(app->drag);
    app->drag = NULL;
}

/* a new drag of `owner`'s, or native process np's (owner NULL, np 0:
 * the Finder's), named by a block in the current heap */
static struct dragrec *drag_new(struct mac68k_app *owner, int np)
{
    int slot = -1, mine = 0;
    for (int i = 0; i < DRAG_MAXALL; i++) {
        if (!drag_all[i] && slot < 0)
            slot = i;
        if (drag_all[i] && drag_all[i]->owner == owner && drag_all[i]->nowner == np)
            mine++;
    }
    if (slot < 0 || ((owner || np) && mine >= DRAG_MAXD))
        return NULL;
    Ptr ref = NewPtrClear(4);
    struct dragrec *n = ref ? drag_alloc(sizeof *n) : NULL;
    if (!n) {
        if (ref)
            DisposePtr(ref);
        return NULL;
    }
    n->ref = ref;
    n->owner = owner;
    n->nowner = owner ? 0 : np;
    memcpy(n->drop, "null", 4);                    /* typeNull, no data (dataHandle 0) */
    drag_all[slot] = n;
    return n;
}

static struct dragrec *drag_find(uint32_t ref)
{
    if (!ref)
        return NULL;
    for (int i = 0; i < DRAG_MAXALL; i++)
        if (drag_all[i] && drag_all[i]->ref == ref)
            return drag_all[i];
    return NULL;
}

static struct ditem *drag_item(struct dragrec *d, uint32_t ref)
{
    for (int i = 0; i < d->ni; i++)
        if (d->items[i].ref == ref)
            return &d->items[i];
    return NULL;
}

static struct dflavor *drag_flavor(struct ditem *it, uint32_t type)
{
    for (int k = 0; k < it->nf; k++)
        if (it->f[k].type == type)
            return &it->f[k];
    return NULL;
}

/* put n bytes from `src` at offset off of a flavour's data */
static int16_t flavor_put_native(struct dflavor *f, const uint8_t *src, uint32_t n, uint32_t off)
{
    if (n > DRAG_MAXDATA || off > DRAG_MAXDATA - n)
        return -108;                                    /* memFullErr */
    uint32_t end = off + n;
    if (end > f->size || !f->data) {
        uint8_t *bigger = drag_alloc(end ? end : 1);
        if (!bigger)
            return -108;
        if (f->data)
            memcpy(bigger, f->data, f->size);
        drag_release(f->data);
        f->data = bigger;
        if (end > f->size)
            f->size = end;
    }
    if (n)
        memcpy(f->data + off, src, n);
    f->promised = false;
    return 0;
}

/* the same from guest address src */
static int16_t flavor_put(struct dflavor *f, uint32_t src, uint32_t n, uint32_t off)
{
    if (n && !ok_range(src, n))
        return -50;                                     /* paramErr */
    return flavor_put_native(f, n ? G(src) : NULL, n, off);
}

/* ---- running as another program for a moment ---- */
static int drag_enter(struct mac68k_app *a)
{
    if (!a || a == mac68k_current || !mac68k_hooks.drag_enter)
        return -2;
    return mac68k_hooks.drag_enter(a);
}

static void drag_leave(int tok)
{
    if (tok != -2 && mac68k_hooks.drag_leave)
        mac68k_hooks.drag_leave(tok);
}

static int16_t call_tracking(struct mac68k_app *app, uint32_t proc, int16_t msg, uint32_t win, uint32_t rc, uint32_t drag)
{
    uint32_t args[] = { (uint16_t)msg, win, rc, drag };
    uint8_t sizes[] = { 2, 4, 4, 4 };
    return (int16_t)call68k(app, proc, 2, args, sizes, 4);
}

static int16_t call_receive(struct mac68k_app *app, uint32_t proc, uint32_t win, uint32_t rc, uint32_t drag)
{
    uint32_t args[] = { win, rc, drag };
    uint8_t sizes[] = { 4, 4, 4 };
    return (int16_t)call68k(app, proc, 2, args, sizes, 3);
}

/* a promised flavour: ask the drag's maker for it, as that program */
typedef int16_t (*drag_nsend_fn)(uint32_t type, void *refcon, uint32_t item, uint32_t drag);
static int native_me(void);

static void drag_ask(struct dragrec *d, struct ditem *it, uint32_t type)
{
    if (!d->owner && d->nowner > 0 && d->nsend) {     /* a native maker (0.70) */
        int tok = -2;
        if (d->nowner != native_me()) {
            tok = mac68k_hooks.native_enter ? mac68k_hooks.native_enter(d->nowner) : -1;
            if (tok < 0)
                return;                             /* it has ended */
        }
        ((drag_nsend_fn)d->nsend)(type, d->nsend_rc, it->ref, d->ref);
        drag_leave(tok);
        return;
    }
    if (!d->send || !d->owner || d->owner->done)
        return;
    int tok = drag_enter(d->owner);
    uint32_t args[] = { type, d->send_rc, it->ref, d->ref };
    uint8_t sizes[] = { 4, 4, 4, 4 };
    call68k(d->owner, d->send, 2, args, sizes, 4);
    drag_leave(tok);
}

static bool handler_for(const struct mac68k_drag *g, int i, bool receive, uint32_t win)
{
    return g && g->h[i].proc && g->h[i].receive == receive && win && (g->h[i].win == win || g->h[i].win == 0);
}

/* Does the drag carry files ('hfs ' items), for the Bin? */
static bool drag_has_files(const struct dragrec *d)
{
    for (int i = 0; i < d->ni; i++)
        for (int k = 0; k < d->items[i].nf; k++)
            if (d->items[i].f[k].type == flavorTypeHFS)
                return true;
    return false;
}

/* What is under the mouse: a program's window (app: the 68k program
 * whose it is, else np: the native process), or a place the Finder takes
 * drops in (finder, dir: the folder), or nothing. */
struct dtarget {
    uint32_t win;
    struct mac68k_app *app;
    int np;
    bool finder;
};

static bool same_program(struct dtarget a, struct dtarget b) { return a.app == b.app && a.np == b.np; }

/* is t the program that made the drag? */
static bool is_sender(const struct dragrec *d, struct dtarget t)
{
    return t.app ? t.app == d->owner : t.np > 0 && t.np == d->nowner;
}

static struct dtarget drag_target(const struct dragrec *d, Point p, char *dir, int cap)
{
    struct dtarget t = { 0, NULL, 0, false };
    WindowPtr w = 0;
    int16_t part = FindWindow(p, &w);
    if (w && part == inContent) {
        struct mac68k_app *a = mac68k_hooks.window_app ? mac68k_hooks.window_app(w) : d->owner;
        if (a && !a->done) {
            t.win = w;
            t.app = a;
            return t;
        }
        int np = !a && mac68k_hooks.window_native ? mac68k_hooks.window_native(w) : 0;
        if (np > 0) {
            t.win = w;
            t.np = np;
            return t;
        }
    }
    if ((d->owner || d->nowner) && mac68k_hooks.finder_folder && mac68k_hooks.finder_folder(p.h, p.v, dir, cap))
        t.finder = strcmp(dir, MAC68K_BIN_DIR) || drag_has_files(d);  /* the Bin takes files only */
    return t;
}

static void drag_attrs(struct dragrec *d, struct dtarget t, uint32_t start_win)
{
    if (t.win != start_win)
        d->attrs = (d->attrs | kDragHasLeftSenderWindow) & ~(uint32_t)kDragInsideSenderWindow;
    else if (t.win)
        d->attrs |= kDragInsideSenderWindow;
    if (is_sender(d, t))
        d->attrs |= kDragInsideSenderApplication;
    else
        d->attrs &= ~(uint32_t)kDragInsideSenderApplication;
}

/* ---- the handlers of a target's program, 68k or native ---- */
static bool target_live(struct dtarget t) { return t.app ? !t.app->done : t.np > 0; }

static int target_enter(struct dtarget t)
{
    if (t.app)
        return drag_enter(t.app);
    if (t.np <= 0 || !mac68k_hooks.native_enter)
        return -2;
    return mac68k_hooks.native_enter(t.np);
}

static int handler_n(struct dtarget t) { return t.app ? DRAG_MAXH : DRAG_MAXNH; }

/* is the i-th handler of t's program a tracking (receive) handler for win? */
static bool handler_ok(struct dtarget t, int i, bool receive, uint32_t win)
{
    if (t.app)
        return handler_for(t.app->drag, i, receive, win);
    return t.np > 0 && drag_nh[i].fn && drag_nh[i].proc == t.np && drag_nh[i].receive == receive && win &&
           (drag_nh[i].win == win || drag_nh[i].win == 0);
}

static uint32_t handler_win(struct dtarget t, int i) { return t.app ? t.app->drag->h[i].win : drag_nh[i].win; }

static int16_t handler_track(struct dragrec *d, struct dtarget t, int i, int16_t msg, uint32_t win)
{
    if (t.app) {
        struct mac68k_drag *g = t.app->drag;
        return call_tracking(t.app, g->h[i].proc, msg, win, g->h[i].refcon, d->ref);
    }
    return ((drag_ntrack_fn)drag_nh[i].fn)(msg, win, drag_nh[i].refcon, d->ref);
}

static int16_t handler_receive(struct dragrec *d, struct dtarget t, int i, uint32_t win)
{
    if (t.app) {
        struct mac68k_drag *g = t.app->drag;
        return call_receive(t.app, g->h[i].proc, win, g->h[i].refcon, d->ref);
    }
    return ((drag_nreceive_fn)drag_nh[i].fn)(win, drag_nh[i].refcon, d->ref);
}

/* tracking messages as the drag goes from one window to another */
static void drag_moved(struct dragrec *d, struct dtarget from, struct dtarget to)
{
    bool same = same_program(from, to);
    if (from.win && target_live(from)) {
        int tok = target_enter(from);
        for (int i = 0; i < handler_n(from) && target_live(from); i++) {
            if (!handler_ok(from, i, false, from.win))
                continue;
            handler_track(d, from, i, kDragTrackingLeaveWindow, from.win);
            if (!same || !handler_ok(from, i, false, to.win))
                handler_track(d, from, i, kDragTrackingLeaveHandler, from.win);
        }
        drag_leave(tok);
    }
    d->win = to.win;
    if (to.win && target_live(to)) {
        int tok = target_enter(to);
        for (int i = 0; i < handler_n(to) && target_live(to); i++) {
            if (!handler_ok(to, i, false, to.win))
                continue;
            if (!same || !handler_ok(to, i, false, from.win))
                handler_track(d, to, i, kDragTrackingEnterHandler, to.win);
            handler_track(d, to, i, kDragTrackingEnterWindow, to.win);
        }
        drag_leave(tok);
    }
}

static void drag_in_window(struct dragrec *d, struct dtarget t)
{
    if (!target_live(t))
        return;
    int tok = target_enter(t);
    for (int i = 0; i < handler_n(t) && target_live(t); i++)
        if (handler_ok(t, i, false, d->win))
            handler_track(d, t, i, kDragTrackingInWindow, d->win);
    drag_leave(tok);
}

/* ---- dropped on the Finder ---- */
/* The drop location: an FSSpec of the folder, as a 'fss ' descriptor
 * whose handle is in the drag's maker's heap (the current one). */
static void drop_location(struct dragrec *d, const char *dir)
{
    uint8_t spec[70];
    if (d->drop_ours || !spec_of(dir, spec))
        return;
    Handle h = NewHandle(70);
    if (!h)
        return;
    memcpy(G(deref(h)), spec, 70);
    memcpy(d->drop, "fss ", 4);
    d->drop[4] = (uint8_t)(h >> 24), d->drop[5] = (uint8_t)(h >> 16);
    d->drop[6] = (uint8_t)(h >> 8), d->drop[7] = (uint8_t)h;
    d->drop_ours = true;
}

/* a path from an FSSpec (native bytes) */
static bool spec_path(struct dragrec *d, const uint8_t *spec, char *path, int cap)
{
    Ptr g = NewPtr(70);
    if (!g)
        return false;
    memcpy(G(g), spec, 70);
    static struct fm_proc fm;                           /* volumes and directory IDs are the same for all */
    (void)d;
    bool ok = fm_spec_path(&fm, g, path, cap) == noErr;
    DisposePtr(g);
    return ok;
}

static int16_t finder_receive(struct dragrec *d, const char *dir)
{
    static char paths[DRAG_MAXI][256];
    int n = 0, made = 0;
    const uint8_t *text = NULL;
    uint32_t tlen = 0;
    char cname[64] = "";
    bool bin = !strcmp(dir, MAC68K_BIN_DIR);            /* files only, and no drop location */
    if (!bin)
        drop_location(d, dir);
    for (int i = 0; i < d->ni; i++) {
        struct ditem *it = &d->items[i];
        struct dflavor *f = drag_flavor(it, flavorTypeHFS);
        if (f && f->promised)
            drag_ask(d, it, flavorTypeHFS);
        if (f && !f->promised && f->size >= 80 && spec_path(d, f->data + 10, paths[n], sizeof paths[n])) {
            n++;
            continue;
        }
        if (bin)
            continue;
        f = drag_flavor(it, flavorTypePromiseHFS);
        if (f && f->promised)
            drag_ask(d, it, flavorTypePromiseHFS);
        if (f && !f->promised && f->size >= 14) {
            uint32_t want = (uint32_t)f->data[10] << 24 | (uint32_t)f->data[11] << 16 | (uint32_t)f->data[12] << 8 |
                            f->data[13];
            struct dflavor *pf = drag_flavor(it, want);
            if (pf && pf->promised)
                drag_ask(d, it, want);
            pf = drag_flavor(it, want);
            if (pf && !pf->promised && pf->size >= 70) {    /* the file it made, there already */
                made++;
                continue;
            }
        }
        f = drag_flavor(it, FOUR_CC('T', 'E', 'X', 'T'));
        if (f && f->promised)
            drag_ask(d, it, FOUR_CC('T', 'E', 'X', 'T'));
        if (f && !f->promised && !text) {
            text = f->data;
            tlen = f->size;
            struct dflavor *nm = drag_flavor(it, kFlavorTypeClippingName);
            if (nm && nm->promised)
                drag_ask(d, it, kFlavorTypeClippingName);
            if (nm && !nm->promised && nm->size) {
                uint32_t k = nm->data[0] < nm->size - 1 ? nm->data[0] : nm->size - 1;   /* a Pascal string */
                if (k > sizeof cname - 1)
                    k = sizeof cname - 1;
                memcpy(cname, nm->data + 1, k);
                cname[k] = 0;
            }
        }
    }
    if (!n && !made && !text)
        return dragNotAcceptedErr;
    if (!mac68k_hooks.finder_drop || !mac68k_hooks.finder_drop(dir, paths, n, text, text ? tlen : 0, cname))
        return dragNotAcceptedErr;
    return 0;
}

/* ---- following the mouse ---- */
/* From `start` until the button comes up; *endp: where it came up. */
static int16_t track_core(struct dragrec *d, Point start, int16_t mods_down, RgnHandle rgn, Point *endp)
{
    struct mac68k_app *app = d->owner;
    static char dir[256];
    d->origin = start;
    d->mods_down = mods_down;
    d->mods = (int16_t)em_modifiers();
    d->mouse = start;
    struct dtarget none = { 0, NULL, 0, false }, now = none;
    struct dtarget t0 = drag_target(d, start, dir, sizeof dir);
    uint32_t start_win = is_sender(d, t0) ? t0.win : 0;
    d->attrs = start_win ? kDragInsideSenderApplication | kDragInsideSenderWindow : 0;
    d->win = 0;
    RgnHandle o = NewRgn();
    CopyRgn(rgn, o);
    bool shown = false;
#define OUTLINE(on) do { if (shown != (on)) { wm_xor_outline(o); shown = (on); } } while (0)
    EventRecord e;
    for (bool first = true;; first = false) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        d->mods = (int16_t)(up ? e.modifiers : em_modifiers());
        bool moved = first || p.h != d->mouse.h || p.v != d->mouse.v;
        if (moved) {
            OUTLINE(false);
            OffsetRgn(o, (int16_t)(p.h - d->mouse.h), (int16_t)(p.v - d->mouse.v));
            d->mouse = p;
            struct dtarget t = drag_target(d, p, dir, sizeof dir);
            drag_attrs(d, t, start_win);
            if (t.win != now.win) {
                drag_moved(d, now, t);
                now = t;
            }
            now.finder = t.finder;
            if (mac68k_hooks.finder_hilite)             /* the Finder frames where it would take it */
                mac68k_hooks.finder_hilite(p.h, p.v, t.finder && !t.win);
            if (t.win)
                drag_in_window(d, t);
            if (app && app->done)
                break;
            if (!up)
                OUTLINE(true);
        }
        if (!up && wm_drag_spring && wm_drag_spring(p, false)) {    /* spring-loaded folders (0.72) */
            OUTLINE(false);
            wm_drag_spring(p, true);
            OUTLINE(true);
        }
        if (up || !Button())
            break;
    }
    OUTLINE(false);
#undef OUTLINE
    if (mac68k_hooks.finder_hilite)
        mac68k_hooks.finder_hilite(0, 0, false);
    DisposeRgn(o);
    d->mods_up = d->mods;
    if (endp)
        *endp = d->mouse;
    if (app && app->done)
        return dragNotAcceptedErr;
    if (now.finder && !now.win) {
        drag_target(d, d->mouse, dir, sizeof dir);      /* the folder there now */
        return finder_receive(d, dir);
    }
    if (!now.win)
        return dragNotAcceptedErr;
    uint32_t w = now.win;
    struct dtarget to = now;
    drag_moved(d, now, none);                           /* leave window, leave handler */
    d->win = w;
    drag_attrs(d, to, start_win);
    int16_t res = dragNotAcceptedErr;
    int tok = target_enter(to);
    for (int pass = 0; pass < 2 && res; pass++)         /* the window's own handlers, then everyone's */
        for (int i = 0; i < handler_n(to) && res && target_live(to); i++)
            if (handler_ok(to, i, true, w) && (handler_win(to, i) == w) == (pass == 0))
                res = handler_receive(d, to, i, w) ? dragNotAcceptedErr : 0;
    drag_leave(tok);
    d->win = 0;
    return res;
}

static int16_t track_drag(struct dragrec *d, uint32_t evt, RgnHandle rgn)
{
    Point start = { (int16_t)rd16(evt + 10), (int16_t)rd16(evt + 12) };
    return track_core(d, start, (int16_t)rd16(evt + 14), rgn, NULL);
}

/* ---- the Finder's drags of icons (mac68k.h) ---- */
int mac68k_finder_drag(char (*paths)[256], int n, RgnHandle rgn, Point start, Point *end)
{
    struct dragrec *d = drag_new(NULL, 0);
    if (!d)
        return -1;
    for (int i = 0; i < n && i < DRAG_MAXI; i++) {
        uint8_t hf[80];
        struct vfs_dirent st;
        if (!spec_of(paths[i], hf + 10) || vfs_stat(paths[i], &st))
            continue;
        uint32_t ty = st.dir ? FOUR_CC('f', 'o', 'l', 'd') : st.type, cr = st.dir ? FOUR_CC('M', 'A', 'C', 'S') : st.creator;
        hf[0] = (uint8_t)(ty >> 24), hf[1] = (uint8_t)(ty >> 16), hf[2] = (uint8_t)(ty >> 8), hf[3] = (uint8_t)ty;
        hf[4] = (uint8_t)(cr >> 24), hf[5] = (uint8_t)(cr >> 16), hf[6] = (uint8_t)(cr >> 8), hf[7] = (uint8_t)cr;
        hf[8] = (uint8_t)(st.finder_flags >> 8), hf[9] = (uint8_t)st.finder_flags;
        struct ditem *it = &d->items[d->ni++];
        it->ref = (uint32_t)d->ni;
        it->nf = 1;
        it->f[0].type = flavorTypeHFS;
        if (flavor_put_native(&it->f[0], hf, 80, 0))
            d->ni--;
    }
    int16_t r = track_core(d, start, (int16_t)em_modifiers(), rgn, end);
    DisposePtr(d->ref);
    drag_dispose(d);
    return r == 0 ? 1 : 0;
}

/* ---- the drag hilite ---- */
static void hilite_invert(struct dragrec *d, RgnHandle part)
{
    GrafPtr save;
    GetPort(&save);
    if (d->win)
        SetPort(d->win);
    InvertRgn(part ? part : d->hilite);
    SetPort(save);
}

static void hilite_hide(struct dragrec *d)
{
    if (!d->hilite)
        return;
    hilite_invert(d, 0);
    DisposeRgn(d->hilite);
    d->hilite = 0;
}

static void hilite_show(struct dragrec *d, RgnHandle frame, bool inside)
{
    hilite_hide(d);
    RgnHandle a = NewRgn(), b = NewRgn();
    CopyRgn(frame, a);
    CopyRgn(frame, b);
    if (inside)
        InsetRgn(b, 3, 3);
    else
        InsetRgn(a, -3, -3);
    DiffRgn(a, b, a);
    DisposeRgn(b);
    d->hilite = a;
    hilite_invert(d, 0);
}

/* ---- WaitMouseMoved ---- */
static bool wait_mouse_moved(Point from)
{
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        int dh = p.h - from.h, dv = p.v - from.v;
        if (dh >= 4 || dh <= -4 || dv >= 4 || dv <= -4)
            return true;
        if (up || !Button())
            return false;
    }
}

static void sp_DragDispatch(struct trapctx *t)
{
    ARGS;
    unsigned sel = t->app->cpu.d[0] & 0xff;
    const struct seltrap *st = sel_args(t, sp, 0xABED, sel, "_DragDispatch");
    if (!st)
        return;
    struct mac68k_app *app = t->app;
    struct mac68k_drag *g = drag_get(app);
    int32_t res = 0;
    if (!g) {
        put_res(t, sp + st->argbytes, st->resbytes, (uint16_t)-108);
        return;
    }
    /* most calls name a drag first, so it is deepest on the stack */
    struct dragrec *d = NULL;
    if ((sel >= 0x06 && sel <= 0x22) || sel == 0x27 || sel == 0x28) {
        d = drag_find(rd32(sp + st->argbytes - 4));
        if (!d) {
            put_res(t, sp + st->argbytes, st->resbytes, (uint16_t)badDragRefErr);
            return;
        }
    }
    switch (sel) {
    case 0x01: case 0x02: {                             /* Install{Tracking,Receive}Handler(proc, window, refCon) */
        uint32_t proc = rd32(sp + 8), win = rd32(sp + 4), rc = rd32(sp);
        bool rcv = sel == 0x02;
        int free_at = -1;
        for (int i = 0; i < DRAG_MAXH; i++) {
            if (g->h[i].proc == proc && g->h[i].win == win && g->h[i].receive == rcv)
                res = duplicateHandlerErr;
            if (!g->h[i].proc && free_at < 0)
                free_at = i;
        }
        if (!res && free_at < 0)
            res = -108;
        if (!res && !proc)
            res = -50;
        if (!res) {
            g->h[free_at].proc = proc, g->h[free_at].win = win, g->h[free_at].refcon = rc;
            g->h[free_at].receive = rcv;
        }
        break;
    }
    case 0x03: case 0x04: {                             /* Remove{Tracking,Receive}Handler(proc, window) */
        uint32_t proc = rd32(sp + 4), win = rd32(sp);
        res = handlerNotFoundErr;
        for (int i = 0; i < DRAG_MAXH; i++)
            if (g->h[i].proc == proc && g->h[i].win == win && g->h[i].receive == (sel == 0x04)) {
                g->h[i].proc = 0;
                res = 0;
                break;
            }
        break;
    }
    case 0x05: {                                        /* NewDrag(VAR theDrag) */
        uint32_t out = rd32(sp);
        if (!arg_ptr(t, out, 4))
            return;
        struct dragrec *n = drag_new(app, 0);
        wr32(out, n ? n->ref : 0);
        if (!n)
            res = -108;
        break;
    }
    case 0x06:                                          /* DisposeDrag */
        DisposePtr(d->ref);
        drag_dispose(d);
        break;
    case 0x07: case 0x09: {                             /* AddDragItemFlavor, SetDragItemFlavorData */
        uint32_t item = rd32(sp + 16), type = rd32(sp + 12), data = rd32(sp + 8), size = rd32(sp + 4), last = rd32(sp);
        struct ditem *it = drag_item(d, item);
        if (sel == 0x07) {
            if (!it) {
                if (d->ni >= DRAG_MAXI) { res = -108; break; }
                it = &d->items[d->ni++];
                it->ref = item;
            }
            if (drag_flavor(it, type)) { res = duplicateFlavorErr; break; }
            if (it->nf >= DRAG_MAXF) { res = -108; break; }
            struct dflavor *f = &it->f[it->nf++];
            f->type = type;
            f->flags = last;
            f->promised = !data;
            if (data)
                res = flavor_put(f, data, size, 0);
        } else {
            if (!it) { res = badDragItemErr; break; }
            struct dflavor *f = drag_flavor(it, type);
            if (!f) { res = badDragFlavorErr; break; }
            res = flavor_put(f, data, size, last);
        }
        break;
    }
    case 0x0A: d->send = rd32(sp + 4), d->send_rc = rd32(sp); break;
    case 0x0B: d->input = rd32(sp + 4), d->input_rc = rd32(sp); break;
    case 0x0C: d->draw = rd32(sp + 4), d->draw_rc = rd32(sp); break;
    case 0x0D: {                                        /* TrackDrag(drag, event, region) */
        uint32_t evt = rd32(sp + 4), rgn = rd32(sp);
        if (!arg_ptr(t, evt, 16) || !rgn || !deref(rgn)) {
            res = -50;
            break;
        }
        res = track_drag(d, evt, rgn);
        break;
    }
    case 0x0E: {                                        /* CountDragItems(drag, VAR count) */
        uint32_t p = rd32(sp);
        if (!arg_ptr(t, p, 2))
            return;
        wr16(p, (uint16_t)d->ni);
        break;
    }
    case 0x0F: {                                        /* GetDragItemReferenceNumber(drag, index, VAR ref) */
        uint32_t p = rd32(sp);
        int idx = (int16_t)rd16(sp + 4);
        if (!arg_ptr(t, p, 4))
            return;
        if (idx < 1 || idx > d->ni)
            res = badDragItemErr;
        else
            wr32(p, d->items[idx - 1].ref);
        break;
    }
    case 0x10: {                                        /* CountDragItemFlavors(drag, item, VAR count) */
        uint32_t p = rd32(sp);
        struct ditem *it = drag_item(d, rd32(sp + 4));
        if (!arg_ptr(t, p, 2))
            return;
        if (!it)
            res = badDragItemErr;
        else
            wr16(p, (uint16_t)it->nf);
        break;
    }
    case 0x11: {                                        /* GetFlavorType(drag, item, index, VAR type) */
        uint32_t p = rd32(sp);
        int idx = (int16_t)rd16(sp + 4);
        struct ditem *it = drag_item(d, rd32(sp + 6));
        if (!arg_ptr(t, p, 4))
            return;
        if (!it)
            res = badDragItemErr;
        else if (idx < 1 || idx > it->nf)
            res = badDragFlavorErr;
        else
            wr32(p, it->f[idx - 1].type);
        break;
    }
    case 0x12: case 0x13: {                             /* GetFlavorFlags, GetFlavorDataSize(drag, item, type, VAR x) */
        uint32_t p = rd32(sp);
        struct ditem *it = drag_item(d, rd32(sp + 8));
        if (!arg_ptr(t, p, 4))
            return;
        struct dflavor *f = it ? drag_flavor(it, rd32(sp + 4)) : NULL;
        if (!it)
            res = badDragItemErr;
        else if (!f)
            res = badDragFlavorErr;
        else if (sel == 0x12)
            wr32(p, f->flags);
        else {
            if (f->promised)                            /* the size of promised data: ask for it */
                drag_ask(d, it, f->type);
            f = drag_flavor(it, rd32(sp + 4));
            wr32(p, f && !f->promised ? f->size : 0);
        }
        break;
    }
    case 0x14: {                                        /* GetFlavorData(drag, item, type, data, VAR size, offset) */
        uint32_t off = rd32(sp), psize = rd32(sp + 4), dst = rd32(sp + 8), type = rd32(sp + 12);
        struct ditem *it = drag_item(d, rd32(sp + 16));
        if (!arg_ptr(t, psize, 4))
            return;
        struct dflavor *f = it ? drag_flavor(it, type) : NULL;
        if (!it) { res = badDragItemErr; break; }
        if (!f) { res = badDragFlavorErr; break; }
        if (f->promised) {
            drag_ask(d, it, type);
            if (app->done)
                return;
            if (!drag_find(rd32(sp + st->argbytes - 4)))
                d = NULL;
            f = d ? drag_flavor(it, type) : NULL;
        }
        if (!f || f->promised) { res = cantGetFlavorErr; break; }
        uint32_t want = rd32(psize), have = off < f->size ? f->size - off : 0, n = want < have ? want : have;
        if (n && !arg_ptr(t, dst, n))
            return;
        if (n)
            memcpy(G(dst), f->data + off, n);
        wr32(psize, n);
        break;
    }
    case 0x15: case 0x16: {                             /* Get/SetDragItemBounds(drag, item, rect) */
        uint32_t r = rd32(sp);
        struct ditem *it = drag_item(d, rd32(sp + 4));
        if (!arg_ptr(t, r, 8))
            return;
        if (!it)
            res = badDragItemErr;
        else if (sel == 0x15)
            wr_rect(r, &it->bounds);
        else
            rd_rect(r, &it->bounds);
        break;
    }
    case 0x17: case 0x18: {                             /* Get/SetDropLocation(drag, AEDesc) */
        uint32_t p = rd32(sp);
        if (!arg_ptr(t, p, 8))
            return;
        if (sel == 0x17)
            memcpy(G(p), d->drop, 8);
        else
            memcpy(d->drop, G(p), 8);
        break;
    }
    case 0x19: {                                        /* GetDragAttributes */
        uint32_t p = rd32(sp);
        if (!arg_ptr(t, p, 4))
            return;
        wr32(p, d->attrs);
        break;
    }
    case 0x1A: {                                        /* GetDragMouse(drag, VAR mouse, VAR pinnedMouse) */
        uint32_t pin = rd32(sp), m = rd32(sp + 4);
        if ((m && !arg_ptr(t, m, 4)) || (pin && !arg_ptr(t, pin, 4)))
            return;
        if (m) wr16(m, (uint16_t)d->mouse.v), wr16(m + 2, (uint16_t)d->mouse.h);
        if (pin) wr16(pin, (uint16_t)d->mouse.v), wr16(pin + 2, (uint16_t)d->mouse.h);
        break;
    }
    case 0x1B: break;                                   /* SetDragMouse: the mouse is where it is */
    case 0x1C: {                                        /* GetDragOrigin */
        uint32_t p = rd32(sp);
        if (!arg_ptr(t, p, 4))
            return;
        wr16(p, (uint16_t)d->origin.v), wr16(p + 2, (uint16_t)d->origin.h);
        break;
    }
    case 0x1D: {                                        /* GetDragModifiers(drag, VAR now, VAR down, VAR up) */
        uint32_t up = rd32(sp), down = rd32(sp + 4), now = rd32(sp + 8);
        if ((now && !arg_ptr(t, now, 2)) || (down && !arg_ptr(t, down, 2)) || (up && !arg_ptr(t, up, 2)))
            return;
        if (now) wr16(now, (uint16_t)d->mods);
        if (down) wr16(down, (uint16_t)d->mods_down);
        if (up) wr16(up, (uint16_t)d->mods_up);
        break;
    }
    case 0x1E: {                                        /* ShowDragHilite(drag, frame, inside) */
        uint32_t rgn = rd32(sp + 2);
        if (!rgn || !deref(rgn)) { res = -50; break; }
        hilite_show(d, rgn, rd8(sp) != 0);
        break;
    }
    case 0x1F: hilite_hide(d); break;                   /* HideDragHilite */
    case 0x20:                                          /* DragPreScroll(drag, dH, dV): the frame moves with the scroll */
        if (d->hilite) {
            hilite_invert(d, 0);
            OffsetRgn(d->hilite, (int16_t)rd16(sp + 2), (int16_t)rd16(sp));
        }
        break;
    case 0x21:                                          /* DragPostScroll */
        if (d->hilite)
            hilite_invert(d, 0);
        break;
    case 0x22: {                                        /* UpdateDragHilite(drag, updateRgn): drawn again there */
        uint32_t rgn = rd32(sp);
        if (d->hilite && rgn && deref(rgn)) {
            RgnHandle part = NewRgn();
            SectRgn(d->hilite, rgn, part);
            hilite_invert(d, part);
            DisposeRgn(part);
        }
        break;
    }
    case 0x23:                                          /* WaitMouseMoved(initialMouse): Boolean */
        res = wait_mouse_moved((Point){ (int16_t)rd16(sp), (int16_t)rd16(sp + 2) }) ? 0x0100 : 0;
        break;
    case 0x24: case 0x25: break;                        /* ZoomRects, ZoomRegion: nothing drawn */
    case 0x26: {                                        /* GetDragHiliteColor(window, VAR color) */
        uint32_t p = rd32(sp), c = C_HILITE;
        if (!arg_ptr(t, p, 6))
            return;
        wr16(p, (uint16_t)((c >> 16 & 0xff) * 0x101));
        wr16(p + 2, (uint16_t)((c >> 8 & 0xff) * 0x101));
        wr16(p + 4, (uint16_t)((c & 0xff) * 0x101));
        break;
    }
    case 0x27:                                          /* SetDragImage(drag, pixMap, rgn, offset, flags): kept */
        d->image_pm = rd32(sp + 12), d->image_rgn = rd32(sp + 8), d->image_flags = rd32(sp);
        break;
    case 0x28:                                          /* ChangeDragBehaviors(drag, set, clear) */
        d->behaviors = (d->behaviors | rd32(sp + 4)) & ~rd32(sp);
        break;
    }
    if (!t->failed)
        put_res(t, sp + st->argbytes, st->resbytes, (uint32_t)res);
}

/* ---- native programs (src/toolbox/nfdrag.h, since 0.66) ----
 * The same records and rules as the trap above; the caller is the
 * current process, a native one. Its data are native pointers. */
static int native_me(void) { return mac68k_hooks.proc_current ? mac68k_hooks.proc_current() : 0; }

static OSErr native_install(void (*fn)(void), uint32_t win, void *rc, bool receive)
{
    int me = native_me(), free_at = -1;
    if (!fn)
        return -50;
    for (int i = 0; i < DRAG_MAXNH; i++) {
        if (drag_nh[i].fn == fn && drag_nh[i].proc == me && drag_nh[i].win == win && drag_nh[i].receive == receive)
            return duplicateHandlerErr;
        if (!drag_nh[i].fn && free_at < 0)
            free_at = i;
    }
    if (free_at < 0)
        return -108;
    drag_nh[free_at].proc = me, drag_nh[free_at].fn = fn, drag_nh[free_at].win = win;
    drag_nh[free_at].refcon = rc, drag_nh[free_at].receive = receive;
    return noErr;
}

static OSErr native_remove(void (*fn)(void), uint32_t win, bool receive)
{
    int me = native_me();
    for (int i = 0; i < DRAG_MAXNH; i++)
        if (drag_nh[i].fn == fn && drag_nh[i].proc == me && drag_nh[i].win == win && drag_nh[i].receive == receive) {
            drag_nh[i].fn = NULL;
            return noErr;
        }
    return handlerNotFoundErr;
}

OSErr InstallTrackingHandler(DragTrackingHandlerProcPtr h, WindowPtr w, void *rc)
{
    return native_install((void (*)(void))h, w, rc, false);
}
OSErr InstallReceiveHandler(DragReceiveHandlerProcPtr h, WindowPtr w, void *rc)
{
    return native_install((void (*)(void))h, w, rc, true);
}
OSErr RemoveTrackingHandler(DragTrackingHandlerProcPtr h, WindowPtr w) { return native_remove((void (*)(void))h, w, false); }
OSErr RemoveReceiveHandler(DragReceiveHandlerProcPtr h, WindowPtr w) { return native_remove((void (*)(void))h, w, true); }

OSErr NewDrag(DragRef *theDrag)
{
    int me = native_me();
    struct dragrec *n = me > 0 ? drag_new(NULL, me) : NULL;
    if (theDrag)
        *theDrag = n ? n->ref : 0;
    return n ? noErr : -108;
}

OSErr DisposeDrag(DragRef theDrag)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    DisposePtr(d->ref);
    drag_dispose(d);
    return noErr;
}

OSErr AddDragItemFlavor(DragRef theDrag, ItemReference item, FlavorType type, const void *data, int32_t size,
                        FlavorFlags flags)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (size < 0 || (size && !data))
        return -50;
    struct ditem *it = drag_item(d, item);
    if (!it) {
        if (d->ni >= DRAG_MAXI)
            return -108;
        it = &d->items[d->ni++];
        it->ref = item;
    }
    if (drag_flavor(it, type))
        return duplicateFlavorErr;
    if (it->nf >= DRAG_MAXF)
        return -108;
    struct dflavor *f = &it->f[it->nf++];
    f->type = type;
    f->flags = flags;
    f->size = 0;
    f->data = NULL;
    if (!data) {                                        /* a promise (0.70): the send procedure gives it */
        f->promised = true;
        return noErr;
    }
    return flavor_put_native(f, data, (uint32_t)size, 0);
}

OSErr SetDragSendProc(DragRef theDrag, DragSendDataProcPtr sendProc, void *refcon)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d || d->owner || d->nowner != native_me())
        return badDragRefErr;
    d->nsend = (void (*)(void))sendProc;
    d->nsend_rc = refcon;
    return noErr;
}

OSErr SetDragItemFlavorData(DragRef theDrag, ItemReference item, FlavorType type, const void *data, int32_t size,
                            uint32_t offset)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    struct ditem *it = drag_item(d, item);
    struct dflavor *f = it ? drag_flavor(it, type) : NULL;
    if (!it)
        return badDragItemErr;
    if (!f)
        return badDragFlavorErr;
    if (size < 0 || (size && !data))
        return -50;
    return flavor_put_native(f, data, (uint32_t)size, offset);
}

OSErr TrackDrag(DragRef theDrag, const EventRecord *e, RgnHandle rgn)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (!e || !rgn || !deref(rgn))
        return -50;
    return track_core(d, e->where, (int16_t)e->modifiers, rgn, NULL);
}

OSErr CountDragItems(DragRef theDrag, uint16_t *n)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (n)
        *n = (uint16_t)d->ni;
    return noErr;
}

OSErr GetDragItemReferenceNumber(DragRef theDrag, uint16_t index, ItemReference *ref)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (index < 1 || index > d->ni)
        return badDragItemErr;
    if (ref)
        *ref = d->items[index - 1].ref;
    return noErr;
}

/* the drag and its item, or the error */
static OSErr native_item(DragRef theDrag, ItemReference item, struct dragrec **dp, struct ditem **itp)
{
    *dp = drag_find(theDrag);
    if (!*dp)
        return badDragRefErr;
    *itp = drag_item(*dp, item);
    return *itp ? noErr : badDragItemErr;
}

OSErr CountDragItemFlavors(DragRef theDrag, ItemReference item, uint16_t *n)
{
    struct dragrec *d;
    struct ditem *it;
    OSErr e = native_item(theDrag, item, &d, &it);
    if (!e && n)
        *n = (uint16_t)it->nf;
    return e;
}

OSErr GetFlavorType(DragRef theDrag, ItemReference item, uint16_t index, FlavorType *type)
{
    struct dragrec *d;
    struct ditem *it;
    OSErr e = native_item(theDrag, item, &d, &it);
    if (e)
        return e;
    if (index < 1 || index > it->nf)
        return badDragFlavorErr;
    if (type)
        *type = it->f[index - 1].type;
    return noErr;
}

OSErr GetFlavorFlags(DragRef theDrag, ItemReference item, FlavorType type, FlavorFlags *flags)
{
    struct dragrec *d;
    struct ditem *it;
    OSErr e = native_item(theDrag, item, &d, &it);
    if (e)
        return e;
    struct dflavor *f = drag_flavor(it, type);
    if (!f)
        return badDragFlavorErr;
    if (flags)
        *flags = f->flags;
    return noErr;
}

/* a flavour's data, asking a 68k sender for it if it was promised; NULL
 * if it can't be had (the drag may be gone then too) */
static struct dflavor *native_flavor(DragRef theDrag, ItemReference item, FlavorType type, OSErr *err)
{
    struct dragrec *d;
    struct ditem *it;
    *err = native_item(theDrag, item, &d, &it);
    if (*err)
        return NULL;
    struct dflavor *f = drag_flavor(it, type);
    if (!f) {
        *err = badDragFlavorErr;
        return NULL;
    }
    if (f->promised) {
        drag_ask(d, it, type);
        if (drag_find(theDrag) != d || drag_item(d, item) != it) {
            *err = cantGetFlavorErr;
            return NULL;
        }
        f = drag_flavor(it, type);
    }
    if (!f || f->promised) {
        *err = cantGetFlavorErr;
        return NULL;
    }
    return f;
}

OSErr GetFlavorDataSize(DragRef theDrag, ItemReference item, FlavorType type, int32_t *size)
{
    OSErr e;
    struct dflavor *f = native_flavor(theDrag, item, type, &e);
    if (size)
        *size = f ? (int32_t)f->size : 0;
    return e == cantGetFlavorErr ? noErr : e;          /* as the trap: unknown data has size 0 */
}

OSErr GetFlavorData(DragRef theDrag, ItemReference item, FlavorType type, void *data, int32_t *size, uint32_t offset)
{
    if (!size)
        return -50;
    OSErr e;
    struct dflavor *f = native_flavor(theDrag, item, type, &e);
    if (!f)
        return e;
    uint32_t want = *size > 0 ? (uint32_t)*size : 0, have = offset < f->size ? f->size - offset : 0;
    uint32_t n = want < have ? want : have;
    if (n && !data)
        return -50;
    if (n)
        memcpy(data, f->data + offset, n);
    *size = (int32_t)n;
    return noErr;
}

OSErr GetDragItemBounds(DragRef theDrag, ItemReference item, Rect *r)
{
    struct dragrec *d;
    struct ditem *it;
    OSErr e = native_item(theDrag, item, &d, &it);
    if (!e && r)
        *r = it->bounds;
    return e;
}

OSErr SetDragItemBounds(DragRef theDrag, ItemReference item, const Rect *r)
{
    struct dragrec *d;
    struct ditem *it;
    OSErr e = native_item(theDrag, item, &d, &it);
    if (!e && r)
        it->bounds = *r;
    return e;
}

/* (nfdrag.h: AEDesc *) a native AEDesc: the type, then the handle */
OSErr GetDropLocation(DragRef theDrag, void *loc)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (!loc)
        return -50;
    uint32_t v[2] = { (uint32_t)d->drop[0] << 24 | (uint32_t)d->drop[1] << 16 | (uint32_t)d->drop[2] << 8 | d->drop[3],
                      (uint32_t)d->drop[4] << 24 | (uint32_t)d->drop[5] << 16 | (uint32_t)d->drop[6] << 8 | d->drop[7] };
    memcpy(loc, v, sizeof v);
    return noErr;
}

OSErr GetDragAttributes(DragRef theDrag, DragAttributes *flags)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (flags)
        *flags = d->attrs;
    return noErr;
}

OSErr GetDragMouse(DragRef theDrag, Point *mouse, Point *pinned)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (mouse)
        *mouse = d->mouse;
    if (pinned)
        *pinned = d->mouse;
    return noErr;
}

OSErr GetDragOrigin(DragRef theDrag, Point *origin)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (origin)
        *origin = d->origin;
    return noErr;
}

OSErr GetDragModifiers(DragRef theDrag, int16_t *now, int16_t *down, int16_t *up)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (now)
        *now = d->mods;
    if (down)
        *down = d->mods_down;
    if (up)
        *up = d->mods_up;
    return noErr;
}

OSErr ShowDragHilite(DragRef theDrag, RgnHandle frame, bool inside)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (!frame || !deref(frame))
        return -50;
    hilite_show(d, frame, inside);
    return noErr;
}

OSErr HideDragHilite(DragRef theDrag)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    hilite_hide(d);
    return noErr;
}

OSErr UpdateDragHilite(DragRef theDrag, RgnHandle rgn)
{
    struct dragrec *d = drag_find(theDrag);
    if (!d)
        return badDragRefErr;
    if (d->hilite && rgn && deref(rgn)) {
        RgnHandle part = NewRgn();
        SectRgn(d->hilite, rgn, part);
        hilite_invert(d, part);
        DisposeRgn(part);
    }
    return noErr;
}

OSErr GetDragHiliteColor(WindowPtr window, RGBColor *c)
{
    (void)window;
    uint32_t h = C_HILITE;
    if (c)
        c->red = (uint16_t)((h >> 16 & 0xff) * 0x101), c->green = (uint16_t)((h >> 8 & 0xff) * 0x101),
        c->blue = (uint16_t)((h & 0xff) * 0x101);
    return noErr;
}

bool WaitMouseMoved(Point initialMouse) { return wait_mouse_moved(initialMouse); }

/* A native process has ended (mac68k.h): its handlers and its drags go.
 * Its heap goes with it, so the blocks that named its drags aren't freed
 * one by one. */
void mac68k_drag_native_gone(int p)
{
    for (int i = 0; i < DRAG_MAXNH; i++)
        if (drag_nh[i].proc == p)
            drag_nh[i].fn = NULL;
    for (int i = 0; i < DRAG_MAXALL; i++)
        if (drag_all[i] && !drag_all[i]->owner && drag_all[i]->nowner == p) {
            drag_all[i]->drop_ours = false;             /* its handle is in that heap too */
            drag_dispose(drag_all[i]);
        }
}
