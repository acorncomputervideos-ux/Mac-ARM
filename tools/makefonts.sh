#!/bin/sh
# Regenerate the anti-aliased (greymap) fonts in third_party/fonts/ from the
# outline fonts as Debian/Ubuntu install them (fonts-inter, fonts-liberation2,
# fonts-crosextra-caladea, fonts-jetbrains-mono). Needs Pillow. Run once; the
# .bdf files are committed, so building Ninefold needs neither.
# Each line: family, Ninefold file stem, size, style, outline font.
set -e
cd "$(dirname "$0")/.."
I=/usr/share/fonts/opentype/inter
L=/usr/share/fonts/truetype/liberation
C=/usr/share/fonts/truetype/crosextra
J=/usr/share/fonts/truetype/jetbrains-mono
OUT=third_party/fonts

grey() {    # family stem size style font
    case $4 in plain) sfx= ;; bold) sfx=b ;; italic) sfx=i ;; esac
    python3 -I tools/makebdf.py grey "$5" "$3" "$OUT/ninefold-$2-$3$sfx.bdf" "$1" "$4"
}

grey "Ninefold System" system 12 plain $I/Inter-SemiBold.otf

# The other system font choices (Appearance, 0.74): one 12-point strike
# each, from the Fontsource packages of these OFL fonts (npm @fontsource/
# nunito, comic-neue, exo-2 and jersey-10, 5.3.1; set FS to where they are
# unpacked), with what they lack (maths signs, ligatures) from Inter.
FS=${FS:-/tmp/fontsource}
sysfont() {  # stem family font px options...
    stem=$1 fam=$2 src=$3 px=$4; shift 4
    python3 -I tools/makebdf.py grey "$src" 12 "$OUT/ninefold-$stem-12.bdf" "$fam" plain px=$px fit \
        fill=$I/Inter-SemiBold.otf "$@"
}
sysfont rounded "Ninefold Rounded" $FS/nunito/files/nunito-latin-800-normal.woff 13
sysfont casual  "Ninefold Casual"  $FS/comic-neue/files/comic-neue-latin-700-normal.woff 13
sysfont future  "Ninefold Future"  $FS/exo-2/files/exo-2-latin-700-normal.woff 13
sysfont pixel   "Ninefold Pixel"   $FS/jersey-10/files/jersey-10-latin-400-normal.woff 16 crisp
python3 "$(dirname "$0")/arcadefont.py" "$(dirname "$0")/../third_party/fonts/ninefold-arcade-12.bdf"

for s in 9 10 12 14 18 24 30 36; do      # 30 and 36 since 0.63, for headings
    if [ $s -le 12 ]; then
        grey "Ninefold Sans" sans $s plain  $I/Inter-Medium.otf
        grey "Ninefold Sans" sans $s bold   $I/Inter-SemiBold.otf
        grey "Ninefold Sans" sans $s italic $I/Inter-MediumItalic.otf
    else
        grey "Ninefold Sans" sans $s plain  $I/Inter-Regular.otf
        grey "Ninefold Sans" sans $s bold   $I/Inter-Bold.otf
        grey "Ninefold Sans" sans $s italic $I/Inter-Italic.otf
    fi
    grey "Ninefold Serif"     serif     $s plain  $L/LiberationSerif-Regular.ttf
    grey "Ninefold Serif"     serif     $s bold   $L/LiberationSerif-Bold.ttf
    grey "Ninefold Serif"     serif     $s italic $L/LiberationSerif-Italic.ttf
    grey "Ninefold Grotesque" grotesque $s plain  $L/LiberationSans-Regular.ttf
    grey "Ninefold Grotesque" grotesque $s bold   $L/LiberationSans-Bold.ttf
    grey "Ninefold Grotesque" grotesque $s italic $L/LiberationSans-Italic.ttf
    grey "Ninefold Book"      book      $s plain  $C/Caladea-Regular.ttf
    grey "Ninefold Book"      book      $s bold   $C/Caladea-Bold.ttf
    grey "Ninefold Book"      book      $s italic $C/Caladea-Italic.ttf
done

for s in 9 10 12 14; do
    grey "Ninefold Mono"       mono       $s plain  $J/JetBrainsMono-Regular.ttf
    grey "Ninefold Mono"       mono       $s bold   $J/JetBrainsMono-Bold.ttf
    grey "Ninefold Mono"       mono       $s italic $J/JetBrainsMono-Italic.ttf
    grey "Ninefold Typewriter" typewriter $s plain  $L/LiberationMono-Regular.ttf
    grey "Ninefold Typewriter" typewriter $s bold   $L/LiberationMono-Bold.ttf
    grey "Ninefold Typewriter" typewriter $s italic $L/LiberationMono-Italic.ttf
done
