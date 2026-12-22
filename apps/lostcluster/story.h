#pragma once
/*
 * Lost Cluster - the story, and the engine that tells it (0.82; original
 * writing and code; docs/NATIVE.md). Nothing here is the Toolbox's:
 * tests/host/test_story.c plays it from beginning to end.
 *
 * The program calls st_start() and st_command(line); the story answers
 * through st_say(text), a paragraph at a time.
 */
#include <stdbool.h>
#include <stdint.h>

static void st_say(const char *text);

enum { R_DESKTOP, R_BIN, R_MENUBAR, R_HALL, R_TRACKS, R_NINE, R_FOUNDRY, R_CLIP, R_GATE, R_SYSTEM, R_JAR, R_ROM, R_KEYS, R_SOUND, R_NIGHT,
       R_PORTS, NROOMS, R_ME = 50, R_GONE = 51 };
enum { D_N, D_S, D_E, D_W, D_U, D_D, NDIRS };
static const char *const st_dirs[NDIRS] = { "north", "south", "east", "west", "up", "down" };
struct st_room { const char *name, *text; int8_t to[NDIRS]; int8_t mx, my; };   /* mx, my: its place on the map */
#define NO -1
static const struct st_room st_room[NROOMS] = {
    [R_DESKTOP] = { "The Desktop",
        "A plain the colour of a wet afternoon runs to the horizon, printed all over with small grey dots. Icons stand about on it like old "
        "stones, their names worn thin. A ladder climbs to the Menu Bar, high above. The Bin squats to the east, the keyboard lies in terraces "
        "to the west, a folder stands open on a stair going down, and to the south you can smell the sea.",
        { NO, R_PORTS, R_BIN, R_KEYS, R_MENUBAR, R_HALL }, 2, 1 },
    [R_BIN] = { "In the Bin",
        "Ribbed metal walls, a round of grey light overhead, and soft drifts of things nobody wanted. It rumbles contentedly from time to time, "
        "like something that has dined well. The way out is west.", { NO, NO, NO, R_DESKTOP, NO, NO }, 3, 1 },
    [R_MENUBAR] = { "The Menu Bar",
        "You are on a long white shelf above the world. Words hang from it, File and Edit and the rest, each with its blind rolled up. At the far "
        "end stands the Clock, in a brass case with a little door in its back. The ladder goes down.", { NO, NO, NO, NO, NO, R_DESKTOP }, 2, 0 },
    [R_HALL] = { "The Filing Hall",
        "Oak drawers rise out of sight on every side, each with a card in a brass holder. This is the Catalogue: everything on the disk has its "
        "place here, or had. A desk stands in the middle under a green lamp. Doors lead north to the Tracks, east to the Foundry, west to the "
        "Clipboard and south to a gate. The stair goes up.", { R_TRACKS, R_GATE, R_FOUNDRY, R_CLIP, R_DESKTOP, NO }, 2, 3 },
    [R_TRACKS] = { "The Tracks",
        "A vast brown disk turns under you without a sound, scored in rings so fine they shimmer. The hall is to the south.",
        { R_NINE, R_HALL, NO, NO, NO, NO }, 2, 2 },
    [R_NINE] = { "Sector Nine",
        "The far side of the disk, where the head has not been for years. Dust lies in the grooves like snow in a ploughed field. The only way is "
        "back, south.", { NO, R_TRACKS, NO, NO, NO, NO }, 3, 2 },
    [R_FOUNDRY] = { "The Type Foundry",
        "Heat, and a smell of hot metal. Trays of letters line the walls from Aa to Zz, every one the right way round only in a mirror. A crucible "
        "mutters on the fire. The hall is west.", { NO, NO, NO, R_HALL, NO, NO }, 3, 3 },
    [R_CLIP] = { "The Clipboard",
        "A very small, very clean room, with one shelf in it. A notice reads: ONE THING AT A TIME. TO MAKE ANOTHER, PUT IT ON THE SHELF AND SAY "
        "COPY. The hall is east.", { NO, NO, R_HALL, NO, NO, NO }, 1, 3 },
    [R_GATE] = { "The Gate",
        "An iron gate, and over it in iron letters: SYSTEM. DO NOT MOVE. It is not clear whether this means the things inside or you. The hall is "
        "north; the gate is to the south.", { R_HALL, R_SYSTEM, NO, NO, NO, NO }, 2, 4 },
    [R_SYSTEM] = { "The System",
        "A round chamber, humming. This is where everything is decided, and it looks like a boiler room. A heavy door marked QUARANTINE is to the "
        "west, steps are worn into the stone going down, and the gate is north.", { R_GATE, NO, NO, R_JAR, NO, R_ROM }, 2, 5 },
    [R_JAR] = { "Quarantine",
        "Shelves of empty jars, their labels faded: things that were caught here once. The door is east.", { NO, NO, R_SYSTEM, NO, NO, NO }, 1, 5 },
    [R_ROM] = { "The Cellar",
        "Solid stone, and cold. Words are cut into the walls, the first words the computer ever knew, deep enough that nobody will ever change "
        "them. The steps go up.", { NO, NO, NO, NO, R_SYSTEM, NO }, 2, 6 },
    [R_KEYS] = { "The Key Terraces",
        "Broad square steps go down in rows, each with a letter as tall as you are. Crumbs the size of boulders have collected in between. The "
        "desktop is east, and there is a small padded door to the north.", { R_SOUND, NO, R_DESKTOP, NO, NO, NO }, 1, 1 },
    [R_SOUND] = { "The Sound Room",
        "Quilted walls, a single bell on a stand, and so quiet that you can hear yourself being executed, one instruction after another. The door "
        "is south.", { NO, R_KEYS, NO, NO, NO, NO }, 1, 0 },
    [R_NIGHT] = { "Night",
        "There is no desktop. There is only the dark, and stars, coming towards you out of the middle of it and going by without a sound. The time "
        "floats past, in letters taller than a house. Anything at all would break the spell.", { NO, NO, NO, NO, NO, NO }, 3, 0 },
    [R_PORTS] = { "The Ports",
        "A stone quay with sockets along it like the mouths of drains, each with a little brass picture over it: a telephone, a screen, a printer. "
        "Beyond them is cable, a long dark way of it, and then whatever there is outside. The desktop is north.",
        { R_DESKTOP, NO, NO, NO, NO, NO }, 2, 2 },
};

enum { O_NOTE, O_PAPERS, O_PAGE1, O_PAGE2, O_PAGE3, O_LETTER, O_CARD, O_KEYCAP, O_PASS, O_BATTERY, O_COPY, O_WHISTLE, O_TILE, O_CLOCK, O_INDEX,
       O_SERIF, O_GUARD, O_VIRUS, O_JAR, O_BEEP, O_SPOOLER, O_CAT, O_GAP, O_DRAWER, O_WORDS, O_SHELF, O_BELL, O_CRUMBS, O_ICONS, O_STARS,
       O_CRUCIBLE, O_LAMP, O_PURGE, O_SOCKETS, NOBJS };
struct st_obj { const char *words, *name, *text; int8_t at; bool take; };       /* words: what it may be called, " a b c " */
static const struct st_obj st_obj[NOBJS] = {
    [O_NOTE] = { " note message paper ", "a yellow note",
        "\"To whoever is still running in there. This computer goes to the tip in the morning. Gran wrote me a letter on it, the last week, and I "
        "never found it to print. I know it's only a machine. But if anybody is in there: please. Sam.\"", R_DESKTOP, true },
    [O_PAPERS] = { " papers drift drifts rubbish trash things scraps ", "drifts of paper", "", R_BIN, false },
    [O_PAGE1] = { " page1 first page pages fragment fragments piece pieces beginning scrap ", "the first piece of a letter", "It begins, \"Dear Sam,\" in round, careful words. The rest is torn "
        "away: not in anger. Neatly, along the line of a cluster.", R_GONE, true },
    [O_PAGE2] = { " page2 second page pages fragment fragments piece pieces middle ", "the second piece of a letter", "The middle of something: \"...so I have put down the recipe for the ginger cake, "
        "because nobody ever asks until...\" It stops there.", R_NINE, true },
    [O_PAGE3] = { " page3 third page pages fragment fragments piece pieces end last scrap pale paper ", "the last piece of a letter", "Only an ending: \"...and that is all I wanted to say, really. "
        "All my love, always, Gran.\"", R_NIGHT, true },
    [O_LETTER] = { " letter whole gran's grans ", "Gran's letter", "It is whole. It is not yours to read, and you find you do not want to. It is Sam's.", R_GONE, true },
    [O_CARD] = { " card catalogue-card index-card ", "a catalogue card", "LETTER TO SAM. One file, three clusters. Written in violet ink, in a hand that shook a little.",
        R_GONE, true },
    [O_KEYCAP] = { " e key keycap letter-e cap ", "a loose letter E", "A key the size of a paving stone and as light as a biscuit. E: the one that wears out first.", R_KEYS, true },
    [O_PASS] = { " pass permit plate word ", "a pass", "A bar of bright new type. Held to a mirror it says PLEASE.", R_GONE, true },
    [O_BATTERY] = { " battery cell ", "a battery", "A fat little battery, still warm with life.", R_SOUND, true },
    [O_COPY] = { " copy battery-copy spare-battery second-battery duplicate ", "a copy of the battery", "Exactly like the other one. There is no use asking which is real.", R_GONE, true },
    [O_WHISTLE] = { " whistle ", "a small silver whistle", "It is marked ALERT.", R_GONE, true },
    [O_TILE] = { " tile spare sector-tile slab ", "a spare tile", "A smooth brown tile, curved a little, wrapped in waxed paper marked SPARE SECTOR.", R_ROM, true },
    [O_CLOCK] = { " clock time ", "the Clock", "", R_MENUBAR, false },
    [O_INDEX] = { " librarian index miss-index miss lady woman ink fingers cardigan ", "Miss Index", "A thin, upright person in a grey cardigan, with a pencil in her hair. She keeps "
        "her hands folded. When she turns a card you see why: her fingers are stained with violet ink.", R_HALL, false },
    [O_SERIF] = { " serif old-serif typesetter caster man smith ", "Old Serif", "He is broad at the foot and broad at the shoulder, and has small neat ends to all his strokes.", R_FOUNDRY, false },
    [O_GUARD] = { " guard sentinel gatekeeper soldier ", "the Guard", "He is made entirely of rules. There is a moustache, but it is regulation.", R_GATE, false },
    [O_VIRUS] = { " virus creature thing prisoner ", "the Virus", "Small, round and bright green, with a great many hands. It waves with nine of them.", R_JAR, false },
    [O_JAR] = { " jar lid glass ", "the last full jar", "", R_JAR, false },
    [O_BEEP] = { " beep boy alert sound ", "Beep", "A round, anxious person in a striped jersey, always about to say something and always the same thing.", R_SOUND, false },
    [O_SPOOLER] = { " spooler ferryman boatman boat sailor ", "the Spooler", "An old man in a flat boat, winding paper from one reel to another. He has been told "
        "that the printer is ready. He has been told that before.", R_PORTS, false },
    [O_CAT] = { " cat edwin kitty puss animal spot ", "a black cat", "Edwin goes where Edwin likes. He is black all over, but for a white spot under his neck. Nobody knows how Edwin got in, and nobody has liked to ask.", R_DESKTOP, false },
    [O_GAP] = { " gap hole bad-sector sector pit ", "a gap in the Tracks", "", R_TRACKS, false },
    [O_DRAWER] = { " drawer drawers catalogue catalog desk cards ", "the catalogue drawers", "", R_HALL, false },
    [O_WORDS] = { " words walls carving carvings writing wall ", "the words in the wall", "WAKE. LOOK. IF THERE IS A DISK, READ IT. IF THERE IS NOT, ASK FOR ONE NICELY. And lower down, smaller, where a mason might "
        "sign: NOTHING IS LOST WHILE SOMEBODY IS LOOKING.", R_ROM, false },
    [O_SHELF] = { " shelf notice ", "the shelf", "", R_CLIP, false },
    [O_BELL] = { " bell stand ", "the bell", "It has never been rung. That is what Beep is for.", R_SOUND, false },
    [O_CRUMBS] = { " crumbs crumb boulders biscuit ", "the crumbs", "Ginger cake, by the smell. Somebody used to have her tea here.", R_KEYS, false },
    [O_ICONS] = { " icons icon stones names ", "the icons", "Recipes. Christmas list. Bridge club. Photographs (none). Letter to the council, letter to the council, letter to the "
        "council (final).", R_DESKTOP, false },
    [O_STARS] = { " stars star dark night sky ", "the stars", "They come, and they go by. There is something pale drifting among them.", R_NIGHT, false },
    [O_CRUCIBLE] = { " crucible fire metal letters trays tray type ", "the crucible", "Bright metal, rolling slowly. One tray on the wall is empty: the one for small e's.", R_FOUNDRY, false },
    [O_LAMP] = { " lamp light ", "the green lamp", "It lights a ledger, open at a page headed TO BE PURGED: ANYTHING NOT OPENED IN TEN YEARS. The list is long. One line of it "
        "has been scratched out in violet ink.", R_HALL, false },
    [O_PURGE] = { " ledger list purge ledgers ", "the ledger", "TO BE PURGED: ANYTHING NOT OPENED IN TEN YEARS. The list is long. One line of it has been scratched out, very thoroughly, in "
        "violet ink. You can just make out an S.", R_HALL, false },
    [O_SOCKETS] = { " sockets socket cable port quay sea ", "the sockets", "The one with the printer over it is polished with use, though not lately.", R_PORTS, false },
};

/* everything that changes: saved, restored and undone as one piece */
static struct st_state {
    uint32_t magic;
    int8_t room, at[NOBJS], shelf, clock, waited, jar_open, gate_open, knows, over, won, told, hog;
    int16_t moves, score;
    uint32_t seen;                      /* rooms, by bit */
    uint32_t done;                      /* things scored, by bit */
} st, st_before;
enum { ST_MAGIC = 0x4c433031, ST_MOST = 100 };
enum { P_NOTE, P_PAGE1, P_PASS, P_GATE, P_CLOCK, P_COPY, P_NIGHT, P_TILE, P_PAGE2, P_PAGE3, P_JAR, P_JOIN, P_WHO, P_PRINT, NPOINTS };
static const int8_t st_points[NPOINTS] = { 2, 5, 8, 5, 8, 8, 8, 8, 6, 8, 6, 8, 10, 10 };
static int st_it = -1;
static bool st_taking;                   /* the thing meant is one not carried yet */
static bool st_can_undo;

/* ---- small strings ---- */
static int st_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static bool st_eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static bool st_in(const char *word, const char *list)           /* list: " a b c " */
{
    int n = st_len(word);
    if (!n)
        return false;
    for (const char *p = list; *p; p++)
        if (*p == ' ') {
            int i = 0;
            while (i < n && p[1 + i] == word[i])
                i++;
            if (i == n && p[1 + i] == ' ')
                return true;
        }
    return false;
}
static char st_buf[1200];
static int st_n;
static void st_add(const char *s) { while (*s && st_n < (int)sizeof st_buf - 1) st_buf[st_n++] = *s++; st_buf[st_n] = 0; }
static void st_num(int v)
{
    char d[12];
    int n = 0;
    do
        d[n++] = (char)('0' + v % 10);
    while (v /= 10);
    while (n) {
        char c[2] = { d[--n], 0 };
        st_add(c);
    }
}
static void st_flush(void)
{
    if (st_n)
        st_say(st_buf);
    st_n = 0;
    st_buf[0] = 0;
}

/* ---- the world ---- */
static bool st_here(int o) { return st.at[o] == st.room || st.at[o] == R_ME || (o == O_VIRUS && st.at[o] == st.room); }
static bool st_have(int o) { return st.at[o] == R_ME; }
static void st_point(int p)
{
    if (!(st.done >> p & 1)) {
        st.done |= 1u << p;
        st.score = (int16_t)(st.score + st_points[p]);
    }
}

static void st_look(bool full)
{
    const struct st_room *r = &st_room[st.room];
    st_add("*");
    st_add(r->name);
    st_flush();
    if (full)
        st_say(r->text);
    if (st.room == R_MENUBAR)
        st_say(st.clock ? "The Clock is going, loudly, and looking pleased with itself." : "The Clock has stopped, at seven minutes past three.");
    if (st.room == R_TRACKS)
        st_say(st.at[O_TILE] == R_GONE ? "A new tile, a little darker than the rest, bridges the bad sector. The way north is open."
                                       : "To the north a whole sector has gone bad: there is a gap there with nothing at all in it, not even dark. It is one tile wide, and too wide to jump.");
    if (st.room == R_GATE)
        st_say(st.gate_open ? "The Guard stands beside the open gate and looks straight through you, politely." : "The Guard stands in front of the gate, which is shut.");
    if (st.room == R_HALL)
        st_say(st.won || st.knows ? "Miss Index sits at the desk. Her hands are not folded any more." : "Miss Index sits at the desk, very straight, with her hands folded.");
    if (st.room == R_FOUNDRY)
        st_say("Old Serif, the typesetter, looks up from the bench.");
    if (st.room == R_SOUND)
        st_say("Beep is sitting beside the bell with his knees together.");
    if (st.room == R_JAR)
        st_say(st.jar_open ? "The Virus is sitting on the shelf beside its open jar, swinging several legs." : "One jar is not empty. Something small and green is pressed against the glass, waving.");
    if (st.room == R_PORTS)
        st_say("The Spooler waits in his boat under the picture of the printer.");
    if (st.room == R_NIGHT && st.at[O_PAGE3] == R_NIGHT)
        st_say("Far off among the stars a scrap of paper turns over and over, asleep.");
    if (st.at[O_CAT] == st.room)
        st_say("A black cat is walking by, on business of his own.");
    if (st.room == R_CLIP && st.shelf >= 0) {
        st_add("On the shelf is ");
        st_add(st_obj[st.shelf].name);
        st_add(".");
        st_flush();
    }
    int n = 0;
    for (int o = 0; o < NOBJS; o++)
        if (st_obj[o].take && st.at[o] == st.room && o != O_PAGE3) {
            st_add(n++ ? ", and " : "You can see ");
            st_add(st_obj[o].name);
        }
    if (n) {
        st_add(st.room == R_KEYS && n == 1 && st.at[O_KEYCAP] == R_KEYS ? ", tilted out of its row." : " here.");
        st_flush();
    }
}

static void st_enter(int r)
{
    bool been = st.seen >> r & 1;
    st.room = (int8_t)r;
    st.seen |= 1u << r;
    st.waited = 0;
    st_look(!been);
}

static void st_start(void)
{
    st = (struct st_state){ .magic = ST_MAGIC, .room = R_DESKTOP, .shelf = -1 };
    for (int o = 0; o < NOBJS; o++)
        st.at[o] = st_obj[o].at;
    st_it = -1;
    st_can_undo = false;
    st_say("*LOST CLUSTER");
    st_say("Somebody has switched the computer on. That has not happened for a long time: there is dust in the light. You are a very small program, "
           "and until a moment ago you were not running. Now you are, and you can see your hands. You must be here to do something.");
    st_say("(Type what you would like to do: LOOK, EXAMINE THE NOTE, GO DOWN, TALK TO somebody. HELP says more, and HINT helps when you are stuck.)");
    st_enter(R_DESKTOP);
}

/* ---- the people ---- */
struct st_topic { int8_t who; const char *words, *says; };
static const struct st_topic st_topic[] = {
    { O_INDEX, " letter file sam gran page pieces fragments ", "\"LETTER TO SAM,\" says Miss Index, without looking it up. \"Three clusters. The first went out with the rubbish. The second is on the far side of the "
        "Tracks. The third...\" She straightens a pencil. \"The third has no address. It is only ever found when nobody is doing anything.\" She stops, as if she has said too much. \"The "
        "card is missing. I can't think who would have done that.\"" },
    { O_INDEX, " ink violet fingers hands stain ", "\"One gets ink on one's fingers,\" says Miss Index, \"in a library.\" She folds them again, quickly." },
    { O_INDEX, " purge ledger list ", "\"Every month a purge comes through. Anything nobody has opened in ten years. It has no feelings about it. It has no feelings about anything.\" She looks at the lamp. \"I do.\"" },
    { O_INDEX, " virus creature quarantine ", "\"It got in on a floppy disk in 1991 and drew a smiling face on the accounts. She laughed for a week. They put it in a jar.\"" },
    { O_INDEX, " card catalogue drawer ", "\"There is a card for everything,\" says Miss Index. \"Nearly everything.\"" },
    { O_SERIF, " pass guard gate system permit ", "\"The Guard? He'll want a pass. I'd cast you one, it's only one word, but look.\" He tips up an empty tray. \"Not a small e left in the shop. "
        "Bring me an E, any size, and I'll cut it down.\"" },
    { O_SERIF, " e letter tray metal ", "\"It's the e's that go first. Everybody wants them and nobody brings them back.\"" },
    { O_SERIF, " ink violet ", "\"Violet? Not ours. We're black, all of us. That's a writing ink, that is: somebody who works with a pen.\"" },
    { O_SERIF, " index librarian ", "\"Soft as butter, under the cardigan,\" says Old Serif. \"Don't say I said.\"" },
    { O_GUARD, " pass permit gate system ", "\"No admittance without a pass,\" says the Guard. \"The pass must say the right word.\" He thinks. \"You would be amazed how few people think of it.\"" },
    { O_GUARD, " letter ", "\"Nothing of that kind has gone through this gate,\" says the Guard. \"Except the once,\" says the moustache." },
    { O_GUARD, " index librarian ink ", "\"Miss Index has a pass of her own. She came through one night, with a parcel in waxed paper, and went down to the cellar. I made a note of it. Then I lost the note.\"" },
    { O_VIRUS, " letter file pages pieces fragments ", "\"Bring me the bits!\" says the Virus. \"Joining on to things is what I DO. All three, mind. And I'll want both sides of the glass to be the outside.\"" },
    { O_VIRUS, " who thief ink violet librarian index ", "\"I see everything in here, there's nothing else to do. Somebody came by at night with a candle, crying a bit. Tall. Cardigan. Purple fingers. She said good evening to me. "
        "Nobody says good evening to me.\"" },
    { O_VIRUS, " jar glass lid out ", "\"It only opens from your side,\" says the Virus. \"I won't do anything. I'll do ONE thing. It'll be a nice thing.\"" },
    { O_BEEP, " battery cell clock ", "\"You can borrow it,\" says Beep, \"if you're quick. I feel funny without it. If you bring it back I'll give you my whistle. I've got two.\"" },
    { O_BEEP, " whistle ", "\"It wakes ANYBODY,\" says Beep. \"I'm not allowed it at night.\"" },
    { O_BEEP, " letter ", "\"Beep,\" says Beep, sadly. He had hoped it would be something he could help with." },
    { O_CLOCK, " battery time stopped ", "\"If I had a battery,\" says the Clock, faintly, \"there would be time for everything. Even for doing nothing. Nobody can do nothing, you know, unless there's time for it.\"" },
    { O_CLOCK, " night stars nothing saver ", "\"When nobody does anything on the Desktop,\" says the Clock, \"for long enough, the night comes down. It's very beautiful. It needs me, of course.\"" },
    { O_SPOOLER, " letter print printer file ", "\"I'll take it across,\" says the Spooler. \"But I'll need to see the card. No card, no such file: that's the rule, and I've seen some things in this boat that weren't files.\"" },
    { O_SPOOLER, " card ", "\"The library has the cards. If one's missing, ask yourself who'd want it missing. Then ask them. Kindly.\"" },
    { O_CAT, " letter ", "The cat considers this and goes on walking." },
};
static const struct { int8_t who; const char *says; } st_hello[] = {
    { O_INDEX, "\"Quietly, please,\" says Miss Index, though there is nobody else here. \"What did you want to ask about?\"" },
    { O_SERIF, "\"Mind the metal, it's hot,\" says Old Serif. \"You'll be wanting a pass, I expect. They all do, in the end.\"" },
    { O_GUARD, "\"Halt,\" says the Guard, to somebody who is not moving. \"Have you a pass?\"" },
    { O_VIRUS, "\"Hello hello hello hello,\" says the Virus. \"Sorry. I do that. What do you want to know?\"" },
    { O_BEEP, "\"Beep!\" says Beep. Then, more quietly: \"Sorry. Was there something?\"" },
    { O_CLOCK, "\"Is it still seven minutes past three?\" asks the Clock." },
    { O_SPOOLER, "\"Anything to declare?\" says the Spooler. \"Anything to print? No? I'll wait. I'm good at that.\"" },
    { O_CAT, "The cat stops, leans on your leg, and goes on." },
};
static bool st_person(int o)
{
    for (unsigned i = 0; i < sizeof st_hello / sizeof st_hello[0]; i++)
        if (st_hello[i].who == o)
            return true;
    return false;
}
static void st_talk(int who, const char *topic)
{
    if (!st_person(who)) {
        st_say("It has nothing to say to you.");
        return;
    }
    if (who == O_CLOCK && st.clock && !(topic && st_in(topic, " night stars nothing saver "))) {
        st_say("\"Can't stop,\" says the Clock, with enormous satisfaction. \"There's time for everything now. You might even try doing nothing, down on the Desktop. Just wait.\"");
        return;
    }
    if (who == O_INDEX && st.knows) {
        st_say("\"Take it to the ferry,\" says Miss Index. \"Before it gets light.\"");
        return;
    }
    if (topic) {
        for (unsigned i = 0; i < sizeof st_topic / sizeof st_topic[0]; i++)
            if (st_topic[i].who == who && st_in(topic, st_topic[i].words)) {
                st_say(st_topic[i].says);
                return;
            }
        st_say(who == O_CAT ? "The cat has an opinion, and keeps it to himself." : "There is a shrug. That is not something anybody here knows about.");
        return;
    }
    for (unsigned i = 0; i < sizeof st_hello / sizeof st_hello[0]; i++)
        if (st_hello[i].who == who)
            st_say(st_hello[i].says);
    if (who != O_CAT)
        st_say("(You can ASK about things: the letter, for one.)");
}

static void st_accuse(int who)
{
    if (who == O_INDEX && st_here(O_INDEX)) {
        if (st.knows) {
            st_say("There is no need to say it twice.");
        } else if (!st_have(O_LETTER) && !(st.done >> P_JOIN & 1)) {
            st_say("\"And if I had,\" says Miss Index, very quietly, \"would you know what to do with it? Bring me the letter whole, and ask me again.\"");
        } else {
            st.knows = 1;
            st.at[O_CARD] = R_ME;
            st_point(P_WHO);
            st_say("Miss Index looks at the letter for a long moment. Then she unfolds her hands, and they are violet to the wrist.");
            st_say("\"It was on the list,\" she says. \"Ten years unopened. The purge was coming down the hall. I could not stop it, but it only takes whole files, so I made it not a whole file. "
                   "I tore it, and I hid it, and I scratched out the line, and I took the card so nobody could be made to say. Then there was never anybody to give it to.\"");
            st_say("She takes a card from her cardigan pocket and puts it in your hand. \"I should like it to be sent,\" says Miss Index.");
        }
    } else if (who == O_VIRUS && st_here(who)) {
        st_say("\"Me? I've been in a JAR,\" says the Virus, reasonably.");
    } else if (who >= 0 && st_person(who) && st_here(who)) {
        st_say("You get a hurt look, and it is deserved. It was not them. Who uses a pen, in here? Who would mind?");
    } else {
        st_say("You had better say that to somebody's face.");
    }
}

static void st_wake(void)               /* out of the night */
{
    st_say("And it is day: grey dots, small print, a cat.");
    st_enter(R_DESKTOP);
}

static void st_take(int o)
{
    if (o == O_PAGE3 && st.room == R_NIGHT && st.at[o] == R_NIGHT) {
        st_say("You reach for it, and it drifts away, still asleep. Everything here is asleep. It would take something loud to bring it down.");
        return;
    }
    if (st_have(o)) {
        st_say("You have that already.");
        return;
    }
    if (st.room == R_CLIP && st.shelf == o) {
        st.shelf = -1;
        st.at[o] = R_ME;
        st_say("You lift it off the shelf, and the shelf is clean again.");
        return;
    }
    if (o == O_PAPERS) {
        st_say(st.at[O_PAGE1] == R_GONE && !(st.done >> P_PAGE1 & 1) ? "There is too much of it to carry. You could search it." : "You have had the best of it.");
        return;
    }
    if (o == O_CAT) {
        st_say("The cat allows himself to be picked up, regards you, and pours himself back on to the floor.");
        return;
    }
    if (st_person(o)) {
        st_say("People are not for taking.");
        return;
    }
    if (o == O_JAR) {
        st_say("It is fixed to the shelf. The lid is not.");
        return;
    }
    if (!st_obj[o].take) {
        st_say("That stays where it is.");
        return;
    }
    if (o == O_BATTERY && st.clock == 1 && st.room == R_MENUBAR)
        st.clock = 0;
    if (o == O_COPY && st.clock == 2 && st.room == R_MENUBAR)
        st.clock = 0;
    st.at[o] = R_ME;
    if (o == O_PAGE2)
        st_point(P_PAGE2);
    if (o == O_BATTERY && st.room == R_SOUND) {
        st_say("\"You can BORROW it,\" says Beep, going a little pale. \"Bring it back, and I'll give you my whistle.\"");
        return;
    }
    st_say(o == O_KEYCAP ? "It comes away with a click. The terrace looks surprised." : "Taken.");
}

static void st_give(int o, int who)
{
    if (!st_have(o)) {
        st_say("You haven't got that.");
        return;
    }
    if (who == O_JAR)
        who = O_VIRUS;
    switch (who) {
    case O_SERIF:
        if (o == O_KEYCAP) {
            st.at[o] = R_GONE;
            st.at[O_PASS] = R_ME;
            st_point(P_PASS);
            st_say("\"That's a big one,\" says Old Serif, and drops it into the crucible. He pours, taps, files, blows on it, and hands you a bar of bright type. \"There. One word. It's the only one he listens to.\"");
            return;
        }
        break;
    case O_GUARD:
        if (o == O_PASS) {
            st.gate_open = 1;
            st_point(P_GATE);
            st_say("The Guard holds the pass up to his polished helmet and reads it there. His face does something it has not done for years. \"Well,\" he says, \"since you ask,\" and gives it back, and "
                   "opens the gate.");
            return;
        }
        break;
    case O_BEEP:
        if (o == O_BATTERY || o == O_COPY) {
            if (st.at[O_WHISTLE] != R_GONE) {
                st_say("\"I've got one, thanks,\" says Beep. \"Two would make me LOUD.\"");
                return;
            }
            st.at[o] = R_GONE;
            st.at[O_WHISTLE] = R_ME;
            st_say("Beep pops it in, goes pink, and says \"BEEP!\" so well that the walls puff out dust. \"Here,\" he says, and gives you a small silver whistle.");
            return;
        }
        break;
    case O_VIRUS:
        if (o == O_PAGE1 || o == O_PAGE2 || o == O_PAGE3) {
            if (!st.jar_open) {
                st_say("You hold it to the glass. The Virus presses all its hands to the other side. \"Lid,\" it says. \"Lid!\"");
            } else if (st_have(O_PAGE1) && st_have(O_PAGE2) && st_have(O_PAGE3)) {
                st.at[O_PAGE1] = st.at[O_PAGE2] = st.at[O_PAGE3] = R_GONE;
                st.at[O_LETTER] = R_ME;
                st_point(P_JOIN);
                st_say("The Virus takes the three pieces, and for once it does not say anything at all. Its hands go along the edges like a very small sewing machine. When it gives them back they are one letter, and "
                       "you cannot find the joins.");
                st_say("\"There,\" says the Virus. \"First thing I ever did that nobody wanted undone.\" It sniffs. \"There's violet ink on these edges, you know. Whoever tore it writes with a pen. I'd have a kind word with them.\"");
            } else {
                st_say("\"That's a bit,\" says the Virus. \"I want ALL the bits. Three. I'm very quick but I'm not magic.\"");
            }
            return;
        }
        break;
    case O_SPOOLER:
        if (o == O_LETTER || o == O_CARD) {
            if (!st_have(O_LETTER)) {
                st_say("\"That's the card,\" says the Spooler. \"Where's the letter?\"");
            } else if (!st_have(O_CARD)) {
                st_say("The Spooler turns the letter over and back. \"It's a beauty. But there's no card for it, and no card means no such file. Somebody has that card.\"");
            } else {
                st.at[O_LETTER] = st.at[O_CARD] = R_GONE;
                st.over = st.won = 1;
                st_point(P_PRINT);
                st_say("The Spooler reads the card, and then the letter goes into the boat, and he winds, and the boat slides into the dark of the cable. You wait on the quay. You wait for some time.");
                st_say("Then, from very far away and outside, comes a noise you have never heard before: a grumble, a clunk, and a long, slow, zipping rasp, line after line after line.");
                st_say("It stops. A chair scrapes. Nobody says anything for so long that the stars nearly come out.");
                st_say("\"Oh, Gran,\" says somebody, outside. And then, after a while, in a different voice: \"Mum? Don't put this one in the car. No. I'm keeping it.\"");
                st_say("*THE END");
                st_add("You did it in ");
                st_num(st.moves);
                st_add(" moves, with ");
                st_num(st.score);
                st_add(" points of 100. (RESTART begins again.)");
                st_flush();
            }
            return;
        }
        break;
    case O_CAT:
        st_say("The cat sniffs it. It is not fish.");
        return;
    case O_CLOCK:
        break;
    }
    if (who == O_INDEX && (o == O_LETTER || o == O_PAGE1 || o == O_PAGE2 || o == O_PAGE3))
        st_say("Miss Index looks at it and away again, quickly. \"I couldn't say who would do such a thing,\" she says, and puts her hands under the desk.");
    else if (who == O_CLOCK || !st_person(who))
        st_say("Nothing comes of that.");
    else
        st_say("It is kindly looked at, and kindly given back.");
}

static void st_put(int o, int in)
{
    if (!st_have(o)) {
        st_say("You haven't got that.");
        return;
    }
    if (in == O_CLOCK) {
        if (o != O_BATTERY && o != O_COPY) {
            st_say("It does not fit the little door in the back.");
        } else if (st.clock) {
            st_say("It has one, and is making the most of it.");
        } else {
            st.at[o] = R_GONE;
            st.clock = o == O_BATTERY ? 1 : 2;
            st_point(P_CLOCK);
            st_say("You click the battery into the little door. For a moment there is nothing. Then the Clock coughs, says \"TICK,\" and is so surprised that it says it again. Far below, the afternoon moves on a little.");
        }
    } else if (in == O_SHELF) {
        if (st.shelf >= 0) {
            st_say("ONE THING AT A TIME, says the notice.");
        } else {
            st.shelf = (int8_t)o;
            st.at[o] = R_CLIP;
            st_say("You put it on the shelf. The room seems to pay attention.");
        }
    } else if (in == O_GAP) {
        if (o == O_TILE) {
            st.at[o] = R_GONE;
            st_point(P_TILE);
            st_say("You lower the tile into the gap. It settles, turns a little, and is part of the disk, as though it had been waiting for the place. The way north is open.");
        } else {
            st_say("You think better of it. What goes in there does not come out.");
        }
    } else if (in >= 0 && st_person(in)) {
        st_give(o, in);
    } else {
        st_say("It won't go there.");
    }
}

static void st_copy(void)
{
    if (st.room != R_CLIP) {
        st_say("There is a room for that sort of thing.");
    } else if (st.shelf < 0) {
        st_say("The shelf is empty. The room makes a careful copy of nothing.");
    } else if (st.shelf == O_BATTERY && st.at[O_COPY] == R_GONE && st.clock != 2 && !(st.done >> P_COPY & 1)) {
        st.at[O_COPY] = R_CLIP;
        st_point(P_COPY);
        st_say("The room blinks. There are two batteries, one on the shelf and one beside it, each trying to look like the first.");
    } else if (st.shelf == O_BATTERY || st.shelf == O_COPY) {
        st_say("The room blinks, but two of those is all it will allow.");
    } else if (st.shelf == O_PAGE1 || st.shelf == O_PAGE2 || st.shelf == O_PAGE3 || st.shelf == O_LETTER) {
        st_say("The room hesitates, and does nothing. There are things there should only be one of.");
    } else {
        st_say("The room blinks. There are two. You look from one to the other, and then there is one again: it can see you don't need it.");
    }
}

static void st_blow(void)
{
    if (!st_have(O_WHISTLE)) {
        st_say("You haven't anything to blow.");
    } else if (st.room == R_NIGHT) {
        st_say("You blow. BEEP! It goes out across the dark like a dropped tray. Every star flinches. The pale thing wakes with a start, folds itself up in alarm, and falls, turning, straight into your hand.");
        if (st.at[O_PAGE3] == R_NIGHT)
            st.at[O_PAGE3] = R_ME;
        st_point(P_PAGE3);
        st_wake();
    } else {
        st_say(st.room == R_HALL ? "BEEP! \"Quietly,\" says Miss Index, in a terrible whisper." : "BEEP! It is very loud. Somewhere, somebody clicks OK without reading it.");
    }
}

static void st_wait(void)
{
    if (st.room == R_NIGHT) {
        st_say("The stars go by. You could do this for ever.");
        return;
    }
    if (st.room != R_DESKTOP) {
        st_say("Time passes, or in this machine, something does.");
        return;
    }
    if (!st.clock) {
        st_say("You wait. Nothing happens; but it is not the right kind of nothing. No time is passing. It is still seven minutes past three.");
        return;
    }
    st.waited++;
    if (st.waited == 1) {
        st_say("You do nothing. It is harder than it looks. The light goes down a little.");
    } else if (st.waited == 2) {
        st_say("You go on doing nothing. The icons are fading, and the cat has curled up. One more...");
    } else {
        st_point(P_NIGHT);
        st_say("The last of the grey dots goes out.");
        st_enter(R_NIGHT);
    }
}

static void st_examine(int o)
{
    switch (o) {
    case O_NOTE: st_point(P_NOTE); break;
    case O_PAPERS:
        if (!(st.done >> P_PAGE1 & 1)) {
            st.at[O_PAGE1] = R_ME;
            st_point(P_PAGE1);
            st_say("You go through it: a recipe with one egg too many, eleven drafts of a letter to the council, half a crossword. And under them a piece of thin blue paper that somebody has not crumpled, but laid flat. "
                   "It begins \"Dear Sam\". You keep it.");
        } else {
            st_say("Only the council, now, and the crossword.");
        }
        return;
    case O_CLOCK:
        st_say(st.clock ? "It is going. You can hear it from here, and probably from everywhere." : "Seven minutes past three. There is a little door in its back, and behind the door a battery-shaped space with no battery in it.");
        return;
    case O_JAR:
        st_say(st.jar_open ? "Empty, and glad of it." : "The label says VIRUS (JOKE). DO NOT OPEN. The lid is only screwed on.");
        return;
    case O_GAP:
        st_say(st.at[O_TILE] == R_GONE ? "Mended." : "A bad sector: not broken, just gone. The edges are clean. A tile of the right shape would drop straight in.");
        return;
    case O_DRAWER:
        st_say("You run a finger along LEASE, LEDGER, LEMONS. Between LEMONS and LETTUCE one brass holder is empty, and there is a smear of violet ink on the wood.");
        return;
    case O_SHELF:
        if (st.shelf >= 0)
            break;
        st_say("Spotless, and exactly big enough for one thing.");
        return;
    }
    if (o == O_SHELF) {
        st_add("There is ");
        st_add(st_obj[st.shelf].name);
        st_add(" on it. Say COPY, and see.");
        st_flush();
        return;
    }
    st_say(st_obj[o].text);
}

static void st_go(int d)
{
    int to = st_room[st.room].to[d];
    if (st.room == R_NIGHT) {
        st_say("There is no direction here but past.");
        return;
    }
    if (to < 0) {
        st_say("There is no way there.");
        return;
    }
    if (st.room == R_TRACKS && to == R_NINE && st.at[O_TILE] != R_GONE) {
        st_say("You stop at the edge. Where the sector was there is nothing, and it goes a long way down.");
        return;
    }
    if (st.room == R_GATE && to == R_SYSTEM && !st.gate_open) {
        st_say("\"No,\" says the Guard. \"Pass?\"");
        return;
    }
    st_enter(to);
}

static void st_hint(void)
{
    const char *h;
    if (!(st.done >> P_NOTE & 1)) h = "There is a note on the Desktop. Somebody meant it to be read.";
    else if (!(st.done >> P_PAGE1 & 1)) h = "Things thrown away are often only waiting. Search the papers in the Bin.";
    else if (!(st.done >> P_PASS & 1)) h = st_have(O_KEYCAP) ? "Old Serif, in the Foundry, is short of an E." : "Old Serif in the Foundry could make a pass, if he had an E. Where are there letters? West of the Desktop.";
    else if (!(st.done >> P_GATE & 1)) h = "Show the pass to the Guard, south of the Filing Hall.";
    else if (!(st.done >> P_TILE & 1)) h = "The Tracks have a gap one tile wide. There is a spare in the Cellar, under the System.";
    else if (!(st.done >> P_PAGE2 & 1)) h = "Cross the Tracks to the north.";
    else if (!(st.done >> P_COPY & 1)) h = "The Clock needs a battery, and Beep wants his back. If only there were two. There is a small clean room west of the Filing Hall.";
    else if (!st.clock) h = "Put a battery in the Clock, up on the Menu Bar.";
    else if (st.at[O_WHISTLE] == R_GONE) h = "Give Beep his battery, or one just like it.";
    else if (!(st.done >> P_PAGE3 & 1)) h = st.room == R_NIGHT ? "Everything here is asleep. Blow the whistle." : "When nobody does anything on the Desktop, the night comes down. Go there, and WAIT.";
    else if (!(st.done >> P_JAR & 1)) h = "Somebody in Quarantine is very good at joining on to things. Open the jar.";
    else if (!(st.done >> P_JOIN & 1)) h = "Give the pieces to the Virus.";
    else if (!(st.done >> P_WHO & 1)) h = "Who writes with violet ink, and would mind a letter being thrown away? Take it to them, and ACCUSE them. Kindly.";
    else h = "Give the letter to the Spooler, at the Ports, south of the Desktop.";
    st_say(h);
}

/* ---- understanding what was typed ---- */
enum { V_NONE, V_LOOK, V_EXAMINE, V_TAKE, V_DROP, V_INV, V_WAIT, V_TALK, V_ASK, V_GIVE, V_PUT, V_OPEN, V_COPY, V_BLOW, V_ACCUSE, V_PET, V_EAT, V_HELP, V_HINT, V_SCORE,
       V_UNDO, V_RESTART, V_GO, V_HELLO, V_SORRY, V_JUMP, V_CLOSE, V_HIT, V_READ, V_JOIN, V_LISTEN, V_SMELL, V_XYZZY, V_TURN };
static const struct { int8_t v; const char *words; } st_verb[] = {
    { V_LOOK, " look l " }, { V_EXAMINE, " examine x inspect search check study describe find " }, { V_READ, " read " }, { V_TAKE, " take get grab pick carry steal borrow keep remove " },
    { V_DROP, " drop leave discard throw " }, { V_INV, " inventory i inv " }, { V_WAIT, " wait z sleep rest idle nothing sit " }, { V_TALK, " talk speak chat " },
    { V_ASK, " ask tell question " }, { V_GIVE, " give show offer hand feed return lend " }, { V_PUT, " put insert place use fit install lay lower fix mend repair " },
    { V_OPEN, " open unscrew unlock free release undo-lid " }, { V_CLOSE, " close shut lock " }, { V_COPY, " copy duplicate clone " }, { V_BLOW, " blow whistle play sound " }, { V_ACCUSE, " accuse blame confront " },
    { V_PET, " pet stroke pat cuddle hug kiss thank " }, { V_EAT, " eat drink taste lick " }, { V_HELP, " help commands ? " }, { V_HINT, " hint hints clue stuck " }, { V_SCORE, " score points " },
    { V_UNDO, " undo oops " }, { V_RESTART, " restart " }, { V_GO, " go walk run climb enter head cross " }, { V_HELLO, " hello hi hey greet " }, { V_SORRY, " sorry please thanks " },
    { V_JUMP, " jump leap dance " }, { V_HIT, " hit kick attack kill break smash push press ring " }, { V_JOIN, " join combine assemble stick defragment defrag " }, { V_LISTEN, " listen hear " },
    { V_SMELL, " smell sniff " }, { V_XYZZY, " xyzzy plugh abracadabra " }, { V_TURN, " turn wind pull move " },
};

static int st_find(char w[][20], int from, int to)              /* the thing these words mean; -1: none here, -2: no such thing */
{
    bool known = false;
    int best = -1, points = 0;
    for (int i = from; i < to; i++)
        if (st_eq(w[i], "it") || st_eq(w[i], "them") || st_eq(w[i], "him") || st_eq(w[i], "her"))
            return st_it >= 0 && (st_here(st_it) || (st.room == R_CLIP && st.shelf == st_it)) ? st_it : -1;
    for (int o = 0; o < NOBJS; o++) {
        int n = 0;
        for (int i = from; i < to; i++)
            n += st_in(w[i], st_obj[o].words);
        known = known || n;
        bool here = st_here(o);
        if (!here || !n)
            continue;
        n = n * 4 + (st_have(o) != st_taking) + (st_obj[o].take && !(st_taking && st_have(o)));
        if (n > points) {
            points = n;
            best = o;
        }
    }
    /* a battery that is in the Clock can be asked for there */
    if (best < 0 && st.room == R_MENUBAR && st.clock)
        for (int i = from; i < to; i++)
            if (st_in(w[i], " battery cell copy "))
                return st.clock == 1 ? O_BATTERY : O_COPY;
    return best >= 0 ? best : known ? -1 : -2;
}
static void st_missing(int f) { st_say(f == -2 ? "You don't know what that is." : "You can't see that here."); }

static void st_inventory(void)
{
    int n = 0;
    for (int o = 0; o < NOBJS; o++)
        if (st_have(o)) {
            st_add(n++ ? ", " : "You are carrying ");
            st_add(st_obj[o].name);
        }
    st_add(n ? "." : "You are carrying nothing but good intentions.");
    st_flush();
}

static void st_command(const char *line)
{
    static char w[14][20];
    int n = 0, k = 0;
    bool polite = false;
    for (const char *p = line;; p++) {          /* small letters, no punctuation, no small words */
        char c = *p;
        c = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '?' || (c == '\'' && k)) {
            if (n < 14 && k < 19 && c != '\'')
                w[n][k++] = c;
        } else {
            if (k && n < 14) {
                w[n][k] = 0;
                polite = polite || st_eq(w[n], "please");
                if (!st_in(w[n], " the a an some my of old miss to at and then with from please very that this "))
                    n++;
                else if (st_in(w[n], " with to at from ") && n)         /* these part two things */
                    w[n][0] = '|', w[n][1] = 0, n++;
                k = 0;
            }
            if (!c)
                break;
        }
    }
    if (!n && polite) {
        memcpy(w[n++], "please", 7);
    } else if (!n) {
        st_say("Well?");
        return;
    }
    if (st.over && !st_in(w[0], " restart undo oops score ")) {
        st_say("The story is over, and it ended well. (RESTART begins again.)");
        return;
    }
    int verb = V_NONE, at = 1;
    for (int d = 0; d < NDIRS; d++) {
        char one[2] = { st_dirs[d][0], 0 };
        for (int i = 0; i < n && i < 3; i++)
            if ((st_eq(w[i], one) || st_eq(w[i], st_dirs[d])) && (i == 0 || st_in(w[0], " go walk run climb head cross enter look l jump "))) {
                if (st_in(w[0], " look l ")) {
                    st_say("You would have to go and see.");
                    return;
                }
                st_before = st;
                st_can_undo = true;
                st.moves++;
                st_go(d);
                return;
            }
    }
    for (unsigned i = 0; i < sizeof st_verb / sizeof st_verb[0]; i++)
        if (st_in(w[0], st_verb[i].words)) {
            verb = st_verb[i].v;
            break;
        }
    if (verb == V_NONE) {
        int o = st_find(w, 0, n);
        if (o >= 0) {
            st_say("What would you like to do with it?");
            st_it = o;
        } else {
            st_say("You are a small program, and that is not one of your instructions. (HELP lists some that are.)");
        }
        return;
    }
    if (verb == V_UNDO) {
        if (!st_can_undo) {
            st_say("There is nothing to take back.");
        } else {
            st = st_before;
            st_can_undo = false;
            st_say("Taken back.");
            st_look(false);
        }
        return;
    }
    if (verb == V_RESTART) {
        st_start();
        return;
    }
    if (verb != V_HELP && verb != V_HINT && verb != V_SCORE) {
        st_before = st;
        st_can_undo = true;
        st.moves++;
    }
    if (verb != V_WAIT)
        st.waited = 0;
    /* split at a preposition */
    int cut = n;
    for (int i = at + 1; i < n; i++)
        if (w[i][0] == '|' || st_in(w[i], " in into on onto inside about for ")) {
            cut = i;
            break;
        }
    while (at < n && (w[at][0] == '|' || st_in(w[at], " up in on into inside about out ")))
        at++;
    if (cut < at)
        cut = n;
    st_taking = verb == V_TAKE;
    int first = at < cut ? st_find(w, at, cut) : -3, second = cut + 1 < n ? st_find(w, cut + 1, n) : -3;
    st_taking = false;
    if (first >= 0)
        st_it = first;
    switch (verb) {
    case V_LOOK:
        if (first == -3)
            st_look(true);
        else if (first < 0)
            st_missing(first);
        else
            st_examine(first);
        break;
    case V_READ:
    case V_EXAMINE:
        if (first == -3)
            st_look(true);
        else if (first == O_WHISTLE || first >= 0)
            st_examine(first);
        else
            st_missing(first);
        break;
    case V_TAKE:
        if (at < n && st_in(w[at], " all everything ")) {
            int any = 0;
            for (int o = 0; o < NOBJS; o++)
                if (st_obj[o].take && st.at[o] == st.room) {
                    st_take(o);
                    any++;
                }
            if (!any)
                st_say("There is nothing here to take.");
        } else if (first == -3)
            st_say("Take what?");
        else if (first < 0)
            st_missing(first);
        else if (st.clock && st.room == R_MENUBAR && first == (st.clock == 1 ? O_BATTERY : O_COPY) && !st_have(first)) {
            st.at[first] = R_MENUBAR;
            st_take(first);
            st_say("The Clock says \"Oh,\" and stops.");
        } else
            st_take(first);
        break;
    case V_DROP:
        if (first < 0 || !st_have(first))
            st_say("You aren't carrying that.");
        else if (second >= 0)
            st_put(first, second);
        else if (st.room == R_NIGHT)
            st_say("It would drift away.");
        else {
            st.at[first] = st.room;
            st_say("Dropped.");
        }
        break;
    case V_INV: st_inventory(); break;
    case V_WAIT: st_wait(); break;
    case V_HELLO:
    case V_TALK:
        for (int o = 0; first == -3 && o < NOBJS; o++)
            if (st_person(o) && st.at[o] == st.room && o != O_CAT)
                first = o;
        if (first < 0)
            st_say(verb == V_HELLO ? "Nobody answers." : "There is nobody of that name here.");
        else
            st_talk(first, cut + 1 < n ? w[n - 1] : NULL);
        break;
    case V_ASK: {
        int who = first, i = at;
        const char *topic = NULL;
        if (who < 0 || !st_person(who)) {               /* "ask about the letter": whoever is here */
            who = -1;
            for (int o = 0; o < NOBJS; o++)
                if (st_person(o) && st.at[o] == st.room && o != O_CAT)
                    who = o;
        }
        for (; i < n; i++)                              /* the last word that anybody has something to say about */
            for (unsigned t = 0; who >= 0 && t < sizeof st_topic / sizeof st_topic[0]; t++)
                if (st_topic[t].who == who && st_in(w[i], st_topic[t].words) && !(i < cut && cut < n && st_in(w[i], st_obj[who].words)))
                    topic = w[i];
        if (who < 0)
            st_say("There is nobody here to ask.");
        else
            st_talk(who, topic ? topic : cut + 1 < n ? w[n - 1] : NULL);
        break;
    }
    case V_GIVE:
        if (first >= 0 && second == -3 && n - at >= 2 && st_person(first)) {    /* "give Beep the battery" */
            int o = st_find(w, at + 1, n);
            if (o >= 0 && st_have(o)) {
                st_give(o, first);
                break;
            }
        }
        if (second == -3)
            for (int o = 0; o < NOBJS; o++)
                if (st_person(o) && st.at[o] == st.room && o != O_CAT)
                    second = o;
        if (first < 0)
            st_say("You haven't got that.");
        else if (second < 0)
            st_say("There is nobody here to have it.");
        else
            st_give(first, second);
        break;
    case V_PUT:
        if (first == O_WHISTLE && second < 0) {
            st_blow();
            break;
        }
        if (first >= 0 && !st_obj[first].take && (first == O_GAP || first == O_CLOCK)) {        /* "mend the gap" */
            second = first;
            first = first == O_GAP ? O_TILE : st_have(O_BATTERY) ? O_BATTERY : O_COPY;
        }
        if (first >= 0 && second == -3)
            second = st.room == R_MENUBAR ? O_CLOCK : st.room == R_CLIP ? O_SHELF : st.room == R_TRACKS ? O_GAP : -3;
        if (first < 0)
            st_say("You haven't got that.");
        else if (second == -3) {
            int who = -1;
            for (int o = 0; o < NOBJS; o++)
                if (st_person(o) && st.at[o] == st.room && o != O_CAT)
                    who = o;
            if (who >= 0 && st_have(first))
                st_give(first, who);
            else
                st_say("It is not clear how that would help.");
        } else if (second < 0)
            st_missing(second);
        else
            st_put(first, second);
        break;
    case V_OPEN:
        if (first == O_JAR || first == O_VIRUS) {
            if (st.jar_open) {
                st_say("It is open.");
            } else {
                st.jar_open = 1;
                st_point(P_JAR);
                st_say("The label says not to. You unscrew the lid. The Virus comes out hand over hand over hand, stretches, looks at the whole wide shelf, and then, very politely, screws the lid back on behind it. \"Thank you thank "
                       "you thank you,\" it says. \"What needs joining?\"");
            }
        } else if (first == O_CLOCK)
            st_examine(first);
        else if (first == O_DRAWER)
            st_examine(first);
        else if (st.room == R_GATE)
            st_go(D_S);
        else
            st_say("That doesn't open.");
        break;
    case V_CLOSE: st_say("Better to leave things open. One of them might be the way out."); break;
    case V_COPY:
        if (first >= 0 && st.room == R_CLIP && st.shelf < 0 && st_have(first))
            st_put(first, O_SHELF);
        st_copy();
        break;
    case V_BLOW: st_blow(); break;
    case V_ACCUSE:
        for (int o = 0; first == -3 && o < NOBJS; o++)
            if (st_person(o) && st.at[o] == st.room && o != O_CAT)
                first = o;
        st_accuse(first);
        break;
    case V_PET:
        st_say(first == O_CAT ? "You stroke the cat, under the chin, by the white spot. He closes his eyes and purrs. You feel that the afternoon has improved."
               : first >= 0 && st_person(first) ? "It is taken in the spirit in which it was meant." : "It does not seem to mind.");
        break;
    case V_EAT: st_say(st.room == R_KEYS ? "Ginger cake, ten years old. It is still good." : "You run on electricity, and not much of it."); break;
    case V_HELP:
        st_say("Go NORTH, SOUTH, EAST, WEST, UP or DOWN (or N, S, E, W, U, D). LOOK around; EXAMINE, TAKE, DROP and READ things; I lists what you are carrying. PUT one thing IN another, GIVE or SHOW things to people, OPEN things, "
               "COPY, WAIT. TALK TO people, ASK them ABOUT things, and, when you are sure, ACCUSE them. UNDO takes back the last thing you did. HINT, if you are stuck.");
        break;
    case V_HINT: st_hint(); break;
    case V_SCORE:
        st_add("You have ");
        st_num(st.score);
        st_add(" points of 100, in ");
        st_num(st.moves);
        st_add(" moves.");
        st_flush();
        break;
    case V_GO: {
        static const struct { const char *words; int8_t room; } place[] = {
            { " bin trash ", R_BIN }, { " menu bar ladder ", R_MENUBAR }, { " desktop ", R_DESKTOP }, { " folder stair stairs hall filing library ", R_HALL }, { " tracks disk ", R_TRACKS },
            { " foundry ", R_FOUNDRY }, { " clipboard ", R_CLIP }, { " gate ", R_GATE }, { " system ", R_SYSTEM }, { " quarantine ", R_JAR }, { " cellar steps ", R_ROM },
            { " keyboard keys terraces terrace ", R_KEYS }, { " door ", R_SOUND }, { " ports port sea quay ", R_PORTS }, { " gap ", R_NINE },
        };
        for (int i = 1; i < n; i++)
            for (unsigned p = 0; p < sizeof place / sizeof place[0]; p++)
                for (int d = 0; d < NDIRS; d++)
                    if (st_in(w[i], place[p].words) && st_room[st.room].to[d] == place[p].room) {
                        st_go(d);
                        return;
                    }
        st_say("You can't get there from here. (Try a direction.)");
        break;
    }
    case V_SORRY: st_say(st.room == R_GATE && !st.gate_open ? "The Guard's moustache twitches. \"That's the word,\" he says, \"but I'll need it in writing.\"" : "That is always worth saying."); break;
    case V_JUMP: st_say(st.room == R_TRACKS && st.at[O_TILE] != R_GONE ? "It is too wide, and there is no far side to nothing." : "You go up, and come down again. It passes the time, if there is any."); break;
    case V_HIT: st_say(first == O_BELL ? "\"That's my JOB,\" says Beep." : "That is not the kind of program you are."); break;
    case V_JOIN: st_say(st.room == R_JAR ? "You try, but you have only the two hands. Somebody here has more. Give it the pieces." : "You hold the edges together. They want somebody cleverer with their hands. With more hands."); break;
    case V_LISTEN: st_say(st.clock ? "Tick, says the afternoon. Tick." : "A fan, a long way off. No ticking."); break;
    case V_SMELL: st_say(st.room == R_PORTS ? "Salt and hot dust." : "Warm dust, and just faintly, ginger."); break;
    case V_XYZZY: st_say("That was a different computer."); break;
    case V_TURN: st_say("It turns out not to do anything. That is a joke; the Virus would have laughed."); break;
    }
}
