#!/usr/bin/env python3
"""Generates core/art.c: all graphics of Puffseed for the Macintosh.

Everything is drawn here from scratch, for a screen of 512x342 square
pixels. The game's rooms are measured in the units of the original game
(400 units wide, rows 16 to 239), and a unit is 1.28 pixels wide and 1.4
high. The shapes are described in units, as in the original's gen_art.py,
but drawn in pixels, so they are finer than the original's and not
enlarged copies. Backdrop tiles, patterns and fonts are in pixels.

A bit of 1 is a black pixel, as on the Macintosh screen. The game is
light on dark: "ink" below is white.

    tools/gen_art.py            writes core/art.c and mac/icon.r
    tools/gen_art.py sheet.png  also writes a picture of everything
"""

import math
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "core", "art.c")
SCALE_X = 32 / 25
SCALE_Y = 7 / 5


def pixel_x(x):
    """Return the pixel column of the middle of unit column x."""
    return int(math.floor((x + 0.5) * SCALE_X))


def pixel_y(y):
    return int(math.floor((y + 0.5) * SCALE_Y))


class Canvas:
    """A picture. ink holds the white pixels, dark those drawn black.

    Sizes and coordinates are in units unless a name says pixels.
    """

    def __init__(self, width, height):
        self.width = int(math.ceil(width * SCALE_X))
        self.height = int(math.ceil(height * SCALE_Y))
        self.ink, self.dark = set(), set()

    def put(self, x, y, value=1):
        """Set one pixel."""
        if 0 <= x < self.width and 0 <= y < self.height:
            if value:
                self.ink.add((x, y))
                self.dark.discard((x, y))
            else:
                self.ink.discard((x, y))
                self.dark.add((x, y))

    def dot(self, x, y, value=1):
        self.put(pixel_x(x), pixel_y(y), value)

    def line(self, x0, y0, x1, y1, value=1, wide=False):
        """Draw a line; a wide one is two pixels thick."""
        ax, ay = (x0 + 0.5) * SCALE_X, (y0 + 0.5) * SCALE_Y
        bx, by = (x1 + 0.5) * SCALE_X, (y1 + 0.5) * SCALE_Y
        steps = int(max(abs(bx - ax), abs(by - ay), 1) * 2)
        for i in range(steps + 1):
            x = int(math.floor(ax + (bx - ax) * i / steps))
            y = int(math.floor(ay + (by - ay) * i / steps))
            self.put(x, y, value)
            if wide:
                self.put(x + 1, y, value)
                self.put(x, y + 1, value)
                self.put(x + 1, y + 1, value)

    def ellipse(self, cx, cy, rx, ry, fill=None, edge=1):
        """Draw an ellipse, by default hollow.

        fill is a function of the pixel that returns its value.
        """
        for y in range(self.height):
            for x in range(self.width):
                u = (x + 0.5) / SCALE_X - 0.5 - cx
                v = (y + 0.5) / SCALE_Y - 0.5 - cy
                if (u / rx) ** 2 + (v / ry) ** 2 > 1:
                    continue
                inner_x = max(rx - 1 / SCALE_X - 0.2, 0.1)
                inner_y = max(ry - 1 / SCALE_Y - 0.2, 0.1)
                if (u / inner_x) ** 2 + (v / inner_y) ** 2 > 1:
                    self.put(x, y, edge)
                else:
                    self.put(x, y, fill(x, y) if fill else 0)

    def box(self, x, y, width, height, fill=1):
        left, top = round(x * SCALE_X), round(y * SCALE_Y)
        right = round((x + width) * SCALE_X)
        bottom = round((y + height) * SCALE_Y)
        for j in range(top, bottom):
            for i in range(left, right):
                self.put(i, j, fill(i, j) if callable(fill) else fill)

    def frame(self, x, y, width, height, fill=0):
        """Draw a box with a border of one pixel."""
        left, top = round(x * SCALE_X), round(y * SCALE_Y)
        right = round((x + width) * SCALE_X)
        bottom = round((y + height) * SCALE_Y)
        for j in range(top, bottom):
            for i in range(left, right):
                border = i in (left, right - 1) or j in (top, bottom - 1)
                value = 1 if border else (
                    fill(i, j) if callable(fill) else fill)
                self.put(i, j, value)

    def flip(self):
        other = Canvas(0, 0)
        other.width, other.height = self.width, self.height
        other.ink = {(self.width - 1 - x, y) for x, y in self.ink}
        other.dark = {(self.width - 1 - x, y) for x, y in self.dark}
        return other

    def rows(self, first, count):
        """Return a part of the picture, by pixel rows."""
        other = Canvas(0, 0)
        other.width, other.height = self.width, count
        for name in ("ink", "dark"):
            setattr(other, name, {
                (x, y - first) for x, y in getattr(self, name)
                if first <= y < first + count})
        return other


def solid(x, y):
    return 1


def half(x, y):
    return (x + y) & 1


def quarter(x, y):
    return x % 2 == 0 and (y + x // 2) % 2 == 0


def eighth(x, y):
    return x % 4 == 0 and (y + x // 4 * 2) % 4 == 0


art = []        # (name, canvas, kind)
sheet = []      # (name, width, height, ink, dark) for the picture


def emit(name, canvas, mask="outline"):
    """Add a sprite or picture: rows of mask and data words."""
    covered = set(canvas.ink) | canvas.dark
    if mask == "outline":
        covered |= {
            (x + i, y + j)
            for x, y in canvas.ink
            for i in (-1, 0, 1)
            for j in (-1, 0, 1)
            if 0 <= x + i < canvas.width and 0 <= y + j < canvas.height
        }
    words = (canvas.width + 15) // 16
    lines = []
    for y in range(canvas.height):
        row = []
        for word in range(words):
            mask_word = data_word = 0
            for bit in range(16):
                point = (word * 16 + bit, y)
                if point in covered:
                    mask_word |= 0x8000 >> bit
                    if point not in canvas.ink:
                        data_word |= 0x8000 >> bit
            row += [mask_word, data_word]
        lines.append(row)
    art.append((name, words, canvas.height, lines))
    sheet.append((name, canvas.width, canvas.height, set(canvas.ink),
                  covered - canvas.ink))


# ---- the seed: a tuft of hairs on a stalk with the seed hanging below ----


def seed(tilt, spread, flutter=0, roots=0):
    """Draw the seed; flutter makes every other hair longer."""
    canvas = Canvas(24, 22)
    head_x, head_y = 11.5 + tilt * 3, 9.0
    body_x, body_y = 11.5 - tilt * 3, 18.0
    canvas.line(head_x, head_y, body_x, body_y)
    for i in range(9):
        angle = math.radians(-90 + tilt * 14 + (i - 4) * spread * 0.75)
        reach = 8.4 + (flutter if i & 1 else -flutter) * 0.6
        end_x = head_x + math.cos(angle) * reach * 1.1
        end_y = head_y + math.sin(angle) * reach
        canvas.line(head_x, head_y, end_x, end_y)
        canvas.dot(end_x - 0.8, end_y)
        canvas.dot(end_x + 0.8, end_y)
        canvas.dot(end_x, end_y - 0.7)
    canvas.ellipse(body_x, body_y, 2.0, 3.2, solid)
    for i in range(roots):
        canvas.line(body_x, 19, body_x - 7 + i * 3.5, 21.3)
    return canvas


emit("seed0", seed(0, 27))
emit("seed1", seed(0, 30, 1))
emit("seed_left", seed(-1, 27))
emit("seed_right", seed(1, 27))
emit("fold", seed(0, 7))
emit("root", seed(0, 18, 0, 5))

# ---- steam wisps ----
for number, (reach, phase) in enumerate(((3, 0), (4, 1.6), (5, 3.2))):
    canvas = Canvas(16, 10)
    for step in range(int((8 - reach) * 4), int((8 + reach) * 4)):
        x = step / 4
        for k in (0, 0.7):
            canvas.dot(x, 2 + k + 1.8 * math.sin(x * 0.8 + phase))
            canvas.dot(x + 1, 6 + k + 1.8 * math.sin(x * 0.8 + phase + 2))
    emit(f"steam{number}", canvas)      # with a black edge

# ---- clockwork beetle ----
for number in (0, 1):
    canvas = Canvas(24, 14)
    canvas.ellipse(11.5, 9, 7, 4.2, half)
    canvas.ellipse(11.5, 9, 4.6, 2.2, quarter, edge=0)     # its shell
    canvas.line(11, 5.5, 11, 12.5)
    canvas.ellipse(19, 9, 2.8, 2.8, solid)
    canvas.dot(20, 8, 0)
    canvas.line(21, 6, 23, 3)
    canvas.line(4, 9, 1, 9)
    canvas.line(1, 7, 1, 11)    # antenna, winding key
    for leg in (7, 11, 15):     # legs that step
        swing = 1 if (leg // 4 + number) % 2 else -1
        canvas.line(leg, 12.5, leg + swing, 13.4)
    if number:
        canvas.line(11, 5, 5, 0)
        canvas.line(12, 5, 9, 0)
        canvas.line(5, 0, 9, 0)
    else:
        canvas.line(10, 5, 2, 4)
        canvas.line(10, 5, 3, 2)
        canvas.line(2, 4, 3, 2)
    emit(f"beetle_right{number}", canvas)
    emit(f"beetle_left{number}", canvas.flip())

# ---- moth ----
moths = []
for number in (0, 1):
    canvas = Canvas(24, 14)
    for side in (-1, 1):
        if number:
            canvas.ellipse(11.5 + side * 4, 4.5, 3, 4.5, half)
            canvas.ellipse(11.5 + side * 3.5, 10, 2.5, 2.5, quarter)
        else:
            canvas.ellipse(11.5 + side * 6.5, 5.5, 5, 4, half)
            canvas.ellipse(11.5 + side * 5, 10, 3.5, 2.8, quarter)
            canvas.ellipse(11.5 + side * 7, 5.3, 1.2, 1.2, solid)
        canvas.line(11.5 + side * 0.5, 3, 11.5 + side * 3.5, 0)
    canvas.ellipse(11.5, 7.5, 1.5, 5, solid)
    emit(f"moth{number}", canvas)
    moths.append(canvas)
# The moth that stays in a cog it has jammed: its wings folded down
# along its body, its feelers drooping. '#' is white, ',' stippled.
MOTH_FOLDED = (
    "..........##.......##..........",
    ".........#..#.....#..#.........",
    ".........#...#...#...#.........",
    "..............###..............",
    "............#######............",
    "..........###,###,###..........",
    ".........##,,,###,,,##.........",
    "........##,,,,###,,,,##........",
    "........#,,,,,###,,,,,#........",
    ".......##,,,,,###,,,,,##.......",
    ".......#,,,,,,###,,,,,,#.......",
    ".......#,,,,,,###,,,,,,#.......",
    ".......#,,,,,,###,,,,,,#.......",
    ".......##,,,,##.##,,,,##.......",
    "........##,,##...##,,##........",
    ".........####.....####.........",
)
canvas = Canvas(0, 0)
canvas.width, canvas.height = len(MOTH_FOLDED[0]), len(MOTH_FOLDED)
for y, row in enumerate(MOTH_FOLDED):
    for x, mark in enumerate(row):
        if mark != ".":
            canvas.put(x, y, 1 if mark == "#" else half(x, y))
emit("moth_folded", canvas)

# ---- spider, drip, sun mote, cog ----
# The spider hangs head down: a round back with an hourglass on it, a
# small head with eyes and fangs, four legs on each side. It is drawn
# as its right half and mirrored, so that it is the same on both
# sides; its thread, two pixels wide like the one in the room, is in
# the middle. All of this is in pixels.
SPIDER_WIDTH, SPIDER_HEIGHT = 30, 23
SPIDER_THREAD = SPIDER_WIDTH // 2 - 1       # its left column


def spider(pose):
    """Return the spider with its legs in one of two poses."""
    right = {}      # (x from the middle, y): 1 white, 0 black
    back_y, back_rx, back_ry = 8.0, 7.6, 6.6
    head_y, head_rx, head_ry = 17.5, 3.4, 2.9

    def line(x0, y0, x1, y1):
        steps = int(max(abs(x1 - x0), abs(y1 - y0), 1) * 2)
        for i in range(steps + 1):
            right[(round(x0 + (x1 - x0) * i / steps),
                   round(y0 + (y1 - y0) * i / steps))] = 1

    for leg in range(4):
        sway = (1 if leg & 1 else -1) * pose
        knee_x, knee_y = 11 + (leg & 1), 2.5 + 3.9 * leg + sway
        line(2, 15.5, knee_x, knee_y)
        line(knee_x, knee_y, 14, knee_y + 3.2 + 0.7 * leg)
    for y in range(SPIDER_HEIGHT):
        for x in range(SPIDER_WIDTH // 2):
            across, down = (x + 0.5) / back_rx, (y - back_y) / back_ry
            if across ** 2 + down ** 2 <= 1:
                rim = (((x + 0.5) / (back_rx - 1.3)) ** 2
                       + ((y - back_y) / (back_ry - 1.3)) ** 2) > 1
                row = abs(y - round(back_y))
                # the hourglass: two triangles, tip to tip, on black
                mark = row <= 3 and x < row + 1
                around = row <= 4 and x < row + 2
                right[(x, y)] = 1 if rim or mark else (
                    0 if around else half(x, y))
            across, down = (x + 0.5) / head_rx, (y - head_y) / head_ry
            if across ** 2 + down ** 2 <= 1:
                right[(x, y)] = 1
    right[(1, 18)] = 0      # eye
    right[(1, 21)] = 1      # fang
    for y in range(3):      # the thread reaches its back
        right[(0, y)] = 1
    canvas = Canvas(0, 0)
    canvas.width, canvas.height = SPIDER_WIDTH, SPIDER_HEIGHT
    for (x, y), value in right.items():
        if 0 <= y < SPIDER_HEIGHT:
            canvas.put(SPIDER_WIDTH // 2 + x, y, value)
            canvas.put(SPIDER_WIDTH // 2 - 1 - x, y, value)
    return canvas


for number in (0, 1):
    emit(f"spider{number}", spider(number))
for number, radius in enumerate((1.2, 2.2, 3)):
    canvas = Canvas(8, 10)
    canvas.ellipse(3.5, 9 - radius - (3 if number < 2 else 0), radius,
                   radius, lambda x, y: x > 5)
    canvas.line(3.5, 0 if number < 2 else 1, 3.5, 6 - radius)
    emit(f"drip{number}", canvas)
for number in (0, 1):
    canvas = Canvas(16, 16)
    canvas.ellipse(7.5, 7.5, 3.6, 3.6, solid)
    canvas.ellipse(7.5, 7.5, 1.3, 1.3, half, edge=half)   # its glow
    for i in range(8):
        angle = math.radians(i * 45 + number * 22.5)
        long_ray = 7.2 if i % 2 == number else 6.2
        canvas.line(
            7.5 + math.cos(angle) * 5.0,
            7.5 + math.sin(angle) * 5.0,
            7.5 + math.cos(angle) * long_ray,
            7.5 + math.sin(angle) * long_ray,
        )
    emit(f"mote{number}", canvas)
def cog_at(number, x, y):
    """What a cog shows at a place in its picture, in pixels.

    Returns 1 for white, 0 for black, "half" for its stippled ring and
    None outside it. number is the step of its turning.
    """
    dx = (x + 0.5) / SCALE_X - 16
    dy = (y + 0.5) / SCALE_Y - 16
    distance = math.hypot(dx, dy)
    turn = math.degrees(math.atan2(dy, dx)) - number * 15
    angle = turn % 45
    radius = 15.6 if angle < 22 else 12
    if distance > radius:
        return None
    rim = distance > radius - 1.3
    tooth_side = distance > 11.2 and (
        angle < 1.6 or angle > 43.4 or 20.4 < angle < 23.6)
    hub = 6.6 < distance < 7.6 or distance < 2.4
    spoke = 2.4 <= distance <= 6.6 and (turn % 90) < 9
    if rim or tooth_side or hub or spoke:
        return 1
    return "half" if distance > 7.6 else 0


for number in range(3):
    canvas = Canvas(32, 32)
    for y in range(canvas.height):
        for x in range(canvas.width):
            value = cog_at(number, x, y)
            if value is not None:
                canvas.put(x, y, half(x, y) if value == "half" else value)
    emit(f"cog{number}", canvas)

# A broken cog. Three cracks run from its middle, up to the left, up to
# the right and down, a little uneven. The upper third stays where it
# is, with the moth in it. The two lower thirds swing outwards about the
# lowest point of the rim and fall: each is drawn here at every angle
# that the game shows, because nothing turns a picture while it plays.
# All pieces of a side share one frame, COG_PIECE_ORIGIN from the cog's
# corner, so that the game only has to move it.
COG_MIDDLE_X, COG_MIDDLE_Y = 20.5, 22.5     # pixels in its picture
COG_HINGE_Y = COG_MIDDLE_Y + 21.5
COG_CRACKS = (-150.0, -30.0, 90.0)          # degrees, y pointing down
COG_ANGLES = 8                              # steps of 10 degrees
# A crack is straight runs between a few uneven corners: how far along
# it from the middle, and how far to its side, in pixels. Each crack
# has its own.
COG_CRACK_CORNERS = (
    ((0, 0), (5, 2), (9, -3), (13, 2), (17, -2), (21, 3), (26, -1)),
    ((0, 0), (4, -2), (8, 3), (13, -2), (16, 3), (20, -3), (26, 1)),
    ((0, 0), (5, -3), (9, 2), (12, -1), (17, 3), (21, -2), (26, 2)),
)
# the pieces on either side of each crack, turning clockwise
COG_CRACK_SIDES = ((1, 0), (0, 2), (2, 1))


def cog_crack_sway(crack, along):
    """Return how far a crack is to its side, a way along it."""
    corners = COG_CRACK_CORNERS[crack]
    for (start, low), (end, high) in zip(corners, corners[1:]):
        if start <= along <= end:
            return low + (high - low) * (along - start) / (end - start)
    return corners[-1][1]


def cog_piece_at(x, y):
    """Return the piece of a place (0 upper, 1 left, 2 right) and its
    distance from the nearest crack, both in pixels."""
    dx, dy = x - COG_MIDDLE_X, y - COG_MIDDLE_Y
    distance = math.hypot(dx, dy)
    direction = math.degrees(math.atan2(dy, dx))
    turns = [math.radians((direction - crack + 180) % 360 - 180)
             for crack in COG_CRACKS]
    crack = min(range(3), key=lambda index: abs(turns[index]))
    beside = (distance * math.sin(turns[crack])
              - cog_crack_sway(crack, distance * math.cos(turns[crack])))
    return COG_CRACK_SIDES[crack][beside >= 0], abs(beside)


def cog_piece(piece, degrees):
    """Return the pixels of a piece, swung outwards: {(x, y): value}."""
    turn = math.radians(degrees if piece == 2 else -degrees)
    pixels = {}
    for y in range(-30, 110):
        for x in range(-60, 110):
            # where this place was in the whole cog
            across, down = x - COG_MIDDLE_X, y - COG_HINGE_Y
            from_x = (COG_MIDDLE_X + across * math.cos(turn)
                      + down * math.sin(turn))
            from_y = (COG_HINGE_Y - across * math.sin(turn)
                      + down * math.cos(turn))
            value = cog_at(0, from_x, from_y)
            if value is None:
                continue
            owner, near = cog_piece_at(from_x, from_y)
            if owner != piece:
                continue
            if near < 0.8 and piece:
                value = 1                   # the broken face
            pixels[(x, y)] = half(x, y) if value == "half" else value
    # a crack can cut a crumb off a tooth: only what hangs together stays
    crumbs, seen = [], set()
    for start in pixels:
        if start in seen:
            continue
        crumb, waiting = [], [start]
        seen.add(start)
        while waiting:
            x, y = waiting.pop()
            crumb.append((x, y))
            for near_x in (x - 1, x, x + 1):
                for near_y in (y - 1, y, y + 1):
                    if (near_x, near_y) in pixels and (
                            near_x, near_y) not in seen:
                        seen.add((near_x, near_y))
                        waiting.append((near_x, near_y))
        crumbs.append(crumb)
    largest = max(crumbs, key=len)
    return {place: pixels[place] for place in largest}


canvas = Canvas(32, 32)
for (x, y), value in cog_piece(0, 0).items():
    canvas.put(x, y, value)
emit("cog_top", canvas)
cog_piece_origins = []
for piece in (1, 2):
    frames = [cog_piece(piece, 10 * step) for step in range(COG_ANGLES)]
    left = min(x for frame in frames for x, _ in frame)
    top = min(y for frame in frames for _, y in frame)
    right = max(x for frame in frames for x, _ in frame)
    bottom = max(y for frame in frames for _, y in frame)
    cog_piece_origins.append((left, top))
    for step, frame in enumerate(frames):
        canvas = Canvas(0, 0)
        canvas.width = (right - left + 16) // 16 * 16
        canvas.height = bottom - top + 1
        for (x, y), value in frame.items():
            canvas.put(x - left, y - top, value)
        emit(f"piece{(piece - 1) * COG_ANGLES + step}", canvas)

# ---- scenery ----
# steam vent: a pipe that comes up through the floor, seen a little
# from above. A wisp rises out of its mouth, in front of the far side
# of the rim and behind the near side, so the near side with the pipe
# below it is a picture of its own that is drawn over the wisp.
VENT_CENTRE_X, VENT_CENTRE_Y = 20, 6     # of its mouth, in pixels


def vent_part(near):
    """Return the far half of the vent's rim, or the near half and pipe."""
    canvas = Canvas(32, 18)

    def within(x, y, radius_x, radius_y):
        return (((x - VENT_CENTRE_X) / radius_x) ** 2
                + ((y - VENT_CENTRE_Y) / radius_y) ** 2) <= 1

    for y in range(canvas.height):
        for x in range(canvas.width):
            rim = within(x, y, 18.5, 5.6)
            mouth = within(x, y, 15.2, 3.3)
            if rim and (y > VENT_CENTRE_Y) == near:
                if not mouth:
                    canvas.put(x, y)
                elif not near:      # the far wall inside, then the dark
                    canvas.put(x, y, half(x, y)
                               if y >= VENT_CENTRE_Y - 1 else 0)
            if rim or not near or y <= VENT_CENTRE_Y or not 4 <= x <= 36:
                continue
            if within(x, y - 1, 18.5, 5.6):
                canvas.put(x, y, 0)             # the rim's shadow
            elif x in (4, 36) or x in (7, 8):
                canvas.put(x, y)                # its sides, and a gleam
            else:
                canvas.put(x, y, half(x, y) if x >= 26 else 0)
    return canvas


canvas = vent_part(False)
front = vent_part(True)
for x in range(canvas.width):       # the dark of the mouth's near part
    for y in range(VENT_CENTRE_Y + 1, canvas.height):
        if ((x - VENT_CENTRE_X) / 15.2) ** 2 + (
                (y - VENT_CENTRE_Y) / 3.3) ** 2 <= 1:
            canvas.put(x, y, 0)
canvas.ink |= front.ink
canvas.dark = (canvas.dark | front.dark) - canvas.ink
emit("vent", canvas)
emit("vent_front", front, "none")
# Spikes: what hurts the seed on floors and under things. An iron
# spike on a bar, lit from the left, one to a column of the room, in
# four heights that follow the column so that a row of them is uneven.
# A column is 10 or 11 pixels wide; the bar is 11, so that it joins.
SPIKE_WIDTH, SPIKE_HEIGHT = 11, 23
SPIKE_TALL = (19, 16, 18, 15)


def spike(tall, hangs):
    canvas = Canvas(0, 0)
    canvas.width, canvas.height = SPIKE_WIDTH, SPIKE_HEIGHT

    def put(x, y, value):
        canvas.put(x, SPIKE_HEIGHT - 1 - y if hangs else y, value)

    centre = 4
    for row in range(tall):
        reach = 3 - (row * 4) // tall       # half its width at this row
        for x in range(centre - reach, centre + reach + 1):
            lit = x <= centre or x == centre + reach
            put(x, 19 - row, 1 if lit else half(x, row))
    for x in range(SPIKE_WIDTH):
        put(x, 20, 1)
        put(x, 21, 0)
        put(x, 22, 1)
    return canvas


for hangs in (0, 1):
    for number, tall in enumerate(SPIKE_TALL):
        emit(f"spike{hangs * len(SPIKE_TALL) + number}", spike(tall, hangs))
# potted fern
canvas = Canvas(32, 32)
for i in range(11):
    angle = math.radians(-166 + i * 15.2)
    last_x, last_y = 15.5, 21
    for k in range(1, 15):
        x = 15.5 + math.cos(angle) * k
        y = 21 + math.sin(angle) * k * 1.35 + k * k * 0.035
        canvas.line(last_x, last_y, x, y)
        last_x, last_y = x, y
        if k > 3 and k % 2:
            canvas.dot(x - 1, y + 1)
            canvas.dot(x + 1, y + 1)
canvas.frame(8, 20, 16, 4, quarter)
for y in range(96, 129):
    row = y / 4
    width = 6 - (row - 24) / 3
    canvas.line(15.5 - width, row, 15.5 + width, row, 0)
    canvas.dot(15.5 - width, row)
    canvas.dot(15.5 + width, row)
    canvas.dot(15.5 + width - 1.2, row)     # a shaded side
canvas.line(11, 31, 20, 31)
emit("fern", canvas)
# watering can
canvas = Canvas(32, 24)
canvas.frame(10, 9, 15, 15, quarter)
canvas.line(10, 19, 3, 8)
canvas.line(11, 16, 5, 7)
canvas.line(0, 9, 7, 5)
canvas.ellipse(25, 14, 5, 7)
canvas.box(11, 10, 13, 13, quarter)
canvas.box(11, 13, 13, 1, 1)        # a band around it
canvas.line(12, 8, 22, 8)
canvas.line(14, 4, 20, 4)
canvas.line(14, 4, 12, 8)
canvas.line(20, 4, 22, 8)
emit("can", canvas)
# hanging lantern: clear glass around a flame. The flame flickers, so
# the inside of the glass is also drawn apart, once for each shape of
# the flame; the renderer puts those into the lamp.
FLAME_LEFT, FLAME_TOP, FLAME_WIDTH, FLAME_HEIGHT = 8, 20, 16, 15  # pixels
FLAME_SHAPES = [    # height in pixels, widest half width, lean of the tip
    (12, 2.6, 0.0), (10, 2.9, -1.6), (11, 2.6, 1.4), (8, 3.2, 0.4),
    (13, 2.3, -0.6), (9, 3.0, 1.0),
]


def lantern(shape):
    """Return the lamp with its flame in one of its shapes."""
    canvas = Canvas(24, 32)

    def box(left, top, right, bottom, value=1):
        for y in range(top, bottom + 1):
            for x in range(left, right + 1):
                canvas.put(x, y, value)

    for y in range(10):             # chain
        if y % 3 != 2:
            canvas.put(15, y)
    box(8, 13, 22, 14, 0)
    for step in range(10):          # hanger
        canvas.put(15 - step, 10 + (step + 1) // 2)
        canvas.put(15 + step, 10 + (step + 1) // 2)
    box(5, 15, 25, 18)              # cap
    box(7, 17, 23, 17, 0)
    box(7, 19, 23, 37)              # glass
    box(8, 20, 22, 36, 0)
    box(4, 38, 26, 41)              # base
    box(6, 40, 24, 40, 0)
    box(9, 42, 21, 43)
    box(13, 35, 17, 36)             # burner
    canvas.put(15, 34)
    box(9, 22, 9, 27)               # a gleam on the glass
    canvas.put(10, 21)
    height, widest, lean = FLAME_SHAPES[shape]
    for row in range(height):
        rise = row / (height - 1)   # 0 at the base, 1 at the tip
        width = max(0.4, widest * math.sin(
            math.pi * (0.1 + 0.9 * rise ** 0.7)))
        centre = 15 + lean * rise ** 1.6
        for x in range(round(centre - width), round(centre + width) + 1):
            if 11 <= x <= 21:
                canvas.put(x, 33 - row)
        if 1 <= row <= max(2, height // 3) and width > 1.6:
            canvas.put(round(centre), 33 - row, 0)      # its dark heart
    return canvas


emit("lamp", lantern(0))
for number in range(len(FLAME_SHAPES)):
    whole = lantern(number)
    canvas = Canvas(0, 0)
    canvas.width, canvas.height = FLAME_WIDTH, FLAME_HEIGHT
    for y in range(FLAME_HEIGHT):
        for x in range(FLAME_WIDTH):
            canvas.put(x, y, (x + FLAME_LEFT, y + FLAME_TOP) in whole.ink)
    emit(f"flame{number}", canvas, "none")
# The sparks of the planting, one for each mote: diamonds of 7, 5 and 3
# pixels, which they shrink through as their ring closes, and the one
# pixel in which they fade. Each is in the middle of 9 by 9 pixels,
# with room for its dark outline.
SPARK_SHAPES = (
    ("...#...", "..###..", ".#####.", "#######", ".#####.", "..###..",
     "...#..."),
    (".......", "...#...", "..###..", ".#####.", "..###..", "...#...",
     "......."),
    (".......", ".......", "...#...", "..###..", "...#...", ".......",
     "......."),
    (".......", ".......", ".......", "...#...", ".......", ".......",
     "......."),
)
for number, rows in enumerate(SPARK_SHAPES):
    canvas = Canvas(0, 0)
    canvas.width = canvas.height = 9
    for y, row in enumerate(rows):
        for x, mark in enumerate(row):
            if mark == "#":
                canvas.put(x + 1, y + 1)
    emit(f"spark{number}", canvas)
# telescope on a tripod
canvas = Canvas(40, 32)
for i in range(-12, 13):
    offset = i / 4
    canvas.line(7 - offset * 0.5, 20 + offset, 31 - offset * 0.5,
                7 + offset, 1 if abs(offset) > 2.6 else 0)
for x, y, radius in ((7, 20, 3), (19, 13.5, 4), (32, 6.5, 5)):
    canvas.line(x - radius * 0.5, y - radius, x + radius * 0.5, y + radius)
    canvas.line(x - radius * 0.5 + 1, y - radius, x + radius * 0.5 + 1,
                y + radius)
canvas.line(7, 20, 2, 23)
canvas.line(20, 18, 20, 31)
canvas.line(20, 18, 11, 31)
canvas.line(20, 18, 29, 31)
canvas.line(15, 26, 25, 26)
emit("scope", canvas)
# moon, with the craters of its lit side
canvas = Canvas(40, 40)


def moon_fill(x, y):
    u = (x + 0.5) / SCALE_X - 0.5
    v = (y + 0.5) / SCALE_Y - 0.5
    if (u - 27) ** 2 + (v - 14) ** 2 < 300:
        return 0
    for crater_x, crater_y, radius in ((8, 20, 2.6), (13, 29, 2),
                                       (6, 12, 1.5), (17, 34, 1.4)):
        if (u - crater_x) ** 2 + (v - crater_y) ** 2 < radius ** 2:
            return half(x, y)
    return 1


canvas.ellipse(19.5, 19.5, 19, 19, moon_fill)
emit("moon", canvas, "none")
# cobweb, top left corner
canvas = Canvas(32, 32)
for i in range(5):
    angle = math.radians(i * 22.5)
    canvas.line(0, 0, math.cos(angle) * 31, math.sin(angle) * 31)
for radius in (6, 12, 18, 24, 29):
    for i in range(4):
        start = math.radians(i * 22.5)
        end = math.radians(i * 22.5 + 22.5)
        sag = radius * 0.94       # the threads hang between the spokes
        middle = (start + end) / 2
        canvas.line(math.cos(start) * radius, math.sin(start) * radius,
                    math.cos(middle) * sag, math.sin(middle) * sag)
        canvas.line(math.cos(middle) * sag, math.sin(middle) * sag,
                    math.cos(end) * radius, math.sin(end) * radius)
emit("web", canvas)
# hanging vine
canvas = Canvas(16, 32)
for step in range(124):
    y = step / 4
    x = 7.5 + 2.5 * math.sin(y * 0.32)
    canvas.dot(x, y)
    if step % 24 == 12:
        side = 1 if step % 48 == 12 else -1
        canvas.ellipse(x + side * 3.5, y + 1, 2.9, 2, solid)
        canvas.line(x + side * 1.5, y + 1, x + side * 5, y + 1, 0)
emit("vine", canvas)
# planting bed
canvas = Canvas(64, 24)
canvas.frame(0, 10, 64, 14,
             lambda x, y: y in (19, 26) or (x % 20 == 10))
canvas.box(3, 6, 58, 4, lambda x, y: (x * 7 + y * 5) % 3 != 0)
for x in range(6, 60, 7):       # seedlings
    canvas.line(x, 6, x, 4.2)
    canvas.dot(x - 0.8, 4.2)
    canvas.dot(x + 0.8, 4.2)
emit("bed", canvas)


def stem(canvas, x, y):
    """Draw the stem and leaves; x, y is the middle of the flower."""
    canvas.line(x - 0.5, y + 9, x - 0.5, y + 42)
    canvas.line(x + 0.5, y + 9, x + 0.5, y + 42)
    for side in (-1, 1):
        canvas.ellipse(x + side * 10, y + 31 - side * 3, 9, 4, half)
        canvas.line(x + side * 2, y + 31 - side * 3, x + side * 17,
                    y + 31 - side * 3)


# the bud that rises from the bed; its rows 0-49 are rows 14-63 of bloom
canvas = Canvas(48, 50)
stem(canvas, 23.5, 7)
canvas.ellipse(23.5, 10, 4.5, 7, half)
canvas.line(19, 12, 23, 17)
canvas.line(28, 12, 24, 17)
emit("bud", canvas)
# the flower half open, drawn over the bud
canvas = Canvas(32, 28)
for i in range(10):
    angle = math.radians(i * 36)
    canvas.ellipse(15.5 + math.cos(angle) * 9, 13.5 + math.sin(angle) * 8,
                   4, 4, quarter if i & 1 else None)
canvas.ellipse(15.5, 13.5, 6, 5.5, half)
emit("opening", canvas)
# the finished bloom
canvas = Canvas(64, 64)
stem(canvas, 31.5, 21)
for i in range(14):
    angle = math.radians(i * 360 / 14)
    canvas.ellipse(31.5 + math.cos(angle) * 17, 21 + math.sin(angle) * 14,
                   5.5, 5.5, quarter if i & 1 else None)
canvas.ellipse(31.5, 21, 10, 9, half)
canvas.ellipse(31.5, 21, 4, 3.6, solid)
emit("bloom", canvas)

# ---- font: 5x7 dots, and the same twice as large and rounded ----
FONT = {
    "A": "0E11111F111111", "B": "1E11111E11111E", "C": "0E11101010110E",
    "D": "1E11111111111E", "E": "1F10101E10101F", "F": "1F10101E101010",
    "G": "0E11101711110F", "H": "1111111F111111", "I": "0E04040404040E",
    "J": "0702020202120C", "K": "11121418141211", "L": "1010101010101F",
    "M": "111B1515111111", "N": "11191513111111", "O": "0E11111111110E",
    "P": "1E11111E101010", "Q": "0E11111115120D", "R": "1E11111E141211",
    "S": "0F10100E01011E", "T": "1F040404040404", "U": "1111111111110E",
    "V": "11111111110A04", "W": "11111115151B11", "X": "11110A040A1111",
    "Y": "11110A04040404", "Z": "1F01020408101F", "0": "0E11131519110E",
    "1": "040C040404040E", "2": "0E11010204081F", "3": "1F02040201110E",
    "4": "02060A121F0202", "5": "1F101E0101110E", "6": "0608101E11110E",
    "7": "1F010204080808", "8": "0E11110E11110E", "9": "0E11110F01020C",
    ".": "00000000000C0C", ",": "000000000C0408", "!": "04040404040004",
    "(": "02040808080402", ")": "08040202020408", "-": "0000001F000000",
    "/": "00010204081000", ":": "000C0C000C0C00", "'": "0C040800000000",
    "*": "00040E1F0E0400", "_": "0000000E000000", "+": "0004041F040400",
}


def glyph(character):
    """Return the dots of a character as a set of (x, y), 5 by 7."""
    rows = bytes.fromhex(FONT.get(character, "00" * 7))
    return {(x, y) for y, row in enumerate(rows) for x in range(5)
            if row >> (4 - x) & 1}


def doubled(dots):
    """Return the dots twice as large, with rounded diagonals (Scale2x)."""
    large = set()
    for y in range(7):
        for x in range(5):
            here = (x, y) in dots
            up, down = (x, y - 1) in dots, (x, y + 1) in dots
            left, right = (x - 1, y) in dots, (x + 1, y) in dots
            corners = [here] * 4
            if up != down and left != right:
                corners = [
                    up if left == up else here,
                    up if up == right else here,
                    down if left == down else here,
                    down if down == right else here,
                ]
            for index, value in enumerate(corners):
                if value:
                    large.add((x * 2 + index % 2, y * 2 + index // 2))
    return large


# ---- title lettering: every dot of the font is a ball ----
canvas = Canvas(240, 40)
for i, character in enumerate("PUFFSEED"):
    for x, y in glyph(character):
        canvas.ellipse(4 + i * 30 + x * 5 + 2.5, 3 + y * 5 + 2.5, 2.9, 2.7,
                       solid)
for x, y in sorted(canvas.ink):
    around = {(x, y + 1), (x, y - 1), (x - 1, y), (x + 1, y)}
    if y > canvas.height * 0.55 and (x + y) % 2 and around <= canvas.ink:
        canvas.ink.discard((x, y))
        canvas.dark.add((x, y))
emit("logo", canvas)

# ---- backdrop tiles, 128 x 112 pixels, without a mask ----
TILE_WIDTH, TILE_HEIGHT = 128, 112
tiles = []


class Tile:
    """A backdrop tile, drawn in pixels; it repeats at its edges."""

    def __init__(self):
        self.ink = set()

    def put(self, x, y):
        self.ink.add((int(round(x)) % TILE_WIDTH,
                      int(round(y)) % TILE_HEIGHT))

    def line(self, x0, y0, x1, y1, every=1):
        steps = int(max(abs(x1 - x0), abs(y1 - y0), 1))
        for i in range(0, steps + 1, every):
            self.put(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps)

    def circle(self, cx, cy, radius, every=1):
        steps = int(radius * 6.3)
        for i in range(0, steps, every):
            angle = i / radius
            self.put(cx + math.cos(angle) * radius,
                     cy + math.sin(angle) * radius)


def emit_tile(name, tile):
    lines = []
    for y in range(TILE_HEIGHT):
        row = []
        for word in range(TILE_WIDTH // 16):
            value = 0xFFFF
            for bit in range(16):
                if (word * 16 + bit, y) in tile.ink:
                    value &= ~(0x8000 >> bit)
            row.append(value)
        lines.append(row)
    tiles.append((name, lines))
    sheet.append((name, TILE_WIDTH, TILE_HEIGHT, set(tile.ink), {
        (x, y) for x in range(TILE_WIDTH) for y in range(TILE_HEIGHT)
    } - tile.ink))


# glazing bars of the glasshouse, with glints on the panes
tile = Tile()
for x in (0, 64):
    tile.line(x, 0, x, TILE_HEIGHT - 1, 3)
    tile.line(x + 2, 0, x + 2, TILE_HEIGHT - 1, 6)
for y in (0, 56):
    tile.line(0, y, TILE_WIDTH - 1, y, 3)
for x, y in ((14, 44), (84, 30), (40, 96), (104, 88)):
    tile.line(x, y, x + 10, y - 13, 3)
    tile.line(x + 5, y + 1, x + 11, y - 7, 3)
emit_tile("pane", tile)
# cellar bricks: courses of dotted joints, some bricks worn
tile = Tile()
for course in range(7):
    y = course * 16
    tile.line(0, y, TILE_WIDTH - 1, y, 4)
    shift = 16 if course % 2 else 0
    for x in range(shift, TILE_WIDTH, 32):
        tile.line(x, y + 2, x, y + 14, 4)
for x, y in ((40, 20), (100, 68), (8, 84), (72, 36)):
    for i in range(0, 20, 4):
        for j in range(0, 10, 4):
            tile.put(x + i + (j // 4 % 2) * 2, y + j)
emit_tile("brick", tile)
# stars
tile = Tile()
STARS = ((5, 9), (27, 21), (48, 6), (60, 38), (17, 47), (39, 55), (75, 15),
         (92, 44), (110, 8), (121, 30), (84, 70), (8, 78), (33, 91),
         (56, 82), (70, 101), (101, 95), (118, 66), (46, 30), (99, 24),
         (14, 104), (125, 104), (65, 60))
for index, (x, y) in enumerate(STARS):
    tile.put(x, y)
    if index % 5 == 0:
        tile.line(x - 2, y, x + 2, y)
        tile.line(x, y - 2, x, y + 2)
    elif index % 3 == 0:
        tile.put(x + 1, y)
emit_tile("sky", tile)
# water pipes with flanges and a valve wheel
tile = Tile()
for x in (18, 30):
    tile.line(x, 0, x, TILE_HEIGHT - 1, 3)
tile.line(21, 0, 21, TILE_HEIGHT - 1, 9)
for y in (20, 76):
    tile.line(13, y, 35, y, 2)
    tile.line(13, y + 5, 35, y + 5, 2)
for x in (86, 94):
    tile.line(x, 0, x, TILE_HEIGHT - 1, 4)
tile.line(60, 50, 86, 50, 3)
tile.line(60, 58, 86, 58, 3)
tile.circle(52, 54, 9, 3)
tile.circle(52, 54, 2, 2)
for y in (40, 100):
    tile.line(82, y, 98, y, 2)
emit_tile("pipe", tile)
# clockwork in the dark
tile = Tile()
for cx, cy, radius, teeth in ((34, 38, 24, 16), (92, 78, 18, 12),
                              (100, 20, 10, 8)):
    for i in range(teeth * 2):
        angle = i * math.pi / teeth
        reach = radius + (3 if i % 2 else 0)
        tile.put(cx + math.cos(angle) * reach, cy + math.sin(angle) * reach)
        tile.put(cx + math.cos(angle + 0.09) * reach,
                 cy + math.sin(angle + 0.09) * reach)
    tile.circle(cx, cy, radius * 0.4, 3)
    tile.put(cx, cy)
for x, y in ((6, 100), (64, 8), (122, 50), (58, 104)):
    tile.put(x, y)
emit_tile("clock", tile)
# star chart: brass rings and constellations
tile = Tile()
tile.circle(36, 48, 30, 3)
tile.circle(36, 48, 20, 5)
tile.line(6, 48, 66, 48, 6)
tile.line(36, 18, 36, 78, 6)
chart = ((84, 12), (104, 30), (94, 56), (112, 80), (88, 98), (70, 88))
for (x0, y0), (x1, y1) in zip(chart, chart[1:]):
    tile.line(x0, y0, x1, y1, 5)
for x, y in chart + ((36, 48), (120, 104), (14, 100)):
    tile.line(x - 2, y, x + 2, y)
    tile.line(x, y - 2, x, y + 2)
emit_tile("chart", tile)

# ---- patterns for blocks, 16 x 16 pixels ----


def pattern(rule):
    """Return 16 words; rule tells whether a pixel is ink."""
    return [
        0xFFFF & ~sum(0x8000 >> x for x in range(16) if rule(x, y))
        for y in range(16)
    ]


PATTERNS = [
    # wooden planks: boards with joints and a few lines of grain
    ("planks", pattern(lambda x, y: y % 8 == 7 or (
        y % 8 in (2, 5) and (x + y // 8 * 5) % 3 != 0) or (
        x == (5 if y < 8 else 12) and y % 8 < 7))),
    # bricks: joints
    ("bricks", pattern(lambda x, y: y % 8 == 0 or (
        x == (0 if y < 8 else 8)))),
    # soil
    ("soil", pattern(lambda x, y: (x + y) % 2 == 0 and not (
        x % 8 == 3 and y % 8 == 5))),
    ("black", pattern(lambda x, y: False)),
    ("white", pattern(lambda x, y: True)),
    # draft streaks
    ("draft", pattern(lambda x, y: (y == 3 and 2 <= x < 9) or (
        y == 11 and 9 <= x < 15))),
    ("chain", pattern(lambda x, y: False)),     # drawn by the renderer
    # riveted iron plates
    ("iron", pattern(lambda x, y: x in (0, 15) or y in (0, 15) or (
        x in (3, 12) and y in (3, 12)) or (
        (x + y) % 4 == 0 and 5 <= x <= 10 and 5 <= y <= 10))),
]

# ---- output ----
SPRITES = [
    "seed0", "seed1", "seed_left", "seed_right", "fold", "root",
    "steam0", "steam1", "steam2", "mote0", "mote1",
    "beetle_right0", "beetle_right1", "beetle_left0", "beetle_left1",
    "spider0", "spider1", "drip0", "drip1", "drip2",
    "cog0", "cog1", "cog2", "moth0", "moth1",
]
PICTURES = [
    "fern", "can", "lamp", "moon", "web", "vine", "logo", "bed", "scope",
    "vent", "bud", "opening", "bloom",
    "cog_top", f"piece{COG_ANGLES - 1}", f"piece{2 * COG_ANGLES - 1}",
    "moth_folded",
]
FLAMES = [f"flame{number}" for number in range(len(FLAME_SHAPES))]
SPIKES = [f"spike{number}" for number in range(2 * len(SPIKE_TALL))]
SPARKS = [f"spark{number}" for number in range(len(SPARK_SHAPES))]
PIECES = [f"piece{number}" for number in range(2 * COG_ANGLES)]
TILES = ["pane", "brick", "sky", "pipe", "clock", "chart"]


def words(values, indent="    "):
    lines = []
    for start in range(0, len(values), 8):
        chunk = values[start:start + 8]
        lines.append(indent + ", ".join(f"0x{v:04X}" for v in chunk) + ",")
    return lines


def write_source():
    out = [
        "/* GENERATED by tools/gen_art.py - do not edit */",
        "",
        '#include "render.h"',
        "",
    ]
    for name, width, height, lines in art:
        out.append(f"static const unsigned short {name}_rows[] = {{")
        for row in lines:
            out += words(row)
        out.append("};")
    for name, lines in tiles:
        out.append(f"static const unsigned short {name}_tile[] = {{")
        for row in lines:
            out += words(row)
        out.append("};")
    sizes = {name: (width, height) for name, width, height, _ in art}
    for table, names in (("ps_sprites", SPRITES), ("ps_pictures", PICTURES),
                         ("ps_flames", FLAMES), ("ps_spikes", SPIKES),
                         ("ps_sparks", SPARKS),
                         ("ps_pieces", PIECES)):
        out.append(f"const ps_art {table}[] = {{")
        for name in names:
            width, height = sizes[name]
            out.append(f"    {{ {width}, {height}, {name}_rows }},")
        out.append("};")
    width, height = sizes["vent_front"]
    out.append("const ps_art ps_vent_front = "
               f"{{ {width}, {height}, vent_front_rows }};")
    out.append("/* where the frame of a cog's left and right piece is, in")
    out.append("   pixels from the corner of the cog */")
    out.append("const short ps_piece_origin[2][2] = {")
    out += [f"    {{ {x}, {y} }}," for x, y in cog_piece_origins]
    out.append("};")
    out.append("/* the large stars of the sky: column and row in its tile */")
    out.append("const unsigned char ps_sky_stars[][2] = {")
    out += [f"    {{ {x}, {y} }}," for x, y in STARS[::5]]
    out.append("};")
    out.append("const unsigned short *const ps_tiles[] = {")
    out += [f"    {name}_tile," for name in TILES]
    out.append("};")
    out.append("const unsigned short ps_patterns[][16] = {")
    for name, rows in PATTERNS:
        out.append(f"    {{   /* {name} */")
        out += words(rows, "        ")
        out.append("    },")
    out.append("};")
    out.append("/* ASCII 32 to 95; a row is the top bits of a word */")
    out.append("const unsigned char ps_font_small[64][8] = {")
    for code in range(32, 96):
        dots = glyph(chr(code))
        rows = [sum(0x80 >> x for x in range(5) if (x, y) in dots)
                for y in range(7)] + [0]
        out.append("    { " + ", ".join(f"0x{v:02X}" for v in rows) + " },")
    out.append("};")
    out.append("const unsigned short ps_font_large[64][16] = {")
    for code in range(32, 96):
        dots = doubled(glyph(chr(code)))
        rows = [sum(0x8000 >> x for x in range(10) if (x, y) in dots)
                for y in range(14)] + [0, 0]
        out.append("    {")
        out += words(rows, "        ")
        out.append("    },")
    out.append("};")
    with open(OUT, "w") as file:
        file.write("\n".join(out) + "\n")


def write_png(path, width, height, pixels):
    """Write a grey picture; pixels is a list of rows of bytes."""
    def chunk(kind, data):
        body = kind + data
        return (struct.pack(">I", len(data)) + body
                + struct.pack(">I", zlib.crc32(body)))

    raw = b"".join(b"\0" + bytes(row) for row in pixels)
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n")
        file.write(chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 0, 0, 0, 0)))
        file.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        file.write(chunk(b"IEND", b""))


def write_sheet(path):
    """Write a picture of all the art, twice its size, on grey."""
    width, x, y, row_height = 620, 4, 4, 0
    places = []
    for name, w, h, ink, dark in sheet:
        if x + w + 4 > width:
            x, y, row_height = 4, y + row_height + 6, 0
        places.append((x, y, ink, dark))
        x += w + 6
        row_height = max(row_height, h)
    height = y + row_height + 4
    pixels = [[128] * (width * 2) for _ in range(height * 2)]
    for left, top, ink, dark in places:
        for points, value in ((dark, 0), (ink, 255)):
            for px, py in points:
                for i in (0, 1):
                    for j in (0, 1):
                        pixels[(top + py) * 2 + j][(left + px) * 2 + i] = (
                            value)
    write_png(path, width * 2, height * 2, pixels)


SMALL_SEED = [
    "..#...#...#..",
    "...#..#..#...",
    "#...#.#.#...#",
    ".##..###..##.",
    "...#######...",
    "......#......",
    "......#......",
    "......#......",
    ".....###.....",
    ".....###.....",
    ".....###.....",
    "......#......",
]


CUSTOM_ICON = -16455    # kCustomIconResource


def icon_shade(x, y):
    """Whether a pixel of the icon's ground is black.

    A quarter of them, each row two pixels on from the one above: a
    light grey without lines of dots.
    """
    return (x + 2 * y) % 4 == 0


def icon_pixels(shade=icon_shade):
    """Return the black pixels of the large icon, and its mask.

    The seed on a grey disc, 32 x 32. The disc has a black rim of two
    pixels, and the seed is white with a black edge of one pixel, so it
    stands out from the grey. shade says which pixels make the grey.
    """
    def within(radius):
        return {(x, y) for x in range(32) for y in range(32)
                if (x - 15.5) ** 2 + (y - 15.5) ** 2 <= radius ** 2}

    disc, inside = within(15.6), within(13.6)
    white = set()

    def line(x0, y0, x1, y1):
        steps = int(max(abs(x1 - x0), abs(y1 - y0), 1) * 2)
        for i in range(steps + 1):
            white.add((int(round(x0 + (x1 - x0) * i / steps)),
                       int(round(y0 + (y1 - y0) * i / steps))))

    for i in range(5):      # the tuft: five hairs with a tip each
        angle = math.radians(-90 + (i - 2) * 33)
        end_x = int(round(15.5 + math.cos(angle) * 9))
        end_y = int(round(14.5 + math.sin(angle) * 8.5))
        line(15.5, 14.5, end_x, end_y)
        white |= {(end_x + dx, end_y + dy) for dx in (-1, 0, 1)
                  for dy in (-1, 0, 1)} - {
            (end_x - 1, end_y - 1), (end_x + 1, end_y - 1)}
    line(15, 14, 15, 21)
    line(16, 14, 16, 21)
    for x in range(14, 18):     # the seed
        for y in range(21, 27):
            if (x, y) not in ((14, 21), (17, 21), (14, 26), (17, 26)):
                white.add((x, y))
    edge = {(x + dx, y + dy) for x, y in white for dx in (-1, 0, 1)
            for dy in (-1, 0, 1)} - white
    grey = {(x, y) for x, y in inside if shade(x, y)}
    return ((disc - inside) | edge | (grey - white)) & disc, disc


def write_icon():
    """Write mac/icon.r: the large icon and the small one, each twice."""
    black, disc = icon_pixels()

    def rows(points):
        """Return each row of the icon as eight hexadecimal digits."""
        return [
            "%08X" % sum(1 << (31 - x) for x in range(32)
                         if (x, y) in points)
            for y in range(32)
        ]

    large = [f'    $"{row}"' for row in rows(black) + rows(disc)]
    # The small icon, for the application menu and the Finder's lists:
    # the seed alone, black, because a disc of 16 pixels leaves it no
    # room. Its mask is one pixel wider, a white edge on any ground.
    small = {(x + 1, y + 2) for y, row in enumerate(SMALL_SEED)
             for x, dot in enumerate(row) if dot == "#"}
    cover = {(x + dx, y + dy) for x, y in small for dx in (-1, 0, 1)
             for dy in (-1, 0, 1)}
    little = [
        '    $"%04X"' % sum(1 << (15 - x) for x in range(16)
                          if (x, y) in points)
        for points in (small, cover) for y in range(16)
    ]
    # Each icon twice. 128 is the one the bundle names: the Finder
    # copies it into its desktop database. CUSTOM_ICON is where System 7
    # looks in a file whose Finder flags say "has a custom icon", and
    # that needs no database: it also shows on a locked disk, where the
    # Finder can record nothing and would show a plain application.
    lines = ["/* GENERATED by tools/gen_art.py - do not edit */", ""]
    for number in (128, CUSTOM_ICON):
        lines += [f"data 'ICN#' ({number}) {{", *large, "};", ""]
        lines += [f"data 'ics#' ({number}) {{", *little, "};", ""]
    with open(os.path.join(ROOT, "mac", "icon.r"), "w") as file:
        file.write("\n".join(lines))


if __name__ == "__main__":
    write_source()
    write_icon()
    if len(sys.argv) > 1:
        write_sheet(sys.argv[1])
