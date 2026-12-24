# Appearance (milestone 12)

Ninefold's windows, menus and controls are drawn in the platinum style by
its own Window, Menu, Control and Dialog Managers. A **theme** picks the
colours they use:
- the face of menus, frames and buttons
- the light and dark edges of bevels
- scroll bar tracks
- pressed buttons
- the highlight for chosen menu items, selected icons and list rows
- progress bars
- selected text

Ten of the twenty-two themes change colours only: Platinum (the
default), Graphite, Sage, Sand, Lavender, Ocean, Dusk, Mist, Aurora and
Midnight. A theme applies everywhere: in the Finder, in native programs
and in 68k programs. Black, white and the colours inside icons and
pictures stay as they are.

Each theme also has a **desktop picture**, drawn from code by
`tools/wallpapers.py` ([art/wallpapers](../art/wallpapers/README.md); all
redrawn in 0.91), kept on the card in `ninefold/Desktop Pictures`:

| Theme | Picture | Theme | Picture |
|---|---|---|---|
| Platinum | Ninefold | Ocean | Glass Tides |
| Graphite | Blue Horizons | Dusk | Coastal Dusk |
| Sage | Autumn Woodland | Mist | Mountain Mist |
| Sand | Desert Light | Aurora | Aurora Night |
| Lavender | Lavender Flow | Midnight | Midnight Water |

Platinum, the default, has "Ninefold": the Ninefold OS logo over sheets of
satin. "Platinum Arc" and "Flower Power" are there too, for no theme.

The **Appearance** control panel (Apple menu) shows every theme as a
little picture of its own window. Choosing one changes the colours and, while *Theme sets the
desktop picture* is on, puts its picture on the desktop, filling the
screen. Turn it off to keep a picture of your own (Desktop Settings, or
*Use as Desktop Picture* in the picture viewer) when you change theme.
The panel also turns smooth (anti-aliased) text on or off. The settings
are kept in `settings.txt` as `appearance.theme`, `appearance.picture`
(`theme` or `own`) and `appearance.smooth`; the picture itself is in
`desktop.picture`.

![The Dusk theme with Coastal Dusk](media/ninefold-themes-dusk.png)

The themes are in `src/toolbox/theme.c`. Adding one is one line: its
colours and the name of its picture (a `.jpg` in `Desktop Pictures`;
without the file the desktop stays as it is). This is not Apple's Appearance Manager: its calls
(`RegisterAppearanceClient`, theme brushes, `'appr'` from Gestalt) are
not there.

## Looks (0.90)

Four more themes change the shapes too, not only the colours. All are
drawn from scratch by Ninefold's own code; no artwork, font or code of
anyone else's is used.

| Theme | Look | Desktop |
|---|---|---|
| **Seven** | thin black borders, fine lilac-grey stripes in the title bar, white menus and round-cornered plain buttons, as in the early nineties | grey checks |
| **Black & White** | two colours for everything the system draws, with dotted scroll bars; icons and pictures keep their colours | grey checks |
| **Jelly** | glassy pill buttons, round blue window buttons, a bead in the scroll bar, soft edges | Mountain Mist |
| **Slab** | square slabs of grey metal and black title bars, as on a workstation | slate blue dots |

## Dressed themes (1.2)

Eight more have a title bar, buttons, scroll bars and menu bar of their
own, and a desktop picture each. Everything is drawn by
`src/toolbox/theme.c` and `windows.c`, or made by `tools/wallpapers.py`.

| Theme | What it is like | Desktop picture |
|---|---|---|
| **Deco** | black and gold, with fans in the title bar | Deco Sunburst |
| **Neon** | dark, with bright edges and scan lines | Neon Sunset |
| **Walnut** | wood grain and brass | Walnut Boards |
| **Terrace** | black and white stripes, for match days | Saturday Night |
| **Blossom** | pink, with petals and round corners | Cherry Blossom |
| **Edwin** | a black cat: the windows have ears | Edwin's Rooftop |
| **Frost** | pale ice under small stars | First Light |
| **Christmas** | red, green and candy stripes | Christmas Eve |

![The Appearance panel in the Edwin theme](media/ninefold-themes-dressed.png)

Changing theme changes the open windows at once. A desktop pattern is
kept in `settings.txt` as `desktop.pattern` (`dots` or `checks`, with
`desktop.color`). What a program draws for itself inside its windows, such
as the picture buttons of the Web Browser or Jukebox, keeps its own style.

## Other control panels

| Panel | What it does | Settings |
|---|---|---|
| Appearance | theme (and its desktop picture), smooth text | `appearance.*` |
| Date & Time | the clock, 12 or 24 hours, the menu-bar clock | `clock.*` |
| Desktop Settings | desktop colour, pattern or picture (fill, tile or centre) | `desktop.*` |
| Keyboard | the keyboard layout | `keyboard.layout` |
| Network | DHCP or a fixed address ([NETWORK.md](NETWORK.md)) | `net.*` |
| Sound | alert sound, volumes ([SOUND.md](SOUND.md)) | `sound.*` |

## Compatibility (milestone 12)

Milestone 12 also adds 36 traps that ordinary 68k programs call:
- the Toolbox Utilities' fixed-point maths (`FixDiv`, `FracMul`,
  `FracSqrt`, `FracSin`, `FracCos`, `FixATan2` and the conversions),
  done with integers and checked against the host's floating point
- the bit operations
- `LongMul`, `DeltaPoint`, `PinRect` and `PtToAngle`
- `InvalMenuBar`, `GetCWMgrPort`, `TEStyleNew` (unstyled text) and
  `TEPinScroll`
- calls that have nothing to do in Ninefold: `SetFractEnable`,
  `InitPack`, `SystemEdit` and others

See [MAC68K.md](MAC68K.md). Colour QuickDraw's graphics devices and
palettes came in 0.52 (see
[MAC68K.md](MAC68K.md#colour-quickdraw-devices-and-printing-052)). The Time Manager, the Notification Manager and desk
accessories are still missing. A program that calls one of them stops
with a message naming the call.
