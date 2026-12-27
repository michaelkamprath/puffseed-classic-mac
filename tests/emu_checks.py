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


def main():
    names = sys.argv[1:] or sorted(emu_test.SETUPS)
    failed = 0
    for name in names:
        failures = check_setup(name)
        print(f"{'FAIL' if failures else 'PASS'} {name}"
              + "".join("\n  " + failure for failure in failures))
        failed += bool(failures)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
