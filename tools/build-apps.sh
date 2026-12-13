#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/build-apps.sh: builds what `make install` puts behind the desktop
# entries (desktop/): the ramfs image of a BooleOS release, which holds
# Raster, the shell, edit and the other programs BooleOS boots with, plus
# BooleOS's license files and a README.txt saying where they come from.
#
# usage: tools/build-apps.sh BOOLEOS_DIR OUT_DIR
set -eu
BOOLEOS=${1:?usage: build-apps.sh BOOLEOS_DIR OUT_DIR}
OUT=${2:?usage: build-apps.sh BOOLEOS_DIR OUT_DIR}
here=$(cd "$(dirname "$0")/.." && pwd)
v=$(sed -n 's/^#define BOOLEOS_VERSION *"\([^"]*\)".*/\1/p' "$BOOLEOS/kernel/version.h")
[ -n "$v" ] || { echo "no BOOLEOS_VERSION in $BOOLEOS/kernel/version.h" >&2; exit 1; }
want=$("$here/tools/booleos-release.sh")
case $v in
    *-*) echo "build-apps: BooleOS $v is not a release; the packages ship $want" >&2 ;;
esac
rm -rf "$OUT"
mkdir -p "$OUT"
"$here/tools/build-guests.sh" "$BOOLEOS" "$OUT/build" >/dev/null
cp "$OUT/build/ramfs.img" "$OUT/ramfs.img"
rm -rf "$OUT/build"
cp "$BOOLEOS/LICENSE" "$BOOLEOS/COPYING" "$OUT/"
cp -r "$BOOLEOS/LICENSES" "$OUT/LICENSES"
cat > "$OUT/README.txt" <<TXT
The programs of BooleOS $v, for Balun's desktop entries

ramfs.img is the ramfs image BooleOS $v boots with (Raster, the shell,
edit, cat and the others), built from the BooleOS v$v tag:
https://github.com/BooleSystems/BooleOS/tree/v$v
Their source code is there (user/), under the licenses in LICENSE.

balun-app NAME runs one of them in Balun, with a directory of yours
standing in for the disk.
TXT
echo "apps: BooleOS $v ramfs.img in $OUT"
