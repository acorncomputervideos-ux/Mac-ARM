#!/bin/sh
# Fetches what Ninefold Doom is made from (docs/DOOM.md) into ./ports,
# which is not part of this repository:
#   ports/doomgeneric  the engine: id Software's Doom, as Chocolate Doom and
#                      doomgeneric carry it on (GNU GPL version 2)
#   ports/freedoom     levels, pictures and sounds by the Freedoom project
#                      (a BSD licence, in its COPYING.txt)
set -e
ENGINE=e257a09527062bfb986b6e5e0780839b6cbd5b71
DATA=0.13.0
SUM=3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59
mkdir -p ports
if [ ! -d ports/doomgeneric ]; then
    git clone -q https://github.com/ozkl/doomgeneric ports/doomgeneric
fi
git -C ports/doomgeneric checkout -q $ENGINE
if [ ! -f ports/freedoom/freedoom1.wad ]; then
    mkdir -p ports/freedoom
    curl -fL --retry 3 -o ports/freedoom.zip https://github.com/freedoom/freedoom/releases/download/v$DATA/freedoom-$DATA.zip
    echo "$SUM  ports/freedoom.zip" | sha256sum -c -
    unzip -q -j -o ports/freedoom.zip -d ports/freedoom
    rm ports/freedoom.zip
fi
echo "Ready: make doom"
