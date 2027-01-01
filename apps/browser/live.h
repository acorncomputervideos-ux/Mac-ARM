#pragma once
/*
 * Ninefold Navigator's live pages (original code; written from the DOM and
 * HTML Living Standards): a page as a tree of nodes that its scripts can
 * change, and as HTML text again, which core.c lays out as it does any
 * page. live.c (with the engine, js.c, and dom.c) is compiled with the
 * floating-point unit; the browser isn't, so nothing here is a double.
 *
 * A place in the page is known to both sides by where its element or text
 * begins in the HTML text last given (bw_run's `at`).
 *
 * Nothing here waits. What takes time (other files) the browser is asked
 * for, and answers later with live_reply.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LIVE_PUSH, LIVE_REPLACE, LIVE_RELOAD, LIVE_TRAVEL };             /* how to go somewhere (the last: by so many pages, in `url`) */
enum { LIVE_ALERT, LIVE_CONFIRM, LIVE_PROMPT };
enum { LIVE_COOKIES, LIVE_SET_COOKIE, LIVE_STORE, LIVE_SET_STORE, LIVE_AGENT };
/* words kept for the page: a store is called "l" (kept) or "s" (this tab's), and what is to be put in it follows that; the browser's name */

struct live_api {
    void *ctx;
    uint64_t (*clock)(void);            /* microseconds, from any time */
    int64_t (*now_ms)(void);            /* since 1970 */
    int minutes_east;
    int (*char_ref)(const char *s, size_t n, uint32_t *cp);     /* a character reference: its length, or 0 */
    void (*say)(void *ctx, const char *text, int n);            /* the console */
    /* Fetch something: `head` is lines, each with its CR LF. */
    void (*ask)(void *ctx, int id, const char *url, const char *method, const char *head, const char *body, int n, bool script);
    void (*drop)(void *ctx, int id);
    void (*go)(void *ctx, int how, const char *url, const char *post, const char *post_type);   /* done when the scripts have returned */
    void (*address)(void *ctx, const char *url, bool push);     /* another address for the same page */
    void (*scroll)(void *ctx, int y);
    void (*focus)(void *ctx, int32_t at);                       /* typing goes there; -1: nowhere */
    bool (*dialog)(void *ctx, int kind, const char *words, char *answer, int cap);
    int (*words)(void *ctx, int what, const char *in, char *out, int cap);      /* its length */
    /* Where the part of the page from `from` up to `to` was drawn: x, y, w, h. false: nowhere. */
    bool (*box)(void *ctx, uint32_t from, uint32_t to, int32_t *r);
    void (*view)(void *ctx, int32_t *v);        /* the window's inside: width, height, scrolled by, the page's width, height; the screen's */
    void (*lay_out)(void *ctx);                 /* the page has changed and its measures are wanted (it may be let pass) */
};

struct live;
/* mem: 16-byte aligned, at least 6 MB. html: the page's bytes, UTF-8 or
 * (latin1) Windows-1252. NULL: no room. */
struct live *live_new(void *mem, size_t size, const struct live_api *api, const char *url, const char *html, size_t n, bool latin1, size_t stack);
void live_start(struct live *L);        /* the page's scripts begin */
/* The timers that are due and other work: milliseconds until there is more, -1: nothing planned. */
int live_step(struct live *L);
bool live_changed(const struct live *L);        /* since live_html */
/* The page as HTML, UTF-8: good until something else is called. */
const char *live_html(struct live *L, size_t *n);
bool live_loading(const struct live *L);        /* its first scripts aren't through yet */
bool live_stuck(const struct live *L);          /* out of memory or time: it goes on as it stands */
int live_errors(const struct live *L);
size_t live_words(const struct live *L);        /* letters to read on the page now */

/* What the reader did, at a place in the page. true: a script has dealt with it. */
enum { LIVE_KEY_SHIFT = 1, LIVE_KEY_CTRL = 2, LIVE_KEY_ALT = 4, LIVE_KEY_META = 8 };
bool live_mouse(struct live *L, const char *type, int32_t at, int x, int y, int mods, int button);
bool live_key(struct live *L, const char *type, int32_t at, int key, int mods);      /* key: a character, or the Mac's for the arrows and such */
void live_typed(struct live *L, int32_t at, const char *value, bool checked, int chosen);    /* a field's new contents (UTF-8) */
void live_settled(struct live *L, int32_t at);          /* and it has been left: "change" */
void live_focus(struct live *L, int32_t at, bool in);
/* A form is to be sent: the page's scripts see to it, or ask for `go`. */
void live_submit(struct live *L, int32_t field, bool button);
void live_scrolled(struct live *L);
void live_sized(struct live *L);
void live_hash(struct live *L, const char *url);        /* the address changed, the page didn't */
void live_moved(struct live *L, const char *url, int state);    /* back or forward within it */
int32_t live_focused(struct live *L);                   /* the place of what has the focus, as of live_html; -1: nothing */
void live_on(void (*f)(void *), void *arg, void *top);  /* f(arg) on another stack, which ends at top (16-byte aligned) */
/* What `ask` was for has come, or won't (status 0). head: lines. */
void live_reply(struct live *L, int id, int status, const char *url, const char *head, int head_n, const char *body, size_t n);
