"""The game core, loaded as a shared library, for the tests.

    game = core.Game()
    game.frame(core.RIGHT)          # one frame with a key held
    game.player_x, game.get("OBJECT_X", 2)
    game.set("GRACE", 0)

The field names are those of tests/api.h without the F_.
"""

import ctypes
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LIBRARY = os.path.join(ROOT, "build", "native", "libpuffseed.so")

UP, DOWN, LEFT, RIGHT, FIRE, PAUSE, ESCAPE, SHIFT = (
    1, 2, 4, 8, 16, 32, 64, 128)
FRAMES_PER_SECOND = 30
# frames of the original per frame of this game
SPEED_SCALE = 353 / 256
ORIGINAL_FRAMES_PER_SECOND = FRAMES_PER_SECOND * SPEED_SCALE


def _names(path, prefix):
    """Return the names of an enum in a header, in order."""
    with open(path) as header:
        text = header.read()
    return re.findall(r"^\s+" + prefix + r"(\w+)[,\s]", text, re.M)


FIELDS = {
    name: number
    for number, name in enumerate(
        _names(os.path.join(HERE, "api.h"), "F_"))
    if name != "COUNT"
}


def _enum(text, first):
    """Return the names of the enum in puffseed.h that starts with first."""
    start = text.index(first)
    body = text[start:text.index("}", start)]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return [name.strip().split("=")[0].strip()
            for name in body.split(",") if name.strip()]


with open(os.path.join(ROOT, "core", "puffseed.h")) as _header:
    _text = _header.read()
OBJECT_TYPES = _enum(_text, "PS_OBJECT_NONE")
MODES = _enum(_text, "PS_MODE_TITLE")
SOUNDS = _enum(_text, "PS_SOUND_NONE")
MESSAGES = _enum(_text, "PS_MESSAGE_NONE")
PICTURES = _enum(_text, "PIC_FERN")
STEAM, MOTE, BEETLE, SPIDER, DRIP, COG, MOTH, HALF = range(1, 9)
(MODE_TITLE, MODE_PLAY, MODE_LOSING, MODE_PAUSED, MODE_PLANT, MODE_BLOOM,
 MODE_WAIT) = range(7)
PLANT_GLIDE, PLANT_TURN, PLANT_CLOSE, PLANT_FADE = range(1, 5)
SOUND_AFTER = 0x80
SPARK_PLACES = 18
ZONE_SOLID, ZONE_THORN, ZONE_STEAM, ZONE_LEFT, ZONE_RIGHT, ZONE_BED = (
    1, 2, 4, 8, 16, 32)

_library = ctypes.CDLL(LIBRARY)
_library.ps_test_new.restype = ctypes.c_void_p
_library.ps_test_free.argtypes = [ctypes.c_void_p]
_library.ps_test_get.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
_library.ps_test_get.restype = ctypes.c_long
_library.ps_test_set.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_long]
_library.ps_frame.argtypes = [
    ctypes.c_void_p, ctypes.c_uint, ctypes.c_int]
_library.ps_start_level_at.argtypes = [ctypes.c_void_p, ctypes.c_int]
_library.ps_place.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]


_library.ps_test_screen_new.restype = ctypes.c_void_p
_library.ps_test_screen_free.argtypes = [ctypes.c_void_p]
_library.ps_render.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
_library.ps_show_guides.argtypes = [ctypes.c_void_p, ctypes.c_int]
_library.ps_test_bitmap.argtypes = [ctypes.c_void_p, ctypes.c_int]
_library.ps_test_bitmap.restype = ctypes.POINTER(ctypes.c_ushort)
_library.ps_test_saver_has_the_screen.argtypes = [ctypes.c_long]
_library.ps_test_dirty_count.argtypes = [ctypes.c_void_p]
_library.ps_test_dirty.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_int]

WIDTH, HEIGHT, ROW_WORDS = 512, 342, 32


class Screen:
    """The picture of a game: a bitmap of 512 x 342, a 1 is black."""

    def __init__(self):
        self.pointer = _library.ps_test_screen_new()

    def __del__(self):
        _library.ps_test_screen_free(self.pointer)

    def render(self, game):
        """Draw the game as it is now; return what changed."""
        _library.ps_render(self.pointer, game.pointer)
        return [
            tuple(_library.ps_test_dirty(self.pointer, index, part)
                  for part in range(4))
            for index in range(_library.ps_test_dirty_count(self.pointer))
        ]

    def show_guides(self, shown):
        """Ask for the rulers and the room's number, or for none."""
        _library.ps_show_guides(self.pointer, int(shown))

    def words(self, background=False):
        """Return the bitmap as a list of 16 bit words."""
        pointer = _library.ps_test_bitmap(self.pointer, int(background))
        return pointer[:ROW_WORDS * HEIGHT]

    def save(self, path, background=False, scale=1):
        """Write the bitmap as a PNG file."""
        import struct
        import zlib

        words = self.words(background)
        rows = []
        for y in range(HEIGHT):
            row = bytearray()
            for word in words[y * ROW_WORDS:(y + 1) * ROW_WORDS]:
                for bit in range(15, -1, -1):
                    row += (b"\0" if word >> bit & 1 else b"\xff") * scale
            rows += [b"\0" + bytes(row)] * scale

        def chunk(kind, data):
            body = kind + data
            return (struct.pack(">I", len(data)) + body
                    + struct.pack(">I", zlib.crc32(body)))

        with open(path, "wb") as file:
            file.write(b"\x89PNG\r\n\x1a\n")
            file.write(chunk(b"IHDR", struct.pack(
                ">IIBBBBB", WIDTH * scale, HEIGHT * scale, 8, 0, 0, 0, 0)))
            file.write(chunk(b"IDAT", zlib.compress(b"".join(rows), 9)))
            file.write(chunk(b"IEND", b""))


def picture_data(path):
    """Return the pixels of a PNG file as save writes them."""
    import struct
    import zlib

    with open(path, "rb") as file:
        data = file.read()
    position, packed = 8, b""
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position:position + 8])
        if kind == b"IDAT":
            packed += data[position + 8:position + 8 + length]
        position += 12 + length
    return zlib.decompress(packed)


def title_screen():
    """Return the picture of the title as README.md shows it."""
    game, screen = Game(), Screen()
    for _ in range(40):
        game.frame()
        screen.render(game)
    return screen


class Game:
    """One game, at the title screen when it is made."""

    def __init__(self, difficulty=1, level=None):
        self.pointer = _library.ps_test_new()
        self.frames = 0
        self.sounds = []  # every sound since the start
        self.set("DIFFICULTY", difficulty)
        if level is not None:
            self.start_level(level)

    def __del__(self):
        _library.ps_test_free(self.pointer)

    def get(self, field, index=0):
        return _library.ps_test_get(self.pointer, FIELDS[field], index)

    def set(self, field, value, index=0):
        _library.ps_test_set(self.pointer, FIELDS[field], index, value)

    def __getattr__(self, name):
        field = name.upper()
        if field not in FIELDS:
            raise AttributeError(name)
        return self.get(field)

    def frame(self, keys=0, digit=None, count=1):
        """Run frames with the same keys held."""
        for _ in range(count):
            _library.ps_frame(self.pointer, keys, ord(digit or "\0"))
            digit = None
            self.frames += 1
            self.sounds += [
                self.get("SOUND", i) for i in range(self.sound_count)]

    def press(self, keys, digit=None):
        """Press keys for one frame, then release them for one."""
        self.frame(keys, digit)
        self.frame(0)

    def start_level(self, level):
        _library.ps_start_level_at(self.pointer, level)

    def place(self, x, y, room=None):
        """Move the seed, and to another room of the level."""
        _library.ps_place(
            self.pointer, -1 if room is None else room, x, y)

    def objects(self):
        """Return (index, type, x, y) of every live object."""
        found = []
        for index in range(self.object_count):
            kind = self.get("OBJECT_TYPE", index)
            if kind:
                found.append((index, kind, self.get("OBJECT_X", index),
                              self.get("OBJECT_Y", index)))
        return found

    def zones(self):
        """Return (type, left, right, top, bottom) of every zone."""
        return [
            tuple(self.get("ZONE", index * 5 + part) for part in range(5))
            for index in range(self.zone_count)
        ]


def saver_has_the_screen(attributes):
    """Return how the Mac layer reads a screen saver's answer."""
    return bool(_library.ps_test_saver_has_the_screen(attributes))
