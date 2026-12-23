/*
 * Tinker's inside (apps/tinker) on the host: sums, words, lists, handlers,
 * what is said about mistakes, the project file there and back, the
 * programs that come with it; then thousands of damaged programs and
 * files, which may do nothing worse than be refused.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define ksnprintf snprintf
#define kvsnprintf vsnprintf
#include "apps/tinker/lang.h"
#include "apps/common/letters.h"
#include "apps/tinker/lang.c"
#include "apps/tinker/code.c"
#include "apps/tinker/words.c"
#include "apps/tinker/project.c"

static int live, checks, bad;
void *tl_get(size_t n) { live++; return malloc(n ? n : 1); }
void tl_free(void *p) { live--; free(p); }
static void p_changed(int id) { if (!tl_thing_there(id)) abort(); }

static char said[65536];
static int said_n, breaths, max_breaths = 1 << 30;
static val kept;
static void note(const char *s) { said_n += snprintf(said + said_n, sizeof said - (size_t)said_n, "%s;", s); if (said_n > 60000) said_n = 60000; }
void tl_do(const char *name, int id, val *a, int n, val *out)
{
    char b[4000], c[4200];
    (void)id;
    if (!strcmp(name, "print")) {
        int k = 0;
        for (int i = 0; i < n && k < 3000; i++)
            k += snprintf(c + k, 2000, "%s%s", i ? " " : "", (tl_show(a[i], b, 1500), b));
        note(c);
    } else if (p_do(name, a, n, out)) {
    } else if (!strcmp(name, "timer")) {
        *out = tl_num(breaths);
    } else if (!strcmp(name, "ask")) {
        *out = tl_str("42");
    } else if (!strcmp(name, "save")) {
        p_set(&kept, tl_tojson(a[1]));
    } else if (!strcmp(name, "load")) {
        if (kept.t == T_TEXT)
            tl_fromjson(kept.s->s, kept.s->n, out);
    } else if (!strcmp(name, "message") || !strcmp(name, "play")) {
        tl_show(a[0], b, sizeof b);
        snprintf(c, sizeof c, "%s:%s", name, b);
        note(c);
    }
}
bool tl_breathe(void) { return ++breaths < max_breaths; }
bool tl_app_get(const char *s, int n, val *out)
{
    *out = tl_is(s, n, "key") ? tl_str("a") : tl_num(tl_is(s, n, "width") ? P.w : 7);
    return true;
}
int tl_app_set(const char *s, int n, const val *v) { (void)v; return tl_is(s, n, "title") || tl_is(s, n, "page") ? 1 : -1; }

static struct tl_error err;
static bool go(const char *src)
{
    said_n = breaths = 0;
    said[0] = 0;
    if (!tl_compile(src, &err))
        return false;
    int r = tl_event(EV_MAIN, 0, NULL, &err);
    if (r == TL_FINE)
        r = tl_event(EV_START, 0, NULL, &err);
    return r == TL_FINE || r == TL_NONE;
}
static void check(bool ok, const char *what, const char *got)
{
    checks++;
    if (!ok) {
        bad++;
        printf("BAD: %s\n     got: %s\n", what, got);
    }
}
static void gives(const char *src, const char *want)
{
    char g[70000];
    bool ok = go(src);
    snprintf(g, sizeof g, ok ? "%s" : "%s line %d: %s", said, err.line, err.why);
    check(ok && !strcmp(said, want), src, g);
}
static void says(const char *src, int line, const char *why)
{
    char g[400];
    bool ok = go(src);
    snprintf(g, sizeof g, "%s, line %d: %s (wanted: line %d: %s)", ok ? "fine" : "wrong", err.line, err.why, line, why);
    check(!ok && err.line == line && strstr(err.why, why), src, g);
}

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    static char b[400000];
    b[fread(b, 1, sizeof b - 1, f)] = 0;
    fclose(f);
    return b;
}
static void play_all(int rounds)        /* every handler, some times over */
{
    int t = tl_event(EV_MAIN, 0, NULL, &err);
    if (t != TL_WRONG)
        t = tl_event(EV_START, 0, NULL, &err);
    for (int k = 0; k < rounds && t != TL_WRONG; k++)
        for (int i = 0; i < L.non && t != TL_WRONG; i++)
            if (L.on[i].ev != EV_MAIN && L.on[i].ev != EV_START)
                t = tl_start(L.on[i].func, L.on[i].thing, &err);
    for (int i = 0; i < tl_timers() && t != TL_WRONG; i++)
        t = tl_timer(i, &err);
}
static void all_gone(const char *what)
{
    tl_stop();
    p_empty();
    tl_drop(&kept);
    char b[80];
    int held = 0;
    for (struct tl_obj *o = tl_ring.next; o != &tl_ring; o = o->next)
        held++;
    snprintf(b, sizeof b, "%d values still held", held);
    check(!held, what, b);
    tl_free_all();
}

int main(int argc, char **argv)
{
    if (!p_start())
        return 1;
    P.w = 480, P.h = 320;
    /* sums */
    gives("print 0.1 + 0.2, 1/3*3, 2^10, 7 mod 3, -7 mod 3, 7 div 2, 10/4", "0.3 1 1024 1 2 3 2.5;");
    gives("print 1/3, 2/3, 1000000*1000000, 1000, 12345.678 * 1000", "0.3333333333 0.6666666667 1000000000000 1000 12345678;");
    gives("print sqrt(2), sin(30), cos(60), sin(90), cos(180), sin(-30), sin(45)", "1.4142135624 0.5 0.5 1 -1 -0.5 0.7071067812;");
    gives("print angle(1, 0), angle(0, 1), angle(-1, 0), angle(0, -1), angle(1, 1)", "0 90 180 270 45;");
    gives("print round(2.5), round(-2.5), round(3.14159, 2), round(1234, -2), floor(-1.5), ceiling(1.2), abs(-4), fixed(4.5, 2), fixed(3, 2)", "3 -3 3.14 1200 -2 2 4 4.50 3.00;");
    gives("print 2 + 3 * 4, (2 + 3) * 4, -2^2, 2^-1, 9^0.5, 5 - -3", "14 20 -4 0.5 3 8;");
    gives("print 9000000000000000 + 1, 0.000001 * 0.000001, 100 / 8, 1/7*7 = 1", "9000000000000001 0 12.5 true;");
    gives("print min(3, 1, 2), max([4, 9, 2]), sum([1.5, 2.5]), sign(-3)", "1 9 4 -1;");
    /* words */
    gives("name = \"Ann\"\nprint \"Hello {name}, {1 + 1}!\"\nprint \"a\" & 1 & true", "Hello Ann, 2!;a1true;");
    gives("print \"5\" + \"6\", \"5\" + \"a\", \"3\" * 2, \"plain \\{ and \\\\\"", "11 5a 6 plain { and \\;");
    gives("print upper(\"abc\"), length(\"four\"), part(\"Ninefold\", 1, 4), part(\"Ninefold\", -4), find(\"fold\", \"Ninefold\"), trim(\"  x \") & \"|\"", "ABC 4 Nine fold 5 x|;");
    gives("print replace(\"a cat, a cat\", \"cat\", \"dog\"), split(\"a,b,,c\", \",\"), split(\" one  two \"), join([1,2,3], \"-\"), \"abc\"[2], \"abc\"[-1]",
          "a dog, a dog [\"a\", \"b\", \"\", \"c\"] [\"one\", \"two\"] 1-2-3 b c;");
    gives("print \"abc\" = \"ABC\", \"abc\" < \"abd\", \"Ninefold\" contains \"FOLD\", \"x\" in \"xyz\", 5 = \"5\", nothing = \"\"", "true true true true true true;");
    gives("print starts_with(\"McTavish\", \"mc\"), code(\"A\"), letter(66), reverse(\"abc\"), number(\"x\") = nothing, number(\" 12.50 \")", "true 65 B cba true 12.5;");
    gives("p = [n: \"Al\"]\nprint \"best {p[\"n\"]} {upper(\"x\")}!\", \"say \\\"hi\\\"\"\nprint(\"a)\" & \"{\")\"}\")", "best Al X! say \"hi\";a));");
    gives("n = 0\nrepeat for ever\nn += 1\nif n = 3 then break\nend\nrepeat forever\nn += 1\nif n > 5 then break\nend\nprint n", "6;");
    /* every example the word list shows is right as it stands */
    {
        struct tl_error e;
        char b[900];
        static const char *const names[] = { "button1", "field1", "list1", "box1", "picture1", "slider1", "words1", "text1", "bar1",
            "ball", "bat", "brick", "cat", "mouse", "name_box", "age_box", "me_" };
        static const uint8_t kinds[] = { K_BUTTON, K_FIELD, K_LIST, K_BOX, K_PICTURE, K_SLIDER, K_WORDS, K_TEXT, K_BAR,
            K_OVAL, K_BOX, K_BOX, K_PICTURE, K_PICTURE, K_FIELD, K_FIELD, K_BOX };
        static const char before[] = "score=1\nb=1\na=1\ndx=1\ndy=1\nprices=[]\nname=1\nanswer=1\ntext=1\nnames=[]\ncats=[]\nscores=[]\nx=1\ny=1\nlist=[]\nn=1\ncards=[]\nperson=[]\npath=1\n";
        p_empty();
        for (int i = 0; i < 17; i++) {
            int id = p_new_thing(kinds[i], 10, 10);
            ksnprintf(P.t[id].name, TL_NAME, "%s", names[i]);
        }
        for (int i = 0; i < tl_nwords + (int)(sizeof tl_grammar / sizeof *tl_grammar); i++) {
            const char *how = i < tl_nwords ? tl_words[i].how : tl_grammar[i - tl_nwords].how;
            char h[200];
            ksnprintf(h, sizeof h, !strncmp(how, "for each", 8) && !strstr(how, "end") ? "%s\nend" : "%s", how);
            how = h;
            bool whole = !strncmp(how, "on ", 3) || !strncmp(how, "to ", 3) || !strncmp(how, "every ", 6) || !strncmp(how, "menu ", 5);
            ksnprintf(b, sizeof b, whole ? "%s\n%s" : "%s\non start\n%s\nend\n",
                      before, how);
            checks++;
            bool good = tl_compile(b, &e);
            if (!good) {                /* a value on its own */
                tl_stop();
                ksnprintf(b, sizeof b, "%s\nzz = %s\n", before, how);
                good = tl_compile(b, &e);
            }
            if (!good) {
                bad++;
                printf("BAD example: %s\n  line %d: %s\n", how, e.line, e.why);
            }
            tl_stop();
        }
        p_empty();
    }
    /* lists */
    gives("a = [3, 1, 2]\nadd 9 to a\nprint a, length(a), a[1], a[-1], sort(a), reverse(a)\ndelete a[1]\nprint a\na[1] = 7\na[4] = 8\nprint a",
          "[3, 1, 2, 9] 4 3 9 [1, 2, 3, 9] [9, 2, 1, 3];[1, 2, 9];[7, 2, 9, 8];");
    gives("p = [name: \"Ann\", age: 30]\nprint p.name, p[\"age\"], names(p), has(p, \"age\"), has(p, \"x\"), p\np.town = \"Leith\"\np.age += 1\nprint p", 
          "Ann 30 [\"name\", \"age\"] true false [name: \"Ann\", age: 30];[name: \"Ann\", age: 31, town: \"Leith\"];");
    gives("l = [[n: \"b\", s: 2], [n: \"a\", s: 5], [n: \"c\", s: 1]]\nfor each x in sort(l, \"s\")\n  print x.n\nend\nl[1].s = 99\nprint l[1].s", "c;b;a;99;");
    gives("a = [1, 2]\nb = a\nc = copy(a)\nadd 3 to b\nprint a, c, a + c\ninsert a, 1, 0\nprint a, 2 in a, find(3, a), [] = [], [1,2] = [1,2]", "[1, 2, 3] [1, 2] [1, 2, 3, 1, 2];[0, 1, 2, 3] true 4 true true;");
    gives("s = split(\"b a c\")\ns = sort(s)\nfor each x in s\n print x\nend\nfor each c in \"hi\"\n print c\nend", "a;b;c;h;i;");
    gives("d = from_json(\"[1, true, null]\")\nprint d, to_json([a: 1, b: [2, \"x\"]])\nprint from_json(\"nonsense\") = nothing", "[1, true, nothing] {\"a\":1,\"b\":[2,\"x\"]};true;");
    gives("x = [1,\n  2, -- two\n  3]\nprint x", "[1, 2, 3];");
    /* going round */
    gives("for i = 1 to 3\n print i\nend\nfor i = 10 to 1 step -4\n print i\nend", "1;2;3;10;6;2;");
    gives("n = 0\nrepeat 3 times\n n += 1\nend\nprint n\nrepeat while n < 6\n n += 1\nend\nprint n\nrepeat until n = 10\n n += 1\nend\nprint n\nwhile n > 8\n n -= 1\nend\nprint n", "3;6;10;8;");
    gives("n = 0\nrepeat\n n += 1\n if n = 3 then continue\n if n > 5 then break\n print n\nend", "1;2;4;5;");
    gives("for i = 1 to 3\n for j = 1 to 3\n  if j = 2 then continue\n  if i = 3 then break\n  print i * 10 + j\n end\nend", "11;13;21;23;");
    gives("for i = 1 to 0\n print \"no\"\nend\nrepeat 0 times\n print \"no\"\nend\nfor each x in []\n print \"no\"\nend\nprint \"yes\"", "yes;");
    /* choosing */
    gives("x = 5\nif x > 3 then print \"big\" else print \"small\"\nif x = 1\n print 1\nelse if x = 5\n print \"five\"\nelse\n print \"other\"\nend\nif x < 3 then\n print \"no\"\nend if", "big;five;");
    gives("if true and not false or false then print \"ok\"\nprint 1 = 1 and 2 = 3, 0 or 5, not 0\nif x is nothing then print \"none\"\nx = 1\nif x is not 2 then print \"not two\"", "ok;false true true;none;not two;");
    gives("if false then print 1 else if true then print 2 else print 3\nprint 4", "2;4;");
    /* commands of one's own */
    gives("to double n\n return n * 2\nend\nto greet who, how\n print how & \" \" & who\nend\nprint double(4)\ngreet \"Ann\", \"Hi\"\ngreet(\"Bob\", \"Yo\")\nprint double(double(2)) + 1", "8;Hi Ann;Yo Bob;9;");
    gives("to fact n\n if n < 2 then return 1\n return n * fact(n - 1)\nend\nto fib(n)\n if n < 2 then return n\n return fib(n - 1) + fib(n - 2)\nend\nprint fact(15), fib(15)", "1307674368000 610;");
    gives("to deep n\n if n = 0 then return 0\n return 1 + deep(n - 1)\nend\nprint deep(1500)", "1500;");
    gives("to f\n local a = 5, b\n b = a + g\n g = 9\n return b\nend\ng = 1\nprint f(), g", "6 9;");
    gives("print later(3)\nto later x\n return x + 1\nend\nprint \"end\"", "4;end;");
    gives("total = 0\non start\n print total + 1\nend\ntotal = 5", "6;");
    /* colours, names */
    gives("print red, rgb(255, 128, 0), #ff8000", "red #ff8000 #ff8000;");
    gives("save \"x\", [1, [a: \"b\"]]\nprint load(\"x\")", "[1, [a: \"b\"]];");
    gives("print shuffle([1]), random([7]), random(3, 3)\nr = random(1, 6)\nif r >= 1 and r <= 6 then print \"ok\"\nprint length(shuffle([1,2,3,4]))", "[1] 7 3;ok;4;");
    /* mistakes */
    says("scor = 1\nprint score", 2, "Did you mean scor?");
    says("mesage \"hi\"", 1, "Did you mean message?");
    says("print \"hi {b\nprint 1", 1, "closing \"");
    says("print \"hi", 1, "closing \"");
    says("if 1 = 1 then\n print 1", 1, "The \"end\" for this \"if\" is missing.");
    says("print 1\nend", 2, "nothing for this \"end\"");
    says("x = 5 +", 1, "missing at the end");
    says("\n\nx = 1 / 0", 3, "divided by zero");
    says("x = \"abc\" * 2", 1, "I need a number here, but this is \"abc\".");
    says("a = [1, 2]\nprint a[3]", 2, "2 items, so it has no item 3");
    says("to f\n f()\nend\nf", 2, "never ends");
    says("print random", 1, "random");
    says("print now", 1, "now()");
    says("print length()", 1, "length needs 1 value");
    says("on click nosuch\nend", 1, "no thing called \"nosuch\"");
    says("on clik\nend", 1, "I don't know when \"clik\" happens");
    says("on start\nend\non start\nend", 3, "the other is on line 1");
    says("for i = 1 to 5\n on click\nend", 2, "inside something else");
    says("x.y = 5", 1, "I don't know \"x\"");
    says("break", 1, "only makes sense");
    says("mouse_x = 5", 1, "not changed");
    says("if = 3", 1, "expected a value");
    says("print \"a {b\"", 1, "}");
    says("x = 3 4", 1, "didn't expect 4");
    max_breaths = 50;
    check(!go("repeat\nend"), "a loop without an end can be stopped", "it ended");
    max_breaths = 1 << 30;

    /* things */
    int b = p_new_thing(K_BUTTON, 10, 20), f = p_new_thing(K_FIELD, 50, 50), l = p_new_thing(K_LIST, 5, 5), s = p_new_thing(K_SLIDER, 0, 0), o = p_new_thing(K_OVAL, 0, 0);
    check(b == 1 && f == 2 && l == 3 && s == 4 && o == 5, "five things", "");
    gives("button1.x += 5.5\nprint button1.x, button1.right, button1.text, button1\nfield1.text = \"12\"\nprint field1.text + 1\nlist1.items = [\"red\", \"green\"]\nlist1.value = 2\nprint list1.text, list1.items\nlist1.text = \"red\"\nprint list1.value",
          "15.5 115.5 Button button1;13;green [\"red\", \"green\"];1;");
    gives("slider1.value = 500\nprint slider1.value\nslider1.max = 1000\nslider1.value = 500\nprint slider1.value\nbutton1.colour = red\nprint button1.colour, button1.visible\nbutton1.speed = 4\nbutton1.speed *= 2\nprint button1.speed",
          "100;500;#d83030 true;8;");
    gives("on start\n repeat 3 times\n  b = make(oval1)\n  b.x = length(copies(oval1)) * 100\n  b.n = 1\n end\n for each c in oval1\n  c.y = 5\n end\n print length(copies(oval1)), touching(b, oval1), b.name\n delete b\n print length(copies(oval1)), b\nend",
          "3 false oval1;2 (deleted);");
    says("button1 = 5", 1, "button1 is one of your things");
    says("print button1.nosuch", 1, "button1 has no nosuch");
    says("button1.colour = \"blu\"", 1, "I don't know the colour \"blu\"");
    says("b = make(button1)\ndelete b\nb.x = 1", 3, "has been deleted");
    check(tl_compile("on click button1\n print me.name, \"clicked\"\nend\non key \"a\"\n print \"A\"\nend\non key\n print \"any\"\nend\non choose \"New\"\n print \"new\"\nend\nevery 0.5 seconds\n print \"t\"\nend\nmenu \"Game\", \"New/N\", \"-\", \"Stop\"", &err), "handlers", err.why);
    said_n = 0;
    tl_event(EV_CLICK, b, NULL, &err);
    tl_event(EV_KEY, 0, "a", &err);
    tl_event(EV_KEY, 0, "b", &err);
    tl_event(EV_CHOOSE, 0, "New", &err);
    tl_timer(0, &err);
    check(!strcmp(said, "button1 clicked;A;any;new;t;"), "handlers run", said);
    check(tl_has(EV_CLICK, b) && !tl_has(EV_CLICK, f) && tl_timer_ms(0) == 500 && tl_menus() == 1 && !strcmp(tl_menu(0, 1), "New/N") && !tl_menu(0, 4), "what there is", "");

    /* the file */
    p_new_pic("cat", 16, 16);
    P.pic[0].px[17] = 9;
    ksnprintf(P.title, sizeof P.title, "My \"App\"");
    p_code_set("print 1", 7);           /* (its last letter is the file's last) */
    p_text(&P.t[f], "two\nlines \"q\"");
    int n = p_save(NULL, 0);
    char *a1 = malloc((size_t)n + 1), *a2 = malloc((size_t)n + 1);
    a1[n] = 'x';
    check(p_save(a1, n) == n && a1[n - 1] == '1' && a1[n] == 'x', "saving all of it", "");
    a1[n] = 0;
    const char *w = p_load(a1);
    check(!w, "loading", w ? w : "");
    int m = p_save(NULL, 0);
    check(m == n && p_save(a2, n) == n && !strcmp(P.code, "print 1") && !memcmp(a1, a2, (size_t)n), "the same there and back", "different");
    all_gone("nothing is left behind");

    /* the programs that come with it, and speed */
    srand(argc > 2 ? (unsigned)atoi(argv[2]) : 1);
    int rounds = argc > 1 ? atoi(argv[1]) : 3000;
    clock_t t0 = clock();
    go("n = 0\nfor i = 1 to 1000000\n n = n + i mod 7\nend\nprint n");
    printf("test_tinker: a million turns in %.2f s\n", (double)(clock() - t0) / CLOCKS_PER_SEC);
    check(!strcmp(said, "2999998;"), "a million turns", said);
    char *src = malloc(400000);
    for (int i = 3; i < argc; i++) {
        char *file = slurp(argv[i]);
        snprintf(src, 400000, "%s", file);
        w = p_load(src);
        check(!w, argv[i], w ? w : "");
        bool ok = tl_compile(P.code, &err);
        char g[260];
        snprintf(g, sizeof g, "line %d: %s", err.line, err.why);
        check(ok, argv[i], g);
        if (!ok)
            continue;
        max_breaths = 3000;
        breaths = said_n = 0;
        err.why[0] = 0;
        play_all(20);
        snprintf(g, sizeof g, "line %d: %s", err.line, err.why);
        check(!err.why[0], argv[i], g);
        all_gone(argv[i]);
    }
    /* damage */
    static const char *const bits[] = { "end\n", "if ", " then ", "(", ")", "[", "]", "\"", "{", "}", "\n", "repeat ", "for i = ", " to ", "on click ", "to f ", "=", "+", "f(", ".", "x", "9", "-", "return ",
        "delete ", "add ", "local x", "make(button1)", "each ", " in ", "button1", "print ", "f\n", "break\n", ",", "^", "&", "else ", "sort(", "copies(button1)", "nothing" };
    int ran = 0;
    p_new_thing(K_BUTTON, 1, 1);
    check(tl_compile("x = [1, 2]\nto f a\n if a > 3 then return 1\n return f(a + 1) & \"{a}\"\nend\non click button1\n for each b in x\n  button1.x = b\n  print b, f(1)\n end\nend\nrepeat 2 times\n add x[1] to x\nend\n", &err), "the program to damage", err.why);
    p_empty();
    for (int k = 0; k < rounds; k++) {
        const char *base = "x = [1, 2]\nto f a\n if a > 3 then return 1\n return f(a + 1) & \"{a}\"\nend\non click button1\n for each b in x\n  button1.x = b\n  print b, f(1)\n end\nend\nrepeat 2 times\n add x[1] to x\nend\n";
        if (argc > 3 && k % 3) {
            p_load(slurp(argv[3 + k % (argc - 3)]));
            base = P.code;
        }
        int len = snprintf(src, 200000, "%s", base);
        for (int e = 1 + rand() % 4; e; e--) {
            int at = rand() % (len + 1);
            if (rand() % 2 && len > 1) {
                int cut = rand() % 12 + 1;
                cut = at + cut > len ? len - at : cut;
                memmove(src + at, src + at + cut, (size_t)(len - at - cut + 1));
                len -= cut;
            } else {
                const char *x = bits[rand() % (int)(sizeof bits / sizeof *bits)];
                int xn = (int)strlen(x);
                memmove(src + at + xn, src + at, (size_t)(len - at + 1));
                memcpy(src + at, x, (size_t)xn);
                len += xn;
            }
        }
        if (!P.n)
            p_new_thing(K_BUTTON, 1, 1);
        max_breaths = 60;
        breaths = said_n = 0;
        if (tl_compile(src, &err)) {
            ran++;
            play_all(1);
        } else if (getenv("SHOW") ? (printf("%d %s\n", err.line, err.why), 0) : 0) {
        } else if (err.line < 1 || !err.why[0]) {
            check(false, "a mistake without a line", src);
        }
        tl_drop(&kept);
        tl_stop();
        p_empty();
        tl_free_all();
    }
    for (int k = 0; k < rounds; k++) {
        memcpy(src, a1, (size_t)n + 1);
        for (int e = 1 + rand() % 6; e; e--)
            src[8 + rand() % (n - 8)] = (char)(rand() % 3 ? 32 + rand() % 95 : rand() % 255 + 1);
        if (!p_load(src))
            p_save(NULL, 0);
        p_empty();
        tl_free_all();
    }
    tl_stop();
    tl_free(P.t);
    tl_free(P.order);
    if (P.code)
        tl_free(P.code);
    free(src);
    free(a1);
    free(a2);
    char g[60];
    snprintf(g, sizeof g, "%d", live);
    check(!live, "all memory given back", g);
    printf("test_tinker: %d checks, %d wrong; %d of %d damaged programs ran\n", checks, bad, ran, rounds);
    return bad != 0;
}
