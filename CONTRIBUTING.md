# Contributing to Balun

## Which BooleOS Balun follows

Balun follows BooleOS's releases, not its day-to-day work:

- Each Balun release targets the latest BooleOS stable release (the `stable`
  branch of BooleSystems/BooleOS) and is tested against it.
- Every time BooleOS publishes a new stable version, Balun's CI runs against
  it (the `linux (BooleOS stable)` and `windows (BooleOS stable)` jobs).
- A new Balun version comes out only when that BooleOS release brings
  something Balun has to support: a new ABI version, new or changed system
  calls, or a change in how programs are built or started. If the CI is green
  and nothing is new, there is no Balun release; the last one stays valid for
  that BooleOS release too, and the status table in `README.md` says so.
  Before BooleOS 1.0 almost every stable release changes the ABI; after 1.0,
  expect a Balun release only when BooleOS adds system calls.
- BooleOS's `nightly` branch is only an early warning. The `nightly` CI job
  may fail while BooleOS works on its next ABI; it never blocks a Balun
  release. Its log says which system calls and which ABI version the next
  Balun version will need.

## Branches

As in BooleOS, code moves up one layer at a time: `nightly` -> `current` ->
`stable`, the default branch.

- `nightly`: day-to-day work.
- `current`: only commits whose CI passed on `nightly`, as a fast-forward.
- `stable`: only what is released, from `current`. Tags and releases come out
  of it, and the release workflow commits the package hashes to it; merge
  `stable` back into `nightly` and `current` after a release.

## Version numbers

- PATCH (0.1.0 -> 0.1.1): fixes in Balun itself. A re-test against a new
  BooleOS release with the same ABI needs no new version.
- MINOR (0.1.x -> 0.2.0): a new BooleOS ABI version (new or changed system
  calls), or something Balun could not do before: a new host operating
  system or a new kind of device (0.3.0: Windows and the window).

## Before every release

Update the status table in `README.md` before tagging, for every release,
a PATCH included: the new Balun version is in the row of its BooleOS ABI
(a new row for a new ABI), with the BooleOS releases it was tested against.
Open the file and read the table before the tag. A new BooleOS release that
needs no new Balun version also goes into the table.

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
   `-lgcc`), mirror it in `tools/build-guests.sh`. Then
   `tools/packaging.py booleos`: the packages install the programs of the
   BooleOS release the new ABI belongs to (the app menu entries), and
   `tests/desktop.sh ../BooleOS` checks them.
4. Update the status table in `README.md` (one row per BooleOS ABI, oldest
   first: the Balun versions for it and the BooleOS releases they were tested
   against) and `CHANGELOG.md` (the `[Unreleased]`
   entries move under a new `## [X.Y.Z] - <summary>` heading), and run
   `tools/packaging.py version X.Y.Z`: it sets `BALUN_VERSION` in
   `src/core/balun.h` and the version of every package
   ([packaging/README.md](packaging/README.md)) except Scoop's, which
   moves to the new version with the release (step 6), since Scoop installs
   straight from `stable`.
5. Push to `nightly`, then promote to `current` and to `stable`, waiting on
   each branch for the `linux (BooleOS stable)` and `windows (BooleOS stable)`
   CI jobs to pass.
6. Tag `vX.Y.Z` on that commit and publish its GitHub release. The release
   workflow adds the binaries, the `.deb`, the `.rpm` and the Windows zip,
   writes the sha256 of the files into the package manifests on `stable`,
   and sends the packages on to COPR, the AUR, OBS and winget.

If step 1 finds no difference and the stable CI jobs pass against the new
BooleOS release, skip steps 2 to 6: only add that BooleOS release to the
"tested against" column of the current row in `README.md`.

Balun never changes BooleOS. If a clean fix needs something in BooleOS, open
an issue there that describes the change.

## Code

- `src/core/` is BooleOS's side and must not include host headers; the host
  layer is `src/host/<name>/` behind `src/host.h` (see the README).
- Every source file starts with `SPDX-License-Identifier: GPL-3.0-or-later`.
