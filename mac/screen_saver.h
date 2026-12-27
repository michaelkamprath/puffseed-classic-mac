/*
 * What a screen saver tells an application through Gestalt.
 *
 * After Dark 2.0 began it and others follow it (Basic Black, DarkSide,
 * Sleeper...): the selector 'SAVR' answers with the bits below. This
 * file has no Toolbox in it, so that the tests can read the answers
 * that the real machine gave.
 */
#ifndef PUFFSEED_SCREEN_SAVER_H
#define PUFFSEED_SCREEN_SAVER_H

#define SCREEN_SAVER_ATTRIBUTES 0x53415652L     /* 'SAVR' */
#define SAVER_TURNED_ON (1L << 0)
#define SAVER_ASLEEP (1L << 1)          /* it has the screen now */
#define SAVER_DEMO_MODE (1L << 2)       /* asleep, as a demonstration */
#define SAVER_PASSWORD_MODE (1L << 3)   /* asleep, behind a password */
/*
 * Said to forbid drawing between the frames of the saver's animation.
 * After Dark leaves it set when it wakes up, so it says nothing about
 * who has the screen: reading it as "asleep" froze the game for good.
 */
#define SAVER_FORBIDS_DRAWING (1L << 4)

/*
 * Whether the saver has the screen. The real Classic II with After
 * Dark under System 7.5.3 answered 0x01 while awake, 0x13 while asleep
 * and 0x11 after it woke up.
 */
static int saver_has_the_screen(long attributes)
{
    return (attributes & (SAVER_ASLEEP | SAVER_DEMO_MODE
                          | SAVER_PASSWORD_MODE)) != 0;
}

#endif
