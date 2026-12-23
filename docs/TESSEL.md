# Death Keeps Time (0.993, voices 0.994)

London, a foggy night in 1926. Sir Hector Marchbanks has been shot in a locked
study, a broken clock says when, and Mr. Anatole Tessel, who used to write
railway timetables, does not believe the clock.

![The title](media/tessel.png)
![The club](media/tessel-club.png)

A point-and-click adventure in six parts, with 29 places and about thirty
people. The story, the people, the pictures, the sounds and the music are
original, made for Ninefold. The manner is that of the detective stories of the
1920s and the adventure games of about 1990, and none of either is used in it.
There is no way to lose and no way to be stuck.

## Playing

| To | Do |
|---|---|
| go somewhere | click there; click twice to be there at once |
| do the likeliest thing | click what the pointer is over |
| do another | click a word below, or press its letter (**L**ook, **T**alk, take = **G**, **O**pen, **U**se, **S**how), then the thing |
| only look | hold Option or Control and click |
| use one thing with another | click it in the pocket, then the other |
| show a thing to somebody | click it in the pocket, then them |
| read the notebook | click it, or press N |
| see all that can be clicked | press Tab |
| get on with the talking | click, or press Space |
| answer | click the answer, or press its number |

The notebook says what is to be done, what has been found out, and who was
where. Mrs. Lawes, at the bar of the Halcyon Club, always knows what to do next.

The **Case** menu has the speed of the talk, the music, the sounds and the voices. A case is
kept whenever a new place is entered, and when the program is left: **Go On**
takes it up again. **Save** makes a document (`.dkt`), as many as you like.

## How it is made

| File | |
|---|---|
| `story.txt`, `story5.txt` | everything that is said and done, in a small language |
| `story.py` | turns that into bytes, and refuses mistakes |
| `brush.py`, `things.py`, `rooms.py`, `rooms5.py` | the places, painted by program, 320 by 144 dots |
| `cast.py`, `props.py`, `title.py` | the people, the things and the title |
| `art.py` | packs the pictures: a palette for each, and for each dot how near it is |
| `music.py` | ten tunes and the band that plays them |
| `play.h` | the game, with nothing of the Toolbox in it |
| `tessel.c` | the window, the menus, the files, and the music channel |

Conditions are written as they are thought: `if out & !visited`. A line may have
others (`|`) that take turns. `on use hairpin with trap:` is what happens then.

The music is 8-bit at 11,025 samples a second. What rings on past the last bar
of a tune is added under its first, so it goes round without a seam. It plays at
about a quarter of full volume, comes down while somebody speaks, and stops at
the moments that want quiet.

The voices (0.994, `voice.h`) are bleeps, as in the games of the time: one for
every syllable or so. Each person has a note, a tone (round, a flute, a reed or
a buzz), a pace and a range of their own, and the letters choose the notes from
a five-note scale, so the same line is always the same little tune. They are
made as they are wanted, and stop when the line does.

## Tests

`tests/host/test_tessel.c` plays the game to its end by trying every verb on
every thing and person, in an order that differs with each game. It saves and
goes on as it plays, damages saved games, presses at random, and looks at every
place and answer. It cannot judge whether a clue is fair or a joke is funny.
Everything that is said goes through the voices, which must be loud enough,
not too loud, and free of clicks. The music has been measured, not listened to, on a machine with no speaker.
