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

#define PS_VERSION_TEXT "V0.2.0"

#define PS_SCREEN_WIDTH 512
#define PS_SCREEN_HEIGHT 342
#define PS_ROW_WORDS 32
#define PS_SCREEN_WORDS (PS_ROW_WORDS * PS_SCREEN_HEIGHT)
#define PS_HUD_HEIGHT 28        /* the room is drawn below it */

#define PS_MAX_DIRTY 72
#define PS_MAX_DRAWN 32

/* A sprite or picture: rows of pairs of words, mask then data. */
typedef struct {
    short width;                /* in words */
    short height;
    const unsigned short *rows;
} ps_art;

extern const ps_art ps_sprites[];       /* by SPRITE_... */
extern const ps_art ps_pictures[];      /* by PIC_... */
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
    unsigned char hud[8];
    unsigned short hud_score;
    unsigned char title_difficulty;
    unsigned char title_select;
    unsigned short title_best;
} ps_screen;

void ps_screen_start(ps_screen *screen);
void ps_render(ps_screen *screen, const ps_game *game);

#endif
