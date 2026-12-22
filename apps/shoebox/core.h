#pragma once
/*
 * Shoebox's inside (0.83; original; docs/SHOEBOX.md): a box of cards with
 * things on them, the text file it is kept in, a small script language,
 * and the arithmetic of editing text. No Toolbox calls, so the same code
 * runs in the host test (tests/host/test_shoebox.c).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SB_W = 640, SB_H = 420 };                       /* a card */
enum { SB_CARDS = 200, SB_THINGS = 1500, SB_NAME = 40, SB_TEXT_MAX = 30000 };
enum sb_kind { SB_BUTTON, SB_FIELD, SB_LABEL, SB_PICTURE, SB_SHAPE, SB_DRAWING, SB_KINDS };
enum { SB_PLAIN = 0, SB_ROUND = 1, SB_CLEAR = 2, SB_SHADOW = 3, SB_STYLES };          /* how a button, field or label looks */
enum { SB_RECT = 0, SB_SOFT = 1, SB_OVAL = 2, SB_LINE = 3, SB_STAR = 4, SB_HEART = 5, SB_SHAPES };

struct sb_thing {
    int card;                           /* 1 on; 0: on every card */
    uint8_t kind, style, font, face, size;     /* face: 1 bold, 2 italic; size in points (a shape's or drawing's: pen) */
    bool hidden, centred;
    int x, y, w, h;
    uint32_t colour, ink;               /* 0xRRGGBB */
    char name[SB_NAME];
    char *text;                         /* its words; a picture's name; a drawing's points; NULL: none */
    char *script;
};
struct sb_card { char name[SB_NAME]; uint32_t colour; char *script; };
struct sb_box {
    struct sb_card card[SB_CARDS + 1];  /* 0: what every card has; its script is the box's */
    struct sb_thing thing[SB_THINGS];   /* back to front */
    int ncards, nthings, at;            /* at: the card that shows, 1 on */
};

/* Memory comes from here (the program's or the test's). */
void *sb_get(size_t n);
void sb_free(void *p);

void sb_new(struct sb_box *b);          /* one empty card; b is zeros, or a box to empty */
void sb_empty(struct sb_box *b);
bool sb_set(char **slot, const char *s, int n);        /* a copy; n -1: all; false: no memory, nothing changed */
static inline const char *sb_str(const char *s) { return s ? s : ""; }

int sb_add_card(struct sb_box *b, int after);          /* its number; 0: full */
void sb_cut_card(struct sb_box *b, int card);
bool sb_copy_card(struct sb_box *b, int card);         /* the copy follows it */
void sb_move_card(struct sb_box *b, int card, int to);
int sb_add_thing(struct sb_box *b, int card, int kind, int x, int y);  /* its index; -1: full */
void sb_cut_thing(struct sb_box *b, int i);
int sb_copy_thing(struct sb_box *b, int i, int card);
int sb_raise(struct sb_box *b, int i, bool front);     /* its new index */
int sb_hit(const struct sb_box *b, int card, int x, int y, bool hidden_too);
int sb_find_thing(const struct sb_box *b, int card, const char *name, int n);  /* on that card, then on every card */
int sb_find_card(const struct sb_box *b, const char *name, int n);     /* a name or a number; 0: none */
int sb_search(const struct sb_box *b, const char *words, int from);    /* the next card with them after `from`; 0 */
int sb_points(const char *s, int *pos, int *x, int *y);        /* a drawing: 1 a point, 2 a new stroke's first, 0 the end */

/* The file. sb_save gives its length (cap may be 0, to ask). sb_load: NULL,
 * or what is wrong; the box is then as it was. */
int sb_save(const struct sb_box *b, char *out, int cap);
const char *sb_load(struct sb_box *b, const char *s, int n);

/* ---- scripts ---- */
struct sb_host {
    void (*go)(int card, const char *effect);          /* b->at has changed */
    void (*changed)(int thing);
    bool (*play)(const char *sound);                   /* false: no such sound */
    void (*say)(const char *words);
    bool (*tell)(const char *words);                   /* these: false stops the script */
    bool (*ask)(const char *question, char *answer, int cap);
    int (*choose)(const char *question, const char *const *of, int n);      /* which; -1 stops */
    bool (*wait)(int ms);
    bool (*breathe)(void);                             /* now and then */
    void (*look)(int what, char *out, int cap);        /* 0 time, 1 date, 2 ticks, 3 mouse x, 4 mouse y */
};
enum { SB_RAN, SB_NONE, SB_STOPPED, SB_WRONG };
struct sb_run {
    int error_line;                     /* 1 on */
    int error_thing, error_card;        /* whose script; thing -1: the card's (0: the box's) */
    char error[160];
};
/* What happened (click, open, close, key, tick) to a thing (or -1: the
 * card), as its script says; a card's goes on to the box's. */
int sb_event(struct sb_box *b, const struct sb_host *h, int thing, const char *what, const char *key, struct sb_run *r);
bool sb_has(const struct sb_box *b, int thing, const char *what);
bool sb_check(const char *script, struct sb_run *r);   /* are its blocks and first words right? */
void sb_left(int card);                                /* for `go back`: that card is being left */
void sb_forget(void);                                  /* all variables */
bool sb_colour(const char *s, int n, uint32_t *c);     /* red, #ff8000 */

/* ---- editing text ---- */
struct sb_edit { char *s; int cap, n, at, from, goal; };       /* chosen: from `from` to `at` */
typedef int (*sb_width)(const char *s, int n);
void ed_begin(struct sb_edit *e, char *buf, int cap);          /* the text in buf, the caret at its end */
bool ed_type(struct sb_edit *e, const char *s, int n);         /* in place of what is chosen */
void ed_rub(struct sb_edit *e, bool forward);
void ed_move(struct sb_edit *e, int to, bool more);            /* more: keep choosing */
void ed_word(struct sb_edit *e, int at);                       /* choose the word there */
int ed_next(const char *s, int n, int from, int width, sb_width w, int *end);  /* a line: to *end; the next one's start, -1: the last */
void ed_place(const struct sb_edit *e, int at, int width, sb_width w, int *line, int *x);
int ed_point(const struct sb_edit *e, int line, int x, int width, sb_width w);
void ed_updown(struct sb_edit *e, int by, bool more, int width, sb_width w);
