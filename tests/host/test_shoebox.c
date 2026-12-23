/*
 * Shoebox's inside (apps/shoebox/core.c, script.c) on the host: scripts and
 * what they should do, mistakes and what is said about them, the file there
 * and back, moving cards about, editing text; then thousands of damaged
 * files and scripts, which may do nothing worse than fail.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/shoebox/core.c"
#include "apps/shoebox/script.c"

static int live, checks, bad;
void *sb_get(size_t n) { live++; return malloc(n); }
void sb_free(void *p) { live--; free(p); }

static char said[8192];
static int said_n, breaths, max_breaths = 1 << 30, changes;
static void note(const char *k, const char *s)
{
    said_n += snprintf(said + said_n, sizeof said - (size_t)said_n, "%s%s;", k, s);
    if (said_n > 8000)
        said_n = 8000;
}
static struct sb_box box;
static const char *answers;
static void h_go(int c, const char *e)
{
    char t[300];
    snprintf(t, sizeof t, "%d%s%s", c, *e ? " " : "", e);
    note("go ", t);
}
static void h_changed(int i) { changes += i >= 0 && i < box.nthings; if (i >= box.nthings) abort(); }
static bool h_play(const char *s) { note("play ", s); return strcmp(s, "nosuch") != 0; }
static void h_say(const char *s) { note("say ", s); }
static bool h_tell(const char *s) { note("", s); return true; }
static bool h_ask(const char *q, char *a, int cap)
{
    note("ask ", q);
    if (!answers)
        return false;
    if (*answers)
        snprintf(a, (size_t)cap, "%s", answers);
    return true;
}
static int h_choose(const char *q, const char *const *of, int n) { note("choose ", q); return answers ? n - 1 : -1; (void)of; }
static bool h_wait(int ms)
{
    char t[20];
    snprintf(t, sizeof t, "%d", ms);
    note("wait ", t);
    return true;
}
static bool h_breathe(void) { return ++breaths < max_breaths; }
static void h_look(int w, char *o, int cap) { snprintf(o, (size_t)cap, "%s", (const char *[]){ "10:30", "Monday", "12345", "77", "88" }[w]); }
static const struct sb_host host = { h_go, h_changed, h_play, h_say, h_tell, h_ask, h_choose, h_wait, h_breathe, h_look };

static void ok(bool c, const char *what, const char *got)
{
    checks++;
    if (!c)
        bad++, printf("  FAILED: %s: %s\n", what, got);
}
static int add(int card, int kind, const char *name, const char *text, const char *script)
{
    int i = sb_add_thing(&box, card, kind, 100, 100);
    sb_name(box.thing[i].name, name, (int)strlen(name));
    sb_set(&box.thing[i].text, text, -1);
    sb_set(&box.thing[i].script, script, -1);
    return i;
}
static void fresh(void)
{
    sb_new(&box);
    sb_add_card(&box, 1);
    sb_add_card(&box, 2);
    strcpy(box.card[2].name, "The Pond");
    strcpy(box.card[3].name, "End");
    add(1, SB_BUTTON, "", "Go", "");
    add(1, SB_FIELD, "Score", "10", NULL);
    add(1, SB_PICTURE, "Duck", "duck", NULL);
    add(0, SB_LABEL, "Title", "Hello there", NULL);
    sb_set(&box.card[0].script, "on greet\n  tell \"box\"\nend\non jump\ntell \"boxjump\"\nend", -1);
    sb_set(&box.card[1].script, "on jump\n  tell \"card\" && me2\nend\n", -1);
}
/* A script of the first button's; what it should do, or "!line message" */
static void run(const char *script, const char *want)
{
    struct sb_run r = { 0 };
    char got[8400];
    fresh();
    sb_forget();
    sb_set(&box.thing[0].script, script, -1);
    said_n = 0;
    said[0] = 0;
    int how = sb_event(&box, &host, 0, "click", NULL, &r);
    if (how == SB_WRONG)
        snprintf(got, sizeof got, "%s!%d %s", said, r.error_line, r.error);
    else
        snprintf(got, sizeof got, "%s%s", said, how == SB_STOPPED ? "stopped" : how == SB_NONE ? "none" : "");
    checks++;
    if (strcmp(got, want))
        bad++, printf("  FAILED: %s\n    wanted %s\n    got    %s\n", script, want, got);
}
static void ex(const char *e, const char *want)        /* an expression */
{
    char s[600], w[600];
    snprintf(s, sizeof s, "tell %s", e);
    snprintf(w, sizeof w, want[0] == '!' ? "!1 %s" : "%s;", want + (want[0] == '!'));
    run(s, w);
}

static void scripts(void)
{
    ex("1 + 2 * 3", "7"); ex("(1 + 2) * 3", "9"); ex("7 / 2", "3.5"); ex("1 / 3", "0.3333"); ex("-7 mod 3", "-1");
    ex("0.1 + 0.2", "0.3"); ex("2.50 * 4", "10"); ex("-0.5", "-0.5"); ex("- 3 - -3", "0"); ex("10 - 2 - 3", "5");
    ex("1000000 * 1000000", "1000000000000"); ex("9999999999 * 9999999999", "!That number is too big."); ex("5 / 0", "!I can't divide by nothing.");
    ex("99999999999999999999", "!The number 99999999999999999999 is too big, or odd.");
    ex("\"a\" & \"b\" && \"c\"", "ab c"); ex("\"n\" & 1 + 1", "n2"); ex("\"a\" + 1", "!\"a\" isn't a number."); ex("\"\" + 1", "1");
    ex("3 > 2", "true"); ex("\"10\" > \"9\"", "true"); ex("\"abc\" = \"ABC\"", "true"); ex("\"abc\" < \"abd\"", "true"); ex("2 >= 2 and 1 <> 2", "true");
    ex("not 1 = 2", "true"); ex("1 is not 2", "true"); ex("1 is 1 or \"x\" is \"y\"", "true"); ex("\"goose\" contains \"OOS\"", "true");
    ex("1 and true", "!\"1\" is neither true nor false."); ex("true", "true"); ex("pond", "pond"); ex("the time && the date", "10:30 Monday");
    ex("length(\"four\")", "4"); ex("length of \"four\"", "4"); ex("upper(\"aBc\") & lower(\"XyZ\")", "ABCxyz"); ex("round(2.5) & round(-2.5) & round(2.4)", "3-32");
    ex("abs(-4.2)", "4.2"); ex("root(2)", "1.4142"); ex("root(144)", "12"); ex("root(-1)", "!I can't take the root of -1."); ex("min(4, 2, 3) & max(4, 2, 3)", "24");
    ex("words(\"one two  three\")", "3"); ex("word 2 of \"one two  three\"", "two"); ex("word -1 of \"one two  three\"", "three"); ex("word 9 of \"one\"", "");
    ex("item 2 of \"a, b,c\"", "b"); ex("items(\"a, b,c\")", "3"); ex("item 2 of \"a,,c\"", ""); ex("character 2 of \"xyz\"", "y"); ex("char 1 of word 2 of \"ab cd\"", "c");
    ex("lines(\"a\" & newline & \"b\")", "2"); ex("line 2 of (\"a\" & newline & \"b\")", "b"); ex("text of \"Score\" + 5", "15"); ex("text \"Score\"", "10");
    ex("the text of \"Title\"", "Hello there"); ex("x of \"Duck\" && y of \"Duck\"", "164 164"); ex("colour of me", "#e4e4ec"); ex("card & cards", "13");
    ex("exists(\"Duck\") && exists(\"Goose\")", "true false"); ex("touching(\"Duck\", \"Score\")", "true"); ex("shown(\"Duck\")", "true"); ex("mousex + mousey", "165");
    ex("text of \"Goose\"", "!There is nothing called \"Goose\" on this card."); ex("(1 + 2", "!A closing ) is missing."); ex("\"abc", "!The closing \" is missing.");
    ex("1 +", "!Something is missing at the end of the line."); run("tell 1 2", "1;!1 I don't understand 2 here."); ex("into", "!I didn't expect the word into here.");
    ex("quote & \"hi\" & quote", "\"hi\""); ex("round", "round"); ex("word", "word");

    run("put 5 into x\nadd 3 to x\nsubtract 1.5 from x\ntell x", "6.5;");
    run("add 1 to n\nadd 1 to n\ntell n", "2;");
    run("put \"b\" into x\nput \"a\" before x\nput \"c\" after x\ntell x", "abc;");
    run("add 5 to text of \"Score\"\ntell text of \"Score\"", "15;");
    run("add 5 to \"Score\"\nset the text of \"Title\" to \"Bye\"\ntell text of \"Score\" && text of \"title\"", "15 Bye;");
    run("move \"Duck\" to 50, 60\nmove \"Duck\" by -10, 5\ntell x of \"Duck\" && y of \"Duck\"", "40 65;");
    run("set x of me to 300\nset width of me to 10\ntell x of me && width of me", "300 10;");
    run("set colour of me to red\nset ink of me to \"#123456\"\ntell colour of me && ink of me", "#d8342c #123456;");
    run("set colour of me to mud", "!1 I don't know the colour \"mud\". Try red, sky or #ff8000.");
    run("hide me\ntell shown(me)\nshow me\ntell shown(me)", "false;true;");
    run("if 1 = 1 then tell yes", "yes;"); run("if 1 = 2 then tell yes else tell no", "no;"); run("if 1 = 1 then tell yes else tell no\ntell on2", "yes;on2;");
    run("if 1 = 2 then\n tell a\nelse if 2 = 2 then\n tell b\nelse\n tell c\nend if\ntell d", "b;d;");
    run("if 1 = 1 then\n tell a\nelse if 2 = 2 then\n tell b\nelse\n tell c\nend\ntell d", "a;d;");
    run("if 1 = 2 then\n if 1 = 1 then\n  tell x\n else\n  tell y\n end\n repeat 3\n end\nelse\n tell c\nend\ntell d", "c;d;");
    run("if 1 = 2 then\n tell a\nend\ntell d", "d;");
    run("repeat 3\n tell a\nend\ntell b", "a;a;a;b;"); run("repeat 0 times\n tell a\nend\ntell b", "b;");
    run("repeat with i = 1 to 4\n if i = 3 then exit repeat\n tell i\nend repeat\ntell done", "1;2;done;");
    run("repeat with i from 2 to 3\n repeat with j = 1 to 2\n  tell i & j\n end\nend", "21;22;31;32;");
    run("put 0 into n\nrepeat while n < 3\n add 1 to n\nend\ntell n\nrepeat until n = 6\n add 1 to n\nend\ntell n", "3;6;");
    run("repeat\n add 1 to n\n if n = 5 then\n  exit repeat\n end\nend\ntell n", "5;");
    run("repeat 3\n if 1 = 1 then\n  tell a\n  exit repeat\n else\n  tell b\n end\nend\ntell c", "a;c;");
    run("on click\n do hop\n tell b\nend\non hop\n tell a\nend", "a;b;"); run("do greet", "box;"); run("do jump", "card me2;");
    run("do fly", "!1 There is no \"on fly\" here, on the card or in the box's script."); run("on click\ndo click\nend", "!2 click does itself, over and over.");
    run("on open\n tell a\nend", "none"); run("", "none"); run("-- nothing\n", ""); run("tell a -- so\nstop\ntell b", "a;stopped");
    run("go next\ngo to \"the pond\"\ngo last with wipe\ngo next\ngo previous\ngo card 2\ngo back", "go 2;go 2;go 3 wipe;go 1;go 3;go 2;go 3;");
    run("go to card \"End\"\ngo first\ngo back card", "go 3;go 1;go 3;"); run("go to Mars", "!1 There is no card called \"Mars\".");
    run("play \"ding\"\nsay \"hi\" && 2\nwait 1.5\nwait 2 seconds\nwait 30 ticks", "play ding;say hi 2;wait 1500;wait 2000;wait 500;");
    run("play nosuch", "play nosuch;!1 There is no sound called \"nosuch\".");
    answers = "Ada";
    run("ask \"Who?\"\ntell \"Hi\" && answer", "ask Who?;Hi Ada;"); run("choose \"Way?\", \"Left\", \"Right\"\ntell answer", "choose Way?;Right;");
    answers = "";
    run("ask \"Who?\" with \"Bob\"\ntell answer", "ask Who?;Bob;");
    answers = NULL;
    run("ask \"Who?\"\ntell x", "ask Who?;stopped"); run("choose \"Way?\"", "!1 choose needs things to choose from: choose \"Which way?\", \"Left\", \"Right\".");
    run("x = 5", "!1 To give something a value, write: put 5 into x"); run("frob 5", "!1 I don't know how to \"frob\"."); run("tell a\nput 5 onto x", "a;!2 I expected the word into here.");
    run("repeat 3\ntell a", "a;!2 An end is missing."); run("if 1 = 1 then\ntell a", "a;!2 An end is missing."); run("end", "!1 This end has nothing to go with.");
    run("tell a\nelse\ntell b", "a;!2 This else has nothing to go with."); run("put 5 into card", "!1 I can't put anything into card.");
    run("put 5 into of", "!1 I can't put anything into of."); run("repeat with of = 1 to 2\nend", "!1 repeat with needs a name: repeat with i = 1 to 10.");
    run("ON CLICK\r\n  TELL \"x\"\r\nEND\r\n", "x;"); run("repeat 2\n repeat 2\n  tell a\n end\nelse\nend", "a;a;!5 This else has no if.");
    max_breaths = breaths + 50;
    run("repeat\nend", "stopped"); run("repeat forever\nput a after b\nend", "stopped");
    max_breaths = 1 << 30;
    run("put \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\" into a\nrepeat 20\n put a & a into a\nend\ntell length(a)", "30000;");
    run("put 1 into a\nrepeat 200\n put a & a & a & a into b\n put 1 into c\nend\ntell b", "1111;");

    struct sb_run r;
    static const struct { const char *s; int line; } chk[] = {
        { "on click\nend", 0 }, { "", 0 }, { "tell a\nif a then\nelse\nend", 0 }, { "repeat\nif a then b\nend", 2 }, { "on click\ntell a", 2 }, { "end", 1 },
        { "on click\non open\nend", 2 }, { "if a tell b", 1 }, { "if a then tell b", 0 }, { "repeat\nelse\nend", 2 }, { "tell \"a", 1 }, { "-- x\n\non a\nrepeat 3\nend\nend", 0 },
    };
    for (size_t i = 0; i < sizeof chk / sizeof chk[0]; i++) {
        memset(&r, 0, sizeof r);
        bool good = sb_check(chk[i].s, &r);
        if (good != !chk[i].line || r.error_line != chk[i].line)
            printf("  line %d\n", r.error_line);
        ok(good == !chk[i].line && r.error_line == chk[i].line, chk[i].s, r.error);
    }
    fresh();
    sb_set(&box.thing[0].script, "on tick\nend", -1);
    ok(sb_has(&box, 0, "tick") && !sb_has(&box, 0, "click") && sb_has(&box, -1, "greet") && !sb_has(&box, -1, "key"), "sb_has", "");
    said_n = 0;
    ok(sb_event(&box, &host, -1, "greet", NULL, &r) == SB_RAN && !strcmp(said, "box;"), "the box's script", said);
    sb_set(&box.card[1].script, "on key\ntell key\nend", -1);
    said_n = 0;
    ok(sb_event(&box, &host, -1, "key", "q", &r) == SB_RAN && !strcmp(said, "q;"), "a key", said);
}

static bool same_box(const struct sb_box *a, const struct sb_box *b)
{
    static char x[400000], y[400000];
    int n = sb_save(a, x, sizeof x), m = sb_save(b, y, sizeof y);
    return n == m && n < (int)sizeof x && !memcmp(x, y, (size_t)n);
}
static void leaving(void)
{
    struct sb_run r = { 0 };
    fresh();
    sb_forget();
    sb_set(&box.card[1].script, "on close\n  tell \"bye\"\n  go last\nend", -1);
    sb_set(&box.card[0].script, "on close\n  tell \"left \" & card\nend", -1);
    sb_set(&box.thing[0].script, "go next with wipe\ngo last", -1);
    said_n = 0;
    ok(sb_event(&box, &host, 0, "click", NULL, &r) == SB_RAN && !strcmp(said, "bye;go 3;go 2 wipe;left 2;go 3;"), "leaving a card", said);
    sb_left(1);
    sb_set(&box.thing[0].script, "go back", -1);
    said_n = 0;
    ok(sb_event(&box, &host, 0, "click", NULL, &r) == SB_RAN && !strcmp(said, "left 3;go 1;"), "going back", said);
}

static void files(void)
{
    static char f[400000];
    static struct sb_box two;
    fresh();
    sb_set(&box.thing[1].text, "two\nlines, a \\ and \xa5 more\\n", -1);
    box.thing[2].hidden = true;
    box.thing[2].x = -40;
    int n = sb_save(&box, f, sizeof f);
    ok(n == sb_save(&box, NULL, 0), "the length alone", "");
    const char *e = sb_load(&two, f, n);
    ok(!e && same_box(&box, &two) && !strcmp(two.thing[2].text, "two\nlines, a \\ and \xa5 more\\n") && two.thing[3].x == -40 && two.thing[3].hidden, "there and back", e ? e : "");
    ok(sb_load(&two, "Shoe", 4) && sb_load(&two, "Shoebox 1\n", 10) && two.ncards == 3, "not a box: the old one stays", "");

    ok(sb_find_card(&two, "end", 3) == 3 && sb_find_card(&two, "2", 1) == 2 && !sb_find_card(&two, "4", 1) && !sb_find_card(&two, "0", 1), "finding cards", "");
    ok(sb_search(&two, "POND", 1) == 2 && sb_search(&two, "lines", 1) == 1 && !sb_search(&two, "zebra", 1), "searching", "");
    two.at = 2;
    sb_move_card(&two, 1, 3);
    ok(two.at == 1 && !strcmp(two.card[1].name, "The Pond") && two.thing[1].card == 3 && two.thing[0].card == 0, "a card moved", "");
    sb_move_card(&two, 3, 1);
    ok(same_box(&box, &two) && two.at == 2, "and back", "");
    sb_copy_card(&two, 1);
    ok(two.ncards == 4 && two.nthings == 7 && two.at == 2 && two.thing[6].card == 2, "a card copied", "");
    sb_cut_card(&two, 2);
    two.at = 2;
    ok(same_box(&box, &two), "the copy gone", "");
    ok(sb_hit(&two, 1, 105, 105, false) == 2 && sb_hit(&two, 1, 130, 125, true) == 2 && sb_hit(&two, 1, 60, 190, true) == 3 && sb_hit(&two, 2, 105, 105, false) == 0, "what is under the mouse", "");
    ok(sb_raise(&two, 0, true) == 3 && sb_raise(&two, 3, false) == 0 && same_box(&box, &two), "to the front and the back", "");
    sb_cut_card(&two, 1); sb_cut_card(&two, 1); sb_cut_card(&two, 1);
    ok(two.ncards == 1 && two.at == 1 && two.nthings == 1, "the last card stays", "");
    int p = 0, x, y, k = 0, strokes = 0, r;
    while ((r = sb_points("1 2 3 4;-5 6 7 8", &p, &x, &y)))
        k++, strokes += r == 2;
    ok(k == 4 && strokes == 2 && x == 7 && y == 8, "a drawing's points", "");
    while (sb_add_card(&two, two.ncards)) {}
    while (sb_add_thing(&two, 5, SB_LABEL, 0, 0) >= 0) {}
    ok(two.ncards == SB_CARDS && two.nthings == SB_THINGS && !sb_copy_card(&two, 5) && sb_copy_thing(&two, 5, 1) < 0, "full", "");
    e = sb_load(&two, f, n);
    ok(!e && same_box(&box, &two), "loaded over a full one", "");
    sb_empty(&two);
}

static int ten(const char *s, int n) { (void)s; return 10 * n; }
static void editing(void)
{
    char b[200] = "the quick brown fox";
    struct ed_text e;
    int line, x, end;
    ed_begin(&e, b, 30);
    ed_type(&e, "\rjumps", 6);
    ok(!strcmp(b, "the quick brown fox\njumps") && e.at == 25, "typing", b);
    ok(!ed_type(&e, "12345", 5) && ed_type(&e, "1234", 4), "no more than fits", b);
    ok(ed_next(b, e.n, 0, 100, ten, &end) == 10 && ed_next(b, e.n, 10, 100, ten, &end) == 20 && end == 19 && ed_next(b, e.n, 20, 100, ten, &end) == -1, "lines", "");
    ok(ed_next("abcdefghijklm", 13, 0, 50, ten, &end) == 5 && ed_next("", 0, 0, 50, ten, &end) == -1 && !end, "a long word", "");
    ed_place(&e, 12, 100, ten, &line, &x);
    ok(line == 1 && x == 20, "where the caret is", "");
    ok(ed_point(&e, 1, 22, 100, ten) == 12 && ed_point(&e, 0, 999, 100, ten) == 9 && ed_point(&e, 1, 999, 100, ten) == 19 && ed_point(&e, 9, 0, 100, ten) == 29 &&
           ed_point(&e, -1, 50, 100, ten) == 0, "a click", "");
    ed_move(&e, 2, false);
    ed_updown(&e, 1, false, 100, ten);
    ed_updown(&e, 1, true, 100, ten);
    ok(e.from == 12 && e.at == 22, "down twice", "");
    ed_word(&e, 5);
    ok(e.from == 4 && e.at == 9, "a word", "");
    ed_type(&e, "slow", 4);
    ed_rub(&e, false);
    ed_rub(&e, true);
    ok(!strcmp(b, "the slobrown fox\njumps1234"), "rubbing out", b);
    unsigned s = 7;
    for (int i = 0; i < 40000; i++) {
        s = s * 1103515245 + 12345;
        int v = (int)(s >> 16 & 63);
        switch (s >> 24 & 7) {
        case 0: ed_type(&e, " a\nb" + (v & 3), 1); break;
        case 1: ed_rub(&e, v & 1); break;
        case 2: ed_move(&e, v - 5, v & 1); break;
        case 3: ed_updown(&e, v % 7 - 3, v & 1, 35, ten); break;
        case 4: ed_word(&e, v); break;
        case 5: ed_move(&e, ed_point(&e, v % 9 - 1, v * 3, 35, ten), v & 1); break;
        default: ed_type(&e, "x ", 2);
        }
        if (e.n != (int)strlen(b) || e.at < 0 || e.at > e.n || e.from < 0 || e.from > e.n)
            abort();
        ed_place(&e, e.at, 35, ten, &line, &x);
        if (ed_point(&e, line, x, 35, ten) != e.at)
            abort();
    }
}

static unsigned seed;
static unsigned rnd(unsigned n) { seed = seed * 1103515245 + 12345; return (seed >> 8) % n; }
static void fuzz(int rounds)
{
    static const char *const bits[] = {
        "on click\n", "end\n", "if ", " then ", "then\n", "else\n", "else if ", "repeat\n", "repeat 3\n", "repeat with i = 1 to 3\n", "repeat while ", "exit repeat\n",
        "put ", " into ", " after ", "x", "\"Duck\"", "\"Score\"", "text of ", "me", "1", "2.5", "-", "+", "*", "/", " mod ", "&", "&&", "(", ")", ",", "=", "<>", " is ", " not ",
        " and ", " or ", "\n", "\n", "tell ", "go ", "next", "back", "card", "do jump\n", "do greet\n", "do click\n", "word ", " of ", "item 2 of ", "random(", "touching(", "length ",
        "move ", " to ", " by ", "set ", "colour of ", "hide ", "show ", "ask ", "choose ", "wait 1\n", "stop\n", "\"", "--", " contains ", "add ", "1000000000000", "\xa5", "play ",
        "width of ", "name of ", "red", "line -1 of ", "on jump\n", "x of ",
    };
    static char s[3000], f[60000], g[60000];
    static struct sb_box two;
    struct sb_run r;
    fresh();
    int n = sb_save(&box, f, sizeof f);
    for (int i = 0; i < rounds; i++) {
        int k = 0;
        for (int j = (int)rnd(40); j--;) {
            const char *b = bits[rnd(sizeof bits / sizeof bits[0])];
            k += snprintf(s + k, sizeof s - (size_t)k, "%s", b);
        }
        s[k] = 0;
        if (!(i & 15))
            fresh();
        sb_set(&box.thing[0].script, s, -1);
        if (rnd(4) == 0)
            sb_set(&box.card[1].script, s, -1);
        said_n = 0;
        answers = rnd(2) ? "7" : NULL;
        max_breaths = breaths + 20;
        sb_check(s, &r);
        sb_event(&box, &host, rnd(3) ? 0 : -1, rnd(3) ? "click" : "open", "k", &r);
        if (box.at < 1 || box.at > box.ncards || S.deep < 0)
            abort();
        if (i % 4 == 0) {               /* a damaged file */
            memcpy(g, f, (size_t)n);
            int m = n;
            for (int j = (int)rnd(12); j--;) {
                unsigned at = 9 + rnd((unsigned)m - 9);
                switch (rnd(3)) {
                case 0: g[at] = (char)rnd(256); break;
                case 1: m = rnd(8) ? m : (int)at + 1; break;
                default: {
                    unsigned len = rnd(60), to = 9 + rnd((unsigned)n - 80);
                    memmove(g + to, g + SB_MIN(at, (unsigned)n - 70), len);
                }
                }
            }
            if (!sb_load(&two, g, m)) {
                static char h[400000];
                int q = sb_save(&two, h, sizeof h);
                static struct sb_box three;
                if (q > (int)sizeof h || sb_load(&three, h, q) || !same_box(&two, &three))
                    abort();
                sb_empty(&three);
            }
            sb_empty(&two);
        }
    }
    max_breaths = 1 << 30;
}

/* A box from a file: does it load, and are its scripts right? */
static void sample(const char *path)
{
    static char buf[200000];
    FILE *f = fopen(path, "rb");
    int n = f ? (int)fread(buf, 1, sizeof buf, f) : 0;
    if (f)
        fclose(f);
    const char *e = sb_load(&box, buf, n);
    ok(!e && box.ncards > 1, path, e ? e : "");
    struct sb_run r;
    for (int i = 0; !e && i <= box.ncards; i++)
        ok(sb_check(sb_str(box.card[i].script), &r), box.card[i].name, r.error);
    for (int i = 0; !e && i < box.nthings; i++)
        ok(sb_check(sb_str(box.thing[i].script), &r), sb_str(box.thing[i].text), r.error);
    for (int round = 0; !e && round < 3; round++)       /* and run them, a few ways round */
        for (int c = 1; c <= box.ncards; c++)
            for (int i = -1; i < box.nthings; i++) {
                if (i >= 0 && box.thing[i].card && box.thing[i].card != c)
                    continue;
                box.at = c;
                breaths = 0;
                max_breaths = 1 << 30;
                answers = "Ann";
                int how = sb_event(&box, &host, i, i < 0 ? "open" : "click", NULL, &r);
                ok(how != SB_WRONG, i < 0 ? box.card[c].name : sb_str(box.thing[i].text), r.error);
            }
}

int main(int argc, char **argv)
{
    scripts();
    leaving();
    files();
    editing();
    seed = argc > 2 ? (unsigned)atoi(argv[2]) : 1;
    fuzz(argc > 1 ? atoi(argv[1]) : 20000);
    for (int i = 3; i < argc; i++)
        sample(argv[i]);
    sb_empty(&box);
    sb_forget();
    ok(!live, "all memory given back", "");
    printf("shoebox: %d checks, %d failures\n", checks, bad);
    return bad != 0;
}
