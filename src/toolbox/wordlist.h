#pragma once
/*
 * The spelling checker's work (0.97; original code; docs/SPELLING.md):
 * whether a word is in the packed list tools/mkwords.py makes, and which
 * ones it might have been meant to be. Words are Mac Roman. No Toolbox
 * here: tests/host/test_wordlist.c runs it on a PC.
 */
#include <stdbool.h>
#include <stdint.h>

enum { WL_LETTERS = 40 };               /* the longest word looked up */
enum { WL_BRITISH, WL_AMERICAN };
struct wordlist { const uint8_t *links; uint32_t n; };

bool wl_open(struct wordlist *w, const void *file, uint32_t len);
int wl_low(int c);                      /* a letter's small one */
bool wl_letter(int c);                  /* part of a word: letters and apostrophes */
/* The word itself, letter for letter: 0 to 2, how common (0 most); -1: not in the list. */
int wl_has(const struct wordlist *w, const char *s, int n, int english);
/* As a person would judge it: a capital at the start, 's at the end, curly
 * apostrophes are all right, and so is what isn't a plain word (R2D2, BBC, iPod). */
bool wl_good(const struct wordlist *w, const char *s, int n, int english);
/* The nearest words, best first, in the same capitals; how many (at most `max`). */
int wl_suggest(const struct wordlist *w, const char *s, int n, int english, char out[][WL_LETTERS + 1], int max);
