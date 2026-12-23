# Dunfermline Manager (0.992, version 2 in 1.0)

**Dunfermline Manager** (`apps/dunfermline`, creator `NfDf`) is a football
manager's game set in the season of 1996-97, drawn as the last games for DOS
were: 256-colour pictures, hard-edged buttons, and matches in pixels. The
program, its pictures, words and sounds are Ninefold's own. It is not connected
with any club, league, player or other game.

![The title](media/dunfermline.png)
![A match](media/dunfermline-match.png)

## Playing

**New game** asks your name and which of 154 clubs you will run; Dunfermline
is chosen already. **Continue** (or Return) goes on to the next day on which
something happens. What you do in between is on the pages at the left:

| Page | What it is for |
|---|---|
| News | the next match, the papers, and offers that want an answer |
| Team | who plays where: click one, then another, and they change places. Shape, style, captain, who takes what |
| Squad, Training | everybody's form; what the week is spent on, and extra work for one |
| Games, Tables, Cups, Statistics | every division and cup, not only yours |
| Market, Staff | find and buy players, send the scout, hire coaches |
| Money, Ground | tickets, the bank; stands, pitch, youth academy, shop |
| Clubs, Manager | look at anybody; what the board thinks of you; other jobs |

The match is played by 22 men, a referee and two linesmen: passes, runs,
tackles, fouls, cards, corners, free kicks with a wall, penalties and
shoot-outs, by day, under lights, in rain or in snow (with an orange ball).
Goals are shown again. Click the pitch, or press `C`, to follow the ball or see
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
Division; friendlies are arranged for you; work permits, agents and internationals
are left out.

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
- `dunfermline.c`: the window, keys, menus and files.
- `data.py` and `art.py` pack the text files and the letters.
- `tests/host/test_dunfermline.c` plays whole seasons doing everything at
  random and looks the world over; `dunfermline_look.c` presses thousands of
  buttons. Both run under the address and undefined-behaviour sanitizers.

Checked in QEMU. Its speed on a real Pi 400 has not been measured.
