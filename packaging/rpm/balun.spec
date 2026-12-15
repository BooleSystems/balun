# SPDX-License-Identifier: GPL-3.0-or-later
# Balun for Fedora (COPR) and openSUSE (OBS). The version follows
# BALUN_VERSION in src/core/balun.h (tools/packaging-version.sh checks it).

# The BooleOS release whose programs (Raster, the shell, edit) the package
# installs for the app menu: tools/booleos-release.sh, checked by
# tools/packaging.py
%global booleos_version 1.0.0-rc.1

Name:           balun
Version:        0.7.0
Release:        1%{?dist}
Summary:        Run BooleOS programs on Linux
# Balun; the BooleOS programs are GPL-3.0-or-later with a system call
# exception, and MIT for their library
License:        GPL-3.0-or-later AND MIT
URL:            https://github.com/BooleSystems/balun
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz
Source1:        https://github.com/BooleSystems/BooleOS/archive/v%{booleos_version}/BooleOS-%{booleos_version}.tar.gz

# balun is a static 32-bit x86 program (it has to sit above the BooleOS
# user address range); balun-gui is a normal 64-bit SDL2 program
ExclusiveArch:  x86_64

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig(sdl2)
BuildRequires:  python3
BuildRequires:  desktop-file-utils
Requires:       hicolor-icon-theme
%if 0%{?suse_version}
BuildRequires:  glibc-devel-static-32bit
BuildRequires:  gcc-32bit
%else
BuildRequires:  glibc-static(x86-32)
BuildRequires:  libgcc(x86-32)
%endif

# balun is linked statically on purpose, with its own flags
%global debug_package %{nil}
%global _hardened_build 0

%description
Balun runs BooleOS i686 programs on Linux. It loads a BooleOS program into
an ordinary process and answers its system calls itself, so a program built
for BooleOS runs in a terminal without a virtual machine. Programs that
draw, such as Raster, get a window (balun-gui, SDL2).

The package also installs the programs of BooleOS %{booleos_version} (Raster,
the shell, edit), with entries in the app menu that open them in Balun.

%prep
%autosetup -n %{name}-%{version}
mkdir booleos
tar -xzf %{SOURCE1} --strip-components=1 -C booleos

%build
%make_build
%make_build gui
make apps BOOLEOS=booleos

%install
make install DESTDIR=%{buildroot} PREFIX=%{_prefix} BINDIR=%{_bindir} DATADIR=%{_datadir}

%check
./build/balun --version
desktop-file-validate %{buildroot}%{_datadir}/applications/balun-*.desktop

%files
%license LICENSE
%doc README.md CHANGELOG.md
%{_bindir}/balun
%{_bindir}/balun-gui
%{_bindir}/balun-app
%{_datadir}/balun/
%{_datadir}/applications/balun-*.desktop
%{_datadir}/icons/hicolor/scalable/apps/balun-*.svg

%changelog
* Tue Dec 15 2026 BooleSystems <theshannondev@gmail.com> - 0.7.0-1
- Balun 0.7.0, see CHANGELOG.md

* Mon Dec 14 2026 BooleSystems <theshannondev@gmail.com> - 0.6.0-1
- Balun 0.6.0, see CHANGELOG.md

* Sun Dec 13 2026 BooleSystems <theshannondev@gmail.com> - 0.5.2-1
- Balun 0.5.2, see CHANGELOG.md

* Sun Dec 13 2026 BooleSystems <theshannondev@gmail.com> - 0.5.1-1
- Balun 0.5.1, see CHANGELOG.md

* Sun Dec 13 2026 BooleSystems <theshannondev@gmail.com> - 0.5.0-1
- Balun 0.5.0, see CHANGELOG.md

* Sat Dec 12 2026 BooleSystems <theshannondev@gmail.com> - 0.4.0-1
- Balun 0.4.0, see CHANGELOG.md

* Sat Dec 12 2026 BooleSystems <theshannondev@gmail.com> - 0.3.0-1
- Balun 0.3.0: Windows host, a window for programs that draw, BooleOS 0.31
