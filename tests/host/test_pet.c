/* Edwin (src/ui/pet.c), living fast: hours of him among windows that move,
 * come and go. He must stay on the screen, always stand on something, not
 * get stuck, do everything he can do, purr when stroked, flop when bowled
 * into, and fit his picture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/ui/pet.c"

static uint8_t zone[4096];
uint8_t *guest_mem = zone;
uint32_t guest_size = sizeof zone, guest_faults, guest_fault_addr;
void guest_fault(uint32_t a) { printf("guest fault at %u\n", a); exit(1); }
struct surface screen;
static uint64_t now_us;
uint64_t timer_us(void) { return now_us; }
uint32_t TickCount(void) { return (uint32_t)(now_us / 16667); }
static Point mouse = { 300, 500 };
Point em_mouse(void) { return mouse; }
static bool hidden;
bool mm_bar_hidden(void) { return hidden; }
const char *settings_get(const char *k, const char *d) { (void)k; return d; }
void settings_set(const char *k, const char *v) { (void)k, (void)v; }
int settings_save(void) { return 0; }
static int sounds[16];
void snd_ui(enum snd_ui w) { sounds[w]++; }
#define NWIN 5
static struct { rect_t r; bool vis; } win[NWIN];        /* window i + 1, front first; its record at (i + 1) * 256 */
WindowPtr wm_first_window(void) { return 256; }
WindowPtr wm_next_window(WindowPtr w) { return w / 256 < NWIN ? w + 256 : 0; }
bool wm_is_visible(WindowPtr w) { return win[w / 256 - 1].vis; }
static int px_w, px_h, at_x, at_y, checks, bad;
static bool on_show;
static uint32_t shot[PW * PH];
void gfx_pet_set(const uint32_t *px, int w, int h, int x, int y)
{
    on_show = px != NULL;
    if (!px)
        return;
    px_w = w, px_h = h, at_x = x, at_y = y;
    memcpy(shot, px, sizeof shot);
}

#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 10) { printf("FAIL %s:%d ", #c, __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)

static void windows(void)
{
    for (int i = 0; i < NWIN; i++) {
        uint32_t w = 256u * (uint32_t)(i + 1);
        rect_t r = win[i].r = R(rand() % 1100 - 100, 22 + rand() % 700, 60 + rand() % 500, 40 + rand() % 400);
        win[i].vis = rand() % 3 != 0;
        wr32(w + wStrucRgn, w + 200);
        wr32(w + 200, w + 204);
        wr16(w + 206, (uint16_t)r.y), wr16(w + 208, (uint16_t)r.x), wr16(w + 210, (uint16_t)(r.y + r.h)), wr16(w + 212, (uint16_t)(r.x + r.w));
    }
}

int main(void)
{
    static const rect_t bin = { 958, 690, 32, 32 };
    static int seen[E_COUNT], states[EAT + 1];
    screen.w = 1024, screen.h = 768;
    CHECK(PW <= 80 && PH <= 72, "more than gfx.c's PET_MAXW x PET_MAXH: %d x %d", PW, PH);
    for (int p = 0; p < E_COUNT; p++) {                 /* every picture: EH rows, EW wide, his colours, the white spot */
        const char *c = edwin[p];
        int white = 0, black = 0;
        for (int y = 0; y < EH; y++, c++) {
            int x = 0;
            while (*c && *c != '|') {
                char k = *c++;
                int n = 0;
                while (*c >= '0' && *c <= '9')
                    n = n * 10 + *c++ - '0';
                n = MAX(n, 1);
                CHECK(k == '.' || edwin_colour(k), "picture %d: '%c'", p, k);
                white += k == 'w' ? n : 0, black += k == 'k' ? n : 0;
                x += n;
            }
            CHECK(x == EW && *c == '|', "picture %d row %d: %d wide", p, y, x);
        }
        CHECK(!*c && white >= 10 && black > 300, "picture %d: %d white, %d black", p, white, black);
    }
    for (int life = 0; life < 40; life++) {
        srand((unsigned)life);
        pet.born = 0;
        now_us += (uint64_t)rand() * 1000;
        windows();
        int still = 0, lx = 0, far0 = 9999, far1 = 0;
        for (int i = 0; i < 24000; i++) {               /* 18 minutes */
            now_us += 45001;
            if (life && rand() % 400 == 0)
                windows();
            if (rand() % 50 == 0)
                mouse = (Point){ (int16_t)(rand() % 768), (int16_t)(rand() % 1024) };
            if (i % 700 > 660)                          /* a hand, now and then */
                mouse = (Point){ (int16_t)(pet.y / 16 - 20), (int16_t)(pet.x / 16 + (i & 1 ? 6 : -6)) };
            if (i % 5000 == 4000)
                pet_feed();
            pet_idle(bin);
            int x = pet.x / 16, y = pet.y / 16;
            states[pet.st]++;
            seen[pose()]++;
            CHECK(on_show && x >= 14 && x <= 1010 && y <= 767 && y > 0, "life %d step %d: at %d, %d, state %d", life, i, x, y, pet.st);
            CHECK(at_x == x - PW / 2 && at_y + px_h - 1 == y, "drawn at %d, %d, not at %d, %d", at_x, at_y, x, y);
            static int air;                             /* a step past the edge is all right: the next one falls */
            air = pet.st != JUMP && pet.st != FALL && !under(x, y) && y != 767 ? air + 1 : 0;
            CHECK(air < 2, "life %d step %d: on nothing at %d, %d, state %d", life, i, x, y, pet.st);
            still = ABS(x - lx) > 20 ? 0 : still + 1;
            if (!still)
                lx = x;
            CHECK(still < 6000, "life %d: hasn't moved for %d steps, state %d at %d", life, still, pet.st, x);
            if (still >= 6000)
                still = 0;
            far0 = MIN(far0, x), far1 = MAX(far1, x);
        }
        CHECK(far1 - far0 > 500, "life %d: went from %d to %d only", life, far0, far1);
    }
    for (int s = 0; s <= EAT; s++)
        CHECK(states[s], "never in state %d", s);
    for (int p = 0; p < E_COUNT; p++)
        CHECK(seen[p], "picture %d never shown", p);
    /* stroked, asleep or awake: he purrs, and stops when the hand has gone */
    for (int from = 0; from < 2; from++) {
        for (int i = 0; i < NWIN; i++)
            win[i].vis = false;
        pet.x = 500 * 16, pet.y = 767 * 16, pet.stroked = 0, pet.st = from ? NAP : SIT, pet.left = 900;
        mouse = (Point){ 745, 500 };
        now_us += 45001, pet_idle(bin);
        pet.st = from ? NAP : SIT, pet.left = 900;
        sounds[SND_UI_PURR] = sounds[SND_UI_MEW] = 0;
        for (int i = 0; i < 40; i++)
            mouse.h = (int16_t)(500 + (i & 1 ? 6 : -6)), now_us += 45001, pet_idle(bin);
        CHECK(pet.st == PURR && sounds[SND_UI_PURR] == 1 && !sounds[SND_UI_MEW], "stroked: state %d, %d purrs, %d mews", pet.st, sounds[SND_UI_PURR], sounds[SND_UI_MEW]);
        for (int i = 0; i < 70; i++)
            now_us += 45001, pet_idle(bin);
        CHECK(pet.st != PURR, "still purring");
    }
    /* bowled into */
    pet.st = SIT, pet.left = 100, pet.stroked = 0, pet.x = 500 * 16, pet.y = 767 * 16;
    mouse = (Point){ 745, 400 }, now_us += 45001, pet_idle(bin);
    pet.st = SIT, pet.left = 100;
    mouse.h = 495, now_us += 45001, pet_idle(bin);
    CHECK(pet.st == FLOP && sounds[SND_UI_MEW] == 1 && pet.vx > 0, "bowled into: state %d", pet.st);
    /* facing left he is his own mirror image, white spot and all */
    pet.st = STRETCH, pet.left = 9, pet.dir = 1, draw();
    static uint32_t right[PW * PH];
    memcpy(right, shot, sizeof right);
    pet.dir = -1, draw();
    for (int i = 0; i < PW * PH; i++)
        CHECK(shot[i] == right[i / PW * PW + PW - 1 - i % PW], "mirror at %d", i);
    hidden = true, now_us += 45001, pet_idle(bin);
    CHECK(!on_show, "still there over a program with the whole screen");
    printf("pet: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
