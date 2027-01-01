# The Games Room (2.0)

Every game on one big shelf, to be read from across a room and worked with a
controller. Original code and design: `apps/gamesroom`; the system's half is
`src/kernel/trophies.c` (what has been won) and `src/ui/toast.c` (the card that
slides up).

| Controller | Keys | |
|---|---|---|
| Stick or pad | Arrows | along the shelf |
| A (Cross) | Return | play |
| X or Y | T | that game's trophies and five best scores |
| Shoulders | , and . | Everything, For Two, A Quick Go, A Long Evening |
| B (Circle) | Esc | back, and then out |
| Home, or Back and Start held together | | to the Games Room from anywhere, or back to it from a game |

The mouse works too. Only the games that are on the card are there, the last one
played first, and a game opened from here fills the screen from the start.
Leaving it comes back to the shelf.

## Trophies

About a hundred, in twenty-two games. When one is won a card with a gold cup on
it comes up over whatever is on the screen. What had been done before 2.0 counts
where the game kept it. They are in `ninefold/Preferences/Trophies`, as text, and
Safety Net keeps it with the rest; the best scores are in the same file, five a
game.

A game says which it is and then gives its trophies, as often as it likes:

```c
#define THIS_GAME TG_CHESS              /* apps/common/trophies.h: the whole list */
#include "apps/common/app.h"
...
trophy_won(0);                          /* the first time only is anything shown */
trophy_if(moves <= 20, 4);
best_score(points);
```

Underneath are three calls for any native program: `NFTrophy(game, number,
title)`, `NFScore(game, value, lowest_is_best)`, which answers with the place it
took, and `NFFromGamesRoom()`.

The pictures on the shelf are the games' own (`apps/gamesroom/covers`, 576 by
360). The letters are made when the program is built, from the Ninefold outline
fonts.

A controller's Home button, and everything else about real controllers, has been
tried only in the emulator's way: see [CONTROLLERS.md](CONTROLLERS.md).
