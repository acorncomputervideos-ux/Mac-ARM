#pragma once
/* Bedpan Alley: what is said, written and announced (original). ` is a pound sign in the letters of the game. */
#define NAME_OF(p) first_name[(p)->first], last_name[(p)->last]
static void letter_text(const struct letter *l, char *b, int n)
{
    const struct folk *p = l->a < FOLK ? &W.folk[l->a] : &W.folk[0];
    switch (l->kind) {
    case L_NO_ROOM: SPRINT_N(b, n, "Somebody wants the %s, and there isn't one. They are walking about hoping.", room_kind[l->a].name); break;
    case L_NO_STAFF: SPRINT_N(b, n, "The %s is empty. It needs a %s, and nobody is free.", room_kind[W.room[lim(l->n, 0, ROOMS - 1)].kind].name, l->a == DOCTOR ? "doctor" : l->a == NURSE ? "nurse" : l->a == PORTER ? "porter" : "receptionist"); break;
    case L_BUS: SPRINT_N(b, n, "A coach party from Kirkcaldy, %d of them, all with %s. Cure most of them for `1,500. Shall we let them in?", l->n, ill[l->a].name); break;
    case L_BUS_WELL: SPRINT_N(b, n, "The coach party has gone home singing. %d cured, and a cheque for `1,500.", l->n); break;
    case L_BUS_BADLY: SPRINT_N(b, n, "The coach party has gone home, and not singing. Only %d cured.", l->n); break;
    case L_GOOSE: SPRINT_N(b, n, "There is a goose in the corridor. It has not got an appointment. A porter will want to see to it."); break;
    case L_GOOSE_OUT: SPRINT_N(b, n, "The goose has been shown out. It says it will be writing to the newspaper."); break;
    case L_FAMOUS: SPRINT_N(b, n, "%s %s is here! Off the television! Everybody look natural. And cure them.", NAME_OF(p)); break;
    case L_FAMOUS_WELL: SPRINT_N(b, n, "Our famous patient is better, and said so on the nine o'clock news. `500, and a signed photograph."); break;
    case L_FAMOUS_BADLY: SPRINT_N(b, n, "Our famous patient left in a temper, and said so on the nine o'clock news."); break;
    case L_INSPECT: SPRINT_N(b, n, "A man from the Ministry is here with a clipboard. He likes plants and clean floors. He doesn't like geese."); break;
    case L_INSPECTED: SPRINT_N(b, n, l->n >= 75 ? "The inspector gives us %d out of 100. \"Spotless. I ate a biscuit off the floor.\"" : l->n >= 50 ? "The inspector gives us %d out of 100. \"Adequate,\" he said, and sighed." : "The inspector gives us %d out of 100. He left by the window.", l->n); break;
    case L_DARK: SPRINT_N(b, n, "The lights have gone out. Somebody forgot to feed the meter."); break;
    case L_BROKEN: SPRINT_N(b, n, "The %s has gone bang. It is shut until a porter has hit it with something.", room_kind[W.room[lim(l->a, 0, ROOMS - 1)].kind].name); break;
    case L_IDEA: SPRINT_N(b, n, "A shout from the Shed! They have invented %s%s. You can build one now.", room_kind[l->a].name[0] == 'T' && room_kind[l->a].name[1] == 'h' && room_kind[l->a].name[3] == ' ' ? "" : "the ", room_kind[l->a].name); break;
    case L_RAISE: SPRINT_N(b, n, "%s %s would like `%d more a month, please, and is looking at you.", NAME_OF(p), l->n); break;
    case L_QUIT: SPRINT_N(b, n, "%s %s has had enough, and has left to keep bees.", NAME_OF(p)); break;
    case L_TIRED: SPRINT_N(b, n, "The staff are asleep on their feet. A Kettle Room would do them good."); break;
    case L_DEBT: SPRINT_N(b, n, "We are out of money, and the bank has noticed. %d months, and they'll have the beds.", l->n); break;
    case L_WON: SPRINT_N(b, n, "You've done it! All the goals, in %d months. A bigger hospital wants you now.", l->n); break;
    case L_LOST: SPRINT_N(b, n, "The bank has taken everything, including the goose."); break;
    case L_LOOS: SPRINT_N(b, n, "People are crossing their legs. We need loos, and quickly."); break;
    case L_YEAR: SPRINT_N(b, n, "Happy New Year! %d people cured in the last one. There was cake. You have missed it.", l->n); break;
    default: SPRINT_N(b, n, "A letter, but the cat has been sitting on it."); break;
    }
}
static const char *const tannoy[] = {
    "Would the owner of the frog in Reception please stop denying it.", "Doctor Bramble to the Theatre. Doctor Bramble. It is not that sort of theatre.",
    "Visitors are reminded that the grapes are for the patients.", "The lost marbles may be collected from the front desk. Please bring proof.",
    "Would whoever has borrowed the skeleton please bring back the hat.", "There will be a fire drill at three. There will be a fire at four.",
    "Patients with cold feet are asked not to change their minds.", "A black cat is asleep on a bed. He is not ill. Please leave him.",
    "Would the gentleman in bed two stop ringing. We know you are there.", "The tea machine is not broken. That is what it tastes like.",
    "Please do not feed the gull. He has already had somebody's sandwiches, and the somebody.", "If you have pins and needles, kindly stand away from the balloons.",
    "Today's soup is brown.", "Would the porter with the mop please come and look at what the goose has done.",
    "Anyone who can hear this has passed the hearing test.", "Nurse Crumpet, your bath is running. So is the corridor.",
    "The lift is out of order. It always has been. It is a cupboard.", "Reception would like to apologise to the man it called Mrs Haddock.",
    "Please wait quietly. The Big Ear is trying to concentrate.", "Would the patient with the head in the clouds please mind the smoke alarm.",
    "Doctor Fankle to the Shed, please. And bring the fire extinguisher.", "We have run out of paper hats. Do not ask what they were for.",
    "Somebody has left a kettle on. It may be a knee.", "Visiting time is over. Visiting time is now over. Goodbye, Mother.",
    "The bees are out. Nobody is to panic. I am not panicking.", "If you have been waiting more than an hour, well done.",
    "Would the owner of a small brown dog please collect a small brown dog.", "There is a prize for the best hat. There is a cure for the worst.",
    "The goose is not a member of staff, whatever it says on the badge.", "Smoking is not allowed in the hospital. Kettle Knees are the exception.",
};
static const char *const mood_word[] = { "Ready to bite", "Cross", "A bit fed up", "All right", "Quite happy", "Very happy" };
struct page { const char *head, *text; };
static const struct page how[] = {
    { "The idea", "People come in by the front door with something silly the matter with them. Find out what it is, cure it, and they pay you and go home happy.|Every place has goals: so many people cured, so much liked, so much in the bank. Meet them all and a bigger hospital is yours.|Nobody ever dies here. The ones you cannot cure are sent to the big place down the road in a taxi, and tell everybody." },
    { "Building", "Start with a Front Desk, from Things. Then a Have-a-Look Room, a Potion Hatch, and Poke and Prod, from Rooms.|Pick a room, then press and drag on the floor to draw it. Press on a wall to move the door. What it needs is put in by itself.|Chairs outside the doors stop people getting cross. Loos and a Kettle Room are not luxuries." },
    { "People", "Hire a receptionist, a doctor, a nurse and a porter. They find their own work.|Press on anybody to see how they are, to pick them up and put them down somewhere else, or to let them go.|Doctors in the Shed think of new rooms. Porters sweep, water the plants, mend machines and deal with geese." },
    { "Keys and controller", "Mouse: press, and drag empty floor to look around. Right button: turn a thing, or put it back.|Keys: arrows look around, Space stops the clock, 1 2 3 set the speed, R rooms, T things, S staff, B the books, P house rules, X turns a thing, V low walls, F full screen, Esc back.|Controller: left stick points, A presses, B goes back, X stops the clock, Y is Rooms, right stick looks around, the shoulder buttons are Things and Staff, and the left trigger turns a thing." },
};
