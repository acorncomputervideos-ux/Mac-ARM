# Third-party material

| Path | Origin | Licence |
|---|---|---|
| `fonts/7x13B.pcf` | X.Org misc-fixed fonts (`xfonts-base`), 7x13 bold | "Public domain font. Share and enjoy." (font COPYRIGHT property) |
| `fonts/ninefold-mono-10.bdf` | X.Org misc-fixed 7x13 (`xfonts-base`), converted by `tools/makebdf.py pcf` | Public domain (as above) |
| `fonts/ninefold-mono-10b.bdf` | `fonts/7x13B.pcf`, converted by `tools/makebdf.py pcf` | Public domain (as above) |
| `fonts/ninefold-system-12.bdf`, `fonts/ninefold-sans-{9,10,12}.bdf` | Rendered to bitmaps from the **Inter** typeface (Inter Bold 12 px; Regular 12 px; Medium 9 and 10 px) by `tools/makebdf.py outline` | SIL Open Font License 1.1, Copyright © 2016-2023 The Inter Project Authors - see `fonts/OFL.txt`. Our bitmap versions are Modified Versions under the OFL and stay under it; they are named "Ninefold System" / "Ninefold Sans", not "Inter". |

`src/gfx/font7x13b.h` is generated from `fonts/7x13B.pcf` by `tools/mkfont.py`.
`tools/mksystem.py` turns the BDF fonts into the 'NFNT'/'FOND' resources of
`System.rsrc` at build time (no Pillow needed for that step).
