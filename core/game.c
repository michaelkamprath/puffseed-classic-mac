/*
 * Puffseed - the rules of the game. See puffseed.h.
 *
 * This follows src/puffseed.min64x4 of the original routine by routine.
 * What differs is time: the original runs at about 41.5 frames a second
 * (measured in its emulator: 39 to 45, depending on the room), this one
 * at 30 (two ticks of the Macintosh). So that everything is as fast and
 * a puff lifts the seed as far:
 *
 *   speeds per frame      are multiplied by 1.38 (SPEED_SCALE / 256)
 *   accelerations         by 1.38 squared
 *   durations in frames   are divided by 1.38
 *
 * Objects keep their age in frames of the original, so that the rules
 * that look at a clock ("every 4th frame") still read as they did.
 */

#include "puffseed.h"

/* frames of the original per frame of this game, times 256 */
#define SPEED_SCALE 353L

/* a speed of the original, in units per frame, to fixed point */
#define UNITS(n) ((long)(n) * SPEED_SCALE)
/* a duration of the original, in frames */
#define FRAMES(n) ((short)(((long)(n) * 256 + SPEED_SCALE / 2) / SPEED_SCALE))

/* tuning: the original's values are in 1/16 unit per frame */
#define V_FALL 331L             /* 15 */
#define V_DIVE 1104L            /* 50 */
#define V_RISE (-751L)          /* -34 */
#define V_PUFF (-1060L)         /* -48 */
#define V_SIDE 795L             /* 36 */
#define V_DRAFT 530L            /* 24 */
#define V_LEAN 309L             /* 14: the seed leans when this fast */
#define EASE_2 62L              /* accelerations: 2, 3 and 4; see the */
#define EASE_3 91L              /* "timing" check for why not 61 */
#define EASE_4 122L

#define DOOR_TOP 64             /* side doorways, as drawn by the edges */
#define DOOR_END 180
#define MOTH_BED_Y 186          /* where the first moth of a boss appears */
#define ROOM_COLUMNS 4          /* rooms per floor */

#define SETTLE_TIME FRAMES(50)  /* on a surface before rooting */
#define ROOT_TIME FRAMES(8)     /* until the roots show */
#define GRACE_LOST FRAMES(60)
#define GRACE_ROOM FRAMES(24)
#define PUFF_TIME FRAMES(10)
#define REFILL_TIME FRAMES(16)
#define LOSE_TIME FRAMES(36)
#define CRASH_TIME FRAMES(50)   /* from the last jam until the wreck is gone */
#define PIECE_ANGLES 8          /* pictures of each piece of a broken cog */
#define PIECE_SWING 6           /* frames in which a piece swings out */
#define PIECE_SWING_ANGLES 4    /* how far: 40 degrees */
#define PIECE_TURN_FRAMES 3     /* frames for each angle more as it falls */
#define PIECE_LANDS 184         /* the row where it comes to lie */
#define HOLD_TIME FRAMES(45)    /* before a message can be dismissed */
/*
 * The planting follows the original's steps: 74 in which the ring grows
 * and turns, each "|37 - steps left| / 8 + 1" units of time long, so
 * slow, fast and slow again, then 10 of 5 units in which it closes.
 * PLANT_PACE is how much of that time passes in a frame, 256 to a
 * unit: it sets the speed of the whole sequence, 264 units in all.
 */
#define PLANT_PACE 512L
#define PLANT_GLIDE UNITS(1)    /* the seed's speed to the bed's middle */
#define PLANT_SEED_LEFT 20      /* the seed's place from the bed's left */
#define SPARK_TURN_STEPS 74
#define SPARK_CLOSE_STEPS 10
#define SPARK_CLOSE_UNITS 5
#define SPARK_GROW 3            /* units of radius that a step adds */
#define SPARK_FADE_FRAMES 5     /* frames that the sparks fade in */
#define CHIME_FRAMES 9          /* the length of the mote's chime */
#define BLOOM_RISE_TIME 22      /* the bud rises 49 rows */
#define BLOOM_OPEN_TIME 4
#define MESSAGE_TIME 75         /* "the bed needs more light" */

static const unsigned char difficulty_puffs[PS_DIFFICULTIES] = { 8, 6, 4 };
static const char secret_keys[3] = { '8', '3', '8' };

/* ---------------------------------------------------------------- */

static void play_sound(ps_game *game, int sound)
{
    if (game->sound_count < PS_MAX_SOUNDS)
        game->sounds[game->sound_count++] = (unsigned char)sound;
}

static void add_score(ps_game *game, unsigned points)
{
    game->score = (unsigned short)(game->score + points);
}

static void note_best_score(ps_game *game)
{
    if (game->score > game->best_score[game->difficulty])
        game->best_score[game->difficulty] = game->score;
}

/* the age of an object, or any count of frames, as the original's clock */
static unsigned original_clock(long age)
{
    return (unsigned)(age >> PS_FRACTION_BITS);
}

/* ---------------------------------------------------------------- */
/* Rooms                                                             */
/* ---------------------------------------------------------------- */

static void add_zone(ps_game *game, int type, int left, int right,
                     int top, int bottom)
{
    ps_zone *zone;

    if (game->zone_count >= PS_MAX_ZONES)
        return;
    zone = &game->zones[game->zone_count++];
    zone->type = (unsigned char)type;
    zone->left = (short)left;
    zone->right = (short)right;
    zone->top = (short)top;
    zone->bottom = (short)bottom;
}

/* a zone for x, y, width, height; zones count x in half units */
static void add_zone_area(ps_game *game, int type,
                          const unsigned short *area)
{
    add_zone(game, type, area[0] / 2, (area[0] + area[2]) / 2 - 1,
             area[1], area[1] + area[3] - 1);
}

static ps_object *new_object(ps_game *game, int type, long x, long y,
                             int half_width, int height)
{
    static ps_object spare;
    ps_object *object;

    if (game->object_count >= PS_MAX_OBJECTS)
        return &spare;
    object = &game->objects[game->object_count++];
    object->type = (unsigned char)type;
    object->sprite = 0;
    object->visible = 0;
    object->direction = 1;
    object->mote_id = 0;
    object->half_width = (short)half_width;
    object->height = (short)height;
    object->limit_low = 0;
    object->limit_high = 0;
    object->x = x * PS_ONE;
    object->y = y * PS_ONE;
    object->speed = 0;
    object->age = 0;
    return object;
}

static void run_room(ps_game *game, const unsigned short *room,
                     int with_objects);

/* a wisp more for each of these units of height; rooms have all three */
#define SHORT_STEAM 60

static void add_steam(ps_game *game, const unsigned short *a)
{
    int top = a[1];
    /*
     * Where a wisp starts again. With a vent in the room it starts
     * inside the vent's mouth, and the renderer draws the near side of
     * the vent over it, so that it rises out of the pipe. The seed is
     * lifted by the zone, not by the wisps.
     */
    int highest = a[2] < 239 ? a[2] - 16 : a[2] - 22;
    int quarter = (highest - top) >> 2;
    long x = a[0] + 8;
    ps_object *wisp;

    add_zone(game, PS_ZONE_STEAM, a[0] / 2, a[0] / 2 + 15, a[1], a[2]);
    /* three wisps, spread out; a short column has fewer */
    wisp = new_object(game, PS_OBJECT_STEAM, x, top, 8, 10);
    wisp->limit_low = (short)top;
    wisp->limit_high = (short)highest;
    if (highest - top < SHORT_STEAM)
        return;
    wisp = new_object(game, PS_OBJECT_STEAM, x, top + 2 * quarter, 8, 10);
    wisp->limit_low = (short)top;
    wisp->limit_high = (short)highest;
    wisp->age = 5 * PS_ONE;
    if (highest - top < 2 * SHORT_STEAM)
        return;
    wisp = new_object(game, PS_OBJECT_STEAM, x, highest - quarter, 8, 10);
    wisp->limit_low = (short)top;
    wisp->limit_high = (short)highest;
    wisp->age = 9 * PS_ONE;
}

static void run_command(ps_game *game, int command,
                        const unsigned short *a, int with_objects)
{
    ps_object *object;
    int side;

    switch (command) {
    case C_EDGES:
        game->room_sides = a[0];
        for (side = 0; side < 4; side++)
            run_room(game, ps_edge_commands(side, a[0] & (1 << side)),
                     with_objects);
        break;
    case C_BLOCK:
        add_zone_area(game, PS_ZONE_SOLID, a + 1);
        break;
    case C_THORN:
    case C_HANG:
        /* a little inside the picture of the spikes */
        add_zone(game, PS_ZONE_THORN, a[0] / 2 + 2,
                 (a[0] + a[2]) / 2 - 3, a[1] + 3, a[1] + 12);
        break;
    case C_DRAFT:
        add_zone_area(game, a[0], a + 1);
        break;
    case C_BED:
        game->bed_column = (unsigned char)(a[0] / 8);
        add_zone(game, PS_ZONE_BED, a[0] / 2, a[0] / 2 + 31,
                 a[1] + 2, a[1] + 8);
        add_zone(game, PS_ZONE_SOLID, a[0] / 2, a[0] / 2 + 31,
                 a[1] + 10, a[1] + 23);
        break;
    case C_STEAM:
        if (with_objects) {
            add_steam(game, a);
        } else {
            add_zone(game, PS_ZONE_STEAM, a[0] / 2, a[0] / 2 + 15,
                     a[1], a[2]);
        }
        break;
    default:
        break;
    }
    if (!with_objects)
        return;

    switch (command) {
    case C_MOTE:
        if (game->motes[a[0] % PS_MOTE_FLAGS])
            break;
        object = new_object(game, PS_OBJECT_MOTE, a[1], a[2], 7, 15);
        object->mote_id = a[0];
        break;
    case C_BEETLE:
        object = new_object(game, PS_OBJECT_BEETLE, a[0], a[2],
                            11, 12);
        /* where it turns round, in half units as half_x counts */
        object->limit_low = a[0] / 2;
        object->limit_high = a[1] / 2;
        break;
    case C_SPIDER:
        object = new_object(game, PS_OBJECT_SPIDER, a[0], a[1], 10, 14);
        object->limit_low = a[1];
        object->limit_high = a[2];
        break;
    case C_DRIP:
        object = new_object(game, PS_OBJECT_DRIP, a[0], a[1], 3, 9);
        object->limit_low = a[1];
        object->limit_high = a[2];
        /* drips of a room start at different times */
        object->age = ((a[0] / 2) & 31) * PS_ONE;
        break;
    case C_COG:
        new_object(game, PS_OBJECT_COG, a[0], a[1], 15, 31);
        break;
    case C_MOTH:
        /* its limits hold the perch: x/2, y */
        object = new_object(game, PS_OBJECT_MOTH, a[0], a[1], 11, 13);
        object->limit_low = a[0] / 2;
        object->limit_high = a[1];
        if (ps_levels[game->level].is_boss && game->mote_count == 0
                && game->has_player) {
            /* the first one rises from the bed */
            object->y = MOTH_BED_Y * PS_ONE;
            game->grace = 0;
        }
        break;
    default:
        break;
    }
}

static void run_room(ps_game *game, const unsigned short *room,
                     int with_objects)
{
    for (;;) {
        int command = *room++;

        if (command == C_END || command >= C_COMMAND_COUNT)
            return;
        if (command == C_ONLY && room[0] != game->difficulty)
            return;
        run_command(game, command, room, with_objects);
        room += ps_command_arguments[command];
    }
}

/* Sets up the zones and objects of a room; the renderer draws it. */
static void load_room(ps_game *game, const unsigned short *room)
{
    game->room = room;
    game->zone_count = 0;
    game->object_count = 0;
    game->decal_count = 0;
    game->moth_state = 0;
    game->room_sides = 0;
    run_room(game, room, 1);
    game->room_serial++;
}

/* ---------------------------------------------------------------- */
/* The seed                                                          */
/* ---------------------------------------------------------------- */

/* hit box and pixel position from player_x, player_y */
static void player_box(ps_game *game)
{
    game->pixel_x = (short)(game->player_x >> PS_FRACTION_BITS);
    game->pixel_y = (short)(game->player_y >> PS_FRACTION_BITS);
    game->box_left = (short)((game->pixel_x >> 1) + 3);
    game->box_right = (short)(game->box_left + 6);
    game->box_top = (short)(game->pixel_y + 3);
    game->box_bottom = (short)(game->box_top + 17);
}

/* the types of all zones the hit box overlaps, lowered by "below" */
static unsigned touched_zones(const ps_game *game, int below)
{
    unsigned touched = 0;
    int bottom = game->box_bottom + below;
    int index;

    for (index = 0; index < game->zone_count; index++) {
        const ps_zone *zone = &game->zones[index];

        if (zone->left > game->box_right || zone->right < game->box_left
                || zone->top > bottom || zone->bottom < game->box_top)
            continue;
        touched |= zone->type;
    }
    return touched;
}

/* value moves towards target by at most step */
static long ease(long value, long target, long step)
{
    if (value < target) {
        value += step;
        if (value > target)
            value = target;
    } else if (value > target) {
        value -= step;
        if (value < target)
            value = target;
    }
    return value;
}

static void touch_bed(ps_game *game)
{
    if (game->mote_count >= game->motes_needed) {
        if (game->moth_state != 2)      /* else the last cog still falls */
            game->won = 1;
        return;
    }
    if (game->bed_message)
        return;
    game->bed_message = 1;
    play_sound(game, PS_SOUND_BED_NEEDS);
    if (!ps_levels[game->level].is_boss) {
        game->message = PS_MESSAGE_BED_NEEDS;
        game->message_timer = MESSAGE_TIME;
    }
}

static void move_player(ps_game *game)
{
    unsigned surroundings, touched;
    long target, step, saved;

    player_box(game);
    surroundings = touched_zones(game, 0);  /* what the seed floats in */
    if (game->grace)
        game->grace--;
    if (game->puffing)
        game->puffing--;

    /* sideways */
    target = 0;
    if (game->input_held & PS_KEY_LEFT)
        target -= V_SIDE;
    if (game->input_held & PS_KEY_RIGHT)
        target += V_SIDE;
    if (surroundings & PS_ZONE_LEFT)
        target -= V_DRAFT;
    if (surroundings & PS_ZONE_RIGHT)
        target += V_DRAFT;
    game->player_vx = ease(game->player_vx, target, EASE_3);

    /* up and down */
    target = V_FALL;
    step = EASE_2;
    if (game->input_held & PS_KEY_DOWN) {
        target = V_DIVE;
        step = EASE_4;
    } else if (surroundings & (PS_ZONE_STEAM | PS_ZONE_BED)) {
        if (surroundings & PS_ZONE_STEAM) {
            target = V_RISE;
            step = EASE_3;
        }
        /* steam and the bed refill puffs */
        if (++game->steam_clock >= REFILL_TIME) {
            game->steam_clock = 0;
            if (game->puffs < game->puffs_max)
                game->puffs++;
        }
    }
    game->player_vy = ease(game->player_vy, target, step);
    if ((game->input_pressed & PS_KEY_FIRE) && game->puffs) {
        game->puffs--;
        game->puffing = PUFF_TIME;
        game->player_vy = V_PUFF;
        play_sound(game, PS_SOUND_PUFF);
    }

    /* move in x, undo when it hits something solid */
    saved = game->player_x;
    game->player_x += game->player_vx;
    player_box(game);
    if (touched_zones(game, 0) & PS_ZONE_SOLID) {
        game->player_x = saved;
        game->player_vx = 0;
    }
    /* the same for y */
    saved = game->player_y;
    game->player_y += game->player_vy;
    player_box(game);
    touched = touched_zones(game, 0);
    if (touched & PS_ZONE_BED)
        touch_bed(game);
    if ((touched & PS_ZONE_THORN) && !game->grace)
        game->dead = 1;
    if (touched & PS_ZONE_SOLID) {
        game->player_y = saved;
        game->player_vy = 0;
        player_box(game);
    }

    /* resting on something? then roots start to grow */
    if (!(touched_zones(game, 1) & PS_ZONE_SOLID)) {
        game->settle = 0;
        return;
    }
    if (surroundings & (PS_ZONE_STEAM | PS_ZONE_BED))
        return;
    if (++game->settle >= SETTLE_TIME)
        game->dead = 1;
}

/* what the seed looks like in this frame */
static void choose_player_sprite(ps_game *game)
{
    game->clock++;
    /* blink while protected */
    game->player_visible =
        !(original_clock(game->grace * SPEED_SCALE) & 2);
    if (game->settle >= ROOT_TIME)
        game->player_sprite = SPRITE_ROOT;
    else if (game->input_held & PS_KEY_DOWN)
        game->player_sprite = SPRITE_FOLD;
    else if (game->puffing)
        game->player_sprite = SPRITE_SEED1;
    else if (game->player_vx >= V_LEAN)
        game->player_sprite = SPRITE_SEED_RIGHT;
    else if (game->player_vx <= -V_LEAN)
        game->player_sprite = SPRITE_SEED_LEFT;
    else if (original_clock(game->clock * SPEED_SCALE) & 16)
        game->player_sprite = SPRITE_SEED1;
    else
        game->player_sprite = SPRITE_SEED0;
}

static void enter_room(ps_game *game)
{
    const ps_level *level = &ps_levels[game->level];

    game->entry_x = game->player_x;
    game->entry_y = game->player_y;
    game->entry_vy = game->player_vy;
    player_box(game);
    if (game->room_number < PS_ROOMS_PER_LEVEL
            && !game->visited[game->room_number]) {
        game->visited[game->room_number] = 1;
        add_score(game, 50);
    }
    game->settle = 0;
    game->bed_message = 0;
    game->message = PS_MESSAGE_NONE;
    game->grace = GRACE_ROOM;
    load_room(game, level->rooms[game->room_number]);
}

/*
 * Leaving through an open side loads the next room. The walls have to
 * be checked for, because the edge is reached before they are: a closed
 * side, and the part of an open one above and below its doorway.
 */
static void check_exits(ps_game *game)
{
    if (game->dead)
        return;
    if (game->box_top >= DOOR_TOP && game->box_bottom < DOOR_END) {
        if (game->pixel_x < 3) {
            if (game->room_sides & 1) {
                game->room_number--;
                game->player_x = 362 * PS_ONE;
                enter_room(game);
                return;
            }
        } else if (game->pixel_x >= 368) {
            if (game->room_sides & 2) {
                game->room_number++;
                game->player_x = 6 * PS_ONE;
                enter_room(game);
                return;
            }
        }
    }
    if (game->pixel_y < 18) {
        if (game->room_sides & 4) {
            game->room_number -= ROOM_COLUMNS;
            game->player_y = 206 * PS_ONE;
            game->player_vy = V_RISE;
            enter_room(game);
        }
    } else if (game->pixel_y >= 214) {
        if (game->room_sides & 8) {
            game->room_number += ROOM_COLUMNS;
            game->player_y = 22 * PS_ONE;
            enter_room(game);
        }
    }
}

/* ---------------------------------------------------------------- */
/* Moving objects                                                    */
/* ---------------------------------------------------------------- */

static int half_x(const ps_object *object)
{
    return (int)(object->x >> PS_FRACTION_BITS) >> 1;
}

static int pixel_y(const ps_object *object)
{
    return (int)(object->y >> PS_FRACTION_BITS);
}

static void show(ps_object *object, int sprite)
{
    object->sprite = (unsigned char)sprite;
    object->visible = 1;
}

/* whether the object overlaps the seed's hit box */
static int touches_player(const ps_game *game, const ps_object *object)
{
    int x = half_x(object);
    int y = pixel_y(object);

    return x + 1 <= game->box_right
        && x + object->half_width - 1 >= game->box_left
        && y + 2 <= game->box_bottom
        && y + object->height - 2 >= game->box_top;
}

static void hurt(ps_game *game, const ps_object *object)
{
    if (touches_player(game, object) && !game->grace)
        game->dead = 1;
}

/* counts the light, and rewards it with two puffs */
static void gain_light(ps_game *game, int with_sound)
{
    game->mote_count++;
    if (with_sound)
        play_sound(game, game->mote_count == game->motes_needed
                   ? PS_SOUND_BED_READY : PS_SOUND_MOTE);
    game->puffs += 2;
    if (game->puffs > game->puffs_max)
        game->puffs = game->puffs_max;
    add_score(game, 100);
}

/* Beetles and spiders are 1/16 faster on hard. */
static long monster_speed(const ps_game *game, long speed)
{
    if (game->difficulty == 2)
        speed += speed / 16;
    return speed;
}

static void update_steam(ps_object *object)
{
    unsigned frame = (original_clock(object->age) >> 2) & 3;

    object->y -= UNITS(2);
    if (pixel_y(object) < object->limit_low)
        object->y = object->limit_high * PS_ONE;
    show(object, frame == 3 ? SPRITE_STEAM1 : SPRITE_STEAM0 + (int)frame);
}

static void update_mote(ps_game *game, ps_object *object)
{
    if (touches_player(game, object)) {
        object->type = PS_OBJECT_NONE;
        object->visible = 0;
        game->motes[object->mote_id % PS_MOTE_FLAGS] = 1;
        gain_light(game, 1);
        return;
    }
    show(object, (original_clock(object->age) & 8)
         ? SPRITE_MOTE1 : SPRITE_MOTE0);
}

static void update_beetle(ps_game *game, ps_object *object)
{
    long speed = monster_speed(game, UNITS(game->beetle_speed));
    int step = (original_clock(object->age) & 4) ? 1 : 0;

    if (object->direction) {
        object->x += speed;
        if (half_x(object) >= object->limit_high)
            object->direction = 0;
        show(object, SPRITE_BEETLE_RIGHT0 + step);
    } else {
        object->x -= speed;
        if (half_x(object) <= object->limit_low)
            object->direction = 1;
        show(object, SPRITE_BEETLE_LEFT0 + step);
    }
    hurt(game, object);
}

static void update_spider(ps_game *game, ps_object *object)
{
    long speed = monster_speed(game, UNITS(game->spider_speed));

    if (object->direction) {
        object->y += speed;
        if (pixel_y(object) >= object->limit_high)
            object->direction = 0;
    } else {
        object->y -= speed;
        if (pixel_y(object) <= object->limit_low)
            object->direction = 1;
    }
    show(object, (original_clock(object->age) & 8)
         ? SPRITE_SPIDER1 : SPRITE_SPIDER0);
    hurt(game, object);
}

/*
 * A drip swells for 60 frames of the original, then falls faster and
 * faster. Its speed counts quarter units per frame of the original,
 * from 4 to 28, and only whole units move it, as there.
 */
static void update_drip(ps_game *game, ps_object *object)
{
    unsigned clock = original_clock(object->age);

    if (object->speed == 0) {
        if (clock < 60) {
            show(object, clock < 30 ? SPRITE_DRIP0 : SPRITE_DRIP1);
            return;
        }
        object->speed = 4 * PS_ONE;
    }
    if (object->speed < 28 * PS_ONE)
        object->speed += SPEED_SCALE;
    object->y += UNITS(object->speed >> (PS_FRACTION_BITS + 2));
    if (pixel_y(object) >= object->limit_high) {
        object->y = object->limit_low * PS_ONE;
        object->speed = 0;
        object->age = 0;
        object->visible = 0;
        return;
    }
    show(object, SPRITE_DRIP2);
    hurt(game, object);
}

static void add_decal(ps_game *game, int picture, int x, int y)
{
    ps_decal *decal;

    if (game->decal_count >= PS_MAX_DECALS)
        return;
    decal = &game->decals[game->decal_count++];
    decal->picture = (unsigned char)picture;
    decal->x = (short)x;
    decal->y = (short)y;
}

/*
 * A cog turns until a moth is blown into it. Then it breaks in three:
 * the upper third becomes a part of the room, with the moth in it, and
 * the two lower thirds swing outwards and fall. In a boss level that is
 * the goal, and it makes the machine angrier.
 */
static void update_cog(ps_game *game, ps_object *object)
{
    const ps_level *level = &ps_levels[game->level];
    int x = (int)(object->x >> PS_FRACTION_BITS);
    int y = pixel_y(object);
    int moth_dx = game->moth_x - half_x(object);
    int moth_dy = game->moth_y - y;
    ps_object *other;

    if (game->moth_state != 1 || moth_dx < -11 || moth_dx > 15
            || moth_dy < -13 || moth_dy > 31) {
        show(object,
             SPRITE_COG0 + (int)((original_clock(object->age) >> 2) % 3));
        hurt(game, object);
        return;
    }
    game->moth_state = 2;
    add_decal(game, PIC_COG_TOP, x, y);
    /* the moth, done for, in the middle of that third */
    add_decal(game, PIC_MOTH, x + 4, y + 2);
    /* the cog becomes the left piece, and the right one is new */
    object->type = PS_OBJECT_HALF;
    object->direction = 0;
    object->speed = 0;
    object->limit_low = 0;
    show(object, 0);
    other = new_object(game, PS_OBJECT_HALF, x, y, object->half_width,
                       object->height);
    other->x = object->x;
    other->y = object->y;
    other->limit_low = -1;      /* it runs in this frame already */
    show(other, PIECE_ANGLES);
    play_sound(game, PS_SOUND_JAM);
    if (!level->is_boss)
        return;
    gain_light(game, 0);
    game->moth_rest = (unsigned char)(game->moth_rest * 2 + 1);
    if (level->anger && game->mote_count <= level->cogs_on_hard)
        run_room(game, level->anger[game->mote_count - 1], 1);
}

/*
 * A lower piece of a broken cog. It swings outwards for a moment, then
 * falls on the thorns or the bed, turning and drifting further out.
 * direction tells the side (0 left, 1 right), limit_low counts its
 * frames, and its sprite is the piece at an angle: ps_pieces has
 * PIECE_ANGLES of each side, 10 degrees apart.
 */
static void update_half(ps_game *game, ps_object *object)
{
    int side = object->direction ? 1 : 0;
    int turn;

    object->limit_low++;
    if (object->limit_low <= PIECE_SWING) {
        turn = object->limit_low * PIECE_SWING_ANGLES / PIECE_SWING;
    } else {
        long fall;

        object->speed += SPEED_SCALE;
        fall = UNITS(object->speed >> (PS_FRACTION_BITS + 2));
        object->y += fall;
        object->x += side ? fall / 4 : -(fall / 4);
        turn = PIECE_SWING_ANGLES
            + (object->limit_low - PIECE_SWING) / PIECE_TURN_FRAMES;
        if (turn > PIECE_ANGLES - 1)
            turn = PIECE_ANGLES - 1;
    }
    if (pixel_y(object) < PIECE_LANDS) {
        show(object, side * PIECE_ANGLES + turn);
        return;
    }
    add_decal(game, side ? PIC_COG_RIGHT : PIC_COG_LEFT,
              (int)(object->x >> PS_FRACTION_BITS), PIECE_LANDS);
    object->type = PS_OBJECT_NONE;
    object->visible = 0;
}

/* moves a coordinate towards a target by at most speed */
static long approach(long value, long target, long speed)
{
    return ease(value, target, speed);
}

/* clears the wreckage away: the room anew, but what moves in it stays */
static void clear_wreckage(ps_game *game)
{
    int index;

    game->moth_state = 0;
    game->zone_count = 0;
    game->decal_count = 0;
    /* a piece that is still in the air goes with the rest */
    for (index = 0; index < game->object_count; index++) {
        if (game->objects[index].type == PS_OBJECT_HALF) {
            game->objects[index].type = PS_OBJECT_NONE;
            game->objects[index].visible = 0;
        }
    }
    run_room(game, game->room, 0);
    game->room_serial++;
}

/*
 * The moth flies slowly towards the seed. A puff close to it blows it
 * away, and while the seed is protected it returns to its perch. In a
 * boss level, the first moth rises from the bed.
 */
static void update_moth(ps_game *game, ps_object *object)
{
    const ps_level *level = &ps_levels[game->level];
    unsigned clock = original_clock(object->age);
    int target_x, target_y;     /* x/2, y */
    long speed;

    if (game->moth_state == 2) {
        /* swallowed by a cog */
        if (!level->is_boss) {
            game->moth_state = 0;
            object->type = PS_OBJECT_NONE;
            object->visible = 0;
            return;
        }
        if (game->mote_count >= game->motes_needed) {
            /* the last one: let the cog fall, then clear up */
            object->visible = 0;
            object->speed++;
            if (object->speed < CRASH_TIME)
                return;
            play_sound(game, PS_SOUND_BED_READY);
            clear_wreckage(game);
            object->type = PS_OBJECT_NONE;
            return;
        }
        /* another one comes from its perch */
        game->moth_state = 0;
        object->x = object->limit_low * 2 * PS_ONE;
        object->y = object->limit_high * PS_ONE;
    } else {
        game->moth_state = 0;
        if (!game->has_player) {
            /* on the title it flies from edge to edge */
            speed = UNITS(1);
            target_x = object->direction ? 186 : 2;
            target_y = (clock & 32) ? 24 : 44;
            if (half_x(object) == target_x)
                object->direction = !object->direction;
        } else {
            target_x = object->limit_low;
            target_y = object->limit_high;
            speed = UNITS(3);
            if (!game->grace) {
                int dx, dy;

                target_x = game->box_left - 3;
                target_y = game->pixel_y;
                /* it rests one frame in 4, or less often */
                speed = UNITS(1) * game->moth_rest
                    / (game->moth_rest + 1);
                if (game->difficulty == 2)
                    speed += UNITS(1) / 16;
                dx = half_x(object) - target_x;
                dy = pixel_y(object) - target_y;
                if (game->puffing && dx >= -40 && dx < 40
                        && dy >= -48 && dy < 48) {
                    /* blown to the far corner */
                    game->moth_state = 1;
                    speed = UNITS(3);
                    target_x = dx >= 0 ? 176 : 8;
                    target_y = dy >= 0 ? 196 : 30;
                }
            }
        }
        object->x = approach(object->x, target_x * 2 * PS_ONE, speed);
        object->y = approach(object->y, target_y * PS_ONE, speed);
        /* it flutters up and down */
        if (!(clock & 8))
            object->y += UNITS(1);
        else if (pixel_y(object) >= 25)
            object->y -= UNITS(1);
    }
    show(object, (clock & 4) ? SPRITE_MOTH1 : SPRITE_MOTH0);
    game->moth_x = (short)half_x(object);
    game->moth_y = (short)pixel_y(object);
    hurt(game, object);
}

static void run_objects(ps_game *game)
{
    int index;

    /* a jammed cog can add objects: they run in the same frame */
    for (index = 0; index < game->object_count; index++) {
        ps_object *object = &game->objects[index];

        if (object->type == PS_OBJECT_NONE)
            continue;
        object->age += SPEED_SCALE;
        switch (object->type) {
        case PS_OBJECT_STEAM:
            update_steam(object);
            break;
        case PS_OBJECT_MOTE:
            update_mote(game, object);
            break;
        case PS_OBJECT_BEETLE:
            update_beetle(game, object);
            break;
        case PS_OBJECT_SPIDER:
            update_spider(game, object);
            break;
        case PS_OBJECT_DRIP:
            update_drip(game, object);
            break;
        case PS_OBJECT_COG:
            update_cog(game, object);
            break;
        case PS_OBJECT_MOTH:
            update_moth(game, object);
            break;
        case PS_OBJECT_HALF:
            update_half(game, object);
            break;
        default:
            break;
        }
    }
}

/* ---------------------------------------------------------------- */
/* The course of the game                                            */
/* ---------------------------------------------------------------- */

static void no_player(ps_game *game)
{
    /* nothing to collide with */
    game->has_player = 0;
    game->player_visible = 0;
    game->box_left = 255;
    game->box_right = 0;
    game->box_top = 255;
    game->box_bottom = 0;
    game->pixel_y = 0;
}

static void show_title(ps_game *game)
{
    game->mode = PS_MODE_TITLE;
    game->message = PS_MESSAGE_NONE;
    game->prompt = 0;
    game->select_prompt = 0;
    game->hide_objects = 0;
    game->bloom_stage = PS_BLOOM_NONE;
    game->plant_stage = PS_PLANT_NONE;
    game->player_soil = 0;
    game->mote_count = 0;
    game->dead = 0;
    game->level = 0;
    game->beetle_speed = 2;
    game->spider_speed = 1;
    game->motes[30] = 0;        /* the two motes beside the name */
    game->motes[31] = 0;
    game->puffs_max = difficulty_puffs[game->difficulty];
    no_player(game);
    load_room(game, ps_room_title);
    game->input_last = 0xFF;
    game->secret_step = 0;
    game->other_key = 0;
    play_sound(game, PS_SOUND_TITLE);
}

/* how many motes the rooms of a level hold on this difficulty */
static int count_motes(const ps_game *game, const ps_level *level)
{
    unsigned char found[PS_MOTE_FLAGS];
    int rooms = level->is_boss ? 1 : PS_ROOMS_PER_LEVEL;
    int index, count = 0;

    for (index = 0; index < PS_MOTE_FLAGS; index++)
        found[index] = 0;
    for (index = 0; index < rooms; index++) {
        const unsigned short *room = level->rooms[index];

        for (;;) {
            int command = *room++;

            if (command == C_END || command >= C_COMMAND_COUNT)
                break;
            if (command == C_ONLY && room[0] != game->difficulty)
                break;
            if (command == C_MOTE && !found[room[0] % PS_MOTE_FLAGS]) {
                found[room[0] % PS_MOTE_FLAGS] = 1;
                count++;
            }
            room += ps_command_arguments[command];
        }
    }
    return count;
}

static void start_level(ps_game *game)
{
    const ps_level *level = &ps_levels[game->level];
    int index;

    game->mode = PS_MODE_PLAY;
    game->message = PS_MESSAGE_NONE;
    game->prompt = 0;
    game->select_prompt = 0;
    game->hide_objects = 0;
    game->bloom_stage = PS_BLOOM_NONE;
    game->plant_stage = PS_PLANT_NONE;
    game->player_soil = 0;
    game->mote_count = 0;
    game->dead = 0;
    game->won = 0;
    game->puffs_max = difficulty_puffs[game->difficulty];
    game->puffs = game->puffs_max;
    game->moth_rest = 3;
    for (index = 0; index < PS_MOTE_FLAGS; index++)
        game->motes[index] = 0;
    for (index = 0; index < PS_ROOMS_PER_LEVEL; index++)
        game->visited[index] = 0;
    game->room_number = level->start_room;
    game->motes_needed = level->motes_needed;
    game->motes_in_level = (unsigned char)count_motes(game, level);
    game->beetle_speed = level->beetle_speed;
    game->spider_speed = level->spider_speed;
    if (level->is_boss && game->difficulty == 2)
        game->motes_needed = level->cogs_on_hard;
    play_sound(game, level->sound);
    game->has_player = 1;
    game->player_x = 60 * PS_ONE;
    game->player_y = 60 * PS_ONE;
    game->player_vx = 0;
    game->player_vy = 0;
    game->puffing = 0;
    game->steam_clock = 0;
    enter_room(game);
    choose_player_sprite(game);
}

static void new_game(ps_game *game, int level)
{
    game->level = (unsigned char)level;
    game->score = 0;
    game->lives = 4;
    start_level(game);
}

static void wait_for_fire(ps_game *game, int message, int after)
{
    game->mode = PS_MODE_WAIT;
    game->message = (unsigned char)message;
    game->prompt = 1;
    game->after_wait = (unsigned char)after;
    game->mode_timer = HOLD_TIME;
}

/* 8 3 8 with shift held down lets the keys 1 to 9 start at that level */
static int secret_keys_pressed(ps_game *game)
{
    if (game->secret_step == 3) {
        int level = game->other_key - '1';

        if (level >= 0 && level < ps_level_count) {
            new_game(game, level);
            return 1;
        }
        return 0;
    }
    if (!(game->input_held & PS_KEY_SHIFT)) {
        game->secret_step = 0;
        game->other_key = 0;
        return 0;
    }
    if (game->other_key == secret_keys[game->secret_step]) {
        game->other_key = 0;
        if (++game->secret_step == 3)
            game->select_prompt = 1;
    }
    return 0;
}

static void title_frame(ps_game *game)
{
    if (game->input_pressed & PS_KEY_ESCAPE) {
        game->quit = 1;
        return;
    }
    if (game->input_pressed & PS_KEY_FIRE) {
        new_game(game, 0);
        return;
    }
    if ((game->input_pressed & PS_KEY_LEFT) && game->difficulty > 0)
        game->difficulty--;
    if ((game->input_pressed & PS_KEY_RIGHT)
            && game->difficulty < PS_DIFFICULTIES - 1)
        game->difficulty++;
    game->puffs_max = difficulty_puffs[game->difficulty];
    if (secret_keys_pressed(game))
        return;
    run_objects(game);
}

/* The seed withers or takes root, then starts again at the entrance. */
static void lose_seed(ps_game *game)
{
    game->mode = PS_MODE_LOSING;
    game->mode_timer = LOSE_TIME;
    game->dead = 0;
    game->puffing = 0;
    game->lives--;
    play_sound(game, game->lives ? PS_SOUND_LOST : PS_SOUND_OVER);
}

static void losing_frame(ps_game *game)
{
    game->player_sprite = SPRITE_ROOT;
    game->player_visible =
        (original_clock(game->mode_timer * SPEED_SCALE) & 4) != 0;
    run_objects(game);
    if (--game->mode_timer > 0)
        return;
    game->dead = 0;
    game->player_x = game->entry_x;
    game->player_y = game->entry_y;
    game->player_vx = 0;
    game->player_vy = game->entry_vy;
    if (game->puffs < 3)
        game->puffs = 3;
    game->grace = GRACE_LOST;
    game->settle = 0;
    game->puffing = 0;
    player_box(game);
    if (game->lives == 0) {
        game->player_visible = 0;
        note_best_score(game);
        wait_for_fire(game, PS_MESSAGE_GAME_OVER, 0);
        return;
    }
    game->mode = PS_MODE_PLAY;
    choose_player_sprite(game);
}

/* the seed is planted: on to the next level, or the end of the game */
static void level_won(ps_game *game)
{
    int index;

    game->level++;
    if (game->level < ps_level_count) {
        add_score(game, 500);
        /* a seed back, but only for a level with all its motes found */
        if (game->lives < 4 && game->mote_count >= game->motes_in_level)
            game->lives++;
        game->plant_phrase = PS_SOUND_ROOTED;
    } else {
        add_score(game, 1000);
        for (index = 0; index < game->lives; index++)
            add_score(game, 250);
        note_best_score(game);
        game->plant_phrase = PS_SOUND_WON;
    }
    /* a spark for each mote found; a boss level has none to find */
    game->spark_places = 0;
    for (index = 0; index < PS_SPARK_PLACES; index++)
        if (ps_levels[game->level - 1].is_boss || game->motes[index])
            game->spark_places |= 1UL << index;
    game->mode = PS_MODE_PLANT;
    game->plant_stage = PS_PLANT_GLIDE;
    game->message = PS_MESSAGE_NONE;
    game->hide_objects = 1;     /* the creatures leave */
    game->player_visible = 1;
    /* The seed's foot is in the soil from the moment it lands. Were it
       hidden only when the seed starts to sink, it would vanish at a
       stroke then. */
    game->player_soil = PS_SPARK_GROUND;
    game->player_vx = 0;
    game->player_vy = 0;
}

/* how long a step of the ring is, in units of time */
static int plant_step_units(int stage, int steps_left)
{
    int from_middle = steps_left - SPARK_TURN_STEPS / 2;

    if (stage == PS_PLANT_CLOSE)
        return SPARK_CLOSE_UNITS;
    if (from_middle < 0)
        from_middle = -from_middle;
    return from_middle / 8 + 1;
}

/* the frames until the sparks have closed and faded */
static int plant_frames_left(const ps_game *game)
{
    long units = 0;
    int steps;

    for (steps = game->plant_steps; steps > 0; steps--)
        units += plant_step_units(game->plant_stage, steps);
    if (game->plant_stage == PS_PLANT_TURN)
        units += SPARK_CLOSE_STEPS * SPARK_CLOSE_UNITS;
    return (int)((units * 256 - game->plant_clock) / PLANT_PACE)
        + SPARK_FADE_FRAMES;
}

static void start_bloom(ps_game *game)
{
    game->plant_stage = PS_PLANT_NONE;
    game->player_visible = 0;
    game->player_soil = 0;
    /* said after the last chime, without cutting it short */
    play_sound(game, game->plant_phrase | PS_SOUND_AFTER);
    game->mode = PS_MODE_BLOOM;
    game->mode_timer = 0;
    game->bloom_stage = PS_BLOOM_BUD;
    game->bloom_rows = 2;
}

/*
 * The seed is planted. It glides to the middle of the bed; a ring of
 * sparks, one for each mote, spirals out of it and turns; the ring
 * draws together while the seed sinks into the soil; the sparks fade.
 * The mote's chime sounds, one after the other, while the ring is out.
 */
static void plant_frame(ps_game *game)
{
    long target = (long)(game->bed_column * 8 + PLANT_SEED_LEFT) << 8;
    long progress;
    int total, units;

    switch (game->plant_stage) {
    case PS_PLANT_GLIDE:
        if (game->player_x < target - PLANT_GLIDE) {
            game->player_x += PLANT_GLIDE;
            return;
        }
        if (game->player_x > target + PLANT_GLIDE) {
            game->player_x -= PLANT_GLIDE;
            return;
        }
        game->player_x = target;
        game->plant_y = game->player_y;
        game->plant_stage = PS_PLANT_TURN;
        game->plant_steps = SPARK_TURN_STEPS;
        game->plant_clock = 0;
        game->spark_radius = 0;
        game->spark_angle = 0;
        game->spark_shape = 2;
        game->chime_wait = 0;
        return;
    case PS_PLANT_TURN:
    case PS_PLANT_CLOSE:
        /* a chime only if the sparks last for as long as it sounds */
        if (--game->chime_wait <= 0
                && plant_frames_left(game) >= CHIME_FRAMES) {
            play_sound(game, PS_SOUND_MOTE | PS_SOUND_AFTER);
            game->chime_wait = CHIME_FRAMES;
        }
        game->plant_clock += PLANT_PACE;
        for (;;) {
            units = plant_step_units(game->plant_stage, game->plant_steps);
            if (game->plant_clock < units * 256L)
                break;
            game->plant_clock -= units * 256L;
            if (--game->plant_steps > 0)
                continue;
            if (game->plant_stage == PS_PLANT_TURN) {
                game->plant_stage = PS_PLANT_CLOSE;
                game->plant_steps = SPARK_CLOSE_STEPS;
                continue;
            }
            /* the sparks have met and the seed is in the soil */
            game->spark_radius = 0;
            game->player_visible = 0;
            game->plant_stage = PS_PLANT_FADE;
            game->plant_timer = 0;
            game->spark_shape = PS_SPARK_SHAPES - 1;
            return;
        }
        /* steps done in this stage, 256 to a step */
        total = game->plant_stage == PS_PLANT_TURN
            ? SPARK_TURN_STEPS : SPARK_CLOSE_STEPS;
        progress = (total - game->plant_steps) * 256L
            + game->plant_clock / units;
        if (game->plant_stage == PS_PLANT_TURN) {
            game->spark_angle =
                (unsigned short)(progress % PS_SPARK_TURN);
            game->spark_radius = progress * SPARK_GROW;
            if (game->spark_radius > PS_SPARK_RING * 256L)
                game->spark_radius = PS_SPARK_RING * 256L;
        } else {
            game->spark_angle = (unsigned short)(
                (SPARK_TURN_STEPS * 256L + progress) % PS_SPARK_TURN);
            game->spark_radius =
                PS_SPARK_RING * 256L - progress * SPARK_GROW;
            /* the seed sinks so that the soil has just covered it
               when the sparks meet, at the same spot */
            game->player_y = game->plant_y
                + ((long)PS_SPARK_GROUND * 256 - game->plant_y) * progress
                / (SPARK_CLOSE_STEPS * 256L);
        }
        /* the sparks grow as the ring opens and shrink as it draws
           together: a size for each third of its radius */
        game->spark_shape = (unsigned char)(
            2 - game->spark_radius / (PS_SPARK_RING * 256L / 3 + 1));
        return;
    case PS_PLANT_FADE:
        if (++game->plant_timer > SPARK_FADE_FRAMES)
            start_bloom(game);
        return;
    default:
        start_bloom(game);
        return;
    }
}

/* A plant rises from the bed, then its flower opens. */
static void bloom_frame(ps_game *game)
{
    game->mode_timer++;
    if (game->mode_timer <= BLOOM_RISE_TIME) {
        game->bloom_rows =
            (short)(2 + game->mode_timer * 48 / BLOOM_RISE_TIME);
        return;
    }
    if (game->mode_timer <= BLOOM_RISE_TIME + BLOOM_OPEN_TIME) {
        game->bloom_stage = PS_BLOOM_OPENING;
        return;
    }
    game->bloom_stage = PS_BLOOM_OPEN;
    if (game->level < ps_level_count) {
        game->message_level = game->level;
        wait_for_fire(game, PS_MESSAGE_ROOTED, 1);
    } else {
        wait_for_fire(game, PS_MESSAGE_WON, 0);
    }
}

static void wait_frame(ps_game *game)
{
    if (game->mode_timer > 0) {
        if (--game->mode_timer == 0)
            game->input_last = 0xFF;
        return;
    }
    if (!(game->input_pressed & (PS_KEY_FIRE | PS_KEY_ESCAPE)))
        return;
    if (game->after_wait == 1 && !(game->input_pressed & PS_KEY_ESCAPE)) {
        start_level(game);
        return;
    }
    note_best_score(game);
    show_title(game);
}

static void play_frame(ps_game *game)
{
    if (game->input_pressed & PS_KEY_ESCAPE) {
        show_title(game);
        return;
    }
    if (game->input_pressed & PS_KEY_PAUSE) {
        game->mode = PS_MODE_PAUSED;
        game->message = PS_MESSAGE_PAUSED;
        return;
    }
    if (game->message == PS_MESSAGE_BED_NEEDS
            && --game->message_timer <= 0)
        game->message = PS_MESSAGE_NONE;
    move_player(game);
    check_exits(game);
    run_objects(game);
    if (game->dead) {
        lose_seed(game);
        return;
    }
    if (game->won) {
        level_won(game);
        return;
    }
    choose_player_sprite(game);
}

static void paused_frame(ps_game *game)
{
    if (game->input_pressed & PS_KEY_ESCAPE) {
        show_title(game);
        return;
    }
    if (!(game->input_pressed & (PS_KEY_PAUSE | PS_KEY_FIRE)))
        return;
    game->input_pressed = 0;
    game->mode = PS_MODE_PLAY;
    game->message = PS_MESSAGE_NONE;
}

void ps_start(ps_game *game)
{
    unsigned char *bytes = (unsigned char *)game;
    unsigned long index;

    for (index = 0; index < sizeof *game; index++)
        bytes[index] = 0;
    game->difficulty = 1;
    show_title(game);
}

void ps_frame(ps_game *game, unsigned keys_held, int digit)
{
    game->sound_count = 0;
    game->frame_count++;
    /* up works like fire */
    if (keys_held & PS_KEY_UP)
        keys_held |= PS_KEY_FIRE;
    game->input_held = (unsigned char)keys_held;
    game->input_pressed = (unsigned char)(keys_held & ~game->input_last);
    game->input_last = (unsigned char)keys_held;
    if (digit)
        game->other_key = (unsigned char)digit;

    switch (game->mode) {
    case PS_MODE_TITLE:
        title_frame(game);
        break;
    case PS_MODE_PLAY:
        play_frame(game);
        break;
    case PS_MODE_LOSING:
        losing_frame(game);
        break;
    case PS_MODE_PAUSED:
        paused_frame(game);
        break;
    case PS_MODE_PLANT:
        plant_frame(game);
        break;
    case PS_MODE_BLOOM:
        bloom_frame(game);
        break;
    case PS_MODE_WAIT:
        wait_frame(game);
        break;
    default:
        break;
    }
}

void ps_start_level_at(ps_game *game, int level)
{
    new_game(game, level);
}

void ps_place(ps_game *game, int room, int x, int y)
{
    game->player_x = x * PS_ONE;
    game->player_y = y * PS_ONE;
    game->player_vx = 0;
    game->player_vy = 0;
    if (room >= 0) {
        game->room_number = (unsigned char)room;
        enter_room(game);
    }
    player_box(game);
}
