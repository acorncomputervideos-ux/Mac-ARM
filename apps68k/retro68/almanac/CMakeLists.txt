# Almanac: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# which writes build/Almanac.bin (MacBinary), build/Almanac.dsk and
# build/Almanac.APPL with build/%Almanac.ad (AppleDouble resource fork).
cmake_minimum_required(VERSION 3.10)
project(Almanac C)
add_application(Almanac almanac.c)
set_target_properties(Almanac PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Almanac PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
