/* The display (src/gfx/gfx.c): after each gfx_present() every pixel must be
 * the back buffer's, with the pet, the balloon and the pointer on top, in
 * both pixel orders, at odd widths, whatever was drawn; and small changes far
 * apart must not cost the whole screen. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __asm__                         /* the ARM instructions */
#define volatile(...)
/* A Pi's pointer thread can't be paused while it has the display (interrupts are
 * off); this computer's can, for longer than the kernel would wait. */
#define PRESENT_TRIES 0x7fffffff
#include "../../src/gfx/gfx.c"
#undef volatile

struct framebuffer fb;
struct cpu cpus[MAX_CPUS];
void *kzalloc(size_t n) { return calloc(1, n); }
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
uint64_t timer_us(void) { static uint64_t t; return t += 100; }
static char said[256];
int kprintf(const char *f, ...) { return snprintf(said, sizeof said, "%s", f); }

static uint32_t pet[60 * 50], ball[200 * 90], arrow[16 * 16];
static rect_t petr, ballr, cur;
static bool cur_shown;
static uint32_t art(void) { return rand() % 3 ? 0xff000000u | (uint32_t)(rand() & 0xffffff) : 0; }

static uint32_t want(int x, int y)
{
    uint32_t v = gfx_get_pixel(x, y);
    const struct { rect_t r; const uint32_t *px; } over[3] = { { petr, pet }, { ballr, ball }, { cur_shown ? cur : R(0, 0, 0, 0), arrow } };
    for (int i = 0; i < 3; i++)
        if (x >= over[i].r.x && y >= over[i].r.y && x < over[i].r.x + over[i].r.w && y < over[i].r.y + over[i].r.h) {
            uint32_t o = over[i].px[(y - over[i].r.y) * over[i].r.w + x - over[i].r.x];
            if (o >> 24)
                v = o & 0xffffff;
        }
    return fb.rgb ? swap_rb(v) : v;
}

static void check(const char *when, int k)
{
    for (int y = 0; y < screen.h; y++)
        for (int x = 0; x < screen.w; x++)
            if (fb.pixels[y * (int)(fb.pitch / 4) + x] != want(x, y)) {
                printf("FAILED: %s, round %d, %dx%d: pixel %d,%d is %06x, not %06x\n", when, k, screen.w, screen.h, x, y,
                       fb.pixels[y * (int)(fb.pitch / 4) + x], want(x, y));
                exit(1);
            }
}

/* The pointer's thread, moving it while another shows the screen: no
 * trace of it may be left. */
typedef unsigned long pthread_t;                /* (<pthread.h> would find the kernel's sched.h) */
int pthread_create(pthread_t *, const void *, void *(*)(void *), void *);
int pthread_join(pthread_t, void **);
static int stop_it, moves, at_x, at_y;
static void *hand(void *a)
{
    unsigned s = 5;
    (void)a;
    while (!__atomic_load_n(&stop_it, __ATOMIC_ACQUIRE)) {
        at_x = rand_r(&s) % screen.w, at_y = rand_r(&s) % screen.h;
        gfx_cursor_live(at_x, at_y);
        __atomic_add_fetch(&moves, 1, __ATOMIC_RELEASE);
        for (int i = rand_r(&s) % 3000; i; i--)
            __atomic_load_n(&stop_it, __ATOMIC_RELAXED);
    }
    return NULL;
}
static void both(int w, int h)
{
    fb = (struct framebuffer){ calloc((size_t)(w * h), 4), (uint32_t)w, (uint32_t)h, (uint32_t)w * 4, (uint32_t)(w * h) * 4, false };
    gfx_init_screen(NULL);
    petr = ballr = R(0, 0, 0, 0);
    gfx_pet_set(NULL, 0, 0, 0, 0);
    gfx_overlay_set(NULL, 0, 0, 0, 0);
    for (int i = 0; i < 256; i++)
        arrow[i] = art();
    gfx_cursor_set(arrow, 16, 16, 0, 0);
    gfx_cursor_show(true);
    for (int k = 0; k < 60; k++) {
        pthread_t t;
        stop_it = 0;
        gfx_fill(R(0, 0, w, h), (color_t)(rand() & 0xffffff));
        int before = moves;
        pthread_create(&t, NULL, hand, NULL);
        while (__atomic_load_n(&moves, __ATOMIC_ACQUIRE) == before)       /* on a busy computer it may be a while before it starts */
            ;
        for (int i = 0; i < 8; i++) {
            gfx_mark_dirty(R(rand() % w, rand() % h, rand() % w + 1, rand() % h + 1));
            gfx_present();
        }
        __atomic_store_n(&stop_it, 1, __ATOMIC_RELEASE);
        pthread_join(t, NULL);
        cur = R(at_x, at_y, 16, 16);
        cur_shown = true;
        check("the pointer from another thread", k);
    }
    free(fb.pixels);
    free(screen.px);
}

static void run(int w, int h, bool rgb)
{
    fb = (struct framebuffer){ NULL, (uint32_t)w, (uint32_t)h, (uint32_t)(w + 6) * 4, 0, rgb };
    fb.size = fb.pitch * fb.height;
    fb.pixels = aligned_alloc(64, (fb.size + 63) & ~63u);
    memset(fb.pixels, 0x5a, fb.size);
    petr = ballr = cur = R(0, 0, 0, 0);
    gfx_pet_set(NULL, 0, 0, 0, 0);
    gfx_overlay_set(NULL, 0, 0, 0, 0);
    gfx_init_screen(NULL);
    cur_drawn = R(0, 0, 0, 0);
    for (int i = 0; i < 16 * 16; i++)
        arrow[i] = art();
    gfx_cursor_set(arrow, 16, 16, 3, 2);
    gfx_cursor_show(cur_shown = true);
    gfx_cursor_move(9, 9);
    cur = R(6, 7, 16, 16);
    gfx_fill(R(0, 0, w, h), 0x8899aa);
    gfx_present();
    check("the first", 0);
    for (int k = 1; k <= 250; k++) {
        for (int n = rand() % 9; n > 0; n--) {
            rect_t r = R(rand() % (w + 40) - 20, rand() % (h + 40) - 20, 1 + rand() % (rand() % 4 ? 30 : w), 1 + rand() % (rand() % 4 ? 20 : h));
            if (rand() % 5)
                gfx_fill(r, (color_t)(rand() & 0xffffff));
            else
                gfx_pixel(r.x, r.y, (color_t)(rand() & 0xffffff));
        }
        if (rand() % 3 == 0) {
            for (int i = 0; i < 60 * 50; i++)
                pet[i] = art();
            petr = rand() % 6 ? R(rand() % w - 20, rand() % h - 20, 60, 50) : R(0, 0, 0, 0);
            gfx_pet_set(petr.w ? pet : NULL, petr.w, petr.h, petr.x, petr.y);
        }
        if (rand() % 6 == 0) {
            for (int i = 0; i < 200 * 90; i++)
                ball[i] = art();
            ballr = rand() % 2 ? R(rand() % w - 50, rand() % h - 20, 200, 90) : R(0, 0, 0, 0);
            gfx_overlay_set(ballr.w ? ball : NULL, ballr.w, ballr.h, ballr.x, ballr.y);
        }
        if (rand() % 2) {
            int x = rand() % w, y = rand() % h;
            gfx_cursor_move(x, y);
            cur = R(x - 3, y - 2, 16, 16);
        }
        if (rand() % 12 == 0)
            gfx_cursor_show(cur_shown = !cur_shown);
        gfx_present();
        check("drawing", k);
    }
    gfx_check();
    if (strstr(said, "%s") == NULL) {
        printf("FAILED: gfx_check said nothing\n");
        exit(1);
    }
    check("gfx_check", 0);
    free(fb.pixels);
    free(screen.px);
}

int main(void)
{
    srand(90);
    run(640, 480, false);
    run(640, 480, true);
    run(801, 333, false);
    run(801, 333, true);
    both(640, 480);
    if (moves < 1000) {
        printf("FAILED: the pointer moved only %d times\n", moves);
        return 1;
    }
    /* two small changes in opposite corners: two small boxes */
    fb = (struct framebuffer){ calloc(1024 * 768, 4), 1024, 768, 4096, 4096 * 768, false };
    gfx_init_screen(NULL);
    gfx_fill(R(0, 0, 10, 10), 1);
    gfx_fill(R(1000, 750, 10, 10), 1);
    int area = 0;
    for (int i = 0; i < nboxes; i++)
        area += box_area(&boxes[i]);
    if (area != 200) {
        printf("FAILED: two corners cost %d pixels\n", area);
        return 1;
    }
    printf("gfx: 1000 rounds of drawing, pointer, pet and balloon came out right\n");
    return 0;
}
