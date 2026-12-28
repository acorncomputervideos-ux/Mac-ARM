#pragma once
/*
 * The internet, as far as PigeonNet has it (original, every word). The first
 * letter of a line says what it is:
 *   # a big heading     = in the middle      . small print   - a line across
 *   @n a picture        >n words: a link     *n the same, with NEW! on it
 *   $ the visitors      ^ a row of flames    & the guest book   ? somewhere to type
 *   ~n words: a file to fetch                a letter first: just words (after a space)
 */
enum { PG_HOME, PG_EDWIN, PG_GERBILS, PG_LORRIES, PG_SAUCER, PG_FILES, PG_GUESTS, PG_GLADYS, PG_CHAT, PG_POST, PG_RING, PG_LOST, PG_KITCHEN, PAGES };
enum { PIC_EDWIN, PIC_LORRY, PIC_SAUCER, PIC_SHED, PIC_GERBILS, PIC_DIG, PIC_GLOBE, PIC_POST, PICS };
static const struct page { const char *url, *title; uint32_t paper, ink; int8_t tile; uint8_t tune; const char *text; } pages[PAGES] = {
    { "http://www.pigeonnet.example/", "Welcome to PigeonNet", 0xf4f0ff, 0x201840, -1, 0,
      "@6\n#Welcome to PigeonNet\n=The internet, by telephone!\n-\n"
      "*1 Edwin's Home Page: a cat gets on line\n"
      ">2 The Dancing Gerbils (turn it up!)\n"
      ">7 Ask Gladys: she looks things up\n"
      ">8 The Front Room: chat, live, with people\n"
      "*5 Free Files (bring a sandwich)\n"
      ">9 Your post\n"
      "-\n#Today\n"
      " Weather: a picture of the weather is on its way. It should be here by the weekend.\n"
      " News: experts say that one day there may be as many as FOUR HUNDRED web pages.\n"
      " Tip: did you know? If you go and make a cup of tea, the pictures will be there when you come back.\n"
      ">10 See the rest of the internet\n-\n$\n.Best seen with a 14 inch screen, sitting very close" },
    { "http://www.pigeonnet.example/~edwin/", "EdWiN's HoMe PaGe!!!", 0x203070, 0xffff60, 1, 1,
      "#EdWiN's HoMe PaGe\n=~ WELCOME TO MY PAGE ~\n@0\n=This is me\n^\n@5\n=This page is being dug up\n"
      " Hello. I am Edwin. I am a cat. I have a white spot under my neck. My interests are: the top of the stairs, the other side of the door, and prawns.\n"
      "#My top 5 places to sit\n 1. On this keyboardddddddddddd\n 2. The warm bit on top of the modem\n 3. The phone (sorry)\n 4. Your chair\n 5. Your other chair\n"
      ">6 PLEASE sign my guest book!!!\n>4 My friend Clive's page about saucers\n^\n$\n>10 This page is in the Slow Ring\n.Made on a computer. (c) Edwin. All wrongs reserved" },
    { "http://www.gerbils.example/dance.htm", "GERBILS! GERBILS! GERBILS!", 0xffe860, 0xa01060, -1, 1,
      "#The Dancing Gerbils\n@4\n@4\n@4\n=They never stop. We have asked them to.\n@4\n@4\n$\n>0 Enough gerbils, thank you" },
    { "http://www.geosheds.example/M1/dave/", "Dave's Lorries I Have Seen", 0xc0c0c0, 0x000080, 3, 0,
      "#Lorries I Have Seen\n=by Dave\n@1\n=Lorry 1 (of 1)\n Saw this one on the A421 on a Tuesday. It was going the other way. Lovely mudflaps.\n"
      " LORRY 2 IS COMING SOON!!! (Since March 1996.)\n@5\n Send me your lorries. Please do not send actual lorries again.\n-\n>10 Back to the Slow Ring\n$" },
    { "http://www.geosheds.example/Area/52b/", "THE TRUTH IS OUT THE BACK", 0x000000, 0x50ff70, 0, 0,
      "#THEY ARE HERE\n@2\n=Actual photograph (actual size)\n This was taken from my garden in Kettering. Experts say it is a lampshade. That is EXACTLY what a lampshade would want you to think.\n"
      " Ask yourself: why do you never see a saucer and a tea cup together any more?\n@3\n=My shed. Or IS IT?\n It is my shed.\n-\n>3 Next in the ring: Dave, who has also seen something\n$" },
    { "http://files.pigeonnet.example/free/", "Free Files", 0xe8fff0, 0x104020, -1, 0,
      "#Free Files!\n=Everything fits on one floppy disk, or on nineteen\n-\n"
      "~0 GERBILS.ZIP - a gerbil screen saver, 2.1 MB\n~1 SONG.WAV - eight seconds of a song, 1.4 MB\n~2 FASTER.EXE - makes your modem faster, 3.8 MB\n"
      "-\n Please hold the telephone very still while files are on their way.\n>0 Home" },
    { "http://www.pigeonnet.example/~edwin/guests.htm", "Edwin's Guest Book", 0xfff0f8, 0x502040, -1, 1,
      "#My Guest Book\n?\n&\n-\n>1 Back to Edwin" },
    { "http://www.askgladys.example/", "Ask Gladys", 0xfff8e0, 0x403010, -1, 0,
      "@3\n#Ask Gladys\n=Type a question. Gladys has encyclopaedias in\n=the shed (A to M) and will go and look.\n?\n%\n-\n>0 Home" },
    { "chat://frontroom.pigeonnet.example/", "The Front Room", 0xffffff, 0x202020, -1, 0, "" },
    { "post://you@pigeonnet.example/", "You've Got Post", 0xf0f4ff, 0x102040, -1, 0,
      "@7\n#You've Got Post\n-\n"
      "#Fwd: Fwd: Fwd: Fwd: DO NOT IGNORE\n Send this to TEN people or your telly will go green round the edges. A man in Goole laughed at this message and now he can only find ONE of every pair of socks.\n-\n"
      "#Congratulations!!!\n You may ALREADY have won a carriage clock. Just reply with your shoe size and the name of your favourite biscuit.\n-\n"
      "#Hello love\n Is this thing working. Your dad says it goes down the wires. I am sat next to the phone in case it comes out there. Tea is at six. How do I stop\n-\n"
      "#Re: Hello love\n It has come out of the phone. It was just a noise though\n-\n>0 Home" },
    { "http://www.slowring.example/", "The Slow Ring", 0x006868, 0xffffff, 2, 0,
      "#The Slow Ring\n=Every page on the internet (there are six)\n-\n>1 Edwin's Home Page\n>2 The Dancing Gerbils\n>3 Dave's Lorries I Have Seen\n>4 The Truth Is Out The Back\n>12 A Kettle\n>11 The Recipe Page\n-\n$\n>0 Home" },
    { "http://www.recipes.example/pie.htm", "404", 0xffffff, 0x000000, -1, 0,
      "#404\n Page not found.\n We have looked behind the sofa and everything. Somebody had it a minute ago.\n-\n>0 Go home and have a lie down" },
    { "http://kettle.pigeonnet.example/", "Live Kettle", 0xe0f0ff, 0x203050, -1, 0,
      "#THE LIVE KETTLE\n=A real kettle, on the internet! One new picture every week!\n@7\n=The kettle went to the wrong page. This is an envelope.\n The kettle is: OFF\n Last boiled: Thursday\n-\n$\n>10 Back to the Slow Ring" },
};

static const struct { const char *title, *a, *b; } adverts[] = {
    { "CONGRATULATIONS!", "You are our 1,000,000th", "visitor! So is everybody." },
    { "WAIT!", "Are you sure you did not", "want that last window?" },
    { "IS YOUR MODEM TIRED?", "Doctors recommend giving it", "a nice sit down." },
    { "FREE!!!", "A free thing! Only 29.99", "and you must collect it." },
    { "YOU HAVE 1 WINDOW OPEN", "Click OK to open another", "window about it." },
    { "HOT DEALS", "There are soups in your", "area. Click to see soups." },
};
enum { ADVERTS = sizeof adverts / sizeof *adverts };
static const char *const mum_says[6][2] = {
    { "Hello? HELLO? What's that", "horrible noise? Are you on it AGAIN?" }, { "I've been trying to ring your", "nan for an HOUR. Get off it." },
    { "Is that you, Maureen? Maureen?", "You sound like a robot, love." }, { "Your tea's on the table and", "it's going cold. OFF. NOW." },
    { "Do you know how much this", "COSTS? Your dad's seen the bill." }, { "I only want the speaking clock.", "Why is it screaming at me?" } };

/* what Gladys says: to a word she knows, or to anything */
static const struct { const char *word, *answer; } gladys_knows[] = {
    { "cat", "C is one of mine! CAT: a small animal that owns a house. See also: CHAIR, all of it." },
    { "edwin", "Black, white spot, no morals. He was in the shed this morning looking at the encyclopaedias. Sitting on them, I mean." },
    { "dunfermline", "D! I have D. A fine town in Fife. The team play in stripes and I will not hear a word against them." },
    { "football", "F. Twenty two people run after a ball, and then on Saturday they do it again because nobody wrote it down." },
    { "weather", "That is W, dear, I only go up to M. I have looked out of the shed. It is raining." },
    { "internet", "I have INTERMISSION and then it goes straight to INTESTINE." },
    { "love", "L. Page 412. Somebody has pressed a flower in it. How nice." },
    { "gin", "G. Yes please." },
    { "computer", "It says here: a person who does sums. They must have been very tired." },
    { "time", "T. Not one of mine. My watch says ten to four, and it has said that since 1988." },
    { "snail", "S! Out of my reach, I am afraid. But there are some by the door and they look as if they are planning something." },
    { "hello", "Hello, dear. That is not a question, but it is very nice of you." },
    { "who", "It is always the one you least suspect. Or the one you most suspect. I read the last page first." },
    { "why", "Because. That is what it says. I think a page is missing." },
};
static const char *const gladys_else[] = {
    "I have been all through it, dear, and all I can find is a very good piece on MARMALADE.", "Ooh, now you are asking. Yes you are. I can not help you, but you are definitely asking.",
    "That will be in N to Z. My sister Enid has N to Z. We do not speak.", "I looked it up and it said: see page 90. Page 90 said: see page 12. I am having a biscuit.",
    "Three pages about that! One is about gravel, one is about a different sort of gravel, and one is under construction.", "No. (That is the short answer. The long answer is also no, but with a map.)" };

static const char *const chat_who[] = { "Beryl_Hull", "DJ_Kev", "colin1962", "xX_Pam_Xx" };
static const uint32_t chat_col[] = { 0xa02080, 0x2050c0, 0x806000, 0xc03020, 0x202020, 0x108030 };
static const char *const chat_idle[] = {
    "is anyone there", "hello from goole", "how do i do capital letters", "I HAVE FOUND THEM", "brb the kettle", "back", "what does brb mean", "big up the front room massive (4 of us)",
    "my modem is warm. is that normal", "a man is coming to look at it", "does anyone else's screen hum", "lol", "colin what is lol", "it means lots of lard", "i am typing this on a COMPUTER",
    "has the internet stopped", "no it is just slow", "my son showed me how to do a smiley", ":-)", "that is a colon and two other things pam", "who keeps picking up the phone", "it is my mum", "how much is this costing", "dont think about it kev" };
static const char *const chat_back[] = { "ooh a new person", "did you get that off the telly", "you type very fast", "i printed that out", "same", "thats what my nan says", "LOUD AND CLEAR", "can you say it again i was making toast", "how did you do that",
    "i will ask my brother he has a book about it", "we had one of those but the wheel came off", "is that a smiley or have you spilled something" };
static const struct { const char *word, *back; } chat_knows[] = {
    { "hello", "hello!! is that hello to me or to the room" }, { "hi", "hi from hull. it is raining here is it raining there" }, { "lol", "please there are people from church in here" },
    { "cat", "there is a cat on this chat room i am SURE of it" }, { "edwin", "dont say his name he comes" }, { "football", "stripes. thats all i am saying. stripes" }, { "bye", "how do you leave. ive been here since tuesday" }, { "gerbil", "DONT. it took me a week to get that tune out" } };
