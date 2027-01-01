#pragma once
/*
 * The running order (original code; docs/RADIO.md): what goes out next, and
 * the news, which is put together out of what this computer has been doing
 * (NFToday). Nothing of that leaves the computer.
 */
enum { TUNES = 14, OURS = 9 };                  /* (the first nine are Ninefold Radio's) */
enum { S_newsbed, S_jolly, S_smooth, S_sailing, S_creak, S_ident1, S_ident2, S_newsting, STINGS };
static const struct { const char *name, *by; int before, after; uint32_t c0, c1; } tunes[TUNES] = {
    { "Kettle On", "The Hot Buttered Crumpets", C_in_kettle, C_out_kettle, 0xffc24a, 0xf07a3c },
    { "Last Bus to Cowdenbeath", "The Night Drivers", C_in_lastbus, C_out_lastbus, 0x2f6fb4, 0x142a5c },
    { "Mind the Cat", "The Edwin Trio", C_in_mindcat, C_out_mindcat, 0xf2e4c4, 0xd9a95c },
    { "Nine Coloured Tiles", "Platinum", C_in_tiles, C_out_tiles, 0xff4fa0, 0x5a2ad0 },
    { "Defragmentation", "The Hard Drives", C_in_seven, C_out_seven, 0xc8342c, 0x4a0e18 },
    { "A Slow Boat to the Bin", "Dame Cordelia Vane", C_in_slowboat, C_out_slowboat, 0x9fd8d0, 0x3c7f9c },
    { "Bleep", "Bleep", C_in_bleep, C_out_bleep, 0x8fe060, 0x1f9a6a },
    { "One Step Behind the Fridge", "The Skirtings", C_in_skirting, C_out_skirting, 0xffffff, 0xc4c4cc },
    { "Closing Time at the Finder", "The Lamplighters", C_in_closing, C_out_closing, 0x3a2f74, 0x120c34 },
    { "Ten Past Three", "The Lamplighters", -1, -1, 0x24406c, 0x0c1428 },
    { "Blue Screen", "Lefty Cursor", -1, -1, 0x3a78ff, 0x0a1e9c },
    { "Force Nine", "The Bilge", -1, -1, 0x4a7a86, 0x12262e },
    { "Anchors and Amplifiers", "Salt and Battery", -1, -1, 0xffd23c, 0xe0502a },
    { "Where Is My Dinner", "Edwin", -1, -1, 0xff9ac0, 0xe0508c },
};
struct reel { const uint8_t *data; int len; };
static struct reel reels[TUNES + STINGS];
static const uint8_t *voice_data;

enum { SAY, OVER, TUNE, UNTIL, BED, BEDOFF, STING, WAIT, PAGE, WORDS };        /* OVER: say, and go on a moment before the end; WORDS: say, with something else to read */
enum { PG_HELLO, PG_RECORD, PG_TALK, PG_ADVERT, PG_NEWS, PG_WEATHER, PG_LETTER, PG_FORECAST, PG_THOUGHT, PG_SERIAL, PG_NIGHT, PG_SEA, PG_MIND, PG_CAT, PG_ATE, PG_CODE };
static const char *const page_name[] = { "WELCOME", "NOW PLAYING", "ON AIR", "A WORD FROM OUR SPONSORS", "THE NEWS", "THE WEATHER", "YOUR LETTERS", "THE DESKTOP FORECAST", "THOUGHT FOR THE DAY", "THE CREAKING GATE", "THE SMALL HOURS", "ALL HANDS ON DECK", "THINKING", "EDWIN SAYS", "EDWIN IS EATING", "........" };

/* ---- the stations: where each is on the dial (hundredths of a megahertz), and what it has ---- */
enum { ST_NIGHT, ST_SEA, ST_US, ST_MIND, ST_CAT, ST_CODE, STATIONS, SEEN = ST_CODE };   /* (the last isn't in the book) */
static const struct station {
    int freq;
    const char *name, *tag;
    uint32_t tint;
    int page, hello0, hello1, link0, link1, n;
    struct { int tune, before; } rec[5];
} stations[STATIONS] = {
    { 9030, "The Small Hours", "jazz, rain, and nobody else awake", 0x7ab0ff, PG_NIGHT, C_sh_hello1, C_sh_hello3, C_sh_link1, C_sh_link5, 4,
      { { 9, C_sh_in_three }, { 10, C_sh_in_blue }, { 2, C_sh_in_cat }, { 8, C_sh_in_closing } } },
    { 9470, "Radio Barnacle", "loud music, from a small boat", 0x5adcb4, PG_SEA, C_rb_hello1, C_rb_hello3, C_rb_link1, C_rb_ship, 4,
      { { 11, C_rb_in_force }, { 12, C_rb_in_anchor }, { 4, C_rb_in_seven }, { 7, C_rb_in_skirting } } },
    { 9990, "Ninefold Radio", "records, adverts, and your own news", 0xffc46a, PG_HELLO, C_hello1, C_hello3, C_link1, C_link9, 0, { { 0, 0 } } },
    { 10350, "Gravity", "there will be no music", 0xd8cfc0, PG_MIND, C_gr_hello1, C_gr_hello2, C_gr_talk1, C_gr_talk7, 0, { { 0, 0 } } },
    { 10610, "Edwin FM", "mostly about dinner", 0xff9ac0, PG_CAT, C_ed_ros1, C_ed_ros2, 0, 0, 1, { { 13, C_ed_in_dinner } } },
    { 10770, "........", "........", 0x8affa0, PG_CODE, C_numbers1, C_numbers2, 0, 0, 0, { { 0, 0 } } },
};
static int st = ST_US;                          /* the one that is playing, whether or not it is being received */
struct item { int16_t what; int32_t arg; const char *words; };
static struct item list[80];
static int nlist, listed, waiting;              /* how many; where it is; milliseconds still to wait */
static bool begun;                              /* the one it is at */
/* what the front shows */
static struct { int page, clip, tune; const char *words; uint32_t since; } now_on = { PG_HELLO, -1, -1, NULL, 0 };
static int next_tune = -1, asked = -1;
static uint8_t said[CLIPS];                     /* how often, so that nothing comes round too soon */
static int breaks, feature, bulletin, sought;       /* (sought: where in the record to begin, this once) */
static int last_hour = -1;

static void put(int what, int arg) { if (nlist < (int)ARRAY_SIZE(list)) list[nlist++] = (struct item){ (int16_t)what, arg, NULL }; }
static int hour_now(int *minute)
{
    uint32_t s = NFClockNow();
    if (minute)
        *minute = (int)(s / 60 % 60);
    return (int)(s / 3600 % 24);
}
static int least(int from, int to)              /* one of these clips that hasn't been heard for the longest */
{
    int low = 255, n = 0, got = from;
    for (int i = from; i <= to; i++)
        if (said[i] < low)
            low = said[i], n = 0;
    for (int i = from; i <= to; i++)
        if (said[i] == low && cv_rand(++n) == 0)
            got = i;
    return got;
}
static void say_clip(int c) { put(SAY, c); said[c] = (uint8_t)MIN(said[c] + 1, 250); }
static int record(int i) { return st == ST_US ? i : stations[st].rec[i].tune; }         /* the i'th of this station's */
static int records_(void) { return st == ST_US ? OURS : stations[st].n; }
static int pick_tune(int not)
{
    static uint16_t bag[STATIONS];
    int n = 0, got = 0, most = records_();
    if (!most)
        return -1;
    for (int go = 0; go < 2 && !n; go++) {
        for (int i = 0; i < most; i++)
            if (!(bag[st] >> i & 1) && (record(i) != not || most == 1) && cv_rand(++n) == 0)
                got = i;
        if (!n)
            bag[st] = 0;
    }
    bag[st] |= (uint16_t)(1 << got);
    return record(got);
}
static void put_tune(int t)                     /* before, it, and after */
{
    int before = tunes[t].before, after = tunes[t].after;
    for (int i = 0; i < stations[st].n; i++)
        if (stations[st].rec[i].tune == t)
            before = stations[st].rec[i].before, after = -1;
    put(PAGE, PG_RECORD);
    put(OVER, before), said[before]++;
    put(TUNE, t);
    put(UNTIL, 2600);
    if (after >= 0)
        say_clip(after);
}

/* ---- the news ---- */
static char today[420];                         /* the facts, for the strip along the bottom */
static NFTodayInfo facts;
static void add_fact(const char *s)
{
    size_t n = strlen(today);
    ksnprintf(today + n, sizeof today - n, "%s%s", n ? "   \xa5   " : "", s);
}
static const char *const skies[] = { "clear", "cloudy", "foggy", "raining", "snowing", "thunder" };
static void look_round(void)
{
    char t[120], name[32];
    int16_t times;
    NFToday(&facts, sizeof facts);
    today[0] = 0;
    int m = facts.up / 60;
    if (m < 2)
        ksnprintf(t, sizeof t, "Only just switched on");
    else if (m < 60)
        ksnprintf(t, sizeof t, "On for %d minutes", m);
    else
        ksnprintf(t, sizeof t, "On for %d h %d min", m / 60, m % 60);
    add_fact(t);
    ksnprintf(t, sizeof t, facts.opened == 1 ? "1 program opened today" : "%d programs opened today", facts.opened);
    add_fact(t);
    for (int i = 0, n = 0; i < 24 && n < 2 && NFTodayOpened((int16_t)i, name, &times); i++)
        if (strcmp(name, "Ninefold Radio")) {
            ksnprintf(t, sizeof t, times > 1 ? "%s, %d times" : "%s", name, times);
            add_fact(t), n++;
        }
    if (facts.quitBadly)
        ksnprintf(t, sizeof t, "%s unexpectedly quit", facts.badly), add_fact(t);
    ksnprintf(t, sizeof t, facts.bin == 0 ? "The Bin is empty" : facts.bin == 1 ? "1 thing in the Bin" : "%d things in the Bin", facts.bin);
    add_fact(t);
    add_fact(facts.cat == kCatAway ? "No cat on the desktop" : facts.cat == kCatAsleep ? "Edwin is asleep" : facts.cat == kCatOffended ? "Edwin is not speaking to anybody" : "Edwin is up and about");
    if (facts.fish)
        ksnprintf(t, sizeof t, facts.fish == 1 ? "He has had 1 fish" : "He has had %d fish", facts.fish), add_fact(t);
    if (facts.weather >= 0) {
        int a = facts.tenths < 0 ? -facts.tenths : facts.tenths;
        ksnprintf(t, sizeof t, "%s: %s, %s%d\xa1""C", facts.town, skies[facts.weather], facts.tenths < -4 ? "-" : "", (a + 5) / 10);
        add_fact(t);
    }
    if (facts.totalMB) {
        if (facts.freeMB < 1024)
            ksnprintf(t, sizeof t, "%d MB free", facts.freeMB);
        else
            ksnprintf(t, sizeof t, "%d.%d GB free", facts.freeMB / 1024, facts.freeMB % 1024 * 10 / 1024);
        add_fact(t);
    }
    add_fact(facts.online ? "Online" : "Not online");
}
static const struct { const char *name; int clip; } stories[] = {
    { "Dunfermline Manager", C_app_Dunfermline_Manager }, { "VECTOR", C_app_Vector }, { "Death Keeps Time", C_app_murder }, { "Death Takes the Sleeper", C_app_murder },
    { "Ninefold Navigator", C_app_Web_Browser }, { "Web Browser", C_app_Web_Browser }, { "Jukebox", C_app_Jukebox }, { "Foolscap", C_app_words }, { "Notes", C_app_words }, { "Note Pad", C_app_words }, { "Stickies", C_app_words },
    { "Paintbox", C_app_Paintbox }, { "Sketch", C_app_Paintbox }, { "Patience", C_app_Patience }, { "Chess", C_app_Chess }, { "Square Go", C_app_fight }, { "New Balls Please", C_app_Tennis },
    { "Slime and Punishment", C_app_snails }, { "Quiz Night", C_app_Quiz_Night }, { "Corner Shop", C_app_Corner_Shop }, { "Ledger", C_app_money }, { "Letterbox", C_app_Letterbox },
    { "Nimby", C_app_NIMBY }, { "Earshot", C_app_Earshot },
};
static void put_news(void)
{
    struct { int clip, worth; } s[24];
    int n = 0, minute, hour = hour_now(&minute), apps = 0;
#define STORY(c, w) (s[n].clip = (c), s[n++].worth = (w) * 10 - said[c] * 35 + cv_rand(12))
    look_round();
    if (facts.quitBadly)
        STORY(C_crash, 12);
    if (facts.totalMB && facts.freeMB < facts.totalMB / 20)
        STORY(C_disk_full, 9);
    char name[32];
    int16_t times;
    for (int i = 0; i < 24 && apps < 3 && NFTodayOpened((int16_t)i, name, &times); i++)
        for (size_t k = 0; k < ARRAY_SIZE(stories); k++) {
            bool had = false;
            for (int q = 0; q < n; q++)
                had |= s[q].clip == stories[k].clip;
            if (!strcmp(stories[k].name, name) && !had) {
                STORY(stories[k].clip, 11 - apps);
                apps++;
            }
        }
    STORY(facts.opened <= 1 ? C_none : facts.opened > 9 ? C_many : C_some, apps ? 3 : 7);
    STORY(facts.up < 20 * 60 ? C_up_new : facts.up > 86400 ? C_up_day : C_up_hours, facts.up < 20 * 60 ? 8 : facts.up > 3 * 3600 ? 6 : 0);
    STORY(!facts.bin ? C_bin_empty : facts.bin < 8 ? C_bin_few : C_bin_many, 7);
    STORY(facts.cat == kCatAway ? C_nocat : facts.cat == kCatOffended ? C_cross : facts.cat == kCatAsleep ? C_nap : facts.fish ? C_fish : C_nofish, facts.cat == kCatOffended ? 12 : 8);
    STORY(facts.online ? C_online : C_offline, facts.online ? 3 : 5);
    STORY(facts.backup ? C_backup : C_nobackup, 4);
    if (hour < 5)
        STORY(C_late, 6);
    put(BEDOFF, 300), put(PAGE, PG_NEWS);
    put(STING, S_newsting), put(UNTIL, 2300);
    put(BED, S_newsbed);
    say_clip(least(C_news1, C_news3));
    for (int go = 0; go < 4 && n; go++) {
        int b = 0;
        for (int i = 1; i < n; i++)
            if (s[i].worth > s[b].worth)
                b = i;
        put(WAIT, 500);
        say_clip(s[b].clip);
        s[b] = s[--n];
    }
#undef STORY
    put(WAIT, 500), say_clip(least(C_final1, C_final5));
    put(WAIT, 500), put(PAGE, PG_WEATHER);
    static const int wx[] = { C_wx_sun, C_wx_cloud, C_wx_fog, C_wx_rain, C_wx_snow, C_wx_storm };
    say_clip(facts.weather < 0 ? C_wx_none : wx[facts.weather]);
    put(WAIT, 300), say_clip(least(C_newsend1, C_newsend2));
    put(BEDOFF, 1800), put(WAIT, 900);
    bulletin++;
}
static void put_advert(void)
{
    int c = least(C_ad_windows, C_ad_hat);
    put(PAGE, PG_ADVERT);
    put(BED, c >= C_ad_undo ? S_smooth : S_jolly);
    put(WAIT, 900), say_clip(c), put(WAIT, 700), put(BEDOFF, 900), put(WAIT, 500);
}
static void put_feature(void)
{
    static int chapter, thought;
    switch (feature++ % 4) {
    case 0:
        put(PAGE, PG_LETTER), say_clip(least(C_letter1, C_letter4));
        break;
    case 1:
        put(PAGE, PG_FORECAST), put(BED, S_sailing), put(WAIT, 2500), say_clip(least(C_forecast1, C_forecast2)), put(WAIT, 1500), put(BEDOFF, 2500), put(WAIT, 1500);
        break;
    case 2:
        put(PAGE, PG_THOUGHT), say_clip(C_think), put(WAIT, 500), say_clip(C_meow1 + thought % 3), put(WAIT, 500), say_clip(C_thinkend1 + thought % 3);
        thought++;
        break;
    default:
        put(PAGE, PG_SERIAL), put(BED, S_creak), put(WAIT, 3000), say_clip(C_gate1 + chapter % 3), put(WAIT, 1500), put(BEDOFF, 2000), put(WAIT, 900), put(PAGE, PG_TALK), say_clip(C_gateend);
        chapter++;
    }
}
static void put_hello(void)
{
    int h = hour_now(NULL);
    put(PAGE, PG_HELLO);
    put(STING, S_ident1), put(UNTIL, 2500);
    say_clip(least(C_hello1, C_hello3));
    put(WAIT, 300);
    say_clip(h < 5 ? C_night : h < 12 ? C_morning : h < 18 ? C_afternoon : C_evening);
    put(WAIT, 200);
}
/* ---- what the others do ---- */
/* Edwin FM: which noise it was, and what he meant. Nobody else on the air gets so much said in so little time. */
static const struct { int mew; const char *words; } demands[] = {
    { 1, "Fish." }, { 2, "Is that a tin I can hear?" }, { 4, "I have never been fed. Not once. Not in my whole life." }, { 1, "The bowl. I can see the bottom of it." },
    { 3, "You're up! Good. Fish." }, { 5, "Now. Now. Now." }, { 6, "This bowl has been looked at by somebody else. I want another one." }, { 7, "Cheese and onion. Don't pretend you haven't got any." },
    { 2, "I'll sit on the keyboard. You know I will." }, { 4, "The tin is in the cupboard. The cupboard is behind you. I don't see the problem." }, { 1, "That was first breakfast. This is a different matter." },
    { 8, "Yes, I love you too. Chicken." }, { 6, "I asked nicely. That was me asking nicely." }, { 7, "It's three in the morning. You weren't busy." }, { 3, "Here is the weather: hungry, with outbreaks of starving." },
    { 5, "Traffic: there is nothing between you and the fridge." }, { 2, "And now a request, from me, to me. It's fish." }, { 4, "Somebody has moved my bowl. Two inches. I have phoned the police." }, { 1, "The news: no fish. That was the news." },
    { 8, "I've brought you a present. It's behind the sofa. Fish, please." },
};
static uint16_t dreamt[ARRAY_SIZE(demands)];
static const char *const foods[] = { "Fish", "Chicken", "Cheese and Onion", "Milk", "Your Tea" };
static const char *const thanks[] = { "Fish! At last. I take back what I said about you. Most of it.", "Chicken. You do love me.", "Cheese and onion! Crunch, crunch. Don't tell the vet.", "Milk. In a saucer, like in the pictures. Very good.", "This was yours? It was very nice. What are you having?" };
static uint8_t eaten[ARRAY_SIZE(foods)];        /* how long until there is some more of it, in goes of plan_others */
static void put_words(int clip, const char *words) { put(WORDS, clip); if (nlist) list[nlist - 1].words = words; }
static void feed(int f) { put(PAGE, PG_ATE), put_words(C_munch, thanks[f]), put(WAIT, 1600), eaten[f] = 6; }
static void plan_others(void)
{
    const struct station *s = &stations[st];
    bool first = !breaks;
    breaks++;
    put(PAGE, s->page);
    switch (st) {
    case ST_NIGHT:
        put(BED, S_smooth), put(WAIT, 1500);
        say_clip(first || breaks % 4 == 0 ? least(s->hello0, s->hello1) : least(s->link0, s->link1));
        put(WAIT, 700), put(BEDOFF, 1500), put(WAIT, 500);
        break;
    case ST_SEA:
        say_clip(first || breaks % 4 == 0 ? least(s->hello0, s->hello1) : least(s->link0, s->link1));
        break;
    case ST_MIND:
        if (first || breaks % 5 == 0)
            say_clip(least(s->hello0, s->hello1)), put(WAIT, 1900);
        say_clip(least(s->link0, s->link1)), put(WAIT, 2300);
        if (breaks % 4 == 3)
            say_clip(least(C_gr_end1, C_gr_end2)), put(WAIT, 2300);
        return;
    case ST_CODE:
        say_clip(least(s->hello0, s->hello1)), put(WAIT, 2400);
        return;
    default:
        if (first || breaks % 8 == 0)
            say_clip(least(s->hello0, s->hello1)), put(WAIT, 600);
        for (int go = 0; go < 4; go++) {
            int b = 0, n = 0;
            for (int i = 0; i < (int)ARRAY_SIZE(demands); i++)
                if (dreamt[i] < dreamt[b])
                    b = i, n = 1;
                else if (dreamt[i] == dreamt[b] && cv_rand(++n) == 0)
                    b = i;
            dreamt[b]++;
            put_words(C_mew1 + demands[b].mew - 1, demands[b].words), put(WAIT, 2300 + cv_rand(500));
        }
        if (breaks % 3 == 0)
            put(PAGE, PG_ADVERT), put(BED, S_jolly), put(WAIT, 900), say_clip(C_ed_ad), put(WAIT, 700), put(BEDOFF, 900), put(WAIT, 500);
        if (asked < 0 && breaks % 3 != 1)
            return;
    }
    int t = asked >= 0 ? asked : next_tune >= 0 ? next_tune : pick_tune(-1);
    asked = -1;
    next_tune = pick_tune(t);
    put_tune(t);
}
static void plan(void)                          /* some more of it */
{
    int minute, h = hour_now(&minute);
    nlist = listed = 0, begun = false;
    look_round();
    if (st != ST_US) {
        plan_others();
        return;
    }
    if (!breaks++) {
        put_hello();
    } else {
        if (asked < 0)
            switch ((breaks - 2) % 4) {
            case 0: put_news(); break;
            case 1: put(PAGE, PG_TALK), say_clip(least(C_link1, C_link9)), put_advert(); break;
            case 2: put_feature(); break;
            default: put(STING, S_ident2), put(UNTIL, 2200), put(PAGE, PG_TALK), say_clip(least(C_link1, C_link9)), put_advert();
            }
        if (minute < 15 && h != last_hour && facts.online)      /* (else the clock may only be guessing) */
            last_hour = h, put(PAGE, PG_TALK), say_clip(C_gone1 + (h + 11) % 12);
    }
    int t = asked >= 0 ? asked : next_tune >= 0 ? next_tune : pick_tune(-1);
    asked = -1;
    next_tune = pick_tune(t);
    put_tune(t);
}
static struct deck *other(void) { live ^= 1; return &music[live]; }
static void deck_seek(struct deck *d, int part)  /* to so many of its 4096ths: near enough, for a radio */
{
    d->at += (int)((int64_t)(d->len - d->at) * part / 4096), d->n = d->k = d->skip = 0;
    if (d->total != 0x7fffffff)
        d->left = (int)((int64_t)d->total * (4096 - part) / 4096);
}
static void show_step(void)
{
    for (int guard = 0; guard < 12; guard++) {
        if (listed >= nlist)
            plan();
        struct item *q = &list[listed];
        bool done = true, first = !begun;
        begun = true;
        switch (q->what) {
        case SAY: case OVER: case WORDS:
            if (first) {
                if (voice_data)
                    deck_load(&voice, voice_data + clips[q->arg].at, clips[q->arg].len, false, 4096);
                now_on.clip = q->arg, now_on.words = q->words, now_on.since = TickCount();
                app_dirty = true;
            }
            done = q->what != OVER ? !voice.on : deck_left_ms(&voice) < 900;
            break;
        case TUNE: case BED: case STING: {
            bool tune = q->what == TUNE;
            const struct reel *r = tune ? &reels[q->arg] : &reels[TUNES + q->arg];
            if (music[live].on)
                deck_fade(&music[live], 400);
            if (r->data)
                deck_load(other(), r->data, r->len, q->what == BED, tune ? 3800 : q->what == BED ? 2900 : 3700);
            if (tune && q->words && music[live].on)             /* we came in half way through */
                deck_seek(&music[live], sought);
            now_on.tune = tune ? q->arg : -1, now_on.since = TickCount();
            app_dirty = true;
            break; }
        case UNTIL: done = deck_left_ms(&music[live]) <= q->arg; break;
        case BEDOFF: if (music[live].on) deck_fade(&music[live], q->arg); break;
        case WAIT:
            if (first)
                waiting = q->arg;
            waiting -= 26;
            done = waiting <= 0;
            break;
        case PAGE: now_on.page = q->arg, now_on.clip = now_on.tune = -1, now_on.words = NULL, app_dirty = true; break;
        }
        if (!done)
            return;
        listed++, begun = false;
    }
}
static void cut(void)                           /* everything stops, kindly */
{
    for (int i = 0; i < MUSIC; i++)
        if (music[i].on)
            deck_fade(&music[i], 500);
    if (voice.on)
        deck_fade(&voice, 120);
    nlist = listed = 0, begun = false;
}
static void ask(int t)                          /* "Coming right up" */
{
    cut(), asked = t, breaks = MAX(breaks, 1);
    plan();
}
static void tuned_to(int);
static void news_now(void)                      /* (Ninefold Radio is the only one with any) */
{
    if (st != ST_US)
        tuned_to(ST_US);
    cut(), breaks = MAX(breaks, 1), put_news();
    next_tune = next_tune >= 0 ? next_tune : pick_tune(-1);
    put_tune(next_tune), next_tune = pick_tune(next_tune);
}
static void skip(void)                          /* past this record, or this bit of talking */
{
    bool tune = now_on.tune >= 0 && music[live].on;
    int t = tune || !records_() || (st == ST_CAT && cv_rand(3)) ? -1 : next_tune >= 0 ? next_tune : pick_tune(-1);
    if (t < 0) {
        cut();
        plan();
    } else {
        ask(t);
    }
}
static void give(int f)                         /* something to eat, for Edwin */
{
    cut();
    feed(f);
}

/* ---- the dial ---- */
enum { LOW = 8800, HIGH = 10800, CLEAR = 14, LOST = 62 };       /* (how far off is still as clear as can be, and how far is only hiss) */
static int dial = 9990, dial_to = 9990;         /* where the needle is, and where it is going */
static struct { int breaks, next, tune, left, total; uint32_t when; bool been; } book[STATIONS];        /* how each was when we left it */
static int heard(int s) { int d = ABS(dial - stations[s].freq); return d <= CLEAR ? 4096 : d >= LOST ? 0 : 4096 * (LOST - d) / (LOST - CLEAR); }
static int nearest(void)
{
    int b = 0;
    for (int i = 1; i < STATIONS; i++)
        if (ABS(dial - stations[i].freq) < ABS(dial - stations[b].freq))
            b = i;
    return b;
}
static void tuned_to(int s)                     /* they have all been going on without us */
{
    int secs;
    book[st].breaks = breaks, book[st].next = next_tune, book[st].when = TickCount(), book[st].been = true;
    book[st].tune = now_on.tune >= 0 && music[live].on && music[live].total != 0x7fffffff && !music[live].round ? now_on.tune : -1;
    book[st].left = music[live].left / 44100, book[st].total = music[live].total / 44100;
    for (int i = 0; i < MUSIC; i++)
        music[i].on = false;
    voice.on = false, nlist = listed = 0, begun = false, ring_in = ring_out, duck = 4096, asked = -1;
    st = s, breaks = book[s].breaks, next_tune = book[s].next, now_on.page = stations[s].page, now_on.clip = now_on.tune = -1, now_on.words = NULL;
    secs = book[s].been ? (int)((TickCount() - book[s].when) / 60) : 0;
    int t = -1, at = 0;
    if (!book[s].been) {
        next_tune = -1;
        if (records_() && s != ST_CAT && s != ST_US)            /* in the middle of something, the first time */
            t = pick_tune(-1), at = 600 + cv_rand(1800), breaks = 1;
    } else if (book[s].tune >= 0 && secs < book[s].left - 6 && book[s].total > 0)
        t = book[s].tune, at = (book[s].total - book[s].left + secs) * 4096 / book[s].total;
    if (t >= 0) {
        put(PAGE, PG_RECORD), put(TUNE, t), list[nlist - 1].words = "", put(UNTIL, 2600);
        sought = at;
        if (next_tune < 0)
            next_tune = pick_tune(t);
    }
    app_dirty = true;
}
/* What comes out: the station as well as it is heard, the hiss, and the whistle that goes up as the needle goes by */
static void received(int16_t *o, int n)         /* (already the other way round, for the Sound Manager) */
{
    static uint32_t noise = 0x2545f491;
    static int low[2], gain = 4096, whistle;
    static uint32_t phase;
    int near_ = nearest(), off = ABS(dial - stations[near_].freq), sweeping = dial != dial_to;
    int want = sweeping && near_ != st ? 0 : heard(st), sing = MAX(0, 260 - 10 * ABS(off - 40)), pitch = MAX(off - 6, 0) * 7 + 20;
    for (int i = 0; i < n; i++) {
        if (!(i & 3))
            gain += want > gain ? MIN(3, want - gain) : -MIN(6, gain - want), whistle += sing > whistle ? 1 : sing < whistle ? -1 : 0;
        int fuzz = 4096 - gain, w = 0;
        if (fuzz > 8 || whistle) {
            phase += (uint32_t)pitch, w = cv_sin((int)(phase >> 4 & 255)) * MAX(whistle, 0) / 4096 * 9;
        }
        for (int c = 0; c < 2; c++) {
            int v = (int16_t)__builtin_bswap16((uint16_t)o[i * 2 + c]) * gain / 4096;
            if (fuzz > 8) {
                noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5;
                int h = (int)(noise & 0x3fff) - 0x2000;
                if (!(noise >> 17))             /* a crackle, now and then */
                    h *= 5;
                low[c] += (h - low[c]) * 5 / 16;
                v += low[c] * fuzz / 5200;
            }
            v += w;
            o[i * 2 + c] = (int16_t)__builtin_bswap16((uint16_t)MAX(-32768, MIN(32767, v)));
        }
    }
}
static void dial_goes(int ticks)                /* the needle, on its way; and who is there when it stops */
{
    if (dial != dial_to) {
        int far = ABS(dial_to - dial), step = MAX(1, MIN(far / 9 + 1, 26)) * ticks;
        dial += dial_to > dial ? MIN(step, far) : -MIN(step, far), app_dirty = true;
    }
    int s = nearest();
    if (dial == dial_to && s != st && heard(s))
        tuned_to(s);
}
