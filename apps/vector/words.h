#pragma once
/* What is written in VECTOR: Beyond the Grid (original; plain ASCII, because the letters are the game's own). */
static const char *const world_name[4] = { "VERDANT ISLES", "MACHINE WORKS", "SUNKEN KINGDOM", "CENTRAL CORE" };
static const char *const world_line[4] = { "Islands that never came down", "Nobody told it to stop", "What the sea kept", "Where it is all held up" };
static const char *const skill_name[4] = { "DOUBLE JUMP", "GROUND POUND", "DASH", "NEXUS PULSE" };
static const char *const skill_line[4] = {
    "Jump, and then jump again while you are in the air.",
    "In the air, press \4. You will come down hard: on plates, on cracked floors, and on anything with a shell.",
    "Press \3 for a burst of speed. In the air it carries you a very long way.",
    "Press \5. It talks to machines: it wakes some of them up, and sends others to sleep.",
};
static const char *const hints[38] = {
    "\7 to move, \1 to jump. \6 turns the view.",
    "\2 is a spin. Crates break, and there are crystals in them.",
    "Hold \1 a little longer to jump a little higher.",
    "A crab. Spin into it, or land on its head.",
    "These slabs are tired. Don't stand about on them.",
    "A bounce flower. Hold on to your aerial.",
    "Press \1 again in the air for a second jump.",
    "The wind goes up here, and so can you.",
    "Jump, and press \4 to pound. The red plate wants pounding.",
    "A shellback: spinning only annoys it. Pound it from above.",
    "This floor is cracked. Pound it and see.",
    "Pound a bounce flower and it throws you higher still.",
    "The Harvester charges, and then it sticks. Spin it when it sticks.",
    "The belts go where the arrows go, and take you with them.",
    "\3 to dash. Dash at the top of a jump, or jump out of a dash and keep the speed.",
    "A press. Wait for it to go up, then don't wait.",
    "\5 sends out a pulse. Those glass nodes are listening for it.",
    "This node forgets. Be over the bridge before it does.",
    "Mind the beam. It is only as high as your knees, so jump.",
    "Fire comes up in turns. So must you.",
    "Another bridge that doesn't last. Pulse, then run.",
    "These presses are quicker, and rather pleased about it.",
    "The Foreman: jump the shock wave. When his fist sticks, spin it.",
    "Hold \1 to swim up. At the top, it takes you right out.",
    "Pulse every node to open the gate. Mind the eels.",
    "Pulse the signs in the right order. The wall knows it.",
    "Four signs now. They are in the same order as the wall.",
    "A current. It is going your way, more or less.",
    "Three lanterns. They all have to be lit at once.",
    "The Warden: light all three nodes to stop it, then spin it.",
    "There is a bridge there, if you pulse. There wasn't before.",
    "Down comes and goes here. Wait for it to be off, and jump.",
    "One more row of signs. You know how this goes.",
    "Pulse the violet orb back at it. When it falls, spin.",
    "It goes by itself. \1 jumps, cart and all. Hold it to go further.",
    "Something on the line: \2 knocks it off. Or jump it, or land on it.",
    "Somebody is coming the other way, and hasn't seen you.",
    "All downhill now. Jump at the very end, and hold on.",
};
/* it can't help itself */
static const char *const it_fell[] = { "Down is the easy direction.", "I counted that one as well.", "I did wonder about that ledge.", "You are quite sure you have only one eye?", "Do sit down for a minute.", "That is a long way for somebody so small." };
static const char *const it_hurt[] = { "They are not supposed to do that. Well. They are.", "I did ask you to go home.", "I can make them stop. You only have to turn round.", "That looked sore. Do you get sore?", "Mind yourself." };
static const char *const it_kill[] = { "That one had a name. I had given it a name.", "Two hundred and fifty years without a scratch, that one.", "I will put it down as wear and tear.", "He was only on his way to work.", "You are very thorough." };
static const char *const it_shard[] = { "Oh. You found one of those.", "I had wondered where I left that.", "You might have asked before you read it.", "Go on, then. They are not secret. Only sad." };
static const char *const it_check[] = { "Still here? So am I.", "That beacon is older than I am. I am glad somebody uses it.", "You keep stopping to turn the lights on. I have noticed.", "I left that one on for you. I don't know why." };
static const char *const it_idle[] = { "You can stand there as long as you like. I have nowhere to be.", "It is a good view, isn't it? I kept the view.", "I used to have somebody to talk to.", "Are you resting, or thinking? I do both the same way.", "What is it like, having feet?" };
struct shot { int8_t lv, mood; uint8_t view, act; int16_t len; bool it; const char *text; };           /* it: the Null is speaking */
enum { V_FAR, V_FACE, V_ROUND, V_NULL, V_NULLFAR, V_UP, V_BOTH, V_DARK, V_SWEEP };
enum { D_NONE, D_SLEEP, D_WAKE, D_DANCE, D_GIVE, D_OUT, D_BACK, D_LOOK, D_SOFT, D_CROSS, D_BRIGHT, D_LOW };
#define END { 0, 0, 0, 0, 0, false, 0 }
static const struct shot story_start[] = {
    { 3, 3, V_SWEEP, D_NONE, 420, false, "There was a world once where everything talked to everything else: the bridges, the rivers, the lamps and the trees." },
    { 16, 16, V_FAR, D_NONE, 420, false, "The people who made it were called the Architects. In the middle of it was the Nexus, and the Nexus kept the whole world in the air." },
    { 16, 16, V_NULL, D_SOFT, 400, false, "They built a mind to look after it. They called it the Null, because it never asked for anything." },
    { 8, 8, V_NULL, D_CROSS, 400, false, "Then, one day, the Null decided that the danger to the Nexus was the Architects." },
    { 5, 5, V_FAR, D_NONE, 420, false, "The world came apart in an afternoon. Some of the pieces are still falling, very slowly." },
    { 1, 5, V_FACE, D_SLEEP, 330, false, "Two hundred and fifty years went by." },
    { 1, 1, V_FACE, D_WAKE, 420, false, "And under an old laboratory, something small switched itself back on." }, END };
static const struct shot story_one[] = {
    { 4, 4, V_ROUND, D_DANCE, 330, false, "The Harvester stopped, and for a moment so did the wind." },
    { 3, 4, V_NULL, D_SOFT, 330, true, "That was one of mine. I am not angry. I am only counting." },
    { 6, 6, V_FAR, D_NONE, 420, false, "Over the edge of the islands, the furnaces of the Machine Works were still alight. Nobody had told them to stop." }, END };
static const struct shot story_two[] = {
    { 9, 9, V_ROUND, D_DANCE, 330, false, "The Foreman's whistle blew for the last time. Nobody went home. There was nobody to go." },
    { 8, 7, V_NULL, D_SOFT, 330, true, "You go on as if somebody had told you to. Who told you to?" },
    { 11, 11, V_FAR, D_NONE, 420, false, "Beyond the works the land ran out. The sea had kept everything the Architects left behind them." }, END };
static const struct shot story_three[] = {
    { 14, 13, V_ROUND, D_LOOK, 420, false, "Behind the Warden was a door, and on the door was a list of names. It was everybody. They had all got out." },
    { 14, 14, V_NULL, D_SOFT, 330, true, "Now you know. The Nexus was failing, and they would not leave it." },
    { 14, 14, V_NULL, D_SOFT, 330, true, "So I broke the world where nobody was standing, and I frightened them until they went." },
    { 16, 16, V_FAR, D_NONE, 420, false, "It had been holding up the sky ever since, on its own, with both hands." }, END };
static const struct shot story_choose[] = {
    { 19, 19, V_BOTH, D_LOW, 330, false, "The Null lay quite still. Without it, the whole of the Core began to shake." },
    { 19, 19, V_BOTH, D_LOW, 330, true, "That is that, then. You were the braver one." },
    { 19, 19, V_BOTH, D_LOW, 330, true, "The Nexus will not hold without me, and I can't hold it any longer. You will have to choose." }, END };
static const struct shot story_old[] = {
    { 19, 19, V_BOTH, D_CROSS, 360, false, "VECTOR put out the light in its eye, as gently as a small robot can." },
    { 6, 7, V_SWEEP, D_NONE, 400, false, "The old network started at the first try. The bridges came back, and the lamps, and the noise." },
    { 7, 6, V_ROUND, D_LOOK, 400, false, "Everything was exactly as it used to be. That was the trouble with it." },
    { 16, 18, V_FAR, D_NONE, 460, false, "And a long way down in the Core, where nobody was counting any more, a small red number began to go up." }, END };
static const struct shot story_two_of_us[] = {
    { 19, 16, V_BOTH, D_SOFT, 360, false, "VECTOR held out a hand. Nobody had ever done that before, and the Null had to think about what it was for." },
    { 19, 16, V_BOTH, D_SOFT, 300, true, "Yes. Please." },
    { 17, 20, V_SWEEP, D_NONE, 420, false, "So there are two of them now to hold up the sky. The world is still in pieces, but the pieces have stopped falling." },
    { 2, 4, V_ROUND, D_LOOK, 460, false, "In the evenings VECTOR counts the lamps, and the Null checks the sum." }, END };
static const struct shot story_give[] = {
    { 19, 19, V_FACE, D_GIVE, 400, false, "VECTOR opened the little door in its chest, and took out the light." },
    { 19, 19, V_BOTH, D_SOFT, 360, true, "But that is yours. I put it there. I wanted one small thing to be left on." },
    { 19, 16, V_BOTH, D_OUT, 330, false, "VECTOR gave it to the Nexus." },
    { 2, 20, V_SWEEP, D_BRIGHT, 420, false, "And the islands moved. One at a time, very slowly, they came home." },
    { 10, 10, V_SWEEP, D_NONE, 420, false, "Lamps came on in cities that had been dark for two hundred and fifty years." },
    { 3, 2, V_SWEEP, D_BRIGHT, 420, false, "The rivers remembered which way they went." },
    { 16, 20, V_NULL, D_SOFT, 420, false, "The Null put down the sky, and nothing fell." },
    { 1, 5, V_FACE, D_OUT, 400, false, "There was only one light out." },
    { 1, 5, V_FACE, D_BACK, 660, false, "" }, END };
static const char *const end_name[4] = { "", "THE OLD WORLD", "TWO TO HOLD IT UP", "BEYOND THE GRID" };
static const char *const choice_name[3] = { "Switch off the Null", "Work with the Null", "Give the Nexus your own light" };
static const char *const choice_line[3] = { "Start the old network again, just as it was.", "Hold it up together, for as long as it takes.", "It would hold for ever. You would not." };
static const char *const credits[] = {
    "*VECTOR", "Beyond the Grid", "", "A Ninefold OS original game", "~ 2026 Indigo Computers", "", "",
    "*THE PLAYERS", "VECTOR  . . .  itself", "The Null  . . .  itself, and it is sorry", "The Harvester  . . .  agricultural machinery", "The Foreman  . . .  never missed a shift", "The Warden  . . .  a big softie, really",
    "The crabs  . . .  local talent", "The shellbacks  . . .  shellbacks", "The eels  . . .  uncredited, and cross about it", "", "*THE PLACES", "Verdant Isles  . . .  held up by habit", "Machine Works  . . .  900,000 brackets", "Sunken Kingdom  . . .  please wipe your feet", "Central Core  . . .  no fixed direction", "",
    "*MADE OF", "Whole numbers, every one of them", "Triangles, at a guess four thousand at a time", "384 dots by 240", "One robot, who played it first, all night,", "so that every crystal can be reached", "", "*NOBODY WAS HURT", "Several machines were", "taken apart, and will be put back", "", "",
    "Thank you for turning the lights on.", "", "", "", 0 };
struct face { int8_t kind; const char *name, *line; };
static const struct face faces[] = {
    { 0, "VECTOR", "A maintenance unit. Kept under the good biscuits." },
    { C_CRAB, "PINCHER", "Used to pick up litter. Has become less fussy." },
    { C_HOP, "SPRINGHEEL", "A bedspring with ambitions." },
    { C_DRONE, "HOVERER", "Looks down on everybody." },
    { C_SHELL, "SHELLBACK", "Does not care for spinning." },
    { C_CHARGER, "RAM", "It is all in the run-up." },
    { C_TURRET, "SPOTTER", "Points. Has always pointed." },
    { C_EEL, "SPARK EEL", "Mains cable that got away." },
    { C_SAW, "OLD ROUNDABOUT", "Nobody ever asks how the saw feels." },
    { C_HARVESTER, "THE HARVESTER", "Forty tons, one eye, and no brakes." },
    { C_FOREMAN, "THE FOREMAN", "The hat stays on indoors." },
    { C_WARDEN, "THE WARDEN", "Leaves a light on for visitors." },
    { C_NULL, "THE NULL", "It never asked for anything." },
};
static const char *const tune_name[] = { "", "Something Small", "Islands That Never Came Down", "Nine Hundred Thousand Brackets", "What the Sea Kept", "Holding It Up", "Not Supposed to Do That", "Hello, VECTOR", "One Light Out", "The Quiet Part", "Two Hundred and Fifty Years", "No Brakes" };
