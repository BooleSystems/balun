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
    CC=$GUEST_CC; OBJCOPY=${GUEST_OBJCOPY:-objcopy}; AR=${GUEST_AR:-ar}
elif command -v i686-elf-gcc >/dev/null 2>&1; then
    CC=i686-elf-gcc; OBJCOPY=i686-elf-objcopy; AR=i686-elf-ar
else
    # Host gcc: no PIE, no build-id note, static, so the result is laid out
    # like an i686-elf-gcc build. A frame pointer because GCC 13 writes the
    # result of __builtin_ia32_readeflags_u32 ("pushf; pop N(%esp)") to the
    # wrong slot when it addresses it from esp (the CPU adds N after the
    # pop); the selftest's start-flags check reads it.
    CC="gcc -fno-pie -no-pie -static -Wl,--build-id=none -fno-asynchronous-unwind-tables -fno-omit-frame-pointer"
    OBJCOPY=objcopy
    AR=ar
fi
echo "guests: BooleOS $(sed -n 's/^#define BOOLEOS_VERSION *"\(.*\)"/\1/p' "$BOOLEOS/kernel/version.h") with $CC"

# Without the flags a package build exports (rpmbuild, dpkg-buildflags,
# makepkg): those are for 64-bit host programs, not BooleOS ones.
env -u CFLAGS -u CPPFLAGS -u LDFLAGS -u ASFLAGS -u LDLIBS \
    make -s -C "$BOOLEOS/user" CC="$CC" OBJCOPY="$OBJCOPY" AR="$AR" LD=ld BUILD="$OUT" all

CFLAGS="-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -mno-sse -mno-mmx -mno-80387 -nostdlib -O2 -I$BOOLEOS/user/lib -I$BOOLEOS/kernel -I$BOOLEOS/user/lib/arch/x86"
LINK="$BOOLEOS/user/link.ld"
# libgcc: 64-bit division helpers (__udivdi3), which BooleOS links into
# every program since 0.29 (user/Makefile LDLIBS). Last on the line.
LDLIBS=-lgcc

# The SDK sample, built the way sdk/Makefile builds it.
if [ -f "$BOOLEOS/sdk/hello.c" ]; then
    $CC $CFLAGS -T "$LINK" -o "$OUT/hello.bapp" "$BOOLEOS/sdk/hello.c" "$OUT/lib/booleos.o" "$OUT/lib/nosstdio.o" $LDLIBS
fi

# Balun's own test programs.
for src in "$HERE"/tests/guests/*.c; do
    [ -f "$src" ] || continue
    name=$(basename "$src" .c)
    $CC $CFLAGS -T "$LINK" -o "$OUT/$name.bapp" "$src" "$OUT/lib/booleos.o" "$OUT/lib/nosstdio.o" $LDLIBS
done

# Programs built by earlier BooleOS releases and the output they must print
# (tools/compat, from BooleOS 0.29). tests/run.sh runs each one.
rm -rf "$OUT/compat"
if [ -d "$BOOLEOS/tools/compat" ]; then
    cp -r "$BOOLEOS/tools/compat" "$OUT/compat"
fi

# The ramfs image, with the names tools/Makefile gives the programs.
set --
for p in init spintest shell edit forktest selftest cat inputmon raster bigmem install doom; do
    [ -f "$OUT/$p.bapp" ] && set -- "$@" "$p=$OUT/$p.bapp"
done
[ -f "$BOOLEOS/user/raster.apps" ] && set -- "$@" "raster.apps=$BOOLEOS/user/raster.apps"
python3 "$BOOLEOS/tools/make_ramfs.py" "$OUT/ramfs.img" "$@" >/dev/null
echo "guests: $(ls "$OUT"/*.bapp | wc -l) programs and ramfs.img in $OUT"
