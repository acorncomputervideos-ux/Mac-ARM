#pragma once
/*
 * What Dunfermline Manager remembers besides the football (3;
 * docs/DUNFERMLINE.md). It is saved after the world, so that a file from
 * before it still opens.
 */
enum { OWNS = 40, MEDALS = 24, WORDS = 12, CHALLENGES = 7 };
struct best_game { uint8_t h, a, hg, ag, year, comp; uint16_t gate; };         /* year 0: none yet; gate: tens */
struct own { uint16_t first, last, born, apps, goals; uint8_t from, to; };     /* one who has played for the user */
struct word { uint16_t man; uint8_t until, kind, games, spare; };              /* kind: 0 a word was had, 1 he was promised a place */
struct more {
    char magic[4];
    uint8_t press, press_slot, press_club, needle_club, needle, lent, sound, spare1;   /* press: a question waits, + 1 */
    struct word word[WORDS];
    struct best_game win, loss, crowd;
    uint16_t run, run_best, dry, dry_worst, wins, wins_best, derby[3], clean, holidays, answers;
    struct own own[OWNS]; uint8_t nown, was_div, bought, fined;
    uint16_t apps[MEN], goals[MEN];                    /* for the user, those who are still about */
    uint8_t medal[MEDALS];                             /* the year it was won, or 0 */
    uint8_t scen, scen_state, scen_year, scen_club;    /* a challenge + 1; 1 on, 2 done, 3 failed */
    uint8_t room[64];
    uint32_t sum;
};

/* and about each player (5), after that again: his last seasons, the newest first, what of this one was for a club he has left, and the orders */
enum { YEARS = 6, RUNS = 4 };
struct season { uint8_t year, club, apps, goals, helps, mark; };        /* year 0: nothing; mark: in tenths */
struct deep {
    char magic[4];
    struct season was[MEN][YEARS];
    uint8_t apps[MEN], goals[MEN], helps[MEN], run[12];
    uint32_t sum;
};
