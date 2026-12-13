#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tests/desktop.sh: checks what `make install` puts in the app menu.
#
# usage: tests/desktop.sh BOOLEOS_DIR
#
# Builds the apps (make apps), installs into a scratch DESTDIR, validates the
# desktop entries, checks that each one's program and icon are installed and
# that the program is in the ramfs image, and runs the shell and edit through
# balun-app the way the menu does. Needs desktop-file-validate.
set -eu
BOOLEOS=${1:?usage: tests/desktop.sh BOOLEOS_DIR}
here=$(cd "$(dirname "$0")/.." && pwd)
cd "$here"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
ok()  { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }

desktop-file-validate desktop/*.desktop && ok "desktop-file-validate" || bad "desktop-file-validate"

make -s apps BOOLEOS="$BOOLEOS" >/dev/null 2>&1 || { echo "FAIL make apps"; exit 1; }
make -s install DESTDIR="$tmp/root" PREFIX=/usr >/dev/null
r=$tmp/root/usr
img=$r/share/balun/booleos/ramfs.img
[ -f "$img" ] && ok "ramfs.img installed" || bad "ramfs.img installed"

for f in desktop/*.desktop; do
    n=$(basename "$f")
    [ -f "$r/share/applications/$n" ] || { bad "$n installed"; continue; }
    exe=$(sed -n 's/^Exec=//p' "$f")
    icon=$(sed -n 's/^Icon=//p' "$f")
    set -- $exe
    if [ "$1" = balun-app ] && [ -x "$r/bin/balun-app" ] &&
       grep -q "$2" "$img" &&
       [ -f "$r/share/icons/hicolor/scalable/apps/$icon.svg" ]; then
        ok "$n: balun-app $2, its icon, $2 in the ramfs"
    else
        bad "$n: Exec=$exe Icon=$icon"
    fi
done

# the shell through the launcher, as the menu runs it (in a terminal)
export HOME="$tmp/home"
out=$(printf 'ls\nexit\n' | timeout 20 "$r/bin/balun-app" shell 2>&1) || true
if printf '%s\n' "$out" | grep -q 'bye'; then ok "balun-app shell"; else bad "balun-app shell: $out"; fi
[ -d "$HOME/.local/share/balun/disk" ] && ok "the disk directory" || bad "the disk directory"

# what is saved on the disk stays there for the next run
mkdir -p "$HOME/.local/share/balun/disk"
echo "from the host" > "$HOME/.local/share/balun/disk/note.txt"
out=$(printf 'cat note.txt\nexit\n' | timeout 20 "$r/bin/balun-app" shell 2>&1) || true
if printf '%s\n' "$out" | grep -q 'from the host'; then ok "balun-app shell sees the disk"; else bad "balun-app shell sees the disk: $out"; fi

# without the programs it says so instead of failing in balun
out=$(BALUN_APPS="$tmp/none" "$r/bin/balun-app" shell 2>&1) && bad "no ramfs: exit 0" ||
    { printf '%s\n' "$out" | grep -q 'no BooleOS programs' && ok "no ramfs: clear message" || bad "no ramfs: $out"; }

exit $fail
