/* Engaged Tone (apps/engaged) by itself: getting through, every page down the
 * wire, the clock and the bill, and then anything pressed at all.
 *   test_engaged art.bin */
#include <stdio.h>
#include <string.h>
static int bad, checks;
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
#include "apps/engaged/web.h"
static int saves;
static void line_sound(int id) { CHECK(!id || (id >= SO_TONE && id <= SO_MEOW), "sound %d", id); }
static void play_sound(int id) { CHECK(id >= SO_TONE && id <= SO_MEOW, "sound %d", id); }
static void play_music(int on) { (void)on; }
static void keep(void) { saves++; }
static int letter_wide(int style, int ch)               /* a wide letter: the real ones are narrower */
{
    static const int k[T_STYLES] = { 9, 17, 8 };
    return ch == ' ' ? k[style] / 2 : k[style];
}
static void run(int n) { while (n--) game_step(); }
static void typed(const char *s) { for (; *s; s++) game_key(*s); }
static int online(void)
{
    int tries = 0;
    if (ui.screen == U_BILL) game_key(13);
    while (ln.state != L_ON && tries < 9) {
        if (!ln.state) tries++, game_key(13);
        run(1);
    }
    browse();
    CHECK(ui.screen == U_WEB && ln.state == L_ON, "never through");
    return tries;
}
int main(int argc, char **argv)
{
    static uint8_t art[4 << 20];
    FILE *f = fopen(argv[1], "rb");
    size_t n = f ? fread(art, 1, sizeof art, f) : 0;
    if (f) fclose(f);
    CHECK(argc > 1 && art_open(art, (uint32_t)n), "the art");
    if (bad) return 1;
    for (int p = 0; p < PAGES; p++)                     /* links that go somewhere, words that fit */
        for (const char *s = pages[p].text; *s;) {
            char t[300];
            int len = 0;
            while (s[len] && s[len] != '\n') len++;
            CHECK(len < 255, "%s: a line of %d", pages[p].url, len);
            CHECK(strchr("@#=.->*~$^&?% ", *s) != 0, "%s: a line that begins with %c", pages[p].url, *s);
            const char *u = s + 1;
            if (*s == '>' || *s == '*') { int k = num(&u); CHECK(k < PAGES && k != p, "%s: link to %d", pages[p].url, k); }
            s = line_of(s, t, sizeof t);
            if (*t == '=' || *t == '.' || *t == '>' || *t == '~') CHECK(wide(T_PAGE, t) < PAGE_W - 48, "too wide: %s", t);
            if (*t == '#') CHECK(wide(T_HEAD, t + 1) < PAGE_W - 12, "too wide: %s", t);
        }
    for (int i = 0; i < ADVERTS; i++) CHECK(wide(T_PAGE, adverts[i].a) < 310 && wide(T_PAGE, adverts[i].b) < 310 && wide(T_UI, adverts[i].title) < 230, "advert %d: %d %d", i, wide(T_PAGE, adverts[i].a), wide(T_PAGE, adverts[i].b));
    for (int i = 0; i < 6; i++) CHECK(wide(T_PAGE, mum_says[i][0]) < 346 && wide(T_PAGE, mum_says[i][1]) < 346, "mum %d: %d", i, wide(T_PAGE, mum_says[i][1]));
    for (int i = 0; i < (int)(sizeof chat_idle / sizeof *chat_idle); i++) CHECK(wide(T_PAGE, chat_idle[i]) < 640, "chat: %s", chat_idle[i]);
    for (int i = 0; i < (int)(sizeof chat_back / sizeof *chat_back); i++) CHECK(wide(T_PAGE, chat_back[i]) < 640, "chat: %s", chat_back[i]);
    for (int i = 0; i < (int)(sizeof chat_knows / sizeof *chat_knows); i++) CHECK(slen(chat_knows[i].back) < 63 && wide(T_PAGE, chat_knows[i].back) < 640, "chat: %s", chat_knows[i].back);
    for (int i = 0; i < (int)(sizeof gladys_knows / sizeof *gladys_knows); i++) CHECK(slen(gladys_knows[i].answer) < 149, "gladys: %s", gladys_knows[i].word);
    for (int i = 0; i < (int)(sizeof gladys_else / sizeof *gladys_else); i++) CHECK(slen(gladys_else[i]) < 149, "gladys: %s", gladys_else[i]);
    CHECK(same_word("Is EDWIN in", "edwin") && same_word("cats?", "cat") && !same_word("which", "hi") && !same_word("ed", "edwin"), "words");

    game_first(), prefs.no_redial = 1;
    game_key(13), run(300);
    CHECK(ln.state == L_BUSY, "the first time it is engaged");
;
    int k = online();
    CHECK(k == 1, "and then it is not: %d", k);
    hang_up(), line_to(L_IDLE), game_key(13);
    int most = 0;
    for (int i = 0; i < 60; i++) {
        int c = online();
        most = c > most ? c : most;
        run(120), game_click(tool_x(TB_HANG) + 9, 8);
        CHECK(ui.screen == U_BILL && ln.state == L_IDLE && ui.bill_p == ui.bill_min * 4 + 17, "the bill");
    }
    CHECK(most >= 2 && most <= 4, "engaged %d times at most", most);
    prefs.engaged = 2;
    game_key(13), dice = 5, game_key(13);
    for (int s = 0; s < 2000 && ln.state != L_SCREECH; s++) { if (!ln.state) game_key(13); run(1); }
    run(330);
    online(), run(150);
    long slow[2];
    for (int v = 0; v < 2; v++) {                       /* every page, at the slowest and the fastest */
        slow[v] = 0, ln.speed = (uint8_t)(v ? 3 : 0);
        for (int p = 0; p < PAGES; p++) {
            page_open(p, true), ui.adv = 0;
            CHECK(ui.tall < 2000 && ui.rows < NLINES, "%d: %d tall", p, ui.tall);
            for (int i = 0; i < 9000 && loading(); i++) { ln.mum_in = 5000, slow[v]++; run(1); }
            CHECK(!loading() || p == PG_CHAT, "page %d never came", p);
            if (p == PG_CHAT) typed("hello from me"), game_key(13), ln.mum_in = 9000, run(1500);
            ui.adv = 0;
            scroll_by(9999);
        }
    }
    CHECK(slow[0] > 2 * slow[1] && slow[0] < 12 * 60 * 40, "%ld and %ld ticks", slow[0], slow[1]);
    for (int p = 0; p < PAGES; p++)                     /* every link, clicked, goes where it says */
        for (int i = 0; ; i++) {
            page_open(p, true), ui.adv = 0, ui.got = ui.all, ln.mum = 0;
            if (i >= ui.rows) break;
            struct row r = ui.row[i];
            if (r.kind != '>' && r.kind != '*') continue;
            scroll_by(r.y - 40), game_click(80, TOP + r.y - ui.scroll + 6);
            CHECK(ui.page == r.arg, "page %d, line %d: %d, not %d", p, i, ui.page, r.arg);
        }
    page_open(PG_HOME, true), ui.got = ui.all, ui.adv = 1, ui.adv_x = 28, ui.adv_y = 128, game_click(28 + 150, 128 + 110), CHECK(ui.page == PG_FILES && !ui.adv, "an advert's OK");
    page_open(PG_GLADYS, true), ui.got = ui.all, typed("where is Edwin"), game_key(13);
    CHECK(!strcmp(ui.answer, gladys_knows[1].answer), "gladys: %s", ui.answer);
    ln.mum_in = 9000, run(900);
    page_open(PG_GUESTS, true), ui.got = ui.all, ui.adv = 0;
    for (int i = 0; i < 7; i++) typed("nice cat. 10/10 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"), game_key(13);
    CHECK(prefs.nguests == GUESTS, "guests");
    advert(), ui.adv = 0;
    page_open(PG_FILES, true), ui.got = ui.all, ln.mum_in = 99999, ui.file = 1, ui.file_got = 0, run(900);
    for (int i = 0; i < 30000 && !ln.mum; i++) run(1);
    CHECK(ln.mum && ui.file_got / 100 == 99, "ninety nine, and then: %d", ui.file_got);
    run(200);
    run(900); CHECK(ui.screen == U_BILL && !ln.state && ln.dropped, "cut off");
    int yes = 0;
    for (int i = 0; i < 300; i++) { ln.state = L_ON, ln.asked = 0, ln.mum = 1, yes += mum_plead(); }
    CHECK(yes > 180 && yes < 295, "five more minutes: %d", yes);
    ln.asked = 5, ln.state = L_ON, ln.mum = 1; CHECK(!mum_plead(), "enough is enough");
    ui.screen = U_DIAL, line_to(L_IDLE), ln.mum = 0, prefs.no_redial = 0, prefs.engaged = 0;
    game_key(13);                                       /* engaged; and it rings again by itself */
    for (int i = 0; i < 20000 && ln.state != L_ON; i++) run(1);
    CHECK(ln.state == L_ON && ui.screen == U_DIAL, "it did not ring again");
    browse(), dialler(), browse(), CHECK(ui.screen == U_WEB, "to the browser and back");
    connect(), CHECK(ui.screen == U_BILL, "put down"), game_key(13);
    put_text(prefs.number, NUMBER, "ring me", 0), connect(), CHECK(!ln.state, "a number of no digits");
    put_text(prefs.number, NUMBER, "1234567890123456789012", 0), connect(), run(400), CHECK(ln.digit == 22, "a long number"), connect();
    ui.screen = U_BILL, line_to(L_IDLE);
    uint32_t r = 9;
    static const uint8_t keys[] = { 13, 8, 27, 28, 29, 30, 31, ' ', 'a', 'z', '~', 13 };
    int seen = 0;
    for (long i = 0; i < 400000; i++) {                 /* and anything at all */
        r = r * 1664525u + 1013904223u;
        unsigned q = r >> 8;
        if (q % 40 == 0) game_click((int)(q / 40 % WEB_W), (int)(q / 40 / WEB_W % WEB_H)), game_release();
        else if (q % 61 == 0) game_key(keys[q / 61 % sizeof keys]);
        run(1);
        if (ui.screen == U_WEB) seen |= 1 << ui.page;
        CHECK(ui.scroll >= 0 && ui.got <= ui.all + 200 && ui.page < PAGES && ui.back_n <= 16 && ui.typed < FIELD, "state");
    }
    CHECK(__builtin_popcount((unsigned)seen) > 8, "pages seen: %x", seen);
    printf("engaged: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
