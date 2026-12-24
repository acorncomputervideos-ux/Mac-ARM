#pragma once
/*
 * What is said (docs/DUNFERMLINE.md): the news, in a line and in a story,
 * and the commentary of a match. All of it was written for this game.
 */
static const char *const f_wound[12] = { "a twisted ankle", "a pulled hamstring", "a groin strain", "a bruised foot", "a knock on the knee", "a sore back", "a calf strain", "a dead leg", "a cracked rib", "a stiff neck", "a sprained wrist", "a thigh strain" };
static const char *const f_sponsors[12] = { "Tartan Taxis", "Kingdom Carpets", "Haar Knitwear", "Bridie & Sons, bakers", "Forth Fish Suppers", "Pixel Palace Arcade", "Lang Spoon Porridge", "Abbey Double Glazing", "Wee Dram Lemonade", "Bonnie Biscuits",
                                            "Muckle Tyres", "Ninefold Computers" };
static const char *const f_month[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *cl(int c) { return c < CLUBS ? club_[c].shortly : "nobody"; }
static const char *clubname(int c) { return c < CLUBS ? club_[c].name : "nobody"; }
static const char *mname(int i)         /* first name and surname; three at a time */
{
    static char t3[3][48];
    static int at;
    char *t = t3[at++ % 3];
    if (i >= MEN || !W.man[i].last)
        return "somebody";
    ksnprintf(t, 48, "%s%s%s", f_first(&W.man[i]), W.man[i].first && *f_first(&W.man[i]) ? " " : "", f_last(&W.man[i]));
    return t;
}
static const char *bname(int b)
{
    static char t3[3][48];
    static int at;
    if (b < 0 || b >= BOSSES || !W.boss[b].last)
        return "a caretaker";
    return f_boss_name(&W.boss[b], t3[at++ % 3], 48);
}
static const char *user(void) { static char t[44]; ksnprintf(t, sizeof t, "%s %s", W.name[0], W.name[1]); return t; }
static const char *nth(int n)
{
    static char t4[4][8];
    static int at;
    char *t = t4[at++ & 3];
    int d = n % 100 / 10 == 1 ? 0 : n % 10;
    ksnprintf(t, 8, "%d%s", n, d == 1 ? "st" : d == 2 ? "nd" : d == 3 ? "rd" : "th");
    return t;
}
static const char *halves(int h)        /* half weeks in words */
{
    static char t[24];
    int w = (h + 1) / 2;
    ksnprintf(t, sizeof t, h <= 1 ? "a few days" : w == 1 ? "a week" : "%d weeks", w);
    return t;
}
static const char *date_of(int day, bool year)
{
    static char t4[4][24];
    static int at;
    static const char wd[7][4] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    int y, m, d;
    char *s = t4[at++ & 3], mon[4];
    f_date(day, &y, &m, &d);
    memcpy(mon, f_month[m - 1], 3), mon[3] = 0;
    ksnprintf(s, 24, year ? "%s %d %s %d" : "%s %d %s", wd[day % 7], d, mon, y);
    return s;
}
static const char *score_of(const struct game *g)
{
    static char t[32];
    if (g->ph != g->pa)
        ksnprintf(t, sizeof t, "%d-%d (%d-%d pens)", g->h, g->a, g->ph, g->pa);
    else
        ksnprintf(t, sizeof t, "%d-%d%s", g->h, g->a, g->flags & G_ET ? " (aet)" : "");
    return t;
}
static const char *comp_of(const struct game *g)
{
    static char t[60];
    if (g->comp == C_LEAGUE)
        ksnprintf(t, sizeof t, "%s", f_div[W.club[g->home].div]);
    else if (g->comp == C_FRIEND)
        ksnprintf(t, sizeof t, "Friendly");
    else
        ksnprintf(t, sizeof t, "%s %s%s", f_comp[g->comp], f_round_name(g->comp, g->round), g->flags & G_REPLAY ? " replay" : g->flags & G_LEG1 ? ", 1st leg" : g->flags & G_LEG2 ? ", 2nd leg" : "");
    return t;
}
#define PICKED(...) ({ static const char *const p_[] = { __VA_ARGS__ }; p_[salt % (sizeof p_ / sizeof *p_)]; })

/* the headline (n letters at most) and the story */
static void f_news(const struct news *n, char *h, int hn, char *s, int sn)
{
    unsigned salt = (unsigned)(n->man * 7 + n->club * 3 + n->slot * 5 + n->x);
    const struct game *g = n->man < GAMES ? &W.game[n->man] : 0;
    const char *c = cl(n->club), *m = "", *l = "";
    int me = W.me;
    if (n->man < MEN && W.man[n->man].last)
        m = mname(n->man), l = f_last(&W.man[n->man]);
    else if (n->kind != N_SCOUTED)
        m = "A player", l = "the player";
    ksnprintf(h, (size_t)hn, "News"), s[0] = 0;
#define H(...) ksnprintf(h, (size_t)hn, __VA_ARGS__)
#define S(...) ksnprintf(s, (size_t)sn, __VA_ARGS__)
    switch (n->kind) {
    case N_WELCOME:
        H("%s takes over at %s", W.name[1], c);
        S("%s is the new manager of %s. \"The board has every faith,\" said the chairman, shaking hands for the photographers outside %s, \"and we look forward to a season to remember.\"\n\nThe Team page picks the side, Market finds new players, "
          "and Continue, at the top, goes on to the next day that matters.", user(), clubname(n->club), club_[n->club].ground);
        break;
    case N_WON: case N_DREW: case N_LOST:
        if (n->man >= W.ngames || !(g->flags & G_DONE) || g->slot != n->slot) {        /* of last season */
            H("An old result");
            break;
        }
        if (n->kind == N_WON)
            H(PICKED("%s %d %s %d: a fine win", "%s %d %s %d: job done", "%s %d %s %d: smiles all round", "%s %d %s %d: well played"), cl(g->home), g->h, cl(g->away), g->a);
        else if (n->kind == N_DREW)
            H(PICKED("%s %d %s %d: honours even", "%s %d %s %d: nothing between them", "%s %d %s %d: a point each"), cl(g->home), g->h, cl(g->away), g->a);
        else
            H(PICKED("%s %d %s %d: a day to forget", "%s %d %s %d: well beaten", "%s %d %s %d: long faces", "%s %d %s %d: not good enough"), cl(g->home), g->h, cl(g->away), g->a);
        S("%s\n%s %s, %s\n\n%s saw it%s. %s", comp_of(g), cl(g->home), score_of(g), cl(g->away), num(g->gate * 10), g->flags & G_NEUTRAL ? "" : "",
          n->kind == N_WON ? PICKED("\"The lads did everything I asked of them,\" said the manager.", "\"We deserved that,\" said a cheerful manager. \"It could have been more.\"", "The supporters sang all the way home.", "\"One game at a time,\" said the manager, trying not to smile.") :
          n->kind == N_DREW ? PICKED("\"A fair result,\" both managers agreed, for once.", "\"We'll take the point and move on,\" said the manager.", "Both sides will feel they might have won it.") :
          PICKED("\"We'll put it right on the training ground,\" said the manager.", "\"No complaints,\" said the manager. \"We were second best.\"", "The bus home was a quiet one.", "\"Football can be cruel,\" sighed the manager."));
        break;
    case N_HURT:
        H("%s out for %s", l, halves(n->v));
        S("%s has %s and will be out for %s or so. %s", m, n->man < MEN ? f_wound[W.man[n->man].wound % 12] : "a knock", halves(n->v), n->x == 2 ? "It happened while he was away with his country." : n->x ? "It happened in training." : "It happened during the match. The physio has him on the table now.");
        break;
    case N_FIT: H("%s is fit again", l), S("%s has been passed fit by the physio and is back in training. He will need a game or two to be at his best.", m); break;
    case N_BANNED: H("%s banned", l), S("%s will miss the next %d game%s %s.", m, (int)n->v, n->v == 1 ? "" : "s", n->x ? "after being sent off" : "after one booking too many"); break;
    case N_BID:
        H("%s bid %s for %s", c, cash(n->v), l);
        S("%s have offered %s for %s. You can take it, turn it down, or name your own price. They will not wait for ever.", clubname(n->club), cash(n->v), m);
        break;
    case N_BOUGHT:
        H("%s signs for %s", l, cl(me));
        S(n->v ? "%s has joined from %s for %s. \"It's a big club and I can't wait to get started,\" he said, holding up the scarf." : "%s has joined, and it cost nothing: he was with %s.", m, n->club < CLUBS ? clubname(n->club) : "nobody", cash(n->v));
        break;
    case N_LOANED: H("%s here on loan", l), S("%s has come from %s until the turn of the season, about three months. They still own him; we pay his wages.", m, clubname(n->club)); break;
    case N_SOLD: H("%s goes to %s for %s", l, c, cash(n->v)), S("%s has left for %s. The fee is %s.", m, clubname(n->club), cash(n->v)); break;
    case N_WORLD_BUY:
        H("%s join%s %s", l, "s", c);
        S(n->v ? "%s has moved from %s to %s for %s." : "%s, who was with %s, has signed for %s. No fee was paid.", m, n->x < CLUBS ? clubname(n->x) : "no club", clubname(n->club), cash(n->v));
        break;
    case N_SACKED: H("%s sack %s", c, n->man < BOSSES ? fd_pool + W.boss[n->man].last : "manager"), S("%s have parted company with %s. They are %s in the %s and the board has run out of patience.\n\nThe post is open.", clubname(n->club), bname(n->man), nth(MAX(n->x, 1)), n->club < CLUBS ? f_div[W.club[n->club].div] : "league"); break;
    case N_HIRED: H("%s name their man", c), S("%s is the new manager of %s.", bname(n->man), clubname(n->club)); break;
    case N_DRAW:
        H("%s: %s %s", f_comp[n->man % COMPS], c, n->man == C_PLAY ? "in the play-offs" : n->v ? "at home" : "away");
        S("%s, %s: we have been drawn %s %s.", f_comp[n->man % COMPS], f_round_name(n->man % COMPS, n->x), n->v ? "at home to" : "away to", clubname(n->club));
        if (n->man == C_PLAY)
            S("The play-offs! We meet %s with a place in a higher division at stake.", clubname(n->club));
        break;
    case N_CUP_OUT: H("Out of the %s", f_comp[n->man % COMPS]), S("Our %s ended in the %s, against %s.%s", f_comp[n->man % COMPS], f_round_name(n->man % COMPS, n->x), clubname(n->club), " There is always next year."); break;
    case N_CUP_WON: H("%s WIN THE %s!", c, f_comp[n->man % COMPS]), S("The %s is ours! The captain lifted it, the confetti came down, and %s will not sleep tonight. The prize is worth %s.", f_comp[n->man % COMPS], club_[n->club].nick, cash(n->v)); break;
    case N_CUP_WINNER: H("%s win the %s", c, f_comp[n->man % COMPS]), S("%s have won the %s.", clubname(n->club), f_comp[n->man % COMPS]); break;
    case N_CHAMPIONS: H("%s: champions", c), S("%s are the champions of the %s.", clubname(n->club), f_div[n->x % 10]); break;
    case N_UP: H("PROMOTED! Up to the %s", f_div[n->x % 10]), S("%s will play in the %s next season. The supporters are on the pitch, and nobody has the heart to move them.", clubname(n->club), f_div[n->x % 10]); break;
    case N_DOWN: H("Relegated to the %s", f_div[n->x % 10]), S("%s are down. Next season it is the %s, smaller crowds, and a lot of work to do.", clubname(n->club), f_div[n->x % 10]); break;
    case N_STAYED: H("%s finish %s", c, nth(MAX(n->x, 1))), S("%s ended the season %s in the %s.", clubname(n->club), nth(MAX(n->x, 1)), f_div[n->v % 10]); break;
    case N_BUILT: H("The builders have finished"), S("The work on the %s is done.", f_work[n->man % WORKS_]); break;
    case N_BOARD_BAD: H("The board is worried"), S("The chairman asked for a word. The club is %s and that is not what the board had in mind. Results must get better soon.", nth(MAX(n->x, 1))); break;
    case N_YOU_SACKED: H("%s sack %s", c, W.name[1]), S("\"We thank %s for the hard work and wish our former manager well,\" read the statement. The club was %s.\n\nClubs that need a manager are listed on the Manager page, and somebody may yet telephone.", user(), nth(MAX(n->x, 1))); break;
    case N_OFFER: H("%s want you", c), S("%s of the %s would like %s to be their manager. They want an answer in a week or two.", clubname(n->club), f_div[W.club[n->club].div], user()); break;
    case N_NO_JOB: H("%s say no", c), S("%s thank you for applying, but have decided to look elsewhere.", clubname(n->club)); break;
    case N_CONTRACT: H("%s's contract is running out", l), S("%s can leave for nothing in the summer unless he signs a new contract.", m); break;
    case N_LEFT: H("%s leaves", l), n->x ? S("%s has been let go. Paying up his contract cost %s.", m, cash(n->v)) : S("%s's contract is over and he has gone to look for another club.", m); break;
    case N_RETIRED: H("%s hangs up his boots", fd_pool + n->x), S("%s has retired from football at %d. There will be a clock.", fd_pool + n->x, (int)n->v); break;
    case N_YOUTH: H("%d boys sign on", n->x), S("The youth coach has taken on %d boys this summer. They are in the squad now; it will be a year or three before we know.", n->x); break;
    case N_SCOUTED:
        if (n->man < MEN)
            H("Scout's report: %s", l), S("%s has been watched, and his page now says how good he is.", m);
        else if (n->x)
            H("The chief scout is back"), S("He has found %d who might do for %s at %s or less. They are on the short list, on the Market page.", n->x, f_role_long[n->club % ROLES], cash(n->v));
        else
            H("The chief scout is back"), S("\"Nobody worth the petrol, boss.\"");
        break;
    case N_MONTH: H("%s: manager of the month", n->man < BOSSES ? fd_pool + W.boss[n->man].last : W.name[1]), S("%s of %s is the %s manager of the month for %s.", n->man < BOSSES ? bname(n->man) : user(), clubname(n->club), n->club < CLUBS ? f_div[W.club[n->club].div] : "", f_month[n->x % 12]); break;
    case N_POTY: H("%s: player of the year", l), S("%s of %s is the %s player of the year.", m, clubname(n->club), f_div[n->x % 10]); break;
    case N_DEBT: H("The bank has telephoned"), S("The club is %s in the red and pays interest on it every week. The board does not like it. Sell somebody, or fill the ground.", cash(-n->v)); break;
    case N_LOAN_BACK: H("%s goes back", l), S("%s's loan is over and he has gone home to %s.", m, n->x ? clubname(n->club) : "us"); break;
    case N_UNHAPPY: H("%s is unhappy", l), S(n->x ? "%s wants to be playing and has told the papers so." : "%s is not happy here and has told the papers so.", m); break;
    case N_NEWSEASON: H("The new season: %d-%02d", 1900 + W.year, (W.year + 1) % 100), S("The fixtures are out, and the season tickets are sold. The board would like us to finish %s or better, and there is %s to spend on players.", nth(MAX(n->x, 1)), cash(n->v)); break;
    case N_POSTPONED: H("%s game moved", c), S("The league game with %s has been put back to %s because of a cup-tie.", clubname(n->club), date_of(f_slot_day(n->x % SLOTS), false)); break;
    case N_EUROPE: H("%s are in Europe!", c), S("%s will play in the %s next season. Have your passports ready.", clubname(n->club), f_comp[n->x % COMPS]); break;
    case N_PRESS: {
        const struct question *q = &x_ask[(unsigned)n->v % QUESTIONS];
        char p[400];
        x_words(p, sizeof p, q->head, n->man, n->club), H("%s", p);
        if (n->x) {
            x_words(p, sizeof p, q->a[(n->x - 1) % 3].print, n->man, n->club);
            S("%s", p);
        } else {
            x_words(p, sizeof p, q->ask, n->man, n->club), S("%s", p);
            if (!x_asked(n))
                S("%s\n\nThe reporter waited, and then went home. The space in the paper was filled with a picture of the ground.", p);
        }
        break;
    }
    case N_PROMISE: H("%s: \"You gave me your word\"", l), S("%s was promised a place in the team and has hardly had one. He has told everybody who will listen, and some who would sooner not.", m); break;
    case N_LENT: H("%s goes to %s on loan", l, c), S("%s will play for %s for three months or so. He is still ours, and he should come back the better for it.", m, clubname(n->club)); break;
    case N_FRIENDLY: H("A friendly with %s", c), S("%s will visit us on %s for a friendly game. It counts for nothing, but the legs will be glad of it.", clubname(n->club), date_of(f_slot_day(n->x % SLOTS), false)); break;
    case N_FIRST_CAP: H("%s wins his first cap", l), S("%s has played for %s for the first time. His old school has asked for a signed photograph, and so has his mother.", m, f_land(n->x % fd_lands)); break;
    case N_CALLED: H(n->x > 1 ? "%d of ours are called up" : "%d of ours is called up", n->x), n->x > 1 ? S("%s and %d more have been away with their countries. They will be a little tired, and rather pleased.", m, n->x - 1) : S("%s has been away with his country. He will be a little tired, and rather pleased.", m); break;
    case N_NATION: {
        const char *a = n->x >> 8 ? "Scotland" : "England", *b = f_land((n->x & 255) % fd_lands);
        int f = n->v >> 4 & 15, g_ = n->v & 15;
        H("%s %d %s %d", a, f, b, g_);
        S(f > g_ ? "%s beat %s in midweek. Strangers were seen to hug." : f == g_ ? "%s drew with %s in midweek. The papers cannot decide whether to be pleased." : "%s lost to %s in midweek. The papers would like a word with everybody concerned.", a, b);
        break;
    }
    case N_LETTER: {
        char p[400];
        H("%s", x_letter[n->x % LETTERS].head), x_words(p, sizeof p, x_letter[n->x % LETTERS].text, n->man, n->club), S("%s", p);
        break;
    }
    case N_MEDAL: H("A medal: %s", x_medals[n->x % MEDALS].name), S("%s: that is worth a medal, and it is on the wall of your office with the others.", x_medals[n->x % MEDALS].for_); break;
    case N_CHALLENGE:
        H(n->v ? "The challenge is met!" : "The challenge is lost");
        S(n->v ? "%s: DONE. They said it could not be, and some of them have been made to say so again, slowly, into a microphone." : "%s: not this time. The game goes on, and so does the club, and nobody can take away the trying.", x_challenge[n->x % CHALLENGES].name);
        break;
    default: break;
    }
#undef H
#undef S
}

/* ---- commentary ---- */
static void f_say(const struct play *g, const struct event *e, char *t, int n)
{
    unsigned salt = e->salt;
    const struct side *s = &g->s[e->side], *o = &g->s[!e->side];
    const char *a = e->who >= 0 && e->who < 16 ? f_last(f_man(&s->p[e->who])) : "", *c = cl(s->club), *d = cl(o->club);
    bool other = e->kind == EV_SAVE || e->kind == EV_BLOCK || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT || e->kind == EV_HURT;
    const char *b = e->who2 >= 0 && e->who2 < 16 ? f_last(f_man(&(other ? o : s)->p[e->who2])) : "", *k = "the keeper";
    int kp = f_keeper(o);
    if (kp >= 0)
        k = f_last(f_man(&o->p[kp]));
    t[0] = 0;
#define T(...) ksnprintf(t, (size_t)n, __VA_ARGS__)
    switch (e->kind) {
    case EV_KICK: T(PICKED("We are under way!", "The referee looks at his watch, and off we go.", "The whistle, a roar, and the ball is rolling."), 0); break;
    case EV_HALF: T(PICKED("Half-time: %s %d, %s %d. Time for a pie.", "The whistle for half-time. %s %d, %s %d.", "In they go. %s %d, %s %d."), cl(g->s[0].club), e->h, cl(g->s[1].club), e->a); break;
    case EV_FULL: T(PICKED("It's all over! %s %d, %s %d.", "Full time: %s %d, %s %d.", "There goes the final whistle. %s %d, %s %d."), cl(g->s[0].club), e->h, cl(g->s[1].club), e->a); break;
    case EV_EXTRA: T("Nothing to choose between them: we will have extra time."); break;
    case EV_SHOOTOUT: T("It has come down to penalties. Some of them cannot look."); break;
    case EV_GOAL:
        switch (e->how) {
        case H_THROUGH: T(PICKED("GOAL! %s slips clear and rolls it in!", "GOAL! %s was through on his own, and he does not miss!", "GOAL! Lovely ball, and %s puts it away!", "GOAL! %s, one on one... it's in!"), a); break;
        case H_CROSS: T(PICKED("GOAL! %s rises highest and heads it in!", "GOAL! A great cross, and %s meets it at the far post!", "GOAL! %s, with his head, from six yards!"), a); break;
        case H_DRIBBLE: T(PICKED("GOAL! %s goes past one, past two... what a goal!", "GOAL! %s cuts inside and curls it in!", "GOAL! They could not get the ball off %s!"), a); break;
        case H_LONG: T(PICKED("GOAL! %s, from thirty yards! Unstoppable!", "GOAL! %s lets fly, and it goes in off the bar!", "GOAL! Where did that come from? %s from miles out!"), a); break;
        case H_CORNER: T(PICKED("GOAL! From the corner, %s heads it in!", "GOAL! They never cleared the corner, and %s forces it over the line!"), a); break;
        case H_FREE: T(PICKED("GOAL! The free kick... over the wall and in! %s!", "GOAL! %s bends the free kick round everybody!"), a); break;
        default: T(PICKED("GOAL! A scramble, and %s pokes it in!", "GOAL! Three of them went for it, and %s got there first!"), a); break;
        }
        break;
    case EV_PEN: T(PICKED("PENALTY to %s! %s picks up the ball...", "He's pointed to the spot! %s have a penalty, and %s will take it..."), c, a); break;
    case EV_PEN_GOAL: T(PICKED("GOAL! %s sends the keeper the wrong way!", "GOAL! %s, straight down the middle!", "GOAL! No mistake from %s!"), a); break;
    case EV_PEN_MISS: T(PICKED("SAVED! %s guessed right, and %s has his head in his hands!", "He's missed it! %s dives, and %s puts it against his legs!"), k, a); break;
    case EV_SAVE:
        switch (e->how) {
        case H_CROSS: case H_CORNER: T(PICKED("%s's header... tipped over by %s!", "%s gets his head to it, but %s holds on.", "A good header by %s, a better save by %s."), a, k); break;
        case H_LONG: T(PICKED("%s has a go from distance. %s has it covered.", "%s shoots from outside the box. Down goes %s to gather."), a, k); break;
        case H_FREE: T("The free kick from %s is on target, but %s sees it all the way.", a, k); break;
        default: T(PICKED("%s shoots... and %s saves!", "%s must score... no! What a stop by %s!", "%s tries to go round the keeper, but %s has it off his toes.", "Low from %s, and %s turns it round the post."), a, k); break;
        }
        break;
    case EV_WIDE:
        switch (e->how) {
        case H_CROSS: case H_CORNER: T(PICKED("%s heads it over the bar.", "%s got up well but could not keep it down.", "%s's header drifts wide."), a); break;
        case H_LONG: T(PICKED("%s tries his luck from thirty yards. Somebody in the car park has it now.", "%s from distance. Not today.", "%s hits it a long way over."), a); break;
        case H_FREE: T(PICKED("%s's free kick clears the wall, and the bar.", "Into the side netting from %s's free kick."), a); break;
        default: T(PICKED("%s drags it wide. He should have done better.", "%s, only the keeper to beat... wide!", "%s snatches at it, and the chance has gone.", "%s shoots across the goal. Nobody there to tap it in."), a); break;
        }
        break;
    case EV_POST: T(PICKED("%s hits the post! So close!", "%s... off the bar and away!", "The woodwork! %s cannot believe it!"), a); break;
    case EV_BLOCK: T(PICKED("%s shoots, but %s throws himself in the way.", "%s is about to pull the trigger when %s takes it off him.", "A brave block: %s had a clear sight of goal until %s got there."), a, b); break;
    case EV_YELLOW: T(PICKED("%s goes into the book.", "A late one by %s. The referee reaches for his pocket: yellow.", "%s has been asking for that. Booked."), a); break;
    case EV_RED: T(e->how ? "A second yellow for %s, and he's OFF! %s are a man short." : "OH DEAR. %s is OFF! A straight red. %s are a man short.", a, c); break;
    case EV_HURT: T(PICKED("%s is down after a knock from %s, and he can't go on.", "That looks nasty. %s limps off after a challenge by %s."), a, b); break;
    case EV_SUB: T("%s: %s comes on for %s.", c, a, b); break;
    case EV_OFFSIDE: T(PICKED("%s is through... no, the flag is up.", "Offside against %s. The trap worked that time."), a); break;
    case EV_CORNER: T(PICKED("Corner to %s.", "It's behind for a corner to %s."), c); break;
    case EV_SHOOT_IN: T(PICKED("%s... scores!", "%s puts it in the corner!", "%s sends %s the wrong way!"), a, k); break;
    case EV_SHOOT_OUT: T(PICKED("%s... saved by %s!", "%s puts it over the bar!", "%s... no! %s got a hand to it!"), a, k); break;
    default: break;
    }
    (void)d;
#undef T
}
static const char *f_idle(const struct play *g, unsigned salt)  /* when nothing much happens */
{
    static const char *const sky[WEATHERS][3] = {
        { "The sun is in the goalkeeper's eyes, or so he will say.", "A fine day for it. Shirt sleeves in the stand.", "Not a cloud up there, and not much going on down here." },
        { "Grey sky, grey seats, grey tea.", "It might rain. It might not. The football is the same.", "The floodlights flicker, and everybody looks up." },
        { "It's raining steadily now, and nobody has gone home.", "The ball skids off a wet patch and into touch.", "Umbrellas up in the corner. Groans from behind them." },
        { "It is coming down in sheets. The ball has stopped in a puddle.", "The referee tries a bounce. It doesn't.", "You could sail a boat in that penalty area." },
        { "The goal kick goes up, stops, and comes back again.", "A pie wrapper beats three men.", "The corner flags are lying down." },
        { "They are sweeping the lines so that the referee can find them.", "A snowball lands near the linesman. He looks at the crowd. The crowd looks at the sky.", "Eleven men in white. Nobody can see them." },
        { "We think that was a shot. There was a noise.", "Somebody has the ball. More than that we cannot tell you.", "The far stand has asked what the score is." },
        { "They are all over at the touchline for a drink of water.", "It's too hot to run, and nobody is.", "An ice-cream van can be heard. Several defenders look round." },
    };
    if (g->derby && salt % 5 == 0)
        return salt % 3 == 0 ? "You could cut the air with a knife. It's that sort of game." : salt % 3 == 1 ? "Two songs at once, one from each end, and neither is polite." : "They would not lend each other an umbrella, these two.";
    if (salt % 4 == 1)
        return sky[g->weather % WEATHERS][salt / 4 % 3];
    return PICKED("A lot of midfield, not a lot of football.", "The ball goes out for a throw.", "Patient stuff. Somebody shouts for a shot.", "A dog has got on the pitch. No, it's off again.", "Back to the keeper, and there are groans.",
                  "Good tackling in the middle of the park.", "A long ball, and nobody near it.", "The manager is out of the dugout, waving.", "It's a fine contest in midfield.", "Somebody's hat has blown on to the pitch.", "A neat move, but it comes to nothing.",
                  "The ball is in the stand. An old man is keeping it.", "A black cat with a white spot trots along the touchline.", "The physio has run on, and has forgotten why.", "\"Pass it!\" shouts the whole of the east stand. He doesn't.",
                  "A lovely pass, to nobody in particular.", "The linesman's flag is up. He was only stretching.", "The substitutes are warming up, or trying to keep warm.", "The captain is pointing. Everybody else is pointing too.",
                  "A bootlace. The game waits.", "The tannoy asks for the owner of a blue car.", "The tea hut has a longer queue than the ticket office.", "He shapes to shoot, thinks about it, and goes home by way of his own half.",
                  "One of the ball boys has the best touch we have seen today.", "Throw in. Another throw in. And there's a throw in.");
}
