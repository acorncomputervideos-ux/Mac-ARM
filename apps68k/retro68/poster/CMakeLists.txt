# Poster: build with Retro68 (github.com/autc04/Retro68), for the 68k or
# the PowerPC, for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Poster C)
add_application(Poster poster.c poster.r CREATOR NfPo)
set_target_properties(Poster PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Poster PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
