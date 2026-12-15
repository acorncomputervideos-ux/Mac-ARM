#!/bin/sh
# Build ssheven (github.com/cy384/ssheven, an SSH client for the classic
# Mac OS by cy384, BSD-licensed) for Ninefold's 68k code, with Retro68.
# Original script; ssheven itself isn't part of Ninefold and isn't
# changed: it is fetched at the commit below and built as it is.
#
#     compat/ssheven/build.sh RETRO68_TOOLCHAIN WORKDIR
#
# RETRO68_TOOLCHAIN is Retro68's installed toolchain (the folder with bin/
# and m68k-apple-macos/). WORKDIR gets the source (if it isn't there yet)
# and the build; the program ends up as WORKDIR/build/%ssheven.ad, an
# AppleDouble file (its resources) to copy to the card as ._ssheven,
# beside an empty file named ssheven (its data fork).
#
# ssheven's build links Apple's MPW libraries for Open Transport and
# includes Apple's headers for it and for the Thread Manager, neither of
# which can be shipped. In their place:
#   sdk68k/include/     original headers declaring what Ninefold has
#                       (OpenTransport.h, OpenTptInternet.h, Threads.h,
#                       Folders.h, ControlDefinitions.h);
#   ninefold-ssheven.h  forced into each file: placeholders for the event
#                       names only ssheven's debug output uses (see there);
#   stand-in libraries  libOpenTransportApp.a is Ninefold's Open Transport
#                       glue (sdk68k/otglue68k.c); libOpenTransport.a and
#                       libOpenTptInet.a are empty, the glue covers them;
#                       libNinefold68k.a, the Thread Manager glue
#                       (sdk68k/threadsglue68k.c) and the Toolbox glue
#                       (sdk68k/toolboxglue68k.c), is added to the link as
#                       a standard library.
set -eu

SSHEVEN_URL=https://github.com/cy384/ssheven
SSHEVEN_COMMIT=7d599d6        # with its submodules: libvterm e3bf622,
                              # opentransport-libssh2 2b176f2, opentransport-mbedtls c783ea9

[ $# -eq 2 ] || { sed -n '2,13p' "$0"; exit 2; }
TC=$(cd "$1" && pwd)
mkdir -p "$2"
WORK=$(cd "$2" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
CC="$TC/bin/m68k-apple-macos-gcc"
AR="$TC/bin/m68k-apple-macos-ar"

if [ ! -d "$WORK/ssheven" ]; then
    git clone -q "$SSHEVEN_URL" "$WORK/ssheven"
    git -C "$WORK/ssheven" checkout -q "$SSHEVEN_COMMIT"
    git -C "$WORK/ssheven" submodule -q update --init --recursive
fi

LIBS="$WORK/ninefold-libs"
rm -rf "$LIBS"
mkdir -p "$LIBS"
"$CC" -O2 -mcpu=68020 -c "$ROOT/sdk68k/otglue68k.c" -o "$LIBS/otglue68k.o"
"$CC" -O2 -mcpu=68020 -c "$ROOT/sdk68k/threadsglue68k.c" -o "$LIBS/threadsglue68k.o"
"$CC" -O2 -mcpu=68020 -I"$ROOT/sdk68k/include" -c "$ROOT/sdk68k/toolboxglue68k.c" -o "$LIBS/toolboxglue68k.o"
"$AR" rcs "$LIBS/libOpenTransportApp.a" "$LIBS/otglue68k.o"
"$AR" rcs "$LIBS/libNinefold68k.a" "$LIBS/threadsglue68k.o" "$LIBS/toolboxglue68k.o"
"$AR" rcs "$LIBS/libOpenTransport.a"
"$AR" rcs "$LIBS/libOpenTptInet.a"

# Retro68's toolchain, with Ninefold's Rez includes (sdk68k/rincludes) after
# its own: they have the 'CNTL' template Retro68's lack
printf 'include("%s")\nlist(APPEND REZ_INCLUDE_PATH "%s")\n' \
    "$TC/m68k-apple-macos/cmake/retro68.toolchain.cmake" "$ROOT/sdk68k/rincludes" \
    > "$WORK/ninefold.toolchain.cmake"

cmake -S "$WORK/ssheven" -B "$WORK/build" \
    -DCMAKE_TOOLCHAIN_FILE="$WORK/ninefold.toolchain.cmake" \
    -DCMAKE_C_FLAGS="-I$ROOT/sdk68k/include -include $HERE/ninefold-ssheven.h" \
    -DCMAKE_EXE_LINKER_FLAGS="-L$LIBS" \
    -DCMAKE_C_STANDARD_LIBRARIES="-lNinefold68k"
cmake --build "$WORK/build" --target ssheven_APPL -j "$(nproc 2>/dev/null || echo 2)"
ls -l "$WORK/build/%ssheven.ad"
