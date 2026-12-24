#pragma once
/*
 * Death Keeps Time, third edition: what is in the box besides the case
 * (original; docs/TESSEL.md). Twelve short cases, an album of cigarette
 * cards that are hidden about London, press cuttings, the gramophone,
 * what has been said, and a cat. None of it says anything about the
 * murder. The album belongs to the player, not to a case: it is kept in
 * a file of its own, and nothing here changes what a saved case is.
 */
enum { CARDS = 24, CUTTINGS = 20, SHORTS = 12, ALBUM_MAGIC = 0x444b5441 };
struct album { uint32_t magic, sum, cards, cuttings, places; uint16_t strokes, heard; uint8_t stars[SHORTS]; };
static struct album AL;
static struct {
    int came_from, tune, tab, big, playing;     /* the album */
    int phase, no, who, heard, wrong, line_t, line_sp, top;     /* a short case; how far back the talk is read */
    const char *line, *toast;
    int toast_t;
    bool save;
} X;
enum { SH_LIST, SH_INTRO, SH_ROOM, SH_END };

static uint32_t album_sum(const struct album *a)
{
    uint32_t h = 2166136261u;
    const uint8_t *p = (const uint8_t *)a;
    for (uint32_t i = 8; i < sizeof *a; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static bool album_good(const struct album *a)
{
    if (a->magic != ALBUM_MAGIC || a->sum != album_sum(a) || a->cards >> CARDS || a->cuttings >> CUTTINGS)
        return false;
    for (int i = 0; i < SHORTS; i++)
        if (a->stars[i] > 3)
            return false;
    return true;
}
static void album_seal(void) { AL.magic = ALBUM_MAGIC, AL.sum = album_sum(&AL), X.save = true; }
static int bits32(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }

/* ---- the cards ---- */
static const struct card { uint8_t room; int16_t x, y; uint8_t of; int16_t cx, cy; const char *name, *back; } cards[CARDS] = {      /* where it lies; what it shows, 32 by 40 */
    { 0, 72, 86, 28, 160, 40, "The Great Dial", "Each minute the long hand moves the width of a loaf. Nobody has explained why it was measured in bread." },
    { 2, 226, 92, 9, 144, 24, "Old Barnaby", "Three tons of bell metal. He is a quarter of a tone flat, and the parish will not hear a word against him." },
    { 3, 53, 98, 5, 262, 40, "The Commodore's Perch", "Solid brass. Its owner has bitten two bishops, and was right about both." },
    { 4, 70, 6, 22, 128, 32, "The Blue Cabinet", "Ladies have been vanished in it since 1911. Most of them came back." },
    { 5, 214, 43, 26, 128, 60, "The Red Biplane", "Top speed ninety miles an hour, or a hundred and ten if one is falling." },
    { 6, 165, 116, 25, 138, 34, "The Vault", "The door weighs twenty tons, and can be moved with one finger by anybody who knows which finger." },
    { 7, 160, 107, 23, 130, 20, "Crickle Lane", "Closed in 1907. Eleven people used it, and they have all bought bicycles." },
    { 8, 232, 78, 23, 28, 44, "The Penny Machine", "Chocolate, one penny. There is still a bar in it. It is not advised." },
    { 9, 48, 76, 0, 130, 60, "14b Marrow Street", "A gentleman's fireside. The coal is delivered on Tuesdays, at four minutes past nine." },
    { 10, 240, 56, 11, 264, 48, "The Cabmen's Stove", "It has not been out since the old Queen died. Kippers are extra." },
    { 11, 280, 100, 12, 130, 18, "A Star's Mirror", "Twenty-two lamps, so that nothing whatever is hidden from the person who least wishes to see it." },
    { 12, 262, 100, 14, 254, 34, "The Three Flasks", "Red, green and blue. They mean nothing at all, and no chemist would dare to be without them." },
    { 13, 206, 88, 10, 152, 70, "The Microphone", "It hears a pin at thirty feet. Announcers are asked not to bring pins." },
    { 14, 296, 58, 16, 220, 6, "Moon over the Thames", "By arrangement with the fog, on the second Thursday of the month." },
    { 15, 98, 62, 17, 262, 22, "A Solicitor's Hats", "One for court and one for church. The third, for being elsewhere, is not shown." },
    { 16, 200, 116, 18, 56, 24, "Left Luggage", "In an ordinary year: 9,000 umbrellas, 71 violins and one goat, called for." },
    { 17, 286, 22, 6, 190, 8, "The Kitchen Dresser", "Twelve plates that are used, and twelve that are only dusted. It is worth one's place to mix them." },
    { 18, 286, 96, 4, 146, 16, "The Cuckoo", "Made in the Black Forest by a man who disliked his neighbours." },
    { 21, 60, 108, 8, 224, 28, "The Picture over the Bed", "A yacht in a calm sea. It is hung a little crooked, and so the sea is not." },
    { 22, 84, 92, 15, 250, 56, "The Microscope", "A hair looks like a tree trunk, and a crumb like the Isle of Wight." },
    { 23, 48, 98, 2, 74, 12, "The Lamp in the Square", "Lit at dusk by Mr. Hobbs, who has never seen the Square by day, and hears that it is nice." },
    { 24, 284, 58, 21, 80, 50, "Thirteen Nights", "Somebody counted them on the wall of Cell Four. He was in for eleven." },
    { 25, 256, 90, 27, 198, 30, "The Great Wheel", "It turns once in an hour, and has never been thanked." },
    { 26, 52, 62, 7, 196, 20, "The Halcyon Sun", "Eleven rays, painted by a gentleman who was paid by the ray." } };
static int card_here(void)              /* the one that lies about in this room, or -1 */
{
    for (int i = 0; i < CARDS; i++)
        if (cards[i].room == gm.room && !(AL.cards >> i & 1))
            return i;
    return -1;
}
static bool on_card(int x, int y)
{
    int c = card_here();
    return c >= 0 && x >= cards[c].x - 2 && x < cards[c].x + 8 && y >= cards[c].y - 2 && y < cards[c].y + 10;
}
static void card_picture(int c, int x, int y, int k)    /* cut out of the room itself */
{
    const uint8_t *p = art_part(r16(t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + cards[c].of * 4) + 2)), *d = p + 600;
    for (int j = 0; j < 40 * k; j++)
        for (int i = 0; i < 32 * k; i++) {
            const uint8_t *q = p + d[(cards[c].cy + j / k) * SW + cards[c].cx + i / k] * 3;
            dot(x + i, y + j, (uint32_t)(q[0] << 16 | q[1] << 8 | q[2]));
        }
}
static void draw_lying_card(void)
{
    int c = card_here();
    if (c < 0 || P.mode != M_ROOM)
        return;
    int x = cards[c].x, y = cards[c].y, t = (P.t + c * 17) % 90;
    box(x + 1, y + 1, 6, 8, 0x1c1420), box(x, y, 6, 8, 0xe8dcb8), box(x + 1, y + 1, 4, 4, 0xb84038), box(x + 2, y + 2, 2, 2, 0xf0c050);
    if (t < 9)                          /* it catches the light */
        for (int i = -4; i <= 4; i++) {
            int k = (5 - iabs(i)) * (5 - iabs(t - 4)) * 9;
            add_dot(x + 5 + i, y, k, k, k), add_dot(x + 5, y + i, k, k, k);
        }
}

/* ---- something said that is not in the story ---- */
static void say_own(int sp, const char *s)      /* a zero after the last script is the end of one */
{
    P.pc = (int)(story_part(3) - story_part(2)) - 1, P.sp = 0;
    P.speaker = sp, P.line = s, P.say_page = 0, P.wait = W_SAY, P.walking = 0, P.pend_verb = -1;
    fresh_page();
}

/* ---- Edwin: he has his own business in every part of London ---- */
static struct { bool here; int x, y, to, t, left; } Cat;
static const char *const cat_art[3][14] = {
    { "k..............k.k..", "kk.............kkkk.", ".k.............kkyk.", ".kk...........kkkkkk", "..kkkkkkkkkkkkkkkkk.", "...kkkkkkkkkkkkwk...", "...kkkkkkkkkkkwwk...", "...kkkkkkkkkkkkk....", "...kkk.....kkkk.....", "..kk.kk...kk..kk....", "..k...k...k....k....", 0 },
    { ".k.............k.k..", "kk.............kkkk.", "k..............kkyk.", "kk............kkkkkk", ".kkkkkkkkkkkkkkkkkk.", "...kkkkkkkkkkkkwk...", "...kkkkkkkkkkkwwk...", "...kkkkkkkkkkkkk....", "...kkk.....kkk......", "....kk......kk......", "....k........k......", 0 },
    { "...........k...k....", "...........kk.kk....", "...........kkkkk....", "...........kykyk....", "...........kkkkk....", "............kkk.....", "...........kkwwk....", "..........kkkwwk....", ".........kkkkkwk....", ".........kkkkkkk....", "........kkkkkkkk....", "....kk..kkkkkkkk....", ".....kkkkkkk.kkk....", 0 } };
static void cat_enter(void)             /* is he here? now and then */
{
    uint32_t h = ((uint32_t)gm.ticks * 31u + (uint32_t)gm.room * 977u + (uint32_t)P.t) * 2654435761u >> 24;
    Cat.here = !nohero() && R.nwalk && gm.room != 19 && gm.room < 27 && h % 5 == 0;
    if (!Cat.here)
        return;
    int a = R.walk[0].x, b = R.walk[R.nwalk - 1].x, lo, hi;
    Cat.x = gm.x > (a + b) / 2 ? a + 12 : b - 12;
    band(Cat.x, &lo, &hi);
    Cat.y = (lo + hi) / 2, Cat.to = (a + b) / 2 + (int)(h % 60) - 30, Cat.t = 0, Cat.left = 3;
}
static void cat_tick(void)
{
    if (!Cat.here)
        return;
    if (Cat.t > 0) {                    /* sitting */
        Cat.t--;
        return;
    }
    if (iabs(Cat.x - Cat.to) < 2) {
        int a = R.walk[0].x, b = R.walk[R.nwalk - 1].x;
        if (Cat.left-- <= 0) {
            Cat.here = false;
            return;
        }
        Cat.t = 120 + (P.t * 37 & 127);
        Cat.to = Cat.left ? a + 14 + (P.t * 53 & 0x7fff) % (b - a > 40 ? b - a - 28 : 12) : a + 4;
        return;
    }
    if (P.t & 1) {
        int lo, hi;
        Cat.x += Cat.x < Cat.to ? 1 : -1;
        band(Cat.x, &lo, &hi);
        int y = (lo + hi) / 2;
        Cat.y += (y > Cat.y) - (y < Cat.y);
    }
}
static bool on_cat(int x, int y) { return Cat.here && P.mode == M_ROOM && iabs(x - Cat.x) < 10 && y <= Cat.y && y > Cat.y - 14; }
static void draw_cat(int x, int y, int pose, bool left, int lift)
{
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; cat_art[pose][j]; j++) {
            int n = 0;
            while (cat_art[pose][n])
                n++;
            for (int i = 0; i < 20; i++) {
                char c = cat_art[pose][j][i];
                int px = x + (left ? 10 - i : i - 10), py = y - n + j + lift;
                if (c == '.' || (unsigned)px >= SW || (unsigned)py >= RH || (front && front[py * SW + px] > y))
                    continue;
                if (!pass)
                    for (int k = 0; k < 4; k++) {       /* a rim of light: he is black, and so is London */
                        int qx = px + (k == 0) - (k == 1), qy = py + (k == 2) - (k == 3);
                        if ((unsigned)qx < SW && (unsigned)qy < RH)
                            scr[qy][qx] = mix(scr[qy][qx], 0x8088a8, 110);
                    }
                else
                    scr[py][px] = c == 'w' ? 0xf4f0f0 : c == 'y' ? (P.t % 97 < 4 ? 0x181420 : 0xc8e050) : j < 5 ? 0x201c2c : 0x14101c;
            }
        }
}
static void draw_edwin(void) { draw_cat(Cat.x, Cat.y, Cat.t ? 2 : P.t / 4 & 1, Cat.t ? P.t / 200 & 1 : Cat.to < Cat.x, 0); }
static void stroke_cat(void)
{
    static const char *const s[] = { "Good evening, Edwin. You are out late. So am I.", "He has a white spot below the chin, like a dress shirt. We understand one another.", "He permits it. He has given me eleven seconds.",
        "I do not know how he comes to be here. I do not think that he would tell me.", "He purrs at about twenty-five to the second. I have timed it, and he let me.", "He looks at the whole matter, and washes one paw. It is a point of view.",
        "He was at the last place, too. One of us is being followed.", "No fish, Edwin. I have only a watch. No, you may not." };
    if (AL.strokes < 60000)
        AL.strokes++;
    album_seal();
    if (Cat.t < 40)
        Cat.t = 40;
    say_own(0, s[(AL.strokes - 1) & 7]);
}

/* ---- press cuttings: what the player may be proud of ---- */
static const struct { const char *head, *how; } cuttings[CUTTINGS] = {
    { "CASE CLOSED", "Come to the end." }, { "EVERY STRING TIED", "End it with every string." }, { "YARD RED IN THE FACE", "Every wrong ending." }, { "RIGHT FIRST TIME", "No wrong arrests." },
    { "BEFORE THE MILK CAME", "End it inside two hours." }, { "BULGING POCKETS", "Carry twelve things." }, { "SEEN ABOUT TOWN", "Go to fifteen places." }, { "NO CORNER UNSEEN", "Go to twenty-six places." },
    { "KNOWS EVERYBODY", "Speak with twenty." }, { "CAT IS PLEASED", "Stroke Edwin." }, { "NINE LIVES", "Stroke Edwin nine times." }, { "WHAT IS THIS?", "Find a cigarette card." },
    { "HALF A SET", "Find twelve cards." }, { "THE WHOLE SET", "Find all twenty-four." }, { "SHORT WORK", "Solve a short case." }, { "THE CASEBOOK", "Solve all twelve." },
    { "NOT ONE MISTAKE", "Three stars, all twelve." }, { "WINS AT PARLOUR", "Win the parlour game." }, { "NOT A GENTLE WIN", "Win a Proper Game of it." }, { "NEEDLE WORN OUT", "Hear all ten records." } };
static void cutting(int i)
{
    if (AL.cuttings >> i & 1)
        return;
    AL.cuttings |= 1u << i;
    X.toast = cuttings[i].head, X.toast_t = 110;
    album_seal();
    play_sound(4);
}
static int people_met(void)
{
    int n = 0;
    for (int i = 1; i < 31; i++)
        n += is_met(i);
    return n;
}
static void extras_tick(void)
{
    if (X.toast_t)
        X.toast_t--;
    if (X.line_t)
        X.line_t--;
    if (P.mode == M_ROOM) {
        cat_tick();
        if (!(AL.places >> gm.room & 1))
            AL.places |= 1u << gm.room, album_seal();
    }
    if (P.t & 15 || X.toast_t)          /* one at a time */
        return;
    int solved = 0, stars = 0, places = bits32(AL.places), found = bits32(AL.cards), ends = 0;
    for (int i = 0; i < SHORTS; i++)
        solved += AL.stars[i] > 0, stars += AL.stars[i];
    for (int i = 0; i < r16(t_ends); i++)
        ends += flag(r16(t_ends + 2 + i * 2));
    bool end = P.mode == M_CREDITS, box_won = P.mode == M_PARLOUR && J.phase == QP_END && MH.over && !MH.winner;
    bool so[CUTTINGS] = { end, end && tied() == r16(t_links), end && ends == r16(t_ends), end && !ends, end && gm.ticks < 2 * 60 * 1200, P.mode == M_ROOM && gm.nitems >= 12, places >= 15, places >= 26,
        P.mode == M_ROOM && people_met() >= 20, AL.strokes > 0, AL.strokes >= 9, found > 0, found >= 12, found == CARDS, solved > 0, solved == SHORTS, stars == SHORTS * 3, box_won, box_won && MH.level, (AL.heard & 0x7fe) == 0x7fe };
    for (int i = 0; i < CUTTINGS; i++)
        if (so[i] && !(AL.cuttings >> i & 1)) {
            cutting(i);
            return;
        }
}
static void draw_toast(void)
{
    if (!X.toast_t || P.mode == M_TITLES)
        return;
    int k = lim(lim(110 - X.toast_t, 0, 8), 0, X.toast_t), w = text_w(X.toast, 40) + 16, w2 = text_w("For the album:", 20) + 16, y = 6 - (8 - k) * 4;
    w = w > w2 ? w : w2;
    box(SW - w - 6, y + 2, w, 25, 0x140c18), box(SW - w - 8, y, w, 25, 0xe8e0cc), box(SW - w - 8, y + 24, w, 1, 0xa89c84);
    text(SW - w, y + 1, "For the album:", 20, 0x8c5c54, 1), text(SW - w, y + 11, X.toast, 40, 0x201c20, 1);
}

/* ---- the twelve short cases ----
 * Four people each say a thing. One of them has said what one of the four
 * facts will not allow. Everybody plays themselves, and nobody is dead. */
struct small_case { const char *name, *intro, *fact[4]; struct { uint8_t sp; const char *say; } who[4]; uint8_t room, liar, breaks; const char *truth; };
static const struct small_case shorts[SHORTS] = {
    { "The Vanishing Gin", "Mrs. Lawes put down a full bottle of gin at ten o'clock. At eleven it was an empty one. Mrs. Lawes is calm. It is the calm before something.",
      { "It has rained without a stop since nine o'clock.", "The band played from ten until eleven, with no rest.", "The bottle stood on the top shelf, behind the bar.", "All the lamps on the stage went out at half past ten." },
      { { 16, "I was at the piano, ten until eleven. Both hands. Ask the piano." }, { 7, "I sang until the lamps went out. And then I sang in the dark. It hides the faces." },
        { 20, "I was out on my cab, all the evening. Feel that hat. It weighs a stone." }, { 8, "I stood in the street from ten until eleven, for the air. I had no umbrella. Look, my coat is as dry as a biscuit." } }, 7, 3, 0,
      "It had rained since nine. An hour in it with no umbrella, and a dry coat? The Doctor was never in the street. He was behind the bar, upon a stool, seeing to the patient." },
    { "The Cold Pie", "A steak and kidney pie was put out for Friday. It is Thursday, and there is a dish. Mrs. Pettigrew has locked the kitchen door, with everybody on this side of it.",
      { "Mrs. Pettigrew was at evensong from seven to eight.", "The oven has been lit since six o'clock.", "The kitchen clock stopped at twenty past seven.", "There is no gravy on the back stairs." },
      { { 9, "I was in the third pew until eight. I prayed for that pastry by name." }, { 17, "I looked in at a quarter to eight, by the kitchen clock. The pie was there then. It was looking at me." },
        { 4, "I was decanting the port. One does not leave port. It notices." }, { 3, "I came in for a warm at the oven, at seven. Two minutes. It might have been two." } }, 6, 1, 2,
      "The clock had stopped at twenty past seven. It cannot have told Elsie a quarter to eight. She had not looked at it, because she was looking at the pie. She gave half to the Constable, who was cold. Mrs. Pettigrew has decided to be proud of them." },
    { "Three O'Clock", "A gold watch has gone from Mr. Finch's window. It was there at five minutes to three. At five past, there was only the velvet.",
      { "The bell on the shop door rings when it is opened.", "The glass of the window has not been touched.", "Every clock in the shop strikes the hour together.", "The watch does not go. It has not gone since 1919." },
      { { 10, "I was at the bench, with the glass in my eye. I see nothing so but wheels. It is very restful." }, { 12, "I came in at two, for a mainspring, and rang the bell twice, because I liked it." },
        { 25, "I looked in from the street. I look in every day. I am waiting for the price to come down." }, { 24, "I was in the shop upon the stroke of three. It was so quiet that I could hear the dust settle." } }, 13, 3, 2,
      "Quiet, upon the stroke of three, among forty clocks? The Great Zambini was not listening. He was busy with his sleeve. He says that it is a habit, and has given it back, together with my own." },
    { "A Message in Red", "Somebody has written upon the glass, in lip-rouge: YOU WERE FLAT. Miss Ivy is not angry. She only wishes to know who has such good ears.",
      { "The rouge was bought today, at six o'clock.", "The room was locked until seven.", "Madame Olga does not write in English.", "The words are as high up as a tall man's nose." },
      { { 21, "I write nothing. In my country one who writes on mirrors is sent to look after geese." }, { 26, "I came for my umbrella at eight. I keep accounts, not opinions." },
        { 27, "I swept in here at half past six, sir. The glass was clean as a button, I'd swear to it." }, { 16, "Me? If the lady is flat, I play flat. That's what a band is for." } }, 12, 2, 1,
      "The room was locked until seven, and he swept it at half past six? The Sergeant-Major was in here later than that. He has sung bass for the Buffs, he could bear it no longer, and he is now taking Miss Ivy to supper." },
    { "The New Word", "At breakfast the parrot said a word. The Vicar was there. The Vicar has gone home. Who taught it to him?",
      { "He must hear a thing twenty times before he says it.", "From nine at night, beneath his cloth, he sleeps.", "The Captain has lost his voice, since Tuesday.", "He said the word for the first time this morning." },
      { { 5, "I put the cloth on him at nine. He was as pure as snow, for a parrot." }, { 6, "(He whispers.) I cannot even order an egg." },
        { 8, "I said it once. I had sat upon a fork. Once is not teaching." }, { 4, "He was practising it at eleven last night, my lady, beneath his cloth. I heard him distinctly." } }, 5, 3, 1,
      "Beneath his cloth he sleeps, and practises nothing. Stokes had been polishing the silver beside the cage all the week, and had thought himself alone. It is a good deal of silver." },
    { "The Umbrella", "Inspector Grubb left his umbrella in the hall, whole. He has come back for it, and it is not whole. He has asked me not to laugh.",
      { "The rain began at four o'clock, and was over by five.", "The umbrella has red mud on it, from the Park.", "The Inspector is large. It is a large umbrella.", "The front door was not locked." },
      { { 3, "I never touched it, sir. And I was never near any ducks." }, { 9, "I have an umbrella of my own, thank you, and it was my mother's." },
        { 1, "It was I. I took it home at six, in the pouring rain, and I sat on it in the car. I am so sorry." }, { 17, "I dusted the stand at three. It was quite well then. I mean the umbrella." } }, 3, 2, 0,
      "At six there was no rain to be poured upon. Freddie was being kind, to spare somebody who had borrowed it in the Park, for a lady, and had met with a swan. I name nobody. The Constable has offered to buy another." },
    { "The Wrong Bag", "Madame Olga gave in one bag, and was given back another. Hers held her jewels. This one holds a brass doorstop in the shape of a pig.",
      { "The bag with the pig weighs half a hundredweight.", "Left Luggage was shut from eight until 8.20.", "The two bags are alike, down to the label.", "The station clock is right." },
      { { 15, "I shut at eight for my tea, and I was back at twenty past. I have never lost a bag. I have only had them move." }, { 25, "I carried nothing. I am off the platforms these nineteen years." },
        { 18, "Eh? A pig? I came to hear the engine. It's the only thing I can." }, { 21, "I ran here with this very bag beneath one arm, and my hat-box in the other hand. I did not put it down once!" } }, 18, 3, 0,
      "Half a hundredweight, beneath one arm, at a run? What she ran with was light. There were no jewels. There has been no jewel since Odessa; but a lady may lose what she has not got, if the railway will pay for it. I have bought the pig." },
    { "A Shilling Short", "The cabmen keep their tea money in a tin. Tonight there is a shilling less in it than there was, and nobody is looking at anybody.",
      { "The stove was out from nine until ten.", "The lid is stiff, and wants two good hands.", "Mr. Dole broke his wrist on Sunday.", "The kettle holds eleven cups." },
      { { 18, "I can't open a door, let alone a tin. Look at it. It rings when I walk." }, { 15, "I had a cup at half past ten, and I put in my penny. I have a receipt." },
        { 20, "Half past nine? I was here, sir, on this bench, with my boots off, toasting my toes at the stove." }, { 27, "I came at ten, and stood by while they lit it. Somebody had to give the orders." } }, 11, 2, 0,
      "At half past nine there was nothing to toast them at. Mr. Noakes was at the tin. He had lent the shilling to a fare who was crying, and had meant to put it back before he was asked. He has it here. It is all in pennies." },
    { "A Damp Ghost", "Something walks on the old platform at night, and moans. The men will not go down there. I went down there. It is damp.",
      { "The ghost leaves the print of a slipper, size nine.", "The stairs have been bricked up since 1907.", "The last train goes by at half past twelve.", "There is a smell of fried onions." },
      { { 23, "I don't hold with ghosts. I take an eleven, and they're nailed." }, { 24, "I came down the stairs at one, to see it for myself. It passed through me like a cold thought." },
        { 25, "I look after the lamps. I've seen nothing, and I've seen it every night." }, { 29, "I was winding, up above. If it had come up to me I'd have given it an oily rag." } }, 23, 1, 1,
      "Nobody comes down stairs that are bricked up. The Great Zambini came by the tunnel, in his slippers, as he has every night. He is rehearsing. He would rather that it were a ghost than that they should hear how it is done." },
    { "The Sneeze", "At seventeen minutes past nine all England heard a sneeze, in the middle of the fat stock prices. The B.B.C. does not sneeze.",
      { "Nobody went in or out from nine until ten.", "The piano was locked, and the key is lost.", "The microphone hears nothing outside the room.", "The announcer had been given a rose." },
      { { 19, "I read on. One does not sneeze during pigs." }, { 16, "I was in there, playing the piano for him, very low. A sort of a cushion for the pigs." },
        { 7, "I stood outside, below the red lamp, and held my breath until ten. I have the lungs for it." }, { 12, "I was at home, beside the wireless. I said 'Bless you'. It seemed only right." } }, 10, 1, 1,
      "He was in the room, but he played nothing: the piano was locked. Mr. Lamont had crept in for a quiet hour behind it, on the carpet, where nobody had swept since the General Strike. The B.B.C. has bought a broom." },
    { "The White Rabbit", "The Great Zambini put a rabbit into a hat, and took out a hat. He is much upset. It was not that trick.",
      { "The rabbit is white, and leaves its hairs.", "The trapdoor can be heard in the gallery.", "The stage lamp was out from seven until eight.", "It is a large rabbit, and it had had its dinner." },
      { { 24, "I said the word, and it went. The word has never worked before. I am afraid to say it again." }, { 27, "I was on this spot from seven until eight, sir, reading the cricket by the lamp above the stage." },
        { 28, "Not I, darling. Oil from head to foot, look, and not one hair on it." }, { 21, "I was beneath the stage, in thought. Nobody opened the trap. I would have been thought upon." } }, 22, 1, 2,
      "The lamp was out. Nobody read the cricket. The Sergeant-Major had the rabbit beneath his tunic, and was walking it up and down, because it had looked cold. They are to be allowed to see one another on Sundays." },
    { "No More Cake", "There was to be a cake, at seven, and a surprise. At seven there was a surprise. There was no cake. Mrs. Lawes has lit a cigarette, and has asked me to be quick.",
      { "From six until seven the band drowned every word.", "The icing on the cake was blue.", "Nobody has dared to count the candles.", "The back room has one key, and Gus has it." },
      { { 2, "That on my moustache? That is ink. Blue ink. I was signing something." }, { 16, "The key has been in my pocket all night. I can feel it. I sat on it." },
        { 11, "I was by the bar at half past six, and I heard the Inspector say to somebody: 'Just the one small slice.' Quite clearly." }, { 22, "I never saw nothing, dear. I was having a smoke." } }, 7, 2, 0,
      "Nobody heard anything clearly at half past six. Mr. Pottle had eaten a slice himself, to be sure that it was wholesome, and hoped that we would look at the Inspector. So had the Inspector. So, it appears, had Gus; and there was one piece left, in a handbag. 'Well,' says Mrs. Lawes, 'it was my cake.' Many happy returns." } };
static const char *const short_no[4] = { "No. That may be odd, and it may be true.", "Those two can both be so. Try again: which story cannot?", "He would enjoy that, the Inspector. It is not proof.", "I do not see it. When I do not see it, it is as a rule not there." };
static int sort_mark(int y) { return y >= 147 && y < 187 ? (y - 147) / 10 : -1; }
static int short_x(int i) { return 44 + i * 77; }
static void short_say(int sp, const char *s)
{
    int at[24], len[24], n = wrap(s, 250, at, len, 24);
    X.line = s, X.line_sp = sp, X.line_t = 50 + length(s) * (P.speed == 0 ? 3 : 2);
    if (n)
        play_voice(sp, s, at[n - 1] + len[n - 1]);
}
static void draw_star(int x, int y, uint32_t c)
{
    static const uint8_t s[7] = { 8, 8, 127, 62, 28, 54, 34 };
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++)
            if (s[j] >> i & 1)
                dot(x + i, y + j, c);
}
static void centred(int y, const char *s, uint32_t c, int k) { text(SW / 2 - text_w(s, 99) * k / 2, y, s, 99, c, k); }
static int short_at(int x, int y) { return x >= 24 && x < 296 && y >= 58 && y < 58 + 6 * 17 ? (y - 58) / 17 + (x >= 160) * 6 : -1; }
static void draw_short(void)
{
    const struct small_case *c = &shorts[X.no];
    if (X.phase == SH_LIST) {
        int over = short_at(P.mx, P.my);
        film_feet = false, film_frame(), film_feet = true;
        centred(24, "THE SHORT CASES", 0xe8b860, 2);
        for (int i = 0; i < SHORTS; i++) {
            int x = 26 + i / 6 * 136, y = 59 + i % 6 * 17;
            raised(x - 2, y, 132, 15, over == i ? 0x6c4438 : 0x302034, false);
            text(x + 2, y + 1, shorts[i].name, 40, over == i ? 0xfff0c0 : 0xe0d0b8, 1);
            for (int k = 0; k < 3; k++)
                draw_star(x + 104 + k * 9, y + 4, k < AL.stars[i] ? 0xf0b840 : 0x44343c);
        }
        centred(161, "In each, somebody says what cannot be true.", 0xb8a8c0, 1);
        button(136, 174, 48, 13, "back", P.my >= 172 && P.my < 188);
        return;
    }
    if (X.phase != SH_ROOM) {
        bool end = X.phase == SH_END;
        film_frame();
        centred(26, end ? "THE TRUTH" : c->name, 0xe8b860, text_w(c->name, 99) > 130 && !end ? 1 : 2);
        int at[24], len[24], n = wrap(end ? c->truth : c->intro, 262, at, len, 24), y = (end ? 98 : 104) - n * 6;
        for (int i = 0; i < n; i++)
            text(SW / 2 - text_w((end ? c->truth : c->intro) + at[i], len[i]) / 2, y + i * 12, (end ? c->truth : c->intro) + at[i], len[i], 0xf0e4c8, 1);
        for (int k = 0; end && k < 3; k++)
            draw_star(SW / 2 - 16 + k * 13, 158, k < 3 - lim(X.wrong, 0, 2) ? 0xf0b840 : 0x44343c);
        if (P.t & 16)
            centred(168, end ? "click to go on" : "click to hear them", 0x9c8468, 1);
        return;
    }
    picture(r16(t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + c->room * 4) + 2));
    for (int i = 0; i < 3; i++)
        R.tint[i] = 235;
    for (int i = 0; i < 4; i++) {
        int sp = c->who[i].sp, f = X.line_t > 8 && X.line_sp == sp ? 1 + (P.t / 3 & 1) : (P.t + sp * 37) % 83 < 3 ? 3 : 0, x = short_x(i);
        figure(2 + sp, f, x, 141, i > 1);
        if (X.who == i)
            for (int k = 0; k < 5; k++)
                box(x - 4 + k, 78 + k + (P.t >> 3 & 1), 9 - k * 2, 1, 0xffd860);
        else if (!(X.heard >> i & 1) && P.t & 16)
            text_edged(x - 2, 72, "?", 1, 0xffffff, 1);
    }
    if (X.line_t > 0) {
        int at[24], len[24], n = wrap(X.line, 250, at, len, 24), cx = 160, most = 0;
        for (int i = 0; i < 4; i++)
            if (c->who[i].sp == X.line_sp)
                cx = short_x(i);
        for (int i = 0; i < n; i++)
            most = lim(text_w(X.line + at[i], len[i]), most, 999);
        cx = lim(cx, most / 2 + 7, SW - most / 2 - 7);
        speech_plate(cx, 66 - n * 11, most, n, speaker_colour(X.line_sp));
        for (int i = 0; i < n; i++)
            text_edged(cx - text_w(X.line + at[i], len[i]) / 2, 66 - n * 11 + i * 11, X.line + at[i], len[i], speaker_colour(X.line_sp), 1);
    }
    bar_(RH);
    for (int i = 0; i < 4; i++) {
        bool on = sort_mark(P.my) == i && X.who >= 0;
        if (on)
            shade(2, 148 + i * 10, SW - 4, 11, 0x5c3440, 0x40242e);
        for (int d = 0; d < 5; d++)
            box(9 - (d < 3 ? d : 4 - d), 151 + i * 10 + d, (d < 3 ? d : 4 - d) * 2 + 1, 1, on ? 0xffe08c : 0xb08848);
        text(16, 147 + i * 10, c->fact[i], 99, on ? 0xffe08c : 0xe0d4bc, 1);
    }
    text(8, 188, X.who < 0 ? "Click them, and hear what they say." : "Which fact will not allow it? Or hear another.", 99, 0x9c84b0, 1);
    button(279, 187, 39, 12, "leave", P.my >= 187 && P.mx > 280);
}
static void short_open(void)
{
    if (P.mode != M_ALBUM && P.mode != M_SHORT)
        X.came_from = P.mode, X.tune = P.music;
    P.mode = M_SHORT, X.phase = SH_LIST, X.line_t = 0;
    play_music(P.music = 5);
}
static void extras_close(void)
{
    X.line_t = 0;
    if (X.came_from == M_TITLE)
        to_title();
    else
        P.mode = X.came_from, play_music(P.music = X.tune);
}
static void short_click(int x, int y)
{
    const struct small_case *c = &shorts[X.no];
    if (X.phase == SH_LIST) {
        int k = short_at(x, y);
        if (k >= 0)
            X.no = k, X.phase = SH_INTRO, X.who = -1, X.heard = X.wrong = 0, X.line_t = 0, play_sound(4);
        else if (y >= 172)
            extras_close(), play_sound(0);
    } else if (X.phase == SH_INTRO) {
        X.phase = SH_ROOM, play_music(P.music = 1 + X.no % 6);
    } else if (X.phase == SH_END) {
        X.phase = SH_LIST, play_music(P.music = 5);
    } else if (y >= 187 && x > 280) {
        X.phase = SH_LIST, X.line_t = 0, play_music(P.music = 5), play_sound(0);
    } else if (y < RH) {
        for (int i = 0; i < 4; i++)
            if (iabs(x - short_x(i)) < 20 && y > 76)
                X.who = i, X.heard |= 1 << i, short_say(c->who[i].sp, c->who[i].say);
    } else if (sort_mark(y) >= 0 && X.who >= 0) {
        if (X.who == c->liar && sort_mark(y) == c->breaks) {
            int s = 3 - lim(X.wrong, 0, 2);
            X.phase = SH_END, X.line_t = 0, play_sound(1);
            if (AL.stars[X.no] < s)
                AL.stars[X.no] = (uint8_t)s;
            album_seal();
        } else {
            X.wrong++, play_sound(7);
            short_say(0, short_no[(X.wrong - 1) & 3]);
        }
    }
}

/* ---- the album ---- */
static const char *const album_tabs[4] = { "Cards", "Cuttings", "Records", "close" };
static const char *const records[11] = { 0, "Marrow Street", "The Fog Comes Down", "At Number Nine", "Halcyon Nights", "Wheels and Springs", "Mr. Tessel Explains", "Death Keeps Time", "Ringing Changes", "A Fast Small Car", "Up the Tower" };
static int album_tab(int x, int y) { return y >= 5 && y < 21 && x >= 8 && x < 312 ? (x - 8) / 76 : -1; }
static int album_card(int x, int y) { return x >= 8 && x < 312 && y >= 28 && y < 28 + 3 * 47 && (x - 8) % 38 < 34 ? (y - 28) / 47 * 8 + (x - 8) / 38 : -1; }
static int album_record(int x, int y) { return x >= 150 && x < 306 && y >= 32 && y < 32 + 150 ? (y - 32) / 15 + 1 : -1; }
static void album_open(void)
{
    if (P.mode != M_ALBUM && P.mode != M_SHORT)
        X.came_from = P.mode, X.tune = P.music;
    P.mode = M_ALBUM, X.big = -1, X.tab = 0, X.playing = 0;
}
static void draw_album(void)
{
    char s[80];
    for (int y = 0; y < SH; y++)        /* green leather */
        for (int x = 0; x < SW; x++)
            scr[y][x] = ((uint32_t)(x * 7919 + y * 104729) * 2654435761u >> 29) < 2 ? 0x203c30 : 0x24483a;
    box(4, 22, 312, 174, 0x3c3028), box(5, 23, 310, 172, 0xd8c8a4);
    for (int i = 0; i < 4; i++) {
        bool on = i == X.tab, over = album_tab(P.mx, P.my) == i;
        box(8 + i * 76, on ? 5 : 8, 72, on ? 19 : 14, i == 3 ? 0x5c2c2c : on ? 0xd8c8a4 : over ? 0xa89468 : 0x88785c);
        text(8 + i * 76 + 36 - text_w(album_tabs[i], 20) / 2, 9, album_tabs[i], 20, i == 3 ? over ? 0xffe08c : 0xe8d0b0 : 0x2c2018, 1);
    }
    if (X.tab == 0) {
        int over = album_card(P.mx, P.my);
        for (int i = 0; i < CARDS; i++) {
            int x = 8 + i % 8 * 38, y = 28 + i / 8 * 47;
            bool have = AL.cards >> i & 1;
            box(x + 1, y + 1, 34, 44, 0x907c58), box(x, y, 34, 44, have ? over == i ? 0xffffff : 0xf4ecd8 : over == i ? 0xccb88c : 0xc0ac84);
            if (have)
                card_picture(i, x + 1, y + 1, 1);
            else
                ksnprintf(s, sizeof s, "%d", i + 1), text(x + 17 - text_w(s, 3) / 2, y + 16, s, 3, 0x988460, 1);
        }
        ksnprintf(s, sizeof s, "LONDON BY NIGHT, a series of 24. You have %d.", bits32(AL.cards));
        const char *t = s;
        if (over >= 0 && !(AL.cards >> over & 1)) {
            static char q[80];
            if (AL.places >> cards[over].room & 1)
                ksnprintf(q, sizeof q, "Look again in: %s", str(r16(t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + cards[over].room * 4))));
            else
                ksnprintf(q, sizeof q, "It is somewhere that you have not been.");
            t = q;
        } else if (over >= 0) {
            t = cards[over].name;
        }
        text(160 - text_w(t, 80) / 2, 174, t, 80, 0x3c2c20, 1);
        if (X.big >= 0) {
            const struct card *c = &cards[X.big];
            box(24, 40, 276, 108, 0x14100c), box(20, 36, 276, 108, 0xf4ecd8), box(22, 38, 272, 104, 0xb03830), box(24, 40, 268, 100, 0xf4ecd8);
            box(29, 47, 66, 86, 0x3c2c20), card_picture(X.big, 30, 50, 2);
            ksnprintf(s, sizeof s, "No. %d of 24", X.big + 1);
            text(104, 46, s, 40, 0xa08c64, 1), text(104, 58, c->name, 40, 0xa02c30, 1), box(104, 70, 178, 1, 0xd0c0a0);
            para(104, 76, 178, c->back, 0x2c2018, true);
        }
    } else if (X.tab == 1) {
        for (int i = 0; i < CUTTINGS; i++) {
            int x = 9 + i / 10 * 152, y = 27 + i % 10 * 16;
            bool have = AL.cuttings >> i & 1;
            box(x + 1, y + 1, 149, 14, 0xa8946c), box(x, y, 149, 14, have ? 0xf4f0e0 : 0xc8b48c);
            text(x + 4, y + 1, have ? cuttings[i].head : cuttings[i].how, 60, have ? 0x181418 : 0x786440, 1);
        }
    } else {
        for (int i = 1; i <= 10; i++) {
            bool on = X.playing == i, over = album_record(P.mx, P.my) == i;
            box(150, 32 + (i - 1) * 15, 156, 13, on ? 0x8c2c38 : over ? 0xf4ecd4 : 0xc8b48c);
            text(156, 32 + (i - 1) * 15, records[i], 40, on ? 0xfff0d0 : 0x2c2018, 1);
            if (AL.heard >> i & 1)
                draw_star(294, 35 + (i - 1) * 15, on ? 0xf0b840 : 0xa07c40);
        }
        for (int y = -46; y <= 46; y++)         /* the record goes round */
            for (int x = -46; x <= 46; x++) {
                int d = x * x + y * y;
                if (d < 2116) {
                    int a = X.playing ? P.t * 7 : 0, v = (x * sn8(a) + y * sn8(a + 64)) / 64;
                    uint32_t c = d < 200 ? (v > 2 ? 0xc84848 : 0xa83038) : d < 10 ? 0 : (d / 90 & 1) ? 0x1c181c : 0x282428;
                    if (d >= 200 && iabs(v) < 3 + d / 400)
                        c = mix(c, 0xffffff, 28);
                    dot(74 + x, 104 + y, d < 6 ? 0xe8dcc0 : c);
                }
            }
        for (int i = 0; i < 46; i++)
            box(122 - (X.playing ? i * 26 / 46 : i * 4 / 46), 52 + i, 3, 2, 0xc8a040);
        box(117, 46, 12, 12, 0x8c6828), box(119, 48, 8, 8, 0xe0b850);
        text(74 - text_w("Gus Lamont", 40) / 2, 154, "Gus Lamont", 40, 0x3c2c20, 1), text(76 - text_w("and his Thursday Men", 40) / 2, 164, "and his Thursday Men", 40, 0x3c2c20, 1);
        text(74 - text_w(X.playing ? "(click again to stop)" : "(click a record)", 40) / 2, 178, X.playing ? "(click again to stop)" : "(click a record)", 40, 0x786440, 1);
    }
}
static void album_click(int x, int y)
{
    int t = album_tab(x, y), c = album_card(x, y), r = album_record(x, y);
    if (X.big >= 0) {
        X.big = -1;
        return;
    }
    if (t >= 0)
        play_sound(0);
    if (t == 3)
        extras_close();
    else if (t >= 0)
        X.tab = t;
    else if (X.tab == 0 && c >= 0 && AL.cards >> c & 1)
        X.big = c, play_sound(0);
    else if (X.tab == 2 && r > 0) {
        X.playing = X.playing == r ? 0 : r;
        play_music(P.music = X.playing);
        if (X.playing && !(AL.heard >> r & 1))
            AL.heard |= (uint16_t)(1u << r), album_seal();
    }
}

/* ---- what has been said ---- */
static void log_open(void)
{
    if (P.mode == M_ROOM)
        P.mode = M_LOG, X.top = 0, P.walking = 0, P.pend_verb = -1, P.verb = P.held = -1;
}
static void draw_log(void)              /* the newest at the bottom, and back from there */
{
    shade(0, 0, SW, SH, 0x20141f, 0x140c18), shade(0, 0, SW, 14, 0x4c2c3c, 0x301c2a), box(0, 14, SW, 1, BRASS);
    int y = 184;
    for (int i = X.top; i < said_n && y > 18; i++) {
        const struct utter *u = &said_[(said_at - 1 - i) & (SAID - 1)];
        int h = para(0, 0, 226, u->line, 0, false);
        y -= h + 3;
        if (i & 1)
            shade(4, lim(y + 1, 16, SH), SW - 8, h + 2 - (y < 15 ? 15 - y : 0), 0x2c1c2a, 0x2c1c2a);
        for (int k = 0, at[24], len[24], n = wrap(u->line, 226, at, len, 24); k < n; k++)
            if (y + k * 10 > 15)
                text(86, y + k * 10, u->line + at[k], len[k], 0xe8dcc8, 1);
        if (y > 15)
            text(8, y, speaker_name(u->sp), 14, speaker_colour(u->sp), 1);
    }
    if (!said_n)
        centred(90, "Nothing yet. It is early.", 0x9c8468, 1);
    shade(0, 0, SW, 14, 0x4c2c3c, 0x301c2a), box(0, 14, SW, 1, BRASS);
    text(8, 0, "What has been said", 40, 0xe8b860, 1), button(279, 1, 39, 12, "close", P.my < 14);
    bar_(185);
    button(3, 187, 48, 12, "earlier", X.top < said_n - 1 ? P.my >= 187 && P.mx < 160 : 3), button(275, 187, 43, 12, "later", X.top ? P.my >= 187 && P.mx >= 160 : 3);
}
static void log_move(int by) { X.top = lim(X.top + by, 0, said_n ? said_n - 1 : 0); }
static void log_click(int x, int y)
{
    if (y < 15)
        P.mode = M_ROOM;
    else
        log_move(x < SW / 2 ? 4 : -4);
    play_sound(0);
}

/* ---- the keys, for all of these ---- */
static void extras_key(int c)
{
    if (P.mode == M_LOG) {
        if (c == 30 || c == 28)
            log_move(1);
        else if (c == 31 || c == 29)
            log_move(-1);
        else if (c == 11 || c == 12)
            log_move(c == 11 ? 6 : -6);
        else
            P.mode = M_ROOM;
    } else if (P.mode == M_ALBUM) {
        if (X.big >= 0)
            X.big = -1;
        else if (c == 28 || c == 29)
            X.tab = (X.tab + (c == 29 ? 1 : 2)) % 3;
        else if (c == 27)
            extras_close();
    } else if (X.phase == SH_LIST) {
        if (c == 27)
            extras_close();
    } else if (X.phase != SH_ROOM) {
        short_click(0, 0);
    } else if (c == 27) {
        X.phase = SH_LIST, X.line_t = 0, play_music(P.music = 5);
    } else if (c >= '1' && c <= '4') {
        short_click(short_x(c - '1'), 100);
    } else if (c == ' ') {
        X.line_t = 0;
    }
}
