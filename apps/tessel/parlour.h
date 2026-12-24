#pragma once
/*
 * Midnight at Marrow Hall: the parlour game in Death Keeps Time (2.2;
 * original rules, words and pictures; docs/TESSEL.md). Four detectives on
 * a board of a house, ten rooms to search, twelve suspects, and an answer
 * that is dealt anew every time. Part of play.h: no system calls, and the
 * same dice give the same game.
 */
enum { QW = 26, QH = 20, Q = 8, QROOMS = 11, QDRAW = 10, QSUS = 12, QMEN = 4, QROUNDS = 24, QCARDS = 3, QMAGIC = 0x4d4d4831 };
enum { QP_MENU, QP_RULES, QP_TURN, QP_DICE, QP_MOVE, QP_WALK, QP_SAY, QP_CLUE, QP_MEET, QP_NAME, QP_CARDS, QP_WHO, QP_WHERE, QP_NOTES, QP_VERDICT, QP_END };
enum { QC_LIFT, QC_BRISK, QC_KEYHOLE, QC_PHONE, QC_KINDS };
struct parlour {
    uint32_t magic, sum, rnd;
    uint8_t level, culprit, liar, turn, round, means, over, winner;     /* winner: 0..3, or 9: nobody */
    uint8_t kind[10], what[10];         /* of each room: 0 a thing (what: which trait), 1 a witness (what: which) */
    uint16_t clears[6];                 /* the suspects each witness speaks for */
    uint16_t know[QMEN], innocent;      /* rooms whose clue each has seen; suspects shown to be innocent before everybody */
    int16_t at[QMEN];                   /* a square, or 1000 + a room */
    uint8_t skip[QMEN], cards[QMEN], card[QMEN][QCARDS], marks[QSUS];
    uint16_t played, won;
};
static struct parlour MH, MH_kept;        /* kept: as this turn began */
static struct {
    int phase, timer, dice[2], steps, room, who, back, npath, path[64], walked, accused, next;
    int16_t dist[QW * QH + QROOMS], from[QW * QH + QROOMS];
    bool right, brisk, used, early;
    int came_from, tune;
    char line[200];
    int speaker;
} J;

static const uint8_t q_speaker[QSUS] = { 4, 5, 6, 7, 8, 9, 10, 11, 21, 24, 15, 12 };
static const uint8_t q_man[QMEN] = { 0, 1, 2, 22 };
static const char *const q_manname[QMEN] = { "Mr. Tessel", "Freddie", "Inspector Grubb", "Mrs. Lawes" };
static const uint32_t q_colour[QMEN] = { 0x5878e0, 0xe89030, 0x48a058, 0xd04048 };
/* smokes: cigarettes, a pipe, nothing; hand: left, right; feet: large, small; drinks: tea, gin, cocoa */
static const uint8_t q_trait[QSUS][4] = {
    { 2, 1, 0, 0 }, { 0, 0, 1, 1 }, { 1, 1, 0, 1 }, { 0, 1, 1, 0 }, { 1, 0, 0, 2 }, { 2, 1, 1, 2 }, { 1, 0, 1, 0 }, { 2, 0, 0, 1 }, { 0, 1, 0, 2 }, { 0, 0, 0, 1 }, { 1, 1, 1, 2 }, { 2, 0, 1, 0 } };
static const uint8_t q_first[4] = { 0, 3, 5, 7 };
static const char *const q_values[10] = { "Cigarettes", "Smokes a pipe", "Never smokes", "Left-handed", "Right-handed", "Large feet", "Small feet", "Drinks tea", "Drinks gin", "Drinks cocoa" };
static const char *const q_found[10] = {
    "Cigarette ash on the sill, still warm. The murderer smokes cigarettes.", "Pipe tobacco, spilt in a hurry. The murderer smokes a pipe.",
    "A note in the murderer's hand: \"Kindly do not smoke in here.\" The murderer never smokes.", "The curtain cord was knotted by a left hand. The murderer is left-handed.",
    "The ink is smudged as only a right hand does it. The murderer is right-handed.", "A footprint in the dust, as long as a loaf. The murderer has large feet.",
    "A footprint in the dust, no longer than a kipper. The murderer has small feet.", "A cup behind the clock, and tea in it. The murderer drinks tea.",
    "A tumbler under the cushion. Gin. The murderer drinks gin.", "A mug with a skin on it. The murderer drinks cocoa." };
static const char *const q_witness[6] = { "The cook", "The gardener", "The parlourmaid", "The chauffeur", "The vicar", "The boot-boy" };
static const char *const q_room[QROOMS] = { "Map Room", "Music Room", "Nursery", "Aviary", "Pantry", "Trophy Room", "Boot Room", "Wine Cellar", "Chapel", "Observatory", "Drawing Room" };
static const uint8_t q_rect[QROOMS][4] = { { 0, 0, 5, 6 }, { 7, 0, 5, 6 }, { 14, 0, 5, 6 }, { 21, 0, 5, 6 }, { 0, 8, 5, 5 }, { 21, 8, 5, 5 }, { 0, 15, 5, 5 }, { 7, 15, 5, 5 }, { 14, 15, 5, 5 }, { 21, 15, 5, 5 }, { 7, 8, 12, 5 } };
static const struct { uint8_t room, x, y; } q_door[14] = {     /* the square before each door */
    { 0, 2, 6 }, { 1, 9, 6 }, { 2, 16, 6 }, { 3, 23, 6 }, { 4, 5, 10 }, { 5, 20, 10 }, { 6, 2, 14 }, { 7, 9, 14 }, { 8, 16, 14 }, { 9, 23, 14 },
    { 10, 10, 7 }, { 10, 15, 7 }, { 10, 10, 13 }, { 10, 15, 13 } };
static const uint8_t q_clock[6][2] = { { 5, 0 }, { 13, 0 }, { 19, 0 }, { 6, 19 }, { 12, 19 }, { 20, 19 } };
static const char *const q_cardname[QC_KINDS] = { "The Dumb Waiter", "Brisk Walk", "Keyhole", "Telephone Call" };
static const char *const q_cardsays[QC_KINDS] = { "Go straight to any room.", "Six steps more this turn.", "See something a rival knows.", "A rival misses a turn." };
static const char *const q_means[6] = { "beneath the grandfather clock, with a crumpet", "in the potting shed, with a prize marrow", "on the back stairs, with a stuffed pike", "in his bath-chair, with a croquet hoop", "behind the gong, with the gong", "under the pianola, which was still playing" };

/* ---- the cards are dealt ---- */
static int q_rand(int n)
{
    MH.rnd ^= MH.rnd << 13, MH.rnd ^= MH.rnd >> 17, MH.rnd ^= MH.rnd << 5;
    return (int)((MH.rnd >> 4) % (uint32_t)n);
}
static int bits16(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static void q_deal(int level, uint32_t seed)
{
    uint16_t played = MH.played, won = MH.won;
    uint8_t *p = (uint8_t *)&MH;
    for (uint32_t i = 0; i < sizeof MH; i++)
        p[i] = 0;
    MH.played = played, MH.won = won, MH.level = (uint8_t)level, MH.rnd = seed ? seed : 1, MH.winner = 9;
    for (int i = 0; i < 9; i++)
        q_rand(2);
    MH.culprit = (uint8_t)q_rand(QSUS), MH.means = (uint8_t)q_rand(6), MH.liar = (uint8_t)(level ? q_rand(6) : 9);
    int order[10];
    for (int i = 0; i < 10; i++)
        order[i] = i;
    for (int i = 9; i > 0; i--) {
        int k = q_rand(i + 1), t = order[i];
        order[i] = order[k], order[k] = t;
    }
    for (int i = 0; i < 10; i++)
        MH.kind[order[i]] = i >= 4, MH.what[order[i]] = (uint8_t)(i < 4 ? i : i - 4);
    for (bool good = false; !good;) {   /* three names each; nobody innocent is left out, and no witness says a name twice */
        int names[18], n = 0, extra[QSUS], m = 0;
        for (int s = 0; s < QSUS; s++)
            if (s != MH.culprit)
                names[n++] = s, extra[m++] = s;
        for (int i = m - 1; i > 0; i--) {
            int k = q_rand(i + 1), t = extra[i];
            extra[i] = extra[k], extra[k] = t;
        }
        for (int w = 0; w < 6; w++)
            MH.clears[w] = 0;
        if (level)
            MH.clears[MH.liar] = (uint16_t)(1 << MH.culprit);
        for (int i = 0; n < 18 - (level ? 1 : 0); i++)
            names[n++] = extra[i];
        good = true;
        for (int i = n - 1; i >= 0 && good; i--) {
            int w = q_rand(6), tries = 0;
            while (tries < 6 && (bits16(MH.clears[w]) == 3 || MH.clears[w] >> names[i] & 1))
                w = (w + 1) % 6, tries++;
            good = tries < 6;
            if (good)
                MH.clears[w] |= (uint16_t)(1 << names[i]);
        }
    }
    for (int m = 0; m < QMEN; m++)
        MH.at[m] = 1000 + QDRAW, MH.cards[m] = 1, MH.card[m][0] = (uint8_t)q_rand(QC_KINDS);
}

/* Whom these clues leave: everything a thing says is so; one witness is lying in a proper game. */
static uint16_t q_left(uint16_t know)
{
    uint16_t left = 0;
    int words = 0;
    for (int r = 0; r < 10; r++)
        words += (know >> r & 1) && MH.kind[r];
    for (int s = 0; s < QSUS; s++) {
        int spoken = 0;
        bool ok = !(MH.innocent >> s & 1);
        for (int r = 0; r < 10; r++)
            if (know >> r & 1) {
                if (!MH.kind[r])
                    ok = ok && q_trait[s][MH.what[r]] == q_trait[MH.culprit][MH.what[r]];
                else
                    spoken += MH.clears[MH.what[r]] >> s & 1;
            }
        if (spoken > (MH.level ? 1 : 0) || (words == 6 && !spoken && MH.level))
            ok = false;
        left |= (uint16_t)(ok << s);
    }
    return left;
}

/* ---- the squares ---- */
static int q_room_at(int x, int y)
{
    for (int r = 0; r < QROOMS; r++)
        if (x >= q_rect[r][0] && x < q_rect[r][0] + q_rect[r][2] && y >= q_rect[r][1] && y < q_rect[r][1] + q_rect[r][3])
            return r;
    return -1;
}
static int q_index(int node) { return node >= 1000 ? QW * QH + node - 1000 : node; }
static bool q_is_clock(int node)
{
    for (int i = 0; i < 6; i++)
        if (node == q_clock[i][1] * QW + q_clock[i][0])
            return true;
    return false;
}
static void q_ways(int start)           /* how far everything is from here; a room is the end of a walk */
{
    static int16_t todo[QW * QH + QROOMS];
    int n = 0, i = 0;
    for (int k = 0; k < QW * QH + QROOMS; k++)
        J.dist[k] = -1, J.from[k] = -1;
    J.dist[q_index(start)] = 0, todo[n++] = (int16_t)start;
    while (i < n) {
        int a = todo[i++], d = J.dist[q_index(a)], next[18], m = 0;
        if (a >= 1000) {
            if (a != start)
                continue;
            for (int k = 0; k < 14; k++)
                if (q_door[k].room == a - 1000)
                    next[m++] = q_door[k].y * QW + q_door[k].x;
        } else {
            int x = a % QW, y = a / QW;
            static const int8_t step4[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
            for (int k = 0; k < 4; k++) {
                int u = x + step4[k][0], v = y + step4[k][1];
                if (u >= 0 && u < QW && v >= 0 && v < QH && q_room_at(u, v) < 0)
                    next[m++] = v * QW + u;
            }
            for (int k = 0; k < 14; k++)
                if (q_door[k].x == x && q_door[k].y == y)
                    next[m++] = 1000 + q_door[k].room;
        }
        for (int k = 0; k < m; k++)
            if (J.dist[q_index(next[k])] < 0)
                J.dist[q_index(next[k])] = (int16_t)(d + 1), J.from[q_index(next[k])] = (int16_t)a, todo[n++] = (int16_t)next[k];
    }
}
static bool q_can(int node) { int d = node < 0 ? -1 : J.dist[q_index(node)]; return d > 0 && d <= J.steps; }

/* ---- the turns ---- */
static void q_say(int man, const char *s, int next)
{
    ksnprintf(J.line, sizeof J.line, "%s", s);
    J.speaker = man, J.phase = QP_SAY, J.next = next, J.timer = 16 + length(s) * (P.speed == 0 ? 3 : P.speed == 1 ? 2 : 1);
    if (man >= 0)
        play_voice(q_man[man], J.line, length(J.line));
}
static uint32_t q_sum(const struct parlour *g)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 8; i < sizeof *g; i++)
        h = (h ^ ((const uint8_t *)g)[i]) * 16777619u;
    return h;
}
static bool parlour_good(const struct parlour *g)       /* one that was kept, and not damaged */
{
    if (g->magic != QMAGIC || g->sum != q_sum(g) || g->level > 1 || g->culprit >= QSUS || g->turn >= QMEN || g->round > QROUNDS || g->means > 5 || !g->rnd)
        return false;
    int seen = 0;
    for (int r = 0; r < 10; r++) {
        if (g->kind[r] > 1 || g->what[r] > (g->kind[r] ? 5 : 3))
            return false;
        seen |= 1 << (g->kind[r] * 4 + g->what[r]);
    }
    for (int m = 0; m < QMEN; m++) {
        int a = g->at[m];
        if (g->know[m] > 0x3ff || g->skip[m] > 40 || g->cards[m] > QCARDS || !(a >= 1000 ? a < 1000 + QROOMS : a >= 0 && a < QW * QH && q_room_at(a % QW, a / QW) < 0))
            return false;
        for (int c = 0; c < g->cards[m]; c++)
            if (g->card[m][c] >= QC_KINDS)
                return false;
    }
    int lies = 0;
    for (int w = 0; w < 6; w++) {
        if (g->clears[w] >= 1 << QSUS || bits16(g->clears[w]) != 3)
            return false;
        lies += g->clears[w] >> g->culprit & 1;
    }
    return seen == 0x3ff && lies == g->level && g->innocent < 1 << QSUS && !(g->innocent >> g->culprit & 1) && (!g->level || (g->liar < 6 && g->clears[g->liar] >> g->culprit & 1));
}
static void q_keep(void) { MH.magic = QMAGIC, MH.sum = q_sum(&MH), MH_kept = MH, P.moved = true; }
static void q_finish(int winner)
{
    MH.over = 1, MH.winner = (uint8_t)winner;
    MH.played++, MH.won += winner == 0;
    J.phase = QP_END, J.timer = 0;
    play_sound(winner == 0 ? 1 : 9);
    q_keep();
}
static void q_turn(void)                /* it is somebody's turn */
{
    J.phase = QP_TURN, J.timer = 12, J.brisk = J.used = false, J.steps = 0;
    q_keep();
}
static void q_next(void)
{
    for (int i = 0; i < 40; i++) {
        MH.turn = (uint8_t)((MH.turn + 1) % QMEN);
        if (!MH.turn && ++MH.round >= QROUNDS) {
            q_finish(9);
            return;
        }
        if (!MH.skip[MH.turn])
            break;
        MH.skip[MH.turn]--;
    }
    q_turn();
}
static void q_arrive(void);
static void q_go(int node)              /* the way there from where he stands, as q_ways found it */
{
    int back[64], n = 0;
    for (int a = node; a >= 0 && n < 64; a = J.from[q_index(a)])
        back[n++] = a;
    J.npath = 0;
    while (n)
        J.path[J.npath++] = back[--n];
    J.walked = 0, J.phase = QP_WALK, J.timer = 2;
}
static void q_throw(void)
{
    J.dice[0] = 1 + q_rand(6), J.dice[1] = 1 + q_rand(6);
    J.steps = J.dice[0] + J.dice[1] + (J.brisk ? 6 : 0);
    J.phase = QP_DICE, J.timer = 14;
    play_sound(0);
}
static bool q_careless(void) { return MH.turn && q_rand(100) < (MH.level ? 40 : 60); }      /* the others miss things, and most in a gentle game */
static int q_other_clue(int man, int him)       /* a room whose clue he has seen and man has not, or -1 */
{
    uint16_t v = MH.know[him] & (uint16_t)~MH.know[man];
    int n = bits16(v), k = n ? q_rand(n) : 0;
    for (int r = 0; r < 10; r++)
        if (v >> r & 1 && !k--)
            return r;
    return -1;
}
static void q_drop_card(int man, int i)
{
    for (; i + 1 < MH.cards[man]; i++)
        MH.card[man][i] = MH.card[man][i + 1];
    MH.cards[man]--;
}
static void q_name_him(int s)           /* everybody is in the drawing room */
{
    J.accused = s, J.right = s == MH.culprit, J.phase = QP_VERDICT, J.timer = MH.turn ? 90 : 400;
    play_sound(9);
}
static void q_verdict_over(void)
{
    if (J.right) {
        q_finish(MH.turn);
        return;
    }
    MH.innocent |= (uint16_t)(1 << J.accused);
    MH.skip[MH.turn] = 2;
    q_next();
}
static void q_show_clue(int room, int back) { J.room = room, J.phase = QP_CLUE, J.back = back, J.timer = 0; play_sound(7); }
static void q_exchange(int a, int b)
{
    int x = q_other_clue(a, b), y = q_other_clue(b, a);
    if (x >= 0)
        MH.know[a] |= (uint16_t)(1 << x);
    if (y >= 0)
        MH.know[b] |= (uint16_t)(1 << y);
    int mine = !a ? x : !b ? y : -1;
    if (mine >= 0)
        q_show_clue(mine, QP_SAY);
    else if (!a || !b)
        q_say(a ? a : b, "I'm afraid I have nothing you haven't seen.", QP_TURN);
    else
        q_next();
}
static void q_meet(void)                /* is somebody else in this room? */
{
    int me = MH.turn;
    for (int k = 1; k < QMEN; k++) {
        int m = (me + k) % QMEN;
        if (MH.at[m] != MH.at[me] || MH.at[me] < 1000 || MH.at[me] == 1000 + QDRAW)
            continue;
        if (!me || !m) {
            J.who = me ? me : m, J.phase = QP_MEET, J.timer = 0;
            return;
        }
        if (q_rand(2)) {
            q_exchange(me, m);
            return;
        }
    }
    q_next();
}
/* What each of the others is content with: Freddie is always sure; the Inspector and Mrs. Lawes have a flutter as the evening goes on. */
static int q_nerve(int m) { return m == 1 || MH.round < 6 ? 1 : 2; }
static bool q_ready(int m) { return bits16(q_left(MH.know[m])) <= q_nerve(m); }
static void q_guess(void)
{
    uint16_t v = q_left(MH.know[MH.turn]);
    int k = q_rand(bits16(v));
    for (int s = 0; s < QSUS; s++)
        if (v >> s & 1 && !k--) {
            q_name_him(s);
            return;
        }
}
static void q_arrive(void)
{
    int me = MH.turn, a = MH.at[me];
    if (a < 1000) {
        if (q_is_clock(a) && MH.cards[me] < QCARDS) {
            int c = q_rand(QC_KINDS);
            MH.card[me][MH.cards[me]++] = (uint8_t)c;
            play_sound(1);
            char s[120];
            if (me)
                ksnprintf(s, sizeof s, "The clock strikes, and %s takes a card.", q_manname[me]);
            else
                ksnprintf(s, sizeof s, "The clock strikes. You have a card: %s. %s", q_cardname[c], q_cardsays[c]);
            q_say(-1, s, QP_NOTES);
            return;
        }
        q_next();
        return;
    }
    if (a == 1000 + QDRAW) {
        if (!me)
            J.phase = QP_NAME, J.accused = -1, J.early = false;
        else if (q_ready(me))
            q_guess();
        else
            q_next();
        return;
    }
    play_sound(8);
    int r = a - 1000;
    if (!me) {
        MH.know[0] |= (uint16_t)(1 << r);
        q_show_clue(r, QP_NOTES);
        return;
    }
    static const char *const finds[4][3] = {
        { "", "", "" }, { "Oh, I say! That is interesting.", "I shall write that down.", "Now what would Mr. Tessel make of that?" },
        { "Aha! Exactly as I supposed.", "Hm. The Yard takes note of that.", "Nobody touch anything. Except me." },
        { "Well, well. Hold my gin a minute, love.", "I thought as much. Got a light?", "Ooh, that'll be worth a flutter." } };
    static const char *const misses[4] = { "", "Nothing here, I think. Or is there?", "Nothing to see. Carry on.", "Can't find a thing without my glasses, love." };
    if (q_careless() && !(MH.know[me] >> r & 1)) {
        q_say(me, misses[me], QP_MEET);
        return;
    }
    bool had = MH.know[me] >> r & 1;
    MH.know[me] |= (uint16_t)(1 << r);
    q_say(me, had ? "I've seen all this before." : finds[me][q_rand(3)], QP_MEET);
}
static void q_after(int next)           /* what was being said has been said */
{
    if (next == QP_MEET)
        q_meet();
    else if (next == QP_WALK)
        q_arrive();
    else if (next == QP_DICE)
        q_throw();
    else if (next == QP_TURN || next == QP_NOTES)
        q_next();
    else if (next == QP_MENU)
        J.phase = QP_TURN, J.timer = 8;
    else
        q_next();
}
static int q_wish(int me, bool any)     /* the room one of the others would like: a near one he has not seen */
{
    int best = 1000 + QDRAW, cost = 9999;
    if (q_ready(me))
        return best;
    for (int r = 0; r < 10; r++) {
        if (MH.know[me] >> r & 1 || MH.at[me] == 1000 + r)
            continue;
        int c = (any ? 0 : J.dist[q_index(1000 + r)] * 4) + q_rand(12);
        if (c < cost)
            cost = c, best = 1000 + r;
    }
    return best;
}
static void q_think(void)               /* one of the others begins a turn */
{
    int me = MH.turn;
    char s[120];
    if (MH.at[me] == 1000 + QDRAW && q_ready(me)) {
        q_guess();
        return;
    }
    q_ways(MH.at[me]);
    for (int i = 0; i < MH.cards[me] && !J.used; i++) {
        int c = MH.card[me][i];
        if (c == QC_KEYHOLE) {
            int most = -1, him = -1;
            for (int m = 0; m < QMEN; m++)
                if (m != me && bits16(MH.know[m] & (uint16_t)~MH.know[me]) > most)
                    most = bits16(MH.know[m] & (uint16_t)~MH.know[me]), him = m;
            if (most < 2)
                continue;
            MH.know[me] |= (uint16_t)(1 << q_other_clue(me, him));
            ksnprintf(s, sizeof s, "%s looks through a keyhole at %s.", q_manname[me], him ? q_manname[him] : "your notebook");
        } else if (c == QC_PHONE) {
            int him = 0;
            for (int m = 0; m < QMEN; m++)
                if (m != me && (him == me || bits16(MH.know[m]) > bits16(MH.know[him])))
                    him = m;
            if (MH.round < 2 || him == me || MH.skip[him])
                continue;
            MH.skip[him]++;
            play_sound(3);
            ksnprintf(s, sizeof s, him ? "The telephone, for %s! He misses a turn." : "The telephone, for you! You miss a turn.", q_manname[him]);
            if (him == 1 || him == 3)
                ksnprintf(s, sizeof s, "The telephone, for %s! She misses a turn.", q_manname[him]);
        } else {
            int to = q_wish(me, c == QC_LIFT);
            if (c == QC_LIFT ? !q_ready(me) && MH.round < 3 : J.dist[q_index(to)] < 8)
                continue;
            if (c == QC_LIFT) {
                MH.at[me] = (int16_t)to;
                ksnprintf(s, sizeof s, "%s squeezes into the dumb waiter: %s.", q_manname[me], q_room[to - 1000]);
                q_drop_card(me, i);
                J.used = true;
                q_say(-1, s, QP_WALK);
                return;
            }
            J.brisk = true;
            ksnprintf(s, sizeof s, "%s sets off at a brisk walk.", q_manname[me]);
        }
        q_drop_card(me, i);
        J.used = true;
        q_say(-1, s, QP_DICE);
        return;
    }
    q_throw();
}
static void q_dice_down(void)
{
    q_ways(MH.at[MH.turn]);
    if (!MH.turn) {
        J.phase = QP_MOVE;
        return;
    }
    int to = q_wish(MH.turn, false);
    if (!q_can(to)) {                   /* as far along the way as the dice allow, or a clock near by */
        int a = to;
        while (a >= 0 && J.dist[q_index(a)] > J.steps)
            a = J.from[q_index(a)];
        for (int i = 0; i < 6 && MH.cards[MH.turn] < 2; i++) {
            int c = q_clock[i][1] * QW + q_clock[i][0];
            if (q_can(c) && !q_rand(3))
                a = c;
        }
        to = a;
    }
    if (to < 0 || !q_can(to))
        q_next();
    else
        q_go(to);
}
static void parlour_tick(void)
{
    J.timer -= J.timer > 0;
    switch (J.phase) {
    case QP_TURN:
        if (MH.turn && !J.timer)
            q_think();
        break;
    case QP_DICE:
        if (!J.timer)
            q_dice_down();
        break;
    case QP_WALK:
        if (!J.timer) {
            J.timer = 2;
            if (++J.walked >= J.npath - 1) {
                MH.at[MH.turn] = (int16_t)J.path[J.npath - 1];
                q_arrive();
            } else {
                MH.at[MH.turn] = (int16_t)J.path[J.walked];
            }
        }
        break;
    case QP_SAY:
        if (!J.timer)
            q_after(J.next);
        break;
    case QP_VERDICT:
        if (!J.timer)
            q_verdict_over();
        break;
    default:
        break;
    }
}
static uint32_t q_seed = 1;
static void parlour_open(void)          /* the lid comes off the box */
{
    J.came_from = P.mode, J.tune = P.music, P.mode = M_PARLOUR, J.phase = QP_MENU;
    play_music(P.music = 4);
}
static void parlour_close(void)
{
    if (J.came_from == M_TITLE)
        to_title();
    else
        P.mode = J.came_from, play_music(P.music = J.tune);
}
static void parlour_begin(int level) { q_deal(level, q_seed * 2654435761u + (uint32_t)P.t * 7919u + (uint32_t)(P.mx * 331 + P.my) + MH.rnd), J.dice[0] = 3, J.dice[1] = 4; q_turn(); }
static bool parlour_waits(void) { return parlour_good(&MH_kept) && !MH_kept.over; }

/* ---- the pictures ---- */
static const char *const q_icon[10] = {
    "......" "......" "wwwwyr" "......" "......", "oo...." "oo.kkk" "ooo..." ".oo..." "......", "r...r." ".r.r.." "..r..." ".r.r.." "r...r.",
    "b....." "b....." "b....." "b....." "bbbb..", "bbb..." "b..b.." "bbb..." "b.b..." "b..b..", ".oo..." ".ooo.." ".oooo." ".ooooo" ".o.ooo", "......" "......" "..oo.." "..ooo." "..o.o.",
    "......" "wwwww." "wttww." ".www.." "wwwww.", "g...g." ".gwg.." "..g..." "..g..." ".ggg..", ".w.w.." "nnnn.." "nnnnn." "nnnn.." "nnnn.." };
static uint32_t q_ink(char c)
{
    switch (c) {
    case 'w': return 0xf4f0e8; case 'y': return 0xe0a040; case 'r': return 0xe04838; case 'o': return 0xb87840; case 'k': return 0x807060;
    case 'b': return 0x90c0ff; case 't': return 0xc08040; case 'g': return 0xb0e8d8; case 'n': return 0x9c5c38; default: return 0;
    }
}
static void q_draw_icon(int v, int x, int y, int k)
{
    for (int i = 0; i < 30; i++)
        if (q_icon[v][i] != '.')
            box(x + i % 6 * k, y + i / 6 * k, k, k, q_ink(q_icon[v][i]));
}
static void q_board_picture(void)       /* 208 x 160, a palette of 200 before it */
{
    const uint8_t *p = art_part(n_pics + n_props + n_figs + 3), *d = p + 600;
    for (int y = 0; y < QH * Q; y++)
        for (int x = 0; x < QW * Q; x++, d++)
            scr[y][x] = (uint32_t)(p[*d * 3] << 16 | p[*d * 3 + 1] << 8 | p[*d * 3 + 2]);
}
static void q_pawn(int m, int x, int y) /* (x, y): the middle of its foot */
{
    static const char shape[] = "..kkk.." ".kchck." ".kcchk." ".kcccd." "..kck.." "..kck.." ".kchck." ".kccdk." "kcccddk" "kkkkkkk";
    uint32_t c = q_colour[m];
    for (int i = 0; i < 70; i++)
        if (shape[i] != '.')
            dot(x - 3 + i % 7, y - 9 + i / 7, shape[i] == 'k' ? 0x140c18 : shape[i] == 'h' ? mix(c, 0xffffff, 150) : shape[i] == 'd' ? mix(c, 0, 90) : c);
}
static void q_spot(int m, int *x, int *y)       /* where one of them stands */
{
    int a = MH.at[m];
    if (a < 1000) {
        *x = a % QW * Q + 4, *y = a / QW * Q + 7;
        return;
    }
    const uint8_t *r = q_rect[a - 1000];
    *x = r[0] * Q + r[2] * Q / 2 + (m - 1) * 9 - 5, *y = r[1] * Q + r[3] * Q - 9;
}
static void q_die(int x, int y, int v)
{
    box(x + 1, y + 1, 15, 15, 0x140c18), box(x, y, 15, 15, 0xf4ecd8), box(x, y + 14, 15, 1, 0xb8a890), box(x + 14, y, 1, 15, 0xc8b8a0);
    static const uint16_t pips[7] = { 0, 0x010, 0x101, 0x111, 0x145, 0x155, 0x16d };
    for (int i = 0; i < 9; i++)
        if (pips[v] >> i & 1)
            box(x + 2 + i % 3 * 4, y + 2 + i / 3 * 4, 3, 3, 0x3c1c24);
}
static void q_clock_face(int cx, int cy, int r, int minutes)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int d = x * x + y * y;
            if (d <= r * r)
                dot(cx + x, cy + y, d > (r - 2) * (r - 2) ? 0xb08848 : 0xf4ecd0);
        }
    for (int i = 0; i < 12; i++)
        dot(cx + sn8(i * 256 / 12) * (r - 4) / 64, cy - sn8(i * 256 / 12 + 64) * (r - 4) / 64, 0x3c2c2c);
    int h = minutes * 256 / 720, m = minutes % 60 * 256 / 60;
    for (int i = 0; i <= r - 5; i++) {
        dot(cx + sn8(m) * i / 64, cy - sn8(m + 64) * i / 64, 0x18121c);
        if (i <= r - 9)
            dot(cx + sn8(h) * i / 64, cy - sn8(h + 64) * i / 64, 0xa02c30), dot(cx + sn8(h) * i / 64 + 1, cy - sn8(h + 64) * i / 64, 0xa02c30);
    }
}
enum { QB_X = 212, QB_W = 104 };
static int q_buttons(const char **w, bool *on, int *id)
{
    int n = 0;
#define B(i, s, yes) w[n] = s, on[n] = yes, id[n++] = i
    if (J.phase == QP_TURN && !MH.turn) {
        B(1, "Roll the Dice", true);
        B(2, "Play a Card", MH.cards[0] > 0 && !J.used);
        B(3, "Name Someone", MH.at[0] == 1000 + QDRAW);
    }
    B(4, "Notes", J.phase == QP_TURN || J.phase == QP_MOVE || J.phase == QP_NAME);
    B(5, "Leave", true);
#undef B
    return n;
}
static int q_button_at(int x, int y)
{
    const char *w[6];
    bool on[6];
    int id[6], n = q_buttons(w, on, id);
    for (int i = 0; i < n; i++)
        if (on[i] && x >= QB_X && x < QB_X + QB_W && y >= 158 - (n - i) * 15 && y < 158 - (n - i) * 15 + 14)
            return id[i];
    return 0;
}
static int q_suspect_at(int x, int y) { return y >= 162 && y < SH && x >= 4 && x < 4 + QSUS * 26 ? (x - 4) / 26 : -1; }
static bool q_crossed(int s)
{
    return MH.marks[s] == 1 || MH.innocent >> s & 1 || (!MH.level && !(q_left(MH.know[0]) >> s & 1));
}
static void q_strip(void)               /* the twelve, and what is known of them */
{
    box(0, 160, SW, 40, 0x241a30), box(0, 160, SW, 1, 0xb08848);
    int over = q_suspect_at(P.mx, P.my);
    for (int s = 0; s < QSUS; s++) {
        int x = 4 + s * 26;
        box(x, 162, 25, 37, over == s ? 0x6c5078 : 0x3c2c4c);
        small_picture(r16(t_items) + q_speaker[s], x + 1, 163);
        box(x, 185, 25, 14, over == s ? 0x4c3858 : 0x2c2038);
        for (int k = 0; k < 4; k++)
            q_draw_icon(q_first[k] + q_trait[s][k], x + 2 + k % 2 * 12, 186 + k / 2 * 7, 1);
        if (q_crossed(s))
            for (int i = 0; i < 22; i++)
                for (int k = 0; k < 2; k++)
                    dot(x + 1 + i + k, 163 + i, 0xe03030), dot(x + 23 - i + k, 163 + i, 0xe03030);
        else if (MH.marks[s] == 2)
            box(x + 16, 163, 8, 11, 0x241a30), text(x + 17, 162, "?", 1, 0xffd860, 1);
    }
}
static void q_panel(void)
{
    box(208, 0, 112, 160, 0x2c2038), box(208, 0, 1, 160, 0xb08848);
    int s = q_suspect_at(P.mx, P.my), t = 20 * 60 + MH.round * 10;
    char d[80];
    if (s >= 0) {                       /* the dossier of whoever is under the pointer */
        text(214, 4, speaker_name(q_speaker[s]), 30, speaker_colour(q_speaker[s]), 1);
        for (int k = 0; k < 4; k++) {
            int v = q_first[k] + q_trait[s][k];
            q_draw_icon(v, 214, 21 + k * 13, 1);
            text(225, 18 + k * 13, q_values[v], 20, 0xe8dcc8, 1);
        }
        text(214, 72, q_crossed(s) ? "Crossed out" : MH.marks[s] == 2 ? "Suspected" : "Click to mark", 20, 0xb8a0c0, 1);
        return;
    }
    q_clock_face(230, 20, 16, t);
    ksnprintf(d, sizeof d, "%d:%02d", t / 60 - 12, t % 60);
    text(252, 7, d, 9, 0xf0e4c8, 1);
    ksnprintf(d, sizeof d, "%d left", QROUNDS - MH.round);
    text(252, 21, d, 12, 0xb8a0c0, 1);
    for (int m = 0; m < QMEN; m++) {
        int y = 39 + m * 11;
        if (m == MH.turn && !MH.over)
            box(210, y - 1, 108, 11, 0x54406c);
        box(213, y + 2, 5, 5, q_colour[m]);
        text(221, y - 1, m ? q_manname[m] + (m == 2 ? 10 : 0) : "You", 20, m == MH.turn ? 0xffffff : 0xc8bcd0, 1);
        ksnprintf(d, sizeof d, MH.skip[m] ? "out" : "%d", bits16(MH.know[m]));
        text(314 - text_w(d, 9), y - 1, d, 9, 0xffd860, 1);
    }
    if (J.phase == QP_DICE || J.phase == QP_MOVE || J.phase == QP_WALK || (J.phase == QP_TURN && !MH.turn)) {
        bool roll = J.phase == QP_DICE && J.timer > 4;
        if (J.phase != QP_TURN)
            for (int i = 0; i < 2; i++)
                q_die(244 + i * 22, 88, roll ? 1 + (P.t * (3 + i * 2) + i * 5) % 6 : J.dice[i]);
    }
}
static void q_draw_buttons(void)
{
    const char *w[6];
    bool on[6];
    int id[6], n = q_buttons(w, on, id), over = q_button_at(P.mx, P.my);
    for (int i = 0; i < n; i++) {
        int y = 158 - (n - i) * 15;
        raised(QB_X, y, QB_W, 14, !on[i] ? 0x2c2430 : over == id[i] ? 0x7c5038 : 0x4c3444, false);
        text(QB_X + QB_W / 2 - text_w(w[i], 20) / 2, y + 1, w[i], 20, !on[i] ? 0x6c6068 : over == id[i] ? 0xfff0c0 : 0xe0c890, 1);
    }
}
static void q_paper(int x, int y, int w, int h)
{
    for (int j = 0; j < h + 3; j++)     /* its shadow */
        for (int i = 0; i < w + 3; i++)
            if ((unsigned)(y + j) < SH && (unsigned)(x + i) < SW)
                scr[y + j][x + i] = mix(scr[y + j][x + i], 0, 110);
    box(x, y, w, h, 0xb08848), box(x + 1, y + 1, w - 2, h - 2, 0xf4ecd4), box(x + 3, y + 3, w - 6, 1, 0xd0b070), box(x + 3, y + h - 4, w - 6, 1, 0xd0b070);
}
static void q_choice(int x, int y, int w, const char *s, bool on)
{
    bool over = on && P.mx >= x && P.mx < x + w && P.my >= y && P.my < y + 15;
    raised(x, y, w, 15, !on ? 0xc8bca8 : over ? 0x7c5038 : 0x4c3444, false);
    text(x + w / 2 - text_w(s, 40) / 2, y + 2, s, 40, !on ? 0x98907c : over ? 0xfff0c0 : 0xe0c890, 1);
}
static bool in(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }
static const char *q_short(int s)       /* the last of a name */
{
    const char *n = speaker_name(q_speaker[s]), *w = n;
    for (; *n; n++)
        if (*n == ' ')
            w = n + 1;
    return w;
}
static void q_words(int r, char *d, int cap, bool brief)        /* what the clue in this room says */
{
    if (!MH.kind[r]) {
        int v = q_first[MH.what[r]] + q_trait[MH.culprit][MH.what[r]];
        ksnprintf(d, cap, "%s", brief ? q_values[v] : q_found[v]);
        return;
    }
    const char *n[3] = { "", "", "" };
    int k = 0;
    for (int s = 0; s < QSUS; s++)
        if (MH.clears[MH.what[r]] >> s & 1 && k < 3)
            n[k++] = brief ? q_short(s) : speaker_name(q_speaker[s]);
    ksnprintf(d, cap, brief ? "%s: not %s, %s, %s" : "%s swears that %s, %s and %s were nowhere near the Colonel.", q_witness[MH.what[r]], n[0], n[1], n[2]);
}
static void q_draw_clue(void)
{
    char d[260];
    bool own = J.back == QP_NOTES;
    q_paper(10, 22, 188, 116);
    text(20, 29, own ? q_room[J.room] : "From the notes of a rival", 40, 0xa02c30, 1);
    q_words(J.room, d, sizeof d, false);
    if (!MH.kind[J.room]) {
        int v = q_first[MH.what[J.room]] + q_trait[MH.culprit][MH.what[J.room]];
        box(20, 46, 40, 36, 0x3c2c4c), q_draw_icon(v, 25, 51, 5);
        para(68, 44, 122, d, 0x3c2830, true);
    } else {
        for (int s = 0, k = 0; s < QSUS; s++)
            if (MH.clears[MH.what[J.room]] >> s & 1)
                box(20 + k * 27, 44, 24, 24, 0x3c2c4c), small_picture(r16(t_items) + q_speaker[s], 21 + k * 27, 45), k++;
        para(20, 72, 168, d, 0x3c2830, true);
    }
    text(188 - text_w("click", 9), 122, "click", 9, P.t & 8 ? 0xa02c30 : 0xc8a890, 1);
}
static void q_draw_notes(void)
{
    char d[200];
    q_paper(4, 4, 312, 152);
    text(14, 9, "Your notes", 20, 0xa02c30, 1);
    text(302 - text_w("close", 9), 9, "close", 9, 0x8c5c54, 1);
    int y = 22, n = 0;
    for (int thing = 0; thing < 2; thing++)
        for (int r = 0; r < 10; r++)
            if (MH.know[0] >> r & 1 && MH.kind[r] == thing) {
                q_words(r, d, sizeof d, true);
                n++;
                if (!thing) {
                    text(14, y, q_room[r], 20, 0x8c7c74, 1), text(100, y, d, 60, 0x2c4c8c, 1), y += 11;
                } else {
                    y += para(14, y, 292, d, 0x3c2830, true) + 1;
                }
            }
    if (!n)
        text(14, 30, "Nothing yet. Go into a room, and look about.", 60, 0x3c2830, 1);
}
static void q_draw_cards(void)
{
    q_paper(10, 18, 188, 126);
    text(20, 27, "Which card?", 20, 0xa02c30, 1);
    for (int i = 0; i < MH.cards[0]; i++) {
        q_choice(20, 43 + i * 28, 168, q_cardname[MH.card[0][i]], true);
        text(24, 58 + i * 28, q_cardsays[MH.card[0][i]], 50, 0x6c5040, 1);
    }
    text(188 - text_w("not now", 9), 128, "not now", 9, 0x8c5c54, 1);
}
static void q_draw_who(void)
{
    q_paper(10, 32, 188, 90);
    text(20, 39, J.accused == QC_PHONE ? "Who is wanted on the telephone?" : "Whose notes?", 40, 0xa02c30, 1);
    for (int m = 1; m < QMEN; m++)
        q_choice(20, 37 + m * 18, 168, q_manname[m], true);
    text(188 - text_w("not now", 9), 108, "not now", 9, 0x8c5c54, 1);
}
static const char *const q_rules[] = {
    "Colonel Marrow is dead, and at midnight the guests go home. Be the first detective to say who did it.",
    "Roll, and walk into a room: only you see the clue there. A thing never lies. It tells you something about the murderer.",
    "Each witness speaks for three people. In a Proper Game one of the six is lying, so believe it when two of them agree.",
    "The faces show what everybody smokes, writes with, walks on and drinks. Click one to cross it out, or twice for a query.",
    "Meet a rival in a room to compare notes. Stop on a clock for a card. The numbers are the clues each of you has seen.",
    "When you are sure, name the murderer in the Drawing Room. If you are wrong, you miss two turns." };
static void q_draw_menu(void)
{
    q_board_picture();
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = y < QH * Q && x < QW * Q ? mix(scr[y][x], 0x140c20, 150) : 0x1c1428;
    if (J.phase == QP_RULES) {
        q_paper(4, 3, 312, 194);
        int y = 8;
        for (int i = 0; i < 6; i++)
            y += para(12, y, 296, q_rules[i], i & 1 ? 0x5c3040 : 0x2c2838, true) + 3;
        return;
    }
    char d[90];
    q_paper(30, 12, 260, 176);
    deco(160 - deco(0, 0, "MIDNIGHT", false) / 2, 20, "MIDNIGHT", true);
    middle_text(160, 47, "at Marrow Hall", 0xa02c30, 1);
    para(44, 64, 232, "A parlour game for the evenings: ten rooms, twelve suspects, four detectives, and another murderer every time.", 0x3c2830, true);
    q_choice(44, 98, 112, "Gentle Game", true), q_choice(164, 98, 112, "Proper Game", true);
    q_choice(44, 118, 112, "Go On", parlour_waits()), q_choice(164, 118, 112, "How to Play", true);
    q_choice(104, 138, 112, "Put It Away", true);
    ksnprintf(d, sizeof d, "Played: %d     Won: %d", MH_kept.played, MH_kept.won);
    middle_text(160, 158, d, 0x8c5c54, 1);
    middle_text(160, 170, "It says nothing about the real case.", 0x8c7c74, 1);
}
static void draw_parlour(void)
{
    if (J.phase == QP_MENU || J.phase == QP_RULES) {
        q_draw_menu();
        return;
    }
    q_board_picture();
    char d[260];
    if (J.phase == QP_MOVE || J.phase == QP_WHERE) {
        bool any = J.phase == QP_WHERE, on = P.t & 8;
        for (int a = 0; a < QW * QH && !any; a++)
            if (q_can(a)) {
                int x = a % QW * Q, y = a / QW * Q;
                bool over = in(P.mx, P.my, x, y, Q, Q);
                for (int j = 1; j < Q - 1; j++)
                    for (int i = 1; i < Q - 1; i++)
                        scr[y + j][x + i] = mix(scr[y + j][x + i], over ? 0xffffff : 0xffe080, over ? 190 : on ? 110 : 80);
            }
        for (int r = 0; r < QROOMS; r++)
            if (any ? MH.at[0] != 1000 + r : q_can(1000 + r)) {
                const uint8_t *b = q_rect[r];
                int x = b[0] * Q, y = b[1] * Q, w = b[2] * Q, h = b[3] * Q;
                uint32_t c = in(P.mx, P.my, x, y, w, h) ? 0xffffff : on ? 0xffe080 : 0xd8a840;
                box(x, y, w, 2, c), box(x, y + h - 2, w, 2, c), box(x, y, 2, h, c), box(x + w - 2, y, 2, h, c);
            }
    }
    for (int r = 0; r < 10; r++)        /* a tick in the rooms you have seen */
        if (MH.know[0] >> r & 1) {
            int x = q_rect[r][0] * Q + q_rect[r][2] * Q - 11, y = q_rect[r][1] * Q + 5;
            for (int i = 0; i < 7; i++)
                for (int k = 0; k < 3; k++)
                    dot(x + i, y + (i < 3 ? 2 + i : 6 - i + 0) + k, k == 1 ? 0x80f080 : 0x103818);
        }
    for (int m = QMEN - 1; m >= 0; m--) {
        int x, y;
        q_spot(m, &x, &y);
        q_pawn(m, x, y - (m == MH.turn && !MH.over && J.phase == QP_TURN ? iabs(P.t / 2 % 6 - 3) : 0));
    }
    q_strip(), q_panel(), q_draw_buttons();
    if (J.phase == QP_SAY && J.speaker < 0) {
        int h = para(0, 0, 176, J.line, 0, false);
        q_paper(10, 66 - h / 2, 188, h + 14), para(16, 72 - h / 2, 176, J.line, 0x3c2830, true);
    } else if (J.phase == QP_SAY) {
        int at[8], len[8], n = wrap(J.line, 170, at, len, 8), x, y;
        q_spot(J.speaker, &x, &y);
        y = lim(y - 14 - n * 11, 2, 140);
        for (int i = 0; i < n; i++) {
            int w = text_w(J.line + at[i], len[i]);
            text_edged(lim(x, w / 2 + 3, 205 - w / 2) - w / 2, y + i * 11, J.line + at[i], len[i], speaker_colour(q_man[J.speaker]), 1);
        }
    } else if (J.phase == QP_CLUE) {
        q_draw_clue();
    } else if (J.phase == QP_NOTES) {
        q_draw_notes();
    } else if (J.phase == QP_CARDS) {
        q_draw_cards();
    } else if (J.phase == QP_WHO) {
        q_draw_who();
    } else if (J.phase == QP_MEET) {
        q_paper(10, 40, 188, 76);
        ksnprintf(d, sizeof d, "%s is here too. Will you compare notes? Each of you shows the other something.", q_manname[J.who]);
        para(20, 48, 168, d, 0x3c2830, true);
        q_choice(20, 94, 80, "Compare", true), q_choice(108, 94, 80, "No", true);
    } else if (J.phase == QP_NAME) {
        q_paper(10, 40, 188, 76);
        if (J.accused < 0)
            para(20, 48, 168, "Everybody is in the Drawing Room, and very quiet. To name the murderer, click a face below.", 0x3c2830, true);
        else {
            ksnprintf(d, sizeof d, "You say that it was %s?", speaker_name(q_speaker[J.accused]));
            para(20, 48, 168, d, 0x3c2830, true);
        }
        q_choice(20, 94, 80, "It Was!", J.accused >= 0), q_choice(108, 94, 80, "Not Yet", true);
    } else if (J.phase == QP_VERDICT) {
        q_paper(10, 14, 188, 132);
        box(20, 22, 60, 116, 0x3c2c4c), big_picture(q_speaker[J.accused], 20, 22, 60, 116);
        ksnprintf(d, sizeof d, MH.turn ? "%s says that it was %s." : "%s: \"It was %s!\"", q_manname[MH.turn], speaker_name(q_speaker[J.accused]));
        int h = para(88, 24, 104, d, 0x3c2830, true);
        if (J.timer < 60 || !MH.turn)
            para(88, 32 + h, 104, J.right ? "And so it was." : MH.turn ? "But it was not. Two turns in the scullery." : "But it was not. You miss two turns.", 0xa02c30, true);
    } else if (J.phase == QP_END) {
        q_paper(6, 6, 196, 148);
        box(14, 14, 60, 116, 0x3c2c4c), big_picture(q_speaker[MH.culprit], 14, 14, 60, 116);
        const char *who = speaker_name(q_speaker[MH.culprit]);
        int y = 14;
        y += para(82, y, 114, MH.winner == 0 ? "You were first!" : MH.winner == 9 ? "Midnight strikes, and nobody knows." : q_manname[MH.winner], 0xa02c30, true);
        if (MH.winner && MH.winner < 9)
            y += para(82, y, 114, "was first.", 0xa02c30, true);
        ksnprintf(d, sizeof d, "It was %s who left the Colonel %s.", who, q_means[MH.means]);
        y += 4 + para(82, y + 4, 114, d, 0x3c2830, true);
        if (MH.level) {
            ksnprintf(d, sizeof d, "%s lied.", q_witness[MH.liar]);
            para(82, y + 4, 114, d, 0x8c5c54, true);
        }
        q_choice(82, 134, 56, "Again", true), q_choice(142, 134, 54, "Box", true);
    }
}

/* ---- the player ---- */
static void parlour_click(int x, int y)
{
    if (J.phase == QP_MENU) {
        if (in(x, y, 44, 98, 112, 15) || in(x, y, 164, 98, 112, 15)) {
            play_sound(0);
            MH = MH_kept;
            parlour_begin(x >= 164);
        } else if (in(x, y, 44, 118, 112, 15) && parlour_waits()) {
            MH = MH_kept, J.dice[0] = 3, J.dice[1] = 4;
            q_turn();
        } else if (in(x, y, 164, 118, 112, 15)) {
            J.phase = QP_RULES;
        } else if (in(x, y, 104, 138, 112, 15)) {
            parlour_close();
        }
        return;
    }
    if (J.phase == QP_RULES) {
        J.phase = QP_MENU;
        return;
    }
    if (J.phase == QP_NOTES) {
        J.phase = J.back;
        return;
    }
    int s = q_suspect_at(x, y), b = q_button_at(x, y);
    if (b == 5) {                       /* it waits in its box as this turn began */
        J.phase = QP_MENU;
        return;
    }
    if (s >= 0 && J.phase == QP_NAME) {
        J.accused = s;
        play_sound(0);
        return;
    }
    if (s >= 0) {
        MH.marks[s] = (uint8_t)((MH.marks[s] + 1) % 3), MH_kept.marks[s] = MH.marks[s], MH_kept.sum = q_sum(&MH_kept), P.moved = true;
        play_sound(0);
        return;
    }
    if (b == 4) {
        J.back = J.phase, J.phase = QP_NOTES;
        play_sound(0);
        return;
    }
    switch (J.phase) {
    case QP_TURN:
        if (b == 1)
            q_throw();
        else if (b == 2)
            J.phase = QP_CARDS;
        else if (b == 3)
            J.phase = QP_NAME, J.accused = -1, J.early = true;
        break;
    case QP_MOVE: {
        int r = x >= 0 && y >= 0 && x < QW * Q && y < QH * Q ? q_room_at(x / Q, y / Q) : -1, a = r >= 0 ? 1000 + r : y / Q * QW + x / Q;
        if (x >= 0 && y >= 0 && x < QW * Q && y < QH * Q && q_can(a))
            q_go(a);
        break;
    }
    case QP_WHERE: {
        int r = x >= 0 && y >= 0 && x < QW * Q && y < QH * Q ? q_room_at(x / Q, y / Q) : -1;
        if (r >= 0 && MH.at[0] != 1000 + r) {
            q_drop_card(0, J.room);
            MH.at[0] = (int16_t)(1000 + r);
            q_arrive();
        }
        break;
    }
    case QP_CARDS:
        for (int i = 0; i < MH.cards[0]; i++)
            if (in(x, y, 20, 43 + i * 28, 168, 27)) {
                int c = MH.card[0][i];
                J.room = i, J.accused = c, J.used = true;
                if (c == QC_LIFT)
                    J.phase = QP_WHERE;
                else if (c == QC_BRISK)
                    q_drop_card(0, i), J.brisk = true, q_throw();
                else
                    J.phase = QP_WHO;
                return;
            }
        J.phase = QP_TURN;
        break;
    case QP_WHO:
        for (int m = 1; m < QMEN; m++)
            if (in(x, y, 20, 37 + m * 18, 168, 15)) {
                q_drop_card(0, J.room);
                if (J.accused == QC_PHONE) {
                    MH.skip[m]++;
                    play_sound(3);
                    q_say(m, m == 1 ? "For me? How odd. Hello? Hello?" : m == 2 ? "The Commissioner? Now? Oh, lor'." : "That'll be our Susan. I'll be ages, love.", QP_MENU);
                    return;
                }
                int r = q_other_clue(0, m);
                if (r < 0) {
                    q_say(m, "There's nothing in here that you haven't got.", QP_MENU);
                    return;
                }
                MH.know[0] |= (uint16_t)(1 << r);
                q_show_clue(r, QP_TURN);
                return;
            }
        J.used = false, J.phase = QP_TURN;
        break;
    case QP_CLUE:
        if (J.back == QP_NOTES)
            q_meet();
        else if (J.back == QP_TURN)
            J.phase = QP_TURN;
        else
            q_next();
        break;
    case QP_MEET:
        if (in(x, y, 20, 94, 80, 15))
            q_exchange(MH.turn, MH.turn ? 0 : J.who);
        else if (in(x, y, 108, 94, 80, 15))
            q_next();
        break;
    case QP_NAME:
        if (J.accused >= 0 && in(x, y, 20, 94, 80, 15))
            q_name_him(J.accused);
        else if (in(x, y, 108, 94, 80, 15)) {
            if (J.early)                /* it was the beginning of the turn: the dice are still there */
                J.phase = QP_TURN;
            else
                q_next();
        }
        break;
    case QP_SAY: case QP_VERDICT:
        if (J.phase == QP_SAY || !MH.turn || J.timer < 60)
            J.timer = 1;
        else
            J.timer = 59;
        break;
    case QP_END:
        if (in(x, y, 82, 134, 56, 15))
            parlour_begin(MH.level);
        else if (in(x, y, 142, 134, 54, 15))
            J.phase = QP_MENU;
        break;
    default:
        break;
    }
}
static void parlour_key(int c)
{
    if (c == 27) {
        if (J.phase == QP_MENU)
            parlour_close();
        else if (J.phase == QP_NOTES)
            J.phase = J.back;
        else
            J.phase = QP_MENU;
    } else if (J.phase == QP_TURN && !MH.turn && (c == ' ' || c == 13 || c == 3 || c == 'r')) {
        q_throw();
    } else if (c == 'n' && (J.phase == QP_TURN || J.phase == QP_MOVE || J.phase == QP_NAME)) {
        J.back = J.phase, J.phase = QP_NOTES;
    } else if (J.phase == QP_SAY || J.phase == QP_CLUE || J.phase == QP_NOTES || J.phase == QP_RULES || J.phase == QP_VERDICT) {
        parlour_click(100, 100);
    }
}
