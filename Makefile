# SPDX-License-Identifier: GPL-3.0-or-later
# Balun: run BooleOS programs on another operating system (Linux or Windows).
#
#   make            build/balun (build/balun.exe with HOST=windows)
#   make gui        build/balun-gui, the window for programs that draw
#                   (needs SDL2: libsdl2-dev; on Windows a 64-bit MinGW
#                   gcc and SDL2, see README.md)
#   make guests     the BooleOS user programs, from a BooleOS checkout
#                   (BOOLEOS=../BooleOS), into build/guests
#   make apps       the programs behind the desktop entries: the ramfs image
#                   of a BooleOS release (BOOLEOS=../BooleOS, see
#                   tools/fetch-booleos.sh), into build/apps
#   make test       build, then run the tests in tests/
#   make install    copy balun (and balun-gui, if built) to $(DESTDIR)$(PREFIX)/bin;
#                   with build/apps, also the BooleOS programs, balun-app
#                   and the desktop entries and icons (desktop/), so Raster
#                   and the others show in the app menu
#                   (Linux; PREFIX defaults to /usr/local)
#   make clean
#
# The code is in two parts (see README.md, "How Balun is built"):
#   src/core/         BooleOS itself: ELF loading, the ABI note, the system
#                     calls, the ramfs and FAT16 rules. Plain ISO C, no OS
#                     headers, so it builds the same for any host.
#   src/host/$(HOST)/ the host: memory at fixed addresses, catching int 0x80,
#                     processes, files, the terminal. src/host.h is the line
#                     between the two. HOST=linux (the default) or windows.
#
# On Linux, balun is a static, non-PIE 32-bit x86 program: it has to sit
# above the BooleOS user address range (src/host/linux/cpu.c). On a 64-bit
# Debian or Ubuntu host that needs gcc-multilib.
#
# On Windows, balun.exe is a 32-bit MinGW-w64 program at a fixed image base,
# without ASLR, and Balun's own .data and .bss are renamed .bndata and
# .bnbss so a new process can get a copy of them (src/host/windows/win.h).
# Build it in an MSYS2 MINGW32 shell (make HOST=windows), or cross-compile
# from Linux with make HOST=windows CC=i686-w64-mingw32-gcc.

CC      ?= gcc
BUILD   ?= build
HOST    ?= linux
BOOLEOS ?= ../BooleOS
WARN    := -Wall -Wextra -Wno-format-truncation
PKG_CONFIG ?= pkg-config
PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share
APPS    := $(BUILD)/apps

ifeq ($(HOST),windows)
ifeq ($(origin CC),default)
CC      := gcc
endif
OBJCOPY ?= $(patsubst %gcc,%objcopy,$(CC))
OBJDIR  := $(BUILD)/obj-windows
BALUN   := $(BUILD)/balun.exe
WINFLAGS := -fno-common -fno-stack-protector -D__USE_MINGW_ANSI_STDIO=1
CFLAGS_CORE := -std=c11 -O2 -g $(WARN) $(WINFLAGS) -Dmain=balun_main $(EXTRA_CFLAGS)
CFLAGS_HOST := -std=gnu11 -O2 -g $(WARN) $(WINFLAGS) $(EXTRA_CFLAGS)
LDFLAGS := -static -Wl,--image-base,0x10000000 -Wl,--disable-dynamicbase \
           -Wl,--large-address-aware \
           -Wl,--wrap=malloc,--wrap=free,--wrap=calloc,--wrap=realloc
LDLIBS  := -lwinmm
GUI     := $(BUILD)/balun-gui.exe
GUI_CC  ?= $(CC)
GUI_FLAGS = -std=gnu11 -O2 $(WARN) -static $(shell $(PKG_CONFIG) --cflags sdl2) \
             $(EXTRA_CFLAGS)
# a console program (SDL's pkg-config asks for a GUI one with a WinMain)
GUI_LIBS  = $(shell $(PKG_CONFIG) --static --libs sdl2 | sed 's/-lSDL2main//g; s/-mwindows//g') -mconsole
# Balun's globals in sections of their own (src/host/windows/win.h)
POSTCC   = $(OBJCOPY) --rename-section .data=.bndata --rename-section .bss=.bnbss $@
else
OBJDIR  := $(BUILD)/obj
BALUN   := $(BUILD)/balun
CFLAGS_CORE := -m32 -std=c11 -O2 -g $(WARN) -fno-pie -fno-stack-protector $(EXTRA_CFLAGS)
CFLAGS_HOST := -m32 -std=gnu11 -O2 -g $(WARN) -fno-pie -fno-stack-protector -D_GNU_SOURCE $(EXTRA_CFLAGS)
LDFLAGS := -m32 -static -no-pie
LDLIBS  :=
POSTCC   = true
# the window helper is an ordinary program of the host's kind: not -m32
GUI     := $(BUILD)/balun-gui
GUI_CC  ?= cc
GUI_FLAGS = -std=gnu11 -O2 $(WARN) $(shell $(PKG_CONFIG) --cflags sdl2) $(EXTRA_CFLAGS)
GUI_LIBS  = $(shell $(PKG_CONFIG) --libs sdl2)
endif

CORE_SRCS := $(wildcard src/core/*.c)
HOST_SRCS := $(wildcard src/host/$(HOST)/*.c)
OBJS := $(CORE_SRCS:src/%.c=$(OBJDIR)/%.o) $(HOST_SRCS:src/%.c=$(OBJDIR)/%.o)
HDRS := src/host.h src/core/balun.h src/core/abi.h src/core/gui.h $(wildcard src/host/$(HOST)/*.h)

all: $(BALUN)

$(BALUN): $(OBJS)
	@echo "LD $@"
	@$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(OBJDIR)/core/%.o: src/core/%.c $(HDRS)
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS_CORE) -c -o $@ $<
	@$(POSTCC)

$(OBJDIR)/host/%.o: src/host/%.c $(HDRS)
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS_HOST) -c -o $@ $<
	@$(POSTCC)

gui: $(GUI)

$(GUI): src/gui/balun-gui.c src/core/gui.h
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(GUI_CC) $(GUI_FLAGS) -o $@ $< $(GUI_LIBS)

guests:
	tools/build-guests.sh "$(BOOLEOS)" "$(BUILD)/guests"

apps:
	tools/build-apps.sh "$(BOOLEOS)" "$(APPS)"

test: $(BALUN)
	tests/run.sh "$(BALUN)" "$(BUILD)/guests"

check-abi:
	tools/check-abi.sh "$(BOOLEOS)"

# balun looks for balun-gui next to itself, so both go to the same directory
install: $(BALUN)
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 $(BALUN) "$(DESTDIR)$(BINDIR)/"
	if [ -f $(GUI) ]; then install -m 755 $(GUI) "$(DESTDIR)$(BINDIR)/"; fi
	if [ -f $(APPS)/ramfs.img ]; then \
	    install -m 755 desktop/balun-app "$(DESTDIR)$(BINDIR)/" && \
	    install -d "$(DESTDIR)$(DATADIR)/balun/booleos/LICENSES" \
	        "$(DESTDIR)$(DATADIR)/applications" \
	        "$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps" && \
	    install -m 644 $(APPS)/ramfs.img $(APPS)/README.txt $(APPS)/LICENSE \
	        $(APPS)/COPYING "$(DESTDIR)$(DATADIR)/balun/booleos/" && \
	    install -m 644 $(APPS)/LICENSES/* "$(DESTDIR)$(DATADIR)/balun/booleos/LICENSES/" && \
	    install -m 644 desktop/*.desktop "$(DESTDIR)$(DATADIR)/applications/" && \
	    install -m 644 desktop/icons/*.svg "$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/"; \
	else \
	    echo "install: no $(APPS)/ramfs.img (make apps), so no desktop entries"; \
	fi

clean:
	rm -rf $(BUILD)

.PHONY: all gui guests apps test check-abi install clean
