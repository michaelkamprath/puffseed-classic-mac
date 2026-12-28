cmake_minimum_required(VERSION 3.10)
project(Puffseed C)

# Plain 68000 code without a floating point unit, so that the game also
# runs on a Macintosh Plus, SE or Classic.
# The Mac keeps system variables at fixed low addresses; min-pagesize
# tells GCC that reading them is not a mistake.
set(CMAKE_C_FLAGS
    "${CMAKE_C_FLAGS} -m68000 -msoft-float -Wall -Wno-pointer-sign --param=min-pagesize=0")
set(CMAKE_C_FLAGS_RELEASE "-O2")

add_application(Puffseed
    CREATOR "PfSd"
    mac/main.c
    core/game.c
    core/rooms.c
    core/render.c
    core/art.c
    mac/puffseed.r
)

# Rez does not tell CMake which files a resource file includes, so a
# new icon or sound would not reach the application.
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/puffseed.r.rsrc.bin
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/mac/icon.r
            ${CMAKE_CURRENT_SOURCE_DIR}/mac/sounds.r
    APPEND
)

set_target_properties(Puffseed PROPERTIES
    COMPILE_OPTIONS -ffunction-sections
    LINK_FLAGS "-Wl,-gc-sections -Wl,--mac-single"
)
