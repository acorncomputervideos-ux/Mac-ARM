/* Christmas (src/ui/christmas.c): when it is, and a winter of snow among
 * windows that move, come and go: nothing drawn outside the screen or in the
 * menu bar, no snow over a window from one behind it, no flake in a window,
 * and nothing left when it is over. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/ui/christmas.c"

struct surface screen;
static uint64_t now_us;
uint64_t timer_us(void) { return now_us; }
static bool hidden;
bool mm_bar_hidden(void) { return hidden; }
static char kept[32] = "auto";
const char *settings_get(const char *k, const char *d) { (void)k, (void)d; return kept; }
void settings_set(const char *k, const char *v) { (void)k; snprintf(kept, sizeof kept, "%s", v); }
int settings_save(void) { return 0; }
static uint32_t date;
static enum clock_state sure = CLOCK_SET;
uint32_t clock_now(void) { return date; }
enum clock_state clock_state(void) { return sure; }
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
int kprintf(const char *f, ...) { (void)f; return 0; }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
#define NWIN 6
static struct { rect_t r; bool vis; } w_[NWIN];
WindowPtr wm_first_window(void) { return 256; }
WindowPtr wm_next_window(WindowPtr w) { return w / 256 < NWIN ? w + 256 : 0; }
bool wm_is_visible(WindowPtr w) { return w_[w / 256 - 1].vis; }
bool wm_frame(WindowPtr w, Rect *f) { rect_t r = w_[w / 256 - 1].r; *f = (Rect){ (int16_t)r.y, (int16_t)r.x, (int16_t)(r.y + r.h), (int16_t)(r.x + r.w) }; return true; }
RgnHandle wm_structure(WindowPtr w) { (void)w; return 0; }
void GetRegionBounds(RgnHandle g, Rect *r) { (void)g, (void)r; }
static const uint32_t *map;
static const int16_t *mlo, *mhi;
static struct gfx_flake fs[64];
static int nfs, checks, bad;
void gfx_frost_set(const uint32_t *m, const int16_t *l, const int16_t *h) { map = m, mlo = l, mhi = h; }
void gfx_flakes_set(const struct gfx_flake *f, int n) { nfs = n; if (n) memcpy(fs, f, sizeof *f * (size_t)n); }
void gfx_mark_dirty(rect_t r) { (void)r; }
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 10) { printf("FAIL %s:%d ", #c, __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)

static uint32_t day(int y, int m, int d)
{
    static const int before[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    uint32_t n = 0;
    for (int i = 1904; i < y; i++)
        n += i % 4 == 0 && (i % 100 || i % 400 == 0) ? 366 : 365;
    return (n + (uint32_t)before[m - 1] + (uint32_t)(m > 2 && y % 4 == 0) + (uint32_t)d - 1) * 86400u + 43200;
}

static void windows(void)
{
    for (int i = 0; i < NWIN; i++) {
        w_[i].r = R(rand() % 1100 - 200, 20 + rand() % 760, 30 + rand() % 900, 20 + rand() % 500);
        w_[i].vis = rand() % 4 != 0;
    }
}

int main(void)
{
    CHECK(christmas_winter(day(2026, 11, 30)) == 0 && christmas_winter(day(2026, 12, 1)) == 2026 && christmas_winter(day(2026, 12, 31)) == 2026, "2026");
    CHECK(christmas_winter(day(2027, 1, 6)) == 2026 && christmas_winter(day(2027, 1, 7)) == 0, "2027");
    CHECK(christmas_winter(day(2028, 12, 1)) == 2028 && christmas_winter(day(2028, 11, 30)) == 0 && christmas_winter(day(2028, 6, 1)) == 0, "a leap year");
    date = day(2026, 12, 24);
    CHECK(christmas_on(), "not at Christmas");
    christmas_set_on(false);
    CHECK(!christmas_on(), "%s", kept);
    date = day(2027, 1, 3);
    CHECK(!christmas_on(), "back after the new year");
    date = day(2027, 12, 3);
    CHECK(christmas_on(), "not the next winter");
    date = day(2027, 6, 3);
    christmas_set_on(true);
    CHECK(christmas_on(), "not when asked for");
    christmas_set_on(false);
    CHECK(!christmas_on() && !strcmp(kept, "auto"), "%s", kept);
    date = day(2027, 12, 3), sure = CLOCK_GUESS;
    CHECK(!christmas_on(), "by a clock that nobody has set");
    strcpy(kept, "on");
    int deepest = 0;
    for (int life = 0; life < 4; life++) {
        srand((unsigned)life);
        screen.w = life & 1 ? 1280 : 1024, screen.h = life & 1 ? 1024 : 768;
        windows();
        for (int i = 0; i < 6000; i++) {
            now_us += 50001;
            if (life && rand() % 300 == 0)
                windows();
            if (rand() % 40 == 0)
                w_[rand() % NWIN].r.x += rand() % 200 - 100;
            if (i % 70 == 0)
                christmas_tread(rand() % screen.w, w_[rand() % NWIN].r.y + 1);
            christmas_idle();
            for (int k = 0; k < nfs; k++) {
                CHECK(fs[k].y > MENU_H && fs[k].y < screen.h, "a flake at %d, %d", fs[k].x, fs[k].y);
                for (int j = 0; j < NWIN; j++)
                    CHECK(!w_[j].vis || !inside(w_[j].r, fs[k].x, fs[k].y), "a flake in a window at %d, %d", fs[k].x, fs[k].y);
            }
            if (i % 100)
                continue;
            CHECK(map, "nothing to see");
            for (int y = 0; y < screen.h; y++) {
                CHECK(y >= MENU_H || mlo[y] >= mhi[y], "in the menu bar, row %d", y);
                CHECK(mlo[y] >= mhi[y] || (mlo[y] >= 0 && mhi[y] <= screen.w), "row %d: %d to %d", y, mlo[y], mhi[y]);
                for (int x = 0; x < screen.w; x++) {
                    uint32_t v = map[y * screen.w + x];
                    if (!v)
                        continue;
                    CHECK(x >= mlo[y] && x < mhi[y], "left over at %d, %d", x, y);
                    int d = 0;
                    for (int j = 0; j < NWIN; j++)      /* in the front window there: only what lies on its own top */
                        if (w_[j].vis && inside(w_[j].r, x, y)) {
                            d = y - w_[j].r.y;
                            bool front = false;         /* or on one still nearer, just above that one's top */
                            for (int q = 0; q < j; q++)
                                front |= w_[q].vis && x >= w_[q].r.x && x < w_[q].r.x + w_[q].r.w && y < w_[q].r.y && y >= w_[q].r.y - DEEP;
                            CHECK(d < DROOP || front, "%d inside a window at %d, %d", d, x, y);
                            break;
                        }
                }
            }
            for (int k = 0; k < PILES; k++)
                for (int x = 0; x < MIN(piles[k].r.w, WIDE); x++)
                    deepest = MAX(deepest, piles[k].deep[x]);
        }
    }
    CHECK(deepest > 36 && deepest / 8 < DEEP - 1, "at the most %d eighths deep", deepest);
    hidden = true, now_us += 2000000, christmas_idle();
    CHECK(!map && !nfs, "still there over a program with the whole screen");
    hidden = false, now_us += 2000000, christmas_idle();
    CHECK(map && nfs, "did not come back");
    strcpy(kept, "auto"), now_us += 2000000, christmas_idle();
    CHECK(!map && !nfs, "did not stop");
    printf("christmas: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
