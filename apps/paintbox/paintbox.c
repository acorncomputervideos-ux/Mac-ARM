/*
 * Paintbox - a painting program, a native Ninefold program (0.88;
 * original code; docs/PAINTBOX.md). The painting itself is in core.h.
 */
#include "apps/common/app.h"
#include "apps/paintbox/core.h"

enum { M_FILE = 129, M_EDIT, M_PICTURE, M_EFFECTS, M_FONT, M_STYLE, M_VIEW };
enum { F_NEW = 1, F_OPEN, F_SAVE, F_SAVE_AS, F_DESKTOP = 6, F_QUIT = 8 };
enum { E_UNDO = 1, E_REDO, E_CUT = 4, E_COPY, E_PASTE, E_CLEAR, E_ALL = 9, E_LET_GO, E_SEE_THROUGH };
enum { P_CROP = 6, P_SIZES = 8 };
enum { V_IN = 1, V_OUT, V_ONE, V_GRID = 5 };
enum { T_SELECT, T_HAND, T_PENCIL, T_BRUSH, T_SPRAY, T_ERASER, T_SMUDGE, T_FILL, T_LINE, T_DROPPER, T_RECT, T_ROUND, T_OVAL, T_LASSO, T_TEXT, T_STAMP, NTOOLS };
static const char *const tool_name[NTOOLS] = { "Select", "Hand", "Pencil", "Brush", "Spray Can", "Eraser", "Smudge", "Fill", "Line", "Pick Up Colour",
                                               "Box", "Round Box", "Oval", "Freehand Shape", "Text", "Stamp" };
static const char *const tool_help[NTOOLS] = {
    "Drag round a part, then drag it about. Option leaves a copy behind.", "Drag to move the paper under the window.",
    "One pixel at a time.", "Six brushes: round, square, pen nib, soft, chalk, marker.", "Hold it still for more paint.",
    "Rubs out to the second colour.", "Rubs the paint along with your finger.", "Fills an area of one colour. Patterns and fades too.",
    "Shift keeps it level, upright or slanted.", "Click a colour in the picture. Option: the second colour.", "Shift makes a square.",
    "Shift makes a square.", "Shift makes a circle.", "Draw round a shape and it closes itself.",
    "Click, then type. Drag the words to move them; Esc drops them.", "Drag outwards for size, and round to turn it." };
enum { W0 = 960, H0 = 660, PANEL = 92 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define VW (W - PANEL - 14)
#define VH (H - 90)
#define STRIP (VH + 14)
#define PAL_Y (STRIP + 6)
enum { TOOL_Y = 6, KIND_Y = 252, SIZE_Y = 302, MODE_Y = 354, MIRROR_Y = 384, STAMP_Y = 414, ZOOM_Y = 470 };
enum { PAL_X = 96, HUE_X = 384, HUE_W = 180, HUE_H = 42, PAT_X = 576 };

static int tool = T_BRUSH, kind = ROUND, size_i = 3, mode, mirror, stamp, pattern;
static const uint8_t sizes[6] = { 1, 3, 6, 12, 26, 52 };
static uint32_t fore = 0x1c1c24, back = 0xffffff;
static const uint32_t palette[28] = {
    0x000000, 0x4a4a52, 0x8a1c1c, 0xb84a10, 0x9a7a08, 0x3a7a1c, 0x0c6a5a, 0x1c4a9a, 0x3a2a8a, 0x7a1c7a, 0x9a2050, 0x5a3418, 0x8a6038, 0xc89868,
    0xffffff, 0xb8b8c0, 0xf03c3c, 0xff8c1c, 0xffd820, 0x7ad038, 0x30c8b0, 0x40a0f8, 0x7068f0, 0xc850d8, 0xff70a8, 0xe8b088, 0xf8d8b8, 0xfff4c8 };

static uint32_t *lift, *temp;           /* the pixels of a selection on the move; room to work */
static struct canvas scratch;           /* black but while a shape or words are being drawn */
static struct box sel;                  /* the selection; none: x1 == x0 */
static bool lifted, see_through, changed, has_spec, ui_dirty = true, grid = true;
static FSSpec spec;
static int zoom = 1, sx, sy;            /* the view: screen pixels to a pixel, and the first one shown */
static int ants;                        /* how far round the selection's edge has marched */

static struct { char s[400]; int n, x, y; bool on; } words;
static int font = 2, text_size = 36, text_face;

/* ---- the view ---- */
static int view_x(void) { return PANEL + MAX(0, (VW - dw * zoom) / 2); }
static int view_y(void) { return MAX(0, (VH - dh * zoom) / 2); }
static int at_x(int x) { return ((x - view_x()) * 16 + 8) / zoom + sx * 16; }          /* in 16ths of a pixel */
static int at_y(int y) { return ((y - view_y()) * 16 + 8) / zoom + sy * 16; }
static bool in_view(int x, int y) { return x >= PANEL && x < PANEL + VW && y >= 0 && y < VH; }
static void keep_view(void)
{
    sx = MAX(0, MIN(sx, dw - VW / zoom));
    sy = MAX(0, MIN(sy, dh - VH / zoom));
}
static void set_zoom(int z)
{
    int cx = sx + MIN(VW / zoom, dw) / 2, cy = sy + MIN(VH / zoom, dh) / 2;
    if (!box_none(sel))
        cx = (sel.x0 + sel.x1) / 2, cy = (sel.y0 + sel.y1) / 2;
    zoom = z;
    sx = cx - VW / zoom / 2;
    sy = cy - VH / zoom / 2;
    keep_view();
    ui_dirty = app_dirty = true;
}
static const int8_t zooms[] = { 1, 2, 3, 4, 6, 8, 12 };
static void zoom_by(int d)
{
    int i = 0;
    while (zooms[i] != zoom)
        i++;
    set_zoom(zooms[MAX(0, MIN(i + d, (int)ARRAY_SIZE(zooms) - 1))]);
}

static uint32_t seen(int x, int y)      /* with what is being moved on top */
{
    if (lifted && x >= sel.x0 && x < sel.x1 && y >= sel.y0 && y < sel.y1) {
        uint32_t c = lift[(y - sel.y0) * (sel.x1 - sel.x0) + x - sel.x0];
        if (!see_through || c != back)
            return c;
    }
    return doc[y * dw + x];
}

static void scroll_bar(int x, int y, int w, int h, int at, int shown, int all)
{
    cv_rect(x, y, w, h, 0xc4c4cc);
    cv_rect(x, y, w > h ? w : 1, w > h ? 1 : h, 0x8a8a94);
    if (shown >= all)
        return;
    int len = MAX(w, h), t = MAX(24, len * shown / all), o = (len - t) * at / (all - shown);
    if (w > h)
        cv_box(x + o, y + 2, t, h - 3, 5, 0x8c80d8, 0x6458b8);
    else
        cv_box(x + 2, y + o, w - 3, t, 5, 0x8c80d8, 0x6458b8);
}

static void ant(int x, int y, int i)
{
    if (x >= PANEL && x < PANEL + VW && y >= 0 && y < VH)
        cv_set(x, y, (i + ants) & 4 ? 0xffffff : 0);
}

static void draw_view(void)
{
    int vx = view_x(), vy = view_y(), w = MIN(VW, (dw - sx) * zoom), h = MIN(VH, (dh - sy) * zoom);
    uint32_t desk = __builtin_bswap32(0x74747e), shade = __builtin_bswap32(0x54545e);
    static uint32_t row[APP_WIDE];
    for (int y = 0; y < VH; y++) {
        uint32_t *o = cv_px + y * W + PANEL;
        int py = y - vy;
        bool in = py >= 0 && py < h, sh = py >= 4 && py < h + 4;
        if (in && (py % zoom == 0 || !y || y == vy)) {
            int dy = sy + py / zoom;
            bool fl = lifted && dy >= sel.y0 && dy < sel.y1;
            for (int x = 0, px = 0; px < w; x++) {
                uint32_t c = __builtin_bswap32(fl ? seen(sx + x, dy) : doc[dy * dw + sx + x]);
                for (int k = 0; k < zoom && px < w; k++)
                    row[px++] = c;
            }
        }
        int left = vx - PANEL;
        for (int x = 0; x < left; x++)
            o[x] = desk;
        if (in)
            memcpy(o + left, row, (size_t)w * 4);
        for (int x = left + (in ? w : 0); x < VW; x++)
            o[x] = sh && x >= left + 4 && x < left + w + 4 ? shade : desk;
        if (in && grid && zoom >= 8) {
            bool line = (py + 1) % zoom == 0;
            for (int x = line ? 0 : zoom - 1; x < w; x += line ? 1 : zoom)
                o[left + x] = __builtin_bswap32(mix(__builtin_bswap32(o[left + x]), 0x808088, 70));
        }
    }
    struct box s = sel;
    if (words.on)
        s = (struct box){ touched.x0 - 3, touched.y0 - 3, touched.x1 + 3, touched.y1 + 3 };
    if (s.x1 > s.x0) {
        int x0 = vx + (s.x0 - sx) * zoom, y0 = vy + (s.y0 - sy) * zoom, x1 = vx + (s.x1 - sx) * zoom - 1, y1 = vy + (s.y1 - sy) * zoom - 1;
        for (int x = MAX(x0, PANEL); x <= MIN(x1, PANEL + VW); x++)
            ant(x, y0, x), ant(x, y1, -x);
        for (int y = MAX(y0, 0); y <= MIN(y1, VH); y++)
            ant(x0, y, -y), ant(x1, y, y);
    }
    scroll_bar(PANEL + VW, 0, 14, VH, sy, VH / zoom, dh);
    scroll_bar(PANEL, VH, VW, 14, sx, VW / zoom, dw);
    cv_rect(PANEL + VW, VH, 14, 14, 0xc4c4cc);
}

/* ---- the tools round it ---- */
static void cell(int x, int y, int w, int h, bool on)
{
    cv_rect(x, y, w, h, on ? 0x3a3090 : 0x9a9aa4);
    cv_rect(x + 1, y + 1, w - 2, h - 2, on ? 0xb8b0f0 : 0xe2e2e8);
    if (!on)
        cv_rect(x + 1, y + 1, w - 2, 1, 0xffffff), cv_rect(x + 1, y + 1, 1, h - 2, 0xffffff);
}

static void turned(int cx, int cy, int a)       /* the path, turned about a point */
{
    int s = cv_sin(a), c = cv_cos(a);
    for (int i = 0; i < cv_from; i++) {
        int x = cv_x[i] - cx, y = cv_y[i] - cy;
        cv_x[i] = cx + (x * c - y * s) / 4096;
        cv_y[i] = cy + (x * s + y * c) / 4096;
    }
}

static void stamp_path(int k, int cx, int cy, int r, int a)     /* 16ths; a: of 256 */
{
#define X(v) (cx + r * (v) / 100)
#define Y(v) (cy + r * (v) / 100)
    cv_begin();
    switch (k) {
    case 0:                             /* a star */
        for (int i = 0; i < 10; i++) {
            int q = i % 2 ? r * 42 / 100 : r, t = i * 256 / 10 - 64;
            cv_pt(cx + q * cv_cos(t) / 4096, cy + q * cv_sin(t) / 4096);
        }
        cv_close();
        break;
    case 1:                             /* a heart */
        cv_pt(X(0), Y(90));
        cv_curve(X(-60), Y(40), X(-100), Y(10), X(-96), Y(-32));
        cv_curve(X(-92), Y(-86), X(-22), Y(-96), X(0), Y(-42));
        cv_curve(X(22), Y(-96), X(92), Y(-86), X(96), Y(-32));
        cv_curve(X(100), Y(10), X(60), Y(40), X(0), Y(90));
        cv_close();
        break;
    case 2:                             /* a flower */
        for (int i = 0; i < 6; i++) {
            int t = i * 256 / 6;
            cv_ellipse(cx + r * 62 / 100 * cv_cos(t) / 4096, cy + r * 62 / 100 * cv_sin(t) / 4096, r * 36 / 100, r * 36 / 100);
        }
        cv_ellipse(cx, cy, r * 45 / 100, r * 45 / 100);
        cv_arc(cx, cy, r / 4, r / 4, 0, 252);
        cv_hole();
        break;
    case 3:                             /* a leaf */
        cv_pt(X(0), Y(-98));
        cv_curve(X(70), Y(-50), X(70), Y(30), X(6), Y(62));
        cv_pt(X(6), Y(98));
        cv_pt(X(-6), Y(98));
        cv_pt(X(-6), Y(62));
        cv_curve(X(-70), Y(30), X(-70), Y(-50), X(0), Y(-98));
        cv_close();
        break;
    case 4:                             /* the moon */
        cv_arc(cx, cy, r * 95 / 100, r * 95 / 100, 32, 224);
        cv_curve(X(0), Y(-55), X(0), Y(55), X(67), Y(67));
        cv_close();
        break;
    case 5: {                           /* lightning */
        static const int8_t p[7][2] = { { 25, -98 }, { -55, 10 }, { -5, 10 }, { -30, 98 }, { 58, -22 }, { 8, -22 }, { 45, -98 } };
        for (int i = 0; i < 7; i++)
            cv_pt(X(p[i][0]), Y(p[i][1]));
        cv_close();
        break;
    }
    case 6: {                           /* an arrow */
        static const int8_t p[7][2] = { { 0, -96 }, { 72, -20 }, { 28, -20 }, { 28, 92 }, { -28, 92 }, { -28, -20 }, { -72, -20 } };
        for (int i = 0; i < 7; i++)
            cv_pt(X(p[i][0]), Y(p[i][1]));
        cv_close();
        break;
    }
    default:                            /* a smile */
        cv_ellipse(cx, cy, r * 95 / 100, r * 95 / 100);
        for (int i = -1; i <= 1; i += 2) {
            cv_arc(X(i * 34), Y(-28), r * 11 / 100, r * 16 / 100, 0, 252);
            cv_hole();
        }
        cv_arc(cx, Y(8), r * 56 / 100, r * 56 / 100, 6, 122);
        cv_curve(X(-30), Y(50), X(30), Y(50), X(55), Y(16));
        cv_hole();
    }
#undef X
#undef Y
    turned(cx, cy, a);
}

static void draw_icon(int t, int x, int y)      /* 24 x 24 */
{
#define P(a, b) cv_pt((x + (a)) * 16, (y + (b)) * 16)
#define LINE(a, b, c, d, w, k) cv_stroke(x + (a), y + (b), x + (c), y + (d), w, k)
    const uint32_t ink = 0x24242c, wood = 0xe8b458, blue = 0x3a62c8;
    switch (t) {
    case T_SELECT:
        for (int i = 0; i < 20; i++)
            if (i % 5 < 3)
                cv_set(x + 2 + i, y + 4, ink), cv_set(x + 2 + i, y + 19, ink), i < 16 ? (cv_set(x + 2, y + 4 + i, ink), cv_set(x + 21, y + 4 + i, ink)) : (void)0;
        break;
    case T_HAND:
        for (int i = 0; i < 4; i++)
            LINE(7 + i * 4, i == 0 || i == 3 ? 7 : 5, 7 + i * 4, 14, 62, ink);
        LINE(3, 12, 8, 18, 62, ink);
        cv_box(x + 5, y + 12, 16, 10, 4, ink, ink);
        for (int i = 0; i < 4; i++)
            LINE(7 + i * 4, i == 0 || i == 3 ? 7 : 5, 7 + i * 4, 15, 36, 0xffe4c4);
        LINE(3, 12, 8, 18, 36, 0xffe4c4);
        cv_box(x + 6, y + 12, 14, 9, 3, 0xffe4c4, 0xf4c898);
        break;
    case T_PENCIL:
        LINE(8, 16, 18, 5, 80, ink);
        LINE(8, 16, 18, 5, 50, 0xffcc30);
        LINE(17, 6, 19, 4, 56, 0xe86878);
        cv_begin(), P(3, 21), P(5, 14), P(10, 19), cv_close(), cv_fill(wood, wood);
        cv_begin(), P(3, 21), P(4, 18), P(6, 20), cv_close(), cv_fill(ink, ink);
        break;
    case T_BRUSH:
        LINE(12, 11, 20, 3, 60, 0x8a4a20);
        LINE(10, 13, 13, 10, 84, 0xb8bcc8);
        cv_begin(), P(2, 22), cv_curve((x + 4) * 16, (y + 20) * 16, (x + 3) * 16, (y + 13) * 16, (x + 8) * 16, (y + 12) * 16), P(12, 16),
        cv_curve((x + 11) * 16, (y + 21) * 16, (x + 6) * 16, (y + 22) * 16, (x + 2) * 16, (y + 22) * 16), cv_close(), cv_fill(fore, fore);
        break;
    case T_SPRAY:
        cv_box(x + 10, y + 9, 11, 14, 2, ink, ink);
        cv_box(x + 11, y + 10, 9, 12, 1, 0xf05858, 0xb02838);
        cv_box(x + 13, y + 4, 5, 5, 1, ink, 0x7a7a86);
        for (int i = 0; i < 12; i++)
            cv_rect(x + 9 - i % 4 * 2, y + 5 + (i * 5 + i / 4) % 7 - 2, 1, 1, ink);
        break;
    case T_ERASER:
        cv_begin(), P(3, 16), P(13, 4), P(21, 10), P(11, 22), cv_close(), cv_fill(ink, ink);
        cv_begin(), P(5, 16), P(9, 11), P(15, 15), P(11, 20), cv_close(), cv_fill(0xffffff, 0xe8e8ee);
        cv_begin(), P(10, 10), P(13, 6), P(19, 10), P(16, 14), cv_close(), cv_fill(0xff98b0, 0xe86888);
        break;
    case T_SMUDGE:
        LINE(17, 4, 10, 13, 110, ink);
        LINE(17, 4, 10, 13, 80, 0xffd8b0);
        cv_begin(), cv_ellipse((x + 8) * 16, (y + 18) * 16, 90, 44), cv_fill_at(blue, blue, 200, 0, 0);
        LINE(8, 19, 2, 21, 40, blue);
        break;
    case T_FILL:
        cv_begin(), P(4, 13), P(12, 4), P(20, 12), P(11, 21), cv_close(), cv_fill(ink, ink);
        cv_begin(), P(6, 13), P(12, 6), P(18, 12), P(11, 19), cv_close(), cv_fill(0xf0f0f6, 0xa8acb8);
        LINE(12, 3, 12, 11, 20, ink);
        cv_begin(), P(4, 13), cv_curve((x + 0) * 16, (y + 15) * 16, (x + 1) * 16, (y + 22) * 16, (x + 3) * 16, (y + 22) * 16),
        cv_curve((x + 5) * 16, (y + 21) * 16, (x + 5) * 16, (y + 16) * 16, (x + 8) * 16, (y + 13) * 16), cv_close(), cv_fill(fore, fore);
        break;
    case T_LINE: LINE(4, 19, 19, 4, 32, ink); break;
    case T_DROPPER:
        LINE(5, 19, 14, 9, 64, ink);
        LINE(6, 18, 14, 9, 34, 0xe8f4ff);
        LINE(6, 18, 9, 15, 34, fore);
        LINE(12, 7, 17, 12, 56, ink);
        LINE(16, 7, 19, 4, 96, ink);
        break;
    case T_RECT: cv_rect(x + 3, y + 5, 18, 14, ink), cv_rect(x + 5, y + 7, 14, 10, 0xffffff); break;
    case T_ROUND: cv_box(x + 3, y + 5, 18, 14, 5, ink, ink), cv_box(x + 5, y + 7, 14, 10, 3, 0xffffff, 0xffffff); break;
    case T_OVAL:
        cv_begin(), cv_ellipse((x + 12) * 16, (y + 12) * 16, 150, 116), cv_arc((x + 12) * 16, (y + 12) * 16, 120, 86, 0, 252), cv_hole(), cv_fill(ink, ink);
        break;
    case T_LASSO:
        cv_begin(), P(4, 16), cv_curve((x - 2) * 16, (y + 2) * 16, (x + 12) * 16, (y + 2) * 16, (x + 12) * 16, (y + 8) * 16),
        cv_curve((x + 14) * 16, (y + 3) * 16, (x + 24) * 16, (y + 5) * 16, (x + 20) * 16, (y + 14) * 16),
        cv_curve((x + 17) * 16, (y + 23) * 16, (x + 9) * 16, (y + 14) * 16, (x + 4) * 16, (y + 16) * 16), cv_close();
        cv_fill(ink, ink);
        cv_begin(), P(6, 14), cv_curve((x + 2) * 16, (y + 5) * 16, (x + 11) * 16, (y + 5) * 16, (x + 11) * 16, (y + 11) * 16),
        cv_curve((x + 15) * 16, (y + 6) * 16, (x + 21) * 16, (y + 7) * 16, (x + 18) * 16, (y + 13) * 16),
        cv_curve((x + 16) * 16, (y + 19) * 16, (x + 11) * 16, (y + 12) * 16, (x + 6) * 16, (y + 14) * 16), cv_close();
        cv_fill(0xffffff, 0xffffff);
        break;
    case T_TEXT:
        cv_font(2, 24, bold);
        cv_centre(x + 12, y + 20, "A", ink);
        break;
    case T_STAMP:
        stamp_path(stamp, (x + 12) * 16, (y + 12) * 16, 160, 0);
        cv_fill(fore, fore);
        break;
    }
#undef P
#undef LINE
}

static void draw_ui(void)
{
    cv_rect(0, 0, PANEL, H, 0xd0d0d8);
    cv_rect(PANEL - 1, 0, 1, STRIP, 0x8a8a94);
    cv_rect(0, STRIP, W, H - STRIP, 0xd0d0d8);
    cv_rect(PANEL - 1, STRIP, W, 1, 0xf4f4f8);
    for (int i = 0; i < NTOOLS; i++) {
        int x = 6 + i % 2 * 40, y = TOOL_Y + i / 2 * 30;
        cell(x, y, 39, 29, i == tool);
        draw_icon(i, x + 8, y + 2);
    }
    for (int i = 0; i < NBRUSHES; i++) {        /* a dab of each, through the same code that paints */
        int x = 6 + i % 3 * 27, y = KIND_Y + i / 3 * 23;
        cell(x, y, 26, 22, i == kind);
        int cx = x + 13, cy = y + 11;
        switch (i) {
        case ROUND: cv_disc(cx, cy, 6, 0x24242c, 0x24242c); break;
        case SQUARE: cv_rect(cx - 5, cy - 5, 11, 11, 0x24242c); break;
        case NIB: cv_stroke(cx - 5, cy + 5, cx + 5, cy - 5, 44, 0x24242c); break;
        case SOFT:
            for (int r = 8; r > 0; r--) {
                cv_begin();
                cv_ellipse(cx * 16, cy * 16, r * 16, r * 16);
                cv_fill_at(0x24242c, 0x24242c, 44, 0, 0);
            }
            break;
        case CHALK:
            for (int k = 0; k < 140; k++) {
                int px = k % 14 - 7, py = k / 14 - 5;
                if (px * px + py * py < 40 && noise_at(px + 40, py + 9) > 90)
                    cv_set(cx + px, cy + py, 0x24242c);
            }
            break;
        case MARKER:
            for (int k = 0; k < 2; k++) {
                cv_begin();
                cv_line((cx - 7) * 16, (cy + (k ? 5 : -3)) * 16, (cx + 7) * 16, (cy + (k ? -4 : 3)) * 16, 90);
                cv_fill_at(0x24242c, 0x24242c, 100, 0, 0);
            }
            break;
        }
    }
    for (int i = 0; i < 6; i++) {
        int x = 6 + i % 3 * 27, y = SIZE_Y + i / 3 * 23;
        cell(x, y, 26, 22, i == size_i);
        static const int16_t d[6] = { 16, 40, 72, 112, 176, 256 };
        cv_begin();
        cv_ellipse(x * 16 + 208, y * 16 + 176, d[i] / 2 + 4, d[i] / 2 + 4);
        cv_fill(0x24242c, 0x24242c);
    }
    for (int i = 0; i < 3; i++) {
        int x = 6 + i * 27;
        cell(x, MODE_Y, 26, 22, i == mode);
        cv_rect(x + 5, MODE_Y + 5, 16, 12, 0x24242c);
        if (i != 1)
            cv_rect(x + 7, MODE_Y + 7, 12, 8, i ? 0x9a90e0 : 0xffffff);
    }
    for (int i = 0; i < 4; i++) {
        int x = 6 + i * 20, y = MIRROR_Y;
        cell(x, y, 19, 22, i == mirror);
        if (i)
            cv_rect(x + 9, y + 3, 1, 16, 0x5a50b8);
        if (i > 1)
            cv_rect(x + 2, y + 10, 15, 1, 0x5a50b8);
        if (i > 2)
            cv_stroke(x + 3, y + 4, x + 15, y + 16, 14, 0x5a50b8), cv_stroke(x + 15, y + 4, x + 3, y + 16, 14, 0x5a50b8);
        for (int q = 0; q < 4; q++)
            if (q == 0 || (q == 1 && i) || i > 1)
                cv_rect(x + 5 + (q & 1) * 7, y + 6 + (q >> 1) * 7, 3, 3, 0x24242c);
    }
    for (int i = 0; i < 8; i++) {
        int x = 6 + i % 4 * 20, y = STAMP_Y + i / 4 * 23;
        cell(x, y, 19, 22, i == stamp);
        stamp_path(i, x * 16 + 152, y * 16 + 176, 120, 0);
        cv_fill(0x24242c, 0x24242c);
    }
    char t[80];
    cell(6, ZOOM_Y, 22, 22, false);
    cell(64, ZOOM_Y, 22, 22, false);
    cv_rect(12, ZOOM_Y + 10, 10, 2, 0x24242c);
    cv_rect(70, ZOOM_Y + 10, 10, 2, 0x24242c);
    cv_rect(74, ZOOM_Y + 6, 2, 10, 0x24242c);
    cv_font(kFontSans, 12, bold);
    ksnprintf(t, sizeof t, "%d%%", zoom * 100);
    cv_centre(46, ZOOM_Y + 15, t, 0x24242c);
    cv_font(kFontSans, 12, 0);
    ksnprintf(t, sizeof t, "%d x %d", dw, dh);
    cv_centre(46, ZOOM_Y + 42, t, 0x5a5a64);
    /* the two colours */
    cv_rect(36, STRIP + 26, 30, 26, 0x24242c);
    cv_rect(37, STRIP + 27, 28, 24, 0xffffff);
    cv_rect(38, STRIP + 28, 26, 22, back);
    cv_rect(18, STRIP + 10, 30, 26, 0x24242c);
    cv_rect(19, STRIP + 11, 28, 24, 0xffffff);
    cv_rect(20, STRIP + 12, 26, 22, fore);
    cv_text(68, STRIP + 24, "<>", 0x24242c);
    for (int i = 0; i < 28; i++) {
        int x = PAL_X + i % 14 * 20, y = PAL_Y + i / 14 * 21;
        cv_rect(x, y, 20, 21, 0x24242c);
        cv_rect(x + 1, y + 1, 18, 19, palette[i]);
        if (palette[i] == fore)
            cv_disc(x + 10, y + 10, 4, 0xffffff, 0xffffff), cv_disc(x + 10, y + 10, 3, 0, 0);
    }
    cv_rect(HUE_X - 1, PAL_Y - 1, HUE_W + 2, HUE_H + 2, 0x24242c);
    for (int y = 0; y < HUE_H; y++)
        for (int x = 0; x < HUE_W; x++) {
            uint32_t c = x >= HUE_W - 12 ? 0x808080 : hue(x * 1536 / (HUE_W - 12));
            c = y < HUE_H / 2 ? mix(0xffffff, c, y * 512 / HUE_H) : mix(c, 0, (y - HUE_H / 2) * 500 / HUE_H);
            cv_set(HUE_X + x, PAL_Y + y, c);
        }
    for (int i = 0; i < NPATTERNS; i++) {
        int x = PAT_X + i % 12 * 31, y = PAL_Y + i / 12 * 21;
        cv_rect(x, y, 31, 21, i == pattern ? 0x3a3090 : 0x24242c);
        struct box in = { x + 1, y + 1, x + 30, y + 20 };
        int e = i == pattern ? 3 : 1;
        cv_rect(x + 1, y + 1, 29, 19, i == pattern ? 0xffffff : 0);
        for (int py = y + e; py < y + 21 - e; py++)
            for (int px = x + e; px < x + 31 - e; px++)
                cv_set(px, py, ink_at(px, py, i, fore, back, in));
    }
    cv_font(kFontSans, 12, bold);
    cv_text(PAL_X, H - 12, tool_name[tool], 0x24242c);
    int x = PAL_X + cv_width(tool_name[tool]) + 10;
    cv_font(kFontSans, 12, 0);
    cv_text(x, H - 12, tool_help[tool], 0x4a4a54);
}

static void draw(void)
{
    if (ui_dirty)
        draw_ui();
    ui_dirty = false;
    draw_view();
}

/* ---- pieces of work that are shapes ---- */
static void gather(void)                /* the path into the mask */
{
    struct box b = { 1 << 20, 1 << 20, 0, 0 };
    for (int i = 0; i < cv_from; i++)
        b = (struct box){ MIN(b.x0, (cv_x[i] >> 4) - 1), MIN(b.y0, (cv_y[i] >> 4) - 1), MAX(b.x1, (cv_x[i] >> 4) + 2), MAX(b.y1, (cv_y[i] >> 4) + 2) };
    cv_use(&scratch);
    cv_fill(0xffffff, 0xffffff);
    b = (struct box){ MAX(b.x0, 0), MAX(b.y0, 0), MIN(b.x1, MAXW), MIN(b.y1, MAXH) };
    for (int y = b.y0; y < b.y1; y++)
        for (int x = b.x0; x < b.x1; x++) {
            uint32_t *p = &cv_px[y * MAXW + x];
            if (*p && x < dw && y < dh)
                mask[y * dw + x] = (uint8_t)MAX(mask[y * dw + x], *p >> 24);
            *p = 0;
        }
    cv_use(&app_canvas);
    touch(b);
}

static struct { int x0, y0, x1, y1; } shape;    /* 16ths, as dragged */
static int trail[1200][2], ntrail;
static int stroke_size(void) { return sizes[size_i]; }

static void shape_path(int grow)                /* bigger all round by so much, or smaller */
{
    int x0 = MIN(shape.x0, shape.x1) - grow, y0 = MIN(shape.y0, shape.y1) - grow, x1 = MAX(shape.x0, shape.x1) + grow, y1 = MAX(shape.y0, shape.y1) + grow;
    if (tool == T_OVAL) {
        cv_arc((x0 + x1) / 2, (y0 + y1) / 2, MAX(0, (x1 - x0) / 2), MAX(0, (y1 - y0) / 2), 0, 252);
    } else if (tool == T_ROUND) {
        int w = x1 - x0, h = y1 - y0, r = MAX(0, MIN(MIN(w, h) / 2, 12 * 16 + grow));
        cv_arc(x1 - r, y0 + r, r, r, -64, 0);
        cv_arc(x1 - r, y1 - r, r, r, 0, 64);
        cv_arc(x0 + r, y1 - r, r, r, 64, 128);
        cv_arc(x0 + r, y0 + r, r, r, 128, 192);
    } else {
        cv_pt(x0, y0);
        cv_pt(x1, y0);
        cv_pt(x1, y1);
        cv_pt(x0, y1);
    }
}

static void show_shape(void)
{
    work_again();
    int half = stroke_size() * 8;
    bool over = false;
    if (tool == T_LINE) {
        sweep(kind, stroke_size(), shape.x0, shape.y0, shape.x1, shape.y1);
        work_show(touched, brush_alpha(kind), pattern, fore, back, touched, false);
        return;
    }
    if (tool == T_STAMP) {
        int dx = shape.x1 - shape.x0, dy = shape.y1 - shape.y0, r = cv_sqrt((int64_t)dx * dx + (int64_t)dy * dy), a = 0;
        if (r < 64)
            r = MAX(8, stroke_size()) * 16;
        else {                          /* it stands up when dragged straight up or down */
            int most = -(1 << 30);
            for (int i = 0; i < 256; i++) {
                int d = (int)(((int64_t)dx * cv_sin(i) - (int64_t)dy * cv_cos(i)) >> 8);
                if (d > most)
                    most = d, a = i;
            }
            if (ABS(a - 128) < 6 || a < 6 || a > 250)
                a = 0;
        }
        stamp_path(stamp, shape.x0, shape.y0, r, a);
        gather();
        work_show(touched, 256, pattern, fore, back, touched, false);
        return;
    }
    if (tool == T_LASSO) {
        if (mode) {
            cv_begin();
            for (int i = 0; i < ntrail; i++)
                cv_pt(trail[i][0], trail[i][1]);
            cv_close();
            gather();
            work_show(touched, 256, pattern, mode == 2 ? back : fore, mode == 2 ? fore : back, touched, false);
            over = true;
        }
        if (mode != 1) {
            struct box b = touched;
            clear_mask(b);
            for (int i = 0; i < ntrail; i++)
                sweep(ROUND, stroke_size(), trail[i][0], trail[i][1], trail[(i + 1) % ntrail][0], trail[(i + 1) % ntrail][1]);
            work_show(touched, 256, mode ? SOLID : pattern, fore, back, touched, over);
        }
        return;
    }
    if (mode) {                         /* filled */
        cv_begin();
        shape_path(0);
        cv_close();
        gather();
        work_show(touched, 256, pattern, mode == 2 ? back : fore, mode == 2 ? fore : back, touched, false);
        clear_mask(touched);
        over = true;
    }
    if (mode != 1) {
        cv_begin();
        shape_path(half);
        cv_close();
        if (ABS(shape.x1 - shape.x0) > half * 2 && ABS(shape.y1 - shape.y0) > half * 2) {
            shape_path(-half);
            cv_hole();
        }
        gather();
        work_show(touched, 256, mode ? SOLID : pattern, fore, back, touched, over);
    }
}

/* ---- words ---- */
static void show_words(void)
{
    work_again();
    cv_use(&scratch);
    cv_font(font, text_size, text_face);
    FontInfo fi;
    GetFontInfo(&fi);
    int line = fi.ascent + fi.descent + fi.leading, y = words.y + fi.ascent, wide = 4;
    char t[400];
    for (int i = 0, k = 0; i <= words.n; i++) {
        if (i < words.n && words.s[i] != '\r') {
            t[k++] = words.s[i];
            continue;
        }
        t[k] = 0;
        cv_text(words.x, y, t, 0xffffff);
        wide = MAX(wide, cv_width(t));
        if (i == words.n)               /* where the next letter goes */
            cv_rect(words.x + cv_width(t) + 1, y - fi.ascent, 0, line, 0xffffff);
        y += line;
        k = 0;
    }
    struct box b = { words.x - 8, words.y - 4, words.x + wide + 12, y - fi.ascent + 4 };
    struct box c = { MAX(0, b.x0), MAX(0, b.y0), MIN(MAXW, b.x1), MIN(MAXH, b.y1) };
    for (int j = c.y0; j < c.y1; j++)
        for (int i = c.x0; i < c.x1; i++) {
            uint32_t *p = &cv_px[j * MAXW + i], v = __builtin_bswap32(*p) & 255;
            if (v && i < dw && j < dh)
                mask[j * dw + i] = (uint8_t)v;
            *p = 0;
        }
    cv_use(&app_canvas);
    touch(b);
    work_show(touched, 256, pattern, fore, back, touched, false);
    app_dirty = true;
}
static void end_words(bool keep)
{
    if (!words.on)
        return;
    words.on = false;
    if (!keep || !words.n)
        work_again();
    else
        changed = true;
    work_end("Text");
    app_dirty = true;
}

/* ---- the selection ---- */
static void lift_it(bool leave)         /* off the paper, to be moved */
{
    if (lifted || box_none(sel))
        return;
    work_begin();
    int w = sel.x1 - sel.x0;
    for (int y = sel.y0; y < sel.y1; y++)
        for (int x = sel.x0; x < sel.x1; x++) {
            lift[(y - sel.y0) * w + x - sel.x0] = doc[y * dw + x];
            if (!leave)
                doc[y * dw + x] = back;
        }
    touch(sel);
    lifted = true;
}
static void put_down(void)
{
    if (lifted) {
        struct box b = box_in(sel);
        int w = sel.x1 - sel.x0;
        for (int y = b.y0; y < b.y1; y++)
            for (int x = b.x0; x < b.x1; x++) {
                uint32_t c = lift[(y - sel.y0) * w + x - sel.x0];
                if (!see_through || c != back)
                    doc[y * dw + x] = c;
            }
        touch(b);
        lifted = false;
        work_end("Move");
        changed = true;
        sel = b;
    }
    app_dirty = true;
}
static void let_go(void)                /* before any other work */
{
    end_words(true);
    put_down();
    sel = (struct box){ 0, 0, 0, 0 };
}

static bool copy(void)
{
    struct box b = box_none(sel) ? all_of_it() : sel;
    int w = b.x1 - b.x0, h = b.y1 - b.y0;
    if (words.on)
        return false;
    cv_use(&scratch);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int dx = b.x0 + x, dy = b.y0 + y;
            uint32_t c = lifted ? lift[y * w + x] : doc[dy * dw + dx];
            cv_px[y * MAXW + x] = __builtin_bswap32(c);
        }
    Rect r = { 0, 0, (int16_t)h, (int16_t)w };
    SetPort(scratch.gw);
    PicHandle p = OpenPicture(&r);
    if (p) {
        ClipRect(&r);
        cv_show(&scratch, &r, &r);
        ClosePicture();
        Rect all = { 0, 0, MAXH, MAXW };
        ClipRect(&all);
    }
    memset(cv_px, 0, MAXPX * 4);
    cv_use(&app_canvas);
    SetPort(app_win);
    int32_t n = p ? GetHandleSize(p) : 0;
    bool ok = false;
    if (n > 100) {
        ZeroScrap();
        ok = PutScrap(n, FOUR_CC('P', 'I', 'C', 'T'), rd32(p)) == noErr;
    }
    if (p)
        KillPicture(p);
    if (!ok)
        SysBeep(1);
    return ok;
}

static void select_new(int w, int h)    /* what is in lift, in the middle of the view */
{
    int cx = sx + MIN(VW / zoom, dw) / 2, cy = sy + MIN(VH / zoom, dh) / 2;
    int x = MAX(0, MIN(cx - w / 2, dw - w)), y = MAX(0, MIN(cy - h / 2, dh - h));
    work_begin();
    sel = (struct box){ x, y, x + w, y + h };
    lifted = true;
    tool = T_SELECT;
    ui_dirty = app_dirty = true;
}

static void paste(void)
{
    Handle h = NewHandle(0);
    uint32_t off;
    if (!h || GetScrap(h, FOUR_CC('P', 'I', 'C', 'T'), &off) < 10) {
        if (h)
            DisposeHandle(h);
        SysBeep(1);
        return;
    }
    let_go();
    const uint8_t *b = Gn(rd32(h), 10);
    int hh = (int16_t)(b[6] << 8 | b[7]) - (int16_t)(b[2] << 8 | b[3]), w = (int16_t)(b[8] << 8 | b[9]) - (int16_t)(b[4] << 8 | b[5]);
    if (w > 0 && hh > 0) {
        if (w > MAXW)
            hh = MAX(1, hh * MAXW / w), w = MAXW;
        if (hh > MAXH)
            w = MAX(1, w * MAXH / hh), hh = MAXH;
        cv_use(&scratch);
        cv_rect(0, 0, w, hh, 0xffffff);
        Rect r = { 0, 0, (int16_t)hh, (int16_t)w };
        SetPort(scratch.gw);
        RGBColor black = { 0, 0, 0 };
        RGBForeColor(&black);
        DrawPicture(h, &r);
        for (int y = 0; y < hh; y++)
            for (int x = 0; x < w; x++)
                lift[y * w + x] = cv_get(x, y);
        memset(cv_px, 0, MAXPX * 4);
        cv_use(&app_canvas);
        SetPort(app_win);
        select_new(w, hh);
    }
    DisposeHandle(h);
}

static void clear_sel(void)
{
    if (box_none(sel))
        return;
    if (lifted) {
        lifted = false;                 /* the hole stays */
        work_end("Clear");
    } else {
        work_begin();
        for (int y = sel.y0; y < sel.y1; y++)
            for (int x = sel.x0; x < sel.x1; x++)
                doc[y * dw + x] = back;
        touch(sel);
        work_end("Clear");
    }
    sel = (struct box){ 0, 0, 0, 0 };
    changed = app_dirty = true;
}

/* ---- files ---- */
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t t[64];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Paintbox"));
}

static bool save(bool ask)
{
    let_go();
    int n = spec.name[0];
    if (has_spec && !ask && (n < 5 || memcmp(spec.name + n - 3, "png", 3)))
        ask = true;                     /* it was some other kind of picture */
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        if (has_spec) {
            char t[64];
            int k = 0;
            while (k < n && k < 26 && spec.name[k + 1] != '.')
                t[k] = (char)spec.name[k + 1], k++;
            t[k] = 0;
            char u[72];
            ksnprintf(u, sizeof u, "%s.png", t);
            nf_pstr(name, u);
        } else {
            nf_pstr(name, "My Painting.png");
        }
        StandardPutFile(nf_pstr(q, "Save this painting as:"), name, &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    for (int i = 0; i < dw * dh; i++)
        temp[i] = __builtin_bswap32(doc[i]);
    NFSetBusy(true);
    OSErr e = NFSavePicture(&spec, app->creator, temp, dw, dw, dh);
    NFSetBusy(false);
    if (e) {
        say(e == dskFulErr ? "The disk is full: the painting was not saved." : e == memFullErr ? "There is not enough memory to save the painting."
                                                                             : "The painting could not be saved there.");
        return false;
    }
    changed = false;
    set_title();
    return true;
}

static bool may_leave(void)             /* save first? */
{
    let_go();
    if (!changed)
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3:
        changed = false;
        return true;
    default:
        return false;
    }
}

static void blank(int w, int h)
{
    dw = w;
    dh = h;
    for (int i = 0; i < w * h; i++)
        doc[i] = 0xffffff;
    nsteps = done = 0;
    sel = (struct box){ 0, 0, 0, 0 };
    changed = has_spec = lifted = false;
    zoom = 1;
    sx = sy = 0;
    ui_dirty = app_dirty = true;
    set_title();
}

static void open_picture(const FSSpec *s)
{
    NFPictureInfo in;
    if (!may_leave())
        return;
    int32_t ref = NFOpenPicture(s, &in);
    if (ref <= 0) {
        say("That is not a picture Paintbox can open.");
        return;
    }
    int w = in.width, h = in.height;
    if (w > MAXW)
        h = MAX(1, (int)((int64_t)h * MAXW / w)), w = MAXW;
    if (h > MAXH)
        w = MAX(1, (int)((int64_t)w * MAXH / h)), h = MAXH;
    OSErr e = NFCopyPicture(ref, 0, 0, 0, 0, in.width, in.height, temp, w, w, h);
    NFClosePicture(ref);
    if (e) {
        say("That picture could not be read.");
        return;
    }
    blank(w, h);
    for (int i = 0; i < w * h; i++)
        doc[i] = __builtin_bswap32(temp[i]) & 0xffffff;
    spec = *s;
    has_spec = true;
    if (w != in.width) {
        has_spec = false;               /* so that Save does not put the small one over it */
        say("That picture is bigger than Paintbox's paper, so it was made smaller to fit.");
    }
    set_title();
}

/* ---- whole changes ---- */
static void do_effect(int fx)
{
    end_words(true);
    static const char *const names[13] = { "", "Invert", "Lighter", "Darker", "Contrast", "Greys", "Old Photograph", "Fewer Colours", "", "Blur", "Sharpen",
                                           "Mosaic", "Emboss" };
    if (lifted) {
        effect(fx, lift, sel.x1 - sel.x0, sel.y1 - sel.y0, sel.x1 - sel.x0, temp);
    } else {
        struct box b = box_none(sel) ? all_of_it() : sel;
        work_begin();
        effect(fx, doc + b.y0 * dw + b.x0, b.x1 - b.x0, b.y1 - b.y0, dw, temp);
        touch(b);
        work_end(names[fx]);
    }
    changed = app_dirty = true;
}

static void do_turn(int how)
{
    static const char *const names[5] = { "", "Flip", "Flip", "Turn", "Turn" };
    end_words(true);
    if (!box_none(sel)) {
        lift_it(false);
        int w = sel.x1 - sel.x0, h = sel.y1 - sel.y0;
        turn_pixels(how, lift, temp, w, h);
        memcpy(lift, temp, (size_t)(w * h) * 4);
        if (how >= TURN_RIGHT) {
            int cx = sel.x0 + sel.x1, cy = sel.y0 + sel.y1, x = (cx - h) / 2, y = (cy - w) / 2;
            sel = (struct box){ x, y, x + h, y + w };
        }
    } else {
        int w = dw, h = dh;
        if (how >= TURN_RIGHT && w > MAXH) {
            say("This painting is too wide to stand on its side.");
            return;
        }
        turn_pixels(how, doc, was, w, h);
        become(how >= TURN_RIGHT ? h : w, how >= TURN_RIGHT ? w : h, names[how]);
        keep_view();
        ui_dirty = true;
    }
    changed = app_dirty = true;
}

static void do_undo(bool again)
{
    if (words.on) {
        end_words(false);
        return;
    }
    if (lifted) {                       /* back where it was */
        lifted = false;
        work_again();
        work_end("");
        sel = (struct box){ 0, 0, 0, 0 };
        app_dirty = true;
        return;
    }
    if (again)
        redo();
    else
        undo();
    sel = box_in(sel);
    keep_view();
    changed = ui_dirty = app_dirty = true;
}

/* ---- the mouse ---- */
static enum { NOTHING, STROKE, SHAPE, SELECTING, MOVING, PANNING, WORDS, SCROLL_X, SCROLL_Y, COLOURS } doing;
static int lx, ly, grab_x, grab_y;              /* the last place, in 16ths; where it was taken hold of */
static bool straight;                   /* Shift */
static uint32_t held[52 * 52];

static void dab(int x0, int y0, int x1, int y1)         /* and its reflections */
{
    int w = dw * 16, h = dh * 16, k = tool == T_PENCIL || tool == T_ERASER ? SQUARE : kind;
    int s = tool == T_PENCIL ? 1 : tool == T_ERASER ? MAX(4, stroke_size()) : stroke_size();
    bool spray = tool == T_SPRAY;
    for (int i = 0; i < (mirror == 3 ? 8 : mirror == 2 ? 4 : mirror + 1); i++) {
        int ax = x0, ay = y0, bx = x1, by = y1;
        if (i & 4) {                    /* across the slant */
            ax = w / 2 + y0 - h / 2, ay = h / 2 + x0 - w / 2;
            bx = w / 2 + y1 - h / 2, by = h / 2 + x1 - w / 2;
        }
        if (i & 1)
            ax = w - 1 - ax, bx = w - 1 - bx;
        if (i & 2)
            ay = h - 1 - ay, by = h - 1 - by;
        struct box b = spray ? sweep(ROUND, 1, ax, ay, bx, by) : sweep(k, s, ax, ay, bx, by);
        if (tool == T_ERASER)
            work_show(b, 256, SOLID, back, back, b, false);
        else
            work_show(b, tool == T_BRUSH ? brush_alpha(k) : 256, pattern, fore, back, all_of_it(), false);
    }
    app_dirty = true;
}

static void spray(void)
{
    int r = MAX(5, stroke_size()) * 16;
    for (int i = 0; i < 6 + stroke_size() / 2; i++) {
        int a = cv_rand(256), d = (cv_rand(r) + cv_rand(r)) / 2;
        int x = lx + d * cv_cos(a) / 4096, y = ly + d * cv_sin(a) / 4096;
        dab(x, y, x, y);
    }
}

static void set_colour(uint32_t c, bool second)
{
    if (second)
        back = c;
    else
        fore = c;
    ui_dirty = app_dirty = true;
    if (words.on)
        show_words();
}
static void pick_hue(int x, int y, bool second)
{
    x = MAX(0, MIN(x - HUE_X, HUE_W - 1));
    y = MAX(0, MIN(y - PAL_Y, HUE_H - 1));
    uint32_t c = x >= HUE_W - 12 ? 0x808080 : hue(x * 1536 / (HUE_W - 12));
    set_colour(y < HUE_H / 2 ? mix(0xffffff, c, y * 512 / HUE_H) : mix(c, 0, (y - HUE_H / 2) * 500 / HUE_H), second);
}

static int cell_at(int x, int y, int x0, int y0, int w, int h, int across, int n)       /* -1: none */
{
    x -= x0, y -= y0;
    if (x < 0 || y < 0 || x >= w * across)
        return -1;
    int i = y / h * across + x / w;
    return i < n ? i : -1;
}

static void press_ui(int x, int y, int mods)
{
    int i;
    ui_dirty = app_dirty = true;
    if ((i = cell_at(x, y, 6, TOOL_Y, 40, 30, 2, NTOOLS)) >= 0) {
        if (i != T_SELECT && i != T_HAND)
            let_go();
        else
            end_words(true);
        tool = i;
    } else if ((i = cell_at(x, y, 6, KIND_Y, 27, 23, 3, NBRUSHES)) >= 0) {
        kind = i;
        if (tool != T_LINE) {
            let_go();
            tool = T_BRUSH;
        }
    } else if ((i = cell_at(x, y, 6, SIZE_Y, 27, 23, 3, 6)) >= 0) {
        size_i = i;
    } else if ((i = cell_at(x, y, 6, MODE_Y, 27, 23, 3, 3)) >= 0) {
        mode = i;
    } else if ((i = cell_at(x, y, 6, MIRROR_Y, 20, 23, 4, 4)) >= 0) {
        mirror = i;
    } else if ((i = cell_at(x, y, 6, STAMP_Y, 20, 23, 4, 8)) >= 0) {
        stamp = i;
        let_go();
        tool = T_STAMP;
    } else if (y >= ZOOM_Y && y < ZOOM_Y + 22 && x < PANEL) {
        if (x < 30)
            zoom_by(-1);
        else if (x > 62)
            zoom_by(1);
    } else if ((i = cell_at(x, y, PAL_X, PAL_Y, 20, 21, 14, 28)) >= 0) {
        set_colour(palette[i], (mods & optionKey) != 0);
    } else if (x >= HUE_X && x < HUE_X + HUE_W && y >= PAL_Y && y < PAL_Y + HUE_H) {
        doing = COLOURS;
        straight = (mods & optionKey) != 0;
        pick_hue(x, y, straight);
    } else if ((i = cell_at(x, y, PAT_X, PAL_Y, 31, 21, 12, NPATTERNS)) >= 0) {
        pattern = i;
        if (words.on)
            show_words();
    } else if (y > STRIP && x < PAL_X - 4) {    /* change them over */
        uint32_t t = fore;
        fore = back;
        back = t;
        if (words.on)
            show_words();
    }
}

static void press(int x, int y, int clicks, int mods)
{
    doing = NOTHING;
    straight = (mods & shiftKey) != 0;
    if (x >= PANEL + VW && y < VH) {
        doing = SCROLL_Y;
        app->drag(x, y);
        return;
    }
    if (y >= VH && y < STRIP && x >= PANEL) {
        doing = SCROLL_X;
        app->drag(x, y);
        return;
    }
    if (!in_view(x, y)) {
        press_ui(x, y, mods);
        return;
    }
    int px = at_x(x), py = at_y(y), ix = px >> 4, iy = py >> 4;
    grab_x = lx = px;
    grab_y = ly = py;
    bool on_paper = ix >= 0 && iy >= 0 && ix < dw && iy < dh;
    app_dirty = true;
    switch (tool) {
    case T_HAND:
        doing = PANNING;
        grab_x = x;
        grab_y = y;
        return;
    case T_SELECT:
        if (!box_none(sel) && ix >= sel.x0 && ix < sel.x1 && iy >= sel.y0 && iy < sel.y1) {
            if (lifted && mods & optionKey) {   /* another copy left here */
                put_down();
                lift_it(true);
            } else {
                lift_it((mods & optionKey) != 0);
            }
            doing = MOVING;
            grab_x = ix - sel.x0;
            grab_y = iy - sel.y0;
            return;
        }
        let_go();
        doing = SELECTING;
        grab_x = MAX(0, MIN(ix, dw));
        grab_y = MAX(0, MIN(iy, dh));
        return;
    case T_DROPPER:
        if (on_paper)
            set_colour(doc[iy * dw + ix], (mods & optionKey) != 0);
        return;
    case T_TEXT:
        if (words.on && ix >= touched.x0 - 4 && ix < touched.x1 + 4 && iy >= touched.y0 - 4 && iy < touched.y1 + 4) {
            doing = WORDS;
            grab_x = ix - words.x;
            grab_y = iy - words.y;
            return;
        }
        let_go();
        words.on = true;
        words.n = 0;
        words.x = ix;
        words.y = iy - text_size * 3 / 4;
        work_begin();
        show_words();
        return;
    case T_FILL: {
        let_go();
        if (!on_paper)
            return;
        work_begin();
        struct box b = flood(ix, iy, clicks > 1 ? 80 : 40, (int32_t *)temp);
        work_show(b, 256, pattern, fore, back, b, false);
        work_end("Fill");
        changed = true;
        return;
    }
    case T_SMUDGE:
        let_go();
        work_begin();
        smudge(held, MAX(6, stroke_size()), px, py, px, py, true);
        doing = STROKE;
        return;
    case T_PENCIL: case T_BRUSH: case T_SPRAY: case T_ERASER:
        let_go();
        work_begin();
        doing = STROKE;
        if (tool == T_SPRAY)
            spray();
        else
            dab(px, py, px, py);
        return;
    default:
        let_go();
        work_begin();
        doing = SHAPE;
        shape.x0 = shape.x1 = px;
        shape.y0 = shape.y1 = py;
        trail[0][0] = px;
        trail[0][1] = py;
        ntrail = 1;
        show_shape();
    }
}

static void drag(int x, int y)
{
    int px = at_x(x), py = at_y(y);
    app_dirty = true;
    switch (doing) {
    case SCROLL_X: sx = (x - PANEL) * dw / VW - VW / zoom / 2; keep_view(); return;
    case SCROLL_Y: sy = y * dh / VH - VH / zoom / 2; keep_view(); return;
    case COLOURS: pick_hue(x, y, straight); return;
    case PANNING: {
        int mx = (x - grab_x) / zoom, my = (y - grab_y) / zoom;
        sx -= mx;
        sy -= my;
        grab_x += mx * zoom;
        grab_y += my * zoom;
        keep_view();
        return;
    }
    case SELECTING: {
        int ix = MAX(0, MIN(px >> 4, dw)), iy = MAX(0, MIN(py >> 4, dh));
        sel = (struct box){ MIN(grab_x, ix), MIN(grab_y, iy), MAX(grab_x, ix), MAX(grab_y, iy) };
        return;
    }
    case MOVING: {
        int w = sel.x1 - sel.x0, h = sel.y1 - sel.y0, nx = (px >> 4) - grab_x, ny = (py >> 4) - grab_y;
        nx = MAX(4 - w, MIN(nx, dw - 4));
        ny = MAX(4 - h, MIN(ny, dh - 4));
        sel = (struct box){ nx, ny, nx + w, ny + h };
        return;
    }
    case WORDS:
        words.x = (px >> 4) - grab_x;
        words.y = (py >> 4) - grab_y;
        show_words();
        return;
    case STROKE:
        if (straight) {                 /* along one line only */
            if (ABS(px - grab_x) > ABS(py - grab_y))
                py = grab_y;
            else
                px = grab_x;
        }
        if (tool == T_SMUDGE)
            smudge(held, MAX(6, stroke_size()), lx, ly, px, py, false);
        else if (tool != T_SPRAY)
            dab(lx, ly, px, py);
        lx = px;
        ly = py;
        return;
    case SHAPE:
        if (straight && tool == T_LINE) {
            int dx = px - grab_x, dy = py - grab_y;
            if (ABS(dx) > ABS(dy) * 2)
                py = grab_y;
            else if (ABS(dy) > ABS(dx) * 2)
                px = grab_x;
            else
                py = grab_y + (dy < 0 ? -ABS(dx) : ABS(dx));
        } else if (straight && tool != T_STAMP && tool != T_LASSO) {
            int s = MIN(ABS(px - grab_x), ABS(py - grab_y));
            px = grab_x + (px < grab_x ? -s : s);
            py = grab_y + (py < grab_y ? -s : s);
        }
        shape.x1 = px;
        shape.y1 = py;
        if (tool == T_LASSO && ntrail < (int)ARRAY_SIZE(trail) && ABS(px - trail[ntrail - 1][0]) + ABS(py - trail[ntrail - 1][1]) >= 32) {
            trail[ntrail][0] = px;
            trail[ntrail++][1] = py;
        }
        show_shape();
        return;
    default: return;
    }
}

static void release(int x, int y)
{
    (void)x, (void)y;
    if (doing == STROKE || doing == SHAPE) {
        work_end(tool_name[tool]);
        changed = true;
    } else if (doing == SELECTING && (sel.x1 - sel.x0 < 2 || sel.y1 - sel.y0 < 2)) {
        sel = (struct box){ 0, 0, 0, 0 };
    }
    doing = NOTHING;
    app_dirty = true;
}

/* ---- the rest ---- */
static const Cursor cross = {
    { 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0000, 0x0000, 0xf83e, 0x0000, 0x0000, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0 },
    { 0x0380, 0x0380, 0x0380, 0x0380, 0x0380, 0x0100, 0xf83e, 0xfc7e, 0xf83e, 0x0100, 0x0380, 0x0380, 0x0380, 0x0380, 0x0380, 0 }, { 7, 7 } };

static void tick(void)
{
    static uint32_t marched;
    static int was_cross;
    if (doing == STROKE && tool == T_SPRAY)
        spray();
    if ((!box_none(sel) || words.on) && TickCount() - marched >= 8) {
        marched = TickCount();
        ants++;
        app_dirty = true;
    }
    Point p;
    SetPort(app_win);
    GetMouse(&p);
    int now = in_view(p.h, p.v) && app_win == FrontWindow();
    if (now != was_cross) {
        if (now)
            SetCursor(&cross);
        else
            InitCursor();
        was_cross = now;
    }
}

static const int16_t paper[5][2] = { { 400, 300 }, { 640, 400 }, { 800, 540 }, { 1024, 768 }, { 1280, 720 } };
static const uint8_t text_sizes[7] = { 12, 14, 18, 24, 36, 48, 72 };

static void menus(void)
{
    MenuHandle e = GetMenuHandle(M_EDIT), pm = GetMenuHandle(M_PICTURE), f = GetMenuHandle(M_FONT), st = GetMenuHandle(M_STYLE), v = GetMenuHandle(M_VIEW);
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    char t[48];
    uint8_t p[64], q[64];
    bool busy = words.on || lifted;
    ksnprintf(t, sizeof t, "Undo %s", words.on ? "Text" : lifted ? "Move" : done ? steps[done - 1].name : "");
    SetMenuItemText(e, E_UNDO, nf_pstr(p, t));
    ksnprintf(t, sizeof t, "Redo %s", !busy && done < nsteps ? steps[done].name : "");
    SetMenuItemText(e, E_REDO, nf_pstr(p, t));
    ABLE(e, E_UNDO, busy || done);
    ABLE(e, E_REDO, !busy && done < nsteps);
    ABLE(e, E_CUT, !box_none(sel));
    ABLE(e, E_COPY, !words.on);
    ABLE(e, E_CLEAR, !box_none(sel));
    ABLE(e, E_LET_GO, !box_none(sel));
    CheckItem(e, E_SEE_THROUGH, see_through);
    ABLE(pm, P_CROP, !box_none(sel));
    for (int i = 0; i < 5; i++)
        CheckItem(pm, (int16_t)(P_SIZES + i), dw == paper[i][0] && dh == paper[i][1]);
    GetFontName((int16_t)font, q);
    for (int16_t i = 1; i <= CountMenuItems(f); i++) {
        GetMenuItemText(f, i, p);
        CheckItem(f, i, p[0] == q[0] && !memcmp(p, q, (size_t)p[0] + 1));
    }
    for (int i = 0; i < 7; i++)
        CheckItem(st, (int16_t)(i + 1), text_size == text_sizes[i]);
    CheckItem(st, 9, (text_face & bold) != 0);
    CheckItem(st, 10, (text_face & italic) != 0);
    CheckItem(st, 11, (text_face & underline) != 0);
    ABLE(v, V_IN, zoom < 12);
    ABLE(v, V_OUT, zoom > 1);
    CheckItem(v, V_GRID, grid);
}

static void command(int menu, int item)
{
    StandardFileReply r;
    app_dirty = true;
    switch (menu) {
    case M_FILE:
        if (item == F_NEW && may_leave())
            blank(dw, dh);
        else if (item == F_OPEN && may_leave()) {
            StandardGetFile(NULL, -1, NULL, &r);
            if (r.sfGood)
                open_picture(&r.sfFile);
        } else if (item == F_SAVE || item == F_SAVE_AS)
            save(item == F_SAVE_AS);
        else if (item == F_DESKTOP) {
            let_go();
            if (((!changed && has_spec) || save(false)) && NFUseAsDesktopPicture(&spec) != noErr)
                say("That could not be made the desktop picture.");
        } else if (item == F_QUIT)
            app_quit = true;
        break;
    case M_EDIT:
        if (item == E_UNDO || item == E_REDO)
            do_undo(item == E_REDO);
        else if (item == E_CUT) {
            if (copy())
                clear_sel();
        } else if (item == E_COPY)
            copy();
        else if (item == E_PASTE)
            paste();
        else if (item == E_CLEAR)
            clear_sel();
        else if (item == E_ALL) {
            let_go();
            sel = all_of_it();
            tool = T_SELECT;
            ui_dirty = true;
        } else if (item == E_LET_GO)
            let_go();
        else if (item == E_SEE_THROUGH)
            see_through = !see_through;
        break;
    case M_PICTURE:
        if (item <= TURN_LEFT)
            do_turn(item);
        else if (item == P_CROP) {
            put_down();
            struct box b = sel;
            if (!box_none(b)) {
                resize_doc(b.x1 - b.x0, b.y1 - b.y0, -b.x0, -b.y0, 0xffffff, "Crop");
                sel = (struct box){ 0, 0, 0, 0 };
                changed = true;
            }
        } else if (item >= P_SIZES) {
            let_go();
            resize_doc(paper[item - P_SIZES][0], paper[item - P_SIZES][1], 0, 0, 0xffffff, "Paper Size");
            changed = true;
        }
        keep_view();
        ui_dirty = true;
        break;
    case M_EFFECTS:
        do_effect(item);
        break;
    case M_FONT: {
        uint8_t name[256];
        int16_t id;
        GetMenuItemText(GetMenuHandle(M_FONT), (int16_t)item, name);
        GetFNum(name, &id);
        font = id;
        if (words.on)
            show_words();
        break;
    }
    case M_STYLE:
        if (item <= 7)
            text_size = text_sizes[item - 1];
        else
            text_face ^= item == 9 ? bold : item == 10 ? italic : underline;
        if (words.on)
            show_words();
        break;
    case M_VIEW:
        if (item == V_IN)
            zoom_by(1);
        else if (item == V_OUT)
            zoom_by(-1);
        else if (item == V_ONE)
            set_zoom(1);
        else if (item == V_GRID)
            grid = !grid;
        break;
    }
}

static void key(int ch, int vk, int mods)
{
    (void)vk;
    app_dirty = true;
    if (words.on) {
        if (ch == 27)
            end_words(false);
        else if (ch == 3)
            end_words(true);
        else if (ch == 8) {
            words.n -= words.n > 0;
            show_words();
        } else if ((ch >= 32 && ch != 127) || ch == 13) {
            if (words.n < (int)sizeof words.s - 1)
                words.s[words.n++] = (char)ch;
            show_words();
        }
        return;
    }
    int by = mods & shiftKey ? 10 : 1;
    if (ch >= 28 && ch <= 31) {
        int dx = ch == 28 ? -1 : ch == 29, dy = ch == 30 ? -1 : ch == 31;
        if (!box_none(sel)) {
            lift_it(false);
            sel = (struct box){ sel.x0 + dx * by, sel.y0 + dy * by, sel.x1 + dx * by, sel.y1 + dy * by };
        } else {
            sx += dx * 40 / zoom;
            sy += dy * 40 / zoom;
            keep_view();
        }
        return;
    }
    ui_dirty = true;
    switch (ch) {
    case 8: case 127: clear_sel(); break;
    case 27: case 13: case 3: let_go(); break;
    case '[': size_i = MAX(0, size_i - 1); break;
    case ']': size_i = MIN(5, size_i + 1); break;
    case 'x': press_ui(20, STRIP + 20, 0); break;
    case 'v': tool = T_SELECT; break;
    case 'h': tool = T_HAND; break;
    default: {
        static const char k[] = "pbsemflirocat*";  /* the tools from the pencil on, by letter */
        static const uint8_t which[] = { T_PENCIL, T_BRUSH, T_SPRAY, T_ERASER, T_SMUDGE, T_FILL, T_LINE, T_DROPPER, T_RECT, T_ROUND, T_OVAL, T_LASSO, T_TEXT, T_STAMP };
        for (int i = 0; k[i]; i++)
            if (k[i] == ch) {
                let_go();
                tool = which[i];
            }
    }
    }
}

static uint32_t *room(int px)
{
    Ptr p = NewPtr(px * 4);
    return p ? Gn(p, (uint32_t)px * 4) : NULL;
}

static void start(void)
{
    doc = room(MAXPX);
    was = room(MAXPX);
    lift = room(MAXPX);
    temp = room(MAXPX);
    mask = (uint8_t *)room(MAXPX / 4);
    pool = room(POOL);
    if (!doc || !was || !lift || !temp || !mask || !pool || !cv_new(&scratch, MAXW, MAXH)) {
        say("There is not enough memory for Paintbox. Quit another program and try again.");
        ExitToShell();
    }
    memset(mask, 0, MAXPX);
    memset(cv_px, 0, MAXPX * 4);
    AppendResMenu(GetMenuHandle(M_FONT), FOUR_CC('F', 'O', 'N', 'D'));
    blank(800, 540);
}

static bool closing(void) { return may_leave(); }

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    if (!in_view(x, y))
        return;
    sy += n * MAX(8, 48 / zoom);
    keep_view();
    app_dirty = true;
}

static void resized(void)
{
    keep_view();
    ui_dirty = true;
}
int main(void)
{
    static struct app a = { "Paintbox", FOUR_CC('N', 'f', 'P', 'b'), W0, H0, 1, false, start, tick, draw, press, drag, release, key, menus, command,
                            open_picture, closing };
    a.wheel = wheel;
    a.fit = FIT_FLOW;
    a.minw = 960;
    a.minh = 600;
    a.resized = resized;
    return app_run(&a);
}
