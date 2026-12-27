# Balun

**English** | [Português](translations/README.pt-BR.md) | [Español](translations/README.es.md) | [简体中文](translations/README.zh-CN.md) | [हिन्दी](translations/README.hi.md) | [Français](translations/README.fr.md)

Balun runs BooleOS programs on Linux and Windows. It loads a BooleOS i686
ELF program into an ordinary process of the host and answers its system
calls (`int 0x80`) itself, so a program built for BooleOS runs in a terminal
without a virtual machine. Programs that draw, such as Raster, get a window.

A balun is the transformer that joins a balanced line to an unbalanced one.
Its twin going the other way, Rectifier (Linux programs on BooleOS), is
planned for after BooleOS 1.0.

## Status

Balun 0.7.0 implements every system call of the BooleOS 1.0 ABI and is tested
against BooleOS 1.0.0-rc.1, on Linux and on Windows. Text-mode programs
work: `hello`, `init`, `cat`, `forktest` and the shell (`ls`, `cd`, `mkdir`,
`mv`, `cat`, `run`, `ps`, `lspci`, pipes, background programs). So does
Raster, the BooleOS desktop, in a window with the keyboard and the mouse. The
BooleOS selftest passes all 52 of the checks it runs, and so does the binary
compatibility program BooleOS keeps in `tools/compat` for 1.0. A crash in a
program other than the first ends only that program. Files have long names,
as on BooleOS 1.0. The installer's disk calls see Balun's disk as a 32 MB
FAT16 ATA disk whose volume is always mounted, so raw sector access and
formatting are refused as BooleOS refuses them on a mounted disk, and
`install` says so; Balun never writes raw sectors.

| BooleOS ABI | Balun          | Tested against |
|-------------|----------------|----------------|
| 0.28        | 0.1.0 to 0.1.1 | BooleOS 0.28.0 |
| 0.29        | 0.2.0          | BooleOS 0.29.0 |
| 0.31        | 0.3.0          | BooleOS 0.31.0, Linux and Windows |
| 0.32        | 0.4.0 to 0.5.2 | BooleOS 0.32.0 and 0.33.0, Linux and Windows |
| 0.34        | 0.6.0          | BooleOS 0.34.0, Linux and Windows |
| 1.0         | 0.7.0          | BooleOS 1.0.0-rc.1, Linux and Windows |

Each Balun release targets the latest BooleOS release (BooleOS's `stable`
branch). On every new BooleOS stable version Balun's CI runs against it, and
a new Balun version comes out only when that BooleOS release brings
something Balun has to support (a new ABI, new or changed system calls).
BooleOS's `nightly` is only watched, as a warning of what the next release
will change. The steps are in [CONTRIBUTING.md](CONTRIBUTING.md).

Every BooleOS program carries an ABI note. `balun --info PROGRAM` prints the
ABI a program was built for. A program built for a newer ABI than Balun's is
refused (exit code 126), and so is one built before BooleOS 1.0, as BooleOS
itself refuses it: recompile it, or use Balun 0.6.0 with BooleOS 0.34. A
release of Balun paired with a BooleOS release candidate is a pre-release on
GitHub, and the package managers stay on the version before it.

## Installing

Each release has ready files on its
[GitHub release page](https://github.com/BooleSystems/balun/releases): the
Linux binaries, a `.deb` (Debian 12 and later, Ubuntu 24.04 and later), an
`.rpm` (Fedora), a `.pkg.tar.zst` (Arch) and the Windows files. On Arch,
download the `.pkg.tar.zst` and install it with
`sudo pacman -U balun-X.Y.Z-1-x86_64.pkg.tar.zst` (until the AUR packages
are up, a new version means downloading the new file).

On Windows, [Scoop](https://scoop.sh) installs and updates it:

```
scoop bucket add balun https://github.com/BooleSystems/balun
scoop install balun/balun
```

`scoop update balun` gets a new version.

On Fedora, from [COPR](https://copr.fedorainfracloud.org/coprs/shannondev/balun/)
(once its first build is done); `dnf upgrade` gets new versions:

```
sudo dnf copr enable shannondev/balun
sudo dnf install balun
```

Packages for Arch (AUR), Debian, Ubuntu and openSUSE (OBS) and winget are
prepared in [packaging/](packaging/README.md) and come as soon as they are
published.

On Linux, `balun` and `balun-gui` have to sit in the same directory (balun
looks for the window helper next to itself); every package does that.

## In the app menu

The packages (`.deb`, `.rpm`, Arch, and `make install` with `make apps`)
also install the programs of the BooleOS release Balun goes with, and put
three of them in the app menu, next to the rest of your apps: **Raster
(BooleOS)**, the desktop, in a window, and **BooleOS Shell** and **BooleOS
Edit**, in a terminal. Behind them is `balun-app NAME`, which runs any of
those programs (`raster`, `shell`, `edit`, `cat`, ...) from
`/usr/share/balun/booleos/ramfs.img`, with Balun's default disk,
`~/BooleOS` (see "The disk" below).

On Windows, Scoop puts the same three in the Start menu (Scoop Apps), and
`balun-app NAME` works from a terminal; the disk is
`%USERPROFILE%\BooleOS`.

From a source checkout:

```
tools/fetch-booleos.sh booleos-src      # the paired BooleOS release
make && make gui && make apps BOOLEOS=booleos-src
sudo make install PREFIX=/usr
```

## Try Raster

Each release also has `balun-guests-A.B.C.zip`: the programs of the
BooleOS release Balun was tested against (Raster, the shell, `edit`, `cat`
and the others) with the ramfs image they boot with, so nothing has to be
built. Unzip it and, from its directory:

```
balun --ramfs ramfs.img raster.bapp
```

Raster, the BooleOS desktop, opens in a window. The shell is
`balun --ramfs ramfs.img shell.bapp`; what it saves goes to `~/BooleOS`
(from 0.5.0; see "The disk").
With a package installed (from 0.5.0) they are in the app menu instead:
see "In the app menu".

## Building

On Linux, Balun is a static, non-PIE 32-bit x86 program. On a 64-bit Debian
or Ubuntu system:

```
sudo apt-get install gcc-multilib
make
```

On Windows, build it in an MSYS2 MINGW32 shell (or cross-compile from Linux
with `make HOST=windows CC=i686-w64-mingw32-gcc`):

```
pacman -S make python mingw-w64-i686-gcc
make HOST=windows
```

The window for programs that draw is a second program, `balun-gui`, built
with SDL2. It goes next to `balun`; without it Balun runs only text-mode
programs.

On Linux:

```
sudo apt-get install libsdl2-dev pkg-config
make gui
sudo make install        # both to /usr/local/bin (PREFIX=... to change it)
```

On Windows, `balun-gui.exe` is a 64-bit program (it shares only plain
32-bit fields with `balun.exe`, and MSYS2 has SDL2 for 64-bit Windows):

```
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf
PATH=/mingw64/bin:$PATH make gui HOST=windows
```

To build the BooleOS user programs and run the tests, point `BOOLEOS` at a
BooleOS checkout (its `stable` branch, the latest release):

```
make guests BOOLEOS=../BooleOS
make test
```

`make guests` builds BooleOS's `user/` programs out of tree into
`build/guests`, with `i686-elf-gcc` when it is installed and the host gcc
otherwise; nothing in the BooleOS tree changes. `tools/check-abi.sh
../BooleOS` compares Balun's copy of the system call numbers and the ABI
version with BooleOS. On Windows, `make test HOST=windows` runs the same
tests; CI builds the BooleOS programs once, on Linux, and hands them to the
Windows job. CI (`.github/workflows/test.yml`) does all of this on
every push and once a day, on Linux and on Windows, twice each:

- against BooleOS `stable`: this job has to pass, and a Balun version is
  released only when it does;
- against BooleOS `nightly`: an early warning. It can fail while BooleOS
  works on a new ABI (a new system call, a new ABI version) and never blocks
  a Balun release; it says what the next Balun version will have to add.

## Using it

```
balun [options] PROGRAM [ARG...]
balun --info PROGRAM
```

`PROGRAM` is a file on this computer, or a BooleOS name looked up the way
BooleOS does it: the ramfs first, then the disk. The words after it become
the one argument string the program reads with `nos_getarg()`.

| Option | What it does |
|--------|--------------|
| `--disk DIR` | a directory that stands in for the FAT16 disk (long names, case-insensitive) |
| `--temp-disk` | a new, empty disk, deleted when the session ends |
| `--no-disk` | no disk at all |
| `--ramfs PATH` | the ramfs: a `ramfs.img` (as BooleOS builds it) or a directory of files |
| `--timeout SECS` | end the session after SECS seconds |
| `--lenient` | an unsupported call returns -ENOSYS (-38) instead of stopping the program |
| `--gui MODE` | `auto`, `on` or `off`: a window for programs that draw (see below) |
| `--deny NUM` | treats system call NUM as unsupported, to see whether a program needs it (can be repeated) |
| `--ansi`, `--no-ansi` | colours and cursor moves (default: on when stdout is a terminal) |
| `--echo`, `--no-echo` | echo what the program reads (default: on when stdin is a terminal) |
| `-v`, `--verbose` | the BooleOS serial log on stderr |
| `--version` | Balun's version and ABI |

### The disk

Without `--disk`, the disk is the `BooleOS` folder in your home folder
(`~/BooleOS`, on Windows `%USERPROFILE%\BooleOS`), or the folder in
`BALUN_DISK`. Balun makes it the first time, with a `README.TXT` saying
what it is, and prints the folder it uses on one line. It is a folder of
its own and not your home folder itself, because BooleOS programs make and
delete files on the disk (the selftest does). Files you copy in there show
up in BooleOS if a FAT disk could hold their name (printable ASCII, none of
`\ / : * ? " < > |`, not ending in a dot or a space; case does not matter);
files a program saves stay for the next run. `--temp-disk` gives a throwaway disk instead,
and `--no-disk` none, as on a machine without one.

The shell:

```
balun --ramfs build/guests/ramfs.img build/guests/shell.bapp
```

Ctrl+C reaches the program like on BooleOS; Ctrl+\ ends the session.

Raster, in a window:

```
balun --ramfs build/guests/ramfs.img build/guests/raster.bapp
```

With `--gui auto` (the default) Balun starts `balun-gui` when it is next to
`balun` and there is a display (on Linux, `DISPLAY` or `WAYLAND_DISPLAY`).
On Linux the window goes to Wayland when there is a Wayland session (GNOME,
KDE, COSMIC, sway...) and to X11 otherwise, instead of SDL's own default of
X11 through XWayland; set `SDL_VIDEODRIVER` (for example `x11`) to choose
yourself. `balun-gui --video-drivers` lists the drivers its SDL has, and
`-v` shows the one the window used.
The window is a 1024x768 BooleOS screen: it opens when a program takes the
screen (`fb_take`) and hides when the program lets it go or ends. While it
is open the program gets the keys and the mouse from the window, and its
text output goes to the serial log (`-v`), as on BooleOS. Closing the window
sends Esc. With `--gui off`, or without the helper or a display, Balun is a
BooleOS machine in text mode: `fb_info` returns -ENODEV and Raster says the
screen is in text mode. `--gui on` fails if the window cannot be opened.

Exit codes: the first program's own exit code, or

| Code | Meaning |
|------|---------|
| 124 | `--timeout` ran out |
| 125 | the program made a system call Balun does not support, or one given to `--deny` (the message names the call number). Today Balun supports every call of its ABI, so this comes from a newer program or `--deny` |
| 126 | the program could not be loaded (bad ELF, newer ABI) |
| 127 | the program was not found |
| 128+N | the program crashed (139 for a page fault) |
| 130 | Ctrl+\ |

When the first program ends, anything it left running (a background `run`,
a forked child) gets 2 seconds to finish and is then stopped.

## Differences from BooleOS

- `pageref` answers what BooleOS would: Balun counts, for every guest
  page, how many processes share it after `fork()`, and the first write to
  a shared page gives the writer its own copy (Linux does the copying).
  One difference: a `read` into a buffer gives the reader its own copy of
  the whole buffer at once, where BooleOS copies only the pages it writes.
- PCI shows the bus of the machine BooleOS is tested on (QEMU's default
  `pc` machine: 440FX host bridge, PIIX3 ISA and IDE, PIIX4 ACPI, VGA),
  without the network card and without BARs. The devices are only names:
  nothing can be done with them.
- No USB or network devices. With no network card, `icmp_echo` returns
  -ENODEV and `ping` -1, as on a BooleOS machine without one.
- The framebuffer is always 1024x768 at 32 bits. The window opens at that
  size, or smaller when the screen has no room for it, and always keeps its
  4:3 shape: after a resize it takes back that shape, so the picture fills
  it with no black bars (a maximized or fullscreen window can still have
  them). The mouse is the window's pointer: moves
  reach the program as relative moves, and each time a program takes the
  screen Balun first moves its pointer to the top left corner and then to
  where the window's pointer is. Over the window only the program's own
  pointer shows (Raster draws one): the host's cursor is hidden there.
- A crash in the first program ends the session (on BooleOS that is the
  boot shell); a crash in any other program prints BooleOS's `[FAULT]
  stopped` line and ends only that program.
- `clock(MONOTONIC)` counts from the start of the Balun session in 10 ms
  ticks, like `uptime`; `clock(REALTIME)` returns -ENODEV, as on BooleOS
  0.29.
- Failed calls return the same negative error codes BooleOS returns
  (`-ENOENT`, `-EBADF`, `-EFAULT`, ...; `kernel/nos_errno.h`), and an
  unknown call number returns -ENOSYS.
- `meminfo` and the `ps` columns RUNS and ESP are approximations: the
  numbers BooleOS gets from its own memory manager and scheduler do not
  exist on Linux.
- Programs run as fast as the host lets them, so anything that spins on a
  timer (`spintest`) runs far faster than under QEMU.

## How Balun is built

The code is in two parts, so that a second host operating system can be
added without touching the BooleOS side:

```
src/core/         BooleOS itself, the same on every host
  abi.h           system call numbers, limits, the ABI note
  elf.c           checking a program the way the BooleOS kernel does
  guest.c         a program's memory, start and end
  pages.c         copy-on-write accounting, for pageref
  sys.c           the system calls and what each one does in BooleOS
  fs.c            the ramfs and the FAT16 rules (long names, busy files)
  console.c       the VGA console and the keyboard on a terminal
  gui.c           the framebuffer and the window's input events
  proc.c          the process table every guest process shares
  main.c          the balun command
src/host.h        what core needs from the host, and nothing else
src/host/linux/   the Linux host
  cpu.c           catching int 0x80 (seccomp, SIGSYS), faults, starting guest code
  system.c        memory at fixed addresses, processes, the session supervisor, time
  files.c         files, directories and pipes
  terminal.c      raw terminal input, stdout and stderr
  gui.c           starting balun-gui
src/host/windows/ the Windows host, the same files
src/gui/          balun-gui, the window (SDL2), the same code on both hosts
```

`src/core` includes only standard C headers and `host.h`; it is built with
`-std=c11` and no POSIX definitions, so a Linux call slipping into it fails
the build. `make HOST=<name>` picks the `src/host/<name>` directory.

On Linux every BooleOS process is a Linux process. The guest program is
mapped at its real addresses (from 0x00800000), and a seccomp filter turns
every system call made from below 0x08000000 into a SIGSYS, which Balun
handles on its own stack and passes to `core_syscall()`. BooleOS `fork()` is
a Linux `fork()`; `exec()` starts a new process that loads the new program.

On Windows, `int 0x80` from user mode is an access violation, which a
vectored exception handler catches and passes to `core_syscall()`. Windows
has no `fork()`, so every BooleOS process is a new `balun.exe`, started
suspended and filled in by its parent before it runs: the guest's memory,
Balun's own globals (in sections of their own), its heap (an arena at a
fixed address) and the shared mappings, all at the same addresses, since
`balun.exe` is linked at a fixed base without ASLR. Files and pipes are
inheritable handles, and a job object holds the session's processes.
`src/host/windows/win.h` has the details.

The window is a separate program so that `balun` itself stays free of SDL
and of the host's graphics libraries. `balun` and `balun-gui` share a block
of memory (`src/core/gui.h`): the pixels, the owner of the screen and a ring
of input events. Every guest process maps the block, so `fb_blit` copies
straight into it and `balun-gui` shows the new frame.

## License

Balun is free software under the GNU General Public License, version 3 or
(at your option) any later version (`GPL-3.0-or-later`); the full text is in
[LICENSE](LICENSE). Every source file starts with its SPDX line.

Copyright (c) 2026 TheShannonDev. Parts of Balun follow the BooleOS kernel's
code (system call behaviour, ELF and ABI note checks, FAT16 name rules) and
keep BooleOS's copyright.
