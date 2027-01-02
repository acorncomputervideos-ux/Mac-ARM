# Route One

Football for Ninefold, looking and playing as console football did in 1994
(original code, pictures, sounds and music). Needs Ninefold 2.3 (2.3.1 knows its controller buttons and trophies). Every team
is made up of people who do not exist: Dunfermline and twenty-four countries,
with names off a menu, a road sign or a toolbox. There are no real players,
badges or sponsors in it, and how good each team is was decided here.

- **Friendly**: one match, against the computer.
- **Summer Tournament**: sixteen teams, four groups, then quarter-finals,
  semi-finals and a final. It is kept between goes.
- **Two Players**: on one keyboard, or with two controllers, or one of each.
- **Penalty Shoot-Out**: five each, and then until somebody cracks.
- **Options**: four strengths of opponent, matches of two to eight minutes, sun,
  rain or snow (with the orange ball), and offside on or off.
- Every goal is shown again slowly (pass: skip it), and the paper has its say
  afterwards, with a photograph.
- **Left alone** it plays a match by itself.

| | Keyboard | Controller |
|---|---|---|
| Run | Arrows, or W A S D | Stick or pad |
| Pass; without the ball, take the nearest man | Space or , | A |
| Shoot (hold for harder); without the ball, slide | X or . | B |
| Lob or cross | C or / | X |
| Sprint | Z, M or Shift | Shoulder buttons |
| Pause, and change the team's shape | P | Start |
| Back | Escape | Back |
| Full screen | F | Click the right stick |

With two players the second has W A S D, F to pass, G to shoot, H to lob and R
to sprint, or the second controller.

With the ball in the air, shoot is a header, a volley or an overhead kick.
After a shot, pushing the stick bends the ball a little.

## How it is made

`soccer.h` is the whole match, in whole numbers: twenty-two players, a referee,
a ball with weight and spin, and the laws that fit. It knows nothing of pictures.
`view.h` draws it in up to 480 by 270 dots, each shown as a square of four, nine
or sixteen of the screen's; `game.h` is the menus, the tournament, the replay and
the paper; `words.h` what is said; `routeone.c` the window, the music, the crowd
and the keys.

The pictures are made by `people.py` (the players, modelled and rendered small
from sixteen sides), `ground.py` (the stadium) and `art.py` (the lettering and
the title), held to the eight steps of each colour a console of the time had.
`teams.py` is the teams. `music.py` is written for VECTOR's band (docs/VECTOR.md
names the recordings); the crowd, the whistle and the boots are arithmetic.

`tests/host/test_routeone.c` plays matches with nobody at the controls and
checks that nobody walks through a net; `test_routeone_game.c` sees that every
name, joke and headline has room, plays a tournament to its end and lets a cat
at the keyboard. `routeone_look.c` hands out pictures.
