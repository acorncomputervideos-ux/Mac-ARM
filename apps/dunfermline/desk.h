/*
 * The Office page (3; docs/DUNFERMLINE.md): the desk, the next opponents,
 * records, medals, and the challenge that is on. Part of view.h.
 */
static const char *const office_tabs[5] = { "Your desk", "Next game", "Records", "Medals", "Challenge" };
static void draw_desk(int x, int y)
{
    char s[220];
    panel_(x, y, BW, 118, "What your assistant thinks");
    if (W.staff[J_ASSIST].good)
        ksnprintf(s, sizeof s, "%s %s", fd_pool + W.staff[J_ASSIST].first, fd_pool + W.staff[J_ASSIST].last), right(x + BW - 6, y + 2, s, GREY4);
    clip(x, y, BW, 118);
    int yy = y + 17;
    for (int k = 0; k < 7 && yy < y + 108 && x_advice(k, s, sizeof s); k++)
        disc(2 * x + 14, 2 * yy + 7, 3, pal_[GOLD]), yy = wrapped(x + 13, yy, BW - 20, s, WHITE) + 3;
    unclip();
    y += 122;
    panel_(x, y, 192, 66, "Friendly games");
    int n = x_friendlies();
    if (n < 3)
        ksnprintf(s, sizeof s, n ? "%d arranged. You may ask for %d more." : "Telephone somebody and arrange one:", n, 3 - n);
    else
        ksnprintf(s, sizeof s, "Three are arranged, and that is plenty.");
    text(x + 6, y + 17, s, GREY3);
    static const char *const who[3] = { "A small club", "Our size", "A big name" };
    for (int i = 0; i < 3; i++)
        push(I_FRIENDLY, i, x + 5 + i * 62, y + 30, 59, 14, who[i], n < 3 ? PLAIN : FAINT);
    ksnprintf(s, sizeof s, "A big name wants %s for coming.", cash(f_round(f_worth(MIN(W.club[W.me].rep + 15, 90)) / 3 + 500))), text(x + 6, y + 50, s, GREY2);
    panel_(x + 196, y, BW - 196, 66, "A holiday");
    text(x + 202, y + 17, "Your assistant picks the team and", GREY3), text(x + 202, y + 27, "plays the games while you are away.", GREY3);
    push(I_HOLIDAY, 2, x + 202, y + 44, 56, 14, "A week", PLAIN), push(I_HOLIDAY, 4, x + 262, y + 44, 56, 14, "Two", PLAIN), push(I_HOLIDAY, 8, x + 322, y + 44, 58, 14, "A month", PLAIN);
    y += 70;
    panel_(x, y, BW, BY + BH - y, "Out on loan");
    yy = y + 14, n = 0;
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        if (!m->last || m->lender != W.me || m->club == W.me)
            continue;
        if (yy + 10 <= BY + BH) {
            strip(x, yy, BW, n, over_row(I_MAN, i));
            text(x + 4, yy + 1, f_role[f_main(m)], GOLD), text_in(x + 20, yy + 1, 120, mname(i), WHITE), text(x + 146, yy + 1, cl(m->club), GREY4);
            ksnprintf(s, sizeof s, "%d game%s, %d goal%s", m->apps + m->subs, m->apps + m->subs == 1 ? "" : "s", m->goals, m->goals == 1 ? "" : "s"), text(x + 240, yy + 1, s, GREY4);
            ksnprintf(s, sizeof s, "ability %d", f_good(m)), right(x + BW - 6, yy + 1, s, good_colour(f_good(m)));
            button_at(I_MAN, i, x, yy, BW, 10);
            yy += 10;
        }
        n++;
    }
    if (!n)
        text(x + 6, y + 18, "Nobody. Mark a boy \"For loan\" on his page, and somebody may telephone.", GREY2);
}
static void draw_next(int x, int y)
{
    static const char *const part[4] = { "In goal", "Defence", "Midfield", "Attack" };
    char s[220];
    int g = next_game();
    if (g < 0) {
        panel_(x, y, BW, 40, "The next opponents"), text(x + 6, y + 18, "There are no more games this season.", GREY3);
        return;
    }
    const struct game *q = &W.game[g];
    bool home = q->home == W.me;
    int o = home ? q->away : q->home, us[4], them[4], wx = x_weather(q);
    panel_(x, y, BW, 58, 0), head_(x, y, BW, clubname(o));
    button_at(I_CLUB, o, x, y, BW, 58);
    shirt(x + 8, y + 24, kit_of(o));
    ksnprintf(s, sizeof s, "%s, %s, %s", comp_of(q), home ? "at home" : q->flags & G_NEUTRAL ? "on neutral ground" : "away", date_of(f_slot_day(q->slot), false)), text(x + 34, y + 18, s, WHITE);
    if (o < BRITISH)
        ksnprintf(s, sizeof s, "They are %s in the %s", nth(MAX(f_place(o), 1)), f_div[W.club[o].div % 10]);
    else
        ksnprintf(s, sizeof s, "From %s", club_[o].land);
    text(x + 34, y + 30, s, GREY3);
    ksnprintf(s, sizeof s, "Weather: %s", x_weather_[wx]), text(x + 34, y + 42, s, wx == WX_FINE || wx == WX_GREY ? GREY3 : SKY);
    form_(x + BW - 54, y + 18, W.club[o].form);
    if (x_derby(W.me, o))
        right(x + BW - 6, y + 42, "A DERBY!", GOLD);
    else if (o == XT.needle_club && XT.needle > 45)
        right(x + BW - 6, y + 42, "No love is lost here", ORANGE);
    y += 62;
    x_lines(W.me, us), x_lines(o, them);
    panel_(x, y, BW, 72, "Man for man");
    text(x + 74, y + 2, "Us", GREY4), right(x + BW - 40, y + 2, "Them", GREY4);
    for (int i = 0; i < 4; i++) {
        int yy = y + 18 + i * 13, d = us[i] - them[i];
        text(x + 6, yy, part[i], GREY4);
        meter(x + 74, yy + 1, 100, us[i], 100, d >= 0 ? GREEN : GOLD), text(x + 178, yy, num(us[i]), good_colour(us[i]));
        meter(x + 244, yy + 1, 100, them[i], 100, d <= 0 ? GREEN : GOLD), text(x + 348, yy, num(them[i]), good_colour(them[i]));
        centre(x + 216, yy, d > 3 ? "better" : d < -3 ? "worse" : "level", d > 3 ? GREEN : d < -3 ? RED : GREY3);
    }
    y += 76;
    panel_(x, y, BW, 40, "How they play");
    const struct club *k = &W.club[o];
    ksnprintf(s, sizeof s, "%s, %s. %s.", f_shape[k->shape].name, k->style == 0 ? "a bit of everything" : k->style == 1 ? "all passing" : k->style == 2 ? "with the long ball" : k->style == 3 ? "on the counter-attack" : "chasing everything",
              k->hard == 2 ? "Mind your shins" : "Hard but fair"), text(x + 6, y + 16, s, WHITE);
    int st = x_star(o);
    if (st >= 0) {
        const struct man *m = &W.man[st];
        ksnprintf(s, sizeof s, "The one to watch is %s, %s", mname(st), m->pos == 1 ? "their goalkeeper" : f_line(f_main(m)) == 1 ? "at the back" : f_line(f_main(m)) == 2 ? "in midfield" : "up front");
        text(x + 6, y + 28, s, GREY3), button_at(I_MAN, st, x, y + 26, BW, 12);
        if (m->goals)
            ksnprintf(s, sizeof s, "%d goal%s", m->goals, m->goals == 1 ? "" : "s"), right(x + BW - 6, y + 28, s, GOLD);
    }
    y += 44;
    panel_(x, y, BW, BY + BH - y, "What your assistant would do");
    struct plan p = x_plan(g);
    ksnprintf(s, sizeof s, "\"%s\"", p.why);
    int yy = wrapped(x + 6, y + 17, BW - 12, s, WHITE);
    ksnprintf(s, sizeof s, "Style: %s. Attack: %s. Tackling: %s. Offside trap: %s.", f_style[p.style], f_bold[p.bold], f_hard[p.hard], p.trap ? "Yes" : "No"), text(x + 6, yy + 3, s, GREY3);
    bool so = W.team.style == p.style && W.team.bold == p.bold && W.team.hard == p.hard && W.team.trap == p.trap;
    push(I_PLAN, 0, x + 6, BY + BH - 18, 120, 14, so ? "That is what we do" : "Do as he says", so ? FAINT : GO), push(I_NAV, S_TEAM, x + 130, BY + BH - 18, 80, 14, "The team", PLAIN);
}
static void record_line(int x, int y, int i, const char *what, const struct best_game *b)
{
    char s[120];
    strip(x, y, BW, i, false), text(x + 6, y + 1, what, GREY4);
    if (!b->year) {
        text(x + 112, y + 1, "-", SLATE);
        return;
    }
    ksnprintf(s, sizeof s, "%s %d-%d %s", cl(b->h), b->hg, b->ag, cl(b->a)), text(x + 112, y + 1, s, WHITE);
    ksnprintf(s, sizeof s, "%s, %d", num(b->gate * 10), 1900 + b->year), right(x + BW - 6, y + 1, s, GREY3);
}
static void draw_records(int x, int y)
{
    char s[140];
    panel_(x, y, BW, 78, "Your club's records");
    right(x + BW - 6, y + 2, "Crowd, season", GREY4);
    record_line(x, y + 14, 0, "Biggest win", &XT.win), record_line(x, y + 24, 1, "Heaviest defeat", &XT.loss), record_line(x, y + 34, 2, "Largest crowd", &XT.crowd);
    ksnprintf(s, sizeof s, "Longest without defeat: %d. Wins in a row: %d. Longest without a win: %d.", XT.run_best, XT.wins_best, XT.dry_worst), text(x + 6, y + 50, s, WHITE);
    ksnprintf(s, sizeof s, "Derbies: won %d, drew %d, lost %d.", XT.derby[0], XT.derby[1], XT.derby[2]), text(x + 6, y + 63, s, GREY3);
    if (XT.run > 2)
        ksnprintf(s, sizeof s, "Unbeaten in %d now", XT.run), right(x + BW - 6, y + 63, s, GREEN);
    y += 82;
    for (int k = 0; k < 2; k++) {
        static struct line top[14];
        int px = x + k * 197, w = 192, n = x_top(top, 14, k);
        panel_(px, y, w, BY + BH - y, k ? "Most goals for you" : "Most games for you");
        if (!n)
            text(px + 6, y + 18, k ? "Nobody has scored yet." : "Nobody has played yet.", GREY2);
        for (int i = 0; i < n; i++) {
            int yy = y + 14 + i * 11;
            box(px, yy, w, 11, i & 1 ? NAVY2 : NAVY);
            right(px + 16, yy + 2, num(i + 1), GREY2), text_in(px + 22, yy + 2, 112, top[i].name, top[i].here ? WHITE : GREY3);
            right(px + 158, yy + 2, num(k ? top[i].goals : top[i].apps), GOLD), right(px + w - 6, yy + 2, num(k ? top[i].apps : top[i].goals), GREY2);
        }
    }
}
static void draw_medals(int x, int y)
{
    char s[80];
    panel_(x, y, BW, BY + BH - y, "Medals");
    ksnprintf(s, sizeof s, "%d of %d", x_medal_count(), MEDALS), right(x + BW - 6, y + 2, s, GOLD);
    for (int i = 0; i < MEDALS; i++) {
        int xx = x + 5 + i / 12 * 192, yy = y + 17 + i % 12 * 20;
        bool got = XT.medal[i];
        fill(2 * xx + 2, 2 * yy, 6, 10, got ? RED2 : SLATE), fill(2 * xx + 14, 2 * yy, 6, 10, got ? BLUE : SLATE);     /* a ribbon, and the medal */
        disc(2 * xx + 11, 2 * yy + 19, 10, 0x05070c), disc(2 * xx + 11, 2 * yy + 19, 9, got ? 0xc89010 : 0x26344c), disc(2 * xx + 10, 2 * yy + 18, 6, got ? 0xffe63c : 0x30405c);
        text(xx + 16, yy, x_medals[i].name, got ? WHITE : GREY3), text(xx + 16, yy + 9, x_medals[i].for_, got ? SKY : GREY1);
        if (got)
            ksnprintf(s, sizeof s, "%d", 1900 + XT.medal[i]), right(xx + 184, yy, s, GREY3);
    }
}
static void draw_challenge(int x, int y)
{
    char s[60];
    panel_(x, y, BW, BY + BH - y, XT.scen ? x_challenge[XT.scen - 1].name : "No challenge");
    if (!XT.scen) {
        wrapped(x + 8, y + 20, BW - 16, "This is an ordinary game: nobody has asked you for the impossible. For that, begin a new game and choose Challenges under the divisions.", WHITE);
        return;
    }
    const struct challenge *c = &x_challenge[XT.scen - 1];
    int yy = wrapped(x + 8, y + 20, BW - 16, c->story, WHITE) + 10;
    text(x + 8, yy, "What is wanted", GREY4), yy = wrapped(x + 90, yy, BW - 100, c->goal, GOLD) + 6;
    text(x + 8, yy, "By", GREY4), ksnprintf(s, sizeof s, "the summer of %d", 1900 + XT.scen_year + c->years), text(x + 90, yy, s, WHITE), yy += 22;
    big(x + 8, yy, XT.scen_state == 1 ? "It is on" : XT.scen_state == 2 ? "DONE!" : "It was not to be", XT.scen_state == 1 ? SKY : XT.scen_state == 2 ? GOLD : RED, 2);
    if (XT.scen_state > 1)
        text(x + 8, yy + 24, "The game goes on as long as you like.", GREY3);
}
static void draw_office(void)
{
    tabs(BX, BY, 5, office_tabs, 75);
    if (W.me == FREE && see.tab < 2) {
        panel_(BX, BY + 16, BW, 40, "You have no club"), text(BX + 6, BY + 36, "And so no desk. The Manager page lists the clubs that need somebody.", GREY4);
        return;
    }
    static void (*const page[5])(int, int) = { draw_desk, draw_next, draw_records, draw_medals, draw_challenge };
    page[lim(see.tab, 0, 4)](BX, BY + 16);
}
/* the challenges, on the page where a game begins */
static void draw_begin_challenges(void)
{
    panel_(112, 56, 190, 246, "Which challenge?");
    for (int i = 0; i < CHALLENGES; i++) {
        int y = 72 + i * 24, c = x_club(x_challenge[i].club);
        push(I_SCEN, i + 1, 116, y, 182, 21, "", see.begin_scen == i + 1 ? LIT : PLAIN);
        little_shirt(122, y + 6, kit_of(c)), text_in(136, y + 7, 160, x_challenge[i].name, see.begin_scen == i + 1 ? INK : WHITE);
    }
    const struct challenge *c = &x_challenge[lim(see.begin_scen - 1, 0, CHALLENGES - 1)];
    char s[60];
    panel_(308, 56, SW_ - 314, 196, cl(x_club(c->club)));
    int y = wrapped(314, 76, 150, c->name, GOLD);
    y = wrapped(314, y + 4, 150, c->story, WHITE), y = wrapped(314, y + 6, 150, c->goal, GOLD);
    ksnprintf(s, sizeof s, c->years == 1 ? "You have one season." : "You have %d seasons.", c->years), text(314, y + 4, s, GREY3);
}
