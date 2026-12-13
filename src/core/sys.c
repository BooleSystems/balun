// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/core/sys.c - the BooleOS system calls, answered on the host.
 *
 * Each call follows what kernel/syscall.c does in BooleOS 0.31: the same
 * argument checks, the same return values (a failed call returns minus a
 * NOS_E* code, abi.h), the same text on the console.
 * Where the host has no counterpart (PCI, USB, network) the call
 * answers like a BooleOS machine without that hardware does (PCI answers
 * like QEMU's machine, see below). A call Balun cannot answer is
 * "unsupported": Balun says which call it was and stops, unless --lenient
 * is given. The framebuffer is a window (gui.c), or text mode without one.
 * Today every BooleOS 0.31 call is answered; --deny marks a call
 * unsupported on purpose, to see whether a program needs it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "balun.h"

#define E(name) NOS_ERR(NOS_##name)
#define NO_FD   ((uint32_t)-1)   /* exec_pipe(): no redirect for this end */

/* VGA colours used by the kernel's own messages */
#define C_CYAN        3
#define C_LIGHT_GREY  7
#define C_LIGHT_GREEN 10
#define C_LIGHT_RED   12
#define C_BLACK       0

static const char *const g_names[SYS_COUNT] = {
    [SYS_WRITE] = "write", [SYS_EXIT] = "exit", [SYS_YIELD] = "yield",
    [SYS_GETPID] = "getpid", [SYS_READ] = "read", [SYS_UPTIME] = "uptime",
    [SYS_MEMINFO] = "meminfo", [SYS_PS] = "ps", [SYS_KILL] = "kill",
    [SYS_EXEC] = "exec", [SYS_OPEN] = "open", [SYS_CLOSE] = "close",
    [SYS_READ_RAW] = "read_raw", [SYS_GOTOXY] = "gotoxy", [SYS_CLEAR] = "clear",
    [SYS_GETARG] = "getarg", [SYS_KBD_FLUSH] = "kbd_flush",
    [SYS_SETCOLOR] = "setcolor", [SYS_SET_RAW_MODE] = "set_raw_mode",
    [SYS_WAIT] = "wait", [SYS_READDIR] = "readdir", [SYS_WRITE_FILE] = "write_file",
    [SYS_CREATE] = "create", [SYS_PCI_LIST] = "pci_list", [SYS_FORK] = "fork",
    [SYS_CHDIR] = "chdir", [SYS_MKDIR] = "mkdir", [SYS_PIPE] = "pipe",
    [SYS_EXEC_PIPE] = "exec_pipe", [SYS_GETCWD] = "getcwd", [SYS_REBOOT] = "reboot",
    [SYS_SHUTDOWN] = "shutdown", [SYS_PCI_FIND] = "pci_find", [SYS_PAGEREF] = "pageref",
    [SYS_UNLINK] = "unlink", [SYS_RMDIR] = "rmdir", [SYS_PING] = "ping",
    [SYS_USB_LIST] = "usb_list", [SYS_INPUT_EVENT] = "input_event",
    [SYS_FB_INFO] = "fb_info", [SYS_FB_TAKE] = "fb_take", [SYS_FB_BLIT] = "fb_blit",
    [SYS_CLOCK] = "clock", [SYS_ICMP_ECHO] = "icmp_echo", [SYS_SEEK] = "seek",
    [SYS_DISK_INFO] = "disk_info", [SYS_DISK_IO] = "disk_io",
    [SYS_DISK_FORMAT] = "disk_format", [SYS_BOOT_IMAGE] = "boot_image",
    [SYS_MEM_RESERVE] = "mem_reserve", [SYS_SLEEP] = "sleep",
};

const char *sys_name(uint32_t num) {
    if (num < SYS_COUNT && g_names[num]) return g_names[num];
    return "unknown";
}

static uint32_t my_pid(void) {
    proc_ent_t *me = ptab_self();
    return me ? me->pid : 0;
}

static void set_waiting(int on) {
    proc_ent_t *me = ptab_self();
    if (me) me->waiting = on;
}

static int put_u32(uint32_t uaddr, uint32_t v) {
    if (pages_prepare_write(uaddr, 4) < 0) return -1;
    memcpy((void *)(uintptr_t)uaddr, &v, 4);
    return 0;
}

/* copy_user_str() of the kernel: 63 characters at most, -1 on a bad page
   (the callers return -EFAULT) */
static int user_str(uint32_t uaddr, char out[USER_STR_MAX]) {
    if (!uaddr) return -1;
    return guest_str(uaddr, out, USER_STR_MAX);
}

/* ── unsupported calls ────────────────────────────────────────── */
static uint32_t unsupported(uint32_t num) {
    balun_err("%s (pid %u) made system call %u (%s), which Balun does not support%s\n",
              g_self.name, my_pid(), num, sys_name(num),
              g_opts.lenient ? "; returned -ENOSYS (--lenient)" : "");
    if (g_opts.lenient) return E(ENOSYS);
    session_end(BALUN_EXIT_UNSUPPORTED);
}

/* ── console write / read ─────────────────────────────────────── */
static uint32_t sys_write(uint32_t fd, uint32_t buf, uint32_t len) {
    if (!buf) return E(EFAULT);
    if (len == 0) return 0;
    if (!guest_ptr_valid(buf, len)) return E(EFAULT);
    if ((fd == 1 || fd == 2) && g_self.stdout_redirect >= 0)
        fd = (uint32_t)g_self.stdout_redirect;
    if (fd >= FD_BASE) {
        gfd_t *f = fs_get(fd);
        if (!f) return E(EBADF);
        int r = fs_write(f, (const void *)(uintptr_t)buf, len);
        return (uint32_t)r;
    }
    if (gui_owner()) {
        /* the console is behind a program's picture: on BooleOS its text
           goes to the serial log only (docs/graphics.md) */
        serial_log("%.*s", (int)len, (const char *)(uintptr_t)buf);
        return len;
    }
    con_write((const char *)(uintptr_t)buf, len);
    return len;
}

static uint32_t sys_read(uint32_t fd, uint32_t buf, uint32_t len) {
    if (!buf || len == 0) return E(EINVAL);
    if (pages_prepare_write(buf, len) < 0) return E(EFAULT);
    if (fd == 0 && g_self.stdin_redirect >= 0)
        fd = (uint32_t)g_self.stdin_redirect;
    if (fd >= FD_BASE) {
        gfd_t *f = fs_get(fd);
        if (!f) return E(EBADF);
        set_waiting(1);
        int r = fs_read(f, (void *)(uintptr_t)buf, len);
        set_waiting(0);
        return (uint32_t)r;
    }
    if (fd != 0) return E(EBADF);
    set_waiting(1);
    int raw = g_ptab->raw_mode_pid >= 0 && (uint32_t)g_ptab->raw_mode_pid == my_pid();
    int r = con_read_line((char *)(uintptr_t)buf, len, raw);
    set_waiting(0);
    return (uint32_t)r;
}

/* ── processes ────────────────────────────────────────────────── */
static uint32_t sys_ps(void) {
    con_color(C_CYAN, C_BLACK);
    con_puts("[PROC] ");
    con_color(C_LIGHT_GREY, C_BLACK);
    con_puts("PID  STATE     RUNS  ESP       NAME\n");
    host_pid_t me = host_self();
    ptab_lock();
    proc_ent_t snap[PROCESS_MAX];
    memcpy(snap, g_ptab->p, sizeof(snap));
    ptab_unlock();
    for (int i = 0; i < PROCESS_MAX; i++) {
        proc_ent_t *e = &snap[i];
        if (!e->used || !ptab_alive(&g_ptab->p[i])) continue;
        con_puts("       ");
        con_put_dec(e->pid);
        con_puts("    ");
        con_puts(e->host_pid == me ? "running" : e->waiting ? "blocked" : "ready");
        con_puts("    ");
        con_put_dec(e->runs);
        con_puts("    ");
        con_put_hex(USER_STACK_VIRT + USER_STACK_SIZE);
        con_puts("    ");
        con_puts(e->name);
        con_puts("\n");
    }
    return 0;
}

static uint32_t sys_meminfo(uint32_t pmm, uint32_t heap, uint32_t procs) {
    /* Linux has no BooleOS page allocator or kernel heap. The free page
       count is a 128 MB machine's (28672 free at the shell prompt, plus the
       shell's own pages) minus the pages every running program uses, so a
       program that watches it rise and fall while programs come and go sees
       what it would see on BooleOS. The heap is a fixed 1 MB. */
    uint32_t used = 0;
    ptab_lock();
    for (int i = 0; i < PROCESS_MAX; i++) if (g_ptab->p[i].used) used += g_ptab->p[i].pages;
    ptab_unlock();
    uint32_t total = 28672 + 12;
    if (pmm && put_u32(pmm, used < total ? total - used : 0) < 0) return E(EFAULT);
    if (heap && put_u32(heap, 1u << 20) < 0) return E(EFAULT);
    if (procs && put_u32(procs, (uint32_t)ptab_count()) < 0) return E(EFAULT);
    return 0;
}

static uint32_t sys_wait(uint32_t pid) {
    set_waiting(1);
    for (;;) {
        ptab_lock();
        proc_ent_t *e = ptab_by_pid(pid);
        ptab_unlock();
        if (!e) break;
        host_sleep_ms(2);
    }
    set_waiting(0);
    return 0;
}

static uint32_t sys_kill(uint32_t pid) {
    ptab_lock();
    proc_ent_t *e = ptab_by_pid(pid);
    host_pid_t host = e ? e->host_pid : 0;
    ptab_unlock();
    if (!e) return E(ESRCH);
    if (host == host_self()) guest_exit(0);
    for (int i = 0; host == 0 && i < 1000; i++) {   /* still being forked */
        host_sleep_ms(1);
        host = e->host_pid;
    }
    if (host > 0) host_kill(host);
    /* wait until it is really gone, so its pipe ends are closed when kill()
       returns, like in the kernel (close_all_fds before process_exit) */
    for (int i = 0; i < 2000 && host > 0 && host_alive(host); i++) {
        ptab_lock();
        int still = ptab_alive(e) && e->host_pid == host;
        ptab_unlock();
        if (!still) break;
        host_sleep_ms(1);
    }
    ptab_lock();
    if (e->used && e->host_pid == host) ptab_clear(e);
    ptab_unlock();
    return 0;
}

/* In the parent after host_fork(): the child may already have run, exited
   and freed its entry, so the pid was read before the fork and the entry
   is only touched if it is still the child's. */
static void set_child_host(proc_ent_t *e, uint32_t pid, host_pid_t h) {
    ptab_lock();
    if (e->used && e->pid == pid && e->host_pid == 0) e->host_pid = h;
    ptab_unlock();
}

static uint32_t sys_fork(void) {
    proc_ent_t *child = ptab_reserve(g_self.name);
    if (child) { proc_ent_t *me = ptab_self(); child->pages = me ? me->pages : 0; }
    if (!child) return E(EAGAIN);   /* no free slot */
    uint32_t pid = child->pid;
    int slot = (int)(child - g_ptab->p);
    if (pages_fork(slot) < 0) { ptab_release(child); return E(EAGAIN); }
    host_pid_t h = host_fork();
    if (h < 0) { ptab_release(child); return E(EAGAIN); }
    if (h == 0) {
        child->host_pid = host_self();
        pages_set_slot(slot);
        fs_register_open();
        return 0;
    }
    set_child_host(child, pid, h);
    return pid;
}

static int g_exec_jump;        /* set in the child of an exec: the result is an entry point */
static uint32_t g_exec_esp;    /* and this the program's first esp */
static uint8_t g_exec_page[4096];   /* the new program's top stack page, built before the fork */

static void exec_fail(const char *what, const char *name) {
    con_color(C_LIGHT_RED, C_BLACK);
    con_puts(what);
    con_puts(name);
    con_puts("\n");
    con_color(C_LIGHT_GREY, C_BLACK);
}

/* kernel/exec.c: finds, checks and starts a program. stdin_src/stdout_src
   are guest fds of the caller (exec_pipe) or -1. Returns the new pid. */
static uint32_t do_exec(const char *name, const char *arg, int stdin_src, int stdout_src) {
    uint8_t *data = NULL;
    uint32_t size = 0;
    int r = fs_read_whole(name, &data, &size);
    if (r == -NOS_ENOENT) { exec_fail("[EXEC] not found: ", name); return (uint32_t)r; }
    if (r < 0)            { exec_fail("[EXEC] program file is empty or too large: ", name); return (uint32_t)r; }

    uint32_t maj = 0, min = 0;
    int abi = elf_abi(data, size, &maj, &min);
    if (abi == ABI_NO_NOTE) {
        serial_log("[EXEC] warning: no BooleOS ABI note (built before 0.28?): %s\n", name);
    } else if (abi == ABI_OK_OLDER) {
        serial_log("[EXEC] warning: built for an older BooleOS ABI: %s (%u.%u)\n", name, maj, min);
    } else if (abi == ABI_TOO_NEW) {
        con_color(C_LIGHT_RED, C_BLACK);
        con_puts("[EXEC] this program needs BooleOS ");
        con_put_dec(maj); con_puts("."); con_put_dec(min);
        con_puts(" or later: ");
        con_puts(name);
        con_puts("\n");
        con_color(C_LIGHT_GREY, C_BLACK);
        free(data);
        return E(ENOEXEC);
    } else if (abi != ABI_OK) {
        exec_fail("[EXEC] the program's BooleOS ABI note is damaged: ", name);
        free(data);
        return E(ENOEXEC);
    }

    elf_info_t info;
    if (elf_parse(data, size, &info) < 0) {
        exec_fail("[EXEC] elf_load failed: ", name);
        free(data);
        return E(ENOEXEC);
    }

    proc_ent_t *e = ptab_reserve(name);
    if (!e) {
        con_color(C_LIGHT_RED, C_BLACK);
        con_puts("[EXEC] scheduler_spawn_user failed\n");
        con_color(C_LIGHT_GREY, C_BLACK);
        free(data);
        return E(EAGAIN);   /* the process table is full */
    }

    uint32_t esp = start_stack_build(g_exec_page, name, arg);
    con_color(C_LIGHT_GREEN, C_BLACK);
    con_puts("[EXEC] spawned: ");
    con_puts(name);
    con_puts(" entry=");
    con_put_hex(info.entry);
    con_puts(" esp=");
    con_put_hex(esp);
    con_puts("\n");
    con_color(C_LIGHT_GREY, C_BLACK);

    uint32_t pid = e->pid;
    host_pid_t h = host_fork();
    if (h < 0) { ptab_release(e); free(data); return E(EAGAIN); }
    if (h > 0) {
        set_child_host(e, pid, h);
        free(data);
        return pid;
    }

    /* the child: a new BooleOS process, not a copy of the caller */
    e->host_pid = host_self();
    pages_set_slot((int)(e - g_ptab->p));   /* before the old program's memory goes */
    g_exec_jump = 1;
    g_exec_esp = esp;
    snprintf(g_self.name, sizeof(g_self.name), "%s", name);
    snprintf(g_self.arg, sizeof(g_self.arg), "%s", arg);
    g_self.stdin_redirect = g_self.stdout_redirect = -1;
    gfd_t keep_in = { 0 }, keep_out = { 0 };
    int have_in = 0, have_out = 0;
    if (stdin_src >= 0)  { keep_in  = *fs_get((uint32_t)stdin_src);  keep_in.hf  = host_file_dup(keep_in.hf);  have_in = 1; }
    if (stdout_src >= 0) { keep_out = *fs_get((uint32_t)stdout_src); keep_out.hf = host_file_dup(keep_out.hf); have_out = 1; }
    fs_close_all();
    if (have_in) {
        int j = fs_alloc();
        g_fds[j] = keep_in;
        g_self.stdin_redirect = FD_BASE + j;
    }
    if (have_out) {
        int j = fs_alloc();
        g_fds[j] = keep_out;
        g_self.stdout_redirect = FD_BASE + j;
    }
    fs_register_open();

    uint32_t entry;
    if (guest_load(data, size, &info, &entry) < 0) {
        balun_err("could not map %s at its addresses\n", name);
        guest_exit(BALUN_EXIT_LOAD);
    }
    free(data);
    start_stack_place(g_exec_page);
    return entry;   /* core_syscall turns this into a jump */
}


static uint32_t sys_exec(uint32_t uname, uint32_t uarg) {
    char name[USER_STR_MAX];
    if (user_str(uname, name) < 0) return E(EFAULT);
    char arg[EXEC_ARG_MAX] = "";
    if (uarg) guest_str(uarg, arg, EXEC_ARG_MAX);
    return do_exec(name, arg, -1, -1);
}

static uint32_t sys_exec_pipe(uint32_t uname, uint32_t in_fd, uint32_t out_fd) {
    char name[USER_STR_MAX];
    if (user_str(uname, name) < 0) return E(EFAULT);
    int in = -1, out = -1;
    if (in_fd != NO_FD) {
        if (in_fd < FD_BASE || !fs_get(in_fd)) return E(EBADF);
        in = (int)in_fd;
    }
    if (out_fd != NO_FD) {
        if (out_fd < FD_BASE || !fs_get(out_fd)) return E(EBADF);
        out = (int)out_fd;
    }
    return do_exec(name, "", in, out);
}

static uint32_t sys_getarg(uint32_t ubuf, uint32_t len) {
    if (!ubuf || len == 0) return E(EINVAL);
    uint32_t n = 0;
    while (n < len - 1 && g_self.arg[n]) {
        if (pages_prepare_write(ubuf + n, 1) < 0) return E(EFAULT);
        *(char *)(uintptr_t)(ubuf + n) = g_self.arg[n];
        n++;
    }
    if (pages_prepare_write(ubuf + n, 1) == 0) *(char *)(uintptr_t)(ubuf + n) = '\0';
    return n;
}

static uint32_t sys_set_raw_mode(uint32_t enable) {
    uint32_t me = my_pid();
    if (enable > 1) return E(EINVAL);   /* only 0 and 1 mean something */
    if (enable) g_ptab->raw_mode_pid = (int)me;
    else if (g_ptab->raw_mode_pid == (int)me) g_ptab->raw_mode_pid = -1;
    return 0;
}

/* ── files ────────────────────────────────────────────────────── */
static uint32_t sys_open_create(uint32_t uname, int create) {
    char name[USER_STR_MAX];
    if (!uname || user_str(uname, name) < 0) return E(EFAULT);
    return (uint32_t)(create ? fs_create(name) : fs_open(name));
}

static uint32_t sys_close(uint32_t fd) {
    if (fd < FD_BASE) return E(EBADF);
    return (uint32_t)fs_close((int)fd);
}

static uint32_t sys_readdir(uint32_t upath) {
    char path[USER_STR_MAX] = "";
    if (upath && user_str(upath, path) < 0) return E(EFAULT);
    return (uint32_t)fs_readdir(path);
}

static uint32_t sys_write_file(uint32_t fd, uint32_t ubuf, uint32_t len) {
    if (fd < FD_BASE) return E(EBADF);
    gfd_t *f = fs_get(fd);
    if (!f || f->kind != FD_DISK) return E(EBADF);
    if (len == 0) return (uint32_t)fs_write_all(f, NULL, 0);
    if (len > WRITE_FILE_MAX) return E(EINVAL);
    if (!guest_ptr_valid(ubuf, len)) return E(EFAULT);
    return (uint32_t)fs_write_all(f, (const void *)(uintptr_t)ubuf, len);
}

static uint32_t sys_path_call(uint32_t upath, int which) {
    char path[USER_STR_MAX];
    if (!upath || user_str(upath, path) < 0) return E(EFAULT);
    int r;
    switch (which) {
    case SYS_CHDIR: r = fs_chdir(path); break;
    case SYS_MKDIR: r = fs_mkdir(path); break;
    case SYS_UNLINK: r = fs_unlink(path, 0); break;
    default: r = fs_unlink(path, 1); break;
    }
    return r < 0 ? (uint32_t)r : 0;
}

static uint32_t sys_getcwd(uint32_t ubuf, uint32_t len) {
    if (!ubuf || len == 0) return E(EINVAL);
    if (!guest_ptr_valid(ubuf, len)) return E(EFAULT);
    uint32_t n = (uint32_t)strlen(g_cwd);
    if (n + 1 > len) return E(ERANGE);
    if (pages_prepare_write(ubuf, n + 1) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)ubuf, g_cwd, n + 1);
    return n;
}

static uint32_t sys_pipe(uint32_t ufds) {
    if (pages_prepare_write(ufds, 8) < 0) return E(EFAULT);
    int fds[2];
    int r = fs_pipe(fds);
    if (r < 0) return (uint32_t)r;
    int32_t out[2] = { fds[0], fds[1] };
    memcpy((void *)(uintptr_t)ufds, out, sizeof(out));
    return 0;
}

/* ── input ────────────────────────────────────────────────────── */
static uint32_t sys_input_event(uint32_t uev, uint32_t flags) {
    if (pages_prepare_write(uev, sizeof(input_event_t)) < 0) return E(EFAULT);
    if (flags & ~(uint32_t)(INPUT_EV_BLOCK | INPUT_EV_FLUSH)) return E(EINVAL);
    if (flags & INPUT_EV_FLUSH) { con_flush_input(); gui_flush_events(); }
    int block = (flags & INPUT_EV_BLOCK) != 0, r;
    input_event_t ev;
    set_waiting(1);
    if (!gui_active()) {
        r = con_input_event(&ev, block ? -1 : 0, 1);
    } else {
        /* two keyboards: the window (only its owner gets those keys) and
           the terminal. The end of the terminal's input ends nothing while
           a window is up: its keys may still come. */
        for (;;) {
            if (gui_pop_event(&ev)) { r = 1; break; }
            r = con_input_event(&ev, block ? 10 : 0, gui_owner() == 0);
            if (r > 0 || !block) break;
            if (r < 0) host_sleep_ms(10);
        }
    }
    set_waiting(0);
    if (r <= 0) return 0;
    memcpy((void *)(uintptr_t)uev, &ev, sizeof(ev));
    return 1;
}

/* Time since the session started, in whole 10 ms ticks like the kernel's
   100 Hz timer. uptime and clock read the same tick count, so a program
   that compares them (the selftest does) sees them agree. */
static uint64_t ticks_now(void) {
    return (host_now_ns() - g_ptab->start_ns) / 10000000ull;
}

static uint32_t sys_uptime(void) {
    return (uint32_t)ticks_now();
}

/* SYS_CLOCK: nanoseconds since the session started, in whole ticks like
   the kernel (timer_get_ticks64() * 10 ms). No RTC: realtime is -ENODEV,
   as on BooleOS 0.29. */
static uint32_t sys_clock(uint32_t which, uint32_t uns) {
    if (which == NOS_CLOCK_REALTIME) return E(ENODEV);
    if (which != NOS_CLOCK_MONOTONIC) return E(EINVAL);
    uint64_t ns = ticks_now() * 10000000ull;
    if (pages_prepare_write(uns, sizeof ns) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)uns, &ns, sizeof ns);
    return 0;
}

/* SYS_SEEK (BooleOS 0.31, kernel/syscall.c sys_seek): the offset is an
   int64 read as the request and overwritten with the new position. */
static uint32_t sys_seek(uint32_t fd, uint32_t uoff, uint32_t whence) {
    int64_t off;
    if (!guest_ptr_valid(uoff, sizeof off)) return E(EFAULT);
    memcpy(&off, (const void *)(uintptr_t)uoff, sizeof off);
    if (fd == 0 && g_self.stdin_redirect >= 0)       fd = (uint32_t)g_self.stdin_redirect;
    else if (fd == 1 && g_self.stdout_redirect >= 0) fd = (uint32_t)g_self.stdout_redirect;
    if (fd < FD_BASE) return fd <= 2 ? E(ESPIPE) : E(EBADF);
    gfd_t *f = fs_get(fd);
    if (!f) return E(EBADF);
    if (f->kind != FD_RAMFS && f->kind != FD_DISK) return E(ESPIPE);
    int64_t base;
    if (whence == NOS_SEEK_SET)      base = 0;
    else if (whence == NOS_SEEK_CUR) base = (int64_t)f->pos;
    else if (whence == NOS_SEEK_END) base = (int64_t)f->size;
    else return E(EINVAL);
    if (off > ((int64_t)1 << 40) || off < -((int64_t)1 << 40)) return E(EINVAL);
    int64_t np = base + off;
    if (np < 0 || np > (int64_t)f->size) return E(EINVAL);
    f->pos = (uint32_t)np;
    if (pages_prepare_write(uoff, sizeof np) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)uoff, &np, sizeof np);
    return 0;
}

/* SYS_ICMP_ECHO: the request is checked like the kernel checks it, then the
   answer is a BooleOS machine's without a network card: -ENODEV. */
static uint32_t sys_icmp_echo(uint32_t ureq) {
    nos_echo_t req;
    if (!guest_ptr_valid(ureq, sizeof req)) return E(EFAULT);
    memcpy(&req, (const void *)(uintptr_t)ureq, sizeof req);
    if (req.size != sizeof req || req.seq > 0xFFFFu) return E(EINVAL);
    return E(ENODEV);
}

/* ── Disk calls of the installer (BooleOS 0.32, kernel/syscall.c) ──
   Balun's disk is a host directory, shown to programs as the 32 MB FAT16
   disk BooleOS is tested with (tools/make_disk.sh): an ATA disk of 65536
   sectors whose volume is always mounted. So disk_info reports it, and raw
   sector I/O and a format are refused with -EBUSY, as BooleOS refuses them
   under a mounted volume; nothing ever writes raw sectors. Without --disk
   there is no disk: -ENODEV. The checks run in the kernel's order, so a
   bad request gets the same error as on BooleOS. */
#define BALUN_DISK_SECTORS 65536u

static uint32_t sys_disk_info(uint32_t uinfo) {
    nos_disk_info_t info;
    if (!guest_ptr_valid(uinfo, sizeof info)) return E(EFAULT);
    memcpy(&info, (const void *)(uintptr_t)uinfo, sizeof info);
    if (info.size != sizeof info || info.reserved != 0) return E(EINVAL);
    int disk = fs_has_disk();
    info.flags = disk ? (NOS_DISK_PRESENT | NOS_DISK_MOUNTED) : 0;
    info.sectors = disk ? BALUN_DISK_SECTORS : 0;
    info.volume_start = 0;
    info.fat_type = disk ? 16 : 0;
    memset(info.backend, 0, sizeof info.backend);
    memcpy(info.backend, disk ? "ATA" : "none", disk ? 3 : 4);
    if (pages_prepare_write(uinfo, sizeof info) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)uinfo, &info, sizeof info);
    return 0;
}

static uint32_t sys_disk_io(uint32_t ureq) {
    nos_disk_io_t req;
    if (!guest_ptr_valid(ureq, sizeof req)) return E(EFAULT);
    memcpy(&req, (const void *)(uintptr_t)ureq, sizeof req);
    if (req.size != sizeof req || req.reserved != 0) return E(EINVAL);
    if (req.op != NOS_DISK_READ && req.op != NOS_DISK_WRITE) return E(EINVAL);
    if (req.count == 0 || req.count > NOS_DISK_IO_MAX) return E(EINVAL);
    if (!fs_has_disk()) return E(ENODEV);
    if (req.lba >= BALUN_DISK_SECTORS || req.count > BALUN_DISK_SECTORS - req.lba) return E(EINVAL);
    if (req.buf > 0xFFFFFFFFull || !guest_ptr_valid((uint32_t)req.buf, req.count * 512u)) return E(EFAULT);
    return E(EBUSY);
}

static uint32_t sys_disk_format(uint32_t ureq) {
    nos_disk_format_t req;
    if (!guest_ptr_valid(ureq, sizeof req)) return E(EFAULT);
    memcpy(&req, (const void *)(uintptr_t)ureq, sizeof req);
    if (req.size != sizeof req || req.flags != 0 || req.reserved != 0) return E(EINVAL);
    if (!fs_has_disk()) return E(ENODEV);
    if (req.sectors == 0 || req.start >= BALUN_DISK_SECTORS || req.sectors > BALUN_DISK_SECTORS - req.start)
        return E(EINVAL);
    return E(EBUSY);
}

static uint32_t sys_boot_image(uint32_t off, uint32_t ubuf, uint32_t len) {
    if (len > 65536u) len = 65536u;
    static uint8_t chunk[65536];
    int n = fs_boot_image(off, chunk, len);
    if (n <= 0) return (uint32_t)n;
    if (pages_prepare_write(ubuf, (uint32_t)n) < 0) return E(EFAULT);
    memcpy((void *)(uintptr_t)ubuf, chunk, (size_t)n);
    return (uint32_t)n;
}

/* ── PCI ──────────────────────────────────────────────────────── */
/* Balun has no hardware, so it shows the PCI bus of the machine BooleOS is
   tested on (`make run`: QEMU's default "pc" machine), without the network
   card, since Balun has no network either (ping fails). Programs that look
   for these devices (the selftest looks for the 440FX host bridge) behave
   as under QEMU; nothing can be done with them. */
typedef struct {
    uint8_t  bus, dev, fn;
    uint16_t vendor, device;
    uint8_t  cls, sub, progif, htype;
} pci_dev_t;

static const pci_dev_t g_pci[] = {
    { 0, 0, 0, 0x8086, 0x1237, 0x06, 0x00, 0x00, 0x00 },   /* 440FX host bridge */
    { 0, 1, 0, 0x8086, 0x7000, 0x06, 0x01, 0x00, 0x80 },   /* PIIX3 ISA bridge */
    { 0, 1, 1, 0x8086, 0x7010, 0x01, 0x01, 0x80, 0x00 },   /* PIIX3 IDE */
    { 0, 1, 3, 0x8086, 0x7113, 0x06, 0x80, 0x00, 0x00 },   /* PIIX4 ACPI */
    { 0, 2, 0, 0x1234, 0x1111, 0x03, 0x00, 0x00, 0x00 },   /* standard VGA */
};
#define PCI_COUNT (sizeof(g_pci) / sizeof(g_pci[0]))

static void put_hex_n(uint32_t v, int digits) {
    static const char hex[] = "0123456789ABCDEF";
    char b[9];
    for (int i = digits - 1; i >= 0; i--) { b[i] = hex[v & 0xF]; v >>= 4; }
    b[digits] = '\0';
    con_puts(b);
}

/* pci_print_list() of kernel/drivers/pci.c, same layout */
/* sleep(ms) (BooleOS 0.34): at least ms milliseconds; 0 gives up the CPU. */
static uint32_t sys_sleep(uint32_t ms) {
    if (ms == 0) { host_yield(); return 0; }
    set_waiting(1);
    host_sleep_ms(ms);
    set_waiting(0);
    return 0;
}

static uint32_t sys_pci_list(void) {
    for (unsigned i = 0; i < PCI_COUNT; i++) {
        const pci_dev_t *d = &g_pci[i];
        con_puts("  ");
        put_hex_n(d->bus, 2); con_puts(":");
        put_hex_n(d->dev, 2); con_puts(".");
        put_hex_n(d->fn, 1);
        con_puts("  vendor="); put_hex_n(d->vendor, 4);
        con_puts(" device=");  put_hex_n(d->device, 4);
        con_puts(" class=");   put_hex_n(d->cls, 2); con_puts("/"); put_hex_n(d->sub, 2);
        con_puts(" progif=");  put_hex_n(d->progif, 2);
        con_puts(" htype=");   put_hex_n(d->htype, 2);
        con_puts("\n");
    }
    return PCI_COUNT;
}

static uint32_t sys_pci_find(uint32_t vendor, uint32_t device) {
    for (unsigned i = 0; i < PCI_COUNT; i++)
        if (g_pci[i].vendor == (uint16_t)vendor && g_pci[i].device == (uint16_t)device) return 1;
    return 0;
}

/* ── the dispatcher ───────────────────────────────────────────── */
uint32_t core_syscall(uint32_t num, uint32_t a, uint32_t b, uint32_t c, void *ctx) {
    proc_ent_t *me = ptab_self();
    if (me) me->runs++;
    if (num < SYS_COUNT && (g_opts.deny >> num) & 1) return unsupported(num);

    uint32_t r;
    switch (num) {
    case SYS_WRITE:        return sys_write(a, b, c);
    case SYS_EXIT:         guest_exit((int)a);
    case SYS_YIELD:        host_yield(); return 0;
    case SYS_GETPID:       return my_pid();
    case SYS_READ:         return sys_read(a, b, c);
    case SYS_UPTIME:       return sys_uptime();
    case SYS_MEMINFO:      return sys_meminfo(a, b, c);
    case SYS_PS:           return sys_ps();
    case SYS_KILL:         return sys_kill(a);
    case SYS_EXEC:         r = sys_exec(a, b); break;
    case SYS_OPEN:         return sys_open_create(a, 0);
    case SYS_CLOSE:        return sys_close(a);
    case SYS_READ_RAW:     { set_waiting(1); r = con_read_raw(); set_waiting(0); return r; }
    case SYS_GOTOXY:       con_gotoxy(a & 0xFF, b & 0xFF); return 0;
    case SYS_CLEAR:        con_clear(); return 0;
    case SYS_GETARG:       return sys_getarg(a, b);
    case SYS_KBD_FLUSH:    con_flush_input(); gui_flush_events(); return 0;
    case SYS_SETCOLOR:
        if (a > 15 || b > 15) return E(EINVAL);   /* 16 colours */
        con_color(a, b);
        return 0;
    case SYS_SET_RAW_MODE: return sys_set_raw_mode(a);
    case SYS_WAIT:         return sys_wait(a);
    case SYS_READDIR:      return sys_readdir(a);
    case SYS_WRITE_FILE:   return sys_write_file(a, b, c);
    case SYS_CREATE:       return sys_open_create(a, 1);
    case SYS_PCI_LIST:     return sys_pci_list();
    case SYS_FORK:         return sys_fork();
    case SYS_CHDIR:
    case SYS_MKDIR:
    case SYS_UNLINK:
    case SYS_RMDIR:        return sys_path_call(a, (int)num);
    case SYS_PIPE:         return sys_pipe(a);
    case SYS_EXEC_PIPE:    r = sys_exec_pipe(a, b, c); break;
    case SYS_GETCWD:       return sys_getcwd(a, b);
    case SYS_REBOOT:
    case SYS_SHUTDOWN:     session_end(0);
    case SYS_PCI_FIND:     return sys_pci_find(a, b);
    case SYS_PING:         return (uint32_t)-1;         /* icmp_ping(): -1, no network card */
    case SYS_USB_LIST:     con_puts("no USB controller\n"); return E(ENODEV);
    case SYS_INPUT_EVENT:  return sys_input_event(a, b);
    case SYS_FB_INFO:      return gui_fb_info(a);      /* -ENODEV in text mode */
    case SYS_FB_TAKE:      return gui_fb_take(a);
    case SYS_FB_BLIT:      return gui_fb_blit(a, b);
    case SYS_PAGEREF:      return pages_refcount(a);
    case SYS_CLOCK:        return sys_clock(a, b);
    case SYS_ICMP_ECHO:    return sys_icmp_echo(a);
    case SYS_SEEK:         return sys_seek(a, b, c);
    case SYS_DISK_INFO:    return sys_disk_info(a);
    case SYS_DISK_IO:      return sys_disk_io(a);
    case SYS_DISK_FORMAT:  return sys_disk_format(a);
    case SYS_BOOT_IMAGE:   return sys_boot_image(a, b, c);
    case SYS_MEM_RESERVE:  return guest_mem_reserve(a);
    case SYS_SLEEP:        return sys_sleep(a);
    default:
        /* like the kernel: -ENOSYS, and a line in the serial log only */
        serial_log("[SYSCALL] unknown number: %u (pid %u)\n", num, my_pid());
        return E(ENOSYS);
    }

    /* exec / exec_pipe: in the new process, jump to the program's entry
       with a fresh stack and clear registers, like a newly spawned task */
    if (g_exec_jump) {
        g_exec_jump = 0;
        host_guest_resume_at(ctx, r, g_exec_esp);
        return 0;
    }
    return r;
}
