# Puffseed for the classic Macintosh

Puffseed is a game for black and white compact Macs: steer a dandelion seed through a ruined clockwork greenhouse, ride the steam, gather sun motes, and plant the seed in the bed to open the next level. It is built with the [Retro68](https://github.com/autc04/Retro68) cross compiler.

The original target platform is a Macintosh Classic II (68030, 16 MHz, 512x342) under System 6 and System 7. The code is plain 68000 without a floating point unit, so it should also run on a Plus, SE or Classic; so far that was only tried on an emulated Plus.

<img src="docs/title.png" width="512" alt="The title screen, with the controls, the difficulty and the version">

<img src="docs/gameplay.png" width="512" alt="The seed drifts towards two cogs in the cellar of the greenhouse">

<img src="docs/boss.png" width="512" alt="The great clockwork on hard: one of the five cogs lies broken, and the next moth is coming">

## Getting the game

The best way to get the game is a release: download the files from the [releases page](https://github.com/michaelkamprath/puffseed-classic-mac/releases). Nothing has to be built. Each release has:

- `Puffseed.<version>.1440k.dsk` and `Puffseed.<version>.800k.dsk`, two floppy disk images with the application on them. They are not startup disks.
- `Puffseed.<version>.bin`, the application alone, as MacBinary.

To get it onto a Mac:

- **Floppy Emu:** copy either disk image to its SD card.
- **A real 1.44 MB disk:** write the 1440k image to a high density disk in a USB floppy drive with `dd`. The 800K image cannot be written that way: USB drives do not write the 800K format.
- **BlueSCSI and other ways:** copy the `.bin` file over and decode it on the Mac with a MacBinary tool such as StuffIt Expander.
- **In a web browser:** load a disk image at https://macemu.com/load-mac-file/. That machine is a colour Macintosh II with System 7.5.3, so it shows that the application starts, not how it looks or how fast it is on a compact Mac. This was not tried yet.

To build the game yourself instead, see [Build](#build).

## Status

**Version 0.2.2a**, which is the state of `main` and not a release; the latest release is 0.2.1. Five levels, the last one a boss fight, three difficulties, scoring with a best score for each difficulty, speech and sound effects. More levels, boss fights and mechanics are planned.

## Controls

| Keys | |
|---|---|
| Left / Right, or A / D | drift |
| Space, Up, W or Return | puff upwards (steam, motes and the bed refill your puffs) |
| Down or S | fold and dive |
| P | pause; P or Space resumes |
| Esc | to the title screen, and from there out of the game |
| Command-Q | quit |
| Command-S | sound on or off |
| Command-R | show the room guides, for changing rooms: a ruler for x along the bottom (0 to 399) and one for y along the right side (16 to 239), in the units that `core/rooms.c` uses, and the level and room in the corner between them, as that file names them: `L4 R11` is `obs11` |
| Command-F | show the speed: frames drawn and frames played in the last second, both 30 when the Mac keeps up, then D when the screen is written directly or Q when QuickDraw copies it |

On the title screen, left and right choose the difficulty: 8 puffs on easy, 6 on normal, 4 on hard, where the beetles, spiders and moths are also a little faster. To start at any level, hold Shift on the title and press 8 3 8, then 1 to 5.

Thorns, beetles, spiders, water drops, cogs and moths cost a seed. So does resting on a surface for more than about a second, because the seed takes root there. A moth flies after the light you carry, but a puff close to it blows it away. Blown into a cog, it breaks the cog.

The first four levels have 12 rooms and 18 motes each. The status line shows how many motes the bed needs; finishing a level with all 18 gives back one lost seed, up to four.

When the seed lands on the bed, the motes plant it: it glides to the middle of the bed, a ring of sparks leaves it, one for each mote you found and a gap for each you missed, turns, and draws together while the seed sinks into the soil. Then the plant grows. The last level has no motes to find and always shows the whole ring.

The menu bar is there on the title screen and hidden while a game is on. The game pauses when it is switched to the background or when a screen saver takes the screen. The best score of each difficulty, the difficulty and the sound setting are kept in the file "Puffseed Preferences" in the System Folder.

## Build

You need Retro68, built for 68K Macs. On macOS with Homebrew:

```
    brew install boost cmake gmp mpfr libmpc bison texinfo
    git clone --recursive https://github.com/autc04/Retro68.git
    mkdir Retro68-build && cd Retro68-build
    PATH=/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/texinfo/bin:$PATH \
        ../Retro68/build-toolchain.bash --no-ppc --multiversal
```

That builds binutils and GCC and takes a while. The `Makefile` reads the folders of your computer from a file `local.mk`, which git ignores, and stops without it. Copy `local.mk.example` to `local.mk` and set `RETRO68` in it to the `toolchain` folder that the build made. Then:

```
    make            # build/mac/Puffseed.bin, the application as MacBinary
    make disks      # build/Puffseed-1440k.dsk and build/Puffseed-800k.dsk
    make art        # draw the graphics again, after changing tools/gen_art.py
    make clean
```

The graphics (`core/art.c`, `mac/icon.r`) and the sounds (`mac/sounds.r`) are generated files that are kept in the repository, so a build needs only Retro68.

`make disks` writes the two floppy images to `build/Puffseed-1440k.dsk` and `build/Puffseed-800k.dsk`; `build/mac/Puffseed.bin` is the application as MacBinary. They are what a release holds, see [Getting the game](#getting-the-game). Publishing a GitHub release builds them and adds them to it.

`make screenshots` takes the three pictures at the top of this file again, into `docs`.

## Tests

`make test` builds the game core for this computer and runs:

- `tests/checks.py`: every wall and opening of every room, blocks at a room's entrance that would trap the seed, room data that reaches out of its room, the moths, the boss, the planting of the seed, the level select and more; that the picture never keeps a stray pixel, in every room and through whole games; and that every changed pixel is reported for copying to the screen.
- `tests/playbot.py`, a bot that plays whole games with the keys only, along a route through each room. It does not win every game. `make rates` prints how many of 24 games it wins on each difficulty; judge a change to the game by that, not by one game. It wins 5 and 2 whole games on easy and normal, and 21, 21, 20, 14 and 24 single levels on hard.

`make emu-test` runs the real application in [MAME](https://www.mamedev.org)'s emulated Macintosh Classic II, under System 6.0.8L and System 7.1, and Macintosh Plus, under System 6.0.8. It compares the title screen with the renderer's, taps Space three times very briefly and counts the puffs (no key press may be lost), and looks for stray pixels in the first room. MAME runs without a window and several times faster than the real machines. Before that it checks that the application file carries the Finder's flags for its icon, that it asks System 7 for Apple events, also in the background (two flags in its `SIZE` resource), and that the Finder of System 7.1 shows the game's icon when the disk image is put into the drive and opened, both as it is and write-protected. Last, Mac OS 8.1 on an emulated Quadra 800 starts the game and runs the AppleScript `tests/quit_puffseed.applescript` in Script Editor, which tells the game to quit with the Apple event that the Finder sends at Shut Down: the game must quit. That runs on the Quadra because the System 7.1 disk used here has neither the Apple Event Manager nor AppleScript.

It needs `brew install mame` and files that are not part of this repository, in the folder named by `MAC_EMULATION` in `local.mk`:

- `roms/`: the MAME ROM sets `macclas2`, `egret`, `macplus`, `mackbd_m0110a` and `macqd800`.
- `system/`: disk images of System 6.0.8L (1.44 MB), System 6.0.8 (800K), a System 7.1 hard disk and a hard disk with Mac OS 8.1 installed for a Quadra 800. `SETUPS` in `tools/emu_test.py` names the files it expects.

`tools/emu_test.py` runs one setup with keys and pictures of your choice, and with `--sound` it records what the Mac plays as a WAV file. `make shots` writes pictures of every room as the renderer draws them.

Sound in the emulator: the speech and the effects play under System 6.0.8L on the Classic II and under System 6.0.8 on the Plus. Under System 7 they could not be tested: the System 7.1 disk used here is a minimal installation for another model and cannot open a channel for sampled sound at all (error -204).

## Layout

- `core/` - the game, portable C without floating point: `game.c` the rules, `rooms.c` the rooms and levels as data, `render.c` the picture, `art.c` the graphics (generated).
- `mac/` - the Macintosh application around it: `main.c`, and the resources `puffseed.r`, `icon.r` and `sounds.r` (the last two generated).
- `tools/gen_art.py` - draws all graphics.
- `tools/gen_sounds.py` - makes `mac/sounds.r` from the speech data of the game's first version (see the credits); it needs that repository, and is only run to make the file again.
- `tools/make_disk.sh`, `tools/emu_test.py` - floppy images, and runs in MAME.
- `tests/` - the checks, the bot, and the window into the core that they use.

Adding a level needs no new code: its rooms and an entry in `ps_levels`, both in `core/rooms.c`.

## License and credits

Puffseed for the classic Macintosh is released under the [MIT license](LICENSE).

- Puffseed was first written for the [Minimal 64x4](https://github.com/slu4coder/Minimal-64x4-Home-Computer), a computer built from TTL chips. [That version](https://github.com/michaelkamprath/puffseed) is where the first five levels, the speech and the sound effects come from.
- Puffseed is heavily inspired by John Calhoun's classic Macintosh game Glider, whose [Glider 4 source code](https://github.com/softdorothy/Glider4) is available under the MIT license, Copyright (c) 2016 softdorothy. It is an original game rather than a port, and contains none of Glider's code, art, rooms, sounds or text.
- The application is compiled with [Retro68](https://github.com/autc04/Retro68) by Wolfgang Thaller and others. Its runtime library `libretro` and GCC's `libgcc`, parts of which are linked into the application, are under the GNU General Public License version 3 with the GCC Runtime Library Exception, which allows this use without putting the application under the GPL.
- A few routines of the C library [newlib](https://sourceware.org/newlib/) are linked into the application (`malloc`, `memcpy` and the like). Its [licenses](LICENSES/newlib-COPYING.NEWLIB.txt) are of the BSD kind.
- The Macintosh Toolbox headers and glue code are the [Multiversal Interfaces](https://github.com/autc04/multiversal), Copyright 2019 Wolfgang Thaller, under the [MIT license](LICENSES/Multiversal-MIT.txt).
- The speech was made for the Minimal 64x4 version with the Piper voice [en_US-norman-medium](https://huggingface.co/rhasspy/piper-voices/tree/main/en/en_US/norman/medium), trained on public domain recordings. `mac/sounds.r` holds it as that version's `tools/lpc.py` decodes it. That tool's model of the TMS5220 chip is based on the [MAME](https://github.com/mamedev/mame) project and is under the BSD-3-Clause license; it is not part of this repository or of the application, only its output is.
- The HFS floppy images are made with the copy of hfsutils by Robert Leslie that Retro68 builds. It is a build tool only.
