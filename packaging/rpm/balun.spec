# SPDX-License-Identifier: GPL-3.0-or-later
# Balun for Fedora (COPR) and openSUSE (OBS). The version follows
# BALUN_VERSION in src/core/balun.h (tools/packaging-version.sh checks it).

Name:           balun
Version:        0.4.0
Release:        1%{?dist}
Summary:        Run BooleOS programs on Linux
License:        GPL-3.0-or-later
URL:            https://github.com/BooleSystems/balun
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

# balun is a static 32-bit x86 program (it has to sit above the BooleOS
# user address range); balun-gui is a normal 64-bit SDL2 program
ExclusiveArch:  x86_64

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig(sdl2)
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

%prep
%autosetup -n %{name}-%{version}

%build
%make_build
%make_build gui

%install
install -Dm755 build/balun %{buildroot}%{_bindir}/balun
install -Dm755 build/balun-gui %{buildroot}%{_bindir}/balun-gui

%check
./build/balun --version

%files
%license LICENSE
%doc README.md CHANGELOG.md
%{_bindir}/balun
%{_bindir}/balun-gui

%changelog
* Sat Dec 12 2026 BooleSystems <theshannondev@gmail.com> - 0.4.0-1
- Balun 0.4.0, see CHANGELOG.md

* Sat Dec 12 2026 BooleSystems <theshannondev@gmail.com> - 0.3.0-1
- Balun 0.3.0: Windows host, a window for programs that draw, BooleOS 0.31
