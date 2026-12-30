/*
 * Puffseed - the portable game core.
 *
 * The rules of the game: movement, collisions, rooms, creatures and
 * scoring. Nothing here knows about the Macintosh, and there is no
 * floating point. The same code is compiled on the development
 * computer for the tests.
 *
 * Coordinates are those of the original game for the Minimal 64x4: a
 * room is 400 units wide and its rows run from 16 to 239. The picture
 * of a room is the renderer's business (render.c), which maps these
 * units to the 512x342 screen.
 *
 * The game runs at 30 frames a second, the original at about 41.5.
 * Speeds, accelerations and durations are converted, see game.c.
 */

#ifndef PUFFSEED_H
#define PUFFSEED_H

/* Positions and speeds are fixed point numbers with 8 fraction bits. */
#define PS_FRACTION_BITS 8
#define PS_ONE 256L

/* Keys held, as passed to ps_frame. */
enum {
    PS_KEY_UP = 1,
    PS_KEY_DOWN = 2,
    PS_KEY_LEFT = 4,
    PS_KEY_RIGHT = 8,
    PS_KEY_FIRE = 16,
    PS_KEY_PAUSE = 32,
    PS_KEY_ESCAPE = 64,
    PS_KEY_SHIFT = 128
};

/* Zone types, bit masks. */
enum {
    PS_ZONE_SOLID = 1,
    PS_ZONE_THORN = 2,
    PS_ZONE_STEAM = 4,
    PS_ZONE_LEFT = 8,           /* a draft that blows to the left */
    PS_ZONE_RIGHT = 16,
    PS_ZONE_BED = 32
};

/*
 * Room commands. A room is a list of commands, each followed by its
 * arguments. Every place and size is in units: x from the left edge,
 * 0 to 399, y from 16 to 239. core/rooms.c describes every argument.
 */
#define PS_COLUMN 8     /* units: a spike, a brick of a wall, a thread */
enum {
    C_END,
    C_BACK,         /* tile */
    C_EDGES,        /* open sides: 1 left, 2 right, 4 up, 8 down */
    C_BLOCK,        /* pattern, x, y, width, height (solid) */
    C_FILL,         /* pattern, x, y, width, height (scenery) */
    C_PIC,          /* picture, x, y */
    C_THORN,        /* x, y, width */
    C_HANG,         /* x, y, width */
    C_STEAM,        /* x, top y, base y */
    C_DRAFT,        /* 8 left or 16 right, x, y, width, height */
    C_MOTE,         /* id, x, y */
    C_BEETLE,       /* left x, right x, y */
    C_SPIDER,       /* x, top y, bottom y */
    C_DRIP,         /* x, top y, bottom y */
    C_COG,          /* x, y */
    C_BED,          /* x, y */
    C_MOTH,         /* x, y of its perch */
    C_ONLY,         /* difficulty: what follows is only for this one */
    C_COMMAND_COUNT
};

enum {
    TILE_PANE, TILE_BRICK, TILE_SKY, TILE_PIPE, TILE_CLOCK, TILE_CHART,
    TILE_COUNT
};

enum {
    PIC_FERN, PIC_CAN, PIC_LAMP, PIC_MOON, PIC_WEB, PIC_VINE, PIC_LOGO,
    PIC_BED, PIC_SCOPE,
    /* not for rooms: drawn by commands or by the game */
    PIC_VENT, PIC_BUD, PIC_OPENING, PIC_BLOOM,
    PIC_COG_TOP, PIC_COG_LEFT, PIC_COG_RIGHT, PIC_MOTH,
    PIC_COUNT
};

enum {
    PATTERN_PLANKS, PATTERN_BRICKS, PATTERN_SOIL, PATTERN_BLACK,
    PATTERN_WHITE, PATTERN_DRAFT, PATTERN_CHAIN, PATTERN_IRON,
    PATTERN_COUNT
};

/* Object types. */
enum {
    PS_OBJECT_NONE,
    PS_OBJECT_STEAM,
    PS_OBJECT_MOTE,
    PS_OBJECT_BEETLE,
    PS_OBJECT_SPIDER,
    PS_OBJECT_DRIP,
    PS_OBJECT_COG,
    PS_OBJECT_MOTH,
    PS_OBJECT_HALF      /* a falling lower piece of a broken cog; its
                           sprite is a number of ps_pieces */
};

/* Sprites: what an object or the seed looks like in this frame. */
enum {
    SPRITE_SEED0, SPRITE_SEED1, SPRITE_SEED_LEFT, SPRITE_SEED_RIGHT,
    SPRITE_FOLD, SPRITE_ROOT,
    SPRITE_STEAM0, SPRITE_STEAM1, SPRITE_STEAM2,
    SPRITE_MOTE0, SPRITE_MOTE1,
    SPRITE_BEETLE_RIGHT0, SPRITE_BEETLE_RIGHT1,
    SPRITE_BEETLE_LEFT0, SPRITE_BEETLE_LEFT1,
    SPRITE_SPIDER0, SPRITE_SPIDER1,
    SPRITE_DRIP0, SPRITE_DRIP1, SPRITE_DRIP2,
    SPRITE_COG0, SPRITE_COG1, SPRITE_COG2,
    SPRITE_MOTH0, SPRITE_MOTH1,
    SPRITE_COUNT
};

/* Sounds, in the order of their priority: a lower number wins. */
enum {
    PS_SOUND_NONE,
    PS_SOUND_TITLE,
    PS_SOUND_LEVEL1,    /* the levels follow each other */
    PS_SOUND_LEVEL2,
    PS_SOUND_LEVEL3,
    PS_SOUND_LEVEL4,
    PS_SOUND_LEVEL5,
    PS_SOUND_ROOTED,
    PS_SOUND_OVER,
    PS_SOUND_WON,
    PS_SOUND_BED_READY,
    PS_SOUND_BED_NEEDS,
    PS_SOUND_LOST,
    PS_SOUND_JAM,
    PS_SOUND_PUFF,
    PS_SOUND_MOTE,
    PS_SOUND_COUNT
};

/* What the game is doing. */
enum {
    PS_MODE_TITLE,
    PS_MODE_PLAY,
    PS_MODE_LOSING,     /* the seed withers, then starts again */
    PS_MODE_PAUSED,
    PS_MODE_PLANT,      /* the seed is planted: sparks, then it sinks */
    PS_MODE_BLOOM,      /* a plant grows from the bed */
    PS_MODE_WAIT        /* a message, until fire or escape */
};

/* Messages shown in the middle of the room. */
enum {
    PS_MESSAGE_NONE,
    PS_MESSAGE_BED_NEEDS,
    PS_MESSAGE_PAUSED,
    PS_MESSAGE_GAME_OVER,
    PS_MESSAGE_ROOTED,  /* with the name of the next level */
    PS_MESSAGE_WON
};

/* Stages of the plant that grows when a level is won. */
enum { PS_BLOOM_NONE, PS_BLOOM_BUD, PS_BLOOM_OPENING, PS_BLOOM_OPEN };

/* how the seed is planted, stage by stage */
enum {
    PS_PLANT_NONE,
    PS_PLANT_GLIDE,     /* the seed moves to the middle of the bed */
    PS_PLANT_TURN,      /* a ring of sparks spirals out and turns */
    PS_PLANT_CLOSE,     /* the ring draws together, the seed sinks */
    PS_PLANT_FADE       /* the sparks fade where they met */
};

/*
 * The ring has a place for each mote of a level, evenly spaced. One
 * step of the ring is a 32nd of a turn; its angle counts 256 to a step.
 */
#define PS_SPARK_PLACES 18
#define PS_SPARK_TURN (32 * 256)
#define PS_SPARK_SHAPES 4       /* three sizes, then the one that fades */
#define PS_SPARK_Y 200          /* the middle of the ring, in units */
#define PS_SPARK_RING 30        /* its widest radius */
/* the surface of the soil in a bed, 5 units below its top: the seed
   goes in here, the ring closes here, the plant comes out here */
#define PS_SPARK_GROUND 209

/* a sound with this bit waits for what is playing instead of cutting it */
#define PS_SOUND_AFTER 0x80

#define PS_MAX_OBJECTS 16
#define PS_MAX_ZONES 64
#define PS_MAX_DECALS 16
#define PS_MAX_SOUNDS 4
#define PS_MOTE_FLAGS 32
#define PS_ROOMS_PER_LEVEL 12
#define PS_DIFFICULTIES 3
#define PS_PLOT_TOP 145         /* top of the plant's plot above a bed */

typedef struct {
    unsigned char type;         /* PS_OBJECT_... */
    unsigned char sprite;       /* SPRITE_..., valid when visible */
    unsigned char visible;
    unsigned char direction;    /* beetle, spider, title moth: 1 or 0 */
    unsigned char mote_id;
    short half_width;           /* hit size: width in half units */
    short height;
    short limit_low;            /* beetle: x in half units; spider, drip: y */
    short limit_high;
    long x;                     /* fixed point */
    long y;
    long speed;                 /* drip and half cog: see game.c */
    long age;                   /* in frames of the original, fixed */
} ps_object;

typedef struct {
    unsigned char type;         /* PS_ZONE_... bits */
    short left;                 /* x in half units */
    short right;
    short top;
    short bottom;
} ps_zone;

/* A picture that became part of the room, such as a broken cog. */
typedef struct {
    unsigned char picture;
    short x;
    short y;
} ps_decal;

typedef struct {
    const char *name;           /* "THE GREENHOUSE" */
    const unsigned short *const *rooms; /* PS_ROOMS_PER_LEVEL, or 1 */
    unsigned char start_room;
    unsigned char motes_needed;
    unsigned char beetle_speed; /* units per frame of the original */
    unsigned char spider_speed;
    unsigned char is_boss;      /* one room; breaking cogs is the goal */
    unsigned char cogs_on_hard; /* boss: motes_needed on hard */
    const unsigned short *const *anger; /* boss: added per broken cog */
    unsigned char sound;        /* its announcement */
} ps_level;

extern const ps_level ps_levels[];
extern const int ps_level_count;
extern const unsigned short ps_room_title[];
extern const unsigned char ps_command_arguments[C_COMMAND_COUNT];

/* The commands that draw one side of a room: 0 left, 1 right, 2 top,
   3 bottom; open or closed. */
const unsigned short *ps_edge_commands(int side, int is_open);

typedef struct {
    /* what the game is doing */
    unsigned long frame_count;  /* all frames since the start, any mode */
    unsigned char mode;
    unsigned char quit;         /* escape on the title: leave the game */
    short mode_timer;
    unsigned char after_wait;   /* 0 title, 1 next level */
    unsigned char message;
    unsigned char message_level;    /* PS_MESSAGE_ROOTED: next level */
    unsigned char prompt;       /* "space or fire" is shown */
    unsigned char select_prompt;    /* title: "select level" is shown */
    short message_timer;

    /* the game */
    unsigned char level;
    unsigned char difficulty;   /* 0 easy, 1 normal, 2 hard */
    unsigned char lives;
    unsigned char puffs;
    unsigned char puffs_max;
    unsigned char mote_count;
    unsigned char motes_needed;
    unsigned char motes_in_level;   /* finding them all earns a seed */
    unsigned char beetle_speed;
    unsigned char spider_speed;
    unsigned short score;
    unsigned short best_score[PS_DIFFICULTIES];
    unsigned char motes[PS_MOTE_FLAGS];     /* 1 = collected */
    unsigned char visited[PS_ROOMS_PER_LEVEL];

    /* the room */
    unsigned char room_number;
    unsigned char room_sides;   /* open sides, from C_EDGES */
    unsigned char bed_column;
    unsigned char hide_objects; /* the creatures left: the plant grows */
    const unsigned short *room;
    unsigned short room_serial; /* changes when the room is drawn anew */
    short zone_count;
    ps_zone zones[PS_MAX_ZONES];
    short object_count;
    ps_object objects[PS_MAX_OBJECTS];
    short decal_count;
    ps_decal decals[PS_MAX_DECALS];

    /* the seed */
    long player_x;              /* fixed point */
    long player_y;
    long player_vx;
    long player_vy;
    short pixel_x;
    short pixel_y;
    short box_left;             /* hit box: x in half units */
    short box_right;
    short box_top;
    short box_bottom;
    unsigned char has_player;   /* 0 on the title */
    unsigned char player_visible;
    unsigned char player_sprite;
    unsigned char dead;
    unsigned char won;
    short grace;                /* frames of protection left */
    short settle;               /* frames resting on a surface */
    short puffing;
    short steam_clock;
    unsigned short clock;       /* frames the seed was drawn */
    unsigned char bed_message;
    long entry_x;
    long entry_y;
    long entry_vy;

    /* moths */
    unsigned char moth_rest;    /* moths rest when these clock bits are 0 */
    unsigned char moth_state;   /* 1 blown away, 2 has jammed a cog */
    short moth_x;               /* x/2 */
    short moth_y;

    /* the plant at the end of a level */
    unsigned char bloom_stage;
    short bloom_rows;

    /* the planting before it */
    unsigned char plant_stage;
    unsigned char plant_phrase;     /* said when the plant rises */
    unsigned char spark_shape;      /* 0 the largest, smaller as they close */
    unsigned char player_soil;      /* the seed is hidden from this y on */
    short plant_steps;              /* steps left of the stage */
    short plant_timer;
    short chime_wait;               /* frames until the next chime */
    long plant_clock;               /* of the step, 256 to a unit of time */
    long plant_y;                   /* the seed's, before it sinks */
    long spark_radius;              /* fixed point, in units */
    unsigned short spark_angle;     /* 0 to PS_SPARK_TURN - 1 */
    unsigned long spark_places;     /* bit n: mote n has a spark */

    /* input */
    unsigned char input_held;
    unsigned char input_last;
    unsigned char input_pressed;
    unsigned char secret_step;
    unsigned char other_key;    /* the last digit typed on the title */

    /* sounds that started in this frame */
    unsigned char sound_count;
    unsigned char sounds[PS_MAX_SOUNDS];
} ps_game;

/* Start the program: clears everything and shows the title. */
void ps_start(ps_game *game);

/*
 * Advance the game by one frame of 1/30 second. keys_held are PS_KEY_
 * bits; a key pressed and released since the last frame has to be in
 * it once. digit is '0' to '9' when that key was pressed since the last
 * frame, else 0.
 */
void ps_frame(ps_game *game, unsigned keys_held, int digit);

/* For tests: start a level directly, as the secret keys do. */
void ps_start_level_at(ps_game *game, int level);

/* For tests: move the seed, and to another room if room is not -1. */
void ps_place(ps_game *game, int room, int x, int y);

#endif
