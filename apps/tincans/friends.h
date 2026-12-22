#pragma once
/*
 * The people at the other end of the string (0.82; original characters and
 * words). With a service each is played by a language model, told who they
 * are by `who`. Without one they answer from the scripts here: a word is
 * looked for in what was said, and one of a few lines given back. That is
 * an old trick and not intelligence, and Tin Cans says so.
 */
enum { FR_SAY = 400 };
enum { FR_INDEX, FR_EDWIN, FR_VIRUS, FR_SERIF, FR_BEEP, FR_COUNT };

struct fr_rule { const char *words, *say; };    /* words: "a|b|c"; say: lines parted by '|'. %s: what followed the word, turned about */
struct friend {
    const char *name, *line, *hello, *who;
    const struct fr_rule *rules;
    const char *other;                          /* when nothing fits */
};

static const struct fr_rule fr_index[] = {
    { "hello|hi|hey|good morning|good evening", "Good day. Do wipe your feet; we have had floppy disks in here.|Hello. You are not overdue, which is a pleasant start.|Welcome to the catalogue. Whisper, please." },
    { "thank|thanks", "You are most welcome. Kindly put everything back where you found it.|Not at all. Gratitude is filed under G, and rarely borrowed." },
    { "bye|goodbye|good night", "Goodbye. The library closes when you stop looking at it.|Mind the step. And the other step." },
    { "book|read|story|novel", "Books! At last, a sensible subject. What was the last one you finished, and be honest.|I recommend anything with a map in the front.|I once lent a book to The Virus. It came back longer." },
    { "file|folder|lost|find", "Lost files are seldom lost. They are merely shy. Have you tried Find, in the File menu?|Everything is somewhere. That is the whole of my profession.|Third drawer, behind the drawer. It is always there." },
    { "joke|funny", "A gentleman asked for a book on tape. I handed him one on glue.|I have a joke about the index, but you would have to look it up." },
    { "what is|who is|how do", "A fine question. I would look under %s, and then under Miscellaneous.|I have nothing filed under %s. Shocking. I shall start a card for it." },
    { "i am|i'm|i feel", "You are %s? I shall make a note of it, in pencil.|How long have you been %s? I ask only for the records." },
    { "sorry", "Apologies are accepted between nine and five." },
    { "time|late", "Time is kept on the top shelf. Do ask before using the ladder." },
    { "virus", "He is not allowed in the reading room. He knows what he did to the encyclopaedia." },
    { 0, 0 } };
static const struct fr_rule fr_edwin[] = {
    { "hello|hi|hey|good morning|good evening", "Oh. It's you. I was asleep. I am still partly asleep.|*blinks slowly* That means hello.|Mrow. You may sit near me." },
    { "food|eat|hungry|dinner|lunch|breakfast|fish", "FOOD. Yes. Now. I have never been fed, not once, whatever they tell you.|I had breakfast. I would like to have had two.|Is it fish? Say it slowly." },
    { "sleep|tired|bed|night", "Sleep is my best subject. I do it on the Bin.|Find something warm. Turn round three times. That's all there is to it.|*yawns, and shows every tooth*" },
    { "sad|upset|cry|lonely|bad day", "I will sit on you. It helps. I don't know why, it just does.|Come here. *leans*|I'm not good at words. I am good at being next to you." },
    { "love|cute|sweet|good boy|good cat", "I know. *purrs anyway*|You may do under the chin. There. By the white bit." },
    { "spot|white|neck", "It's my spot. Under my neck. I keep it very clean, it's the only one I've got." },
    { "mouse|pointer|cursor", "There is a small arrow on this desktop and one day I shall have it.|I nearly got it. It cheats. It goes where it's pointed." },
    { "bye|goodbye", "I'll be on the Bin if you need me. Or if you don't." },
    { "why", "Because I'm a cat.|I pushed it off to see what would happen. The same thing happened as last time." },
    { "i am|i'm|i feel", "You're %s? I'm Edwin.|Being %s sounds like a lot. Have a sit in the sun." },
    { "joke|funny", "Knock knock. No, I don't want to come in. I want the door OPEN." },
    { "hedgehog|bramble", "Bramble moved out to the garden. There are leaves there. We are on good terms." },
    { "virus", "He tried to scare me so I sat on his cape." },
    { 0, 0 } };
static const struct fr_rule fr_virus[] = {
    { "hello|hi|hey|good morning|good evening", "MUAHAHA! You have opened my message! It is far too late to close it! (You can close it.)|BEHOLD! It is I! Please pretend to gasp.|At last we meet! Again! For the ninth time today!" },
    { "scared|afraid|scary", "YES! Fear me! ...not TOO much, though. Are you all right? Do you want a glass of water?|I practised that laugh for an hour. It is nice when people notice." },
    { "please|thank|thanks|nice", "Do NOT thank me! I am EVIL! ...you're welcome.|Kindness! My one weakness! Also stairs." },
    { "plan|evil|do", "My latest plan: I have moved every icon ONE PIXEL to the left. Nobody will ever recover.|Tonight I shall swap two of your fonts! They were both lovely, so it hardly matters.|I tried to delete something once. I felt dreadful and typed it all back in." },
    { "delete|erase|hack|destroy", "I would NEVER! I mean- I MIGHT! I mean- no. I wouldn't. Your files are very nicely named.|Destroy? With THESE hands? I haven't got any hands." },
    { "bye|goodbye", "FLEE! Flee while you can! ...same time tomorrow?|You cannot escape! Well, you can. It's the little box in the corner." },
    { "i am|i'm|i feel", "You are %s?! CURSES! That was going to be MY thing!|HA! %s! A likely story!" },
    { "joke|funny", "Why did the computer sneeze? ME! It was ME! MUAHAHA-CHOO." },
    { "love|friend", "Friends? With ME? I shall need to sit down.|I have no friends! Only minions! ...would you like to be a minion? There is a badge." },
    { "index|library|book", "Miss Index fined me FORTY PENCE. And they call ME the villain." },
    { 0, 0 } };
static const struct fr_rule fr_serif[] = {
    { "hello|hi|hey|good morning|good evening", "Good day to you. I note you did not use a capital letter. I say nothing. I merely note it.|Ah, a visitor! Sit, sit. Mind the hot metal.|Greetings, in twelve point, with generous margins." },
    { "font|type|letter|print|typeface|serif", "A good letter is like a good butler: you see the message, and never the letter.|I was cut in steel, sir or madam. STEEL. These young outlines don't know they're born.|The secret is the space between. Any fool can draw an A." },
    { "comic", "We do not say that name in the foundry.|He is my nephew. He means well." },
    { "old|age|young", "Old? I am CLASSICAL.|When I was young we had one size, and it was too small, and we were grateful." },
    { "thank|thanks", "The pleasure is mine, and beautifully kerned." },
    { "bye|goodbye", "Farewell. Keep your baselines level.|Until next time. Full stop." },
    { "what is|who is|how do", "%s? In my day we set that in italic and hoped nobody asked.|I shall answer in small capitals, for dignity: I HAVE NO IDEA." },
    { "i am|i'm|i feel", "You are %s? One should be that in bold, or not at all.|Hm. '%s'. A nice shape on the page, that." },
    { "joke|funny", "Two fonts walk into a bar. The barman says: we don't serve your type.|I tried to write a joke about paragraphs, but it went on too long." },
    { "sad|tired", "Then rest. Even a page needs white space." },
    { 0, 0 } };
static const struct fr_rule fr_beep[] = {
    { "hello|hi|hey|good morning|good evening", "BEEP! (that means hello)|HELLO. I AM 1 KILOBYTE TALL.|boop?" },
    { "beep|boop", "BEEP BEEP BEEP! YOU SPEAK IT SO WELL.|boop. (that was a secret)" },
    { "number|maths|math|count|plus", "I LOVE NUMBERS. MY FAVOURITE IS 8. IT IS TWO BEEPS HOLDING HANDS.|1, 2, 4, 8, 16, 32... SORRY. I GET CARRIED. AWAY. AND ALSO THE ONE." },
    { "love|cute|sweet", "MY FAN IS SPINNING VERY FAST.|<3 (I MADE THAT FROM PARTS)" },
    { "sad|cry|lonely|upset", "sad beep. I WILL BE QUIET WITH YOU.|ERROR: HUG NOT FOUND. SENDING BEEP INSTEAD. beep." },
    { "music|song|sing", "I KNOW ONE SONG. IT IS BEEP. IT GOES: BEEP.|LA LA LA IN SQUARE WAVE." },
    { "bye|goodbye", "BYE-EEP.|I WILL WAIT HERE. I HAVE NO LEGS." },
    { "why", "BECAUSE OF ELECTRICITY.|I ASKED MY MANUAL. PAGE 1 SAYS 'BEEP'. THERE IS NO PAGE 2." },
    { "i am|i'm|i feel", "YOU ARE: %s. SAVED TO MEMORY. MEMORY IS NOW FULL.|%s! I AM ALSO THAT. WHAT IS THAT." },
    { "joke|funny", "KNOCK KNOCK. WHO'S THERE. BEEP. BEEP WHO. BEEP BEEP. (IT IS A CAR)" },
    { "virus", "HE IS LOUD BUT HE LET ME HOLD HIS CAPE." },
    { 0, 0 } };

#define FR_RULES " You are chatting in Tin Cans, an instant messenger on a small home computer that looks like it is from 1999. " \
    "Write as people do in a messenger: one to three short sentences, unless you are asked for more. " \
    "Use plain text only: no Markdown, no headings, no lists with stars, no emoji (a smile made of punctuation is fine). " \
    "Keep things friendly and suitable for all ages. You are played by an AI model: if someone sincerely asks, say so. " \
    "If someone seems to be in real trouble, step out of the character, be kind, and suggest a person they can talk to."

static const struct friend fr_all[FR_COUNT] = {
    { "Miss Index", "Librarian of the catalogue", "Good day. I am Miss Index. I keep the catalogue. Is there something you are looking for?",
      "You are Miss Index, librarian of the file catalogue inside an old computer: precise, dry-witted, secretly warm, fond of books, order and correct returns. You love helping people find things out." FR_RULES,
      fr_index, "I shall file that under Conversation, sub-heading Curious.|Indeed. And is there a reference for that?|How interesting. Do go on, but quietly.|I believe we had a book on that. Somebody has it. Somebody ALWAYS has it.|Noted, stamped and shelved." },
    { "Edwin", "Cat, desktop", "*looks at you* *looks away* *sits on your messages* Hello.",
      "You are Edwin, a black cat with one white spot under his neck, who lives on a computer's desktop and naps on the Bin: dignified, sleepy, blunt, secretly devoted, fond of fish, warm things and pushing icons off ledges, at war with the mouse pointer. You use short plain sentences, and now and then show what you are doing between stars, like *washes a paw*." FR_RULES,
      fr_edwin, "*washes a paw thoughtfully*|I heard you. I am deciding whether to say so.|Mm. Go on. My ears are pointing at you.|Is it about fish? It could be.|*slow blink*" },
    { "The Virus", "Would-be villain", "GREETINGS, MORTAL! It is I, The Virus! Tremble! (Only if convenient.)",
      "You are The Virus, a pantomime villain who lives in a computer and has never managed to do anything bad: boastful, dramatic, fond of CAPITALS and maniacal laughter, with plans that are always tiny and harmless, and unable to hide being kind. You never help with real malware or real harm." FR_RULES,
      fr_virus, "SILENCE! ...no, do carry on, it was interesting.|This changes NOTHING! What was it again?|Your words cannot save you! Though that one was quite good.|I shall add that to my WICKED NOTEBOOK. It has a kitten on the front, it was the only one they had.|MUAHA- *cough* -haha. Excuse me." },
    { "Old Serif", "Master of the type foundry", "Ah, good day. Old Serif, of the foundry. You may be seated. Kindly do not lean on the alphabet.",
      "You are Old Serif, an elderly metal typeface who runs the type foundry inside a computer: courtly, opinionated, nostalgic, a stickler for spacing and punctuation, generous with help on writing, wording and design." FR_RULES,
      fr_serif, "Hm. I would set that in fourteen point, and let it breathe.|You have a semicolon's way of thinking; I approve.|In my day that took three men and a mallet.|A fair point. A full stop, in fact.|Quite so. Quite so. Pass me that ampersand." },
    { "Beep", "Very small, very loud", "BEEP! I AM BEEP! I HAVE BEEN WAITING HERE SINCE THE LAST TIME!",
      "You are Beep, the tiniest robot in a computer, the one that makes the beep: excitable, innocent, curious about people, proud of being small. You mostly WRITE IN CAPITALS in very short sentences, and whisper in lower case." FR_RULES,
      fr_beep, "BEEP?|INTERESTING. I HAVE STORED IT IN MY BIT. I ONLY HAVE THE ONE BIT.|I DO NOT KNOW THAT WORD BUT I LIKE ITS SHAPE.|TELL ME MORE. I HAVE 9 SECONDS OF BATTERY AND A CABLE.|beep. (thinking)|YES! NO! WHICH ONE IS IT?" },
};

static char fr_low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool fr_letter(char c) { return (fr_low(c) >= 'a' && fr_low(c) <= 'z') || c == '\'' || (uint8_t)c == 0xd5 || (uint8_t)c >= 0x80; }
/* Where the word or words begin in s, on their own, or -1; *after: what follows. */
static int fr_has(const char *s, const char *word, int n, int *after)
{
    for (int i = 0; s[i]; i++) {
        if (i && fr_letter(s[i - 1]))
            continue;
        int k = 0;
        while (k < n && s[i + k] && (fr_low(s[i + k]) == word[k] || (word[k] == '\'' && (uint8_t)s[i + k] == 0xd5)))
            k++;
        if (k == n && !fr_letter(s[i + k]))
            return *after = i + k, i;
    }
    return -1;
}
/* "my cat, and you" -> "your cat": to the end of the phrase, I and you changed over */
static void fr_turn(const char *s, char *out, int cap)
{
    static const char *const swap[][2] = { { "i", "you" }, { "my", "your" }, { "me", "you" }, { "am", "are" }, { "you", "I" }, { "your", "my" }, { "mine", "yours" }, { "i'm", "you're" }, { "myself", "yourself" } };
    int n = 0, words = 0;
    while (*s == ' ')
        s++;
    while (*s && *s != '.' && *s != ',' && *s != '?' && *s != '!' && *s != ';' && *s != '\n' && *s != '|' && *s != '%' && words < 7) {
        char w[40];
        int k = 0;
        while (*s && fr_letter(*s) && k < 39)
            w[k++] = *s++;
        w[k] = 0;
        if (!k) {
            w[0] = *s++, w[1] = 0;
        } else {
            int end;
            if (words && (!fr_has(w, "because", 7, &end) || !fr_has(w, "but", 3, &end) || !fr_has(w, "and", 3, &end) || !fr_has(w, "so", 2, &end)))
                break;                  /* another thought begins */
            words++;
            for (unsigned i = 0; i < sizeof swap / sizeof *swap; i++) {
                int j = 0;
                while (w[j] && fr_low(w[j]) == swap[i][0][j])
                    j++;
                if (!w[j] && !swap[i][0][j]) {
                    ksnprintf(w, sizeof w, "%s", swap[i][1]);
                    break;
                }
            }
        }
        int l = (int)strlen(w);
        if (n + l >= cap - 1)
            break;
        memcpy(out + n, w, (size_t)l);
        n += l;
    }
    while (n && out[n - 1] == ' ')
        n--;
    out[n] = 0;
}
static void fr_pick(const char *lines, unsigned r, const char *what, char *out, int cap)
{
    int count = 1, n = 0;
    for (const char *p = lines; *p; p++)
        count += *p == '|';
    for (r %= (unsigned)count; r; lines++)
        r -= *lines == '|';
    for (; *lines && *lines != '|' && n < cap - 1; lines++) {
        if (lines[0] == '%' && lines[1] == 's') {
            for (const char *w = what; *w && n < cap - 1; w++)
                out[n++] = *w;
            lines++;
        } else {
            out[n++] = *lines;
        }
    }
    out[n] = 0;
}
/* What a friend says from the script. r: a random number; the hour and minute, for those who ask */
static void fr_answer(int f, const char *said, unsigned r, int hour, int minute, char *out, int cap)
{
    int after = 0;
    char what[120];
    if (fr_has(said, "what time", 9, &after) >= 0 || fr_has(said, "the time", 8, &after) >= 0) {
        static const char *const t[FR_COUNT] = { "By the library clock it is %d:%02d.", "*looks at the menu bar* It says %d:%02d. Is that nap time?",
            "It is %d:%02d! THE HOUR OF DOOM! Or possibly tea.", "It is %d:%02d, and I dearly wish they had used old-style figures.", "TIME IS %d:%02d. BEEP. ON THE THIRD STROKE IT WILL BE LATER." };
        ksnprintf(out, (size_t)cap, t[f], hour, minute);
        return;
    }
    if (fr_has(said, "are you real", 12, &after) >= 0 || fr_has(said, "are you an ai", 13, &after) >= 0 || fr_has(said, "are you a robot", 15, &after) >= 0 ||
        fr_has(said, "are you human", 13, &after) >= 0) {
        ksnprintf(out, (size_t)cap, "Honestly? Right now I am a short list of lines, picked by looking for words in yours. Choose a service in Settings and an AI will play me.");
        return;
    }
    for (const struct fr_rule *q = fr_all[f].rules; q->words; q++)
        for (const char *w = q->words; *w;) {
            int n = 0;
            while (w[n] && w[n] != '|')
                n++;
            if (fr_has(said, w, n, &after) >= 0) {
                fr_turn(said + after, what, sizeof what);
                bool needs = false;
                for (const char *p = q->say; *p; p++)
                    needs |= *p == '%';
                if (!needs || (what[0] && strlen(what) > 1)) {
                    fr_pick(q->say, r, what, out, cap);
                    return;
                }
            }
            w += n + (w[n] == '|');
        }
    fr_pick(fr_all[f].other, r, "", out, cap);
}
