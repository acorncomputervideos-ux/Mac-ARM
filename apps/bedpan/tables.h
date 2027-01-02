#pragma once
/*
 * Bedpan Alley: what there is in the world (original; docs/BEDPAN.md):
 * rooms, what stands in them, complaints, people and places. world.h makes
 * it all move.
 */
enum { DOCTOR, NURSE, PORTER, CLERK, ROLES, PATIENT = ROLES, GUEST, GOOSE, CAT };
static const char *const role_name[ROLES] = { "Doctor", "Nurse", "Porter", "Receptionist" };

/* ---- things: every one has its back to a far wall, or stands free ---- */
enum { T_NONE, T_DESK, T_LOOK, T_COUCH, T_XRAY, T_EAR, T_COUNTER, T_BED, T_TABLE, T_DESCALE, T_POND, T_MAGNET, T_MARBLE, T_TOAST, T_WEATHER, T_GULL, T_HIVE,
       T_TICKLE, T_JUMP, T_KETTLE, T_SOFA, T_LOO, T_BASIN, T_BENCHTOP, T_CHAIRS, T_PLANT, T_TEA, T_BIN, T_WIRELESS, T_CABINET, T_SCREEN, T_SKELETON, THINGS_ };
enum { F_WALL = 1, F_MACHINE = 2, F_HALL = 4, F_ROOM = 8, F_SEAT = 16 };
struct thing_kind {
    const char *name;
    int16_t cost;
    int8_t w, d;                /* cells along its back, and out from it */
    int8_t px, py, sx, sy;      /* where the patient is, and whoever works it; -1: nobody */
    uint8_t seats, flags, nice; /* what it does for the spirits of those near it */
};
static const struct thing_kind thing_kind[THINGS_] = {
    [T_DESK]     = { "Front desk",        150, 2, 2, 0, 2, 0, 0, 0, F_HALL, 0 },
    [T_LOOK]     = { "Doctor's desk",       0, 2, 2, 0, 2, 0, 0, 0, F_ROOM, 0 },
    [T_COUCH]    = { "Couch",               0, 2, 1, 1, 0, 0, 1, 0, F_ROOM | F_WALL, 0 },
    [T_XRAY]     = { "X-Ray Specs",         0, 2, 1, 0, 0, 1, 1, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_EAR]      = { "The Big Ear",         0, 2, 2, 0, 1, 1, 2, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_COUNTER]  = { "Potion counter",      0, 2, 2, 0, 2, 0, 0, 0, F_ROOM, 0 },
    [T_BED]      = { "Bed",               120, 1, 2, 0, 0, -1, -1, 1, F_ROOM | F_WALL | F_SEAT, 0 },
    [T_TABLE]    = { "Operating table",     0, 2, 1, 1, 0, 0, 1, 0, F_ROOM, 0 },
    [T_DESCALE]  = { "The Descaler",        0, 2, 2, 0, 1, 1, 2, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_POND]     = { "The pond",            0, 2, 2, 0, 2, 1, 2, 0, F_ROOM | F_MACHINE, 1 },
    [T_MAGNET]   = { "The Big Magnet",      0, 2, 2, 0, 1, 1, 2, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_MARBLE]   = { "The marble run",      0, 3, 1, 0, 1, 2, 1, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_TOAST]    = { "The foot toaster",    0, 2, 1, 0, 0, 1, 1, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_WEATHER]  = { "The weather mast",    0, 2, 2, 0, 1, 1, 2, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_GULL]     = { "The gull perch",      0, 2, 1, 0, 1, 1, 1, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_HIVE]     = { "The hive",            0, 2, 2, 0, 2, 1, 2, 0, F_ROOM | F_MACHINE, 0 },
    [T_TICKLE]   = { "The tickling chair",  0, 2, 2, 0, 1, 1, 2, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_JUMP]     = { "The jump leads",      0, 2, 1, 0, 0, 1, 1, 0, F_ROOM | F_WALL | F_MACHINE, 0 },
    [T_KETTLE]   = { "Kettle and biscuits", 0, 2, 1, 0, 1, -1, -1, 0, F_ROOM | F_WALL, 1 },
    [T_SOFA]     = { "Sofa",               90, 2, 1, 0, 0, -1, -1, 2, F_ROOM | F_WALL | F_SEAT, 1 },
    [T_LOO]      = { "Loo",               110, 1, 1, 0, 0, -1, -1, 1, F_ROOM | F_WALL | F_SEAT, 0 },
    [T_BASIN]    = { "Basin",              40, 1, 1, 0, 1, -1, -1, 0, F_ROOM | F_WALL, 0 },
    [T_BENCHTOP] = { "Inventing bench",     0, 3, 1, -1, -1, 1, 1, 0, F_ROOM | F_WALL, 0 },
    [T_CHAIRS]   = { "Two chairs",         40, 2, 1, 0, 0, -1, -1, 2, F_HALL | F_ROOM | F_WALL | F_SEAT, 0 },
    [T_PLANT]    = { "Plant",              25, 1, 1, -1, -1, -1, -1, 0, F_HALL | F_ROOM, 3 },
    [T_TEA]      = { "Tea machine",       220, 1, 1, 0, 1, -1, -1, 0, F_HALL | F_WALL, 1 },
    [T_BIN]      = { "Bin",                15, 1, 1, -1, -1, -1, -1, 0, F_HALL | F_ROOM, 0 },
    [T_WIRELESS] = { "Wireless",           95, 1, 1, -1, -1, -1, -1, 0, F_HALL | F_ROOM | F_WALL, 4 },
    [T_CABINET]  = { "Filing cabinet",     60, 1, 1, -1, -1, -1, -1, 0, F_HALL | F_ROOM | F_WALL, 1 },
    [T_SCREEN]   = { "Folding screen",     45, 1, 1, -1, -1, -1, -1, 0, F_ROOM, 1 },
    [T_SKELETON] = { "Skeleton in a hat",  80, 1, 1, -1, -1, -1, -1, 0, F_HALL | F_ROOM, 2 },
};

/* ---- rooms ---- */
enum { R_NONE, R_DESK, R_LOOK, R_PROD, R_XRAY, R_EAR, R_POTION, R_WARD, R_THEATRE, R_DESCALE, R_POND, R_MAGNET, R_MARBLE, R_TOAST, R_WEATHER, R_GULL, R_HIVE,
       R_TICKLE, R_JUMP, R_KETTLE, R_LOO, R_SHED, KINDS };
enum { G_FIND = 1, G_CURE, G_HOUSE };
struct room_kind {
    const char *name, *about;
    int16_t cost, fee;
    uint8_t group, w, h;        /* the least it can be */
    int8_t staff[2];            /* who it wants; -1: nobody */
    uint8_t kit[3];             /* the first is the one that matters */
    uint8_t secs;               /* how long it takes an ordinary person */
    uint8_t finds;              /* how much surer it makes them */
    int16_t idea;               /* ideas needed in the Shed before it can be built; 0: everybody knows how */
};
static const struct room_kind room_kind[KINDS] = {
    [R_DESK]    = { "Front Desk", "Where everybody starts. It wants a receptionist.", 150, 0, G_HOUSE, 2, 2, { CLERK, -1 }, { T_DESK }, 3, 0, 0 },
    [R_LOOK]    = { "Have-a-Look Room", "A doctor has a look at you and says \"Hmm\". Everybody goes here first, so build two.", 900, 40, G_FIND, 3, 4, { DOCTOR, -1 }, { T_LOOK }, 6, 34, 0 },
    [R_PROD]    = { "Poke and Prod", "A nurse pokes, then prods. If it hurts, that is a clue.", 700, 35, G_FIND, 3, 3, { NURSE, -1 }, { T_COUCH }, 7, 24, 0 },
    [R_XRAY]    = { "X-Ray Specs", "From the back page of a comic. They really work.", 1900, 90, G_FIND, 3, 3, { DOCTOR, -1 }, { T_XRAY }, 8, 36, 120 },
    [R_EAR]     = { "The Big Ear", "It listens to everything, including what you said in the car park.", 2600, 130, G_FIND, 4, 4, { DOCTOR, -1 }, { T_EAR }, 9, 46, 260 },
    [R_POTION]  = { "Potion Hatch", "A nurse, a spoon, and something green. Cures a good many things.", 800, 70, G_CURE, 3, 4, { NURSE, -1 }, { T_COUNTER }, 5, 0, 0 },
    [R_WARD]    = { "Ward", "Beds, for a rest before and after the Theatre. More beds can be put in by hand.", 900, 50, G_CURE, 4, 4, { NURSE, -1 }, { T_BED, T_BED }, 14, 0, 0 },
    [R_THEATRE] = { "Theatre", "A doctor and a nurse, both washed. It wants a Ward to go with it.", 3200, 420, G_CURE, 4, 4, { DOCTOR, NURSE }, { T_TABLE, T_BASIN }, 14, 0, 0 },
    [R_DESCALE] = { "The Descaler", "For Kettle Knees. The chalk has to come out somehow.", 1500, 130, G_CURE, 4, 4, { NURSE, -1 }, { T_DESCALE }, 8, 0, 0 },
    [R_POND]    = { "The Pond Room", "The frog comes out when it sees the lilies. It only wanted to be asked.", 1200, 120, G_CURE, 4, 4, { NURSE, -1 }, { T_POND }, 8, 0, 0 },
    [R_MAGNET]  = { "The Big Magnet", "Takes out the pins. And the needles. And once, a tram.", 1800, 150, G_CURE, 4, 4, { DOCTOR, -1 }, { T_MAGNET }, 7, 0, 0 },
    [R_MARBLE]  = { "The Marble Run", "Lost marbles go in at the top and come out in the right order.", 1700, 160, G_CURE, 4, 3, { DOCTOR, -1 }, { T_MARBLE }, 9, 0, 140 },
    [R_TOAST]   = { "The Foot Toaster", "Two slots. Cold feet down, lever down, and wait for the ping.", 1400, 140, G_CURE, 3, 3, { NURSE, -1 }, { T_TOAST }, 7, 0, 0 },
    [R_WEATHER] = { "The Weather Room", "Blows the clouds off a head that is in them. Hold on to your hat.", 2300, 210, G_CURE, 4, 4, { DOCTOR, -1 }, { T_WEATHER }, 9, 0, 200 },
    [R_GULL]    = { "The Gull Room", "For a chip on the shoulder. He is called Norman, and he is on commission.", 1300, 150, G_CURE, 4, 3, { NURSE, -1 }, { T_GULL }, 5, 0, 160 },
    [R_HIVE]    = { "The Hive", "The bees leave the bonnet if there is somewhere nicer to be.", 1900, 190, G_CURE, 4, 4, { NURSE, -1 }, { T_HIVE }, 9, 0, 220 },
    [R_TICKLE]  = { "The Tickling Chair", "Feathers, on a motor. Turns an upside-down smile the right way up.", 1600, 170, G_CURE, 4, 4, { NURSE, -1 }, { T_TICKLE }, 8, 0, 180 },
    [R_JUMP]    = { "The Jump Leads", "Stand clear. For people who have run flat.", 2100, 200, G_CURE, 3, 3, { DOCTOR, -1 }, { T_JUMP }, 6, 0, 240 },
    [R_KETTLE]  = { "Kettle Room", "Staff sit down here, and come back nicer.", 600, 0, G_HOUSE, 3, 3, { -1, -1 }, { T_KETTLE, T_SOFA }, 0, 0, 0 },
    [R_LOO]     = { "Loos", "You will know when you need one. So will they.", 400, 0, G_HOUSE, 2, 3, { -1, -1 }, { T_LOO, T_BASIN }, 0, 0, 0 },
    [R_SHED]    = { "The Shed", "A doctor, a bench and no supervision. New rooms come from here.", 1500, 0, G_HOUSE, 4, 3, { DOCTOR, -1 }, { T_BENCHTOP }, 0, 0, 0 },
};

/* ---- complaints: every one of them shows ---- */
enum { C_KNEES, C_FROG, C_PINS, C_MARBLES, C_FEET, C_CLOUDS, C_CHIP, C_BEES, C_SMILE, C_FLAT, C_BUTTER, C_SQUARE, C_LIP, C_TONGUE, C_MONDAY, C_LEFT, C_HEART, C_STATIC, ILLS };
struct ill { const char *name, *about; uint8_t room, hard, often; };
static const struct ill ill[ILLS] = {
    [C_KNEES]   = { "Kettle Knees", "The knees come to the boil on the stairs, and whistle. Caused by sitting too long in hard water.", R_DESCALE, 10, 10 },
    [C_FROG]    = { "Frog in the Throat", "He is called Gerald. He answers most questions first, and is usually right.", R_POND, 0, 12 },
    [C_PINS]    = { "Pins and Needles", "Hundreds of them. Do not offer a hug, or a balloon.", R_MAGNET, 5, 9 },
    [C_MARBLES] = { "Lost Marbles", "They roll out when the patient bends down. Mind the stairs.", R_MARBLE, 25, 7 },
    [C_FEET]    = { "Cold Feet", "Frozen solid, often the night before a wedding.", R_TOAST, 5, 10 },
    [C_CLOUDS]  = { "Head in the Clouds", "A small bank of cloud, with showers later. The patient has not noticed.", R_WEATHER, 20, 7 },
    [C_CHIP]    = { "Chip on the Shoulder", "Salt and vinegar. It has been there since 1974, and they will tell you why.", R_GULL, 15, 8 },
    [C_BEES]    = { "Bee in the Bonnet", "Several. Ask about wheelie bins, and stand back.", R_HIVE, 20, 7 },
    [C_SMILE]   = { "Upside-Down Smile", "The smile has been put in the wrong way up. Common in traffic wardens.", R_TICKLE, 20, 8 },
    [C_FLAT]    = { "Flat Battery", "Very slow, rather dim, and will not start on cold mornings.", R_JUMP, 30, 6 },
    [C_BUTTER]  = { "Butterfingers", "Real butter, lightly salted. Has dropped everything since Tuesday.", R_POTION, 0, 14 },
    [C_SQUARE]  = { "Square Eyes", "Too much television. They still get a good picture in the evenings.", R_POTION, 5, 12 },
    [C_LIP]     = { "Stiff Upper Lip", "Cannot complain. Has not complained since 1951. Mustn't grumble.", R_POTION, 20, 9 },
    [C_TONGUE]  = { "Tangled Tongue", "Shells she sells. Sea shells. Shee sells. You see.", R_POTION, 10, 11 },
    [C_MONDAY]  = { "A Touch of the Mondays", "Comes on every seven days. Nobody knows why.", R_POTION, 15, 10 },
    [C_LEFT]    = { "Two Left Feet", "Goes round in circles at weddings. One of them has to be turned.", R_THEATRE, 20, 7 },
    [C_HEART]   = { "Heart on the Sleeve", "It ought to be indoors. Please do not poke it.", R_THEATRE, 30, 6 },
    [C_STATIC]  = { "Hair-Raising Experience", "Every hair on end. Ask what happened and sit down first.", R_POTION, 10, 9 },
};

/* ---- who they are ---- */
static const char *const first_name[] = { "Agnes", "Morag", "Dennis", "Wilma", "Hamish", "Beryl", "Cuthbert", "Doris", "Ewan", "Fergus", "Gladys", "Horace", "Isla", "Jock", "Kirsty", "Lionel",
    "Mabel", "Norris", "Olive", "Percy", "Queenie", "Rab", "Senga", "Thora", "Una", "Vernon", "Winnie", "Archie", "Betty", "Clive", "Effie", "Gordon" };
static const char *const last_name[] = { "McSporran", "Bunion", "Trouser", "Wobble", "Crumpet", "Haddock", "Ogilvie", "Pickles", "Snood", "Thistlewick", "Bramble", "Cardigan", "Duffel", "Fankle",
    "Gusset", "Haversack", "Inkpen", "Jumper", "Kipper", "Lumbago", "Mince", "Neep", "Oatcake", "Partridge", "Rumple", "Sprocket", "Teasel", "Underhill", "Vest", "Wellington", "Yelland", "Bannock" };
enum { H_NONE, H_QUICK, H_KIND, H_TEA, H_CLUMSY, H_PLANTS, H_EARLY, H_MOAN, H_GENIUS, HABITS };
static const char *const habit_name[HABITS] = { "Nothing odd about them", "Walks very fast", "Patients cheer up near them", "Always making tea", "Breaks things", "Talks to the plants", "Never seems to tire",
    "Complains about everything", "Has ideas in the bath" };

/* ---- places ---- */
enum { PLACES = 8, BLOCKS = 5 };
struct place {
    const char *name, *about;
    int32_t cash;
    uint8_t block[BLOCKS][4];   /* x, y, w, h of the building's parts */
    uint8_t door[2];            /* the cell just inside, on the near (bottom) side */
    uint32_t ills;
    uint16_t cured, liked;      /* to win */
    int32_t bank;
    uint8_t rush;               /* how quickly they come: seconds between two */
    uint8_t known;              /* ideas they have here already, in tens */
};
#define ILL(a) (1u << C_##a)
#define EASY (ILL(BUTTER) | ILL(SQUARE) | ILL(TONGUE) | ILL(FROG))
static const struct place place[PLACES] = {
    { "Little Coughing", "A village with one street, one shop and eleven colds. A good place to learn.", 9000, { { 6, 6, 18, 14 } }, { 15, 19 }, EASY, 15, 420, 0, 17, 0 },
    { "Much Wheezing", "Bigger than Little Coughing, and it never lets them forget it.", 9000, { { 5, 5, 24, 10 }, { 11, 15, 12, 7 } }, { 17, 21 }, EASY | ILL(FEET) | ILL(PINS) | ILL(KNEES), 35, 460, 12000, 15, 0 },
    { "Limpet Bay", "A seaside town. The gulls have a union.", 10000, { { 4, 6, 10, 18 }, { 14, 12, 16, 12 } }, { 20, 23 }, EASY | ILL(FEET) | ILL(CHIP) | ILL(LIP) | ILL(STATIC) | ILL(LEFT), 50, 500, 15000, 14, 0 },
    { "Upper Sniffling", "Very nice people. They would hate to be a bother, and they are.", 10000, { { 6, 4, 28, 9 }, { 6, 13, 9, 12 }, { 25, 13, 9, 12 } }, { 29, 24 }, EASY | ILL(LIP) | ILL(MONDAY) | ILL(CLOUDS) | ILL(KNEES) | ILL(HEART), 65, 560, 20000, 13, 4 },
    { "Auchtermuddle", "Everybody here is called Ogilvie. It makes the filing a nightmare.", 11000, { { 5, 5, 30, 20 } }, { 20, 24 }, EASY | ILL(PINS) | ILL(MARBLES) | ILL(BEES) | ILL(LEFT) | ILL(MONDAY) | ILL(FLAT), 85, 600, 25000, 12, 8 },
    { "Grumbly-on-Sea", "Retired colonels, as far as the eye can see.", 11000, { { 3, 8, 12, 16 }, { 15, 14, 12, 10 }, { 27, 8, 12, 16 } }, { 21, 23 }, EASY | ILL(SMILE) | ILL(CHIP) | ILL(LIP) | ILL(KNEES) | ILL(BEES) | ILL(HEART) | ILL(STATIC), 100, 640, 30000, 11, 10 },
    { "Castle Groan", "A real castle, with real draughts. His Lordship lives upstairs and bangs on the floor.", 12000, { { 4, 4, 34, 8 }, { 4, 12, 8, 15 }, { 30, 12, 8, 15 }, { 12, 19, 18, 8 } }, { 21, 26 },
      EASY | ILL(FEET) | ILL(FLAT) | ILL(CLOUDS) | ILL(MARBLES) | ILL(PINS) | ILL(HEART) | ILL(LEFT), 120, 680, 40000, 10, 14 },
    { "Harley Alley", "The great city, where the floors are marble and so are the patients' problems.", 15000, { { 3, 3, 38, 25 } }, { 22, 27 }, (1u << ILLS) - 1, 160, 740, 60000, 9, 18 },
};
