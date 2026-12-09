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

ifneq ($(RETRO68),)
R68_TOOLCHAIN := $(RETRO68)/m68k-apple-macos/cmake/retro68.toolchain.cmake

define r68_app
$(BUILD)/apps68k/$(1): $(wildcard apps68k/retro68/$(2)/*.c apps68k/retro68/$(2)/*.h apps68k/retro68/$(2)/*.r) apps68k/retro68/$(2)/CMakeLists.txt tools/r68bundle.py tools/icons.py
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
endif
