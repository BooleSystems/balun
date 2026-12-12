# Contributing to Balun

## Which BooleOS Balun follows

Balun follows BooleOS's releases, not its day-to-day work:

- Each Balun release targets the latest BooleOS stable release (the `stable`
  branch of BooleSystems/BooleOS) and is tested against it.
- Every time BooleOS publishes a new stable version, Balun gets a new version
  that follows it, even when nothing in the ABI changed (then the version
  only records that it was tested against that BooleOS release).
- BooleOS's `nightly` branch is only an early warning. The `nightly` CI job
  may fail while BooleOS works on its next ABI; it never blocks a Balun
  release. Its log says which system calls and which ABI version the next
  Balun version will need.

## Version numbers

- PATCH (0.1.0 -> 0.1.1): fixes, or a re-test against a new BooleOS release
  with the same ABI.
- MINOR (0.1.x -> 0.2.0): a new BooleOS ABI version (new or changed system
  calls), or something Balun could not do before: a new host operating
  system or a new kind of device (0.3.0: Windows and the window).

## Updating Balun to a new BooleOS stable release

1. Check out BooleOS at its new `stable` head and run
   `tools/check-abi.sh ../BooleOS`. It lists every system call number,
   error code and the ABI version that differ.
2. Bring `src/core/abi.h` in line, then implement each new call in
   `src/core/sys.c` the way `kernel/syscall.c` does it (same checks, same
   return values, same console text). A call that cannot be answered on the
   host goes through `unsupported()`, which names the call number.
3. `make clean && make && make gui`, `make guests BOOLEOS=../BooleOS`, `make test`. The
   BooleOS selftest has to pass every check, with no `--lenient`, and so do
   BooleOS's compatibility programs (`tools/compat`, run as `compat_*`
   cases). If BooleOS changed how it links programs (as 0.29 added
   `-lgcc`), mirror it in `tools/build-guests.sh`.
4. Update the status table in `README.md` (Balun version, ABI, the BooleOS
   release it was tested against), `BALUN_VERSION` in `src/core/balun.h` and
   `CHANGELOG.md`.
5. Push to `stable` and wait for the `linux (BooleOS stable)` and
   `windows (BooleOS stable)` CI jobs to pass.
6. Tag `vX.Y.Z` on that commit.

Balun never changes BooleOS. If a clean fix needs something in BooleOS, open
an issue there that describes the change.

## Code

- `src/core/` is BooleOS's side and must not include host headers; the host
  layer is `src/host/<name>/` behind `src/host.h` (see the README).
- Every source file starts with `SPDX-License-Identifier: GPL-3.0-or-later`.
