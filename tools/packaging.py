#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Keeps Balun's packages in step with its version.

  tools/packaging.py check           every package says BALUN_VERSION (the
                                     Scoop manifest may still say the last
                                     release, see below)
  tools/packaging.py version X.Y.Z   set the version everywhere, before the tag
                                     (src/core/balun.h too), except Scoop
  tools/packaging.py booleos         set the BooleOS release whose programs the
                                     packages install (tools/booleos-release.sh,
                                     from src/core/abi.h) in the RPM spec and
                                     the PKGBUILDs, after an ABI update
  tools/packaging.py hashes DIR      after the release: the sha256 of the files
                                     of the GitHub release (and the source
                                     tarballs: Balun's as src.tar.gz, BooleOS's
                                     as booleos.tar.gz) found in DIR go into
                                     the AUR PKGBUILDs, the Scoop manifest and
                                     the winget manifests

Scoop reads bucket/balun.json straight from the stable branch, so it has to
name files that exist: it moves to a new version only with `hashes`, once
the release is out, and until then keeps the previous one. `hashes` writes
it from packaging/scoop/balun.json, the manifest of the next release.

The packages (see packaging/README.md):
  packaging/rpm/balun.spec            Fedora (COPR), openSUSE (OBS)
  debian/                             Debian, Ubuntu (.deb, OBS)
  packaging/obs/                      Debian, Ubuntu, openSUSE on OBS (apt, zypper)
  packaging/arch/balun{,-bin}/        Arch (AUR): PKGBUILD and .SRCINFO
  bucket/balun.json                   Windows (Scoop), written from
                                      packaging/scoop/balun.json
  packaging/winget/                   Windows (winget)
"""

import datetime
import hashlib
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
URL = "https://github.com/BooleSystems/balun"
MAINT = "BooleSystems <theshannondev@gmail.com>"


def path(*p):
    return os.path.join(ROOT, *p)


def read(*p):
    with open(path(*p), encoding="utf-8") as f:
        return f.read()


def write(text, *p):
    os.makedirs(os.path.dirname(path(*p)), exist_ok=True)
    with open(path(*p), "w", encoding="utf-8") as f:
        f.write(text)


def balun_version():
    m = re.search(r'#define BALUN_VERSION "([^"]+)"', read("src", "core", "balun.h"))
    return m.group(1)


def booleos_release():
    abi = read("src", "core", "abi.h")
    maj = re.search(r"#define BALUN_ABI_MAJOR (\d+)", abi).group(1)
    mnr = re.search(r"#define BALUN_ABI_MINOR (\d+)", abi).group(1)
    # ABI 1.0 is the release candidate's until BooleOS 1.0.0 is out
    # (tools/booleos-release.sh says the same)
    return "1.0.0-rc.1" if (maj, mnr) == ("1", "0") else f"{maj}.{mnr}.0"


def booleos_versions():
    """the BooleOS release each package file installs the programs of"""
    v = {}
    v["packaging/rpm/balun.spec"] = re.search(r"^%global booleos_version (\S+)", read("packaging", "rpm", "balun.spec"), re.M).group(1)
    for p in ("balun", "balun-bin"):
        v[f"packaging/arch/{p}/PKGBUILD"] = re.search(r"^_booleos=(\S+)", read("packaging", "arch", p, "PKGBUILD"), re.M).group(1)
    v["packaging/arch/balun/.SRCINFO"] = re.search(r"BooleOS-([0-9.]+(?:-rc\.\d+)?)\.tar\.gz", read("packaging", "arch", "balun", ".SRCINFO")).group(1)
    v["packaging/arch/balun-bin/.SRCINFO"] = re.search(r"balun-guests-([0-9.]+(?:-rc\.\d+)?)\.zip", read("packaging", "arch", "balun-bin", ".SRCINFO")).group(1)
    return v


def package_versions():
    """the version each package file says, by file"""
    v = {}
    v["packaging/rpm/balun.spec"] = re.search(r"^Version:\s*(\S+)", read("packaging", "rpm", "balun.spec"), re.M).group(1)
    v["debian/changelog"] = re.match(r"balun \(([^-)]+)", read("debian", "changelog")).group(1)
    for p in ("balun", "balun-bin"):
        v[f"packaging/arch/{p}/PKGBUILD"] = re.search(r"^pkgver=(\S+)", read("packaging", "arch", p, "PKGBUILD"), re.M).group(1)
        v[f"packaging/arch/{p}/.SRCINFO"] = re.search(r"^\tpkgver = (\S+)", read("packaging", "arch", p, ".SRCINFO"), re.M).group(1)
    v["packaging/obs/balun.dsc"] = re.search(r"^Version: ([^-\s]+)", read("packaging", "obs", "balun.dsc"), re.M).group(1)
    v["bucket/balun.json"] = json.loads(read("bucket", "balun.json"))["version"]
    w = read("packaging", "winget", "BooleSystems.Balun.yaml")
    v["packaging/winget/BooleSystems.Balun.yaml"] = re.search(r"^PackageVersion: (\S+)", w, re.M).group(1)
    return v


def vtuple(v):
    return tuple(int(x) for x in v.split("."))


def check():
    want = balun_version()
    versions = package_versions()
    scoop = versions.pop("bucket/balun.json")
    bad = {f: v for f, v in versions.items() if v != want}
    for f, v in bad.items():
        print(f"{f}: {v}, but BALUN_VERSION is {want}")
    if vtuple(scoop) > vtuple(want):
        print(f"bucket/balun.json: {scoop}, newer than BALUN_VERSION {want}")
        bad["bucket/balun.json"] = scoop
    if bad:
        print("run tools/packaging.py version " + want)
        return 1
    b = booleos_release()
    badb = {f: v for f, v in booleos_versions().items() if v != b}
    for f, v in badb.items():
        print(f"{f}: BooleOS {v}, but the ABI is BooleOS {b}'s")
    if badb:
        print("run tools/packaging.py booleos")
        return 1
    tmpl = json.loads(read("packaging", "scoop", "balun.json"))["version"]
    if tmpl != want:
        print(f"packaging/scoop/balun.json: {tmpl}, but BALUN_VERSION is {want}")
        return 1
    print(f"every package says {want}, with the programs of BooleOS {b}" +
          ("" if scoop == want else f"; Scoop stays on {scoop} until the {want} release (hashes)"))
    return 0


def set_booleos():
    b = booleos_release()
    spec = read("packaging", "rpm", "balun.spec")
    write(re.sub(r"^(%global booleos_version )\S+", rf"\g<1>{b}", spec, flags=re.M),
          "packaging", "rpm", "balun.spec")
    for p in ("balun", "balun-bin"):
        pb = read("packaging", "arch", p, "PKGBUILD")
        old = re.search(r"^_booleos=(\S+)", pb, re.M).group(1)
        if old == b:
            continue
        si = read("packaging", "arch", p, ".SRCINFO")
        pb = re.sub(r"^_booleos=\S+", f"_booleos={b}", pb, flags=re.M)
        if p == "balun":
            # the BooleOS tarball is the second source; its sum comes with `hashes`
            sums = re.search(r"^sha256sums=\(([^)]*)\)", pb, re.M).group(1).split()
            sums[1] = "'SKIP'"
            body = ("\n" + " " * len("sha256sums=(")).join(sums)
            pb = re.sub(r"^sha256sums=\([^)]*\)", f"sha256sums=({body})", pb, flags=re.M)
            lines = si.split("\n")
            k = [i for i, l in enumerate(lines) if l.startswith("\tsha256sums = ")][1]
            lines[k] = "\tsha256sums = SKIP"
            si = "\n".join(lines)
        si = si.replace(f"BooleOS-{old}", f"BooleOS-{b}").replace(f"v{old}.tar.gz", f"v{b}.tar.gz")
        si = si.replace(f"balun-guests-{old}", f"balun-guests-{b}")
        write(pb, "packaging", "arch", p, "PKGBUILD")
        write(si, "packaging", "arch", p, ".SRCINFO")
    print(f"the packages install the programs of BooleOS {b}")


def set_version(new):
    if not re.fullmatch(r"\d+\.\d+\.\d+", new):
        sys.exit(f"not a version: {new}")
    now = datetime.datetime.now(datetime.timezone.utc)
    note = f"Balun {new}, see CHANGELOG.md"

    h = read("src", "core", "balun.h")
    write(re.sub(r'(#define BALUN_VERSION ")[^"]+"', rf'\g<1>{new}"', h), "src", "core", "balun.h")

    spec = read("packaging", "rpm", "balun.spec")
    old = re.search(r"^Version:(\s*)(\S+)", spec, re.M).group(2)
    if old != new:
        spec = re.sub(r"^(Version:\s*)\S+", rf"\g<1>{new}", spec, flags=re.M)
        spec = re.sub(r"^(Release:\s*)\d+", r"\g<1>1", spec, flags=re.M)
        entry = f"* {now:%a %b %d %Y} {MAINT} - {new}-1\n- {note}\n\n"
        spec = spec.replace("%changelog\n", "%changelog\n" + entry, 1)
        write(spec, "packaging", "rpm", "balun.spec")

    deb = read("debian", "changelog")
    if not deb.startswith(f"balun ({new}-"):
        entry = (f"balun ({new}-1) unstable; urgency=medium\n\n  * {note}.\n\n"
                 f" -- {MAINT}  {now:%a, %d %b %Y %H:%M:%S +0000}\n\n")
        write(entry + deb, "debian", "changelog")

    dsc = read("packaging", "obs", "balun.dsc")
    dsc = re.sub(r"^Version: \S+", f"Version: {new}-1", dsc, flags=re.M)
    dsc = re.sub(r"balun-[0-9.]+\.tar\.gz", f"balun-{new}.tar.gz", dsc)
    write(dsc, "packaging", "obs", "balun.dsc")

    for p in ("balun", "balun-bin"):
        pb = read("packaging", "arch", p, "PKGBUILD")
        old = re.search(r"^pkgver=(\S+)", pb, re.M).group(1)
        if old != new:
            pb = re.sub(r"^pkgver=\S+", f"pkgver={new}", pb, flags=re.M)
            pb = re.sub(r"^pkgrel=\d+", "pkgrel=1", pb, flags=re.M)
            write(pb, "packaging", "arch", p, "PKGBUILD")
            si = read("packaging", "arch", p, ".SRCINFO").replace(old, new)
            si = re.sub(r"(\tpkgrel = )\d+", r"\g<1>1", si)
            write(si, "packaging", "arch", p, ".SRCINFO")

    sc = json.loads(read("packaging", "scoop", "balun.json"))
    sc["version"] = new
    write(json.dumps(sc, indent=4) + "\n", "packaging", "scoop", "balun.json")

    winget(new, None)
    print(f"version {new} set; after the release: tools/packaging.py hashes DIR")


def sha256(f):
    h = hashlib.sha256()
    with open(f, "rb") as fp:
        for b in iter(lambda: fp.read(1 << 16), b""):
            h.update(b)
    return h.hexdigest()


def winget(v, zip_sha):
    """the three winget manifests (ManifestVersion 1.6.0)"""
    head = "# yaml-language-server: $schema=https://aka.ms/winget-manifest.{}.1.6.0.schema.json\n\n"
    common = f"PackageIdentifier: BooleSystems.Balun\nPackageVersion: {v}\n"
    if zip_sha is None:
        old = read("packaging", "winget", "BooleSystems.Balun.installer.yaml")
        m = re.search(r"InstallerSha256: (\S+)", old)
        same = re.search(r"PackageVersion: (\S+)", old).group(1) == v
        zip_sha = m.group(1) if (m and same) else "0" * 64
    write(head.format("version") + common +
          "DefaultLocale: en-US\nManifestType: version\nManifestVersion: 1.6.0\n",
          "packaging", "winget", "BooleSystems.Balun.yaml")
    write(head.format("installer") + common +
          "InstallerType: zip\n"
          "NestedInstallerType: portable\n"
          "NestedInstallerFiles:\n"
          "- RelativeFilePath: balun.exe\n  PortableCommandAlias: balun\n"
          "- RelativeFilePath: balun-gui.exe\n  PortableCommandAlias: balun-gui\n"
          "Installers:\n"
          "- Architecture: x64\n"
          f"  InstallerUrl: {URL}/releases/download/v{v}/balun-{v}-windows.zip\n"
          f"  InstallerSha256: {zip_sha.upper()}\n"
          "ManifestType: installer\nManifestVersion: 1.6.0\n",
          "packaging", "winget", "BooleSystems.Balun.installer.yaml")
    write(head.format("defaultLocale") + common +
          "PackageLocale: en-US\n"
          "Publisher: BooleSystems\n"
          f"PublisherUrl: https://github.com/BooleSystems\n"
          "PackageName: Balun\n"
          f"PackageUrl: {URL}\n"
          "License: GPL-3.0-or-later\n"
          f"LicenseUrl: {URL}/blob/stable/LICENSE\n"
          "ShortDescription: Run BooleOS programs on Windows\n"
          "Description: Balun runs BooleOS i686 programs on Windows. It loads a BooleOS program into an "
          "ordinary process and answers its system calls itself, so a program built for BooleOS runs "
          "in a terminal without a virtual machine. Programs that draw, such as Raster, get a window.\n"
          "Moniker: balun\n"
          "Tags:\n- booleos\n- emulator\n"
          f"ReleaseNotesUrl: {URL}/releases/tag/v{v}\n"
          "ManifestType: defaultLocale\nManifestVersion: 1.6.0\n",
          "packaging", "winget", "BooleSystems.Balun.locale.en-US.yaml")


def set_hashes(d):
    v = balun_version()
    b = booleos_release()
    need = {
        "src": "src.tar.gz",
        "booleos": "booleos.tar.gz",
        "guests": f"balun-guests-{b}.zip",
        "lin": f"balun-{v}-linux-i686",
        "gui": f"balun-gui-{v}-linux-x86_64",
        "exe": "balun.exe",
        "guiexe": "balun-gui.exe",
        "zip": f"balun-{v}-windows.zip",
    }
    missing = [n for n in need.values() if not os.path.isfile(os.path.join(d, n))]
    if missing:
        sys.exit("missing in " + d + ": " + ", ".join(missing))
    s = {k: sha256(os.path.join(d, n)) for k, n in need.items()}

    def sums(p, values):
        pb = read("packaging", "arch", p, "PKGBUILD")
        body = ("\n" + " " * len("sha256sums=(")).join(f"'{x}'" for x in values)
        pb = re.sub(r"^sha256sums=\([^)]*\)", f"sha256sums=({body})", pb, flags=re.M)
        write(pb, "packaging", "arch", p, "PKGBUILD")
        si = read("packaging", "arch", p, ".SRCINFO")
        si = re.sub(r"(\tsha256sums = \S+\n)+", "".join(f"\tsha256sums = {x}\n" for x in values), si)
        write(si, "packaging", "arch", p, ".SRCINFO")

    sums("balun", [s["src"], s["booleos"]])
    sums("balun-bin", [s["lin"], s["gui"], s["src"], s["guests"]])
    # Scoop: the manifest of this release, from packaging/scoop/
    sc = json.loads(read("packaging", "scoop", "balun.json"))
    sc["version"] = v
    arch = sc["architecture"]["64bit"]
    arch["url"] = f"{URL}/releases/download/v{v}/balun-{v}-windows.zip"
    arch["hash"] = s["zip"]
    write(json.dumps(sc, indent=4) + "\n", "bucket", "balun.json")
    winget(v, s["zip"])
    print(f"hashes of the {v} release written")


def main(argv):
    if len(argv) == 2 and argv[1] == "check":
        return check()
    if len(argv) == 3 and argv[1] == "version":
        set_version(argv[2])
        return 0
    if len(argv) == 2 and argv[1] == "booleos":
        set_booleos()
        return 0
    if len(argv) == 3 and argv[1] == "hashes":
        set_hashes(argv[2])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
