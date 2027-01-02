#pragma once
/* Must Be This Tall: what is said, written and announced (original). ` is a pound sign in the letters of the game. */
#define NAME_OF(p) first_name[(p)->first], last_name[(p)->last]
static const char *const star_name[4] = { "Jackie Bawbee, off the variety", "The Singing Plumber", "Dame Nettie Thrapple", "That man who does the weather" };
static const char *const bus_from[4] = { "Cowdenbeath", "Kirkcaldy", "Lochgelly", "Anstruther" };
static const char *const child_name[4] = { "Wee Struan", "A small girl called Morven", "Somebody's twins", "A boy in one shoe" };
static void letter_text(const struct letter *l, char *b, int n)
{
    const char *it = thing_kind[l->a < THINGS_ ? l->a : 0].name;
    switch (l->kind) {
    case L_BUS: SPRINT_N(b, n, "A school bus from %s: %d of them, and one teacher, who is crying. Shall we let them in?", bus_from[l->a & 3], l->n); break;
    case L_GOOSE: SPRINT_N(b, n, l->a ? "The geese are out! Somebody left the gate open. One of the geese, we think." : "A goose has walked in without paying. It is going round the queues, asking questions."); break;
    case L_GOOSE_IN: SPRINT_N(b, n, "The goose has been seen off. It took a sandwich, and a shoe."); break;
    case L_GULLS: SPRINT_N(b, n, "Seagulls! Everybody hold on to your chips."); break;
    case L_CHILD: SPRINT_N(b, n, "%s was found at the gate, eating somebody's ice cream. The somebody has been found as well.", child_name[l->a & 3]); break;
    case L_INSPECT: SPRINT_N(b, n, "The Safety Inspector has come. He has a clipboard, and a hat he was not born in. Is everything mended?"); break;
    case L_INSPECTED: SPRINT_N(b, n, l->a ? "The inspector has found things. He has written them all down, and it comes to `%d." : "The inspector could find nothing at all. He looked quite upset. He had a shot on the donkeys.", l->n); break;
    case L_CUT: SPRINT_N(b, n, "The electric has gone off. The rides have all stopped. The geese, the slide and the haggis still work."); break;
    case L_CUT_OVER: SPRINT_N(b, n, "The electric is back. It was the kettle in the ticket hut."); break;
    case L_FAMOUS: SPRINT_N(b, n, "%s is coming today, and so is everybody else!", star_name[l->a & 3]); break;
    case L_FAMOUS_WELL: SPRINT_N(b, n, "Our famous visitor loved it, and said so on the wireless. Twice."); break;
    case L_FAMOUS_BADLY: SPRINT_N(b, n, "Our famous visitor has gone to the newspaper. They have printed it with a drawing."); break;
    case L_BROKEN: SPRINT_N(b, n, "%s has stopped. A fixer will have to hit it with something.", it); break;
    case L_STUCK: SPRINT_N(b, n, "%s has stopped with %d people on it. They are being very brave, and singing.", it, l->n); break;
    case L_IDEA: SPRINT_N(b, n, "An idea in the bath! We now know how to build this: %s.", it); break;
    case L_DEBT: SPRINT_N(b, n, "We owe more than we have. The bank has sent a man to look at the donkeys. He can come %d more times.", 6 - l->a); break;
    case L_WON: SPRINT_N(b, n, "That is every goal there is! Somebody has let off the fireworks early."); break;
    case L_LOST: SPRINT_N(b, n, "The bank has taken the park away on a lorry."); break;
    case L_MESS: SPRINT_N(b, n, "The paths are %s. We could do with another sweeper, or a bin.", l->n > 40 ? "more chip paper than path" : "a disgrace"); break;
    case L_LOOS: SPRINT_N(b, n, "People are walking with their knees together. More loos, please."); break;
    case L_HUNGRY: SPRINT_N(b, n, "They are hungry and thirsty out there. Somebody tried to eat a balloon."); break;
    case L_SMALL: SPRINT_N(b, n, "%d children were too wee for a ride this month. A stall of Tall Hats would put that right. Nearly.", l->n); break;
    case L_RAIN: SPRINT_N(b, n, l->a > 1 ? "Rain, and the sort that comes sideways. Put the brollies up! Put the price up!" : "It has come on to rain. Well, this is the seaside."); break;
    case L_SICK: SPRINT_N(b, n, "%d people were unwell on the paths this month. A Queasy Tent would be kind.", l->n); break;
    case L_YEAR: SPRINT_N(b, n, "Happy New Year! %d people have come so far, and nearly all of them went home again.", l->n); break;
    default: SPRINT_N(b, n, "A letter, but the cat has been sitting on it."); break;
    }
}
static const char *thought(const struct folk *p, char *b, int n)
{
    const char *it = thing_kind[p->about < THINGS_ ? p->about : 0].name;
    switch (p->thinks) {
    case TH_IN: return "We're in! What's first?";
    case TH_GREAT: SPRINT_N(b, n, "%s was brilliant!", it); return b;
    case TH_DULL: SPRINT_N(b, n, "%s. I nearly nodded off.", it); return b;
    case TH_SCARY: SPRINT_N(b, n, "%s. Never again. Never.", it); return b;
    case TH_SICK: SPRINT_N(b, n, "I don't feel well. It was %s.", it); return b;
    case TH_SMALL: SPRINT_N(b, n, "They said I'm too wee for this: %s. I am NOT.", it); return b;
    case TH_DEAR: if (!p->about) return "How much? To get IN?"; SPRINT_N(b, n, "%s, at that price!", it); return b;
    case TH_QUEUE: SPRINT_N(b, n, "I have been in that queue since I was a boy. %s.", it); return b;
    case TH_SHUT: SPRINT_N(b, n, "%s is shut. Typical.", it); return b;
    case TH_HUNGRY: return "I could eat a donkey.";
    case TH_THIRSTY: return "I'm as dry as a biscuit.";
    case TH_LOO: return "Where are the loos? WHERE ARE THE LOOS?";
    case TH_TIRED: return "My feet have gone.";
    case TH_MESS: return "Look at the state of this path.";
    case TH_PRETTY: return "Somebody has made this bit lovely.";
    case TH_RAIN: return "I'm wet through to my vest.";
    case TH_BORED: return "There's nothing here I want to go on.";
    case TH_BROKE: return "I've nothing left but a button.";
    case TH_HOME: return "That was a grand day. Home.";
    case TH_GULL: return "That gull had my chips!";
    case TH_GOOSE: return "That goose looked at me.";
    case TH_FOOD: SPRINT_N(b, n, "%s! Just what I wanted.", it); return b;
    case TH_HAT: return "Look how tall I am now!";
    case TH_LOST: return "I have seen that gnome before.";
    case TH_DARK: return "It's awful dark along here.";
    case TH_STUCK: SPRINT_N(b, n, "They left me up there! On this: %s!", it); return b;
    case TH_MASCOT: return "The big goose hugged me!";
    default: return "Hm.";
    }
}
static const char *const tannoy[] = {
    "Would the owner of a small brown dog please come to the Bouncy Haggis. It has been sick on the dog.", "Please do not feed the man in the goose suit. He has had his lunch.",
    "The Third Floor, Lingerie, is going up. And down. And up.", "Would whoever let the geese out please own up. The geese have already told us.",
    "One is reminded that hats must be held on to, and that we have a great many hats.", "A set of teeth has been handed in from Forty Degrees. They are very clean.",
    "The tide will be in at four o'clock. It will not be charged.", "There is a wee boy here called Struan. He says he is not lost, and that you are.",
    "Will the gentleman on the Washing Line please stop pegging.", "The gnome by the gate has moved again. Nobody is to worry.",
    "Your granny would like to know if you are warm enough.", "Ice cream is now two for the price of two.",
    "Would the party from Cowdenbeath please give back the trolley.", "A black cat is asleep on the path. Please walk round him. He won't.",
    "Anybody who has lost a shoe on the Auntie Jean may choose one from the box.", "Today's wind comes from Norway. Please send it back.",
    "The queue for the loos now has its own queue.", "Please keep your arms inside the bath.",
    "Would the person who is exactly as tall as the stick please go to the stick. We want to check the stick.", "The weather man says sunny spells. We have spelled it for him.",
    "Chips may be taken on the slide. They will be taken by the gulls.", "The Wonky Trolleys are wonky on purpose. The dodgy steps are not.",
    "Last one on the donkeys gets the sulking one.", "The park shuts at never. Please go home when you feel you ought to.",
    "Would somebody please tell the seagull on the hook that it is not his bag.", "There is a prize for the best knees. It is not being given this year.",
};
static const char *const mood_word[] = { "Raging", "Cross", "A bit fed up", "All right", "Quite happy", "Over the moon" };
struct page { const char *head, *text; };
static const struct page how[] = {
    { "The idea", "People pay to get in, and pay again to be thrown about. Give them rides, chips, loos and somewhere to sit, and they stay longer and say nice things.|Every park has goals: so many people through the gate, so much liked, so much in the bank, and later on a roller coaster that is good enough. Meet them all, and a bigger park is yours." },
    { "Building", "A ride needs a queue. Put the ride down, then lay orange queue path from its door, and join it to the grey path. Under Paths.|Press and drag to lay a path. X or the right button turns a ride before you put it down. Press a ride to set its price, shut it or sell it.|Everything has a height stick. The wee ones can't go on the wild ones. Unless, of course, somebody sells them a tall hat." },
    { "Roller coasters", "Have one off the shelf, or build your own, a piece at a time. Start with a hill: the chain pulls them up, and after that they are on their own. What goes up too slowly does not go round a loop.|Press \"Finish it for me\" when you have had enough, and it finds its own way home.|Good ones are fast, with drops and a loop. Too many bends, and you will want the Queasy Tent." },
    { "People", "Fixers mend, sweepers sweep, and the goose cheers up a queue. Yes, there is somebody in there.|Press on anybody to read their mind. Staff can be picked up and put down somewhere else.|It rains. It gets dark. Brollies and lamps are both good business. Money spent on ideas brings new things to build." },
    { "Keys and controller", "Mouse: press, and drag empty ground to look around. Right button: turn a thing, or put it back.|Keys: arrows look around, Space stops the clock, 1 2 3 set the speed, R rides, T stalls, P paths, S staff, B the books, X turns a thing, F full screen, Esc back.|Controller: left stick points, A presses, B goes back, X stops the clock, Y is Rides, right stick looks around, the shoulder buttons are Stalls and Paths, and the left trigger turns a thing." },
};
