#pragma once
/*
 * The manager's office (3; docs/DUNFERMLINE.md): the papers and their
 * questions, a word with a player, boys lent out, friendlies, the call from
 * the national team, what the assistant thinks, letters from supporters,
 * records, medals, challenges, and a holiday. All of it was written for
 * this game.
 */
static void x_squad_mood(int by, int form)
{
    for (int k = 0; k < f_nsquad[W.me]; k++) {
        struct man *m = &W.man[f_squad[W.me][k]];
        m->mood = (uint8_t)lim(m->mood + by, 5, 100), m->form = (uint8_t)lim(m->form + form, 0, 100);
    }
}
static void x_please(int fans, int board)
{
    struct club *k = &W.club[W.me];
    k->mood = (uint8_t)lim(k->mood + fans, 5, 100), W.board = (uint8_t)lim(W.board + board, 1, 100);
}
static void x_medal(int i);
static bool x_top_half(int c) { return f_place(c) * 2 <= f_size[W.club[c].div]; }

/* ---- the papers ask: $c the other club, $m a player, $u our club, $n the user, $b their manager ---- */
enum { Q_DERBY, Q_THRASHED, Q_ROUT, Q_SLUMP, Q_RUN, Q_TOP, Q_BOTTOM, Q_GIANTS, Q_BOY, Q_SULK, Q_SPENT, Q_REFEREE, Q_HOPES, Q_PIES, Q_NEEDLE, Q_WEATHER, Q_CAT, Q_STYLE, QUESTIONS };
struct answer { const char *say, *print; int8_t squad, form, fans, board, needle; };
static const struct question { const char *head, *ask; struct answer a[3]; } x_ask[QUESTIONS] = {
    { "It's the derby next!", "\"$c next,\" says the man from the Press. \"The whole town is talking about it. Are you nervous?\"",
      { { "\"We'll beat them.\"", "WE'LL BEAT THEM, SAYS $n. A bold headline, and $c have pinned it to their dressing room door.", 5, 4, 6, 0, 25 },
        { "\"It will be a hard game.\"", "$n EXPECTS A HARD GAME. Sensible words, and nobody can hold them against us later.", 1, 1, 1, 2, 0 },
        { "\"It's three points, like any other.\"", "JUST ANOTHER GAME? The supporters do not agree with $n, and have said so on the telephone.", 0, 3, -5, 1, 5 } } },
    { "What went wrong?", "\"That was a heavy defeat,\" says the reporter, kindly. \"Who is to blame?\"",
      { { "\"I am. I picked the team.\"", "BLAME ME, SAYS $n. The players read it on the bus and sat up straighter.", 8, 3, 2, -1, 0 },
        { "\"Some of them should be ashamed.\"", "$n: ASHAMED. It was read out in the dressing room, slowly.", -9, 6, 3, 0, 0 },
        { "\"It was one of those days.\"", "ONE OF THOSE DAYS. The supporters have had a few of those lately.", 1, 0, -3, -1, 0 } } },
    { "A result to frame", "\"What a performance!\" says the reporter. \"How good can this side be?\"",
      { { "\"As good as anybody.\"", "AS GOOD AS ANYBODY! $n is not hiding it, and scarves are selling.", 5, -3, 7, -1, 8 },
        { "\"Let's not get carried away.\"", "FEET ON THE GROUND. $n was seen to smile, once.", 1, 3, 0, 2, 0 },
        { "\"I was sorry for $c.\"", "SORRY FOR $c. They did not take it well.", 1, 0, 3, 0, 30 } } },
    { "Is the job safe?", "\"It has been a while since a win,\" the reporter says to his notebook. \"Do you fear for your job?\"",
      { { "\"Not for a moment.\"", "NOT WORRIED. The chairman raised an eyebrow at that.", 3, 2, 0, -2, 0 },
        { "\"We must do better, and we will.\"", "WE WILL DO BETTER. An honest answer, and people liked it.", 1, 3, 3, 2, 0 },
        { "\"Ask the chairman.\"", "ASK THE CHAIRMAN. They did. He said \"No comment\", and shut the door.", 0, 0, 1, -6, 0 } } },
    { "Unstoppable?", "\"One win after another! What is the secret?\"",
      { { "\"Hard work.\"", "HARD WORK, SAYS $n. The players groaned, and ran another lap.", 0, 3, 1, 2, 0 },
        { "\"The players. Every one of them.\"", "$n PRAISES PLAYERS. There were ten copies of it on the wall by noon.", 7, 0, 2, 0, 0 },
        { "\"The manager.\"", "THE SECRET IS ME. It was a joke, but it did not read like one.", -5, 0, 5, -1, 4 } } },
    { "Top of the table", "\"$u are top of the league. Can you stay there?\"",
      { { "\"We're going to win it.\"", "WE'LL WIN IT! Every other manager in the division has cut that out and kept it.", 4, -2, 9, 1, 15 },
        { "\"Ask me in May.\"", "ASK ME IN MAY. The reporter has put it in his diary.", 1, 2, 0, 2, 0 },
        { "\"I don't look at tables.\"", "$n DOESN'T LOOK. Nobody believes it.", 0, 1, -1, 0, 0 } } },
    { "Down among the dead men", "\"$u are in trouble,\" says the reporter. \"Will they go down?\"",
      { { "\"Over my dead body.\"", "OVER MY DEAD BODY. The supporters have painted it on a bed sheet.", 5, 4, 8, 0, 0 },
        { "\"There are plenty of games left.\"", "PLENTY OF GAMES LEFT. And that is true, for now.", 1, 1, 0, 1, 0 },
        { "\"We need new players.\"", "NOT GOOD ENOUGH? The ones we have can read.", -8, 2, 3, 0, 0 } } },
    { "A mountain to climb", "\"$c next. They are a good deal bigger than you. Any chance?\"",
      { { "\"They put their boots on like we do.\"", "THEY'RE ONLY HUMAN. $n has the players believing it.", 5, 5, 4, 0, 5 },
        { "\"We're looking forward to the day out.\"", "A DAY OUT. The supporters have booked eleven buses.", 2, -3, 3, 0, -5 },
        { "\"Nobody expects us to win.\"", "NOBODY EXPECTS. It takes the weight off, a little.", 0, 2, -3, 0, 0 } } },
    { "A star is born?", "\"Young $m looks the part. How good is he?\"",
      { { "\"The best I've seen at his age.\"", "THE BEST AT HIS AGE. His mother has bought every copy in the shop.", 1, 0, 6, 0, 0 },
        { "\"Let him learn his trade.\"", "LET HIM LEARN. The older ones nodded at that.", 2, 1, 0, 1, 0 },
        { "\"He still carries the kit.\"", "HE CARRIES THE KIT. And so he does, whistling.", 3, 0, 2, 0, 0 } } },
    { "Trouble in the camp?", "\"We hear $m is not happy. Will he be leaving?\"",
      { { "\"He is going nowhere.\"", "$m STAYS, SAYS $n. That is settled, then, in one of their minds.", 0, 0, 5, 1, 0 },
        { "\"Every player has his price.\"", "FOR SALE? Telephones are ringing about $m.", -4, 0, -3, 2, 0 },
        { "\"That's between him and me.\"", "NO COMMENT ON $m. The dressing room thinks that is as it should be.", 5, 0, 0, 0, 0 } } },
    { "The big spender", "\"You've been busy with the cheque book. Is it enough to win things?\"",
      { { "\"It had better be!\"", "IT HAD BETTER BE. The chairman laughed, but not for long.", 0, 3, 4, -3, 0 },
        { "\"Money doesn't score goals.\"", "MONEY DOESN'T SCORE. The bank manager was glad to hear it.", 1, 0, 0, 2, 0 },
        { "\"I'm not finished yet.\"", "MORE TO COME! The supporters are delighted. The players are counting heads.", -4, 0, 7, -1, 0 } } },
    { "About that referee", "\"There was a decision or two on Saturday. What did you make of the referee?\"",
      { { "\"He needs new glasses.\"", "EYE TEST FOR REF? $n thinks the referee needs glasses, and has been fined for thinking it aloud.", 4, 0, 7, -3, 0 },
        { "\"They have a hard job.\"", "A HARD JOB, SAYS $n. The Association has sent a nice letter.", 0, 0, -2, 3, 0 },
        { "\"I didn't see it.\"", "$n DIDN'T SEE IT. $n never does.", 0, 0, 1, 0, 0 } } },
    { "What are your hopes?", "\"Between ourselves,\" says the reporter, turning a page, \"where will $u be in five years?\"",
      { { "\"Playing in Europe.\"", "NEXT STOP, EUROPE. One supporter has already applied for a passport.", 3, 0, 6, -1, 0 },
        { "\"Better than we are today.\"", "ONWARDS, SAYS $n. The board likes a plan that costs nothing.", 1, 0, 1, 3, 0 },
        { "\"I'd like to see Saturday first.\"", "ONE DAY AT A TIME. The older supporters approved.", 2, 1, 1, 0, 0 } } },
    { "The great pie debate", "\"Our readers want to know about the pies. Two have written to say they are cold in the middle.\"",
      { { "\"I'll see to it myself.\"", "$n IN PIE PROMISE. This is the most popular thing any manager of $u has ever said.", 0, 0, 9, 0, 0 },
        { "\"The players eat them. They're fine.\"", "PLAYERS LIVE ON PIES! That was not quite what was meant, and the physio has been in tears.", 2, -2, 3, -1, 0 },
        { "\"I'm here to talk about football.\"", "NO PIES, PLEASE. A chilly answer, like the pies.", 0, 1, -5, 1, 0 } } },
    { "Fighting talk from $c", "\"$b of $c says your side is lucky and your tactics are out of the Ark. Anything to say?\"",
      { { "\"We'll see on the pitch.\"", "SEE YOU ON THE PITCH. Short, and it made the players grin.", 4, 3, 3, 0, 10 },
        { "\"A fine manager. I wish them well.\"", "$n TURNS THE OTHER CHEEK. There was no answer to that, and there has been none.", 0, 0, 0, 3, -30 },
        { "\"Who?\"", "\"WHO?\" It is on T-shirts already.", 5, 0, 8, -2, 35 } } },
    { "The state of the pitch", "\"Your pitch looked heavy in all this weather. Does it suit you?\"",
      { { "\"It's the same for both sides.\"", "SAME FOR BOTH. The groundsman has been given a biscuit.", 0, 1, 0, 1, 0 },
        { "\"We could play on a ploughed field.\"", "BRING ON THE MUD! The boot boy has handed in his notice.", 3, 2, 3, 0, 0 },
        { "\"The board should buy a new one.\"", "NEW PITCH, PLEASE. The board read that over breakfast.", 1, 0, 2, -4, 0 } } },
    { "The black cat", "\"A black cat with a white spot walked across your pitch at training. Lucky or unlucky?\"",
      { { "\"Lucky. He can stay.\"", "$u SIGN BLACK CAT. No fee was paid. He sleeps in the boot room and has his own peg.", 4, 1, 7, 0, 0 },
        { "\"He had a better touch than our midfield.\"", "CAT SHOWS UP MIDFIELD. The midfield have been practising.", -4, 5, 5, 0, 0 },
        { "\"I don't believe in luck.\"", "NO LUCK NEEDED. The cat was seen to shrug.", 0, 1, -2, 1, 0 } } },
    { "Pretty or useful?", "\"Would you sooner win ugly or lose playing well?\"",
      { { "\"Win. Always win.\"", "WIN UGLY! The players liked that better than the purists did.", 2, 2, 1, 2, 0 },
        { "\"People pay to be entertained.\"", "THE ENTERTAINERS. Tickets for Saturday are going well.", 2, 0, 7, -1, 0 },
        { "\"Could I do both?\"", "BOTH, PLEASE. The reporter underlined it.", 1, 1, 2, 0, 0 } } },
};
static void x_words(char *t, int n, const char *s, int man, int club)
{
    int at = 0;
    for (; *s && at < n - 1; s++) {
        const char *w = 0;
        char one[48];
        if (*s == '$') {
            s++;
            if (*s == 'c')
                w = club < CLUBS ? club_[club].shortly : "the others";
            else if (*s == 'u')
                w = W.me != FREE ? club_[W.me].shortly : "the club";
            else if (*s == 'm')
                w = man < MEN && W.man[man].last ? f_last(&W.man[man]) : "the player";
            else if (*s == 'n')
                w = W.name[1];
            else if (*s == 'b')
                w = club < CLUBS && W.club[club].boss < BOSSES ? f_boss_name(&W.boss[W.club[club].boss], one, sizeof one) : "The manager";
            else if (!*s)
                break;
        }
        if (!w)
            t[at++] = *s;
        else
            while (*w && at < n - 1)
                t[at++] = *w++;
    }
    t[at] = 0;
}
static void x_question(int q, int man, int club)
{
    if (XT.press || W.me == FREE)
        return;
    XT.press = (uint8_t)(q + 1), XT.press_slot = W.slot, XT.press_club = (uint8_t)club;
    f_tell(N_PRESS, man, club, 0, q, true);
}
static bool x_asked(const struct news *n) { return n->kind == N_PRESS && !n->x && XT.press == n->v + 1 && n->slot == XT.press_slot; }
static void x_reply(struct news *n, int which)
{
    if (!x_asked(n) || W.me == FREE || which < 0 || which > 2)
        return;
    const struct answer *a = &x_ask[n->v].a[which];
    n->x = (uint16_t)(which + 1), n->flags &= (uint8_t)~2u, XT.press = 0, XT.answers++;
    x_squad_mood(a->squad, a->form), x_please(a->fans, a->board);
    if (n->club < BRITISH && a->needle) {
        if (XT.needle_club != n->club)
            XT.needle_club = n->club, XT.needle = 40;
        XT.needle = (uint8_t)lim(XT.needle + a->needle, 0, 100);
    }
    if (n->v == Q_REFEREE && which == 0)
        f_pay(K_FINES, 500 + W.club[W.me].rep * 20);
    if (n->v == Q_SULK && n->man < MEN && W.man[n->man].club == W.me) {
        struct man *m = &W.man[n->man];
        m->mood = (uint8_t)lim(m->mood + (which == 0 ? 8 : which == 1 ? -10 : 5), 5, 100);
        if (which == 1)
            m->flags |= T_LISTED, m->flags &= (uint8_t)~T_KEEP;
    }
    if (n->v == Q_BOY && n->man < MEN && W.man[n->man].club == W.me)
        W.man[n->man].mood = (uint8_t)lim(W.man[n->man].mood + (which == 0 ? 15 : which == 1 ? 4 : -3), 5, 100);
    if (XT.answers == 20)
        x_medal(18);
}

/* ---- a word with a player ---- */
enum { SAY_PRAISE, SAY_MORE, SAY_PROMISE, SAY_FINE, SAYS };
static const char *const x_say[SAYS] = { "\"You're doing well.\"", "\"I want more from you.\"", "\"You'll have your place.\"", "Fine him a week's wages" };
static struct word *x_word(int man)     /* one had with him lately, or 0 */
{
    for (int i = 0; i < WORDS; i++)
        if (XT.word[i].man == man && XT.word[i].until > W.slot)
            return &XT.word[i];
    return 0;
}
static const char *x_have_word(int i, int say)          /* gives what he makes of it */
{
    struct man *m = &W.man[i];
    if (W.me == FREE || m->club != W.me || say < 0 || say >= SAYS)
        return "He is not here.";
    if (x_word(i))
        return "He was in here only the other day. Give him time.";
    int k = 0, mood = 0, form = 0;
    for (int j = 0; j < WORDS; j++)
        if (XT.word[j].man >= MEN || XT.word[j].until <= W.slot) {
            k = j;
            break;
        } else if (XT.word[j].kind == 0 && (XT.word[k].kind || XT.word[j].until < XT.word[k].until)) {
            k = j;
        }
    XT.word[k] = (struct word){ (uint16_t)i, (uint8_t)MIN(W.slot + (say == SAY_PROMISE ? 12 : 8), 250), say == SAY_PROMISE, (uint8_t)MIN(m->apps + m->subs, 250), 0 };
    const char *t;
    int age = f_age(m);
    if (say == SAY_PRAISE) {
        if (m->form >= 55)
            mood = 12, form = 3, t = "He goes out two inches taller. It was true, and he knows it.";
        else if (m->form >= 40)
            mood = 6, t = "\"Thanks, boss.\" He shuts the door behind him very gently.";
        else
            mood = -2, t = "He looks at you oddly. He has been awful for weeks, and both of you know it.";
    } else if (say == SAY_MORE) {
        if (m->temper > 62)
            mood = -14, form = m->form < 50 ? 6 : -4, t = "The door slams, and a picture falls off the wall. He may play better for it, but he won't thank you.";
        else if (m->form < 50)
            mood = age < 23 ? -3 : -5, form = 14, t = "He nods for a long time. \"Fair enough,\" he says, and is the last to leave training.";
        else
            mood = -10, t = "\"More? I've been playing out of my skin!\" He has a point.";
    } else if (say == SAY_PROMISE) {
        mood = 18, t = "He shakes your hand. He will remember this: two games in the next six weeks, or he will feel cheated.";
        if (m->mood + mood > 45)
            m->flags &= (uint8_t)~T_UNHAPPY;
    } else if (m->off || m->booked > 5) {
        f_pay(K_OTHER_IN, m->wage), XT.fined = 1;
        mood = -9, form = 4, t = "He pays up. The others think it was fair, after the cards he has had.";
        x_please(0, 1);
    } else {
        mood = -25, t = "\"What for?\" It is a good question, and by the evening the whole dressing room is asking it.";
        x_squad_mood(-3, 0);
    }
    m->mood = (uint8_t)lim(m->mood + mood, 5, 100), m->form = (uint8_t)lim(m->form + form, 0, 100);
    return t;
}
static void x_promises(void)            /* each half week: has it been kept? */
{
    for (int j = 0; j < WORDS; j++) {
        struct word *w = &XT.word[j];
        if (w->man >= MEN || w->until > W.slot)
            continue;
        struct man *m = &W.man[w->man];
        if (w->kind == 1 && m->last && m->club == W.me && !m->hurt) {
            bool kept = m->apps + m->subs >= w->games + 2;
            m->mood = (uint8_t)lim(m->mood + (kept ? 10 : -30), 5, 100);
            if (!kept)
                f_tell(N_PROMISE, w->man, W.me, 0, 0, false);
        }
        w->man = MEN;
    }
}

/* ---- lent out, to play ---- */
static int x_lent(void) { int n = 0; for (int i = 0; i < MEN; i++) n += W.man[i].last && W.me != FREE && W.man[i].lender == W.me && W.man[i].club != W.me; return n; }
static void x_lend(void)                /* each week: does somebody want one of those marked for loan? */
{
    if (!f_window())
        return;
    for (int k = 0; k < f_nsquad[W.me]; k++) {
        int i = f_squad[W.me][k], g;
        struct man *m = &W.man[i];
        if (!(m->flags & T_LOANS) || m->lender != FREE || m->hurt || f_nsquad[W.me] <= 16 || !pc(35))
            continue;
        g = f_good(m);
        for (int t = 0; t < 80; t++) {
            int c = (int)rnd(BRITISH), wage = m->wage, until = m->until, flags = m->flags, joined = m->joined;
            if (c == W.me || f_nsquad[c] > 32 || W.club[c].rep > g + 5 || W.club[c].rep < g - 12)
                continue;
            f_move(i, c, 0);
            m->lender = W.me, m->back = (uint8_t)MIN(W.slot + 26, SLOTS - 2), m->wage = (uint16_t)wage, m->until = (uint8_t)until, m->flags = (uint8_t)flags, m->joined = (uint8_t)joined;
            f_tell(N_LENT, i, c, 0, 0, false);
            if (++XT.lent == 5)
                x_medal(19);
            return;
        }
    }
}

/* ---- friendlies the user asks for ---- */
static int x_friendlies(void)           /* to come */
{
    int n = 0;
    for (int i = 0; i < W.ngames; i++)
        n += W.game[i].comp == C_FRIEND && !(W.game[i].flags & G_DONE) && W.game[i].slot >= W.slot && (W.game[i].home == W.me || W.game[i].away == W.me);
    return n;
}
static int x_friendly(int how)          /* 0 somebody small, 1 our size, 2 somebody big; gives the game, or -1 */
{
    static const int8_t lo[3] = { -24, -5, 9 }, hi[3] = { -7, 6, 34 };
    if (W.me == FREE || x_friendlies() >= 3 || W.ngames > GAMES - 200)
        return -1;
    int rep = W.club[W.me].rep;
    for (int t = 0; t < 600; t++) {
        int c = (int)rnd(CLUBS), by = W.club[c].rep - rep;
        if (c == W.me || by < lo[how] - t / 60 || by > hi[how] || x_derby(W.me, c))
            continue;
        int s = f_free_slot(W.me, c, W.slot + 1, MIN(W.slot + 12, SAT(39)));
        if (s < 0)
            continue;
        int g = f_add_game(W.me, c, C_FRIEND, 0, s, 0);
        if (g < 0)
            return -1;
        if (how == 2)
            f_pay(K_OTHER_OUT, f_round(f_worth(W.club[c].rep) / 3 + 500));      /* they do not come for nothing */
        f_tell(N_FRIENDLY, g, c, s, 0, false);
        return g;
    }
    return -1;
}

/* ---- the national teams ---- */
static void x_nations(void)
{
    enum { LANDS = 128, CAPS = 16 };
    static uint8_t top[LANDS][CAPS], n[LANDS];
    memset(top, 0, sizeof top), memset(n, 0, sizeof n);
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        int g = m->last && !m->hurt && m->nation < LANDS ? f_good(m) : 0;
        if (g <= top[m->nation % LANDS][CAPS - 1])
            continue;
        uint8_t *t = top[m->nation];
        int k = CAPS - 1;
        for (; k && t[k - 1] < g; k--)
            t[k] = t[k - 1];
        t[k] = (uint8_t)g;
    }
    int mine = 0, first = MEN;
    for (int i = 0; i < MEN; i++) {
        struct man *m = &W.man[i];
        if (!m->last || m->hurt || m->nation >= LANDS)
            continue;
        int g = f_good(m);
        if (g < 46 || g < top[m->nation][CAPS - 1] || n[m->nation] >= CAPS)
            continue;
        n[m->nation]++;
        m->caps = (uint8_t)MIN(m->caps + 1, 200), m->fit = (uint8_t)MAX(m->fit - 12, 30), m->mood = (uint8_t)MIN(m->mood + 5, 100);
        if (m->club == W.me && W.me != FREE) {
            if (first == MEN || g > f_good(&W.man[first]))
                first = i;
            mine++;
            if (m->caps == 1)
                f_tell(N_FIRST_CAP, i, W.me, m->nation, 0, false);
            if (pc(3))
                m->hurt = (uint8_t)(2 + rnd(6)), m->wound = (uint8_t)rnd(12), f_tell(N_HURT, i, W.me, 2, m->hurt, false);
        }
    }
    if (mine) {
        f_tell(N_CALLED, first, W.me, mine, 0, false);
        x_medal(16);
    }
    int home = W.me != FREE && !f_scot(W.club[W.me].div) ? 0 : 1, them = 4 + (int)rnd(28), us = 0;   /* and how they got on */
    for (int k = 0; k < 11; k++)
        us += top[home][k];
    int d = us / 11 - (62 + (int)rnd(20)), h = (int)rnd(3) + (d > 0 && pc(55)) + (d > 10 && pc(50)), a = (int)rnd(3) + (d < 0 && pc(55)) - (d > 8 && pc(50));
    if (them < fd_lands && them != 7)
        f_tell(N_NATION, MEN, FREE, home * 256 + them, MAX(h, 0) * 16 + MAX(a, 0), false);
}

/* ---- what the assistant thinks ---- */
static bool x_advice(int k, char *t, int n)     /* the k-th thing on his mind; false: no more */
{
    int at = 0, tired = 0, sulk = -1, ends = 0, hurt = 0, better = -1, than = -1, gap = 5;
#define THINKS(yes, ...) do { if ((yes) && at++ == k) { ksnprintf(t, (size_t)n, __VA_ARGS__); return true; } } while (0)
    const struct club *c = &W.club[W.me];
    for (int j = 0; j < f_nsquad[W.me]; j++) {
        int i = f_squad[W.me][j];
        const struct man *m = &W.man[i];
        bool in = false;
        for (int p = 0; p < 11; p++)
            in = in || W.team.pick[p] == i;
        tired += in && m->fit < 72, hurt += m->hurt != 0, ends += m->until + 90 <= W.year + 1 && m->lender == FREE && f_grade(W.me, i) < 60;
        if (m->flags & T_UNHAPPY && (sulk < 0 || f_good(m) > f_good(&W.man[sulk])))
            sulk = i;
        if (!in && f_able(m))
            for (int p = 0; p < 11; p++) {
                int o = W.team.pick[p], role = f_shape[W.team.shape].at[p].role;
                if (o < MEN && f_ready(m, role) - f_ready(&W.man[o], role) > gap)
                    gap = f_ready(m, role) - f_ready(&W.man[o], role), better = i, than = o;
            }
    }
    THINKS(f_trouble(), "\"The team sheet has a hole in it, boss: somebody is hurt, banned or gone.\"");
    THINKS(better >= 0, "\"%s would do better than %s, if you ask me.\"", f_last(&W.man[better]), f_last(&W.man[than]));
    THINKS(tired > 2, "\"%d of the side are tired. Rest a few, or go easy in training.\"", tired);
    THINKS(sulk >= 0, "\"%s has a face like thunder. Have a word with him, on his page.\"", f_last(&W.man[MAX(sulk, 0)]));
    THINKS(ends, "\"%d good player%s will be out of contract in June.\"", ends, ends == 1 ? "" : "s");
    THINKS(hurt > 4, "\"There are %d in the treatment room. A better physio would be worth his wages.\"", hurt);
    THINKS(!W.staff[J_PHYSIO].good, "\"We have no physio. I have been using a sponge.\"");
    THINKS(!W.staff[J_SCOUT].good, "\"There is nobody to send out scouting.\"");
    THINKS(c->money < 0, "\"The bank has been on again. We must sell somebody, or fill the ground.\"");
    THINKS(W.ticket > 7 + c->rep / 8, "\"People say the tickets cost too much. They say it at my door, too.\"");
    THINKS(f_nsquad[W.me] > 34, "\"%d players is a lot of mouths. Lend a few of the boys out.\"", f_nsquad[W.me]);
    THINKS(f_nsquad[W.me] < 18, "\"Only %d players. One bad week and I'll be playing myself.\"", f_nsquad[W.me]);
    THINKS(W.board < 30, "\"The chairman has stopped saying good morning. We need results.\"");
    THINKS(c->mood > 80, "\"The supporters are singing your name. I've asked them to do mine.\"");
    THINKS(at == 0, "\"Nothing to worry about, boss. I'll put the kettle on.\"");
#undef THINKS
    return false;
}
static void x_lines(int c, int v[4])    /* its goalkeeper, defence, midfield and attack */
{
    uint16_t p[16];
    int n[4] = { 0 };
    const uint16_t *q = p;
    int shape = c == W.me ? W.team.shape : W.club[c].shape;
    v[0] = v[1] = v[2] = v[3] = 0;
    if (c == W.me)
        q = W.team.pick;
    else if (!f_best_team(c, shape, p, false))
        return;
    for (int i = 0; i < 11; i++)
        if (q[i] < MEN) {
            int role = f_shape[shape].at[i].role, l = f_line(role);
            v[l] += f_at(&W.man[q[i]], role), n[l]++;
        }
    for (int l = 0; l < 4; l++)
        v[l] /= MAX(n[l], 1);
}
static int x_star(int c)                /* the one to watch, or -1 */
{
    int best = -1, bv = -1;
    for (int k = 0; k < f_nsquad[c]; k++) {
        const struct man *m = &W.man[f_squad[c][k]];
        int v = f_able(m) ? f_good(m) * 3 + m->goals * 2 + m->helps + m->form / 5 : -1;
        if (v > bv)
            bv = v, best = f_squad[c][k];
    }
    return best;
}
struct plan { uint8_t style, bold, hard, trap; const char *why; };
static struct plan x_plan(int game)     /* how the assistant would play it */
{
    const struct game *g = &W.game[game];
    int o = g->home == W.me ? g->away : g->home, us[4], them[4], wx = x_weather(g);
    x_lines(W.me, us), x_lines(o, them);
    int d = (us[1] + us[2] + us[3]) - (them[1] + them[2] + them[3]);
    struct plan p = { 0, 1, 1, 0, "They are much like us. Play our own game." };
    if (wx == WX_RAIN || wx == WX_POUR || wx == WX_SNOW)
        p.style = 2, p.why = "Nobody will pass on that pitch. Get it forward early.";
    else if (us[2] > them[2] + 3)
        p.style = 1, p.why = "Our midfield is the better one. Keep the ball and make them run.";
    else if (them[2] > us[2] + 3 && us[3] >= them[1] - 4)
        p.style = 3, p.why = "They will have the ball. Sit tight, and break.";
    else if (them[1] < us[3])
        p.style = 4, p.why = "Their defence is shaky. Chase everything.";
    p.bold = (uint8_t)(d < -24 ? 0 : d > 24 && g->home == W.me ? 2 : 1);
    p.trap = us[1] > them[3];
    return p;
}

/* ---- letters ---- */
enum { L_ANY, L_WIN, L_LOSE, L_DEAR, L_CHEAP, L_TOP, L_LOW, L_WHENS };
static const struct { uint8_t when; const char *head, *text; } x_letter[] = {
    { L_ANY, "A letter from a supporter, aged 7", "\"Dear $n, please can you play $m in goal. I know he is not a goalkeeper. My dad says it cannot be any worse. Love from Kirsty.\"" },
    { L_ANY, "A letter about a bobble hat", "\"I have knitted hats for all of the players, and one for the big one with the cold ears. I did not know the size of $m, so his is a tea cosy. Yours, Mrs Petrie.\"" },
    { L_ANY, "A letter from row F", "\"I have sat behind the same pillar since 1961. Everybody tells me $m is having a good season and I am glad to hear it.\"" },
    { L_ANY, "A letter with a diagram", "\"I enclose a new system, 2-2-2-2-2, which I have tested on my grandsons. The arrows are where they go. The gravy is an accident.\"" },
    { L_ANY, "A letter from a dog's owner", "\"It was my dog on the pitch on Saturday. He is very sorry. He would like it noted that he beat three men and hit the post.\"" },
    { L_ANY, "A letter about the tannoy", "\"For eleven years I have been asked over the loudspeaker to move a blue car. I do not own a car. Please thank whoever it is for thinking of me.\"" },
    { L_ANY, "A letter from the tea hut", "\"We are out of brown sauce again. I would not trouble you, but there has been talk of a march.\"" },
    { L_ANY, "A letter from a wedding", "\"We are to be married at three o'clock on Saturday and half of the guests have asked if you could move the game. Could you?\"" },
    { L_ANY, "A letter for the black cat", "\"To the cat, c/o the boot room. Congratulations on keeping your place. Enclosed: one sardine.\" It has been passed on." },
    { L_WIN, "A very happy letter", "\"I have not smiled at a football match since 1968 and my face hurts. Keep it up. Yours, A. Gillespie.\"" },
    { L_WIN, "A letter from a barber", "\"Four lads have been in asking for the $m haircut. I told them it is only that he does not own a comb.\"" },
    { L_WIN, "A letter from a rival", "\"I support the other lot and I would like it known that I enjoyed that very much and will deny it.\"" },
    { L_LOSE, "A letter without a stamp", "\"I had to pay 26p for this myself when I got it back, which is still more than Saturday was worth.\"" },
    { L_LOSE, "A letter from a season ticket holder", "\"I would like to give back my season ticket. I would also like to keep it, because it is nearly spring. Please advise.\"" },
    { L_LOSE, "A helpful letter", "\"The goal is the big white thing at the end. There is one at each end. I enclose a photograph.\"" },
    { L_DEAR, "A letter about the price", "\"I could go to the pictures twice and the baths once for what you are asking. At the baths I would at least see somebody dive properly.\"" },
    { L_CHEAP, "A letter of thanks", "\"At these prices I can bring all five of the children. I am sorry about the noise.\"" },
    { L_TOP, "A letter from the bookmaker", "\"In August a wee man put two pounds on you to win the league. He has been in every day since to look at the slip.\"" },
    { L_LOW, "A letter from the minister", "\"I have mentioned the club in my prayers three weeks running. I feel I should tell you that I have also mentioned the goalkeeper.\"" },
};
enum { LETTERS = sizeof x_letter / sizeof *x_letter };
static void x_post(void)
{
    const struct club *k = &W.club[W.me];
    int fair = 5 + k->rep / 8, last = k->form[5] ? k->form[5] : k->form[0], place = f_place(W.me), size = f_size[k->div];
    bool on[L_WHENS] = { true, last == 3, last == 1, W.ticket > fair + 2, W.ticket < fair - 2, f_played(&k->t) > 8 && place <= 2, f_played(&k->t) > 8 && place > size - 3 };
    for (int t = 0; t < 20; t++) {
        int i = (int)rnd(LETTERS);
        if (!on[x_letter[i].when] || !f_nsquad[W.me])
            continue;
        f_tell(N_LETTER, f_squad[W.me][rnd(f_nsquad[W.me])], W.me, i, 0, false);
        return;
    }
}

/* ---- medals ---- */
static const struct { const char *name, *for_; } x_medals[MEDALS] = {
    { "First blood", "Win a match" }, { "Five on the trot", "Win five in a row" }, { "Hard to beat", "Fifteen games unbeaten" }, { "Ours, thank you", "Win a derby" },
    { "Town hero", "Win five derbies" }, { "Cricket score", "Win by six or more" }, { "Giant killer", "Beat a far stronger side in a cup" }, { "Full house", "Fill your ground" },
    { "Champion", "Win a league" }, { "On the up", "Win promotion" }, { "Silverware", "Win a cup" }, { "The double", "League and cup in one season" },
    { "King of Europe", "Win a European trophy" }, { "Top flight", "Finish a season in a top division, and stay" }, { "Golden boot", "A player with 30 goals" }, { "Bargain hunter", "Sell a player for a million" },
    { "Flying the flag", "A player called up by his country" }, { "Safe hands", "Ten games without letting one in" }, { "Man of words", "Answer the papers 20 times" }, { "Good neighbour", "Lend out five players" },
    { "Long service", "Five seasons at one club" }, { "Old hand", "A hundred wins" }, { "Challenge met", "Finish a challenge" }, { "Ten years on", "Ten seasons a manager" },
};
static void x_medal(int i)
{
    if (XT.medal[i])
        return;
    XT.medal[i] = W.year;
    f_tell(N_MEDAL, MEN, W.me, i, 0, false);
}
static int x_medal_count(void) { int n = 0; for (int i = 0; i < MEDALS; i++) n += XT.medal[i] != 0; return n; }

/* ---- challenges ---- */
static const struct challenge { const char *name, *club, *story, *goal; uint8_t years; } x_challenge[CHALLENGES] = {
    { "Twelve points behind", "Dunfermline", "A form was filled in wrongly in the spring and the league has taken twelve points away before a ball is kicked. The lawyers say it will be put right. The lawyers have said that before.", "Do not go down this season.", 1 },
    { "The bank is at the door", "Partick", "The money has been spent, and so has some that was not there. The bank wants it back and the chairman has started to use the side entrance.", "End a season owing nothing, without going down.", 2 },
    { "No cheque book", "Dunfermline", "\"We believe in youth,\" says the chairman, meaning that there is no money. You may take players for nothing, borrow them and bring on your own, but not pay for one.", "Finish in the top five of the Premier Division.", 3 },
    { "A cup for Cowdenbeath", "Cowdenbeath", "The trophy cabinet has a kettle in it. The supporters would dearly like to move the kettle.", "Win a cup. Any cup.", 5 },
    { "All the way up", "Hartlepool", "They have never been out of the bottom two divisions, and the wind comes straight off the sea. Where better to begin?", "Reach the Premier League.", 8 },
    { "The impossible double", "Dunfermline", "Two clubs win everything. Everybody says so. It has been true for so long that nobody checks any more.", "Win the league and the Scottish Cup in one season.", 10 },
    { "Nights in Europe", "Aberdeen", "They did it once, in the rain, and the town has never forgotten it. It would like to do it again.", "Win a European trophy.", 10 },
};
static void x_challenge_on(int i)       /* the game has just been made */
{
    int me = W.me;
    struct club *k = &W.club[me];
    XT.scen = (uint8_t)(i + 1), XT.scen_state = 1, XT.scen_year = W.year, XT.scen_club = (uint8_t)me;
    if (i == 0)
        k->t.less = -12;
    else if (i == 1)
        k->money = -f_round(f_worth(k->rep) * 25), W.debt = f_round(f_worth(k->rep) * 60 + 50000), W.fund = 0;
    else if (i == 2)
        W.fund = 0;
}
static bool x_no_cheques(void) { return XT.scen == 3 && XT.scen_state == 1; }
static void x_challenge_over(bool won)
{
    XT.scen_state = won ? 2 : 3;
    f_tell(N_CHALLENGE, MEN, XT.scen_club, XT.scen - 1, won, false);
    if (won)
        x_medal(22), W.rep = (uint8_t)MIN(W.rep + 6, 99);
}

/* ---- the hooks: after a game, each week, at the end ---- */
static int x_last_question = -1;
static void x_after(struct play *p)     /* the user's game is over and is in the tables */
{
    const struct game *g = &W.game[p->game];
    bool home = g->home == W.me;
    int o = home ? g->away : g->home, us = home ? g->h : g->a, them = home ? g->a : g->h, d = us - them, won = f_winner(g) == W.me || d > 0;
    if (g->comp == C_FRIEND)
        return;
    struct best_game b = { g->home, g->away, g->h, g->a, W.year, g->comp, g->gate };
#define BY(q) ABS((q).hg - (q).ag)
    if (d > 0 && (!XT.win.year || d > BY(XT.win) || (d == BY(XT.win) && us > MAX(XT.win.hg, XT.win.ag))))
        XT.win = b;
    if (d < 0 && (!XT.loss.year || -d > BY(XT.loss)))
        XT.loss = b;
#undef BY
    if (home && !(g->flags & G_NEUTRAL)) {
        if (!XT.crowd.year || g->gate > XT.crowd.gate)
            XT.crowd = b;
        if (g->gate >= W.club[W.me].holds * 10)
            x_medal(7);
    }
    XT.run = (uint16_t)(d >= 0 ? XT.run + 1 : 0), XT.wins = (uint16_t)(d > 0 ? XT.wins + 1 : 0), XT.dry = (uint16_t)(d > 0 ? 0 : XT.dry + 1), XT.clean = (uint16_t)(XT.clean + !them);
    XT.run_best = MAX(XT.run_best, XT.run), XT.wins_best = MAX(XT.wins_best, XT.wins), XT.dry_worst = MAX(XT.dry_worst, XT.dry);
    for (int i = 0; i < p->s[!home].n; i++) {
        const struct player *q = &p->s[!home].p[i];
        if (q->man < MEN && W.man[q->man].club == W.me && ((i < 11 && q->puff > 0) || q->came))
            XT.apps[q->man]++, XT.goals[q->man] = (uint16_t)(XT.goals[q->man] + q->goals);
        if (q->man < MEN && W.man[q->man].goals >= 30)
            x_medal(14);
    }
    bool derby = x_derby(g->home, g->away);
    if (derby) {
        XT.derby[d > 0 ? 0 : d == 0 ? 1 : 2]++;
        x_please(d > 0 ? 7 : d < 0 ? -7 : 0, d > 0 ? 3 : d < 0 ? -2 : 0);
        if (d > 0)
            x_medal(3);
        if (XT.derby[0] == 5)
            x_medal(4);
    }
    if (won)
        x_medal(0);
    if (XT.wins == 5)
        x_medal(1);
    if (XT.run == 15)
        x_medal(2);
    if (d >= 6)
        x_medal(5);
    if (won && g->comp != C_LEAGUE && g->comp != C_PLAY && W.club[o].rep > W.club[W.me].rep + 11)
        x_medal(6);
    if (XT.clean >= 10)
        x_medal(17);
    if (W.won >= 100)
        x_medal(21);
    if (o == XT.needle_club)
        XT.needle = (uint8_t)(XT.needle * 3 / 4);
    /* and the reporters are waiting by the door */
    if (XT.press && W.slot > XT.press_slot + 4)
        XT.press = 0;
    if (!pc(derby || ABS(d) > 3 ? 70 : 32))
        return;
    const struct club *k = &W.club[W.me];
    int played = f_played(&k->t), place = f_place(W.me), boy = -1, sulk = -1, wx = p->weather;
    for (int j = 0; j < f_nsquad[W.me]; j++) {
        int i = f_squad[W.me][j];
        const struct man *m = &W.man[i];
        if (f_age(m) < 20 && m->apps > 3 && m->form > 55)
            boy = i;
        if ((m->flags & T_UNHAPPY) && f_grade(W.me, i) < 50)
            sulk = i;
    }
    int may[QUESTIONS], n = 0;
#define ASK(q, yes) ((yes) && (q) != x_last_question ? (void)(may[n++] = (q)) : (void)0)
    if (d <= -3)
        may[n++] = Q_THRASHED;
    else if (d >= 4)
        may[n++] = Q_ROUT;
    else if (XT.dry >= 6)
        may[n++] = Q_SLUMP;
    else if (XT.wins >= 5)
        ASK(Q_RUN, true);
    ASK(Q_TOP, played > 9 && place == 1), ASK(Q_BOTTOM, played > 11 && place > f_size[k->div] - 2);
    ASK(Q_BOY, boy >= 0), ASK(Q_SULK, sulk >= 0), ASK(Q_SPENT, W.spent > f_worth(k->rep) * 40);
    ASK(Q_NEEDLE, XT.needle_club < CLUBS && XT.needle > 55 && XT.needle_club != W.me), ASK(Q_WEATHER, wx == WX_POUR || wx == WX_SNOW);
    ASK(Q_REFEREE, d < 0), ASK(Q_HOPES, true), ASK(Q_PIES, home), ASK(Q_CAT, true), ASK(Q_STYLE, d >= 0);
#undef ASK
    if (!n)
        return;
    int q = may[n > 1 && (d <= -3 || d >= 4 || XT.dry >= 6) && pc(70) ? 0 : (int)rnd((unsigned)n)];
    x_question(q, q == Q_BOY ? boy : q == Q_SULK ? sulk : MEN, q == Q_NEEDLE ? XT.needle_club : o);
    x_last_question = q;
}
static void x_week(void)                /* the user has a club, and a week has gone */
{
    x_promises(), x_lend();
    for (int i = 0; i < MEN; i++)       /* those who have gone */
        if (XT.apps[i] && W.man[i].club != W.me && W.man[i].lender != W.me)
            x_left(i);
    if (W.slot > SAT(1) && W.slot < SAT(40) && pc(13))
        x_post();
    int g = f_next_game(W.me, W.slot + 1);
    if (g >= 0 && W.game[g].comp != C_FRIEND && W.game[g].slot <= W.slot + 2) {
        int o = W.game[g].home == W.me ? W.game[g].away : W.game[g].home;
        if (x_derby(W.me, o) && pc(75))
            x_question(Q_DERBY, MEN, o);
        else if (W.game[g].comp != C_LEAGUE && W.club[o].rep > W.club[W.me].rep + 12 && pc(60))
            x_question(Q_GIANTS, MEN, o);
    }
}
static void x_evening(void)             /* every half week, before the slot moves on */
{
    static const uint8_t week[5] = { 5, 9, 14, 28, 34 };
    for (int i = 0; i < 5; i++)
        if (W.slot == WED(week[i]))
            x_nations();
    if (XT.press && W.slot > XT.press_slot + 4)
        XT.press = 0;
}
static void x_season(const struct champs *h, int div, int place)        /* div, place: the user's, before anybody goes up or down */
{
    bool cup = false, league = W.me != FREE && place == 1, europe = false;
    for (int c = C_FA; c <= C_CWC && W.me != FREE; c++) {
        cup = cup || h->cup[c] == W.me;
        europe = europe || (c >= C_EC && h->cup[c] == W.me);
    }
    if (W.me != FREE) {
        int here = 0;
        for (int i = W.npast - 1; i >= 0 && W.past[i].club == W.me; i--)
            here++;
        int now = W.club[W.me].div;
        if (league)
            x_medal(8);
        if (now < div)
            x_medal(9);
        if (now == div && (now == E1 || now == S1))
            x_medal(13);
        if (league && cup)
            x_medal(11);
        if (europe)
            x_medal(12);
        if (here >= 5)
            x_medal(20);
    }
    if (W.npast >= 10)
        x_medal(23);
    memset(XT.word, 0, sizeof XT.word);
    for (int i = 0; i < WORDS; i++)
        XT.word[i].man = MEN;
    XT.press = 0, XT.clean = 0;
    if (XT.scen_state != 1 || !XT.scen)
        return;
    if (W.me != XT.scen_club) {
        x_challenge_over(false);
        return;
    }
    int now = W.club[W.me].div, i = XT.scen - 1, years = W.year - XT.scen_year + 1;
    bool down = now > div, won = false, lost = years >= x_challenge[i].years;
    switch (i) {
    case 0: won = !down, lost = down; break;
    case 1: won = !down && W.debt <= 0 && W.club[W.me].money >= 0, lost = lost || down; break;
    case 2: won = div == S1 && place <= 5, lost = lost || down; break;
    case 3: won = cup; break;
    case 4: won = now == E1; break;
    case 5: won = league && div == S1 && h->cup[C_SC] == W.me; break;
    default: won = europe; break;
    }
    if (won || lost)
        x_challenge_over(won);
}
static void x_new_club(void)
{
    for (int i = 0; i < MEN; i++)
        if (XT.apps[i])
            x_left(i);
    XT.press = 0, XT.run = XT.wins = XT.dry = XT.clean = 0, XT.needle_club = FREE;
    for (int i = 0; i < WORDS; i++)
        XT.word[i].man = MEN;
    if (XT.scen_state == 1 && W.me != XT.scen_club)
        x_challenge_over(false);
}

/* ---- a holiday: the assistant sees to it all ---- */
static int x_holiday(int slots)         /* gives how many games were played; it ends when something cannot wait */
{
    int games = 0;
    for (int s = 0; s < slots && W.me != FREE; s++) {
        f_others();
        int g = f_mine();
        if (g >= 0) {
            f_team_auto();
            if (f_trouble())
                break;
            f_start(&f_quick, g, true);
            while (f_quick.half != OVER)
                f_minute(&f_quick);
            f_mine_done(&f_quick), games++;
        }
        bool was = W.offer != FREE;
        f_evening();
        bool stop = W.slot == 0 || (W.offer != FREE && !was);
        for (int k = 0; k < 8; k++)
            stop = stop || W.asks[k].man < MEN;
        if (stop)
            break;
    }
    XT.holidays++;
    return games;
}
