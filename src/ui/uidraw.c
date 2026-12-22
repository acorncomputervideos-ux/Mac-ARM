/* The shell's drawing kit on QuickDraw (see uidraw.h). Original code. */
#include "ui/uidraw.h"
#include "macroman.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "heap.h"
#include "toolbox/theme.h"

static enum ui_face face = UI_FACE_SYSTEM;

static void color(color_t c)
{
    RGBColor rgb = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                     (uint16_t)((c & 0xff) * 0x101) };
    RGBForeColor(&rgb);
}

static Rect qr(rect_t r) { return (Rect){ (int16_t)r.y, (int16_t)r.x, (int16_t)(r.y + r.h), (int16_t)(r.x + r.w) }; }

void ui_fill(rect_t r, color_t c)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    Rect q = qr(r);
    color(c);
    PaintRect(&q);
}

void ui_hline(int x, int y, int w, color_t c) { ui_fill(R(x, y, w, 1), c); }
void ui_vline(int x, int y, int h, color_t c) { ui_fill(R(x, y, 1, h), c); }

void ui_frame(rect_t r, color_t c)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    Rect q = qr(r);
    color(c);
    PenNormal();
    FrameRect(&q);
}

void ui_bevel(rect_t r, color_t light, color_t dark)
{
    if (theme_flat())
        return;
    ui_hline(r.x, r.y, r.w - 1, light);
    ui_vline(r.x, r.y, r.h - 1, light);
    ui_hline(r.x + 1, r.y + r.h - 1, r.w - 1, dark);
    ui_vline(r.x + r.w - 1, r.y + 1, r.h - 1, dark);
}

/* ---- text ---- */
static void use_face(void)
{
    if (face == UI_FACE_MONO) {
        TextFont(kFontMono);
        TextSize(10);
    } else {
        TextFont(systemFont);
        TextSize(12);
    }
    TextFace(normal);
    TextMode(srcOr);
}

enum ui_face ui_select_face(enum ui_face f)
{
    enum ui_face old = face;
    face = f;
    return old;
}

/* Shell strings are UTF-8; the fonts are Mac Roman. */
static int mac_text(const char *s, char *out, int cap) { return utf8_to_macroman(s, out, cap); }

static int draw_mac(int x, int y, const char *m, int n, color_t c)
{
    use_face();
    color(c);
    MoveTo((int16_t)x, (int16_t)(y + GFX_BASELINE));
    DrawText(m, 0, (int16_t)n);
    return TextWidth(m, 0, (int16_t)n);
}

int ui_text(int x, int y, const char *s, color_t c)
{
    char m[256];
    return draw_mac(x, y, m, mac_text(s, m, sizeof m), c);
}

int ui_text_font(int x, int y, const char *s, color_t c, int16_t family, uint8_t style)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    TextFont(family);
    TextSize(12);
    TextFace(style);
    TextMode(srcOr);
    color(c);
    MoveTo((int16_t)x, (int16_t)(y + GFX_BASELINE));
    DrawText(m, 0, (int16_t)n);
    return TextWidth(m, 0, (int16_t)n);
}

int ui_text_width(const char *s)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    use_face();
    return TextWidth(m, 0, (int16_t)n);
}

int ui_font_height(void)
{
    use_face();
    FontInfo fi;
    GetFontInfo(&fi);
    return fi.ascent + fi.descent ? fi.ascent + fi.descent : 13;
}

void ui_text_clipped(int x, int y, const char *s, int maxw, color_t c)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    use_face();
    if (TextWidth(m, 0, (int16_t)n) <= maxw) {
        draw_mac(x, y, m, n, c);
        return;
    }
    m[n++] = (char)0xc9;                    /* Mac Roman ellipsis */
    int k = n - 1;
    while (k > 0) {                         /* shorten until name + ellipsis fit */
        m[k - 1] = (char)0xc9;
        k--;
        if (TextWidth(m, 0, (int16_t)(k + 1)) <= maxw)
            break;
    }
    draw_mac(x, y, m, k + 1, c);
}

/* ---- images ---- */
void ui_blit(int x, int y, int w, int h, const uint32_t *src, int stride)
{
    qd_blit_native(src, w, h, stride, (int16_t)x, (int16_t)y, false);
}

void ui_blit_keyed(int x, int y, int w, int h, const uint32_t *src, int stride)
{
    qd_blit_native(src, w, h, stride, (int16_t)x, (int16_t)y, true);
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0;
}

void ui_pixmap(int x, int y, const struct pixmap *pm)
{
    char keys[16];
    color_t cols[16];
    int n = 0;
    for (const char *p = pm->rows[0]; *p && n < 16;) {
        keys[n] = p[0];
        color_t c = 0;
        for (int i = 1; i <= 6; i++)
            c = (c << 4) | (color_t)hexval(p[i]);
        cols[n++] = c;
        p += 7;
        while (*p == ' ')
            p++;
    }
    uint32_t *px = kmalloc((size_t)pm->w * (size_t)pm->h * 4);
    if (!px)
        return;
    for (int j = 0; j < pm->h; j++) {
        const char *row = pm->rows[j + 1];
        bool end = false;
        for (int i = 0; i < pm->w; i++) {
            uint32_t v = 0xff000000u;               /* transparent */
            if (!end && !row[i])
                end = true;
            for (int k = 0; !end && k < n; k++)
                if (row[i] == keys[k]) {
                    v = cols[k];
                    break;
                }
            px[j * pm->w + i] = v;
        }
    }
    qd_blit_native(px, pm->w, pm->h, pm->w, (int16_t)x, (int16_t)y, true);
    kfree(px);
}

static void ui_span(int l, int t, int r, int b, uint32_t rgb) { ui_fill(R(l, t, r - l, b - t), rgb); }

void ui_button(rect_t r, const char *label, bool def)
{
    if (LOOK == LOOK_JELLY) {
        theme_glass_box(ui_span, r.x, r.y, r.x + r.w, r.y + r.h, MIN(r.h / 2, 11), def ? 0x4a98ec : 0xdcdfe8, def ? 0x2c5a9c : 0x7c8294);
        ui_text(r.x + (r.w - ui_text_width(label)) / 2, r.y + (r.h - ui_font_height()) / 2, label, 0x000000);
        return;
    }
    if (def)
        ui_frame(R(r.x - 3, r.y - 3, r.w + 6, r.h + 6), 0x000000);
    ui_fill(r, C_PLAT);
    ui_frame(r, 0x000000);
    ui_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 0xffffff, C_PLAT_DK);
    ui_text(r.x + (r.w - ui_text_width(label)) / 2, r.y + (r.h - ui_font_height()) / 2, label, 0x000000);
}
