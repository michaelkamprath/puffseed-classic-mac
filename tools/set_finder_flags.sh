#!/bin/sh
# Set the Finder's flags of the application in its MacBinary file.
#
#   set_finder_flags.sh FILE.bin
#
# Two flags, which Retro68's Rez leaves out and no resource can set:
#
#   0x2000  "has a bundle": the application has a BNDL resource, an
#           icon for the Finder's desktop database. The Finder of
#           System 7 finds the bundle anyway; that of System 6 does not.
#   0x0400  "has a custom icon": the file itself holds the icon to
#           show, as resources numbered -16455 (see mac/icon.r). System
#           7 shows it without its desktop database. That matters on a
#           locked disk, where the Finder cannot record a bundle and
#           shows a plain application instead.
#
# The flags are bytes 73 (high) and 101 (low) of the header, and bytes
# 124 and 125 hold a checksum of the 124 bytes before them: CRC-16 with
# the polynomial 0x1021, starting at 0.
#
# Only sh, od, dd and printf are used, so that this also runs where the
# release is built.

set -e

if [ $# -ne 1 ]; then
    echo "usage: $0 FILE.bin" >&2
    exit 2
fi
file=$1

# write one byte, given as a number, at an offset
put_byte() {
    printf "$(printf '\\%03o' "$2")" |
        dd of="$file" bs=1 seek="$1" conv=notrunc 2>/dev/null
}

flags=$(od -An -v -tu1 -j73 -N1 "$file" | tr -d ' \n')
put_byte 73 $((flags | 32 | 4))

crc=0
for byte in $(od -An -v -tu1 -N124 "$file"); do
    crc=$((crc ^ (byte << 8)))
    bit=0
    while [ $bit -lt 8 ]; do
        if [ $((crc & 32768)) -ne 0 ]; then
            crc=$((((crc << 1) ^ 4129) & 65535))
        else
            crc=$(((crc << 1) & 65535))
        fi
        bit=$((bit + 1))
    done
done
put_byte 124 $((crc >> 8))
put_byte 125 $((crc & 255))
