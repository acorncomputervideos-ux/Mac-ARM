# Interest: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# which writes build/Interest.bin (MacBinary), build/Interest.dsk and
# build/Interest.APPL with build/%Interest.ad (AppleDouble resource fork).
cmake_minimum_required(VERSION 3.10)
project(Interest C)
add_application(Interest interest.c interest.r)
set_target_properties(Interest PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Interest PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
