# Ninefold desktop pictures

The "Ninefold OS 10 Wallpaper Collection", supplied by the project's owner
for Ninefold. Like the brand artwork, it is not covered by the code's
licence: ask before using it elsewhere.

These are the 1024×768 (XGA) versions, the size of Ninefold's screen,
as the collection delivered them: progressive JPEGs with 4:2:0 chroma.
`tools/mksdimg.py --sample` (and so `make sd.img`) puts them on the card in
`ninefold/Desktop Pictures`, and each Appearance theme has one:

| Picture | Theme |
|---|---|
| Platinum Arc | (Platinum's until 0.77) |
| Blue Horizons | Graphite |
| Autumn Woodland | Sage |
| Desert Light | Sand |
| Lavender Flow | Lavender |
| Glass Tides | Ocean |
| Coastal Dusk | Dusk |
| Mountain Mist | Mist |
| Aurora Night | Aurora |
| Midnight Water | Midnight |

"Ninefold" (Platinum, the default, since 0.77) is drawn by
`tools/ninefoldwall.py`: the background from code, under the code's
licence, with the owner-supplied Ninefold OS logo from `art/brand` on it
(so, like the brand artwork, ask before using it elsewhere).
`python3 tools/ninefoldwall.py OUT.jpg 1920 1080` makes it at any size.

"Flower Power" (no theme) is different: it was drawn for Ninefold by
`tools/flowerpower.py` (original 1960s-style daisies, made from code) and
is covered by the code's licence. `python3 tools/flowerpower.py OUT.jpg 1920 1080`
makes it at any size.

The collection also holds each picture at 1280×720, 1366×768, 1600×900,
1920×1080, 2560×1440 and 3840×2160. Only the size Ninefold shows is kept
here; a larger one works too (the *Fill screen* mode scales it down), at
the cost of card space and decoding time.

Ninefold decodes them with its own JPEG decoder (`src/gfx/jpeg.c`,
written from the ITU-T T.81 specification).
