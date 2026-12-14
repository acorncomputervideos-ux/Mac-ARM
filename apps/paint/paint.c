/*
 * Paint - a native Ninefold application (original code; docs/APPS.md).
 *
 * A simple painting program on QuickDraw. The picture is an offscreen
 * GWorld; the tools draw into it with QuickDraw and the changed part is
 * copied to the window with CopyBits. Lines and shapes are rubber-banded
 * in the window and drawn into the picture when the button comes up. One
 * step of Undo keeps a copy of the picture from before the last change
 * (Undo again puts it back).
 *
 * Pictures are 24-bit BMP files, opened and saved with Standard File;
 * Paint's own pictures open in Paint from the Finder. Any 24- or 32-bit
 * BMP opens (the part that fits the canvas).
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, ALRT_SAVE = 129, ALRT_ERROR = 130 };
enum { SAVE_SAVE = 1, SAVE_CANCEL = 2, SAVE_DONT = 3 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_TOOLS = 131, M_LINES = 132 };
enum { I_ABOUT = 1 };
enum { I_NEW = 1, I_OPEN = 2, I_CLOSE = 4, I_SAVE = 5, I_SAVE_AS = 6, I_QUIT = 8 };
enum { I_UNDO = 1, I_CLEAR = 6 };
enum { I_THIN = 1, I_MEDIUM = 2, I_THICK = 3 };
#define BMP_TYPE 0x424d5066u                /* 'BMPf' */
#define PAINT_SIG 0x4e665061u               /* 'NfPa' */

#define CW 576
#define CH 432
#define CX 62                               /* the canvas in the window */
#define CY 6
#define TOOL 24
#define WIN_W (CX + CW + 6)
#define WIN_H (CY + CH + 6)

enum tool { T_PENCIL, T_BRUSH, T_ERASER, T_FILL, T_LINE, T_SPRAY, T_RECT, T_OVAL, T_FRECT, T_FOVAL, T_PICKER, NTOOLS };
static const char *const tool_names[NTOOLS] = {
    "Pencil", "Brush", "Eraser", "Paint Bucket", "Line", "Spray Can", "Rectangle", "Oval",
    "Filled Rectangle", "Filled Oval", "Colour Picker",
};
static const char tool_keys[NTOOLS + 1] = "pbeflsroROi";

static const uint32_t palette[16] = {
    0x000000, 0x555555, 0x999999, 0xffffff, 0xcc2222, 0xee7722, 0xf2cc22, 0x88bb33,
    0x228833, 0x22aacc, 0x2255cc, 0x5533aa, 0xaa3399, 0xee88aa, 0x8b5a2b, 0xf5deb3,
};

static GWorldPtr pic, undo_pic;
static WindowPtr win;
static enum tool tool = T_PENCIL;
static uint32_t colour = 0x000000;
static int width_sel = 1;                   /* 0 thin, 1 medium, 2 thick */
static bool dirty, can_undo, has_file, quitting;
static FSSpec spec;

/* ---- helpers ---- */
static RGBColor rgbc(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    return r;
}
static void rgb(uint32_t c) { RGBColor r = rgbc(c); RGBForeColor(&r); }
static void rgb_back(uint32_t c) { RGBColor r = rgbc(c); RGBBackColor(&r); }

static Rect rect(int l, int t, int r, int b)
{
    Rect x;
    SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b);
    return x;
}

static void text_at(int h, int v, const char *s)
{
    MoveTo((int16_t)h, (int16_t)v);
    DrawText(s, 0, (int16_t)strlen(s));
}

static void fail(const char *what, OSErr e)
{
    char m[120];
    uint8_t pm[121];
    ksnprintf(m, sizeof m, "Paint can't %s (error %d).", what, e);
    kprintf("Paint: %s\n", m);
    ParamText(nf_pstr(pm, m), NULL, NULL, NULL);
    StopAlert(ALRT_ERROR, NULL);
}

/* ---- pixels ---- */
static uint8_t *pixels(GWorldPtr gw, uint32_t *row)  /* xRGB, big-endian */
{
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t p = rd32(pm);
    *row = rd16(p + 4) & 0x3fff;
    return G(rd32(p));
}

static uint32_t get_px(int x, int y)
{
    uint32_t row;
    const uint8_t *p = pixels(pic, &row) + (size_t)y * row + (size_t)x * 4;
    return (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put_px(uint8_t *base, uint32_t row, int x, int y, uint32_t c)
{
    uint8_t *p = base + (size_t)y * row + (size_t)x * 4;
    p[0] = 0; p[1] = (uint8_t)(c >> 16); p[2] = (uint8_t)(c >> 8); p[3] = (uint8_t)c;
}

static Rect canvas_rect(void) { return rect(CX, CY, CX + CW, CY + CH); }

/* Copy part of the picture (canvas coordinates) to the window. */
static void show(Rect r)
{
    Rect all = rect(0, 0, CW, CH);
    if (!SectRect(&r, &all, &r))
        return;
    Rect dst = r;
    OffsetRect(&dst, CX, CY);
    rgb(0x000000);
    rgb_back(0xffffff);
    CopyBits(pic + gpPortBits, win + gpPortBits, &r, &dst, srcCopy, 0);
    rgb_back(0xdddddd);
}

static void show_all(void) { show(rect(0, 0, CW, CH)); }

static void copy_gworld(GWorldPtr from, GWorldPtr to)
{
    uint32_t r1, r2;
    uint8_t *a = pixels(from, &r1), *b = pixels(to, &r2);
    for (int y = 0; y < CH; y++)
        memcpy(b + (size_t)y * r2, a + (size_t)y * r1, (size_t)CW * 4);
}

static void clear_picture(void)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(pic);
    Rect all = rect(0, 0, CW, CH);
    rgb(0xffffff);
    PaintRect(&all);
    SetPort(save);
}

static void checkpoint(void)
{
    copy_gworld(pic, undo_pic);
    can_undo = true;
    dirty = true;
}

/* ---- the palette ---- */
static int pen_size(void)
{
    static const int sizes[3][3] = { { 1, 4, 10 }, { 2, 8, 16 }, { 4, 14, 28 } };   /* pencil/line, brush, eraser */
    int k = tool == T_BRUSH || tool == T_SPRAY ? 1 : tool == T_ERASER ? 2 : 0;
    return sizes[width_sel][k];
}

static Rect tool_rect(int t)
{
    int col = t % 2, row = t / 2;
    int l = 6 + col * (TOOL + 2), top = CY + row * (TOOL + 2);
    return rect(l, top, l + TOOL, top + TOOL);
}

static Rect swatch_rect(int i)
{
    int col = i % 2, row = i / 2;
    int top = CY + 6 * (TOOL + 2) + 8;
    int l = 6 + col * (TOOL + 2);
    return rect(l, top + row * 16, l + TOOL, top + row * 16 + 14);
}

static Rect current_rect(void)
{
    Rect s = swatch_rect(15);
    return rect(6, s.bottom + 10, 6 + 2 * TOOL + 2, s.bottom + 38);
}

static Rect width_rect(int i)
{
    Rect c = current_rect();
    int top = c.bottom + 10 + i * 16;
    return rect(6, top, 6 + 2 * TOOL + 2, top + 14);
}

static void bevel(const Rect *r, bool raised)
{
    rgb(raised ? 0xffffff : 0x888888);
    MoveTo(r->left, (int16_t)(r->bottom - 1));
    LineTo(r->left, r->top);
    LineTo((int16_t)(r->right - 1), r->top);
    rgb(raised ? 0x888888 : 0xffffff);
    LineTo((int16_t)(r->right - 1), (int16_t)(r->bottom - 1));
    LineTo(r->left, (int16_t)(r->bottom - 1));
}

static void draw_tool_icon(int t, Rect b)
{
    int cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
    Rect s = b;
    InsetRect(&s, 6, 7);
    rgb(0x000000);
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
        rgb(0xffffff);
        PaintRect(&s);
        rgb(0x000000);
        FrameRect(&s);
        break;
    case T_FILL: {
        Rect bk = rect(cx - 6, cy - 4, cx + 4, cy + 7);
        FrameRect(&bk);
        rgb(0x2255cc);
        Rect drop = rect(cx + 4, cy - 2, cx + 8, cy + 4);
        PaintOval(&drop);
        break;
    }
    case T_LINE:
        MoveTo((int16_t)(b.left + 5), (int16_t)(b.top + 5));
        LineTo((int16_t)(b.right - 6), (int16_t)(b.bottom - 6));
        break;
    case T_SPRAY:
        for (int i = 0; i < 14; i++) {
            Rect d = rect(cx - 6 + (i * 7) % 13, cy - 6 + (i * 5) % 13, cx - 5 + (i * 7) % 13, cy - 5 + (i * 5) % 13);
            PaintRect(&d);
        }
        break;
    case T_RECT:  FrameRect(&s); break;
    case T_OVAL:  FrameOval(&s); break;
    case T_FRECT: rgb(0x777777); PaintRect(&s); rgb(0); FrameRect(&s); break;
    case T_FOVAL: rgb(0x777777); PaintOval(&s); rgb(0); FrameOval(&s); break;
    case T_PICKER: {                        /* an eyedropper */
        PenSize(2, 2);
        MoveTo((int16_t)(b.left + 6), (int16_t)(b.bottom - 7));
        LineTo((int16_t)(b.right - 10), (int16_t)(b.top + 9));
        PenSize(1, 1);
        Rect bulb = rect(b.right - 11, b.top + 4, b.right - 5, b.top + 10);
        PaintOval(&bulb);
        break;
    }
    }
}

static void draw_palette(void)
{
    for (int t = 0; t < NTOOLS; t++) {
        Rect b = tool_rect(t);
        rgb(t == (int)tool ? 0xa8b8e0 : 0xeeeeee);
        PaintRect(&b);
        bevel(&b, t != (int)tool);
        rgb(t == (int)tool ? 0x334488 : 0x999999);
        FrameRect(&b);
        draw_tool_icon(t, b);
    }
    for (int i = 0; i < 16; i++) {
        Rect s = swatch_rect(i);
        rgb(palette[i]);
        PaintRect(&s);
        rgb(palette[i] == colour ? 0xcc2222 : 0x444444);
        FrameRect(&s);
        if (palette[i] == colour) {
            InsetRect(&s, 1, 1);
            FrameRect(&s);
        }
    }
    Rect c = current_rect();
    rgb(colour);
    PaintRect(&c);
    rgb(0x000000);
    FrameRect(&c);
    for (int i = 0; i < 3; i++) {           /* the line widths */
        Rect w = width_rect(i);
        rgb(i == width_sel ? 0xa8b8e0 : 0xeeeeee);
        PaintRect(&w);
        rgb(i == width_sel ? 0x334488 : 0x999999);
        FrameRect(&w);
        rgb(0x000000);
        int th = (i + 1) * 2 - 1;
        Rect bar = rect(w.left + 6, (w.top + w.bottom - th) / 2, w.right - 6, (w.top + w.bottom - th) / 2 + th);
        PaintRect(&bar);
    }
    /* the tool's name, under it all */
    Rect last = width_rect(2);
    Rect band = rect(2, last.bottom + 4, CX - 4, last.bottom + 34);
    rgb(0xdddddd);
    PaintRect(&band);
    TextFont(kFontSans);
    TextSize(9);
    rgb(0x333333);
    const char *n = tool_names[tool];
    const char *sp = NULL;
    for (const char *q = n; *q; q++)
        if (*q == ' ')
            sp = q;
    if (sp) {                               /* two words: two lines */
        MoveTo(6, (int16_t)(band.top + 10));
        DrawText(n, 0, (int16_t)(sp - n));
        text_at(6, band.top + 22, sp + 1);
    } else
        text_at(6, band.top + 10, n);
    rgb(0x000000);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    rgb(0xdddddd);
    PaintRect(&r);
    Rect frame = canvas_rect();
    InsetRect(&frame, -1, -1);
    rgb(0x000000);
    FrameRect(&frame);
    draw_palette();
    show_all();
}

/* ---- the tools ---- */
/* Flood fill from (x, y) with the colour: a scanline fill with a stack. */
static void flood(int x, int y)
{
    uint32_t from = get_px(x, y);
    if (from == colour)
        return;
    uint32_t row;
    uint8_t *base = pixels(pic, &row);
    int cap = 8192, n = 0;
    Ptr sp = NewPtr((Size)(sizeof(int16_t) * 2 * (size_t)cap));
    if (!sp) {
        SysBeep(1);
        return;
    }
    int16_t *st = G(sp);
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
            put_px(base, row, i, py, colour);
        for (int dy = -1; dy <= 1; dy += 2) {
            int ny = py + dy;
            if (ny < 0 || ny >= CH)
                continue;
            for (int i = l; i <= r; i++) {
                if (get_px(i, ny) != from || (i > l && get_px(i - 1, ny) == from))
                    continue;
                if (n + 2 > cap * 2) {
                    Ptr bigger = NewPtr((Size)(sizeof(int16_t) * 4 * (size_t)cap));
                    if (!bigger)
                        goto out;
                    memcpy(G(bigger), st, sizeof(int16_t) * (size_t)n);
                    DisposePtr(sp);
                    sp = bigger;
                    st = G(sp);
                    cap *= 2;
                }
                st[n++] = (int16_t)i;
                st[n++] = (int16_t)ny;
            }
        }
    }
out:
    DisposePtr(sp);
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
    uint32_t c = tool == T_ERASER ? 0xffffff : colour;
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
        rgb(c);
        Rect dirty_r;
        if (tool == T_SPRAY) {
            int rad = sz * 2;
            for (int i = 0; i < 12; i++) {
                int dx = next_rand() % (2 * rad + 1) - rad, dy = next_rand() % (2 * rad + 1) - rad;
                if (dx * dx + dy * dy > rad * rad)
                    continue;
                Rect d = rect(m.h + dx, m.v + dy, m.h + dx + 1, m.v + dy + 1);
                PaintRect(&d);
            }
            dirty_r = rect(m.h - rad, m.v - rad, m.h + rad + 1, m.v + rad + 1);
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

static void shape(int t, Rect r)
{
    int sz = pen_size();
    rgb(colour);
    PenSize((int16_t)sz, (int16_t)sz);
    switch (t) {
    case T_RECT:  FrameRect(&r); break;
    case T_OVAL:  FrameOval(&r); break;
    case T_FRECT: PaintRect(&r); break;
    case T_FOVAL: PaintOval(&r); break;
    }
    PenSize(1, 1);
}

/* Shift makes a shape square (or a circle), and a line straight. */
static Point constrain(Point a, Point b, bool shift)
{
    if (!shift)
        return b;
    int dx = b.h - a.h, dy = b.v - a.v;
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (tool == T_LINE) {
        if (adx > 2 * ady)
            b.v = a.v;                      /* horizontal */
        else if (ady > 2 * adx)
            b.h = a.h;                      /* vertical */
        else {
            int d = adx < ady ? adx : ady;  /* 45 degrees */
            b.h = (int16_t)(a.h + (dx < 0 ? -d : d));
            b.v = (int16_t)(a.v + (dy < 0 ? -d : d));
        }
    } else {
        int d = adx < ady ? adx : ady;
        b.h = (int16_t)(a.h + (dx < 0 ? -d : d));
        b.v = (int16_t)(a.v + (dy < 0 ? -d : d));
    }
    return b;
}

static void draw_line(Point a, Point b, int sz)
{
    rgb(colour);
    PenSize((int16_t)sz, (int16_t)sz);
    MoveTo((int16_t)(a.h - sz / 2), (int16_t)(a.v - sz / 2));
    LineTo((int16_t)(b.h - sz / 2), (int16_t)(b.v - sz / 2));
    PenSize(1, 1);
}

/* Lines and shapes: rubber-band in the window, then draw into the picture. */
static void rubber_band(Point start, bool shift)
{
    Point a = start, b = start;
    Rect clip = canvas_rect();
    Rect prev = rect(0, 0, 0, 0);
    int sz = pen_size();
    bool moved = false;
    do {
        Point m;
        GetMouse(&m);
        m = constrain(a, m, shift);
        if (m.h != b.h || m.v != b.v || !moved) {
            b = m;
            moved = true;
            Rect cr = prev;
            OffsetRect(&cr, -CX, -CY);
            show(cr);                       /* erase the last preview */
            ClipRect(&clip);
            Rect r;
            Pt2Rect(a, b, &r);
            if (tool == T_LINE)
                draw_line(a, b, sz);
            else
                shape(tool, r);
            InsetRect(&r, (int16_t)(-sz - 2), (int16_t)(-sz - 2));
            prev = r;
            Rect all = rect(-32000, -32000, 32000, 32000);
            ClipRect(&all);
        }
        EventRecord e;
        WaitNextEvent(0, &e, 1, 0);
    } while (StillDown());
    Point ca = to_canvas(a), cb = to_canvas(b);
    SetPort(pic);
    if (tool == T_LINE) {
        draw_line(ca, cb, sz);
    } else {
        Rect r;
        Pt2Rect(ca, cb, &r);
        shape(tool, r);
    }
    SetPort(win);
    Rect cr = prev;
    OffsetRect(&cr, -CX, -CY);
    show(cr);
}

static void content_click(Point p, const EventRecord *e)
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
            colour = palette[i];
            draw_palette();
            return;
        }
    }
    for (int i = 0; i < 3; i++) {
        Rect w = width_rect(i);
        if (PtInRect(p, &w)) {
            width_sel = i;
            draw_palette();
            return;
        }
    }
    Rect c = canvas_rect();
    if (!PtInRect(p, &c))
        return;
    if (tool == T_PICKER) {
        Point q = to_canvas(p);
        colour = get_px(q.h, q.v);
        tool = T_PENCIL;
        draw_palette();
        return;
    }
    checkpoint();
    switch (tool) {
    case T_FILL: {
        Point q = to_canvas(p);
        flood(q.h, q.v);
        show_all();
        break;
    }
    case T_PENCIL: case T_BRUSH: case T_ERASER: case T_SPRAY:
        freehand(p);
        break;
    default:
        rubber_band(p, (e->modifiers & shiftKey) != 0);
        break;
    }
    SetPort(win);
}

/* ---- files: 24-bit BMP ---- */
static void le32(uint8_t *b, uint32_t v) { for (int k = 0; k < 4; k++) b[k] = (uint8_t)(v >> (8 * k)); }
static uint32_t rd_le32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }

static bool write_bmp(void)
{
    uint32_t row = CW * 3, size = 54 + row * CH;
    uint8_t hdr[54];
    memset(hdr, 0, sizeof hdr);
    hdr[0] = 'B';
    hdr[1] = 'M';
    le32(hdr + 2, size);
    le32(hdr + 10, 54);
    le32(hdr + 14, 40);
    le32(hdr + 18, CW);
    le32(hdr + 22, CH);
    hdr[26] = 1;                            /* planes */
    hdr[28] = 24;                           /* bits per pixel */
    le32(hdr + 34, row * CH);
    OSErr e = FSpCreate(&spec, PAINT_SIG, BMP_TYPE, smSystemScript);
    if (e != noErr && e != dupFNErr) {
        fail("create the file", e);
        return false;
    }
    int16_t ref;
    if ((e = FSpOpenDF(&spec, fsRdWrPerm, &ref)) != noErr) {
        fail("open the file", e);
        return false;
    }
    int32_t n = (int32_t)sizeof hdr;
    e = FSWrite(ref, &n, hdr);
    static uint8_t line[CW * 3];
    for (int y = CH - 1; y >= 0 && e == noErr; y--) {   /* bottom row first */
        for (int x = 0; x < CW; x++) {
            uint32_t c = get_px(x, y);
            line[x * 3] = (uint8_t)c;
            line[x * 3 + 1] = (uint8_t)(c >> 8);
            line[x * 3 + 2] = (uint8_t)(c >> 16);
        }
        n = (int32_t)row;
        e = FSWrite(ref, &n, line);
    }
    if (e == noErr)
        e = SetEOF(ref, (int32_t)size);
    OSErr ce = FSClose(ref);
    if (e == noErr)
        e = ce;
    if (e != noErr) {
        fail("write the picture", e);
        return false;
    }
    /* make sure the Finder knows it is ours, even if the file was already there */
    FInfo fi;
    if (FSpGetFInfo(&spec, &fi) == noErr && (fi.fdType != BMP_TYPE || fi.fdCreator != PAINT_SIG)) {
        fi.fdType = BMP_TYPE;
        fi.fdCreator = PAINT_SIG;
        FSpSetFInfo(&spec, &fi);
    }
    dirty = false;
    return true;
}

static void set_title(void)
{
    if (has_file)
        SetWTitle(win, spec.name);
    else
        SetWTitle(win, (const uint8_t *)"\x08" "untitled");
}

static bool save_as(void)
{
    uint8_t name[64];
    if (has_file)
        memcpy(name, spec.name, (size_t)spec.name[0] + 1);
    else
        memcpy(name, "\x0c" "untitled.bmp", 13);
    StandardFileReply reply;
    StandardPutFile((const uint8_t *)"\x10" "Save picture as:", name, &reply);
    if (!reply.sfGood)
        return false;
    FSSpec s = reply.sfFile;
    int n = s.name[0];
    bool ext = n >= 4 && s.name[n - 3] == '.';
    if (!ext && n + 4 <= 63) {              /* add .bmp, so other programs know it too */
        memcpy(s.name + 1 + n, ".bmp", 4);
        s.name[0] = (uint8_t)(n + 4);
    }
    spec = s;
    has_file = true;
    if (!write_bmp())
        return false;
    set_title();
    return true;
}

static bool save(void)
{
    return has_file ? write_bmp() : save_as();
}

/* Ask before throwing away a changed picture: false if the user cancelled. */
static bool may_discard(const char *doing)
{
    if (!dirty)
        return true;
    uint8_t title[256], pd[64];
    GetWTitle(win, title);
    HiliteMenu(0);
    AEInteractWithUser(-1, NULL, NULL);
    ParamText(title, nf_pstr(pd, doing), NULL, NULL);
    int16_t item = CautionAlert(ALRT_SAVE, NULL);
    if (item == SAVE_CANCEL)
        return false;
    if (item == SAVE_SAVE)
        return save();
    return true;
}

static void new_picture(void)
{
    if (!may_discard("starting a new one"))
        return;
    clear_picture();
    has_file = dirty = can_undo = false;
    set_title();
    SetPort(win);
    show_all();
}

static void open_spec(const FSSpec *s)
{
    int16_t ref;
    OSErr e = FSpOpenDF(s, fsRdPerm, &ref);
    if (e != noErr) {
        fail("open the file", e);
        return;
    }
    uint8_t hdr[54];
    int32_t n = (int32_t)sizeof hdr;
    e = FSRead(ref, &n, hdr);
    uint32_t off = rd_le32(hdr + 10), w = rd_le32(hdr + 18), bpp = hdr[28];
    int32_t h = (int32_t)rd_le32(hdr + 22);
    if (e != noErr || n < 54 || hdr[0] != 'B' || hdr[1] != 'M' || (bpp != 24 && bpp != 32) ||
        rd_le32(hdr + 30) != 0 || w == 0 || w > 16384 || h == 0) {
        FSClose(ref);
        fail("read this picture: Paint opens 24- and 32-bit BMP files", e ? e : paramErr);
        return;
    }
    if (!may_discard("opening another")) {
        FSClose(ref);
        return;
    }
    bool top_down = h < 0;
    if (top_down)
        h = -h;
    uint32_t bytes = bpp / 8, row = (w * bytes + 3) & ~3u;
    Ptr line = NewPtr((Size)row);
    if (!line) {
        FSClose(ref);
        fail("make room for the picture", memFullErr);
        return;
    }
    clear_picture();
    uint32_t prow;
    uint8_t *base = pixels(pic, &prow);
    for (int32_t i = 0; i < h && e == noErr; i++) {
        int y = top_down ? i : h - 1 - i;
        if (y >= CH) {
            continue;
        }
        e = SetFPos(ref, fsFromStart, (int32_t)(off + (uint32_t)i * row));
        n = (int32_t)row;
        if (e == noErr)
            e = FSRead(ref, &n, G(line));
        const uint8_t *src = G(line);
        for (uint32_t x = 0; x < w && x < CW; x++)
            put_px(base, prow, (int)x, y,
                   (uint32_t)src[x * bytes + 2] << 16 | (uint32_t)src[x * bytes + 1] << 8 | src[x * bytes]);
    }
    if (e == eofErr)
        e = noErr;
    DisposePtr(line);
    FSClose(ref);
    spec = *s;
    has_file = true;
    dirty = can_undo = false;
    set_title();
    SetPort(win);
    show_all();
    if (e != noErr)
        fail("read all of the picture", e);
}

static void open_picture(void)
{
    StandardFileReply reply;
    StandardGetFile(NULL, -1, NULL, &reply);
    if (reply.sfGood)
        open_spec(&reply.sfFile);
}

/* ---- menus and events ---- */
static void quit(void)
{
    if (!may_discard("quitting"))
        return;
    quitting = true;
}

static void update_menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), t = GetMenuHandle(M_TOOLS), l = GetMenuHandle(M_LINES);
    if (can_undo)
        EnableItem(e, I_UNDO);
    else
        DisableItem(e, I_UNDO);
    for (int i = 0; i < NTOOLS; i++)
        CheckItem(t, (int16_t)(i + 1), i == (int)tool);
    for (int i = 0; i < 3; i++)
        CheckItem(l, (int16_t)(i + 1), i == width_sel);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    SetPort(win);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_NEW)
            new_picture();
        else if (item == I_OPEN)
            open_picture();
        else if (item == I_SAVE)
            save();
        else if (item == I_SAVE_AS)
            save_as();
        else if (item == I_CLOSE || item == I_QUIT)
            quit();
        break;
    case M_EDIT:
        if (item == I_UNDO && can_undo) {
            GWorldPtr t = pic;              /* swap: Undo again redoes */
            pic = undo_pic;
            undo_pic = t;
            dirty = true;
            show_all();
        } else if (item == I_CLEAR) {
            checkpoint();
            clear_picture();
            show_all();
        }
        break;
    case M_TOOLS:
        if (item >= 1 && item <= NTOOLS) {
            tool = (enum tool)(item - 1);
            draw_palette();
        }
        break;
    case M_LINES:
        if (item >= 1 && item <= 3) {
            width_sel = item - 1;
            draw_palette();
        }
        break;
    }
    HiliteMenu(0);
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quit();
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            content_click(p, e);
        }
        break;
    }
}

static void key_down(const EventRecord *e)
{
    char c = (char)(e->message & charCodeMask);
    if (e->modifiers & cmdKey) {
        update_menus();
        do_command(MenuKey((int16_t)c));
        return;
    }
    SetPort(win);
    for (int t = 0; t < NTOOLS; t++)
        if (tool_keys[t] == c) {
            tool = (enum tool)t;
            draw_palette();
            return;
        }
    if (c >= '1' && c <= '3') {
        width_sel = c - '1';
        draw_palette();
    }
}

static void handle_event(EventRecord *e)
{
    switch (e->what) {
    case mouseDown:
        mouse_down(e);
        break;
    case keyDown:
    case autoKey:
        key_down(e);
        break;
    case updateEvt: {
        WindowPtr w = (WindowPtr)e->message;
        SetPort(w);
        BeginUpdate(w);
        draw_all();
        EndUpdate(w);
        break;
    }
    case kHighLevelEvent:
        AEProcessAppleEvent(e);
        break;
    }
}

static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return noErr;
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList docs;
    OSErr e = AEGetParamDesc(ev, keyDirectObject, typeAEList, &docs);
    if (e != noErr)
        return e;
    int32_t n = 0;
    AECountItems(&docs, &n);
    if (n >= 1) {                           /* one picture at a time: the first */
        FSSpec s;
        AEKeyword key;
        DescType type;
        int32_t got;
        if (AEGetNthPtr(&docs, 1, typeFSS, &key, &type, &s, (int32_t)sizeof s, &got) == noErr)
            open_spec(&s);
    }
    AEDisposeDesc(&docs);
    return noErr;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quit();
    return quitting ? noErr : userCanceledErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    Rect b = rect(0, 0, CW, CH);
    if (NewGWorld(&pic, 32, &b, 0, 0, 0) != noErr || NewGWorld(&undo_pic, 32, &b, 0, 0, 0) != noErr) {
        kprintf("Paint: no memory for the picture\n");
        return 1;
    }
    clear_picture();
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return 1;
    SizeWindow(win, WIN_W, WIN_H, false);
    SetPort(win);
    rgb_back(0xdddddd);
    set_title();
    ShowWindow(win);
    SelectWindow(win);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, do_open_app, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    while (!quitting) {
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, 30, 0))
            handle_event(&e);
    }
    DisposeWindow(win);
    DisposeGWorld(pic);
    DisposeGWorld(undo_pic);
    return 0;
}
