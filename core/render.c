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

/* whether a picture stands on something: then its bottom is placed */
static int stands(int picture)
{
    switch (picture) {
    case PIC_FERN:
    case PIC_CAN:
    case PIC_BED:
    case PIC_SCOPE:
    case PIC_VENT:
    case PIC_THORN:
        return 1;
    default:
        return 0;
    }
}

/* units: the height of each picture in the original */
static const unsigned char picture_height[PIC_COUNT] = {
    32, 24, 32, 40, 32, 32, 40, 24, 32,
    12, 16, 16, 50, 28, 64,
    16, 16, 14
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
    blit(bitmap, art, left, top, 0, art->height);
    return art_rect(art, left, top, art->height);
}

/* column, y, columns, height in units to pixels */
static ps_rect area_rect(const unsigned char *area)
{
    return make_rect(unit_x(area[0] * 8), unit_y(area[1]),
                     unit_x((area[0] + area[2]) * 8),
                     unit_y(area[1] + area[3]));
}

/* a thread or chain: a line down the middle of each column */
static void draw_chain(unsigned short *bitmap, const unsigned char *area)
{
    int column;

    for (column = 0; column < area[2]; column++) {
        int x = (unit_x((area[0] + column) * 8)
                 + unit_x((area[0] + column + 1) * 8)) / 2 - 1;

        fill_white(bitmap, make_rect(x, unit_y(area[1]), x + 2,
                                     unit_y(area[1] + area[3])));
    }
}

static void draw_room(unsigned short *bitmap, const ps_game *game,
                      const unsigned char *room);

static void draw_command(unsigned short *bitmap, const ps_game *game,
                         int command, const unsigned char *a)
{
    unsigned char area[4];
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
        draw_picture(bitmap, a[0] % PIC_COUNT, a[1] * 8, a[2]);
        break;
    case C_THORN:
    case C_HANG:
        for (index = 0; index < a[2]; index++)
            draw_picture(bitmap, command == C_THORN ? PIC_THORN : PIC_HANG,
                         (a[0] + 2 * index) * 8, a[1]);
        break;
    case C_STEAM:
        if (a[2] < 239)         /* else the steam is from the room below */
            draw_picture(bitmap, PIC_VENT, a[0] * 8, a[2] - 11);
        break;
    case C_DRAFT:
        fill(bitmap, area_rect(a + 1), ps_patterns[PATTERN_DRAFT]);
        break;
    case C_SPIDER:
        area[0] = a[0];
        area[1] = 24;
        area[2] = 1;
        area[3] = (unsigned char)(a[2] - 24);
        draw_chain(bitmap, area);
        break;
    case C_BED:
        draw_picture(bitmap, PIC_BED, a[0] * 8, a[1]);
        break;
    default:
        break;
    }
}

static void draw_room(unsigned short *bitmap, const ps_game *game,
                      const unsigned char *room)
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
    draw_label(bitmap,
               PS_SCREEN_WIDTH - 8 - text_width(PS_VERSION_TEXT, SMALL),
               30, PS_VERSION_TEXT, SMALL);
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

static void draw_sprite(ps_screen *screen, int sprite, long x, long y)
{
    const ps_art *art = &ps_sprites[sprite];
    int left = fixed_x(x);
    int top = fixed_y(y);

    blit(screen->work, art, left, top, 0, art->height);
    add_drawn(screen, art_rect(art, left, top, art->height));
}

/* a line of text in a framed box, in the middle of the screen */
static void draw_message(ps_screen *screen, int y, const char *text)
{
    int x = centred(text, LARGE);
    ps_rect box = make_rect(x - 8, y - 5,
                            x + text_width(text, LARGE) + 6, y + 20);

    fill_black(screen->work, box);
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
        draw_message(screen, unit_y(72), "THE BED NEEDS MORE LIGHT");
        break;
    case PS_MESSAGE_PAUSED:
        draw_message(screen, unit_y(104), "PAUSED");
        break;
    case PS_MESSAGE_GAME_OVER:
        draw_message(screen, unit_y(104), "NO SEEDS LEFT");
        break;
    case PS_MESSAGE_ROOTED:
        draw_message(screen, unit_y(86), "YOUR SEED TAKES ROOT");
        if (game->message_level < ps_level_count) {
            next_level_text(text, game->message_level);
            draw_message(screen, unit_y(105), text);
        }
        break;
    case PS_MESSAGE_WON:
        draw_message(screen, unit_y(86), "THE WHOLE GARDEN BLOOMS");
        draw_message(screen, unit_y(105),
                     "FROM ONE SEED, A GARDEN AGAIN.");
        break;
    default:
        break;
    }
    if (game->prompt)
        draw_message(screen, unit_y(126), "PRESS SPACE");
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
    int ground = unit_y(PS_PLOT_TOP + 64);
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

/* everything that does not move, from scratch */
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
    if (screen->is_fresh || screen->room_serial != game->room_serial) {
        draw_background(screen, game);
        if (game->mode == PS_MODE_TITLE) {
            title_changed(screen, game);
            draw_title_choices(screen, game);
        }
    } else {
        /* take the old sprites away */
        for (index = 0; index < screen->drawn_count; index++) {
            copy(screen->work, screen->background, screen->drawn[index]);
            add_dirty(screen, screen->drawn[index]);
        }
        screen->drawn_count = 0;
        /* what became part of the room */
        for (; screen->decal_count < game->decal_count;
                screen->decal_count++) {
            const ps_decal *decal = &game->decals[screen->decal_count];
            ps_rect rect = draw_picture(screen->background, decal->picture,
                                        decal->x, decal->y);

            copy(screen->work, screen->background, rect);
            add_dirty(screen, rect);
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

    if (!game->hide_objects) {
        for (index = 0; index < game->object_count; index++) {
            const ps_object *object = &game->objects[index];

            if (object->type != PS_OBJECT_NONE && object->visible)
                draw_sprite(screen, object->sprite % SPRITE_COUNT,
                            object->x, object->y);
        }
    }
    draw_bloom(screen, game);
    if (game->has_player && game->player_visible)
        draw_sprite(screen, game->player_sprite % SPRITE_COUNT,
                    game->player_x, game->player_y);
    draw_messages(screen, game);
    merge_dirty(screen);
}
