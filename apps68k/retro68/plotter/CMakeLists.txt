# Plotter: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
# It is compiled for a 68020 with a 68881/68882 (-m68020 -m68881), so its
# floating point is coprocessor instructions, not library calls.
cmake_minimum_required(VERSION 3.10)
project(Plotter C)
# The test build for the 68040 (0.56) sets PLOTTER_CPU to -m68040 and
# PLOTTER_REAL to double; see retro68.mk.
set(PLOTTER_CPU "-m68020;-m68881" CACHE STRING "the processor options")
set(PLOTTER_REAL "" CACHE STRING "the Mandelbrot plot's type, if not long double")
add_application(Plotter plotter.c plotter.r)
set_target_properties(Plotter PROPERTIES COMPILE_OPTIONS "${PLOTTER_CPU};-ffunction-sections;-Wall")
if(PLOTTER_REAL)
  target_compile_definitions(Plotter PRIVATE PLOTTER_REAL=${PLOTTER_REAL})
endif()
set_target_properties(Plotter PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
