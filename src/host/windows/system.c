// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/system.c - time, memory and processes on Windows.
 *
 * Guest memory is committed with VirtualAlloc at the BooleOS addresses,
 * inside the window every guest process has reserved for it (fork.c). The
 * process table is a pagefile-backed file mapping, mapped again at the same
 * address in every guest. The supervisor puts the guests in a job object
 * that only it holds: when it ends, or is killed, so are they.
 */
#include <stdio.h>
#include <string.h>
#include "win.h"

/* ── time ─────────────────────────────────────────────────────── */
uint64_t host_now_ns(void) {
    static LARGE_INTEGER freq;
    LARGE_INTEGER c;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    return (uint64_t)(c.QuadPart / freq.QuadPart) * 1000000000ull +
           (uint64_t)(c.QuadPart % freq.QuadPart) * 1000000000ull / (uint64_t)freq.QuadPart;
}

void host_yield(void) { if (!SwitchToThread()) Sleep(0); }

void host_sleep_ms(unsigned ms) { Sleep(ms); }

/* ── memory ───────────────────────────────────────────────────── */
/* The pages under the guest stack that Windows needs to hand an exception
   to Balun (win.h): committed with the stack, one bit per page, and given
   back with it, but never to a range the guest mapped itself. */
#define SCRATCH_LO   (USER_STACK_VIRT - SCRATCH_LEN)
static uint32_t g_scratch;          /* bit i: page SCRATCH_LO + i*4K is ours */

static int committed(uint32_t addr) {
    MEMORY_BASIC_INFORMATION mi;
    return VirtualQuery((void *)(uintptr_t)addr, &mi, sizeof(mi)) && mi.State == MEM_COMMIT;
}

static void scratch_take(void) {
    for (unsigned i = 0; i < SCRATCH_LEN / 0x1000u; i++) {
        uint32_t a = SCRATCH_LO + i * 0x1000u;
        if (committed(a)) continue;
        if (VirtualAlloc((void *)(uintptr_t)a, 0x1000u, MEM_COMMIT, PAGE_READWRITE))
            g_scratch |= 1u << i;
    }
}

static void scratch_give_back(void) {
    for (unsigned i = 0; i < SCRATCH_LEN / 0x1000u; i++)
        if (g_scratch & (1u << i))
            VirtualFree((void *)(uintptr_t)(SCRATCH_LO + i * 0x1000u), 0x1000u, MEM_DECOMMIT);
    g_scratch = 0;
}

int host_map_fixed(uint32_t addr, uint32_t len) {
    if (addr + len < addr) return -1;
    if (!(addr >= GUEST_WIN_LO && addr + len <= GUEST_WIN_HI) &&
        !(addr >= GUEST_RES_LO && addr + len <= GUEST_RES_HI)) return -1;
    /* a page the guest stack's scratch holds goes back to the guest */
    for (uint32_t a = addr & ~0xFFFu; a < addr + len; a += 0x1000u) {
        if (a >= SCRATCH_LO && a < USER_STACK_VIRT) {
            unsigned i = (a - SCRATCH_LO) >> 12;
            if (g_scratch & (1u << i)) {
                VirtualFree((void *)(uintptr_t)a, 0x1000u, MEM_DECOMMIT);
                g_scratch &= ~(1u << i);
            }
        }
        if (committed(a)) return -1;
    }
    if (!VirtualAlloc((void *)(uintptr_t)addr, len, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return -1;
    if (addr <= USER_STACK_VIRT && addr + len > USER_STACK_VIRT) scratch_take();
    return 0;
}

void host_unmap(uint32_t addr, uint32_t len) {
    VirtualFree((void *)(uintptr_t)addr, len, MEM_DECOMMIT);
    if (addr <= USER_STACK_VIRT && addr + len > USER_STACK_VIRT) scratch_give_back();
}

int host_protect(uint32_t addr, uint32_t len, int writable) {
    DWORD old;
    return VirtualProtect((void *)(uintptr_t)addr, len,
                          writable ? PAGE_EXECUTE_READWRITE : PAGE_EXECUTE_READ, &old) ? 0 : -1;
}

/* Views go above the heap arena (fork.c), where a new process has nothing. */
static uint32_t g_shared_next = 0x40000000u;

void *host_shared_alloc(size_t size) {
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, (DWORD)size, NULL);
    if (!h) return NULL;
    void *p = MapViewOfFileEx(h, FILE_MAP_ALL_ACCESS, 0, 0, size, (void *)(uintptr_t)g_shared_next);
    if (!p) p = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, size);
    if (!p) { CloseHandle(h); return NULL; }
    if ((uintptr_t)p == g_shared_next) g_shared_next += ((uint32_t)size + 0xFFFFu) & ~0xFFFFu;
    win_shared_add(h, p, size);
    return p;
}

/* ── processes ────────────────────────────────────────────────── */
host_pid_t host_self(void) { return (host_pid_t)GetCurrentProcessId(); }

int host_alive(host_pid_t pid) {
    if (pid <= 0) return 0;
    HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    int alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
}

void host_kill(host_pid_t pid) {
    if (pid <= 0) return;
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)pid);
    if (h) { TerminateProcess(h, 137); CloseHandle(h); }
}

void host_exit(int code) {
    TerminateProcess(GetCurrentProcess(), (UINT)(code & 0xFF));
    ExitProcess((UINT)(code & 0xFF));
}

void host_notify_supervisor(host_pid_t supervisor) {
    if (supervisor > 0 && supervisor != host_self() && g_win_end_event)
        SetEvent(g_win_end_event);
}

/* ── the session (the supervisor) ─────────────────────────────── */
static volatile LONG g_term;

static BOOL WINAPI on_ctrl(DWORD type) {
    (void)type;
    g_term = 1;           /* Ctrl+C, Ctrl+Break, the console closing */
    return TRUE;
}

/* After the first program ends, what it left running gets this long. */
#define LINGER_NS 2000000000ull

static DWORD job_active(void) {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION ai;
    if (!QueryInformationJobObject(g_win_job, JobObjectBasicAccountingInformation, &ai, sizeof(ai), NULL))
        return 0;
    return ai.ActiveProcesses;
}

static void sweep(void) {
    ptab_lock();
    for (int i = 0; i < PROCESS_MAX; i++) {
        proc_ent_t *e = &g_ptab->p[i];
        if (e->used && e->host_pid > 0 && !host_alive(e->host_pid)) memset(e, 0, sizeof(*e));
    }
    ptab_unlock();
}

static void kill_all(void) {
    TerminateJobObject(g_win_job, 137);
    for (int round = 0; round < 200 && job_active() > 0; round++) Sleep(5);
    ptab_lock();
    for (int i = 0; i < PROCESS_MAX; i++)
        if (g_ptab->p[i].used && g_ptab->p[i].host_pid > 0) memset(&g_ptab->p[i], 0, sizeof(g_ptab->p[i]));
    ptab_unlock();
}

int host_run_session(void (*first)(void *arg), void *arg, host_pid_t *first_pid,
                     unsigned timeout) {
    g_win_job = CreateJobObjectW(NULL, NULL);         /* not inheritable: only we hold it */
    if (!g_win_job) { balun_err("cannot create a job object\n"); return BALUN_EXIT_LOAD; }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
    memset(&li, 0, sizeof(li));
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_win_job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    g_win_end_event = CreateEventW(&sa, TRUE, FALSE, NULL);
    SetConsoleCtrlHandler(on_ctrl, TRUE);

    g_win_first = first;
    g_win_first_arg = arg;
    fflush(stdout);
    DWORD cpid;
    HANDLE child = win_spawn(MODE_SESSION, &cpid);
    if (!child) {
        balun_err("cannot start a new process (error %lu)\n", (unsigned long)GetLastError());
        return BALUN_EXIT_LOAD;
    }
    if (*first_pid == 0) *first_pid = (host_pid_t)cpid;

    uint64_t t0 = host_now_ns();
    uint64_t deadline = timeout ? t0 + (uint64_t)timeout * 1000000000ull : 0, linger_at = 0;
    int code = 0, first_done = 0, timed_out = 0, lingering = 0, linger_kill = 0;
    for (;;) {
        if (WaitForSingleObject(g_win_end_event, 0) == WAIT_OBJECT_0 || g_ptab->ending || g_term) break;
        uint64_t now = host_now_ns();
        if (lingering && now >= linger_at) { linger_kill = 1; break; }
        if (deadline && now >= deadline) { timed_out = 1; break; }
        if (!first_done && WaitForSingleObject(child, 0) == WAIT_OBJECT_0) {
            DWORD ec = 0;
            GetExitCodeProcess(child, &ec);
            first_done = 1;
            code = ec > 255 ? 139 : (int)ec;
            linger_at = (!deadline || deadline - now > LINGER_NS) ? now + LINGER_NS : deadline;
            lingering = 1;
        }
        sweep();                          /* a guest killed from outside never removed itself */
        if (first_done && job_active() == 0) break;          /* no guest left */
        HANDLE w[2] = { g_win_end_event, child };
        WaitForMultipleObjects(first_done ? 1 : 2, w, FALSE, 10);
    }

    if (linger_kill) {
        int left = 0;
        for (int i = 0; i < PROCESS_MAX; i++) if (g_ptab->p[i].used) left++;
        balun_err("the first program ended; stopped %d program(s) still running\n", left);
    }
    kill_all();
    CloseHandle(child);
    if (timed_out) {
        balun_err("timeout after %u s\n", timeout);
        return BALUN_EXIT_TIMEOUT;
    }
    if (g_ptab->ending) return g_ptab->end_code & 0xFF;
    if (g_term) return 143;
    return code;
}
