/* The soft shadows (src/ui/shadows.c): darkest under a box, fading evenly
 * away from it, nothing beyond their reach. Original code. */
#include <stdio.h>
#include <stdlib.h>
#include "ui/shadows.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

int main(void)
{
    enum { W = 300, H = 200 };
    for (int front = 0; front < 2; front++) {
        for (int y = -60; y < H + 60; y++)
            for (int x = -60; x < W + 60; x++) {
                int a = shadow_at(x, y, W, H, front);
                CHECK(a >= 0 && a <= 255 && abs(a - shadow_at(W - 1 - x, y, W, H, front)) <= 1, "at %d, %d: %d", x, y, a);
                if (x < -SHADOW_REACH || x >= W + SHADOW_REACH || y >= H + SHADOW_REACH + 8 || y < -SHADOW_REACH)
                    CHECK(!a, "beyond its reach at %d, %d: %d", x, y, a);
            }
        for (int y = H; y < H + 40; y++)        /* it only gets fainter */
            CHECK(shadow_at(W / 2, y + 1, W, H, front) <= shadow_at(W / 2, y, W, H, front), "below, %d", y);
        for (int x = W; x < W + 40; x++)
            CHECK(shadow_at(x + 1, H / 2, W, H, front) <= shadow_at(x, H / 2, W, H, front), "beside, %d", x);
        CHECK(shadow_at(W / 2, H + 2, W, H, front) > shadow_at(W / 2, -3, W, H, front), "deeper below than above");
    }
    CHECK(shadow_at(W / 2, H + 2, W, H, true) > shadow_at(W / 2, H + 2, W, H, false), "the front window's is deeper");
    printf(fails ? "shadows: %d check(s) failed\n" : "shadows: all checks passed\n", fails);
    return fails != 0;
}
