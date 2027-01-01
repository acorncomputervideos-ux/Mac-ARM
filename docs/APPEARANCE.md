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

There are twenty-four. **Porcelain** is the default since 2.0, and turns into
**Nocturne** at sunset: see [Porcelain and Nocturne](#porcelain-and-nocturne-20).
**Platinum** is the classic one.
**Glass** and nine more in other colours (Graphite, Sage, Sand, Lavender,
Ocean, Dusk, Mist, Aurora and Midnight) are smooth: see
[Glass](#glass-13). A theme applies everywhere: in the Finder, in native
programs and in 68k programs. Black, white and the colours inside icons
and pictures stay as they are.

Each theme also has a **desktop picture**, drawn from code by
`tools/wallpapers.py` ([art/wallpapers](../art/wallpapers/README.md); all
redrawn in 0.91), kept on the card in `ninefold/Desktop Pictures`:

| Theme | Picture | Theme | Picture |
|---|---|---|---|
| Platinum | Ninefold | Ocean | Glass Tides |
| Graphite | Silver Current | Dusk | Coastal Dusk |
| Sage | Autumn Woodland | Mist | Mountain Mist |
| Sand | Desert Light | Aurora | Aurora Night |
| Lavender | Lavender Flow | Midnight | Midnight Water |
| Glass | Blue Current | Porcelain | Porcelain |
| Nocturne | Nocturne | | |

Platinum has "Ninefold": the Ninefold OS logo over sheets of
satin. "Platinum Arc", "Blue Horizons" and "Flower Power" are there too,
for no theme.

The **Appearance** control panel (Indigo menu, Settings) shows every theme as a
small picture of its own window over its own desktop. The pictures are
real: `make themeviews` has the Window, Menu and Control Managers draw
each theme (`tests/host/theme_views.c`) and packs the results into
`art/themes/views.jpg`, which is built into the kernel. Choosing one changes the colours and, while *Theme sets the
desktop picture* is on, puts its picture on the desktop, filling the
screen. Turn it off to keep a picture of your own (Desktop Settings, or
*Use as Desktop Picture* in the picture viewer) when you change theme.
The panel also turns smooth (anti-aliased) text on or off. The settings
are kept in `settings.txt` as `appearance.theme`, `appearance.picture`
(`theme` or `own`) and `appearance.smooth`; the picture itself is in
`desktop.picture`.

The themes are in `src/toolbox/theme.c`. Adding one is one line: its
colours and the name of its picture (a `.jpg` in `Desktop Pictures`;
without the file the desktop stays as it is). This is not Apple's Appearance Manager: its calls
(`RegisterAppearanceClient`, theme brushes, `'appr'` from Gestalt) are
not there.

## Glass (1.3)

![Glass, with the Appearance panel](media/ninefold-themes-glass.png)

Glass is in the spirit of the first years of this century: buttons, ticks,
progress bars and scroll bars of coloured gel, windows with round upper
corners lined with fine pale stripes, three round beads at the left of the
title bar, and soft shadows under windows and menus. In Glass itself the
beads are red, amber and green; in its nine other colours they match the
theme. All of it is worked out by Ninefold's own code, pixel by pixel
(`theme_box`, `theme_mark` and `theme_cover` in `src/toolbox/theme.c`): no
artwork, font or code of anyone else's is used.

- **Smooth edges.** How much of a pixel a shape covers is worked out in
  sixteenths and blended with what is behind.
- **Soft shadows** (`src/ui/shadows.c`). The screen is darkened as it is
  sent to the display; nothing of a shadow is ever in the picture programs
  draw into, so none has to know. The front window's is deeper. Seven and
  Black & White keep their hard ones.
- **On the desktop** the names of icons are white on a smoky pill, and the
  Control Strip and drawers have round ends.
- **Menus** let a little of what is behind them through.

A theme called "Jelly" in `settings.txt`, from before 1.3, is Glass now.

## Classic looks (0.90)

| Theme | Look | Desktop |
|---|---|---|
| **Seven** | thin black borders, fine lilac-grey stripes in the title bar, white menus and round-cornered plain buttons, as in the early nineties | grey checks |
| **Black & White** | two colours for everything the system draws, with dotted scroll bars; icons and pictures keep their colours | grey checks |
| **Slab** | square slabs of grey metal and black title bars, as on a workstation | slate blue dots |

## Dressed themes (1.2, tailored again in 1.3)

Eight are Glass with title and menu bars of a material of their own, and a
desktop picture each.

| Theme | What it is like | Desktop picture |
|---|---|---|
| **Deco** | black lacquer with thin gold lines | Deco Sunburst |
| **Neon** | violet to magenta, with a glow | Neon Sunset |
| **Walnut** | wood grain and brass | Walnut Boards |
| **Terrace** | black and white stripes, for match days | Saturday Night |
| **Blossom** | pink, with soft lights | Cherry Blossom |
| **Edwin** | a black cat: the windows have ears | Edwin's Rooftop |
| **Frost** | pale ice | First Light |
| **Christmas** | red ribbon, green and gold | Christmas Eve |

![All the themes](media/ninefold-themes-all.png)

`tests/host/test_theme.c` checks that every theme's words can be read on
what they stand on (a contrast of 4.5 to 1 or more), that its picture is
there, and that the pictures in Appearance are up to date.

Changing theme changes the open windows at once. A desktop pattern is
kept in `settings.txt` as `desktop.pattern` (`dots` or `checks`, with
`desktop.color`). What a program draws for itself inside its windows, such
as the picture buttons of Ninefold Navigator or Jukebox, or the buttons of
Daybook and Gauges, keeps its own style.

## Other control panels

| Panel | What it does | Settings |
|---|---|---|
| Appearance | theme (and its desktop picture), smooth text | `appearance.*` |
| Date & Time | the clock, 12 or 24 hours, the menu-bar clock | `clock.*` |
| Desktop Settings | desktop colour, pattern or picture (fill, tile or centre) | `desktop.*` |
| Keyboard | the keyboard layout | `keyboard.layout` |
| Login | your name, picture and password ([WELCOME.md](WELCOME.md)) | `user.*`, `login*` |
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

## Porcelain and Nocturne (2.0)

One look for the day and one for the night. Windows have round corners and a
soft shadow; the menu bar, menus, panels and the sides of Finder windows are
frosted glass (`src/ui/glass.c`: the desktop behind, blurred and tinted).
Finder windows have the disks and the usual folders down the side.

- "Porcelain by day, Nocturne by night" in Appearance (setting
  `appearance.sun`) changes them by the sun, as the living desktop's sky does
  (`sky_sun`). Choosing another theme turns it off. It is on from the first
  start of 2.0; whatever theme there was before is one click away.
- **Night.** The colours are turned over where they are drawn (`qd_night` in
  `src/toolbox/quickdraw.c`), only in the system's own windows, dialogs, menus
  and frames (`at_night` in `src/ui/desktop.c`). What a program draws in its
  window stays as the program meant it.
- **Icons** are 48 pixels across: `art/icons/pack.bin`, made by `make iconpack`
  from `tools/icons.py` and `art/icons/base`, found by the sum of the 32-pixel
  icon they stand for (`src/ui/bigicon.c`). A program's icon the pack doesn't
  know stands on a plain tile; a document's is made larger.
- **Programs** share their buttons, boxes and ticks (`apps/common/app.h`:
  `app_pill`, `app_field_draw`), so they match in every one; what is chosen is
  indigo (0x8a78ec to 0x5f4bd2). A program that should look its age says
  `app_period = true` first: Engaged Tone does.
- **Open and Save** (`src/toolbox/stdfile.c`) show a small folder, disk,
  program or document by each name in the smooth themes; the older themes keep
  the old black and white ones.
- The Control Strip's pictures for these two come from `tools/stripart.py`.
