# Balun's packages

Balun is packaged for the popular Linux distributions and for Windows, so
it can be installed and updated with the system's package manager.

| System | Package manager | Files here | Where it is published |
|--------|-----------------|------------|-----------------------|
| Fedora | dnf (COPR) | `rpm/balun.spec`, `../.copr/Makefile` | the COPR project `shannondev/balun` |
| openSUSE | zypper (OBS) | `rpm/balun.spec`, `obs/_service` | an OBS project |
| Debian, Ubuntu | apt (OBS) | `../debian/`, `obs/balun.dsc`, `obs/_service` | the same OBS project |
| Arch | AUR helper (yay, paru) | `arch/balun/` (from source, needs [multilib]), `arch/balun-bin/` (release binaries) | the AUR |
| Windows | Scoop | `../bucket/balun.json` | this repository (a Scoop bucket) |
| Windows | winget | `winget/` | microsoft/winget-pkgs |

The GitHub release of each version also gets a `.deb`, an `.rpm`, the
Linux binaries and a Windows zip (`.github/workflows/release.yml`).

## Versions and hashes

`tools/packaging.py` keeps every file in step:

- `tools/packaging.py version X.Y.Z` before the tag: the version in
  `src/core/balun.h` and in every package (with a changelog entry in the
  spec and in `debian/changelog`), except Scoop.
- `tools/packaging.py hashes DIR` after the release: the sha256 of the
  release files go into the PKGBUILDs, `.SRCINFO`, Scoop and winget, and
  Scoop moves to the new version. The release workflow does this by itself
  and commits it to `stable`. Scoop waits for the release because it reads
  `bucket/balun.json` from `stable`: it must never name files that do not
  exist yet.
- `tools/packaging.py check`: every package says `BALUN_VERSION`, Scoop the
  same or the version before (CI).

The `packaging` workflow builds, installs and runs every package on its own
system on each push: Fedora and openSUSE (RPM, made the way COPR makes it),
Debian and two Ubuntu versions (.deb), Arch (both PKGBUILDs, and `.SRCINFO`
has to match), and Windows (Scoop, and the winget manifests).

## Publishing (once per service)

These need accounts of the project's owner, so they are set up by hand once.
After that the release workflow sends every new version on by itself, using
the repository secrets named below. A missing secret only skips its step.

- **COPR (Fedora):** the Fedora account `shannondev` and its COPR project
  `balun` (`shannondev/balun`), with the Fedora chroots (x86_64). Its API
  token (`~/.config/copr` from https://copr.fedorainfracloud.org/api/) goes
  in the `COPR_CONFIG` secret. The release workflow asks for a build from
  the commit with the hashes (method `make_srpm`); the `copr` workflow asks
  for one by hand, from any branch or tag (the first build, a rebuild).
- **AUR (Arch):** an AUR account with an SSH key. The packages `balun` and
  `balun-bin` are created by the first push; the private key goes in the
  `AUR_SSH_KEY` secret.
- **OBS (Debian, Ubuntu, openSUSE):** an openSUSE account; a package
  `balun` with `obs/_service` as its only file, and repositories for Debian
  12, Debian 13, Ubuntu 22.04, Ubuntu 24.04 and openSUSE Tumbleweed. A
  token (`osc token --create`) for that package goes in the `OBS_TOKEN`
  secret.
- **winget:** a GitHub token (public_repo) of the account that opens the
  pull requests to microsoft/winget-pkgs goes in the `WINGET_TOKEN` secret.
  The first version is reviewed by the winget maintainers.
- **Scoop:** nothing to set up; the bucket is this repository.

The maintainer in the package files is `BooleSystems <theshannondev@gmail.com>`,
the project's contact address (the same as in BooleOS's SECURITY.md).
