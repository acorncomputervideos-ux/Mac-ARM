#pragma once
/* Find Anything (2.0): what there is on the disks, and the matching; its
 * window is src/ui/anypanel.c. Names, songs, letters and diary entries are
 * gathered by a thread of their own, so the desktop never waits.
 * Original code; docs/DESKTOP.md. */
#include "types.h"

enum any_kind { ANY_APP, ANY_SETTING, ANY_ACTION, ANY_FOLDER, ANY_FILE, ANY_SONG, ANY_LETTER, ANY_DATE, ANY_SUM, ANY_WEB, ANY_KINDS };
struct any_hit {
    enum any_kind kind;
    const char *name, *more, *path;     /* until any_fresh; "" for none */
    int32_t ref;                        /* a setting's or action's number, a letter's, a day */
    bool within;                        /* only its text holds the words */
    int score;
};

/* A setting or action, before the first any_gather; `words`: others for the same thing */
void any_known(enum any_kind kind, const char *name, const char *words, int32_t ref);
void any_gather(void);                  /* look at the disks again, in the background */
bool any_fresh(void);                   /* has that finished? Then hits are out of date: ask again */
int any_count(void);                    /* how many things it knows */
int any_find(const char *text, struct any_hit *out, int max);   /* the best first */
bool any_sum(const char *text, char *out, size_t cap);  /* "12 x 7" is a sum */
