/*
 * Puffseed - the picture of the game, portable like the core.
 *
 * ps_render draws the state of a game into a bitmap of 512x342 pixels
 * and lists the rectangles that changed. The Macintosh layer copies
 * those to the screen; the tests look at the bitmap itself.
 *
 * The bitmap is made of 16 bit words, 32 to a row. The top bit of a
 * word is its leftmost pixel and a bit of 1 is black, so on a
 * Macintosh the words are the screen's own memory layout.
 */

#ifndef PUFFSEED_RENDER_H
#define PUFFSEED_RENDER_H

#include "puffseed.h"

#define PS_VERSION_TEXT "V0.2.2A"

#define PS_SCREEN_WIDTH 512
#define PS_SCREEN_HEIGHT 342
#define PS_ROW_WORDS 32
#define PS_SCREEN_WORDS (PS_ROW_WORDS * PS_SCREEN_HEIGHT)
#define PS_HUD_HEIGHT 28        /* the room is drawn below it */

#define PS_MAX_DIRTY 72
#define PS_MAX_DRAWN 32
#define PS_MAX_LAMPS 6          /* in a room; more stay still */
#define PS_MAX_VENTS 6
#define PS_FLAME_SHAPES 6
#define PS_PIECE_ANGLES 8       /* pictures of each piece of a cog */
#define PS_SPIKE_SHAPES 4       /* heights of a spike, by its column */
#define PS_MAX_DRAFTS 4
#define PS_SKY_STARS 5          /* large stars in the sky's tile */
#define PS_MAX_STARS 60         /* of them on the screen */

/* A sprite or picture: rows of pairs of words, mask then data. */
typedef struct {
    short width;                /* in words */
    short height;
    const unsigned short *rows;
} ps_art;

extern const ps_art ps_sprites[];       /* by SPRITE_... */
extern const ps_art ps_pictures[];      /* by PIC_... */
extern const ps_art ps_flames[];        /* PS_FLAME_SHAPES of them */
extern const ps_art ps_spikes[];        /* standing, then hanging */
extern const ps_art ps_sparks[];        /* PS_SPARK_SHAPES of them */
extern const ps_art ps_pieces[];        /* a broken cog's lower pieces:
                                           left then right, by angle */
extern const short ps_piece_origin[2][2];   /* of their frames, in pixels
                                               from the cog's corner */
extern const ps_art ps_vent_front;      /* the near side of a vent */
extern const unsigned char ps_sky_stars[][2];   /* PS_SKY_STARS of them */
extern const unsigned short *const ps_tiles[];  /* 8 words x 112 rows */
extern const unsigned short ps_patterns[][16];
extern const unsigned char ps_font_small[64][8];
extern const unsigned short ps_font_large[64][16];

#define PS_TILE_WORDS 8
#define PS_TILE_HEIGHT 112

/* Pixels; right and bottom are outside. */
typedef struct {
    short left;
    short top;
    short right;
    short bottom;
} ps_rect;

/* A lantern of the room: where it is and which flame it shows. */
typedef struct {
    short left;
    short top;
    unsigned char shape;
} ps_lamp;

typedef struct {
    unsigned short background[PS_SCREEN_WORDS];     /* without sprites */
    unsigned short work[PS_SCREEN_WORDS];           /* what is shown */
    /* what changed in the last ps_render; copy these to the screen */
    short dirty_count;
    ps_rect dirty[PS_MAX_DIRTY];
    /* private: what the bitmap shows now */
    short drawn_count;
    ps_rect drawn[PS_MAX_DRAWN];
    unsigned char is_fresh;     /* nothing was drawn yet */
    unsigned short room_serial;
    short decal_count;
    short lamp_count;
    ps_lamp lamps[PS_MAX_LAMPS];
    short vent_count;
    ps_rect vents[PS_MAX_VENTS];
    short draft_count;
    ps_rect drafts[PS_MAX_DRAFTS];
    unsigned char draft_to_left[PS_MAX_DRAFTS];
    unsigned char has_sky;      /* the room's backdrop is the night sky */
    unsigned char twinkle_size; /* 0: no star is larger than it was */
    short twinkle_star;         /* the one that is, of stars[] */
    short twinkle_asked;        /* the one chosen; it may be covered */
    short star_count;           /* large stars with nothing on them */
    short stars[PS_MAX_STARS][2];   /* their middles */
    /* the guides for changing rooms, see ps_show_guides */
    unsigned char guides_wanted;
    unsigned char guides_drawn;
    unsigned char guide_level;  /* of the room that is shown */
    unsigned char guide_room;
    unsigned char hud[8];
    unsigned short hud_score;
    unsigned char title_difficulty;
    unsigned char title_select;
    unsigned short title_best;
} ps_screen;

void ps_screen_start(ps_screen *screen);
void ps_render(ps_screen *screen, const ps_game *game);

/*
 * Guides for whoever changes the rooms: rulers along the bottom, in
 * columns, and along the right side, in rows, as core/rooms.c counts
 * them, and the level and the room's number in the corner between
 * them. The next ps_render draws the room anew, with or without them.
 */
void ps_show_guides(ps_screen *screen, int shown);

#endif
