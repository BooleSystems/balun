#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Compares Balun's copy of the BooleOS ABI (src/core/abi.h) with a BooleOS
# checkout: every system call number, every error code (from 0.29) and the
# ABI version. A difference means
# BooleOS changed its ABI and Balun has to follow; the script then fails.
#
#   tools/check-abi.sh BOOLEOS_DIR
set -eu
B=${1:?usage: tools/check-abi.sh BOOLEOS_DIR}
here=$(cd "$(dirname "$0")/.." && pwd)
ours="$here/src/core/abi.h"

calls() { grep -E '^#define SYS_[A-Z_0-9]+ +[0-9]+' "$1" | awk '$2 != "SYS_COUNT" {print $2, $3}' | sort; }

status=0
if ! d=$(diff <(calls "$ours") <(calls "$B/kernel/syscall.h")); then
    echo "system call numbers differ (< Balun, > BooleOS):"
    echo "$d"
    status=1
fi

errs() { grep -E '^#define NOS_E[A-Z]+ +[0-9]+' "$1" | awk '$2 != "NOS_ERRNO_MAX" {print $2, $3}' | sort; }
if [ -f "$B/kernel/nos_errno.h" ]; then
    if ! d=$(diff <(errs "$ours") <(errs "$B/kernel/nos_errno.h")); then
        echo "error codes differ (< Balun, > BooleOS):"
        echo "$d"
        status=1
    fi
fi

ver() { awk -v k="$2" '$1 == "#define" && $2 == k {print $3}' "$1"; }
if [ -f "$B/kernel/abi_note.h" ]; then
    bmaj=$(ver "$B/kernel/abi_note.h" BOOLEOS_ABI_MAJOR)
    bmin=$(ver "$B/kernel/abi_note.h" BOOLEOS_ABI_MINOR)
    omaj=$(ver "$ours" BALUN_ABI_MAJOR)
    omin=$(ver "$ours" BALUN_ABI_MINOR)
    if [ "$bmaj.$bmin" != "$omaj.$omin" ]; then
        echo "ABI version differs: Balun implements $omaj.$omin, BooleOS is at $bmaj.$bmin"
        status=1
    fi
else
    echo "note: $B has no kernel/abi_note.h (BooleOS before 0.28)"
fi

[ $status -eq 0 ] && echo "ABI matches: $(calls "$ours" | wc -l) system calls, $(errs "$ours" | wc -l) error codes, ABI $(ver "$ours" BALUN_ABI_MAJOR).$(ver "$ours" BALUN_ABI_MINOR)"
exit $status
