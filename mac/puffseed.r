/* Resources of Puffseed for the classic Macintosh. */

#include "Processes.r"
#include "Menus.r"
#include "Dialogs.r"
#include "Finder.r"

/* The version: keep it the same as PS_VERSION_TEXT in core/render.h. */
resource 'vers' (1) {
    0x00, 0x22, alpha, 0x00,
    verUS,
    "0.2.2a",
    "0.2.2a, Copyright 2026 Michael Kamprath"
};

resource 'SIZE' (-1) {
    reserved,
    acceptSuspendResumeEvents,
    reserved,
    /* without this an Apple event waits until the game is in front */
    canBackground,
    doesActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    /* for the Apple events of System 7: another program can quit it */
    isHighLevelEventAware,
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    /* the sounds take 200K; with less than that the game is silent */
    640 * 1024,
    320 * 1024
};

resource 'MENU' (128) {
    128, textMenuProc, 0x7FFFFFFD, enabled, apple,
    {
        "About Puffseed...", noIcon, noKey, noMark, plain;
        "-", noIcon, noKey, noMark, plain
    }
};

resource 'MENU' (129) {
    129, textMenuProc, 0x7FFFFFF7, enabled, "Game",
    {
        "Sound", noIcon, "S", noMark, plain;
        "Show Speed", noIcon, "F", noMark, plain;
        "Show Room Guides", noIcon, "R", noMark, plain;
        "-", noIcon, noKey, noMark, plain;
        "Quit", noIcon, "Q", noMark, plain
    }
};

/* Wide enough for the address in its last line to stay whole. */
resource 'ALRT' (128) {
    { 60, 21, 260, 491 },
    128,
    {
        OK, visible, silent;
        OK, visible, silent;
        OK, visible, silent;
        OK, visible, silent
    },
    alertPositionMainScreen
};

/* A static text holds at most 255 characters. */
resource 'DITL' (128) {
    {
        { 166, 380, 186, 450 },
        Button { enabled, "OK" };

        { 12, 20, 156, 450 },
        StaticText { disabled,
            "Puffseed v0.2.2a for the Macintosh\r"
            "Copyright 2026 Michael Kamprath\r\r"
            "Ride the steam, gather the motes of light, and plant "
            "the seed in the bed.\r\r"
            "More information: https://github.com/michaelkamprath/puffseed-classic-mac"
        }
    }
};

/* The icon, and the signature that ties it to the application. */
#include "icon.r"

data 'PfSd' (0, "Owner resource") {
    $"00"
};

resource 'FREF' (128) {
    'APPL', 0, ""
};

resource 'BNDL' (128) {
    'PfSd', 0,
    {
        'ICN#', { 0, 128 },
        'FREF', { 0, 128 }
    }
};

/* The speech and the sound effects. */
#include "sounds.r"
