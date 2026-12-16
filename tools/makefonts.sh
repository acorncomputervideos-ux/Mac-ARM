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
