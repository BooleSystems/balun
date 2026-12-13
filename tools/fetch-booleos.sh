#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/fetch-booleos.sh: downloads the source of the BooleOS release Balun
# is paired with (tools/booleos-release.sh) into DIR, for `make apps`.
#
# usage: tools/fetch-booleos.sh DIR [VERSION]
set -eu
DIR=${1:?usage: fetch-booleos.sh DIR [VERSION]}
v=${2:-$("$(dirname "$0")/booleos-release.sh")}
mkdir -p "$DIR"
curl -sSfL "https://github.com/BooleSystems/BooleOS/archive/refs/tags/v$v.tar.gz" |
    tar -xz --strip-components=1 -C "$DIR"
echo "BooleOS $v in $DIR"
