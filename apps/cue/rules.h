#pragma once
/*
 * The games played on it (original): snooker with fifteen reds or six,
 * eight ball and nine ball. A program calls game_begin, strikes the cue
 * ball, lets it all come to rest and calls game_settle, which says what
 * the stroke was worth, whose turn it is and what to tell them.
 */
#include "apps/cue/balls.h"

enum { G_SNOOKER, G_SIX, G_EIGHT, G_NINE, G_KINDS };
enum { YELLOW = 16, GREEN, BROWN, BLUE, PINK, BLACK };  /* snooker: 0 the cue ball, 1 to 15 reds */
enum { ON_RED, ON_COLOUR, ON_LAST };    /* snooker: a red is on, any colour is, or the lowest colour left */
static struct game {
    int kind;
    struct rack k;
    int turn;                           /* 0 or 1 */
    int score[2], brk, best[2], frames[2], target;      /* target: frames to win the match */
    int phase, last;                    /* snooker; last: the colour on when only colours are left */
    int8_t free_ball;                   /* snooker: anything may be played as the ball on */
    int8_t hand;                        /* the cue ball may be placed: 1 anywhere, 2 behind the line or in the D */
    int8_t group[2];                    /* eight ball: 0 not yet, 1 the low ones, 2 the high ones */
    int8_t opening;                     /* the first stroke of the frame */
    int8_t may_pass;                    /* after a foul: the other may be made to play again */
    int8_t over, winner, starts, match_over;
    int8_t foul, potted;                /* of the last stroke: points or 1; how many balls */
    char say[64], more[64];
    char name[2][20];
} g;

/* "You win", but "Doris wins". */
static const char *does(int p, const char *you, const char *they) { return strcmp(g.name[p], "You") ? they : you; }
static bool snooker(void) { return g.kind <= G_SIX; }
static int worth(int i) { return i >= YELLOW ? i - 14 : 1; }
static const char *const colour_name[] = { "yellow", "green", "brown", "blue", "pink", "black" };

static void put_ball(int i, int64_t x, int64_t y) { g.k.b[i] = (struct ball){ .x = (int32_t)x, .y = (int32_t)y, .on = 1 }; }
static int64_t line_at(void) { return snooker() ? 737ll * MM * tb.w / (3569ll * MM) : tb.w / 4; }     /* the baulk line, or the head string */
static int32_t dee(void) { return (int32_t)(292ll * tb.w / 3569); }
static void spot_of(int i, int32_t *x, int32_t *y)
{
    int64_t w = tb.w, h = tb.h, b = line_at();
    *y = (int32_t)(h / 2);
    switch (i) {
    case YELLOW: *x = (int32_t)b, *y = (int32_t)(h / 2 - dee()); break;        /* on the right, seen from baulk */
    case GREEN: *x = (int32_t)b, *y = (int32_t)(h / 2 + dee()); break;
    case BROWN: *x = (int32_t)b; break;
    case BLUE: *x = (int32_t)(w / 2); break;
    case PINK: *x = (int32_t)(w * 3 / 4); break;
    case BLACK: *x = (int32_t)(w - 324 * w / 3569); break;
    default: *x = (int32_t)(w * 3 / 4); break;  /* the foot spot */
    }
}
static void respot(int i)
{
    int32_t x, y;
    static const int8_t order[7] = { 0, BLACK, PINK, BLUE, BROWN, GREEN, YELLOW };
    spot_of(i, &x, &y);
    if (snooker() && !room(&g.k, i, x, y))      /* the highest spot that is free */
        for (int n = 1; n < 7; n++) {
            int32_t sx, sy;
            spot_of(order[n], &sx, &sy);
            if (room(&g.k, i, sx, sy)) {
                put_ball(i, sx, sy);
                return;
            }
        }
    while (!room(&g.k, i, x, y) && x < tb.w - tb.r - MM)
        x += MM;
    while (!room(&g.k, i, x, y) && x > tb.r + MM)
        x -= MM;
    put_ball(i, x, y);
}
static bool may_place(int32_t x, int32_t y)
{
    if (g.hand == 2 && snooker()) {
        int64_t dx = line_at() - x, dy = y - tb.h / 2, r = dee();
        if (dx < 0 || dx * dx + dy * dy > r * r)
            return false;
    } else if (g.hand == 2 && x > line_at()) {
        return false;
    }
    return room(&g.k, 0, x, y);
}
static void hand_ball(int how)          /* somewhere sensible to begin with */
{
    g.hand = (int8_t)how;
    int64_t x = line_at() - (snooker() ? dee() / 3 : tb.w / 16), y = tb.h / 2 - (snooker() ? dee() / 2 : 0);
    g.k.b[0].on = 0;
    for (int n = 0; n < 200 && !may_place((int32_t)x, (int32_t)y); n++) {
        x = line_at() - (snooker() ? q_rand(dee()) : q_rand(tb.w / 5));
        y = tb.h / 2 + (snooker() ? q_rand(2 * dee()) - dee() : q_rand(tb.h - 4 * tb.r) - tb.h / 2 + 2 * tb.r);
    }
    put_ball(0, x, y);
}

static void triangle(const int8_t *id, const int8_t *rows, int64_t x)
{
    int64_t gap = 2 * tb.r + MM / 10, dx = gap * 56756 / 65536;
    for (int r = 0, n = 0; rows[r]; r++)
        for (int i = 0; i < rows[r]; i++, n++) {
            put_ball(id[n], x + r * dx + q_rand(MM / 24), tb.h / 2 + (2 * i - rows[r] + 1) * gap / 2 + q_rand(MM / 24));
        }
}
static void frame_begin(void)
{
    static const int8_t five[] = { 1, 2, 3, 4, 5, 0 }, three[] = { 1, 2, 3, 0 }, nine[] = { 1, 2, 3, 2, 1, 0 };
    static const int8_t reds[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }, eight[] = { 1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 6, 13, 14, 7, 15 }, nines[] = { 1, 2, 3, 4, 9, 5, 6, 7, 8 };
    memset(&g.k, 0, sizeof g.k);
    g.score[0] = g.score[1] = g.brk = 0;
    g.phase = ON_RED, g.last = YELLOW;
    g.free_ball = g.group[0] = g.group[1] = g.may_pass = g.over = g.foul = g.potted = 0;
    g.opening = 1;
    g.turn = g.starts;
    g.k.first = -1;
    g.k.n = snooker() ? 22 : g.kind == G_EIGHT ? 16 : 10;
    int32_t x, y;
    if (snooker()) {
        for (int i = YELLOW; i <= BLACK; i++)
            respot(i);
        spot_of(PINK, &x, &y);
        triangle(reds, g.kind == G_SIX ? three : five, x + 2 * tb.r + MM);
    } else {
        spot_of(0, &x, &y);
        triangle(g.kind == G_EIGHT ? eight : nines, g.kind == G_EIGHT ? five : nine, x);
    }
    hand_ball(2);
    ksnprintf(g.say, sizeof g.say, "%s to break", g.name[g.turn]);
    g.more[0] = 0;
}
static void table_for(int kind)
{
    if (kind <= G_SIX)
        table_make(3569, 1778, 105, 55, 86, 96, 46, 74);
    else
        table_make(2240, 1120, 114, 22, 112, 122, 58, 98);
}
static void game_begin(int kind, int target)
{
    g.kind = kind;
    table_for(kind);
    g.target = target;
    g.frames[0] = g.frames[1] = g.best[0] = g.best[1] = 0;
    g.match_over = 0;
    frame_begin();
}

static int left_of(int from, int to)    /* how many of these are on the table */
{
    int n = 0;
    for (int i = from; i <= to; i++)
        n += g.k.b[i].on;
    return n;
}
static int reds_left(void) { return left_of(1, 15); }
static bool in_group(int i, int grp) { return grp == 1 ? i >= 1 && i <= 7 : grp == 2 ? i >= 9 && i <= 15 : i && i != 8; }

/* May the one whose turn it is play this ball first? */
static bool ball_on(int i)
{
    if (i < 1 || i >= g.k.n || !g.k.b[i].on)
        return false;
    if (snooker()) {
        if (g.free_ball)
            return true;
        return g.phase == ON_RED ? i < YELLOW : g.phase == ON_COLOUR ? i >= YELLOW : i == g.last;
    }
    if (g.kind == G_NINE) {
        for (int j = 1; j < i; j++)
            if (g.k.b[j].on)
                return false;
        return true;
    }
    int grp = g.group[g.turn];
    if (!grp)
        return i != 8;
    return left_of(grp == 1 ? 1 : 9, grp == 1 ? 7 : 15) ? in_group(i, grp) : i == 8;
}
static int points_left(void)            /* snooker: the most there is still to score */
{
    int r = reds_left(), n = 0;
    if (g.phase != ON_LAST)
        return r * 8 + 27 + (g.phase == ON_COLOUR ? 7 : 0);
    for (int i = g.last; i <= BLACK; i++)
        n += worth(i);
    return n;
}
/* Snookered: no ball that is on can be hit full in the face, or thinly on both sides. */
static bool snookered(void)
{
    const struct ball *c = &g.k.b[0];
    for (int i = 1; i < g.k.n; i++) {
        if (!ball_on(i))
            continue;
        const struct ball *b = &g.k.b[i];
        int64_t dx = b->x - c->x, dy = b->y - c->y, d = MAX(q_len(dx, dy), 1), r = 2 * tb.r - MM / 4;
        int seen = 0;
        for (int s = -1; s <= 1; s += 2)
            seen += clear_way(&g.k, c->x, c->y, (int32_t)(b->x - s * dy * r / d), (int32_t)(b->y + s * dx * r / d), 0, i);
        if (seen == 2)
            return false;
    }
    return true;
}

static void frame_won(int by, const char *why)
{
    g.over = 1;
    g.winner = (int8_t)by;
    g.frames[by]++;
    g.starts = (int8_t)!g.starts;
    g.match_over = g.frames[by] >= g.target;
    ksnprintf(g.say, sizeof g.say, "%s %s%s", g.name[by], does(by, "win", "wins"), g.match_over && g.target > 1 ? " the match" : snooker() ? " the frame" : "");
    ksnprintf(g.more, sizeof g.more, "%s", why);
}
static void next_player(void)
{
    g.turn = !g.turn;
    g.brk = 0;
}

static void settle_snooker(void)
{
    struct rack *k = &g.k;
    int foul = 0, made = 0, first = k->first, on = g.phase == ON_LAST ? worth(g.last) : 1;
    bool freed = g.free_ball, on_ok = ball_on(first) || (first > 0 && (k->down >> first & 1));
    if (first > 0 && !k->b[first].on) {         /* it was on until it went */
        k->b[first].on = 1;
        on_ok = ball_on(first);
        k->b[first].on = 0;
    }
    int nominated = first;              /* the colour hit first is the one meant */
    if (g.phase == ON_COLOUR && first >= YELLOW)
        on = worth(first);
    if (first < 0)
        foul = MAX(4, on);
    else if (!on_ok)
        foul = MAX(MAX(4, on), worth(first));
    if (k->down & 1)
        foul = MAX(MAX(foul, 4), on);
    for (int i = 1; i < 22; i++) {
        if (!(k->down >> i & 1))
            continue;
        g.potted++;
        bool good = g.phase == ON_RED ? i < YELLOW : g.phase == ON_COLOUR ? i == nominated : i == g.last;
        if (freed && i == nominated)
            good = true;
        if (!good)
            foul = MAX(MAX(foul, 4), worth(i));
        else
            made += freed && i == nominated && i != g.last ? on : worth(i);
    }
    g.free_ball = 0;
    bool was_last = g.phase == ON_LAST, black_only = was_last && g.last == BLACK, went = k->down >> g.last & 1;
    for (int i = BLACK; i >= YELLOW; i--)       /* the colours come back up, but for the one rightly potted at the end */
        if ((k->down >> i & 1) && (!was_last || foul || i != g.last))
            respot(i);
    if (foul) {
        int other = !g.turn;
        g.score[other] += foul;
        g.foul = (int8_t)foul;
        ksnprintf(g.say, sizeof g.say, "Foul, %d away", foul);
        ksnprintf(g.more, sizeof g.more, "%s", k->down & 1 ? "The cue ball went in" : first < 0 ? "Nothing was hit" : !on_ok ? "The wrong ball was hit first" : "The wrong ball went in");
        next_player();
        if (g.phase != ON_LAST)
            g.phase = ON_RED;
        if (!reds_left() && g.phase == ON_RED)
            g.phase = ON_LAST, g.last = YELLOW;
        if (k->down & 1)
            hand_ball(2);
        if (black_only) {
            frame_won(g.score[0] > g.score[1] ? 0 : 1, "A foul on the black ends it");
            return;
        }
        g.may_pass = 1;
        if (!g.hand && snookered()) {
            g.free_ball = 1;
            ksnprintf(g.more, sizeof g.more, "%s %s a free ball", g.name[g.turn], does(g.turn, "have", "has"));
        }
        return;
    }
    if (made) {
        g.score[g.turn] += made;
        g.brk += made;
        g.best[g.turn] = MAX(g.best[g.turn], g.brk);
        if (was_last) {
            if (went)
                g.last++;
        } else {
            g.phase = g.phase == ON_RED ? ON_COLOUR : reds_left() ? ON_RED : ON_LAST;
        }
        ksnprintf(g.say, sizeof g.say, g.brk > made ? "Break of %d" : "%d", g.brk);
        g.more[0] = 0;
        if (was_last && g.last > BLACK) {
            g.last = BLACK;
            if (g.score[0] == g.score[1]) {     /* the black again, and who plays is drawn by lot */
                respot(BLACK);
                g.turn = q_rand(2);
                hand_ball(2);
                ksnprintf(g.say, sizeof g.say, "Level: the black is put back");
                ksnprintf(g.more, sizeof g.more, "%s to play", g.name[g.turn]);
                return;
            }
            frame_won(g.score[0] > g.score[1] ? 0 : 1, "");
            ksnprintf(g.more, sizeof g.more, "%d to %d", MAX(g.score[0], g.score[1]), MIN(g.score[0], g.score[1]));
        }
        return;
    }
    if (g.phase == ON_COLOUR)           /* the colour was missed */
        g.phase = reds_left() ? ON_RED : ON_LAST;
    if (g.brk >= 20)
        ksnprintf(g.more, sizeof g.more, "A break of %d", g.brk);
    else
        g.more[0] = 0;
    next_player();
    ksnprintf(g.say, sizeof g.say, "%s to play", g.name[g.turn]);
}

static void settle_pool(void)
{
    struct rack *k = &g.k;
    int me = g.turn, first = k->first, grp = g.group[me];
    const char *why = 0;
    if (first > 0) {                    /* judge it by how things stood */
        uint32_t down = k->down;
        for (int i = 1; i < k->n; i++)
            if (down >> i & 1)
                k->b[i].on = 1;
        bool ok = ball_on(first) || (g.opening && g.kind == G_EIGHT);
        for (int i = 1; i < k->n; i++)
            if (down >> i & 1)
                k->b[i].on = 0;
        if (!ok)
            why = "The wrong ball was hit first";
    } else {
        why = "Nothing was hit";
    }
    if (k->down & 1)
        why = "The cue ball went in";
    int n = 0, mine = 0;
    for (int i = 1; i < k->n; i++)
        if (k->down >> i & 1) {
            n++;
            mine += g.kind == G_NINE || in_group(i, grp);
        }
    if (!why && !n && !k->after)
        why = "Nothing reached a cushion";
    g.potted = (int8_t)n;
    bool opening = g.opening;
    g.opening = 0;
    if (g.kind == G_NINE) {
        if (k->down >> 9 & 1) {
            if (!why) {
                frame_won(me, opening ? "The nine, off the break!" : "The nine is down");
                return;
            }
            respot(9);
        }
    } else if (k->down >> 8 & 1) {
        bool ready = grp && !left_of(grp == 1 ? 1 : 9, grp == 1 ? 7 : 15);
        for (int i = 1; i < 16; i++)    /* not if the last of the others went with it */
            if (i != 8 && (k->down >> i & 1) && in_group(i, grp))
                ready = false;
        if (opening) {
            respot(8);
        } else {
            if (ready && !why)
                frame_won(me, "The eight is down");
            else
                frame_won(!me, why ? "The eight went in on a foul" : "The eight went in too soon");
            return;
        }
    }
    if (why) {
        g.foul = 1;
        next_player();
        hand_ball(opening && g.kind == G_EIGHT ? 2 : 1);
        ksnprintf(g.say, sizeof g.say, "Foul: %s %s the ball in hand", strcmp(g.name[g.turn], "You") ? g.name[g.turn] : "you", does(g.turn, "have", "has"));
        ksnprintf(g.more, sizeof g.more, "%s", why);
        return;
    }
    g.more[0] = 0;
    if (g.kind == G_EIGHT && !grp && !opening && n) {
        int low = 0, high = 0;
        for (int i = 1; i < 16; i++)
            if (k->down >> i & 1)
                low += i < 8, high += i > 8;
        if (low || high) {
            grp = low && high ? (first < 8 ? 1 : 2) : low ? 1 : 2;
            g.group[me] = (int8_t)grp, g.group[!me] = (int8_t)(3 - grp);
            ksnprintf(g.more, sizeof g.more, "%s %s the %s", g.name[me], does(me, "have", "has"), grp == 1 ? "low ones, 1 to 7" : "stripes, 9 to 15");
        }
    }
    if (mine) {
        g.brk += mine;
        g.best[me] = MAX(g.best[me], g.brk);
        if (opening)
            ksnprintf(g.say, sizeof g.say, "%s %s on", g.name[me], does(me, "go", "goes"));
        else
            ksnprintf(g.say, sizeof g.say, mine > 1 ? "%d at once!" : g.brk > 2 ? "%d in a row" : "Good shot", mine > 1 ? mine : g.brk);
        return;
    }
    next_player();
    ksnprintf(g.say, sizeof g.say, "%s to play", g.name[g.turn]);
}

static void game_settle(void)
{
    g.foul = g.potted = g.hand = g.may_pass = 0;
    if (snooker())
        settle_snooker();
    else
        settle_pool();
    g.k.down = 0;
    g.opening = 0;
}
static void game_pass(void)             /* after a foul: "play again" */
{
    if (!g.may_pass)
        return;
    g.may_pass = g.free_ball = 0;
    next_player();
    ksnprintf(g.say, sizeof g.say, "%s %s to play again", g.name[g.turn], does(g.turn, "have", "has"));
    g.more[0] = 0;
}
static void game_give_up(void) { frame_won(!g.turn, "The other gave up"); }
