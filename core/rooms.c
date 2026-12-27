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
 * Shafts are always at columns 19 to 30. Steam in a shaft lets the seed
 * go back up. Each level has motes 0 to 17. Side doors are open from
 * y 64 to 179. Columns are 8 units wide; a room is 50 columns wide and
 * its rows run from 16 to 239.
 *
 * Rules for rooms:
 * - Leave gaps the seed can pass: a puff lifts it about 34 units.
 * - Keep beetles out of the shafts.
 * - Keep blocks out of columns 0 to 3 and 46 to 49 at the height of an
 *   open side door, and out of the mouth of a shaft. The seed would
 *   appear inside the block. The "entrances" checks look for this.
 * - After changing a room, update its route in tests/playbot.py.
 */

#include "puffseed.h"

const unsigned char ps_command_arguments[C_COMMAND_COUNT] = {
    0, 1, 1, 5, 5, 3, 3, 3, 3, 5, 3, 3, 3, 3, 2, 2, 2, 1
};

/* Walls, floor and ceiling, with openings where the room connects. */
static const unsigned char edge_left_closed[] = {
    C_BLOCK, 1, 0, 24, 1, 204,  C_END
};
static const unsigned char edge_left_open[] = {
    C_BLOCK, 1, 0, 24, 1, 40,  C_BLOCK, 1, 0, 180, 1, 48,  C_END
};
static const unsigned char edge_right_closed[] = {
    C_BLOCK, 1, 49, 24, 1, 204,  C_END
};
static const unsigned char edge_right_open[] = {
    C_BLOCK, 1, 49, 24, 1, 40,  C_BLOCK, 1, 49, 180, 1, 48,  C_END
};
static const unsigned char edge_top_closed[] = {
    C_BLOCK, 7, 0, 16, 50, 8,  C_END
};
static const unsigned char edge_top_open[] = {
    C_BLOCK, 7, 0, 16, 19, 8,  C_BLOCK, 7, 31, 16, 19, 8,  C_END
};
static const unsigned char edge_bottom_closed[] = {
    C_BLOCK, 2, 0, 228, 50, 12,  C_FILL, 4, 0, 228, 50, 1,  C_END
};
static const unsigned char edge_bottom_open[] = {
    C_BLOCK, 2, 0, 228, 19, 12,  C_FILL, 4, 0, 228, 19, 1,
    C_BLOCK, 2, 31, 228, 19, 12,  C_FILL, 4, 31, 228, 19, 1,  C_END
};

const unsigned char *ps_edge_commands(int side, int is_open)
{
    static const unsigned char *const edges[4][2] = {
        { edge_left_closed, edge_left_open },
        { edge_right_closed, edge_right_open },
        { edge_top_closed, edge_top_open },
        { edge_bottom_closed, edge_bottom_open }
    };

    return edges[side][is_open ? 1 : 0];
}

const unsigned char ps_room_title[] = {
    C_BACK, TILE_SKY,  C_PIC, PIC_LOGO, 10, 34,
    C_SPIDER, 47, 100, 208,  C_FILL, 6, 47, 208, 1, 20,  /* thread to the ground */
    C_FILL, 3, 47, 24, 1, 68,  /* and starts at the shelf */
    C_PIC, PIC_MOON, 44, 20,  C_FILL, 0, 44, 92, 6, 8,
    C_FILL, 2, 0, 228, 50, 12,  C_FILL, 4, 0, 228, 50, 1,
    C_PIC, PIC_FERN, 1, 196,  C_PIC, PIC_CAN, 40, 204,
    C_STEAM, 34, 170, 227,
    C_BEETLE, 20, 170, 212,  C_MOTE, 31, 12, 70,  C_MOTE, 30, 170, 70,
    C_MOTH, 16, 40,
    C_END,
};

/* ==== level 1, the greenhouse: the cellar ==== */
static const unsigned char room8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2,  /* the potting cellar */
    C_PIC, PIC_WEB, 1, 24,  C_PIC, PIC_CAN, 4, 204,  C_PIC, PIC_LAMP, 24, 24,
    C_STEAM, 14, 70, 227,
    C_BLOCK, 0, 28, 150, 8, 8,  C_PIC, PIC_FERN, 30, 118,
    C_THORN, 30, 212, 4,
    C_STEAM, 41, 80, 227,
    C_MOTE, 0, 164, 40,
    C_END,
};

static const unsigned char room9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* first shaft */
    C_STEAM, 23, 24, 227,
    C_BLOCK, 1, 10, 24, 2, 60,  C_HANG, 10, 84, 1,
    C_BLOCK, 0, 33, 168, 9, 8,  C_PIC, PIC_CAN, 35, 144,
    C_THORN, 6, 212, 3,  C_THORN, 36, 212, 4,
    C_DRIP, 38, 24, 158,
    C_MOTE, 1, 28, 140,  C_MOTE, 2, 184, 44,
    C_END,
};

static const unsigned char room10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2,  /* the drive wheels */
    C_STEAM, 6, 60, 227,
    C_COG, 16, 40,  C_FILL, 6, 17, 24, 1, 16,  C_COG, 28, 120,
    C_BLOCK, 7, 28, 196, 4, 32,
    C_STEAM, 38, 70, 227,
    C_THORN, 12, 212, 5,  C_THORN, 33, 212, 2,
    C_MOTE, 3, 112, 48,  C_MOTE, 4, 96, 180,
    C_END,
};

static const unsigned char room11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+4,  /* boiler lift */
    C_PIC, PIC_WEB, 1, 24,  C_PIC, PIC_LAMP, 42, 24,
    C_SPIDER, 12, 30, 150,
    C_STEAM, 23, 24, 227,
    C_BLOCK, 0, 36, 132, 13, 8,  C_PIC, PIC_FERN, 42, 100,
    C_THORN, 5, 212, 6,
    C_BEETLE, 136, 180, 176,
    C_MOTE, 5, 174, 206,
    C_END,
};

/* ---- the glasshouse ---- */
static const unsigned char room7[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+8,  /* hanging baskets */
    C_STEAM, 23, 70, 239,
    C_PIC, PIC_VINE, 4, 24,  C_PIC, PIC_VINE, 45, 24,
    C_BLOCK, 0, 35, 120, 14, 8,  C_PIC, PIC_FERN, 43, 88,
    C_HANG, 14, 24, 3,
    C_BEETLE, 40, 84, 130,
    C_STEAM, 8, 60, 227,
    C_MOTE, 6, 160, 90,  C_MOTE, 7, 180, 204,
    C_END,
};

static const unsigned char room6[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+2+4,  /* second shaft */
    C_STEAM, 23, 24, 227,
    C_SPIDER, 38, 30, 130,
    C_BLOCK, 0, 8, 140, 8, 8,  C_PIC, PIC_CAN, 10, 116,
    C_THORN, 4, 212, 4,  C_THORN, 33, 212, 5,
    C_PIC, PIC_VINE, 6, 24,
    C_MOTE, 8, 36, 180,
    C_END,
};

static const unsigned char room5[] = {
    C_BACK, TILE_PANE,  C_EDGES, 1+2+8,  /* broken panes */
    C_STEAM, 23, 90, 239,
    C_DRAFT, 8, 33, 64, 14, 40,
    C_BLOCK, 1, 12, 24, 2, 70,  C_HANG, 12, 94, 1,
    C_DRIP, 40, 24, 220,
    C_STEAM, 5, 70, 227,
    C_THORN, 32, 212, 2,  C_PIC, PIC_FERN, 42, 196,
    C_MOTE, 9, 20, 36,  C_MOTE, 10, 170, 44,
    C_END,
};

static const unsigned char room4[] = {
    C_BACK, TILE_PANE,  C_EDGES, 2+4,  /* fern stair */
    C_STEAM, 23, 24, 227,
    C_BLOCK, 0, 1, 120, 12, 8,  C_PIC, PIC_FERN, 3, 88,
    C_BLOCK, 0, 37, 186, 12, 8,  C_PIC, PIC_CAN, 42, 162,
    C_BEETLE, 20, 80, 160,
    C_THORN, 34, 212, 2,  C_PIC, PIC_VINE, 40, 24,
    C_MOTE, 11, 20, 196,  C_MOTE, 12, 72, 60,
    C_END,
};

/* ---- the roof ---- */
static const unsigned char room0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2+8,  /* the ridge */
    C_STEAM, 23, 60, 239,
    C_PIC, PIC_MOON, 5, 40,
    C_DRAFT, 16, 32, 90, 16, 50,
    C_BLOCK, 7, 8, 150, 6, 8,
    C_THORN, 34, 212, 5,
    C_MOTE, 13, 40, 124,
    C_END,
};

static const unsigned char room1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* night flyers */
    C_STEAM, 10, 80, 227,  C_STEAM, 34, 60, 227,
    C_BEETLE, 60, 130, 72,  C_BEETLE, 60, 130, 164,
    C_THORN, 16, 212, 8,
    C_BLOCK, 7, 42, 48, 7, 8,
    C_MOTE, 14, 96, 112,
    C_END,
};

static const unsigned char room2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* top of the shaft */
    C_STEAM, 23, 80, 239,
    C_SPIDER, 12, 30, 160,
    C_COG, 36, 110,  C_BLOCK, 7, 36, 150, 4, 78,
    C_MOTE, 15, 152, 52,  C_MOTE, 16, 20, 196,
    C_STEAM, 7, 90, 227,
    C_END,
};

static const unsigned char room3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1,  /* the rooftop bed */
    C_PIC, PIC_MOON, 42, 30,
    C_STEAM, 8, 70, 227,
    C_BLOCK, 1, 18, 130, 2, 98,  C_THORN, 18, 114, 1,
    C_BEETLE, 100, 170, 70,
    C_DRIP, 28, 24, 220,
    C_BED, 40, 204,
    C_MOTE, 17, 104, 204,
    C_END,
};

/* ==== level 2, the waterworks ==== */
static const unsigned char water0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* the roof tanks */
    C_STEAM, 20, 70, 227,  C_PIC, PIC_MOON, 5, 120,  C_BLOCK, 7, 33, 150, 8, 78,
    C_DRIP, 28, 24, 220,  C_MOTE, 0, 148, 120,  C_MOTE, 1, 40, 196,  C_END,
};

static const unsigned char water1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* the overflow */
    C_STEAM, 23, 80, 239,  C_DRIP, 14, 24, 220,  C_DRIP, 38, 24, 220,
    C_BLOCK, 0, 4, 150, 6, 8,  C_PIC, PIC_CAN, 5, 126,  C_THORN, 34, 212, 3,
    C_HANG, 32, 24, 3,  C_MOTE, 2, 48, 110,  C_MOTE, 3, 176, 190,  C_END,
};

static const unsigned char water2[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2,  /* standpipes */
    C_STEAM, 8, 60, 227,  C_STEAM, 24, 60, 227,  C_BLOCK, 7, 16, 24, 3, 90,
    C_BLOCK, 7, 30, 130, 3, 98,  C_SPIDER, 39, 30, 130,  C_THORN, 36, 212, 4,
    C_MOTE, 4, 104, 190,  C_MOTE, 5, 180, 50,  C_END,
};

static const unsigned char water3[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+8,  /* the gauge room */
    C_STEAM, 23, 90, 239,  C_COG, 8, 150,  C_BEETLE, 120, 176, 44,
    C_BLOCK, 0, 36, 140, 13, 8,  C_PIC, PIC_LAMP, 14, 24,  C_THORN, 33, 212, 1,
    C_MOTE, 6, 176, 116,  C_MOTE, 7, 176, 200,  C_END,
};

static const unsigned char water7[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+4,  /* the drop pipe */
    C_STEAM, 23, 24, 227,  C_DRIP, 12, 24, 220,  C_DRIP, 34, 24, 220,
    C_BLOCK, 1, 40, 24, 2, 80,  C_HANG, 40, 104, 1,  C_STEAM, 44, 50, 227,
    C_THORN, 30, 212, 4,  C_MOTE, 8, 178, 50,  C_MOTE, 9, 68, 200,  C_END,
};

static const unsigned char water6[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2+8,  /* the blower */
    C_STEAM, 23, 80, 239,  C_DRAFT, 16, 4, 64, 14, 50,  C_COG, 34, 50,
    C_THORN, 34, 212, 5,  C_PIC, PIC_VINE, 45, 24,  C_MOTE, 10, 150, 176,
    C_END,
};

static const unsigned char water5[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 1+2+4,  /* two spiders */
    C_STEAM, 23, 24, 227,  C_SPIDER, 12, 30, 150,  C_SPIDER, 36, 60, 140,
    C_STEAM, 5, 70, 227,  C_STEAM, 44, 60, 227,  C_THORN, 32, 212, 2,  C_PIC, PIC_WEB, 1, 24,
    C_MOTE, 11, 40, 196,  C_MOTE, 12, 164, 50,  C_END,
};

static const unsigned char water4[] = {
    C_BACK, TILE_PIPE,  C_EDGES, 2+8,  /* the settling tank */
    C_STEAM, 23, 90, 239,  C_BEETLE, 116, 180, 110,
    C_BLOCK, 0, 1, 130, 10, 8,  C_PIC, PIC_FERN, 2, 98,  C_THORN, 14, 212, 2,
    C_MOTE, 13, 40, 60,  C_MOTE, 14, 20, 196,  C_END,
};

static const unsigned char water8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the pump */
    C_STEAM, 23, 24, 227,  C_COG, 34, 40,  C_BLOCK, 7, 6, 150, 6, 78,
    C_STEAM, 44, 90, 227,  C_THORN, 29, 212, 3,  C_MOTE, 15, 38, 120,
    C_MOTE, 16, 150, 150,  C_END,
};

static const unsigned char water9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2,  /* the filters */
    C_STEAM, 6, 60, 227,  C_BLOCK, 7, 12, 24, 3, 100,  C_STEAM, 17, 50, 227,
    C_BLOCK, 7, 24, 120, 3, 108,  C_STEAM, 30, 60, 227,
    C_BLOCK, 7, 36, 24, 3, 100,  C_THORN, 40, 212, 3,  C_MOTE, 17, 112, 196,
    C_END,
};

static const unsigned char water10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* the intake */
    C_STEAM, 23, 24, 227,  C_SPIDER, 14, 30, 150,  C_DRAFT, 8, 32, 64, 13, 60,
    C_THORN, 4, 212, 5,  C_THORN, 34, 212, 3,  C_PIC, PIC_LAMP, 42, 24,  C_END,
};

static const unsigned char water11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the reed bed */
    C_STEAM, 8, 70, 227,  C_BLOCK, 1, 18, 24, 2, 110,  C_HANG, 18, 134, 1,
    C_STEAM, 26, 80, 227,  C_BEETLE, 120, 176, 90,  C_DRIP, 34, 24, 220,
    C_PIC, PIC_WEB, 1, 24,  C_BED, 40, 204,  C_END,
};

/* ==== level 3, the clock tower ==== */
static const unsigned char tower9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the winding room */
    C_STEAM, 10, 80, 227,  C_COG, 20, 134,  C_STEAM, 38, 60, 227,
    C_THORN, 22, 212, 4,  C_BEETLE, 120, 176, 150,  C_PIC, PIC_LAMP, 30, 24,
    C_MOTE, 0, 164, 50,  C_MOTE, 1, 54, 196,  C_END,
};

static const unsigned char tower8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the counterweight */
    C_STEAM, 23, 24, 227,  C_SPIDER, 36, 30, 125,  C_BLOCK, 0, 1, 130, 12, 8,
    C_THORN, 12, 212, 3,  C_THORN, 31, 212, 2,  C_MOTE, 2, 20, 196,
    C_MOTE, 3, 24, 100,  C_END,
};

static const unsigned char tower4[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 2+8,  /* the escapement */
    C_STEAM, 23, 60, 239,  C_COG, 8, 26,  C_COG, 8, 152,
    C_DRAFT, 8, 32, 64, 15, 50,  C_COG, 36, 170,  C_MOTE, 4, 14, 100,  C_END,
};

static const unsigned char tower5[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 1+4,  /* the pendulum */
    C_STEAM, 5, 50, 227,  C_BLOCK, 1, 12, 120, 2, 108,  C_THORN, 12, 104, 1,
    C_STEAM, 23, 24, 227,  C_SPIDER, 34, 30, 136,  C_STEAM, 44, 70, 227,
    C_THORN, 29, 212, 2,  C_MOTE, 5, 180, 70,  C_MOTE, 6, 152, 196,  C_END,
};

static const unsigned char tower1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2+8,  /* the parapet */
    C_STEAM, 23, 50, 239,  C_BEETLE, 20, 60, 80,  C_BEETLE, 120, 180, 150,
    C_THORN, 10, 212, 3,  C_THORN, 33, 212, 5,  C_MOTE, 7, 164, 50,
    C_MOTE, 8, 30, 196,  C_END,
};

static const unsigned char tower0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* the weather vane */
    C_PIC, PIC_MOON, 36, 30,  C_STEAM, 14, 60, 227,  C_COG, 26, 110,
    C_BLOCK, 7, 1, 120, 8, 8,  C_DRIP, 20, 24, 220,  C_MOTE, 9, 24, 60,
    C_MOTE, 10, 30, 196,  C_END,
};

static const unsigned char tower2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+8,  /* the bell */
    C_STEAM, 23, 90, 239,  C_SPIDER, 12, 30, 150,  C_COG, 33, 44,
    C_COG, 41, 152,  C_THORN, 5, 212, 4,  C_MOTE, 11, 180, 70,
    C_MOTE, 12, 150, 196,  C_END,
};

static const unsigned char tower6[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 2+4,  /* the gear train */
    C_STEAM, 23, 24, 227,  C_COG, 11, 30,  C_COG, 11, 160,
    C_DRIP, 33, 24, 220,  C_DRIP, 40, 24, 220,  C_THORN, 32, 212, 6,
    C_MOTE, 13, 24, 120,  C_END,
};

static const unsigned char tower7[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 1+4+8,  /* the dial */
    C_STEAM, 23, 24, 239,  C_SPIDER, 12, 40, 170,  C_BLOCK, 0, 37, 130, 12, 8,
    C_PIC, PIC_CAN, 44, 106,  C_BEETLE, 130, 176, 44,  C_MOTE, 14, 160, 80,
    C_MOTE, 15, 180, 204,  C_END,
};

static const unsigned char tower11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+4,  /* the works */
    C_STEAM, 23, 24, 227,  C_DRIP, 12, 24, 220,  C_COG, 34, 40,
    C_THORN, 5, 212, 5,  C_THORN, 30, 212, 2,  C_MOTE, 16, 172, 190,  C_END,
};

static const unsigned char tower10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2,  /* the key */
    C_STEAM, 40, 60, 227,  C_BLOCK, 7, 26, 24, 3, 90,
    C_BLOCK, 7, 26, 176, 3, 52,  C_STEAM, 14, 60, 227,  C_BEETLE, 40, 90, 80,
    C_PIC, PIC_WEB, 1, 24,  C_MOTE, 17, 20, 150,  C_END,
};

static const unsigned char tower3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 8,  /* the lantern room */
    C_STEAM, 23, 50, 239,  C_SPIDER, 15, 30, 140,  C_COG, 32, 90,
    C_THORN, 33, 212, 4,  C_DRIP, 44, 24, 220,  C_PIC, PIC_MOON, 40, 30,
    C_BED, 4, 204,  C_END,
};

/* ==== level 4, the observatory ==== */
static const unsigned char obs11[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1,  /* the archive */
    C_STEAM, 10, 80, 227,  C_BLOCK, 7, 20, 150, 3, 78,  C_STEAM, 30, 60, 227,
    C_THORN, 36, 212, 4,  C_BEETLE, 138, 176, 130,  C_PIC, PIC_WEB, 1, 24,
    C_MOTE, 0, 172, 48,  C_MOTE, 1, 96, 196,  C_END,
};

static const unsigned char obs10[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 1+2+4,  /* the first moth */
    C_STEAM, 23, 24, 227,  C_MOTH, 8, 40,  C_PIC, PIC_LAMP, 10, 24,  C_COG, 36, 40,
    C_THORN, 6, 212, 4,  C_THORN, 34, 212, 4,  C_MOTE, 2, 40, 150,  C_END,
};

static const unsigned char obs9[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 2+4,  /* the drive room */
    C_STEAM, 23, 24, 227,  C_COG, 36, 40,  C_SPIDER, 14, 30, 90,
    C_BLOCK, 0, 1, 156, 10, 8,  C_THORN, 32, 212, 2,  C_MOTE, 3, 24, 132,
    C_MOTE, 4, 20, 196,  C_END,
};

static const unsigned char obs5[] = {
    C_BACK, TILE_CHART,  C_EDGES, 1+8,  /* the map room */
    C_STEAM, 23, 80, 239,  C_BEETLE, 120, 176, 60,  C_BLOCK, 0, 36, 140, 13, 8,
    C_THORN, 32, 212, 2,  C_PIC, PIC_VINE, 6, 24,  C_MOTE, 5, 176, 116,
    C_MOTE, 6, 174, 200,  C_END,
};

static const unsigned char obs4[] = {
    C_BACK, TILE_CHART,  C_EDGES, 2+8,  /* the eyepiece */
    C_STEAM, 23, 60, 239,  C_STEAM, 6, 70, 227,  C_MOTH, 40, 40,
    C_DRIP, 15, 24, 220,  C_THORN, 34, 212, 5,  C_MOTE, 7, 30, 60,  C_END,
};

static const unsigned char obs8[] = {
    C_BACK, TILE_BRICK,  C_EDGES, 4,  /* the lens store */
    C_STEAM, 23, 24, 227,  C_SPIDER, 8, 30, 130,  C_BLOCK, 1, 35, 120, 2, 108,
    C_THORN, 35, 104, 1,  C_STEAM, 42, 60, 227,  C_MOTE, 8, 180, 196,
    C_MOTE, 9, 20, 196,  C_END,
};

static const unsigned char obs6[] = {
    C_BACK, TILE_CHART,  C_EDGES, 2+8,  /* the orrery */
    C_STEAM, 23, 50, 239,  C_COG, 8, 120,  C_COG, 38, 150,  C_STEAM, 2, 60, 227,
    C_MOTE, 10, 40, 56,  C_MOTE, 11, 14, 190,  C_END,
};

static const unsigned char obs7[] = {
    C_BACK, TILE_CHART,  C_EDGES, 1+4,  /* the moth's lamp */
    C_STEAM, 23, 24, 227,  C_SPIDER, 12, 30, 120,  C_MOTH, 43, 40,
    C_PIC, PIC_LAMP, 45, 24,  C_BLOCK, 0, 37, 140, 12, 8,  C_THORN, 31, 212, 2,
    C_MOTE, 12, 178, 110,  C_MOTE, 13, 176, 200,  C_END,
};

static const unsigned char obs3[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+8,  /* the balcony */
    C_STEAM, 23, 50, 239,  C_BEETLE, 120, 176, 60,  C_BEETLE, 120, 176, 170,
    C_THORN, 33, 212, 5,  C_MOTE, 14, 178, 116,  C_END,
};

static const unsigned char obs2[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* the slit */
    C_STEAM, 40, 60, 227,  C_STEAM, 8, 60, 227,  C_BLOCK, 7, 22, 24, 4, 80,
    C_BLOCK, 7, 22, 176, 4, 52,  C_MOTH, 12, 40,  C_THORN, 28, 212, 4,  C_COG, 31, 30,
    C_MOTE, 15, 60, 196,  C_END,
};

static const unsigned char obs1[] = {
    C_BACK, TILE_SKY,  C_EDGES, 1+2,  /* the turntable */
    C_STEAM, 36, 60, 227,  C_STEAM, 12, 60, 227,  C_COG, 23, 28,  C_COG, 23, 160,
    C_THORN, 17, 212, 3,  C_PIC, PIC_MOON, 28, 30,  C_MOTE, 16, 176, 196,
    C_MOTE, 17, 28, 50,  C_END,
};

static const unsigned char obs0[] = {
    C_BACK, TILE_SKY,  C_EDGES, 2,  /* under the dome */
    C_STEAM, 40, 60, 227,  C_SPIDER, 30, 30, 120,  C_BLOCK, 0, 14, 104, 8, 8,
    C_PIC, PIC_SCOPE, 15, 72,  C_THORN, 24, 212, 4,  C_MOTH, 8, 40,
    C_BED, 4, 204,  C_END,
};

/* ==== level 5, the great clockwork ==== */
static const unsigned char boss0[] = {
    C_BACK, TILE_CLOCK,  C_EDGES, 0,
    C_STEAM, 5, 60, 227,  C_STEAM, 41, 60, 227,
    C_BLOCK, 7, 20, 24, 10, 64,  /* its head */
    C_PIC, PIC_LAMP, 21, 40,  C_PIC, PIC_LAMP, 26, 40,  /* its eyes */
    C_MOTH, 23, 40,  /* comes out of its forehead */
    C_COG, 15, 56,  C_COG, 31, 56,  C_FILL, 6, 24, 88, 2, 20,  C_COG, 23, 104,
    C_THORN, 13, 212, 3,  C_THORN, 31, 212, 3,
    C_BED, 21, 204,
    C_ONLY, 2,  C_COG, 12, 108,  C_COG, 34, 108,  C_END,  /* two more on hard */
};

static const unsigned char anger1[] = {
    C_DRIP, 12, 24, 220,  C_DRIP, 37, 24, 220,  C_END,
};

static const unsigned char anger2[] = {
    C_BEETLE, 20, 170, 136,  C_END,
};

static const unsigned char anger3[] = {
    C_END,
};

static const unsigned char *const greenhouse_rooms[] = {
    room0, room1, room2, room3, room4, room5, room6, room7,
    room8, room9, room10, room11
};
static const unsigned char *const waterworks_rooms[] = {
    water0, water1, water2, water3, water4, water5, water6, water7,
    water8, water9, water10, water11
};
static const unsigned char *const tower_rooms[] = {
    tower0, tower1, tower2, tower3, tower4, tower5, tower6, tower7,
    tower8, tower9, tower10, tower11
};
static const unsigned char *const observatory_rooms[] = {
    obs0, obs1, obs2, obs3, obs4, obs5, obs6, obs7,
    obs8, obs9, obs10, obs11
};
static const unsigned char *const clockwork_rooms[] = { boss0 };
/* what each broken cog adds; one entry per cog on hard */
static const unsigned char *const clockwork_anger[] = {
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
