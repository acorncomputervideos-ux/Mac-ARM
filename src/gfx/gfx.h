#pragma once
#include "types.h"

/* Colours are always 0xRRGGBB; gfx converts for the framebuffer order. */
typedef uint32_t color_t;

typedef struct { int x, y, w, h; } rect_t;

struct surface {
    uint32_t *px;
    int w, h;
    int stride;      /* in pixels */
    bool swap_rb;    /* framebuffer is RGB rather than BGR */
    bool mac_order;  /* px holds Mac 32-bit pixels (big-endian xRGB) */
};

/* `screen` is a back buffer in cached RAM, in the Mac 32-bit pixel format
 * so QuickDraw can draw into it; gfx_present() converts the changed area
 * into the (non-cacheable) firmware framebuffer. */
extern struct surface screen;

/* buf: w*h*4 bytes for the back buffer (NULL: allocate one). */
bool gfx_init_screen(void *buf);
void gfx_present(void);          /* push dirty area to the display */
int gfx_changed(void);           /* how many pixels that is */
void gfx_front(const uint32_t *px);  /* this is shown instead of the back buffer, which goes on being drawn in; the same size; NULL: the back buffer again (1.9) */
void gfx_hold(bool on);          /* what is drawn meanwhile is not shown (behind a screen saver) */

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

/* Text. y is the top of a 13-pixel line; every font is drawn with its
 * baseline 11 pixels below y, so layouts do not depend on the font.
 * Until fonts are loaded from the SD card, the built-in 7x13 bold font is
 * used. Returns the advance width. */
int  gfx_text(int x, int y, const char *s, color_t c);
int  gfx_text_width(const char *s);
int  gfx_font_height(void);
#define GFX_BASELINE 11

/* Pluggable fonts (the Font Manager provides them, see ui/uifonts.c). */
enum gfx_face { GFX_FACE_UI, GFX_FACE_MONO, GFX_NFACES };
struct gfx_font_ops {
    /* draw with the baseline at `baseline`; pixel is a native framebuffer value */
    int (*draw)(void *ctx, int x, int baseline, const char *s, uint32_t pixel);
    int (*width)(void *ctx, const char *s);
    int height;                  /* line height: ascent + descent */
    int ascent, descent;
    void *ctx;
};
void gfx_set_face(enum gfx_face face, const struct gfx_font_ops *ops);   /* NULL: built-in */
enum gfx_face gfx_select_face(enum gfx_face face);                         /* returns the previous */
uint32_t gfx_native_color(color_t c);
void gfx_mark_dirty(rect_t r);
void gfx_check(void);                    /* the display's memory and speed, into the log */

/* Every primitive draws only inside the clip rectangle. */
void gfx_set_clip(rect_t r);
void gfx_clip_reset(void);
rect_t gfx_get_clip(void);             /* the clip rectangle, within the screen */

/* The pointer is an overlay composited by gfx_present(); it is never in
 * the back buffer. px: w*h pixels 0xffRRGGBB (opaque) or 0 (transparent). */
void gfx_cursor_set(const uint32_t *px, int w, int h, int hotx, int hoty);
void gfx_cursor_move(int x, int y);
/* Another pointer for a while (choosing an area for a screenshot): what
 * programs set meanwhile shows when it is given back. */
void gfx_cursor_borrow(const uint32_t *px, int w, int h, int hotx, int hoty);
void gfx_cursor_return(void);
/* The busy pointer (NULL: the usual one again), shown at once. Another
 * thread than the one that draws may call this. false: the screen is
 * being drawn just now, and nothing was done. */
bool gfx_cursor_busy(const uint32_t *px, int w, int h, int hotx, int hoty);
/* The screen as shown, overlays included but not the pointer, as
 * 0x00RRGGBB. r must lie on the screen. */
void gfx_capture(rect_t r, uint32_t *out);
/* The same from the mouse's driver, shown at once; from any thread. */
void gfx_cursor_live(int x, int y);
void gfx_cursor_show(bool on);
/* An overlay above everything but the pointer (help balloons, 0.72):
 * px is w*h 0xAARRGGBB (AA: how solid it is), copied; NULL takes it away. */
/* Point every drawing call at px (w*h, 0x00RRGGBB) until _end. */
void gfx_offscreen_begin(uint32_t *px, int w, int h);
void gfx_offscreen_end(void);
void gfx_overlay_set(const uint32_t *px, int w, int h, int x, int y);
/* Soft shadows (1.3, src/ui/shadows.c): a w x h map of the screen, how much
 * of 255 each pixel is darkened as it is shown; in row y nothing is outside
 * lo[y]..hi[y]. NULL: none. The caller keeps it, and marks what changes. */
void gfx_shadows_set(const uint8_t *map, const int16_t *lo, const int16_t *hi);
/* The gray outline of what is being dragged (1.3.1): n boxes, copied, in
 * which every other pixel is turned round as it is shown; 0: none.
 * false: there are too many, and nothing is shown. */
bool gfx_outline_set(const rect_t *r, int n);
/* Laid over the windows and their shadows, under the overlays: 0xAARRGGBB, the screen's size, lo and hi as above.
 * And small flakes of snow over that, of three sizes (1.5). gfx_mark_dirty what of the first has changed. */
void gfx_frost_set(const uint32_t *map, const int16_t *lo, const int16_t *hi);
struct gfx_flake { int16_t x, y; uint8_t size; };
void gfx_flakes_set(const struct gfx_flake *f, int n);
void gfx_shadows_show(bool on);          /* off while something else has the whole screen */
/* An open menu: px (r.w x r.h, not copied) lies between those two until it is set to NULL (0.994). */
void gfx_menu_set(uint32_t *px, rect_t r);
/* The same for a window or an icon on its way somewhere: above the windows, below the pet (1.8). */
void gfx_fly_set(uint32_t *px, rect_t r);
void gfx_say_set(uint32_t *px, rect_t r);     /* what the pet says: the caller keeps the pixels (1.8.3) */
void gfx_toast_set(uint32_t *px, rect_t r);   /* "a trophy!", over everything: the caller keeps the pixels (2.0) */
void gfx_switch_set(uint32_t *px, rect_t r);     /* the same for the switcher, above everything (2.3) */
void gfx_pet_set(const uint32_t *px, int w, int h, int x, int y);     /* another, below that one, up to 80 x 72 (0.80) */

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
