#pragma once
/*
 * Every game's trophies (2.0; original; docs/GAMESROOM.md). A game says
 * which it is before it includes this, `#define THIS_GAME TG_CHESS`, and
 * then `trophy_won(n)` when one is won, as often as it likes. The Games Room
 * reads the whole list.
 */
enum { TG_VECTOR, TG_NIGHTOUT3D, TG_INNOCENT, TG_SQUAREGO, TG_SLIME, TG_SKIRTING, TG_TENNIS, TG_NIGHTOUT, TG_TESSEL, TG_SLEEPER, TG_QUIZ, TG_DUNFERMLINE,
       TG_NIMBY, TG_BAIZE, TG_POCKET, TG_NIGHTFAIR, TG_PAPERWINGS, TG_DOOM, TG_WADDLERS, TG_NINEGREENS, TG_CHESS, TG_PATIENCE, TG_LOST, TG_SUNDAYRUN, TG_NOFAULT, TG_BEDPAN, TG_TALL, TG_ROUTEONE, TGAMES };
enum { TS_TWO = 1, TS_QUICK = 2, TS_LONG = 4 };         /* for two or more; a quick go; a long evening */
enum { TU_NONE, TU_POINTS, TU_BREAK, TU_STROKES, TU_TIME, TU_PEOPLE };  /* what its scores are; strokes and times: the fewer the better */
enum { TROPHIES_EACH = 8 };
struct tg_trophy { uint8_t n; const char *title, *how; };
struct tg_game { const char *name, *line; uint8_t sorts, unit; struct tg_trophy t[TROPHIES_EACH]; };
static const struct tg_game tg_games[TGAMES] = {
    [TG_VECTOR] = { "VECTOR", "A small robot, a great many floating rocks, and the Null.", TS_LONG, TU_NONE, {
        { 0, "First Steps", "Finish a level" }, { 1, "Big Game", "Beat a boss" }, { 2, "Clockwork", "Finish a level with rank S" }, { 3, "Against the Clock", "A gold medal in a time trial" },
        { 4, "Beyond the Grid", "See an ending" }, { 5, "Every Which Way", "See all three endings" }, { 6, "Not One Left", "Find everything there is" } } },
    [TG_NIGHTOUT3D] = { "Edwin's Night Out 3D", "The same cat, the same magpie, and a town with a back as well as a front.", TS_LONG, TU_NONE, {
        { 0, "Out Again", "Finish a night" }, { 1, "Three Bells", "All the bells of one night" }, { 2, "Half the Town", "Finish five nights" }, { 3, "Home for Breakfast", "Finish every night" }, { 4, "Ding Dong", "Every bell there is" } } },
    [TG_INNOCENT] = { "It Was Like That", "Three in the morning. A shelf. Edwin.", TS_QUICK, TU_POINTS, {
        { 0, "It Was the Wind", "Score 5,000 in a night" }, { 1, "To Do List", "Everything on a room's list" }, { 2, "Master of the House", "All the lists, in all the rooms" }, { 3, "Smashing", "Break 100 things" }, { 4, "Insurance Claim", "Break 1,000 things" } } },
    [TG_SQUAREGO] = { "Square Go", "Neighbours, and things that have been left unsaid. In Fife.", TS_TWO | TS_QUICK, TU_NONE, {
        { 0, "That's Him Told", "Win an argument against the computer" }, { 1, "Kingdom Champion", "Win the Kingdom" }, { 2, "Not a Mark", "Win a round untouched" }, { 3, "Three Kingdoms", "Win the Kingdom three times" } } },
    [TG_SLIME] = { "Slime and Punishment", "Snails with a grudge, taking turns.", TS_TWO, TU_NONE, {
        { 0, "Garden Champion", "See a match to its end" }, { 1, "Old Campaigner", "Ten matches" }, { 2, "Not a Scratch", "Win with the whole team alive" }, { 3, "Bitter Feud", "Fifty matches" } } },
    [TG_SKIRTING] = { "Skirting Board Grand Prix", "Tiny cars. Enormous breakfast.", TS_TWO | TS_QUICK, TU_NONE, {
        { 0, "First Past the Toast", "Win a race" }, { 1, "Silverware", "Win a cup" }, { 2, "Been Everywhere", "Race on every track" }, { 3, "All the Cups", "Gold at every speed" } } },
    [TG_TENNIS] = { "New Balls Please", "Tennis, strawberries and a good deal of sighing.", TS_TWO | TS_QUICK, TU_NONE, {
        { 0, "Game, Set", "Beat the computer" }, { 1, "The Strawberry Cup", "Win it" }, { 2, "You Cannot Be Serious", "Beat the computer at Fierce" }, { 3, "More Strawberries", "Win the cup three times" } } },
    [TG_NIGHTOUT] = { "Edwin's Night Out", "Over the rooftops of London after a magpie.", TS_QUICK | TS_LONG, TU_NONE, {
        { 0, "Out for the Night", "Finish a roof" }, { 1, "Three Bells", "All the bells of one roof" }, { 2, "Half Way Home", "Finish half of them" }, { 3, "Home", "Get to the end" }, { 4, "Ring Them All", "Every bell there is" } } },
    [TG_TESSEL] = { "Death Keeps Time", "London, 1927. Everybody had the time, and nobody has an alibi.", TS_LONG, TU_NONE, {
        { 0, "Case Closed", "Come to the end" }, { 3, "Right First Time", "No wrong arrests" }, { 1, "Every String Tied", "End it with every string" }, { 7, "No Corner Unseen", "Go to twenty-six places" },
        { 8, "Knows Everybody", "Speak with twenty" }, { 10, "Nine Lives", "Stroke Edwin nine times" }, { 13, "The Whole Set", "Find all the cigarette cards" }, { 15, "The Casebook", "Solve all twelve short cases" } } },
    [TG_SLEEPER] = { "Death Takes the Sleeper", "A night train, deep snow, and one ticket too many.", TS_LONG, TU_NONE, {
        { 0, "End of the Line", "Come to the end" }, { 3, "Right First Time", "No wrong arrests" }, { 1, "Every String Tied", "End it with every string" },
        { 10, "Nine Lives", "Stroke Edwin nine times" } } },
    [TG_QUIZ] = { "Quiz Night", "Six badges, a thousand questions, and a cat on the board.", TS_TWO, TU_NONE, {
        { 0, "Know-All", "Win the night" }, { 1, "Cleverer than the Bot", "Win against the computer" }, { 2, "Full House", "All six badges" }, { 3, "On a Roll", "Three right in a row" } } },
    [TG_DUNFERMLINE] = { "Dunfermline Manager", "East End Park, the summer of 1996. It is all up to you.", TS_LONG, TU_NONE, {
        { 0, "First Blood", "Win a match" }, { 1, "Five on the Trot", "Win five in a row" }, { 6, "Giant Killer", "Beat a far stronger side in a cup" }, { 9, "On the Up", "Win promotion" },
        { 10, "Silverware", "Win a cup" }, { 8, "Champion", "Win a league" }, { 12, "King of Europe", "Win a European trophy" }, { 23, "Ten Years On", "Ten seasons a manager" } } },
    [TG_NIMBY] = { "Nimby", "Build a town. Everybody will have something to say about it.", TS_LONG, TU_PEOPLE, {
        { 0, "A Village", "1,000 people" }, { 1, "A Town", "10,000 people" }, { 2, "A City", "50,000 people" }, { 3, "Well Run", "10,000 people and nobody in the dark" } } },
    [TG_BAIZE] = { "Green Baize", "Snooker in a quiet hall, seen from behind the cue.", TS_TWO, TU_BREAK, {
        { 0, "Racked Up", "Win a match" }, { 1, "On the Table", "A break of 30" }, { 2, "Half Century", "A break of 50" }, { 3, "Century", "A break of 100" }, { 4, "Runs the Hall", "Beat everybody" } } },
    [TG_POCKET] = { "Corner Pocket", "Pool from above, with seven people who think they can play.", TS_TWO | TS_QUICK, TU_BREAK, {
        { 0, "Racked Up", "Win a match" }, { 1, "On the Table", "A break of 30" }, { 2, "Half Century", "A break of 50" }, { 3, "Century", "A break of 100" }, { 4, "Runs the Hall", "Beat everybody" } } },
    [TG_NIGHTFAIR] = { "Night Fair", "A pinball table with a big wheel in it.", TS_QUICK, TU_POINTS, {
        { 0, "All the Fun", "Score 100,000" }, { 1, "Candy Floss", "Score 500,000" }, { 2, "King of the Fair", "Score 1,000,000" } } },
    [TG_PAPERWINGS] = { "Paper Wings", "A paper aeroplane, a blue sky, and somewhere to be.", TS_QUICK, TU_NONE, {
        { 0, "Safe Landing", "Fly all the rings of one place" }, { 1, "Gold", "A gold medal" }, { 2, "Well Travelled", "Fly every place" }, { 3, "Solid Gold", "Gold in every place" } } },
    [TG_DOOM] = { "Ninefold Doom", "The old one, with somebody else's monsters.", TS_LONG, TU_NONE, { { 0, 0, 0 } } },
    [TG_WADDLERS] = { "Waddlers", "They will walk off anything. Kindly stop them.", TS_QUICK, TU_NONE, {
        { 0, "Mind How You Go", "Get enough of them home" }, { 1, "Nobody Left Behind", "Get every one of them home" }, { 2, "Shepherd", "Finish every level" }, { 3, "Good Shepherd", "Every one of them, on three levels" } } },
    [TG_NINEGREENS] = { "Nine Greens", "Small golf. Big sighs.", TS_TWO | TS_QUICK, TU_STROKES, {
        { 0, "Hole in One", "In, in one" }, { 1, "On Par", "A round in 27 or fewer" }, { 2, "Club Champion", "A round in 22 or fewer" } } },
    [TG_CHESS] = { "Chess", "Six people to play, from Pawn to King.", TS_TWO | TS_LONG, TU_NONE, {
        { 0, "Checkmate", "Beat the computer" }, { 1, "Took the Castle", "Beat Rook, or better" }, { 2, "Queen's Gambit", "Beat Queen, or better" }, { 3, "The King Is Dead", "Beat King" }, { 4, "Short Work", "Mate in 20 moves or fewer" } } },
    [TG_PATIENCE] = { "Patience", "You, and a pack of cards.", TS_QUICK, TU_TIME, {
        { 0, "It Came Out", "Win a game" }, { 1, "Ten Out", "Win ten games" }, { 2, "Quick Hands", "Win in under three minutes" }, { 3, "The Hard Way", "Win turning three at a time" }, { 4, "Patience Itself", "Play a hundred games" } } },
    [TG_LOST] = { "Lost Cluster", "You are a very small program, and it is dark in here. All in words.", TS_LONG, TU_POINTS, {
        { 0, "The Last Page", "Come to the end" }, { 1, "Nothing Missed", "100 points of 100" } } },
    [TG_SUNDAYRUN] = { "The Sunday Run", "A borrowed sports car, a cat, and home in time for tea.", TS_QUICK, TU_POINTS, {
        { 0, "Home for Tea", "Get home" }, { 1, "All Roads", "Find all three ways home" }, { 2, "Seen It All", "Drive through every place" }, { 3, "Sorry, Morag", "Beat Morag to ten checkpoints" },
        { 4, "Untouchable", "Shake off ten Wardens" }, { 5, "Gran Would Be Livid", "Score 300,000" }, { 6, "Well Fed", "A thousand tins for Edwin" } } },
    [TG_NOFAULT] = { "No Fault Found", "A computer repair shop in 1985. Some of them only need plugging in.", TS_LONG, TU_POINTS, {
        { 0, "It Lives!", "Mend a computer" }, { 1, "No Fault Found", "Say so, honestly, ten times" }, { 2, "Rent's Paid", "Last a week" }, { 3, "Somebody's Lunch", "Find it, where it shouldn't be" },
        { 4, "Shocking", "Three times. Three!" }, { 5, "Pride of the Parade", "Be as well thought of as can be" }, { 6, "The Good Ending", "Four weeks, and a shop to be proud of" } } },
    [TG_BEDPAN] = { "Bedpan Alley", "Run a hospital. There is a goose in it.", TS_LONG, TU_PEOPLE, {
        { 0, "All Better", "Cure somebody" }, { 1, "Good Bedside Manner", "Meet every goal of a hospital" }, { 2, "Consultant", "Four hospitals" }, { 3, "Grapes From Everybody", "Be liked 90%" },
        { 4, "New Wing", "Fifty thousand in the bank" }, { 5, "Harley Alley", "All eight hospitals" }, { 6, "Twenty-four Stars", "Three stars in every one" } } },
    [TG_TALL] = { "Must Be This Tall", "A seaside park of your own. Hold on to your hat.", TS_LONG, TU_PEOPLE, {
        { 0, "Roll Up", "A hundred people through the gate" }, { 1, "Tall Enough", "Meet every goal of a park" }, { 2, "Hands In The Air", "A roller coaster with a thrill of 75" }, { 3, "Twice Round", "One with two loops" },
        { 4, "Candy Floss For All", "Be liked 90%" }, { 5, "Twenty Thousand Pounds", "In the bank, and ours" }, { 6, "The Whole Coast", "All eight parks" }, { 7, "Exactly This Tall", "Three stars in every one" } } },
    [TG_ROUTEONE] = { "Route One", "Football as it was in 1994. Kick it, and chase it.", TS_TWO | TS_QUICK, TU_NONE, {
        { 0, "Get In!", "Score a goal" }, { 1, "Nothing Gets Past Tattie", "Win without letting one in" }, { 2, "Open-top Bus", "Win the Summer Tournament" }, { 3, "The Pars' Year", "Win it as Dunfermline" },
        { 4, "Hit for Five", "Five goals in a match" }, { 5, "Eleven Yards", "Win a shoot-out" }, { 6, "Pitch Invasion", "Meet Edwin on the grass" } } },
};
static int tg_count(int g) { int n = 0; while (n < TROPHIES_EACH && tg_games[g].t[n].title) n++; return n; }
static inline bool tg_lowest(int g) { return tg_games[g].unit == TU_STROKES || tg_games[g].unit == TU_TIME; }

#ifdef THIS_GAME
static uint32_t tg_won;                 /* said already, this time */
static void trophy_won(int n)
{
    if (tg_won >> n & 1)
        return;
    tg_won |= 1u << n;
    for (int i = 0; i < tg_count(THIS_GAME); i++)
        if (tg_games[THIS_GAME].t[i].n == n)
            NFTrophy(tg_games[THIS_GAME].name, (int16_t)n, tg_games[THIS_GAME].t[i].title);
}
static inline void trophy_if(bool so, int n) { if (so) trophy_won(n); }
static inline int best_score(int32_t v) { return NFScore(tg_games[THIS_GAME].name, v, tg_lowest(THIS_GAME)); }
#endif
