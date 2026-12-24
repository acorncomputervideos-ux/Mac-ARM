# Death Keeps Time (0.993, voices 0.994, second edition 2.0, opening titles 2.1, parlour game 2.2, third edition 3.0, relit 4.0)

London, a foggy night in 1926. Sir Hector Marchbanks has been shot in a locked
study, a broken clock says when, and Mr. Anatole Tessel, who used to write
railway timetables, does not believe the clock.

![At home, with the panel](media/tessel.png)
![The club](media/tessel-club.png)
![The board, and the notebook](media/tessel-board.png)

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
| see the board | click it, below the notebook, or press B |
| see all that can be clicked | press Tab |
| get on with the talking | click, or press Space |
| answer | click the answer, or press its number |

The notebook says what is to be done, what has been found out, and who was
where. Mrs. Lawes, at the bar of the Halcyon Club, always knows what to do next.

### The board (2.0)

Everything found out is pinned up as a card. Two cards that belong together can
be joined with red string: click one and then the other, or drag from one to
the other. If they do go together, Tessel says what follows. If not, the string
falls down. There are ten strings to tie in the murder and five in the chase.
**A hint** lights up one card of a pair, and pressed again, the other.

### Naming the murderer (2.0)

Once the laboratory has reported, Inspector Grubb will arrest whomever he is
told to. There are eight ways of being wrong, each with its own front page, and
after each the case goes on. To name the right person and be believed takes four
strings: why, with what, how and when. The credits say how many strings were
tied and how many arrests were made too soon, and there is a little more at the
end for whoever ties them all.

A case saved with the first edition goes on in this one. Some questions already
asked can be asked again.

The **Case** menu has the speed of the talk, the music, the sounds and the voices. A case is
kept whenever a new place is entered, and when the program is left: **Go On**
takes it up again. **Save** makes a document (`.dkt`), as many as you like.

### The opening titles (2.1)

When the game is opened it begins as a film of the time would: in black and
white, with a flicker and some dust, "Indigo Computers present", and the
players one by one, close to, in their own rooms. Then the clock strikes and
the colour comes. They last a little over a minute; a click or a key goes
straight to the game, and **Opening Titles** in the Case menu, at the title,
shows them again. Nobody in them is given away.

Everything seen in them is drawn by the game from its own rooms and people,
at twice their size (`scenes` in `play.h`). The names are in the letters of the
title (`alphabet` in `title.py`).

### Midnight at Marrow Hall (2.2)

**The Parlour Game**, on the title or in the Case menu, is a board game in a
box (original rules, words and pictures). It says nothing about the real
case, and a case that is going on waits as it was. Its own game is kept as
each turn begins; "Go On" in the box takes it up again.

You, Freddie, Inspector Grubb and Mrs. Lawes start in the Drawing Room at
eight. At midnight, 24 rounds later, the guests go home. Ten rooms each hold
one clue, which only the finder sees:

- four **things**, which never lie: each gives one trait of the murderer
  (what is smoked, which hand, how large the feet, what is drunk);
- six **witnesses**, who each speak for three of the twelve suspects. In a
  Proper Game one of the six is lying, and speaks for the murderer: somebody
  for whom two witnesses speak is innocent. In a Gentle Game all of them tell
  the truth, and faces are crossed out for you.

A turn is a throw of two dice and a walk; going into a room ends it. In a
room with a rival you may compare notes. Stopping on one of the six clocks
gives a card (the Dumb Waiter, Brisk Walk, Keyhole, Telephone Call), one to
be played before a throw. The murderer is named in the Drawing Room; who is
wrong misses two turns, and everybody knows that suspect to be innocent.

The others play by the clues they have seen and no more. They miss some
(most in a Gentle Game). Freddie names nobody until she is sure; the other
two take a chance between two names after the sixth round.

### The third edition (3.0)

The murder is as it was, and so are cases saved with any edition before. New,
round about it (`extras.h`, `people.h`; original):

- **The Short Cases**, on the title or in the Case menu: twelve small matters
  (gin, a pie, a parrot's language), a few minutes each. Four people say what
  they were doing; one of them has said what one of the four facts will not
  allow. Click the person, then the fact. Three stars for doing it at once.
- **The Album**, there too. *Cards*: 24 cigarette cards lie about London, one in
  a place, and catch the light now and then. *Cuttings*: twenty things to be
  proud of. *Records*: the ten tunes, on a gramophone. The album is the
  player's own, and is kept from one case to the next.
- **Who is who**: the notebook has a picture and a line for everybody who has
  spoken in this case. (A case begun in an older edition learns them as they speak.)
- **What Has Been Said** (R): the last 128 things said, to be read again.
- **Edwin**, a black cat with a white spot, has business of his own in most
  parts of London. He may be stroked.

### Relit (4.0)

The same pixel art, in better light:

- **People are lit by the room.** Each picture carries a map of its own lamps, 40
  by 18, and everybody in it is coloured by that, dot by dot, with a brighter edge
  towards the lamp. Polished floors and wet streets show them upside down.
- **Rooms**: a finer pattern of dots, light that spreads from what is very bright,
  and floors that reflect the wall. The map of London has a printed edge.
- **The panel** is black lacquer and brass: verbs with pictures, one velvet tray
  for the pockets in place of sixteen empty boxes, and a name plate for what is
  about to be done.
- **Speech** stands on smoked glass, so it can be read over anything.
- Real buttons for close, back and more; new frames for the black cards; portraits
  in the notebook; paper cards on the board.

Saved games from 3.0 go on.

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
| `parlour.h`, `extras.h`, `people.h` | the board game; the short cases, the album and the cat; who is who |
| `tessel.c` | the window, the menus, the files, and the music channel |

`pin` gives a note its card on the board and `link` says which two go together.
`paper` is a front page. The flags of the first edition are listed in `story.py`,
in their order, so that its saved cases still fit.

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

The parlour game (`parlour.h`, its board `hall.py`) has a test of its own:
4,000 deals are looked at (one murderer, solved by the ten clues, no clue
against the truth), 240 games are played by a careful player through the
clicks alone, kept games are damaged in every byte, and anything is pressed
at any time.

The short cases are each answered in all sixteen ways, of which one must be
right; every card is found, every record played, the album damaged in every
byte, and the cat followed about.

`tests/host/test_tessel.c` plays the game to its end by trying every verb on
every thing and person, in an order that differs with each game. It joins
every card to every other, and must have tied every string and come to every
wrong ending. It saves and goes on as it plays, takes up a case of 1.0, damages saved games, presses at random, and looks at every
place and answer. It cannot judge whether a clue is fair or a joke is funny.
Everything that is said goes through the voices, which must be loud enough,
not too loud, and free of clicks. The music has been measured, not listened to, on a machine with no speaker.
