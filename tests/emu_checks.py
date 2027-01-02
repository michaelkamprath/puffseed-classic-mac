#!/usr/bin/env python3
"""Checks of the real application, running in emulated Macintoshes.

Usage: emu_checks.py [setup...], the setups of tools/emu_test.py.
Without one, all of them run.

Each setup boots a system disk in MAME with the application on it,
presses keys and takes pictures of the screen. The pictures are compared
with what the renderer draws on this computer:

  title    the title screen must look as the renderer draws it
  taps     three short taps on Space must cost three puffs: no key
           press may be lost. A tap is 1/60 second, half a frame of the
           game; the keyboard of the Plus itself misses those, so there
           it is 1/20 second
  clean    in the first room, nothing may stay on the screen that is
           not part of the room
  quit     Command-Q during a game must end it (only where the game was
           started from the Finder)

Before the setups, without an emulator:

  flags    the application file must carry the Finder's flags "has a
           bundle" and "has a custom icon", and its MacBinary header
           must be whole. Without the first, the Finder of System 6
           shows no icon of the game's own; without the second, that of
           System 7 shows none on a locked disk
  icons    the application file must hold every icon of mac/icon.r as
           it is there now. The build once kept the old ones, because
           it did not see that the file had changed
  size     the application's SIZE resource must say that it takes
           high-level events, and that it can work in the background.
           Without the first, System 7 gives it no Apple events, and no
           other program can tell it to quit; without the second, it
           gets them only when it is in front again
  icon     System 7 starts into its Finder, the 1.44 MB disk image is
           put into the drive and opened: the application must show the
           icon of mac/icon.r. Once with the disk as it is and once
           with it write-protected
  apple_quit  Mac OS 8.1 on a Quadra 800 starts the game and opens
           tests/quit_puffseed.applescript in Script Editor, in front
           of the game; Command-R runs it. The script tells the game to
           quit, with the Apple event that the Finder sends at Shut
           Down. The game must be there before and gone after. The
           System 7.1 disk cannot do this: it is a minimal installation
           without the Apple Event Manager

An emulator cannot replace the real machine. These checks show that
the application starts and draws under a real ROM and System, not how
fast it is or how it sounds.
"""

import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tools"))
import core  # noqa: E402
import emu_test  # noqa: E402

MENU_BAR = 20
STATUS_LINE = 28


def read_png(path):
    """Return the picture as rows of booleans: True is a white pixel."""
    with open(path, "rb") as file:
        data = file.read()
    position, packed = 8, b""
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position:position + 8])
        body = data[position + 8:position + 8 + length]
        if kind == b"IHDR":
            width, height, depth, colour = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT":
            packed += body
        position += 12 + length
    assert depth == 8 and colour in (0, 2, 6), (depth, colour)
    size = {0: 1, 2: 3, 6: 4}[colour]
    raw = zlib.decompress(packed)
    stride = width * size
    rows, previous = [], bytes(stride)
    for y in range(height):
        start = y * (stride + 1)
        kind = raw[start]
        line = bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride):
            left = line[i - size] if i >= size else 0
            up = previous[i]
            corner = previous[i - size] if i >= size else 0
            if kind == 1:
                line[i] = (line[i] + left) & 255
            elif kind == 2:
                line[i] = (line[i] + up) & 255
            elif kind == 3:
                line[i] = (line[i] + (left + up) // 2) & 255
            elif kind == 4:
                guess = left + up - corner
                nearest = min((abs(guess - left), 0, left),
                              (abs(guess - up), 1, up),
                              (abs(guess - corner), 2, corner))[2]
                line[i] = (line[i] + nearest) & 255
        previous = bytes(line)
        rows.append([line[x * size] > 127 for x in range(width)])
    return rows


def rendered(game, background=False):
    """Return what the renderer draws for a game, as read_png does."""
    screen = core.Screen()
    screen.render(game)
    words = screen.words(background)
    return [
        [not words[y * core.ROW_WORDS + (x >> 4)] >> (15 - (x & 15)) & 1
         for x in range(core.WIDTH)]
        for y in range(core.HEIGHT)
    ]


def differences(picture, expected, first_row, masks=()):
    """Return the pixels that differ, outside the masked rectangles."""
    found = set()
    for y in range(first_row, core.HEIGHT):
        for x in range(core.WIDTH):
            if picture[y][x] == expected[y][x]:
                continue
            # the Macintosh rounds the corners of its screen
            if min(x, core.WIDTH - 1 - x) + min(y, core.HEIGHT - 1 - y) < 5:
                continue
            if any(left <= x < right and top <= y < bottom
                   for left, top, right, bottom in masks):
                continue
            found.add((x, y))
    return found


def unit_rect(left, top, right, bottom):
    """Return a rectangle in units of the game as pixels, with a margin."""
    return (int(left * 1.28) - 2, int(28 + (top - 16) * 1.4) - 2,
            int(right * 1.28) + 3, int(28 + (bottom - 16) * 1.4) + 3)


FLASH_SHOTS = 24


def check_setup(name):
    """Run all checks on one setup; return the failures."""
    setup = emu_test.SETUPS[name]
    ready = setup["ready"]
    keys = setup["keys"]
    holds = [
        (ready + 4, ready + 4.3, "Space"),      # start the game
        # three short taps
        (ready + 6, ready + 6 + setup["tap"], "Space"),
        (ready + 6.5, ready + 6.5 + setup["tap"], "Space"),
        (ready + 7, ready + 7 + setup["tap"], "Space"),
        (ready + 8.2, ready + 9.5, keys["right"]),
        (ready + 9.6, ready + 9.9, "Space"),
        (ready + 10.2, ready + 11.2, keys["left"]),
    ]
    shots = [ready + 3, ready + 8, ready + 10, ready + 12]
    quits = setup["launch"] == "startup"
    if quits:
        # Command-Q during the game must lead back to the Finder. On the
        # floppies the game is in the Finder's place and starts again.
        holds += [(ready + 13, ready + 14, "Command"),
                  (ready + 13.3, ready + 13.6, "q  Q")]
        shots.append(ready + 18)
    # many pictures while the title gives way to the first room
    flash_shots = [ready + 4 + index / 30 for index in range(FLASH_SHOTS)]
    by_time = dict(zip(
        sorted(shots + flash_shots),
        emu_test.run_setup(name, shots + flash_shots, holds)))
    pictures = [read_png(by_time[shot]) for shot in shots]
    flashes = [read_png(by_time[shot]) for shot in flash_shots]
    title, tapped, first, second = pictures[:4]
    failures = []
    if quits:
        # the desktop is half white, the game is mostly black
        white = sum(sum(row) for row in pictures[4][MENU_BAR:])
        if white < 0.3 * core.WIDTH * (core.HEIGHT - MENU_BAR):
            failures.append("quit: the game is still there after Command-Q")

    # from the title to the room, the screen must never flash white:
    # both are mostly black
    brightest = max(
        sum(sum(row) for row in picture[MENU_BAR:])
        for picture in flashes)
    share = brightest / (core.WIDTH * (core.HEIGHT - MENU_BAR))
    if share > 0.3:
        failures.append(f"flash: {share:.0%} of the screen was white "
                        "while the game started")

    # the title: only the creatures may differ
    game = core.Game()
    game.frame()
    wrong = differences(title, rendered(game), MENU_BAR)
    if len(wrong) > 2500:
        failures.append(f"title: {len(wrong)} pixels differ")

    # the puffs that are left of six: a full one is lit at its left edge
    left = sum(tapped[11][161 + 12 * index] for index in range(6))
    if left != 3:
        failures.append(f"taps: {left} puffs left of 6 after 3 taps")

    # the first room: what differs in both pictures stays on the screen
    game = core.Game(level=0)
    room = rendered(game, background=True)
    masks = [
        unit_rect(120, 16, 136, 240),   # the two columns of steam
        unit_rect(336, 16, 352, 240),
        unit_rect(328, 40, 344, 56),    # the mote
        (253, 59, 269, 74),             # the lantern's flame, in pixels
    ]
    stuck = (differences(first, room, STATUS_LINE, masks)
             & differences(second, room, STATUS_LINE, masks))
    if stuck:
        failures.append(f"clean: {len(stuck)} stray pixels, such as "
                        f"{sorted(stuck)[:5]}")
    moved = len(differences(first, room, STATUS_LINE, masks))
    if not 20 < moved < 2500:
        failures.append(f"clean: {moved} pixels differ from the room; "
                        "expected the seed and nothing else")
    return failures


# in the high byte of the Finder's flags
FINDER_FLAGS = {0x20: "2000, has a bundle", 0x04: "0400, has a custom icon"}


def check_flags():
    """The application's MacBinary header must have the icon's flags."""
    import binascii

    with open(emu_test.APPLICATION, "rb") as file:
        header = file.read(128)
    failures = [
        "flags: the Finder's flags are %02x%02x, without %s"
        % (header[73], header[101], name)
        for flag, name in FINDER_FLAGS.items() if not header[73] & flag
    ]
    stored = struct.unpack(">H", header[124:126])[0]
    if stored != binascii.crc_hqx(header[:124], 0):
        failures.append("flags: the header's checksum is wrong")
    return failures


def resources(path):
    """Return the resources of a MacBinary file: (type, number): data."""
    with open(path, "rb") as file:
        data = file.read()
    data_length, fork_length = struct.unpack(">II", data[83:91])
    start = 128 + (data_length + 127) // 128 * 128
    fork = data[start:start + fork_length]
    data_offset, map_offset = struct.unpack(">II", fork[:8])
    types = map_offset + struct.unpack(
        ">H", fork[map_offset + 24:map_offset + 26])[0]
    found = {}
    for index in range(struct.unpack(">H", fork[types:types + 2])[0] + 1):
        kind, last, first = struct.unpack(
            ">4sHH", fork[types + 2 + index * 8:types + 10 + index * 8])
        for item in range(last + 1):
            entry = types + first + item * 12
            number = struct.unpack(">h", fork[entry:entry + 2])[0]
            place = data_offset + struct.unpack(
                ">I", b"\0" + fork[entry + 5:entry + 8])[0]
            size = struct.unpack(">I", fork[place:place + 4])[0]
            found[kind.decode("mac_roman"), number] = fork[
                place + 4:place + 4 + size]
    return found


def check_icons():
    """The application must hold the icons of mac/icon.r, unchanged."""
    import re

    built = resources(emu_test.APPLICATION)
    with open(ICON_FILE) as file:
        source = file.read()
    failures = []
    for kind, number, body in re.findall(
            r"data '(....)' \((-?\d+)\) \{(.*?)\}", source, re.S):
        wanted = bytes.fromhex("".join(re.findall(r'\$"(\w+)"', body)))
        if built.get((kind, int(number))) != wanted:
            failures.append(
                f"icons: {kind} {number} of the application is not the "
                "one of mac/icon.r")
    return failures


# in the first word of a SIZE resource
SIZE_FLAGS = {
    0x0040: "isHighLevelEventAware: System 7 sends the game no Apple "
            "events",
    0x1000: "canBackground: an Apple event waits until the game is in "
            "front, and who sent it gives up",
}


def check_size():
    """The application must ask for Apple events, also in the background."""
    size = resources(emu_test.APPLICATION).get(("SIZE", -1))
    if size is None:
        return ["size: the application has no SIZE resource -1"]
    flags = struct.unpack(">H", size[:2])[0]
    return ["size: the flags are %04x, without %04x, %s"
            % (flags, flag, why)
            for flag, why in SIZE_FLAGS.items() if not flags & flag]


FINDER_SETUP = "classic2-system7"
DISK_IMAGE = os.path.join(os.path.dirname(HERE), "build",
                          "Puffseed-1440k.dsk")
ICON_FILE = os.path.join(os.path.dirname(HERE), "mac", "icon.r")


def large_icon():
    """Return the picture of ICN# 128 as 32 rows: True is white."""
    import re

    with open(ICON_FILE) as file:
        resource = re.search(r"data 'ICN#' \(128\) \{(.*?)\}", file.read(),
                             re.S).group(1)
    words = [int(word, 16) for word in re.findall(r'\$"(\w{8})"', resource)]
    return [[not word >> (31 - x) & 1 for x in range(32)]
            for word in words[:32]]


def check_icon():
    """The Finder must show the game's own icon for it on a floppy.

    The floppy goes in when the Finder is there; typing its first
    letter selects it and Command-O opens it. A locked floppy is the
    hard case: the Finder cannot record the application's bundle on
    it, so only the custom icon of the file itself shows there. The Finder keeps the
    first icon it sees for an application until the Mac restarts, so
    this needs a system that has not seen the game before, as here.
    """
    if not os.path.exists(DISK_IMAGE):
        return ["icon: build the disk images first: make disks"]
    ready = emu_test.SETUPS[FINDER_SETUP]["ready"]
    holds = [
        (ready + 8, ready + 8.3, "p  P"),
        (ready + 10, ready + 11, "Command"),
        (ready + 10.3, ready + 10.6, "o  O"),
    ]
    icon = large_icon()
    failures = []
    for locked in (False, True):
        path = emu_test.run_setup(FINDER_SETUP, [ready + 20], holds,
                                  floppy=DISK_IMAGE, floppy_locked=locked)[0]
        # the next run empties the folder
        kept = os.path.join(os.path.dirname(os.path.dirname(path)),
                            "finder-locked.png" if locked else "finder.png")
        os.replace(path, kept)
        picture = read_png(kept)
        if not any(
                all(picture[top + y][left:left + 32] == icon[y]
                    for y in range(32))
                for top in range(len(picture) - 31)
                for left in range(len(picture[0]) - 31)):
            failures.append(
                "icon: the Finder's window of the %s floppy does not show "
                "the icon of mac/icon.r; look at %s"
                % ("locked" if locked else "unlocked", kept))
    return failures


EVENT_SETUP = "quadra800-macos81"
QUIT_SCRIPT = os.path.join(HERE, "quit_puffseed.applescript")


def check_apple_quit():
    """An AppleScript that tells the game to quit must end it.

    Script Editor stays in front, so the game gets the event in the
    background, as it gets the Finder's. A game that does not answer
    leaves the script waiting, and its window stays. The game's window
    is mostly black on a screen that is not; it is looked for in the
    middle of the screen.
    """
    setup = emu_test.SETUPS[EVENT_SETUP]
    if not os.path.exists(os.path.join(emu_test.EMULATION,
                                       setup["system"])):
        return ["apple_quit: not run, the system disk %s is missing"
                % setup["system"]]
    ready = setup["ready"]
    holds = [(ready + 4, ready + 6, "Command"),
             (ready + 4.5, ready + 5, "r  R")]
    paths = emu_test.run_setup(EVENT_SETUP, [ready + 2, ready + 30],
                               holds, extras=[QUIT_SCRIPT])
    kept = []
    for path, name in zip(paths, ("apple-quit-before.png",
                                  "apple-quit-after.png")):
        # the next run empties the folder
        kept.append(os.path.join(
            os.path.dirname(os.path.dirname(path)), name))
        os.replace(path, kept[-1])
    # the copy of the system disk is over a gigabyte
    os.remove(os.path.join(emu_test.OUTPUT, EVENT_SETUP,
                           "boot" + setup["extension"]))
    before, after = (black_share(read_png(path)) for path in kept)
    failures = []
    if before < 0.5:
        failures.append("apple_quit: the game did not start; look at "
                        + kept[0])
    if after > 0.5:
        failures.append("apple_quit: the game is still there after the "
                        "script told it to quit; look at " + kept[1])
    return failures


def black_share(picture):
    """Return how much of the middle of a picture is black."""
    rows = picture[len(picture) // 4:len(picture) * 3 // 4]
    width = len(rows[0])
    middle = [row[width // 4:width * 3 // 4] for row in rows]
    return 1 - sum(sum(row) for row in middle) / (
        len(middle) * len(middle[0]))


def main():
    names = sys.argv[1:] or sorted(
        name for name, setup in emu_test.SETUPS.items()
        if setup.get("compact", True))
    failed = 0
    if not sys.argv[1:]:
        for name, check in (("flags", check_flags), ("icons", check_icons),
                            ("size", check_size), ("icon", check_icon),
                            ("apple_quit", check_apple_quit)):
            failures = check()
            print(f"{'FAIL' if failures else 'PASS'} {name}"
                  + "".join("\n  " + failure for failure in failures))
            failed += bool(failures)
    for name in names:
        failures = check_setup(name)
        print(f"{'FAIL' if failures else 'PASS'} {name}"
              + "".join("\n  " + failure for failure in failures))
        failed += bool(failures)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
