/* No Fault Found: everything anybody says, and everything that goes wrong
 * (original). '|' starts a new line. In speech there are about 76 letters to
 * a line; on a home computer's screen there are 32, and on a desk's 64. */

enum { M_THISTLE, M_HADDOCK, M_KELSO, M_MERCAT, M_TOURIST, M_LEDGER, M_SCRIVENER, M_INDIGO, MACHINES };
enum { P_FUSE, P_PSU, P_CAPS, P_CPU, P_ROM, P_RAM, P_VIDEO, P_CRYSTAL, P_BATTERY, P_KEYB, P_DRIVE, P_FAN, PARTS, P_PLUG = PARTS, P_KNOB, P_KEYS, SPOTS };
enum { T_LOOK, T_METER, T_PRESS, T_CLEAN, T_SWAP, TOOLS };
enum { SY_FINE, SY_DIM, SY_NOISE, SY_DATE, SY_HOT, SY_COLOUR, SY_WOBBLE, SY_SLOW, SY_LUNCH, SY_DISK, SY_STICKY, SY_NOKEY, SY_MOUSE, SY_ODD, SY_RAM, SY_GARBAGE, SY_BLANK, SY_LOOP, SY_POP, SY_DEAD, SYMPTOMS };
enum { F_NONE, F_FUSE, F_PSU, F_SAG, F_MOUSE, F_CAPS, F_CPU, F_CPULOOSE, F_ROM, F_ROMLOOSE, F_RAM, F_VIDEO, F_CRYSTAL, F_FLAT, F_LEAK, F_RIBBON, F_TEA, F_HEADS, F_LUNCH, F_MOTOR, F_HAIR, F_SEIZED, N_PLUG, N_KNOB, N_USER, FAULTS };

static const struct fault { uint8_t part, tool, sign, pic, from; const char *look, *meter, *done; } faults[FAULTS] = {
    [F_FUSE] = { P_FUSE, T_SWAP, SY_DEAD, 1, 1, "The glass has gone black, and there is no wire left to speak of.", "No circuit. Electricity gets this far and gives up.", "New fuse in. Click." },
    [F_PSU] = { P_PSU, T_SWAP, SY_POP, 1, 1, "A brown stain up the side, and a smell of hot fish.", "0 volts out. It has retired.", "New power supply in. The old one is still warm." },
    [F_SAG] = { P_PSU, T_SWAP, SY_LOOP, 0, 6, "It looks all right. It is humming something slow.", "3.9 volts, and it ought to be 5. That's not power, that's a suggestion.", "New power supply in. Five volts, like it says on the tin." },
    [F_MOUSE] = { P_PSU, T_CLEAN, SY_MOUSE, 2, 3, "There is a mouse in here. Not that sort. It has made a nest out of the manual.", "5 volts, and a squeak.", "One mouse, rehoused in the yard. Edwin has been told nothing." },
    [F_CAPS] = { P_CAPS, T_SWAP, SY_WOBBLE, 1, 2, "The middle one is bulging like a tin of old peaches, and it has wept on the board.", "Nothing held at all. It couldn't store a grudge.", "New capacitors in. Flat tops, all three." },
    [F_CPU] = { P_CPU, T_SWAP, SY_BLANK, 1, 4, "There's a brown patch in the middle where the thinking used to be.", "Power goes in. Nothing comes out. We have all had days like that.", "New processor in. It is already wondering what it is for." },
    [F_CPULOOSE] = { P_CPU, T_PRESS, SY_BLANK, 2, 2, "One end is standing up out of its socket.", "Half the legs are getting 5 volts. The other half are on holiday.", "You lean on it with a thumb. CRUNCH. All forty legs are home." },
    [F_ROM] = { P_ROM, T_SWAP, SY_ODD, 1, 5, "The little window's sticker has gone yellow and fallen in, and sunlight has been at the memory.", "5 volts. But it is talking rubbish.", "New ROM in. It knows who it is again." },
    [F_ROMLOOSE] = { P_ROM, T_PRESS, SY_GARBAGE, 2, 1, "It has crept up out of its socket. They do that when they get warm, like cats.", "It comes and goes when you breathe on it.", "You press it home. CRUNCH. Lovely." },
    [F_RAM] = { P_RAM, T_SWAP, SY_RAM, 1, 2, "One of the eight has a hole in it, and the hole has a burnt edge.", "Seven good ones, and one that remembers nothing.", "New memory in. What were we saying?" },
    [F_VIDEO] = { P_VIDEO, T_SWAP, SY_COLOUR, 1, 5, "The fins have gone brown. You could do toast on it. Somebody may have.", "It's putting out red where it means green. And it means it.", "New picture chip in." },
    [F_CRYSTAL] = { P_CRYSTAL, T_SWAP, SY_SLOW, 1, 4, "There's a crack right across the can.", "It should say 8 million. It says about 40.", "New crystal in. Tick tick tick, but quicker." },
    [F_FLAT] = { P_BATTERY, T_SWAP, SY_DATE, 0, 3, "It looks fine. They always do.", "0.2 volts. It is keeping the time by guessing.", "New battery in. It asks what year it is, and you tell it, gently." },
    [F_LEAK] = { P_BATTERY, T_CLEAN, SY_DATE, 2, 6, "It has leaked. There's blue fluff all over the track beside it.", "3.6 volts, but they're going everywhere except where they ought.", "Ten minutes with vinegar and an old toothbrush. The track shines. Don't use that toothbrush." },
    [F_RIBBON] = { P_KEYB, T_PRESS, SY_NOKEY, 2, 1, "The ribbon has come right out of its plug. It's just lying there.", "No circuit. Well, no. It isn't connected to anything.", "You push the ribbon home until it clicks." },
    [F_TEA] = { P_KEYB, T_CLEAN, SY_STICKY, 1, 1, "Tea. Milk, two sugars, and most of a biscuit.", "Every key is pressed at once, says the meter. It's the sugar.", "You wash it out and dry it with the hair dryer. It smells of digestives." },
    [F_HEADS] = { P_DRIVE, T_CLEAN, SY_DISK, 1, 2, "The heads are brown with fluff and old disks.", "The motor's fine. It just can't read through that.", "A cotton bud, a drop of spirit, and it can see again." },
    [F_LUNCH] = { P_DRIVE, T_CLEAN, SY_LUNCH, 2, 1, "There is a jam sandwich in the drive.", "The motor is turning. The sandwich is turning.", "You take out the sandwich. Strawberry. It has a catalogue on it." },
    [F_MOTOR] = { P_DRIVE, T_SWAP, SY_DISK, 0, 7, "It's clean, and the belt's on. It doesn't turn, though.", "12 volts going in and no turning at all. The motor has gone.", "New drive in. Whirr, clunk, whirr." },
    [F_HAIR] = { P_FAN, T_CLEAN, SY_HOT, 1, 3, "It is stuffed with black cat hair. Edwin looks out of the window.", "12 volts, and it would turn if it could.", "You pull out enough to make another cat." },
    [F_SEIZED] = { P_FAN, T_SWAP, SY_NOISE, 2, 5, "The bearing's dry. It turns as if it has to think about it.", "12 volts, and a noise like a cement mixer with opinions.", "New fan in. Listen. Exactly." },
    [N_PLUG] = { P_PLUG, T_PRESS, SY_DEAD, 0, 1, "It isn't plugged in.", "No volts. It isn't plugged in.", "You plug it in." },
    [N_KNOB] = { P_KNOB, T_PRESS, SY_DIM, 0, 1, "The brightness is turned all the way down.", "There's a picture there. Somebody has turned it down.", "You turn the brightness up." },
    [N_USER] = { P_KEYS, 9, SY_FINE, 0, 2, "", "", "" },
};
static const struct part { const char *name, *what, *fine, *reads; uint8_t price; } parts[SPOTS] = {
    { "Fuse", "stops the fire being a big one", "The wire's in one piece.", "A good circuit.", 1 },
    { "Power supply", "turns the wall into 5 volts", "Clean, dry, and nobody living in it.", "5.0 volts. 12.0 volts. Textbook.", 24 },
    { "Capacitors", "keep the volts smooth", "Three flat tops. That's how you want them.", "Charging nicely.", 4 },
    { "Processor", "does the thinking", "All forty legs in their holes, and no smell.", "5 volts, and busy.", 18 },
    { "ROM", "knows what sort of computer it is", "Sitting square, with its sticker on.", "5 volts, and talking sense.", 12 },
    { "Memory", "eight chips, and it needs all of them", "Eight chips, no holes.", "All eight present.", 9 },
    { "Picture chip", "draws the picture", "Warm, but not toast.", "Red, green, blue. All there.", 16 },
    { "Crystal", "the heartbeat", "Shiny, and in one piece.", "8 million a second, give or take.", 3 },
    { "Battery", "remembers the date", "Dry as a bone.", "3.6 volts.", 5 },
    { "Keyboard plug", "where the typing comes in", "The ribbon's in, and it's dry.", "Every key accounted for.", 11 },
    { "Disk drive", "goes whirr, then clunk", "Clean, and there's nothing in it but air.", "12 volts, and turning.", 38 },
    { "Fan", "blows", "It spins when you flick it.", "12 volts, and blowing.", 8 },
    { "Plug", "", "It's plugged in. You have to check.", "240 volts. Best not to check that again.", 0 },
    { "Brightness", "", "It's turned up.", "It's a knob.", 0 },
    { "Keyboard", "", "All the keys are there, and so are some crumbs.", "It's a keyboard.", 0 },
};
static const struct machine { const char *name, *maker, *about; uint8_t wide, fore, back, edge, from, rate; uint16_t has; } machines[MACHINES] = {
    { "Thistle 48", "Thistle Research, 1982", "Rubber keys. Like typing on a hot water bottle.", 32, 0, 7, 7, 1, 10, 0x2ff },
    { "Haddock 64", "Haddock Home Electronics, 1983", "Brown, round and everywhere. Its tape deck is asleep.", 32, 11, 1, 9, 1, 12, 0x2ff },
    { "Kelso Model 2", "Kelso Educational, 1982", "Every school has one. Every one has been leant on.", 32, 15, 0, 0, 1, 14, 0x2ff },
    { "Mercat PC", "Mercat Business Machines, 1984", "Beige. Heavy. Costs more than the car.", 64, 7, 0, 0, 2, 20, 0xfff },
    { "Tourist Luggable", "Tourist Computer Co., 1983", "28 pounds and a handle. They call it portable.", 64, 14, 0, 0, 3, 22, 0xfff },
    { "Ledger 80", "Ledger Office Systems, 1981", "Does the wages. Green, and proud of it.", 64, 10, 0, 0, 2, 20, 0xeff },
    { "Scrivener", "Scrivener Word Machines, 1985", "A typewriter that went to college. Comes with its own printer.", 64, 10, 0, 0, 2, 16, 0xeff },
    { "Indigo One", "nobody you have heard of", "Nine inches of screen, one button and no fan. Somebody was sure.", 64, 0, 15, 15, 99, 30, 0x7ff },
};

/* ---- what the screens say ---- */
static const char *const hello[MACHINES] = {
    "||||||||||||||||||(c) 1982 Thistle Research Ltd",
    "|  **** HADDOCK 64 BASIC V2 ****||64K FITTED  38K FREE  26K SULKING||READY.|",
    "|Kelso Model 2  32K||Kelso BASIC||>",
    "Mercat PC  BIOS 2.11|(C) 1984 Mercat Business Machines||\1 KB OK||Starting. Please have a seat.||A>",
    "TOURIST LUGGABLE|Gross weight 28 lb. Bend from the knees.||\1 KB OK||A>",
    "LEDGER/80   Office System 2.2   64K||Good morning. It is Thursday somewhere.||A>",
    "SCRIVENER  Word Machine 1.4|Drive A: ready.  Printer: warming up its bell.||Page 1, line 1||Dear Sir,|",
    "||||||||||                            Hello.",
};
static const char *const happy_home[] = {
    "10 PRINT \"I AM GREAT \";|20 GOTO 10|RUN|I AM GREAT I AM GREAT I AM GREAT I AM GREAT I AM GREAT I AM GREAT I AM GREAT I AM GREAT |BREAK IN 20, THANK GOODNESS",
    "PRINT 2+2|4||PRINT \"THANK YOU\"|THANK YOU",
    "LOAD \"\"|SEARCHING|FOUND: GIANT TURNIP 3|LOADING (BACK IN 11 MINUTES)",
    "PRINT \"HELLO\"|HELLO||PRINT \"IS THAT ALL?\"|IS THAT ALL?",
    "LOAD \"HOMEWORK\"|FOUND: HOMEWORK|FOUND: JET TROUSERS|LOADING JET TROUSERS",
};
static const char *const happy_desk[] = {
    "DIR||LETTER    DOC|LETTER2   DOC|LETTER    OLD|LETTER    NEW|LETTER2   NEW|REAL1     DOC||6 files. 5 of them are the same.||A>",
    "WAGES||Working out wages...|Working out tax...|Working out how much is left...|Sorry.||A>",
    "TYPE README||Congratulations on your new computer.|Before reading this file, please read this file.||A>",
    "CHECK A:||Disk in drive A is fine.|Disk in drive B is a coaster.||A>",
    "CALC 6*7||42||A>CALC WHY||Not enough memory.||A>",
};
/* of each sign, four; the second of each pair of sets is for the desks */
static const char *const ram_home[] = {
    "|48K FITTED|47K FOUND|1K WAS HERE A MINUTE AGO", "|MEMORY TEST|ONE.. TWO.. THREE.. FIVE||MEMORY TEST|ONE.. TWO.. WHO ARE YOU?", "|OUT OF MEMORY IN 10||OUT OF MEMORY IN 10||OUT OF WHAT, SORRY?", "|MEMORY FULL|DELETE SOMETHING? (Y/N)|I HAVE FORGOTTEN WHAT Y IS",
};
static const char *const ram_desk[] = {
    "\1 KB OK|Parity check 2||One of your memories is not a memory.|System halted to think about it.", "Counting memory...|\1 KB||Counting it again, as that can't be right...|Sulking.", "201 Memory error at 4000:0000||Press F1 to forget.", "Not enough memory to say how much memory there is.",
};
static const char *const odd_home[] = {
    "|TOASTER READY.|BROWNING 1-6?", "|SYNTAX ERROR IN 0|SYNTAX ERROR IN SYNTAX ERROR|SYNTAX", "|(C) 1982 SOMEBODY ELSE|LEVEL CROSSING CONTROL V1||BARRIER: UP. I THINK.", "|READ Y|READ Y|WHO IS Y? I HAVE READ Y TWICE",
};
static const char *const odd_desk[] = {
    "No ROM BASIC.|No ROM anything, now you come to mention it.|System halted.", "WASHING MACHINE BIOS 1.0|40 degrees. Cottons.|Door locked.", "Bad or missing Command.|You have not been firm enough.", "Divide overflow.|Multiply underflow.|Add sideways.|I want to go home.",
};
static const char *const nokey_home[] = {
    "|KEYBOARD NOT FOUND||PRESS ANY KEY", "|IS ANYBODY THERE?|(ONE KEY FOR YES,|TWO KEYS FOR NO)", "|READY.||READY.||WELL, I'M READY.", "|NO KEYBOARD.|PLEASE TYPE Y TO BUY ONE",
};
static const char *const nokey_desk[] = {
    "\1 KB OK|Keyboard not found.||Press any key to continue.", "301 Keyboard error.|Type FIX to fix it.", "Keyboard missing.|Last seen: in front of the screen.|Press F1 if you find it.", "No keyboard.|Would you like to (T)ype your complaint?",
};
static const char *const sticky_home[] = {
    "READY.|SSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSSS|SYNTAX ERROR, AND A HISS", "PRINT \"HELLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLL", ">,,,,,,,,,,,,,,,,,,,,,,,,,,,,,|TOO MANY COMMAS|,,,,,", "10 PRIN77777777777777777777777|77777777777777|WHAT HAVE YOU SPILT",
};
static const char *const sticky_desk[] = {
    "A>dirrrrrrrrrrrrrrrrrrrrrrrrrrrrr|Bad command or file nameeeeeeeee|||A>eeeeeeeeeeee", "A>;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;|Is that wink meant for me?|A>;;;;;;;;;", "Dear Sirrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr|rrrrrrrrrrrrrrrrrr|Keyboard buffer full of tea.", "A>                                    |The space bar is stuck. Space is big enough.",
};
static const char *const disk_desk[] = {
    "General failure reading drive A.|Major disaster reading drive B.||Abort, Retry, Have a biscuit?", "Not ready reading drive A.|Nobody is ever really ready.||Abort, Retry, Sigh?", "Data error reading drive A.|It says 'mmf'.||Abort, Retry, Ignore? I|Ignoring.||Abort, Retry, Ignore?", "Sector not found.|Track not found.|Disk drive feeling a bit lost.||Abort, Retry, Ask a policeman?",
};
static const char *const lunch_desk[] = {
    "Unknown media type: JAM|Insert a disk in drive A, and a plate under it.", "Reading drive A...|Track 0: bread|Track 1: butter|Track 2: strawberry||Not a system disk.", "Disk in drive A is soft.|It is not meant to be that soft.", "Drive A: crumbs error at sector 3.|Abort, Retry, Toast?",
};
static const char *const date_desk[] = {
    "Current date is Tue 1-01-1980|Current time is a bit before that|Enter new date:", "Clock error.|It is either 4 o'clock or 1066.|Enter new date:", "Your file LETTER was last changed|in 74 years' time. It is very good.||Enter new date:", "Battery low.|Time is a ill uu us on.|Enter new date:",
};
static const char *const mouse_any[] = {
    "|MOUSE FOUND.|||NOT THAT SORT.", "|EEK|||EEK|||SYNTAX ERROR IN EEK", "|SOMETHING IS EATING LINE 40|||SOMETHING IS EATING LIN", "|DEVICE FOUND: SMALL, WARM|||INSTALL A DRIVER? IT MIGHT|LIKE A LITTLE HAT",
};
static const char *const hot_desk[] = {
    "A>||It is getting warm in here.||I said it is getting warm in h", "A>FAN|Bad command.||A>PLEASE FAN|Ba", "Temperature: 41|Temperature: 58|Temperature: 79|Temperature: gas mark 4|Tempe", "Starting up...|All is well.|All is well.|All is w",
};
static const char *const noise_desk[] = {
    "CAN YOU HEAR ME?|CAN YOU HEAR ME OVER THE FAN?||NO, NOR ME.||A>", "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRR||(That was the fan. Everything else is fine.)||A>", "Fan error: too much fan.||A>", "Your aeroplane is ready to board.||A>",
};
static const char *const loop_any[] = {
    "STARTING UP...|STARTING UP...|STARTI", "HELLO|HELLO|HELLO|HELL", "ONE MOMENT PLEASE|ONE MOMENT PLEA", "WAIT, WHERE WAS I|WAIT, WHERE WAS",
};
/* the attract mode's machine, and the front page's */
static const char *const boot_words =
    "INDIGO BIOS 1.0   (C) 1992 INDIGO COMPUTERS||\1 KB OK||Keyboard found.  Mouse found.  Cat found.|Cat is on the keyboard.||Loading NOFAULT.EXE ...|Loading the kettle ...|Divide by biscuit at 0040:1985|Abort, Retry, Ignore? I||Ignoring.||C>NOFAULT";

/* ---- what people say about it ---- */
static const char *const moans[SYMPTOMS][3] = {
    [SY_FINE] = { "It only talks in CAPITALS. I feel shouted at.", "It says READY. I've waited three days. It never does anything.", "I typed in 'make dinner' and it was quite rude." },
    [SY_DIM] = { "It hums and the light's on, but the screen's as black as a cellar.", "I can hear it, but I can't see it. Like my upstairs neighbour.", "My nephew was 'adjusting the picture'. There isn't one now." },
    [SY_NOISE] = { "It works. It just does it very loudly.", "It sounds like a lorry on a hill. The dog has moved out.", "I can't hear myself type." },
    [SY_DATE] = { "It thinks it's 1980. I'd let it, but it does the invoices.", "It asks me the date every single morning. I feel it should know.", "It has dated all my letters in the next century." },
    [SY_HOT] = { "It's fine for ten minutes, then off it goes. Like my Derek.", "It gets hot, and then it gets quiet.", "I've been keeping it going with an ice lolly." },
    [SY_COLOUR] = { "Everything's gone a funny colour. Is it meant to be pink?", "The sky is red and the grass is blue. It's very upsetting.", "It looks the way I felt after the works do." },
    [SY_WOBBLE] = { "The picture wobbles. I've had to sit down.", "It's gone all wavy, like something's about to be remembered.", "The words won't keep still. I chased one right off the edge." },
    [SY_SLOW] = { "It's gone ever so slow. It was Tuesday when I pressed that.", "You press a key and go and make the tea, and there it isn't.", "It used to be fast. Well. It used to be less slow." },
    [SY_LUNCH] = { "It won't read my disk. Also, has anyone seen a sandwich?", "It's making a squelching noise. Computers don't squelch, do they?", "Our Kevin says he 'backed up his lunch'." },
    [SY_DISK] = { "It makes a noise like a duck and says GENERAL FAILURE. Who is he?", "It won't read a disk. I've ironed it and everything.", "Abort, retry, ignore. I've tried all three. I've tried them in order." },
    [SY_STICKY] = { "It types by itself. All the S's. I think it's a snake.", "I may have set a mug down near it. On it. In it.", "It's possessed. And it's a bit sticky." },
    [SY_NOKEY] = { "It says press any key. I've pressed them all. Twice.", "It doesn't listen to a word I type.", "It wants a keyboard. It HAS a keyboard. I've shown it." },
    [SY_MOUSE] = { "It squeaks, and I don't mean the chair.", "Something in there ate the manual. Chapter four, mostly.", "It's warm, it rustles, and it likes cheese." },
    [SY_ODD] = { "It thinks it's something else. I asked for a letter and it asked what setting.", "It says some very strange things. I've written them down for the vicar.", "It isn't itself. I don't know who it is." },
    [SY_RAM] = { "It forgets things. I'd just got to the end, too.", "It counts up to something, then it gets cross.", "It says it hasn't the memory. Well, join the queue." },
    [SY_GARBAGE] = { "It comes up all squiggles. Is that Dutch?", "I only moved it from the table to the other table, and now it's gibberish.", "It looks like somebody dropped the alphabet." },
    [SY_BLANK] = { "I get a nice plain colour and nothing else. It's restful, but it isn't what I paid for.", "It just stares at me.", "It comes on, and then it doesn't come on any more than that." },
    [SY_LOOP] = { "It starts. Then it starts. Then it starts. It never middles.", "On, off, on, off. The neighbours think we're having a disco.", "It can't make its mind up, and I know how it feels." },
    [SY_POP] = { "It went BANG and the cat's not been down since.", "There was a pop, and a smell like a chip pan.", "It let some smoke out. Can you put it back in?" },
    [SY_DEAD] = { "It's dead. It was fine yesterday, and now it's dead.", "Nothing. Not a light, not a beep. I've tried being nice to it.", "It won't come on. I've turned it off and on again. Mostly off." },
};
static const char *const signs[SYMPTOMS] = { "Nothing wrong?", "Black screen", "Very loud", "Wrong date", "Gets hot, goes off", "Funny colours", "Wobbly picture", "Terribly slow", "Squelches", "Won't read disks", "Types by itself", "Ignores the keys", "Squeaks", "Talks nonsense", "Forgets things", "Squiggles", "Plain colour", "Keeps restarting", "Went bang", "Dead" };

enum { W_GRANNY, W_YUPPIE, W_KID, W_PUNK, W_TEACHER, W_PLUMBER, W_KEEPFIT, W_DOCTOR, W_AUTHOR, W_BOBBY, W_WIZARD, W_RIVAL, W_STRANGER, PEOPLE };
static const struct who { const char *name, *hi, *thanks, *cross; } whos[PEOPLE] = {
    { "Mrs Ogilvie", "Hello, pet. Is this where you mend the televisions that argue?", "You're a treasure. I've brought you a jar of something. Don't open it indoors.", "Well, I shan't say anything, pet. I'll just say it to everybody." },
    { "Giles Fanshawe", "Ciao. I need this by yesterday. I've a lunch, and a lunch after that.", "Super. I'll have my girl send a cheque. I haven't got a girl. Here's cash.", "Not super. Not remotely super." },
    { "Wee Davie", "Haw, it's broke, and my dad disnae know yet.", "Ya dancer! If anybody asks, I was never here.", "Aw, naw. He's going to know now." },
    { "Spanner", "Alright. This belongs to my band. We're called No Refunds.", "Nice one. You're on the guest list. It's in a garage. Bring a chair.", "We'll write a song about you. It'll be short, and you'll know it's you." },
    { "Mr Pennycook", "Good morning. Somebody in 3B has been at this. I have my suspicions, and a seating plan.", "Excellent. Nine out of ten. I do not give tens.", "See me." },
    { "Big Tam", "I can fix a boiler wi' my eyes shut. This has got me beat.", "Magic. If your pipes ever bang, you gie me a shout.", "Even I'd have hit it wi' something by now." },
    { "Yvonne", "And hello! And two! I do my class music on this and it's gone and three and four!", "And thank you! And breathe! Look at your shoulders, they're up by your ears!", "And I am very! And disappointed! And rest." },
    { "Dr Okafor", "Good morning. The patient is beige, about three years old, and has stopped responding.", "A full recovery. You have a good bedside manner, for a bench.", "In my job, they'd want that explained in writing." },
    { "Cordelia Blyth", "I'm on chapter thirty. He is about to open the door. It is the ONLY copy.", "You've saved him! You've saved them all! Except the ones in chapter thirty-one.", "I shall put you in the next one. You'll not see the end of it." },
    { "PC Laidlaw", "Morning. I've reason to believe this is a computer.", "Much obliged. I'll be taking no further action.", "I'll be making a note of that. Slowly. In capitals." },
    { "Malcolm the Mystic", "I foresaw that it would break. I did not foresee when. Or how. Or the price.", "I knew you would do it. I knew it all along. I had my fingers crossed.", "A dark cloud hangs over this shop. It's over there, by the kettle." },
    { "Brad Sterling", "Brad Sterling, Megabyte City. We don't mend them, friend. We sell them another one!", "", "" },
    { "A stranger", "I was told you look at a thing before you change it. Is that true?", "", "" },
};

/* ---- the telephone ---- */
static const struct call { const char *says, *say[3], *then[3]; int8_t rep[3], cash[3]; } calls[] = {
    { "My screen says 'press any key'. I've looked and looked. Which one's the Any key?", { "It's the big one at the bottom.", "Any one you like, as long as it isn't Q.", "They charge extra for that. I can sell you one." }, { "Oh! It's called something else on mine. Thank you, dear.", "What's wrong with Q? ...Hello? What's wrong with Q?", "How much? Ten pounds? I'll send my son round with it." }, { 3, 1, -4 }, { 0, 0, 10 } },
    { "I've put the disk in, like it says, and now it wants another, and I can't get a third one in.", { "Ah. You take the first one out first.", "How many are in there now?", "Push harder." }, { "...It never said that. It should say that.", "Seven. Is that a lot?", "There we go! Now it's smoking." }, { 3, 2, -3 }, { 0, 0, 0 } },
    { "Is that the computer shop? The cup holder's broken off my computer.", { "The slot with the little door? That's for disks.", "What sort of cup was it?", "We do a saucer for the larger machine." }, { "Then where do I put my tea?", "A mug. One of those big ones. 'World's Best Uncle'.", "I'll take two." }, { 2, 1, -1 }, { 0, 0, 6 } },
    { "I'd like to buy the internet.", { "It's 1985. Try again in ten years.", "I'll put you on the waiting list.", "It's in the back. It's quite heavy." }, { "I'll put it in the diary.", "How long's the list? Just me? Ooh.", "I'll bring the van." }, { 2, 2, -2 }, { 0, 0, 0 } },
    { "My computer's got a virus, and I've kissed it goodnight. Am I all right?", { "You'll be fine. It can't jump.", "Keep warm, and keep it off school.", "I'd see a vet." }, { "Oh, thank heavens. And the cat?", "I'll make it soup.", "I rang the vet. They said to ring you." }, { 3, 2, 0 }, { 0, 0, 0 } },
    { "The manual says 'hit Return'. I've hit it, and it's in two bits.", { "Press it. Gently. Always gently.", "Bring it in, and I'll see what I can do.", "Did it work, though?" }, { "They should print that on the front.", "I'll get a bag for the bits.", "...Yes. It did, actually." }, { 3, 2, 1 }, { 0, 5, 0 } },
    { "I want one that does the washing-up.", { "That's a teenager.", "That's a dishwasher.", "The Scrivener's good with plates. Drive A." }, { "Ha! Mine's broken as well.", "I've got one. It can't spell.", "I'll be straight down." }, { 3, 1, -3 }, { 0, 0, 0 } },
    { "It says I've 'performed an illegal operation'. Should I go to the police, or will they come here?", { "It only means it got confused.", "Stay where you are. Don't touch the kettle.", "I'd get a good solicitor." }, { "So did I. I've packed a bag.", "I've already touched the kettle.", "It IS a good solicitor's. That's who's ringing." }, { 3, 0, -2 }, { 0, 0, 0 } },
    { "I've got wizard trouble. He's at the bridge, and he won't take the lamp.", { "Have you tried GIVE LAMP TO WIZARD?", "Nobody can help you with that wizard.", "Hit him with the turnip." }, { "I've... been typing it in German. Thank you.", "Three weeks. Three weeks I've been on that bridge.", "IT WORKED. THE TURNIP. OF COURSE. THE TURNIP." }, { 3, 1, 4 }, { 0, 0, 0 } },
    { "Do you do waterproof ones? It's for a duck.", { "No. And I've more questions than you do.", "I could put it in a bag.", "What does the duck want it for?" }, { "He said you'd say that.", "He's nodding.", "Accounts." }, { 1, 2, 3 }, { 0, 4, 0 } },
    { "Hello! We are ringing everyone in your area about double glazing.", { "No, thank you.", "My computer needs windows. Do you do small ones?", "Put the phone beside Edwin." }, { "...All right. Bye, then.", "Small ones? I'll have to ask my manager.", "He was on for forty minutes. They've agreed a price." }, { 0, 1, 2 }, { 0, 0, 3 } },
    { "I turned it off and on again, like you said. Now all the lights are out in the street.", { "Which switch was it, exactly?", "Turn it off and on again.", "Who told you that? Wasn't me." }, { "The big one. In the wee hut. With the sign.", "They're back! You ARE good.", "It was a voice like yours." }, { 1, 4, -2 }, { 0, 0, 0 } },
    { "How do I get out of this program? I've been in it since Sunday.", { "Nobody knows. People have raised families in there.", "Hold down Escape and think of something nice.", "Is it dark?" }, { "We've put up curtains.", "I'm out! I'm OUT! What year is it?", "It is pitch dark. Something may be about to eat me." }, { 2, 4, 1 }, { 0, 0, 0 } },
    { "It's your uncle. I'm ringing from Tenerife. Is the shop still there?", { "It's still here.", "Define 'there'.", "What shop?" }, { "Good. And the cat? No, put him on. Hello, Edwin.", "That's what I said to your aunt.", "Ha ha. ...Ha. Is that a joke? Hello?" }, { 1, 1, 1 }, { 0, 0, 0 } },
};
enum { CALLS = ARRAY_SIZE(calls) };

/* ---- the post: what is on the mat, and on which morning ---- */
static const struct letter { uint8_t day; const char *says; } letters[] = {
    { 1, "Dear you,||By the time you read this I'll be in Tenerife. The shop is yours for four weeks. The rent's due on Fridays. The kettle sticks.||People will tell you what's wrong with it. They'll be wrong. Switch it on, see what it says, and have a LOOK before you change anything.||Take out the plug before you put your hand in. I can't say that loud enough in a letter.||Your loving uncle||PS. Feed the cat. He'll say you haven't." },
    { 3, "THE COURIER|||MEGABYTE CITY TO OPEN ACROSS THE ROAD||'Why mend it?' says owner.||A giant computer shop opens on the High Street this week, with a car park, a balloon arch and a man dressed as a floppy disk.||Asked about the wee repair shop opposite, owner Brad Sterling said: 'Is that what that is?'" },
    { 6, "Dear shop,||My mum says you fixed our Haddock and now I have to do my homework on it.||I hope you are happy.||Davie (age 10)" },
    { 8, "PITTENDREICH HIGH SCHOOL||Dear Sir or Madam,||Form 3B has had the computer room to itself over a wet lunchtime. Three will be with you this morning. I enclose my apologies, and a seating plan.||A. Pennycook" },
    { 11, "MEGABYTE CITY|||FRIEND!||Did you know you could be working somewhere with a CARPET?||I'll give you 200 pounds for the shop and everything in it. Not the cat. He looked at me.||Brad" },
    { 13, "Dear you,||Having a lovely time. I've taken up the accordion. Your aunt's taken up walking.||I hear you've got the place busier than I ever did. Don't let it go to your head. Let it go to the roof. The roof leaks.||Your loving uncle" },
    { 16, "THE COURIER|||'IT JUST NEEDED PLUGGING IN'||Megabyte City sold a pensioner three computers in one week because hers 'didn't work'. The wee repair shop across the road plugged in the first one and charged her nothing.||'I'm keeping the other two for bookends,' she said." },
    { 19, "To whoever looks before they change things,||I'm bringing you something this morning. There's only the one. Everybody I've shown it to has told me to get another.||I don't think there IS another.||It hasn't got a name yet. Well. It has half of one." },
};
static const char *const tale_good =
    "It's Friday, and it's gone half past five.||The stranger from yesterday is at the door again, with a paper bag.||'They all told me what was wrong with it,' the stranger says. 'You told me what was right with it. I've a shed, some money, and an idea for a computer that's pleased to see you. I need somebody who'll look at a thing first.'||There's a name on the bag. It's half a word and a colour.||INDIGO.||Your uncle can have his kettle back.";
static const char *const tale_fair =
    "It's Friday, and it's gone half past five.||Your uncle comes in with a suntan, an accordion and a donkey made of straw.||He looks at the books. He looks at the shelves. He looks at you for quite a long time.||'It's still here,' he says. And then, 'I thought it would be a car park.'||From your uncle, that's a medal.||He says you can stay. So does Edwin, by not leaving.";
static const char *const tale_poor =
    "It's Friday, and it's gone half past five.||Across the road, the man dressed as a floppy disk is waving.||Your uncle rings. You tell him how it went. There's a long wait, and some accordion.||'Och,' he says. 'You should have seen MY first month. I set fire to a vicar.'||He's sending you the rent. He says to start again on Monday, and this time to look first.";
static const char *const tale_broke =
    "The landlord has been, and the till hadn't enough in it.||He was very nice about it. He let you keep the kettle.||Brad Sterling has offered you a job. It comes with a carpet. You'd be the one in the floppy disk costume.||Or you could ring your uncle, say nothing about any of this, and begin again.";

static const char *const strokes[] = { "Edwin allows it.", "Edwin has been fed. Edwin says he hasn't.", "Edwin is holding down the counter. It hasn't got away yet.", "Edwin purrs at 50 hertz. You check it with the meter.", "Edwin has read the letter from your uncle. He has underlined something.", "Edwin is off duty.", "He's sitting on the one you want. He always is." };
static const char *const kettles[] = { "You put the kettle on. It sticks.", "Tea. Nowhere near the keyboards.", "You have a biscuit, and look busy at the window.", "You tidy the drawer of things that might come in. They might.", "You wind up a cable, over and under, the way you were shown." };
static const char *const zaps[] = { "ZAP! You sit down for half an hour. You can taste pennies.", "ZAP! Your hair says what you're thinking. Half an hour goes by.", "ZAP! The sign said UNPLUG IT FIRST. It said it in red. Half an hour goes by." };
static const char *const howto[] = {
    "1  Somebody brings a computer, and tells you what's wrong. They're guessing.",
    "2  On the bench, switch it ON and read its screen. Then open the lid.",
    "3  LOOK at the parts. If they all look fine, switch on and use the METER.",
    "4  PRESS home what's loose, CLEAN what's dirty, SWAP what's dead.",
    "5  Switch on again. If it's happy, give it back and choose a fair bill.",
    "   Hands inside with the power on? You only do that once. Well. Twice.",
    "   Parts come next morning. Or from across the road, now, for double.",
    "   Rent is on Fridays. And some of them have nothing wrong at all.",
};
