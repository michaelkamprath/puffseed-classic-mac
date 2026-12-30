#!/usr/bin/env python3
"""Writes pictures of the game to look at: tests/shots.py folder

With --readme, writes the three pictures of README.md to docs instead,
at twice their size: the title, a room and the last level; and the
picture that GitHub shows where the repository is shared, 1280 x 640.

The pictures are what the renderer draws, not what a Macintosh shows:
for that, see tools/emu_test.py.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import core  # noqa: E402
import checks  # noqa: E402


def shoot(folder, name, game, frames=20, keys=0, scale=1, shown=False):
    """Run the game for some frames with the seed safe, then save it.

    A safe seed blinks; with shown, the last frame is played without
    that, so that the seed is in the picture.
    """
    screen = core.Screen()
    for frame in range(frames):
        if game.mode == core.MODE_PLAY:
            safe = frames >= 3 and not (shown and frame == frames - 1)
            game.set("GRACE", 20 if safe else 0)
            game.set("SETTLE", 0)
        game.frame(keys)
        screen.render(game)
    path = os.path.join(folder, name + ".png")
    screen.save(path, scale=scale)
    return path


def readme_pictures():
    """Write docs/title.png, docs/gameplay.png and docs/boss.png."""
    folder = os.path.join(core.ROOT, "docs")
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "title.png")
    core.title_screen().save(path, scale=2)
    print(path)
    # the seed drifts towards the two cogs in the greenhouse's cellar
    game = core.Game(level=0)
    game.place(84, 86, 10)
    game.set("GRACE", 20)
    print(shoot(folder, "gameplay", game, 9, core.RIGHT, scale=2,
                shown=True))
    # the last level on hard: one of five cogs is broken and lies in
    # pieces, and the next moth is on its way
    game = core.Game(2, 4)
    game.frame(count=5)
    checks.fight(game, checks.BOSS_BLOWS_HARD[:1], wait=40)
    print(shoot(folder, "boss", game, 2, scale=2))


SOCIAL_WIDTH, SOCIAL_HEIGHT = 1280, 640
SOCIAL_BAND = 190       # the height of the band with the name
SOCIAL_LINE = "FOR THE CLASSIC MACINTOSH"


def social_preview():
    """Write docs/social-preview.png, for the repository's settings.

    The game's name in a band across the top, and below it the last
    level on hard, each pixel three times as large: its head with the
    two lanterns, the cogs, one of them broken, the next moth on its
    way and the seed.
    """
    sys.path.insert(0, os.path.join(core.ROOT, "tools"))
    import gen_art

    rows = [[0] * SOCIAL_WIDTH for _ in range(SOCIAL_HEIGHT)]

    def dots(points, left, top, scale):
        for x, y in points:
            for row in rows[top + y * scale:top + (y + 1) * scale]:
                row[left + x * scale:left + (x + 1) * scale] = (
                    [255] * scale)

    game = core.Game(2, 4)
    game.frame(count=5)
    checks.fight(game, checks.BOSS_BLOWS_HARD[:1], wait=40)
    screen = core.Screen()
    for frame in range(30):
        game.place(318, 86)
        checks.hold(game, 1, core.RIGHT if frame > 24 else 0,
                    settle=0, grace=0, dead=0)
        screen.render(game)
    words = screen.words()
    # the part of the screen from (42, 30), 427 wide, under the band
    for y in range(SOCIAL_BAND + 6, SOCIAL_HEIGHT):
        source = 30 + (y - SOCIAL_BAND - 6) // 3
        for x in range(SOCIAL_WIDTH):
            column = 42 + x // 3
            black = words[source * core.ROW_WORDS + (column >> 4)] >> (
                15 - (column & 15)) & 1
            rows[y][x] = 0 if black else 255
    for row in rows[SOCIAL_BAND:SOCIAL_BAND + 6]:
        row[:] = [255] * SOCIAL_WIDTH
    logo = next(entry for entry in gen_art.sheet if entry[0] == "logo")
    dots(logo[3], (SOCIAL_WIDTH - logo[1] * 2) // 2, 14, 2)
    left = (SOCIAL_WIDTH - len(SOCIAL_LINE) * 24) // 2
    for index, character in enumerate(SOCIAL_LINE):
        dots(gen_art.doubled(gen_art.glyph(character)),
             left + index * 24, 140, 2)
    path = os.path.join(core.ROOT, "docs", "social-preview.png")
    gen_art.write_png(path, SOCIAL_WIDTH, SOCIAL_HEIGHT, rows)
    print(path)


def main():
    if sys.argv[1:] == ["--readme"]:
        readme_pictures()
        social_preview()
        return
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        core.ROOT, "build", "shots")
    os.makedirs(folder, exist_ok=True)
    game = core.Game()
    print(shoot(folder, "title", game, 40))
    for level in range(5):
        for room in checks.rooms(level):
            game = core.Game(level=level)
            game.place(200, 100, room)
            game.set("GRACE", 20)
            print(shoot(folder, f"level{level + 1}-room{room:02}", game,
                        25, core.RIGHT))
    # a jammed cog, the plant, and the messages
    game = core.Game(level=4)
    game.frame(count=5)
    checks.fight(game, checks.BOSS_BLOWS[:1], wait=12)
    print(shoot(folder, "jam", game, 2))
    game = core.Game(level=0)
    checks.win(game)
    print(shoot(folder, "sparks", game, 70))
    print(shoot(folder, "sinking", game, 65))
    print(shoot(folder, "bud", game, 24))
    print(shoot(folder, "rooted", game, 60))
    game = core.Game(level=0)
    game.frame(count=10)
    game.press(core.PAUSE)
    print(shoot(folder, "paused", game, 3))
    game = core.Game(level=4)
    game.set("LIVES", 1)
    game.set("DEAD", 1)
    print(shoot(folder, "over", game, 60))


if __name__ == "__main__":
    main()
