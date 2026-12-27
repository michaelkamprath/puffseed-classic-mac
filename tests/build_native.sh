#!/bin/sh
# Builds the game core as a shared library for the tests.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/native
cc -O2 -Wall -Wextra -dynamiclib -o build/native/libpuffseed.dylib \
    core/game.c core/rooms.c core/render.c core/art.c tests/api.c
