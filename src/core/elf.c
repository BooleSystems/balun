// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/elf.c - checks a BooleOS program the way the kernel does
 * (kernel/elf.c: elf_load() and elf_abi_check()), without mapping anything.
 */
#include <string.h>
#include "balun.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

#define PT_LOAD 1
#define PT_NOTE 4

static int header_ok(const uint8_t *d, uint32_t size, uint32_t *phoff, uint16_t *phnum, uint16_t *phentsize) {
    if (!d || size < 52) return 0;
    if (d[0] != 0x7F || d[1] != 'E' || d[2] != 'L' || d[3] != 'F') return 0;
    *phoff = rd32(d + 28);
    *phentsize = rd16(d + 42);
    *phnum = rd16(d + 44);
    if (*phnum > ELF_MAX_PHNUM) return 0;
    if (*phnum != 0) {
        if (*phentsize < 32) return 0;
        if ((uint64_t)*phoff + (uint64_t)*phnum * *phentsize > size) return 0;
    }
    return 1;
}

/* 1 found, 0 not there, -1 malformed (kernel/elf.c find_note). */
static int find_note(const uint8_t *seg, uint32_t len, uint32_t *maj, uint32_t *min) {
    uint32_t off = 0;
    while (len - off >= 12) {
        uint32_t namesz = rd32(seg + off), descsz = rd32(seg + off + 4), type = rd32(seg + off + 8);
        uint64_t name_end = (uint64_t)off + 12 + ((namesz + 3u) & ~3u);
        uint64_t desc_end = name_end + ((descsz + 3u) & ~3u);
        if (namesz > len || descsz > len || desc_end > len) return -1;
        if (type == NT_BOOLEOS_ABI && namesz == sizeof(BOOLEOS_NOTE_NAME) &&
            memcmp(seg + off + 12, BOOLEOS_NOTE_NAME, namesz) == 0) {
            if (descsz < 8) return -1;
            *maj = rd32(seg + name_end);
            *min = rd32(seg + name_end + 4);
            return 1;
        }
        off = (uint32_t)desc_end;
    }
    return 0;
}

static int abi_less(uint32_t amaj, uint32_t amin, uint32_t bmaj, uint32_t bmin) {
    return amaj < bmaj || (amaj == bmaj && amin < bmin);
}

int elf_abi(const uint8_t *d, uint32_t size, uint32_t *maj, uint32_t *min) {
    uint32_t phoff; uint16_t phnum, phentsize;
    *maj = *min = 0;
    if (!header_ok(d, size, &phoff, &phnum, &phentsize)) return ABI_BAD;
    int found = 0;
    for (uint16_t i = 0; i < phnum && !found; i++) {
        const uint8_t *ph = d + phoff + (uint32_t)i * phentsize;
        if (rd32(ph) != PT_NOTE) continue;
        uint32_t off = rd32(ph + 4), filesz = rd32(ph + 16);
        if ((uint64_t)off + filesz > size) return ABI_BAD;
        int r = find_note(d + off, filesz, maj, min);
        if (r < 0) return ABI_BAD;
        found = r;
    }
    if (!found) return ABI_NO_NOTE;   /* before 1.0 a program without a note loads */
    if (abi_less(BALUN_ABI_MAJOR, BALUN_ABI_MINOR, *maj, *min)) return ABI_TOO_NEW;
    if (abi_less(*maj, *min, BALUN_ABI_MAJOR, BALUN_ABI_MINOR)) return ABI_OK_OLDER;
    return ABI_OK;
}

int elf_parse(const uint8_t *d, uint32_t size, elf_info_t *info) {
    uint32_t phoff; uint16_t phnum, phentsize;
    memset(info, 0, sizeof(*info));
    if (!header_ok(d, size, &phoff, &phnum, &phentsize)) return -1;
    if (d[4] != 1 /* ELFCLASS32 */ || d[5] != 1 /* little-endian */) return -1;
    if (rd16(d + 16) != 2 /* ET_EXEC */ || rd16(d + 18) != 3 /* EM_386 */) return -1;

    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = d + phoff + (uint32_t)i * phentsize;
        if (rd32(ph) != PT_LOAD) continue;
        seg_t s = { rd32(ph + 8), rd32(ph + 20), rd32(ph + 16), rd32(ph + 4) };
        if (s.memsz == 0) continue;
        if (s.filesz > s.memsz) return -1;
        if (s.filesz != 0 && (uint64_t)s.offset + s.filesz > size) return -1;
        if (s.vaddr < ELF_USER_MIN) return -1;
        if ((uint64_t)s.vaddr + s.memsz > ELF_USER_LIMIT) return -1;
        info->seg[info->nseg++] = s;
    }
    info->entry = rd32(d + 24);
    info->abi = elf_abi(d, size, &info->abi_major, &info->abi_minor);
    return 0;
}
