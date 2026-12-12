# Changelog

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
