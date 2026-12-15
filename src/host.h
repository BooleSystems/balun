// SPDX-License-Identifier: GPL-3.0-or-later
/* balun/src/host.h - what Balun needs from the operating system it runs on.
 *
 * Balun is two halves. src/core/ is BooleOS: the ELF loader and ABI note,
 * the system call numbers and their semantics, the FAT16 8.3 names, the
 * ramfs, the console text and the keyboard. It calls nothing of the host
 * directly. src/host/<os>/ is the host: memory at fixed addresses, catching
 * the guest's int 0x80, processes, files, the terminal, time and starting
 * the window helper. There are two: src/host/linux/ and src/host/windows/.
 * A port to another host writes a new src/host/<os>/ against this header
 * and leaves src/core/ alone.
 *
 * The host may include core/balun.h (the process table, the options and the
 * core entry points it calls back), but core/ never includes a host file.
 */
#ifndef BALUN_HOST_H
#define BALUN_HOST_H

#include <stddef.h>
#include <stdint.h>

#define HOST_NAME_LEN 256           /* longest file name the host gives, with NUL */
#define HOST_PATH_LEN 4096          /* longest host path */

/* ── time ─────────────────────────────────────────────────────── */
uint64_t host_now_ns(void);                    /* monotonic */
void     host_sleep_ms(unsigned ms);
void     host_yield(void);                     /* give the CPU to another process */

/* ── memory ───────────────────────────────────────────────────── */
/* Maps [addr, addr+len) readable, writable and executable, zero-filled, at
   exactly addr (page aligned). Fails, -1, if any of it is already in use.
   (Linux: mmap MAP_FIXED_NOREPLACE. Windows: VirtualAlloc at addr.) */
int   host_map_fixed(uint32_t addr, uint32_t len);
void  host_unmap(uint32_t addr, uint32_t len);
/* Makes guest pages read-only (writable 0) or writable again; a write to a
   read-only page calls core_guest_write_fault(). 0 ok, -1 on failure. */
int   host_protect(uint32_t addr, uint32_t len, int writable);
/* Memory every guest process of the session sees, for the process table.
   (Linux: a MAP_SHARED mapping inherited over fork. Windows: a named file
   mapping each process opens.) */
void *host_shared_alloc(size_t size);

/* ── processes ────────────────────────────────────────────────── */
/* A host process. 0 is "none". A BooleOS process is one host process: the
   core keeps the BooleOS pid in its table next to this id. */
typedef long host_pid_t;

host_pid_t host_self(void);
int   host_alive(host_pid_t p);                /* 1 running, 0 gone or exited */
void  host_kill(host_pid_t p);                 /* forced stop, no cleanup in it */
/* Duplicates the calling guest process, memory and open files included:
   returns 0 in the copy and the copy's id in the caller, -1 on failure.
   This is BooleOS fork(), and also how exec() starts a new process (core
   then loads the new program into the copy). (Linux: fork(). Windows has
   no fork: a backend has to start a new balun process and copy the guest's
   memory and handles into it, the way Cygwin does.) */
host_pid_t host_fork(void);
void  host_exit(int code) __attribute__((noreturn));
/* Tells the supervisor that the session is over (core already set the
   code in the process table). Called from a guest process. */
void  host_notify_supervisor(host_pid_t supervisor);

/* Runs the session in the calling process, the supervisor, which never
   runs guest code: starts first(arg) in a new process (the first guest; it
   does not return) and stores that process's id in *first_pid, waits for
   every guest, ends the session on a guest's request, on timeout_secs (0 =
   none) or when the supervisor is told to stop, and returns balun's exit
   code (the first guest's, or one of BALUN_EXIT_*). */
int   host_run_session(void (*first)(void *arg), void *arg, host_pid_t *first_pid,
                       unsigned timeout_secs);

/* ── the guest CPU ────────────────────────────────────────────── */
/* Starts guest code at entry with the stack pointer at esp and every other
   register zero, and from then on hands each int 0x80 the guest makes to
   core_syscall(). Does not return. */
void  host_guest_enter(uint32_t entry, uint32_t esp) __attribute__((noreturn));
/* Inside core_syscall(): when the call returns, resume the guest at eip
   with the stack at esp and clear registers (exec into a new program).
   ctx is the value core_syscall() was given. */
void  host_guest_resume_at(void *ctx, uint32_t eip, uint32_t esp);

/* Called by the host (core side, in core/sys.c and core/guest.c): */
/* one BooleOS system call: eax = num, ebx/ecx/edx = a/b/c; returns eax */
uint32_t core_syscall(uint32_t num, uint32_t a, uint32_t b, uint32_t c, void *ctx);
/* the guest faulted: what is a CPU exception name ("#PF Page Fault"); code
   is the exit code the session should end with. Does not return. */
void  core_guest_fault(const char *what, uint32_t eip, uint32_t addr, int code)
      __attribute__((noreturn));
/* A write hit a page made read-only with host_protect(): 1 if the core
   made it writable again (the write is retried), 0 if it is a real fault.
   Called from the host's fault handler, also for writes by host code. */
int   core_guest_write_fault(uint32_t addr);

/* ── files and directories ────────────────────────────────────── */
/* An open file or pipe end. -1 is "none". */
typedef intptr_t host_file_t;

typedef struct {
    char     name[HOST_NAME_LEN];
    int      is_dir;                 /* else a regular file */
    uint32_t size;
    uint64_t id[2];                  /* identity: same file, same id (Linux: dev, inode) */
} host_stat_t;

/* Only regular files and directories exist for the core: anything else
   (links to nowhere, devices) reads as missing. */
int   host_stat(const char *path, host_stat_t *st);        /* 0 or -1 */
/* Calls each(entry) for every file and directory in path, "." and ".."
   left out, in no particular order; stops early when each returns non-zero.
   -1 if path cannot be read. */
int   host_dir_each(const char *path, int (*each)(const host_stat_t *e, void *arg), void *arg);
/* path made absolute; -1 unless it is an existing directory */
int   host_dir_absolute(const char *path, char *out, size_t cap);
/* Reads a whole regular file of at most max bytes: 0 ok (malloc'd), -1 not
   found, -2 too large or unreadable. */
int   host_read_file(const char *path, uint8_t **data, uint32_t *size, uint32_t max);

/* exclusive = create a new file, failing if it exists; else open an existing
   one read-write (read-only if that is all it allows) */
host_file_t host_file_open(const char *path, int exclusive);
void  host_file_close(host_file_t f);
host_file_t host_file_dup(host_file_t f);
int   host_file_read_at(host_file_t f, void *buf, uint32_t len, uint32_t off);        /* bytes, -1 */
int   host_file_write_at(host_file_t f, const void *buf, uint32_t len, uint32_t off); /* bytes, -1 */
int   host_file_truncate(host_file_t f, uint32_t size);
int   host_mkdir(const char *path);
/* The user's home folder (Linux: $HOME, Windows: %USERPROFILE%): 0 or -1. */
int   host_home_dir(char *out, size_t cap);
/* Makes a new, empty directory in the host's temporary folder and puts its
   absolute path in out: 0 or -1. */
int   host_temp_dir(char *out, size_t cap);
/* Deletes path and everything in it. A link inside is deleted, never
   followed. 0, or -1 if something stayed. */
int   host_remove_tree(const char *path);
int   host_rmdir(const char *path);
int   host_unlink(const char *path);
/* Renames or moves a file or directory. to does not exist, or is the same
   entry under another case. 0 or -1. */
int   host_rename(const char *from, const char *to);

/* A pipe that survives host_fork() on both ends: fds[0] reads, fds[1]
   writes. A read waits for data and returns 0 once no writer is left; a
   write with no reader left returns -1 (no signal). */
int   host_pipe(host_file_t fds[2]);
int   host_stream_read(host_file_t f, void *buf, uint32_t len);
int   host_stream_write(host_file_t f, const void *buf, uint32_t len);

/* ── the terminal ─────────────────────────────────────────────── */
/* Puts the input in raw mode when it is a terminal (no line editing, no
   echo, Ctrl+C as a byte) and says whether input and output are terminals.
   The output understands ANSI/VT escapes when it is one (Windows: switch
   on virtual terminal processing). */
void  host_term_init(int *in_is_tty, int *out_is_tty);
void  host_term_restore(void);
void  host_out(const char *buf, size_t len);       /* stdout, all of it */
void  host_err(const char *buf, size_t len);       /* stderr */
/* One input byte: 0..255, -1 at the end of input, -2 if nothing came within
   timeout_ms (timeout_ms < 0 waits). Reads nothing ahead: several guest
   processes share the input. Key sequences arrive as VT escapes. */
int   host_in_byte(int timeout_ms);
void  host_in_flush(void);                         /* drops typed-ahead input */

/* ── the window ───────────────────────────────────────────────── */
/* Memory of size bytes that every guest sees (like host_shared_alloc) and
   that the window helper also maps, and the helper started on it: the
   program balun-gui next to balun, or the one $BALUN_GUI names (core/gui.h,
   src/gui/). The helper must not be one of the session's processes: it is
   not waited for and outlives no one. Called in the supervisor before
   host_run_session(). NULL, with *why set, when there is no helper, no
   display (unless force) or it cannot start. */
void *host_gui_open(size_t size, int force, const char **why);

#endif
