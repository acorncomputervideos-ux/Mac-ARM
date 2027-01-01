/*
 * Chess - a game against the computer or a friend, a native Ninefold
 * program (0.87; original code and artwork; docs/CHESS.md). The rules and
 * the player are in engine.h, the wood in pieces.h.
 */
#define THIS_GAME TG_CHESS
#include "apps/common/app.h"
#include "apps/common/together.h"
#include "apps/chess/engine.h"
#include "apps/chess/book.h"
#include "apps/chess/pieces.h"

enum { M_GAME = 129, M_EDIT = 130, M_PLAYERS = 131, M_LEVEL = 132 };
enum { I_NEW = 1, I_OPEN = 2, I_SAVE = 3, I_HINT = 5, I_TURN = 6, I_FIRST = 8, I_BACK = 9, I_ON = 10, I_LAST = 11, I_SOUND = 13, I_QUIT = 15 };
enum { S_KNOCK = 200, S_TAKE, S_CHECK, S_WON, S_LOST, S_NO };
enum { W = 832, H = 600, EDGE = 28, PX = 612, PW = 208 };
enum { BT_BACK = 1, BT_HINT, BT_TURN, BT_NEW };
enum { YOU_WHITE, YOU_BLACK, TWO, ITSELF };

static struct pos p, mind;              /* the game; where the computer thinks */
static move_t game[MAX_GAME];           /* all its moves; p.n of them are on the board */
static int ngame;
static char sans[MAX_GAME][10];
static int ended;                       /* outcome() at the end of the game */
static struct { int players, level, mute, turned, ngame; move_t game[600]; } prefs = { YOU_WHITE, 2, 0, 0, 0, { 0 } };
static const char *const level_name[6] = { "Pawn", "Knight", "Bishop", "Rook", "Queen", "King" };

static uint32_t *wood;                  /* the empty board, kept */
static int picked = -1, promo_from = -1, promo_to;
static bool held;
static int hx, hy;                      /* the man in the hand: its middle */
static move_t can[MAX_MOVES], hint;
static int ncan;
static struct { int man, from, to, step, taken; } fly;  /* a man on its way */
static uint32_t go_at;                  /* when the computer starts */
static bool thinking;
static int sheet_top = -1;              /* the score sheet's first line, or -1: the end */

/* With the house next door (2.0; docs/FENCE.md): the "computer" is a neighbour,
 * and a hand in together.h is a move: from, to << 7, queen less the new piece << 14. */
static struct app me;
enum { NEW_GAME = 1 | 1 << 7 };         /* (no move goes where it came from) */
static uint16_t my_hand;
static int rounds;                      /* the colours change over each game */
static bool computers(int side) { return prefs.players == ITSELF || (prefs.players == YOU_WHITE && side) || (prefs.players == YOU_BLACK && !side); }
static bool at_end(void) { return p.n == ngame; }

/* ---- where things are ---- */
static int sq_x(int q) { return EDGE + (prefs.turned ? 7 - (q & 7) : q & 7) * SQ; }
static int sq_y(int q) { return EDGE + (prefs.turned ? q >> 4 : 7 - (q >> 4)) * SQ; }
static int sq_at(int x, int y)
{
    x -= EDGE, y -= EDGE;
    if (x < 0 || y < 0 || x >= 8 * SQ || y >= 8 * SQ)
        return -1;
    x /= SQ, y /= SQ;
    return (prefs.turned ? y : 7 - y) * 16 + (prefs.turned ? 7 - x : x);
}

/* ---- drawing ---- */
static void tint(int q, uint32_t c, int a)
{
    cv_begin();
    int x = sq_x(q) * 16, y = sq_y(q) * 16;
    cv_round(x + 16, y + 16, (SQ - 1) * 16, (SQ - 1) * 16, 1);
    cv_fill_at(c, c, a, 0, 0);
}

static void drop_shadow(int cx, int cy, int far)
{
    for (int i = 0; i < 3; i++) {
        cv_begin();
        cv_ellipse((cx + 5 + far) * 16, (cy + 25 + far) * 16, (25 - i * 4) * 16, (9 - i * 2) * 16);
        cv_fill_at(0x140800, 0x140800, far ? 26 : 40, 0, 0);
    }
}

static void man_at(int c, int cx, int cy, int far)
{
    drop_shadow(cx, cy, far);
    put_man(man_big[c >> 3][c & 7], MAN, cx - MAN / 2, cy - MAN / 2 - far, 256);
}

static void arrow(move_t m)
{
    int x0 = sq_x(FROM(m)) + SQ / 2, y0 = sq_y(FROM(m)) + SQ / 2, x1 = sq_x(TO(m)) + SQ / 2, y1 = sq_y(TO(m)) + SQ / 2;
    int dx = x1 - x0, dy = y1 - y0, l = MAX(1, cv_sqrt(dx * dx + dy * dy));
    int bx = x1 - dx * 22 / l, by = y1 - dy * 22 / l;
    cv_begin();
    cv_line(x0 * 16, y0 * 16, bx * 16, by * 16, 10 * 16);
    cv_fill_at(0x2f7fe0, 0x2f7fe0, 170, 0, 0);
    cv_begin();
    cv_pt(x1 * 16, y1 * 16);
    cv_pt((bx - dy * 16 / l) * 16, (by + dx * 16 / l) * 16);
    cv_pt((bx + dy * 16 / l) * 16, (by - dx * 16 / l) * 16);
    cv_close();
    cv_fill_at(0x2f7fe0, 0x2f7fe0, 210, 0, 0);
}

static int man_worth(int k) { static const int w[7] = { 0, 1, 3, 3, 5, 9, 0 }; return w[k]; }

/* One player's strip of the panel: a name, and the men they have taken. */
static void draw_player(int side, int y)
{
    char t[60];
    bool pc = computers(side);
    int n = side >> 3;
    if (pc && tw_on())
        ksnprintf(t, sizeof t, "%s", tw.them);
    else if (pc)
        ksnprintf(t, sizeof t, "Computer (%s)", level_name[prefs.level]);
    else
        ksnprintf(t, sizeof t, "%s", prefs.players == TWO ? side ? "Black" : "White" : "You");
    bool turn = ended == GOING && at_end() && p.side == side;
    cv_disc(PX + 9, y + 8, 7, 0x20140c, 0x20140c);
    cv_disc(PX + 9, y + 8, 6, side ? 0x8a5038 : 0xfff4dc, side ? 0x4a2012 : 0xe0b478);
    cv_font(kFontSans, 12, bold);
    cv_text(PX + 22, y + 13, t, turn ? 0xffe9b0 : 0xd8c0a0);
    if (turn) {
        cv_begin();
        int x = PX + PW - 12, yy = y + 8;
        cv_pt(x * 16, (yy - 5) * 16);
        cv_pt((x + 8) * 16, yy * 16);
        cv_pt(x * 16, (yy + 5) * 16);
        cv_close();
        cv_fill(0xffe9b0, 0xffc850);
    }
    static const int start[7] = { 0, 8, 2, 2, 2, 1, 1 };
    int have[2][7] = { { 0 } }, worth = 0, x = PX;
    for (int q = 0; q < 120; q++)
        if (!(q & 0x88) && p.b[q])
            have[p.b[q] >> 3][p.b[q] & 7]++;
    for (int k = PAWN; k < KING; k++)
        worth += (have[n][k] - have[!n][k]) * man_worth(k);
    int lost = 0, i = 0;
    for (int k = PAWN; k < KING; k++)
        lost += MAX(0, start[k] - have[!n][k]);
    if (lost)                           /* a tray for them */
        cv_box(PX - 2, y + 19, PW - 34, 22, 5, 0x9a7048, 0x80583a);
    int step = lost > 1 ? MIN(16, (PW - 50) / (lost - 1)) : 16;
    for (int k = PAWN; k < KING; k++)
        for (int j = have[!n][k]; j < start[k]; j++, i++)
            put_man(man_small[!n][k], MINI, x + i * step - 4, y + 18, 256);
    if (worth > 0) {
        ksnprintf(t, sizeof t, "+%d", worth);
        cv_text(PX + PW - cv_width(t) - 4, y + 36, t, 0xd8c0a0);
    }
}

enum { SHEET_Y = 58, SHEET_H = 398, ROW = 18, ROWS = 19 };
static int sheet_first(void)
{
    int rows = (ngame + 1) / 2, at = p.n ? (p.n - 1) / 2 : 0;
    int top = sheet_top >= 0 ? sheet_top : at >= ROWS ? at - ROWS + 1 : 0;
    return MAX(0, MIN(top, MAX(0, rows - ROWS)));
}

static void draw_sheet(void)            /* the score sheet: paper on the table */
{
    char t[24];
    cv_begin();
    cv_round((PX + 3) * 16, (SHEET_Y + 4) * 16, PW * 16, SHEET_H * 16, 32);
    cv_fill_at(0, 0, 80, 0, 0);
    cv_box(PX, SHEET_Y, PW, SHEET_H, 2, 0xfffbee, 0xf4ebd2);
    cv_font(kFontSans, 12, bold);
    cv_text(PX + 36, SHEET_Y + 20, "White", 0x5a3a20);
    cv_text(PX + 122, SHEET_Y + 20, "Black", 0x5a3a20);
    cv_rect(PX + 1, SHEET_Y + 27, PW - 2, 2, 0xb04030);
    for (int i = 1; i <= ROWS + 1; i++)
        cv_rect(PX + 1, SHEET_Y + 28 + i * ROW, PW - 2, 1, 0xd8dff0);
    cv_rect(PX + 29, SHEET_Y + 1, 1, SHEET_H - 2, 0xe8b0a0);
    int first = sheet_first();
    for (int i = 0; i < ROWS && (first + i) * 2 < ngame; i++) {
        int n = (first + i) * 2, y = SHEET_Y + 28 + i * ROW + 14;
        cv_font(kFontSans, 12, 0);
        ksnprintf(t, sizeof t, "%d", n / 2 + 1);
        cv_text(PX + 25 - cv_width(t), y, t, 0x9a8468);
        for (int k = 0; k < 2 && n + k < ngame; k++) {
            int x = PX + 36 + k * 86;
            if (n + k == p.n - 1)
                cv_box(x - 4, y - 13, 80, 17, 3, 0xffe08a, 0xffd060);
            cv_text(x, y, sans[n + k], n + k < p.n ? 0x1c2c6a : 0xa0a4b8);
        }
    }
    int y = SHEET_Y + SHEET_H - 10;
    const char *s;
    static const char *const how[] = { "", "Checkmate", "Stalemate: a draw", "Drawn: three times the same", "Drawn: fifty quiet moves", "Drawn: too few men" };
    char u[60];
    if (tw_on() && tw_words())
        s = tw_words();
    else if (!at_end())
        s = "Looking back. End: go on";
    else if (ended == CHECKMATE) {
        ksnprintf(u, sizeof u, "Checkmate: %s wins", p.side ? "White" : "Black");
        s = u;
    } else if (ended)
        s = how[ended];
    else if (thinking)
        s = "Thinking…";
    else if (in_check(&p))
        s = "Check!";
    else
        s = computers(p.side) ? tw_on() ? "Their move" : "" : prefs.players == TWO ? p.side ? "Black to move" : "White to move" : "Your move";
    cv_font(kFontSans, 12, bold);
    cv_rect(PX + 1, SHEET_Y + SHEET_H - 27, PW - 2, 26, 0xf4ebd2);
    cv_centre(PX + PW / 2, y, s, ended && at_end() ? 0xb03020 : 0x5a3a20);
}

static void draw(void)
{
    if (!wood) {
        paint_board(H, EDGE, prefs.turned);
        for (int y = 0; y < H; y++)             /* the table the board lies on */
            for (int x = H; x < W; x++)
                cv_px[y * W + x] = __builtin_bswap32(cv_mix(cv_mix(0x4a3022, 0x24140c, grain(x * 8, y * 8 + 20000)), 0, x - H < 8 ? (8 - x + H) * 18 : 0));
        static uint32_t keep[W * H];
        memcpy(keep, cv_px, sizeof keep);
        wood = keep;
    } else {
        memcpy(cv_px, wood, W * H * sizeof(uint32_t));
    }
    if (p.n) {
        move_t l = game[p.n - 1];
        tint(FROM(l), 0xffe040, 60);
        tint(TO(l), 0xffe040, 90);
    }
    if (in_check(&p))
        tint(p.king[p.side >> 3], 0xff2010, 130);
    if (picked >= 0) {
        tint(picked, 0x40a0ff, 110);
        int over = held ? sq_at(hx, hy) : -1;
        for (int i = 0; i < ncan; i++) {
            if (FROM(can[i]) != picked)
                continue;
            int q = TO(can[i]), x = sq_x(q) + SQ / 2, y = sq_y(q) + SQ / 2;
            if (q == over)
                tint(q, 0x40a0ff, 110);
            cv_begin();
            if (can[i] & MV_CAPTURE) {
                cv_ellipse(x * 16, y * 16, 30 * 16, 30 * 16);
                cv_arc(x * 16, y * 16, 25 * 16, 25 * 16, 0, 252);
                cv_hole();
            } else {
                cv_ellipse(x * 16, y * 16, 9 * 16, 9 * 16);
            }
            cv_fill_at(0x1c60c0, 0x1c60c0, 120, 0, 0);
        }
    }
    for (int k = 0; k < 64; k++) {              /* from the back of the board to the front */
        int q = prefs.turned ? (k >> 3) * 16 + 7 - (k & 7) : (7 - (k >> 3)) * 16 + (k & 7);
        int c = p.b[q];
        if (fly.step && q == fly.to)
            c = fly.taken;
        if (c && !(held && q == picked))
            man_at(c, sq_x(q) + SQ / 2, sq_y(q) + SQ / 2, 0);
    }
    if (hint)
        arrow(hint);
    if (fly.step) {
        int t = fly.step * fly.step * (3 * 10 - 2 * fly.step);      /* 0 to 1000, gently */
        int x0 = sq_x(fly.from), y0 = sq_y(fly.from), x1 = sq_x(fly.to), y1 = sq_y(fly.to);
        man_at(fly.man, x0 + (x1 - x0) * t / 1000 + SQ / 2, y0 + (y1 - y0) * t / 1000 + SQ / 2, 5);
    }
    if (held && picked >= 0)
        man_at(p.b[picked], hx, hy, 7);
    if (promo_from >= 0) {                      /* what shall the pawn become? */
        int x = MIN(sq_x(promo_to), EDGE + 4 * SQ), y = sq_y(promo_to) < 300 ? sq_y(promo_to) : sq_y(promo_to) - 8;
        cv_box(x - 5, y - 5, 4 * SQ + 10, SQ + 10, 8, 0x1c0a04, 0x1c0a04);
        cv_box(x - 3, y - 3, 4 * SQ + 6, SQ + 6, 6, 0xfff4d8, 0xe0c090);
        for (int k = 0; k < 4; k++)
            man_at((QUEEN - k) | p.side, x + k * SQ + SQ / 2, y + SQ / 2, 0);
    }
    draw_player(prefs.turned ? 0 : BLACK, 8);
    draw_sheet();
    draw_player(prefs.turned ? BLACK : 0, SHEET_Y + SHEET_H + 8);
    app_draw_buttons();
}

/* ---- playing ---- */
static void look(void)                  /* the board has changed */
{
    picked = promo_from = -1;
    held = false;
    hint = 0;
    ncan = legal(&p, can);
    app_dirty = true;
    app_button(BT_BACK)->off = !ngame || tw_on() || prefs.players == ITSELF;
    if (at_end())
        ended = outcome(&p);
    app_button(BT_HINT)->off = ended != GOING || !at_end() || tw_on() || computers(p.side);
    app_button(BT_NEW)->off = tw_on() && tw.state != TW_OVER && (ended == GOING || !at_end());
    go_at = !tw_on() && at_end() && ended == GOING && computers(p.side) ? TickCount() + 12 : 0;
}

static void save(void)
{
    if (tw_on())
        return;
    prefs.ngame = MIN(ngame, 600);
    memcpy(prefs.game, game, sizeof(move_t) * (size_t)prefs.ngame);
    app_save("Chess Preferences", &prefs, sizeof prefs);
}

static void play(move_t m, bool slide)
{
    int man = p.b[FROM(m)], taken = p.b[TO(m)];
    if (p.n >= MAX_GAME - 1)
        return;
    san(&p, m, sans[p.n]);
    game[p.n] = m;
    make(&p, m);
    ngame = p.n;
    sheet_top = -1;
    look();
    if (slide)
        for (int i = 1; i < 10; i++) {
            fly.man = man, fly.from = FROM(m), fly.to = TO(m), fly.taken = taken, fly.step = i;
            app_dirty = true;
            uint32_t t = TickCount();
            app_present();
            while (TickCount() == t) { }
        }
    fly.step = 0;
    app_dirty = true;
    app_present();
    if (ended == CHECKMATE)
        app_sound(prefs.players != TWO && prefs.players != ITSELF && computers(p.side ^ BLACK) ? S_LOST : S_WON);
    else
        app_sound(in_check(&p) ? S_CHECK : taken || m & MV_EP ? S_TAKE : S_KNOCK);
    if (!tw_on() && ended == CHECKMATE && prefs.players != TWO && prefs.players != ITSELF && !computers(p.side ^ BLACK))
        trophy_won(0), trophy_if(prefs.level >= 3, 1), trophy_if(prefs.level >= 4, 2), trophy_if(prefs.level >= 5, 3), trophy_if(ngame <= 40, 4);
    if (ended)
        save();
}

static void show_move(int n)            /* the board as it was after n moves */
{
    n = MAX(0, MIN(n, ngame));
    while (p.n > n)
        unmake(&p, game[p.n - 1]);
    while (p.n < n)
        make(&p, game[p.n]);
    look();
}

static void new_game(void)
{
    pos_set(&p, START_FEN);
    ngame = 0;
    sheet_top = -1;
    prefs.turned = prefs.players == YOU_BLACK ? 1 : prefs.players == YOU_WHITE ? 0 : prefs.turned;
    wood = NULL;
    look();
}

static void take_back(void)
{
    if (!ngame || tw_on())
        return;
    show_move(ngame);
    int n = ngame - 1;
    if (prefs.players != TWO)           /* back to your move */
        while (n > 0 && computers(n & 1 ? BLACK : 0))
            n--;
    show_move(n);
    ngame = p.n;
    look();
    if (computers(p.side))
        go_at = TickCount() + 40;
    app_sound(S_KNOCK);
}

static void look_again(void) { if (!held && promo_from < 0) look(); }

/* ---- the computer's turn ---- */
static uint32_t until, breathed;
static bool enough(void)                /* asked while it thinks: other programs get their turns, and a click hurries it */
{
    uint32_t t = TickCount();
    if (t >= until)
        return true;
    if (t - breathed < 3)
        return false;
    breathed = t;
    EventRecord e;
    if (EventAvail(mDownMask | keyDownMask, &e))
        return true;
    if (WaitNextEvent(updateMask | highLevelEventMask, &e, 0, 0)) {
        if (e.what == updateEvt) {
            SetPort(app_win);
            BeginUpdate(app_win);
            app_present();
            EndUpdate(app_win);
        } else if (e.what == kHighLevelEvent) {
            AEProcessAppleEvent(&e);
        }
    }
    return app_quit;
}

static move_t choose(int level)
{
    static const struct { int depth, noise, ticks; } how[6] = {
        { 1, 150, 60 }, { 2, 60, 90 }, { 3, 25, 150 }, { 4, 0, 120 }, { 40, 0, 90 }, { 40, 0, 360 } };
    move_t m = book_move(&p, game, p.n, cv_rand);
    if (m)
        return m;
    mind = p;
    until = TickCount() + (uint32_t)how[level].ticks;
    breathed = TickCount();
    m = how[level].noise ? think_badly(&mind, how[level].depth, how[level].noise, cv_rand, enough) : think(&mind, how[level].depth, enough);
    return m;
}

static void next_door(void)             /* their moves, and a new game for both */
{
    uint16_t a, b;
    static uint32_t last, said;
    uint32_t now = TickCount(), what = (uint32_t)tw.state << 8 | (tw_words() != NULL);
    int n = (int)MIN(now - last, 4u);
    last = now;
    tw_idle();
    if (what != said)
        said = what, app_dirty = true, look_again();
    while (n-- > 0 && tw_step(my_hand, &a, &b, 0)) {
        uint16_t theirs = tw.side ? a : b;
        my_hand = 0;
        if (a == NEW_GAME || b == NEW_GAME) {
            if (ended) {
                rounds++;
                prefs.players = (tw.side ^ rounds) & 1 ? YOU_BLACK : YOU_WHITE;
                new_game();
            }
            continue;
        }
        if (!theirs)
            continue;
        if (!at_end())
            show_move(ngame);
        int i = 0;
        while (i < ncan && (FROM(can[i]) != (theirs & 127) || TO(can[i]) != (theirs >> 7 & 127) || (PROMO(can[i]) ? PROMO(can[i]) != QUEEN - (theirs >> 14) : theirs >> 14)))
            i++;
        if (i == ncan || !computers(p.side) || ended) {
            tw_stop("The two games no longer agree");
            return;
        }
        play(can[i], true);
        n = 0;
    }
}
static void two_begin(void);
static void tick(void)
{
    if (tw_asked()) {                   /* it was open already when somebody asked */
        save();
        if (tw_begin())
            two_begin();
    }
    if (tw_on()) {
        next_door();
        return;
    }
    if (!go_at || TickCount() < go_at || held)
        return;
    go_at = 0;
    thinking = app_dirty = true;
    app_present();
    move_t m = choose(prefs.level);
    thinking = false;
    app_dirty = true;
    if (m && !app_quit)
        play(m, true);
}

static void show_hint(void)
{
    if (tw_on() || ended != GOING || !at_end() || computers(p.side))
        return;
    thinking = app_dirty = true;
    app_present();
    move_t m = choose(4);
    thinking = false;
    look();
    hint = m;
}

/* ---- the mouse ---- */
static void mine_is(move_t m) { my_hand = (uint16_t)(FROM(m) | TO(m) << 7 | (PROMO(m) ? (QUEEN - PROMO(m)) << 14 : 0)); }
static bool try_move(int from, int to, bool slide)
{
    for (int i = 0; i < ncan; i++)
        if (FROM(can[i]) == from && TO(can[i]) == to) {
            if (PROMO(can[i])) {
                promo_from = from;
                promo_to = to;
                picked = -1;
                held = false;
                app_dirty = true;
            } else {
                mine_is(can[i]);
                play(can[i], slide);
            }
            return true;
        }
    return false;
}

static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (promo_from >= 0) {
        int px = MIN(sq_x(promo_to), EDGE + 4 * SQ), py = sq_y(promo_to);
        int from = promo_from, k = x >= px && y >= py - 8 && y < py + SQ ? (x - px) / SQ : 9;
        promo_from = -1;
        app_dirty = true;
        for (int i = 0; i < ncan && k < 4; i++)
            if (FROM(can[i]) == from && TO(can[i]) == promo_to && PROMO(can[i]) == QUEEN - k) {
                mine_is(can[i]);
                play(can[i], true);
                return;
            }
        return;
    }
    if (x >= PX && x < PX + PW && y >= SHEET_Y + 28 && y < SHEET_Y + 28 + ROWS * ROW) {
        int n = (sheet_first() + (y - SHEET_Y - 28) / ROW) * 2 + (x >= PX + 118);
        if (n < ngame) {
            sheet_top = sheet_first();
            show_move(n + 1);
        }
        return;
    }
    int q = sq_at(x, y);
    if (q < 0 || !at_end() || ended || (tw_on() && tw.state != TW_PLAYING) || computers(p.side))
        return;
    if (picked >= 0 && q != picked && try_move(picked, q, true))
        return;
    hint = 0;
    app_dirty = true;
    if (!p.b[q] || (p.b[q] & 8) != p.side) {
        if (picked >= 0)
            app_sound(S_NO);
        picked = -1;
        return;
    }
    picked = q;
    held = true;
    hx = sq_x(q) + SQ / 2;
    hy = sq_y(q) + SQ / 2;
}

static void drag(int x, int y)
{
    if (!held)
        return;
    hx = MAX(20, MIN(x, H - 20));
    hy = MAX(20, MIN(y, H - 20));
    app_dirty = true;
}

static void release(int x, int y)
{
    if (!held)
        return;
    held = false;
    app_dirty = true;
    int q = sq_at(x, y), from = picked;
    if (q == from)
        return;                         /* only picked: the next click says where to */
    if (q < 0 || !try_move(from, q, false)) {
        app_sound(S_NO);
        picked = -1;
    }
}

/* ---- games in files: Portable Game Notation, which any chess program reads ---- */
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}

static const char *result(void)
{
    return ended == CHECKMATE ? p.side ? "1-0" : "0-1" : ended ? "1/2-1/2" : "*";
}

static void save_as(void)
{
    static char t[MAX_GAME * 14 + 600];
    StandardFileReply r;
    uint8_t ask[40], name[40];
    show_move(ngame);
    StandardPutFile(nf_pstr(ask, "Save this game as:"), nf_pstr(name, "My Game.pgn"), &r);
    if (!r.sfGood)
        return;
    uint32_t now = NFClockNow();
    int n = 0, y = 0, mo = 0, d = 0;
    if (now) {
        int64_t days = now / 86400;                             /* from 1 January 1904 */
        for (y = 1904;; y++) {
            int len = y % 4 == 0 && (y % 100 || y % 400 == 0) ? 366 : 365;
            if (days < len)
                break;
            days -= len;
        }
        static const uint8_t ml[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        for (mo = 0; mo < 11 && days >= ml[mo] + (mo == 1 && y % 4 == 0 && (y % 100 || y % 400 == 0)); mo++)
            days -= ml[mo] + (mo == 1 && y % 4 == 0 && (y % 100 || y % 400 == 0));
        d = (int)days + 1;
    }
    char who[2][40];
    for (int i = 0; i < 2; i++)
        if (computers(i ? BLACK : 0))
            ksnprintf(who[i], sizeof who[i], "Ninefold Chess, %s", level_name[prefs.level]);
        else
            ksnprintf(who[i], sizeof who[i], "%s", "Player");
    n += ksnprintf(t + n, sizeof t - (size_t)n, "[Event \"A game of Chess\"]\r[Site \"Ninefold\"]\r[Date \"%04d.%02d.%02d\"]\r[Round \"-\"]\r"
                   "[White \"%s\"]\r[Black \"%s\"]\r[Result \"%s\"]\r\r", y, mo + 1, d, who[0], who[1], result());
    int col = 0;
    for (int i = 0; i < ngame; i++) {
        int k = i % 2 ? ksnprintf(t + n, sizeof t - (size_t)n, "%s", sans[i]) : ksnprintf(t + n, sizeof t - (size_t)n, "%d. %s", i / 2 + 1, sans[i]);
        n += k;
        col += k + 1;
        t[n++] = col > 68 ? '\r' : ' ';
        if (col > 68)
            col = 0;
    }
    n += ksnprintf(t + n, sizeof t - (size_t)n, "%s\r", result());
    OSErr e = app_write(&r.sfFile, t, n, FOUR_CC('N', 'f', 'C', 'h'), FOUR_CC('T', 'E', 'X', 'T'));
    if (e)
        say(e == dskFulErr ? "The disk is full: the game was not saved." : "The game could not be saved there.");
}

static void open_game(const FSSpec *spec)
{
    static char t[65536];
    int16_t ref;
    int32_t n = sizeof t - 1;
    if (FSpOpenDF(spec, fsRdPerm, &ref)) {
        say("That file could not be opened.");
        return;
    }
    FSRead(ref, &n, t);
    FSClose(ref);
    t[n] = 0;
    static struct pos q;
    static move_t ms[MAX_GAME];
    static char ss[MAX_GAME][10];
    pos_set(&q, START_FEN);
    int deep = 0, moves = 0;
    bool ok = true;
    for (int i = 0; i < n && ok;) {
        char ch = t[i];
        if (ch == '{') {                        /* remarks */
            while (i < n && t[i] != '}')
                i++;
            i++;
        } else if (ch == ';') {
            while (i < n && t[i] != '\r' && t[i] != '\n')
                i++;
        } else if (ch == '(' || ch == ')') {    /* other ways it could have gone */
            deep = MAX(0, deep + (ch == '(' ? 1 : -1));
            i++;
        } else if (ch == '[' && !deep) {
            if (moves)
                break;                          /* the next game in the file */
            if (n - i > 5 && !memcmp(t + i, "[FEN ", 5)) {
                say("That game does not start from the usual position, so Chess can't show it.");
                return;
            }
            while (i < n && t[i] != '\r' && t[i] != '\n')
                i++;
        } else if (ch <= ' ') {
            i++;
        } else {
            int j = i;
            while (j < n && t[j] > ' ' && !(t[j] == '{' || t[j] == '(' || t[j] == ')' || t[j] == ';'))
                j++;
            int a = i;
            i = j;
            if (deep || t[a] == '$')
                continue;
            if (t[a] == '*' || (j - a >= 3 && (!memcmp(t + a, "1-0", 3) || !memcmp(t + a, "0-1", 3) || !memcmp(t + a, "1/2", 3))))
                break;
            int k = a;
            while (k < j && t[k] >= '0' && t[k] <= '9')
                k++;
            if (k < j && t[k] == '.')           /* a move's number, perhaps run on to the move */
                while (k < j && t[k] == '.')
                    k++;
            else
                k = a;
            if (k == j)
                continue;
            move_t m = read_san(&q, t + k, j - k);
            if (!m || moves >= MAX_GAME - 1) {
                ok = false;
                break;
            }
            san(&q, m, ss[moves]);
            ms[moves++] = m;
            make(&q, m);
        }
    }
    if (!moves) {
        say("There is no chess game in that file.");
        return;
    }
    memcpy(game, ms, sizeof game);
    memcpy(sans, ss, sizeof sans);
    prefs.players = TWO;                        /* to look at, not to be answered */
    pos_set(&p, START_FEN);
    ngame = moves;
    show_move(ngame);
    if (!ok)
        say("Part of that game could not be understood. It is shown up to there.");
    show_move(ok ? 0 : ngame);
}

/* ---- the rest ---- */
static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), e = GetMenuHandle(M_EDIT), l = GetMenuHandle(M_LEVEL), pl = GetMenuHandle(M_PLAYERS);
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    ABLE(g, I_SAVE, ngame);
    ABLE(g, I_HINT, !app_button(BT_HINT)->off);
    ABLE(g, I_FIRST, p.n);
    ABLE(g, I_BACK, p.n);
    ABLE(g, I_ON, p.n < ngame);
    ABLE(g, I_LAST, p.n < ngame);
    ABLE(g, I_OPEN, !tw_on());
    for (int i = 1; i < 7; i++) ABLE(l, (int16_t)i, !tw_on());
    for (int i = 1; i < 5; i++) ABLE(pl, (int16_t)i, !tw_on());
    ABLE(e, 1, ngame && !tw_on() && prefs.players != ITSELF);
    CheckItem(g, I_SOUND, !prefs.mute);
    for (int i = 0; i < 6; i++)
        CheckItem(l, (int16_t)(i + 1), i == prefs.level);
    for (int i = 0; i < 4; i++)
        CheckItem(pl, (int16_t)(i + 1), i == prefs.players);
}

static void turn_board(void)
{
    prefs.turned = !prefs.turned;
    wood = NULL;
    app_dirty = true;
}

static void two_begin(void)
{
    prefs.level = 1, prefs.players = tw.side ? YOU_BLACK : YOU_WHITE, rounds = 0, my_hand = 0;
    me.period = 1, me.background = true;
    new_game();
}
static void load_own(void)              /* the choices, and the game from last time */
{
    if (app_load("Chess Preferences", &prefs, sizeof prefs) != sizeof prefs || (unsigned)prefs.level > 5 || (unsigned)prefs.players > ITSELF ||
        (unsigned)prefs.ngame > 600) {
        memset(&prefs, 0, sizeof prefs);
        prefs.level = 1;
    }
    app_mute = prefs.mute;
    prefs.turned = prefs.turned != 0;
    wood = NULL;
    pos_set(&p, START_FEN);
    for (int i = 0; i < prefs.ngame; i++) {     /* the game from last time, each move checked */
        move_t m[MAX_MOVES];
        int n = legal(&p, m), k = 0;
        while (k < n && m[k] != prefs.game[i])
            k++;
        if (k == n)
            break;
        san(&p, m[k], sans[p.n]);
        game[p.n] = m[k];
        make(&p, m[k]);
    }
    ngame = p.n;
    if (ngame && outcome(&p))
        new_game();
    look();
}

static void alone(void)                 /* the neighbour has gone home: back to the game from before */
{
    tw_leave();
    tw.state = TW_ALONE;
    me.period = 4, me.background = false;
    load_own();
}
static void new_one(void)
{
    if (!tw_on())
        new_game();
    else if (tw.state == TW_OVER)
        alone();
    else if (ended && at_end())
        my_hand = NEW_GAME;
    else
        SysBeep(10);
}
static void command(int menu, int item)
{
    if (tw_on() && (menu == M_EDIT || menu == M_LEVEL || menu == M_PLAYERS || (menu == M_GAME && item == I_OPEN)))
        return;
    if (menu == M_EDIT && item == 1)
        take_back();
    else if (menu == M_LEVEL)
        prefs.level = item - 1;
    else if (menu == M_PLAYERS) {
        prefs.players = item - 1;
        if (!ngame)
            new_game();
        else {
            if (prefs.players < TWO && prefs.turned != (prefs.players == YOU_BLACK))
                turn_board();
            show_move(ngame);
        }
    } else if (menu == M_GAME)
        switch (item) {
        case I_NEW: new_one(); break;
        case I_OPEN: {
            StandardFileReply r;
            StandardGetFile(NULL, -1, NULL, &r);
            if (r.sfGood)
                open_game(&r.sfFile);
            break;
        }
        case I_SAVE: save_as(); break;
        case I_HINT: show_hint(); break;
        case I_TURN: turn_board(); break;
        case I_FIRST: show_move(0); break;
        case I_BACK: show_move(p.n - 1); break;
        case I_ON: show_move(p.n + 1); break;
        case I_LAST: show_move(ngame); break;
        case I_SOUND: prefs.mute = app_mute = !prefs.mute; break;
        case I_QUIT: app_quit = true; break;
        }
    app_dirty = true;
}

static void button(int id)
{
    switch (id) {
    case BT_BACK: take_back(); break;
    case BT_HINT: show_hint(); break;
    case BT_TURN: turn_board(); break;
    case BT_NEW: new_one(); break;
    }
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    sheet_top = -1;
    switch (ch) {
    case 28: show_move(p.n - 1); break;         /* the arrows, Home and End */
    case 29: show_move(p.n + 1); break;
    case 30: case 1: show_move(0); break;
    case 31: case 4: show_move(ngame); break;
    case 'h': case 'H': show_hint(); break;
    case 't': case 'T': turn_board(); break;
    case 27: picked = promo_from = -1; app_dirty = true; break;
    }
}

static bool closing(void)
{
    tw_leave();
    save();
    return true;
}

static void start(void)
{
    chess_init();
    for (int b = 0; b < 2; b++)
        for (int k = 1; k < 7; k++) {
            paint_man(man_big[b][k], MAN, k, b);
            paint_man(man_small[b][k], MINI, k, b);
        }
    int y = SHEET_Y + SHEET_H + 54;
    app_add_button(BT_BACK, B_PUSH, PX, y, 100, 24, "Take Back");
    app_add_button(BT_HINT, B_PUSH, PX + 108, y, 100, 24, "Hint");
    app_add_button(BT_TURN, B_PUSH, PX, y + 30, 100, 24, "Turn Board");
    app_add_button(BT_NEW, B_PUSH, PX + 108, y + 30, 100, 24, "New Game");
    if (!tw_begin()) {
        load_own();
        return;
    }
    two_begin();
}

static struct app me = { "Chess", FOUR_CC('N', 'f', 'C', 'h'), W, H, 4, false, start, tick, draw, press, drag, release, key, menus, command,
                       open_game, closing, button };
int main(void)
{
    return app_run(&me);
}
