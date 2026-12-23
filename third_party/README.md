# Third-party material

| Path | Origin | Licence |
|---|---|---|
| `fonts/7x13B.pcf` | X.Org misc-fixed fonts (`xfonts-base`), 7x13 bold | "Public domain font. Share and enjoy." (font COPYRIGHT property) |

The `fonts/ninefold-*.bdf` files are 4-bit anti-aliased greymaps (BDF 2.3,
`SIZE p 72 72 4`), rendered once from outline fonts by `tools/makefonts.sh`
(which runs `tools/makebdf.py grey`, hinted FreeType rendering through
Pillow). They are Modified Versions of the fonts below: they stay under
those fonts' licences, and carry our own "Ninefold" names, not the
originals' (Liberation is a Reserved Font Name; Caladea and JetBrains Mono
are trademarks of their authors). The outline
fonts of Galley, which shows PDF files, are below too (0.96).
The four system font choices added in 0.74 come from the Fontsource npm
packages of their fonts (version 5.3.1, the "latin" subset, WOFF), whose
licence files are copied here; the characters they lack (maths signs and
the fi/fl ligatures) are drawn from Inter, and each BDF says so.

| Files | Ninefold name | Made from | Licence |
|---|---|---|---|
| `fonts/ninefold-system-12.bdf`, `fonts/ninefold-sans-*.bdf` | Ninefold System, Ninefold Sans | **Inter** 4.0 (SemiBold for the system font; Medium/SemiBold/Medium Italic up to 12 px, Regular/Bold/Italic above) | SIL Open Font License 1.1, Copyright © 2016-2023 The Inter Project Authors - `fonts/OFL.txt` |
| `fonts/ninefold-serif-*.bdf`, `fonts/ninefold-grotesque-*.bdf`, `fonts/ninefold-typewriter-*.bdf` | Ninefold Serif, Ninefold Grotesque, Ninefold Typewriter | **Liberation** 2.1.5 Serif, Sans and Mono | SIL Open Font License 1.1, Copyright © 2012 Red Hat, Inc. (digitized data © 2010 Google), Reserved Font Name "Liberation" - `fonts/OFL-Liberation.txt` |
| `fonts/ninefold-outline-*.ttf` | Ninefold Serif, Grotesque and Typewriter Outline | a Latin and Greek part of **Liberation** 2.1.5 Serif, Sans and Mono, unhinted (`tools/makeoutlines.py`) | the same licence and notice as the row above |
| `fonts/ninefold-book-*.bdf` | Ninefold Book | **Caladea** 1.001 | SIL Open Font License 1.1, Copyright 2012 The Caladea Project Authors - `fonts/OFL-Caladea.txt` |
| `fonts/ninefold-rounded-12.bdf` | Ninefold Rounded | **Nunito** ExtraBold, at 13 px | SIL Open Font License 1.1, Copyright 2014 The Nunito Project Authors - `fonts/OFL-Nunito.txt` |
| `fonts/ninefold-casual-12.bdf` | Ninefold Casual | **Comic Neue** Bold, at 13 px | SIL Open Font License 1.1, Copyright 2014 The Comic Neue Project Authors - `fonts/OFL-ComicNeue.txt` |
| `fonts/ninefold-future-12.bdf` | Ninefold Future | **Exo 2** Bold, at 13 px | SIL Open Font License 1.1, Copyright 2013 The Exo 2 Project Authors - `fonts/OFL-Exo2.txt` |
| `fonts/ninefold-pixel-12.bdf` | Ninefold Pixel | **Jersey 10**, at 16 px (where its pixel grid meets the screen's), without grey | SIL Open Font License 1.1, Copyright 2023 The Soft Type Project Authors - `fonts/OFL-Jersey10.txt` |
| `fonts/ninefold-mono-*.bdf` | Ninefold Mono | **JetBrains Mono** 2.304 | SIL Open Font License 1.1, Copyright 2020 The JetBrains Mono Project Authors - `fonts/OFL-JetBrainsMono.txt` |

`src/gfx/font7x13b.h` is generated from `fonts/7x13B.pcf` by `tools/mkfont.py`.
`tools/mksystem.py` turns the BDF fonts into the 'FOND', 'NFNT' and 'NGRY'
resources of `System.rsrc` at build time (no Pillow needed for that step).

## Words

`words/words.txt` is from the word lists of **SCOWL** 2020.12.07 (Kevin Atkinson
and others), put together by `tools/mkwords.py`; the terms are in
`words/COPYRIGHT.txt`. `words/more.txt` is ours.
