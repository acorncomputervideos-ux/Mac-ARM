/*
 * The Drag Manager for 68k programs (0.61) - clean-room, after Inside
 * Macintosh: Drag and Drop. One trap, _DragDispatch ($ABED), with the
 * routine's selector in D0; the names, selectors, parameters, error codes
 * and constants are the Multiversal Interfaces' (DragMgr.yaml).
 *
 *  - A drag (DragRef) is a small block in the program's heap, which only
 *    names it; its items, their flavours and the data are kept here.
 *    AddDragItemFlavor with no data promises it: GetFlavorData then calls
 *    the drag's send procedure (SetDragSendProc), which gives the data
 *    with SetDragItemFlavorData.
 *  - Tracking and receive handlers belong to a window, or (window NULL)
 *    to all the program's windows. TrackDrag follows the mouse until the
 *    button comes up, with a gray outline of the drag's region, and calls
 *    the tracking handlers of the window under the mouse with the
 *    messages enter handler, enter window, in window (as the mouse
 *    moves), leave window and leave handler; when the button comes up
 *    over a window, its tracking handlers get leave window and leave
 *    handler, then its receive handlers are called, the window's own
 *    first, until one returns noErr. TrackDrag then returns noErr, else
 *    dragNotAcceptedErr.
 *  - ShowDragHilite inverts a frame three pixels wide inside (or outside)
 *    the given region of the window being tracked; HideDragHilite inverts
 *    it back.
 *
 * What is Ninefold's own: a drag goes only to the windows of the program
 * that started it (Ninefold has no drags between programs, and none to
 * the Finder: dropped anywhere else, TrackDrag returns
 * dragNotAcceptedErr). The drag's image and its drawing and input
 * procedures are kept but not used: the outline is always the gray
 * outline. WaitMouseMoved says the mouse moved once it is 4 pixels or
 * more from where it was, in either direction. ZoomRects and ZoomRegion
 * draw nothing. Limits: DRAG_MAXD drags and DRAG_MAXH handlers a program,
 * DRAG_MAXI items a drag, DRAG_MAXF flavours an item, a megabyte of data
 * a flavour.
 */
#include "toolbox/theme.h"

#define DRAG_MAXD 4
#define DRAG_MAXH 16
#define DRAG_MAXI 64
#define DRAG_MAXF 16
#define DRAG_MAXDATA (1u << 20)

enum {
    badDragRefErr = -1850, badDragItemErr = -1851, badDragFlavorErr = -1852, duplicateFlavorErr = -1853,
    cantGetFlavorErr = -1854, duplicateHandlerErr = -1855, handlerNotFoundErr = -1856, dragNotAcceptedErr = -1857,
};
enum { kDragHasLeftSenderWindow = 1, kDragInsideSenderApplication = 2, kDragInsideSenderWindow = 4 };
enum {
    kDragTrackingEnterHandler = 1, kDragTrackingEnterWindow = 2, kDragTrackingInWindow = 3,
    kDragTrackingLeaveWindow = 4, kDragTrackingLeaveHandler = 5,
};

struct dflavor { uint32_t type, flags, size; uint8_t *data; bool promised; };
struct ditem { uint32_t ref; Rect bounds; int nf; struct dflavor f[DRAG_MAXF]; };
struct dragrec {
    uint32_t ref;                       /* the DragRef: a block in the program's heap */
    int ni;
    struct ditem items[DRAG_MAXI];
    uint32_t send, send_rc, input, input_rc, draw, draw_rc, image_pm, image_rgn, image_flags, behaviors;
    Point origin, mouse;
    int16_t mods, mods_down, mods_up;
    uint32_t attrs, win;                /* attributes; the window being tracked */
    uint8_t drop[8];                    /* the drop location, an AEDesc */
    RgnHandle hilite;                   /* shown in win, or 0 */
};
struct mac68k_drag {
    struct { uint32_t proc, win, refcon; bool receive; } h[DRAG_MAXH];
    struct dragrec *d[DRAG_MAXD];
};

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
    for (int i = 0; i < d->ni; i++)
        for (int k = 0; k < d->items[i].nf; k++)
            drag_release(d->items[i].f[k].data);
    if (d->hilite)
        DisposeRgn(d->hilite);
    drag_release(d);
}

static void drag_free(struct mac68k_app *app)
{
    if (!app->drag)
        return;
    for (int i = 0; i < DRAG_MAXD; i++)
        if (app->drag->d[i])
            drag_dispose(app->drag->d[i]);
    drag_release(app->drag);
    app->drag = NULL;
}

static struct dragrec *drag_find(struct mac68k_app *app, uint32_t ref)
{
    if (!ref || !app->drag)
        return NULL;
    for (int i = 0; i < DRAG_MAXD; i++)
        if (app->drag->d[i] && app->drag->d[i]->ref == ref)
            return app->drag->d[i];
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

/* put n bytes from guest address src at offset off of a flavour's data */
static int16_t flavor_put(struct dflavor *f, uint32_t src, uint32_t n, uint32_t off)
{
    if (n > DRAG_MAXDATA || off > DRAG_MAXDATA - n)
        return -108;                                    /* memFullErr */
    if (n && !ok_range(src, n))
        return -50;                                     /* paramErr */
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
        memcpy(f->data + off, G(src), n);
    f->promised = false;
    return 0;
}

/* ---- calling the program's routines ---- */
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

static bool handler_for(const struct mac68k_drag *g, int i, bool receive, uint32_t win)
{
    return g->h[i].proc && g->h[i].receive == receive && win && (g->h[i].win == win || g->h[i].win == 0);
}

/* the program's window whose content is under p, or 0 */
static uint32_t drag_window_at(Point p)
{
    WindowPtr w = 0;
    int16_t part = FindWindow(p, &w);
    if (!w || part != inContent)
        return 0;
    if (mac68k_hooks.window_mine && !mac68k_hooks.window_mine(w))
        return 0;
    return w;
}

/* tracking messages as the drag goes from window `from` to window `to` */
static void drag_moved(struct mac68k_app *app, struct dragrec *d, uint32_t from, uint32_t to)
{
    struct mac68k_drag *g = app->drag;
    for (int i = 0; i < DRAG_MAXH; i++) {
        if (!handler_for(g, i, false, from))
            continue;
        call_tracking(app, g->h[i].proc, kDragTrackingLeaveWindow, from, g->h[i].refcon, d->ref);
        if (!handler_for(g, i, false, to))
            call_tracking(app, g->h[i].proc, kDragTrackingLeaveHandler, from, g->h[i].refcon, d->ref);
    }
    d->win = to;
    for (int i = 0; i < DRAG_MAXH; i++) {
        if (!handler_for(g, i, false, to))
            continue;
        if (!handler_for(g, i, false, from))
            call_tracking(app, g->h[i].proc, kDragTrackingEnterHandler, to, g->h[i].refcon, d->ref);
        call_tracking(app, g->h[i].proc, kDragTrackingEnterWindow, to, g->h[i].refcon, d->ref);
    }
}

static void drag_in_window(struct mac68k_app *app, struct dragrec *d)
{
    struct mac68k_drag *g = app->drag;
    for (int i = 0; i < DRAG_MAXH; i++)
        if (handler_for(g, i, false, d->win))
            call_tracking(app, g->h[i].proc, kDragTrackingInWindow, d->win, g->h[i].refcon, d->ref);
}

static int16_t track_drag(struct mac68k_app *app, struct dragrec *d, uint32_t evt, RgnHandle rgn)
{
    d->origin = (Point){ (int16_t)rd16(evt + 10), (int16_t)rd16(evt + 12) };
    d->mods_down = (int16_t)rd16(evt + 14);
    d->mods = (int16_t)em_modifiers();
    d->mouse = d->origin;
    uint32_t start_win = drag_window_at(d->origin);
    d->attrs = kDragInsideSenderApplication | (start_win ? kDragInsideSenderWindow : 0);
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
            uint32_t w = drag_window_at(p);
            if (w != start_win)
                d->attrs = (d->attrs | kDragHasLeftSenderWindow) & ~(uint32_t)kDragInsideSenderWindow;
            else if (w)
                d->attrs |= kDragInsideSenderWindow;
            if (w != d->win)
                drag_moved(app, d, d->win, w);
            if (w)
                drag_in_window(app, d);
            if (app->done)
                break;
            if (!up)
                OUTLINE(true);
        }
        if (up || !Button())
            break;
    }
    OUTLINE(false);
#undef OUTLINE
    DisposeRgn(o);
    d->mods_up = d->mods;
    uint32_t w = d->win;
    if (!w || app->done)
        return dragNotAcceptedErr;
    drag_moved(app, d, w, 0);                           /* leave window, leave handler */
    d->win = w;
    struct mac68k_drag *g = app->drag;
    int16_t res = dragNotAcceptedErr;
    for (int pass = 0; pass < 2 && res; pass++)         /* the window's own handlers, then everyone's */
        for (int i = 0; i < DRAG_MAXH && res && !app->done; i++)
            if (handler_for(g, i, true, w) && (g->h[i].win == w) == (pass == 0))
                res = call_receive(app, g->h[i].proc, w, g->h[i].refcon, d->ref) ? dragNotAcceptedErr : 0;
    d->win = 0;
    return res;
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
        d = drag_find(app, rd32(sp + st->argbytes - 4));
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
        int slot = -1;
        for (int i = 0; i < DRAG_MAXD && slot < 0; i++)
            if (!g->d[i])
                slot = i;
        Ptr ref = slot < 0 ? 0 : NewPtrClear(4);
        struct dragrec *n = ref ? drag_alloc(sizeof *n) : NULL;
        if (!n) {
            if (ref)
                DisposePtr(ref);
            wr32(out, 0);
            res = -108;
            break;
        }
        n->ref = ref;
        memcpy(n->drop, "null", 4);                    /* typeNull, no data (dataHandle 0) */
        g->d[slot] = n;
        wr32(out, ref);
        break;
    }
    case 0x06:                                          /* DisposeDrag */
        for (int i = 0; i < DRAG_MAXD; i++)
            if (g->d[i] == d)
                g->d[i] = NULL;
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
        res = track_drag(app, d, evt, rgn);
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
            if (f->promised && d->send)                 /* the size of promised data: ask for it */
                call68k(app, d->send, 2, (uint32_t[]){ f->type, d->send_rc, it->ref, d->ref },
                        (uint8_t[]){ 4, 4, 4, 4 }, 4);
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
        if (f->promised && d->send) {
            uint32_t args[] = { type, d->send_rc, it->ref, d->ref };
            uint8_t sizes[] = { 4, 4, 4, 4 };
            call68k(app, d->send, 2, args, sizes, 4);
            if (app->done)
                return;
            f = drag_flavor(it, type);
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
