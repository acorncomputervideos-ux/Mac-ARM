# Dunfermline Manager (version 5)

**Dunfermline Manager** (`apps/dunfermline`, creator `NfDf`) is a football
manager's game set in the season of 1996-97, drawn as the last games for DOS
were: 256-colour pictures, hard-edged buttons, and matches in pixels. The
program, its pictures, words and sounds are Ninefold's own. It is not connected
with any club, league, player or other game.

![The title](media/dunfermline.png)
![The team](media/dunfermline-team.png)
![A match](media/dunfermline-match.png)

## Playing

**New game** asks your name and which of 154 clubs you will run; Dunfermline
is chosen already. **Continue** (or Return) goes on to the next day on which
something happens. What you do in between is on the pages, in four lots along the foot
(**You**, **The team**, **The season**, **The club**), each with its own row at the top:

| Page | What it is for |
|---|---|
| Today | all of it at a glance: the next match, and eight panes to go anywhere from |
| News | the papers, and offers that want an answer |
| Team | who plays where: click one, then another, and they change places. Orders for one man. Shape, style, captain, who takes what |
| Squad, Training | everybody's form; what the week is spent on, and extra work for one |
| Games, Tables, Cups, Statistics | every division and cup, not only yours |
| Market, Staff | find and buy players, send the scout, hire coaches |
| Money, Ground | tickets, the bank; stands, pitch, youth academy, shop |
| Clubs, Manager | look at anybody; what the board thinks of you; other jobs |
| Office | your assistant's advice, friendlies, a holiday; the next opponents; records; medals; the challenge that is on |

The match is played by 22 men, a referee and two linesmen: passes, runs,
tackles, fouls, cards, corners, free kicks with a wall, penalties and
shoot-outs, by day, under lights, in rain or in snow (with an orange ball).
The goals have nets that stop a man as well as a ball: players go round them, and a ball that runs wide is a goal
kick or a corner. Goals are shown again. Click the pitch, or press `C`, to follow the ball or see
the whole pitch. At half-time you say something to the team, and it matters:
choose with `1` to `4`. Statistics shows who was on top minute by minute, and
the man of the match is named at the end. **Follow the Ball** and **Goal
Replays** in the menus are remembered.

In a match, Space or Return kicks off, pauses, and skips a replay, `1` to `5` choose the pitch,
the commentary, the players, the numbers and the latest scores, `+` and `-` the
speed, `T` opens the dugout for tactics and three substitutions, and **Finish**
plays the rest at once. Elsewhere the arrow keys turn pages and scroll, and
Escape goes back.

Players grow, tire, sulk, get hurt and booked, retire; boys come through; other
clubs buy, sell and change their managers. A board that loses patience will
dismiss you, and another club may ask for you. The records keep the last 40 seasons.

## New in version 5

- **Every page is drawn again**, after the management games of the late 1990s:
  a name right across the top in the club's own colours, grey buttons that say
  what is behind them, numbers in blue boxes, and a darkened picture behind it
  all. The six pictures (a tunnel, a net, boots on a bench, a trophy, wet
  terraces, a desk at night) are our own, made by `art/football/scenes.py`.
- **The footballers** are ours too: `art/football/men.py` poses a jointed figure
  and turns it into dots, 86 pictures of him from eight sides in two sizes,
  kept in `men.bin`. No dot has a colour, only what it is (shirt, sleeve, sock,
  skin) and how well lit, so every club's kit fits every man. They walk, jog and
  run, turn a step at a time, draw a foot back before a kick, jump for headers,
  slide, fall and get up, and keepers dive along the line.
- **Today**, a front page with everything on it.
- **24 abilities** for each player, out of 20: on the ball, winning it back,
  body and mind; a goalkeeper has his own. They are worked out from the eight
  ratings, his build and his character, so they are **estimates** too, and a
  few of them count in the match: nerve at a penalty, a captain's leadership.
- **Season by season**: what each player did, for whom, for six years back,
  from the day your game begins.
- **What the coaches see**: his best, his worst, and what he would be good for.
- **Orders** for one man: keep his place, get forward, stay back or roam. They
  are shown as broken arrows on the pitch, and they tire him differently.
- **Compare** any player with one of yours, ability by ability.
- **The best eleven** of each division, in Statistics.
- **On top**: a bar under the match shows who has had the better of it lately.
- **Tables** have broken lines where going up, Europe and going down begin.
- Fixed: the ball no longer flies to the touchline when the player who has it
  is taken off.

Games saved with versions 2 to 4 open. Older versions cannot open those of
version 5.

## New in version 4

The same look, drawn much better:

- **The match**: the view is taller, with a stand of two tiers behind it whose
  seats are in the club's colours, flags on the balcony, smooth circles, grass
  mown both ways, light from the lamps, shadows by day and by night, shaded
  players, and stripes that can be seen to be stripes. The score, minute and
  scorers are in one flat board.
- **The menu at the left** is in four groups with a picture for each page, and
  says how many stories are unread. The bar above has the club's colours, the
  bank and the date in their own places.
- **The papers** are a paper: *The Evening Whistle*, with a photograph.
- **The team page** has a marked pitch, numbered shirts, fitness under each name,
  and a red flag on anybody who is out of his place.
- **The ground** is drawn in perspective, with the stands you have built.
- **Lists** have coloured tags for positions, tiles for skills, and a little shirt
  for each club. The pictures behind the pages no longer fight with the words.

`style.h` has the shirts, tiles, tags, ground and newspaper.

## New in version 3

- **The papers ask questions.** A reporter wants a word after a game, before a
  derby, or because of the pies. Each question has three answers, and the squad,
  the supporters, the board or a rival will have read them.
- **A word with a player**, on his page: praise him, ask for more, promise him a
  place (he will count the games) or fine him. What he makes of it depends on his
  form, age and temper.
- **The next opponents**: man for man, their shape, the one to watch, the weather,
  and a plan from your assistant that one button puts into effect.
- **Weather** that matters: rain, downpours, wind, snow, fog and heat, seen on the
  pitch and heard in the commentary. A passing side dislikes mud.
- **Derbies**, some ninety pairs of them: louder, fuller and rougher.
- **Challenges** when a game begins: twelve points behind, the bank at the door,
  no cheque book, a cup for Cowdenbeath, all the way up, the impossible double,
  nights in Europe.
- **Medals** (24) and the club's **records**: biggest win, largest crowd, longest
  runs, and who has played and scored most for you.
- **Lend your boys out** (mark one "For loan"), **arrange friendlies**, and see
  players **called up** by their countries, sometimes to come home hurt.
- **A holiday**: the assistant picks the team and plays the games.
- Letters from supporters, and much more commentary.

Games saved with version 2 open; their records and medals start empty. Version 2
cannot open those of version 3.

## What is in it

- England: the Premier League, Divisions One to Three and the Conference, with
  play-offs; FA Cup, League Cup, Charity Shield.
- Scotland: the Premier, First, Second and Third Divisions of ten; Scottish Cup,
  League Cup, Challenge Cup.
- Europe: 48 clubs from abroad; Champions League, UEFA Cup, Cup Winners' Cup.

## What is real, and what is not

- **Clubs, grounds, nicknames, colours and managers** of August 1996 are facts
  collected in `art/football/clubs.txt`. How many a ground holds is rounded, and
  shirts are simplified to a few patterns. Where Wikipedia's page of a club's 1996-97
  season gives them, shorts, socks and the away strip are the ones it shows; other
  socks match the shirt, and other away strips are picked so that they don't clash. There are no crests or sponsors'
  names, and the boards round the pitch are made up.
- **Players** (`art/football/players.txt`, nearly 4,000) come from
  [Wikidata](https://www.wikidata.org/) (CC0): names, birthdays, countries, and
  who was at which club that season. Where Wikidata knows few players of a
  club, made-up ones fill the squad, so small clubs have more of them. Some real
  players are missing, and some moved during the season.
- **Ratings, values and wages are estimates**, not anybody's statistics.
  `tools/squads.py` works them out from the clubs a player had, his age, games,
  goals and caps, then moves each squad until it is about as strong as its place
  in the real final table. Places were checked against
  [engsoccerdata](https://github.com/jalapic/engsoccerdata) by James Curley and
  Wikipedia.
- **Everything after the first day is invented**: results, transfers, injuries,
  and what the papers say. Coaches, scouts and later managers are made up.

Simplified: one human manager; nobody goes down from the Conference or the Third
Division; work permits and agents
are left out; national teams play in midweek, off stage.

## Files

Games are saved as `.dfm` files (type `NfDS`): the whole world as it is in
memory, with a sum over it. A file that is damaged or not a game is refused. You
can't save in the middle of a match; if you quit then and choose Save, the match
is played to its end first.

## Inside

- `game.h` (clubs, players, tables), `cups.h`, `match.h` (a match, minute by
  minute), `life.h` (weeks, money, transfers, summers), `talk.h` (words): whole
  numbers only, and nothing of the Toolbox.
- `paint.h`, `scene.h`, `pitch.h`, `view.h`: the 952 x 616 picture and what
  its buttons do. The match engine decides what happened; `pitch.h` then makes
  up a move that ends that way.
- `deep.h`: the 24 abilities, the years gone by and the orders; the third part of
  a saved game.
- `dunfermline.c`: the window, keys, menus and files.
- `data.py` and `art.py` pack the text files and the letters.
- `tests/host/test_dunfermline.c` plays whole seasons doing everything at
  random and looks the world over; `dunfermline_look.c` presses thousands of
  buttons. Both run under the address and undefined-behaviour sanitizers.

Checked in QEMU. Its speed on a real Pi 400 has not been measured.
