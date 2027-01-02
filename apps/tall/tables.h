#pragma once
/*
 * Must Be This Tall: what there is to build, and where (original;
 * docs/TALL.md). Money is in pence.
 */
#include <stdbool.h>
#include <stdint.h>
enum { T_NONE, T_CUDDIES, T_COSIES, T_SLIDEY, T_WHEEL, T_WASHING, T_BATH, T_TOASTER, T_DRUM, T_LIFT, T_HAGGIS, T_GRANNY, T_TROLLEYS, T_PADDOCK, T_COASTER,
       T_CHIPS, T_ICE, T_TEA, T_FLOSS, T_BALLOONS, T_HATS, T_BROLLIES, T_TENT, T_LOOS, T_BENCH, T_BIN, T_LAMP, T_FLOWERS, T_GNOME, T_FOUNTAIN, T_TOPIARY, T_SIGN, THINGS_ };
enum { G_RIDE = 1, G_STALL, G_USE, G_PRETTY };                  /* groups */
struct thing_kind {
    const char *name, *about;
    uint8_t w, d, group, seats;
    uint16_t cost;                                              /* pounds */
    uint16_t price;                                             /* pence, to begin with */
    uint8_t thrill, queasy, tall;                               /* 0 to 100, 0 to 100, and how tall one must be: cm */
    uint16_t run;                                               /* steps: once round, or a serving */
    uint8_t upkeep, wear, pretty, dry;                          /* pounds a month; condition lost in a hundred runs; dry: it has a roof */
    uint16_t idea;                                              /* how much thinking it takes; 0: known from the start */
};
#define P(n) n
static const struct thing_kind thing_kind[THINGS_] = {
    [T_CUDDIES] = { "The Cuddies", "Seven donkeys go round and round. One of them is always sulking.", 3, 3, G_RIDE, 12, 460, 200, 14, 8, 0, 300, 5, 6, 3, 0, 0 },
    [T_COSIES] = { "The Tea Cosies", "Sit in a teapot, in its cosy, and be swirled.", 3, 3, G_RIDE, 10, 720, 260, 30, 38, 90, 260, 7, 8, 2, 0, 0 },
    [T_SLIDEY] = { "The Slidey", "Up the inside, down the outside, on a mat.", 2, 2, G_RIDE, 6, 390, 170, 24, 10, 95, 190, 4, 5, 2, 0, 0 },
    [T_WHEEL] = { "The Big Peerie Wheel", "From the top one can see the car park.", 4, 2, G_RIDE, 16, 1430, 310, 26, 12, 80, 400, 10, 8, 5, 0, 300 },
    [T_WASHING] = { "The Washing Line", "Be pegged out, and wait for a good drying wind.", 3, 3, G_RIDE, 12, 1240, 340, 52, 45, 120, 270, 11, 11, 2, 0, 220 },
    [T_BATH] = { "Bath Night", "A bath full of people goes back and forward till somebody says stop.", 4, 2, G_RIDE, 14, 1690, 410, 64, 62, 125, 300, 13, 12, 2, 0, 420 },
    [T_TOASTER] = { "The Toaster", "Down you go, and wait, and wait, and up you pop.", 3, 2, G_RIDE, 10, 1560, 370, 58, 34, 115, 240, 12, 14, 3, 0, 480 },
    [T_DRUM] = { "Forty Degrees", "A wash, a rinse and a spin. Empty your pockets.", 3, 2, G_RIDE, 10, 1950, 440, 70, 82, 130, 290, 14, 13, 1, 1, 620 },
    [T_LIFT] = { "Third Floor, Lingerie", "An old lift from a shop. It goes up properly.", 2, 2, G_RIDE, 8, 2210, 480, 82, 50, 135, 230, 16, 16, 2, 0, 800 },
    [T_HAGGIS] = { "The Bouncy Haggis", "It is soft, and it is hairy, and they love it.", 3, 3, G_RIDE, 12, 580, 200, 20, 28, 0, 270, 5, 7, 2, 0, 0 },
    [T_GRANNY] = { "Your Granny's House", "In the dark, in an armchair. She wants to know why you never phone.", 4, 3, G_RIDE, 12, 2080, 390, 48, 10, 105, 330, 13, 7, 4, 1, 560 },
    [T_TROLLEYS] = { "Wonky Trolleys", "Every one of them pulls to the left.", 4, 4, G_RIDE, 14, 1300, 310, 44, 22, 110, 320, 10, 12, 2, 0, 260 },
    [T_PADDOCK] = { "Meet the Geese", "They meet you, really.", 3, 3, G_RIDE, 8, 520, 170, 34, 4, 0, 260, 6, 2, 4, 0, 120 },
    [T_COASTER] = { "A Roller Coaster", "Build it a piece at a time, or have one off the shelf.", 4, 1, G_RIDE, 8, 980, 510, 50, 30, 120, 300, 27, 14, 3, 0, 160 },
    [T_CHIPS] = { "Chips", "With salt and sauce. The seagulls know.", 1, 1, G_STALL, 1, 200, 240, 0, 0, 0, 60, 7, 0, 0, 1, 0 },
    [T_ICE] = { "Ice Cream", "Nobody has ever wanted one in the rain.", 1, 1, G_STALL, 1, 180, 190, 0, 0, 0, 50, 6, 0, 1, 1, 0 },
    [T_TEA] = { "Tea", "Hot, brown and wet.", 1, 1, G_STALL, 1, 170, 140, 0, 0, 0, 50, 5, 0, 0, 1, 0 },
    [T_FLOSS] = { "Candy Floss", "Pink air.", 1, 1, G_STALL, 1, 220, 200, 0, 0, 0, 60, 7, 0, 1, 1, 140 },
    [T_BALLOONS] = { "Balloons", "They go nearly everywhere with you.", 1, 1, G_STALL, 1, 140, 150, 0, 0, 0, 40, 5, 0, 3, 1, 90 },
    [T_HATS] = { "Tall Hats", "Adds six inches. Some of the customers have their reasons.", 1, 1, G_STALL, 1, 230, 260, 0, 0, 0, 50, 6, 0, 1, 1, 180 },
    [T_BROLLIES] = { "Brollies", "Double the price when it rains. Everybody does it.", 1, 1, G_STALL, 1, 170, 340, 0, 0, 0, 40, 5, 0, 1, 1, 100 },
    [T_TENT] = { "The Queasy Tent", "For a wee lie down after Bath Night.", 2, 2, G_USE, 6, 320, 0, 0, 0, 0, 420, 12, 0, 1, 1, 0 },
    [T_LOOS] = { "The Loos", "There is always a queue for one of them.", 2, 1, G_USE, 4, 230, 20, 0, 0, 0, 150, 7, 0, 0, 1, 0 },
    [T_BENCH] = { "A bench", "For tired feet. Put it beside a path.", 1, 1, G_USE, 2, 40, 0, 0, 0, 0, 500, 0, 0, 1, 0, 0 },
    [T_BIN] = { "A seagull bin", "They can't resist feeding it. Put it beside a path.", 1, 1, G_USE, 0, 30, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0 },
    [T_LAMP] = { "A lamp", "So that they stay when it gets dark.", 1, 1, G_PRETTY, 0, 50, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0 },
    [T_FLOWERS] = { "Flowers", "Planted in rings by somebody with time.", 1, 1, G_PRETTY, 0, 25, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0 },
    [T_GNOME] = { "A gnome", "He is not for sale. He is on duty.", 1, 1, G_PRETTY, 0, 35, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0 },
    [T_FOUNTAIN] = { "The Goose Fountain", "It spouts. So did the sculptor, when he saw the plinth.", 2, 2, G_PRETTY, 0, 600, 0, 0, 0, 0, 0, 4, 0, 14, 0, 200 },
    [T_TOPIARY] = { "A hedge cat", "Edwin, by a gardener who admires him.", 1, 1, G_PRETTY, 0, 90, 0, 0, 0, 0, 0, 0, 0, 7, 0, 80 },
    [T_SIGN] = { "A signpost", "Nobody near one is ever lost.", 1, 1, G_PRETTY, 0, 30, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0 },
};
#undef P
static const uint8_t idea_order[] = { T_PADDOCK, T_COASTER, T_WASHING, T_HATS, T_TROLLEYS, T_BROLLIES, T_BALLOONS, T_WHEEL, T_FLOSS, T_BATH, T_TOPIARY, T_TOASTER, T_GRANNY, T_FOUNTAIN, T_DRUM, T_LIFT };

/* the coaster's cars */
enum { CAR_BARROW, CAR_SLIPPER, CAR_TIN, CARS };
static const char *const car_name[CARS] = { "The Runaway Barrow", "The Flying Slipper", "The Sardine Express" };
/* off the shelf. s flat, u up, d down, U D steep, l r round a corner, j k a corner going up, m n a corner going down, O a loop */
struct ready { const char *name, *about, *way; uint8_t car; };
static const struct ready ready_made[] = {
    { "The Wee Dander", "A start. Nobody was ever sick on it, though they did try.", "uuuurDdsrunsummuursrssdn", CAR_BARROW },
    { "The Long Way Home", "Up, along, down, and a bit of everything.", "uuuuuulDslssDdsuuuDdssmsUusussslssmmnn", CAR_SLIPPER },
    { "The Chip Shaker", "A loop straight after lunch.", "ssuuuuuuuulDDDsOsmusuuDdsuUuulDssdnmm", CAR_TIN },
    { "The Auntie Jean", "Loud, fast, and twice upside down before you can stop her.", "ssuuuuuuuuuuuulDDDsDslsDsOOsuuuDDsOsulslsuuunlsDdsuulslsslnnmlrssll", CAR_TIN },
};

/* ---- the parks ---- */
enum { PLACES = 8 };
enum { LAND_FLAT, LAND_BEACH, LAND_POND, LAND_QUARRY, LAND_WOOD, LAND_BURN, LAND_ISLAND, LAND_LINKS };
struct place {
    const char *name, *about;
    int32_t cash, loan;                                         /* pounds */
    uint16_t came;                                              /* people through the gate */
    uint16_t liked;                                             /* out of 1000 */
    int32_t bank;
    uint8_t ride, land, wet, known;                             /* ride: a coaster this good; wet: how often it rains, percent; known: of idea_order */
};
static const struct place place[PLACES] = {
    { "The Back Green", "Your uncle has left you a field, a gate and a whistle. Nobody has ever paid to come in. Put in something that goes round.", 9000, 0, 200, 500, 2000, 0, LAND_FLAT, 8, 2 },
    { "Skelpie Sands", "A beach, a breeze and a car park. They come for the sea and stay because the bus has gone.", 10000, 2000, 350, 540, 3000, 0, LAND_BEACH, 20, 3 },
    { "Puddock Loch", "Half of it is water. The frogs were here first and have sent a letter.", 10000, 3000, 420, 550, 5000, 45, LAND_POND, 24, 3 },
    { "The Auld Quarry", "All holes and boulders. A roller coaster would hide most of it.", 14000, 6000, 480, 560, 6500, 55, LAND_QUARRY, 18, 4 },
    { "Midgie Wood", "It is a lovely wood from April to May. After that bring a hat.", 11000, 5000, 550, 600, 7000, 0, LAND_WOOD, 30, 4 },
    { "Drookit Glen", "It has rained here since 1971. Think about roofs.", 12000, 6000, 600, 580, 7500, 50, LAND_BURN, 62, 5 },
    { "Inchfankle", "An island. The ferry has a bar, so they arrive cheerful.", 15000, 8000, 700, 620, 9500, 60, LAND_ISLAND, 26, 5 },
    { "The Thirteenth Hole", "A golf club that ran out of members. Three of them are still out there. Show them what fun is.", 16000, 10000, 850, 680, 12000, 70, LAND_LINKS, 22, 6 },
};
enum { ROLES = 3, FIXER = 0, SWEEPER, GOOSEY, MAN, WOMAN, BOY, GIRL, GOOSE, CAT, INSPECTOR, GONE = 255 };
static const uint16_t wage_of[ROLES] = { 45, 24, 32 };
static const char *const role_name[ROLES] = { "Fixer", "Sweeper", "Goose" };
static const char *const first_name[] = { "Agnes", "Morag", "Dougie", "Isla", "Hamish", "Senga", "Callan", "Betty", "Archie", "Fergus", "Jean", "Rab", "Nettie", "Wullie", "Elspeth", "Gordon", "Una", "Malcolm", "Doris", "Kenny", "Mina", "Struan", "Peggy", "Alec" };
static const bool lady_name[] = { 1, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0 };
static const char *const last_name[] = { "Pittenweem", "Haddow", "McSporran", "Bunnet", "Tattie", "Crail", "Girdle", "Neep", "Wemyss", "Dreich", "Bannock", "Lundie", "Scone", "Peat", "Kirk", "Puddock", "Thrapple", "Birse", "Clootie", "Gloaming" };
