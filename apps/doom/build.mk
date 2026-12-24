# Ninefold Doom by itself, from its source package ("Source code.zip"),
# without the rest of Ninefold. It wants clang, ld.lld and Python 3 with Pillow:
#
#     make -f apps/doom/build.mk            # build/apps/NinefoldDoom
#     scripts/fetch-doom.sh                 # then `doom` makes the Installer's package too
#     make -f apps/doom/build.mk doom
CC := clang
LD := ld.lld
HOSTCC ?= cc
TARGET := --target=aarch64-none-elf
BUILD := build
all: build/apps/NinefoldDoom
include sdk/app.mk
include apps/doom/doom.mk
