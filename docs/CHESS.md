# Chess (0.87)

A native program, `apps/chess`: original rules, player and artwork, with
nothing taken from another chess program.

## Playing

Click a man and then where it goes, or drag it. Dots show where it can go,
rings what it can take. **Hint** (H) draws an arrow; **Take Back**
(Command-Z) goes back to your last move. The score sheet on the right is
live: click a move to see the board as it was, or use the left and right
arrow keys, and End to go on playing.

**Players**: be White or Black, two people taking turns, or the computer
against itself. **Level** has six strengths. Pawn, Knight and Bishop look
one, two and three moves ahead and misjudge on purpose, less and less;
Rook looks four ahead; Queen thinks for up to a second and a half and King for six. A
click or a key while it thinks makes it play what it has.

**Save As…** writes Portable Game Notation, the plain text that other chess
programs read, and **Open…** reads it (remarks and side lines are skipped;
games from other than the usual start are refused). The game on the board
is kept when you quit and is there next time.

## Inside

- `engine.h`: the rules on a 16 x 8 board, position keys, how games end
  (mate, stalemate, the same position three times, fifty moves, too few
  men), reading and writing moves, and the player: alpha-beta search
  deepening step by step, with a table of 131,072 positions seen, captures
  followed to the end, null moves and late move reductions.
- `book.h`: the first moves of thirty well-known openings.
- `pieces.h`: the men are turned on a lathe, in code: a list of heights and
  widths each, shaded as polished wood. The knight's head is carved from an
  outline. The boards' grain is worked out too; there are no pictures.
- It runs in one process like any program here. While it thinks it lets
  the others run every twentieth of a second.

## Checks

`tests/host/test_chess.c` counts all positions some moves deep from six
positions with published counts, looks for mates, plays every book line and
has levels play each other. `check_chess.py` replays 60 random games (about
15,000 moves) in python-chess, if that is installed, comparing the number
of legal moves, how each is written and how the game ends.

How strong it is against people is not known; it has only played itself.
