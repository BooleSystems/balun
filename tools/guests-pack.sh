#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/guests-pack.sh: zips the BooleOS programs from `make guests` so
# people can run them with an installed Balun without building anything.
#
# usage: tools/guests-pack.sh BOOLEOS_DIR GUESTS_DIR OUT_DIR
#
# Makes OUT_DIR/balun-guests-X.Y.Z.zip (X.Y.Z = the BooleOS version, from
# BOOLEOS_DIR/kernel/version.h) holding one directory, balun-guests-X.Y.Z/,
# with ramfs.img, BooleOS's programs (*.bapp), its license files and a
# README.txt with the commands to run them.
set -eu

BOOLEOS=${1:?usage: guests-pack.sh BOOLEOS_DIR GUESTS_DIR OUT_DIR}
G=${2:?usage: guests-pack.sh BOOLEOS_DIR GUESTS_DIR OUT_DIR}
OUT=${3:?usage: guests-pack.sh BOOLEOS_DIR GUESTS_DIR OUT_DIR}

v=$(sed -n 's/^#define BOOLEOS_VERSION *"\([^"]*\)".*/\1/p' "$BOOLEOS/kernel/version.h")
[ -n "$v" ] || { echo "no BOOLEOS_VERSION in $BOOLEOS/kernel/version.h" >&2; exit 1; }
name=balun-guests-$v
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
tmp=$(mktemp -d)
d=$tmp/$name
mkdir -p "$d"
cp "$G/ramfs.img" "$d/"
# BooleOS's programs only: Balun's own test programs (tests/guests) stay out
here=$(cd "$(dirname "$0")/.." && pwd)
for f in "$G"/*.bapp; do
    n=$(basename "$f" .bapp)
    [ -f "$here/tests/guests/$n.c" ] || cp "$f" "$d/"
done
cp "$BOOLEOS/LICENSE" "$BOOLEOS/COPYING" "$d/"
cp -r "$BOOLEOS/LICENSES" "$d/LICENSES"
cat > "$d/README.txt" <<TXT
BooleOS $v programs for Balun

The user programs of BooleOS $v (Raster, the shell, edit, cat and the
others) and the ramfs image they boot with, built from the BooleOS v$v
tag: https://github.com/BooleSystems/BooleOS/tree/v$v
Their source code is there too (user/), under the licenses in LICENSE.

Run them with Balun (https://github.com/BooleSystems/balun) from this
directory. Raster, the BooleOS desktop, opens in a window:

  balun --ramfs ramfs.img raster.bapp

The shell, with a directory standing in for the disk:

  mkdir -p disk && balun --ramfs ramfs.img --disk disk shell.bapp

On Windows the same commands work with balun.exe.
TXT
rm -f "$OUT/$name.zip"
(cd "$tmp" && zip -q -r -X "$OUT/$name.zip" "$name")
rm -rf "$tmp"
echo "$OUT/$name.zip"
