# Tally: PowerPC only. Build with Retro68 (github.com/autc04/Retro68)
# configured for the PowerPC, for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
#   cmake --build build
# It links against StdCLib, a stand-in shared library (stdclib_stub.c,
# exporting the names in stdclib.exp) that is never run: the application
# imports its C library calls from "StdCLib", which Ninefold supplies.
cmake_minimum_required(VERSION 3.10)
project(Tally C)

add_library(StdCLib SHARED stdclib_stub.c)
set_target_properties(StdCLib PROPERTIES LINK_FLAGS -Wl,-bE:${CMAKE_CURRENT_SOURCE_DIR}/stdclib.exp
                      COMPILE_OPTIONS "-fno-builtin;-w")

add_application(Tally tally.c lowmem.c threads.c tally.r)
target_link_libraries(Tally ThreadsLib)
target_link_libraries(Tally StdCLib)
set_target_properties(Tally PROPERTIES COMPILE_OPTIONS "-Wall;-fno-builtin")
