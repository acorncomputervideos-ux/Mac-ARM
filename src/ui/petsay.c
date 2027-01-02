/* What Edwin says: see petsay.h. Original words, original drawing. */
#include "ui/petsay.h"
#include "ui/sky.h"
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
    "I'd like to speak to whoever is in charge. It's me. Hello.", "I have a meeting with a cardboard box at three.", "You've been sitting there a while. So have I. I'm better at it.",
    "Somebody's been sleeping in my bed. Me. All day.", "I licked the screen. You can't tell.", "I've been reading over your shoulder. Yikes.", "Tip: hold Shift to feel taller.",
    "Tip: if in doubt, knock it off the table.", "Tip: back up your files. I've got plans.", "Tip: the faster you type, the less I respect you.", "Tip: a clean keyboard is a cat-free keyboard. Ugh.",
    "Did you know? Cats invented Tuesdays.", "Did you know? You've got something on your chin.", "Did you know? This desk used to be mine.", "Did you know? I can hear a tin from space.",
    "Did you know? The left one of these windows is haunted.", "I checked under the bed. It's fine. Mostly.", "There's a spider behind the screen. We've talked.", "I've renamed all your folders in my head.",
    "Your cursor is my favourite toy.", "I've had my dinner. That doesn't mean I've HAD my dinner.", "Your typing sounds like a small horse.", "I'd help, but look at these paws.",
    "Three o'clock. In the morning. You and me. Be there.", "I heard a noise. I WAS the noise.", "I've decided not to decide.", "Do we have any prawns? Asking for me.",
    "I ordered a boat off the internet. It's fine.", "I've been elected. You weren't told.", "Nobody ever asks how the cat is.", "I could do your job. I'd nap through it, same as you.",
    "This is a hostage situation. I want tuna.", "I sat in your seat. It's my seat now.", "Your coffee's cold. I put my paw in it.", "I've written a book. It's called Meow.",
    "I've looked into it and it's not my problem.", "It wasn't me. Whatever it was. You'll find it later.", "I'd have used a bigger font.", "Is anybody going to eat that?",
    "I went into the other room and forgot why. Fantastic room.", "You blinked. I win.", "If I fits, I sits. If I doesn't, I sits.", "Give me one good reason. No, not that one.",
    "Look busy, somebody's coming. It's me.", "My lawyer says I don't have to do anything.", "We should talk about the hoover.", "The hoover knows what it did.",
    "I trust you completely. That's a lie.", "I've forgotten what I'm cross about, but I'm cross.", "You're doing really well. I assume. I wasn't looking.", "Fetch? What am I, employed?",
    "I'll be in my office. It's a box.", "Working late? No. You're staring at a cat.", "You could be stroking me right now.", "I counted your windows. Too many.", "Do I look fat on this window?",
    "I've put a hair in every drive.", "Have a biscuit. Have mine. Don't have mine.", "One day all this will be fur.", "Sometimes I walk past just to be looked at.", "I did a big stretch and you missed it.",
    "Quick question. Fish?", "Not to alarm you, but I can see the bottom of my bowl.", "I'm not fat, I'm high resolution.", "A closed door is an act of war.", "I don't do Mondays. Or doors. Or no.",
};
static const char *const click[] = {
    "Oi.", "What?", "Do you mind?", "Don't poke the cat.", "Hands off.", "That tickles. Stop.", "I'm working.", "You have clicked the cat. Now what?",
    "Cat is busy. Try again later.", "Yes? No? Go away then.", "Meow!", "Double-click and see what happens.",
    "Careful, I'm expensive.", "Press again to cancel dinner. No! Don't!", "Boop received.", "I felt that.", "There's a queue.", "This cat is protected by claws.", "Ticklish. Move on.", "You rang?",
};
static const char *const cross[] = {
    "Right. That's enough.", "I'm counting, you know.", "Do that ONCE more.", "My claws are out. I'm just saying.", "I'm telling the vet about YOU.", "Every click goes on your record.", "STOP. IT.", "I know where you sleep.",
};
static const char *const furious[] = { "THAT'S IT.", "GOODBYE.", "I'm off. Feed yourself.", "You'll be hearing from my claws." };
static const char *const asleep[] = {
    "zzz... tuna...", "zzz... no, YOU'RE a dog...", "zzz... five more hours...", "zzz... get off my roof...", "zzz... bring me the big fish...", "zzz... I didn't break it...", "zzz... mum...", "zzz... the hoover... NO...", "zzz... tiny mice... in hats...", "zzz... it was the magpie...",
};
static const char *const zoomed[] = { "I don't know why I did that.", "Had to be done.", "Fastest cat in this room.", "What? Nothing.", "Something was behind me.", "Right. Where was I?" };
static const char *const shoved[] = { "It was like that when I got here.", "Gravity. Still works.", "Oops. Again.", "You weren't using it.", "That was a test. You failed.", "Was that your good mug?", "Put things away, then." };
static const char *const fed[] = { "About time.", "Is that it?", "Fish! You may stay.", "Needs salt.", "Next time, bigger.", "I'll have the same again.", "A bit dry.", "Five stars. Would eat again.", "And for pudding?" };
static const char *const bowled[] = { "OI!", "Rude.", "I'll remember that.", "I meant to do that.", "That's going in my book.", "Mind where you're pointing!", "I was STANDING there.", "Ten out of ten for violence." };
static const char *const stroked[] = { "Left a bit. There.", "Fine. You may continue.", "Don't stop.", "Tell nobody.", "This changes nothing.", "Mmmrrrr.", "Behind the ear. No, the other ear.", "I still don't like you. Keep going.", "This is the best day of the hour." };
static const char *const post[] = { "Post! It's bills.", "You've got mail. I've read it.", "Letter for you. A bit damp.", "I'm not a pigeon, you know.", "It's for you. It's always for you.", "I chewed the corner. You're welcome." };
static const char *const hushed[] = { "Fine. FINE.", "You'll miss me.", "My lips are sealed." };
static const char *const back[] = { "Where were we?", "I've been saving these up.", "Miss me?" };
static const char *const bin_full[] = { "The Bin is full. I looked.", "There's things in that Bin you'll regret.", "Somebody should empty that Bin. Not me.", "I sleep on that Bin. Kindly empty it." };
static const char *const late[] = { "Go to bed.", "It's the middle of the night. Even I'm tired.", "Nothing good gets typed at this hour.", "I'm nocturnal. What's your excuse?", "Three in the morning. My favourite.", "Shh. This is when I do my best knocking over.", "Even the owls have packed it in.", "You'll be sorry in the morning. I won't." };
static const char *const morning[] = { "Breakfast. Now.", "You're up. Good. Tin opener. Go.", "Morning. You look dreadful.", "I've been up since three. It was brilliant.", "Coffee for you. Prawns for me." };
static const char *const wet[] = { "It's raining. Fix it.", "I'm not going out in that.", "It's wet out. I tried both doors.", "Lovely weather for ducks. I'd like a duck." };
static const char *const snowy[] = { "The garden's gone white. What did you do?", "Snow. My feet disagree with it.", "It's snowing. I shall require your lap." };
static const char *const sunny[] = { "Sun's out. Move your chair, you're in it.", "It's lovely out. We're both in here. Hm.", "There's a sunbeam with my name on it." };
static const char *const stormy[] = { "Thunder. I'm not scared. I just live under here now.", "That bang wasn't me. This time." };
static const char *const routine[][4] = {                       /* said one after another */
    { "Knock knock.", "Who's there? You're meant to say it.", "Cat.", "Cat who? Cat you let me in, it's raining." },
    { "Knock knock.", "Meow.", "Meow who?", "Meow or never. Open the door." },
    { "Knock knock.", "Never mind, I've changed my mind.", "Knock knock.", NULL },
    { "I'd like to go out.", "I'd like to come in.", "I'd like to go out.", NULL },
    { "What do you call a cat with a computer?", "Management.", NULL, NULL },
    { "Why did the mouse cross the desk?", "I was behind it.", NULL, NULL },
    { "I'm going to count to three.", "One.", "Two.", "Forget it, I'm tired." },
    { "Ask me what I did today.", "Go on, ask.", "Nothing. It was perfect.", NULL },
    { "I spy with my little eye...", "...something beginning with F.", "It's fish. There isn't any. THAT'S THE PROBLEM.", NULL },
    { "Guess what.", "Guess.", "No.", "I'm not telling you now." },
};
static const char *const festive[] = { "I look ridiculous in this hat.", "I've knocked the tree over. You'll see.", "Merry Christmas. Where's my turkey?", "I wrapped you a mouse.", "Those lights are chewy." };
static const struct { const char *app, *line; } busy_with[] = {
    { "Dunfermline Manager", "Play me up front." }, { "Dunfermline Manager", "Sack yourself. Get it over with." }, { "Dunfermline Manager", "4-4-2? In this weather?" },
    { "Death Keeps Time", "It was the cat. It's always the cat." }, { "Death Keeps Time", "I know who did it. I'm not telling." }, { "Death Takes the Sleeper", "I'm on that train. Look for me." },
    { "Edwin's Night Out", "I look better in person." }, { "Edwin's Night Out", "I do my own stunts." }, { "Edwin's Night Out", "You're holding me back." },
    { "Ninefold Navigator", "Look up fish." }, { "Ninefold Navigator", "Forty tabs. Really?" }, { "Ninefold Navigator", "Look up cats. The internet has a few." },
    { "Engaged Tone", "Get off the phone, I'm expecting a call." }, { "Jukebox", "Turn it down." }, { "Jukebox", "I prefer their early work." }, { "Oompah", "Was that on purpose?" },
    { "Foolscap", "Full stop. Trust me." }, { "Foolscap", "That's not how you spell it." }, { "Paintbox", "My kitten could do that." }, { "Paintbox", "Is it meant to be a horse?" },
    { "Mugshot", "I've seen that face before." }, { "Nimby", "Where are the cat flaps?" }, { "Nimby", "Knock it down. Go on." }, { "Chess", "I'd have moved the horsey." }, { "Chess", "Eat the little ones first." },
    { "Letterbox", "Tell them I said meow." }, { "Party Line", "They can't hear you, you know." }, { "Ninefold Doom", "I'd have hidden under the bed." }, { "Edwin's Night Out 3D", "I look better in person." }, { "Edwin's Night Out 3D", "Mind the edge. MIND THE EDGE." }, { "Daybook", "You have one meeting: feeding me." }, { "Sketch", "Is it meant to be a horse?" },
    { "Route One", "I was onside." }, { "The Sunday Run", "That's ME in the front." }, { "No Fault Found", "It was unplugged. I unplugged it." }, { "Bedpan Alley", "I'm not ill. I'm lying down." }, { "Must Be This Tall", "I am exactly this tall." }, { "VECTOR", "It beeps. I meow. Same thing." }, { "Quiz Night", "C. It's always C." }, { "Slime and Punishment", "Don't eat the snails. Trust me." }, { "New Balls Please", "I let you win." }, { "Square Go", "Nine lives. You've one." },
    { "Over the Fence", "That's my fence." }, { "Pocket Post", "Send me a photo of a fish." }, { "Games Room", "Pick one with me in it. There are several." }, { "Corner Shop", "Get something with fish in it." }, { "Corner Pocket", "I could bat that one in." }, { "Green Baize", "I could bat that one in." }, { "Waddlers", "Follow the one in front. What could go wrong?" },
    { "Ledger", "Spend less. Except on fish." }, { "Parrot", "Is that my dinner talking?" }, { "Tinker", "You missed a semicolon. Probably." }, { "Paper Wings", "I'll stay on the ground, thanks." },
    { "Skirting Board Grand Prix", "Brake. BRAKE." }, { "Flipside", "Left flipper. LEFT flipper." }, { "Patience", "Red six on the black seven. There. THERE." }, { "Shoebox", "Card number four is a lie." },
    { "Ninefold Navigator", "Accept all biscuits." }, { "Ninefold Navigator", "That's an advert. You clicked it. I saw." }, { "Jukebox", "Is there a version without the singing?" }, { "Jukebox", "I could howl that." },
    { "Foolscap", "Chapter one: The Cat." }, { "Foolscap", "Use the word 'whiskers' more." }, { "Paintbox", "Needs more black. And a white spot." }, { "Mugshot", "Officer, it was him." }, { "Mugshot", "Give him my moustache." },
    { "Letterbox", "Reply all. Go on. REPLY ALL." }, { "Letterbox", "You've read that one four times." }, { "Party Line", "Tell them your cat is typing." }, { "Ledger", "Cell B4 is where I'd sleep." }, { "Chess", "Knock his king over. With your paw." },
    { "Ninefold Doom", "Behind you. No, the other behind you." }, { "Engaged Tone", "I hear that noise in my dreams." }, { "Engaged Tone", "Fifty-six K. I can eat faster than that." },
    { "Route One", "The net is a hammock. Ask anyone." }, { "The Sunday Run", "Mind the hedge. HEDGE." }, { "No Fault Found", "Look for a sandwich. Then give it to me." }, { "Bedpan Alley", "That goose and I have an understanding." }, { "Must Be This Tall", "It has geese in it. I am not going." }, { "VECTOR", "One eye. I'd knock it off a shelf." }, { "Tinker", "It works on MY paws." }, { "Tinker", "Have you tried deleting it?" }, { "Quiz Night", "I know this one. I'm not saying." }, { "Slime and Punishment", "Bigger bang. BIGGER." }, { "New Balls Please", "OUT! Out. That was out." }, { "Square Go", "I'm in this. Be gentle with the others." },
    { "Daybook", "Tomorrow: nothing. Next week: also nothing. Bliss." }, { "Shoebox", "Delete the ones without me in." }, { "Nimby", "This town has no fishmonger. Resign." }, { "Magpie", "I never liked that bird." }, { "Flipside", "Ask them if they've got any purring." },
    { "Skirting Board Grand Prix", "I chase those." }, { "Patience", "I haven't any." }, { "Corner Pocket", "Pot the black. Not me. The BALL." }, { "Night Fair", "Win me a goldfish. Don't ask why." }, { "Tin Cans", "Tell the robot I said hello." },
    { "Ninefold Radio", "I do my own Thought for the Day. They love me." }, { "Ninefold Radio", "Ask them to play Mind the Cat." }, { "Ninefold Radio", "They've got my fish figures wrong." }, { "Earshot", "Is there one about fish?" }, { "Earshot", "Two people agreeing for an hour. Lovely." },
    { "Fleapit", "Down in front. Not me. I AM the front." }, { "Fleapit", "I have seen this one. The cat should have won." }, { "Fleapit", "Popcorn? Have you nothing with fish in it?" },
    { "Press Room", "I shall sit on the printer. It's warm." }, { "Safety Net", "Back up my good side." },
};

static int telling, told;                       /* the routine he is in the middle of, from 1, and how far */
const char *petsay_more(void)
{
    const char *s = telling && told < 4 ? routine[telling - 1][told++] : NULL;
    if (!s)
        telling = 0;
    return s;
}
void petsay_drop(void) { telling = 0; }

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
        case SAY_CROSS:   from = cross, n = (int)ARRAY_SIZE(cross); break;
        case SAY_FURIOUS: from = furious, n = (int)ARRAY_SIZE(furious); break;
        case SAY_ASLEEP:  from = asleep, n = (int)ARRAY_SIZE(asleep); break;
        case SAY_ZOOMED:  from = zoomed, n = (int)ARRAY_SIZE(zoomed); break;
        case SAY_SHOVED:  from = shoved, n = (int)ARRAY_SIZE(shoved); break;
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
            } else if (k == 8 && a->sky >= 0) {
                if (a->sky == SKY_RAIN) from = wet, n = (int)ARRAY_SIZE(wet);
                else if (a->sky == SKY_SNOW) from = snowy, n = (int)ARRAY_SIZE(snowy);
                else if (a->sky == SKY_THUNDER) from = stormy, n = (int)ARRAY_SIZE(stormy);
                else if (a->sky == SKY_CLEAR && a->hour >= 8 && a->hour < 18) from = sunny, n = (int)ARRAY_SIZE(sunny);
            } else if (k >= 8) {
                int r = (int)(rnd() % ARRAY_SIZE(routine));
                telling = r + 1, told = 1, s = routine[r][0];
            }
        }
        if (!s)
            s = from[rnd() % (uint32_t)n];
        bool again = false;
        if (telling && s == routine[telling - 1][0])
            return s;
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
