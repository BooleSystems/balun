// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/pages.c - BooleOS copy-on-write bookkeeping, for pageref().
 *
 * BooleOS fork() shares every user page between parent and child and
 * copies a page on the first write to it (Phase 21); pageref(addr) tells a
 * program how many processes share the page behind addr. The host already
 * copies on write too, but it does not say who shares what, so Balun keeps
 * the same accounting the kernel's page allocator keeps:
 *
 *   - every guest page belongs to a "frame" with a reference count, in
 *     memory all guest processes share;
 *   - fork() adds the child as a holder of each of the parent's frames and
 *     makes the parent's guest pages read-only (the child inherits that);
 *   - the first write to such a page traps (core_guest_write_fault): if the
 *     frame still has other holders, this process takes a frame of its own
 *     and the old one loses a holder; either way the page is writable again;
 *   - a process that exits, is killed or loads a new program drops its
 *     frames.
 *
 * The host does the real copying; this file only counts, so pageref()
 * answers exactly what the kernel's pmm_page_refcount() would.
 */
#include <string.h>
#include "balun.h"

#define GUEST_LO     ELF_USER_MIN
#define GUEST_HI     (USER_STACK_VIRT + USER_STACK_SIZE)
#define GUEST_PAGES  ((GUEST_HI - GUEST_LO) >> 12)
/* Every live process holds at most GUEST_PAGES frames, so this many ids
   never run out (0 means "no frame"). */
#define MAX_FRAMES   (PROCESS_MAX * GUEST_PAGES + 1)

typedef struct {
    volatile int lock;
    volatile host_pid_t owner;          /* who holds the lock, so a killed holder can be detected */
    uint32_t next;                      /* next never-used frame id */
    uint32_t nfree;
    uint32_t free_ids[MAX_FRAMES];
    uint8_t  ref[MAX_FRAMES];           /* holders; PROCESS_MAX fits in a byte */
    uint32_t map[PROCESS_MAX][GUEST_PAGES];   /* frame of each guest page, per process slot */
} frame_table_t;

static frame_table_t *g_ft;
static int g_slot = -1;                 /* this process's slot in the process table */
static uint8_t g_ro[GUEST_PAGES];       /* pages made read-only by a fork (private, inherited by fork) */

void pages_init(void) {
    g_ft = host_shared_alloc(sizeof(frame_table_t));
    if (!g_ft) { balun_err("cannot allocate the page table\n"); host_exit(BALUN_EXIT_LOAD); }
    memset((void *)g_ft, 0, sizeof(*g_ft));
    g_ft->next = 1;
}

/* A holder killed inside the lock (kill() of a process that was taking a
   frame) would hold it forever: a waiter takes it over once the holder is
   gone. */
static void ft_lock(void) {
    unsigned spins = 0;
    while (__sync_lock_test_and_set(&g_ft->lock, 1)) {
        if (++spins % 256 == 0) {
            host_pid_t o = g_ft->owner;
            if (o && !host_alive(o) && __sync_bool_compare_and_swap(&g_ft->owner, o, 0))
                __sync_lock_release(&g_ft->lock);
        }
        host_sleep_ms(0);
    }
    g_ft->owner = host_self();
}

static void ft_unlock(void) {
    g_ft->owner = 0;
    __sync_lock_release(&g_ft->lock);
}

static uint32_t frame_alloc(void) {
    uint32_t f = g_ft->nfree ? g_ft->free_ids[--g_ft->nfree] : g_ft->next++;
    g_ft->ref[f] = 1;
    return f;
}

static void frame_put(uint32_t f) {
    if (!f || !g_ft->ref[f]) return;
    if (--g_ft->ref[f] == 0) g_ft->free_ids[g_ft->nfree++] = f;
}

static int page_index(uint32_t addr) {
    if (addr < GUEST_LO || addr >= GUEST_HI) return -1;
    return (int)((addr - GUEST_LO) >> 12);
}

void pages_set_slot(int slot) { g_slot = slot; }

static void drop_slot_locked(int slot) {
    uint32_t *m = g_ft->map[slot];
    for (uint32_t i = 0; i < GUEST_PAGES; i++) {
        if (m[i]) { frame_put(m[i]); m[i] = 0; }
    }
}

void pages_drop_slot(int slot) {
    if (!g_ft || slot < 0 || slot >= PROCESS_MAX) return;
    ft_lock();
    drop_slot_locked(slot);
    ft_unlock();
}

void pages_loaded(uint32_t start, uint32_t end) {
    if (g_slot < 0) return;
    ft_lock();
    for (uint32_t a = start; a < end; a += 0x1000u) {
        int i = page_index(a);
        if (i < 0) continue;
        frame_put(g_ft->map[g_slot][i]);
        g_ft->map[g_slot][i] = frame_alloc();
        g_ro[i] = 0;
    }
    ft_unlock();
}

void pages_unloaded(void) {
    if (g_slot >= 0) pages_drop_slot(g_slot);
    memset(g_ro, 0, sizeof(g_ro));
}

int pages_fork(int child_slot) {
    if (g_slot < 0 || child_slot < 0 || child_slot >= PROCESS_MAX) return -1;
    ft_lock();
    uint32_t *mine = g_ft->map[g_slot], *child = g_ft->map[child_slot];
    for (uint32_t i = 0; i < GUEST_PAGES; i++) {
        if (child[i]) frame_put(child[i]);
        child[i] = mine[i];
        if (mine[i]) g_ft->ref[mine[i]]++;
    }
    ft_unlock();
    /* write-protect the shared pages, in runs */
    uint32_t i = 0;
    while (i < GUEST_PAGES) {
        if (!mine[i] || g_ro[i]) { i++; continue; }
        uint32_t j = i;
        while (j < GUEST_PAGES && mine[j] && !g_ro[j]) g_ro[j++] = 1;
        if (host_protect(GUEST_LO + (i << 12), (j - i) << 12, 0) < 0) return -1;
        i = j;
    }
    return 0;
}

/* The first write to a page shared by fork(): take a frame of our own if
   anyone else still holds the old one, then let the write through. */
static int break_share(int i) {
    ft_lock();
    uint32_t f = g_ft->map[g_slot][i];
    if (f && g_ft->ref[f] > 1) {
        frame_put(f);
        g_ft->map[g_slot][i] = frame_alloc();
    }
    ft_unlock();
    g_ro[i] = 0;
    return host_protect(GUEST_LO + ((uint32_t)i << 12), 0x1000u, 1);
}

int core_guest_write_fault(uint32_t addr) {
    int i = page_index(addr);
    if (i < 0 || g_slot < 0 || !g_ro[i]) return 0;
    return break_share(i) == 0;
}

int pages_prepare_write(uint32_t addr, uint32_t len) {
    if (!guest_ptr_valid(addr, len)) return -1;
    uint32_t page = addr & ~0xFFFu, last = (addr + len - 1) & ~0xFFFu;
    for (;;) {
        int i = page_index(page);
        if (i >= 0 && g_ro[i] && break_share(i) < 0) return -1;
        if (page == last) break;
        page += 0x1000u;
    }
    return 0;
}

uint32_t pages_refcount(uint32_t addr) {
    int i = page_index(addr);
    /* the mem_reserve() block is not counted here: one holder */
    if (i < 0 && g_slot >= 0 && guest_ptr_valid(addr, 1)) return 1;
    if (i < 0 || g_slot < 0 || !guest_ptr_valid(addr, 1)) return NOS_ERR(NOS_EFAULT);
    ft_lock();
    uint32_t f = g_ft->map[g_slot][i];
    uint32_t r = f ? g_ft->ref[f] : NOS_ERR(NOS_EFAULT);
    ft_unlock();
    return r;
}
