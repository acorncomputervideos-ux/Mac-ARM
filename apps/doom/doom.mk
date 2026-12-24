# Ninefold Doom (docs/DOOM.md): only when asked for, `make doom`, once
# scripts/fetch-doom.sh has brought the engine. The engine is compiled as it
# is, with our own little C library's headers; glue.c is its Ninefold side.
DOOM_SRC := ports/doomgeneric/doomgeneric
DOOM_ENGINE := am_map d_event d_items d_iwad d_loop d_main d_mode d_net doomdef doomstat dstrings dummy f_finale f_wipe g_game \
    hu_lib hu_stuff info m_argv m_bbox m_cheat m_config m_controls m_fixed m_menu m_misc m_random memio p_ceilng p_doors p_enemy p_floor \
    p_inter p_lights p_map p_maputl p_mobj p_plats p_pspr p_saveg p_setup p_sight p_spec p_switch p_telept p_tick p_user r_bsp r_data \
    r_draw r_main r_plane r_segs r_sky r_things s_sound sha1 sounds st_lib st_stuff statdump tables v_video w_checksum w_file \
    w_file_stdc w_main w_wad wi_stuff z_zone
DOOM_OUT := $(BUILD)/doom
DOOM_OBJS := $(DOOM_ENGINE:%=$(DOOM_OUT)/%.o) $(DOOM_OUT)/glue.o $(DOOM_OUT)/doom.o $(DOOM_OUT)/libc.o
# An engine of 1997 has its own ideas of warnings. Its few floating point
# settings are whole numbers here (NF_CFLAGS forbid the others).
DOOM_CFLAGS := $(filter-out -W%,$(NF_CFLAGS)) -w -std=gnu11 -fsigned-char -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections \
    -Dfloat=int -isystem apps/doom/libc -I$(DOOM_SRC)
DOOM_OURS := $(wildcard apps/doom/*.h apps/doom/libc/*.h apps/doom/libc/sys/*.h) apps/common/app.h apps/common/canvas.h sdk/ninefold.h

$(DOOM_OUT)/%.o: $(DOOM_SRC)/%.c $(DOOM_OURS)
	@mkdir -p $(@D)
	$(CC) $(DOOM_CFLAGS) -c $< -o $@
$(DOOM_OUT)/glue.o: apps/doom/glue.c $(DOOM_OURS)
	@mkdir -p $(@D)
	$(CC) $(DOOM_CFLAGS) -c $< -o $@
$(DOOM_OUT)/doom.o $(DOOM_OUT)/libc.o: $(DOOM_OUT)/%.o: apps/doom/%.c $(DOOM_OURS)
	@mkdir -p $(@D)
	$(CC) $(NF_CFLAGS) -fsigned-char -fno-strict-aliasing -ffunction-sections -fdata-sections -c $< -o $@
$(BUILD)/apps/NinefoldDoom.elf: $(DOOM_OBJS) $(BUILD)/sdk/crt.o $(BUILD)/sdk/stubs.o
	@mkdir -p $(@D)
	$(LD) $(NF_LDFLAGS) $(BUILD)/sdk/crt.o $(DOOM_OBJS) $(BUILD)/sdk/stubs.o -o $@
$(BUILD)/apps/NinefoldDoom: $(BUILD)/apps/NinefoldDoom.elf apps/doom/resources.py tools/mkapp.py tools/icons.py
	python3 tools/mkapp.py $< apps/doom/resources.py $@

DOOM_FILES := Applications/Doom Files
.PHONY: doom doom-source
doom: $(BUILD)/apps/NinefoldDoom doom-source
	python3 tools/mkpackage.py "$(BUILD)/Ninefold Doom 1.0.nfapp" --name "Ninefold Doom" --version 1.0 --notes apps/doom/notes.txt \
	    --add "$(BUILD)/apps/NinefoldDoom=Applications/Ninefold Doom" --add "$(BUILD)/apps/._NinefoldDoom=Applications/._Ninefold Doom" \
	    --add "ports/freedoom/freedoom1.wad=$(DOOM_FILES)/freedoom1.wad" --add "ports/freedoom/freedoom2.wad=$(DOOM_FILES)/freedoom2.wad" \
	    --add "apps/doom/about.txt=$(DOOM_FILES)/About these files.txt" \
	    --add "ports/doomgeneric/LICENSE=$(DOOM_FILES)/Engine licence (GPL 2).txt" \
	    --add "ports/freedoom/COPYING.txt=$(DOOM_FILES)/Freedoom licence.txt" \
	    --add "ports/freedoom/CREDITS.txt=$(DOOM_FILES)/Freedoom credits.txt" \
	    --add "ports/freedoom/CREDITS-MUSIC.txt=$(DOOM_FILES)/Freedoom music credits.txt" \
	    --add "$(BUILD)/doom-source.zip=$(DOOM_FILES)/Source code.zip"
# The GPL wants the source to go with the program: all it is made from. Of
# Ninefold itself that is what any program needs to be built, headers and
# the tools that pack it, and nothing of the system's own source.
DOOM_INCLUDE := blockdev errors fat hfs kprintf mmio mutex percpu spinlock types vfs
DOOM_TOOLBOX := aem controls dialogs eventmgr filemgr fonts kchr mactypes memory menus nf3d nfabi nfaevents nfapi nfdrag \
    nffiles nfnet nfstore nfsys picture process quickdraw resource scrap sound speak spell textedit windows
DOOM_TOOLS := mkapp mkrom mksystem rsrc macfile icons kchr sounds mkpackage zipsource
doom-source:
	rm -f $(BUILD)/doom-source.zip
	python3 tools/zipsource.py $(BUILD)/doom-source.zip ports/doomgeneric/LICENSE ports/doomgeneric/README.md $(DOOM_SRC) apps/doom sdk \
	    apps/common/app.h apps/common/canvas.h apps/common/appres.py $(DOOM_INCLUDE:%=src/include/%.h) $(DOOM_TOOLBOX:%=src/toolbox/%.h) \
	    $(DOOM_TOOLS:%=tools/%.py) scripts/fetch-doom.sh tests/host/doom_engine.c tests/host/doom_check.sh tests/host/test_doom.c LICENSE docs/DOOM.md

# The same engine and glue on this computer, with memory checking: every
# level of both games, played at random for a while, in four parts at once.
DOOM_HOST := $(BUILD)/tests/test_doom_engine
.PHONY: doom-check
$(DOOM_HOST): tests/host/doom_engine.c apps/doom/glue.c $(wildcard apps/doom/*.h)
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -w -Dfloat=int -fsigned-char -fno-strict-aliasing -fwrapv -fsanitize=address -fsanitize-recover=address -I$(DOOM_SRC) -I. $(DOOM_ENGINE:%=$(DOOM_SRC)/%.c) apps/doom/glue.c tests/host/doom_engine.c -lm -o $@
doom-check: $(DOOM_HOST)
	sh tests/host/doom_check.sh $(BUILD) $(DOOM_HOST)
