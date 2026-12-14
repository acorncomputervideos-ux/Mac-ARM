# Ninefold brand artwork

Supplied by the project's owner for Ninefold. It is not covered by the
code's licence: ask before using it elsewhere.

| File | What it is |
|---|---|
| `Ninefold_OS_Logo_transparent_1024px.png` | The Ninefold OS lockup: the "9" face, the wordmark and its bar. On the start-up screen. |
| `Ninefold_Icon_transparent_1024px.png` | The icon alone, large |
| `Ninefold_Icon_transparent_16px.png`, `_32px.png` | The icon for the menu bar and the About window |
| `Indigo_Computers_purple_900x240.png` | The Indigo Computers wordmark, at the foot of the start-up screen |
| `Indigo_Computers_Master.svg` | Its vector master. Colours: indigo #662397, deep purple #431870, near-black #18141D. |

The packs these came from also hold white and indigo-background
versions and more sizes. Only the ones Ninefold uses are kept here.

`tools/bootart.py art/brand src/ui` remakes `src/ui/boot_art.h` and
`src/ui/brand_icons.h` from these files (needs Pillow). Building
Ninefold doesn't need it.
