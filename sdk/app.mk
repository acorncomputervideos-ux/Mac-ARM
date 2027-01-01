# Building a native Ninefold application (included by the top Makefile;
# docs/NATIVE.md).
#
#   $(call nf_app,NAME,SOURCES,RESOURCES_SCRIPT)
#
# makes $(BUILD)/apps/NAME (the program: a position-independent AArch64
# ELF image, the file's data fork) and $(BUILD)/apps/._NAME (its Finder
# info and resource fork, from RESOURCES_SCRIPT, a Python file run by
# tools/mkapp.py), ready to copy to a card.

# A Ptr is an address in guest memory, not a C pointer: G() and Gn() make
# one of it, and a cast in their place is an error (it wrote over the screen).
NF_CFLAGS := $(TARGET) -mcpu=cortex-a72 -std=c11 -O2 -g \
             -ffreestanding -fno-builtin -nostdlib -fno-stack-protector \
             -fPIE -fvisibility=hidden -mgeneral-regs-only \
             -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
             -Werror=int-to-pointer-cast \
             -Isdk -Isrc/include -Isrc -I.
NF_LDFLAGS := -nostdlib -pie --no-dynamic-linker -z norelro -z max-page-size=4096 \
              -e _start --gc-sections --hash-style=sysv

$(BUILD)/sdk/crt.o: sdk/crt.c sdk/ninefold.h src/toolbox/nfabi.h
	@mkdir -p $(@D)
	$(CC) $(NF_CFLAGS) -ffunction-sections -fdata-sections -c $< -o $@

$(BUILD)/sdk/stubs.o: sdk/stubs.S src/toolbox/nfapi.h
	@mkdir -p $(@D)
	$(CC) $(TARGET) -mcpu=cortex-a72 -Isrc -c $< -o $@

# A fourth argument names more objects to link in.
define nf_app
$(BUILD)/apps/$(1).elf: $(2) $(4) $(BUILD)/sdk/crt.o $(BUILD)/sdk/stubs.o sdk/ninefold.h
	@mkdir -p $$(@D)
	$$(CC) $$(NF_CFLAGS) -ffunction-sections -fdata-sections -c $(2) -o $$(@:.elf=.o)
	$$(LD) $$(NF_LDFLAGS) $(BUILD)/sdk/crt.o $$(@:.elf=.o) $(4) $(BUILD)/sdk/stubs.o -o $$@

$(BUILD)/apps/$(1): $(BUILD)/apps/$(1).elf $(3) tools/mkapp.py tools/icons.py
	python3 tools/mkapp.py $(BUILD)/apps/$(1).elf $(3) $$@

NF_APPS += $(BUILD)/apps/$(1)
endef
