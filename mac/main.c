/*
 * Puffseed for the classic Macintosh - the Macintosh layer.
 *
 * The game itself is in core/, which knows nothing about the Mac. This
 * file gives it a screen, keys, sound, a menu bar and a file for the
 * best scores. Only Toolbox calls that System 6 has, and plain 68000
 * code.
 *
 * The screen: the game draws into a bitmap of its own (core/render.c)
 * and lists what changed. On a black and white screen those areas are
 * copied straight into screen memory, because CopyBits is too slow for
 * that on a Classic II. On any other screen CopyBits does it.
 *
 * Sound: started and never waited for.
 *
 * Apple events: under System 7 another program, such as the Finder at
 * Shut Down, tells the game to quit with one. System 6 has none.
 *
 * Time: a frame is two ticks, 1/30 second. If the machine is too slow
 * to draw them all, the game still runs at its speed and draws fewer.
 */

#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Fonts.h>
#include <Dialogs.h>
#include <TextEdit.h>
#include <Events.h>
#include <Memory.h>
#include <OSUtils.h>
#include <ToolUtils.h>
#include <Resources.h>
#include <Files.h>
#include <Sound.h>
#include <Devices.h>
#include <Gestalt.h>
#include <AppleEvents.h>

#include "../core/puffseed.h"
#include "../core/render.h"
#include "screen_saver.h"

#define TICKS_PER_FRAME 2
#define MOST_FRAMES_AT_ONCE 3   /* when the drawing cannot keep up */

/* Low-memory globals, used directly so that old headers suffice. */
#define LOW_MEM_MBAR_HEIGHT (*(short *)0x0BAA)
#define LOW_MEM_GRAY_REGION (*(RgnHandle *)0x09EE)
#define LOW_MEM_MMU_32_BIT (*(unsigned char *)0x0CB2)   /* addressing */

/* constants that Retro68's headers do not have */
#define INIT_MONO 0x80L                 /* a sound channel in mono */
#define SUSPEND_RESUME_MESSAGE 1        /* in the top byte of an osEvt */
#define RESUME_FLAG 1
#define TOOLBOX_TRAP 1                  /* a trap type */
#define APPLE_EVENTS_PRESENT_BIT 0      /* of gestaltAppleEventsAttr */

enum { MENU_APPLE = 128, MENU_GAME = 129 };
enum { ITEM_ABOUT = 1 };
enum { ITEM_SOUND = 1, ITEM_SPEED = 2, ITEM_GUIDES = 3, ITEM_QUIT = 5 };
enum { ALERT_ABOUT = 128 };
#define SOUND_RESOURCE_BASE 128
#define SOUND_HEADER_OFFSET 20  /* of the sound header in a resource */

#define CREATOR 'PfSd'
#define PREFERENCES_TYPE 'pref'
#define PREFERENCES_NAME "\pPuffseed Preferences"
#define PREFERENCES_MAGIC 0x50665364L   /* 'PfSd' */

/* What is kept between runs. */
typedef struct {
    long magic;
    short version;
    unsigned short best_score[PS_DIFFICULTIES];
    unsigned char difficulty;
    unsigned char sound_on;
} preferences;

/* Virtual key codes and the game's keys. The Plus has its own arrows. */
static const struct {
    unsigned char code;
    unsigned char key;
} key_table[] = {
    { 0x7B, PS_KEY_LEFT }, { 0x7C, PS_KEY_RIGHT },
    { 0x7E, PS_KEY_UP }, { 0x7D, PS_KEY_DOWN },
    { 0x46, PS_KEY_LEFT }, { 0x42, PS_KEY_RIGHT },
    { 0x4D, PS_KEY_UP }, { 0x48, PS_KEY_DOWN },
    { 0x00, PS_KEY_LEFT }, { 0x02, PS_KEY_RIGHT },      /* A D */
    { 0x0D, PS_KEY_UP }, { 0x01, PS_KEY_DOWN },         /* W S */
    { 0x31, PS_KEY_FIRE }, { 0x24, PS_KEY_FIRE },       /* space, return */
    { 0x23, PS_KEY_PAUSE }, { 0x35, PS_KEY_ESCAPE },    /* P, escape */
    { 0x38, PS_KEY_SHIFT }, { 0x3C, PS_KEY_SHIFT }
};
#define KEY_COUNT (sizeof key_table / sizeof key_table[0])

/* the digits 0 to 9 on the main keys and on the keypad */
static const unsigned char digit_codes[2][10] = {
    { 0x1D, 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1A, 0x1C, 0x19 },
    { 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5B, 0x5C }
};

static ps_game *game;
static ps_screen *screen;
static WindowPtr game_window;
static BitMap work_bits;        /* the game's bitmap, for CopyBits */
static Rect play_rect;          /* the play area on the screen */

/* straight to screen memory, when the screen is black and white */
static Boolean screen_is_direct;
static Boolean screen_needs_32_bit;     /* switch addressing to reach it */
static Boolean screen_is_clear = true;  /* nothing in front, this frame */
static RgnHandle covered_region;
static Ptr screen_base;
static long screen_row_bytes;

static Boolean menu_bar_hidden;
static short menu_bar_height;
static RgnHandle menu_bar_region;
static Boolean cursor_hidden;
static Boolean in_foreground = true;
static Boolean has_wait_next_event;
static Boolean has_gestalt;
static Boolean has_apple_events;         /* System 7 */
static Boolean saver_was_asleep;
static Boolean running = true;

/* the speed meter: frames drawn and frames played in the last second */
static Boolean speed_shown;
static short frames_drawn, frames_played;
static short shown_drawn, shown_played;
static long speed_second_tick;

/* rulers and the room's number, for changing rooms: ps_show_guides */
static Boolean guides_shown;

static unsigned keys_tapped;    /* pressed since the last frame */
static Boolean keys_ignored;    /* after a dialog, until all are up */
static int digit_typed;

static preferences saved;
static Boolean was_on_title = true;     /* in the frame before */
static Boolean sound_on = true;
static SndChannelPtr sound_channel;
static Handle sounds[PS_SOUND_COUNT];
static long sound_ticks[PS_SOUND_COUNT];    /* how long each one is */
static int sound_playing;
static long sound_end_tick;

/* ---------------------------------------------------------------- */
/* The screen                                                        */
/* ---------------------------------------------------------------- */

/* Finds out whether the play area can be written to directly. */
static void find_screen(void)
{
    SysEnvRec environment;
    Rect bounds = qd.screenBits.bounds;
    short left, top;

    screen_base = qd.screenBits.baseAddr;
    screen_row_bytes = qd.screenBits.rowBytes;
    screen_is_direct = true;
    if (SysEnvirons(1, &environment) == noErr && environment.hasColorQD) {
        PixMapHandle pixels = (*GetMainDevice())->gdPMap;

        screen_base = (*pixels)->baseAddr;
        screen_row_bytes = (*pixels)->rowBytes & 0x3FFF;
        screen_is_direct = (*pixels)->pixelSize == 1;
        /*
         * The screen of a Classic II is at an address that does not
         * fit in 24 bits. With 32 bit addressing on, it can be written
         * to as it is. Without, the addressing has to be switched for
         * the time of each copy, as QuickDraw does.
         */
        screen_needs_32_bit = !LOW_MEM_MMU_32_BIT
            && ((unsigned long)screen_base >> 24) != 0;
    }
    /* whole words, so that copies are simple */
    left = ((bounds.right - bounds.left - PS_SCREEN_WIDTH) / 2) & ~15;
    top = (bounds.bottom - bounds.top - PS_SCREEN_HEIGHT) / 2;
    if (left < 0 || top < 0) {
        left = top = 0;
        screen_is_direct = false;       /* a screen that is too small */
    }
    SetRect(&play_rect, left, top, left + PS_SCREEN_WIDTH,
            top + PS_SCREEN_HEIGHT);

    work_bits.baseAddr = (Ptr)screen->work;
    work_bits.rowBytes = PS_ROW_WORDS * 2;
    SetRect(&work_bits.bounds, 0, 0, PS_SCREEN_WIDTH, PS_SCREEN_HEIGHT);
}

/*
 * Whether nothing lies in front of the play area. Writing to screen
 * memory goes past the Window Manager, so it would also paint over a
 * screen saver, a desk accessory or an alert. The window's visible
 * region tells: when a part of the play area is missing from it, the
 * frame is left to QuickDraw, which clips. The corners are left out of
 * the question, because the screen's rounded corners are never visible.
 */
static Boolean play_area_is_clear(void)
{
    Rect inner = play_rect;
    Boolean clear;

    if (covered_region == NULL)
        covered_region = NewRgn();
    InsetRect(&inner, 8, 8);
    /* the menu bar covers the top on the title; show_rect knows that */
    if (!menu_bar_hidden && inner.top < menu_bar_height)
        inner.top = menu_bar_height;
    RectRgn(covered_region, &inner);
    DiffRgn(covered_region, game_window->visRgn, covered_region);
    clear = EmptyRgn(covered_region);
    return clear;
}

/* a word of the play area in screen memory */
static unsigned short *screen_word(short row, short word)
{
    return (unsigned short *)(
        screen_base + (play_rect.top + row) * screen_row_bytes
        + (play_rect.left >> 3)) + word;
}

/*
 * Whether a screen saver has taken the screen. It does that without
 * changing any window's visible region ("After Dark does not draw into
 * a window"), so the test above cannot see it, and the game would go
 * on painting its moving parts into the saver's picture. The saver
 * says so itself, through Gestalt. Without a saver the selector does
 * not exist, and that is an answer too.
 */
static Boolean screen_saver_is_asleep(void)
{
    long attributes = 0;

    if (!has_gestalt)
        return false;
    if (Gestalt(SCREEN_SAVER_ATTRIBUTES, &attributes) != noErr)
        return false;
    return saver_has_the_screen(attributes);
}

/* Copies a part of the game's bitmap to the screen. */
static void show_rect(const ps_rect *changed)
{
    ps_rect part = *changed;
    short first_row = 0;

    /* never over the menu bar */
    if (!menu_bar_hidden && play_rect.top < menu_bar_height)
        first_row = menu_bar_height - play_rect.top;
    if (part.top < first_row)
        part.top = first_row;
    if (part.top >= part.bottom)
        return;

    if (screen_is_direct && screen_is_clear) {
        short first = part.left >> 4;
        short count = ((part.right - 1) >> 4) - first + 1;
        short row;
        char mode = 1;          /* 32 bit addressing */

        if (screen_needs_32_bit)
            SwapMMUMode(&mode);

        for (row = part.top; row < part.bottom; row++) {
            unsigned short *from = screen->work + row * PS_ROW_WORDS + first;
            unsigned short *to = screen_word(row, first);
            short word = count;

            while (word--)
                *to++ = *from++;
        }
        if (screen_needs_32_bit)
            SwapMMUMode(&mode);
    } else {
        Rect source, target;

        SetRect(&source, part.left & ~15, part.top,
                ((part.right + 15) & ~15), part.bottom);
        target = source;
        OffsetRect(&target, play_rect.left, play_rect.top);
        SetPort(game_window);
        CopyBits(&work_bits, &game_window->portBits, &source, &target,
                 srcCopy, NULL);
    }
}

static void show_changes(void)
{
    short index;

    for (index = 0; index < screen->dirty_count; index++)
        show_rect(&screen->dirty[index]);
}

/* the window's own drawing, for update events: QuickDraw clips it */
static void draw_window(void)
{
    Rect all = work_bits.bounds;

    SetPort(game_window);
    FillRect(&game_window->portRect, &qd.black);
    CopyBits(&work_bits, &game_window->portBits, &all, &play_rect,
             srcCopy, NULL);
}

/*
 * The speed meter, in the bottom left corner: how many frames were
 * drawn and how many the game played in the last second. Both are 30
 * when the machine keeps up. QuickDraw draws it; that is slow, but it
 * happens once a second.
 */
static void draw_speed(void)
{
    Rect box;
    Str255 text;

    SetRect(&box, play_rect.left + 2, play_rect.bottom - 13,
            play_rect.left + 76, play_rect.bottom - 1);
    SetPort(game_window);
    EraseRect(&box);
    TextFont(4);
    TextSize(9);
    MoveTo(box.left + 3, box.bottom - 3);
    NumToString(shown_drawn, text);
    DrawString(text);
    DrawString("\p of ");
    NumToString(shown_played, text);
    DrawString(text);
    /* how the screen is written: directly, or by QuickDraw */
    DrawString(screen_is_direct && screen_is_clear ? "\p D" : "\p Q");
}

static void count_speed(short frames)
{
    long now = TickCount();
    short index;

    frames_drawn++;
    frames_played += frames;
    if (now - speed_second_tick >= 60) {
        shown_drawn = frames_drawn;
        shown_played = frames_played;
        frames_drawn = frames_played = 0;
        speed_second_tick = now;
        if (speed_shown)
            draw_speed();
        return;
    }
    if (!speed_shown)
        return;
    /* the game may have drawn over the meter */
    for (index = 0; index < screen->dirty_count; index++) {
        const ps_rect *changed = &screen->dirty[index];

        if (changed->left < 80 && changed->bottom > PS_SCREEN_HEIGHT - 14) {
            draw_speed();
            return;
        }
    }
}

static void set_cursor_hidden(Boolean hidden)
{
    if (hidden == cursor_hidden)
        return;
    cursor_hidden = hidden;
    if (hidden)
        HideCursor();
    else
        ShowCursor();
}

/*
 * The menu bar is there on the title and hidden while a game is on, so
 * that the game has the whole screen of a compact Mac. Hiding it means
 * telling the Window Manager that the desktop includes its area.
 */
static void set_menu_bar_hidden(Boolean hidden)
{
    Rect bar = qd.screenBits.bounds;

    if (hidden == menu_bar_hidden || menu_bar_height <= 0)
        return;
    menu_bar_hidden = hidden;
    bar.bottom = bar.top + menu_bar_height;
    if (hidden) {
        if (menu_bar_region == NULL) {
            menu_bar_region = NewRgn();
            RectRgn(menu_bar_region, &bar);
        }
        LOW_MEM_MBAR_HEIGHT = 0;
        UnionRgn(LOW_MEM_GRAY_REGION, menu_bar_region,
                 LOW_MEM_GRAY_REGION);
    } else {
        DiffRgn(LOW_MEM_GRAY_REGION, menu_bar_region,
                LOW_MEM_GRAY_REGION);
        LOW_MEM_MBAR_HEIGHT = menu_bar_height;
    }
    /*
     * The window covers the whole screen already; only what is visible
     * of it has to be worked out anew. Hiding the window and showing it
     * again did that too, but it showed the desktop and then a white
     * window for a moment. The game draws the whole picture itself when
     * it goes from the title to a room or back.
     */
    CalcVis((WindowPeek)game_window);
    if (!hidden)
        DrawMenuBar();
}

/* ---------------------------------------------------------------- */
/* Sound                                                             */
/* ---------------------------------------------------------------- */

static void open_sound(void)
{
    short index;

    for (index = 1; index < PS_SOUND_COUNT; index++) {
        Handle sound = GetResource('snd ', SOUND_RESOURCE_BASE + index);

        if (sound == NULL)
            continue;           /* too little memory: it stays silent */
        MoveHHi(sound);
        HLock(sound);
        sounds[index] = sound;
        /* 42 bytes of headers, then 11127 samples a second */
        sound_ticks[index] = (GetHandleSize(sound) - 42) * 60 / 11127 + 2;
    }
    if (SndNewChannel(&sound_channel, sampledSynth, INIT_MONO, NULL)
            != noErr)
        sound_channel = NULL;
}

static void stop_sound(void)
{
    SndCommand command;

    if (sound_channel == NULL || sound_playing == PS_SOUND_NONE)
        return;
    command.cmd = flushCmd;
    command.param1 = 0;
    command.param2 = 0;
    SndDoImmediate(sound_channel, &command);
    command.cmd = quietCmd;
    SndDoImmediate(sound_channel, &command);
    sound_playing = PS_SOUND_NONE;
}

/*
 * Starts a sound without waiting for it. Phrases and tunes cut short
 * what is playing. A mote may replace a puff, but neither of them ever
 * replaces a phrase or a tune, and a puff waits for everything.
 * A sound that the game marks with PS_SOUND_AFTER cuts nothing short:
 * the channel plays it when what it has is over, so the chimes of the
 * planting follow each other and the phrase follows the last of them.
 */
static void play_sound(int marked_sound)
{
    int sound = marked_sound & ~PS_SOUND_AFTER;
    long now = TickCount();
    SndCommand command;

    if (!sound_on || sound_channel == NULL || sounds[sound] == NULL)
        return;
    if (sound_playing != PS_SOUND_NONE && now >= sound_end_tick)
        sound_playing = PS_SOUND_NONE;
    if ((marked_sound & PS_SOUND_AFTER) && sound_playing != PS_SOUND_NONE) {
        command.cmd = bufferCmd;
        command.param1 = 0;
        command.param2 = (long)(*sounds[sound] + SOUND_HEADER_OFFSET);
        if (SndDoCommand(sound_channel, &command, true) != noErr)
            return;
        sound_playing = sound;
        sound_end_tick += sound_ticks[sound];
        return;
    }
    if (sound == PS_SOUND_PUFF && sound_playing != PS_SOUND_NONE)
        return;
    if (sound == PS_SOUND_MOTE && sound_playing != PS_SOUND_NONE
            && sound_playing < PS_SOUND_PUFF)
        return;
    stop_sound();
    /*
     * Not SndPlay: with a channel of its own, some versions of the
     * Sound Manager refuse a resource that names its synthesizer. The
     * sound header is at a fixed place in the resources of sounds.r.
     */
    command.cmd = bufferCmd;
    command.param1 = 0;
    command.param2 = (long)(*sounds[sound] + SOUND_HEADER_OFFSET);
    if (SndDoCommand(sound_channel, &command, true) != noErr)
        return;
    sound_playing = sound;
    sound_end_tick = now + sound_ticks[sound];
}

static void close_sound(void)
{
    if (sound_channel != NULL)
        SndDisposeChannel(sound_channel, true);
    sound_channel = NULL;
}

/* ---------------------------------------------------------------- */
/* The best scores                                                   */
/* ---------------------------------------------------------------- */

/* the System Folder, where preferences live in System 6 and 7 */
static short preferences_volume(void)
{
    SysEnvRec environment;

    if (SysEnvirons(1, &environment) != noErr)
        return 0;
    return environment.sysVRefNum;
}

static void load_preferences(void)
{
    preferences found;
    short file, index;
    long count = sizeof found;

    saved.magic = PREFERENCES_MAGIC;
    saved.version = 1;
    saved.difficulty = 1;
    saved.sound_on = 1;
    if (FSOpen(PREFERENCES_NAME, preferences_volume(), &file) != noErr)
        return;
    if (FSRead(file, &count, &found) == noErr && count == sizeof found
            && found.magic == PREFERENCES_MAGIC && found.version == 1
            && found.difficulty < PS_DIFFICULTIES)
        saved = found;
    FSClose(file);
    for (index = 0; index < PS_DIFFICULTIES; index++)
        game->best_score[index] = saved.best_score[index];
    game->difficulty = saved.difficulty;
    sound_on = saved.sound_on != 0;
}

/* Writes the file if something in it changed. */
static void save_preferences(void)
{
    preferences now = saved;
    short volume = preferences_volume();
    short file, index;
    long count = sizeof now;
    Boolean changed = false;

    for (index = 0; index < PS_DIFFICULTIES; index++) {
        if (now.best_score[index] != game->best_score[index])
            changed = true;
        now.best_score[index] = game->best_score[index];
    }
    if (now.difficulty != game->difficulty
            || (now.sound_on != 0) != sound_on)
        changed = true;
    now.difficulty = game->difficulty;
    now.sound_on = sound_on;
    if (!changed)
        return;
    Create(PREFERENCES_NAME, volume, CREATOR, PREFERENCES_TYPE);
    if (FSOpen(PREFERENCES_NAME, volume, &file) != noErr)
        return;
    if (SetEOF(file, 0) == noErr
            && FSWrite(file, &count, &now) == noErr)
        saved = now;
    FSClose(file);
    FlushVol(NULL, volume);
}

/* ---------------------------------------------------------------- */
/* Menus and events                                                  */
/* ---------------------------------------------------------------- */

static void check_menu_items(void)
{
    CheckItem(GetMenuHandle(MENU_GAME), ITEM_SOUND, sound_on);
    CheckItem(GetMenuHandle(MENU_GAME), ITEM_SPEED, speed_shown);
    CheckItem(GetMenuHandle(MENU_GAME), ITEM_GUIDES, guides_shown);
}

static void open_menus(void)
{
    MenuHandle apple = GetMenu(MENU_APPLE);

    InsertMenu(apple, 0);
    AppendResMenu(apple, 'DRVR');
    InsertMenu(GetMenu(MENU_GAME), 0);
    check_menu_items();
    DrawMenuBar();
}

static void about(void)
{
    set_cursor_hidden(false);
    InitCursor();
    Alert(ALERT_ABOUT, NULL);
    /* the key that closed it is not for the game */
    FlushEvents(keyDownMask | keyUpMask | autoKeyMask, 0);
    keys_tapped = 0;
    keys_ignored = true;
}

static void do_menu(long choice)
{
    short menu = HiWord(choice);
    short item = LoWord(choice);
    Str255 name;

    if (menu == MENU_APPLE) {
        if (item == ITEM_ABOUT) {
            about();
        } else {
            GetMenuItemText(GetMenuHandle(MENU_APPLE), item, name);
            OpenDeskAcc(name);
        }
    } else if (menu == MENU_GAME) {
        if (item == ITEM_SOUND) {
            sound_on = !sound_on;
            if (!sound_on)
                stop_sound();
            check_menu_items();
        } else if (item == ITEM_SPEED) {
            speed_shown = !speed_shown;
            check_menu_items();
            if (!speed_shown)
                InvalRect(&game_window->portRect);
        } else if (item == ITEM_GUIDES) {
            guides_shown = !guides_shown;
            ps_show_guides(screen, guides_shown);
            check_menu_items();
        } else if (item == ITEM_QUIT) {
            running = false;
        }
    }
    HiliteMenu(0);
}

static void key_pressed(const EventRecord *event)
{
    unsigned char code = (event->message & keyCodeMask) >> 8;
    unsigned index;

    if (event->modifiers & cmdKey) {
        if (event->what == keyDown)
            do_menu(MenuKey(event->message & charCodeMask));
        return;
    }
    if (event->what != keyDown)
        return;                 /* a key that repeats is still held */
    for (index = 0; index < KEY_COUNT; index++)
        if (key_table[index].code == code)
            keys_tapped |= key_table[index].key;
    for (index = 0; index < 10; index++)
        if (digit_codes[0][index] == code || digit_codes[1][index] == code)
            digit_typed = '0' + index;
}

/* the keys that are down now, and those that were since the last frame */
static unsigned read_keys(void)
{
    unsigned char map[16];
    unsigned keys = keys_tapped;
    unsigned index;

    GetKeys((void *)map);
    for (index = 0; index < KEY_COUNT; index++) {
        unsigned char code = key_table[index].code;

        if (map[code >> 3] & (1 << (code & 7)))
            keys |= key_table[index].key;
    }
    keys_tapped = 0;
    if (keys_ignored) {
        /* until the keys held when a dialog closed are let go */
        if (keys == 0)
            keys_ignored = false;
        return 0;
    }
    return keys;
}

/* A game that is on pauses when the player looks away. */
static void pause_game(void)
{
    if (game->mode != PS_MODE_PLAY)
        return;
    ps_frame(game, PS_KEY_PAUSE, 0);
    ps_render(screen, game);
}

static void set_foreground(Boolean foreground)
{
    in_foreground = foreground;
    if (foreground) {
        set_cursor_hidden(menu_bar_hidden);
        return;
    }
    pause_game();
    stop_sound();
    set_cursor_hidden(false);
}

/*
 * The four Apple events that System 7 requires. The game has no
 * documents, so it opens and prints none. Quitting only ends the main
 * loop, as the menu's Quit does: the way out of main saves the
 * preferences, closes the sound and gives the menu bar back. The event
 * comes while the game is in the background, where no frame runs, so
 * it cannot go through the game's own quit flag.
 */
static pascal OSErr open_application_event(const AppleEvent *event,
                                           AppleEvent *reply,
                                           int32_t refcon)
{
    return noErr;
}

static pascal OSErr document_event(const AppleEvent *event,
                                   AppleEvent *reply, int32_t refcon)
{
    return errAEEventNotHandled;
}

static pascal OSErr quit_application_event(const AppleEvent *event,
                                           AppleEvent *reply,
                                           int32_t refcon)
{
    running = false;
    return noErr;
}

/*
 * Every call of the Apple Event Manager is behind has_apple_events:
 * under System 6 it is an unimplemented trap.
 */
static void install_apple_events(void)
{
    long attributes;

    if (!has_gestalt
            || Gestalt(gestaltAppleEventsAttr, &attributes) != noErr
            || !(attributes & (1L << APPLE_EVENTS_PRESENT_BIT)))
        return;
    has_apple_events = true;
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                          NewAEEventHandlerUPP(open_application_event),
                          0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                          NewAEEventHandlerUPP(document_event), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,
                          NewAEEventHandlerUPP(document_event), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                          NewAEEventHandlerUPP(quit_application_event),
                          0, false);
}

static void handle_event(EventRecord *event)
{
    WindowPtr window;

    switch (event->what) {
    case mouseDown:
        switch (FindWindow(event->where, &window)) {
        case inMenuBar:
            do_menu(MenuSelect(event->where));
            break;
        case inSysWindow:
            SystemClick(event, window);
            break;
        case inContent:
            if (window != FrontWindow())
                SelectWindow(window);
            break;
        default:
            break;
        }
        break;
    case keyDown:
    case autoKey:
        key_pressed(event);
        break;
    case updateEvt:
        if ((WindowPtr)event->message == game_window) {
            BeginUpdate(game_window);
            draw_window();
            EndUpdate(game_window);
        }
        break;
    case osEvt:
        if (((event->message >> 24) & 0xFF) == SUSPEND_RESUME_MESSAGE)
            set_foreground((event->message & RESUME_FLAG) != 0);
        break;
    case kHighLevelEvent:
        if (has_apple_events)
            AEProcessAppleEvent(event);
        break;
    default:
        break;
    }
}

/* ---------------------------------------------------------------- */

static void start_toolbox(void)
{
    MaxApplZone();
    MoreMasters();
    MoreMasters();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
    has_wait_next_event =
        NGetTrapAddress(0xA860, TOOLBOX_TRAP)           /* _WaitNextEvent */
        != NGetTrapAddress(0xA89F, TOOLBOX_TRAP);       /* _Unimplemented */
    has_gestalt =
        NGetTrapAddress(0xA1AD, 0)                      /* _Gestalt */
        != NGetTrapAddress(0xA89F, TOOLBOX_TRAP);
}

/* One step of the game: the frames that are due, then the picture. */
static void run_frames(short frames)
{
    unsigned keys = read_keys();
    short frame, index;

    for (frame = 0; frame < frames; frame++) {
#ifdef PS_PLANT_AT_START
        /*
         * For the emulator, which cannot play to a bed: the first level
         * starts by itself, the seed is kept safe until its phrase is
         * over, then it is put on the bed with 12 of the 18 motes.
         * cmake -DCMAKE_C_FLAGS=-DPS_PLANT_AT_START
         */
        {
            static short plant_frames = 0;
            short mote;

            if (plant_frames < 32000)
                plant_frames++;
            if (plant_frames == 60)
                ps_start_level_at(game, 0);
            if (plant_frames > 60 && game->mode == PS_MODE_PLAY) {
                game->grace = 40;
                game->settle = 0;
                if (plant_frames == 300) {
                    for (mote = 0; mote < 12; mote++)
                        game->motes[mote * 3 / 2] = 1;
                    game->mote_count = 12;
                }
                if (plant_frames >= 300)
                    ps_place(game, 3, 328, 186);
            }
        }
#endif
        ps_frame(game, keys, digit_typed);
        digit_typed = 0;
        for (index = 0; index < game->sound_count; index++)
            play_sound(game->sounds[index]);
        if (game->quit)
            running = false;
        /*
         * The file is written when a game starts or ends, never while
         * the player chooses on the title: a disk takes long enough to
         * stall the picture.
         */
        if ((game->mode == PS_MODE_TITLE) != was_on_title) {
            was_on_title = game->mode == PS_MODE_TITLE;
            save_preferences();     /* does nothing when nothing changed */
        }
    }
    /* the menu bar belongs to the title */
    if (menu_bar_hidden != (game->mode != PS_MODE_TITLE)) {
        set_menu_bar_hidden(game->mode != PS_MODE_TITLE);
        set_cursor_hidden(menu_bar_hidden);
    }
    ps_render(screen, game);
    screen_is_clear = !screen_is_direct || play_area_is_clear();
    show_changes();
    count_speed(frames);
}

int main(void)
{
    EventRecord event;
    long next_frame_tick;
    Rect bounds;

    start_toolbox();
    game = (ps_game *)NewPtr(sizeof *game);
    screen = (ps_screen *)NewPtr(sizeof *screen);
    if (game == NULL || screen == NULL) {
        SysBeep(10);
        return 1;
    }
    ps_start(game);
    ps_screen_start(screen);
    load_preferences();
    install_apple_events();
    menu_bar_height = LOW_MEM_MBAR_HEIGHT;
    open_menus();
    open_sound();
    find_screen();

    bounds = qd.screenBits.bounds;
    game_window = NewWindow(NULL, &bounds, "\pPuffseed", true, plainDBox,
                            (WindowPtr)-1L, false, 0L);
    SetPort(game_window);
    /* the title's sound, which ps_start asked for before there was one */
    play_sound(PS_SOUND_TITLE);
    ps_render(screen, game);
    draw_window();
#ifdef PS_ABOUT_AT_START
    /* for a picture of the About box from the emulator, which cannot
       choose from a menu: cmake -DCMAKE_C_FLAGS=-DPS_ABOUT_AT_START */
    about();
#endif
    ValidRect(&game_window->portRect);

    next_frame_tick = TickCount();
    while (running) {
        long now;
        short frames;

        Boolean saver_is_asleep = screen_saver_is_asleep();

        SystemTask();
        if (saver_is_asleep != saver_was_asleep) {
            saver_was_asleep = saver_is_asleep;
            if (saver_is_asleep) {
                /* nobody is looking: a game waits, and all is quiet */
                pause_game();
                stop_sound();
            } else {
                /*
                 * The screen is the game's again. The key that woke the
                 * saver is not meant for the game.
                 */
                draw_window();
                FlushEvents(keyDownMask | autoKeyMask, 0);
                keys_ignored = true;
            }
        }
        if (saver_is_asleep || !in_foreground
                || FrontWindow() != game_window) {
            /* someone else's turn: wait for events, draw nothing */
            if (has_wait_next_event) {
                if (WaitNextEvent(everyEvent, &event, 20, NULL))
                    handle_event(&event);
            } else if (GetNextEvent(everyEvent, &event)) {
                handle_event(&event);
            }
            next_frame_tick = TickCount();
            continue;
        }
        while (GetNextEvent(everyEvent, &event))
            handle_event(&event);

        /* wait for the tick counter, never with a delay loop */
        while (TickCount() < next_frame_tick)
            ;
        now = TickCount();
        frames = 1 + (now - next_frame_tick) / TICKS_PER_FRAME;
        if (frames > MOST_FRAMES_AT_ONCE) {
            frames = MOST_FRAMES_AT_ONCE;
            next_frame_tick = now;
        }
        next_frame_tick += (long)frames * TICKS_PER_FRAME;
        run_frames(frames);
    }

    save_preferences();
    stop_sound();
    close_sound();
    set_cursor_hidden(false);
    DisposeWindow(game_window);
    if (menu_bar_hidden) {
        DiffRgn(LOW_MEM_GRAY_REGION, menu_bar_region, LOW_MEM_GRAY_REGION);
        LOW_MEM_MBAR_HEIGHT = menu_bar_height;
        DrawMenuBar();
    }
    FlushEvents(everyEvent, 0);
    return 0;
}
