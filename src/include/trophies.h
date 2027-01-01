#pragma once
/*
 * Trophies and best scores (2.0; docs/GAMESROOM.md): what has been won in
 * every game, in one text file of lines with tabs between, in
 * ninefold/Preferences. The games say what has happened, by the calls
 * NFTrophy and NFScore; the Games Room reads the file.
 *
 *   trophy  <game> <number> <when> <title>
 *   score   <game> <value> <when>            (the best five)
 */
#include "types.h"
#define TROPHY_FILE "/boot/ninefold/Preferences/Trophies"
enum { TROPHY_NAME = 32, TROPHY_TITLE = 48, TROPHIES = 400, SCORES = 300, SCORES_EACH = 5 };

bool trophies_read(const char *text, uint32_t n);      /* forgets what it knew first */
uint32_t trophies_write(char *to, uint32_t room);       /* how long */
bool trophy_give(const char *game, int n, const char *title, uint32_t when);    /* false: it had it, or it is nonsense */
int trophy_score(const char *game, int32_t value, bool lowest, uint32_t when);  /* which place it has, from 1; 0: none */

/* ---- the desktop's (src/ui/toast.c): the card, and the notice that slides up ---- */
bool toast_trophy(const char *game, int n, const char *title);
int toast_score(const char *game, int32_t value, bool lowest);
void toast_say(const char *title, const char *words);   /* news from a program, with a speech balloon in the place of the cup */
void toast_idle(void);                                  /* often */
