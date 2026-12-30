/*
 * A window into the game for the tests, which are written in Python
 * and load the core as a shared library. tests/core.py reads the names
 * below from this file, so keep one name per line.
 */

#ifndef PUFFSEED_TEST_API_H
#define PUFFSEED_TEST_API_H

#include "../core/puffseed.h"
#include "../core/render.h"

enum {
    F_MODE,
    F_QUIT,
    F_MESSAGE,
    F_PROMPT,
    F_SELECT_PROMPT,
    F_LEVEL,
    F_DIFFICULTY,
    F_LIVES,
    F_PUFFS,
    F_PUFFS_MAX,
    F_MOTE_COUNT,
    F_MOTES_NEEDED,
    F_MOTES_IN_LEVEL,
    F_SCORE,
    F_BEST_SCORE,       /* index: difficulty */
    F_MOTE_FLAG,        /* index: mote */
    F_ROOM_NUMBER,
    F_ROOM_SIDES,
    F_ROOM_SERIAL,
    F_ZONE_COUNT,
    F_ZONE,             /* index: zone * 5 + type, left, right, top, bottom */
    F_OBJECT_COUNT,
    F_OBJECT_TYPE,      /* index: object */
    F_OBJECT_X,         /* in units */
    F_OBJECT_Y,
    F_OBJECT_X_FIXED,
    F_OBJECT_Y_FIXED,
    F_OBJECT_VISIBLE,
    F_OBJECT_SPRITE,
    F_DECAL_COUNT,
    F_DECAL_PICTURE,    /* index: decal */
    F_PLAYER_X,         /* in units */
    F_PLAYER_Y,
    F_PLAYER_X_FIXED,
    F_PLAYER_Y_FIXED,
    F_PLAYER_VX,
    F_PLAYER_VY,
    F_PLAYER_VISIBLE,
    F_PLAYER_SPRITE,
    F_DEAD,
    F_WON,
    F_GRACE,
    F_SETTLE,
    F_PUFFING,
    F_MOTH_STATE,
    F_MOTH_REST,
    F_BLOOM_STAGE,
    F_BLOOM_ROWS,
    F_HIDE_OBJECTS,
    F_PLANT_STAGE,
    F_SPARK_SHAPE,
    F_SPARK_RADIUS,     /* in units */
    F_SPARK_ANGLE,
    F_SPARK_PLACES,
    F_PLAYER_SOIL,
    F_SOUND_COUNT,
    F_SOUND,            /* index: sound of this frame */
    F_COUNT
};

ps_game *ps_test_new(void);
void ps_test_free(ps_game *game);
long ps_test_get(const ps_game *game, int field, int index);
void ps_test_set(ps_game *game, int field, int index, long value);
long ps_test_size(void);

ps_screen *ps_test_screen_new(void);
void ps_test_screen_free(ps_screen *screen);
/* 0 the bitmap that is shown, 1 the background without sprites */
const unsigned short *ps_test_bitmap(const ps_screen *screen, int which);
int ps_test_dirty_count(const ps_screen *screen);
/* part: 0 left, 1 top, 2 right, 3 bottom */
int ps_test_dirty(const ps_screen *screen, int index, int part);

#endif
