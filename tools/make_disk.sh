#!/bin/sh
# Make an HFS floppy image and copy MacBinary files onto it.
#
#   make_disk.sh HFS_BIN IMAGE SIZE_IN_KB VOLUME_NAME FILE.bin...
#
# HFS_BIN is the folder with hformat, hmount, hcopy and humount, which
# Retro68 builds. The tools keep the mounted volume in the file ~/.hcwd,
# so do not run two of these at the same time.

set -e

if [ $# -lt 5 ]; then
    echo "usage: $0 HFS_BIN IMAGE SIZE_IN_KB VOLUME_NAME FILE.bin..." >&2
    exit 2
fi

hfs_bin=$1
image=$2
size_in_kb=$3
volume_name=$4
shift 4

rm -f "$image"
dd if=/dev/zero of="$image" bs=1024 count="$size_in_kb" 2>/dev/null
"$hfs_bin/hformat" -l "$volume_name" "$image" >/dev/null
"$hfs_bin/hmount" "$image" >/dev/null
for file in "$@"; do
    "$hfs_bin/hcopy" -m "$file" :
done
"$hfs_bin/hls" -l
"$hfs_bin/humount"
echo "Wrote $image ($size_in_kb K)"
