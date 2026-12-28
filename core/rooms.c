/*
 * Puffseed rooms and levels. This file is data: adding a level needs
 * no new code, only its rooms and an entry in ps_levels.
 *
 * Every level but a boss level has three floors of four rooms. Rooms 0
 * to 3 are the top floor, 4 to 7 the middle, 8 to 11 the bottom.
 *
 * Level 1, the greenhouse:
 *    0  1  2  3    roof (the bed is in 3)
 *    4  5  6  7    glasshouse
 *    8  9 10 11    boiler cellar (start in 8)
 * Shafts: 4-0, 9-5, 6-2, 11-7
 *
 * Level 2, the waterworks: down from room 0 to the bed in 11.
 * Shafts: 3-7, 4-8, 1-5, 6-10. All rooms of a floor are connected.
 *
 * Level 3, the clock tower: a maze from room 9 to the bed in 3.
 *    0 -- 1 -- 2    3
 *         |    |    |
 *    4 -- 5    6 -- 7
 *    |              |
 *    8 -- 9   10 --11
 *
 * Level 4, the observatory: a longer maze from room 11 to the bed in 0.
 *    0 -- 1 -- 2 -- 3
 *                   |
 *    4 -- 5    6 -- 7
 *    |    |    |
 *    8    9 --10 --11
 *
 * Level 5, the great clockwork: a single room. Blow a moth into each of
 * the three cogs, or five on hard; "anger" lists what each jammed cog
 * adds to the room. When the last one is broken, the room is drawn
 * anew, without them.
 *
 * Units
 * -----
 * Every place and every size in this file is in the same units:
 *
 *   x         0 to 399, from the left edge of the room
 *   y         16 to 239, downwards. The ceiling is y 16 to 23, the room
 *             itself 24 to 227, the floor 228 to 239.
 *   width     units across
 *   height    units down
 *
 * A place is always a thing's left edge and its top edge. A thing at
 * x with a width fills x to "x + width - 1"; one at y with a height
 * fills y to "y + height - 1".
 *
 * A unit is a pixel of the original game. This screen shows it 1.28
 * pixels wide and 1.4 high. In the game, Command-R shows a ruler for x
 * along the bottom and one for y on the right, with a tick at every
 * 10 units and a number at every 50, and which room is on the screen:
 * "L4 R11" is obs11.
 *
 * Every number is written out in units: nothing is counted in eights
 * or in pairs. There are two restrictions on the numbers:
 * - An x and a width are even. The game tests what the seed touches in
 *   steps of 2 units across. Any y and any height will do.
 * - The width of a row of spikes is divisible by 8, because a spike is
 *   8 units wide: 8, 16, 24 and so on. Spikes from x 224 to the right
 *   edge are x 224, width 176; a width of 180 would leave half a
 *   spike over, and is a fault.
 * The walls and openings of every room are at multiples of 8, so
 * things line up with them most easily when theirs are too. That is
 * only a custom.
 *
 * The side walls are x 0 to 7 and 392 to 399, their doors are open
 * from y 64 to 179, and a shaft is x 152 to 247.
 *
 * Rules for rooms
 * - Leave gaps the seed can pass: a puff lifts it about 34 units.
 * - Keep beetles out of the shafts. Steam in a shaft lets the seed go
 *   back up.
 * - Keep blocks out of x 0 to 31 and 368 to 399 at the height of an
 *   open side door, and out of the mouth of a shaft. The seed would
 *   appear inside the block. The "entrances" checks look for this.
 * - Keep everything inside the room: x + width at most 400, y + height
 *   at most 240. The check "room_data" looks for this, for a mote
 *   number that is used twice, and for a room that is too full.
 * - After changing a room, update its route in tests/playbot.py, which
 *   uses the same x and y.
 *
 * What a room is made of
 * ----------------------
 * A room is a list of commands, each followed by its arguments, and
 * ends with C_END. The commands are drawn in the order they are
 * written, so what comes later lies on top.
 *
 * The room itself
 *
 *   C_BACK, tile
 *       The backdrop. It covers everything, so it comes first.
 *       tile      TILE_PANE, TILE_BRICK, TILE_SKY (with stars, one of
 *                 which twinkles), TILE_PIPE, TILE_CLOCK, TILE_CHART
 *
 *   C_EDGES, sides
 *       The walls, the ceiling and the floor.
 *       sides     the sum of the sides that are open: 1 left, 2 right
 *                 (doors), 4 up, 8 down (shafts). 1+4 is open to the
 *                 left and upwards, 0 is closed all round.
 *       The openings have to fit the map of the level above: a door on
 *       the right needs a door on the left of the next room. The
 *       "walls" checks compare neighbours.
 *
 *   C_BLOCK, pattern, x, y, width, height
 *       Something solid, with an outline: a wall, a shelf, a pipe.
 *       pattern   0 planks, 1 bricks, 2 soil, 7 iron
 *       x         its left edge
 *       y         its top edge
 *       width     how wide it is
 *       height    how high it is
 *       So C_BLOCK, 7, 160, 150, 24, 78 is 24 units wide, x 160 to
 *       183, from y 150 down to 227: a wall that stands on the floor,
 *       since 150 + 78 = 228.
 *
 *   C_FILL, pattern, x, y, width, height
 *       The same area as C_BLOCK, but only a picture: the seed passes
 *       through it.
 *       pattern   as for C_BLOCK, or 3 black, 4 white, 6 a chain or
 *                 thread down the middle of each 8 units
 *
 *   C_PIC, picture, x, y
 *       Scenery. It is never in the way.
 *       The pictures that hang, with their rounded width and their
 *       height: PIC_LAMP (24 by 32; y 24 hangs it from the ceiling;
 *       its flame flickers; by custom a moth rests beside one),
 *       PIC_VINE (24 by 32), PIC_WEB (32 by 32, for a top corner),
 *       PIC_MOON (48 by 40).
 *       The pictures that stand: PIC_FERN (32 by 32), PIC_CAN (32 by
 *       24), PIC_SCOPE (48 by 32). Like everything, they are placed by
 *       their top edge: y is the top of what they stand on, less their
 *       height. That is 228 - 32 = 196 for a fern on the floor, 204
 *       for a can, and 150 - 32 = 118 for a fern on a shelf at y 150.
 *
 * What helps
 *
 *   C_STEAM, x, top y, base y
 *       Steam that lifts the seed and refills its puffs. It is always
 *       32 units wide.
 *       top y     where it ends, at the top
 *       base y    where it starts, at the bottom
 *       With base y 227 it comes out of a vent that stands on the
 *       floor. In a shaft x is 184; there base y 239 means it comes up
 *       from the room below (no vent is drawn) and top y 24 that it
 *       goes on into the room above.
 *
 *   C_MOTE, number, x, y
 *       A sun mote, 16 units wide and high.
 *       number    0 to 17. Each level uses every number once: the bed
 *                 opens with the motes its level needs, and all 18
 *                 give a seed back.
 *       So C_MOTE, 0, 344, 48 fills x 344 to 359 and y 48 to 63.
 *
 *   C_BED, x, y
 *       The seed bed that ends the level, 64 units wide and 24 high:
 *       y is 204 on the floor. One to a level.
 *
 * What costs a seed
 *
 *   C_THORN, x, y, width
 *       A row of iron spikes that stand on something, points up.
 *       x         the left edge of the row
 *       y         the top edge of the row. The spikes are 16 units
 *                 high, so this is the top of what they stand on,
 *                 less 16: 212 on the floor, 134 on a wall at y 150.
 *       width     how wide the row is, in units; divisible by 8. Each
 *                 spike is 8 wide, so 64 gives 8 spikes.
 *       So C_THORN, 288, 212, 64 is a row on the floor from x 288 to
 *       351, and C_THORN, 160, 134, 24 is 3 spikes on a wall at x 160.
 *
 *   C_HANG, x, y, width
 *       A row of iron spikes that hang from something, points down.
 *       x         the left edge of the row
 *       y         the top edge of the row, which is where the thing
 *                 above it ends: 24 under the ceiling. Under a block
 *                 it is the block's y plus its height, so 114 under
 *                 C_BLOCK, 7, 128, 24, 24, 90.
 *       width     how wide the row is, in units; divisible by 8. Each
 *                 spike is 8 wide, so 176 gives 22 spikes.
 *       So C_HANG, 224, 24, 176 hangs from the ceiling from x 224 to
 *       399, the right edge: 224 + 176 = 400.
 *
 *       For both, the seed is lost a little inside the picture:
 *       not in the outermost 4 units on each side, nor in the 3 rows
 *       at the top and at the bottom.
 *
 *   C_COG, x, y
 *       A turning cog, 32 units wide and high. A moth blown into it
 *       breaks it.
 *
 *   C_BEETLE, left x, right x, y
 *       A beetle that flies to and fro at one height. It is 24 units
 *       wide and 13 high, and starts on the left.
 *       left x    the furthest left that its left edge goes
 *       right x   the furthest right that its left edge goes, so its
 *                 body reaches 24 units further than this
 *       So C_BEETLE, 240, 352, 60 fills x 240 to 375 in all.
 *
 *   C_SPIDER, x, top y, bottom y
 *       A spider that climbs up and down a thread. It is 24 units wide
 *       and 16 high, and starts at the top. The thread hangs from the
 *       ceiling, down its middle: 12 units right of x.
 *       x         its left edge
 *       top y     the highest that its top edge goes
 *       bottom y  the lowest that its top edge goes, so its legs come
 *                 16 units lower than this
 *
 *   C_DRIP, x, top y, bottom y
 *       Water that swells, falls and starts again. A drop is 8 units
 *       wide.
 *       top y     where it falls from: 24 for the ceiling
 *       bottom y  where it ends: 220 for the floor
 *
 *   C_MOTH, x, y
 *       A moth, at the place where it rests. It is 24 units wide and
 *       14 high. It flies after the light the seed carries; a puff
 *       blows it away.
 *
 * What pushes
 *
 *   C_DRAFT, way, x, y, width, height
 *       Moving air that pushes the seed sideways, shown as blowing
 *       dust.
 *       way       8 blows to the left, 16 to the right
 *       So C_DRAFT, 8, 256, 64, 104, 116 blows to the left in x 256 to
 *       359 and y 64 to 179, as tall as a door.
 *
 * And
 *
 *   C_ONLY, difficulty
 *       All that follows it, up to C_END, is only there on that
 *       difficulty. So it comes last, and a room can have one.
 *       difficulty   0 easy, 1 normal, 2 hard
 *
 * Limits of one room: 16 things that move (each steam is 3 of them,
 * every mote, beetle, spider, drip, cog and moth is 1, and a cog that
 * breaks needs 1 more), 64 areas that the seed can touch (a block, a
 * steam, a draft or a row of spikes is 1 each, a bed 2, the walls up
 * to 8), 6 lamps with a flame, 6 vents and 4 drafts. What is over a
 * limit is left out without a word; the check "room_data" counts.
 */

#include "puffseed.h"

const unsigned char ps_command_arguments[C_COMMAND_COUNT] = {
    0, 1, 1, 5, 5, 3, 3, 3, 3, 5, 3, 3, 3, 3, 2, 2, 2, 1
};

/* Walls, floor and ceiling, with openings where the room connects. */
static const unsigned short edge_left_closed[] = {
    C_BLOCK, 1, 0, 24, 8, 204,  C_END
};
static const unsigned short edge_left_open[] = {
    C_BLOCK, 1, 0, 24, 8, 40,  C_BLOCK, 1, 0, 180, 8, 48,  C_END
};
static const unsigned short edge_right_closed[] = {
    C_BLOCK, 1, 392, 24, 8, 204,  C_END
};
static const unsigned short edge_right_open[] = {
    C_BLOCK, 1, 392, 24, 8, 40,  C_BLOCK, 1, 392, 180, 8, 48,  C_END
};
static const unsigned short edge_top_closed[] = {
    C_BLOCK, 7, 0, 16, 400, 8,  C_END
};
static const unsigned short edge_top_open[] = {
    C_BLOCK, 7, 0, 16, 152, 8,  C_BLOCK, 7, 248, 16, 152, 8,  C_END
};
static const unsigned short edge_bottom_closed[] = {
    C_BLOCK, 2, 0, 228, 400, 12,  C_FILL, 4, 0, 228, 400, 1,  C_END
};
static const unsigned short edge_bottom_open[] = {
    C_BLOCK, 2, 0, 228, 152, 12,  C_FILL, 4, 0, 228, 152, 1,
    C_BLOCK, 2, 248, 228, 152, 12,  C_FILL, 4, 248, 228, 152, 1,  C_END
};

const unsigned short *ps_edge_commands(int side, int is_open)
{
    static const unsigned short *const edges[4][2] = {
        { edge_left_closed, edge_left_open },
        { edge_right_closed, edge_right_open },
        { edge_top_closed, edge_top_open },
        { edge_bottom_closed, edge_bottom_open }
    };

    return edges[side][is_open ? 1 : 0];
}

const unsigned short ps_room_title[] = {
    C_BACK, TILE_SKY,  C_PIC, PIC_LOGO, 80, 34,
    C_SPIDER, 368, 100, 208,  C_FILL, 6, 376, 208, 8, 20,  /* thread to the ground */
    C_FILL, 3, 376, 24, 8, 68,  /* and starts at the shelf */
    C_PIC, PIC_MOON, 352, 20,  C_FILL, 0, 352, 92, 48, 8,
    C_FILL, 2, 0, 228, 400, 12,  C_FILL, 4, 0, 228, 400, 1,
    C_PIC, PIC_FERN, 8, 196,  C_PIC, PIC_CAN, 320, 204,
    C_STEAM, 272, 170, 227,
    C_BEETLE, 40, 340, 212,  C_MOTE, 31, 24, 70,  C_MOTE, 30, 340, 70,
    C_MOTH, 128, 40,
    C_END,
};

/* ==== level 1, the greenhouse: the cellar ==== */
static const unsigned short room8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2,  /* the potting cellar */
    C_PIC, PIC_WEB, 8, 24,  C_PIC, PIC_CAN, 32, 204,  C_PIC, PIC_LAMP, 192, 24,
    C_STEAM, 112, 70, 227,
    C_BLOCK, 0, 224, 150, 64, 8,  C_PIC, PIC_FERN, 240, 118,
    C_THORN, 240, 212, 64,
    C_STEAM, 328, 80, 227,
    C_MOTE, 0, 328, 40,
    C_END,
};

static const unsigned short room9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* first shaft */
    C_STEAM, 184, 24, 227,
    C_BLOCK, 1, 80, 24, 16, 60,  C_HANG, 80, 84, 16,
    C_BLOCK, 0, 264, 168, 72, 8,  C_PIC, PIC_CAN, 280, 144,
    C_THORN, 48, 212, 48,  C_THORN, 288, 212, 64,
    C_DRIP, 304, 24, 158,
    C_MOTE, 1, 56, 140,  C_MOTE, 2, 368, 44,
    C_END,
};

static const unsigned short room10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2,  /* the drive wheels */
    C_STEAM, 48, 60, 227,
    C_COG, 128, 40,  C_FILL, 6, 136, 24, 8, 16,  C_COG, 224, 120,
    C_BLOCK, 7, 224, 196, 32, 32,
    C_STEAM, 304, 70, 227,
    C_THORN, 96, 212, 80,  C_THORN, 264, 212, 32,
    C_MOTE, 3, 224, 48,  C_MOTE, 4, 192, 180,
    C_END,
};

static const unsigned short room11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+4,  /* boiler lift */
    C_PIC, PIC_WEB, 8, 24,  C_PIC, PIC_LAMP, 336, 24,
    C_SPIDER, 88, 30, 150,
    C_STEAM, 184, 24, 227,
    C_BLOCK, 0, 288, 132, 104, 8,  C_PIC, PIC_FERN, 336, 100,
    C_THORN, 40, 212, 96,
    C_BEETLE, 272, 360, 176,
    C_MOTE, 5, 348, 206,
    C_END,
};

/* ---- the glasshouse ---- */
static const unsigned short room7[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+8,  /* hanging baskets */
    C_STEAM, 184, 70, 239,
    C_PIC, PIC_VINE, 32, 24,  C_PIC, PIC_VINE, 360, 24,
    C_BLOCK, 0, 280, 120, 112, 8,  C_PIC, PIC_FERN, 344, 88,
    C_HANG, 112, 24, 48,
    C_BEETLE, 80, 168, 130,
    C_STEAM, 64, 60, 227,
    C_MOTE, 6, 320, 90,  C_MOTE, 7, 360, 204,
    C_END,
};

static const unsigned short room6[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+2+4,  /* second shaft */
    C_STEAM, 184, 24, 227,
    C_SPIDER, 296, 30, 130,
    C_BLOCK, 0, 64, 140, 64, 8,  C_PIC, PIC_CAN, 80, 116,
    C_THORN, 32, 212, 64,  C_THORN, 264, 212, 80,
    C_PIC, PIC_VINE, 48, 24,
    C_MOTE, 8, 72, 180,
    C_END,
};

static const unsigned short room5[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+2+8,  /* broken panes */
    C_STEAM, 184, 90, 239,
    C_DRAFT, 8, 264, 64, 112, 40,
    C_BLOCK, 1, 96, 24, 16, 70,  C_HANG, 96, 94, 16,
    C_DRIP, 320, 24, 220,
    C_STEAM, 40, 70, 227,
    C_THORN, 256, 212, 32,  C_PIC, PIC_FERN, 336, 196,
    C_MOTE, 9, 40, 36,  C_MOTE, 10, 340, 44,
    C_END,
};

static const unsigned short room4[] = {
    C_BACK, TILE_PANE,  C_EDGES, 2+4,  /* fern stair */
    C_STEAM, 184, 24, 227,
    C_BLOCK, 0, 8, 120, 96, 8,  C_PIC, PIC_FERN, 24, 88,
    C_BLOCK, 0, 296, 186, 96, 8,  C_PIC, PIC_CAN, 336, 162,
    C_BEETLE, 40, 160, 160,
    C_THORN, 272, 212, 32,  C_PIC, PIC_VINE, 320, 24,
    C_MOTE, 11, 40, 196,  C_MOTE, 12, 144, 60,
    C_END,
};

/* ---- the roof ---- */
static const unsigned short room0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2+8,  /* the ridge */
    C_STEAM, 184, 60, 239,
    C_PIC, PIC_MOON, 40, 40,
    C_DRAFT, 16, 256, 90, 128, 50,
    C_BLOCK, 7, 64, 150, 48, 8,
    C_THORN, 272, 212, 80,
    C_MOTE, 13, 80, 124,
    C_END,
};

static const unsigned short room1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* night flyers */
    C_STEAM, 80, 80, 227,  C_STEAM, 272, 60, 227,
    C_BEETLE, 120, 260, 72,  C_BEETLE, 120, 260, 164,
    C_THORN, 128, 212, 128,
    C_BLOCK, 7, 336, 48, 56, 8,
    C_MOTE, 14, 192, 112,
    C_END,
};

static const unsigned short room2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* top of the shaft */
    C_STEAM, 184, 80, 239,
    C_SPIDER, 88, 30, 160,
    C_COG, 288, 110,  C_BLOCK, 7, 288, 150, 32, 78,
    C_MOTE, 15, 304, 52,  C_MOTE, 16, 40, 196,
    C_STEAM, 56, 90, 227,
    C_END,
};

static const unsigned short room3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1,  /* the rooftop bed */
    C_PIC, PIC_MOON, 336, 30,
    C_STEAM, 64, 70, 227,
    C_BLOCK, 1, 144, 130, 16, 98,  C_THORN, 144, 114, 16,
    C_BEETLE, 200, 340, 70,
    C_DRIP, 224, 24, 220,
    C_BED, 320, 204,
    C_MOTE, 17, 208, 204,
    C_END,
};

/* ==== level 2, the waterworks ==== */
static const unsigned short water0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* the roof tanks */
    C_STEAM, 160, 70, 227,  C_PIC, PIC_MOON, 40, 120,  C_BLOCK, 7, 264, 150, 64, 78,
    C_DRIP, 224, 24, 220,  C_MOTE, 0, 296, 120,  C_MOTE, 1, 80, 196,  C_END,
};

static const unsigned short water1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* the overflow */
    C_STEAM, 184, 80, 239,  C_DRIP, 112, 24, 220,  C_DRIP, 304, 24, 220,
    C_BLOCK, 0, 32, 150, 48, 8,  C_PIC, PIC_CAN, 40, 126,  C_THORN, 272, 212, 48,
    C_HANG, 256, 24, 48,  C_MOTE, 2, 96, 110,  C_MOTE, 3, 352, 190,  C_END,
};

static const unsigned short water2[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2,  /* standpipes */
    C_STEAM, 64, 60, 227,  C_STEAM, 192, 60, 227,  C_BLOCK, 7, 128, 24, 24, 90,
    C_BLOCK, 7, 240, 130, 24, 98,  C_SPIDER, 304, 30, 130,  C_THORN, 288, 212, 64,
    /* thorns under the hanging pipe and on the standing one */
    C_HANG, 128, 114, 24,  C_THORN, 240, 114, 24,
    C_MOTE, 4, 208, 190,  C_MOTE, 5, 360, 50,  C_END,
};

static const unsigned short water3[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+8,  /* the gauge room */
    C_STEAM, 184, 90, 239,  C_COG, 64, 150,  C_BEETLE, 240, 352, 44,
    C_BLOCK, 0, 288, 140, 104, 8,  C_PIC, PIC_LAMP, 112, 24,  C_THORN, 264, 212, 16,
    C_THORN, 288, 124, 16,    /* on the left end of the shelf */
    C_MOTE, 6, 352, 116,  C_MOTE, 7, 352, 200,  C_END,
};

static const unsigned short water7[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+4,  /* the drop pipe */
    C_STEAM, 184, 24, 227,  C_DRIP, 96, 24, 220,  C_DRIP, 272, 24, 220,
    C_BLOCK, 1, 320, 24, 16, 80,  C_HANG, 320, 104, 16,  C_STEAM, 352, 50, 227,
    C_THORN, 240, 212, 64,  C_MOTE, 8, 356, 50,  C_MOTE, 9, 136, 200,  C_END,
};

static const unsigned short water6[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2+8,  /* the blower */
    /* the draft is as tall as the opening on the left: no way round it */
    C_STEAM, 184, 80, 239,  C_DRAFT, 16, 32, 64, 112, 116,  C_COG, 272, 50,
    C_THORN, 272, 212, 80,  C_PIC, PIC_VINE, 360, 24,  C_MOTE, 10, 300, 176,
    C_END,
};

static const unsigned short water5[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2+4,  /* two spiders */
    C_STEAM, 184, 24, 227,  C_SPIDER, 88, 30, 150,  C_SPIDER, 280, 60, 140,
    C_STEAM, 40, 70, 227,  C_STEAM, 352, 60, 227,  C_THORN, 256, 212, 32,  C_PIC, PIC_WEB, 8, 24,
    C_MOTE, 11, 80, 196,  C_MOTE, 12, 328, 50,  C_END,
};

static const unsigned short water4[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 2+8,  /* the settling tank */
    C_STEAM, 184, 90, 239,  C_BEETLE, 232, 360, 110,
    C_BLOCK, 0, 8, 130, 80, 8,  C_PIC, PIC_FERN, 16, 98,  C_THORN, 112, 212, 32,
    C_MOTE, 13, 80, 60,  C_MOTE, 14, 40, 196,  C_END,
};

static const unsigned short water8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the pump */
    C_STEAM, 184, 24, 227,  C_COG, 272, 40,  C_BLOCK, 7, 48, 150, 48, 78,
    C_STEAM, 352, 90, 227,  C_THORN, 232, 212, 48,  C_MOTE, 15, 76, 120,
    /* the left mote is between thorns on the wall and a cog above it */
    C_THORN, 48, 134, 48,  C_COG, 56, 52,
    C_MOTE, 16, 300, 150,  C_END,
};

static const unsigned short water9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2,  /* the filters */
    C_STEAM, 48, 60, 227,  C_BLOCK, 7, 96, 24, 24, 100,  C_STEAM, 136, 50, 227,
    C_BLOCK, 7, 192, 120, 24, 108,  C_STEAM, 240, 60, 227,
    C_BLOCK, 7, 288, 24, 24, 100,  C_THORN, 320, 212, 48,  C_MOTE, 17, 224, 196,
    /* thorns under the walls that hang and on the one that stands */
    C_HANG, 96, 124, 24,  C_THORN, 192, 104, 24,  C_HANG, 288, 124, 24,
    C_END,
};

static const unsigned short water10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* the intake */
    /* the draft is as tall as the opening on the right: no way under it */
    C_STEAM, 184, 24, 227,  C_SPIDER, 104, 30, 150,  C_DRAFT, 8, 256, 64, 104, 116,
    C_THORN, 32, 212, 80,  C_THORN, 272, 212, 48,  C_PIC, PIC_LAMP, 336, 24,  C_END,
};

static const unsigned short water11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the reed bed */
    C_STEAM, 64, 70, 227,  C_BLOCK, 1, 144, 24, 16, 110,  C_HANG, 144, 134, 16,
    C_STEAM, 208, 80, 227,  C_BEETLE, 240, 352, 90,  C_DRIP, 272, 24, 220,
    C_PIC, PIC_WEB, 8, 24,  C_BED, 320, 204,  C_END,
};

/* ==== level 3, the clock tower ==== */
static const unsigned short tower9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the winding room */
    C_STEAM, 80, 80, 227,  C_COG, 160, 134,  C_STEAM, 304, 60, 227,
    C_THORN, 176, 212, 64,  C_BEETLE, 240, 352, 150,  C_PIC, PIC_LAMP, 240, 24,
    C_MOTE, 0, 328, 50,  C_MOTE, 1, 108, 196,  C_END,
};

static const unsigned short tower8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the counterweight */
    C_STEAM, 184, 24, 227,  C_SPIDER, 280, 30, 125,  C_BLOCK, 0, 8, 130, 96, 8,
    C_THORN, 96, 212, 48,  C_THORN, 248, 212, 32,  C_MOTE, 2, 40, 196,
    C_THORN, 88, 114, 16,  /* thorns on the free end of the shelf */
    C_MOTE, 3, 48, 100,  C_END,
};

static const unsigned short tower4[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 2+8,  /* the escapement */
    C_STEAM, 184, 60, 239,  C_COG, 64, 26,  C_COG, 64, 152,
    /* the draft is as tall as the door on the right */
    C_DRAFT, 8, 256, 64, 120, 116,  C_COG, 288, 170,  C_MOTE, 4, 28, 100,  C_END,
};

static const unsigned short tower5[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 1+4,  /* the pendulum */
    C_STEAM, 40, 50, 227,  C_BLOCK, 1, 96, 120, 16, 108,  C_THORN, 96, 104, 16,
    /* the steam on the right carries the seed up into the thorns on the
       ceiling: it has to leave the steam at the mote */
    C_STEAM, 184, 24, 227,  C_SPIDER, 264, 30, 136,  C_STEAM, 352, 24, 227,
    C_THORN, 232, 212, 32,  C_MOTE, 5, 360, 76,  C_MOTE, 6, 304, 196,
    C_HANG, 352, 24, 32,
    C_END,
};

static const unsigned short tower1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* the parapet */
    C_STEAM, 184, 50, 239,  C_BEETLE, 40, 120, 80,  C_BEETLE, 240, 360, 150,
    C_THORN, 80, 212, 48,  C_THORN, 264, 212, 80,  C_MOTE, 7, 328, 50,
    C_MOTE, 8, 60, 196,  C_END,
};

static const unsigned short tower0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* the weather vane */
    C_PIC, PIC_MOON, 288, 30,  C_STEAM, 112, 60, 227,  C_COG, 208, 110,
    C_BLOCK, 7, 8, 120, 64, 8,  C_DRIP, 160, 24, 220,  C_MOTE, 9, 48, 60,
    C_THORN, 56, 104, 16,  /* thorns on the free end of the shelf */
    C_MOTE, 10, 60, 196,  C_END,
};

static const unsigned short tower2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+8,  /* the bell */
    C_STEAM, 184, 90, 239,  C_SPIDER, 88, 30, 150,  C_COG, 264, 44,
    C_COG, 328, 152,  C_THORN, 40, 212, 64,  C_MOTE, 11, 360, 70,
    C_MOTE, 12, 300, 196,  C_END,
};

static const unsigned short tower6[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 2+4,  /* the gear train */
    C_STEAM, 184, 24, 227,  C_COG, 88, 30,  C_COG, 88, 160,
    C_DRIP, 264, 24, 220,  C_DRIP, 320, 24, 220,  C_THORN, 256, 212, 96,
    C_MOTE, 13, 48, 120,  C_END,
};

static const unsigned short tower7[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 1+4+8,  /* the dial */
    C_STEAM, 184, 24, 239,  C_SPIDER, 88, 40, 170,  C_BLOCK, 0, 296, 130, 96, 8,
    C_PIC, PIC_CAN, 352, 106,  C_BEETLE, 260, 352, 44,  C_MOTE, 14, 320, 80,
    C_THORN, 296, 114, 16,  /* thorns on the free end of the shelf */
    C_MOTE, 15, 360, 204,  C_END,
};

static const unsigned short tower11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+4,  /* the works */
    C_STEAM, 184, 24, 227,  C_DRIP, 96, 24, 220,  C_COG, 272, 40,
    C_THORN, 40, 212, 80,  C_THORN, 240, 212, 32,  C_MOTE, 16, 344, 190,  C_END,
};

static const unsigned short tower10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2,  /* the key */
    C_STEAM, 320, 60, 227,  C_BLOCK, 7, 208, 24, 24, 90,
    C_BLOCK, 7, 208, 176, 24, 52,  C_STEAM, 112, 60, 227,  C_BEETLE, 80, 180, 80,
    C_PIC, PIC_WEB, 8, 24,  C_MOTE, 17, 40, 150,  C_END,
};

static const unsigned short tower3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 8,  /* the lantern room */
    C_STEAM, 184, 50, 239,  C_SPIDER, 112, 30, 140,  C_COG, 256, 90,
    C_THORN, 264, 212, 64,  C_DRIP, 352, 24, 220,  C_PIC, PIC_MOON, 320, 30,
    C_BED, 32, 204,  C_END,
};

/* ==== level 4, the observatory ==== */
static const unsigned short obs11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the archive */
    C_STEAM, 80, 80, 227,  C_BLOCK, 7, 160, 150, 24, 78,  C_STEAM, 240, 60, 227,
    C_THORN, 288, 212, 64,  C_BEETLE, 276, 352, 130,  C_PIC, PIC_WEB, 8, 24,
    C_THORN, 160, 134, 24,  /* on top of the wall */
    C_HANG, 224, 24, 168,  /* under the ceiling, to the right wall */
    C_MOTE, 0, 344, 48,  C_MOTE, 1, 192, 196,  C_END,
};

static const unsigned short obs10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* the first moth */
    C_STEAM, 184, 24, 227,  C_MOTH, 64, 40,  C_PIC, PIC_LAMP, 80, 24,  C_COG, 288, 40,
    C_THORN, 48, 212, 64,  C_THORN, 272, 212, 64,  C_MOTE, 2, 80, 150,  C_END,
};

static const unsigned short obs9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the drive room */
    C_STEAM, 184, 24, 227,  C_COG, 288, 40,  C_SPIDER, 104, 30, 90,
    C_BLOCK, 0, 8, 156, 80, 8,  C_THORN, 256, 212, 32,  C_MOTE, 3, 48, 132,
    C_THORN, 72, 140, 16,  /* thorns on the free end of the shelf */
    C_MOTE, 4, 40, 196,  C_END,
};

static const unsigned short obs5[] = {
    C_BACK, TILE_CHART,  C_EDGES, 1+8,  /* the map room */
    C_STEAM, 184, 80, 239,  C_BEETLE, 240, 352, 55,  C_BLOCK, 0, 288, 140, 104, 8,
    C_THORN, 256, 212, 32,  C_PIC, PIC_VINE, 48, 24,  C_MOTE, 5, 352, 116,
    C_THORN, 288, 124, 16,  /* thorns on the free end of the shelf */
    C_BEETLE, 20, 120, 200,
    C_MOTE, 6, 348, 200,  C_END,
};

static const unsigned short obs4[] = {
    C_BACK, TILE_CHART,  C_EDGES, 2+8,  /* the eyepiece */
    C_STEAM, 184, 60, 239,  C_STEAM, 48, 70, 227,  C_MOTH, 320, 40,
    C_DRIP, 120, 24, 220,  C_THORN, 272, 212, 80,  C_MOTE, 7, 60, 60,  C_END,
};

static const unsigned short obs8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 4,  /* the lens store */
    C_STEAM, 184, 24, 227,  C_SPIDER, 56, 30, 130,  C_BLOCK, 1, 280, 120, 16, 108,
    C_THORN, 280, 104, 16,  C_STEAM, 336, 60, 227,  C_MOTE, 8, 360, 196,
    C_HANG, 304, 24, 88,
    C_MOTE, 9, 40, 196,  C_END,
};

static const unsigned short obs6[] = {
    C_BACK, TILE_CHART,  C_EDGES, 2+8,  /* the orrery */
    C_STEAM, 184, 50, 239,  C_COG, 64, 120,  C_COG, 304, 150,  C_STEAM, 16, 60, 227,
    C_HANG, 8, 24, 48,
    C_MOTE, 10, 80, 56,  C_MOTE, 11, 28, 190,  C_END,
};

static const unsigned short obs7[] = {
    C_BACK, TILE_CHART,  C_EDGES, 1+4,  /* the moth's lamp */
    C_STEAM, 184, 24, 227,  C_SPIDER, 88, 30, 120,  C_MOTH, 344, 40,
    C_PIC, PIC_LAMP, 360, 24,  C_BLOCK, 0, 296, 140, 96, 8,  C_THORN, 248, 212, 32,
    C_THORN, 296, 124, 16,  /* thorns on the free end of the shelf */
    C_HANG, 8, 24, 32,
    C_MOTE, 12, 356, 110,  C_MOTE, 13, 352, 200,  C_END,
};

static const unsigned short obs3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+8,  /* the balcony */
    C_STEAM, 184, 50, 239,  C_BEETLE, 240, 352, 60,  C_BEETLE, 240, 352, 170,
    C_THORN, 264, 212, 80,  C_MOTE, 14, 356, 116,  C_END,
};

static const unsigned short obs2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* the slit */
    C_STEAM, 320, 60, 227,  C_STEAM, 64, 60, 227,  C_BLOCK, 7, 176, 24, 32, 80,
    C_BLOCK, 7, 176, 176, 32, 52,  C_MOTH, 96, 40,  C_THORN, 224, 212, 64,  C_COG, 248, 30,
    C_MOTE, 15, 120, 196,  C_END,
};

static const unsigned short obs1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* the turntable */
    C_STEAM, 288, 60, 227,  C_STEAM, 96, 60, 227,  C_COG, 184, 28,  C_COG, 184, 160,
    C_THORN, 136, 212, 48,  C_PIC, PIC_MOON, 224, 30,  C_MOTE, 16, 352, 196,
    C_MOTE, 17, 56, 50,  C_END,
};

static const unsigned short obs0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* under the dome */
    C_STEAM, 320, 60, 227,  C_SPIDER, 232, 30, 120,  C_BLOCK, 0, 112, 104, 64, 8,
    C_PIC, PIC_SCOPE, 120, 72,  C_THORN, 192, 212, 64,  C_MOTH, 64, 40,
    C_BED, 32, 204,  C_END,
};

/* ==== level 5, the great clockwork ==== */
static const unsigned short boss0[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 0,
    C_STEAM, 40, 60, 227,  C_STEAM, 328, 60, 227,
    C_BLOCK, 7, 160, 24, 80, 64,  /* its head */
    C_PIC, PIC_LAMP, 168, 40,  C_PIC, PIC_LAMP, 208, 40,  /* its eyes */
    C_MOTH, 184, 40,  /* comes out of its forehead */
    C_COG, 120, 56,  C_COG, 248, 56,  C_FILL, 6, 192, 88, 16, 20,  C_COG, 184, 104,
    C_THORN, 104, 212, 48,  C_THORN, 248, 212, 48,
    C_BED, 168, 204,
    C_ONLY, 2,  C_COG, 96, 108,  C_COG, 272, 108,  C_END,  /* two more on hard */
};

static const unsigned short anger1[] = {
    C_DRIP, 96, 24, 220,  C_DRIP, 296, 24, 220,  C_END,
};

static const unsigned short anger2[] = {
    C_BEETLE, 40, 340, 136,  C_END,
};

static const unsigned short anger3[] = {
    C_END,
};

static const unsigned short *const greenhouse_rooms[] = {
    room0, room1, room2, room3, room4, room5, room6, room7,
    room8, room9, room10, room11
};
static const unsigned short *const waterworks_rooms[] = {
    water0, water1, water2, water3, water4, water5, water6, water7,
    water8, water9, water10, water11
};
static const unsigned short *const tower_rooms[] = {
    tower0, tower1, tower2, tower3, tower4, tower5, tower6, tower7,
    tower8, tower9, tower10, tower11
};
static const unsigned short *const observatory_rooms[] = {
    obs0, obs1, obs2, obs3, obs4, obs5, obs6, obs7,
    obs8, obs9, obs10, obs11
};
static const unsigned short *const clockwork_rooms[] = { boss0 };
/* what each broken cog adds; one entry per cog on hard */
static const unsigned short *const clockwork_anger[] = {
    anger1, anger2, anger3, anger3, anger3
};

/*
 * name, rooms, first room, motes needed (of 18; cogs in a boss level),
 * beetle and spider speed, is a boss level, cogs on hard, anger, sound
 */
const ps_level ps_levels[] = {
    { "THE GREENHOUSE", greenhouse_rooms, 8, 12, 2, 1, 0, 0, 0,
      PS_SOUND_LEVEL1 },
    { "THE WATERWORKS", waterworks_rooms, 0, 14, 3, 2, 0, 0, 0,
      PS_SOUND_LEVEL2 },
    { "THE CLOCK TOWER", tower_rooms, 9, 16, 4, 3, 0, 0, 0,
      PS_SOUND_LEVEL3 },
    { "THE OBSERVATORY", observatory_rooms, 11, 18, 5, 3, 0, 0, 0,
      PS_SOUND_LEVEL4 },
    { "THE GREAT CLOCKWORK", clockwork_rooms, 0, 3, 3, 3, 1, 5,
      clockwork_anger, PS_SOUND_LEVEL5 }
};

const int ps_level_count = sizeof ps_levels / sizeof ps_levels[0];
