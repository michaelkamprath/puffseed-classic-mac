/* A window into the game for the tests. See api.h. */

#include "../mac/screen_saver.h"
#include <stdlib.h>

#include "api.h"

ps_game *ps_test_new(void)
{
    ps_game *game = malloc(sizeof *game);

    ps_start(game);
    return game;
}

void ps_test_free(ps_game *game)
{
    free(game);
}

long ps_test_size(void)
{
    return (long)sizeof(ps_game);
}

long ps_test_get(const ps_game *game, int field, int index)
{
    const ps_object *object = &game->objects[index % PS_MAX_OBJECTS];
    const ps_zone *zone = &game->zones[(index / 5) % PS_MAX_ZONES];

    switch (field) {
    case F_MODE: return game->mode;
    case F_QUIT: return game->quit;
    case F_MESSAGE: return game->message;
    case F_PROMPT: return game->prompt;
    case F_SELECT_PROMPT: return game->select_prompt;
    case F_LEVEL: return game->level;
    case F_DIFFICULTY: return game->difficulty;
    case F_LIVES: return game->lives;
    case F_PUFFS: return game->puffs;
    case F_PUFFS_MAX: return game->puffs_max;
    case F_MOTE_COUNT: return game->mote_count;
    case F_MOTES_NEEDED: return game->motes_needed;
    case F_MOTES_IN_LEVEL: return game->motes_in_level;
    case F_SCORE: return game->score;
    case F_BEST_SCORE: return game->best_score[index % PS_DIFFICULTIES];
    case F_MOTE_FLAG: return game->motes[index % PS_MOTE_FLAGS];
    case F_ROOM_NUMBER: return game->room_number;
    case F_ROOM_SIDES: return game->room_sides;
    case F_ROOM_SERIAL: return game->room_serial;
    case F_ZONE_COUNT: return game->zone_count;
    case F_ZONE:
        switch (index % 5) {
        case 0: return zone->type;
        case 1: return zone->left;
        case 2: return zone->right;
        case 3: return zone->top;
        default: return zone->bottom;
        }
    case F_OBJECT_COUNT: return game->object_count;
    case F_OBJECT_TYPE: return object->type;
    case F_OBJECT_X: return object->x >> PS_FRACTION_BITS;
    case F_OBJECT_Y: return object->y >> PS_FRACTION_BITS;
    case F_OBJECT_X_FIXED: return object->x;
    case F_OBJECT_Y_FIXED: return object->y;
    case F_OBJECT_VISIBLE: return object->visible;
    case F_OBJECT_SPRITE: return object->sprite;
    case F_DECAL_COUNT: return game->decal_count;
    case F_DECAL_PICTURE:
        return game->decals[index % PS_MAX_DECALS].picture;
    case F_PLAYER_X: return game->player_x >> PS_FRACTION_BITS;
    case F_PLAYER_Y: return game->player_y >> PS_FRACTION_BITS;
    case F_PLAYER_X_FIXED: return game->player_x;
    case F_PLAYER_Y_FIXED: return game->player_y;
    case F_PLAYER_VX: return game->player_vx;
    case F_PLAYER_VY: return game->player_vy;
    case F_PLAYER_VISIBLE: return game->player_visible;
    case F_PLAYER_SPRITE: return game->player_sprite;
    case F_DEAD: return game->dead;
    case F_WON: return game->won;
    case F_GRACE: return game->grace;
    case F_SETTLE: return game->settle;
    case F_PUFFING: return game->puffing;
    case F_MOTH_STATE: return game->moth_state;
    case F_MOTH_REST: return game->moth_rest;
    case F_BLOOM_STAGE: return game->bloom_stage;
    case F_BLOOM_ROWS: return game->bloom_rows;
    case F_HIDE_OBJECTS: return game->hide_objects;
    case F_PLANT_STAGE: return game->plant_stage;
    case F_SPARK_SHAPE: return game->spark_shape;
    case F_SPARK_RADIUS: return game->spark_radius >> 8;
    case F_SPARK_ANGLE: return game->spark_angle;
    case F_SPARK_PLACES: return (long)game->spark_places;
    case F_PLAYER_SOIL: return game->player_soil;
    case F_SOUND_COUNT: return game->sound_count;
    case F_SOUND: return game->sounds[index % PS_MAX_SOUNDS];
    default: return -1;
    }
}

void ps_test_set(ps_game *game, int field, int index, long value)
{
    ps_object *object = &game->objects[index % PS_MAX_OBJECTS];

    switch (field) {
    case F_DIFFICULTY: game->difficulty = (unsigned char)value; break;
    case F_LEVEL: game->level = (unsigned char)value; break;
    case F_LIVES: game->lives = (unsigned char)value; break;
    case F_PUFFS: game->puffs = (unsigned char)value; break;
    case F_MOTE_COUNT: game->mote_count = (unsigned char)value; break;
    case F_MOTE_FLAG:
        game->motes[index % PS_MOTE_FLAGS] = (unsigned char)value;
        break;
    case F_SCORE: game->score = (unsigned short)value; break;
    case F_OBJECT_X: object->x = value * PS_ONE; break;
    case F_OBJECT_Y: object->y = value * PS_ONE; break;
    case F_PLAYER_VX: game->player_vx = value; break;
    case F_PLAYER_VY: game->player_vy = value; break;
    case F_DEAD: game->dead = (unsigned char)value; break;
    case F_GRACE: game->grace = (short)value; break;
    case F_SETTLE: game->settle = (short)value; break;
    case F_PUFFING: game->puffing = (short)value; break;
    case F_MOTH_REST: game->moth_rest = (unsigned char)value; break;
    default: break;
    }
}

ps_screen *ps_test_screen_new(void)
{
    ps_screen *screen = malloc(sizeof *screen);

    ps_screen_start(screen);
    return screen;
}

void ps_test_screen_free(ps_screen *screen)
{
    free(screen);
}

const unsigned short *ps_test_bitmap(const ps_screen *screen, int which)
{
    return which ? screen->background : screen->work;
}

int ps_test_dirty_count(const ps_screen *screen)
{
    return screen->dirty_count;
}

int ps_test_dirty(const ps_screen *screen, int index, int part)
{
    const ps_rect *rect = &screen->dirty[index % PS_MAX_DIRTY];

    switch (part) {
    case 0: return rect->left;
    case 1: return rect->top;
    case 2: return rect->right;
    default: return rect->bottom;
    }
}

/* the Mac layer's reading of a screen saver's answer to Gestalt */
int ps_test_saver_has_the_screen(long attributes)
{
    return saver_has_the_screen(attributes);
}
