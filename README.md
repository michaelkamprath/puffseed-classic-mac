# Puffseed for the classic Macintosh

A version of [Puffseed](https://github.com/michaelkamprath/puffseed) for black and white compact Macs, built with the [Retro68](https://github.com/autc04/Retro68) cross compiler. Puffseed is an original game, first written for the Minimal 64x4 TTL computer: steer a dandelion seed through a ruined clockwork greenhouse, ride the steam, gather sun motes, and plant the seed in the bed to open the next level.

The target is a Macintosh Classic II (68030, 16 MHz, 512x342) under System 6 and System 7. The code is plain 68000 without a floating point unit, so it also runs on a Plus, SE or Classic; so far that was only tried on an emulated Plus.

## Status

**Version 0.2.0, stage 2 of 3: the port.** All five levels, three difficulties, the title screen, scoring and the secret level select of the original, with graphics drawn anew for the Mac's screen and the original's speech and sound effects. Stage 3 will add levels, boss fights and mechanics.

Everything here was tested on this computer and in emulated Macs only, except for the first toolchain test, which ran on a real Classic II. How it feels and sounds on the real machine is still to be judged.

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

The first four levels have 12 rooms and 18 motes each. The status line shows how many motes the bed needs; finishing a level with all 18 gives back one lost seed, up to four. The levels are those of the original, see its README, with more thorns, a cog and taller drafts in some rooms.

The menu bar is there on the title screen and hidden while a game is on. The game pauses when it is switched to the background or when a screen saver takes the screen. The best score of each difficulty, the difficulty and the sound setting are kept in the file "Puffseed Preferences" in the System Folder.

## How the port was made

- **The rooms keep the original's layout.** A room is still 400 by 224 units, and a unit is drawn 1.28 pixels wide and 1.4 pixels high, which fills the 512x342 screen below a status line of 28 pixels. The reasons: the original's rooms, routes and distances were tuned by many test games, and all of that carries over unchanged, so the port can be checked against the original with the same checks and the same bot. A unit is taller than wide because the original's pixels were, too. The graphics are not enlarged copies: every shape is drawn again at the Mac's resolution. New rooms for stage 3 can use the same units.
- **Time is converted.** The original runs at about 41.5 frames a second (measured in its emulator: 39 to 45, depending on the room). This game runs at 30, two ticks of the Mac's clock, with speeds, accelerations and durations converted so that a puff lifts the seed as far and everything is as fast. The check "timing" compares eleven such measures with the original's; all agree within 1%.
- **The screen is written directly.** On a real Classic II, QuickDraw's `CopyBits` took two to three times as long as in the emulator, too long for sprites. So the game draws into a bitmap of its own and copies only what changed straight into screen memory. On screens that are not black and white, `CopyBits` does that copy.
- **The speech is the original's.** Its TMS5220 data is decoded to what the chip would say and stored as Mac sounds.

## Build

You need Retro68, built for 68K Macs. On macOS with Homebrew:

```
    brew install boost cmake gmp mpfr libmpc bison texinfo
    git clone --recursive https://github.com/autc04/Retro68.git
    mkdir Retro68-build && cd Retro68-build
    PATH=/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/texinfo/bin:$PATH \
        ../Retro68/build-toolchain.bash --no-ppc --multiversal
```

That builds binutils and GCC and takes a while. The `Makefile` expects the result in `~/Development/Tools/Retro68-build/toolchain`; set `RETRO68` if yours is elsewhere. Then:

```
    make            # build/mac/Puffseed.bin, the application as MacBinary
    make disks      # build/Puffseed-1440k.dsk and build/Puffseed-800k.dsk
    make art        # draw the graphics again, after changing tools/gen_art.py
    make clean
```

The graphics (`core/art.c`, `mac/icon.r`) and the sounds (`mac/sounds.r`) are generated files that are kept in the repository, so a build needs only Retro68.

## Getting it onto a Mac

Each GitHub release has the files ready-made: `Puffseed.<version>.1440k.dsk` and `Puffseed.<version>.800k.dsk`, the two floppy images, and `Puffseed.<version>.bin`, the application as MacBinary. To build them yourself, `make disks` writes the two HFS floppy images that hold the application. They are not startup disks.

- **Floppy Emu:** copy either image to its SD card.
- **A real 1.44 MB disk:** write `build/Puffseed-1440k.dsk` to a high density disk in a USB floppy drive with `dd`. The 800K image cannot be written that way: USB drives do not write the 800K format.
- **BlueSCSI and other ways:** copy `build/mac/Puffseed.bin` over and decode it on the Mac with a MacBinary tool such as StuffIt Expander.

If the Mac has seen an older version of the game, it may go on showing that version's icon: the Finder remembers the first icon it sees for an application. Restart the Mac. If a copy is on a hard disk, replace it too and rebuild the desktop (hold Command and Option while the Finder starts).
- **In a web browser:** load an image at https://macemu.com/load-mac-file/. That machine is a colour Macintosh II with System 7.5.3, so it shows that the application starts, not how it looks or how fast it is on a compact Mac. This was not tried yet.

The application wants 640K of memory. It starts with 320K, but then some or all sounds are missing.

## Tests

`make test` builds the game core for this computer and runs:

- `tests/checks.py`, the checks of the original, ported: every wall and opening of every room, blocks at a room's entrance that would trap the seed, room data that reaches out of its room, the moths, the boss, the level select and more; that the picture never keeps a stray pixel, in every room and through whole games; and that every changed pixel is reported for copying to the screen.
- `tests/playbot.py`, the original's bot with its routes, which plays whole games with the keys only. It does not win every game. `make rates` prints how many of 24 games it wins on each difficulty; judge a change to the game by that, not by one game. On this version it wins 11 and 7 whole games on easy and normal, and 21, 21, 22, 12 and 23 single levels on hard. The original's bot won 13 and 7, and 16, 21, 20, 9 and 24.

`make emu-test` runs the real application in [MAME](https://www.mamedev.org)'s emulated Macintosh Classic II, under System 6.0.8L and System 7.1, and Macintosh Plus, under System 6.0.8. It compares the title screen with the renderer's, taps Space three times very briefly and counts the puffs (no key press may be lost), and looks for stray pixels in the first room. MAME runs without a window and several times faster than the real machines. Before that it checks that the application file carries the Finder's flags for its icon, and that the Finder of System 7.1 shows the game's icon when the disk image is put into the drive and opened, both as it is and write-protected.

It needs `brew install mame` and files that are not part of this repository, in the folder named by `MAC_EMULATION` (default `~/Development/Tools/mac-emulation`):

- `roms/`: the MAME ROM sets `macclas2`, `egret`, `macplus` and `mackbd_m0110a`.
- `system/`: disk images of System 6.0.8L (1.44 MB), System 6.0.8 (800K) and a System 7.1 hard disk. `SETUPS` in `tools/emu_test.py` names the files it expects.

`tools/emu_test.py` runs one setup with keys and pictures of your choice, and with `--sound` it records what the Mac plays as a WAV file. `make shots` writes pictures of every room as the renderer draws them.

Sound in the emulator: the speech and the effects play under System 6.0.8L on the Classic II and under System 6.0.8 on the Plus. Under System 7 they could not be tested: the System 7.1 disk used here is a minimal installation for another model and cannot open a channel for sampled sound at all (error -204).

An emulator cannot replace the real machine: it tells nothing certain about speed, sound or the feel of the keys. MAME's Classic II was two to three times too fast at QuickDraw copies.

## Layout

- `core/` - the game, portable C without floating point: `game.c` the rules, `rooms.c` the rooms and levels as data, `render.c` the picture, `art.c` the graphics (generated).
- `mac/` - the Macintosh application around it: `main.c`, and the resources `puffseed.r`, `icon.r` and `sounds.r` (the last two generated).
- `tools/gen_art.py` - draws all graphics.
- `tools/gen_sounds.py` - converts the original's speech; needs the original repository, and is only run to make `mac/sounds.r` again.
- `tools/make_disk.sh`, `tools/emu_test.py` - floppy images, and runs in MAME.
- `tests/` - the checks, the bot, and the window into the core that they use.

Adding a level needs no new code: its rooms and an entry in `ps_levels`, both in `core/rooms.c`.

## License and credits

Puffseed for the classic Macintosh is released under the [MIT license](LICENSE).

- Puffseed is heavily inspired by John Calhoun's classic Macintosh game Glider, whose [Glider 4 source code](https://github.com/softdorothy/Glider4) is available under the MIT license, Copyright (c) 2016 softdorothy. It is an original game rather than a port, and contains none of Glider's code, art, rooms, sounds or text.
- The application is compiled with [Retro68](https://github.com/autc04/Retro68) by Wolfgang Thaller and others. Its runtime library `libretro` and GCC's `libgcc`, parts of which are linked into the application, are under the GNU General Public License version 3 with the GCC Runtime Library Exception, which allows this use without putting the application under the GPL.
- A few routines of the C library [newlib](https://sourceware.org/newlib/) are linked into the application (`malloc`, `memcpy` and the like). Its [licenses](LICENSES/newlib-COPYING.NEWLIB.txt) are of the BSD kind.
- The Macintosh Toolbox headers and glue code are the [Multiversal Interfaces](https://github.com/autc04/multiversal), Copyright 2019 Wolfgang Thaller, under the [MIT license](LICENSES/Multiversal-MIT.txt).
- The speech was made for the original game with the Piper voice [en_US-norman-medium](https://huggingface.co/rhasspy/piper-voices/tree/main/en/en_US/norman/medium), trained on public domain recordings. `mac/sounds.r` holds it as the original's `tools/lpc.py` decodes it. That tool's model of the TMS5220 chip is based on the [MAME](https://github.com/mamedev/mame) project and is under the BSD-3-Clause license; it is not part of this repository or of the application, only its output is.
- The HFS floppy images are made with the copy of hfsutils by Robert Leslie that Retro68 builds. It is a build tool only.
