# Changelog

## [Unreleased]

### Added

- `README.md` and `CHANGELOG.md` in Portuguese, Spanish, Simplified Chinese,
  Hindi and French, in `translations/`.

## [0.7.0] - the BooleOS 1.0 ABI

For BooleOS 1.0.0-rc.1, the first release candidate. **Programs built for
BooleOS before 1.0 no longer run**, as on BooleOS itself: recompile them, or
stay on Balun 0.6.0.

### Added

- The BooleOS 1.0 ABI: `wait_status()` (52), `stat()` (53), `dir_read()`
  (54), `spawn()` (55), `sysinfo()` (56) and `rename()` (57).
  `wait_status()` with `NOS_WAIT_CTRL_C` ends the program on Ctrl+C when
  Balun runs on a terminal.
- Long file names: 1 to 255 printable ASCII characters, kept as written and
  matched without regard to case, instead of upper-case 8.3 names. The 8.3
  aliases of long names do not exist on Balun's disk.
- The key/value ABI note, with what a program requires (a screen, SSE2), and
  app directories (`NAME.APP/I686.BAPP`).
- `SECURITY.md`: how to report a vulnerability in private.

### Changed

- A program without the note, or built for an ABI older than 1.0, is refused
  (exit code 126).
- As in BooleOS 1.0: `uptime()` (6) and `ping()` (37) are gone; strings and
  arguments go up to 255 bytes and are never cut (`-ENAMETOOLONG`,
  `-E2BIG`); `getarg()` answers `-ERANGE` for a small buffer; a write to a
  pipe nobody reads is `-EPIPE`; `gotoxy()` off the screen and `pci_find()`
  above 0xFFFF are `-EINVAL`.
- BooleOS programs are now `NAME.bapp`.
- Branches follow BooleOS's split: `nightly` -> `current` -> `stable`.
- The status table in `README.md` has one row per BooleOS ABI.

### Tested

- Tested against BooleOS 1.0.0-rc.1, on Linux and on Windows: selftest 52/52,
  the 1.0 compatibility program, and a 0.34 program refused. The programs
  Balun installs are 1.0.0-rc.1's.

## [0.6.0] - the BooleOS 0.34 ABI

### Added

- The BooleOS 0.34 ABI: `mem_reserve()` (50), one block of zeroed memory
  per program at 0x10000000, up to 64 MB, kept by a `fork()` child and gone
  after `exec()`; and `sleep()` (51), at least the given milliseconds (0
  gives up the CPU). `pageref()` on that block answers 1.

### Changed

- On Windows, `balun.exe` is linked at 0x20000000 instead of 0x10000000, so
  the `mem_reserve()` block has its address free; every guest process
  reserves that window too, and `fork()` copies it.

### Fixed

- The README's status section and version table stopped at 0.4.0; they now
  go up to 0.5.2.

### Tested

- Tested against BooleOS 0.34.0, on Linux and on Windows: selftest 50/50 and
  the compatibility programs of 0.27 to 0.34. The programs Balun installs are
  0.34.0's.

## [0.5.2] - the program's name on its window

### Changed

- The window's title is the program that has the screen (Raster, Edit,
  ...), not "BooleOS (Balun)", and it follows when another program takes
  the screen.
- The window's app id (Wayland) and WM_CLASS (X11) are balun-PROGRAM, so
  the taskbar or dock shows the program's own entry, with its name and
  icon, instead of balun-gui. The desktop entries say StartupWMClass to
  match.

### Fixed

- On Windows, balun-app.cmd (the Start menu shortcuts of Scoop) still
  passed an empty --disk, so Raster, the shell and edit stopped with
  "--disk : not a directory" in 0.5.0 and 0.5.1. Now they use the default
  disk, %USERPROFILE%\BooleOS, and the Windows CI runs the launcher as the
  zip lays it out.

### Tested

- Tested against BooleOS 0.33.0 (its closing commit, before the tag): the
  same ABI (0.32) and the same user programs as 0.32.0, so nothing new to
  support; selftest 48/48. The programs Balun installs stay 0.32.0's.

## [0.5.1] - the host's cursor hidden over the window

### Fixed
- Over the Balun window only Raster's own pointer shows: balun-gui hides the
  host's mouse cursor while it is over the window (SDL hides it only there,
  on X11, Wayland and Windows), where both cursors used to show. The
  `window_*` test cases check it (new `cursor:` test step).
- The release workflow's Arch job installs what the PKGBUILD lists
  (`depends`, `makedepends`), and so does the packaging check, so the two
  cannot drift apart: 0.5.0's first release run stopped at the missing
  `hicolor-icon-theme`, which only the packaging check installed.

## [0.5.0] - app menu, a 4:3 window, a default disk

Tested against BooleOS 0.32.0 (stable), on Linux and on Windows: selftest
48/48 on both.

### Added
- A default disk. Without `--disk`, Balun uses the `BooleOS` folder in the
  home folder (`~/BooleOS`, `%USERPROFILE%\BooleOS`) or `BALUN_DISK`, makes it
  with a `README.TXT` when it is missing and prints the folder on one line, so
  the selftest, the shell and edit work without options. `--temp-disk` is a
  throwaway disk deleted at the end, `--no-disk` the old behaviour. `balun-app`
  uses the default disk (it used `~/.local/share/balun/disk`). Tests:
  `default_disk`, `balun_disk_env`, `temp_disk`, `no_disk`.
- Each release gets `balun-guests-A.B.C.zip`, the programs of the BooleOS
  release Balun was tested against (Raster, the shell and the others) with
  their `ramfs.img`, built from that BooleOS tag (`tools/guests-pack.sh`),
  so Raster can be tried without a toolchain. README: "Try Raster".
- BooleOS programs in the app menu: the `.deb`, `.rpm` and Arch packages,
  and `make install` after the new `make apps`, install the programs of the
  BooleOS release Balun goes with (`tools/booleos-release.sh`, from the
  ABI) and desktop entries with icons for Raster, the shell and edit
  (`desktop/`). `balun-app NAME` runs them, with
  the default disk, `~/BooleOS`. On Windows the zip carries them
  in `booleos\` with `balun-app.cmd`, and Scoop adds Start menu shortcuts.
  `tests/desktop.sh` (in CI) validates the entries and runs them; the
  package jobs check them after installing.
- `tools/packaging.py booleos`, and `check` now also checks the BooleOS
  release in the RPM spec and the PKGBUILDs.

### Changed

- The window keeps the framebuffer's 4:3 shape, so there are no black bars
  beside the picture: it opens at 1024x768, or at the largest 4:3 size that
  fits a smaller screen, and goes back to 4:3 after a resize, unless it is
  maximized or fullscreen. New test steps `size:` and `winsize:` and the
  `window_*` cases check it with SDL's dummy driver, X11 (also on a
  1280x720 screen) and Wayland.
- The Scoop manifest installs the Windows zip, from
  `packaging/scoop/balun.json` (written to `bucket/` with the release).
- The version is 0.5.0.

### Changed

- `CONTRIBUTING.md`: a release moves the `[Unreleased]` entries under their
  version heading.

## [0.4.0] - BooleOS 0.32, packages

Tested against BooleOS 0.32.0 (stable), on Linux and on Windows: selftest
48/48 on both.

### Added

- ABI 0.32, BooleOS 0.32's installer calls: `disk_info` (46), `disk_io`
  (47), `disk_format` (48) and `boot_image` (49), with the kernel's checks
  in the kernel's order. The disk is shown as the 32 MB FAT16 ATA disk
  BooleOS is tested with, its volume always mounted: raw reads and writes
  and a format are refused with `EBUSY`, so `install` stops with its "in
  use" message and nothing ever writes raw sectors. Without `--disk` there
  is no disk (`ENODEV`). `boot_image` gives the `--ramfs` image, or packs a
  `--ramfs` directory into one the way `tools/make_ramfs.py` does. New test
  cases `install_mounted` and `boot_image_dir`.

- Packages: an RPM spec for Fedora (built by COPR, `.copr/Makefile`) and
  openSUSE, `debian/` for Debian and Ubuntu, AUR PKGBUILDs (`balun` from
  source, `balun-bin` from the release binaries), a Scoop bucket in this
  repository and winget manifests (`packaging/README.md`). The `packaging`
  workflow builds, installs and runs each of them on its own system.
- The release workflow: on each GitHub release it adds the Linux binaries,
  a `.deb`, an `.rpm` and a Windows zip, writes the sha256 of the files into
  the manifests and, with the secrets set, sends the packages to COPR, the
  AUR, OBS and winget.
- `make install` (both programs into `$(PREFIX)/bin`) and
  `tools/packaging.py` (version and hashes of every package). The
  maintainer is BooleSystems <theshannondev@gmail.com>.
- Each release also gets an Arch package (`.pkg.tar.zst`, for
  `pacman -U`), built from the tag with the source PKGBUILD. The release
  workflow can be run by hand with `only_files` to add missing files to an
  existing release without touching the manifests.
- Fedora packages come from the COPR project `shannondev/balun`
  (`dnf copr enable shannondev/balun`); the `copr` workflow asks it for a
  build by hand.

### Fixed

- `balun-gui` builds with SDL older than 2.24 (Ubuntu 22.04 has 2.0.20):
  it tries Wayland and then SDL's own choice through `SDL_VIDEODRIVER`.

### Changed

- The Scoop manifest moves to a new version only with the release
  (`tools/packaging.py hashes`), since Scoop installs straight from
  `stable`; `tools/packaging.py version` leaves it on the last release.
- `CONTRIBUTING.md`: on each BooleOS stable release Balun's CI runs against
  it, and a new Balun version comes out only when that release brings
  something Balun has to support (new ABI, new or changed system calls). A
  green run with nothing new means no Balun release.

## [0.3.0] - Windows, a window, BooleOS 0.31

Tested against BooleOS 0.31.0 (stable), on Linux and on Windows: selftest
47/47 on both.

### Added
- Windows host (`src/host/windows/`): `balun.exe`, a 32-bit MinGW-w64
  program, runs the same BooleOS programs as on Linux, shell, pipes,
  `fork()` and the selftest included. A vectored exception handler catches
  `int 0x80`; each BooleOS process is a new `balun.exe` that its parent
  fills in before it runs, since Windows has no `fork()`.
- A window for programs that draw: `balun-gui` (SDL2, `make gui`) shows a
  1024x768x32 framebuffer, and `fb_info`, `fb_take` and `fb_blit` work as
  on BooleOS. Keys and the mouse in the window become BooleOS input events
  for the program that owns the screen. Raster runs. `--gui auto|on|off`;
  without the helper or a display Balun stays in text mode and the fb calls
  return -ENODEV. On Linux the window goes to Wayland first and to X11
  without it; `SDL_VIDEODRIVER` still chooses.
- Tests: Raster under Balun with SDL's dummy video driver, checked from
  pictures of the window (`tests/raster_check.py`), and the selftest with
  a window. On Linux the same test runs on Xvfb and on a headless weston
  (Wayland first, X11 without it, the person's `SDL_VIDEODRIVER` wins). CI runs every test on Windows too, against BooleOS `stable` and
  `nightly`, and builds `balun-gui` on both hosts.

- `seek` (45), as in BooleOS 0.31: moves the position of a ramfs or disk
  file from the start, the current position or the end; -ESPIPE for a pipe
  or the screen, -EINVAL past the end or before the start.

### Changed
- ABI 0.31. Follows BooleOS 0.30: a CPU fault in any program but the first
  prints BooleOS's `[FAULT] stopped` line and ends only that program
  (selftest check 44).
- Follows BooleOS 0.31: a program starts with `argc`, `argv` and an empty
  `envp` on its stack (the argument split at spaces and tabs), the general
  registers zero, only IF set in EFLAGS, the x87 unit as after `fninit` and
  MXCSR 0x1F80. `getarg` returns each process's own argument, not the
  last one any program passed to `exec`. The `[EXEC] spawned` line shows
  that first esp.
- A write to a disk file moves the size `seek` sees from the end.
- Guest programs built with the host gcc use `-fno-omit-frame-pointer`:
  GCC 13 stores the result of `__builtin_ia32_readeflags_u32` to the wrong
  stack slot when it addresses it from esp (selftest check 47 read 0
  instead of the start flags).
- While a program owns the screen, what it writes to the console goes to
  the serial log only, as on BooleOS.

## [0.2.0] - BooleOS 0.29

Tested against BooleOS 0.29.0 (stable): selftest 42/42.

### Added
- `clock` (43): the monotonic clock in nanoseconds, from the same 10 ms
  ticks as `uptime`; the real-time clock returns -ENODEV.
- `icmp_echo` (44): checks its arguments like BooleOS and returns -ENODEV,
  since Balun has no network card.
- Tests: BooleOS's binary compatibility programs (`tools/compat`, built for
  0.27, 0.28 and 0.29) and `abicheck` run as test cases.
- `tools/check-abi.sh` also compares the error codes with
  `kernel/nos_errno.h`.
- CONTRIBUTING.md: each Balun release follows the latest BooleOS stable
  release, and the steps to update Balun when a new one comes out.

### Changed
- ABI 0.29. Failed calls return the negative error codes BooleOS 0.29
  returns (`-ENOENT`, `-EBADF`, `-EFAULT`, `-EINVAL`, ...) instead of -1;
  an unknown call number and `--lenient` return -ENOSYS.
- `setcolor` and `set_raw_mode` reject out-of-range arguments with
  -EINVAL, as BooleOS 0.29 does.
- Guest programs are linked with `-lgcc`, as BooleOS 0.29 links them.

## [0.1.1] - BooleOS selftest 41/41

Tested against BooleOS 0.28.0 (stable).

### Added
- `pageref`: Balun keeps the copy-on-write counts BooleOS keeps. After
  `fork()` every guest page is shared and write-protected; the first write
  (by the program or by a call such as `read` or `getcwd`) gives the writer
  its own copy. `src/core/pages.c`.
- PCI: `pci_list` (the shell's `lspci`) and `pci_find` show the bus of
  QEMU's default `pc` machine, the one BooleOS is tested on, without the
  network card.
- `--deny NUM`: treat a system call as unsupported, to see whether a
  program needs it.
- Tests: `cowcall` (calls that write into a shared page), `pci`, `pageref`;
  the selftest case now needs every check to pass, with no `--lenient`.

### Changed
- CI runs twice: against BooleOS `stable` (must pass; releases come from
  it) and against BooleOS `nightly` (an early warning that never blocks).

### Fixed
- `pci_find` returned -1, which programs read as "found".

## [0.1.0] - first version

BooleOS 0.28 programs on Linux: the ELF loader, the system calls, the
ramfs, a directory as the FAT16 disk, the console on a terminal, fork,
exec and pipes. Tested against BooleOS 0.28.0-nightly.
