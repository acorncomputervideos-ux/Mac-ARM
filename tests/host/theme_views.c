/* Pictures of every theme, drawn by the real Window, Menu and Control
 * Managers over the theme's own desktop picture:
 *
 *   theme_views ROM.rsrc System.rsrc PICTURES OUT WIDTH HEIGHT [THEME]
 *
 * PICTURES/<name>.ppm are the desktop pictures, WIDTH x HEIGHT; OUT/<nn>.ppm
 * come out. tools/themeviews.py makes the small pictures in Appearance of
 * them. Original code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/controls.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"
#include "toolbox/menus.h"
#include "toolbox/theme.h"
#include "ui/shadows.h"
#include "ui/glass.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
static uint64_t now(void) { return 0; }
static void nowait(uint64_t t) { (void)t; }

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    return fseek(ctx, off, SEEK_SET) || fread(buf, 1, n, ctx) != n ? -1 : 0;
}
static void open_file(const char *path)
{
    static struct res_io io[2];
    static int n;
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    io[n] = (struct res_io){ fread_at, NULL, f, (uint32_t)ftell(f), NULL };
    OpenResFileWith(&io[n++], path);
}

static int W, H;
static uint8_t *desk;
static Ptr screen;
static void paint(const Rect *r, void *ctx)
{
    (void)ctx;
    for (int y = MAX(r->top, 0); y < MIN(r->bottom, H); y++)
        for (int x = MAX(r->left, 0); x < MIN(r->right, W); x++) {
            const uint8_t *p = desk + (y * W + x) * 3;
            wr32(screen + (uint32_t)(y * W + x) * 4, (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
        }
}
static void paint_desk(RgnHandle r) { qd_rgn_rects(r, paint, NULL); }
static void nothing(void) { }

static void desktop_of(const struct theme *t, const char *dir)
{
    char path[600];
    if (t->picture[0] == '=' || t->picture[0] == '#') {
        uint32_t c = (uint32_t)strtoul(t->picture + 1, NULL, 16);
        for (int i = 0; i < W * H; i++) {
            bool dot = t->picture[0] == '#' ? (i / W + i % W) & 1 : !(i / W % 4) && !(i % W % 4);
            uint32_t v = dot ? theme_mix(c, 0xffffff, 60) : c;
            desk[i * 3] = (uint8_t)(v >> 16), desk[i * 3 + 1] = (uint8_t)(v >> 8), desk[i * 3 + 2] = (uint8_t)v;
        }
        return;
    }
    snprintf(path, sizeof path, "%s/%s.ppm", dir, t->picture);
    FILE *f = fopen(path, "rb");
    int w, h;
    if (!f || fscanf(f, "P6 %d %d 255", &w, &h) != 2 || w != W || h != H) { printf("%s?\n", path); exit(1); }
    fgetc(f);
    if (!fread(desk, 3, (size_t)(W * H), f)) exit(1);
    fclose(f);
}

/* what shines through frosted glass: the desktop, much blurred */
static void glass_of(void)
{
    static uint32_t *g;
    qd_glass = NULL;
    if (!PORCELAIN || (!g && !(g = malloc((size_t)(W * H) * 4))))
        return;
    for (int i = 0; i < W * H; i++)
        g[i] = (uint32_t)desk[i * 3] << 16 | (uint32_t)desk[i * 3 + 1] << 8 | desk[i * 3 + 2];
    if (glass_make(g, g, W, W, H, 8, GLASS_TINT, GLASS_MORE))
        qd_glass = g, qd_glass_w = W;
}

static void say(int x, int y, const char *s, uint32_t c, int face)
{
    uint8_t p[100];
    p[0] = (uint8_t)strlen(s);
    memcpy(p + 1, s, p[0]);
    RGBColor k = { (uint16_t)((c >> 16) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&k);
    TextFont(systemFont);
    TextSize(12);
    TextFace((int16_t)face);
    MoveTo((int16_t)x, (int16_t)y);
    DrawString(p);
}
static void area(int l, int t, int r, int b, uint32_t c)
{
    Rect q = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    RGBColor k = { (uint16_t)((c >> 16) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) };
    RGBForeColor(&k);
    PaintRect(&q);
}

static ControlHandle add(WindowPtr w, int l, int t, int r, int b, const char *title, int v, int max, int proc)
{
    uint8_t p[100];
    p[0] = (uint8_t)strlen(title);
    memcpy(p + 1, title, p[0]);
    Rect q = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    return NewControl(w, &q, p, true, (int16_t)v, 0, (int16_t)max, (int16_t)proc, 0);
}

/* small: what Appearance shows; else everything there is */
static void scene(const struct theme *t, bool small)
{
    uint8_t name[40];
    name[0] = (uint8_t)strlen(t->name);
    memcpy(name + 1, t->name, name[0]);
    static WindowPtr back, w;
    Rect a = { 60, 300, 260, 600 }, b;
    if (!small) {
        back = NewCWindow(0, &a, (const uint8_t *)"\x06" "Behind", true, zoomDocProc, kFirstWindowOfClass, true, 0);
        SetPort(back);
        area(0, 0, 300, 200, 0xffffff);
    }
    b = small ? (Rect){ 50, 26, 162, 238 } : (Rect){ 90, 40, 330, 400 };
    w = NewCWindow(0, &b, name, true, zoomDocProc, kFirstWindowOfClass, true, 0);
    SetPort(w);
    int ww = b.right - b.left, hh = b.bottom - b.top, list = small ? 74 : 110;
    area(0, 0, ww, hh, C_PLAT);
    area(0, 0, ww - 15, list, 0xffffff);
    const char *rows[] = { "Documents", "Applications", "Music", "Pictures", "Games", "Letters" };
    for (int i = 0; i < list / 18; i++) {
        if (i == 1)
            area(0, i * 18, ww - 15, i * 18 + 18, C_HILITE);
        say(14, i * 18 + 14, rows[i], i == 1 ? 0xffffff : 0x202020, 0);
    }
    RGBColor bk = { (uint16_t)((C_PLAT >> 16) * 257), (uint16_t)((C_PLAT >> 8 & 255) * 257), (uint16_t)((C_PLAT & 255) * 257) };
    RGBBackColor(&bk);
    ControlHandle s = add(w, ww - 15, -1, ww + 1, list, "", 25, 100, scrollBarProc);
    DrawControls(w);
    (void)s;
    ControlHandle d = add(w, ww - 92, hh - 34, ww - 14, hh - 12, small ? "OK" : "Save", 0, 1, pushButProc);
    uint8_t yes = 1;
    SetControlData(d, 0, kControlPushButtonDefaultTag, 1, &yes);
    add(w, ww - 186, hh - 34, ww - 108, hh - 12, "Cancel", 0, 1, pushButProc);
    if (!small) {
        add(w, 14, 126, 150, 144, "Smooth text", 1, 1, checkBoxProc);
        add(w, 14, 146, 150, 164, "Something else", 0, 1, checkBoxProc);
        add(w, 160, 126, 300, 144, "This one", 1, 1, radioButProc);
        add(w, 160, 146, 300, 164, "That one", 0, 1, radioButProc);
        add(w, 14, 178, 200, 191, "", 60, 100, 80);
        ControlHandle o = add(w, 14, hh - 34, 100, hh - 12, "Off", 0, 1, pushButProc);
        HiliteControl(o, 255);
    }
    DrawControls(w);
}

int main(int argc, char **argv)
{
    if (argc < 7) return 2;
    W = atoi(argv[5]);
    H = atoi(argv[6]);
    desk = malloc((size_t)(W * H * 3));
    uint32_t size = 24u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 256);
    open_file(argv[1]);
    open_file(argv[2]);
    screen = NewPtrClear((Size)(W * H * 4));
    qd_init_screen(screen, W, H, W * 4);
    InitGraf(NewPtrClear(256) + 200);
    em_hooks = (struct em_hooks){ .wait = nowait, .now_us = now };
    Rect sb = { 0, 0, (int16_t)H, (int16_t)W };
    em_init(&sb, (Point){ 200, 300 });
    wm_hooks.paint_desk = paint_desk;
    wm_hooks.arranged = nothing;
    InitWindows();
    InitMenus();
    static const char *const bars[] = { "File", "Edit", "View", "Special" };
    for (int i = 0; i < 4; i++) {
        uint8_t p[20];
        p[0] = (uint8_t)strlen(bars[i]);
        memcpy(p + 1, bars[i], p[0]);
        InsertMenu(NewMenu((int16_t)(i + 1), p), 0);
    }
    uint8_t *map = calloc(1, (size_t)(W * H));
    int16_t *lo = calloc((size_t)H, 2), *hi = calloc((size_t)H, 2);
    for (int i = 0; i < theme_count(); i++) {
        if (argc > 7 && strcmp(argv[7], theme_at(i)->name))
            continue;
        theme_choose(theme_at(i)->name);
        desktop_of(theme_at(i), argv[3]);
        glass_of();
        PaintOne(0, GetGrayRgn());
        DrawMenuBar();
        scene(theme_at(i), W < 400);
        shadow_map(map, lo, hi, W, H, 20);
        char path[600];
        snprintf(path, sizeof path, "%s/%02d.ppm", argv[4], i);
        FILE *f = fopen(path, "wb");
        fprintf(f, "P6 %d %d 255\n", W, H);
        for (int k = 0; k < W * H; k++) {
            uint32_t v = rd32(screen + (uint32_t)k * 4), a = 256u - map[k];
            fputc((int)((v >> 16 & 255) * a >> 8), f), fputc((int)((v >> 8 & 255) * a >> 8), f), fputc((int)((v & 255) * a >> 8), f);
        }
        fclose(f);
        while (wm_first_window())
            DisposeWindow(wm_first_window());
    }
    return 0;
}
