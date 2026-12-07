/*
 * Special > QuickDraw Demo: a window whose content is drawn only through
 * QuickDraw calls (src/toolbox/quickdraw.c) in a colour port placed over
 * the window's content area. It exercises shapes, patterns, transfer
 * modes, regions, clipping, text in several faces and CopyBits scaling.
 */
#include "ui/wm.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "kprintf.h"
#include "timer.h"

static GrafPtr qport;
static GWorldPtr icon;

static void rgb(uint32_t c)
{
    RGBColor k = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101), (uint16_t)((c & 0xff) * 0x101) };
    RGBForeColor(&k);
}

static void label(int h, int v, const char *s)
{
    TextFont(kFontSans);
    TextSize(10);
    TextFace(bold);
    rgb(0x000000);
    MoveTo((int16_t)h, (int16_t)v);
    qd_draw_cstring(s);
    TextFace(normal);
}

static Rect rc(int l, int t, int r, int b) { Rect x; SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b); return x; }

/* A 16x16 picture drawn with QuickDraw into an offscreen GWorld. */
static void make_icon(void)
{
    Rect b = rc(0, 0, 16, 16);
    icon = qd_new_gworld(&b);
    if (!icon)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(icon);
    EraseRect(&b);
    rgb(0xffcc00);
    Rect face = rc(1, 1, 15, 15);
    PaintOval(&face);
    rgb(0x000000);
    FrameOval(&face);
    Rect e1 = rc(5, 5, 7, 7), e2 = rc(9, 5, 11, 7), m = rc(4, 4, 12, 12);
    PaintRect(&e1);
    PaintRect(&e2);
    FrameArc(&m, 120, 120);
    SetPort(save);
}

static void shapes(void)
{
    label(10, 16, "Shapes and patterns");
    Rect r = rc(10, 26, 70, 76);
    rgb(0x000000);
    FillRect(&r, &qdLtGray);
    FrameRect(&r);
    r = rc(80, 26, 140, 76);
    rgb(0xcc2222);
    PaintOval(&r);
    rgb(0x000000);
    PenSize(2, 2);
    FrameOval(&r);
    PenNormal();
    r = rc(150, 26, 210, 76);
    rgb(0x2255cc);
    FillRoundRect(&r, 20, 20, &qdDkGray);
    rgb(0x000000);
    FrameRoundRect(&r, 20, 20);

    /* a pie chart from arcs */
    static const uint32_t pie[] = { 0x3366cc, 0xdc3912, 0xff9900, 0x109618 };
    static const int16_t ang[] = { 0, 130, 220, 290, 360 };
    r = rc(10, 86, 70, 146);
    for (int i = 0; i < 4; i++) {
        rgb(pie[i]);
        PaintArc(&r, ang[i], (int16_t)(ang[i + 1] - ang[i]));
    }
    rgb(0x000000);
    FrameOval(&r);

    /* a star polygon, even-odd filled */
    MoveTo(110, 86);
    PolyHandle star = OpenPoly();
    LineTo(124, 144); LineTo(80, 106); LineTo(140, 106); LineTo(96, 144); LineTo(110, 86);
    ClosePoly();
    rgb(0x109618);
    PaintPoly(star);
    rgb(0x000000);
    FramePoly(star);
    KillPoly(star);

    /* lines in pen sizes */
    for (int i = 0; i < 5; i++) {
        PenSize((int16_t)(i + 1), (int16_t)(i + 1));
        rgb(i & 1 ? 0x2255cc : 0x000000);
        MoveTo(152, (int16_t)(90 + 11 * i));
        LineTo(208, (int16_t)(86 + 13 * i));
    }
    PenNormal();
}

static void modes(void)
{
    label(230, 16, "Transfer modes");
    Rect r = rc(230, 26, 330, 76);
    rgb(0x000000);
    FillRect(&r, &qdGray);
    PenMode(patXor);
    Rect o = rc(250, 34, 310, 68);
    PaintOval(&o);
    PenMode(patOr);
    rgb(0xcc2222);
    PenPat(&qdLtGray);
    Rect o2 = rc(290, 30, 340, 72);
    PaintOval(&o2);
    PenNormal();

    Rect r2 = rc(230, 86, 340, 146);
    rgb(0x2255cc);
    PaintRect(&r2);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    TextMode(srcXor);
    MoveTo(240, 110);
    qd_draw_cstring("srcXor text");
    TextMode(srcCopy);
    rgb(0x000000);
    MoveTo(240, 132);
    qd_draw_cstring("srcCopy text");
    TextMode(srcOr);
    TextFace(normal);
    Rect inv = rc(236, 116, 336, 120);
    InvertRect(&inv);
}

static void regions(void)
{
    label(360, 16, "Regions and clipping");
    RgnHandle rg = NewRgn();
    OpenRgn();
    Rect a = rc(360, 26, 420, 86), b = rc(390, 46, 460, 106), c = rc(370, 70, 450, 90);
    FrameOval(&a);
    FrameOval(&b);
    FrameRect(&c);
    CloseRgn(rg);
    rgb(0x7744aa);
    FillRgn(rg, &qdGray);
    rgb(0x000000);
    FrameRgn(rg);

    /* lines clipped to an oval */
    RgnHandle save = NewRgn(), clip = NewRgn();
    GetClip(save);
    OpenRgn();
    Rect co = rc(470, 26, 580, 136);
    FrameOval(&co);
    CloseRgn(clip);
    SetClip(clip);
    static const uint32_t col[] = { 0xcc2222, 0xff9900, 0x109618, 0x2255cc, 0x7744aa };
    for (int i = 0; i <= 40; i++) {
        rgb(col[i % 5]);
        MoveTo(470, 136);
        LineTo((int16_t)(470 + i * 3), 26);
        MoveTo(470, 136);
        LineTo(580, (int16_t)(136 - i * 3));
    }
    SetClip(save);
    rgb(0x000000);
    FrameOval(&co);
    DisposeRgn(save);
    DisposeRgn(clip);
    DisposeRgn(rg);
}

static void text(void)
{
    label(10, 172, "Text through the Font Manager");
    static const struct { int16_t font, size, face; const char *s; } lines[] = {
        { systemFont, 12, normal, "Ninefold System 12 - the system font" },
        { kFontSans, 12, normal, "Ninefold Sans 12 - The quick brown fox" },
        { kFontSans, 12, bold, "Ninefold Sans 12 bold" },
        { kFontSans, 10, underline, "Ninefold Sans 10 underlined" },
        { kFontSans, 9, normal, "Ninefold Sans 9 - small print for lists and labels" },
        { kFontMono, 10, normal, "Ninefold Mono 10: for (i = 0; i < n; i++)" },
    };
    int v = 192;
    for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        TextFont(lines[i].font);
        TextSize(lines[i].size);
        TextFace(lines[i].face);
        FontInfo fi;
        GetFontInfo(&fi);
        rgb(0x000000);
        MoveTo(10, (int16_t)v);
        qd_draw_cstring(lines[i].s);
        v += fi.ascent + fi.descent + fi.leading + 2;
    }
    TextFace(normal);
}

static void copybits(void)
{
    label(360, 172, "CopyBits from an offscreen GWorld");
    if (!icon)
        make_icon();
    if (!icon)
        return;
    Rect src = rc(0, 0, 16, 16);
    int h = 360;
    for (int k = 1; k <= 4; k++) {
        Rect dst = rc(h, 186, h + 16 * k, 186 + 16 * k);
        CopyBits(icon + gpPortBits, qport + gpPortBits, &src, &dst, srcCopy, 0);
        h += 16 * k + 8;
    }
    /* stretched, and masked by a region */
    Rect wide = rc(360, 280, 470, 310);
    CopyBits(icon + gpPortBits, qport + gpPortBits, &src, &wide, srcCopy, 0);
    RgnHandle m = NewRgn();
    OpenRgn();
    Rect mo = rc(496, 258, 576, 338);
    FrameOval(&mo);
    CloseRgn(m);
    CopyBits(icon + gpPortBits, qport + gpPortBits, &src, &mo, srcCopy, m);
    DisposeRgn(m);
}

void qddemo_draw(rect_t r)
{
    draw_window_frame(r, "QuickDraw Demo");
    rect_t c = window_content(r);
    if (!qd_screen_pixmap()) {
        gfx_text(c.x + 20, c.y + 20, "QuickDraw is not available on this screen.", C_BLACK);
        return;
    }
    GrafPtr save;
    GetPort(&save);
    if (!qport)
        qport = NewPortNative(true);
    if (!qport)
        return;
    SetPort(qport);
    /* the port covers the content area: local (0,0) is its top-left */
    PortSize((int16_t)c.w, (int16_t)c.h);
    MovePortTo((int16_t)c.x, (int16_t)c.y);
    Rect pr;
    GetPortRect(&pr);
    RectRgn(rd32(qport + gpVisRgn), &pr);
    ClipRect(&pr);
    PenNormal();
    EraseRect(&pr);

    uint64_t t0 = timer_us();
    shapes();
    modes();
    regions();
    text();
    copybits();
    kprintf("qddemo: drawn in %lu us\n", timer_us() - t0);
    SetPort(save);
}
