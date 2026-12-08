# Telegraph: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Telegraph C)
add_application(Telegraph telegraph.c telegraph.r CREATOR NfTg)
set_target_properties(Telegraph PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Telegraph PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
