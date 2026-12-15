// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/proc.c - the process table every guest process shares.
 *
 * Each BooleOS process is one host process: fork() is host_fork(), exec()
 * is a host_fork() whose copy loads the new program over itself. The table
 * lives in memory every guest shares (host_shared_alloc), made by the
 * supervisor before the first guest starts. It gives guests the small pids
 * BooleOS would give them (1, 2, 3 ...), caps them at PROCESS_MAX like the
 * kernel, and lets kill/wait/ps/unlink/rmdir answer like BooleOS.
 */
#include <stdio.h>
#include <string.h>
#include "balun.h"

proc_table_t *g_ptab;

void ptab_init(void) {
    g_ptab = host_shared_alloc(sizeof(proc_table_t));
    if (!g_ptab) { balun_err("cannot allocate the process table\n"); host_exit(BALUN_EXIT_LOAD); }
    memset(g_ptab, 0, sizeof(*g_ptab));
    g_ptab->supervisor = host_self();
    g_ptab->next_pid = 1;
    g_ptab->start_ns = host_now_ns();
    g_ptab->raw_mode_pid = -1;
}

void ptab_lock(void) {
    while (__sync_lock_test_and_set(&g_ptab->lock, 1)) host_sleep_ms(0);
}

void ptab_unlock(void) {
    __sync_lock_release(&g_ptab->lock);
}

int ptab_alive(proc_ent_t *e) {
    if (!e || !e->used) return 0;
    if (e->host_pid == 0) return 1;      /* reserved, the fork is in progress */
    return host_alive(e->host_pid);
}

/* Drops entries whose host process is gone (killed from outside, crashed
   before it could remove itself). Called with the lock held. */
void ptab_sweep(void) {
    for (int i = 0; i < PROCESS_MAX; i++)
        if (g_ptab->p[i].used && g_ptab->p[i].host_pid && !host_alive(g_ptab->p[i].host_pid))
            ptab_clear(&g_ptab->p[i]);
}

proc_ent_t *ptab_self(void) {
    host_pid_t me = host_self();
    for (int i = 0; i < PROCESS_MAX; i++)
        if (g_ptab->p[i].used && g_ptab->p[i].host_pid == me) return &g_ptab->p[i];
    return NULL;
}

proc_ent_t *ptab_by_pid(uint32_t pid) {
    for (int i = 0; i < PROCESS_MAX; i++)
        if (g_ptab->p[i].used && g_ptab->p[i].pid == pid && ptab_alive(&g_ptab->p[i]))
            return &g_ptab->p[i];
    return NULL;
}

proc_ent_t *ptab_reserve(const char *name) {
    ptab_lock();
    ptab_sweep();
    proc_ent_t *e = NULL;
    for (int i = 0; i < PROCESS_MAX; i++)
        if (!g_ptab->p[i].used) { e = &g_ptab->p[i]; break; }
    if (e) {
        memset(e, 0, sizeof(*e));
        e->used = 1;
        e->pid = g_ptab->next_pid++;
        snprintf(e->name, sizeof(e->name), "%s", name);
        snprintf(e->cwd, sizeof(e->cwd), "%s", g_cwd[0] ? g_cwd : "/");
    }
    ptab_unlock();
    return e;
}

void ptab_clear(proc_ent_t *e) {
    /* a process that really ran leaves its end for wait_status(); an entry
       given back because the fork failed does not */
    if (e->used && e->host_pid) {
        uint32_t i = g_ptab->exit_next++ % EXIT_LOG;
        g_ptab->exits[i].pid = e->pid;
        g_ptab->exits[i].how = e->end_how ? e->end_how : NOS_END_KILLED;
        g_ptab->exits[i].code = e->end_how == NOS_END_EXIT ? e->end_code : 0;
    }
    pages_drop_slot((int)(e - g_ptab->p));
    memset(e, 0, sizeof(*e));
}

void ptab_release(proc_ent_t *e) {
    if (!e) return;
    ptab_lock();
    ptab_clear(e);
    ptab_unlock();
}

int ptab_count(void) {
    int n = 0;
    ptab_lock();
    ptab_sweep();
    for (int i = 0; i < PROCESS_MAX; i++) if (g_ptab->p[i].used) n++;
    ptab_unlock();
    return n;
}

int ptab_exit_record(uint32_t pid, uint32_t *how, int32_t *code) {
    if (!pid) return 0;
    for (int i = 0; i < EXIT_LOG; i++) {
        if (g_ptab->exits[i].pid != pid) continue;
        *how = g_ptab->exits[i].how;
        *code = g_ptab->exits[i].code;
        return 1;
    }
    return 0;
}

void session_end(int code) {
    g_ptab->end_code = code;
    g_ptab->ending = 1;
    host_notify_supervisor(g_ptab->supervisor);
    host_exit(code);
}
