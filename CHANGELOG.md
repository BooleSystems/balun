# Changelog

## [Unreleased]

### Added
- CONTRIBUTING.md: each Balun release follows the latest BooleOS stable
  release, and the steps to update Balun when a new one comes out.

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
