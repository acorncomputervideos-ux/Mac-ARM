/*
 * Desktop appearance (colour, pattern, picture) and the "Desktop Settings"
 * control panel. Settings live in /boot/ninefold/settings.txt:
 *
 *   desktop.color = 6670b4              RRGGBB
 *   desktop.picture = ninefold/Desktop Pictures/Ninefold.jpg
 *                         (relative to /boot, or a full path like /VOL/x.bmp;
 *                          a BMP or a JPEG)
 *   desktop.picture.mode = fill | tile | center | none | living (living.h)
 *   desktop.pattern = dots | checks     drawn in that colour and a darker one
 *
 * "fill" scales the picture to cover the whole screen (cropping what
 * doesn't fit), with bilinear filtering, once; drawing then copies.
 */
#include "ui/wm.h"
#include "ui/hdmitext.h"
#include "ui/living.h"
#include "ui/glass.h"
#include "toolbox/quickdraw.h"
#include "toolbox/theme.h"
#include "ui/sky.h"
#include "ui/weather.h"
#include "ui/uidraw.h"
#include "gfx/image.h"
#include "errors.h"
#include "fb.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"

#define DEFAULT_COLOR 0x6670b4

enum pic_mode { PIC_NONE, PIC_TILE, PIC_CENTER, PIC_FILL, PIC_LIVE, N_MODES };
_Static_assert(N_MODES == PANEL_MODES, "the Desktop Settings radio buttons");
static const char *const mode_keys[] = { "none", "tile", "center", "fill", "living" };
static const char *const mode_labels[] = { "No picture (pattern only)", "Tile picture", "Centre picture",
                                           "Fill screen", "Living Desktop" };

static color_t desk_color = DEFAULT_COLOR;
static enum pic_mode mode = PIC_NONE;
static uint32_t *pic;
static int pw, ph;
static uint32_t *fillpx;        /* the picture scaled to cover the screen */
static int fw, fh;
static char pic_path[256];
static char status[100];
static color_t status_col;

static const uint8_t patterns[2][8] = { { 0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00 }, { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55 } };
static bool checks;             /* desktop.pattern (0.90) */
#define desk_pattern (patterns[checks])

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
    uint32_t k = checks ? 5 : 7;
    uint32_t r = (c >> 16 & 0xff) * k / 8, g = (c >> 8 & 0xff) * k / 8, b = (c & 0xff) * k / 8;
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
    r = image_decode(data, len, &px, &w, &h);
    kfree(data);
    if (r)
        return r;
    kfree(pic);
    if (fillpx != pic)
        kfree(fillpx);
    fillpx = NULL;
    pic = px;
    pw = w;
    ph = h;
    ksnprintf(pic_path, sizeof pic_path, "%s", path);
    return 0;
}

void appearance_load(void)
{
    desk_color = settings_get_hex("desktop.color", DEFAULT_COLOR) & 0xffffff;
    checks = !strcmp(settings_get("desktop.pattern", "dots"), "checks");
    const char *m = settings_get("desktop.picture.mode", "none");
    mode = PIC_NONE;
    for (int i = 0; i < N_MODES; i++)
        if (!strcmp(m, mode_keys[i]))
            mode = (enum pic_mode)i;
}

/* The picture, once the theme has had its say: one of its own may take its place (2.3). */
void appearance_load_picture(void)
{
    const char *p = settings_get("desktop.picture", "");
    if (p[0] && !pic) {
        int r = load_picture(p);
        kprintf("desktop: picture %s: %s", p, r ? vfs_strerror(r) : "ok");
        if (!r)
            kprintf(" (%dx%d, %s)", pw, ph, mode_keys[mode]);
        kprintf("\n");
    }
}

static bool for_now;            /* the look changes with the sun: nothing of it is kept */
static void save(void)
{
    char v[16];
    if (for_now)
        return;
    ksnprintf(v, sizeof v, "%06x", desk_color);
    settings_set("desktop.color", v);
    settings_set("desktop.pattern", checks ? "checks" : "dots");
    settings_set("desktop.picture.mode", mode_keys[mode]);
    if (pic_path[0])
        settings_set("desktop.picture", pic_path);
    int r = settings_save();
    if (!r) {
        struct vfs_volume *vol = vfs_volume(0);
        ksnprintf(status, sizeof status, "Saved on %s.", vol ? vol->name : "boot");
        status_col = C_BLACK;
    } else {
        ksnprintf(status, sizeof status, r == E_RDONLY ? "The disk is locked, so this lasts until you restart." : "This could not be saved.");
        status_col = C_ERROR;
    }
}

const char *appearance_picture(void) { return pic && mode != PIC_NONE && mode != PIC_LIVE ? pic_path : ""; }
bool appearance_living(void) { return mode == PIC_LIVE; }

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
    mode = (pw <= 256 && ph <= 256) ? PIC_TILE : PIC_FILL;   /* small ones tile */
    save();
    ksnprintf(m, sizeof m, "Desktop picture set. %s", status);
    *msg = m;
    return true;
}

/* A theme's picture: ninefold/Desktop Pictures/<name>.jpg on the boot
 * volume, filling the screen. true: the desktop changed. */
bool appearance_theme_picture(const char *name)
{
    if (!name || !name[0] || mode == PIC_LIVE)          /* (the Living Desktop goes with every theme) */
        return false;
    if (name[0] == '=' || name[0] == '#') {  /* a colour and a pattern, no picture */
        uint32_t v = 0;
        for (int i = 1; i < 7 && name[i]; i++)
            v = v << 4 | (uint32_t)(name[i] <= '9' ? name[i] - '0' : (name[i] | 32) - 'a' + 10);
        desk_color = v;
        checks = name[0] == '#';
        mode = PIC_NONE;
        save();
        return true;
    }
    char rel[200];
    ksnprintf(rel, sizeof rel, "%s/%s.jpg", DESKTOP_PICTURES, name);
    if (pic && mode == PIC_FILL && !strcmp(pic_path, rel))
        return false;
    int r = load_picture(rel);
    kprintf("desktop: theme picture %s: %s\n", rel, r ? vfs_strerror(r) : "ok");
    if (r)
        return false;
    mode = PIC_FILL;
    save();
    return true;
}

void appearance_theme_picture_now(const char *name)
{
    for_now = true;
    appearance_theme_picture(name);
    for_now = false;
}

/* ---- drawing the desktop ------------------------------------------------------ */
/* Scale the picture to cover screen.w x screen.h, centred, cropping the
 * overflow: bilinear, 16.16 fixed point. A picture the size of the
 * screen is used as it is. */
static bool make_fill(void)
{
    if (!pic)
        return false;
    if (fillpx && fw == screen.w && fh == screen.h)
        return true;
    if (fillpx != pic)
        kfree(fillpx);
    fillpx = NULL;
    fw = screen.w;
    fh = screen.h;
    if (pw == fw && ph == fh) {
        fillpx = pic;
        return true;
    }
    uint32_t *out = kmalloc((size_t)fw * (size_t)fh * 4);
    if (!out)
        return false;
    /* scale = max(fw/pw, fh/ph); step = 1/scale in 16.16 */
    uint64_t step = (uint64_t)fw * (uint64_t)ph >= (uint64_t)fh * (uint64_t)pw
                        ? ((uint64_t)pw << 16) / (uint64_t)fw
                        : ((uint64_t)ph << 16) / (uint64_t)fh;
    /* source position of output pixel centre x: (x + 0.5) * step - 0.5 + offset,
     * where offset centres the crop */
    int64_t ox = (((int64_t)pw << 16) - (int64_t)step * fw) / 2;
    int64_t oy = (((int64_t)ph << 16) - (int64_t)step * fh) / 2;
    for (int y = 0; y < fh; y++) {
        int64_t sy = oy + (int64_t)step * y + (int64_t)step / 2 - 0x8000;
        if (sy < 0)
            sy = 0;
        int y0 = (int)(sy >> 16), y1 = MIN(y0 + 1, ph - 1);
        uint32_t wy = (uint32_t)(sy & 0xffff) >> 8;     /* 0..255 */
        if (y0 >= ph)
            y0 = y1 = ph - 1;
        const uint32_t *r0 = pic + (size_t)y0 * (size_t)pw, *r1 = pic + (size_t)y1 * (size_t)pw;
        uint32_t *o = out + (size_t)y * (size_t)fw;
        for (int x = 0; x < fw; x++) {
            int64_t sx = ox + (int64_t)step * x + (int64_t)step / 2 - 0x8000;
            if (sx < 0)
                sx = 0;
            int x0 = (int)(sx >> 16), x1 = MIN(x0 + 1, pw - 1);
            uint32_t wx = (uint32_t)(sx & 0xffff) >> 8;
            if (x0 >= pw)
                x0 = x1 = pw - 1;
            uint32_t a = r0[x0], b = r0[x1], c = r1[x0], d = r1[x1], v = 0;
            for (int sh = 0; sh < 24; sh += 8) {
                uint32_t top = ((a >> sh & 0xff) * (256 - wx) + (b >> sh & 0xff) * wx);
                uint32_t bot = ((c >> sh & 0xff) * (256 - wx) + (d >> sh & 0xff) * wx);
                v |= ((top * (256 - wy) + bot * wy + 32768) >> 16) << sh;
            }
            o[x] = v;
        }
    }
    fillpx = out;
    return true;
}

static color_t desk_pixel(rect_t r, int x, int y)
{
    if (mode == PIC_LIVE) {
        const uint32_t *p = living_pixels();
        if (p && x >= 0 && y >= 0 && x < screen.w && y < screen.h)
            return p[(size_t)y * (size_t)screen.w + (size_t)x];
    }
    if (mode == PIC_FILL && make_fill() && x >= 0 && y >= 0 && x < fw && y < fh)
        return fillpx[(size_t)y * (size_t)fw + (size_t)x];
    if (pic && mode == PIC_TILE)
        return pic[(size_t)((y - r.y) % ph) * (size_t)pw + (size_t)((x - r.x) % pw)];
    if (pic && mode == PIC_CENTER) {
        int ox = r.x + (r.w - pw) / 2, oy = r.y + (r.h - ph) / 2;
        if (x >= ox && y >= oy && x < ox + pw && y < oy + ph)
            return pic[(size_t)(y - oy) * (size_t)pw + (size_t)(x - ox)];
    }
    return (desk_pattern[y & 7] >> (7 - (x & 7)) & 1) ? darker(desk_color) : desk_color;
}

void appearance_small(bool living, uint32_t *px, int w, int h)
{
    static struct sky *s;
    if (living && (s || (s = sky_new(w, h)))) {
        struct sky_when t;
        living_now(&t);
        sky_begin(s, &t);
        sky_more(s, px, h);
        return;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            px[y * w + x] = (desk_pattern[y & 7] >> (7 - (x & 7)) & 1) ? darker(desk_color) : desk_color;
}

/* What paper looks like at each place of the screen where the look has
 * frosted glass (2.0): the desktop's picture, blurred and tinted. Made
 * again when the picture, the look or the screen is another one. */
void appearance_glass(void)
{
    static uint32_t *glass;
    static struct { const uint32_t *px; int w, h, mode; uint32_t colour, tint; char path[sizeof pic_path]; } was, now;
    if (!PORCELAIN) {
        qd_glass = NULL;
        return;
    }
    memset(&now, 0, sizeof now);
    now.w = screen.w, now.h = screen.h, now.mode = mode, now.colour = desk_color, now.tint = GLASS_TINT;
    if (mode == PIC_LIVE)
        now.px = living_pixels();
    else if (mode == PIC_FILL && make_fill())
        now.px = fillpx;
    if (mode != PIC_NONE && mode != PIC_LIVE)
        memcpy(now.path, pic_path, sizeof now.path);
    if (glass && !memcmp(&was, &now, sizeof now)) {
        qd_glass = glass;
        return;
    }
    if (glass && (was.w != now.w || was.h != now.h)) {
        qd_glass = NULL;
        kfree(glass);
        glass = NULL;
    }
    if (!glass && !(glass = kmalloc((size_t)screen.w * (size_t)screen.h * 4))) {
        qd_glass = NULL;
        return;
    }
    const uint32_t *px = now.px;
    if (!px) {
        rect_t r = R(0, 0, screen.w, screen.h);
        for (int y = 0; y < r.h; y++)
            for (int x = 0; x < r.w; x++)
                glass[y * r.w + x] = desk_pixel(r, x, y) & 0xffffff;
        px = glass;
    }
    bool ok = glass_make(glass, px, screen.w, screen.w, screen.h, 12, GLASS_TINT, GLASS_MORE);
    was = now;
    qd_glass = ok ? glass : NULL;
    qd_glass_w = screen.w;
}

void appearance_draw(rect_t r)
{
    appearance_glass();
    if (mode == PIC_LIVE) {
        const uint32_t *p = living_pixels();
        if (p) {
            gfx_blit(r.x, r.y, r.w, r.h, p + (size_t)r.y * (size_t)screen.w + (size_t)r.x, screen.w);
            living_drops(r);
            return;
        }
    } else {
        living_stop();
    }
    if (mode == PIC_FILL && make_fill() && r.x >= 0 && r.y >= 0 && r.x + r.w <= fw && r.y + r.h <= fh) {
        gfx_blit(r.x, r.y, r.w, r.h, fillpx + (size_t)r.y * (size_t)fw + (size_t)r.x, fw);
        return;
    }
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

/* ---- screen size: the framebuffer_width/height lines of /boot/config.txt ------- */
#define CONFIG_PATH "/boot/config.txt"
static const uint16_t sizes[][2] = {
    { 1024, 768 }, { 1280, 720 }, { 1280, 1024 }, { 1440, 900 }, { 1680, 1050 }, { 1920, 1080 }, { 0, 0 },
};
static int cur_size = -2;       /* -2 not read yet, -1 something else */

static bool line_key(const char *l, const char *e, const char *key, uint32_t *val)
{
    size_t n = strlen(key);
    if ((size_t)(e - l) <= n || memcmp(l, key, n) != 0 || l[n] != '=')
        return false;
    uint32_t v = 0;
    for (l += n + 1; l < e && *l >= '0' && *l <= '9'; l++)
        v = v * 10 + (uint32_t)(*l - '0');
    *val = v;
    return true;
}

static void read_size(void)
{
    char *buf = NULL;
    uint32_t len = 0, w = 0, h = 0;
    cur_size = -1;
    if (vfs_read_file(CONFIG_PATH, (void **)&buf, &len, 64 * 1024))
        return;
    for (uint32_t i = 0; i < len;) {
        uint32_t j = i;
        while (j < len && buf[j] != '\n')
            j++;
        line_key(buf + i, buf + j, "framebuffer_width", &w);
        line_key(buf + i, buf + j, "framebuffer_height", &h);
        i = j + 1;
    }
    kfree(buf);
    for (int k = 0; k < (int)ARRAY_SIZE(sizes); k++)
        if (sizes[k][0] == w && sizes[k][1] == h)
            cur_size = k;
}

/* Rewrites config.txt with the chosen size, keeping every other line. */
static int write_size(int k)
{
    char *buf = NULL;
    uint32_t len = 0, w = 0;
    int r = vfs_read_file(CONFIG_PATH, (void **)&buf, &len, 64 * 1024);
    if (r)
        return r;
    char *out = kmalloc(len + 96);
    if (!out) {
        kfree(buf);
        return E_NOMEM;
    }
    uint32_t n = 0;
    bool done = false;
    for (uint32_t i = 0; i < len;) {
        uint32_t j = i;
        while (j < len && buf[j] != '\n')
            j++;
        if (line_key(buf + i, buf + j, "framebuffer_width", &w) ||
            line_key(buf + i, buf + j, "framebuffer_height", &w)) {
            if (!done && sizes[k][0])
                n += (uint32_t)ksnprintf(out + n, 96, "framebuffer_width=%u\nframebuffer_height=%u\n",
                                         sizes[k][0], sizes[k][1]);
            done = true;
        } else {
            memcpy(out + n, buf + i, (j < len ? j + 1 : j) - i);
            n += (j < len ? j + 1 : j) - i;
        }
        i = j + 1;
    }
    if (!done && sizes[k][0])
        n += (uint32_t)ksnprintf(out + n, 96, "%s[all]\nframebuffer_width=%u\nframebuffer_height=%u\n",
                                 n && out[n - 1] != '\n' ? "\n" : "", sizes[k][0], sizes[k][1]);
    r = vfs_write_file(CONFIG_PATH, out, n);
    kfree(out);
    kfree(buf);
    kprintf("panel: screen size %ux%u: %s\n", sizes[k][0], sizes[k][1], r ? vfs_strerror(r) : "ok");
    return r;
}

/* ---- control panel ------------------------------------------------------------- */
static rect_t size_rect(rect_t c) { return R(c.x + 120, c.y + c.h - 90, 190, 22); }
static rect_t rate_rect(rect_t c) { return R(c.x + 120, c.y + c.h - 60, 190, 22); }

/* The screen size's pop-up menu (0.996): the desktop puts it up. */
rect_t panel_size_rect(rect_t r) { return size_rect(window_content(r)); }
int panel_sizes(void) { return (int)ARRAY_SIZE(sizes); }
int panel_size(void) { return cur_size; }

const char *panel_size_name(int i, char *b, int cap)
{
    if (i < 0 || i >= (int)ARRAY_SIZE(sizes))
        ksnprintf(b, (size_t)cap, "Other");
    else if (sizes[i][0])
        ksnprintf(b, (size_t)cap, "%u x %u", sizes[i][0], sizes[i][1]);
    else
        ksnprintf(b, (size_t)cap, "The monitor's own");
    return b;
}

void panel_set_size(int i)
{
    if (i < 0 || i >= (int)ARRAY_SIZE(sizes) || i == cur_size)
        return;
    int r = write_size(i);
    if (!r) {
        cur_size = i;
        ksnprintf(status, sizeof status, "The new screen size is used when you restart.");
        status_col = C_BLACK;
    } else {
        ksnprintf(status, sizeof status, r == E_RDONLY ? "The screen size can't be changed, because the disk is locked."
                                                       : "The screen size could not be saved.");
        status_col = C_ERROR;
    }
}

/* ---- the refresh rate: what the firmware sends to the display (1.7.2) ----
 * A 4K television is sent 4K, and that only 30 times a second. A signal
 * that it can't show would leave a black screen and no way back, so a new
 * one is on trial: the config.txt from before is kept, and is put back
 * unless somebody says in time that they can see the picture, or if the
 * computer was switched off before they did. */
#define CONFIG_BEFORE "/boot/ninefold/config.before"
static int cur_rate = -2;                       /* as cur_size */
static bool trial_seen;                         /* the one that is running now is on trial */

static void read_rate(void)
{
    char *buf = NULL;
    uint32_t len = 0;
    cur_rate = -1;
    if (vfs_read_file(CONFIG_PATH, (void **)&buf, &len, 64 * 1024))
        return;
    cur_rate = hdmi_rate_of(buf, len);
    kfree(buf);
}

rect_t panel_rate_rect(rect_t r) { return rate_rect(window_content(r)); }
int panel_rates(void) { return HDMI_RATES; }
int panel_rate(void) { return cur_rate; }
const char *panel_rate_name(int i, char *b, int cap)
{
    if (i < 0 || i >= HDMI_RATES)
        ksnprintf(b, (size_t)cap, "Other");
    else if (!i)
        ksnprintf(b, (size_t)cap, "Automatic");
    else
        ksnprintf(b, (size_t)cap, "%u Hz (%u x %u)", hdmi_rates[i].hz, hdmi_rates[i].w, hdmi_rates[i].h);
    return b;
}

static int write_rate(int k)
{
    char *buf = NULL;
    uint32_t len = 0;
    int r = vfs_read_file(CONFIG_PATH, (void **)&buf, &len, 64 * 1024);
    if (r)
        return r;
    if (!settings_get("display.trial", "")[0])  /* else the one kept is older, and known to work */
        r = vfs_write_file(CONFIG_BEFORE, buf, len);
    char *out = r ? NULL : kmalloc(len + 160);
    if (!r && !out)
        r = E_NOMEM;
    if (!r) {
        settings_set("display.trial", "next");
        r = settings_save();
    }
    if (!r)
        r = vfs_write_file(CONFIG_PATH, out, hdmi_rate_put(buf, len, k, out));
    kfree(out);
    kfree(buf);
    kprintf("panel: display signal %u/%u: %s\n", hdmi_rates[k].group, hdmi_rates[k].mode, r ? vfs_strerror(r) : "ok");
    return r;
}

void panel_set_rate(int i)
{
    if (i < 0 || i >= HDMI_RATES || i == cur_rate)
        return;
    int r = write_rate(i);
    if (!r) {
        cur_rate = i;
        ksnprintf(status, sizeof status, "Restart to try it. If there is no picture, wait: it goes back by itself.");
        status_col = C_BLACK;
    } else {
        ksnprintf(status, sizeof status, r == E_RDONLY ? "The refresh rate can't be changed, because the disk is locked."
                                                       : "The refresh rate could not be saved.");
        status_col = C_ERROR;
    }
}

static bool put_back(void)
{
    void *buf = NULL;
    uint32_t len = 0;
    int r = vfs_read_file(CONFIG_BEFORE, &buf, &len, 64 * 1024);
    if (!r)
        r = len ? vfs_write_file(CONFIG_PATH, buf, len) : E_INVAL;
    kfree(buf);
    kprintf("panel: display signal put back: %s\n", r ? vfs_strerror(r) : "ok");
    cur_rate = cur_size = -2;
    return !r;
}

int panel_trial(void)
{
    const char *t = settings_get("display.trial", "");
    if (!t[0])
        return TRIAL_NONE;
    if (!strcmp(t, "next")) {
        settings_set("display.trial", "now");
        if (!settings_save()) {
            trial_seen = true;
            return TRIAL_ASK;
        }
    }
    settings_set("display.trial", "");          /* it was switched off with nobody having answered */
    settings_save();
    return put_back() ? TRIAL_BACK : TRIAL_NONE;
}

bool panel_trial_over(bool keep)
{
    if (!trial_seen)
        return true;
    trial_seen = false;
    settings_set("display.trial", "");
    settings_save();
    return keep || !put_back();
}

static rect_t swatch_rect(rect_t c, int i) { return R(c.x + 20 + i * 44, c.y + 34, 36, 26); }
static rect_t radio_rect(rect_t c, int i) { return R(c.x + 20, c.y + 104 + i * 22, 220, 18); }
static rect_t preview_rect(rect_t c) { return R(c.x + c.w - 196, c.y + 98, 176, 132); }

void panel_draw(rect_t r)
{
    draw_panel_frame(r, "Desktop Settings");
    rect_t c = window_content(r);
    ui_text(c.x + 20, c.y + 12, "Desktop colour", C_BLACK);
    for (int i = 0; i < (int)ARRAY_SIZE(swatches); i++) {
        rect_t s = swatch_rect(c, i);
        bool on = swatches[i] == desk_color;
        ui_fill(s, swatches[i]);
        ui_frame(s, C_BLACK);
        if (on) {
            ui_frame(R(s.x - 3, s.y - 3, s.w + 6, s.h + 6), C_BLACK);
            ui_frame(R(s.x - 2, s.y - 2, s.w + 4, s.h + 4), C_BLACK);
        }
    }
    ui_rule(c.x + 16, c.y + 74, c.w - 32);
    ui_text(c.x + 20, c.y + 82, "Desktop picture", C_BLACK);
    /* the three radio buttons are Control Manager controls, drawn by the shell */
    char l[120];
    const char *base = pic_path;
    for (const char *q = pic_path; *q; q++)
        if (*q == '/')
            base = q + 1;
    if (pic)
        ksnprintf(l, sizeof l, "Picture: %s (%d x %d)", base, pw, ph);
    else
        ksnprintf(l, sizeof l, "No picture. Open a picture file and click");
    ui_text_clipped(c.x + 20, c.y + 222, l, c.w - 240, C_SHADOW);
    if (!pic)
        ui_text(c.x + 20, c.y + 238, "\"Use as Desktop Picture\".", C_SHADOW);

    /* Miniature screen preview. */
    rect_t p = preview_rect(c);
    ui_fill(R(p.x - 6, p.y - 6, p.w + 12, p.h + 18), C_PLAT);
    ui_bevel(R(p.x - 6, p.y - 6, p.w + 12, p.h + 18), C_WHITE, C_PLAT_DK);
    rect_t full = R(0, MENU_H, screen.w, screen.h - MENU_H);
    uint32_t *row = kmalloc((size_t)p.w * 4);
    if (row) {
        for (int y = 0; y < p.h; y++) {
            int sy = y < 3 ? -1 : full.y + (y - 3) * full.h / (p.h - 3);
            for (int x = 0; x < p.w; x++)
                row[x] = sy < 0 ? C_PLAT : desk_pixel(full, x * full.w / p.w, sy);
            ui_blit(p.x, p.y + y, p.w, 1, row, p.w);
        }
        kfree(row);
    }
    ui_frame(R(p.x - 1, p.y - 1, p.w + 2, p.h + 2), C_BLACK);

    ui_text_clipped(c.x + 20, c.y + 266, weather_text(), c.w - 160, C_BLACK);
    ui_button(panel_weather_rect(r), "Weather\xE2\x80\xA6", false);

    if (cur_size == -2)
        read_size();
    if (cur_rate == -2)
        read_rate();
    ui_rule(c.x + 16, c.y + c.h - 106, c.w - 32);
    char cs[80], l2[32];
    ui_text(c.x + 20, size_rect(c).y + 3, "Screen size", C_BLACK);
    ui_popup(size_rect(c), panel_size_name(cur_size, l2, sizeof l2));
    ksnprintf(cs, sizeof cs, "Now %d x %d.", screen.w, screen.h);
    ui_text(size_rect(c).x + size_rect(c).w + 14, size_rect(c).y + 3, cs, C_SHADOW);
    ui_text(c.x + 20, rate_rect(c).y + 3, "Refresh rate", C_BLACK);
    ui_popup(rate_rect(c), panel_rate_name(cur_rate, l2, sizeof l2));
    if (fb_signal.w) {
        ksnprintf(cs, sizeof cs, "Now %u Hz (%u x %u).", (fb_signal.mhz + 500) / 1000, fb_signal.w, fb_signal.h);
        ui_text(rate_rect(c).x + rate_rect(c).w + 14, rate_rect(c).y + 3, cs, C_SHADOW);
    }

    ui_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    if (!status[0]) {
        struct vfs_volume *v = vfs_volume(0);
        if (!v)
            ksnprintf(status, sizeof status, "There is no start-up disk, so changes last until you restart.");
        else
            ksnprintf(status, sizeof status, v->writable ? "Changes are saved on %s." : "%s is locked, so changes last until you restart.", v->name);
        status_col = C_SHADOW;
    }
    ui_text(c.x + 8, c.y + c.h - 16, status, status_col);
}

bool panel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int i = 0; i < (int)ARRAY_SIZE(swatches); i++)
        if (rect_contains(swatch_rect(c, i), x, y) && desk_color != swatches[i]) {
            desk_color = swatches[i];
            if (mode == PIC_TILE || mode >= PIC_FILL)   /* the picture would hide the colour */
                mode = PIC_NONE;
            save();
            return true;
        }
    return false;
}

rect_t panel_radio_rect(rect_t r, int i) { return radio_rect(window_content(r), i); }
const char *panel_mode_label(int i) { return mode_labels[i]; }
int panel_mode(void) { return (int)mode; }
bool panel_mode_enabled(int i) { return i == PIC_NONE || i == PIC_LIVE || pic; }
static rect_t weather_rect(rect_t c) { return R(c.x + c.w - 120, c.y + 262, 100, 24); }
rect_t panel_weather_rect(rect_t r) { return weather_rect(window_content(r)); }

bool panel_set_mode(int i)
{
    if (i < 0 || i >= N_MODES || !panel_mode_enabled(i) || mode == (enum pic_mode)i)
        return false;
    mode = (enum pic_mode)i;
    save();
    return true;
}

void appearance_bar(int x, int w)
{
    for (int y = 1; y < MENU_H - 2; y++)                    /* above the bar's shade and edge */
        if (PORCELAIN && qd_glass)
            gfx_blit(x, y, w, 1, qd_glass + y * qd_glass_w + x, qd_glass_w);
        else
            gfx_fill(R(x, y, w, 1), theme_bar(y - 1, MENU_H - 3));
}
