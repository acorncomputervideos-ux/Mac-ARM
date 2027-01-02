#pragma once
/*
 * More for Dunfermline Manager (3; docs/DUNFERMLINE.md): those who have
 * played for the user, and two things a match must know: which clubs
 * cannot stand each other, and what the weather is doing.
 */
static void x_fresh(void)                /* nothing has happened yet */
{
    memset(&XT, 0, sizeof XT);
    memcpy(XT.magic, "DfX1", 4);
    for (int i = 0; i < WORDS; i++)
        XT.word[i].man = MEN;
    XT.needle_club = XT.press_club = XT.scen_club = FREE, XT.was_div = FREE;
}

/* ---- in a file ---- */
static uint32_t x_sum(void)
{
    const uint8_t *b = (const uint8_t *)&XT;
    uint32_t s = 2166136261u;
    for (size_t i = 0; i < __builtin_offsetof(struct more, sum); i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static void x_seal(void) { XT.sum = x_sum(), XD.sum = d_sum(); }
static bool x_sound(void)               /* what was read is whole, and points nowhere it should not */
{
    if (memcmp(XT.magic, "DfX1", 4) || XT.sum != x_sum() || XT.nown > OWNS || XT.scen > CHALLENGES || XT.scen_state > 3 || (XT.scen_club != FREE && XT.scen_club >= BRITISH))
        return false;
    int pool = (int)(fd_len - (fd_pool - (const char *)fd));
    for (int i = 0; i < XT.nown; i++)
        if (XT.own[i].first >= pool || XT.own[i].last >= pool)
            return false;
    for (int i = 0; i < WORDS; i++)
        if (XT.word[i].man > MEN)
            return false;
    const struct best_game *b[3] = { &XT.win, &XT.loss, &XT.crowd };
    for (int i = 0; i < 3; i++)
        if (b[i]->h >= CLUBS || b[i]->a >= CLUBS || b[i]->comp >= COMPS)
            return false;
    return XT.needle_club == FREE || XT.needle_club < CLUBS;
}
static bool x_read(int got)             /* W has been read and is sound; got: bytes in all. A file from before has no more */
{
    if (got == (int)sizeof W) {
        x_fresh(), d_fresh();
        return true;
    }
    if (got == (int)__builtin_offsetof(__typeof__(all_), d)) {
        d_fresh();
        return x_sound();
    }
    return got == (int)sizeof all_ && x_sound() && d_sound();
}

/* ---- those who have played for the user ---- */
static void x_left(int i)               /* he goes, or his place in the world is wanted for another: write him down */
{
    int n = XT.apps[i];
    if (!n)
        return;
    const struct man *m = &W.man[i];
    struct own o = { m->first, m->last, m->born, (uint16_t)n, XT.goals[i], W.year, W.year };
    XT.apps[i] = XT.goals[i] = 0;
    if (!m->last)
        return;
    int at = -1, least = -1;
    for (int k = 0; k < XT.nown; k++) {
        const struct own *q = &XT.own[k];
        if (q->first == o.first && q->last == o.last && q->born == o.born)
            at = k;
        if (least < 0 || q->apps + q->goals * 2 < XT.own[least].apps + XT.own[least].goals * 2)
            least = k;
    }
    if (at >= 0)
        XT.own[at].apps = (uint16_t)(XT.own[at].apps + n), XT.own[at].goals = (uint16_t)(XT.own[at].goals + o.goals), XT.own[at].to = W.year;
    else if (XT.nown < OWNS)
        XT.own[XT.nown++] = o;
    else if (o.apps + o.goals * 2 > XT.own[least].apps + XT.own[least].goals * 2)
        XT.own[least] = o;
}
struct line { char name[32]; int apps, goals; bool here; };
static int x_top(struct line *t, int most, bool goals)         /* the most of either, best first */
{
    int n = 0;
    for (int i = 0; i < MEN + XT.nown; i++) {
        const struct own *q = i >= MEN ? &XT.own[i - MEN] : 0;
        const struct man *m = q ? 0 : &W.man[i];
        int apps = q ? q->apps : XT.apps[i], g = q ? q->goals : XT.goals[i];
        if (!q && (!apps || !m->last))
            continue;
        if (!q)                         /* he has been here before */
            for (int k = 0; k < XT.nown; k++)
                if (XT.own[k].first == m->first && XT.own[k].last == m->last && XT.own[k].born == m->born)
                    apps += XT.own[k].apps, g += XT.own[k].goals;
        if (q) {
            bool again = false;
            for (int k = 0; k < SQUAD && W.me != FREE && !again; k++) {
                int s = k < f_nsquad[W.me] ? f_squad[W.me][k] : MEN;
                again = s < MEN && XT.apps[s] && W.man[s].first == q->first && W.man[s].last == q->last && W.man[s].born == q->born;
            }
            if (again)
                continue;
        }
        int v = goals ? g : apps, at = n;
        if (!v)
            continue;
        while (at && (goals ? t[at - 1].goals : t[at - 1].apps) < v)
            at--;
        if (at >= most)
            continue;
        n = MIN(n + 1, most);
        for (int k = n - 1; k > at; k--)
            t[k] = t[k - 1];
        uint16_t first = q ? q->first : m->first, last = q ? q->last : m->last;
        ksnprintf(t[at].name, sizeof t[at].name, "%s%s%s", fd_pool + first, fd_pool[first] ? " " : "", fd_pool + last);
        t[at].apps = apps, t[at].goals = g, t[at].here = !q && W.me != FREE && (m->club == W.me || m->lender == W.me);
    }
    return n;
}

/* ---- those who cannot stand each other ---- */
static const char *const x_pairs[][2] = {
    { "Dunfermline", "Raith Rovers" }, { "Dunfermline", "Cowdenbeath" }, { "Dunfermline", "Falkirk" }, { "Dunfermline", "East Fife" }, { "Raith Rovers", "Cowdenbeath" }, { "Raith Rovers", "East Fife" }, { "Rangers", "Celtic" },
    { "Hearts", "Hibs" }, { "Dundee United", "Dundee" }, { "Aberdeen", "Rangers" }, { "Kilmarnock", "Ayr" }, { "Motherwell", "Airdrie" }, { "Motherwell", "Hamilton" }, { "Falkirk", "Stirling" }, { "Falkirk", "Stenhousemuir" }, { "St Mirren", "Morton" },
    { "Partick", "Clyde" }, { "Clydebank", "Dumbarton" }, { "St Johnstone", "Dundee" }, { "Brechin", "Montrose" }, { "Forfar", "Arbroath" }, { "Montrose", "Arbroath" }, { "Forfar", "Brechin" }, { "Queen of South", "Stranraer" },
    { "Inverness CT", "Ross County" }, { "East Stirling", "Stenhousemuir" }, { "East Stirling", "Falkirk" }, { "Hamilton", "Airdrie" }, { "Airdrie", "Albion Rovers" }, { "Alloa", "Stirling" }, { "Queen's Park", "Clyde" },
    { "Man United", "Liverpool" }, { "Man United", "Man City" }, { "Man United", "Leeds" }, { "Liverpool", "Everton" }, { "Arsenal", "Tottenham" }, { "Newcastle", "Sunderland" }, { "Newcastle", "Middlesbrough" }, { "Sunderland", "Middlesbrough" },
    { "Aston Villa", "Birmingham" }, { "Wolves", "West Brom" }, { "Birmingham", "Wolves" }, { "Sheffield Wed", "Sheffield Utd" }, { "Nottm Forest", "Derby" }, { "Nottm Forest", "Notts County" }, { "Leicester", "Derby" }, { "Blackburn", "Burnley" },
    { "Southampton", "Portsmouth" }, { "Norwich", "Ipswich" }, { "West Ham", "Millwall" }, { "Chelsea", "Tottenham" }, { "Crystal Palace", "Brighton" }, { "Crystal Palace", "Charlton" }, { "Stoke", "Port Vale" }, { "Bolton", "Bury" }, { "Bolton", "Wigan" },
    { "Oldham", "Rochdale" }, { "Man City", "Oldham" }, { "Oxford United", "Swindon" }, { "Reading", "Swindon" }, { "Reading", "Oxford United" }, { "Huddersfield", "Bradford City" }, { "Leeds", "Bradford City" }, { "Barnsley", "Rotherham" },
    { "Bristol City", "Bristol Rovers" }, { "Cardiff", "Swansea" }, { "Luton", "Watford" }, { "Brentford", "Fulham" }, { "Brentford", "QPR" }, { "Chelsea", "Fulham" }, { "Preston", "Blackpool" }, { "Preston", "Burnley" }, { "Chester", "Wrexham" },
    { "Tranmere", "Everton" }, { "Plymouth", "Exeter" }, { "Exeter", "Torquay" }, { "Plymouth", "Torquay" }, { "Grimsby", "Hull" }, { "Grimsby", "Scunthorpe" }, { "Scunthorpe", "Lincoln" }, { "Hull", "York" }, { "Hartlepool", "Darlington" },
    { "Peterborough", "Cambridge" }, { "Peterborough", "Northampton" }, { "Mansfield", "Chesterfield" }, { "Colchester", "Southend" }, { "Gillingham", "Millwall" }, { "Stockport", "Man City" }, { "Walsall", "Wolves" }, { "Shrewsbury", "Hereford" },
    { "Rushden", "Kettering" }, { "Dover", "Welling" }, { "Southport", "Morecambe" }, { "Doncaster", "Rotherham" }, { "Barnet", "Leyton Orient" }, { "Altrincham", "Macclesfield" }, { "Woking", "Farnborough" }, { "Slough", "Hayes" }, { "Telford", "Kidderminster" },
};
enum { PAIRS = sizeof x_pairs / sizeof *x_pairs };
static int x_club(const char *shortly)
{
    int c = 0;
    while (c < BRITISH && strcmp(club_[c].shortly, shortly))
        c++;
    return c;
}
static bool x_derby(int h, int a)
{
    static uint8_t pair[PAIRS][2];
    static bool ready;
    if (!ready) {
        for (int i = 0; i < PAIRS; i++)
            pair[i][0] = (uint8_t)x_club(x_pairs[i][0]), pair[i][1] = (uint8_t)x_club(x_pairs[i][1]);
        ready = true;
    }
    for (int i = 0; i < PAIRS; i++)
        if ((pair[i][0] == h && pair[i][1] == a) || (pair[i][0] == a && pair[i][1] == h))
            return true;
    return false;
}

/* ---- the weather: always the same for the same day and place ---- */
enum { WX_FINE, WX_GREY, WX_RAIN, WX_POUR, WX_WIND, WX_SNOW, WX_FOG, WX_HOT, WEATHERS };
static const char *const x_weather_[WEATHERS] = { "Fine", "Grey and dry", "Rain", "Pouring", "Windy", "Snow", "Fog", "Hot" };
static int x_weather(const struct game *g)
{
    static const uint8_t odds[12][WEATHERS] = {         /* of 100, by the month */
        { 14, 28, 18, 8, 12, 14, 6, 0 }, { 14, 28, 18, 8, 14, 12, 6, 0 }, { 24, 28, 18, 6, 18, 4, 2, 0 }, { 36, 28, 20, 6, 10, 0, 0, 0 }, { 48, 24, 14, 4, 4, 0, 0, 6 }, { 48, 22, 12, 4, 2, 0, 0, 12 },
        { 46, 20, 12, 4, 2, 0, 0, 16 }, { 46, 20, 14, 4, 2, 0, 0, 14 }, { 40, 26, 18, 6, 8, 0, 0, 2 }, { 26, 28, 22, 10, 12, 0, 2, 0 }, { 18, 28, 24, 10, 12, 2, 6, 0 }, { 14, 28, 20, 8, 12, 10, 8, 0 },
    };
    int y, m, d;
    f_date(f_slot_day(g->slot), &y, &m, &d);
    uint32_t h = (uint32_t)(W.year * 7919 + g->slot * 104729 + g->home * 1299709 + 77);
    h ^= h >> 15, h *= 2246822519u, h ^= h >> 13, h *= 3266489917u, h ^= h >> 16;
    int r = (int)(h % 100), k = 0;
    while (k < WEATHERS - 1 && (r -= odds[m - 1][k]) >= 0)
        k++;
    return k;
}
