# SPDX-License-Identifier: GPL-3.0-or-later
# Balun: run BooleOS programs on another operating system (Linux today).
#
#   make            build/balun
#   make guests     the BooleOS user programs, from a BooleOS checkout
#                   (BOOLEOS=../BooleOS), into build/guests
#   make test       build, then run the tests in tests/
#   make clean
#
# The code is in two parts (see README.md, "How Balun is built"):
#   src/core/         BooleOS itself: ELF loading, the ABI note, the system
#                     calls, the ramfs and FAT16 rules. Plain ISO C, no OS
#                     headers, so it builds the same for any host.
#   src/host/$(HOST)/ the host: memory at fixed addresses, catching int 0x80,
#                     processes, files, the terminal. src/host.h is the line
#                     between the two. Only HOST=linux exists today.
#
# On Linux, balun is a static, non-PIE 32-bit x86 program: it has to sit
# above the BooleOS user address range (src/host/linux/cpu.c). On a 64-bit
# Debian or Ubuntu host that needs gcc-multilib.

CC      ?= gcc
BUILD   ?= build
HOST    ?= linux
BOOLEOS ?= ../BooleOS
WARN    := -Wall -Wextra -Wno-format-truncation
CFLAGS_CORE := -m32 -std=c11 -O2 -g $(WARN) -fno-pie -fno-stack-protector $(EXTRA_CFLAGS)
CFLAGS_HOST := -m32 -std=gnu11 -O2 -g $(WARN) -fno-pie -fno-stack-protector -D_GNU_SOURCE $(EXTRA_CFLAGS)
LDFLAGS := -m32 -static -no-pie

CORE_SRCS := $(wildcard src/core/*.c)
HOST_SRCS := $(wildcard src/host/$(HOST)/*.c)
OBJS := $(CORE_SRCS:src/%.c=$(BUILD)/obj/%.o) $(HOST_SRCS:src/%.c=$(BUILD)/obj/%.o)
HDRS := src/host.h src/core/balun.h src/core/abi.h

all: $(BUILD)/balun

$(BUILD)/balun: $(OBJS)
	@echo "LD $@"
	@$(CC) $(LDFLAGS) -o $@ $(OBJS)

$(BUILD)/obj/core/%.o: src/core/%.c $(HDRS)
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS_CORE) -c -o $@ $<

$(BUILD)/obj/host/%.o: src/host/%.c $(HDRS)
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS_HOST) -c -o $@ $<

guests:
	tools/build-guests.sh "$(BOOLEOS)" "$(BUILD)/guests"

test: $(BUILD)/balun
	tests/run.sh "$(BUILD)/balun" "$(BUILD)/guests"

check-abi:
	tools/check-abi.sh "$(BOOLEOS)"

clean:
	rm -rf $(BUILD)

.PHONY: all guests test check-abi clean
