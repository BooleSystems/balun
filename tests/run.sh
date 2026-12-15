#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Balun's tests: runs BooleOS programs under balun and checks the exit code
# and the output of each one.
#
#   tests/run.sh BALUN GUESTS
#
# GUESTS is the directory tools/build-guests.sh made (the BooleOS user
# programs, Balun's own test programs in tests/guests and ramfs.img). Every
# case has a time limit; a case that hangs fails. Exit status: 0 when every
# case passed.
set -u

BALUN=$(realpath "${1:?usage: tests/run.sh BALUN GUESTS}")
G=$(realpath "${2:?usage: tests/run.sh BALUN GUESTS}")
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

HERE=$(cd "$(dirname "$0")/.." && pwd)
# the ABI version this Balun implements, for the messages that name it
ABI=$(awk '$2 == "BALUN_ABI_MAJOR" {M=$3} $2 == "BALUN_ABI_MINOR" {m=$3} END {print M "." m}' "$HERE/src/core/abi.h")

pass=0
fail=0
failed=()

# Every case runs Balun as a BooleOS machine in text mode, with no window,
# unless it sets GUI_ARGS: a display on the computer running the tests
# changes nothing.
GUI_ARGS="--gui off"

# Balun's default disk is ~/BooleOS: every case gets a home folder of its
# own, so no test touches yours. RUN_BALUN_DISK sets BALUN_DISK for a case.
RUN_HOME="$WORK/home"
mkdir -p "$RUN_HOME"
RUN_BALUN_DISK=
# a path as balun.exe wants it, under MSYS2
host_path() { if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else echo "$1"; fi; }

# run NAME EXPECTED_RC STDIN -- balun args...   (output in $WORK/NAME.out)
run() {
    local name=$1 want=$2 input=$3
    shift 4
    local out="$WORK/$name.out" start end rc
    start=$(date +%s%N)
    # shellcheck disable=SC2086
    printf '%b' "$input" | env -u BALUN_DISK ${RUN_BALUN_DISK:+BALUN_DISK="$(host_path "$RUN_BALUN_DISK")"} \
        HOME="$RUN_HOME" USERPROFILE="$(host_path "$RUN_HOME")" \
        timeout 60 "$BALUN" $GUI_ARGS "$@" >"$out" 2>&1
    rc=$?
    end=$(date +%s%N)
    LAST_OUT=$out
    LAST_MS=$(( (end - start) / 1000000 ))
    if [ "$rc" != "$want" ]; then
        bad "$name" "exit code $rc, expected $want"
        return 1
    fi
    return 0
}

# every selftest check passed, whatever their number (it grows with BooleOS)
all_selftests() {
    grep -qE 'Selftest: ([0-9]+)/\1 passed' "$LAST_OUT" ||
        { bad "$1" "output lacks: Selftest: N/N passed"; return 1; }
}

# has NAME TEXT... : every TEXT is a line fragment of the last output
has() {
    local name=$1
    shift
    for t in "$@"; do
        if ! grep -qF -- "$t" "$LAST_OUT"; then
            bad "$name" "output lacks: $t"
            return 1
        fi
    done
    return 0
}

ok() {
    pass=$((pass + 1))
    printf 'PASS  %-22s %6d ms\n' "$1" "$LAST_MS"
}

bad() {
    fail=$((fail + 1))
    failed+=("$1")
    printf 'FAIL  %-22s %s\n' "$1" "$2"
    sed 's/^/      | /' "$LAST_OUT" | tail -20
}

# matches NAME EXPECTED_FILE: each line of EXPECTED_FILE is a regular
# expression that must match a whole output line, in order (other lines may
# come between them). The format of BooleOS's tools/compat/*.out.
matches() {
    local why
    if ! why=$(python3 - "$2" "$LAST_OUT" <<'EOF'
import re, sys
want = [l.rstrip("\n") for l in open(sys.argv[1], encoding="ascii") if l.strip()]
lines = [l.rstrip("\r\n") for l in open(sys.argv[2], errors="replace")]
i = 0
for w in want:
    while i < len(lines) and not re.fullmatch(w, lines[i]):
        i += 1
    if i == len(lines):
        print("no line matches: " + w)
        sys.exit(1)
    i += 1
EOF
    ); then
        bad "$1" "$why"
        return 1
    fi
    return 0
}

new_disk() {
    local d
    d=$(mktemp -d "$WORK/disk.XXXX")
    printf 'This is the BooleOS disk.\n' >"$d/README.TXT"
    echo "$d"
}

# ── programs ────────────────────────────────────────────────────
run hello 0 "" -- "$G/hello.bapp" &&
    has hello "Hello from BooleOS!" "my pid is 1" "1 process(es) running" && ok hello

run init 0 "" -- "$G/init.bapp" &&
    has init "init: hello from userland!" && ok init

run cat_stdin 0 "first line\nsecond line\n" -- "$G/cat.bapp" &&
    has cat_stdin "first line" "second line" && ok cat_stdin

D=$(new_disk)
run cat_file 0 "" -- --disk "$D" "$G/cat.bapp" readme.txt &&
    has cat_file "This is the BooleOS disk." && ok cat_file

D=$(new_disk)
if run forktest 0 "" -- --disk "$D" "$G/forktest.bapp" &&
    has forktest "I'm the parent" "I'm the child"; then
    if [ -f "$D/fk1.txt" ] && [ -f "$D/fk2.txt" ]; then ok forktest
    else bad forktest "fk1.txt and fk2.txt were not created on the disk"; fi
fi

run args 0 "" -- "$G/args.bapp" hello world &&
    has args "args: arg=[hello world] pid=1 cwd=/" && ok args

# ── the shell, from a script ────────────────────────────────────
D=$(new_disk)
script='help\nls\npwd\nmkdir docs\ncd docs\npwd\ncd ..\ncat readme.txt\nrun forktest\nforktest | cat\nps\nexit\n'
if run shell 0 "$script" -- --echo --disk "$D" --ramfs "$G/ramfs.img" "$G/shell.bapp" &&
    has shell "ramfs:" "fat16:" "  README.TXT" "/docs" "This is the BooleOS disk." \
        "[EXEC] spawned: cat" "I'm the child" "NAME" "bye!"; then
    if [ -d "$D/docs" ]; then ok shell; else bad shell "mkdir docs made no docs directory"; fi
fi

# the first program ends while another one is still running
run linger 0 "run spintest &\nexit\n" -- --ramfs "$G/ramfs.img" "$G/shell.bapp" &&
    has linger "the first program ended; stopped 1 program(s) still running" && ok linger

# ── the BooleOS selftest ────────────────────────────────────────
# Every check must pass, with no unsupported call along the way (no
# --lenient).
D=$(new_disk)
if run selftest 0 "" -- --disk "$D" --ramfs "$G/ramfs.img" "$G/selftest.bapp" &&
    has selftest "Selftest:"; then
    failures=$(grep '^\[FAIL\]' "$LAST_OUT" || true)
    if [ -n "$failures" ]; then bad selftest "failures: $failures"
    elif ! grep -qE 'Selftest: ([0-9]+)/\1 passed' "$LAST_OUT"; then bad selftest "$(grep 'Selftest:' "$LAST_OUT")"
    # BooleOS 0.30, check 44: three children fault, each ends alone
    elif grep -q 'a fault in a program ends only that program' "$LAST_OUT" &&
         [ "$(grep -c '^\[FAULT\] stopped selftest (pid' "$LAST_OUT")" != 3 ]; then
        bad selftest "expected 3 [FAULT] stopped lines (check 44)"
    else ok selftest; grep 'Selftest:' "$LAST_OUT" | sed 's/^/      /'; fi
fi

# ── the disk when --disk is not given ───────────────────────────
# The default is BooleOS in the home folder, made the first time with a
# README.TXT, and it stays: a second run reads what the first one left.
RUN_HOME="$WORK/home-default"
mkdir -p "$RUN_HOME"
if run default_disk 0 "" -- --ramfs "$G/ramfs.img" "$G/selftest.bapp" &&
    has default_disk "balun: disk: " "/BooleOS" && all_selftests default_disk; then
    if [ -f "$RUN_HOME/BooleOS/README.TXT" ] &&
        run default_disk_again 0 "" -- "$G/cat.bapp" readme.txt &&
        has default_disk_again "the BooleOS disk of Balun"; then ok default_disk
    elif [ ! -f "$RUN_HOME/BooleOS/README.TXT" ]; then bad default_disk "no README.TXT in ~/BooleOS"; fi
fi
D=$(new_disk)
RUN_BALUN_DISK=$D
run balun_disk_env 0 "" -- "$G/cat.bapp" readme.txt &&
    has balun_disk_env "This is the BooleOS disk." && ok balun_disk_env
RUN_BALUN_DISK=
# --temp-disk: a new empty disk, gone when the session ends
if run temp_disk 0 "" -- --temp-disk --ramfs "$G/ramfs.img" "$G/selftest.bapp" &&
    has temp_disk "(a temporary one, deleted at the end)" && all_selftests temp_disk; then
    t=$(sed -n 's/^balun: disk: \(.*\) (a temporary one.*/\1/p' "$LAST_OUT" | tr -d '\r')
    if [ -z "$t" ]; then bad temp_disk "no folder in the disk line"
    elif [ -e "$t" ]; then bad temp_disk "$t is still there"
    else ok temp_disk; fi
fi
# --no-disk: no disk at all, and no line about one
run no_disk 1 "" -- --no-disk "$G/cat.bapp" readme.txt &&
    has no_disk "cat: cannot open readme.txt" &&
    if grep -q "balun: disk:" "$LAST_OUT"; then bad no_disk "it named a disk"; else ok no_disk; fi
RUN_HOME="$WORK/home"

# ── the installer's disk calls (BooleOS 0.32) ───────────────────
# Balun's disk is always a mounted volume, so install refuses it the way it
# refuses a mounted disk on BooleOS, and the selftest's disk check (above)
# passes. SYS_BOOT_IMAGE also works with a --ramfs directory: Balun packs it
# into an image like tools/make_ramfs.py, which the same check reads.
if [ -f "$G/install.bapp" ]; then
    D=$(new_disk)
    run install_mounted 1 "" -- --disk "$D" --ramfs "$G/ramfs.img" "$G/install.bapp" &&
        has install_mounted "a FAT volume that is in use" && ok install_mounted
    R=$(mktemp -d "$WORK/ramdir.XXXX")
    python3 - "$G/ramfs.img" "$R" <<'EOF'
import struct, sys, os
d = open(sys.argv[1], "rb").read()
n = struct.unpack_from("<I", d)[0]
for i in range(n):
    name, off, size = struct.unpack_from("<32sII", d, 4 + i * 40)
    with open(os.path.join(sys.argv[2], name.rstrip(b"\0").decode()), "wb") as f:
        f.write(d[off:off + size])
EOF
    D=$(new_disk)
    run boot_image_dir 0 "" -- --disk "$D" --ramfs "$R" "$G/selftest.bapp" &&
        has boot_image_dir "[PASS] disk calls:" && ok boot_image_dir
fi

# ── the framebuffer ─────────────────────────────────────────────
# Without a window Balun is a machine in text mode, and Raster's note says it
# needs a screen, so it is refused like on BooleOS.
run raster_text 126 "" -- --ramfs "$G/ramfs.img" "$G/raster.bapp" &&
    has raster_text "this program needs a graphical screen: raster" && ok raster_text

# With a window: balun-gui shows the screen. The helper takes pictures of
# the window and presses keys and the mouse (BALUN_GUI_TEST,
# src/gui/balun-gui.c); tests/raster_check.py checks that the pictures show
# Raster's tiles with the right one selected. SDL's dummy video driver needs
# no display; when Xvfb and weston are installed the same test also runs on
# a real X11 server and a real Wayland compositor (headless), to check that
# Wayland comes first and X11 is the fallback. BALUN_REQUIRE_GUI=1 (CI)
# makes a missing balun-gui a failure, BALUN_REQUIRE_DISPLAYS=1 missing
# Xvfb or weston.
GUI_BIN="$(dirname "$BALUN")/balun-gui"
[ -f "$GUI_BIN.exe" ] && GUI_BIN="$GUI_BIN.exe"

# window_shape NAME MAX_W MAX_H: the window keeps the framebuffer's shape
# (4:3, no black bars): it opens at 1024x768 or smaller to fit a MAX_W x
# MAX_H screen, and after a resize to a size that is not 4:3 it goes back to
# 4:3, the side that moved the most deciding the other. Its title is the
# program (Raster) and its app id balun-raster. The host's cursor is
# hidden over it (Raster draws its own).
window_shape() {
    local name=$1 maxw=$2 maxh=$3 d="$WORK/$1" why
    mkdir -p "$d"
    # relative names: balun-gui.exe does not know MSYS2's /tmp
    pushd "$d" >/dev/null || return
    BALUN_GUI_TEST="winsize:s1;cursor:c;title:t;size:1000,600;winsize:s2;size:1200,700;winsize:s3;key:esc"
    if run "$name" 0 "" -- --ramfs "$G/ramfs.img" "$G/raster.bapp"; then
        if why=$(python3 - . "$maxw" "$maxh" <<'PY'
import sys
d, maxw, maxh = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
try:
    s = [tuple(map(int, open(f"{d}/s{i}").read().split())) for i in (1, 2, 3)]
except (OSError, ValueError) as e:
    print(f"no window size: {e}"); sys.exit(1)
for w, h in s:
    if abs(w * 768 - h * 1024) > 1024:
        print(f"{w}x{h} is not 4:3 (sizes {s})"); sys.exit(1)
w, h = s[0]
if (w, h) != (1024, 768) and (w > maxw or h > maxh - 40):
    print(f"opened at {w}x{h} on a {maxw}x{maxh} screen"); sys.exit(1)
if (w, h) != (1024, 768) and maxw >= 1100 and maxh >= 900:
    print(f"opened at {w}x{h}, 1024x768 fits"); sys.exit(1)
if s[1][0] != 1000 and s[1][1] != 600:
    print(f"resized to 1000x600, now {s[1]}"); sys.exit(1)
if s[2] != (1200, 900):
    print(f"resized to 1200x700, now {s[2]}, not 1200x900"); sys.exit(1)
# Raster draws its own pointer: the host's cursor is hidden over the window
try:
    c = open(f"{d}/c").read().strip()
except OSError as e:
    print(f"no cursor state: {e}"); sys.exit(1)
if c != "hidden":
    print(f"the host's cursor is {c} over the window"); sys.exit(1)
# the title is the program, the app id its desktop entry (balun-raster)
try:
    t = open(f"{d}/t").read().split("\n")
except OSError as e:
    print(f"no title: {e}"); sys.exit(1)
if t[:2] != ["Raster", "balun-raster"]:
    print(f"title and app id are {t[:2]}, not Raster and balun-raster"); sys.exit(1)
print(" ".join(f"{w}x{h}" for w, h in s), "Raster", "balun-raster")
PY
        ); then
            ok "$name"; echo "      $why"
        else bad "$name" "$why"; fi
    fi
    popd >/dev/null
    BALUN_GUI_TEST=""
}

# raster_pictures NAME DRIVER: Raster in a window, which must come up with
# SDL's video driver DRIVER; selection by keyboard, then by the mouse, then
# a click on the exit tile (the last one). The pointer goes to the first
# tile before the first picture: on a real display it may start over the
# window, and Raster selects the tile under it. The caller sets the display.
raster_pictures() {
    local name=$1 driver=$2 n t0 t2 tx why
    mkdir -p "$WORK/$name"
    pushd "$WORK/$name" >/dev/null || return 1
    # first how many tiles Raster has, from its line on the serial log
    BALUN_GUI_TEST="key:esc"
    if run "$name" 0 "" -- -v --ramfs "$G/ramfs.img" "$G/raster.bapp" &&
        has "$name" "[GUI] framebuffer 1024x768x32 in a window ($driver)" "raster: done"; then
        n=$(sed -n 's/.*raster: entries \([0-9]*\),.*/\1/p' "$LAST_OUT" | head -n 1)
        if [ "${n:-0}" -lt 4 ]; then
            bad "$name" "Raster has ${n:-no} tiles, the test needs 4"
        else
            t0=$(python3 "$HERE/tests/raster_check.py" centre "$n" 0)
            t2=$(python3 "$HERE/tests/raster_check.py" centre "$n" 2)
            tx=$(python3 "$HERE/tests/raster_check.py" centre "$n" $((n - 1)))
            BALUN_GUI_TEST="move:$t0;shot:a.ppm;key:right;shot:b.ppm;move:$t2;shot:c.ppm;click:$tx"
            if run "$name" 0 "" -- -v --ramfs "$G/ramfs.img" "$G/raster.bapp" &&
                has "$name" "($driver)" "raster: done"; then
                if why=$(python3 "$HERE/tests/raster_check.py" shots . "$n" 2>&1); then ok "$name"
                else bad "$name" "$why"; fi
            fi
        fi
    fi
    popd >/dev/null
}

if [ -f "$GUI_BIN" ]; then
    export MSYS2_ENV_CONV_EXCL=BALUN_GUI_TEST
    export BALUN_GUI_TEST
    GUI_ARGS="--gui on"
    # what the person running the tests has set must not decide the driver
    saved_display=${DISPLAY-} saved_wayland=${WAYLAND_DISPLAY-} saved_driver=${SDL_VIDEODRIVER-}
    export SDL_VIDEODRIVER=dummy
    raster_pictures raster_gui dummy
    window_shape window_dummy 100000 100000

    # the selftest with a framebuffer, so its fb_* checks run against a window
    D=$(new_disk)
    BALUN_GUI_TEST=""
    if run selftest_gui 0 "" -- --disk "$D" --ramfs "$G/ramfs.img" "$G/selftest.bapp" &&
        has selftest_gui "Selftest:"; then
        if grep -q '^\[FAIL\]' "$LAST_OUT" || ! grep -qE 'Selftest: ([0-9]+)/\1 passed' "$LAST_OUT"; then
            bad selftest_gui "$(grep -E '^\[FAIL\]|Selftest:' "$LAST_OUT" | tr '\n' ' ')"
        else ok selftest_gui; fi
    fi

    # Linux: a real X11 server and a real Wayland compositor
    if [ "$(uname -s)" = Linux ]; then
        if command -v Xvfb >/dev/null && command -v weston >/dev/null; then
            export XDG_RUNTIME_DIR="$WORK/xdg"
            mkdir -p -m 700 "$XDG_RUNTIME_DIR"
            Xvfb :77 -screen 0 1280x1024x24 -nolisten tcp >"$WORK/xvfb.log" 2>&1 &
            xvfb_pid=$!
            weston --backend=headless-backend.so --socket=balun-test --width=1280 --height=1024 \
                >"$WORK/weston.log" 2>&1 &
            weston_pid=$!
            trap 'kill $xvfb_pid $weston_pid 2>/dev/null; rm -rf "$WORK"' EXIT
            for _ in $(seq 100); do
                [ -S "$XDG_RUNTIME_DIR/balun-test" ] && [ -S /tmp/.X11-unix/X77 ] && break
                sleep 0.1
            done
            unset SDL_VIDEODRIVER
            export DISPLAY=:77 WAYLAND_DISPLAY=balun-test
            # both there: Wayland
            raster_pictures gui_wayland wayland
            window_shape window_wayland 1280 1024
            # no Wayland session: X11
            unset WAYLAND_DISPLAY
            raster_pictures gui_x11 x11
            window_shape window_x11 1280 1024
            # a screen 1024x768 does not fit in (a 1366x768 laptop, or 1920x1080
            # at 150%): the window opens smaller, still 4:3
            Xvfb :78 -screen 0 1280x720x24 -nolisten tcp >"$WORK/xvfb-small.log" 2>&1 &
            small_pid=$!
            for _ in $(seq 100); do [ -S /tmp/.X11-unix/X78 ] && break; sleep 0.1; done
            export DISPLAY=:78
            window_shape window_small 1280 720
            export DISPLAY=:77
            kill $small_pid 2>/dev/null
            wait $small_pid 2>/dev/null
            # the person's own SDL_VIDEODRIVER wins over the order
            export WAYLAND_DISPLAY=balun-test SDL_VIDEODRIVER=x11
            BALUN_GUI_TEST="key:esc"
            if run gui_choice 0 "" -- -v --ramfs "$G/ramfs.img" "$G/raster.bapp" &&
                has gui_choice "in a window (x11)" "raster: done"; then ok gui_choice; fi
            kill $xvfb_pid $weston_pid 2>/dev/null
            wait $xvfb_pid $weston_pid 2>/dev/null
        elif [ "${BALUN_REQUIRE_DISPLAYS:-0}" = 1 ]; then
            LAST_OUT=/dev/null LAST_MS=0
            bad gui_wayland "Xvfb and weston are needed (apt-get install xvfb weston)"
        else
            echo "SKIP  gui_wayland, gui_x11, gui_choice (no Xvfb or weston)"
        fi
    fi
    BALUN_GUI_TEST=""
    GUI_ARGS="--gui off"
    if [ -n "$saved_display" ]; then export DISPLAY=$saved_display; else unset DISPLAY; fi
    if [ -n "$saved_wayland" ]; then export WAYLAND_DISPLAY=$saved_wayland; else unset WAYLAND_DISPLAY; fi
    if [ -n "$saved_driver" ]; then export SDL_VIDEODRIVER=$saved_driver; else unset SDL_VIDEODRIVER; fi
elif [ "${BALUN_REQUIRE_GUI:-0}" = 1 ]; then
    LAST_OUT=/dev/null LAST_MS=0
    bad raster_gui "no $GUI_BIN (make gui)"
else
    echo "SKIP  raster_gui, selftest_gui (no balun-gui; make gui)"
fi

# ── copy-on-write and PCI ───────────────────────────────────────
run cowcall 0 "" -- "$G/cowcall.bapp" &&
    has cowcall "parent before: refcount 2" "child: refcount 2 then 1, read 'Z'" \
        "parent after: refcount 1, 'A' 'A'" && ok cowcall

run pci 0 "lspci\nexit\n" -- --ramfs "$G/ramfs.img" "$G/shell.bapp" &&
    has pci "00:00.0  vendor=8086 device=1237 class=06/00" "00:02.0  vendor=1234 device=1111 class=03/00" &&
    ok pci

# ── errors ──────────────────────────────────────────────────────
run unsupported 125 "" -- --deny 34 "$G/unsupported.bapp" &&
    has unsupported "made system call 34 (pageref), which Balun does not support" && ok unsupported

run lenient 0 "" -- --lenient --deny 34 "$G/unsupported.bapp" &&
    has lenient "returned -ENOSYS (--lenient)" "unsupported: pageref returned -38" && ok lenient

run pageref 0 "" -- "$G/unsupported.bapp" && has pageref "unsupported: pageref returned 1" && ok pageref

run unknown 3 "" -- "$G/unknown.bapp" &&
    has unknown "unknown: call 200 returned -38" && ok unknown

run crash 139 "" -- "$G/crash.bapp" &&
    has crash "crash (pid 1) crashed: #PF Page Fault" "address=0x00400000" && ok crash

run timeout 124 "" -- --timeout 1 "$G/spintest.bapp" &&
    has timeout "timeout after 1 s" && ok timeout

run not_found 127 "" -- no-such-program && has not_found "not found" && ok not_found

# ── the ABI note ────────────────────────────────────────────────
run abi_info 0 "" -- --info "$G/hello.bapp" &&
    has abi_info "BooleOS ABI $ABI, entry 0x01000000" && ok abi_info

# patch_note FILE OUT MODE: the note libnos puts in a program is 28 bytes,
# with the ABI as two 16-bit numbers at its end. MODE "newer" sets the minor
# to 99, "old" sets ABI 0.34, "none" breaks the note's name so no note is
# found (the program is linked with that one note only).
patch_note() {
    python3 - "$1" "$2" "$3" <<'EOF'
import struct, sys
src, dst, mode = sys.argv[1:]
d = bytearray(open(src, 'rb').read())
i = d.find(b'BooleOS\0')
if i < 12: sys.exit("no BooleOS note in " + src)
abi = i + 8 + 4                     # name, then the key and its length
if mode == "newer":
    d[abi + 2:abi + 4] = struct.pack('<H', 99)
elif mode == "old":
    d[abi:abi + 4] = struct.pack('<HH', 0, 34)
else:
    d[i] = ord('X')
open(dst, 'wb').write(d)
EOF
}

patch_note "$G/hello.bapp" "$WORK/newer.bapp" newer
run abi_newer 126 "" -- "$WORK/newer.bapp" &&
    has abi_newer "needs BooleOS ABI ${ABI%.*}.99; this Balun implements $ABI" && ok abi_newer

# from 1.0 the note is required and nothing older than 1.0 loads
patch_note "$G/hello.bapp" "$WORK/old.bapp" old
run abi_old 126 "" -- "$WORK/old.bapp" &&
    has abi_old "is from an old version of BooleOS" "recompile it" && ok abi_old
patch_note "$G/hello.bapp" "$WORK/nonote.bapp" none
run abi_none 126 "" -- "$WORK/nonote.bapp" &&
    has abi_none "is from an old version of BooleOS" "recompile it" && ok abi_none

# ── programs built by earlier BooleOS releases ──────────────────
# BooleOS keeps, in tools/compat/<X.Y>/, programs built by each release with
# the output they must print (tools/build-guests.sh copies them to
# GUESTS/compat). Balun runs the very same binaries: one from 1.0 on must
# still work, an older one must be refused. Plus the abicheck of the BooleOS
# being tested, against compat/abicheck.out. Nothing to do for a BooleOS
# without tools/compat.
if [ -d "$G/compat" ]; then
    for prog in "$G"/compat/*/*.BAPP; do
        [ -f "$prog" ] || continue
        v=$(basename "$(dirname "$prog")")
        n=$(basename "$prog" .BAPP)
        case_name="compat_${v}_$(echo "$n" | tr 'A-Z' 'a-z')"
        D=$(new_disk)
        run "$case_name" 0 "" -- --disk "$D" "$prog" &&
            matches "$case_name" "${prog%.BAPP}.out" && ok "$case_name"
    done
    for prog in "$G"/compat/0.34/*.ELF; do
        [ -f "$prog" ] || continue
        run compat_pre10_refused 126 "" -- "$prog" &&
            has compat_pre10_refused "recompile it" && ok compat_pre10_refused
    done
    if [ -f "$G/abicheck.bapp" ] && [ -f "$G/compat/abicheck.out" ]; then
        D=$(new_disk)
        run abicheck 0 "" -- --disk "$D" "$G/abicheck.bapp" &&
            matches abicheck "$G/compat/abicheck.out" && ok abicheck
    fi
fi

echo
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ] || { echo "failed: ${failed[*]}"; exit 1; }
