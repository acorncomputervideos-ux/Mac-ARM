#pragma once
/*
 * Spelling, for every program (0.97; original; docs/SPELLING.md). Words
 * are Mac Roman, given as a pointer and a length.
 */
#include "toolbox/mactypes.h"

enum { nfBritish = 0, nfAmerican = 1 };
typedef struct NFSpellings {
    int16_t n;
    char word[8][41];                   /* best first */
} NFSpellings;
/* Is it spelt right? Also yes for initials, codes with figures, names with
 * a capital inside, learned words, and when the card has no Dictionary. */
bool NFSpellGood(const char *word, int16_t n);
void NFSpellSuggest(const char *word, int16_t n, NFSpellings *out);
/* A word that is right after all: until the computer restarts, or for good
 * (ninefold/Preferences/My Words, a word a line). */
OSErr NFSpellLearn(const char *word, int16_t n, bool forGood);
/* Whose English: -1 only asks. It is one setting for all programs. */
int16_t NFSpellEnglish(int16_t english);
