# Scribble, a desk accessory: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# It is a code resource, not an application: one flat piece of code
# (--mac-flat, as Retro68's SystemExtension and WDEF samples are made),
# which Rez puts in a 'DRVR' resource of a desk accessory file
# (type 'dfil', creator 'movr', as Font/DA Mover made them).
cmake_minimum_required(VERSION 3.10)
project(Scribble C)
add_executable(Scribble scribble.c)
set_target_properties(Scribble PROPERTIES OUTPUT_NAME Scribble.flt LINK_FLAGS "-Wl,--mac-flat -Wl,-escribble_open"
                      COMPILE_OPTIONS "-Wall")
add_custom_command(
    OUTPUT Scribble.bin %Scribble.ad
    COMMAND ${REZ} -I${REZ_INCLUDE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/scribble.r -o Scribble.bin
            --cc Scribble.dsk --cc %Scribble.ad -t dfil -c movr
    DEPENDS Scribble scribble.r)
add_custom_target(Scribble_DRVR ALL DEPENDS Scribble.bin %Scribble.ad)
