# Nimby: a town to build (0.991)

**Nimby** (`apps/nimby`, creator `NfNi`) is a city builder in the manner of the
early 1990s: slanted pixel art, 64 colours, and a mayor's desk down the side.
The game, its rules, its pictures and its sounds are Ninefold's own.

![Nimby](media/nimby.png)

**Take Over Edwinton** starts in a town that has been going for seven years.
**New Town** offers land (coast, river and more), how hard it is to be, and a name.

## Building

| Tool | Price | What for |
|---|---|---|
| Look | – | click to see what is there and what is wrong; drag to move about |
| Clear | £2 | trees, rubble, buildings |
| Road | £10 | everything must be near one; drag for a line with a corner in it |
| Power line | £5 | power also passes from building to building |
| Homes, Shops, Works | £20, £25, £25 | land for each; people build on it when they want to |
| Park | £40 | makes the land round it worth more |
| Police, Fire station, School | £500, £500, £600 | each looks after the streets round it |
| Coal power, Windmill | £3,000, £450 | coal gives much more, and smoke |
| Stadium | £4,000 | wanted once the town is big |
| Town hall, Statue | gifts | offered at 2,000 and 8,000 people |

The price of what you are about to do follows the pointer; red means it can't
be done. `Command-Z` takes back up to eight things, within a year.

The bars at the top right show what is wanted: **H**omes, **S**hops, **W**orks.
Smoke, crime, long journeys and no power keep people away; schools, parks and
water bring them. Buildings grow when their land is worth it.

## Money

`Command-B` opens the town's money: the rates, and how much of what they need the
roads, police, firemen and schools get. The county takes a larger share as the
town grows, and coal is paid for by what is burnt. One loan of £5,000 at a time.

## Trouble

Fires, whirlwinds and a giant cat come by themselves now and then, or from the
**Trouble** menu. The cat is Edwin, twice the size: he walks in, sits, washes,
wiggles and pounces on buildings, and leaves the way cats do.

## Keys

Arrows move about; Tab goes through the maps (power, traffic, smoke, crime, land
value, police and fire cover, schools); Space pauses; Escape closes a panel or
drops what is being drawn. `Command-1`, `2`, `3` set the speed.

## Files

Towns are saved as `.nim` files (`NIMBY-1`, 30,393 bytes): the map, the money
and twenty years of figures. A damaged file is refused, or mended where it can
be. A sample is in `Towns`, in the card's Documents folder.

## How it is made

- `city.h`: the town. No screen, no Toolbox; a month is sixteen small steps.
- `view.h`: draws the whole 476 x 308 picture in 8 bits; `nimby.c` doubles it.
- `art.py`: the pictures, made when Ninefold is built: buildings are small
  blocks seen from a corner; Edwin comes from `tools/edwin.py`'s drawings.
- `tests/host/test_nimby.c` plays years of towns, clicks anywhere, spoils files
  and checks that the town still adds up; `nimby_look.c` draws 3,000 pictures.

Checked in QEMU. Its speed on a real Pi 400 has not been measured.
