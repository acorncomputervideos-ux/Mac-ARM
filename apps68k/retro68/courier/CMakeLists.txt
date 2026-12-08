# Courier: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Courier C)
add_application(Courier courier.c courier.r CREATOR NfCo)
set_target_properties(Courier PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
set_target_properties(Courier PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
