// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/linux/system.c - time, memory and processes on Linux.
 *
 * A BooleOS process is a Linux process: fork() gives BooleOS fork() its
 * copy-on-write copy for free, and the process table lives in a MAP_SHARED
 * mapping that every guest inherits. The supervisor (the process balun
 * starts as) is the subreaper of all guests and never runs guest code.
 */
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../../host.h"
#include "../../core/balun.h"

/* ── time ─────────────────────────────────────────────────────── */
uint64_t host_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

void host_yield(void) { sched_yield(); }

void host_sleep_ms(unsigned ms) {
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    while (nanosleep(&ts, &ts) < 0 && errno == EINTR) { }
}

/* ── memory ───────────────────────────────────────────────────── */
int host_map_fixed(uint32_t addr, uint32_t len) {
    void *want = (void *)(uintptr_t)addr;
    void *p = mmap(want, len, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED) return -1;
    if (p != want) { munmap(p, len); return -1; }   /* kernels before 4.17 */
    return 0;
}

int host_protect(uint32_t addr, uint32_t len, int writable) {
    int prot = PROT_READ | PROT_EXEC | (writable ? PROT_WRITE : 0);
    return mprotect((void *)(uintptr_t)addr, len, prot) == 0 ? 0 : -1;
}

void host_unmap(uint32_t addr, uint32_t len) {
    munmap((void *)(uintptr_t)addr, len);
}

void *host_shared_alloc(size_t size) {
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}

/* ── processes ────────────────────────────────────────────────── */
host_pid_t host_self(void) { return (host_pid_t)getpid(); }

int host_alive(host_pid_t pid) {
    if (pid <= 0 || kill((pid_t)pid, 0) != 0) return 0;
    /* a zombie still answers kill(pid, 0) */
    char path[64], buf[256];
    snprintf(path, sizeof(path), "/proc/%ld/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    char *p = strrchr(buf, ')');
    if (p && p[1] == ' ' && (p[2] == 'Z' || p[2] == 'X')) return 0;
    return 1;
}

void host_kill(host_pid_t pid) {
    if (pid > 0) kill((pid_t)pid, SIGKILL);
}

host_pid_t host_fork(void) {
    pid_t h = fork();
    return h < 0 ? -1 : (host_pid_t)h;
}

void host_exit(int code) { _exit(code & 0xFF); }

void host_notify_supervisor(host_pid_t supervisor) {
    if (supervisor > 0 && supervisor != (host_pid_t)getpid())
        kill((pid_t)supervisor, SIGUSR1);
}

/* ── the session (the supervisor) ─────────────────────────────── */
static volatile sig_atomic_t g_end_flag, g_alarm_flag, g_term_flag;

static void on_usr1(int s) { (void)s; g_end_flag = 1; }
static void on_alarm(int s) { (void)s; g_alarm_flag = 1; }
static void on_term(int s) { (void)s; g_term_flag = 1; }

/* After the first program ends, what it left running (a background `run`,
   a forked child) gets this long to finish, so the session cannot hang on
   a program that never exits. */
#define LINGER_SECS 2u

static unsigned remaining_alarm(void) {
    unsigned r = alarm(0);
    alarm(r);
    return r ? r : ~0u;
}

/* Kills every guest still in the table and reaps them. */
static void kill_all(void) {
    for (int round = 0; round < 50; round++) {
        int any = 0;
        ptab_lock();
        for (int i = 0; i < PROCESS_MAX; i++) {
            proc_ent_t *e = &g_ptab->p[i];
            if (e->used && e->host_pid > 0) {
                kill((pid_t)e->host_pid, SIGKILL);
                any = 1;
            }
        }
        ptab_unlock();
        while (waitpid(-1, NULL, WNOHANG) > 0) { }
        if (!any) break;
        ptab_lock();
        for (int i = 0; i < PROCESS_MAX; i++) {
            proc_ent_t *e = &g_ptab->p[i];
            if (e->used && e->host_pid > 0 && kill((pid_t)e->host_pid, 0) != 0)
                memset(e, 0, sizeof(*e));
        }
        ptab_unlock();
        host_sleep_ms(2);
    }
    while (waitpid(-1, NULL, 0) > 0 || errno == EINTR) { }
}

int host_run_session(void (*first)(void *arg), void *arg, host_pid_t *first_pid,
                     unsigned timeout) {
    prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0);
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on_usr1;  sigaction(SIGUSR1, &sa, NULL);
    sa.sa_handler = on_alarm; sigaction(SIGALRM, &sa, NULL);
    sa.sa_handler = on_term;  sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    fflush(stdout);
    pid_t child = fork();
    if (child < 0) { perror("balun: fork"); return BALUN_EXIT_LOAD; }
    if (child == 0) {
        signal(SIGUSR1, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        signal(SIGHUP, SIG_DFL);
        signal(SIGALRM, SIG_DFL);
        first(arg);
        _exit(BALUN_EXIT_LOAD);
    }
    if (*first_pid == 0) *first_pid = (host_pid_t)child;   /* the guest may have set it already */
    if (timeout) alarm(timeout);

    int code = 0, first_done = 0, timed_out = 0, lingering = 0, linger_kill = 0;
    for (;;) {
        if (g_end_flag || g_ptab->ending || g_term_flag) break;
        if (g_alarm_flag && lingering) { linger_kill = 1; break; }
        if (g_alarm_flag) { timed_out = 1; break; }
        int status;
        pid_t w = waitpid(-1, &status, 0);
        if (w < 0) {
            if (errno == EINTR) continue;
            break;                        /* ECHILD: no guest left */
        }
        if (w == child && !first_done) {
            first_done = 1;
            code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            if (!timeout || remaining_alarm() > LINGER_SECS) alarm(LINGER_SECS);
            lingering = 1;
        }
        /* a guest killed from outside never removed itself */
        ptab_lock();
        for (int i = 0; i < PROCESS_MAX; i++)
            if (g_ptab->p[i].used && g_ptab->p[i].host_pid == (host_pid_t)w)
                memset(&g_ptab->p[i], 0, sizeof(g_ptab->p[i]));
        ptab_unlock();
    }

    if (linger_kill) {
        int left = 0;
        for (int i = 0; i < PROCESS_MAX; i++) if (g_ptab->p[i].used) left++;
        balun_err("the first program ended; stopped %d program(s) still running\n", left);
    }
    if (linger_kill || timed_out || g_end_flag || g_ptab->ending || g_term_flag) kill_all();
    if (timed_out) {
        balun_err("timeout after %u s\n", timeout);
        return BALUN_EXIT_TIMEOUT;
    }
    if (g_ptab->ending) return g_ptab->end_code & 0xFF;
    if (g_term_flag) return 143;
    return code;
}
