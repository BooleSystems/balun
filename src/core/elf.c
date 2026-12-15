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

/* What the BooleOS notes of a program say, gathered across every note. */
typedef struct {
    int      have_abi;
    uint32_t maj, min, requires;
    uint32_t seen;      /* bit k: key k already given (duplicates are damage) */
} note_state_t;

/* The entries of one NT_BOOLEOS_APP note: 0, or -1 when damaged. */
static int read_entries(const uint8_t *d, uint32_t len, note_state_t *st) {
    uint32_t off = 0;
    while (len - off >= 4) {
        uint32_t key = rd16(d + off), vlen = rd16(d + off + 2);
        uint64_t end = (uint64_t)off + 4 + ((vlen + 3u) & ~3u);
        if ((uint64_t)off + 4 + vlen > len || end > len) return -1;
        const uint8_t *v = d + off + 4;
        if (key < 32) {
            if (st->seen & (1u << key)) return -1;
            st->seen |= 1u << key;
        }
        switch (key) {
        case NOS_NOTE_ABI:
            if (vlen != 4) return -1;
            st->have_abi = 1;
            st->maj = rd16(v);
            st->min = rd16(v + 2);
            break;
        case NOS_NOTE_REQUIRES:
            if (vlen != 4) return -1;
            st->requires = rd32(v);
            break;
        case NOS_NOTE_NAME:
            if (vlen > 64) return -1;
            break;
        case NOS_NOTE_VERSION:
            if (vlen > 32) return -1;
            break;
        default:
            break;   /* a key from a later ABI: skipped */
        }
        off = (uint32_t)end;
    }
    return off == len ? 0 : -1;
}

/* The BooleOS notes of one PT_NOTE segment: 1 if there was at least one,
   0 if none, -1 malformed (kernel/elf.c find_note). */
static int find_note(const uint8_t *seg, uint32_t len, note_state_t *st) {
    uint32_t off = 0;
    int any = 0;
    while (len - off >= 12) {
        uint32_t namesz = rd32(seg + off), descsz = rd32(seg + off + 4), type = rd32(seg + off + 8);
        uint64_t name_end = (uint64_t)off + 12 + ((namesz + 3u) & ~3u);
        uint64_t desc_end = name_end + ((descsz + 3u) & ~3u);
        if (namesz > len || descsz > len || desc_end > len) return -1;
        int ours = namesz == sizeof(BOOLEOS_NOTE_NAME) &&
                   memcmp(seg + off + 12, BOOLEOS_NOTE_NAME, namesz) == 0;
        if (ours && type == NT_BOOLEOS_ABI) {
            if (descsz < 8 || (st->seen & (1u << NOS_NOTE_ABI))) return -1;
            st->seen |= 1u << NOS_NOTE_ABI;
            st->have_abi = 1;
            st->maj = rd32(seg + name_end);
            st->min = rd32(seg + name_end + 4);
            any = 1;
        } else if (ours && type == NT_BOOLEOS_APP) {
            if (read_entries(seg + name_end, descsz, st) < 0) return -1;
            any = 1;
        }
        off = (uint32_t)desc_end;
    }
    return any;
}

static int abi_less(uint32_t amaj, uint32_t amin, uint32_t bmaj, uint32_t bmin) {
    return amaj < bmaj || (amaj == bmaj && amin < bmin);
}

int elf_abi_req(const uint8_t *d, uint32_t size, uint32_t *maj, uint32_t *min,
                uint32_t *requires) {
    uint32_t phoff; uint16_t phnum, phentsize;
    note_state_t st = { 0, 0, 0, 0, 0 };
    int found = 0;
    *maj = *min = 0;
    if (requires) *requires = 0;
    if (!header_ok(d, size, &phoff, &phnum, &phentsize)) return ABI_BAD;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = d + phoff + (uint32_t)i * phentsize;
        if (rd32(ph) != PT_NOTE) continue;
        uint32_t off = rd32(ph + 4), filesz = rd32(ph + 16);
        if ((uint64_t)off + filesz > size) return ABI_BAD;
        int r = find_note(d + off, filesz, &st);
        if (r < 0) return ABI_BAD;
        if (r) found = 1;
    }
    /* a BooleOS note that says nothing about the ABI is damaged */
    if (found && !st.have_abi) return ABI_BAD;
    *maj = st.maj;
    *min = st.min;
    if (requires) *requires = st.requires;
    if (!found) return ABI_MISSING;
    if (abi_less(BALUN_ABI_MAJOR, BALUN_ABI_MINOR, st.maj, st.min)) return ABI_TOO_NEW;
    if (abi_less(st.maj, st.min, BALUN_ABI_OLDEST_MAJOR, BALUN_ABI_OLDEST_MINOR)) return ABI_TOO_OLD;
    if (abi_less(st.maj, st.min, BALUN_ABI_MAJOR, BALUN_ABI_MINOR)) return ABI_OK_OLDER;
    return ABI_OK;
}

int elf_abi(const uint8_t *d, uint32_t size, uint32_t *maj, uint32_t *min) {
    return elf_abi_req(d, size, maj, min, NULL);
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
