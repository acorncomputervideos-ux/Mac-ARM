# Applications built with Retro68 (github.com/autc04/Retro68, GPL; its own
# toolchain and the open Multiversal Interfaces), included by the top
# Makefile. Optional: RETRO68 names a built Retro68 toolchain directory
# (the one holding m68k-apple-macos/), for example
#
#   make RETRO68=~/Retro68-build/toolchain test
#
# Each application is built with Retro68's CMake support, and its
# AppleDouble output (%Name.ad: Finder info and resource fork) becomes
# $(BUILD)/apps68k/._Name beside an empty data fork, as Ninefold keeps
# files on a FAT card. tools/r68bundle.py then gives each its creator code
# and Finder icon (drawn in tools/icons.py). Without RETRO68 they are left
# out.

RETRO68 ?=
R68_APPS :=
R68_DAS :=

ifneq ($(RETRO68),)
R68_TOOLCHAIN := $(RETRO68)/m68k-apple-macos/cmake/retro68.toolchain.cmake

define r68_app
$(BUILD)/apps68k/$(1): $(wildcard apps68k/retro68/$(2)/*.c apps68k/retro68/$(2)/*.h apps68k/retro68/$(2)/*.r) apps68k/retro68/$(2)/CMakeLists.txt tools/r68bundle.py tools/icons.py $(4)
	@mkdir -p $$(@D)
	cmake -S apps68k/retro68/$(2) -B $(BUILD)/retro68/$(2) -DCMAKE_TOOLCHAIN_FILE=$(R68_TOOLCHAIN) > /dev/null
	cmake --build $(BUILD)/retro68/$(2)
	cp '$(BUILD)/retro68/$(2)/%$(1).ad' $$(@D)/._$(1)
	python3 tools/r68bundle.py $$(@D)/._$(1) $(3) $(2)_app
	touch $$@

R68_APPS += $(BUILD)/apps68k/$(1)
endef

$(eval $(call r68_app,Almanac,almanac,NfAl))
$(eval $(call r68_app,Swatches,swatches,NfSw))
$(eval $(call r68_app,Interest,interest,NfIn))
$(eval $(call r68_app,Plotter,plotter,NfPl))
$(eval $(call r68_app,Gazette,gazette,NfGz))
$(eval $(call r68_app,Courier,courier,NfCo))
$(eval $(call r68_app,Telegraph,telegraph,NfTg))
$(eval $(call r68_app,Poster,poster,NfPo))
$(eval $(call r68_app,Relay,relay,NfRl))
$(eval $(call r68_app,Wire,wire,NfWi,sdk68k/otglue68k.c))
$(eval $(call r68_app,Loom,loom,NfLm,sdk68k/threadsglue68k.c apps68k/retro68/tally/threads.c apps68k/retro68/tally/stdc.h))
$(eval $(call r68_app,Metronome,metronome,NfMt))
$(eval $(call r68_app,Herald,herald,NfHd))
$(eval $(call r68_app,Porter,porter,NfPt))

# Scribble, a desk accessory (a 'DRVR' in a file of type 'dfil'): it goes
# in ninefold/Indigo Menu Items on the card, where OpenDeskAcc finds it.
$(BUILD)/apps68k/Scribble: $(wildcard apps68k/retro68/scribble/*.c apps68k/retro68/scribble/*.r) apps68k/retro68/scribble/CMakeLists.txt
	@mkdir -p $(@D)
	cmake -S apps68k/retro68/scribble -B $(BUILD)/retro68/scribble -DCMAKE_TOOLCHAIN_FILE=$(R68_TOOLCHAIN) > /dev/null
	cmake --build $(BUILD)/retro68/scribble
	cp '$(BUILD)/retro68/scribble/%Scribble.ad' $(@D)/._Scribble
	: > $@
R68_DAS := $(BUILD)/apps68k/Scribble

# For the tests only, not the card: Plotter built for a 68040, its plot in
# double, which the compiler does with the 68040's FDADD, FDSUB and FDMUL
$(BUILD)/apps68k/Plotter040: $(wildcard apps68k/retro68/plotter/*.c apps68k/retro68/plotter/*.r) apps68k/retro68/plotter/CMakeLists.txt tools/r68bundle.py tools/icons.py
	@mkdir -p $(@D)
	cmake -S apps68k/retro68/plotter -B $(BUILD)/retro68/plotter040 -DCMAKE_TOOLCHAIN_FILE=$(R68_TOOLCHAIN) -DPLOTTER_CPU=-m68040 -DPLOTTER_REAL=double > /dev/null
	cmake --build $(BUILD)/retro68/plotter040
	cp '$(BUILD)/retro68/plotter040/%Plotter.ad' $(@D)/._Plotter040
	python3 tools/r68bundle.py $(@D)/._Plotter040 NfPl plotter_app
	touch $@
R68_TEST_APPS += $(BUILD)/apps68k/Plotter040
endif

# The same applications built for the PowerPC (9c; docs/PPC.md):
# RETRO68PPC names a Retro68 toolchain built with PowerPC support (the
# directory holding powerpc-apple-macos/). Almanac, Courier, Telegraph and
# Poster build for both, and Abacus (with its library AbacusLib) is PowerPC
# only; each becomes $(BUILD)/appsppc/Name, its data fork the
# PEF code fragment, beside ._Name with its resources. The others use
# 68k features (inline 68k code, 68k definition stubs, the 68881).
RETRO68PPC ?=
PPC_APPS :=
PPC_LIBS :=

ifneq ($(RETRO68PPC),)
PPC_TOOLCHAIN := $(RETRO68PPC)/powerpc-apple-macos/cmake/retroppc.toolchain.cmake

define ppc_app
$(BUILD)/appsppc/$(1): $(wildcard apps68k/retro68/$(2)/*.c apps68k/retro68/$(2)/*.h apps68k/retro68/$(2)/*.r) apps68k/retro68/$(2)/CMakeLists.txt tools/r68bundle.py tools/icons.py
	@mkdir -p $$(@D)
	cmake -S apps68k/retro68/$(2) -B $(BUILD)/retroppc/$(2) -DCMAKE_TOOLCHAIN_FILE=$(PPC_TOOLCHAIN) > /dev/null
	cmake --build $(BUILD)/retroppc/$(2)
	cp '$(BUILD)/retroppc/$(2)/%$(1).ad' $$(@D)/._$(1)
	python3 tools/r68bundle.py $$(@D)/._$(1) $(3) $(2)_app
	cp '$(BUILD)/retroppc/$(2)/$(1).pef' $$@

PPC_APPS += $(BUILD)/appsppc/$(1)
endef

$(eval $(call ppc_app,Almanac,almanac,NfAl))
$(eval $(call ppc_app,Courier,courier,NfCo))
$(eval $(call ppc_app,Telegraph,telegraph,NfTg))
$(eval $(call ppc_app,Abacus,abacus,NfAb))
$(eval $(call ppc_app,Tally,tally,NfTy))
$(eval $(call ppc_app,Poster,poster,NfPo))
$(eval $(call ppc_app,Wire,wire,NfWi))
$(eval $(call ppc_app,Relay,relay,NfRl))

# Tally imports StdCLib, which Ninefold supplies: the stand-in it links
# against stays in its build directory.

# Abacus imports AbacusLib (9f), a shared library built beside it: its
# data fork is the PEF fragment, ._AbacusLib its 'cfrg'. On the card it
# goes in the same folder as Abacus, where the Code Fragment Manager looks.
$(BUILD)/appsppc/AbacusLib: $(BUILD)/appsppc/Abacus
	cp '$(BUILD)/retroppc/abacus/%AbacusLib.ad' $(BUILD)/appsppc/._AbacusLib
	cp '$(BUILD)/retroppc/abacus/AbacusLib.pef' $@
PPC_LIBS := $(BUILD)/appsppc/AbacusLib
endif
