# Relay: build with Retro68 (github.com/autc04/Retro68), for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   cmake --build build
cmake_minimum_required(VERSION 3.10)
project(Relay C)
add_application(Relay relay.c relay.r CREATOR NfRl)
set_target_properties(Relay PROPERTIES COMPILE_OPTIONS "-ffunction-sections;-Wall")
# Ninefold's MacTCP.h (UDP's parameter blocks, since 0.64)
target_include_directories(Relay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../../sdk68k/include)
set_target_properties(Relay PROPERTIES LINK_FLAGS "-Wl,-gc-sections")
