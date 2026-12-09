# Building classic 68k Macintosh applications with clang (included by the
# top Makefile; docs/MAC68K.md).
#
#   $(call m68k_app,NAME,SOURCES,RESOURCES_SCRIPT)
#
# makes $(BUILD)/apps68k/NAME (an empty data fork) and $(BUILD)/apps68k/._NAME
# (Finder info and the resource fork: CODE 0, CODE 1 and RESOURCES_SCRIPT's
# resources), ready to copy to a card.
#
# Each C file goes to LLVM IR, through tools/m68kfix.py (a clang m68k bug,
# see there), then to a 68k object; tools/link68k.py links the objects. It
# needs a clang with the m68k target (LLVM's M68k back end is experimental
# and not in every build): M68K_CC names it. Without one, the 68k
# applications are left out and the rest of Ninefold builds as usual.

M68K_CC ?= $(CC)
M68K_TARGET := --target=m68k-unknown-none-elf -mcpu=68020
M68K_OK := $(shell echo 'int x;' | $(M68K_CC) $(M68K_TARGET) -x c -c - -o /dev/null 2>/dev/null && echo yes)
M68K_CFLAGS := $(M68K_TARGET) -std=c11 -O2 -fpic -ffixed-a5 -fpascal-strings \
               -ffreestanding -fno-builtin -nostdlib -fno-stack-protector \
               -Wall -Wextra -Wno-unused-parameter -Wno-multichar \
               -Isdk68k -I$(BUILD)/sdk68k

$(BUILD)/sdk68k/Traps.h $(BUILD)/sdk68k/glue.s: tools/traps68k.py
	@mkdir -p $(@D)
	python3 tools/traps68k.py sdk $(BUILD)/sdk68k

$(BUILD)/sdk68k/glue.o: $(BUILD)/sdk68k/glue.s
	$(M68K_CC) $(M68K_TARGET) -c $< -o $@

# C -> IR -> fixed IR -> assembly -> fixed assembly -> object (two clang
# bugs: tools/m68kfix.py, tools/m68kspill.py)
$(BUILD)/m68k/%.o: %.c sdk68k/Mac.h $(BUILD)/sdk68k/Traps.h tools/m68kfix.py tools/m68kspill.py
	@mkdir -p $(@D)
	$(M68K_CC) $(M68K_CFLAGS) -S -emit-llvm $< -o $(@:.o=.ll)
	python3 tools/m68kfix.py $(@:.o=.ll) $(@:.o=.fixed.ll) $(notdir $(basename $<))
	$(M68K_CC) $(M68K_TARGET) -O2 -fpic -ffixed-a5 -S $(@:.o=.fixed.ll) -o $(@:.o=.s)
	python3 tools/m68kspill.py $(@:.o=.s) $(@:.o=.fixed.s)
	$(M68K_CC) $(M68K_TARGET) -c $(@:.o=.fixed.s) -o $@

M68K_RT := $(BUILD)/m68k/sdk68k/crt0.o $(BUILD)/m68k/sdk68k/libc68k.o $(BUILD)/m68k/sdk68k/files68k.o \
          $(BUILD)/sdk68k/glue.o

define m68k_app
$(BUILD)/apps68k/$(1): $(patsubst %.c,$(BUILD)/m68k/%.o,$(2)) $(M68K_RT) $(3) tools/link68k.py tools/icons.py
	@mkdir -p $$(@D)
	python3 tools/link68k.py $$@ $(3) $(M68K_RT) $(patsubst %.c,$(BUILD)/m68k/%.o,$(2))

ifeq ($(M68K_OK),yes)
M68K_APPS += $(BUILD)/apps68k/$(1)
endif
endef
