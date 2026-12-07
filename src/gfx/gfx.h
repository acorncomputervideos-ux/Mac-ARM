#pragma once
#include "types.h"

/* Colours are always 0xRRGGBB; gfx converts for the framebuffer order. */
typedef uint32_t color_t;

typedef struct { int x, y, w, h; } rect_t;

struct surface {
    uint32_t *px;
    int w, h;
    int stride;      /* in pixels */
    bool swap_rb;
};

/* `screen` is a back buffer in cached RAM; gfx_present() copies the
 * changed area to the (non-cacheable) firmware framebuffer. */
extern struct surface screen;

bool gfx_init_screen(void);
void gfx_present(void);          /* push dirty area to the display */

void gfx_pixel(int x, int y, color_t c);
color_t gfx_get_pixel(int x, int y);
void gfx_fill(rect_t r, color_t c);
void gfx_hline(int x, int y, int w, color_t c);
void gfx_vline(int x, int y, int h, color_t c);
void gfx_frame(rect_t r, color_t c);
/* Platinum-style bevel: light top/left, dark bottom/right. */
void gfx_bevel(rect_t r, color_t light, color_t dark);
/* 8x8 one-bit pattern (MSB = left pixel) in two colours. */
void gfx_pattern(rect_t r, const uint8_t pat[8], color_t fg, color_t bg);

/* Text with the built-in 7x13 bold bitmap font. Returns advance width. */
int  gfx_text(int x, int y, const char *s, color_t c);
int  gfx_text_width(const char *s);
int  gfx_font_height(void);

/* Character-art bitmaps: each char picks a colour from a palette string
 * "<ch>RRGGBB" list; '.' (or ' ') is transparent. */
struct pixmap {
    int w, h;
    const char *const *rows;
};
void gfx_pixmap(int x, int y, const struct pixmap *pm);

/* Copy a w x h block of 0xRRGGBB pixels (row stride in pixels). */
void gfx_blit(int x, int y, int w, int h, const uint32_t *src, int stride);

/* Save / restore a screen region (for menus and the cursor). */
void gfx_save(rect_t r, uint32_t *buf);
void gfx_restore(rect_t r, const uint32_t *buf);

static inline rect_t R(int x, int y, int w, int h) { rect_t r = { x, y, w, h }; return r; }
static inline bool rect_contains(rect_t r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
