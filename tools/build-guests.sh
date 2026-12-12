#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/build-guests.sh: build the BooleOS user programs that the Balun tests run.
#
# usage: tools/build-guests.sh BOOLEOS_DIR OUT_DIR
#
# Builds BooleOS's user/ programs out of tree (BooleOS's own Makefile, BUILD
# pointed at OUT_DIR), the SDK hello sample, Balun's own test programs in
# tests/guests/, and a ramfs image with the same names BooleOS boots with.
# Uses i686-elf-gcc when it is installed, otherwise the host gcc in 32-bit
# freestanding mode (gcc-multilib), so nothing in the BooleOS tree is touched.
set -eu

BOOLEOS=${1:?usage: build-guests.sh BOOLEOS_DIR OUT_DIR}
OUT=${2:?usage: build-guests.sh BOOLEOS_DIR OUT_DIR}
HERE=$(cd "$(dirname "$0")/.." && pwd)
BOOLEOS=$(cd "$BOOLEOS" && pwd)
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

if [ -n "${GUEST_CC:-}" ]; then
    CC=$GUEST_CC; OBJCOPY=${GUEST_OBJCOPY:-objcopy}
elif command -v i686-elf-gcc >/dev/null 2>&1; then
    CC=i686-elf-gcc; OBJCOPY=i686-elf-objcopy
else
    # Host gcc: no PIE, no build-id note, static, so the result is laid out
    # like an i686-elf-gcc build.
    CC="gcc -fno-pie -no-pie -static -Wl,--build-id=none -fno-asynchronous-unwind-tables"
    OBJCOPY=objcopy
fi
echo "guests: BooleOS $(sed -n 's/^#define BOOLEOS_VERSION *"\(.*\)"/\1/p' "$BOOLEOS/kernel/version.h") with $CC"

make -s -C "$BOOLEOS/user" CC="$CC" OBJCOPY="$OBJCOPY" LD=ld BUILD="$OUT" all

CFLAGS="-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -mno-sse -mno-mmx -mno-80387 -nostdlib -O2 -I$BOOLEOS/user/lib -I$BOOLEOS/kernel -I$BOOLEOS/user/lib/arch/x86"
LINK="$BOOLEOS/user/link.ld"

# The SDK sample, built the way sdk/Makefile builds it.
if [ -f "$BOOLEOS/sdk/hello.c" ]; then
    $CC $CFLAGS -T "$LINK" -o "$OUT/hello.elf" "$BOOLEOS/sdk/hello.c" "$OUT/lib/booleos.o" "$OUT/lib/nosstdio.o"
fi

# Balun's own test programs.
for src in "$HERE"/tests/guests/*.c; do
    [ -f "$src" ] || continue
    name=$(basename "$src" .c)
    $CC $CFLAGS -T "$LINK" -o "$OUT/$name.elf" "$src" "$OUT/lib/booleos.o" "$OUT/lib/nosstdio.o"
done

# The ramfs image, with the names tools/Makefile gives the programs.
set --
for p in init spintest shell edit forktest selftest cat inputmon raster bigmem; do
    [ -f "$OUT/$p.elf" ] && set -- "$@" "$p=$OUT/$p.elf"
done
[ -f "$BOOLEOS/user/raster.apps" ] && set -- "$@" "raster.apps=$BOOLEOS/user/raster.apps"
python3 "$BOOLEOS/tools/make_ramfs.py" "$OUT/ramfs.img" "$@" >/dev/null
echo "guests: $(ls "$OUT"/*.elf | wc -l) programs and ramfs.img in $OUT"
