/* Quiz Night (apps/quiznight) with a pretend system: hundreds of games between
 * the computer's players, and games where every key and click is pressed at
 * random; the questions, the board and the rules hold all the way.
 * "test_quiznight shots DIR" saves pictures. */
#define main game_main
#define QUIZ_TEST
#include <stdint.h>
static char *resource(unsigned int type, uint32_t *n);
#include "apps/quiznight/quiznight.c"
#undef main
static struct app *it;
static int bad, checks;
#define CHECK(c, ...) ({ checks++; if (!(c)) { if (bad++ < 12) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } })
static int app_run(struct app *a) { it = a; return 0; }
static char *resource(unsigned int type, uint32_t *n)
{
    FILE *f = fopen((type & 255) == 'a' ? "build/tests/quiznight_art.bin" : "apps/quiznight/questions.txt", "rb");
    char *s = f ? malloc(1 << 20) : 0;
    *n = s ? (uint32_t)fread(s, 1, 1 << 20, f) : 0;
    if (f)
        fclose(f);
    return s ? realloc(s, *n) : 0;                      /* no zero after it, as in a resource */
}
static void save(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    if (!f)
        return;
    fprintf(f, "P6 %d %d 255\n", it->w, it->h);
    for (int i = 0; i < it->w * it->h; i++)
        fwrite((uint8_t *)&pretend_px[app_canvas.gw][i * 4] + 1, 1, 3, f);
    fclose(f);
}
static void holds(const char *when)
{
    CHECK(gm.turn < PEOPLE && me()->kind, "%s: an empty chair's turn", when);
    for (int i = 0; i < PEOPLE; i++) {
        CHECK(gm.who[i].at < SQUARES && gm.who[i].badges < 64 && gm.who[i].right <= gm.who[i].asked, "%s: guest %d", when, i);
        CHECK(gm.who[i].kind || !gm.who[i].asked, "%s: an empty chair answered", when);
    }
    if (gm.phase == P_ASK || gm.phase == P_SHOW) {
        int right = 0, seen = 0;
        for (int i = 0; i < 4; i++)
            right += !gm.order[i], seen |= 1 << gm.order[i];
        CHECK(right == 1 && seen == 15 && !(gm.gone >> right_place() & 1) && gm.q < quests[gm.cat], "%s: the answers", when);
    }
    if (gm.phase == P_WON)
        CHECK(gm.winner >= 0 && bits(gm.who[gm.winner].badges) >= gm.need, "%s: won with %d badges", when, bits(gm.who[gm.winner].badges));
}
static void chairs(int a, int b, int c, int d) { int k[4] = { a, b, c, d }; for (int i = 0; i < 4; i++) gm.who[i].kind = (uint8_t)k[i]; }

int main(int argc, char **argv)
{
    const char *dir = argc > 2 ? argv[2] : 0;
    int part = argc == 2 ? atoi(argv[1]) : 0;           /* 1: the computers' games; 2: anything pressed */
    game_main();
    cv_new(&app_canvas, it->w, it->h);
    pretend_ticks = 1000;
    it->start(), it->draw();
    CHECK(ready, "no questions");
    for (int c = 0; c < CATS; c++)
        CHECK(quests[c] >= 150, "%s: %d questions", cat_name[c], quests[c]);
    if (dir)
        save(dir, "title");
    /* each question once before any comes twice */
    for (int c = 0; c < CATS; c++) {
        uint8_t seen[PER_CAT] = { 0 };
        chairs(1, 1, 0, 0), gm.turn = 0;
        for (int i = 0; i < quests[c]; i++)
            ask(c, M_TURN, 0), CHECK(!seen[gm.q], "%s: %d again", cat_name[c], gm.q), seen[gm.q] = 1;
        ask(c, M_TURN, 0);
        CHECK(gm.q < quests[c], "a pack used up");
    }
    /* the board: every sort of question four times, and both ways round come to the same place */
    int of[10] = { 0 };
    for (int i = 0; i < SQUARES; i++)
        of[board[i]]++, CHECK(go_to(go_to(i, 1, 5), 0, 5) == i, "round the board");
    for (int c = 0; c < CATS; c++)
        CHECK(of[c] == 4, "%s: %d squares", cat_name[c], of[c]);
    /* the computer's players by themselves */
    static int won[KINDS], notes[8];
    long all = 0, longest = 0;
    int games = part == 2 ? 1 : 240;
    for (int g = 0; g < games; g++) {
        uint32_t t = 0;
        chairs(K_EASY, K_CLEVER, g % 3 ? K_GENIUS : 0, g % 5 ? 0 : K_CLEVER);
        quiz_new(g & 1 ? 6 : 4, g % 7 == 0, t);
        for (; gm.phase != P_WON && t < 60 * 60 * 180; t += 10)
            quiz_tick(t), holds("computers");
        CHECK(gm.phase == P_WON, "game %d never ends", g);
        won[gm.who[MAX(gm.winner, 0)].kind]++;
        all += t, longest = MAX(longest, (long)t);
    }
    printf("quiz night: %d games, %ld minutes each, the longest %ld; won: easy %d, clever %d, genius %d\n", games, all / games / 3600, longest / 3600, won[K_EASY], won[K_CLEVER], won[K_GENIUS]);
    CHECK(part == 2 || won[K_GENIUS] > won[K_EASY], "the genius isn't");
    /* the buzzer */
    chairs(1, 1, 0, 0), quiz_new(6, false, 0);
    ask(2, M_ALL, 100);
    quiz_answer(0, 101);
    CHECK(gm.phase == P_ASK, "answered with no buzzer");
    quiz_buzz(2, 102);
    CHECK(gm.buzzed < 0, "an empty chair buzzed");
    quiz_buzz(1, 102), quiz_buzz(0, 103);
    CHECK(gm.buzzed == 1, "the first has it");
    quiz_answer((right_place() + 1) % 4, 110);
    CHECK(gm.phase == P_ASK && gm.buzzed < 0 && bits(gm.gone) == 1, "wrong: the other may try");
    quiz_buzz(1, 111);
    CHECK(gm.buzzed < 0, "not twice");
    quiz_buzz(0, 112), quiz_answer(right_place(), 120);
    CHECK(gm.phase == P_SHOW && gm.who[0].badges == 4 && !gm.who[1].badges, "the badge");
    /* three in a row, and the last question */
    chairs(1, 1, 0, 0), quiz_new(6, false, 0);
    int who = gm.turn;
    for (int i = 0; i < 3; i++) {
        CHECK(gm.turn == who, "go %d", i);
        ask(i, M_TURN, 1000), quiz_answer(right_place(), 1010), quiz_on(1100);
    }
    CHECK(gm.turn != who && bits(gm.who[who].badges) == 3, "then somebody else");
    gm.who[who].badges = 63, next_turn(2000);
    CHECK(gm.turn == who && gm.phase == P_NOTE && gm.mode == M_LAST, "the last question");
    quiz_on(2100), quiz_answer(-1, 2200), quiz_on(2300);
    CHECK(gm.winner < 0 && gm.turn != who, "not won with no answer");
    next_turn(2400), quiz_on(2500), quiz_answer(right_place(), 2600), quiz_on(2700);
    CHECK(gm.phase == P_WON && gm.winner == who, "won");
    /* anything at all pressed */
    srand(5);
    int phases = 0, ends = 0;
    for (int n = 0; n < (part == 1 ? 0 : 30000); n++) {
        if (title && n % 50 == 0)
            chairs(1, rand() % 5, 1 + rand() % 4, rand() % 5);
        pretend_ticks += rand() % 12;
        it->tick();
        if (n % 16 == 0)
            it->draw();
        int r = rand() % 10;
        if (r < 4 && nspots) {
            int k = rand() % nspots;
            it->press((spots[k].x + 3) * Z, (spots[k].y + 3) * Z, 1, 0);
        } else if (r < 6) {
            it->press(rand() % W, rand() % H, 1, 0);
        } else {
            static const char ks[] = " 1234\r\x1c\x1dqpzm\x1b\x08" "56Ab\t";
            it->key(ks[rand() % (sizeof ks - 1)], 0, 0);
        }
        if (n % 900 == 0)
            it->menus(), it->command(129 + rand() % 3, 1 + rand() % 5);
        if (!title)
            holds("anything"), phases |= 1 << gm.phase, ends += gm.phase == P_WON;
        for (int i = 0; i < PEOPLE; i++)
            CHECK(!gm.who[i].name[NAME_LEN], "a long name");
        if (dir && !title && n % 97 == 0) {
            char s[20];
            snprintf(s, sizeof s, "p%d", gm.phase), it->draw(), save(dir, s);
        }
    }
    if (dir) {                                          /* the screens that chance may leave out */
        title = false, chairs(1, 1, 1, 0), quiz_new(6, false, 0), now = 100, name_all();
        gm.who[0].badges = 21, gm.who[1].badges = 6, gm.die = 4, gm.who[gm.turn].at = 20, gm.phase = P_CHOOSE;
        it->draw(), save(dir, "way");
        ask(0, M_ALL, now), quiz_buzz(1, now), it->draw(), save(dir, "all");
        gm.phase = P_WON, gm.winner = 2, it->draw(), save(dir, "won");
    }
    CHECK(part == 1 || phases == 511, "phases seen: %x", phases);
    /* what a damaged file says */
    for (int i = 0; i < 20000; i++) {
        uint8_t *p = (uint8_t *)&gm;
        for (unsigned k = 0; k < sizeof gm; k++)
            p[k] = (uint8_t)rand();
        if (quiz_sane())
            CHECK(gm.turn < PEOPLE, "sane?");
    }
    printf("quiz night: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
