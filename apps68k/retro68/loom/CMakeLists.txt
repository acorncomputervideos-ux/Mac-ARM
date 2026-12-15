# Loom: the Thread Manager on the 68k (original). Build with Retro68
# (github.com/autc04/Retro68) for the 68k, for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# It runs Tally's thread checks (../tally/threads.c). Retro68 has no
# Thread Manager for the 68k, so the calls come from Ninefold's glue,
# sdk68k/threadsglue68k.c (made by tools/libglue68.py), which hands each
# to Ninefold through its library driver (src/mac68k/lib68.inc).
cmake_minimum_required(VERSION 3.10)
project(Loom C)

add_application(Loom loom.c ../tally/threads.c loom.r
                ${CMAKE_CURRENT_SOURCE_DIR}/../../../sdk68k/threadsglue68k.c)
set_target_properties(Loom PROPERTIES COMPILE_OPTIONS "-Wall")
