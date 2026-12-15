#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/booleos-release.sh: prints the BooleOS release Balun is paired with,
# the one whose programs the packages install (desktop/).
#
# Before BooleOS 1.0 every phase is a MINOR, so ABI 0.N (src/core/abi.h) is
# BooleOS 0.N.0. ABI 1.0 is the one of the release candidate until BooleOS
# 1.0.0 is out. tools/packaging.py check makes the packages agree with it.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
maj=$(sed -n 's/^#define BALUN_ABI_MAJOR *\([0-9]*\).*/\1/p' "$here/src/core/abi.h")
min=$(sed -n 's/^#define BALUN_ABI_MINOR *\([0-9]*\).*/\1/p' "$here/src/core/abi.h")
[ -n "$maj" ] && [ -n "$min" ] || { echo "no ABI version in src/core/abi.h" >&2; exit 1; }
case $maj.$min in
    1.0) echo 1.0.0-rc.1 ;;
    *) echo "$maj.$min.0" ;;
esac
