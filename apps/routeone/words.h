#pragma once
/* What is said about it, at the foot of the picture and in the paper
 * (original). $ is the player, @ their team, # the other team. */
struct said { uint8_t what; const char *line; };
static const struct said lines_[] = {
    { SAY_GOAL, "$! Somebody tell his mum!" }, { SAY_GOAL, "$ scores! Get in there!" }, { SAY_GOAL, "Goal! $ will be unbearable about this." }, { SAY_GOAL, "$! That's going in the scrapbook." }, { SAY_GOAL, "$ finds the net. It was behind the goal the whole time." }, { SAY_GOAL, "Oh, $! Pies all round!" },
    { SAY_OWN, "Right goal, wrong $." }, { SAY_OWN, "$ will be walking home." }, { SAY_OWN, "Lovely finish from $. Dreadful choice of goal." },
    { SAY_CORNER, "Corner to @." }, { SAY_CORNER, "Corner. Everybody up, including the goalkeeper's nan." }, { SAY_CORNER, "@ have a corner. They practised this in a car park." },
    { SAY_FOUL, "Foul on $. You could hear that in Cowdenbeath." }, { SAY_FOUL, "$ goes down like a deckchair." }, { SAY_FOUL, "Free kick to @. He got the ball, referee, eventually." },
    { SAY_YELLOW, "Yellow card for $." }, { SAY_YELLOW, "$ is in the book. Not a long book." }, { SAY_RED, "Red card! $ gets first go of the shower." }, { SAY_RED, "$ is off! He'd only just got warm." },
    { SAY_PEN, "Penalty to @! No arguing. Plenty of arguing." }, { SAY_OFFSIDE, "$ is offside. Nobody can explain it to him." }, { SAY_OFFSIDE, "Offside. $ has been there since Tuesday." },
    { SAY_SAVE, "What a save from $!" }, { SAY_SAVE, "$ keeps it out with something. An elbow, maybe." }, { SAY_SAVE, "$ gets down to it. He may need help getting up." }, { SAY_SAVE, "Saved by $! He's as surprised as anybody." },
    { SAY_POST, "Off the woodwork! The woodwork is fine." }, { SAY_POST, "It's hit the post! The crowd go ooh." },
    { SAY_WIDE, "$ puts it wide. Somebody's greenhouse, that was." }, { SAY_WIDE, "Wide from $. That one's in the Forth." }, { SAY_WIDE, "$ misses. A dog has it now." }, { SAY_WIDE, "Over by $. Three points, in the other game." },
    { SAY_HALF, "Half time. Oranges." }, { SAY_KICKOFF, "And they're off again." }, { SAY_EXTRA, "Extra time! Ring home." }, { SAY_SHOOTOUT, "Penalties! Don't look." }, { SAY_IN, "$ puts it away!" }, { SAY_IN, "$ makes that look easy. It isn't." }, { SAY_MISSED, "$ has missed! Nobody will mention it. Everybody will." }, { SAY_MISSED, "Oh, $. Oh dear." },
    { SAY_CHIP, "$ chips it down the middle! The cheek of it!" }, { SAY_CHIPPED, "$ tried to be clever. He is not clever." }, { SAY_LEGS, "$'s legs have gone. Like a newborn giraffe." },
    { SAY_CAT, "There is a cat on the pitch. He has not paid." },
    { SAY_TACKLE, "Good tackle from $." }, { SAY_TACKLE, "$ wins it, and most of a sock." },
};
/* what the man with the microphone says (voice/; voices.gen.h has how long each
 * one lasts), and what is written underneath while he does. A louder matter may
 * interrupt a quieter one. */
enum { ANY, DUN };
static const struct clip { uint8_t v, what, rank, whose; const char *line; } clips_[] = {
    { V_KICK0, SAY_KICKOFF, 3, ANY, "And we're under way." },
    { V_CHANCE0, SAY_CHANCE, 2, ANY, "Here's a chance!" }, { V_CHANCE1, SAY_CHANCE, 2, ANY, "$ must score!" },
    { V_GOAL0, SAY_GOAL, 9, ANY, "$! Oh, what a goal!" }, { V_GOAL1, SAY_GOAL, 9, ANY, "It's in! $ has buried it!" }, { V_GOAL2, SAY_GOAL, 9, ANY, "$! Somebody tell his mum!" }, { V_GOAL3, SAY_GOAL, 9, ANY, "Oh, $, that is a beauty! Pies all round!" }, { V_GOAL4, SAY_GOAL, 9, ANY, "$ scores! He doesn't believe it either." },
    { V_DUN0, SAY_GOAL, 9, DUN, "$! Dunfermline have scored!" }, { V_DUN1, SAY_GOAL, 9, DUN, "$, for Dunfermline! Put the kettle on, Mother!" },
    { V_AGAIN0, SAY_AGAIN, 2, ANY, 0 },
    { V_OWN0, SAY_OWN, 9, ANY, "Oh no, $. That's his own goal." }, { V_OWN1, SAY_OWN, 9, ANY, "Lovely finish from $. Wrong end." },
    { V_SAVE0, SAY_SAVE, 5, ANY, "What a save from $!" }, { V_SAVE1, SAY_SAVE, 5, ANY, "Brilliant goalkeeping from $!" }, { V_SAVE2, SAY_SAVE, 5, ANY, "$ keeps it out. I don't think he knows how." },
    { V_POST0, SAY_POST, 6, ANY, "Off the post! The post is fine." }, { V_POST1, SAY_POST, 6, ANY, "It's hit the woodwork!" },
    { V_WIDE0, SAY_WIDE, 5, ANY, "$ puts it wide. Somebody's greenhouse, that was." }, { V_WIDE1, SAY_OVER, 5, ANY, "$ puts it over the bar, and over the road." }, { V_WIDE2, SAY_WIDE, 5, ANY, "Oh, $ should have scored." }, { V_WIDE2, SAY_OVER, 5, ANY, "Oh, $ should have scored." },
    { V_FOUL0, SAY_FOUL, 4, ANY, "Foul on $. That is definitely a foul." }, { V_FOUL1, SAY_FOUL, 4, ANY, "$ has gone down like a deckchair." },
    { V_CARD0, SAY_YELLOW, 6, ANY, "$ is in the book. It is not a long book." }, { V_RED0, SAY_RED, 8, ANY, "$ is off! It's a red card!" }, { V_PEN0, SAY_PEN, 8, ANY, "Penalty to @! No arguing. Plenty of arguing." },
    { V_OFF0, SAY_OFFSIDE, 4, ANY, "$ is offside. Nobody can explain it to him." }, { V_OFF1, SAY_OFFSIDE, 4, ANY, "The flag's up. $ is offside." },
    { V_CORNER0, SAY_CORNER, 3, ANY, "Corner to @. Everybody up." }, { V_CORNER1, SAY_CORNER, 3, ANY, "@ have a corner. They practised this one in a car park." },
    { V_TACKLE0, SAY_TACKLE, 1, ANY, "Good tackle from $." }, { V_TACKLE1, SAY_TACKLE, 1, ANY, "$ wins it, and most of a sock." },
    { V_CAT0, SAY_CAT, 7, ANY, "There is a cat on the pitch. He has not paid." },
    { V_HALF0, SAY_HALF, 8, ANY, "Half time. Oranges." }, { V_EXTRA0, SAY_EXTRA, 8, ANY, "Extra time. You'd better ring home." }, { V_SHOOT0, SAY_SHOOTOUT, 8, ANY, "It's penalties. Don't look." }, { V_FULL0, SAY_FULL, 8, ANY, 0 },
    { V_IN0, SAY_IN, 7, ANY, "No mistake from $." }, { V_IN1, SAY_IN, 7, ANY, "$ scores. Cool as a cucumber sandwich." }, { V_MISS0, SAY_MISSED, 7, ANY, "Oh, $ has missed it! Oh dear, oh dear." }, { V_MISS1, SAY_STOPPED, 7, ANY, "Saved! $ has saved it!" },
    { V_CHIP0, SAY_CHIP, 9, ANY, "Oh, the cheek of it! $ chips it down the middle!" }, { V_CHIP1, SAY_CHIPPED, 9, ANY, "$ tried to be clever. He is not clever." }, { V_LEGS0, SAY_LEGS, 6, ANY, "Look at $'s legs. Like a newborn giraffe." },
    { V_CUP0, SAY_CUP, 9, ANY, 0 },
};
enum { PAPERS = 4 };
static const char *const paper_name[PAPERS] = { "THE FIFE CLARION", "THE EVENING PIE", "THE DAILY THROW-IN", "THE SUNDAY DUGOUT" };
/* by how it went: won by plenty, won, drew, lost, lost by plenty, won on penalties, lost on penalties */
static const char *const headline[7][3] = {
    { "RAMPANT!", "PIES ALL ROUND", "HAMMERED!" }, { "GET IN!", "JOB DONE", "THAT'LL DO" }, { "HONOURS EVEN", "BOTH SULKING", "IT'S A DRAW" }, { "ROBBED!", "OH WELL", "GUTTED" },
    { "OH DEAR", "CRINGE!", "SACK THE LOT" }, { "NERVES OF STEEL", "SPOT ON!", "SHOOT-OUT JOY" }, { "SPOT OF BOTHER", "NOT AGAIN", "AGONY" },
};
static const char *const report[7][3] = {
    { "@ ran riot yesterday in front of a crowd that had mostly come for the pies. # were last seen asking for directions.", "There were seats left at the end, mostly in the # half of midfield. @ could have brought a picnic.", "# have asked for their ball back. @ say they can have it when they are finished with it." },
    { "@ did just enough, and then stood near the corner flag looking at it. # say they will be back. So will the rain.", "A tidy win for @. # had chances, and have kept them.", "It was not pretty, but neither is the manager. @ go home happy, by bus." },
    { "Neither side deserved to win and neither side did. The referee enjoyed it.", "@ and # shook hands at the end and agreed it was a lovely day for it.", "A point each, and a great deal of walking back to the halfway line." },
    { "@ had the better of it, if you ask @. # had more goals, if you ask anybody.", "The @ manager blamed the grass, the ball, the sun and a magpie.", "It finished badly for @. It had not started all that well." },
    { "@ would like it known that the score was correct at the time of going to press and nothing can be done.", "# scored when they liked. @ liked none of it.", "The @ goalkeeper has touched the ball more than anybody. Mostly picking it out of the net." },
    { "It came down to eleven yards and a deep breath. @ had the breath. Somebody faint has been given tea.", "@ went through on penalties, which they will now say was the plan.", "Nobody in the ground could watch, which is a shame, as @ were excellent at it." },
    { "@ are out on penalties. There will be a national conversation about it, and then a song.", "Eleven yards. One goalkeeper. @ will be thinking about it for years.", "@ lost the shoot-out. Practice has been suggested. It always is." },
};
static const char *const small_ads[] = { "LOST: football, in the Forth. Answers to Size 5.", "FOR SALE: goalie gloves. Hardly touched a thing.", "WANTED: left back. Any left back.", "PIES. Just pies. Kiosk 4.", "FOUND: black cat, white spot, asleep in the net." };
