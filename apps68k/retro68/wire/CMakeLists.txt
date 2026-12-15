# Wire: built with Retro68 (github.com/autc04/Retro68) for the PowerPC
# or the 68k, for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
#   cmake --build build
# For the 68k there are no Open Transport libraries to link (Retro68 has
# none, and Apple's MPW ones aren't free to ship): Ninefold's own glue,
# sdk68k/otglue68k.c (made by tools/otglue.py), sends each call to
# Ninefold's Open Transport through the .OT driver call it documents.
# Open Transport's calls come from five shared libraries. Two of them,
# OpenTransportLib and OpenTptInternetLib, Retro68 has import libraries
# for. The other three (Open Transport 1.3's client-context calls) are
# stand-ins built here (otstubs.c, a list of names for each) that are
# never run: the application imports from "OTClientLib",
# "OTClientUtilLib" and "OTInetClientLib", which Ninefold supplies.
cmake_minimum_required(VERSION 3.10)
project(Wire C)

if(CMAKE_SYSTEM_NAME MATCHES Retro68)
    add_application(Wire wire.c wire.r ${CMAKE_CURRENT_SOURCE_DIR}/../../../sdk68k/otglue68k.c)
    set_target_properties(Wire PROPERTIES COMPILE_OPTIONS "-Wall")
    return()
endif()

foreach(lib OTClientLib OTClientUtilLib OTInetClientLib)
    add_library(${lib} SHARED otstubs.c)
    set_target_properties(${lib} PROPERTIES LINK_FLAGS -Wl,-bE:${CMAKE_CURRENT_SOURCE_DIR}/${lib}.exp
                          COMPILE_OPTIONS "-fno-builtin;-w")
endforeach()

add_application(Wire wire.c wire.r)
target_link_libraries(Wire OTClientLib OTClientUtilLib OTInetClientLib OpenTransportLib OpenTptInternetLib)
set_target_properties(Wire PROPERTIES COMPILE_OPTIONS "-Wall")
