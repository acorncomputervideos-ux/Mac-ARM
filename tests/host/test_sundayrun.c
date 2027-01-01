/* The Sunday Run, driven with nobody watching (original): every way home, every
 * place against the clock, the attract mode round and round, and somebody
 * leaning on all the keys. apps/sundayrun/prev.c does the same for pictures. */
#define main prev_main
#include "apps/sundayrun/prev.c"
#undef main
#include <assert.h>

static uint32_t luck = 7;
static uint32_t any(void) { return luck = luck * 1664525 + 1013904223, luck >> 12; }
static void in_range(void)
{
    assert(segs > 0 && segs <= MOST_SEG && nthings <= MOST_THING && ncars >= 0);
    assert(G1.place >= 0 && G1.place < PLACES && G1.leg >= 0 && G1.leg < LEGS);
    assert(me.boost >= 0 && me.boost <= 1000);
}
static void drive_home(int way)
{
    G1.mode = RUN_, G1.tune = way & 3, begin();
    for (int i = 0; i < 20000 && G1.screen == S_RUN; i++) {
        uint32_t k = feet();
        int z = me.pos + CARZ - NEARZ + 200;
        if (z / SEG >= fork_at - 200) {
            int want = (way >> G1.leg & 1 ? MAX(twin_at(z), 900) : -500) - (me.x >> 8);
            k = (k & ~(uint32_t)(K_LEFT | K_RIGHT)) | (want > 130 ? K_RIGHT : want < -130 ? K_LEFT : 0);
        }
        G1.clock = MAX(G1.clock, 1200);         /* this is about the road, not the tea */
        game_step(k, k & K_LEFT ? -256 : k & K_RIGHT ? 256 : 0, 0);
        in_range();
        if (i % 97 == 0)
            game_draw();
    }
    assert(G1.screen == S_HOME && G1.place >= 9);
    for (int i = 0; i < 200; i++)
        game_step(0, 0, 0), game_draw();
}
int main(int argc, char **argv)
{
    static uint8_t art[8 << 20], let[3 << 20];
    char name[300];
    for (int i = 0; i < 2; i++) {
        snprintf(name, sizeof name, "%s/%s", argv[1], i ? "letters.bin" : "art.bin");
        FILE *f = fopen(name, "rb");
        assert(f && fread(i ? let : art, 1, i ? sizeof let : sizeof art, f) > 1000);
        fclose(f);
    }
    (void)argc;
    letters_open(let), art_data = art, tex_open(P_TEX0, 7);
    assert(words_wide(P_BIG, "12") == 2 * words_wide(P_FONT, "12") && words_wide(P_FONT, "1") == words_wide(P_FONT, "8"));
    attract(true);                              /* twice round, and then somebody presses something */
    for (int i = 0, was = 0, turns = 0; turns < 2; i++) {
        game_step(0, 0, 0), in_range();
        assert(G1.screen == S_ATTRACT && i < 20000);
        turns += scene_ < was, was = scene_;
        if (i % 61 == 0)
            game_draw();
    }
    assert(!prefs.seen && !prefs.tins && !prefs.runs && !prefs.best[0]);    /* a demonstration keeps nothing */
    game_step(0, 0, IN_OK);
    assert(G1.screen == S_TITLE);
    for (int i = 0; i <= 25 * 60; i++)
        game_step(0, 0, 0);
    assert(G1.screen == S_ATTRACT);
    for (int way = atoi(argv[2]); way < 16; way += atoi(argv[3]))
        drive_home(way);
    assert(prefs.homes && prefs.best[0] >= prefs.best[1]);
    for (int p = 0; p < PLACES; p++) {
        prefs.seen = 0xfff, G1.mode = CLOCK_, G1.place = p, begin();
        for (int i = 0; i < 9000 && G1.screen == S_RUN; i++) {
            uint32_t k = feet();
            game_step(k, k & K_LEFT ? -256 : k & K_RIGHT ? 256 : 0, 0), in_range();
        }
        assert(G1.screen == S_BOARD && prefs.quickest[p] > 0);
    }
    for (int i = 0; i < 60000; i++) {           /* a cat on the keyboard */
        static uint32_t held;
        if (any() % 20 == 0)
            held = any();
        game_step(held, (int)(any() % 513) - 256, any() % 40 ? 0 : 1u << any() % 6), in_range();
        if (i % 41 == 0)
            game_draw();
    }
    printf("sundayrun: every way home, %d places, attract mode and a cat on the keyboard\n", PLACES);
    return 0;
}
