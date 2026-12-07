#pragma once
#include "types.h"

struct framebuffer {
    uint32_t *pixels;     /* ARM physical address of pixel 0,0 */
    uint32_t width, height;
    uint32_t pitch;       /* bytes per row */
    uint32_t size;
    bool     rgb;         /* true: bytes R,G,B in memory -> swap needed */
};

extern struct framebuffer fb;
bool fb_init(uint32_t width, uint32_t height);
