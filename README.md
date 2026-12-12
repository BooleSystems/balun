# Balun

Balun runs BooleOS programs on Linux. It loads a BooleOS i686 ELF program
into an ordinary Linux process and answers its system calls (`int 0x80`)
itself, so a program built for BooleOS runs in a terminal without a virtual
machine.

A balun is the transformer that joins a balanced line to an unbalanced one.
Its twin going the other way, Rectifier (Linux programs on BooleOS), is
planned for after BooleOS 1.0.

## Status

Balun 0.1.0 implements the BooleOS 0.28 system call ABI (BooleOS
`0.28.0-nightly`). Text-mode programs work: `hello`, `init`, `cat`,
`forktest` and the shell (`ls`, `cd`, `mkdir`, `cat`, `run`, `ps`, pipes,
background programs). The BooleOS selftest passes 36 of its 41 checks; the
other 5 need PCI devices or the `pageref` call (see Differences).

| Balun | BooleOS ABI | Tested against        |
|-------|-------------|-----------------------|
| 0.1.0 | 0.28        | BooleOS 0.28.0-nightly |

Every BooleOS program built since 0.28 carries an ABI note. `balun --info
PROGRAM` prints the ABI a program was built for. A program built for a newer
ABI than Balun's is refused (exit code 126); one built for an older ABI, or
with no note at all (built before 0.28), runs with a warning.

## Building

Balun is a static, non-PIE 32-bit x86 program. On a 64-bit Debian or Ubuntu
system:

```
sudo apt-get install gcc-multilib
make
```

To build the BooleOS user programs and run the tests, point `BOOLEOS` at a
BooleOS checkout (the `nightly` branch):

```
make guests BOOLEOS=../BooleOS
make test
```

`make guests` builds BooleOS's `user/` programs out of tree into
`build/guests`, with `i686-elf-gcc` when it is installed and the host gcc
otherwise; nothing in the BooleOS tree changes. `tools/check-abi.sh
../BooleOS` compares Balun's copy of the system call numbers and the ABI
version with BooleOS. CI (`.github/workflows/test.yml`) does all of this on
every push and once a day against BooleOS nightly.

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
| `--disk DIR` | a directory that stands in for the FAT16 disk (8.3 names, case-insensitive) |
| `--ramfs PATH` | the ramfs: a `ramfs.img` (as BooleOS builds it) or a directory of files |
| `--timeout SECS` | end the session after SECS seconds |
| `--lenient` | an unsupported call returns -1 instead of stopping the program |
| `--ansi`, `--no-ansi` | colours and cursor moves (default: on when stdout is a terminal) |
| `--echo`, `--no-echo` | echo what the program reads (default: on when stdin is a terminal) |
| `-v`, `--verbose` | the BooleOS serial log on stderr |
| `--version` | Balun's version and ABI |

The shell, with a disk:

```
mkdir disk
balun --disk disk --ramfs build/guests/ramfs.img build/guests/shell.elf
```

Ctrl+C reaches the program like on BooleOS; Ctrl+\ ends the session.

Exit codes: the first program's own exit code, or

| Code | Meaning |
|------|---------|
| 124 | `--timeout` ran out |
| 125 | the program made a system call Balun does not support (the message names the call number) |
| 126 | the program could not be loaded (bad ELF, newer ABI) |
| 127 | the program was not found |
| 128+N | the program crashed (139 for a page fault) |
| 130 | Ctrl+\ |

When the first program ends, anything it left running (a background `run`,
a forked child) gets 2 seconds to finish and is then stopped.

## Differences from BooleOS

- No `pageref` (copy-on-write reference counts): Linux does copy-on-write
  itself and does not expose the counts. The call stops the program with
  exit code 125, or returns -1 with `--lenient`.
- No PCI, USB, network or framebuffer devices; the GUI (Raster) does not
  run yet.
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
  sys.c           the system calls and what each one does in BooleOS
  fs.c            the ramfs and the FAT16 rules (8.3 names, busy files)
  console.c       the VGA console and the keyboard on a terminal
  proc.c          the process table every guest process shares
  main.c          the balun command
src/host.h        what core needs from the host, and nothing else
src/host/linux/   the Linux host
  cpu.c           catching int 0x80 (seccomp, SIGSYS), faults, starting guest code
  system.c        memory at fixed addresses, processes, the session supervisor, time
  files.c         files, directories and pipes
  terminal.c      raw terminal input, stdout and stderr
```

`src/core` includes only standard C headers and `host.h`; it is built with
`-std=c11` and no POSIX definitions, so a Linux call slipping into it fails
the build. `make HOST=<name>` picks the `src/host/<name>` directory.

On Linux every BooleOS process is a Linux process. The guest program is
mapped at its real addresses (from 0x00800000), and a seccomp filter turns
every system call made from below 0x08000000 into a SIGSYS, which Balun
handles on its own stack and passes to `core_syscall()`. BooleOS `fork()` is
a Linux `fork()`; `exec()` starts a new process that loads the new program.

A Windows host would be a `src/host/windows/` written against the same
`host.h`: `VirtualAlloc` at the fixed addresses, a vectored exception
handler that catches `int 0x80` (it raises an access violation in user mode
on Windows), and Win32 files, pipes and console with virtual terminal
processing. The hard part is `host_fork()`: Windows has no `fork()`, so that
backend has to copy the guest's memory into a new process the way Cygwin
does. It is not written yet; the BooleOS ABI is still changing before 1.0.

## License

Balun is free software under the GNU General Public License, version 3 or
(at your option) any later version (`GPL-3.0-or-later`); the full text is in
[LICENSE](LICENSE). Every source file starts with its SPDX line.

Copyright (c) 2026 TheShannonDev. Parts of Balun follow the BooleOS kernel's
code (system call behaviour, ELF and ABI note checks, FAT16 name rules) and
keep BooleOS's copyright.
