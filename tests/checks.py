#!/usr/bin/env python3
"""Checks of single features of the game core.

Usage: checks.py [name...], where the names are the keys of CHECKS below.
Without a name, all of them run.

These are the checks of the original game, which ran it in an emulator
of the Minimal 64x4. Here the core is a library on this computer, so
they are exact and take no time.
"""

import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import core  # noqa: E402
from core import Game  # noqa: E402

LEVELS = 5
V_SIDE, V_PUFF, V_DIVE = 795, -1060, 1104


def rooms(level):
    """Return the numbers of the rooms of a level."""
    return range(1 if level == 4 else 12)


def hold(game, frames, keys=0, **values):
    """Run frames with values forced before each one, such as grace=43."""
    for _ in range(frames):
        for name, value in values.items():
            game.set(name.upper(), value)
        game.frame(keys)


def check_pause():
    """The seed must stand still while paused, and move again afterwards."""
    game = Game(level=0)
    game.frame(count=10)
    game.press(core.PAUSE)
    before = (game.player_x_fixed, game.player_y_fixed)
    game.frame(count=60)
    paused = (game.player_x_fixed, game.player_y_fixed)
    shown = game.message
    game.press(core.PAUSE)
    game.frame(count=10)
    after = (game.player_x_fixed, game.player_y_fixed)
    passed = before == paused != after and shown == 2 and not game.message
    return passed, (before, paused, after, shown)


def check_pause_escape():
    """Escape must lead to the title from a paused game too."""
    game = Game(level=0)
    game.frame(count=10)
    game.press(core.PAUSE)
    game.frame(count=10)
    game.press(core.ESCAPE)
    return game.mode == core.MODE_TITLE and not game.quit, (
        game.mode, game.quit)


def pixels_differ(screen, left, top, right, bottom):
    """Count the pixels in which the picture differs from its room."""
    shown, room = screen.words(), screen.words(True)
    count = 0
    for y in range(top, bottom):
        for x in range(left, right):
            word = y * core.ROW_WORDS + (x >> 4)
            count += (shown[word] ^ room[word]) >> (15 - (x & 15)) & 1
    return count


def check_pause_hint():
    """A paused game must say below "PAUSED" how to go on."""
    game = Game(level=0)
    game.frame(count=10)
    game.press(core.PAUSE)
    screen = core.Screen()
    screen.render(game)
    screen.render(game)
    # the rows of the small line
    letters = pixels_differ(screen, 150, 172, 362, 180)
    return letters > 200, letters


def flame(screen, left, top):
    """Return the part of a lantern's glass that holds its flame."""
    room = screen.words(True)
    return tuple(
        room[y * core.ROW_WORDS + (x >> 4)] >> (15 - (x & 15)) & 1
        for y in range(top + 20, top + 35)
        for x in range(left + 8, left + 24))


def check_lanterns():
    """The flames of the lanterns must flicker, and not in step.

    The last level has two lanterns side by side.
    """
    game = Game(level=4)
    screen = core.Screen()
    left_flames, right_flames, same = [], [], 0
    for _ in range(240):
        game.frame()
        screen.render(game)
        left_flames.append(flame(screen, 215, 61))
        right_flames.append(flame(screen, 266, 61))
        same += left_flames[-1] == right_flames[-1]
    changes = sum(a != b for a, b in zip(left_flames, left_flames[1:]))
    shapes = (len(set(left_flames)), len(set(right_flames)))
    both = set(left_flames) == set(right_flames)
    # a flame is white in the dark glass, and stays inside it
    lit = min(len(shape) - sum(shape) for shape in left_flames)
    passed = (shapes == (6, 6) and both and same == 0
              and 40 <= changes <= 80 and lit >= 20
              and same_picture(screen, game))
    return passed, (shapes, both, same, changes, lit)



def check_escape_quits():
    """Escape leads to the title, and from there out of the game."""
    game = Game(level=0)
    game.frame(count=10)
    game.press(core.ESCAPE)
    at_title = (game.mode, game.quit)
    game.frame(count=10)
    game.press(core.ESCAPE)
    return at_title == (core.MODE_TITLE, 0) and game.quit == 1, at_title


def check_gameover():
    """Leave the seed alone until every life is gone, then start again."""
    game = Game()
    game.frame(count=10)
    game.press(core.FIRE)
    for _ in range(3000):
        game.frame()
        if game.mode == core.MODE_WAIT:
            break
    over = (game.lives, game.message, game.prompt)
    game.frame(count=60)
    game.press(core.FIRE)
    title = game.mode
    game.frame(count=10)
    game.press(core.FIRE)
    again = (game.mode, game.lives, game.puffs)
    passed = (over == (0, 3, 1) and title == core.MODE_TITLE
              and again == (core.MODE_PLAY, 4, 6))
    return passed, (over, title, again, game.frames)


def check_difficulty():
    """Left and right on the title set the puffs the seed can store."""
    shown = []
    for moves, expected in (
            ((), 6),
            ((core.LEFT, core.LEFT), 8),
            ((core.RIGHT, core.RIGHT), 4),
            ((core.RIGHT, core.LEFT), 6)):
        game = Game()
        game.frame(count=5)
        for move in moves:
            game.press(move)
        game.press(core.FIRE)
        shown.append((expected, game.puffs, game.puffs_max))
    return all(e == p == m for e, p, m in shown), shown


def check_levels():
    """Winning a level must open the next one, and the last the title."""
    game = Game(level=0)
    game.set("LIVES", 2)
    seen = []
    for _ in range(4):
        game.frame(count=5)
        win(game)
        game.frame(count=320)  # the seed is planted and the plant grows
        waiting = game.mode
        game.press(core.FIRE)
        seen.append((waiting, game.level, game.room_number,
                     game.motes_needed, game.mote_count, game.lives))
    win(game)
    game.frame(count=320)
    score, best = game.score, game.get("BEST_SCORE", 1)
    game.press(core.FIRE)
    expected = [
        (core.MODE_WAIT, 1, 0, 14, 0, 2),
        (core.MODE_WAIT, 2, 9, 16, 0, 2),
        (core.MODE_WAIT, 3, 11, 18, 0, 2),
        (core.MODE_WAIT, 4, 0, 3, 0, 3),  # level 4 needs all its motes
    ]
    passed = (seen == expected and score == best != 0
              and game.mode == core.MODE_TITLE)
    return passed, (seen, score, best, game.mode)


def win(game, motes=None):
    """Give the seed the light it needs and put it on its level's bed."""
    bed_rooms = {0: 3, 1: 11, 2: 3, 3: 0, 4: 0}
    game.set("MOTE_COUNT", game.motes_needed if motes is None else motes)
    game.place(60, 60, bed_rooms[game.level])
    bed = next(zone for zone in game.zones() if zone[0] == core.ZONE_BED)
    for _ in range(30):
        game.place(bed[1] * 2 + 8, bed[3] - 18)
        game.set("GRACE", 40)
        game.frame()
        if game.mode != core.MODE_PLAY:
            return
    raise AssertionError("the bed did not take the seed")


def planting(level, found):
    """Plant a seed with these motes found; return what each frame shows.

    A frame is (mode, stage, seed visible, seed x, seed y, radius, angle,
    bloom stage, sounds, changed pixels at the places of the ring, and
    at the spot where the plant comes out, shape of the sparks, the
    row from which the soil hides the seed).
    """
    game = Game(level=level)
    game.frame(count=5)
    for mote in found:
        game.set("MOTE_FLAG", 1, mote)
    win(game, len(found) if found else None)
    bed = next(zone for zone in game.zones() if zone[0] == core.ZONE_BED)
    screen = core.Screen()
    frames = []
    heard = len(game.sounds)
    for _ in range(400):
        screen.render(game)
        shown, room = screen.words(), screen.words(True)
        lit = []
        # where the middle of each place's spark should be on the screen
        radius = game.spark_radius * 4 / 3
        for place in range(core.SPARK_PLACES):
            turn = (game.spark_angle / 8192 + place / core.SPARK_PLACES)
            x = (bed[1] * 2 + 32) * 1.28 + radius * math.sin(turn * math.tau)
            y = 28 + (200 - 16) * 1.4 - radius * math.cos(turn * math.tau)
            white = 0
            for near_y in range(round(y) - 2, round(y) + 3):
                for near_x in range(round(x) - 2, round(x) + 3):
                    word = near_y * core.ROW_WORDS + (near_x >> 4)
                    white += (shown[word] ^ room[word]) >> (
                        15 - (near_x & 15)) & 1
            lit.append(white)
        # and at the spot where the plant comes out of the soil
        spot_x, spot_y = round((bed[1] * 2 + 32) * 1.28), 298
        spot = sum(
            (shown[y * core.ROW_WORDS + (x >> 4)]
             ^ room[y * core.ROW_WORDS + (x >> 4)]) >> (15 - (x & 15)) & 1
            for y in range(spot_y - 3, spot_y + 4)
            for x in range(spot_x - 3, spot_x + 4))
        frames.append((
            game.mode, game.plant_stage, game.player_visible,
            game.player_x, game.player_y, game.spark_radius,
            game.spark_angle, game.bloom_stage,
            tuple(game.sounds[heard:]), tuple(lit), spot,
            game.spark_shape, game.player_soil))
        heard = len(game.sounds)
        if game.mode == core.MODE_WAIT:
            break
        game.frame()
    return game, bed, frames


def check_planting():
    """A seed that lands on its bed is planted before the plant grows.

    It stays on the screen and glides to the middle of the bed; a ring
    with a spark for each mote found, and a hole for each one missed,
    grows, turns slowly, fast and slowly again, and closes while the
    seed sinks into the soil; the chimes follow each other and the
    phrase follows the last of them, when the plant starts to rise.
    """
    bad = []
    # the chimes are as far apart as the chime in mac/sounds.r is long
    with open(os.path.join(core.ROOT, "mac", "sounds.r")) as file:
        number = 128 + core.SOUNDS.index("PS_SOUND_MOTE")
        data = re.search(rf"data 'snd ' \({number},.*?\{{(.*?)\}};",
                         file.read(), re.S)[1]
    size = sum(len(part.replace(" ", "")) // 2
               for part in re.findall(r'\$"([0-9A-Fa-f ]+)"', data))
    with open(os.path.join(core.ROOT, "core", "game.c")) as file:
        apart = int(re.search(r"#define CHIME_FRAMES (\d+)", file.read())[1])
    # 42 bytes of headers, then 11127 samples a second
    length = (size - 42) / 11127.27 * core.FRAMES_PER_SECOND
    if not apart - 0.5 <= length <= apart + 0.05:
        bad.append(("chime", apart, length))
    missed = {2, 5, 9, 10, 14, 17}
    found = [mote for mote in range(18) if mote not in missed]
    chime = core.SOUNDS.index("PS_SOUND_MOTE") | core.SOUND_AFTER
    for level, motes, phrase in ((0, found, "PS_SOUND_ROOTED"),
                                 (4, [], "PS_SOUND_WON")):
        game, bed, frames = planting(level, motes)
        name = f"level {level + 1}"
        modes = [frame[0] for frame in frames]
        planted = [f for f in frames if f[0] == core.MODE_PLANT]
        if (modes[0] != core.MODE_PLANT or modes[-1] != core.MODE_WAIT
                or core.MODE_BLOOM not in modes):
            bad.append((name, "modes", sorted(set(modes))))
            continue
        # the seed stays, and nothing is said at the landing
        if not frames[0][2] or frames[0][8]:
            bad.append((name, "at the landing", frames[0][2], frames[0][8]))
        # it takes 4.5 to 6.5 seconds
        if not 135 <= len(planted) <= 195:
            bad.append((name, "frames of planting", len(planted)))
        # the seed is at the bed's middle when the ring starts, and it
        # never moved up or down on the way
        turning = [f for f in planted if f[1] == core.PLANT_TURN]
        middle = bed[1] * 2 + 20
        if turning[0][3] != middle or turning[0][4] != frames[0][4]:
            bad.append((name, "seed at the ring's start", turning[0][3:5],
                        middle))
        # the ring grows to 30 units and turns slowly, fast, slowly
        steps = [(b[6] - a[6]) % 8192 for a, b in zip(turning, turning[1:])]
        third = len(steps) // 3
        slow, fast, late = (sum(part) / len(part) for part in (
            steps[2:8], steps[third:2 * third], steps[-8:-2]))
        if max(f[5] for f in turning) != 30 or not slow < fast > late:
            bad.append((name, "ring", max(f[5] for f in turning),
                        slow, fast, late))
        # a spark for each mote found, a hole for each one missed
        whole = next(f for f in turning if f[5] == 30)
        expected = set(motes) if motes else set(range(18))
        lit = {place for place in range(18) if whole[9][place]}
        if lit != expected:
            bad.append((name, "sparks", sorted(lit)))
        # the seed sinks while the ring closes, down into the soil
        closing = [f for f in planted if f[1] == core.PLANT_CLOSE]
        sunk = closing[-1][4] - closing[0][4]
        if (not all(a[4] <= b[4] and a[5] >= b[5]
                    for a, b in zip(closing, closing[1:]))
                or closing[-1][4] not in (207, 208)
                or game.player_visible):
            bad.append((name, "sinking", sunk, game.player_visible))
        # the soil hides the seed's foot from the landing on, so that
        # nothing of it vanishes when it starts to sink
        if {f[12] for f in planted if f[2]} != {209}:
            bad.append((name, "soil", sorted({f[12] for f in planted})))
        # the sparks grow through their sizes as the ring opens, and
        # shrink through them as it closes
        shapes = [f[11] for f in closing]
        opening = [f[11] for f in turning[1:]]
        if (opening != sorted(opening, reverse=True)
                or set(opening) != {0, 1, 2}
                or any(f[11] for f in turning if f[5] == 30)
                or shapes != sorted(shapes)
                or set(shapes) != {0, 1, 2}
                or any(f[11] != 3 for f in planted
                       if f[1] == core.PLANT_FADE)):
            bad.append((name, "shapes", shapes))
        # the sparks meet and fade where the plant will come out
        fading = [f for f in planted if f[1] == core.PLANT_FADE]
        if not fading or not all(f[10] for f in fading):
            bad.append((name, "fading", [f[10] for f in fading]))
        # the sparks are gone before the plant, which then grows
        growing = [f for f in frames if f[0] == core.MODE_BLOOM]
        if (any(f[7] for f in planted) or any(f[1] for f in growing)
                or any(sum(f[9]) for f in growing[:1])
                or growing[-1][7] == 0):
            bad.append((name, "plant", [f[7] for f in growing][-3:]))
        # chimes back to back while the ring is out, then the phrase,
        # when the plant starts, and not before the last chime is over
        sounds = [(index, sound) for index, frame in enumerate(frames)
                  for sound in frame[8]]
        chimes = [index for index, sound in sounds if sound == chime]
        last = sounds[-1] if sounds else (0, 0)
        spoken = core.SOUNDS.index(phrase) | core.SOUND_AFTER
        gaps = {b - a for a, b in zip(chimes, chimes[1:])}
        if (len(chimes) < 10 or gaps != {9}
                or [sound for _, sound in sounds[:-1]] != [chime] * len(chimes)
                or last != (len(planted), spoken)
                or last[0] < chimes[-1] + 9
                or chimes[0] != frames.index(turning[0]) + 1):
            bad.append((name, "sounds", len(planted),
                        frames.index(turning[0]), sounds))
    return not bad, bad


def check_extra_seed():
    """Only a level with all of its motes found gives a seed back."""
    cases = (
        ("the motes needed", 2, None),
        ("all but one", 2, -1),
        ("all", 2, 0),
        ("all, with four seeds", 4, 0),
    )
    seen = {}
    for name, seeds, short in cases:
        game = Game(level=0)
        game.set("LIVES", seeds)
        game.frame(count=5)
        win(game, None if short is None else game.motes_in_level + short)
        seen[name] = game.lives
    in_level = []
    for level in range(LEVELS):
        game = Game(level=level)
        game.frame(count=5)
        in_level.append((game.motes_in_level, game.motes_needed))
    expected = {
        "the motes needed": 2,
        "all but one": 2,
        "all": 3,
        "all, with four seeds": 4,
    }
    passed = (seen == expected
              and in_level == [(18, 12), (18, 14), (18, 16), (18, 18),
                               (0, 3)])
    return passed, (seen, in_level)


def check_level_select():
    """Shift and 8 3 8 on the title, then 1 to 5, must start that level."""
    bad = []
    for digit in range(LEVELS):
        for case, expected in (("held", digit), ("not held", None),
                               ("released early", None)):
            game = Game()
            game.frame(count=5)
            for step, key in enumerate("838"):
                shift = core.SHIFT
                if case == "not held" or (
                        case == "released early" and step == 2):
                    shift = 0
                game.frame(shift, key)
                game.frame(shift)
            prompt = game.select_prompt
            game.frame(0, str(digit + 1))
            game.frame(0)
            found = game.level if game.mode == core.MODE_PLAY else None
            if found != expected or prompt != (expected is not None):
                bad.append((digit, case, found, prompt))
            if expected is not None and game.score != 50:
                bad.append((digit, case, "score", game.score))
    return not bad, bad


def path_length(game, kind, part, frames):
    """Return how far an object moves in a room per frame."""
    index = next(i for i, k, _, _ in game.objects() if k == kind)
    field = "OBJECT_X_FIXED" if part == "x" else "OBJECT_Y_FIXED"
    moved = 0
    last = game.get(field, index)
    for _ in range(frames):
        game.place(340, 60)
        hold(game, 1, settle=0, grace=0, dead=0)
        now = game.get(field, index)
        moved += abs(now - last)
        last = now
    return moved / frames / 256


def check_monster_speed():
    """Beetles, spiders and moths must be a little faster on hard."""
    paths = {}
    for name, level, room, kind, part in (
            ("beetle", 0, 1, core.BEETLE, "x"),
            ("spider", 0, 11, core.SPIDER, "y"),
            ("moth", 3, 10, core.MOTH, "x")):
        for difficulty in (1, 2):
            game = Game(difficulty, level)
            game.place(340, 60, room)
            game.frame(count=20)
            paths[name, difficulty] = path_length(game, kind, part, 80)
    passed = all(
        1.02 < paths[name, 2] / paths[name, 1] < 1.15
        for name in ("beetle", "spider", "moth"))
    return passed, paths


def moth_of(game):
    return next((x, y) for _, kind, x, y in game.objects()
                if kind == core.MOTH)


def check_moth():
    """The moth must follow the seed, flee from a puff and fly home."""
    # room 10 of level 4, with the seed held still at (170, 120)
    game = Game(level=3)
    game.place(170, 120, 10)

    def stay(frames, **values):
        for _ in range(frames):
            game.place(170, 120)
            hold(game, 1, settle=0, **values)

    start = moth_of(game)
    stay(65, grace=0)
    followed = moth_of(game)
    stay(15, grace=0, puffing=4)
    fled = moth_of(game)
    stay(95, grace=43)
    home = moth_of(game)
    passed = (
        game.room_number == 10
        and followed[0] > start[0] + 30
        and followed[1] > start[1] + 30
        and fled[0] < followed[0] - 10
        and fled[1] < followed[1] - 10
        and abs(home[0] - 64) < 8
        and abs(home[1] - 40) < 14
    )
    return passed, (start, followed, fled, home)


def blow(game, seed, place_of_moth):
    """Puff at the moth, with seed and moth held at their places before."""
    moth = next(i for i, kind, _, _ in game.objects() if kind == core.MOTH)
    for frame in range(9):
        game.place(*seed)
        if frame < 2:
            game.set("OBJECT_X", place_of_moth[0], moth)
            game.set("OBJECT_Y", place_of_moth[1], moth)
        hold(game, 1, settle=0, grace=0, dead=0, puffing=4)


# the places of seed and moth to break each cog of level 5; two only on hard
BOSS_BLOWS = [
    ((60, 60), (100, 60)),
    ((320, 60), (280, 60)),
    ((188, 165), (188, 128)),
]
BOSS_BLOWS_HARD = [
    ((50, 115), (80, 118)),
    ((325, 115), (295, 118)),
] + BOSS_BLOWS


def kinds(game):
    return [kind for _, kind, _, _ in game.objects()]


def fight(game, blows, wait=15):
    """Break the cogs; return light and objects left after each blow."""
    steps = []
    for seed, place_of_moth in blows:
        blow(game, seed, place_of_moth)
        for _ in range(wait):
            game.place(*seed)
            hold(game, 1, settle=0, grace=43)
        found = kinds(game)
        steps.append((game.mote_count, found.count(core.COG),
                      found.count(core.MOTH)))
    return steps


def check_boss():
    """Level 5: the moth's start, the number of cogs, and the end."""
    bad = []
    for difficulty, blows in ((1, BOSS_BLOWS), (2, BOSS_BLOWS_HARD)):
        game = Game(difficulty, 4)
        game.frame(count=5)
        fresh = (game.zones(), game.decal_count)
        # the moth is still near the bed, and not at the lights
        if moth_of(game)[1] < 100 or kinds(game).count(core.COG) != len(
                blows):
            bad.append((difficulty, "start", moth_of(game), kinds(game)))
        needed = game.motes_needed
        fight(game, blows)
        # the room must be as before, with nothing left of cogs and moths
        for _ in range(45):
            game.place(60, 60)
            hold(game, 1, settle=0, grace=43)
        cleared = (game.zones(), game.decal_count)
        left = kinds(game)
        if (needed != len(blows) or game.mote_count != needed
                or cleared != fresh
                or {core.COG, core.MOTH, core.HALF} & set(left)
                or left.count(core.STEAM) != 6):
            bad.append((difficulty, "end", needed, game.mote_count, left))

        # a seed that is at the bed already has to wait for that
        game = Game(difficulty, 4)
        game.frame(count=5)
        fight(game, blows)
        planted = []
        for _ in range(45):
            game.place(188, 186)
            game.set("GRACE", 43)
            game.frame()
            planted.append(game.mode != core.MODE_PLAY)
        if any(planted[:7]) or not planted[-1]:
            bad.append((difficulty, "planted", planted))
    return not bad, bad


def check_jam():
    """A moth blown into a cog must stop it, and only count in level 5."""
    game = Game(level=3)
    game.place(340, 92, 10)
    game.frame(count=5)
    before = len(game.sounds)
    plain = fight(game, [((240, 60), (276, 60))], wait=30)
    plain_sounds = [core.SOUNDS[s] for s in game.sounds[before:]]
    decals = [core.PICTURES[game.get("DECAL_PICTURE", i)]
              for i in range(game.decal_count)]

    game = Game(level=4)
    game.frame(count=5)
    before = len(game.sounds)
    last = fight(game, BOSS_BLOWS, wait=40)
    last_sounds = [core.SOUNDS[s] for s in game.sounds[before:]
                   if core.SOUNDS[s] != "PS_SOUND_PUFF"]
    passed = (
        plain == [(0, 0, 0)]
        and plain_sounds == ["PS_SOUND_JAM"]
        and decals[:2] == ["PIC_COG_TOP", "PIC_MOTH"]
        and sorted(decals[2:]) == ["PIC_COG_LEFT", "PIC_COG_RIGHT"]
        and last == [(1, 2, 1), (2, 1, 1), (3, 0, 0)]
        and last_sounds == ["PS_SOUND_JAM"] * 3 + ["PS_SOUND_BED_READY"]
    )
    return passed, (plain, plain_sounds, decals, last, last_sounds)


def check_cog_breaks():
    """A jammed cog must break in three: two pieces swing out and fall.

    The upper third stays, with the moth. The lower thirds part to the
    left and the right, fall, and come to lie on the ground. The picture
    must stay right all the while. (The pieces are already swinging when
    blow returns, so only their later angles are seen here.)
    """
    game = Game(level=3)
    game.place(340, 92, 10)
    game.frame(count=5)
    screen = core.Screen()
    screen.render(game)
    blow(game, (240, 60), (276, 60))
    tracks, wrong, turns = {}, 0, set()
    for _ in range(70):
        game.place(240, 60)
        hold(game, 1, settle=0, grace=43)
        screen.render(game)
        wrong += not same_picture(screen, game)
        for index, kind, x, y in game.objects():
            if kind == core.HALF:
                tracks.setdefault(index, []).append((x, y))
                turns.add(game.get("OBJECT_SPRITE", index))
    starts = sorted(track[0][0] for track in tracks.values())
    ends = sorted(track[-1][0] for track in tracks.values())
    falls = [track[-1][1] - track[0][1] for track in tracks.values()]
    decals = [core.PICTURES[game.get("DECAL_PICTURE", i)]
              for i in range(game.decal_count)]
    passed = (len(tracks) == 2 and not wrong
              and ends[0] < starts[0] and ends[1] > starts[1]
              and min(falls) > 60 and len(turns) >= 6
              and core.HALF not in kinds(game) and len(decals) == 4)
    return passed, (len(tracks), wrong, starts, ends, falls, len(turns),
                    decals)


def check_title_moth():
    """The moth on the title must fly to and fro across the whole top."""
    game = Game()
    track = []
    for _ in range(30 * 30):
        game.frame()
        track.append(moth_of(game))
    x, y = zip(*track)
    passed = min(x) < 12 and max(x) > 364 and max(y) - min(y) > 10
    passed = passed and min(y) >= 20 and max(y) + 14 < 70  # above the motes
    return passed, (min(x), max(x), min(y), max(y))


def check_twinkle():
    """Now and then a star of the night sky must grow and shrink again.

    The title has that sky. A twinkle must come every 5 seconds, give
    or take 2, be short and small, and leave the sky whole.
    """
    game = Game()
    screen = core.Screen()
    screen.render(game)

    def sky():
        """The background's words, without the rows of moving text."""
        return list(screen.words(True))

    still = sky()
    twinkles, length, longest, widest, wrong = 0, 0, 0, 0, 0
    starts = []
    for frame in range(120 * 30):
        game.frame()
        screen.render(game)
        now = sky()
        changed = [index for index in range(len(now))
                   if now[index] != still[index]]
        if not changed:
            length = 0
            continue
        if length == 0:
            twinkles += 1
            starts.append(frame)
        length += 1
        longest = max(longest, length)
        rows = [index // core.ROW_WORDS for index in changed]
        columns = [index % core.ROW_WORDS for index in changed]
        widest = max(widest, max(rows) - min(rows) + 1,
                     (max(columns) - min(columns) + 1) * 16 - 16)
        wrong += not same_picture(screen, game)
    gaps = [later - sooner for sooner, later in zip(starts, starts[1:])]
    passed = (twinkles >= 20 and longest <= 8 and widest <= 11
              and not wrong and length == 0
              and min(gaps) >= 3 * 30 and max(gaps) <= 7 * 30
              and len(set(gaps)) > 5)
    return passed, (twinkles, longest, widest, wrong,
                    min(gaps, default=0), max(gaps, default=0))



def draft_dust(screen, left, top, right, bottom):
    """Return the pixels of a draft's area that differ from the room."""
    shown, room = screen.words(), screen.words(True)
    dust = set()
    for y in range(top, bottom):
        for x in range(left, right):
            word = y * core.ROW_WORDS + (x >> 4)
            if (shown[word] ^ room[word]) >> (15 - (x & 15)) & 1:
                dust.add((x, y))
    return dust


def check_draft():
    """A draft must show as dust that blows the way the draft pushes.

    Room 0 of level 1 has a draft to the right, room 5 one to the left.
    The seed is kept out of both.
    """
    results = []
    for room, area, direction in ((0, (327, 131, 492, 201), 1),
                                  (5, (337, 95, 481, 151), -1)):
        game = Game(level=0)
        game.place(60, 60, room)
        screen = core.Screen()
        game.frame()
        screen.render(game)
        still = draft_dust(screen, *area)   # the first picture: all of it
        last, along, against, counts, wrong = None, 0, 0, [], 0
        for _ in range(40):
            hold(game, 1, 0, grace=43, settle=0)
            game.place(60, 60)
            screen.render(game)
            dust = draft_dust(screen, *area)
            counts.append(len(dust))
            if last is not None:
                for shift in (1, 2, 3, 4):
                    along += len(dust & {
                        (x + shift * direction, y) for x, y in last})
                    against += len(dust & {
                        (x - shift * direction, y) for x, y in last})
            last = dust
            wrong += not same_picture(screen, game)
        results.append((room, min(counts), max(counts), along, against,
                        wrong, len(still)))
    passed = all(
        20 <= least and most <= 200 and along > 2 * against and not wrong
        for _, least, most, along, against, wrong, _ in results)
    return passed, results


def check_title_steam():
    """The short column of steam on the title must have a single wisp."""
    game = Game()
    game.frame(count=5)
    wisps = sum(kind == core.STEAM for _, kind, _, _ in game.objects())
    return wisps == 1, wisps


def room_sides(level, room):
    """Read the open sides of a room from the source."""
    with open(os.path.join(core.ROOT, "core", "rooms.c")) as file:
        source = file.read()
    prefix = ("room", "water", "tower", "obs", "boss")[level]
    match = re.search(
        rf"{prefix}{room}\[\] = \{{.*?C_EDGES, ([\d+]+)", source, re.S)
    return sum(int(bit) for bit in match[1].split("+"))


def check_walls(level):
    """The seed must leave a room through its openings, and only those."""
    # a doorway is open from y 64 to 179, a shaft from x 152 to 247
    beside_door = (24, 32, 40, 48, 56, 164, 172, 180, 188, 196, 204)
    beside_shaft = (6, 40, 80, 120, 136, 240, 256, 280, 320, 360)
    # side: bit, neighbour, speeds x and y, then positions in front of
    # the opening and of the wall beside it
    pushes = {
        "left": (1, -1, -V_SIDE, 0, (14, 100),
                 [(14, y) for y in beside_door]),
        "right": (2, 1, V_SIDE, 0, (356, 100),
                  [(352, y) for y in beside_door]),
        "up": (4, -4, 0, V_PUFF, (188, 40),
               [(x, 40) for x in beside_shaft]),
        "down": (8, 4, 0, V_DIVE, (188, 185),
                 [(x, 185) for x in beside_shaft]),
    }
    bad = []
    for room in rooms(level):
        sides = room_sides(level, room)
        for name, (bit, step, speed_x, speed_y, opening, wall) in (
                pushes.items()):
            game = Game(level=level)
            game.place(340, 92, room)
            if game.room_sides != sides:
                bad.append((room, "sides", game.room_sides, sides))
            for x, y in wall + [opening]:
                expected = room
                if (x, y) == opening and sides & bit:
                    expected = room + step
                for frame in range(11):
                    if frame < 3:  # a move may have undone the first one
                        game.place(x, y)
                    # hold the seed at speed, unharmed, for a few frames
                    hold(game, 1, grace=43, dead=0, settle=0,
                         player_vx=speed_x, player_vy=speed_y)
                if game.room_number != expected:
                    bad.append((room, name, (x, y), game.room_number))
                    break
    return not bad, bad


def check_entrances(level):
    """Nothing solid may be where the seed appears when it enters a room.

    It could not move there, and would come back to the same place.
    """
    # the hit box, x in steps of 2 units, for each open side: the seed can
    # come in at any height of a doorway, and anywhere across a shaft
    boxes = {
        "left": (1, 6, 12, 64, 179),
        "right": (2, 184, 190, 64, 179),
        "up": (4, 76, 123, 25, 42),
        "down": (8, 76, 123, 209, 226),
    }
    bad = []
    for room in rooms(level):
        game = Game(level=level)
        game.place(340, 92, room)
        if game.room_number != room:
            bad.append((room, "not shown", game.room_number))
        for name, (bit, left, right, top, bottom) in boxes.items():
            if not game.room_sides & bit:
                continue
            for kind, x1, x2, y1, y2 in game.zones():
                across = x1 <= right and x2 >= left
                if (kind == core.ZONE_SOLID and across
                        and y1 <= bottom and y2 >= top):
                    bad.append((room, name, x1, x2, y1, y2))
    return not bad, bad


def original_puff_rise():
    """Return how far a puff lifts the seed in the original, in units."""
    speed, rise = -48, 0
    while speed < 0:
        rise -= speed
        speed += 2
    return rise / 16


def check_timing():
    """Speeds and distances must be those of the original within 3%.

    The original's are its constants, in 1/16 unit per frame, at the
    41.5 frames a second measured in its emulator.
    """
    rate = 41.5
    found = {}

    # a puff from a steady fall, and the fall itself
    game = Game(level=0)
    game.frame(count=40)
    start = game.player_y_fixed
    game.frame(count=30)
    fall = (game.player_y_fixed - start) / 256
    found["fall, units a second"] = (15 / 16 * rate, fall)
    top = start = game.player_y_fixed
    game.press(core.FIRE)
    for _ in range(60):
        game.frame()
        top = min(top, game.player_y_fixed)
    found["puff rise, units"] = (original_puff_rise(), (start - top) / 256)

    # drifting sideways at full speed, in the open air of level 1 room 1
    game = Game(level=0)
    game.place(60, 100, 1)
    hold(game, 15, core.RIGHT, grace=43, settle=0)
    start = game.player_x_fixed
    hold(game, 30, core.RIGHT, grace=43, settle=0, player_vy=0)
    found["drift, units a second"] = (
        36 / 16 * rate, (game.player_x_fixed - start) / 256)

    # diving
    game = Game(level=0)
    game.place(200, 30, 1)
    hold(game, 15, core.DOWN, grace=43)
    start = game.player_y_fixed
    hold(game, 30, core.DOWN, grace=43)
    found["dive, units a second"] = (
        50 / 16 * rate, (game.player_y_fixed - start) / 256)

    # rising in the steam of the first room
    game = Game(level=0)
    game.place(116, 200)
    hold(game, 20, grace=43, settle=0)
    start = game.player_y_fixed
    hold(game, 30, grace=43)
    found["steam, units a second"] = (
        34 / 16 * rate, (start - game.player_y_fixed) / 256)

    # the time on the floor until the seed takes root
    game = Game(level=0)
    game.place(180, 190)
    frames = 0
    while game.mode == core.MODE_PLAY and frames < 300:
        game.set("GRACE", 0)
        game.frame()
        frames += game.settle > 0 or game.mode != core.MODE_PLAY
    found["rooting, seconds"] = (50 / rate, frames / 30)

    # creatures: the two beetles of level 1 room 1, the spider of room 11
    game = Game(level=0)
    game.place(340, 60, 1)
    found["beetle, units a second"] = (
        2 * rate, path_length(game, core.BEETLE, "x", 20) * 30)
    game.place(340, 60, 11)
    found["spider, units a second"] = (
        1 * rate, path_length(game, core.SPIDER, "y", 60) * 30)
    game = Game(level=0)
    game.place(340, 60, 1)
    game.frame(count=3)
    found["steam wisp, units a second"] = (
        2 * rate, path_length(game, core.STEAM, "y", 10) * 30)

    # a moth chasing the seed rests one frame in four
    game = Game(level=3)
    game.place(340, 180, 10)
    found["moth, units a second"] = (
        0.75 * rate, path_length(game, core.MOTH, "x", 60) * 30)

    # a drip: from its start until it is back at the top
    game = Game(level=0)
    game.place(60, 100, 9)
    drip = next(i for i, kind, _, _ in game.objects() if kind == core.DRIP)
    tops = []
    last = game.get("OBJECT_Y", drip)
    for frame in range(900):
        game.place(60, 100)
        hold(game, 1, grace=43, settle=0)
        now = game.get("OBJECT_Y", drip)
        if now < last:
            tops.append(frame)
        last = now
    found["drip period, seconds"] = (
        original_drip_period(24, 158) / rate, (tops[2] - tops[1]) / 30)

    bad = {name: pair for name, pair in found.items()
           if not 0.97 < pair[1] / pair[0] < 1.03}
    return not bad, bad or found


def original_drip_period(top, bottom):
    """Return the frames of the original from one fall to the next."""
    frames, y, speed = 60, top, 4
    while True:
        frames += 1
        if speed < 28:
            speed += 1
        y += speed >> 2
        if y >= bottom:
            return frames


def check_sounds():
    """Every event must start its sound, and only once."""
    bad = []
    game = Game()
    if [core.SOUNDS[s] for s in game.sounds] != []:
        bad.append(("start", game.sounds))
    game.frame(count=3)
    game.press(core.FIRE)
    names = [core.SOUNDS[s] for s in game.sounds]
    if names != ["PS_SOUND_LEVEL1", "PS_SOUND_PUFF"][:1]:
        bad.append(("level", names))

    # a puff, then a mote: level 1 room 8 has mote 0 at (328, 40)
    before = len(game.sounds)
    game.frame(count=5)
    game.press(core.FIRE)
    game.place(328, 42)
    hold(game, 3, grace=43)
    names = [core.SOUNDS[s] for s in game.sounds[before:]]
    if names != ["PS_SOUND_PUFF", "PS_SOUND_MOTE"]:
        bad.append(("puff and mote", names))

    # the last mote needed, the bed without enough light, a lost seed
    before = len(game.sounds)
    game.set("MOTE_COUNT", 11)
    game.place(56, 138, 9)
    hold(game, 3, grace=43)
    game.set("MOTE_COUNT", 3)
    game.place(60, 60, 3)
    for _ in range(20):
        game.place(330, 187)
        hold(game, 1, grace=43)
    game.set("DEAD", 1)
    game.frame(count=40)
    names = [core.SOUNDS[s] for s in game.sounds[before:]]
    if names != ["PS_SOUND_BED_READY", "PS_SOUND_BED_NEEDS",
                 "PS_SOUND_LOST"]:
        bad.append(("bed and loss", names))
    return not bad, bad


def same_picture(screen, game):
    """Tell whether the screen shows what a fresh one would draw."""
    fresh = core.Screen()
    fresh.render(game)
    return (screen.words() == fresh.words()
            and screen.words(True) == fresh.words(True))


def check_clean_screen(level):
    """In every room, the picture must equal one drawn from scratch.

    The renderer only redraws what changed. If it forgets something, a
    stray pixel stays on the screen, or a part of the room goes missing.
    """
    import random

    bad = []
    for room in rooms(level):
        rng = random.Random(room)
        game = Game(level=level)
        game.place(200, 100, room)
        screen = core.Screen()
        keys = 0
        for frame in range(150):
            if frame % 6 == 0:
                keys = rng.choice((0, core.LEFT, core.RIGHT, core.FIRE,
                                   core.DOWN, core.LEFT | core.FIRE))
            if frame < 100:     # then let the seed be lost
                hold(game, 1, keys, grace=43, settle=0)
            else:
                game.frame(keys)
            screen.render(game)
            if frame % 10 == 9 and not same_picture(screen, game):
                bad.append((room, frame))
                break
    return not bad, bad


class WatchedGame(Game):
    """A game that draws every frame and compares the picture at times."""

    def __init__(self, *arguments):
        self.screen = core.Screen()
        self.wrong = []
        super().__init__(*arguments)

    def frame(self, keys=0, digit=None, count=1):
        for _ in range(count):
            super().frame(keys, digit)
            digit = None
            self.screen.render(self)
            if self.frames % 20 == 0 and not same_picture(self.screen, self):
                self.wrong.append((self.frames, self.level, self.room_number,
                                   self.mode))


def check_clean_game():
    """Through whole games of the bot, the picture must stay right.

    This covers what the rooms alone do not: lost seeds, the plant, the
    messages, the title, and the cogs of the last level.
    """
    import random
    import playbot

    wrong = []
    for seed, difficulty, level in ((1, 0, 0), (3, 1, 0), (2, 2, 5),
                                    (4, 2, 4)):
        game = WatchedGame()
        game.frame(count=30)
        for _ in range(abs(difficulty - 1)):
            game.press(core.RIGHT if difficulty > 1 else core.LEFT)
        if level:
            for key in "838":
                game.frame(core.SHIFT, key)
                game.frame(core.SHIFT)
            game.frame(0, str(level))
        else:
            game.press(core.FIRE)
        bot = playbot.Bot(game, random.Random(seed), max(level - 1, 0),
                          level > 0)
        bot.play()
        # the end of the game, and back to the title
        game.frame(count=150)
        game.press(core.FIRE)
        game.frame(count=60)
        wrong += game.wrong[:3]
    return not wrong, wrong


def check_hud():
    """The status line must show the light, puffs, seeds and score."""
    game = Game(level=0)
    screen = core.Screen()
    game.frame()
    screen.render(game)
    before = screen.words()[:core.ROW_WORDS * 28]
    changes = []
    for name, value in (("MOTE_COUNT", 7), ("PUFFS", 2), ("LIVES", 1),
                        ("SCORE", 12345)):
        game.set(name, value)
        hold(game, 1, grace=43)
        dirty = screen.render(game)
        after = screen.words()[:core.ROW_WORDS * 28]
        changes.append((name, after != before,
                        any(top < 28 for _, top, _, _ in dirty)))
        before = after
    passed = all(changed and marked for _, changed, marked in changes)
    return passed and same_picture(screen, game), changes


def check_dirty():
    """Every pixel that changes must be in a rectangle that is reported.

    The Macintosh copies only those to the screen.
    """
    import random

    bad = []
    for level, room in ((0, 8), (0, 1), (2, 4), (3, 10), (4, 0)):
        rng = random.Random(room)
        game = Game(level=level)
        game.place(200, 100, room)
        screen = core.Screen()
        screen.render(game)
        shown = list(screen.words())
        for frame in range(120):
            keys = rng.choice((0, core.LEFT, core.RIGHT, core.FIRE))
            hold(game, 1, keys, grace=43, settle=0)
            for left, top, right, bottom in screen.render(game):
                words = screen.words()
                first, last = left >> 4, (right - 1) >> 4
                for y in range(top, bottom):
                    start = y * core.ROW_WORDS
                    shown[start + first:start + last + 1] = (
                        words[start + first:start + last + 1])
            if shown != list(screen.words()):
                bad.append((level, room, frame))
                break
    return not bad, bad


CHECKS = {
    "pause": check_pause,
    "escape_quits": check_escape_quits,
    "gameover": check_gameover,
    "difficulty": check_difficulty,
    "levels": check_levels,
    "planting": check_planting,
    "extra_seed": check_extra_seed,
    "level_select": check_level_select,
    "monster_speed": check_monster_speed,
    "moth": check_moth,
    "jam": check_jam,
    "boss": check_boss,
    "title_moth": check_title_moth,
    "timing": check_timing,
    "sounds": check_sounds,
}
for _level in range(LEVELS):
    CHECKS[f"walls{_level + 1}"] = (
        lambda level=_level: check_walls(level))
    CHECKS[f"clean_screen{_level + 1}"] = (
        lambda level=_level: check_clean_screen(level))
def check_guides():
    """The rulers must mark the units of rooms.c, and leave no trace."""
    def is_white(words, x, y):
        return not words[y * core.ROW_WORDS + x // 16] >> (15 - x % 16) & 1

    def fresh(game, shown):
        screen = core.Screen()
        screen.show_guides(shown)
        screen.render(game)
        return screen.words()

    game = Game(level=3)
    game.frame(count=5)
    screen = core.Screen()
    screen.render(game)
    plain = screen.words()
    screen.show_guides(True)
    changed = screen.render(game)
    words = screen.words()
    bottom, right = core.HEIGHT - 12, core.WIDTH - 5
    marks = {
        # x 100 is at pixel 128: a tick as tall as the ruler
        "x 100": all(is_white(words, 128, y)
                     for y in range(bottom, core.HEIGHT)),
        # x 10 and 60 have short ones, x 8 has none
        "x 10": (is_white(words, 12, bottom + 2)
                 and not is_white(words, 12, bottom + 3)),
        "x 60": (is_white(words, 76, bottom + 2)
                 and not is_white(words, 76, bottom + 3)),
        "x 8": not is_white(words, 10, bottom + 1),
        # y 100 is 84 units below the top, at pixel 28 + 117
        "y 100": all(is_white(words, x, 145)
                     for x in range(right, core.WIDTH)),
        "y 60": (is_white(words, right + 2, 89)
                 and not is_white(words, right + 3, 89)),
        "all of it shown": changed == [(0, 0, core.WIDTH, core.HEIGHT)],
        "differs": words != plain,
    }
    # sprites pass over the rulers and leave them whole
    for _ in range(60):
        game.frame(core.RIGHT)
        screen.render(game)
    marks["kept"] = screen.words() == fresh(game, True)
    screen.show_guides(False)
    screen.render(game)
    marks["gone"] = screen.words() == fresh(game, False)
    title = Game()
    marks["not on the title"] = fresh(title, True) == fresh(title, False)
    bad = [name for name, held in marks.items() if not held]
    return not bad, bad


ROOM_WIDTH, ROOM_TOP, ROOM_BOTTOM = 400, 16, 240
# the arguments of each command that are an x and a y, with the size of
# the thing there: (x, y, width, height); a number is a size in units,
# a name stands for an argument, None for "not there"
ROOM_PLACES = {
    "C_BLOCK": [(1, 2, "3", "4")],
    "C_FILL": [(1, 2, "3", "4")],
    "C_DRAFT": [(1, 2, "3", "4")],
    "C_PIC": [(1, 2, 8, 8)],
    "C_THORN": [(0, 1, "2", 16)],
    "C_HANG": [(0, 1, "2", 16)],
    "C_STEAM": [(0, 1, 32, 1), (0, 2, 32, 1)],
    "C_MOTE": [(1, 2, 16, 16)],
    "C_BEETLE": [(0, 2, 24, 13), (1, 2, 24, 13)],
    "C_SPIDER": [(0, 1, 24, 16), (0, 2, 24, 16)],
    "C_DRIP": [(0, 1, 8, 1), (0, 2, 8, 1)],
    "C_COG": [(0, 1, 32, 32)],
    "C_BED": [(0, 1, 64, 24)],
    "C_MOTH": [(0, 1, 24, 14)],
}
# a spike is 8 units wide: the width of a row is a multiple of that
ROOM_SPIKES = {"C_THORN": 2, "C_HANG": 2}
# two arguments of which the first must be the smaller
ROOM_ORDER = {"C_STEAM": (1, 2), "C_BEETLE": (0, 1), "C_SPIDER": (1, 2),
              "C_DRIP": (1, 2)}
ROOM_MOVING = {"C_STEAM": 3, "C_MOTE": 1, "C_BEETLE": 1, "C_SPIDER": 1,
               "C_DRIP": 1, "C_COG": 1, "C_MOTH": 1}
ROOM_AREAS = {"C_BLOCK": 1, "C_THORN": 1, "C_HANG": 1, "C_STEAM": 1,
              "C_DRAFT": 1, "C_BED": 2}


def read_rooms(source, header):
    """Return the rooms of rooms.c as lists of (command, arguments)."""
    names = re.search(r"enum \{\s+C_END,(.*?)C_COMMAND_COUNT", header, re.S)
    commands = ["C_END"] + re.findall(r"\b(C_\w+),", names[1])
    counts = [int(count) for count in re.search(
        r"ps_command_arguments\[C_COMMAND_COUNT\] = \{(.*?)\}", source,
        re.S)[1].replace(",", " ").split()]
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    rooms, unread = {}, []
    for name, body in re.findall(
            r"const unsigned short (\w+)\[\] = \{(.*?)\};", source, re.S):
        words = [word.strip() for word in body.split(",") if word.strip()]
        room, position = [], 0
        while position < len(words):
            command = words[position]
            if command not in commands:
                # the commands before it took too many or too few numbers
                before = ", ".join(
                    [room[-1][0]] + [str(value) for value in room[-1][1]]
                ) if room else "its start"
                unread.append(
                    f"{name}: \"{command}\" stands where a command should "
                    f"be, after {before}: a command near there has the "
                    "wrong number of arguments")
                break
            count = counts[commands.index(command)]
            given = words[position + 1:position + 1 + count]
            if len(given) < count or any(
                    word.startswith("C_") for word in given):
                unread.append(
                    f"{name}: {command} needs {count} numbers, but has "
                    "only " + (", ".join(
                        word for word in given
                        if not word.startswith("C_")) or "none"))
                break
            # a name such as TILE_SKY is no place; sums are for C_EDGES
            room.append((command, [
                sum(int(part) for part in word.split("+"))
                if re.fullmatch(r"[\d+]+", word) else word
                for word in given]))
            position += 1 + count
        rooms[name] = room
    levels = [re.findall(r"\w+", names) for names in re.findall(
        r"const unsigned short \*const \w+_rooms\[\] = \{(.*?)\}",
        source, re.S)]
    return rooms, levels, unread


def room_faults(source, header):
    """Return what is wrong with the numbers of the rooms."""
    rooms, levels, faults = read_rooms(source, header)
    for name, room in rooms.items():
        moving = areas = lamps = vents = drafts = 0
        for command, values in room:
            what = f"{name}: {command}, " + ", ".join(map(str, values))
            for x, y, width, height in ROOM_PLACES.get(command, ()):
                width = values[int(width)] if isinstance(width, str) \
                    else width
                height = values[int(height)] if isinstance(height, str) \
                    else height
                if values[x] + width > ROOM_WIDTH:
                    faults.append(f"{what} reaches x {values[x] + width}")
                if (values[y] < ROOM_TOP
                        or values[y] + height > ROOM_BOTTOM):
                    faults.append(
                        f"{what} is at y {values[y]} to "
                        f"{values[y] + height}")
                if values[x] % 2 or width % 2 or width <= 0 or height <= 0:
                    faults.append(f"{what} has an odd x or no size")
            if command in ROOM_SPIKES and values[ROOM_SPIKES[command]] % 8:
                faults.append(f"{what} has a width that is not a multiple "
                              "of 8, the width of a spike")
            if command in ROOM_ORDER:
                first, second = ROOM_ORDER[command]
                if values[first] >= values[second]:
                    faults.append(f"{what} has its two ends the wrong way")
            moving += ROOM_MOVING.get(command, 0)
            areas += ROOM_AREAS.get(command, 0)
            lamps += command == "C_PIC" and values[0] == "PIC_LAMP"
            vents += command == "C_STEAM" and values[2] < 239
            drafts += command == "C_DRAFT"
        # a cog that breaks adds a piece; the walls are up to 8 areas
        moving += any(command == "C_COG" for command, _ in room)
        for count, limit, kind in (
                (moving, 16, "things that move"), (areas + 8, 64, "areas"),
                (lamps, 6, "lamps"), (vents, 6, "vents"),
                (drafts, 4, "drafts")):
            if count > limit:
                faults.append(f"{name} has {count} {kind}, more than {limit}")
    for level in levels:
        if len(level) < 12:
            continue        # the last level has cogs for motes
        numbers = sorted(values[0] for name in level
                         for command, values in rooms[name]
                         if command == "C_MOTE")
        if numbers != list(range(18)):
            faults.append(f"the level of {level[0]} has the motes {numbers}")
    return faults


def check_room_data():
    """Everything in rooms.c must be inside its room and within limits."""
    with open(os.path.join(core.ROOT, "core", "rooms.c")) as file:
        source = file.read()
    with open(os.path.join(core.ROOT, "core", "puffseed.h")) as file:
        header = file.read()
    faults = room_faults(source, header)
    # the check has to find faults: here spikes that are twice too wide,
    # a mote below the floor, a beetle whose ends are swapped, half a
    # spike and an odd x
    wrong = source + """
static const unsigned short wrong_room[] = {
    C_HANG, 224, 24, 352,  C_MOTE, 0, 100, 230,  C_BEETLE, 300, 200, 90,
    C_THORN, 100, 212, 20,  C_COG, 101, 40,
    C_END,
};
"""
    found = [fault for fault in room_faults(wrong, header)
             if fault.startswith("wrong_room")]
    if len(found) != 5:
        faults.append(f"5 faults were planted, but found were {found}")
    return not faults, faults


def check_title_picture():
    """docs/title.png must show the title as it is, with its version."""
    import tempfile

    kept = os.path.join(core.ROOT, "docs", "title.png")
    if not os.path.exists(kept):
        return False, "docs/title.png is missing: make screenshots"
    with tempfile.TemporaryDirectory() as folder:
        fresh = os.path.join(folder, "title.png")
        core.title_screen().save(fresh, scale=2)
        same = core.picture_data(fresh) == core.picture_data(kept)
    return same, "" if same else (
        "the title has changed since README.md's picture of it was "
        "taken: make screenshots")


def check_version():
    """The title, the version resource and the About box must agree.

    A letter may follow the numbers, as in 0.2.2a for what is not
    released yet. The title's font has capital letters only.
    """
    with open(os.path.join(core.ROOT, "core", "render.h")) as file:
        title = re.search(r'PS_VERSION_TEXT "V([\d.]+[A-Z]?)"',
                          file.read())[1].lower()
    with open(os.path.join(core.ROOT, "mac", "puffseed.r")) as file:
        resources = file.read()
    short = re.search(r"verUS,\s+\"([\d.]+[a-z]?)\"", resources)[1]
    long = re.search(r'"([\d.]+[a-z]?), Copyright', resources)[1]
    about = re.search(r'"Puffseed v([\d.]+[a-z]?) for', resources)[1]
    major, minor, patch = (
        int(part) for part in title.rstrip("abcdefghijklmnopqrstuvwxyz")
        .split("."))
    numbers = re.search(
        r"'vers' \(1\) \{\s+0x(\w\w), 0x(\w)(\w),", resources)
    coded = tuple(int(digit, 16) for digit in numbers.groups())
    passed = (title == short == long == about
              and coded == (major, minor, patch))
    return passed, (title, short, long, about, coded)


def check_menus():
    """Every menu item but the dividing lines must be enabled.

    In a MENU resource, the lowest bit of the flags is the first item.
    """
    with open(os.path.join(core.ROOT, "mac", "puffseed.r")) as file:
        resources = file.read()
    bad = []
    for flags, items in re.findall(
            r"resource 'MENU' \(\d+\) \{\s+\d+, textMenuProc, "
            r"0x(\w+), enabled,[^{]*\{(.*?)\n    \}", resources, re.S):
        names = re.findall(r'^\s+"([^"]*)", noIcon', items, re.M)
        for number, name in enumerate(names):
            enabled = bool(int(flags, 16) >> number & 1)
            if enabled == (name == "-"):
                bad.append((name, enabled))
    return not bad, bad


def check_screen_saver():
    """The screen saver's answers must be read as the real one gave them.

    After Dark on the real Classic II answered 0x01 while awake, 0x13
    while asleep and 0x11 after it woke up: the game must run again
    then.
    """
    wanted = {0x00: False, 0x01: False, 0x13: True, 0x11: False,
              0x03: True, 0x05: True, 0x09: True}
    got = {
        attributes: core.saver_has_the_screen(attributes)
        for attributes in wanted
    }
    bad = {hex(key): got[key] for key in wanted if got[key] != wanted[key]}
    return not bad, bad


def check_title_choices():
    """Changing the skill on the title must redraw its lines, not all."""
    game = Game()
    screen = core.Screen()
    game.frame()
    screen.render(game)
    bad = []
    for keys, digit in ((core.RIGHT, None), (core.LEFT, None),
                        (core.SHIFT, "8"), (core.SHIFT, "3"),
                        (core.SHIFT, "8")):
        game.frame(keys, digit)
        area = sum((right - left) * (bottom - top)
                   for left, top, right, bottom in screen.render(game))
        game.frame(keys & core.SHIFT)
        screen.render(game)
        if area > 30000 or not same_picture(screen, game):
            bad.append((keys, digit, area, same_picture(screen, game)))
    return not bad and game.select_prompt == 1, bad


CHECKS["title_choices"] = check_title_choices
CHECKS["menus"] = check_menus
CHECKS["guides"] = check_guides
CHECKS["room_data"] = check_room_data
CHECKS["cog_breaks"] = check_cog_breaks
CHECKS["draft"] = check_draft
CHECKS["twinkle"] = check_twinkle
CHECKS["title_steam"] = check_title_steam
CHECKS["pause_escape"] = check_pause_escape
CHECKS["pause_hint"] = check_pause_hint
CHECKS["lanterns"] = check_lanterns
CHECKS["screen_saver"] = check_screen_saver
CHECKS["version"] = check_version
CHECKS["title_picture"] = check_title_picture
CHECKS["clean_game"] = check_clean_game
CHECKS["hud"] = check_hud
CHECKS["dirty"] = check_dirty
for _level in range(LEVELS - 1):
    CHECKS[f"entrances{_level + 1}"] = (
        lambda level=_level: check_entrances(level))


def main():
    names = sys.argv[1:] or list(CHECKS)
    failed = 0
    for name in names:
        passed, detail = CHECKS[name]()
        print(f"{'PASS' if passed else 'FAIL'} {name}"
              + ("" if passed else f": {detail}"))
        failed += not passed
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
