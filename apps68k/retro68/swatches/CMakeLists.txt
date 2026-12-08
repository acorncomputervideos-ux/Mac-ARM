# Swatches: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# which writes build/Swatches.bin (MacBinary), build/Swatches.dsk and
# build/Swatches.APPL with build/%Swatches.ad (AppleDouble resource fork).
cmake_minimum_required(VERSION 3.10)
project(Swatches C)
add_application(Swatches swatches.c swatches.r)
set_target_properties(Swatches PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Swatches PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
