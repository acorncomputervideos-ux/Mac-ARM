#pragma once
/*
 * The running order (original code; docs/RADIO.md): what goes out next, and
 * the news, which is put together out of what this computer has been doing
 * (NFToday). Nothing of that leaves the computer.
 */
enum { TUNES = 9 };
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
};
struct reel { const uint8_t *data; int len; };
static struct reel reels[TUNES + STINGS];
static const uint8_t *voice_data;

enum { SAY, OVER, TUNE, UNTIL, BED, BEDOFF, STING, WAIT, PAGE };       /* OVER: say, and go on a moment before the end */
enum { PG_HELLO, PG_RECORD, PG_TALK, PG_ADVERT, PG_NEWS, PG_WEATHER, PG_LETTER, PG_FORECAST, PG_THOUGHT, PG_SERIAL };
static const char *const page_name[] = { "WELCOME", "NOW PLAYING", "ON AIR", "A WORD FROM OUR SPONSORS", "THE NEWS", "THE WEATHER", "YOUR LETTERS", "THE DESKTOP FORECAST", "THOUGHT FOR THE DAY", "THE CREAKING GATE" };
struct item { int16_t what; int32_t arg; };
static struct item list[64];
static int nlist, listed, waiting;              /* how many; where it is; milliseconds still to wait */
static bool begun;                              /* the one it is at */
/* what the front shows */
static struct { int page, clip, tune; uint32_t since; } now_on = { PG_HELLO, -1, -1, 0 };
static int next_tune = -1, asked = -1;
static uint8_t said[CLIPS];                     /* how often, so that nothing comes round too soon */
static int breaks, feature, bulletin;
static int last_hour = -1;

static void put(int what, int arg) { if (nlist < (int)ARRAY_SIZE(list)) list[nlist++] = (struct item){ (int16_t)what, arg }; }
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
static int pick_tune(int not)
{
    static uint8_t bag[TUNES];
    int n = 0, got = 0;
    for (int go = 0; go < 2 && !n; go++) {
        for (int i = 0; i < TUNES; i++)
            if (!bag[i] && i != not && cv_rand(++n) == 0)
                got = i;
        if (!n)
            memset(bag, 0, sizeof bag);
    }
    bag[got] = 1;
    return got;
}
static void put_tune(int t)                     /* before, it, and after */
{
    put(PAGE, PG_RECORD);
    put(OVER, tunes[t].before);
    put(TUNE, t);
    put(UNTIL, 2600);
    say_clip(tunes[t].after);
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
static void plan(void)                          /* some more of it */
{
    int minute, h = hour_now(&minute);
    nlist = listed = 0, begun = false;
    look_round();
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
static void show_step(void)
{
    for (int guard = 0; guard < 12; guard++) {
        if (listed >= nlist)
            plan();
        struct item *q = &list[listed];
        bool done = true, first = !begun;
        begun = true;
        switch (q->what) {
        case SAY: case OVER:
            if (first) {
                if (voice_data)
                    deck_load(&voice, voice_data + clips[q->arg].at, clips[q->arg].len, false, 4096);
                now_on.clip = q->arg, now_on.since = TickCount();
                app_dirty = true;
            }
            done = q->what == SAY ? !voice.on : deck_left_ms(&voice) < 900;
            break;
        case TUNE: case BED: case STING: {
            bool tune = q->what == TUNE;
            const struct reel *r = tune ? &reels[q->arg] : &reels[TUNES + q->arg];
            if (music[live].on)
                deck_fade(&music[live], 400);
            if (r->data)
                deck_load(other(), r->data, r->len, q->what == BED, tune ? 3800 : q->what == BED ? 2900 : 3700);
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
        case PAGE: now_on.page = q->arg, now_on.clip = now_on.tune = -1, app_dirty = true; break;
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
static void news_now(void) { cut(); breaks = MAX(breaks, 1); put_news(); next_tune = next_tune >= 0 ? next_tune : pick_tune(-1); put_tune(next_tune), next_tune = pick_tune(next_tune); }
static void skip(void)                          /* past this record, or this bit of talking */
{
    bool tune = now_on.tune >= 0 && music[live].on;
    if (tune) {
        cut();
        plan();
    } else {
        int t = next_tune >= 0 ? next_tune : pick_tune(-1);
        ask(t);
    }
}
