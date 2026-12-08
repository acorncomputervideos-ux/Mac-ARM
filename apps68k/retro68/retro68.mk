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
# files on a FAT card. Without RETRO68 they are left out.

RETRO68 ?=
R68_APPS :=

ifneq ($(RETRO68),)
R68_TOOLCHAIN := $(RETRO68)/m68k-apple-macos/cmake/retro68.toolchain.cmake

define r68_app
$(BUILD)/apps68k/$(1): $(wildcard apps68k/retro68/$(2)/*.c apps68k/retro68/$(2)/*.h apps68k/retro68/$(2)/*.r) apps68k/retro68/$(2)/CMakeLists.txt
	@mkdir -p $$(@D)
	cmake -S apps68k/retro68/$(2) -B $(BUILD)/retro68/$(2) -DCMAKE_TOOLCHAIN_FILE=$(R68_TOOLCHAIN) > /dev/null
	cmake --build $(BUILD)/retro68/$(2)
	cp '$(BUILD)/retro68/$(2)/%$(1).ad' $$(@D)/._$(1)
	touch $$@

R68_APPS += $(BUILD)/apps68k/$(1)
endef

$(eval $(call r68_app,Almanac,almanac))
$(eval $(call r68_app,Swatches,swatches))
$(eval $(call r68_app,Interest,interest))
$(eval $(call r68_app,Plotter,plotter))
$(eval $(call r68_app,Gazette,gazette))
$(eval $(call r68_app,Courier,courier))
$(eval $(call r68_app,Telegraph,telegraph))
endif
