# Paintbox (0.88)

A native painting program, `apps/paintbox`: original code and pictures.

## Tools

Select, hand, pencil, brush, spray can, eraser, smudge, fill, line, pick up
colour, box, round box, oval, freehand shape, text and stamps. Below them:

- six **brushes**: round, square, slanted pen nib, soft, chalk and marker
  (which shows what is under it), in six sizes (`[` and `]`);
- shapes drawn as an **outline, filled, or both**;
- **mirrors**: what you paint is painted on the other side too, in four
  quarters, or in eight as in a kaleidoscope;
- eight **stamps**: drag outwards for the size, round to turn them;
- zoom, to 1200 %, with a grid from 800 %.

Along the bottom: the two colours (click to change them over; Option-click
sets the second), 28 ready colours and a chart of the rest, and 24
**patterns**: solid, 20 patterns in both colours, two fades and a rainbow.
They work with every tool that paints.

Words stay loose until you click elsewhere: type, change the font, size,
style or colour, drag them about. A selection can be dragged (Option leaves
a copy), nudged with the arrow keys, flipped, turned, put through an effect
and copied to other programs; See-Through Selection leaves out the second
colour. Shift keeps lines level or at 45 degrees and shapes square.

Undo goes back up to 60 steps, or as many as fit in 20 MB.

## Files

Paintings are saved as PNG. Open reads any picture Ninefold can (PNG, JPEG,
GIF, BMP); one bigger than the largest paper, 1280 x 1024, is made smaller.
Saving a picture that was not a PNG asks for a new name. Use as Desktop
Picture saves first if it needs to.

## Inside

`core.h` is the painting, without a screen: brushes, fill, effects, undo.
Each stroke is gathered in a mask first, where overlapping parts count
once, and then the ink is laid through it over the picture as it was: so
joints in a stroke don't show and a marker is even. `tests/host/test_paintbox.c`
checks areas, joints, fills and turns, and undoes and redoes some 1,700
random steps on pictures from 1 x 1 to 1280 x 1024 under the address and
undefined-behaviour sanitizers.

New for it in the system: `NFSavePicture` writes PNG files, and a native
program may ask for a heap of up to 56 MB (it was 16).
