#pragma once
/*
 * Ninefold Navigator's JavaScript (original code), written from ECMA-262. Not a
 * port of another engine. js.c includes its parts (jscore.c: memory,
 * strings, objects; jsparse.c: source to instructions; jsrun.c: running
 * them; jsre.c: regular expressions; jslib.c: the standard objects) and is
 * compiled apart from the browser, with the floating-point unit. It never
 * waits and never calls the Toolbox: what it needs, the caller gives it.
 *
 * Everything lives in one piece of memory the caller provides, so a page's
 * scripts can't take more, and closing the page is freeing that.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t jsv;                   /* a value: a double, or a tag and a pointer */
typedef struct js js;
typedef jsv (*js_native)(js *J, jsv self, int argc, jsv *argv);

#define JS_TAG(v)   ((v) >> 48)
#define JS_T_ODD    0xfff9u             /* undefined and its like */
#define JS_T_STR    0xfffau
#define JS_T_OBJ    0xfffbu
#define JS_T_SYM    0xfffcu
#define JS_T_RAW    0xfffdu             /* the engine's own: never seen by a script */
#define JS_ODD(n)   ((uint64_t)JS_T_ODD << 48 | (n))
#define JS_UNDEF    JS_ODD(0)
#define JS_NULL     JS_ODD(1)
#define JS_FALSE    JS_ODD(2)
#define JS_TRUE     JS_ODD(3)
#define JS_HOLE     JS_ODD(4)           /* no value there: an array's gap, a let not yet reached */
#define JS_THROWN   JS_ODD(5)           /* a native's answer: see js_error */
#define JS_BOOL(b)  ((b) ? JS_TRUE : JS_FALSE)

enum js_err { JS_ERROR, JS_TYPE, JS_RANGE, JS_REFERENCE, JS_SYNTAX, JS_URI };

/* mem: 64-bit aligned. What it gives back is at its start. */
js *js_new(void *mem, size_t size);
void js_stack(js *J, size_t bytes);      /* of C's stack it may use from where it is called (100 KB) */
void js_limits(js *J, uint64_t (*clock)(void), int ms);          /* microseconds; the most one call may take */
void js_report(js *J, void (*say)(void *ctx, const char *text, int n), void *ctx);      /* console, uncaught errors: UTF-8 */
void js_host(js *J, void *host);        /* for the natives: */
void *js_host_of(js *J);
double js_now_ms(js *J);                /* Date.now: set by */
void js_set_date(js *J, double (*ms)(void), int minutes_east);
void js_set_random(js *J, uint64_t seed);

/* Run a script: false if it threw (reported already). */
bool js_eval(js *J, const char *src, int n, const char *name);
/* Call a function: JS_THROWN if it threw (js_take_error gives what). */
jsv js_call(js *J, jsv fn, jsv self, int argc, jsv *argv);
bool js_jobs(js *J);                    /* promises' work that is due */
void js_report_error(js *J);            /* say what was thrown, and forget it */
jsv js_take_error(js *J);
bool js_stuck(const js *J);             /* out of memory or time: start no more */
size_t js_used(const js *J);

/* Values. What natives make lives as long as they, or an object, hold it;
 * the browser holds on to one past that with js_keep. */
jsv js_num(double d);
double js_to_num(js *J, jsv v);
int js_to_int(js *J, jsv v);            /* kept within an int */
bool js_to_bool(jsv v);
jsv js_str(js *J, const char *utf8, int n);      /* n -1: to its NUL */
jsv js_str16(js *J, const uint16_t *s, int n);
/* as UTF-8 in out (cut to cap - 1, with a NUL); its length. Never throws. */
int js_text(js *J, jsv v, char *out, int cap);
jsv js_to_str(js *J, jsv v);            /* JS_THROWN if it threw */
int js_str_len(js *J, jsv s);
const uint16_t *js_chars(js *J, jsv s, int *n);
bool js_is_fn(jsv v);
jsv js_object(js *J);
jsv js_array(js *J);
void js_push(js *J, jsv arr, jsv v);
int js_array_len(jsv arr);              /* -1: not an array */
jsv js_array_at(jsv arr, int i);
jsv js_get(js *J, jsv o, const char *name);
bool js_set(js *J, jsv o, const char *name, jsv v);
jsv js_global(js *J);
jsv js_error(js *J, enum js_err kind, const char *fmt, ...);     /* throw: return what it gives */
jsv js_throw(js *J, jsv v);
int js_keep(js *J, jsv v);              /* a place that holds it; 0: no room */
jsv js_kept(js *J, int k);
void js_let_go(js *J, int k);

/* The browser's own kinds of object. */
jsv js_make(js *J, jsv proto, int kind, void *data);     /* kind > 0 */
void *js_data(jsv v, int kind);         /* NULL: not one of those; kind 0: any */
int js_kind(jsv v);
void js_set_data(jsv v, void *data);
jsv js_proto(js *J, jsv parent, const char *class_name, js_native make);  /* a class: its prototype; make NULL: not for scripts to make */
void js_method(js *J, jsv o, const char *name, js_native f, int nargs);
void js_getset(js *J, jsv o, const char *name, js_native get, js_native set);
/* Objects whose properties are worked out: asked first for a name that is
 * theirs to answer (false: an ordinary one). set may refuse too. */
void js_magic(js *J, int kind, bool (*get)(js *J, jsv o, jsv name, jsv *v), bool (*set)(js *J, jsv o, jsv name, jsv v));
void js_gone(js *J, int kind, void (*gone)(js *J, void *data));   /* an object of that kind is collected */
jsv js_promise(js *J, int *settle);     /* and what js_settle wants (kept until then) */
void js_settle(js *J, int settle, bool good, jsv v);
