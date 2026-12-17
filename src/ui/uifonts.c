/* Bridge from the Font Manager to the gfx text calls used by the desktop. */
#include "ui/uifonts.h"
#include "gfx/gfx.h"
#include "toolbox/toolbox.h"
#include "kprintf.h"

static struct fm_font fonts[GFX_NFACES];
static struct gfx_font_ops ops[GFX_NFACES];

static int draw(void *ctx, int x, int baseline, const char *s, uint32_t pixel)
{
    rect_t c = gfx_get_clip();
    struct fm_target t = { screen.px, screen.stride, c.x, c.y, c.x + c.w, c.y + c.h, FM_BLEND };
    return fm_draw(ctx, &t, x, baseline, s, -1, pixel);
}

static int width(void *ctx, const char *s) { return fm_text_width(ctx, s, -1); }

static void setup(enum gfx_face face, int16_t family, int16_t size, uint8_t style)
{
    struct fm_metrics m;
    if (!fm_get(family, size, style, &fonts[face])) {
        kprintf("uifonts: no font %d/%d, keeping the built-in one\n", family, size);
        return;
    }
    HNoPurge(fonts[face].nfnt);             /* used on every redraw */
    if (fonts[face].grey)
        HNoPurge(fonts[face].grey);
    fm_metrics(&fonts[face], &m);
    ops[face] = (struct gfx_font_ops){ draw, width, m.ascent + m.descent, m.ascent, m.descent, &fonts[face] };
    gfx_set_face(face, &ops[face]);
    uint8_t name[256];
    char c[64];
    GetFontName(fonts[face].family, name);     /* the family it resolved to (the system font choice) */
    p2cstr_copy(c, sizeof c, name);
    kprintf("uifonts: %s %d%s (ascent %d, descent %d)\n", c, fonts[face].size,
            fonts[face].synth & bold ? " synthetic bold" : "", m.ascent, m.descent);
}

void uifonts_load(void)
{
    setup(GFX_FACE_UI, systemFont, 12, normal);
    setup(GFX_FACE_MONO, kFontMono, 10, normal);
}
