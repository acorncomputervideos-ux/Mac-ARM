# Ninefold desktop pictures

Redrawn in 0.91, all from code, by `tools/wallpapers.py`: a small terrain
renderer (mountains, dunes, coasts, with sunlight, shadow, haze and water),
drawn trees, and folds of silk, glass and metal. No photographs and nobody
else's artwork are in them, and they are covered by the code's licence, but
for the logo on "Ninefold" (see below).

| Picture | Theme | |
|---|---|---|
| Ninefold | Platinum (the default) | the logo over sheets of satin |
| Platinum Arc | | rings of brushed metal |
| Blue Current | Glass | sheets of light, flowing |
| Silver Current | Graphite | the same, in silver |
| Blue Horizons | | layers of still blue-grey |
| Autumn Woodland | Sage | a wood in morning mist |
| Desert Light | Sand | rippled dunes in low sun |
| Lavender Flow | Lavender | silk |
| Glass Tides | Ocean | discs of thick glass |
| Coastal Dusk | Dusk | the sun going down over a bay |
| Mountain Mist | Mist | peaks above a sea of cloud |
| Aurora Night | Aurora | northern lights over a lake |
| Midnight Water | Midnight | the moon on the sea |
| Deco Sunburst | Deco | gold rays behind skyscrapers |
| Neon Sunset | Neon | a striped sun over a grid |
| Walnut Boards | Walnut | a wooden table top |
| Saturday Night | Terrace | a football ground under its lights |
| Cherry Blossom | Blossom | branches in flower |
| Edwin's Rooftop | Edwin | a cat on a chimney, under the moon |
| First Light | Frost | pale sheets of ice at dawn |
| Christmas Eve | Christmas | snow, a village and a tree |
| Flower Power | | 1960s-style daisies (`tools/flowerpower.py`) |

"Ninefold" carries the owner-supplied Ninefold OS logo from `art/brand`:
like the brand artwork, ask before using that picture elsewhere.

    python3 tools/wallpapers.py OUTDIR --size 1920x1080 --only "Desert Light"

makes any of them at any size (numpy and Pillow; a minute or so each).
Those here are 1280x1024, the size of Ninefold's screen (since 0.996): progressive JPEGs
with 4:2:0 chroma, which Ninefold reads with its own decoder
(`src/gfx/jpeg.c`, written from ITU-T T.81). `tools/mksdimg.py --sample`
(and so `make sd.img`) puts them on the card in `ninefold/Desktop Pictures`.

Until 0.90 the pictures were the "Ninefold OS 10 Wallpaper Collection"
supplied by the project's owner; it is in the repository's history.
