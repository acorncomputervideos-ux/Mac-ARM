/* Web Browser's JavaScript, in one piece: see js.h. */
#include <stdarg.h>
#ifdef JS_HOST
#include <string.h>
#else
#include <stddef.h>
void *memcpy(void *, const void *, size_t), *memmove(void *, const void *, size_t), *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t), strcmp(const char *, const char *);
size_t strlen(const char *);
#endif
#include "js.h"
#include "jsnum.h"

static const char *strchr_(const char *s, char c)
{
    for (; *s; s++)
        if (*s == c)
            return s;
    return NULL;
}
#include "jscore.c"
#include "jsparse.c"
#include "jsrun.c"
#include "jsre.c"
#include "jslib.c"
#include "jslib2.c"
#include "jsprelude.h"

js *js_new(void *m, size_t size)
{
    js *J = m;
    size_t fixed = (sizeof *J + 15) & ~(size_t)15;
    if (size < 2u << 20)
        return NULL;
    zero(J, sizeof *J);
    uint8_t *p = (uint8_t *)m + fixed, *end = (uint8_t *)m + size;
#define TAKE(x, n) do { J->x = (void *)p; zero(p, (n) * sizeof *J->x); p += ((n) * sizeof *J->x + 15) & ~(size_t)15; } while (0)
    TAKE(stack, STACK_MAX);
    TAKE(frames, FRAMES);
    TAKE(keep, KEEP_MAX);
    TAKE(marks, MARKS);
    J->npages = (uint32_t)((size_t)(end - p) / (PAGE + sizeof *J->pages)) - 1;
    TAKE(pages, J->npages);
    J->base = (uint8_t *)(((uintptr_t)p + PAGE - 1) & ~(uintptr_t)(PAGE - 1));
    while (J->base + (size_t)J->npages * PAGE > end)
        J->npages--;
    J->sp = J->stack, J->stack_end = J->stack + STACK_MAX - 64;
    for (uint32_t i = KEEP_MAX - 1; i; i--)
        J->keep[i] = (uint64_t)JS_T_RAW << 48 | J->keep_free, J->keep_free = i;
    J->thrown = J->left = J->newt = JS_UNDEF;
    J->next_gc = 2u << 20, J->c_max = 100 * 1024, J->seed = 0x9e3779b97f4a7c15ull;
    J->name[A_empty] = STR_V(new_str(J, 0));
    J->name[A_empty] = atom16(J, NULL, 0, PTR(J->name[A_empty]));
    static const char *const names[] = {
#define X(n) #n,
        NAMES(X)
#undef X
    };
    for (int i = 0; i < A_empty; i++)
        J->name[i] = atom(J, names[i]);
    library(J);
    if (run_source(J, jsprelude, (int)sizeof jsprelude - 1, "library") == JS_THROWN)
        js_report_error(J);
    return J;
}
void js_stack(js *J, size_t n) { J->c_max = n; }
void js_limits(js *J, uint64_t (*clock)(void), int ms) { J->clock = clock, J->ms = ms; }
void js_report(js *J, void (*say_)(void *, const char *, int), void *ctx) { J->say = say_, J->say_ctx = ctx; }
void js_host(js *J, void *h) { J->host = h; }
void *js_host_of(js *J) { return J->host; }
void js_set_date(js *J, double (*ms)(void), int east) { J->date = ms, J->east = east; }
void js_set_random(js *J, uint64_t s) { J->seed ^= s * 0xd1342543de82ef95ull | 1; }
bool js_stuck(const js *J) { return J->stuck || J->halt; }
size_t js_used(const js *J) { return J->used; }
bool js_eval(js *J, const char *src, int n, const char *name)
{
    bool first = enter_js(J, (uint8_t *)__builtin_frame_address(0) + 256);
    jsv r = run_source(J, src, n, name);
    if (r == JS_THROWN)
        js_report_error(J);
    leave_js(J, first);
    return r != JS_THROWN;
}
jsv js_proto(js *J, jsv parent, const char *name, js_native make)
{
    struct obj *p = new_obj(J, O_PLAIN, IS_OBJ(parent) ? OBJ(parent) : J->proto[PR_object]);
    struct obj *c = ctor(J, name, make ? make : n_no_make, 0, p);
    if (IS_OBJ(parent)) {
        struct prop *q = own(OBJ(parent), J->name[A_constructor]);
        if (q && IS_OBJ(q->v))
            c->proto = OBJ(q->v);
    }
    tag(J, p, name);
    return OBJ_V(p);
}
