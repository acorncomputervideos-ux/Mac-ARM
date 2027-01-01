/*
 * Quiz Night: a general knowledge quiz round a board, for two to four at one
 * computer, people or not (original code, board, questions and pictures;
 * docs/NATIVE.md). rules.h plays it, table.h draws it, questions.txt asks.
 */
#define THIS_GAME TG_QUIZ
#include "apps/common/app.h"
#include "src/ui/edwin.h"
#include "apps/quiznight/art.gen.h"
#include "apps/common/small.h"
#include "rules.h"
#include "table.h"

enum { M_GAME = 129, M_EDIT, M_OPTIONS };
enum { I_NEW = 1, I_AGAIN, I_HOW = 4, I_FORGET = 5, I_QUIT = 7 };
enum { O_SOUND = 1 };
#define QN_MAGIC 0x516e3032u
static struct { uint32_t magic, used[CATS][WORDS]; struct game g; uint8_t need, slow, mute, going; } prefs;
static bool title = true, ready;
static uint32_t last_tick;

static int quiz_rand(int n) { return cv_rand(n); }
static void quiz_sound(int id) { app_sound(id); }

static void keep(void)
{
    prefs.magic = QN_MAGIC, prefs.g = gm, prefs.need = opt_need, prefs.slow = opt_slow, prefs.mute = app_mute;
    prefs.going = (title ? can_go_on : gm.phase != P_WON && ready);
    memcpy(prefs.used, used, sizeof used);
    app_save("Quiz Night", &prefs, sizeof prefs);
}
static void name_all(void)
{
    static const char *const names[PEOPLE] = { "Red", "Blue", "Green", "Gold" };
    for (int i = 0; i < PEOPLE; i++)
        if (!gm.who[i].name[0])
            ksnprintf(gm.who[i].name, sizeof gm.who[i].name, "%s", names[i]);
}
static void play(void)
{
    int n = 0;
    for (int i = 0; i < PEOPLE; i++)
        n += gm.who[i].kind != K_NONE;
    if (n < 2 || !ready)
        return;
    editing = -1, title = can_go_on = false;
    name_all();
    quiz_new(opt_need, opt_slow, now);
    keep();
}
static void go_home(void)
{
    can_go_on = !title && ready && gm.phase != P_WON;
    title = true, editing = -1;
    keep();
}
static void act(int id)
{
    bool mine = !title && person(gm.turn);
    if (title) {
        if (id != S_NAME + editing && editing >= 0)
            editing = -1, name_all();
        if (id == S_START) {
            play();
        } else if (id == S_GO_ON && can_go_on) {
            title = can_go_on = false;
            if (gm.phase != P_NOTE && gm.phase != P_SHOW)     /* a question half asked isn't asked again */
                begin_turn(now);
            else
                gm.since = now;
        } else if (id == S_LENGTH) {
            opt_need = opt_need == 6 ? 4 : 6;
        } else if (id == S_TIME) {
            opt_slow = !opt_slow;
        } else if (id >= S_KIND && id < S_KIND + PEOPLE) {
            struct guest *g = &gm.who[id - S_KIND];
            g->kind = (uint8_t)((g->kind + 1) % KINDS);
            can_go_on = false;
        } else if (id >= S_NAME && id < S_NAME + PEOPLE) {
            editing = id - S_NAME;
        }
    } else if (id == S_DIE && mine) {
        quiz_roll(now);
    } else if ((id == S_WAY || id == S_WAY + 1) && mine) {
        quiz_way(id - S_WAY, now);
    } else if (id >= S_CAT && id < S_CAT + CATS && mine) {
        quiz_pick(id - S_CAT, now);
    } else if (id == S_NEXT) {
        quiz_on(now);
    } else if (id == S_AGAIN) {
        play();
    } else if (id == S_HOME) {
        go_home();
    } else if (id >= S_GUEST && id < S_GUEST + PEOPLE && person(id - S_GUEST)) {
        quiz_buzz(id - S_GUEST, now);
    } else if (id >= S_OPTION && id < S_OPTION + 4 && gm.phase == P_ASK) {
        if (gm.mode == M_ALL && gm.buzzed < 0 && people() == 1)       /* alone against the computer: a number is a buzz too */
            for (int i = 0; i < PEOPLE; i++)
                if (person(i))
                    quiz_buzz(i, now);
        int who = answering();
        if (who >= 0 && person(who))
            quiz_answer(id - S_OPTION, now);
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    int id = spot_at(x / Z, y / Z);
    if (id || editing >= 0)
        act(id);
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (title && editing >= 0) {
        char *s = gm.who[editing].name;
        int n = (int)strlen(s);
        if (ch == 8 && n)
            s[n - 1] = 0;
        else if (ch >= 32 && ch < 127 && n < NAME_LEN)
            s[n] = (char)ch, s[n + 1] = 0;
        else if (ch == 13 || ch == 3 || ch == 27)
            editing = -1, name_all();
        else if (ch == 9) {
            name_all();
            for (int i = 0; i < PEOPLE; i++) {
                editing = (editing + 1) % PEOPLE;
                if (gm.who[editing].kind)
                    break;
            }
        }
        can_go_on = false;
        app_dirty = true;
        return;
    }
    if (title) {
        if (ch == 13 || ch == 3)
            act(can_go_on ? S_GO_ON : S_START);
        return;
    }
    if (ch >= 'A' && ch <= 'Z')
        ch += 32;
    if (gm.phase == P_ASK && gm.mode == M_ALL && gm.buzzed < 0)
        for (int i = 0; i < PEOPLE; i++)
            if (ch == buzzer[i] + 32 && person(i)) {
                quiz_buzz(i, now);
                app_dirty = true;
                return;
            }
    if (ch >= '1' && ch <= '6') {
        act(gm.phase == P_PICK ? S_CAT + ch - '1' : ch <= '4' ? S_OPTION + ch - '1' : 0);
    } else if (ch == 28 || ch == 29) {
        act(S_WAY + (left_way() ^ (ch == 29)));
    } else if (ch == ' ' || ch == 13 || ch == 3) {
        if (gm.phase == P_ROLL)
            act(S_DIE);
        else if (gm.phase == P_NOTE || gm.phase == P_SHOW)
            act(S_NEXT);
        else if (gm.phase == P_WON && now - gm.since > 60)
            act(S_AGAIN);
    }
}
static void tick(void)
{
    static int bar, was_turn = -1;
    uint32_t t = TickCount();
    now += MIN(t - last_tick, 10u);                     /* a menu held open, or another program in front, isn't thinking time */
    last_tick = t;
    Point p;
    GetMouse(&p);
    int h = p.h < 0 || p.v < 0 ? 0 : spot_at(p.h / Z, p.v / Z);
    if (h != hover)
        hover = h, app_dirty = true;
    if (title) {
        if (now / 12 != (uint32_t)bar)
            bar = (int)(now / 12), app_dirty = true;
        return;
    }
    if (quiz_tick(now))
        app_dirty = true;
    if (me()->kind == K_PERSON)
        trophy_if(gm.streak >= 3, 3), trophy_if(bits(me()->badges) == 6, 2);
    if (gm.phase == P_WON && gm.who[gm.winner].kind == K_PERSON) {
        trophy_won(0);
        for (int i = 0; i < PEOPLE; i++)
            trophy_if(gm.who[i].kind > K_PERSON, 1);
    }
    int b = gm.phase == P_WON || gm.phase == P_CHOOSE ? (int)(now / 3) : gm.phase == P_MOVE || gm.phase == P_ROLLING ? (int)now : (int)(now / 6);
    if (b != bar)
        bar = b, app_dirty = true;
    if (gm.turn != was_turn)
        was_turn = gm.turn, keep();
}
/* the small screen, on the window */
static void show(void)
{
    for (int y = 0; y < SH; y++) {
        uint32_t *row = cv_px + (size_t)(y * Z * W);
        for (int x = 0; x < SW; x++)
            row[x * 2] = row[x * 2 + 1] = __builtin_bswap32(scr[y][x]);
        memcpy(row + W, row, (size_t)W * 4);
    }
}
static void draw(void)
{
    nspots = 0;
    if (!ready) {
        cv_rect(0, 0, W, H, INK);
        cv_font(kFontSans, 18, bold);
        cv_centre(W / 2, H / 2, "Quiz Night can't find its questions. Get it again from Corner Shop.", 0xffffff);
        return;
    }
    if (title) {
        draw_title();
    } else if (gm.phase == P_ASK || gm.phase == P_SHOW) {
        blit(P_PUB, 0, 0, false, 0, 0);
        draw_question();
    } else if (gm.phase == P_WON) {
        blit(P_PUB, 0, 0, false, 0, 0);
        draw_won();
    } else {
        blit(P_TABLE, 0, 0, false, 0, 0);
        draw_people();
        draw_middle();
        draw_pawns();
        draw_hint();
    }
    show();
}
static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (title) DisableItem(g, I_AGAIN);
    else EnableItem(g, I_AGAIN);
    CheckItem(o, O_SOUND, !app_mute);
}
static void tell(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void command(int menu, int item)
{
    if (menu == M_GAME)
        switch (item) {
        case I_NEW: go_home(); break;
        case I_AGAIN: if (!title) play(); break;
        case I_HOW:
            tell("Roll, choose a way, and answer. A right answer wins that square's badge and another go, three times at most. With the badges, "
                 "answer one last question to win. All play: press your buzzer first. Edwin: who knows?");
            break;
        case I_FORGET: memset(used, 0, sizeof used); keep(); break;
        case I_QUIT: app_quit = true; break;
        }
    else if (menu == M_OPTIONS && item == O_SOUND)
        app_mute = !app_mute;
    app_dirty = true;
}
static bool closing(void) { keep(); return true; }

#ifndef QUIZ_TEST
static char *resource(OSType type, uint32_t *n)
{
    Handle h = GetResource(type, 128);
    if (!h)
        return 0;
    HLock(h);
    *n = (uint32_t)GetHandleSize(h);
    return (char *)Gn(rd32(h), *n);
}
#endif
static void start(void)
{
    uint32_t n = 0;
    char *s = resource(FOUR_CC('Q', 'u', 'i', 'z'), &n);
    uint32_t m = 0;
    const uint8_t *art = (const uint8_t *)resource(FOUR_CC('N', 'f', 'Q', 'a'), &m);
    now = 1000, last_tick = TickCount();
    ready = s && art && art_open(art, m) && quiz_read(s, n) > 0;
    for (int c = 0; c < CATS; c++)
        ready = ready && quests[c] >= 4;
    if (app_load("Quiz Night", &prefs, sizeof prefs) == (int32_t)sizeof prefs && prefs.magic == QN_MAGIC && (gm = prefs.g, quiz_sane())) {
        memcpy(used, prefs.used, sizeof used);
        opt_need = prefs.need == 4 ? 4 : 6, opt_slow = prefs.slow != 0, app_mute = prefs.mute != 0;
        can_go_on = prefs.going;
        if (gm.phase == P_SHOW || gm.phase == P_NOTE || gm.cat >= CATS || gm.winner >= 0)
            gm.phase = P_ROLL;                           /* its clock was another day's */
    } else {
        memset(&gm, 0, sizeof gm);
        gm.who[0].kind = K_PERSON, gm.who[1].kind = K_PERSON, gm.who[2].kind = K_CLEVER;
        ksnprintf(gm.who[2].name, sizeof gm.who[2].name, "Professor");
        name_all();
    }
}

int main(void)
{
    static struct app a = { .name = "Quiz Night", .creator = FOUR_CC('N', 'f', 'Q', 'n'), .w = W, .h = H, .period = 2, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing };
    return app_run(&a);
}
