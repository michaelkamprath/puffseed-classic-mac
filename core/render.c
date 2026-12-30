/*
 * Puffseed - the picture of the game. See render.h.
 *
 * A room's coordinates are the units of the original game: 400 wide,
 * rows 16 to 239. One unit is 1.28 pixels wide and 1.4 pixels high, so
 * the room fills 512 x 314 pixels below a status line of 28.
 *
 * Nothing flickers and nothing is left behind, because the screen only
 * ever gets finished pixels: each frame the areas of the old sprites
 * are restored in "work" from "background", the sprites are drawn into
 * "work", and the areas that changed are listed for the caller.
 */

#include <stddef.h>

#include "render.h"

#define SMALL 0
#define LARGE 1
#define SMALL_WIDTH 6
#define SMALL_HEIGHT 8
#define LARGE_WIDTH 12
#define LARGE_HEIGHT 16

/* ---------------------------------------------------------------- */
/* Units to pixels                                                   */
/* ---------------------------------------------------------------- */

/* fixed point units to pixels: times 1.28 */
static int fixed_x(long x)
{
    return (int)((x * 5243L) >> 20);
}

/* times 1.4, below the status line; the room starts at row 16 */
static int fixed_y(long y)
{
    return PS_HUD_HEIGHT + (int)(((y - 16 * PS_ONE) * 5735L) >> 20);
}

static int unit_x(int x)
{
    return fixed_x((long)x * PS_ONE);
}

static int unit_y(int y)
{
    return fixed_y((long)y * PS_ONE);
}

/* ---------------------------------------------------------------- */
/* Drawing into a bitmap                                             */
/* ---------------------------------------------------------------- */

static void clip(ps_rect *rect)
{
    if (rect->left < 0)
        rect->left = 0;
    if (rect->top < 0)
        rect->top = 0;
    if (rect->right > PS_SCREEN_WIDTH)
        rect->right = PS_SCREEN_WIDTH;
    if (rect->bottom > PS_SCREEN_HEIGHT)
        rect->bottom = PS_SCREEN_HEIGHT;
}

/* Fills a rectangle with a pattern of 16 x 16, aligned to the screen. */
static void fill(unsigned short *bitmap, ps_rect rect,
                 const unsigned short *pattern)
{
    int first, last, y, word;
    unsigned short first_mask, last_mask;

    clip(&rect);
    if (rect.left >= rect.right || rect.top >= rect.bottom)
        return;
    first = rect.left >> 4;
    last = (rect.right - 1) >> 4;
    first_mask = (unsigned short)(0xFFFFu >> (rect.left & 15));
    last_mask = (unsigned short)(0xFFFFu << (15 - ((rect.right - 1) & 15)));
    for (y = rect.top; y < rect.bottom; y++) {
        unsigned short *row = bitmap + y * PS_ROW_WORDS;
        unsigned short ink = pattern[y & 15];

        if (first == last) {
            unsigned short mask = first_mask & last_mask;

            row[first] = (unsigned short)((row[first] & ~mask)
                                          | (ink & mask));
            continue;
        }
        row[first] = (unsigned short)((row[first] & ~first_mask)
                                      | (ink & first_mask));
        for (word = first + 1; word < last; word++)
            row[word] = ink;
        row[last] = (unsigned short)((row[last] & ~last_mask)
                                     | (ink & last_mask));
    }
}

static ps_rect make_rect(int left, int top, int right, int bottom)
{
    ps_rect rect;

    rect.left = (short)left;
    rect.top = (short)top;
    rect.right = (short)right;
    rect.bottom = (short)bottom;
    return rect;
}

static void fill_black(unsigned short *bitmap, ps_rect rect)
{
    fill(bitmap, rect, ps_patterns[PATTERN_BLACK]);
}

static void fill_white(unsigned short *bitmap, ps_rect rect)
{
    fill(bitmap, rect, ps_patterns[PATTERN_WHITE]);
}

/* a white border of one pixel just inside the rectangle */
static void frame(unsigned short *bitmap, ps_rect rect)
{
    fill_white(bitmap, make_rect(rect.left, rect.top, rect.right,
                                 rect.top + 1));
    fill_white(bitmap, make_rect(rect.left, rect.bottom - 1, rect.right,
                                 rect.bottom));
    fill_white(bitmap, make_rect(rect.left, rect.top, rect.left + 1,
                                 rect.bottom));
    fill_white(bitmap, make_rect(rect.right - 1, rect.top, rect.right,
                                 rect.bottom));
}

/*
 * Draws rows of a sprite or picture at any pixel position. Where its
 * mask is set, the bitmap gets its data.
 */
static void blit(unsigned short *bitmap, const ps_art *art, int x, int y,
                 int first_row, int row_count)
{
    int shift = x & 15;
    int first_word = x >> 4;    /* rounds down, also below zero */
    int row, word;

    for (row = 0; row < row_count; row++) {
        const unsigned short *source =
            art->rows + (first_row + row) * art->width * 2;
        unsigned short *target;
        int screen_row = y + row;

        if (screen_row < 0 || screen_row >= PS_SCREEN_HEIGHT)
            continue;
        target = bitmap + screen_row * PS_ROW_WORDS;
        for (word = 0; word < art->width; word++) {
            unsigned long mask = (unsigned long)source[0] << (16 - shift);
            unsigned long data = (unsigned long)source[1] << (16 - shift);
            int at = first_word + word;

            source += 2;
            if (mask == 0)
                continue;
            if (at >= 0 && at < PS_ROW_WORDS)
                target[at] = (unsigned short)(
                    (target[at] & ~(mask >> 16)) | (data >> 16));
            at++;
            if ((mask & 0xFFFF) && at >= 0 && at < PS_ROW_WORDS)
                target[at] = (unsigned short)(
                    (target[at] & ~mask) | (data & 0xFFFF));
        }
    }
}

static ps_rect art_rect(const ps_art *art, int x, int y, int rows)
{
    return make_rect(x, y, x + art->width * 16, y + rows);
}

/* Copies a rectangle between two bitmaps, in whole words. */
static void copy(unsigned short *target, const unsigned short *source,
                 ps_rect rect)
{
    int first, count, y, word;

    clip(&rect);
    if (rect.left >= rect.right || rect.top >= rect.bottom)
        return;
    first = rect.left >> 4;
    count = ((rect.right - 1) >> 4) - first + 1;
    for (y = rect.top; y < rect.bottom; y++) {
        const unsigned short *from = source + y * PS_ROW_WORDS + first;
        unsigned short *to = target + y * PS_ROW_WORDS + first;

        for (word = 0; word < count; word++)
            to[word] = from[word];
    }
}

/* makes the pixels white where the bits are set; x may be any column */
static void ink(unsigned short *bitmap, int x, int y, unsigned short bits)
{
    unsigned long shifted;
    int at;

    if (y < 0 || y >= PS_SCREEN_HEIGHT || bits == 0)
        return;
    shifted = (unsigned long)bits << (16 - (x & 15));
    at = x >> 4;
    if (at >= 0 && at < PS_ROW_WORDS)
        bitmap[y * PS_ROW_WORDS + at] &= (unsigned short)~(shifted >> 16);
    at++;
    if (at >= 0 && at < PS_ROW_WORDS)
        bitmap[y * PS_ROW_WORDS + at] &= (unsigned short)~shifted;
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length])
        length++;
    return length;
}

static int text_width(const char *text, int size)
{
    return text_length(text) * (size == LARGE ? LARGE_WIDTH : SMALL_WIDTH);
}

/* white text; returns the column after it */
static int draw_text(unsigned short *bitmap, int x, int y,
                     const char *text, int size)
{
    int row;

    for (; *text; text++) {
        int glyph = *text - 32;

        if (glyph < 0 || glyph >= 64)
            glyph = 0;
        if (size == LARGE) {
            for (row = 0; row < LARGE_HEIGHT; row++)
                ink(bitmap, x, y + row, ps_font_large[glyph][row]);
            x += LARGE_WIDTH;
        } else {
            for (row = 0; row < SMALL_HEIGHT; row++)
                ink(bitmap, x, y + row,
                    (unsigned short)(ps_font_small[glyph][row] << 8));
            x += SMALL_WIDTH;
        }
    }
    return x;
}

/* the area a line of text takes, with a margin */
static ps_rect text_rect(int x, int y, const char *text, int size)
{
    return make_rect(x - 3, y - 2, x + text_width(text, size) + 2,
                     y + (size == LARGE ? LARGE_HEIGHT - 1 : SMALL_HEIGHT));
}

/* text on a black ground of its own */
static ps_rect draw_label(unsigned short *bitmap, int x, int y,
                          const char *text, int size)
{
    ps_rect rect = text_rect(x, y, text, size);

    fill_black(bitmap, rect);
    draw_text(bitmap, x, y, text, size);
    return rect;
}

static int centred(const char *text, int size)
{
    return (PS_SCREEN_WIDTH - text_width(text, size)) / 2;
}

/* a number with leading zeros */
static void digits(char *text, unsigned value, int count)
{
    text[count] = 0;
    while (count > 0) {
        text[--count] = (char)('0' + value % 10);
        value /= 10;
    }
}

/* ---------------------------------------------------------------- */
/* The room                                                          */
/* ---------------------------------------------------------------- */

static void draw_backdrop(unsigned short *bitmap, int tile)
{
    const unsigned short *rows = ps_tiles[tile];
    int y, word;

    for (y = PS_HUD_HEIGHT; y < PS_SCREEN_HEIGHT; y++) {
        const unsigned short *source = rows
            + ((y - PS_HUD_HEIGHT) % PS_TILE_HEIGHT) * PS_TILE_WORDS;
        unsigned short *target = bitmap + y * PS_ROW_WORDS;

        for (word = 0; word < PS_ROW_WORDS; word++)
            target[word] = source[word % PS_TILE_WORDS];
    }
}

#define THORN_HEIGHT 16         /* units that C_THORN and C_HANG take */

/* whether a picture stands on something: then its bottom is placed */
static int stands(int picture)
{
    switch (picture) {
    case PIC_FERN:
    case PIC_CAN:
    case PIC_BED:
    case PIC_SCOPE:
    case PIC_VENT:
        return 1;
    default:
        return 0;
    }
}

/* units: the height of each picture in the original */
static const unsigned char picture_height[PIC_COUNT] = {
    32, 24, 32, 40, 32, 32, 40, 24, 32,
    12, 50, 28, 64,
    16, 16, 16, 14
};

/* draws a picture at column x and row y, both in units */
static ps_rect draw_picture(unsigned short *bitmap, int picture,
                            int x, int y)
{
    const ps_art *art = &ps_pictures[picture];
    int left = unit_x(x);
    int top = unit_y(y);

    if (stands(picture))
        top = unit_y(y + picture_height[picture]) - art->height;
    if (picture == PIC_COG_LEFT || picture == PIC_COG_RIGHT) {
        /* a piece that has landed: where its frame is from the cog */
        left += ps_piece_origin[picture == PIC_COG_RIGHT][0];
        top += ps_piece_origin[picture == PIC_COG_RIGHT][1];
    }
    blit(bitmap, art, left, top, 0, art->height);
    return art_rect(art, left, top, art->height);
}

/* x, y, width, height in units to pixels */
static ps_rect area_rect(const unsigned short *area)
{
    return make_rect(unit_x(area[0]), unit_y(area[1]),
                     unit_x(area[0] + area[2]),
                     unit_y(area[1] + area[3]));
}

/* a thread or chain: a line down the middle of each column */
static void draw_chain(unsigned short *bitmap,
                       const unsigned short *area)
{
    int left;

    for (left = area[0]; left < area[0] + area[2]; left += PS_COLUMN) {
        int x = (unit_x(left) + unit_x(left + PS_COLUMN)) / 2 - 1;

        fill_white(bitmap, make_rect(x, unit_y(area[1]), x + 2,
                                     unit_y(area[1] + area[3])));
    }
}

static void draw_room(unsigned short *bitmap, const ps_game *game,
                      const unsigned short *room);

static void draw_command(unsigned short *bitmap, const ps_game *game,
                         int command, const unsigned short *a)
{
    unsigned short area[4];
    int index, side;

    switch (command) {
    case C_BACK:
        draw_backdrop(bitmap, a[0] % TILE_COUNT);
        break;
    case C_EDGES:
        for (side = 0; side < 4; side++)
            draw_room(bitmap, game,
                      ps_edge_commands(side, a[0] & (1 << side)));
        break;
    case C_BLOCK:
    case C_FILL:
        if (a[0] == PATTERN_CHAIN)
            draw_chain(bitmap, a + 1);
        else
            fill(bitmap, area_rect(a + 1),
                 ps_patterns[a[0] % PATTERN_COUNT]);
        /* what is solid has an edge */
        if (command == C_BLOCK)
            frame(bitmap, area_rect(a + 1));
        break;
    case C_PIC:
        draw_picture(bitmap, a[0] % PIC_COUNT, a[1], a[2]);
        break;
    case C_THORN:
    case C_HANG:
        /*
         * A spike to every 8 units of the width, from x on. Which of
         * its heights a spike has follows its place across the room,
         * so thorns that overlap draw the same spike there.
         */
        for (index = 0; index < a[2] / PS_COLUMN; index++) {
            int left = a[0] + index * PS_COLUMN;
            const ps_art *art = &ps_spikes[
                (command == C_HANG ? PS_SPIKE_SHAPES : 0)
                + left / PS_COLUMN % PS_SPIKE_SHAPES];
            int top = command == C_HANG ? unit_y(a[1])
                : unit_y(a[1] + THORN_HEIGHT) - art->height;

            blit(bitmap, art, unit_x(left), top, 0, art->height);
        }
        break;
    case C_STEAM:
        if (a[2] < 239)         /* else the steam is from the room below */
            draw_picture(bitmap, PIC_VENT, a[0], a[2] - 11);
        break;
    case C_DRAFT:
        /* nothing that stands still: draw_dust shows it each frame */
        break;
    case C_SPIDER:
        /* the thread, down the middle of the spider */
        area[0] = (unsigned short)(a[0] + PS_COLUMN);
        area[1] = 24;
        area[2] = PS_COLUMN;
        area[3] = (unsigned short)(a[2] - 24);
        draw_chain(bitmap, area);
        break;
    case C_BED:
        draw_picture(bitmap, PIC_BED, a[0], a[1]);
        break;
    default:
        break;
    }
}

static void draw_room(unsigned short *bitmap, const ps_game *game,
                      const unsigned short *room)
{
    for (;;) {
        int command = *room++;

        if (command == C_END || command >= C_COMMAND_COUNT)
            return;
        if (command == C_ONLY && room[0] != game->difficulty)
            return;
        draw_command(bitmap, game, command, room);
        room += ps_command_arguments[command];
    }
}

/* ---------------------------------------------------------------- */
/* The status line                                                   */
/* ---------------------------------------------------------------- */

/* a puff that is left, and one that is used up; a seed */
static const unsigned char pip_full[10] = {
    0x1C, 0x3E, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x3E, 0x1C, 0x00
};
static const unsigned char pip_empty[10] = {
    0x00, 0x00, 0x00, 0x08, 0x1C, 0x08, 0x00, 0x00, 0x00, 0x00
};
static const unsigned short seed_icon[14] = {
    0x9240, 0x5480, 0x3900, 0xFE00, 0x3900, 0x5480, 0x1000,
    0x1000, 0x1000, 0x3800, 0x3800, 0x3800, 0x1000, 0x0000
};
static const unsigned short seed_gone[14] = {
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x1000, 0x0000, 0x0000, 0x0000
};

static void draw_hud(unsigned short *bitmap, const ps_game *game)
{
    char text[8];
    int x, index, row;

    fill_black(bitmap, make_rect(0, 0, PS_SCREEN_WIDTH, PS_HUD_HEIGHT));
    fill_white(bitmap, make_rect(0, PS_HUD_HEIGHT - 2, PS_SCREEN_WIDTH,
                                 PS_HUD_HEIGHT - 1));

    draw_text(bitmap, 8, 10, "LIGHT", SMALL);
    digits(text, game->mote_count, 2);
    x = draw_text(bitmap, 44, 5, text, LARGE);
    x = draw_text(bitmap, x, 5, "/", LARGE);
    digits(text, game->motes_needed, 2);
    draw_text(bitmap, x, 5, text, LARGE);

    draw_text(bitmap, 124, 10, "PUFFS", SMALL);
    for (index = 0; index < game->puffs_max; index++) {
        const unsigned char *pip =
            index < game->puffs ? pip_full : pip_empty;

        for (row = 0; row < 10; row++)
            ink(bitmap, 160 + index * 12, 8 + row,
                (unsigned short)(pip[row] << 8));
    }

    draw_text(bitmap, 276, 10, "SEEDS", SMALL);
    for (index = 0; index < 4; index++) {
        const unsigned short *icon =
            index < game->lives ? seed_icon : seed_gone;

        for (row = 0; row < 14; row++)
            ink(bitmap, 312 + index * 14, 6 + row, icon[row]);
    }

    draw_text(bitmap, 392, 10, "SCORE", SMALL);
    digits(text, game->score, 5);
    draw_text(bitmap, 428, 5, text, LARGE);
}

/* ---------------------------------------------------------------- */
/* The title                                                         */
/* ---------------------------------------------------------------- */

/* the two columns of the table of keys */
#define TITLE_LEFT 24
#define TITLE_RIGHT 284

static const char *const difficulty_names[PS_DIFFICULTIES] = {
    "EASY   (8 PUFFS)", "NORMAL (6 PUFFS)", "HARD   (4 PUFFS)"
};

/* the text of the title that never changes; rows in units */
static void draw_title(unsigned short *bitmap)
{
    static const struct {
        short x;                /* 0: in the middle */
        unsigned char y;
        const char *text;
    } lines[] = {
        { 0, 84, "A SEED, SOME STEAM, A LONG WAY UP" },
        { 0, 104, "GATHER THE MOTES, THEN FIND THE BED" },
        { TITLE_LEFT, 122, "LEFT RIGHT OR A D" },
        { TITLE_RIGHT, 122, "DRIFT" },
        { TITLE_LEFT, 134, "SPACE, UP OR W" },
        { TITLE_RIGHT, 134, "PUFF UPWARDS" },
        { TITLE_LEFT, 146, "DOWN OR S" },
        { TITLE_RIGHT, 146, "FOLD AND DIVE" },
        { TITLE_LEFT, 158, "SKILL (LEFT OR RIGHT)" }
    };
    const char *small = "P PAUSE    ESC TITLE, THEN QUIT";
    unsigned index;

    /* the top 20 rows stay empty: the menu bar may cover them */
    draw_label(bitmap, 8, 30, "BY MICHAEL KAMPRATH 2026", SMALL);
    /* the version, in the lower right corner, on the ground */
    draw_label(bitmap,
               PS_SCREEN_WIDTH - 8 - text_width(PS_VERSION_TEXT, SMALL),
               PS_SCREEN_HEIGHT - 12, PS_VERSION_TEXT, SMALL);
    for (index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        int x = lines[index].x
            ? lines[index].x : centred(lines[index].text, LARGE);

        draw_label(bitmap, x, unit_y(lines[index].y), lines[index].text,
                   LARGE);
    }
    draw_label(bitmap, centred(small, SMALL), unit_y(208), small, SMALL);
}

/* ---------------------------------------------------------------- */
/* A frame                                                           */
/* ---------------------------------------------------------------- */

static void add_dirty(ps_screen *screen, ps_rect rect)
{
    clip(&rect);
    if (rect.left >= rect.right || rect.top >= rect.bottom)
        return;
    if (screen->dirty_count >= PS_MAX_DIRTY) {
        /* too many: the whole screen instead */
        screen->dirty_count = 1;
        screen->dirty[0] = make_rect(0, 0, PS_SCREEN_WIDTH,
                                     PS_SCREEN_HEIGHT);
        return;
    }
    screen->dirty[screen->dirty_count++] = rect;
}

/* notes what was drawn over the background, to restore it later */
static void add_drawn(ps_screen *screen, ps_rect rect)
{
    clip(&rect);
    if (rect.left >= rect.right || rect.top >= rect.bottom)
        return;
    if (screen->drawn_count < PS_MAX_DRAWN)
        screen->drawn[screen->drawn_count++] = rect;
    add_dirty(screen, rect);
}

/* draws a sprite down to the row "end" of the screen, not including it */
static void draw_sprite(ps_screen *screen, int sprite, long x, long y,
                        int end)
{
    const ps_art *art = &ps_sprites[sprite];
    int left = fixed_x(x);
    int top = fixed_y(y);
    int rows = art->height;

    if (top + rows > end)
        rows = end - top;
    if (rows <= 0)
        return;
    blit(screen->work, art, left, top, 0, rows);
    add_drawn(screen, art_rect(art, left, top, rows));
}

/* 256 times the sine of the first quarter of a turn, in 64 parts */
static const unsigned short quarter_sine[65] = {
    0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92,
    98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167,
    172, 177, 181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223,
    226, 229, 231, 234, 237, 239, 241, 243, 245, 247, 248, 250, 251, 252,
    253, 254, 255, 255, 256, 256, 256
};

/* 256 times the sine of an angle that counts PS_SPARK_TURN to a turn */
static int ring_sine(long angle)
{
    int quarter = PS_SPARK_TURN / 4;
    int part, value;

    angle %= PS_SPARK_TURN;
    part = (int)(angle % quarter) * 64 / quarter;
    switch (angle / quarter) {
    case 0: value = quarter_sine[part]; break;
    case 1: value = quarter_sine[64 - part]; break;
    case 2: value = -(int)quarter_sine[part]; break;
    default: value = -(int)quarter_sine[64 - part]; break;
    }
    return value;
}

/*
 * The sparks of the planting: a ring around the middle of the bed, a
 * spark at the place of each mote that was found. It is a circle on
 * the screen, where a unit is wider than high: 4 pixels to 3 units.
 * It closes on the spot in the soil from which the plant then rises.
 */
static void draw_sparks(ps_screen *screen, const ps_game *game)
{
    const ps_art *art;
    int middle_x, middle_y, place;
    long radius;

    if (game->plant_stage < PS_PLANT_TURN
            || game->spark_shape >= PS_SPARK_SHAPES)
        return;
    art = &ps_sparks[game->spark_shape];
    middle_x = unit_x(game->bed_column * 8 + 32) - art->height / 2;
    middle_y = unit_y(PS_SPARK_Y);
    if (game->plant_stage >= PS_PLANT_CLOSE)
        /* as it closes, it sinks to where the plant will come out */
        middle_y += (int)((unit_y(PS_SPARK_GROUND) - middle_y)
                          * (PS_SPARK_RING * 256L - game->spark_radius)
                          / (PS_SPARK_RING * 256L));
    middle_y -= art->height / 2;
    radius = game->spark_radius * 4 / 3;
    for (place = 0; place < PS_SPARK_PLACES; place++) {
        long angle = game->spark_angle
            + (long)place * PS_SPARK_TURN / PS_SPARK_PLACES;
        int x, y;

        if (!(game->spark_places >> place & 1))
            continue;
        /* place 0 starts at the top, and the ring turns clockwise */
        x = middle_x + (int)((radius * ring_sine(angle) + 32768L) >> 16);
        y = middle_y - (int)((radius * ring_sine(angle + PS_SPARK_TURN / 4)
                              + 32768L) >> 16);
        blit(screen->work, art, x, y, 0, art->height);
        add_drawn(screen, art_rect(art, x, y, art->height));
    }
}

#define SPIDER_THREAD 14        /* the column of its thread in its sprite */

static void draw_object(ps_screen *screen, const ps_object *object)
{
    const ps_art *art = &ps_sprites[object->sprite % SPRITE_COUNT];
    int left = fixed_x(object->x);
    int top = fixed_y(object->y);

    if (object->type == PS_OBJECT_HALF) {
        /* a piece of a broken cog, at one of its angles */
        int piece = object->sprite % (2 * PS_PIECE_ANGLES);

        art = &ps_pieces[piece];
        left += ps_piece_origin[piece / PS_PIECE_ANGLES][0];
        top += ps_piece_origin[piece / PS_PIECE_ANGLES][1];
    }
    if (object->type == PS_OBJECT_SPIDER) {
        /*
         * Exactly on the thread of its column, as draw_chain draws it:
         * the rounding of pixels would put it a pixel beside it in
         * some columns.
         */
        /* its thread is 8 units right of its left edge, 8 wide */
        int thread = (int)(object->x / PS_ONE) + PS_COLUMN;

        left = (unit_x(thread) + unit_x(thread + PS_COLUMN)) / 2 - 1
            - SPIDER_THREAD;
    }
    blit(screen->work, art, left, top, 0, art->height);
    add_drawn(screen, art_rect(art, left, top, art->height));
}

/*
 * A line of text in a framed box, in the middle of the screen. A hint
 * is a second line below it, in small letters; NULL for none.
 */
static void draw_message(ps_screen *screen, int y, const char *text,
                         const char *hint)
{
    int x = centred(text, LARGE);
    ps_rect box = make_rect(x - 8, y - 5,
                            x + text_width(text, LARGE) + 6, y + 20);

    if (hint) {
        int hint_x = centred(hint, SMALL);

        if (hint_x - 8 < box.left) {
            box.left = (short)(hint_x - 8);
            box.right = (short)(hint_x + text_width(hint, SMALL) + 7);
        }
        box.bottom = (short)(box.bottom + SMALL_HEIGHT + 5);
        fill_black(screen->work, box);
        draw_text(screen->work, hint_x, y + 21, hint, SMALL);
    } else {
        fill_black(screen->work, box);
    }
    frame(screen->work, box);
    draw_text(screen->work, x, y, text, LARGE);
    add_drawn(screen, box);
}

/* " NEXT: LEVEL 2, THE WATERWORKS " */
static void next_level_text(char *text, int level)
{
    const char *part = level + 1 < ps_level_count ? "NEXT: LEVEL " : "LAST: ";
    const char *name = ps_levels[level].name;

    while (*part)
        *text++ = *part++;
    if (level + 1 < ps_level_count) {
        *text++ = (char)('1' + level);
        *text++ = ',';
        *text++ = ' ';
    }
    while (*name)
        *text++ = *name++;
    *text = 0;
}

static void draw_messages(ps_screen *screen, const ps_game *game)
{
    char text[48];

    switch (game->message) {
    case PS_MESSAGE_BED_NEEDS:
        draw_message(screen, unit_y(72), "THE BED NEEDS MORE LIGHT", NULL);
        break;
    case PS_MESSAGE_PAUSED:
        draw_message(screen, unit_y(104), "PAUSED",
                     "PRESS SPACE OR P TO RESUME");
        break;
    case PS_MESSAGE_GAME_OVER:
        draw_message(screen, unit_y(104), "NO SEEDS LEFT", NULL);
        break;
    case PS_MESSAGE_ROOTED:
        draw_message(screen, unit_y(86), "YOUR SEED TAKES ROOT", NULL);
        if (game->message_level < ps_level_count) {
            next_level_text(text, game->message_level);
            draw_message(screen, unit_y(105), text, NULL);
        }
        break;
    case PS_MESSAGE_WON:
        draw_message(screen, unit_y(86), "THE WHOLE GARDEN BLOOMS", NULL);
        draw_message(screen, unit_y(105),
                     "FROM ONE SEED, A GARDEN AGAIN.", NULL);
        break;
    default:
        break;
    }
    if (game->prompt)
        draw_message(screen, unit_y(126), "PRESS SPACE", NULL);
}

/*
 * The lines of the title that change: the skill, how to start, and the
 * best score. They are part of the background and drawn again only
 * when one of them changes. Drawing them in every frame was too slow
 * on a Classic II, and so was drawing the whole title again.
 */
static void draw_title_choice(ps_screen *screen, int x, int y,
                              const char *text)
{
    ps_rect rect = draw_label(screen->background, x, y, text, LARGE);

    copy(screen->work, screen->background, rect);
    add_dirty(screen, rect);
}

/*
 * Each line always has the same length, so that a new text covers the
 * old one and only these three areas have to be drawn again.
 */
static void draw_title_choices(ps_screen *screen, const ps_game *game)
{
    const char *start = game->select_prompt
        ? " SELECT LEVEL 1 TO 5" : "PRESS SPACE TO START";
    char text[20] = "BEST SEED ";

    draw_title_choice(screen, TITLE_RIGHT, unit_y(158),
                      difficulty_names[game->difficulty % PS_DIFFICULTIES]);
    draw_title_choice(screen, centred(start, LARGE), unit_y(176), start);
    digits(text + 10, game->best_score[game->difficulty % PS_DIFFICULTIES],
           5);
    draw_title_choice(screen, centred(text, LARGE), unit_y(192), text);
}

/* whether the changing lines of the title are not those on the screen */
static int title_changed(ps_screen *screen, const ps_game *game)
{
    unsigned short best =
        game->best_score[game->difficulty % PS_DIFFICULTIES];
    int changed = screen->title_difficulty != game->difficulty
        || screen->title_select != game->select_prompt
        || screen->title_best != best;

    screen->title_difficulty = game->difficulty;
    screen->title_select = game->select_prompt;
    screen->title_best = best;
    return changed;
}

/* the plant that grows from the bed when a level is won */
static void draw_bloom(ps_screen *screen, const ps_game *game)
{
    int ground = unit_y(PS_SPARK_GROUND);
    const ps_art *bud = &ps_pictures[PIC_BUD];
    const ps_art *art;
    int x, rows;

    switch (game->bloom_stage) {
    case PS_BLOOM_BUD:
    case PS_BLOOM_OPENING:
        rows = game->bloom_stage == PS_BLOOM_OPENING
            ? bud->height : game->bloom_rows * bud->height / 50;
        if (rows > bud->height)
            rows = bud->height;
        x = unit_x((game->bed_column + 1) * 8);
        blit(screen->work, bud, x, ground - rows, 0, rows);
        add_drawn(screen, art_rect(bud, x, ground - rows, rows));
        if (game->bloom_stage == PS_BLOOM_OPENING) {
            art = &ps_pictures[PIC_OPENING];
            x = unit_x((game->bed_column + 2) * 8);
            blit(screen->work, art, x, unit_y(PS_PLOT_TOP + 7), 0,
                 art->height);
            add_drawn(screen, art_rect(art, x, unit_y(PS_PLOT_TOP + 7),
                                       art->height));
        }
        break;
    case PS_BLOOM_OPEN:
        art = &ps_pictures[PIC_BLOOM];
        x = unit_x(game->bed_column * 8);
        blit(screen->work, art, x, ground - art->height, 0, art->height);
        add_drawn(screen, art_rect(art, x, ground - art->height,
                                   art->height));
        break;
    default:
        break;
    }
}

static int hud_changed(ps_screen *screen, const ps_game *game)
{
    unsigned char now[8];
    int index, changed = 0;

    now[0] = game->mote_count;
    now[1] = game->motes_needed;
    now[2] = game->puffs;
    now[3] = game->puffs_max;
    now[4] = game->lives;
    now[5] = now[6] = now[7] = 0;
    for (index = 0; index < 8; index++) {
        if (screen->hud[index] != now[index])
            changed = 1;
        screen->hud[index] = now[index];
    }
    if (screen->hud_score != game->score)
        changed = 1;
    screen->hud_score = game->score;
    return changed;
}

static int rects_touch(const ps_rect *a, const ps_rect *b)
{
    /* in whole words, as they are copied */
    return (a->left >> 4) <= ((b->right - 1) >> 4)
        && (b->left >> 4) <= ((a->right - 1) >> 4)
        && a->top <= b->bottom && b->top <= a->bottom;
}

/* joins the rectangles that overlap, so that less is copied twice */
static void merge_dirty(ps_screen *screen)
{
    int first, second;

    for (first = 0; first < screen->dirty_count; first++) {
        ps_rect *a = &screen->dirty[first];

        for (second = first + 1; second < screen->dirty_count; second++) {
            ps_rect *b = &screen->dirty[second];

            if (!rects_touch(a, b))
                continue;
            if (b->left < a->left)
                a->left = b->left;
            if (b->top < a->top)
                a->top = b->top;
            if (b->right > a->right)
                a->right = b->right;
            if (b->bottom > a->bottom)
                a->bottom = b->bottom;
            *b = screen->dirty[--screen->dirty_count];
            second = first;     /* it grew: look at the others again */
        }
    }
}

void ps_screen_start(ps_screen *screen)
{
    unsigned char *bytes = (unsigned char *)screen;
    unsigned long index;

    for (index = 0; index < sizeof *screen; index++)
        bytes[index] = 0;
    screen->is_fresh = 1;
}

/*
 * Flames. A lantern is a picture of the room, but its flame flickers:
 * the inside of its glass is drawn anew, into the background, each
 * time the flame takes another shape. That is every few frames, by the
 * game's own count of frames, so that a picture drawn from scratch
 * shows the same flame. The lanterns of a room are some steps apart in
 * flame_order, which has no shape at the same place 5 or 10 steps on:
 * neighbours never show the same flame.
 */
#define FLAME_LEFT 8            /* of the glass's inside, in the lamp */
#define FLAME_TOP 20
#define FLAME_FRAMES 4          /* frames that a shape stays */
#define FLAME_STEPS_APART 5

static const unsigned char flame_order[16] = {
    1, 5, 1, 2, 1, 0, 3, 4, 0, 3, 2, 4, 0, 5, 4, 5
};

static int flame_shape(const ps_game *game, int lamp)
{
    unsigned long step = game->frame_count / FLAME_FRAMES
        + (unsigned long)lamp * FLAME_STEPS_APART;

    return flame_order[step & 15] % PS_FLAME_SHAPES;
}

static ps_rect draw_flame(ps_screen *screen, int lamp, int shape)
{
    const ps_art *art = &ps_flames[shape];
    int left = screen->lamps[lamp].left + FLAME_LEFT;
    int top = screen->lamps[lamp].top + FLAME_TOP;

    blit(screen->background, art, left, top, 0, art->height);
    screen->lamps[lamp].shape = (unsigned char)shape;
    return art_rect(art, left, top, art->height);
}

/*
 * Finds the lanterns and the steam vents of the room, which the
 * renderer draws more of than their pictures. It reads the room as
 * draw_room does; the walls of C_EDGES have neither.
 */
static void note_scenery(ps_screen *screen, const ps_game *game)
{
    const unsigned short *room = game->room;

    screen->lamp_count = 0;
    screen->vent_count = 0;
    screen->draft_count = 0;
    screen->has_sky = 0;
    if (!room)
        return;
    for (;;) {
        int command = *room++;

        if (command == C_END || command >= C_COMMAND_COUNT)
            return;
        if (command == C_ONLY && room[0] != game->difficulty)
            return;
        if (command == C_BACK)
            screen->has_sky = room[0] % TILE_COUNT == TILE_SKY;
        if (command == C_PIC && room[0] % PIC_COUNT == PIC_LAMP
                && screen->lamp_count < PS_MAX_LAMPS) {
            ps_lamp *lamp = &screen->lamps[screen->lamp_count++];

            lamp->left = (short)unit_x(room[1]);
            lamp->top = (short)unit_y(room[2]);
        }
        if (command == C_DRAFT && screen->draft_count < PS_MAX_DRAFTS) {
            screen->draft_to_left[screen->draft_count] =
                (room[0] & PS_ZONE_LEFT) != 0;
            screen->drafts[screen->draft_count++] = area_rect(room + 1);
        }
        if (command == C_STEAM && room[2] < 239
                && screen->vent_count < PS_MAX_VENTS) {
            const ps_art *art = &ps_pictures[PIC_VENT];
            int left = unit_x(room[0]);
            int top = unit_y(room[2] - 11 + picture_height[PIC_VENT])
                - art->height;

            screen->vents[screen->vent_count++] =
                art_rect(art, left, top, art->height);
        }
        room += ps_command_arguments[command];
    }
}

/*
 * Dust. A draft is a current of air that pushes the seed sideways, and
 * it shows as dust that blows the same way: specks of one to three
 * pixels at different speeds, each bobbing a little. Where a speck is
 * follows from the game's count of frames alone, like the flames.
 *
 * The specks are drawn over the room like sprites, behind all of them.
 * The whole area of the draft counts as drawn, so it is restored and
 * shown each frame; that is far cheaper than a rectangle for each of
 * some forty specks.
 */
#define DUST_AREA 250           /* pixels of a draft for each speck */
#define DUST_MOST 64            /* specks in a draft */

static void draw_dust(ps_screen *screen, const ps_game *game, int draft)
{
    static const signed char bob[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    ps_rect area = screen->drafts[draft];
    unsigned long frame = game->frame_count & 0xFFFFFUL;
    long width, height;
    int count, speck;

    clip(&area);
    if (area.top < PS_HUD_HEIGHT)
        area.top = PS_HUD_HEIGHT;
    width = area.right - area.left;
    height = area.bottom - area.top;
    if (width < 8 || height < 8)
        return;
    count = (int)(width * height / DUST_AREA);
    if (count > DUST_MOST)
        count = DUST_MOST;
    for (speck = 0; speck < count; speck++) {
        /* what is its own about this speck */
        unsigned long noise = ((unsigned long)speck * 2654435761UL
                               + (unsigned long)draft * 40503UL
                               + 12345UL) & 0xFFFFFFFFUL;
        unsigned long speed, travelled;
        int length, x, y, edge, step;

        noise ^= noise >> 15;       /* stirred well, or they line up */
        noise = (noise * 2246822519UL) & 0xFFFFFFFFUL;
        noise ^= noise >> 13;
        noise = (noise * 3266489917UL) & 0xFFFFFFFFUL;
        noise ^= noise >> 16;
        speed = 10 + (noise >> 4) % 20;     /* eighths of a pixel a frame */
        length = 1 + (int)((noise >> 9) % 3);
        travelled = ((noise >> 11) % (unsigned long)width) * 8
            + speed * frame;
        x = (int)((travelled >> 3) % (unsigned long)width);
        y = 2 + (int)((noise >> 19) % (unsigned long)(height - 4));
        if ((noise >> 3) & 1)               /* half of them bob */
            y += bob[((frame >> 2) + (noise >> 25)) & 7];
        /* shorter near the ends, as if it came out of nothing */
        edge = x < width - 1 - x ? x : (int)width - 1 - x;
        if (length > 1 + edge / 2)
            length = 1 + edge / 2;
        if (x + length > width)
            length = (int)width - x;
        for (step = 0; step < length; step++) {
            int across = screen->draft_to_left[draft]
                ? (int)width - 1 - x - step : x + step;

            ink(screen->work, area.left + across, area.top + y, 0x8000);
        }
    }
    add_drawn(screen, area);
}

/*
 * Twinkling. Every 5 seconds, give or take 2, one large star of the
 * night sky grows for a moment and shrinks again: one in each period,
 * up to a second before or after its middle. Like the flames, it is drawn
 * into the background and follows the game's count of frames alone, so
 * that a picture drawn from scratch shows the same star.
 *
 * Only stars with nothing on or near them take part: the area around
 * their middle must show the star and nothing else, so that a twinkle
 * never draws over a part of the room and the star can be put back.
 */
#define TWINKLE_PERIOD 150      /* frames in which one star twinkles */
#define TWINKLE_EARLIEST 45     /* frame of the period it may start at */
#define TWINKLE_SPREAD 61       /* and how many frames later, at most */
#define TWINKLE_FRAMES 2        /* frames that each of its 3 steps stays */
#define STAR_ARM 2              /* pixels from the middle of a star */
#define STAR_REACH 5            /* a twinkle stays within these */

static int is_white(const unsigned short *bitmap, int x, int y)
{
    return !((bitmap[y * PS_ROW_WORDS + (x >> 4)] >> (15 - (x & 15))) & 1);
}

static int star_is_whole(const unsigned short *bitmap, int x, int y)
{
    int across, down;

    if (x < STAR_REACH || x + STAR_REACH >= PS_SCREEN_WIDTH
            || y < PS_HUD_HEIGHT + STAR_REACH
            || y + STAR_REACH >= PS_SCREEN_HEIGHT)
        return 0;
    for (down = -STAR_REACH; down <= STAR_REACH; down++) {
        for (across = -STAR_REACH; across <= STAR_REACH; across++) {
            int star = (across == 0 && down >= -STAR_ARM && down <= STAR_ARM)
                || (down == 0 && across >= -STAR_ARM && across <= STAR_ARM);

            if (is_white(bitmap, x + across, y + down) != star)
                return 0;
        }
    }
    return 1;
}

/* lists the large stars of the sky that have nothing on them */
static void find_stars(ps_screen *screen)
{
    int tile_x, tile_y, star;

    screen->star_count = 0;
    if (!screen->has_sky)
        return;
    for (tile_y = PS_HUD_HEIGHT; tile_y < PS_SCREEN_HEIGHT;
            tile_y += PS_TILE_HEIGHT) {
        for (tile_x = 0; tile_x < PS_SCREEN_WIDTH;
                tile_x += PS_TILE_WORDS * 16) {
            for (star = 0; star < PS_SKY_STARS; star++) {
                int x = tile_x + ps_sky_stars[star][0];
                int y = tile_y + ps_sky_stars[star][1];

                if (screen->star_count < PS_MAX_STARS
                        && star_is_whole(screen->background, x, y)) {
                    screen->stars[screen->star_count][0] = (short)x;
                    screen->stars[screen->star_count][1] = (short)y;
                    screen->star_count++;
                }
            }
        }
    }
}

/* draws a star at its size (0 as it was, 1 and 2 larger) */
static ps_rect draw_star(ps_screen *screen, int star, int size)
{
    int x = screen->stars[star][0];
    int y = screen->stars[star][1];
    ps_rect box = make_rect(x - STAR_REACH, y - STAR_REACH,
                            x + STAR_REACH + 1, y + STAR_REACH + 1);
    int reach;

    fill_black(screen->background, box);
    for (reach = -STAR_ARM - size; reach <= STAR_ARM + size; reach++) {
        ink(screen->background, x + reach, y, 0x8000);
        ink(screen->background, x, y + reach, 0x8000);
    }
    if (size == 2) {            /* four sparks between its arms */
        ink(screen->background, x - 2, y - 2, 0x8000);
        ink(screen->background, x + 2, y - 2, 0x8000);
        ink(screen->background, x - 2, y + 2, 0x8000);
        ink(screen->background, x + 2, y + 2, 0x8000);
    }
    return box;
}

/* which star is larger now, and how much; 0 for none */
static int twinkle_now(const ps_screen *screen, const ps_game *game,
                       int *star)
{
    unsigned long noise = (game->frame_count / TWINKLE_PERIOD
                           + game->room_serial * 31UL) * 2654435761UL;
    long phase;

    if (screen->star_count == 0)
        return 0;
    noise &= 0xFFFFFFFFUL;      /* the same wherever a long is longer */
    noise ^= noise >> 13;
    phase = (long)(game->frame_count % TWINKLE_PERIOD)
        - TWINKLE_EARLIEST - (long)((noise >> 8) % TWINKLE_SPREAD);
    if (phase < 0 || phase >= 3 * TWINKLE_FRAMES)
        return 0;
    *star = (int)((noise >> 3) % (unsigned long)screen->star_count);
    return phase / TWINKLE_FRAMES == 1 ? 2 : 1;
}

/* puts the star that twinkled back; with shown, on the picture too */
static void end_twinkle(ps_screen *screen, int shown)
{
    ps_rect rect;

    if (!screen->twinkle_size)
        return;
    rect = draw_star(screen, screen->twinkle_star, 0);
    screen->twinkle_size = 0;
    if (shown) {
        copy(screen->work, screen->background, rect);
        add_dirty(screen, rect);
    }
}

static void update_twinkle(ps_screen *screen, const ps_game *game,
                           int shown)
{
    int star = 0;
    int size = twinkle_now(screen, game, &star);
    ps_rect rect;
    int tries;

    if (size == screen->twinkle_size
            && (!size || star == screen->twinkle_asked))
        return;
    end_twinkle(screen, shown);
    if (!size)
        return;
    screen->twinkle_asked = (short)star;
    /*
     * Something may have been drawn on the star since the list was
     * made, such as the title's lines: then the next whole one.
     */
    for (tries = 0; tries < screen->star_count; tries++) {
        if (star_is_whole(screen->background, screen->stars[star][0],
                          screen->stars[star][1]))
            break;
        star = (star + 1) % screen->star_count;
    }
    if (tries == screen->star_count)
        return;
    rect = draw_star(screen, star, size);
    screen->twinkle_star = (short)star;
    screen->twinkle_size = (unsigned char)size;
    if (shown) {
        copy(screen->work, screen->background, rect);
        add_dirty(screen, rect);
    }
}

/* everything that does not move, from scratch */
/*
 * Guides. They are part of the background, so sprites pass in front of
 * them and nothing has to be drawn again while the game runs.
 *
 * Both rulers count the units of core/rooms.c and look alike: a tick
 * at every 10th unit, a longer one with its number at every 50th. The
 * one for x lies along the bottom, over the floor; the one for y along
 * the right side, over half of the wall, so that its openings still
 * show. In the corner between them: the level, counted from 1, and the
 * room, as in the names of core/rooms.c.
 */
#define GUIDE_HEIGHT 12         /* of the ruler along the bottom */
#define GUIDE_WIDTH 5           /* of the one along the right side */
#define GUIDE_STEP 10           /* units from tick to tick */
#define GUIDE_NUMBERED 50       /* units from number to number */
#define GUIDE_LAST_X 390
#define GUIDE_FIRST_Y 20
#define GUIDE_LAST_Y 220

static void draw_guides(ps_screen *screen)
{
    unsigned short *bitmap = screen->background;
    int top = PS_SCREEN_HEIGHT - GUIDE_HEIGHT;
    int left = PS_SCREEN_WIDTH - GUIDE_WIDTH;
    char text[8];
    int unit, x, y;

    fill_black(bitmap, make_rect(0, top, PS_SCREEN_WIDTH, PS_SCREEN_HEIGHT));
    fill_black(bitmap, make_rect(left, PS_HUD_HEIGHT, PS_SCREEN_WIDTH, top));
    for (unit = 0; unit <= GUIDE_LAST_X; unit += GUIDE_STEP) {
        x = unit_x(unit);
        if (unit % GUIDE_NUMBERED) {
            fill_white(bitmap, make_rect(x, top, x + 1, top + 3));
            continue;
        }
        fill_white(bitmap, make_rect(x, top, x + 1, PS_SCREEN_HEIGHT));
        digits(text, (unsigned)unit, unit < 10 ? 1 : unit < 100 ? 2 : 3);
        draw_text(bitmap, x + 3, top + 4, text, SMALL);
    }
    for (unit = GUIDE_FIRST_Y; unit <= GUIDE_LAST_Y; unit += GUIDE_STEP) {
        y = unit_y(unit);
        if (unit % GUIDE_NUMBERED) {
            fill_white(bitmap, make_rect(left, y, left + 3, y + 1));
            continue;
        }
        fill_white(bitmap, make_rect(left, y, PS_SCREEN_WIDTH, y + 1));
        digits(text, (unsigned)unit, unit < 100 ? 2 : 3);
        draw_label(bitmap, left - 3 - text_width(text, SMALL), y - 3,
                   text, SMALL);
    }
    /* the level and the room, as in "L4 R11" for obs11 */
    text[0] = 'L';
    text[1] = (char)('1' + screen->guide_level);
    text[2] = ' ';
    text[3] = 'R';
    digits(text + 4, screen->guide_room, screen->guide_room < 10 ? 1 : 2);
    draw_text(bitmap, PS_SCREEN_WIDTH - 2 - text_width(text, SMALL),
              top + 4, text, SMALL);
}

void ps_show_guides(ps_screen *screen, int shown)
{
    screen->guides_wanted = shown != 0;
}

static void draw_background(ps_screen *screen, const ps_game *game)
{
    ps_rect all = make_rect(0, 0, PS_SCREEN_WIDTH, PS_SCREEN_HEIGHT);
    int index;

    fill_black(screen->background, all);
    if (game->room)
        draw_room(screen->background, game, game->room);
    if (game->mode == PS_MODE_TITLE) {
        draw_title(screen->background);
    } else {
        hud_changed(screen, game);
        draw_hud(screen->background, game);
    }
    for (index = 0; index < game->decal_count; index++)
        draw_picture(screen->background, game->decals[index].picture,
                     game->decals[index].x, game->decals[index].y);
    note_scenery(screen, game);
    for (index = 0; index < screen->lamp_count; index++)
        draw_flame(screen, index, flame_shape(game, index));
    /* the level counts on at the bed, while its last room is shown */
    if (screen->is_fresh || screen->room_serial != game->room_serial) {
        screen->guide_level = game->level;
        screen->guide_room = game->room_number;
    }
    screen->guides_drawn = screen->guides_wanted;
    if (screen->guides_drawn && game->mode != PS_MODE_TITLE)
        draw_guides(screen);
    screen->twinkle_size = 0;
    copy(screen->work, screen->background, all);
    screen->room_serial = game->room_serial;
    screen->decal_count = game->decal_count;
    screen->drawn_count = 0;
    screen->is_fresh = 0;
    add_dirty(screen, all);
}

void ps_render(ps_screen *screen, const ps_game *game)
{
    int index;

    screen->dirty_count = 0;
    if (screen->is_fresh || screen->room_serial != game->room_serial
            || screen->guides_drawn != screen->guides_wanted) {
        draw_background(screen, game);
        if (game->mode == PS_MODE_TITLE) {
            title_changed(screen, game);
            draw_title_choices(screen, game);
        }
        /* after all that covers stars, the title's lines too */
        find_stars(screen);
        update_twinkle(screen, game, 1);
    } else {
        /* take the old sprites away */
        for (index = 0; index < screen->drawn_count; index++) {
            copy(screen->work, screen->background, screen->drawn[index]);
            add_dirty(screen, screen->drawn[index]);
        }
        screen->drawn_count = 0;
        /* what became part of the room; it may cover a star */
        if (screen->decal_count < game->decal_count) {
            end_twinkle(screen, 1);
            screen->star_count = -1;
        }
        for (; screen->decal_count < game->decal_count;
                screen->decal_count++) {
            const ps_decal *decal = &game->decals[screen->decal_count];
            ps_rect rect = draw_picture(screen->background, decal->picture,
                                        decal->x, decal->y);

            copy(screen->work, screen->background, rect);
            add_dirty(screen, rect);
        }
        if (screen->star_count < 0)
            find_stars(screen);
        update_twinkle(screen, game, 1);
        /* the flames that flickered */
        for (index = 0; index < screen->lamp_count; index++) {
            int shape = flame_shape(game, index);

            if (shape != screen->lamps[index].shape) {
                ps_rect rect = draw_flame(screen, index, shape);

                copy(screen->work, screen->background, rect);
                add_dirty(screen, rect);
            }
        }
        if (game->mode == PS_MODE_TITLE && title_changed(screen, game))
            draw_title_choices(screen, game);
        if (game->mode != PS_MODE_TITLE && hud_changed(screen, game)) {
            ps_rect hud = make_rect(0, 0, PS_SCREEN_WIDTH, PS_HUD_HEIGHT);

            draw_hud(screen->background, game);
            copy(screen->work, screen->background, hud);
            add_dirty(screen, hud);
        }
    }

    for (index = 0; index < screen->draft_count; index++)
        draw_dust(screen, game, index);
    if (!game->hide_objects) {
        int pass;

        /*
         * Steam first, then the near side of each vent over it: a wisp
         * rises out of the vent's mouth, behind the rim's near side.
         * That changes no pixel outside the wisps, so nothing is noted.
         */
        for (pass = 0; pass < 2; pass++) {
            for (index = 0; index < game->object_count; index++) {
                const ps_object *object = &game->objects[index];

                if (object->type != PS_OBJECT_NONE && object->visible
                        && (object->type == PS_OBJECT_STEAM) == (pass == 0))
                    draw_object(screen, object);
            }
            if (pass == 0)
                for (index = 0; index < screen->vent_count; index++)
                    blit(screen->work, &ps_vent_front,
                         screen->vents[index].left,
                         screen->vents[index].top, 0, ps_vent_front.height);
        }
    }
    draw_bloom(screen, game);
    if (game->has_player && game->player_visible)
        draw_sprite(screen, game->player_sprite % SPRITE_COUNT,
                    game->player_x, game->player_y,
                    game->player_soil ? unit_y(game->player_soil)
                    : PS_SCREEN_HEIGHT);
    draw_sparks(screen, game);
    draw_messages(screen, game);
    merge_dirty(screen);
}
