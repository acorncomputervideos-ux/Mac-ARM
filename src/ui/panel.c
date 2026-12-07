/*
 * Desktop appearance (colour, pattern, picture) and the "Desktop Settings"
 * control panel. Settings live in /boot/ninefold/settings.txt:
 *
 *   desktop.color = 6670b4              RRGGBB
 *   desktop.picture = ninefold/desktop.bmp   (relative to /boot, or a
 *                                             full path like /VOL/x.bmp)
 *   desktop.picture.mode = tile | center | none
 */
#include "ui/wm.h"
#include "gfx/bmp.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"

#define DEFAULT_COLOR 0x6670b4

enum pic_mode { PIC_NONE, PIC_TILE, PIC_CENTER };
static const char *const mode_keys[] = { "none", "tile", "center" };
static const char *const mode_labels[] = { "No picture (pattern only)", "Tile picture", "Centre picture" };

static color_t desk_color = DEFAULT_COLOR;
static enum pic_mode mode = PIC_NONE;
static uint32_t *pic;
static int pw, ph;
static char pic_path[256];
static char status[100];
static color_t status_col;

static const uint8_t desk_pattern[8] = { 0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00 };

static const color_t swatches[] = {
    0x6670b4,   /* periwinkle (default) */
    0x4f8a8b,   /* teal */
    0x5d6d7e,   /* slate */
    0x6b8e5a,   /* moss */
    0x8a5a83,   /* plum */
    0xb8a37a,   /* sand */
    0x707070,   /* graphite */
    0xb06a6a,   /* brick */
};

static color_t darker(color_t c)
{
    uint32_t r = (c >> 16 & 0xff) * 7 / 8, g = (c >> 8 & 0xff) * 7 / 8, b = (c & 0xff) * 7 / 8;
    return r << 16 | g << 8 | b;
}

/* ---- loading and saving ---------------------------------------------------- */
static void full_path(const char *p, char *out, size_t n)
{
    if (p[0] == '/')
        ksnprintf(out, n, "%s", p);
    else
        ksnprintf(out, n, "/boot/%s", p);
}

static int load_picture(const char *path)
{
    char fp[300];
    full_path(path, fp, sizeof fp);
    uint8_t *data;
    uint32_t len;
    int r = vfs_read_file(fp, (void **)&data, &len, 32 * 1024 * 1024);
    if (r)
        return r;
    uint32_t *px;
    int w, h;
    r = bmp_decode(data, len, &px, &w, &h);
    kfree(data);
    if (r)
        return r;
    kfree(pic);
    pic = px;
    pw = w;
    ph = h;
    ksnprintf(pic_path, sizeof pic_path, "%s", path);
    return 0;
}

void appearance_load(void)
{
    desk_color = settings_get_hex("desktop.color", DEFAULT_COLOR) & 0xffffff;
    const char *m = settings_get("desktop.picture.mode", "none");
    mode = PIC_NONE;
    for (int i = 0; i < 3; i++)
        if (!strcmp(m, mode_keys[i]))
            mode = (enum pic_mode)i;
    const char *p = settings_get("desktop.picture", "");
    if (p[0]) {
        int r = load_picture(p);
        kprintf("desktop: picture %s: %s", p, r ? vfs_strerror(r) : "ok");
        if (!r)
            kprintf(" (%dx%d, %s)", pw, ph, mode_keys[mode]);
        kprintf("\n");
    }
}

static void save(void)
{
    char v[16];
    ksnprintf(v, sizeof v, "%06x", desk_color);
    settings_set("desktop.color", v);
    settings_set("desktop.picture.mode", mode_keys[mode]);
    if (pic_path[0])
        settings_set("desktop.picture", pic_path);
    int r = settings_save();
    if (!r) {
        struct vfs_volume *vol = vfs_volume(0);
        ksnprintf(status, sizeof status, "Saved to %s/ninefold/settings.txt", vol ? vol->name : "boot");
        status_col = C_BLACK;
    } else {
        ksnprintf(status, sizeof status, "Not saved: %s%s", vfs_strerror(r),
                  r == E_RDONLY ? " (add ninefold/allow-writes)" : "");
        status_col = C_ERROR;
    }
}

bool appearance_set_picture(const char *path, const char **msg)
{
    static char m[100];
    /* Store paths on the boot volume relative to it. */
    const char *rel = path;
    struct vfs_volume *bootv = vfs_volume(0), *v;
    const char *vr;
    if (bootv && !vfs_resolve(path, &v, &vr) && v == bootv)
        rel = vr[0] == '/' ? vr + 1 : vr;
    int r = load_picture(rel);
    if (r) {
        ksnprintf(m, sizeof m, "Can't use this picture: %s", vfs_strerror(r));
        *msg = m;
        return false;
    }
    mode = (pw <= 256 && ph <= 256) ? PIC_TILE : PIC_CENTER;   /* small ones tile */
    save();
    ksnprintf(m, sizeof m, "Desktop picture set. %s", status);
    *msg = m;
    return true;
}

/* ---- drawing the desktop ------------------------------------------------------ */
static color_t desk_pixel(rect_t r, int x, int y)
{
    if (pic && mode == PIC_TILE)
        return pic[(size_t)((y - r.y) % ph) * (size_t)pw + (size_t)((x - r.x) % pw)];
    if (pic && mode == PIC_CENTER) {
        int ox = r.x + (r.w - pw) / 2, oy = r.y + (r.h - ph) / 2;
        if (x >= ox && y >= oy && x < ox + pw && y < oy + ph)
            return pic[(size_t)(y - oy) * (size_t)pw + (size_t)(x - ox)];
    }
    return (desk_pattern[y & 7] >> (7 - (x & 7)) & 1) ? darker(desk_color) : desk_color;
}

void appearance_draw(rect_t r)
{
    if (pic && mode == PIC_TILE) {
        for (int y = r.y; y < r.y + r.h; y += ph)
            for (int x = r.x; x < r.x + r.w; x += pw)
                gfx_blit(x, y, MIN(pw, r.x + r.w - x), MIN(ph, r.y + r.h - y), pic, pw);
        return;
    }
    gfx_pattern(r, desk_pattern, darker(desk_color), desk_color);
    if (pic && mode == PIC_CENTER) {
        int ox = r.x + (r.w - pw) / 2, oy = r.y + (r.h - ph) / 2;
        /* clip to the desktop area (below the menu bar) */
        int sy = MAX(0, r.y - oy);
        gfx_blit(ox, oy + sy, pw, ph - sy, pic + (size_t)sy * (size_t)pw, pw);
    }
}

/* ---- control panel ------------------------------------------------------------- */
static const char *const radio_rows[2][13] = {
    { "K000000 Wffffff G999999",
      "....GGGG....", "..GG....GG..", ".G..WWWW..W.", ".G.WWWWWW.W.", "G.WWWWWWWW.W",
      "G.WWWWWWWW.W", "G.WWWWWWWW.W", "G.WWWWWWWW.W", ".G.WWWWWW.W.", ".G..WWWW..W.",
      "..WW....WW..", "....WWWW...." },
    { "K000000 Wffffff G999999",
      "....GGGG....", "..GG....GG..", ".G..WWWW..W.", ".G.WWWWWW.W.", "G.WWWKKWWW.W",
      "G.WWKKKKWW.W", "G.WWKKKKWW.W", "G.WWWKKWWW.W", ".G.WWWWWW.W.", ".G..WWWW..W.",
      "..WW....WW..", "....WWWW...." },
};
static const struct pixmap radio_pm[2] = { { 12, 12, radio_rows[0] }, { 12, 12, radio_rows[1] } };

static rect_t swatch_rect(rect_t c, int i) { return R(c.x + 20 + i * 44, c.y + 34, 36, 26); }
static rect_t radio_rect(rect_t c, int i) { return R(c.x + 20, c.y + 104 + i * 22, 220, 18); }
static rect_t preview_rect(rect_t c) { return R(c.x + c.w - 196, c.y + 98, 176, 132); }

void panel_draw(rect_t r)
{
    draw_window_frame(r, "Desktop Settings");
    rect_t c = window_content(r);
    gfx_text(c.x + 20, c.y + 12, "Desktop colour", C_BLACK);
    for (int i = 0; i < (int)ARRAY_SIZE(swatches); i++) {
        rect_t s = swatch_rect(c, i);
        bool on = swatches[i] == desk_color;
        gfx_fill(s, swatches[i]);
        gfx_frame(s, C_BLACK);
        if (on) {
            gfx_frame(R(s.x - 3, s.y - 3, s.w + 6, s.h + 6), C_BLACK);
            gfx_frame(R(s.x - 2, s.y - 2, s.w + 4, s.h + 4), C_BLACK);
        }
    }
    gfx_hline(c.x + 16, c.y + 74, c.w - 32, C_PLAT_DK);
    gfx_text(c.x + 20, c.y + 82, "Desktop picture", C_BLACK);
    for (int i = 0; i < 3; i++) {
        rect_t rr = radio_rect(c, i);
        bool enabled = i == PIC_NONE || pic;
        gfx_pixmap(rr.x, rr.y + 2, &radio_pm[mode == (enum pic_mode)i]);
        gfx_text(rr.x + 20, rr.y + 2, mode_labels[i], enabled ? C_BLACK : C_DISABLED);
    }
    char l[120];
    if (pic)
        ksnprintf(l, sizeof l, "Picture: %s (%d x %d)", pic_path, pw, ph);
    else
        ksnprintf(l, sizeof l, "No picture. Open a .bmp file and click");
    draw_text_clipped(c.x + 20, c.y + 178, l, c.w - 240, C_SHADOW);
    if (!pic)
        gfx_text(c.x + 20, c.y + 194, "\"Use as Desktop Picture\".", C_SHADOW);

    /* Miniature screen preview. */
    rect_t p = preview_rect(c);
    gfx_fill(R(p.x - 6, p.y - 6, p.w + 12, p.h + 18), C_PLAT);
    gfx_bevel(R(p.x - 6, p.y - 6, p.w + 12, p.h + 18), C_WHITE, C_PLAT_DK);
    rect_t full = R(0, MENU_H, screen.w, screen.h - MENU_H);
    uint32_t *row = kmalloc((size_t)p.w * 4);
    if (row) {
        for (int y = 0; y < p.h; y++) {
            int sy = y < 3 ? -1 : full.y + (y - 3) * full.h / (p.h - 3);
            for (int x = 0; x < p.w; x++)
                row[x] = sy < 0 ? C_PLAT : desk_pixel(full, x * full.w / p.w, sy);
            gfx_blit(p.x, p.y + y, p.w, 1, row, p.w);
        }
        kfree(row);
    }
    gfx_frame(R(p.x - 1, p.y - 1, p.w + 2, p.h + 2), C_BLACK);

    gfx_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    gfx_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    if (!status[0]) {
        struct vfs_volume *v = vfs_volume(0);
        if (!v)
            ksnprintf(status, sizeof status, "No boot volume: changes last until restart.");
        else
            ksnprintf(status, sizeof status, "Changes are saved to %s (%s).", v->name,
                      v->writable ? "writable" : "read-only, so they won't be kept");
        status_col = C_SHADOW;
    }
    gfx_text(c.x + 8, c.y + c.h - 16, status, status_col);
}

bool panel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int i = 0; i < (int)ARRAY_SIZE(swatches); i++)
        if (rect_contains(swatch_rect(c, i), x, y) && desk_color != swatches[i]) {
            desk_color = swatches[i];
            if (mode == PIC_TILE)       /* a tiled picture would hide the colour */
                mode = PIC_NONE;
            save();
            return true;
        }
    for (int i = 0; i < 3; i++)
        if (rect_contains(radio_rect(c, i), x, y) && (i == PIC_NONE || pic) && mode != (enum pic_mode)i) {
            mode = (enum pic_mode)i;
            save();
            return true;
        }
    return false;
}
