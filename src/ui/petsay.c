/* What Edwin says: see petsay.h. Original words, original drawing. */
#include "ui/petsay.h"
#include "kprintf.h"

/* ---- the words ---- */
static const char *const any[] = {
    "Meow.", "MEOW.", "Meow? Meow. Meow meow.", "Mrrp.", "Feed me.", "I have never been fed. Not once.",
    "Are you still there?", "Are you nearly finished?", "Is it dinner yet?", "How about now?", "What does this button do?",
    "It looks like you're trying to work. Stop it.", "It looks like you're writing a letter. Is it about me?",
    "I sat on your keyboard. You're welcome.", "I've moved one of your files. Guess which.", "I deleted something. Probably nothing.",
    "Have you tried turning it off and sitting on it?", "Did you save? Did you, though?", "I've been standing on this window for a reason.",
    "That's a nice icon. Shame if somebody knocked it off.", "I can see your password. It's rubbish.", "You missed a spot.",
    "I had a look at your files. Disappointing.", "Tip: press harder.", "Tip: it's usually your fault.", "Tip: cats can't be uninstalled.",
    "Tip: blink twice as often for a faster computer.", "Did you know? You blink a lot.", "Did you know? I'm behind on my sleep.", "Did you know? I don't pay rent.",
    "I'm not ignoring you. I'm ignoring everybody.", "Watch this. No, I don't want to now.", "I was here first.", "Somebody has moved my sunbeam.",
    "The mouse is right THERE.", "That pointer thinks it's so clever.", "I'll catch it one day.", "Scroll slower, I'm reading.", "Your desktop could do with a tidy.",
    "I've got nine lives and you've wasted one of mine.", "Loading opinion...", "Error: cat not sorry.", "99% complete. I ate the rest.",
    "I'm the operating system now.", "I run this place, you know.", "Shhh. I'm supervising.", "Carry on. I'm only judging.", "Hmm. I'd have done that differently.",
    "Is that how you're leaving it?", "Ooh. Bold choice.", "You typed that with your actual hands?", "I've seen faster snails.", "Knock knock.", "Boo.",
    "I'm bored. Entertain me.", "Look at me. Look at me. Look at me.", "Hello. Hello. Hello. Hello.", "Nothing. Just checking you'd look.", "Forget I said anything.",
    "Don't look behind you.", "Something fell off the shelf. It was me. I did it.", "Your chair looks warm. Get up a minute.", "One of us is adopted.",
    "I've booked you in at the vet. See how YOU like it.", "I dreamt I was a dog. Awful.", "Psst. Fish. Special menu. Go on.",
};
static const char *const click[] = {
    "Oi.", "What?", "Do you mind?", "Don't poke the cat.", "Hands off.", "That tickles. Stop.", "I'm working.", "You have clicked the cat. Now what?",
    "Cat is busy. Try again later.", "Yes? No? Go away then.", "Meow!", "Double-click and see what happens.",
};
static const char *const fed[] = { "About time.", "Is that it?", "Fish! You may stay.", "Needs salt.", "Next time, bigger.", "I'll have the same again." };
static const char *const bowled[] = { "OI!", "Rude.", "I'll remember that.", "I meant to do that.", "That's going in my book.", "Mind where you're pointing!" };
static const char *const stroked[] = { "Left a bit. There.", "Fine. You may continue.", "Don't stop.", "Tell nobody.", "This changes nothing.", "Mmmrrrr." };
static const char *const post[] = { "Post! It's bills.", "You've got mail. I've read it.", "Letter for you. A bit damp.", "I'm not a pigeon, you know." };
static const char *const hushed[] = { "Fine. FINE.", "You'll miss me.", "My lips are sealed." };
static const char *const back[] = { "Where were we?", "I've been saving these up.", "Miss me?" };
static const char *const bin_full[] = { "The Bin is full. I looked.", "There's things in that Bin you'll regret.", "Somebody should empty that Bin. Not me.", "I sleep on that Bin. Kindly empty it." };
static const char *const late[] = { "Go to bed.", "It's the middle of the night. Even I'm tired.", "Nothing good gets typed at this hour.", "I'm nocturnal. What's your excuse?" };
static const char *const morning[] = { "Breakfast. Now.", "You're up. Good. Tin opener. Go.", "Morning. You look dreadful." };
static const char *const festive[] = { "I look ridiculous in this hat.", "I've knocked the tree over. You'll see.", "Merry Christmas. Where's my turkey?", "I wrapped you a mouse.", "Those lights are chewy." };
static const struct { const char *app, *line; } busy_with[] = {
    { "Dunfermline Manager", "Play me up front." }, { "Dunfermline Manager", "Sack yourself. Get it over with." }, { "Dunfermline Manager", "4-4-2? In this weather?" },
    { "Death Keeps Time", "It was the cat. It's always the cat." }, { "Death Keeps Time", "I know who did it. I'm not telling." }, { "Death Takes the Sleeper", "I'm on that train. Look for me." },
    { "Edwin's Night Out", "I look better in person." }, { "Edwin's Night Out", "I do my own stunts." }, { "Edwin's Night Out", "You're holding me back." },
    { "Web Browser", "Look up fish." }, { "Web Browser", "Forty tabs. Really?" }, { "Web Browser", "Look up cats. The internet has a few." },
    { "Engaged Tone", "Get off the phone, I'm expecting a call." }, { "Jukebox", "Turn it down." }, { "Jukebox", "I prefer their early work." }, { "Oompah", "Was that on purpose?" },
    { "Foolscap", "Full stop. Trust me." }, { "Foolscap", "That's not how you spell it." }, { "Paintbox", "My kitten could do that." }, { "Paintbox", "Is it meant to be a horse?" },
    { "Mugshot", "I've seen that face before." }, { "Nimby", "Where are the cat flaps?" }, { "Nimby", "Knock it down. Go on." }, { "Chess", "I'd have moved the horsey." }, { "Chess", "Eat the little ones first." },
    { "Letterbox", "Tell them I said meow." }, { "Party Line", "They can't hear you, you know." }, { "Ninefold Doom", "I'd have hidden under the bed." }, { "Hellcat", "This is just my Tuesday." }, { "Hellcat", "I was doing that anyway. You only hold the mouse." }, { "Hellcat", "Vacuum cleaners. Get them ALL." }, { "Edwin's Night Out 3D", "I look better in person." }, { "Edwin's Night Out 3D", "Mind the edge. MIND THE EDGE." }, { "Daybook", "You have one meeting: feeding me." }, { "Sketch", "Is it meant to be a horse?" },
    { "Quiz Night", "C. It's always C." }, { "Slime and Punishment", "Don't eat the snails. Trust me." }, { "New Balls Please", "I let you win." },
    { "Corner Shop", "Get something with fish in it." }, { "Corner Pocket", "I could bat that one in." }, { "Green Baize", "I could bat that one in." }, { "Waddlers", "Follow the one in front. What could go wrong?" },
    { "Ledger", "Spend less. Except on fish." }, { "Parrot", "Is that my dinner talking?" }, { "Tinker", "You missed a semicolon. Probably." }, { "Paper Wings", "I'll stay on the ground, thanks." },
    { "Skirting Board Grand Prix", "Brake. BRAKE." }, { "Flipside", "Left flipper. LEFT flipper." }, { "Patience", "Red six on the black seven. There. THERE." }, { "Shoebox", "Card number four is a lie." },
};

const char *petsay_line(enum say why, const struct say_about *a, uint32_t (*rnd)(void))
{
    static const char *lately[24];              /* not these again so soon */
    static unsigned nlately;
    for (int go = 0;; go++) {
        const char *const *from = any, *s = NULL;
        int n = (int)ARRAY_SIZE(any);
        uint32_t k = rnd() % 10;
        switch (why) {
        case SAY_CLICK:   from = click, n = (int)ARRAY_SIZE(click); break;
        case SAY_FED:     from = fed, n = (int)ARRAY_SIZE(fed); break;
        case SAY_BOWLED:  from = bowled, n = (int)ARRAY_SIZE(bowled); break;
        case SAY_STROKED: from = stroked, n = (int)ARRAY_SIZE(stroked); break;
        case SAY_POST:    from = post, n = (int)ARRAY_SIZE(post); break;
        case SAY_HUSHED:  from = hushed, n = (int)ARRAY_SIZE(hushed); break;
        case SAY_BACK:    from = back, n = (int)ARRAY_SIZE(back); break;
        default:
            if (k < 4 && a->app) {              /* a word about what is in front */
                int of = 0;
                for (int i = 0; i < (int)ARRAY_SIZE(busy_with); i++)
                    of += !strcmp(busy_with[i].app, a->app);
                if (of) {
                    int pick = (int)(rnd() % (uint32_t)of);
                    for (int i = 0; i < (int)ARRAY_SIZE(busy_with); i++)
                        if (!strcmp(busy_with[i].app, a->app) && pick-- == 0)
                            s = busy_with[i].line;
                }
            } else if (k == 4 && a->xmas) {
                from = festive, n = (int)ARRAY_SIZE(festive);
            } else if (k == 5 && a->bin > 0) {
                from = bin_full, n = (int)ARRAY_SIZE(bin_full);
            } else if (k <= 7 && a->hour >= 0 && a->hour < 5) {
                from = late, n = (int)ARRAY_SIZE(late);
            } else if (k == 6 && a->hour >= 6 && a->hour < 10) {
                from = morning, n = (int)ARRAY_SIZE(morning);
            }
        }
        if (!s)
            s = from[rnd() % (uint32_t)n];
        bool again = false;
        for (int i = 0; i < (int)ARRAY_SIZE(lately); i++)
            again |= lately[i] == s;
        if (!again || go > 8) {
            lately[nlately++ % ARRAY_SIZE(lately)] = s;
            return s;
        }
    }
}

/* ---- the bubble ---- */
enum { TEXT_W = 190, PAD = 9, ROUND = 9, TAIL = 11, EDGE = 1, MAXW = TEXT_W + 2 * PAD + 2, MAXH = 110, ROWS = 4 };
static char row[ROWS][64];
static int rows, wide, high, drawn = -1, tail_at = -1;
static bool up;
static uint32_t px[MAXW * MAXH];

int petsay_begin(const char *t)
{
    int letters = 0;
    rows = wide = 0;
    while (*t && rows < ROWS) {                 /* whole words, as many as fit */
        char *r = row[rows];
        size_t len = 0;
        while (*t == ' ')
            t++;
        while (*t) {
            size_t e = 0;
            while (t[e] == ' ')
                e++;
            while (t[e] && t[e] != ' ')
                e++;
            if (len + e >= sizeof row[0])
                break;
            memcpy(r + len, t, e);
            r[len + e] = 0;
            if (len && gfx_text_width(r) > TEXT_W) {
                r[len] = 0;
                break;
            }
            len += e, t += e;
        }
        if (!len)
            break;
        letters += (int)len;
        wide = MAX(wide, MIN(gfx_text_width(r), TEXT_W));
        rows++;
    }
    wide = MAX(wide + 2 * PAD, 2 * ROUND + 2 * TAIL);
    high = MIN(rows * gfx_font_height() + 2 * PAD - 4, MAXH - TAIL);
    drawn = -1;
    return letters;
}

/* In the bubble, in quarters of a pixel, `in` of them in from its edge? */
static bool inside(int x, int y, int in, int tail)
{
    int w = wide * 4, h = high * 4, r = ROUND * 4 - in;
    if (y >= h - in - 4) {                      /* the tail, to a point */
        int left = (high + TAIL) * 4 - in * 2 - y, half = left * 5 / 9;
        return left > 0 && ABS(x - tail * 4) < half;
    }
    if (x < in || y < in || x >= w - in)
        return false;
    int cx = MIN(MAX(x, ROUND * 4), w - ROUND * 4 - 1), cy = MIN(MAX(y, ROUND * 4), h - ROUND * 4 - 1), dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy <= r * r;
}

void petsay_at(int x, int top, int letters)
{
    if (!rows)
        return;
    int W = wide, H = high + TAIL, bx = MIN(MAX(x - W / 3, 4), screen.w - W - 4), by = top - H, tail = MIN(MAX(x - bx, ROUND + TAIL / 2 + 2), W - ROUND - TAIL / 2 - 3);
    by = MAX(by, 24);
    if (letters != drawn || tail != tail_at) {
        drawn = letters, tail_at = tail;
        gfx_offscreen_begin(px, W, H);
        for (int i = 0; i < W * H; i++)
            px[i] = 0xffffff;
        enum gfx_face face = gfx_select_face(GFX_FACE_UI);
        for (int i = 0, left = letters; i < rows && left > 0; i++) {
            char part[sizeof row[0]];
            int n = MIN((int)strlen(row[i]), left);
            memcpy(part, row[i], (size_t)n);
            part[n] = 0, left -= n;
            gfx_text(PAD, PAD - 3 + i * gfx_font_height(), part, 0x181420);
        }
        gfx_select_face(face);
        gfx_offscreen_end();
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                if (i > ROUND && i < W - ROUND && j > 2 && j < high - 3) {
                    px[j * W + i] |= 0xff000000;
                    continue;
                }
                int all = 0, in = 0;            /* of sixteen */
                for (int k = 0; k < 16; k++) {
                    int qx = i * 4 + k % 4, qy = j * 4 + k / 4;
                    all += inside(qx, qy, 0, tail), in += inside(qx, qy, 5 * EDGE, tail);
                }
                uint32_t v = px[j * W + i], o = 0;
                for (int s = 0; s < 24; s += 8)
                    o |= (((v >> s & 255) * (uint32_t)in + 0x28 * (uint32_t)MAX(all - in, 0)) / (uint32_t)MAX(all, 1)) << s;
                px[j * W + i] = all ? (uint32_t)(all * 255 / 16) << 24 | o : 0;
            }
    }
    up = true;
    gfx_say_set(px, R(bx, by, W, H));
}

void petsay_end(void)
{
    if (up)
        gfx_say_set(NULL, R(0, 0, 0, 0));
    up = false;
    rows = 0;
}
