#pragma once
/* The game's name as a picture ('NfNm' 128; apps/common/wordmark.py makes it), over a canvas. */
#include "canvas.h"
static void cv_name(int middle_x, int y)
{
    static Handle h;
    if (!h && !(h = GetResource(FOUR_CC('N', 'f', 'N', 'm'), 128)))
        return;
    if (GetHandleSize(h) < 4)
        return;
    const uint8_t *p = (const uint8_t *)Gn(rd32(h), (uint32_t)GetHandleSize(h)), *end = p + GetHandleSize(h);
    int w = p[0] | p[1] << 8, x0 = middle_x - w / 2, x = 0;
    for (p += 4; p + 5 <= end; p += 5)
        for (int n = p[0]; n; n--) {
            int a = x0 + x;
            if (p[4] && a >= 0 && a < cv->w && y >= 0 && y < cv->h) {
                uint32_t c = (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
                cv_set(a, y, p[4] == 255 ? c : cv_mix(cv_get(a, y), c, p[4] + 1));
            }
            if (++x == w)
                x = 0, y++;
        }
}
