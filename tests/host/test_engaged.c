/* Engaged Tone (apps/engaged) by itself: getting through, every page down the
 * wire, the clock and the bill, and then anything pressed at all.
 *   test_engaged art.bin [DIR]     DIR: pictures as well */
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
static const char *dir;
static void shot(const char *name)
{
    static uint8_t px[SW * 2 * 3];
    char p[300];
    game_draw();
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6 %d %d 255\n", SW * 2, SH * 2);
    for (int y = 0; y < SH * 2; y++) {
        for (int x = 0; x < SW * 2; x++) for (int k = 0; k < 3; k++) px[x * 3 + k] = (uint8_t)(scr[y / 2][x / 2] >> (16 - 8 * k));
        fwrite(px, 1, sizeof px, f);
    }
    fclose(f);
}
static void run(int n) { while (n--) game_step(); }
static void typed(const char *s) { for (; *s; s++) game_key(*s); }
static int online(void)
{
    int tries = 0;
    if (ui.screen == U_BILL) game_key(13);
    while (ui.screen == U_DESK && tries < 9) {
        if (!ln.state) tries++, game_key(13);
        run(1);
    }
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
    dir = argc > 2 ? argv[2] : 0;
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
            if (*t == '=' || *t == '.' || *t == '>' || *t == '~') CHECK(words_wide(t) < PAGE_W - 24, "too wide: %s", t);
            if (*t == '#') CHECK(words_wide(t + 1) < PAGE_W - 12, "too wide: %s", t);
        }
    for (int i = 0; i < ADVERTS; i++) CHECK(words_wide(adverts[i].a) < 190 && words_wide(adverts[i].b) < 190 && words_wide(adverts[i].title) < 172, "advert %d: %d %d", i, words_wide(adverts[i].a), words_wide(adverts[i].b));
    for (int i = 0; i < 6; i++) CHECK(words_wide(mum_says[i][0]) < 242 && words_wide(mum_says[i][1]) < 242, "mum %d: %d", i, words_wide(mum_says[i][1]));
    for (int i = 0; i < (int)(sizeof chat_idle / sizeof *chat_idle); i++) CHECK(words_wide(chat_idle[i]) < 290, "chat: %s", chat_idle[i]);
    for (int i = 0; i < (int)(sizeof chat_back / sizeof *chat_back); i++) CHECK(words_wide(chat_back[i]) < 290, "chat: %s", chat_back[i]);
    for (int i = 0; i < (int)(sizeof chat_knows / sizeof *chat_knows); i++) CHECK(slen(chat_knows[i].back) < 63 && words_wide(chat_knows[i].back) < 290, "chat: %s", chat_knows[i].back);
    for (int i = 0; i < (int)(sizeof gladys_knows / sizeof *gladys_knows); i++) CHECK(slen(gladys_knows[i].answer) < 149, "gladys: %s", gladys_knows[i].word);
    for (int i = 0; i < (int)(sizeof gladys_else / sizeof *gladys_else); i++) CHECK(slen(gladys_else[i]) < 149, "gladys: %s", gladys_else[i]);
    CHECK(same_word("Is EDWIN in", "edwin") && same_word("cats?", "cat") && !same_word("which", "hi") && !same_word("ed", "edwin"), "words");

    game_first(), shot("desk");
    game_key(13), run(300);
    CHECK(ln.state == L_BUSY, "the first time it is engaged");
    shot("busy");
    int k = online();
    CHECK(k == 1, "and then it is not: %d", k);
    hang_up(), line_to(L_IDLE), game_key(13);
    int most = 0;
    for (int i = 0; i < 60; i++) {
        int c = online();
        most = c > most ? c : most;
        run(120), game_click(200, 8);
        CHECK(ui.screen == U_BILL && ln.state == L_IDLE && ui.bill_p == ui.bill_min * 4 + 17, "the bill");
    }
    CHECK(most >= 2 && most <= 4, "engaged %d times at most", most);
    prefs.engaged = 2;
    game_key(13), dice = 5, game_key(13);
    for (int s = 0; s < 2000 && ln.state != L_SCREECH; s++) { if (!ln.state) game_key(13); run(1); }
    run(330), shot("screech");
    online(), run(150), shot("half");
    long slow[2];
    for (int v = 0; v < 2; v++) {                       /* every page, at the slowest and the fastest */
        slow[v] = 0, ln.speed = (uint8_t)(v ? 3 : 0);
        for (int p = 0; p < PAGES; p++) {
            page_open(p, true), ui.adv = 0;
            CHECK(ui.tall < 1200 && ui.rows < NLINES, "%d: %d tall", p, ui.tall);
            for (int i = 0; i < 9000 && loading(); i++) { ln.mum_in = 5000, slow[v]++; run(1); if (i % 97 == 0) game_draw(); if (p == PG_EDWIN && i == 420 && v) shot("edhalf"); }
            CHECK(!loading() || p == PG_CHAT, "page %d never came", p);
            if (p == PG_CHAT) typed("hello from me"), game_key(13), ln.mum_in = 9000, run(1500);
            ui.adv = 0;
            char name[20];
            if (v) sprintf(name, "p%d", p), shot(name), scroll_by(170), sprintf(name, "p%db", p), shot(name), scroll_by(9999), game_draw();
        }
    }
    CHECK(slow[0] > 2 * slow[1] && slow[0] < 12 * 60 * 40, "%ld and %ld ticks", slow[0], slow[1]);
    for (int p = 0; p < PAGES; p++)                     /* every link, clicked, goes where it says */
        for (int i = 0; ; i++) {
            page_open(p, true), ui.adv = 0, ui.got = ui.all, ln.mum = 0;
            if (i >= ui.rows) break;
            struct row r = ui.row[i];
            if (r.kind != '>' && r.kind != '*') continue;
            scroll_by(r.y - 40), game_click(60, TOP + r.y - ui.scroll + 6);
            CHECK(ui.page == r.arg, "page %d, line %d: %d, not %d", p, i, ui.page, r.arg);
        }
    page_open(PG_HOME, true), ui.got = ui.all, ui.adv = 1, ui.adv_x = 28, ui.adv_y = 128, game_click(105, 189), CHECK(ui.page == PG_FILES && !ui.adv, "an advert's OK");
    page_open(PG_GLADYS, true), ui.got = ui.all, typed("where is Edwin"), game_key(13);
    CHECK(!strcmp(ui.answer, gladys_knows[1].answer), "gladys: %s", ui.answer);
    ln.mum_in = 9000, run(900), shot("gladys");
    page_open(PG_GUESTS, true), ui.got = ui.all, ui.adv = 0;
    for (int i = 0; i < 7; i++) typed("nice cat. 10/10 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"), game_key(13);
    CHECK(prefs.nguests == GUESTS, "guests"); shot("guests");
    advert(), shot("advert"), ui.adv = 0;
    page_open(PG_FILES, true), ui.got = ui.all, ln.mum_in = 99999, ui.file = 1, ui.file_got = 0, run(900), shot("file");
    for (int i = 0; i < 30000 && !ln.mum; i++) run(1);
    CHECK(ln.mum && ui.file_got / 100 == 99, "ninety nine, and then: %d", ui.file_got);
    run(200), shot("mum");
    run(900); CHECK(ui.screen == U_BILL && !ln.state && ln.dropped, "cut off"); shot("bill");
    int yes = 0;
    for (int i = 0; i < 300; i++) { ln.state = L_ON, ln.asked = 0, ln.mum = 1, yes += mum_plead(); }
    CHECK(yes > 180 && yes < 295, "five more minutes: %d", yes);
    ln.asked = 5, ln.state = L_ON, ln.mum = 1; CHECK(!mum_plead(), "enough is enough");
    ui.screen = U_BILL, line_to(L_IDLE);
    uint32_t r = 9;
    static const uint8_t keys[] = { 13, 8, 27, 28, 29, 30, 31, ' ', 'a', 'z', '~', 13 };
    int seen = 0;
    for (long i = 0; i < 400000; i++) {                 /* and anything at all */
        r = r * 1664525u + 1013904223u;
        unsigned q = r >> 8;
        if (q % 40 == 0) game_click((int)(q / 40 % SW), (int)(q / 40 / SW % SH)), game_release();
        else if (q % 61 == 0) game_key(keys[q / 61 % sizeof keys]);
        run(1);
        if (i % 199 == 0) game_draw();
        if (ui.screen == U_WEB) seen |= 1 << ui.page;
        CHECK(ui.scroll >= 0 && ui.got <= ui.all + 200 && ui.page < PAGES && ui.back_n <= 16 && ui.typed < FIELD, "state");
    }
    CHECK(__builtin_popcount((unsigned)seen) > 8, "pages seen: %x", seen);
    printf("engaged: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
