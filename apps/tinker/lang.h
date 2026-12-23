#pragma once
/*
 * Tinker's language (1.0; original; docs/TINKER.md): what is typed becomes
 * numbered instructions for a small machine made of a stack. No Toolbox
 * calls: tests/host/test_tinker.c runs the same code on a PC. The includer
 * gives memory (tl_get, tl_free), what things there are (tl_thing_...) and
 * everything that touches the world (tl_do).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A number is m x 10^-e, as on a pocket calculator: 0.1 + 0.2 is 0.3. */
enum { T_NOTHING, T_NUM, T_BOOL, T_TEXT, T_LIST, T_THING };
enum { TL_NAME = 32 };
struct tl_text;
struct tl_list;
struct tl_val {
    union { int64_t m; struct tl_text *s; struct tl_list *l; };
    int8_t e;
    uint8_t t;
};
struct tl_obj { struct tl_obj *next, *prev; int32_t ref; uint8_t t; };
struct tl_text { struct tl_obj o; int32_t n; char s[]; };
struct tl_list { struct tl_obj o; int32_t n, cap; struct tl_val *v; struct tl_text **key; };      /* key: NULL, or each may be */

void *tl_get(size_t n);
void tl_free(void *p);

/* ---- values ---- */
struct tl_val tl_num(int64_t n);
struct tl_val tl_frac(int64_t m, int e);
struct tl_val tl_bool(bool b);
struct tl_val tl_textn(const char *s, int n);          /* a new text */
struct tl_val tl_str(const char *s);
struct tl_val tl_thing(int id);
struct tl_val tl_newlist(void);
struct tl_val tl_keep(struct tl_val v);                /* one more holder */
void tl_drop(struct tl_val *v);
bool tl_push(struct tl_val list, struct tl_val v);     /* takes v over */
bool tl_put(struct tl_val list, const char *key, int n, struct tl_val v);       /* takes v over */
const struct tl_val *tl_look(struct tl_val list, const char *key, int n);       /* NULL: none */
int64_t tl_int(struct tl_val v);                       /* a number's nearest whole one */
int64_t tl_scaled(struct tl_val v, int places);        /* times 10^places, rounded */
bool tl_isnum(struct tl_val v, struct tl_val *n);      /* a number, or text that is one */
int tl_show(struct tl_val v, char *out, int cap);      /* as people read it; its length */
struct tl_val tl_astext(struct tl_val v);
struct tl_val tl_tojson(struct tl_val v);
bool tl_fromjson(const char *s, int n, struct tl_val *out);

/* ---- a program ---- */
enum tl_event { EV_START, EV_QUIT, EV_TICK, EV_CLICK, EV_DOUBLE, EV_CHANGE, EV_ENTER, EV_KEY, EV_PRESS, EV_DRAG, EV_RELEASE, EV_CHOOSE, EV_EVERY, EV_MAIN, EV_KINDS };
struct tl_error { int line; char why[200]; };          /* line: 1 on */
/* Turns it into instructions; false: r says what is wrong. */
bool tl_compile(const char *src, struct tl_error *r);
enum { TL_FINE, TL_NONE, TL_STOPPED, TL_WRONG };
/* What happened, to a thing (0: none) or a menu's item (its words). */
int tl_event(int ev, int thing, const char *item, struct tl_error *r);
bool tl_has(int ev, int thing);
int tl_timers(void);                                   /* `every`: how many, */
int64_t tl_timer_ms(int i);                            /* how often */
int tl_timer(int i, struct tl_error *r);
int tl_menus(void);
const char *tl_menu(int i, int item);                  /* item 0: its title; NULL: no more */
bool tl_running(void);
void tl_stop(void);                                    /* forget the values and the instructions */
void tl_wrong(const char *fmt, ...);                   /* from tl_do and the things: ends what is running */

/* ---- words that do something ---- */
struct tl_word { const char *name; int8_t least, most; bool pure; const char *topic, *how, *what; };
extern const struct tl_word tl_words[];
extern const int tl_nwords;
int tl_word_at(const char *s, int n);                  /* -1 */

/* What the includer does. args stay the machine's; *out is nothing before. */
void tl_do(const char *name, int id, struct tl_val *args, int n, struct tl_val *out);
bool tl_breathe(void);                                 /* now and then; false: stop */
int tl_thing_named(const char *s, int n);              /* 0: none */
bool tl_thing_there(int id);
int tl_thing_of(int id);                               /* what it is a copy of, or itself */
void tl_thing_get(int id, const char *prop, int n, struct tl_val *out);
void tl_thing_set(int id, const char *prop, int n, struct tl_val v);           /* v stays the machine's */
struct tl_val tl_thing_all(int id);                    /* a list of it and its copies */
bool tl_app_get(const char *name, int n, struct tl_val *out);  /* width, mouse_x...; false: no such */
int tl_app_set(const char *name, int n, const struct tl_val *v);       /* v NULL: just ask. 0 no such, 1 done, -1 only to be read */
bool tl_colour(const char *s, int n, uint32_t *c);
