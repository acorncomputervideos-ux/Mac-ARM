# Ninefold - bare-metal Mac OS 9-style environment for Raspberry Pi 400
#
#   make            build build/kernel8.img
#   make run        boot it in QEMU (raspi4b if available, else raspi3b)
#   make install SDCARD=/Volumes/NINEBOOT   copy boot files to a FAT32 SD card
#   make send PORT=/dev/cu.usbserial-XXXX   load a new build over serial
#
# Toolchain: LLVM (clang + ld.lld + llvm-objcopy).
#   macOS:  brew install llvm lld qemu
#   Linux:  apt install clang lld llvm qemu-system-arm

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  # Apple's Xcode clang has no ld.lld / llvm-objcopy; use Homebrew's.
  LLVM_PREFIX ?= $(shell brew --prefix llvm 2>/dev/null)
  LLD_PREFIX  ?= $(shell brew --prefix lld 2>/dev/null)
  ifneq ($(LLVM_PREFIX),)
    LLVM_BIN := $(LLVM_PREFIX)/bin/
  endif
  ifneq ($(LLD_PREFIX),)
    LLD_BIN := $(LLD_PREFIX)/bin/
  endif
endif

CC      := $(LLVM_BIN)clang
LD      := $(or $(LLD_BIN),$(LLVM_BIN))ld.lld
OBJCOPY := $(LLVM_BIN)llvm-objcopy
OBJDUMP := $(LLVM_BIN)llvm-objdump

BUILD   := build
TARGET  := --target=aarch64-none-elf

# Serial loader: how long each boot waits for tools/sendkernel.py (0 = off).
LOADER_WAIT_MS ?= 200

# Framebuffer size requested from the firmware.
FB_WIDTH  ?= 1024
FB_HEIGHT ?= 768

# -mstrict-align / -mgeneral-regs-only: with the MMU off every data access
# is Device memory, so unaligned or SIMD accesses would fault.
CFLAGS  := $(TARGET) -mcpu=cortex-a72 -std=c11 -O2 -g \
           -ffreestanding -fno-builtin -nostdlib -fno-stack-protector \
           -fno-pic -mstrict-align -mgeneral-regs-only \
           -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
           -Isrc/include -Isrc \
           -DFB_WIDTH=$(FB_WIDTH) -DFB_HEIGHT=$(FB_HEIGHT) -DLOADER_WAIT_MS=$(LOADER_WAIT_MS) $(EXTRA)
ASFLAGS := $(TARGET) -mcpu=cortex-a72 -Isrc/include -DROM_RSRC='"$(BUILD)/ROM.rsrc"'
LDFLAGS := -nostdlib -T src/arch/aarch64/link.ld --gc-sections

SRCS_S := $(wildcard src/arch/aarch64/*.S src/toolbox/*.S)
SRCS_C := $(wildcard src/net/*.c src/kernel/*.c src/drivers/*.c src/gfx/*.c src/ui/*.c src/toolbox/*.c src/m68k/*.c src/mac68k/*.c src/sane/*.c src/ppc/*.c src/bluetooth/*.c) src/media/inflate.c src/media/mp3.c src/media/speech.c src/media/zip.c
OBJS   := $(SRCS_S:%.S=$(BUILD)/%.o) $(SRCS_C:%.c=$(BUILD)/%.o)
DEPS   := $(OBJS:.o=.d)

.PHONY: publish publish-system package update test-needs all clean run run-headless install disasm test sdimage send test-usb test-net test-ppcjit test-m68kjit

.DEFAULT_GOAL := all
include sdk/app.mk
include apps/doom/doom.mk
$(eval $(call nf_app,Sketch,apps/sketch/sketch.c,apps/sketch/resources.py))
$(eval $(call nf_app,Notes,apps/notes/notes.c,apps/notes/resources.py))
$(eval $(call nf_app,Mugshot,apps/mugshot/mugshot.c,apps/mugshot/resources.py))
$(BUILD)/apps/Mugshot: apps/mugshot/parts.dat
$(eval $(call nf_app,Sonar,apps/sonar/sonar.c,apps/sonar/resources.py))
$(eval $(call nf_app,Waddlers,apps/waddlers/waddlers.c,apps/waddlers/resources.py))
# programs built on apps/common (0.80)
$(eval $(call nf_app,PartyLine,apps/partyline/partyline.c,apps/partyline/resources.py))
$(BUILD)/apps/PartyLine.elf: apps/partyline/irc.h apps/letterbox/mime.h apps/common/edit.h apps/common/letters.h apps/common/weblink.h
$(eval $(call nf_app,PaperRound,apps/paperround/paperround.c,apps/paperround/resources.py))
$(BUILD)/apps/PaperRound.elf: apps/paperround/feed.h apps/common/app.h apps/common/canvas.h apps/common/letters.h apps/browser/core.c apps/browser/style.c apps/browser/cookies.c apps/browser/core.h apps/browser/fetch.h
$(eval $(call nf_app,Radio,apps/radio/radio.c,apps/radio/resources.py))
$(BUILD)/apps/Radio.elf: apps/radio/deck.h apps/radio/show.h apps/radio/script.gen.h src/media/mp3.c src/media/mp3.h apps/radio/audio/voice.bin
$(BUILD)/apps/Radio: $(wildcard apps/radio/audio/*)
# the Fleapit's decoders run on the other cores, with the floating-point unit and NEON (docs/FLEAPIT.md)
$(BUILD)/fleapit/%.o: apps/fleapit/%.c $(wildcard apps/fleapit/*.h) src/media/mp3.h sdk/ninefold.h
	@mkdir -p $(@D)
	$(CC) $(filter-out -mgeneral-regs-only,$(NF_CFLAGS)) -O3 -fno-math-errno -Wno-missing-braces -ffunction-sections -fdata-sections -c $< -o $@
# (but the reel is the program's own)
$(BUILD)/fleapit/reel.o: apps/fleapit/reel.c apps/fleapit/reel.h sdk/ninefold.h
	@mkdir -p $(@D)
	$(CC) $(NF_CFLAGS) -ffunction-sections -fdata-sections -c $< -o $@
$(eval $(call nf_app,Fleapit,apps/fleapit/film.c,apps/fleapit/resources.py,$(addprefix $(BUILD)/fleapit/,reel.o hands.o h264.o aac.o)))
$(BUILD)/apps/Fleapit.elf: $(wildcard apps/fleapit/*.h) src/media/mp3.c src/media/mp3.h apps/common/playing.h apps/common/letters.h
$(eval $(call nf_app,Earshot,apps/earshot/earshot.c,apps/earshot/resources.py))
$(BUILD)/apps/Earshot.elf: apps/earshot/pod.h apps/earshot/play.h apps/paperround/feed.h apps/common/app.h apps/common/canvas.h apps/common/letters.h apps/common/weblink.h apps/browser/core.c apps/browser/cookies.c apps/browser/core.h apps/browser/fetch.h src/media/mp3.c src/media/mp3.h
$(eval $(call nf_app,Chess,apps/chess/chess.c,apps/chess/resources.py))
$(BUILD)/apps/Chess.elf: apps/chess/engine.h apps/chess/book.h apps/chess/pieces.h
$(eval $(call nf_app,Paintbox,apps/paintbox/paintbox.c,apps/paintbox/resources.py))
$(BUILD)/apps/Paintbox.elf: apps/paintbox/core.h
$(eval $(call nf_app,Foolscap,apps/foolscap/foolscap.c,apps/foolscap/resources.py))
$(BUILD)/apps/Foolscap.elf: apps/common/spelling.h apps/foolscap/doc.h apps/foolscap/shots.h apps/foolscap/shotview.h apps/common/letters.h src/toolbox/agenda.h
$(eval $(call nf_app,Galley,apps/galley/galley.c,apps/galley/resources.py))
$(BUILD)/apps/Galley.elf: apps/galley/outline.h apps/galley/names.h apps/galley/pdf.h apps/galley/page.h apps/common/letters.h src/media/inflate.c
$(BUILD)/apps/Galley: $(wildcard third_party/fonts/ninefold-outline-*.ttf)
$(eval $(call nf_app,Oompah,apps/oompah/oompah.c,apps/oompah/resources.py))
$(BUILD)/apps/Oompah.elf: apps/oompah/tune.h apps/oompah/synth.h apps/oompah/band.h
$(eval $(call nf_app,Nimby,apps/nimby/nimby.c,apps/nimby/resources.py))
$(BUILD)/apps/Nimby.elf: apps/nimby/city.h apps/nimby/view.h
$(BUILD)/apps/Nimby: apps/nimby/art.py $(wildcard art/towns/*.nim)
$(eval $(call nf_app,Dunfermline,apps/dunfermline/dunfermline.c,apps/dunfermline/resources.py))
$(BUILD)/apps/Dunfermline.elf: $(wildcard apps/dunfermline/*.h) src/media/inflate.c
$(BUILD)/apps/Dunfermline: apps/dunfermline/art.py apps/dunfermline/data.py $(wildcard art/football/*.txt) $(wildcard art/football/scenes/*.png) art/football/men.bin $(wildcard third_party/fonts/ninefold-grotesque-*b.bdf)
$(eval $(call nf_app,Tessel,apps/tessel/tessel.c,apps/tessel/resources.py))
$(BUILD)/apps/Tessel.elf: apps/tessel/play.h apps/tessel/parlour.h apps/tessel/extras.h apps/tessel/people.h apps/tessel/voice.h apps/tessel/cat.h
$(eval $(call nf_app,Sleeper,apps/sleeper/sleeper.c,apps/sleeper/resources.py))
$(BUILD)/apps/Sleeper.elf: apps/tessel/tessel.c apps/tessel/play.h apps/tessel/voice.h apps/tessel/cat.h $(wildcard apps/sleeper/*.h)
$(BUILD)/apps/Sleeper: $(wildcard apps/sleeper/*.py) apps/sleeper/story.txt $(wildcard apps/tessel/*.py) third_party/fonts/ninefold-pixel-12.bdf
$(BUILD)/apps/Tessel: $(wildcard apps/tessel/*.py) $(wildcard apps/tessel/*.txt) third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,Ledger,apps/ledger/ledger.c,apps/ledger/resources.py))
$(BUILD)/apps/Ledger.elf: apps/ledger/sheet.h apps/common/letters.h
$(eval $(call nf_app,Letterbox,apps/letterbox/letterbox.c,apps/letterbox/resources.py))
$(BUILD)/apps/Letterbox.elf: apps/common/spelling.h apps/letterbox/mime.h apps/letterbox/post.h apps/letterbox/sheet.h apps/common/letters.h apps/common/weblink.h
$(eval $(call nf_app,Patience,apps/patience/patience.c,apps/patience/resources.py))
$(eval $(call nf_app,Parrot,apps/parrot/parrot.c,apps/parrot/resources.py))
$(eval $(call nf_app,Lightbox,apps/lightbox/lightbox.c,apps/lightbox/resources.py))
$(eval $(call nf_app,Daybook,apps/daybook/daybook.c,apps/daybook/resources.py))
$(eval $(call nf_app,Gauges,apps/gauges/gauges.c,apps/gauges/resources.py))
$(eval $(call nf_app,Stuck,apps/stuck/stuck.c,apps/stuck/resources.py))
$(eval $(call nf_app,Unpacker,apps/unpacker/unpacker.c,apps/unpacker/resources.py))
$(eval $(call nf_app,Installer,apps/installer/installer.c,apps/installer/resources.py))
$(eval $(call nf_app,PressRoom,apps/pressroom/pressroom.c,apps/pressroom/resources.py))
$(BUILD)/apps/PressRoom.elf: apps/pressroom/ipp.h apps/galley/outline.h apps/galley/names.h apps/galley/pdf.h apps/galley/page.h apps/common/letters.h src/media/inflate.c
$(BUILD)/apps/PressRoom: $(wildcard third_party/fonts/ninefold-outline-*.ttf)
$(eval $(call nf_app,SafetyNet,apps/safetynet/safetynet.c,apps/safetynet/resources.py))
$(eval $(call nf_app,CornerShop,apps/shop/shop.c,apps/shop/resources.py))
$(BUILD)/apps/CornerShop.elf: apps/shop/shelf.h src/net/crypto.c apps/browser/core.c apps/browser/style.c apps/browser/cookies.c apps/browser/core.h apps/browser/fetch.h
$(BUILD)/apps/CornerShop: apps/shop/front.py tools/edwin.py third_party/fonts/ninefold-outline-serif-bold.ttf
$(eval $(call nf_app,CornerPocket,apps/cue/pocket.c,apps/cue/pocket_res.py))
$(eval $(call nf_app,GreenBaize,apps/cue/baize.c,apps/cue/baize_res.py))
$(BUILD)/apps/CornerPocket.elf $(BUILD)/apps/GreenBaize.elf: $(wildcard apps/cue/*.h) apps/common/app.h apps/common/canvas.h
$(BUILD)/apps/CornerPocket $(BUILD)/apps/GreenBaize: apps/cue/cueres.py
$(eval $(call nf_app,NightFair,apps/nightfair/nightfair.c,apps/nightfair/resources.py))
$(eval $(call nf_app,PaperWings,apps/paperwings/paperwings.c,apps/paperwings/resources.py))
$(eval $(call nf_app,KnickKnacks,apps/knickknacks/knickknacks.c,apps/knickknacks/resources.py))
$(BUILD)/apps/KnickKnacks.elf: apps/knickknacks/toys.h apps/knickknacks/shelf.h
$(eval $(call nf_app,QuizNight,apps/quiznight/quiznight.c,apps/quiznight/resources.py))
$(BUILD)/apps/QuizNight.elf: $(wildcard apps/quiznight/*.h) apps/common/small.h src/ui/edwin.h
$(BUILD)/apps/QuizNight: apps/quiznight/questions.txt apps/quiznight/art.py apps/common/pen.py third_party/fonts/ninefold-pixel-12.bdf apps/common/jingles.py
$(eval $(call nf_app,RouteOne,apps/routeone/routeone.c,apps/routeone/resources.py))
$(BUILD)/apps/RouteOne.elf: $(wildcard apps/routeone/*.h) apps/common/small.h apps/vector/player.h src/media/inflate.c src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/RouteOne: $(wildcard apps/routeone/*.py) $(wildcard apps/routeone/music/*.mp3 apps/routeone/voice/*.mp3 apps/routeone/songs/*.mp3) apps/routeone/edition.h apps/common/wordmark.py apps/common/pen.py
$(eval $(call nf_app,SundayRun,apps/sundayrun/sundayrun.c,apps/sundayrun/resources.py))
$(BUILD)/apps/SundayRun.elf: $(wildcard apps/sundayrun/*.h) apps/vector/player.h src/media/inflate.c src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/SundayRun: $(wildcard apps/sundayrun/*.py) $(wildcard apps/sundayrun/music/*.mp3) apps/sundayrun/edition.h apps/common/eightbit.py apps/common/wordmark.py
$(eval $(call nf_app,NoFault,apps/nofault/nofault.c,apps/nofault/resources.py))
$(BUILD)/apps/NoFault.elf: $(wildcard apps/nofault/*.h) apps/vector/player.h src/media/inflate.c src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/NoFault: $(wildcard apps/nofault/*.py) $(wildcard apps/nofault/music/*.mp3) apps/nofault/edition.h
$(eval $(call nf_app,Tall,apps/tall/tall.c,apps/tall/resources.py))
$(BUILD)/apps/Tall.elf: $(wildcard apps/tall/*.h) apps/vector/player.h src/media/inflate.c src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/Tall: $(wildcard apps/tall/*.py) $(wildcard apps/tall/music/*.mp3) apps/tall/edition.h art/tall/pics.bin
$(eval $(call nf_app,Bedpan,apps/bedpan/bedpan.c,apps/bedpan/resources.py))
$(BUILD)/apps/Bedpan.elf: $(wildcard apps/bedpan/*.h) apps/vector/player.h src/media/inflate.c src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/Bedpan: $(wildcard apps/bedpan/*.py) $(wildcard apps/bedpan/music/*.mp3) apps/bedpan/edition.h art/bedpan/pics.bin
$(eval $(call nf_app,Skirting,apps/skirting/skirting.c,apps/skirting/resources.py))
$(BUILD)/apps/Skirting.elf: $(wildcard apps/skirting/*.h) apps/common/small.h src/media/inflate.c
$(BUILD)/apps/Skirting: $(wildcard apps/skirting/*.py) apps/common/pen.py apps/tessel/music.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,NightOut,apps/nightout/nightout.c,apps/nightout/resources.py))
$(BUILD)/apps/NightOut.elf: $(wildcard apps/nightout/*.h) apps/common/small.h
$(BUILD)/apps/NightOut: $(wildcard apps/nightout/*.py) apps/common/pen.py apps/tessel/music.py tools/edwin.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,Innocent,apps/innocent/innocent.c,apps/innocent/resources.py))
$(BUILD)/apps/Innocent.elf: $(wildcard apps/innocent/*.h) src/media/inflate.c
$(BUILD)/apps/Innocent: $(wildcard apps/innocent/*.py) apps/common/pen.py apps/tessel/music.py tools/edwin.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,NightOut3D,apps/nightout3d/nightout3d.c,apps/nightout3d/resources.py))
$(BUILD)/apps/NightOut3D.elf: $(wildcard apps/nightout3d/*.h) apps/common/solid.h apps/common/sines.h
$(BUILD)/apps/NightOut3D: apps/nightout3d/levels.py apps/nightout/resources.py apps/nightout/music.py apps/tessel/music.py
$(eval $(call nf_app,Engaged,apps/engaged/engaged.c,apps/engaged/resources.py))
$(BUILD)/apps/Engaged.elf: $(wildcard apps/engaged/*.h) apps/common/small.h
$(BUILD)/apps/Engaged: $(wildcard apps/engaged/*.py) apps/common/pen.py apps/tessel/music.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,Tennis,apps/tennis/tennis.c,apps/tennis/resources.py))
$(BUILD)/apps/Tennis.elf: $(wildcard apps/tennis/*.h) apps/common/small.h
$(BUILD)/apps/Tennis: $(wildcard apps/tennis/*.py) apps/common/pen.py apps/tessel/music.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,VectorBook,apps/vectorbook/vectorbook.c,apps/vectorbook/resources.py))
$(BUILD)/apps/VectorBook: $(wildcard apps/vectorbook/pages/*.jpg)
$(eval $(call nf_app,Vector,apps/vector/vector.c,apps/vector/resources.py))
$(BUILD)/apps/Vector.elf: $(wildcard apps/vector/*.h) apps/common/small.h src/media/mp3.c src/media/mp3.h src/media/mp3tab.h
$(BUILD)/apps/Vector: $(wildcard apps/vector/*.py) $(wildcard apps/vector/music/*.mp3) apps/vector/demo.bin apps/vector/film.bin apps/common/pen.py apps/tessel/music.py
$(eval $(call nf_app,SquareGo,apps/squarego/squarego.c,apps/squarego/resources.py))
$(BUILD)/apps/SquareGo.elf: $(wildcard apps/squarego/*.h) apps/common/small.h
$(BUILD)/apps/SquareGo: $(wildcard apps/squarego/*.py) apps/tennis/resources.py apps/common/pen.py apps/tessel/music.py third_party/fonts/ninefold-pixel-12.bdf
$(eval $(call nf_app,Slime,apps/slime/slime.c,apps/slime/resources.py))
$(BUILD)/apps/Slime.elf: $(wildcard apps/slime/*.h) apps/common/small.h
$(BUILD)/apps/Slime: $(wildcard apps/slime/*.py) apps/common/pen.py apps/tessel/music.py third_party/fonts/ninefold-pixel-12.bdf
# the names of the games, and the line that says whose they are
$(foreach a,NightOut Tennis SquareGo Slime QuizNight Skirting Innocent Nimby NightOut3D PaperWings CornerPocket GreenBaize,$(BUILD)/apps/$(a)): apps/common/wordmark.py apps/common/pen.py
$(foreach a,Nimby Dunfermline Tessel Sleeper,$(BUILD)/apps/$(a).elf): apps/common/owner.gen.h
$(foreach a,NightOut3D PaperWings CornerPocket GreenBaize,$(BUILD)/apps/$(a).elf): apps/common/nameplate.h
$(eval $(call nf_app,Fence,apps/fence/fence.c,apps/fence/resources.py))
$(eval $(call nf_app,PocketPost,apps/pocketpost/pocketpost.c,apps/pocketpost/resources.py))
$(BUILD)/apps/PocketPost.elf: apps/pocketpost/web.h src/ui/qr.c src/ui/qr.h src/kernel/macroman.c
$(BUILD)/apps/PocketPost: apps/pocketpost/page.html apps/pocketpost/icon.png
$(BUILD)/apps/Fence.elf: apps/fence/link.h apps/fence/street.h apps/common/together.h src/net/crypto.c
$(foreach a,Tennis SquareGo Skirting Chess,$(BUILD)/apps/$(a).elf): apps/common/together.h apps/common/sidebyside.h src/net/crypto.c
$(eval $(call nf_app,GamesRoom,apps/gamesroom/gamesroom.c,apps/gamesroom/resources.py))
$(BUILD)/apps/GamesRoom.elf: apps/common/trophies.h
$(BUILD)/apps/GamesRoom: $(wildcard apps/gamesroom/covers/*) apps/common/trophies.h
$(eval $(call nf_app,NineGreens,apps/ninegreens/ninegreens.c,apps/ninegreens/resources.py))
$(eval $(call nf_app,LostCluster,apps/lostcluster/lostcluster.c,apps/lostcluster/resources.py))
$(eval $(call nf_app,TinCans,apps/tincans/tincans.c,apps/tincans/resources.py))
$(eval $(call nf_app,Flipside,apps/flipside/flipside.c,apps/flipside/resources.py))
$(eval $(call nf_app,Magpie,apps/magpie/magpie.c,apps/magpie/resources.py))
$(eval $(call nf_app,Shoebox,apps/shoebox/shoebox.c,apps/shoebox/resources.py))
$(eval $(call nf_app,Tinker,apps/tinker/tinker.c,apps/tinker/resources.py))
$(BUILD)/apps/Tinker.elf: $(wildcard apps/tinker/*.c apps/tinker/*.h) apps/common/words.h apps/common/edit.h apps/common/letters.h apps/browser/core.c apps/browser/core.h apps/browser/fetch.h
$(BUILD)/apps/Tinker: apps/common/jingles.py tools/tinkerings.py
$(BUILD)/apps/Shoebox: apps/common/jingles.py
# programs whose names on the card have a space
TITLE_Radio := Ninefold Radio
TITLE_NightFair := Night Fair
TITLE_Dunfermline := Dunfermline Manager
TITLE_Tessel := Death Keeps Time
TITLE_Sleeper := Death Takes the Sleeper
TITLE_PaperWings := Paper Wings
TITLE_PartyLine := Party Line
TITLE_PaperRound := Paper Round
TITLE_CornerPocket := Corner Pocket
TITLE_GreenBaize := Green Baize
TITLE_PressRoom := Press Room
TITLE_SafetyNet := Safety Net
TITLE_CornerShop := Corner Shop
TITLE_WebBrowser := Ninefold Navigator
TITLE_KnickKnacks := Knick-Knacks
TITLE_QuizNight := Quiz Night
TITLE_RouteOne := Route One
TITLE_SundayRun := The Sunday Run
TITLE_NoFault := No Fault Found
TITLE_Bedpan := Bedpan Alley
TITLE_Tall := Must Be This Tall
TITLE_Skirting := Skirting Board Grand Prix
TITLE_Innocent := It Was Like That
TITLE_NightOut := Edwin's Night Out
TITLE_NightOut3D := Edwin's Night Out 3D
TITLE_Engaged := Engaged Tone
TITLE_Tennis := New Balls Please
TITLE_SquareGo := Square Go
TITLE_Vector := VECTOR
TITLE_VectorBook := VECTOR Booklet
TITLE_Slime := Slime and Punishment
TITLE_GamesRoom := Games Room
TITLE_Fence := Over the Fence
TITLE_PocketPost := Pocket Post
TITLE_NineGreens := Nine Greens
TITLE_LostCluster := Lost Cluster
TITLE_TinCans := Tin Cans
# Where a program goes on the card: those written to try one part of the
# system each have a folder of their own
TEST_FOLDER := Applications/Test Programs
folder = $(if $(filter $(R68_APPS) $(BUILD)/apps68k/Hello68k %/Hello68k %/Stuck,$(1)),$(TEST_FOLDER),Applications)
title = $(or $(TITLE_$(notdir $(1))),$(notdir $(1)))
COMMON_APPS := Fleapit Fence PocketPost GamesRoom Radio Earshot PressRoom SafetyNet Vector VectorBook SquareGo Innocent NightOut3D Engaged Tennis Slime QuizNight Sleeper RouteOne SundayRun NoFault Bedpan Tall Skirting NightOut KnickKnacks CornerShop PartyLine PaperRound Magpie Flipside Tessel Dunfermline Nimby Oompah Galley Foolscap Ledger PaperWings Letterbox Chess Paintbox Patience Parrot Lightbox Daybook Gauges Stuck Unpacker NightFair NineGreens LostCluster TinCans Shoebox Tinker Installer
$(BUILD)/apps/Shoebox.elf: apps/shoebox/core.c apps/shoebox/core.h apps/shoebox/script.c apps/shoebox/art.h apps/common/words.h apps/common/edit.h
$(BUILD)/apps/Daybook.elf: src/toolbox/agenda.h
$(BUILD)/apps/LostCluster.elf: apps/lostcluster/story.h
$(BUILD)/apps/TinCans.elf: apps/tincans/talk.h apps/tincans/wire.h apps/tincans/friends.h apps/common/letters.h
$(BUILD)/apps/PaperWings.elf: apps/paperwings/fly.h apps/common/solid.h apps/common/sines.h
$(BUILD)/apps/NineGreens.elf: apps/ninegreens/course.h apps/common/phys.h
$(BUILD)/apps/NightFair.elf: apps/nightfair/table.h apps/nightfair/pix.h apps/nightfair/paint.h apps/common/phys.h
$(COMMON_APPS:%=$(BUILD)/apps/%.elf): apps/common/app.h apps/common/canvas.h
$(COMMON_APPS:%=$(BUILD)/apps/%): apps/common/appres.py tools/sounds.py
$(BUILD)/apps/Patience.elf: apps/patience/cards.h
# built as WebBrowser (make and spaces don't mix); on the card it is "Ninefold Navigator"
# its JavaScript is compiled apart, with the floating-point unit (docs/BROWSER.md)
JS_SRC := $(addprefix apps/browser/,js.c js.h jscore.c jsparse.c jsrun.c jsre.c jslib.c jslib2.c jsnum.c jsnum.h live.c live.h dom.c)
$(BUILD)/browser/jsprelude.h: apps/browser/jslib.js tools/jsprelude.py
	@mkdir -p $(@D)
	python3 tools/jsprelude.py $< $@
$(BUILD)/browser/livelib.h: apps/browser/live.js tools/jsprelude.py
	@mkdir -p $(@D)
	python3 tools/jsprelude.py $< $@ livelib
$(BUILD)/browser/%.o: apps/browser/%.c $(JS_SRC) $(BUILD)/browser/jsprelude.h $(BUILD)/browser/livelib.h sdk/ninefold.h
	$(CC) $(filter-out -mgeneral-regs-only,$(NF_CFLAGS)) -fno-math-errno -ffp-contract=off -I$(BUILD)/browser -ffunction-sections -fdata-sections -c $< -o $@
$(eval $(call nf_app,WebBrowser,apps/browser/browser.c,apps/browser/resources.py,$(BUILD)/browser/live.o $(BUILD)/browser/jsnum.o))
$(BUILD)/apps/WebBrowser: $(wildcard art/browser/*)
$(BUILD)/apps/WebBrowser.elf: apps/browser/core.c apps/browser/style.c apps/browser/cookies.c apps/browser/core.h apps/browser/fetch.h apps/browser/alive.h apps/browser/live.h
$(eval $(call nf_app,Jukebox,apps/jukebox/jukebox.c,apps/jukebox/resources.py))
$(BUILD)/apps/Flipside.elf: $(wildcard apps/flipside/*.h) src/kernel/macroman.c src/media/inflate.c
$(BUILD)/apps/Magpie.elf: $(wildcard apps/magpie/*.h) src/kernel/macroman.c
$(BUILD)/apps/Jukebox.elf: apps/jukebox/chrome.h apps/jukebox/meta.c apps/jukebox/visuals.c apps/browser/core.c apps/browser/style.c apps/browser/core.h src/media/mp3.c src/media/mp3.h src/media/mp3tab.h src/kernel/macroman.c
# The Indigo menu items (apps/da): on the card in ninefold/Indigo Menu Items,
# by the names they show (BUILD-name:card-name, a ':' for each space)
DA_ITEMS := NotePad:Note:Pad Calculator:Calculator Puzzle:Puzzle KeyCaps:Key:Caps Stickies:Stickies Scrapbook:Scrapbook
$(foreach d,$(DA_ITEMS),$(eval $(call nf_app,$(word 1,$(subst :, ,$(d))),apps/da/$(shell echo $(word 1,$(subst :, ,$(d))) | tr A-Z a-z).c,apps/da/$(shell echo $(word 1,$(subst :, ,$(d))) | tr A-Z a-z).py)))
DA_BUILT := $(foreach d,$(DA_ITEMS),$(BUILD)/apps/$(word 1,$(subst :, ,$(d))))
$(DA_BUILT:=.elf): apps/da/da.h
$(DA_BUILT): apps/da/common.py
DA_ADDS := $(foreach d,$(DA_ITEMS),--add "$(BUILD)/apps/$(word 1,$(subst :, ,$(d)))=ninefold/Indigo Menu Items/$(subst :, ,$(patsubst $(word 1,$(subst :, ,$(d))):%,%,$(d)))" --add "$(BUILD)/apps/._$(word 1,$(subst :, ,$(d)))=ninefold/Indigo Menu Items/._$(subst :, ,$(patsubst $(word 1,$(subst :, ,$(d))):%,%,$(d)))")
include sdk68k/app68k.mk
include apps68k/retro68/retro68.mk
$(eval $(call m68k_app,Hello68k,apps68k/hello/hello.c,apps68k/hello/resources.py))
$(eval $(call m68k_app,Jotter,apps68k/jotter/jotter.c,apps68k/jotter/resources.py))

all: $(BUILD)/kernel8.img $(BUILD)/System.rsrc $(NF_APPS) $(M68K_APPS) $(R68_APPS) $(R68_DAS) $(PPC_APPS) $(PPC_LIBS)

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -MMD -c $< -o $@

# SVG drawings are made with the floating-point unit, on the programs' thread only (src/gfx/svg.h)
$(BUILD)/src/gfx/svg.o: CFLAGS := $(filter-out -mgeneral-regs-only,$(CFLAGS)) -fno-math-errno -ffp-contract=off
$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -ffunction-sections -fdata-sections -c $< -o $@

$(BUILD)/kernel8.elf: $(OBJS) src/arch/aarch64/link.ld
	$(LD) $(LDFLAGS) $(OBJS) -o $@

$(BUILD)/kernel8.img: $(BUILD)/kernel8.elf
	$(OBJCOPY) -O binary $< $@
	@echo "Built $@ ($$(wc -c < $@) bytes)"

# USB stack test: the real xHCI/USB/HID code on QEMU's "virt" machine with
# an emulated xHCI controller, hub, keyboard and mouse (needs qemu).
USBT_SRCS := tests/usb-virt/start.S tests/usb-virt/hal.c tests/usb-virt/main.c \
             src/drivers/xhci.c src/kernel/usb.c src/kernel/hid.c src/kernel/hidreport.c src/kernel/gamepad.c src/kernel/xpad.c src/kernel/msc.c src/kernel/kprintf.c
$(BUILD)/usb-virt/usbtest.elf: $(USBT_SRCS) tests/usb-virt/link.ld $(wildcard src/include/*.h) src/drivers/xhci.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -nostdlib -fuse-ld=lld -Wl,-T,tests/usb-virt/link.ld $(USBT_SRCS) -o $@

# The PowerPC translator (milestone 10) makes AArch64 code, so its test is
# built for AArch64 Linux and run under qemu-aarch64 (docs/PPC.md):
#   apt install gcc-aarch64-linux-gnu qemu-user-static
AARCH64_LINUX_CC ?= aarch64-linux-gnu-gcc
QEMU_AARCH64 ?= qemu-aarch64-static
PPCJIT_CASES ?= 3000
test-ppcjit:
	@mkdir -p $(BUILD)/tests
	@if command -v $(AARCH64_LINUX_CC) >/dev/null 2>&1 && command -v $(QEMU_AARCH64) >/dev/null 2>&1; then \
	  $(AARCH64_LINUX_CC) -std=c11 -O2 -Wall -Wextra -static -DHOST_TEST -D_GNU_SOURCE -Isrc/include -Isrc tests/host/test_ppcjit.c src/ppc/ppc.c src/ppc/jit.c -o $(BUILD)/tests/test_ppcjit && \
	  $(QEMU_AARCH64) $(BUILD)/tests/test_ppcjit $(PPCJIT_CASES); \
	else \
	  echo "($(AARCH64_LINUX_CC) or $(QEMU_AARCH64) not installed: PowerPC translator test skipped, see docs/PPC.md)"; \
	fi

# The 68k translator: the same, against the 68k interpreter (docs/M68K.md).
M68KJIT_CASES ?= 3000
test-m68kjit:
	@mkdir -p $(BUILD)/tests
	@if command -v $(AARCH64_LINUX_CC) >/dev/null 2>&1 && command -v $(QEMU_AARCH64) >/dev/null 2>&1; then \
	  $(AARCH64_LINUX_CC) -std=c11 -O2 -Wall -Wextra -static -DHOST_TEST -D_GNU_SOURCE -Isrc/include -Isrc tests/host/test_m68kjit.c src/m68k/m68k.c src/m68k/jit.c $(SANE_SRC) -lm -o $(BUILD)/tests/test_m68kjit && \
	  $(QEMU_AARCH64) $(BUILD)/tests/test_m68kjit $(M68KJIT_CASES); \
	else \
	  echo "($(AARCH64_LINUX_CC) or $(QEMU_AARCH64) not installed: 68k translator test skipped, see docs/M68K.md)"; \
	fi

test-usb: $(BUILD)/usb-virt/usbtest.elf
	python3 tests/usb-virt/run.py $<

# Network stack test: src/net/net.c over virtio-net on QEMU's "virt"
# machine and its user-mode network, against servers run.py starts.
NETT_SRCS := tests/usb-virt/start.S tests/usb-virt/hal.c tests/net-virt/main.c \
             src/drivers/virtio.c src/drivers/virtio_net.c src/net/net.c src/net/secure.c src/net/tls.c src/net/crypto.c src/net/roots.c src/kernel/kprintf.c
$(BUILD)/net-virt/nettest.elf: $(NETT_SRCS) tests/usb-virt/link.ld $(wildcard src/include/*.h) src/drivers/virtio.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -nostdlib -fuse-ld=lld -Wl,-T,tests/usb-virt/link.ld $(NETT_SRCS) -o $@

# File sharing over that network stack, with a card in memory.
SHART_SRCS := tests/usb-virt/start.S tests/usb-virt/hal.c tests/net-virt/share_main.c src/drivers/virtio.c src/drivers/virtio_net.c \
              src/net/net.c src/net/share.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c \
              src/kernel/macroman.c src/kernel/kprintf.c
$(BUILD)/net-virt/sharetest.elf: $(SHART_SRCS) tests/usb-virt/link.ld $(wildcard src/include/*.h) src/drivers/virtio.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DHOST_TEST -nostdlib -fuse-ld=lld -Wl,-T,tests/usb-virt/link.ld $(SHART_SRCS) -o $@

test-net: $(BUILD)/net-virt/nettest.elf $(BUILD)/net-virt/sharetest.elf
	python3 tests/net-virt/run.py $<
	python3 tools/mksdimg.py $(BUILD)/net-virt/card.img --sample > /dev/null
	python3 tests/host/test_share.py $(BUILD)/net-virt/sharetest.elf $(BUILD)/net-virt/card.img

# Send the kernel to a Pi over serial (tools/sendkernel.py), then stay on
# as a console.  make send PORT=/dev/cu.usbserial-XXXX [BAUD=921600]
send: $(BUILD)/kernel8.img
	@test -n "$(PORT)" || { echo "usage: make send PORT=/dev/cu.usbserial-XXXX [BAUD=921600]"; exit 1; }
	python3 tools/sendkernel.py $(PORT) $< $(if $(BAUD),--baud $(BAUD))

disasm: $(BUILD)/kernel8.elf
	$(OBJDUMP) -d $< | less

# Test SD card image for QEMU (SCHEME=mbr|gpt|apm). Never touches real cards.
SCHEME ?= mbr
# Built-in resources (the shell's menus and windows), linked into the kernel
$(BUILD)/ROM.rsrc: tools/sounds.py tools/mkrom.py tools/mksystem.py tools/rsrc.py tools/icons.py tools/kchr.py $(wildcard third_party/fonts/*.bdf)
	@mkdir -p $(@D)
	python3 tools/mkrom.py $@
$(BUILD)/src/toolbox/romrsrc.o: $(BUILD)/ROM.rsrc
$(BUILD)/src/toolbox/themeviews.o: art/themes/views.jpg art/themes/papers.jpg

$(BUILD)/src/toolbox/themeviews.o: art/welcome/welcome.mp3 art/icons/pack.bin
$(BUILD)/src/media/mp3.o: CFLAGS += -DMP3_NO_STRING -include src/include/kprintf.h
$(BUILD)/src/ui/welcome.o: CFLAGS += -Isdk -Iapps/common         # draws with the programs' painter

# The pictures of the themes in Appearance, drawn by the real managers: after
# a change to a theme, a control or a window's frame.
VIEWER_SRC := tests/host/theme_views.c src/ui/shadows.c src/ui/glass.c src/toolbox/controls.c src/toolbox/windows.c src/toolbox/menus.c src/toolbox/eventmgr.c
themeviews: $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	@mkdir -p $(BUILD)/tests
	$(HOSTCC) -std=gnu11 -O1 -Wall -Wextra -DSHADOWS_HOST -Isrc/include -Isrc $(VIEWER_SRC) $(TB_QD) -o $(BUILD)/tests/theme_views
	python3 tools/themeviews.py $(BUILD)/tests/theme_views $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc art/wallpapers art/themes/views.jpg
.PHONY: themeviews
# ...and of the desktop pictures: after a change to those.
paperviews:
	python3 tools/paperviews.py art/wallpapers art/themes/papers.jpg src/ui/paper_names.h
.PHONY: paperviews
# ...and the large icons of Porcelain and Nocturne: after a change to tools/icons.py.
iconpack:
	python3 tools/iconpack.py art/icons/pack.bin
.PHONY: iconpack

# System resources (fonts) for the SD card: /ninefold/System.rsrc
$(BUILD)/System.rsrc: tools/mksystem.py tools/rsrc.py $(wildcard third_party/fonts/*.bdf)
	@mkdir -p $(@D)
	python3 tools/mksystem.py $@

# The spelling checker's words, packed: /ninefold/Dictionary
$(BUILD)/Dictionary: tools/mkwords.py third_party/words/words.txt third_party/words/more.txt
	@mkdir -p $(@D)
	python3 tools/mkwords.py pack third_party/words/words.txt $@

# What Ninefold brings to a card, and an update replaces there
CARD_ADDS = --add $(BUILD)/System.rsrc=ninefold/System.rsrc --add $(BUILD)/Dictionary=ninefold/Dictionary --add third_party/words/COPYRIGHT.txt="ninefold/Dictionary Copyright.txt" --add "$(BUILD)/apps/WebBrowser=Applications/Ninefold Navigator" --add "$(BUILD)/apps/._WebBrowser=Applications/._Ninefold Navigator" $(DA_ADDS) $(foreach a,$(filter-out %/WebBrowser $(DA_BUILT),$(NF_APPS)) $(M68K_APPS) $(R68_APPS),--add $(a)="$(call folder,$(a))/$(call title,$(a))" --add $(dir $(a))._$(notdir $(a))="$(call folder,$(a))/._$(call title,$(a))") $(foreach a,$(R68_DAS),--add $(a)="ninefold/Indigo Menu Items/$(notdir $(a))" --add $(dir $(a))._$(notdir $(a))="ninefold/Indigo Menu Items/._$(notdir $(a))") $(foreach a,$(PPC_APPS) $(PPC_LIBS),--add $(a)="$(TEST_FOLDER)/PowerPC/$(notdir $(a))" --add $(dir $(a))._$(notdir $(a))="$(TEST_FOLDER)/PowerPC/._$(notdir $(a))")
$(BUILD)/sd.img: tools/mksdimg.py tools/shoeboxes.py tools/sheets.py tools/papers.py tools/proofs.py boot/config.txt art/wallpapers $(BUILD)/System.rsrc $(BUILD)/Dictionary third_party/words/COPYRIGHT.txt $(NF_APPS) $(M68K_APPS) $(R68_APPS) $(R68_DAS) $(PPC_APPS) $(PPC_LIBS)
	@mkdir -p $(BUILD)
	python3 tools/mksdimg.py $@ --size-mb 256 --scheme $(SCHEME) $(if $(filter apm,$(SCHEME)),,--card --add boot/config.txt $(CARD_ADDS))

# A file for Software Update (docs/UPDATE.md): the kernel, the System file
# and the programs, with what boot/whatsnew.txt says is new. The shops before 1.9
# take nothing over 64 MB: the radio, which is large, comes from Corner Shop only
update: $(BUILD)/kernel8.img $(BUILD)/sd.img
	python3 tools/mkupdate.py $(BUILD)/Ninefold-Update.zip --kernel $(BUILD)/kernel8.img --notes boot/whatsnew.txt --leave-out "Ninefold Radio" $(CARD_ADDS)

# One program for the Installer (docs/INSTALLER.md):
#   make package APP=Tessel VER=2.0 [NOTES=file]
# a program that comes with another, in one package
WITH_Vector := VectorBook
package: $(BUILD)/apps/$(APP) $(patsubst %,$(BUILD)/apps/%,$(WITH_$(APP)))
	python3 tools/mkpackage.py "$(BUILD)/$(call title,$(APP)) $(VER).nfapp" --name "$(call title,$(APP))" --version $(VER) $(if $(NEEDS),--needs $(NEEDS)) $(if $(NOTES),--notes $(NOTES)) --add $(BUILD)/apps/$(APP)="Applications/$(call title,$(APP))" --add $(BUILD)/apps/._$(APP)="Applications/._$(call title,$(APP))" $(foreach a,$(WITH_$(APP)),--add $(BUILD)/apps/$(a)="Applications/$(call title,$(a))" --add $(BUILD)/apps/._$(a)="Applications/._$(call title,$(a))")

# The same, onto the shelf of Corner Shop (docs/SHOP.md), the project ninefold-shop
# beside this one: once that is committed and pushed, every Pi with the shop is offered it.
#   make publish APP=Tessel VER=2.2 NOTES=file
publish: package
	python3 tools/mkshop.py --put "$(BUILD)/$(call title,$(APP)) $(VER).nfapp"
# and a new Ninefold:
publish-system: update
	python3 tools/mkshop.py --system $(BUILD)/Ninefold-Update.zip

sdimage:
	rm -f $(BUILD)/sd.img
	$(MAKE) $(BUILD)/sd.img SCHEME=$(SCHEME)

run: $(BUILD)/kernel8.img $(BUILD)/sd.img
	SDIMG=$(BUILD)/sd.img scripts/qemu.sh $<

run-headless: $(BUILD)/kernel8.img $(BUILD)/sd.img
	SDIMG=$(BUILD)/sd.img scripts/qemu.sh $< -display none

install: $(BUILD)/kernel8.img $(BUILD)/System.rsrc
	@test -n "$(SDCARD)" || { echo "usage: make install SDCARD=/Volumes/NAME"; exit 1; }
	@test -d "$(SDCARD)" || { echo "$(SDCARD) is not a mounted volume"; exit 1; }
	@test -f firmware/start4.elf || { echo "Run scripts/fetch-firmware.sh first"; exit 1; }
	cp firmware/start4.elf firmware/fixup4.dat firmware/bcm2711-rpi-400.dtb "$(SDCARD)/"
	cp boot/config.txt "$(SDCARD)/config.txt"
	cp $(BUILD)/kernel8.img "$(SDCARD)/kernel8.img"
	mkdir -p "$(SDCARD)/ninefold" && cp $(BUILD)/System.rsrc "$(SDCARD)/ninefold/System.rsrc"
	@if [ -d firmware/brcm ]; then mkdir -p "$(SDCARD)/brcm" && cp firmware/brcm/brcmfmac* firmware/brcm/*.hcd "$(SDCARD)/brcm/" && echo "Wi-Fi and Bluetooth firmware copied to brcm/"; \
	 else echo "No Wi-Fi firmware (firmware/brcm): Wi-Fi will be off. Re-run scripts/fetch-firmware.sh."; fi
	sync
	@echo "SD card ready. Eject it before removing: diskutil eject \"$(SDCARD)\""

# Host-side unit tests for portable kernel code (needs dtc).
HOSTCC ?= cc
VFS_SRC := src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c
TB_QD := src/toolbox/print.c src/toolbox/theme.c src/toolbox/fixmath.c src/toolbox/quickdraw.c src/toolbox/picture.c src/toolbox/qdshapes.c src/toolbox/region.c src/toolbox/fonts.c src/toolbox/resource.c src/toolbox/memory.c src/toolbox/utils.c src/toolbox/scrap.c src/toolbox/intl.c src/toolbox/aem.c
SANE_SRC := src/sane/xf.c src/sane/xdec.c src/sane/xelem.c src/sane/sane.c
# libquadmath, where the host compiler has it, is the reference for SANE's elementary functions
QUADMATH := $(shell echo 'int main(void){return 0;}' | $(HOSTCC) -x c - -lquadmath -o /dev/null 2>/dev/null && echo -DHAVE_QUADMATH -lquadmath)
# under another name, `make -n test` prints these lines without running them
SUBMAKE := $(MAKE)
TEST_NEEDS := $(BUILD)/System.rsrc $(BUILD)/ROM.rsrc $(BUILD)/apps/Sketch.elf $(M68K_APPS) $(R68_APPS) $(R68_DAS) $(R68_TEST_APPS) $(PPC_APPS) $(PPC_LIBS)
# tests/parallel.py runs the recipe below with its independent steps side by side
test-needs: $(TEST_NEEDS)
test: $(TEST_NEEDS)
	@mkdir -p $(BUILD)/tests
	dtc -q -I dts -O dtb -o $(BUILD)/tests/pi400-memory.dtb tests/data/pi400-memory.dts
	$(HOSTCC) -std=c11 -Wall -Isrc/include tests/host/test_fdt.c src/kernel/fdt.c -o $(BUILD)/tests/test_fdt
	$(BUILD)/tests/test_fdt $(BUILD)/tests/pi400-memory.dtb
	for s in mbr gpt apm; do python3 tools/mksdimg.py $(BUILD)/tests/sd-$$s.img --scheme $$s >/dev/null; done
	$(HOSTCC) -std=c11 -Wall -Isrc/include tests/host/test_partition.c src/kernel/partition.c -o $(BUILD)/tests/test_partition
	$(BUILD)/tests/test_partition $(BUILD)/tests/sd-mbr.img $(BUILD)/tests/sd-gpt.img $(BUILD)/tests/sd-apm.img
	@# FAT32: cut the volume out of a --sample image, run the driver test on it,
	@# then let fsck.fat and mtools (if installed) check what it wrote.
	python3 tools/mksdimg.py $(BUILD)/tests/sd-sample.img --sample >/dev/null
	dd if=$(BUILD)/tests/sd-sample.img of=$(BUILD)/tests/fat.img bs=512 skip=2048 count=96256 2>/dev/null
	$(HOSTCC) -std=c11 -Wall -Wextra -Isrc/include tests/host/test_fat.c src/kernel/fat.c -o $(BUILD)/tests/test_fat
	$(BUILD)/tests/test_fat $(BUILD)/tests/fat.img > $(BUILD)/tests/fat.log || { cat $(BUILD)/tests/fat.log; exit 1; }
	@tail -1 $(BUILD)/tests/fat.log
	@# A card whose volume grows to fill it: the power cut after every write, then fsck.fat
	rm -rf $(BUILD)/tests/grow && mkdir -p $(BUILD)/tests/grow
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_cardgrow.c src/kernel/cardgrow.c src/kernel/fat.c -o $(BUILD)/tests/grow/test_cardgrow
	sh tests/host/test_cardgrow.sh $(BUILD)/tests/grow
	@if command -v fsck.fat >/dev/null; then fsck.fat -n $(BUILD)/tests/fat.img | tail -1; \
	  else echo "(fsck.fat not installed: skipped)"; fi
	@if command -v mtype >/dev/null; then mtype -i $(BUILD)/tests/fat.img "::/Written by Ninefold.txt" | tail -c 4; echo; \
	  test "$$(mtype -i $(BUILD)/tests/fat.img '::/New Folder/Renamed, with a long name.txt' | wc -c)" = 3000 && \
	  test "$$(MTOOLS_SKIP_CHECK=1 mdir -b -i $(BUILD)/tests/fat.img '::/moved inner' | wc -l)" = 21 && \
	  test "$$(MTOOLS_SKIP_CHECK=1 mdir -b -i $(BUILD)/tests/fat.img '::/Similar' | wc -l)" = 150 && \
	  echo "mtools: moved files and folders read back" || { echo "mtools: moved files FAILED"; exit 1; }; \
	  else echo "(mtools not installed: skipped)"; fi
	@# HFS and HFS+ (read-only): images from tools/mkhfsplus.py (checked by fsck.hfsplus
	@# if installed), hfsutils and mkfs.hfsplus (if installed), then damaged copies
	rm -rf $(BUILD)/tests/hfs && python3 tests/host/mk_hfs_tests.py $(BUILD)/tests/hfs
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include tests/host/test_hfs.c src/kernel/hfs.c src/kernel/macroman.c -o $(BUILD)/tests/test_hfs
	$(BUILD)/tests/test_hfs $(BUILD)/tests/hfs > $(BUILD)/tests/hfs.log || { cat $(BUILD)/tests/hfs.log; exit 1; }
	@grep -E "overflow|damaged|hfs:" $(BUILD)/tests/hfs.log
	python3 tests/host/mk_mac_tests.py $(BUILD)/tests/vfs $(BUILD)/tests/hfs
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_vfs.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/test_vfs
	$(BUILD)/tests/test_vfs $(BUILD)/tests/vfs > $(BUILD)/tests/vfs.log || { cat $(BUILD)/tests/vfs.log; exit 1; }
	@if command -v fsck.fat >/dev/null; then fsck.fat -n $(BUILD)/tests/vfs/after.img | tail -1; fi
	@if command -v mtype >/dev/null && test -f $(BUILD)/tests/vfs/after.img; then python3 tests/host/check_copies.py $(BUILD)/tests/vfs/after.img; fi
	@# Safety Net: backups of a card changed at random, and every one looked at again
	@mkdir -p $(BUILD)/tests/backup
	$(HOSTCC) -std=gnu11 -DHOST_TEST -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_backup.c src/kernel/backup.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/backup/test_backup
	sh tests/host/backup.sh $(BUILD)/tests/backup 1 2 3
	@# Find Anything
	python3 tools/mksdimg.py $(BUILD)/tests/any.img --sample > /dev/null
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -DHOST_TEST -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_anything.c src/kernel/anything.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/test_anything
	$(BUILD)/tests/test_anything $(BUILD)/tests/any.img | grep -v '^vfs:'
	@# Trophies and best scores
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -DHOST_TEST -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_trophies.c src/kernel/trophies.c -o $(BUILD)/tests/test_trophies
	$(BUILD)/tests/test_trophies
	@# File Manager (the Mac's file calls) on a sample card with an HFS Plus image on it
	python3 tools/mksdimg.py $(BUILD)/tests/fm.img --sample > /dev/null
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -DHOST_TEST -Isrc/include -Isrc tests/host/test_filemgr.c src/toolbox/filemgr.c src/toolbox/memory.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/test_filemgr
	$(BUILD)/tests/test_filemgr $(BUILD)/tests/fm.img > $(BUILD)/tests/filemgr.log || { cat $(BUILD)/tests/filemgr.log; exit 1; }
	@tail -1 $(BUILD)/tests/filemgr.log
	@if command -v fsck.fat >/dev/null; then fsck.fat -n $(BUILD)/tests/fm.img.p1 | tail -1; fi
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_desktopdb.c src/toolbox/desktopdb.c src/toolbox/icons.c src/toolbox/resource_vfs.c src/toolbox/resource.c src/toolbox/memory.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/test_desktopdb
	$(BUILD)/tests/test_desktopdb $(BUILD)/tests/vfs
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_iconpos.c src/ui/iconpos.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/test_iconpos
	$(BUILD)/tests/test_iconpos $(BUILD)/tests/vfs | grep -v '^vfs:'
	@grep -E "damaged|vfs:|skipped" $(BUILD)/tests/vfs.log
	@# File sharing: the web server over this computer's sockets
	python3 tools/mksdimg.py $(BUILD)/tests/share.img --sample > /dev/null
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -DHOST_TEST -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/share_host.c src/net/share.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/share_host
	python3 tests/host/test_share.py $(BUILD)/tests/share_host $(BUILD)/tests/share.img
	@# Toolbox: Memory Manager
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_memory.c src/toolbox/memory.c -o $(BUILD)/tests/test_memory
	$(BUILD)/tests/test_memory
	@# Toolbox: QuickDraw regions, against a bitmap model
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_region.c src/toolbox/region.c src/toolbox/memory.c -o $(BUILD)/tests/test_region
	$(BUILD)/tests/test_region
	@# Toolbox: Resource Manager (files made with tools/rsrc.py)
	@mkdir -p $(BUILD)/tests/rsrc
	python3 tests/host/mk_rsrc_tests.py $(BUILD)/tests/rsrc
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_resource.c src/toolbox/resource.c src/toolbox/memory.c -o $(BUILD)/tests/test_resource
	$(BUILD)/tests/test_resource $(BUILD)/tests/rsrc
	python3 tests/host/check_rsrc_written.py $(BUILD)/tests/rsrc
	python3 tests/host/mk_icon_tests.py $(BUILD)/tests/icons
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_icons.c src/toolbox/icons.c src/toolbox/resource.c src/toolbox/memory.c -o $(BUILD)/tests/test_icons
	$(BUILD)/tests/test_icons $(BUILD)/tests/icons $(BUILD)/ROM.rsrc
	@# Toolbox: Font Manager, against the BDF sources of System.rsrc
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_fonts.c src/toolbox/fonts.c src/toolbox/resource.c src/toolbox/memory.c -o $(BUILD)/tests/test_fonts
	$(BUILD)/tests/test_fonts $(BUILD)/System.rsrc third_party/fonts
	@# Toolbox: QuickDraw, drawing through ports into a 32-bit pixmap
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_quickdraw.c src/toolbox/quickdraw.c src/toolbox/picture.c src/toolbox/qdshapes.c src/toolbox/region.c src/toolbox/fonts.c src/toolbox/resource.c src/toolbox/memory.c -o $(BUILD)/tests/test_quickdraw
	python3 tests/host/mk_ppat_tests.py $(BUILD)/tests/ppat
	$(BUILD)/tests/test_quickdraw $(BUILD)/System.rsrc $(BUILD)/tests/ppat/ppat.rsrc
	python3 tests/host/mk_pict_tests.py $(BUILD)/tests/pict
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_picture.c $(TB_QD) -o $(BUILD)/tests/test_picture
	$(BUILD)/tests/test_picture $(BUILD)/System.rsrc $(BUILD)/tests/pict
	@# Printing: QuickDraw pages to PDF, read back by poppler (pdfinfo, pdftoppm) where installed
	@mkdir -p $(BUILD)/tests/print
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_print.c $(TB_QD) -o $(BUILD)/tests/test_print
	$(BUILD)/tests/test_print $(BUILD)/System.rsrc $(BUILD)/tests/print
	@# PNG (screenshots, pictures) and inflate: against Pillow, both ways
	@if python3 -c 'import PIL' 2>/dev/null; then \
	  rm -rf $(BUILD)/tests/png && python3 tests/host/mk_png_tests.py $(BUILD)/tests/png && \
	  $(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_png.c src/gfx/png.c src/media/inflate.c -o $(BUILD)/tests/test_png && \
	  $(BUILD)/tests/test_png $(BUILD)/tests/png && python3 tests/host/mk_png_tests.py $(BUILD)/tests/png check; \
	else echo "(Pillow not installed: PNG test skipped)"; fi
	@# JPEG (desktop pictures): against Pillow's libjpeg, damaged files under ASan
	@if python3 -c "import PIL" 2>/dev/null; then \
	  rm -rf $(BUILD)/tests/jpeg && python3 tests/host/mk_jpeg_tests.py $(BUILD)/tests/jpeg art/wallpapers/*.jpg && \
	  $(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_jpeg.c src/gfx/jpeg.c -o $(BUILD)/tests/test_jpeg && \
	  { $(BUILD)/tests/test_jpeg $(BUILD)/tests/jpeg > $(BUILD)/tests/jpeg.log || { cat $(BUILD)/tests/jpeg.log; exit 1; }; } && \
	  tail -1 $(BUILD)/tests/jpeg.log; \
	else echo "(Pillow not installed for python3: the JPEG decoder was not tested)"; fi
	@# MP3 (Jukebox): against ffmpeg's decoder, gapless lengths, damaged files under ASan
	@if command -v ffmpeg >/dev/null && python3 -c "import numpy" 2>/dev/null; then \
	  rm -rf $(BUILD)/tests/mp3 && python3 tests/host/mk_mp3_tests.py $(BUILD)/tests/mp3 && \
	  $(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_mp3.c src/media/mp3.c -lm -o $(BUILD)/tests/test_mp3 && \
	  { $(BUILD)/tests/test_mp3 $(BUILD)/tests/mp3 40 > $(BUILD)/tests/mp3.log || { cat $(BUILD)/tests/mp3.log; exit 1; }; } && \
	  tail -1 $(BUILD)/tests/mp3.log && \
	  $(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_jukebox.c src/media/mp3.c -lm -o $(BUILD)/tests/test_jukebox && \
	  $(BUILD)/tests/test_jukebox $(BUILD)/tests/mp3/cbr128_44k_js.mp3 44100; \
	else echo "(ffmpeg or numpy missing: the MP3 decoder was not tested)"; fi
	python3 tests/host/check_pict_ours.py $(BUILD)/tests/pict
	@# GIF pictures: every frame against Pillow's, then damaged files (AddressSanitizer + UBSan)
	if python3 -c "import PIL" 2>/dev/null; then \
	  rm -rf $(BUILD)/tests/gif && python3 tests/host/mk_gif_tests.py $(BUILD)/tests/gif && \
	  $(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_gif.c src/gfx/gif.c -o $(BUILD)/tests/test_gif && \
	  $(BUILD)/tests/test_gif $(BUILD)/tests/gif; \
	else echo "(Pillow missing: the GIF decoder was not tested)"; fi
	@# WebP pictures, lossy, lossless, clear and moving, the same way
	if python3 -c "import PIL" 2>/dev/null; then \
	  rm -rf $(BUILD)/tests/webp && python3 tests/host/mk_webp_tests.py $(BUILD)/tests/webp && \
	  $(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_webp.c src/gfx/webp.c -o $(BUILD)/tests/test_webp && \
	  $(BUILD)/tests/test_webp $(BUILD)/tests/webp; \
	else echo "(Pillow missing: the WebP decoder was not tested)"; fi
	@# SVG drawings: pixels that must be what they are, then damaged ones
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_svg.c src/gfx/svg.c -o $(BUILD)/tests/test_svg && $(BUILD)/tests/test_svg
	@# The calendar file, its dates (every day from 1904 to 2039, against the C library) and reminders
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_agenda.c -o $(BUILD)/tests/test_agenda
	$(BUILD)/tests/test_agenda
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_fly.c -o $(BUILD)/tests/test_fly
	$(BUILD)/tests/test_fly
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wno-unused-function -I. tests/host/test_cue.c -lm -o $(BUILD)/tests/test_cue
	$(BUILD)/tests/test_cue
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/pretend/cue -I. -Wno-unused -Wno-unused-parameter -Wno-unknown-pragmas tests/host/test_fill.c -o $(BUILD)/tests/test_fill
	$(BUILD)/tests/test_fill
	@# No Fault Found: every fault of every computer, six hundred shops for four weeks each, and a cat on the keyboard
	python3 apps/nofault/art.py $(BUILD)/tests/nofault
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -Wno-format-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_nofault.c -lm -o $(BUILD)/tests/test_nofault
	$(BUILD)/tests/test_nofault $(BUILD)/tests/nofault
	@# Bedpan Alley: all eight hospitals run by a manager of no great brain, and a cat let loose in the office
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_bedpan.c -o $(BUILD)/tests/test_bedpan
	$(BUILD)/tests/test_bedpan 1 0 3 & a=$$!; $(BUILD)/tests/test_bedpan 1 1 3 & b=$$!; $(BUILD)/tests/test_bedpan 1 2 3 && wait $$a && wait $$b
	python3 -c "import zlib; open('$(BUILD)/tests/bedpan.pics','wb').write(zlib.decompress(open('art/bedpan/pics.bin','rb').read()))"
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -Wno-format-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/bedpan_look.c -lm -o $(BUILD)/tests/bedpan_look
	$(BUILD)/tests/bedpan_look $(BUILD)/tests/bedpan.pics $(BUILD)/tests monkey:9000
	@# Must Be This Tall: every roller coaster goes round, all eight parks are run for years, and a cat is let loose in the office
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_tall.c -o $(BUILD)/tests/test_tall
	$(BUILD)/tests/test_tall 1 0 3 & a=$$!; $(BUILD)/tests/test_tall 1 1 3 & b=$$!; $(BUILD)/tests/test_tall 1 2 3 && wait $$a && wait $$b
	python3 -c "import zlib; open('$(BUILD)/tests/tall.pics','wb').write(zlib.decompress(open('art/tall/pics.bin','rb').read()))"
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -Wno-format-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/tall_look.c -lm -o $(BUILD)/tests/tall_look
	$(BUILD)/tests/tall_look $(BUILD)/tests/tall.pics $(BUILD)/tests monkey:9000
	@# Route One: matches played by nobody, a tournament to its end, every name with room for it, and a cat on the keyboard
	python3 apps/routeone/art.py $(BUILD)/tests/routeone
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -I. tests/host/test_routeone.c -o $(BUILD)/tests/test_routeone
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_routeone_game.c -o $(BUILD)/tests/test_routeone_game
	$(BUILD)/tests/test_routeone 12 1
	$(BUILD)/tests/test_routeone_game $(BUILD)/tests/routeone 1
	python3 tests/routeone_tape.py
	@# The Sunday Run: every way home, every place against the clock, the attract mode, and a cat on the keyboard
	python3 apps/sundayrun/art.py $(BUILD)/tests/sundayrun
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -Wno-unused-variable -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_sundayrun.c -lm -o $(BUILD)/tests/test_sundayrun
	$(BUILD)/tests/test_sundayrun $(BUILD)/tests/sundayrun 0 1
	python3 apps/skirting/tracks.py $(BUILD)/tests/skirting
	python3 apps/skirting/art.py $(BUILD)/tests/skirting/art.bin $(BUILD)/tests/skirting/art.h $(BUILD)/tests/skirting
	cmp $(BUILD)/tests/skirting/art.h apps/skirting/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc -Isrc/include tests/host/test_skirting.c -o $(BUILD)/tests/test_skirting
	$(BUILD)/tests/test_skirting $(BUILD)/tests/skirting 1 4
	$(BUILD)/tests/test_skirting $(BUILD)/tests/skirting 5 8
	$(BUILD)/tests/test_skirting $(BUILD)/tests/skirting $(BUILD)/tests/skirting/art.bin
	python3 apps/nightout/levels.py $(BUILD)/tests/nightout_levels.bin
	python3 apps/nightout/art.py $(BUILD)/tests/nightout_art.bin $(BUILD)/tests/nightout_art.h
	cmp $(BUILD)/tests/nightout_art.h apps/nightout/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_nightout.c -o $(BUILD)/tests/test_nightout
	$(BUILD)/tests/test_nightout $(BUILD)/tests/nightout_levels.bin 1 5
	$(BUILD)/tests/test_nightout $(BUILD)/tests/nightout_levels.bin 6 10
	$(BUILD)/tests/test_nightout $(BUILD)/tests/nightout_levels.bin 11 15
	$(BUILD)/tests/test_nightout $(BUILD)/tests/nightout_levels.bin $(BUILD)/tests/nightout_art.bin
	mkdir -p $(BUILD)/tests/innocent
	python3 apps/innocent/art.py $(BUILD)/tests/innocent/art.bin $(BUILD)/tests/innocent/art.gen.h $(BUILD)/tests/innocent
	cmp $(BUILD)/tests/innocent/art.gen.h apps/innocent/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_innocent.c -o $(BUILD)/tests/test_innocent
	$(BUILD)/tests/test_innocent $(BUILD)/tests/innocent
	python3 apps/nightout3d/levels.py $(BUILD)/tests/nightout3d.bin $(BUILD)/tests/nightout3d_routes.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_nightout3d.c -o $(BUILD)/tests/test_nightout3d
	$(BUILD)/tests/test_nightout3d $(BUILD)/tests/nightout3d.bin $(BUILD)/tests/nightout3d_routes.bin
	python3 apps/engaged/art.py $(BUILD)/tests/engaged_art.bin $(BUILD)/tests/engaged_art.h
	cmp $(BUILD)/tests/engaged_art.h apps/engaged/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_engaged.c -o $(BUILD)/tests/test_engaged
	$(BUILD)/tests/test_engaged $(BUILD)/tests/engaged_art.bin
	python3 apps/common/wordmark.py $(BUILD)/tests/owner.h
	cmp $(BUILD)/tests/owner.h apps/common/owner.gen.h
	python3 apps/tennis/art.py $(BUILD)/tests/tennis_art.bin $(BUILD)/tests/tennis_art.h
	cmp $(BUILD)/tests/tennis_art.h apps/tennis/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_tennis.c -o $(BUILD)/tests/test_tennis
	$(BUILD)/tests/test_tennis 1
	$(BUILD)/tests/test_tennis 2
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -DTENNIS_SHOW tests/host/test_tennis.c -o $(BUILD)/tests/test_tennis_show
	$(BUILD)/tests/test_tennis_show $(BUILD)/tests/tennis_art.bin
	python3 apps/vector/art.py $(BUILD)/tests/vector_art.bin $(BUILD)/tests/vector_art.h
	cmp $(BUILD)/tests/vector_art.h apps/vector/art.gen.h
	python3 apps/vector/levels.py $(BUILD)/tests/vector.bin $(BUILD)/tests/vector_routes.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -I. tests/host/test_vector.c -o $(BUILD)/tests/test_vector
	seq 1 21 | xargs -P4 -I{} $(BUILD)/tests/test_vector $(BUILD)/tests/vector.bin $(BUILD)/tests/vector_routes.bin {} $(BUILD)/tests/vector_run{}
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_vectorgame.c -o $(BUILD)/tests/test_vectorgame
	$(BUILD)/tests/test_vectorgame $(BUILD)/tests/vector_art.bin $(BUILD)/tests/vector.bin apps/vector/demo.bin apps/vector/film.bin - $(BUILD)/tests/vector_run
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -pthread -I. tests/host/test_vectordraw.c -o $(BUILD)/tests/test_vectordraw
	for h in 0 1 3; do $(BUILD)/tests/test_vectordraw $(BUILD)/tests/vector_art.bin $(BUILD)/tests/vector.bin apps/vector/demo.bin apps/vector/film.bin $$h $(BUILD)/tests/vector_run > $(BUILD)/tests/vector_draw$$h || { cat $(BUILD)/tests/vector_draw$$h; exit 1; }; done
	cmp $(BUILD)/tests/vector_draw0 $(BUILD)/tests/vector_draw1
	cmp $(BUILD)/tests/vector_draw0 $(BUILD)/tests/vector_draw3
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc/include -Isrc tests/host/test_vectorband.c -o $(BUILD)/tests/test_vectorband
	ls apps/vector/music/*.mp3 | grep -v '[23].mp3' | xargs -P4 -n1 $(BUILD)/tests/test_vectorband
	python3 apps/squarego/art.py $(BUILD)/tests/squarego_art.bin $(BUILD)/tests/squarego_art.h
	cmp $(BUILD)/tests/squarego_art.h apps/squarego/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_squarego.c -o $(BUILD)/tests/test_squarego
	$(BUILD)/tests/test_squarego 1
	$(BUILD)/tests/test_squarego 2
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -DSQUARE_SHOW tests/host/test_squarego.c -o $(BUILD)/tests/test_squarego_show
	$(BUILD)/tests/test_squarego_show $(BUILD)/tests/squarego_art.bin
	python3 apps/slime/art.py $(BUILD)/tests/slime_art.bin $(BUILD)/tests/slime_art.h
	cmp $(BUILD)/tests/slime_art.h apps/slime/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_slime.c -o $(BUILD)/tests/test_slime
	$(BUILD)/tests/test_slime 1
	$(BUILD)/tests/test_slime 2
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -DSLIME_SHOW tests/host/test_slime.c -o $(BUILD)/tests/test_slime_show
	$(BUILD)/tests/test_slime_show $(BUILD)/tests/slime_art.bin 0 1
	$(BUILD)/tests/test_slime_show $(BUILD)/tests/slime_art.bin 2 3
	$(BUILD)/tests/test_slime_show $(BUILD)/tests/slime_art.bin 4 4
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/pretend/cue -I. -Wno-unused -Wno-unused-parameter -Wno-unknown-pragmas tests/host/test_knickknacks.c -o $(BUILD)/tests/test_knickknacks
	$(BUILD)/tests/test_knickknacks
	python3 apps/quiznight/art.py $(BUILD)/tests/quiznight_art.bin $(BUILD)/tests/quiznight_art.h
	cmp $(BUILD)/tests/quiznight_art.h apps/quiznight/art.gen.h
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/pretend/cue -I. -Wno-unused -Wno-unused-parameter -Wno-unknown-pragmas tests/host/test_quiznight.c -o $(BUILD)/tests/test_quiznight
	$(BUILD)/tests/test_quiznight
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/pretend/cue -I. -Wno-unused -Wno-unused-parameter -Wno-unknown-pragmas '-DGAME="apps/cue/pocket.c"' tests/host/test_hall.c -lm -o $(BUILD)/tests/test_pocket
	$(BUILD)/tests/test_pocket
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Itests/pretend/cue -I. -Wno-unused -Wno-unused-parameter -Wno-unknown-pragmas -DHALL '-DGAME="apps/cue/baize.c"' tests/host/test_hall.c -lm -o $(BUILD)/tests/test_baize
	$(BUILD)/tests/test_baize
	@# The 3D driver, its lists and the NF3D calls, against a pretend chip
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc/include -Isrc tests/host/test_v3d.c -lm -o $(BUILD)/tests/test_v3d
	$(BUILD)/tests/test_v3d
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_pinball.c -lm -o $(BUILD)/tests/test_pinball
	$(BUILD)/tests/test_pinball
	@# and every picture of it drawn (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/nightfair_look.c -o $(BUILD)/tests/nightfair_look
	$(BUILD)/tests/nightfair_look
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_paintbox.c -o $(BUILD)/tests/test_paintbox
	$(BUILD)/tests/test_paintbox
	@# Foolscap: its documents, the card's own, and other word processors' files
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_foolscap.c -o $(BUILD)/tests/test_foolscap
	python3 tools/papers.py $(BUILD)/tests/papers
	$(BUILD)/tests/test_foolscap $(BUILD)/tests/papers/*
	python3 tests/host/test_foolscap.py $(BUILD)/tests/test_foolscap
	@# Oompah: its players in tune, its tunes and their files
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_oompah.c -lm -o $(BUILD)/tests/test_oompah
	$(BUILD)/tests/test_oompah art/tunes/*.oom
	@# Nimby: towns grow, burn, are saved; and every panel and map is drawn
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_nimby.c -o $(BUILD)/tests/test_nimby
	$(BUILD)/tests/test_nimby
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-parentheses -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/nimby_look.c -o $(BUILD)/tests/nimby_look
	python3 apps/nimby/art.py $(BUILD)/tests/nimby.bin
	$(BUILD)/tests/nimby_look $(BUILD)/tests/nimby.bin art/towns/Edwinton.nim
	@# Dunfermline Manager: seasons played, saved, damaged; then every screen, with things pressed at random
	python3 apps/dunfermline/data.py $(BUILD)/tests/dunfermline_data.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_dunfermline.c -o $(BUILD)/tests/test_dunfermline
	$(BUILD)/tests/test_dunfermline $(BUILD)/tests/dunfermline_data.bin 4 3
	python3 apps/dunfermline/art.py $(BUILD)/tests/dunfermline.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-parentheses -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc -Isrc/include tests/host/dunfermline_look.c src/media/inflate.c -o $(BUILD)/tests/dunfermline_look
	SEED=6 PRESSES=1500 $(BUILD)/tests/dunfermline_look $(BUILD)/tests/dunfermline.bin & other=$$!; SEED=5 PRESSES=1500 $(BUILD)/tests/dunfermline_look $(BUILD)/tests/dunfermline.bin && wait $$other
	@# Death Keeps Time: every verb tried on every thing until the murderer is caught; saved, damaged, pressed at random
	python3 apps/tessel/story.py $(BUILD)/tests/tessel_story.bin
	python3 apps/tessel/art.py $(BUILD)/tests/tessel_art.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-parentheses -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_tessel.c -o $(BUILD)/tests/test_tessel
	$(BUILD)/tests/test_tessel $(BUILD)/tests/tessel_story.bin $(BUILD)/tests/tessel_art.bin 1
	$(BUILD)/tests/test_tessel $(BUILD)/tests/tessel_story.bin $(BUILD)/tests/tessel_art.bin 0
	python3 apps/sleeper/tell.py $(BUILD)/tests/sleeper_story.bin
	python3 apps/sleeper/paint.py $(BUILD)/tests/sleeper_art.bin
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-parentheses -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_sleeper.c -o $(BUILD)/tests/test_sleeper
	$(BUILD)/tests/test_sleeper $(BUILD)/tests/sleeper_story.bin $(BUILD)/tests/sleeper_art.bin 1
	@# spelling: the words, what is suggested for common slips, damaged lists
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -Isrc/include tests/host/test_wordlist.c src/toolbox/wordlist.c -o $(BUILD)/tests/test_wordlist
	python3 tools/mkwords.py pack third_party/words/words.txt $(BUILD)/tests/Dictionary
	$(BUILD)/tests/test_wordlist $(BUILD)/tests/Dictionary third_party/words/words.txt third_party/words/more.txt
	@# Galley: PDF files made here and by whatever other programs there are, against poppler's drawing, and damaged ones
	python3 tests/host/test_galley.py $(BUILD)/tests "$(HOSTCC)"
	@# Ledger: by hand, against Python's decimal numbers, and the card's own sheets
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-stringop-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_ledger.c -o $(BUILD)/tests/test_ledger
	python3 tools/sheets.py $(BUILD)/tests/sheets
	$(BUILD)/tests/test_ledger $(BUILD)/tests/sheets/*
	python3 tests/host/test_ledger.py $(BUILD)/tests/test_ledger
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -I. tests/host/test_chess.c -o $(BUILD)/tests/test_chess
	$(BUILD)/tests/test_chess
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_chess.c -o $(BUILD)/tests/test_chess_safe
	python3 tests/host/check_chess.py $(BUILD)/tests/test_chess_safe 60 5
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_golf.c -lm -o $(BUILD)/tests/test_golf
	$(BUILD)/tests/test_golf
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_story.c -o $(BUILD)/tests/test_story
	$(BUILD)/tests/test_story
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_tls.c src/net/crypto.c src/net/roots.c -o $(BUILD)/tests/test_tls
	python3 tests/host/test_tls.py $(BUILD)/tests/test_tls
	@# Over the Fence: three computers on one network, and games in step (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_fence.c -o $(BUILD)/tests/test_fence
	$(BUILD)/tests/test_fence $(BUILD)/tests/fence
	@# Pocket Post: a phone that behaves, and ones that don't (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_pocketpost.c src/kernel/macroman.c -o $(BUILD)/tests/test_pocketpost
	python3 tests/host/test_pocketpost.py $(BUILD)/tests/test_pocketpost $(BUILD)/tests/pocketpost
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_talk.c -o $(BUILD)/tests/test_talk
	python3 tests/host/test_talk.py $(BUILD)/tests/test_talk
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_wire.c src/net/tls.c src/net/crypto.c src/net/roots.c -o $(BUILD)/tests/test_wire
	python3 tests/host/test_wire.py $(BUILD)/tests/test_wire
	@# Letterbox: letters against Python's mail library, and talks with pretend mail servers (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O2 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_gfx.c -lpthread -o $(BUILD)/tests/test_gfx
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/tests/test_gfx
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_pet.c -o $(BUILD)/tests/test_pet
	$(BUILD)/tests/test_pet
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_christmas.c -o $(BUILD)/tests/test_christmas
	$(BUILD)/tests/test_christmas
	@# The Living Desktop's scene at every hour, day and weather, and what the weather service says (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_sky.c -o $(BUILD)/tests/test_sky
	$(BUILD)/tests/test_sky
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_mail.c -o $(BUILD)/tests/test_mail
	$(BUILD)/tests/test_mail
	python3 tests/host/test_mail.py $(BUILD)/tests/test_mail
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_post.c src/net/tls.c src/net/crypto.c src/net/roots.c -o $(BUILD)/tests/test_post
	python3 tests/host/test_post.py $(BUILD)/tests/test_post
	@# Party Line among servers, a real one too if it is here, and lines made of rubbish (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_party.c src/net/tls.c src/net/crypto.c src/net/roots.c -o $(BUILD)/tests/test_party
	for i in 1 2 3; do $(BUILD)/tests/test_party fuzz $$i || exit 1; done
	python3 tests/host/test_party.py $(BUILD)/tests/test_party
	@# Doom's music and little C library, without the engine; then rubbish for music (make doom-check has the engine itself)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DLIBC_TEXT_ONLY -I. tests/host/test_doom.c apps/doom/libc.c -lm -o $(BUILD)/tests/test_doom
	$(BUILD)/tests/test_doom
	for i in 1 2 3; do $(BUILD)/tests/test_doom fuzz $$i || exit 1; done
	@# Magpie's engine and the system's large files, among trackers, helpers and peers good and bad (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -DHOST_TEST -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_torrent.c src/net/sha1.c -o $(BUILD)/tests/test_torrent
	python3 tests/host/test_torrent.py $(BUILD)/tests/test_torrent $(BUILD)/tests/torrent
	@# Flipside's engine fed rubbish, and among others: a server, another make of Soulseek (SLSK=venv/bin/python with aioslsk) and a stranger (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -DHOST_TEST -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_soul.c src/net/sha1.c -o $(BUILD)/tests/test_soul
	for i in 1 2 3; do $(BUILD)/tests/test_soul fuzz $$i || exit 1; done
	if [ -n "$(SLSK)" ]; then $(SLSK) tests/host/test_soul.py $(BUILD)/tests/test_soul $(BUILD)/tests/soul; fi
	@# The browser's downloader against web servers, good and bad (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc -I. tests/host/test_fetch.c src/net/tls.c src/net/crypto.c src/net/roots.c -o $(BUILD)/tests/test_fetch
	python3 tests/host/test_fetch.py $(BUILD)/tests/test_fetch
	@# Paper Round's reader of feeds: good, odd, damaged and made of rubbish (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -Wno-format-truncation -Wno-missing-field-initializers -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_ipp.c -o $(BUILD)/tests/test_ipp
	$(BUILD)/tests/test_ipp
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_feed.c -o $(BUILD)/tests/test_feed
	$(BUILD)/tests/test_feed
	for i in 1 2 3; do $(BUILD)/tests/test_feed fuzz $$i || exit 1; done
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc/include tests/host/test_earshot.c -lm -o $(BUILD)/tests/test_earshot
	$(BUILD)/tests/test_earshot
	@# The Fleapit's pictures, sound and files against ffmpeg's, and damaged films
	if command -v ffmpeg > /dev/null; then \
	  W="-std=gnu11 -Wall -Wextra -Wno-unused-function -Wno-missing-braces -Wno-missing-field-initializers -I. -iquote apps/fleapit -idirafter src/include -idirafter src/lib" && A="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined" && \
	  $(HOSTCC) $$W -O2 apps/fleapit/test/pictures.c apps/fleapit/h264.c -lpthread -lm -o $(BUILD)/tests/film_pictures && \
	  $(HOSTCC) $$W $$A apps/fleapit/test/sound.c apps/fleapit/aac.c -lm -o $(BUILD)/tests/film_sound && \
	  $(HOSTCC) $$W $$A apps/fleapit/test/file.c apps/fleapit/reel.c -o $(BUILD)/tests/film_file && \
	  $(HOSTCC) $$W $$A apps/fleapit/test/words.c -o $(BUILD)/tests/film_words && \
	  python3 tests/host/test_film.py $(BUILD)/tests $(BUILD)/tests/film; \
	else echo "test_film: ffmpeg is not here, skipped"; fi
	python3 tests/host/test_tune.py $(BUILD)/tests
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. -Isrc -Isrc/include tests/host/test_radio.c src/media/mp3.c -lm -o $(BUILD)/tests/test_radio
	$(BUILD)/tests/test_radio apps/radio/audio 1 1
	OTHERS=-1 $(BUILD)/tests/test_radio apps/radio/audio | tail -1
	$(HOSTCC) -std=gnu11 -O2 -w -I. -Isrc -Isrc/include tests/host/test_radio.c src/media/mp3.c -lm -o $(BUILD)/tests/test_radio_others
	OTHERS=20 $(BUILD)/tests/test_radio_others apps/radio/audio
	@# Corner Shop's reader, on the real list and on damaged ones (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_shelf.c -o $(BUILD)/tests/test_shelf
	$(BUILD)/tests/test_shelf tests/data/shelf.txt
	@# .zip archives made by Python and zip, unpacked and compared, then damaged (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_zip.c src/media/zip.c src/media/inflate.c -o $(BUILD)/tests/test_zip
	python3 tests/host/mk_zip_tests.py $(BUILD)/tests/zip $(BUILD)/tests/test_zip
	@# Software Update: installed with the power cut after every write in turn, back and forth, and damaged updates
	rm -rf $(BUILD)/tests/update && python3 tests/host/mk_update_tests.py $(BUILD)/tests/update
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_update.c src/kernel/update.c src/net/crypto.c src/media/zip.c src/media/inflate.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/update/test_update
	$(BUILD)/tests/update/test_update $(BUILD)/tests/update
	@if command -v fsck.fat >/dev/null; then fsck.fat -n $(BUILD)/tests/update/after.img | tail -1; fi
	@# Packages: installed, replaced with the power cut after every write, refused, damaged, removed
	rm -rf $(BUILD)/tests/package && mkdir -p $(BUILD)/tests/package && python3 tests/host/mk_package_tests.py $(BUILD)/tests/package
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_package.c src/kernel/update.c src/net/crypto.c src/media/zip.c src/media/inflate.c src/kernel/vfs.c src/kernel/fat.c src/kernel/hfs.c src/kernel/partition.c src/kernel/macfile.c src/kernel/macroman.c -o $(BUILD)/tests/package/test_package
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/tests/package/test_package $(BUILD)/tests/package | tail -1
	@# The speech engine: phonemes, loudness and length, random text (AddressSanitizer + UBSan)
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_speech.c src/media/speech.c -o $(BUILD)/tests/test_speech
	$(BUILD)/tests/test_speech
	@# Navigator's core: URLs (RFC 3986 examples), HTTP heads, HTML layout, fuzzing
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/host/test_browser.c -o $(BUILD)/tests/test_browser
	$(BUILD)/tests/test_browser
	@# Its JavaScript: numbers; scripts that must print what Node prints; the same with memory swept all the time; broken ones
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Iapps/browser tests/host/test_jsnum.c -o $(BUILD)/tests/test_jsnum -lm
	$(BUILD)/tests/test_jsnum
	mkdir -p $(BUILD)/tests/js && python3 tools/jsprelude.py apps/browser/jslib.js $(BUILD)/tests/js/jsprelude.h
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -DJS_HOST -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(BUILD)/tests/js -Iapps/browser apps/browser/js.c apps/browser/jsnum.c tests/host/test_js.c -o $(BUILD)/tests/js/test_js -lm
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-parameter -DJS_HOST -DJS_STRESS=37 -I$(BUILD)/tests/js -Iapps/browser apps/browser/js.c apps/browser/jsnum.c tests/host/test_js.c -o $(BUILD)/tests/js/test_js_sweep -lm
	for t in tests/host/js/*.js; do for p in test_js test_js_sweep; do TZ=UTC $(BUILD)/tests/js/$$p $$t > $(BUILD)/tests/js/$$p.out && diff $${t%.js}.txt $(BUILD)/tests/js/$$p.out || exit 1; done; done
	$(BUILD)/tests/js/test_js -fuzz 1 1500 tests/host/js/*.js
	@# Its live pages: pages with scripts, as they print and as they end up; the same with memory swept all the time; broken ones
	python3 tools/jsprelude.py apps/browser/live.js $(BUILD)/tests/js/livelib.h livelib
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -DJS_HOST -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(BUILD)/tests/js -Iapps/browser apps/browser/live.c apps/browser/jsnum.c tests/host/test_live.c -o $(BUILD)/tests/js/test_live -lm
	$(HOSTCC) -std=gnu11 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -DJS_HOST -DJS_STRESS=37 -I$(BUILD)/tests/js -Iapps/browser apps/browser/live.c apps/browser/jsnum.c tests/host/test_live.c -o $(BUILD)/tests/js/test_live_sweep -lm
	for t in tests/host/live/*.html; do for p in test_live test_live_sweep; do ASAN_OPTIONS=detect_stack_use_after_return=0 $(BUILD)/tests/js/$$p -html $$t > $(BUILD)/tests/js/$$p.out && diff $${t%.html}.txt $(BUILD)/tests/js/$$p.out || exit 1; done; done
	ASAN_OPTIONS=detect_stack_use_after_return=0 $(BUILD)/tests/js/test_live -fuzz 1 250 tests/host/live/*.html
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -Wno-format-truncation -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_tinker.c -o $(BUILD)/tests/test_tinker
	python3 tools/tinkerings.py $(BUILD)/tests/tinker
	$(BUILD)/tests/test_tinker 4000 1 $(BUILD)/tests/tinker/*.tinker
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I. tests/host/test_shoebox.c -o $(BUILD)/tests/test_shoebox
	mkdir -p $(BUILD)/tests/boxes
	python3 tools/shoeboxes.py $(BUILD)/tests/boxes
	$(BUILD)/tests/test_shoebox 20000 1 $(BUILD)/tests/boxes/*.box
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_utils.c $(TB_QD) -lm -o $(BUILD)/tests/test_utils
	$(BUILD)/tests/test_utils $(BUILD)/System.rsrc
	@# Network stack: a scripted peer, then fuzzing (AddressSanitizer + UBSan)
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_net.c src/net/net.c -o $(BUILD)/tests/test_net
	$(BUILD)/tests/test_net
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_wifi.c src/drivers/cyw43.c src/net/sha1.c src/net/wpa.c -o $(BUILD)/tests/test_wifi
	$(BUILD)/tests/test_wifi
	@# Bluetooth: the sound encoder; nonsense packets; and, where bumble is (docs/BLUETOOTH.md), a headset
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_sbc.c -lm -o $(BUILD)/tests/test_sbc
	$(BUILD)/tests/test_sbc
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_bt_fuzz.c src/bluetooth/sbc.c -o $(BUILD)/tests/test_bt_fuzz
	$(BUILD)/tests/test_bt_fuzz
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/bt_host.c src/bluetooth/bt.c src/bluetooth/sbc.c -lm -o $(BUILD)/tests/bt_host
	@if [ -n "$(BUMBLE)" ]; then $(BUMBLE) tests/host/test_bluetooth.py $(BUILD)/tests/bt_host; else echo "(BUMBLE not set: no headset to test Bluetooth with, skipped)"; fi
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_sound.c src/toolbox/sound.c src/drivers/iec958.c src/toolbox/memory.c src/toolbox/resource.c -o $(BUILD)/tests/test_sound
	$(BUILD)/tests/test_sound
	@# Toolbox: keyboard layouts ('KCHR') and KeyTranslate
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_kchr.c src/toolbox/kchr.c $(TB_QD) -o $(BUILD)/tests/test_kchr
	$(BUILD)/tests/test_kchr $(BUILD)/ROM.rsrc
	@# Toolbox: Apple event descriptors, lists, records and events
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_aem.c src/toolbox/aem.c src/toolbox/memory.c -o $(BUILD)/tests/test_aem
	$(BUILD)/tests/test_aem
	@# Toolbox: Apple events for native applications: the required ones (R2c), sending (0.70)
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_nfaevents.c src/toolbox/nfaevents.c src/toolbox/aem.c src/toolbox/memory.c -o $(BUILD)/tests/test_nfaevents
	$(BUILD)/tests/test_nfaevents
	@# Toolbox: Event Manager (scripted input, fake clock)
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_events.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_events
	$(BUILD)/tests/test_events
	$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_vblank.c src/kernel/vblank.c -o $(BUILD)/tests/test_vblank
	$(BUILD)/tests/test_vblank
	@# Toolbox: Menu Manager (the shell's MENU/MBAR resources, MenuSelect tracking)
	$(HOSTCC) -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Isrc/include tests/host/test_hidreport.c src/kernel/hidreport.c -o $(BUILD)/tests/test_hidreport
	$(BUILD)/tests/test_hidreport
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -ffunction-sections -Wl,--gc-sections -Isrc/include -Isrc tests/host/test_gamepad.c src/kernel/hidreport.c src/kernel/gamepad.c src/kernel/xpad.c -o $(BUILD)/tests/test_gamepad
	$(BUILD)/tests/test_gamepad
	$(HOSTCC) -std=gnu11 -O2 -Wall -Wextra -Isrc/include tests/host/test_timezone.c src/kernel/timezone.c -o $(BUILD)/tests/test_timezone
	$(BUILD)/tests/test_timezone
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_hdmitext.c -o $(BUILD)/tests/test_hdmitext
	$(BUILD)/tests/test_hdmitext
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include tests/host/test_accel.c -o $(BUILD)/tests/test_accel
	$(BUILD)/tests/test_accel
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_tabkeys.c src/toolbox/tabkeys.c -o $(BUILD)/tests/test_tabkeys
	$(BUILD)/tests/test_tabkeys
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_report.c src/kernel/report.c -o $(BUILD)/tests/test_report
	$(BUILD)/tests/test_report
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include tests/host/test_blockdev.c src/kernel/blockdev.c src/kernel/fat.c -lpthread -o $(BUILD)/tests/test_blockdev
	@rm -f $(BUILD)/tests/bdfat.img; truncate -s 35M $(BUILD)/tests/bdfat.img; mkfs.fat -F 32 -s 1 -S 512 $(BUILD)/tests/bdfat.img > /dev/null
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/tests/test_blockdev $(BUILD)/tests/bdfat.img
	fsck.fat -n $(BUILD)/tests/bdfat.img > $(BUILD)/tests/bdfat.log || { cat $(BUILD)/tests/bdfat.log; exit 1; }
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_menus.c src/toolbox/menus.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_menus
	$(BUILD)/tests/test_menus $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	@# Toolbox: Window Manager, against a model of the screen
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_windows.c src/toolbox/windows.c src/toolbox/menus.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_windows
	$(BUILD)/tests/test_windows $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	@# The themes: words that can be read, their pictures, smooth corners; then all of them drawn small
	$(HOSTCC) -std=gnu11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_theme.c $(TB_QD) -lm -o $(BUILD)/tests/test_theme
	$(BUILD)/tests/test_theme $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc art/wallpapers art/themes/views.jpg
	$(HOSTCC) -std=gnu11 -O1 -Wall -Wextra -DSHADOWS_HOST -Isrc/include -Isrc tests/host/test_shadows.c $(filter-out tests/host/%,$(VIEWER_SRC)) $(TB_QD) -o $(BUILD)/tests/test_shadows
	$(BUILD)/tests/test_shadows
	@# Toolbox: Control Manager (scripted tracking, pixels)
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_controls.c src/toolbox/controls.c src/toolbox/windows.c src/toolbox/menus.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_controls
	$(BUILD)/tests/test_controls $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_lists.c src/toolbox/lists.c src/toolbox/controls.c src/toolbox/windows.c src/toolbox/menus.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_lists
	$(BUILD)/tests/test_lists $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	@# Toolbox: TextEdit and the Dialog Manager (the shell's dialogs and alerts)
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_dialogs.c src/toolbox/dialogs.c src/toolbox/sound.c src/toolbox/textedit.c src/toolbox/controls.c src/toolbox/menus.c src/toolbox/windows.c src/toolbox/eventmgr.c $(TB_QD) -o $(BUILD)/tests/test_dialogs
	$(BUILD)/tests/test_dialogs $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc
	@# Native applications: the API list, and the loader on a real application
	python3 tools/nfapi.py check
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -DHOST_TEST -Isrc/include tests/host/test_elfload.c src/kernel/elfload.c -o $(BUILD)/tests/test_elfload
	$(BUILD)/tests/test_elfload $(BUILD)/apps/Sketch.elf
	@# 68k interpreter: hand-written cases, then (with Unicorn) every opcode against a reference
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -DHOST_TEST -D_GNU_SOURCE -Isrc/include -Isrc tests/host/test_m68k.c src/m68k/m68k.c $(SANE_SRC) -lm -o $(BUILD)/tests/test_m68k
	@if $(M68K_PYTHON) -c "import unicorn" 2>/dev/null; then \
	  $(SUBMAKE) --no-print-directory $(BUILD)/tests/m68k/v68000.bin $(BUILD)/tests/m68k/v68020.bin && \
	  $(BUILD)/tests/test_m68k $(BUILD)/tests/m68k/v68000.bin $(BUILD)/tests/m68k/v68020.bin; \
	else \
	  $(BUILD)/tests/test_m68k && echo "(Unicorn not installed for $(M68K_PYTHON): reference vectors skipped, see docs/M68K.md)"; \
	fi
	@# PowerPC interpreter: hand-written cases, then (with Unicorn) every instruction against a reference
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -DHOST_TEST -D_GNU_SOURCE -Isrc/include -Isrc tests/host/test_ppc.c src/ppc/ppc.c -o $(BUILD)/tests/test_ppc
	@if $(M68K_PYTHON) -c "import unicorn" 2>/dev/null; then \
	  $(SUBMAKE) --no-print-directory $(BUILD)/tests/ppc/v750.bin && \
	  $(BUILD)/tests/test_ppc $(BUILD)/tests/ppc/v750.bin; \
	else \
	  $(BUILD)/tests/test_ppc && echo "(Unicorn not installed for $(M68K_PYTHON): reference vectors skipped, see docs/PPC.md)"; \
	fi
	@$(SUBMAKE) --no-print-directory test-ppcjit
	@$(SUBMAKE) --no-print-directory test-m68kjit
	@# PEF loader (9c): every relocation and pattern-data opcode, damaged containers, under ASan
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DHOST_TEST -Isrc/include -Isrc tests/host/test_pef.c src/ppc/pef.c src/toolbox/memory.c -o $(BUILD)/tests/test_pef
	$(BUILD)/tests/test_pef
	@# the PowerPC InterfaceLib table is current
	python3 tools/traps68k.py ppc $(BUILD)/tests/ppcglue_gen.inc && cmp -s $(BUILD)/tests/ppcglue_gen.inc src/mac68k/ppcglue_gen.inc || { echo "src/mac68k/ppcglue_gen.inc is stale: python3 tools/traps68k.py ppc src/mac68k/ppcglue_gen.inc"; exit 1; }
	@# the 68k glue for Open Transport and the Thread Manager names every call Ninefold has
	for l in ot:otglue68k threads:threadsglue68k; do python3 tools/libglue68.py $${l%%:*} $(BUILD)/tests/$${l#*:}.c > /dev/null && cmp -s $(BUILD)/tests/$${l#*:}.c sdk68k/$${l#*:}.c || { echo "sdk68k/$${l#*:}.c is stale: python3 tools/libglue68.py $${l%%:*} sdk68k/$${l#*:}.c"; exit 1; }; done
	@# SANE: the constants are current; the arithmetic against the x87, conversions against glibc
	python3 tools/mksaneconsts.py $(BUILD)/tests/sane_consts.inc && cmp -s $(BUILD)/tests/sane_consts.inc src/sane/consts.inc || { echo "src/sane/consts.inc is stale: python3 tools/mksaneconsts.py src/sane/consts.inc"; exit 1; }
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Isrc/include -Isrc tests/host/test_sane.c $(SANE_SRC) $(QUADMATH) -lm -o $(BUILD)/tests/test_sane
	$(BUILD)/tests/test_sane
	@# MathLib for PowerPC applications (9f): against the host's libm, under ASan
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -frounding-math -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_mathlib.c src/ppc/mathlib.c $(SANE_SRC) -lm -o $(BUILD)/tests/test_mathlib
	$(BUILD)/tests/test_mathlib
	@# StdCLib for PowerPC applications: against the host's C library, under ASan
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc/include -Isrc tests/host/test_stdclib.c src/ppc/stdclib.c -lm -o $(BUILD)/tests/test_stdclib
	$(BUILD)/tests/test_stdclib
	@# 68k applications: the trap table is current, then the dispatcher on hand-written programs and Hello 68k
	python3 tools/traps68k.py kernel $(BUILD)/tests/traps_gen.inc && cmp -s $(BUILD)/tests/traps_gen.inc src/mac68k/traps_gen.inc || { echo "src/mac68k/traps_gen.inc is stale: python3 tools/traps68k.py kernel src/mac68k/traps_gen.inc"; exit 1; }
	python3 tests/host/mk_mac68k_tests.py $(BUILD)/tests/mac68k -16299   # the Finder's Shut Down alert (FINDER_ID + 1)
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -DHOST_TEST -Isrc/include -Isrc tests/host/test_mac68k.c src/mac68k/dispatch.c src/toolbox/kchr.c src/m68k/m68k.c src/ppc/ppc.c src/ppc/pef.c src/ppc/mathlib.c src/ppc/stdclib.c src/toolbox/lists.c src/toolbox/sound.c src/toolbox/filemgr.c src/toolbox/stdfile.c src/toolbox/resource_vfs.c $(VFS_SRC) src/toolbox/dialogs.c src/toolbox/textedit.c src/toolbox/controls.c src/toolbox/menus.c src/toolbox/indigomenu.c src/toolbox/windows.c src/toolbox/eventmgr.c $(TB_QD) $(SANE_SRC) -o $(BUILD)/tests/test_mac68k
	python3 tools/mksdimg.py $(BUILD)/tests/mac68k.img --sample > /dev/null
	$(if $(R68_APPS),NINEFOLD_ALMANAC=$(BUILD)/apps68k/._Almanac NINEFOLD_INTEREST=$(BUILD)/apps68k/._Interest NINEFOLD_PLOTTER=$(BUILD)/apps68k/._Plotter NINEFOLD_GAZETTE=$(BUILD)/apps68k/._Gazette NINEFOLD_COURIER=$(BUILD)/apps68k/._Courier NINEFOLD_TELEGRAPH=$(BUILD)/apps68k/._Telegraph NINEFOLD_POSTER=$(BUILD)/apps68k/._Poster NINEFOLD_RELAY=$(BUILD)/apps68k/._Relay NINEFOLD_WIRE=$(BUILD)/apps68k/._Wire NINEFOLD_LOOM=$(BUILD)/apps68k/._Loom NINEFOLD_METRONOME=$(BUILD)/apps68k/._Metronome NINEFOLD_HERALD=$(BUILD)/apps68k/._Herald NINEFOLD_PORTER=$(BUILD)/apps68k/._Porter NINEFOLD_PLOTTER040=$(BUILD)/apps68k/._Plotter040 NINEFOLD_SCRIBBLE=$(BUILD)/apps68k/._Scribble )$(if $(PPC_APPS),NINEFOLD_PPC_ALMANAC=$(BUILD)/appsppc/._Almanac NINEFOLD_PPC_COURIER=$(BUILD)/appsppc/._Courier NINEFOLD_PPC_TELEGRAPH=$(BUILD)/appsppc/._Telegraph NINEFOLD_PPC_ABACUS=$(BUILD)/appsppc/._Abacus NINEFOLD_PPC_TALLY=$(BUILD)/appsppc/._Tally NINEFOLD_PPC_POSTER=$(BUILD)/appsppc/._Poster NINEFOLD_PPC_WIRE=$(BUILD)/appsppc/._Wire NINEFOLD_PPC_RELAY=$(BUILD)/appsppc/._Relay )$(BUILD)/tests/test_mac68k $(BUILD)/ROM.rsrc $(BUILD)/System.rsrc $(BUILD)/tests/mac68k $(if $(M68K_APPS),$(dir $(firstword $(M68K_APPS)))._Hello68k $(BUILD)/tests/mac68k.img $(dir $(firstword $(M68K_APPS)))._Jotter)

# Reference results for the 68k interpreter (docs/M68K.md): a few minutes each.
M68K_PYTHON ?= python3
M68K_STATES ?= 1
$(BUILD)/tests/m68k/v%.bin: tools/m68k_oracle.py
	@mkdir -p $(dir $@)
	$(M68K_PYTHON) tools/m68k_oracle.py $* $@ $(M68K_STATES)

# Reference results for the PowerPC interpreter (docs/PPC.md), with the
# same Python: under a minute at the default STATES.
PPC_STATES ?= 300
$(BUILD)/tests/ppc/v750.bin: tools/ppc_oracle.py
	@mkdir -p $(dir $@)
	$(M68K_PYTHON) tools/ppc_oracle.py $@ $(PPC_STATES)

clean:
	rm -rf $(BUILD)

-include $(DEPS)
