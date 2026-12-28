# Puffseed for the classic Macintosh.
#
#   make          the application: build/mac/Puffseed.bin (MacBinary)
#   make disks    floppy images with the application on them:
#                 build/Puffseed-1440k.dsk  for a 1.44 MB disk or Floppy Emu
#                 build/Puffseed-800k.dsk   for an 800K disk or Floppy Emu
#   make art      draw the graphics again: core/art.c and mac/icon.r
#   make test     the checks of the game core and whole games by the bot,
#                 on this computer
#   make emu-test the checks of the application in MAME's Macintosh
#                 Classic II (System 6 and 7) and Macintosh Plus
#   make shots    pictures of every room, in build/shots
#   make screenshots  the three pictures of README.md again, in docs
#   make clean    delete everything that was built
#
# RETRO68 is the "toolchain" folder that Retro68's build-toolchain.bash
# made. Set it on the command line or in the environment if yours is
# somewhere else.

RETRO68 ?= $(HOME)/Development/Tools/Retro68-build/toolchain

BUILD := build
MAC_BUILD := $(BUILD)/mac
TOOLCHAIN_FILE := \
	$(RETRO68)/m68k-apple-macos/cmake/retro68.toolchain.cmake
HFS_BIN := $(RETRO68)/bin

APPLICATION := $(MAC_BUILD)/Puffseed.bin
DISK_1440K := $(BUILD)/Puffseed-1440k.dsk
DISK_800K := $(BUILD)/Puffseed-800k.dsk
VOLUME_NAME := Puffseed

MAC_SOURCES := CMakeLists.txt \
	$(wildcard mac/*.c mac/*.h mac/*.r core/*.c core/*.h)

.PHONY: all app disks art test rates shots screenshots emu-test clean

all: app

app: $(APPLICATION)

disks: $(DISK_1440K) $(DISK_800K)

$(TOOLCHAIN_FILE):
	@echo "Retro68 was not found at $(RETRO68)."
	@echo "Build it (see README.md), or set RETRO68 to its toolchain"
	@echo "folder: make RETRO68=/path/to/Retro68-build/toolchain"
	@false

$(MAC_BUILD)/Makefile: CMakeLists.txt | $(TOOLCHAIN_FILE)
	cmake -S . -B $(MAC_BUILD) \
		-DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN_FILE) \
		-DCMAKE_BUILD_TYPE=Release

# Rez cannot set the Finder's flags that say where the application's
# icon is; see the script.
$(APPLICATION): $(MAC_SOURCES) $(MAC_BUILD)/Makefile tools/set_finder_flags.sh
	cmake --build $(MAC_BUILD)
	tools/set_finder_flags.sh $@
	@touch $@

# An empty HFS volume of the given size, then the application copied
# onto it from its MacBinary file, which keeps the resource fork.
$(DISK_1440K): $(APPLICATION)
	tools/make_disk.sh $(HFS_BIN) $@ 1440 $(VOLUME_NAME) $(APPLICATION)

$(DISK_800K): $(APPLICATION)
	tools/make_disk.sh $(HFS_BIN) $@ 800 $(VOLUME_NAME) $(APPLICATION)

art:
	python3 tools/gen_art.py

# The game core as a library for this computer, for the tests.
NATIVE := $(BUILD)/native/libpuffseed.so
$(NATIVE): $(wildcard core/*.c core/*.h tests/api.c tests/api.h) \
		mac/screen_saver.h
	tests/build_native.sh

# Whole games: difficulty (0 easy, 1 normal, 2 hard) and the bot's seed,
# or difficulty, seed and level. The bot does not win every game. These
# are games it wins, to show that the levels can be finished. A change
# to the game gives each seed another game, so a lost one is no proof of
# a bug: compare the win rates of "make rates" before and after, and
# change GAMES only if they have not dropped.
GAMES := 0-5 0-10 1-11 1-22 2-1-1 2-1-2 2-1-3 2-3-4 2-1-5

test: $(NATIVE)
	python3 tests/checks.py
	@for game in $(GAMES); do \
		set -- $$(echo $$game | tr '-' ' '); \
		result=$$(python3 tests/playbot.py $$2 $$1 $$3 | head -1); \
		echo "$$result"; \
		case "$$result" in WON*) ;; *) exit 1 ;; esac; \
	done

rates: $(NATIVE)
	python3 tests/playbot.py --rate 24

shots: $(NATIVE)
	python3 tests/shots.py $(BUILD)/shots

# The three pictures of README.md and the picture for GitHub's social
# preview, in docs; take them again when the title or the look of the
# game changes. The social preview is uploaded by hand, in the
# repository's settings.
screenshots: $(NATIVE)
	python3 tests/shots.py --readme

# Needs MAME, ROM sets and system disks; see README.md.
emu-test: $(APPLICATION) $(DISK_1440K) $(NATIVE)
	python3 tests/emu_checks.py

clean:
	rm -rf $(BUILD)
