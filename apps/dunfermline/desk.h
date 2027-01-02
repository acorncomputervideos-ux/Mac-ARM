/*
 * The Office page (3; docs/DUNFERMLINE.md): the desk, the next opponents,
 * records, medals, and the challenge that is on. Part of view.h.
 */
static const char *const office_tabs[5] = { "Your desk", "Next game", "Records", "Medals", "Challenge" };
static void draw_desk(int x, int y)
{
    char s[220];
    int lw = 276, rw = BW - lw - 3, rx = x + lw + 3, top = y;
    panel_(x, y, lw, 150, "What your assistant thinks");
    if (W.staff[J_ASSIST].good)
        ksnprintf(s, sizeof s, "%s %s", fd_pool + W.staff[J_ASSIST].first, fd_pool + W.staff[J_ASSIST].last), right(x + lw - 6, y + 2, s, GREY4);
    clip(x, y, lw, 150);
    int yy = y + 17;
    for (int k = 0; k < 9 && yy < y + 140 && x_advice(k, s, sizeof s); k++)
        disc(2 * x + 14, 2 * yy + 7, 3, pal_[GOLD]), yy = wrapped(x + 13, yy, lw - 20, s, WHITE) + 3;
    unclip();
    panel_(rx, top, rw, 88, "Friendly games");
    int n = x_friendlies();
    if (n < 3)
        ksnprintf(s, sizeof s, n ? "%d arranged. You may ask for %d more." : "Telephone somebody and arrange one:", n, 3 - n);
    else
        ksnprintf(s, sizeof s, "Three are arranged, and that is plenty.");
    shadowed(rx + 5, top + 16, s, WHITE);
    static const char *const who[3] = { "A small club", "One of our size", "A big name" };
    for (int i = 0; i < 3; i++) {
        ksnprintf(s, sizeof s, "%s%s", who[i], i == 2 ? ", for " : ""), i == 2 ? (void)ksnprintf(s + 16, sizeof s - 16, "%s", cash(f_round(f_worth(MIN(W.club[W.me].rep + 15, 90)) / 3 + 500))) : (void)0;
        push(I_FRIENDLY, i, rx + 3, top + 30 + i * 18, rw - 6, 16, s, n < 3 ? PLAIN : FAINT);
    }
    panel_(rx, top + 91, rw, 59, "A holiday");
    shadowed(rx + 5, top + 106, "Your assistant picks the team and", GREY4), shadowed(rx + 5, top + 116, "plays the games while you are away.", GREY4);
    int bw = (rw - 6) / 3;
    push(I_HOLIDAY, 2, rx + 3, top + 131, bw - 2, 16, "A week", PLAIN), push(I_HOLIDAY, 4, rx + 3 + bw, top + 131, bw - 2, 16, "Two", PLAIN), push(I_HOLIDAY, 8, rx + 3 + 2 * bw, top + 131, bw, 16, "A month", PLAIN);
    y += 153;
    panel_(x, y, BW, BY + BH - y, "Out on loan");
    yy = y + 12, n = 0;
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        if (!m->last || m->lender != W.me || m->club == W.me)
            continue;
        if (yy + RH <= BY + BH) {
            row_(x, yy, BW, RH, n, over_row(I_MAN, i));
            tag(x + 1, yy, f_role[f_main(m)], line_colour[f_line(f_main(m))]), put_in(x + 20, yy, 140, mname(i), WHITE), put(x + 170, yy, cl(m->club), GREY4);
            ksnprintf(s, sizeof s, "%d game%s, %d goal%s", m->apps + m->subs, m->apps + m->subs == 1 ? "" : "s", m->goals, m->goals == 1 ? "" : "s"), shadowed(x + 300, yy + 2, s, GREY4);
            tile(x + BW - 32, yy, 28, num(f_good(m)), f_good(m));
            button_at(I_MAN, i, x, yy, BW, RH);
            yy += RH;
        }
        n++;
    }
    if (!n)
        shadowed(x + 6, y + 18, "Nobody. Mark a boy \"For loan\" on his page, and somebody may telephone.", GREY3);
}
static void draw_next(int x, int y)
{
    static const char *const part[4] = { "In goal", "Defence", "Midfield", "Attack" };
    char s[220];
    int g = next_game();
    if (g < 0) {
        panel_(x, y, BW, 40, "The next opponents"), put(x + 6, y + 18, "There are no more games this season.", WHITE);
        return;
    }
    const struct game *q = &W.game[g];
    bool home = q->home == W.me;
    int o = home ? q->away : q->home, us[4], them[4], wx = x_weather(q);
    panel_(x, y, BW, 52, clubname(o));
    button_at(I_CLUB, o, x, y, BW, 52);
    great_shirt(x + 5, y + 20, kit_of(o), 0);
    ksnprintf(s, sizeof s, "%s, %s, %s", comp_of(q), home ? "at home" : q->flags & G_NEUTRAL ? "on neutral ground" : "away", date_of(f_slot_day(q->slot), false)), put_in(x + 38, y + 14, BW - 110, s, WHITE);
    if (o < BRITISH)
        ksnprintf(s, sizeof s, "They are %s in the %s", nth(MAX(f_place(o), 1)), f_div[W.club[o].div % 10]);
    else
        ksnprintf(s, sizeof s, "From %s", club_[o].land);
    shadowed(x + 38, y + 28, s, GREY4);
    ksnprintf(s, sizeof s, "Weather: %s", x_weather_[wx]), shadowed(x + 38, y + 39, s, wx == WX_FINE || wx == WX_GREY ? GREY3 : SKY);
    form_(x + BW - 58, y + 16, W.club[o].form);
    if (x_derby(W.me, o))
        note_tag(x + BW - 4, y + 38, "A DERBY!", GOLD);
    else if (o == XT.needle_club && XT.needle > 45)
        note_tag(x + BW - 4, y + 38, "No love is lost here", ORANGE);
    y += 55;
    x_lines(W.me, us), x_lines(o, them);
    panel_(x, y, BW, 12 + 4 * 13, "Man for man");
    shadowed(x + 104, y + 2, "Us", GREY4), right(x + BW - 38, y + 2, "Them", GREY4);
    for (int i = 0; i < 4; i++) {
        int yy = y + 12 + i * 13, d = us[i] - them[i];
        row_(x, yy, BW, 13, i, false), put(x + 5, yy + 1, part[i], WHITE);
        meter(x + 104, yy + 4, 110, us[i], 100, d >= 0 ? GREEN2 : GOLD2), tile(x + 76, yy + 1, 24, num(us[i]), us[i]);
        meter(x + 320, yy + 4, 110, them[i], 100, d <= 0 ? GREEN2 : GOLD2), tile(x + 434, yy + 1, 24, num(them[i]), them[i]);
        put_mid(x + 267, yy + 1, d > 3 ? "better" : d < -3 ? "worse" : "level", d > 3 ? GREEN : d < -3 ? RED : GREY4);
    }
    y += 67;
    panel_(x, y, BW, 40, "How they play");
    const struct club *k = &W.club[o];
    ksnprintf(s, sizeof s, "%s, %s. %s.", f_shape[k->shape].name, k->style == 0 ? "a bit of everything" : k->style == 1 ? "all passing" : k->style == 2 ? "with the long ball" : k->style == 3 ? "on the counter-attack" : "chasing everything",
              k->hard == 2 ? "Mind your shins" : "Hard but fair"), put(x + 5, y + 13, s, WHITE);
    int st = x_star(o);
    if (st >= 0) {
        const struct man *m = &W.man[st];
        ksnprintf(s, sizeof s, "The one to watch is %s, %s", mname(st), m->pos == 1 ? "their goalkeeper" : f_line(f_main(m)) == 1 ? "at the back" : f_line(f_main(m)) == 2 ? "in midfield" : "up front");
        shadowed(x + 5, y + 28, s, GREY4), button_at(I_MAN, st, x, y + 26, BW, 12);
        if (m->goals)
            ksnprintf(s, sizeof s, "%d goal%s", m->goals, m->goals == 1 ? "" : "s"), right(x + BW - 6, y + 28, s, GOLD);
    }
    y += 43;
    panel_(x, y, BW, BY + BH - y, "What your assistant would do");
    struct plan p = x_plan(g);
    ksnprintf(s, sizeof s, "\"%s\"", p.why);
    int yy = wrapped(x + 5, y + 15, BW - 10, s, WHITE);
    ksnprintf(s, sizeof s, "Style: %s. Attack: %s. Tackling: %s. Offside trap: %s.", f_style[p.style], f_bold[p.bold], f_hard[p.hard], p.trap ? "Yes" : "No"), shadowed(x + 5, yy, s, GREY4);
    bool so = W.team.style == p.style && W.team.bold == p.bold && W.team.hard == p.hard && W.team.trap == p.trap;
    push(I_PLAN, 0, x + 2, BY + BH - 16, 140, 15, so ? "That is what we do" : "Do as he says", so ? FAINT : GO), push(I_NAV, S_TEAM, x + 144, BY + BH - 16, 90, 15, "The team", PLAIN);
}
static void record_line(int x, int y, int i, const char *what, const struct best_game *b)
{
    char s[120];
    row_(x, y, BW, RH, i, false), put(x + 5, y, what, GREY4);
    if (!b->year) {
        put(x + 136, y, "-", GREY2);
        return;
    }
    ksnprintf(s, sizeof s, "%s %d-%d %s", cl(b->h), b->hg, b->ag, cl(b->a)), put(x + 136, y, s, WHITE);
    ksnprintf(s, sizeof s, "%s, %d", num(b->gate * 10), 1900 + b->year), put_right(x + BW - 5, y, s, GREY4);
}
static void draw_records(int x, int y)
{
    char s[140];
    panel_(x, y, BW, 12 + 5 * RH, "Your club's records");
    right(x + BW - 6, y + 2, "Crowd, season", GREY4);
    record_line(x, y + 12, 0, "Biggest win", &XT.win), record_line(x, y + 23, 1, "Heaviest defeat", &XT.loss), record_line(x, y + 34, 2, "Largest crowd", &XT.crowd);
    row_(x, y + 45, BW, RH, 3, false), row_(x, y + 56, BW, RH, 4, false);
    ksnprintf(s, sizeof s, "Longest without defeat: %d. Wins in a row: %d. Longest without a win: %d.", XT.run_best, XT.wins_best, XT.dry_worst), shadowed(x + 5, y + 47, s, WHITE);
    ksnprintf(s, sizeof s, "Derbies: won %d, drew %d, lost %d.", XT.derby[0], XT.derby[1], XT.derby[2]), shadowed(x + 5, y + 58, s, GREY4);
    if (XT.run > 2)
        ksnprintf(s, sizeof s, "Unbeaten in %d now", XT.run), right(x + BW - 6, y + 58, s, GREEN);
    y += 12 + 5 * RH + 3;
    for (int k = 0; k < 2; k++) {
        static struct line top[14];
        int px = x + k * 235, w = 233, n = x_top(top, MIN(14, (BY + BH - y - 12) / RH), k);
        panel_(px, y, w, BY + BH - y, k ? "Most goals for you" : "Most games for you"), right(px + w - 4, y + 2, k ? "Goals  Games" : "Games  Goals", GREY4);
        if (!n)
            put(px + 6, y + 18, k ? "Nobody has scored yet." : "Nobody has played yet.", GREY3);
        for (int i = 0; i < n; i++) {
            int yy = y + 12 + i * RH;
            row_(px, yy, w, RH, i, false), plate(2 * px + 2, 2 * yy + 1, 32, 19, 0x50505a, false), centre(px + 9, yy + 2, num(i + 1), WHITE), put_in(px + 21, yy, 138, top[i].name, top[i].here ? WHITE : GREY3);
            tile(px + w - 66, yy, 30, num(k ? top[i].goals : top[i].apps), 90), tile(px + w - 33, yy, 30, num(k ? top[i].apps : top[i].goals), 50);
        }
    }
}
static void draw_medals(int x, int y)
{
    char s[80];
    panel_(x, y, BW, BY + BH - y, "Medals");
    ksnprintf(s, sizeof s, "%d of %d", x_medal_count(), MEDALS), right(x + BW - 6, y + 2, s, GOLD);
    int down = (MEDALS + 1) / 2, step = (BY + BH - y - 13) / down;
    for (int i = 0; i < MEDALS; i++) {
        int px = x + i / down * 235, yy = y + 13 + i % down * step, xx = px + 4;
        bool got = XT.medal[i];
        box(px, yy, 233, step - 1, i % 2 ? NAVY2 : NAVY);
        fill(2 * xx + 2, 2 * yy, 6, 10, got ? RED2 : SLATE), fill(2 * xx + 14, 2 * yy, 6, 10, got ? BLUE : SLATE);     /* a ribbon, and the medal */
        disc(2 * xx + 11, 2 * yy + 19, 10, 0x05070c), disc(2 * xx + 11, 2 * yy + 19, 9, got ? 0xc89010 : 0x26344c), disc(2 * xx + 10, 2 * yy + 18, 6, got ? 0xffe63c : 0x30405c);
        shadowed(xx + 18, yy, x_medals[i].name, got ? GOLD : WHITE), text_in(xx + 18, yy + 8, 208, x_medals[i].for_, got ? SKY : GREY3);
        if (got)
            ksnprintf(s, sizeof s, "%d", 1900 + XT.medal[i]), right(px + 229, yy, s, GREY4);
    }
}
static void draw_challenge(int x, int y)
{
    char s[60];
    panel_(x, y, BW, BY + BH - y, XT.scen ? x_challenge[XT.scen - 1].name : "No challenge");
    if (!XT.scen) {
        wrapped_in(x + 10, y + 20, BW - 20, "This is an ordinary game: nobody has asked you for the impossible. For that, begin a new game and choose Challenges under the divisions.", 0xffffff, 3, 13);
        return;
    }
    const struct challenge *c = &x_challenge[XT.scen - 1];
    int yy = wrapped_in(x + 10, y + 20, BW - 20, c->story, 0xffffff, 3, 13) + 10;
    put(x + 10, yy, "What is wanted", GREY4), yy = wrapped_in(x + 120, yy, BW - 130, c->goal, 0xffe63c, 3, 13) + 6;
    put(x + 10, yy, "By", GREY4), ksnprintf(s, sizeof s, "the summer of %d", 1900 + XT.scen_year + c->years), put(x + 120, yy, s, WHITE), yy += 24;
    big(x + 10, yy, XT.scen_state == 1 ? "It is on" : XT.scen_state == 2 ? "DONE!" : "It was not to be", XT.scen_state == 1 ? SKY : XT.scen_state == 2 ? GOLD : RED, 2);
    if (XT.scen_state > 1)
        put(x + 10, yy + 26, "The game goes on as long as you like.", GREY4);
}
static void draw_office(void)
{
    tabs(BX, BY, 5, office_tabs, 78);
    if (W.me == FREE && see.tab < 2) {
        panel_(BX, BY + 15, BW, 34, "You have no club"), put(BX + 6, BY + 32, "And so no desk. The Manager page lists the clubs that need somebody.", WHITE);
        return;
    }
    static void (*const page[5])(int, int) = { draw_desk, draw_next, draw_records, draw_medals, draw_challenge };
    page[lim(see.tab, 0, 4)](BX, BY + 15);
}
/* the challenges, on the page where a game begins */
static void draw_begin_challenges(void)
{
    panel_(112, 56, 190, 246, "Which challenge?");
    for (int i = 0; i < CHALLENGES; i++) {
        int y = 70 + i * 24, c = x_club(x_challenge[i].club);
        push(I_SCEN, i + 1, 114, y, 186, 22, "", see.begin_scen == i + 1 ? LIT : PLAIN);
        little_shirt(121, y + 8, kit_of(c)), put_in(136, y + 5, 160, x_challenge[i].name, see.begin_scen == i + 1 ? GOLD : WHITE);
    }
    const struct challenge *c = &x_challenge[lim(see.begin_scen - 1, 0, CHALLENGES - 1)];
    char s[60];
    panel_(308, 56, SW_ - 314, 196, cl(x_club(c->club)));
    int y = wrapped_in(314, 72, 150, c->name, 0xffe63c, 3, 12);
    y = wrapped(314, y + 4, 150, c->story, WHITE), y = wrapped(314, y + 6, 150, c->goal, GOLD);
    ksnprintf(s, sizeof s, c->years == 1 ? "You have one season." : "You have %d seasons.", c->years), text(314, y + 4, s, GREY4);
}
