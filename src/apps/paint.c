/*
 * Paint (original): a simple painting program on QuickDraw.
 *
 * The picture is a 512 x 384 offscreen GWorld; tools draw into it with
 * QuickDraw and the changed part is copied to the window with CopyBits.
 * Shapes are rubber-banded in the window and drawn into the picture when
 * the button comes up. One step of Undo keeps a copy of the picture from
 * before the last change.
 *
 * Pictures are saved as 24-bit BMP files in the Documents folder. While
 * Paint is open, double-clicking a BMP picture in the Finder opens it
 * here (otherwise it opens in the picture viewer).
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/dialogs.h"
#include "gfx/bmp.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

#define CW 512
#define CH 384
#define CX 60                             /* the canvas in the window */
#define CY 4
#define TOOL 24

enum tool { T_PENCIL, T_BRUSH, T_ERASER, T_FILL, T_LINE, T_RECT, T_OVAL, T_FRECT, T_FOVAL, T_SPRAY, NTOOLS };
enum { M_NEW = 1, M_SAVE = 2, M_SAVE_AS = 3, M_SIZE1 = 5, M_SIZE2, M_SIZE3 };

static const uint32_t palette[16] = {
    0x000000, 0x555555, 0x999999, 0xffffff, 0xcc2222, 0xee7722, 0xf2cc22, 0x88bb33,
    0x228833, 0x22aacc, 0x2255cc, 0x5533aa, 0xaa3399, 0xee88aa, 0x8b5a2b, 0xf5deb3,
};

static GWorldPtr pic, undo_pic;
static WindowPtr win;
static enum tool tool = T_PENCIL;
static uint32_t color = 0x000000;
static int width_sel = 1;                 /* 0 thin, 1 medium, 2 thick */
static bool dirty, can_undo;
static char path[300];

/* ---- Pixels ------------------------------------------------------------------- */
static uint8_t *pixels(GWorldPtr gw)       /* xRGB, big-endian, CW * 4 bytes a row */
{
    PixMapHandle pm = rd32(gw + cpPortPixMap);
    return G(rd32(rd32(pm)));
}

static uint32_t get_px(int x, int y)
{
    const uint8_t *p = pixels(pic) + ((size_t)y * CW + (size_t)x) * 4;
    return (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put_px(int x, int y, uint32_t c)
{
    uint8_t *p = pixels(pic) + ((size_t)y * CW + (size_t)x) * 4;
    p[0] = 0; p[1] = (uint8_t)(c >> 16); p[2] = (uint8_t)(c >> 8); p[3] = (uint8_t)c;
}

static Rect canvas_rect(void) { return app_rect(CX, CY, CX + CW, CY + CH); }

/* Copy part of the picture (canvas coordinates) to the window. */
static void show(Rect r)
{
    Rect all = app_rect(0, 0, CW, CH);
    if (!SectRect(&r, &all, &r))
        return;
    Rect dst = r;
    OffsetRect(&dst, CX, CY);
    app_rgb(0x000000);
    app_rgb_back(0xffffff);
    CopyBits(pic + gpPortBits, win + gpPortBits, &r, &dst, srcCopy, 0);
}

static void copy_gworld(GWorldPtr from, GWorldPtr to)
{
    memcpy(pixels(to), pixels(from), (size_t)CW * CH * 4);
}

static void clear_picture(void)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(pic);
    Rect all = app_rect(0, 0, CW, CH);
    app_rgb(0xffffff);
    PaintRect(&all);
    SetPort(save);
}

static void checkpoint(void)
{
    copy_gworld(pic, undo_pic);
    can_undo = true;
    dirty = true;
}

/* ---- Tools ------------------------------------------------------------------- */
static int pen_size(void)
{
    static const int sizes[3][3] = { { 1, 4, 10 }, { 2, 8, 16 }, { 4, 14, 28 } };   /* pencil/line, brush, eraser */
    int k = tool == T_BRUSH || tool == T_SPRAY ? 1 : tool == T_ERASER ? 2 : 0;
    return sizes[width_sel][k];
}

static Rect tool_rect(int t)
{
    int col = t % 2, row = t / 2;
    return app_rect(6 + col * (TOOL + 2), CY + row * (TOOL + 2), 6 + col * (TOOL + 2) + TOOL, CY + row * (TOOL + 2) + TOOL);
}

static Rect swatch_rect(int i)
{
    int col = i % 2, row = i / 2;
    int top = CY + 5 * (TOOL + 2) + 10;
    return app_rect(6 + col * (TOOL + 2), top + row * 16, 6 + col * (TOOL + 2) + TOOL, top + row * 16 + 14);
}

static Rect current_rect(void)
{
    Rect s = swatch_rect(15);
    return app_rect(6, s.bottom + 10, 6 + 2 * TOOL + 2, s.bottom + 40);
}

static void draw_tool_icon(int t, Rect b)
{
    int cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
    Rect s = b;
    InsetRect(&s, 6, 7);
    app_rgb(0x000000);
    switch (t) {
    case T_PENCIL:
        MoveTo((int16_t)(b.left + 6), (int16_t)(b.bottom - 6));
        LineTo((int16_t)(b.right - 6), (int16_t)(b.top + 6));
        break;
    case T_BRUSH:
        PenSize(4, 4);
        MoveTo((int16_t)(b.left + 5), (int16_t)(b.bottom - 9));
        LineTo((int16_t)(b.right - 9), (int16_t)(b.top + 5));
        PenSize(1, 1);
        break;
    case T_ERASER:
        app_rgb(0xffffff);
        PaintRect(&s);
        app_rgb(0x000000);
        FrameRect(&s);
        break;
    case T_FILL: {
        Rect bk = app_rect(cx - 6, cy - 4, cx + 4, cy + 7);
        FrameRect(&bk);
        app_rgb(0x2255cc);
        Rect drop = app_rect(cx + 4, cy - 2, cx + 8, cy + 4);
        PaintOval(&drop);
        break;
    }
    case T_LINE:
        MoveTo((int16_t)(b.left + 5), (int16_t)(b.top + 5));
        LineTo((int16_t)(b.right - 6), (int16_t)(b.bottom - 6));
        break;
    case T_RECT:  FrameRect(&s); break;
    case T_OVAL:  FrameOval(&s); break;
    case T_FRECT: app_rgb(0x777777); PaintRect(&s); app_rgb(0); FrameRect(&s); break;
    case T_FOVAL: app_rgb(0x777777); PaintOval(&s); app_rgb(0); FrameOval(&s); break;
    case T_SPRAY:
        for (int i = 0; i < 14; i++) {
            Rect d = app_rect(cx - 6 + (i * 7) % 13, cy - 6 + (i * 5) % 13, cx - 5 + (i * 7) % 13, cy - 5 + (i * 5) % 13);
            PaintRect(&d);
        }
        break;
    }
}

static void draw_palette(void)
{
    for (int t = 0; t < NTOOLS; t++) {
        Rect b = tool_rect(t);
        app_rgb(t == (int)tool ? 0xa8b8e0 : 0xeeeeee);
        PaintRect(&b);
        app_bevel(&b, t != (int)tool);
        app_rgb(t == (int)tool ? 0x334488 : 0x999999);
        FrameRect(&b);
        draw_tool_icon(t, b);
    }
    for (int i = 0; i < 16; i++) {
        Rect s = swatch_rect(i);
        app_rgb(palette[i]);
        PaintRect(&s);
        app_rgb(palette[i] == color ? 0xcc2222 : 0x444444);
        FrameRect(&s);
        if (palette[i] == color) {
            InsetRect(&s, 1, 1);
            FrameRect(&s);
        }
    }
    Rect c = current_rect();
    app_rgb(color);
    PaintRect(&c);
    app_rgb(0x000000);
    FrameRect(&c);
    TextFont(kFontSans);
    TextSize(9);
    static const char *const sizes[] = { "Thin", "Medium", "Thick" };
    app_rgb(0x333333);
    app_text(6, c.bottom + 14, sizes[width_sel]);
    app_rgb(0x000000);
}

static void pa_draw(WindowPtr w)
{
    Rect r;
    GetPortRect(&r);
    app_rgb(0xdddddd);
    PaintRect(&r);
    Rect frame = canvas_rect();
    InsetRect(&frame, -1, -1);
    app_rgb(0x000000);
    FrameRect(&frame);
    draw_palette();
    show(app_rect(0, 0, CW, CH));
}

/* Flood fill from (x, y) with `color`: a scanline fill with a stack. */
static void flood(int x, int y)
{
    uint32_t from = get_px(x, y);
    if (from == color)
        return;
    int cap = 4096, n = 0;
    int16_t *st = kmalloc(sizeof(int16_t) * 2 * (size_t)cap);
    if (!st)
        return;
    st[n++] = (int16_t)x;
    st[n++] = (int16_t)y;
    while (n) {
        int py = st[--n], px = st[--n];
        if (get_px(px, py) != from)
            continue;
        int l = px, r = px;
        while (l > 0 && get_px(l - 1, py) == from) l--;
        while (r < CW - 1 && get_px(r + 1, py) == from) r++;
        for (int i = l; i <= r; i++)
            put_px(i, py, color);
        for (int dy = -1; dy <= 1; dy += 2) {
            int ny = py + dy;
            if (ny < 0 || ny >= CH)
                continue;
            for (int i = l; i <= r; i++) {
                if (get_px(i, ny) != from || (i > l && get_px(i - 1, ny) == from))
                    continue;
                if (n + 2 > cap * 2) {
                    int16_t *bigger = kmalloc(sizeof(int16_t) * 4 * (size_t)cap);
                    if (!bigger)
                        goto out;
                    memcpy(bigger, st, sizeof(int16_t) * (size_t)n);
                    kfree(st);
                    st = bigger;
                    cap *= 2;
                }
                st[n++] = (int16_t)i;
                st[n++] = (int16_t)ny;
            }
        }
    }
out:
    kfree(st);
}

static Point to_canvas(Point p)
{
    p.h = (int16_t)(p.h - CX);
    p.v = (int16_t)(p.v - CY);
    return p;
}

static uint32_t rnd = 12345;
static int next_rand(void) { rnd = rnd * 1103515245u + 12345u; return (int)(rnd >> 16 & 0x7fff); }

/* Freehand: pencil, brush, eraser and spray, until the button comes up. */
static void freehand(Point start)
{
    int sz = pen_size();
    uint32_t c = tool == T_ERASER ? 0xffffff : color;
    Point last = to_canvas(start);
    bool first = true;
    do {
        Point m;
        GetMouse(&m);
        m = to_canvas(m);
        if (!first && m.h == last.h && m.v == last.v && tool != T_SPRAY) {
            EventRecord e;
            WaitNextEvent(0, &e, 1, 0);
            continue;
        }
        SetPort(pic);
        app_rgb(c);
        Rect dirty_r;
        if (tool == T_SPRAY) {
            int rad = sz * 2;
            for (int i = 0; i < 12; i++) {
                int dx = next_rand() % (2 * rad + 1) - rad, dy = next_rand() % (2 * rad + 1) - rad;
                if (dx * dx + dy * dy > rad * rad)
                    continue;
                Rect d = app_rect(m.h + dx, m.v + dy, m.h + dx + 1, m.v + dy + 1);
                PaintRect(&d);
            }
            dirty_r = app_rect(m.h - rad, m.v - rad, m.h + rad + 1, m.v + rad + 1);
        } else {
            PenSize((int16_t)sz, (int16_t)sz);
            MoveTo((int16_t)(last.h - sz / 2), (int16_t)(last.v - sz / 2));
            LineTo((int16_t)(m.h - sz / 2), (int16_t)(m.v - sz / 2));
            PenSize(1, 1);
            Pt2Rect(last, m, &dirty_r);
            InsetRect(&dirty_r, (int16_t)(-sz), (int16_t)(-sz));
        }
        SetPort(win);
        show(dirty_r);
        last = m;
        first = false;
        EventRecord e;
        WaitNextEvent(0, &e, tool == T_SPRAY ? 2 : 1, 0);
    } while (StillDown());
}

static void shape(int t, Rect r, bool preview)
{
    int sz = pen_size();
    app_rgb(color);
    PenSize((int16_t)sz, (int16_t)sz);
    switch (t) {
    case T_RECT:  FrameRect(&r); break;
    case T_OVAL:  FrameOval(&r); break;
    case T_FRECT: PaintRect(&r); break;
    case T_FOVAL: PaintOval(&r); break;
    }
    PenSize(1, 1);
    (void)preview;
}

/* Lines and shapes: rubber-band in the window, then draw into the picture. */
static void rubber_band(Point start)
{
    Point a = start, b = start;
    Rect clip = canvas_rect();
    Rect prev = app_rect(0, 0, 0, 0);
    int sz = pen_size();
    do {
        Point m;
        GetMouse(&m);
        if (m.h != b.h || m.v != b.v || EmptyRect(&prev)) {
            b = m;
            Rect cr = prev;
            OffsetRect(&cr, -CX, -CY);
            show(cr);                       /* erase the last preview */
            ClipRect(&clip);
            Rect r;
            if (tool == T_LINE) {
                app_rgb(color);
                PenSize((int16_t)sz, (int16_t)sz);
                MoveTo((int16_t)(a.h - sz / 2), (int16_t)(a.v - sz / 2));
                LineTo((int16_t)(b.h - sz / 2), (int16_t)(b.v - sz / 2));
                PenSize(1, 1);
                Pt2Rect(a, b, &r);
            } else {
                Pt2Rect(a, b, &r);
                shape(tool, r, true);
            }
            InsetRect(&r, (int16_t)(-sz - 2), (int16_t)(-sz - 2));
            prev = r;
            Rect all = app_rect(-32000, -32000, 32000, 32000);
            ClipRect(&all);
        }
        EventRecord e;
        WaitNextEvent(0, &e, 1, 0);
    } while (StillDown());
    Point ca = to_canvas(a), cb = to_canvas(b);
    SetPort(pic);
    if (tool == T_LINE) {
        app_rgb(color);
        PenSize((int16_t)sz, (int16_t)sz);
        MoveTo((int16_t)(ca.h - sz / 2), (int16_t)(ca.v - sz / 2));
        LineTo((int16_t)(cb.h - sz / 2), (int16_t)(cb.v - sz / 2));
        PenSize(1, 1);
    } else {
        Rect r;
        Pt2Rect(ca, cb, &r);
        shape(tool, r, false);
    }
    SetPort(win);
    Rect cr = prev;
    OffsetRect(&cr, -CX, -CY);
    show(cr);
}

static void pa_click(WindowPtr w, Point p, const EventRecord *e)
{
    if (!pic)
        return;
    for (int t = 0; t < NTOOLS; t++) {
        Rect b = tool_rect(t);
        if (PtInRect(p, &b)) {
            tool = (enum tool)t;
            draw_palette();
            return;
        }
    }
    for (int i = 0; i < 16; i++) {
        Rect s = swatch_rect(i);
        if (PtInRect(p, &s)) {
            color = palette[i];
            draw_palette();
            return;
        }
    }
    Rect c = canvas_rect();
    if (!PtInRect(p, &c))
        return;
    checkpoint();
    switch (tool) {
    case T_FILL: {
        Point q = to_canvas(p);
        flood(q.h, q.v);
        show(app_rect(0, 0, CW, CH));
        break;
    }
    case T_PENCIL: case T_BRUSH: case T_ERASER: case T_SPRAY:
        freehand(p);
        break;
    default:
        rubber_band(p);
        break;
    }
    SetPort(w);
}

/* ---- Files ------------------------------------------------------------------- */
static bool write_bmp(const char *p)
{
    uint32_t row = CW * 3, size = 54 + row * CH;
    uint8_t *b = kmalloc(size);
    if (!b) {
        app_alert("There is not enough memory to save the picture.");
        return false;
    }
    memset(b, 0, 54);
    b[0] = 'B'; b[1] = 'M';
    uint32_t hdr[] = { size, 0, 54, 40, CW, CH };
    for (int i = 0; i < 6; i++)
        for (int k = 0; k < 4; k++)
            b[2 + i * 4 + k] = (uint8_t)(hdr[i] >> (8 * k));
    b[26] = 1;                              /* planes */
    b[28] = 24;                             /* bits per pixel */
    for (int y = 0; y < CH; y++) {
        uint8_t *o = b + 54 + (uint32_t)(CH - 1 - y) * row;
        for (int x = 0; x < CW; x++) {
            uint32_t c = get_px(x, y);
            o[x * 3] = (uint8_t)c;
            o[x * 3 + 1] = (uint8_t)(c >> 8);
            o[x * 3 + 2] = (uint8_t)(c >> 16);
        }
    }
    int err = vfs_write_file(p, b, size);
    kfree(b);
    if (err) {
        char m[160];
        ksnprintf(m, sizeof m, "The picture could not be saved: %s.", vfs_strerror(err));
        app_alert(m);
        return false;
    }
    kprintf("paint: saved %s\n", p);
    return true;
}

static void update_title(void)
{
    char t[300];
    ksnprintf(t, sizeof t, "Paint - %s", path[0] ? app_leaf(path) : "untitled");
    app_set_title(win, t);
}

static bool save_as(void)
{
    char dir[200], name[80], p[300];
    if (!app_documents_folder(dir, sizeof dir)) {
        app_alert("There is no disk that Ninefold may write to. Add the file ninefold/allow-writes to the SD card.");
        return false;
    }
    if (!app_ask_name("Save the picture in Documents as:", path[0] ? app_leaf(path) : "untitled.bmp", name, sizeof name))
        return false;
    int n = (int)strlen(name);
    if (n < 4 || (name[n - 4] != '.' && n + 4 < (int)sizeof name))
        ksnprintf(name + n, sizeof name - (size_t)n, ".bmp");
    ksnprintf(p, sizeof p, "%s/%s", dir, name);
    if (!write_bmp(p))
        return false;
    ksnprintf(path, sizeof path, "%s", p);
    dirty = false;
    update_title();
    return true;
}

static bool save(void)
{
    struct vfs_volume *v;
    const char *rel;
    if (!path[0] || vfs_resolve(path, &v, &rel) < 0 || !v->writable)
        return save_as();
    if (!write_bmp(path))
        return false;
    dirty = false;
    return true;
}

static bool may_discard(void)
{
    if (!dirty)
        return true;
    switch (app_ask_save(path[0] ? app_leaf(path) : "untitled")) {
    case 1:  return save();
    case 2:  return true;
    default: return false;
    }
}

bool paint_open_file(const char *p)
{
    if (!win || !wm_is_visible(win) || !pic)
        return false;
    void *data;
    uint32_t len, *px;
    int w, h;
    if (vfs_read_file(p, &data, &len, 16u << 20))
        return false;
    int err = bmp_decode(data, len, &px, &w, &h);
    kfree(data);
    if (err)
        return false;
    GrafPtr save_port;
    GetPort(&save_port);
    SetPort(win);
    bool go = may_discard();
    if (go) {
        clear_picture();
        for (int y = 0; y < MIN(h, CH); y++)
            for (int x = 0; x < MIN(w, CW); x++)
                put_px(x, y, px[(size_t)y * (size_t)w + (size_t)x] & 0xffffff);
        ksnprintf(path, sizeof path, "%s", p);
        dirty = false;
        can_undo = false;
        update_title();
        app_open(&app_paint);
        app_inval(win);
    }
    kfree(px);
    SetPort(save_port);
    return true;
}

/* ---- Hooks ------------------------------------------------------------------- */
static void pa_open(WindowPtr w)
{
    win = w;
    Rect b = app_rect(0, 0, CW, CH);
    pic = qd_new_gworld(&b);
    undo_pic = qd_new_gworld(&b);
    if (!pic || !undo_pic) {
        kprintf("paint: no memory for the picture\n");
        return;
    }
    clear_picture();
    SetPort(w);
    update_title();
}

static bool pa_close(WindowPtr w)
{
    if (!may_discard())
        return false;
    clear_picture();
    path[0] = 0;
    dirty = can_undo = false;
    update_title();
    return true;
}

static void pa_command(WindowPtr w, int item)
{
    switch (item) {
    case M_NEW:
        if (may_discard()) {
            clear_picture();
            path[0] = 0;
            dirty = can_undo = false;
            update_title();
            app_inval(w);
        }
        break;
    case M_SAVE:    save(); break;
    case M_SAVE_AS: save_as(); break;
    case M_SIZE1: case M_SIZE2: case M_SIZE3:
        width_sel = item - M_SIZE1;
        draw_palette();
        break;
    }
}

static void pa_adjust(WindowPtr w, MenuHandle m)
{
    for (int i = 0; i < 3; i++)
        CheckItem(m, (int16_t)(M_SIZE1 + i), width_sel == i);
}

static bool pa_can_edit(WindowPtr w, int cmd)
{
    return (cmd == EDIT_UNDO && can_undo) || cmd == EDIT_CLEAR;
}

static void pa_edit(WindowPtr w, int cmd)
{
    if (cmd == EDIT_UNDO && can_undo) {
        GWorldPtr t = pic;                  /* swap: Undo again redoes */
        pic = undo_pic;
        undo_pic = t;
        dirty = true;
    } else if (cmd == EDIT_CLEAR) {
        checkpoint();
        clear_picture();
    }
    show(app_rect(0, 0, CW, CH));
}

static bool pa_key(WindowPtr w, const EventRecord *e)
{
    char c = (char)(e->message & charCodeMask);
    static const char keys[] = "pbeflroROs";   /* tool shortcuts, in enum tool order */
    for (int t = 0; t < NTOOLS; t++)
        if (keys[t] == c) {
            tool = (enum tool)t;
            draw_palette();
            return true;
        }
    if (c >= '1' && c <= '3') {
        width_sel = c - '1';
        draw_palette();
        return true;
    }
    return false;
}

const struct app app_paint = {
    .name = "Paint", .width = CX + CW + 6, .height = CY + CH + 6,
    .left = 90, .top = 110,
    .menu_title = "Paint",
    .menu_items = "New Picture;Save/S;Save As\xc9;(-;Thin Lines;Medium Lines;Thick Lines",
    .open = pa_open, .draw = pa_draw, .click = pa_click, .key = pa_key, .close = pa_close,
    .command = pa_command, .adjust = pa_adjust, .edit = pa_edit, .can_edit = pa_can_edit,
};
