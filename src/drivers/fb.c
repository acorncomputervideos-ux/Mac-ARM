/* Firmware framebuffer, allocated through the mailbox property interface. */
#include "fb.h"
#include "mbox.h"
#include "kprintf.h"

struct framebuffer fb;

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
            return true;
        }
        kprintf("fb: mode %ux%u refused\n", w, h);
    }
    return false;
}
