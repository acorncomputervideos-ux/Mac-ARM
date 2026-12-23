/*
 * The words Tinker's language knows, with what the Words list says about
 * them, and those that need nothing from outside. Original code.
 */
#define W(name, least, most, pure, topic, how, what) { name, least, most, pure, topic, how, what }
const struct tl_word tl_words[] = {
    /* talking to people */
    W("message", 1, 1, false, "Talk", "message \"Hello!\"", "Shows words in a box with an OK button."),
    W("ask", 1, 2, false, "Talk", "name = ask(\"What's your name?\")", "Asks a question and gives the answer that was typed. A second value is an answer to start with."),
    W("choose", 2, 8, false, "Talk", "drink = choose(\"Which?\", \"Tea\", \"Coffee\")", "Asks a question with buttons and gives the words on the one that was clicked."),
    W("say", 1, 1, false, "Talk", "say \"Good morning\"", "Speaks the words aloud."),
    W("print", 1, -1, false, "Talk", "print score", "Writes a line in the Output list below your code. Good for finding out what is going on."),
    W("play", 1, 1, false, "Sound", "play \"chime\"", "Plays a sound: ding, pop, boop, chime, tada, buzz, splash, quack, drum or click."),
    W("note", 1, 2, false, "Sound", "note \"C4\", 0.5", "Plays a note (or a frequency) on a small synthesizer, for so many seconds."),
    /* things */
    W("move", 3, 3, false, "Things", "move ball, 5, 0", "Moves a thing across and down from where it is."),
    W("glide", 4, 4, false, "Things", "glide ball, 100, 50, 2", "Moves a thing smoothly to a place, taking so many seconds. The program goes on meanwhile."),
    W("touching", 2, 2, false, "Things", "if touching(ball, bat) then play \"pop\"", "True when two things overlap. The second may be a thing with copies: any of them counts."),
    W("touched", 2, 2, false, "Things", "b = touched(ball, brick)", "The first of a thing's copies that the first thing overlaps, or nothing."),
    W("distance", 2, 2, false, "Things", "distance(cat, mouse)", "How far apart the middles of two things are."),
    W("make", 1, 1, false, "Things", "b = make(brick)", "Makes a copy of a thing while the app runs, and gives it to you. Copies do what the first one does."),
    W("delete", 1, 1, false, "Things", "delete b", "Takes away a copy, or one item of a list: delete names[2]"),
    W("copies", 1, 1, false, "Things", "for each b in copies(brick)", "A list of all the copies of a thing."),
    W("in_front", 1, 1, false, "Things", "in_front ball", "Brings a thing in front of the others."),
    W("focus", 1, 1, false, "Things", "focus name_box", "Puts the typing place in a field."),
    /* drawing */
    W("clear", 0, 1, false, "Draw", "clear \"white\"", "Wipes the drawing on the window's background."),
    W("draw_line", 4, 6, false, "Draw", "draw_line 0, 0, 100, 50, red, 3", "A line from one place to another; then a colour and a width."),
    W("draw_box", 4, 5, false, "Draw", "draw_box 10, 10, 80, 40, blue", "A filled box: left, top, width, height, colour."),
    W("draw_frame", 4, 6, false, "Draw", "draw_frame 10, 10, 80, 40, black, 2", "The outline of a box."),
    W("draw_circle", 3, 4, false, "Draw", "draw_circle 50, 50, 20, green", "A filled circle: the middle, how far to its edge, colour."),
    W("draw_text", 3, 5, false, "Draw", "draw_text \"Hi\", 20, 40, black, 24", "Words at a place; then a colour and a size."),
    W("draw_picture", 3, 4, false, "Draw", "draw_picture \"cat\", 50, 50, 2", "One of your pictures at a place, so many times its size."),
    W("colour_at", 2, 2, false, "Draw", "colour_at(10, 20)", "The colour of the drawing at a place, as \"#ff8000\"."),
    W("rgb", 3, 3, true, "Draw", "ball.colour = rgb(255, 128, 0)", "A colour from red, green and blue, each 0 to 255."),
    /* numbers */
    W("random", 1, 2, true, "Numbers", "random(1, 6)", "A whole number from the first to the second. With a list: one of its items."),
    W("round", 1, 2, true, "Numbers", "round(3.14159, 2)", "The nearest whole number, or so many places after the point."),
    W("floor", 1, 1, true, "Numbers", "floor(3.9)", "The whole number below."),
    W("ceiling", 1, 1, true, "Numbers", "ceiling(3.1)", "The whole number above."),
    W("abs", 1, 1, true, "Numbers", "abs(-5)", "The number without its minus sign."),
    W("sign", 1, 1, true, "Numbers", "sign(-5)", "-1, 0 or 1."),
    W("min", 1, -1, true, "Numbers", "min(a, b)", "The smallest of some numbers, or of a list."),
    W("max", 1, -1, true, "Numbers", "max(a, b)", "The largest of some numbers, or of a list."),
    W("sqrt", 1, 1, true, "Numbers", "sqrt(2)", "The square root."),
    W("sin", 1, 1, true, "Numbers", "sin(30)", "The sine of an angle in degrees."),
    W("cos", 1, 1, true, "Numbers", "cos(60)", "The cosine of an angle in degrees."),
    W("angle", 2, 2, true, "Numbers", "angle(dx, dy)", "The direction of a move across and down, in degrees: 0 is right, 90 is down."),
    W("sum", 1, 1, true, "Numbers", "sum(prices)", "All the numbers of a list added up."),
    W("number", 1, 1, true, "Numbers", "number(age_box.text)", "Words as a number, or nothing if they aren't one."),
    W("fixed", 2, 2, true, "Numbers", "fixed(4.5, 2)", "A number as words, always with so many places: 4.50"),
    /* words */
    W("length", 1, 1, true, "Words", "length(name)", "How many letters words have, or how many items a list has."),
    W("upper", 1, 1, true, "Words", "upper(\"hello\")", "In capitals."),
    W("lower", 1, 1, true, "Words", "lower(\"HELLO\")", "In small letters."),
    W("trim", 1, 1, true, "Words", "trim(answer)", "Without the spaces at both ends."),
    W("part", 2, 3, true, "Words", "part(\"Ninefold\", 1, 4)", "The letters (or a list's items) from one place to another; to the end if you leave that out."),
    W("find", 2, 2, true, "Words", "find(\"fold\", \"Ninefold\")", "Where the first is in the second, words or a list: 1 on, or 0 if it isn't there."),
    W("replace", 3, 3, true, "Words", "replace(text, \"cat\", \"dog\")", "The words with one thing changed for another everywhere."),
    W("split", 1, 2, true, "Words", "split(\"a,b,c\", \",\")", "Cuts words into a list at each comma (or whatever you say; at spaces if you don't)."),
    W("join", 1, 2, true, "Words", "join(names, \", \")", "Puts a list's items together as words, with something between."),
    W("starts_with", 2, 2, true, "Words", "starts_with(name, \"Mc\")", "True when the first words start with the second."),
    W("code", 1, 1, true, "Words", "code(\"A\")", "A letter's number (65)."),
    W("letter", 1, 1, true, "Words", "letter(65)", "The letter with that number (A)."),
    W("words", 1, 1, true, "Words", "words(42)", "Anything as words."),
    /* lists */
    W("add", 2, 2, true, "Lists", "add \"Edwin\" to cats", "Puts something at the end of a list."),
    W("insert", 3, 3, true, "Lists", "insert cats, 1, \"Edwin\"", "Puts something in a list at a place."),
    W("sort", 1, 2, true, "Lists", "sort(scores)", "The list in order. For a list of lists, say what to sort by: sort(people, \"age\")"),
    W("reverse", 1, 1, true, "Lists", "reverse(sort(scores))", "The list (or words) back to front."),
    W("shuffle", 1, 1, true, "Lists", "shuffle(cards)", "The list in any old order."),
    W("copy", 1, 1, true, "Lists", "b = copy(a)", "A list like this one, that can be changed by itself."),
    W("names", 1, 1, true, "Lists", "names(person)", "The names in a list such as [name: \"Ann\", age: 30]."),
    W("has", 2, 2, true, "Lists", "has(person, \"age\")", "True when a list has something with that name."),
    /* keeping things */
    W("save", 2, 2, false, "Keep", "save \"best\", score", "Keeps a value for the next time the app runs. Lists too."),
    W("load", 1, 2, false, "Keep", "best = load(\"best\", 0)", "The value kept with save, or the second one if there is none yet."),
    W("read_file", 1, 1, false, "Keep", "t = read_file(path)", "All the words in a file, or nothing if it isn't there."),
    W("write_file", 2, 2, false, "Keep", "write_file path, text", "Puts words in a file, in place of what was there."),
    W("pick_file", 0, 0, false, "Keep", "path = pick_file()", "Asks which file to open, and gives where it is, or nothing."),
    W("name_file", 1, 1, false, "Keep", "path = name_file(\"Notes\")", "Asks what to call a new file and where to put it."),
    W("files", 1, 1, false, "Keep", "for each f in files(\"Documents\")", "The names of the files in a folder of the disk."),
    /* the internet */
    W("fetch", 1, 2, false, "Internet", "page = fetch(\"https://example.com/\")", "What a web address answers, as words, or nothing. (fetch_error() says why.) A second value is sent to it."),
    W("fetch_error", 0, 0, false, "Internet", "message fetch_error()", "What went wrong with the last fetch."),
    W("from_json", 1, 1, true, "Internet", "data = from_json(page)", "The lists and names inside words that a web service sent, or nothing."),
    W("to_json", 1, 1, true, "Internet", "to_json(person)", "A list as words in the form web services use."),
    /* time */
    W("wait", 1, 1, false, "Time", "wait 0.5 seconds", "Stops for a while. (Use every, or on tick, for things that keep going.)"),
    W("timer", 0, 0, false, "Time", "timer()", "Seconds since the app started."),
    W("now", 0, 0, false, "Time", "now()", "The time, such as 14:05."),
    W("today", 0, 0, false, "Time", "today()", "The date, such as 23 December 2026."),
    W("clock", 0, 0, false, "Time", "clock().hour", "The date and time in pieces: year, month, day, weekday, hour, minute, second."),
    /* the app */
    W("key_down", 1, 1, false, "App", "if key_down(\"left\") then move bat, -5, 0", "True while a key is held: a letter, or left, right, up, down, space, return, shift."),
    W("quit", 0, 0, false, "App", "quit", "Ends the app."),
};
#undef W
const int tl_nwords = (int)(sizeof tl_words / sizeof tl_words[0]);

static uint64_t tl_seed = 0x9e3779b97f4a7c15ull;
static uint64_t tl_dice(uint64_t n)     /* 0 to n - 1 */
{
    tl_seed ^= tl_seed << 13;
    tl_seed ^= tl_seed >> 7;
    tl_seed ^= tl_seed << 17;
    return n ? (tl_seed >> 8) % n : 0;
}
static val tl_listarg(val v)
{
    if (v.t != T_LIST)
        tl_wrong("I need a list here, but this is %s.", tl_short(v));
    return v;
}
static int tl_sortcmp(val a, val b, val by)
{
    if (by.t == T_TEXT) {
        const val *x = tl_look(a, by.s->s, by.s->n), *y = tl_look(b, by.s->s, by.s->n);
        return !x || !y ? (y != NULL) - (x != NULL) : tl_order(*x, *y);
    }
    return tl_order(a, b);
}
static void tl_sort(struct tl_list *l, val by)         /* merging, so equal ones stay as they were */
{
    int n = l->n;
    val *a = l->v, *b = tl_get((size_t)(n + 1) * sizeof *b), *whole = b;
    if (!b) {
        tl_full = true;
        return;
    }
    for (int w = 1; w < n; w *= 2) {
        for (int i = 0; i < n; i += 2 * w) {
            int m = i + w < n ? i + w : n, e = i + 2 * w < n ? i + 2 * w : n, x = i, y = m;
            for (int k = i; k < e; k++)
                b[k] = y >= e || (x < m && tl_sortcmp(a[x], a[y], by) <= 0) ? a[x++] : a[y++];
        }
        val *t = a;
        a = b;
        b = t;
    }
    if (a != l->v)
        memcpy(l->v, a, (size_t)n * sizeof *a);
    tl_free(whole);
}
static val tl_text_cat(struct tl_text **t, int *cap, const char *s, int n)     /* (a growing text) */
{
    if (*t && (*t)->n + n + 1 > *cap) {
        int c = ((*t)->n + n) * 2 + 64;
        struct tl_text *b = tl_make(sizeof *b + (size_t)c, T_TEXT);
        if (b) {
            memcpy(b->s, (*t)->s, (size_t)(*t)->n);
            b->n = (*t)->n;
        }
        tl_textoff(*t);
        *t = b;
        *cap = c;
    }
    if (*t) {
        memcpy((*t)->s + (*t)->n, s, (size_t)n);
        (*t)->n += n;
        (*t)->s[(*t)->n] = 0;
    }
    return (val){ .s = *t, .t = *t ? T_TEXT : T_NOTHING };
}

static void tl_pure(int w, val *a, int n, val *out)
{
    const char *name = tl_words[w].name;
    val x = { .t = T_NOTHING }, y = x, s = x, t = x;
#define IS(k) (!strcmp(name, (k)))
    if (IS("random")) {
        if (a[0].t == T_LIST && n == 1) {
            if (a[0].l->n)
                *out = tl_keep(a[0].l->v[tl_dice((uint64_t)a[0].l->n)]);
            return;
        }
        x = n > 1 ? tl_needs(a[0]) : tl_num(1);
        y = tl_needs(a[n - 1]);
        int64_t lo = tl_int(x), hi = tl_int(y);
        if (hi < lo) {
            int64_t k = lo;
            lo = hi;
            hi = k;
        }
        *out = tl_num(lo + (int64_t)tl_dice((uint64_t)(hi - lo) + 1));
    } else if (IS("round") || IS("fixed")) {
        x = tl_needs(a[0]);
        y = n > 1 ? tl_needs(a[1]) : tl_num(0);
        int p = (int)tl_int(y);
        p = p < -12 ? -12 : p > 12 ? 12 : p;
        *out = tl_round(x, p);
        if (IS("fixed")) {
            char b[64];
            p = p < 0 ? 0 : p > 10 ? 10 : p;
            int k = tl_shownum(tl_round(x, p), b), after = out->e;
            if (!after && p)
                b[k++] = '.';
            for (; after < p; after++)
                b[k++] = '0';
            *out = tl_textn(b, k);
        }
    } else if (IS("floor")) {
        *out = tl_floor(tl_needs(a[0]));
    } else if (IS("ceiling")) {
        x = tl_needs(a[0]);
        x.m = -x.m;
        x = tl_floor(x);
        x.m = -x.m;
        *out = x;
    } else if (IS("abs")) {
        x = tl_needs(a[0]);
        x.m = x.m < 0 ? -x.m : x.m;
        *out = x;
    } else if (IS("sign")) {
        x = tl_needs(a[0]);
        *out = tl_num(x.m < 0 ? -1 : x.m > 0);
    } else if (IS("min") || IS("max")) {
        int k = n;
        val *v = a;
        if (n == 1 && a[0].t == T_LIST) {
            v = a[0].l->v;
            k = a[0].l->n;
        }
        for (int i = 0; i < k && !L.how; i++) {
            y = tl_needs(v[i]);
            if (!i || (IS("min") ? tl_cmp(y, x) < 0 : tl_cmp(y, x) > 0))
                x = y;
        }
        *out = x;
    } else if (IS("sqrt")) {
        *out = tl_root(tl_needs(a[0]));
    } else if (IS("sin") || IS("cos")) {
        *out = tl_sin(tl_needs(a[0]), IS("cos"));
    } else if (IS("angle")) {
        x = tl_needs(a[0]);
        y = tl_needs(a[1]);
        *out = tl_angle(x, y);
    } else if (IS("sum")) {
        x = tl_num(0);
        s = tl_listarg(a[0]);
        for (int i = 0; !L.how && i < s.l->n; i++)
            x = tl_add(x, tl_needs(s.l->v[i]), false);
        *out = x;
    } else if (IS("number")) {
        if (tl_isnum(a[0], &x))
            *out = x;
        else if (a[0].t == T_BOOL)
            *out = tl_num(a[0].m);
    } else if (IS("length")) {
        s = a[0].t == T_LIST ? a[0] : tl_astext(a[0]);
        *out = tl_num(s.t == T_LIST ? s.l->n : s.t ? s.s->n : 0);
        if (a[0].t != T_LIST)
            tl_drop(&s);
    } else if (IS("upper") || IS("lower")) {
        s = tl_astext(a[0]);
        if (s.t) {
            *out = tl_textn(s.s->s, s.s->n);
            for (int i = 0; out->t && i < out->s->n; i++) {
                char *c = &out->s->s[i];
                if (IS("lower"))
                    *c = (char)((uint8_t)*c < 128 ? tl_low(*c) : *c);
                else if (*c >= 'a' && *c <= 'z')
                    *c = (char)(*c - 32);
            }
        }
        tl_drop(&s);
    } else if (IS("trim")) {
        s = tl_astext(a[0]);
        int i = 0, k = s.t ? s.s->n : 0;
        while (i < k && (uint8_t)s.s->s[i] <= 32)
            i++;
        while (k > i && (uint8_t)s.s->s[k - 1] <= 32)
            k--;
        *out = s.t ? tl_textn(s.s->s + i, k - i) : s;
        tl_drop(&s);
    } else if (IS("part")) {
        s = a[0].t == T_LIST ? tl_keep(a[0]) : tl_astext(a[0]);
        int64_t k = s.t == T_LIST ? s.l->n : s.t ? s.s->n : 0, from = tl_int(tl_needs(a[1])), to = n > 2 ? tl_int(tl_needs(a[2])) : k;
        from = from < 0 ? from + k + 1 : from;
        to = to < 0 ? to + k + 1 : to;
        from = from < 1 ? 1 : from;
        to = to > k ? k : to;
        if (s.t == T_LIST) {
            *out = tl_newlist();
            for (int64_t i = from; i <= to; i++)
                tl_push(*out, tl_keep(s.l->v[i - 1]));
        } else if (s.t) {
            *out = to >= from ? tl_textn(s.s->s + from - 1, (int)(to - from + 1)) : tl_textn("", 0);
        }
        tl_drop(&s);
    } else if (IS("find")) {
        *out = tl_num(0);
        if (a[1].t == T_LIST) {
            for (int i = 0; i < a[1].l->n && !out->m; i++)
                if (tl_equal(a[1].l->v[i], a[0], 0))
                    *out = tl_num(i + 1);
        } else {
            s = tl_astext(a[0]);
            t = tl_astext(a[1]);
            if (s.t && t.t)
                *out = tl_num(tl_textfind(t.s->s, t.s->n, s.s->s, s.s->n, 0) + 1);
            tl_drop(&s);
            tl_drop(&t);
        }
    } else if (IS("replace") || IS("split")) {
        bool rep = IS("replace");
        s = tl_astext(a[0]);
        t = n > 1 ? tl_astext(a[1]) : tl_textn(" ", 1);
        val u = rep ? tl_astext(a[2]) : (val){ .t = T_NOTHING };
        if (s.t && t.t) {
            int cap = 1, at = 0, k = t.s->n;
            struct tl_text *b = NULL;
            if (rep) {
                x = tl_textn("", 0);
                b = x.t ? x.s : NULL;
            } else {
                *out = tl_newlist();
            }
            while (at <= s.s->n) {
                int f = k ? tl_textfind(s.s->s, s.s->n, t.s->s, k, at) : rep ? -1 : at + 1 < s.s->n ? at + 1 : -1;
                int e = f < 0 ? s.s->n : f;
                if (rep) {
                    x = tl_text_cat(&b, &cap, s.s->s + at, e - at);
                    if (f >= 0 && u.t)
                        x = tl_text_cat(&b, &cap, u.s->s, u.s->n);
                } else if (n > 1 || e > at) {   /* at spaces: no empty ones */
                    int z = e;
                    while (n > 1 && k == 1 && t.s->s[0] == '\n' && z > at && s.s->s[z - 1] == '\r')
                        z--;
                    tl_push(*out, tl_textn(s.s->s + at, z - at));
                }
                if (f < 0)
                    break;
                at = f + k;
            }
            if (rep)
                *out = x;
        }
        tl_drop(&s);
        tl_drop(&t);
        tl_drop(&u);
    } else if (IS("join")) {
        val l = tl_listarg(a[0]);
        t = n > 1 ? tl_astext(a[1]) : tl_textn("", 0);
        x = tl_textn("", 0);
        struct tl_text *b = x.t ? x.s : NULL;
        int cap = 1;
        for (int i = 0; !L.how && b && i < l.l->n; i++) {
            if (i && t.t)
                tl_text_cat(&b, &cap, t.s->s, t.s->n);
            s = tl_astext(l.l->v[i]);
            if (s.t)
                tl_text_cat(&b, &cap, s.s->s, s.s->n);
            tl_drop(&s);
        }
        if (b)
            *out = (val){ .s = b, .t = T_TEXT };
        tl_drop(&t);
    } else if (IS("starts_with")) {
        s = tl_astext(a[0]);
        t = tl_astext(a[1]);
        *out = tl_bool(s.t && t.t && s.s->n >= t.s->n && tl_same(s.s->s, t.s->n, t.s->s, t.s->n));
        tl_drop(&s);
        tl_drop(&t);
    } else if (IS("code")) {
        s = tl_astext(a[0]);
        if (s.t && s.s->n)
            *out = tl_num((uint8_t)s.s->s[0]);
        tl_drop(&s);
    } else if (IS("letter")) {
        char c = (char)tl_int(tl_needs(a[0]));
        *out = tl_textn(&c, 1);
    } else if (IS("words")) {
        *out = tl_astext(a[0]);
    } else if (IS("add")) {
        tl_push(tl_listarg(a[1]), tl_keep(a[0]));
    } else if (IS("insert")) {
        val l = tl_listarg(a[0]);
        int64_t at = tl_int(tl_needs(a[1]));
        if (!L.how && tl_push(l, tl_keep(a[2]))) {
            int i = l.l->n - 1, to = (int)(at < 1 ? 0 : at > l.l->n ? l.l->n - 1 : at - 1);
            for (; i > to; i--) {
                x = l.l->v[i];
                l.l->v[i] = l.l->v[i - 1];
                l.l->v[i - 1] = x;
                if (l.l->key) {
                    struct tl_text *k = l.l->key[i];
                    l.l->key[i] = l.l->key[i - 1];
                    l.l->key[i - 1] = k;
                }
            }
        }
    } else if (IS("sort") || IS("shuffle") || IS("reverse") || IS("copy")) {
        if (a[0].t != T_LIST && IS("reverse")) {
            s = tl_astext(a[0]);
            if (s.t) {
                *out = tl_textn(s.s->s, s.s->n);
                for (int i = 0; out->t && i < s.s->n; i++)
                    out->s->s[i] = s.s->s[s.s->n - 1 - i];
            }
            tl_drop(&s);
            return;
        }
        if (IS("copy")) {
            *out = tl_copy(a[0], 20);
            return;
        }
        s = tl_listarg(a[0]);
        if (L.how)
            return;
        val r = tl_newlist();
        for (int i = 0; r.t && i < s.l->n; i++)
            tl_push(r, tl_keep(s.l->v[i]));
        if (r.t && IS("sort"))
            tl_sort(r.l, n > 1 ? a[1] : (val){ .t = T_NOTHING });
        for (int i = 0, k = r.t ? r.l->n : 0; IS("reverse") && i < k / 2; i++) {
            x = r.l->v[i];
            r.l->v[i] = r.l->v[k - 1 - i];
            r.l->v[k - 1 - i] = x;
        }
        for (int i = r.t ? r.l->n - 1 : 0; IS("shuffle") && i > 0; i--) {
            int k = (int)tl_dice((uint64_t)i + 1);
            x = r.l->v[i];
            r.l->v[i] = r.l->v[k];
            r.l->v[k] = x;
        }
        *out = r;
    } else if (IS("names")) {
        s = tl_listarg(a[0]);
        *out = tl_newlist();
        for (int i = 0; !L.how && s.l->key && i < s.l->n; i++)
            if (s.l->key[i])
                tl_push(*out, tl_textn(s.l->key[i]->s, s.l->key[i]->n));
    } else if (IS("has")) {
        s = tl_astext(a[1]);
        *out = tl_bool(!L.how && s.t && tl_listarg(a[0]).t == T_LIST && tl_look(a[0], s.s->s, s.s->n));
        tl_drop(&s);
    } else if (IS("rgb")) {
        int c[3];
        char b[8];
        for (int i = 0; i < 3; i++) {
            int64_t v = tl_int(tl_needs(a[i]));
            c[i] = (int)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
        ksnprintf(b, sizeof b, "#%02x%02x%02x", c[0], c[1], c[2]);
        *out = tl_textn(b, 7);
    } else if (IS("from_json")) {
        if (a[0].t == T_TEXT)
            tl_fromjson(a[0].s->s, a[0].s->n, out);
    } else if (IS("to_json")) {
        *out = tl_tojson(a[0]);
    }
#undef IS
}

/* The shapes that code has, for the list beside it. */
struct entry { const char *name, *how, *what; };
const struct entry tl_grammar[] = {
    { "on start", "on start\n  \nend", "What is done when the app starts." },
    { "on click", "on click button1\n  \nend", "When a thing is clicked. In it, me is the thing. Without a name: a click anywhere else." },
    { "on change", "on change field1\n  \nend", "When what is in a field, tick box, slider, pop-up or list becomes something else." },
    { "on enter", "on enter field1\n  \nend", "When Return is pressed in a field." },
    { "on key", "on key \"space\"\n  \nend", "When a key goes down: a letter, or space, left, right, up, down, return. Without a name: any; it is in key." },
    { "on tick", "on tick\n  \nend", "Thirty times a second: for games and things that move." },
    { "on drag", "on drag box1\n  box1.x = mouse_x - box1.width / 2\n  box1.y = mouse_y - box1.height / 2\nend", "While a thing is pulled with the mouse. There are on press and on release too." },
    { "on double_click", "on double_click list1\n  \nend", "When a thing is clicked twice." },
    { "on choose", "on choose \"New Game\"\n  \nend", "When an item of your own menus is chosen." },
    { "on quit", "on quit\n  \nend", "Just before the app ends. A good place for save." },
    { "every", "every 1 second\n  \nend", "What is done again and again, so often." },
    { "menu", "menu \"Game\", \"New Game/N\", \"-\", \"Help\"\n", "Your own menu: its title, then its items. /N gives one a key; \"-\" is a line." },
    { "if", "if score > 10 then\n  \nelse\n  \nend", "Does the one or the other. On one line: if a = b then beep. Also: and, or, not, contains, is, is not." },
    { "repeat", "repeat 10 times\n  \nend", "Also: repeat while x < 5, repeat until x = 5, repeat for ever. break leaves it, continue goes on with the next." },
    { "for", "for i = 1 to 10\n  \nend", "Counts. Also: for i = 10 to 0 step -2" },
    { "for each", "for each name in names\n  \nend", "Goes through a list, or a thing's copies." },
    { "to", "to greet who\n  message \"Hello {who}\"\nend\n", "A command of your own: greet \"Ann\". With return it gives an answer: return n * 2" },
    { "local", "local n = 0", "A name that only this handler or command knows. Others are known everywhere." },
    { "a list", "names = [\"Ann\", \"Bob\"]", "names[1] is the first, names[-1] the last. add \"Cy\" to names. A list can have names in it: p = [name: \"Ann\", age: 30], then p.age." },
    { "words and {}", "\"You have {score} points\"", "What is in { } is worked out and put into the words. & joins words: a & b" },
    { "--", "-- ", "A note for people. The rest of the line does nothing." },
    { "page", "page = 2", "Which page shows. Others the app has: width, height, mouse_x, mouse_y, mouse_down, title, background, key." },
};
