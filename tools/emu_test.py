#!/usr/bin/env python3
"""Run the application in MAME's emulated Macintoshes and take pictures.

    tools/emu_test.py classic2-system6 --shot 40 --hold 36:38:Right

Each run copies a system disk image, puts build/mac/Puffseed.bin on the
copy so that it starts by itself, boots it in MAME without a window and
as fast as it can, and writes PNG files to build/emu/<setup>/.

The ROM sets and system disks are not part of this repository. They are
looked for in the folder named by MAC_EMULATION (default
~/mac-emulation); see README.md. The HFS tools come with Retro68, whose
toolchain folder is named by RETRO68 (default ~/Retro68-build/toolchain).
"make emu-test" passes on both as the Makefile has them.

Times are in emulated seconds since power-on. A key name is a part of
MAME's name for it, such as "Right Arrow", "Cursor Right" or "Space".
"""

import argparse
import os
import shutil
import subprocess
import sys

REPOSITORY = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPLICATION = os.path.join(REPOSITORY, "build", "mac", "Puffseed.bin")
OUTPUT = os.path.join(REPOSITORY, "build", "emu")
EMULATION = os.environ.get(
    "MAC_EMULATION", os.path.expanduser("~/mac-emulation"))
RETRO68 = os.environ.get(
    "RETRO68", os.path.expanduser("~/Retro68-build/toolchain"))

# How each setup starts the application without a person:
#   "finder"   the application takes the Finder's place and name, which
#              suits a System 6 floppy with little free space
#   "startup"  it goes into the Startup Items folder of System 7
# "ram" is the machine's memory, where MAME's own choice is too little.
# A setup with "compact" False is not a compact Macintosh: the checks
# that compare pictures of the game leave it out.
SETUPS = {
    "classic2-system6": {
        "machine": "macclas2",
        "media": "-flop1",
        "extension": ".img",
        "system": "system/sys608L-1440/"
                  "Apple Mac OS 6.0.8L (3.5-1.44mb)/System Startup.img",
        "launch": "finder",
        "ready": 57,
        "keys": {"left": "Left Arrow", "right": "Right Arrow"},
        "tap": 0.02,
    },
    "classic2-system7": {
        "machine": "macclas2",
        "media": "-hard",
        "extension": ".hd",
        "system": "system/sys71/System 7.1.utm/Data/macos71_Install.img",
        "launch": "startup",
        "ready": 72,
        "keys": {"left": "Left Arrow", "right": "Right Arrow"},
        "tap": 0.02,
    },
    # A whole Mac OS 8.1, as its installer makes it for this model. The
    # System 7.1 disk above is a minimal installation without the Apple
    # Event Manager (its System file has no PACK 8, and every call
    # answers -108) and without AppleScript, so what needs Apple events
    # runs here. "ready" is when Script Editor has opened a script
    # that is a startup item beside the game.
    "quadra800-macos81": {
        "machine": "macqd800",
        "media": "-hard",
        "extension": ".hd",
        "system": "system/macos81/macos81-quadra800.hd",
        "launch": "startup",
        "ready": 110,
        "ram": "32M",
        "compact": False,
        "keys": {"left": "Left Arrow", "right": "Right Arrow"},
        "tap": 0.02,
    },
    "plus-system6": {
        "machine": "macplus",
        "media": "-flop1",
        "extension": ".img",
        "system": "system/sys608-800/"
                  "Apple Mac OS 6.0.8 (3.5-800k)/System Tools.img",
        "launch": "finder",
        "ready": 49,
        "keys": {"left": "Cursor Left", "right": "Cursor Right"},
        "tap": 0.05,
    },
}

# what a system floppy can do without, to make room for the game
ROOM_FOR_THE_GAME = (
    ":Installer", ":Installer Script", ":Apple HD SC Setup",
    ":Disk First Aid", ":TeachText", ":ReadMe", ":Read Me",
)

LUA_SCRIPT = """\
local shots = {%(shots)s}
local holds = {%(holds)s}
local floppy, floppy_at = "%(floppy)s", %(floppy_at)s
local next_shot = 1
local fields = {}
for _, port in pairs(manager.machine.ioport.ports) do
  for name, field in pairs(port.fields) do
    fields[name] = field
  end
end
local function find_key(part)
  for name, field in pairs(fields) do
    if name:find(part, 1, true) then return field end
  end
  error("no key named " .. part)
end
for _, hold in ipairs(holds) do
  hold.field = find_key(hold[3])
end
emu.register_frame_done(function()
  local now = manager.machine.time:as_double()
  -- a key may be held several times: it is down if any of them is on
  for _, hold in ipairs(holds) do
    hold.field:set_value(0)
  end
  for _, hold in ipairs(holds) do
    if now >= hold[1] and now < hold[2] then
      hold.field:set_value(1)
    end
  end
  -- a floppy that is in the drive at power-on is taken for a startup
  -- disk and thrown out, so it is put in when the Finder is there
  if floppy ~= "" and now >= floppy_at then
    for _, image in pairs(manager.machine.images) do
      if image.brief_instance_name:find("flop", 1, true) then
        image:load(floppy)
        break
      end
    end
    floppy = ""
  end
  if next_shot <= #shots and now >= shots[next_shot] then
    manager.machine.video:snapshot()
    next_shot = next_shot + 1
  end
end)
"""


def hfs(tool, *arguments):
    """Run one of the HFS tools that Retro68 builds."""
    subprocess.run([os.path.join(RETRO68, "bin", tool), *arguments],
                   check=True, stdout=subprocess.DEVNULL)


def prepare_disk(setup, folder, install=True, extras=()):
    """Copy the system disk and install the application on the copy.

    extras are more files for the Startup Items folder: applications
    as MacBinary files, and AppleScripts as text (.applescript), which
    Script Editor opens.
    """
    source = os.path.join(EMULATION, setup["system"])
    if not os.path.exists(source):
        sys.exit("System disk not found: " + source)
    disk = os.path.join(folder, "boot" + setup["extension"])
    shutil.copyfile(source, disk)
    if not install:
        return disk
    hfs("hmount", disk)
    try:
        if setup["launch"] == "finder":
            for name in ROOM_FOR_THE_GAME + (":System Folder:Finder",):
                subprocess.run(
                    [os.path.join(RETRO68, "bin", "hdel"), name],
                    capture_output=True)    # not every disk has them all
            hfs("hcopy", "-m", APPLICATION, ":System Folder:Finder")
        else:
            items = ":System Folder:Startup Items:"
            hfs("hcopy", "-m", APPLICATION, items)
            for file in extras:
                name, kind = os.path.splitext(os.path.basename(file))
                if kind == ".applescript":
                    hfs("hcopy", "-t", file, items + name)
                    hfs("hattrib", "-t", "TEXT", "-c", "ToyS",
                        items + name)
                else:
                    hfs("hcopy", "-m", file, items)
    finally:
        hfs("humount")
    return disk


def parse_hold(text):
    start, end, key = text.split(":", 2)
    return float(start), float(end), key


def loud_seconds(path):
    """Return the seconds of a WAV file in which there is sound."""
    import array
    import wave

    with wave.open(path) as file:
        rate, channels = file.getframerate(), file.getnchannels()
        samples = array.array("h")
        samples.frombytes(file.readframes(file.getnframes()))
    samples = samples[::channels]
    return [
        start // rate for start in range(0, len(samples), rate)
        if max(samples[start:start + rate]) > 200
    ]


def run_setup(name, shots, holds=(), seconds=None, sound=False,
              floppy=None, floppy_at=None, floppy_locked=False,
              extras=()):
    """Run a setup; return the paths of the pictures, in time order.

    shots are times, holds are (start, end, key). With sound, what the
    Macintosh plays is written to sound.wav beside the pictures. With
    floppy, the image of a floppy disk, the system starts as it is,
    into its Finder, and a copy of that disk is put into the drive at
    floppy_at, or else at the setup's "ready" time: the way a game is
    run from a disk image. A locked floppy is write-protected. For setups that start from a hard
    disk. extras are more files to open after the game, for setups
    that use the Startup Items folder; see prepare_disk.
    """
    setup = SETUPS[name]
    if not os.path.exists(APPLICATION):
        sys.exit("Build the application first: make")
    if shutil.which("mame") is None:
        sys.exit("MAME is not installed: brew install mame")

    folder = os.path.join(OUTPUT, name)
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    if extras and setup["launch"] != "startup":
        sys.exit(name + " has no Startup Items folder for " + extras[0])
    disk = prepare_disk(setup, folder, install=floppy is None,
                        extras=extras)
    if floppy:
        if setup["media"] != "-hard":
            sys.exit(name + " starts from its floppy drive itself")
        inserted = os.path.join(folder, "floppy.img")
        shutil.copyfile(floppy, inserted)
        if floppy_locked:
            os.chmod(inserted, 0o444)   # MAME then protects the disk

    shots = sorted(shots) or [setup["ready"] + 5]
    last = max(shots + [hold[1] for hold in holds])
    seconds = seconds or last + 1
    script = os.path.join(folder, "run.lua")
    with open(script, "w") as lua:
        lua.write(LUA_SCRIPT % {
            "shots": ", ".join(str(shot) for shot in shots),
            "holds": ", ".join('{%s, %s, "%s"}' % tuple(hold)
                               for hold in holds),
            "floppy": inserted if floppy else "",
            "floppy_at": floppy_at or setup["ready"],
        })

    # The dummy drivers keep MAME from opening a window or making noise.
    environment = dict(os.environ, SDL_VIDEODRIVER="dummy",
                       SDL_AUDIODRIVER="dummy")
    command = [
        "mame", setup["machine"],
        "-rompath", os.path.join(EMULATION, "roms"),
        setup["media"], disk,
        "-window", "-nomaximize", "-video", "none",
        "-nothrottle", "-skip_gameinfo",
        "-seconds_to_run", str(int(seconds + 0.999)),
        "-autoboot_script", script,
        "-snapshot_directory", os.path.join(folder, "snap"),
        "-nvram_directory", os.path.join(folder, "nvram"),
        "-cfg_directory", os.path.join(folder, "cfg"),
    ]
    if "ram" in setup:
        command += ["-ramsize", setup["ram"]]
    if sound:
        command += ["-wavwrite", os.path.join(folder, "sound.wav")]
    else:
        command += ["-sound", "none"]
    result = subprocess.run(command, env=environment, cwd=folder,
                            capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(result.stdout + result.stderr)

    # MAME numbers its pictures; it adds one more when it stops.
    pictures = os.path.join(folder, "snap", setup["machine"])
    paths = []
    for index, shot in enumerate(shots):
        taken = os.path.join(pictures, "%04d.png" % index)
        named = os.path.join(folder, "at-%g.png" % shot)
        os.replace(taken, named)
        paths.append(named)
    shutil.rmtree(os.path.join(folder, "snap"))
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("setup", choices=sorted(SETUPS))
    parser.add_argument("--shot", type=float, action="append",
                        default=[], metavar="SECONDS",
                        help="take a picture at this time")
    parser.add_argument("--hold", type=parse_hold, action="append",
                        default=[], metavar="START:END:KEY",
                        help="hold a key down between two times")
    parser.add_argument("--seconds", type=float,
                        help="how long to run (default: to the last "
                             "picture or key)")
    parser.add_argument("--sound", action="store_true",
                        help="record what the Macintosh plays, and "
                             "print the seconds in which there is sound")
    parser.add_argument("--floppy", metavar="IMAGE",
                        help="start into the Finder with this floppy "
                             "image in the drive, instead of starting "
                             "the application from the system disk")
    parser.add_argument("--floppy-locked", action="store_true",
                        help="write-protect that floppy")
    parser.add_argument("--extra", action="append", default=[],
                        metavar="FILE",
                        help="open this too, after the game: an "
                             "application (.bin) or an AppleScript as "
                             "text (.applescript), for Script Editor")
    parser.add_argument("--floppy-at", type=float, metavar="SECONDS",
                        help="when to put that floppy into the drive "
                             "(default: when the setup is ready)")
    arguments = parser.parse_args()
    for path in run_setup(arguments.setup, arguments.shot, arguments.hold,
                          arguments.seconds, arguments.sound,
                          arguments.floppy, arguments.floppy_at,
                          arguments.floppy_locked, arguments.extra):
        print(path)
    if arguments.sound:
        path = os.path.join(OUTPUT, arguments.setup, "sound.wav")
        print(path, "has sound in seconds", loud_seconds(path))


if __name__ == "__main__":
    main()
