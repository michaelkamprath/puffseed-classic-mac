# Repository Guidelines

Puffseed for the classic Macintosh is a C game for compact black and white Macs, cross-compiled with Retro68. Read `README.md` first for the controls, the build, the tests and the layout. This file holds what is easy to get wrong.

## Ground rules

- Puffseed is an original game inspired by Glider, and the Mac is Glider's home. Do not copy Glider's code, art, rooms, sounds or text into it.
- The original game is at <https://github.com/michaelkamprath/puffseed>. Do not change that repository, and do not build in it: copy it first.
- Never commit or push. Stage the changes, say what is ready, and suggest a commit message that starts with a short imperative line. The human developer will review code before commits.
- Never use git worktrees.
- Say what was only tested in an emulator. It cannot replace the real hardware, and only a person can judge feel and sound.
- Report faithfully: if something fails or was skipped, say so.

## Target

- The machine that must be right is a Macintosh Classic II: 68030, 16 MHz, 512x342 in black and white, System 6 and System 7. The Classic II does not start plain System 6.0.8; it needs 6.0.8L.
- Build for the plain 68000 without a floating point unit (`-m68000 -msoft-float` in `CMakeLists.txt`), so that a Plus, SE or Classic can run it too.
- Use only Toolbox calls that System 6 has. Retro68's Multiversal Interfaces lack some names (`initMono`, `suspendResumeMessage`, the `LMGet...` accessors); `mac/main.c` defines what it needs. Low-memory globals are read at their addresses, which is why `--param=min-pagesize=0` is among the compiler flags.

## The core

- `core/` must stay portable: no Toolbox, no floating point, no `int` where the size matters (it is 32 bits on both sides, `short` and `long` are used). The tests compile it for this computer.
- Coordinates are the original's units: a room is 400 wide, rows 16 to 239; walls and spikes are built on a grid of 8. Positions are fixed point with 8 fraction bits. Hit boxes use x in half units, as the original did. Only `render.c` knows pixels.
- The game runs at 30 frames a second, the original at about 41.5. `game.c` converts with `UNITS()`, `FRAMES()` and the constants at its top; read the comment there before adding anything that moves or waits. Objects keep their age in frames of the original, so rules like "every 4th frame" read as in the original.
- When you change a speed or a duration, run `tests/checks.py timing`. It compares with the original's values.
- Rooms are data in `core/rooms.c`; its comment lists the rules for rooms and describes every command. Adding a level must not need new code.
- Every place and size in the room data is in those same units: x from the left edge (0 to 399), y (16 to 239), widths and heights. There are no columns, halved values or counts of pairs any more; the code that reads a room halves an x where a zone needs it. The check `room_data` reads `core/rooms.c` and fails when something reaches out of the room, is off the grid of 8 it is built on, uses a mote number twice or overfills a room.
- The original's room format is different, and so are the numbers in the backports documents: there a column is x / 8, a mote's and a beetle's place is x / 2, and a count of thorns is width / 16. A row of spikes with an odd number of columns is one command here and two overlapping ones there. Convert when a room goes from one to the other.
- Finishing a level gives a lost seed back only when all of its motes were found, not just the ones the bed needs. `start_level` counts the motes in the level's rooms (`motes_in_level`), so a new level needs no number for that. The check `extra_seed` holds the rule.

## The picture

- `render.c` restores the areas of the old sprites, draws the new ones and lists what changed. Anything that changes the screen must go through that: the checks `clean_screen`, `clean_game` and `dirty` fail when a pixel is left behind or not reported.
- A bit of 1 is black. The game is light on dark, so "ink" is white.
- Rez does not tell CMake which files `mac/puffseed.r` includes. `CMakeLists.txt` names `icon.r` and `sounds.r` as its dependencies; without that, a build went on carrying the old icon after `make art`, and the owner saw the old icon on the real machine for several builds. A new included file has to be added there. The check `icons` in `tests/emu_checks.py` compares the application's icons with `mac/icon.r`.
- `core/art.c` and `mac/icon.r` are generated. Change `tools/gen_art.py` and run `make art`. `tools/gen_art.py sheet.png` writes a picture of all graphics to look at.
- A lantern's flame flickers: `render.c` draws one of the pictures `ps_flames` into the lamp's glass, in the background, whenever the shape changes. The shape comes from the game's `frame_count`, never from a clock of the renderer, so that a picture drawn from scratch shows the same flame; the checks compare with such a picture. The lanterns of a room are 5 steps apart in `flame_order`, which is chosen so that no shape repeats 5 or 10 steps on. The check `lanterns` holds that.
- Every 5 seconds, give or take 2, one large star of the night sky twinkles: it grows for a fifth of a second. It works like the flames (drawn into the background, timed by `frame_count`). Only stars whose surroundings show nothing but the star take part, and the list is made again when a decal joins the room, so that a twinkle never draws over scenery. The check `twinkle` holds that.
- A spider is drawn exactly on the thread of its column (`draw_object`), not where its position rounds to: its sprite has the thread in columns 14 and 15.
- A draft shows as dust that blows the way it pushes (`draw_dust`): specks placed by `frame_count`, drawn over the room each frame, behind the sprites. The whole area of the draft is restored and shown each frame as one rectangle. The check `draft` holds the direction.
- Thorns (`C_THORN`, `C_HANG`) are drawn as iron spikes, one to every 8 units of their width (`ps_spikes`), in a height that follows the place across the room, so the same place always gets the same spike.
- A jammed cog breaks in three along uneven cracks. The upper third and the moth become decals; the two lower thirds are objects (`PS_OBJECT_HALF`) that swing outwards and fall. Nothing turns a picture while the game plays, so `tools/gen_art.py` draws each lower piece at 8 angles (`ps_pieces`), all in one frame per side whose place from the cog is `ps_piece_origin`. The pieces do not hurt the seed, as the falling half did not. The check `cog_breaks` holds the motion.
- A wisp of steam starts inside its vent's mouth, and `ps_vent_front`, the near side of the rim with the pipe, is drawn over the wisps each frame, before all other sprites. The wisps are only a picture; the zone lifts the seed.
- The room guides (Command-R, `ps_show_guides`) are a ruler for x and one for y, in the units of `core/rooms.c`, and the level and room number, for whoever changes that file. They are drawn into the background by `render.c`, not by QuickDraw on top, so they cost nothing per frame and sprites pass over them; switching them draws the room anew. The check `guides` holds where the ticks are and that nothing is left behind.
- The top 20 rows of the title screen stay free of text: the menu bar covers them on a compact Mac.

## The Mac layer

- Measured on the real Classic II with System 7.5.3: one `CopyBits` of the whole screen takes 5.6 ticks, of 32x32 pixels 0.37 ticks. MAME's Classic II needed 2.5 and 0.11. So never use QuickDraw in a frame, and do not trust MAME's speed; the speed meter (Command-F) on the real machine is the measure.
- The screen is written directly when it is black and white. The Classic II's screen is at an address that does not fit in 24 bits: with 32-bit addressing on (the low-memory byte `MMU32Bit`) it is written as it is, without it `SwapMMUMode` switches the addressing around each copy. On other screens `CopyBits` copies the changed areas, and that is slow: on the real Classic II under System 7.5.3 it drew 12 of 30 frames, when the first version took that path by mistake. The speed meter shows D or Q for the path in use; the emulator kept 30 frames either way, so only that letter tells.
- A screen saver such as After Dark takes the screen over without changing any window's visible region ("After Dark does not draw into a window", its programmer's manual says), so `play_area_is_clear` below does not see it. The saver says so itself: After Dark 2.0 and later, and other savers that follow it, install the Gestalt selector `SAVR`, whose answer has bit 0 for "turned on", bit 1 for "asleep", bit 2 for "asleep in demo mode", bit 3 for "asleep behind a password" (source: the Gestalt selectors list at rgaros.nl, after Berkeley Systems' `AfterDarkGestalt.h`). Bit 4 is said to forbid drawing between the saver's frames. The real Classic II with After Dark answered 0x01 while awake, 0x13 while asleep and 0x11 after it woke up: bit 4 stays set, so only bits 1 to 3 count as asleep. Counting bit 4 froze the game after the saver had gone; the check `screen_saver` holds those answers. The reading is in `mac/screen_saver.h`, without Toolbox, so that the tests can call it. While `screen_saver_is_asleep`, the main loop draws nothing, pauses a game and waits for events, as it does in the background. Do not replace this with guesses from the contents of screen memory or from how long no key was pressed: the first was rejected as a hack, the second sent the idle title through `CopyBits` at 11 frames a second. `SAVC` answers with a pointer to a routine that controls the saver; the game does not call it.
- Writing to screen memory goes past the Window Manager. Before each frame `play_area_is_clear` asks the window's visible region whether something lies in front; if so, that frame goes through `CopyBits`, which clips. Keep every direct write behind that test.
- The menu bar is hidden by enlarging the desktop region; `CalcVis` then makes the window's visible region follow. Do not hide and show the window for that: it showed the desktop and a white window for a moment between the title and a room. The emulator check `flash` takes 24 pictures of that moment. Activate events can still arrive at any time: do not pause the game on those.
- A key press shorter than a frame is caught by its key-down event (`keys_tapped`); held keys come from `GetKeys`. Keep both.
- Sound must never stall the game: a sound is queued with `SndDoCommand` and never waited for, and a missing sound or channel is skipped. Do not use `SndPlay` with the game's own channel: on the Plus under System 6.0.8 it stayed silent.
- The System 7.1 disk for the emulator cannot open a sampled sound channel (`SndNewChannel` returns -204, it is a minimal installation for a Quadra). That is the disk, not the game: sound under System 7 has to be heard on the real machine.
- In a `MENU` resource the lowest bit of the flags is the first item, not the menu. Quit was disabled once by flags that were off by one, and a disabled item ignores its Command key. The check `menus` reads the resource file for this.
- Never touch a disk while the player can see the picture move. The preferences are written when a game starts or ends and when the application quits; writing them at each change of the skill stalled the title screen on the real machine, which no emulator showed.
- The application file needs two of the Finder's flags, which Rez cannot set: `tools/set_finder_flags.sh` sets them in the MacBinary file after each build, and `hcopy -m` carries them onto the disk images. "Has a bundle" (0x2000) makes the Finder read the `BNDL` and its icon. The emulator's System 7.1 showed the icon without the flag, and it is not known whether the real 7.5.3 needs it; System 6 is said to. "Has a custom icon" (0x0400) makes System 7 show the icon that the file itself holds as resources -16455, which `tools/gen_art.py` writes into `mac/icon.r` beside the bundle's 128. That needs no desktop database: on a write-protected floppy the Finder can record no bundle and showed a plain application, in the emulator, until the file had this. The checks `flags` and `icon` in `tests/emu_checks.py` hold both; `icon` opens the disk image in the Finder, unlocked and locked.
- The Finder remembers the first icon it sees for an application, by creator (`PfSd`), and shows it for every copy. Seen in the emulator under System 7.1: after a floppy with one build was put away, the floppy with the next build showed the old icon until the Mac restarted; and a copy on the hard disk decided the icon of the copy on a floppy. A floppy alone left nothing behind after a restart. Keep that in mind before calling an old icon a fault of the build.
- A static text in a dialog holds at most 255 characters; Rez cuts the rest off without a warning. A word that is wider than the text's area, such as a web address, is broken in the middle; the About box is as wide as it is so that its address stays whole. The emulator cannot choose from a menu, so to see the About box there, build with `-DCMAKE_C_FLAGS=-DPS_ABOUT_AT_START`: the application then shows it as soon as it starts.
- The version is in `core/render.h` and three times in `mac/puffseed.r`. The check `version` compares them.

## Sound

- `mac/sounds.r` is generated by `tools/gen_sounds.py` from the original's `src/speech.min64x4`. The phrases there were chosen by ear from many takes and partly joined by hand: never record them again, only decode them.
- A resource is 128 plus its `PS_SOUND_` number. The numbers are also the priorities, see `play_sound` in `mac/main.c`: phrases and tunes cut in, a mote may replace a puff, a puff waits for everything.
- Only a person can judge how it sounds.

## Build and test

- `make` builds `build/mac/Puffseed.bin`, `make disks` the floppy images, `make test` the checks and the bot on this computer, `make emu-test` the checks in MAME.
- The folders of a computer (`RETRO68`, the toolchain, and `MAC_EMULATION`) are in `local.mk`, which git ignores; `make` stops with an explanation when that file is missing. `local.mk.example` is the pattern, and the release workflow copies it. Never write the folders of someone's computer into a tracked file. The Python tools take both from the environment, which `make` sets; run by hand they fall back to folders in the home folder.
- When you fix a bug, first add a check that fails because of it.
- The bot does not win every game, and any change to the game gives each random seed a different game. A lost game in `make test` stops it, but is not proof of a bug. Do not just pick another seed: compare `make rates` before and after, over 24 games per difficulty, and change `GAMES` in the `Makefile` only if the rates have not dropped.
- After changing a room, update its route in `ROUTES` in `tests/playbot.py`.
- `tests/api.h` lists the fields the tests can read; `tests/core.py` reads the names from that file, one per line.
- `tools/emu_test.py SETUP --shot SECONDS --hold START:END:KEY` runs one setup; with `--floppy IMAGE` the system starts into its Finder and the image goes into the drive once the Finder is there (a floppy that is in the drive at power-on is thrown out as a startup disk without a system). In the Finder, typing a name's first letter selects an icon and Command-O opens it, which is all the script's keys can do there; `--sound` records the Mac's sound and prints the seconds that have some. Look at the pictures it writes: a run that ends without an error proves nothing about what was on the screen.
- Run MAME only through that script or with the same options. Without `SDL_VIDEODRIVER=dummy` it takes over the whole screen of the person at the computer.
- The key names differ by machine: "Right Arrow" on the Classic II, "Cursor Right" on the Plus; letters are "f  F". The keyboard of the Plus misses taps of 1/60 second by itself.
- The times in `SETUPS` are when the title is on the screen. A larger application loads longer from a floppy: when the emulator checks fail at the title, look at a picture first.
- The HFS tools keep the mounted volume in `~/.hcwd`. Do not run two of them, or two `emu_test.py`, at the same time.
- On a System 6 floppy the script starts the application by giving it the Finder's place and name. Changing the shell name in the boot blocks worked with 6.0.8L on the Classic II but not with 6.0.8 on the Plus.
- ROM sets and system disks stay outside the repository, in `MAC_EMULATION`. Never add them to it.

## Releases

- Publishing a GitHub release starts `.github/workflows/release-disk-images.yml`. It runs `make test`, builds the disk images in Retro68's Docker image `ghcr.io/autc04/retro68` and adds them to the release.
- The tag of the release has to match the version on the title screen (`v0.2.0` for `V0.2.0` in `core/render.h`), or the workflow stops. Change the version there and in `mac/puffseed.r` before a release; the check `version` compares them. Then run `make screenshots`: the picture of the title in `README.md` shows the version, and the check `title_picture` fails while `docs/title.png` is not the title as it is. The other two pictures in `docs` are not checked; take them again when the look of the game changes. `make screenshots` also writes `docs/social-preview.png`, 1280 x 640, the picture GitHub shows where the repository is shared; GitHub does not read it from the repository, the owner uploads it in the repository's settings (Social preview).
- The workflow uses the latest Retro68 image, not a fixed one. If a release build fails in the compiler and not in this code, look there first.
- `make test` has to run on Linux as well as on macOS for that: keep `tests/build_native.sh` free of flags that only one of them knows.

## Style

- C with descriptive snake_case names. Python follows PEP 8 with lines of at most 79 characters and uses only the standard library.
- Markdown has no hard line wraps.
- Keep licences in order: name the source of anything that is not original in the README's credits, and add the licence texts they require to `LICENSES/`.
- When the build targets or tests change, update `README.md` too.
