# Herald: the Notification Manager on the 68k
# (original). Build with Retro68 (github.com/autc04/Retro68) for the 68k,
# for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Herald C)

add_application(Herald herald.c herald.r)
set_target_properties(Herald PROPERTIES COMPILE_OPTIONS "-Wall")
