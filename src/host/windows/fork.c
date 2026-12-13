// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host/windows/fork.c - fork() without fork(), and main().
 *
 * See win.h for the plan. A new guest process is a new balun.exe, created
 * suspended with every inheritable handle; before it runs, its creator
 *   1. reserves the guest window and every free page under 0x08000000 in
 *      it, so nothing Windows maps there (the window stays the guest's, and
 *      a stray guest access faults like on BooleOS);
 *   2. for fork(), copies the guest's committed memory, page protection
 *      included;
 *   3. copies the heap arena, maps the shared memory at the same addresses
 *      and copies Balun's .bndata and .bnbss sections, with g_fork_mode
 *      telling the new process what it is.
 * Its main() then either runs the first guest (MODE_SESSION) or jumps back
 * into host_fork() (MODE_FORK), as the copy.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win.h"
#include <shellapi.h>
#include <mmsystem.h>

static int g_fork_mode;                  /* written into the child by its creator */
uint32_t g_win_fork_jb[6];               /* host_fork()'s registers, for the child */
void (*g_win_first)(void *arg);
void *g_win_first_arg;
HANDLE g_win_job;
HANDLE g_win_end_event;

int win_setjmp(uint32_t jb[6]) __asm__("balun_setjmp") __attribute__((returns_twice));

__asm__(
    ".text\n"
    /* balun_setjmp(jb): ebx, esi, edi, ebp, esp, eip; returns 0 */
    ".globl balun_setjmp\n"
    "balun_setjmp:\n"
    "    movl  4(%esp), %eax\n"
    "    movl  %ebx, 0(%eax)\n"
    "    movl  %esi, 4(%eax)\n"
    "    movl  %edi, 8(%eax)\n"
    "    movl  %ebp, 12(%eax)\n"
    "    leal  4(%esp), %ecx\n"
    "    movl  %ecx, 16(%eax)\n"
    "    movl  (%esp), %ecx\n"
    "    movl  %ecx, 20(%eax)\n"
    "    xorl  %eax, %eax\n"
    "    ret\n"
    /* balun_longjmp(jb, v): back to the balun_setjmp call, returning v */
    ".globl balun_longjmp\n"
    "balun_longjmp:\n"
    "    movl  4(%esp), %edx\n"
    "    movl  8(%esp), %eax\n"
    "    movl  0(%edx), %ebx\n"
    "    movl  4(%edx), %esi\n"
    "    movl  8(%edx), %edi\n"
    "    movl  12(%edx), %ebp\n"
    "    movl  16(%edx), %esp\n"
    "    jmp   *20(%edx)\n");

/* ── the heap arena ───────────────────────────────────────────── */
/* malloc() in Balun's own code goes here (-Wl,--wrap=malloc ...): blocks
   of a power of two in an area reserved at a fixed address, so a copy of
   the used part is the heap of the new process. A block is a 16-byte
   header (its size class) and the data. Freed blocks go on a list per
   class. Memory the C runtime allocated itself goes back to it. */
#define ARENA_BASE 0x30000000u
#define ARENA_SIZE (256u << 20)
#define ARENA_HDR  16u

static uint8_t *g_ar_base;
static uint32_t g_ar_used, g_ar_commit;
static uint8_t *g_ar_free[32];

void *__real_malloc(size_t n);
void  __real_free(void *p);
void *__real_realloc(void *p, size_t n);
void *__real_calloc(size_t n, size_t m);

static int ar_init(void) {
    if (g_ar_base) return 0;
    void *p = VirtualAlloc((void *)(uintptr_t)ARENA_BASE, ARENA_SIZE, MEM_RESERVE, PAGE_READWRITE);
    if (!p) p = VirtualAlloc(NULL, ARENA_SIZE, MEM_RESERVE, PAGE_READWRITE);
    if (!p) return -1;
    g_ar_base = p;
    return 0;
}

static int ar_mine(const void *p) {
    return g_ar_base && (const uint8_t *)p >= g_ar_base && (const uint8_t *)p < g_ar_base + ARENA_SIZE;
}

void *__wrap_malloc(size_t n) {
    if (n > ARENA_SIZE / 4 || ar_init() < 0) return __real_malloc(n);
    unsigned c = 5;
    while (((size_t)1 << c) < n + ARENA_HDR) c++;
    uint8_t *b = g_ar_free[c];
    if (b) {
        g_ar_free[c] = *(uint8_t **)(b + ARENA_HDR);
    } else {
        uint32_t sz = 1u << c;
        if (g_ar_used + sz > ARENA_SIZE) return __real_malloc(n);
        uint32_t end = g_ar_used + sz;
        if (end > g_ar_commit) {
            uint32_t nc = (end + 0xFFFFu) & ~0xFFFFu;
            if (!VirtualAlloc(g_ar_base + g_ar_commit, nc - g_ar_commit, MEM_COMMIT, PAGE_READWRITE))
                return NULL;
            g_ar_commit = nc;
        }
        b = g_ar_base + g_ar_used;
        g_ar_used = end;
    }
    *(uint32_t *)b = c;
    return b + ARENA_HDR;
}

void __wrap_free(void *p) {
    if (!p) return;
    if (!ar_mine(p)) { __real_free(p); return; }
    uint8_t *b = (uint8_t *)p - ARENA_HDR;
    uint32_t c = *(uint32_t *)b;
    *(uint8_t **)p = g_ar_free[c];
    g_ar_free[c] = b;
}

void *__wrap_calloc(size_t n, size_t m) {
    if (m && n > (size_t)-1 / m) return NULL;
    void *p = __wrap_malloc(n * m);
    if (p) memset(p, 0, n * m);
    return p;
}

void *__wrap_realloc(void *p, size_t n) {
    if (!p) return __wrap_malloc(n);
    if (!ar_mine(p)) return __real_realloc(p, n);
    uint32_t cap = (1u << *(uint32_t *)((uint8_t *)p - ARENA_HDR)) - ARENA_HDR;
    if (n <= cap) return p;
    void *q = __wrap_malloc(n);
    if (!q) return NULL;
    memcpy(q, p, cap);
    __wrap_free(p);
    return q;
}

/* ── shared memory ────────────────────────────────────────────── */
typedef struct { HANDLE h; void *addr; size_t size; } shm_t;
static shm_t g_shm[8];
static int g_nshm;

void win_shared_add(HANDLE h, void *addr, size_t size) {
    if (g_nshm < (int)(sizeof(g_shm) / sizeof(g_shm[0])))
        g_shm[g_nshm++] = (shm_t){ h, addr, size };
}

HANDLE win_shared_handle(const void *addr) {
    for (int i = 0; i < g_nshm; i++)
        if (g_shm[i].addr == addr) return g_shm[i].h;
    return NULL;
}

typedef LONG (NTAPI *map_view_t)(HANDLE section, HANDLE process, PVOID *base, ULONG_PTR zero_bits,
                                 SIZE_T commit, PLARGE_INTEGER offset, PSIZE_T view_size,
                                 DWORD inherit, ULONG alloc_type, ULONG protect);

/* ── making the new process ───────────────────────────────────── */
static int put(HANDLE p, const void *addr, size_t len) {
    SIZE_T w = 0;
    return WriteProcessMemory(p, (void *)addr, addr, len, &w) && w == len ? 0 : -1;
}

/* our own section NAME: its address and size */
static int our_section(const char *name, uint8_t **start, uint32_t *len) {
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (strncmp((const char *)s[i].Name, name, IMAGE_SIZEOF_SHORT_NAME) == 0) {
            *start = base + s[i].VirtualAddress;
            *len = s[i].Misc.VirtualSize;
            return 0;
        }
    }
    return -1;
}

/* reserves, in p, every free 64 KB-aligned stretch of [lo, hi) */
static void reserve_free(HANDLE p, uint32_t lo, uint32_t hi) {
    uint32_t a = lo;
    while (a < hi) {
        MEMORY_BASIC_INFORMATION mi;
        if (!VirtualQueryEx(p, (void *)(uintptr_t)a, &mi, sizeof(mi))) break;
        uint32_t end = (uint32_t)(uintptr_t)mi.BaseAddress + (uint32_t)mi.RegionSize;
        if (end > hi || end <= a) end = hi;
        if (mi.State == MEM_FREE) {
            uint32_t s = (a + 0xFFFFu) & ~0xFFFFu;
            if (s < end) VirtualAllocEx(p, (void *)(uintptr_t)s, end - s, MEM_RESERVE, PAGE_NOACCESS);
        }
        a = end;
    }
}

/* the guest's committed pages in [lo, hi), with their protection */
static int copy_window(HANDLE p, uint32_t lo, uint32_t hi) {
    uint32_t a = lo;
    while (a < hi) {
        MEMORY_BASIC_INFORMATION mi;
        if (!VirtualQuery((void *)(uintptr_t)a, &mi, sizeof(mi))) return -1;
        uint32_t end = (uint32_t)(uintptr_t)mi.BaseAddress + (uint32_t)mi.RegionSize;
        if (end > hi) end = hi;
        if (mi.State == MEM_COMMIT) {
            void *at = (void *)(uintptr_t)a;
            DWORD old;
            if (!VirtualAllocEx(p, at, end - a, MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return -1;
            if (put(p, at, end - a) < 0) return -1;
            if (mi.Protect != PAGE_EXECUTE_READWRITE &&
                !VirtualProtectEx(p, at, end - a, mi.Protect, &old)) return -1;
        }
        a = end;
    }
    return 0;
}

static int copy_guest(HANDLE p) {
    if (copy_window(p, GUEST_WIN_LO, GUEST_WIN_HI) < 0) return -1;
    return copy_window(p, GUEST_RES_LO, GUEST_RES_HI);
}

static int setup_child(HANDLE p, int mode) {
    /* 1. the guest window, then what must sit at fixed addresses (the
       heap, the shared memory), then everything else under 0x08000000 */
    void *w = VirtualAllocEx(p, (void *)(uintptr_t)GUEST_WIN_LO, GUEST_WIN_HI - GUEST_WIN_LO,
                             MEM_RESERVE, PAGE_NOACCESS);
    if (w != (void *)(uintptr_t)GUEST_WIN_LO) return -1;
    w = VirtualAllocEx(p, (void *)(uintptr_t)GUEST_RES_LO, GUEST_RES_HI - GUEST_RES_LO,
                       MEM_RESERVE, PAGE_NOACCESS);
    if (w != (void *)(uintptr_t)GUEST_RES_LO) return -1;
    if (g_ar_base) {
        if (VirtualAllocEx(p, g_ar_base, ARENA_SIZE, MEM_RESERVE, PAGE_READWRITE) != g_ar_base) return -1;
        if (g_ar_commit && !VirtualAllocEx(p, g_ar_base, g_ar_commit, MEM_COMMIT, PAGE_READWRITE)) return -1;
        if (g_ar_used && put(p, g_ar_base, g_ar_used) < 0) return -1;
    }
    map_view_t map_view = (map_view_t)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtMapViewOfSection");
    for (int i = 0; i < g_nshm; i++) {
        PVOID base = g_shm[i].addr;
        SIZE_T size = 0;
        if (!map_view || map_view(g_shm[i].h, p, &base, 0, 0, NULL, &size, 2 /* ViewUnmap */,
                                  0, PAGE_READWRITE) < 0 || base != g_shm[i].addr) return -1;
    }
    reserve_free(p, 0x10000u, GUEST_WIN_LO);
    reserve_free(p, GUEST_WIN_HI, GUEST_TRAP_TOP);

    /* 2. the guest */
    if (mode == MODE_FORK && copy_guest(p) < 0) return -1;

    /* 3. Balun's globals, with the mode the new process starts in */
    uint8_t *data, *bss;
    uint32_t dlen, blen;
    if (our_section(".bndata", &data, &dlen) < 0 || our_section(".bnbss", &bss, &blen) < 0) return -1;
    int mine = g_fork_mode;
    g_fork_mode = mode;
    int r = (put(p, data, dlen) < 0 || put(p, bss, blen) < 0) ? -1 : 0;
    g_fork_mode = mine;
    return r;
}

HANDLE win_spawn(int mode, DWORD *pid) {
    static WCHAR exe[MAX_PATH * 4];
    if (!exe[0] && !GetModuleFileNameW(NULL, exe, sizeof(exe) / sizeof(exe[0]))) return NULL;
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi;
    WCHAR cmd[] = L"balun (BooleOS guest)";
    if (!CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi))
        return NULL;
    if (setup_child(pi.hProcess, mode) < 0) {
        if (getenv("BALUN_DEBUG"))
            balun_err("cannot copy this process into a new one (error %lu)\n", (unsigned long)GetLastError());
        TerminateProcess(pi.hProcess, BALUN_EXIT_LOAD);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return NULL;
    }
    if (g_win_job) AssignProcessToJobObject(g_win_job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    *pid = pi.dwProcessId;
    return pi.hProcess;
}

host_pid_t host_fork(void) {
    if (win_setjmp(g_win_fork_jb)) return 0;          /* the child, from win_fork_child() */
    DWORD pid;
    HANDLE p = win_spawn(MODE_FORK, &pid);
    if (!p) return -1;
    CloseHandle(p);
    win_split_stack();
    return (host_pid_t)pid;
}

/* ── main ─────────────────────────────────────────────────────── */
int balun_main(int argc, char **argv);   /* src/core/main.c, renamed by the Makefile */

/* Std handles have to be inheritable to be handed to a guest process. */
static void inheritable_std(DWORD which) {
    HANDLE h = GetStdHandle(which), d;
    if (!h || h == INVALID_HANDLE_VALUE) return;
    if (SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT)) return;
    if (DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, TRUE, DUPLICATE_SAME_ACCESS))
        SetStdHandle(which, d);
}

int main(void) {
    win_cpu_init();
    timeBeginPeriod(1);              /* Sleep(1) is 1 ms, not 15.6 */
    if (g_fork_mode != MODE_SUPERVISOR) g_win_job = NULL;   /* the supervisor's handle, not ours */
    switch (g_fork_mode) {
    case MODE_FORK:
        g_fork_mode = MODE_SUPERVISOR;
        SetConsoleCtrlHandler(NULL, TRUE);
        win_fork_child();
    case MODE_SESSION:
        g_fork_mode = MODE_SUPERVISOR;
        SetConsoleCtrlHandler(NULL, TRUE);
        g_win_first(g_win_first_arg);
        host_exit(BALUN_EXIT_LOAD);
    default:
        break;
    }

    /* the supervisor: the arguments as UTF-8, in the arena so they are
       copied with it (the core keeps pointers into argv) */
    int argc = 0;
    WCHAR **wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!wargv) return BALUN_EXIT_LOAD;
    char **argv = malloc(((size_t)argc + 1) * sizeof(char *));
    for (int i = 0; i < argc; i++) {
        int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);
        argv[i] = malloc((size_t)(n > 0 ? n : 1));
        if (n <= 0 || !WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, argv[i], n, NULL, NULL)) argv[i][0] = 0;
    }
    argv[argc] = NULL;
    LocalFree(wargv);
    inheritable_std(STD_INPUT_HANDLE);
    inheritable_std(STD_OUTPUT_HANDLE);
    inheritable_std(STD_ERROR_HANDLE);
    return balun_main(argc, argv);
}
