// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/guest.c - a BooleOS program's memory, start and end.
 *
 * The program's segments and its 8 KB stack are mapped at the addresses the
 * BooleOS loader uses (kernel/exec.c), so the binary runs unchanged. The
 * host maps them (host_map_fixed) and runs the code (host_guest_enter);
 * this file decides what goes where and checks the guest's pointers the
 * way the kernel's user_ptr_valid() does.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "balun.h"

gproc_t g_self;

/* ── guest memory map ─────────────────────────────────────────── */
#define MAX_REGIONS (ELF_MAX_PHNUM + 3)   /* + the stack and the mem_reserve() block */
typedef struct { uint32_t start, end; } region_t;   /* page aligned, end exclusive */
static region_t g_reg[MAX_REGIONS];
static int g_nreg;

static int page_mapped(uint32_t page) {
    for (int i = 0; i < g_nreg; i++)
        if (page >= g_reg[i].start && page < g_reg[i].end) return 1;
    return 0;
}

int guest_ptr_valid(uint32_t addr, uint32_t len) {
    if (len == 0) return 0;
    if (addr + len < addr) return 0;
    uint32_t page = addr & ~0xFFFu, last = (addr + len - 1) & ~0xFFFu;
    for (;;) {
        if (!page_mapped(page)) return 0;
        if (page == last) break;
        page += 0x1000u;
    }
    return 1;
}

int guest_str(uint32_t addr, char *buf, uint32_t max) {
    uint32_t i;
    for (i = 0; i < max - 1; i++) {
        if (!page_mapped((addr + i) & ~0xFFFu)) return -1;
        char c = *(const char *)(uintptr_t)(addr + i);
        buf[i] = c;
        if (c == '\0') break;
    }
    if (i == max - 1) { buf[0] = '\0'; return -2; }
    return 0;
}

static int map_range(uint32_t start, uint32_t end) {
    if (start >= end) return 0;
    if (g_nreg >= MAX_REGIONS) return -1;
    if (host_map_fixed(start, end - start) < 0) return -1;
    g_reg[g_nreg].start = start;
    g_reg[g_nreg].end = end;
    g_nreg++;
    pages_loaded(start, end);
    return 0;
}

void guest_unmap_all(void) {
    pages_unloaded();
    for (int i = 0; i < g_nreg; i++)
        host_unmap(g_reg[i].start, g_reg[i].end - g_reg[i].start);
    g_nreg = 0;
}

/* mem_reserve(bytes) (BooleOS 0.34, kernel/syscall.c): one block of zeroed
   memory per program at MEM_RESERVE_BASE. The kernel keeps 4 MB of its
   page allocator free; the host has no such limit to mirror, so a block
   the host cannot map is -ENOMEM. A fork() child has its parent's block
   (the host copies it with the rest), and a new program starts without
   one, as on BooleOS. */
uint32_t guest_mem_reserve(uint32_t bytes) {
    if (bytes == 0 || bytes > MEM_RESERVE_MAX) return NOS_ERR(NOS_EINVAL);
    if (page_mapped(MEM_RESERVE_BASE)) return NOS_ERR(NOS_EEXIST);
    uint32_t len = (bytes + 0xFFFu) & ~0xFFFu;
    if (map_range(MEM_RESERVE_BASE, MEM_RESERVE_BASE + len) < 0) return NOS_ERR(NOS_ENOMEM);
    proc_ent_t *me = ptab_self();
    if (me) me->pages += len >> 12;
    return MEM_RESERVE_BASE;
}

int guest_load(const uint8_t *data, uint32_t size, const elf_info_t *info, uint32_t *entry) {
    (void)size;
    guest_unmap_all();
    for (int s = 0; s < info->nseg; s++) {
        const seg_t *sg = &info->seg[s];
        uint32_t ps = sg->vaddr & ~0xFFFu;
        uint32_t pe = (sg->vaddr + sg->memsz + 0xFFFu) & ~0xFFFu;
        /* map the pages no earlier segment has mapped, in runs (two
           segments may share a page, like in the kernel's loader) */
        uint32_t run = 0;
        int in_run = 0;
        for (uint32_t pg = ps; pg <= pe; pg += 0x1000u) {
            int need = (pg < pe) && !page_mapped(pg);
            if (need && !in_run) { run = pg; in_run = 1; }
            if (!need && in_run) {
                if (map_range(run, pg) < 0) return -1;
                in_run = 0;
            }
            if (pg == pe) break;
        }
        memcpy((void *)(uintptr_t)sg->vaddr, data + sg->offset, sg->filesz);
    }
    if (map_range(USER_STACK_VIRT, USER_STACK_VIRT + USER_STACK_SIZE) < 0) return -1;
    /* what this program costs the BooleOS page allocator, for meminfo */
    uint32_t pages = 0;
    for (int i = 0; i < g_nreg; i++) pages += (g_reg[i].end - g_reg[i].start) >> 12;
    proc_ent_t *me = ptab_self();
    if (me) me->pages = pages;
    *entry = info->entry;
    return 0;
}

/* ── the start stack (BooleOS 0.31) ───────────────────────────── */
#define START_ARGV_MAX 129
#define START_TOP      (USER_STACK_VIRT + USER_STACK_SIZE)

/* kernel/exec.c, exec_build_start_stack(): argc, argv and an empty envp at
   the top of the stack, as if _start(argc, argv, envp) had been called.
   argv[0] is the name the program was started by, the argument is split at
   spaces and tabs. Built in page, the stack's top page as it will be; the
   result is the new esp. */
uint32_t start_stack_build(uint8_t page[4096], const char *name, const char *arg) {
    uint32_t va_top = START_TOP, va_page = va_top - 4096;
    uint32_t nlen = 0, alen = 0;
    memset(page, 0, 4096);
    while (name[nlen] && nlen < FAT_PATH_MAX) nlen++;
    while (arg && arg[alen] && alen < EXEC_ARG_MAX - 1) alen++;

    uint32_t str_va = (va_top - (nlen + 1) - (alen + 1)) & ~3u;
    uint8_t *str = page + (str_va - va_page);
    uint32_t argv_va[START_ARGV_MAX];
    uint32_t argc = 0;

    memcpy(str, name, nlen);
    str[nlen] = 0;
    argv_va[argc++] = str_va;
    uint8_t *a = str + nlen + 1;
    uint32_t a_va = str_va + nlen + 1;
    if (alen) memcpy(a, arg, alen);
    a[alen] = 0;
    for (uint32_t i = 0; i < alen; i++) {
        if (a[i] == ' ' || a[i] == '\t') { a[i] = 0; continue; }
        if ((i == 0 || a[i - 1] == 0) && argc < START_ARGV_MAX)
            argv_va[argc++] = a_va + i;
    }

    uint32_t words = 3 + argc + 1 + 1;
    uint32_t argc_va = (str_va - words * 4) & ~15u;
    uint32_t w[3 + START_ARGV_MAX + 2];
    w[0] = argc;
    w[1] = argc_va + 12;
    w[2] = argc_va + 12 + (argc + 1) * 4;
    for (uint32_t i = 0; i < argc; i++) w[3 + i] = argv_va[i];
    w[3 + argc] = 0;
    w[4 + argc] = 0;
    memcpy(page + (argc_va - va_page), w, words * 4);
    memset(page + (argc_va - va_page) - 4, 0, 4);   /* the return address */
    return argc_va - 4;
}

/* Copies a built top page onto the mapped stack. */
void start_stack_place(const uint8_t page[4096]) {
    memcpy((void *)(uintptr_t)(START_TOP - 4096), page, 4096);
}

/* ── start, fault, exit ───────────────────────────────────────── */
void guest_start(const uint8_t *data, uint32_t size, const elf_info_t *info) {
    uint32_t entry;
    if (guest_load(data, size, info, &entry) < 0) {
        balun_err("could not map %s at its addresses\n", g_self.name);
        host_exit(BALUN_EXIT_LOAD);
    }
    static uint8_t page[4096];
    uint32_t esp = start_stack_build(page, g_self.name, g_self.arg);
    start_stack_place(page);
    host_guest_enter(entry, esp);
}

/* A CPU exception in user code halts BooleOS (the crash screen): the
   session ends. */
/* A CPU fault in a program ends only that program, as on BooleOS since
   0.30 (kernel/syscall.c, syscall_fault_exit). The first program is the
   exception, like BooleOS's boot shell: nothing would start it again, so a
   fault there ends the session with the fault's exit code. */
void core_guest_fault(const char *what, uint32_t eip, uint32_t addr, int code) {
    proc_ent_t *me = ptab_self();
    if (me) me->end_how = NOS_END_FAULT;
    gui_release_mine();                    /* the kernel takes the screen back before it prints */
    if (!me || me->pid == 1) {
        balun_err("%s (pid %u) crashed: %s, eip=0x%08x, address=0x%08x\n",
                  g_self.name, me ? me->pid : 0, what, eip, addr);
        session_end(code);
    }
    con_color(12, 0);                      /* light red, as the kernel prints it */
    con_puts("[FAULT] stopped ");
    con_puts(g_self.name);
    con_puts(" (pid ");
    con_put_dec(me->pid);
    con_puts("): ");
    con_puts(what);
    con_puts(" at ");
    con_put_hex(eip);
    if (strncmp(what, "#PF", 3) == 0) {    /* only a page fault has an address */
        con_puts(", address ");
        con_put_hex(addr);
    }
    con_puts("\n");
    con_color(7, 0);
    guest_exit(code);
}

void guest_exit(int code) {
    gui_release_mine();                    /* process_exit() gives the screen back */
    fs_close_all();
    proc_ent_t *me = ptab_self();
    if (me) {
        if (!me->end_how) { me->end_how = NOS_END_EXIT; me->end_code = code; }
        ptab_release(me);
    }
    host_exit(code);
}
