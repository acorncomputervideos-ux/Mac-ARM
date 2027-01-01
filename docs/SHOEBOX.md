# Shoebox: boxes of cards you make yourself

Added in 0.83 (`apps/shoebox`; an original program, language, design and
pictures). A box holds cards. A card holds buttons, words, fields to type in,
pictures, shapes and drawings, and any of them can do something when it is
clicked. It is for stories, quizzes, address books, small games and talking
picture books.

![The Lost Lamp, a small adventure made of six cards](media/ninefold-shoebox.png)

Three boxes are in the card's `Documents/Boxes`: **Welcome to Shoebox**, a tour;
**The Lost Lamp**, a small adventure; and **The Little Quiz**, to change into
your own.

## Making one

**Change It** and **Use It** (top right, or ⌘E) go between making a box and
using it.

- Pick a tool at the top and drag on the card, or just click. A new button or
  piece of words can be typed into straight away; double-click changes the
  words later.
- Drag a thing to move it, or its handles to change its size. Places snap to
  every five dots; the arrow keys move by one, with Shift by ten.
- The panel on the right says how the chosen thing looks, what it is called,
  whether it is hidden, and whether it is on every card. With nothing chosen it
  is about the card.
- **When It Is Clicked** gives a thing something to do without writing
  anything: go to a card, play a sound, say something aloud, show a message,
  hide. It writes the script for you, and **Script…** shows it.
- Seventeen pictures are built in. *A Picture File…* at the end of the picture
  pop-up shows any PNG, JPEG, GIF, WebP, SVG or BMP from the card. The box keeps the
  file's place, not a copy, so the picture has to stay where it is.
- Undo goes back 24 steps, throwing away a card included.

![Making a box](media/ninefold-shoebox-edit.png)

## Scripts

A script says what to do when something happens:

```
on click
  add 1 to score
  put "You have " & score into "Label"
  if score = 5 then
    play "tada"
    go to "The End" with iris
  end
end
```

`on click` (a thing's, or a card's when nothing else was clicked), `on open`
and `on close` (a card), `on tick` (about ten times a second), and `on key`
(`key` is then the letter, or `left`, `up`, `return`, `space`...). Lines of a
thing's script outside any `on` are for a click. `on` followed by a name of
your own makes something `do` can do: looked for in the same script, then the
card's, then the box's.

| | |
| --- | --- |
| Turning over | `go next`, `previous`, `first`, `last`, `back`, `go to "Name"`, `go to card 3`; then `with wipe`, `slide`, `fade`, `iris` or `blinds` |
| Values | `put 5 into score`, `put "!" after name`, `add 1 to score`, `subtract 2 from score`, `set colour of me to red` |
| Things | `show "Duck"`, `hide me`, `move "Duck" to 320, 200` (its middle), `move "Duck" by 10, 0` |
| What they have | `text`, `x`, `y`, `width`, `height`, `colour`, `ink`, `name`, `size` `of "Duck"`; a thing's name alone, after `into` or `to`, is its text |
| Talking | `tell "Hello"` (a message), `say "Hello"` (aloud), `ask "Your name?"` and `choose "Which way?", "Left", "Right"` (then `answer`) |
| Sounds | `play` `"ding"`, `"pop"`, `"boop"`, `"chime"`, `"tada"`, `"buzz"`, `"splash"`, `"quack"`, `"drum"` or `"click"` |
| Going round | `if … then … else … end`, `repeat 5`, `repeat with i = 1 to 10`, `repeat while …`, `repeat until …`, `exit repeat`, `stop`, `wait 0.5`, `wait 10 ticks` |
| Working out | `+ - * / mod`, `&` joins, `&&` joins with a space, `= <> < > <= >=`, `is`, `is not`, `contains`, `and`, `or`, `not` |
| Asking | `random(6)`, `length`, `upper`, `lower`, `round`, `abs`, `root`, `min`, `max`, `exists("Duck")`, `shown("Duck")`, `touching("Duck", "Bread")`, `time`, `date`, `ticks`, `card`, `cards`, `cardname`, `mousex`, `mousey` |
| Parts of text | `word 2 of name`, `item 1 of list` (between commas), `line 3 of`, `character -1 of` (from the end), `words(name)` counts |

Capitals make no difference. `--` begins a note to yourself. Colours are names
(`red`, `sky`, `night`...) or `#ff8000`. Numbers keep four decimal places. A
name nobody has put anything into is its own text, or 0 in a sum. What was put
into names is forgotten when you go to change the box, or open another.

When something is wrong the script stops and says so in words, with its line;
**Show Me** opens the script there. ⌘. stops a script that goes on too long.

## The file

Plain text, so it can be read or written anywhere: the line `Shoebox 1`, then
`every card` and each `card`, with a line for each thing (its kind, place and
size) and lines for its look, name, colours, text and script. In text `\n` is a
new line and `\\` a backslash. `tools/shoeboxes.py` writes the three samples and
shows it all. A name ending in `.box` opens in Shoebox even without its hidden
Mac part. A box holds up to 200 cards and 1,500 things.

## Checked

`test_shoebox` runs some 160 scripts and compares what they do, saves and loads
boxes, edits text, runs every script of the three samples, and then feeds the
language and the loader 20,000 garbled scripts and files, all with the memory
checkers on.

In QEMU, by mouse and keyboard: making, typing into, moving, copying, undoing;
the pop-ups; a script written, saved and stopped by its own mistake; a JPEG
from the card; saving; and The Lost Lamp from start to end. **Not checked
yet:** the sounds by ear (QEMU has none), and a real Pi.
