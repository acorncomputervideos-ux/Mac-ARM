/* Firmware framebuffer, allocated through the mailbox property interface. */
#include "fb.h"
#include "mbox.h"
#include "kprintf.h"

struct framebuffer fb;
struct fb_signal fb_signal;

static bool try_mode(uint32_t w, uint32_t h)
{
    int i = 0;
    mbox[i++] = 0;                       /* size, filled below */
    mbox[i++] = MBOX_REQUEST;

    mbox[i++] = TAG_FB_SET_PHYS_WH;  mbox[i++] = 8; mbox[i++] = 0; mbox[i++] = w; mbox[i++] = h;
    mbox[i++] = TAG_FB_SET_VIRT_WH;  mbox[i++] = 8; mbox[i++] = 0; mbox[i++] = w; mbox[i++] = h;
    mbox[i++] = TAG_FB_SET_VIRT_OFFSET; mbox[i++] = 8; mbox[i++] = 0; mbox[i++] = 0; mbox[i++] = 0;
    mbox[i++] = TAG_FB_SET_DEPTH;    mbox[i++] = 4; mbox[i++] = 0; mbox[i++] = 32;
    int order_idx = i + 3;
    mbox[i++] = TAG_FB_SET_PIXEL_ORDER; mbox[i++] = 4; mbox[i++] = 0; mbox[i++] = 0; /* 0 = BGR */
    int alloc_idx = i + 3;
    mbox[i++] = TAG_FB_ALLOCATE;     mbox[i++] = 8; mbox[i++] = 0; mbox[i++] = 4096; mbox[i++] = 0;
    int pitch_idx = i + 3;
    mbox[i++] = TAG_FB_GET_PITCH;    mbox[i++] = 4; mbox[i++] = 0; mbox[i++] = 0;
    mbox[i++] = MBOX_TAG_LAST;
    mbox[0] = (uint32_t)i * 4;

    if (!mbox_call(MBOX_CH_PROP))
        return false;
    if (mbox[alloc_idx] == 0 || mbox[pitch_idx] == 0)
        return false;

    /* The firmware returns a GPU bus address; strip the alias bits. */
    fb.pixels = (uint32_t *)(uintptr_t)(mbox[alloc_idx] & 0x3FFFFFFF);
    fb.size   = mbox[alloc_idx + 1];
    fb.pitch  = mbox[pitch_idx];
    fb.width  = w;
    fb.height = h;
    fb.rgb    = mbox[order_idx] == 1;
    return true;
}

/* The size the firmware set up from config.txt (framebuffer_width/height,
 * or the monitor's own mode when those are absent). Used when it is a size
 * the desktop can handle; otherwise the built-in default stands. */
static void firmware_size(uint32_t *width, uint32_t *height)
{
    uint32_t w = 0, h = 0;
    if (!mbox_tag(TAG_FB_GET_PHYS_WH, &w, &h, 0))
        return;
    if (w >= 800 && h >= 600 && w <= 2048 && h <= 1536 && w * h * 4 <= 16u * 1024 * 1024) {
        *width = w;
        *height = h;
    } else {
        kprintf("fb: firmware size %ux%u not used\n", w, h);
    }
}

/* The display's timing (what Linux's vc4_firmware_kms.c asks for): nine
 * words, of which the first names the display. The rate is worked out
 * from the pixel clock; the field for it is a whole number. */
static void read_signal(void)
{
    uint32_t id = 0, none = 0;
    if (!mbox_tag(TAG_FB_GET_DISPLAY_ID, &id, &none, 1))
        id = 2;                                 /* the first HDMI socket */
    mbox_begin();
    for (int i = 0; i < 16; i++)
        mbox[i] = 0;
    mbox[0] = 15 * 4;
    mbox[1] = MBOX_REQUEST;
    mbox[2] = TAG_GET_DISPLAY_TIMING;
    mbox[3] = 36;
    mbox[5] = id & 0xff;
    mbox[14] = MBOX_TAG_LAST;
    if (mbox_call(MBOX_CH_PROP) && mbox[4] >> 31) {
        uint32_t khz = mbox[6], across = mbox[7] & 0xffff, total = mbox[8] >> 16, down = mbox[9] >> 16, lines = mbox[11] & 0xffff;
        if (khz && across && down && total >= across && lines >= down) {
            fb_signal.w = across;
            fb_signal.h = down;
            fb_signal.mhz = (uint32_t)((uint64_t)khz * 1000000 / (total * lines));
            fb_signal.pixels = total * lines;
            fb_signal.khz = khz;
            fb_signal.interlaced = mbox[13] >> 2 & 1;
        }
    }
    mbox_end();
#ifdef VBLANK_PRETEND
    fb_signal.pixels = 2200 * 1125, fb_signal.khz = 148500;
#endif
    if (fb_signal.w)
        kprintf("fb: the display is sent %ux%u%s at %u.%02u Hz\n", fb_signal.w, fb_signal.h, fb_signal.interlaced ? " interlaced" : "",
                fb_signal.mhz / 1000, fb_signal.mhz % 1000 / 10);
}

bool fb_init(uint32_t width, uint32_t height)
{
    firmware_size(&width, &height);
    static const uint32_t fallback[][2] = {
        { 0, 0 }, { 1024, 768 }, { 800, 600 }, { 640, 480 },
    };
    for (unsigned k = 0; k < sizeof(fallback) / sizeof(fallback[0]); k++) {
        uint32_t w = k ? fallback[k][0] : width;
        uint32_t h = k ? fallback[k][1] : height;
        if (try_mode(w, h)) {
            kprintf("fb: %ux%u, pitch %u, %s order, at %p (%u bytes)\n",
                    w, h, fb.pitch, fb.rgb ? "RGB" : "BGR", fb.pixels, fb.size);
            read_signal();
            return true;
        }
        kprintf("fb: mode %ux%u refused\n", w, h);
    }
    return false;
}

#ifdef VBLANK_PRETEND                   /* tests: a display with a clock of its own */
#include "timer.h"
bool fb_wait_picture(void)
{
    uint64_t n = (timer_us() - 4321) * 60 / 1000000 + 1;
    while ((timer_us() - 4321) * 60 / 1000000 < n)
        ;
    return true;
}
#else
bool fb_wait_picture(void) { return !fb_signal.interlaced && mbox_wait_vsync(); }
#endif
