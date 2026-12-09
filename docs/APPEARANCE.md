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

Six themes come with Ninefold, with colours of its own: Platinum (the
default), Graphite, Sage, Sand, Lavender and Ocean. A theme applies
everywhere: in the Finder, in native programs and in 68k programs.
Black, white and the colours inside icons and pictures stay as they are.

The **Appearance** control panel (Apple menu) lists the themes with a
sample and turns smooth (anti-aliased) text on or off. Both settings are
kept in `settings.txt` as `appearance.theme` and `appearance.smooth`.

The themes are in `src/toolbox/theme.c`. Adding one is one line of
colours. This is not Apple's Appearance Manager: its calls
(`RegisterAppearanceClient`, theme brushes, `'appr'` from Gestalt) are
not there.

## Other control panels

| Panel | What it does | Settings |
|---|---|---|
| Appearance | theme, smooth text | `appearance.*` |
| Date & Time | the clock, 12 or 24 hours, the menu-bar clock | `clock.*` |
| Desktop Settings | desktop colour, pattern or picture | `desktop.*` |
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
palettes, the Time Manager, the Notification Manager and desk
accessories are still missing. A program that calls one of them stops
with a message naming the call.
