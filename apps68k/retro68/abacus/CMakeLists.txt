# Abacus and AbacusLib: PowerPC only. Build with Retro68
# (github.com/autc04/Retro68) configured for the PowerPC, for example
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<Retro68 build>/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
#   cmake --build build
# which writes AbacusLib.pef with %AbacusLib.ad (its 'cfrg'), and the
# application, Abacus.pef with %Abacus.ad. The steps for the library
# follow Retro68's SharedLibrary sample, and tools/pefentry.py names its
# init and term routines, which MakePEF can't.
cmake_minimum_required(VERSION 3.10)
project(Abacus C)

# the library: XCOFF with the calls in abacuslib.exp exported, then PEF
add_library(AbacusLib SHARED abacuslib.c abacuslib.h)
set_target_properties(AbacusLib PROPERTIES LINK_FLAGS -Wl,-bE:${CMAKE_CURRENT_SOURCE_DIR}/abacuslib.exp)
target_link_libraries(AbacusLib MathLib)
add_custom_command(
    OUTPUT AbacusLib.pef
    COMMAND ${MAKE_PEF} "libAbacusLib.so" -o "AbacusLib.pef"
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/pefentry.py AbacusLib.pef
            --init abacus_init --term abacus_term
    DEPENDS AbacusLib ${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/pefentry.py)
if (REZ_INCLUDE_PATH)
    set(REZ_INCLUDE_FLAG -I${REZ_INCLUDE_PATH})
endif()
add_custom_command(
    OUTPUT AbacusLib.bin "%AbacusLib.ad"
    COMMAND ${REZ} ${REZ_FLAGS} ${CMAKE_CURRENT_SOURCE_DIR}/abacuslib.r ${REZ_INCLUDE_FLAG}
            -o "AbacusLib.bin" --cc "%AbacusLib.ad" -t "shlb" -c "NfAb" --data AbacusLib.pef
    DEPENDS AbacusLib.pef ${CMAKE_CURRENT_SOURCE_DIR}/abacuslib.r)
add_custom_target(AbacusLib_shlb ALL DEPENDS AbacusLib.bin)

# the application imports AbacusLib (linked against its XCOFF) and MathLib
add_application(Abacus abacus.c abacus.r)
target_link_libraries(Abacus AbacusLib MathLib)
set_target_properties(Abacus PROPERTIES COMPILE_OPTIONS "-Wall")
