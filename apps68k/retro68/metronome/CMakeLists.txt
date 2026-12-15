# Metronome: the Time Manager and vertical retrace tasks on the 68k
# (original). Build with Retro68 (github.com/autc04/Retro68) for the 68k,
# for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Metronome C)

add_application(Metronome metronome.c metronome.r)
set_target_properties(Metronome PROPERTIES COMPILE_OPTIONS "-Wall")
