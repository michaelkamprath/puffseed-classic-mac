#!/usr/bin/env python3
"""Writes pictures of the game to look at: tests/shots.py folder

The pictures are what the renderer draws, not what a Macintosh shows:
for that, see tools/emu_test.py.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import core  # noqa: E402
import checks  # noqa: E402


def shoot(folder, name, game, frames=20, keys=0):
    """Run the game for some frames with the seed safe, then save it."""
    screen = core.Screen()
    for _ in range(frames):
        if game.mode == core.MODE_PLAY:
            game.set("GRACE", 0 if frames < 3 else 20)
            game.set("SETTLE", 0)
        game.frame(keys)
        screen.render(game)
    path = os.path.join(folder, name + ".png")
    screen.save(path)
    return path


def main():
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
    print(shoot(folder, "bud", game, 12))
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
