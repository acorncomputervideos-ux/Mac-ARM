/* SVG drawing test (original): drawings with the colour some of their pixels
 * must have, then damaged copies of them under AddressSanitizer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx/svg.h"

void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }

/* px: x, y, 0xCCRRGGBB each (CC: how clear) */
static const struct { const char *name, *svg; int w, h, n; struct { int x, y; uint32_t c; } px[6]; } T[] = {
#define S "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'>"
    { "rect", S "<rect x='10' y='10' width='80' height='30' fill='red'/></svg>", 100, 100, 3, { { 50, 20, 0xff0000 }, { 5, 5, 0xffffffff }, { 50, 60, 0xffffffff } } },
    { "scaled up", S "<rect x='10' y='10' width='80' height='30' fill='#08f'/></svg>", 400, 400, 3, { { 50, 50, 0x88ff }, { 30, 100, 0xffffffff }, { 359, 159, 0x88ff } } },
    { "round corners", S "<rect width='100' height='100' rx='30' fill='#123456'/></svg>", 100, 100, 3, { { 2, 2, 0xffffffff }, { 50, 1, 0x123456 }, { 97, 97, 0xffffffff } } },
    { "circle", S "<circle cx='50' cy='50' r='40' fill='rgb(0,128,0)'/></svg>", 100, 100, 3, { { 50, 12, 0x8000 }, { 14, 14, 0xffffffff }, { 88, 50, 0x8000 } } },
    { "path, relative", S "<path d='M10 10h80v80h-80z m20 20v40h40v-40z'/></svg>", 100, 100, 3, { { 20, 20, 0 }, { 50, 50, 0xffffffff }, { 5, 50, 0xffffffff } } },
    { "even-odd", S "<path fill-rule='evenodd' d='M10 10h80v80h-80z M30 30h40v40h-40z'/></svg>", 100, 100, 2, { { 20, 20, 0 }, { 50, 50, 0xffffffff } } },
    { "packed numbers", S "<path d='M10,10.5.5.5L90-5V90zM0 0' fill='blue'/><path d='M50 90a10 10 0 01-20 0a10 10 0 0120 0' fill='lime'/></svg>", 100, 100, 1, { { 40, 90, 0xff00 } } },
    { "curves", S "<path d='M0 50C0 0 100 0 100 50S0 100 0 50' fill='teal'/><path d='M0 100Q50 0 100 100' fill='navy'/></svg>", 100, 100, 2, { { 50, 20, 0x8080 }, { 50, 60, 0x80 } } },
    { "stroke", S "<line x1='10' y1='50' x2='90' y2='50' stroke='black' stroke-width='10'/></svg>", 100, 100, 4, { { 50, 47, 0 }, { 50, 53, 0 }, { 50, 60, 0xffffffff }, { 5, 50, 0xffffffff } } },
    { "round ends", S "<line x1='20' y1='50' x2='80' y2='50' stroke='black' stroke-width='20' stroke-linecap='round'/></svg>", 100, 100, 2, { { 13, 50, 0 }, { 11, 42, 0xffffffff } } },
    { "sharp corner", S "<path d='M20 80V20H80' fill='none' stroke='red' stroke-width='20'/></svg>", 100, 100, 2, { { 11, 11, 0xff0000 }, { 50, 50, 0xffffffff } } },
    { "dashes", S "<path d='M0 50H100' stroke='red' stroke-width='10' stroke-dasharray='20 10'/></svg>", 100, 100, 3, { { 10, 50, 0xff0000 }, { 25, 50, 0xffffffff }, { 40, 50, 0xff0000 } } },
    { "transform", S "<g transform='translate(50 50) rotate(45) scale(2)'><rect x='-10' y='-10' width='20' height='20'/></g></svg>", 100, 100, 2, { { 50, 25, 0 }, { 30, 30, 0xffffffff } } },
    { "opacity", S "<rect width='100' height='100' fill='red' opacity='.5'/></svg>", 100, 100, 1, { { 50, 50, 0x7fff7f7f } } },
    { "sheet", S "<style>.a{fill:#00f}#b{fill:lime!important}rect{fill:red}</style><rect class='x a' width='40' height='40'/><rect id='b' x='50' width='40' height='40'/><rect y='50' width='40' height='40'/></svg>", 100, 100, 3, { { 20, 20, 0xff }, { 70, 20, 0xff00 }, { 20, 70, 0xff0000 } } },
    { "use", S "<defs><g id='g'><rect width='20' height='20' fill='red'/></g><symbol id='s' viewBox='0 0 10 10'><rect width='10' height='10' fill='blue'/></symbol></defs><use href='#g' x='40' y='40'/><use xlink:href='#s' x='70' y='70' width='30' height='30'/></svg>", 100, 100, 3, { { 50, 50, 0xff0000 }, { 10, 10, 0xffffffff }, { 85, 85, 0xff } } },
    { "gradient", S "<linearGradient id='g'><stop offset='0' stop-color='#000'/><stop offset='1' stop-color='#fff'/></linearGradient><rect width='100' height='100' fill='url(#g)'/></svg>", 100, 100, 3, { { 0, 50, 0x010101 }, { 50, 50, 0x818181 }, { 99, 50, 0xfefefe } } },
    { "round gradient", S "<radialGradient id='g' cx='50' cy='50' r='50' gradientUnits='userSpaceOnUse'><stop stop-color='red'/><stop offset='.5' stop-color='red'/><stop offset='.5' stop-color='blue'/></radialGradient><rect width='100' height='100' fill='url(#g)'/></svg>", 100, 100, 2, { { 50, 30, 0xff0000 }, { 50, 20, 0xff } } },
    { "clip", S "<clipPath id='c'><circle cx='50' cy='50' r='20'/></clipPath><rect width='100' height='100' fill='red' clip-path='url(#c)'/></svg>", 100, 100, 2, { { 50, 50, 0xff0000 }, { 20, 20, 0xffffffff } } },
    { "currentColor", "<svg viewBox='0 0 24 24' width='24' height='24' color='#c00'><path fill='currentColor' d='M0 0h24v24H0z'/></svg>", 24, 24, 1, { { 12, 12, 0xcc0000 } } },
    { "no frame", "<?xml version='1.0'?><!-- a > b --><!DOCTYPE svg [<!ENTITY a 'b'>]><svg width='50px' height='50'><rect width='25' height='50'/></svg>", 100, 100, 2, { { 48, 50, 0 }, { 52, 50, 0xffffffff } } },
    { "in the middle", "<svg viewBox='0 0 100 50'><rect width='100' height='50'/></svg>", 100, 100, 3, { { 50, 50, 0 }, { 50, 20, 0xffffffff }, { 50, 80, 0xffffffff } } },
};

int main(void)
{
    int fails = 0, n = (int)(sizeof T / sizeof T[0]), w, h;
    for (int i = 0; i < n; i++) {
        uint32_t len = (uint32_t)strlen(T[i].svg), *px = malloc((size_t)(T[i].w * T[i].h) * 4);
        const uint8_t *d = (const uint8_t *)T[i].svg;
        if (!svg_is_svg(d, len) || !svg_draw(d, len, T[i].w, T[i].h, px)) {
            printf("FAIL %s: not drawn\n", T[i].name);
            fails++;
        } else for (int k = 0; k < T[i].n; k++) {
            uint32_t c = px[T[i].px[k].y * T[i].w + T[i].px[k].x], want = T[i].px[k].c;
            for (int s = 0; s < 32; s += 8)
                if (abs((int)(c >> s & 255) - (int)(want >> s & 255)) > 2) {
                    printf("FAIL %s: %d,%d is %08x, not %08x\n", T[i].name, T[i].px[k].x, T[i].px[k].y, c, want);
                    fails++;
                    break;
                }
        }
        srand((unsigned)i);
        for (int t = 0; t < 400; t++) {         /* some letters changed, some cut short */
            uint32_t m = t % 3 ? len : 1 + (uint32_t)rand() % len;
            static const char odd[] = "<>'/ #()-.0919eMZzAaCcSsQqTthvuseg\0";
            uint8_t *e = malloc(m);
            memcpy(e, d, m);
            for (int j = 0; j < 1 + t % 9; j++)
                e[(uint32_t)rand() % m] = (uint8_t)odd[(size_t)rand() % sizeof odd];
            if (svg_is_svg(e, m)) {
                svg_size(e, m, &w, &h);
                if (w * h < 1000000) {
                    uint32_t *q = malloc((size_t)(w * h) * 4);
                    svg_draw(e, m, w, h, q);
                    free(q);
                }
            }
            free(e);
        }
        free(px);
    }
    int sw, sh;
    svg_size((const uint8_t *)T[20].svg, (uint32_t)strlen(T[20].svg), &sw, &sh);
    fails += sw != 50 || sh != 50;
    printf("svg: %d drawings, %d failures\n", n, fails);
    return fails != 0;
}
