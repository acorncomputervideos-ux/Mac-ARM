/* Edwin (src/ui/pet.c), living fast: hours of him among windows that move,
 * come and go. He must stay on the screen, always stand on something, not
 * get stuck, do everything he can do, purr when stroked, flop when bowled
 * into, and fit his picture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/ui/pet.c"
#include "../../src/ui/petsay.c"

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
static bool xmas;
bool christmas_on(void) { return xmas; }
void christmas_tread(int x, int y) { (void)x, (void)y; }
const char *settings_get(const char *k, const char *d) { (void)k; return d; }
static uint32_t hour = 12;
uint32_t clock_now(void) { return hour * 3600; }
enum clock_state clock_state(void) { return CLOCK_SET; }
int ksnprintf(char *b, size_t n, const char *f, ...) { __builtin_va_list a; __builtin_va_start(a, f); int r = vsnprintf(b, n, f, a); __builtin_va_end(a); return r; }
static bool pressed;
bool Button(void) { return pressed; }
void settings_set(const char *k, const char *v) { (void)k, (void)v; }
int settings_save(void) { return 0; }
static int sounds[32];
void snd_ui(enum snd_ui w) { sounds[w]++; }
#define NWIN 5
static struct { rect_t r; bool vis; } win[NWIN];        /* window i + 1, front first; its record at (i + 1) * 256 */
WindowPtr wm_first_window(void) { return 256; }
WindowPtr wm_next_window(WindowPtr w) { return w / 256 < NWIN ? w + 256 : 0; }
bool wm_is_visible(WindowPtr w) { return win[w / 256 - 1].vis; }
static int px_w, px_h, at_x, at_y, checks, bad;
static bool on_show;
static uint32_t shot[PW * PH];
/* what he says: letters 7 wide; the bubble must fit the screen and stay over his head */
static const uint32_t *said;
static rect_t said_at;
static int front, words, cut;
static const char *const apps[] = { "Finder", "Ninefold Doom", "Chess", "Edwin's Night Out", "Nothing Known" };
int proc_front(void) { return front; }
const char *proc_name(int p) { return p > 0 && p < 5 ? apps[p] : NULL; }
int files_bin_count(void) { return 3; }
int weather_kind(void) { return (int)(hour % 7) - 1; }
int gfx_text_width(const char *t) { return 7 * (int)strlen(t); }
int gfx_font_height(void) { return 16; }
enum gfx_face gfx_select_face(enum gfx_face f) { return f; }
static uint32_t *canvas;
static int canvas_w, canvas_h;
void gfx_offscreen_begin(uint32_t *p, int w, int h) { canvas = p, canvas_w = w, canvas_h = h; if (w > MAXW || h > MAXH) printf("a bubble of %d x %d\n", w, h), exit(1); }
void gfx_offscreen_end(void) { canvas = NULL; }
int gfx_text(int x, int y, const char *t, color_t c)
{
    (void)c;
    cut += x < 2 || y < 0 || x + gfx_text_width(t) > canvas_w - 2 || y + 16 > canvas_h - TAIL + 1;
    words++;
    return x;
}
void gfx_say_set(uint32_t *p, rect_t r) { said = p, said_at = r; }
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
    static int seen[E_COUNT], states[SHOVE + 1], mugs, jokes, dreams;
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
        int said_n = 0, talking = 0, still = 0, lx = 0, far0 = 9999, far1 = 0;
        for (int i = 0; i < 24000; i++) {               /* 18 minutes */
            now_us += 45001;
            if (life && rand() % 400 == 0)
                windows();
            if (rand() % 50 == 0)
                mouse = (Point){ (int16_t)(rand() % 768), (int16_t)(rand() % 1024) };
            if (i % 700 > 660)                          /* a hand, now and then */
                mouse = (Point){ (int16_t)(pet.y / 16 - 20), (int16_t)(pet.x / 16 + (i & 1 ? 6 : -6)) };
            if (i % 900 > 870)                          /* something dangled over him */
                mouse = (Point){ (int16_t)(pet.y / 16 - 50), (int16_t)(pet.x / 16 + 30 + (i & 1 ? 4 : -4)) };
            if (i % 5000 == 4000)
                pet_feed();
            if (i % 7000 == 3000)
                pet_post(1, "/Card/Letterbox");
            hour = (uint32_t)(i / 1000);
            pet_idle(bin);
            int x = pet.x / 16, y = pet.y / 16;
            states[pet.st]++;
            seen[pose()]++;
            CHECK(on_show && x >= 14 && x <= 1010 && y <= 767 && y > 0, "life %d step %d: at %d, %d, state %d", life, i, x, y, pet.st);
            CHECK(at_x == x - PW / 2 && at_y + px_h - 1 == y, "drawn at %d, %d, not at %d, %d", at_x, at_y, x, y);
            static int air;                             /* a step past the edge is all right: the next one falls */
            air = pet.st != JUMP && pet.st != FALL && !under(x, y) && y != 767 ? air + 1 : 0;
            CHECK(air < 2, "life %d step %d: on nothing at %d, %d, state %d", life, i, x, y, pet.st);
            CHECK(!!said == (pet.saying || mug.on), "a bubble by itself"); CHECK(!(pet.saying && mug.on), "he talks with a mug in the air");
            mugs += mug.on == 3 && mug.t == 1, jokes += pet.saying == 2 && telling && told > 1, dreams += pet.saying == 2 && pet.st == NAP;
            if (mug.on)
                CHECK(said_at.x >= 0 && said_at.y >= 0 && said_at.x + said_at.w <= 1024 && said_at.y + said_at.h <= 768, "the mug is at %d, %d", said_at.x, said_at.y);
            if (pet.saying) {
                talking++;
                CHECK(said_at.x >= 0 && said_at.y >= 24 && said_at.x + said_at.w <= 1024 && said_at.y + said_at.h <= 768, "the bubble is at %d, %d", said_at.x, said_at.y);
                CHECK(said_at.x < x + 20 && said_at.x + said_at.w > x - 20, "the bubble is at %d, he at %d", said_at.x, x);
            }
            if (pet.saying == 2)
                said_n++;
            front = i / 3000 % 5;
            still = ABS(x - lx) > 20 ? 0 : still + 1;
            if (!still)
                lx = x;
            if (hour >= 22 || hour < 6 || pet.st == NAP)
                still = MIN(still, 5000);                /* asleep */
            CHECK(still < 6000, "life %d: hasn't moved for %d steps, state %d at %d", life, still, pet.st, x);
            if (still >= 6000)
                still = 0;
            far0 = MIN(far0, x), far1 = MAX(far1, x);
        }
        CHECK(said_n > 6 && talking < 24000 / 4, "life %d: %d remarks, %d steps of them", life, said_n, talking);
        CHECK(far1 - far0 > 500, "life %d: went from %d to %d only", life, far0, far1);
    }
    for (int s = 0; s <= SHOVE; s++)
        CHECK(states[s], "never in state %d", s);
    /* left alone at noon he gets round to his jokes, and to the ends of them */
    int ends = 0;
    hour = 12, front = 0, mouse = (Point){ 5, 5 };
    for (int i = 0, was = 0; i < 1000000; i++) {
        now_us += 45001, pet_idle(bin);
        jokes += pet.saying == 2 && telling && told > 1;
        ends += was && !telling && pet.st != NAP;
        was = telling;
    }
    CHECK(ends > 5, "%d jokes ended", ends);
    printf("%d mugs, %d jokes gone on with, %d said asleep\n", mugs, jokes, dreams);
    CHECK(mugs > 5 && jokes > 20 && dreams > 5 && sounds[SND_UI_CRASH] && sounds[SND_UI_YAWN], "%d mugs, %d jokes, %d dreams", mugs, jokes, dreams);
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
    /* every line fits its bubble, whole */
    for (int i = 0; i < 60000; i++) {
        struct say_about a = { i % 3 ? busy_with[i % (int)ARRAY_SIZE(busy_with)].app : NULL, i % 25 - 1, i & 1, i & 2, i % 7 - 1 };
        const char *l = petsay_line((enum say)(i % SAY_WHYS), &a, dice);
        int spaces = 0, all = petsay_begin(l), shown_n = 0;
        for (const char *c = l; *c; c++)
            spaces += *c == ' ';
        for (int r = 0; r < rows; r++)
            shown_n += (int)strlen(row[r]);
        CHECK(all == shown_n && all >= (int)strlen(l) - rows + 1, "\"%s\": %d of %d letters", l, all, (int)strlen(l));
        if (i < 3000)
            petsay_at(i % 1024, 60 + i % 700, all);
    }
    CHECK(words && !cut, "%d of %d lines of writing do not fit", cut, words);
    if (getenv("BUBBLE")) {                             /* a look at one */
        petsay_begin(getenv("BUBBLE")), petsay_at(500, 500, 99);
        FILE *f = fopen("bubble.ppm", "wb");
        fprintf(f, "P6 %d %d 255\n", said_at.w, said_at.h);
        for (int i = 0; i < said_at.w * said_at.h; i++)
            for (int k = 16; k >= 0; k -= 8)
                fputc((int)(((said[i] >> k & 255) * (said[i] >> 24) + 0x60 * (255 - (said[i] >> 24))) / 255), f);
        fclose(f);
    }
    /* a click has him say so; hushed, he does not */
    for (int quiet = 0; quiet < 2; quiet++) {
        for (int i = 0; i < NWIN; i++)
            win[i].vis = false;
        talks = !quiet, hush();
        pet.st = SIT, pet.left = 900, pet.x = 500 * 16, pet.y = 767 * 16, pet.post = 0, pet.stroked = 0, pet.say_in = 9999;
        mouse = (Point){ 745, 500 }, now_us += 45001, pet_idle(bin), pet.st = SIT, pet.left = 900;
        pressed = true, now_us += 45001, pet_idle(bin), pressed = false;
        CHECK(!!said == !quiet, "clicked, %s", quiet ? "hushed, and he spoke" : "and he said nothing");
        for (int i = 0; i < 900; i++)
            now_us += 45001, pet_idle(bin);
        CHECK(!said, "he never stops");
    }
    talks = 1;
    /* clicked and clicked: cross, then furious, then off he goes */
    static const char *const *const mood[3] = { click, cross, furious };
    for (int i = 0; i < 7; i++) {
        pet.st = SIT, pet.left = 900, mouse = (Point){ 745, 500 }, pet.x = 500 * 16, pet.y = 767 * 16, pet.stroked = 0;
        pressed = false, now_us += 45001, pet_idle(bin), pressed = true, now_us += 45001, pet_idle(bin), pressed = false;
        int m = i < 3 ? 0 : i < 6 ? 1 : 2, many[3] = { (int)ARRAY_SIZE(click), (int)ARRAY_SIZE(cross), (int)ARRAY_SIZE(furious) }, is = 0;
        for (int k = 0; k < many[m]; k++)
            is += !strncmp(mood[m][k], row[0], strlen(row[0]));
        CHECK(is, "click %d: \"%s\"", i + 1, row[0]);
    }
    CHECK(pet.to_nap && !pet.cross, "he stayed");
    mouse = (Point){ 10, 10 }, pet.to_nap = false, hush(), pet.gap = 0;
    /* facing left he is his own mirror image, white spot and all */
    pet.st = STRETCH, pet.left = 9, pet.dir = 1, draw();
    static uint32_t right[PW * PH];
    memcpy(right, shot, sizeof right);
    pet.dir = -1, draw();
    for (int i = 0; i < PW * PH; i++)
        CHECK(shot[i] == right[i / PW * PW + PW - 1 - i % PW], "mirror at %d", i);
    /* the post: he takes it to the front window, waits there, and a click on him opens it */
    hour = 12;
    win[0].vis = true, win[0].r = R(300, 300, 400, 300);
    wr32(256 + wStrucRgn, 456), wr32(456, 460), wr16(462, 300), wr16(464, 300), wr16(466, 600), wr16(468, 700);
    mouse = (Point){ 10, 10 };
    char open[64];
    pet.st = SIT, pet.left = 1, pet.x = 500 * 16, pet.y = 767 * 16;
    pet_post(2, "/Card/Letterbox");
    for (int i = 0; i < 400; i++)
        now_us += 45001, pet_idle(bin);
    CHECK(!pet_wants(open, sizeof open), "opened by itself");
    CHECK(pet.y / 16 == 301 && pet.post, "with the post at %d, %d", pet.x / 16, pet.y / 16);
    CHECK(shot[34 * PW + (pet.dir < 0 ? PW - 1 - 43 : 43)] >> 24, "no letter in his mouth");
    wr16(462, 310), wr16(466, 610), now_us += 45001, pet_idle(bin);       /* the window is dragged a little */
    CHECK(pet.y / 16 == 311 && pet.st != FALL, "did not ride: %d, state %d", pet.y / 16, pet.st);
    mouse = (Point){ (int16_t)(pet.y / 16 - 20), (int16_t)(pet.x / 16) }, now_us += 45001, pet_idle(bin);
    pressed = true, now_us += 45001, pet_idle(bin), pressed = false;
    CHECK(pet_wants(open, sizeof open) && !strcmp(open, "/Card/Letterbox") && !pet.post && !pet_wants(open, sizeof open), "the click opened nothing");
    hidden = true, now_us += 45001, pet_idle(bin);
    CHECK(!on_show, "still there over a program with the whole screen");
    printf("pet: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
