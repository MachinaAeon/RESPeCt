# PC port build (Linux, headless runner). Generated code: tools/recomp/recomp.py
CC ?= clang
GEN_CFLAGS = -O1 -w -Iinclude -fno-strict-aliasing
HOOK_CFLAGS = -fpatchable-function-entry=16 -fno-inline-functions
SRC_CFLAGS = -O2 -g -Wall -Wextra -Wno-unused-parameter -Iinclude -Isrc -Isrc/mods -Isrc/mods/tables -Ithird_party -Ithird_party/libchdr/include -fno-strict-aliasing -Ithird_party/rcheevos/include -I$(RLA)/include -DRC_STATIC -DRESPECT_VERSION='"$(RESPECT_VERSION)"'
# make ... CAPTURE=1: a build that keeps the last seconds (src/capture.c)
ifdef CAPTURE
SRC_CFLAGS += -DRESPECT_CAPTURE
endif
RESPECT_VERSION := $(shell git describe --tags --always 2>/dev/null || echo dev)
# rcheevos (RetroAchievements; MIT): its runtime, client, server requests and disc hashing
RC = third_party/rcheevos
RC_SRCS = $(wildcard $(RC)/src/api/*.c $(RC)/src/client/*.c $(RC)/src/runtime/*.c $(RC)/src/util/*.c) \
          $(RC)/src/hash/rc_hash.c $(RC)/src/hash/rc_hash_disc.c $(RC)/src/hash/rc_cdreader.c
RC_CFLAGS = -O2 -w -I$(RC)/include -DRC_STATIC -DRC_CLIENT_SUPPORTS_HASH -DRC_HASH_NO_ROM -DRC_HASH_NO_ZIP -DRC_HASH_NO_ENCRYPTED
# Recomp Achievements (RecompLauncher's achievements; its own license, used under the GPL as a part
# of RESPeCt), without its RetroAchievements part (ra.c is ours), on the rcheevos above
RLA = third_party/rl_achievements
RLA_SRCS = $(RLA)/src/rl_achievements.c $(RLA)/src/rl_ra.c $(RLA)/cjson/cJSON.c
RLA_CFLAGS = -O2 -w -I$(RLA)/include -I$(RLA)/src -I$(RLA)/cjson -I$(RC)/include -I$(RC)/src -DRC_STATIC -DRC_DISABLE_LUA
# libchdr (CHD disc images; BSD) with its zlib (miniz, also used for .zip), LZMA, zstd and FLAC
CHDR = third_party/libchdr
CHDR_CFLAGS = -O2 -w -I$(CHDR)/include -I$(CHDR) -Ithird_party -I$(CHDR)/deps/lzma-26.02/include -I$(CHDR)/deps/zstd-1.5.7 -I$(CHDR)/deps/miniz-3.1.2 -DMINIZ_ARCHIVE_APIS -DMINIZ_STDIO
BUILD = build/linux

GEN = $(wildcard gen/*.c)
SRC = $(filter-out src/main_%.c src/render_gl.c,$(wildcard src/*.c src/mods/*.c))
# the mod support's headers, its parts (modfs.c includes them) and generated tables
MOD_DEPS = $(wildcard src/mods/*.h src/mods/*.inc src/mods/tables/*.h)
DECOMP = $(wildcard decomp/*.c)
GEN_O = $(GEN:gen/%.c=$(BUILD)/gen/%.o)
SRC_O = $(SRC:src/%.c=$(BUILD)/src/%.o)
DECOMP_O = $(DECOMP:decomp/%.c=$(BUILD)/decomp/%.o)

all: $(BUILD)/resurv_headless

$(BUILD)/gen/%.o: gen/%.c include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(GEN_CFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.c src/rt.h src/render.h src/texpack.h src/config.h src/disc_ids.h $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) -I$(CHDR)/deps/miniz-3.1.2 -c $< -o $@

$(BUILD)/decomp/%.o: decomp/%.c $(wildcard decomp/*.h) $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) $(HOOK_CFLAGS) -Idecomp -c $< -o $@

$(BUILD)/chdr.o: $(wildcard $(CHDR)/src/*.c) third_party/chdr_all.c
	@mkdir -p $(dir $@)
	$(CC) $(CHDR_CFLAGS) -c third_party/chdr_all.c -o $@

$(BUILD)/resurv_headless: $(GEN_O) $(SRC_O) $(DECOMP_O) $(BUILD)/src/main_headless.o $(BUILD)/chdr.o $(RC_SRCS:$(RC)/src/%.c=$(BUILD)/rc/%.o) $(RLA_SRCS:$(RLA)/%.c=$(BUILD)/rla/%.o)
	$(CC) -o $@ $^ -lz -lm -lpthread

clean:
	rm -rf build
.PHONY: all clean

# Windows build (cross-compiled): make win
WIN_SYSROOT ?= $(HOME)/toolchain/sysroot
WIN_CC = clang --target=x86_64-w64-mingw32 --sysroot=$(WIN_SYSROOT)
WBUILD = build/win
WGEN_O = $(GEN:gen/%.c=$(WBUILD)/gen/%.o)
WSRC_O = $(SRC:src/%.c=$(WBUILD)/src/%.o)
WDECOMP_O = $(DECOMP:decomp/%.c=$(WBUILD)/decomp/%.o)

win: $(WBUILD)/ResidentEvilSurvivor.exe

$(WBUILD)/gen/%.o: gen/%.c include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(GEN_CFLAGS) -c $< -o $@

$(WBUILD)/src/%.o: src/%.c src/rt.h src/render.h src/texpack.h src/config.h src/disc_ids.h $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(SRC_CFLAGS) -I$(CHDR)/deps/miniz-3.1.2 -c $< -o $@

$(WBUILD)/decomp/%.o: decomp/%.c $(wildcard decomp/*.h) $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(SRC_CFLAGS) $(HOOK_CFLAGS) -Idecomp -c $< -o $@

$(WBUILD)/chdr.o: $(wildcard $(CHDR)/src/*.c) third_party/chdr_all.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(CHDR_CFLAGS) -c third_party/chdr_all.c -o $@

$(WBUILD)/ResidentEvilSurvivor.exe: $(WGEN_O) $(WSRC_O) $(WDECOMP_O) $(WBUILD)/src/main_win32.o $(WBUILD)/chdr.o $(RC_SRCS:$(RC)/src/%.c=$(WBUILD)/rc/%.o) $(RLA_SRCS:$(RLA)/%.c=$(WBUILD)/rla/%.o)
	$(WIN_CC) -fuse-ld=lld -mwindows -static-libgcc -Wl,--stack,8388608 -o $@ $^ -lgdi32 -luser32 -lwinmm -lcomdlg32 -lshell32 -lwinhttp -lmsimg32 -l:libwinpthread.a
.PHONY: win

# Release build: no translated game code. The game's code is read from the
# player's disc and run by src/interp.c, with the tables in meta/meta.c
# (tools/recomp/meta.py). make dist (Linux headless), make windist (Windows).
META = $(wildcard meta/*.c)
DBUILD = build/dist
DSRC_O = $(SRC:src/%.c=$(DBUILD)/src/%.o)
DDECOMP_O = $(DECOMP:decomp/%.c=$(DBUILD)/decomp/%.o)
DMETA_O = $(META:meta/%.c=$(DBUILD)/meta/%.o)

dist: $(DBUILD)/resurv_headless

$(DBUILD)/src/%.o: src/%.c src/rt.h src/render.h src/render_gpu.h src/texpack.h src/config.h src/disc_ids.h $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) -I$(CHDR)/deps/miniz-3.1.2 -DRT_DIST -c $< -o $@

$(DBUILD)/decomp/%.o: decomp/%.c $(wildcard decomp/*.h) $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) $(HOOK_CFLAGS) -DRT_DIST -Idecomp -c $< -o $@

$(DBUILD)/meta/%.o: meta/%.c include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(GEN_CFLAGS) -c $< -o $@

$(DBUILD)/chdr.o: $(wildcard $(CHDR)/src/*.c) third_party/chdr_all.c
	@mkdir -p $(dir $@)
	$(CC) $(CHDR_CFLAGS) -c third_party/chdr_all.c -o $@

$(DBUILD)/resurv_headless: $(DSRC_O) $(DDECOMP_O) $(DMETA_O) $(DBUILD)/src/main_headless.o $(DBUILD)/chdr.o $(RC_SRCS:$(RC)/src/%.c=$(DBUILD)/rc/%.o) $(RLA_SRCS:$(RLA)/%.c=$(DBUILD)/rla/%.o)
	$(CC) -o $@ $^ -lz -lm -lpthread

# Linux release with a window (SDL2): make linux -> build/dist/RESPeCt
SDL_CFLAGS = $(shell sdl2-config --cflags)
SDL_LIBS = $(shell sdl2-config --libs)
linux: $(DBUILD)/RESPeCt

$(DBUILD)/src/main_sdl.o: src/main_sdl.c src/sdl_text.h src/rt.h src/render.h src/texpack.h src/config.h include/recomp.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) $(SDL_CFLAGS) -DRT_DIST -c $< -o $@

# the version (RESPECT_VERSION) in ra.c's User-Agent: made again with each commit
# (the rules that depend on these are at the end of the file, after every
# build folder is named)

# ... and whatever shows the version is made again when the version itself
# changes (make release RESPECT_VERSION=...): the stamp is rewritten only then
VERSION_STAMP = build/version.stamp
$(VERSION_STAMP): FORCE
	@mkdir -p $(dir $@)
	@echo '$(RESPECT_VERSION)' | cmp -s - $@ || echo '$(RESPECT_VERSION)' > $@
FORCE:

# the graphics card through OpenGL (render_gl.c) in place of Direct3D (render_gpu.c)
$(DBUILD)/src/render_gl.o: src/render_gl.c src/render_gl.glsl src/render_gpu.h src/texpack.h src/rt.h
	@mkdir -p $(dir $@)
	$(CC) $(SRC_CFLAGS) $(SDL_CFLAGS) -DRT_DIST -c $< -o $@

$(DBUILD)/oldlibc.o: src/oldlibc.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -fno-builtin -fno-lto -DRT_OLDLIBC -c $< -o $@

$(DBUILD)/RESPeCt: $(DBUILD)/oldlibc.o $(filter-out $(DBUILD)/src/render_gpu.o,$(DSRC_O)) $(DDECOMP_O) $(DMETA_O) $(DBUILD)/src/main_sdl.o $(DBUILD)/src/render_gl.o $(DBUILD)/chdr.o $(RC_SRCS:$(RC)/src/%.c=$(DBUILD)/rc/%.o) $(RLA_SRCS:$(RLA)/%.c=$(DBUILD)/rla/%.o)
	$(CC) -o $@ $^ $(SDL_LIBS) -lcurl -lz -lm -lpthread
.PHONY: linux release-linux

WDBUILD = build/windist
WDSRC_O = $(SRC:src/%.c=$(WDBUILD)/src/%.o)
WDDECOMP_O = $(DECOMP:decomp/%.c=$(WDBUILD)/decomp/%.o)
WDMETA_O = $(META:meta/%.c=$(WDBUILD)/meta/%.o)

windist: $(WDBUILD)/RESPeCt.exe

$(WDBUILD)/src/%.o: src/%.c src/rt.h src/render.h src/render_gpu.h src/texpack.h src/config.h src/disc_ids.h $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(SRC_CFLAGS) -I$(CHDR)/deps/miniz-3.1.2 -DRT_DIST -c $< -o $@

$(WDBUILD)/src/render_gpu.o: src/render_gpu.hlsl src/render_gpu.dxbc   # built in (.incbin)

$(WDBUILD)/decomp/%.o: decomp/%.c $(wildcard decomp/*.h) $(MOD_DEPS) include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(SRC_CFLAGS) $(HOOK_CFLAGS) -DRT_DIST -Idecomp -c $< -o $@

$(WDBUILD)/meta/%.o: meta/%.c include/recomp.h
	@mkdir -p $(dir $@)
	$(WIN_CC) $(GEN_CFLAGS) -c $< -o $@

$(WDBUILD)/chdr.o: $(wildcard $(CHDR)/src/*.c) third_party/chdr_all.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(CHDR_CFLAGS) -c third_party/chdr_all.c -o $@

WINDRES ?= $(firstword $(wildcard /usr/lib/llvm-*/bin/llvm-windres) llvm-windres)
# The exe's properties (Details tab): the version as four numbers for the
# resource, from RESPECT_VERSION's leading digits (v0.5.3.1 -> 0,5,3,1;
# anything else, a test build's commit say, 0,0,0,0)
VERSION_NUMS := $(shell echo '$(RESPECT_VERSION)' | sed -n 's/^v\{0,1\}\([0-9][0-9.]*\).*/\1/p' | awk -F. '{printf "%d,%d,%d,%d", $$1, $$2, $$3, $$4}')
ifeq ($(VERSION_NUMS),)
VERSION_NUMS := 0,0,0,0
endif
$(WDBUILD)/respect_res.o: res/respect.rc res/respect.manifest res/respect.ico res/portugues.bin res/espanol.bin $(VERSION_STAMP)
	@mkdir -p $(dir $@)
	$(WINDRES) --target=x86_64-w64-mingw32 -I res -DRESPECT_VERSION_STR='\"$(RESPECT_VERSION)\"' -DRESPECT_VERSION_NUMS=$(VERSION_NUMS) -i res/respect.rc -o $@

$(WDBUILD)/RESPeCt.exe: $(WDSRC_O) $(WDDECOMP_O) $(WDMETA_O) $(WDBUILD)/src/main_win32.o $(WDBUILD)/chdr.o $(WDBUILD)/respect_res.o $(RC_SRCS:$(RC)/src/%.c=$(WDBUILD)/rc/%.o) $(RLA_SRCS:$(RLA)/%.c=$(WDBUILD)/rla/%.o)
	$(WIN_CC) -fuse-ld=lld -s -Wl,-Map,$(WDBUILD)/RESPeCt.map -mwindows -static-libgcc -Wl,--stack,8388608 -o $@ $^ -lgdi32 -luser32 -lwinmm -lcomdlg32 -lshell32 -lwinhttp -lmsimg32 -l:libwinpthread.a
.PHONY: dist windist

# The download: the exe, the player's readme and the licenses, in a zip.
# The downloads are named for their version and system, as RecompLauncher
# picks the file for a PC by them; recomplauncher.json (its Easy Setup) goes
# next to the program.
release: $(WDBUILD)/RESPeCt.exe release/README.txt release/THIRD_PARTY_LICENSES.txt release/recomplauncher.json ../LICENSE
	rm -rf build/release && mkdir -p build/release/RESPeCt
	cp $(WDBUILD)/RESPeCt.exe release/README.txt release/THIRD_PARTY_LICENSES.txt release/recomplauncher.json build/release/RESPeCt/
	cp ../LICENSE build/release/RESPeCt/LICENSE.txt
	cd build/release && python3 -c "import shutil; shutil.make_archive('RESPeCt-$(RESPECT_VERSION)-windows-x64', 'zip', '.', 'RESPeCt')"

# The Linux download: the program, its readme and the licenses, in a .tar.gz.
release-linux: $(DBUILD)/RESPeCt release/README-linux.txt release/THIRD_PARTY_LICENSES.txt release/recomplauncher.json ../LICENSE
	rm -rf build/release-linux && mkdir -p build/release-linux/RESPeCt
	cp $(DBUILD)/RESPeCt build/release-linux/RESPeCt/RESPeCt
	strip build/release-linux/RESPeCt/RESPeCt
	cp release/README-linux.txt build/release-linux/RESPeCt/README.txt
	cp release/THIRD_PARTY_LICENSES.txt release/recomplauncher.json build/release-linux/RESPeCt/
	cp ../LICENSE build/release-linux/RESPeCt/LICENSE.txt
	mkdir -p build/release-linux/RESPeCt/fonts && cp release/fonts/DejaVuSans.ttf release/fonts/DejaVuSans-Bold.ttf build/release-linux/RESPeCt/fonts/
	cd build/release-linux && tar czf RESPeCt-$(RESPECT_VERSION)-linux-x86_64.tar.gz RESPeCt
	@if [ -e ../disc/image/survivor.bin ]; then python3 ../tools/audit_exe.py build/release-linux/RESPeCt/RESPeCt | tail -1; fi
.PHONY: release

# Recomp Achievements objects, per build
$(BUILD)/rla/%.o: $(RLA)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(RLA_CFLAGS) -c $< -o $@
$(WBUILD)/rla/%.o: $(RLA)/%.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(RLA_CFLAGS) -c $< -o $@
$(DBUILD)/rla/%.o: $(RLA)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(RLA_CFLAGS) -c $< -o $@
$(WDBUILD)/rla/%.o: $(RLA)/%.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(RLA_CFLAGS) -c $< -o $@

# rcheevos objects, per build
$(BUILD)/rc/%.o: $(RC)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(RC_CFLAGS) -c $< -o $@
$(WBUILD)/rc/%.o: $(RC)/src/%.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(RC_CFLAGS) -c $< -o $@
$(DBUILD)/rc/%.o: $(RC)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(RC_CFLAGS) -c $< -o $@
$(WDBUILD)/rc/%.o: $(RC)/src/%.c
	@mkdir -p $(dir $@)
	$(WIN_CC) $(RC_CFLAGS) -c $< -o $@

# What shows the version is made again with each commit and when the
# version changes
VERSIONED_O = $(DBUILD)/src/ra.o $(DBUILD)/src/logbook.o $(WDBUILD)/src/ra.o $(WDBUILD)/src/logbook.o $(BUILD)/src/ra.o $(BUILD)/src/logbook.o $(WBUILD)/src/ra.o $(WBUILD)/src/logbook.o $(WDBUILD)/src/main_win32.o $(WBUILD)/src/main_win32.o $(DBUILD)/src/main_sdl.o
$(VERSIONED_O): $(wildcard ../.git/HEAD ../.git/index) $(VERSION_STAMP)

# the title picture is built into the program (src/title_art.c)
$(BUILD)/src/title_art.o $(WBUILD)/src/title_art.o $(DBUILD)/src/title_art.o $(WDBUILD)/src/title_art.o: art/title_art.jpg art/Anton-Regular.ttf art/PTSerif-Regular.ttf art/PTSerif-Bold.ttf art/title_video.mpg third_party/pl_mpeg/pl_mpeg.h
# RESPeCt's HUD's pictures and lettering (src/hud_art.c)
$(BUILD)/src/hud_art.o $(WBUILD)/src/hud_art.o $(DBUILD)/src/hud_art.o $(WDBUILD)/src/hud_art.o: $(wildcard art/hud/*.png) art/Inter-Light.otf art/Oswald-Bold-Cyrillic.ttf
$(BUILD)/src/lang.o $(WBUILD)/src/lang.o $(DBUILD)/src/lang.o $(WDBUILD)/src/lang.o: $(wildcard src/lang_*.inc) src/lang.h src/disc_eur.h
$(BUILD)/src/disc_eur.o $(WBUILD)/src/disc_eur.o $(DBUILD)/src/disc_eur.o $(WDBUILD)/src/disc_eur.o: res/sles02732.bin src/mods/modfs_lzss.inc   # built in (.incbin)
$(BUILD)/src/mods/pal_bundle.o $(DBUILD)/src/mods/pal_bundle.o: res/portugues.bin res/espanol.bin   # built in (.incbin)
