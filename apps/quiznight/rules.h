#pragma once
/*
 * Quiz Night's rules (original; docs/NATIVE.md): the board, the turns, the
 * questions and the computer's players. No drawing and no system calls, so
 * that tests/host/test_quiznight.c can play it by itself. Time is `now`, in
 * ticks (60 a second), and `quiz_rand` is the program's.
 */
enum { CATS = 6, PEOPLE = 4, SQUARES = 30, PER_CAT = 256, WORDS = PER_CAT / 32, NAME_LEN = 12 };
enum { SQ_START = CATS, SQ_ANY, SQ_ALL, SQ_DIP };       /* below CATS: a question of that sort */
enum { K_NONE, K_PERSON, K_EASY, K_CLEVER, K_GENIUS, KINDS };
enum { P_ROLL, P_ROLLING, P_CHOOSE, P_MOVE, P_PICK, P_ASK, P_SHOW, P_NOTE, P_WON };
enum { M_TURN, M_ALL, M_LAST };                         /* whose question: the player's, everybody's, the last */
enum { A_NEXT, A_ROLL, A_ASK, A_PICK, A_ALL };          /* what comes after a note */
enum { SND_ROLL = 200, SND_STEP, SND_RIGHT, SND_WRONG, SND_BUZZ, SND_BADGE, SND_WIN, SND_PAW };
static const uint8_t board[SQUARES] = {                 /* clockwise from the top left corner */
    SQ_START, 0, 1, 2, SQ_DIP, 3, 4, 5, 0, SQ_ANY, 1, 2, 3, 4, 5,
    SQ_ALL, 0, 1, 2, 3, SQ_ALL, 4, 5, 0, SQ_DIP, 1, 2, 3, 4, 5,
};
static const char *const cat_name[CATS] = { "The World", "Long Ago", "Nature & Science", "Music & Screen", "Words & Books", "Sport & Play" };

struct question { const char *ask, *say[4]; };          /* say[0] is right */
static struct question quest[CATS][PER_CAT];
static int quests[CATS];

struct guest { char name[NAME_LEN + 1]; uint8_t kind, at, badges, miss, nudge; uint16_t right, asked; };
struct game {
    struct guest who[PEOPLE];
    uint8_t need, slow, phase, turn, die, way, steps, streak, mode, cat, q, after;
    uint8_t order[4], gone;                             /* where each answer is shown; those taken away (bits by place) */
    int8_t said, buzzed, winner;                        /* the place chosen; who has the buzzer */
    uint8_t out;                                        /* everybody's question: who was wrong (bits) */
    uint32_t since, until, think;
    uint32_t buzz_at[PEOPLE];
    char note[128];
};
static struct game gm;
static uint32_t used[CATS][WORDS];                          /* the questions already asked: also in later games */

static int quiz_rand(int n);
static void quiz_sound(int id);

static int bits(unsigned v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static struct guest *me(void) { return &gm.who[gm.turn]; }
static bool person(int i) { return gm.who[i].kind == K_PERSON; }
static int people(void) { int n = 0; for (int i = 0; i < PEOPLE; i++) n += person(i); return n; }
static int knows(int kind) { return kind == K_EASY ? 42 : kind == K_CLEVER ? 64 : 84; }   /* per cent */
static int go_to(int at, int way, int n) { return (at + (way ? n : SQUARES - n)) % SQUARES; }
static int right_place(void) { for (int i = 0; i < 4; i++) if (!gm.order[i]) return i; return 0; }
static void phase(int p, uint32_t now) { gm.phase = (uint8_t)p, gm.since = now, gm.think = now + 45 + (uint32_t)quiz_rand(40); }
static void note(int after, uint32_t now) { gm.after = (uint8_t)after; phase(P_NOTE, now); }

/* "# Title" begins a sort; "question|right|wrong|wrong|wrong"; the text is cut up where it is. */
static int quiz_read(char *s, uint32_t len)
{
    int cat = -1, all = 0;
    for (char *end = s + len; s < end;) {
        char *e = s, *part[5];
        while (e < end && *e != '\n')
            e++;
        if (e == end)
            break;
        *e = 0;
        if (*s == '#') {
            cat++;
        } else if (*s && *s != ';' && cat >= 0 && cat < CATS && quests[cat] < PER_CAT) {
            int n = 0;
            part[n++] = s;
            for (char *p = s; *p; p++)
                if (*p == '|') {
                    *p = 0;
                    if (n < 5)
                        part[n] = p + 1;
                    n++;
                }
            if (n == 5)
                quest[cat][quests[cat]++] = (struct question){ part[0], { part[1], part[2], part[3], part[4] } }, all++;
        }
        s = e + 1;
    }
    return all;
}

static void ask(int cat, int mode, uint32_t now)
{
    int free = 0, n = quests[cat];
    for (int i = 0; i < n; i++)
        free += !(used[cat][i / 32] >> i % 32 & 1);
    if (!free)                                          /* all of them heard: from the top */
        memset(used[cat], 0, sizeof used[cat]), free = n;
    int k = quiz_rand(free), q = 0;
    for (;; q++)
        if (!(used[cat][q / 32] >> q % 32 & 1) && !k--)
            break;
    used[cat][q / 32] |= 1u << q % 32;
    gm.cat = (uint8_t)cat, gm.q = (uint8_t)q, gm.mode = (uint8_t)mode;
    for (int i = 0; i < 4; i++)
        gm.order[i] = (uint8_t)i;
    for (int i = 3; i > 0; i--) {
        int j = quiz_rand(i + 1), t = gm.order[i];
        gm.order[i] = gm.order[j], gm.order[j] = (uint8_t)t;
    }
    gm.said = gm.buzzed = -1, gm.gone = gm.out = 0;
    if (mode != M_ALL && me()->nudge) {                 /* Edwin's help: two wrong ones go */
        me()->nudge = 0;
        while (bits(gm.gone) < 2) {
            int i = quiz_rand(4);
            if (gm.order[i])
                gm.gone |= (uint8_t)(1 << i);
        }
        quiz_sound(SND_PAW);
    }
    phase(P_ASK, now);
    gm.until = gm.slow ? 0 : now + 30 * 60;
    gm.think = now + 150 + (uint32_t)quiz_rand(120);
    if (mode == M_ALL) {
        if (!gm.until)                                   /* with nobody sure, it has to end some time */
            gm.until = now + 60 * 60;
        for (int i = 0; i < PEOPLE; i++) {
            int k = knows(gm.who[i].kind);
            bool will = gm.who[i].kind > K_PERSON && quiz_rand(100) < k;
            gm.buzz_at[i] = will ? now + 260 + (uint32_t)quiz_rand(700 - 5 * k) : 0;
        }
    }
}

static void begin_turn(uint32_t now)
{
    gm.streak = 0;
    if (bits(me()->badges) >= gm.need) {
        gm.cat = (uint8_t)quiz_rand(CATS);
        ksnprintf(gm.note, sizeof gm.note, "%s has all the badges. Get this one right and the night is won!", me()->name);
        gm.mode = M_LAST;
        note(A_ASK, now);
        return;
    }
    phase(P_ROLL, now);
}
static void next_turn(uint32_t now)
{
    for (int i = 0; i < 3 * PEOPLE; i++) {
        gm.turn = (uint8_t)((gm.turn + 1) % PEOPLE);
        if (!me()->kind)
            continue;
        if (!me()->miss)
            break;
        me()->miss--;
    }
    begin_turn(now);
}
static void quiz_new(int need, bool slow, uint32_t now)
{
    gm.need = (uint8_t)need, gm.slow = slow, gm.winner = -1, gm.said = gm.buzzed = -1, gm.note[0] = 0;
    for (int i = 0; i < PEOPLE; i++) {
        struct guest *g = &gm.who[i];
        g->at = g->badges = g->miss = g->nudge = 0, g->right = g->asked = 0;
    }
    gm.turn = (uint8_t)quiz_rand(PEOPLE);
    next_turn(now);
}

static void quiz_roll(uint32_t now)
{
    if (gm.phase != P_ROLL)
        return;
    gm.die = (uint8_t)(1 + quiz_rand(6));
    quiz_sound(SND_ROLL);
    phase(P_ROLLING, now);
}
static void quiz_way(int way, uint32_t now)
{
    if (gm.phase != P_CHOOSE)
        return;
    gm.way = way != 0, gm.steps = gm.die;
    phase(P_MOVE, now);
}

/* Edwin's paw: something nice, or not. */
static void dip(uint32_t now)
{
    struct guest *g = me();
    int least = 0, other = 0, n = 0;
    for (int i = 0; i < PEOPLE; i++)
        if (i != gm.turn && gm.who[i].kind) {
            least += bits(gm.who[i].badges) > bits(g->badges);
            if (!quiz_rand(++n))
                other = i;
        }
    quiz_sound(SND_PAW);
    switch (least == n ? 5 : quiz_rand(5)) {
    case 0:
        ksnprintf(gm.note, sizeof gm.note, "Edwin bats the die back to %s. Have another go!", g->name);
        note(A_ROLL, now);
        return;
    case 1:
        for (int i = 1; i < SQUARES; i++) {
            int to = (g->at + i) % SQUARES;
            if (board[to] < CATS && !(g->badges >> board[to] & 1)) {
                g->at = (uint8_t)to, gm.cat = board[to], gm.mode = M_TURN;
                break;
            }
        }
        ksnprintf(gm.note, sizeof gm.note, "Edwin carries %s off by the scruff to %s.", g->name, cat_name[gm.cat]);
        note(A_ASK, now);
        return;
    case 2: {
        int t = g->at;
        g->at = gm.who[other].at, gm.who[other].at = (uint8_t)t;
        ksnprintf(gm.note, sizeof gm.note, "Edwin chases his tail round the board. %s and %s change places.", g->name, gm.who[other].name);
        note(A_NEXT, now);
        return;
    }
    case 3:
        g->miss = 1;
        ksnprintf(gm.note, sizeof gm.note, "Edwin has gone to sleep on %s. You can't move a sleeping cat: miss a go.", g->name);
        note(A_NEXT, now);
        return;
    case 5:
        for (int c = quiz_rand(CATS), i = 0; i < CATS; i++, c = (c + 1) % CATS)
            if (!(g->badges >> c & 1)) {
                g->badges |= (uint8_t)(1 << c);
                ksnprintf(gm.note, sizeof gm.note, "Edwin feels sorry for %s, and drops a badge at your feet: %s.", g->name, cat_name[c]);
                note(A_NEXT, now);
                return;
            }
        __attribute__((fallthrough));                   /* they have them all */
    default:
        g->nudge = 1;
        ksnprintf(gm.note, sizeof gm.note, "Edwin likes %s. He'll push two wrong answers off the table next time.", g->name);
        note(A_ROLL, now);
        return;
    }
}
static void land(uint32_t now)
{
    int sq = board[me()->at];
    if (sq < CATS) {
        ask(sq, M_TURN, now);
    } else if (sq == SQ_ANY) {
        phase(P_PICK, now);
    } else if (sq == SQ_DIP) {
        dip(now);
    } else if (sq == SQ_ALL) {
        gm.cat = (uint8_t)quiz_rand(CATS);
        ksnprintf(gm.note, sizeof gm.note, "A question for everybody! First to the buzzer answers, and there's a badge in it.");
        note(A_ALL, now);
    } else {
        ksnprintf(gm.note, sizeof gm.note, "%s is back at the start, and gets another go.", me()->name);
        note(A_ROLL, now);
    }
}
static void quiz_pick(int cat, uint32_t now)
{
    if (gm.phase == P_PICK && cat >= 0 && cat < CATS)
        ask(cat, M_TURN, now);
}

static int answering(void) { return gm.mode == M_ALL ? gm.buzzed : gm.turn; }     /* -1: nobody yet */
static void quiz_buzz(int i, uint32_t now)
{
    if (gm.phase != P_ASK || gm.mode != M_ALL || gm.buzzed >= 0 || i < 0 || i >= PEOPLE || !gm.who[i].kind || gm.out >> i & 1)
        return;
    gm.buzzed = (int8_t)i;
    gm.until = now + 10 * 60;
    gm.think = now + 70;
    quiz_sound(SND_BUZZ);
}
static bool all_out(void)
{
    for (int i = 0; i < PEOPLE; i++)
        if (gm.who[i].kind && !(gm.out >> i & 1))
            return false;
    return true;
}
/* Place 0 to 3, or -1: no answer. */
static void quiz_answer(int place, uint32_t now)
{
    int who = answering();
    if (gm.phase != P_ASK || (place >= 0 && gm.gone >> place & 1) || place > 3 || (who < 0 && place >= 0))
        return;
    bool ok = place >= 0 && !gm.order[place];
    gm.said = (int8_t)place;
    if (who >= 0)
        gm.who[who].asked++, gm.who[who].right = (uint16_t)(gm.who[who].right + ok);
    if (gm.mode == M_ALL) {
        if (ok) {
            struct guest *g = &gm.who[who];
            int c = gm.cat;
            for (int i = 0; i < CATS && g->badges >> c & 1; i++)
                c = (c + 1) % CATS;
            if (g->badges >> c & 1)
                ksnprintf(gm.note, sizeof gm.note, "%s gets it, and has every badge already!", g->name);
            else
                ksnprintf(gm.note, sizeof gm.note, "%s gets it, and a badge: %s.", g->name, cat_name[c]);
            g->badges |= (uint8_t)(1 << c);
        } else if (who >= 0) {
            gm.out |= (uint8_t)(1 << who);
            if (place >= 0)
                gm.gone |= (uint8_t)(1 << place);
            quiz_sound(SND_WRONG);
            if (!all_out()) {                           /* the rest may still have it */
                gm.buzzed = gm.said = -1;
                gm.until = now + 15 * 60;
                for (int i = 0; i < PEOPLE; i++)
                    if (gm.buzz_at[i])
                        gm.buzz_at[i] = MAX(gm.buzz_at[i], now + 90 + (uint32_t)quiz_rand(60));
                return;
            }
            ksnprintf(gm.note, sizeof gm.note, "Nobody got it.");
        } else {
            ksnprintf(gm.note, sizeof gm.note, "Nobody got it.");
        }
        gm.after = A_NEXT;
    } else if (gm.mode == M_LAST) {
        ksnprintf(gm.note, sizeof gm.note, ok ? "Right! %s wins the night!" : "Oh, bad luck. %s can try another next time round.", me()->name);
        gm.after = A_NEXT;
        if (ok)
            gm.winner = (int8_t)gm.turn;
    } else if (ok) {
        bool fresh = !(me()->badges >> gm.cat & 1), full;
        me()->badges |= (uint8_t)(1 << gm.cat);
        full = bits(me()->badges) >= gm.need;
        gm.after = ++gm.streak < 3 && !full ? A_ROLL : A_NEXT;
        ksnprintf(gm.note, sizeof gm.note, "Right!%s%s", fresh ? " A badge for you." : "",
                  full ? " That's all you need: the last question comes on your next turn." : gm.after == A_ROLL ? " Have another go." : " That's three in a row: time to let somebody else play.");
    } else {
        ksnprintf(gm.note, sizeof gm.note, place < 0 ? "Time's up." : "Not this time.");
        gm.after = A_NEXT;
    }
    quiz_sound(ok ? gm.mode == M_LAST ? SND_WIN : SND_BADGE : SND_WRONG);
    phase(P_SHOW, now);
}
/* A note or an answer has been read. */
static void quiz_on(uint32_t now)
{
    if ((gm.phase != P_SHOW && gm.phase != P_NOTE) || now - gm.since < 20)
        return;
    if (gm.winner >= 0) {
        phase(P_WON, now);
        return;
    }
    switch (gm.after) {
    case A_ROLL: phase(P_ROLL, now); break;
    case A_ASK: ask(gm.cat, gm.mode, now); break;
    case A_ALL: ask(gm.cat, M_ALL, now); break;
    default: next_turn(now); break;
    }
}

/* How good a square is, for the computer's players. */
static int worth(const struct guest *g, int at)
{
    int sq = board[at];
    return sq < CATS ? (g->badges >> sq & 1 ? 2 : 10) : sq == SQ_ANY ? 11 : sq == SQ_ALL ? 6 : sq == SQ_DIP ? 5 : 4;
}
static int guess(int who)                               /* a computer's answer */
{
    if (quiz_rand(100) < knows(gm.who[who].kind))
        return right_place();
    for (;;) {
        int i = quiz_rand(4);
        if (!(gm.gone >> i & 1))
            return i;
    }
}
static bool quiz_tick(uint32_t now)                     /* true: something changed */
{
    struct guest *g = me();
    bool mine = g->kind > K_PERSON && (int32_t)(now - gm.think) >= 0;
    int was = gm.phase, w;
    switch (gm.phase) {
    case P_ROLL:
        if (mine)
            quiz_roll(now);
        break;
    case P_ROLLING:
        if (now - gm.since >= 42)
            phase(P_CHOOSE, now);
        return true;
    case P_CHOOSE:
        if (mine) {
            int a = worth(g, go_to(g->at, 0, gm.die)), b = worth(g, go_to(g->at, 1, gm.die));
            quiz_way(a == b ? quiz_rand(2) : b > a, now);
        }
        break;
    case P_MOVE:
        if (now - gm.since < 11)
            break;
        g->at = (uint8_t)go_to(g->at, gm.way, 1);
        gm.since = now;
        quiz_sound(SND_STEP);
        if (!--gm.steps)
            land(now);
        return true;
    case P_PICK:
        if (mine) {
            int c = quiz_rand(CATS);
            for (int i = 0; i < CATS && g->badges >> c & 1; i++)
                c = (c + 1) % CATS;
            quiz_pick(c, now);
        }
        break;
    case P_ASK:
        if (gm.mode == M_ALL && gm.buzzed < 0)
            for (int i = 0; i < PEOPLE; i++)
                if (gm.buzz_at[i] && (int32_t)(now - gm.buzz_at[i]) >= 0 && !(gm.out >> i & 1)) {
                    quiz_buzz(i, now);
                    return true;
                }
        w = answering();
        if (w >= 0 && gm.who[w].kind > K_PERSON && (int32_t)(now - gm.think) >= 0)
            quiz_answer(gm.mode == M_ALL ? (quiz_rand(100) < 90 ? right_place() : guess(w)) : guess(w), now);
        else if (gm.until && (int32_t)(now - gm.until) >= 0)
            quiz_answer(-1, now);
        else
            break;
        return true;
    case P_SHOW:
    case P_NOTE:
        /* it goes on by itself for the computer's players, and a little later for anybody */
        if (now - gm.since >= (g->kind > K_PERSON ? 210u : 600u) + (gm.mode == M_ALL ? 90 : 0))
            quiz_on(now);
        break;
    }
    return was != gm.phase;
}
/* What was kept from last time makes sense. */
static bool quiz_sane(void)
{
    int n = 0;
    for (int i = 0; i < PEOPLE; i++) {
        const struct guest *g = &gm.who[i];
        if (g->kind >= KINDS || g->at >= SQUARES || g->badges >= 1 << CATS || g->name[NAME_LEN] || g->miss > 1)
            return false;
        n += g->kind != K_NONE;
    }
    return n >= 2 && gm.turn < PEOPLE && me()->kind && (gm.need == 4 || gm.need == 6);
}
